#pragma once

#include "core/archive_blocks.hpp"
#include "gpu/hip_allocation_policy.hpp"
#include "gpu/observation_mode.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace flitzzip {

class HipHostOutputPool;

enum class GpuEncodeStage : std::size_t {
    Readiness,
    HostAnalysis,
    DeviceClassification,
    Prefix,
    Sparse,
    Dictionary,
    Publication,
    Count,
};

inline constexpr std::size_t kGpuEncodeStageCount = static_cast<std::size_t>(GpuEncodeStage::Count);

// Purpose: Name the non-overlapping host intervals inside DeviceClassification.
// Inputs: Telemetry index only; not a wire-format value or a separate top-level stage.
// Outputs: Distinguishes admission/allocation, upload, source integrity, and candidate validation.
enum class GpuClassificationStage : std::size_t {
    InputAllocation,
    InputUpload,
    SourceChecksum,
    CandidateValidation,
    Count,
};

inline constexpr std::size_t kGpuClassificationStageCount = static_cast<std::size_t>(GpuClassificationStage::Count);

// Purpose: Name host-observed phases shared by CPU and GPU owned-output decoding.
// Inputs: Used as a validated telemetry index, never as a wire-format value.
// Outputs: Separates storage allocation, decoded-byte materialization, and host integrity work.
enum class OwnedDecodeStage : std::size_t {
    OutputAllocation,
    Materialization,
    HostChecksum,
    Count,
};

inline constexpr std::size_t kOwnedDecodeStageCount = static_cast<std::size_t>(OwnedDecodeStage::Count);

struct GpuInfo {
    bool hip_compiled = false;
    bool hip_runtime_loadable = false;
    bool hip_kernel_loadable = false;
    bool available = false;
    int device_count = 0;
    int selected_device = -1;
    std::optional<std::uint64_t> adapter_luid;
    std::uint64_t vram_total_bytes = 0;
    std::uint64_t vram_free_bytes = 0;
    std::string runtime_name;
    std::optional<HipRuntimeVersion> runtime_version;
    // Runtime/device/pool eligibility only; production allocation may still use legacy HIP APIs.
    bool stream_ordered_allocator_supported = false;
    std::optional<std::uint64_t> pool_used_bytes;
    std::string device_name;
    std::string gcn_arch;
    std::string status;
};

struct GpuRuntimeStats {
    std::uint64_t encode_chunks = 0;
    std::uint64_t decode_chunks = 0;
    std::uint64_t kernel_launches = 0;
    std::uint64_t h2d_bytes = 0;
    std::uint64_t d2h_bytes = 0;
    std::uint64_t device_allocation_bytes = 0;
    std::uint64_t host_pinned_allocation_bytes = 0;  // Cumulative completed decode allocations, not live RAM or VRAM.
    std::uint64_t host_pinned_output_bytes = 0;      // Completed output using pinned storage, including reuse.
    std::uint64_t pattern_blocks = 0;
    std::uint64_t prefix_blocks = 0;
    std::uint64_t dictionary_blocks = 0;
    std::uint64_t sparse_pattern_blocks = 0;
    double kernel_ms = 0.0;  // Timing status distinguishes measured zero from absent or unavailable observations.
    // Summed concurrent worker time, not elapsed wall time or HIP device time.
    std::array<double, kGpuEncodeStageCount> encode_stage_worker_seconds{};
    // Nested within DeviceClassification; do not add these to the top-level stage total.
    std::array<double, kGpuClassificationStageCount> classification_stage_worker_seconds{};
    // CPU or GPU owned decoding; summed worker intervals, not device or elapsed operation time.
    std::array<double, kOwnedDecodeStageCount> owned_decode_stage_worker_seconds{};
    GpuTimingStatus timing_status = GpuTimingStatus::NoSamples;
};

// Missing or mixed coverage has no complete duration. Preserve finite partial
// fields when a measured observation fails, but mark the complete set unavailable.
void finalize_gpu_timing_stats(GpuRuntimeStats& stats);

struct GpuTelemetry {
    // One immutable policy for this operation and all isolated child attempts.
    explicit GpuTelemetry(GpuObservationMode mode = GpuObservationMode::Measured)
        : observation_mode(validate_gpu_observation_mode(mode)) {}

    const GpuObservationMode observation_mode;
    std::atomic<bool> timing_recorded{false};
    std::atomic<std::uint64_t> encode_chunks{0};
    std::atomic<std::uint64_t> decode_chunks{0};
    std::atomic<std::uint64_t> kernel_launches{0};
    std::atomic<std::uint64_t> h2d_bytes{0};
    std::atomic<std::uint64_t> d2h_bytes{0};
    std::atomic<std::uint64_t> device_allocation_bytes{0};
    std::atomic<std::uint64_t> host_pinned_allocation_bytes{0};
    std::atomic<std::uint64_t> host_pinned_output_bytes{0};
    std::atomic<std::uint64_t> pattern_blocks{0};
    std::atomic<std::uint64_t> prefix_blocks{0};
    std::atomic<std::uint64_t> dictionary_blocks{0};
    std::atomic<std::uint64_t> sparse_pattern_blocks{0};
    std::atomic<std::uint64_t> kernel_microseconds{0};  // UINT64_MAX permanently marks unavailable timing.
    std::array<std::atomic<std::uint64_t>, kGpuEncodeStageCount> encode_stage_worker_microseconds{};
    std::array<std::atomic<std::uint64_t>, kGpuClassificationStageCount> classification_stage_worker_microseconds{};
    std::array<std::atomic<std::uint64_t>, kOwnedDecodeStageCount> owned_decode_stage_worker_microseconds{};
};

[[nodiscard]] inline bool gpu_timing_requested(const GpuTelemetry* telemetry) noexcept {
    return telemetry != nullptr && telemetry->observation_mode == GpuObservationMode::Measured;
}

[[nodiscard]] inline GpuObservationMode gpu_observation_mode(const GpuTelemetry* telemetry) noexcept {
    return telemetry != nullptr ? telemetry->observation_mode : GpuObservationMode::CountersOnly;
}

enum class NativeCompressionMode : std::uint8_t {
    Standard,
    NeutronStar,
    CpuMaximum,
    CpuStructured,
    CpuStructuredMaximum,
    CpuPortfolio,
    CpuDensity,
};

// Purpose: Identify native CPU effort extensions independently of backend options.
// Inputs: Explicit native compression mode. Outputs: True for the named CPU extension.
inline constexpr bool native_mode_uses_cpu_maximum(NativeCompressionMode mode) noexcept {
    return mode == NativeCompressionMode::CpuMaximum || mode == NativeCompressionMode::CpuStructuredMaximum ||
           mode == NativeCompressionMode::CpuPortfolio || mode == NativeCompressionMode::CpuDensity;
}
// Purpose: Identify the explicit structured CPU extension.
// Inputs: Explicit native compression mode. Outputs: True for either structured effort profile.
inline constexpr bool native_mode_uses_cpu_structured(NativeCompressionMode mode) noexcept {
    return mode == NativeCompressionMode::CpuStructured || mode == NativeCompressionMode::CpuStructuredMaximum ||
           mode == NativeCompressionMode::CpuPortfolio || mode == NativeCompressionMode::CpuDensity;
}

// Purpose: Identify the explicit LZMA2-inclusive CPU portfolio.
// Inputs: Explicit mode. Outputs: True for the portfolio and density profiles.
inline constexpr bool native_mode_uses_cpu_lzma2(NativeCompressionMode mode) noexcept {
    return mode == NativeCompressionMode::CpuPortfolio || mode == NativeCompressionMode::CpuDensity;
}

// Purpose: Identify the explicitly slower-readback density extension.
// Inputs: Explicit native mode. Outputs: True only for the PPMd-inclusive density profile.
inline constexpr bool native_mode_uses_cpu_ppmd(NativeCompressionMode mode) noexcept {
    return mode == NativeCompressionMode::CpuDensity;
}

// Purpose: Validate the backend pair even when metadata-only operations never reach a codec.
// Inputs: The requested HIP requirement and explicit CPU override, not observed device state.
// Outputs: Throws GpuError on a contradictory request without probing devices or selecting a fallback.
void validate_native_backend_request(bool require_gpu, bool force_cpu);

// Purpose: Admit native effort/mode policy before encoding, allocation or publication.
// Inputs: Explicit mode, level and backend policy, including direct API calls.
// Outputs: Rejects invalid modes and requests incompatible with the explicitly selected backend.
void validate_native_compression_policy(NativeCompressionMode mode, int level, bool require_gpu, bool force_cpu);

struct GpuCodecOptions {
    bool require_gpu = true;
    bool force_cpu = false;
    std::uint32_t block_size = kDefaultArchiveBlockBytes;
    std::uint32_t worker_count = 1;
    int compression_level = kDefaultCompressionLevel;
    NativeCompressionMode compression_mode = NativeCompressionMode::Standard;
    std::function<void()> encode_checkpoint;
    std::shared_ptr<GpuTelemetry> telemetry;
    std::shared_ptr<HipHostOutputPool> host_output_pool;
};

// Purpose: Derive the common CPU codec policy after backend selection.
// Inputs: Live backend options, including their optional synchronous encode checkpoint.
// Outputs: CPU options borrowing the checkpoint; the caller keeps options alive until all work joins.
[[nodiscard]] ArchiveCodecOptions cpu_archive_codec_options(const GpuCodecOptions& options);

struct GpuDiagnosticOptions {
    double seconds = 5.0;
    std::uint32_t buffer_mib = 128;
    std::uint32_t inner_iterations = 256;
};

struct GpuDiagnosticResult {
    GpuInfo info;
    std::uint64_t bytes = 0;
    std::uint64_t kernel_launches = 0;
    std::uint64_t h2d_bytes = 0;
    std::uint64_t d2h_bytes = 0;
    std::uint64_t device_allocation_bytes = 0;
    std::uint64_t checksum = 0;
    double kernel_ms = 0.0;  // NaN means event timing is unavailable; execution counters remain valid.
    double wall_seconds = 0.0;
};

struct DecodedChunkCrc {
    std::uint32_t crc32 = 0;
    bool gpu_used = false;
};

// Purpose: Snapshot per-operation AMD HIP telemetry into plain counters.
// Inputs: `telemetry` is the operation-owned counter set shared with codec tasks.
// Outputs: Returns operation counters; kernel_ms is NaN when any event time or its total was invalid.
GpuRuntimeStats snapshot_gpu_telemetry(const GpuTelemetry& telemetry);

// Purpose: Record that one archive chunk entered the AMD HIP encode backend.
// Inputs: `telemetry` is optional operation-owned telemetry.
// Outputs: Atomically increments the encode chunk count when telemetry is present.
void record_gpu_encode_chunk(GpuTelemetry* telemetry);

// Purpose: Record that one archive chunk entered the AMD HIP decode backend.
// Inputs: `telemetry` is optional operation-owned telemetry.
// Outputs: Atomically increments the decode chunk count when telemetry is present.
void record_gpu_decode_chunk(GpuTelemetry* telemetry);

// Purpose: Record host-to-device transfer bytes submitted through AMD HIP.
// Inputs: `telemetry` is optional operation-owned telemetry and `bytes` is the transfer size.
// Outputs: Atomically adds the byte count when telemetry is present.
void record_gpu_h2d_bytes(GpuTelemetry* telemetry, std::uint64_t bytes);

// Purpose: Record device-to-host transfer bytes submitted through AMD HIP.
// Inputs: `telemetry` is optional operation-owned telemetry and `bytes` is the transfer size.
// Outputs: Atomically adds the byte count when telemetry is present.
void record_gpu_d2h_bytes(GpuTelemetry* telemetry, std::uint64_t bytes);

// Purpose: Record bounded AMD HIP device allocation bytes requested by the codec.
// Inputs: `telemetry` is optional operation-owned telemetry and `bytes` is the allocation size.
// Outputs: Atomically adds the allocation byte count when telemetry is present.
void record_gpu_device_allocation_bytes(GpuTelemetry* telemetry, std::uint64_t bytes);

// Purpose: Record operation-owned pinned output used by a successfully completed HIP decode.
// Inputs: telemetry is optional operation state; bytes is the allocation extent, not a live-memory measurement.
// Outputs: Adds cumulative successful pinned decode allocation bytes without altering device allocation counters.
void record_gpu_host_pinned_allocation_bytes(GpuTelemetry* telemetry, std::uint64_t bytes);

// Purpose: Record completed HIP output materialized into pinned host storage, including reused allocations.
// Inputs: telemetry is optional operation state; bytes is the exact completed decoded extent.
// Outputs: Adds output traffic without claiming a new allocation or live-memory measurement.
void record_gpu_host_pinned_output_bytes(GpuTelemetry* telemetry, std::uint64_t bytes);

// Purpose: Record GPU-compressed periodic pattern blocks emitted by the AMD HIP encoder.
// Inputs: `telemetry` is optional operation-owned telemetry and `count` is the number of compact pattern blocks.
// Outputs: Atomically adds the block count when telemetry is present.
void record_gpu_pattern_blocks(GpuTelemetry* telemetry, std::uint64_t count);

// Purpose: Record GPU-compressed static/adaptive prefix blocks emitted by the AMD HIP encoder.
// Inputs: `telemetry` is optional operation-owned telemetry and `count` is the number of compact prefix blocks.
// Outputs: Atomically adds the block count when telemetry is present.
void record_gpu_prefix_blocks(GpuTelemetry* telemetry, std::uint64_t count);

// Purpose: Record version-four dictionary blocks actually selected by the AMD HIP encoder.
// Inputs: Optional operation telemetry and the number of emitted dictionary blocks.
// Outputs: Atomically adds the selected block count when telemetry is present.
void record_gpu_dictionary_blocks(GpuTelemetry* telemetry, std::uint64_t count);

// Purpose: Record version-five sparse blocks selected by the AMD HIP encoder.
// Inputs: Optional operation telemetry and the number of emitted sparse blocks.
// Outputs: Atomically adds the selected block count when telemetry is present.
void record_gpu_sparse_pattern_blocks(GpuTelemetry* telemetry, std::uint64_t count);

// Purpose: Record one AMD HIP kernel launch and its device-event elapsed time.
// Inputs: `telemetry` is optional operation-owned telemetry and `milliseconds` is measured with HIP events.
// Outputs: Counts the launch even if timing is invalid; negative/non-finite/overflowing times mark the total
// unavailable.
void record_gpu_kernel_launch(GpuTelemetry* telemetry, double milliseconds);

// Count explicit FlitzZip kernels after successful counters-only completion.
// Nonempty measured work is rejected before mutation: use the paired sample API.
// Null telemetry and zero launches are no-ops; library dispatches are not estimated.
void record_gpu_completed_kernels(GpuTelemetry* telemetry, std::uint32_t launches);

// Purpose: Account for a measured multi-kernel HIP stage without inventing timings for each launch.
// Inputs: Optional operation telemetry, explicit FlitzZip launch count, and complete device-stage milliseconds.
// Outputs: Adds the known launches and stage time; invalid timing marks the aggregate unavailable.
void record_gpu_kernel_work(GpuTelemetry* telemetry, std::uint32_t launches, double milliseconds);

// Purpose: Accumulate one HIP encode phase's host-observed worker time.
// Inputs: Optional operation telemetry, a named phase, and a nonnegative steady-clock duration.
// Outputs: Adds worker microseconds with sticky unavailable timing on overflow; overlapping work is not device time.
void record_gpu_encode_stage_time(GpuTelemetry* telemetry, GpuEncodeStage stage,
                                  std::chrono::steady_clock::duration elapsed);

// Purpose: Accumulate a nested HIP classification interval without changing top-level stage totals.
// Inputs: Optional telemetry, a classification substage, and its steady-clock duration.
// Outputs: Adds positive whole microseconds; invalid indices are ignored and overflow remains unavailable.
void record_gpu_classification_stage_time(GpuTelemetry* telemetry, GpuClassificationStage stage,
                                          std::chrono::steady_clock::duration elapsed);

// Purpose: Accumulate production owned-decoding work for either CPU or GPU execution.
// Inputs: Optional operation telemetry, named allocation/materialization/checksum stage, and steady-clock duration.
// Outputs: Adds positive worker microseconds; overflow permanently marks the stage unavailable, not zero.
void record_owned_decode_stage_time(GpuTelemetry* telemetry, OwnedDecodeStage stage,
                                    std::chrono::steady_clock::duration elapsed);

// Purpose: Inspect the compiled GPU backend and available AMD HIP device.
// Inputs: None.
// Outputs: Returns backend/device status suitable for CLI, GUI, and diagnostics.
GpuInfo query_gpu_info();

// Purpose: Run a HIP-only compute diagnostic that is independent of archive I/O.
// Inputs: `options` controls duration, device buffer size, and per-kernel integer work.
// Outputs: Returns HIP event timing, transfer/allocation counters, and a checksum produced from device-written bytes.
GpuDiagnosticResult run_gpu_diagnostic(const GpuDiagnosticOptions& options);

// Purpose: Encode a chunk into FlitzZip block descriptors and payload bytes.
// Inputs: `input` is the uncompressed chunk and `options` selects block size plus required-GPU or forced-CPU behavior.
// Outputs: Returns descriptors, encoded payload, and whether GPU work was used; throws `GpuError` if GPU is required
// but unavailable.
EncodedChunk encode_chunk(std::span<const std::byte> input, const GpuCodecOptions& options);

// Purpose: Encode a caller-owned chunk while allowing zero-copy publication of raw CPU or HIP payloads.
// Inputs: `input` owns the uncompressed bytes and may be moved from; `options` selects block size plus backend policy.
// Outputs: Returns descriptors, payload, and a source CRC; throws `GpuError` if GPU is required but unavailable.
EncodedChunk encode_owned_chunk(std::vector<std::byte> input, const GpuCodecOptions& options);

// Purpose: Encode independent, variably sized blocks without padding or crossing their boundaries.
// Inputs: input owns dense bytes; positive block_lengths sum exactly to input size, with at most 256 blocks,
// each no larger than options.block_size. Options preserve the normal CPU/HIP requirement policy.
// Outputs: Returns one descriptor and CRC per input block; throws before dispatch for invalid resource/layout bounds.
EncodedBlockBatch encode_owned_block_batch(std::vector<std::byte> input, std::span<const std::uint32_t> block_lengths,
                                           const GpuCodecOptions& options);

// Purpose: Decode encoded FlitzZip block payload back into caller-provided output memory.
// Inputs: `payload` and `blocks` come from validated archive metadata, `output` is the exact uncompressed destination
// buffer, and `options` controls required-GPU or forced-CPU behavior. Outputs: Writes decoded bytes into `output` and
// returns true when AMD HIP executed; throws `ArchiveError` or `GpuError` on invalid block layout or unavailable
// required GPU.
bool decode_chunk(std::span<const std::byte> payload, std::span<const BlockDescriptor> blocks,
                  std::span<std::byte> output, const GpuCodecOptions& options);

// Purpose: Decode enough chunk content to compute its ZIP-compatible CRC-32.
// Inputs: `payload` and `blocks` come from validated archive metadata, `output_size` is the exact decoded byte count,
// and `options` controls required-GPU or forced-CPU behavior. Outputs: Returns the decoded chunk CRC and whether AMD
// HIP executed; throws `ArchiveError` or `GpuError` on invalid block layout or unavailable required GPU.
DecodedChunkCrc crc_decoded_chunk(std::span<const std::byte> payload, std::span<const BlockDescriptor> blocks,
                                  std::uint64_t output_size, const GpuCodecOptions& options);

}  // namespace flitzzip

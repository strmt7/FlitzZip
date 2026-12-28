#pragma once

#include "core/archive_inspection.hpp"
#include "core/progress.hpp"
#include "core/resource_limits.hpp"
#include "gpu/gpu_codec.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace flitzzip {

struct ExtractionDestination;

enum class NativeHistoryProfile { Density, Practical };

// Explicit programmatic policy over the existing native packed wire format.
enum class NativePackedColdProfile { Legacy, P0V1, P1V1, P2V1 };

struct CompressOptions {
    bool gpu_required = true;
    bool force_cpu = false;
    std::uint64_t chunk_size = kDefaultArchiveChunkBytes;
    std::uint32_t block_size = kDefaultArchiveBlockBytes;
    std::uint32_t worker_count = 0;         // Aggregate codec worker limit; zero selects host capacity.
    std::uint32_t max_inflight_chunks = 0;  // Queue upper bound, also limited by workers and admitted host memory.
    int compression_level = kDefaultCompressionLevel;
    NativeCompressionMode compression_mode = NativeCompressionMode::Standard;
    bool verify_after_write = false;
    bool deduplicate = false;                     // Opt-in exact content reuse for forced-CPU FLZIP writers.
    std::uint64_t deduplication_cache_bytes = 0;  // Zero keeps the default admitted 24 MiB cache.
    bool deduplicate_streaming = false;           // Opt-in staged comparison beyond RAM snapshot eligibility.
    bool pack_small_files = false;                // Opt-in bounded CPU density groups with exact independent fallback.
    NativeHistoryProfile history_profile = NativeHistoryProfile::Density;  // Used only for explicit history creation.
    bool history = false;        // Explicit ordered snapshots; exact profile-specific incumbent.
    bool compact_index = false;  // Opt-in bounded CPU metadata compression, preserving prior fallback.
    // Legacy preserves --cpu-packed. V1 is an explicit, readback-required CPU policy.
    NativePackedColdProfile packed_cold_profile = NativePackedColdProfile::Legacy;
};

struct ExtractOptions {
    bool gpu_required = true;
    bool force_cpu = false;
    bool overwrite = false;
    std::uint64_t chunk_size = kDefaultArchiveChunkBytes;
    std::uint32_t block_size = kDefaultArchiveBlockBytes;
    std::uint32_t worker_count = 0;         // Aggregate codec worker limit; zero selects host capacity.
    std::uint32_t max_inflight_chunks = 0;  // Queue upper bound, also limited by workers and admitted host memory.
};

// Purpose: Separate successful adapter work from durable publication without changing execution policy.
// Inputs: Monotonic wall intervals measured by the adapter, in seconds; phases do not overlap.
// Outputs: Setup includes runtime/path admission, stream includes codec/file I/O and close, publication includes
// commit.
struct OperationPhaseStats {
    double setup_seconds = 0.0;
    double stream_seconds = 0.0;
    double publication_seconds = 0.0;
};

// Complete native price and bounded cold read charges, not hardware timings or physical I/O measurements.
struct NativePackedColdCost {
    std::uint64_t payload = 0;
    std::uint64_t index = 0;
    std::uint64_t prefixes = 0;
    std::uint64_t complete = 0;
    std::uint64_t cold = 0;
    std::uint64_t cold_max = 0;
    std::uint64_t decoded = 0;
    std::size_t packed_groups = 0;
    std::uint32_t wire_version = 0;
    bool operator==(const NativePackedColdCost&) const = default;
};

struct NativePackedColdStats {
    NativePackedColdProfile profile = NativePackedColdProfile::Legacy;
    bool assessed = false;  // False retains the complete independent incumbent after bounded search.
    NativePackedColdCost independent;
    NativePackedColdCost selected;
};

struct OperationStats {
    // Archive adapters define the input and output byte counts for the selected operation.
    std::uint64_t input_bytes = 0;
    std::uint64_t output_bytes = 0;
    std::uint64_t entries = 0;
    std::uint32_t workers = 0;
    std::uint32_t inflight_chunks = 0;
    bool gpu_used = false;
    GpuRuntimeStats gpu_runtime;
    double seconds = 0.0;
    std::optional<OperationPhaseStats> phases;
    std::optional<NativePackedColdStats> packed_cold;
};

// Purpose: Inspect the native archive index and fixed headers without decoding payloads.
// Inputs: `archive_path` names the source to pin. Optional `checkpoint` is borrowed for this call and may throw.
// Outputs: Returns admitted member metadata and native wire methods. Source, metadata, and checkpoint failures throw.
ArchiveInventory inspect_flzip(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Create a native FLZIP archive from filesystem inputs.
// Inputs: `sources` supplies existing input roots and `output_archive` is the final file path. `options` selects codec
// policy, resource limits, and optional readback. `progress_callback` may throw to cancel and must outlive the call.
// Outputs: Returns archive statistics after publication. Requested readback finishes before replacing an existing
// output. Admission, codec, I/O, and callback failures before publication preserve that output.
OperationStats compress_flzip(const std::vector<std::filesystem::path>& sources,
                              const std::filesystem::path& output_archive, const CompressOptions& options,
                              const ProgressCallback& progress_callback = {});

// Purpose: Restore and verify native FLZIP members before publishing each file.
// Inputs: `archive_path` names the source and `destination` is the output root. `options` selects overwrite, decoding,
// and resource limits. Optional `progress_callback` can interrupt metadata admission before destination creation and
// bounded decode work afterward. The source remains pinned through publication.
// Outputs: Returns extraction statistics or throws on invalid metadata, decode or CRC failure, I/O, or cancellation.
// Files published before a later failure can remain. Callers that need a private first pass supply a staged root.
OperationStats extract_flzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                             const ExtractOptions& options, const ProgressCallback& progress_callback = {});

// Purpose: Restore one exact file from a native archive.
// Inputs: `member` is the case-sensitive UTF-8 path reported by inspection. Source, output root, options and
// optional observer follow the full extraction contract.
// Outputs: Returns statistics for one published file. Admits the full index and checks the selected payload and CRC.
// Throws for a missing member, a directory selector, or an extraction failure.
OperationStats extract_flzip_member(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                    std::string_view member, const ExtractOptions& options,
                                    const ProgressCallback& progress_callback = {});

// Purpose: Restore and verify all native members under the active directory publication context.
// Inputs: Pinned-source path, borrowed output context, decode options and optional observer.
// Outputs: Same statistics as direct extraction; an outer private root retains ownership until its caller publishes.
OperationStats extract_flzip_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                        const ExtractOptions& options, const ProgressCallback& progress_callback = {});

// Purpose: Restore one exact native file under the active directory publication context.
// Inputs: Same context as full extraction and the exact case-sensitive UTF-8 member key.
// Outputs: Completed selected-member extraction statistics or the existing admission/restore failure.
OperationStats extract_flzip_member_in_context(const std::filesystem::path& archive_path,
                                               const ExtractionDestination& output, std::string_view member,
                                               const ExtractOptions& options,
                                               const ProgressCallback& progress_callback = {});

// Purpose: Read back a native FLZIP archive without creating extracted files.
// Inputs: `archive_path` names the source, which stays pinned for the call. `options` selects decode policy. Optional
// `progress_callback` observes metadata preparation and bounded decode work, and may throw to cancel.
// Outputs: Returns completed verification statistics. Metadata, decode, CRC, and callback failures propagate.
OperationStats verify_flzip(const std::filesystem::path& archive_path, const ExtractOptions& options,
                            const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

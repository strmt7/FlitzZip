#include "core/archive.hpp"
#include "core/archive_block_version.hpp"
#include "core/structured/structured_memory.hpp"
#include "core/lzma2_block.hpp"
#include "core/ppmd_block.hpp"
#include "core/path_text.hpp"

#include "core/archive_encode_batch.hpp"
#include "core/archive_file_reuse.hpp"
#include "core/archive_index.hpp"
#include "core/archive_history_decode.hpp"
#include "core/archive_history_encode.hpp"
#include "core/archive_index_codec.hpp"
#include "core/archive_member_selection.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/byte_plane_block.hpp"
#include "core/checksum.hpp"
#include "core/decoded_chunk.hpp"
#include "core/file_size.hpp"
#include "core/host_memory_budget.hpp"
#include "core/worker_budget.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"
#include "core/sparse_pattern_block.hpp"
#include "gpu/worker_phase_clock.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <fstream>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace flitzzip {
namespace {

constexpr std::size_t kFileStreamBufferBytes = 4U * 1024U * 1024U;
constexpr std::size_t kSmallFileStreamBufferBytes = 4U * 1024U;
constexpr std::size_t kArchiveReadBufferBytes = 64U * 1024U;
constexpr std::size_t kBlockMetadataCheckpointStride = 4096U;

struct PipelineBudget {
    std::uint32_t workers = 1;
    std::uint32_t inflight_chunks = 1;
};

struct EncodedArchiveChunk {
    EncodedChunk encoded;
    std::uint32_t crc32 = 0;
    std::uint64_t uncompressed_size = 0;
};

struct ArchiveDecodeWindow {
    DecodedStorage payload;
    std::size_t payload_size = 0;
    std::vector<BlockDescriptor> blocks;
    std::uint64_t decoded_size = 0;

    // Purpose: Borrow the fully read payload while this window owns its allocation.
    // Inputs: None.
    // Outputs: Returns its exact byte extent, or empty if ownership was transferred.
    [[nodiscard]] std::span<const std::byte> payload_bytes() const noexcept {
        return payload ? std::span<const std::byte>(payload.get(), payload_size) : std::span<const std::byte>{};
    }
};

struct DecodedCrcChunk {
    std::uint32_t crc32 = 0;
    std::uint64_t decoded_size = 0;
    bool gpu_used = false;
};

struct DecodeStreamResult {
    bool gpu_used = false;
    std::uint32_t crc32 = 0;
};

struct ArchiveValidationSummary {
    std::uint64_t total_uncompressed_bytes = 0;
    std::uint64_t largest_decoded_block_bytes = 1;
    std::uint64_t structured_decoded_bytes = 0;
    std::uint32_t structured_blocks = 0;
    std::uint32_t lzma2_blocks = 0;
    std::uint32_t ppmd_blocks = 0;
    std::uint32_t largest_ppmd_block_bytes = 0;
    std::uint32_t largest_packed_group_bytes = 0;
    bool may_share_payloads = false;
};

// Purpose: Create a bounded file-stream buffer for high-throughput archive I/O.
// Inputs: `extent` is the known byte count, or the maximum buffer size for an unknown extent.
// Outputs: Returns a caller-owned buffer that must outlive the configured stream.
std::vector<char> make_file_stream_buffer(std::uint64_t extent = kFileStreamBufferBytes) {
    const auto size = std::clamp<std::uint64_t>(extent, kSmallFileStreamBufferBytes, kFileStreamBufferBytes);
    return std::vector<char>(static_cast<std::size_t>(size));
}

// Purpose: Attach a caller-owned buffer before opening a file stream.
// Inputs: `stream` is a not-yet-open file stream and `buffer` is retained by the caller.
// Outputs: Configures the stream buffer in-place.
template <typename Stream> void configure_file_stream_buffer(Stream& stream, std::vector<char>& buffer) {
    stream.rdbuf()->pubsetbuf(buffer.data(), static_cast<std::streamsize>(buffer.size()));
}

// Purpose: Add two unsigned counters while detecting overflow.
// Inputs: `lhs` and `rhs` are byte or block counters; `message` labels the failing operation.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound.
std::uint64_t checked_add_u64(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(message);
    }
    return lhs + rhs;
}

// Purpose: Count bounded streaming windows for a byte total without overflowing.
// Inputs: `bytes` is a file or entry length and `window_bytes` is the nonzero processing window size.
// Outputs: Returns at least one window; throws `ArchiveError` when the window size is invalid.
std::uint64_t count_stream_windows(std::uint64_t bytes, std::uint64_t window_bytes) {
    if (window_bytes == 0) {
        throw ArchiveError("streaming window size must be greater than zero");
    }
    if (bytes == 0) {
        return 1;
    }
    return ((bytes - 1U) / window_bytes) + 1U;
}

// Purpose: Resolve worker and in-flight chunk counts from caller options and host memory.
// Inputs: Validated resource options; optional borrowed compression options identify CPU fallback costs.
// Outputs: Returns bounded concurrency or throws when one complete pipeline estimate cannot fit.
PipelineBudget resolve_pipeline_budget(std::uint64_t chunk_size, std::uint32_t requested_workers,
                                       std::uint32_t requested_inflight, const CompressOptions* compression = nullptr,
                                       bool composed_decode = false,
                                       const ArchiveValidationSummary* validation = nullptr) {
    const auto hardware_threads = std::max(1U, std::thread::hardware_concurrency());
    const auto workers =
        requested_workers == 0 ? std::min<std::uint32_t>(hardware_threads, kMaxArchiveWorkers) : requested_workers;
    HostPipelineWorkspace workspace;
    if (composed_decode) {
        // Composed CPU workers' intermediates sum to at most their decoded window; HIP uses one at a time.
        workspace.per_window_bytes = chunk_size;
    }
    if (validation &&
        (validation->structured_blocks != 0U || validation->lzma2_blocks != 0U || validation->ppmd_blocks != 0U)) {
        // Each worker owns a disjoint block range and its largest retained
        // inverse cannot exceed the total structured extent in that window.
        workspace.per_window_bytes +=
            structured::kDecodeBytesPerSourceByte * std::min(chunk_size, validation->structured_decoded_bytes);
        if (validation->structured_blocks != 0U) {
            workspace.per_worker_bytes = structured::estimate_decode_fixed_workspace();
        }
        // The independent SDK decoders release their transient owners before
        // another block is decoded. Only the structured inverse can persist.
        auto sdk_worker_bytes = validation->lzma2_blocks != 0U ? kNativeLzma2DecodeWorkspaceBytes : 0U;
        if (validation->ppmd_blocks != 0U) {
            sdk_worker_bytes =
                std::max(sdk_worker_bytes, estimate_native_ppmd_decode_workspace(validation->largest_ppmd_block_bytes));
        }
        workspace.per_worker_bytes += sdk_worker_bytes;
        workspace.aggregate_workers =
            std::min(workers, validation->structured_blocks + validation->lzma2_blocks + validation->ppmd_blocks);
        workspace.workers_per_window = workspace.aggregate_workers;
    }
    if (compression != nullptr && compression->compression_mode == NativeCompressionMode::NeutronStar) {
        // Three window owners coexist with one transformed block and its bounded plain-codec trial portfolio.
        // Six extra extents cover retained winners, transform, context frame and its simultaneous plain trial.
        workspace.per_window_bytes = chunk_size * 6U;
    }
    if (compression != nullptr && !compression->gpu_required) {
        workspace = cpu_encode_workspace_estimate(
            chunk_size,
            {.block_size = compression->block_size,
             .compression_level = compression->compression_level,
             .cpu_maximum = native_mode_uses_cpu_maximum(compression->compression_mode),
             .cpu_structured = native_mode_uses_cpu_structured(compression->compression_mode),
             .cpu_lzma2 = native_mode_uses_cpu_lzma2(compression->compression_mode),
             .cpu_ppmd = native_mode_uses_cpu_ppmd(compression->compression_mode)},
            workers);
        if (!compression->force_cpu) {
            // Independent-file CPU fallback retains batch output while encoding its next member.
            workspace.per_window_bytes += std::min(chunk_size, kArchiveEncodeBatchBytes) +
                                          kArchiveEncodeBatchFiles * (sizeof(BlockDescriptor) + sizeof(std::uint32_t));
        }
    }
    const auto reuse_policy =
        resolve_archive_file_reuse_policy(compression ? compression->deduplication_cache_bytes : 0U);
    const auto reuse_reserve = compression && compression->deduplicate
                                   ? reuse_policy.cache_bytes + reuse_policy.max_file_bytes +
                                         (compression->deduplicate_streaming ? sizeof(ArchiveStreamReuse) : 0U)
                                   : 0U;
    const auto packed_cache_reserve = validation ? validation->largest_packed_group_bytes : 0U;
    // The group retains source bytes and independent payloads while its one CPU trial owns the normal codec window.
    const auto packed_encode_reserve =
        compression && compression->pack_small_files
            ? 3ULL * std::min(compression->block_size, kMaxPackedGroupBytes) +
                  kMaxPackedGroupEntries * (sizeof(ManifestSourceLock) + sizeof(EncodedChunk) + sizeof(BlockDescriptor))
            : 0ULL;
    const auto packed_cold_reserve = compression && compression->packed_cold_profile != NativePackedColdProfile::Legacy
                                         ? archive_packed_cold_encode_reserve()
                                         : 0ULL;
    const auto memory_limited_inflight = resolve_host_pipeline_inflight_limit(
        query_host_memory_snapshot(), chunk_size,
        reuse_reserve + packed_cache_reserve + packed_encode_reserve + packed_cold_reserve, workspace);
    const auto automatic_inflight = std::min({workers, memory_limited_inflight, kMaxInflightArchiveChunks});
    const auto inflight = requested_inflight == 0 ? automatic_inflight : requested_inflight;
    if (inflight > memory_limited_inflight) {
        throw ArchiveError("requested in-flight chunks exceed FlitzZip memory budget");
    }
    return PipelineBudget{
        .workers = workers,
        .inflight_chunks = resolve_worker_inflight_limit(workers, inflight),
    };
}

// Purpose: Allocate per-chunk codec workers from the production pipeline budget.
// Inputs: `budget` is the resolved worker/in-flight policy and `work_windows` is the number of chunks/windows in the
// current file entry, counted with the same grouping as execution. Outputs: Returns a positive floor share whose
// aggregate across admitted windows never exceeds the requested worker budget.
std::uint32_t resolve_codec_worker_count(const PipelineBudget& budget, std::uint64_t work_windows) {
    return flitzzip::resolve_codec_worker_count(budget.workers, budget.inflight_chunks, work_windows);
}

// Purpose: Validate public archive options before any filesystem scan or allocation.
// Inputs: `chunk_size`, `block_size`, `worker_count`, and `max_inflight_chunks` are caller-selected resource controls.
// Outputs: Returns normally for bounded, GPU-compatible settings; throws `ArchiveError` otherwise.
void validate_archive_options(std::uint64_t chunk_size, std::uint32_t block_size, std::uint32_t worker_count,
                              std::uint32_t max_inflight_chunks) {
    if (chunk_size == 0) {
        throw ArchiveError("chunk size must be greater than zero");
    }
    if (chunk_size > kMaxArchiveChunkBytes) {
        throw ArchiveError("chunk size exceeds FlitzZip resource limit");
    }
    if (block_size < kMinArchiveBlockBytes || block_size > kMaxArchiveBlockBytes) {
        throw ArchiveError("block size is outside FlitzZip resource limits");
    }
    if (block_size > chunk_size) {
        throw ArchiveError("block size cannot exceed chunk size");
    }
    if ((chunk_size % block_size) != 0) {
        throw ArchiveError("chunk size must be an exact multiple of block size");
    }
    if (worker_count > kMaxArchiveWorkers) {
        throw ArchiveError("worker count exceeds FlitzZip resource limit");
    }
    if (max_inflight_chunks > kMaxInflightArchiveChunks) {
        throw ArchiveError("in-flight chunk count exceeds FlitzZip resource limit");
    }
}

// Purpose: Read a bounded chunk from an input file.
// Inputs: `input` is an open binary stream, `max_bytes` is the maximum extent, and `buffer` may transfer
// a previously completed source allocation.
// Outputs: Returns the bytes read, possibly fewer at EOF; throws `ArchiveError` on read failure.
std::vector<std::byte> read_file_chunk(std::ifstream& input, std::uint64_t max_bytes,
                                       std::vector<std::byte> buffer = {}) {
    if (max_bytes == 0 || max_bytes > kMaxArchiveChunkBytes) {
        throw ArchiveError("input chunk request exceeds FlitzZip resource limits");
    }
    buffer.resize(static_cast<std::size_t>(max_bytes));
    input.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
    const auto got = input.gcount();
    if (got < 0) {
        throw ArchiveError("failed to read input chunk");
    }
    buffer.resize(static_cast<std::size_t>(got));
    return buffer;
}

// Purpose: Query an output stream's current write position.
// Inputs: `stream` is an open archive output stream.
// Outputs: Returns the byte offset; throws `ArchiveError` when the offset cannot be queried.
std::uint64_t stream_position(std::ostream& stream) {
    const auto pos = stream.tellp();
    if (pos < 0) {
        throw ArchiveError("failed to query archive stream position");
    }
    return static_cast<std::uint64_t>(pos);
}

// Purpose: Query an input stream's current read position.
// Inputs: `stream` is an open archive input stream.
// Outputs: Returns the byte offset; throws `ArchiveError` when the offset cannot be queried.
std::uint64_t stream_position(std::istream& stream) {
    const auto pos = stream.tellg();
    if (pos < 0) {
        throw ArchiveError("failed to query archive stream position");
    }
    return static_cast<std::uint64_t>(pos);
}

struct NativeFooter {
    std::uint32_t version = 0U;
    std::uint64_t index_offset = 0U;
    std::uint64_t index_size = 0U;
};

// Purpose: Read the shared native footer and position the stream at its exact index.
// Inputs: Pinned binary archive stream. Outputs: Admitted footer geometry including its version.
NativeFooter read_native_footer(std::ifstream& input) {
    input.seekg(0, std::ios::end);
    const auto size = stream_position(input);
    if (size < kFlitzZipFooterBytes) {
        throw ArchiveError("archive is too small");
    }
    input.seekg(static_cast<std::streamoff>(size - kFlitzZipFooterBytes), std::ios::beg);
    const auto footer_magic = read_u32(input);
    if (footer_magic != kFlitzZipFooterMagic) {
        throw ArchiveError("archive footer is missing");
    }
    const auto version = read_u32(input);
    if (version < kFlitzZipMinReadableVersion || version > kFlitzZipHistoryVersion) {
        throw ArchiveError("unsupported archive footer version");
    }
    const auto index_offset = read_u64(input);
    const auto index_size = read_u64(input);
    if (index_offset > size || index_size > size - index_offset) {
        throw ArchiveError("archive index points outside file");
    }
    const auto footer_offset = size - kFlitzZipFooterBytes;
    if (index_offset > footer_offset || index_size != footer_offset - index_offset) {
        throw ArchiveError("archive index does not end at footer");
    }
    input.seekg(static_cast<std::streamoff>(index_offset), std::ios::beg);
    return {version, index_offset, index_size};
}

// Purpose: Load an ordinary FlitzZip index referenced by an already admitted footer.
// Inputs: Stream positioned at the index, footer geometry and checkpoint.
// Outputs: Parsed ordinary index with its physical offset and size.
ArchiveIndex read_index_from_file(std::ifstream& input, const NativeFooter& footer,
                                  const ProgressCheckpoint& checkpoint) {
    const auto [version, index_offset, index_size] = footer;
    auto index = version == kFlitzZipCompactIndexVersion ? read_compact_archive_index(input, index_size, checkpoint)
                                                         : read_archive_index(input, index_size, checkpoint);
    if (index.version != version) {
        throw ArchiveError("archive footer and index versions differ");
    }
    for (const auto& entry : index.entries) {
        invoke_archive_checkpoint(checkpoint);
        if (entry.payload_offset > index_offset || entry.payload_size > index_offset - entry.payload_offset) {
            throw ArchiveError("archive entry payload overlaps index or footer");
        }
    }
    index.index_offset = index_offset;
    index.index_size = index_size;
    return index;
}

// Validate a complete entry-relative window before allocation or stream positioning.
std::uint64_t payload_window_offset(const ArchiveEntry& entry, std::uint64_t archive_size,
                                    std::uint64_t relative_offset, std::uint64_t size) {
    if (entry.payload_offset > archive_size || entry.payload_size > archive_size ||
        entry.payload_offset > archive_size - entry.payload_size || relative_offset > entry.payload_size ||
        size > entry.payload_size - relative_offset) {
        throw ArchiveError("entry payload points outside archive");
    }
    if (size > kMaxArchiveChunkBytes) {
        throw ArchiveError("entry payload window exceeds FlitzZip resource limit");
    }
    const auto offset = entry.payload_offset + relative_offset;
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError("entry payload offset exceeds stream position range");
    }
    return offset;
}

class ArchivePayloadReader {
  public:
    // Purpose: Retain the logical position for a sequence of archive payload reads.
    // Inputs: `input` is the borrowed stream. Finish direct metadata I/O before the first payload read.
    // Outputs: Creates a reader with an unknown initial position.
    explicit ArchivePayloadReader(std::ifstream& input) : input_(input) {}

    ArchivePayloadReader(const ArchivePayloadReader&) = delete;
    ArchivePayloadReader& operator=(const ArchivePayloadReader&) = delete;

    // Purpose: Read a checked payload extent without seeking away from adjacent buffered bytes.
    // Inputs: `offset` and `payload` describe an admitted window and its caller-owned destination.
    // Outputs: Fills the window or throws on a short read. Empty windows leave the position unchanged.
    void read(std::uint64_t offset, std::span<std::byte> payload) {
        if (payload.empty()) {
            return;
        }
        if (position_ != offset) {
            input_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        }
        input_.read(reinterpret_cast<char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
        if (static_cast<std::size_t>(input_.gcount()) != payload.size()) {
            throw ArchiveError("entry payload is truncated");
        }
        position_ = offset + payload.size();
    }

  private:
    std::ifstream& input_;
    std::optional<std::uint64_t> position_;
};

// Purpose: Read an admitted payload window into transferable heap ownership.
// Inputs: Reader, admitted entry, archive size, relative byte offset and exact size.
// Outputs: Fully read payload storage or an empty owner; a short read throws.
DecodedStorage read_payload_window(ArchivePayloadReader& reader, const ArchiveEntry& entry, std::uint64_t archive_size,
                                   std::uint64_t relative_offset, std::uint64_t size) {
    const auto offset = payload_window_offset(entry, archive_size, relative_offset, size);
    if (size == 0U) {
        return {};
    }
    DecodedStorage payload(new std::byte[static_cast<std::size_t>(size)]());
    reader.read(offset, std::span(payload.get(), static_cast<std::size_t>(size)));
    return payload;
}

// Own one admitted payload and its window-relative block table before submitting it to a worker.
ArchiveDecodeWindow read_entry_decode_window(ArchivePayloadReader& reader, const ArchiveEntry& entry,
                                             std::uint64_t archive_size, std::span<const BlockDescriptor> blocks,
                                             std::uint64_t decoded_size) {
    std::uint64_t payload_start = entry.payload_size;
    std::uint64_t payload_end = 0;
    for (const auto& block : blocks) {
        if (block_kind_has_payload(block.kind)) {
            payload_start = std::min(payload_start, block.encoded_offset);
            payload_end = std::max(
                payload_end, checked_add_u64(block.encoded_offset, block.encoded_len, "block payload bounds overflow"));
        }
    }

    const bool has_payload = payload_end > payload_start;
    const auto payload_size = has_payload ? payload_end - payload_start : 0U;
    auto payload = read_payload_window(reader, entry, archive_size, has_payload ? payload_start : 0U, payload_size);
    std::vector<BlockDescriptor> adjusted(blocks.begin(), blocks.end());
    for (auto& block : adjusted) {
        block.encoded_offset = block_kind_has_payload(block.kind) ? block.encoded_offset - payload_start : 0U;
    }
    return {std::move(payload), static_cast<std::size_t>(payload_size), std::move(adjusted), decoded_size};
}

// Read bounded whole-block windows, then consume completed results in archive order. The producer owns
// each window until it is submitted. Each asynchronous result joins on unwinding, and the consumer's
// borrowed result expires when its invocation returns.
template <typename Decode, typename Consume>
DecodeStreamResult stream_entry_windows(ArchivePayloadReader& reader, const ArchiveEntry& entry,
                                        std::uint64_t archive_size, std::uint64_t decode_window_bytes,
                                        const GpuCodecOptions& gpu_options, const PipelineBudget& budget, Decode decode,
                                        Consume consume) {
    using Result = std::invoke_result_t<Decode, ArchiveDecodeWindow&, const GpuCodecOptions&>;
    DecodeStreamResult stream_result;
    std::deque<std::future<Result>> pending;
    const auto consume_decoded = [&](const Result& decoded) {
        stream_result.gpu_used |= decoded.gpu_used;
        stream_result.crc32 = crc32_combine(stream_result.crc32, decoded.crc32, decoded.decoded_size);
        consume(decoded);
    };
    const auto flush_one = [&] {
        const auto decoded = pending.front().get();
        pending.pop_front();
        consume_decoded(decoded);
    };
    const bool inline_decode =
        gpu_options.force_cpu && (entry.uncompressed_size <= decode_window_bytes || budget.inflight_chunks == 1U);
    const std::span blocks(entry.blocks);
    for (std::size_t first = 0; first < blocks.size();) {
        const auto range = resolve_decode_block_window(blocks, first, decode_window_bytes);
        auto window = read_entry_decode_window(reader, entry, archive_size, blocks.subspan(first, range.end - first),
                                               range.uncompressed_size);
        first = range.end;
        if (inline_decode) {
            consume_decoded(decode(window, gpu_options));
            continue;
        }
        pending.push_back(std::async(std::launch::async, [window = std::move(window), gpu_options, decode]() mutable {
            return decode(window, gpu_options);
        }));
        if (pending.size() >= budget.inflight_chunks) {
            flush_one();
        }
    }
    while (!pending.empty()) {
        flush_one();
    }
    return stream_result;
}

// Purpose: Admit reuse of an already read raw payload as an exact decoded output window.
// Inputs: Owned payload and its window-relative, previously admitted block descriptors.
// Outputs: True only for nonempty contiguous raw blocks that cover the entire decoded extent.
bool raw_window_is_contiguous(const ArchiveDecodeWindow& window) {
    if (!window.payload || window.decoded_size != window.payload_size || window.decoded_size > kMaxArchiveChunkBytes ||
        window.blocks.empty() || window.blocks.size() > kMaxBlocksPerEntry) {
        return false;
    }
    std::size_t position = 0U;
    for (const auto& block : window.blocks) {
        if (block.kind != BlockKind::Raw || block.uncompressed_len == 0U ||
            block.uncompressed_len > kMaxArchiveBlockBytes || block.encoded_len != block.uncompressed_len ||
            block.encoded_offset != position || block.encoded_len > window.payload_size - position) {
            return false;
        }
        position += block.encoded_len;
    }
    return position == window.payload_size;
}

// Purpose: Restore a window using the existing decode path or transfer its exact raw CPU payload.
// Inputs: Window ownership and ordinary backend options; all metadata and read bounds have been admitted.
// Outputs: Completed decoded storage and checksum; no output is published here.
DecodedChunk restore_archive_window(ArchiveDecodeWindow& window, const GpuCodecOptions& options) {
    if (options.force_cpu && !options.require_gpu && raw_window_is_contiguous(window)) {
        validate_codec_block_size(options.block_size);
        validate_native_compression_policy(options.compression_mode, options.compression_level, options.require_gpu,
                                           options.force_cpu);
        auto* telemetry = options.telemetry.get();
        WorkerPhaseClock phase_clock{gpu_timing_requested(telemetry)};
        const auto workers =
            static_cast<std::uint32_t>(std::min<std::size_t>(options.worker_count, window.blocks.size()));
        const auto checksum =
            workers > 1U ? crc32_parallel(window.payload_bytes(), workers) : crc32(window.payload_bytes());
        phase_clock.finish(
            [&](auto elapsed) { record_owned_decode_stage_time(telemetry, OwnedDecodeStage::HostChecksum, elapsed); });
        return {.storage = std::move(window.payload), .decoded_size = window.payload_size, .crc32 = checksum};
    }
    return decode_owned_chunk(window.payload_bytes(), window.blocks, static_cast<std::size_t>(window.decoded_size),
                              options);
}

// Retain one complete, CRC-verified group for its consecutive original file slices.
class PackedDecodedGroup {
  public:
    // Purpose: Borrow an exact original member after the whole shared group has been decoded and verified.
    // Inputs: Admitted packed entry, archive reader and CPU decode policy. Outputs: A view valid until the next group.
    std::span<const std::byte> member(ArchivePayloadReader& reader, const ArchiveEntry& entry,
                                      std::uint64_t archive_size, const GpuCodecOptions& options) {
        const auto group = packed_group_identity(entry);
        if (!identity_ || *identity_ != group) {
            reset();
            if (options.require_gpu) {
                throw ArchiveError("packed CPU groups require a CPU decoder");
            }
            auto cpu_options = options;
            cpu_options.force_cpu = true;
            cpu_options.host_output_pool.reset();
            auto window = read_entry_decode_window(reader, entry, archive_size, entry.blocks, group.decoded_bytes);
            auto restored = restore_archive_window(window, cpu_options);
            if (restored.decoded_size != group.decoded_bytes || restored.crc32 != group.crc32) {
                throw ArchiveError("CRC mismatch while restoring packed group: " + entry.path);
            }
            decoded_ = std::move(restored);
            identity_ = group;
        }
        return decoded_.bytes().subspan(entry.packed->slice_offset, static_cast<std::size_t>(entry.uncompressed_size));
    }

    // Purpose: Release the previous decoded group before unrelated file work.
    // Inputs: None. Outputs: Removes all retained group bytes and identity.
    void reset() noexcept {
        decoded_ = {};
        identity_.reset();
    }

  private:
    std::optional<PackedGroupIdentity> identity_;
    DecodedChunk decoded_;
};

// Deliver only completed decoded bytes to the extraction writer.
DecodeStreamResult decode_entry_streaming(ArchivePayloadReader& reader, const ArchiveEntry& entry,
                                          std::uint64_t archive_size, std::uint64_t decode_window_bytes,
                                          const GpuCodecOptions& gpu_options, const PipelineBudget& budget,
                                          PackedDecodedGroup& packed_group,
                                          const std::function<void(std::span<const std::byte>)>& consume) {
    if (entry.packed) {
        const auto bytes = packed_group.member(reader, entry, archive_size, gpu_options);
        const auto checksum = crc32(bytes);
        consume(bytes);
        return {.crc32 = checksum};
    }
    if (entry.uncompressed_size != 0U) {
        packed_group.reset();
    }
    return stream_entry_windows(reader, entry, archive_size, decode_window_bytes, gpu_options, budget,
                                restore_archive_window, [&](const DecodedChunk& decoded) { consume(decoded.bytes()); });
}

// Purpose: Check a forced-CPU window directly when its bytes are raw or implied by fill descriptors.
// Inputs: `window` contains owned payload and adjusted descriptors after full archive metadata admission;
// `workers` is the admitted per-window CPU limit.
// Outputs: Returns the decoded CRC for raw and fill blocks, or an empty result for other methods.
std::optional<std::uint32_t> stored_archive_window_crc(const ArchiveDecodeWindow& window, std::uint32_t workers) {
    const auto checksum_workers = static_cast<std::uint32_t>(std::min<std::size_t>(workers, window.blocks.size()));
    if (checksum_workers > 1U && raw_window_is_contiguous(window)) {
        return crc32_parallel(window.payload_bytes(), checksum_workers);
    }
    const bool stored = std::ranges::all_of(window.blocks, [](const BlockDescriptor& block) {
        return block.kind == BlockKind::Raw || block.kind == BlockKind::Fill;
    });
    if (!stored) {
        return std::nullopt;
    }

    std::uint32_t crc = 0;
    const auto payload = window.payload_bytes();
    for (const auto& block : window.blocks) {
        if (block.kind == BlockKind::Fill) {
            crc = crc32_append_fill(crc, block.fill_value, block.uncompressed_len);
        } else {
            crc = crc32(payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len), crc);
        }
    }
    return crc;
}

// Purpose: Verify each window's decoded CRC in file order.
// Inputs: `reader` supplies admitted extents. Options and budget determine backend and window scheduling.
// Outputs: Returns the combined CRC and backend use. `consume_bytes` observes verified logical bytes.
DecodeStreamResult verify_entry_streaming(ArchivePayloadReader& reader, const ArchiveEntry& entry,
                                          std::uint64_t archive_size, std::uint64_t decode_window_bytes,
                                          const GpuCodecOptions& gpu_options, const PipelineBudget& budget,
                                          PackedDecodedGroup& packed_group,
                                          const std::function<void(std::uint64_t)>& consume_bytes) {
    if (entry.packed) {
        const auto bytes = packed_group.member(reader, entry, archive_size, gpu_options);
        const auto checksum = crc32(bytes);
        consume_bytes(bytes.size());
        return {.crc32 = checksum};
    }
    if (entry.uncompressed_size != 0U) {
        packed_group.reset();
    }
    return stream_entry_windows(
        reader, entry, archive_size, decode_window_bytes, gpu_options, budget,
        [](const ArchiveDecodeWindow& window, const GpuCodecOptions& options) {
            if (options.force_cpu && !options.require_gpu) {
                if (const auto crc = stored_archive_window_crc(window, options.worker_count)) {
                    return DecodedCrcChunk{.crc32 = *crc, .decoded_size = window.decoded_size};
                }
                const ArchiveCodecOptions cpu_options{.block_size = options.block_size,
                                                      .worker_count = options.worker_count,
                                                      .compression_level = options.compression_level};
                if (const auto crc =
                        crc_ordinary_cpu_chunk(window.payload_bytes(), window.blocks,
                                               static_cast<std::size_t>(window.decoded_size), cpu_options)) {
                    return DecodedCrcChunk{.crc32 = *crc, .decoded_size = window.decoded_size};
                }
            }
            const auto crc = crc_decoded_chunk(window.payload_bytes(), window.blocks, window.decoded_size, options);
            return DecodedCrcChunk{.crc32 = crc.crc32, .decoded_size = window.decoded_size, .gpu_used = crc.gpu_used};
        },
        [&](const DecodedCrcChunk& decoded) { consume_bytes(decoded.decoded_size); });
}

// Purpose: Add GPU telemetry counters from two phases of the same operation.
// Inputs: `lhs` and `rhs` are operation statistics from compression and optional verification.
// Outputs: Returns every combined counter and stage; counter overflow throws and unavailable timings remain NaN.
GpuRuntimeStats combine_gpu_runtime_stats(const GpuRuntimeStats& lhs, const GpuRuntimeStats& rhs) {
    auto combined = GpuRuntimeStats{
        .encode_chunks = checked_add_u64(lhs.encode_chunks, rhs.encode_chunks, "GPU encode chunk counter overflows"),
        .decode_chunks = checked_add_u64(lhs.decode_chunks, rhs.decode_chunks, "GPU decode chunk counter overflows"),
        .kernel_launches =
            checked_add_u64(lhs.kernel_launches, rhs.kernel_launches, "GPU kernel launch counter overflows"),
        .h2d_bytes = checked_add_u64(lhs.h2d_bytes, rhs.h2d_bytes, "GPU H2D byte counter overflows"),
        .d2h_bytes = checked_add_u64(lhs.d2h_bytes, rhs.d2h_bytes, "GPU D2H byte counter overflows"),
        .device_allocation_bytes = checked_add_u64(lhs.device_allocation_bytes, rhs.device_allocation_bytes,
                                                   "GPU allocation byte counter overflows"),
        .host_pinned_allocation_bytes =
            checked_add_u64(lhs.host_pinned_allocation_bytes, rhs.host_pinned_allocation_bytes,
                            "GPU pinned allocation byte counter overflows"),
        .host_pinned_output_bytes = checked_add_u64(lhs.host_pinned_output_bytes, rhs.host_pinned_output_bytes,
                                                    "GPU pinned output byte counter overflows"),
        .pattern_blocks =
            checked_add_u64(lhs.pattern_blocks, rhs.pattern_blocks, "GPU pattern block counter overflows"),
        .prefix_blocks = checked_add_u64(lhs.prefix_blocks, rhs.prefix_blocks, "GPU prefix block counter overflows"),
        .dictionary_blocks =
            checked_add_u64(lhs.dictionary_blocks, rhs.dictionary_blocks, "GPU dictionary block counter overflows"),
        .sparse_pattern_blocks = checked_add_u64(lhs.sparse_pattern_blocks, rhs.sparse_pattern_blocks,
                                                 "GPU sparse pattern block counter overflows"),
        .kernel_ms = lhs.kernel_ms + rhs.kernel_ms,
        .timing_status = combine_gpu_timing_status(lhs.timing_status, rhs.timing_status),
    };
    for (std::size_t index = 0; index < kGpuEncodeStageCount; ++index) {
        combined.encode_stage_worker_seconds[index] =
            lhs.encode_stage_worker_seconds[index] + rhs.encode_stage_worker_seconds[index];
    }
    for (std::size_t index = 0; index < kGpuClassificationStageCount; ++index) {
        combined.classification_stage_worker_seconds[index] =
            lhs.classification_stage_worker_seconds[index] + rhs.classification_stage_worker_seconds[index];
    }
    for (std::size_t index = 0; index < kOwnedDecodeStageCount; ++index) {
        combined.owned_decode_stage_worker_seconds[index] =
            lhs.owned_decode_stage_worker_seconds[index] + rhs.owned_decode_stage_worker_seconds[index];
    }
    finalize_gpu_timing_stats(combined);
    return combined;
}

// Purpose: Return the serialized byte count of a GPU prefix block's per-segment offset table.
// Inputs: `decoded_len` is the block's uncompressed byte length.
// Outputs: Returns the required table bytes; throws before overflow.
std::uint64_t gpu_prefix_table_bytes(std::uint32_t decoded_len) {
    const auto segment_count =
        (static_cast<std::uint64_t>(decoded_len) + kGpuPrefixSegmentBytes - 1U) / kGpuPrefixSegmentBytes;
    return checked_add_u64(segment_count, 1U, "GPU prefix segment count overflows") * sizeof(std::uint32_t);
}

// Purpose: Return the serialized byte count of an adaptive GPU-prefix codebook and per-segment offset table.
// Inputs: `decoded_len` is the block's uncompressed byte length.
// Outputs: Returns the required metadata bytes; throws before overflow.
std::uint64_t gpu_adaptive_prefix_header_bytes(std::uint32_t decoded_len) {
    return checked_add_u64(kGpuAdaptivePrefixCodebookBytes, gpu_prefix_table_bytes(decoded_len),
                           "GPU adaptive prefix header size overflows");
}

// Purpose: Bound the offset-table bytes required by one dictionary block.
// Inputs: `decoded_len` is the block's declared uncompressed length.
// Outputs: Returns the table byte count or throws before arithmetic overflow.
std::uint64_t gpu_dictionary_table_bytes(std::uint32_t decoded_len) {
    const auto segment_count =
        (static_cast<std::uint64_t>(decoded_len) + kGpuDictionarySegmentBytes - 1U) / kGpuDictionarySegmentBytes;
    return checked_add_u64(segment_count, 1U, "GPU dictionary segment count overflows") * sizeof(std::uint32_t);
}

// Purpose: Validate the shared archive block kind and decoded-length invariants.
// Inputs: `entry` supplies the user-facing archive path and `block` is one parsed descriptor.
// Outputs: Returns normally for a supported non-empty bounded block; throws `ArchiveError` otherwise.
void validate_block_header_metadata(const ArchiveEntry& entry, const BlockDescriptor& block) {
    if (minimum_archive_version_for_kind(block.kind) == 0U) {
        throw ArchiveError("archive block has unknown encoding kind");
    }
    if (block.uncompressed_len == 0) {
        throw ArchiveError("archive block has zero decoded length: " + entry.path);
    }
    if (block.uncompressed_len > kMaxArchiveBlockBytes) {
        throw ArchiveError("archive block exceeds FlitzZip block size limit: " + entry.path);
    }
}

// Purpose: Reject sparse or overlapping payload block offsets before payload decoding.
// Inputs: `entry`, `block`, and `expected_offset` describe the parsed payload stream cursor.
// Outputs: Returns normally when the block begins at the cursor; throws `ArchiveError` otherwise.
void require_dense_payload_offset(const ArchiveEntry& entry, const BlockDescriptor& block,
                                  std::uint64_t expected_offset, std::string_view label) {
    if (block.encoded_offset != expected_offset) {
        throw ArchiveError(std::string(label) + " block payload is sparse or overlapping: " + entry.path);
    }
}

// Purpose: Admit canonical byte-plane outer metadata and its dense payload extent.
// Inputs: One parsed entry/block and the already bounded running payload cursor.
// Outputs: Returns the next cursor or throws before reading frame bytes.
static std::uint64_t validate_byte_plane_payload_metadata(const ArchiveEntry& entry, const BlockDescriptor& block,
                                                          std::uint64_t payload_cursor) {
    const auto minimum = block.kind == BlockKind::GpuBytePlaneContexts
                             ? kGpuBytePlaneHeaderBytes + 2U * kGpuBytePlaneContextRecordBytes
                             : kGpuBytePlaneHeaderBytes;
    if (block.fill_value != 0U || block.encoded_len < minimum || block.encoded_len >= block.uncompressed_len) {
        throw ArchiveError("GPU byte-plane block metadata is invalid");
    }
    require_dense_payload_offset(entry, block, payload_cursor, "GPU byte-plane");
    return checked_add_u64(payload_cursor, block.encoded_len, "GPU byte-plane block payload size overflows");
}

// Purpose: Admit a CPU compression descriptor against its complete native payload window.
// Inputs: Entry, CPU-compressed block and the dense payload cursor.
// Outputs: Exact next payload cursor, preserving the format-specific diagnostics.
std::uint64_t validate_cpu_compressed_payload_metadata(const ArchiveEntry& entry, const BlockDescriptor& block,
                                                       std::uint64_t payload_cursor) {
    switch (block.kind) {
    case BlockKind::Deflate:
        if (block.encoded_len == 0 || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("deflate block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "deflate");
        return checked_add_u64(payload_cursor, block.encoded_len, "deflate block payload size overflows");
    case BlockKind::CpuZstd:
        if (block.encoded_len == 0 || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("Zstandard block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "Zstandard");
        return checked_add_u64(payload_cursor, block.encoded_len, "Zstandard block payload size overflows");
    case BlockKind::CpuLzma2:
        validate_native_lzma2_descriptor(block);
        require_dense_payload_offset(entry, block, payload_cursor, "LZMA2");
        return checked_add_u64(payload_cursor, block.encoded_len, "LZMA2 block payload size overflows");
    case BlockKind::CpuPpmd:
        validate_native_ppmd_descriptor(block);
        require_dense_payload_offset(entry, block, payload_cursor, "PPMd");
        return checked_add_u64(payload_cursor, block.encoded_len, "PPMd block payload size overflows");
    case BlockKind::CpuStructured:
        structured::validate_compact_descriptor(block);
        require_dense_payload_offset(entry, block, payload_cursor, "structured CPU");
        return checked_add_u64(payload_cursor, block.encoded_len, "structured CPU payload size overflows");
    default:
        throw ArchiveError("unsupported CPU compression kind");
    }
}

// Purpose: Validate one block's payload-specific metadata and advance the dense payload cursor.
// Inputs: `entry`, `block`, and `payload_cursor` describe one parsed block and the current payload byte position.
// Outputs: Returns the next payload cursor; throws `ArchiveError` when metadata is inconsistent or oversized.
std::uint64_t validate_block_payload_metadata(const ArchiveEntry& entry, const BlockDescriptor& block,
                                              std::uint64_t payload_cursor) {
    switch (block.kind) {
    case BlockKind::Fill:
        if (block.encoded_len != 0) {
            throw ArchiveError("fill block contains payload bytes");
        }
        return payload_cursor;
    case BlockKind::Raw:
        if (block.encoded_len != block.uncompressed_len) {
            throw ArchiveError("raw block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "raw");
        return checked_add_u64(payload_cursor, block.encoded_len, "raw block payload size overflows");
    case BlockKind::Deflate:
    case BlockKind::CpuZstd:
    case BlockKind::CpuStructured:
    case BlockKind::CpuLzma2:
    case BlockKind::CpuPpmd:
        return validate_cpu_compressed_payload_metadata(entry, block, payload_cursor);
    case BlockKind::Pattern:
        if (block.encoded_len < 2 || block.encoded_len > kMaxGpuPatternBytes ||
            block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU pattern block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU pattern");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU pattern block payload size overflows");
    case BlockKind::GpuPrefix: {
        const auto table_bytes = gpu_prefix_table_bytes(block.uncompressed_len);
        if (block.encoded_len <= table_bytes || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU prefix block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU prefix");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU prefix block payload size overflows");
    }
    case BlockKind::GpuAdaptivePrefix: {
        const auto header_bytes = gpu_adaptive_prefix_header_bytes(block.uncompressed_len);
        if (block.encoded_len <= header_bytes || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU adaptive prefix block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU adaptive prefix");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU adaptive prefix block payload size overflows");
    }
    case BlockKind::GpuHuffman: {
        const auto header_bytes =
            checked_add_u64(kGpuHuffmanLookupBytes, gpu_prefix_table_bytes(block.uncompressed_len),
                            "GPU Huffman header size overflows");
        if (block.encoded_len <= header_bytes || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU Huffman block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU Huffman");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU Huffman block payload size overflows");
    }
    case BlockKind::GpuDictionary: {
        const auto table_bytes = gpu_dictionary_table_bytes(block.uncompressed_len);
        if (block.encoded_len <= table_bytes || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU dictionary block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU dictionary");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU dictionary block payload size overflows");
    }
    case BlockKind::GpuCompound:
        if (block.encoded_len < 8U || block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU compound block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU compound");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU compound block payload size overflows");
    case BlockKind::GpuBytePlane:
    case BlockKind::GpuBytePlaneContexts:
        return validate_byte_plane_payload_metadata(entry, block, payload_cursor);
    case BlockKind::GpuSparsePattern:
    case BlockKind::GpuLongSparsePattern:
        if (block.encoded_len < kSparsePatternHeaderBytes + 2U + kSparsePatternPatchBytes ||
            block.encoded_len >= block.uncompressed_len) {
            throw ArchiveError("GPU sparse pattern block metadata is invalid");
        }
        require_dense_payload_offset(entry, block, payload_cursor, "GPU sparse pattern");
        return checked_add_u64(payload_cursor, block.encoded_len, "GPU sparse pattern block payload size overflows");
    }
    throw ArchiveError("archive block has unknown encoding kind");
}

// Purpose: Accumulate exact CPU portfolio extent and worker counts for decode admission.
// Inputs: One admitted descriptor and accumulating archive or selected-member summary.
// Outputs: Counts structured/LZMA2/PPMd blocks; archive-wide descriptor limits bound the counters.
void accumulate_cpu_archive_extent(const BlockDescriptor& block, ArchiveValidationSummary& summary) {
    if (block.kind == BlockKind::CpuStructured) {
        summary.structured_decoded_bytes += block.uncompressed_len;
        ++summary.structured_blocks;
    } else if (block.kind == BlockKind::CpuLzma2) {
        ++summary.lzma2_blocks;
    } else if (block.kind == BlockKind::CpuPpmd) {
        ++summary.ppmd_blocks;
        summary.largest_ppmd_block_bytes = std::max(summary.largest_ppmd_block_bytes, block.uncompressed_len);
    }
}

// Purpose: Validate archive entry metadata before decoding or extraction.
// Inputs: `entry` is parsed archive metadata.
// Outputs: Returns the largest decoded block length after checking all entry and block geometry.
std::uint64_t validate_entry_metadata(const ArchiveEntry& entry, const ProgressCheckpoint& checkpoint,
                                      ArchiveValidationSummary& summary) {
    (void)normalize_archive_path_key(entry.path);
    if (entry.directory) {
        if (entry.uncompressed_size != 0 || entry.payload_size != 0 || !entry.blocks.empty()) {
            throw ArchiveError("directory entry has payload metadata: " + entry.path);
        }
        return 0;
    }
    std::uint64_t raw_payload_cursor = 0;
    std::uint64_t decoded_bytes = 0;
    std::uint64_t largest_decoded_block = 0;
    for (std::size_t i = 0; i < entry.blocks.size(); ++i) {
        if (i % kBlockMetadataCheckpointStride == 0) {
            invoke_archive_checkpoint(checkpoint);
        }
        const auto& block = entry.blocks[i];
        validate_block_header_metadata(entry, block);
        raw_payload_cursor = validate_block_payload_metadata(entry, block, raw_payload_cursor);
        accumulate_cpu_archive_extent(block, summary);
        decoded_bytes = checked_add_u64(decoded_bytes, block.uncompressed_len, "entry block sizes overflow");
        largest_decoded_block = std::max<std::uint64_t>(largest_decoded_block, block.uncompressed_len);
    }
    if (entry.packed) {
        validate_packed_member_geometry(entry);
        summary.largest_packed_group_bytes =
            std::max(summary.largest_packed_group_bytes, entry.blocks.front().uncompressed_len);
    } else if (decoded_bytes != entry.uncompressed_size) {
        throw ArchiveError("entry block sizes do not match uncompressed size: " + entry.path);
    }
    if (raw_payload_cursor != entry.payload_size) {
        throw ArchiveError("entry payload size does not match raw block metadata: " + entry.path);
    }
    return largest_decoded_block;
}

// Purpose: Validate an archive index and summarize decode memory requirements.
// Inputs: `index` is parsed untrusted archive metadata from a FLZIP archive.
// Outputs: Returns the decoded extent, largest block size and whether payloads may be shared.
ArchiveValidationSummary validate_archive_index_metadata(const ArchiveIndex& index,
                                                         const ProgressCheckpoint& checkpoint) {
    ArchiveValidationSummary summary;
    std::vector<BorrowedArchivePathValidationEntry> path_entries;
    path_entries.reserve(index.entries.size());
    std::uint64_t previous_payload_end = 0;
    for (const auto& entry : index.entries) {
        invoke_archive_checkpoint(checkpoint);
        summary.largest_decoded_block_bytes =
            std::max(summary.largest_decoded_block_bytes, validate_entry_metadata(entry, checkpoint, summary));
        path_entries.push_back(BorrowedArchivePathValidationEntry{
            .path = std::cref(entry.path),
            .directory = entry.directory,
            .encoding = ArchivePathEncoding::Utf8,
        });
        summary.total_uncompressed_bytes = checked_add_extracted_output_bytes(
            summary.total_uncompressed_bytes, entry.uncompressed_size, "archive uncompressed size");
        if (entry.payload_size != 0) {
            summary.may_share_payloads |= entry.payload_offset < previous_payload_end;
            previous_payload_end = entry.payload_offset + entry.payload_size;
        }
    }
    validate_borrowed_archive_path_set(path_entries);
    return summary;
}

// One counter for every value of the single-byte wire kind. Archive admission bounds the total to kMaxArchiveBlocks.
using FlzipMethodCounts = std::array<std::uint32_t, 256>;

// Purpose: Admit composition stages before allocating decode work or publishing files.
// Inputs: `entries` contains admitted metadata. `reader`, `archive_size`, and `version` identify its source.
// Outputs: Checks fixed headers and optionally fills `method_counts`. Reads at most 52 bytes per composition.
void validate_archive_payload_headers(ArchivePayloadReader& reader, std::span<const ArchiveEntry> entries,
                                      std::uint64_t archive_size, std::uint32_t version,
                                      const ProgressCheckpoint& checkpoint,
                                      FlzipMethodCounts* method_counts = nullptr) {
    std::array<std::byte, kMaxEncodedBlockVersionPrefixBytes> prefix{};
    std::optional<PackedGroupIdentity> inspected_group;
    for (const auto& entry : entries) {
        invoke_archive_checkpoint(checkpoint);
        bool already_inspected = false;
        if (entry.packed) {
            const auto group = packed_group_identity(entry);
            already_inspected = inspected_group == group;
            inspected_group = group;
        } else if (entry.uncompressed_size != 0U) {
            inspected_group.reset();
        }
        for (std::size_t i = 0; i < entry.blocks.size(); ++i) {
            if (i % kBlockMetadataCheckpointStride == 0) {
                invoke_archive_checkpoint(checkpoint);
            }
            const auto& block = entry.blocks[i];
            if (method_counts) {
                ++(*method_counts)[static_cast<std::uint8_t>(block.kind)];
            }
            const auto bytes = std::min<std::size_t>(encoded_block_version_prefix_bytes(block.kind), block.encoded_len);
            if (bytes == 0U || already_inspected) {
                continue;
            }
            const auto offset = payload_window_offset(entry, archive_size, block.encoded_offset, block.encoded_len);
            const auto window = std::span(prefix).first(bytes);
            reader.read(offset, window);
            if (minimum_archive_version_for_encoded_header(block, window) > version) {
                throw ArchiveError("archive composition stage is not supported by its version");
            }
        }
    }
}

struct ValidatedArchiveIndex {
    ArchiveIndex index;
    ArchiveValidationSummary validation;
};

// Purpose: Admit archive-wide paths, extents and block geometry.
// Inputs: `input` is the open archive. `checkpoint` observes cancellable metadata work.
// Outputs: Returns owned archive metadata and its resource summary. This pass reads index bytes.
ValidatedArchiveIndex read_validated_index_metadata(std::ifstream& input, const NativeFooter& footer,
                                                    const ProgressCheckpoint& checkpoint) {
    auto index = read_index_from_file(input, footer, checkpoint);
    const auto validation = validate_archive_index_metadata(index, checkpoint);
    return {.index = std::move(index), .validation = validation};
}

// Purpose: Admit the full archive's metadata and fixed payload headers.
// Inputs: `input` and `reader` share the open source of size `archive_size`. `checkpoint` observes cancellable work.
// Outputs: Returns owned metadata and a resource summary, and optionally fills `method_counts`.
ValidatedArchiveIndex read_validated_index_from_file(std::ifstream& input, ArchivePayloadReader& reader,
                                                     std::uint64_t archive_size, const NativeFooter& footer,
                                                     const ProgressCheckpoint& checkpoint = {},
                                                     FlzipMethodCounts* method_counts = nullptr) {
    auto admitted = read_validated_index_metadata(input, footer, checkpoint);
    validate_archive_payload_headers(reader, admitted.index.entries, archive_size, admitted.index.version, checkpoint,
                                     method_counts);
    return admitted;
}

// Purpose: Size the decode window and progress totals for a selected file.
// Inputs: `entry` is an admitted regular file. `checkpoint` observes descriptor traversal.
// Outputs: Returns the file's decoded extent and its largest block size.
ArchiveValidationSummary summarize_archive_file(const ArchiveEntry& entry, const ProgressCheckpoint& checkpoint) {
    ArchiveValidationSummary summary{.total_uncompressed_bytes = entry.uncompressed_size};
    if (entry.packed) {
        summary.largest_packed_group_bytes = entry.blocks.front().uncompressed_len;
    }
    for (std::size_t i = 0; i < entry.blocks.size(); ++i) {
        if (i % kBlockMetadataCheckpointStride == 0) {
            invoke_archive_checkpoint(checkpoint);
        }
        summary.largest_decoded_block_bytes =
            std::max<std::uint64_t>(summary.largest_decoded_block_bytes, entry.blocks[i].uncompressed_len);
        accumulate_cpu_archive_extent(entry.blocks[i], summary);
    }
    return summary;
}

// Purpose: Resolve whether native archive work can use CPU-only scheduling.
// Inputs: `force_cpu` and `require_gpu` carry the requested backend policy. The build flag describes this binary.
// Outputs: Returns true for forced CPU and automatic operations in CPU-only builds.
bool cpu_only_archive_backend(bool force_cpu, bool require_gpu) {
    return force_cpu || (!FLITZZIP_ENABLE_HIP && !require_gpu);
}

// Purpose: Resolve the decode window used for memory budgeting and block grouping.
// Inputs: `options` contains the caller-requested chunk size and `summary` contains validated archive block
// requirements. Outputs: Returns a window large enough for any single block while honoring larger caller chunk sizes.
std::uint64_t resolve_decode_window_bytes(const ExtractOptions& options, const ArchiveValidationSummary& summary) {
    return std::max<std::uint64_t>(options.chunk_size, summary.largest_decoded_block_bytes);
}

// Purpose: Append the native FLZIP footer after the serialized index.
// Inputs: `output` is positioned after the index and `index` contains the index offset and size.
// Outputs: Writes the footer magic, version, index offset, and index size to `output`.
void write_flzip_footer(std::ofstream& output, const ArchiveIndex& index) {
    write_u32(output, kFlitzZipFooterMagic);
    write_u32(output, index.version);
    write_u64(output, index.index_offset);
    write_u64(output, index.index_size);
}

// Purpose: Write one completed encode result into the archive output stream and entry metadata.
// Inputs: `chunk_result` owns codec output, `entry` receives block descriptors and `output` receives payload bytes.
// `stats` tracks backend use. The other references accumulate offsets, count, version and CRC.
// Outputs: Mutates archive payload, entry blocks, version, CRC, counters, and stats; throws on failed writes or
// block-count limits.
void write_encoded_chunk(const EncodedArchiveChunk& chunk_result, ArchiveEntry& entry, std::ofstream& output,
                         OperationStats& stats, std::uint64_t& payload_written, std::uint64_t& archive_block_count,
                         std::uint32_t& archive_version, std::uint32_t& crc) {
    const auto& encoded = chunk_result.encoded;
    crc = crc32_combine(crc, chunk_result.crc32, chunk_result.uncompressed_size);
    stats.gpu_used = stats.gpu_used || encoded.gpu_used;
    if (encoded.blocks.size() > kMaxBlocksPerEntry - entry.blocks.size()) {
        throw ArchiveError("file requires too many archive blocks: " + entry.path);
    }
    if (encoded.blocks.size() > kMaxArchiveBlocks - archive_block_count) {
        throw ArchiveError("archive requires too many total blocks");
    }
    archive_block_count += encoded.blocks.size();
    for (auto block : encoded.blocks) {
        const auto inspected = inspect_encoded_block_version(block, encoded.payload);
        archive_version = std::max(archive_version, inspected.minimum_version);
        block.encoded_offset = checked_add_u64(block.encoded_offset, payload_written, "archive block offset overflows");
        entry.blocks.push_back(block);
    }
    if (!encoded.payload.empty()) {
        output.write(reinterpret_cast<const char*>(encoded.payload.data()),
                     static_cast<std::streamsize>(encoded.payload.size()));
        if (!output) {
            throw ArchiveError("failed to write archive payload");
        }
        payload_written = checked_add_u64(payload_written, encoded.payload.size(), "archive payload size overflows");
    }
}

// Purpose: Encode one bounded FLZIP chunk and retain its source CRC.
// Inputs: `chunk` transfers uncompressed bytes. `options` selects the codec and admitted worker count.
// Outputs: Returns encoded blocks, payload bytes, CRC and decoded byte count or propagates a codec failure.
EncodedArchiveChunk encode_archive_chunk(std::vector<std::byte> chunk, const GpuCodecOptions& options) {
    const auto chunk_size = chunk.size();
    auto encoded = encode_owned_chunk(std::move(chunk), options);
    if (!encoded.source_crc32_available) {
        throw ArchiveError("owned archive encode did not return a source CRC");
    }
    const auto crc = encoded.source_crc32;
    return {.encoded = std::move(encoded), .crc32 = crc, .uncompressed_size = chunk_size};
}

// Purpose: Describe a previously encoded extent under the current file's own archive name.
// Inputs: `original` is the index entry for an exact byte match and `entry` supplies the current file metadata.
// Outputs: Copies the checked extent, CRC and block descriptors, and accounts for the new index records.
void reuse_archive_payload(const ArchiveEntry& original, ArchiveEntry& entry, std::uint64_t& archive_block_count) {
    if (original.blocks.size() > kMaxArchiveBlocks - archive_block_count) {
        throw ArchiveError("archive requires too many total blocks");
    }
    entry.payload_offset = original.payload_offset;
    entry.payload_size = original.payload_size;
    entry.crc32 = original.crc32;
    entry.blocks = original.blocks;
    archive_block_count += entry.blocks.size();
}

// Purpose: Position the current regular source at an exact byte offset.
// Inputs: Open source stream and a nonnegative file-relative offset.
// Outputs: Leaves the stream positioned or throws on an unavailable extent.
void seek_reuse_source(std::ifstream& input, std::uint64_t offset) {
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError("deduplication source offset exceeds stream position range");
    }
    input.clear();
    input.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    if (!input) {
        throw ArchiveError("cannot position deduplication source");
    }
}

// Purpose: Shortlist large files without reading their complete contents twice on ordinary misses.
// Inputs: Open source with an admitted size of at least one native minimum block.
// Outputs: Three sample CRCs and size; restores the source to its beginning.
ArchiveStreamSample sample_reuse_source(std::ifstream& input, std::uint64_t size) {
    std::array<std::byte, 64> bytes;
    const auto tail = size - bytes.size();
    const std::array offsets{std::uint64_t{0U}, tail / 2U, tail};
    ArchiveStreamSample sample{.size = size};
    for (std::size_t i = 0U; i < offsets.size(); ++i) {
        seek_reuse_source(input, offsets[i]);
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(input.gcount()) != bytes.size()) {
            throw ArchiveError("deduplication source ended while sampling");
        }
        sample.crc[i] = crc32(bytes);
    }
    seek_reuse_source(input, 0U);
    return sample;
}

// Purpose: Reject sampled near matches using the actual complete source checksum.
// Inputs: Source at its beginning, exact extent, bounded block size and cancellation checkpoint.
// Outputs: Independent source CRC; restores the input position without advancing published progress.
std::uint32_t checksum_reuse_source(std::ifstream& input, std::uint64_t size, std::uint32_t block_size,
                                    const ProgressCheckpoint& checkpoint) {
    std::uint32_t crc = 0U;
    std::vector<std::byte> chunk;
    while (size != 0U) {
        invoke_archive_checkpoint(checkpoint);
        const auto want = std::min<std::uint64_t>(size, block_size);
        chunk = read_file_chunk(input, want, std::move(chunk));
        if (chunk.size() != want) {
            throw ArchiveError("deduplication source ended while checksumming");
        }
        crc = crc32(chunk, crc);
        size -= want;
    }
    seek_reuse_source(input, 0U);
    return crc;
}

// Purpose: Establish complete byte equality with an earlier physical archive extent.
// Inputs: Current source at its start, flushed private archive, earlier entry, and fixed CPU policy.
// Outputs: True only after all source and decoded bytes match; rewinds on a mismatch.
bool compare_reuse_source(std::ifstream& input, const std::filesystem::path& staging_path, std::uint64_t archive_size,
                          const ArchiveEntry& original, std::uint32_t block_size,
                          const ProgressCheckpoint& checkpoint) {
    std::ifstream staged(staging_path, std::ios::binary);
    if (!staged) {
        throw ArchiveError("cannot read private archive for streaming deduplication");
    }
    ArchivePayloadReader reader(staged);
    const GpuCodecOptions decode_options{.require_gpu = false, .force_cpu = true, .block_size = block_size};
    auto remaining = original.uncompressed_size;
    std::vector<std::byte> chunk;
    for (const auto& block : original.blocks) {
        invoke_archive_checkpoint(checkpoint);
        if (block.uncompressed_len == 0U || block.uncompressed_len > remaining || block.uncompressed_len > block_size) {
            throw ArchiveError("streaming deduplication candidate has an invalid block extent");
        }
        auto window =
            read_entry_decode_window(reader, original, archive_size, std::span(&block, 1U), block.uncompressed_len);
        const auto decoded = restore_archive_window(window, decode_options);
        chunk = read_file_chunk(input, block.uncompressed_len, std::move(chunk));
        if (chunk.size() != block.uncompressed_len) {
            throw ArchiveError("deduplication source ended while comparing");
        }
        if (!std::ranges::equal(chunk, decoded.bytes())) {
            seek_reuse_source(input, 0U);
            return false;
        }
        remaining -= block.uncompressed_len;
    }
    if (remaining != 0U) {
        throw ArchiveError("streaming deduplication candidate has an incomplete decoded extent");
    }
    return true;
}

// Purpose: Resolve one file's encode policy against the admitted aggregate pipeline budget.
// Inputs: Create options, pipeline budget, file window count, telemetry and live progress observer.
// Outputs: Backend options owning the optional trial checkpoint for the synchronous file operation.
GpuCodecOptions make_file_encode_options(const CompressOptions& options, const PipelineBudget& budget,
                                         std::uint64_t entry_chunks, const std::shared_ptr<GpuTelemetry>& gpu_telemetry,
                                         ProgressState& progress, const ProgressCallback& progress_callback) {
    return GpuCodecOptions{
        .require_gpu = options.gpu_required,
        .force_cpu = options.force_cpu,
        .block_size = options.block_size,
        .worker_count = resolve_codec_worker_count(budget, entry_chunks),
        .compression_level = options.compression_level,
        .compression_mode = options.compression_mode,
        .encode_checkpoint = options.compression_mode != NativeCompressionMode::Standard
                                 ? make_cancellation_checkpoint(progress, progress_callback)
                                 : ProgressCheckpoint{},
        .telemetry = gpu_telemetry,
    };
}

// Purpose: Compress one regular manifest file into a FLZIP entry while keeping memory bounded.
// Inputs: `manifest_entry` identifies the source file, `options` and `budget` bound chunking and concurrency,
// `gpu_telemetry` receives HIP metrics, `output` receives payload bytes, `entry` receives metadata, `stats` records
// telemetry, `archive_block_count` tracks global limits, and `progress_callback` receives progress. Outputs: Mutates
// `entry`, `stats`, `archive_block_count`, `archive_version`, and archive payload; throws on read, encode, write, or
// resource-limit failure. For optional reuse, `index` holds previous entries, `reuse` owns snapshots, and
// `stream_reuse` holds bounded hints for the private archive at `staging_path`.
void compress_manifest_file_entry(const ManifestEntry& manifest_entry, const CompressOptions& options,
                                  const PipelineBudget& budget, const std::shared_ptr<GpuTelemetry>& gpu_telemetry,
                                  std::ofstream& output, ArchiveEntry& entry, OperationStats& stats,
                                  std::uint64_t& archive_block_count, std::uint32_t& archive_version,
                                  ProgressState& progress, const ProgressCallback& progress_callback,
                                  const ArchiveIndex& index, ArchiveFileReuse* reuse, ArchiveStreamReuse* stream_reuse,
                                  const std::filesystem::path& staging_path) {
    const auto source_lock = lock_manifest_source(manifest_entry);
    auto input_buffer = make_file_stream_buffer(manifest_entry.size);
    std::ifstream input;
    configure_file_stream_buffer(input, input_buffer);
    input.open(manifest_entry.source_path, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open source file: " + path_diagnostic_utf8(manifest_entry.source_path));
    }

    const auto entry_chunks = count_stream_windows(manifest_entry.size, options.chunk_size);
    const auto gpu_options =
        make_file_encode_options(options, budget, entry_chunks, gpu_telemetry, progress, progress_callback);

    std::uint64_t remaining = manifest_entry.size;
    std::uint64_t payload_written = 0;
    std::uint32_t crc = 0;
    const bool inline_encode = cpu_only_archive_backend(options.force_cpu, options.gpu_required) &&
                               (entry_chunks == 1U || budget.inflight_chunks == 1U);
    const bool reusable = reuse && entry_chunks == 1U && reuse->accepts(entry.uncompressed_size);
    const bool recycle_source = inline_encode && entry_chunks > 1U && options.force_cpu && !options.gpu_required;
    std::vector<std::byte> recycled_input;
    std::optional<ArchiveStreamSample> stream_sample;
    if (stream_reuse && !reusable && entry.uncompressed_size >= kMinArchiveBlockBytes) {
        const auto checkpoint = make_cancellation_checkpoint(progress, progress_callback);
        stream_sample = sample_reuse_source(input, entry.uncompressed_size);
        if (stream_reuse->has_sample(*stream_sample)) {
            const auto source_crc =
                checksum_reuse_source(input, entry.uncompressed_size, options.block_size, checkpoint);
            if (const auto previous = stream_reuse->find(*stream_sample, source_crc)) {
                output.flush();
                if (!output) {
                    throw ArchiveError("cannot flush private archive for streaming deduplication");
                }
                if (compare_reuse_source(input, staging_path, entry.payload_offset, index.entries[*previous],
                                         options.block_size, checkpoint)) {
                    progress.add_bytes(entry.uncompressed_size);
                    publish_progress(progress, progress_callback);
                    reuse_archive_payload(index.entries[*previous], entry, archive_block_count);
                    return;
                }
            }
        }
    }
    std::deque<std::future<EncodedArchiveChunk>> pending;
    const auto write_chunk = [&](const EncodedArchiveChunk& result) {
        write_encoded_chunk(result, entry, output, stats, payload_written, archive_block_count, archive_version, crc);
    };
    const auto flush_one = [&] {
        auto result = pending.front().get();
        pending.pop_front();
        write_chunk(result);
    };
    while (remaining > 0) {
        const auto want = std::min<std::uint64_t>(remaining, options.chunk_size);
        auto chunk =
            recycle_source ? read_file_chunk(input, want, std::move(recycled_input)) : read_file_chunk(input, want);
        if (chunk.empty() && want != 0) {
            throw ArchiveError("source file ended unexpectedly: " + path_diagnostic_utf8(manifest_entry.source_path));
        }
        const auto chunk_bytes = chunk.size();
        if (!inline_encode) {
            pending.push_back(std::async(std::launch::async, encode_archive_chunk, std::move(chunk), gpu_options));
        }
        remaining -= chunk_bytes;
        progress.add_bytes(chunk_bytes);
        publish_progress(progress, progress_callback);
        if (reusable) {
            if (remaining != 0) {
                throw ArchiveError("source file ended unexpectedly: " +
                                   path_diagnostic_utf8(manifest_entry.source_path));
            }
            if (const auto previous = reuse->find(chunk)) {
                reuse_archive_payload(index.entries[*previous], entry, archive_block_count);
                return;
            }
            // Preserve the exact candidate without copying its input. For
            // all-raw output, reclaim the original allocation after writing.
            auto snapshot = encode_snapshot_chunk_cpu(chunk, cpu_archive_codec_options(gpu_options));
            if (!snapshot.encoded.source_crc32_available) {
                throw ArchiveError("retained snapshot encode did not return a source CRC");
            }
            const auto source_crc = snapshot.encoded.source_crc32;
            EncodedArchiveChunk result{
                .encoded = std::move(snapshot.encoded), .crc32 = source_crc, .uncompressed_size = chunk_bytes};
            write_chunk(result);
            if (payload_written != 0) {
                reuse->remember(snapshot.source_transferred ? std::move(result.encoded.payload) : std::move(chunk),
                                index.entries.size());
            }
        } else if (inline_encode) {
            auto result = encode_archive_chunk(std::move(chunk), gpu_options);
            write_chunk(result);
            // Ordinary owned CPU encoding already transfers an all-raw
            // input allocation into its payload. Reuse it for the next read,
            // but leave compressed-source allocation lifetimes unchanged.
            if (recycle_source && remaining != 0U && result.encoded.payload.size() == chunk_bytes &&
                std::ranges::all_of(result.encoded.blocks,
                                    [](const BlockDescriptor& block) { return block.kind == BlockKind::Raw; })) {
                recycled_input = std::move(result.encoded.payload);
            }
        } else if (pending.size() >= budget.inflight_chunks) {
            flush_one();
        }
    }
    while (!pending.empty()) {
        flush_one();
    }
    entry.payload_size = payload_written;
    entry.crc32 = crc;
    if (stream_sample && payload_written != 0U) {
        stream_reuse->remember(*stream_sample, crc, index.entries.size());
    }
}

// Purpose: Admit one explicit history profile and its exact ordinary incumbent.
// Inputs: Validated create options. Outputs: Returns for the declared CPU-only profile or throws.
void validate_history_create_options(const CompressOptions& options) {
    if (!options.force_cpu || options.gpu_required || !options.compact_index) {
        throw ArchiveError("CPU history requires explicit CPU-only compression and compact index fallback");
    }
    switch (options.history_profile) {
    case NativeHistoryProfile::Practical:
        if (options.pack_small_files || !options.deduplicate || !options.deduplicate_streaming ||
            options.compression_mode != NativeCompressionMode::Standard) {
            throw ArchiveError("practical CPU history requires standard streaming deduplication fallback");
        }
        return;
    case NativeHistoryProfile::Density:
        if (!options.pack_small_files || options.deduplicate || !native_mode_uses_cpu_ppmd(options.compression_mode)) {
            throw ArchiveError("CPU history requires explicit packed density and compact index fallback");
        }
        return;
    }
    throw ArchiveError("unknown CPU history profile");
}

// Purpose: Admit native creation geometry, backend and file-reuse policy before input or publication work.
// Inputs: Caller-provided create options.
// Outputs: Returns after validation or throws the existing specific policy diagnostic.
void validate_native_create_options(const CompressOptions& options) {
    validate_archive_options(options.chunk_size, options.block_size, options.worker_count, options.max_inflight_chunks);
    validate_native_compression_policy(options.compression_mode, options.compression_level, options.gpu_required,
                                       options.force_cpu);
    if (options.history) {
        validate_history_create_options(options);
    } else if (options.history_profile != NativeHistoryProfile::Density) {
        throw ArchiveError("history profile requires explicit CPU history creation");
    }
    if (options.compact_index && (!options.force_cpu || options.gpu_required)) {
        throw ArchiveError("compact index requires explicit CPU-only FLZIP creation");
    }
    if (options.pack_small_files && (!options.force_cpu || options.gpu_required ||
                                     !native_mode_uses_cpu_ppmd(options.compression_mode) || options.deduplicate)) {
        throw ArchiveError("CPU packed mode requires CPU density and excludes deduplication");
    }
    switch (options.packed_cold_profile) {
    case NativePackedColdProfile::Legacy:
        break;
    case NativePackedColdProfile::P0V1:
    case NativePackedColdProfile::P1V1:
    case NativePackedColdProfile::P2V1:
        if (!options.pack_small_files || !options.verify_after_write || options.history || options.compact_index) {
            throw ArchiveError(
                "packed cold V1 requires explicit CPU packing and readback without history or compact index");
        }
        break;
    default:
        throw ArchiveError("unknown packed cold profile");
    }
    if (options.deduplicate && !options.force_cpu) {
        throw ArchiveError("FLZIP deduplication requires forced CPU compression");
    }
    if (options.deduplication_cache_bytes != 0U && !options.deduplicate) {
        throw ArchiveError("deduplication cache requires --deduplicate");
    }
    if (options.deduplicate_streaming && !options.deduplicate) {
        throw ArchiveError("streaming deduplication requires --deduplicate");
    }
    (void)admit_backend_intent(options.gpu_required, options.force_cpu);
}

// Purpose: Encode the admitted manifest in its stable order with independent, batch or packed payload ownership.
// Inputs: Original manifest, resolved CPU/codec policy and exclusive private archive/progress state.
// Outputs: True for a completed ordinary payload; false when its monotone lower bound proves history wins.
// Local reuse caches release on either return.
bool compress_manifest_entries(const Manifest& manifest, const CompressOptions& options, const PipelineBudget& budget,
                               const std::shared_ptr<GpuTelemetry>& gpu_telemetry, std::ofstream& output,
                               ArchiveIndex& index, OperationStats& stats, ProgressState& progress,
                               const ProgressCallback& progress_callback, const std::filesystem::path& staging_path,
                               std::optional<std::uint64_t> incumbent_minimum) {
    std::uint64_t archive_block_count = 0;
    if (options.packed_cold_profile != NativePackedColdProfile::Legacy) {
        if (incumbent_minimum) {
            throw ArchiveError("packed cold V1 cannot share a history incumbent");
        }
        stats.packed_cold = compress_manifest_packed_cold(manifest.entries, options, output, index, archive_block_count,
                                                          progress, progress_callback, gpu_telemetry);
        return true;
    }
    std::optional<ArchiveFileReuse> reuse;
    std::unique_ptr<ArchiveStreamReuse> stream_reuse;
    if (options.deduplicate) {
        reuse.emplace(options.deduplication_cache_bytes);
        if (options.deduplicate_streaming) {
            stream_reuse = std::make_unique<ArchiveStreamReuse>();
        }
    }
    std::size_t entry_index = 0;
    while (entry_index < manifest.entries.size()) {
        if (progress.cancelled()) {
            throw ArchiveError("operation cancelled");
        }
        // A complete history candidate is already available. Ordinary payload
        // bytes can only grow and its index/footer are not yet written.
        if (incumbent_minimum && stream_position(output) >= *incumbent_minimum) {
            return false;
        }
        const auto remaining_entries = std::span(manifest.entries).subspan(entry_index);
        const auto packed_count = archive_packed_group_count(remaining_entries, options);
        if (packed_count != 0U) {
            compress_manifest_packed_group(remaining_entries.first(packed_count), options, output, index,
                                           archive_block_count, progress, progress_callback, gpu_telemetry);
            entry_index += packed_count;
            continue;
        }
        const auto batch_count = archive_encode_batch_count(remaining_entries, options);
        if (batch_count != 0) {
            compress_manifest_batch(remaining_entries.first(batch_count), options, output, index, stats,
                                    archive_block_count, progress, progress_callback, gpu_telemetry);
            entry_index += batch_count;
            continue;
        }
        const auto& manifest_entry = manifest.entries[entry_index];
        progress.set_current(manifest_entry.archive_path);
        publish_progress(progress, progress_callback);

        ArchiveEntry entry;
        entry.path = manifest_entry.archive_path;
        entry.directory = manifest_entry.directory;
        entry.uncompressed_size = manifest_entry.size;
        entry.payload_offset = stream_position(output);

        // Directories are represented in the index only; they never carry
        // payload blocks, CRCs, or archive data bytes.
        if (manifest_entry.directory) {
            index.entries.push_back(std::move(entry));
            progress.finish_entry();
            ++entry_index;
            continue;
        }

        compress_manifest_file_entry(manifest_entry, options, budget, gpu_telemetry, output, entry, stats,
                                     archive_block_count, index.version, progress, progress_callback, index,
                                     reuse ? &*reuse : nullptr, stream_reuse.get(), staging_path);
        index.entries.push_back(std::move(entry));
        progress.finish_entry();
        ++entry_index;
    }

    reuse.reset();
    stream_reuse.reset();
    return true;
}

// Purpose: Construct an optional complete history archive before writing its exact ordinary incumbent.
// Inputs: Admitted ordered source roots, manifest, CPU options and private parent output/progress.
// Outputs: Retained candidate transaction or an empty owner; resource fallback writes no candidate bytes.
std::unique_ptr<FilePublishTransaction>
prepare_history_candidate(const std::vector<std::string>& roots, const Manifest& manifest,
                          const CompressOptions& options, const std::filesystem::path& incumbent,
                          ProgressState& progress, const ProgressCallback& observer) {
    if (!options.history) {
        return {};
    }
    progress.set_note("Evaluating historical originals");
    publish_progress(progress, observer);
    auto candidate = std::make_unique<FilePublishTransaction>(incumbent);
    const auto checkpoint = make_cancellation_checkpoint(progress, observer);
    const auto policy =
        options.history_profile == NativeHistoryProfile::Practical
            ? HistoryCandidatePolicy{.prefix_effort = 9, .slab_mode = NativeCompressionMode::Standard, .slab_effort = 9}
            : HistoryCandidatePolicy{};
    if (!try_write_history_candidate(manifest, roots, options, candidate->staging_path(), checkpoint, policy)) {
        candidate.reset();
    }
    progress.set_note({});
    publish_progress(progress, observer);
    return candidate;
}

// Purpose: Derive the exact minimum incumbent satisfying both previous history promotion thresholds.
// Inputs: Complete candidate archive extent (bounded to the history source and recipe limits).
// Outputs: Smallest ordinary extent for which history saves at least 1% and 1024 bytes.
std::uint64_t history_minimum_incumbent(std::uint64_t history_bytes) {
    const auto percent = history_bytes / 99U + (history_bytes % 99U != 0U);
    return history_bytes + std::max<std::uint64_t>(1024U, percent);
}

// Purpose: Promote the complete history candidate against the same exact incumbent size threshold.
// Inputs: Candidate transaction and closed private ordinary payload/archive. Outputs: True if candidate replaces it.
bool promote_history_candidate(std::unique_ptr<FilePublishTransaction>& candidate,
                               const std::filesystem::path& incumbent) {
    if (!candidate) {
        return false;
    }
    const auto ordinary_bytes = regular_file_size(incumbent);
    const auto history_bytes = regular_file_size(candidate->staging_path());
    const bool selected = ordinary_bytes >= history_minimum_incumbent(history_bytes);
    if (selected) {
        candidate->commit(true);
    }
    candidate.reset();
    return selected;
}

// Purpose: Complete original logical progress after the already complete history candidate is proven to win.
// Inputs: Progress from the partial ordinary comparison and the original complete candidate.
// Outputs: Exactly completed logical byte/member counters, without counting the same source twice.
void complete_history_progress(ProgressState& progress, const ProgressCallback& observer) {
    const auto snapshot = progress.snapshot();
    progress.add_bytes(snapshot.total_bytes - snapshot.processed_bytes);
    for (auto i = snapshot.completed_entries; i < snapshot.total_entries; ++i) {
        progress.finish_entry();
    }
    progress.set_note("History candidate selected");
    publish_progress(progress, observer);
}

}  // namespace

ArchiveInventory inspect_flzip(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open archive: " + path_diagnostic_utf8(archive_path));
    }
    const auto footer = read_native_footer(input);
    if (footer.version == kFlitzZipHistoryVersion) {
        return inspect_history(read_history_index(input, footer.index_offset, footer.index_size, checkpoint),
                               source.size(), checkpoint);
    }
    FlzipMethodCounts method_counts{};
    ArchivePayloadReader reader(input);
    auto [index, validation] =
        read_validated_index_from_file(input, reader, source.size(), footer, checkpoint, &method_counts);
    invoke_archive_checkpoint(checkpoint);
    ArchiveInventory inventory{.archive_bytes = source.size(),
                               .declared_output_bytes = validation.total_uncompressed_bytes};
    auto& wire = inventory.flzip.emplace();
    wire.wire_version = index.version;
    wire.decoded_index_bytes = index.decoded_index_size;
    wire.stored_index_bytes = index.decoded_index_size == 0U ? 0U : index.index_size;
    wire.compact_index_lanes = index.compact_index_lanes;
    for (std::size_t id = 0; id < method_counts.size(); ++id) {
        if (method_counts[id] != 0U) {
            wire.block_methods.push_back({static_cast<std::uint8_t>(id), method_counts[id]});
        }
    }
    inventory.members.reserve(index.entries.size());
    for (auto& entry : index.entries) {
        invoke_archive_checkpoint(checkpoint);
        if (entry.packed) {
            ++wire.packed_members;
            wire.packed_groups += entry.packed->slice_offset == 0U;
        }
        entry.path = normalize_archive_path_key(entry.path);
        inventory.members.push_back({std::move(entry.path), entry.directory, entry.uncompressed_size});
    }
    return inventory;
}

OperationStats compress_flzip(const std::vector<std::filesystem::path>& sources,
                              const std::filesystem::path& output_archive, const CompressOptions& options,
                              const ProgressCallback& callback) {
    validate_native_create_options(options);
    // Worker callbacks complete within this operation and forward to the caller's original stateful target.
    auto progress_callback = borrow_archive_progress_callback(std::cref(callback));
    if (options.compression_mode != NativeCompressionMode::Standard) {
        progress_callback = serialize_progress_callback(progress_callback);
    }
    const auto budget =
        resolve_pipeline_budget(options.chunk_size, options.worker_count, options.max_inflight_chunks, &options);
    const auto gpu_telemetry = std::make_shared<GpuTelemetry>();
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(sources, output_archive);
    if (options.packed_cold_profile != NativePackedColdProfile::Legacy) {
        validate_archive_packed_cold_manifest(manifest.entries, options);
    }
    const auto history_roots = options.history ? resolve_history_roots(sources, manifest) : std::vector<std::string>{};
    ProgressState progress;
    progress.start(OperationKind::Compress, manifest.total_file_bytes, manifest.entries.size());

    FilePublishTransaction publication(output_archive);
    auto history_candidate = prepare_history_candidate(history_roots, manifest, options, publication.staging_path(),
                                                       progress, progress_callback);
    auto archive_output_buffer = make_file_stream_buffer();
    std::ofstream output;
    configure_file_stream_buffer(output, archive_output_buffer);
    output.open(publication.staging_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create archive: " + path_diagnostic_utf8(output_archive));
    }

    ArchiveIndex index;
    OperationStats stats;
    stats.input_bytes = manifest.total_file_bytes;
    stats.entries = manifest.entries.size();
    stats.workers = budget.workers;
    stats.inflight_chunks = budget.inflight_chunks;
    const auto incumbent_minimum =
        history_candidate
            ? std::optional(history_minimum_incumbent(regular_file_size(history_candidate->staging_path())))
            : std::nullopt;
    const bool ordinary_complete =
        compress_manifest_entries(manifest, options, budget, gpu_telemetry, output, index, stats, progress,
                                  progress_callback, publication.staging_path(), incumbent_minimum);
    publish_progress(progress, progress_callback);
    if (ordinary_complete) {
        index.index_offset = stream_position(output);
        if (!options.compact_index || !try_write_compact_archive_index(
                                          output, index, make_cancellation_checkpoint(progress, progress_callback))) {
            write_archive_index(output, index);
        }
        index.index_size = stream_position(output) - index.index_offset;
        write_flzip_footer(output, index);
    }
    output.flush();
    if (!output) {
        throw ArchiveError("failed to finalize archive");
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to close finalized archive");
    }
    const bool history_selected = promote_history_candidate(history_candidate, publication.staging_path());
    if (!ordinary_complete) {
        if (!history_selected) {
            throw ArchiveError("history incumbent lower bound differs");
        }
        complete_history_progress(progress, progress_callback);
    }
    stats.output_bytes = regular_file_size(publication.staging_path());
    if (options.packed_cold_profile != NativePackedColdProfile::Legacy) {
        if (!stats.packed_cold || !ordinary_complete || history_selected ||
            index.index_offset != stats.packed_cold->selected.payload ||
            index.index_size != stats.packed_cold->selected.index ||
            index.version != stats.packed_cold->selected.wire_version ||
            stats.output_bytes != stats.packed_cold->selected.complete ||
            index.entries.size() != manifest.entries.size()) {
            throw ArchiveError("packed cold V1 final native price differs");
        }
    }
    stats.gpu_runtime = snapshot_gpu_telemetry(*gpu_telemetry);

    // Read back private output through the normal bounded decoder before replacing the final archive.
    if (options.verify_after_write) {
        const auto verified = verify_flzip(publication.staging_path(),
                                           ExtractOptions{
                                               .gpu_required = options.gpu_required,
                                               .force_cpu = options.force_cpu,
                                               .overwrite = false,
                                               .chunk_size = options.chunk_size,
                                               .block_size = options.block_size,
                                               .worker_count = options.worker_count,
                                               .max_inflight_chunks = options.max_inflight_chunks,
                                           },
                                           progress_callback);
        stats.gpu_used = stats.gpu_used || verified.gpu_used;
        stats.gpu_runtime = combine_gpu_runtime_stats(stats.gpu_runtime, verified.gpu_runtime);
    }
    publication.commit(true);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

namespace {

// Purpose: Restore one admitted regular member under the active extraction output transaction.
// Inputs: Exact entry, output context, reader/codec budget, shared group cache and live progress observer.
// Outputs: Completes only the verified member and returns its CRC/backend result.
DecodeStreamResult extract_regular_entry(ArchivePayloadReader& reader, const ArchiveEntry& entry,
                                         std::uint64_t archive_size, std::uint64_t decode_window_bytes,
                                         const GpuCodecOptions& gpu_options, const PipelineBudget& budget,
                                         PackedDecodedGroup& packed_group, const ExtractionDestination& destination,
                                         ProgressState& progress, const ProgressCallback& progress_callback) {
    // Own output through buffer allocation, decoding and close. Complete only after CRC verification.
    ExtractionFileTransaction publication(destination, entry.path);
    auto output_buffer = make_file_stream_buffer(entry.uncompressed_size);
    std::ofstream output;
    configure_file_stream_buffer(output, output_buffer);
    output.open(publication.output_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create temporary extraction file: " +
                           path_diagnostic_utf8(publication.output_path()));
    }
    const auto decoded = decode_entry_streaming(
        reader, entry, archive_size, decode_window_bytes, gpu_options, budget, packed_group,
        [&](std::span<const std::byte> bytes) {
            output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (!output) {
                throw ArchiveError("failed to write temporary extraction file: " +
                                   path_diagnostic_utf8(publication.output_path()));
            }
            progress.add_bytes(bytes.size());
            publish_progress(progress, progress_callback);
        });
    output.flush();
    if (!output) {
        throw ArchiveError("failed to write temporary extraction file: " +
                           path_diagnostic_utf8(publication.output_path()));
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to close temporary extraction file: " +
                           path_diagnostic_utf8(publication.output_path()));
    }
    if (decoded.crc32 != entry.crc32) {
        throw ArchiveError("CRC mismatch while extracting: " + entry.path);
    }
    publication.commit();
    return decoded;
}

// Purpose: Restore all entries or one exact file through the same verified publication path.
// Inputs: Archive source and output root, decode options, an optional file selector and a borrowed observer.
// Outputs: Returns statistics for the restored entries and propagates admission, decode, or publication failures.
OperationStats extract_flzip_impl(const std::filesystem::path& requested_archive, const ExtractionDestination& output,
                                  const ExtractOptions& options, std::optional<std::string_view> member,
                                  const ProgressCallback& progress_callback) {
    validate_extraction_destination(output);
    const auto& destination = output.directory;
    validate_archive_options(options.chunk_size, options.block_size, options.worker_count, options.max_inflight_chunks);
    (void)admit_backend_intent(options.gpu_required, options.force_cpu);
    const auto gpu_telemetry = std::make_shared<GpuTelemetry>();
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    const auto& archive_path = archive_source.path();
    auto archive_input_buffer = make_file_stream_buffer(member ? kSmallFileStreamBufferBytes : kArchiveReadBufferBytes);
    std::ifstream input;
    configure_file_stream_buffer(input, archive_input_buffer);
    input.open(archive_path, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open archive: " + path_diagnostic_utf8(archive_path));
    }
    const auto archive_size = archive_source.size();
    const auto preparation = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto footer = read_native_footer(input);
    if (footer.version == kFlitzZipHistoryVersion) {
        const auto admitted = read_history_index(input, footer.index_offset, footer.index_size, preparation);
        auto stats = read_history(input, admitted, archive_size, options, &output, member, progress_callback);
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        return stats;
    }
    auto [index, validation] = read_validated_index_metadata(input, footer, preparation);
    std::span<const ArchiveEntry> entries = index.entries;
    if (member) {
        const auto& file = find_archive_file(entries, *member, preparation);
        entries = std::span(&file, 1);
        validation = summarize_archive_file(file, preparation);
    }
    {
        std::vector<ArchiveMaterializationPath> paths;
        paths.reserve(entries.size());
        for (const auto& entry : entries) {
            invoke_archive_checkpoint(preparation);
            paths.push_back({.path = entry.path, .encoding = ArchivePathEncoding::Utf8});
        }
        validate_archive_materialization_paths(paths);
    }
    ArchivePayloadReader reader(input);
    validate_archive_payload_headers(reader, entries, archive_size, index.version, preparation);
    if (options.gpu_required && validation.largest_packed_group_bytes != 0U) {
        throw ArchiveError("packed CPU groups require a CPU decoder");
    }
    const bool force_cpu = cpu_only_archive_backend(options.force_cpu, options.gpu_required);
    const auto decode_window_bytes = resolve_decode_window_bytes(options, validation);
    auto budget = resolve_pipeline_budget(decode_window_bytes, options.worker_count, options.max_inflight_chunks,
                                          nullptr, index.version >= 9U, &validation);
    budget.inflight_chunks =
        resolve_owned_decode_inflight(budget.inflight_chunks, static_cast<std::size_t>(decode_window_bytes),
                                      GpuCodecOptions{.require_gpu = options.gpu_required, .force_cpu = force_cpu});
    auto decode_pool =
        make_owned_decode_pool(GpuCodecOptions{.require_gpu = options.gpu_required, .force_cpu = force_cpu});
    create_verified_directories(destination);
    ProgressState progress;
    progress.start(OperationKind::Extract, validation.total_uncompressed_bytes, entries.size());
    OperationStats stats;
    stats.input_bytes = archive_size;
    stats.output_bytes = validation.total_uncompressed_bytes;
    stats.entries = entries.size();
    stats.workers = budget.workers;
    stats.inflight_chunks = budget.inflight_chunks;

    PackedDecodedGroup packed_group;
    for (const auto& entry : entries) {
        // Directory entries are materialized directly; file entries follow the temp-publish path below.
        if (progress.cancelled()) {
            throw ArchiveError("operation cancelled");
        }
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        if (entry.directory) {
            create_verified_directories(safe_join_archive_path(destination, entry.path, ArchivePathEncoding::Utf8));
            progress.finish_entry();
            publish_progress(progress, progress_callback);
            continue;
        }
        const auto entry_windows = count_decode_block_windows(entry.blocks, decode_window_bytes);
        const GpuCodecOptions gpu_options{
            .require_gpu = options.gpu_required,
            .force_cpu = force_cpu,
            .block_size = options.block_size,
            .worker_count = resolve_codec_worker_count(budget, entry_windows),
            .telemetry = gpu_telemetry,
            .host_output_pool = decode_pool,
        };
        const auto decoded = extract_regular_entry(reader, entry, archive_size, decode_window_bytes, gpu_options,
                                                   budget, packed_group, output, progress, progress_callback);
        stats.gpu_used = stats.gpu_used || decoded.gpu_used;
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
    if (entries.empty()) {
        publish_progress(progress, progress_callback);
    }
    decode_pool.reset();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    stats.gpu_runtime = snapshot_gpu_telemetry(*gpu_telemetry);
    return stats;
}

}  // namespace

OperationStats extract_flzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                             const ExtractOptions& options, const ProgressCallback& progress_callback) {
    return extract_flzip_in_context(archive_path, {.directory = destination, .overwrite = options.overwrite}, options,
                                    progress_callback);
}

OperationStats extract_flzip_member(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                    std::string_view member, const ExtractOptions& options,
                                    const ProgressCallback& progress_callback) {
    return extract_flzip_member_in_context(archive_path, {.directory = destination, .overwrite = options.overwrite},
                                           member, options, progress_callback);
}

OperationStats extract_flzip_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                        const ExtractOptions& options, const ProgressCallback& progress_callback) {
    return extract_flzip_impl(archive_path, output, options, std::nullopt, progress_callback);
}

OperationStats extract_flzip_member_in_context(const std::filesystem::path& archive_path,
                                               const ExtractionDestination& output, std::string_view member,
                                               const ExtractOptions& options,
                                               const ProgressCallback& progress_callback) {
    return extract_flzip_impl(archive_path, output, options, member, progress_callback);
}

OperationStats verify_flzip(const std::filesystem::path& requested_archive, const ExtractOptions& options,
                            const ProgressCallback& progress_callback) {
    validate_archive_options(options.chunk_size, options.block_size, options.worker_count, options.max_inflight_chunks);
    (void)admit_backend_intent(options.gpu_required, options.force_cpu);
    const auto gpu_telemetry = std::make_shared<GpuTelemetry>();
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    const auto& archive_path = archive_source.path();
    auto archive_input_buffer = make_file_stream_buffer(kArchiveReadBufferBytes);
    std::ifstream input;
    configure_file_stream_buffer(input, archive_input_buffer);
    input.open(archive_path, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open archive: " + path_diagnostic_utf8(archive_path));
    }
    const auto archive_size = archive_source.size();
    const auto preparation = make_archive_verification_checkpoint(progress_callback);
    const auto footer = read_native_footer(input);
    if (footer.version == kFlitzZipHistoryVersion) {
        const auto admitted = read_history_index(input, footer.index_offset, footer.index_size, preparation);
        auto stats = read_history(input, admitted, archive_size, options, nullptr, std::nullopt, progress_callback);
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        return stats;
    }
    ArchivePayloadReader reader(input);
    auto [index, validation] = read_validated_index_from_file(input, reader, archive_size, footer, preparation);
    if (options.gpu_required && validation.largest_packed_group_bytes != 0U) {
        throw ArchiveError("packed CPU groups require a CPU decoder");
    }
    const bool force_cpu = cpu_only_archive_backend(options.force_cpu, options.gpu_required);
    const auto decode_window_bytes = resolve_decode_window_bytes(options, validation);
    const auto budget = resolve_pipeline_budget(decode_window_bytes, options.worker_count, options.max_inflight_chunks,
                                                nullptr, index.version >= 9U, &validation);
    ProgressState progress;
    progress.start(OperationKind::Verify, validation.total_uncompressed_bytes, index.entries.size());
    OperationStats stats;
    stats.input_bytes = archive_size;
    stats.output_bytes = validation.total_uncompressed_bytes;
    stats.entries = index.entries.size();
    stats.workers = budget.workers;
    stats.inflight_chunks = budget.inflight_chunks;
    publish_progress(progress, progress_callback);
    std::optional<VerifiedArchiveFiles> verified_files;
    if (force_cpu && validation.may_share_payloads) {
        verified_files.emplace();
    }
    PackedDecodedGroup packed_group;
    for (const auto& entry : index.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        if (entry.directory) {
            progress.finish_entry();
            publish_progress(progress, progress_callback);
            continue;
        }
        // The cache retains descriptors, not source bytes. Keep the existing
        // maximum comparison work while allowing larger shared extents.
        const bool cacheable = verified_files && !entry.packed && entry.payload_size != 0 &&
                               entry.uncompressed_size >= kMinArchiveBlockBytes &&
                               entry.blocks.size() <= kMaxArchiveChunkBytes / kMinArchiveBlockBytes;
        if (cacheable && verified_files->contains(entry)) {
            progress.add_bytes(entry.uncompressed_size);
            progress.finish_entry();
            publish_progress(progress, progress_callback);
            continue;
        }
        const auto entry_windows = count_decode_block_windows(entry.blocks, decode_window_bytes);
        const GpuCodecOptions gpu_options{
            .require_gpu = options.gpu_required,
            .force_cpu = force_cpu,
            .block_size = options.block_size,
            .worker_count = resolve_codec_worker_count(budget, entry_windows),
            .telemetry = gpu_telemetry,
        };
        const auto decoded = verify_entry_streaming(reader, entry, archive_size, decode_window_bytes, gpu_options,
                                                    budget, packed_group, [&](std::uint64_t bytes) {
                                                        progress.add_bytes(bytes);
                                                        publish_progress(progress, progress_callback);
                                                    });
        if (decoded.crc32 != entry.crc32) {
            throw ArchiveError("CRC mismatch while verifying: " + entry.path);
        }
        if (cacheable) {
            verified_files->remember(entry);
        }
        stats.gpu_used = stats.gpu_used || decoded.gpu_used;
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    stats.gpu_runtime = snapshot_gpu_telemetry(*gpu_telemetry);
    return stats;
}

}  // namespace flitzzip

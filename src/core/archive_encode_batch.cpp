#include "core/archive_encode_batch.hpp"
#include "core/archive_block_version.hpp"

#include "core/path_text.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <fstream>
#include <optional>
#include <vector>

namespace flitzzip {
namespace {

// Purpose: Capture exact regular-file bytes while keeping each validated source and parent chain pinned.
// Inputs: Bounded manifest range (directories are index-only), retained locks and live progress/callback.
// Outputs: Returns dense immutable input and populates locks; throws before encoding on any read or callback failure.
std::vector<std::byte> read_batch_sources(std::span<const ManifestEntry> entries,
                                          std::vector<ManifestSourceLock>& locks, ProgressState& progress,
                                          const ProgressCallback& callback) {
    std::size_t total = 0;
    for (const auto& entry : entries) {
        total += static_cast<std::size_t>(entry.size);
    }
    std::vector<std::byte> input(total);
    locks.reserve(entries.size());
    std::size_t offset = 0;
    for (const auto& entry : entries) {
        if (entry.directory) {
            continue;
        }
        if (progress.cancelled()) {
            throw ArchiveError("operation cancelled");
        }
        progress.set_current(entry.archive_path);
        publish_progress(progress, callback);
        locks.push_back(lock_manifest_source(entry));
        std::ifstream source(entry.source_path, std::ios::binary);
        if (!source) {
            throw ArchiveError("cannot open source file: " + path_diagnostic_utf8(entry.source_path));
        }
        source.read(reinterpret_cast<char*>(input.data() + offset), static_cast<std::streamsize>(entry.size));
        if (!source || source.gcount() != static_cast<std::streamsize>(entry.size)) {
            throw ArchiveError("source file read was incomplete: " + path_diagnostic_utf8(entry.source_path));
        }
        offset += static_cast<std::size_t>(entry.size);
        progress.add_bytes(entry.size);
        publish_progress(progress, callback);
    }
    return input;
}

// Purpose: Preserve native per-file metadata when publishing one block from a shared codec payload.
// Inputs: source, block, payload, and checksum describe one encoded file; output receives only that file's bytes.
// Outputs: Returns an entry with zero-relative block offset and accumulates its payload-aware version requirement;
// throws on inconsistent codec output or stream failure.
ArchiveEntry write_batch_entry(const ManifestEntry& source, BlockDescriptor block, std::span<const std::byte> payload,
                               std::uint32_t checksum, std::ostream& output, std::uint32_t& archive_version) {
    if (block.uncompressed_len != source.size || block.encoded_offset > payload.size() ||
        block.encoded_len > payload.size() - block.encoded_offset) {
        throw ArchiveError("batched archive encoder returned inconsistent block bounds");
    }
    const auto position = output.tellp();
    if (position < 0) {
        throw ArchiveError("failed to query archive stream position");
    }
    const auto inspected = inspect_encoded_block_version(block, payload);
    const auto bytes = inspected.payload;
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!output) {
            throw ArchiveError("failed to write archive payload");
        }
    }
    archive_version = std::max(archive_version, inspected.minimum_version);
    block.encoded_offset = 0;
    return ArchiveEntry{.path = source.archive_path,
                        .directory = false,
                        .uncompressed_size = source.size,
                        .payload_offset = static_cast<std::uint64_t>(position),
                        .payload_size = bytes.size(),
                        .crc32 = checksum,
                        .blocks = {block}};
}

// Purpose: Obtain the private staging cursor without changing archive stream state.
// Inputs: Writable staging stream. Outputs: Exact absolute payload offset or ArchiveError.
std::uint64_t packed_stream_position(std::ostream& output) {
    const auto position = output.tellp();
    if (position < 0) {
        throw ArchiveError("failed to query archive stream position");
    }
    return static_cast<std::uint64_t>(position);
}

// Purpose: Materialize the same one-block independent density winners before comparing a group.
// Inputs: Locked original manifest range, dense source bytes and exclusive CPU policy.
// Outputs: One candidate per manifest row; directories and empty files have no payload.
std::vector<EncodedChunk> encode_independent_packed_members(std::span<const ManifestEntry> entries,
                                                            std::span<const std::byte> input,
                                                            const GpuCodecOptions& options) {
    std::vector<EncodedChunk> candidates;
    candidates.reserve(entries.size());
    std::size_t offset = 0U;
    for (const auto& entry : entries) {
        if (entry.directory || entry.size == 0U) {
            candidates.emplace_back();
            continue;
        }
        const auto size = static_cast<std::size_t>(entry.size);
        const auto bytes = input.subspan(offset, size);
        auto encoded = encode_owned_chunk(std::vector<std::byte>(bytes.begin(), bytes.end()), options);
        if (!encoded.source_crc32_available || encoded.blocks.size() != 1U ||
            encoded.blocks.front().uncompressed_len != size || encoded.gpu_used) {
            throw ArchiveError("packed archive independent candidate differs");
        }
        candidates.push_back(std::move(encoded));
        offset += size;
    }
    return candidates;
}

// Purpose: Retain only a meaningful complete stored-size improvement including every extra packed member field.
// Inputs: Dense authenticated originals, actual independent candidate payloads and admitted CPU policy.
// Outputs: One smaller complete group candidate, or ordinary independent fallback.
std::optional<EncodedChunk> choose_packed_group(std::span<const std::byte> input,
                                                std::span<const EncodedChunk> candidates,
                                                const GpuCodecOptions& options) {
    std::size_t independent_bytes = 0U;
    std::size_t members = 0U;
    bool compressed = false;
    for (const auto& candidate : candidates) {
        if (!candidate.blocks.empty()) {
            ++members;
            independent_bytes += candidate.payload.size();
            compressed |= is_cpu_compressed_kind(candidate.blocks.front().kind);
        }
    }
    // All-raw or cheap motif groups retain their previous independent representations.
    if (!compressed || members < 2U) {
        return std::nullopt;
    }
    auto encoded = encode_owned_chunk(std::vector<std::byte>(input.begin(), input.end()), options);
    if (!encoded.source_crc32_available || encoded.blocks.size() != 1U || encoded.gpu_used ||
        encoded.blocks.front().uncompressed_len != input.size()) {
        throw ArchiveError("packed archive group candidate differs");
    }
    if (!is_cpu_compressed_kind(encoded.blocks.front().kind)) {
        return std::nullopt;
    }
    // Charge the complete differing index fields: one leader descriptor, compact followers,
    // and the ordinary descriptor for every independent member. Common entry fields cancel.
    const auto stored = encoded.payload.size() + kArchiveBlockDescriptorBytes + kPackedLeaderMetadataBytes +
                        (members - 1U) * kPackedFollowerMetadataBytes;
    const auto independent_stored = independent_bytes + members * kArchiveBlockDescriptorBytes;
    if (100ULL * stored > 97ULL * independent_stored) {
        return std::nullopt;
    }
    return encoded;
}

// Purpose: Publish one selected group payload and its version-aware complete stored extent.
// Inputs: Completed group candidate and private staging stream. Outputs: Shared offset and block descriptor.
std::pair<std::uint64_t, BlockDescriptor> write_packed_payload(const EncodedChunk& group, std::ostream& output) {
    auto block = group.blocks.front();
    const auto offset = packed_stream_position(output);
    const auto inspected = inspect_encoded_block_version(block, group.payload);
    output.write(reinterpret_cast<const char*>(inspected.payload.data()),
                 static_cast<std::streamsize>(inspected.payload.size()));
    if (!output) {
        throw ArchiveError("failed to write packed archive payload");
    }
    block.encoded_offset = 0U;
    return {offset, block};
}

// Purpose: Preserve the exact ordinary or packed metadata for one original manifest row.
// Inputs: Locked source, its independent winner, optional shared group and current member slice.
// Outputs: Appends only independent payload bytes when the group is not selected.
ArchiveEntry write_packed_member(const ManifestEntry& source, const EncodedChunk& independent,
                                 const std::optional<EncodedChunk>& group, std::uint64_t group_offset,
                                 const BlockDescriptor& group_block, std::uint32_t slice_offset, std::ostream& output,
                                 std::uint32_t& version) {
    if (source.directory || source.size == 0U) {
        return {.path = source.archive_path,
                .directory = source.directory,
                .payload_offset = packed_stream_position(output),
                .blocks = {}};
    }
    if (!group) {
        return write_batch_entry(source, independent.blocks.front(), independent.payload, independent.source_crc32,
                                 output, version);
    }
    return {.path = source.archive_path,
            .uncompressed_size = source.size,
            .payload_offset = group_offset,
            .payload_size = group_block.encoded_len,
            .crc32 = independent.source_crc32,
            .blocks = {group_block},
            .packed = PackedMember{slice_offset, group->source_crc32}};
}

}  // namespace

// Purpose: Select consecutive small files without crossing directory, empty-file, or resource boundaries.
// Inputs: entries and options provide remaining validated source metadata and requested codec bounds.
// Outputs: Returns a count in [2,64], or zero for an ineligible prefix; allocates nothing and touches no files.
std::size_t archive_encode_batch_count(std::span<const ManifestEntry> entries, const CompressOptions& options) {
    if (options.force_cpu) {
        return 0;
    }
    const auto limit = std::min(options.chunk_size, kArchiveEncodeBatchBytes);
    std::uint64_t bytes = 0;
    std::size_t count = 0;
    for (const auto& entry : entries.first(std::min(entries.size(), kArchiveEncodeBatchFiles))) {
        if (entry.directory || entry.size == 0 || entry.size > options.block_size || entry.size > limit - bytes) {
            break;
        }
        bytes += entry.size;
        ++count;
    }
    return count >= 2 ? count : 0;
}

// Purpose: Encode and write one bounded multi-file batch without changing native format or independent CRCs.
// Inputs: entries/options define an eligible batch; remaining references belong to the active archive transaction.
// Outputs: Updates stream/index, GPU statistics, block count, and progress; leaves final publication to the caller.
void compress_manifest_batch(std::span<const ManifestEntry> entries, const CompressOptions& options,
                             std::ostream& output, ArchiveIndex& index, OperationStats& stats,
                             std::uint64_t& block_count, ProgressState& progress, const ProgressCallback& callback,
                             const std::shared_ptr<GpuTelemetry>& telemetry) {
    if (entries.empty() || archive_encode_batch_count(entries, options) != entries.size()) {
        throw ArchiveError("archive encode batch violates its file or byte limits");
    }
    if (block_count > kMaxArchiveBlocks || entries.size() > kMaxArchiveBlocks - block_count) {
        throw ArchiveError("archive requires too many total blocks");
    }
    std::vector<ManifestSourceLock> source_locks;
    auto input = read_batch_sources(entries, source_locks, progress, callback);
    std::vector<std::uint32_t> lengths;
    lengths.reserve(entries.size());
    for (const auto& entry : entries) {
        lengths.push_back(static_cast<std::uint32_t>(entry.size));
    }
    if (progress.cancelled()) {
        throw ArchiveError("operation cancelled");
    }
    const auto batch =
        encode_owned_block_batch(std::move(input), lengths,
                                 {.require_gpu = options.gpu_required,
                                  .force_cpu = options.force_cpu,
                                  .block_size = options.block_size,
                                  .worker_count = 1,
                                  .compression_level = options.compression_level,
                                  .compression_mode = options.compression_mode,
                                  .encode_checkpoint = options.compression_mode != NativeCompressionMode::Standard
                                                           ? make_cancellation_checkpoint(progress, callback)
                                                           : ProgressCheckpoint{},
                                  .telemetry = telemetry});
    if (batch.encoded.blocks.size() != entries.size() || batch.block_crc32.size() != entries.size()) {
        throw ArchiveError("batched archive encoder returned an inconsistent file count");
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (progress.cancelled()) {
            throw ArchiveError("operation cancelled");
        }
        index.entries.push_back(write_batch_entry(entries[i], batch.encoded.blocks[i], batch.encoded.payload,
                                                  batch.block_crc32[i], output, index.version));
        ++block_count;
        progress.set_current(entries[i].archive_path);
        progress.finish_entry();
        publish_progress(progress, callback);
    }
    stats.gpu_used = stats.gpu_used || batch.encoded.gpu_used;
}

std::size_t archive_packed_group_count(std::span<const ManifestEntry> entries, const CompressOptions& options) {
    if (!options.pack_small_files) {
        return 0U;
    }
    const auto limit = std::min<std::uint64_t>({options.chunk_size, options.block_size, kMaxPackedGroupBytes});
    std::uint64_t bytes = 0U;
    std::size_t members = 0U;
    std::size_t count = 0U;
    for (const auto& entry : entries.first(std::min(entries.size(), kMaxPackedGroupEntries))) {
        if (!entry.directory && entry.size != 0U) {
            if (members == kMaxPackedGroupFiles || entry.size > limit - bytes) {
                break;
            }
            bytes += entry.size;
            ++members;
        }
        ++count;
    }
    return members >= 2U && bytes >= kMinArchiveBlockBytes ? count : 0U;
}

void compress_manifest_packed_group(std::span<const ManifestEntry> entries, const CompressOptions& options,
                                    std::ostream& output, ArchiveIndex& index, std::uint64_t& block_count,
                                    ProgressState& progress, const ProgressCallback& callback,
                                    const std::shared_ptr<GpuTelemetry>& telemetry) {
    if (entries.empty() || archive_packed_group_count(entries, options) != entries.size()) {
        throw ArchiveError("packed archive group violates its file or byte limits");
    }
    const auto members = static_cast<std::uint64_t>(std::ranges::count_if(
        entries, [](const ManifestEntry& entry) { return !entry.directory && entry.size != 0U; }));
    if (block_count > kMaxArchiveBlocks || members > kMaxArchiveBlocks - block_count) {
        throw ArchiveError("archive requires too many total blocks");
    }
    std::vector<ManifestSourceLock> source_locks;
    const auto input = read_batch_sources(entries, source_locks, progress, callback);
    const GpuCodecOptions codec_options{.require_gpu = false,
                                        .force_cpu = true,
                                        .block_size = options.block_size,
                                        .worker_count = 1U,
                                        .compression_level = options.compression_level,
                                        .compression_mode = options.compression_mode,
                                        .encode_checkpoint = make_cancellation_checkpoint(progress, callback),
                                        .telemetry = telemetry,
                                        .host_output_pool = {}};
    const auto independent = encode_independent_packed_members(entries, input, codec_options);
    const auto group = choose_packed_group(input, independent, codec_options);
    if (progress.cancelled()) {
        throw ArchiveError("operation cancelled");
    }
    std::uint64_t group_offset = 0U;
    BlockDescriptor group_block;
    if (group) {
        const auto written = write_packed_payload(*group, output);
        group_offset = written.first;
        group_block = written.second;
        index.version = std::max(index.version, kFlitzZipPackedVersion);
    }
    std::uint32_t slice_offset = 0U;
    for (std::size_t i = 0U; i < entries.size(); ++i) {
        if (progress.cancelled()) {
            throw ArchiveError("operation cancelled");
        }
        const auto& entry = entries[i];
        index.entries.push_back(write_packed_member(entry, independent[i], group, group_offset, group_block,
                                                    slice_offset, output, index.version));
        if (!entry.directory && entry.size != 0U) {
            slice_offset += static_cast<std::uint32_t>(entry.size);
            ++block_count;
        }
        progress.set_current(entry.archive_path);
        progress.finish_entry();
        publish_progress(progress, callback);
    }
}

}  // namespace flitzzip

#include "core/archive_encode_batch.hpp"
#include "core/archive_block_version.hpp"
#include "core/checksum.hpp"
#include "core/packed_cold_plan.hpp"

#include "core/path_text.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <optional>
#include <utility>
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

namespace {

namespace cold = packed_cold_plan;
using ColdOwners = std::array<std::optional<EncodedChunk>, cold::max_rows>;
using ColdSelected = std::array<std::optional<EncodedChunk>, cold::max_members>;

// The named reserve covers retained encoded vector capacities and their exact
// descriptors, the narrow index, fixed arrays and bounded selector recursion.
// It is not a physical heap/OS allocation bound. Existing codec and source
// window admission remains in force independently.
constexpr std::uint64_t kColdMetadataAllowance = 128U * 1024U;
constexpr std::uint64_t kColdNamedMetadata =
    sizeof(ColdOwners) + sizeof(ColdSelected) + sizeof(cold::Result) + sizeof(cold::detail::Prepared) +
    cold::max_rows * (sizeof(cold::Row) + sizeof(BlockDescriptor)) +
    cold::max_members * (sizeof(cold::Member) + sizeof(std::size_t) + sizeof(ArchiveEntry) + sizeof(BlockDescriptor) +
                         sizeof(EncodedChunk) + sizeof(ManifestSourceLock)) +
    (cold::max_members + 1U) * (sizeof(cold::detail::Partial) + 128U);
static_assert(kColdNamedMetadata <= kColdMetadataAllowance);

std::size_t cold_profile_ordinal(NativePackedColdProfile profile) {
    switch (profile) {
    case NativePackedColdProfile::P0V1:
        return 0U;
    case NativePackedColdProfile::P1V1:
        return 1U;
    case NativePackedColdProfile::P2V1:
        return 2U;
    default:
        throw ArchiveError("unknown packed cold V1 profile");
    }
}

// Certify one actual privately owned result, not a caller-supplied price. No
// returned span aliases the codec owner's data. The normal decoder still
// performs the body and per-member/group checksum verification before publish.
cold::Receipt cold_owned_receipt(const EncodedChunk& encoded, std::span<const std::byte> source) {
    if (source.empty() || source.size() > cold::max_group_bytes || !encoded.source_crc32_available ||
        encoded.gpu_used || encoded.blocks.size() != 1U || encoded.blocks.capacity() > 1U ||
        encoded.payload.capacity() > source.size() || encoded.source_crc32 != crc32(source)) {
        throw ArchiveError("packed cold V1 owned candidate differs");
    }
    const auto& block = encoded.blocks.front();
    if (block.encoded_offset != 0U || block.uncompressed_len != source.size() ||
        block.encoded_len != encoded.payload.size()) {
        throw ArchiveError("packed cold V1 owned candidate bounds differ");
    }
    const auto inspected = inspect_encoded_block_version(block, encoded.payload);
    return {block, inspected.minimum_version};
}

bool cold_same_receipt(const cold::Receipt& a, const cold::Receipt& b) noexcept {
    const auto& x = a.block;
    const auto& y = b.block;
    return a.minimum_version == b.minimum_version && x.kind == y.kind && x.fill_value == y.fill_value &&
           x.uncompressed_len == y.uncompressed_len && x.encoded_offset == y.encoded_offset &&
           x.encoded_len == y.encoded_len;
}

cold::RowClass cold_observed_class(const cold::Receipt& observed, std::uint64_t independent, std::size_t members) {
    const auto stored = observed.block.encoded_len;
    if (!is_cpu_compressed_kind(observed.block.kind)) {
        return cold::RowClass::no_group_cpu;
    }
    if (stored >= independent) {
        return cold::RowClass::not_strict_payload;
    }
    const auto selected_fields =
        kArchiveBlockDescriptorBytes + kPackedLeaderMetadataBytes + (members - 1U) * kPackedFollowerMetadataBytes;
    const auto independent_fields = members * kArchiveBlockDescriptorBytes;
    if (100ULL * (stored + selected_fields) > 97ULL * (independent + independent_fields)) {
        return cold::RowClass::below_legacy_margin;
    }
    return cold::RowClass::offered;
}

NativePackedColdCost cold_public_cost(const cold::Cost& value) noexcept {
    return {value.payload,  value.index,   value.prefixes,      value.complete,    value.cold,
            value.cold_max, value.decoded, value.packed_groups, value.wire_version};
}

// Independently reconcile the formed index rows and staging payload extent
// with the selected complete price. Native serialization and normal readback
// then join the real index/footer/body before the final transaction commits.
void require_cold_written_price(const ArchiveIndex& index, std::uint64_t payload_cursor, const cold::Cost& expected) {
    NativePackedColdCost actual{};
    actual.index = kArchiveIndexHeaderBytes;
    actual.wire_version = index.version;
    std::uint64_t weighted = 0U;
    std::uint64_t max_stored = 0U;
    for (const auto& entry : index.entries) {
        if (entry.directory || entry.uncompressed_size == 0U || entry.blocks.size() != 1U ||
            entry.blocks.capacity() > 1U || entry.path.empty() || entry.path.capacity() > kMaxArchivePathBytes) {
            throw ArchiveError("packed cold V1 written role differs");
        }
        validate_packed_member_geometry(entry);
        const auto& block = entry.blocks.front();
        if (block.encoded_offset != 0U || entry.payload_size != block.encoded_len) {
            throw ArchiveError("packed cold V1 written block differs");
        }
        const bool follower = entry.packed && entry.packed->slice_offset != 0U;
        actual.index += kArchiveEntryFixedBytes + entry.path.size();
        if (follower) {
            actual.index += kPackedFollowerMetadataBytes;
        } else {
            if (entry.payload_offset != actual.payload) {
                throw ArchiveError("packed cold V1 written payload cursor differs");
            }
            actual.index += kArchiveBlockDescriptorBytes;
            if (entry.packed) {
                actual.index += kPackedLeaderMetadataBytes;
                ++actual.packed_groups;
            }
            actual.payload += entry.payload_size;
            actual.prefixes += encoded_block_version_prefix_bytes(block.kind);
        }
        weighted += entry.payload_size;
        max_stored = std::max(max_stored, entry.payload_size);
        actual.decoded = std::max(actual.decoded, static_cast<std::uint64_t>(block.uncompressed_len));
    }
    actual.complete = actual.index + kFlitzZipFooterBytes + actual.payload;
    const auto admitted = actual.index + kFlitzZipFooterBytes + actual.prefixes;
    actual.cold = index.entries.size() * admitted + weighted;
    actual.cold_max = admitted + max_stored;
    if (actual.payload != payload_cursor || actual != cold_public_cost(expected)) {
        throw ArchiveError("packed cold V1 written complete price differs");
    }
}

// Fill the caller-owned exact row and retained-owner arrays in stable order.
// Source bytes, offsets, codec policy and cancellation remain borrowed from
// the enclosing operation; every offered body is moved into its fixed slot.
void collect_cold_candidate_rows(std::span<const cold::Member> members, std::span<const std::byte> source,
                                 const std::array<std::size_t, cold::max_members + 1U>& offsets,
                                 const GpuCodecOptions& codec_options, const ProgressCheckpoint& checkpoint,
                                 std::array<cold::Row, cold::max_rows>& rows, ColdOwners& retained,
                                 std::size_t& row_count) {
    std::uint64_t retained_capacity = 0U;
    for (std::size_t start = 0U; start < members.size(); ++start) {
        std::uint64_t logical = 0U;
        std::uint64_t smallest = cold::max_group_bytes;
        std::uint64_t independent_price = 0U;
        bool cpu = false;
        for (std::size_t k = 1U; k <= 4U && k <= members.size() - start; ++k) {
            checkpoint();
            const auto& member = members[start + k - 1U].singleton.block;
            logical += member.uncompressed_len;
            smallest = std::min(smallest, static_cast<std::uint64_t>(member.uncompressed_len));
            independent_price += member.encoded_len;
            cpu = cpu || is_cpu_compressed_kind(member.kind);
            if (k == 1U) {
                continue;
            }
            if (row_count == rows.size()) {
                throw ArchiveError("packed cold V1 row extent differs");
            }
            auto& row = rows[row_count];
            row.start = start;
            row.count = k;
            if (logical > cold::max_group_bytes) {
                row.state = cold::RowClass::extent;
            } else if (logical > 4U * smallest) {
                row.state = cold::RowClass::amplification;
            } else if (!cpu) {
                row.state = cold::RowClass::no_cpu_singleton;
            } else {
                const auto group_source = source.subspan(offsets[start], static_cast<std::size_t>(logical));
                auto group =
                    encode_owned_chunk(std::vector<std::byte>(group_source.begin(), group_source.end()), codec_options);
                row.observed = cold_owned_receipt(group, group_source);
                row.state = cold_observed_class(*row.observed, independent_price, k);
                if (row.state == cold::RowClass::offered) {
                    constexpr auto capacity_limit = cold::max_rows * cold::max_group_bytes;
                    if (group.payload.capacity() > capacity_limit - retained_capacity) {
                        throw ArchiveError("packed cold V1 retained capacity differs");
                    }
                    retained_capacity += group.payload.capacity();
                    retained[row_count] = std::move(group);
                }
            }
            ++row_count;
        }
    }
}

// Move only the selected exact live owners, and retire every losing slot
// before returning to the emitter. Both arrays and the input remain owned
// by the enclosing operation; this phase performs no codec call or write.
void retain_selected_cold_owners(const cold::Cost& selected, std::size_t entry_count, std::span<const cold::Row> rows,
                                 std::span<const std::byte> source,
                                 const std::array<std::size_t, cold::max_members + 1U>& offsets, ColdOwners& retained,
                                 ColdSelected& chosen) {
    std::size_t at = 0U;
    std::size_t chosen_groups = 0U;
    for (std::size_t part = 0U; part < selected.path.count; ++part) {
        const auto k = static_cast<std::size_t>(selected.path.sizes[part]);
        if (k == 0U || k > 4U || k > entry_count - at) {
            throw ArchiveError("packed cold V1 selected path differs");
        }
        if (k > 1U) {
            std::size_t slot = 0U;
            while (slot < rows.size() && (rows[slot].start != at || rows[slot].count != k)) {
                ++slot;
            }
            if (slot == rows.size() || rows[slot].state != cold::RowClass::offered || !rows[slot].observed) {
                throw ArchiveError("packed cold V1 selected row differs");
            }
            if (!retained[slot]) {
                throw ArchiveError("packed cold V1 selected owner is absent");
            }
            const auto group_source = source.subspan(offsets[at], offsets[at + k] - offsets[at]);
            chosen[at] = std::move(retained[slot]);
            if (!cold_same_receipt(cold_owned_receipt(*chosen[at], group_source), *rows[slot].observed)) {
                throw ArchiveError("packed cold V1 selected owner differs");
            }
            ++chosen_groups;
        }
        at += k;
    }
    if (at != entry_count || chosen_groups != selected.packed_groups) {
        throw ArchiveError("packed cold V1 selected cover differs");
    }
    for (auto& owner : retained) {
        owner.reset();
    }
}

// Emit the already-selected cover through unchanged existing payload/member
// writers. All source/independent/chosen owners remain live in the enclosing
// operation; the losing slots have already been destroyed.
void emit_cold_cover(std::span<const ManifestEntry> entries, std::span<const EncodedChunk> independent,
                     const ColdSelected& chosen, const cold::Cost& selected, std::ostream& output, ArchiveIndex& index,
                     std::uint64_t& block_count, ProgressState& progress, const ProgressCallback& callback,
                     const ProgressCheckpoint& checkpoint) {
    index.entries.reserve(entries.size());
    if (index.entries.capacity() > cold::max_members) {
        throw ArchiveError("packed cold V1 index owner differs");
    }

    std::size_t at = 0U;
    for (std::size_t part = 0U; part < selected.path.count; ++part) {
        checkpoint();
        const auto k = static_cast<std::size_t>(selected.path.sizes[part]);
        const auto& group = chosen[at];
        std::uint64_t group_offset = 0U;
        BlockDescriptor group_block{};
        if (group) {
            const auto written = write_packed_payload(*group, output);
            group_offset = written.first;
            group_block = written.second;
            index.version = std::max(index.version, kFlitzZipPackedVersion);
        }
        std::uint32_t slice = 0U;
        for (std::size_t j = at; j < at + k; ++j) {
            checkpoint();
            index.entries.push_back(write_packed_member(entries[j], independent[j], group, group_offset, group_block,
                                                        slice, output, index.version));
            slice += static_cast<std::uint32_t>(entries[j].size);
            ++block_count;
            progress.set_current(entries[j].archive_path);
            progress.finish_entry();
            publish_progress(progress, callback);
        }
        if (group && slice != group_block.uncompressed_len) {
            throw ArchiveError("packed cold V1 written slice extent differs");
        }
        at += k;
    }
    checkpoint();
    if (block_count != entries.size()) {
        throw ArchiveError("packed cold V1 written block count differs");
    }
    require_cold_written_price(index, packed_stream_position(output), selected);
}

}  // namespace

std::uint64_t archive_packed_cold_encode_reserve() noexcept {
    return cold::max_rows * cold::max_group_bytes +
           cold::max_members * (static_cast<std::uint64_t>(kMaxArchivePathBytes) + 1U) + kColdMetadataAllowance;
}

void validate_archive_packed_cold_manifest(std::span<const ManifestEntry> entries, const CompressOptions& options) {
    (void)cold_profile_ordinal(options.packed_cold_profile);
    if (!options.pack_small_files || !options.force_cpu || options.gpu_required ||
        !native_mode_uses_cpu_ppmd(options.compression_mode) || !options.verify_after_write || options.history ||
        options.deduplicate || options.compact_index || entries.empty() || entries.size() > cold::max_members) {
        throw ArchiveError("packed cold V1 manifest policy differs");
    }
    const auto total_limit = std::min<std::uint64_t>({options.chunk_size, options.block_size, cold::max_source_bytes});
    std::uint64_t total = 0U;
    for (const auto& entry : entries) {
        // Keep the first opt-in scope within the historical packed writer's
        // minimum group extent. Directory and empty-file handling is legacy only.
        if (entry.directory || entry.size < kMinArchiveBlockBytes || entry.size > cold::max_group_bytes ||
            entry.size > total_limit - total || entry.archive_path.empty() ||
            entry.archive_path.size() > kMaxArchivePathBytes) {
            throw ArchiveError("packed cold V1 manifest extent differs");
        }
        total += entry.size;
    }
}

NativePackedColdStats compress_manifest_packed_cold(std::span<const ManifestEntry> entries,
                                                    const CompressOptions& options, std::ostream& output,
                                                    ArchiveIndex& index, std::uint64_t& block_count,
                                                    ProgressState& progress, const ProgressCallback& callback,
                                                    const std::shared_ptr<GpuTelemetry>& telemetry) {
    validate_archive_packed_cold_manifest(entries, options);
    if (!index.entries.empty() || index.version != kFlitzZipVersion || block_count != 0U ||
        packed_stream_position(output) != 0U) {
        throw ArchiveError("packed cold V1 requires an empty staging archive");
    }
    const auto ordinal = cold_profile_ordinal(options.packed_cold_profile);
    const auto checkpoint = make_cancellation_checkpoint(progress, callback);
    std::array<std::size_t, cold::max_members + 1U> offsets{};
    for (std::size_t i = 0U; i < entries.size(); ++i) {
        offsets[i + 1U] = offsets[i] + static_cast<std::size_t>(entries[i].size);
    }
    std::vector<ManifestSourceLock> source_locks;
    const auto input = read_batch_sources(entries, source_locks, progress, callback);
    const auto source = std::span<const std::byte>(input);
    if (input.size() != offsets[entries.size()] || input.capacity() > input.size() ||
        source_locks.size() != entries.size() || source_locks.capacity() > cold::max_members) {
        throw ArchiveError("packed cold V1 source owner differs");
    }
    const GpuCodecOptions codec_options{.require_gpu = false,
                                        .force_cpu = true,
                                        .block_size = options.block_size,
                                        .worker_count = 1U,
                                        .compression_level = options.compression_level,
                                        .compression_mode = options.compression_mode,
                                        .encode_checkpoint = checkpoint,
                                        .telemetry = telemetry,
                                        .host_output_pool = {}};
    const auto independent = encode_independent_packed_members(entries, source, codec_options);
    if (independent.size() != entries.size() || independent.capacity() > cold::max_members) {
        throw ArchiveError("packed cold V1 independent owner count differs");
    }
    std::array<cold::Member, cold::max_members> members{};
    for (std::size_t i = 0U; i < entries.size(); ++i) {
        checkpoint();
        members[i] = {static_cast<std::uint32_t>(entries[i].archive_path.size()),
                      cold_owned_receipt(independent[i], source.subspan(offsets[i], offsets[i + 1U] - offsets[i]))};
    }

    // Every possible contiguous shape has exactly one classified row, in
    // fixed start/count order. Retention uses fixed slots and charged owner
    // capacity; a nonoffering or failed provider never becomes a chosen body.
    std::array<cold::Row, cold::max_rows> rows{};
    ColdOwners retained{};
    std::size_t row_count = 0U;
    collect_cold_candidate_rows(std::span(members).first(entries.size()), source, offsets, codec_options, checkpoint,
                                rows, retained, row_count);

    cold::Result planned{};
    try {
        planned = cold::select(std::span(members).first(entries.size()), std::span(rows).first(row_count), {},
                               {nullptr, &checkpoint});
    } catch (cold::Fault fault) {
        if (fault == cold::Fault::cancelled) {
            throw ArchiveError("operation cancelled");
        }
        throw ArchiveError("packed cold V1 producer price validation differs");
    }
    const auto& profile = planned.profiles[ordinal];
    const auto& selected = profile.choice;
    if ((profile.status != cold::Status::assessed && selected != planned.U) || selected.complete > planned.U.complete ||
        selected.path.count == 0U) {
        throw ArchiveError("packed cold V1 plan authority differs");
    }

    // Move chosen groups into the exact leader slots and check their live
    // descriptors, source CRCs and capacities again. Destroy all losing
    // payload owners before any archive bytes are emitted. No re-encoding.
    ColdSelected chosen{};
    retain_selected_cold_owners(selected, entries.size(), std::span(rows).first(row_count), source, offsets, retained,
                                chosen);
    emit_cold_cover(entries, independent, chosen, selected, output, index, block_count, progress, callback, checkpoint);
    return {options.packed_cold_profile, profile.status == cold::Status::assessed, cold_public_cost(planned.U),
            cold_public_cost(selected)};
}

}  // namespace flitzzip

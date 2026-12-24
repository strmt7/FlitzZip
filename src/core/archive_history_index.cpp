#include "core/archive_history_index.hpp"

#include "core/archive_index.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/checksum.hpp"
#include "core/host_memory_budget.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"
#include "zstd/zstd_prefix_codec.hpp"

#include <algorithm>
#include <cstdio>
#include <istream>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <utility>

namespace flitzzip {
namespace {

constexpr std::uint32_t kHistoryRecipeMagic = 0x52485553U;  // SUHR
constexpr std::size_t kRecipeHeaderBytes = 24U;
constexpr std::size_t kSlabRecordBytes = 22U;
constexpr std::size_t kUnitRecordBytes = 28U;
constexpr std::size_t kMemberFixedBytes = 6U;
constexpr std::uint32_t kRawRecipe = 0U;
constexpr std::uint32_t kCompressedRecipe = 1U;

using Slice = std::pair<std::uint64_t, std::uint32_t>;
using SlabSlices = std::vector<std::vector<Slice>>;

// Purpose: Check the two fixed history slab targets.
// Inputs: Declared target bytes. Outputs: True only for defined slab layouts.
bool valid_slab_target(std::uint32_t target) noexcept {
    return target == kHistorySmallSlabBytes || target == kHistoryLargeSlabBytes;
}

// Purpose: Admit one existing CPU-recoverable slab descriptor.
// Inputs: Slab block and current physical cursor. Outputs: Returns normally for the exact stored geometry.
void validate_slab(const HistorySlab& slab, std::uint64_t cursor, std::uint64_t payload_bytes) {
    const auto& block = slab.block;
    const bool compressed = is_cpu_compressed_kind(block.kind) || is_gpu_sparse_pattern_kind(block.kind) ||
                            block.kind == BlockKind::Pattern;
    const bool valid_kind = compressed || block.kind == BlockKind::Raw || block.kind == BlockKind::Fill;
    if (!valid_kind || slab.payload_offset != cursor || block.encoded_offset != 0U) {
        throw ArchiveError("history slab extent differs");
    }
    if (block.uncompressed_len == 0U || block.uncompressed_len > kMaxZstdPrefixBytes) {
        throw ArchiveError("history slab extent differs");
    }
    if (cursor > payload_bytes || block.encoded_len > payload_bytes - cursor) {
        throw ArchiveError("history slab extent differs");
    }
    // Each admitted kind owns a distinct payload representation. Check its
    // canonical extent before using the next physical slab's cursor.
    if (block.kind == BlockKind::Fill) {
        if (block.encoded_len != 0U) {
            throw ArchiveError("history slab descriptor differs");
        }
        return;
    }
    if (block.fill_value != 0U) {
        throw ArchiveError("history slab descriptor differs");
    }
    if (block.kind == BlockKind::Raw) {
        if (block.encoded_len != block.uncompressed_len) {
            throw ArchiveError("history slab descriptor differs");
        }
        return;
    }
    // The kind gate above leaves only compressed representations here.
    if (block.encoded_len == 0U || block.encoded_len >= block.uncompressed_len) {
        throw ArchiveError("history slab descriptor differs");
    }
    if (block.kind == BlockKind::Pattern && block.encoded_len > kMaxGpuPatternBytes) {
        throw ArchiveError("history slab descriptor differs");
    }
}

// Purpose: Admit the complete physical slab order and collect the largest decoded owner.
// Inputs: Completed index and checkpoint. Outputs: Cursor immediately after all literal slab payloads.
std::uint64_t validate_slabs(const HistoryIndex& index, HistoryIndexSummary& summary,
                             const ProgressCheckpoint& checkpoint) {
    std::uint64_t cursor = 0U;
    for (const auto& slab : index.slabs) {
        invoke_archive_checkpoint(checkpoint);
        validate_slab(slab, cursor, index.index_offset);
        cursor += slab.block.encoded_len;
        summary.largest_slab_bytes = std::max(summary.largest_slab_bytes, slab.block.uncompressed_len);
    }
    return cursor;
}

// Purpose: Admit one literal unit and retain its exact slab slice for coverage validation.
// Inputs: Completed index, literal unit and slice collections. Outputs: Records a bounded nonempty slice or empty unit.
void validate_literal(const HistoryIndex& index, const HistoryUnit& unit, SlabSlices& slices) {
    if (unit.depth != 0U || unit.stored_bytes != 0U) {
        throw ArchiveError("history literal unit differs");
    }
    if (unit.decoded_bytes == 0U) {
        if (unit.owner != kHistoryNoUnit || unit.offset != 0U || unit.crc32 != 0U) {
            throw ArchiveError("history empty literal differs");
        }
        return;
    }
    if (unit.owner >= index.slabs.size()) {
        throw ArchiveError("history literal slab differs");
    }
    const auto extent = index.slabs[unit.owner].block.uncompressed_len;
    if (unit.offset > extent || unit.decoded_bytes > extent - unit.offset) {
        throw ArchiveError("history literal slice differs");
    }
    slices[unit.owner].emplace_back(unit.offset, unit.decoded_bytes);
}

// Purpose: Admit one checksummed target frame's earlier bounded reference and physical extent.
// Inputs: Index, current unit ordinal and physical cursor. Outputs: Next cursor and reference counts.
std::uint64_t validate_prefix(const HistoryIndex& index, std::size_t ordinal, std::uint64_t cursor,
                              HistoryIndexSummary& summary) {
    const auto& unit = index.units[ordinal];
    if (unit.owner >= ordinal || unit.decoded_bytes == 0U || unit.stored_bytes == 0U ||
        unit.stored_bytes >= unit.decoded_bytes || unit.offset != cursor ||
        unit.stored_bytes > index.index_offset - cursor) {
        throw ArchiveError("history prefix extent differs");
    }
    const auto& base = index.units[unit.owner];
    if (base.decoded_bytes == 0U || base.depth >= 2U || unit.depth != base.depth + 1U) {
        throw ArchiveError("history prefix depth differs");
    }
    ++summary.prefix_units;
    summary.depth_two_units += unit.depth == 2U;
    return cursor + unit.stored_bytes;
}

// Purpose: Verify exact complete literal coverage and the single-large-member slab rule.
// Inputs: Index and collected literal slices. Outputs: Every slab is fully covered once by complete literal units.
void validate_slab_slices(const HistoryIndex& index, SlabSlices& slices, const ProgressCheckpoint& checkpoint) {
    for (std::size_t i = 0U; i < slices.size(); ++i) {
        invoke_archive_checkpoint(checkpoint);
        auto& ranges = slices[i];
        std::sort(ranges.begin(), ranges.end());
        std::uint64_t cursor = 0U;
        for (const auto& [offset, extent] : ranges) {
            if (offset != cursor) {
                throw ArchiveError("history slab slice coverage differs");
            }
            cursor += extent;
        }
        const auto expected = index.slabs[i].block.uncompressed_len;
        if (cursor != expected) {
            throw ArchiveError("history slab literal coverage differs");
        }
        // Large slabs must have one complete literal owner, even when a
        // collection of smaller slices would cover the same physical extent.
        if (expected > index.slab_target && ranges.size() != 1U) {
            throw ArchiveError("history slab literal coverage differs");
        }
    }
}

// Purpose: Validate original member paths and complete unit usage.
// Inputs: History index and accumulating summary. Outputs: Exact original output count and duplicate member count.
void validate_members(const HistoryIndex& index, HistoryIndexSummary& summary, const ProgressCheckpoint& checkpoint) {
    std::vector<ArchivePathValidationEntry> paths;
    paths.reserve(index.members.size());
    std::vector<bool> used(index.units.size(), false);
    std::uint64_t path_bytes = 0U;
    std::uint32_t regular = 0U;
    for (const auto& member : index.members) {
        invoke_archive_checkpoint(checkpoint);
        if (member.path.size() > kMaxArchivePathBytes || (!member.directory() && member.unit >= index.units.size())) {
            throw ArchiveError("history member metadata differs");
        }
        path_bytes = checked_add_archive_path_metadata_bytes(path_bytes, member.path.size(), "history index");
        paths.push_back({member.path, member.directory(), ArchivePathEncoding::Utf8});
        if (!member.directory()) {
            used[member.unit] = true;
            ++regular;
            summary.original_bytes = checked_add_extracted_output_bytes(
                summary.original_bytes, index.units[member.unit].decoded_bytes, "history original bytes");
        }
    }
    validate_archive_path_set(paths);
    if (!std::ranges::all_of(used, [](bool value) { return value; })) {
        throw ArchiveError("history unit has no original member");
    }
    summary.duplicate_members = regular - static_cast<std::uint32_t>(index.units.size());
}

// Purpose: Read one exact unsigned byte from the ordinary history recipe.
// Inputs: Current stream. Outputs: Decoded byte or ArchiveError for an incomplete record.
std::uint8_t read_byte(std::istream& input) {
    const auto value = input.get();
    if (value == EOF) {
        throw ArchiveError("history recipe is incomplete");
    }
    return static_cast<std::uint8_t>(value);
}

// Purpose: Serialize complete history metadata in the fixed direct native record layout.
// Inputs: Admitted recipe and expected raw size. Outputs: Exact raw recipe bytes.
std::string serialize_recipe(const HistoryIndex& index, std::size_t size, const ProgressCheckpoint& checkpoint) {
    std::ostringstream output(std::ios::out | std::ios::binary);
    write_u32(output, kHistoryRecipeMagic);
    write_u32(output, kFlitzZipHistoryVersion);
    write_u32(output, index.slab_target);
    write_u32(output, static_cast<std::uint32_t>(index.members.size()));
    write_u32(output, static_cast<std::uint32_t>(index.units.size()));
    write_u32(output, static_cast<std::uint32_t>(index.slabs.size()));
    for (const auto& slab : index.slabs) {
        invoke_archive_checkpoint(checkpoint);
        write_u64(output, slab.payload_offset);
        write_u32(output, slab.block.encoded_len);
        write_u32(output, slab.block.uncompressed_len);
        write_u32(output, slab.crc32);
        output.put(static_cast<char>(slab.block.kind));
        output.put(static_cast<char>(slab.block.fill_value));
    }
    for (const auto& unit : index.units) {
        invoke_archive_checkpoint(checkpoint);
        write_u32(output, unit.decoded_bytes);
        write_u32(output, unit.crc32);
        output.put(static_cast<char>(unit.kind));
        output.put(static_cast<char>(unit.depth));
        write_u16(output, 0U);
        write_u32(output, unit.owner);
        write_u64(output, unit.offset);
        write_u32(output, unit.stored_bytes);
    }
    for (const auto& member : index.members) {
        invoke_archive_checkpoint(checkpoint);
        write_u16(output, static_cast<std::uint16_t>(member.path.size()));
        output.write(member.path.data(), static_cast<std::streamsize>(member.path.size()));
        write_u32(output, member.unit);
    }
    auto raw = std::move(output).str();
    if (!output || raw.size() != size) {
        throw ArchiveError("history recipe serialized extent differs");
    }
    return raw;
}

struct RecipeCounts {
    std::uint32_t members = 0U;
    std::uint32_t units = 0U;
    std::uint32_t slabs = 0U;
};

// Purpose: Read and admit the fixed history recipe counts before allocating record vectors.
// Inputs: Recipe stream, raw extent and destination index. Outputs: Bounded exact table counts.
RecipeCounts read_recipe_header(std::istream& input, std::size_t raw_size, HistoryIndex& index) {
    if (read_u32(input) != kHistoryRecipeMagic || read_u32(input) != kFlitzZipHistoryVersion) {
        throw ArchiveError("history recipe header differs");
    }
    index.slab_target = read_u32(input);
    RecipeCounts counts{read_u32(input), read_u32(input), read_u32(input)};
    validate_archive_index_entry_count(counts.members, "history member count exceeds FlitzZip limit");
    const auto minimum = static_cast<std::uint64_t>(counts.members) * kMemberFixedBytes +
                         static_cast<std::uint64_t>(counts.units) * kUnitRecordBytes +
                         static_cast<std::uint64_t>(counts.slabs) * kSlabRecordBytes;
    if (!valid_slab_target(index.slab_target) || counts.units > counts.members || counts.slabs > counts.units ||
        minimum > raw_size - kRecipeHeaderBytes) {
        throw ArchiveError("history recipe count differs");
    }
    return counts;
}

// Purpose: Read one exact native slab descriptor from the raw recipe.
// Inputs: Stream at a slab record. Outputs: Physical extent and existing CPU block descriptor.
HistorySlab read_slab(std::istream& input) {
    HistorySlab slab;
    slab.payload_offset = read_u64(input);
    slab.block.encoded_len = read_u32(input);
    slab.block.uncompressed_len = read_u32(input);
    slab.crc32 = read_u32(input);
    slab.block.kind = static_cast<BlockKind>(read_byte(input));
    slab.block.fill_value = read_byte(input);
    return slab;
}

// Purpose: Read one exact literal or prefix unit record.
// Inputs: Stream at a unit record. Outputs: Original extent, CRC and bounded reference fields.
HistoryUnit read_unit(std::istream& input) {
    HistoryUnit unit;
    unit.decoded_bytes = read_u32(input);
    unit.crc32 = read_u32(input);
    unit.kind = static_cast<HistoryUnitKind>(read_byte(input));
    unit.depth = read_byte(input);
    if (read_u16(input) != 0U) {
        throw ArchiveError("history unit reserved field differs");
    }
    unit.owner = read_u32(input);
    unit.offset = read_u64(input);
    unit.stored_bytes = read_u32(input);
    return unit;
}

// Purpose: Read one original member path and exact unit reference.
// Inputs: Stream at a member record. Outputs: Original path bytes and unit/directory identity.
HistoryMember read_member(std::istream& input) {
    const auto size = read_u16(input);
    if (size > kMaxArchivePathBytes) {
        throw ArchiveError("history member path exceeds FlitzZip limit");
    }
    HistoryMember member{.path = std::string(size, '\0')};
    input.read(member.path.data(), static_cast<std::streamsize>(member.path.size()));
    if (!input) {
        throw ArchiveError("history member path is incomplete");
    }
    member.unit = read_u32(input);
    return member;
}

// Purpose: Decode the exact ordinary history recipe into bounded tables.
// Inputs: Complete raw recipe and admitted physical index geometry. Outputs: Fully validated history metadata.
AdmittedHistoryIndex parse_recipe(std::string raw, std::uint64_t offset, std::uint64_t stored,
                                  const ProgressCheckpoint& checkpoint) {
    const auto size = raw.size();
    std::istringstream input(std::move(raw), std::ios::in | std::ios::binary);
    HistoryIndex index;
    index.index_offset = offset;
    index.index_size = stored;
    const auto counts = read_recipe_header(input, size, index);
    index.slabs.reserve(counts.slabs);
    index.units.reserve(counts.units);
    index.members.reserve(counts.members);
    for (std::uint32_t i = 0U; i < counts.slabs; ++i) {
        invoke_archive_checkpoint(checkpoint);
        index.slabs.push_back(read_slab(input));
    }
    for (std::uint32_t i = 0U; i < counts.units; ++i) {
        invoke_archive_checkpoint(checkpoint);
        index.units.push_back(read_unit(input));
    }
    for (std::uint32_t i = 0U; i < counts.members; ++i) {
        invoke_archive_checkpoint(checkpoint);
        index.members.push_back(read_member(input));
    }
    if (input.peek() != EOF || history_recipe_size(index) != size) {
        throw ArchiveError("history recipe extent differs");
    }
    const auto summary = validate_history_index(index, checkpoint);
    return {std::move(index), summary};
}

}  // namespace

HistoryIndexSummary validate_history_index(const HistoryIndex& index, const ProgressCheckpoint& checkpoint) {
    if (!valid_slab_target(index.slab_target) || index.units.size() > index.members.size() ||
        index.slabs.size() > index.units.size()) {
        throw ArchiveError("history index geometry differs");
    }
    validate_archive_index_entry_count(index.members.size(), "history member count exceeds FlitzZip limit");
    HistoryIndexSummary summary;
    auto cursor = validate_slabs(index, summary, checkpoint);
    SlabSlices slices(index.slabs.size());
    for (std::size_t i = 0U; i < index.units.size(); ++i) {
        invoke_archive_checkpoint(checkpoint);
        const auto& unit = index.units[i];
        if (unit.decoded_bytes > kMaxZstdPrefixBytes) {
            throw ArchiveError("history unit extent differs");
        }
        summary.largest_unit_bytes = std::max(summary.largest_unit_bytes, unit.decoded_bytes);
        if (unit.kind == HistoryUnitKind::Literal) {
            validate_literal(index, unit, slices);
        } else if (unit.kind == HistoryUnitKind::Prefix) {
            cursor = validate_prefix(index, i, cursor, summary);
        } else {
            throw ArchiveError("history unit kind differs");
        }
    }
    if (cursor != index.index_offset) {
        throw ArchiveError("history physical payload coverage differs");
    }
    validate_slab_slices(index, slices, checkpoint);
    validate_members(index, summary, checkpoint);
    return summary;
}

std::size_t history_recipe_size(const HistoryIndex& index) {
    validate_archive_index_entry_count(index.members.size(), "history member count exceeds FlitzZip limit");
    if (index.units.size() > index.members.size() || index.slabs.size() > index.units.size()) {
        throw ArchiveError("history recipe count differs");
    }
    const auto fixed = kRecipeHeaderBytes + index.slabs.size() * kSlabRecordBytes +
                       index.units.size() * kUnitRecordBytes + index.members.size() * kMemberFixedBytes;
    if (fixed > kMaxHistoryRecipeBytes) {
        throw ArchiveError("history recipe exceeds its bounded extent");
    }
    auto size = fixed;
    for (const auto& member : index.members) {
        if (member.path.size() > kMaxArchivePathBytes || member.path.size() > kMaxHistoryRecipeBytes - size) {
            throw ArchiveError("history recipe exceeds its bounded extent");
        }
        size += member.path.size();
    }
    return size;
}

void write_history_index(std::ostream& output, const HistoryIndex& index, const ProgressCheckpoint& checkpoint) {
    const auto size = history_recipe_size(index);
    (void)validate_history_index(index, checkpoint);
    const auto raw = serialize_recipe(index, size, checkpoint);
    const auto bytes = std::as_bytes(std::span(raw));
    invoke_archive_checkpoint(checkpoint);
    std::vector<std::byte> frame;
    if (native_prefix_encode_workspace(9, size) + size <= safe_host_memory_growth_bytes(query_host_memory_snapshot())) {
        NativePrefixEncoder encoder(9);
        frame = encoder.encode(bytes);
    }
    invoke_archive_checkpoint(checkpoint);
    const bool compressed = !frame.empty() && frame.size() < raw.size();
    write_u32(output, kFlitzZipHistoryMagic);
    write_u32(output, kFlitzZipHistoryVersion);
    write_u32(output, compressed ? kCompressedRecipe : kRawRecipe);
    write_u32(output, static_cast<std::uint32_t>(raw.size()));
    write_u32(output, crc32(bytes));
    if (compressed) {
        output.write(reinterpret_cast<const char*>(frame.data()), static_cast<std::streamsize>(frame.size()));
    } else {
        output.write(raw.data(), static_cast<std::streamsize>(raw.size()));
    }
    if (!output) {
        throw ArchiveError("failed to write history index");
    }
}

AdmittedHistoryIndex read_history_index(std::istream& input, std::uint64_t index_offset, std::uint64_t index_size,
                                        const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    if (index_size <= kHistoryEnvelopeBytes || index_size > kMaxHistoryRecipeBytes + kHistoryEnvelopeBytes ||
        read_u32(input) != kFlitzZipHistoryMagic || read_u32(input) != kFlitzZipHistoryVersion) {
        throw ArchiveError("history index envelope differs");
    }
    const auto representation = read_u32(input);
    const auto raw_size = read_u32(input);
    const auto checksum = read_u32(input);
    const auto stored_size = static_cast<std::size_t>(index_size - kHistoryEnvelopeBytes);
    if (representation > kCompressedRecipe || raw_size < kRecipeHeaderBytes || raw_size > kMaxHistoryRecipeBytes ||
        (representation == kRawRecipe && stored_size != raw_size) ||
        (representation == kCompressedRecipe && stored_size >= raw_size)) {
        throw ArchiveError("history index extent differs");
    }
    const auto reserve = 2ULL * raw_size + stored_size +
                         (representation == kCompressedRecipe ? native_prefix_decode_workspace(raw_size) : 0U);
    if (reserve > safe_host_memory_growth_bytes(query_host_memory_snapshot())) {
        throw ArchiveError("history index exceeds FlitzZip memory budget");
    }
    std::string stored(stored_size, '\0');
    input.read(stored.data(), static_cast<std::streamsize>(stored.size()));
    if (!input) {
        throw ArchiveError("history index is incomplete");
    }
    std::string raw;
    if (representation == kCompressedRecipe) {
        NativePrefixDecoder decoder;
        const auto decoded = decoder.decode(std::as_bytes(std::span(stored)), raw_size);
        raw.assign(reinterpret_cast<const char*>(decoded.data()), decoded.size());
    } else {
        raw = std::move(stored);
    }
    if (raw.size() != raw_size || crc32(std::as_bytes(std::span(raw))) != checksum) {
        throw ArchiveError("history index CRC differs");
    }
    return parse_recipe(std::move(raw), index_offset, index_size, checkpoint);
}

}  // namespace flitzzip

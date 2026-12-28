#pragma once

#include "core/archive_block_types.hpp"
#include "core/progress.hpp"
#include "core/resource_limits.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace flitzzip {

// Wire signatures are stable across the product/extension rename; existing archives need no conversion.
constexpr std::uint32_t kFlitzZipMagic = 0x505A5553;              // SUZP
constexpr std::uint32_t kFlitzZipCompactIndexMagic = 0x435A5553;  // SUZC
constexpr std::uint32_t kFlitzZipFooterMagic = 0x465A5553;        // SUZF
constexpr std::uint64_t kFlitzZipFooterBytes = 2U * sizeof(std::uint32_t) + 2U * sizeof(std::uint64_t);
constexpr std::uint32_t kFlitzZipMinReadableVersion = 1;
constexpr std::uint32_t kFlitzZipVersion = 3;
constexpr std::uint32_t kFlitzZipPackedVersion = 16;
constexpr std::uint32_t kFlitzZipCompactIndexVersion = 17;
// Maximum ordinary SUZP/SUZC index version; SUZH uses its own reader.
constexpr std::uint32_t kFlitzZipMaxReadableVersion = kFlitzZipCompactIndexVersion;
constexpr std::size_t kArchiveIndexHeaderBytes = 12U;
constexpr std::size_t kArchiveEntryFixedBytes = 35U;
constexpr std::size_t kCompactIndexEnvelopeBytes = 24U;
constexpr std::size_t kMinCompactIndexBytes = 4096U;
constexpr std::size_t kMaxCompactIndexBytes = 8U * 1024U * 1024U;
constexpr std::uint32_t kMaxPackedGroupBytes = 1024U * 1024U;
constexpr std::uint32_t kMaxPackedGroupFiles = 256U;
constexpr std::size_t kArchiveBlockDescriptorBytes = 2U + 2U * sizeof(std::uint32_t) + sizeof(std::uint64_t);
constexpr std::size_t kPackedLeaderMetadataBytes = 2U * sizeof(std::uint32_t);
constexpr std::size_t kPackedFollowerMetadataBytes = sizeof(std::uint32_t);

// Descriptor-only version requirement, including the version-four pattern bound.
// Zero rejects an unknown kind. Nonzero is not full metadata/payload admission;
// any future composition with newer inner kinds must also inspect its payload.
inline constexpr std::uint32_t minimum_archive_version_for_block(const BlockDescriptor& block) noexcept {
    if (block.kind == BlockKind::Pattern && block.encoded_len > kLegacyGpuPatternBytes) {
        return 4U;
    }
    return minimum_archive_version_for_kind(block.kind);
}

// A file slice of one shared, fully checksummed decoded CPU group.
struct PackedMember {
    std::uint32_t slice_offset = 0U;
    std::uint32_t group_crc32 = 0U;

    bool operator==(const PackedMember&) const = default;
};

struct ArchiveEntry {
    std::string path;
    bool directory = false;
    std::uint64_t uncompressed_size = 0;
    std::uint64_t payload_offset = 0;
    std::uint64_t payload_size = 0;
    std::uint32_t crc32 = 0;
    std::vector<BlockDescriptor> blocks{};
    std::optional<PackedMember> packed = std::nullopt;
};

struct ArchiveIndex {
    std::vector<ArchiveEntry> entries;
    std::uint32_t version = kFlitzZipVersion;
    std::uint64_t index_offset = 0;
    std::uint64_t index_size = 0;
    std::uint32_t decoded_index_size = 0U;
    bool compact_index_lanes = false;
};

// The shared stored extent and full decoded identity, independent of each file slice.
struct PackedGroupIdentity {
    std::uint64_t payload_offset = 0U;
    std::uint64_t stored_bytes = 0U;
    std::uint32_t decoded_bytes = 0U;
    std::uint32_t crc32 = 0U;
    BlockKind method = BlockKind::Raw;

    bool operator==(const PackedGroupIdentity&) const = default;
};

// Purpose: Identify a previously admitted packed group for sequential validation and readback reuse.
// Inputs: One packed entry with admitted geometry. Outputs: Identity shared by all of its member slices.
PackedGroupIdentity packed_group_identity(const ArchiveEntry& entry) noexcept;

// Purpose: Admit the geometry of one versioned packed member.
// Inputs: Parsed or completed native entry. Outputs: Returns normally for ordinary or bounded packed entries.
void validate_packed_member_geometry(const ArchiveEntry& entry);

// Purpose: Serialize only the native index records, leaving footer framing to the archive writer.
// Inputs: Caller-owned output positioned at the index start and bounded entry/block metadata.
// Outputs: Appends the index; rejects unsupported versions, block kinds, pattern bounds and failed writes.
void write_archive_index(std::ostream& output, const ArchiveIndex& index);

// Purpose: Serialize the exact decoded index for a selected outer format version without copying metadata.
// Inputs: Ordinary index and explicit supported wire version. Outputs: Same native records with that header version.
void write_archive_index(std::ostream& output, const ArchiveIndex& index, std::uint32_t version);

// Purpose: Parse bounded native index records from their exact starting position.
// Inputs: Caller-owned input positioned at the index magic; seeking is optional.
// Outputs: Parsed records or ArchiveError on malformed metadata. The archive reader separately validates the footer,
// exact index consumption, payload extents, entry aggregates and paths before decoding or publication.
ArchiveIndex read_archive_index(std::istream& input);

// Parse exactly one index extent from the current input position without entering the following bytes.
// Count checks use the declared extent. The synchronous checkpoint runs before each bounded input read.
ArchiveIndex read_archive_index(std::istream& input, std::uint64_t index_size,
                                const ProgressCheckpoint& checkpoint = {});

// Purpose: Write a little-endian unsigned 16-bit integer to a binary stream.
// Inputs: `output` is the destination stream and `value` is the integer to encode.
// Outputs: Appends two bytes; throws `ArchiveError` on stream failure.
void write_u16(std::ostream& output, std::uint16_t value);

// Purpose: Write a little-endian unsigned 32-bit integer to a binary stream.
// Inputs: `output` is the destination stream and `value` is the integer to encode.
// Outputs: Appends four bytes; throws `ArchiveError` on stream failure.
void write_u32(std::ostream& output, std::uint32_t value);

// Purpose: Write a little-endian unsigned 64-bit integer to a binary stream.
// Inputs: `output` is the destination stream and `value` is the integer to encode.
// Outputs: Appends eight bytes; throws `ArchiveError` on stream failure.
void write_u64(std::ostream& output, std::uint64_t value);

// Purpose: Read a little-endian unsigned 16-bit integer from a binary stream.
// Inputs: `input` is the source stream positioned at the encoded integer.
// Outputs: Returns the decoded value; throws `ArchiveError` on truncation or stream failure.
std::uint16_t read_u16(std::istream& input);

// Purpose: Read a little-endian unsigned 32-bit integer from a binary stream.
// Inputs: `input` is the source stream positioned at the encoded integer.
// Outputs: Returns the decoded value; throws `ArchiveError` on truncation or stream failure.
std::uint32_t read_u32(std::istream& input);

// Purpose: Read a little-endian unsigned 64-bit integer from a binary stream.
// Inputs: `input` is the source stream positioned at the encoded integer.
// Outputs: Returns the decoded value; throws `ArchiveError` on truncation or stream failure.
std::uint64_t read_u64(std::istream& input);

}  // namespace flitzzip

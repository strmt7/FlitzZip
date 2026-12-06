#include "core/archive_index.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <istream>
#include <limits>
#include <optional>
#include <ostream>
#include <streambuf>
#include <utility>

namespace flitzzip {
namespace {

constexpr std::uint64_t kMinimumEntryMetadataBytes = kArchiveEntryFixedBytes;
constexpr std::uint64_t kMinimumBlockMetadataBytes = kArchiveBlockDescriptorBytes;
static_assert(kMaxArchivePathBytes <= std::numeric_limits<std::uint16_t>::max());

// The parser owns only the current read window. The extent ends before the footer even when bytes follow it.
class IndexReadBuffer final : public std::streambuf {
  public:
    IndexReadBuffer(std::istream& input, std::uint64_t size, const ProgressCheckpoint& checkpoint)
        : input_(input), unread_bytes_(size), checkpoint_(checkpoint) {
        auto* const begin = window_.data();
        setg(begin, begin, begin);
    }

    [[nodiscard]] std::uint64_t remaining() const noexcept {
        return unread_bytes_ + static_cast<std::uint64_t>(egptr() - gptr());
    }

  private:
    int_type underflow() override {
        if (gptr() != egptr()) {
            return traits_type::to_int_type(*gptr());
        }
        if (unread_bytes_ == 0U) {
            return traits_type::eof();
        }
        invoke_archive_checkpoint(checkpoint_);
        const auto count = static_cast<std::streamsize>(std::min<std::uint64_t>(unread_bytes_, window_.size()));
        auto* const begin = window_.data();
        input_.read(begin, count);
        if (!input_ || input_.gcount() != count) {
            throw ArchiveError("archive index is truncated");
        }
        unread_bytes_ -= static_cast<std::uint64_t>(count);
        setg(begin, begin, begin + count);
        return traits_type::to_int_type(*gptr());
    }

    std::istream& input_;
    std::uint64_t unread_bytes_;
    const ProgressCheckpoint& checkpoint_;
    std::array<char, 64U * 1024U> window_{};
};

// Purpose: Write an unsigned integer in little-endian byte order.
// Inputs: `output` is an open binary stream and `value` is the integral value.
// Outputs: Appends `sizeof(T)` bytes; throws `ArchiveError` on stream failure.
template <typename T> void write_le(std::ostream& output, T value) {
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        output.put(static_cast<char>((static_cast<std::uint64_t>(value) >> (i * 8U)) & 0xFFU));
    }
    if (!output) {
        throw ArchiveError("failed to write archive metadata");
    }
}

// Purpose: Read an unsigned integer in little-endian byte order.
// Inputs: `input` is an open binary stream positioned at the integer.
// Outputs: Returns the decoded value; throws `ArchiveError` on truncation.
template <typename T> T read_le(std::istream& input) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        const int ch = input.get();
        if (ch == EOF) {
            throw ArchiveError("archive metadata is truncated");
        }
        value |= static_cast<std::uint64_t>(static_cast<unsigned char>(ch)) << (i * 8U);
    }
    return static_cast<T>(value);
}

// Purpose: Query remaining metadata bytes without changing the caller's stream state or exception mask.
// Inputs: `input` is the archive-index stream after a successful read.
// Outputs: Remaining bytes or an empty optional when end seeking is unsupported; failed position restoration throws.
std::optional<std::uint64_t> stream_bytes_remaining(std::istream& input) {
    // The three successfully decoded header fields establish a live input buffer before this helper is called.
    auto& buffer = *input.rdbuf();
    const auto current = buffer.pubseekoff(0, std::ios::cur, std::ios::in);
    if (current == std::istream::pos_type(-1)) {
        return std::nullopt;
    }
    // Probe the buffer directly: unsupported seeking must not trip the caller's failbit exception policy.
    const auto end = buffer.pubseekoff(0, std::ios::end, std::ios::in);
    // A failed end query may still move a custom buffer. Never resume parsing at an unverified position.
    if (buffer.pubseekoff(0, std::ios::cur, std::ios::in) != current &&
        buffer.pubseekpos(current, std::ios::in) != current) {
        throw ArchiveError("failed to restore archive metadata stream position");
    }
    if (end == std::istream::pos_type(-1) || end < current) {
        return std::nullopt;
    }
    return static_cast<std::uint64_t>(end - current);
}

// Purpose: Reject record counts that cannot fit in the remaining metadata bytes.
// Inputs: `input` is the seekable index stream, `count` is the declared record count, and `minimum_record_bytes` is the
// smallest valid encoded record. Outputs: Returns normally when the count is plausible; throws `ArchiveError` before
// any large reserve on impossible counts.
void reject_count_exceeding_stream(std::istream& input, const IndexReadBuffer* bounded, std::uint64_t count,
                                   std::uint64_t minimum_record_bytes, const char* message) {
    const auto remaining = bounded ? std::optional(bounded->remaining()) : stream_bytes_remaining(input);
    if (remaining.has_value() && count > (*remaining / minimum_record_bytes)) {
        throw ArchiveError(message);
    }
}

// Track one contiguous group across index-only directories and empty ordinary files.
class PackedGroupTracker {
  public:
    // Purpose: Admit the next file slice without retaining an archive-wide decoded-group map.
    // Inputs: One geometry-admitted index entry. Outputs: Advances or completes the active group.
    void accept(const ArchiveEntry& entry) {
        if (!entry.packed) {
            if (!entry.directory && entry.uncompressed_size != 0U) {
                finish();
            }
            return;
        }
        const auto group = packed_group_identity(entry);
        if (!active_) {
            active_ = group;
            next_slice_ = 0U;
            members_ = 0U;
        }
        if (*active_ != group || entry.packed->slice_offset != next_slice_ || members_ == kMaxPackedGroupFiles) {
            throw ArchiveError("packed archive member sequence differs");
        }
        next_slice_ += static_cast<std::uint32_t>(entry.uncompressed_size);
        ++members_;
        if (next_slice_ == group.decoded_bytes) {
            if (members_ < 2U) {
                throw ArchiveError("packed archive group requires multiple members");
            }
            active_.reset();
        }
    }

    // Purpose: Expand one compact follower from the active, bounded in-index group leader.
    // Inputs: Follower entry and its explicit slice offset. Outputs: Original full descriptor and group CRC.
    void expand_follower(ArchiveEntry& entry, std::uint32_t slice) const {
        if (!active_ || slice == 0U) {
            throw ArchiveError("packed archive follower has no active group");
        }
        entry.packed = PackedMember{slice, active_->crc32};
        entry.blocks.push_back(
            {active_->method, 0U, active_->decoded_bytes, 0U, static_cast<std::uint32_t>(active_->stored_bytes)});
    }

    // Purpose: Require the active group to have been covered by its complete ordered member sequence.
    // Inputs: None. Outputs: Throws if an incomplete group would cross an ordinary file or the index end.
    void finish() const {
        if (active_) {
            throw ArchiveError("packed archive member sequence is incomplete");
        }
    }

  private:
    std::optional<PackedGroupIdentity> active_;
    std::uint32_t next_slice_ = 0U;
    std::uint32_t members_ = 0U;
};

// Purpose: Reject archive-index shapes that would exceed bounded parser memory.
// Inputs: `index` is the in-memory metadata tree about to be serialized.
// Outputs: Returns normally for bounded indexes; throws `ArchiveError` before count truncation or oversized metadata
// emission.
void reject_unbounded_index_shape(const ArchiveIndex& index, std::uint32_t version) {
    validate_archive_index_entry_count(index.entries.size(), "archive entry count exceeds FlitzZip resource limit");
    std::uint64_t total_blocks = 0;
    std::uint64_t total_path_bytes = 0;
    PackedGroupTracker packed_groups;
    for (const auto& entry : index.entries) {
        if (entry.packed && version < kFlitzZipPackedVersion) {
            throw ArchiveError("packed archive member is not supported by its version");
        }
        validate_packed_member_geometry(entry);
        packed_groups.accept(entry);
        if (entry.path.size() > kMaxArchivePathBytes) {
            throw ArchiveError("archive path exceeds FlitzZip resource limit");
        }
        total_path_bytes =
            checked_add_archive_path_metadata_bytes(total_path_bytes, entry.path.size(), "archive index");
        total_blocks = checked_add_archive_index_blocks(total_blocks, entry.blocks.size(),
                                                        "archive block count exceeds per-entry resource limit",
                                                        "archive block count exceeds total resource limit");
    }
    packed_groups.finish();
}

}  // namespace

// Purpose: Serialize a 16-bit unsigned value in native-index little-endian order.
// Inputs: Writable binary output and the value; the stream remains caller-owned.
// Outputs: Appends two bytes or throws ArchiveError on a failed write.
void write_u16(std::ostream& output, std::uint16_t value) {
    write_le(output, value);
}

// Purpose: Serialize a 32-bit unsigned value in native-index little-endian order.
// Inputs: Writable binary output and the value; the stream remains caller-owned.
// Outputs: Appends four bytes or throws ArchiveError on a failed write.
void write_u32(std::ostream& output, std::uint32_t value) {
    write_le(output, value);
}

// Purpose: Serialize a 64-bit unsigned value in native-index little-endian order.
// Inputs: Writable binary output and the value; the stream remains caller-owned.
// Outputs: Appends eight bytes or throws ArchiveError on a failed write.
void write_u64(std::ostream& output, std::uint64_t value) {
    write_le(output, value);
}

// Purpose: Decode a little-endian 16-bit native-index value.
// Inputs: Caller-owned binary input positioned at the value.
// Outputs: Consumes two bytes and returns the value; truncation throws ArchiveError.
std::uint16_t read_u16(std::istream& input) {
    return read_le<std::uint16_t>(input);
}

// Purpose: Decode a little-endian 32-bit native-index value.
// Inputs: Caller-owned binary input positioned at the value.
// Outputs: Consumes four bytes and returns the value; truncation throws ArchiveError.
std::uint32_t read_u32(std::istream& input) {
    return read_le<std::uint32_t>(input);
}

// Purpose: Decode a little-endian 64-bit native-index value.
// Inputs: Caller-owned binary input positioned at the value.
// Outputs: Consumes eight bytes and returns the value; truncation throws ArchiveError.
std::uint64_t read_u64(std::istream& input) {
    return read_le<std::uint64_t>(input);
}

namespace {

// Purpose: Enforce the block-kind capabilities declared by each native archive version.
// Inputs: `kind` is a serialized block kind and `version` is a supported native format version.
// Outputs: Returns whether that version defines the requested block kind.
bool block_kind_supported_in_version(BlockKind kind, std::uint32_t version) {
    const auto minimum = minimum_archive_version_for_kind(kind);
    return minimum != 0U && version >= minimum;
}

// Purpose: Enforce the pattern payload bound declared by each native archive version.
// Inputs: `block` is a serialized descriptor and `version` is a supported native format version.
// Outputs: Throws when a pattern is too short, too long, or not smaller than its decoded block.
void validate_pattern_version_bound(const BlockDescriptor& block, std::uint32_t version) {
    if (block.kind != BlockKind::Pattern) {
        return;
    }
    const auto limit = version >= 4U ? kMaxGpuPatternBytes : kLegacyGpuPatternBytes;
    if (block.encoded_len < 2U || block.encoded_len > limit || block.encoded_len >= block.uncompressed_len) {
        throw ArchiveError("archive pattern length is invalid for its version");
    }
}

// Purpose: Decode a descriptor without duplicating the versioned block-kind capability table.
// Inputs: Untrusted binary input and an already admitted native format version.
// Outputs: Returns a descriptor; truncation, unknown kinds and version/pattern violations throw ArchiveError.
BlockDescriptor read_block_descriptor(std::istream& input, std::uint32_t version) {
    const int kind_raw = input.get();
    const int fill_raw = input.get();
    if (kind_raw == EOF || fill_raw == EOF) {
        throw ArchiveError("archive block is truncated");
    }
    const auto kind = static_cast<BlockKind>(kind_raw);
    if (!block_kind_supported_in_version(kind, kFlitzZipMaxReadableVersion)) {
        throw ArchiveError("archive block has unknown encoding kind");
    }
    if (!block_kind_supported_in_version(kind, version)) {
        throw ArchiveError("archive block kind is not supported by its version");
    }
    auto block = BlockDescriptor{
        .kind = kind,
        .fill_value = static_cast<std::uint8_t>(fill_raw),
        .uncompressed_len = read_u32(input),
        .encoded_offset = read_u64(input),
        .encoded_len = read_u32(input),
    };
    validate_pattern_version_bound(block, version);
    return block;
}

}  // namespace

PackedGroupIdentity packed_group_identity(const ArchiveEntry& entry) noexcept {
    const auto& block = entry.blocks.front();
    return {.payload_offset = entry.payload_offset,
            .stored_bytes = entry.payload_size,
            .decoded_bytes = block.uncompressed_len,
            .crc32 = entry.packed->group_crc32,
            .method = block.kind};
}

void validate_packed_member_geometry(const ArchiveEntry& entry) {
    if (!entry.packed) {
        return;
    }
    if (entry.directory || entry.uncompressed_size == 0U || entry.blocks.size() != 1U) {
        throw ArchiveError("packed archive member geometry differs");
    }
    const auto& block = entry.blocks.front();
    if (!is_cpu_compressed_kind(block.kind) || block.fill_value != 0U || block.encoded_offset != 0U ||
        block.uncompressed_len > kMaxPackedGroupBytes || block.encoded_len == 0U ||
        block.encoded_len >= block.uncompressed_len || entry.payload_size != block.encoded_len ||
        entry.uncompressed_size > block.uncompressed_len ||
        entry.packed->slice_offset > block.uncompressed_len - entry.uncompressed_size) {
        throw ArchiveError("packed archive member geometry differs");
    }
}

// Purpose: Serialize a native index using only block kinds defined by its declared format version.
// Inputs: `output` is an open binary stream and `index` contains bounded archive metadata.
// Outputs: Writes the index or throws `ArchiveError` for invalid versions, kinds, or stream failures.
void write_archive_index(std::ostream& output, const ArchiveIndex& index) {
    write_archive_index(output, index, index.version);
}

void write_archive_index(std::ostream& output, const ArchiveIndex& index, std::uint32_t version) {
    reject_unbounded_index_shape(index, version);
    if (version < kFlitzZipMinReadableVersion || version > kFlitzZipMaxReadableVersion) {
        throw ArchiveError("unsupported FlitzZip archive version");
    }
    write_u32(output, kFlitzZipMagic);
    write_u32(output, version);
    write_u32(output, static_cast<std::uint32_t>(index.entries.size()));
    for (const auto& entry : index.entries) {
        write_u16(output, static_cast<std::uint16_t>(entry.path.size()));
        output.write(entry.path.data(), static_cast<std::streamsize>(entry.path.size()));
        output.put(entry.packed ? '\2' : entry.directory ? '\1' : '\0');
        write_u64(output, entry.uncompressed_size);
        write_u64(output, entry.payload_offset);
        write_u64(output, entry.payload_size);
        write_u32(output, entry.crc32);
        const bool packed_follower = entry.packed && entry.packed->slice_offset != 0U;
        write_u32(output, packed_follower ? 0U : static_cast<std::uint32_t>(entry.blocks.size()));
        if (entry.packed) {
            write_u32(output, entry.packed->slice_offset);
            if (packed_follower) {
                continue;  // The active leader owns the complete shared descriptor and group CRC.
            }
            write_u32(output, entry.packed->group_crc32);
        }
        for (const auto& block : entry.blocks) {
            if (!block_kind_supported_in_version(block.kind, version)) {
                throw ArchiveError("archive block kind is not supported by its version");
            }
            validate_pattern_version_bound(block, version);
            output.put(static_cast<char>(block.kind));
            output.put(static_cast<char>(block.fill_value));
            write_u32(output, block.uncompressed_len);
            write_u64(output, block.encoded_offset);
            write_u32(output, block.encoded_len);
        }
    }
}

namespace {

// Read the wire format once for both the standalone parser and the file's exact footer-admitted extent.
ArchiveIndex parse_archive_index(std::istream& input, const IndexReadBuffer* bounded) {
    ArchiveIndex index;
    const auto magic = read_u32(input);
    if (magic != kFlitzZipMagic) {
        throw ArchiveError("not a FlitzZip archive");
    }
    const auto version = read_u32(input);
    if (version < kFlitzZipMinReadableVersion || version > kFlitzZipMaxReadableVersion) {
        throw ArchiveError("unsupported FlitzZip archive version");
    }
    index.version = version;
    const auto entry_count = read_u32(input);
    validate_archive_index_entry_count(entry_count, "archive entry count is unreasonable");
    reject_count_exceeding_stream(input, bounded, entry_count, kMinimumEntryMetadataBytes,
                                  "archive entry count exceeds index size");
    index.entries.reserve(entry_count);
    std::uint64_t total_blocks = 0;
    std::uint64_t total_path_bytes = 0;
    PackedGroupTracker packed_groups;
    for (std::uint32_t i = 0; i < entry_count; ++i) {
        const auto path_len = read_u16(input);
        if (path_len > kMaxArchivePathBytes) {
            throw ArchiveError("archive path exceeds FlitzZip resource limit");
        }
        total_path_bytes = checked_add_archive_path_metadata_bytes(total_path_bytes, path_len, "archive index");
        std::string path(path_len, '\0');
        input.read(path.data(), path_len);
        if (input.gcount() != path_len) {
            throw ArchiveError("archive path is truncated");
        }
        ArchiveEntry entry;
        entry.path = std::move(path);
        const auto directory_flag = input.get();
        if (directory_flag == EOF) {
            throw ArchiveError("archive entry flags are truncated");
        }
        const bool packed = directory_flag == 2 && version >= kFlitzZipPackedVersion;
        if (directory_flag != 0 && directory_flag != 1 && !packed) {
            throw ArchiveError("archive directory flag is invalid");
        }
        entry.directory = directory_flag == 1;
        entry.uncompressed_size = read_u64(input);
        entry.payload_offset = read_u64(input);
        entry.payload_size = read_u64(input);
        entry.crc32 = read_u32(input);
        const auto block_count = read_u32(input);
        if (packed) {
            const auto slice = read_u32(input);
            if (block_count == 0U) {
                packed_groups.expand_follower(entry, slice);
            } else if (block_count == 1U && slice == 0U) {
                entry.packed = PackedMember{slice, read_u32(input)};
            } else {
                throw ArchiveError("packed archive leader or follower geometry differs");
            }
        }
        // Count expanded follower descriptors against the same in-memory resource limit.
        const auto admitted_blocks = packed ? 1U : block_count;
        total_blocks =
            checked_add_archive_index_blocks(total_blocks, admitted_blocks, "archive block count is unreasonable",
                                             "archive total block count is unreasonable");
        reject_count_exceeding_stream(input, bounded, block_count, kMinimumBlockMetadataBytes,
                                      "archive block count exceeds index size");
        entry.blocks.reserve(admitted_blocks);
        for (std::uint32_t j = 0; j < block_count; ++j) {
            entry.blocks.push_back(read_block_descriptor(input, version));
        }
        validate_packed_member_geometry(entry);
        packed_groups.accept(entry);
        index.entries.push_back(std::move(entry));
    }
    packed_groups.finish();
    return index;
}

}  // namespace

ArchiveIndex read_archive_index(std::istream& input) {
    return parse_archive_index(input, nullptr);
}

ArchiveIndex read_archive_index(std::istream& input, std::uint64_t index_size, const ProgressCheckpoint& checkpoint) {
    if (index_size > kMaxArchiveIndexBytes) {
        throw ArchiveError("archive index exceeds FlitzZip resource limit");
    }
    IndexReadBuffer buffer(input, index_size, checkpoint);
    std::istream index_stream(&buffer);
    // Preserve the original callback or source exception if a refill throws inside the stream buffer.
    index_stream.exceptions(std::ios::badbit);
    auto index = parse_archive_index(index_stream, &buffer);
    if (buffer.remaining() != 0U) {
        throw ArchiveError("archive index contains trailing bytes");
    }
    return index;
}

}  // namespace flitzzip

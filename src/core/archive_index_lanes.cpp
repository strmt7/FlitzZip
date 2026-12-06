#include "core/archive_index_lanes.hpp"

#include "core/archive_index.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

namespace flitzzip {
namespace {

constexpr std::string_view kLaneMagic = "SUZL0001";
constexpr std::uint64_t kU64Max = std::numeric_limits<std::uint64_t>::max();

enum Lane : std::size_t {
    Paths,
    Flags,
    Extents,
    Offsets,
    Stored,
    Checksums,
    Counts,
    Packed,
    Kinds,
    Fills,
    Decoded,
    Encoded,
    LaneCount
};

using LaneStreams = std::array<std::string, LaneCount>;

// Purpose: Append one fixed-width, little-endian unsigned wire field.
// Inputs: Destination byte string, value and field width in bytes. Outputs: Appends the complete field.
void append_fixed(std::string& output, std::uint64_t value, std::size_t width) {
    for (std::size_t i = 0; i < width; ++i) {
        output.push_back(static_cast<char>(static_cast<unsigned char>(value >> (8U * i))));
    }
}

// Purpose: Append one canonical unsigned variable-width field.
// Inputs: Destination bytes and value. Outputs: Appends the exact shortest base-128 representation.
void append_var(std::string& output, std::uint64_t value) {
    while (value >= 128U) {
        output.push_back(static_cast<char>(static_cast<unsigned char>((value & 127U) | 128U)));
        value >>= 7U;
    }
    output.push_back(static_cast<char>(static_cast<unsigned char>(value)));
}

// Purpose: Encode a signed residual without signed arithmetic or wraparound.
// Inputs: Destination, actual unsigned value and unsigned predictor. Outputs: False if residual is not representable.
bool append_delta(std::string& output, std::uint64_t value, std::uint64_t base) {
    if (value >= base) {
        const auto distance = value - base;
        if (distance > kU64Max / 2U) {
            return false;
        }
        append_var(output, 2U * distance);
    } else {
        const auto distance = base - value;
        if (distance - 1U > kU64Max / 2U) {
            return false;
        }
        append_var(output, 2U * (distance - 1U) + 1U);
    }
    return true;
}

class ByteCursor {
  public:
    // Purpose: Borrow one exact bounded byte extent.
    // Inputs: Stable bytes. Outputs: Cursor starts at the first byte.
    explicit ByteCursor(std::string_view bytes = {}) : remaining_(bytes) {}

    // Purpose: Consume an exact field or substream.
    // Inputs: Requested bytes. Outputs: Borrowed field; throws before moving beyond the extent.
    std::string_view take(std::size_t bytes) {
        if (bytes > remaining_.size()) {
            throw ArchiveError("compact index lane is incomplete");
        }
        const auto result = remaining_.substr(0, bytes);
        remaining_.remove_prefix(bytes);
        return result;
    }

    // Purpose: Consume one fixed-width unsigned little-endian field.
    // Inputs: Field width in bytes. Outputs: Exact original value.
    std::uint64_t fixed(std::size_t width) {
        std::uint64_t value = 0U;
        for (std::size_t i = 0; i < width; ++i) {
            value |= static_cast<std::uint64_t>(static_cast<unsigned char>(take(1U).front())) << (8U * i);
        }
        return value;
    }

    // Purpose: Read one canonical variable-width unsigned value.
    // Inputs: Current lane position. Outputs: Exact value or ArchiveError for incomplete/noncanonical fields.
    std::uint64_t var() {
        std::uint64_t result = 0U;
        for (unsigned shift = 0U; shift <= 63U; shift += 7U) {
            const auto byte = fixed(1U);
            if (shift == 63U && byte > 1U) {
                break;
            }
            result |= (byte & 127U) << shift;
            if (byte < 128U) {
                if (shift != 0U && byte == 0U) {
                    break;
                }
                return result;
            }
        }
        throw ArchiveError("compact index lane integer differs");
    }

    // Purpose: Recover one original unsigned value from its canonical signed residual.
    // Inputs: Unsigned predictor. Outputs: Exact value or ArchiveError on inconsistent arithmetic.
    std::uint64_t delta(std::uint64_t base) {
        const auto code = var();
        if ((code & 1U) == 0U) {
            const auto distance = code / 2U;
            if (distance <= kU64Max - base) {
                return base + distance;
            }
        } else {
            const auto distance = code / 2U + 1U;
            if (distance <= base) {
                return base - distance;
            }
        }
        throw ArchiveError("compact index lane residual differs");
    }

    // Purpose: Report unread bytes in the borrowed lane.
    // Inputs: None. Outputs: Exact remaining extent without advancing the cursor.
    [[nodiscard]] std::size_t remaining() const noexcept {
        return remaining_.size();
    }

  private:
    std::string_view remaining_;
};

using LaneReaders = std::array<ByteCursor, LaneCount>;

struct EntryFields {
    std::uint64_t flag = 0U;
    std::uint64_t extent = 0U;
    std::uint64_t offset = 0U;
    std::uint64_t stored = 0U;
    std::uint64_t checksum = 0U;
    std::uint64_t blocks = 0U;
};

// Purpose: Preserve the exact original header and obtain its versioned entry count.
// Inputs: Header bytes. Outputs: Count for the original version-17 representation.
std::uint64_t index_entry_count(std::string_view header) {
    ByteCursor cursor(header);
    if (cursor.fixed(4U) != kFlitzZipMagic || cursor.fixed(4U) != kFlitzZipCompactIndexVersion) {
        throw ArchiveError("compact index lane header differs");
    }
    return cursor.fixed(4U);
}

// Purpose: Advance the independent physical cursor across ordinary or shared payload extents.
// Inputs: Previous cursor and actual entry metadata. Outputs: Next maximal physical extent.
std::uint64_t next_payload_cursor(std::uint64_t cursor, const EntryFields& entry) {
    if (entry.stored > kU64Max - entry.offset) {
        throw ArchiveError("compact index lane payload extent differs");
    }
    return std::max(cursor, entry.offset + entry.stored);
}

// Purpose: Read the exact fixed fields of one previously serialized ordinary index entry.
// Inputs: Cursor immediately after the path. Outputs: Original flag, lengths, position, checksum and block count.
EntryFields read_entry_fields(ByteCursor& source) {
    return {source.fixed(1U), source.fixed(8U), source.fixed(8U), source.fixed(8U), source.fixed(4U), source.fixed(4U)};
}

// Purpose: Encode one member path and fixed entry fields using the current lane predictors.
// Inputs: Original path and preceding path, fixed fields, physical cursor and output lanes.
// Outputs: False only for a residual outside the representable compact range.
bool append_entry_lanes(LaneStreams& lanes, std::string_view path, std::string_view previous, const EntryFields& entry,
                        std::uint64_t cursor) {
    const auto prefix = static_cast<std::size_t>(
        std::mismatch(path.begin(), path.end(), previous.begin(), previous.end()).first - path.begin());
    append_var(lanes[Paths], prefix);
    append_var(lanes[Paths], path.size() - prefix);
    lanes[Paths].append(path.substr(prefix));
    append_fixed(lanes[Flags], entry.flag, 1U);
    append_var(lanes[Extents], entry.extent);
    append_fixed(lanes[Checksums], entry.checksum, 4U);
    append_var(lanes[Counts], entry.blocks);
    return append_delta(lanes[Offsets], entry.offset, cursor) &&
           append_delta(lanes[Stored], entry.stored, entry.extent);
}

// Purpose: Transform the exact original serialized block descriptors of one entry.
// Inputs: Raw descriptor cursor, fixed entry metadata and destination lanes.
// Outputs: False when a complete residual does not fit; otherwise consumes every descriptor.
bool append_descriptor_lanes(ByteCursor& source, const EntryFields& entry, LaneStreams& lanes) {
    std::uint64_t logical = 0U;
    std::uint64_t physical = 0U;
    for (std::uint64_t i = 0; i < entry.blocks; ++i) {
        append_fixed(lanes[Kinds], source.fixed(1U), 1U);
        append_fixed(lanes[Fills], source.fixed(1U), 1U);
        const auto decoded = source.fixed(4U);
        const auto offset = source.fixed(8U);
        const auto stored = source.fixed(4U);
        if (logical > entry.extent || !append_delta(lanes[Decoded], decoded, entry.extent - logical) ||
            !append_delta(lanes[Encoded], offset, physical) || !append_delta(lanes[Encoded], stored, decoded)) {
            return false;
        }
        logical += decoded;
        physical += stored;
    }
    return true;
}

// Purpose: Recover one exact path from its predecessor and its literal suffix.
// Inputs: Path lane and preceding path. Outputs: Complete original UTF-8 byte string.
std::string read_lane_path(ByteCursor& paths, std::string_view previous) {
    const auto prefix = paths.var();
    const auto suffix = paths.var();
    if (prefix > previous.size() || prefix > kMaxArchivePathBytes || suffix > kMaxArchivePathBytes - prefix) {
        throw ArchiveError("compact index lane path extent differs");
    }
    std::string path(previous.substr(0, static_cast<std::size_t>(prefix)));
    path.append(paths.take(static_cast<std::size_t>(suffix)));
    return path;
}

// Purpose: Recover one entry's fixed fields without interpreting its payload.
// Inputs: Independent field lanes and current physical predictor. Outputs: Exact original fixed metadata.
EntryFields read_lane_entry(LaneReaders& lanes, std::uint64_t cursor) {
    EntryFields entry;
    entry.flag = lanes[Flags].fixed(1U);
    entry.extent = lanes[Extents].var();
    entry.offset = lanes[Offsets].delta(cursor);
    entry.stored = lanes[Stored].delta(entry.extent);
    entry.checksum = lanes[Checksums].fixed(4U);
    entry.blocks = lanes[Counts].var();
    return entry;
}

// Purpose: Charge exact reconstructed record bytes before appending them.
// Inputs: Original path, fixed fields and remaining decoded index capacity. Outputs: Admits the entire record extent.
void admit_reconstructed_entry(std::string_view path, const EntryFields& entry, std::size_t remaining) {
    const auto packed_bytes =
        entry.flag == 2U ? (entry.blocks == 0U ? kPackedFollowerMetadataBytes : kPackedLeaderMetadataBytes) : 0U;
    const auto fixed_bytes = kArchiveEntryFixedBytes + path.size() + packed_bytes;
    if (entry.flag > 2U || (entry.flag == 2U && entry.blocks > 1U) || fixed_bytes > remaining ||
        entry.blocks > (remaining - fixed_bytes) / kArchiveBlockDescriptorBytes) {
        throw ArchiveError("compact index lane entry extent differs");
    }
}

// Purpose: Rebuild the exact original entry fixed fields and path.
// Inputs: Output, original path and recovered fields. Outputs: Appends the canonical ordinary wire record prefix.
void append_raw_entry(std::string& output, std::string_view path, const EntryFields& entry) {
    append_fixed(output, path.size(), 2U);
    output.append(path);
    append_fixed(output, entry.flag, 1U);
    append_fixed(output, entry.extent, 8U);
    append_fixed(output, entry.offset, 8U);
    append_fixed(output, entry.stored, 8U);
    append_fixed(output, entry.checksum, 4U);
    append_fixed(output, entry.blocks, 4U);
}

// Purpose: Rebuild exact serialized block descriptors from the independent lanes.
// Inputs: Output, original member fields and descriptor lanes. Outputs: Appends every recovered original descriptor.
void append_raw_descriptors(std::string& output, const EntryFields& entry, LaneReaders& lanes) {
    std::uint64_t logical = 0U;
    std::uint64_t physical = 0U;
    for (std::uint64_t i = 0; i < entry.blocks; ++i) {
        if (logical > entry.extent) {
            throw ArchiveError("compact index lane block geometry differs");
        }
        const auto decoded = lanes[Decoded].delta(entry.extent - logical);
        const auto offset = lanes[Encoded].delta(physical);
        const auto stored = lanes[Encoded].delta(decoded);
        if (decoded > std::numeric_limits<std::uint32_t>::max() || stored > std::numeric_limits<std::uint32_t>::max()) {
            throw ArchiveError("compact index lane block extent differs");
        }
        append_fixed(output, lanes[Kinds].fixed(1U), 1U);
        append_fixed(output, lanes[Fills].fixed(1U), 1U);
        append_fixed(output, decoded, 4U);
        append_fixed(output, offset, 8U);
        append_fixed(output, stored, 4U);
        logical += decoded;
        physical += stored;
    }
}

// Purpose: Materialize all exact lanes with one explicit length table.
// Inputs: Original header and complete lanes. Outputs: Bounded transformed bytes, or no candidate.
std::optional<std::string> assemble_lanes(std::string_view header, const LaneStreams& lanes) {
    std::size_t size = kLaneMagic.size() + header.size() + LaneCount * 4U;
    for (const auto& lane : lanes) {
        if (lane.size() > kMaxCompactIndexBytes - size) {
            return std::nullopt;
        }
        size += lane.size();
    }
    std::string result;
    result.reserve(size);
    result.append(kLaneMagic);
    result.append(header);
    for (const auto& lane : lanes) {
        append_fixed(result, lane.size(), 4U);
    }
    for (const auto& lane : lanes) {
        result.append(lane);
    }
    return result;
}

}  // namespace

std::optional<std::string> encode_compact_index_lanes(std::string_view raw, const ProgressCheckpoint& checkpoint) {
    ByteCursor source(raw);
    const auto header = source.take(kArchiveIndexHeaderBytes);
    const auto count = index_entry_count(header);
    LaneStreams lanes;
    std::string_view previous;
    std::uint64_t cursor = 0U;
    for (std::uint64_t i = 0; i < count; ++i) {
        if (i % 256U == 0U) {
            invoke_archive_checkpoint(checkpoint);
        }
        const auto path = source.take(static_cast<std::size_t>(source.fixed(2U)));
        const auto entry = read_entry_fields(source);
        if (!append_entry_lanes(lanes, path, previous, entry, cursor)) {
            return std::nullopt;
        }
        if (entry.flag == 2U) {
            append_var(lanes[Packed], source.fixed(4U));
            if (entry.blocks != 0U) {
                lanes[Packed].append(source.take(4U));
            }
        }
        if (!append_descriptor_lanes(source, entry, lanes)) {
            return std::nullopt;
        }
        previous = path;
        cursor = next_payload_cursor(cursor, entry);
    }
    if (source.remaining() != 0U) {
        throw ArchiveError("compact index source extent differs");
    }
    return assemble_lanes(header, lanes);
}

std::string decode_compact_index_lanes(std::string_view encoded, std::size_t raw_bytes,
                                       const ProgressCheckpoint& checkpoint) {
    ByteCursor source(encoded);
    if (source.take(kLaneMagic.size()) != kLaneMagic || raw_bytes < kArchiveIndexHeaderBytes ||
        raw_bytes > kMaxCompactIndexBytes) {
        throw ArchiveError("compact index lane framing differs");
    }
    const auto header = source.take(kArchiveIndexHeaderBytes);
    const auto count = index_entry_count(header);
    std::array<std::size_t, LaneCount> lengths{};
    for (auto& length : lengths) {
        length = static_cast<std::size_t>(source.fixed(4U));
    }
    LaneReaders lanes;
    for (std::size_t i = 0; i < lanes.size(); ++i) {
        lanes[i] = ByteCursor(source.take(lengths[i]));
    }
    if (source.remaining() != 0U || count > (raw_bytes - kArchiveIndexHeaderBytes) / kArchiveEntryFixedBytes) {
        throw ArchiveError("compact index lane count differs");
    }
    std::string output;
    output.reserve(raw_bytes);
    output.append(header);
    std::string previous;
    std::uint64_t cursor = 0U;
    for (std::uint64_t i = 0; i < count; ++i) {
        if (i % 256U == 0U) {
            invoke_archive_checkpoint(checkpoint);
        }
        auto path = read_lane_path(lanes[Paths], previous);
        const auto entry = read_lane_entry(lanes, cursor);
        admit_reconstructed_entry(path, entry, raw_bytes - output.size());
        append_raw_entry(output, path, entry);
        if (entry.flag == 2U) {
            const auto slice = lanes[Packed].var();
            if (slice > std::numeric_limits<std::uint32_t>::max()) {
                throw ArchiveError("compact index lane slice extent differs");
            }
            append_fixed(output, slice, 4U);
            if (entry.blocks != 0U) {
                output.append(lanes[Packed].take(4U));
            }
        }
        append_raw_descriptors(output, entry, lanes);
        previous = std::move(path);
        cursor = next_payload_cursor(cursor, entry);
    }
    if (output.size() != raw_bytes ||
        std::ranges::any_of(lanes, [](const auto& lane) { return lane.remaining() != 0U; })) {
        throw ArchiveError("compact index lane reconstruction differs");
    }
    return output;
}

}  // namespace flitzzip

#include "iso/iso_adapter.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/path_text.hpp"

#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flitzzip {
namespace {

// Validation checkpoints are optional synchronous borrows: scans retain no
// callback or caller storage, propagate observer exceptions and publish no files.

constexpr std::size_t kIsoSectorBytes = 2048U;
constexpr std::uint64_t kIsoPrimaryVolumeDescriptorSector = 16U;
constexpr std::uint64_t kIsoMaxVolumeDescriptors = 64U;
constexpr std::uint64_t kIsoDirectoryRecordRootOffset = 156U;
constexpr std::size_t kIsoRootDirectoryRecordBytes = 34U;
constexpr std::uint8_t kIsoVolumeDescriptorPrimary = 1U;
constexpr std::uint8_t kIsoVolumeDescriptorTerminator = 255U;
constexpr std::uint8_t kIsoDirectoryFlag = 0x02U;
constexpr std::uint8_t kIsoMultiExtentFlag = 0x80U;
constexpr std::size_t kIsoMinimumDirectoryRecordBytes = 34U;
constexpr std::size_t kIsoIoBufferBytes = 256U * 1024U;
constexpr std::string_view kIsoStandardIdentifier = "CD001";

enum class IsoScanMode { PrimaryTree, VerifySingleVolume };

struct IsoDirectoryRecord {
    std::string name;
    bool special = false;
    bool directory = false;
    std::uint32_t extent_sector = 0;
    std::uint32_t data_length = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct IsoVolume {
    IsoDirectoryRecord root;
    std::uint64_t bytes = 0;
};

struct IsoEntryMetadata {
    std::string path;
    bool directory = false;
    std::uint64_t payload_offset = 0;
    std::uint64_t size = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct IsoPendingDirectory {
    std::string path;
    std::uint32_t extent_sector = 0;
    std::uint32_t data_length = 0;
    std::uint32_t depth = 0;
};

struct IsoScanResult {
    std::vector<IsoEntryMetadata> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
    std::uint64_t metadata_work_bytes = 0;
};

// Purpose: Add two ISO byte counters while detecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counters and `message` labels the failing operation.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound.
std::uint64_t checked_add_iso_bytes(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(message);
    }
    return lhs + rhs;
}

// Purpose: Multiply two ISO byte counters while detecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counters and `message` labels the failing operation.
// Outputs: Returns the product or throws `ArchiveError` before wraparound.
std::uint64_t checked_mul_iso_bytes(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (lhs != 0 && rhs > std::numeric_limits<std::uint64_t>::max() / lhs) {
        throw ArchiveError(message);
    }
    return lhs * rhs;
}

// Purpose: Read exactly one byte range from an input stream.
// Inputs: `input` is the ISO stream, `buffer` receives bytes, and `label` names the region.
// Outputs: Fills the buffer or throws when the image is truncated.
void read_exact(std::istream& input, char* buffer, std::size_t size, const char* label) {
    input.read(buffer, static_cast<std::streamsize>(size));
    if (input.gcount() != static_cast<std::streamsize>(size)) {
        throw ArchiveError(std::string(label) + " is truncated");
    }
}

// Open once while the caller owns the source pin. Scanning and payload reads share this stream.
std::ifstream open_iso_image(const PinnedSourceFile& source) {
    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open ISO image: " + path_diagnostic_utf8(source.path()));
    }
    return input;
}

// Purpose: Seek a file stream to a bounded ISO byte offset.
// Inputs: `input` is a seekable ISO stream, `offset` is the absolute byte offset, and `label` names diagnostics.
// Outputs: Positions the stream or throws when the seek cannot be represented/performed.
void seek_iso_offset(std::ifstream& input, std::uint64_t offset, const char* label) {
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError(std::string(label) + " offset is too large to seek safely");
    }
    input.clear();
    input.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    if (!input) {
        throw ArchiveError(std::string("failed to seek ") + label);
    }
}

// Purpose: Parse an ISO 9660 both-endian 32-bit field and require both copies to agree.
// Inputs: `bytes` points to the little-endian field followed by its big-endian duplicate, and `name` labels
// diagnostics. Outputs: Returns the decoded value or throws when the duplicate disagrees.
std::uint32_t parse_iso_both_endian_u32(const unsigned char* bytes, const char* name) {
    const std::uint32_t little = static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U) |
                                 (static_cast<std::uint32_t>(bytes[2]) << 16U) |
                                 (static_cast<std::uint32_t>(bytes[3]) << 24U);
    const std::uint32_t big = (static_cast<std::uint32_t>(bytes[4]) << 24U) |
                              (static_cast<std::uint32_t>(bytes[5]) << 16U) |
                              (static_cast<std::uint32_t>(bytes[6]) << 8U) | static_cast<std::uint32_t>(bytes[7]);
    if (little != big) {
        throw ArchiveError(std::string("ISO both-endian field mismatch: ") + name);
    }
    return little;
}

// Purpose: Decode a both-endian ISO 16-bit field without accepting inconsistent copies.
// Inputs: At least four descriptor bytes and an operation label. Outputs: Agreed field value or ArchiveError.
std::uint16_t parse_iso_both_endian_u16(const unsigned char* bytes, const char* name) {
    const auto little =
        static_cast<std::uint16_t>(static_cast<unsigned>(bytes[0]) | (static_cast<unsigned>(bytes[1]) << 8U));
    const auto big =
        static_cast<std::uint16_t>((static_cast<unsigned>(bytes[2]) << 8U) | static_cast<unsigned>(bytes[3]));
    if (little != big) {
        throw ArchiveError(std::string("ISO both-endian field mismatch: ") + name);
    }
    return little;
}

// Purpose: Return whether an ISO identifier byte is a decimal digit.
// Inputs: `ch` is one byte from an ISO file identifier.
// Outputs: Returns true only for ASCII digits.
bool is_ascii_digit(char ch) {
    return std::isdigit(static_cast<unsigned char>(ch)) != 0;
}

// Purpose: Normalize one ISO 9660 file identifier into a host-safe archive component candidate.
// Inputs: `identifier` is the raw directory-record identifier bytes.
// Outputs: Returns a component name with `;version` and a synthetic trailing dot removed, or a special-marker result
// for current/parent records.
std::pair<std::string, bool> normalize_iso_identifier(std::span<const unsigned char> identifier) {
    if (identifier.size() == 1U && identifier[0] == 0U) {
        return {".", true};
    }
    if (identifier.size() == 1U && identifier[0] == 1U) {
        return {"..", true};
    }
    if (identifier.empty()) {
        throw ArchiveError("ISO directory record has an empty identifier");
    }

    std::string name;
    name.reserve(identifier.size());
    for (const unsigned char byte : identifier) {
        if (byte == '/' || byte == '\\') {
            throw SecurityError("ISO identifier contains a path separator");
        }
        name.push_back(static_cast<char>(byte));
    }

    const auto semicolon = name.rfind(';');
    if (semicolon != std::string::npos && semicolon + 1U < name.size() &&
        std::all_of(name.begin() + static_cast<std::ptrdiff_t>(semicolon + 1U), name.end(), is_ascii_digit)) {
        name.resize(semicolon);
    }
    if (!name.empty() && name.back() == '.') {
        name.pop_back();
    }
    if (name.empty()) {
        throw ArchiveError("ISO identifier normalizes to an empty name");
    }
    return {std::move(name), false};
}

// Purpose: Decode the primary ISO 9660 record's recording date and time.
// Inputs: `date` contains 7 ECMA-119 calendar bytes, ending with a signed 15-minute GMT offset.
// Outputs: Returns the corresponding UTC time or no value for unspecified or invalid dates.
std::optional<ArchiveTimestamp> iso_recording_time(std::span<const unsigned char, 7> date) {
    using namespace std::chrono;
    const auto calendar = year{1900 + date[0]} / month{date[1]} / day{date[2]};
    const auto offset = date[6] < 128 ? static_cast<int>(date[6]) : static_cast<int>(date[6]) - 256;
    if (!calendar.ok() || date[3] > 23 || date[4] > 59 || date[5] > 59 || offset < -48 || offset > 52) {
        return std::nullopt;
    }
    const auto utc = sys_days{calendar} + hours{date[3]} + minutes{date[4]} + seconds{date[5]} - minutes{15 * offset};
    return archive_timestamp_from_posix(utc.time_since_epoch().count(), 0);
}

// Purpose: Convert one ISO directory record into validated metadata.
// Inputs: `record` is the raw record bytes and `label` identifies the parser context.
// Outputs: Returns decoded record metadata, or throws on malformed/unsupported fields.
IsoDirectoryRecord parse_iso_directory_record(std::span<const unsigned char> record, const char* label,
                                              IsoScanMode mode) {
    if (record.size() < kIsoMinimumDirectoryRecordBytes) {
        throw ArchiveError(std::string(label) + " record is too short");
    }
    if (record[1] != 0U) {
        throw ArchiveError("ISO extended attribute records are not supported");
    }
    if (record[26] != 0U || record[27] != 0U) {
        throw ArchiveError("ISO interleaved files are not supported");
    }
    if (mode == IsoScanMode::VerifySingleVolume &&
        parse_iso_both_endian_u16(record.data() + 28U, "record volume sequence number") != 1U) {
        throw ArchiveError("ISO directory record refers to a different volume");
    }
    const auto name_length = static_cast<std::size_t>(record[32]);
    if (name_length == 0U || 33U + name_length > record.size()) {
        throw ArchiveError(std::string(label) + " identifier length is invalid");
    }
    const auto flags = record[25];
    if ((flags & kIsoMultiExtentFlag) != 0U) {
        throw ArchiveError("ISO multi-extent files are not supported");
    }
    const auto [name, special] = normalize_iso_identifier(record.subspan(33U, name_length));
    return IsoDirectoryRecord{
        .name = name,
        .special = special,
        .directory = (flags & kIsoDirectoryFlag) != 0U,
        .extent_sector = parse_iso_both_endian_u32(record.data() + 2U, "extent sector"),
        .data_length = parse_iso_both_endian_u32(record.data() + 10U, "data length"),
        .modified = iso_recording_time(record.subspan<18U, 7U>()),
    };
}

// Purpose: Validate that an ISO extent is fully inside the image and compute its byte offset.
// Inputs: `extent_sector`/`data_length` describe the ISO extent and `archive_size` is the image length.
// Outputs: Returns the payload byte offset or throws before reads can cross EOF.
std::uint64_t validate_iso_extent(std::uint32_t extent_sector, std::uint32_t data_length, std::uint64_t archive_size) {
    const auto offset = checked_mul_iso_bytes(extent_sector, kIsoSectorBytes, "ISO extent offset overflow");
    const auto end = checked_add_iso_bytes(offset, data_length, "ISO extent end overflow");
    if (end > archive_size) {
        throw ArchiveError("ISO extent extends past the end of the image");
    }
    return offset;
}

// Purpose: Read a bounded ISO extent into memory for directory parsing.
// Inputs: `input` is the ISO stream, `extent_sector`/`data_length` describe the directory extent, and `archive_size`
// bounds reads. Outputs: Returns the directory bytes or throws on truncation/resource-limit violations.
std::vector<unsigned char> read_iso_directory_extent(std::ifstream& input, std::uint32_t extent_sector,
                                                     std::uint32_t data_length, std::uint64_t archive_size,
                                                     const ProgressCheckpoint& checkpoint) {
    if (data_length > kMaxArchiveIndexBytes) {
        throw ArchiveError("ISO directory extent exceeds FlitzZip metadata limits");
    }
    const auto offset = validate_iso_extent(extent_sector, data_length, archive_size);
    seek_iso_offset(input, offset, "ISO directory extent");
    std::vector<unsigned char> bytes(data_length);
    std::span<unsigned char> remaining(bytes);
    while (!remaining.empty()) {
        invoke_archive_checkpoint(checkpoint);
        const auto count = std::min(remaining.size(), kIsoIoBufferBytes);
        read_exact(input, reinterpret_cast<char*>(remaining.data()), count, "ISO directory extent");
        remaining = remaining.subspan(count);
    }
    return bytes;
}

// Purpose: Move a directory-scan offset to the next ISO sector boundary inside a directory extent.
// Inputs: `offset` is the current byte offset and `size` is the extent byte count.
// Outputs: Returns the next sector-aligned offset, clamped to the extent size.
std::size_t next_iso_sector_boundary(std::size_t offset, std::size_t size) {
    const auto next = ((static_cast<std::uint64_t>(offset) / kIsoSectorBytes) + 1U) * kIsoSectorBytes;
    return static_cast<std::size_t>(std::min<std::uint64_t>(next, size));
}

// Purpose: Join an ISO child component below a parent archive path.
// Inputs: `parent` is slash-separated and `child` is one normalized ISO identifier.
// Outputs: Returns the child archive path without touching the host filesystem.
std::string join_iso_archive_path(const std::string& parent, const std::string& child) {
    const auto separator_bytes = parent.empty() ? 0U : 1U;
    const auto required_bytes = child.size() + separator_bytes;
    if (required_bytes > kMaxArchivePathBytes || parent.size() > kMaxArchivePathBytes - required_bytes) {
        throw ArchiveError("ISO path exceeds FlitzZip path length limit");
    }
    if (parent.empty()) {
        return child;
    }
    return parent + "/" + child;
}

// Purpose: Admit one unique, non-overlapping ISO directory extent for parsing.
// Inputs: `extents` stores half-open byte intervals; sector/length identify the candidate and `archive_size` bounds it.
// Outputs: Inserts the candidate or throws for zero-length, duplicate, overlapping, or out-of-image metadata.
void insert_iso_directory_extent(std::map<std::uint64_t, std::uint64_t>& extents, std::uint32_t extent_sector,
                                 std::uint32_t data_length, std::uint64_t archive_size) {
    if (data_length == 0U) {
        throw ArchiveError("ISO directory extent is empty");
    }
    const auto start = validate_iso_extent(extent_sector, data_length, archive_size);
    const auto end = checked_add_iso_bytes(start, data_length, "ISO directory extent end overflow");
    const auto next = extents.lower_bound(start);
    if (next != extents.end() && next->first < end) {
        throw ArchiveError("ISO directory extents overlap or reinterpret the same bytes");
    }
    if (next != extents.begin()) {
        const auto previous = std::prev(next);
        if (previous->second > start) {
            throw ArchiveError("ISO directory extents overlap or reinterpret the same bytes");
        }
    }
    extents.emplace(start, end);
}

// Purpose: Admit the basic ISO volume geometry and its Primary Volume Descriptor root directory.
// Inputs: `input` is the ISO stream and `archive_size` is the image length.
// Outputs: Returns the declared volume bound and root, or rejects unsupported geometry and malformed fields.
IsoVolume read_iso_volume(std::ifstream& input, std::uint64_t archive_size, const ProgressCheckpoint& checkpoint,
                          IsoScanMode mode) {
    std::array<unsigned char, kIsoSectorBytes> descriptor{};
    for (std::uint64_t ordinal = 0; ordinal < kIsoMaxVolumeDescriptors; ++ordinal) {
        invoke_archive_checkpoint(checkpoint);
        const auto sector =
            checked_add_iso_bytes(kIsoPrimaryVolumeDescriptorSector, ordinal, "ISO volume descriptor sector overflow");
        const auto offset = checked_mul_iso_bytes(sector, kIsoSectorBytes, "ISO volume descriptor offset overflow");
        if (checked_add_iso_bytes(offset, kIsoSectorBytes, "ISO volume descriptor end overflow") > archive_size) {
            break;
        }
        seek_iso_offset(input, offset, "ISO volume descriptor");
        read_exact(input, reinterpret_cast<char*>(descriptor.data()), descriptor.size(), "ISO volume descriptor");
        if (std::string_view(reinterpret_cast<const char*>(descriptor.data() + 1U), kIsoStandardIdentifier.size()) !=
                kIsoStandardIdentifier ||
            descriptor[6] != 1U) {
            continue;
        }
        if (descriptor[0] == kIsoVolumeDescriptorPrimary) {
            const auto block_size = parse_iso_both_endian_u16(descriptor.data() + 128U, "logical block size");
            if (block_size != kIsoSectorBytes) {
                throw ArchiveError("ISO logical block sizes other than 2048 bytes are not supported");
            }
            const auto volume_blocks = parse_iso_both_endian_u32(descriptor.data() + 80U, "volume space size");
            const auto volume_bytes = checked_mul_iso_bytes(volume_blocks, block_size, "ISO volume size overflow");
            if (volume_bytes == 0U || volume_bytes > archive_size) {
                throw ArchiveError("ISO declared volume size is empty or extends past the image");
            }
            if (mode == IsoScanMode::VerifySingleVolume) {
                if (offset + kIsoSectorBytes > volume_bytes) {
                    throw ArchiveError("ISO primary volume descriptor lies outside the declared volume");
                }
                if (parse_iso_both_endian_u16(descriptor.data() + 120U, "volume set size") != 1U ||
                    parse_iso_both_endian_u16(descriptor.data() + 124U, "volume sequence number") != 1U) {
                    throw ArchiveError("ISO verification requires a single-volume image");
                }
            }
            const auto record_length = static_cast<std::size_t>(descriptor[kIsoDirectoryRecordRootOffset]);
            if (record_length == 0U) {
                throw ArchiveError("ISO root directory record length is invalid");
            }
            if (record_length > kIsoRootDirectoryRecordBytes) {
                throw ArchiveError("ISO root directory record length exceeds fixed descriptor field");
            }
            auto root = parse_iso_directory_record(
                std::span<const unsigned char>(descriptor.data() + kIsoDirectoryRecordRootOffset, record_length),
                "ISO root directory", mode);
            if (!root.directory) {
                throw ArchiveError("ISO root directory record is not a directory");
            }
            return IsoVolume{.root = std::move(root), .bytes = volume_bytes};
        }
        if (descriptor[0] == kIsoVolumeDescriptorTerminator) {
            break;
        }
    }
    throw ArchiveError("ISO primary volume descriptor was not found");
}

// Purpose: Scan a full ISO image and validate metadata before extraction.
// Inputs: The pinned image stream, its measured length, an optional borrowed checkpoint and the scan mode.
// Outputs: Returns trusted extraction metadata; throws on malformed records, unsafe paths, duplicates, or unsupported
// layout.
IsoScanResult scan_iso(std::ifstream& input, std::uint64_t archive_size, const ProgressCheckpoint& checkpoint,
                       IsoScanMode mode) {
    invoke_archive_checkpoint(checkpoint);
    const auto volume = read_iso_volume(input, archive_size, checkpoint, mode);
    const auto& root = volume.root;
    validate_iso_extent(root.extent_sector, root.data_length, volume.bytes);

    IsoScanResult result;
    std::vector<ArchivePathValidationEntry> validation_entries;
    std::map<std::uint64_t, std::uint64_t> directory_extents;
    insert_iso_directory_extent(directory_extents, root.extent_sector, root.data_length, volume.bytes);
    std::vector<IsoPendingDirectory> pending{IsoPendingDirectory{
        .path = {},
        .extent_sector = root.extent_sector,
        .data_length = root.data_length,
        .depth = 0,
    }};

    for (std::size_t directory_index = 0; directory_index < pending.size(); ++directory_index) {
        invoke_archive_checkpoint(checkpoint);
        if (pending.size() > kMaxArchiveEntries) {
            throw ArchiveError("ISO image contains too many directories");
        }
        const auto directory = pending[directory_index];
        result.metadata_work_bytes = checked_add_iso_bytes(result.metadata_work_bytes, directory.data_length,
                                                           "ISO metadata work byte count overflows");
        if (result.metadata_work_bytes > kMaxArchiveIndexBytes) {
            throw ArchiveError("ISO directory metadata work exceeds FlitzZip limits");
        }
        const auto bytes =
            read_iso_directory_extent(input, directory.extent_sector, directory.data_length, volume.bytes, checkpoint);
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            invoke_archive_checkpoint(checkpoint);
            const auto record_length = static_cast<std::size_t>(bytes[offset]);
            if (record_length == 0U) {
                offset = next_iso_sector_boundary(offset, bytes.size());
                continue;
            }
            if (record_length < kIsoMinimumDirectoryRecordBytes || offset + record_length > bytes.size()) {
                throw ArchiveError("ISO directory record length is invalid");
            }
            if (record_length > kIsoSectorBytes - offset % kIsoSectorBytes) {
                throw ArchiveError("ISO directory record crosses a logical sector boundary");
            }
            const auto record = parse_iso_directory_record(
                std::span<const unsigned char>(bytes.data() + static_cast<std::ptrdiff_t>(offset), record_length),
                "ISO directory", mode);
            offset += record_length;
            result.metadata_work_bytes = checked_add_iso_bytes(result.metadata_work_bytes, record_length,
                                                               "ISO directory record work byte count overflows");
            if (result.metadata_work_bytes > kMaxArchiveIndexBytes) {
                throw ArchiveError("ISO directory metadata work exceeds FlitzZip limits");
            }
            if (record.special) {
                continue;
            }
            if (result.entries.size() >= kMaxArchiveEntries) {
                throw ArchiveError("ISO image contains too many entries");
            }
            // Empty files occupy no sectors. Some ISO writers put a placeholder in their extent field.
            const auto payload_offset =
                !record.directory && record.data_length == 0U
                    ? 0U
                    : validate_iso_extent(record.extent_sector, record.data_length, volume.bytes);
            if (directory.depth >= kMaxArchivePathComponents) {
                throw ArchiveError("ISO directory depth exceeds FlitzZip limits");
            }
            const auto path = join_iso_archive_path(directory.path, record.name);
            const auto retained_copies = record.directory ? 3U : 2U;
            result.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
                result.path_metadata_bytes, static_cast<std::uint64_t>(path.size()) * retained_copies,
                "ISO retained path metadata");
            validation_entries.push_back(ArchivePathValidationEntry{
                .path = path,
                .directory = record.directory,
            });
            result.entries.push_back(IsoEntryMetadata{
                .path = path,
                .directory = record.directory,
                .payload_offset = payload_offset,
                .size = record.data_length,
                .modified = record.modified,
            });
            if (record.directory) {
                insert_iso_directory_extent(directory_extents, record.extent_sector, record.data_length, volume.bytes);
                pending.push_back(IsoPendingDirectory{
                    .path = path,
                    .extent_sector = record.extent_sector,
                    .data_length = record.data_length,
                    .depth = directory.depth + 1U,
                });
            } else {
                result.total_file_bytes = checked_add_extracted_output_bytes(
                    result.total_file_bytes, record.data_length, "ISO extracted payload");
            }
        }
    }

    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    return result;
}

// Purpose: Copy a validated ISO file payload into a temporary output file.
// Inputs: `input` is the ISO stream, `entry` is trusted scan metadata, `target` is the final path, and `overwrite`
// controls replacement. Caller-owned progress/observer may interrupt between bounded windows and before
// publication; successful payload bytes advance progress once. Outputs: Publishes the verified file or propagates
// cancellation/failure without replacing the target.
void extract_iso_file_payload(std::ifstream& input, const IsoEntryMetadata& entry, const std::filesystem::path& target,
                              bool overwrite, ProgressState& progress, const ProgressCallback& progress_callback) {
    if (entry.size != 0U) {
        seek_iso_offset(input, entry.payload_offset, "ISO file payload");
    }

    auto temporary_target = reserve_file_publish_target(target);
    try {
        std::ofstream output(temporary_target.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create temporary extracted file: " + path_diagnostic_utf8(target));
        }
        std::array<char, kIsoIoBufferBytes> buffer{};
        std::uint64_t remaining = entry.size;
        while (remaining > 0) {
            publish_progress(progress, progress_callback);
            const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
            read_exact(input, buffer.data(), chunk, "ISO file payload");
            output.write(buffer.data(), static_cast<std::streamsize>(chunk));
            if (!output) {
                throw ArchiveError("failed to write temporary extracted file: " + path_diagnostic_utf8(target));
            }
            remaining -= chunk;
            progress.add_bytes(chunk);
        }
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize temporary extracted file: " + path_diagnostic_utf8(target));
        }
        publish_progress(progress, progress_callback);
        commit_verified_file(temporary_target, target, overwrite, entry.modified);
        cleanup_file_publish_target(temporary_target);
    } catch (...) {
        cleanup_file_publish_target(temporary_target);
        throw;
    }
}

}  // namespace

ArchiveInventory inspect_iso(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    const auto source = pin_source_file(archive_path);
    auto input = open_iso_image(source);
    auto scanned = scan_iso(input, source.size(), checkpoint, IsoScanMode::PrimaryTree);
    ArchiveInventory inventory{.archive_bytes = source.size(), .declared_output_bytes = scanned.total_file_bytes};
    inventory.members.reserve(scanned.entries.size());
    for (auto& entry : scanned.entries) {
        invoke_archive_checkpoint(checkpoint);
        const auto original_bytes = entry.path.size();
        const auto native = std::filesystem::path(normalize_archive_path_key(entry.path));
        entry.path = normalize_entry_name(native);
        validate_utf8_name(entry.path);
        scanned.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            scanned.path_metadata_bytes - original_bytes, entry.path.size(), "ISO inspection path metadata");
        inventory.members.push_back({std::move(entry.path), entry.directory, entry.directory ? 0U : entry.size});
    }
    return inventory;
}

OperationStats verify_iso(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    auto input = open_iso_image(source);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    OperationStats stats;
    stats.input_bytes = source.size();
    {
        const auto scanned = scan_iso(input, stats.input_bytes, checkpoint, IsoScanMode::VerifySingleVolume);
        stats.entries = scanned.entries.size();
        stats.output_bytes = scanned.total_file_bytes;
    }

    // One sequential pass covers shared file extents, sector padding and any bytes beyond the declared volume.
    // Basic ISO 9660 supplies no per-file checksum. Each name contributes its declared size to the logical total.
    seek_iso_offset(input, 0U, "ISO image readback");
    consume_exact_stream_bytes(
        input, stats.input_bytes, [](std::span<const char>) {}, "ISO image readback", checkpoint);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

// Purpose: Extract supported regular-file records from a basic ISO 9660 image.
// Inputs: `archive_path` is untrusted image input, `destination` is the output root, `overwrite` controls final-file
// replacement, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Publishes validated files below `destination` and returns stats, or throws on unsafe metadata or I/O
// failure.
OperationStats extract_iso(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_iso_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_iso_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("ISO restore requires its active extraction staging directory");
    }
    const auto archive_source = pin_source_file(archive_path);
    // Scan is synchronous: borrow the original stateful observer, rather than cloning it.
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    auto input = open_iso_image(archive_source);
    const auto scanned = scan_iso(input, archive_source.size(), validation_checkpoint, IsoScanMode::VerifySingleVolume);
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(scanned.entries.size());
        for (const auto& entry : scanned.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            materialization_paths.push_back({.path = entry.path});
        }
        validate_archive_materialization_paths(materialization_paths);
    }
    auto timestamps =
        collect_archive_directory_timestamps(scanned.entries, output, &IsoEntryMetadata::path, validation_checkpoint);
    create_verified_directories(output.directory);

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(output.directory, entry.path);
        if (entry.directory) {
            create_verified_directories(target);
            progress.finish_entry();
            publish_progress(progress, progress_callback);
            continue;
        }
        extract_iso_file_payload(input, entry, target, output.overwrite, progress, progress_callback);
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
    publish_archive_directory_timestamps(output, std::move(timestamps),
                                         make_archive_progress_checkpoint(progress, progress_callback));

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

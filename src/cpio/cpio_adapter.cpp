#include "cpio/cpio_adapter.hpp"
#include "core/archive_stream_progress.hpp"
#include "cpio/cpio_numeric.hpp"

#include "core/file_manifest.hpp"
#include "core/file_size.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "gzip/gzip_stream.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string_view>
#include <utility>

namespace flitzzip {
namespace {

constexpr std::size_t kCpioHeaderBytes = 110U;
constexpr std::size_t kCpioAlignment = 4U;
constexpr std::size_t kCpioIoBufferBytes = 64U * 1024U;
constexpr std::uint32_t kMaxCpioNameBytes = kMaxArchivePathBytes + 1U;
constexpr std::string_view kCpioNewAsciiMagic = "070701";
constexpr std::string_view kCpioCrcMagic = "070702";
constexpr std::string_view kCpioTrailerName = "TRAILER!!!";
constexpr std::uint32_t kCpioModeMask = 0170000U;
constexpr std::uint32_t kCpioRegularMode = 0100000U;
constexpr std::uint32_t kCpioDirectoryMode = 0040000U;

struct CpioHeader {
    bool crc = false;
    std::uint32_t ino = 0;
    std::uint32_t mode = 0;
    std::uint32_t nlink = 0;
    std::uint32_t filesize = 0;
    std::uint32_t namesize = 0;
    std::uint32_t check = 0;
    std::optional<std::uint32_t> modification_seconds;
};

struct CpioEntryMetadata {
    std::string path;
    bool directory = false;
    bool crc = false;
    std::uint64_t size = 0;
    std::uint64_t payload_offset = 0;
    std::uint32_t check = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct CpioStreamRecord {
    CpioHeader header;
    std::string raw_name;
    bool trailer = false;
};

struct CpioScanResult {
    std::vector<CpioEntryMetadata> entries;
    std::uint64_t total_file_bytes = 0;
};

enum class CpioScanMode { Seekable, Streaming, SeekableReadAll };
enum class CpioPayloadPosition { Indexed, AtPayload };

// Purpose: Return the number of bytes needed to align a CPIO section.
// Inputs: `size` is the current unaligned byte count.
// Outputs: Returns a value in `[0, 3]`.
std::uint64_t cpio_padding(std::uint64_t size) {
    const auto remainder = size % kCpioAlignment;
    return remainder == 0 ? 0 : kCpioAlignment - remainder;
}

// Purpose: Write exactly one byte range to a CPIO output stream.
// Inputs: `output` is the destination stream and `bytes` is the payload to append.
// Outputs: Appends all bytes or throws `ArchiveError` on write failure.
void write_cpio_bytes(std::ostream& output, const char* bytes, std::size_t size) {
    output.write(bytes, static_cast<std::streamsize>(size));
    if (!output) {
        throw ArchiveError("failed to write CPIO archive");
    }
}

// Purpose: Write zero bytes for CPIO section alignment.
// Inputs: `output` is the destination stream and `padding` is the exact byte count.
// Outputs: Appends zero padding or throws `ArchiveError` on write failure.
void write_zero_padding(std::ostream& output, std::uint64_t padding) {
    if (padding == 0) {
        return;
    }
    std::array<char, kCpioAlignment> zeros{};
    write_cpio_bytes(output, zeros.data(), static_cast<std::size_t>(padding));
}

// Purpose: Read an exact byte count from an input stream.
// Inputs: `input` is the archive stream, `buffer` receives bytes, and `label` names the region.
// Outputs: Fills the buffer or throws when the archive is truncated.
void read_exact(std::istream& input, char* buffer, std::size_t size, const char* label,
                const ProgressCheckpoint& checkpoint = {}) {
    std::size_t offset = 0;
    while (offset < size) {
        invoke_archive_checkpoint(checkpoint);
        const auto bytes = std::min(size - offset, kCpioIoBufferBytes);
        input.read(buffer + offset, static_cast<std::streamsize>(bytes));
        if (input.gcount() != static_cast<std::streamsize>(bytes)) {
            throw ArchiveError(std::string(label) + " is truncated");
        }
        offset += bytes;
    }
}

// Purpose: Consume an exact byte count from a possibly non-seekable CPIO stream.
// Inputs: `input` is the source stream, `size` is the byte count, and `label` names the consumed region.
// Outputs: Reads and discards exactly `size` bytes, or throws on truncation/read failure.
void discard_stream_bytes(std::istream& input, std::uint64_t size, const char* label,
                          const ProgressCheckpoint& checkpoint = {}) {
    consume_exact_stream_bytes(input, size, [](std::span<const char>) {}, label, checkpoint);
}

// Purpose: Seek forward by an exact byte count in a CPIO file stream.
// Inputs: `input` is a seekable archive stream, `size` is the byte count, and `label` names the region.
// Outputs: Advances only over an existing extent, or throws on truncation/seek failure.
void skip_file_bytes(std::istream& input, std::uint64_t size, const char* label) {
    if (size == 0) {
        return;
    }
    if (size > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError(std::string(label) + " is too large to seek safely");
    }
    // A successful seek may land beyond EOF. Read the final skipped byte so
    // truncated payload or trailer padding cannot pass validation.
    input.seekg(static_cast<std::streamoff>(size - 1U), std::ios::cur);
    if (!input || input.get() == std::char_traits<char>::eof()) {
        throw ArchiveError(std::string(label) + " is truncated");
    }
}

// Purpose: Consume CPIO bytes using seeking when possible and reads otherwise.
// Inputs: `input` is the archive stream, `size` is the byte count, `label` names the region, and `seekable` selects the
// fast path. Outputs: Advances the stream or throws on truncation/seek failure.
void skip_cpio_payload_bytes(std::istream& input, std::uint64_t size, const char* label, bool seekable,
                             const ProgressCheckpoint& checkpoint = {}) {
    if (seekable) {
        invoke_archive_checkpoint(checkpoint);
        skip_file_bytes(input, size, label);
        invoke_archive_checkpoint(checkpoint);
        return;
    }
    discard_stream_bytes(input, size, label, checkpoint);
}

// Purpose: Parse one eight-digit hexadecimal CPIO header field.
// Inputs: `field` points to eight bytes with no whitespace.
// Outputs: Returns the decoded unsigned value or no value for malformed input.
std::optional<std::uint32_t> try_parse_cpio_hex_field(const char* field) {
    std::uint32_t value = 0;
    const auto end = field + 8U;
    const auto parsed = std::from_chars(field, end, value, 16);
    if (parsed.ec == std::errc{} && parsed.ptr == end) {
        return value;
    }
    return std::nullopt;
}

// Purpose: Read a required hexadecimal CPIO field.
// Inputs: `field` points to eight bytes and `name` labels diagnostics.
// Outputs: Returns the unsigned value or throws on malformed input.
std::uint32_t parse_cpio_hex_field(const char* field, const char* name) {
    const auto value = try_parse_cpio_hex_field(field);
    if (!value) {
        throw ArchiveError(std::string("malformed CPIO hex field: ") + name);
    }
    return *value;
}

// Purpose: Parse one SVR4 new ASCII CPIO header.
// Inputs: `header` is exactly 110 bytes from the archive.
// Outputs: Returns decoded metadata or throws when the magic/header is unsupported.
CpioHeader parse_cpio_header(const std::array<char, kCpioHeaderBytes>& header) {
    const std::string_view magic(header.data(), 6U);
    if (magic != kCpioNewAsciiMagic && magic != kCpioCrcMagic) {
        throw ArchiveError("unsupported or malformed CPIO magic");
    }
    CpioHeader parsed;
    parsed.crc = magic == kCpioCrcMagic;
    parsed.ino = parse_cpio_hex_field(header.data() + 6, "ino");
    parsed.mode = parse_cpio_hex_field(header.data() + 14, "mode");
    parsed.nlink = parse_cpio_hex_field(header.data() + 38, "nlink");
    parsed.modification_seconds = try_parse_cpio_hex_field(header.data() + 46);
    parsed.filesize = parse_cpio_hex_field(header.data() + 54, "filesize");
    parsed.namesize = parse_cpio_hex_field(header.data() + 94, "namesize");
    parsed.check = parse_cpio_hex_field(header.data() + 102, "check");
    return parsed;
}

// Purpose: Format one eight-digit uppercase hexadecimal CPIO field.
// Inputs: `output` receives bytes and `value` is a 32-bit header field.
// Outputs: Appends exactly eight ASCII uppercase hex digits, with checked conversion and no varargs formatting.
void append_cpio_hex_field(std::string& output, std::uint32_t value) {
    const auto encoded = detail::encode_cpio_hex_field(value);
    output.append(encoded.data(), encoded.size());
}

// Purpose: Build one SVR4 new ASCII CPIO header.
// Inputs: `path` is the entry name, `mode` is the CPIO mode bits, `size` is the payload size, and `ino` is a stable
// archive ordinal. `modified` is the unsigned Unix modification time in seconds.
// Outputs: Returns the 110-byte header string.
std::string make_cpio_header(std::string_view path, std::uint32_t mode, std::uint32_t size, std::uint32_t ino,
                             std::uint32_t modified) {
    if (path.size() + 1U > kMaxCpioNameBytes) {
        throw ArchiveError("CPIO entry name is too long");
    }
    std::string header;
    header.reserve(kCpioHeaderBytes);
    header.append(kCpioNewAsciiMagic);
    append_cpio_hex_field(header, ino);
    append_cpio_hex_field(header, mode);
    append_cpio_hex_field(header, 0);
    append_cpio_hex_field(header, 0);
    append_cpio_hex_field(header, 1);
    append_cpio_hex_field(header, modified);
    append_cpio_hex_field(header, size);
    append_cpio_hex_field(header, 0);
    append_cpio_hex_field(header, 0);
    append_cpio_hex_field(header, 0);
    append_cpio_hex_field(header, 0);
    append_cpio_hex_field(header, static_cast<std::uint32_t>(path.size() + 1U));
    append_cpio_hex_field(header, 0);
    if (header.size() != kCpioHeaderBytes) {
        throw ArchiveError("internal CPIO header size mismatch");
    }
    return header;
}

// Purpose: Write one CPIO entry header and name.
// Inputs: `output` is the archive stream and the remaining parameters supply the entry's CPIO header fields.
// Outputs: Appends header/name/alignment padding or throws on writer failure.
void write_cpio_entry_header(std::ostream& output, std::string_view path, std::uint32_t mode, std::uint32_t size,
                             std::uint32_t ino, std::uint32_t modified) {
    const auto header = make_cpio_header(path, mode, size, ino, modified);
    write_cpio_bytes(output, header.data(), header.size());
    write_cpio_bytes(output, path.data(), path.size());
    const char nul = '\0';
    write_cpio_bytes(output, &nul, 1U);
    write_zero_padding(output, cpio_padding(kCpioHeaderBytes + path.size() + 1U));
}

// Purpose: Copy a bounded file payload into a CPIO output stream.
// Inputs: `source` is a regular file path, `output` is the archive stream, and `expected_size` bounds copied bytes.
// Outputs: Writes exactly `expected_size` bytes or throws on read/write failure.
void copy_file_to_cpio(const std::filesystem::path& source, std::ostream& output, std::uint64_t expected_size) {
    std::ifstream input(source, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open file for CPIO archive: " + path_diagnostic_utf8(source));
    }
    std::array<char, kCpioIoBufferBytes> buffer{};
    std::uint64_t remaining = expected_size;
    while (remaining > 0) {
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read(buffer.data(), static_cast<std::streamsize>(chunk));
        if (input.gcount() != static_cast<std::streamsize>(chunk)) {
            throw ArchiveError("failed to read file for CPIO archive: " + path_diagnostic_utf8(source));
        }
        write_cpio_bytes(output, buffer.data(), chunk);
        remaining -= chunk;
    }
}

// The newc CRC variant uses a modulo-2^32 unsigned byte sum, independent of
// signed char and window boundaries. Payload writers and validation share it.
std::uint32_t cpio_byte_sum(std::span<const char> bytes) {
    std::uint32_t sum = 0;
    for (const char value : bytes) {
        sum += static_cast<unsigned char>(value);
    }
    return sum;
}

// Purpose: Position the seekable reader at a validated CPIO payload.
// Inputs: `input` is the seekable archive stream and `entry` supplies its validated offset.
// Outputs: Positions the stream or throws before copying any file bytes.
void seek_cpio_payload(std::istream& input, const CpioEntryMetadata& entry) {
    if (entry.payload_offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError("CPIO payload offset is too large to seek safely");
    }
    input.clear();
    input.seekg(static_cast<std::streamoff>(entry.payload_offset), std::ios::beg);
    if (!input) {
        throw ArchiveError("failed to seek CPIO payload");
    }
}

// Purpose: Copy and verify a CPIO payload before publishing its bytes and modification time.
// Inputs: `input` and `position` identify the payload. `entry` supplies its admitted metadata. `target` and
// `overwrite` specify publication. `progress` and `progress_callback` report transfer and allow cancellation.
// Outputs: Publishes the complete file or throws. Sequential input advances past the payload padding.
void publish_cpio_file(std::istream& input, const CpioEntryMetadata& entry, const std::filesystem::path& target,
                       bool overwrite, ProgressState& progress, const ProgressCallback& progress_callback,
                       CpioPayloadPosition position) {
    const bool sequential = position == CpioPayloadPosition::AtPayload;
    if (!sequential) {
        seek_cpio_payload(input, entry);
    } else if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing CPIO extraction target: " + path_diagnostic_utf8(target));
    }
    const auto temporary_target = reserve_file_publish_target(target);
    std::ofstream output(temporary_target.file, std::ios::binary);
    if (!output) {
        throw ArchiveError("failed to create temporary extracted file: " + path_diagnostic_utf8(target));
    }
    std::array<char, kCpioIoBufferBytes> buffer{};
    std::uint64_t remaining = entry.size;
    std::uint32_t sum = 0;
    while (remaining > 0) {
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        read_exact(input, buffer.data(), chunk, "CPIO file payload");
        if (entry.crc) {
            sum += cpio_byte_sum(std::span<const char>(buffer.data(), chunk));
        }
        output.write(buffer.data(), static_cast<std::streamsize>(chunk));
        if (!output) {
            throw ArchiveError("failed to write temporary extracted file: " + path_diagnostic_utf8(target));
        }
        remaining -= chunk;
        progress.add_bytes(chunk);
        publish_progress(progress, progress_callback);
    }
    if (entry.crc && sum != entry.check) {
        const auto* message = sequential ? "CPIO CRC entry checksum mismatch: "
                                         : "CPIO CRC entry checksum changed between validation and publication: ";
        throw ArchiveError(message + entry.path);
    }
    if (sequential) {
        discard_stream_bytes(input, cpio_padding(entry.size), "CPIO file padding");
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize temporary extracted file: " + path_diagnostic_utf8(target));
    }
    publish_progress(progress, progress_callback);
    commit_verified_file(temporary_target, target, overwrite, entry.modified);
}

// Purpose: Read and checksum a CPIO CRC payload during validation.
// Inputs: `input` is positioned at the payload, `size` is the expected payload size.
// Outputs: Returns the unsigned byte sum required by the `070702` variant.
std::uint32_t checksum_cpio_payload(std::istream& input, std::uint64_t size,
                                    const ProgressCheckpoint& checkpoint = {}) {
    std::uint32_t sum = 0;
    consume_exact_stream_bytes(
        input, size, [&](std::span<const char> bytes) { sum += cpio_byte_sum(bytes); }, "CPIO CRC payload", checkpoint);
    return sum;
}

// Purpose: Validate one CPIO entry type and size combination.
// Inputs: `header` is decoded metadata and `name` is the archive path.
// Outputs: Returns true for directories, false for regular files, or throws for unsupported/special entries.
bool classify_cpio_entry(const CpioHeader& header, const std::string& name) {
    const auto type = header.mode & kCpioModeMask;
    if (type == kCpioDirectoryMode) {
        if (header.filesize != 0) {
            throw ArchiveError("CPIO directory entry has a payload: " + name);
        }
        return true;
    }
    if (type == kCpioRegularMode) {
        if (header.nlink > 1U) {
            throw SecurityError("refusing CPIO hard-link metadata: " + name);
        }
        return false;
    }
    throw SecurityError("refusing unsupported CPIO special entry: " + name);
}

// Both passes admit the same header, name, alignment and trailer framing before using the payload.
CpioStreamRecord read_cpio_stream_record(std::istream& input, bool seekable, const ProgressCheckpoint& checkpoint) {
    std::array<char, kCpioHeaderBytes> raw_header{};
    read_exact(input, raw_header.data(), raw_header.size(), "CPIO header", checkpoint);
    const auto header = parse_cpio_header(raw_header);
    if (header.namesize == 0 || header.namesize > kMaxCpioNameBytes) {
        throw ArchiveError("CPIO entry name size is invalid");
    }
    std::string raw_name(header.namesize, '\0');
    read_exact(input, raw_name.data(), raw_name.size(), "CPIO entry name", checkpoint);
    if (raw_name.back() != '\0') {
        throw ArchiveError("CPIO entry name is not NUL-terminated");
    }
    raw_name.pop_back();
    skip_cpio_payload_bytes(input, cpio_padding(kCpioHeaderBytes + header.namesize), "CPIO name padding", seekable,
                            checkpoint);
    const bool trailer = raw_name == kCpioTrailerName;
    if (trailer && header.filesize != 0) {
        throw ArchiveError("CPIO trailer has a payload");
    }
    return {.header = header, .raw_name = std::move(raw_name), .trailer = trailer};
}

CpioEntryMetadata decode_cpio_entry(const CpioStreamRecord& record, ArchivePathEncoding encoding) {
    auto path = decode_archive_name(record.raw_name, encoding);
    const bool directory = classify_cpio_entry(record.header, path);
    return {.path = std::move(path),
            .directory = directory,
            .crc = record.header.crc,
            .size = record.header.filesize,
            .check = record.header.check,
            .modified = record.header.modification_seconds
                            ? archive_timestamp_from_posix(*record.header.modification_seconds, 0)
                            : std::nullopt};
}

std::uint64_t cpio_stream_position(std::istream& input) {
    const auto position = input.tellg();
    if (position == std::istream::pos_type(-1)) {
        throw ArchiveError("failed to read CPIO stream offset");
    }
    return static_cast<std::uint64_t>(position);
}

// Scan CPIO metadata at the current position. Seekable inputs record absolute
// member offsets. A full read drains file bytes even without a member checksum.
CpioScanResult scan_cpio_stream(std::istream& input, CpioScanMode mode, ArchivePathEncoding encoding,
                                const ProgressCheckpoint& checkpoint = {}) {
    const bool seek_over_data = mode == CpioScanMode::Seekable;
    CpioScanResult result;
    std::vector<ArchivePathValidationEntry> validation_entries;
    std::uint64_t path_metadata_bytes = 0;
    while (true) {
        invoke_archive_checkpoint(checkpoint);
        const auto record = read_cpio_stream_record(input, seek_over_data, checkpoint);
        path_metadata_bytes =
            checked_add_archive_path_metadata_bytes(path_metadata_bytes, record.header.namesize, "CPIO path metadata");
        if (record.trailer) {
            break;
        }
        if (result.entries.size() >= kMaxArchiveEntries) {
            throw ArchiveError("CPIO archive contains too many entries");
        }
        auto entry = decode_cpio_entry(record, encoding);
        path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            path_metadata_bytes, static_cast<std::uint64_t>(entry.path.size()) * 2U, "CPIO retained path metadata");
        if (mode != CpioScanMode::Streaming) {
            entry.payload_offset = cpio_stream_position(input);
        }
        if (!entry.directory) {
            result.total_file_bytes =
                checked_add_extracted_output_bytes(result.total_file_bytes, entry.size, "CPIO uncompressed payload");
        }
        if (entry.crc) {
            const auto actual = checksum_cpio_payload(input, entry.size, checkpoint);
            if (actual != entry.check) {
                throw ArchiveError("CPIO CRC entry checksum mismatch: " + entry.path);
            }
        } else {
            skip_cpio_payload_bytes(input, entry.size, "CPIO file payload", seek_over_data, checkpoint);
        }
        skip_cpio_payload_bytes(input, cpio_padding(entry.size), "CPIO file padding", seek_over_data, checkpoint);

        validation_entries.push_back(ArchivePathValidationEntry{
            .path = entry.path,
            .directory = entry.directory,
            .encoding = ArchivePathEncoding::Utf8,
        });
        result.entries.push_back(std::move(entry));
    }

    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    invoke_archive_checkpoint(checkpoint);
    return result;
}

// Open the already pinned source for synchronous scanning and optional later
// publication from recorded offsets. The source pin outlives the stream.
std::ifstream open_cpio_file(const PinnedSourceFile& source) {
    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open CPIO archive: " + path_diagnostic_utf8(source.path()));
    }
    return input;
}

// A supplied offset requests a complete read through the captured end. Each
// CPIO record's padding is independent of its position in a containing file.
CpioScanResult scan_seekable_cpio(std::ifstream& input, std::uint64_t source_size,
                                  std::optional<std::uint64_t> tail_offset, ArchivePathEncoding encoding,
                                  const ProgressCheckpoint& checkpoint) {
    if (!tail_offset) {
        return scan_cpio_stream(input, CpioScanMode::Seekable, encoding, checkpoint);
    }
    const auto start = *tail_offset;
    if (start >= source_size || start > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError("CPIO payload offset is outside the source file");
    }
    input.seekg(static_cast<std::streamoff>(start), std::ios::beg);
    if (!input) {
        throw ArchiveError("failed to seek to CPIO payload");
    }
    auto scanned = scan_cpio_stream(input, CpioScanMode::SeekableReadAll, encoding, checkpoint);
    const auto end = cpio_stream_position(input);
    if (end > source_size) {
        throw ArchiveError("CPIO payload extends beyond the source file");
    }
    discard_stream_bytes(input, source_size - end, "CPIO trailer padding", checkpoint);
    return scanned;
}

CpioScanResult scan_cpio_file(const PinnedSourceFile& source, std::optional<std::uint64_t> tail_offset,
                              ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint) {
    auto input = open_cpio_file(source);
    return scan_seekable_cpio(input, source.size(), tail_offset, encoding, checkpoint);
}

// Complete the wrapper while retaining the same checkpoint, then release the decoder before returning metadata.
CpioScanResult scan_cpio_gzip(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                              const ProgressCheckpoint& checkpoint) {
    auto input = open_archive_stream<GzipInputStream>(archive_path, checkpoint);
    auto scanned = scan_cpio_stream(input, CpioScanMode::Streaming, encoding, checkpoint);
    finish_archive_stream(input, checkpoint);
    return scanned;
}

// Purpose: Convert source metadata to the unsigned whole-second CPIO time field.
// Inputs: `modified` is the captured source time, if available.
// Outputs: Returns seconds since Unix epoch. Missing and out-of-range times use the legacy zero field.
std::uint32_t cpio_source_modification_seconds(std::optional<ArchiveTimestamp> modified) {
    if (!modified) {
        return 0;
    }
    const auto time = std::chrono::floor<std::chrono::seconds>(*modified).time_since_epoch().count();
    return time >= 0 && time <= std::numeric_limits<std::uint32_t>::max() ? static_cast<std::uint32_t>(time) : 0U;
}

// Purpose: Write plain CPIO bytes to a stream, with or without a compression wrapper.
// Inputs: `manifest` fixes the source snapshot. `times` supplies dates in manifest order. `output` receives CPIO
// bytes and `progress_callback` receives synchronous snapshots.
// Outputs: Writes all admitted members and the trailer, or throws on source and output failures.
void write_cpio_stream(const Manifest& manifest, std::span<const std::optional<ArchiveTimestamp>> times,
                       std::ostream& output, const ProgressCallback& progress_callback) {
    ProgressState progress;
    progress.start(OperationKind::Compress, manifest.total_file_bytes, manifest.entries.size());
    std::uint32_t ino = 1;
    for (const auto& entry : manifest.entries) {
        if (entry.size > std::numeric_limits<std::uint32_t>::max()) {
            throw ArchiveError("CPIO new ASCII format cannot store file larger than 4 GiB: " + entry.archive_path);
        }
        progress.set_current(entry.archive_path);
        publish_progress(progress, progress_callback);
        const auto name = entry.directory && entry.archive_path.ends_with('/')
                              ? std::string_view(entry.archive_path).substr(0, entry.archive_path.size() - 1U)
                              : std::string_view(entry.archive_path);
        const auto modified = cpio_source_modification_seconds(times[ino - 1U]);
        write_cpio_entry_header(output, name,
                                entry.directory ? (kCpioDirectoryMode | 0755U) : (kCpioRegularMode | 0644U),
                                entry.directory ? 0U : static_cast<std::uint32_t>(entry.size), ino++, modified);
        if (!entry.directory) {
            const auto source_lock = lock_manifest_source(entry);
            copy_file_to_cpio(entry.source_path, output, entry.size);
            write_zero_padding(output, cpio_padding(entry.size));
            progress.add_bytes(entry.size);
        }
        progress.finish_entry();
    }
    write_cpio_entry_header(output, kCpioTrailerName, 0, 0, ino, 0);
    publish_progress(progress, progress_callback);
}

// Purpose: Serialize and close a private CPIO output before optional verification.
// Inputs: `manifest` and `times` supply source metadata, `publication` owns the staging path, `output_archive`
// labels errors, `gzip_wrapped` selects the transport, and `compression_level` and `progress_callback` configure it.
// Outputs: Returns actual archive bytes on disk or throws before final publication.
std::uint64_t write_cpio_file(const Manifest& manifest, std::span<const std::optional<ArchiveTimestamp>> times,
                              const FilePublishTransaction& publication, const std::filesystem::path& output_archive,
                              bool gzip_wrapped, int compression_level, const ProgressCallback& progress_callback) {
    if (gzip_wrapped) {
        GzipOutputStream output(publication.staging_path(), compression_level);
        write_cpio_stream(manifest, times, output, progress_callback);
        output.close();
        return output.output_bytes();
    }
    std::ofstream output(publication.staging_path(), std::ios::binary);
    if (!output) {
        throw ArchiveError("cannot create CPIO archive: " + path_diagnostic_utf8(output_archive));
    }
    write_cpio_stream(manifest, times, output, progress_callback);
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize CPIO archive: " + path_diagnostic_utf8(output_archive));
    }
    return regular_file_size(publication.staging_path());
}

// Purpose: Verify that a second-pass CPIO record matches first-pass validated metadata.
// Inputs: `actual` is metadata read during extraction and `expected` is first-pass validated metadata.
// Outputs: Returns normally when the publication metadata matches or throws on changed streams.
void require_matching_scanned_cpio_entry(const CpioEntryMetadata& actual, const CpioEntryMetadata& expected) {
    if (actual.path != expected.path || actual.directory != expected.directory || actual.crc != expected.crc ||
        actual.size != expected.size || actual.check != expected.check || actual.modified != expected.modified) {
        throw ArchiveError("CPIO stream changed between validation and extraction passes");
    }
}

// Purpose: Extract a non-seekable CPIO stream after a separate validation pass has succeeded.
// Inputs: `input` is positioned at the CPIO start, `scanned` is trusted metadata, `destination` is the extraction root,
// and `overwrite` controls replacement. Outputs: Restores entries into `destination` while re-checking second-pass
// metadata against `scanned`.
void extract_validated_cpio_stream(std::istream& input, const CpioScanResult& scanned,
                                   const std::filesystem::path& destination, bool overwrite, ProgressState& progress,
                                   const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    const auto checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    std::size_t entry_index = 0;
    for (;;) {
        const auto record = read_cpio_stream_record(input, false, checkpoint);
        if (record.trailer) {
            break;
        }
        const auto actual = decode_cpio_entry(record, encoding);
        if (entry_index >= scanned.entries.size()) {
            throw ArchiveError("CPIO stream contains entries not present during validation");
        }
        const auto& expected = scanned.entries[entry_index];
        require_matching_scanned_cpio_entry(actual, expected);
        progress.set_current(expected.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination, expected.path, ArchivePathEncoding::Utf8);
        if (expected.directory) {
            create_verified_directories(target);
            discard_stream_bytes(input, cpio_padding(expected.size), "CPIO file padding");
            progress.finish_entry();
        } else {
            publish_cpio_file(input, expected, target, overwrite, progress, progress_callback,
                              CpioPayloadPosition::AtPayload);
            progress.finish_entry();
        }
        ++entry_index;
    }
    if (entry_index != scanned.entries.size()) {
        throw ArchiveError("CPIO stream ended before all validated entries were extracted");
    }
}

ArchiveInventory cpio_inventory(const CpioScanResult& scanned, const ProgressCheckpoint& checkpoint) {
    ArchiveInventory inventory{.declared_output_bytes = scanned.total_file_bytes};
    inventory.members.reserve(scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        invoke_archive_checkpoint(checkpoint);
        inventory.members.push_back({normalize_archive_path_key(entry.path), entry.directory, entry.size});
        if (entry.crc && !entry.directory) {
            ++inventory.checked_member_payloads;
        }
    }
    return inventory;
}

// Purpose: Validate the caller's staged CPIO publication context before creating destination entries.
// Inputs: `output` supplies the destination and an optional borrowed transaction.
// Outputs: Returns for direct extraction or a matching staged directory and throws otherwise.
void require_cpio_destination(const ExtractionDestination& output) {
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("CPIO restore requires its active extraction staging directory");
    }
}

// Purpose: Validate the complete selected CPIO names before any member or directory timestamp is published.
// Inputs: The fully scanned UTF-8 metadata and the caller's validation checkpoint.
// Outputs: Rejects ambiguous materialization aliases without changing logical member names.
void validate_cpio_materialization(const CpioScanResult& scanned, const ProgressCheckpoint& checkpoint) {
    std::vector<ArchiveMaterializationPath> materialization_paths;
    materialization_paths.reserve(scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        invoke_archive_checkpoint(checkpoint);
        materialization_paths.push_back({.path = entry.path, .encoding = ArchivePathEncoding::Utf8});
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_materialization_paths(materialization_paths);
    invoke_archive_checkpoint(checkpoint);
}

// Purpose: Validate seekable CPIO and publish the admitted payloads from the same pinned stream.
// Inputs: `source` is the borrowed container, `output` supplies publication policy, and `encoding` decodes names.
// `tail_offset` selects an embedded payload. `progress_callback` observes or cancels the restore.
// Outputs: Returns statistics after publishing files and direct directory dates or handing dates to staging.
OperationStats extract_seekable_cpio(const PinnedSourceFile& source, const ExtractionDestination& output,
                                     const ProgressCallback& progress_callback, ArchivePathEncoding encoding,
                                     std::optional<std::uint64_t> tail_offset) {
    require_cpio_destination(output);
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    invoke_archive_checkpoint(validation_checkpoint);
    auto input = open_cpio_file(source);
    const auto scanned = scan_seekable_cpio(input, source.size(), tail_offset, encoding, validation_checkpoint);
    validate_cpio_materialization(scanned, validation_checkpoint);
    auto timestamps =
        collect_archive_directory_timestamps(scanned.entries, output, &CpioEntryMetadata::path, validation_checkpoint);
    create_verified_directories(output.directory);

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(output.directory, entry.path, ArchivePathEncoding::Utf8);
        if (entry.directory) {
            create_verified_directories(target);
            progress.finish_entry();
            continue;
        }
        publish_cpio_file(input, entry, target, output.overwrite, progress, progress_callback,
                          CpioPayloadPosition::Indexed);
        progress.finish_entry();
    }
    publish_archive_directory_timestamps(output, std::move(timestamps),
                                         make_archive_progress_checkpoint(progress, progress_callback));
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    return stats;
}

// Send the completion snapshot only after the entire plain or wrapped input was read.
OperationStats verify_cpio_source(const std::filesystem::path& archive_path, bool gzip_wrapped,
                                  ArchivePathEncoding encoding, const ProgressCallback& progress_callback) {
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    invoke_archive_checkpoint(checkpoint);
    const auto scanned = gzip_wrapped ? scan_cpio_gzip(source.path(), encoding, checkpoint)
                                      : scan_cpio_file(source, 0U, encoding, checkpoint);
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = scanned.entries.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

}  // namespace

ArchiveInventory inspect_cpio(const std::filesystem::path& archive_path, bool gzip_wrapped,
                              ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint) {
    validate_archive_name_encoding(encoding);
    const auto source = pin_source_file(archive_path);
    const auto scanned = gzip_wrapped ? scan_cpio_gzip(source.path(), encoding, checkpoint)
                                      : scan_cpio_file(source, std::nullopt, encoding, checkpoint);
    auto inventory = cpio_inventory(scanned, checkpoint);
    inventory.archive_bytes = source.size();
    inventory.compression_stream_validated = gzip_wrapped;
    return inventory;
}

ArchiveInventory inspect_cpio_payload(std::istream& input, ArchivePathEncoding encoding,
                                      const ProgressCheckpoint& checkpoint) {
    validate_archive_name_encoding(encoding);
    return cpio_inventory(scan_cpio_stream(input, CpioScanMode::Streaming, encoding, checkpoint), checkpoint);
}

ArchiveInventory inspect_cpio_payload_tail(const PinnedSourceFile& source, std::uint64_t offset,
                                           ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint) {
    validate_archive_name_encoding(encoding);
    return cpio_inventory(scan_cpio_file(source, offset, encoding, checkpoint), checkpoint);
}

OperationStats verify_cpio(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                           const ProgressCallback& progress_callback) {
    return verify_cpio_source(archive_path, false, encoding, progress_callback);
}

OperationStats verify_cpio_gzip(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                                const ProgressCallback& progress_callback) {
    return verify_cpio_source(archive_path, true, encoding, progress_callback);
}

OperationStats create_cpio_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                              const std::filesystem::path& output_archive, const CompressOptions& options,
                              const ProgressCallback& progress_callback) {
    const bool gzip_wrapped = format == ArchiveFormat::CpioGzip;
    if (!gzip_wrapped && format != ArchiveFormat::Cpio) {
        throw ArchiveError("CPIO creation requires the cpio or cpio.gz format");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(sources, output_archive);
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto checkpoint = make_archive_phase_checkpoint(observer, {.operation = OperationKind::Compress,
                                                                     .total_bytes = manifest.total_file_bytes,
                                                                     .total_entries = manifest.entries.size(),
                                                                     .current_entry = {},
                                                                     .note = "Reading source times"});
    const auto times = collect_archive_source_timestamps(manifest, checkpoint);
    FilePublishTransaction publication(output_archive);
    OperationStats stats;
    stats.input_bytes = manifest.total_file_bytes;
    stats.entries = manifest.entries.size();
    stats.output_bytes = write_cpio_file(manifest, times, publication, output_archive, gzip_wrapped,
                                         options.compression_level, progress_callback);
    if (options.verify_after_write) {
        const auto verified =
            verify_cpio_source(publication.staging_path(), gzip_wrapped, ArchivePathEncoding::Utf8, progress_callback);
        if (verified.output_bytes != stats.input_bytes || verified.entries != stats.entries) {
            throw ArchiveError("CPIO write verification found different entry or file-byte counts");
        }
    }
    publication.commit(true);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

OperationStats compress_cpio(const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive, const ProgressCallback& progress_callback) {
    return create_cpio_as(ArchiveFormat::Cpio, sources, output_archive, {}, progress_callback);
}

OperationStats compress_cpio_gzip(const std::vector<std::filesystem::path>& sources,
                                  const std::filesystem::path& output_archive, int compression_level,
                                  const ProgressCallback& progress_callback) {
    return create_cpio_as(ArchiveFormat::CpioGzip, sources, output_archive, {.compression_level = compression_level},
                          progress_callback);
}

// Purpose: Extract a seekable SVR4 new ASCII CPIO archive with two-pass validation.
// Inputs: `archive_path` is a `.cpio` file, `destination` is the extraction root, `overwrite` controls existing
// targets, and `progress_callback` receives snapshots. Outputs: Returns operation statistics; throws before publishing
// unsafe, malformed, checksum-invalid, or refused-overwrite entries.
OperationStats extract_cpio(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                            bool overwrite, const ProgressCallback& progress_callback) {
    return extract_cpio(archive_path, destination, overwrite, progress_callback, ArchivePathEncoding::Utf8);
}

// Purpose: Extract validated CPIO entries after normalizing unmarked names to UTF-8.
// Inputs: Archive, output root, overwrite policy, synchronous progress callback, and explicit name encoding.
// Outputs: Returns operation statistics or throws on invalid metadata, encoding, or publication failure.
OperationStats extract_cpio(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                            bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    return extract_cpio_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback,
                                   encoding);
}

OperationStats extract_cpio_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                       const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(archive_path);
    auto stats = extract_seekable_cpio(archive_source, output, progress_callback, encoding, std::nullopt);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

OperationStats extract_cpio_payload_tail(const PinnedSourceFile& source, std::uint64_t offset,
                                         const std::filesystem::path& destination, bool overwrite,
                                         const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    return extract_cpio_tail_in_context(source, offset, {.directory = destination, .overwrite = overwrite},
                                        progress_callback, encoding);
}

OperationStats extract_cpio_tail_in_context(const PinnedSourceFile& source, std::uint64_t offset,
                                            const ExtractionDestination& output,
                                            const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    validate_archive_name_encoding(encoding);
    return extract_seekable_cpio(source, output, progress_callback, encoding, offset);
}

// Purpose: Extract a Gzip-compressed SVR4 new ASCII CPIO archive with two independent decompression passes.
// Inputs: `archive_path` is a `.cpio.gz`/`.cpgz` file, `destination` is the extraction root, `overwrite` controls
// existing targets, and `progress_callback` receives snapshots. Outputs: Returns operation statistics; throws before
// publishing unsafe, malformed, checksum-invalid, or refused-overwrite entries.
OperationStats extract_cpio_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback) {
    return extract_cpio_gzip(archive_path, destination, overwrite, progress_callback, ArchivePathEncoding::Utf8);
}

// Purpose: Extract CPIO.GZ with identical explicit name decoding in validation and publication passes.
// Inputs: Archive, output root, overwrite policy, synchronous progress callback, and explicit name encoding.
// Outputs: Returns operation statistics or throws on invalid or changed metadata, payload, or publication failure.
OperationStats extract_cpio_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback,
                                 ArchivePathEncoding encoding) {
    return extract_cpio_gzip_in_context(archive_path, {.directory = destination, .overwrite = overwrite},
                                        progress_callback, encoding);
}

OperationStats extract_cpio_gzip_in_context(const std::filesystem::path& archive_path,
                                            const ExtractionDestination& output,
                                            const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    require_cpio_destination(output);
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(archive_path);
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto validation_checkpoint = make_archive_validation_checkpoint(observer);
    invoke_archive_checkpoint(validation_checkpoint);
    const auto scanned = scan_cpio_gzip(archive_source.path(), encoding, validation_checkpoint);
    validate_cpio_materialization(scanned, validation_checkpoint);
    auto timestamps =
        collect_archive_directory_timestamps(scanned.entries, output, &CpioEntryMetadata::path, validation_checkpoint);
    create_verified_directories(output.directory);

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    const auto read_checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    auto extract_input = open_archive_stream<GzipInputStream>(archive_source.path(), read_checkpoint);
    extract_validated_cpio_stream(extract_input, scanned, output.directory, output.overwrite, progress,
                                  progress_callback, encoding);
    const auto finish = make_archive_finishing_checkpoint(observer, scanned.total_file_bytes, scanned.entries.size());
    finish_archive_stream(extract_input, finish);
    publish_archive_directory_timestamps(output, std::move(timestamps), finish);

    OperationStats stats;
    stats.input_bytes = extract_input.input_bytes();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

#include "tar/tar_adapter.hpp"
#include "tar/tar_time.hpp"
#include "core/archive_stream_progress.hpp"
#include "tar/tar_reader.hpp"
#include "tar/tar_header_fields.hpp"

#include "bzip2/bzip2_stream.hpp"
#include "core/file_manifest.hpp"
#include "core/file_size.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "gzip/gzip_stream.hpp"
#include "lzip/lzip_stream.hpp"
#include "xz/xz_stream.hpp"
#include "zstd/zstd_stream.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <charconv>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

namespace flitzzip {
namespace {

constexpr std::size_t kTarBlockSize = 512U;
constexpr std::size_t kTarIoBufferBytes = 64U * 1024U;
constexpr std::uint64_t kMaxTarMetadataPayloadBytes = 1024U * 1024U;

struct TarHeaderName {
    std::string name;
    std::string prefix;
};

using detail::scan_tar_stream;
using detail::TarEntryMetadata;
using detail::TarScanResult;

struct TarWriteStats {
    std::uint64_t input_bytes = 0;
    std::uint64_t entries = 0;
};

struct TarPathOverride {
    std::string bytes;
    bool pax = true;
};

struct PendingTarExtensions {
    std::optional<TarPathOverride> path;
    std::optional<ArchivePathEncoding> encoding;
    std::optional<std::uint64_t> size;
    // An engaged outer value clears the global time when the inner value is absent.
    std::optional<std::optional<ArchiveTimestamp>> modified;
};

struct TarExtensionState {
    PendingTarExtensions global;
    PendingTarExtensions local;
    bool awaiting_entry = false;
};

// Purpose: Check a caller's encoding choice before opening the archive.
// Inputs: The raw-name policy. Outputs: Accept the historic native policy or validate the override.
void validate_tar_name_encoding(ArchivePathEncoding encoding) {
    if (encoding != kDefaultTarNameEncoding) {
        validate_archive_name_encoding(encoding);
    }
}

// Purpose: Add two TAR byte counters while detecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counters and `message` labels the failing operation.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound.
std::uint64_t checked_add_tar_bytes(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(message);
    }
    return lhs + rhs;
}

// Purpose: Return the number of padding bytes needed after a TAR payload.
// Inputs: `size` is a payload byte count.
// Outputs: Returns a value in `[0, 511]`.
std::uint64_t tar_padding(std::uint64_t size) {
    const auto remainder = size % kTarBlockSize;
    return remainder == 0 ? 0 : kTarBlockSize - remainder;
}

// Purpose: Write exactly one byte range to an output stream.
// Inputs: `output` is the destination stream and `bytes` is the payload to append.
// Outputs: Appends all bytes or throws `ArchiveError` on write failure.
void write_bytes(std::ostream& output, const char* bytes, std::size_t size) {
    output.write(bytes, static_cast<std::streamsize>(size));
    if (!output) {
        throw ArchiveError("failed to write TAR archive");
    }
}

// Purpose: Write zero bytes to align a TAR payload to the next block.
// Inputs: `output` is the destination stream and `size` is the unpadded payload size.
// Outputs: Appends zero padding or throws `ArchiveError` on write failure.
void write_tar_padding(std::ostream& output, std::uint64_t size) {
    const auto padding = tar_padding(size);
    if (padding == 0) {
        return;
    }
    std::array<char, kTarBlockSize> zeros{};
    write_bytes(output, zeros.data(), static_cast<std::size_t>(padding));
}

// Purpose: Consume an exact byte count from a possibly non-seekable input stream.
// Inputs: `input` is the source stream, `size` is the byte count, and `label` names the consumed region.
// Outputs: Reads and discards exactly `size` bytes, or throws on truncation/read failure.
void discard_stream_bytes(std::istream& input, std::uint64_t size, const char* label,
                          const ProgressCheckpoint& checkpoint = {}) {
    consume_exact_stream_bytes(input, size, [](std::span<const char>) {}, label, checkpoint);
}

// Purpose: Copy a bounded file payload into a TAR output stream.
// Inputs: `source` is an open filesystem path, `output` is the archive stream, and `expected_size` bounds copied bytes.
// Outputs: Writes exactly `expected_size` bytes or throws on read/write failure.
void copy_file_to_tar(const std::filesystem::path& source, std::ostream& output, std::uint64_t expected_size) {
    std::ifstream input(source, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open file for TAR archive: " + path_diagnostic_utf8(source));
    }
    std::array<char, kTarIoBufferBytes> buffer{};
    std::uint64_t remaining = expected_size;
    while (remaining > 0) {
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read(buffer.data(), static_cast<std::streamsize>(chunk));
        if (input.gcount() != static_cast<std::streamsize>(chunk)) {
            throw ArchiveError("failed to read file for TAR archive: " + path_diagnostic_utf8(source));
        }
        write_bytes(output, buffer.data(), chunk);
        remaining -= chunk;
    }
}

// Purpose: Encode the TAR checksum field after all other header fields are populated.
// Inputs: `header` is one mutable 512-byte TAR header.
// Outputs: Writes six octal digits, NUL and space; the fixed header bounds the checksum below 8^6.
void finalize_tar_checksum(std::array<char, kTarBlockSize>& header) {
    static_assert(kTarBlockSize * 255U < (1U << 18U));
    std::fill(header.begin() + 148, header.begin() + 156, ' ');
    std::uint32_t checksum = 0;
    for (const auto byte : header) {
        checksum += static_cast<unsigned char>(byte);
    }
    tar_detail::put_tar_number(std::span(header).subspan<148, 7>(), checksum);
    header[155] = ' ';
}

// Purpose: Try to split a path into USTAR name/prefix fields.
// Inputs: `path` is a normalized archive path.
// Outputs: Returns fields that fit USTAR limits, or empty when PAX is required.
std::optional<TarHeaderName> split_ustar_name(const std::string& path) {
    if (path.size() <= 100U) {
        return TarHeaderName{.name = path, .prefix = ""};
    }
    for (std::size_t split = path.rfind('/'); split != std::string::npos; split = path.rfind('/', split - 1U)) {
        const auto prefix = path.substr(0, split);
        const auto name = path.substr(split + 1U);
        if (!prefix.empty() && !name.empty() && prefix.size() <= 155U && name.size() <= 100U) {
            return TarHeaderName{.name = name, .prefix = prefix};
        }
        if (split == 0) {
            break;
        }
    }
    return std::nullopt;
}

// Purpose: Build one TAR header block for a file, directory, or metadata payload.
// Inputs: `path` is the header path, `typeflag` is the TAR entry type, `size` is payload size, and `mode` is the POSIX
// mode bits. `modified_seconds` is the representable whole-second USTAR time.
// Outputs: Returns a complete checksummed 512-byte header block.
std::array<char, kTarBlockSize> make_tar_header(const std::string& path, char typeflag, std::uint64_t size,
                                                std::uint32_t mode, std::uint64_t modified_seconds = 0) {
    auto fields = split_ustar_name(path);
    if (!fields) {
        throw ArchiveError("TAR path exceeds USTAR header limits without PAX metadata: " + path);
    }

    std::array<char, kTarBlockSize> header{};
    tar_detail::put_tar_string(std::span(header).subspan<0, 100>(), fields->name);
    tar_detail::put_tar_number(std::span(header).subspan<100, 8>(), mode);
    tar_detail::put_tar_number(std::span(header).subspan<108, 8>(), 0);
    tar_detail::put_tar_number(std::span(header).subspan<116, 8>(), 0);
    tar_detail::put_tar_number(std::span(header).subspan<124, 12>(), size);
    tar_detail::put_tar_number(std::span(header).subspan<136, 12>(), modified_seconds);
    header[156] = typeflag;
    tar_detail::put_tar_string(std::span(header).subspan<257, 6>(), "ustar");
    tar_detail::put_tar_string(std::span(header).subspan<263, 2>(), "00");
    tar_detail::put_tar_string(std::span(header).subspan<265, 32>(), "flitzzip");
    tar_detail::put_tar_string(std::span(header).subspan<297, 32>(), "flitzzip");
    tar_detail::put_tar_string(std::span(header).subspan<345, 155>(), fields->prefix);
    finalize_tar_checksum(header);
    return header;
}

// Purpose: Create one POSIX PAX key/value record.
// Inputs: `key` and `value` are UTF-8/ASCII metadata strings.
// Outputs: Returns a length-prefixed PAX record.
std::string make_pax_record(std::string_view key, std::string_view value) {
    std::string body;
    body.reserve(key.size() + value.size() + 4U);
    body.push_back(' ');
    body.append(key);
    body.push_back('=');
    body.append(value);
    body.push_back('\n');

    std::size_t digits = 1;
    for (;;) {
        const auto length = body.size() + digits;
        const auto actual_digits = std::to_string(length).size();
        if (actual_digits == digits) {
            return std::to_string(length) + body;
        }
        digits = actual_digits;
    }
}

// Purpose: Emit the local PAX records accompanying one TAR member.
// Inputs: `output` is the TAR stream, `payload` contains complete PAX records, and `ordinal` labels metadata.
// Outputs: Writes a PAX extended header and padded payload when records are present.
void write_pax_metadata(std::ostream& output, const std::string& payload, std::uint64_t ordinal) {
    if (payload.empty()) {
        return;
    }
    const auto metadata_path = "PaxHeaders.X/flitzzip-" + std::to_string(ordinal);
    const auto header = make_tar_header(metadata_path, 'x', payload.size(), 0644);
    write_bytes(output, header.data(), header.size());
    write_bytes(output, payload.data(), payload.size());
    write_tar_padding(output, payload.size());
}

// Purpose: Emit a TAR header and any local PAX path or timestamp records it needs.
// Inputs: `output` is the TAR stream, `path` is the full archive path, `typeflag` and `size` define the entry, and
// `ordinal` labels optional PAX metadata. `modified` is a UTC time captured before output staging.
// Outputs: Writes one header and preserves precise or out-of-range times in local PAX metadata.
void write_entry_header(std::ostream& output, const std::string& path, char typeflag, std::uint64_t size,
                        std::uint64_t ordinal, std::optional<ArchiveTimestamp> modified) {
    const auto fits = split_ustar_name(path).has_value();
    const auto ascii = std::ranges::all_of(path, [](unsigned char byte) { return byte < 0x80U; });
    std::string metadata;
    if (!fits || !ascii) {
        metadata = make_pax_record("path", path);
    }
    std::uint64_t header_seconds = 0;
    if (modified) {
        constexpr auto latest_ustar = (1ULL << 33U) - 1U;
        const auto whole = std::chrono::floor<std::chrono::seconds>(*modified);
        const auto seconds = whole.time_since_epoch().count();
        const bool fits_ustar = seconds >= 0 && static_cast<std::uint64_t>(seconds) <= latest_ustar;
        if (fits_ustar) {
            header_seconds = static_cast<std::uint64_t>(seconds);
        }
        if (!fits_ustar || whole != *modified) {
            metadata += make_pax_record("mtime", tar_detail::pax_time_text(*modified));
        }
    }
    write_pax_metadata(output, metadata, ordinal);
    const auto header = make_tar_header(fits ? path : "flitzzip-pax-entry", typeflag, size,
                                        typeflag == '5' ? 0755 : 0644, header_seconds);
    write_bytes(output, header.data(), header.size());
}

// Purpose: Write the canonical pair of TAR end-of-archive records for counting and serialization alike.
// Inputs: A writable destination stream.
// Outputs: Emits exactly two zero header blocks or propagates a write failure.
void write_tar_footer(std::ostream& output) {
    const std::array<char, kTarBlockSize> zero{};
    write_bytes(output, zero.data(), zero.size());
    write_bytes(output, zero.data(), zero.size());
}

class TarByteCounter final : public std::streambuf {
  public:
    // Purpose: Account for payload extents without reading, allocating, or copying file content.
    // Inputs: The number of bytes emitted by the corresponding serialization step.
    // Outputs: Adds the count or throws before unsigned overflow.
    void add(std::uint64_t bytes) {
        bytes_ = checked_add_tar_bytes(bytes_, bytes, "TAR serialized size overflows");
    }

    // Purpose: Return the exact count accumulated by header, payload, padding, and footer accounting.
    // Inputs: None.
    // Outputs: Returns serialized byte count without mutating state.
    [[nodiscard]] std::uint64_t bytes() const {
        return bytes_;
    }

  protected:
    // Purpose: Count a serializer write without retaining its bytes.
    // Inputs: Unused source storage and a nonnegative stream write length.
    // Outputs: Returns the accepted length or throws on count overflow.
    std::streamsize xsputn(const char*, std::streamsize count) override {
        if (count <= 0) {
            return 0;
        }
        add(static_cast<std::uint64_t>(count));
        return count;
    }

    // Purpose: Support single-byte serializer writes without a put buffer.
    // Inputs: A character or the stream EOF sentinel.
    // Outputs: Counts real bytes, accepts the sentinel, and propagates count overflow.
    int_type overflow(int_type value) override {
        if (!traits_type::eq_int_type(value, traits_type::eof())) {
            add(1U);
        }
        return traits_type::not_eof(value);
    }

  private:
    std::uint64_t bytes_ = 0;
};

// Purpose: Derive exact TAR length using the production metadata serializer, without a payload-reading prepass.
// Inputs: The immutable source `manifest` and matching `times` later used to write the archive.
// Outputs: Returns serialized size including PAX, padding, and footer, or throws on metadata/count errors.
std::uint64_t tar_stream_size(const Manifest& manifest, std::span<const std::optional<ArchiveTimestamp>> times) {
    TarByteCounter counter;
    std::ostream metadata(&counter);
    metadata.exceptions(std::ios::badbit | std::ios::failbit);
    std::uint64_t ordinal = 0;
    for (const auto& entry : manifest.entries) {
        write_entry_header(metadata, entry.archive_path, entry.directory ? '5' : '0', entry.directory ? 0 : entry.size,
                           ordinal, times[ordinal]);
        ++ordinal;
        if (!entry.directory) {
            counter.add(entry.size);
            write_tar_padding(metadata, entry.size);
        }
    }
    write_tar_footer(metadata);
    return counter.bytes();
}

// Purpose: Detect an all-zero TAR end-of-archive block.
// Inputs: `header` is one 512-byte TAR block.
// Outputs: Returns true when all bytes are zero.
bool is_zero_block(const std::array<char, kTarBlockSize>& header) {
    return std::ranges::all_of(header, [](char ch) { return ch == '\0'; });
}

// A file-backed scanner may ask for the remaining physical bytes. Its position
// must stay inside the captured extent. Identify the current section if the position is unavailable.
std::uint64_t remaining_tar_file_bytes(std::istream& input, std::uint64_t extent, const char* section) {
    const auto position = input.tellg();
    if (position < 0 || static_cast<std::uint64_t>(position) > extent) {
        throw ArchiveError(std::string(section) + " has no valid archive-bounded offset");
    }
    return extent - static_cast<std::uint64_t>(position);
}

// Purpose: Distinguish a complete TAR header, supported clean termination and an input failure in both passes.
// Inputs: A readable borrowed stream, writable header storage and optional independently known absolute extent.
// Outputs: Returns true for a nonzero header or false for a zero block/clean EOF; throws before admitting a short
// header, bad stream state or premature physical EOF within a known extent.
bool read_tar_header(std::istream& input, std::array<char, kTarBlockSize>& header,
                     std::optional<std::uint64_t> archive_size = std::nullopt) {
    if (!input.good()) {
        throw ArchiveError("TAR header input is not readable");
    }
    std::optional<std::uint64_t> remaining;
    if (archive_size) {
        remaining = remaining_tar_file_bytes(input, *archive_size, "TAR header");
    }
    input.read(header.data(), static_cast<std::streamsize>(header.size()));
    if (input.bad() || (input.fail() && !input.eof())) {
        throw ArchiveError("failed to read TAR header");
    }
    if (input.gcount() == 0) {
        if (!input.eof() || remaining.value_or(0U) != 0U) {
            throw ArchiveError("TAR header is truncated before the known archive extent");
        }
        return false;
    }
    if (input.gcount() != static_cast<std::streamsize>(header.size()) || (remaining && *remaining < header.size())) {
        throw ArchiveError("TAR header is truncated");
    }
    return !is_zero_block(header);
}

// Purpose: Extract a NUL-terminated string from a fixed TAR header field.
// Inputs: `header` is the source block and `offset`/`length` select the field.
// Outputs: Returns the field bytes before the first NUL.
std::string read_tar_string(const std::array<char, kTarBlockSize>& header, std::size_t offset, std::size_t length) {
    const auto begin = header.begin() + static_cast<std::ptrdiff_t>(offset);
    const auto end = begin + static_cast<std::ptrdiff_t>(length);
    const auto nul = std::find(begin, end, '\0');
    return std::string(begin, nul);
}

// Purpose: Parse an octal TAR numeric field.
// Inputs: `field` is the fixed header field and `label` names the field for diagnostics.
// Outputs: Returns the decoded value; throws on malformed octal data.
std::uint64_t parse_tar_octal(std::span<const char> field, const char* label) {
    std::uint64_t value = 0;
    bool saw_digit = false;
    bool saw_terminator = false;
    for (const char raw : field) {
        const auto ch = static_cast<unsigned char>(raw);
        if (ch == '\0' || ch == ' ') {
            if (saw_digit) {
                saw_terminator = true;
            }
            continue;
        }
        if (saw_terminator || ch < '0' || ch > '7') {
            throw ArchiveError(std::string("malformed TAR octal field: ") + label);
        }
        saw_digit = true;
        if (value > (std::numeric_limits<std::uint64_t>::max() >> 3U)) {
            throw ArchiveError(std::string("TAR octal field overflows: ") + label);
        }
        value = (value << 3U) + static_cast<std::uint64_t>(ch - '0');
    }
    return value;
}

// Purpose: Parse a positive TAR numeric field encoded as octal or POSIX base-256.
// Inputs: `header` is the source block and `offset`/`length` select the numeric field.
// Outputs: Returns the decoded value; throws on malformed or overflowing data.
std::uint64_t parse_tar_number(const std::array<char, kTarBlockSize>& header, std::size_t offset, std::size_t length,
                               const char* label) {
    const auto field = std::span<const char>(header.data() + offset, length);
    if ((static_cast<unsigned char>(field.front()) & 0x80U) == 0) {
        return parse_tar_octal(field, label);
    }
    std::uint64_t value = static_cast<unsigned char>(field.front()) & 0x7FU;
    for (std::size_t i = 1; i < field.size(); ++i) {
        if (value > (std::numeric_limits<std::uint64_t>::max() >> 8U)) {
            throw ArchiveError(std::string("TAR base-256 field overflows: ") + label);
        }
        value = (value << 8U) | static_cast<unsigned char>(field[i]);
    }
    return value;
}

// Purpose: Verify a TAR header checksum before trusting metadata fields.
// Inputs: `header` is one nonzero TAR header block.
// Outputs: Returns normally when checksum matches; throws `ArchiveError` otherwise.
void validate_tar_checksum(const std::array<char, kTarBlockSize>& header) {
    const auto stored = parse_tar_octal(std::span<const char>(header.data() + 148, 8), "checksum");
    std::uint32_t actual = 0;
    for (std::size_t i = 0; i < header.size(); ++i) {
        actual += (i >= 148U && i < 156U) ? static_cast<unsigned char>(' ') : static_cast<unsigned char>(header[i]);
    }
    if (stored != actual) {
        throw ArchiveError("TAR header checksum mismatch");
    }
}

// Purpose: Read the path when no PAX or GNU extension overrides the USTAR fields.
// Inputs: `header` contains the original name and prefix fields; `typeflag` identifies directories.
// Outputs: Returns the combined path, including USTAR prefix-only directories, or rejects an absent name.
std::string tar_entry_path(const std::array<char, kTarBlockSize>& header, char typeflag) {
    const auto name = read_tar_string(header, 0, 100);
    const auto prefix = read_tar_string(header, 345, 155);
    if (name.empty()) {
        if (typeflag == '5' && !prefix.empty()) {
            return prefix;
        }
        throw ArchiveError("TAR entry path is empty");
    }
    return prefix.empty() ? name : prefix + "/" + name;
}

// Purpose: Advance an input stream past a TAR payload and its padding.
// Inputs: `input` is positioned at payload start, `size` is the payload byte count, and `seekable` selects seek or
// discard mode. Outputs: Moves to the next header or throws on invalid seek.
void skip_tar_payload(std::istream& input, std::uint64_t size, bool seekable,
                      const ProgressCheckpoint& checkpoint = {}) {
    const auto padded = checked_add_tar_bytes(size, tar_padding(size), "TAR payload size overflows");
    if (!seekable) {
        discard_stream_bytes(input, padded, "TAR payload", checkpoint);
        return;
    }
    if (padded > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError("TAR payload is too large to seek");
    }
    invoke_archive_checkpoint(checkpoint);
    input.seekg(static_cast<std::streamoff>(padded), std::ios::cur);
    if (!input) {
        throw ArchiveError("TAR payload is truncated");
    }
    invoke_archive_checkpoint(checkpoint);
}

// Purpose: Read a bounded metadata payload into memory.
// Inputs: `input` is positioned at payload start and `size` is the metadata byte count.
// Outputs: Returns payload bytes as a string and consumes payload padding.
std::string read_tar_metadata_payload(std::istream& input, std::uint64_t size,
                                      const ProgressCheckpoint& checkpoint = {}) {
    if (size > kMaxTarMetadataPayloadBytes) {
        throw ArchiveError("TAR metadata payload exceeds FlitzZip resource limit");
    }
    std::string payload(static_cast<std::size_t>(size), '\0');
    std::size_t offset = 0;
    consume_exact_stream_bytes(
        input, size,
        [&](std::span<const char> bytes) {
            std::copy(bytes.begin(), bytes.end(), payload.data() + offset);
            offset += bytes.size();
        },
        "TAR metadata payload", checkpoint);
    const auto padding = tar_padding(size);
    if (padding > 0) {
        discard_stream_bytes(input, padding, "TAR metadata padding", checkpoint);
    }
    return payload;
}

// Purpose: Decode an unsigned decimal PAX length or size without accepting signs or trailing data.
// Inputs: `value` is an untrusted bounded byte view. Outputs: Exact value or an archive-format error.
std::uint64_t parse_pax_decimal(std::string_view value) {
    std::uint64_t number = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), number, 10);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) {
        throw ArchiveError("malformed or overflowing TAR PAX decimal value");
    }
    return number;
}

// Purpose: Validate one complete PAX record before deriving its key and value views.
// Inputs: Bounded metadata `payload` and the next record `offset`.
// Outputs: Views into the payload and an advanced offset; throws for malformed framing.
std::pair<std::string_view, std::string_view> read_pax_record(std::string_view payload, std::size_t& offset) {
    const auto space = payload.find(' ', offset);
    if (space == std::string_view::npos) {
        throw ArchiveError("malformed TAR PAX record");
    }
    const auto length = parse_pax_decimal(payload.substr(offset, space - offset));
    const auto prefix_bytes = space - offset + 1U;
    if (length < prefix_bytes || length - prefix_bytes < 3U || length > payload.size() - offset) {
        throw ArchiveError("TAR PAX record length does not bound a key, separator and newline");
    }
    const auto record_end = offset + static_cast<std::size_t>(length);
    if (payload[record_end - 1U] != '\n') {
        throw ArchiveError("TAR PAX record is not newline terminated");
    }
    const auto body = payload.substr(space + 1U, record_end - space - 2U);
    const auto equals = body.find('=');
    if (equals == std::string_view::npos || equals == 0 ||
        body.substr(0, equals).find('\0') != std::string_view::npos) {
        throw ArchiveError("malformed TAR PAX keyword");
    }
    offset = record_end;
    return {body.substr(0, equals), body.substr(equals + 1U)};
}

// Purpose: Apply the extraction-relevant PAX fields without silently ignoring payload transformations.
// Inputs: Bounded metadata, retained local/global attributes and the global-header flag.
// Outputs: Updates attributes; rejects malformed, duplicate, unsupported sparse or empty local fields.
void parse_pax_payload(std::string_view payload, PendingTarExtensions& attributes, bool global) {
    std::array<bool, 3> seen{};
    std::size_t offset = 0;
    while (offset < payload.size()) {
        const auto [key, value] = read_pax_record(payload, offset);
        if (key == "GNU.sparse" || key.starts_with("GNU.sparse.") || key == "SCHILY.realsize" ||
            key == "SUN.holesdata") {
            throw ArchiveError("sparse TAR PAX payloads are not supported");
        }
        if (key == "mtime") {
            if (value.empty()) {
                attributes.modified.emplace();
            } else if (const auto modified = tar_detail::pax_time(value)) {
                attributes.modified.emplace(*modified);
            }
            continue;
        }
        const auto field = key == "path" ? 0U : key == "size" ? 1U : key == "hdrcharset" ? 2U : 3U;
        if (field == seen.size()) {
            continue;
        }
        if (seen[field]) {
            throw ArchiveError("TAR PAX metadata contains duplicate extraction fields");
        }
        seen[field] = true;
        if (value.empty() && !global) {
            throw ArchiveError("empty TAR PAX extraction field is not supported");
        }
        if (field == 0U) {
            if (value.size() > kMaxArchivePathBytes) {
                throw ArchiveError("TAR PAX path exceeds FlitzZip path limits");
            }
            attributes.path = value.empty() ? std::nullopt : std::optional(TarPathOverride{std::string(value), true});
        } else if (field == 1U) {
            attributes.size = value.empty() ? std::nullopt : std::optional(parse_pax_decimal(value));
        } else if (value.empty()) {
            attributes.encoding.reset();
        } else if (value == "BINARY") {
            attributes.encoding = ArchivePathEncoding::HostCodePage;
        } else if (value == "ISO-IR 10646 2000 UTF-8") {
            attributes.encoding = ArchivePathEncoding::Utf8;
        } else {
            throw ArchiveError("unsupported TAR PAX header character set");
        }
    }
}

// Purpose: Parse a GNU long-name metadata payload.
// Inputs: `payload` contains a length-bounded path with optional trailing NUL terminators.
// Outputs: Removes only NUL padding; preserves name bytes for the shared path-safety validation.
std::string parse_gnu_long_name(std::string payload) {
    while (!payload.empty() && payload.back() == '\0') {
        payload.pop_back();
    }
    if (payload.empty()) {
        throw ArchiveError("TAR long-name metadata is empty");
    }
    if (payload.size() > kMaxArchivePathBytes) {
        throw ArchiveError("TAR long-name metadata exceeds FlitzZip path limits");
    }
    return payload;
}

// Purpose: Consume extension records identically during metadata validation and streamed extraction.
// Inputs: Current header/type, payload stream, persistent extension state and cumulative metadata bytes.
// Outputs: Returns whether a bounded extension was consumed; throws before accepting invalid metadata.
bool consume_tar_extension(std::istream& input, const std::array<char, kTarBlockSize>& header, char typeflag,
                           TarExtensionState& extensions, std::uint64_t& metadata_bytes,
                           const ProgressCheckpoint& checkpoint = {}) {
    if (typeflag != 'x' && typeflag != 'g' && typeflag != 'L') {
        return false;
    }
    const auto size = parse_tar_number(header, 124, 12, "metadata size");
    metadata_bytes = checked_add_archive_path_metadata_bytes(metadata_bytes, size, "TAR extension metadata");
    auto payload = read_tar_metadata_payload(input, size, checkpoint);
    if (typeflag == 'L') {
        extensions.local.path = TarPathOverride{parse_gnu_long_name(std::move(payload)), false};
    } else {
        parse_pax_payload(payload, typeflag == 'g' ? extensions.global : extensions.local, typeflag == 'g');
    }
    extensions.awaiting_entry = extensions.awaiting_entry || typeflag != 'g';
    return true;
}

// Purpose: Resolve PAX/GNU precedence before trusting the payload extent or publishing a file.
// Inputs: A checksummed ordinary header, its type and retained local/global extension state.
// Outputs: Effective metadata with the wire payload size; consumes every one-entry override.
TarEntryMetadata resolve_tar_entry(const std::array<char, kTarBlockSize>& header, char typeflag,
                                   TarExtensionState& extensions, ArchivePathEncoding unmarked_encoding) {
    TarEntryMetadata entry{.encoding = unmarked_encoding};
    const auto& path = extensions.local.path ? extensions.local.path : extensions.global.path;
    entry.path = path ? path->bytes : tar_entry_path(header, typeflag);
    if (path && path->pax) {
        entry.encoding =
            extensions.local.encoding.value_or(extensions.global.encoding.value_or(ArchivePathEncoding::Utf8));
    }
    // An overridden USTAR field is ignored, including an unrepresentable original value.
    const auto size = extensions.local.size ? extensions.local.size : extensions.global.size;
    entry.size = size ? *size : parse_tar_number(header, 124, 12, "size");
    entry.directory = typeflag == '5';
    const auto& modified = extensions.local.modified ? extensions.local.modified : extensions.global.modified;
    entry.modified = modified && *modified ? *modified : tar_detail::header_time(std::span(header).subspan<136, 12>());
    extensions.local = {};
    extensions.awaiting_entry = false;
    return entry;
}

// Purpose: Prove a seekable payload's padded extent lies inside the pinned archive.
// Inputs: Payload-positioned stream, effective byte size and known archive extent.
// Outputs: Absolute payload offset or an error before seeking beyond valid bytes.
std::uint64_t bounded_tar_payload_offset(std::istream& input, std::uint64_t size,
                                         std::optional<std::uint64_t> archive_size) {
    const auto position = input.tellg();
    if (position < 0 || !archive_size.has_value()) {
        throw ArchiveError("seekable TAR payload has no valid offset or archive-size bound");
    }
    const auto offset = static_cast<std::uint64_t>(position);
    const auto padded = checked_add_tar_bytes(size, tar_padding(size), "TAR payload extent overflows");
    if (offset > *archive_size || padded > *archive_size - offset) {
        throw ArchiveError("TAR payload extent extends past the end of the archive");
    }
    return offset;
}

}  // namespace

// Purpose: Scan a TAR stream and validate metadata before any extraction writes occur.
// Inputs: `input` is positioned at the TAR start, `seekable` controls payload
// skipping, and `archive_size` bounds seekable extents. Outputs: Returns validated metadata or throws on malformed,
// unsafe, or resource-exhaustive records.
detail::TarScanResult detail::scan_tar_stream(std::istream& input, bool seekable,
                                              std::optional<std::uint64_t> archive_size,
                                              const ProgressCheckpoint& checkpoint,
                                              ArchivePathEncoding unmarked_encoding) {
    if (seekable && !archive_size) {
        throw ArchiveError("seekable TAR scan requires a known archive extent");
    }
    TarScanResult result{.unmarked_encoding = unmarked_encoding};
    TarExtensionState extensions;
    for (;;) {
        invoke_archive_checkpoint(checkpoint);
        std::array<char, kTarBlockSize> header{};
        if (!read_tar_header(input, header, archive_size)) {
            break;
        }
        validate_tar_checksum(header);
        const auto typeflag = header[156] == '\0' ? '0' : header[156];
        if (consume_tar_extension(input, header, typeflag, extensions, result.path_metadata_bytes, checkpoint)) {
            continue;
        }
        auto entry = resolve_tar_entry(header, typeflag, extensions, unmarked_encoding);
        const auto size = entry.size;
        entry.payload_offset = seekable ? bounded_tar_payload_offset(input, size, archive_size) : 0;
        if (typeflag == '0' || typeflag == '5') {
            if (result.entries.size() >= kMaxArchiveEntries) {
                throw ArchiveError("TAR entry count exceeds FlitzZip resource limit");
            }
            result.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
                result.path_metadata_bytes, entry.path.size(), "TAR retained entry paths");
            if (!entry.directory) {
                result.total_file_bytes =
                    checked_add_extracted_output_bytes(result.total_file_bytes, size, "TAR uncompressed payload");
            } else {
                entry.size = 0;
            }
            result.entries.push_back(std::move(entry));
            skip_tar_payload(input, size, seekable, checkpoint);
            continue;
        }
        if (typeflag == '1' || typeflag == '2') {
            throw SecurityError("refusing to extract TAR link entry: " + entry.path);
        }
        if (typeflag == '3' || typeflag == '4' || typeflag == '6') {
            throw SecurityError("refusing to extract TAR device or FIFO entry: " + entry.path);
        }
        throw ArchiveError("unsupported TAR entry type");
    }

    if (extensions.awaiting_entry) {
        throw ArchiveError("TAR stream ends before the entry described by its extension metadata");
    }
    // Compare all retained paths together before any extraction can publish output.
    std::vector<ArchivePathValidationEntry> validation_entries;
    validation_entries.reserve(result.entries.size());
    for (const auto& entry : result.entries) {
        invoke_archive_checkpoint(checkpoint);
        result.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            result.path_metadata_bytes, entry.path.size(), "TAR path validation metadata");
        validation_entries.push_back(ArchivePathValidationEntry{
            .path = entry.path,
            .directory = entry.directory,
            .encoding = entry.encoding,
        });
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    invoke_archive_checkpoint(checkpoint);
    return result;
}

namespace {

enum class TarFileScan { Index, ReadAll };

// Purpose: Scan a seekable TAR file and validate metadata before any extraction writes occur.
// Inputs: `source` holds the TAR file and its exact extent for the duration of the scan.
// Outputs: Returns validated entry metadata and total file bytes; throws on malformed or unsafe TAR records.
TarScanResult scan_tar(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint,
                       ArchivePathEncoding unmarked_encoding, TarFileScan mode = TarFileScan::Index) {
    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open TAR archive: " + path_diagnostic_utf8(source.path()));
    }
    auto scanned = scan_tar_stream(input, mode == TarFileScan::Index, source.size(), checkpoint, unmarked_encoding);
    if (mode == TarFileScan::ReadAll && !input.eof()) {
        const auto remaining = remaining_tar_file_bytes(input, source.size(), "TAR stream");
        discard_stream_bytes(input, remaining, "TAR trailing records", checkpoint);
    }
    return scanned;
}

// Complete the first pass before the reader is destroyed. Its caller owns the source pin across any later reads.
template <class Reader>
TarScanResult scan_filtered_tar(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint,
                                ArchivePathEncoding unmarked_encoding) {
    auto input = open_archive_stream<Reader>(source.path(), checkpoint);
    auto scanned = scan_tar_stream(input, false, std::nullopt, checkpoint, unmarked_encoding);
    finish_archive_stream(input, checkpoint);
    return scanned;
}

// Purpose: Use the same filter map for read-only scans and both extraction passes.
// Inputs: A compressed TAR format and a typed reader operation. Outputs: The result of that operation.
template <class Operation> auto with_tar_filter(ArchiveFormat format, Operation operation) {
    switch (format) {
    case ArchiveFormat::TarGzip:
        return operation.template operator()<GzipInputStream>();
    case ArchiveFormat::TarBzip2:
        return operation.template operator()<Bzip2InputStream>();
    case ArchiveFormat::TarXz:
        return operation.template operator()<XzInputStream>();
    case ArchiveFormat::TarLzip:
        return operation.template operator()<LzipInputStream>();
    case ArchiveFormat::TarZstd:
        return operation.template operator()<ZstdInputStream>();
    default:
        throw ArchiveError("not a supported TAR format");
    }
}

TarScanResult scan_tar_archive(const PinnedSourceFile& source, ArchiveFormat format,
                               const ProgressCheckpoint& checkpoint, ArchivePathEncoding unmarked_encoding,
                               TarFileScan plain_mode = TarFileScan::Index) {
    if (format == ArchiveFormat::Tar) {
        return scan_tar(source, checkpoint, unmarked_encoding, plain_mode);
    }
    return with_tar_filter(
        format, [&]<class Reader>() { return scan_filtered_tar<Reader>(source, checkpoint, unmarked_encoding); });
}

// Format the admitted relative path for inventory and observers using the encoding chosen for extraction.
std::string tar_member_path_utf8(const TarEntryMetadata& entry) {
    auto key = normalize_archive_path_key(entry.path);
    if (entry.encoding == ArchivePathEncoding::Utf8) {
        return key;
    }
    const auto utf8 = std::filesystem::path(key).generic_u8string();
    return std::string(utf8.begin(), utf8.end());
}

// Purpose: Collect explicit directory times before TAR extraction changes the destination tree.
// Inputs: `scanned` is the admitted archive, `output` specifies publication policy, and `checkpoint` may cancel.
// Outputs: Returns UTF-8 directory paths and archived UTC times, excluding existing direct targets without overwrite.
std::vector<ArchiveDirectoryTimestamp> collect_tar_directory_timestamps(const TarScanResult& scanned,
                                                                        const ExtractionDestination& output,
                                                                        const ProgressCheckpoint& checkpoint) {
    std::vector<ArchiveDirectoryTimestamp> timestamps;
    for (const auto& entry : scanned.entries) {
        if (entry.directory && entry.modified) {
            invoke_archive_checkpoint(checkpoint);
            timestamps.push_back({tar_member_path_utf8(entry), *entry.modified});
        }
    }
    if (!output.staging && !output.overwrite) {
        skip_existing_archive_directory_timestamps(output.directory, timestamps, checkpoint);
    }
    return timestamps;
}

// Purpose: Publish explicit directory dates after child payloads have been restored.
// Inputs: `output` is the active extraction context, `timestamps` owns the eligible dates, and `checkpoint` may cancel.
// Outputs: Restores times in direct mode or transfers them to the transaction for the final staged merge.
void publish_tar_directory_timestamps(const ExtractionDestination& output,
                                      std::vector<ArchiveDirectoryTimestamp> timestamps,
                                      const ProgressCheckpoint& checkpoint) {
    if (output.staging) {
        output.staging->set_directory_timestamps(output.directory, std::move(timestamps));
    } else {
        restore_archive_directory_timestamps(output.directory, timestamps, checkpoint);
    }
}

// Purpose: Report the filename a user will see on disk before publishing its contents.
// Inputs: The admitted entry, its progress state and an optional synchronous observer.
// Outputs: Notifies the observer with the inventory's UTF-8 name and propagates observer failures.
void publish_tar_entry(const TarEntryMetadata& entry, ProgressState& progress, const ProgressCallback& callback) {
    if (callback) {
        progress.set_current(tar_member_path_utf8(entry));
        publish_progress(progress, callback);
    }
}

enum class TarPayloadLocation { Indexed, Streamed };

// Purpose: Publish one TAR file after copying its complete validated payload.
// Inputs: Indexed input seeks to `entry.payload_offset`. Streamed input begins at the entry's payload and
// consumes its padding. `target` is the final path, `overwrite` controls replacement, and `progress_callback` may
// cancel. Outputs: Publishes the complete file with its archived modification time or throws. The reservation cleans
// staging.
void extract_tar_file_payload(std::istream& input, const TarEntryMetadata& entry, const std::filesystem::path& target,
                              bool overwrite, ProgressState& progress, const ProgressCallback& progress_callback,
                              TarPayloadLocation location) {
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing TAR extraction target: " + path_diagnostic_utf8(target));
    }
    const auto temporary_target = reserve_file_publish_target(target);
    std::ofstream output(temporary_target.file, std::ios::binary);
    if (!output) {
        throw ArchiveError("cannot create TAR extraction target: " + path_diagnostic_utf8(temporary_target.file));
    }
    if (location == TarPayloadLocation::Indexed) {
        input.seekg(static_cast<std::streamoff>(entry.payload_offset), std::ios::beg);
        if (!input) {
            throw ArchiveError("TAR payload offset is invalid");
        }
    }
    std::array<char, kTarIoBufferBytes> buffer{};
    std::uint64_t remaining = entry.size;
    while (remaining > 0) {
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read(buffer.data(), static_cast<std::streamsize>(chunk));
        if (input.gcount() != static_cast<std::streamsize>(chunk)) {
            throw ArchiveError("TAR payload is truncated");
        }
        write_bytes(output, buffer.data(), chunk);
        remaining -= chunk;
        progress.add_bytes(chunk);
        publish_progress(progress, progress_callback);
    }
    const auto padding = tar_padding(entry.size);
    if (location == TarPayloadLocation::Streamed && padding > 0) {
        discard_stream_bytes(input, padding, "TAR payload padding");
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to flush TAR extraction target: " + path_diagnostic_utf8(temporary_target.file));
    }
    publish_progress(progress, progress_callback);
    commit_verified_file(temporary_target, target, overwrite, entry.modified);
}

// Purpose: Verify that a second-pass TAR record matches the first validated scan.
// Inputs: `actual` is metadata read during extraction and `expected` is first-pass validated metadata.
// Outputs: Returns normally when path, kind, size and selected time match; throws on changed or inconsistent streams.
void require_matching_scanned_entry(const TarEntryMetadata& actual, const TarEntryMetadata& expected) {
    if (actual.path != expected.path || actual.encoding != expected.encoding ||
        actual.directory != expected.directory || actual.size != expected.size ||
        actual.modified != expected.modified) {
        throw ArchiveError("TAR stream changed between validation and extraction passes");
    }
}

// Restore against the first pass. The caller's progress state may also be
// observed while the filter reads input that produces no decoded record bytes.
void extract_tar_stream_entries(std::istream& input, const TarScanResult& scanned,
                                const std::filesystem::path& destination, bool overwrite, ProgressState& progress,
                                const ProgressCallback& progress_callback) {
    const auto checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    TarExtensionState extensions;
    std::uint64_t metadata_bytes = 0;
    std::size_t entry_index = 0;
    for (;;) {
        invoke_archive_checkpoint(checkpoint);
        std::array<char, kTarBlockSize> header{};
        if (!read_tar_header(input, header)) {
            break;
        }
        validate_tar_checksum(header);
        const auto typeflag = header[156] == '\0' ? '0' : header[156];
        if (consume_tar_extension(input, header, typeflag, extensions, metadata_bytes, checkpoint)) {
            continue;
        }
        auto actual = resolve_tar_entry(header, typeflag, extensions, scanned.unmarked_encoding);
        const auto size = actual.size;
        if (typeflag == '0' || typeflag == '5') {
            if (entry_index >= scanned.entries.size()) {
                throw ArchiveError("TAR stream contains entries not present during validation");
            }
            actual.size = actual.directory ? 0 : size;
            const auto& expected = scanned.entries[entry_index];
            require_matching_scanned_entry(actual, expected);
            publish_tar_entry(expected, progress, progress_callback);
            const auto target = safe_join_archive_path(destination, expected.path, expected.encoding);
            if (expected.directory) {
                create_verified_directories(target);
                skip_tar_payload(input, size, false);
                progress.finish_entry();
            } else {
                extract_tar_file_payload(input, expected, target, overwrite, progress, progress_callback,
                                         TarPayloadLocation::Streamed);
                progress.finish_entry();
            }
            ++entry_index;
            continue;
        }
        if (typeflag == '1' || typeflag == '2') {
            throw SecurityError("refusing to extract TAR link entry: " + actual.path);
        }
        if (typeflag == '3' || typeflag == '4' || typeflag == '6') {
            throw SecurityError("refusing to extract TAR device or FIFO entry: " + actual.path);
        }
        throw ArchiveError("unsupported TAR entry type");
    }
    if (extensions.awaiting_entry || entry_index != scanned.entries.size()) {
        throw ArchiveError("TAR stream ended before all validated entries were extracted");
    }
}

// Purpose: Obtain the selected source's modification time before reserving archive output.
// Inputs: `entry` belongs to the validated manifest and already carries a regular file's locked timestamp.
// Outputs: Returns its UTC time when representable. Throws if the source metadata cannot be read.
std::optional<ArchiveTimestamp> read_tar_source_time(const ManifestEntry& entry) {
#ifdef _WIN32
    auto ticks = static_cast<std::uint64_t>(entry.identity.last_write_time);
    if (entry.directory) {
        WIN32_FILE_ATTRIBUTE_DATA metadata{};
        const auto path = windows_api_path(entry.source_path);
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &metadata)) {
            throw ArchiveError("cannot read TAR source modification time: " + entry.archive_path);
        }
        const auto& time = metadata.ftLastWriteTime;
        ticks = static_cast<std::uint64_t>(time.dwHighDateTime) << 32U | time.dwLowDateTime;
    }
    if (ticks == 0 || ticks > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return std::nullopt;
    }
    return ArchiveTimestamp{ArchiveTimestamp::duration{static_cast<std::int64_t>(ticks) -
                                                       static_cast<std::int64_t>(tar_detail::unix_epoch_ticks)}};
#else
    std::error_code error;
    const auto time = std::filesystem::last_write_time(entry.source_path, error);
    if (error) {
        throw ArchiveError("cannot read TAR source modification time: " + entry.archive_path);
    }
    return std::chrono::time_point_cast<ArchiveTimestamp::duration>(std::chrono::file_clock::to_sys(time));
#endif
}

// Purpose: Capture the fixed modification-time metadata for TAR sizing and serialization.
// Inputs: `manifest` owns the source entries. `checkpoint` may cancel before a metadata read.
// Outputs: Returns one optional UTC time per entry in manifest order.
std::vector<std::optional<ArchiveTimestamp>> collect_tar_source_times(const Manifest& manifest,
                                                                      const ProgressCheckpoint& checkpoint) {
    std::vector<std::optional<ArchiveTimestamp>> times;
    times.reserve(manifest.entries.size());
    for (const auto& entry : manifest.entries) {
        invoke_archive_checkpoint(checkpoint);
        times.push_back(read_tar_source_time(entry));
    }
    return times;
}

// Purpose: Write a TAR stream to any output stream using shared compatibility semantics.
// Inputs: `manifest` fixes source entries and `times` supplies sampled dates in manifest order.
// `output` receives TAR bytes and `progress_callback` receives synchronous snapshots.
// Outputs: Returns uncompressed input byte and entry counts. Propagates source, path and write failures.
TarWriteStats write_tar_stream(const Manifest& manifest, std::ostream& output,
                               std::span<const std::optional<ArchiveTimestamp>> times,
                               const ProgressCallback& progress_callback) {
    ProgressState progress;
    progress.start(OperationKind::Compress, manifest.total_file_bytes, manifest.entries.size());

    std::uint64_t ordinal = 0;
    for (const auto& entry : manifest.entries) {
        progress.set_current(entry.archive_path);
        publish_progress(progress, progress_callback);
        write_entry_header(output, entry.archive_path, entry.directory ? '5' : '0', entry.directory ? 0 : entry.size,
                           ordinal, times[ordinal]);
        ++ordinal;
        if (!entry.directory) {
            const auto source_lock = lock_manifest_source(entry);
            copy_file_to_tar(entry.source_path, output, entry.size);
            write_tar_padding(output, entry.size);
            progress.add_bytes(entry.size);
        }
        progress.finish_entry();
    }
    write_tar_footer(output);
    publish_progress(progress, progress_callback);
    return TarWriteStats{
        .input_bytes = manifest.total_file_bytes,
        .entries = static_cast<std::uint64_t>(manifest.entries.size()),
    };
}

// Use the same completed first pass for every filter, then decode again only for publication.
template <class Reader>
OperationStats extract_filtered_tar(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                    const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding) {
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto validation_checkpoint = make_archive_validation_checkpoint(observer);
    invoke_archive_checkpoint(validation_checkpoint);
    const auto scanned = scan_filtered_tar<Reader>(source, validation_checkpoint, unmarked_encoding);
    auto timestamps = collect_tar_directory_timestamps(scanned, output, validation_checkpoint);
    create_verified_directories(output.directory);

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    const auto read_checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    auto extract_input = open_archive_stream<Reader>(source.path(), read_checkpoint);
    extract_tar_stream_entries(extract_input, scanned, output.directory, output.overwrite, progress, progress_callback);
    finish_archive_stream(
        extract_input, make_archive_finishing_checkpoint(observer, scanned.total_file_bytes, scanned.entries.size()));
    publish_tar_directory_timestamps(output, std::move(timestamps), read_checkpoint);

    OperationStats stats;
    stats.input_bytes = extract_input.input_bytes();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = scanned.entries.size();
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

// Capture the manifest before reserving output so the private staging file cannot
// enter a source tree. Release the writer before reopening it for readback.
template <class Open>
OperationStats create_tar_output(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive, bool verify_after_write,
                                 const ProgressCallback& progress, Open open) {
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(sources, output_archive);
    const auto observer = borrow_archive_progress_callback(std::cref(progress));
    const auto checkpoint = make_archive_phase_checkpoint(observer, {.operation = OperationKind::Compress,
                                                                     .total_bytes = manifest.total_file_bytes,
                                                                     .total_entries = manifest.entries.size(),
                                                                     .note = "Reading source times"});
    const auto times = collect_tar_source_times(manifest, checkpoint);
    const auto serialized_size = format == ArchiveFormat::TarZstd ? tar_stream_size(manifest, times) : 0U;
    FilePublishTransaction publication(output_archive);
    OperationStats stats;
    {
        auto output = open(publication.staging_path(), serialized_size);
        if (!output) {
            throw ArchiveError("cannot create TAR archive: " + path_diagnostic_utf8(output_archive));
        }
        const auto written = write_tar_stream(manifest, output, times, progress);
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize TAR archive: " + path_diagnostic_utf8(output_archive));
        }
        stats.input_bytes = written.input_bytes;
        stats.entries = written.entries;
        if constexpr (requires { output.output_bytes(); }) {
            stats.output_bytes = output.output_bytes();
        } else {
            stats.output_bytes = regular_file_size(publication.staging_path());
        }
        if constexpr (requires { output.compression_workers(); }) {
            stats.workers = output.compression_workers();
        }
    }
    if (verify_after_write) {
        const auto verified = verify_tar(publication.staging_path(), format, progress);
        if (verified.input_bytes != stats.output_bytes || verified.output_bytes != stats.input_bytes ||
            verified.entries != stats.entries) {
            throw ArchiveError("TAR readback totals differ from the written archive");
        }
    }
    publication.commit(true);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace

void detail::extract_validated_tar_stream(std::istream& input, const TarScanResult& scanned,
                                          const std::filesystem::path& destination, bool overwrite,
                                          const ProgressCallback& progress_callback) {
    const ExtractionDestination output{.directory = destination, .overwrite = overwrite};
    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    const auto checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    auto timestamps = collect_tar_directory_timestamps(scanned, output, checkpoint);
    extract_tar_stream_entries(input, scanned, destination, overwrite, progress, progress_callback);
    publish_tar_directory_timestamps(output, std::move(timestamps), checkpoint);
}

ArchiveInventory inspect_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                             const ProgressCheckpoint& checkpoint, ArchivePathEncoding unmarked_encoding) {
    validate_tar_name_encoding(unmarked_encoding);
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
    auto scanned = scan_tar_archive(source, format, checkpoint, unmarked_encoding);
    ArchiveInventory inventory{.archive_bytes = source.size(),
                               .declared_output_bytes = scanned.total_file_bytes,
                               .compression_stream_validated = format != ArchiveFormat::Tar};
    inventory.members.reserve(scanned.entries.size());
    for (auto& entry : scanned.entries) {
        invoke_archive_checkpoint(checkpoint);
        entry.path = tar_member_path_utf8(entry);
        inventory.members.push_back({std::move(entry.path), entry.directory, entry.size});
    }
    return inventory;
}

OperationStats verify_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                          const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding) {
    validate_tar_name_encoding(unmarked_encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    invoke_archive_checkpoint(checkpoint);
    const auto scanned = scan_tar_archive(source, format, checkpoint, unmarked_encoding, TarFileScan::ReadAll);
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = scanned.entries.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

OperationStats verify_filtered_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                                   const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding) {
    if (format == ArchiveFormat::Tar) {
        throw ArchiveError("TAR verification requires a supported compression wrapper");
    }
    return verify_tar(archive_path, format, progress_callback, unmarked_encoding);
}

OperationStats create_tar_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive, const CompressOptions& options,
                             const ProgressCallback& progress) {
    const auto write = [&](auto open) {
        return create_tar_output(format, sources, output_archive, options.verify_after_write, progress, open);
    };
    switch (format) {
    case ArchiveFormat::Tar:
        return write([](const auto& path, std::uint64_t) { return std::ofstream(path, std::ios::binary); });
    case ArchiveFormat::TarGzip:
        return write(
            [&](const auto& path, std::uint64_t) { return GzipOutputStream(path, options.compression_level); });
    case ArchiveFormat::TarBzip2:
        return write(
            [&](const auto& path, std::uint64_t) { return Bzip2OutputStream(path, options.compression_level); });
    case ArchiveFormat::TarZstd:
        return write([&](const auto& path, std::uint64_t size) {
            return ZstdOutputStream(path, options.compression_level, size);
        });
    default:
        throw ArchiveError("unsupported TAR creation format");
    }
}

OperationStats compress_tar(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive, const ProgressCallback& progress_callback) {
    return create_tar_as(ArchiveFormat::Tar, sources, output_archive, {}, progress_callback);
}

OperationStats compress_tar_gzip(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive, int compression_level,
                                 const ProgressCallback& progress_callback) {
    return create_tar_as(ArchiveFormat::TarGzip, sources, output_archive, {.compression_level = compression_level},
                         progress_callback);
}

OperationStats compress_tar_bzip2(const std::vector<std::filesystem::path>& sources,
                                  const std::filesystem::path& output_archive, int compression_level,
                                  const ProgressCallback& progress_callback) {
    return create_tar_as(ArchiveFormat::TarBzip2, sources, output_archive, {.compression_level = compression_level},
                         progress_callback);
}

OperationStats compress_tar_zstd(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive, int compression_level,
                                 const ProgressCallback& progress_callback) {
    return create_tar_as(ArchiveFormat::TarZstd, sources, output_archive, {.compression_level = compression_level},
                         progress_callback);
}

namespace {

// Purpose: Extract a validated TAR archive into a destination directory.
// Inputs: `archive_path`, `output`, `progress_callback`, and `unmarked_encoding` define the extraction run.
// Outputs: Publishes validated files/directories and returns telemetry, or throws on unsafe or malformed entries.
OperationStats extract_plain_tar(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                 const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding) {
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(archive_path);
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    invoke_archive_checkpoint(validation_checkpoint);
    const auto scanned = scan_tar(archive_source, validation_checkpoint, unmarked_encoding);
    auto timestamps = collect_tar_directory_timestamps(scanned, output, validation_checkpoint);
    create_verified_directories(output.directory);

    std::ifstream input(archive_source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open TAR archive: " + path_diagnostic_utf8(archive_path));
    }
    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());

    for (const auto& entry : scanned.entries) {
        publish_tar_entry(entry, progress, progress_callback);
        const auto target = safe_join_archive_path(output.directory, entry.path, entry.encoding);
        if (entry.directory) {
            create_verified_directories(target);
            progress.finish_entry();
            continue;
        }
        extract_tar_file_payload(input, entry, target, output.overwrite, progress, progress_callback,
                                 TarPayloadLocation::Indexed);
        progress.finish_entry();
    }
    publish_tar_directory_timestamps(output, std::move(timestamps),
                                     make_archive_progress_checkpoint(progress, progress_callback));
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = scanned.entries.size();
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace

OperationStats extract_tar_as(ArchiveFormat format, const std::filesystem::path& archive_path,
                              const std::filesystem::path& destination, bool overwrite,
                              const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding) {
    return extract_tar_in_context(format, archive_path, {.directory = destination, .overwrite = overwrite},
                                  progress_callback, unmarked_encoding);
}

OperationStats extract_tar_in_context(ArchiveFormat format, const std::filesystem::path& archive_path,
                                      const ExtractionDestination& output, const ProgressCallback& progress_callback,
                                      ArchivePathEncoding unmarked_encoding) {
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("TAR restore requires its active extraction staging directory");
    }
    validate_tar_name_encoding(unmarked_encoding);
    if (format == ArchiveFormat::Tar) {
        return extract_plain_tar(archive_path, output, progress_callback, unmarked_encoding);
    }
    return with_tar_filter(format, [&]<class Reader>() {
        return extract_filtered_tar<Reader>(archive_path, output, progress_callback, unmarked_encoding);
    });
}

OperationStats extract_tar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_tar_as(ArchiveFormat::Tar, archive_path, destination, overwrite, progress_callback,
                          kDefaultTarNameEncoding);
}

OperationStats extract_tar_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback) {
    return extract_tar_as(ArchiveFormat::TarGzip, archive_path, destination, overwrite, progress_callback,
                          kDefaultTarNameEncoding);
}

OperationStats extract_tar_bzip2(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback) {
    return extract_tar_as(ArchiveFormat::TarBzip2, archive_path, destination, overwrite, progress_callback,
                          kDefaultTarNameEncoding);
}

OperationStats extract_tar_xz(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                              bool overwrite, const ProgressCallback& progress_callback) {
    return extract_tar_as(ArchiveFormat::TarXz, archive_path, destination, overwrite, progress_callback,
                          kDefaultTarNameEncoding);
}

OperationStats extract_tar_lzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback) {
    return extract_tar_as(ArchiveFormat::TarLzip, archive_path, destination, overwrite, progress_callback,
                          kDefaultTarNameEncoding);
}

OperationStats extract_tar_zstd(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback) {
    return extract_tar_as(ArchiveFormat::TarZstd, archive_path, destination, overwrite, progress_callback,
                          kDefaultTarNameEncoding);
}

}  // namespace flitzzip

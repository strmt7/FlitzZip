#include "ar/ar_adapter.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/path_text.hpp"
#include "ar/ar_reader.hpp"

#include "core/file_manifest.hpp"
#include "core/file_size.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace flitzzip {
namespace {

// Validation checkpoints are optional synchronous borrows: scans retain no
// callback or caller storage, propagate observer exceptions and publish no files.

using detail::ArEntryMetadata;
using detail::ArScanResult;

constexpr std::string_view kArGlobalMagic = "!<arch>\n";
constexpr std::string_view kArMemberMagic = "`\n";
constexpr std::size_t kArHeaderBytes = 60U;
constexpr std::size_t kArNameBytes = 16U;
constexpr std::size_t kArIoBufferBytes = 64U * 1024U;
constexpr std::uint64_t kMaxArNameBytes = kMaxArchivePathBytes;
constexpr std::uint64_t kMaxArStringTableBytes = 16U * 1024U * 1024U;
constexpr std::uint64_t kMaxArDecimalField = 9'999'999'999ULL;

struct ArRawHeader {
    std::string name;
    std::uint64_t size = 0;
    std::optional<std::int64_t> modification_seconds;
};

// Purpose: Separate consumed name framing from the optional extractable member.
// Inputs: The parser owns decoded path bytes and the exact raw BSD name extent.
// Outputs: Lets metadata remain nonextracting without changing the next member's byte alignment.
struct ArParsedMember {
    std::optional<ArEntryMetadata> entry;
    std::uint64_t name_bytes = 0;
};

// Purpose: Add two AR byte counters while detecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counters and `message` labels the failing operation.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound.
std::uint64_t checked_add_ar_bytes(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(message);
    }
    return lhs + rhs;
}

// Purpose: Return the single byte of AR padding required after odd-sized members.
// Inputs: `size` is an AR member byte count.
// Outputs: Returns zero or one.
std::uint64_t ar_padding(std::uint64_t size) {
    return size % 2U;
}

// Purpose: Write exactly one byte range to an AR output stream.
// Inputs: `output` is the destination stream and `bytes` is the payload to append.
// Outputs: Appends all bytes or throws `ArchiveError` on write failure.
void write_ar_bytes(std::ostream& output, const char* bytes, std::size_t size) {
    output.write(bytes, static_cast<std::streamsize>(size));
    if (!output) {
        throw ArchiveError("failed to write AR archive");
    }
}

// Purpose: Read an exact byte count from an input stream.
// Inputs: `input` is the archive stream, `buffer` receives bytes, and `label` names the region.
// Outputs: Fills the buffer or throws when the archive is truncated.
void read_exact(std::istream& input, char* buffer, std::size_t size, const char* label) {
    input.read(buffer, static_cast<std::streamsize>(size));
    if (input.gcount() != static_cast<std::streamsize>(size)) {
        throw ArchiveError(std::string(label) + " is truncated");
    }
}

// Inventory and extraction may seek over validated extents. Verification
// consumes the same bytes and padding in bounded windows on the pinned input.
void advance_ar_bytes(std::istream& input, std::uint64_t size, const char* label, detail::ArScanMode mode,
                      const ProgressCheckpoint& checkpoint) {
    if (mode == detail::ArScanMode::ReadAll) {
        consume_exact_stream_bytes(input, size, [](std::span<const char>) {}, label, checkpoint);
        return;
    }
    if (size == 0) {
        return;
    }
    if (size > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError(std::string(label) + " is too large to seek safely");
    }
    input.seekg(static_cast<std::streamoff>(size), std::ios::cur);
    if (!input) {
        throw ArchiveError(std::string(label) + " is truncated");
    }
}

// Purpose: Verify that a declared AR member range is fully contained in the archive file.
// Inputs: `member_start` is the current payload offset, `member_size` is the declared bytes, `archive_size` is the file
// length, and `label` names diagnostics. Outputs: Returns the validated padded end or throws before out-of-extent I/O.
std::uint64_t validate_member_extent(std::uint64_t member_start, std::uint64_t member_size, std::uint64_t archive_size,
                                     const char* label) {
    const auto payload_end = checked_add_ar_bytes(member_start, member_size, "AR member extent overflow");
    const auto padded_end =
        checked_add_ar_bytes(payload_end, ar_padding(member_size), "AR padded member extent overflow");
    if (padded_end > archive_size) {
        throw ArchiveError(std::string(label) + " extends past the end of the AR archive");
    }
    return padded_end;
}

// Purpose: Trim right-side spaces from a fixed-width AR field.
// Inputs: `value` is a fixed-width ASCII field.
// Outputs: Returns the field without trailing spaces.
std::string trim_right_spaces(std::string value) {
    while (!value.empty() && value.back() == ' ') {
        value.pop_back();
    }
    return value;
}

// Purpose: Parse a decimal AR header field.
// Inputs: `field` is a fixed-width ASCII decimal field and `name` labels diagnostics.
// Outputs: Returns the decoded value or throws on malformed input.
std::uint64_t parse_decimal_field(std::string_view field, const char* name) {
    while (!field.empty() && field.front() == ' ') {
        field.remove_prefix(1U);
    }
    while (!field.empty() && field.back() == ' ') {
        field.remove_suffix(1U);
    }
    if (field.empty()) {
        throw ArchiveError(std::string("empty AR decimal field: ") + name);
    }
    std::uint64_t value = 0;
    for (const unsigned char ch : field) {
        if (ch < static_cast<unsigned char>('0') || ch > static_cast<unsigned char>('9')) {
            throw ArchiveError(std::string("malformed AR decimal field: ") + name);
        }
        const auto digit = static_cast<std::uint64_t>(ch - '0');
        if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10U) {
            throw ArchiveError(std::string("AR decimal field overflows: ") + name);
        }
        value = value * 10U + digit;
    }
    return value;
}

// Purpose: Read optional AR modification time metadata without affecting payload admission.
// Inputs: `field` is the fixed-width decimal date field with optional space padding.
// Outputs: Returns Unix seconds or no value for an absent, malformed or deterministic-zero date.
std::optional<std::int64_t> parse_ar_modification_seconds(std::string_view field) {
    while (!field.empty() && field.front() == ' ') {
        field.remove_prefix(1U);
    }
    while (!field.empty() && field.back() == ' ') {
        field.remove_suffix(1U);
    }
    std::int64_t seconds = 0;
    const auto end = field.data() + field.size();
    const auto parsed = std::from_chars(field.data(), end, seconds);
    if (parsed.ec == std::errc{} && parsed.ptr == end && seconds != 0) {
        return seconds;
    }
    return std::nullopt;
}

// Purpose: Write one fixed-width AR header field.
// Inputs: `header` is the mutable header, `offset`/`width` select the field, and `value` is ASCII metadata.
// Outputs: Copies the value and leaves remaining bytes as spaces; throws when the value does not fit.
void put_field(std::array<char, kArHeaderBytes>& header, std::size_t offset, std::size_t width,
               std::string_view value) {
    if (value.size() > width) {
        throw ArchiveError("AR header field does not fit");
    }
    std::copy(value.begin(), value.end(), header.begin() + static_cast<std::ptrdiff_t>(offset));
}

// Purpose: Parse one AR member header.
// Inputs: `input` is positioned at a member header.
// Outputs: Returns raw header fields, or throws on malformed/truncated headers.
ArRawHeader read_ar_header(std::istream& input) {
    std::array<char, kArHeaderBytes> header{};
    read_exact(input, header.data(), header.size(), "AR member header");
    if (std::string_view(header.data() + 58, 2U) != kArMemberMagic) {
        throw ArchiveError("malformed AR member terminator");
    }
    return ArRawHeader{
        .name = trim_right_spaces(std::string(header.data(), kArNameBytes)),
        .size = parse_decimal_field(std::string_view(header.data() + 48, 10U), "size"),
        .modification_seconds = parse_ar_modification_seconds(std::string_view(header.data() + 16, 12U)),
    };
}

// Purpose: Create one AR member header using a BSD long name payload prefix.
// Inputs: `path` is the archive entry path and `payload_size` is the source file size.
// Outputs: Returns a 60-byte header; throws if the AR decimal size field cannot represent the member.
std::array<char, kArHeaderBytes> make_bsd_ar_header(std::string_view path, std::uint64_t payload_size) {
    if (path.size() > kMaxArNameBytes) {
        throw ArchiveError("AR entry name is too long");
    }
    const auto stored_size =
        checked_add_ar_bytes(payload_size, static_cast<std::uint64_t>(path.size()), "AR member size overflow");
    if (stored_size > kMaxArDecimalField) {
        throw ArchiveError("AR member is too large for the portable decimal header");
    }
    std::array<char, kArHeaderBytes> header{};
    std::fill(header.begin(), header.end(), ' ');
    put_field(header, 0, 16, "#1/" + std::to_string(path.size()));
    put_field(header, 16, 12, "0");
    put_field(header, 28, 6, "0");
    put_field(header, 34, 6, "0");
    put_field(header, 40, 8, "100644");
    put_field(header, 48, 10, std::to_string(stored_size));
    header[58] = '`';
    header[59] = '\n';
    return header;
}

// Purpose: Copy a bounded file payload into an AR output stream.
// Inputs: `source` is a regular file path, `output` is the archive stream, and `expected_size` bounds copied bytes.
// Outputs: Writes exactly `expected_size` bytes, advances progress once per successful window and propagates
// synchronous observer errors before publication. The caller owns progress and callback throughout this call.
void copy_file_to_ar(const std::filesystem::path& source, std::ostream& output, std::uint64_t expected_size,
                     ProgressState& progress, const ProgressCallback& progress_callback) {
    std::ifstream input(source, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open file for AR archive: " + path_diagnostic_utf8(source));
    }
    std::array<char, kArIoBufferBytes> buffer{};
    std::uint64_t remaining = expected_size;
    while (remaining > 0) {
        publish_progress(progress, progress_callback);
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read(buffer.data(), static_cast<std::streamsize>(chunk));
        if (input.gcount() != static_cast<std::streamsize>(chunk)) {
            throw ArchiveError("failed to read file for AR archive: " + path_diagnostic_utf8(source));
        }
        write_ar_bytes(output, buffer.data(), chunk);
        remaining -= chunk;
        progress.add_bytes(chunk);
    }
}

// Purpose: Identify BSD/Darwin index names without confusing them with GNU header markers or ordinary members.
// Inputs: `name` is a resolved name; the caller separately proves a leading-member position.
// Outputs: Returns true for the four supported BSD/Darwin symbol-table names.
bool is_bsd_symbol_table_name(std::string_view name) {
    return name == "__.SYMDEF" || name == "__.SYMDEF SORTED" || name == "__.SYMDEF_64" || name == "__.SYMDEF_64 SORTED";
}

// Purpose: Parse an unsigned decimal suffix after a prefix.
// Inputs: `value` is the complete string, `prefix` is the expected leading text, and `label` names diagnostics.
// Outputs: Returns the suffix value or throws when the suffix is malformed.
std::uint64_t parse_prefixed_decimal(std::string_view value, std::string_view prefix, const char* label) {
    if (!value.starts_with(prefix) || value.size() == prefix.size()) {
        throw ArchiveError(std::string("malformed AR ") + label);
    }
    std::uint64_t result = 0;
    for (std::size_t i = prefix.size(); i < value.size(); ++i) {
        const auto ch = static_cast<unsigned char>(value[i]);
        if (ch < static_cast<unsigned char>('0') || ch > static_cast<unsigned char>('9')) {
            throw ArchiveError(std::string("malformed AR ") + label);
        }
        const auto digit = static_cast<std::uint64_t>(ch - '0');
        if (result > (std::numeric_limits<std::uint64_t>::max() - digit) / 10U) {
            throw ArchiveError(std::string("AR ") + label + " overflows");
        }
        result = result * 10U + digit;
    }
    return result;
}

// Purpose: Resolve a GNU string-table name reference.
// Inputs: `string_table` contains the GNU `//` member and `offset` is the `/123` reference.
// Outputs: Returns the referenced filename or throws on invalid table data.
std::string resolve_gnu_long_name(const std::string& string_table, std::uint64_t offset) {
    if (offset >= string_table.size()) {
        throw ArchiveError("AR long-name offset is outside the GNU string table");
    }
    const auto start = static_cast<std::size_t>(offset);
    if (start != 0U && string_table[start - 1U] != '\n') {
        throw ArchiveError("AR long-name offset does not identify a GNU string-table entry");
    }
    auto end = string_table.find('\n', start);
    if (end == std::string::npos) {
        end = string_table.size();
    }
    if ((end - start) > kMaxArNameBytes + 1U) {
        throw ArchiveError("AR GNU long name exceeds FlitzZip path length limit");
    }
    auto name = string_table.substr(start, end - start);
    if (!name.empty() && name.back() == '/') {
        name.pop_back();
    }
    if (name.empty()) {
        throw ArchiveError("AR GNU long-name entry is empty");
    }
    if (name.size() > kMaxArNameBytes) {
        throw ArchiveError("AR GNU long name exceeds FlitzZip path length limit");
    }
    return name;
}

// Purpose: Parse one AR member name and adjust payload metadata for BSD long names.
// Inputs: `input` is positioned after the fixed header, `raw` is the parsed header, and `string_table` contains
// optional GNU long names; `leading` identifies the first physical member. Outputs: Returns an optional file
// and its separately consumed name extent; metadata
// never becomes an extraction path, and only terminal BSD NUL padding is removed from the name.
ArParsedMember parse_member_name_and_payload(std::istream& input, const ArRawHeader& raw,
                                             const std::string& string_table, bool leading) {
    const auto payload_start_pos = input.tellg();
    if (payload_start_pos == std::istream::pos_type(-1)) {
        throw ArchiveError("failed to read AR payload offset");
    }
    auto payload_offset = static_cast<std::uint64_t>(payload_start_pos);
    auto payload_size = raw.size;
    std::uint64_t name_bytes = 0;

    if (raw.name == "/" || raw.name == "/SYM64/") {
        return {};
    }

    std::string path;
    if (raw.name.starts_with("#1/")) {
        const auto name_size = parse_prefixed_decimal(raw.name, "#1/", "BSD name length");
        if (name_size == 0 || name_size > kMaxArNameBytes || name_size > payload_size) {
            throw ArchiveError("AR BSD long-name size is invalid");
        }
        std::string name(static_cast<std::size_t>(name_size), '\0');
        read_exact(input, name.data(), name.size(), "AR BSD long name");
        payload_offset = checked_add_ar_bytes(payload_offset, name_size, "AR BSD payload offset overflow");
        payload_size -= name_size;
        name_bytes = name_size;
        while (!name.empty() && name.back() == '\0') {
            name.pop_back();
        }
        path = std::move(name);
    } else if (raw.name.starts_with("/") && raw.name.size() > 1U) {
        const auto offset = parse_prefixed_decimal(raw.name, "/", "GNU long-name offset");
        path = resolve_gnu_long_name(string_table, offset);
    } else {
        path = raw.name;
        if (!path.empty() && path.back() == '/') {
            path.pop_back();
        }
    }

    if (path.empty()) {
        throw ArchiveError("AR member name is empty");
    }
    if (leading && is_bsd_symbol_table_name(path)) {
        return {.entry = std::nullopt, .name_bytes = name_bytes};
    }
    return {.entry =
                ArEntryMetadata{
                    .path = std::move(path),
                    .size = payload_size,
                    .payload_offset = payload_offset,
                    .modification_seconds = raw.modification_seconds,
                },
            .name_bytes = name_bytes};
}

// Purpose: Read a bounded GNU string-table member.
// Inputs: `input` is positioned at the table payload and `size` is the table byte count.
// Outputs: Returns table bytes or throws on a truncated table or interrupted read.
std::string read_string_table(std::istream& input, std::uint64_t size, const ProgressCheckpoint& checkpoint) {
    if (size > kMaxArStringTableBytes) {
        throw ArchiveError("AR GNU string table exceeds FlitzZip resource limits");
    }
    std::string table(static_cast<std::size_t>(size), '\0');
    for (std::size_t offset = 0; offset < table.size();) {
        invoke_archive_checkpoint(checkpoint);
        const auto count = std::min(kArIoBufferBytes, table.size() - offset);
        read_exact(input, table.data() + offset, count, "AR GNU string table");
        offset += count;
    }
    return table;
}

// Purpose: Open the pinned filesystem archive and obtain its complete validated publication plan.
// Inputs: The source pin supplies the path and extent. The encoding selects member names.
// Outputs: Returns owned metadata or propagates open, extent, framing and validation failures.
ArScanResult scan_ar(const PinnedSourceFile& source, ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint,
                     detail::ArScanMode mode = detail::ArScanMode::Index) {
    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open AR archive: " + path_diagnostic_utf8(source.path()));
    }
    return detail::scan_ar_stream(input, source.size(), encoding, checkpoint, mode);
}

// Purpose: Copy a validated AR file payload into a temporary output file.
// Inputs: `input` is the archive stream, `entry` is trusted scan metadata, `target` is the final path, and `overwrite`
// controls replacement. Caller-owned progress and observer remain live for this synchronous copy.
// Outputs: Publishes the verified file or propagates failure/cancellation without replacing the target.
void extract_ar_file_payload(std::ifstream& input, const ArEntryMetadata& entry, const std::filesystem::path& target,
                             bool overwrite, ProgressState& progress, const ProgressCallback& progress_callback) {
    if (entry.payload_offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
        throw ArchiveError("AR payload offset is too large to seek safely");
    }
    input.clear();
    input.seekg(static_cast<std::streamoff>(entry.payload_offset), std::ios::beg);
    if (!input) {
        throw ArchiveError("failed to seek AR payload");
    }

    auto temporary_target = reserve_file_publish_target(target);
    try {
        std::ofstream output(temporary_target.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create temporary extracted file: " + path_diagnostic_utf8(target));
        }
        std::array<char, kArIoBufferBytes> buffer{};
        std::uint64_t remaining = entry.size;
        while (remaining > 0) {
            publish_progress(progress, progress_callback);
            const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
            read_exact(input, buffer.data(), chunk, "AR file payload");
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
        const auto modified =
            entry.modification_seconds ? archive_timestamp_from_posix(*entry.modification_seconds, 0) : std::nullopt;
        commit_verified_file(temporary_target, target, overwrite, modified);
        cleanup_file_publish_target(temporary_target);
    } catch (...) {
        cleanup_file_publish_target(temporary_target);
        throw;
    }
}

// Write regular files in manifest order and release the private output handle
// before returning the number of serialized members. Directories have no AR records.
std::uint64_t write_ar_file(const Manifest& manifest, const std::filesystem::path& staged,
                            const std::filesystem::path& output_archive, const ProgressCallback& progress_callback) {
    std::ofstream output(staged, std::ios::binary);
    if (!output) {
        throw ArchiveError("cannot create AR archive: " + path_diagnostic_utf8(output_archive));
    }
    write_ar_bytes(output, kArGlobalMagic.data(), kArGlobalMagic.size());

    ProgressState progress;
    progress.start(OperationKind::Compress, manifest.total_file_bytes, manifest.file_count);
    std::uint64_t entries = 0;
    for (const auto& entry : manifest.entries) {
        if (entry.directory) {
            continue;
        }
        progress.set_current(entry.archive_path);
        publish_progress(progress, progress_callback);
        const auto source_lock = lock_manifest_source(entry);
        const auto header = make_bsd_ar_header(entry.archive_path, entry.size);
        write_ar_bytes(output, header.data(), header.size());
        write_ar_bytes(output, entry.archive_path.data(), entry.archive_path.size());
        copy_file_to_ar(entry.source_path, output, entry.size, progress, progress_callback);
        write_ar_bytes(output, "\n", static_cast<std::size_t>(ar_padding(entry.archive_path.size() + entry.size)));
        progress.finish_entry();
        ++entries;
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize AR archive: " + path_diagnostic_utf8(output_archive));
    }
    publish_progress(progress, progress_callback);
    return entries;
}

}  // namespace

// Purpose: Validate the bounded archive stream through the same parser used by filesystem extraction.
// Inputs: Borrowed input begins at zero; archive_size is independently established; encoding selects names.
// Outputs: Returns owned metadata only after accounting for the complete extent; rejects premature EOF and I/O
// failures.
detail::ArScanResult detail::scan_ar_stream(std::istream& input, std::uint64_t archive_size,
                                            ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint,
                                            ArScanMode mode) {
    invoke_archive_checkpoint(checkpoint);
    std::array<char, 8> magic{};
    if (archive_size < magic.size()) {
        throw ArchiveError("AR global header is truncated");
    }
    read_exact(input, magic.data(), magic.size(), "AR global header");
    if (std::string_view(magic.data(), magic.size()) != kArGlobalMagic) {
        throw ArchiveError("unsupported or malformed AR global header");
    }

    ArScanResult result;
    std::string string_table;
    std::vector<ArchivePathValidationEntry> validation_entries;
    std::uint32_t member_count = 0;
    std::uint64_t offset = magic.size();
    // An EOF probe cannot distinguish a complete archive from a shortened source.
    // Consume the independently established extent; every expected header must actually be read.
    while (offset < archive_size) {
        invoke_archive_checkpoint(checkpoint);
        if (archive_size - offset < kArHeaderBytes) {
            throw ArchiveError("AR member header is truncated");
        }
        if (member_count >= kMaxArchiveEntries) {
            throw ArchiveError("AR archive contains too many members");
        }
        ++member_count;
        const auto raw = read_ar_header(input);
        const auto member_start_pos = input.tellg();
        const auto member_start = checked_add_ar_bytes(offset, kArHeaderBytes, "AR member offset overflow");
        if (member_start_pos == std::istream::pos_type(-1) ||
            static_cast<std::uint64_t>(member_start_pos) != member_start) {
            throw ArchiveError("failed to read AR member offset");
        }
        const auto member_end = validate_member_extent(member_start, raw.size, archive_size, "AR member");
        if (raw.name == "//") {
            string_table = read_string_table(input, raw.size, checkpoint);
        } else {
            auto parsed = parse_member_name_and_payload(input, raw, string_table, member_count == 1U);
            auto& entry = parsed.entry;
            const auto consumed = parsed.name_bytes;
            if (entry.has_value()) {
                entry->path = decode_archive_name(entry->path, encoding);
                result.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
                    result.path_metadata_bytes, static_cast<std::uint64_t>(entry->path.size()) * 2U,
                    "AR retained path metadata");
                validation_entries.push_back(ArchivePathValidationEntry{
                    .path = entry->path,
                    .directory = false,
                    .encoding = ArchivePathEncoding::Utf8,
                });
                result.total_file_bytes =
                    checked_add_extracted_output_bytes(result.total_file_bytes, entry->size, "AR extracted payload");
                result.entries.push_back(std::move(*entry));
            }
            if (consumed > raw.size) {
                throw ArchiveError("AR member consumed more bytes than declared");
            }
            advance_ar_bytes(input, raw.size - consumed, "AR member payload", mode, checkpoint);
        }
        advance_ar_bytes(input, ar_padding(raw.size), "AR member padding", mode, checkpoint);
        offset = member_end;
    }

    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    return result;
}

ArchiveInventory inspect_ar(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                            const ProgressCheckpoint& checkpoint) {
    validate_archive_name_encoding(encoding);
    const auto source = pin_source_file(archive_path);
    const auto scanned = scan_ar(source, encoding, checkpoint);
    ArchiveInventory inventory{.archive_bytes = source.size(), .declared_output_bytes = scanned.total_file_bytes};
    inventory.members.reserve(scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        invoke_archive_checkpoint(checkpoint);
        inventory.members.push_back({normalize_archive_path_key(entry.path), false, entry.size});
    }
    return inventory;
}

OperationStats verify_ar(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                         const ProgressCallback& progress_callback) {
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    const auto scanned = scan_ar(source, encoding, checkpoint, detail::ArScanMode::ReadAll);
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = scanned.entries.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

OperationStats create_ar_archive(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive, const CompressOptions& options,
                                 const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(sources, output_archive);
    const auto first = std::ranges::find(manifest.entries, false, &ManifestEntry::directory);
    if (first != manifest.entries.end() && is_bsd_symbol_table_name(first->archive_path)) {
        throw ArchiveError("AR reserves this leading member name for symbol metadata; choose another archive format");
    }
    FilePublishTransaction publication(output_archive);
    OperationStats stats;
    stats.entries = write_ar_file(manifest, publication.staging_path(), output_archive, progress_callback);
    stats.input_bytes = manifest.total_file_bytes;
    stats.output_bytes = regular_file_size(publication.staging_path());
    if (options.verify_after_write) {
        const auto verified = verify_ar(publication.staging_path(), ArchivePathEncoding::Utf8, progress_callback);
        if (verified.output_bytes != stats.input_bytes || verified.entries != stats.entries) {
            throw ArchiveError("AR write verification found different entry or file-byte counts");
        }
    }
    publication.commit(true);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

OperationStats compress_ar(const std::vector<std::filesystem::path>& sources,
                           const std::filesystem::path& output_archive, const ProgressCallback& progress_callback) {
    return create_ar_archive(sources, output_archive, {}, progress_callback);
}

// Purpose: Extract supported regular-file members from a Unix AR archive.
// Inputs: `archive_path` is untrusted archive input, `destination` is the output root, `overwrite` controls final-file
// replacement, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Publishes validated files below `destination` and returns stats, or throws on unsafe metadata or I/O
// failure.
OperationStats extract_ar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback) {
    return extract_ar(archive_path, destination, overwrite, progress_callback, ArchivePathEncoding::Utf8);
}

// Purpose: Extract AR entries after explicitly decoding unmarked names to UTF-8.
// Inputs: Archive, output root, overwrite policy, synchronous progress callback, and explicit name encoding.
// Outputs: Returns operation statistics or throws on invalid metadata, encoding, or publication failure.
OperationStats extract_ar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(archive_path);
    // Scan is synchronous: borrow the original stateful observer, rather than cloning it.
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto scanned = scan_ar(archive_source, encoding, validation_checkpoint);
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(scanned.entries.size());
        for (const auto& entry : scanned.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            materialization_paths.push_back({.path = entry.path, .encoding = ArchivePathEncoding::Utf8});
        }
        validate_archive_materialization_paths(materialization_paths);
    }
    create_verified_directories(destination);

    std::ifstream input(archive_source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open AR archive: " + path_diagnostic_utf8(archive_path));
    }

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination, entry.path, ArchivePathEncoding::Utf8);
        extract_ar_file_payload(input, entry, target, overwrite, progress, progress_callback);
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

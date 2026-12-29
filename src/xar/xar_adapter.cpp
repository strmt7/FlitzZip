#include "xar/xar_adapter.hpp"
#include "xar/xar_checksum.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "miniz.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip {
namespace {

constexpr std::uint32_t kXarMagic = 0x78617221U;
constexpr std::uint16_t kXarHeaderBytes = 28U;
constexpr std::uint16_t kXarVersion = 1U;
constexpr std::size_t kXarBufferBytes = 64U * 1024U;
constexpr std::uint64_t kMaxXarTocBytes = kMaxArchiveIndexBytes;
// One DEFLATE literal/length symbol consumes at least one bit and emits at most 258 bytes.
// Charging every encoded byte, including framing and non-emitting bits, is conservative.
constexpr std::uint64_t kMaxXarDeflateOutputPerEncodedByte = 8U * 258U;
constexpr std::uint64_t kMaxXarTotalFileBytes = kMaxPipelineMemoryBytes;
constexpr std::size_t kMaxXarXmlTagBytes = 1024U;
constexpr std::size_t kMaxXarScalarTextBytes = 256U;
constexpr std::uint32_t kMaxXarXmlDepth = kMaxArchivePathComponents + 32U;
constexpr std::uint64_t kMaxXarXmlElements = static_cast<std::uint64_t>(kMaxArchiveEntries) * 32U;

static_assert(kMaxXarTocBytes <= static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()));
static_assert(kMaxXarTocBytes <= std::numeric_limits<std::uint64_t>::max() / kMaxXarDeflateOutputPerEncodedByte);

enum class XarEncoding {
    Stored,
    Zlib,
};

struct XarHeader {
    std::uint16_t header_size = 0;
    std::uint16_t version = 0;
    std::uint64_t toc_compressed_size = 0;
    std::uint64_t toc_uncompressed_size = 0;
    xar_detail::ChecksumAlgorithm checksum_algorithm = xar_detail::ChecksumAlgorithm::None;
    std::uint64_t heap_offset = 0;
};

struct XarMemberChecksum {
    xar_detail::ChecksumAlgorithm algorithm = xar_detail::ChecksumAlgorithm::None;
    xar_detail::ChecksumDigest digest{};
    bool declared = false;
    bool has_value = false;
};

struct XarMemberChecksums {
    XarMemberChecksum archived;
    XarMemberChecksum extracted;
};

struct XarEntry {
    std::string path;
    bool directory = false;
    std::uint64_t offset = 0;
    std::uint64_t compressed_size = 0;
    std::uint64_t size = 0;
    XarEncoding encoding = XarEncoding::Stored;
    std::unique_ptr<XarMemberChecksums> checksums{};
    std::optional<ArchiveTimestamp> modified;
};

struct XarTocChecksum {
    std::optional<std::uint64_t> offset;
    std::optional<std::uint64_t> size;
};

struct XarMetadata {
    XarHeader header;
    std::vector<XarEntry> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
    std::optional<XarTocChecksum> toc_checksum;
};

struct XarFileContext {
    std::string parent_path;
    std::string name;
    std::string path;
    std::string type;
    bool has_name = false;
    bool has_type = false;
    bool has_data = false;
    bool in_data = false;
    bool has_offset = false;
    bool has_size = false;
    bool has_length = false;
    std::uint64_t offset = 0;
    std::uint64_t compressed_size = 0;
    std::uint64_t size = 0;
    std::string encoding_style;
    bool has_encoding_style = false;
    std::unique_ptr<XarMemberChecksums> checksums;
    std::optional<ArchiveTimestamp> modified;
};

// Purpose: Return true for XML whitespace characters used in XAR TOCs.
// Inputs: `ch` is a candidate character.
// Outputs: Returns whether the character is ASCII XML whitespace.
bool is_ascii_space(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}

// Purpose: Trim surrounding ASCII whitespace for XML syntax and non-name scalar fields.
// Inputs: `text` is a raw XML substring.
// Outputs: Returns a view without leading or trailing ASCII whitespace.
std::string_view trim_ascii(std::string_view text) {
    while (!text.empty() && is_ascii_space(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && is_ascii_space(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

// Purpose: Append one Unicode scalar as UTF-8.
// Inputs: `output` receives bytes and `codepoint` is a decoded XML numeric entity.
// Outputs: Appends UTF-8 bytes or throws when the scalar is invalid.
void append_utf8(std::string& output, std::uint32_t codepoint) {
    if (codepoint <= 0x7FU) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FFU) {
        output.push_back(static_cast<char>(0xC0U | (codepoint >> 6U)));
        output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else if (codepoint >= 0xD800U && codepoint <= 0xDFFFU) {
        throw SecurityError("XAR TOC contains a surrogate XML entity");
    } else if (codepoint <= 0xFFFFU) {
        output.push_back(static_cast<char>(0xE0U | (codepoint >> 12U)));
        output.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
        output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else if (codepoint <= 0x10FFFFU) {
        output.push_back(static_cast<char>(0xF0U | (codepoint >> 18U)));
        output.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU)));
        output.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
        output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
    } else {
        throw SecurityError("XAR TOC contains an invalid XML entity");
    }
}

// Purpose: Parse an XML numeric entity body.
// Inputs: `entity` excludes leading `&` and trailing `;`.
// Outputs: Returns the decoded scalar value or throws on malformed input.
std::uint32_t parse_xml_numeric_entity(std::string_view entity) {
    if (entity.size() < 2U || entity.front() != '#') {
        throw SecurityError("XAR TOC contains an unsupported XML entity");
    }
    int base = 10;
    entity.remove_prefix(1);
    if (!entity.empty() && (entity.front() == 'x' || entity.front() == 'X')) {
        base = 16;
        entity.remove_prefix(1);
    }
    if (entity.empty()) {
        throw SecurityError("XAR TOC contains an empty XML numeric entity");
    }
    std::uint32_t value = 0;
    const auto* first = entity.data();
    const auto* last = entity.data() + entity.size();
    const auto result = std::from_chars(first, last, value, base);
    if (result.ec != std::errc{} || result.ptr != last) {
        throw SecurityError("XAR TOC contains a malformed XML numeric entity");
    }
    return value;
}

// Purpose: Decode XML text for the limited XAR TOC parser.
// Inputs: `text` is raw XML character data or an attribute value.
// Outputs: Returns decoded UTF-8 text with significant whitespace preserved; rejects unsupported entities.
std::string decode_xml_text(std::string_view text) {
    std::string output;
    output.reserve(text.size());
    std::size_t index = 0;
    while (index < text.size()) {
        if (text[index] != '&') {
            output.push_back(text[index]);
            ++index;
            continue;
        }
        const auto semicolon = text.find(';', index + 1U);
        if (semicolon == std::string_view::npos) {
            throw SecurityError("XAR TOC contains an unterminated XML entity");
        }
        const auto entity = text.substr(index + 1U, semicolon - index - 1U);
        if (entity == "amp") {
            output.push_back('&');
        } else if (entity == "lt") {
            output.push_back('<');
        } else if (entity == "gt") {
            output.push_back('>');
        } else if (entity == "quot") {
            output.push_back('"');
        } else if (entity == "apos") {
            output.push_back('\'');
        } else {
            append_utf8(output, parse_xml_numeric_entity(entity));
        }
        index = semicolon + 1U;
    }
    return output;
}

// Purpose: Parse an unsigned decimal integer from XAR XML text.
// Inputs: `text` is the raw field value and `field` names diagnostics.
// Outputs: Returns the decoded integer or throws on malformed/overflowing input.
std::uint64_t parse_decimal_u64(std::string_view text, const char* field) {
    const auto decoded = decode_xml_text(trim_ascii(text));
    if (decoded.empty() || !std::ranges::all_of(decoded, [](unsigned char ch) { return ch >= '0' && ch <= '9'; })) {
        throw ArchiveError(std::string("XAR ") + field + " is not a decimal integer");
    }
    std::uint64_t value = 0;
    const auto* first = decoded.data();
    const auto* last = decoded.data() + decoded.size();
    const auto result = std::from_chars(first, last, value, 10);
    if (result.ec != std::errc{} || result.ptr != last) {
        throw ArchiveError(std::string("XAR ") + field + " overflows");
    }
    return value;
}

// Purpose: Decode a big-endian unsigned 16-bit field.
// Inputs: `bytes` points to at least two bytes.
// Outputs: Returns the decoded integer.
std::uint16_t read_be16(const unsigned char* bytes) {
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8U) |
                                      static_cast<std::uint16_t>(bytes[1]));
}

// Purpose: Decode a big-endian unsigned 32-bit field.
// Inputs: `bytes` points to at least four bytes.
// Outputs: Returns the decoded integer.
std::uint32_t read_be32(const unsigned char* bytes) {
    return (static_cast<std::uint32_t>(bytes[0]) << 24U) | (static_cast<std::uint32_t>(bytes[1]) << 16U) |
           (static_cast<std::uint32_t>(bytes[2]) << 8U) | static_cast<std::uint32_t>(bytes[3]);
}

// Purpose: Decode a big-endian unsigned 64-bit field.
// Inputs: `bytes` points to at least eight bytes.
// Outputs: Returns the decoded integer.
std::uint64_t read_be64(const unsigned char* bytes) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < 8U; ++index) {
        value = (value << 8U) | static_cast<std::uint64_t>(bytes[index]);
    }
    return value;
}

// Purpose: Convert an unsigned offset to a stream offset after bounds checking.
// Inputs: `value` is a byte offset and `context` identifies the caller.
// Outputs: Returns a signed stream offset or throws when the host cannot represent it.
std::streamoff to_streamoff(std::uint64_t value, const char* context) {
    const auto max_streamoff = static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max());
    if (value > max_streamoff) {
        throw ArchiveError(std::string("XAR ") + context + " offset exceeds host stream limits");
    }
    return static_cast<std::streamoff>(value);
}

// Purpose: Add two byte counts while rejecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counts; `context` identifies diagnostics.
// Outputs: Returns the sum or throws before overflow.
std::uint64_t checked_add_u64(std::uint64_t lhs, std::uint64_t rhs, const char* context) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(std::string("XAR ") + context + " overflows");
    }
    return lhs + rhs;
}

// Purpose: Read and validate the fixed XAR binary header.
// Inputs: `input` is open and `archive_size` is the full file size.
// Outputs: Returns decoded header fields or throws on malformed metadata.
XarHeader read_xar_header(std::ifstream& input, std::uint64_t archive_size) {
    if (archive_size < kXarHeaderBytes) {
        throw ArchiveError("XAR archive is too small");
    }
    std::array<unsigned char, kXarHeaderBytes> bytes{};
    input.seekg(0, std::ios::beg);
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (static_cast<std::size_t>(input.gcount()) != bytes.size()) {
        throw ArchiveError("failed to read XAR header");
    }
    if (read_be32(bytes.data()) != kXarMagic) {
        throw ArchiveError("invalid XAR magic");
    }
    XarHeader header;
    header.header_size = read_be16(bytes.data() + 4U);
    header.version = read_be16(bytes.data() + 6U);
    header.toc_compressed_size = read_be64(bytes.data() + 8U);
    header.toc_uncompressed_size = read_be64(bytes.data() + 16U);
    const auto checksum_id = read_be32(bytes.data() + 24U);
    if (header.header_size < kXarHeaderBytes || header.header_size > archive_size) {
        throw ArchiveError("XAR header size is invalid");
    }
    if (header.version != kXarVersion) {
        throw ArchiveError("unsupported XAR version");
    }
    if (header.toc_compressed_size == 0U || header.toc_uncompressed_size == 0U ||
        header.toc_compressed_size > kMaxXarTocBytes || header.toc_uncompressed_size > kMaxXarTocBytes) {
        throw ArchiveError("XAR TOC size exceeds resource limits");
    }
    header.heap_offset = checked_add_u64(header.header_size, header.toc_compressed_size, "TOC end");
    if (header.heap_offset > archive_size) {
        throw ArchiveError("XAR TOC extends beyond archive size");
    }
    if (checksum_id >= xar_detail::kChecksumInfo.size()) {
        throw ArchiveError("XAR TOC checksum algorithms are limited to none, SHA-1, MD5, SHA-256, and SHA-512");
    }
    header.checksum_algorithm = static_cast<xar_detail::ChecksumAlgorithm>(checksum_id);
    if (header.toc_uncompressed_size > header.toc_compressed_size * kMaxXarDeflateOutputPerEncodedByte) {
        throw ArchiveError("XAR TOC decoded extent exceeds possible DEFLATE capacity");
    }
    return header;
}

// Purpose: Extract the element name from an XML tag body.
// Inputs: `tag` is the text between `<` and `>`.
// Outputs: Returns the tag name without slash/attributes, or throws on malformed input.
std::string xml_tag_name(std::string_view tag) {
    tag = trim_ascii(tag);
    if (!tag.empty() && tag.front() == '/') {
        tag.remove_prefix(1);
        tag = trim_ascii(tag);
    }
    if (tag.empty()) {
        throw ArchiveError("XAR TOC contains an empty XML tag");
    }
    std::size_t end = 0;
    while (end < tag.size() && !is_ascii_space(tag[end]) && tag[end] != '/') {
        ++end;
    }
    if (end == 0U) {
        throw ArchiveError("XAR TOC contains a malformed XML tag");
    }
    return std::string(tag.substr(0, end));
}

// Purpose: Read one XML attribute value from a tag body.
// Inputs: `tag` is the text between `<` and `>`, and `name` is the attribute to read.
// Outputs: Returns a decoded attribute value, or an empty string when absent.
std::string xml_attribute(std::string_view tag, std::string_view name) {
    std::optional<std::string_view> match;
    std::size_t index = 0;
    while (index < tag.size()) {
        while (index < tag.size() && (is_ascii_space(tag[index]) || tag[index] == '/')) {
            ++index;
        }
        const auto name_start = index;
        while (index < tag.size() && !is_ascii_space(tag[index]) && tag[index] != '=' && tag[index] != '/') {
            ++index;
        }
        const auto attr_name = tag.substr(name_start, index - name_start);
        while (index < tag.size() && is_ascii_space(tag[index])) {
            ++index;
        }
        if (index >= tag.size() || tag[index] != '=') {
            continue;
        }
        ++index;
        while (index < tag.size() && is_ascii_space(tag[index])) {
            ++index;
        }
        if (index >= tag.size() || (tag[index] != '"' && tag[index] != '\'')) {
            throw ArchiveError("XAR TOC contains a malformed XML attribute");
        }
        const char quote = tag[index++];
        const auto value_start = index;
        while (index < tag.size() && tag[index] != quote) {
            ++index;
        }
        if (index >= tag.size()) {
            throw ArchiveError("XAR TOC contains an unterminated XML attribute");
        }
        const auto value = tag.substr(value_start, index - value_start);
        ++index;
        if (attr_name == name) {
            if (match) {
                throw ArchiveError("XAR TOC contains a duplicate XML attribute");
            }
            match = value;
        }
    }
    return match ? decode_xml_text(*match) : std::string{};
}

// Purpose: Convert XAR's encoding style string to an implemented decoder.
// Inputs: `style` is the decoded `encoding` style attribute.
// Outputs: Returns the internal encoding mode, or throws on unsupported algorithms.
XarEncoding xar_encoding_from_style(std::string_view style) {
    if (style.empty() || style == "application/octet-stream") {
        return XarEncoding::Stored;
    }
    if (style == "application/x-gzip" || style == "application/zlib" || style == "application/x-zlib") {
        return XarEncoding::Zlib;
    }
    throw ArchiveError("unsupported XAR payload encoding: " + std::string(style));
}

// Purpose: Decode and retain one bounded XAR filename while incrementally constructing its full path.
// Inputs: `context` is the active file, `text` is raw XML name content, and `metadata` owns the aggregate path budget.
// Outputs: Sets the context name/path once or throws before oversized, nested, or duplicate metadata is allocated.
void set_xar_file_name(XarFileContext& context, std::string_view text, XarMetadata& metadata) {
    if (context.has_name) {
        throw ArchiveError("XAR file entry contains duplicate name metadata");
    }
    if (text.size() > kMaxArchivePathComponentBytes) {
        throw ArchiveError("XAR filename exceeds FlitzZip component length limit");
    }
    auto name = decode_xml_text(text);
    if (name.empty()) {
        throw SecurityError("XAR filename is empty");
    }
    const auto normalized_name = normalize_archive_path_key(name);
    if (normalized_name != name || name.find_first_of("/\\") != std::string::npos) {
        throw SecurityError("XAR filename is not a single canonical path component");
    }
    const auto separator_bytes = context.parent_path.empty() ? 0U : 1U;
    const auto required_bytes = name.size() + separator_bytes;
    if (required_bytes > kMaxArchivePathBytes || context.parent_path.size() > kMaxArchivePathBytes - required_bytes) {
        throw ArchiveError("XAR path exceeds FlitzZip path length limit");
    }
    std::string path = context.parent_path;
    if (!path.empty()) {
        path.push_back('/');
    }
    path.append(name);
    metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
        metadata.path_metadata_bytes, static_cast<std::uint64_t>(name.size()) + path.size(),
        "XAR active path metadata");
    context.name = std::move(name);
    context.path = std::move(path);
    context.has_name = true;
}

// Purpose: Add an entry's decoded size to the archive total with resource limits.
// Inputs: `total` is the running byte count and `size` is the next file size.
// Outputs: Returns the updated total or throws on overflow/resource exhaustion.
std::uint64_t checked_add_xar_bytes(std::uint64_t total, std::uint64_t size) {
    total = checked_add_u64(total, size, "decoded size total");
    if (total > kMaxXarTotalFileBytes) {
        throw ArchiveError("XAR decoded payload exceeds FlitzZip resource limit");
    }
    return total;
}

// Purpose: Finalize the current XAR file context into product metadata.
// Inputs: `stack` contains active contexts and `metadata` receives finished entries.
// Outputs: Appends one directory/file entry or throws on unsupported metadata.
void finalize_xar_file(std::vector<XarFileContext>& stack, XarMetadata& metadata) {
    if (stack.empty()) {
        throw ArchiveError("XAR TOC closes a file entry without opening one");
    }
    if (metadata.entries.size() >= kMaxArchiveEntries) {
        throw ArchiveError("XAR archive contains too many entries");
    }
    auto& current = stack.back();
    if (!current.has_name || current.path.empty()) {
        throw ArchiveError("XAR file entry is missing a name");
    }
    const auto path = normalize_archive_path_key(current.path);
    metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(metadata.path_metadata_bytes, path.size(),
                                                                           "XAR retained entry path metadata");
    if (current.type == "directory") {
        metadata.entries.push_back(XarEntry{.path = path, .directory = true, .modified = current.modified});
    } else if (current.type == "file") {
        if (!current.has_offset || !current.has_size || !current.has_length) {
            throw ArchiveError("XAR file entry is missing data offset, size, or length");
        }
        metadata.total_file_bytes = checked_add_xar_bytes(metadata.total_file_bytes, current.size);
        metadata.entries.push_back(XarEntry{
            .path = path,
            .directory = false,
            .offset = current.offset,
            .compressed_size = current.compressed_size,
            .size = current.size,
            .encoding = xar_encoding_from_style(current.encoding_style),
            .checksums = std::move(current.checksums),
            .modified = current.modified,
        });
    } else if (current.type == "symlink" || current.type == "hardlink") {
        throw SecurityError("XAR symbolic and hard links are not supported");
    } else if (!current.has_type || current.type.empty()) {
        throw ArchiveError("XAR file entry is missing a type");
    } else {
        throw SecurityError("unsupported XAR file entry type: " + current.type);
    }
    stack.pop_back();
}

// Purpose: Decode the canonical UTC date used by a XAR member's mtime element.
// Inputs: `text` is the optional XML text for YYYY-MM-DDTHH:MM:SSZ.
// Outputs: Returns the representable UTC time or no value for an unspecified or invalid date.
std::optional<ArchiveTimestamp> xar_modification_time(std::string_view text) {
    const auto value = trim_ascii(text);
    if (value.size() != 20U || value[4] != '-' || value[7] != '-' || value[10] != 'T' || value[13] != ':' ||
        value[16] != ':' || value[19] != 'Z') {
        return std::nullopt;
    }
    constexpr std::array offsets{0U, 5U, 8U, 11U, 14U, 17U};
    std::array<unsigned, offsets.size()> fields{};
    for (std::size_t index = 0; index < offsets.size(); ++index) {
        const auto start = value.data() + offsets[index];
        const auto end = start + (index == 0 ? 4U : 2U);
        const auto parsed = std::from_chars(start, end, fields[index]);
        if (parsed.ec != std::errc{} || parsed.ptr != end) {
            return std::nullopt;
        }
    }
    using namespace std::chrono;
    const auto [y, m, d, hour, minute, second] = fields;
    const auto calendar = year{static_cast<int>(y)} / month{m} / day{d};
    if (!calendar.ok() || hour > 23U || minute > 59U || second > 59U) {
        return std::nullopt;
    }
    const auto utc = sys_days{calendar} + hours{hour} + minutes{minute} + seconds{second};
    return archive_timestamp_from_posix(utc.time_since_epoch().count(), 0);
}

// Purpose: Apply decoded XML text to the active XAR file context.
// Inputs: `tag` is the current element name, `text` is raw XML character data, `stack` contains active files, and
// `metadata` owns aggregate path accounting.
// Outputs: Mutates supported fields; XAR data length is stored bytes and size is decoded bytes.
void apply_xar_text(std::string_view tag, std::string_view text, std::vector<XarFileContext>& stack,
                    XarMetadata& metadata) {
    if (stack.empty()) {
        return;
    }
    auto& current = stack.back();
    if (!current.in_data && tag == "name") {
        set_xar_file_name(current, text, metadata);
    } else if (!current.in_data && tag == "type") {
        if (current.has_type || trim_ascii(text).size() > kMaxXarScalarTextBytes) {
            throw ArchiveError("XAR file entry contains duplicate or oversized type metadata");
        }
        current.type = decode_xml_text(trim_ascii(text));
        current.has_type = true;
    } else if (current.in_data && tag == "offset") {
        if (current.has_offset || trim_ascii(text).size() > kMaxXarScalarTextBytes) {
            throw ArchiveError("XAR payload offset metadata is duplicate or oversized");
        }
        current.offset = parse_decimal_u64(text, "payload offset");
        current.has_offset = true;
    } else if (current.in_data && tag == "size") {
        if (current.has_size || trim_ascii(text).size() > kMaxXarScalarTextBytes) {
            throw ArchiveError("XAR payload size metadata is duplicate or oversized");
        }
        current.size = parse_decimal_u64(text, "payload decoded size");
        current.has_size = true;
    } else if (current.in_data && tag == "length") {
        if (current.has_length || trim_ascii(text).size() > kMaxXarScalarTextBytes) {
            throw ArchiveError("XAR payload length metadata is duplicate or oversized");
        }
        current.compressed_size = parse_decimal_u64(text, "payload encoded length");
        current.has_length = true;
    }
}

// Purpose: Validate all XAR file payload byte ranges.
// Inputs: Parsed entries, full archive size and the validated TOC checksum position when present.
// Outputs: Throws when any declared heap range is impossible or resource-exhaustive.
void validate_xar_ranges(const XarMetadata& metadata, std::uint64_t archive_size,
                         std::optional<std::uint64_t> toc_checksum_start) {
    const auto digest_size = xar_detail::checksum_info(metadata.header.checksum_algorithm).size;
    for (const auto& entry : metadata.entries) {
        if (entry.directory) {
            continue;
        }
        const auto start = checked_add_u64(metadata.header.heap_offset, entry.offset, "payload offset");
        const auto end = checked_add_u64(start, entry.compressed_size, "payload end");
        if (end > archive_size) {
            throw ArchiveError("XAR payload range extends beyond archive size: " + entry.path);
        }
        if (toc_checksum_start && entry.compressed_size != 0U && start < *toc_checksum_start + digest_size &&
            end > *toc_checksum_start) {
            throw ArchiveError("XAR payload overlaps its TOC checksum: " + entry.path);
        }
        if (entry.encoding == XarEncoding::Stored && entry.compressed_size != entry.size) {
            throw ArchiveError("XAR stored payload size does not match decoded length: " + entry.path);
        }
    }
}

struct XarTocParseState {
    XarMetadata metadata;
    std::vector<XarFileContext> file_stack;
    std::vector<std::string> tag_stack;
    std::uint64_t tag_stack_bytes = 0;
    std::uint64_t element_count = 0;
    bool saw_xar_root = false;
    bool saw_toc = false;
    // The active checksum is a leaf owned by the current file context.
    XarMemberChecksum* member_checksum = nullptr;
};

std::optional<xar_detail::ChecksumAlgorithm> parse_xar_checksum_style(std::string style) {
    std::ranges::transform(style, style.begin(),
                           [](char ch) { return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch; });
    using xar_detail::ChecksumAlgorithm;
    if (style == "sha1" || style == "sha") {
        return ChecksumAlgorithm::Sha1;
    }
    if (style == "md5") {
        return ChecksumAlgorithm::Md5;
    }
    if (style == "sha256") {
        return ChecksumAlgorithm::Sha256;
    }
    if (style == "sha512") {
        return ChecksumAlgorithm::Sha512;
    }
    if (style == "none") {
        return ChecksumAlgorithm::None;
    }
    return std::nullopt;
}

void open_xar_member_checksum(std::string_view tag, bool archived, bool self_closing, XarTocParseState& state) {
    auto& checksums = state.file_stack.back().checksums;
    if (!checksums) {
        checksums = std::make_unique<XarMemberChecksums>();
    }
    auto& record = archived ? checksums->archived : checksums->extracted;
    if (record.declared) {
        throw ArchiveError("duplicate XAR file checksum declaration");
    }
    const auto style = xml_attribute(tag, "style");
    const auto algorithm = parse_xar_checksum_style(style);
    if (!algorithm) {
        throw ArchiveError("unsupported XAR file checksum style: " + style);
    }
    record.algorithm = *algorithm;
    record.declared = true;
    if (!self_closing) {
        state.member_checksum = &record;
    } else if (record.algorithm != xar_detail::ChecksumAlgorithm::None) {
        throw ArchiveError("missing XAR file checksum value");
    }
}

void apply_xar_member_checksum_text(XarMemberChecksum& checksum, std::string_view text) {
    const auto value = trim_ascii(text);
    if (value.empty()) {
        return;
    }
    const auto size = xar_detail::checksum_info(checksum.algorithm).size;
    if (size == 0U || checksum.has_value || value.size() > kMaxXarScalarTextBytes) {
        throw ArchiveError("invalid XAR file checksum text");
    }
    const auto hex = decode_xml_text(value);
    if (hex.size() != size * 2U) {
        throw ArchiveError("invalid XAR file checksum text");
    }
    for (std::size_t index = 0; index < size; ++index) {
        const auto* start = hex.data() + index * 2U;
        const auto* end = start + 2U;
        const auto result = std::from_chars(start, end, checksum.digest[index], 16);
        if (result.ec != std::errc{} || result.ptr != end) {
            throw ArchiveError("invalid XAR file checksum text");
        }
    }
    checksum.has_value = true;
}

bool in_xar_toc_checksum(const XarTocParseState& state) {
    return state.metadata.toc_checksum && state.tag_stack.size() >= 3U && state.tag_stack[1] == "toc" &&
           state.tag_stack[2] == "checksum";
}

void apply_xar_toc_checksum_text(XarTocParseState& state, std::string_view text) {
    const auto& tag = state.tag_stack.back();
    auto& checksum = *state.metadata.toc_checksum;
    if (tag == "checksum") {
        if (!trim_ascii(text).empty()) {
            throw ArchiveError("XAR TOC checksum contains unexpected text");
        }
        return;
    }
    auto& field = tag == "offset" ? checksum.offset : checksum.size;
    if (field || trim_ascii(text).size() > kMaxXarScalarTextBytes) {
        throw ArchiveError("XAR TOC checksum extent is duplicate or oversized");
    }
    field = parse_decimal_u64(text, "TOC checksum extent");
}

// Purpose: Apply one bounded XML text interval to the active XAR element.
// Inputs: `xml`, `start`, and `end` delimit text; `state` owns active tag/file context.
// Outputs: Updates active metadata, accepts outside-root whitespace, or rejects non-XML trailing/prefix bytes.
void consume_xar_toc_text(std::string_view xml, std::size_t start, std::size_t end, XarTocParseState& state) {
    if (end <= start) {
        return;
    }
    const auto text = xml.substr(start, end - start);
    if (state.tag_stack.empty()) {
        if (std::ranges::any_of(text, [](char value) { return !is_ascii_space(value); })) {
            throw ArchiveError("XAR TOC contains text outside its root element");
        }
        return;
    }
    if (state.member_checksum) {
        apply_xar_member_checksum_text(*state.member_checksum, text);
    } else if (in_xar_toc_checksum(state)) {
        apply_xar_toc_checksum_text(state, text);
    } else if (state.tag_stack.back() == "mtime" && state.tag_stack.size() >= 2U &&
               state.tag_stack[state.tag_stack.size() - 2U] == "file" && !state.file_stack.empty()) {
        auto& current = state.file_stack.back();
        if (!current.modified) {
            current.modified = xar_modification_time(text);
        }
    } else {
        apply_xar_text(state.tag_stack.back(), text, state.file_stack, state.metadata);
    }
}

// Purpose: Enforce the canonical XAR/TOC/file/data ownership hierarchy before mutating parser state.
// Inputs: `name`/`self_closing` describe the opening element and `state` contains its current parent and root history.
// Outputs: Records unique root/TOC admission or throws before misplaced identity/payload fields can be accepted.
void validate_xar_toc_open_context(const std::string& name, bool self_closing, XarTocParseState& state) {
    if (state.member_checksum) {
        throw ArchiveError("XAR file checksum contains nested markup");
    }
    if (state.tag_stack.empty()) {
        if (name != "xar" || state.saw_xar_root || self_closing) {
            throw ArchiveError("XAR TOC must contain one nonempty xar root element");
        }
        state.saw_xar_root = true;
        return;
    }
    const auto& parent = state.tag_stack.back();
    if (parent == "xar") {
        if (name != "toc" || state.saw_toc || self_closing) {
            throw ArchiveError("XAR root must contain one nonempty toc element");
        }
        state.saw_toc = true;
        return;
    }
    if (name == "xar" || name == "toc") {
        throw ArchiveError("XAR root and toc elements cannot be nested or repeated");
    }
    if (name == "signature" && parent == "toc" &&
        state.metadata.header.checksum_algorithm == xar_detail::ChecksumAlgorithm::None) {
        // Signature metadata cannot describe an unchecked table of contents.
        // This is format consistency only; no signature authentication is claimed.
        throw ArchiveError("XAR TOC signature contradicts the archive header");
    }
    if (in_xar_toc_checksum(state)) {
        if (state.metadata.header.checksum_algorithm == xar_detail::ChecksumAlgorithm::None) {
            throw ArchiveError("XAR no-checksum TOC declaration must be empty");
        }
        if (parent != "checksum" || self_closing || (name != "offset" && name != "size")) {
            throw ArchiveError("XAR TOC checksum has invalid extent metadata");
        }
        const auto& checksum = *state.metadata.toc_checksum;
        if (name == "offset" ? checksum.offset.has_value() : checksum.size.has_value()) {
            throw ArchiveError("XAR TOC checksum extent is duplicate");
        }
        return;
    }
    if (name == "file" && parent != "toc" && parent != "file") {
        throw ArchiveError("XAR file entry is outside toc/file ownership");
    }
    if ((name == "name" || name == "type" || name == "data") && parent != "file") {
        throw ArchiveError("XAR file metadata is outside its file entry");
    }
    if ((name == "offset" || name == "size" || name == "length" || name == "encoding") && parent != "data") {
        throw ArchiveError("XAR payload metadata is outside its data element");
    }
}

// Purpose: Close one validated XML element and its XAR file/data state.
// Inputs: `name` is the canonical closing tag name and `state` owns active stacks.
// Outputs: Pops matching state or throws on mismatched or context-invalid XML.
void close_xar_toc_tag(const std::string& name, XarTocParseState& state) {
    if (state.tag_stack.empty() || state.tag_stack.back() != name) {
        throw ArchiveError("XAR TOC contains mismatched XML tags");
    }
    if (state.member_checksum) {
        if (state.member_checksum->algorithm != xar_detail::ChecksumAlgorithm::None &&
            !state.member_checksum->has_value) {
            throw ArchiveError("missing XAR file checksum value");
        }
        state.member_checksum = nullptr;
    } else if (in_xar_toc_checksum(state)) {
        const auto& checksum = *state.metadata.toc_checksum;
        if ((name == "offset" && !checksum.offset) || (name == "size" && !checksum.size)) {
            throw ArchiveError("XAR TOC checksum extent is empty");
        }
    } else if (name == "file") {
        finalize_xar_file(state.file_stack, state.metadata);
    } else if (name == "data") {
        if (state.file_stack.empty()) {
            throw ArchiveError("XAR TOC closes data outside a file entry");
        }
        state.file_stack.back().in_data = false;
    }
    state.tag_stack_bytes -= state.tag_stack.back().size();
    state.tag_stack.pop_back();
}

// Purpose: Open one validated XML element and update active XAR file/data state.
// Inputs: `tag` is raw bounded tag text, `name` is canonical, `self_closing` is syntax state, and `state` is mutable.
// Outputs: Pushes/finalizes bounded context or throws before invalid nesting or duplicate metadata is retained.
void open_xar_toc_tag(std::string_view tag, const std::string& name, bool self_closing, XarTocParseState& state) {
    validate_xar_toc_open_context(name, self_closing, state);
    if (name == "checksum" && state.tag_stack.size() == 2U && state.tag_stack.back() == "toc") {
        const auto algorithm = state.metadata.header.checksum_algorithm;
        if (algorithm == xar_detail::ChecksumAlgorithm::None) {
            // An unchecksummed header may omit the declaration or use one empty legacy leaf.
            // Retain its ownership even when there is no digest extent to consume.
            if (state.metadata.toc_checksum) {
                throw ArchiveError("XAR TOC checksum declaration is duplicate or invalid");
            }
            const auto style = xml_attribute(tag, "style");
            if (!style.empty() && parse_xar_checksum_style(style) != algorithm) {
                throw ArchiveError("XAR TOC checksum style contradicts the archive header");
            }
            state.metadata.toc_checksum.emplace();
        } else {
            if (self_closing || state.metadata.toc_checksum ||
                parse_xar_checksum_style(xml_attribute(tag, "style")) != algorithm) {
                throw ArchiveError("XAR TOC checksum declaration is duplicate or invalid");
            }
            state.metadata.toc_checksum.emplace();
        }
    } else if (name == "file") {
        if (state.file_stack.size() >= kMaxArchivePathComponents ||
            state.metadata.entries.size() >= kMaxArchiveEntries) {
            throw ArchiveError("XAR file nesting or entry count exceeds FlitzZip limits");
        }
        XarFileContext context;
        if (!state.file_stack.empty()) {
            const auto& parent = state.file_stack.back();
            if (!parent.has_name || parent.path.empty() || !parent.has_type || parent.type != "directory") {
                throw ArchiveError("XAR file entry is nested below incomplete or non-directory metadata");
            }
            state.metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
                state.metadata.path_metadata_bytes, parent.path.size(), "XAR nested parent path metadata");
            context.parent_path = parent.path;
        }
        state.file_stack.push_back(std::move(context));
    } else if (name == "data") {
        if (state.file_stack.empty()) {
            throw ArchiveError("XAR TOC opens data outside a file entry");
        }
        auto& current = state.file_stack.back();
        if (current.has_data) {
            throw ArchiveError("XAR file entry contains duplicate data metadata");
        }
        current.has_data = true;
        current.in_data = !self_closing;
    } else if ((name == "archived-checksum" || name == "extracted-checksum" || name == "unarchived-checksum") &&
               !state.tag_stack.empty() && state.tag_stack.back() == "data") {
        open_xar_member_checksum(tag, name == "archived-checksum", self_closing, state);
    } else if (name == "encoding" && !state.file_stack.empty() && state.file_stack.back().in_data) {
        const auto style = xml_attribute(tag, "style");
        if (!style.empty()) {
            if (style.size() > kMaxXarScalarTextBytes || state.file_stack.back().has_encoding_style) {
                throw ArchiveError("XAR payload encoding metadata is duplicate or oversized");
            }
            state.file_stack.back().encoding_style = style;
            state.file_stack.back().has_encoding_style = true;
        }
    }
    if (!self_closing) {
        if (state.tag_stack.size() >= kMaxXarXmlDepth) {
            throw ArchiveError("XAR XML nesting exceeds FlitzZip limits");
        }
        state.tag_stack_bytes =
            checked_add_archive_path_metadata_bytes(state.tag_stack_bytes, name.size(), "XAR active XML tag metadata");
        state.tag_stack.push_back(name);
    } else if (name == "file") {
        finalize_xar_file(state.file_stack, state.metadata);
    }
}

// Purpose: Apply final aggregate path validation to parsed XAR entries.
// Inputs: `metadata` owns all complete entry paths and the running metadata-byte budget.
// Outputs: Updates validation-work accounting and throws on duplicates, conflicts, or unsafe paths.
void validate_xar_toc_paths(XarMetadata& metadata) {
    std::vector<ArchivePathValidationEntry> validation_entries;
    validation_entries.reserve(metadata.entries.size());
    for (const auto& entry : metadata.entries) {
        metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            metadata.path_metadata_bytes, entry.path.size(), "XAR path validation metadata");
        validation_entries.push_back({
            .path = entry.path,
            .directory = entry.directory,
            .encoding = ArchivePathEncoding::Utf8,
        });
    }
    validate_archive_path_set(validation_entries);
}

// Purpose: Parse the decompressed XAR XML TOC into archive metadata.
// Inputs: `toc_bytes` contains UTF-8 XML and `header` contains binary TOC bounds.
// Outputs: Returns validated entry metadata or throws on unsupported TOC constructs.
XarMetadata parse_xar_toc(std::span<const unsigned char> toc_bytes, const XarHeader& header) {
    const std::string_view xml(reinterpret_cast<const char*>(toc_bytes.data()), toc_bytes.size());
    XarTocParseState state;
    state.metadata.header = header;
    std::size_t position = 0;
    std::size_t text_start = 0;
    while (position < xml.size()) {
        const auto open = xml.find('<', position);
        if (open == std::string_view::npos) {
            consume_xar_toc_text(xml, text_start, xml.size(), state);
            break;
        }
        consume_xar_toc_text(xml, text_start, open, state);
        const auto close = xml.find('>', open + 1U);
        if (close == std::string_view::npos) {
            throw ArchiveError("XAR TOC contains an unterminated XML tag");
        }
        if (close - open - 1U > kMaxXarXmlTagBytes || ++state.element_count > kMaxXarXmlElements) {
            throw ArchiveError("XAR TOC XML element exceeds FlitzZip metadata limits");
        }
        const auto tag = trim_ascii(xml.substr(open + 1U, close - open - 1U));
        if (tag.empty()) {
            throw ArchiveError("XAR TOC contains an empty XML tag");
        }
        if (tag.front() == '!') {
            throw SecurityError("XAR TOC comments, DTDs, and declarations are not supported");
        }
        if (tag.front() == '?' && in_xar_toc_checksum(state) &&
            state.metadata.header.checksum_algorithm == xar_detail::ChecksumAlgorithm::None) {
            throw ArchiveError("XAR no-checksum TOC declaration must be empty");
        }
        if (tag.front() != '?') {
            const bool closing = tag.front() == '/';
            const bool self_closing = !closing && tag.back() == '/';
            const auto name = xml_tag_name(tag);
            if (closing) {
                close_xar_toc_tag(name, state);
            } else {
                open_xar_toc_tag(tag, name, self_closing, state);
            }
        }
        position = close + 1U;
        text_start = position;
    }
    if (!state.tag_stack.empty() || !state.file_stack.empty()) {
        throw ArchiveError("XAR TOC ended with unclosed XML elements");
    }
    if (!state.saw_xar_root || !state.saw_toc) {
        throw ArchiveError("XAR TOC is missing its xar/toc document structure");
    }
    if (state.metadata.entries.empty()) {
        throw ArchiveError("XAR archive contains no extractable entries");
    }
    validate_xar_toc_paths(state.metadata);
    return std::move(state.metadata);
}

// Purpose: Consume one stored XAR payload range.
// The synchronous checkpoint precedes each bounded read, and the sink borrows each nonempty decoded window.
std::uint64_t process_stored_payload(std::ifstream& input, std::uint64_t start, std::uint64_t size,
                                     const std::function<void(std::span<const unsigned char>)>& sink,
                                     const ProgressCheckpoint& checkpoint) {
    input.clear();
    input.seekg(to_streamoff(start, "payload"), std::ios::beg);
    if (!input) {
        throw ArchiveError("failed to seek XAR stored payload");
    }
    std::array<unsigned char, kXarBufferBytes> buffer{};
    std::uint64_t remaining = size;
    std::uint64_t decoded = 0;
    while (remaining > 0U) {
        invoke_archive_checkpoint(checkpoint);
        const auto to_read = static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(), remaining));
        input.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(to_read));
        if (static_cast<std::size_t>(input.gcount()) != to_read) {
            throw ArchiveError("XAR stored payload is truncated");
        }
        remaining -= to_read;
        decoded = checked_add_u64(decoded, to_read, "stored decoded bytes");
        sink(std::span<const unsigned char>(buffer.data(), to_read));
    }
    return decoded;
}

// Inflate one exact TOC or payload extent through bounded reads and borrowed output windows.
// Call the synchronous checkpoint before each read or inflate step. Decoder state is released on every exit.
std::uint64_t inflate_xar_range(std::ifstream& input, std::uint64_t start, std::uint64_t encoded_size,
                                std::uint64_t expected_size, std::string_view section,
                                const std::function<void(std::span<const unsigned char>)>& sink,
                                const ProgressCheckpoint& checkpoint,
                                xar_detail::ChecksumHasher* encoded_checksum = nullptr) {
    const auto failure = [section](std::string_view reason) {
        return ArchiveError("failed to inflate XAR " + std::string(section) + " (" + std::string(reason) + ")");
    };
    input.clear();
    input.seekg(to_streamoff(start, "zlib stream"), std::ios::beg);
    if (!input) {
        throw failure("seek failed");
    }
    mz_stream stream{};
    if (mz_inflateInit(&stream) != MZ_OK) {
        throw failure("decoder initialization failed");
    }
    struct InflaterCleanup {
        mz_stream& stream;
        ~InflaterCleanup() {
            mz_inflateEnd(&stream);
        }
    } cleanup{stream};
    std::array<unsigned char, kXarBufferBytes> input_buffer{};
    std::array<unsigned char, kXarBufferBytes> output_buffer{};
    std::uint64_t remaining = encoded_size;
    std::uint64_t decoded = 0;
    int status = MZ_OK;
    while (status != MZ_STREAM_END) {
        invoke_archive_checkpoint(checkpoint);
        if (stream.avail_in == 0U && remaining > 0U) {
            const auto to_read = static_cast<std::size_t>(std::min<std::uint64_t>(input_buffer.size(), remaining));
            input.read(reinterpret_cast<char*>(input_buffer.data()), static_cast<std::streamsize>(to_read));
            if (static_cast<std::size_t>(input.gcount()) != to_read) {
                throw failure("compressed input is truncated");
            }
            if (encoded_checksum) {
                encoded_checksum->update(std::span(input_buffer).first(to_read));
            }
            remaining -= to_read;
            stream.next_in = input_buffer.data();
            stream.avail_in = static_cast<unsigned int>(to_read);
        }
        const auto available = stream.avail_in;
        stream.next_out = output_buffer.data();
        stream.avail_out = static_cast<unsigned int>(output_buffer.size());
        status = mz_inflate(&stream, MZ_NO_FLUSH);
        if (status != MZ_OK && status != MZ_STREAM_END) {
            throw failure("decoder rejected the stream");
        }
        if (stream.avail_in > available || stream.avail_out > output_buffer.size()) {
            throw failure("decoder returned an invalid buffer cursor");
        }
        const auto produced = output_buffer.size() - stream.avail_out;
        if (produced == 0U && stream.avail_in == available && status != MZ_STREAM_END) {
            throw failure("decoder made no progress");
        }
        if (produced > 0U) {
            decoded = checked_add_u64(decoded, produced, "zlib decoded bytes");
            if (decoded > expected_size) {
                throw failure("decoded length exceeds the declaration");
            }
            sink(std::span<const unsigned char>(output_buffer.data(), produced));
        }
    }
    if (stream.avail_in != 0U || remaining != 0U || decoded != expected_size) {
        throw failure("compressed or decoded extent does not match the declaration");
    }
    return decoded;
}

std::uint64_t xar_toc_checksum_position(const XarMetadata& metadata, std::uint64_t archive_size) {
    const auto& checksum = metadata.toc_checksum;
    const auto size = xar_detail::checksum_info(metadata.header.checksum_algorithm).size;
    if (!checksum || !checksum->offset || checksum->size != size) {
        throw ArchiveError("XAR TOC checksum extent is missing or invalid");
    }
    const auto start = checked_add_u64(metadata.header.heap_offset, *checksum->offset, "TOC checksum start");
    if (start > archive_size || *checksum->size > archive_size - start) {
        throw ArchiveError("XAR TOC checksum extends beyond archive size");
    }
    return start;
}

void require_xar_toc_checksum(std::ifstream& input, std::uint64_t start, xar_detail::ChecksumAlgorithm algorithm,
                              xar_detail::ChecksumHasher& checksum) {
    input.clear();
    input.seekg(to_streamoff(start, "TOC checksum"), std::ios::beg);
    xar_detail::ChecksumDigest stored{};
    const auto& info = xar_detail::checksum_info(algorithm);
    input.read(reinterpret_cast<char*>(stored.data()), static_cast<std::streamsize>(info.size));
    if (!input || static_cast<std::size_t>(input.gcount()) != info.size) {
        throw ArchiveError("failed to read XAR TOC checksum");
    }
    if (checksum.finish() != stored) {
        throw ArchiveError("XAR TOC " + std::string(info.name) + " checksum mismatch");
    }
}

// Read the pinned source's framed TOC. Only decoded XML is retained after inflation, and parsing starts after finish.
XarMetadata read_xar_metadata(const std::filesystem::path& archive_path, std::uint64_t archive_size,
                              const ProgressCheckpoint& checkpoint) {
    std::ifstream input(archive_path, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open XAR archive: " + path_diagnostic_utf8(archive_path));
    }
    const auto header = read_xar_header(input, archive_size);
    std::optional<xar_detail::ChecksumHasher> checksum;
    if (header.checksum_algorithm != xar_detail::ChecksumAlgorithm::None) {
        checksum.emplace(header.checksum_algorithm);
    }
    std::vector<unsigned char> toc;
    toc.reserve(static_cast<std::size_t>(header.toc_uncompressed_size));
    const auto append_toc = [&](std::span<const unsigned char> bytes) {
        toc.insert(toc.end(), bytes.begin(), bytes.end());
    };
    (void)inflate_xar_range(input, header.header_size, header.toc_compressed_size, header.toc_uncompressed_size, "TOC",
                            append_toc, checkpoint, checksum ? &*checksum : nullptr);
    invoke_archive_checkpoint(checkpoint);
    auto metadata = parse_xar_toc(toc, header);
    std::optional<std::uint64_t> checksum_start;
    if (checksum) {
        checksum_start = xar_toc_checksum_position(metadata, archive_size);
    }
    validate_xar_ranges(metadata, archive_size, checksum_start);
    if (checksum) {
        invoke_archive_checkpoint(checkpoint);
        require_xar_toc_checksum(input, *checksum_start, header.checksum_algorithm, *checksum);
    }
    return metadata;
}

void require_xar_member_checksum(const xar_detail::ChecksumDigest& actual, const XarMemberChecksum& expected,
                                 std::string_view scope, const XarEntry& entry) {
    if (actual != expected.digest) {
        throw ArchiveError("XAR " + std::string(scope) + " payload checksum mismatch: " + entry.path);
    }
}

// Read one XAR file extent and validate any declared payload checksums before
// returning. A caller that writes from the synchronous sink must stage output.
std::uint64_t process_xar_payload(std::ifstream& input, const XarMetadata& metadata, const XarEntry& entry,
                                  const std::function<void(std::span<const unsigned char>)>& sink,
                                  const ProgressCheckpoint& checkpoint = {}) {
    const auto start = checked_add_u64(metadata.header.heap_offset, entry.offset, "payload start");
    const bool stored = entry.encoding == XarEncoding::Stored;
    const auto read = [&](const std::function<void(std::span<const unsigned char>)>& consume,
                          xar_detail::ChecksumHasher* encoded = nullptr) {
        if (stored) {
            return process_stored_payload(input, start, entry.compressed_size, consume, checkpoint);
        }
        return inflate_xar_range(input, start, entry.compressed_size, entry.size, "zlib payload", consume, checkpoint,
                                 encoded);
    };
    if (!entry.checksums) {
        return read(sink);
    }
    const auto& expected = *entry.checksums;
    std::optional<xar_detail::ChecksumHasher> archived;
    std::optional<xar_detail::ChecksumHasher> extracted;
    if (expected.archived.has_value) {
        archived.emplace(expected.archived.algorithm);
    }
    const bool same_stored_checksum = stored && archived && expected.archived.algorithm == expected.extracted.algorithm;
    if (expected.extracted.has_value && !same_stored_checksum) {
        extracted.emplace(expected.extracted.algorithm);
    }
    const auto consume = [&](std::span<const unsigned char> bytes) {
        if (stored && archived) {
            archived->update(bytes);
        }
        if (extracted) {
            extracted->update(bytes);
        }
        sink(bytes);
    };
    const auto decoded = read(consume, archived ? &*archived : nullptr);
    if (archived) {
        const auto actual = archived->finish();
        require_xar_member_checksum(actual, expected.archived, "archived", entry);
        if (same_stored_checksum) {
            require_xar_member_checksum(actual, expected.extracted, "extracted", entry);
        }
    }
    if (extracted) {
        require_xar_member_checksum(extracted->finish(), expected.extracted, "extracted", entry);
    }
    return decoded;
}

// Purpose: Validate every XAR file payload before destination writes start.
// Observe the borrowed checkpoint at entry and payload-window boundaries without publishing output counters.
void validate_xar_payloads(const std::filesystem::path& archive_path, const XarMetadata& metadata,
                           const ProgressCheckpoint& checkpoint) {
    std::ifstream input(archive_path, std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open XAR archive: " + path_diagnostic_utf8(archive_path));
    }
    const auto discard = [](std::span<const unsigned char>) {};
    for (const auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        if (entry.directory) {
            continue;
        }
        const auto decoded = process_xar_payload(input, metadata, entry, discard, checkpoint);
        if (decoded != entry.size) {
            throw ArchiveError("XAR payload size mismatch: " + entry.path);
        }
    }
}

XarMetadata validate_xar_contents(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    auto metadata = read_xar_metadata(source.path(), source.size(), checkpoint);
    validate_xar_payloads(source.path(), metadata, checkpoint);
    invoke_archive_checkpoint(checkpoint);
    return metadata;
}

}  // namespace

ArchiveInventory inspect_xar(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
    auto metadata = read_xar_metadata(source.path(), source.size(), checkpoint);
    ArchiveInventory inventory{
        .archive_bytes = source.size(), .declared_output_bytes = metadata.total_file_bytes, .members = {}, .flzip = {}};
    inventory.members.reserve(metadata.entries.size());
    for (auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        inventory.members.push_back({std::move(entry.path), entry.directory, entry.size});
    }
    return inventory;
}

OperationStats verify_xar(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    const auto metadata = validate_xar_contents(source, checkpoint);
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = metadata.entries.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

OperationStats extract_xar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_xar_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_xar_in_context(const std::filesystem::path& archive_path,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    if (destination.staging && !destination.staging->owns_staging_directory(destination.directory)) {
        throw ArchiveError("XAR restore requires its active extraction staging directory");
    }
    const auto archive_source = pin_source_file(archive_path);
    const auto archive_size = archive_source.size();
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto metadata = validate_xar_contents(archive_source, validation_checkpoint);
    {
        std::vector<ArchiveMaterializationPath> paths;
        paths.reserve(metadata.entries.size());
        for (const auto& entry : metadata.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            paths.push_back({.path = entry.path, .encoding = ArchivePathEncoding::Utf8});
        }
        validate_archive_materialization_paths(paths);
    }

    auto timestamps =
        collect_archive_directory_timestamps(metadata.entries, destination, &XarEntry::path, validation_checkpoint);
    create_verified_directories(destination.directory);
    ProgressState progress;
    progress.start(OperationKind::Extract, metadata.total_file_bytes,
                   static_cast<std::uint64_t>(metadata.entries.size()));
    publish_progress(progress, progress_callback);

    std::ifstream input(archive_source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open XAR archive: " + path_diagnostic_utf8(archive_path));
    }
    for (const auto& entry : metadata.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination.directory, entry.path, ArchivePathEncoding::Utf8);
        if (entry.directory) {
            create_verified_directories(target);
            progress.finish_entry();
            publish_progress(progress, progress_callback);
            continue;
        }
        if (!destination.overwrite && std::filesystem::exists(target)) {
            throw SecurityError("refusing to overwrite existing XAR extraction target: " +
                                path_diagnostic_utf8(target));
        }
        FilePublishTransaction publication(target);
        std::ofstream output(publication.staging_path(), std::ios::binary | std::ios::trunc);
        if (!output) {
            throw ArchiveError("failed to create temporary XAR extraction target: " + path_diagnostic_utf8(target));
        }
        const auto sink = [&](std::span<const unsigned char> bytes) {
            output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (!output) {
                throw ArchiveError("failed to write temporary XAR extraction target: " + path_diagnostic_utf8(target));
            }
            progress.add_bytes(static_cast<std::uint64_t>(bytes.size()));
            publish_progress(progress, progress_callback);
        };
        const auto decoded = process_xar_payload(input, metadata, entry, sink);
        if (decoded != entry.size) {
            throw ArchiveError("XAR payload size mismatch: " + entry.path);
        }
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize temporary XAR extraction target: " + path_diagnostic_utf8(target));
        }
        publish_progress(progress, progress_callback);
        publication.commit(destination.overwrite, entry.modified);
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
    publish_archive_directory_timestamps(destination, std::move(timestamps),
                                         make_archive_progress_checkpoint(progress, progress_callback));

    OperationStats stats;
    stats.input_bytes = archive_size;
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

#include "core/archive_name_encoding.hpp"

#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <cstdint>

#ifdef _WIN32
#include <windows.h>
#endif

namespace flitzzip {
namespace {

#ifdef _WIN32
// Purpose: Convert explicitly selected Windows ANSI metadata without lossy decoding.
// Inputs: Nonempty raw bytes already checked against the archive path limit.
// Outputs: Returns bounded UTF-8 or throws on conversion failure before allocating an oversized result.
std::string decode_windows_name(std::string_view raw) {
    const auto code_page = GetACP();
    const auto count =
        MultiByteToWideChar(code_page, MB_ERR_INVALID_CHARS, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    if (count <= 0) {
        throw ArchiveError("cannot decode archive member name using Windows ANSI");
    }
    std::wstring wide(static_cast<std::size_t>(count), L'\0');
    if (MultiByteToWideChar(code_page, MB_ERR_INVALID_CHARS, raw.data(), static_cast<int>(raw.size()), wide.data(),
                            count) != count) {
        throw ArchiveError("cannot decode archive member name using Windows ANSI");
    }
    const auto bytes =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), count, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0 || static_cast<std::uint32_t>(bytes) > kMaxArchivePathBytes) {
        throw ArchiveError("decoded archive member name is invalid or exceeds path limits");
    }
    std::string decoded(static_cast<std::size_t>(bytes), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), count, decoded.data(), bytes, nullptr,
                            nullptr) != bytes) {
        throw ArchiveError("cannot encode archive member name as UTF-8");
    }
    return decoded;
}
#endif

}  // namespace

// Purpose: Keep CLI encoding selection aligned with the shared product options.
// Inputs: A stable encoding key from command-line arguments.
// Outputs: Returns a validated encoding or throws for unknown or unavailable choices.
ArchivePathEncoding parse_archive_name_encoding(std::string_view token) {
    for (const auto& choice : kArchiveNameEncodingChoices) {
        if (choice.key == token) {
            validate_archive_name_encoding(choice.encoding);
            return choice.encoding;
        }
    }
    throw ArchiveError("--name-encoding must be utf8 or system");
}

// Purpose: Validate archive-name encoding independently of archive contents.
// Inputs: A caller-selected enum, including potentially invalid values.
// Outputs: Returns for supported modes or throws before any extraction side effects.
void validate_archive_name_encoding(ArchivePathEncoding encoding) {
    if (encoding == ArchivePathEncoding::Utf8) {
        return;
    }
#ifdef _WIN32
    if (encoding == ArchivePathEncoding::HostCodePage) {
        return;
    }
#endif
    throw ArchiveError("unsupported archive member name encoding");
}

// Purpose: Normalize explicitly encoded archive metadata before path validation.
// Inputs: Raw member name bytes and the caller-selected encoding.
// Outputs: Returns bounded strict UTF-8, never guessing another encoding on failure.
std::string decode_archive_name(std::string_view raw, ArchivePathEncoding encoding) {
    validate_archive_name_encoding(encoding);
    if (raw.empty() || raw.size() > kMaxArchivePathBytes || raw.find('\0') != std::string_view::npos) {
        throw ArchiveError("archive member name is empty, contains NUL, or exceeds path limits");
    }
    if (encoding == ArchivePathEncoding::Utf8) {
        validate_utf8_name(raw);
        return std::string(raw);
    }
#ifdef _WIN32
    return decode_windows_name(raw);
#else
    throw ArchiveError("Windows ANSI archive names are unsupported on this platform");
#endif
}

}  // namespace flitzzip

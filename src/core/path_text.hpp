#pragma once

#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace flitzzip {

namespace diagnostic_detail {

constexpr std::size_t kMaxPathDiagnosticInputBytes = 128U * 1024U;
constexpr std::size_t kMaxTerminalDiagnosticInputBytes = 1024U * 1024U;

inline bool is_ascii_hex(char ch) noexcept {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
}

// Escape the single-byte C0 and DEL controls, not UTF-8 continuation bytes. Reject over-budget
// input as a whole; slicing at an arbitrary byte could produce a broken multibyte character.
inline std::string escape_ascii_controls(std::string_view text, std::size_t input_limit, bool escape_literal_marker) {
    if (text.size() > input_limit) {
        return "[over-budget diagnostic text omitted]";
    }
    constexpr char digits[] = "0123456789ABCDEF";
    std::string result;
    result.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<unsigned char>(text[i]);
        const bool marker = escape_literal_marker && text.size() - i >= 4U && text[i] == '\\' && text[i + 1U] == 'x' &&
                            is_ascii_hex(text[i + 2U]) && is_ascii_hex(text[i + 3U]);
        if (byte < 0x20U || byte == 0x7FU || marker) {
            result += "\\x";
            result.push_back(digits[byte >> 4U]);
            result.push_back(digits[byte & 0x0FU]);
        } else {
            result.push_back(text[i]);
        }
    }
    return result;
}

}  // namespace diagnostic_detail

// Purpose: Render an untrusted path field for a diagnostic, not for filesystem interpretation.
// Inputs: The complete path bytes. Recognized literal \xHH escape markers must not look like escaped input controls.
// Outputs: Printable text and non-ASCII bytes remain unchanged except literal markers; ASCII C0 and DEL become \xHH.
// A literal marker's backslash becomes \x5C. Input is bounded; no path acceptance or Unicode decoding is performed.
inline std::string render_untrusted_path_diagnostic(std::string_view text) {
    return diagnostic_detail::escape_ascii_controls(text, diagnostic_detail::kMaxPathDiagnosticInputBytes, true);
}

// Purpose: Protect the human-facing terminal exception line from raw ASCII controls.
// Inputs: Exception text may already contain an escaped path field or an arbitrary diagnostic.
// Outputs: Escapes remaining ASCII C0 and DEL only; never escapes an existing marker a second time.
// This is a presentation boundary, not a reversible encoding of an arbitrary exception message.
inline std::string render_terminal_exception_diagnostic(std::string_view text) {
    return diagnostic_detail::escape_ascii_controls(text, diagnostic_detail::kMaxTerminalDiagnosticInputBytes, false);
}

// Purpose: Represent a native filesystem path as UTF-8 diagnostic text without the host ANSI code page.
// Inputs: `path` is a native path; this conversion neither validates nor changes its filesystem meaning.
// Outputs: Returns UTF-8 text with native separators; may throw for invalid native encoding or allocation failure.
inline std::string path_diagnostic_utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

#ifdef _WIN32
// Purpose: Recover the ordinary drive/UNC representation when walking Windows parent components.
// Inputs: `path` may carry an extended filesystem prefix generated at an I/O boundary.
// Outputs: Removes only recognized drive/UNC prefixes; does not resolve links or validate archive metadata.
inline std::filesystem::path windows_regular_path(const std::filesystem::path& path) {
    const auto& text = path.native();
    if (text.starts_with(L"\\\\?\\UNC\\"))
        return std::filesystem::path(L"\\\\" + text.substr(8));
    if (text.starts_with(L"\\\\?\\") && text.size() >= 7 && text[5] == L':' && text[6] == L'\\')
        return std::filesystem::path(text.substr(4));
    return path;
}

// Purpose: Adapt filesystem paths for Win32 I/O without depending on machine-wide long-path opt-in.
// Inputs: `path` is a filesystem path, not unvalidated archive metadata or a device namespace.
// Outputs: Returns an absolute normalized extended-length drive/UNC path; rejects device or oversized paths.
// This is a representation conversion, not a containment or reparse-point validation.
inline std::wstring windows_api_path(const std::filesystem::path& path) {
    if (path.native().size() >= 32767U || path.native().find(L'\0') != std::wstring::npos)
        throw std::invalid_argument("filesystem path exceeds Windows representation limits");
    auto absolute = std::filesystem::absolute(windows_regular_path(path)).lexically_normal();
    const auto text = absolute.make_preferred().native();
    std::wstring result;
    if (text.starts_with(L"\\\\?\\") || text.starts_with(L"\\\\.\\")) {
        throw std::invalid_argument("device paths are not filesystem publication paths");
    } else if (text.starts_with(L"\\\\")) {
        result = L"\\\\?\\UNC\\" + text.substr(2);
    } else if (text.size() >= 3 && text[1] == L':' && text[2] == L'\\') {
        result = L"\\\\?\\" + text;
    } else {
        throw std::invalid_argument("filesystem path requires a drive or UNC root");
    }
    if (result.size() >= 32767U || result.find(L'\0') != std::wstring::npos)
        throw std::invalid_argument("filesystem path exceeds Windows representation limits");
    return result;
}
#endif

}  // namespace flitzzip

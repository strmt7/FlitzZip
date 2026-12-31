#include "core/path_safety.hpp"
#include "core/path_text.hpp"

#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <span>
#include <cwctype>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace flitzzip {
namespace {

// Purpose: Detect Windows-reserved device names in archive path components.
// Inputs: `name` is a single path component and may include an extension.
// Outputs: Returns true for a conservatively reserved DOS-device basename, without rewriting the component.
bool is_windows_reserved_name(std::string_view name) {
    auto base = name.substr(0, name.find('.'));
    while (!base.empty() && base.back() == ' ') {
        base.remove_suffix(1U);
    }
    std::array<char, 7> uppercase{};
    if (base.size() < 3U || base.size() > uppercase.size()) {
        return false;
    }
    std::transform(base.begin(), base.end(), uppercase.begin(),
                   [](char ch) { return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - 'a' + 'A') : ch; });
    const std::string_view folded(uppercase.data(), base.size());
    static constexpr std::array reserved = {
        "CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
        "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
    };
    if (folded == "CONIN$" || folded == "CONOUT$" ||
        std::find(reserved.begin(), reserved.end(), folded) != reserved.end()) {
        return true;
    }
    static constexpr std::array<std::string_view, 3> superscript_digits = {"\xC2\xB9", "\xC2\xB2", "\xC2\xB3"};
    if (!folded.starts_with("COM") && !folded.starts_with("LPT")) {
        return false;
    }
    const auto suffix = folded.substr(3);
    return std::find(superscript_digits.begin(), superscript_digits.end(), suffix) != superscript_digits.end();
}

// Purpose: Detect drive-rooted paths such as `C:`.
// Inputs: `path` is an untrusted archive path string.
// Outputs: Returns true when the string begins with an ASCII drive prefix.
bool has_drive_prefix(const std::string& path) {
    return path.size() >= 2 && std::isalpha(static_cast<unsigned char>(path[0])) != 0 && path[1] == ':';
}

// Purpose: Detect Win32-disallowed control characters in one archive path component.
// Inputs: `component` is an untrusted path component after separator splitting.
// Outputs: Returns true when any byte is below ASCII space, including embedded NUL.
bool contains_windows_control_character(std::string_view component) {
    return std::ranges::any_of(component, [](unsigned char ch) { return ch < 0x20U; });
}

// Purpose: Verify that a normalized child path remains under a normalized root.
// Inputs: `child` and `root` are filesystem paths after normalization.
// Outputs: Returns true when `root` is a path-component prefix of `child`.
bool starts_with_path(const std::filesystem::path& child, const std::filesystem::path& root) {
    auto child_it = child.begin();
    auto root_it = root.begin();
    for (; root_it != root.end(); ++root_it, ++child_it) {
        if (child_it == child.end() || *child_it != *root_it) {
            return false;
        }
    }
    return true;
}

// Purpose: Ensure the existing filesystem parent chain for an output path still resolves below the destination root.
// Inputs: `target` is the joined archive output path and `root` is the canonical extraction root.
// Outputs: Throws `SecurityError` when an existing parent component escapes through a reparse point or mount point.
void validate_existing_parent_containment(const std::filesystem::path& target, const std::filesystem::path& root) {
    std::error_code ec;
    const auto parent = std::filesystem::weakly_canonical(target.parent_path(), ec);
    if (ec) {
        throw SecurityError("archive entry parent path cannot be canonicalized: " + ec.message());
    }
    if (!starts_with_path(parent, root)) {
        throw SecurityError("archive entry parent resolves outside destination root: " +
                            render_untrusted_path_diagnostic(path_diagnostic_utf8(target)));
    }
}

#ifdef _WIN32
// Purpose: Recognize the same reserved DOS base names after conversion to the native Windows path encoding.
// Inputs: A single complete UTF-16 path component. Outputs: True only for reserved names, with optional extension.
bool is_windows_reserved_native_name(std::wstring_view name) {
    auto base = name.substr(0, name.find(L'.'));
    while (!base.empty() && base.back() == L' ') {
        base.remove_suffix(1U);
    }
    if (base.size() < 3U || base.size() > 7U) {
        return false;
    }
    std::array<wchar_t, 7> uppercase{};
    std::transform(base.begin(), base.end(), uppercase.begin(),
                   [](wchar_t ch) { return ch >= L'a' && ch <= L'z' ? static_cast<wchar_t>(ch - L'a' + L'A') : ch; });
    const std::wstring_view folded(uppercase.data(), base.size());
    if (folded == L"CON" || folded == L"PRN" || folded == L"AUX" || folded == L"NUL" || folded == L"CONIN$" ||
        folded == L"CONOUT$") {
        return true;
    }
    if (folded.size() != 4U || (!folded.starts_with(L"COM") && !folded.starts_with(L"LPT"))) {
        return false;
    }
    const auto suffix = folded[3];
    return (suffix >= L'1' && suffix <= L'9') || suffix == L'\u00b9' || suffix == L'\u00b2' || suffix == L'\u00b3';
}

// Purpose: Recheck reserved components after host code-page decoding, before collision or destination use.
// Inputs: The already byte-validated relative path in native representation. Outputs: Throws on a reserved name.
void validate_native_reserved_components(const std::filesystem::path& relative) {
    for (const auto& component : relative) {
        if (is_windows_reserved_native_name(component.native())) {
            throw SecurityError("archive entry component uses a reserved Windows name: " +
                                render_untrusted_path_diagnostic(path_diagnostic_utf8(component)));
        }
    }
}

using ArchiveCollisionKey = std::wstring;
#else
using ArchiveCollisionKey = std::string;
#endif
using ArchiveCollisionView = std::basic_string_view<ArchiveCollisionKey::value_type>;

struct NormalizedArchivePath {
    ArchiveCollisionKey key;
    std::string_view original_path;
    bool directory = false;
};

// Purpose: Normalize an archive entry path into the key used for archive-wide collision checks.
// Inputs: `path` is untrusted archive metadata and `encoding` matches its later filesystem join.
// Outputs: Returns a normalized key in the host representation used for path comparisons.
ArchiveCollisionKey normalize_archive_collision_key(const std::string& path, ArchivePathEncoding encoding) {
    auto key = normalize_archive_path_key(path);
#ifdef _WIN32
    if (encoding == ArchivePathEncoding::Utf8 &&
        std::ranges::all_of(key, [](unsigned char ch) { return ch < 0x80U; })) {
        return std::wstring(key.begin(), key.end());
    }
    const auto relative = encoding == ArchivePathEncoding::Utf8
                              ? std::filesystem::path(std::u8string(key.begin(), key.end()))
                              : std::filesystem::path(key);
    validate_native_reserved_components(relative);
    return relative.native();
#else
    static_cast<void>(encoding);
    return key;
#endif
}

// Purpose: Compare normalized archive paths using the destination platform's case policy.
// Inputs: `left` and `right` are normalized keys in host path encoding.
// Outputs: Returns negative, zero, or positive ordering; throws if Windows cannot compare them.
int compare_archive_collision_keys(ArchiveCollisionView left, ArchiveCollisionView right) {
#ifdef _WIN32
    const auto result = CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(),
                                             static_cast<int>(right.size()), TRUE);
    if (result == 0) {
        throw SecurityError("archive paths cannot be compared safely on Windows");
    }
    return result - CSTR_EQUAL;
#else
    return left.compare(right);
#endif
}

// Purpose: Detect whether one normalized archive path is below another normalized archive path.
// Inputs: `child` and `parent` are slash-separated normalized archive path keys.
// Outputs: Returns true only for strict descendants such as `dir/file` under `dir`.
bool is_archive_path_descendant(const ArchiveCollisionKey& child, const ArchiveCollisionKey& parent) {
    return child.size() > parent.size() && child[parent.size()] == '/' &&
           compare_archive_collision_keys(ArchiveCollisionView(child).substr(0, parent.size()), parent) == 0;
}

// Purpose: Compare materialization-only ASCII-leading-space aliases without changing accepted archive names.
// Inputs: A normalized host path key, whose components have already passed logical path checks.
// Outputs: Component views and shadow views valid only for comparison; unsafe trimmed device/dot forms throw.
struct MaterializationComponentCursor {
    ArchiveCollisionView remaining;

    bool done() const {
        return remaining.empty();
    }

    ArchiveCollisionView next() {
#ifdef _WIN32
        constexpr ArchiveCollisionView separators = L"/\\";
#else
        constexpr ArchiveCollisionView separators = "/";
#endif
        const auto separator = remaining.find_first_of(separators);
        const auto component = remaining.substr(0, separator);
        if (separator == ArchiveCollisionView::npos) {
            remaining = {};
        } else {
            remaining.remove_prefix(separator + 1U);
        }
        if (component.empty()) {
            throw SecurityError("archive materialization path contains an empty normalized component");
        }
        return component;
    }
};

ArchiveCollisionView materialization_shadow_component(ArchiveCollisionView component) {
    const auto first = component.find_first_not_of(static_cast<ArchiveCollisionKey::value_type>(' '));
    if (first == ArchiveCollisionView::npos) {
        throw SecurityError("archive materialization component has an empty Windows alias");
    }
    const auto shadow = component.substr(first);
    if (first == 0U) {
        return shadow;
    }
    const auto dot = static_cast<ArchiveCollisionKey::value_type>('.');
    if ((shadow.size() == 1U && shadow[0] == dot) || (shadow.size() == 2U && shadow[0] == dot && shadow[1] == dot)) {
        throw SecurityError("archive materialization component has an unsafe Windows alias");
    }
#ifdef _WIN32
    if (is_windows_reserved_native_name(shadow)) {
#else
    if (is_windows_reserved_name(shadow)) {
#endif
        throw SecurityError("archive materialization component has a reserved Windows alias");
    }
    return shadow;
}

bool validate_materialization_components(ArchiveCollisionView key) {
    MaterializationComponentCursor cursor{key};
    bool has_leading_space = false;
    while (!cursor.done()) {
        const auto component = cursor.next();
        if (materialization_shadow_component(component).size() != component.size()) {
            has_leading_space = true;
        }
    }
    return has_leading_space;
}

// Component-wise ordering makes every common shadow prefix contiguous, including implicit directories.
// A whole-path lexical ordering alone could interleave punctuation siblings with a directory prefix.
int compare_materialization_paths(ArchiveCollisionView lhs, ArchiveCollisionView rhs) {
    MaterializationComponentCursor left{lhs}, right{rhs};
    while (!left.done() && !right.done()) {
        const auto comparison = compare_archive_collision_keys(materialization_shadow_component(left.next()),
                                                               materialization_shadow_component(right.next()));
        if (comparison != 0) {
            return comparison;
        }
    }
    if (!left.done()) {
        return 1;
    }
    return right.done() ? 0 : -1;
}

bool has_materialization_alias_prefix(ArchiveCollisionView lhs, ArchiveCollisionView rhs) {
    MaterializationComponentCursor left{lhs}, right{rhs};
    while (!left.done() && !right.done()) {
        const auto a = left.next();
        const auto b = right.next();
        if (compare_archive_collision_keys(materialization_shadow_component(a), materialization_shadow_component(b)) !=
            0) {
            return false;
        }
        if (compare_archive_collision_keys(a, b) != 0) {
            return true;
        }
    }
    return false;
}

}  // namespace

PathObject inspect_path_object(const std::filesystem::path& path) {
#ifdef _WIN32
    const auto attributes = GetFileAttributesW(windows_api_path(path).c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const auto error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            return PathObject::Missing;
        }
        throw ArchiveError(
            "cannot inspect destination path: " + render_untrusted_path_diagnostic(path_diagnostic_utf8(path)) +
            " (Windows error " + std::to_string(error) + ")");
    }
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
        return PathObject::ReparsePoint;
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) {
        return PathObject::Directory;
    }
    return PathObject::File;
#else
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory || status.type() == std::filesystem::file_type::not_found) {
        return PathObject::Missing;
    }
    if (error) {
        throw ArchiveError("cannot inspect destination path: " +
                           render_untrusted_path_diagnostic(path_diagnostic_utf8(path)) + ": " + error.message());
    }
    if (std::filesystem::is_symlink(status)) {
        return PathObject::ReparsePoint;
    }
    if (std::filesystem::is_directory(status)) {
        return PathObject::Directory;
    }
    return std::filesystem::is_regular_file(status) ? PathObject::File : PathObject::Other;
#endif
}

void validate_utf8_name(std::string_view text) {
    for (std::size_t offset = 0; offset < text.size();) {
        const auto first = static_cast<unsigned char>(text[offset++]);
        if (first < 0x80U) {
            continue;
        }
        const unsigned length = first >= 0xc2U && first <= 0xdfU   ? 2U
                                : first >= 0xe0U && first <= 0xefU ? 3U
                                : first >= 0xf0U && first <= 0xf4U ? 4U
                                                                   : 0U;
        if (length == 0U || text.size() - offset < length - 1U) {
            throw ArchiveError("archive member name is not valid UTF-8");
        }
        std::uint32_t scalar = first & (0x7fU >> length);
        for (unsigned index = 1; index < length; ++index) {
            const auto next = static_cast<unsigned char>(text[offset++]);
            if ((next & 0xc0U) != 0x80U) {
                throw ArchiveError("archive member name is not valid UTF-8");
            }
            scalar = (scalar << 6U) | (next & 0x3fU);
        }
        const std::uint32_t minimum = length == 2U ? 0x80U : length == 3U ? 0x800U : 0x10000U;
        if (scalar < minimum || scalar > 0x10ffffU || (scalar >= 0xd800U && scalar <= 0xdfffU)) {
            throw ArchiveError("archive member name is not valid UTF-8");
        }
    }
}

// Purpose: Resolve one untrusted archive path below a destination root without following escaping parent reparses.
// Inputs: `destination_root` is the extraction root, including ordinary Windows path aliases;
// `archive_path` uses the explicitly selected metadata encoding.
// Outputs: Returns the validated target path or throws `SecurityError`/`ArchiveError` when containment cannot be
// proven.
std::filesystem::path safe_join_archive_path(const std::filesystem::path& destination_root,
                                             const std::string& archive_path, ArchivePathEncoding encoding) {
    const auto normalized_archive_path = normalize_archive_path_key(archive_path);
    std::error_code ec;
#ifdef _WIN32
    // Normalize the Win32 representation before filesystem resolution. A long extended path ending in "."
    // otherwise takes the library's partial-resolution path and retains an empty trailing component.
    const auto root = std::filesystem::weakly_canonical(std::filesystem::path(windows_api_path(destination_root)), ec);
#else
    const auto root = std::filesystem::weakly_canonical(destination_root, ec);
#endif
    if (ec) {
        throw SecurityError("destination root cannot be canonicalized: " + ec.message());
    }
    const auto relative =
        encoding == ArchivePathEncoding::Utf8
            ? std::filesystem::path(std::u8string(normalized_archive_path.begin(), normalized_archive_path.end()))
            : std::filesystem::path(normalized_archive_path);
#ifdef _WIN32
    validate_native_reserved_components(relative);
#endif
    static_cast<void>(validate_materialization_components(relative.native()));
    const auto target = (root / relative).lexically_normal();
    if (!starts_with_path(target, root)) {
        throw SecurityError("archive entry resolves outside destination root: " +
                            render_untrusted_path_diagnostic(archive_path));
    }
    validate_existing_parent_containment(target, root);
    return target;
}

// Purpose: Normalize an untrusted archive entry path into FlitzZip's slash-separated safe key.
// Inputs: `archive_path` is attacker-controlled archive metadata.
// Outputs: Returns a safe relative key, or throws `SecurityError` for traversal, absolute, reserved, or invalid forms.
std::string normalize_archive_path_key(const std::string& archive_path) {
    if (archive_path.empty()) {
        throw SecurityError("archive entry path is empty");
    }
    if (archive_path.size() > kMaxArchivePathBytes) {
        throw SecurityError("archive entry path exceeds FlitzZip path length limit");
    }
    if (archive_path.starts_with('/') || archive_path.starts_with('\\') || archive_path.starts_with("//") ||
        archive_path.starts_with("\\\\") || has_drive_prefix(archive_path)) {
        throw SecurityError("archive entry uses an absolute or drive-rooted path: " +
                            render_untrusted_path_diagnostic(archive_path));
    }

    std::string normalized;
    std::uint32_t component_count = 0;
    const auto append_component = [&](std::string_view component) {
        if (component.empty() || component == ".") {
            return;
        }
        if (component == "..") {
            throw SecurityError("archive entry attempts path traversal: " +
                                render_untrusted_path_diagnostic(archive_path));
        }
        if (component.size() > kMaxArchivePathComponentBytes) {
            throw SecurityError("archive entry component exceeds FlitzZip path length limit");
        }
        if (component_count >= kMaxArchivePathComponents) {
            throw SecurityError("archive entry path exceeds FlitzZip component-depth limit");
        }
        if (contains_windows_control_character(component)) {
            throw SecurityError("archive entry component contains a Windows control character");
        }
        if (component.back() == ' ' || component.back() == '.') {
            throw SecurityError("archive entry component has unsafe trailing characters: " +
                                render_untrusted_path_diagnostic(component));
        }
        if (component.find_first_of("<>:\"|?*") != std::string_view::npos) {
            throw SecurityError("archive entry component contains Windows-invalid characters: " +
                                render_untrusted_path_diagnostic(component));
        }
        if (is_windows_reserved_name(component)) {
            throw SecurityError("archive entry component uses a reserved Windows name: " +
                                render_untrusted_path_diagnostic(component));
        }
        if (!normalized.empty()) {
            normalized.push_back('/');
        }
        normalized.append(component);
        ++component_count;
    };

    std::string_view remaining(archive_path);
    while (!remaining.empty()) {
        const auto separator = remaining.find_first_of("/\\");
        append_component(remaining.substr(0, separator));
        if (separator == std::string_view::npos) {
            break;
        }
        remaining.remove_prefix(separator + 1U);
    }

    if (normalized.empty()) {
        throw SecurityError("archive entry path normalizes to empty");
    }
    return normalized;
}

// Purpose: Validate archive-wide normalized path uniqueness and file/directory conflicts.
// Inputs: `entries` contains every archive path and whether it represents a directory.
// Outputs: Returns normally for a safe set or throws `SecurityError` for duplicate/conflicting entries.
namespace {

template <typename Entry, typename GetPath>
void validate_archive_path_set_impl(std::span<const Entry> entries, GetPath get_path) {
    std::vector<NormalizedArchivePath> paths;
    paths.reserve(entries.size());
    for (const auto& entry : entries) {
        const std::string& original_path = get_path(entry);
        paths.push_back(NormalizedArchivePath{
            .key = normalize_archive_collision_key(original_path, entry.encoding),
            .original_path = original_path,
            .directory = entry.directory,
        });
    }
    const auto path_order = [](const NormalizedArchivePath& lhs, const NormalizedArchivePath& rhs) {
        return compare_archive_collision_keys(lhs.key, rhs.key) < 0;
    };
    if (!std::is_sorted(paths.begin(), paths.end(), path_order)) {
        std::sort(paths.begin(), paths.end(), path_order);
    }
    for (std::size_t i = 0; i < paths.size(); ++i) {
        const auto& path = paths[i];
        if (i > 0 && compare_archive_collision_keys(paths[i - 1].key, path.key) == 0) {
            throw SecurityError("archive contains duplicate entry path: " +
                                render_untrusted_path_diagnostic(path.original_path));
        }
        if (path.directory || i + 1U == paths.size()) {
            continue;
        }
        const auto next = paths.begin() + static_cast<std::ptrdiff_t>(i + 1U);
        // All potential descendants lie in the contiguous ordinal prefix range.
        if (next->key.size() <= path.key.size() ||
            compare_archive_collision_keys(ArchiveCollisionView(next->key).substr(0, path.key.size()), path.key) != 0) {
            continue;
        }
        // Punctuation siblings can sort between a file and its first descendant.
        auto prefix = path.key;
        prefix.push_back('/');
        const auto child = std::lower_bound(next, paths.end(), prefix,
                                            [](const NormalizedArchivePath& candidate, const ArchiveCollisionKey& key) {
                                                return compare_archive_collision_keys(candidate.key, key) < 0;
                                            });
        if (child != paths.end() && is_archive_path_descendant(child->key, path.key)) {
            throw SecurityError("archive file entry conflicts with child entry: " +
                                render_untrusted_path_diagnostic(path.original_path));
        }
    }
}

}  // namespace

void validate_archive_path_set(std::span<const ArchivePathValidationEntry> entries) {
    validate_archive_path_set_impl(
        entries, [](const ArchivePathValidationEntry& entry) -> const std::string& { return entry.path; });
}

void validate_borrowed_archive_path_set(std::span<const BorrowedArchivePathValidationEntry> entries) {
    validate_archive_path_set_impl(entries, [](const BorrowedArchivePathValidationEntry& entry) -> const std::string& {
        return entry.path.get();
    });
}

// Purpose: Reject ambiguous Windows leading-space aliases only among selected materialization paths.
// Inputs: A bounded, already logically validated selected roster in its declared archive encodings.
// Outputs: Returns normally without rewriting names, or throws before any selected member output.
void validate_archive_materialization_paths(std::span<const ArchiveMaterializationPath> entries) {
    if (entries.size() > kMaxArchiveEntries) {
        throw SecurityError("archive materialization path count exceeds FlitzZip resource limits");
    }
    std::vector<NormalizedArchivePath> paths;
    paths.reserve(entries.size());
    std::uint64_t path_bytes = 0;
    bool has_leading_space = false;
    for (const auto& entry : entries) {
        if (entry.path.size() > kMaxArchivePathMetadataBytes - path_bytes) {
            throw SecurityError("archive materialization path metadata exceeds FlitzZip resource limits");
        }
        path_bytes += entry.path.size();
        auto key = normalize_archive_collision_key(std::string(entry.path), entry.encoding);
        if (validate_materialization_components(key)) {
            has_leading_space = true;
        }
        paths.push_back({.key = std::move(key), .original_path = entry.path});
    }
    if (!has_leading_space) {
        return;
    }
    const auto order = [](const NormalizedArchivePath& lhs, const NormalizedArchivePath& rhs) {
        return compare_materialization_paths(lhs.key, rhs.key) < 0;
    };
    if (!std::is_sorted(paths.begin(), paths.end(), order)) {
        std::sort(paths.begin(), paths.end(), order);
    }
    for (std::size_t i = 1U; i < paths.size(); ++i) {
        if (has_materialization_alias_prefix(paths[i - 1U].key, paths[i].key)) {
            throw SecurityError("archive materialization contains ambiguous Windows leading-space aliases: " +
                                render_untrusted_path_diagnostic(paths[i].original_path));
        }
    }
}

// Purpose: Convert a source-relative filesystem path to a validated UTF-8 archive key.
// Inputs: relative_path is caller-owned; empty/dot segments are ignored and traversal is forbidden.
// Outputs: Returns a normalized slash-separated key; empty, unsafe or over-budget paths throw SecurityError.
std::string normalize_entry_name(const std::filesystem::path& relative_path) {
    std::string out;
    for (const auto& part : relative_path) {
        const auto piece = part.generic_u8string();
        if (piece.empty() || piece == u8".") {
            continue;
        }
        if (piece == u8"..") {
            throw SecurityError("source relative path contains traversal");
        }
        if (!out.empty()) {
            out.push_back('/');
        }
        out.append(reinterpret_cast<const char*>(piece.data()), piece.size());
    }
    if (out.empty()) {
        throw SecurityError("source relative path is empty");
    }
    return normalize_archive_path_key(out);
}

}  // namespace flitzzip

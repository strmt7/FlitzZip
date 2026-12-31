#include "core/file_publish.hpp"

#include "core/file_manifest.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
#include "core/windows_directory.hpp"
#endif

namespace flitzzip {

namespace {
constexpr std::int64_t kUnixEpochInWindowsSeconds = 11644473600LL;
constexpr auto kArchiveTicksPerSecond = ArchiveTimestamp::duration::period::den;
constexpr auto kNanosecondsPerArchiveTick = std::nano::den / kArchiveTicksPerSecond;
constexpr auto kWindowsEpochTicks = kUnixEpochInWindowsSeconds * kArchiveTicksPerSecond;

// Purpose: Read a source modification time from its manifest identity or filesystem metadata.
// Inputs: `entry` names an admitted source. Windows regular files already carry their pinned identity timestamp.
// Outputs: Returns the representable UTC time or no value. Throws when a required metadata query fails.
std::optional<ArchiveTimestamp> archive_source_timestamp(const ManifestEntry& entry) {
#ifdef _WIN32
    auto ticks = static_cast<std::uint64_t>(entry.identity.last_write_time);
    if (entry.directory) {
        WIN32_FILE_ATTRIBUTE_DATA metadata{};
        const auto path = windows_api_path(entry.source_path);
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &metadata)) {
            throw ArchiveError("cannot read source modification time: " + entry.archive_path);
        }
        const auto& time = metadata.ftLastWriteTime;
        ticks = static_cast<std::uint64_t>(time.dwHighDateTime) << 32U | time.dwLowDateTime;
    }
    return archive_timestamp_from_windows_ticks(ticks);
#else
    std::error_code error;
    const auto time = std::filesystem::last_write_time(entry.source_path, error);
    if (error) {
        throw ArchiveError("cannot read source modification time: " + entry.archive_path);
    }
    return std::chrono::time_point_cast<ArchiveTimestamp::duration>(std::chrono::file_clock::to_sys(time));
#endif
}
}  // namespace

std::optional<ArchiveTimestamp> archive_timestamp_from_windows_ticks(std::uint64_t ticks) noexcept {
    if (ticks == 0 || ticks > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return std::nullopt;
    }
    return ArchiveTimestamp{ArchiveTimestamp::duration{static_cast<std::int64_t>(ticks) - kWindowsEpochTicks}};
}

std::optional<ArchiveTimestamp> archive_timestamp_from_posix(std::int64_t seconds, std::int32_t nanoseconds) noexcept {
    constexpr auto latest =
        std::numeric_limits<std::int64_t>::max() / kArchiveTicksPerSecond - kUnixEpochInWindowsSeconds;
    if (seconds < -kUnixEpochInWindowsSeconds || seconds > latest || nanoseconds < 0 || nanoseconds >= std::nano::den) {
        return std::nullopt;
    }
    const auto ticks = static_cast<std::uint64_t>(seconds + kUnixEpochInWindowsSeconds) * kArchiveTicksPerSecond;
    return archive_timestamp_from_windows_ticks(ticks +
                                                static_cast<std::uint64_t>(nanoseconds / kNanosecondsPerArchiveTick));
}

std::optional<ArchiveTimestamp> archive_timestamp_from_local_dos(std::uint16_t date, std::uint16_t time) {
    using namespace std::chrono;
    const auto calendar = year{1980 + (date >> 9U)} / month{(date >> 5U) & 15U} / day{date & 31U};
    const auto hour = time >> 11U;
    const auto minute = (time >> 5U) & 63U;
    const auto second = (time & 31U) * 2U;
    if (!calendar.ok() || hour > 23 || minute > 59 || second > 59) {
        return std::nullopt;
    }
    std::tm local{};
    local.tm_year = static_cast<int>(calendar.year()) - 1900;
    local.tm_mon = static_cast<int>(static_cast<unsigned>(calendar.month())) - 1;
    local.tm_mday = static_cast<int>(static_cast<unsigned>(calendar.day()));
    local.tm_hour = hour;
    local.tm_min = static_cast<int>(minute);
    local.tm_sec = static_cast<int>(second);
    local.tm_isdst = -1;
    const auto seconds = std::mktime(&local);
    return seconds == -1 ? std::nullopt : archive_timestamp_from_posix(seconds, 0);
}

std::vector<std::optional<ArchiveTimestamp>>
collect_archive_source_timestamps(const Manifest& manifest, const std::function<void()>& checkpoint) {
    std::vector<std::optional<ArchiveTimestamp>> times;
    times.reserve(manifest.entries.size());
    for (const auto& entry : manifest.entries) {
        if (checkpoint) {
            checkpoint();
        }
        times.push_back(archive_source_timestamp(entry));
    }
    return times;
}

class FilePublishReservationState {
  public:
    std::filesystem::path target;
    std::filesystem::path directory;
    std::filesystem::path file;
    bool active = true;

#ifdef _WIN32
    std::vector<HANDLE> directory_handles;
    HANDLE temporary_directory_handle = INVALID_HANDLE_VALUE;

    // Purpose: Return the pinned final parent directory handle.
    // Inputs: None; `directory_handles` must contain the reserved target parent chain.
    // Outputs: Returns the final parent handle or throws for an invalid reservation.
    HANDLE parent_handle() const {
        if (directory_handles.empty()) {
            throw ArchiveError("publication reservation has no pinned parent directory");
        }
        return directory_handles.back();
    }

    // Purpose: Release the private staging directory lock before cleanup.
    // Inputs: None.
    // Outputs: Closes the staging handle once and leaves parent-chain locks active.
    void release_temporary_directory() noexcept {
        if (temporary_directory_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(temporary_directory_handle);
            temporary_directory_handle = INVALID_HANDLE_VALUE;
        }
    }
#endif

    // Purpose: Remove only the private tree owned by this reservation, including during exception unwinding.
    // Inputs: The state-bound staging path and its optional directory handle.
    // Outputs: Closes staging, attempts cleanup once and never replaces an active exception with a cleanup failure.
    void cleanup() noexcept {
        if (!active)
            return;
        active = false;
#ifdef _WIN32
        release_temporary_directory();
#endif
        if (directory.empty())
            return;
        try {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
        } catch (...) {
            // Filesystem traversal may allocate even with error_code; destruction must remain non-throwing.
            return;
        }
    }

    // Purpose: Clean the private tree and release every operating-system handle when its last owner leaves.
    // Inputs: None.
    // Outputs: Best-effort removes abandoned staging before closing the pinned parent handles, without throwing.
    ~FilePublishReservationState() {
        cleanup();
#ifdef _WIN32
        release_temporary_directory();
        for (auto it = directory_handles.rbegin(); it != directory_handles.rend(); ++it) {
            CloseHandle(*it);
        }
#endif
    }
};

namespace {

// Purpose: Convert a path to a normalized absolute path for reservation identity checks.
// Inputs: `path` is a caller-selected output or staging path.
// Outputs: Returns an absolute lexical path or throws when resolution fails.
std::filesystem::path normalized_absolute_path(const std::filesystem::path& path) {
#ifdef _WIN32
    return std::filesystem::path(windows_api_path(path));
#else
    std::error_code error;
    const auto absolute = std::filesystem::absolute(path, error);
    if (error) {
        throw ArchiveError("unable to resolve output path: " + error.message());
    }
    return absolute.lexically_normal();
#endif
}

// Normalize equivalent trailing directory spellings without resolving links or changing a drive/UNC root.
std::filesystem::path normalized_publication_directory(const std::filesystem::path& path) {
    auto directory = normalized_absolute_path(path);
#ifdef _WIN32
    directory = windows_regular_path(directory);
#endif
    while (directory.has_relative_path() && directory.filename().empty()) {
        directory = directory.parent_path();
    }
    return normalized_absolute_path(directory);
}

// Compare exactly one native filename component, using the same case-insensitive Windows namespace semantics.
bool same_publication_component(const std::filesystem::path& left, const std::filesystem::path& right) {
    const auto& lhs = left.native();
    const auto& rhs = right.native();
    if (lhs.empty() || rhs.empty()) {
        throw SecurityError("publication directory component is empty");
    }
#ifdef _WIN32
    if (lhs.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)()) ||
        rhs.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)())) {
        throw SecurityError("publication directory component exceeds comparison limits");
    }
    const auto comparison =
        CompareStringOrdinal(lhs.data(), static_cast<int>(lhs.size()), rhs.data(), static_cast<int>(rhs.size()), TRUE);
    if (comparison != CSTR_EQUAL && comparison != CSTR_LESS_THAN && comparison != CSTR_GREATER_THAN) {
        throw SecurityError("publication directory components cannot be compared safely");
    }
    return comparison == CSTR_EQUAL;
#else
    return lhs == rhs;
#endif
}

struct QuarantineTreeEntry {
    std::filesystem::path source;
    std::string relative_path;
    bool directory = false;
    std::uint32_t depth = 0;
};

// Purpose: Convert a quarantine-relative path to a strict archive-style key for destination validation.
// Inputs: `root` is the protected staging root and `path` is one descendant.
// Outputs: Returns a slash-separated relative path or throws when the object is outside the quarantine root.
std::string quarantine_relative_path(const std::filesystem::path& root, const std::filesystem::path& path) {
    std::error_code error;
    const auto relative = std::filesystem::relative(path, root, error);
    if (error || relative.empty() || relative.is_absolute()) {
        throw SecurityError("quarantine entry cannot be relativized");
    }
    const auto utf8 = relative.generic_u8string();
    const std::string result(reinterpret_cast<const char*>(utf8.data()), utf8.size());
    static_cast<void>(normalize_archive_path_key(result));
    return result;
}

// Purpose: Inventory one protected extraction tree under archive entry, depth, and path-metadata limits.
// Inputs: `root` is the private quarantine directory; optional `checkpoint` may throw to cancel inventory work.
// Outputs: Returns deterministic directory/file entries and rejects reparses, unsupported objects, or excess work.
std::vector<QuarantineTreeEntry> inventory_quarantine_tree(const std::filesystem::path& root,
                                                           const std::function<void()>& checkpoint) {
    struct PendingDirectory {
        std::filesystem::path path;
        std::uint32_t depth = 0;
    };
    std::vector<PendingDirectory> pending{{root, 0U}};
    std::vector<QuarantineTreeEntry> entries;
    std::uint64_t path_bytes = 0;
    while (!pending.empty()) {
        const auto current = std::move(pending.back());
        pending.pop_back();
        if (current.depth > kMaxArchivePathComponents) {
            throw ArchiveError("quarantine directory depth exceeds FlitzZip resource limits");
        }
        std::error_code error;
        std::vector<std::filesystem::path> children;
        for (std::filesystem::directory_iterator iterator(current.path, error), end; !error && iterator != end;
             iterator.increment(error)) {
            if (checkpoint)
                checkpoint();
            if (children.size() >= kMaxArchiveEntries) {
                throw ArchiveError("quarantine directory fanout exceeds FlitzZip resource limits");
            }
            children.push_back(iterator->path());
        }
        if (error) {
            throw ArchiveError("cannot enumerate complete extraction quarantine: " + error.message());
        }
        std::ranges::sort(children);
        for (auto iterator = children.rbegin(); iterator != children.rend(); ++iterator) {
            if (entries.size() >= kMaxArchiveEntries) {
                throw ArchiveError("quarantine entry count exceeds FlitzZip resource limits");
            }
            const auto status = std::filesystem::symlink_status(*iterator, error);
            if (error || std::filesystem::is_symlink(status)) {
                throw SecurityError("extraction quarantine contains an unsafe object");
            }
#ifdef _WIN32
            const auto attributes = GetFileAttributesW(windows_api_path(*iterator).c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
                throw SecurityError("extraction quarantine contains a reparse point");
            }
#endif
            const auto relative = quarantine_relative_path(root, *iterator);
            path_bytes =
                checked_add_archive_path_metadata_bytes(path_bytes, relative.size(), "quarantine path metadata");
            const bool directory = std::filesystem::is_directory(status);
            if (!directory && !std::filesystem::is_regular_file(status)) {
                throw SecurityError("extraction quarantine contains an unsupported object");
            }
            entries.push_back(QuarantineTreeEntry{
                .source = *iterator,
                .relative_path = relative,
                .directory = directory,
                .depth = current.depth + 1U,
            });
            if (directory) {
                pending.push_back(PendingDirectory{.path = *iterator, .depth = current.depth + 1U});
            }
        }
    }
    std::ranges::sort(entries, [](const auto& left, const auto& right) {
        if (left.directory != right.directory)
            return left.directory > right.directory;
        if (left.directory && left.depth != right.depth)
            return left.depth < right.depth;
        return left.relative_path < right.relative_path;
    });
    return entries;
}

// Reject destinations that cannot accept the staged member before the merge changes any final paths.
void validate_quarantine_target(const std::filesystem::path& target, bool directory, bool overwrite,
                                const PinnedSourceFile* source) {
    const auto object = inspect_path_object(target);
    if (object == PathObject::Missing || (directory && object == PathObject::Directory)) {
        return;
    }
    if (object == PathObject::ReparsePoint) {
        throw SecurityError("extraction publication target is a reparse point: " + path_diagnostic_utf8(target));
    }
    if (directory || object != PathObject::File) {
        throw SecurityError("extraction publication target has conflicting type: " + path_diagnostic_utf8(target));
    }
    if (!overwrite) {
        throw SecurityError("refusing to overwrite existing file: " + path_diagnostic_utf8(target));
    }
    if (source && source->refers_to_same_file(target)) {
        throw SecurityError("extraction publication target is the source archive: " + path_diagnostic_utf8(target));
    }
}

// An existing destination's private staging directory may not also be a materialization target.
void validate_quarantine_not_own_target(const std::filesystem::path& destination,
                                        const std::filesystem::path& quarantine, const QuarantineTreeEntry& entry) {
    const auto key = normalize_archive_path_key(entry.relative_path);
    const auto relative = std::filesystem::path(std::u8string(key.begin(), key.end()));
    const auto first = relative.begin();
    if (first == relative.end() || same_publication_component(*first, quarantine.filename())) {
        throw SecurityError("extraction publication target overlaps its private quarantine");
    }
    const auto target = destination / *first;
    const auto object = inspect_path_object(target);
    if (object == PathObject::ReparsePoint) {
        throw SecurityError("extraction publication target is a reparse point: " + path_diagnostic_utf8(target));
    }
    if (object == PathObject::Directory) {
        std::error_code error;
        const auto same = std::filesystem::equivalent(target, quarantine, error);
        if (error || same) {
            throw SecurityError("extraction publication target may overlap its private quarantine");
        }
    }
}

#ifdef _WIN32

// Purpose: Close a Windows handle at scope exit.
// Inputs: `handle` is null, invalid, or an owned kernel handle.
// Outputs: Closes a valid handle exactly once.
class ScopedHandle {
  public:
    explicit ScopedHandle(HANDLE handle = INVALID_HANDLE_VALUE) noexcept : handle_(handle) {}
    ScopedHandle(const ScopedHandle&) = delete;
    ScopedHandle& operator=(const ScopedHandle&) = delete;
    ~ScopedHandle() {
        if (handle_ != INVALID_HANDLE_VALUE && handle_ != nullptr) {
            CloseHandle(handle_);
        }
    }
    HANDLE get() const noexcept {
        return handle_;
    }
    HANDLE release() noexcept {
        const auto handle = handle_;
        handle_ = INVALID_HANDLE_VALUE;
        return handle;
    }

  private:
    HANDLE handle_ = INVALID_HANDLE_VALUE;
};

// Purpose: Query one variable-sized token information class.
// Inputs: `token` is a readable process token and `information_class` selects the record.
// Outputs: Returns the complete token information bytes or throws.
std::vector<std::byte> query_token_information(HANDLE token, TOKEN_INFORMATION_CLASS information_class) {
    DWORD size = 0;
    static_cast<void>(GetTokenInformation(token, information_class, nullptr, 0, &size));
    if (size == 0 || GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        throw ArchiveError("unable to query process security token size");
    }
    std::vector<std::byte> bytes(size);
    if (GetTokenInformation(token, information_class, bytes.data(), size, &size) == 0) {
        throw ArchiveError("unable to query process security token");
    }
    return bytes;
}

// Purpose: Return the current process user SID as an SDDL string.
// Inputs: `token` is the current process token.
// Outputs: Returns an owned SID string or throws; always releases the Windows conversion buffer.
std::wstring token_user_sid(HANDLE token) {
    const auto bytes = query_token_information(token, TokenUser);
    const auto* user = reinterpret_cast<const TOKEN_USER*>(bytes.data());
    LPWSTR sid_text = nullptr;
    if (ConvertSidToStringSidW(user->User.Sid, &sid_text) == 0) {
        throw ArchiveError("unable to encode process user SID");
    }
    const std::unique_ptr<wchar_t, decltype(&LocalFree)> owned_sid(sid_text, &LocalFree);
    return std::wstring(owned_sid.get());
}

// Purpose: Map the current token integrity RID to an SDDL mandatory-label alias.
// Inputs: `token` is the current process token.
// Outputs: Returns LW, ME, HI, or SI so lower-integrity writers can be denied.
std::wstring token_integrity_alias(HANDLE token) {
    const auto bytes = query_token_information(token, TokenIntegrityLevel);
    const auto* label = reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(bytes.data());
    auto* sid = const_cast<PSID>(label->Label.Sid);
    const auto count = *GetSidSubAuthorityCount(sid);
    const auto rid = *GetSidSubAuthority(sid, count - 1U);
    if (rid >= SECURITY_MANDATORY_SYSTEM_RID)
        return L"SI";
    if (rid >= SECURITY_MANDATORY_HIGH_RID)
        return L"HI";
    if (rid >= SECURITY_MANDATORY_MEDIUM_RID)
        return L"ME";
    return L"LW";
}

// Purpose: Build a protected DACL and no-write-up label for a private publication directory.
// Inputs: None; identity and integrity are read from the current process token.
// Outputs: Returns a LocalAlloc-owned security descriptor or throws.
std::unique_ptr<void, decltype(&LocalFree)> make_private_directory_security_descriptor() {
    HANDLE raw_token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw_token) == 0) {
        throw ArchiveError("unable to open process security token");
    }
    ScopedHandle token(raw_token);
    const auto sddl = L"D:P(A;;FA;;;" + token_user_sid(token.get()) + L")(A;;FA;;;SY)(A;;FA;;;BA)S:(ML;;NW;;;" +
                      token_integrity_alias(token.get()) + L")";
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &descriptor, nullptr) ==
        0) {
        throw ArchiveError("unable to build private publication security descriptor");
    }
    return {descriptor, &LocalFree};
}

// Purpose: Open and pin one directory without following a reparse point.
// Inputs: `directory` is one absolute path component chain.
// Outputs: Returns an owned non-delete-sharing handle or throws for missing, non-directory, or reparse objects.
HANDLE open_pinned_directory(const std::filesystem::path& directory) {
    const auto text = windows_api_path(directory);
    constexpr auto access = FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | SYNCHRONIZE;
    ScopedHandle handle(CreateFileW(text.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.get() == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        throw SecurityError("unable to pin output directory: " + path_diagnostic_utf8(directory) + " (Windows error " +
                            std::to_string(error) + ")");
    }
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    if (GetFileInformationByHandleEx(handle.get(), FileAttributeTagInfo, &attributes, sizeof(attributes)) == 0 ||
        (attributes.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U ||
        (attributes.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
        throw SecurityError("output directory chain contains an unsafe object: " + path_diagnostic_utf8(directory));
    }
    return handle.release();
}

// Purpose: Pin a complete directory chain, optionally creating missing output components.
// Inputs: `directory` is normalized and absolute; `create_missing` permits atomic relative directory creation.
// Outputs: Returns owned handles ordered root to leaf, or closes partial state and throws without following reparses.
std::vector<HANDLE> pin_directory_chain(const std::filesystem::path& directory, bool create_missing) {
    const auto regular = windows_regular_path(directory);
    const auto root = regular.root_path();
    if (root.empty()) {
        throw SecurityError("output directory does not have an absolute root");
    }
    std::vector<HANDLE> handles;
    try {
        ScopedHandle root_handle(open_pinned_directory(root));
        handles.push_back(root_handle.get());
        static_cast<void>(root_handle.release());
        for (const auto& component : regular.relative_path()) {
            if (component.empty() || component == L".")
                continue;
            if (component == L"..")
                throw SecurityError("output directory contains parent traversal");
            const auto mode = create_missing ? windows_detail::DirectoryOpenMode::OpenOrCreate
                                             : windows_detail::DirectoryOpenMode::Existing;
            ScopedHandle child(windows_detail::open_directory_relative(handles.back(), component.native(), mode));
            handles.push_back(child.get());
            static_cast<void>(child.release());
        }
        return handles;
    } catch (...) {
        for (auto it = handles.rbegin(); it != handles.rend(); ++it)
            CloseHandle(*it);
        throw;
    }
}

class ScopedDirectoryChain {
  public:
    // Purpose: Pin parent directories for a handle-bound move or timestamp restoration.
    // Inputs: Normalized absolute parent; `create_missing` is true only for final output parents.
    // Outputs: Owns all parent locks or throws before the file is opened.
    explicit ScopedDirectoryChain(const std::filesystem::path& directory, bool create_missing = false)
        : handles_(pin_directory_chain(directory, create_missing)) {}
    ScopedDirectoryChain(const ScopedDirectoryChain&) = delete;
    ScopedDirectoryChain& operator=(const ScopedDirectoryChain&) = delete;

    // Purpose: Release parent-directory locks after publication or failure.
    // Inputs: The handles owned by this chain.
    // Outputs: Closes every owned handle once without throwing.
    ~ScopedDirectoryChain() {
        for (auto it = handles_.rbegin(); it != handles_.rend(); ++it)
            CloseHandle(*it);
    }

    [[nodiscard]] HANDLE leaf() const noexcept {
        return handles_.back();
    }

  private:
    std::vector<HANDLE> handles_;
};

// Purpose: Return a cryptographically unpredictable publication-directory suffix.
// Inputs: None.
// Outputs: Returns 128 random bits encoded as lowercase hexadecimal or throws.
std::wstring random_publication_suffix() {
    std::array<unsigned char, 16> bytes{};
    if (BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) !=
        0) {
        throw ArchiveError("unable to generate a private publication name");
    }
    static constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring result;
    result.reserve(bytes.size() * 2U);
    for (const auto byte : bytes) {
        result.push_back(hex[byte >> 4U]);
        result.push_back(hex[byte & 0x0FU]);
    }
    return result;
}

// Purpose: Create and pin a private staging directory beside the final target.
// Inputs: `target` is the normalized absolute final path and `state` owns parent locks.
// Outputs: Populates the exact random directory/file paths and staging handle or throws.
void create_private_staging_directory(const std::filesystem::path& target, FilePublishReservationState& state,
                                      const std::filesystem::path* excluded_component) {
    const auto descriptor = make_private_directory_security_descriptor();
    for (std::uint32_t attempt = 0; attempt < 128U; ++attempt) {
        auto directory = target.parent_path() / (L".fztmp-" + random_publication_suffix());
        if (excluded_component && same_publication_component(directory.filename(), *excluded_component)) {
            continue;
        }
        auto file = directory / "payload.tmp";
        ScopedHandle staged(
            windows_detail::open_directory_relative(state.parent_handle(), directory.filename().native(),
                                                    windows_detail::DirectoryOpenMode::CreateNew, descriptor.get()));
        if (staged.get() == INVALID_HANDLE_VALUE)
            continue;
        state.directory = std::move(directory);
        state.file = std::move(file);
        state.temporary_directory_handle = staged.release();
        return;
    }
    throw ArchiveError("unable to reserve a unique publication directory: " + path_diagnostic_utf8(target));
}

// Purpose: Validate a staged payload and open the exact file for handle-relative rename.
// Inputs: `path` is a private staging file beneath pinned, reparse-free parents.
// Outputs: Returns an owned read/delete handle for a singly linked ordinary file or throws without following aliases.
HANDLE open_verified_payload(const std::filesystem::path& path) {
    const auto text = windows_api_path(path);
    ScopedHandle handle(CreateFileW(
        text.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE | FILE_READ_ATTRIBUTES | SYNCHRONIZE, FILE_SHARE_READ,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.get() == INVALID_HANDLE_VALUE) {
        throw ArchiveError("unable to open verified publication payload");
    }
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    FILE_STANDARD_INFO standard{};
    if (GetFileInformationByHandleEx(handle.get(), FileAttributeTagInfo, &attributes, sizeof(attributes)) == 0 ||
        (attributes.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0U ||
        GetFileInformationByHandleEx(handle.get(), FileStandardInfo, &standard, sizeof(standard)) == 0 ||
        standard.NumberOfLinks != 1U) {
        throw SecurityError("publication payload is not an unlinked ordinary file");
    }
    return handle.release();
}

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
struct CheckedPayloadIdentity {
    FILE_ID_INFO id{};
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
};

CheckedPayloadIdentity checked_payload_identity(HANDLE payload, std::uint64_t expected_bytes) {
    constexpr DWORD rejected = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE |
                               FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_VIRTUAL | FILE_ATTRIBUTE_RECALL_ON_OPEN |
                               FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    CheckedPayloadIdentity out;
    if (expected_bytes == 0U || expected_bytes > kCheckedSha256Maximum || GetFileType(payload) != FILE_TYPE_DISK ||
        GetFileInformationByHandleEx(payload, FileIdInfo, &out.id, sizeof(out.id)) == 0 ||
        GetFileInformationByHandleEx(payload, FileAttributeTagInfo, &out.attributes, sizeof(out.attributes)) == 0 ||
        GetFileInformationByHandleEx(payload, FileBasicInfo, &out.basic, sizeof(out.basic)) == 0 ||
        GetFileInformationByHandleEx(payload, FileStandardInfo, &out.standard, sizeof(out.standard)) == 0 ||
        !std::ranges::any_of(out.id.FileId.Identifier, [](auto byte) { return byte != 0U; }) ||
        (out.attributes.FileAttributes & rejected) != 0U || out.attributes.ReparseTag != 0U ||
        out.basic.FileAttributes != out.attributes.FileAttributes || out.standard.Directory ||
        out.standard.DeletePending || out.standard.NumberOfLinks != 1U || out.standard.EndOfFile.QuadPart <= 0 ||
        static_cast<std::uint64_t>(out.standard.EndOfFile.QuadPart) != expected_bytes)
        throw SecurityError("checked publication payload identity or extent refused");
    return out;
}

// A distinct zero-only admission. The existing nonempty identity function
// keeps its original extent and identity predicates byte for byte.
CheckedPayloadIdentity checked_empty_payload_identity(HANDLE payload) {
    constexpr DWORD rejected = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE |
                               FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_VIRTUAL | FILE_ATTRIBUTE_RECALL_ON_OPEN |
                               FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    CheckedPayloadIdentity out;
    if (GetFileType(payload) != FILE_TYPE_DISK ||
        GetFileInformationByHandleEx(payload, FileIdInfo, &out.id, sizeof(out.id)) == 0 ||
        GetFileInformationByHandleEx(payload, FileAttributeTagInfo, &out.attributes, sizeof(out.attributes)) == 0 ||
        GetFileInformationByHandleEx(payload, FileBasicInfo, &out.basic, sizeof(out.basic)) == 0 ||
        GetFileInformationByHandleEx(payload, FileStandardInfo, &out.standard, sizeof(out.standard)) == 0 ||
        out.id.VolumeSerialNumber == 0U ||
        !std::ranges::any_of(out.id.FileId.Identifier, [](auto byte) { return byte != 0U; }) ||
        (out.attributes.FileAttributes & rejected) != 0U || out.attributes.ReparseTag != 0U ||
        out.basic.FileAttributes != out.attributes.FileAttributes || out.standard.Directory ||
        out.standard.DeletePending || out.standard.NumberOfLinks != 1U || out.standard.EndOfFile.QuadPart != 0 ||
        out.standard.AllocationSize.QuadPart < 0)
        throw SecurityError("checked empty publication payload identity or extent refused");
    return out;
}

// Only the explicit empty candidate admits a fixed, ordinary drive root.
// This does not claim that different drive letters are distinct volumes.
std::wstring checked_empty_publication_drive_root(const std::filesystem::path& path) {
    const auto root = windows_regular_path(path).root_path().native();
    const auto letter = [](wchar_t ch) { return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z'); };
    if (root.size() != 3U || !letter(root[0]) || root[1] != L':' || root[2] != L'\\' ||
        GetDriveTypeW(root.c_str()) != DRIVE_FIXED)
        throw SecurityError("checked empty publication fixed drive refused");
    return root;
}

struct CheckedEmptyParentIdentity {
    std::uint64_t volume{};
    std::array<std::uint8_t, 16U> id{};
    DWORD attributes{};
    DWORD reparse_tag{};
    bool operator==(const CheckedEmptyParentIdentity&) const = default;
};

std::vector<CheckedEmptyParentIdentity> checked_empty_publication_parents(const FilePublishReservationState& state,
                                                                          HANDLE payload) {
    if (state.directory_handles.empty() || state.directory_handles.size() > 512U ||
        state.temporary_directory_handle == INVALID_HANDLE_VALUE || state.temporary_directory_handle == nullptr)
        throw SecurityError("checked empty publication parent chain refused");
    constexpr DWORD rejected = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_OFFLINE |
                               FILE_ATTRIBUTE_VIRTUAL | FILE_ATTRIBUTE_RECALL_ON_OPEN |
                               FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    const auto volume = checked_empty_payload_identity(payload).id.VolumeSerialNumber;
    const auto observe = [&](HANDLE handle) {
        FILE_ID_INFO id{};
        FILE_ATTRIBUTE_TAG_INFO tag{};
        FILE_STANDARD_INFO standard{};
        if (GetFileType(handle) != FILE_TYPE_DISK ||
            GetFileInformationByHandleEx(handle, FileIdInfo, &id, sizeof(id)) == 0 ||
            GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &tag, sizeof(tag)) == 0 ||
            GetFileInformationByHandleEx(handle, FileStandardInfo, &standard, sizeof(standard)) == 0 ||
            id.VolumeSerialNumber != volume || tag.ReparseTag != 0U || (tag.FileAttributes & rejected) != 0U ||
            (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U || !standard.Directory || standard.DeletePending)
            throw SecurityError("checked empty publication held parent identity refused");
        CheckedEmptyParentIdentity result{};
        result.volume = id.VolumeSerialNumber;
        std::copy_n(id.FileId.Identifier, result.id.size(), result.id.begin());
        if (std::ranges::all_of(result.id, [](auto byte) { return byte == 0U; }))
            throw SecurityError("checked empty publication held parent identifier refused");
        result.attributes = tag.FileAttributes;
        result.reparse_tag = tag.ReparseTag;
        return result;
    };
    std::vector<CheckedEmptyParentIdentity> result;
    result.reserve(state.directory_handles.size() + 1U);
    for (const auto handle : state.directory_handles)
        result.push_back(observe(handle));
    result.push_back(observe(state.temporary_directory_handle));
    return result;
}

bool same_checked_payload(const CheckedPayloadIdentity& a, const CheckedPayloadIdentity& b) {
    return a.id.VolumeSerialNumber == b.id.VolumeSerialNumber &&
           std::ranges::equal(a.id.FileId.Identifier, b.id.FileId.Identifier) &&
           a.attributes.FileAttributes == b.attributes.FileAttributes &&
           a.attributes.ReparseTag == b.attributes.ReparseTag &&
           a.basic.CreationTime.QuadPart == b.basic.CreationTime.QuadPart &&
           a.basic.LastWriteTime.QuadPart == b.basic.LastWriteTime.QuadPart &&
           a.basic.ChangeTime.QuadPart == b.basic.ChangeTime.QuadPart &&
           a.basic.FileAttributes == b.basic.FileAttributes &&
           a.standard.AllocationSize.QuadPart == b.standard.AllocationSize.QuadPart &&
           a.standard.EndOfFile.QuadPart == b.standard.EndOfFile.QuadPart &&
           a.standard.NumberOfLinks == b.standard.NumberOfLinks && a.standard.Directory == b.standard.Directory &&
           a.standard.DeletePending == b.standard.DeletePending;
}

void verify_checked_publication_payload(HANDLE payload, std::uint64_t expected_bytes,
                                        const CheckedSha256Digest& expected_digest) {
    // open_verified_payload owns this exact single linked file under pinned
    // parents with no share-write or share-delete. This route assumes its
    // private owner has not supplied a writable mapping to another party.
    const auto identity = checked_payload_identity(payload, expected_bytes);
    const auto repeat = [&]() {
        if (!same_checked_payload(identity, checked_payload_identity(payload, expected_bytes)))
            throw SecurityError("checked publication payload changed during read");
    };
    LARGE_INTEGER zero{}, position{};
    if (SetFilePointerEx(payload, zero, &position, FILE_BEGIN) == 0 || position.QuadPart != 0)
        throw ArchiveError("checked publication payload seek refused");
    std::array<std::byte, kCheckedSha256Window> buffer{};
    CheckedSha256Stream hash(expected_bytes);
    for (std::uint64_t consumed = 0U; consumed < expected_bytes;) {
        const auto count =
            static_cast<DWORD>((std::min)(expected_bytes - consumed, static_cast<std::uint64_t>(buffer.size())));
        DWORD observed = 0U;
        repeat();
        if (ReadFile(payload, buffer.data(), count, &observed, nullptr) == 0 || observed != count)
            throw ArchiveError("checked publication payload read refused");
        repeat();
        hash.append(std::span<const std::byte>(buffer).first(count));
        consumed += count;
    }
    std::byte sentinel{};
    DWORD observed = 0U;
    if (ReadFile(payload, &sentinel, 1U, &observed, nullptr) == 0 || observed != 0U)
        throw ArchiveError("checked publication payload EOF refused");
    repeat();
    const auto digest = hash.finish();  // Known successful CNG destroy first.
    repeat();
    if (digest != expected_digest)
        throw SecurityError("checked publication payload digest mismatch");
}

void verify_checked_empty_publication_payload(HANDLE payload, const CheckedSha256Digest& expected_digest) {
    const auto identity = checked_empty_payload_identity(payload);
    const auto repeat = [&]() {
        if (!same_checked_payload(identity, checked_empty_payload_identity(payload)))
            throw SecurityError("checked empty publication payload changed during read");
    };
    LARGE_INTEGER zero{}, position{};
    if (SetFilePointerEx(payload, zero, &position, FILE_BEGIN) == 0 || position.QuadPart != 0)
        throw ArchiveError("checked empty publication payload seek refused");
    std::byte sentinel{0xa5U};
    DWORD observed = MAXDWORD;
    repeat();
    if (ReadFile(payload, &sentinel, 1U, &observed, nullptr) == 0 || observed != 0U || sentinel != std::byte{0xa5U})
        throw ArchiveError("checked empty publication payload EOF refused");
    repeat();
    const auto digest = checked_empty_sha256();  // Known successful CNG destroy first.
    repeat();
    if (digest != expected_digest)
        throw SecurityError("checked empty publication payload digest mismatch");
}
#endif

// Purpose: Normalize a private read-only payload for the existing writable publication/flush contract.
// Inputs: `path` is inside the owned quarantine beneath pinned parents; no caller-owned file is permitted.
// Outputs: Clears only the read-only bit on an ordinary singly-linked staged file, or throws without modifying aliases.
void prepare_quarantine_payload(const std::filesystem::path& path) {
    const auto text = windows_api_path(path);
    const auto attributes = GetFileAttributesW(text.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
        throw ArchiveError("unable to inspect quarantine payload attributes");
    if ((attributes & FILE_ATTRIBUTE_READONLY) == 0U)
        return;
    ScopedHandle payload(CreateFileW(text.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
    if (payload.get() == INVALID_HANDLE_VALUE ||
        GetFileInformationByHandleEx(payload.get(), FileBasicInfo, &basic, sizeof(basic)) == 0 ||
        GetFileInformationByHandleEx(payload.get(), FileStandardInfo, &standard, sizeof(standard)) == 0 ||
        (basic.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0U ||
        standard.NumberOfLinks != 1U) {
        throw SecurityError("quarantine attribute normalization requires an unlinked ordinary file");
    }
    const auto writable_attributes = basic.FileAttributes & ~FILE_ATTRIBUTE_READONLY;
    basic = {};
    basic.FileAttributes = writable_attributes == 0U ? FILE_ATTRIBUTE_NORMAL : writable_attributes;
    if (SetFileInformationByHandle(payload.get(), FileBasicInfo, &basic, sizeof(basic)) == 0)
        throw ArchiveError("unable to normalize private quarantine payload attributes");
}

// Purpose: Flush the fully written payload before any final publication.
// Inputs: Open verified writable payload. Outputs: Returns after flush or throws before moving final bytes.
void flush_verified_payload(HANDLE payload) {
    if (FlushFileBuffers(payload) == 0) {
        throw ArchiveError("failed to flush verified publication payload");
    }
}

// Purpose: Rename an open payload through a path whose complete parent chain remains pinned.
// Inputs: `payload` is the exact staged file, `target` has pinned reparse-free parents, and `overwrite` controls
// replacement. Outputs: Atomically moves the file or throws while all parent identities remain locked.
void rename_payload_to_pinned_path(HANDLE payload, const std::filesystem::path& target, bool overwrite) {
    const auto filename = target.filename().wstring();
    if (filename.empty() || filename == L"." || filename == L".." || filename.find(L':') != std::wstring::npos) {
        throw SecurityError("final output filename is unsafe");
    }
    const auto target_text = windows_api_path(target);
    const auto filename_bytes = target_text.size() * sizeof(wchar_t);
    std::vector<std::byte> storage(offsetof(FILE_RENAME_INFO, FileName) + filename_bytes + sizeof(wchar_t));
    auto* rename = reinterpret_cast<FILE_RENAME_INFO*>(storage.data());
    rename->ReplaceIfExists = overwrite ? TRUE : FALSE;
    rename->RootDirectory = nullptr;
    rename->FileNameLength = static_cast<DWORD>(filename_bytes);
    std::copy(target_text.begin(), target_text.end(), rename->FileName);
    if (SetFileInformationByHandle(payload, FileRenameInfo, rename, static_cast<DWORD>(storage.size())) == 0) {
        const auto error = GetLastError();
        if (!overwrite &&
            (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS || error == ERROR_ACCESS_DENIED)) {
            throw SecurityError("refusing to overwrite existing file: " + path_diagnostic_utf8(target));
        }
        throw ArchiveError("failed to publish verified output: " + path_diagnostic_utf8(target) + " (Windows error " +
                           std::to_string(error) + ")");
    }
}

#endif

// Purpose: Publish one complete file from the operation-owned extraction quarantine.
// Inputs: `source` is a protected ordinary file, `target` is its validated final path, and `overwrite` is policy.
// Outputs: Windows flushes and moves the existing private file directly; other hosts copy boundedly.
// All final file publication remains atomic and both Windows parent chains remain pinned during the move.
void publish_quarantine_file(const std::filesystem::path& source, const std::filesystem::path& target, bool overwrite) {
#ifdef _WIN32
    const auto absolute_target = normalized_absolute_path(target);
    const ScopedDirectoryChain target_parents(absolute_target.parent_path(), true);
    const ScopedDirectoryChain source_parents(normalized_absolute_path(source).parent_path());
    prepare_quarantine_payload(source);
    ScopedHandle payload(open_verified_payload(source));
    flush_verified_payload(payload.get());
    rename_payload_to_pinned_path(payload.get(), absolute_target, overwrite);
#else
    FilePublishTransaction transaction(target);
    const auto pinned_source = pin_source_file(source);
    std::ifstream input(pinned_source.path(), std::ios::binary);
    std::ofstream output(transaction.staging_path(), std::ios::binary);
    if (!input || !output) {
        throw ArchiveError("cannot open extraction quarantine publication streams");
    }
    std::vector<char> buffer(1024U * 1024U);
    std::uint64_t copied = 0;
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) {
            output.write(buffer.data(), count);
            copied += static_cast<std::uint64_t>(count);
        }
    }
    if (input.bad() || !output || copied != pinned_source.size()) {
        throw ArchiveError("extraction quarantine file changed or could not be copied completely");
    }
    output.close();
    if (!output) {
        throw ArchiveError("cannot finalize extraction quarantine publication");
    }
    transaction.commit(overwrite);
#endif
}

#ifdef _WIN32
// Purpose: Convert an archived UTC instant to the Windows file time representation.
// Inputs: `modified` measures 100 ns units from the Unix epoch.
// Outputs: Returns a file time or throws when Windows cannot represent the instant.
FILETIME archive_file_time(ArchiveTimestamp modified) {
    const auto ticks = modified.time_since_epoch().count();
    if (ticks <= -kWindowsEpochTicks || ticks > std::numeric_limits<std::int64_t>::max() - kWindowsEpochTicks) {
        throw ArchiveError("archive timestamp is outside the Windows file time range");
    }
    const ULARGE_INTEGER encoded{.QuadPart = static_cast<ULONGLONG>(ticks + kWindowsEpochTicks)};
    return {encoded.LowPart, encoded.HighPart};
}
#else
void write_archive_timestamp(const std::filesystem::path& path, ArchiveTimestamp modified) {
    std::error_code error;
    std::filesystem::last_write_time(path, std::chrono::file_clock::from_sys(modified), error);
    if (error) {
        throw ArchiveError("unable to restore archive timestamp: " + error.message());
    }
}
#endif

}  // namespace

void create_verified_directories(const std::filesystem::path& directory) {
    const auto absolute = normalized_absolute_path(directory);
#ifdef _WIN32
    auto handles = pin_directory_chain(absolute, true);
    for (auto it = handles.rbegin(); it != handles.rend(); ++it)
        CloseHandle(*it);
#else
    std::filesystem::create_directories(absolute);
#endif
}

void skip_existing_archive_directory_timestamps(const std::filesystem::path& root,
                                                std::vector<ArchiveDirectoryTimestamp>& timestamps,
                                                const std::function<void()>& checkpoint) {
    if (timestamps.empty() || inspect_path_object(root) == PathObject::Missing) {
        return;
    }
    std::erase_if(timestamps, [&](const auto& entry) {
        if (checkpoint)
            checkpoint();
        const auto target = safe_join_archive_path(root, entry.relative_path, ArchivePathEncoding::Utf8);
        return inspect_path_object(target) != PathObject::Missing;
    });
}

void restore_archive_directory_timestamps(const std::filesystem::path& root,
                                          std::vector<ArchiveDirectoryTimestamp>& timestamps,
                                          const std::function<void()>& checkpoint) {
    const auto depth = [](const auto& entry) {
        const std::string_view name(entry.relative_path);
        const auto last = name.find_last_not_of("/\\");
        return std::ranges::count_if(name.substr(0, last + 1), [](char ch) { return ch == '/' || ch == '\\'; });
    };
    std::ranges::sort(timestamps, std::greater{}, depth);
    for (const auto& entry : timestamps) {
        if (checkpoint)
            checkpoint();
        const auto target = safe_join_archive_path(root, entry.relative_path, ArchivePathEncoding::Utf8);
#ifdef _WIN32
        const auto value = archive_file_time(entry.modified);
        const auto absolute = normalized_absolute_path(target);
        const ScopedDirectoryChain parents(absolute.parent_path());
        const ScopedHandle directory(windows_detail::open_directory_relative(
            parents.leaf(), absolute.filename().native(), windows_detail::DirectoryOpenMode::Existing, nullptr, true));
        if (!SetFileTime(directory.get(), nullptr, nullptr, &value)) {
            const auto error = GetLastError();
            throw ArchiveError("unable to restore directory timestamp: " + entry.relative_path + " (Windows error " +
                               std::to_string(error) + ")");
        }
#else
        write_archive_timestamp(target, entry.modified);
#endif
    }
}

namespace {

#ifndef _WIN32
// Observational only: require every component of an existing ordinary directory chain.
void require_existing_publication_chain(const std::filesystem::path& parent) {
    auto directory = parent.root_path();
    if (directory.empty() || inspect_path_object(directory) != PathObject::Directory) {
        throw SecurityError("decoded archive scratch requires an existing ordinary directory");
    }
    for (const auto& component : parent.relative_path()) {
        directory /= component;
        if (inspect_path_object(directory) != PathObject::Directory) {
            throw SecurityError("decoded archive scratch parent chain changed or contains an unsafe object");
        }
    }
}
#endif

// Existing file publication may create missing parents. Decoded scratch and extraction quarantine may not.
ReservedFilePublishTarget reserve_file_publish_target_impl(const std::filesystem::path& target,
                                                           bool create_missing_parent,
                                                           const std::filesystem::path* excluded_component = nullptr) {
    const auto absolute_target = normalized_absolute_path(target);
    if (absolute_target.filename().empty()) {
        throw SecurityError("publication target does not name a file");
    }
    auto state = std::make_shared<FilePublishReservationState>();
    state->target = absolute_target;
#ifdef _WIN32
    state->directory_handles = pin_directory_chain(absolute_target.parent_path(), create_missing_parent);
    create_private_staging_directory(absolute_target, *state, excluded_component);
#else
    if (create_missing_parent) {
        std::filesystem::create_directories(absolute_target.parent_path());
    } else {
        require_existing_publication_chain(absolute_target.parent_path());
    }
    for (std::uint32_t attempt = 0; attempt < 128U; ++attempt) {
        auto directory = absolute_target;
        directory += ".fztmp-" + std::to_string(attempt);
        if (excluded_component && same_publication_component(directory.filename(), *excluded_component)) {
            continue;
        }
        if (std::filesystem::create_directory(directory)) {
            state->directory = directory;
            state->file = directory / "payload.tmp";
            break;
        }
    }
    if (state->directory.empty())
        throw ArchiveError("unable to reserve temporary output path");
#endif
    return ReservedFilePublishTarget{.directory = state->directory, .file = state->file, .state = std::move(state)};
}

// Lookup is observational only. Reservation independently opens the complete
// existing chain, so a missing or replaced ancestor is not created here.
std::filesystem::path archive_payload_scratch_parent(const std::filesystem::path& destination) {
    auto candidate = normalized_absolute_path(destination);
#ifdef _WIN32
    candidate = windows_regular_path(candidate);
#endif
    auto root_extent = candidate.root_path().native().size();
#ifdef _WIN32
    // A UNC server without its share is not an output filesystem. Stop at
    // the exact share, even if filesystem::root_path represents only the server.
    const auto& text = candidate.native();
    if (text.starts_with(L"\\\\")) {
        const auto server_end = text.find(L'\\', 2U);
        if (server_end == std::wstring::npos || server_end + 1U >= text.size()) {
            throw SecurityError("decoded archive scratch requires an existing UNC share");
        }
        const auto share_end = text.find(L'\\', server_end + 1U);
        root_extent = share_end == std::wstring::npos ? text.size() : share_end;
    }
#endif
    for (;;) {
        const auto object = inspect_path_object(candidate);
        if (object == PathObject::Directory) {
            return candidate;
        }
        if (object != PathObject::Missing) {
            throw SecurityError("decoded archive scratch destination chain contains an unsafe object");
        }
        auto parent = candidate.parent_path();
        if (parent.empty() || parent.native().size() < root_extent || parent == candidate ||
            parent.native().size() >= candidate.native().size()) {
            throw SecurityError("decoded archive scratch cannot find an existing destination ancestor");
        }
        candidate = std::move(parent);
    }
}

// Return the first missing component beneath the exact ancestor derived by the noncreating lookup.
std::optional<std::filesystem::path> first_missing_publication_component(const std::filesystem::path& destination,
                                                                         const std::filesystem::path& ancestor) {
    auto current = normalized_publication_directory(destination);
    auto existing = normalized_publication_directory(ancestor);
    if (current == existing) {
        return std::nullopt;
    }
#ifdef _WIN32
    current = windows_regular_path(current);
    existing = windows_regular_path(existing);
#endif
    for (;;) {
        auto parent = current.parent_path();
        if (parent == existing) {
            auto component = current.filename();
            if (component.empty() || component == "." || component == ".." || component.has_parent_path() ||
                component.has_root_path()) {
                throw SecurityError("first missing publication component is unsafe");
            }
            return component;
        }
        if (parent.empty() || parent == current || parent.native().size() >= current.native().size()) {
            throw SecurityError("publication ancestor does not contain its destination");
        }
        current = std::move(parent);
    }
}

// Reserve only in an existing ordinary ancestor; an absent final directory is not a staging directory.
ReservedFilePublishTarget reserve_directory_quarantine(const std::filesystem::path& destination) {
    const auto ancestor = normalized_publication_directory(archive_payload_scratch_parent(destination));
    const auto excluded = first_missing_publication_component(destination, ancestor);
    auto quarantine =
        reserve_file_publish_target_impl(ancestor / ".flitzzip-quarantine", false, excluded ? &*excluded : nullptr);
    if (excluded && inspect_path_object(destination) != PathObject::Missing) {
        throw SecurityError("extraction destination appeared during quarantine reservation");
    }
    return quarantine;
}

}  // namespace

ReservedFilePublishTarget reserve_file_publish_target(const std::filesystem::path& target) {
    return reserve_file_publish_target_impl(target, true);
}

void cleanup_file_publish_target(const ReservedFilePublishTarget& temporary) {
    if (!temporary.state || !temporary.state->active || temporary.directory != temporary.state->directory ||
        temporary.file != temporary.state->file) {
        return;
    }
    temporary.state->cleanup();
}

void commit_verified_file(const ReservedFilePublishTarget& temporary, const std::filesystem::path& target,
                          bool overwrite, std::optional<ArchiveTimestamp> modified) {
    if (!temporary.state || !temporary.state->active || temporary.directory != temporary.state->directory ||
        temporary.file != temporary.state->file || normalized_absolute_path(target) != temporary.state->target) {
        throw SecurityError("publication target does not match its reservation");
    }
#ifdef _WIN32
    ScopedHandle payload(open_verified_payload(temporary.file));
    flush_verified_payload(payload.get());
    if (modified) {
        const auto value = archive_file_time(*modified);
        if (!SetFileTime(payload.get(), nullptr, nullptr, &value)) {
            const auto error = GetLastError();
            throw ArchiveError("unable to restore file timestamp (Windows error " + std::to_string(error) + ")");
        }
    }
    static_cast<void>(temporary.state->parent_handle());
    rename_payload_to_pinned_path(payload.get(), temporary.state->target, overwrite);
#else
    if (modified) {
        write_archive_timestamp(temporary.file, *modified);
    }
    if (overwrite) {
        std::filesystem::rename(temporary.file, temporary.state->target);
        return;
    }
    std::error_code error;
    std::filesystem::create_hard_link(temporary.file, temporary.state->target, error);
    if (error)
        throw SecurityError("refusing to overwrite existing file: " + path_diagnostic_utf8(target));
    std::filesystem::remove(temporary.file, error);
#endif
}

ArchivePayloadScratch::ArchivePayloadScratch(const std::filesystem::path& destination)
    : reservation_(reserve_file_publish_target_impl(
          archive_payload_scratch_parent(destination) / ".flitzzip-rpm-payload.cpio", false)) {}

ArchivePayloadScratch::~ArchivePayloadScratch() {
    cleanup_file_publish_target(reservation_);
}

const std::filesystem::path& ArchivePayloadScratch::staging_path() const noexcept {
    return reservation_.file;
}

FilePublishTransaction::FilePublishTransaction(const std::filesystem::path& target)
    : target_(normalized_absolute_path(target)), temporary_(reserve_file_publish_target(target_)) {}

FilePublishTransaction::~FilePublishTransaction() {
    if (!committed_) {
        cleanup_file_publish_target(temporary_);
    }
}

const std::filesystem::path& FilePublishTransaction::staging_path() const noexcept {
    return temporary_.file;
}

void FilePublishTransaction::commit(bool overwrite) {
    commit(overwrite, std::nullopt);
}

void FilePublishTransaction::commit(bool overwrite, std::optional<ArchiveTimestamp> modified) {
    if (committed_) {
        throw SecurityError("publication transaction is already committed");
    }
    commit_verified_file(temporary_, target_, overwrite, modified);
    cleanup_file_publish_target(temporary_);
    committed_ = true;
}

#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
void FilePublishTransaction::commit_checked_sha256(bool overwrite, std::optional<ArchiveTimestamp> modified,
                                                   std::uint64_t expected_bytes,
                                                   const CheckedSha256Digest& expected_digest) {
    commit_checked_payload(overwrite, modified, expected_bytes, expected_digest, CheckedExtentKind::Nonempty);
}

void FilePublishTransaction::commit_checked_empty_sha256(bool overwrite, std::optional<ArchiveTimestamp> modified,
                                                         const CheckedSha256Digest& expected_digest) {
    commit_checked_payload(overwrite, modified, 0U, expected_digest, CheckedExtentKind::EmptyOnly);
}

void FilePublishTransaction::commit_checked_payload(bool overwrite, std::optional<ArchiveTimestamp> modified,
                                                    std::uint64_t expected_bytes,
                                                    const CheckedSha256Digest& expected_digest,
                                                    CheckedExtentKind kind) {
    if (committed_ || !temporary_.state || !temporary_.state->active ||
        temporary_.directory != temporary_.state->directory || temporary_.file != temporary_.state->file ||
        normalized_absolute_path(target_) != temporary_.state->target)
        throw SecurityError("checked publication target does not match its reservation");
    {
        // The reservation is already held by this caller. The empty-only
        // method checks its two fixed drive roots before opening payload.
        const auto empty_root = kind == CheckedExtentKind::EmptyOnly
                                    ? checked_empty_publication_drive_root(temporary_.state->target)
                                    : std::wstring{};
        if (kind == CheckedExtentKind::EmptyOnly && checked_empty_publication_drive_root(temporary_.file) != empty_root)
            throw SecurityError("checked empty publication differing drive roots");
        ScopedHandle payload(open_verified_payload(temporary_.file));
        if (kind == CheckedExtentKind::EmptyOnly) {
            if (expected_bytes != 0U)
                throw SecurityError("checked empty publication requires zero extent");
            const auto leaf = checked_empty_payload_identity(payload.get());
            const auto parents = checked_empty_publication_parents(*temporary_.state, payload.get());
            verify_checked_empty_publication_payload(payload.get(), expected_digest);
            if (checked_empty_publication_drive_root(temporary_.state->target) != empty_root ||
                checked_empty_publication_drive_root(temporary_.file) != empty_root ||
                !same_checked_payload(leaf, checked_empty_payload_identity(payload.get())) ||
                checked_empty_publication_parents(*temporary_.state, payload.get()) != parents)
                throw SecurityError("checked empty publication held identity changed");
        } else {
            verify_checked_publication_payload(payload.get(), expected_bytes, expected_digest);
        }
        // No release or path reopen between the completed checked digest
        // and the old same-handle flush, timestamp and atomic rename.
        flush_verified_payload(payload.get());
        if (modified) {
            const auto time = archive_file_time(*modified);
            if (!SetFileTime(payload.get(), nullptr, nullptr, &time)) {
                const auto error = GetLastError();
                throw ArchiveError("unable to restore checked file timestamp (Windows error " + std::to_string(error) +
                                   ")");
            }
        }
        static_cast<void>(temporary_.state->parent_handle());
        rename_payload_to_pinned_path(payload.get(), temporary_.state->target, overwrite);
    }
    cleanup_file_publish_target(temporary_);
    committed_ = true;
}
#endif

DirectoryPublishTransaction::DirectoryPublishTransaction(const std::filesystem::path& destination)
    : destination_(normalized_publication_directory(destination)),
      quarantine_(reserve_directory_quarantine(destination_)) {}

DirectoryPublishTransaction::~DirectoryPublishTransaction() {
    if (!published_) {
        cleanup_file_publish_target(quarantine_);
    }
}

const std::filesystem::path& DirectoryPublishTransaction::staging_directory() const noexcept {
    return quarantine_.directory;
}

bool DirectoryPublishTransaction::owns_staging_directory(const std::filesystem::path& directory) const noexcept {
    return !published_ && directory == quarantine_.directory;
}

void validate_extraction_destination(const ExtractionDestination& output) {
    if (output.staging && (output.overwrite || !output.staging->owns_staging_directory(output.directory))) {
        throw ArchiveError("extraction output must use its active private directory without overwrite");
    }
}

ExtractionFileTransaction::ExtractionFileTransaction(const ExtractionDestination& output, const std::string& member)
    : overwrite_(output.overwrite) {
    validate_extraction_destination(output);
    target_ = safe_join_archive_path(output.directory, member, ArchivePathEncoding::Utf8);
    if (output.staging) {
        // Filesystem canonicalization can return a regular Windows path; retain native long-path spelling for I/O.
        target_ = normalized_absolute_path(target_);
    }
    if (!overwrite_ && std::filesystem::exists(target_)) {
        throw SecurityError("refusing to overwrite existing file: " + path_diagnostic_utf8(target_));
    }
    if (output.staging) {
        create_verified_directories(target_.parent_path());
    } else {
        publication_.emplace(target_);
    }
}

const std::filesystem::path& ExtractionFileTransaction::output_path() const noexcept {
    return publication_ ? publication_->staging_path() : target_;
}

void ExtractionFileTransaction::commit() {
    if (publication_) {
        publication_->commit(overwrite_);
    }
}

void DirectoryPublishTransaction::set_directory_timestamps(const std::filesystem::path& directory,
                                                           std::vector<ArchiveDirectoryTimestamp> timestamps) {
    if (!owns_staging_directory(directory)) {
        throw ArchiveError("directory timestamps require their active extraction staging directory");
    }
    directory_timestamps_ = std::move(timestamps);
}

void publish_archive_directory_timestamps(const ExtractionDestination& output,
                                          std::vector<ArchiveDirectoryTimestamp> timestamps,
                                          const std::function<void()>& checkpoint) {
    if (output.staging) {
        output.staging->set_directory_timestamps(output.directory, std::move(timestamps));
    } else {
        restore_archive_directory_timestamps(output.directory, timestamps, checkpoint);
    }
}

void DirectoryPublishTransaction::publish(bool overwrite, const std::function<void()>& checkpoint,
                                          const PinnedSourceFile* source) {
    if (published_) {
        throw ArchiveError("extraction quarantine transaction was already published");
    }
    if (checkpoint)
        checkpoint();
    const auto entries = inventory_quarantine_tree(quarantine_.directory, checkpoint);
    {
        std::vector<ArchiveMaterializationPath> paths;
        paths.reserve(entries.size());
        for (const auto& entry : entries) {
            if (checkpoint)
                checkpoint();
            paths.push_back({.path = entry.relative_path, .encoding = ArchivePathEncoding::Utf8});
        }
        validate_archive_materialization_paths(paths);
    }
    // Decoding, inspection, complete quarantine inventory and path admission are now finished.
    // An observed missing root has no existing member targets; the held final chain below rechecks all physical
    // targets before the merge, including conflicts if another ordinary destination appears at commit admission.
    const auto ancestor = normalized_publication_directory(archive_payload_scratch_parent(destination_));
    const bool missing = ancestor != destination_;
#ifdef _WIN32
    std::optional<ScopedDirectoryChain> ancestor_chain;
    if (missing) {
        ancestor_chain.emplace(ancestor);
    }
#else
    require_existing_publication_chain(ancestor);
#endif
    if (missing) {
        if (inspect_path_object(destination_) != PathObject::Missing) {
            throw SecurityError("extraction destination changed before publication");
        }
        if (checkpoint)
            checkpoint();
    }
#ifdef _WIN32
    // Existing roots are opened without creation; absent roots are created only at this commit boundary.
    // Keep the entire ordinary chain pinned through physical preflight, all moves and timestamp restoration.
    const ScopedDirectoryChain final_chain(destination_, missing);
#else
    if (missing) {
        create_verified_directories(destination_);
    }
    require_existing_publication_chain(destination_);
#endif
    const bool quarantine_inside_destination =
        normalized_publication_directory(quarantine_.directory.parent_path()) == destination_;
    for (const auto& entry : entries) {
        if (checkpoint)
            checkpoint();
        if (quarantine_inside_destination) {
            validate_quarantine_not_own_target(destination_, quarantine_.directory, entry);
        }
        const auto target = safe_join_archive_path(destination_, entry.relative_path, ArchivePathEncoding::Utf8);
        validate_quarantine_target(target, entry.directory, overwrite, source);
    }
    if (!overwrite) {
        skip_existing_archive_directory_timestamps(destination_, directory_timestamps_, checkpoint);
    }
    for (const auto& entry : entries) {
        if (checkpoint)
            checkpoint();
        if (entry.directory) {
            create_verified_directories(
                safe_join_archive_path(destination_, entry.relative_path, ArchivePathEncoding::Utf8));
        }
    }
    for (const auto& entry : entries) {
        if (checkpoint)
            checkpoint();
        if (!entry.directory) {
            const auto target = safe_join_archive_path(destination_, entry.relative_path, ArchivePathEncoding::Utf8);
            publish_quarantine_file(entry.source, target, overwrite);
        }
    }
    cleanup_file_publish_target(quarantine_);
    published_ = true;
    restore_archive_directory_timestamps(destination_, directory_timestamps_, checkpoint);
}

void extract_with_publication_context(const ExtractionPublicationOptions& options,
                                      const std::function<void(const ExtractionDestination&)>& extract,
                                      const std::function<void(const std::filesystem::path&)>& inspect,
                                      const std::function<void()>& checkpoint) {
    if (!extract) {
        throw ArchiveError("extraction publication requires an archive adapter");
    }
    if (checkpoint)
        checkpoint();
    if (!options.validate_before_publish && !inspect) {
        extract({.directory = options.destination, .overwrite = options.overwrite});
        return;
    }
    DirectoryPublishTransaction transaction(options.destination);
    extract({.directory = transaction.staging_directory(), .overwrite = false, .staging = &transaction});
    if (checkpoint)
        checkpoint();
    if (inspect)
        inspect(transaction.staging_directory());
    transaction.publish(options.overwrite, checkpoint, options.source);
}

void extract_with_publication(const ExtractionPublicationOptions& options,
                              const std::function<void(const std::filesystem::path&, bool)>& extract,
                              const std::function<void(const std::filesystem::path&)>& inspect,
                              const std::function<void()>& checkpoint) {
    std::function<void(const ExtractionDestination&)> writer;
    if (extract) {
        writer = [&extract](const ExtractionDestination& target) { extract(target.directory, target.overwrite); };
    }
    extract_with_publication_context(options, writer, inspect, checkpoint);
}

}  // namespace flitzzip

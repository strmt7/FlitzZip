#include "core/file_manifest.hpp"
#include "core/path_text.hpp"

#include "core/path_safety.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "core/windows_handle.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace flitzzip {

class ManifestSourceLockState {
  public:
#ifdef _WIN32
    std::vector<windows_detail::HandleOwner> handles;
    SourceFileIdentity identity;
    // Explicit final file ordinal, distinct from every pinned parent role.
    std::size_t final_file_index = (std::numeric_limits<std::size_t>::max)();
#endif
};

namespace {

// Purpose: Ensure another manifest entry can be added without unbounded memory growth.
// Inputs: `manifest` is the current archive plan and `path` labels the entry for diagnostics.
// Outputs: Returns normally while the manifest stays inside FlitzZip resource limits; throws `ArchiveError` otherwise.
void reject_manifest_entry_overflow(const Manifest& manifest, const std::filesystem::path& path) {
    if (manifest.entries.size() >= kMaxArchiveEntries) {
        throw ArchiveError("too many input entries for one archive: " + path_diagnostic_utf8(path));
    }
}

// Purpose: Add file bytes to the manifest total without unsigned wraparound.
// Inputs: `manifest` is the current archive plan and `size` is the new regular-file byte count.
// Outputs: Mutates `manifest.total_file_bytes`; throws `ArchiveError` when the total would overflow.
void add_total_file_bytes(Manifest& manifest, std::uint64_t size) {
    if (size > std::numeric_limits<std::uint64_t>::max() - manifest.total_file_bytes) {
        throw ArchiveError("input file sizes exceed FlitzZip accounting limits");
    }
    manifest.total_file_bytes += size;
}

// Purpose: Charge one normalized archive name to the aggregate manifest metadata budget.
// Inputs: `manifest` owns the running total and `archive_path` is the retained normalized name.
// Outputs: Updates the total or throws before the aggregate path budget is exceeded.
void add_manifest_path_bytes(Manifest& manifest, std::string_view archive_path) {
    if (archive_path.size() > kMaxArchivePathMetadataBytes - manifest.path_metadata_bytes) {
        throw ArchiveError("source path metadata exceeds FlitzZip resource limits");
    }
    manifest.path_metadata_bytes += archive_path.size();
}

bool source_file_id_matches(const SourceFileIdentity& expected, const SourceFileIdentity& actual) noexcept {
    return expected.available && actual.available && expected.volume_serial == actual.volume_serial &&
           expected.file_id == actual.file_id;
}

#ifdef _WIN32
// Purpose: Detect Windows reparse points before source-tree traversal can cross out of the selected root.
// Inputs: `path` is an existing source path supplied to the archive manifest builder.
// Outputs: Returns true for symlinks, junctions, mount points, and other reparse entries; throws on inspection failure.
bool is_reparse_point(const std::filesystem::path& path) {
    const DWORD attributes = GetFileAttributesW(windows_api_path(path).c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        throw ArchiveError("cannot inspect source path attributes: " + path_diagnostic_utf8(path));
    }
    return (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U;
}

// Purpose: Open one existing directory without following or permitting replacement of reparses.
// Inputs: `directory` is an absolute source-parent path.
// Outputs: Returns an owned non-delete-sharing handle or throws.
HANDLE open_source_directory(const std::filesystem::path& directory) {
    const auto text = windows_api_path(directory);
    const auto handle = CreateFileW(text.c_str(), FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        throw SecurityError("cannot pin source directory: " + path_diagnostic_utf8(directory) + " (Windows error " +
                            std::to_string(error) + ")");
    }
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    if (GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &attributes, sizeof(attributes)) == 0 ||
        (attributes.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U ||
        (attributes.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U) {
        CloseHandle(handle);
        throw SecurityError("source parent chain contains an unsafe object: " + path_diagnostic_utf8(directory));
    }
    return handle;
}

// Purpose: Open and pin every existing source-parent component from root to leaf.
// Inputs: `parent` is the normalized absolute parent in ordinary drive or UNC form.
// Outputs: Returns ordered owned handles or closes partial state and throws.
std::vector<windows_detail::HandleOwner> pin_source_parent_chain(const std::filesystem::path& parent) {
    std::vector<windows_detail::HandleOwner> handles;
    auto current = parent.root_path();
    if (current.empty())
        throw SecurityError("source path has no absolute root");
    handles.push_back(windows_detail::HandleOwner(open_source_directory(current)));
    for (const auto& component : parent.relative_path()) {
        if (component.empty() || component == L".")
            continue;
        if (component == L"..")
            throw SecurityError("source path contains parent traversal");
        current /= component;
        handles.push_back(windows_detail::HandleOwner(open_source_directory(current)));
    }
    return handles;
}

// Purpose: Query stable identity, size, and write-time metadata from an open regular source file.
// Inputs: `handle` is an open non-reparse source file.
// Outputs: Returns the identity snapshot or throws when metadata cannot be proven.
SourceFileIdentity source_identity_from_handle(HANDLE handle) {
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    if (GetFileInformationByHandleEx(handle, FileIdInfo, &id, sizeof(id)) == 0 ||
        GetFileInformationByHandleEx(handle, FileBasicInfo, &basic, sizeof(basic)) == 0 ||
        GetFileInformationByHandleEx(handle, FileStandardInfo, &standard, sizeof(standard)) == 0 ||
        GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &attributes, sizeof(attributes)) == 0 ||
        (attributes.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0U ||
        standard.EndOfFile.QuadPart < 0) {
        throw SecurityError("source file identity cannot be verified");
    }
    SourceFileIdentity result;
    result.volume_serial = id.VolumeSerialNumber;
    std::memcpy(result.file_id.data(), id.FileId.Identifier, result.file_id.size());
    result.size = static_cast<std::uint64_t>(standard.EndOfFile.QuadPart);
    result.last_write_time = basic.LastWriteTime.QuadPart;
    result.available = true;
    return result;
}

// Purpose: Open a source file with mutation/delete sharing denied while parent handles remain pinned.
// Inputs: `path` is a normalized absolute regular-file path and `state` receives all owned handles.
// Outputs: Returns the file identity and appends its handle, or throws after cleaning state through RAII.
SourceFileIdentity open_locked_source(const std::filesystem::path& path, ManifestSourceLockState& state) {
    state.handles = pin_source_parent_chain(windows_regular_path(path).parent_path());
    const auto text = windows_api_path(path);
    windows_detail::HandleOwner handle(CreateFileW(text.c_str(), GENERIC_READ | FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                                                   nullptr, OPEN_EXISTING,
                                                   FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.get() == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        throw SecurityError("cannot lock source file: " + path_diagnostic_utf8(path) + " (Windows error " +
                            std::to_string(error) + ")");
    }
    const auto identity = source_identity_from_handle(handle.get());
    state.handles.push_back(std::move(handle));
    state.final_file_index = state.handles.size() - 1U;
    return identity;
}

// Read attributes without retaining a handle that could prevent later atomic replacement.
SourceFileIdentity observed_target_identity(const std::filesystem::path& target) {
    const auto text = windows_api_path(target);
    const windows_detail::HandleOwner handle(
        CreateFileW(text.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.get() == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            return {};
        }
        throw SecurityError("cannot compare destination file identity: " + path_diagnostic_utf8(target) +
                            " (Windows error " + std::to_string(error) + ")");
    }
    return source_identity_from_handle(handle.get());
}

// Purpose: Compare two source identity snapshots without pathname assumptions.
// Inputs: `expected` comes from manifest construction and `actual` from the locked writer-time object.
// Outputs: Returns true only when object, size, and write timestamp all match.
bool source_identity_matches(const SourceFileIdentity& expected, const SourceFileIdentity& actual) {
    return source_file_id_matches(expected, actual) && expected.size == actual.size &&
           expected.last_write_time == actual.last_write_time;
}
#else
// Use the device and inode for the portable writer's existing-output comparison as well as the byte tally.
SourceFileIdentity observed_regular_identity(const std::filesystem::path& path) {
    struct stat metadata{};
    if (lstat(path.c_str(), &metadata) != 0 || !S_ISREG(metadata.st_mode) || metadata.st_size < 0) {
        return {};
    }
    SourceFileIdentity identity;
    identity.volume_serial = static_cast<std::uint64_t>(metadata.st_dev);
    static_assert(sizeof(metadata.st_ino) <= sizeof(identity.file_id));
    std::memcpy(identity.file_id.data(), &metadata.st_ino, sizeof(metadata.st_ino));
    identity.size = static_cast<std::uint64_t>(metadata.st_size);
    identity.available = true;
    return identity;
}
#endif

struct ManifestOutput {
    std::filesystem::path path;
    SourceFileIdentity identity;
};

// Output types other than regular files still follow the existing traversal and publication rules.
ManifestOutput observe_manifest_output(const std::filesystem::path& output) {
#ifdef _WIN32
    ManifestOutput target{.path = std::filesystem::path(windows_api_path(output)), .identity = {}};
#else
    ManifestOutput target{.path = std::filesystem::absolute(output).lexically_normal(), .identity = {}};
#endif
    std::error_code error;
    const auto status = std::filesystem::symlink_status(target.path, error);
    if (error && error != std::errc::no_such_file_or_directory && error != std::errc::not_a_directory) {
        throw ArchiveError("cannot inspect archive output: " + path_diagnostic_utf8(target.path));
    }
    if (std::filesystem::is_regular_file(status)) {
#ifdef _WIN32
        if (!is_reparse_point(target.path)) {
            target.identity = observed_target_identity(target.path);
        }
#else
        target.identity = observed_regular_identity(target.path);
#endif
    }
    return target;
}

// A path containing a symlink followed by ".." can normalize to the output's spelling while naming a
// different file. For a different spelling, compare the captured object or recheck the current output.
bool matches_output_identity(const ManifestOutput& output, const std::filesystem::path& source,
                             const SourceFileIdentity& identity) {
    if (source_file_id_matches(output.identity, identity)) {
        return true;
    }
    if (source.filename() != output.path.filename() || source.lexically_normal() != output.path) {
        return false;
    }
    return source_file_id_matches(observe_manifest_output(output.path).identity, identity);
}

// A recursive visit can omit the output. An explicit input cannot be silently discarded.
void reject_explicit_output(const std::filesystem::path& path, std::uint32_t depth) {
    if (depth == 0) {
        throw ArchiveError("archive output was explicitly selected as a source: " + path_diagnostic_utf8(path));
    }
}

// Purpose: Recursively add one filesystem path to an archive manifest.
// Inputs: `manifest` receives entries. `path` is the filesystem node, `relative` is its enumerated archive name,
// and `depth` is zero for an explicitly selected source with no supplied archive name. `output` is optional.
// Outputs: Adds directory/file entries and byte totals, or throws on unsupported paths, names, or filesystem errors.
void add_path(Manifest& manifest, const std::filesystem::path& path, std::filesystem::path relative,
              std::uint32_t depth, const ManifestOutput* output) {
    if (depth > kMaxSourceDirectoryDepth) {
        throw ArchiveError("source directory depth exceeds FlitzZip resource limits: " + path_diagnostic_utf8(path));
    }
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec) {
        throw ArchiveError("cannot inspect source path: " + path_diagnostic_utf8(path) + ": " + ec.message());
    }
    if (std::filesystem::is_symlink(status)) {
        throw SecurityError("refusing to archive symbolic link: " + path_diagnostic_utf8(path));
    }
#ifdef _WIN32
    if (is_reparse_point(path)) {
        throw SecurityError("refusing to archive reparse point: " + path_diagnostic_utf8(path));
    }
#endif

    if (depth == 0U) {
        if (std::filesystem::is_regular_file(status)) {
            relative = path.filename();
        } else {
#ifdef _WIN32
            // Keep the drive-root separator when finding the base for the selected folder's name.
            const std::filesystem::path parent(windows_api_path(windows_regular_path(path).parent_path()));
#else
            const auto parent = path.parent_path();
#endif
            relative = std::filesystem::relative(path, parent, ec);
            if (ec) {
                throw ArchiveError("cannot create relative archive path: " + path_diagnostic_utf8(path));
            }
        }
    }

    if (std::filesystem::is_directory(status)) {
        reject_manifest_entry_overflow(manifest, path);
        const auto archive_path = normalize_entry_name(relative) + "/";
        add_manifest_path_bytes(manifest, archive_path);
        manifest.entries.push_back(ManifestEntry{
            .source_path = path,
            .archive_path = archive_path,
            .directory = true,
            .size = 0,
            .identity = {},
        });
        std::vector<std::filesystem::path> children;
        for (const auto& child : std::filesystem::directory_iterator(path)) {
            if (children.size() >= kMaxArchiveEntries) {
                throw ArchiveError("directory fanout exceeds FlitzZip resource limits: " + path_diagnostic_utf8(path));
            }
            children.push_back(child.path());
        }
        std::ranges::sort(children);
        for (const auto& child : children) {
            add_path(manifest, child, relative / child.filename(), depth + 1U, output);
        }
        return;
    }

    if (!std::filesystem::is_regular_file(status)) {
        throw SecurityError("refusing to archive non-regular file: " + path_diagnostic_utf8(path));
    }

    if (output && path == output->path) {
        reject_explicit_output(path, depth);
        return;
    }

    SourceFileIdentity identity;
#ifdef _WIN32
    auto source_state = std::make_shared<ManifestSourceLockState>();
    identity = open_locked_source(path, *source_state);
#else
    identity = observed_regular_identity(path);
#endif
    if (!identity.available)
        throw ArchiveError("cannot capture source file identity: " + path_diagnostic_utf8(path));
    if (output && matches_output_identity(*output, path, identity)) {
        reject_explicit_output(path, depth);
        return;
    }
    reject_manifest_entry_overflow(manifest, path);
    const auto archive_path = normalize_entry_name(relative);
    add_manifest_path_bytes(manifest, archive_path);
    manifest.entries.push_back(ManifestEntry{
        .source_path = path,
        .archive_path = archive_path,
        .directory = false,
        .size = identity.size,
        .identity = identity,
    });
    add_total_file_bytes(manifest, identity.size);
    ++manifest.file_count;
}

// Purpose: Convert source roots into deterministic bounded entries with captured regular-file identities.
// Inputs: `sources` are user-selected paths; reparses and unsupported types are rejected.
// Outputs: Returns sorted manifest metadata or throws before an unsafe or over-budget source is admitted.
Manifest collect_manifest(const std::vector<std::filesystem::path>& sources,
                          const std::filesystem::path* output_archive) {
    if (sources.empty()) {
        throw ArchiveError("at least one source path is required");
    }
    const auto output = output_archive ? observe_manifest_output(*output_archive) : ManifestOutput{};
    Manifest manifest;
    for (const auto& source : sources) {
#ifdef _WIN32
        auto absolute = std::filesystem::path(windows_api_path(source));
        const auto regular = windows_regular_path(absolute);
        // Keep the folder's name when Windows normalization leaves a terminal separator.
        if (regular.has_relative_path() && !regular.has_filename()) {
            auto directory = std::filesystem::path(windows_api_path(regular.parent_path()));
            if (std::filesystem::is_directory(directory)) {
                absolute = std::move(directory);
            }
        }
#else
        std::error_code ec;
        const auto absolute = std::filesystem::absolute(source, ec);
        if (ec) {
            throw ArchiveError("cannot resolve source path: " + path_diagnostic_utf8(source));
        }
#endif
        if (!std::filesystem::exists(absolute)) {
            throw ArchiveError("source path does not exist: " + path_diagnostic_utf8(source));
        }
        add_path(manifest, absolute, {}, 0U, output_archive ? &output : nullptr);
    }
    std::ranges::sort(manifest.entries, [](const ManifestEntry& lhs, const ManifestEntry& rhs) {
        return lhs.archive_path < rhs.archive_path;
    });
    return manifest;
}

}  // namespace

Manifest build_manifest(const std::vector<std::filesystem::path>& sources) {
    return collect_manifest(sources, nullptr);
}

Manifest build_creation_manifest(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive) {
    return collect_manifest(sources, &output_archive);
}

// Purpose: Pin and verify a regular source file before a format writer reopens its pathname.
// Inputs: `entry` is a non-directory manifest entry with captured object identity.
// Outputs: Returns an RAII lock that prevents source/parent replacement and mutation until destroyed, or throws.
ManifestSourceLock lock_manifest_source(const ManifestEntry& entry) {
    if (entry.directory || !entry.identity.available) {
        throw SecurityError("manifest source lock requires a verified regular file");
    }
    auto state = std::make_shared<ManifestSourceLockState>();
#ifdef _WIN32
    const auto actual = open_locked_source(entry.source_path, *state);
    if (!source_identity_matches(entry.identity, actual)) {
        throw SecurityError("source file changed after manifest validation: " +
                            path_diagnostic_utf8(entry.source_path));
    }
    state->identity = actual;
#else
    std::error_code error;
    if (std::filesystem::file_size(entry.source_path, error) != entry.identity.size || error) {
        throw SecurityError("source file changed after manifest validation: " +
                            path_diagnostic_utf8(entry.source_path));
    }
#endif
    return ManifestSourceLock(std::move(state));
}

// Purpose: Pin and verify one regular source file for a complete multi-stage operation.
// Inputs: `path` identifies an existing non-reparse regular file.
// Outputs: Returns its normalized path, exact size, and an RAII lock that prevents mutation or replacement.
PinnedSourceFile pin_source_file(const std::filesystem::path& path) {
    const auto manifest = build_manifest({path});
    if (manifest.entries.size() != 1U || manifest.entries.front().directory) {
        throw SecurityError("source session requires exactly one regular file: " + path_diagnostic_utf8(path));
    }
    const auto& entry = manifest.entries.front();
    return PinnedSourceFile(entry.source_path, entry.size, lock_manifest_source(entry));
}

std::uint64_t PinnedSourceFile::windows_modification_ticks() const noexcept {
#ifdef _WIN32
    if (lock_.state_) {
        return static_cast<std::uint64_t>(lock_.state_->identity.last_write_time);
    }
#endif
    return 0;
}

void PinnedSourceFile::require_held_source_current() const {
    if (!lock_.state_) {
        throw SecurityError("source session is no longer active");
    }
#ifdef _WIN32
    const auto& state = *lock_.state_;
    if (state.handles.size() < 2U || state.final_file_index != state.handles.size() - 1U || !state.identity.available ||
        state.identity.size != size_ || !std::ranges::all_of(state.handles, [](const auto& owner) {
            return owner.get() != nullptr && owner.get() != INVALID_HANDLE_VALUE;
        })) {
        throw SecurityError("held source file role or parent chain is unavailable");
    }
    const auto handle = state.handles[state.final_file_index].get();
    if (!source_identity_matches(state.identity, source_identity_from_handle(handle))) {
        throw SecurityError("held source file identity, size or write time changed");
    }
#else
    throw ArchiveError("exact held source reads are available only in Windows builds");
#endif
}

std::size_t PinnedSourceFile::exact_read_at(std::uint64_t offset, std::span<std::uint8_t> scratch) const {
#ifdef _WIN32
    constexpr std::size_t max_window = 65536U;
    constexpr auto max_offset = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
    if (scratch.empty() || scratch.size() > max_window || offset > size_ || scratch.size() > size_ - offset ||
        offset > max_offset || scratch.size() > max_offset - offset) {
        throw SecurityError("held source read extent");
    }
    require_held_source_current();
    const auto& state = *lock_.state_;
    const auto handle = state.handles[state.final_file_index].get();
    LARGE_INTEGER requested{};
    requested.QuadPart = static_cast<std::int64_t>(offset);
    LARGE_INTEGER observed{};
    if (SetFilePointerEx(handle, requested, &observed, FILE_BEGIN) == 0 || observed.QuadPart != requested.QuadPart) {
        throw SecurityError("held source read position");
    }
    const auto expected = static_cast<DWORD>(scratch.size());
    DWORD count = 0U;
    if (ReadFile(handle, scratch.data(), expected, &count, nullptr) == 0 || count != expected) {
        throw SecurityError("held source exact read failed");
    }
    require_held_source_current();
    return static_cast<std::size_t>(count);
#else
    (void)offset;
    (void)scratch;
    throw ArchiveError("exact held source reads are available only in Windows builds");
#endif
}

#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
void PinnedSourceFile::require_held_empty_eof() const {
    if (size_ != 0U)
        throw SecurityError("held empty source extent refused");
    require_held_source_current();
    const auto& state = *lock_.state_;
    if (state.handles.size() > 513U)
        throw SecurityError("held empty source parent chain bound");
    const auto fixed_root = [&]() {
        const auto root = windows_regular_path(path_).root_path().native();
        const auto letter = [](wchar_t ch) { return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z'); };
        if (root.size() != 3U || !letter(root[0]) || root[1] != L':' || root[2] != L'\\' ||
            GetDriveTypeW(root.c_str()) != DRIVE_FIXED)
            throw SecurityError("held empty source fixed drive refused");
        return root;
    };
    const auto root = fixed_root();

    // Parent roles are the original no-delete held directory handles. Only
    // their identity, type and ordinary attributes are compared; directory
    // times and allocation can legitimately change independently of this file.
    struct Identity {
        std::uint64_t volume{};
        std::array<std::uint8_t, 16U> id{};
        DWORD attributes{};
        DWORD reparse_tag{};
        std::int64_t created{}, written{}, changed{}, allocation{};
        std::uint32_t links{};
        bool operator==(const Identity&) const = default;
    };
    constexpr DWORD rejected = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_OFFLINE |
                               FILE_ATTRIBUTE_VIRTUAL | FILE_ATTRIBUTE_RECALL_ON_OPEN |
                               FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    const auto observe = [&](HANDLE handle, bool directory) {
        FILE_ID_INFO id{};
        FILE_ATTRIBUTE_TAG_INFO tag{};
        FILE_STANDARD_INFO standard{};
        if (GetFileType(handle) != FILE_TYPE_DISK ||
            GetFileInformationByHandleEx(handle, FileIdInfo, &id, sizeof(id)) == 0 ||
            GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &tag, sizeof(tag)) == 0 ||
            GetFileInformationByHandleEx(handle, FileStandardInfo, &standard, sizeof(standard)) == 0 ||
            id.VolumeSerialNumber == 0U || tag.ReparseTag != 0U || (tag.FileAttributes & rejected) != 0U ||
            ((tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) != directory ||
            (standard.Directory != FALSE) != directory || standard.DeletePending != FALSE)
            throw SecurityError("held empty source identity or type refused");
        Identity result{};
        result.volume = id.VolumeSerialNumber;
        std::copy_n(id.FileId.Identifier, result.id.size(), result.id.begin());
        if (std::ranges::all_of(result.id, [](auto byte) { return byte == 0U; }))
            throw SecurityError("held empty source identifier refused");
        result.attributes = tag.FileAttributes;
        result.reparse_tag = tag.ReparseTag;
        if (!directory) {
            FILE_BASIC_INFO basic{};
            if (GetFileInformationByHandleEx(handle, FileBasicInfo, &basic, sizeof(basic)) == 0 ||
                basic.FileAttributes != tag.FileAttributes || standard.NumberOfLinks != 1U ||
                standard.EndOfFile.QuadPart != 0 || standard.AllocationSize.QuadPart < 0)
                throw SecurityError("held empty source regular single-link extent refused");
            result.created = basic.CreationTime.QuadPart;
            result.written = basic.LastWriteTime.QuadPart;
            result.changed = basic.ChangeTime.QuadPart;
            result.allocation = standard.AllocationSize.QuadPart;
            result.links = standard.NumberOfLinks;
        }
        return result;
    };
    const auto snapshot = [&]() {
        std::vector<Identity> result;
        result.reserve(state.handles.size());
        for (std::size_t i = 0U; i < state.handles.size(); ++i)
            result.push_back(observe(state.handles[i].get(), i != state.final_file_index));
        if (!std::ranges::all_of(result, [&](const auto& role) { return role.volume == result.front().volume; }))
            throw SecurityError("held empty source crossed held volume");
        return result;
    };
    const auto before = snapshot();
    const auto handle = state.handles[state.final_file_index].get();
    LARGE_INTEGER zero{}, position{};
    if (SetFilePointerEx(handle, zero, &position, FILE_BEGIN) == 0 || position.QuadPart != 0)
        throw SecurityError("held empty source read position refused");
    std::uint8_t sentinel = 0xa5U;
    DWORD count = MAXDWORD;
    if (ReadFile(handle, &sentinel, 1U, &count, nullptr) == 0 || count != 0U || sentinel != 0xa5U)
        throw SecurityError("held empty source EOF refused");
    require_held_source_current();
    if (fixed_root() != root || snapshot() != before)
        throw SecurityError("held empty source identity changed");
}
#endif

bool PinnedSourceFile::refers_to_same_file(const std::filesystem::path& target) const {
    if (!lock_.state_) {
        throw SecurityError("source session is no longer active");
    }
#ifdef _WIN32
    return source_file_id_matches(lock_.state_->identity, observed_target_identity(target));
#else
    std::error_code error;
    const auto equivalent = std::filesystem::equivalent(path_, target, error);
    if (error && error != std::errc::no_such_file_or_directory) {
        throw SecurityError("cannot compare destination file identity: " + path_diagnostic_utf8(target));
    }
    return equivalent;
#endif
}

}  // namespace flitzzip

#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip {

enum class ArchivePathEncoding { HostCodePage, Utf8 };

enum class PathObject { Missing, Directory, File, ReparsePoint, Other };

// Inspect the final filesystem component without following a link there. Callers establish parent containment.
// Missing components return Missing. Other observation failures throw ArchiveError.
PathObject inspect_path_object(const std::filesystem::path& path);

// Validate the UTF-8 scalar encoding of a bounded archive name. Invalid encodings throw ArchiveError.
void validate_utf8_name(std::string_view text);

struct ArchivePathValidationEntry {
    std::string path;
    bool directory = false;
    ArchivePathEncoding encoding = ArchivePathEncoding::HostCodePage;
};

// Purpose: Validate and normalize an archive entry name without joining it to the host filesystem.
// Inputs: `archive_path` is untrusted metadata from an archive.
// Outputs: Returns a slash-separated relative path key; throws `SecurityError` for traversal, absolute paths, reserved
// names, or invalid Windows path forms.
std::string normalize_archive_path_key(const std::string& archive_path);

// Purpose: Reject archive-wide path collisions before payload decode or extraction can create output.
// Inputs: `entries` contains all archive paths, directory/file kinds, and their declared metadata encodings.
// Outputs: Throws `SecurityError` for duplicate normalized paths or file entries that conflict with descendants.
void validate_archive_path_set(std::span<const ArchivePathValidationEntry> entries);

// Borrowed native-index path descriptors. The referenced strings must remain alive and unchanged for the synchronous
// validation call; no path reference is retained. The owning entry type and its existing callers remain unchanged.
struct BorrowedArchivePathValidationEntry {
    std::reference_wrapper<const std::string> path;
    bool directory = false;
    ArchivePathEncoding encoding = ArchivePathEncoding::HostCodePage;
};
void validate_borrowed_archive_path_set(std::span<const BorrowedArchivePathValidationEntry> entries);

struct ArchiveMaterializationPath {
    std::string_view path;
    ArchivePathEncoding encoding = ArchivePathEncoding::HostCodePage;
};

// Purpose: Before selected filesystem output, reject leading ASCII-space aliases in any shared component prefix.
// Inputs: An already logically validated selected path roster; borrowed names remain alive for the call.
// Outputs: Returns without changing logical names, or throws SecurityError before selected member materialization.
void validate_archive_materialization_paths(std::span<const ArchiveMaterializationPath> entries);

// Purpose: Resolve an archive entry name safely below a destination root.
// Inputs: `destination_root` is the extraction root; `encoding` identifies the archive metadata's character set.
// Outputs: Returns a normalized destination path; throws `SecurityError` for traversal, absolute paths, reserved names,
// or invalid Windows path forms.
std::filesystem::path safe_join_archive_path(const std::filesystem::path& destination_root,
                                             const std::string& archive_path,
                                             ArchivePathEncoding encoding = ArchivePathEncoding::HostCodePage);

// Purpose: Convert a relative filesystem path into a portable archive entry name.
// Inputs: `relative_path` must be relative to the selected source root.
// Outputs: Returns a slash-separated entry name; throws `SecurityError` when the normalized name would be unsafe.
std::string normalize_entry_name(const std::filesystem::path& relative_path);

}  // namespace flitzzip

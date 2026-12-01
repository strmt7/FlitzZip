#pragma once

#include "core/archive.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

// Inspect regular members of an AR archive or Debian package's outer AR container. The selected name encoding
// is applied before path admission. This reads framing and metadata through the synchronous checkpoint.
ArchiveInventory inspect_ar(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                            const ProgressCheckpoint& checkpoint = {});

// Read all physical members and alignment bytes from a pinned AR archive or
// Debian package. Report regular outer member counts and bytes upon completion.
OperationStats verify_ar(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                         const ProgressCallback& progress_callback = {});

// Create an AR archive containing the manifest's regular files. Optional write verification reads the closed private
// archive and checks its member and file-byte counts before replacement. The original progress observer may
// interrupt either phase synchronously. A failed readback leaves the previous destination in place.
OperationStats create_ar_archive(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive, const CompressOptions& options,
                                 const ProgressCallback& progress_callback = {});

// Purpose: Create a Unix AR archive from regular files in one or more source trees.
// Inputs: `sources` are existing filesystem roots, `output_archive` is the destination `.ar`, and `progress_callback`
// receives synchronous progress snapshots. Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError`
// on source, path, or writer failures. A leading symbol-table name fails before output staging; later ordinary
// members and nested files with those basenames remain supported.
OperationStats compress_ar(const std::vector<std::filesystem::path>& sources,
                           const std::filesystem::path& output_archive, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Unix AR archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is an `.ar` file, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns operation
// statistics; throws on malformed AR metadata, unsafe paths, refused overwrite, or verified-file publication failures.
OperationStats extract_ar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract AR with an explicit encoding for unmarked member names.
// Inputs: Archive, destination, overwrite policy, progress callback, and the selected name encoding.
// Outputs: Returns extraction statistics or throws before publishing invalid metadata.
OperationStats extract_ar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

}  // namespace flitzzip

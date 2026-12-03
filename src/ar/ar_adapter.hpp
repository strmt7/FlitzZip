#pragma once

#include "core/archive.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

// Purpose: Inspect regular members of an AR archive or the outer AR container of a Debian package.
// Inputs: `archive_path` names the source. `encoding` applies to unmarked names. Optional `checkpoint` may cancel
// the scan.
// Outputs: Returns admitted member metadata in container order.
ArchiveInventory inspect_ar(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                            const ProgressCheckpoint& checkpoint = {});

// Purpose: Read all physical AR members and their padding without extracting.
// Inputs: `archive_path` names the AR archive or Debian package. `encoding` applies to unmarked names. Optional
// `progress_callback` may cancel the scan.
// Outputs: Returns completed counts for the regular outer members. The reader checks framing and padding.
OperationStats verify_ar(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                         const ProgressCallback& progress_callback = {});

// Purpose: Create an AR archive from the source manifest’s regular files.
// Inputs: `sources` supplies existing input roots and `output_archive` is the final path.
// `options.verify_after_write` requests readback. Optional `progress_callback` may cancel either phase.
// Outputs: Returns archive statistics after publication. Requested readback checks the private file and member
// totals before replacing an existing archive.
OperationStats create_ar_archive(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive, const CompressOptions& options,
                                 const ProgressCallback& progress_callback = {});

// Purpose: Create a Unix AR archive from regular files in one or more source trees.
// Inputs: `sources` are existing filesystem roots, `output_archive` is the destination `.ar`, and `progress_callback`
// receives synchronous progress snapshots.
// Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError`
// on source, path, or writer failures. A leading symbol-table name fails before output staging; later ordinary
// members and nested files with those basenames remain supported.
OperationStats compress_ar(const std::vector<std::filesystem::path>& sources,
                           const std::filesystem::path& output_archive, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Unix AR archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is an `.ar` file, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns operation
// statistics; throws on malformed AR metadata, unsafe paths, refused overwrite, or verified-file publication failures.
OperationStats extract_ar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract AR with an explicit encoding for unmarked member names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow the default overload. `encoding`
// selects how to decode unmarked member names.
// Outputs: Returns extraction statistics or throws before publishing invalid metadata.
OperationStats extract_ar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

}  // namespace flitzzip

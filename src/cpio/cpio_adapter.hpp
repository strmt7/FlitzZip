#pragma once

#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>
#include <istream>
#include <vector>

namespace flitzzip {

class PinnedSourceFile;

// Inspect plain or Gzip-wrapped CPIO using extraction's filename decoding and metadata admission. The optional
// synchronous checkpoint runs during scans. The result reports the validated Gzip wrapper and checked 070702 files.
ArchiveInventory inspect_cpio(const std::filesystem::path& archive_path, bool gzip_wrapped,
                              ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint = {});

// Scan a borrowed decoded CPIO stream at its first record. The result describes
// CPIO entries and member checks. The caller owns the source extent and any
// compression wrapper and must complete its validation before reporting it.
ArchiveInventory inspect_cpio_payload(std::istream& input, ArchivePathEncoding encoding,
                                      const ProgressCheckpoint& checkpoint = {});

// Read the complete CPIO tail of a borrowed pinned source. The containing
// format supplies the outer archive size and owns its progress callback.
ArchiveInventory inspect_cpio_payload_tail(const PinnedSourceFile& source, std::uint64_t offset,
                                           ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint);

// Restore CPIO bytes from a borrowed pinned source at the given physical byte
// offset. The complete tail, including padding, is read before publishing.
// Progress is synchronous. Input bytes describe the entire source file.
OperationStats extract_cpio_payload_tail(const PinnedSourceFile& source, std::uint64_t offset,
                                         const std::filesystem::path& destination, bool overwrite,
                                         const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Read every byte of a plain CPIO archive, check newc metadata and available
// member sums, and report completed file bytes and entries without extraction.
OperationStats verify_cpio(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                           const ProgressCallback& progress_callback = {});

// Read the complete pinned CPIO.GZ source and validate its paths, available
// CPIO member sums and every Gzip trailer without creating extraction targets.
OperationStats verify_cpio_gzip(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                                const ProgressCallback& progress_callback = {});

// Create plain or Gzip-wrapped CPIO from a manifest captured before staging. Optional write verification reads
// the closed private archive, checks the expected file bytes and entry totals, and precedes publication. Gzip uses
// the requested compression level. The original progress observer may interrupt either phase synchronously.
OperationStats create_cpio_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                              const std::filesystem::path& output_archive, const CompressOptions& options,
                              const ProgressCallback& progress_callback = {});

// Purpose: Create a portable SVR4 new ASCII CPIO archive from files/directories.
// Inputs: `sources` are existing filesystem roots, `output_archive` is the destination `.cpio`, and `progress_callback`
// receives synchronous progress snapshots. Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError`
// on source, path, or writer failures.
OperationStats compress_cpio(const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive,
                             const ProgressCallback& progress_callback = {});

// Purpose: Create a Gzip-compressed SVR4 new ASCII CPIO archive from files/directories.
// Inputs: `sources` are existing filesystem roots, `output_archive` is the destination `.cpio.gz`/`.cpgz`,
// `compression_level` is a miniz 1-9 level, and `progress_callback` receives synchronous progress snapshots. Outputs:
// Returns operation statistics; throws `ArchiveError`/`SecurityError` on source, path, CPIO writer, or Gzip writer
// failures.
OperationStats compress_cpio_gzip(const std::vector<std::filesystem::path>& sources,
                                  const std::filesystem::path& output_archive,
                                  int compression_level = kDefaultCompressionLevel,
                                  const ProgressCallback& progress_callback = {});

// Purpose: Extract a SVR4 new ASCII CPIO archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a `.cpio` file, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns operation
// statistics; throws on malformed CPIO metadata, unsafe paths, special files, refused overwrite, or verified-file
// publication failures.
OperationStats extract_cpio(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                            bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Gzip-compressed SVR4 new ASCII CPIO archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a `.cpio.gz`/`.cpgz` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns
// operation statistics; throws on malformed Gzip/CPIO metadata, unsafe paths, special files, refused overwrite, or
// verified-file publication failures.
OperationStats extract_cpio_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract CPIO with an explicit encoding for unmarked member names.
// Inputs: Archive, destination, overwrite policy, progress callback, and the selected name encoding.
// Outputs: Returns extraction statistics or throws before publishing invalid metadata.
OperationStats extract_cpio(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                            bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Purpose: Extract CPIO.GZ using the same explicit name encoding in both stream passes.
// Inputs: Archive, destination, overwrite policy, progress callback, and the selected name encoding.
// Outputs: Returns extraction statistics or throws on invalid or inconsistent metadata.
OperationStats extract_cpio_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback,
                                 ArchivePathEncoding encoding);

}  // namespace flitzzip

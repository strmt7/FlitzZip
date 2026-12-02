#pragma once

#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

// Unmarked USTAR fields and GNU long names traditionally use the host code page.
// A PAX path keeps its declared charset independently of this fallback.
inline constexpr auto kDefaultTarNameEncoding = ArchivePathEncoding::HostCodePage;

// Inventory a pinned TAR or one of its supported filtered streams without creating output.
// Checkpoints sample foreground metadata and filter work synchronously. Finish validates the compression stream.
ArchiveInventory inspect_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                             const ProgressCheckpoint& checkpoint = {},
                             ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Read the complete pinned input and validate TAR headers, metadata and extent.
// This also finishes the wrapper for each supported compressed TAR format.
OperationStats verify_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                          const ProgressCallback& progress_callback = {},
                          ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Verify TAR records and the compression wrapper in one pass. Accepts the five supported compressed TAR formats.
// The original observer may cancel during scanning or finish, and completion follows all checks on the pinned input.
OperationStats verify_filtered_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                                   const ProgressCallback& progress_callback = {},
                                   ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Create plain TAR, TAR.GZ, TAR.BZ2 or TAR.ZST from one manifest. The selected
// level applies to compressed writers. Requested readback checks the private
// archive and its totals before replacement and borrows the original observer.
OperationStats create_tar_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive, const CompressOptions& options,
                             const ProgressCallback& progress_callback = {});

// Purpose: Create an uncompressed POSIX TAR archive with FlitzZip source-path validation.
// Inputs: `sources` are existing files/directories, `output_archive` is the destination TAR path, and
// `progress_callback` receives synchronous progress snapshots. Outputs: Returns operation statistics; throws
// `ArchiveError`/`SecurityError` on source, path, or TAR writer failures.
OperationStats compress_tar(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive,
                            const ProgressCallback& progress_callback = {});

// Purpose: Create a Gzip-compressed POSIX TAR archive with in-process streaming compression.
// Inputs: `sources` are existing files/directories, `output_archive` is the destination `.tar.gz`/`.tgz`,
// `compression_level` is a miniz 1-9 level, and `progress_callback` receives synchronous progress snapshots. Outputs:
// Returns operation statistics; throws `ArchiveError`/`SecurityError` on source, path, TAR writer, or Gzip writer
// failures.
OperationStats compress_tar_gzip(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive,
                                 int compression_level = kDefaultCompressionLevel,
                                 const ProgressCallback& progress_callback = {});

// Purpose: Create a Bzip2-compressed POSIX TAR archive with in-process streaming compression.
// Inputs: `sources` are existing files/directories, `output_archive` is the destination `.tar.bz2`/`.tbz2`,
// `compression_level` is a libbzip2 1-9 block-size level, and `progress_callback` receives synchronous progress
// snapshots. Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError` on source, path, TAR writer,
// or Bzip2 writer failures.
OperationStats compress_tar_bzip2(const std::vector<std::filesystem::path>& sources,
                                  const std::filesystem::path& output_archive,
                                  int compression_level = kDefaultCompressionLevel,
                                  const ProgressCallback& progress_callback = {});

// Purpose: Create a Zstandard-compressed POSIX TAR archive with in-process streaming compression.
// Inputs: `sources` are existing files/directories, `output_archive` is the destination `.tar.zst`/`.tzst`,
// `compression_level` is a Zstandard compression level, and `progress_callback` receives synchronous progress
// snapshots. Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError` on source, path, TAR writer,
// or Zstandard writer failures.
OperationStats compress_tar_zstd(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive,
                                 int compression_level = kDefaultCompressionLevel,
                                 const ProgressCallback& progress_callback = {});

// Restore any supported TAR transport using one explicit unmarked-name policy in admission and extraction.
// The legacy per-format entry points below retain their original callback signatures and default policy.
OperationStats extract_tar_as(ArchiveFormat format, const std::filesystem::path& archive_path,
                              const std::filesystem::path& destination, bool overwrite,
                              const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding);

// Purpose: Extract an uncompressed TAR archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is the TAR file, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns operation
// statistics; throws on malformed TAR data, unsafe entry paths, refused overwrite, or verified-file publication
// failures.
OperationStats extract_tar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Gzip-compressed POSIX TAR archive with two-pass stream validation.
// Inputs: `archive_path` is the `.tar.gz`/`.tgz` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns
// operation statistics; throws on malformed Gzip/TAR data, unsafe entry paths, refused overwrite, or verified-file
// publication failures.
OperationStats extract_tar_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Bzip2-compressed POSIX TAR archive with two-pass stream validation.
// Inputs: `archive_path` is the `.tar.bz2`/`.tbz2` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns
// operation statistics; throws on malformed Bzip2/TAR data, unsafe entry paths, refused overwrite, or verified-file
// publication failures.
OperationStats extract_tar_bzip2(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract an XZ-compressed POSIX TAR archive with two-pass stream validation.
// Inputs: `archive_path` is the `.tar.xz`/`.txz` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns
// operation statistics; throws on malformed XZ/TAR data, unsafe entry paths, refused overwrite, or verified-file
// publication failures.
OperationStats extract_tar_xz(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                              bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract a lzip-compressed POSIX TAR archive with two-pass stream validation.
// Inputs: `archive_path` is the `.tar.lz`/`.tlz` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns
// operation statistics; throws on malformed lzip/TAR data, unsafe entry paths, refused overwrite, or verified-file
// publication failures.
OperationStats extract_tar_lzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Zstandard-compressed POSIX TAR archive with two-pass stream validation.
// Inputs: `archive_path` is the `.tar.zst`/`.tzst` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns
// operation statistics; throws on malformed Zstandard/TAR data, unsafe entry paths, refused overwrite, or verified-file
// publication failures.
OperationStats extract_tar_zstd(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

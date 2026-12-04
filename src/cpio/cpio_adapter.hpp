#pragma once

#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>
#include <istream>
#include <vector>

namespace flitzzip {

class PinnedSourceFile;
struct ExtractionDestination;

// Purpose: Inspect plain or Gzip-wrapped CPIO without extracting.
// Inputs: `archive_path` names the source, `gzip_wrapped` selects its transport, and `encoding` decodes unmarked
// names. Optional `checkpoint` may cancel metadata or wrapper work.
// Outputs: Returns admitted members, checked 070702 file counts, and the wrapper result for Gzip.
ArchiveInventory inspect_cpio(const std::filesystem::path& archive_path, bool gzip_wrapped,
                              ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint = {});

// Purpose: Inspect a decoded CPIO stream at its first record.
// Inputs: `input` is a borrowed decoded stream positioned at the first header. `encoding` applies to unmarked
// names. Optional `checkpoint` may cancel the scan.
// Outputs: Returns CPIO member metadata and checks. The caller owns and validates the remaining source extent and
// any wrapper before reporting complete readback.
ArchiveInventory inspect_cpio_payload(std::istream& input, ArchivePathEncoding encoding,
                                      const ProgressCheckpoint& checkpoint = {});

// Purpose: Read the complete CPIO tail of a pinned container.
// Inputs: `source` is borrowed for this call and `offset` is a physical byte position of the first CPIO header.
// `encoding` and `checkpoint` follow `inspect_cpio_payload`.
// Outputs: Returns member metadata and checks. The caller supplies the outer archive size for its own report.
ArchiveInventory inspect_cpio_payload_tail(const PinnedSourceFile& source, std::uint64_t offset,
                                           ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint);

// Purpose: Validate and restore the complete CPIO tail of a pinned container.
// Inputs: `source` is borrowed. `offset` is the first header’s physical byte offset. `destination`, `overwrite`,
// `progress_callback`, and `encoding` control the restore.
// Outputs: Returns restore statistics after validation of the tail and padding, then publication. `input_bytes`
// describes the whole source file.
OperationStats extract_cpio_payload_tail(const PinnedSourceFile& source, std::uint64_t offset,
                                         const std::filesystem::path& destination, bool overwrite,
                                         const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Purpose: Restore an embedded CPIO tail with the caller's directory publication context.
// Inputs: `source`, `offset`, `progress_callback`, and `encoding` follow `extract_cpio_payload_tail`.
// `output` supplies the restore destination, overwrite policy and active staged publication when present.
// Outputs: Returns payload statistics after publishing files and handing off explicit directory dates.
OperationStats extract_cpio_tail_in_context(const PinnedSourceFile& source, std::uint64_t offset,
                                            const ExtractionDestination& output,
                                            const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Purpose: Read back a plain CPIO archive without extraction.
// Inputs: `archive_path` names the source, `encoding` decodes unmarked names, and optional `progress_callback` may
// cancel.
// Outputs: Returns completed file bytes and entry counts after reading the whole source and checking newc metadata
// and available member sums.
OperationStats verify_cpio(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                           const ProgressCallback& progress_callback = {});

// Purpose: Read back a Gzip-wrapped CPIO archive without extraction.
// Inputs: `archive_path`, `encoding`, and `progress_callback` follow `verify_cpio`.
// Outputs: Returns completed file bytes and entries after CPIO admission, member checks, and validation of every
// Gzip trailer.
OperationStats verify_cpio_gzip(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                                const ProgressCallback& progress_callback = {});

// Purpose: Create plain or Gzip-wrapped CPIO from a captured filesystem manifest.
// Inputs: `format` selects the writer and `sources` supplies the input roots. `output_archive` is the final path.
// `options` carries readback and Gzip effort. Optional `progress_callback` may cancel either phase.
// Outputs: Returns archive statistics after publication. Requested readback checks the closed private archive and
// expected totals before replacement.
OperationStats create_cpio_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                              const std::filesystem::path& output_archive, const CompressOptions& options,
                              const ProgressCallback& progress_callback = {});

// Purpose: Create a portable SVR4 new ASCII CPIO archive from files/directories.
// Inputs: `sources` are existing filesystem roots, `output_archive` is the destination `.cpio`, and `progress_callback`
// receives synchronous progress snapshots.
// Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError`
// on source, path, or writer failures.
OperationStats compress_cpio(const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive,
                             const ProgressCallback& progress_callback = {});

// Purpose: Create a Gzip-compressed SVR4 new ASCII CPIO archive from files/directories.
// Inputs: `sources` are existing filesystem roots, `output_archive` is the destination `.cpio.gz`/`.cpgz`,
// `compression_level` is a miniz 1-9 level, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns operation statistics; throws `ArchiveError`/`SecurityError` on source, path, CPIO writer, or Gzip
// writer failures.
OperationStats compress_cpio_gzip(const std::vector<std::filesystem::path>& sources,
                                  const std::filesystem::path& output_archive,
                                  int compression_level = kDefaultCompressionLevel,
                                  const ProgressCallback& progress_callback = {});

// Purpose: Extract a SVR4 new ASCII CPIO archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a `.cpio` file, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns operation
// statistics; throws on malformed CPIO metadata, unsafe paths, special files, refused overwrite, or verified-file
// publication failures.
OperationStats extract_cpio(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                            bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract a Gzip-compressed SVR4 new ASCII CPIO archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a `.cpio.gz`/`.cpgz` file, `destination` is the extraction root, `overwrite` allows
// existing targets only when true, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns
// operation statistics; throws on malformed Gzip/CPIO metadata, unsafe paths, special files, refused overwrite, or
// verified-file publication failures.
OperationStats extract_cpio_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract CPIO with an explicit encoding for unmarked member names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow the default overload. `encoding`
// selects how to decode unmarked member names.
// Outputs: Returns extraction statistics or throws before publishing invalid metadata.
OperationStats extract_cpio(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                            bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Purpose: Extract CPIO.GZ using the same explicit name encoding in both stream passes.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow the default overload. `encoding`
// selects how to decode unmarked member names.
// Outputs: Returns extraction statistics or throws on invalid or inconsistent metadata.
OperationStats extract_cpio_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback,
                                 ArchivePathEncoding encoding);

// Purpose: Restore plain CPIO with the caller's directory publication context.
// Inputs: `archive_path`, `progress_callback`, and `encoding` follow `extract_cpio`.
// `output` supplies the restore destination, overwrite policy and active staged publication when present.
// Outputs: Returns statistics after publishing files and handing off explicit directory dates.
OperationStats extract_cpio_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                       const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Purpose: Restore Gzip-wrapped CPIO with the caller's directory publication context.
// Inputs: `archive_path`, `output`, `progress_callback`, and `encoding` follow `extract_cpio_in_context`.
// Outputs: Returns statistics after finishing the Gzip stream and handing off explicit directory dates.
OperationStats extract_cpio_gzip_in_context(const std::filesystem::path& archive_path,
                                            const ExtractionDestination& output,
                                            const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

}  // namespace flitzzip

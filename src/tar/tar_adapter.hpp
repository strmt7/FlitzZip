#pragma once

#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

struct ExtractionDestination;

// Unmarked USTAR fields and GNU long names traditionally use the host code page.
// A PAX path keeps its declared charset independently of this fallback.
inline constexpr auto kDefaultTarNameEncoding = ArchivePathEncoding::HostCodePage;

// Purpose: Inspect a plain or supported compressed TAR without writing output.
// Inputs: `archive_path` names the source and `format` selects the stream. `unmarked_encoding` applies to names
// without a declared charset. Optional `checkpoint` may cancel metadata or wrapper processing.
// Outputs: Returns admitted inventory metadata. Compressed inputs also complete wrapper validation.
ArchiveInventory inspect_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                             const ProgressCheckpoint& checkpoint = {},
                             ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Purpose: Read back a plain or supported compressed TAR.
// Inputs: `archive_path`, `format`, and `unmarked_encoding` follow `inspect_tar`. Optional `progress_callback` may
// cancel scanning and final verification.
// Outputs: Returns completed byte and member counts after validating headers, payload extents, and any wrapper.
// Archive, decoder, and callback failures throw.
OperationStats verify_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                          const ProgressCallback& progress_callback = {},
                          ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Purpose: Read back one of the five supported compressed TAR transports.
// Inputs: `archive_path`, `progress_callback`, and `unmarked_encoding` follow `verify_tar`. `format` selects a wrapper.
// Outputs: Returns the same statistics as `verify_tar`. Plain TAR and unsupported wrappers throw.
OperationStats verify_filtered_tar(const std::filesystem::path& archive_path, ArchiveFormat format,
                                   const ProgressCallback& progress_callback = {},
                                   ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Purpose: Create plain TAR, TAR.GZ, TAR.BZ2, or TAR.ZST from one manifest.
// Inputs: `format` selects the writer. `sources` supplies existing input roots and `output_archive` is the final path.
// `options` carries readback policy and, for compressed writers, the numeric effort. `progress_callback` is optional.
// Outputs: Returns archive statistics after publication. Requested readback verifies private bytes and manifest totals
// before replacement. An earlier failure preserves the previous output.
OperationStats create_tar_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive, const CompressOptions& options,
                             const ProgressCallback& progress_callback = {});

// Purpose: Create plain TAR with the default write-verification policy.
// Inputs: `sources`, `output_archive`, and `progress_callback` follow `create_tar_as`.
// Outputs: Uses the publication and failure contract of `create_tar_as`.
OperationStats compress_tar(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive,
                            const ProgressCallback& progress_callback = {});

// Purpose: Create TAR.GZ with the default write-verification policy.
// Inputs: `sources`, `output_archive`, and `progress_callback` follow `create_tar_as`.
// `compression_level` is a Miniz level from 1 to 9.
// Outputs: Uses the publication and failure contract of `create_tar_as`.
OperationStats compress_tar_gzip(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive,
                                 int compression_level = kDefaultCompressionLevel,
                                 const ProgressCallback& progress_callback = {});

// Purpose: Create TAR.BZ2 with the default write-verification policy.
// Inputs: `sources`, `output_archive`, and `progress_callback` follow `create_tar_as`.
// `compression_level` is a libbzip2 block-size level from 1 to 9.
// Outputs: Uses the publication and failure contract of `create_tar_as`.
OperationStats compress_tar_bzip2(const std::vector<std::filesystem::path>& sources,
                                  const std::filesystem::path& output_archive,
                                  int compression_level = kDefaultCompressionLevel,
                                  const ProgressCallback& progress_callback = {});

// Purpose: Create TAR.ZST with the default write-verification policy.
// Inputs: `sources`, `output_archive`, and `progress_callback` follow `create_tar_as`.
// `compression_level` is a product effort from 1 to 9.
// Outputs: Uses the publication and failure contract of `create_tar_as`.
OperationStats compress_tar_zstd(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive,
                                 int compression_level = kDefaultCompressionLevel,
                                 const ProgressCallback& progress_callback = {});

// Purpose: Restore a plain or supported compressed TAR using one filename policy throughout.
// Inputs: `format` selects the reader and `archive_path` names the source. `destination` and `overwrite` select
// the output root and replacement policy. `progress_callback` may cancel. `unmarked_encoding` handles unmarked names.
// Outputs: Returns extraction statistics. Previously published members can remain after a failure.
// Compressed readers complete a validation pass before output writes start.
OperationStats extract_tar_as(ArchiveFormat format, const std::filesystem::path& archive_path,
                              const std::filesystem::path& destination, bool overwrite,
                              const ProgressCallback& progress_callback, ArchivePathEncoding unmarked_encoding);

// Purpose: Restore TAR files and modification times through direct or staged publication.
// Inputs: `format`, `archive_path`, `progress_callback`, and `unmarked_encoding` follow `extract_tar_as`.
// `output` owns the destination policy and may borrow an active transaction for the private extraction root.
// Outputs: Returns completed archive statistics. Applies directory times after direct restore or transfers them
// to the active transaction for final publication. Propagates read, metadata and cancellation errors.
OperationStats extract_tar_in_context(ArchiveFormat format, const std::filesystem::path& archive_path,
                                      const ExtractionDestination& output, const ProgressCallback& progress_callback,
                                      ArchivePathEncoding unmarked_encoding);

// Purpose: Restore plain TAR with the default policy for unmarked names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_tar_as`.
// Outputs: Uses the publication and failure contract of `extract_tar_as`.
OperationStats extract_tar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore TAR.GZ with the default policy for unmarked names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_tar_as`.
// Outputs: Uses the publication and failure contract of `extract_tar_as`.
OperationStats extract_tar_gzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore TAR.BZ2 with the default policy for unmarked names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_tar_as`.
// Outputs: Uses the publication and failure contract of `extract_tar_as`.
OperationStats extract_tar_bzip2(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore TAR.XZ with the default policy for unmarked names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_tar_as`.
// Outputs: Uses the publication and failure contract of `extract_tar_as`.
OperationStats extract_tar_xz(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                              bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore TAR.LZ with the default policy for unmarked names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_tar_as`.
// Outputs: Uses the publication and failure contract of `extract_tar_as`.
OperationStats extract_tar_lzip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore TAR.ZST with the default policy for unmarked names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_tar_as`.
// Outputs: Uses the publication and failure contract of `extract_tar_as`.
OperationStats extract_tar_zstd(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

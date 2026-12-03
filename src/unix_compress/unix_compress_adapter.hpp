#pragma once

#include "core/archive.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

enum class UnixCompressAlignment { Automatic, Standard, FlitzZipLegacy };

// Purpose: Create a standard Unix Compress stream.
// Inputs: `sources` must contain one regular file and `output_archive` is the final `.Z` path.
// `options.verify_after_write` requests readback. `progress_callback` is optional.
// Outputs: Returns archive statistics after publication. Readback compares physical and decoded lengths before
// replacing an existing archive.
OperationStats create_unix_compress_archive(const std::vector<std::filesystem::path>& sources,
                                            const std::filesystem::path& output_archive, const CompressOptions& options,
                                            const ProgressCallback& progress_callback = {});

// Purpose: Create a single-file Unix Compress `.Z` stream with bounded in-process LZW.
// Inputs: `source_file` is an existing regular file, `output_archive` is the destination `.Z`, and `progress_callback`
// receives synchronous progress through the checkpoint after the staged archive closes. Observer failure before
// publication leaves the existing target intact.
// Outputs: Returns operation statistics or propagates failure.
OperationStats compress_unix_compress_file(const std::filesystem::path& source_file,
                                           const std::filesystem::path& output_archive,
                                           const ProgressCallback& progress_callback = {});

// Purpose: Create a single-file Unix Compress `.Z` stream from exactly one source path.
// Inputs: `sources` must contain one existing regular file, `output_archive` is the destination `.Z`, and
// `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns operation statistics; throws when the
// source set is empty, has multiple paths, or is not a regular file.
OperationStats compress_unix_compress(const std::vector<std::filesystem::path>& sources,
                                      const std::filesystem::path& output_archive,
                                      const ProgressCallback& progress_callback = {});

// Purpose: Read back a Unix Compress stream without extracting.
// Inputs: `archive_path` names the source. `alignment` follows `extract_unix_compress_with_alignment`. Optional
// `observer` may cancel decoding.
// Outputs: Returns physical bytes including the header and decoded bytes for one logical member. Unix Compress
// supplies no payload checksum or declared decoded length.
OperationStats verify_unix_compress(const std::filesystem::path& archive_path,
                                    UnixCompressAlignment alignment = UnixCompressAlignment::Automatic,
                                    const ProgressCallback& observer = {});

// Purpose: Extract a single-member Unix Compress `.Z` stream with path-safe publication.
// Inputs: `archive_path` is the `.Z` stream, `destination` is the extraction root, `overwrite` controls replacement,
// and `progress_callback` receives synchronous progress through the checkpoint after the staged file closes.
// Outputs: Returns operation statistics or propagates failure. Private output is cleaned up if publication fails.
OperationStats extract_unix_compress_file(const std::filesystem::path& archive_path,
                                          const std::filesystem::path& destination, bool overwrite,
                                          const ProgressCallback& progress_callback = {});

// Purpose: Restore a Unix Compress stream with an explicit or automatic layout.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow `extract_unix_compress_file`.
// `alignment` selects standard or historical bit packing, or automatic detection.
// Outputs: Returns extraction statistics. Automatic mode refuses an ambiguous layout. The legacy mode accepts the
// historical 16-bit block-mode writer.
OperationStats extract_unix_compress_with_alignment(const std::filesystem::path& archive_path,
                                                    const std::filesystem::path& destination, bool overwrite,
                                                    UnixCompressAlignment alignment,
                                                    const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

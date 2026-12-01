#pragma once

#include "core/archive.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

enum class UnixCompressAlignment { Automatic, Standard, FlitzZipLegacy };

// Create a standard Unix Compress stream from one regular file. Checked creation decodes the closed private
// archive and compares its physical and decoded byte lengths before replacement.
OperationStats create_unix_compress_archive(const std::vector<std::filesystem::path>& sources,
                                            const std::filesystem::path& output_archive, const CompressOptions& options,
                                            const ProgressCallback& progress_callback = {});

// Purpose: Create a single-file Unix Compress `.Z` stream with bounded in-process LZW.
// Inputs: `source_file` is an existing regular file, `output_archive` is the destination `.Z`, and `progress_callback`
// receives synchronous progress through the checkpoint after the staged archive closes. Observer failure before
// publication leaves the existing target intact. Outputs: Returns operation statistics or propagates failure.
OperationStats compress_unix_compress_file(const std::filesystem::path& source_file,
                                           const std::filesystem::path& output_archive,
                                           const ProgressCallback& progress_callback = {});

// Purpose: Create a single-file Unix Compress `.Z` stream from exactly one source path.
// Inputs: `sources` must contain one existing regular file, `output_archive` is the destination `.Z`, and
// `progress_callback` receives synchronous progress snapshots. Outputs: Returns operation statistics; throws when the
// source set is empty, has multiple paths, or is not a regular file.
OperationStats compress_unix_compress(const std::vector<std::filesystem::path>& sources,
                                      const std::filesystem::path& output_archive,
                                      const ProgressCallback& progress_callback = {});

// Decode the pinned stream without creating a destination. Automatic layout selection follows extraction.
// Counts include the header and one logical entry. Unix Compress stores no payload checksum or decoded length.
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

// Select an explicit layout when the same bytes admit distinct standard and historical interpretations.
// FlitzZipLegacy accepts the historical block-mode 16-bit writer's layout. Automatic fails closed on ambiguity.
OperationStats extract_unix_compress_with_alignment(const std::filesystem::path& archive_path,
                                                    const std::filesystem::path& destination, bool overwrite,
                                                    UnixCompressAlignment alignment,
                                                    const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

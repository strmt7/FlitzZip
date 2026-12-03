#pragma once

#include "core/archive.hpp"

#include <filesystem>
#include <vector>

namespace flitzzip {

// Create a standard ZIP from existing files or directories at miniz level 1–9.
// The synchronous observer sees completed entries after the private ZIP closes.
// Optional readback then verifies that ZIP before publication. A prepublication
// failure, including a callback exception, preserves the existing destination.
OperationStats compress_zip(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive,
                            int compression_level = kDefaultCompressionLevel,
                            const ProgressCallback& progress_callback = {}, bool verify_after_write = false);

// Return admitted central and local header metadata from a pinned ZIP or ZIPX without decoding payloads.
ArchiveInventory inspect_zip(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Validate ZIP metadata, decoded lengths and CRCs without creating extraction files.
// The synchronous observer can cancel while preparing metadata or consuming bounded
// decoded windows. Unsupported entries, invalid ZIP data and callback failures throw.
OperationStats verify_zip(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Extract verified ZIP members to `destination`. Replacing a regular file requires
// `overwrite`. The synchronous observer can cancel during metadata and decoded
// windows. The final snapshot counts members already published to this destination.
// Archive, overwrite, publication and callback failures propagate. Previously
// published members remain in the destination if a later step throws.
OperationStats extract_zip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

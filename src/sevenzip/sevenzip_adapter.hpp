#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

class DirectoryPublishTransaction;

// Inventory a pinned 7z archive using the bounded metadata reader. Checkpoints may cancel before a result returns.
// Compressed headers are admitted by the SDK. Member payloads are left unchecked.
ArchiveInventory inspect_7z(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Decode every regular member from a pinned 7z archive and check its size and any CRC supplied by the format.
// The observer may cancel during metadata admission or decoding. The verifier creates no extraction output.
OperationStats verify_7z(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract files from a 7z archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a 7z archive, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives extraction progress snapshots. Outputs: Returns operation
// statistics; throws on malformed 7z metadata, unsafe paths, unsupported 7z features, refused overwrite, decode
// failure, or verified-file publication failure.
OperationStats extract_7z(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback = {});

// Decode and validate once into the exact staging directory of a live transaction.
// The caller owns the transaction and may merge the private files after every member validates.
OperationStats extract_7z_staged(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 const DirectoryPublishTransaction& staging,
                                 const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

// Inventory the primary ISO 9660 directory records of a pinned image. Checkpoints may interrupt metadata reads.
// Reuses extraction's extent and name admission and leaves member payloads unchecked.
ArchiveInventory inspect_iso(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Read the entire pinned image after admitting its single-volume primary directory tree.
// Input bytes include padding and trailers. Output bytes sum regular-file sizes, including shared extents.
// Verification performs no writes. Basic ISO 9660 has no per-file checksum.
OperationStats verify_iso(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract a basic ISO 9660 image with FlitzZip path-safety checks.
// Inputs: `archive_path` is an ISO 9660 image, `destination` is the extraction root, `overwrite` allows existing
// targets only when true, and `progress_callback` receives synchronous progress snapshots. Outputs: Returns operation
// statistics; throws on malformed ISO metadata, unsafe paths, unsupported interleaving/multi-extent records, refused
// overwrite, or verified-file publication failures.
OperationStats extract_iso(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

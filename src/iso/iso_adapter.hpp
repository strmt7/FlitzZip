#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

struct ExtractionDestination;

// Purpose: Inventory an image’s primary ISO 9660 directory records.
// Inputs: `archive_path` names the image to pin. Optional `checkpoint` may cancel metadata reads.
// Outputs: Returns admitted directory entries, names, and extents. Use `verify_iso` to read payload extents.
ArchiveInventory inspect_iso(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Read the entire pinned image after admitting its single-volume primary directory tree.
// Inputs: `archive_path` names the image and optional `progress_callback` may cancel the read.
// Outputs: Returns physical bytes including padding and trailers, and the sum of regular-file sizes including
// shared extents. The operation reads the image without extracting files.
OperationStats verify_iso(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract a basic ISO 9660 image with FlitzZip path-safety checks.
// Inputs: `archive_path` is an ISO 9660 image, `destination` is the extraction root, `overwrite` allows existing
// targets only when true, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns operation
// statistics; throws on malformed ISO metadata, unsafe paths, unsupported interleaving/multi-extent records, refused
// overwrite, or verified-file publication failures.
OperationStats extract_iso(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore an ISO primary tree and its recording times using the selected publication context.
// Inputs: `archive_path` and `progress_callback` follow `extract_iso`. `output` supplies the destination,
// overwrite policy and active staged publication transaction when present.
// Outputs: Returns completed archive statistics and hands off explicit directory dates for final publication.
OperationStats extract_iso_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback);

}  // namespace flitzzip

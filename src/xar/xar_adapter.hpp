#pragma once

#include "core/archive.hpp"
#include "core/progress.hpp"

#include <filesystem>

namespace flitzzip {

// Inventory the XAR TOC and declared payload extents after validating its
// declared checksum. Checkpoints can cancel bounded TOC reading and admission.
ArchiveInventory inspect_xar(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Drain the same pinned TOC and payload validation used before extraction.
// Check lengths, zlib stream integrity and any supported archived/decoded
// file digests. The observer may cancel. Verification creates no destination.
OperationStats verify_xar(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract files from a XAR archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a XAR archive, `destination` is the extraction root, `overwrite` allows existing targets
// only when true. The synchronous observer receives zero-counter validation checkpoints before destination writes
// and decoded-byte progress during extraction. An observer exception propagates, with uncommitted output cleaned up.
// Outputs: Returns operation statistics or throws on malformed/unsupported input or failed verified publication.
OperationStats extract_xar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

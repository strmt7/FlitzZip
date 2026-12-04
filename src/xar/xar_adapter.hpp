#pragma once

#include "core/archive.hpp"
#include "core/progress.hpp"

#include <filesystem>

namespace flitzzip {

struct ExtractionDestination;

// Purpose: Inventory the XAR table of contents and declared payload extents.
// Inputs: `archive_path` names the source and optional `checkpoint` may cancel the bounded metadata read.
// Outputs: Returns admitted metadata after validating the declared table-of-contents checksum.
ArchiveInventory inspect_xar(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Read back the XAR payloads without creating output.
// Inputs: `archive_path` names the source and optional `progress_callback` may cancel validation.
// Outputs: Returns completed readback statistics after checking the table of contents, lengths, zlib streams, and
// supported archived or decoded file digests.
OperationStats verify_xar(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract files from a XAR archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a XAR archive, `destination` is the extraction root, `overwrite` allows existing targets
// only when true. Optional `progress_callback` receives zero-counter validation checkpoints before destination writes
// and decoded-byte progress during extraction. Observer exceptions propagate and uncommitted output is cleaned up.
// Outputs: Returns operation statistics or throws on malformed/unsupported input or failed verified publication.
OperationStats extract_xar(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore XAR contents and modification times using the selected publication context.
// Inputs: `archive_path` and `progress_callback` follow `extract_xar`. `destination` supplies the path,
// overwrite policy and active staged publication transaction when present.
// Outputs: Returns completed archive statistics and hands off explicit directory dates for final publication.
OperationStats extract_xar_in_context(const std::filesystem::path& archive_path,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback);

}  // namespace flitzzip

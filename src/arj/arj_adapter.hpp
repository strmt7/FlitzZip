#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

struct ExtractionDestination;

// Purpose: Read back supported stored entries in a single-volume ARJ archive.
// Inputs: `archive_path` names the source to pin. Optional `progress_callback` may cancel synchronously.
// Outputs: Returns member counts and bytes after checking headers and stored payload CRCs.
OperationStats verify_arj(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract a bounded ARJ archive subset with FlitzZip path-safety checks.
// Inputs: `archive_path` is an `.arj` archive, `destination` is the extraction root, `overwrite` allows existing
// targets only when true, and `progress_callback` receives synchronous progress snapshots.
// Outputs: Returns operation
// statistics; throws on malformed ARJ metadata, unsupported compression methods, unsafe paths, CRC mismatch, refused
// overwrite, or verified-file publication failures.
OperationStats extract_arj(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore stored ARJ entries and DOS modification dates through the selected publication context.
// Inputs: `archive_path` and `progress_callback` follow `extract_arj`. `destination` supplies the path,
// overwrite policy and active staged publication transaction when present.
// Outputs: Returns completed archive statistics and hands off explicit directory dates for final publication.
OperationStats extract_arj_in_context(const std::filesystem::path& archive_path,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback);

}  // namespace flitzzip

#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

struct ExtractionDestination;

// Purpose: Extract files from an LHA/LZH archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is an LHA/LZH archive, `destination` is the extraction root, `overwrite` allows existing
// targets only when true. `progress_callback` is synchronously borrowed through validation and bounded payload
// windows; its original exception propagates, and a final checkpoint precedes each file's publication.
// Outputs: Returns
// operation statistics; throws on malformed LHA metadata, unsafe paths, symlink entries, resource-limit violations,
// refused overwrite, decode failure, CRC mismatch, or verified-file publication failure.
OperationStats extract_lha(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore LHA contents and modification times using the selected publication context.
// Inputs: `archive_path` and `progress_callback` follow `extract_lha`. `destination` supplies the path,
// overwrite policy and active staged publication transaction when present.
// Outputs: Returns completed archive statistics and hands off explicit directory dates for final publication.
OperationStats extract_lha_in_context(const std::filesystem::path& archive_path,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback);

}  // namespace flitzzip

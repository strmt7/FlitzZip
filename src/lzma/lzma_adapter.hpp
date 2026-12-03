#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

// Purpose: Verify an entire LZMA-Alone stream without creating an output file.
// Inputs: `archive_path` names the pinned source. Optional `progress_callback` may cancel between decoded windows.
// Outputs: Returns physical and decoded byte counts for one member, including an empty member. Checks decoder
// termination, declared size when present, and the physical end of input.
OperationStats verify_lzma_file(const std::filesystem::path& archive_path,
                                const ProgressCallback& progress_callback = {});

// Purpose: Extract a legacy LZMA-Alone `.lzma` stream with path-safe single-file publication.
// Inputs: `archive_path` is the `.lzma` stream, `destination` is the extraction root, `overwrite` controls replacement,
// and `progress_callback` receives synchronous snapshots between bounded decode windows and before publication.
// Observer errors propagate unchanged while private output is removed.
// Outputs: Returns operation statistics; throws on
// malformed LZMA data, unsafe output name, refused overwrite, resource limits, or verified-file publication failures.
OperationStats extract_lzma_file(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

// Purpose: Restore a standalone WIM through the bundled wimlib runtime on Windows x64.
// Inputs: `archive_path` names a standalone `.wim` file. `destination` is the restore root and `overwrite` controls
// regular-file replacement. Optional `progress_callback` may cancel during metadata admission, staging, or publication.
// Outputs: Returns statistics after restoring the admitted images. Every image is staged privately before files are
// published. Runtime, archive, I/O, and callback failures throw and the private staging reservation is cleaned up.
OperationStats extract_wim(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

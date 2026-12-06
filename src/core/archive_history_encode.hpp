#pragma once

#include "core/archive.hpp"
#include "core/file_manifest.hpp"

namespace flitzzip {

// Purpose: Resolve explicitly ordered, distinct snapshot directory roots against the admitted manifest.
// Inputs: Original source arguments and manifest. Outputs: Root archive name in caller-supplied chronological order.
std::vector<std::string> resolve_history_roots(const std::vector<std::filesystem::path>& sources,
                                               const Manifest& manifest);

// Purpose: Construct an optional complete direct history candidate beside the ordinary private incumbent.
// Inputs: Admitted manifest, chronological root names, CPU options, private candidate path and checkpoint.
// Outputs: True for a completed candidate; false when no meaningful references or resource eligibility remain.
bool try_write_history_candidate(const Manifest& manifest, const std::vector<std::string>& roots,
                                 const CompressOptions& options, const std::filesystem::path& candidate,
                                 const ProgressCheckpoint& checkpoint);

}  // namespace flitzzip

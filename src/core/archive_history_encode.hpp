#pragma once

#include "core/archive.hpp"
#include "core/file_manifest.hpp"

namespace flitzzip {

// Explicit PPMd order research is independent of ordinary product codec selection.
enum class HistoryPpmdTrials { CodecDefault, AllAscending, AllDescending, Order12, Orders10And12 };

// Explicit research/product candidate settings; the density default is stable.
struct HistoryCandidatePolicy {
    int prefix_effort = 22;
    NativeCompressionMode slab_mode = NativeCompressionMode::CpuDensity;
    int slab_effort = 9;
    HistoryPpmdTrials ppmd_trials = HistoryPpmdTrials::CodecDefault;
};

// Purpose: Resolve explicitly ordered, distinct snapshot directory roots against the admitted manifest.
// Inputs: Original source arguments and manifest. Outputs: Root archive name in caller-supplied chronological order.
std::vector<std::string> resolve_history_roots(const std::vector<std::filesystem::path>& sources,
                                               const Manifest& manifest);

// Purpose: Construct an optional complete direct history candidate beside the ordinary private incumbent.
// Inputs: Admitted manifest, chronological root names, CPU options, private candidate path, checkpoint and explicit
// candidate policy. Outputs: True for a completed candidate; false when no meaningful references or resource
// eligibility remain.
bool try_write_history_candidate(const Manifest& manifest, const std::vector<std::string>& roots,
                                 const CompressOptions& options, const std::filesystem::path& candidate,
                                 const ProgressCheckpoint& checkpoint, const HistoryCandidatePolicy& policy = {});

}  // namespace flitzzip

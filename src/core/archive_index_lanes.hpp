#pragma once

#include "core/progress.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace flitzzip {

// Purpose: Reorganize an exact serialized native index into bounded reversible metadata lanes.
// Inputs: Valid serialized version-17 index and optional cancellation checkpoint.
// Outputs: Complete lane bytes, or no candidate when geometry cannot fit the compact bounds.
std::optional<std::string> encode_compact_index_lanes(std::string_view raw, const ProgressCheckpoint& checkpoint);

// Purpose: Reconstruct the exact ordinary serialized index from the compact lane representation.
// Inputs: Complete decoded lanes, exact expected index extent and optional cancellation checkpoint.
// Outputs: Original index bytes; throws ArchiveError on inconsistent geometry or incomplete consumption.
std::string decode_compact_index_lanes(std::string_view encoded, std::size_t raw_bytes,
                                       const ProgressCheckpoint& checkpoint);

}  // namespace flitzzip

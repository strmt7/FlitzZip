#pragma once

#include "research_frame.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace flitzzip::structured {

// Purpose: Encode exact digit spellings with a byte-literal marker skeleton.
// Inputs: Borrowed block up to 8 MiB, actual stored payload budget and
// exclusive frame encoder. No JSON/CSV parser or filename is required.
// Outputs: Two complete frames plus explicit geometry, or no candidate.
// Every non-digit byte and every original digit width remains recoverable.
[[nodiscard]] std::optional<std::vector<std::byte>> encode_marker_payload(std::span<const std::byte> source,
                                                                          std::size_t payload_budget,
                                                                          const ResearchFrameEncoder& encode);

// Purpose: Restore an exact marker skeleton and grouped numeric words.
// Inputs: Serialized research payload, exact caller-owned output span and
// independent frame decoder. The source is not retained or interpreted.
// Outputs: Original bytes; throws on inconsistent geometry or numeric width.
void decode_marker_payload(std::span<const std::byte> payload, std::span<std::byte> output,
                           const ResearchFrameDecoder& decode);

}  // namespace flitzzip::structured

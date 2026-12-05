#pragma once

#include "research_frame.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace flitzzip::structured {

enum class LiteralPolicy { Columns, Fixed, Mixed };

// Purpose: Encode an admitted literal row/column partition as independent frames.
// Inputs: Immutable block, maximum total stored payload, column-only, fixed-scale or mixed-scale
// lexical policy, and caller-owned codec callback. Source is at most 8 MiB.
// Outputs: Actual serialized payload or no candidate when layout/size gates
// fail. Every descriptor and exception byte is charged; not a product wire.
[[nodiscard]] std::optional<std::vector<std::byte>> encode_literal_payload(std::span<const std::byte> source,
                                                                           std::size_t payload_budget,
                                                                           LiteralPolicy policy,
                                                                           const ResearchFrameEncoder& encode);

// Purpose: Consume the serialized literal payload without encoder state.
// Inputs: Just-created research payload, exact independent output extent and
// caller-owned frame decoder. Stream extents are bounded by the block size.
// Outputs: Original bytes, including noncanonical lexical values; throws on
// inconsistent research representation. No I/O or persistent format state.
void decode_literal_payload(std::span<const std::byte> payload, std::span<std::byte> output,
                            const ResearchFrameDecoder& decode);

}  // namespace flitzzip::structured

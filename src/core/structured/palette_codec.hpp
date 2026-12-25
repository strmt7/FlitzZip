#pragma once

#include "numeric_transform.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace flitzzip::structured {

struct PalettePlan {
    std::uint8_t width;
    std::uint8_t count;
    NumericMode residual;
    std::array<std::uint64_t, 16> values{};
};

// Frame results borrow the caller's workspace until the next encode call.
using PaletteFrameEncoder = std::function<std::span<const std::byte>(std::span<const std::byte>, NumericTransform)>;
using PaletteFrameDecoder = std::function<void(std::span<const std::byte>, std::span<std::byte>, NumericTransform)>;

// Purpose: Choose frequent exact word patterns without a caller type hint.
// Inputs: One to three aligned sample windows (at most 96 KiB total), their
// ordinary stored sizes (including raw fallback, each no larger than its
// sample) and an exclusive checksummed-frame encoder. Invalid sample counts,
// extents or ordinary sizes throw before any encoder callback. Widths
// 2/4/8, palette sizes 1/4/16, and delta/XOR bit planes are considered.
// Outputs: At most one plan, requiring 20% palette coverage and 10% aggregate
// sampled frame savings with majority wins; frame_trials counts actual calls.
[[nodiscard]] std::optional<PalettePlan> select_palette_plan(std::span<const std::span<const std::byte>> samples,
                                                             std::span<const std::size_t> ordinary_sizes,
                                                             const PaletteFrameEncoder& encode,
                                                             std::size_t& frame_trials);

// Purpose: Serialize one exact palette/dense-stream research payload.
// Inputs: Immutable block up to 8 MiB, selected plan and exclusive encoder.
// Outputs: Complete header, palette words, checksummed token/dense frames and
// unchanged partial-word tail, or no candidate if coverage is below 20%.
// This is not a FLZIP block kind or a persistent application format.
[[nodiscard]] std::optional<std::vector<std::byte>>
encode_palette_payload(std::span<const std::byte> source, const PalettePlan& plan, const PaletteFrameEncoder& encode);

// Purpose: Independently consume the serialized palette representation.
// Inputs: Just-created research payload, original word width, exact output
// extent (at most 8 MiB) and exclusive frame decoder.
// Outputs: Every original byte, including partial words; throws if research
// frame geometry differs. No prior block or palette is needed.
void decode_palette_payload(std::span<const std::byte> payload, std::uint8_t width, std::span<std::byte> output,
                            const PaletteFrameDecoder& decode);

}  // namespace flitzzip::structured

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace flitzzip::structured {

// Research-only transformations. These values are not FLZIP block kinds.
enum class NumericMode : std::uint8_t {
    Plain,
    Shuffle,
    DeltaShuffle,
    XorShuffle,
    BitPlane,
    DeltaBitPlane,
    XorBitPlane,
};

struct NumericTransform {
    NumericMode mode = NumericMode::Plain;
    std::uint8_t width = 0;
    friend bool operator==(NumericTransform, NumericTransform) = default;
};

// Purpose: Permute and optionally predict a sequence of opaque unsigned words.
// Inputs: Source and destination are disjoint, equally sized, borrowed byte
// spans. Plain requires width zero; other modes require two, four or eight
// little-endian bytes per word. Byte planes cover complete words; bit planes
// cover complete groups of eight words. Remaining source bytes are unchanged.
// Outputs: Writes exactly source.size() bytes to destination; inverse restores
// every original bit, including arbitrary IEEE representations. Invalid
// transform geometry throws before processing. No allocation or codec state.
void transform_numeric_bytes(std::span<const std::byte> source, std::span<std::byte> destination,
                             NumericTransform transform, bool inverse = false);

// Purpose: Transform internal one-byte numeric codes without widening them.
// Inputs: Disjoint equal spans and explicit numeric mode. The same byte/bit
// plane and complete-group rules apply as for ordinary numeric words.
// Outputs: Exact reversible code stream; does not admit width-one outer records.
void transform_numeric_byte_codes(std::span<const std::byte> source, std::span<std::byte> destination, NumericMode mode,
                                  bool inverse = false);

// Purpose: Estimate periodic byte-lane structure before expensive codec probes.
// Inputs: Sample is a borrowed source slice aligned to the start of a word;
// width is two, four or eight. At least 256 complete bytes are required for a
// nonzero estimate. Counts use complete words only and require no allocation.
// Outputs: Nonnegative difference in bits per byte between the aggregate byte
// entropy and mean per-lane entropy. This is a heuristic, not a type detector.
[[nodiscard]] double numeric_lane_information(std::span<const std::byte> sample, std::uint8_t width);

}  // namespace flitzzip::structured

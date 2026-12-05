#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Private coordinate and frequency operations shared with independent native tests.
namespace flitzzip::structured::palette_detail {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;

struct Frequency {
    std::uint64_t value;
    std::size_t count;
};

// Purpose: Keep the exact most frequent admitted values for one word width.
// Inputs: Bounded immutable samples and width 2, 4 or 8.
// Outputs: Up to sixteen values in deterministic frequency order, or an empty pruned set.
std::vector<Frequency> top_values(std::span<const View> samples, std::uint8_t width);

// Purpose: Pack token coordinates into their exact bit-plane layout.
// Inputs: Borrowed raw tokens and admitted palette entry count.
// Outputs: Owned packed representation including the final partial group.
Bytes token_planes(View tokens, std::uint8_t count);

// Purpose: Count residual words from raw token coordinates.
// Inputs: Complete token stream and maximum admitted token.
// Outputs: Number of dense residual words; rejects out-of-range tokens.
std::size_t count_raw_dense(View tokens, std::uint8_t count);

// Purpose: Count residual words directly from packed coordinates.
// Inputs: Complete packed stream, original word count and palette size.
// Outputs: Exact dense residual count including the final partial group.
std::size_t count_packed_dense(View packed, std::size_t words, std::uint8_t count);

}  // namespace flitzzip::structured::palette_detail

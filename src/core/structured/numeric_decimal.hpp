#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace flitzzip::structured {

struct DecimalPlan {
    std::uint8_t width;
    std::uint8_t exponent;
    std::uint8_t lag;
    friend bool operator==(DecimalPlan, DecimalPlan) = default;
};

// Purpose: Admit exact decimal-origin candidates without a caller-provided schema.
// Inputs: One to three aligned, borrowed sample windows, each at most 96 KiB.
// Uses IEEE binary32/64 and the default round-to-nearest environment. The
// samples remain unchanged. Candidate scales are 10^0 through 10^6 and
// interleaved lags are 1 through 16 words.
// Outputs: At most four plans (one scale per width, ordinary and a detected
// lag). Bitwise reconstruction of at least 95% of sampled words is required;
// this is only a screen, not permission to round any source value.
[[nodiscard]] std::vector<DecimalPlan> decimal_candidates(std::span<const std::span<const std::byte>> samples);

// Purpose: Materialize a compact, exactly reversible decimal research payload.
// Inputs: Immutable source up to 8 MiB, admitted plan, IEEE round-to-nearest.
// Outputs: Encodes packed integer codes, channel delta byte planes, exception
// bitmap and original exceptional words, plus any unchanged partial word.
// Returns no candidate if the full intermediate representation would expand
// the source. The returned payload is not a FLZIP format or external codec.
[[nodiscard]] std::optional<std::vector<std::byte>> encode_decimal_payload(std::span<const std::byte> source,
                                                                           DecimalPlan plan);

// Purpose: Independently reconstruct the exact original bits of a decimal payload.
// Inputs: Borrowed just-created research payload, original word width 4 or 8,
// and disjoint exact output extent (at most 8 MiB). Requires round-to-nearest.
// Outputs: Writes the complete original bytes, including raw exceptions and
// tail; throws on inconsistent research geometry. No previous block needed.
void decode_decimal_payload(std::span<const std::byte> payload, std::uint8_t width, std::span<std::byte> output);

}  // namespace flitzzip::structured

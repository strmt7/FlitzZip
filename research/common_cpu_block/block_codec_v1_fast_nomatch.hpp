// Original explicit V1 encoder with exact no-four-gram-repeat fast path.
// No new codec ID, candidate provider, default change or altered old reader.
#pragma once
#include "block_codec_v1.hpp"

namespace flitz::codec::v1 {
struct FastNoMatchResult {
    EncodeResult selected{};
    // True only when the complete ordinary exact 4-gram predecessor chain
    // has no available predecessor, after the old >92-byte admission.
    bool no_match_proof{};
};
// Exact old budget and borrowed-range/monotonic-stop/output contract.
// All matched-input graph rows, Plan, Work and complete wire remain old.
[[nodiscard]] FastNoMatchResult encode_nomatch_fast(View input, Mutable capacity, std::size_t named_budget,
                                                    const std::atomic_bool& cancel) noexcept;
}  // namespace flitz::codec::v1

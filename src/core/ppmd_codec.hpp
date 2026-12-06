#pragma once

#include "core/progress.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace flitzzip {

inline constexpr std::size_t kNativePpmdMaxBlockBytes = 8U * 1024U * 1024U;

// Purpose: Admit the additional source-bounded PPMd model and trial/winner ownership.
// Inputs: Largest eligible decoded block. Outputs: Conservative per-worker encode or decode allocation.
[[nodiscard]] std::uint64_t estimate_native_ppmd_encode_workspace(std::size_t block_bytes);
[[nodiscard]] std::uint64_t estimate_native_ppmd_decode_workspace(std::size_t block_bytes);

// Purpose: Retain a strictly smaller independent PPMd7z range frame for a sampled text-like block.
// Inputs: Stable source, actual prior native payload ceiling and optional borrowed progress checkpoint.
// Outputs: Owned order-prefixed payload or empty; no prior winner is replaced on a tie.
// The model is derived from the decoded extent and trials stop at bounded source checkpoints.
[[nodiscard]] std::optional<std::vector<std::byte>>
select_native_ppmd_payload(std::span<const std::byte> source, std::size_t previous_stored_bytes,
                           const ProgressCheckpoint* checkpoint = nullptr);

// Purpose: Compare an explicit subset/order of the existing native PPMd trials for CPU research.
// Inputs: Stable source, strict external incumbent ceiling, distinct admitted orders and optional checkpoint.
// Outputs: Smallest complete order-prefixed payload, lowest order on an internal size tie, or no gain.
[[nodiscard]] std::optional<std::vector<std::byte>>
select_native_ppmd_payload_with_orders(std::span<const std::byte> source, std::size_t previous_stored_bytes,
                                       std::span<const unsigned> orders,
                                       const ProgressCheckpoint* checkpoint = nullptr);

// Purpose: Restore exactly one native PPMd7z frame with source-bounded model memory.
// Inputs: Order-prefixed payload and exclusive exactly sized output.
// Outputs: Original bytes with exact consumed input and range completion; throws on codec failure.
void restore_native_ppmd_payload(std::span<const std::byte> payload, std::span<std::byte> output);

}  // namespace flitzzip

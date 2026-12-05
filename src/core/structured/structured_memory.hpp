#pragma once

#include <cstddef>
#include <cstdint>

namespace flitzzip::structured {

// Conservative source-proportional allowance, including overlapping allocation
// replacement and retained inverse buffers. A window owns disjoint worker ranges.
inline constexpr std::uint64_t kDecodeBytesPerSourceByte = 12U;

// Purpose: Estimate structured encoder memory in addition to ordinary native trials.
// Inputs: Admitted maximum decoded extent (4 KiB through 8 MiB) and base effort one through nine.
// Outputs: Additional per-worker allocation allowance; throws on invalid extent or runtime estimate.
[[nodiscard]] std::uint64_t estimate_encode_workspace(std::size_t block_bytes, int level);

// Purpose: Account for fixed decoder memory separately from per-window decoded extent.
// Inputs: None. Outputs: Additional per-worker fixed allowance including one-shot runtime context.
[[nodiscard]] std::uint64_t estimate_decode_fixed_workspace();

}  // namespace flitzzip::structured

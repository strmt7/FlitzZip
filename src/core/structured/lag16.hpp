#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace flitzzip::structured {

// Purpose: Detect a reproducible non-unit lag for opaque interleaved uint16 words.
// Inputs: Stable source bytes; at least 4096 bytes for a nonempty result.
// Outputs: Shortest admitted lag 2..32 or no candidate; no allocation or type/filename metadata.
[[nodiscard]] std::optional<std::uint8_t> select_lag16(std::span<const std::byte> source) noexcept;

// Purpose: Reversibly separate channel-major modular delta/zigzag residuals into byte planes.
// Inputs: Disjoint equal source/output spans, admitted lag 2..32, inverse flag.
// Outputs: All complete rows transformed/restored; partial row and trailing bytes unchanged.
void transform_lag16(std::span<const std::byte> source, std::span<std::byte> destination, std::uint8_t lag,
                     bool inverse = false);

}  // namespace flitzzip::structured

#pragma once
// Original private development subset of the documented native FLZIP v1
// wire format. Fixed synthetic name, one ordinary Raw block; no legacy link.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace flitzzip::clean_raw_v1 {
using Byte = std::byte;
using View = std::span<const Byte>;
using Output = std::span<Byte>;
using Bytes = std::vector<Byte>;
inline constexpr std::size_t max_logical = 65536U;
inline constexpr std::size_t framing_bytes = 100U;
enum class Status : std::uint8_t {
    stored,
    restored,
    extent,
    overlap,
    allocation,
    framing,
    version,
    path,
    entry,
    block,
    crc
};
struct Encoded {
    Status status{Status::extent};
    Bytes bytes{};
};
// Only the fixed synthetic file name fixture.bin is serialized.
// Caller owns valid stable input and the returned vector.
[[nodiscard]] Encoded pack(View input) noexcept;
// The caller supplies an independent expected decoded extent and stable,
// valid nonoverlapping output storage. No refusal modifies the output.
// CRC is a consistency check, not authentication.
[[nodiscard]] Status restore(View archive, std::size_t expected_logical, Output output) noexcept;
}  // namespace flitzzip::clean_raw_v1

// Original standalone closed LE32 and CRC32C primitives; no imported codec.
// Only width4 is admitted by the prospective private V2 carrier route.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace flitz::research::owned_wire {
using View = std::span<const std::byte>;
using Bytes = std::vector<std::byte>;
enum class Fault : std::uint8_t { width, extent };
class Refusal final : public std::runtime_error {
  public:
    explicit Refusal(Fault why) : std::runtime_error("owned wire primitive refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
namespace detail {
[[nodiscard]] constexpr std::array<std::uint32_t, 256U> make_crc_table() noexcept {
    std::array<std::uint32_t, 256U> out{};
    for (std::size_t i = 0U; i < out.size(); ++i) {
        auto v = static_cast<std::uint32_t>(i);
        for (unsigned j = 0U; j < 8U; ++j)
            v = (v >> 1U) ^ ((v & 1U) != 0U ? 0x82f63b78U : 0U);
        out[i] = v;
    }
    return out;
}
inline constexpr auto table = make_crc_table();
}  // namespace detail
[[nodiscard]] inline std::uint32_t crc(View in) noexcept {
    std::uint32_t state = 0xffffffffU;
    for (auto byte : in) {
        const auto key = static_cast<std::size_t>((state ^ std::to_integer<std::uint32_t>(byte)) & 255U);
        state = detail::table[key] ^ (state >> 8U);
    }
    return state ^ 0xffffffffU;
}
[[nodiscard]] inline std::uint32_t get(View in, std::size_t at, unsigned width) {
    if (width != 4U)
        throw Refusal(Fault::width);
    if (at > in.size() || 4U > in.size() - at)
        throw Refusal(Fault::extent);
    std::uint32_t value = 0U;
    for (std::size_t j = 4U; j != 0U; --j)
        value = value * 256U + std::to_integer<std::uint32_t>(in[at + j - 1U]);
    return value;
}
inline void put(Bytes& out, std::uint32_t value, unsigned width) {
    if (width != 4U)
        throw Refusal(Fault::width);
    for (unsigned j = 0U; j < 4U; ++j) {
        out.push_back(static_cast<std::byte>(value & 255U));
        value >>= 8U;
    }
}
}  // namespace flitz::research::owned_wire

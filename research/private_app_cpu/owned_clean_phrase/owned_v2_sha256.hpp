// Original bounded SHA-256 factored from the admitted first-party LC reference.
// Standard recurrence; no dynamic padding/output allocation. Integrity, not auth.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace flitz::research::app_owned_v2::digest {
using View = std::span<const std::byte>;
using Digest = std::array<std::byte, 32U>;
inline constexpr std::size_t maximum = 65599U;
namespace detail {
using Hash = std::array<std::uint32_t, 8U>;
inline constexpr std::array<std::uint32_t, 64U> K{
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};
inline void sha_block(Hash& h, std::span<const std::byte, 64U> b) noexcept {
    std::array<std::uint32_t, 64U> w{};
    for (std::size_t i = 0U; i < 16U; ++i)
        for (std::size_t j = 0U; j < 4U; ++j)
            w[i] = w[i] * 256U + std::to_integer<std::uint32_t>(b[i * 4U + j]);
    for (std::size_t i = 16U; i < w.size(); ++i) {
        const auto x = w[i - 15U], y = w[i - 2U];
        const auto p = std::rotr(x, 7) ^ std::rotr(x, 18) ^ (x >> 3U);
        const auto q = std::rotr(y, 17) ^ std::rotr(y, 19) ^ (y >> 10U);
        w[i] = w[i - 16U] + p + w[i - 7U] + q;
    }
    auto v = h;
    for (std::size_t i = 0U; i < K.size(); ++i) {
        const auto a = v[0], b0 = v[1], c = v[2], d = v[3], e = v[4], ff = v[5], g = v[6];
        const auto s1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const auto ch = (e & ff) ^ (~e & g);
        const auto t1 = v[7] + s1 + ch + K[i] + w[i];
        const auto s0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const auto maj = (a & b0) ^ (a & c) ^ (b0 & c);
        v = {t1 + s0 + maj, a, b0, c, d + t1, e, ff, g};
    }
    for (std::size_t i = 0U; i < h.size(); ++i)
        h[i] += v[i];
}
}  // namespace detail
[[nodiscard]] inline std::optional<Digest> sha256(View input) noexcept {
    if (input.size() > maximum)
        return std::nullopt;
    detail::Hash h{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                   0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U};
    std::size_t p = 0U;
    while (input.size() - p >= 64U) {
        detail::sha_block(h, std::span<const std::byte, 64U>{input.data() + p, 64U});
        p += 64U;
    }
    std::array<std::byte, 128U> last{};
    const auto remain = input.size() - p;
    std::ranges::copy(input.subspan(p), last.begin());
    last[remain] = std::byte{0x80};
    const auto extent = remain <= 55U ? 64U : 128U;
    const auto bits = static_cast<std::uint64_t>(input.size()) * 8U;
    for (std::size_t j = 0U; j < 8U; ++j)
        last[extent - 1U - j] = static_cast<std::byte>((bits >> static_cast<unsigned>(8U * j)) & 255U);
    detail::sha_block(h, std::span<const std::byte, 64U>{last.data(), 64U});
    if (extent == 128U)
        detail::sha_block(h, std::span<const std::byte, 64U>{last.data() + 64U, 64U});
    Digest result{};
    for (std::size_t i = 0U; i < h.size(); ++i)
        for (unsigned j = 0U; j < 4U; ++j)
            result[i * 4U + j] = static_cast<std::byte>((h[i] >> (24U - 8U * j)) & 255U);
    return result;
}
}  // namespace flitz::research::app_owned_v2::digest

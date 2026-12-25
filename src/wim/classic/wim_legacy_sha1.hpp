#pragma once
#include "wim_ingress.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

// Independent private, legacy WIM SHA-1 consistency only. Mathematical
// algorithm: NIST FIPS 180-4, https://csrc.nist.gov/pubs/fips/180-4/upd1/final.
// No new authentication, signature, crypto-provider or FIPS-validation role.
namespace flitz::research::wim {
inline constexpr std::uint64_t kLegacyRawMaximum = UINT64_C(1073741824);

inline std::uint64_t checked_legacy_bits(std::uint64_t byte_count) {
    require(byte_count <= kLegacyRawMaximum && byte_count <= UINT64_MAX / 8U, "legacy SHA1 extent");
    return byte_count * 8U;
}

namespace legacy_sha1_detail {
using State = std::array<std::uint32_t, 5U>;
inline void block(State& state, View bytes) {
    require(bytes.size() == 64U, "legacy SHA1 block extent");
    std::array<std::uint32_t, 80U> schedule{};
    for (std::size_t i = 0U; i < 16U; ++i) {
        const auto at = 4U * i;
        schedule[i] = (static_cast<std::uint32_t>(bytes[at]) << 24U) |
                      (static_cast<std::uint32_t>(bytes[at + 1U]) << 16U) |
                      (static_cast<std::uint32_t>(bytes[at + 2U]) << 8U) | static_cast<std::uint32_t>(bytes[at + 3U]);
    }
    for (std::size_t i = 16U; i < schedule.size(); ++i)
        schedule[i] = std::rotl(schedule[i - 3U] ^ schedule[i - 8U] ^ schedule[i - 14U] ^ schedule[i - 16U], 1);
    auto a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    for (std::size_t i = 0U; i < schedule.size(); ++i) {
        std::uint32_t mixed = 0U, constant = 0U;
        if (i < 20U) {
            mixed = (b & c) | (~b & d);
            constant = 0x5a827999U;
        } else if (i < 40U) {
            mixed = b ^ c ^ d;
            constant = 0x6ed9eba1U;
        } else if (i < 60U) {
            mixed = (b & c) | (b & d) | (c & d);
            constant = 0x8f1bbcdcU;
        } else {
            mixed = b ^ c ^ d;
            constant = 0xca62c1d6U;
        }
        // All arithmetic is unsigned modulo 2^32, with fixed rotations.
        const std::uint32_t next = std::rotl(a, 5) + mixed + e + constant + schedule[i];
        e = d;
        d = c;
        c = std::rotl(b, 30);
        b = a;
        a = next;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}
}  // namespace legacy_sha1_detail

inline Hash legacy_sha1(View bytes) {
    require(bytes.size() <= kLegacyRawMaximum, "legacy SHA1 extent");
    const auto bits = checked_legacy_bits(static_cast<std::uint64_t>(bytes.size()));
    legacy_sha1_detail::State state{0x67452301U, 0xefcdab89U, 0x98badcfeU, 0x10325476U, 0xc3d2e1f0U};
    std::size_t cursor = 0U;
    while (bytes.size() - cursor >= 64U) {
        legacy_sha1_detail::block(state, bytes.subspan(cursor, 64U));
        cursor += 64U;
    }
    const auto remaining = bytes.size() - cursor;
    std::array<Byte, 128U> tail{};
    const auto suffix = bytes.subspan(cursor);
    std::copy(suffix.begin(), suffix.end(), tail.begin());
    tail[remaining] = 0x80U;
    const auto tail_bytes = remaining <= 55U ? std::size_t{64U} : std::size_t{128U};
    for (std::size_t i = 0U; i < 8U; ++i)
        tail[tail_bytes - 1U - i] = static_cast<Byte>(bits >> (8U * i));
    const auto padded = View(tail).first(tail_bytes);
    for (std::size_t i = 0U; i < padded.size(); i += 64U)
        legacy_sha1_detail::block(state, padded.subspan(i, 64U));
    Hash result{};
    for (std::size_t i = 0U; i < state.size(); ++i)
        for (unsigned j = 0U; j < 4U; ++j)
            result[4U * i + j] = static_cast<Byte>(state[i] >> (24U - 8U * j));
    return result;
}

// Verify all actual raw lookup-entry contents from the SAME bounded view
// parsed by the existing R3 ingress. No detached Summary is accepted. Header,
// XML/lookup directories, signatures and compressed resources are NOT made
// authenticated by this consistency check. Boot metadata is an alias.
inline Summary verify_raw_lookup(View archive, const Limits& limits = {}) {
    auto summary = parse(archive, limits);
    for (const auto& entry : summary.entries) {
        require(entry.resource.flags == 0U || entry.resource.flags == 2U, "legacy WIM compressed resource held");
        const auto payload = extent(archive, entry.resource);
        require(entry.resource.logical == payload.size(), "legacy WIM raw extent");
        require(legacy_sha1(payload) == entry.hash, "legacy WIM resource digest mismatch");
    }
    return summary;
}
}  // namespace flitz::research::wim

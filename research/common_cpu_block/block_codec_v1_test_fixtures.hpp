// Original test-only fixture/geometry oracle. No production API or candidate selection.
// Fresh identities frozen before codec results; old JR controls remain separate.
#pragma once
#include "owned_v2_sha256.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace flitz::codec::v1::test_data {
using Byte = std::byte;
using View = std::span<const Byte>;
using Bytes = std::vector<Byte>;
using Digest = std::array<Byte, 32U>;
namespace sha = flitz::research::app_owned_v2::digest;
inline constexpr std::size_t test_hash_max = 65601U;  // Maximum wire and exact one-byte oversize control.
inline void require(bool ok) {
    if (!ok)
        throw std::runtime_error("block codec fixture refusal");
}
[[nodiscard]] inline Byte octet(std::uint32_t x) noexcept {
    return static_cast<Byte>(x & 255U);
}
inline std::uint32_t rng(std::uint32_t& x) noexcept {
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    return x;
}
inline void little(Bytes& a, std::size_t p, std::uint32_t v, unsigned width = 4U) {
    require(width <= 4U && p <= a.size() && width <= a.size() - p);
    for (unsigned j = 0U; j < width; ++j) {
        a[p + j] = octet(v);
        v >>= 8U;
    }
}
[[nodiscard]] inline Bytes iid(std::size_t n, std::uint32_t seed) {
    Bytes out(n);
    for (auto& b : out)
        b = octet(rng(seed));
    return out;
}
struct FreshSpec {
    std::string_view id;
    std::size_t size;
    std::string_view source_sha, raw_wire_sha;
};
inline constexpr std::array<FreshSpec, 12U> fresh_specs{
    {{"BC01_MIN", 1U, "414a21e525a759e3ffeb22556be6348a92d5a13e40b61a0805f36f18c2909513",
      "049368a52fa1aee8ea25cb267477feebe5e4c2f4c8c0a2a5c511308c1e50445b"},
     {"BC02_FIXED92", 92U, "2505df5f4889d0b3ca15485f78660a10471ffb4c4081d6715c6eb90fbe3fa314",
      "3785d7d165c62b49303a60c7a94662912938e330857c2a2a84fb73ed3b15bbc1"},
     {"BC03_FIXED93", 93U, "ead83f540b63b3b263c7a63218eb64e4fe9b3f619b6e10edef644ad9715107d2",
      "5f80e00099e7067bf103103b37f234f7a1ac6c17c12720baafeb2180649b78d7"},
     {"BC04_IID521", 521U, "491a35986c9e77fb644f6496119bb136904694cd8e7c9a3236834d5c034fdfb5",
      "2c9a109e2d5c167042bbaad490287eeb30d4e48c6a95390e62a32f2ae24c431e"},
     {"BC05_STRUCT_RECORD", 4097U, "8c5105ecf56bbf9c738a2c6779e4fa898d6e119d717e0d3d3e54596a31ec6326",
      "9f5af16548a217d95eed8b1162957b97a0c40a2f60478e0f457846fd1fc65ba1"},
     {"BC06_MOD_MOTIF", 8193U, "544c6744f483ba22e9417648a0d574722a7cb4a2e4fc871bab38a5428bb3d8d7",
      "231a710e9f034b2b6d80252e047d2930fe420f813f6495e8cd11f40ac7099e54"},
     {"BC07_FIELDS", 16387U, "28d36b95512e09e89e961a2365c4b8e56e226eaa27b3b4b0b2c00622068115cd",
      "2317dd9871b27c33bd990c204cc997ee3ddc31d4935f4698a6bb22b6ddaeded3"},
     {"BC08_MIXED", 24579U, "d7ffe3b2a97a721372c402becc01e9e310db31cb0f53a99bc1dd10d19638aa7e",
      "9b758b8df8a6173004a6db9557d449d3d6f8a910b7e09ae3b8e9e8bf35415f10"},
     {"BC09_SPARSE", 32771U, "c3d8c2cd27ffdf573f12edf0c5325e90ab4fbba658f72bbb0ebd807c3a43a184",
      "9c0ffcdcd37c9ce219ae22e5df672c209e632f77a3cf1d7a21a07678b9fcdbcb"},
     {"BC10_MAX_IID", 65536U, "9cad8fcb708a7579889a89a45789cd000b877022aafda463011125faccff7f79",
      "d25f2b93652f1590732ec3c1c5ae8c06479953569d6b7c698e9410a2bfbd5c34"},
     {"BC11_MAX_CONSTANT", 65536U, "b62ac04cb3c32dad73011b8e0986939a79d2e10e2605e9dc872565ddb286ab63",
      "5304cae852aa8462075e17d0e2a3f6868e005d6a12da9701d5216fd661e73d90"},
     {"BC12_MAX_MOTIF", 65521U, "48b7ff70a81bf6677a9589e0368bbd3bb4a340f2b675b54078464424ecae4e4b",
      "663fbeacdb48d06990449442e07a7f525c950c7dc0a72fa45e326915263ce95a"}}};
[[nodiscard]] inline Bytes record_fixture() {
    Bytes out(4097U);
    for (std::uint32_t i = 0U; i < 341U; ++i) {
        const auto p = static_cast<std::size_t>(12U * i);
        little(out, p, i * 31U + 17U);
        little(out, p + 4U, (i % 11U) * 117U, 2U);
        little(out, p + 6U, 0xc527U, 2U);
        little(out, p + 8U, 0x325a0000U | ((i % 5U) << 8U));
    }
    const std::array<Byte, 5U> tail{Byte{0xb3U}, Byte{0x71U}, Byte{0x29U}, Byte{0x2dU}, Byte{0xf1U}};
    std::ranges::copy(tail, out.begin() + 4092);
    return out;
}
[[nodiscard]] inline Bytes motif_fixture(std::size_t n, std::size_t period, std::uint32_t motif_seed,
                                         std::uint32_t noise_seed, std::size_t modulus, std::size_t position,
                                         std::size_t shift) {
    const auto motif = iid(period, motif_seed);
    Bytes out(n);
    for (std::size_t i = 0U; i < n; ++i)
        out[i] = i % modulus == position ? octet(rng(noise_seed)) : motif[(i + shift) % period];
    return out;
}
[[nodiscard]] inline Bytes field_fixture() {
    Bytes out(16387U);
    std::uint32_t seed = 0x71a29de3U;
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = i % 16U < 11U ? octet(static_cast<std::uint32_t>(i % 16U) * 19U + 0x3dU) : octet(rng(seed) & 15U);
    return out;
}
[[nodiscard]] inline Bytes mixed_fixture() {
    Bytes out = iid(24579U, 0xd95623b7U);
    const auto motif = iid(307U, 0xeb983a41U);
    for (std::size_t i = 1024U; i < 20480U; ++i)
        out[i] = motif[(i - 1024U) % motif.size()];
    return out;
}
[[nodiscard]] inline Bytes sparse_fixture() {
    Bytes out = iid(32771U, 0x81dca7f5U);
    for (std::size_t i = 3072U; i + 129U < out.size(); i += 2631U)
        for (std::size_t j = 0U; j < 129U; ++j)
            out[i + j] = out[i - 2048U + j];
    return out;
}
[[nodiscard]] inline Bytes fresh(std::size_t ordinal) {
    switch (ordinal) {
    case 0U:
        return {Byte{0xd7U}};
    case 1U:
        return iid(92U, 0x851ac3d7U);
    case 2U:
        return Bytes(93U, Byte{0xceU});
    case 3U:
        return iid(521U, 0xa2d5ef71U);
    case 4U:
        return record_fixture();
    case 5U:
        return motif_fixture(8193U, 43U, 0xc83f72a1U, 0xec291f53U, 127U, 33U, 7U);
    case 6U:
        return field_fixture();
    case 7U:
        return mixed_fixture();
    case 8U:
        return sparse_fixture();
    case 9U:
        return iid(65536U, 0x46b1d793U);
    case 10U:
        return Bytes(65536U, Byte{0xd7U});
    case 11U:
        return motif_fixture(65521U, 257U, 0x971f42d9U, 0xba813cb7U, 997U, 83U, 19U);
    default:
        throw std::runtime_error("unknown fixed fixture");
    }
}
// Test-only full-wire digest. Reuses the qualified SHA block recurrence,
// independently constructs each padded block, admits at most two extra bytes over the
// existing production helper (one malformed oversize control); root neutral SHA pins are independent of this
// recurrence. Never changes the production source digest admission.
[[nodiscard]] inline Digest hash(View input) {
    require(input.size() <= test_hash_max);
    sha::detail::Hash h{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U};
    const auto blocks = (input.size() + 9U + 63U) / 64U;
    const auto end = blocks * 64U;
    const auto bits = static_cast<std::uint64_t>(input.size()) * 8U;
    for (std::size_t i = 0U; i < blocks; ++i) {
        std::array<Byte, 64U> b{};
        for (std::size_t j = 0U; j < b.size(); ++j) {
            const auto p = 64U * i + j;
            if (p < input.size())
                b[j] = input[p];
            else if (p == input.size())
                b[j] = Byte{0x80U};
            else if (p >= end - 8U)
                b[j] = static_cast<Byte>((bits >> static_cast<unsigned>(8U * (end - p - 1U))) & 255U);
        }
        sha::detail::sha_block(h, b);
    }
    Digest out{};
    for (std::size_t i = 0U; i < h.size(); ++i)
        for (unsigned j = 0U; j < 4U; ++j)
            out[4U * i + j] = octet(h[i] >> (24U - 8U * j));
    return out;
}
[[nodiscard]] inline std::string hex_digest(const Digest& digest) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::string s;
    s.reserve(64U);
    for (auto b : digest) {
        const auto x = std::to_integer<unsigned>(b);
        s.push_back(hex[x >> 4U]);
        s.push_back(hex[x & 15U]);
    }
    return s;
}
[[nodiscard]] inline std::string hash_hex(View input) {
    return hex_digest(hash(input));
}
[[nodiscard]] inline Bytes unhex(std::string_view text) {
    require(text.size() % 2U == 0U && text.size() / 2U <= test_hash_max);
    Bytes out(text.size() / 2U);
    auto digit = [](char c) -> unsigned {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        if (c >= 'a' && c <= 'f')
            return static_cast<unsigned>(c - 'a') + 10U;
        throw std::runtime_error("bad fixture hex");
    };
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>(16U * digit(text[2U * i]) + digit(text[2U * i + 1U]));
    return out;
}
// Independent bitwise CRC; production will use the previously qualified table.
[[nodiscard]] inline std::uint32_t crc(View raw) noexcept {
    std::uint32_t x = 0xffffffffU;
    for (auto b : raw) {
        x ^= std::to_integer<std::uint32_t>(b);
        for (unsigned j = 0U; j < 8U; ++j)
            x = (x >> 1U) ^ ((x & 1U) ? 0x82f63b78U : 0U);
    }
    return x ^ 0xffffffffU;
}
inline void fix_header_crc(Bytes& out) {
    require(out.size() >= 64U);
    little(out, 60U, crc(View{out}.first(60U)));
}
inline void fix_both_crc(Bytes& out) {
    require(out.size() >= 64U);
    little(out, 56U, crc(View{out}.subspan(64U)));
    fix_header_crc(out);
}
[[nodiscard]] inline Bytes envelope(View source, std::uint32_t mode, View body) {
    require(!source.empty() && source.size() <= 65536U && body.size() <= 65536U);
    static constexpr std::array<Byte, 8U> marker{Byte{'F'}, Byte{'Z'}, Byte{'B'}, Byte{'C'},
                                                 Byte{'P'}, Byte{'U'}, Byte{'0'}, Byte{'1'}};
    Bytes out(64U + body.size());
    std::ranges::copy(marker, out.begin());
    little(out, 8U, static_cast<std::uint32_t>(source.size()));
    little(out, 12U, static_cast<std::uint32_t>(body.size()));
    little(out, 16U, mode);
    const auto digest = hash(source);
    std::ranges::copy(digest, out.begin() + 24);
    std::ranges::copy(body, out.begin() + 64);
    fix_both_crc(out);
    return out;
}
struct Phrase {
    std::uint32_t start{}, distance{}, length{};
};
struct PriorInput {
    Bytes source, literal, plan_wire, control, length, distance;
    std::vector<Phrase> phrases;
    std::size_t price{};
};
struct PriorSpec {
    std::size_t n, period, first, kind, count, literals;
    std::uint32_t seed;
    std::array<std::string_view, 6U> hashes;
};
inline constexpr std::array<PriorSpec, 2U> prior{
    {{16384U,
      29U,
      2048U,
      0U,
      168U,
      530U,
      289911133U,
      {"71e624cb60f24d73287a10e3ae8b255fcca04110277c082ec48b4e5f0b2c4426",
       "1f0a2ddd6cb3935eff4b6a3ee7e9cde256f94b057fda670bcfa88529f00b9bf6",
       "6de4da7e0c08c6f85be61877de928d3373fe316178701e6c8f20c307136905cb",
       "9e33557a8bd9141c076253a87e7299d3ebb1e0546917b6f0fd8ca67b52ca0439",
       "f1796eee794e0a69fdfb88c206969515cc1420addf904dff32e87f563df3be59",
       "1d9c7db9cbb3989d38cf30d068a9f56ded070d6b1672d8cfbe9649a160290d5b"}},
     {24576U,
      37U,
      4096U,
      1U,
      554U,
      3916U,
      1789932007U,
      {"766a77e7a7009e0bb7a95998e3f4a2a74f677b1bd3c7c02dffdea94da1833777",
       "f48631fc4e0b5fbe0bce34259e903a8f47e167e9be8fb489e003242888cbdd14",
       "f05ecf07e6be43234c8715777df5f01b0d504a14a552295f62046c338d153c83",
       "f9f9903deb1b047be957f8862c4b691cec4acfab2d62a7d214f39955a3bbefd2",
       "dbc9b30c9db9f27f7fd695986994030a561bea08d7099527c278114366cb7a44",
       "186804a93d09b19bbcf0665d918f898aa1a00923b898149e3b1bd034b1113bdd"}}}};
inline void varint(Bytes& out, std::size_t n) {
    do {
        const auto low = static_cast<std::uint32_t>(n % 128U);
        n /= 128U;
        out.push_back(octet(low + (n != 0U ? 128U : 0U)));
    } while (n != 0U);
}
inline void append_word(Bytes& out, std::uint32_t v) {
    for (unsigned j = 0U; j < 4U; ++j)
        out.push_back(octet(v >> (8U * j)));
}
inline void prior_planes(PriorInput& in) {
    const auto c = in.phrases.size();
    in.length.resize(2U * c);
    in.distance.resize(2U * c);
    for (std::size_t i = 0U; i < c; ++i) {
        const auto d = in.phrases[i].distance - 1U, l = in.phrases[i].length - 4U;
        in.distance[i] = octet(d);
        in.distance[c + i] = octet(d >> 8U);
        in.length[i] = octet(l);
        in.length[c + i] = octet(l >> 8U);
    }
    in.price = in.control.size() + in.literal.size() + 4U * c;
}
[[nodiscard]] inline PriorInput prior_input(std::size_t ordinal) {
    require(ordinal < prior.size());
    const auto& s = prior[ordinal];
    const auto motif = iid(s.period, s.seed);
    PriorInput in{};
    in.source.resize(s.n);
    in.phrases.reserve(s.count);
    std::size_t p = 0U;
    auto literal = [&]() {
        in.source[p] = motif[p % s.period];
        in.literal.push_back(in.source[p++]);
    };
    auto add = [&](std::size_t r, std::size_t d, std::size_t l) {
        require(r <= s.n - p && d > 0U && d <= p + r && l >= 4U && l <= s.n - p - r);
        varint(in.control, r);
        append_word(in.plan_wire, static_cast<std::uint32_t>(r));
        append_word(in.plan_wire, static_cast<std::uint32_t>(d));
        append_word(in.plan_wire, static_cast<std::uint32_t>(l));
        for (std::size_t i = 0U; i < r; ++i)
            literal();
        in.phrases.push_back(
            {static_cast<std::uint32_t>(p), static_cast<std::uint32_t>(d), static_cast<std::uint32_t>(l)});
        for (std::size_t i = 0U; i < l; ++i) {
            const auto b = in.source[p - d];
            require(b == motif[p % s.period]);
            in.source[p++] = b;
        }
    };
    add(s.period, s.period, s.first);
    constexpr std::array<std::size_t, 4U> ls{4U, 8U, 40U, 68U};
    constexpr std::array<std::size_t, 6U> ds{1U, 13U, 31U, 7U, 17U, 23U};
    for (std::size_t i = 0U; p < s.n; ++i) {
        const auto r = s.kind == 0U ? 3U : i % 2U ? 14U : 0U;
        const auto l = s.kind == 0U ? 83U : ls[i % ls.size()];
        const auto d = s.period * (s.kind == 0U ? 1U : ds[i % ds.size()]);
        if (s.n - p < r + 4U)
            break;
        add(r, d, (std::min)(static_cast<std::size_t>(l), s.n - p - r));
    }
    varint(in.control, s.n - p);
    while (p < s.n)
        literal();
    prior_planes(in);
    require(in.phrases.size() == s.count && in.literal.size() == s.literals);
    const std::array<View, 6U> roles{in.source, in.literal, in.plan_wire, in.control, in.length, in.distance};
    for (std::size_t i = 0U; i < roles.size(); ++i)
        require(hash_hex(roles[i]) == s.hashes[i]);
    return in;
}
[[nodiscard]] inline Bytes prior_js_body() {
    return unhex("465a43524a53303100000100010000000400000000000000030000000900000045000000020000000100000001000000"
                 "000000000000000000000000000000000000000000000000010000000100000000000000000000009fffdfff08000000"
                 "000c41aa419ca5");
}
}  // namespace flitz::codec::v1::test_data

// Frozen invented record-lane controls. No data input, corpus, timing or device.
#include "owned_paid_record_lane_v1.hpp"
#include "owned_v2_sha256.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <initializer_list>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
namespace d = flitz::research::paid_record_lane_v1;
namespace v = flitz::codec::v1;
namespace sha = flitz::research::app_owned_v2::digest;
using d::Byte;
using d::Digest;
using d::Mutable;
using d::View;
using Bytes = std::vector<Byte>;
using Desc = std::array<Byte, d::descriptor_bytes>;
constexpr Byte sentinel{0xa5U};
std::size_t checks = 0U;
void check(bool good) {
    ++checks;
    if (!good)
        throw std::runtime_error("record-lane fixture refused");
}
[[nodiscard]] Byte octet(std::uint32_t x) noexcept {
    return static_cast<Byte>(x & 255U);
}
[[nodiscard]] unsigned value(Byte x) noexcept {
    return std::to_integer<unsigned>(x);
}
[[nodiscard]] std::uint32_t next(std::uint32_t& x) noexcept {
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    return x & 255U;
}
[[nodiscard]] Digest hex(std::string_view s) {
    check(s.size() == 64U);
    Digest out{};
    const auto digit = [](char c) -> unsigned {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        if (c >= 'a' && c <= 'f')
            return static_cast<unsigned>(c - 'a') + 10U;
        throw std::runtime_error("digest");
    };
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>(16U * digit(s[2U * i]) + digit(s[2U * i + 1U]));
    return out;
}
void append(Bytes& out, std::initializer_list<std::uint32_t> row) {
    for (const auto x : row)
        out.push_back(octet(x));
}
void tail(Bytes& out, std::string_view s) {
    check(s.size() % 2U == 0U);
    for (std::size_t i = 0U; i < s.size(); i += 2U) {
        const auto digit = [](char c) -> unsigned {
            if (c >= '0' && c <= '9')
                return static_cast<unsigned>(c - '0');
            if (c >= 'a' && c <= 'f')
                return static_cast<unsigned>(c - 'a') + 10U;
            throw std::runtime_error("tail");
        };
        out.push_back(static_cast<Byte>(digit(s[i]) * 16U + digit(s[i + 1U])));
    }
}
struct Spec {
    std::string_view id;
    std::size_t n;
    std::string_view digest;
    bool target;
};
constexpr std::array<Spec, 9U> specs{{
    {"CROSS3", 49152U, "d5c41d77da4415e5662e50685f376d32a07e235844f2c6c8f6bbd4b58deb05b7", true},
    {"CROSS5_NOISY", 40963U, "1104644407a602d9d3c78fa754c62e06e868d39f6ef32d99d530af10c15a12b2", true},
    {"CROSS9_MIXED", 36871U, "f59a0dc5221e8f7a684dc493d44c0ee9d6297e5efbdfac69d05a6a965d84a839", true},
    {"CROSS12_MAX", 65536U, "1e7fcaed5f891c855a62e1e27b673840bbc1707791281663cc086880a58cbe7b", true},
    {"UNSTRUCTURED_RANDOM", 65521U, "5abd25e84bf1a933d8283b8bf88fd6ecf126853588ec55e3918554a677ffb737", false},
    {"TEMPORAL16_NO_CROSS_INTENT", 65531U, "250560b222553380723aba4db5d44c03ccda45aa79972b901d929646957dc5c6", false},
    {"REPEATED_MOTIF", 34997U, "6d0e18c1b2969fe227f55b7f93599943d62b215df888bc917ca862fe626c3f77", false},
    {"SAMPLE_ALIAS24", 65536U, "0a3a73d9381cb78d9f8c91485b688bed82cf2be6c997632c796b4d174a6aa0b9", false},
    {"SHORT_NO_OFFER", 47U, "44bf8d91d3e74f73696ecc117c78daadfad743c3b40d07caaab2913c46994d69", false},
}};
[[nodiscard]] Bytes fixture(std::size_t k) {
    const auto& spec = specs.at(k);
    Bytes out;
    out.reserve(spec.n);
    switch (k) {
    case 0U: {
        std::uint32_t x = 0x71d40c93U;
        for (std::uint32_t i = 0U; i < 16384U; ++i) {
            const auto a = next(x), b = a ^ (i & 3U);
            append(out, {a, b, b ^ 0xa7U});
        }
        break;
    }
    case 1U: {
        std::uint32_t x = 0x6b391e47U;
        for (std::uint32_t i = 0U; i < 8192U; ++i) {
            const auto a = next(x), b = next(x), n = next(x), c = b ^ 0x80U;
            append(out, {a, b, a ^ (i % 19U == 0U ? n : i % 7U), c, c ^ (i & 7U)});
        }
        tail(out, "e30492");
        break;
    }
    case 2U: {
        std::uint32_t x = 0x512ebac7U;
        for (std::uint32_t i = 0U; i < 4096U; ++i) {
            const auto a = next(x), b = next(x), n = next(x), l1 = a ^ 0x5cU, l3 = a ^ 0x11U;
            const auto l7 = b ^ (i % 23U == 0U ? n : 0U);
            append(out, {a, l1, l1 ^ (i % 5U), l3, b, b ^ (i & 1U), l3 ^ 0xa7U, l7, l7 ^ 0x39U});
        }
        tail(out, "1349008c7211fe");
        break;
    }
    case 3U: {
        std::uint32_t x = 0x9a2c6e71U;
        for (std::uint32_t i = 0U; i < 5461U; ++i) {
            const auto a = next(x), b = next(x), c = next(x), l8 = c ^ (i & 15U), l9 = (i * 3U + 17U) & 255U;
            append(out, {a, a ^ 0xa9U, a ^ (i & 3U), b, b ^ 0x31U, b ^ (i % 16U == 0U ? c : 0U), c, c ^ 0x73U, l8, l9,
                         l8 ^ 0xd5U, l9 ^ 0xa5U});
        }
        tail(out, "2a7dc011");
        break;
    }
    case 4U: {
        std::uint32_t x = 0x3e92c7a5U;
        for (std::size_t i = 0U; i < spec.n; ++i)
            out.push_back(octet(next(x)));
        break;
    }
    case 5U: {
        std::uint32_t x = 0xe4c76319U;
        std::array<std::uint32_t, 16U> state{};
        for (auto& q : state) {
            q = next(x);
            out.push_back(octet(q));
        }
        for (std::size_t i = 1U; i < 4095U; ++i)
            for (auto& q : state) {
                q = (q + next(x) % 5U + 254U) & 255U;
                out.push_back(octet(q));
            }
        tail(out, "901124fb6c703903220057");
        break;
    }
    case 6U: {
        Bytes motif;
        tail(motif, "17e21b006a1352a0d3096f");
        for (std::size_t i = 0U; i < spec.n; ++i)
            out.push_back(motif[i % motif.size()]);
        break;
    }
    case 7U: {
        std::uint32_t x = 0x0cf1359bU;
        std::array<bool, 2730U> mid{};
        for (std::size_t i = 0U; i < 256U; ++i)
            mid[(2U * i + 1U) * 2730U / 512U] = true;
        for (std::size_t i = 0U; i < 2730U; ++i) {
            std::array<std::uint32_t, 24U> row{};
            for (auto& q : row)
                q = next(x);
            for (std::size_t j = 0U; j < row.size(); ++j)
                out.push_back(octet(mid[i] ? row[0] ^ static_cast<std::uint32_t>(j) : row[j]));
        }
        tail(out, "41700aee31b7296310902ca1346e03f5");
        break;
    }
    case 8U: {
        std::uint32_t x = 0xd810c537U;
        for (std::size_t i = 0U; i < 47U; ++i)
            out.push_back(octet(next(x)));
        break;
    }
    default:
        throw std::runtime_error("fixture id");
    }
    check(out.size() == spec.n && d::hash_frame(out) == hex(spec.digest));
    return out;
}
struct Ranked {
    bool offered{};
    d::Plan plan{};
    std::uint64_t numerator{}, denominator{};
};
struct Oracle {
    std::array<Ranked, 2U> choices{};
    std::uint64_t samples{}, cells{}, reads{};
};
[[nodiscard]] unsigned ref_residual(View src, std::size_t w, std::size_t row, std::size_t lane, std::size_t mode) {
    const auto row_bytes = src.subspan(row * w, w);
    const auto x = value(row_bytes[lane]);
    if (mode == 0U)
        return x;
    if (mode <= 2U) {
        if (row % 128U == 0U)
            return x;
        const auto y = value(src.subspan((row - 1U) * w, w)[lane]);
        return mode == 1U ? x ^ y : (x + 256U - y) % 256U;
    }
    return x ^ value(row_bytes[lane + 2U - mode]);
}
[[nodiscard]] Oracle reference_select(View src) {
    Oracle o{};
    for (const auto w8 : std::array<std::uint8_t, 8U>{3U, 5U, 6U, 9U, 12U, 16U, 24U, 32U}) {
        const auto w = static_cast<std::size_t>(w8), rows = src.size() / w;
        if (rows < 16U)
            continue;
        const auto m = std::min(rows, std::size_t{256U});
        std::array<std::size_t, 256U> sample{};
        for (std::size_t i = 0U; i < m; ++i)
            sample[i] = (2U * i + 1U) * rows / (2U * m);
        std::array<Ranked, 2U> candidates{};
        for (auto& c : candidates) {
            c.offered = true;
            c.plan.width = w8;
            c.denominator = static_cast<std::uint64_t>(w) * m * m;
        }
        for (std::size_t j = 0U; j < w; ++j) {
            std::array<std::uint64_t, 7U> score{};
            const auto available = 3U + std::min(j, std::size_t{4U});
            for (std::size_t mode = 0U; mode < available; ++mode) {
                std::array<unsigned, 256U> sorted{};
                for (std::size_t i = 0U; i < m; ++i) {
                    sorted[i] = ref_residual(src, w, sample[i], j, mode);
                    o.reads += mode == 0U || (mode <= 2U && sample[i] % 128U == 0U) ? 1U : 2U;
                }
                std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(m));
                std::size_t first = 0U;
                while (first < m) {
                    auto last = first + 1U;
                    while (last < m && sorted[last] == sorted[first])
                        ++last;
                    const auto n = last - first;
                    score[mode] += static_cast<std::uint64_t>(n) * n;
                    first = last;
                }
                o.samples += m;
                o.cells += 256U;
            }
            for (std::size_t k = 0U; k < 2U; ++k) {
                const auto n = k == 0U ? 3U : available;
                std::size_t chosen = 0U;
                for (std::size_t i = n; i > 0U; --i)
                    if (score[i - 1U] >= score[chosen])
                        chosen = i - 1U;
                candidates[k].plan.modes[j] = static_cast<std::uint8_t>(chosen);
                candidates[k].numerator += score[chosen];
            }
        }
        for (std::size_t k = 0U; k < 2U; ++k) {
            const auto& c = candidates[k];
            auto& prior = o.choices[k];
            if (k == 1U && std::ranges::none_of(c.plan.modes, [](auto x) { return x > 2U; }))
                continue;
            if (!prior.offered || c.numerator * prior.denominator > prior.numerator * c.denominator)
                prior = c;
        }
    }
    return o;
}
[[nodiscard]] Bytes reference_transform(View src, const d::Plan& plan) {
    const auto w = static_cast<std::size_t>(plan.width), rows = src.size() / w;
    Bytes out;
    out.reserve(src.size());
    for (std::size_t at = 0U; at < rows; at += 128U)
        for (std::size_t lane = 0U; lane < w; ++lane)
            for (std::size_t row = at; row < std::min(rows, at + 128U); ++row)
                out.push_back(static_cast<Byte>(ref_residual(src, w, row, lane, plan.modes[lane])));
    const auto tail_bytes = src.subspan(rows * w);
    out.insert(out.end(), tail_bytes.begin(), tail_bytes.end());
    return out;
}
void put(Mutable b, std::size_t pos, std::uint32_t x, std::size_t length = 4U) {
    for (std::size_t i = 0U; i < length; ++i) {
        b[pos + i] = octet(x);
        x >>= 8U;
    }
}
[[nodiscard]] Digest hash(View x) {
    auto h = d::hash_frame(x);
    check(h.has_value());
    return *h;
}
[[nodiscard]] Desc ref_descriptor(View src, View frame, d::Kind kind, const d::Plan& plan) {
    Desc h{};
    constexpr std::string_view magic = "FLRLC001";
    for (std::size_t i = 0U; i < magic.size(); ++i)
        h[i] = static_cast<Byte>(magic[i]);
    h[8] = static_cast<Byte>(kind);
    if (kind != d::Kind::ordinary) {
        h[9] = static_cast<Byte>(plan.width);
        h[10] = Byte{7U};
        put(h, 16U, static_cast<std::uint32_t>(src.size() / plan.width));
        put(h, 20U, static_cast<std::uint32_t>(src.size() % plan.width));
        for (std::size_t j = 0U; j < plan.modes.size(); ++j)
            h[96U + j] = static_cast<Byte>(plan.modes[j]);
    }
    put(h, 12U, static_cast<std::uint32_t>(src.size()));
    put(h, 24U, static_cast<std::uint32_t>(frame.size()));
    const auto a = hash(frame), b = hash(src);
    std::ranges::copy(a, h.begin() + 32);
    std::ranges::copy(b, h.begin() + 64);
    return h;
}
void cold(View src, View descriptor, Digest authority, View frame, const std::atomic_bool& stop) {
    Bytes full(src.size(), sentinel);
    check(d::decode(descriptor, authority, frame, 0U, full, d::decode_named, stop) == d::Status::ok &&
          std::ranges::equal(full, src));
    const auto k = std::min(src.size(), std::size_t{17U});
    for (const auto offset : std::array<std::size_t, 3U>{0U, (src.size() - k) / 2U, src.size() - k}) {
        Bytes slice(k, sentinel);
        check(d::decode(descriptor, authority, frame, offset, slice, d::decode_named, stop) == d::Status::ok &&
              std::ranges::equal(slice, src.subspan(offset, k)));
    }
}
void run_case(std::size_t index) {
    const auto src = fixture(index);
    std::atomic_bool stop{false};
    const auto oracle = reference_select(src);
    Desc desc{};
    desc.fill(sentinel);
    Bytes capacity(src.size() + v::fixed, sentinel);
    const auto result = d::encode(src, desc, capacity, d::encode_named, stop);
    check(result.status == d::Status::ok && result.written > v::fixed && result.written <= capacity.size());
    const auto frame = View{capacity}.first(result.written);
    check(std::ranges::all_of(View{capacity}.subspan(result.written), [](Byte x) { return x == sentinel; }));
    check(result.descriptor_sha == hash(desc));
    const auto& w = result.work;
    check(w.sample_values == oracle.samples && w.histogram_cells == oracle.cells && w.raw_reads == oracle.reads);
    check(w.arms[0].offered && w.arms[0].plan == d::Plan{});
    for (std::size_t k = 0U; k < 2U; ++k) {
        const auto& actual = w.arms[k + 1U];
        const auto& expected = oracle.choices[k];
        check(actual.offered == expected.offered && actual.plan == expected.plan &&
              actual.numerator == expected.numerator && actual.denominator == expected.denominator);
    }
    std::size_t offered = 0U;
    for (std::size_t k = 0U; k < w.arms.size(); ++k) {
        const auto& arm = w.arms[k];
        if (!arm.offered) {
            check(arm == d::Arm{});
            continue;
        }
        ++offered;
        check(arm.frame > 64U && arm.frame <= src.size() + 64U && arm.paid == arm.frame + 160U &&
              arm.meta.logical == src.size() && arm.full_cold == 1U && arm.slice_cold == 3U &&
              arm.old_work.complete_price[static_cast<std::size_t>(arm.meta.codec)] == arm.frame);
        // Independent test-only quote of every actual offered plan. It cannot
        // change the production choice, and only the old V1 encoder is added.
        const auto original_or_transform = k == 0U ? src : reference_transform(src, arm.plan);
        Bytes independent(original_or_transform.size() + v::fixed, sentinel);
        const auto q = v::encode(original_or_transform, independent, v::encode_named, stop);
        check(q.status == v::Status::ok && q.written == arm.frame && q.meta == arm.meta && q.work == arm.old_work);
        independent.resize(q.written);
        const auto own = ref_descriptor(src, independent, static_cast<d::Kind>(k), arm.plan);
        const auto authority = hash(own);
        check(authority == arm.descriptor_sha && arm.paid == independent.size() + 160U);
        if (k == static_cast<std::size_t>(result.kind)) {
            check(own == desc && std::ranges::equal(independent, frame));
        }
        cold(src, own, authority, independent, stop);
    }
    auto strongest = d::Kind::ordinary;
    auto paid = w.arms[0].paid;
    if (w.arms[1].offered && w.arms[1].paid < paid) {
        strongest = d::Kind::no_cross;
        paid = w.arms[1].paid;
    }
    check(w.strongest == strongest && w.strongest_paid == paid);
    auto selected = strongest;
    if (w.arms[2].offered && w.arms[2].paid < paid)
        selected = d::Kind::cross;
    const auto& chosen = w.arms[static_cast<std::size_t>(selected)];
    check(result.kind == selected && result.written == chosen.frame && w.selected_paid == chosen.paid &&
          chosen.paid <= paid && chosen.descriptor_sha == result.descriptor_sha);
    check(desc == ref_descriptor(src, frame, selected, chosen.plan));
    if (index == 8U)
        check(offered == 1U);
    cold(src, desc, result.descriptor_sha, frame, stop);
    std::cout << "RECORD_LANE_CASE index=" << index << " name=" << specs[index].id << " logical=" << src.size()
              << " ordinary=" << w.arms[0].paid << " noCross=" << w.arms[1].paid << " cross=" << w.arms[2].paid
              << " strongest=" << paid << " selected=" << chosen.paid << " target=" << specs[index].target
              << " crossWin=" << (selected == d::Kind::cross)
              << " widthNoCross=" << static_cast<unsigned>(w.arms[1].plan.width)
              << " widthCross=" << static_cast<unsigned>(w.arms[2].plan.width) << " offers=" << offered
              << " full=" << 2U * offered + 1U << " slices=" << 3U * (2U * offered + 1U) << " fast=" << offered
              << " independentOld=" << offered << " sample=" << w.sample_values << " cells=" << w.histogram_cells
              << " reads=" << w.raw_reads << " checks=" << checks << '\n';
}
void kat() {
    Bytes maximum(65600U);
    for (std::size_t i = 0U; i < maximum.size(); ++i)
        maximum[i] = octet((static_cast<std::uint32_t>(i) * 73U + 19U) ^ (static_cast<std::uint32_t>(i >> 5U) * 17U));
    check(d::hash_frame(maximum) == hex("e97e4c55ff0c19285d00658f91ec97f4c5ca72452ebf124e02aafdd0491355a6"));
    check(!sha::sha256(maximum).has_value());
    for (const auto n : std::array<std::size_t, 8U>{0U, 1U, 55U, 56U, 64U, 112U, 65536U, 65599U})
        check(d::hash_frame(View{maximum}.first(n)) == sha::sha256(View{maximum}.first(n)));
    check(!d::hash_frame(Bytes(65601U)).has_value());
    Bytes src(389U);
    for (std::size_t i = 0U; i < src.size(); ++i)
        src[i] = octet(static_cast<std::uint32_t>(29U * i + i / 3U));
    std::atomic_bool stop{false};
    const d::Plan no_cross{3U, {0U, 1U, 2U}}, cross{3U, {0U, 3U, 4U}};
    const std::array<d::Plan, 3U> plans{d::Plan{}, no_cross, cross};
    std::array<Desc, 3U> headers{};
    std::array<Bytes, 3U> frames{};
    for (std::size_t i = 0U; i < 3U; ++i) {
        auto t = i == 0U ? src : reference_transform(src, plans[i]);
        auto& frame = frames[i];
        frame.resize(t.size() + v::fixed);
        const auto q = v::encode(t, frame, v::encode_named, stop);
        check(q.status == v::Status::ok && q.written > 64U);
        frame.resize(q.written);
        headers[i] = ref_descriptor(src, frame, static_cast<d::Kind>(i), plans[i]);
        cold(src, headers[i], hash(headers[i]), frame, stop);
    }
    std::size_t refused = 0U;
    const auto reject = [&](View h, Digest authority, View frame) {
        Bytes out(17U, sentinel);
        check(d::decode(h, authority, frame, 0U, out, d::decode_named, stop) != d::Status::ok);
        check(std::ranges::all_of(out, [](Byte x) { return x == sentinel; }));
        ++refused;
    };
    const auto edit = [&](std::size_t arm, std::size_t offset, std::uint32_t word, std::size_t extent = 1U) {
        auto h = headers[arm];
        put(h, offset, word, extent);
        reject(h, hash(h), frames[arm]);
    };
    reject(View{headers[0]}.first(127U), hash(View{headers[0]}.first(127U)), frames[0]);
    Bytes extra(headers[0].begin(), headers[0].end());
    extra.push_back(Byte{});
    reject(extra, hash(extra), frames[0]);
    edit(0U, 0U, 0U);
    edit(0U, 8U, 3U);
    edit(0U, 9U, 3U);
    edit(0U, 10U, 7U);
    edit(0U, 16U, 1U, 4U);
    edit(0U, 20U, 1U, 4U);
    edit(0U, 96U, 1U);
    edit(1U, 9U, 8U);
    edit(1U, 10U, 6U);
    edit(1U, 12U, 0U, 4U);
    edit(1U, 12U, 65537U, 4U);
    edit(1U, 16U, 130U, 4U);
    edit(1U, 20U, 0U, 4U);
    edit(1U, 24U, 63U, 4U);
    edit(1U, 24U, 65601U, 4U);
    edit(1U, 11U, 1U);
    edit(1U, 28U, 1U);
    edit(1U, 99U, 1U);
    edit(1U, 97U, 3U);
    edit(1U, 8U, 2U);
    edit(2U, 96U, 3U);
    edit(2U, 98U, 6U);
    edit(2U, 98U, 7U);
    check(refused == 25U);
    reject(headers[2], Digest{}, frames[2]);
    auto damaged = frames[2];
    damaged.back() ^= Byte{1U};
    reject(headers[2], hash(headers[2]), damaged);
    auto changed = headers[2];
    changed[64] ^= Byte{1U};
    reject(changed, hash(changed), frames[2]);
    changed = headers[0];
    changed[64] ^= Byte{1U};
    reject(changed, hash(changed), frames[0]);
    const auto& h = headers[2];
    const auto& frame = frames[2];
    const auto auth = hash(h);
    Bytes out(17U, sentinel);
    check(d::decode(h, auth, frame, src.size(), out, d::decode_named, stop) == d::Status::extent);
    check(d::decode(h, auth, frame, 0U, out, d::decode_named - 1U, stop) == d::Status::budget);
    check(std::ranges::all_of(out, [](Byte x) { return x == sentinel; }));
    auto mutable_frame = frame;
    check(d::decode(h, auth, mutable_frame, 0U, Mutable{mutable_frame}.first(17U), d::decode_named, stop) ==
          d::Status::alias);
    check(mutable_frame == frame);
    const std::atomic_bool cancelled{true};
    check(d::decode(h, auth, frame, 0U, out, d::decode_named, cancelled) == d::Status::cancelled);
    check(std::ranges::all_of(out, [](Byte x) { return x == sentinel; }));
    Desc desc{};
    desc.fill(sentinel);
    Bytes capacity(src.size() + 64U, sentinel);
    check(d::encode(src, desc, capacity, d::encode_named, cancelled).status == d::Status::cancelled);
    // The final monotonic stop load is a source contract, not a timed test claim.
    check(d::encode(src, desc, capacity, d::encode_named - 1U, stop).status == d::Status::budget);
    check(d::encode(src, desc, Mutable{capacity}.first(capacity.size() - 1U), d::encode_named, stop).status ==
          d::Status::extent);
    check(d::encode(View{capacity}.first(src.size()), desc, capacity, d::encode_named, stop).status ==
          d::Status::alias);
    check(std::ranges::all_of(desc, [](Byte x) { return x == sentinel; }) &&
          std::ranges::all_of(capacity, [](Byte x) { return x == sentinel; }));
    std::cout << "RECORD_LANE_KAT maxhash=65600 boundary=65599 refused=" << refused
              << " full=3 slices=9 checks=" << checks << '\n';
}
}  // namespace
int main(int argc, char** argv) {
    try {
        if (argc != 2)
            throw std::runtime_error("fixed mode");
        const std::string_view mode{argv[1]};
        if (mode == "KAT")
            kat();
        else if (mode.size() == 5U && mode.substr(0U, 4U) == "CASE" && mode[4] >= '0' && mode[4] <= '8')
            run_case(static_cast<std::size_t>(mode[4] - '0'));
        else
            throw std::runtime_error("fixed mode");
        return 0;
    } catch (const std::exception&) {
        std::cerr << "RECORD_LANE_HOLD check=" << checks << '\n';
        return 1;
    }
}

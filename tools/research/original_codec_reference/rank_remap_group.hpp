#pragma once

// Original bounded rank remapping experiment, distinct private wire.
// Uses mathematically reversible known transforms, not copied expression.
#include "blocksort_group.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::rank_remap_group {
namespace bg = flitzzip::research::blocksort_group;
namespace bs = flitzzip::research::cyclic_blocksort;
namespace split = flitzzip::research::lexical_split;
namespace atom = flitzzip::research::direct_atom;
using bg::Bytes;
using bg::Group;
using bg::View;
inline constexpr std::size_t kHeader = 60U;
inline constexpr std::size_t kMaxWire = kHeader + bg::kMaxRows * bg::kDirectory + 2U * bg::kMaxStream;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'B'}, std::byte{'R'},
                                                  std::byte{'G'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
enum class Mode : std::uint32_t {
    reverse = 1U,
    rotate2 = 2U,
    rotate4 = 3U,
    rotate6 = 4U,
    gray_reverse = 5U,
    classes = 6U
};
inline void need(bool value, const char* message) {
    bg::need(value, message);
}
inline unsigned reverse(unsigned x) {
    unsigned out = 0U;
    for (unsigned i = 0U; i < 8U; ++i) {
        out = (out << 1U) | ((x >> i) & 1U);
    }
    return out;
}
inline unsigned rotate(unsigned x, unsigned shift) {
    need(x <= 255U && shift > 0U && shift < 8U, "rank rotate bound");
    return ((x << shift) | (x >> (8U - shift))) & 255U;
}
inline unsigned remap(unsigned x, Mode mode, bool inverse) {
    need(x <= 255U, "rank byte extent");
    switch (mode) {
    case Mode::reverse:
        return reverse(x);
    case Mode::rotate2:
    case Mode::rotate4:
    case Mode::rotate6: {
        const auto shift = (static_cast<unsigned>(mode) - 1U) * 2U;
        return rotate(x, inverse ? 8U - shift : shift);
    }
    case Mode::gray_reverse:
        if (!inverse) {
            return reverse(x ^ (x >> 1U));
        }
        x = reverse(x);
        x ^= x >> 1U;
        x ^= x >> 2U;
        x ^= x >> 4U;
        return x;
    case Mode::classes:
        break;
    }
    throw std::invalid_argument("rank permutation mode");
}
inline Bytes map(View source, Mode mode, bool inverse) {
    need(!source.empty() && source.size() <= bg::kMaxLogical, "rank map extent");
    Bytes out;
    out.reserve(source.size());
    for (auto v : source) {
        out.push_back(bs::byte(remap(bs::octet(v), mode, inverse)));
    }
    return out;
}
struct Lanes {
    Bytes classes;
    Bytes residual;
    std::size_t bits{};
};
inline unsigned width(unsigned cls) {
    need(cls <= 8U, "rank class bound");
    return cls == 8U ? 0U : cls;
}
inline Lanes factor(View ranks) {
    need(!ranks.empty() && ranks.size() <= bg::kMaxLogical, "rank factor extent");
    Lanes lanes{};
    lanes.classes.reserve(ranks.size());
    lanes.residual.reserve((7U * ranks.size() + 7U) / 8U);
    for (auto v : ranks) {
        const auto n = bs::octet(v) + 1U;
        unsigned cls = 0U;
        while ((1U << (cls + 1U)) <= n) {
            ++cls;
        }
        lanes.classes.push_back(bs::byte(cls));
        const auto rem = n - (1U << cls);
        const auto w = width(cls);
        need(w != 0U || rem == 0U, "rank singleton class residual");
        for (unsigned k = 0U; k < w; ++k) {
            if (lanes.bits % 8U == 0U) {
                lanes.residual.push_back(std::byte{});
            }
            if (((rem >> k) & 1U) != 0U) {
                lanes.residual.back() |= bs::byte(1U << (lanes.bits % 8U));
            }
            ++lanes.bits;
        }
    }
    need(lanes.bits <= 7U * ranks.size(), "rank factor bit bound");
    return lanes;
}
inline Bytes unfactor(View classes, View residual, std::size_t bits) {
    need(!classes.empty() && classes.size() <= bg::kMaxLogical && bits <= 7U * classes.size() &&
             residual.size() == (bits + 7U) / 8U,
         "rank factor metadata");
    if (bits % 8U != 0U) {
        need((bs::octet(residual.back()) >> (bits % 8U)) == 0U, "rank factor high padding");
    }
    std::size_t expected = 0U;
    for (auto item : classes) {
        const auto w = width(bs::octet(item));
        need(w <= bits - expected, "rank factor bit contribution");
        expected += w;
    }
    need(expected == bits, "rank factor exact bit contribution");
    Bytes ranks;
    ranks.reserve(classes.size());
    std::size_t cursor = 0U;
    for (auto item : classes) {
        const auto cls = bs::octet(item);
        const auto w = width(cls);
        unsigned rem = 0U;
        for (unsigned k = 0U; k < w; ++k) {
            rem |= ((bs::octet(residual[cursor / 8U]) >> (cursor % 8U)) & 1U) << k;
            ++cursor;
        }
        const auto n = (1U << cls) + rem;
        need(n != 0U && n <= 256U, "rank factor decoded extent");
        ranks.push_back(bs::byte(n - 1U));
    }
    need(cursor == bits, "rank factor tail");
    return ranks;
}
inline std::uint32_t checksum(View wire) {
    need(wire.size() >= kHeader && wire.size() <= kMaxWire, "rank wire checksum extent");
    std::uint32_t state = 0xffffffffU;
    for (std::size_t i = 0U; i < wire.size(); ++i) {
        state ^= i >= 40U && i < 44U ? 0U : bs::octet(wire[i]);
        for (unsigned j = 0U; j < 8U; ++j) {
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0x82f63b78U : 0U);
        }
    }
    return ~state;
}
inline void push32(Bytes& value, std::size_t item) {
    need(item <= kMaxWire || item <= 7U * bg::kMaxLogical, "rank scalar bound");
    atom::put(value, static_cast<std::uint32_t>(item), 4U);
}
inline bool valid_body(const split::Row& body, std::size_t logical) {
    return logical <= bg::kMaxStream && (body.coded ? logical != 0U && !body.body.empty() && body.body.size() < logical
                                                    : body.body.size() == logical);
}
inline Bytes make(Group source, Mode mode, std::size_t primary, const split::Row& main, std::size_t main_logical,
                  const split::Row& residual, std::size_t residual_logical, std::size_t bits) {
    const auto total = bg::logical(source);
    const auto tag = static_cast<std::uint32_t>(mode);
    need(tag >= 1U && tag <= 6U && primary <= total && main_logical == total && valid_body(main, main_logical) &&
             valid_body(residual, residual_logical) &&
             (mode == Mode::classes ? bits <= 7U * total && residual_logical == (bits + 7U) / 8U
                                    : bits == 0U && residual_logical == 0U),
         "rank wire admission");
    const auto extent = kHeader + source.size() * bg::kDirectory + main.body.size() + residual.body.size();
    Bytes out(kMagic.begin(), kMagic.end());
    for (auto item : {extent, source.size(), total, static_cast<std::size_t>(tag), primary, main_logical,
                      main.body.size(), static_cast<std::size_t>(main.coded), std::size_t{0U}, residual_logical,
                      residual.body.size(), static_cast<std::size_t>(residual.coded), bits}) {
        push32(out, item);
    }
    for (const auto& row : source) {
        push32(out, row.size());
        atom::put(out, atom::crc(row), 4U);
    }
    atom::append(out, main.body);
    atom::append(out, residual.body);
    need(out.size() == extent, "rank wire exact extent");
    bg::store32(out, 40U, checksum(out));
    return out;
}
inline Bytes decode_lane(View body, std::size_t logical, bool coded) {
    if (logical == 0U) {
        need(body.empty() && !coded, "rank empty lane");
        return {};
    }
    return split::restore_row(body, logical, coded);
}
inline std::vector<Bytes> decode(View wire) {
    need(wire.size() >= kHeader && wire.size() <= kMaxWire && std::equal(kMagic.begin(), kMagic.end(), wire.begin()) &&
             atom::get(wire, 8U, 4U) == wire.size() && atom::get(wire, 40U, 4U) == checksum(wire),
         "rank wire exact checksum/extent");
    const auto field = [&](std::size_t off) { return static_cast<std::size_t>(atom::get(wire, off, 4U)); };
    const auto count = field(12U), total = field(16U), tag = field(20U), primary = field(24U), ml = field(28U),
               ms = field(32U), mc = field(36U), rl = field(44U), rs = field(48U), rc = field(52U), bits = field(56U);
    need(count != 0U && count <= bg::kMaxRows && count <= (wire.size() - kHeader) / bg::kDirectory && total != 0U &&
             total <= bg::kMaxLogical && tag >= 1U && tag <= 6U && primary <= total && ml == total && mc <= 1U &&
             rc <= 1U && rl <= bg::kMaxStream && ms != 0U && (mc == 1U ? ms < ml : ms == ml) &&
             (rc == 1U ? rs != 0U && rs < rl : rs == rl) &&
             (tag == 6U ? bits <= 7U * total && rl == (bits + 7U) / 8U : bits == 0U && rl == 0U),
         "rank wire scalar admission");
    const auto start = kHeader + count * bg::kDirectory;
    need(ms <= wire.size() - start && rs == wire.size() - start - ms, "rank wire payload extent");
    std::vector<std::pair<std::size_t, std::uint32_t>> rows;
    rows.reserve(count);
    std::size_t sum = 0U;
    for (std::size_t i = 0U; i < count; ++i) {
        const auto off = kHeader + i * bg::kDirectory;
        const auto n = field(off);
        need(n != 0U && n <= bg::kMaxRow && n <= total - sum, "rank wire row extent");
        rows.emplace_back(n, atom::get(wire, off + 4U, 4U));
        sum += n;
    }
    need(sum == total, "rank wire row coverage");
    const auto first = decode_lane(wire.subspan(start, ms), ml, mc == 1U);
    const auto second = decode_lane(wire.subspan(start + ms, rs), rl, rc == 1U);
    const auto ranks = tag == 6U ? unfactor(first, second, bits) : map(first, static_cast<Mode>(tag), true);
    const auto bytes = bs::restore(bs::inverse_recency(ranks), primary);
    need(bytes.size() == total, "rank wire decoded size");
    std::vector<Bytes> out;
    out.reserve(count);
    std::size_t cursor = 0U;
    for (const auto& [n, crc] : rows) {
        const auto row = View(bytes).subspan(cursor, n);
        need(atom::crc(row) == crc, "rank wire decoded row CRC");
        out.emplace_back(row.begin(), row.end());
        cursor += n;
    }
    return out;
}
inline std::vector<split::Row> choices(View body) {
    std::vector<split::Row> r;
    r.push_back({Bytes(body.begin(), body.end()), false});
    if (!body.empty()) {
        auto coded = split::encode_row(body, 9U);
        if (coded.coded) {
            r.push_back(std::move(coded));
        }
    }
    return r;
}
struct Offer {
    Mode mode{};
    unsigned flags{};
    Bytes wire;
};
inline std::vector<Offer> offers(Group source) {
    const auto n = bg::logical(source);
    Bytes joined;
    joined.reserve(n);
    for (const auto& row : source) {
        atom::append(joined, row);
    }
    const auto t = bs::sort(joined);
    const auto ranks = bs::recency(t.column);
    std::vector<Offer> out;
    out.reserve(14U);
    const split::Row empty{{}, false};
    for (unsigned tag = 1U; tag <= 5U; ++tag) {
        const auto mode = static_cast<Mode>(tag);
        const auto mapped = map(ranks, mode, false);
        for (const auto& main : choices(mapped)) {
            out.push_back({mode, static_cast<unsigned>(main.coded),
                           make(source, mode, t.primary, main, mapped.size(), empty, 0U, 0U)});
        }
    }
    const auto lanes = factor(ranks);
    const auto main_forms = choices(lanes.classes);
    const auto residual_forms = choices(lanes.residual);
    for (const auto& main : main_forms) {
        for (const auto& res : residual_forms) {
            const auto flags = static_cast<unsigned>(main.coded) | (static_cast<unsigned>(res.coded) << 1U);
            out.push_back({Mode::classes, flags,
                           make(source, Mode::classes, t.primary, main, lanes.classes.size(), res,
                                lanes.residual.size(), lanes.bits)});
        }
    }
    need(out.size() >= 6U && out.size() <= 14U, "rank wire offer bound");
    return out;
}
}  // namespace flitzzip::research::rank_remap_group

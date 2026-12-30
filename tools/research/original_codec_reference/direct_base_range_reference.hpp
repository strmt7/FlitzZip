#pragma once
#include "direct_atom_gap_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

// Standalone private direct immutable-base grammar. No public method,
// recursive reference, externally supplied dictionary, or native GPU role.
namespace flitzzip::research::direct_base_range {
namespace atom = flitzzip::research::direct_atom;
namespace gap = flitzzip::research::direct_atom_gap;
namespace entropy = flitzzip::research::rans_reference;
using Bytes = atom::Bytes;
using Pair = atom::Pair;
inline constexpr std::size_t kMax = atom::kMax;
inline constexpr std::size_t kMin = 8U;
inline constexpr std::size_t kTokenBytes = 6U;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'R'}, std::byte{'A'},
                                                  std::byte{'N'}, std::byte{'G'}, std::byte{'E'}, std::byte{'1'}};
struct Match {
    std::uint32_t offset = 0U, length = 0U;
    friend bool operator==(const Match&, const Match&) = default;
};
struct Token {
    std::uint32_t target = 0U, base = 0U, length = 0U;
    friend bool operator==(const Token&, const Token&) = default;
};
struct Plan {
    std::vector<Token> tokens;
    Bytes literal;
    std::uint32_t savings = 0U;
};

inline std::vector<Match> discover(std::span<const std::byte> source, std::span<const std::byte> target) {
    if (source.size() > kMax || target.size() > kMax)
        atom::refuse("range input extent");
    // Unique per-member sentinels. Missing suffix-pair rank is zero.
    const auto shift = source.size() + 1U;
    std::vector<std::uint32_t> symbols;
    symbols.reserve(source.size() + target.size() + 2U);
    for (const auto b : source)
        symbols.push_back(std::to_integer<std::uint32_t>(b) + 1U);
    symbols.push_back(257U);
    for (const auto b : target)
        symbols.push_back(std::to_integer<std::uint32_t>(b) + 1U);
    symbols.push_back(258U);
    const auto n = symbols.size();
    std::vector<std::uint32_t> suffix(n), rank = symbols, next(n);
    std::iota(suffix.begin(), suffix.end(), std::uint32_t{0U});
    for (std::size_t width = 1U;; width *= 2U) {
        const auto second = [&](std::uint32_t p) {
            return width < n - p ? rank[static_cast<std::size_t>(p) + width] : 0U;
        };
        // Full integer pair ordering with deterministic inferior index tie;
        // rank equivalence itself deliberately ignores original index.
        std::sort(suffix.begin(), suffix.end(), [&](std::uint32_t a, std::uint32_t b) {
            if (rank[a] != rank[b])
                return rank[a] < rank[b];
            if (second(a) != second(b))
                return second(a) < second(b);
            return a < b;
        });
        std::uint32_t classes = 1U;
        next[suffix[0]] = classes;
        for (std::size_t i = 1U; i < n; ++i) {
            const auto a = suffix[i - 1U], b = suffix[i];
            if (rank[a] != rank[b] || second(a) != second(b))
                ++classes;
            next[b] = classes;
        }
        rank.swap(next);
        if (classes == n)
            break;
        if (width >= n)
            atom::refuse("range suffix convergence");
    }
    std::vector<std::uint32_t> lcp(n);
    std::size_t shared = 0U;
    for (std::size_t i = 0U; i < n; ++i) {
        const auto r = rank[i] - 1U;
        if (r == 0U) {
            shared = 0U;
            continue;
        }
        const auto j = static_cast<std::size_t>(suffix[r - 1U]);
        while (shared < n - i && shared < n - j && symbols[i + shared] == symbols[j + shared])
            ++shared;
        lcp[r] = static_cast<std::uint32_t>(shared);
        if (shared != 0U)
            --shared;
    }
    std::vector<Match> result(target.size());
    const auto in_target = [&](std::uint32_t p) { return p >= shift && p < shift + target.size(); };
    auto nearest = UINT32_MAX;
    auto running = UINT32_MAX;
    for (std::size_t r = 0U; r < n; ++r) {
        const auto p = suffix[r];
        if (p < source.size()) {
            nearest = p;
            running = UINT32_MAX;
        } else if (nearest != UINT32_MAX) {
            running = std::min(running, lcp[r]);
            if (in_target(p))
                result[p - shift] = {nearest, running};
        }
    }
    nearest = UINT32_MAX;
    running = UINT32_MAX;
    for (std::size_t r = n; r > 0U;) {
        --r;
        const auto p = suffix[r];
        if (p < source.size()) {
            nearest = p;
            running = UINT32_MAX;
        } else if (nearest != UINT32_MAX) {
            if (r + 1U >= n)
                atom::refuse("range reverse scan");
            running = std::min(running, lcp[r + 1U]);
            if (in_target(p)) {
                auto& prior = result[p - shift];
                if (running > prior.length || (running == prior.length && nearest < prior.offset))
                    prior = {nearest, running};
            }
        }
    }
    for (std::size_t i = 0U; i < result.size(); ++i) {
        const auto& m = result[i];
        if (m.offset > source.size() || m.length > source.size() - m.offset || m.length > target.size() - i)
            atom::refuse("range match extent");
    }
    return result;
}

namespace detail {
struct Price {
    std::uint32_t score = 0U, index = UINT32_MAX;
};
inline Price better(Price a, Price b) {
    if (a.index == UINT32_MAX)
        return b;
    if (b.index == UINT32_MAX)
        return a;
    if (a.score != b.score)
        return a.score > b.score ? a : b;
    return a.index > b.index ? a : b;
}
class RangeMax {
  public:
    explicit RangeMax(std::size_t count) {
        if (count == 0U || count > kMax + 1U)
            atom::refuse("range price count");
        while (leaves_ < count)
            leaves_ *= 2U;
        tree_.resize(2U * leaves_);
    }
    void put(std::size_t index, std::uint32_t score) {
        if (index >= leaves_)
            atom::refuse("range price index");
        auto p = leaves_ + index;
        tree_[p] = {score, static_cast<std::uint32_t>(index)};
        while (p > 1U) {
            p /= 2U;
            tree_[p] = better(tree_[2U * p], tree_[2U * p + 1U]);
        }
    }
    Price query(std::size_t lo, std::size_t hi) const {
        if (lo > hi || hi >= leaves_)
            atom::refuse("range price query");
        auto a = lo + leaves_, b = hi + leaves_ + 1U;
        Price best{};
        while (a < b) {
            if ((a & 1U) != 0U)
                best = better(best, tree_[a++]);
            if ((b & 1U) != 0U)
                best = better(best, tree_[--b]);
            a /= 2U;
            b /= 2U;
        }
        if (best.index == UINT32_MAX)
            atom::refuse("range absent price");
        return best;
    }

  private:
    std::size_t leaves_ = 1U;
    std::vector<Price> tree_;
};
}  // namespace detail

inline Plan plan(std::span<const std::byte> source, std::span<const std::byte> target) {
    const auto matches = discover(source, target);
    const auto n = target.size();
    detail::RangeMax prices(n + 1U);
    std::vector<std::uint32_t> savings(n + 1U), length(n);
    prices.put(n, static_cast<std::uint32_t>(n));
    for (std::size_t i = n; i > 0U;) {
        --i;
        savings[i] = savings[i + 1U];
        if (matches[i].length >= kMin) {
            const auto q = prices.query(i + kMin, i + matches[i].length);
            if (q.score < i + kTokenBytes || q.index < i + kMin || q.index > i + matches[i].length)
                atom::refuse("range price invariant");
            const auto gain = q.score - static_cast<std::uint32_t>(i + kTokenBytes);
            if (gain >= savings[i]) {
                savings[i] = gain;
                length[i] = q.index - static_cast<std::uint32_t>(i);
            }
        }
        if (savings[i] > n - i)
            atom::refuse("range price extent");
        prices.put(i, savings[i] + static_cast<std::uint32_t>(i));
    }
    Plan result;
    result.savings = savings[0];
    result.literal.reserve(n);
    for (std::size_t i = 0U; i < n;) {
        const auto count = length[i], offset = matches[i].offset;
        if (count != 0U) {
            if (count < kMin || offset > source.size() || count > source.size() - offset || count > n - i ||
                !std::equal(source.begin() + static_cast<std::ptrdiff_t>(offset),
                            source.begin() + static_cast<std::ptrdiff_t>(offset + count),
                            target.begin() + static_cast<std::ptrdiff_t>(i)))
                atom::refuse("range selected bytes");
            result.tokens.push_back({static_cast<std::uint32_t>(i), offset, count});
            i += count;
        } else {
            result.literal.push_back(target[i++]);
        }
    }
    if (result.tokens.size() * kTokenBytes + result.literal.size() != n - result.savings)
        atom::refuse("range raw price");
    return result;
}

inline std::uint32_t frame_crc(std::span<const std::byte> wire) noexcept {
    // All header fields and body are included, with the checksum word zero.
    std::uint32_t state = 0xFFFFFFFFU;
    for (std::size_t i = 0U; i < wire.size(); ++i) {
        if (i < 16U || i >= 20U)
            state ^= std::to_integer<std::uint32_t>(wire[i]);
        for (unsigned bit = 0U; bit < 8U; ++bit)
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0x82F63B78U : 0U);
    }
    return ~state;
}

inline Bytes candidate(const Pair& pair, unsigned owner) {
    if (owner > 2U || pair[0].size() > kMax || pair[1].size() > kMax)
        atom::refuse("range candidate extent");
    std::array<Bytes, 2U> body = pair;
    std::array<std::uint32_t, 2U> counts{}, modes{};
    std::uint32_t target_logical = 0U;
    if (owner != 0U) {
        const auto base_index = static_cast<std::size_t>(owner - 1U), target_index = 1U - base_index;
        const auto selected = plan(pair[base_index], pair[target_index]);
        if (selected.tokens.empty())
            return {};
        counts[target_index] = static_cast<std::uint32_t>(selected.tokens.size());
        auto& target = body[target_index];
        target.clear();
        for (const auto& token : selected.tokens) {
            atom::put(target, token.target, 2U);
            atom::put(target, token.base, 2U);
            atom::put(target, token.length - 1U, 2U);
        }
        atom::append(target, selected.literal);
        if (target.size() > pair[target_index].size())
            atom::refuse("range target logical extent");
        target_logical = static_cast<std::uint32_t>(target.size());
    }
    for (std::size_t i = 0U; i < body.size(); ++i) {
        if (body[i].empty())
            continue;
        auto encoded = entropy::encode(body[i], atom::kEntropy, body[i].size());
        if (encoded) {
            body[i] = std::move(*encoded);
            modes[i] = 1U;
        }
    }
    const auto full = atom::kFixed + body[0].size() + body[1].size();
    Bytes out(kMagic.begin(), kMagic.end());
    atom::put(out, static_cast<std::uint32_t>(full), 4U);
    atom::put(out, owner, 4U);
    atom::put(out, 0U, 4U);
    atom::put(out, target_logical, 4U);
    for (std::size_t i = 0U; i < 2U; ++i) {
        atom::put(out, static_cast<std::uint32_t>(pair[i].size()), 4U);
        atom::put(out, counts[i], 4U);
        atom::put(out, static_cast<std::uint32_t>(body[i].size()), 4U);
        atom::put(out, modes[i], 4U);
        atom::put(out, atom::crc(pair[i]), 4U);
    }
    for (const auto& row : body)
        atom::append(out, row);
    const auto checksum = frame_crc(out);
    for (unsigned i = 0U; i < 4U; ++i)
        out[16U + i] = static_cast<std::byte>((checksum >> (8U * i)) & 255U);
    if (out.size() != full || full > atom::kFixed + pair[0].size() + pair[1].size())
        atom::refuse("range complete size");
    return out;
}

inline Bytes encode(const Pair& pair) {
    auto best = candidate(pair, 0U);
    for (unsigned owner = 1U; owner <= 2U; ++owner) {
        auto trial = candidate(pair, owner);
        if (!trial.empty() && trial.size() < best.size())
            best = std::move(trial);
    }
    return best;
}

inline Pair decode(std::span<const std::byte> wire) {
    if (wire.size() < atom::kFixed || wire.size() > atom::kFixed + 2U * kMax ||
        !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || atom::get(wire, 8U, 4U) != wire.size() ||
        atom::get(wire, 16U, 4U) != frame_crc(wire))
        atom::refuse("range frame");
    const auto owner = atom::get(wire, 12U, 4U), target_logical = atom::get(wire, 20U, 4U);
    if (owner > 2U || (owner == 0U ? target_logical != 0U : target_logical == 0U))
        atom::refuse("range owner");
    struct Row {
        std::uint32_t decoded, count, mode, checksum;
        std::span<const std::byte> stored;
    };
    std::array<Row, 2U> rows{};
    auto cursor = atom::kFixed;
    for (std::size_t i = 0U; i < 2U; ++i) {
        const auto at = atom::kHeader + i * atom::kRow;
        const auto decoded = atom::get(wire, at, 4U), count = atom::get(wire, at + 4U, 4U),
                   size = atom::get(wire, at + 8U, 4U), mode = atom::get(wire, at + 12U, 4U),
                   checksum = atom::get(wire, at + 16U, 4U);
        const bool direct = owner != 0U && i == 2U - owner;
        if (decoded > kMax || cursor > wire.size() || size > wire.size() - cursor ||
            (direct ? (count == 0U || count > decoded / kMin || target_logical < kTokenBytes * count ||
                       target_logical > decoded)
                    : count != 0U))
            atom::refuse("range row shape");
        rows[i] = {decoded, count, mode, checksum, wire.subspan(cursor, size)};
        cursor += size;
    }
    if (cursor != wire.size())
        atom::refuse("range complete extent");
    Pair restored;
    const auto independent = [&](std::size_t i) {
        const auto& row = rows[i];
        restored[i] = atom::restore_body(row.stored, row.decoded, row.mode);
        if (atom::crc(restored[i]) != row.checksum)
            atom::refuse("range base bytes");
    };
    if (owner == 0U) {
        independent(0U);
        independent(1U);
        return restored;
    }
    const auto base_index = static_cast<std::size_t>(owner - 1U), target_index = 1U - base_index;
    independent(base_index);
    const auto& base = restored[base_index];
    const auto& row = rows[target_index];
    const auto body = atom::restore_body(row.stored, target_logical, row.mode);
    auto& out = restored[target_index];
    out.reserve(row.decoded);
    std::size_t literal = kTokenBytes * row.count, previous = 0U, covered = 0U;
    for (std::size_t i = 0U; i < row.count; ++i) {
        const auto at = kTokenBytes * i;
        const auto start = static_cast<std::size_t>(atom::get(body, at, 2U)),
                   from = static_cast<std::size_t>(atom::get(body, at + 2U, 2U));
        // Widen before adding one: length 65536 is valid.
        const auto length = static_cast<std::size_t>(atom::get(body, at + 4U, 2U)) + 1U;
        if (start < previous || start > row.decoded || length < kMin || length > row.decoded - start ||
            from > base.size() || length > base.size() - from || start - previous > body.size() - literal)
            atom::refuse("range coordinate");
        atom::append(out, std::span(body).subspan(literal, start - previous));
        literal += start - previous;
        atom::append(out, std::span(base).subspan(from, length));
        previous = start + length;
        covered += length;
    }
    if (row.decoded - previous != body.size() - literal ||
        kTokenBytes * row.count + row.decoded - covered != target_logical)
        atom::refuse("range literal coverage");
    atom::append(out, std::span(body).subspan(literal));
    if (out.size() != row.decoded || atom::crc(out) != row.checksum)
        atom::refuse("range restored bytes");
    return restored;
}

// Complete previous private frame is an eligible distinct competitor. A tie
// must preserve that exact prior frame, not retag or reinterpret its payload.
inline Bytes choose(const Pair& pair, unsigned effort) {
    auto incumbent = gap::encode(pair, effort);
    auto trial = encode(pair);
    if (trial.size() < incumbent.size())
        return trial;
    return incumbent;
}
inline Pair decode_chosen(std::span<const std::byte> wire) {
    if (wire.size() >= kMagic.size() && std::equal(kMagic.begin(), kMagic.end(), wire.begin()))
        return decode(wire);
    return gap::decode(wire);
}
}  // namespace flitzzip::research::direct_base_range

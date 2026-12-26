#pragma once

// Original bounded reference implementation of a known cyclic block-sort
// transform with one distinguished sentinel. No imported suffix-sort code,
// product wire, novel-primitive or device-performance claim.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::cyclic_blocksort {
using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
inline constexpr std::size_t kMax = 65536U;
inline constexpr std::size_t kAlphabet = 257U;
struct Transform {
    Bytes column;
    std::size_t primary{};
    friend bool operator==(const Transform&, const Transform&) = default;
};
inline void need(bool value, const char* message) {
    if (!value) {
        throw std::invalid_argument(message);
    }
}
inline unsigned octet(std::byte value) noexcept {
    return std::to_integer<unsigned>(value);
}
inline std::byte byte(unsigned value) noexcept {
    return static_cast<std::byte>(value & 255U);
}
inline Transform sort(View source) {
    need(!source.empty() && source.size() <= kMax, "blocksort input extent");
    const auto n = source.size();
    const auto total = n + 1U;
    // Sentinel 0 is unique. Input bytes are ordinal 1..256. Work ranks
    // are 32-bit and arithmetic is bounded by the fixed total<=65537.
    std::vector<std::uint32_t> rank(total), next(total), order(total);
    rank[n] = 0U;
    for (std::size_t i = 0; i < n; ++i) {
        rank[i] = octet(source[i]) + 1U;
    }
    std::iota(order.begin(), order.end(), 0U);
    for (std::size_t width = 1U; width < total; width *= 2U) {
        const auto key = [&](std::uint32_t ordinal) {
            const auto i = static_cast<std::size_t>(ordinal);
            return std::pair{rank[i], rank[(i + width) % total]};
        };
        std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
            const auto ka = key(a);
            const auto kb = key(b);
            return ka == kb ? a < b : ka < kb;
        });
        std::uint32_t classes = 1U;
        next[order[0]] = 0U;
        for (std::size_t i = 1; i < total; ++i) {
            if (key(order[i - 1U]) != key(order[i])) {
                ++classes;
            }
            next[order[i]] = classes - 1U;
        }
        rank.swap(next);
        if (classes == total) {
            break;
        }
        // width is at most 65536 here; the multiplication never overflows.
    }
    // A unique sentinel means every complete rotation is distinct.
    for (std::size_t i = 0; i < total; ++i) {
        need(rank[order[i]] == i, "blocksort final rank uniqueness");
    }
    Transform result{};
    result.column.reserve(n);
    bool primary = false;
    for (std::size_t i = 0; i < total; ++i) {
        const auto rotation = static_cast<std::size_t>(order[i]);
        if (rotation == 0U) {
            need(!primary, "blocksort repeated primary");
            result.primary = i;
            primary = true;
        } else {
            // Previous symbol of rotation is source[rotation-1]. The
            // skipped last-column sentinel belongs solely to rotation 0.
            result.column.push_back(source[rotation - 1U]);
        }
    }
    need(primary && result.column.size() == n && result.primary <= n, "blocksort exact column");
    return result;
}
inline Bytes restore(View column, std::size_t primary) {
    need(!column.empty() && column.size() <= kMax && primary <= column.size(), "blocksort column admission");
    const auto n = column.size();
    const auto total = n + 1U;
    std::vector<std::uint16_t> symbols(total);
    std::array<std::uint32_t, kAlphabet> count{};
    for (std::size_t i = 0, j = 0; i < total; ++i) {
        const auto symbol = i == primary ? 0U : octet(column[j++]) + 1U;
        symbols[i] = static_cast<std::uint16_t>(symbol);
        ++count[symbol];
    }
    need(count[0] == 1U, "blocksort unique sentinel");
    std::array<std::uint32_t, kAlphabet> starts{};
    std::uint32_t sum = 0U;
    for (std::size_t c = 0; c < kAlphabet; ++c) {
        starts[c] = sum;
        sum += count[c];
    }
    need(sum == total, "blocksort histogram coverage");
    std::array<std::uint32_t, kAlphabet> seen{};
    std::vector<std::uint32_t> next(total);
    for (std::size_t i = 0; i < total; ++i) {
        const auto symbol = symbols[i];
        const auto step = starts[symbol] + seen[symbol]++;
        need(step < total, "blocksort LF extent");
        next[i] = step;
    }
    Bytes result(n);
    std::vector<std::uint8_t> visited(total, 0U);
    std::size_t row = primary;
    for (std::size_t remaining = total; remaining != 0U; --remaining) {
        need(row < total && visited[row] == 0U, "blocksort incomplete LF cycle");
        visited[row] = 1U;
        const auto symbol = symbols[row];
        if (remaining == total) {
            need(symbol == 0U, "blocksort primary sentinel");
        } else {
            need(symbol > 0U && symbol <= 256U, "blocksort unexpected sentinel");
            result[remaining - 1U] = byte(static_cast<unsigned>(symbol) - 1U);
        }
        row = next[row];
    }
    need(row == primary, "blocksort LF closure");
    return result;
}
inline Bytes recency(View source) {
    need(source.size() <= kMax, "recency input extent");
    std::array<unsigned, 256U> alphabet{};
    std::iota(alphabet.begin(), alphabet.end(), 0U);
    Bytes out;
    out.reserve(source.size());
    for (auto item : source) {
        const auto found = std::find(alphabet.begin(), alphabet.end(), octet(item));
        need(found != alphabet.end(), "recency alphabet closure");
        const auto rank = static_cast<std::size_t>(found - alphabet.begin());
        const auto symbol = *found;
        out.push_back(byte(static_cast<unsigned>(rank)));
        for (std::size_t i = rank; i != 0U; --i) {
            alphabet[i] = alphabet[i - 1U];
        }
        alphabet[0] = symbol;
    }
    return out;
}
inline Bytes inverse_recency(View source) {
    need(source.size() <= kMax, "recency decode extent");
    std::array<unsigned, 256U> alphabet{};
    std::iota(alphabet.begin(), alphabet.end(), 0U);
    Bytes out;
    out.reserve(source.size());
    for (auto item : source) {
        const auto rank = static_cast<std::size_t>(octet(item));
        const auto symbol = alphabet[rank];
        out.push_back(byte(symbol));
        for (std::size_t i = rank; i != 0U; --i) {
            alphabet[i] = alphabet[i - 1U];
        }
        alphabet[0] = symbol;
    }
    return out;
}
}  // namespace flitzzip::research::cyclic_blocksort

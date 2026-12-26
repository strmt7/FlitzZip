#pragma once

// Original bounded CPU model of deterministic tile histogram, exclusive
// prefix and stable scatter for a known radix sort. No device claim.
#include "blocksort_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <vector>

namespace flitzzip::research::tile_rank_order {
namespace bs = flitzzip::research::cyclic_blocksort;
using bs::Transform;
using bs::View;

inline constexpr std::size_t kBins = 16U;
inline constexpr std::size_t kMaxOrdinals = bs::kMax + 1U;
inline constexpr std::size_t kMaxNamedBytes = 1507670U;
static_assert(sizeof(std::uint32_t) == 4U && sizeof(std::uint8_t) == 1U);

namespace detail {
inline std::size_t add_size(std::size_t a, std::size_t b) {
    bs::need(b <= std::numeric_limits<std::size_t>::max() - a, "tile size addition");
    return a + b;
}
inline std::size_t mul_size(std::size_t a, std::size_t b) {
    bs::need(a == 0U || b <= std::numeric_limits<std::size_t>::max() / a, "tile size multiplication");
    return a * b;
}
inline std::uint32_t add_count(std::uint32_t a, std::uint32_t b, std::uint32_t limit) {
    bs::need(a <= limit && b <= limit - a, "tile count addition");
    return a + b;
}
}  // namespace detail

struct Geometry {
    std::size_t ordinals{};
    std::size_t lanes{};
    std::size_t tiles{};
    std::size_t table_entries{};
    // Four rank/order arrays, one lane-prefix/destination array, two
    // byte arrays, two tile tables, three fixed 16-word tables.
    // These are named element bytes, not vector capacity or physical memory.
    std::size_t named_bytes{};
};

inline Geometry geometry(std::size_t total, std::size_t lanes, std::size_t budget = kMaxNamedBytes) {
    bs::need(total > 0U && total <= kMaxOrdinals, "tile ordinal extent");
    bs::need(lanes == 128U || lanes == 256U, "tile width");
    const auto tiles = total / lanes + static_cast<std::size_t>(total % lanes != 0U);
    const auto entries = detail::mul_size(tiles, kBins);
    const auto words = detail::add_size(detail::add_size(detail::mul_size(total, 5U), detail::mul_size(entries, 2U)),
                                        detail::mul_size(kBins, 3U));
    const auto named = detail::add_size(detail::mul_size(words, sizeof(std::uint32_t)),
                                        detail::mul_size(total, 2U * sizeof(std::uint8_t)));
    bs::need(named <= kMaxNamedBytes && named <= budget, "tile named workspace budget");
    return {total, lanes, tiles, entries, named};
}

class Workspace {
  public:
    explicit Workspace(std::size_t total, std::size_t lanes, std::size_t budget = kMaxNamedBytes)
        : shape_(geometry(total, lanes, budget)), digit_(total), seen_(total), lane_before_(total),
          hist_(shape_.table_entries), tile_before_(shape_.table_entries) {}

    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;
    Workspace(Workspace&&) = delete;
    Workspace& operator=(Workspace&&) = delete;

    [[nodiscard]] const Geometry& shape() const noexcept {
        return shape_;
    }

    // Distinct valid owning vectors. Rank remains immutable for the pass.
    // Malformed input is refused before either caller output vector is modified.
    void pass(const std::vector<std::uint32_t>& rank, std::vector<std::uint32_t>& order,
              std::vector<std::uint32_t>& scratch, std::size_t offset, unsigned shift) {
        const auto n = shape_.ordinals;
        const auto count_limit = static_cast<std::uint32_t>(n);
        bs::need(rank.size() == n && order.size() == n && scratch.size() == n && &rank != &order && &rank != &scratch &&
                     &order != &scratch && offset < n && shift <= 16U && shift % 4U == 0U,
                 "tile pass admission");

        // Stage 0: exact input permutation and one immutable digit per lane.
        std::fill(seen_.begin(), seen_.end(), std::uint8_t{0U});
        for (std::size_t pos = 0U; pos < n; ++pos) {
            const auto item = static_cast<std::size_t>(order[pos]);
            bs::need(item < n && seen_[item] == 0U, "tile input permutation");
            seen_[item] = 1U;
            const auto key_pos = item + offset;
            const auto value = rank[key_pos < n ? key_pos : key_pos - n];
            bs::need(value <= bs::kMax, "tile rank value");
            digit_[pos] = static_cast<std::uint8_t>((value >> shift) & 15U);
        }

        // Stage 1: a tile owns its histogram and each active lane owns
        // its output prefix. The serial CPU walk models 16 independent
        // exclusive scans of digit-equality bits by increasing local lane.
        // Inactive lanes have no key/read/write and contribute zero.
        for (std::size_t tile = 0U; tile < shape_.tiles; ++tile) {
            const auto begin = tile * shape_.lanes;
            const auto end = std::min(n, begin + shape_.lanes);
            std::array<std::uint32_t, kBins> local{};
            for (std::size_t pos = begin; pos < end; ++pos) {
                const auto bin = static_cast<std::size_t>(digit_[pos]);
                lane_before_[pos] = local[bin];
                local[bin] = detail::add_count(local[bin], 1U, count_limit);
            }
            std::uint32_t tile_size = 0U;
            for (std::size_t bin = 0U; bin < kBins; ++bin) {
                hist_[table_index(tile, bin)] = local[bin];
                tile_size = detail::add_count(tile_size, local[bin], count_limit);
            }
            bs::need(tile_size == end - begin, "tile active histogram coverage");
        }

        // Stage 2: exclusive scan across tile ordinals independently for
        // each bin. Then scan the 16 complete bin totals in bin order.
        std::array<std::uint32_t, kBins> bin_total{};
        std::array<std::uint32_t, kBins> bin_base{};
        std::uint32_t full = 0U;
        for (std::size_t bin = 0U; bin < kBins; ++bin) {
            std::uint32_t running = 0U;
            for (std::size_t tile = 0U; tile < shape_.tiles; ++tile) {
                const auto index = table_index(tile, bin);
                tile_before_[index] = running;
                running = detail::add_count(running, hist_[index], count_limit);
            }
            bin_total[bin] = running;
            bin_base[bin] = full;
            full = detail::add_count(full, running, count_limit);
        }
        bs::need(full == n, "tile global histogram coverage");

        // Stage 3: derive and independently check the complete scatter
        // permutation before writing scratch. Prefix storage is reused
        // for positions; no atomic allocation or wave-order assumption.
        std::fill(seen_.begin(), seen_.end(), std::uint8_t{0U});
        for (std::size_t pos = 0U; pos < n; ++pos) {
            const auto tile = pos / shape_.lanes;
            const auto bin = static_cast<std::size_t>(digit_[pos]);
            const auto index = table_index(tile, bin);
            bs::need(lane_before_[pos] < hist_[index], "tile local prefix");
            const auto before = detail::add_count(tile_before_[index], lane_before_[pos], count_limit);
            bs::need(before < bin_total[bin], "tile bin prefix");
            const auto dest = detail::add_count(bin_base[bin], before, count_limit);
            bs::need(dest < count_limit && seen_[dest] == 0U, "tile scatter permutation");
            seen_[dest] = 1U;
            lane_before_[pos] = dest;
        }
        bs::need(std::all_of(seen_.begin(), seen_.end(), [](std::uint8_t value) { return value == 1U; }),
                 "tile scatter complete coverage");
        for (std::size_t pos = 0U; pos < n; ++pos) {
            scratch[lane_before_[pos]] = order[pos];
        }
        order.swap(scratch);
    }

    void stable_key(const std::vector<std::uint32_t>& rank, std::vector<std::uint32_t>& order,
                    std::vector<std::uint32_t>& scratch, std::size_t offset) {
        // Rank values 0..65536 require exactly 17 bits.
        for (unsigned shift = 0U; shift <= 16U; shift += 4U) {
            pass(rank, order, scratch, offset, shift);
        }
    }

  private:
    [[nodiscard]] std::size_t table_index(std::size_t tile, std::size_t bin) const noexcept {
        return tile * kBins + bin;
    }

    Geometry shape_;
    std::vector<std::uint8_t> digit_, seen_;
    std::vector<std::uint32_t> lane_before_, hist_, tile_before_;
};

inline Transform sort(View source, std::size_t lanes, std::size_t budget = kMaxNamedBytes) {
    bs::need(!source.empty() && source.size() <= bs::kMax, "tile rank input extent");
    const auto n = source.size();
    const auto total = n + 1U;
    Workspace workspace(total, lanes, budget);
    std::vector<std::uint32_t> rank(total), next(total), order(total), scratch(total);
    rank[n] = 0U;
    for (std::size_t i = 0U; i < n; ++i) {
        rank[i] = bs::octet(source[i]) + 1U;
    }
    for (std::size_t width = 1U; width < total; width *= 2U) {
        // Recreate the R4 comparator's ordinal tie-break each round.
        std::iota(order.begin(), order.end(), 0U);
        workspace.stable_key(rank, order, scratch, width);
        workspace.stable_key(rank, order, scratch, 0U);
        const auto key = [&](std::uint32_t ordinal, std::size_t offset) {
            const auto index = static_cast<std::size_t>(ordinal) + offset;
            return rank[index < total ? index : index - total];
        };
        std::uint32_t classes = 1U;
        next[order[0U]] = 0U;
        for (std::size_t i = 1U; i < total; ++i) {
            const auto prior = order[i - 1U];
            const auto current = order[i];
            if (key(prior, 0U) != key(current, 0U) || key(prior, width) != key(current, width)) {
                ++classes;
            } else {
                bs::need(prior < current, "tile rank ordinal tie");
            }
            next[current] = classes - 1U;
        }
        rank.swap(next);
        if (classes == total) {
            break;
        }
    }

    Transform result{};
    result.column.reserve(n);
    bool primary = false;
    for (std::size_t i = 0U; i < total; ++i) {
        const auto ordinal = static_cast<std::size_t>(order[i]);
        bs::need(rank[ordinal] == i, "tile rank final uniqueness");
        if (ordinal == 0U) {
            bs::need(!primary, "tile rank repeated primary");
            result.primary = i;
            primary = true;
        } else {
            result.column.push_back(source[ordinal - 1U]);
        }
    }
    bs::need(primary && result.column.size() == n && result.primary <= n, "tile rank exact transform");
    return result;
}
}  // namespace flitzzip::research::tile_rank_order

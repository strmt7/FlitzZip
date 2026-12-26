#pragma once

// Original bounded staged CPU model for GPU-shaped LF inversion. This is
// independent engineering research, not a device, format, or dispatch path.
#include "lf_list_rank.hpp"
#include "tile_rank_order.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace flitzzip::research::lf_gpu_shape {
namespace bs = cyclic_blocksort;
namespace lr = lf_list_rank;
namespace tr = tile_rank_order;
using bs::Bytes;
using bs::View;
using Node = lr::Node;
using U32 = std::uint32_t;

inline constexpr std::size_t kAlphabet = bs::kAlphabet;
static_assert(kAlphabet == 257U && sizeof(U32) == 4U && sizeof(Node) == 8U);

struct Geometry {
    std::size_t n{};
    std::size_t primary{};
    std::size_t rows{};
    std::size_t lanes{};
    std::size_t tiles{};
    std::size_t entries{};
    unsigned rounds{};
    std::size_t named_lf_bytes{};
    friend bool operator==(const Geometry&, const Geometry&) = default;
};

inline Geometry geometry(std::size_t n, std::size_t primary, std::size_t lanes) {
    bs::need(n != 0U && n <= bs::kMax && primary != 0U && primary <= n, "lf geometry input");
    bs::need(lanes == 128U || lanes == 256U, "lf geometry width");
    const auto rows = n + 1U;
    const auto tiles = rows / lanes + static_cast<std::size_t>(rows % lanes != 0U);
    const auto entries = tiles * kAlphabet;
    unsigned rounds = 0U;
    for (std::size_t reach = 1U; reach < n; reach *= 2U) {
        ++rounds;
    }
    // Exact named prospective GPU roles, not C++ capacities or allocation
    // charges. The separately proven rank-sort workspace is excluded.
    const auto bytes = 16U * n + 32U * rows + 8U * entries + 8U * kAlphabet + 4U * tiles + 4U * kAlphabet + 4U;
    return {n, primary, rows, lanes, tiles, entries, rounds, bytes};
}

inline void canonical(const Geometry& shape) {
    bs::need(shape == geometry(shape.n, shape.primary, shape.lanes), "lf geometry canonical");
}

inline U32 add(U32 a, U32 b, U32 limit) {
    bs::need(a <= limit && b <= limit - a, "lf bounded addition");
    return a + b;
}

inline std::size_t table(std::size_t tile, std::size_t bin) noexcept {
    return tile * kAlphabet + bin;
}

inline std::size_t row_for(const Geometry& shape, std::size_t ordinal) noexcept {
    return ordinal + static_cast<std::size_t>(ordinal >= shape.primary);
}

inline U32 input_symbol(View column, const Geometry& shape, std::size_t row) {
    if (row == shape.primary) {
        return 0U;
    }
    const auto position = row - static_cast<std::size_t>(row > shape.primary);
    bs::need(position < column.size(), "lf column position");
    return bs::octet(column[position]) + 1U;
}

struct Grid {
    Geometry shape;
    std::vector<U32> symbols;
    std::vector<U32> local;
    std::vector<U32> hist;
    std::vector<U32> prefix;
    std::array<U32, kAlphabet> totals{};
    std::array<U32, kAlphabet> bases{};
};

inline void grid_extent(const Geometry& shape, const Grid& grid) {
    canonical(shape);
    bs::need(shape == grid.shape && grid.symbols.size() == shape.rows && grid.local.size() == shape.rows &&
                 grid.hist.size() == shape.entries && grid.prefix.size() == shape.entries,
             "lf grid extent");
}

inline Grid make_grid(View column, const Geometry& shape) {
    canonical(shape);
    bs::need(column.size() == shape.n, "lf column extent");
    const auto limit = static_cast<U32>(shape.rows);
    Grid grid{shape,
              std::vector<U32>(shape.rows),
              std::vector<U32>(shape.rows),
              std::vector<U32>(shape.entries),
              std::vector<U32>(shape.entries),
              {},
              {}};

    // Stage 1. Each tile has one symbol per active lane, one increasing
    // local exclusive rank per row, and one writer per (tile,bin).
    for (std::size_t tile = 0U; tile < shape.tiles; ++tile) {
        const auto begin = tile * shape.lanes;
        const auto end = std::min(shape.rows, begin + shape.lanes);
        std::array<U32, 256U> shared{};
        for (auto row = begin; row < end; ++row) {
            shared[row - begin] = input_symbol(column, shape, row);
            grid.symbols[row] = shared[row - begin];
        }
        for (auto row = begin; row < end; ++row) {
            U32 rank = 0U;
            for (auto prior = begin; prior < row; ++prior) {
                rank += static_cast<U32>(shared[prior - begin] == shared[row - begin]);
            }
            grid.local[row] = rank;
        }
        for (std::size_t lane = 0U; lane < shape.lanes; ++lane) {
            for (auto bin = lane; bin < kAlphabet; bin += shape.lanes) {
                U32 count = 0U;
                for (auto row = begin; row < end; ++row) {
                    count += static_cast<U32>(shared[row - begin] == bin);
                }
                grid.hist[table(tile, bin)] = count;
            }
        }
    }

    // Stage 2. Bins are disjoint, all tile prefixes are exclusive.
    for (std::size_t bin = 0U; bin < kAlphabet; ++bin) {
        U32 running = 0U;
        for (std::size_t tile = 0U; tile < shape.tiles; ++tile) {
            const auto idx = table(tile, bin);
            const auto begin = tile * shape.lanes;
            const auto end = std::min(shape.rows, begin + shape.lanes);
            bs::need(grid.hist[idx] <= end - begin, "lf histogram tile bound");
            grid.prefix[idx] = running;
            running = add(running, grid.hist[idx], limit);
        }
        grid.totals[bin] = running;
    }

    // Stage 3. Complete global bin coverage and sentinel check.
    U32 used = 0U;
    for (std::size_t bin = 0U; bin < kAlphabet; ++bin) {
        grid.bases[bin] = used;
        used = add(used, grid.totals[bin], limit);
    }
    bs::need(grid.totals[0U] == 1U && used == limit, "lf global histogram");
    return grid;
}

// Independently recompute from the immutable original column before any
// grid-derived successor. The earlier quadratic local-equality loops are
// not used here; this is a sequential local census and cumulative proof.
inline void verify_grid(View column, const Geometry& shape, const Grid& grid) {
    grid_extent(shape, grid);
    bs::need(column.size() == shape.n, "lf column extent");
    std::array<U32, kAlphabet> running{};
    const auto limit = static_cast<U32>(shape.rows);
    for (std::size_t tile = 0U; tile < shape.tiles; ++tile) {
        const auto begin = tile * shape.lanes;
        const auto end = std::min(shape.rows, begin + shape.lanes);
        std::array<U32, kAlphabet> local{};
        for (auto row = begin; row < end; ++row) {
            const auto symbol = input_symbol(column, shape, row);
            bs::need(grid.symbols[row] == symbol, "lf grid symbol");
            bs::need(grid.local[row] == local[symbol], "lf grid local");
            ++local[symbol];
        }
        for (std::size_t bin = 0U; bin < kAlphabet; ++bin) {
            const auto idx = table(tile, bin);
            bs::need(grid.hist[idx] == local[bin], "lf grid histogram");
            bs::need(grid.prefix[idx] == running[bin], "lf grid prefix");
            running[bin] = add(running[bin], local[bin], limit);
        }
    }
    bs::need(grid.totals == running && grid.totals[0U] == 1U, "lf grid totals");
    U32 used = 0U;
    for (std::size_t bin = 0U; bin < kAlphabet; ++bin) {
        bs::need(grid.bases[bin] == used, "lf grid bases");
        used = add(used, running[bin], limit);
    }
    bs::need(used == limit, "lf grid coverage");
}

enum class Fault : U32 { none, bad_status, first_link, first_distance, upstream, second_link, second_distance };

inline bool valid_fault(Fault f) noexcept {
    return static_cast<U32>(f) <= static_cast<U32>(Fault::second_distance);
}

struct State {
    Geometry shape;
    std::vector<Node> nodes;
    std::vector<Fault> status;
};

inline State blank(const Geometry& shape) {
    canonical(shape);
    return {shape, std::vector<Node>(shape.rows), std::vector<Fault>(shape.rows, Fault::none)};
}

inline void state_extent(const Geometry& shape, const State& state) {
    canonical(shape);
    bs::need(state.shape == shape && state.nodes.size() == shape.rows && state.status.size() == shape.rows,
             "lf node extent");
}

inline State initialize(View column, const Geometry& shape, const Grid& grid) {
    verify_grid(column, shape, grid);
    auto state = blank(shape);
    std::vector<std::uint8_t> visited(shape.rows);
    const auto limit = static_cast<U32>(shape.rows);
    for (std::size_t row = 0U; row < shape.rows; ++row) {
        const auto symbol = grid.symbols[row];
        const auto idx = table(row / shape.lanes, symbol);
        bs::need(grid.local[row] < grid.hist[idx], "lf initial local rank");
        const auto before = add(grid.prefix[idx], grid.local[row], limit);
        bs::need(before < grid.totals[symbol], "lf initial bin rank");
        const auto link = add(grid.bases[symbol], before, limit);
        bs::need(link < limit && visited[link] == 0U, "lf initial permutation");
        visited[link] = 1U;
        if (row == shape.primary) {
            bs::need(symbol == 0U && link == 0U, "lf initial primary");
            state.nodes[row] = {static_cast<U32>(row), 0U};
        } else {
            bs::need(symbol != 0U && symbol <= 256U, "lf initial symbol");
            state.nodes[row] = {link, 1U};
        }
    }
    bs::need(std::all_of(visited.begin(), visited.end(), [](std::uint8_t v) { return v == 1U; }),
             "lf initial coverage");
    return state;
}

// Stage 5. One immutable front and one distinct owning back, complete
// write of all rows in the back. A prior refusal cannot be cleared.
inline void advance(const Geometry& shape, const State& front, State& back) {
    state_extent(shape, front);
    state_extent(shape, back);
    bs::need(&front != &back, "lf node alias");
    const auto limit = static_cast<U32>(shape.n);
    for (std::size_t row = 0U; row < shape.rows; ++row) {
        const auto fail = [&](Fault code) {
            back.nodes[row] = {static_cast<U32>(row), 0U};
            back.status[row] = code;
        };
        const auto first_status = front.status[row];
        if (!valid_fault(first_status)) {
            fail(Fault::bad_status);
            continue;
        }
        if (first_status != Fault::none) {
            fail(first_status);
            continue;
        }
        const auto one = front.nodes[row];
        if (one.next >= shape.rows) {
            fail(Fault::first_link);
            continue;
        }
        if (one.distance > limit) {
            fail(Fault::first_distance);
            continue;
        }
        const auto second_status = front.status[one.next];
        if (!valid_fault(second_status)) {
            fail(Fault::bad_status);
            continue;
        }
        if (second_status != Fault::none) {
            fail(Fault::upstream);
            continue;
        }
        const auto two = front.nodes[one.next];
        if (two.next >= shape.rows) {
            fail(Fault::second_link);
            continue;
        }
        if (two.distance > limit - one.distance) {
            fail(Fault::second_distance);
            continue;
        }
        back.nodes[row] = {two.next, one.distance + two.distance};
        back.status[row] = Fault::none;
    }
}

inline void final_state(View column, const Geometry& shape, const Grid& grid, const State& state) {
    verify_grid(column, shape, grid);
    state_extent(shape, state);
    bs::need(std::all_of(state.status.begin(), state.status.end(), [](Fault f) { return f == Fault::none; }),
             "lf node sticky refusal");
    const auto terminal = state.nodes[shape.primary];
    bs::need(terminal.next == shape.primary && terminal.distance == 0U, "lf terminal");
    for (std::size_t row = 0U; row < shape.rows; ++row) {
        if (row == shape.primary) {
            continue;
        }
        const auto node = state.nodes[row];
        bs::need(node.next == shape.primary && node.distance != 0U && node.distance <= shape.n &&
                     grid.symbols[row] != 0U && grid.symbols[row] <= 256U,
                 "lf incomplete cycle");
    }
    // A terminal-distance permutation alone does not authenticate the
    // original LF chain. Check its exact recurrence using the independently
    // verified original grid. The primary terminal fixes the base at zero.
    const auto limit = static_cast<U32>(shape.rows);
    for (std::size_t row = 0U; row < shape.rows; ++row) {
        if (row == shape.primary) {
            continue;
        }
        const auto symbol = grid.symbols[row];
        const auto idx = table(row / shape.lanes, symbol);
        const auto before = add(grid.prefix[idx], grid.local[row], limit);
        const auto link = add(grid.bases[symbol], before, limit);
        bs::need(link < shape.rows, "lf recurrence link");
        const auto successor = state.nodes[link].distance;
        bs::need(successor < shape.n && state.nodes[row].distance == successor + 1U, "lf distance recurrence");
    }
}

struct SortInput {
    std::vector<U32> rank;
    std::vector<U32> order;
    std::vector<U32> scratch;
};

inline SortInput prepare_sort(View column, const Geometry& shape, const Grid& grid, const State& state) {
    final_state(column, shape, grid, state);
    SortInput item{std::vector<U32>(shape.n), std::vector<U32>(shape.n), std::vector<U32>(shape.n)};
    std::iota(item.order.begin(), item.order.end(), U32{0U});
    for (std::size_t j = 0U; j < shape.n; ++j) {
        const auto row = row_for(shape, j);
        item.rank[j] = state.nodes[row].distance - 1U;
    }
    return item;
}

// Independently close ownership before output. Sorted positions have
// immutable rank exactly i. A duplicated row cannot satisfy two unequal
// positions, and the explicit visited census also bounds the proof.
inline Bytes gather(View column, const Geometry& shape, const Grid& grid, const State& state, const SortInput& item) {
    final_state(column, shape, grid, state);
    bs::need(item.rank.size() == shape.n && item.order.size() == shape.n && item.scratch.size() == shape.n,
             "lf sort extent");
    std::vector<std::uint8_t> seen(shape.n);
    for (std::size_t j = 0U; j < shape.n; ++j) {
        bs::need(item.rank[j] == state.nodes[row_for(shape, j)].distance - 1U, "lf sort rank");
    }
    for (std::size_t i = 0U; i < shape.n; ++i) {
        const auto j = static_cast<std::size_t>(item.order[i]);
        bs::need(j < shape.n && seen[j] == 0U, "lf sort owner");
        seen[j] = 1U;
        const auto row = row_for(shape, j);
        bs::need(row != shape.primary && row < shape.rows && item.rank[j] == i && state.nodes[row].distance == i + 1U,
                 "lf sort coverage");
    }
    bs::need(std::all_of(seen.begin(), seen.end(), [](std::uint8_t v) { return v == 1U; }), "lf sort complete owners");
    Bytes output(shape.n);
    for (std::size_t i = 0U; i < shape.n; ++i) {
        const auto row = row_for(shape, item.order[i]);
        output[i] = bs::byte(grid.symbols[row] - 1U);
    }
    return output;
}

struct Result {
    Bytes bytes;
    Geometry shape;
    std::size_t updates{};
    std::size_t sorter_named_budget{};
};

inline Result restore(View column, std::size_t primary, std::size_t lanes) {
    const auto shape = geometry(column.size(), primary, lanes);
    const auto grid = make_grid(column, shape);
    auto front = initialize(column, shape, grid);
    auto back = blank(shape);
    for (unsigned round = 0U; round < shape.rounds; ++round) {
        advance(shape, front, back);
        front.nodes.swap(back.nodes);
        front.status.swap(back.status);
    }
    auto item = prepare_sort(column, shape, grid, front);
    tr::Workspace sorter(shape.n, lanes);
    sorter.stable_key(item.rank, item.order, item.scratch, 0U);
    return {gather(column, shape, grid, front, item), shape, shape.rows * shape.rounds, sorter.shape().named_bytes};
}

}  // namespace flitzzip::research::lf_gpu_shape

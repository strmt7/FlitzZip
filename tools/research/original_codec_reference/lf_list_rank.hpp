#pragma once

// Original bounded two-buffer list-rank inverse for the existing sentinel
// block sort. CPU reference to the proposed parallel dependency shape only;
// no device execution, speed claim, product format or dispatch change.
#include "blocksort_reference.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace flitzzip::research::lf_list_rank {
namespace bs = cyclic_blocksort;
using bs::Bytes;
using bs::View;

struct Node {
    std::uint32_t next{};
    std::uint32_t distance{};
};
static_assert(sizeof(Node) == 8U);

struct Result {
    Bytes bytes;
    unsigned rounds{};
    std::size_t node_bytes{};
    std::size_t updates{};
};

inline Result restore(View column, std::size_t primary) {
    bs::need(!column.empty() && column.size() <= bs::kMax && primary != 0U && primary <= column.size(),
             "list rank input");
    const auto n = column.size();
    const auto total = n + 1U;
    std::vector<std::uint16_t> symbols(total);
    std::array<std::uint32_t, bs::kAlphabet> counts{};
    for (std::size_t row = 0U, cursor = 0U; row < total; ++row) {
        const auto symbol = row == primary ? 0U : bs::octet(column[cursor++]) + 1U;
        symbols[row] = static_cast<std::uint16_t>(symbol);
        ++counts[symbol];
    }
    bs::need(counts[0U] == 1U, "list rank sentinel");
    std::array<std::uint32_t, bs::kAlphabet> starts{};
    std::uint32_t used = 0U;
    for (std::size_t symbol = 0U; symbol < bs::kAlphabet; ++symbol) {
        starts[symbol] = used;
        used += counts[symbol];
    }
    bs::need(used == total, "list rank histogram");
    std::vector<Node> front(total), back(total);
    for (std::size_t row = 0U; row < total; ++row) {
        const auto symbol = symbols[row];
        const auto link = starts[symbol]++;
        bs::need(link < total, "list rank LF");
        // LF(primary) is zero because the sentinel is unique. Cutting only
        // this edge creates a list ending at primary for a valid full cycle.
        if (row == primary) {
            bs::need(link == 0U, "list rank primary LF");
            front[row] = {static_cast<std::uint32_t>(row), 0U};
        } else {
            front[row] = {link, 1U};
        }
    }

    unsigned rounds = 0U;
    std::size_t updates = 0U;
    // Each perfectly parallel round reads one immutable buffer and writes
    // disjoint slots in the other buffer. No in-place pointer chase or race
    // between rows is necessary. A bad residual cycle either exceeds the
    // admitted distance or remains detached from primary at the final fence.
    for (std::size_t reach = 1U; reach < n; reach *= 2U) {
        for (std::size_t row = 0U; row < total; ++row) {
            const auto one = front[row];
            bs::need(one.next < total && one.distance <= n, "list rank first link");
            const auto two = front[one.next];
            bs::need(two.next < total && two.distance <= n - one.distance, "list rank second link");
            back[row] = {two.next, one.distance + two.distance};
        }
        front.swap(back);
        ++rounds;
        updates += total;
    }
    bs::need(front[primary].next == primary && front[primary].distance == 0U, "list rank terminal");
    // Disjoint output indices must be proved before a parallel scatter may
    // be admitted. This CPU reference uses a bounded visited bitmap.
    std::vector<std::uint8_t> seen(n);
    for (std::size_t row = 0U; row < total; ++row) {
        if (row == primary) {
            continue;
        }
        const auto item = front[row];
        bs::need(item.next == primary && item.distance != 0U && item.distance <= n && symbols[row] != 0U &&
                     symbols[row] <= 256U,
                 "list rank incomplete cycle");
        const auto at = item.distance - 1U;
        bs::need(seen[at] == 0U, "list rank duplicate output");
        seen[at] = 1U;
    }
    for (auto bit : seen) {
        bs::need(bit == 1U, "list rank missing output");
    }
    Bytes output(n);
    for (std::size_t row = 0U; row < total; ++row) {
        if (row != primary) {
            output[front[row].distance - 1U] = bs::byte(static_cast<unsigned>(symbols[row]) - 1U);
        }
    }
    return {std::move(output), rounds, 2U * total * sizeof(Node), updates};
}
}  // namespace flitzzip::research::lf_list_rank

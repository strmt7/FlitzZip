// Original staged CPU LF controls: exact donor parity, no device execution.
#include "lf_gpu_shape.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace bs = flitzzip::research::cyclic_blocksort;
namespace gs = flitzzip::research::lf_gpu_shape;
namespace lr = flitzzip::research::lf_list_rank;
namespace tr = flitzzip::research::tile_rank_order;
using bs::Bytes;
using gs::Fault;
using gs::U32;

void need(bool value) {
    if (!value) {
        throw std::runtime_error("LF staged control");
    }
}

template <class F> void refused(F&& fn, std::string_view reason) {
    try {
        fn();
    } catch (const std::invalid_argument& error) {
        need(reason == error.what());
        return;
    }
    throw std::runtime_error("LF staged refusal accepted");
}

Bytes ternary(std::size_t n, std::size_t word) {
    Bytes out(n);
    for (auto& value : out) {
        value = bs::byte(static_cast<unsigned>(word % 3U) * 127U);
        word /= 3U;
    }
    return out;
}

void positive(const Bytes& data, std::size_t lanes) {
    const auto t = bs::sort(data);
    const auto baseline = bs::restore(t.column, t.primary);
    const auto rank = lr::restore(t.column, t.primary);
    const auto candidate = gs::restore(t.column, t.primary, lanes);
    need(candidate.bytes == data && baseline == data && rank.bytes == data);
    need(candidate.shape.rows == data.size() + 1U && candidate.shape.rounds == rank.rounds &&
         candidate.updates == rank.updates &&
         candidate.sorter_named_budget == tr::geometry(data.size(), lanes).named_bytes);
}

std::pair<std::size_t, std::size_t> arbitrary(std::size_t lanes) {
    std::size_t accepted = 0U, refused_count = 0U, combinations = 1U;
    for (std::size_t n = 1U; n <= 5U; ++n) {
        combinations *= 3U;
        for (std::size_t word = 0U; word < combinations; ++word) {
            const auto column = ternary(n, word);
            for (std::size_t primary = 0U; primary <= n; ++primary) {
                const auto baseline = [&]() -> std::optional<Bytes> {
                    try {
                        return bs::restore(column, primary);
                    } catch (const std::invalid_argument&) {
                        return std::nullopt;
                    }
                }();
                const auto candidate = [&]() -> std::optional<Bytes> {
                    try {
                        return gs::restore(column, primary, lanes).bytes;
                    } catch (const std::invalid_argument&) {
                        return std::nullopt;
                    }
                }();
                need(candidate == baseline);
                if (candidate) {
                    ++accepted;
                } else {
                    ++refused_count;
                }
            }
        }
    }
    need(accepted == 363U && refused_count == 1641U);
    return {accepted, refused_count};
}

std::size_t geometry_controls(std::size_t lanes) {
    const auto max = gs::geometry(bs::kMax, 1U, lanes);
    need(max.rows == 65537U && max.rounds == 16U && max.tiles == (lanes == 128U ? 513U : 257U) &&
         max.entries == (lanes == 128U ? 131841U : 66049U) &&
         max.named_lf_bytes == (lanes == 128U ? 4205628U : 3678268U));
    for (const auto& pair : std::array<std::pair<std::size_t, std::size_t>, 6U>{
             {{0U, 0U}, {1U, 0U}, {1U, 2U}, {65537U, 1U}, {65536U, 65537U}, {0U, 1U}}}) {
        refused([&] { (void)gs::geometry(pair.first, pair.second, lanes); }, "lf geometry input");
    }
    for (auto width : {0U, 1U, 127U, 255U, 512U}) {
        refused([&] { (void)gs::geometry(1U, 1U, width); }, "lf geometry width");
    }
    const auto shape = gs::geometry(8U, 1U, lanes);
    for (unsigned field = 0U; field < 5U; ++field) {
        auto wrong = shape;
        if (field == 0U) {
            ++wrong.rows;
        }
        if (field == 1U) {
            ++wrong.tiles;
        }
        if (field == 2U) {
            ++wrong.entries;
        }
        if (field == 3U) {
            ++wrong.named_lf_bytes;
        }
        if (field == 4U) {
            ++wrong.rounds;
        }
        refused([&] { gs::canonical(wrong); }, "lf geometry canonical");
    }
    return 16U;
}

std::size_t grid_controls(std::size_t lanes) {
    const auto raw = ternary(8U, 1234U);
    const auto t = bs::sort(raw);
    const auto shape = gs::geometry(raw.size(), t.primary, lanes);
    const auto grid = gs::make_grid(t.column, shape);
    gs::verify_grid(t.column, shape, grid);
    for (unsigned which = 0U; which < 6U; ++which) {
        auto bad = grid;
        const auto expected =
            std::array<std::string_view, 6U>{"lf grid symbol", "lf grid local",  "lf grid histogram",
                                             "lf grid prefix", "lf grid totals", "lf grid bases"}[which];
        if (which == 0U) {
            bad.symbols[0U] ^= 1U;
        }
        if (which == 1U) {
            ++bad.local[0U];
        }
        if (which == 2U) {
            ++bad.hist[0U];
        }
        if (which == 3U) {
            ++bad.prefix[0U];
        }
        if (which == 4U) {
            ++bad.totals[0U];
        }
        if (which == 5U) {
            ++bad.bases[0U];
        }
        refused([&] { (void)gs::initialize(t.column, shape, bad); }, expected);
    }
    for (unsigned which = 0U; which < 5U; ++which) {
        auto bad = grid;
        if (which == 0U) {
            bad.symbols.pop_back();
        }
        if (which == 1U) {
            bad.local.pop_back();
        }
        if (which == 2U) {
            bad.hist.pop_back();
        }
        if (which == 3U) {
            bad.prefix.pop_back();
        }
        if (which == 4U) {
            ++bad.shape.entries;
        }
        refused([&] { (void)gs::initialize(t.column, shape, bad); }, "lf grid extent");
    }
    auto short_col = t.column;
    short_col.pop_back();
    refused([&] { (void)gs::make_grid(short_col, shape); }, "lf column extent");
    refused([&] { (void)gs::initialize(short_col, shape, grid); }, "lf column extent");
    return 13U;
}

std::size_t jump_controls(std::size_t lanes) {
    const auto shape = gs::geometry(8U, 1U, lanes);
    auto seed = gs::blank(shape);
    for (std::size_t row = 0U; row < shape.rows; ++row) {
        seed.nodes[row] = {static_cast<U32>(row), 0U};
    }
    seed.nodes[0U] = {2U, 1U};
    seed.nodes[2U] = {1U, 1U};

    auto out = gs::blank(shape);
    gs::advance(shape, seed, out);
    need(out.nodes[0U].next == 1U && out.nodes[0U].distance == 2U && out.status[0U] == Fault::none);
    for (unsigned which = 0U; which < 7U; ++which) {
        auto bad = seed;
        const auto expected =
            std::array<Fault, 7U>{Fault::bad_status,  Fault::first_link,      Fault::first_distance, Fault::upstream,
                                  Fault::second_link, Fault::second_distance, Fault::bad_status}[which];
        if (which == 0U) {
            bad.status[0U] = static_cast<Fault>(99U);
        }
        if (which == 1U) {
            bad.nodes[0U].next = 9U;
        }
        if (which == 2U) {
            bad.nodes[0U].distance = 9U;
        }
        if (which == 3U) {
            bad.status[2U] = Fault::first_link;
        }
        if (which == 4U) {
            bad.nodes[2U].next = 9U;
        }
        if (which == 5U) {
            bad.nodes[2U].distance = 8U;
        }
        if (which == 6U) {
            bad.status[2U] = static_cast<Fault>(99U);
        }
        gs::advance(shape, bad, out);
        need(out.status[0U] == expected && out.nodes[0U].next == 0U && out.nodes[0U].distance == 0U);
        auto sticky = gs::blank(shape);
        gs::advance(shape, out, sticky);
        need(sticky.status[0U] == expected);
    }
    refused([&] { gs::advance(shape, seed, seed); }, "lf node alias");
    auto short_nodes = seed;
    short_nodes.nodes.pop_back();
    refused([&] { gs::advance(shape, short_nodes, out); }, "lf node extent");
    auto short_status = seed;
    short_status.status.pop_back();
    refused([&] { gs::advance(shape, seed, short_status); }, "lf node extent");
    return 7U + 7U + 3U;
}

std::size_t ownership_controls(std::size_t lanes) {
    const auto raw = ternary(8U, 1234U);
    const auto t = bs::sort(raw);
    const auto shape = gs::geometry(raw.size(), t.primary, lanes);
    const auto grid = gs::make_grid(t.column, shape);
    auto front = gs::initialize(t.column, shape, grid);
    auto back = gs::blank(shape);
    for (unsigned round = 0U; round < shape.rounds; ++round) {
        gs::advance(shape, front, back);
        front.nodes.swap(back.nodes);
        front.status.swap(back.status);
    }
    auto item = gs::prepare_sort(t.column, shape, grid, front);
    tr::Workspace sorter(shape.n, lanes);
    sorter.stable_key(item.rank, item.order, item.scratch, 0U);
    need(gs::gather(t.column, shape, grid, front, item) == raw);

    const auto row = gs::row_for(shape, 0U);
    for (unsigned which = 0U; which < 6U; ++which) {
        auto bad = front;
        auto expected = std::string_view{"lf incomplete cycle"};
        if (which == 0U) {
            bad.status[row] = Fault::upstream;
            expected = "lf node sticky refusal";
        }
        if (which == 1U) {
            bad.nodes[shape.primary].distance = 1U;
            expected = "lf terminal";
        }
        if (which == 2U) {
            bad.nodes[row].next = static_cast<U32>(row);
        }
        if (which == 3U) {
            bad.nodes[row].distance = 0U;
        }
        if (which == 4U) {
            bad.nodes[row].distance = static_cast<U32>(shape.n + 1U);
        }
        if (which == 5U) {
            bad.nodes[row].next = static_cast<U32>(shape.rows);
        }
        refused([&] { (void)gs::prepare_sort(t.column, shape, grid, bad); }, expected);
    }
    auto duplicate_distance = front;
    duplicate_distance.nodes[row].distance = duplicate_distance.nodes[gs::row_for(shape, 1U)].distance;
    refused([&] { (void)gs::prepare_sort(t.column, shape, grid, duplicate_distance); }, "lf distance recurrence");
    // Coherently swapped distances still form a complete permutation and
    // would otherwise sort into a valid but incorrect output. The original
    // LF recurrence must refuse before rebuilding the sort ownership.
    const Bytes small{bs::byte(0U), bs::byte(127U)};
    const auto small_t = bs::sort(small);
    need(small_t.primary == 1U && small_t.column == Bytes{bs::byte(127U), bs::byte(0U)});
    const auto small_shape = gs::geometry(small.size(), small_t.primary, lanes);
    const auto small_grid = gs::make_grid(small_t.column, small_shape);
    auto small_front = gs::initialize(small_t.column, small_shape, small_grid);
    auto small_back = gs::blank(small_shape);
    gs::advance(small_shape, small_front, small_back);
    need(small_back.nodes[0U].distance == 2U && small_back.nodes[2U].distance == 1U);
    std::swap(small_back.nodes[0U].distance, small_back.nodes[2U].distance);
    refused([&] { (void)gs::prepare_sort(small_t.column, small_shape, small_grid, small_back); },
            "lf distance recurrence");
    auto forged_rank = item;
    forged_rank.rank[0U] ^= 1U;
    refused([&] { (void)gs::gather(t.column, shape, grid, front, forged_rank); }, "lf sort rank");
    auto foreign = item;
    foreign.order[0U] = static_cast<U32>(shape.n);
    refused([&] { (void)gs::gather(t.column, shape, grid, front, foreign); }, "lf sort owner");
    auto repeated = item;
    repeated.order[1U] = repeated.order[0U];
    refused([&] { (void)gs::gather(t.column, shape, grid, front, repeated); }, "lf sort owner");
    auto wrong_order = item;
    std::swap(wrong_order.order[0U], wrong_order.order[1U]);
    refused([&] { (void)gs::gather(t.column, shape, grid, front, wrong_order); }, "lf sort coverage");
    auto short_order = item;
    short_order.order.pop_back();
    refused([&] { (void)gs::gather(t.column, shape, grid, front, short_order); }, "lf sort extent");
    return 13U;
}
}  // namespace

int main() {
    try {
        std::size_t positives = 0U, arbitrary_ok = 0U, arbitrary_bad = 0U;
        std::size_t geometry_bad = 0U, grid_bad = 0U, jump_bad = 0U, owner_bad = 0U;
        std::size_t boundary = 0U;
        for (std::size_t lanes : {128U, 256U}) {
            std::size_t combinations = 1U;
            for (std::size_t n = 1U; n <= 8U; ++n) {
                combinations *= 3U;
                for (std::size_t word = 0U; word < combinations; ++word) {
                    positive(ternary(n, word), lanes);
                    ++positives;
                }
            }
            const auto counts = arbitrary(lanes);
            arbitrary_ok += counts.first;
            arbitrary_bad += counts.second;
            refused([&] { (void)gs::restore(Bytes{}, 0U, lanes); }, "lf geometry input");
            refused([&] { (void)gs::restore(Bytes{std::byte{1U}}, 2U, lanes); }, "lf geometry input");
            arbitrary_bad += 2U;

            Bytes uniform(bs::kMax, std::byte{}), periodic(bs::kMax), random(bs::kMax);
            U32 state = 0x4abc193bU;
            for (std::size_t i = 0U; i < bs::kMax; ++i) {
                periodic[i] = bs::byte(static_cast<unsigned>((i / 9U + i % 7U) & 255U));
                state ^= state << 13U;
                state ^= state >> 17U;
                state ^= state << 5U;
                random[i] = bs::byte(state & 255U);
            }
            for (const auto* data : {&uniform, &periodic, &random}) {
                positive(*data, lanes);
                ++positives;
            }
            for (std::size_t n : {127U, 128U, 255U, 256U, 65535U, 65536U}) {
                Bytes pattern(n);
                for (std::size_t i = 0U; i < n; ++i) {
                    pattern[i] = bs::byte(static_cast<unsigned>(i & 255U));
                }
                positive(pattern, lanes);
                ++boundary;
            }
            geometry_bad += geometry_controls(lanes);
            grid_bad += grid_controls(lanes);
            jump_bad += jump_controls(lanes);
            owner_bad += ownership_controls(lanes);
        }
        need(positives == 19686U && arbitrary_ok == 726U && arbitrary_bad == 3286U && boundary == 12U &&
             geometry_bad == 32U && grid_bad == 26U && jump_bad == 34U && owner_bad == 26U);
        std::cout << "FLITZ_LF_GPU_SHAPE_R1 PASS widths=2 original=" << positives
                  << " arbitrary_accept=" << arbitrary_ok << " arbitrary_refused=" << arbitrary_bad
                  << " boundary=" << boundary << " geometry_refused=" << geometry_bad << " grid_refused=" << grid_bad
                  << " jump_fault_controls=" << jump_bad << " owner_refused=" << owner_bad
                  << " max_rows=65537 rounds=16 updates=1048592"
                  << " named_128=4205628 named_256=3678268 device=NO product=NO\n";
        return 0;
    } catch (const std::exception&) {
        std::cerr << "FLITZ_LF_GPU_SHAPE_R1 HOLD\n";
        return 78;
    }
}

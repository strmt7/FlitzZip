// Original host authority ledger controls; synthetic only, no GPU or COM.
#include "lf_gpu_dispatch_ledger.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace {
namespace l = flitzzip::research::lf_gpu_dispatch;
using l::U32;
using l::U64;

void need(bool value) {
    if (!value) {
        throw std::runtime_error("LF dispatch ledger synthetic control");
    }
}

l::Allocations allocations(const l::Geometry& g) {
    l::Allocations result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        result[i] = {l::roles[i], 1000ULL + static_cast<U64>(i), l::extent(g, l::roles[i])};
    }
    return result;
}

l::Completion complete_for(const l::Plan& plan) {
    return {plan.run, plan.event, plan.step.ordinal, true, true, true, true, true, true};
}

l::SorterReceipt sorter_for(const l::Geometry& g, U32 ordinal, U64 identity) {
    return {7,  identity,          ordinal, g.n,  g.lanes, g.sort_tiles, g.sort_entries, 1,    1,   1,
            20, {0, 4, 8, 12, 16}, true,    true, true,    true,         true,           true, true};
}

void advance(l::Ledger& ledger, U64 event) {
    const auto plan = ledger.expected(event);
    need(plan.has_value() && ledger.propose(*plan));
    need(ledger.phase() == l::Phase::in_flight && !ledger.expected(event + 1));
    need(ledger.launched({plan->run, plan->event, plan->step.ordinal, true, true, true}));
    need(ledger.recorded({plan->run, plan->event, plan->step.ordinal, true}));
    need(ledger.phase() == l::Phase::recorded);
    need(ledger.complete(complete_for(*plan)));
}

struct Row {
    U32 n, lanes, tiles, hist, sort_tiles, rounds;
    U64 bytes;
};
constexpr std::array<Row, 14> facts{{{1, 128, 1, 257, 1, 0, 5248},
                                     {1, 256, 1, 257, 1, 0, 5248},
                                     {127, 128, 1, 257, 1, 7, 13312},
                                     {127, 256, 1, 257, 1, 7, 13312},
                                     {128, 128, 2, 514, 1, 7, 15436},
                                     {128, 256, 1, 257, 1, 7, 13376},
                                     {255, 128, 2, 514, 2, 8, 23564},
                                     {255, 256, 1, 257, 1, 8, 21504},
                                     {256, 128, 3, 771, 2, 8, 25688},
                                     {256, 256, 2, 514, 1, 8, 23628},
                                     {65535, 128, 512, 131584, 512, 16, 5252084},
                                     {65535, 256, 256, 65792, 256, 16, 4724724},
                                     {65536, 128, 513, 131841, 512, 16, 5254208},
                                     {65536, 256, 257, 66049, 256, 16, 4726848}}};

void exact_bindings(const l::Geometry& g, const l::Plan& plan) {
    constexpr std::array<U32, 8> read_counts{1, 2, 2, 10, 2, 12, 6, 7};
    constexpr std::array<U32, 8> write_counts{4, 3, 2, 2, 2, 3, 1, 2};
    const U32 s = static_cast<U32>(plan.step.stage);
    need(s >= 1 && s <= 8 && plan.group_y == 1 && plan.group_z == 1 && plan.lanes == g.lanes);
    need(plan.count == read_counts[s - 1] + write_counts[s - 1]);
    using R = l::Role;
    const auto final_node = (g.rounds & 1U) == 0 ? R::node_a : R::node_b;
    const auto final_jump = (g.rounds & 1U) == 0 ? R::jump_a : R::jump_b;
    const bool odd_jump = (plan.step.round & 1U) != 0;
    const std::array<std::array<R, 15>, 8> independently_expected{
        {{R::col, R::symbol, R::local_rank, R::hist, R::tile_state},
         {R::hist, R::tile_state, R::prefix, R::totals, R::bin_state},
         {R::totals, R::bin_state, R::bases, R::global_state},
         {R::col, R::symbol, R::local_rank, R::hist, R::prefix, R::totals, R::bases, R::tile_state, R::bin_state,
          R::global_state, R::node_a, R::jump_a},
         {odd_jump ? R::node_b : R::node_a, odd_jump ? R::jump_b : R::jump_a, odd_jump ? R::node_a : R::node_b,
          odd_jump ? R::jump_a : R::jump_b},
         {R::col, R::symbol, R::local_rank, R::hist, R::prefix, R::totals, R::bases, R::tile_state, R::bin_state,
          R::global_state, final_node, final_jump, R::rank, R::initial_order, R::proof_state},
         {R::rank, R::sorted_order, R::symbol, final_node, final_jump, R::proof_state, R::owner_state},
         {R::rank, R::sorted_order, R::symbol, final_node, final_jump, R::proof_state, R::owner_state, R::out,
          R::gather_state}}};
    U32 reads = 0, writes = 0;
    for (U32 j = 0; j < plan.count; ++j) {
        const auto v = plan.views[j];
        need(v.binding.role == independently_expected[s - 1][j]);
        need(v.binding.access == (j < read_counts[s - 1] ? l::Access::srv : l::Access::uav));
        const auto i = l::index(v.binding.role);
        need(v.size == l::extent(g, v.binding.role) && v.allocation == 1000ULL + i && v.generation > 0);
        need(v.binding.slot == (v.binding.access == l::Access::srv ? reads++ : writes++));
        for (U32 k = 0; k < j; ++k) {
            need(plan.views[k].allocation != v.allocation);
        }
    }
    need(reads == read_counts[s - 1] && writes == write_counts[s - 1]);
}

void valid_cohorts() {
    for (const auto& row : facts) {
        const auto g = l::geometry(row.n, row.n, row.lanes);
        need(g.has_value());
        need(g->rows == row.n + 1 && g->tiles == row.tiles && g->hist_entries == row.hist &&
             g->sort_tiles == row.sort_tiles && g->sort_entries == row.sort_tiles * 16 && g->rounds == row.rounds &&
             g->named_bytes == row.bytes);
        auto aa = allocations(*g);
        l::Ledger ledger(*g, aa, 7, true);
        need(ledger.phase() == l::Phase::ready && ledger.generation(l::Role::col) == 1);
        U64 event = 100;
        U32 dispatches = 0, joins = 0, groups = 0;
        while (ledger.phase() == l::Phase::ready) {
            const auto next = l::step_at(*g, ledger.ordinal());
            need(next.has_value());
            if (next->stage == l::Stage::sorter_join) {
                need(!ledger.expected(event) && ledger.join_sorter(sorter_for(*g, ledger.ordinal(), event)));
                ++joins;
            } else {
                const auto plan = ledger.expected(event);
                need(plan.has_value());
                exact_bindings(*g, *plan);
                groups += plan->step.groups;
                advance(ledger, event);
                ++dispatches;
            }
            ++event;
        }
        need(ledger.phase() == l::Phase::done && ledger.failure() == l::Failure::none && joins == 1 &&
             dispatches == 7 + row.rounds && groups == (row.rounds + 3) * row.tiles + 258 + 2 * row.sort_tiles);
        need(ledger.generation(l::Role::out) == 1 && ledger.generation(l::Role::gather_state) == 1 &&
             ledger.generation(l::Role::node_a) == 1 + row.rounds / 2 &&
             ledger.generation(l::Role::node_b) == (row.rounds + 1) / 2 && !ledger.expected(event));
    }
}

void invalid_geometry() {
    need(!l::geometry(0, 1, 128) && !l::geometry(65537, 1, 128) && !l::geometry(1, 0, 128) && !l::geometry(1, 2, 128) &&
         !l::geometry(1, 1, 64));
    const auto good = l::geometry(128, 1, 128).value();
    auto bad = good;
    ++bad.hist_entries;
    const auto aa = allocations(good);
    need(l::Ledger(bad, aa, 7, true).phase() == l::Phase::invalid);
    auto alias = aa;
    alias[1].identity = alias[0].identity;
    need(l::Ledger(good, alias, 7, true).phase() == l::Phase::invalid);
    auto stride = aa;
    stride[0].view.stride = 8;
    need(l::Ledger(good, stride, 7, true).phase() == l::Phase::invalid);
    auto zero = aa;
    zero[2].identity = 0;
    need(l::Ledger(good, zero, 7, true).phase() == l::Phase::invalid);
    need(l::Ledger(good, aa, 0, true).phase() == l::Phase::invalid &&
         l::Ledger(good, aa, 7, false).phase() == l::Phase::invalid);
}

void proposal_controls() {
    const auto g = l::geometry(128, 1, 128).value();
    const auto aa = allocations(g);
    for (U32 i = 0; i < 18; ++i) {
        l::Ledger ledger(g, aa, 7, true);
        auto plan = ledger.expected(10).value();
        switch (i) {
        case 0:
            ++plan.step.groups;
            break;
        case 1:
            plan.group_y = 2;
            break;
        case 2:
            plan.group_z = 0;
            break;
        case 3:
            plan.lanes = 256;
            break;
        case 4:
            ++plan.step.round;
            break;
        case 5:
            ++plan.step.ordinal;
            break;
        case 6:
            plan.step.stage = l::Stage::prefix;
            break;
        case 7:
            plan.views[0].binding.slot = 1;
            break;
        case 8:
            plan.views[0].binding.access = l::Access::uav;
            break;
        case 9:
            ++plan.views[0].size.count;
            break;
        case 10:
            plan.views[0].generation = 0;
            break;
        case 11:
            plan.views[1].allocation = plan.views[0].allocation;
            break;
        case 12:
            plan.views[14].generation = 1;
            break;
        case 13:
            plan.private_outputs_poisoned = false;
            break;
        case 14:
            ++plan.run;
            break;
        case 15:
            --plan.count;
            break;
        case 16:
            plan.event = 0;
            break;
        case 17:
            plan.views[0].binding.role = l::Role::symbol;
            break;
        }
        need(!ledger.propose(plan) && ledger.phase() == l::Phase::known_refused &&
             ledger.failure() == l::Failure::proposal && !ledger.expected(11));
    }
}

void retirement_controls() {
    const auto g = l::geometry(128, 1, 128).value();
    const auto aa = allocations(g);
    for (U32 i = 0; i < 8; ++i) {
        l::Ledger ledger(g, aa, 7, true);
        const auto plan = ledger.expected(10).value();
        need(ledger.propose(plan));
        if (i == 0) {
            need(!ledger.recorded({7, 10, 0, true}));  // unrecorded before work
        } else if (i == 1) {
            need(!ledger.launched({7, 10, 0, false, true, true}));
        } else if (i == 2) {
            need(!ledger.launched({7, 10, 0, true, false, true}));
        } else {
            need(ledger.launched({7, 10, 0, true, true, true}));
            if (i == 3) {
                need(!ledger.complete(complete_for(plan)));  // fake event success without record
            } else if (i == 4) {
                need(!ledger.recorded({7, 10, 0, false}));
            } else {
                need(ledger.recorded({7, 10, 0, true}));
                if (i == 5) {
                    need(!ledger.recorded({7, 10, 0, true}));
                } else {
                    auto done = complete_for(plan);
                    if (i == 6)
                        done.event = 9;
                    else
                        done.known_current_retired = false;
                    need(!ledger.complete(done));
                }
            }
        }
        need(ledger.phase() == l::Phase::unknown && !ledger.expected(11) && ledger.generation(l::Role::symbol) == 0);
    }
    for (U32 i = 0; i < 5; ++i) {
        l::Ledger ledger(g, aa, 7, true);
        const auto plan = ledger.expected(10).value();
        need(ledger.propose(plan) && ledger.launched({7, 10, 0, true, true, true}) &&
             ledger.recorded({7, 10, 0, true}));
        auto done = complete_for(plan);
        if (i == 0)
            done.exact_copy = false;
        if (i == 1)
            done.all_status_clean = false;
        if (i == 2)
            done.immutable_inputs_equal = false;
        if (i == 3)
            done.independent_cpu_stage_equal = false;
        if (i == 4)
            done.canaries_equal = false;
        need(!ledger.complete(done) && ledger.phase() == l::Phase::known_refused &&
             ledger.failure() == l::Failure::proof && ledger.last_event() == 10 &&
             ledger.generation(l::Role::symbol) == 0 && !ledger.expected(11));
    }
}

void sorter_controls() {
    const auto g = l::geometry(128, 1, 128).value();
    const auto aa = allocations(g);
    for (U32 i = 0; i < 15; ++i) {
        l::Ledger ledger(g, aa, 7, true);
        U64 event = 100;
        for (;;) {
            const auto next = l::step_at(g, ledger.ordinal());
            need(next.has_value());
            if (next->stage == l::Stage::sorter_join)
                break;
            advance(ledger, event++);
        }
        auto receipt = sorter_for(g, ledger.ordinal(), event);
        switch (i) {
        case 0:
            ++receipt.run;
            break;
        case 1:
            --receipt.identity;
            break;
        case 2:
            receipt.all_known_retired = false;
            break;
        case 3:
            --receipt.dispatches;
            break;
        case 4:
            receipt.shifts[4] = 12;
            break;
        case 5:
            ++receipt.sort_entries;
            break;
        case 6:
            ++receipt.rank_generation;
            break;
        case 7:
            receipt.sorted_generation = 0;
            break;
        case 8:
            receipt.exact_source_profile = false;
            break;
        case 9:
            receipt.exact_transfer = false;
            break;
        case 10:
            receipt.all_status_clean = false;
            break;
        case 11:
            receipt.independent_sort_equal = false;
            break;
        case 12:
            receipt.canaries_equal = false;
            break;
        case 13:
            receipt.immutable_rank_equal = false;
            break;
        case 14:
            receipt.order_generation = 0;
            break;
        }
        need(!ledger.join_sorter(receipt) && ledger.failure() == l::Failure::sorter &&
             ledger.phase() == (i < 3 ? l::Phase::unknown : l::Phase::known_refused) &&
             ledger.generation(l::Role::sorted_order) == 0 && !ledger.expected(event + 1));
    }
    l::Ledger unsolicited(g, aa, 7, true);
    need(!unsolicited.join_sorter(sorter_for(g, 0, 100)) && unsolicited.phase() == l::Phase::unknown);
}

}  // namespace

int main() {
    try {
        valid_cohorts();
        invalid_geometry();
        proposal_controls();
        retirement_controls();
        sorter_controls();
        std::cout << "FLITZ_LF_GPU_DISPATCH_LEDGER_R1 PASS geometry=14 invalid_geometry=11 proposal=18"
                  << " unknown_retirement=8 known_proof_refused=5 sorter_refused=16"
                  << " stages=8 role_count=21 provider=NO native=NO device=NO\n";
        return 0;
    } catch (const std::exception&) {
        std::cerr << "FLITZ_LF_GPU_DISPATCH_LEDGER_R1 HOLD\n";
        return 78;
    }
}

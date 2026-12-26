#pragma once

// Original portable LF dispatch authority model. No COM/HIP/driver calls,
// allocation, device proof or rights. Events below are synthetic proposals
// and receipts; a future real host must independently observe each field.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace flitzzip::research::lf_gpu_dispatch {

using U32 = std::uint32_t;
using U64 = std::uint64_t;
inline constexpr U32 alphabet = 257;
inline constexpr U32 maximum = 65536;
inline constexpr std::size_t role_count = 21;

struct Geometry {
    U32 n{}, primary{}, rows{}, lanes{}, tiles{}, hist_entries{}, sort_tiles{}, sort_entries{}, rounds{};
    U64 named_bytes{};
    friend bool operator==(const Geometry&, const Geometry&) = default;
};

inline std::optional<Geometry> geometry(U32 n, U32 primary, U32 lanes) noexcept {
    if (n == 0 || n > maximum || primary == 0 || primary > n || (lanes != 128 && lanes != 256)) {
        return {};
    }
    const U32 rows = n + 1;
    const U32 tiles = (rows + lanes - 1) / lanes;
    const U32 sort_tiles = (n + lanes - 1) / lanes;
    U32 rounds = 0;
    for (U32 reach = 1; reach < n; reach *= 2) {
        ++rounds;
    }
    const U32 entries = tiles * alphabet;
    const U64 bytes = 28ULL * n + 36ULL * rows + 8ULL * entries + 12ULL * alphabet + 4ULL * tiles + 4;
    return Geometry{n, primary, rows, lanes, tiles, entries, sort_tiles, sort_tiles * 16, rounds, bytes};
}

enum class Role : U32 {
    col,
    symbol,
    local_rank,
    hist,
    prefix,
    totals,
    bases,
    tile_state,
    bin_state,
    global_state,
    node_a,
    node_b,
    jump_a,
    jump_b,
    rank,
    initial_order,
    sorted_order,
    proof_state,
    owner_state,
    gather_state,
    out
};

inline constexpr std::array<Role, role_count> roles{
    Role::col,         Role::symbol,       Role::local_rank, Role::hist,          Role::prefix,       Role::totals,
    Role::bases,       Role::tile_state,   Role::bin_state,  Role::global_state,  Role::node_a,       Role::node_b,
    Role::jump_a,      Role::jump_b,       Role::rank,       Role::initial_order, Role::sorted_order, Role::proof_state,
    Role::owner_state, Role::gather_state, Role::out};

constexpr std::size_t index(Role role) noexcept {
    return static_cast<std::size_t>(role);
}

struct Extent {
    U32 count{}, stride{};
    [[nodiscard]] U64 bytes() const noexcept {
        return U64{count} * stride;
    }
    friend bool operator==(const Extent&, const Extent&) = default;
};

inline Extent extent(const Geometry& g, Role role) noexcept {
    switch (role) {
    case Role::col:
    case Role::rank:
    case Role::initial_order:
    case Role::sorted_order:
    case Role::owner_state:
    case Role::gather_state:
    case Role::out:
        return {g.n, 4};
    case Role::symbol:
    case Role::local_rank:
    case Role::jump_a:
    case Role::jump_b:
    case Role::proof_state:
        return {g.rows, 4};
    case Role::hist:
    case Role::prefix:
        return {g.hist_entries, 4};
    case Role::totals:
    case Role::bases:
    case Role::bin_state:
        return {alphabet, 4};
    case Role::tile_state:
        return {g.tiles, 4};
    case Role::global_state:
        return {1, 4};
    case Role::node_a:
    case Role::node_b:
        return {g.rows, 8};
    }
    return {};
}

struct Allocation {
    Role role{};
    U64 identity{};
    Extent view{};
    friend bool operator==(const Allocation&, const Allocation&) = default;
};
using Allocations = std::array<Allocation, role_count>;

inline bool exact_allocations(const Geometry& g, const Allocations& allocations) noexcept {
    const auto canonical = geometry(g.n, g.primary, g.lanes);
    if (!canonical || *canonical != g) {
        return false;
    }
    U64 actual = 0;
    for (std::size_t i = 0; i < roles.size(); ++i) {
        const auto& row = allocations[i];
        if (row.role != roles[i] || row.identity == 0 || row.view != extent(g, roles[i])) {
            return false;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (allocations[j].identity == row.identity) {
                return false;
            }
        }
        actual += row.view.bytes();
    }
    return actual == g.named_bytes;
}

enum class Stage : U32 { local = 1, prefix, base, initialize, jump, proof, owner, gather, sorter_join };
enum class Access : U32 { srv, uav };

struct Step {
    Stage stage{};
    U32 round{}, groups{}, ordinal{};
    friend bool operator==(const Step&, const Step&) = default;
};

inline std::optional<Step> step_at(const Geometry& g, U32 ordinal) noexcept {
    const auto exact = geometry(g.n, g.primary, g.lanes);
    if (!exact || *exact != g) {
        return {};
    }
    if (ordinal == 0)
        return Step{Stage::local, 0, g.tiles, ordinal};
    if (ordinal == 1)
        return Step{Stage::prefix, 0, alphabet, ordinal};
    if (ordinal == 2)
        return Step{Stage::base, 0, 1, ordinal};
    if (ordinal == 3)
        return Step{Stage::initialize, 0, g.tiles, ordinal};
    if (ordinal < 4 + g.rounds)
        return Step{Stage::jump, ordinal - 4, g.tiles, ordinal};
    if (ordinal == 4 + g.rounds)
        return Step{Stage::proof, 0, g.tiles, ordinal};
    if (ordinal == 5 + g.rounds)
        return Step{Stage::sorter_join, 0, 0, ordinal};
    if (ordinal == 6 + g.rounds)
        return Step{Stage::owner, 0, g.sort_tiles, ordinal};
    if (ordinal == 7 + g.rounds)
        return Step{Stage::gather, 0, g.sort_tiles, ordinal};
    return {};
}

struct Binding {
    Role role{};
    Access access{};
    U32 slot{};
    friend bool operator==(const Binding&, const Binding&) = default;
};
struct Bindings {
    std::array<Binding, 15> items{};
    U32 count{};
    bool valid = true;
    constexpr void add(Role role, Access access, U32 slot) noexcept {
        if (count >= items.size()) {
            valid = false;
            return;
        }
        items[count++] = {role, access, slot};
    }
};

inline Bindings bindings(const Geometry& g, Step s) noexcept {
    Bindings result{};
    U32 reads = 0, writes = 0;
    const auto read = [&](Role role) { result.add(role, Access::srv, reads++); };
    const auto write = [&](Role role) { result.add(role, Access::uav, writes++); };
    const auto grid = [&] {
        read(Role::col);
        read(Role::symbol);
        read(Role::local_rank);
        read(Role::hist);
        read(Role::prefix);
        read(Role::totals);
        read(Role::bases);
        read(Role::tile_state);
        read(Role::bin_state);
        read(Role::global_state);
    };
    const auto final_node = (g.rounds & 1U) == 0 ? Role::node_a : Role::node_b;
    const auto final_jump = (g.rounds & 1U) == 0 ? Role::jump_a : Role::jump_b;
    switch (s.stage) {
    case Stage::local:
        read(Role::col);
        write(Role::symbol);
        write(Role::local_rank);
        write(Role::hist);
        write(Role::tile_state);
        break;
    case Stage::prefix:
        read(Role::hist);
        read(Role::tile_state);
        write(Role::prefix);
        write(Role::totals);
        write(Role::bin_state);
        break;
    case Stage::base:
        read(Role::totals);
        read(Role::bin_state);
        write(Role::bases);
        write(Role::global_state);
        break;
    case Stage::initialize:
        grid();
        write(Role::node_a);
        write(Role::jump_a);
        break;
    case Stage::jump:
        if ((s.round & 1U) == 0) {
            read(Role::node_a);
            read(Role::jump_a);
            write(Role::node_b);
            write(Role::jump_b);
        } else {
            read(Role::node_b);
            read(Role::jump_b);
            write(Role::node_a);
            write(Role::jump_a);
        }
        break;
    case Stage::proof:
        grid();
        read(final_node);
        read(final_jump);
        write(Role::rank);
        write(Role::initial_order);
        write(Role::proof_state);
        break;
    case Stage::owner:
    case Stage::gather:
        read(Role::rank);
        read(Role::sorted_order);
        read(Role::symbol);
        read(final_node);
        read(final_jump);
        read(Role::proof_state);
        if (s.stage == Stage::owner) {
            write(Role::owner_state);
        } else {
            read(Role::owner_state);
            write(Role::out);
            write(Role::gather_state);
        }
        break;
    case Stage::sorter_join:
        break;  // A separately verified 20-dispatch sorter receipt, not a local kernel.
    }
    return result;
}

struct View {
    Binding binding{};
    U64 allocation{};
    Extent size{};
    U32 generation{};
    friend bool operator==(const View&, const View&) = default;
};

struct Plan {
    U64 run{};
    Step step{};
    U32 group_y{}, group_z{}, lanes{};
    U64 event{};
    std::array<View, 15> views{};
    U32 count{};
    bool private_outputs_poisoned{};
    friend bool operator==(const Plan&, const Plan&) = default;
};

enum class Phase : U32 { invalid, ready, in_flight, recorded, known_refused, unknown, done };
enum class Failure : U32 { none, geometry, proposal, launch, event, retirement, proof, sorter };

// These exact fixture receipts model the outcome of independently held
// direct host calls/copy records. They are NOT actual GPU evidence or a
// way to bless arbitrary caller booleans. A native host authority must
// establish every field separately before constructing the same join.
struct Launch {
    U64 run{}, event{};
    U32 ordinal{};
    bool current_direct_accepted{}, copy_enqueued{}, output_poison_observed{};
};
struct Recorded {
    U64 run{}, event{};
    U32 ordinal{};
    bool current_event_recorded{};
};
struct Completion {
    U64 run{}, event{};
    U32 ordinal{};
    bool known_current_retired{}, exact_copy{}, all_status_clean{}, immutable_inputs_equal{},
        independent_cpu_stage_equal{}, canaries_equal{};
};
struct SorterReceipt {
    U64 run{}, identity{};
    U32 ordinal{}, n{}, lanes{}, sort_tiles{}, sort_entries{}, rank_generation{}, order_generation{},
        sorted_generation{}, dispatches{};
    std::array<U32, 5> shifts{};
    bool all_known_retired{}, exact_source_profile{}, exact_transfer{}, all_status_clean{}, immutable_rank_equal{},
        independent_sort_equal{}, canaries_equal{};
};

class Ledger {
  public:
    Ledger(Geometry g, Allocations allocations, U64 run, bool immutable_column_admitted) noexcept
        : shape_(g), allocations_(allocations), run_(run) {
        if (run == 0 || !immutable_column_admitted || !exact_allocations(g, allocations)) {
            failure_ = Failure::geometry;
            return;
        }
        generation_[index(Role::col)] = 1;
        phase_ = Phase::ready;
    }

    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;
    Ledger(Ledger&&) = delete;
    Ledger& operator=(Ledger&&) = delete;

    [[nodiscard]] Phase phase() const noexcept {
        return phase_;
    }
    [[nodiscard]] Failure failure() const noexcept {
        return failure_;
    }
    [[nodiscard]] U32 ordinal() const noexcept {
        return ordinal_;
    }
    [[nodiscard]] U64 last_event() const noexcept {
        return last_event_;
    }
    [[nodiscard]] U32 generation(Role role) const noexcept {
        const auto i = index(role);
        return i < role_count ? generation_[i] : 0;
    }

    [[nodiscard]] std::optional<Plan> expected(U64 event) const noexcept {
        if (phase_ != Phase::ready || event == 0 || event <= last_event_)
            return {};
        const auto step = step_at(shape_, ordinal_);
        if (!step || step->stage == Stage::sorter_join)
            return {};
        const auto roster = bindings(shape_, *step);
        if (!roster.valid || roster.count == 0 || roster.count > 15)
            return {};
        Plan plan{run_, *step, 1, 1, shape_.lanes, event, {}, roster.count, true};
        std::array<bool, role_count> used{};
        for (U32 i = 0; i < roster.count; ++i) {
            const auto v = roster.items[i];
            const auto j = index(v.role);
            if (j >= roles.size() || used[j])
                return {};
            used[j] = true;
            const auto current = generation_[j];
            if (v.access == Access::srv) {
                if (current == 0)
                    return {};
            } else {
                if (current >= 17)
                    return {};
            }
            plan.views[i] = {v, allocations_[j].identity, allocations_[j].view,
                             current + static_cast<U32>(v.access == Access::uav)};
        }
        return plan;
    }

    bool propose(const Plan& plan) noexcept {
        if (phase_ != Phase::ready)
            return false;
        const auto exact = expected(plan.event);
        if (!exact || *exact != plan)
            return known_refusal(Failure::proposal);
        pending_ = plan;
        phase_ = Phase::in_flight;
        return true;
    }

    bool launched(const Launch& observation) noexcept {
        if (phase_ != Phase::in_flight || launch_seen_)
            return unknown(Failure::launch);
        if (!same(observation.run, observation.event, observation.ordinal) || !observation.current_direct_accepted ||
            !observation.copy_enqueued || !observation.output_poison_observed)
            return unknown(Failure::launch);
        launch_seen_ = true;
        return true;
    }

    bool recorded(const Recorded& observation) noexcept {
        if (phase_ != Phase::in_flight || !launch_seen_ ||
            !same(observation.run, observation.event, observation.ordinal) || !observation.current_event_recorded)
            return unknown(Failure::event);
        phase_ = Phase::recorded;
        return true;
    }

    bool complete(const Completion& observation) noexcept {
        if (phase_ != Phase::recorded || !same(observation.run, observation.event, observation.ordinal) ||
            !observation.known_current_retired)
            return unknown(Failure::retirement);
        // Current direct/record identity and retirement known; semantic refusal
        // is known, but never a successful successor.
        last_event_ = pending_.event;
        if (!observation.exact_copy || !observation.all_status_clean || !observation.immutable_inputs_equal ||
            !observation.independent_cpu_stage_equal || !observation.canaries_equal)
            return known_refusal(Failure::proof);
        for (U32 i = 0; i < pending_.count; ++i) {
            const auto& view = pending_.views[i];
            if (view.binding.access == Access::uav) {
                generation_[index(view.binding.role)] = view.generation;
            }
        }
        pending_ = {};
        launch_seen_ = false;
        ++ordinal_;
        phase_ = step_at(shape_, ordinal_) ? Phase::ready : Phase::done;
        return true;
    }

    bool join_sorter(const SorterReceipt& receipt) noexcept {
        if (phase_ != Phase::ready)
            return unknown(Failure::sorter);
        const auto current = step_at(shape_, ordinal_);
        if (!current || current->stage != Stage::sorter_join)
            return unknown(Failure::sorter);
        // Unknown transfer/provider retirement is sticky even if a fixture
        // presents other success fields.
        if (receipt.run != run_ || receipt.ordinal != ordinal_ || receipt.identity == 0 ||
            receipt.identity <= last_event_ || !receipt.all_known_retired)
            return unknown(Failure::sorter);
        last_event_ = receipt.identity;
        if (receipt.n != shape_.n || receipt.lanes != shape_.lanes || receipt.sort_tiles != shape_.sort_tiles ||
            receipt.sort_entries != shape_.sort_entries || receipt.rank_generation != generation(Role::rank) ||
            generation(Role::rank) != 1 || receipt.order_generation != generation(Role::initial_order) ||
            generation(Role::initial_order) != 1 || generation(Role::sorted_order) != 0 ||
            receipt.sorted_generation != 1 || receipt.dispatches != 20 ||
            receipt.shifts != std::array<U32, 5>{0, 4, 8, 12, 16} || !receipt.exact_source_profile ||
            !receipt.exact_transfer || !receipt.all_status_clean || !receipt.immutable_rank_equal ||
            !receipt.independent_sort_equal || !receipt.canaries_equal)
            return known_refusal(Failure::sorter);
        generation_[index(Role::sorted_order)] = 1;
        ++ordinal_;
        phase_ = Phase::ready;
        return true;
    }

  private:
    bool known_refusal(Failure cause) noexcept {
        if (phase_ != Phase::invalid && phase_ != Phase::known_refused && phase_ != Phase::unknown &&
            phase_ != Phase::done) {
            phase_ = Phase::known_refused;
            failure_ = cause;
        }
        return false;
    }

    bool unknown(Failure cause) noexcept {
        if (phase_ == Phase::in_flight || phase_ == Phase::recorded) {
            phase_ = Phase::unknown;
            failure_ = cause;
        } else if (phase_ == Phase::ready) {
            phase_ = Phase::unknown;
            failure_ = cause;
        }
        return false;
    }

    [[nodiscard]] bool same(U64 run, U64 event, U32 ordinal) const noexcept {
        return run == run_ && event == pending_.event && ordinal == ordinal_;
    }

    Geometry shape_{};
    Allocations allocations_{};
    U64 run_{}, last_event_{};
    U32 ordinal_{};
    std::array<U32, role_count> generation_{};
    Plan pending_{};
    Phase phase_ = Phase::invalid;
    Failure failure_ = Failure::none;
    bool launch_seen_{};
};

}  // namespace flitzzip::research::lf_gpu_dispatch

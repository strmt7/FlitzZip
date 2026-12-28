#include "store_feature_policy.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

using flitz::commerce::AccessClass;
using flitz::commerce::classify_feature;
using flitz::commerce::decide_feature;
using flitz::commerce::EntitlementState;
using flitz::commerce::FeatureDecision;
using flitz::commerce::may_begin_feature;
using flitz::commerce::Operation;
using flitz::commerce::Product;
using flitz::commerce::StoreEntitlementGate;
using flitz::commerce::StoreLicenseObservation;

namespace {

void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("store feature policy control failed");
    }
}

constexpr std::u16string_view app = u"fixture-app-sku";
constexpr std::u16string_view add_on = u"fixture-durable-sku";

constexpr StoreLicenseObservation exact_observation() noexcept {
    return {true, true, false, app, add_on, add_on};
}

// Independently enumerated numeric truth table. Do not derive expected rows
// from the implementation's switches or from an entitlement decision.
struct ProductRow {
    unsigned product;
    std::array<unsigned, 3> ordinary;
    unsigned ordinary_count;
    std::array<unsigned, 3> premium;
};
constexpr std::array<ProductRow, 3> product_rows{{
    {1, {32, 33, 0}, 2, {40, 41, 42}},
    {2, {64, 65, 66}, 3, {72, 73, 74}},
    {3, {96, 97, 0}, 2, {104, 105, 106}},
}};
constexpr std::array<unsigned, 10> common_ordinary{{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}};

constexpr std::optional<AccessClass> expected_access(unsigned p, unsigned op) noexcept {
    for (const auto& row : product_rows) {
        if (row.product != p) {
            continue;
        }
        for (const auto common : common_ordinary) {
            if (common == op) {
                return AccessClass::ordinary;
            }
        }
        for (unsigned i = 0; i < row.ordinary_count; ++i) {
            if (row.ordinary[i] == op) {
                return AccessClass::ordinary;
            }
        }
        for (const auto premium : row.premium) {
            if (premium == op) {
                return AccessClass::premium_new_work;
            }
        }
    }
    return std::nullopt;
}

struct Counts {
    unsigned states{};
    std::uint64_t cases{};
    std::uint64_t ordinary{};
    std::uint64_t premium{};
    std::uint64_t unsupported{};
};

void sweep(Counts& counts, const StoreEntitlementGate& gate, bool entitled) {
    unsigned ordinary = 0;
    unsigned premium = 0;
    unsigned unsupported = 0;
    for (unsigned p = 0; p < 256; ++p) {
        const auto product = static_cast<Product>(static_cast<std::uint8_t>(p));
        for (unsigned op = 0; op < 256; ++op) {
            const auto operation = static_cast<Operation>(static_cast<std::uint8_t>(op));
            const auto expected = expected_access(p, op);
            require(classify_feature(product, operation) == expected);
            FeatureDecision decision = FeatureDecision::unsupported;
            bool allowed = false;
            if (expected == AccessClass::ordinary) {
                ++ordinary;
                decision = FeatureDecision::ordinary_allowed;
                allowed = true;
            } else if (expected == AccessClass::premium_new_work) {
                ++premium;
                decision = entitled ? FeatureDecision::premium_entitled : FeatureDecision::premium_locked;
                allowed = entitled;
            } else {
                ++unsupported;
            }
            require(decide_feature(gate, product, operation) == decision);
            require(may_begin_feature(gate, product, operation) == allowed);
        }
    }
    require(ordinary == 37 && premium == 9 && unsupported == 65490);
    ++counts.states;
    counts.cases += 65536;
    counts.ordinary += ordinary;
    counts.premium += premium;
    counts.unsupported += unsupported;
}

void lifecycle(Counts& counts) {
    StoreEntitlementGate gate;
    StoreEntitlementGate another;
    require(gate.state() == EntitlementState::unconfigured);
    sweep(counts, gate, false);  // 1: a never-configured product.
    require(gate.configure(app, add_on));
    require(another.configure(app, add_on));
    require(gate.state() == EntitlementState::locked);
    sweep(counts, gate, false);  // 2: configured, no license proof.

    const auto stale = gate.begin_query();
    const auto current = gate.begin_query();
    const auto foreign = another.begin_query();
    require(stale && current && foreign);
    require(gate.state() == EntitlementState::querying);
    sweep(counts, gate, false);  // 3: pending query.
    require(!gate.complete_query(*stale, exact_observation()));
    require(!gate.complete_query(*foreign, exact_observation()));
    sweep(counts, gate, false);  // 4: stale and foreign callbacks never unlock.
    require(gate.complete_query(*current, exact_observation()));
    require(gate.state() == EntitlementState::entitled);
    sweep(counts, gate, true);  // 5: exact current observation.
    require(!gate.complete_query(*current, {}));
    sweep(counts, gate, true);  // 6: duplicate completion cannot alter it.

    gate.invalidate();
    require(gate.state() == EntitlementState::locked);
    require(!gate.complete_query(*current, exact_observation()));
    sweep(counts, gate, false);  // 7: license invalidated before a new query.
    auto ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, {false, true, false, app, add_on, add_on}));
    sweep(counts, gate, false);  // 8: failed provider.
    ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, {true, true, true, app, add_on, add_on}));
    sweep(counts, gate, false);  // 9: trial is not an entitlement.
    ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, {true, true, false, app, add_on, u"wrong-addon"}));
    sweep(counts, gate, false);  // 10: wrong SKU is not entitlement.
    ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, exact_observation()));
    sweep(counts, gate, true);  // 11: exact requery.
    require(!gate.configure(app, {}));
    sweep(counts, gate, false);  // 12: invalid rebind after entitlement.
    require(gate.configure(app, add_on));
    ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, exact_observation()));
    sweep(counts, gate, true);  // 13: newly confirmed current binding.
    gate.invalidate();
    sweep(counts, gate, false);  // 14: ordinary safe retirement still free.
}

static_assert(classify_feature(Product::zip, Operation::recover_existing) == AccessClass::ordinary);
static_assert(!classify_feature(Product::zip, Operation::fs_install_driver));
static_assert(!classify_feature(Product::fs, Operation::fs_access_unqualified_volume));
static_assert(!classify_feature(Product::ram, Operation::ram_system_wide));

}  // namespace

int main() {
    try {
        Counts counts;
        lifecycle(counts);
        require(counts.states == 14 && counts.cases == 917504 && counts.ordinary == 518 && counts.premium == 126 &&
                counts.unsupported == 916860);
        std::cout << "FLITZ_STORE_FEATURE_POLICY_PURE_R1 products=3 states=14 enum_pairs=917504 "
                     "ordinary=518 premium=126 unsupported=916860 safety_unlocked=1 "
                     "system_wide=UNASSESSED store=NO purchase=NO rights=UNASSESSED\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        return EXIT_FAILURE;
    }
}

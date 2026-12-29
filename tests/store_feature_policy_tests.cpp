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
using flitz::commerce::LicenseObservationFreshness;
using flitz::commerce::LicenseObservationOrigin;
using flitz::commerce::LicenseQueryDisposition;
using flitz::commerce::may_begin_feature;
using flitz::commerce::Operation;
using flitz::commerce::PlatformCachePolicy;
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

constexpr StoreLicenseObservation make_fixture_observation(bool succeeded, bool active, bool trial,
                                                           std::u16string_view app_id, std::u16string_view map_key,
                                                           std::u16string_view sku_id) noexcept {
    return {succeeded,
            active,
            trial,
            app_id,
            map_key,
            sku_id,
            LicenseObservationOrigin::store_license_query,
            LicenseObservationFreshness::independently_verified_fresh};
}

// Independently verified freshness is a synthetic fixture tag only.
constexpr StoreLicenseObservation exact_observation() noexcept {
    return make_fixture_observation(true, true, false, app, add_on, add_on);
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
    require(gate.complete_query(*ticket, make_fixture_observation(false, true, false, app, add_on, add_on)));
    sweep(counts, gate, false);  // 8: failed provider.
    ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, make_fixture_observation(true, true, true, app, add_on, add_on)));
    sweep(counts, gate, false);  // 9: trial is not an entitlement.
    ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, make_fixture_observation(true, true, false, app, add_on, u"wrong-addon")));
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

void typed_authority_lifecycle(Counts& counts) {
    StoreEntitlementGate gate;
    auto cached = exact_observation();
    cached.freshness = LicenseObservationFreshness::platform_cache_possible;
    for (const auto policy :
         std::array{PlatformCachePolicy::unresolved, PlatformCachePolicy::require_independently_verified,
                    PlatformCachePolicy::permit_platform_managed}) {
        require(gate.configure(app, add_on, policy));
        const auto ticket = gate.begin_query();
        require(ticket.has_value());
        const auto result = gate.complete_query_evidence(*ticket, cached);
        require(result.consumed);
        const bool entitlement = policy == PlatformCachePolicy::permit_platform_managed;
        sweep(counts, gate, entitlement);  // 15-17: explicit synthetic cache policy branches.
    }
    const auto stale = gate.begin_query();
    require(stale.has_value());
    gate.invalidate();
    const auto stale_result = gate.complete_query_evidence(*stale, cached);
    require(!stale_result.consumed && stale_result.disposition == LicenseQueryDisposition::stale_foreign_or_duplicate);
    sweep(counts, gate, false);  // 18: a cache-labelled stale callback never restores a licence.

    auto uncertain = exact_observation();
    uncertain.freshness = LicenseObservationFreshness::unknown;
    auto ticket = gate.begin_query();
    require(ticket.has_value());
    auto result = gate.complete_query_evidence(*ticket, uncertain);
    require(result.consumed && result.disposition == LicenseQueryDisposition::unknown_freshness);
    sweep(counts, gate, false);  // 19: current ticket does not prove freshness.

    auto purchase = exact_observation();
    purchase.origin = LicenseObservationOrigin::purchase_completion;
    ticket = gate.begin_query();
    require(ticket.has_value());
    result = gate.complete_query_evidence(*ticket, purchase);
    require(result.consumed && result.disposition == LicenseQueryDisposition::purchase_not_license);
    sweep(counts, gate, false);  // 20: purchase completion never unlocks.

    auto unknown = exact_observation();
    unknown.origin = LicenseObservationOrigin::unknown;
    ticket = gate.begin_query();
    require(ticket.has_value());
    result = gate.complete_query_evidence(*ticket, unknown);
    require(result.consumed && result.disposition == LicenseQueryDisposition::unknown_origin);
    sweep(counts, gate, false);  // 21: unproved origin never unlocks.

    ticket = gate.begin_query();
    require(ticket.has_value());
    result = gate.complete_query_evidence(*ticket, exact_observation());
    require(result.consumed && result.disposition == LicenseQueryDisposition::verified_fresh_entitled);
    sweep(counts, gate, true);  // 22: later synthetic independently verified current licence.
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
        typed_authority_lifecycle(counts);
        require(counts.states == 22 && counts.cases == 1441792 && counts.ordinary == 814 && counts.premium == 198 &&
                counts.unsupported == 1440780);
        std::cout << "FLITZ_STORE_FEATURE_POLICY_PURE_R2 products=3 states=22 enum_pairs=1441792 "
                     "ordinary=814 premium=198 unsupported=1440780 safety_unlocked=1 "
                     "prior_states=14 typed_authority_states=8 retail_policy=UNASSESSED "
                     "system_wide=UNASSESSED store=NO purchase=NO rights=UNASSESSED\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        return EXIT_FAILURE;
    }
}

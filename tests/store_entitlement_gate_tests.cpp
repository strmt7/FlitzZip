#include "store_entitlement_gate.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <type_traits>

using flitz::commerce::AccessClass;
using flitz::commerce::EntitlementState;
using flitz::commerce::LicenseObservationFreshness;
using flitz::commerce::LicenseObservationOrigin;
using flitz::commerce::LicenseQueryDisposition;
using flitz::commerce::PlatformCachePolicy;
using flitz::commerce::StoreEntitlementGate;
using flitz::commerce::StoreLicenseObservation;

namespace {
void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("store entitlement control failed");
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
constexpr StoreLicenseObservation admitted() noexcept {
    return make_fixture_observation(true, true, false, app, add_on, add_on);
}

void check_locked(const StoreEntitlementGate& gate) {
    require(gate.may_begin(AccessClass::ordinary));
    require(!gate.may_begin(AccessClass::premium_new_work));
    require(!gate.may_begin(static_cast<AccessClass>(255)));
}

void check_admitted(const StoreEntitlementGate& gate) {
    require(gate.state() == EntitlementState::entitled);
    require(gate.may_begin(AccessClass::ordinary));
    require(gate.may_begin(AccessClass::premium_new_work));
    require(!gate.may_begin(static_cast<AccessClass>(255)));
}

void configuration() {
    StoreEntitlementGate gate;
    check_locked(gate);
    require(gate.state() == EntitlementState::unconfigured);
    require(!gate.begin_query());
    constexpr char16_t nul_id[] = {u'x', 0, u'y'};
    std::array<char16_t, 257> long_id{};
    long_id.fill(u'a');
    for (const auto& pair : std::array{std::pair{std::u16string_view{}, add_on}, std::pair{app, std::u16string_view{}},
                                       std::pair{app, app}, std::pair{std::u16string_view{nul_id, 3}, add_on},
                                       std::pair{std::u16string_view{long_id.data(), long_id.size()}, add_on},
                                       std::pair{app, std::u16string_view{u"bad id"}}}) {
        require(!gate.configure(pair.first, pair.second));
        check_locked(gate);
        require(!gate.begin_query());
    }
    require(gate.configure(app, add_on));
    require(gate.state() == EntitlementState::locked);
    check_locked(gate);
}

void exact_license() {
    StoreEntitlementGate gate;
    require(gate.configure(app, add_on));
    auto valid = admitted();
    const std::array rejected{make_fixture_observation(false, true, false, app, add_on, add_on),
                              make_fixture_observation(true, false, false, app, add_on, add_on),
                              make_fixture_observation(true, true, true, app, add_on, add_on),
                              make_fixture_observation(true, true, false, u"other-app", add_on, add_on),
                              make_fixture_observation(true, true, false, app, u"other-add-on", add_on),
                              make_fixture_observation(true, true, false, app, add_on, u"other-add-on"),
                              make_fixture_observation(true, true, false, app, {}, {}),
                              make_fixture_observation(true, true, false, app, u"Fixture-durable-sku", add_on)};
    for (const auto observation : rejected) {
        const auto ticket = gate.begin_query();
        require(ticket.has_value());
        require(gate.state() == EntitlementState::querying);
        check_locked(gate);
        const auto result = gate.complete_query_evidence(*ticket, observation);
        require(result.consumed && result.disposition == LicenseQueryDisposition::invalid_license);
        check_locked(gate);
        require(gate.state() == EntitlementState::locked);
        require(!gate.complete_query(*ticket, valid));
        check_locked(gate);
    }
    const auto ticket = gate.begin_query();
    require(ticket.has_value());
    require(gate.complete_query(*ticket, valid));
    check_admitted(gate);
    require(!gate.complete_query(*ticket, {}));
    check_admitted(gate);
}

void retirement_and_requery() {
    StoreEntitlementGate gate;
    StoreEntitlementGate foreign;
    require(gate.configure(app, add_on));
    require(foreign.configure(app, add_on));
    auto old = gate.begin_query();
    auto current = gate.begin_query();
    auto outsider = foreign.begin_query();
    require(old && current && outsider);
    require(!gate.complete_query(*old, admitted()));
    require(!gate.complete_query(*outsider, admitted()));
    check_locked(gate);
    require(gate.complete_query(*current, admitted()));
    check_admitted(gate);
    gate.invalidate();
    check_locked(gate);
    require(!gate.complete_query(*current, admitted()));
    auto changed = gate.begin_query();
    require(changed.has_value());
    gate.invalidate();
    require(!gate.complete_query(*changed, admitted()));
    check_locked(gate);
    changed = gate.begin_query();
    require(changed.has_value());
    require(gate.configure(app, u"another-durable"));
    require(!gate.complete_query(*changed, admitted()));
    check_locked(gate);
    auto new_context = gate.begin_query();
    require(new_context.has_value());
    require(gate.complete_query(*new_context, admitted()));
    check_locked(gate);
    require(!gate.configure({}, add_on));
    check_locked(gate);
}

void typed_authority() {
    StoreEntitlementGate gate;
    StoreEntitlementGate foreign;
    require(!gate.configure(app, add_on, static_cast<PlatformCachePolicy>(255)));
    require(!gate.begin_query());
    check_locked(gate);

    require(gate.configure(app, add_on));
    require(foreign.configure(app, add_on));
    auto previous = gate.begin_query();
    auto current = gate.begin_query();
    const auto outsider = foreign.begin_query();
    require(previous && current && outsider);
    for (const auto& stale : std::array{*previous, *outsider}) {
        const auto result = gate.complete_query_evidence(stale, admitted());
        require(!result.consumed && result.disposition == LicenseQueryDisposition::stale_foreign_or_duplicate);
        require(gate.state() == EntitlementState::querying);
    }
    const auto valid_result = gate.complete_query_evidence(*current, admitted());
    require(valid_result.consumed && valid_result.disposition == LicenseQueryDisposition::verified_fresh_entitled);
    check_admitted(gate);
    auto purchase = admitted();
    purchase.origin = LicenseObservationOrigin::purchase_completion;
    const auto duplicate = gate.complete_query_evidence(*current, purchase);
    require(!duplicate.consumed && duplicate.disposition == LicenseQueryDisposition::stale_foreign_or_duplicate);
    check_admitted(gate);

    // Explicit owner invalidation before considering a purchase completion.
    gate.invalidate();
    current = gate.begin_query();
    require(current.has_value());
    const auto purchase_result = gate.complete_query_evidence(*current, purchase);
    require(purchase_result.consumed && purchase_result.disposition == LicenseQueryDisposition::purchase_not_license);
    check_locked(gate);
    require(!gate.complete_query(*current, admitted()));
    check_locked(gate);

    auto cached = admitted();
    cached.freshness = LicenseObservationFreshness::platform_cache_possible;
    for (const auto policy :
         std::array{PlatformCachePolicy::unresolved, PlatformCachePolicy::require_independently_verified,
                    PlatformCachePolicy::permit_platform_managed}) {
        require(gate.configure(app, add_on, policy));
        current = gate.begin_query();
        require(current.has_value());
        const auto cache_result = gate.complete_query_evidence(*current, cached);
        require(cache_result.consumed);
        switch (policy) {
        case PlatformCachePolicy::unresolved:
            require(cache_result.disposition == LicenseQueryDisposition::cache_policy_unresolved);
            check_locked(gate);
            break;
        case PlatformCachePolicy::require_independently_verified:
            require(cache_result.disposition == LicenseQueryDisposition::cache_policy_refused);
            check_locked(gate);
            break;
        case PlatformCachePolicy::permit_platform_managed:
            require(cache_result.disposition == LicenseQueryDisposition::platform_cache_entitled);
            check_admitted(gate);
            break;
        }
        gate.invalidate();
        require(!gate.complete_query(*current, cached));
        check_locked(gate);
        auto invalid = cached;
        invalid.add_on_map_key = u"other-sku";
        current = gate.begin_query();
        require(current.has_value());
        const auto mismatch = gate.complete_query_evidence(*current, invalid);
        require(mismatch.consumed && mismatch.disposition == LicenseQueryDisposition::invalid_license);
        check_locked(gate);
        for (const auto source :
             std::array{LicenseObservationOrigin::unknown, static_cast<LicenseObservationOrigin>(255)}) {
            invalid = admitted();
            invalid.origin = source;
            current = gate.begin_query();
            require(current.has_value());
            const auto unknown = gate.complete_query_evidence(*current, invalid);
            require(unknown.consumed && unknown.disposition == LicenseQueryDisposition::unknown_origin);
            check_locked(gate);
        }
        for (const auto freshness :
             std::array{LicenseObservationFreshness::unknown, static_cast<LicenseObservationFreshness>(255)}) {
            invalid = admitted();
            invalid.freshness = freshness;
            current = gate.begin_query();
            require(current.has_value());
            const auto unknown = gate.complete_query_evidence(*current, invalid);
            require(unknown.consumed && unknown.disposition == LicenseQueryDisposition::unknown_freshness);
            check_locked(gate);
        }
        current = gate.begin_query();
        require(current.has_value());
        const auto verified = gate.complete_query_evidence(*current, admitted());
        require(verified.consumed && verified.disposition == LicenseQueryDisposition::verified_fresh_entitled);
        check_admitted(gate);
    }
}

static_assert(!std::is_copy_constructible_v<StoreEntitlementGate>);
static_assert(!std::is_move_constructible_v<StoreEntitlementGate>);
}  // namespace

int main() {
    try {
        configuration();
        exact_license();
        retirement_and_requery();
        typed_authority();
        std::cout << "FLITZ_STORE_ENTITLEMENT_PURE_R2 configuration=1 exact_license=1 "
                     "stale_foreign_retirement=1 typed_origin=1 freshness=1 cache_policy_controls=3 "
                     "retail_policy=UNASSESSED supplier_api=NO purchase=NO\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        return EXIT_FAILURE;
    }
}

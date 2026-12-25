#include "store_entitlement_gate.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <type_traits>

using flitz::commerce::AccessClass;
using flitz::commerce::EntitlementState;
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

constexpr StoreLicenseObservation admitted() noexcept {
    return {true, true, false, app, add_on, add_on};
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
    const std::array rejected{StoreLicenseObservation{false, true, false, app, add_on, add_on},
                              StoreLicenseObservation{true, false, false, app, add_on, add_on},
                              StoreLicenseObservation{true, true, true, app, add_on, add_on},
                              StoreLicenseObservation{true, true, false, u"other-app", add_on, add_on},
                              StoreLicenseObservation{true, true, false, app, u"other-add-on", add_on},
                              StoreLicenseObservation{true, true, false, app, add_on, u"other-add-on"},
                              StoreLicenseObservation{true, true, false, app, {}, {}},
                              StoreLicenseObservation{true, true, false, app, u"Fixture-durable-sku", add_on}};
    for (const auto observation : rejected) {
        const auto ticket = gate.begin_query();
        require(ticket.has_value());
        require(gate.state() == EntitlementState::querying);
        check_locked(gate);
        require(gate.complete_query(*ticket, observation));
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

static_assert(!std::is_copy_constructible_v<StoreEntitlementGate>);
static_assert(!std::is_move_constructible_v<StoreEntitlementGate>);
}  // namespace

int main() {
    try {
        configuration();
        exact_license();
        retirement_and_requery();
        std::cout << "FLITZ_STORE_ENTITLEMENT_PURE_R1 configuration=1 exact_license=1 "
                     "stale_foreign_retirement=1 supplier_api=NO purchase=NO\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        return EXIT_FAILURE;
    }
}

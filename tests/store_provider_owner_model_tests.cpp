#include "store_provider_owner_model.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <iostream>
#include <latch>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace {

using flitz::commerce::AccessClass;
using flitz::commerce::LicenseQueryDisposition;
using flitz::commerce::OwnerRetirement;
using flitz::commerce::PlatformCachePolicy;
using flitz::commerce::ProviderFixedId;
using flitz::commerce::ProviderSnapshot;
using flitz::commerce::PurchaseNotice;
using flitz::commerce::QueryAcquisition;
using flitz::commerce::QueryTerminal;
using flitz::commerce::SettleState;
using flitz::commerce::StoreProviderOwnerModel;

using Model = StoreProviderOwnerModel;
constexpr auto kPlatform = PlatformCachePolicy::permit_platform_managed;
constexpr auto kKnown = OwnerRetirement::known_closed_and_drained;
constexpr auto kUnknown = OwnerRetirement::unknown;
constexpr auto kPremium = AccessClass::premium_new_work;
constexpr auto kOrdinary = AccessClass::ordinary;

std::uint64_t checks{};

void require(bool condition, const char* label) {
    ++checks;
    if (!condition) {
        throw std::runtime_error(label);
    }
}

[[nodiscard]] ProviderSnapshot snapshot() {
    return {true,
            false,
            true,
            ProviderFixedId::copy(u"fixture-app"),
            ProviderFixedId::copy(u"fixture-durable"),
            ProviderFixedId::copy(u"fixture-durable")};
}

[[nodiscard]] Model::EventToken context(Model& model, PlatformCachePolicy policy = kPlatform) {
    auto token = model.activate_context(u"fixture-app", u"fixture-durable", policy);
    require(token.has_value(), "context");
    require(model.may_begin(kOrdinary) && !model.may_begin(kPremium), "context initially locked");
    return std::move(*token);
}

[[nodiscard]] Model::QueryToken reserve(Model& m, const Model::EventToken& e) {
    auto q = m.reserve_query(e);
    require(q.has_value(), "query reserve");
    require(m.state().query_reserved && m.state().acquire_unknown, "reserve before acquire");
    require(!m.reserve_query(e).has_value(), "no second reservation");
    require(!m.may_begin(kPremium) && m.may_begin(kOrdinary), "pending query locked");
    return std::move(*q);
}

[[nodiscard]] flitz::commerce::ProviderSettle finish(Model& m, const Model::QueryToken& q, ProviderSnapshot value,
                                                     QueryTerminal state = QueryTerminal::success) {
    require(m.record_acquisition(q, QueryAcquisition::owned), "query owned");
    require(Model::callback_terminal(q, state, value), "one terminal");
    require(m.settle(q).state == SettleState::refused, "retire before settle");
    require(m.record_retirement(q, kKnown), "known drain and retire");
    return m.settle(q);
}

void admit(Model& m, const Model::EventToken& e) {
    const auto q = reserve(m, e);
    const auto result = finish(m, q, snapshot());
    require(result.state == SettleState::consumed, "query consumed");
    require(result.disposition == LicenseQueryDisposition::platform_cache_entitled, "OS cache possible valid");
    require(m.may_begin(kPremium) && m.may_begin(kOrdinary), "admit new and ordinary");
}

void test_fixed_identifiers() {
    require(!ProviderFixedId::copy(u"").has_value(), "empty ID");
    require(!ProviderFixedId::copy(u"two words").has_value(), "space ID");
    require(!ProviderFixedId::copy(std::u16string_view(u"a\0b", 3)).has_value(), "embedded nul");
    require(!ProviderFixedId::copy(std::u16string_view(u"a\x7f", 2)).has_value(), "DEL ID");
    require(!ProviderFixedId::copy(std::u16string(257, u'x')).has_value(), "overlong ID");
    const auto max_id = ProviderFixedId::copy(std::u16string(256, u'x'));
    require(max_id.has_value() && max_id->view().size() == 256, "maximum ID");
    Model m;
    require(!m.activate_context(u"same", u"same", kPlatform).has_value(), "same IDs");
    require(!m.activate_context(u"fixture-app", u"fixture-durable", static_cast<PlatformCachePolicy>(255)).has_value(),
            "unknown policy");
    require(!m.may_begin(kPremium) && m.may_begin(kOrdinary), "invalid unconfigured");
}

void test_os_snapshot_and_immediate_completion() {
    Model model;
    const auto e = context(model);
    const auto q = reserve(model, e);
    require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "early terminal retained");
    require(model.state().terminal_seen && model.state().acquire_unknown, "early result no acquisition");
    require(model.settle(q).state == SettleState::refused, "early result not consumed");
    require(model.record_acquisition(q, QueryAcquisition::owned), "owner acquired");
    require(!model.state().acquire_unknown, "known acquisition");
    require(model.settle(q).state == SettleState::refused, "no grant before drain");
    require(model.record_retirement(q, kKnown), "known retire");
    const auto result = model.settle(q);
    require(result.state == SettleState::consumed &&
                result.disposition == LicenseQueryDisposition::platform_cache_entitled,
            "cached platform snapshot admitted");
    require(!Model::callback_terminal(q, QueryTerminal::success, snapshot()), "old callback rejected");
    require(model.settle(q).state == SettleState::refused, "old settle rejected");
    require(!model.record_retirement(q, kKnown), "old retire rejected");
    require(model.may_begin(kPremium), "old result cannot change grant");
    require(!model.reserve_query(e).has_value(), "no unsolicited requery");
}

void test_license_refusals() {
    std::array<ProviderSnapshot, 8> rows{};
    for (auto& row : rows) {
        row = snapshot();
    }
    rows[0].app_active = false;
    rows[1].app_trial = true;
    rows[2].exact_durable_map_present = false;
    rows[3].app_sku = ProviderFixedId::copy(u"foreign-app");
    rows[4].map_key = ProviderFixedId::copy(u"foreign-key");
    rows[5].durable_sku = ProviderFixedId::copy(u"foreign-sku");
    rows[6].app_sku.reset();
    rows[7].durable_sku.reset();
    Model model;
    const auto e = context(model);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (i != 0) {
            require(model.request_refresh(e), "explicit refresh");
        }
        const auto q = reserve(model, e);
        const auto result = finish(model, q, rows[i]);
        require(result.state == SettleState::consumed && result.disposition == LicenseQueryDisposition::invalid_license,
                "invalid OS snapshot");
        require(!model.may_begin(kPremium) && model.may_begin(kOrdinary), "invalid snapshot cannot unlock");
    }
    for (auto state : {QueryTerminal::error, QueryTerminal::cancelled}) {
        require(model.request_refresh(e), "refresh after refusal");
        const auto q = reserve(model, e);
        const auto result = finish(model, q, snapshot(), state);
        require(result.state == SettleState::consumed && result.disposition == LicenseQueryDisposition::invalid_license,
                "error/cancel not entitlement");
        require(!model.may_begin(kPremium) && model.may_begin(kOrdinary), "error safe");
    }
    for (auto policy : {PlatformCachePolicy::unresolved, PlatformCachePolicy::require_independently_verified}) {
        Model other;
        const auto oe = context(other, policy);
        const auto q = reserve(other, oe);
        const auto result = finish(other, q, snapshot());
        const auto wanted = policy == PlatformCachePolicy::unresolved ? LicenseQueryDisposition::cache_policy_unresolved
                                                                      : LicenseQueryDisposition::cache_policy_refused;
        require(result.state == SettleState::consumed && result.disposition == wanted, "explicit policy hold");
        require(!other.may_begin(kPremium) && other.may_begin(kOrdinary), "no fabricated fresh");
    }
}

void test_event_linearization_and_requery() {
    Model m;
    const auto e = context(m);
    admit(m, e);
    require(Model::notice_license_change(e), "event one");
    require(Model::notice_license_change(e), "event coalesced");
    require(m.state().invalidation_pending && m.state().refresh_requested, "event latch");
    require(!m.may_begin(kPremium) && m.may_begin(kOrdinary), "event before admission");
    const auto q = reserve(m, e);
    require(m.record_acquisition(q, QueryAcquisition::owned), "query owned");
    require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "query terminal");
    require(Model::notice_license_change(e), "event between result and settle");
    require(m.record_retirement(q, kKnown), "drained result");
    require(m.settle(q).state == SettleState::stale, "stale after invalidation");
    require(m.state().refresh_requested && !m.may_begin(kPremium), "one queued requery");
    admit(m, e);
    require(m.request_refresh(e), "resume/cadence explicit refresh");
    require(!m.may_begin(kPremium), "cadence locks only new work pending query");
    admit(m, e);
}

void test_known_no_operation_and_timeout() {
    Model m;
    const auto e = context(m);
    const auto no = reserve(m, e);
    require(m.record_acquisition(no, QueryAcquisition::known_no_operation), "known failed start");
    require(!m.state().query_reserved && !m.state().sticky_unknown, "known absence permits retirement");
    require(!m.may_begin(kPremium) && m.may_begin(kOrdinary), "start failure locked");
    require(m.request_refresh(e), "explicit new query");
    const auto q = reserve(m, e);
    require(!Model::callback_terminal(no, QueryTerminal::success, snapshot()), "stale operation");
    require(m.record_acquisition(q, QueryAcquisition::owned), "owned query");
    require(m.invalidate_pending(q), "timeout invalidates ticket");
    require(!m.reserve_query(e).has_value() && !m.may_begin(kPremium), "timeout not retirement");
    require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "late result retained for drain");
    require(m.record_retirement(q, kKnown), "late terminal known retired");
    require(m.settle(q).state == SettleState::stale, "late result cannot unlock");
    require(!m.state().query_reserved && !m.may_begin(kPremium), "no automatic retry");
    require(m.request_refresh(e), "explicit next query");
    admit(m, e);
}

void test_sticky_acquisition_and_retirement() {
    {
        Model m;
        const auto e = context(m);
        const auto q = reserve(m, e);
        require(!m.record_acquisition(q, QueryAcquisition::unknown), "acquisition unknown");
        require(m.state().sticky_unknown && m.state().query_reserved && m.state().acquire_unknown,
                "sticky acquisition");
        require(!m.record_acquisition(q, QueryAcquisition::owned), "no acquisition upgrade");
        require(!m.reserve_query(e).has_value() && !m.may_begin(kPremium), "no successor");
        require(m.retire_event(e, kKnown), "independent known event retirement");
        require(!m.retire_event(e, kKnown), "event retire once");
        require(!m.retire_context(e, kKnown), "no context release with unknown query");
        require(m.begin_shutdown() && !m.can_release() && m.may_begin(kOrdinary), "unknown retained");
    }
    {
        Model m;
        const auto e = context(m);
        const auto q = reserve(m, e);
        require(m.record_acquisition(q, QueryAcquisition::owned), "owned");
        require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "terminal");
        require(!m.record_retirement(q, kUnknown), "retirement unknown");
        require(m.state().sticky_unknown && m.state().retirement_attempted && !m.state().retirement_known,
                "sticky retire");
        require(!m.record_retirement(q, kKnown), "no close retry");
        require(m.settle(q).state == SettleState::refused && !m.may_begin(kPremium), "unknown cannot unlock");
        require(m.may_begin(kOrdinary), "ordinary unaffected");
    }
    {
        Model m;
        const auto e = context(m);
        const auto q = reserve(m, e);
        require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "early callback");
        require(!m.record_acquisition(q, QueryAcquisition::known_no_operation), "contradictory absence");
        require(m.state().sticky_unknown && m.state().query_reserved, "retain contradictory owner");
    }
    {
        Model m;
        const auto e = context(m);
        const auto q = reserve(m, e);
        require(m.record_acquisition(q, QueryAcquisition::owned), "owner");
        require(!m.record_retirement(q, kKnown), "no retirement before terminal");
        require(m.state().sticky_unknown && !m.state().retirement_known, "premature close HOLD");
        require(!Model::callback_terminal(q, QueryTerminal::success, snapshot()), "unknown later result no successor");
    }
}

void test_foreign_duplicate_and_moved_tokens() {
    {
        Model a;
        Model b;
        const auto ea = context(a);
        const auto eb = context(b);
        const auto qa = reserve(a, ea);
        const auto qb = reserve(b, eb);
        require(!a.request_refresh(eb), "foreign context");
        require(!a.record_acquisition(qb, QueryAcquisition::owned), "foreign query");
        require(a.settle(qb).state == SettleState::refused, "foreign settlement");
        require(a.record_acquisition(qa, QueryAcquisition::owned), "valid owner");
        require(Model::callback_terminal(qa, QueryTerminal::success, snapshot()), "first callback");
        require(!Model::callback_terminal(qa, QueryTerminal::success, snapshot()), "duplicate callback");
        require(a.state().sticky_unknown && !a.may_begin(kPremium), "duplicate protocol HOLD");
        require(!a.record_retirement(qa, kKnown) && a.state().retirement_known,
                "known resource can retire but HOLD sticky");
        require(a.settle(qa).state == SettleState::refused, "duplicate cannot consume");
        require(finish(b, qb, snapshot()).disposition == LicenseQueryDisposition::platform_cache_entitled,
                "foreign model unaffected");
        require(b.may_begin(kPremium), "independent owner");
    }
    {
        Model m;
        auto e = context(m);
        auto moved = std::move(e);
        require(!Model::notice_license_change(e), "moved event token");
        auto q = reserve(m, moved);
        auto live = std::move(q);
        require(!Model::callback_terminal(q, QueryTerminal::success, snapshot()), "moved query token");
        require(finish(m, live, snapshot()).disposition == LicenseQueryDisposition::platform_cache_entitled,
                "live token");
    }
    {
        std::optional<Model::QueryToken> retained_query;
        std::optional<Model::EventToken> retained_event;
        {
            Model model;
            retained_event = context(model);
            retained_query = reserve(model, *retained_event);
        }
        // Strong token retains only the model memory, not a real provider
        // close guarantee; a gone outer wrapper cannot accept callbacks.
        require(!Model::notice_license_change(*retained_event), "gone wrapper event");
        require(!Model::callback_terminal(*retained_query, QueryTerminal::success, snapshot()), "gone wrapper query");
    }
    {
        Model m;
        const auto e = context(m);
        const auto q = reserve(m, e);
        require(m.record_acquisition(q, QueryAcquisition::owned), "owned unknown terminal");
        require(!Model::callback_terminal(q, static_cast<QueryTerminal>(255), snapshot()), "unknown terminal");
        require(m.state().sticky_unknown && !m.may_begin(kPremium), "unknown terminal HOLD");
    }
}

void test_purchase_notice_is_not_license() {
    Model m;
    const auto e = context(m);
    admit(m, e);
    require(!m.reserve_purchase_notice(e, false).has_value(), "unqualified UI owner");
    require(m.may_begin(kPremium), "refused UI action no mutation");
    auto p = m.reserve_purchase_notice(e, true);
    require(p.has_value() && m.state().purchase_reserved, "separate UI notification reservation");
    require(!m.may_begin(kPremium) && m.may_begin(kOrdinary), "purchase pending locked");
    require(!m.reserve_query(e).has_value() && !m.reserve_purchase_notice(e, true).has_value(), "one owner slot");
    require(m.purchase_notice(*p, PurchaseNotice::succeeded, kKnown), "success notification");
    require(m.state().refresh_requested && !m.may_begin(kPremium), "purchase success never grant");
    require(!m.purchase_notice(*p, PurchaseNotice::succeeded, kKnown), "duplicate purchase notification");
    admit(m, e);
    auto again = m.reserve_purchase_notice(e, true);
    require(again.has_value(), "second exact ticket");
    require(!m.purchase_notice(*p, PurchaseNotice::already_purchased, kKnown), "stale same-context ticket");
    require(m.purchase_notice(*again, PurchaseNotice::already_purchased, kKnown), "already owned notification");
    require(!m.may_begin(kPremium) && m.state().refresh_requested, "already owned not license");
    admit(m, e);
    for (auto notice : {PurchaseNotice::not_purchased, PurchaseNotice::network_error, PurchaseNotice::server_error}) {
        auto canceled = m.reserve_purchase_notice(e, true);
        require(canceled.has_value(), "purchase notification reservation");
        require(m.purchase_notice(*canceled, notice, kKnown), "known refusal notification");
        require(!m.may_begin(kPremium) && !m.state().refresh_requested, "refusal no grant no auto retry");
        require(m.request_refresh(e), "manual requery");
        admit(m, e);
    }
    auto unknown = m.reserve_purchase_notice(e, true);
    require(unknown.has_value(), "unknown owner reservation");
    require(!m.purchase_notice(*unknown, PurchaseNotice::succeeded, kUnknown), "unknown UI retirement");
    require(m.state().sticky_unknown && !m.may_begin(kPremium) && m.may_begin(kOrdinary), "UI unknown HOLD");
}

void test_context_retirement_switch_and_shutdown() {
    {
        Model m;
        const auto old_event = context(m);
        const auto q = reserve(m, old_event);
        require(m.record_acquisition(q, QueryAcquisition::owned), "owner");
        require(!m.retire_context(old_event, kKnown), "event and query before context");
        require(m.retire_event(old_event, kKnown), "event independent drain");
        require(m.state().context_retiring && m.state().event_retirement_known, "context retained");
        require(!Model::notice_license_change(old_event), "drained event token");
        require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "late query terminal for drain");
        require(m.record_retirement(q, kKnown), "query known drained");
        require(m.settle(q).state == SettleState::stale, "retiring context stale");
        require(m.retire_context(old_event, kKnown), "separate context retirement");
        require(!Model::notice_license_change(old_event), "old context token");
        const auto current = context(m);
        require(!m.request_refresh(old_event) && !m.reserve_query(old_event).has_value(),
                "old context cannot select new");
        admit(m, current);
        require(m.begin_shutdown(), "shutdown initiation");
        require(!m.may_begin(kPremium) && m.may_begin(kOrdinary), "shutdown never blocks ordinary");
        require(!m.can_release(), "not yet retired");
        require(m.retire_event(current, kKnown), "current event known");
        require(m.retire_context(current, kKnown), "current context known");
        require(m.can_release() && !m.may_begin(kPremium) && m.may_begin(kOrdinary), "known release model only");
    }
    {
        Model m;
        const auto e = context(m);
        require(!m.retire_event(e, kUnknown), "event unknown");
        require(!m.retire_event(e, kKnown), "no event retry");
        require(m.state().sticky_unknown && !m.retire_context(e, kKnown), "context held");
        require(m.begin_shutdown() && !m.can_release(), "unknown release refused");
    }
    {
        Model m;
        const auto e = context(m);
        require(m.retire_event(e, kKnown), "known event");
        require(!m.retire_context(e, kUnknown), "context close unknown");
        require(!m.retire_context(e, kKnown), "no context close retry");
        require(m.begin_shutdown() && !m.can_release() && m.may_begin(kOrdinary), "context unknown retained");
    }
}

// One controlled callback thread at a time. Three one-shot latches establish
// ready/go/done without sleeps, timing assertions or detached workers.
// No throwing assertion in the owner before it has released and joined the
// worker; callback exceptions are retained, then rethrown only after join.
template <class Function> [[nodiscard]] auto controlled_worker(Function&& function) {
    using Result = decltype(function());
    Result result{};
    std::exception_ptr failure;
    std::latch ready(1), go(1), done(1);
    std::jthread worker([&] {
        ready.count_down();
        go.wait();
        try {
            result = function();
        } catch (...) {
            failure = std::current_exception();
        }
        done.count_down();
    });
    ready.wait();
    go.count_down();
    done.wait();
    worker.join();
    if (failure) {
        std::rethrow_exception(failure);
    }
    return result;
}

void test_controlled_callback_thread_boundaries() {
    {
        Model owner;
        const auto e = context(owner);
        admit(owner, e);
        const auto observed = controlled_worker([&] {
            return std::array{Model::notice_license_change(e), !owner.may_begin(kPremium), owner.may_begin(kOrdinary)};
        });
        require(observed == std::array{true, true, true}, "worker event and owner-thread refusal");
        require(owner.state().invalidation_pending && owner.state().refresh_requested, "worker dirty latch retained");
        require(!owner.may_begin(kPremium) && owner.may_begin(kOrdinary), "event linearized before owner admission");
        admit(owner, e);
    }
    {
        Model owner;
        const auto e = context(owner);
        const auto q = reserve(owner, e);
        const auto observed = controlled_worker([&] {
            return std::array{Model::callback_terminal(q, QueryTerminal::success, snapshot()),
                              !owner.record_acquisition(q, QueryAcquisition::owned),
                              owner.settle(q).state == SettleState::refused};
        });
        require(observed == std::array{true, true, true}, "worker terminal before owner acquisition return");
        require(owner.state().acquire_unknown && owner.state().terminal_seen, "early result retained without owner");
        require(owner.settle(q).state == SettleState::refused && !owner.may_begin(kPremium), "early callback no grant");
        require(owner.record_acquisition(q, QueryAcquisition::owned), "owner acquisition exact");
        require(owner.record_retirement(q, kKnown), "known drained worker result");
        require(owner.settle(q).disposition == LicenseQueryDisposition::platform_cache_entitled, "owner exact consume");
        require(owner.may_begin(kPremium), "valid owner snapshot after drain");
        // A callback after the exact known-retired and consumed operation is
        // stale. It cannot change the current context or accepted grant.
        const auto late = controlled_worker([&] {
            return std::array{!Model::callback_terminal(q, QueryTerminal::success, snapshot()),
                              !owner.request_refresh(e), !owner.may_begin(kPremium)};
        });
        require(late == std::array{true, true, true}, "late stale worker and wrong owner refused");
        require(owner.may_begin(kPremium), "stale worker cannot invalidate current grant");
    }
    {
        Model owner;
        const auto e = context(owner);
        const auto q = reserve(owner, e);
        require(owner.record_acquisition(q, QueryAcquisition::owned), "owner recorded query");
        require(Model::callback_terminal(q, QueryTerminal::success, snapshot()), "prior terminal receipt");
        require(owner.record_retirement(q, kKnown), "prior known retirement receipt");
        // A callback claimed after known drain but before owner result consume
        // contradicts the active record. It does not get a second grant or a
        // positive successor; this synthetic protocol error is sticky.
        const auto duplicate = controlled_worker([&] {
            return std::array{!Model::callback_terminal(q, QueryTerminal::success, snapshot()),
                              !owner.record_retirement(q, kKnown), owner.settle(q).state == SettleState::refused};
        });
        require(duplicate == std::array{true, true, true}, "duplicate worker protocol refusal");
        require(owner.state().sticky_unknown && owner.state().retirement_known, "known prior owner and sticky unknown");
        require(owner.settle(q).state == SettleState::refused && !owner.may_begin(kPremium), "contradiction no grant");
        require(owner.retire_event(e, kKnown), "known event can retire after callback contradiction");
        require(!owner.retire_context(e, kKnown) && owner.may_begin(kOrdinary), "unknown context retained");
    }
    {
        Model owner;
        const auto e = context(owner);
        const auto q = reserve(owner, e);
        const auto refused = controlled_worker([&] {
            return std::array{!owner.request_refresh(e),
                              !owner.reserve_query(e).has_value(),
                              !owner.reserve_purchase_notice(e, true).has_value(),
                              !owner.record_acquisition(q, QueryAcquisition::owned),
                              !owner.invalidate_pending(q),
                              !owner.record_retirement(q, kKnown),
                              owner.settle(q).state == SettleState::refused,
                              !owner.retire_event(e, kKnown),
                              !owner.retire_context(e, kKnown),
                              !owner.begin_shutdown(),
                              !owner.can_release(),
                              !owner.may_begin(kPremium),
                              owner.may_begin(kOrdinary)};
        });
        for (const bool control : refused) {
            require(control, "worker cannot act as owner");
        }
        const auto state = owner.state();
        require(state.acquire_unknown && state.query_reserved && !state.sticky_unknown && !state.terminal_seen &&
                    !state.retirement_attempted && !state.shutting_down,
                "wrong thread made no owner transition");
        require(finish(owner, q, snapshot()).disposition == LicenseQueryDisposition::platform_cache_entitled,
                "correct owner still consumes");
        require(owner.may_begin(kPremium), "correct owner unaffected");
    }
}

}  // namespace

int main() {
    try {
        test_fixed_identifiers();
        test_os_snapshot_and_immediate_completion();
        test_license_refusals();
        test_event_linearization_and_requery();
        test_known_no_operation_and_timeout();
        test_sticky_acquisition_and_retirement();
        test_foreign_duplicate_and_moved_tokens();
        test_purchase_notice_is_not_license();
        test_context_retirement_switch_and_shutdown();
        test_controlled_callback_thread_boundaries();
        std::cout << "FLITZ_STORE_PROVIDER_OWNER_MOCK_PASS suites=10 synthetic_workers=5 checks=" << checks
                  << " stock=NO winrt=NO store=NO ui=NO purchase=NO network=NO rights=UNASSESSED\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FLITZ_STORE_PROVIDER_OWNER_MOCK_HOLD " << e.what() << '\n';
        return 1;
    }
}

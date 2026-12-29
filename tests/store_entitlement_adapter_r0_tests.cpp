#include "store_entitlement_adapter_r0.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>

using namespace flitz::commerce;
using namespace flitz::commerce::adapter_r0;

namespace {
std::size_t checks{};
std::size_t groups{};
void check(bool value) {
    ++checks;
    if (!value) {
        throw std::runtime_error("store adapter control failed");
    }
}
Id id(std::u16string_view s) {
    const auto value = Id::make(s);
    check(value.has_value());
    return *value;
}
const Site owner{11U, 12U, 13U, 14U, 15U, true, true};
const Id app = id(u"fixture-base-sku");
const Id product = id(u"fixture-addon-product");
const Id sku = id(u"fixture-addon-sku");
const Id foreign = id(u"fixture-foreign");
Catalogue catalog(PlatformCachePolicy policy = PlatformCachePolicy::permit_platform_managed) {
    return {app, product, sku, policy};
}
LicenseValue valid() {
    return {true, true, false, true, app, sku, sku, Membership::durable, Cache::possible};
}
LicenseValue missing() {
    return {true, true, false, true, app, Id{}, Id{}, Membership::missing, Cache::possible};
}
const OfferObservation offered{product, true, true, true};

enum class Call : std::uint8_t { bind, query, purchase, poll, close, unbind };
class Fake final : public Transport {
  public:
    std::array<Call, 96U> calls{};
    std::size_t count{};
    bool bad{};
    std::shared_ptr<EventCell> event;
    OwnerReceipt bind_result{Outcome::known_ok, 101U};
    std::optional<OwnerReceipt> start_override;
    std::uint64_t next{201U};
    std::uint64_t live{};
    PollKind poll_kind{PollKind::license_value};
    Value value{valid()};
    std::optional<std::uint64_t> poll_token;
    Outcome close_result{Outcome::known_ok};
    Outcome unbind_result{Outcome::known_ok};
    bool event_bind{};
    bool event_start{};
    bool event_poll{};
    bool event_close{};
    Adapter* reenter{};
    Result reentrant_result{Result::busy};

    void note(Call c) noexcept {
        if (count >= calls.size()) {
            bad = true;
            return;
        }
        calls[count++] = c;
    }
    void publish_if(bool enabled) noexcept {
        if (enabled && event) {
            event->publish();
        }
    }
    OwnerReceipt bind(const Site& site, std::shared_ptr<EventCell> cell) noexcept override {
        note(Call::bind);
        bad = bad || !(site == owner) || !cell;
        event = std::move(cell);
        publish_if(event_bind);
        return bind_result;
    }
    OwnerReceipt start(std::uint64_t context, Operation kind, const Id& selected) noexcept override {
        note(kind == Operation::license ? Call::query : Call::purchase);
        bad = bad || context != bind_result.token || live != 0U ||
              (kind == Operation::license ? !selected.empty() : !(selected == product));
        OwnerReceipt answer = start_override ? *start_override : OwnerReceipt{Outcome::known_ok, next++};
        live = answer.token;
        publish_if(event_start);
        return answer;
    }
    PollReceipt poll(std::uint64_t context, std::uint64_t operation) noexcept override {
        note(Call::poll);
        bad = bad || context != bind_result.token || operation != live || live == 0U;
        if (reenter != nullptr) {
            reentrant_result = reenter->observe(owner);
        }
        publish_if(event_poll);
        return {poll_token.value_or(operation), poll_kind, value};
    }
    Outcome close_operation(std::uint64_t context, std::uint64_t operation) noexcept override {
        note(Call::close);
        bad = bad || context != bind_result.token || operation != live || live == 0U;
        publish_if(event_close);
        if (close_result == Outcome::known_ok) {
            live = 0U;
        }
        return close_result;
    }
    Outcome unbind(std::uint64_t context) noexcept override {
        note(Call::unbind);
        bad = bad || context != bind_result.token || live != 0U;
        // Keep the cell to exercise an already-delivered event after revoke.
        return unbind_result;
    }
    template <std::size_t N>
    void trace(const std::array<Call, N>& expected) const {
        check(!bad && count == N);
        for (std::size_t i = 0; i < N; ++i) {
            check(calls[i] == expected[i]);
        }
    }
};
struct Fixture final {
    Fake ops;
    Adapter adapter;
    explicit Fixture(PlatformCachePolicy p = PlatformCachePolicy::permit_platform_managed,
                     Site site = owner) : ops{}, adapter(ops, site, catalog(p)) {}
    void bind() {
        check(adapter.bind(owner) == Result::bound);
        check(!adapter.safe_to_destroy());
        locked();
    }
    void ordinary() {
        check(adapter.may_begin(AccessClass::ordinary, owner));
        check(adapter.may_begin(AccessClass::ordinary, Site{}));
        check(!adapter.may_begin(static_cast<AccessClass>(255U), owner));
    }
    void locked() {
        ordinary();
        check(!adapter.may_begin(AccessClass::premium_new_work, owner));
    }
    void admitted() {
        ordinary();
        check(adapter.may_begin(AccessClass::premium_new_work, owner));
        check(!adapter.may_begin(AccessClass::premium_new_work, Site{}));
    }
    Result license(const LicenseValue& value) {
        ops.poll_kind = PollKind::license_value;
        ops.value = value;
        check(adapter.begin_query(owner) == Result::started);
        locked();
        return adapter.observe(owner);
    }
    Adapter::OfferTicket offer() {
        check(license(missing()) == Result::license_locked);
        locked();
        check(!adapter.refresh_needed());
        const auto one = adapter.present_offer(owner, offered);
        check(one.has_value());
        return *one;
    }
    void close() {
        check(adapter.shutdown(owner) == Result::closed);
        check(adapter.safe_to_destroy());
        check(adapter.retained_context() == 0U && adapter.retained_operation() == 0U);
        locked();
    }
    void hold(std::uint64_t context, std::uint64_t operation) {
        check(adapter.phase() == Phase::held_unknown);
        check(adapter.retained_context() == context && adapter.retained_operation() == operation);
        check(!adapter.safe_to_destroy());
        locked();
        const std::size_t before = ops.count;
        check(adapter.bind(owner) == Result::held_unknown);
        check(adapter.begin_query(owner) == Result::held_unknown);
        check(adapter.observe(owner) == Result::held_unknown);
        check(!adapter.present_offer(owner, offered));
        check(adapter.shutdown(owner) == Result::held_unknown);
        check(ops.count == before && !ops.bad);
    }
};
// Unknown synthetic fixtures remain externally retained until the pure test
// process ends. No provider/OS resource exists in these controls.
std::array<std::unique_ptr<Fixture>, 32U> unknowns;
std::size_t unknown_count{};
Fixture& retained() {
    check(unknown_count < unknowns.size());
    unknowns[unknown_count] = std::make_unique<Fixture>();
    return *unknowns[unknown_count++];
}

void fixed_boundary() {
    ++groups;
    check(!Id::make(u""));
    check(!Id::make(u"bad id"));
    const std::array<char16_t, 3U> embedded{u'a', 0U, u'b'};
    check(!Id::make({embedded.data(), embedded.size()}));
    std::array<char16_t, 257U> large{};
    large.fill(u'z');
    check(!Id::make({large.data(), large.size()}));
    check(Id::make({large.data(), 256U}).has_value());
    check(!(app == sku));
    Fake fake;
    Catalogue malformed{app, product, product, PlatformCachePolicy::permit_platform_managed};
    Adapter none(fake, owner, malformed);
    check(none.safe_to_destroy());
    check(none.bind(owner) == Result::refused);
    check(none.may_begin(AccessClass::ordinary, owner));
    check(!none.may_begin(AccessClass::premium_new_work, owner));
    check(fake.count == 0U);
    Site invalid = owner;
    invalid.non_elevated = false;
    Adapter elevated(fake, invalid, catalog());
    check(elevated.bind(invalid) == Result::refused && fake.count == 0U);
    Adapter bad_policy(fake, owner, catalog(static_cast<PlatformCachePolicy>(255U)));
    check(bad_policy.bind(owner) == Result::refused && fake.count == 0U);
}

void normal_and_events() {
    ++groups;
    Fixture f;
    f.bind();
    f.ops.event->publish();
    check(f.adapter.begin_query(owner) == Result::started);
    f.locked();
    check(f.adapter.begin_query(owner) == Result::busy);
    check(f.adapter.shutdown(owner) == Result::busy);
    f.ops.reenter = &f.adapter;
    check(f.adapter.observe(owner) == Result::license_entitled);
    check(f.ops.reentrant_result == Result::refused);
    f.ops.reenter = nullptr;
    f.admitted();
    check(f.adapter.last_query() == LicenseQueryDisposition::platform_cache_entitled);
    check(!f.adapter.refresh_needed());
    f.ops.event->publish();
    f.locked();
    check(f.adapter.refresh_needed());
    f.ops.event_poll = true;
    check(f.adapter.begin_query(owner) == Result::started);
    check(f.adapter.observe(owner) == Result::license_locked);
    check(f.adapter.last_query() == LicenseQueryDisposition::stale_foreign_or_duplicate);
    f.locked();
    check(f.adapter.refresh_needed());
    f.ops.event_poll = false;
    f.ops.event_close = true;
    check(f.license(valid()) == Result::license_locked);
    f.locked();
    check(f.adapter.refresh_needed());
    f.ops.event_close = false;
    check(f.license(valid()) == Result::license_entitled);
    f.admitted();
    check(!f.adapter.present_offer(owner, offered));
    const auto late = f.ops.event;
    f.close();
    late->publish();
    f.locked();
    check(f.adapter.safe_to_destroy());
    f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close,
                           Call::query, Call::poll, Call::close,
                           Call::query, Call::poll, Call::close,
                           Call::query, Call::poll, Call::close, Call::unbind});
}

void cache_policies() {
    ++groups;
    for (const auto p : {PlatformCachePolicy::unresolved,
                         PlatformCachePolicy::require_independently_verified,
                         PlatformCachePolicy::permit_platform_managed}) {
        Fixture f(p);
        f.bind();
        const Result actual = f.license(valid());
        if (p == PlatformCachePolicy::permit_platform_managed) {
            check(actual == Result::license_entitled);
            f.admitted();
            check(f.adapter.last_query() == LicenseQueryDisposition::platform_cache_entitled);
        } else {
            check(actual == Result::license_locked);
            f.locked();
            check(f.adapter.last_query() == (p == PlatformCachePolicy::unresolved
                ? LicenseQueryDisposition::cache_policy_unresolved
                : LicenseQueryDisposition::cache_policy_refused));
        }
        f.close();
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close, Call::unbind});
    }
}
void bad_license_values() {
    ++groups;
    std::array<LicenseValue, 13U> values{};
    values.fill(valid());
    values[0].query_succeeded = false;
    values[1].app_active = false;
    values[2].app_trial = true;
    values[3].app_sku = foreign;
    values[4].map_key = foreign;
    values[5].record_sku = foreign;
    values[6].member = Membership::expired;
    values[7] = missing();
    values[8].member = Membership::unknown;
    values[9].member = static_cast<Membership>(255U);
    values[10].cache = Cache::unknown;
    values[11].cache = static_cast<Cache>(255U);
    values[12].origin_known = false;
    for (std::size_t i = 0U; i < values.size(); ++i) {
        Fixture f;
        f.bind();
        check(f.license(values[i]) == Result::license_locked);
        f.locked();
        if (i == 7U) {
            check(f.adapter.present_offer(owner, offered).has_value());
        } else {
            check(!f.adapter.present_offer(owner, offered));
        }
        f.close();
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close, Call::unbind});
    }
}
void known_refusals() {
    ++groups;
    {
        Fixture f;
        f.ops.bind_result = {Outcome::known_refused, 0U};
        check(f.adapter.bind(owner) == Result::refused);
        check(f.adapter.safe_to_destroy());
        f.locked();
        f.ops.trace(std::array{Call::bind});
    }
    {
        Fixture f;
        f.bind();
        f.ops.start_override = OwnerReceipt{Outcome::known_refused, 0U};
        check(f.adapter.begin_query(owner) == Result::refused);
        f.locked();
        check(f.adapter.refresh_needed());
        f.close();
        f.ops.trace(std::array{Call::bind, Call::query, Call::unbind});
    }
    {
        Fixture f;
        f.bind();
        f.ops.poll_kind = PollKind::known_failure;
        f.ops.value = std::monostate{};
        check(f.adapter.begin_query(owner) == Result::started);
        check(f.adapter.observe(owner) == Result::license_locked);
        f.locked();
        f.close();
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close, Call::unbind});
    }
}
void pending_and_unknowns() {
    ++groups;
    {
        Fixture& f = retained();
        f.ops.bind_result = {Outcome::unknown, 901U};
        check(f.adapter.bind(owner) == Result::held_unknown);
        f.hold(901U, 0U);
        f.ops.trace(std::array{Call::bind});
    }
    {
        Fixture& f = retained();
        f.ops.bind_result = {Outcome::known_ok, 0U};
        check(f.adapter.bind(owner) == Result::held_unknown);
        f.hold(0U, 0U);
    }
    for (const auto receipt : {OwnerReceipt{Outcome::unknown, 902U},
                               OwnerReceipt{Outcome::known_refused, 903U},
                               OwnerReceipt{Outcome::known_ok, 0U},
                               OwnerReceipt{Outcome::known_ok, 101U}}) {
        Fixture& f = retained();
        f.bind();
        f.ops.start_override = receipt;
        check(f.adapter.begin_query(owner) == Result::held_unknown);
        f.hold(101U, receipt.token);
        f.ops.trace(std::array{Call::bind, Call::query});
    }
    {
        Fixture& f = retained();
        f.bind();
        check(f.license(valid()) == Result::license_entitled);
        f.ops.start_override = OwnerReceipt{Outcome::known_ok, 201U};
        check(f.adapter.begin_query(owner) == Result::held_unknown);
        f.hold(101U, 201U);
    }
    for (std::size_t i = 0U; i < 5U; ++i) {
        Fixture& f = retained();
        f.bind();
        check(f.adapter.begin_query(owner) == Result::started);
        switch (i) {
        case 0U: f.ops.poll_kind = PollKind::unknown; break;
        case 1U: f.ops.poll_token = 900U; break;
        case 2U: f.ops.poll_kind = PollKind::purchase_value; break;
        case 3U: f.ops.poll_kind = PollKind::pending; break;
        default: f.ops.poll_kind = static_cast<PollKind>(255U); break;
        }
        check(f.adapter.observe(owner) == Result::held_unknown);
        f.hold(101U, 201U);
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll});
    }
    for (const auto outcome : {Outcome::unknown, Outcome::known_refused,
                               static_cast<Outcome>(255U)}) {
        Fixture& f = retained();
        f.bind();
        f.ops.close_result = outcome;
        check(f.adapter.begin_query(owner) == Result::started);
        check(f.adapter.observe(owner) == Result::held_unknown);
        f.hold(101U, 201U);
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close});
    }
    {
        Fixture& f = retained();
        f.bind();
        f.ops.unbind_result = Outcome::unknown;
        check(f.adapter.shutdown(owner) == Result::held_unknown);
        f.hold(101U, 0U);
        f.ops.trace(std::array{Call::bind, Call::unbind});
    }
    {
        Fixture& f = retained();
        f.bind();
        f.ops.poll_kind = PollKind::pending;
        f.ops.value = std::monostate{};
        check(f.adapter.begin_query(owner) == Result::started);
        for (std::size_t i = 1U; i < Adapter::pending_cap; ++i) {
            check(f.adapter.observe(owner) == Result::pending);
            f.locked();
        }
        check(f.adapter.observe(owner) == Result::held_unknown);
        f.hold(101U, 201U);
        check(f.ops.count == Adapter::pending_cap + 2U && !f.ops.bad);
        for (std::size_t i = 2U; i < f.ops.count; ++i) {
            check(f.ops.calls[i] == Call::poll);
        }
    }
    {
        Fixture f;
        f.bind();
        f.ops.poll_kind = PollKind::pending;
        f.ops.value = std::monostate{};
        check(f.adapter.begin_query(owner) == Result::started);
        check(f.adapter.observe(owner) == Result::pending);
        f.locked();
        f.ops.poll_kind = PollKind::license_value;
        f.ops.value = valid();
        check(f.adapter.observe(owner) == Result::license_entitled);
        f.admitted();
        f.close();
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::poll, Call::close, Call::unbind});
    }
}
void consent_and_ui() {
    ++groups;
    Fixture f;
    Fixture another;
    f.bind();
    another.bind();
    const auto one = f.offer();
    const auto two = another.offer();
    const std::size_t before = f.ops.count;
    check(!f.adapter.present_offer(owner, offered));
    check(f.adapter.begin_purchase(owner, two, true) == Result::refused);
    std::array<Site, 7U> wrong{};
    wrong.fill(owner);
    ++wrong[0].owner;
    ++wrong[1].session;
    ++wrong[2].package;
    ++wrong[3].window;
    ++wrong[4].ui_thread;
    wrong[5].ui = false;
    wrong[6].non_elevated = false;
    for (const Site& site : wrong) {
        check(f.adapter.begin_purchase(site, one, true) == Result::refused);
        check(f.adapter.begin_query(site) == Result::refused);
        check(f.adapter.observe(site) == Result::refused);
        check(f.adapter.shutdown(site) == Result::refused);
        check(!f.adapter.may_begin(AccessClass::premium_new_work, site));
        check(f.adapter.may_begin(AccessClass::ordinary, site));
    }
    check(f.ops.count == before);
    check(f.adapter.begin_purchase(owner, one, false) == Result::refused);
    check(f.adapter.begin_purchase(owner, one, true) == Result::refused);
    const std::array bad{OfferObservation{foreign, true, true, true},
                         OfferObservation{product, false, true, true},
                         OfferObservation{product, true, false, true},
                         OfferObservation{product, true, true, false}};
    for (const auto& value : bad) {
        check(!f.adapter.present_offer(owner, value));
    }
    const auto new_ticket = f.adapter.present_offer(owner, offered);
    check(new_ticket.has_value());
    f.ops.event->publish();
    check(f.adapter.begin_purchase(owner, *new_ticket, true) == Result::refused);
    check(f.ops.count == before);
    check(!f.adapter.present_offer(owner, offered));
    f.close();
    another.close();
}
void purchase_statuses() {
    ++groups;
    for (const auto status : {PurchaseStatus::succeeded, PurchaseStatus::already_purchased,
                              PurchaseStatus::not_purchased, PurchaseStatus::network_error,
                              PurchaseStatus::server_error}) {
        Fixture f;
        f.bind();
        const auto ticket = f.offer();
        f.ops.poll_kind = PollKind::purchase_value;
        f.ops.value = status;
        check(f.adapter.begin_purchase(owner, ticket, true) == Result::started);
        f.locked();
        check(f.adapter.begin_purchase(owner, ticket, true) == Result::busy);
        check(f.adapter.begin_query(owner) == Result::busy);
        check(f.adapter.shutdown(owner) == Result::busy);
        const auto result = f.adapter.observe(owner);
        check(result == (status == PurchaseStatus::succeeded || status == PurchaseStatus::already_purchased
                            ? Result::purchase_refresh_required : Result::purchase_not_granted));
        f.locked();
        check(f.adapter.refresh_needed());
        check(!f.adapter.present_offer(owner, offered));
        check(f.adapter.begin_purchase(owner, ticket, true) == Result::refused);
        check(f.license(valid()) == Result::license_entitled);
        f.admitted();
        f.close();
        f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close,
                               Call::purchase, Call::poll, Call::close,
                               Call::query, Call::poll, Call::close, Call::unbind});
    }
    {
        Fixture& f = retained();
        f.bind();
        auto ticket = f.offer();
        f.ops.poll_kind = PollKind::purchase_value;
        f.ops.value = PurchaseStatus::unknown;
        check(f.adapter.begin_purchase(owner, ticket, true) == Result::started);
        check(f.adapter.observe(owner) == Result::held_unknown);
        const std::size_t before = f.ops.count;
        check(f.adapter.begin_purchase(owner, ticket, true) == Result::held_unknown);
        check(f.ops.count == before);
        f.hold(101U, 202U);
    }
}

// Supplement exercises real C++ thread identity and synchronizes by join.
// The owner does not access mutable adapter state until each thread retires.
// Event cells can outlive the adapter without an outer pointer.
void foreign_thread_controls() {
    Fixture f;
    f.bind();
    const auto ticket = f.offer();
    const std::size_t before = f.ops.count;
    std::array<bool, 13U> refused{};
    std::thread wrong([&f, &ticket, &refused] {
        refused = {
            f.adapter.bind(owner) == Result::refused,
            f.adapter.begin_query(owner) == Result::refused,
            f.adapter.observe(owner) == Result::refused,
            f.adapter.shutdown(owner) == Result::refused,
            f.adapter.begin_purchase(owner, ticket, true) == Result::refused,
            !f.adapter.present_offer(owner, offered),
            !f.adapter.may_begin(AccessClass::premium_new_work, owner),
            f.adapter.may_begin(AccessClass::ordinary, owner),
            f.adapter.phase() == Phase::held_unknown,
            !f.adapter.safe_to_destroy(),
            f.adapter.refresh_needed(),
            f.adapter.retained_context() == 0U && f.adapter.retained_operation() == 0U,
            f.adapter.last_query() == LicenseQueryDisposition::stale_foreign_or_duplicate
        };
    });
    wrong.join();
    for (const bool control : refused) {
        check(control);
    }
    check(f.ops.count == before && !f.ops.bad);
    check(f.adapter.begin_purchase(owner, ticket, false) == Result::refused);
    check(f.adapter.begin_purchase(owner, ticket, true) == Result::refused);
    check(f.adapter.present_offer(owner, offered).has_value());
    check(f.license(valid()) == Result::license_entitled);
    f.admitted();

    const auto signal = f.ops.event;
    std::thread changed([signal] { signal->publish(); });
    changed.join();
    check(signal->dirty());
    f.locked();
    check(f.adapter.refresh_needed());
    check(f.license(valid()) == Result::license_entitled);
    f.admitted();

    f.close();
    std::thread late([signal] { signal->publish(); });
    late.join();
    check(signal->dirty());
    f.locked();
    check(f.adapter.safe_to_destroy());
    f.ops.trace(std::array{Call::bind, Call::query, Call::poll, Call::close,
                           Call::query, Call::poll, Call::close,
                           Call::query, Call::poll, Call::close, Call::unbind});
}
}  // namespace

int main() {
    static_assert(!std::is_copy_constructible_v<Adapter>);
    static_assert(!std::is_move_constructible_v<Adapter>);
    try {
        fixed_boundary();
        normal_and_events();
        cache_policies();
        bad_license_values();
        known_refusals();
        pending_and_unknowns();
        consent_and_ui();
        purchase_statuses();
        check(groups == 8U);
        check(unknown_count == 18U);
        if (checks != 1734U) {
            return EXIT_FAILURE;
        }
        const std::size_t baseline_checks = checks;
        foreign_thread_controls();
        if (checks - baseline_checks != 88U) {
            return EXIT_FAILURE;
        }
        std::cout << "FLITZ_STORE_ENTITLEMENT_ADAPTER_R0_PURE groups=" << groups
                  << " checks=" << baseline_checks << " retained_fake=" << unknown_count
                  << " actualStore=NO native=NO payment=NO release=HOLD\n";
        std::cout << "FLITZ_STORE_ENTITLEMENT_ADAPTER_R0A_THREAD_SUPPLEMENT checks="
                  << checks - baseline_checks
                  << " threads=3 wrongThread=13 lateEvent=1 actualStore=NO payment=NO\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        return EXIT_FAILURE;
    }
}

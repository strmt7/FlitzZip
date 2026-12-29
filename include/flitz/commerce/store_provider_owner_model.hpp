#pragma once

// Original portable mock-only Store provider owner state. It never calls a
// provider, creates an OS subscription or performs any actual purchase. A
// future external parent must prove the current packaged context, exact
// operation/event identities, terminal callback drain and one-time owner
// retirement before reporting these typed transitions. It must retain the
// outer owner through uncertainty; a destructor is not evidence of retirement.

#include "store_entitlement_gate.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>
#include <utility>

namespace flitz::commerce {

class ProviderFixedId final {
  public:
    [[nodiscard]] static std::optional<ProviderFixedId> copy(std::u16string_view value) noexcept {
        if (value.empty() || value.size() > 256) {
            return std::nullopt;
        }
        ProviderFixedId result;
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (value[i] <= u' ' || value[i] == 0x7f) {
                return std::nullopt;
            }
            result.text_[i] = value[i];
        }
        result.length_ = value.size();
        return result;
    }

    [[nodiscard]] std::u16string_view view() const noexcept {
        return {text_.data(), length_};
    }

  private:
    std::array<char16_t, 256> text_{};
    std::size_t length_{};
};

// Closed synthetic projection of a successful OS license query. There is no
// caller-selected origin, freshness, local expiry, online bit, account token,
// purchase status or app-side cached unlock.
struct ProviderSnapshot final {
    bool app_active{};
    bool app_trial{};
    bool exact_durable_map_present{};
    std::optional<ProviderFixedId> app_sku;
    std::optional<ProviderFixedId> map_key;
    std::optional<ProviderFixedId> durable_sku;
};

enum class QueryAcquisition : std::uint8_t { owned, known_no_operation, unknown };
enum class QueryTerminal : std::uint8_t { success, error, cancelled };
enum class OwnerRetirement : std::uint8_t { known_closed_and_drained, unknown };

enum class PurchaseNotice : std::uint8_t { succeeded, already_purchased, not_purchased, network_error, server_error };

enum class SettleState : std::uint8_t { refused, stale, consumed };

struct ProviderSettle final {
    SettleState state{SettleState::refused};
    LicenseQueryDisposition disposition{LicenseQueryDisposition::stale_foreign_or_duplicate};
};

struct ProviderStateView final {
    bool context{};
    bool context_retiring{};
    bool event_retirement_attempted{};
    bool event_retirement_known{};
    bool context_retirement_attempted{};
    bool query_reserved{};
    bool purchase_reserved{};
    bool acquire_unknown{};
    bool terminal_seen{};
    bool retirement_attempted{};
    bool retirement_known{};
    bool invalidation_pending{};
    bool refresh_requested{};
    bool sticky_unknown{};
    bool shutting_down{};
};

class StoreProviderOwnerModel final {
  private:
    struct QueryRecord final {
        std::uint64_t serial{};
        std::uint64_t context{};
        std::optional<StoreEntitlementGate::QueryTicket> ticket;
        bool acquisition_recorded{};
        bool acquire_unknown{true};
        bool acquired{};
        bool terminal_seen{};
        bool retirement_attempted{};
        bool retirement_known{};
        bool stale{};
        QueryTerminal terminal{QueryTerminal::error};
        ProviderSnapshot snapshot;
    };

    struct PurchaseRecord final {
        std::uint64_t serial{};
        std::uint64_t context{};
        bool retirement_attempted{};
    };

    struct State final {
        std::mutex lock;
        const std::thread::id owner{std::this_thread::get_id()};
        StoreEntitlementGate gate;
        std::uint64_t context_serial{};
        std::uint64_t query_serial{};
        std::uint64_t purchase_serial{};
        std::optional<QueryRecord> pending;
        std::optional<PurchaseRecord> purchase;
        bool active_context{};
        bool context_retiring{};
        bool event_retirement_attempted{};
        bool event_retirement_known{};
        bool context_retirement_attempted{};
        bool invalidation_pending{};
        bool refresh_requested{};
        bool sticky_unknown{};
        bool shutting_down{};
        std::atomic<bool> owner_gone{false};
    };

  public:
    class EventToken final {
        friend class StoreProviderOwnerModel;
        EventToken(std::shared_ptr<State> state, std::uint64_t serial) noexcept
            : state_(std::move(state)), serial_(serial) {}
        std::shared_ptr<State> state_;
        std::uint64_t serial_{};
    };

    class QueryToken final {
        friend class StoreProviderOwnerModel;
        QueryToken(std::shared_ptr<State> state, std::uint64_t serial, std::uint64_t context) noexcept
            : state_(std::move(state)), serial_(serial), context_(context) {}
        std::shared_ptr<State> state_;
        std::uint64_t serial_{};
        std::uint64_t context_{};
    };

    class PurchaseToken final {
        friend class StoreProviderOwnerModel;
        PurchaseToken(std::shared_ptr<State> state, std::uint64_t serial, std::uint64_t context) noexcept
            : state_(std::move(state)), serial_(serial), context_(context) {}
        std::shared_ptr<State> state_;
        std::uint64_t serial_{};
        std::uint64_t context_{};
    };

    StoreProviderOwnerModel() : state_(std::make_shared<State>()) {}
    StoreProviderOwnerModel(const StoreProviderOwnerModel&) = delete;
    StoreProviderOwnerModel& operator=(const StoreProviderOwnerModel&) = delete;
    StoreProviderOwnerModel(StoreProviderOwnerModel&&) = delete;
    StoreProviderOwnerModel& operator=(StoreProviderOwnerModel&&) = delete;

    ~StoreProviderOwnerModel() noexcept {
        // Mark only the portable owner wrapper absent; tokens keep the
        // gate state alive. No external close/cancel/drain is undertaken.
        // An actual parent may destroy its outer owner only after its own
        // complete resource retirement and can_release() evidence.
        state_->owner_gone.store(true, std::memory_order_release);
    }

    // Only the future independently admitted context owner may publish the
    // exact current app and durable add-on IDs and its synthetic event token.
    // These are not Store catalogue discovery or an actual subscription.
    [[nodiscard]] std::optional<EventToken> activate_context(std::u16string_view app, std::u16string_view add_on,
                                                             PlatformCachePolicy policy) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || s.active_context || s.pending || s.purchase || s.sticky_unknown || s.shutting_down) {
            return std::nullopt;
        }
        if (!advance(s.context_serial)) {
            trip_unknown(s);
            return std::nullopt;
        }
        if (!s.gate.configure(app, add_on, policy)) {
            return std::nullopt;
        }
        s.active_context = true;
        s.context_retiring = false;
        s.event_retirement_attempted = false;
        s.event_retirement_known = false;
        s.context_retirement_attempted = false;
        s.refresh_requested = true;
        return EventToken{state_, s.context_serial};
    }

    // Callback path. It may run on another thread, but never touches the
    // gate or invokes the provider/UI. The same lock linearizes the dirty
    // latch with owner-side premium admission. Multiple notices coalesce.
    [[nodiscard]] static bool notice_license_change(const EventToken& token) {
        if (!token.state_) {
            return false;
        }
        State& s = *token.state_;
        std::lock_guard guard(s.lock);
        if (s.owner_gone.load(std::memory_order_acquire) || s.shutting_down || s.sticky_unknown || s.context_retiring ||
            !s.active_context || token.serial_ != s.context_serial) {
            return false;
        }
        s.invalidation_pending = true;
        s.refresh_requested = true;
        return true;
    }

    // Owner launch/resume/explicit requery or separately selected monotonic
    // cadence; never a license expiry or network-freshness assertion.
    [[nodiscard]] bool request_refresh(const EventToken& token) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || s.shutting_down || s.sticky_unknown || s.context_retiring) {
            return false;
        }
        s.invalidation_pending = true;
        s.refresh_requested = true;
        apply_dirty(s);
        return true;
    }

    // Separate synthetic UI-notification correlation only. The real
    // external purchase owner/HWND/UI thread and explicit user approval
    // are not assessed by this enum. Reserving performs no Store action.
    [[nodiscard]] std::optional<PurchaseToken> reserve_purchase_notice(const EventToken& token, bool ui_owner_known) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || !ui_owner_known || s.pending || s.purchase || s.shutting_down ||
            s.sticky_unknown || s.context_retiring) {
            return std::nullopt;
        }
        if (!advance(s.purchase_serial)) {
            trip_unknown(s);
            apply_dirty(s);
            return std::nullopt;
        }
        s.invalidation_pending = true;
        apply_dirty(s);
        s.purchase.emplace(PurchaseRecord{s.purchase_serial, s.context_serial});
        return PurchaseToken{state_, s.purchase_serial, s.context_serial};
    }

    // Only the exact current separate notice token, externally known
    // terminal/drained, can change the pending refresh. A stale/foreign or
    // duplicate notice never touches the current gate. Purchase completion
    // is never a license observation and cannot unlock premium work.
    [[nodiscard]] bool purchase_notice(const PurchaseToken& token, PurchaseNotice status, OwnerRetirement retirement) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || s.purchase->retirement_attempted) {
            return false;
        }
        s.purchase->retirement_attempted = true;
        s.invalidation_pending = true;
        apply_dirty(s);
        if (retirement != OwnerRetirement::known_closed_and_drained) {
            trip_unknown(s);
            apply_dirty(s);
            return false;
        }
        switch (status) {
        case PurchaseNotice::succeeded:
        case PurchaseNotice::already_purchased:
            if (!s.shutting_down && !s.sticky_unknown && !s.context_retiring) {
                s.refresh_requested = true;
            }
            break;
        case PurchaseNotice::not_purchased:
        case PurchaseNotice::network_error:
        case PurchaseNotice::server_error:
            break;
        default:
            trip_unknown(s);
            apply_dirty(s);
            return false;
        }
        s.purchase.reset();
        return !s.sticky_unknown;
    }

    // Exact one pending owner slot is reserved before any external query
    // acquisition. No Store call occurs under this lock or in the model.
    [[nodiscard]] std::optional<QueryToken> reserve_query(const EventToken& token) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token)) {
            return std::nullopt;
        }
        apply_dirty(s);
        if (s.pending || s.purchase || s.sticky_unknown || s.shutting_down || s.context_retiring ||
            !s.refresh_requested) {
            return std::nullopt;
        }
        if (!advance(s.query_serial)) {
            trip_unknown(s);
            apply_dirty(s);
            return std::nullopt;
        }
        s.pending.emplace();
        QueryRecord& q = *s.pending;
        q.serial = s.query_serial;
        q.context = s.context_serial;
        q.ticket = s.gate.begin_query();
        if (!q.ticket) {
            s.pending.reset();
            s.refresh_requested = false;
            return std::nullopt;
        }
        s.refresh_requested = false;
        return QueryToken{state_, q.serial, q.context};
    }

    // An immediate callback can be retained before the start call returns;
    // no consume is possible until acquisition and terminal drain are known.
    [[nodiscard]] bool record_acquisition(const QueryToken& token, QueryAcquisition acquisition) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || s.pending->acquisition_recorded) {
            return false;
        }
        QueryRecord& q = *s.pending;
        q.acquisition_recorded = true;
        switch (acquisition) {
        case QueryAcquisition::owned:
            q.acquired = true;
            q.acquire_unknown = false;
            return true;
        case QueryAcquisition::known_no_operation:
            if (q.terminal_seen || s.sticky_unknown) {
                trip_unknown(s);
                apply_dirty(s);
                return false;
            }
            q.acquire_unknown = false;
            s.gate.invalidate();
            s.pending.reset();
            return true;
        case QueryAcquisition::unknown:
            break;
        }
        trip_unknown(s);
        apply_dirty(s);
        return false;
    }

    [[nodiscard]] static bool callback_terminal(const QueryToken& token, QueryTerminal state, ProviderSnapshot value) {
        if (!token.state_) {
            return false;
        }
        State& s = *token.state_;
        std::lock_guard guard(s.lock);
        if (s.owner_gone.load(std::memory_order_acquire) || !matches(s, token)) {
            return false;
        }
        QueryRecord& q = *s.pending;
        if (q.terminal_seen || q.retirement_attempted || s.sticky_unknown) {
            trip_unknown(s);
            return false;
        }
        switch (state) {
        case QueryTerminal::success:
        case QueryTerminal::error:
        case QueryTerminal::cancelled:
            q.terminal = state;
            q.snapshot = value;  // fixed-size copied IDs, not borrowed views
            q.terminal_seen = true;
            return true;
        }
        trip_unknown(s);
        return false;
    }

    // Timeout/cancel never fabricates terminal or drained evidence. The
    // operation remains reserved, locked/stale and must retire explicitly.
    [[nodiscard]] bool invalidate_pending(const QueryToken& token) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token)) {
            return false;
        }
        s.invalidation_pending = true;
        apply_dirty(s);
        return true;
    }

    // Actual caller proof must cover operation owner, exactly one terminal
    // result and all callbacks drained; no cancel/revoke-as-close shortcut.
    [[nodiscard]] bool record_retirement(const QueryToken& token, OwnerRetirement retirement) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || s.pending->retirement_attempted) {
            return false;
        }
        QueryRecord& q = *s.pending;
        q.retirement_attempted = true;
        if (retirement != OwnerRetirement::known_closed_and_drained || q.acquire_unknown || !q.acquired ||
            !q.terminal_seen) {
            trip_unknown(s);
            apply_dirty(s);
            return false;
        }
        q.retirement_known = true;
        // A prior protocol/lifetime uncertainty remains permanent HOLD.
        return !s.sticky_unknown;
    }

    [[nodiscard]] ProviderSettle settle(const QueryToken& token) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token)) {
            return {};
        }
        apply_dirty(s);
        QueryRecord& q = *s.pending;
        if (s.sticky_unknown || !q.retirement_known || !q.terminal_seen || !q.ticket || q.acquire_unknown ||
            !q.acquired) {
            return {};
        }
        if (q.stale || s.shutting_down || s.context_retiring || !s.active_context) {
            s.pending.reset();
            return {SettleState::stale, LicenseQueryDisposition::stale_foreign_or_duplicate};
        }
        const ProviderSnapshot& v = q.snapshot;
        const bool succeeded = q.terminal == QueryTerminal::success;
        const StoreLicenseObservation observation{succeeded,
                                                  v.app_active,
                                                  v.app_trial,
                                                  view(v.app_sku),
                                                  v.exact_durable_map_present ? view(v.map_key) : std::u16string_view{},
                                                  v.exact_durable_map_present ? view(v.durable_sku)
                                                                              : std::u16string_view{},
                                                  LicenseObservationOrigin::store_license_query,
                                                  LicenseObservationFreshness::platform_cache_possible};
        const LicenseQueryResult result = s.gate.complete_query_evidence(*q.ticket, observation);
        s.pending.reset();
        return {result.consumed ? SettleState::consumed : SettleState::stale, result.disposition};
    }

    // Linearization point for initiating new work. Ordinary use is never
    // gated, including while invalidation/owner retirement is pending.
    [[nodiscard]] bool may_begin(AccessClass access) {
        if (access == AccessClass::ordinary) {
            return true;
        }
        if (access != AccessClass::premium_new_work) {
            return false;
        }
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s)) {
            return false;
        }
        apply_dirty(s);
        return s.active_context && !s.pending && !s.purchase && !s.sticky_unknown && !s.shutting_down &&
               !s.context_retiring && !s.refresh_requested && s.gate.may_begin(AccessClass::premium_new_work);
    }

    // The independently owned event subscription may retire even while
    // another query/purchase owner is uncertain. This first locks initiation
    // and invalidates a live query; it never infers context-owner release.
    [[nodiscard]] bool retire_event(const EventToken& token, OwnerRetirement retirement) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || s.event_retirement_attempted) {
            return false;
        }
        s.context_retiring = true;
        s.event_retirement_attempted = true;
        s.refresh_requested = false;
        s.invalidation_pending = true;
        apply_dirty(s);
        if (retirement != OwnerRetirement::known_closed_and_drained) {
            trip_unknown(s);
            apply_dirty(s);
            return false;
        }
        s.event_retirement_known = true;
        return true;
    }

    // Only after event drain and all query/purchase owners are known
    // retired may the parent claim one separate context owner retirement.
    // Unknown or repeated close never permits a new context or release.
    [[nodiscard]] bool retire_context(const EventToken& token, OwnerRetirement retirement) {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || !matches(s, token) || !s.context_retiring || !s.event_retirement_known || s.pending ||
            s.purchase || s.context_retirement_attempted || s.sticky_unknown) {
            return false;
        }
        s.context_retirement_attempted = true;
        s.gate.invalidate();
        if (retirement != OwnerRetirement::known_closed_and_drained) {
            trip_unknown(s);
            apply_dirty(s);
            return false;
        }
        s.active_context = false;
        s.refresh_requested = false;
        s.invalidation_pending = false;
        return true;
    }

    [[nodiscard]] bool begin_shutdown() {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        if (!owner(s) || s.shutting_down) {
            return false;
        }
        s.shutting_down = true;
        s.refresh_requested = false;
        s.invalidation_pending = true;
        apply_dirty(s);
        return true;
    }

    [[nodiscard]] bool can_release() const {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        return owner(s) && s.shutting_down && !s.active_context && !s.pending && !s.purchase && !s.sticky_unknown;
    }

    [[nodiscard]] ProviderStateView state() const {
        State& s = *state_;
        std::lock_guard guard(s.lock);
        const QueryRecord* q = s.pending ? &*s.pending : nullptr;
        return {s.active_context,
                s.context_retiring,
                s.event_retirement_attempted,
                s.event_retirement_known,
                s.context_retirement_attempted,
                q != nullptr,
                s.purchase.has_value(),
                q && q->acquire_unknown,
                q && q->terminal_seen,
                q && q->retirement_attempted,
                q && q->retirement_known,
                s.invalidation_pending,
                s.refresh_requested,
                s.sticky_unknown,
                s.shutting_down};
    }

  private:
    [[nodiscard]] static bool owner(const State& s) noexcept {
        return !s.owner_gone.load(std::memory_order_acquire) && s.owner == std::this_thread::get_id();
    }

    [[nodiscard]] bool matches(const State& s, const EventToken& token) const noexcept {
        return token.state_.get() == state_.get() && s.active_context && token.serial_ == s.context_serial;
    }

    [[nodiscard]] static bool matches(const State& s, const QueryToken& token) noexcept {
        return token.state_.get() == &s && s.pending && token.serial_ == s.pending->serial &&
               token.context_ == s.pending->context;
    }

    [[nodiscard]] static bool matches(const State& s, const PurchaseToken& token) noexcept {
        return token.state_.get() == &s && s.purchase && token.serial_ == s.purchase->serial &&
               token.context_ == s.purchase->context;
    }

    [[nodiscard]] static bool advance(std::uint64_t& serial) noexcept {
        if (serial == std::numeric_limits<std::uint64_t>::max()) {
            return false;
        }
        ++serial;
        return true;
    }

    static void trip_unknown(State& s) noexcept {
        s.sticky_unknown = true;
        s.refresh_requested = false;
        s.invalidation_pending = true;
    }

    static void apply_dirty(State& s) noexcept {
        if (!s.invalidation_pending) {
            return;
        }
        s.gate.invalidate();
        if (s.pending) {
            s.pending->stale = true;
        }
        s.invalidation_pending = false;
    }

    [[nodiscard]] static std::u16string_view view(const std::optional<ProviderFixedId>& value) noexcept {
        return value ? value->view() : std::u16string_view{};
    }

    std::shared_ptr<State> state_;
};

}  // namespace flitz::commerce

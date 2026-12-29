#pragma once

#include "store_entitlement_gate.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <thread>
#include <variant>

namespace flitz::commerce::adapter_r0 {

// Original portable relation only. A future native provider must separately
// authenticate these logical identities, the current user/package, the HWND
// and actual Store results. Nothing here opens a StoreContext or a purchase UI.
// A native provider must separately validate real catalogue SKU format and
// UTF-16 well-formedness before making an opaque fixed ID. Fixture spellings
// neither establish Store syntax nor authorize a guessed narrower format.
class Id final {
  public:
    static constexpr std::size_t capacity = 256U;
    [[nodiscard]] static std::optional<Id> make(std::u16string_view text) noexcept {
        if (text.empty() || text.size() > capacity) {
            return std::nullopt;
        }
        Id result;
        for (const char16_t ch : text) {
            if (ch <= u' ' || ch == 0x7f) {
                return std::nullopt;
            }
            result.data_[result.size_++] = ch;
        }
        return result;
    }
    [[nodiscard]] std::u16string_view view() const noexcept {
        return {data_.data(), size_};
    }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0U; }
    friend bool operator==(const Id& a, const Id& b) noexcept {
        return a.view() == b.view();
    }

  private:
    std::array<char16_t, capacity> data_{};
    std::size_t size_{};
};

struct Site final {
    std::uint64_t owner{};
    std::uint64_t session{};
    std::uint64_t package{};
    std::uint64_t window{};
    std::uint64_t ui_thread{};
    bool ui{};
    bool non_elevated{};
    friend bool operator==(const Site&, const Site&) noexcept = default;
    [[nodiscard]] bool valid() const noexcept {
        return owner != 0U && session != 0U && package != 0U && window != 0U &&
               ui_thread != 0U && ui && non_elevated;
    }
};

struct Catalogue final {
    Id app_sku;
    Id product;
    Id add_on_sku;
    PlatformCachePolicy policy{PlatformCachePolicy::unresolved};

    [[nodiscard]] bool valid() const noexcept {
        return !app_sku.empty() && !product.empty() && !add_on_sku.empty() &&
               !(app_sku == product) && !(app_sku == add_on_sku) &&
               !(product == add_on_sku);
    }
};

// The provider may retain this cell after revocation. It contains no adapter,
// window, gate, context, callback pointer or reference. Arbitrarily late
// asynchronous events therefore cannot dereference a retired adapter.
class EventCell final {
  public:
    void publish() noexcept { dirty_.store(true, std::memory_order_seq_cst); }
    [[nodiscard]] bool dirty() const noexcept {
        return dirty_.load(std::memory_order_seq_cst);
    }

  private:
    friend class Adapter;
    [[nodiscard]] bool take() noexcept {
        return dirty_.exchange(false, std::memory_order_seq_cst);
    }
    std::atomic<bool> dirty_{false};
};

enum class Outcome : std::uint8_t { known_ok, known_refused, unknown };
struct OwnerReceipt final {
    Outcome outcome{Outcome::unknown};
    std::uint64_t token{};
};

enum class Operation : std::uint8_t { license, purchase };
enum class Membership : std::uint8_t { missing, durable, expired, unknown };
enum class Cache : std::uint8_t { possible, unknown };

// Fixed owned values, never borrowed views across the provider boundary.
struct LicenseValue final {
    bool query_succeeded{};
    bool app_active{};
    bool app_trial{};
    bool origin_known{};
    Id app_sku;
    Id map_key;
    Id record_sku;
    Membership member{Membership::unknown};
    Cache cache{Cache::unknown};
};

enum class PurchaseStatus : std::uint8_t {
    succeeded = 0U, already_purchased = 1U, not_purchased = 2U,
    network_error = 3U, server_error = 4U, unknown = 255U
};

enum class PollKind : std::uint8_t {
    pending, license_value, purchase_value, known_failure, unknown
};
using Value = std::variant<std::monostate, LicenseValue, PurchaseStatus>;
struct PollReceipt final {
    std::uint64_t operation{};
    PollKind kind{PollKind::unknown};
    Value value;
};

// Every external result is a synthetic receipt, not a real Store assertion.
// Adapter retains each raw result before deciding what it authorizes.
class Transport {
  public:
    virtual ~Transport() = default;
    virtual OwnerReceipt bind(const Site&, std::shared_ptr<EventCell>) noexcept = 0;
    virtual OwnerReceipt start(std::uint64_t context, Operation kind,
                               const Id& product) noexcept = 0;
    virtual PollReceipt poll(std::uint64_t context, std::uint64_t operation) noexcept = 0;
    virtual Outcome close_operation(std::uint64_t context, std::uint64_t operation) noexcept = 0;
    virtual Outcome unbind(std::uint64_t context) noexcept = 0;
};

struct OfferObservation final {
    Id product;
    bool catalogue_known{};
    bool durable_kind{};
    bool shown_price_and_terms{};
};

enum class Phase : std::uint8_t {
    unbound, idle, querying, purchasing, held_unknown, closed
};
enum class Result : std::uint8_t {
    refused, busy, bound, started, pending, license_entitled, license_locked,
    purchase_refresh_required, purchase_not_granted, held_unknown, closed
};

class Adapter final {
  public:
    class OfferTicket final {
        friend class Adapter;
        OfferTicket(const Adapter* owner, std::uint64_t serial,
                    const std::shared_ptr<EventCell>& cell) noexcept
            : owner_(owner), serial_(serial), cell_(cell) {}
        const Adapter* owner_;
        std::uint64_t serial_;
        std::weak_ptr<EventCell> cell_;
    };

    static constexpr std::size_t pending_cap = 32U;

    // Transport must outlive the adapter. If safe_to_destroy is false the
    // external owner must retain the adapter and transport; destruction is
    // never a substitute for provider retirement. No destructor calls Ops.
    Adapter(Transport& transport, Site site, Catalogue catalogue) noexcept
        : transport_(transport), site_(site), catalogue_(catalogue),
          actual_thread_(std::this_thread::get_id()) {
        if (!site_.valid() || !catalogue_.valid()) {
            return;
        }
        try {
            configured_ = gate_.configure(catalogue_.app_sku.view(),
                                         catalogue_.add_on_sku.view(), catalogue_.policy);
        } catch (...) {
            // No provider object exists yet. The gate remains locked.
            configured_ = false;
        }
    }

    Adapter(const Adapter&) = delete;
    Adapter& operator=(const Adapter&) = delete;
    Adapter(Adapter&&) = delete;
    Adapter& operator=(Adapter&&) = delete;
    ~Adapter() = default;

    [[nodiscard]] bool may_begin(AccessClass access, const Site& where) const noexcept {
        if (access == AccessClass::ordinary) {
            return true;
        }
        if (access != AccessClass::premium_new_work || !on_owner(where)) {
            return false;
        }
        // Dirty is checked at the admission point; an operation already
        // admitted owns its safe completion independently of this gate.
        return phase_ == Phase::idle && !external_ && cell_ && !cell_->dirty() &&
               !refresh_needed_ && gate_.may_begin(access);
    }

    [[nodiscard]] Result bind(const Site& where) noexcept {
        if (!on_owner(where) || !configured_ || external_) {
            return Result::refused;
        }
        if (phase_ != Phase::unbound) {
            return blocked();
        }
        try {
            cell_ = std::make_shared<EventCell>();
        } catch (...) {
            phase_ = Phase::closed;
            return Result::refused;
        }
        external_ = true;
        raw_bind_ = transport_.bind(site_, cell_);
        context_ = raw_bind_.token;  // retain first, then inspect
        external_ = false;
        if (raw_bind_.outcome == Outcome::known_refused && context_ == 0U) {
            cell_.reset();
            phase_ = Phase::closed;
            return Result::refused;
        }
        if (raw_bind_.outcome != Outcome::known_ok || context_ == 0U) {
            return hold();
        }
        phase_ = Phase::idle;
        refresh_needed_ = true;
        sync_event();
        return Result::bound;
    }

    [[nodiscard]] Result begin_query(const Site& where) noexcept {
        if (!on_owner(where) || external_) {
            return Result::refused;
        }
        sync_event();
        if (phase_ != Phase::idle) {
            return blocked();
        }
        invalidate_offer();
        refresh_needed_ = true;
        offer_allowed_ = false;
        gate_ticket_ = gate_.begin_query();
        if (!gate_ticket_) {
            return Result::refused;
        }
        return begin(Operation::license, Id{});
    }

    // An approved bounded catalogue observation and visible terms are not
    // a purchase request. A private serial ticket is created only after a
    // known missing-membership query for the correct base app.
    [[nodiscard]] std::optional<OfferTicket> present_offer(const Site& where,
                                                            const OfferObservation& offer) noexcept {
        if (!on_owner(where) || external_) {
            return std::nullopt;
        }
        sync_event();
        if (phase_ != Phase::idle || refresh_needed_ || !offer_allowed_ ||
            offer_live_ || !offer.catalogue_known || !offer.durable_kind ||
            !offer.shown_price_and_terms || !(offer.product == catalogue_.product) ||
            offer_serial_ == std::numeric_limits<std::uint64_t>::max()) {
            return std::nullopt;
        }
        ++offer_serial_;
        offer_live_ = true;
        return OfferTicket{this, offer_serial_, cell_};
    }

    // Explicit consent is an invented UI-relation input here, not a real
    // customer action. Wrong/foreign/replayed tickets cannot initiate Ops.
    [[nodiscard]] Result begin_purchase(const Site& where, OfferTicket consent,
                                        bool user_confirmed) noexcept {
        if (!on_owner(where) || external_) {
            return Result::refused;
        }
        sync_event();
        if (phase_ != Phase::idle) {
            return blocked();
        }
        if (!offer_live_ || consent.owner_ != this || consent.serial_ != offer_serial_ ||
            consent.cell_.lock() != cell_ || refresh_needed_ || !offer_allowed_) {
            return Result::refused;
        }
        invalidate_offer();
        if (!user_confirmed) {
            return Result::refused;
        }
        gate_.invalidate();
        offer_allowed_ = false;
        refresh_needed_ = true;
        // Sample the event cell at explicit consent admission. A later
        // event happens after this admission and still cannot grant premium.
        if (cell_->dirty()) {
            sync_event();
            return Result::refused;
        }
        return begin(Operation::purchase, catalogue_.product);
    }

    [[nodiscard]] Result observe(const Site& where) noexcept {
        if (!on_owner(where) || external_) {
            return Result::refused;
        }
        sync_event();
        if (phase_ != Phase::querying && phase_ != Phase::purchasing) {
            return blocked();
        }
        external_ = true;
        raw_poll_ = transport_.poll(context_, operation_);
        external_ = false;
        sync_event();
        if (raw_poll_.operation != operation_) {
            return hold();
        }
        if (raw_poll_.kind == PollKind::pending) {
            if (!std::holds_alternative<std::monostate>(raw_poll_.value)) {
                return hold();
            }
            ++pending_;
            if (pending_ >= pending_cap) {
                return hold();
            }
            return Result::pending;
        }
        if (!terminal_shape()) {
            return hold();
        }
        // Terminal observation is not permission. Raw result remains owned
        // until a separate exact operation retirement is known.
        external_ = true;
        raw_close_ = transport_.close_operation(context_, operation_);
        external_ = false;
        if (raw_close_ != Outcome::known_ok) {
            return hold();
        }
        sync_event();
        const Operation kind = kind_;
        const PollReceipt completed = raw_poll_;
        operation_ = 0U;
        phase_ = Phase::idle;
        pending_ = 0U;
        if (kind == Operation::license) {
            return finish_query(completed);
        }
        gate_ticket_.reset();
        gate_.invalidate();
        offer_allowed_ = false;
        refresh_needed_ = true;
        if (completed.kind == PollKind::purchase_value) {
            const PurchaseStatus status = std::get<PurchaseStatus>(completed.value);
            if (status == PurchaseStatus::succeeded || status == PurchaseStatus::already_purchased) {
                return Result::purchase_refresh_required;
            }
        }
        return Result::purchase_not_granted;
    }

    // Only a known idle context can retire. Late event cells belong to
    // their providers and contain no reference to this adapter.
    [[nodiscard]] Result shutdown(const Site& where) noexcept {
        if (!on_owner(where) || external_) {
            return Result::refused;
        }
        if (phase_ == Phase::unbound) {
            gate_.invalidate();
            phase_ = Phase::closed;
            return Result::closed;
        }
        sync_event();
        if (phase_ != Phase::idle) {
            return blocked();
        }
        gate_.invalidate();
        invalidate_offer();
        offer_allowed_ = false;
        refresh_needed_ = true;
        external_ = true;
        raw_unbind_ = transport_.unbind(context_);
        external_ = false;
        if (raw_unbind_ != Outcome::known_ok) {
            return hold();
        }
        context_ = 0U;
        cell_.reset();
        phase_ = Phase::closed;
        return Result::closed;
    }

    [[nodiscard]] Phase phase() const noexcept {
        return thread_matches() ? phase_ : Phase::held_unknown;
    }
    [[nodiscard]] bool safe_to_destroy() const noexcept {
        return thread_matches() && !external_ &&
               (phase_ == Phase::unbound || phase_ == Phase::closed);
    }
    [[nodiscard]] bool refresh_needed() const noexcept {
        return !thread_matches() || refresh_needed_ || (cell_ && cell_->dirty());
    }
    [[nodiscard]] std::uint64_t retained_context() const noexcept {
        return thread_matches() ? context_ : 0U;
    }
    [[nodiscard]] std::uint64_t retained_operation() const noexcept {
        return thread_matches() ? operation_ : 0U;
    }
    [[nodiscard]] LicenseQueryDisposition last_query() const noexcept {
        return thread_matches() ? last_query_ : LicenseQueryDisposition::stale_foreign_or_duplicate;
    }

  private:
    [[nodiscard]] bool thread_matches() const noexcept {
        return std::this_thread::get_id() == actual_thread_;
    }
    [[nodiscard]] bool on_owner(const Site& where) const noexcept {
        return thread_matches() && where == site_ && site_.valid();
    }
    [[nodiscard]] Result blocked() const noexcept {
        if (phase_ == Phase::held_unknown) {
            return Result::held_unknown;
        }
        if (phase_ == Phase::querying || phase_ == Phase::purchasing) {
            return Result::busy;
        }
        return Result::refused;
    }
    void invalidate_offer() noexcept { offer_live_ = false; }

    void sync_event() noexcept {
        if (cell_ && cell_->take()) {
            gate_.invalidate();
            invalidate_offer();
            offer_allowed_ = false;
            refresh_needed_ = true;
            if (phase_ == Phase::querying) {
                stale_query_ = true;
            }
        }
    }

    [[nodiscard]] Result hold() noexcept {
        gate_.invalidate();
        invalidate_offer();
        offer_allowed_ = false;
        refresh_needed_ = true;
        phase_ = Phase::held_unknown;
        // Never explicitly retire, repeat or start a successor on unknown.
        // Raw context, operation, receipts, pending ticket and event cell stay.
        return Result::held_unknown;
    }

    [[nodiscard]] Result begin(Operation kind, const Id& product) noexcept {
        kind_ = kind;
        phase_ = kind == Operation::license ? Phase::querying : Phase::purchasing;
        stale_query_ = false;
        pending_ = 0U;
        raw_poll_ = PollReceipt{};
        raw_close_ = Outcome::unknown;
        external_ = true;
        raw_start_ = transport_.start(context_, kind, product);
        operation_ = raw_start_.token;  // retain even contradictory/unknown token
        external_ = false;
        if (raw_start_.outcome == Outcome::known_refused && operation_ == 0U) {
            gate_.invalidate();
            gate_ticket_.reset();
            phase_ = Phase::idle;
            return Result::refused;
        }
        if (raw_start_.outcome != Outcome::known_ok || operation_ == 0U ||
            operation_ == context_ || operation_ <= last_operation_) {
            return hold();
        }
        last_operation_ = operation_;
        sync_event();
        return Result::started;
    }

    [[nodiscard]] static bool known_purchase(PurchaseStatus status) noexcept {
        switch (status) {
        case PurchaseStatus::succeeded:
        case PurchaseStatus::already_purchased:
        case PurchaseStatus::not_purchased:
        case PurchaseStatus::network_error:
        case PurchaseStatus::server_error:
            return true;
        default:
            return false;
        }
    }

    [[nodiscard]] bool terminal_shape() const noexcept {
        if (raw_poll_.kind == PollKind::known_failure) {
            return std::holds_alternative<std::monostate>(raw_poll_.value);
        }
        if (kind_ == Operation::license) {
            return raw_poll_.kind == PollKind::license_value &&
                   std::holds_alternative<LicenseValue>(raw_poll_.value);
        }
        return raw_poll_.kind == PollKind::purchase_value &&
               std::holds_alternative<PurchaseStatus>(raw_poll_.value) &&
               known_purchase(std::get<PurchaseStatus>(raw_poll_.value));
    }

    [[nodiscard]] Result finish_query(const PollReceipt& completed) noexcept {
        const auto ticket = gate_ticket_;
        gate_ticket_.reset();
        invalidate_offer();
        offer_allowed_ = false;
        refresh_needed_ = true;
        if (!ticket || stale_query_) {
            gate_.invalidate();
            last_query_ = LicenseQueryDisposition::stale_foreign_or_duplicate;
            return Result::license_locked;
        }
        LicenseValue value;
        if (completed.kind == PollKind::license_value) {
            value = std::get<LicenseValue>(completed.value);
        }
        // Real StoreContext may return its own cache, online or offline.
        // This adapter deliberately never synthesizes independent freshness.
        const bool durable = value.member == Membership::durable;
        const StoreLicenseObservation observation{
            value.query_succeeded && durable, value.app_active, value.app_trial,
            value.app_sku.view(), value.map_key.view(), value.record_sku.view(),
            value.origin_known ? LicenseObservationOrigin::store_license_query
                               : LicenseObservationOrigin::unknown,
            value.cache == Cache::possible ? LicenseObservationFreshness::platform_cache_possible
                                           : LicenseObservationFreshness::unknown};
        const auto applied = gate_.complete_query_evidence(*ticket, observation);
        last_query_ = applied.disposition;
        const bool membership_known = value.member == Membership::durable ||
                                      value.member == Membership::missing ||
                                      value.member == Membership::expired;
        if (!applied.consumed || !value.origin_known || !value.query_succeeded ||
            value.cache != Cache::possible || !membership_known) {
            gate_.invalidate();
            return Result::license_locked;
        }
        refresh_needed_ = false;
        // Missing exact membership is the only offer-ready observation.
        // A wrong/expired/ambiguous record cannot prompt a possible duplicate.
        offer_allowed_ = value.member == Membership::missing && value.app_active &&
                         !value.app_trial && value.app_sku == catalogue_.app_sku &&
                         value.map_key.empty() && value.record_sku.empty();
        sync_event();
        return may_begin(AccessClass::premium_new_work, site_)
                   ? Result::license_entitled : Result::license_locked;
    }

    Transport& transport_;
    const Site site_;
    const Catalogue catalogue_;
    const std::thread::id actual_thread_;
    StoreEntitlementGate gate_;
    std::shared_ptr<EventCell> cell_;
    std::optional<StoreEntitlementGate::QueryTicket> gate_ticket_;
    OwnerReceipt raw_bind_{};
    OwnerReceipt raw_start_{};
    PollReceipt raw_poll_{};
    Outcome raw_close_{Outcome::unknown};
    Outcome raw_unbind_{Outcome::unknown};
    LicenseQueryDisposition last_query_{LicenseQueryDisposition::stale_foreign_or_duplicate};
    Phase phase_{Phase::unbound};
    Operation kind_{Operation::license};
    std::uint64_t context_{};
    std::uint64_t operation_{};
    std::uint64_t last_operation_{};
    std::uint64_t offer_serial_{};
    std::size_t pending_{};
    bool configured_{};
    bool external_{};
    bool refresh_needed_{true};
    bool stale_query_{};
    bool offer_live_{};
    bool offer_allowed_{};
};

}  // namespace flitz::commerce::adapter_r0

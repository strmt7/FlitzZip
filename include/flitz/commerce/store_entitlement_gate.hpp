#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace flitz::commerce {

enum class AccessClass : std::uint8_t { ordinary, premium_new_work };

enum class EntitlementState : std::uint8_t { unconfigured, locked, querying, entitled, exhausted };

// Typed provider-neutral evidence; these labels never authenticate an actual
// StoreContext or establish server freshness. A separate qualified provider
// owns the real package/user/query evidence and callback lifetime.
enum class LicenseObservationOrigin : std::uint8_t { unknown, store_license_query, purchase_completion };

enum class LicenseObservationFreshness : std::uint8_t {
    unknown,
    platform_cache_possible,
    independently_verified_fresh
};

// Unresolved is a conservative engineering HOLD, not a selected retail
// offline policy. The other branches are explicit synthetic policy controls.
enum class PlatformCachePolicy : std::uint8_t { unresolved, permit_platform_managed, require_independently_verified };

enum class LicenseQueryDisposition : std::uint8_t {
    stale_foreign_or_duplicate,
    unknown_origin,
    purchase_not_license,
    invalid_license,
    unknown_freshness,
    cache_policy_unresolved,
    cache_policy_refused,
    verified_fresh_entitled,
    platform_cache_entitled
};

struct LicenseQueryResult final {
    bool consumed{};
    LicenseQueryDisposition disposition{};
};

// A current query ticket alone, online connectivity, a purchase result or an
// app-maintained cache is not proof of independently verified freshness.
struct StoreLicenseObservation final {
    bool query_succeeded{};
    bool app_license_active{};
    bool app_is_trial{};
    std::u16string_view app_sku_store_id;
    std::u16string_view add_on_map_key;
    std::u16string_view add_on_sku_store_id;
    LicenseObservationOrigin origin{LicenseObservationOrigin::unknown};
    LicenseObservationFreshness freshness{LicenseObservationFreshness::unknown};
};

class StoreEntitlementGate final {
  public:
    class QueryTicket final {
        friend class StoreEntitlementGate;
        constexpr QueryTicket(const StoreEntitlementGate* owner, std::uint64_t serial) noexcept
            : owner_(owner), serial_(serial) {}
        const StoreEntitlementGate* owner_;
        std::uint64_t serial_;
    };

    StoreEntitlementGate() = default;
    StoreEntitlementGate(const StoreEntitlementGate&) = delete;
    StoreEntitlementGate& operator=(const StoreEntitlementGate&) = delete;
    StoreEntitlementGate(StoreEntitlementGate&&) = delete;
    StoreEntitlementGate& operator=(StoreEntitlementGate&&) = delete;

    // Single owner thread only. Invalidate before changing StoreContext,
    // handling OfflineLicensesChanged, or accepting a purchase completion.
    // The owner retires all pending callbacks before destroying this gate.
    void invalidate() noexcept {
        if (!advance()) {
            return;
        }
        state_ = configured() ? EntitlementState::locked : EntitlementState::unconfigured;
    }

    // IDs come from the approved Store app and exact durable add-on SKU
    // catalog configuration. Missing/invalid configuration cannot unlock.
    // No production ID is inferred, synthesized, or hardcoded by this gate.
    [[nodiscard]] bool configure(std::u16string_view app_sku, std::u16string_view add_on_sku,
                                 PlatformCachePolicy cache_policy = PlatformCachePolicy::unresolved) {
        invalidate();
        app_sku_.clear();
        add_on_sku_.clear();
        cache_policy_ = PlatformCachePolicy::unresolved;
        if (state_ == EntitlementState::exhausted) {
            return false;
        }
        state_ = EntitlementState::unconfigured;
        if (!valid_id(app_sku) || !valid_id(add_on_sku) || app_sku == add_on_sku || !known_cache_policy(cache_policy)) {
            return false;
        }

        // Construct both before publication, preserving a locked,
        // unconfigured state if allocation fails.
        std::u16string app{app_sku};
        std::u16string add_on{add_on_sku};
        app_sku_.swap(app);
        add_on_sku_.swap(add_on);
        cache_policy_ = cache_policy;
        state_ = EntitlementState::locked;
        return true;
    }

    // A provider query starts locked. Its exact current ticket is consumed once.
    // A current result can still be cache-possible; this gate never invents or
    // stores a separate app-managed offline entitlement.
    [[nodiscard]] std::optional<QueryTicket> begin_query() noexcept {
        if (!configured() || !advance()) {
            return std::nullopt;
        }
        state_ = EntitlementState::querying;
        return QueryTicket{this, serial_};
    }

    // Only the current owner provider may translate the actual app license
    // and AddOnLicenses lookup into this observation. A stale/duplicate/foreign
    // result never changes the current decision. A consumed current refusal
    // remains locked; purchase completion never constitutes license evidence.
    [[nodiscard]] LicenseQueryResult complete_query_evidence(QueryTicket ticket,
                                                             StoreLicenseObservation observation) noexcept {
        if (ticket.owner_ != this || ticket.serial_ != serial_ || state_ != EntitlementState::querying) {
            return {false, LicenseQueryDisposition::stale_foreign_or_duplicate};
        }
        state_ = EntitlementState::locked;
        if (observation.origin == LicenseObservationOrigin::purchase_completion) {
            return {true, LicenseQueryDisposition::purchase_not_license};
        }
        if (observation.origin != LicenseObservationOrigin::store_license_query) {
            return {true, LicenseQueryDisposition::unknown_origin};
        }
        const bool valid = observation.query_succeeded && observation.app_license_active && !observation.app_is_trial &&
                           observation.app_sku_store_id == app_sku_ && observation.add_on_map_key == add_on_sku_ &&
                           observation.add_on_sku_store_id == add_on_sku_;
        if (!valid) {
            return {true, LicenseQueryDisposition::invalid_license};
        }
        switch (observation.freshness) {
        case LicenseObservationFreshness::independently_verified_fresh:
            state_ = EntitlementState::entitled;
            return {true, LicenseQueryDisposition::verified_fresh_entitled};
        case LicenseObservationFreshness::platform_cache_possible:
            switch (cache_policy_) {
            case PlatformCachePolicy::unresolved:
                return {true, LicenseQueryDisposition::cache_policy_unresolved};
            case PlatformCachePolicy::require_independently_verified:
                return {true, LicenseQueryDisposition::cache_policy_refused};
            case PlatformCachePolicy::permit_platform_managed:
                state_ = EntitlementState::entitled;
                return {true, LicenseQueryDisposition::platform_cache_entitled};
            }
            return {true, LicenseQueryDisposition::cache_policy_refused};
        default:
            return {true, LicenseQueryDisposition::unknown_freshness};
        }
    }

    // Compatibility return means only that the current ticket was consumed,
    // never that it unlocked premium work. All decisions use the typed path.
    [[nodiscard]] bool complete_query(QueryTicket ticket, StoreLicenseObservation observation) noexcept {
        return complete_query_evidence(ticket, observation).consumed;
    }

    // Classify only initiation of new work here. Free access to existing
    // data, integrity checks, recovery, cancellation and safe transaction
    // retirement never depend on an add-on. An admitted operation's owner
    // remains responsible for a safe finish if entitlement changes.
    [[nodiscard]] bool may_begin(AccessClass access) const noexcept {
        switch (access) {
        case AccessClass::ordinary:
            return true;
        case AccessClass::premium_new_work:
            return state_ == EntitlementState::entitled;
        }
        return false;
    }

    [[nodiscard]] EntitlementState state() const noexcept {
        return state_;
    }

  private:
    [[nodiscard]] static constexpr bool known_cache_policy(PlatformCachePolicy policy) noexcept {
        return policy == PlatformCachePolicy::unresolved || policy == PlatformCachePolicy::permit_platform_managed ||
               policy == PlatformCachePolicy::require_independently_verified;
    }

    // An opaque catalog ID has no guessed Store syntax; reject empty,
    // overlong or control/NUL-bearing values before storing.
    static constexpr std::size_t max_id_code_units = 256;
    [[nodiscard]] static bool valid_id(std::u16string_view id) noexcept {
        if (id.empty() || id.size() > max_id_code_units) {
            return false;
        }
        for (const char16_t ch : id) {
            if (ch <= u' ' || ch == 0x7f) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool configured() const noexcept {
        return !app_sku_.empty() && !add_on_sku_.empty();
    }

    [[nodiscard]] bool advance() noexcept {
        if (state_ == EntitlementState::exhausted || serial_ == std::numeric_limits<std::uint64_t>::max()) {
            state_ = EntitlementState::exhausted;
            return false;
        }
        ++serial_;
        return true;
    }

    std::u16string app_sku_;
    std::u16string add_on_sku_;
    std::uint64_t serial_{};
    PlatformCachePolicy cache_policy_ = PlatformCachePolicy::unresolved;
    EntitlementState state_ = EntitlementState::unconfigured;
};

}  // namespace flitz::commerce

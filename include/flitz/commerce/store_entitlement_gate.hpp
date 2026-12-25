#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace flitz::commerce {

enum class AccessClass : std::uint8_t {
    ordinary,
    premium_new_work
};

enum class EntitlementState : std::uint8_t {
    unconfigured,
    locked,
    querying,
    entitled,
    exhausted
};

// Provider observations are immediate in-process results from the current
// StoreContext, not a local unlock file, purchase receipt, command-line
// flag, account identifier, or a cached value maintained by this app.
struct StoreLicenseObservation final {
    bool query_succeeded{};
    bool app_license_active{};
    bool app_is_trial{};
    std::u16string_view app_sku_store_id;
    std::u16string_view add_on_map_key;
    std::u16string_view add_on_sku_store_id;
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
    [[nodiscard]] bool configure(std::u16string_view app_sku, std::u16string_view add_on_sku) {
        invalidate();
        app_sku_.clear();
        add_on_sku_.clear();
        if (state_ == EntitlementState::exhausted) {
            return false;
        }
        state_ = EntitlementState::unconfigured;
        if (!valid_id(app_sku) || !valid_id(add_on_sku) || app_sku == add_on_sku) {
            return false;
        }

        // Construct both before publication, preserving a locked,
        // unconfigured state if allocation fails.
        std::u16string app{app_sku};
        std::u16string add_on{add_on_sku};
        app_sku_.swap(app);
        add_on_sku_.swap(add_on);
        state_ = EntitlementState::locked;
        return true;
    }

    // An OS query starts locked. Its exact current ticket is accepted once.
    // Both an online result and the OS-managed offline result are evaluated
    // identically; this class does not maintain a separate offline cache.
    [[nodiscard]] std::optional<QueryTicket> begin_query() noexcept {
        if (!configured() || !advance()) {
            return std::nullopt;
        }
        state_ = EntitlementState::querying;
        return QueryTicket{this, serial_};
    }

    // Only the current owner provider may translate the actual app license
    // and AddOnLicenses lookup into this observation. Reject stale, duplicate
    // or foreign tickets; a purchase result is not a license observation.
    [[nodiscard]] bool complete_query(QueryTicket ticket, StoreLicenseObservation observation) noexcept {
        if (ticket.owner_ != this || ticket.serial_ != serial_ ||
            state_ != EntitlementState::querying) {
            return false;
        }
        const bool valid = observation.query_succeeded &&
                           observation.app_license_active &&
                           !observation.app_is_trial &&
                           observation.app_sku_store_id == app_sku_ &&
                           observation.add_on_map_key == add_on_sku_ &&
                           observation.add_on_sku_store_id == add_on_sku_;
        state_ = valid ? EntitlementState::entitled : EntitlementState::locked;
        return true;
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
        if (state_ == EntitlementState::exhausted ||
            serial_ == std::numeric_limits<std::uint64_t>::max()) {
            state_ = EntitlementState::exhausted;
            return false;
        }
        ++serial_;
        return true;
    }

    std::u16string app_sku_;
    std::u16string add_on_sku_;
    std::uint64_t serial_{};
    EntitlementState state_ = EntitlementState::unconfigured;
};

} // namespace flitz::commerce

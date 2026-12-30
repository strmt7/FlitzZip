#pragma once

// Original portable operation admission, not a feature lock, ownership proof,
// or native purchase/Store bridge. The product integration must bind the
// actual app identity, catalogue and owner separately. Recovery and safe
// retirement must never be made contingent on premium entitlement.
#include "store_entitlement_adapter_r0.hpp"

#include <cstdint>

namespace flitz::commerce::product_r0 {

enum class Product : std::uint8_t { zip = 1U, fs = 2U, ram = 3U };
enum class Action : std::uint8_t {
    zip_inspect = 1U,
    zip_verify = 2U,
    zip_decode_extract = 3U,
    zip_create_basic = 4U,
    zip_advanced_encode_new = 5U,
    fs_inspect = 16U,
    fs_restore = 17U,
    fs_recover = 18U,
    fs_read_projected_existing = 19U,
    fs_create_basic = 20U,
    fs_advanced_encode_new = 21U,
    ram_observe = 32U,
    ram_read_existing = 33U,
    ram_recover = 34U,
    ram_create_basic = 35U,
    ram_advanced_encode_new = 36U,
    cancel_owned = 48U,
    finish_owned = 49U,
    retire_owned = 50U
};
enum class Intent : std::uint8_t { ordinary = 1U, explicit_premium_opt_in = 2U };
enum class Classification : std::uint8_t {
    invalid,
    ordinary_existing,
    ordinary_new,
    owned_retirement_only,
    opt_in_required,
    premium_candidate
};
enum class Admission : std::uint8_t {
    invalid,
    ordinary_existing,
    ordinary_new,
    owned_retirement_only,
    opt_in_required,
    premium_locked,
    premium_admitted
};

struct Request final {
    Product product{};
    Action action{};
    Intent intent{};
};

// This non-owning relation lasts only through the call below. Product
// integration must supply its fixed, separately authenticated app/SKU
// binding and keep the adapter live. A caller-supplied Product enum is not
// evidence of real Store identity or permission to operate on data.
struct Binding final {
    Product product{};
    const adapter_r0::Adapter* adapter{};
};

[[nodiscard]] constexpr Classification classify(Request request) noexcept {
    if (request.intent != Intent::ordinary && request.intent != Intent::explicit_premium_opt_in) {
        return Classification::invalid;
    }
    const auto premium = request.intent == Intent::explicit_premium_opt_in ? Classification::premium_candidate
                                                                           : Classification::opt_in_required;
    if (request.product != Product::zip && request.product != Product::fs && request.product != Product::ram) {
        return Classification::invalid;
    }
    switch (request.action) {
    case Action::cancel_owned:
    case Action::finish_owned:
    case Action::retire_owned:
        // No new work, grant, or owner construction is implied.
        return Classification::owned_retirement_only;
    default:
        break;
    }
    switch (request.product) {
    case Product::zip:
        switch (request.action) {
        case Action::zip_inspect:
        case Action::zip_verify:
        case Action::zip_decode_extract:
            return Classification::ordinary_existing;
        case Action::zip_create_basic:
            return Classification::ordinary_new;
        case Action::zip_advanced_encode_new:
            return premium;
        default:
            return Classification::invalid;
        }
    case Product::fs:
        switch (request.action) {
        case Action::fs_inspect:
        case Action::fs_restore:
        case Action::fs_recover:
        case Action::fs_read_projected_existing:
            return Classification::ordinary_existing;
        case Action::fs_create_basic:
            return Classification::ordinary_new;
        case Action::fs_advanced_encode_new:
            return premium;
        default:
            return Classification::invalid;
        }
    case Product::ram:
        switch (request.action) {
        case Action::ram_observe:
        case Action::ram_read_existing:
        case Action::ram_recover:
            return Classification::ordinary_existing;
        case Action::ram_create_basic:
            return Classification::ordinary_new;
        case Action::ram_advanced_encode_new:
            return premium;
        default:
            return Classification::invalid;
        }
    }
    return Classification::invalid;
}

// One point-of-admission decision; no cached grant, owner, purchase, licence
// query, I/O or transport call. Only future explicit advanced new work
// observes the existing app-specific adapter. Ordinary access does not even
// require a binding, and safe retirement remains the separate owner contract.
// The caller still enforces the product's native/path/data safety policy.
[[nodiscard]] inline Admission decide(Request request, const Binding* binding, const adapter_r0::Site& site) noexcept {
    switch (classify(request)) {
    case Classification::invalid:
        return Admission::invalid;
    case Classification::ordinary_existing:
        return Admission::ordinary_existing;
    case Classification::ordinary_new:
        return Admission::ordinary_new;
    case Classification::owned_retirement_only:
        return Admission::owned_retirement_only;
    case Classification::opt_in_required:
        return Admission::opt_in_required;
    case Classification::premium_candidate:
        if (binding == nullptr || binding->product != request.product || binding->adapter == nullptr) {
            return Admission::premium_locked;
        }
        return binding->adapter->may_begin(AccessClass::premium_new_work, site) ? Admission::premium_admitted
                                                                                : Admission::premium_locked;
    }
    return Admission::invalid;
}

}  // namespace flitz::commerce::product_r0

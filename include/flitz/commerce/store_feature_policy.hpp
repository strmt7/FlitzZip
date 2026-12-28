#pragma once

#include <cstdint>
#include <optional>

#include "store_entitlement_gate.hpp"

namespace flitz::commerce {

// Proposed shared product admission policy. This is not a feature
// implementation, a commercial-use license, a Store catalog, or a claim that
// any named product feature is available or qualified.
enum class Product : std::uint8_t { zip = 1, fs = 2, ram = 3 };

enum class Operation : std::uint8_t {
    // All supported products: existing data and safe retirement.
    read_existing = 1,
    decode_existing = 2,
    verify_existing = 3,
    export_existing = 4,
    recover_existing = 5,
    cancel_pending = 6,
    finish_admitted = 7,
    abort_safely = 8,
    release_resources = 9,
    drain_pending = 10,

    // FlitzZip. Standard new work stays free.
    zip_standard_create = 32,
    zip_standard_extract = 33,
    zip_high_ratio_new = 40,
    zip_batch_optimize_new = 41,
    zip_gpu_encode_new = 42,

    // FlitzFS. Operations refer only to an independently admitted product
    // implementation; an entitlement never authorizes kernel/volume access.
    fs_standard_new_file = 64,
    fs_hydrate_existing = 65,
    fs_unmount_safely = 66,
    fs_high_ratio_new = 72,
    fs_batch_optimize_new = 73,
    fs_gpu_optimize_new = 74,

    // FlitzRAM. Owned buffers only, not a system-wide admission.
    ram_owned_cpu_basic_new = 96,
    ram_release_owned_pages = 97,
    ram_high_ratio_new = 104,
    ram_batch_optimize_new = 105,
    ram_gpu_encode_new = 106,

    // Explicitly reserved pending separate technical and safety qualification.
    // These are not available through either a free or paid Store decision.
    fs_access_unqualified_volume = 160,
    fs_install_driver = 161,
    ram_system_wide = 162
};

enum class FeatureDecision : std::uint8_t { ordinary_allowed, premium_entitled, premium_locked, unsupported };

[[nodiscard]] constexpr std::optional<AccessClass> classify_feature(Product product, Operation operation) noexcept {
    switch (product) {
    case Product::zip:
    case Product::fs:
    case Product::ram:
        break;
    default:
        return std::nullopt;
    }

    switch (operation) {
    case Operation::read_existing:
    case Operation::decode_existing:
    case Operation::verify_existing:
    case Operation::export_existing:
    case Operation::recover_existing:
    case Operation::cancel_pending:
    case Operation::finish_admitted:
    case Operation::abort_safely:
    case Operation::release_resources:
    case Operation::drain_pending:
        return AccessClass::ordinary;

    case Operation::zip_standard_create:
    case Operation::zip_standard_extract:
        if (product == Product::zip) {
            return AccessClass::ordinary;
        }
        break;
    case Operation::zip_high_ratio_new:
    case Operation::zip_batch_optimize_new:
    case Operation::zip_gpu_encode_new:
        if (product == Product::zip) {
            return AccessClass::premium_new_work;
        }
        break;

    case Operation::fs_standard_new_file:
    case Operation::fs_hydrate_existing:
    case Operation::fs_unmount_safely:
        if (product == Product::fs) {
            return AccessClass::ordinary;
        }
        break;
    case Operation::fs_high_ratio_new:
    case Operation::fs_batch_optimize_new:
    case Operation::fs_gpu_optimize_new:
        if (product == Product::fs) {
            return AccessClass::premium_new_work;
        }
        break;

    case Operation::ram_owned_cpu_basic_new:
    case Operation::ram_release_owned_pages:
        if (product == Product::ram) {
            return AccessClass::ordinary;
        }
        break;
    case Operation::ram_high_ratio_new:
    case Operation::ram_batch_optimize_new:
    case Operation::ram_gpu_encode_new:
        if (product == Product::ram) {
            return AccessClass::premium_new_work;
        }
        break;
    case Operation::fs_access_unqualified_volume:
    case Operation::fs_install_driver:
    case Operation::ram_system_wide:
        break;
    default:
        break;
    }
    return std::nullopt;
}

// Point-in-time admission of newly requested work only. Existing data,
// cancellation and safe retirement do not consult the entitlement. The
// operation owner still enforces product-specific authorization, resource
// limits, safety, and retirement; a paid decision cannot override any of them.
[[nodiscard]] inline FeatureDecision decide_feature(const StoreEntitlementGate& gate, Product product,
                                                    Operation operation) noexcept {
    const auto access = classify_feature(product, operation);
    if (!access) {
        return FeatureDecision::unsupported;
    }
    if (*access == AccessClass::ordinary) {
        return FeatureDecision::ordinary_allowed;
    }
    return gate.may_begin(AccessClass::premium_new_work) ? FeatureDecision::premium_entitled
                                                         : FeatureDecision::premium_locked;
}

[[nodiscard]] inline bool may_begin_feature(const StoreEntitlementGate& gate, Product product,
                                            Operation operation) noexcept {
    const auto decision = decide_feature(gate, product, operation);
    return decision == FeatureDecision::ordinary_allowed || decision == FeatureDecision::premium_entitled;
}

}  // namespace flitz::commerce

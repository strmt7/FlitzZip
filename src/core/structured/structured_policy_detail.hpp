#pragma once

#include "structured_codec.hpp"

#include <array>
#include <cstddef>
#include <string_view>

namespace flitzzip::structured::structured_detail {

struct PolicyDescriptor {
    std::wstring_view name;
    Policy policy;
    unsigned schema_version;
    bool high_ordinary = false;
};

inline constexpr std::size_t kPolicySchemaCount = 11U;

inline constexpr std::array kPolicies{
    PolicyDescriptor{L"plain", Policy::Plain, 1U},
    PolicyDescriptor{L"sampled", Policy::Sampled, 1U},
    PolicyDescriptor{L"oracle", Policy::Oracle, 1U},
    PolicyDescriptor{L"decimal", Policy::Decimal, 2U},
    PolicyDescriptor{L"hybrid", Policy::Hybrid, 2U},
    PolicyDescriptor{L"text", Policy::Text, 3U},
    PolicyDescriptor{L"text-numeric", Policy::TextNumeric, 3U},
    PolicyDescriptor{L"text-mixed", Policy::TextMixed, 4U},
    PolicyDescriptor{L"palette", Policy::Palette, 5U},
    PolicyDescriptor{L"hybrid-palette", Policy::HybridPalette, 5U},
    PolicyDescriptor{L"portfolio", Policy::Portfolio, 6U},
    PolicyDescriptor{L"markers", Policy::Markers, 7U},
    PolicyDescriptor{L"portfolio-markers", Policy::PortfolioMarkers, 8U},
    PolicyDescriptor{L"portfolio-adaptive", Policy::PortfolioAdaptive, 9U},
    PolicyDescriptor{L"portfolio-max", Policy::PortfolioMaximum, 10U, true},
    PolicyDescriptor{L"portfolio-max-adaptive", Policy::PortfolioMaximumAdaptive, 11U, true},
};

// Purpose: Resolve a defined contiguous policy without a second name/schema table.
// Inputs: One policy value, including a potentially invalid cast.
// Outputs: Borrowed static descriptor, or nullptr for an undefined value.
constexpr const PolicyDescriptor* policy_descriptor(Policy policy) noexcept {
    const auto index = static_cast<std::size_t>(policy);
    return index < kPolicies.size() && kPolicies[index].policy == policy ? &kPolicies[index] : nullptr;
}

static_assert([] {
    for (std::size_t i = 0; i < kPolicies.size(); ++i) {
        if (static_cast<std::size_t>(kPolicies[i].policy) != i || kPolicies[i].name.empty() ||
            kPolicies[i].schema_version == 0U || kPolicies[i].schema_version > kPolicySchemaCount) {
            return false;
        }
    }
    return true;
}());

}  // namespace flitzzip::structured::structured_detail

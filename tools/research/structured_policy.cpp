#include "core/structured/structured_policy_detail.hpp"

#include <stdexcept>

namespace flitzzip::structured {

Policy parse_policy(std::wstring_view text) {
    for (const auto& descriptor : structured_detail::kPolicies) {
        if (text == descriptor.name) {
            return descriptor.policy;
        }
    }
    throw std::invalid_argument("unknown research policy; expected " + policy_usage());
}

std::string policy_usage() {
    std::string result;
    for (const auto& descriptor : structured_detail::kPolicies) {
        if (!result.empty()) {
            result += '|';
        }
        for (const auto character : descriptor.name) {
            result += static_cast<char>(character);
        }
    }
    return result;
}

std::string_view schema_for_policy(Policy policy) {
    constexpr std::array<std::string_view, structured_detail::kPolicySchemaCount> schemas{
        "flitzzip.numeric-cpu-probe.v1",  "flitzzip.numeric-cpu-probe.v2",  "flitzzip.numeric-cpu-probe.v3",
        "flitzzip.numeric-cpu-probe.v4",  "flitzzip.numeric-cpu-probe.v5",  "flitzzip.numeric-cpu-probe.v6",
        "flitzzip.numeric-cpu-probe.v7",  "flitzzip.numeric-cpu-probe.v8",  "flitzzip.numeric-cpu-probe.v9",
        "flitzzip.numeric-cpu-probe.v10", "flitzzip.numeric-cpu-probe.v11",
    };
    const auto* descriptor = structured_detail::policy_descriptor(policy);
    if (!descriptor) {
        throw std::invalid_argument("unknown research policy schema");
    }
    return schemas[descriptor->schema_version - 1U];
}

}  // namespace flitzzip::structured

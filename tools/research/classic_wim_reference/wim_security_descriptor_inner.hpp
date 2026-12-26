#pragma once

#include "wim/classic/wim_legacy_sha1.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// Original private structural admission for one complete self-relative
// security descriptor. Microsoft MS-DTYP SECURITY_DESCRIPTOR, SID, ACL and
// standard ACE forms. This deliberately narrower profile is not a generic
// Windows ACL parser, access check, principal lookup, trust or restore route.
// The outer WIM security table and all existing metadata/extraction paths
// remain unchanged. No descriptor body, mask or SID is returned.
namespace flitz::research::wim {
inline constexpr std::size_t kInnerSecurityDescriptorBytes = 65536U;
inline constexpr std::size_t kInnerSecurityAceCount = 4096U;

struct InnerSecurityDescriptorReceipt {
    std::size_t bytes{};
    std::size_t owner_bytes{};
    std::size_t group_bytes{};
    std::size_t dacl_bytes{};
    std::size_t sacl_bytes{};
    std::size_t dacl_aces{};
    std::size_t sacl_aces{};
    std::size_t allow_aces{};
    std::size_t deny_aces{};
    std::size_t audit_aces{};
    std::size_t mandatory_label_aces{};
    // Complete private archival consistency digest, not authentication.
    Hash legacy_consistency{};
    friend bool operator==(const InnerSecurityDescriptorReceipt&, const InnerSecurityDescriptorReceipt&) = default;
};

namespace inner_security_detail {
inline constexpr std::size_t kHeader = 20U;
inline constexpr std::uint16_t kAllowedControl = 0xbc3fU;
inline constexpr std::uint16_t kRelative = 0x8000U;
inline constexpr std::uint16_t kDaclPresent = 0x0004U;
inline constexpr std::uint16_t kSaclPresent = 0x0010U;
inline constexpr std::uint16_t kAbsentSaclFlags = 0x2830U;
static_assert(kAllowedControl == (0x8000U | 0x2000U | 0x1000U | 0x0800U | 0x0400U | 0x003fU));

struct Component {
    std::size_t offset{};
    std::size_t bytes{};
};

[[nodiscard]] inline View component_tail(View descriptor, std::uint64_t offset) {
    require(offset >= kHeader && offset <= descriptor.size() && offset % 4U == 0U, "inner security component offset");
    return descriptor.subspan(static_cast<std::size_t>(offset));
}

[[nodiscard]] inline std::size_t sid_extent(View sid) {
    require(sid.size() >= 8U && sid[0U] == 1U && sid[1U] <= 15U, "inner security SID header");
    const auto count = static_cast<std::size_t>(sid[1U]);
    require(count <= (sid.size() - 8U) / 4U, "inner security SID extent");
    return 8U + count * 4U;
}

struct AclCounts {
    std::size_t bytes{};
    std::size_t aces{};
    std::size_t allow{};
    std::size_t deny{};
    std::size_t audit{};
    std::size_t label{};
};

inline void check_label(View ace, View sid) {
    // Narrow selected mandatory-label geometry. No authorization inference.
    const auto mask = get(ace, 4U, 4U);
    require(mask != 0U && (mask & ~UINT64_C(7)) == 0U, "inner security mandatory label mask");
    constexpr std::array<Byte, 6U> authority{0U, 0U, 0U, 0U, 0U, 16U};
    require(sid.size() == 12U && sid[1U] == 1U && std::equal(authority.begin(), authority.end(), sid.begin() + 2),
            "inner security mandatory label SID");
    const auto rid = get(sid, 8U, 4U);
    require(rid <= 0x5000U && rid % 0x1000U == 0U, "inner security mandatory label RID");
}

[[nodiscard]] inline AclCounts acl_extent(View tail, bool sacl, std::size_t remaining_aces) {
    require(tail.size() >= 8U && tail[0U] == 2U && tail[1U] == 0U && get(tail, 6U, 2U) == 0U,
            "inner security ACL header");
    const auto bytes = static_cast<std::size_t>(get(tail, 2U, 2U));
    const auto count = static_cast<std::size_t>(get(tail, 4U, 2U));
    require(bytes >= 8U && bytes % 4U == 0U && bytes <= tail.size(), "inner security ACL extent");
    require(count <= remaining_aces && count <= (bytes - 8U) / 16U, "inner security ACL count");
    const auto acl = tail.first(bytes);
    AclCounts result{.bytes = bytes, .aces = count};
    std::size_t cursor = 8U;
    for (std::size_t i = 0U; i < count; ++i) {
        require(cursor <= bytes && bytes - cursor >= 4U, "inner security ACE header");
        const auto ace_bytes = static_cast<std::size_t>(get(acl, cursor + 2U, 2U));
        require(ace_bytes >= 16U && ace_bytes % 4U == 0U && ace_bytes <= bytes - cursor, "inner security ACE extent");
        const auto ace = acl.subspan(cursor, ace_bytes);
        const auto type = ace[0U];
        const auto flags = ace[1U];
        require(sacl ? (type == 2U || type == 0x11U) : (type == 0U || type == 1U), "inner security ACE role or type");
        if (type == 2U) {
            require((flags & 0x20U) == 0U && (flags & 0xc0U) != 0U, "inner security audit flags");
        } else {
            require((flags & 0xe0U) == 0U, "inner security ordinary ACE flags");
        }
        const auto sid = ace.subspan(8U);
        require(sid_extent(sid) == sid.size(), "inner security ACE SID closure");
        if (type == 0U) {
            ++result.allow;
        } else if (type == 1U) {
            ++result.deny;
        } else if (type == 2U) {
            ++result.audit;
        } else {
            require(result.label == 0U, "inner security duplicate mandatory label");
            check_label(ace, sid);
            ++result.label;
        }
        cursor += ace_bytes;  // Subtraction-checked against this exact ACL.
    }
    require(cursor == bytes, "inner security ACL closure");
    return result;
}
}  // namespace inner_security_detail

[[nodiscard]] inline InnerSecurityDescriptorReceipt observe_inner_security_descriptor(View descriptor) {
    using namespace inner_security_detail;
    require(descriptor.size() >= kHeader && descriptor.size() <= kInnerSecurityDescriptorBytes,
            "inner security descriptor extent");
    require(descriptor[0U] == 1U && descriptor[1U] == 0U, "inner security descriptor header");
    const auto control = static_cast<std::uint16_t>(get(descriptor, 2U, 2U));
    require((control & static_cast<std::uint16_t>(~kAllowedControl)) == 0U && (control & kRelative) != 0U &&
                (control & kDaclPresent) != 0U,
            "inner security descriptor control");
    const auto owner_offset = get(descriptor, 4U, 4U);
    const auto group_offset = get(descriptor, 8U, 4U);
    const auto sacl_offset = get(descriptor, 12U, 4U);
    const auto dacl_offset = get(descriptor, 16U, 4U);
    const bool sacl_present = (control & kSaclPresent) != 0U;
    require(owner_offset != 0U && group_offset != 0U && dacl_offset != 0U &&
                (sacl_present ? sacl_offset != 0U : (sacl_offset == 0U && (control & kAbsentSaclFlags) == 0U)),
            "inner security absent or null component");

    const auto owner = sid_extent(component_tail(descriptor, owner_offset));
    const auto group = sid_extent(component_tail(descriptor, group_offset));
    const auto dacl = acl_extent(component_tail(descriptor, dacl_offset), false, kInnerSecurityAceCount);
    const auto sacl =
        sacl_present ? acl_extent(component_tail(descriptor, sacl_offset), true, kInnerSecurityAceCount - dacl.aces)
                     : AclCounts{};
    std::array<Component, 4U> components{{
        {static_cast<std::size_t>(owner_offset), owner},
        {static_cast<std::size_t>(group_offset), group},
        {static_cast<std::size_t>(dacl_offset), dacl.bytes},
        {static_cast<std::size_t>(sacl_offset), sacl.bytes},
    }};
    std::ranges::sort(components, {}, &Component::offset);
    std::size_t cursor = kHeader;
    for (const auto& component : components) {
        if (component.bytes == 0U) {
            require(component.offset == 0U && !sacl_present, "inner security zero component");
            continue;
        }
        require(cursor <= descriptor.size() && component.offset == cursor &&
                    component.bytes <= descriptor.size() - cursor,
                "inner security descriptor component closure");
        cursor += component.bytes;
    }
    require(cursor == descriptor.size(), "inner security descriptor trailing bytes");
    return {.bytes = descriptor.size(),
            .owner_bytes = owner,
            .group_bytes = group,
            .dacl_bytes = dacl.bytes,
            .sacl_bytes = sacl.bytes,
            .dacl_aces = dacl.aces,
            .sacl_aces = sacl.aces,
            .allow_aces = dacl.allow,
            .deny_aces = dacl.deny,
            .audit_aces = sacl.audit,
            .mandatory_label_aces = sacl.label,
            .legacy_consistency = legacy_sha1(descriptor)};
}
}  // namespace flitz::research::wim

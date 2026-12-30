#pragma once

// Original bounded neutral Windows ABI record recognition only. No native
// call, effective ACL evaluation, filesystem authority, handle retirement,
// output creation or user data is implied by these typed shapes.
#include "flzip_user_root_snapshot.hpp"

#include <cstddef>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::win32_records {

inline constexpr std::size_t stream_buffer_bytes = 1024U;
inline constexpr std::size_t stream_prefix_bytes = 24U;
inline constexpr std::size_t unnamed_stream_name_bytes = 14U;
inline constexpr std::size_t descriptor_max_bytes = 65536U;
inline constexpr std::size_t max_acl_entries = 256U;
inline constexpr std::uint32_t required_descriptor_control = 0x8004U;
inline constexpr std::uint32_t allowed_descriptor_control = 0x9404U;
inline constexpr std::uint32_t known_access_mask = 0xf01f01ffU;
inline constexpr std::uint32_t write_access_mask = 0x500d0156U;
static_assert((write_access_mask & ~known_access_mask) == 0U);

// The allocation is the entire bounded, initialized caller buffer, not
// an invented returned byte count. On API failure its contents are ignored.
[[nodiscard]] StreamShape recognize_stream(Kind kind, bool succeeded, std::uint32_t last_error,
                                           std::uint64_t logical_extent, View allocation) noexcept;

// Only archive metadata, not read admission. The complete held record
// classifier separately returns a resource refusal above max_complete.
// This observer never widens the existing member-only stream claim.
[[nodiscard]] StreamShape observe_archive_stream_metadata(bool succeeded, std::uint32_t last_error,
                                                          std::uint64_t logical_extent, View allocation) noexcept;

enum class AclShape { static_private, unproved };
// This checks only ordinary self-relative OWNER/DACL record shape and a
// conservative direct static write projection. Current SID is borrowed,
// validated structurally and never logged. No group, privilege, inherited
// effective-rights, current-token exclusivity or global writer assertion.
[[nodiscard]] AclShape recognize_destination_acl(View descriptor, View current_sid) noexcept;

enum class OpenShape { held, known_absent, unknown };
struct OpenReceipt {
    std::uint32_t status{}, completion{};
    std::uint64_t information{}, raw{};
};
// The caller owns transport and the sticky reservation. Recognition does not
// acquire, close, consume, or transfer any actual kernel handle. Any other
// status/slot/IOSB combination stays unknown; there is no fallback.
[[nodiscard]] OpenShape recognize_open(OpenReceipt receipt) noexcept;

}  // namespace flitzzip::clean_user_root_snapshot::win32_records

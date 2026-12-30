#include "flzip_user_root_win32_records.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace flitzzip::clean_user_root_snapshot::win32_records {
namespace {

constexpr std::uint32_t error_handle_eof = 38U;
constexpr std::uint32_t status_success = 0U;
constexpr std::uint32_t status_object_name_not_found = 0xc0000034U;
constexpr std::uint32_t status_sentinel = std::numeric_limits<std::uint32_t>::max();
constexpr std::uint64_t information_sentinel = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t invalid_raw = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t file_opened = 1U;
constexpr std::size_t descriptor_prefix = 20U;
constexpr std::size_t acl_prefix = 8U;
constexpr std::size_t ace_prefix = 8U;
constexpr std::size_t sid_prefix = 8U;
constexpr std::size_t max_sid_subauthorities = 15U;

constexpr std::array<Byte, unnamed_stream_name_bytes> unnamed_name{
    Byte{0x3a}, Byte{0},    Byte{0x3a}, Byte{0},    Byte{0x24}, Byte{0},    Byte{0x44},
    Byte{0},    Byte{0x41}, Byte{0},    Byte{0x54}, Byte{0},    Byte{0x41}, Byte{0},
};
constexpr std::array<Byte, 12U> system_sid{
    Byte{1}, Byte{1}, Byte{0}, Byte{0}, Byte{0}, Byte{0}, Byte{0}, Byte{5}, Byte{18}, Byte{0}, Byte{0}, Byte{0},
};
constexpr std::array<Byte, 16U> administrators_sid{
    Byte{1},  Byte{2}, Byte{0}, Byte{0}, Byte{0},  Byte{0}, Byte{0}, Byte{5},
    Byte{32}, Byte{0}, Byte{0}, Byte{0}, Byte{32}, Byte{2}, Byte{0}, Byte{0},
};

[[nodiscard]] constexpr bool contains(View bytes, std::size_t offset, std::size_t extent) noexcept {
    return offset <= bytes.size() && extent <= bytes.size() - offset;
}
[[nodiscard]] constexpr std::uint32_t octet(View bytes, std::size_t offset) noexcept {
    return std::to_integer<std::uint32_t>(bytes[offset]);
}
[[nodiscard]] constexpr std::uint32_t little16(View bytes, std::size_t offset) noexcept {
    return octet(bytes, offset) | (octet(bytes, offset + 1U) << 8U);
}
[[nodiscard]] constexpr std::uint32_t little32(View bytes, std::size_t offset) noexcept {
    return little16(bytes, offset) | (little16(bytes, offset + 2U) << 16U);
}
[[nodiscard]] constexpr std::uint64_t little64(View bytes, std::size_t offset) noexcept {
    return static_cast<std::uint64_t>(little32(bytes, offset)) |
           (static_cast<std::uint64_t>(little32(bytes, offset + 4U)) << 32U);
}
[[nodiscard]] constexpr bool equal(View first, View second) noexcept {
    return first.size() == second.size() && std::equal(first.begin(), first.end(), second.begin());
}
[[nodiscard]] constexpr bool aligned4(std::size_t offset) noexcept {
    return offset % 4U == 0U;
}

// The SID starts within the admitted local view. Its exact encoded extent is
// independent of the identifier authority value; unknown SID classes never
// acquire the privileges of one of the three exact permitted classes.
[[nodiscard]] View sid_at(View bytes, std::size_t offset) noexcept {
    if (!contains(bytes, offset, sid_prefix) || octet(bytes, offset) != 1U)
        return {};
    const auto count = static_cast<std::size_t>(octet(bytes, offset + 1U));
    if (count > max_sid_subauthorities)
        return {};
    const auto extent = sid_prefix + 4U * count;
    if (!contains(bytes, offset, extent))
        return {};
    return bytes.subspan(offset, extent);
}
[[nodiscard]] bool exact_sid(View value) noexcept {
    const auto parsed = sid_at(value, 0U);
    return !parsed.empty() && parsed.size() == value.size();
}

[[nodiscard]] bool closed_acl(View acl, View current_sid) noexcept {
    if (!contains(acl, 0U, acl_prefix) || octet(acl, 0U) != 2U || octet(acl, 1U) != 0U ||
        little16(acl, 2U) != acl.size() || little16(acl, 6U) != 0U || !aligned4(acl.size()))
        return false;
    const auto count = static_cast<std::size_t>(little16(acl, 4U));
    if (count == 0U || count > max_acl_entries)
        return false;
    bool direct_current_write = false;
    auto offset = acl_prefix;
    for (std::size_t i = 0; i < count; ++i) {
        if (!contains(acl, offset, ace_prefix))
            return false;
        const auto type = octet(acl, offset);
        const auto flags = octet(acl, offset + 1U);
        const auto extent = static_cast<std::size_t>(little16(acl, offset + 2U));
        // Only ordinary allow/deny and the five documented inheritance flags.
        // NO_PROPAGATE/INHERIT_ONLY without an inheritable target is unproved.
        if (type > 1U || (flags & ~0x1fU) != 0U || ((flags & 0x0cU) != 0U && (flags & 0x03U) == 0U) ||
            extent < ace_prefix + sid_prefix || !aligned4(extent) || !contains(acl, offset, extent))
            return false;
        const auto ace = acl.subspan(offset, extent);
        const auto mask = little32(ace, 4U);
        const auto sid = sid_at(ace, ace_prefix);
        if ((mask & ~known_access_mask) != 0U || sid.empty() || sid.size() != extent - ace_prefix)
            return false;
        const bool current = equal(sid, current_sid);
        const bool trusted_class = current || equal(sid, system_sid) || equal(sid, administrators_sid);
        if (type == 0U && (mask & write_access_mask) != 0U) {
            // An OTHER write allow remains unsafe for this projection even
            // if a preceding deny or inherit-only flag might change access.
            if (!trusted_class)
                return false;
            if (current && (flags & 0x08U) == 0U)
                direct_current_write = true;
        }
        offset += extent;
    }
    // This first closed profile admits exact walked ACL extent only.
    // Unknown slack, object/callback forms and other ACE classes are unproved.
    return offset == acl.size() && direct_current_write;
}

}  // namespace

namespace {
[[nodiscard]] StreamShape recognize_stream_bounded(Kind kind, bool succeeded, std::uint32_t last_error,
                                                   std::uint64_t logical_extent, View allocation,
                                                   std::uint64_t extent_cap) noexcept {
    if (allocation.size() != stream_buffer_bytes)
        return StreamShape::unproved;
    if (kind == Kind::drive || kind == Kind::directory) {
        return !succeeded && last_error == error_handle_eof && logical_extent == 0U ? StreamShape::closed_none
                                                                                    : StreamShape::unproved;
    }
    // On failure or unknown kind do not interpret a single allocation byte.
    if (kind != Kind::regular || !succeeded || logical_extent > extent_cap)
        return StreamShape::unproved;
    // Success ignores stale last-error. Terminal offset zero is required;
    // a second record, even an apparently harmless one, is not admitted.
    if (little32(allocation, 0U) != 0U || little32(allocation, 4U) != unnamed_stream_name_bytes)
        return StreamShape::unproved;
    const auto stream_extent = little64(allocation, 8U);
    const auto allocated_extent = little64(allocation, 16U);
    constexpr auto signed_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (stream_extent > signed_max || allocated_extent > signed_max || stream_extent != logical_extent ||
        !equal(allocation.subspan(stream_prefix_bytes, unnamed_stream_name_bytes), unnamed_name))
        return StreamShape::unproved;
    // Allocation may be smaller than logical bytes (e.g. resident data).
    // Only the terminal row is interpreted, never unused caller capacity.
    return StreamShape::closed_unnamed;
}

}  // namespace

StreamShape recognize_stream(Kind kind, bool succeeded, std::uint32_t last_error, std::uint64_t logical_extent,
                             View allocation) noexcept {
    return recognize_stream_bounded(kind, succeeded, last_error, logical_extent, allocation, raw::max_member);
}

StreamShape observe_archive_stream_metadata(bool succeeded, std::uint32_t last_error, std::uint64_t logical_extent,
                                            View allocation) noexcept {
    constexpr auto signed_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    return recognize_stream_bounded(Kind::regular, succeeded, last_error, logical_extent, allocation, signed_max);
}

AclShape recognize_destination_acl(View descriptor, View current_sid) noexcept {
    if (descriptor.size() < descriptor_prefix || descriptor.size() > descriptor_max_bytes || !exact_sid(current_sid) ||
        equal(current_sid, system_sid) || equal(current_sid, administrators_sid) || octet(descriptor, 0U) != 1U ||
        octet(descriptor, 1U) != 0U)
        return AclShape::unproved;
    const auto control = little16(descriptor, 2U);
    if ((control & required_descriptor_control) != required_descriptor_control ||
        (control & ~allowed_descriptor_control) != 0U || little32(descriptor, 8U) != 0U ||
        little32(descriptor, 12U) != 0U)
        return AclShape::unproved;
    const auto owner_offset = static_cast<std::size_t>(little32(descriptor, 4U));
    const auto dacl_offset = static_cast<std::size_t>(little32(descriptor, 16U));
    if (owner_offset < descriptor_prefix || dacl_offset < descriptor_prefix || !aligned4(owner_offset) ||
        !aligned4(dacl_offset) || !contains(descriptor, dacl_offset, acl_prefix))
        return AclShape::unproved;
    const auto owner = sid_at(descriptor, owner_offset);
    const auto acl_extent = static_cast<std::size_t>(little16(descriptor, dacl_offset + 2U));
    if (owner.empty() || !equal(owner, current_sid) || acl_extent < acl_prefix ||
        !contains(descriptor, dacl_offset, acl_extent))
        return AclShape::unproved;
    const auto owner_end = owner_offset + owner.size();
    const auto acl_end = dacl_offset + acl_extent;
    // Exact packed two-region profile (either legal order); no unexpected
    // gap, overlap or trailing region is treated as part of this receipt.
    if (!((owner_offset == descriptor_prefix && owner_end == dacl_offset && acl_end == descriptor.size()) ||
          (dacl_offset == descriptor_prefix && acl_end == owner_offset && owner_end == descriptor.size())))
        return AclShape::unproved;
    return closed_acl(descriptor.subspan(dacl_offset, acl_extent), current_sid) ? AclShape::static_private
                                                                                : AclShape::unproved;
}

OpenShape recognize_open(OpenReceipt receipt) noexcept {
    if (receipt.status == status_success && receipt.completion == status_success &&
        receipt.information == file_opened && receipt.raw != 0U && receipt.raw != invalid_raw)
        return OpenShape::held;
    if (receipt.status == status_object_name_not_found && receipt.raw == 0U &&
        ((receipt.completion == status_sentinel && receipt.information == information_sentinel) ||
         (receipt.completion == status_object_name_not_found && receipt.information == 0U)))
        return OpenShape::known_absent;
    return OpenShape::unknown;
}

}  // namespace flitzzip::clean_user_root_snapshot::win32_records

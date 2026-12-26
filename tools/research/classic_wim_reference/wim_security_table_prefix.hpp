#pragma once

#include "wim_security_descriptor_inner.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// Original private exact WIM security-table prefix research, Microsoft WIM
// format 1.1 public specification. NumEntries prose remains imprecise; admit
// only an exact, already eight-aligned table with the declared number of
// lengths and complete inner descriptors. No dentry traversal, padding guess,
// semantic descriptor equivalence, security API, output or product route.
namespace flitz::research::wim {
inline constexpr std::size_t kSecurityPrefixMetadataBytes = 16777216U;
inline constexpr std::size_t kSecurityPrefixTableBytes = 1048576U;
inline constexpr std::size_t kSecurityPrefixEntries = 128U;
inline constexpr std::size_t kSecurityPrefixAceCount = kSecurityPrefixTableBytes / 16U;
inline constexpr std::size_t kSecurityPrefixEqualityBytes = 67108864U;
static_assert(kSecurityPrefixTableBytes * (kSecurityPrefixEntries - 1U) / 2U < kSecurityPrefixEqualityBytes);

struct SecurityTablePrefixReceipt {
    std::size_t table_bytes{};
    std::size_t root_offset{};
    std::size_t entry_count{};
    std::size_t descriptor_bytes{};
    std::size_t ace_count{};
    std::size_t equality_bytes{};
    std::array<InnerSecurityDescriptorReceipt, kSecurityPrefixEntries> entries{};
    // Entire exact table prefix consistency only, not authentication.
    Hash legacy_consistency{};
};

namespace security_prefix_detail {
struct DescriptorExtent {
    std::size_t offset{};
    std::size_t size{};
};

// Equal length and matching consistency digests are only a shortlist.
// Charge complete prospective byte equality even if the comparison ends
// early. Equal digest alone never establishes descriptor identity.
[[nodiscard]] inline bool equal_descriptor(View left, const Hash& left_digest, View right, const Hash& right_digest,
                                           std::size_t& charge) {
    if (left.size() != right.size() || left_digest != right_digest)
        return false;
    require(charge <= kSecurityPrefixEqualityBytes && left.size() <= kSecurityPrefixEqualityBytes - charge,
            "security prefix equality budget");
    charge += left.size();
    return std::ranges::equal(left, right);
}
}  // namespace security_prefix_detail

[[nodiscard]] inline SecurityTablePrefixReceipt observe_security_table_prefix(View metadata) {
    using namespace security_prefix_detail;
    constexpr std::size_t header = 8U;
    require(metadata.size() >= 16U && metadata.size() <= kSecurityPrefixMetadataBytes,
            "security prefix metadata extent");
    const auto table64 = get(metadata, 0U, 4U);
    const auto count64 = get(metadata, 4U, 4U);
    require(table64 >= header && table64 <= kSecurityPrefixTableBytes && table64 <= metadata.size() - 8U,
            "security prefix table extent");
    require(table64 % 8U == 0U, "security prefix table alignment");
    require(count64 <= kSecurityPrefixEntries && count64 <= (table64 - header) / 8U, "security prefix count");
    const auto table = static_cast<std::size_t>(table64);
    const auto count = static_cast<std::size_t>(count64);
    require(count != 0U || table == header, "security prefix empty geometry");

    // Complete length-array and extent closure first. No inner descriptor
    // observer, digest or successor before this entire geometry is admitted.
    const std::size_t array_end = header + count * 8U;
    std::size_t cursor = array_end;
    std::array<DescriptorExtent, kSecurityPrefixEntries> extents{};
    for (std::size_t i = 0U; i < count; ++i) {
        const auto length = get(metadata, header + i * 8U, 8U);
        require(length >= 20U && length <= kInnerSecurityDescriptorBytes && length % 4U == 0U,
                "security prefix descriptor length");
        require(cursor <= table && length <= table - cursor, "security prefix descriptor extent");
        const auto size = static_cast<std::size_t>(length);
        extents[i] = {cursor, size};
        cursor += size;
    }
    require(cursor == table, "security prefix descriptor closure");

    SecurityTablePrefixReceipt result{};
    result.table_bytes = table;
    result.root_offset = table;
    result.entry_count = count;
    result.descriptor_bytes = table - array_end;
    for (std::size_t i = 0U; i < count; ++i) {
        const auto extent = extents[i];
        const auto descriptor = metadata.subspan(extent.offset, extent.size);
        const auto observed = observe_inner_security_descriptor(descriptor);
        require(observed.bytes == extent.size && observed.dacl_aces <= kInnerSecurityAceCount &&
                    observed.sacl_aces <= kInnerSecurityAceCount - observed.dacl_aces,
                "security prefix inner receipt");
        const auto aces = observed.dacl_aces + observed.sacl_aces;
        require(result.ace_count <= kSecurityPrefixAceCount && aces <= kSecurityPrefixAceCount - result.ace_count,
                "security prefix aggregate ACE budget");
        result.ace_count += aces;
        result.entries[i] = observed;
    }

    // Narrow bytewise single-instancing only; different encodings (including
    // different component orders) are not claimed semantically distinct.
    for (std::size_t i = 0U; i < count; ++i) {
        for (std::size_t j = 0U; j < i; ++j) {
            const auto left = extents[i];
            const auto right = extents[j];
            require(!equal_descriptor(metadata.subspan(left.offset, left.size), result.entries[i].legacy_consistency,
                                      metadata.subspan(right.offset, right.size), result.entries[j].legacy_consistency,
                                      result.equality_bytes),
                    "security prefix duplicate descriptor");
        }
    }
    result.legacy_consistency = legacy_sha1(metadata.first(table));
    return result;
}
}  // namespace flitz::research::wim

#include "wim_security_table_prefix.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace w = flitz::research::wim;
namespace {
using Bytes = std::vector<w::Byte>;

void require(bool accepted) {
    if (!accepted)
        throw std::runtime_error("security table prefix fixture");
}

unsigned nibble(char value) {
    if (value >= '0' && value <= '9')
        return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f')
        return static_cast<unsigned>(value - 'a') + 10U;
    throw std::runtime_error("security table prefix hex");
}

Bytes unhex(std::string_view text) {
    require(text.size() % 2U == 0U && text.size() / 2U <= w::kSecurityPrefixTableBytes + 8U);
    Bytes value(text.size() / 2U);
    for (std::size_t i = 0U; i < value.size(); ++i)
        value[i] = static_cast<w::Byte>((nibble(text[i * 2U]) << 4U) | nibble(text[i * 2U + 1U]));
    return value;
}

void put(Bytes& body, std::size_t at, std::size_t width, std::uint64_t value) {
    require(width > 0U && width <= 8U && at <= body.size() && width <= body.size() - at);
    for (std::size_t i = 0U; i < width; ++i)
        body[at + i] = static_cast<w::Byte>(value >> (i * 8U));
}

struct Case {
    std::string_view body;
    std::string_view table_legacy;
    std::size_t table;
    std::size_t count;
    std::size_t first;
    std::size_t second;
    std::size_t aces;
};

// Presealed neutral table-prefix bytes plus eight synthetic trailing zero
// bytes. No claim these are a valid complete directory list or WIM image.
constexpr std::array<Case, 4U> kCases{{
    {
        "08000000000000000000000000000000",
        "29e24643a6328cb4ea893738b89c63b842ce24e7",
        8U,
        0U,
        0U,
        0U,
        0U,
    },
    {
        "780000000100000068000000000000000100048014000000580000000000000060000000010f0000"
        "00000000000000000000000000000000000000000000000000000000000000000000000000000000"
        "00000000000000000000000000000000000000000000000001000000000000000200080000000000"
        "0000000000000000",
        "533c743a5b0a858eaf5c7f0ab90e6b1a4cb89506",
        120U,
        1U,
        104U,
        0U,
        0U,
    },
    {
        "d8000000020000008c0000000000000034000000000000000100148014000000200000002c000000"
        "5c000000010100000000000511010000010100000000000522020000020030000200000002401400"
        "01000000010100000000000555050000110014000100000001010000000000100020000002003000"
        "02000000010014000100000001010000000000053303000000101400890012000101000000000005"
        "44040000010004801400000020000000000000002c00000001010000000000051101000001010000"
        "000000052202000002000800000000000000000000000000",
        "84a027db3b90d98c140954d3902d7310f245c358",
        216U,
        2U,
        140U,
        52U,
        4U,
    },
    {
        "30010000020000008c000000000000008c000000000000000100148014000000200000002c000000"
        "5c000000010100000000000511010000010100000000000522020000020030000200000002401400"
        "01000000010100000000000555050000110014000100000001010000000000100020000002003000"
        "02000000010014000100000001010000000000053303000000101400890012000101000000000005"
        "440400000100148014000000200000005c0000002c00000001010000000000051101000001010000"
        "00000005220200000200300002000000010014000100000001010000000000053303000000101400"
        "89001200010100000000000544040000020030000200000002401400010000000101000000000005"
        "5505000011001400010000000101000000000010002000000000000000000000",
        "8db1e17e7aca89dd5aebdf3ec899a0d7219f99b9",
        304U,
        2U,
        140U,
        140U,
        8U,
    },
}};
constexpr std::string_view kUnaligned =
    "9c000000010000008c000000000000000100148014000000200000002c0000005c00000001010000"
    "00000005110100000101000000000005220200000200300002000000024014000100000001010000"
    "00000005550500001100140001000000010100000000001000200000020030000200000001001400"
    "01000000010100000000000533030000001014008900120001010000000000054404000000000000"
    "00000000";
constexpr std::string_view kDuplicate =
    "30010000020000008c000000000000008c000000000000000100148014000000200000002c000000"
    "5c000000010100000000000511010000010100000000000522020000020030000200000002401400"
    "01000000010100000000000555050000110014000100000001010000000000100020000002003000"
    "02000000010014000100000001010000000000053303000000101400890012000101000000000005"
    "440400000100148014000000200000002c0000005c00000001010000000000051101000001010000"
    "00000005220200000200300002000000024014000100000001010000000000055505000011001400"
    "01000000010100000000001000200000020030000200000001001400010000000101000000000005"
    "3303000000101400890012000101000000000005440400000000000000000000";

void refuses(const Bytes& body, std::string_view reason, std::size_t& refusals) {
    try {
        static_cast<void>(w::observe_security_table_prefix(body));
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == reason);
        ++refusals;
        return;
    }
    throw std::runtime_error("security table prefix accepted hostile fixture");
}

struct Mutation {
    std::size_t offset;
    std::size_t width;
    std::uint64_t value;
    std::string_view reason;
};

constexpr std::array<Mutation, 15U> kRefusals{{
    {0U, 4U, 4U, "security prefix table extent"},
    {0U, 4U, 224U, "security prefix table extent"},
    {0U, 4U, 1048584U, "security prefix table extent"},
    {0U, 4U, 16U, "security prefix count"},
    {0U, 4U, 8U, "security prefix count"},
    {4U, 4U, 129U, "security prefix count"},
    {4U, 4U, 0xffffffffU, "security prefix count"},
    {4U, 4U, 0U, "security prefix empty geometry"},
    {8U, 8U, 0U, "security prefix descriptor length"},
    {8U, 8U, 19U, "security prefix descriptor length"},
    {8U, 8U, 65540U, "security prefix descriptor length"},
    {8U, 8U, 21U, "security prefix descriptor length"},
    {8U, 8U, UINT64_MAX, "security prefix descriptor length"},
    {8U, 8U, 144U, "security prefix descriptor extent"},
    {8U, 8U, 136U, "security prefix descriptor closure"},
}};

Bytes dacl_descriptor(std::size_t count, std::size_t owner_count, std::uint32_t marker) {
    require(owner_count > 0U && owner_count <= 15U && count <= 4096U);
    const auto owner_bytes = 8U + owner_count * 4U;
    const auto group_at = 20U + owner_bytes;
    const auto acl_at = group_at + 8U;
    const auto acl_bytes = 8U + count * 16U;
    const auto total = acl_at + acl_bytes;
    require(total <= w::kInnerSecurityDescriptorBytes && acl_bytes <= 65532U);
    Bytes body(total, 0U);
    body[0U] = 1U;
    put(body, 2U, 2U, 0x8004U);
    put(body, 4U, 4U, 20U);
    put(body, 8U, 4U, group_at);
    put(body, 16U, 4U, acl_at);
    body[20U] = 1U;
    body[21U] = static_cast<w::Byte>(owner_count);
    put(body, 28U, 4U, marker);
    body[group_at] = 1U;
    body[acl_at] = 2U;
    put(body, acl_at + 2U, 2U, acl_bytes);
    put(body, acl_at + 4U, 2U, count);
    for (std::size_t i = 0U; i < count; ++i) {
        const auto ace_at = acl_at + 8U + i * 16U;
        body[ace_at] = static_cast<w::Byte>(i % 2U);
        put(body, ace_at + 2U, 2U, 16U);
        body[ace_at + 8U] = 1U;
    }
    return body;
}

Bytes prefix(const std::vector<Bytes>& entries) {
    require(entries.size() <= w::kSecurityPrefixEntries);
    auto total = 8U + 8U * entries.size();
    for (const auto& entry : entries) {
        require(total <= w::kSecurityPrefixTableBytes && entry.size() <= w::kSecurityPrefixTableBytes - total);
        total += entry.size();
    }
    require(total % 8U == 0U);
    Bytes body(total + 8U, 0U);
    put(body, 0U, 4U, total);
    put(body, 4U, 4U, entries.size());
    auto cursor = 8U + 8U * entries.size();
    for (std::size_t i = 0U; i < entries.size(); ++i) {
        put(body, 8U + i * 8U, 8U, entries[i].size());
        std::ranges::copy(entries[i], body.begin() + static_cast<std::ptrdiff_t>(cursor));
        cursor += entries[i].size();
    }
    require(cursor == total);
    return body;
}

void check_prefix(const Case& fixture) {
    const auto body = unhex(fixture.body);
    const auto receipt = w::observe_security_table_prefix(body);
    const auto digest = unhex(fixture.table_legacy);
    require(receipt.table_bytes == fixture.table && receipt.root_offset == fixture.table &&
            receipt.entry_count == fixture.count && receipt.descriptor_bytes == fixture.first + fixture.second &&
            receipt.ace_count == fixture.aces && receipt.entries[0U].bytes == fixture.first &&
            receipt.entries[1U].bytes == fixture.second && std::ranges::equal(digest, receipt.legacy_consistency));
    require(body.size() == fixture.table + 8U);
}

}  // namespace

int main() {
    for (const auto& fixture : kCases)
        check_prefix(fixture);
    const auto two = unhex(kCases[2U].body);
    std::size_t refusals = 0U;
    for (const auto& mutation : kRefusals) {
        auto body = two;
        put(body, mutation.offset, mutation.width, mutation.value);
        refuses(body, mutation.reason, refusals);
    }
    refuses(unhex(kUnaligned), "security prefix table alignment", refusals);
    refuses(unhex(kDuplicate), "security prefix duplicate descriptor", refusals);
    refuses(Bytes(15U, 0U), "security prefix metadata extent", refusals);
    {
        auto body = two;
        body[24U] = 2U;
        refuses(body, "inner security descriptor header", refusals);
        put(body, 8U, 8U, 136U);
        refuses(body, "security prefix descriptor closure", refusals);
    }
    {
        auto body = two;
        body.resize(body.size() + 8U, 0U);
        put(body, 0U, 4U, 224U);
        refuses(body, "security prefix descriptor closure", refusals);
    }
    {
        auto body = two;
        put(body, 0U, 4U, 208U);
        refuses(body, "security prefix descriptor extent", refusals);
    }
    {
        // Exactly 1 MiB table: 15 * 65536 + 65400 descriptor bytes,
        // eight-byte header and sixteen 64-bit length entries.
        std::vector<Bytes> entries;
        for (std::uint32_t i = 0U; i < 15U; ++i)
            entries.push_back(dacl_descriptor(4093U, 1U, i));
        entries.push_back(dacl_descriptor(4084U, 3U, 15U));
        auto body = prefix(entries);
        const auto receipt = w::observe_security_table_prefix(body);
        require(receipt.table_bytes == 1048576U && receipt.root_offset == 1048576U && receipt.entry_count == 16U &&
                receipt.descriptor_bytes == 1048440U && receipt.ace_count == 65479U);
        body.resize(body.size() + 8U, 0U);
        put(body, 0U, 4U, 1048584U);
        refuses(body, "security prefix table extent", refusals);
    }
    {
        // Exactly 128 entries: distinct opaque synthetic owner subauthority.
        std::vector<Bytes> entries;
        const auto empty = Bytes(two.begin() + 164, two.begin() + 216);
        require(empty.size() == 52U);
        for (std::uint32_t i = 0U; i < 128U; ++i) {
            auto descriptor = empty;
            put(descriptor, 28U, 4U, i);
            entries.push_back(descriptor);
        }
        const auto body = prefix(entries);
        const auto receipt = w::observe_security_table_prefix(body);
        require(receipt.entry_count == 128U && receipt.table_bytes == 7688U && receipt.descriptor_bytes == 6656U &&
                receipt.ace_count == 0U);
    }
    {
        auto body = two;
        body.resize(w::kSecurityPrefixMetadataBytes, 0U);
        const auto receipt = w::observe_security_table_prefix(body);
        require(receipt.root_offset == 216U && receipt.entry_count == 2U);
        body.push_back(0U);
        refuses(body, "security prefix metadata extent", refusals);
    }
    std::size_t comparisons = 0U;
    {
        // Exact synthetic same-digest shortlist controls, not actual SHA1
        // collision or authority. Equality must still compare full bytes.
        const auto raw = unhex(kCases[3U].body);
        const auto left = w::View(raw).subspan(24U, 140U);
        const auto right = w::View(raw).subspan(164U, 140U);
        const w::Hash same{};
        auto different = same;
        different[0U] = 1U;
        std::size_t charge = 0U;
        require(!w::security_prefix_detail::equal_descriptor(left, same, right, same, charge) && charge == 140U);
        ++comparisons;
        require(w::security_prefix_detail::equal_descriptor(left, same, left, same, charge) && charge == 280U);
        ++comparisons;
        require(!w::security_prefix_detail::equal_descriptor(left, same, right, different, charge) && charge == 280U);
        ++comparisons;
        charge = w::kSecurityPrefixEqualityBytes - 139U;
        try {
            static_cast<void>(w::security_prefix_detail::equal_descriptor(left, same, right, same, charge));
        } catch (const w::Refusal& error) {
            require(std::string_view(error.what()) == "security prefix equality budget" &&
                    charge == w::kSecurityPrefixEqualityBytes - 139U);
            ++comparisons;
        }
    }
    require(refusals == 24U && comparisons == 4U);
    std::puts("WIM_SECURITY_TABLE_PREFIX_R1=PASS neutral=4 max_table=1048576 max_entries=128 max_metadata=16777216 "
              "max_table_aces=65479 directed_refusals=24 equality_controls=4 dentry=NO acl_apply=NO output=NO");
    return 0;
}

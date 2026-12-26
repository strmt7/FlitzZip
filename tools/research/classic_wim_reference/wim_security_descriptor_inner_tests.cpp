#include "wim_security_descriptor_inner.hpp"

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
        throw std::runtime_error("inner security descriptor fixture");
}

unsigned nibble(char value) {
    if (value >= '0' && value <= '9')
        return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f')
        return static_cast<unsigned>(value - 'a') + 10U;
    throw std::runtime_error("inner security descriptor hex");
}

Bytes unhex(std::string_view text) {
    require(text.size() % 2U == 0U && text.size() / 2U <= w::kInnerSecurityDescriptorBytes);
    Bytes result(text.size() / 2U);
    for (std::size_t i = 0U; i < result.size(); ++i)
        result[i] = static_cast<w::Byte>((nibble(text[i * 2U]) << 4U) | nibble(text[i * 2U + 1U]));
    return result;
}

void put(Bytes& body, std::size_t at, std::size_t width, std::uint32_t value) {
    require(width > 0U && width <= 4U && at <= body.size() && width <= body.size() - at);
    for (std::size_t i = 0U; i < width; ++i)
        body[at + i] = static_cast<w::Byte>(value >> (i * 8U));
}

struct Case {
    std::string_view body;
    std::string_view legacy;
};

// Fixed, presealed original neutral bytes. No user or vendor security data.
// All 24 independent component orders use the same opaque component bodies.
constexpr std::array<Case, 24U> kOrders{{
    {
        "0100148014000000200000002c0000005c0000000101000000000005110100000101000000000005"
        "22020000020030000200000002401400010000000101000000000005550500001100140001000000"
        "01010000000000100020000002003000020000000100140001000000010100000000000533030000"
        "0010140089001200010100000000000544040000",
        "1d87cc95efbbd28824901aade2f34b5bc9e32e5d",
    },
    {
        "0100148014000000200000005c0000002c0000000101000000000005110100000101000000000005"
        "22020000020030000200000001001400010000000101000000000005330300000010140089001200"
        "01010000000000054404000002003000020000000240140001000000010100000000000555050000"
        "1100140001000000010100000000001000200000",
        "2ba89b54487e4dac3f5036d328a76a94e37ad42f",
    },
    {
        "010014801400000050000000200000005c0000000101000000000005110100000200300002000000"
        "02401400010000000101000000000005550500001100140001000000010100000000001000200000"
        "01010000000000052202000002003000020000000100140001000000010100000000000533030000"
        "0010140089001200010100000000000544040000",
        "0546cc151855b30f447f4dd900c442cf05278073",
    },
    {
        "01001480140000008000000020000000500000000101000000000005110100000200300002000000"
        "02401400010000000101000000000005550500001100140001000000010100000000001000200000"
        "02003000020000000100140001000000010100000000000533030000001014008900120001010000"
        "0000000544040000010100000000000522020000",
        "1a5da5659744f6bed027d0773f154640b6faf10a",
    },
    {
        "0100148014000000500000005c000000200000000101000000000005110100000200300002000000"
        "01001400010000000101000000000005330300000010140089001200010100000000000544040000"
        "01010000000000052202000002003000020000000240140001000000010100000000000555050000"
        "1100140001000000010100000000001000200000",
        "2319a5a9626888c9cdccd716745a7b5520815466",
    },
    {
        "01001480140000008000000050000000200000000101000000000005110100000200300002000000"
        "01001400010000000101000000000005330300000010140089001200010100000000000544040000"
        "02003000020000000240140001000000010100000000000555050000110014000100000001010000"
        "0000001000200000010100000000000522020000",
        "2a8b3b41234bfeba0b8598d89386fa86494964cf",
    },
    {
        "0100148020000000140000002c0000005c0000000101000000000005220200000101000000000005"
        "11010000020030000200000002401400010000000101000000000005550500001100140001000000"
        "01010000000000100020000002003000020000000100140001000000010100000000000533030000"
        "0010140089001200010100000000000544040000",
        "82c4c470d94b2bc30a9a58e3aa9fbe7702d7f6f9",
    },
    {
        "0100148020000000140000005c0000002c0000000101000000000005220200000101000000000005"
        "11010000020030000200000001001400010000000101000000000005330300000010140089001200"
        "01010000000000054404000002003000020000000240140001000000010100000000000555050000"
        "1100140001000000010100000000001000200000",
        "9604562bf5fe2c17c5d1fb12e16e2a2d9a5c3aaf",
    },
    {
        "010014805000000014000000200000005c0000000101000000000005220200000200300002000000"
        "02401400010000000101000000000005550500001100140001000000010100000000001000200000"
        "01010000000000051101000002003000020000000100140001000000010100000000000533030000"
        "0010140089001200010100000000000544040000",
        "8cc9f3bef81cc9cb19731c0ade1d0c8511b92c73",
    },
    {
        "01001480800000001400000020000000500000000101000000000005220200000200300002000000"
        "02401400010000000101000000000005550500001100140001000000010100000000001000200000"
        "02003000020000000100140001000000010100000000000533030000001014008900120001010000"
        "0000000544040000010100000000000511010000",
        "c3b57bae0f0b57353912f5f2d276002f8730bbe0",
    },
    {
        "0100148050000000140000005c000000200000000101000000000005220200000200300002000000"
        "01001400010000000101000000000005330300000010140089001200010100000000000544040000"
        "01010000000000051101000002003000020000000240140001000000010100000000000555050000"
        "1100140001000000010100000000001000200000",
        "9c022dddbb8039d581386d5d1ee276871b5fe46e",
    },
    {
        "01001480800000001400000050000000200000000101000000000005220200000200300002000000"
        "01001400010000000101000000000005330300000010140089001200010100000000000544040000"
        "02003000020000000240140001000000010100000000000555050000110014000100000001010000"
        "0000001000200000010100000000000511010000",
        "cb34e19d062d1a14fceef2b16b66a73eb6f3f3f2",
    },
    {
        "010014804400000050000000140000005c0000000200300002000000024014000100000001010000"
        "00000005550500001100140001000000010100000000001000200000010100000000000511010000"
        "01010000000000052202000002003000020000000100140001000000010100000000000533030000"
        "0010140089001200010100000000000544040000",
        "1e552ae84629a7981fb87f7807b5bdb0c489928d",
    },
    {
        "01001480440000008000000014000000500000000200300002000000024014000100000001010000"
        "00000005550500001100140001000000010100000000001000200000010100000000000511010000"
        "02003000020000000100140001000000010100000000000533030000001014008900120001010000"
        "0000000544040000010100000000000522020000",
        "7fe49430beb1c2a98462792cee095ab38cb8e72c",
    },
    {
        "010014805000000044000000140000005c0000000200300002000000024014000100000001010000"
        "00000005550500001100140001000000010100000000001000200000010100000000000522020000"
        "01010000000000051101000002003000020000000100140001000000010100000000000533030000"
        "0010140089001200010100000000000544040000",
        "68890e96d7f560354f77f5bc4d77f393c78e759d",
    },
    {
        "01001480800000004400000014000000500000000200300002000000024014000100000001010000"
        "00000005550500001100140001000000010100000000001000200000010100000000000522020000"
        "02003000020000000100140001000000010100000000000533030000001014008900120001010000"
        "0000000544040000010100000000000511010000",
        "98fe3e0ed6c17e648e6288b7d29ae289665e86f5",
    },
    {
        "01001480740000008000000014000000440000000200300002000000024014000100000001010000"
        "00000005550500001100140001000000010100000000001000200000020030000200000001001400"
        "01000000010100000000000533030000001014008900120001010000000000054404000001010000"
        "0000000511010000010100000000000522020000",
        "5fe13c6d12b58b4bd4825da54155575d91a009c4",
    },
    {
        "01001480800000007400000014000000440000000200300002000000024014000100000001010000"
        "00000005550500001100140001000000010100000000001000200000020030000200000001001400"
        "01000000010100000000000533030000001014008900120001010000000000054404000001010000"
        "0000000522020000010100000000000511010000",
        "a5ff310db0d1702ce1c05d5e5568e55a4d1c4437",
    },
    {
        "0100148044000000500000005c000000140000000200300002000000010014000100000001010000"
        "00000005330300000010140089001200010100000000000544040000010100000000000511010000"
        "01010000000000052202000002003000020000000240140001000000010100000000000555050000"
        "1100140001000000010100000000001000200000",
        "fecc1fe980e272efb64d4c6ede7270cedd3a4761",
    },
    {
        "01001480440000008000000050000000140000000200300002000000010014000100000001010000"
        "00000005330300000010140089001200010100000000000544040000010100000000000511010000"
        "02003000020000000240140001000000010100000000000555050000110014000100000001010000"
        "0000001000200000010100000000000522020000",
        "b4eb3bbde8490531d7e8ff6c5216a2802b9f9218",
    },
    {
        "0100148050000000440000005c000000140000000200300002000000010014000100000001010000"
        "00000005330300000010140089001200010100000000000544040000010100000000000522020000"
        "01010000000000051101000002003000020000000240140001000000010100000000000555050000"
        "1100140001000000010100000000001000200000",
        "f672bb34973b15f5ef61d553dba912a01544777f",
    },
    {
        "01001480800000004400000050000000140000000200300002000000010014000100000001010000"
        "00000005330300000010140089001200010100000000000544040000010100000000000522020000"
        "02003000020000000240140001000000010100000000000555050000110014000100000001010000"
        "0000001000200000010100000000000511010000",
        "2c6854b93c483132fe7e12dc49d6c6efb8271ca2",
    },
    {
        "01001480740000008000000044000000140000000200300002000000010014000100000001010000"
        "00000005330300000010140089001200010100000000000544040000020030000200000002401400"
        "01000000010100000000000555050000110014000100000001010000000000100020000001010000"
        "0000000511010000010100000000000522020000",
        "17b96a894ad267e1c785b8591f453172bb3a5221",
    },
    {
        "01001480800000007400000044000000140000000200300002000000010014000100000001010000"
        "00000005330300000010140089001200010100000000000544040000020030000200000002401400"
        "01000000010100000000000555050000110014000100000001010000000000100020000001010000"
        "0000000522020000010100000000000511010000",
        "585eb56c15b9890e4446e02281fc4baa229c5c65",
    },
}};
constexpr Case kEmpty{
    "010004801400000020000000000000002c0000000101000000000005110100000101000000000005"
    "220200000200080000000000",
    "3034ddfa9f10a7fad4ab5263fd74d4455ff20d3f",
};

void check_digest(const w::InnerSecurityDescriptorReceipt& receipt, std::string_view wanted) {
    const auto bytes = unhex(wanted);
    require(bytes.size() == receipt.legacy_consistency.size() && std::ranges::equal(bytes, receipt.legacy_consistency));
}

void check_full(const w::InnerSecurityDescriptorReceipt& r) {
    require(r.bytes == 140U && r.owner_bytes == 12U && r.group_bytes == 12U && r.dacl_bytes == 48U &&
            r.sacl_bytes == 48U && r.dacl_aces == 2U && r.sacl_aces == 2U && r.allow_aces == 1U && r.deny_aces == 1U &&
            r.audit_aces == 1U && r.mandatory_label_aces == 1U);
}

void refuses(const Bytes& body, std::string_view reason, std::size_t& refusals) {
    const auto before = body;
    try {
        static_cast<void>(w::observe_inner_security_descriptor(body));
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == reason && body == before);
        ++refusals;
        return;
    }
    throw std::runtime_error("inner security descriptor accepted hostile fixture");
}

struct Mutation {
    std::size_t offset;
    std::size_t width;
    std::uint32_t value;
    std::string_view reason;
};

// The first neutral case is owner20/group32/SACL44/DACL92.
// SACL audit52/label72; DACL allow100/deny120. All synthetic.
constexpr std::array<Mutation, 44U> kFullRefusals{{
    {0U, 1U, 2U, "inner security descriptor header"},
    {1U, 1U, 1U, "inner security descriptor header"},
    {2U, 2U, 0x0014U, "inner security descriptor control"},
    {2U, 2U, 0x8010U, "inner security descriptor control"},
    {2U, 2U, 0x8054U, "inner security descriptor control"},
    {2U, 2U, 0x8094U, "inner security descriptor control"},
    {2U, 2U, 0xc014U, "inner security descriptor control"},
    {4U, 4U, 0U, "inner security absent or null component"},
    {8U, 4U, 0U, "inner security absent or null component"},
    {12U, 4U, 0U, "inner security absent or null component"},
    {16U, 4U, 0U, "inner security absent or null component"},
    {4U, 4U, 16U, "inner security component offset"},
    {8U, 4U, 21U, "inner security component offset"},
    {12U, 4U, 144U, "inner security component offset"},
    {16U, 4U, 0xffffffffU, "inner security component offset"},
    {4U, 4U, 140U, "inner security SID header"},
    {8U, 4U, 20U, "inner security descriptor component closure"},
    {20U, 1U, 2U, "inner security SID header"},
    {21U, 1U, 16U, "inner security SID header"},
    {92U, 1U, 4U, "inner security ACL header"},
    {45U, 1U, 1U, "inner security ACL header"},
    {98U, 2U, 1U, "inner security ACL header"},
    {94U, 2U, 4U, "inner security ACL extent"},
    {46U, 2U, 47U, "inner security ACL extent"},
    {94U, 2U, 52U, "inner security ACL extent"},
    {96U, 2U, 3U, "inner security ACL count"},
    {48U, 2U, 0xffffU, "inner security ACL count"},
    {96U, 2U, 1U, "inner security ACL closure"},
    {102U, 2U, 0U, "inner security ACE extent"},
    {54U, 2U, 15U, "inner security ACE extent"},
    {102U, 2U, 18U, "inner security ACE extent"},
    {122U, 2U, 24U, "inner security ACE extent"},
    {100U, 1U, 5U, "inner security ACE role or type"},
    {120U, 1U, 2U, "inner security ACE role or type"},
    {52U, 1U, 0U, "inner security ACE role or type"},
    {101U, 1U, 0x20U, "inner security ordinary ACE flags"},
    {53U, 1U, 0U, "inner security audit flags"},
    {53U, 1U, 0x60U, "inner security audit flags"},
    {73U, 1U, 0x40U, "inner security ordinary ACE flags"},
    {108U, 1U, 2U, "inner security SID header"},
    {109U, 1U, 0U, "inner security ACE SID closure"},
    {109U, 1U, 2U, "inner security SID extent"},
    {76U, 4U, 8U, "inner security mandatory label mask"},
    {76U, 4U, 0U, "inner security mandatory label mask"},
}};

Bytes maximal_sid() {
    Bytes value(104U, 0U);
    value[0U] = 1U;
    put(value, 2U, 2U, 0x8004U);
    put(value, 4U, 4U, 20U);
    put(value, 8U, 4U, 88U);
    put(value, 16U, 4U, 96U);
    value[20U] = 1U;
    value[21U] = 15U;
    value[88U] = 1U;
    value[96U] = 2U;
    put(value, 98U, 2U, 8U);
    return value;
}

Bytes maximal_body() {
    constexpr std::size_t count = 4093U;
    constexpr std::size_t acl_bytes = 8U + count * 16U;
    static_assert(20U + 12U + 8U + acl_bytes == 65536U);
    Bytes value(w::kInnerSecurityDescriptorBytes, 0U);
    value[0U] = 1U;
    put(value, 2U, 2U, 0x8004U);
    put(value, 4U, 4U, 20U);
    put(value, 8U, 4U, 32U);
    put(value, 16U, 4U, 40U);
    value[20U] = 1U;
    value[21U] = 1U;
    value[32U] = 1U;
    value[40U] = 2U;
    put(value, 42U, 2U, static_cast<std::uint32_t>(acl_bytes));
    put(value, 44U, 2U, static_cast<std::uint32_t>(count));
    for (std::size_t i = 0U; i < count; ++i) {
        const auto at = 48U + i * 16U;
        value[at] = static_cast<w::Byte>(i % 2U);
        put(value, at + 2U, 2U, 16U);
        value[at + 8U] = 1U;
        // An opaque zero-subauthority SID occupies exactly eight bytes.
    }
    return value;
}

void check_control_geometry(const Bytes& full, const Bytes& empty, std::size_t& accepted, std::size_t& refused) {
    // Independent finite bit enumeration. Present SACL: SR, DP and SP
    // fixed; eight other admitted flags may vary. Absent SACL: the
    // four SACL-specific flags must be clear, and five others may vary.
    for (std::uint32_t control = 0U; control <= 0xffffU; ++control) {
        const auto permitted = (control & 0x43c0U) == 0U && (control & 0x8004U) == 0x8004U;
        const bool full_valid = permitted && (control & 0x10U) != 0U;
        const bool empty_valid = permitted && (control & 0x2830U) == 0U;
        for (const bool with_sacl : {false, true}) {
            auto body = with_sacl ? full : empty;
            put(body, 2U, 2U, control);
            const bool valid = with_sacl ? full_valid : empty_valid;
            try {
                const auto r = w::observe_inner_security_descriptor(body);
                require(valid && r.sacl_bytes == (with_sacl ? 48U : 0U));
                ++accepted;
            } catch (const w::Refusal& error) {
                const auto reason = std::string_view(error.what());
                require(!valid && (reason == "inner security descriptor control" ||
                                   reason == "inner security absent or null component"));
                ++refused;
            }
        }
    }
}

}  // namespace

int main() {
    for (const auto& fixture : kOrders) {
        const auto body = unhex(fixture.body);
        const auto before = body;
        const auto receipt = w::observe_inner_security_descriptor(body);
        check_full(receipt);
        check_digest(receipt, fixture.legacy);
        require(body == before && w::observe_inner_security_descriptor(body) == receipt);
    }
    const auto empty = unhex(kEmpty.body);
    const auto empty_receipt = w::observe_inner_security_descriptor(empty);
    require(empty_receipt.bytes == 52U && empty_receipt.owner_bytes == 12U && empty_receipt.group_bytes == 12U &&
            empty_receipt.dacl_bytes == 8U && empty_receipt.sacl_bytes == 0U && empty_receipt.dacl_aces == 0U &&
            empty_receipt.sacl_aces == 0U);
    check_digest(empty_receipt, kEmpty.legacy);
    auto both_empty = empty;
    both_empty.resize(60U, 0U);
    put(both_empty, 2U, 2U, 0x8014U);
    put(both_empty, 12U, 4U, 52U);
    both_empty[52U] = 2U;
    put(both_empty, 54U, 2U, 8U);
    const auto both_empty_receipt = w::observe_inner_security_descriptor(both_empty);
    require(both_empty_receipt.sacl_bytes == 8U && both_empty_receipt.dacl_bytes == 8U &&
            both_empty_receipt.sacl_aces == 0U && both_empty_receipt.dacl_aces == 0U);

    auto long_sid = maximal_sid();
    const auto long_receipt = w::observe_inner_security_descriptor(long_sid);
    require(long_receipt.bytes == 104U && long_receipt.owner_bytes == 68U && long_receipt.group_bytes == 8U);
    const auto large = maximal_body();
    const auto large_receipt = w::observe_inner_security_descriptor(large);
    require(large_receipt.bytes == 65536U && large_receipt.dacl_bytes == 65496U && large_receipt.dacl_aces == 4093U &&
            large_receipt.allow_aces == 2047U && large_receipt.deny_aces == 2046U && large_receipt.group_bytes == 8U);

    const auto full = unhex(kOrders.front().body);
    std::size_t labels = 0U;
    for (std::uint32_t rid = 0U; rid <= 0x5000U; rid += 0x1000U) {
        for (std::uint32_t mask = 1U; mask <= 7U; ++mask) {
            for (std::uint32_t flags = 0U; flags <= 0x1fU; ++flags) {
                auto body = full;
                put(body, 73U, 1U, flags);
                put(body, 76U, 4U, mask);
                put(body, 88U, 4U, rid);
                check_full(w::observe_inner_security_descriptor(body));
                ++labels;
            }
        }
    }

    std::size_t refusals = 0U;
    for (const auto& mutation : kFullRefusals) {
        auto body = full;
        put(body, mutation.offset, mutation.width, mutation.value);
        refuses(body, mutation.reason, refusals);
    }
    for (const std::uint32_t flag : {0x20U, 0x0800U, 0x2000U}) {
        auto body = empty;
        put(body, 2U, 2U, 0x8004U | flag);
        refuses(body, "inner security absent or null component", refusals);
    }
    {
        auto body = empty;
        put(body, 12U, 4U, 44U);
        refuses(body, "inner security absent or null component", refusals);
    }
    {
        auto body = full;
        body[21U] = 3U;
        put(body, 8U, 4U, 24U);
        body[24U] = 1U;
        body[25U] = 0U;
        refuses(body, "inner security descriptor component closure", refusals);
    }
    {
        auto body = full;
        body.insert(body.begin() + 20, 4U, 0U);
        for (const std::size_t field : {4U, 8U, 12U, 16U})
            put(body, field, 4U, static_cast<std::uint32_t>(w::get(full, field, 4U) + 4U));
        refuses(body, "inner security descriptor component closure", refusals);
    }
    {
        auto body = full;
        body.resize(body.size() + 4U);
        refuses(body, "inner security descriptor trailing bytes", refusals);
    }
    {
        auto body = full;
        put(body, 4U, 4U, 132U);
        body[132U] = 1U;
        body[133U] = 15U;
        refuses(body, "inner security SID extent", refusals);
    }
    {
        auto body = full;
        put(body, 102U, 2U, 40U);
        body[109U] = 6U;
        refuses(body, "inner security ACE header", refusals);
    }
    {
        auto body = full;
        body[87U] = 5U;
        refuses(body, "inner security mandatory label SID", refusals);
    }
    {
        auto body = full;
        put(body, 88U, 4U, 0x1001U);
        refuses(body, "inner security mandatory label RID", refusals);
    }
    {
        auto body = full;
        body[52U] = 0x11U;
        body[53U] = 0U;
        body[67U] = 16U;
        put(body, 68U, 4U, 0x1000U);
        refuses(body, "inner security duplicate mandatory label", refusals);
    }
    long_sid[21U] = 16U;
    refuses(long_sid, "inner security SID header", refusals);
    refuses(Bytes{}, "inner security descriptor extent", refusals);
    refuses(Bytes(19U, 0U), "inner security descriptor extent", refusals);
    {
        auto body = large;
        body.push_back(0U);
        refuses(body, "inner security descriptor extent", refusals);
        body.resize(65535U);
        refuses(body, "inner security ACL extent", refusals);
        body = large;
        put(body, 44U, 2U, 4097U);
        refuses(body, "inner security ACL count", refusals);
    }
    std::size_t accepted_controls = 0U;
    std::size_t refused_controls = 0U;
    check_control_geometry(full, empty, accepted_controls, refused_controls);
    require(labels == 1344U && refusals == 62U && accepted_controls == 288U && refused_controls == 130784U);
    std::puts("WIM_INNER_SECURITY_DESCRIPTOR_R1=PASS orders=24 empty=2 max_sid=15 max_bytes=65536 max_aces=4093 "
              "label_controls=1344 directed_refusals=62 control_accept=288 control_refuse=130784 "
              "outer=NO acl_apply=NO output=NO");
    return 0;
}

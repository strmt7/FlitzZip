#include "zstd/zstd_prefix_codec.hpp"

#include "test_util.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {

using namespace flitzzip;
using namespace flitzzip_test;

// Purpose: Generate exact deterministic original bytes independently of the prefix codec.
// Inputs: None. Outputs: One 16 KiB arbitrary-byte original.
std::vector<std::byte> prefix_original() {
    std::uint32_t state = 0x31415927U;
    std::vector<std::byte> original(16384U);
    for (auto& byte : original) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<std::byte>(state & 255U);
    }
    return original;
}

// Purpose: Construct an exact changed original with an arbitrary earlier prefix.
// Inputs: Original byte vector. Outputs: Same extent with one deterministic changed segment.
std::vector<std::byte> first_change(const std::vector<std::byte>& original) {
    auto changed = original;
    std::fill(changed.begin() + 7000, changed.begin() + 7128, std::byte{'Q'});
    return changed;
}

// Purpose: Verify a literal independent Zstd 1.6.0 checksummed prefix frame with the pinned product decoder.
// Inputs: Exact independent original, changed original and complete 31-byte frame.
// Outputs: Exact original target bytes without using the product encoder.
TEST_CASE(native_zstd_prefix_independent_frame) {
    constexpr std::array<unsigned char, 31> fixture{0x28, 0xb5, 0x2f, 0xfd, 0x64, 0x00, 0x3f, 0x8d, 0x00, 0x00, 0x10,
                                                    0xb5, 0x51, 0x03, 0x00, 0x25, 0x04, 0xf0, 0xc0, 0xdd, 0xf4, 0xa8,
                                                    0x76, 0x00, 0xe8, 0x19, 0x1b, 0xcd, 0x68, 0x7f, 0x46};
    const auto original = prefix_original();
    const auto target = first_change(original);
    NativePrefixDecoder decoder;
    REQUIRE_EQ(decoder.decode(std::as_bytes(std::span(fixture)), target.size(), original), target);
}

// Purpose: Exercise exclusive context reuse for ordinary and two successive exact prefix frames.
// Inputs: Original and two changed original extents. Outputs: Smaller actual prefix frames and exact independent
// recovery.
TEST_CASE(native_zstd_prefix_two_hop_context_reuse) {
    const auto original = prefix_original();
    const auto first = first_change(original);
    auto second = first;
    std::fill(second.begin() + 12000, second.begin() + 12100, std::byte{'Z'});

    NativePrefixEncoder encoder(22);
    NativePrefixDecoder decoder;
    const auto ordinary = encoder.encode(original);
    const auto independent_first = encoder.encode(first);
    const auto first_frame = encoder.encode(first, original);
    const auto second_frame = encoder.encode(second, first);
    const auto ordinary_again = encoder.encode(original);
    REQUIRE_EQ(ordinary_again, ordinary);
    REQUIRE_TRUE(first_frame.size() < independent_first.size());
    REQUIRE_TRUE(second_frame.size() < independent_first.size());
    const auto recovered_original = decoder.decode(ordinary, original.size());
    REQUIRE_EQ(recovered_original, original);
    const auto recovered_first = decoder.decode(first_frame, first.size(), recovered_original);
    REQUIRE_EQ(recovered_first, first);
    REQUIRE_EQ(decoder.decode(second_frame, second.size(), recovered_first), second);
    REQUIRE_EQ(decoder.decode(ordinary_again, original.size()), original);
    REQUIRE_EQ(decoder.decode(independent_first, first.size()), first);
}

// Purpose: Bind admitted workspace estimates to a complete actual frame owner.
// Inputs: Fixed source extent and native effort. Outputs: Nonzero pinned context/output bounds.
TEST_CASE(native_zstd_prefix_workspace_contract) {
    REQUIRE_TRUE(native_prefix_encode_workspace(22, 16384U) > 16384U);
    REQUIRE_TRUE(native_prefix_decode_workspace(16384U) > 16384U);
}

}  // namespace

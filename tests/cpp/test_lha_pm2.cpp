#include "test_util.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

extern "C" {
#include "../../third_party/lhasa/lib/lha_decoder.h"
}

namespace {

struct Pm2Source {
    std::span<const std::uint8_t> bytes;
    std::size_t position = 0;
    std::size_t calls = 0;
};

std::size_t read_pm2(void* output, std::size_t length, void* context) {
    auto& source = *static_cast<Pm2Source*>(context);
    ++source.calls;
    if (source.position > source.bytes.size() || (output == nullptr && length != 0)) {
        return 0;
    }
    const auto count = std::min(length, source.bytes.size() - source.position);
    if (count != 0) {
        std::copy_n(source.bytes.data() + source.position, count, static_cast<std::uint8_t*>(output));
        source.position += count;
    }
    return count;
}

using Pm2Decoder = std::unique_ptr<LHADecoder, decltype(&lha_decoder_free)>;

Pm2Decoder open_pm2(Pm2Source& source, std::uint64_t length) {
    const auto* type = lha_decoder_for_name("-pm2-");
    REQUIRE_TRUE(type != nullptr);
    Pm2Decoder decoder(lha_decoder_new(type, read_pm2, &source, length), lha_decoder_free);
    REQUIRE_TRUE(decoder != nullptr);
    return decoder;
}

void require_initial_zero_count_refusal(std::span<const std::uint8_t> input) {
    Pm2Source source{input};
    auto decoder = open_pm2(source, 8);
    std::array<std::uint8_t, 9> output{};
    output.fill(0xcc);
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data(), output.size()), 0U);
    REQUIRE_EQ(lha_decoder_get_length(decoder.get()), 0ULL);
    REQUIRE_EQ(decoder->decoder_failed, 1U);
    const auto calls = source.calls;
    REQUIRE_TRUE(calls > 0U);
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data(), output.size()), 0U);
    REQUIRE_EQ(source.calls, calls);
    REQUIRE_TRUE(std::all_of(output.begin(), output.end(), [](auto byte) { return byte == 0xcc; }));
}

void require_pm2_spaces(std::span<const std::uint8_t> input, std::size_t expected) {
    Pm2Source source{input};
    auto decoder = open_pm2(source, expected);
    std::array<std::uint8_t, 4097> output{};
    output.fill(0xcc);
    REQUIRE_TRUE(expected < output.size());
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data(), output.size()), expected);
    REQUIRE_EQ(lha_decoder_get_length(decoder.get()), static_cast<std::uint64_t>(expected));
    REQUIRE_TRUE(std::all_of(output.begin(), output.begin() + static_cast<std::ptrdiff_t>(expected),
                             [](auto byte) { return byte == 0x20; }));
    REQUIRE_TRUE(std::all_of(output.begin() + static_cast<std::ptrdiff_t>(expected), output.end(),
                             [](auto byte) { return byte == 0xcc; }));
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data() + expected, 1), 0U);
}

void require_rebuild_zero_count_refusal(std::span<const std::uint8_t> input, std::size_t prefix) {
    Pm2Source source{input};
    auto decoder = open_pm2(source, prefix + 1U);
    std::array<std::uint8_t, 8194> output{};
    output.fill(0xcc);
    REQUIRE_TRUE(prefix + 1U < output.size());
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data(), output.size()), prefix);
    REQUIRE_EQ(lha_decoder_get_length(decoder.get()), static_cast<std::uint64_t>(prefix));
    REQUIRE_EQ(decoder->decoder_failed, 1U);
    REQUIRE_TRUE(std::all_of(output.begin(), output.begin() + static_cast<std::ptrdiff_t>(prefix),
                             [](auto byte) { return byte == 0x20; }));
    REQUIRE_TRUE(std::all_of(output.begin() + static_cast<std::ptrdiff_t>(prefix), output.end(),
                             [](auto byte) { return byte == 0xcc; }));
    const auto calls = source.calls;
    REQUIRE_TRUE(calls > 0U);
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data() + prefix, 1), 0U);
    REQUIRE_EQ(source.calls, calls);
}

}  // namespace

// Purpose: Refuse every minimum-code-length form of an initial zero code count.
// Inputs: Original tiny MSB-first fields, not an upstream archive or reproducer.
// Outputs: Direct maintained decoder returns zero, sticky failure and unchanged canary.
TEST_CASE(lha_pm2_initial_zero_code_count_is_sticky) {
    for (unsigned int minimum = 0; minimum < 8; ++minimum) {
        // Discarded bit, five zero count bits, three minimum-length bits.
        const std::array<std::uint8_t, 2> input{
            static_cast<std::uint8_t>(minimum >> 1U),
            static_cast<std::uint8_t>((minimum & 1U) << 7U),
        };
        require_initial_zero_count_refusal(input);
    }
    // Known zero count followed by an incomplete minimum length.
    constexpr std::array<std::uint8_t, 1> truncated{0};
    require_initial_zero_count_refusal(truncated);
}

// Purpose: Preserve the two accepted code-count boundaries and an exact final tree boundary.
// Inputs: Single-code tree for literal 0 and copy code 20, both produce spaces.
// Outputs: Exact one/256/4096 byte output and no canary writes or extra declared bytes.
TEST_CASE(lha_pm2_nonzero_code_count_boundaries_preserve_output) {
    constexpr std::array<std::uint8_t, 2> literal{0x04, 0x00};
    constexpr std::array<std::uint8_t, 2> copy{0x74, 0x00};
    require_pm2_spaces(literal, 1);
    require_pm2_spaces(copy, 256);
    require_pm2_spaces(copy, 4096);
}

// Purpose: A later decoded zero count cannot reuse an old tree or emit a new run.
// Inputs: Original count-29 single-code tree, rebuild flag and zero count with every minimum length.
// Outputs: Existing 4096/8192-byte prefix intact, remaining declared byte absent, sticky failure.
TEST_CASE(lha_pm2_zero_count_at_both_code_tree_rebuilds_is_sticky) {
    for (unsigned int minimum = 0; minimum < 8; ++minimum) {
        // Initial nine bits: count 29, minimum zero. At 4096, rebuild bit one.
        const std::array<std::uint8_t, 3> first_rebuild{
            0x74,
            static_cast<std::uint8_t>(0x40U | (minimum >> 2U)),
            static_cast<std::uint8_t>((minimum & 3U) << 6U),
        };
        // At 4096 retain the initial tree; at 8192 rebuild a new zero-count tree.
        const std::array<std::uint8_t, 3> later_rebuild{
            0x74,
            0x20,
            static_cast<std::uint8_t>(minimum << 5U),
        };
        require_rebuild_zero_count_refusal(first_rebuild, 4096);
        require_rebuild_zero_count_refusal(later_rebuild, 8192);
    }
}

#include "core/structured/numeric_decimal.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;

void require_decimal(bool condition, const char* reason) {
    if (!condition) {
        throw std::runtime_error(reason);
    }
}

void check_payload(View source, DecimalPlan plan) {
    const auto payload = encode_decimal_payload(source, plan);
    require_decimal(payload.has_value(), "expected compact decimal research payload");
    Bytes restored(source.size());
    decode_decimal_payload(*payload, plan.width, restored);
    require_decimal(std::ranges::equal(source, restored), "decimal research bitwise restore differs");
}

// Independently specified small wire: codes 12,-34,13,-35 in two
// channels, each channel's signed delta zigzag into one-byte planes.
void check_known_payload() {
    constexpr std::array<double, 4> words{1.2, -3.4, 1.3, -3.5};
    const auto payload = encode_decimal_payload(std::as_bytes(std::span(words)), {8U, 1U, 2U});
    constexpr std::array<std::byte, 11> expected{std::byte{1}, std::byte{1},  std::byte{2}, std::byte{0},
                                                 std::byte{0}, std::byte{0},  std::byte{0}, std::byte{24},
                                                 std::byte{2}, std::byte{67}, std::byte{1}};
    require_decimal(payload && std::ranges::equal(*payload, expected), "decimal known integer-plane bytes differ");
    check_payload(std::as_bytes(std::span(words)), {8U, 1U, 2U});
}

template <typename Float, typename UInt> std::size_t check_exception_words(std::span<const UInt> exceptions) {
    std::vector<UInt> words(1031U);
    for (std::size_t index = 0; index < words.size(); ++index) {
        const auto integer = static_cast<std::int64_t>(index % 209U) - 104;
        words[index] = std::bit_cast<UInt>(static_cast<Float>(static_cast<double>(integer) / 1000.0));
    }
    for (std::size_t index = 0; index < exceptions.size(); ++index) {
        words[index * 19U + 7U] = exceptions[index];
    }
    const auto source = std::as_bytes(std::span(words));
    std::size_t checks = 0;
    for (const auto lag : {1U, 2U, 7U, 11U, 16U}) {
        for (std::size_t tail = 0; tail < sizeof(Float); ++tail) {
            Bytes with_tail(source.begin(), source.end());
            with_tail.resize(source.size() + tail, std::byte{0xAD});
            check_payload(with_tail, {static_cast<std::uint8_t>(sizeof(Float)), 3U, static_cast<std::uint8_t>(lag)});
            ++checks;
        }
    }
    return checks;
}

void check_lag_selection(std::uint8_t lag) {
    std::vector<double> words(4096U);
    for (std::size_t index = 0; index < words.size(); ++index) {
        const auto code = static_cast<std::uint64_t>(index % lag) * 10000U + (index / lag) % 103U;
        words[index] = static_cast<double>(code) / 10.0;
    }
    const std::array samples{std::as_bytes(std::span(words))};
    const auto plans = decimal_candidates(samples);
    require_decimal(plans.size() <= 4U && std::ranges::find(plans, DecimalPlan{8U, 1U, lag}) != plans.end(),
                    "decimal correlation screen lost known interleaved geometry");
}

}  // namespace

// Purpose: Exercise exact decimal codes, modular predictors and raw exceptions.
// Inputs: None; synthetic IEEE bits and an independently specified small record.
// Outputs: Throws on any difference, including signed zeros/NaNs/tails, or on
// a failure to decline a representation that would expand its source.
void test_decimal_transforms() {
    check_known_payload();
    constexpr std::array<std::uint64_t, 8> double_exceptions{0x8000000000000000ULL, 0x7FF0000000000000ULL,
                                                             0xFFF0000000000000ULL, 0x7FF8000000000017ULL,
                                                             0x7FF0000000000003ULL, 1U,
                                                             0x3FF0000000000001ULL, 0xFFFFFFFFFFFFFFFFULL};
    constexpr std::array<std::uint32_t, 8> single_exceptions{0x80000000U, 0x7F800000U, 0xFF800000U, 0x7FC00017U,
                                                             0x7F800003U, 1U,          0x3F800001U, 0xFFFFFFFFU};
    auto checks = 1U + check_exception_words<double, std::uint64_t>(double_exceptions) +
                  check_exception_words<float, std::uint32_t>(single_exceptions);
    for (const auto magnitude : {100.0, 1000.0, 1000000.0}) {
        std::array<double, 32> words{};
        for (std::size_t index = 0; index < words.size(); ++index) {
            words[index] = (index % 2U == 0U ? magnitude : -magnitude) + static_cast<double>(index) / 10.0;
        }
        check_payload(std::as_bytes(std::span(words)), {8U, 1U, 3U});
        ++checks;
    }
    std::array<double, 32> large{};
    std::ranges::fill(large, 4503599627370496.0);
    require_decimal(!encode_decimal_payload(std::as_bytes(std::span(large)), {8U, 0U, 1U}),
                    "decimal intermediate exceeded compact extent");
    require_decimal(!encode_decimal_payload(std::as_bytes(std::span(double_exceptions)), {8U, 0U, 1U}),
                    "decimal exception-only input should decline");
    checks += 2U;
    for (const auto lag : {7U, 11U}) {
        check_lag_selection(static_cast<std::uint8_t>(lag));
        ++checks;
    }
    std::cout << "numeric_decimal_exact_checks=" << checks << '\n';
}

}  // namespace flitzzip::research

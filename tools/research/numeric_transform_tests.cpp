#include "core/structured/numeric_transform.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;

void require(bool condition, const char* reason) {
    if (!condition) {
        throw std::runtime_error(reason);
    }
}

// Independent, deliberately slow coordinate oracle for every forward mode.
// The predictor uses explicit byte arithmetic and the permutation addresses
// individual bits instead of the implementation's word and transpose helpers.
Bytes reference_transform(View source, NumericTransform transform) {
    const auto width = transform.width;
    const auto mode = transform.mode;
    const bool bits =
        mode == NumericMode::BitPlane || mode == NumericMode::DeltaBitPlane || mode == NumericMode::XorBitPlane;
    const bool delta = mode == NumericMode::DeltaShuffle || mode == NumericMode::DeltaBitPlane;
    const bool xored = mode == NumericMode::XorShuffle || mode == NumericMode::XorBitPlane;
    auto count = source.size() / width;
    if (bits) {
        count = count / 8U * 8U;
    }
    const auto mask = width == 8U ? ~std::uint64_t{0} : (std::uint64_t{1} << (8U * width)) - 1U;
    const auto sign = std::uint64_t{1} << (8U * width - 1U);
    Bytes result(source.size(), std::byte{0});
    std::uint64_t previous = 0;
    for (std::size_t index = 0; index < count; ++index) {
        std::uint64_t original = 0;
        for (std::size_t lane = 0; lane < width; ++lane) {
            original |= static_cast<std::uint64_t>(source[index * width + lane]) << (lane * 8U);
        }
        auto residual = original;
        if (delta) {
            const auto distance = (original - previous) & mask;
            residual = distance < sign ? distance * 2U : ((mask - distance) * 2U + 1U);
        } else if (xored) {
            residual ^= previous;
        }
        previous = original;
        for (std::size_t lane = 0; lane < width; ++lane) {
            const auto value = static_cast<std::byte>(residual >> (lane * 8U));
            if (bits) {
                for (std::size_t bit = 0; bit < 8U; ++bit) {
                    const auto position = (lane * 8U + bit) * (count / 8U) + index / 8U;
                    if ((static_cast<unsigned>(value) & (1U << bit)) != 0U) {
                        result[position] |= static_cast<std::byte>(1U << (index % 8U));
                    }
                }
            } else {
                result[lane * count + index] = value;
            }
        }
    }
    std::ranges::copy(source.subspan(count * width), result.begin() + static_cast<std::ptrdiff_t>(count * width));
    return result;
}

void test_roundtrip(View source, NumericTransform transform) {
    Bytes encoded(source.size());
    Bytes restored(source.size());
    transform_numeric_bytes(source, encoded, transform);
    require(encoded == reference_transform(source, transform), "numeric forward coordinate oracle differs");
    transform_numeric_bytes(encoded, restored, transform, true);
    require(std::ranges::equal(source, restored), "numeric transform roundtrip differs");
}

}  // namespace

// Purpose: Exercise every research transform on independent byte/bit coordinates.
// Inputs: None; fixtures are deterministic and owned locally.
// Outputs: Throws on any forward-oracle or inverse mismatch; prints test count.
void test_numeric_transforms() {
    constexpr std::array modes{NumericMode::Shuffle,  NumericMode::DeltaShuffle,  NumericMode::XorShuffle,
                               NumericMode::BitPlane, NumericMode::DeltaBitPlane, NumericMode::XorBitPlane};
    std::mt19937_64 random(502941U);
    std::size_t checks = 0;
    for (const auto width : {2U, 4U, 8U}) {
        for (const auto mode : modes) {
            for (std::size_t length = 0; length <= 257U; ++length) {
                Bytes input(length);
                std::ranges::generate(input, [&] { return static_cast<std::byte>(random()); });
                test_roundtrip(input, {mode, static_cast<std::uint8_t>(width)});
                ++checks;
            }
        }
        // Every coordinate in one complete bit group, not just a self-inverse roundtrip.
        Bytes basis(width * 8U);
        for (std::size_t position = 0; position < basis.size() * 8U; ++position) {
            std::ranges::fill(basis, std::byte{0});
            basis[position / 8U] = static_cast<std::byte>(1U << (position % 8U));
            test_roundtrip(basis, {NumericMode::BitPlane, static_cast<std::uint8_t>(width)});
            ++checks;
        }
    }
    // Exercise the large-block tiled path against the independent forward
    // coordinate oracle, including the exact dispatch boundary and a partial
    // final tile/word group. This verifies the original wire ordering, not
    // merely inverse agreement between two tiled functions.
    constexpr std::size_t large_cutoff = 4U * 1024U * 1024U;
    for (const auto width : {2U, 4U, 8U}) {
        for (const auto mode : {NumericMode::BitPlane, NumericMode::DeltaBitPlane, NumericMode::XorBitPlane}) {
            Bytes input(large_cutoff + width * 8U + 3U);
            std::ranges::generate(input, [&] { return static_cast<std::byte>(random()); });
            test_roundtrip(input, {mode, static_cast<std::uint8_t>(width)});
            ++checks;
        }
    }
    for (const auto length : {large_cutoff - 1U, large_cutoff}) {
        Bytes input(length);
        std::ranges::generate(input, [&] { return static_cast<std::byte>(random()); });
        test_roundtrip(input, {NumericMode::DeltaBitPlane, 2U});
        ++checks;
    }
    // Explicit IEEE bit patterns: signed zeros, infinities, multiple NaNs and
    // subnormals. No values are interpreted as floating point by the transform.
    constexpr std::array<std::uint64_t, 8> ieee{0U,
                                                0x8000000000000000ULL,
                                                0x7FF0000000000000ULL,
                                                0xFFF0000000000000ULL,
                                                0x7FF8000000000017ULL,
                                                0x7FF0000000000003ULL,
                                                1U,
                                                0xFFFFFFFFFFFFFFFFULL};
    for (const auto mode : modes) {
        test_roundtrip(std::as_bytes(std::span(ieee)), {mode, 8U});
        ++checks;
    }
    Bytes periodic(32768U);
    Bytes opaque(periodic.size());
    for (std::size_t index = 0; index < periodic.size(); ++index) {
        periodic[index] = index % 2U == 0U ? static_cast<std::byte>(random()) : std::byte{0};
        opaque[index] = static_cast<std::byte>(random());
    }
    require(numeric_lane_information(periodic, 2U) > 0.9, "numeric lane gate rejected strong structure");
    require(numeric_lane_information(opaque, 8U) < 0.12, "numeric lane gate admitted opaque control");
    std::cout << "numeric_transform_coordinate_and_roundtrip_checks=" << checks << '\n';
}

// Purpose: Check internal width-one code streams independently of outer records.
// Inputs: None; deterministic bytes across complete groups and partial tails.
// Outputs: Exact forward coordinate and inverse comparisons for every mode.
void test_numeric_byte_codes() {
    constexpr std::array modes{NumericMode::Shuffle,  NumericMode::DeltaShuffle,  NumericMode::XorShuffle,
                               NumericMode::BitPlane, NumericMode::DeltaBitPlane, NumericMode::XorBitPlane};
    std::mt19937_64 random(91731U);
    std::size_t checks = 0U;
    for (const auto mode : modes) {
        for (std::size_t length = 0U; length <= 257U; ++length) {
            Bytes source(length);
            std::ranges::generate(source, [&] { return static_cast<std::byte>(random()); });
            Bytes transformed(length);
            Bytes restored(length);
            transform_numeric_byte_codes(source, transformed, mode);
            require(transformed == reference_transform(source, {mode, 1U}), "numeric byte-code coordinates differ");
            transform_numeric_byte_codes(transformed, restored, mode, true);
            require(restored == source, "numeric byte-code readback differs");
            ++checks;
        }
    }
    std::cout << "numeric_byte_code_checks=" << checks << '\n';
}

}  // namespace flitzzip::research

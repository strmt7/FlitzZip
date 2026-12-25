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

// Offset every borrowed region inside separately owned buffers. Check the
// complete source and the destination guards in addition to the scalar wire.
void test_roundtrip(View source, NumericTransform transform) {
    constexpr std::byte source_guard{0x91};
    constexpr std::byte encoded_guard{0xc3};
    constexpr std::byte restored_guard{0x6a};
    Bytes input_storage(source.size() + 4U, source_guard);
    Bytes encoded_storage(source.size() + 8U, encoded_guard);
    Bytes restored_storage(source.size() + 12U, restored_guard);
    auto input = std::span(input_storage).subspan(1U, source.size());
    auto encoded = std::span(encoded_storage).subspan(3U, source.size());
    auto restored = std::span(restored_storage).subspan(5U, source.size());
    std::ranges::copy(source, input.begin());
    const auto apply = [transform](View from, std::span<std::byte> to, bool inverse) {
        if (transform.width == 1U) {
            transform_numeric_byte_codes(from, to, transform.mode, inverse);
        } else {
            transform_numeric_bytes(from, to, transform, inverse);
        }
    };
    const auto oracle = reference_transform(source, transform);
    apply(input, encoded, false);
    require(std::ranges::equal(encoded, oracle), "numeric forward coordinate oracle differs");
    apply(encoded, restored, true);
    require(std::ranges::equal(source, restored), "numeric transform roundtrip differs");
    require(std::ranges::equal(input, source) && std::ranges::equal(encoded, oracle),
            "numeric borrowed source changed");
    const auto guards = [](View storage, std::size_t before, std::size_t after, std::byte value) {
        const auto untouched = [value](std::byte byte) { return byte == value; };
        return std::ranges::all_of(storage.first(before), untouched) &&
               std::ranges::all_of(storage.last(after), untouched);
    };
    require(guards(input_storage, 1U, 3U, source_guard) && guards(encoded_storage, 3U, 5U, encoded_guard) &&
                guards(restored_storage, 5U, 7U, restored_guard),
            "numeric transform escaped the borrowed byte extent");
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
    // Invalid geometry must fail before touching even the guarded payload.
    Bytes input{std::byte{1}, std::byte{2}, std::byte{3}};
    Bytes storage(8U, std::byte{0xd5});
    auto output = std::span(storage).subspan(1U, input.size());
    const auto refused = [&](const auto& operation) {
        bool caught = false;
        try {
            operation();
        } catch (const std::invalid_argument&) {
            caught = true;
        }
        require(caught && std::ranges::all_of(storage, [](std::byte byte) { return byte == std::byte{0xd5}; }),
                "numeric invalid geometry wrote bytes or was accepted");
    };
    refused([&] { transform_numeric_bytes(input, output.first(2U), {NumericMode::BitPlane, 2U}); });
    refused([&] { transform_numeric_bytes(input, output, {NumericMode::BitPlane, 3U}); });
    refused([&] { transform_numeric_bytes(input, output, {static_cast<NumericMode>(255U), 4U}); });
    refused([&] { transform_numeric_bytes(input, output, {NumericMode::Plain, 8U}); });
    refused([&] { transform_numeric_byte_codes(input, output.first(2U), NumericMode::DeltaBitPlane); });
    // The documented disjoint-span contract must be enforced before any
    // write. Exercise both directions, identical and partial aliases, and
    // leave the complete original byte storage untouched on every refusal.
    std::array<std::byte, 12> aliased{std::byte{1}, std::byte{2},  std::byte{3},  std::byte{4},
                                      std::byte{5}, std::byte{6},  std::byte{7},  std::byte{8},
                                      std::byte{9}, std::byte{10}, std::byte{11}, std::byte{12}};
    const auto original_alias = aliased;
    auto all = std::span(aliased);
    const auto left = all.first(8U);
    const auto shifted = all.subspan(1U, 8U);
    unsigned alias_refusals = 0U;
    const auto refuse_alias = [&](const auto& operation) {
        bool caught = false;
        try {
            operation();
        } catch (const std::invalid_argument&) {
            caught = true;
        }
        require(caught && aliased == original_alias, "numeric overlapping extent wrote bytes or was accepted");
        ++alias_refusals;
    };
    for (const bool inverse : {false, true}) {
        refuse_alias([&] { transform_numeric_bytes(left, left, {NumericMode::Shuffle, 2U}, inverse); });
        refuse_alias([&] { transform_numeric_bytes(left, shifted, {NumericMode::Shuffle, 2U}, inverse); });
        refuse_alias([&] { transform_numeric_bytes(shifted, left, {NumericMode::Shuffle, 2U}, inverse); });
        refuse_alias([&] { transform_numeric_bytes(left, left, {NumericMode::Plain, 0U}, inverse); });
        refuse_alias([&] { transform_numeric_byte_codes(left, left, NumericMode::BitPlane, inverse); });
        refuse_alias([&] { transform_numeric_byte_codes(left, shifted, NumericMode::BitPlane, inverse); });
        refuse_alias([&] { transform_numeric_byte_codes(shifted, left, NumericMode::BitPlane, inverse); });
    }
    require(alias_refusals == 14U, "numeric alias refusal census differs");

    // Adjacent ranges in one allocation are disjoint, and the empty case
    // must not perform arithmetic on a possibly null span data pointer.
    std::array<std::byte, 8> adjacent{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
    auto in = std::span(adjacent).first(4U);
    auto out = std::span(adjacent).last(4U);
    const std::array<std::byte, 4> expected_plain{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
    const std::array<std::byte, 4> expected_shuffle{std::byte{1}, std::byte{3}, std::byte{2}, std::byte{4}};
    transform_numeric_bytes(in, out, {NumericMode::Shuffle, 2U});
    require(std::ranges::equal(in, expected_plain) && std::ranges::equal(out, expected_shuffle),
            "numeric adjacent forward differs");
    transform_numeric_bytes(out, in, {NumericMode::Shuffle, 2U}, true);
    require(std::ranges::equal(in, expected_plain) && std::ranges::equal(out, expected_shuffle),
            "numeric adjacent inverse differs");

    std::array<std::byte, 16> adjacent_codes{};
    for (std::size_t i = 0U; i < 8U; ++i) {
        adjacent_codes[i] = static_cast<std::byte>(i * 29U + 7U);
    }
    auto code_in = std::span(adjacent_codes).first(8U);
    auto code_out = std::span(adjacent_codes).last(8U);
    const Bytes original_code(code_in.begin(), code_in.end());
    const auto expected_code = reference_transform(code_in, {NumericMode::BitPlane, 1U});
    transform_numeric_byte_codes(code_in, code_out, NumericMode::BitPlane);
    require(std::ranges::equal(code_in, original_code) && std::ranges::equal(code_out, expected_code),
            "numeric adjacent byte-code forward differs");
    transform_numeric_byte_codes(code_out, code_in, NumericMode::BitPlane, true);
    require(std::ranges::equal(code_in, original_code) && std::ranges::equal(code_out, expected_code),
            "numeric adjacent byte-code inverse differs");
    for (const bool inverse : {false, true}) {
        transform_numeric_bytes({}, {}, {NumericMode::Plain, 0U}, inverse);
        transform_numeric_bytes({}, {}, {NumericMode::Shuffle, 2U}, inverse);
        transform_numeric_byte_codes({}, {}, NumericMode::BitPlane, inverse);
    }

    std::cout << "numeric_transform_coordinate_and_roundtrip_checks=" << checks << '\n';
    std::cout << "numeric_guarded_extent_refusals=5\n";
    std::cout << "numeric_alias_refusals=" << alias_refusals << " adjacent_roundtrips=2 empty=6\n";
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
            test_roundtrip(source, {mode, 1U});
            ++checks;
        }
    }
    std::cout << "numeric_byte_code_checks=" << checks << '\n';
}

}  // namespace flitzzip::research

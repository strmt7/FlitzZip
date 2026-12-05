#include "core/structured/palette_codec.hpp"
#include "core/structured/palette_codec_detail.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {
using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void append_word(Bytes& out, std::uint64_t value, std::uint8_t width) {
    for (std::size_t i = 0; i < width; ++i) {
        out.push_back(static_cast<std::byte>(value >> (8U * i)));
    }
}

void check_roundtrip(View input, const PalettePlan& plan, const PaletteFrameEncoder& encode,
                     const PaletteFrameDecoder& decode) {
    const auto payload = encode_palette_payload(input, plan, encode);
    require(payload.has_value(), "palette research exact candidate was not admitted");
    Bytes restored(input.size());
    decode_palette_payload(*payload, plan.width, restored, decode);
    require(std::ranges::equal(input, restored), "palette research exact bytes differ");
}

}  // namespace

// Purpose: Verify independent token coordinates, dense word ordering and literal tails.
// Inputs: None; deterministic word streams and a transform-only frame stand-in.
// Outputs: Exact coordinate/roundtrip count; actual codec frames are tested by the probe.
void test_palette_transforms() {
    Bytes scratch;
    const PaletteFrameEncoder encode = [&](View source, NumericTransform mode) {
        scratch.resize(source.size());
        transform_numeric_bytes(source, scratch, mode);
        return View(scratch);
    };
    const PaletteFrameDecoder decode = [](View frame, std::span<std::byte> output, NumericTransform mode) {
        transform_numeric_bytes(frame, output, mode, true);
    };
    unsigned checks = 0U;
    PalettePlan coordinates{2U, 1U, NumericMode::DeltaBitPlane, {0x1234U}};
    Bytes source;
    for (std::uint64_t row = 0; row < 9U; ++row) {
        append_word(source, row % 2U == 0U ? 0x1234U : (row + 1U) / 2U, 2U);
    }
    source.push_back(std::byte{0xf1});
    const auto payload = encode_palette_payload(source, coordinates, encode);
    // 11-byte header, palette word, tokens 0x55/0x01 (LSB-first),
    // four dense words in original order (incomplete bit-plane group), tail.
    constexpr std::array<std::uint8_t, 24> expected{1U,    1U,    5U, 2U, 0U, 0U, 0U, 8U, 0U, 0U, 0U, 0x34U,
                                                    0x12U, 0x55U, 1U, 1U, 0U, 2U, 0U, 3U, 0U, 4U, 0U, 0xf1U};
    require(payload && std::ranges::equal(*payload, std::as_bytes(std::span(expected))),
            "palette research forward token coordinate mismatch");
    check_roundtrip(source, coordinates, encode, decode);
    ++checks;
    // Every possible first token-plane byte, with a second all-palette group
    // to retain the coverage gate even for very sparse first groups.
    for (unsigned mask = 0U; mask < 256U; ++mask) {
        Bytes input;
        for (unsigned row = 0U; row < 16U; ++row) {
            append_word(input, row >= 8U || ((mask >> row) & 1U) != 0U ? 0x1234U : row + 1U, 2U);
        }
        const auto encoded = encode_palette_payload(input, coordinates, encode);
        require(encoded && (*encoded)[13U] == static_cast<std::byte>(mask) && (*encoded)[14U] == std::byte{0xff},
                "palette research token gather differs from reference coordinate");
        check_roundtrip(input, coordinates, encode, decode);
        ++checks;
    }
    for (const auto width : {2U, 4U, 8U}) {
        for (const auto count : {1U, 4U, 16U}) {
            for (const auto mode : {NumericMode::DeltaBitPlane, NumericMode::XorBitPlane}) {
                PalettePlan plan{static_cast<std::uint8_t>(width), static_cast<std::uint8_t>(count), mode, {}};
                for (std::size_t i = 0; i < count; ++i) {
                    plan.values[i] = 10U + i;
                }
                Bytes input;
                for (std::uint64_t row = 0; row < 257U; ++row) {
                    const auto value = row % 3U == 0U ? 1000U + row : plan.values[(row / 3U) % count];
                    append_word(input, value, plan.width);
                }
                input.resize(input.size() + width - 1U, std::byte{0xa7});
                check_roundtrip(input, plan, encode, decode);
                ++checks;
            }
        }
        PalettePlan all{static_cast<std::uint8_t>(width), 1U, NumericMode::DeltaBitPlane, {42U}};
        Bytes repeated;
        for (std::size_t i = 0; i < 64U; ++i) {
            append_word(repeated, 42U, all.width);
        }
        check_roundtrip(repeated, all, encode, decode);
        ++checks;
        all.values[0] = 43U;
        require(!encode_palette_payload(repeated, all, encode), "palette research accepted insufficient coverage");
        ++checks;
    }
    std::cout << "palette_transform_exact_checks=" << checks << '\n';
}

// Purpose: Check packed token population counts across every supported palette size.
// Inputs: None; complete and partial groups with every admitted token value.
// Outputs: 128 exact counts compared to ordinary decoded token coordinates.
void test_palette_packed_count() {
    for (std::uint8_t count = 1U; count <= 16U; ++count) {
        for (std::size_t tail = 1U; tail <= 8U; ++tail) {
            Bytes tokens(24U + tail);
            for (std::size_t i = 0; i < tokens.size(); ++i) {
                tokens[i] = static_cast<std::byte>(i % (static_cast<std::size_t>(count) + 1U));
            }
            const auto packed = palette_detail::token_planes(tokens, count);
            if (palette_detail::count_packed_dense(packed, tokens.size(), count) !=
                palette_detail::count_raw_dense(tokens, count)) {
                throw std::runtime_error("palette research packed dense count differs");
            }
        }
    }
}

// Purpose: Check that wide-word frequency pruning retains the exact coverage boundary.
// Inputs: None; deterministic unique and precisely 20-percent repeated words.
// Outputs: Four exact pruning checks; throws if impossible or eligible samples are misclassified.
void test_palette_frequency_pruning() {
    const auto check = []<typename Word>() {
        std::array<Word, 4096U> unique{};
        constexpr auto multiplier = static_cast<Word>(0x9e3779b97f4a7c15ULL);
        for (std::size_t i = 0; i < unique.size(); ++i) {
            unique[i] = static_cast<Word>(i) * multiplier;
        }
        const std::array<View, 1> absent{std::as_bytes(std::span(unique))};
        if (!palette_detail::top_values(absent, static_cast<std::uint8_t>(sizeof(Word))).empty()) {
            throw std::runtime_error("palette research unique sample was not pruned");
        }
        std::array<Word, 400U> boundary{};
        for (std::size_t i = 0; i < boundary.size(); ++i) {
            boundary[i] = static_cast<Word>(i < 80U ? i / 5U : i);
        }
        const std::array<View, 1> exact{std::as_bytes(std::span(boundary))};
        const auto top = palette_detail::top_values(exact, static_cast<std::uint8_t>(sizeof(Word)));
        if (top.size() != 16U || std::ranges::any_of(top, [](palette_detail::Frequency f) { return f.count != 5U; })) {
            throw std::runtime_error("palette research exact coverage boundary was lost");
        }
    };
    check.operator()<std::uint32_t>();
    check.operator()<std::uint64_t>();
}

}  // namespace flitzzip::research

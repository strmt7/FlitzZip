#include "core/structured/palette_codec.hpp"
#include "core/structured/palette_codec_detail.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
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

    // Isolate the byte partitions from any predictor or entropy implementation.
    // An identity frame exposes the exact dense word order, token-plane choice
    // and literal tail. Borrowed windows deliberately start at odd offsets.
    const PaletteFrameEncoder identity = [](View bytes, NumericTransform) { return bytes; };
    const PaletteFrameDecoder identity_decode = [](View frame, std::span<std::byte> output, NumericTransform) {
        require(frame.size() == output.size(), "palette guarded frame extent differs");
        std::ranges::copy(frame, output.begin());
    };
    unsigned admitted = 0U;
    unsigned refused = 0U;
    for (const auto width : {2U, 4U, 8U}) {
        const auto mask = width == 8U ? ~std::uint64_t{0} : (std::uint64_t{1} << (8U * width)) - 1U;
        for (const auto count : {1U, 4U, 16U}) {
            const auto bits = count == 1U ? 1U : count == 4U ? 3U : 5U;
            for (const auto mode : {NumericMode::DeltaBitPlane, NumericMode::XorBitPlane}) {
                PalettePlan plan{static_cast<std::uint8_t>(width), static_cast<std::uint8_t>(count), mode, {}};
                for (std::size_t i = 0U; i < count; ++i) {
                    plan.values[i] = ((0xA5A5A5A5A5A5A500ULL & mask) | (32U + i));
                }
                for (const auto words : {1U, 2U, 7U, 8U, 9U, 16U, 17U, 257U}) {
                    for (const auto tail : {0U, width - 1U}) {
                        // Pattern zero is all palette; one interleaves dense
                        // words (including a leading miss); two is all misses.
                        for (unsigned pattern = 0U; pattern < 3U; ++pattern) {
                            Bytes logical;
                            Bytes dense;
                            Bytes raw(words);
                            const auto groups = (words + 7U) / 8U;
                            Bytes planes(static_cast<std::size_t>(groups) * bits);
                            std::size_t hits = 0U;
                            for (std::size_t row = 0U; row < words; ++row) {
                                const bool hit = pattern == 0U || (pattern == 1U && row % 3U != 0U);
                                const auto entry = row % count;
                                const auto value =
                                    hit ? plan.values[entry] : ((0x5A5A5A5A5A5A5A00ULL & mask) | (row & 255U));
                                append_word(logical, value, plan.width);
                                unsigned token = 0U;
                                if (hit) {
                                    ++hits;
                                    token = static_cast<unsigned>(entry + 1U);
                                } else {
                                    append_word(dense, value, plan.width);
                                }
                                raw[row] = static_cast<std::byte>(token);
                                for (unsigned bit = 0U; bit < bits; ++bit) {
                                    if ((token & (1U << bit)) != 0U) {
                                        planes[static_cast<std::size_t>(bit) * groups + row / 8U] |=
                                            static_cast<std::byte>(1U << (row % 8U));
                                    }
                                }
                            }
                            for (unsigned i = 0U; i < tail; ++i) {
                                logical.push_back(static_cast<std::byte>(0xe0U + i));
                            }
                            Bytes input_storage(logical.size() + 4U, std::byte{0x73});
                            const auto input = std::span(input_storage).subspan(1U, logical.size());
                            std::ranges::copy(logical, input.begin());
                            const auto original_storage = input_storage;
                            const auto actual = encode_palette_payload(input, plan, identity);
                            require(input_storage == original_storage, "palette modified borrowed source");
                            if (hits * 5U < words) {
                                require(!actual, "palette admitted insufficient guarded coverage");
                                ++refused;
                                continue;
                            }
                            const bool use_planes = planes.size() < raw.size();
                            const auto& tokens = use_planes ? planes : raw;
                            Bytes expected_payload{static_cast<std::byte>(count), static_cast<std::byte>(use_planes),
                                                   static_cast<std::byte>(mode)};
                            append_word(expected_payload, tokens.size(), 4U);
                            append_word(expected_payload, dense.size(), 4U);
                            for (std::size_t i = 0U; i < count; ++i) {
                                append_word(expected_payload, plan.values[i], plan.width);
                            }
                            expected_payload.insert(expected_payload.end(), tokens.begin(), tokens.end());
                            expected_payload.insert(expected_payload.end(), dense.begin(), dense.end());
                            const auto literal_tail = View(logical).last(tail);
                            expected_payload.insert(expected_payload.end(), literal_tail.begin(), literal_tail.end());
                            require(actual && *actual == expected_payload, "palette guarded exact partition differs");
                            Bytes output_storage(logical.size() + 8U, std::byte{0xb9});
                            auto output = std::span(output_storage).subspan(3U, logical.size());
                            decode_palette_payload(*actual, plan.width, output, identity_decode);
                            require(std::ranges::equal(output, logical), "palette guarded readback differs");
                            const auto guard = [](std::byte byte) { return byte == std::byte{0xb9}; };
                            require(std::ranges::all_of(View(output_storage).first(3U), guard) &&
                                        std::ranges::all_of(View(output_storage).last(5U), guard),
                                    "palette escaped borrowed output extent");
                            ++admitted;
                        }
                    }
                }
            }
        }
    }
    require(admitted == 540U && refused == 324U, "palette guarded cohort count differs");
    std::cout << "palette_partition_guarded_exact_checks=" << admitted << " refused=" << refused << '\n';

    // Impossible sample geometry and ordinary costs must be rejected before
    // arithmetic, palette counting or any call to the exclusive frame encoder.
    constexpr std::size_t sample_limit = 96U * 1024U;
    const Bytes bounded(sample_limit + 1U, std::byte{0x2a});
    const View bounded_view(bounded);
    const std::array<View, 1> one_sample{bounded_view.first(4096U)};
    const std::array<View, 2> two_samples{bounded_view.first(4096U), bounded_view.subspan(4096U, 4096U)};
    const std::array<View, 4> four_samples{one_sample[0], one_sample[0], one_sample[0], one_sample[0]};
    const std::array<std::size_t, 0> no_costs{};
    const std::array<std::size_t, 1> one_cost{4096U};
    const std::array<std::size_t, 2> two_costs{4096U, 4096U};
    const std::array<std::size_t, 4> four_costs{4096U, 4096U, 4096U, 4096U};
    const std::array<View, 1> oversized{bounded_view};
    const std::array<View, 2> over_total{bounded_view.first(64U * 1024U), bounded_view.last(32U * 1024U + 1U)};
    const std::array<std::size_t, 1> over_ordinary{4097U};
    const std::array<std::size_t, 1> maximum_ordinary{std::numeric_limits<std::size_t>::max()};
    const std::array<std::size_t, 2> wrap_ordinary{std::numeric_limits<std::size_t>::max(),
                                                   std::numeric_limits<std::size_t>::max()};
    std::size_t callback_calls = 0U;
    std::size_t frame_trials = 5U;
    const PaletteFrameEncoder count_identity = [&](View bytes, NumericTransform) {
        ++callback_calls;
        return bytes;
    };
    unsigned sample_refusals = 0U;
    const auto reject_sample = [&](std::span<const View> samples, std::span<const std::size_t> ordinary) {
        bool caught = false;
        try {
            (void)select_palette_plan(samples, ordinary, count_identity, frame_trials);
        } catch (const std::invalid_argument&) {
            caught = true;
        }
        require(caught && callback_calls == 0U && frame_trials == 5U,
                "palette invalid sample admitted or encoder was called");
        ++sample_refusals;
    };
    reject_sample({}, no_costs);
    reject_sample(four_samples, four_costs);
    reject_sample(two_samples, one_cost);
    reject_sample(oversized, one_cost);
    reject_sample(over_total, two_costs);
    reject_sample(one_sample, over_ordinary);
    reject_sample(one_sample, maximum_ordinary);
    reject_sample(two_samples, wrap_ordinary);
    require(sample_refusals == 8U, "palette sample refusal census differs");

    const std::array<View, 3> boundary{bounded_view.first(32U * 1024U), bounded_view.subspan(32U * 1024U, 32U * 1024U),
                                       bounded_view.subspan(64U * 1024U, 32U * 1024U)};
    const std::array<std::size_t, 3> zero_costs{};
    const std::array<View, 1> empty_sample{View{}};
    const std::array<std::size_t, 1> zero_cost{};
    require(!select_palette_plan(boundary, zero_costs, count_identity, frame_trials) &&
                !select_palette_plan(empty_sample, zero_cost, count_identity, frame_trials) && callback_calls == 0U &&
                frame_trials == 5U,
            "palette valid bounded small-incumbent controls differed");
    const auto selected = select_palette_plan(one_sample, one_cost, count_identity, frame_trials);
    require(selected && selected->width == 8U && selected->count == 1U &&
                selected->values[0] == 0x2a2a2a2a2a2a2a2aULL && selected->residual == NumericMode::DeltaBitPlane &&
                callback_calls == 6U && frame_trials == 11U,
            "palette valid repeated sample or exact callback trials differed");
    std::cout << "palette_sample_admission_refusals=" << sample_refusals
              << " boundary_controls=2 exact_callback_trials=6\n";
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

#include "structured_codec_tests.hpp"
#include "core/structured/structured_codec_detail.hpp"
#include "core/structured/structured_policy_detail.hpp"
#include "core/structured/literal_codec.hpp"
#include "core/structured/marker_codec.hpp"
#include "core/structured/palette_codec.hpp"

#include <iostream>
#include <string>

namespace flitzzip::research {

using namespace flitzzip::structured;

void test_numeric_transforms();
void test_numeric_byte_codes();
void test_marker_transform_contracts();
void test_decimal_transforms();
void test_literal_columns();
void test_palette_transforms();
void test_palette_packed_count();
void test_scratch_record_readback();
void test_palette_frequency_pruning();

namespace {

using namespace structured_detail;

// Purpose: Independently form the compact candidate from a complete research record.
// Inputs: One checked record with a structured subtype.
// Outputs: Two-byte subtype/width prefix followed by the original encoded body.
Bytes compact_record(View record) {
    Bytes compact{record[0], record[1]};
    compact.insert(compact.end(), record.begin() + kRecordBytes, record.end());
    return compact;
}

// Purpose: Exercise direct compact body restoration without an originating encoder or FZC1 lengths.
// Inputs: An explicit structured record and its original source.
// Outputs: Byte-exact restoration through a decoder-only workspace, or throws.
void check_compact_record(View record, View source) {
    const auto compact = compact_record(record);
    if (compact.size() >= source.size()) {
        throw std::runtime_error("compact body fixture is not strictly smaller");
    }
    StructuredCodecWorkspace decoder(source.size());
    Bytes restored(source.size());
    decoder.restore_compact_payload(compact, restored);
    if (!std::ranges::equal(source, restored)) {
        throw std::runtime_error("compact structured body readback differs");
    }
}

// Purpose: Cover every numeric compact subtype and width with an independent explicit frame.
// Inputs: Highly compressible nonuniform source, including an unaligned tail.
// Outputs: Exact direct body restoration at each of six modes and three word widths.
void test_compact_numeric_bodies() {
    Bytes source(32771U);
    for (std::size_t i = 0U; i < source.size(); ++i) {
        source[i] = static_cast<std::byte>((i / 131U + i % 7U) & 15U);
    }
    CodecWorkspace encoder(source.size(), 1);
    for (const auto width : kWidths) {
        for (const auto mode : kModes) {
            const NumericTransform transform{mode, width};
            const auto frame = encoder.encode(source, transform);
            const auto record = make_record(source.size(), frame, transform, false);
            check_compact_record(record, source);
        }
    }
    std::cout << "compact_numeric_body_checks=18\n";
}

// Purpose: Exercise actual pinned-runtime frames independently of sample selection.
// Inputs: None; the local input contains opaque bytes, repeated high lanes and a tail.
// Outputs: Tests every serialized mode, raw storage and the bounded sampled fallback.
void test_record_codec() {
    Bytes source(32U * 1024U + 3U);
    std::uint32_t state = 1089U;
    for (std::size_t index = 0; index < source.size(); ++index) {
        state = state * 1664525U + 1013904223U;
        source[index] = index % 2U == 0U ? static_cast<std::byte>(state >> 24U) : std::byte{0};
    }
    Bytes restored(source.size());
    CodecWorkspace codec(source.size(), 5);
    std::size_t checks = 0;
    const auto check_record = [&](View record) {
        restore_record_impl(record, restored, codec);
        if (restored != source) {
            throw std::runtime_error("numeric codec self-test readback differs");
        }
        ++checks;
    };
    check_record(make_record(source.size(), source, {}, true));
    check_record(make_record(source.size(), codec.encode(source), {}, false));
    for (const auto width : kWidths) {
        for (const auto mode : kModes) {
            const NumericTransform candidate{mode, width};
            check_record(make_record(source.size(), codec.encode(source, candidate), candidate, false));
        }
    }
    Counters plain_counters;
    Counters sampled_counters;
    const auto plain = encode_record_impl(source, Policy::Plain, codec, plain_counters);
    const auto sampled = encode_record_impl(source, Policy::Sampled, codec, sampled_counters);
    check_record(plain);
    check_record(sampled);
    if (sampled.size() > plain.size() || sampled_counters.full_trials > 1U || sampled_counters.sample_frames > 21U ||
        plain_counters.sample_frames != 0U) {
        throw std::runtime_error("numeric codec self-test violated bounded fallback");
    }
    std::array<double, 2048> decimal_source{};
    for (std::size_t index = 0; index < decimal_source.size(); ++index) {
        const auto code = (index % 7U) * 10000U + (index / 7U * 17U) % 997U;
        decimal_source[index] = static_cast<double>(code) / 10.0;
    }
    const auto decimal_view = std::as_bytes(std::span(decimal_source));
    const auto intermediate = encode_decimal_payload(decimal_view, {8U, 1U, 7U});
    if (!intermediate) {
        throw std::runtime_error("decimal codec self-test lost compact intermediate");
    }
    const auto decimal_record =
        make_record_kind(decimal_view.size(), codec.encode(*intermediate), kDecimalRecordKind, 8U);
    Bytes decimal_restored(decimal_view.size());
    restore_record_impl(decimal_record, decimal_restored, codec);
    check_compact_record(decimal_record, decimal_view);
    if (!std::ranges::equal(decimal_view, decimal_restored)) {
        throw std::runtime_error("decimal codec self-test frame readback differs");
    }
    ++checks;
    Counters decimal_counters;
    const auto decimal_selected = encode_record_impl(decimal_view, Policy::Decimal, codec, decimal_counters);
    restore_record_impl(decimal_selected, decimal_restored, codec);
    if (!std::ranges::equal(decimal_view, decimal_restored) || decimal_counters.full_trials > 1U ||
        decimal_counters.sample_frames > 15U) {
        throw std::runtime_error("decimal codec self-test violated exact bounded selection");
    }
    ++checks;
    Counters hybrid_counters;
    const auto hybrid = encode_record_impl(decimal_view, Policy::Hybrid, codec, hybrid_counters);
    restore_record_impl(hybrid, decimal_restored, codec);
    if (!std::ranges::equal(decimal_view, decimal_restored) || hybrid_counters.full_trials > 1U ||
        hybrid_counters.sample_frames > 33U) {
        throw std::runtime_error("hybrid codec self-test violated exact bounded selection");
    }
    ++checks;
    std::cout << "numeric_codec_record_checks=" << checks << '\n';
}

// Purpose: Exercise complete literal research records with the pinned codec.
// Inputs: None; literal row geometry, lexical codes and raw row exceptions.
// Outputs: Independent frame and record readback; ordinary fallback stays bounded.
void test_literal_codec() {
    CodecWorkspace codec(64U * 1024U, 1);
    std::string source;
    for (unsigned row = 0U; row < 1000U; ++row) {
        if (row == 0U || row == 913U) {
            source += "irregular\n";
        } else {
            constexpr std::array<std::string_view, 3> scales{".000;", ".00;", ".0;"};
            source += "constant;" + std::to_string(row);
            source += scales[row % scales.size()];
            source += std::to_string(row % 97U) + ".00;\n";
        }
    }
    const auto input = std::as_bytes(std::span(source));
    const auto encode = [&codec](View bytes) { return codec.encode(bytes); };
    unsigned checks = 0;
    std::size_t fixed_bytes = 0U;
    for (const auto policy : {LiteralPolicy::Columns, LiteralPolicy::Fixed, LiteralPolicy::Mixed}) {
        const auto payload = encode_literal_payload(input, input.size() - 1U, policy, encode);
        if (!payload) {
            throw std::runtime_error("literal codec self-test lost its column record");
        }
        if (policy == LiteralPolicy::Fixed) {
            fixed_bytes = payload->size();
        } else if (policy == LiteralPolicy::Mixed && payload->size() >= fixed_bytes) {
            throw std::runtime_error("literal codec self-test lost mixed-scale frame gain");
        }
        Bytes restored(input.size());
        const auto record = make_record_kind(input.size(), *payload, kLiteralRecordKind, 0U);
        restore_record_impl(record, restored, codec);
        check_compact_record(record, input);
        if (!std::ranges::equal(input, restored)) {
            throw std::runtime_error("literal codec self-test frame readback differs");
        }
        ++checks;
        Counters counters;
        const auto lane = policy == LiteralPolicy::Columns ? Policy::Text
                          : policy == LiteralPolicy::Fixed ? Policy::TextNumeric
                                                           : Policy::TextMixed;
        const auto selected = encode_record_impl(input, lane, codec, counters);
        restore_record_impl(selected, restored, codec);
        if (!std::ranges::equal(input, restored) || counters.full_trials > 1U || counters.sample_frames != 0U) {
            throw std::runtime_error("literal codec self-test bounded fallback differs");
        }
        ++checks;
    }
    if (encode_literal_payload(input, 10U, LiteralPolicy::Mixed, encode)) {
        throw std::runtime_error("literal codec self-test exceeded payload budget");
    }
    std::cout << "literal_codec_record_checks=" << checks + 1U << '\n';
}

// Purpose: Check actual palette frame and selected-policy readbacks.
// Inputs: None; deterministic repeated sentinel and changing dense words.
// Outputs: Exact source recovery and bounded candidate calls with the pinned runtime.
void test_palette_codec() {
    CodecWorkspace codec(64U * 1024U, 1);
    Bytes input(64U * 1024U - 1U);
    for (std::size_t word = 0; word < input.size() / 2U; ++word) {
        const auto value = word % 3U == 0U ? 0x1234U : ((word * 17U) & 0xffffU);
        input[word * 2U] = static_cast<std::byte>(value);
        input[word * 2U + 1U] = static_cast<std::byte>(value >> 8U);
    }
    input.back() = std::byte{0xa7};
    const PaletteFrameEncoder encode = [&codec](View source, NumericTransform mode) {
        return codec.encode(source, mode);
    };
    const auto payload = encode_palette_payload(input, {2U, 1U, NumericMode::DeltaBitPlane, {0x1234U}}, encode);
    if (!payload) {
        throw std::runtime_error("palette codec self-test lost admitted representation");
    }
    const auto record = make_record_kind(input.size(), *payload, kPaletteRecordKind, 2U);
    Bytes restored(input.size());
    restore_record_impl(record, restored, codec);
    check_compact_record(record, input);
    if (input != restored) {
        throw std::runtime_error("palette codec self-test exact frame readback differs");
    }
    unsigned checks = 1U;
    for (const auto policy : {Policy::Palette, Policy::HybridPalette}) {
        Counters counters;
        const auto selected = encode_record_impl(input, policy, codec, counters);
        restore_record_impl(selected, restored, codec);
        if (input != restored || counters.full_trials > (policy == Policy::Palette ? 1U : 2U) ||
            counters.sample_frames > (policy == Policy::Palette ? 111U : 141U)) {
            throw std::runtime_error("palette codec self-test violated exact bounded selection");
        }
        ++checks;
    }
    std::cout << "palette_codec_record_checks=" << checks << '\n';
}

// Purpose: Verify ordinary sample-frame reuse on short and multi-window blocks.
// Inputs: None; exact input and one independent pinned-runtime workspace.
// Outputs: Counts actual initial baseline calls and proves later requests reuse them.
void test_shared_samples() {
    constexpr std::size_t block_bytes = 128U * 1024U;
    CodecWorkspace codec(block_bytes, 1);
    Bytes input(block_bytes);
    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = static_cast<std::byte>(i / 97U);
    }
    for (const auto length : {block_bytes / 2U, block_bytes}) {
        const auto source = View(input).first(length);
        const auto baseline = std::min(source.size(), codec.encode(source).size());
        Counters counters;
        SampleTrials samples(source, baseline);
        const auto sizes = samples.ordinary(codec, counters);
        const auto calls = length == block_bytes ? 3U : 0U;
        if (counters.sample_frames != calls || !std::ranges::equal(sizes, samples.ordinary(codec, counters)) ||
            counters.sample_frames != calls) {
            throw std::runtime_error("shared ordinary research sample count differs");
        }
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            const auto sample = samples.windows()[i];
            if (sizes[i] != std::min(sample.size(), codec.encode(sample).size())) {
                throw std::runtime_error("shared ordinary research sample size differs");
            }
        }
    }
    std::cout << "shared_sample_checks=2\n";
}

// Purpose: Exercise the exact union of numeric/palette and mixed literal policies.
// Inputs: None; deterministic binary, literal and opaque block controls.
// Outputs: Exact restore and per-block minimum against both independent lanes.
void test_portfolio_codec() {
    constexpr std::size_t block_bytes = 128U * 1024U;
    CodecWorkspace codec(block_bytes, 1);
    std::vector<Bytes> inputs;
    inputs.emplace_back(block_bytes);
    for (std::size_t word = 0; word < block_bytes / 2U; ++word) {
        const auto value = word % 3U == 0U ? 0x1234U : ((word * 17U) & 0xffffU);
        inputs.back()[word * 2U] = static_cast<std::byte>(value);
        inputs.back()[word * 2U + 1U] = static_cast<std::byte>(value >> 8U);
    }
    std::string table;
    for (unsigned row = 0; row < 1000U; ++row) {
        constexpr std::array<std::string_view, 3> scales{".000;", ".00;", ".0;"};
        table += "constant;" + std::to_string(row);
        table += scales[row % scales.size()];
        table += std::to_string(row % 97U) + ".00;\n";
    }
    const auto literal = std::as_bytes(std::span(table));
    inputs.emplace_back(literal.begin(), literal.end());
    inputs.emplace_back(block_bytes);
    std::uint32_t random = 1234567U;
    for (auto& value : inputs.back()) {
        random = random * 1664525U + 1013904223U;
        value = static_cast<std::byte>(random >> 24U);
    }
    for (const auto& input : inputs) {
        Counters numeric_counts;
        Counters literal_counts;
        Counters combined_counts;
        const auto numeric = encode_record_impl(input, Policy::HybridPalette, codec, numeric_counts);
        const auto text = encode_record_impl(input, Policy::TextMixed, codec, literal_counts);
        const auto portfolio = encode_record_impl(input, Policy::Portfolio, codec, combined_counts);
        Bytes restored(input.size());
        restore_record_impl(portfolio, restored, codec);
        const auto& expected = numeric.size() <= text.size() ? numeric : text;
        if (restored != input || portfolio != expected || combined_counts.full_trials > 3U ||
            combined_counts.full_trials != numeric_counts.full_trials + literal_counts.full_trials ||
            combined_counts.sample_frames > 141U || combined_counts.sample_frames != numeric_counts.sample_frames) {
            throw std::runtime_error("portfolio codec self-test violated exact bounded union");
        }
    }
    std::cout << "portfolio_codec_record_checks=" << inputs.size() << '\n';
}

// Purpose: Check real marker frames, exact spelling and the extended portfolio.
// Inputs: None; all 18 digit widths, leading zeros, long literals and raw bytes.
// Outputs: Exact marker readback and smaller complete per-record selection.
void test_marker_codec() {
    constexpr std::size_t block_bytes = 128U * 1024U;
    CodecWorkspace codec(block_bytes, 5);
    std::string source;
    for (std::size_t row = 0U; row < 512U; ++row) {
        source += "{\"id\":\"";
        const auto digits = row % 18U + 1U;
        source.append(digits - 1U, '0');
        source.push_back(static_cast<char>('0' + row % 10U));
        source += "\",\"time\":\"2024-09-01 00:";
        source += std::to_string(row % 60U);
        source += "\",\"raw\":\"123456789012345678901234567890\",\"v\":-0.000}\r\n";
    }
    source.append("literal\0tail", 12U);
    const auto input = std::as_bytes(std::span(source));
    const auto encode = [&codec](View bytes) { return codec.encode(bytes); };
    const auto payload = encode_marker_payload(input, input.size() - 1U, encode);
    if (!payload) {
        throw std::runtime_error("marker codec self-test lost exact candidate");
    }
    Bytes restored(input.size());
    const auto record = make_record_kind(input.size(), *payload, kMarkerRecordKind, 0U);
    restore_record_impl(record, restored, codec);
    check_compact_record(record, input);
    if (!std::ranges::equal(input, restored)) {
        throw std::runtime_error("marker codec self-test exact frame readback differs");
    }
    Counters old_counts;
    Counters marker_counts;
    Counters combined_counts;
    const auto old = encode_record_impl(input, Policy::Portfolio, codec, old_counts);
    const auto marker = encode_record_impl(input, Policy::Markers, codec, marker_counts);
    const auto combined = encode_record_impl(input, Policy::PortfolioMarkers, codec, combined_counts);
    const auto& expected = old.size() <= marker.size() ? old : marker;
    restore_record_impl(combined, restored, codec);
    if (combined != expected || !std::ranges::equal(input, restored) || marker_counts.full_trials > 1U ||
        combined_counts.full_trials > 4U || combined_counts.sample_frames > 141U) {
        throw std::runtime_error("marker codec self-test extended portfolio differs");
    }
    Counters adaptive_counts;
    const auto adaptive = encode_record_impl(input, Policy::PortfolioAdaptive, codec, adaptive_counts);
    const auto& adaptive_expected = old[0] <= std::byte{1} && marker.size() < old.size() ? marker : old;
    restore_record_impl(adaptive, restored, codec);
    if (adaptive != adaptive_expected || !std::ranges::equal(input, restored) || adaptive_counts.full_trials > 4U ||
        adaptive_counts.sample_frames > 141U) {
        throw std::runtime_error("marker codec self-test adaptive admission differs");
    }
    const std::string short_text = std::string(200U, 'x') + " one 123 and another 000000001";
    const auto short_bytes = std::as_bytes(std::span(short_text));
    if (encode_marker_payload(short_bytes, short_bytes.size(), encode)) {
        throw std::runtime_error("marker codec self-test admitted a short run count");
    }
    Bytes opaque(4096U);
    for (std::size_t i = 0; i < opaque.size(); ++i) {
        opaque[i] = static_cast<std::byte>(i);
    }
    if (encode_marker_payload(opaque, opaque.size(), encode)) {
        throw std::runtime_error("marker codec self-test admitted full-byte opaque control");
    }
    std::cout << "marker_codec_record_checks=5\n";
}

// Purpose: Prove compact selection is a strict complete-payload improvement over the prior representation.
// Inputs: Exact literal numeric fields, a shared base policy and three different size ceilings.
// Outputs: Exact selected subtype/body, no equal-size or ordinary candidate, and exact decoder-only restoration.
void test_compact_selection() {
    std::string text;
    for (unsigned row = 0U; row < 1024U; ++row) {
        text += "time=" + std::to_string(1000000U + row) + ",voltage=0000" + std::to_string(row % 10U) +
                ",reading=" + std::to_string(row % 47U) + ".00\n";
    }
    const auto source = std::as_bytes(std::span(text));
    StructuredCodecWorkspace encoder(source.size(), 1);
    Counters counts;
    const auto record = encoder.encode_record(source, Policy::PortfolioMarkers, counts);
    if (record[0] <= std::byte{1}) {
        throw std::runtime_error("compact selection fixture lost its structured choice");
    }
    const auto expected = compact_record(record);
    const auto winner = encoder.select_compact_payload(source, Policy::PortfolioMarkers, source.size(), counts);
    const auto strict = encoder.select_compact_payload(source, Policy::PortfolioMarkers, expected.size() + 1U, counts);
    if (!winner || *winner != expected || strict != winner ||
        encoder.select_compact_payload(source, Policy::PortfolioMarkers, expected.size(), counts) ||
        encoder.select_compact_payload(source, Policy::Plain, source.size(), counts) ||
        encoder.select_compact_payload(source, Policy::PortfolioMarkers, 2U, counts)) {
        throw std::runtime_error("compact complete-payload size rule differs");
    }
    StructuredCodecWorkspace decoder(source.size());
    Bytes restored(source.size());
    decoder.restore_compact_payload(*winner, restored);
    if (!std::ranges::equal(source, restored)) {
        throw std::runtime_error("compact selection decoded bytes differ");
    }
    const auto expect_invalid = [](const auto& action) {
        try {
            action();
        } catch (const std::invalid_argument&) {
            return;
        }
        throw std::runtime_error("compact payload contract accepted an invalid request");
    };
    expect_invalid(
        [&] { (void)encoder.select_compact_payload(source, Policy::PortfolioMarkers, source.size() + 1U, counts); });
    expect_invalid([&] { decoder.restore_compact_payload({}, restored); });
    for (const auto kind : {std::byte{0}, std::byte{1}}) {
        const std::array ordinary{kind, std::byte{0}, std::byte{1}};
        expect_invalid([&] { decoder.restore_compact_payload(ordinary, restored); });
    }
    std::cout << "compact_selection_checks=10\n";
}

// Purpose: Propagate an observer failure without leaving the reusable high-effort context at the wrong level.
// Inputs: Complete ordinary source, a failing synchronous observer and an independent base workspace.
// Outputs: Cancellation at a completed high frame and exact base output on reuse; public callback failure propagates.
void test_cooperative_codec_checkpoint() {
    Bytes source(4096U);
    for (std::size_t i = 0U; i < source.size(); ++i) {
        source[i] = static_cast<std::byte>((i / 17U) & 255U);
    }
    bool cancel = true;
    unsigned calls = 0U;
    const ProgressCheckpoint checkpoint = [&] {
        if (++calls == 2U && cancel) {
            throw std::runtime_error("structured checkpoint cancelled");
        }
    };
    CodecWorkspace interrupted(source.size(), 1, &checkpoint);
    CodecWorkspace reference(source.size(), 1);
    bool failed = false;
    try {
        (void)interrupted.encode_high_ordinary(source, 19);
    } catch (const std::runtime_error& error) {
        failed = std::string_view(error.what()) == "structured checkpoint cancelled";
    }
    if (!failed || calls != 2U) {
        throw std::runtime_error("structured high checkpoint did not propagate");
    }
    cancel = false;
    if (!std::ranges::equal(interrupted.encode(source), reference.encode(source))) {
        throw std::runtime_error("structured checkpoint changed base effort");
    }
    cancel = true;
    calls = 0U;
    StructuredCodecWorkspace encoder(source.size(), 1, &checkpoint);
    Counters counts;
    failed = false;
    try {
        (void)encoder.encode_record(source, Policy::Plain, counts);
    } catch (const std::runtime_error& error) {
        failed = std::string_view(error.what()) == "structured checkpoint cancelled";
    }
    if (!failed || calls != 2U) {
        throw std::runtime_error("structured public checkpoint did not propagate");
    }
    cancel = false;
    StructuredCodecWorkspace independent(source.size(), 1);
    Counters reference_counts;
    if (encoder.encode_record(source, Policy::Plain, counts) !=
        independent.encode_record(source, Policy::Plain, reference_counts)) {
        throw std::runtime_error("structured callback changed complete record");
    }
    std::cout << "cooperative_codec_checkpoint_checks=4\n";
}

// Purpose: Check the exact high-ratio minimum and restoration of the base effort.
// Inputs: None; distinct structured, ordinary and full-byte sources.
// Outputs: Three complete exact record comparisons and base-context reuse checks.
void test_maximum_portfolio() {
    constexpr std::size_t block = 64U * 1024U;
    CodecWorkspace codec(block, 1);
    CodecWorkspace base(block, 1);
    CodecWorkspace high19(block, 19);
    CodecWorkspace high22(block, 22);
    std::string text;
    for (std::size_t i = 0; i < 128U; ++i) {
        text += "x=" + std::to_string(i) + ";y=000001;z=1.00\n";
    }
    Bytes ordinary(4096U);
    Bytes opaque(4096U);
    std::uint32_t state = 12345U;
    for (std::size_t i = 0; i < opaque.size(); ++i) {
        state = state * 1664525U + 1013904223U;
        opaque[i] = static_cast<std::byte>(state >> 24U);
        ordinary[i] = static_cast<std::byte>(state >> 28U);
    }
    for (const auto source : {View(std::as_bytes(std::span(text))), View(ordinary), View(opaque)}) {
        Counters base_counts;
        const auto prior = encode_record_impl(source, Policy::PortfolioMarkers, base, base_counts);
        auto expected = prior;
        Counters high_counts;
        for (auto* reference : {&high19, &high22}) {
            const auto frame = encode_record_impl(source, Policy::Plain, *reference, high_counts);
            if (frame.size() < expected.size()) {
                expected = frame;
            }
        }
        Counters maximum_counts;
        const auto actual = encode_record_impl(source, Policy::PortfolioMaximum, codec, maximum_counts);
        Bytes restored(source.size());
        restore_record_impl(actual, restored, codec);
        if (!std::ranges::equal(source, restored)) {
            throw std::runtime_error("maximum portfolio source restoration differs");
        }
        Counters adaptive_counts;
        const auto ordinary_record = encode_record_impl(source, Policy::Plain, base, base_counts);
        const auto admitted =
            admit_high_ordinary(Policy::PortfolioMaximumAdaptive, ordinary_record.size() - kRecordBytes, prior);
        const auto adaptive = encode_record_impl(source, Policy::PortfolioMaximumAdaptive, codec, adaptive_counts);
        if (adaptive != (admitted ? expected : prior) || adaptive_counts.high_plain_trials != (admitted ? 2U : 0U) ||
            adaptive_counts.full_trials > 4U || adaptive_counts.sample_frames > 141U) {
            throw std::runtime_error("adaptive maximum portfolio admission differs");
        }
        restore_record_impl(adaptive, restored, codec);
        Counters after_counts;
        if (actual != expected || !std::ranges::equal(source, restored) || maximum_counts.high_plain_trials != 2U ||
            maximum_counts.full_trials > 4U || maximum_counts.sample_frames > 141U ||
            encode_record_impl(source, Policy::PortfolioMarkers, codec, after_counts) != prior ||
            after_counts.high_plain_trials != 0U) {
            throw std::runtime_error("maximum portfolio exact minimum or context reuse differs");
        }
    }
    Bytes boundary(kRecordBytes + 70U);
    boundary[0] = std::byte{kLiteralRecordKind};
    if (admit_high_ordinary(Policy::PortfolioMaximumAdaptive, 100U, boundary) ||
        !admit_high_ordinary(Policy::PortfolioMaximum, 100U, boundary)) {
        throw std::runtime_error("maximum portfolio structured threshold differs");
    }
    boundary.resize(kRecordBytes + 71U);
    if (!admit_high_ordinary(Policy::PortfolioMaximumAdaptive, 100U, boundary)) {
        throw std::runtime_error("maximum portfolio threshold boundary differs");
    }
    boundary[0] = std::byte{1};
    boundary.resize(kRecordBytes + 70U);
    if (!admit_high_ordinary(Policy::PortfolioMaximumAdaptive, 100U, boundary)) {
        throw std::runtime_error("maximum portfolio ordinary admission differs");
    }
    std::cout << "maximum_portfolio_record_checks=6\nmaximum_admission_boundary_checks=3\n";
}

// Purpose: Prove that fresh archive verification needs no compression workspace.
// Inputs: None; actual ordinary and transformed frames from the pinned codec.
// Outputs: Exact readback with lazy inverse storage and zero encoder workspace.
void test_decode_only_workspace() {
    constexpr std::size_t block_bytes = 64U * 1024U;
    CodecWorkspace writer(block_bytes, 1);
    CodecWorkspace reader(block_bytes);
    Bytes input(4096U);
    for (std::size_t i = 0U; i < input.size(); ++i) {
        input[i] = static_cast<std::byte>(i / 4U);
    }
    const auto plain = make_record(input.size(), writer.encode(input), {}, false);
    Bytes restored(input.size());
    restore_record_impl(plain, restored, reader);
    if (input != restored || reader.scratch_bytes() != 0U || reader.workspace_bytes() != 0U) {
        throw std::runtime_error("decode-only ordinary workspace differs");
    }
    const NumericTransform selected{NumericMode::DeltaBitPlane, 4U};
    const auto transformed = make_record(input.size(), writer.encode(input, selected), selected, false);
    restore_record_impl(transformed, restored, reader);
    if (input != restored || reader.scratch_bytes() < input.size() || reader.scratch_bytes() > block_bytes ||
        reader.workspace_bytes() != 0U) {
        throw std::runtime_error("decode-only transformed workspace differs");
    }
    restore_record_impl(plain, restored, reader);
    if (input != restored || reader.workspace_bytes() != 0U) {
        throw std::runtime_error("decode-only repeated ordinary readback differs");
    }
    std::cout << "decode_only_workspace_checks=3\n";
}

// Purpose: Check the public workspace contract independently of the command parser.
// Inputs: Small bounded source, decoder-only and high-effort workspaces, and invalid requests.
// Outputs: Requires explicit validation before candidate work and exact decode after a valid encode.
void test_reusable_workspace_contract() {
    const auto expect_invalid = [](const auto& action) {
        try {
            action();
        } catch (const std::invalid_argument&) {
            return;
        }
        throw std::runtime_error("structured workspace accepted an invalid request");
    };
    expect_invalid([] { StructuredCodecWorkspace invalid(0U); });
    expect_invalid([] { StructuredCodecWorkspace invalid(kResearchMaxBlockBytes + 1U); });
    expect_invalid([] { StructuredCodecWorkspace invalid(64U, 0); });
    expect_invalid([] { StructuredCodecWorkspace invalid(64U, 23); });
    std::array<std::byte, 64> source{};
    StructuredCodecWorkspace encoder(source.size(), 19);
    StructuredCodecWorkspace base(source.size(), 1);
    StructuredCodecWorkspace decoder(source.size());
    std::array<std::byte, 65> oversized{};
    Counters counters;
    expect_invalid([&] { (void)base.encode_record(oversized, Policy::Plain, counters); });
    expect_invalid([&] { (void)base.encode_record(source, static_cast<Policy>(-1), counters); });
    expect_invalid([&] { (void)encoder.encode_record(source, Policy::Portfolio, counters); });
    expect_invalid([&] { (void)encoder.encode_record({}, Policy::Plain, counters); });
    expect_invalid([&] { (void)decoder.encode_record(source, Policy::Plain, counters); });
    const auto record = encoder.encode_record(source, Policy::Plain, counters);
    std::array<std::byte, 64> restored{};
    decoder.restore_record(record, restored);
    if (restored != source) {
        throw std::runtime_error("structured workspace public readback differs");
    }
    expect_invalid([&] { decoder.restore_record(record, {}); });
    expect_invalid([&] { decoder.restore_record(record, oversized); });
    std::cout << "reusable_workspace_checks=12\n";
}

}  // namespace

void run_structured_codec_selftests() {
    for (const auto& descriptor : structured_detail::kPolicies) {
        if (parse_policy(descriptor.name) != descriptor.policy) {
            throw std::runtime_error("structured research policy registry differs");
        }
        if (schema_for_policy(descriptor.policy) !=
                "flitzzip.numeric-cpu-probe.v" + std::to_string(descriptor.schema_version) ||
            is_maximum_policy(descriptor.policy) != (descriptor.policy == Policy::PortfolioMaximum ||
                                                     descriptor.policy == Policy::PortfolioMaximumAdaptive)) {
            throw std::runtime_error("structured research policy metadata differs");
        }
    }
    if (static_cast<std::size_t>(std::ranges::count(policy_usage(), '|')) + 1U != structured_detail::kPolicies.size()) {
        throw std::runtime_error("structured research policy usage differs");
    }
    std::cout << "policy_registry_checks=" << structured_detail::kPolicies.size() << '\n';
    test_reusable_workspace_contract();
    test_compact_numeric_bodies();
    test_compact_selection();
    test_cooperative_codec_checkpoint();
    test_numeric_transforms();
    test_numeric_byte_codes();
    test_decimal_transforms();
    test_record_codec();
    test_literal_columns();
    test_literal_codec();
    test_palette_transforms();
    test_palette_frequency_pruning();
    std::cout << "palette_frequency_bound_checks=4\n";
    test_palette_packed_count();
    std::cout << "palette_packed_count_checks=128\n";
    test_palette_codec();
    test_shared_samples();
    test_portfolio_codec();
    test_marker_transform_contracts();
    std::cout << "marker_transform_exact_checks=4\n";
    test_marker_codec();
    test_maximum_portfolio();
    test_decode_only_workspace();
    test_scratch_record_readback();
    std::cout << "scratch_record_readback_checks=3\n";
}

}  // namespace flitzzip::research

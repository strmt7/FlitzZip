#include "numeric_transform.hpp"
#include "palette_codec.hpp"
#include "numeric_decimal.hpp"
#include "literal_codec.hpp"

#include "core/checksum.hpp"
#include "zstd/zstd_runtime.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace flitzzip::research {

void test_numeric_transforms();
void test_decimal_transforms();
void test_literal_columns();
void test_palette_transforms();

namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
using Clock = std::chrono::steady_clock;
constexpr std::size_t kMiB = 1024U * 1024U;
constexpr std::size_t kRecordBytes = 10U;
constexpr std::size_t kFileHeaderBytes = 22U;
constexpr std::size_t kSampleBytes = 32U * 1024U;
constexpr std::uint8_t kDecimalRecordKind = 8U;
constexpr std::uint8_t kLiteralRecordKind = 9U;
constexpr std::uint8_t kPaletteRecordKind = 10U;
constexpr std::array<std::uint8_t, 3> kWidths{2U, 4U, 8U};
constexpr std::array<NumericMode, 6> kModes{NumericMode::Shuffle,       NumericMode::DeltaShuffle,
                                            NumericMode::XorShuffle,    NumericMode::BitPlane,
                                            NumericMode::DeltaBitPlane, NumericMode::XorBitPlane};

enum class Policy { Plain, Sampled, Oracle, Decimal, Hybrid, Text, TextNumeric, TextMixed, Palette, HybridPalette };

bool is_text_policy(Policy policy) {
    return policy == Policy::Text || policy == Policy::TextNumeric || policy == Policy::TextMixed;
}

bool is_palette_policy(Policy policy) {
    return policy == Policy::Palette || policy == Policy::HybridPalette;
}

std::string_view schema_for_policy(Policy policy) {
    if (is_palette_policy(policy)) {
        return "flitzzip.numeric-cpu-probe.v5";
    }
    if (policy == Policy::TextMixed) {
        return "flitzzip.numeric-cpu-probe.v4";
    }
    if (is_text_policy(policy)) {
        return "flitzzip.numeric-cpu-probe.v3";
    }
    if (policy == Policy::Decimal || policy == Policy::Hybrid) {
        return "flitzzip.numeric-cpu-probe.v2";
    }
    return "flitzzip.numeric-cpu-probe.v1";
}

struct Counters {
    std::size_t screened_widths = 0;
    std::size_t sample_frames = 0;
    std::size_t full_trials = 0;
};

struct ContextOwner {
    void operator()(ZstdCompressionContext* context) const noexcept {
        zstd_runtime().free_compression_context(context);
    }
};

struct DecoderOwner {
    void operator()(ZstdDecompressionStream* context) const noexcept {
        zstd_runtime().free_decompression_stream(context);
    }
};

// Own one pinned-runtime encoder, one decoder and bounded reusable scratch.
// Each trial starts an independent checksummed frame with the exact input
// length; only storage capacity survives across frames.
class CodecWorkspace {
  public:
    CodecWorkspace(std::size_t block_bytes, int level)
        : context_(zstd_runtime().create_compression_context()), decoder_(zstd_runtime().create_decompression_stream()),
          transformed_(block_bytes), trial_(frame_bound(block_bytes)) {
        if (!context_ || !decoder_) {
            throw std::runtime_error("numeric research codec context allocation failed");
        }
        check(zstd_runtime().set_compression_parameter(context_.get(), kZstdCompressionLevelParameter, level));
        check(zstd_runtime().set_compression_parameter(context_.get(), kZstdContentChecksumParameter, 1));
        check(zstd_runtime().set_compression_parameter(context_.get(), kZstdContentSizeParameter, 1));
    }

    // Purpose: Encode exactly one source or transformed sample into reusable storage.
    // Inputs: Source is nonempty and at most the admitted block extent; selected
    // transform determines the lossless permutation. The returned view borrows
    // this workspace until the next encode call.
    // Outputs: A complete checksummed Zstandard frame; throws on codec failure.
    View encode(View source, NumericTransform selected = {}) {
        auto input = source;
        if (selected.mode != NumericMode::Plain) {
            auto transformed = std::span(transformed_).first(source.size());
            transform_numeric_bytes(source, transformed, selected);
            input = transformed;
        }
        const auto& zstd = zstd_runtime();
        check(zstd.set_compression_source_size(context_.get(), input.size()));
        ZstdInputBuffer in{input.data(), input.size(), 0U};
        ZstdOutputBuffer out{trial_.data(), trial_.size(), 0U};
        const auto remaining = zstd.compress_stream(context_.get(), &out, &in, ZstdEndDirective::End);
        check(remaining);
        if (remaining != 0U || in.pos != input.size() || out.pos == 0U) {
            throw std::runtime_error("numeric research frame did not finish within its bound");
        }
        return View(trial_).first(out.pos);
    }

    // Purpose: Restore one complete checksummed frame and invert its transform.
    // Inputs: Frame is borrowed from a research record; output is its exact
    // admitted decoded extent and selected identifies the recorded transform.
    // Outputs: Writes every restored byte or throws; no prior frame is needed.
    void decode(View frame, std::span<std::byte> output, NumericTransform selected) {
        auto target = selected.mode == NumericMode::Plain ? output : std::span(transformed_).first(output.size());
        decode_frame(frame, target);
        if (selected.mode != NumericMode::Plain) {
            transform_numeric_bytes(target, output, selected, true);
        }
    }

    // Purpose: Restore the smaller bit-verified decimal intermediate and its original bytes.
    // Inputs: A just-created checksummed frame, original word width and exact output span.
    // Outputs: Independent source reconstruction; the intermediate must fit the bounded scratch.
    void decode_decimal(View frame, std::span<std::byte> output, std::uint8_t width) {
        const auto intermediate = zstd_runtime().frame_content_size(frame.data(), frame.size());
        if (intermediate == 0U || intermediate >= output.size() || intermediate > transformed_.size()) {
            throw std::runtime_error("decimal research frame extent differs from its record");
        }
        auto target = std::span(transformed_).first(static_cast<std::size_t>(intermediate));
        decode_frame(frame, target);
        decode_decimal_payload(target, width, output);
    }

    [[nodiscard]] std::size_t workspace_bytes() const {
        return zstd_runtime().compression_workspace_bytes(context_.get());
    }

  private:
    void decode_frame(View frame, std::span<std::byte> output) {
        const auto& zstd = zstd_runtime();
        if (zstd.first_frame_size(frame.data(), frame.size()) != frame.size() ||
            zstd.frame_content_size(frame.data(), frame.size()) != output.size()) {
            throw std::runtime_error("numeric research frame extent differs from its record");
        }
        const auto written = zstd.decompress_block_with_context(decoder_.get(), output.data(), output.size(),
                                                                frame.data(), frame.size());
        check(written);
        if (written != output.size()) {
            throw std::runtime_error("numeric research decoded length mismatch");
        }
    }

    static void check(std::size_t status) {
        if (zstd_runtime().is_error(status)) {
            throw std::runtime_error(zstd_runtime().error_name(status));
        }
    }

    static std::size_t frame_bound(std::size_t source_size) {
        const auto bound = zstd_runtime().block_compress_bound(source_size);
        check(bound);
        return bound;
    }

    std::unique_ptr<ZstdCompressionContext, ContextOwner> context_;
    std::unique_ptr<ZstdDecompressionStream, DecoderOwner> decoder_;
    Bytes transformed_;
    Bytes trial_;
};

// Purpose: Sample the beginning, middle and end without changing word alignment.
// Inputs: One nonempty bounded source block; all returned views borrow it.
// Outputs: Up to three disjoint 32 KiB windows, or one short complete block.
std::vector<View> sample_windows(View source) {
    if (source.size() <= 3U * kSampleBytes) {
        return {source};
    }
    const auto last = (source.size() - kSampleBytes) / 8U * 8U;
    const auto middle = last / 16U * 8U;
    return {source.first(kSampleBytes), source.subspan(middle, kSampleBytes), source.subspan(last, kSampleBytes)};
}

// Purpose: Choose one statistically plausible word width before codec trials.
// Inputs: Aligned samples and exclusive accounting; no filename/type hint.
// Outputs: The smallest width capturing at least 90% of the strongest
// admitted lane-information score, or zero. Require 0.12 bits/byte in a
// majority of probes; repeated narrow lane structure should not cause all
// its wider multiples to be compressed speculatively.
std::uint8_t choose_width(std::span<const View> samples, Counters& counters) {
    std::array<double, kWidths.size()> scores{};
    for (std::size_t index = 0; index < kWidths.size(); ++index) {
        double total = 0;
        std::size_t wins = 0;
        for (const auto sample : samples) {
            const auto gain = numeric_lane_information(sample, kWidths[index]);
            total += gain;
            wins += gain >= 0.12;
        }
        if (wins > samples.size() / 2U) {
            scores[index] = total;
            ++counters.screened_widths;
        }
    }
    const auto best = *std::ranges::max_element(scores);
    if (best == 0.0) {
        return 0;
    }
    for (std::size_t index = 0; index < kWidths.size(); ++index) {
        if (scores[index] >= best * 0.9) {
            return kWidths[index];
        }
    }
    return 0;
}

using ResearchCandidate = std::variant<NumericTransform, DecimalPlan>;

struct CandidateFrame {
    View bytes;
    std::uint8_t kind;
    std::uint8_t width;
};

// Purpose: Produce one actual checksummed candidate frame without retaining full trial storage.
// Inputs: Borrowed source, selected research candidate and exclusive codec workspace.
// Outputs: Frame view valid until the next encode, or no candidate if the
// decimal intermediate cannot fit the source extent.
std::optional<CandidateFrame> encode_candidate_frame(View source, const ResearchCandidate& candidate,
                                                     CodecWorkspace& codec) {
    if (const auto* numeric = std::get_if<NumericTransform>(&candidate)) {
        return CandidateFrame{codec.encode(source, *numeric),
                              static_cast<std::uint8_t>(static_cast<unsigned>(numeric->mode) + 1U), numeric->width};
    }
    const auto& decimal = std::get<DecimalPlan>(candidate);
    if (const auto intermediate = encode_decimal_payload(source, decimal)) {
        return CandidateFrame{codec.encode(*intermediate), kDecimalRecordKind, decimal.width};
    }
    return std::nullopt;
}

// Purpose: Admit at most one width's six equal-length transforms and four decimal plans.
// Inputs: Aligned samples, explicit research policy and accounting; no filename or schema hint.
// Outputs: Ordered deterministic sample candidates; ordinary and oracle policies do not call this.
std::vector<ResearchCandidate> sample_candidates(std::span<const View> samples, Policy policy, Counters& counters) {
    std::vector<ResearchCandidate> result;
    if (policy == Policy::Sampled || policy == Policy::Hybrid) {
        if (const auto width = choose_width(samples, counters); width != 0U) {
            for (const auto mode : kModes) {
                result.emplace_back(NumericTransform{mode, width});
            }
        }
    }
    if (policy == Policy::Decimal || policy == Policy::Hybrid) {
        for (const auto plan : decimal_candidates(samples)) {
            result.emplace_back(plan);
        }
    }
    return result;
}

// Purpose: Rank independent actual sample frames across the admitted transform families.
// Inputs: Immutable source, explicit policy, exclusive codec and accounting.
// Outputs: At most one full trial saving at least 10% in aggregate and winning
// a majority of probes. Hybrid shares the baseline and caps sample frames
// at 33 per block, not a product-level or unbounded search.
std::optional<ResearchCandidate> select_candidate(View source, Policy policy, CodecWorkspace& codec,
                                                  Counters& counters) {
    const auto samples = sample_windows(source);
    const auto candidates = sample_candidates(samples, policy, counters);
    if (candidates.empty()) {
        return std::nullopt;
    }
    std::array<std::size_t, 3> ordinary{};
    std::size_t baseline = 0;
    for (std::size_t index = 0; index < samples.size(); ++index) {
        ordinary[index] = std::min(samples[index].size(), codec.encode(samples[index]).size());
        baseline += ordinary[index];
        ++counters.sample_frames;
    }
    std::optional<ResearchCandidate> selected;
    auto best = baseline;
    for (const auto& candidate : candidates) {
        // Preserve the original equal-length selector's small-sample cutoff.
        if (baseline < 256U && std::holds_alternative<NumericTransform>(candidate)) {
            continue;
        }
        std::size_t total = 0;
        std::size_t wins = 0;
        bool admitted = true;
        for (std::size_t index = 0; index < samples.size(); ++index) {
            const auto frame = encode_candidate_frame(samples[index], candidate, codec);
            if (!frame) {
                admitted = false;
                break;
            }
            const auto size = frame->kind == kDecimalRecordKind ? frame->bytes.size()
                                                                : std::min(samples[index].size(), frame->bytes.size());
            total += size;
            wins += size < ordinary[index];
            ++counters.sample_frames;
        }
        if (admitted && total < best && total * 10U <= baseline * 9U && wins > samples.size() / 2U) {
            best = total;
            selected = candidate;
        }
    }
    return selected;
}

void put_u32(std::span<std::byte> record, std::size_t offset, std::uint32_t value) {
    for (std::size_t index = 0; index < 4U; ++index) {
        record[offset + index] = static_cast<std::byte>(value >> (index * 8U));
    }
}

std::uint32_t get_u32(View record, std::size_t offset) {
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < 4U; ++index) {
        value |= static_cast<std::uint32_t>(record[offset + index]) << (index * 8U);
    }
    return value;
}

// Purpose: Materialize a complete in-memory research record including descriptor.
// Inputs: Original source extent, stored payload, research kind and width.
// Payload is bounded and remains borrowed. Outputs: Owns the ten-byte
// descriptor and actual raw or checksummed frame bytes.
Bytes make_record_kind(std::size_t source_size, View payload, std::uint8_t kind, std::uint8_t width) {
    Bytes result(kRecordBytes + payload.size());
    result[0] = static_cast<std::byte>(kind);
    result[1] = static_cast<std::byte>(width);
    put_u32(result, 2U, static_cast<std::uint32_t>(source_size));
    put_u32(result, 6U, static_cast<std::uint32_t>(payload.size()));
    std::ranges::copy(payload, result.begin() + kRecordBytes);
    return result;
}

Bytes make_record(std::size_t source_size, View payload, NumericTransform selected, bool raw) {
    const auto kind = raw ? 0U : static_cast<unsigned>(selected.mode) + 1U;
    return make_record_kind(source_size, payload, static_cast<std::uint8_t>(kind), selected.width);
}

// Purpose: Evaluate at most one complete palette candidate after bounded samples.
// Inputs: Original block, ordinary stored payload extent and exclusive codec.
// Outputs: Serialized palette record only when it saves at least 3% of the
// ordinary payload; codec calls and completed trials are accounted separately.
std::optional<Bytes> palette_record(View source, std::size_t baseline, CodecWorkspace& codec, Counters& counters) {
    const auto samples = sample_windows(source);
    std::array<std::size_t, 3> ordinary{};
    for (std::size_t i = 0; i < samples.size(); ++i) {
        ordinary[i] = std::min(samples[i].size(), codec.encode(samples[i]).size());
        ++counters.sample_frames;
    }
    const PaletteFrameEncoder encode = [&codec](View bytes, NumericTransform transform) {
        return codec.encode(bytes, transform);
    };
    const auto selected =
        select_palette_plan(samples, std::span(ordinary).first(samples.size()), encode, counters.sample_frames);
    if (selected) {
        if (const auto payload = encode_palette_payload(source, *selected, encode)) {
            ++counters.full_trials;
            if (payload->size() * 100U <= baseline * 97U) {
                return make_record_kind(source.size(), *payload, kPaletteRecordKind, selected->width);
            }
        }
    }
    return std::nullopt;
}

// Purpose: Retain the baseline or a smaller exact transform representation.
// Inputs: Nonempty source, explicit independent research policy and exclusive codec.
// Outputs: Serialized record; sampled/decimal/hybrid trial at most one complete
// transform and require at least 3% payload savings. Oracle is numeric size research.
Bytes encode_record(View source, Policy policy, CodecWorkspace& codec, Counters& counters) {
    const auto plain = codec.encode(source);
    auto result = plain.size() < source.size() ? make_record(source.size(), plain, {}, false)
                                               : make_record(source.size(), source, {}, true);
    const auto baseline = result.size() - kRecordBytes;
    const auto consider = [&](const ResearchCandidate& candidate) {
        if (const auto frame = encode_candidate_frame(source, candidate, codec)) {
            ++counters.full_trials;
            if (frame->bytes.size() < result.size() - kRecordBytes &&
                (policy == Policy::Oracle || frame->bytes.size() * 100U <= baseline * 97U)) {
                result = make_record_kind(source.size(), frame->bytes, frame->kind, frame->width);
            }
        }
    };
    if (is_text_policy(policy)) {
        const auto encode = [&codec](View input) { return codec.encode(input); };
        const auto literal_policy = policy == Policy::Text          ? LiteralPolicy::Columns
                                    : policy == Policy::TextNumeric ? LiteralPolicy::Fixed
                                                                    : LiteralPolicy::Mixed;
        if (const auto payload = encode_literal_payload(source, baseline * 97U / 100U, literal_policy, encode)) {
            ++counters.full_trials;
            result = make_record_kind(source.size(), *payload, kLiteralRecordKind, 0U);
        }
    } else if (policy == Policy::Oracle) {
        for (const auto width : kWidths) {
            for (const auto mode : kModes) {
                consider(NumericTransform{mode, width});
            }
        }
    } else if (policy != Policy::Plain && policy != Policy::Palette && baseline >= 256U) {
        const auto numeric_policy = policy == Policy::HybridPalette ? Policy::Hybrid : policy;
        if (const auto selected = select_candidate(source, numeric_policy, codec, counters)) {
            consider(*selected);
        }
    }
    if (is_palette_policy(policy) && baseline >= 256U) {
        if (auto palette = palette_record(source, baseline, codec, counters);
            palette && palette->size() < result.size()) {
            result = std::move(*palette);
        }
    }
    return result;
}

// Purpose: Independently consume the serialized in-memory record, not encoder state.
// Inputs: Just-created research record and exact caller-owned output buffer.
// Outputs: Restored bytes; descriptor and actual payload lengths must agree.
void restore_record(View record, std::span<std::byte> output, CodecWorkspace& codec) {
    if (record.size() < kRecordBytes || get_u32(record, 2U) != output.size() ||
        get_u32(record, 6U) != record.size() - kRecordBytes) {
        throw std::runtime_error("research record geometry mismatch");
    }
    const auto kind = static_cast<unsigned>(record[0]);
    const auto width = static_cast<std::uint8_t>(record[1]);
    const auto payload = record.subspan(kRecordBytes);
    if (kind == 0U) {
        if (width != 0U || payload.size() != output.size()) {
            throw std::runtime_error("research raw record geometry mismatch");
        }
        std::ranges::copy(payload, output.begin());
    } else if (kind == kDecimalRecordKind) {
        codec.decode_decimal(payload, output, width);
    } else if (kind == kLiteralRecordKind) {
        if (width != 0U) {
            throw std::runtime_error("literal research record width must be zero");
        }
        const auto decode = [&codec](View frame, std::span<std::byte> target) { codec.decode(frame, target, {}); };
        decode_literal_payload(payload, output, decode);
    } else if (kind == kPaletteRecordKind) {
        const PaletteFrameDecoder decode = [&codec](View frame, std::span<std::byte> target, NumericTransform mode) {
            codec.decode(frame, target, mode);
        };
        decode_palette_payload(payload, width, output, decode);
    } else {
        if (kind > static_cast<unsigned>(NumericMode::XorBitPlane) + 1U) {
            throw std::runtime_error("invalid research numeric kind");
        }
        codec.decode(payload, output, {static_cast<NumericMode>(kind - 1U), width});
    }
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
        restore_record(record, restored, codec);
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
    const auto plain = encode_record(source, Policy::Plain, codec, plain_counters);
    const auto sampled = encode_record(source, Policy::Sampled, codec, sampled_counters);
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
    restore_record(decimal_record, decimal_restored, codec);
    if (!std::ranges::equal(decimal_view, decimal_restored)) {
        throw std::runtime_error("decimal codec self-test frame readback differs");
    }
    ++checks;
    Counters decimal_counters;
    const auto decimal_selected = encode_record(decimal_view, Policy::Decimal, codec, decimal_counters);
    restore_record(decimal_selected, decimal_restored, codec);
    if (!std::ranges::equal(decimal_view, decimal_restored) || decimal_counters.full_trials > 1U ||
        decimal_counters.sample_frames > 15U) {
        throw std::runtime_error("decimal codec self-test violated exact bounded selection");
    }
    ++checks;
    Counters hybrid_counters;
    const auto hybrid = encode_record(decimal_view, Policy::Hybrid, codec, hybrid_counters);
    restore_record(hybrid, decimal_restored, codec);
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
        restore_record(record, restored, codec);
        if (!std::ranges::equal(input, restored)) {
            throw std::runtime_error("literal codec self-test frame readback differs");
        }
        ++checks;
        Counters counters;
        const auto lane = policy == LiteralPolicy::Columns ? Policy::Text
                          : policy == LiteralPolicy::Fixed ? Policy::TextNumeric
                                                           : Policy::TextMixed;
        const auto selected = encode_record(input, lane, codec, counters);
        restore_record(selected, restored, codec);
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
    restore_record(record, restored, codec);
    if (input != restored) {
        throw std::runtime_error("palette codec self-test exact frame readback differs");
    }
    unsigned checks = 1U;
    for (const auto policy : {Policy::Palette, Policy::HybridPalette}) {
        Counters counters;
        const auto selected = encode_record(input, policy, codec, counters);
        restore_record(selected, restored, codec);
        if (input != restored || counters.full_trials > (policy == Policy::Palette ? 1U : 2U) ||
            counters.sample_frames > (policy == Policy::Palette ? 111U : 144U)) {
            throw std::runtime_error("palette codec self-test violated exact bounded selection");
        }
        ++checks;
    }
    std::cout << "palette_codec_record_checks=" << checks << '\n';
}

struct Summary {
    double encode_seconds = 0;
    double restore_seconds = 0;
    std::uint64_t record_bytes = 0;
    std::uint64_t decoded_bytes = 0;
    std::uint32_t original_crc = 0;
    std::uint32_t restored_crc = 0;
    std::size_t records = 0;
    std::size_t peak_encoder_workspace = 0;
    Counters counters;
};

// Purpose: Time one in-memory record and independently restore exact bytes.
// Inputs: Source is preloaded outside the timers; restored is equally sized.
// Outputs: Updates whole-run accounting and prints the actual selected record.
void measure_record(View source, std::span<std::byte> restored, Policy policy, CodecWorkspace& codec,
                    Summary& summary) {
    summary.original_crc = crc32(source, summary.original_crc);
    const auto begin = Clock::now();
    const auto record = encode_record(source, policy, codec, summary.counters);
    const auto encoded = Clock::now();
    restore_record(record, restored, codec);
    summary.restored_crc = crc32(restored, summary.restored_crc);
    const auto finished = Clock::now();
    if (!std::ranges::equal(source, restored)) {
        throw std::runtime_error("native numeric research readback differs");
    }
    summary.encode_seconds += std::chrono::duration<double>(encoded - begin).count();
    summary.restore_seconds += std::chrono::duration<double>(finished - encoded).count();
    summary.record_bytes += record.size();
    summary.decoded_bytes += source.size();
    ++summary.records;
    summary.peak_encoder_workspace = std::max(summary.peak_encoder_workspace, codec.workspace_bytes());
    std::cout << "record=" << summary.records << ',' << static_cast<unsigned>(record[0]) << ','
              << static_cast<unsigned>(record[1]) << ',' << source.size() << ',' << record.size() - kRecordBytes
              << '\n';
}

// Purpose: Read one explicitly admitted local file, one block at a time.
// Inputs: File is stable during the run, has at most max_bytes, and is not
// modified. Policy/level are independent research settings, not product levels.
// Outputs: Verified records and modeled complete wrapper bytes; zero archive
// writes. Wall-clock I/O is outside the reported encode/restore intervals.
void probe_file(const std::filesystem::path& path, std::uint64_t max_bytes, std::size_t block_bytes, int level,
                Policy policy) {
    if (!std::filesystem::is_regular_file(path)) {
        throw std::invalid_argument("numeric research requires a regular input file");
    }
    const auto size = std::filesystem::file_size(path);
    const auto name_bytes = path.filename().u8string().size();
    if (size > max_bytes || name_bytes > 65535U) {
        throw std::invalid_argument("numeric research input exceeds its admitted limit");
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("cannot open numeric research input");
    }
    CodecWorkspace codec(block_bytes, level);
    Bytes source(block_bytes);
    Bytes restored(block_bytes);
    Summary summary;
    while (summary.decoded_bytes < size) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(block_bytes, size - summary.decoded_bytes));
        stream.read(reinterpret_cast<char*>(source.data()), static_cast<std::streamsize>(count));
        if (stream.gcount() != static_cast<std::streamsize>(count)) {
            throw std::runtime_error("numeric research input changed or read failed");
        }
        measure_record(View(source).first(count), std::span(restored).first(count), policy, codec, summary);
    }
    if (stream.peek() != std::char_traits<char>::eof() || stream.bad() ||
        summary.original_crc != summary.restored_crc) {
        throw std::runtime_error("numeric research full-file extent or CRC differs");
    }
    std::cout << std::setprecision(12) << "schema=" << schema_for_policy(policy) << '\n'
              << "decoded_bytes=" << summary.decoded_bytes << '\n'
              << "serialized_record_bytes=" << summary.record_bytes << '\n'
              << "modeled_file_bytes=" << summary.record_bytes + kFileHeaderBytes + name_bytes << '\n'
              << "records=" << summary.records << '\n'
              << "original_crc32=" << summary.original_crc << '\n'
              << "restored_crc32=" << summary.restored_crc << '\n'
              << "encode_seconds=" << summary.encode_seconds << '\n'
              << "restore_crc_seconds=" << summary.restore_seconds << '\n'
              << "peak_observed_encoder_workspace_bytes=" << summary.peak_encoder_workspace << '\n'
              << "screened_widths=" << summary.counters.screened_widths << '\n'
              << "sample_frames=" << summary.counters.sample_frames << '\n'
              << "full_transform_trials=" << summary.counters.full_trials << '\n'
              << "archive_writes=0\nverified=1\n";
}

unsigned parse_unsigned(std::wstring_view text) {
    if (text.empty() || text.size() > 5U || std::ranges::any_of(text, [](wchar_t c) { return c < L'0' || c > L'9'; })) {
        throw std::invalid_argument("expected a bounded unsigned integer");
    }
    unsigned value = 0;
    for (const auto digit : text) {
        value = value * 10U + static_cast<unsigned>(digit - L'0');
    }
    return value;
}

Policy parse_policy(std::wstring_view text) {
    using Pair = std::pair<std::wstring_view, Policy>;
    constexpr std::array policies{Pair{L"plain", Policy::Plain},
                                  Pair{L"sampled", Policy::Sampled},
                                  Pair{L"oracle", Policy::Oracle},
                                  Pair{L"decimal", Policy::Decimal},
                                  Pair{L"hybrid", Policy::Hybrid},
                                  Pair{L"text", Policy::Text},
                                  Pair{L"text-numeric", Policy::TextNumeric},
                                  Pair{L"text-mixed", Policy::TextMixed},
                                  Pair{L"palette", Policy::Palette},
                                  Pair{L"hybrid-palette", Policy::HybridPalette}};
    for (const auto& [name, policy] : policies) {
        if (text == name) {
            return policy;
        }
    }
    throw std::invalid_argument("policy must be plain, sampled, oracle, decimal, hybrid, text, text-numeric, "
                                "text-mixed, palette or hybrid-palette");
}

}  // namespace
}  // namespace flitzzip::research

// Purpose: Run an explicitly selected standalone CPU research lane.
// Inputs: UTF-16 arguments (Windows CRT); positional input, maximum MiB,
// block KiB, Zstd level and policy, or --self-test. No archive reader command.
// Outputs: Exact roundtrip diagnostics on stdout and zero on success, nonzero
// on invalid or failed work; never writes a FLZIP archive or release artifact.
int wmain(int argc, wchar_t** argv) {
    using namespace flitzzip::research;
    try {
        if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test") {
            test_numeric_transforms();
            test_decimal_transforms();
            test_record_codec();
            test_literal_columns();
            test_literal_codec();
            test_palette_transforms();
            test_palette_codec();
            return 0;
        }
        if (argc != 6) {
            std::cerr << "Usage: flitzzip_numeric_research INPUT MAX_MIB BLOCK_KIB ZSTD_LEVEL "
                         "plain|sampled|oracle|decimal|hybrid|text|text-numeric|text-mixed|palette|hybrid-palette\n"
                      << "       flitzzip_numeric_research --self-test\n";
            return 2;
        }
        const auto max_mib = parse_unsigned(argv[2]);
        const auto block_kib = parse_unsigned(argv[3]);
        const auto level = parse_unsigned(argv[4]);
        const auto policy = parse_policy(argv[5]);
        const auto maximum_level = policy == Policy::Plain ? 22U : 9U;
        if (max_mib < 1U || max_mib > 2048U || block_kib < 64U || block_kib > 8192U ||
            (block_kib & (block_kib - 1U)) != 0U || level < 1U || level > maximum_level) {
            throw std::invalid_argument("max MiB 1-2048, block KiB power-of-two 64-8192, "
                                        "Zstd level 1-22 plain or 1-9 other research policies required");
        }
        probe_file(std::filesystem::path(argv[1]), std::uint64_t{max_mib} * kMiB, block_kib * 1024U,
                   static_cast<int>(level), policy);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "numeric research: " << error.what() << '\n';
        return 1;
    }
}

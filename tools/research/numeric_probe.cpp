#include "numeric_transform.hpp"
#include "palette_codec.hpp"
#include "scratch_archive.hpp"
#include "numeric_decimal.hpp"
#include "literal_codec.hpp"
#include "marker_codec.hpp"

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
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace flitzzip::research {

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

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
using Clock = std::chrono::steady_clock;
constexpr std::size_t kMiB = 1024U * 1024U;
constexpr std::size_t kRecordBytes = kResearchRecordHeaderBytes;
constexpr std::size_t kFileHeaderBytes = kResearchFileHeaderBytes;
constexpr std::size_t kSampleBytes = 32U * 1024U;
constexpr std::uint8_t kDecimalRecordKind = 8U;
constexpr std::uint8_t kLiteralRecordKind = 9U;
constexpr std::uint8_t kPaletteRecordKind = 10U;
constexpr std::uint8_t kMarkerRecordKind = 11U;
constexpr std::array<std::uint8_t, 3> kWidths{2U, 4U, 8U};
constexpr std::array<NumericMode, 6> kModes{NumericMode::Shuffle,       NumericMode::DeltaShuffle,
                                            NumericMode::XorShuffle,    NumericMode::BitPlane,
                                            NumericMode::DeltaBitPlane, NumericMode::XorBitPlane};

enum class Policy {
    Plain,
    Sampled,
    Oracle,
    Decimal,
    Hybrid,
    Text,
    TextNumeric,
    TextMixed,
    Palette,
    HybridPalette,
    Portfolio,
    Markers,
    PortfolioMarkers,
    PortfolioAdaptive,
    PortfolioMaximum,
    PortfolioMaximumAdaptive
};

bool is_text_policy(Policy policy) {
    return policy == Policy::Text || policy == Policy::TextNumeric || policy == Policy::TextMixed;
}

bool is_palette_policy(Policy policy) {
    return policy == Policy::Palette || policy == Policy::HybridPalette;
}

bool is_portfolio_policy(Policy policy) {
    return policy == Policy::Portfolio || policy == Policy::PortfolioMarkers || policy == Policy::PortfolioAdaptive ||
           policy == Policy::PortfolioMaximum || policy == Policy::PortfolioMaximumAdaptive;
}

bool is_marker_policy(Policy policy) {
    return policy == Policy::Markers || policy == Policy::PortfolioMarkers || policy == Policy::PortfolioAdaptive ||
           policy == Policy::PortfolioMaximum || policy == Policy::PortfolioMaximumAdaptive;
}

bool is_maximum_policy(Policy policy) {
    return policy == Policy::PortfolioMaximum || policy == Policy::PortfolioMaximumAdaptive;
}

std::string_view schema_for_policy(Policy policy) {
    if (policy == Policy::PortfolioMaximumAdaptive) {
        return "flitzzip.numeric-cpu-probe.v11";
    }
    if (policy == Policy::PortfolioMaximum) {
        return "flitzzip.numeric-cpu-probe.v10";
    }
    if (policy == Policy::PortfolioAdaptive) {
        return "flitzzip.numeric-cpu-probe.v9";
    }
    if (policy == Policy::PortfolioMarkers) {
        return "flitzzip.numeric-cpu-probe.v8";
    }
    if (policy == Policy::Markers) {
        return "flitzzip.numeric-cpu-probe.v7";
    }
    if (policy == Policy::Portfolio) {
        return "flitzzip.numeric-cpu-probe.v6";
    }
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
    std::size_t high_plain_trials = 0;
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
    // Decode-only workspaces do not allocate an encoder, its trial buffer
    // or full transform scratch. Grow only the actual inverse extent needed.
    explicit CodecWorkspace(std::size_t block_bytes)
        : decoder_(zstd_runtime().create_decompression_stream()), block_capacity_(block_bytes) {
        if (!decoder_) {
            throw std::runtime_error("numeric research decoder context allocation failed");
        }
    }

    CodecWorkspace(std::size_t block_bytes, int level) : CodecWorkspace(block_bytes) {
        level_ = level;
        context_.reset(zstd_runtime().create_compression_context());
        if (!context_) {
            throw std::runtime_error("numeric research encoder context allocation failed");
        }
        transformed_.resize(block_bytes);
        trial_.resize(frame_bound(block_bytes));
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
        if (!context_ || source.size() > block_capacity_) {
            throw std::runtime_error("numeric research encoder workspace differs");
        }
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

    // Purpose: Evaluate one stronger ordinary frame using the existing trial buffer.
    // Inputs: Borrowed source block and explicit Zstd level 19 or 22; this
    // workspace owns the encoder and retains its original structured effort.
    // Outputs: Borrowed frame until next encode; restores base effort on
    // success and records observed high-effort context bytes. Failure aborts
    // the research operation, as with other codec calls.
    View encode_high_ordinary(View source, int level) {
        if (!context_ || (level != 19 && level != 22)) {
            throw std::invalid_argument("maximum portfolio ordinary effort differs");
        }
        const auto& zstd = zstd_runtime();
        check(zstd.set_compression_parameter(context_.get(), kZstdCompressionLevelParameter, level));
        const auto frame = encode(source);
        peak_high_workspace_ = std::max(peak_high_workspace_, zstd.compression_workspace_bytes(context_.get()));
        check(zstd.set_compression_parameter(context_.get(), kZstdCompressionLevelParameter, level_));
        return frame;
    }

    // Purpose: Restore one complete checksummed frame and invert its transform.
    // Inputs: Frame is borrowed from a research record; output is its exact
    // admitted decoded extent and selected identifies the recorded transform.
    // Outputs: Writes every restored byte or throws; no prior frame is needed.
    void decode(View frame, std::span<std::byte> output, NumericTransform selected) {
        auto target = selected.mode == NumericMode::Plain ? output : inverse_scratch(output.size());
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
        if (intermediate == 0U || intermediate >= output.size() || intermediate > block_capacity_) {
            throw std::runtime_error("decimal research frame extent differs from its record");
        }
        auto target = inverse_scratch(static_cast<std::size_t>(intermediate));
        decode_frame(frame, target);
        decode_decimal_payload(target, width, output);
    }

    [[nodiscard]] std::size_t workspace_bytes() const {
        return context_ ? std::max(peak_high_workspace_, zstd_runtime().compression_workspace_bytes(context_.get()))
                        : 0U;
    }

    [[nodiscard]] std::size_t scratch_bytes() const noexcept {
        return transformed_.capacity() + trial_.capacity();
    }

  private:
    std::span<std::byte> inverse_scratch(std::size_t bytes) {
        if (bytes > block_capacity_) {
            throw std::runtime_error("numeric research inverse extent exceeds its workspace");
        }
        if (transformed_.size() < bytes) {
            // Exact replacement avoids geometric vector growth above the
            // admitted block capacity when a later inverse is larger.
            if (transformed_.capacity() < bytes) {
                Bytes resized(bytes);
                transformed_.swap(resized);
            } else {
                transformed_.resize(bytes);
            }
        }
        return std::span(transformed_).first(bytes);
    }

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

    int level_ = 0;
    std::size_t peak_high_workspace_ = 0U;
    std::unique_ptr<ZstdCompressionContext, ContextOwner> context_;
    std::unique_ptr<ZstdDecompressionStream, DecoderOwner> decoder_;
    Bytes transformed_;
    Bytes trial_;
    std::size_t block_capacity_;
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

// Share aligned windows and actual ordinary sample sizes between numeric and
// palette selectors. Reuse the already-compressed full block for short inputs.
class SampleTrials {
  public:
    SampleTrials(View source, std::size_t full_baseline)
        : windows_(sample_windows(source)), full_baseline_(full_baseline) {}

    [[nodiscard]] std::span<const View> windows() const noexcept {
        return windows_;
    }

    // Purpose: Obtain ordinary compressed sample sizes, lazily and exactly once.
    // Inputs: Exclusive codec and actual frame-trial accounting.
    // Outputs: Borrowed cached stored sizes in window order; short complete
    // blocks reuse the existing ordinary full-record decision without a trial.
    std::span<const std::size_t> ordinary(CodecWorkspace& codec, Counters& counters) {
        if (!measured_) {
            if (windows_.size() == 1U) {
                ordinary_[0] = full_baseline_;
            } else {
                for (std::size_t i = 0; i < windows_.size(); ++i) {
                    ordinary_[i] = std::min(windows_[i].size(), codec.encode(windows_[i]).size());
                    ++counters.sample_frames;
                }
            }
            measured_ = true;
        }
        return std::span(ordinary_).first(windows_.size());
    }

  private:
    std::vector<View> windows_;
    std::size_t full_baseline_;
    std::array<std::size_t, 3> ordinary_{};
    bool measured_ = false;
};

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
// Inputs: Shared aligned sample trials, explicit policy, exclusive codec and accounting.
// Outputs: At most one full trial saving at least 10% in aggregate and winning
// a majority of probes. Hybrid shares the baseline and caps sample frames
// at 33 per block, not a product-level or unbounded search.
std::optional<ResearchCandidate> select_candidate(SampleTrials& trials, Policy policy, CodecWorkspace& codec,
                                                  Counters& counters) {
    const auto samples = trials.windows();
    const auto candidates = sample_candidates(samples, policy, counters);
    if (candidates.empty()) {
        return std::nullopt;
    }
    const auto ordinary = trials.ordinary(codec, counters);
    const auto baseline = std::accumulate(ordinary.begin(), ordinary.end(), std::size_t{0});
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
// Inputs: Original block, ordinary stored payload extent, shared samples and exclusive codec.
// Outputs: Serialized palette record only when it saves at least 3% of the
// ordinary payload; codec calls and completed trials are accounted separately.
std::optional<Bytes> palette_record(View source, std::size_t baseline, SampleTrials& trials, CodecWorkspace& codec,
                                    Counters& counters) {
    const auto samples = trials.windows();
    const auto ordinary = trials.ordinary(codec, counters);
    const PaletteFrameEncoder encode = [&codec](View bytes, NumericTransform transform) {
        return codec.encode(bytes, transform);
    };
    const auto selected = select_palette_plan(samples, ordinary, encode, counters.sample_frames);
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

// Purpose: Admit expensive high ordinary trials after the complete base decision.
// Inputs: Exact ordinary payload extent and selected serialized base record.
// Outputs: Adaptive high policy can skip only an existing structured winner
// with at least 30% ordinary payload savings; exact maximum always tries both.
bool admit_high_ordinary(Policy policy, std::size_t baseline, View record) {
    if (!is_maximum_policy(policy)) {
        return false;
    }
    return policy == Policy::PortfolioMaximum || record[0] <= std::byte{1} ||
           (record.size() - kRecordBytes) * 10U > baseline * 7U;
}

// Purpose: Retain the exact minimum of the prior record and two high ordinary frames.
// Inputs: Immutable source, exclusive codec at base structured effort and
// current complete record; counters record actual high-effort ordinary calls.
// Outputs: Replaces result only on strict complete-payload savings. Format
// and earlier policy bytes remain unchanged; ties retain the prior record.
void consider_high_ordinary(View source, CodecWorkspace& codec, Counters& counters, Bytes& result) {
    for (const auto level : {19, 22}) {
        const auto frame = codec.encode_high_ordinary(source, level);
        ++counters.high_plain_trials;
        if (frame.size() < result.size() - kRecordBytes) {
            result = make_record(source.size(), frame, {}, false);
        }
    }
}

// Purpose: Retain the baseline or a smaller exact transform representation.
// Inputs: Nonempty source, explicit independent research policy and exclusive codec.
// Outputs: Serialized record; sampled/decimal/hybrid trial at most one complete
// transform and require at least 3% payload savings. Portfolio retains the
// smaller hybrid-palette or text-mixed result. The extended portfolio also
// compares the marker result. Maximum additionally compares two high-effort
// ordinary frames. Oracle is numeric size research.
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
    if (policy == Policy::Oracle) {
        for (const auto width : kWidths) {
            for (const auto mode : kModes) {
                consider(NumericTransform{mode, width});
            }
        }
    } else if (policy != Policy::Plain && policy != Policy::Markers && !is_text_policy(policy) && baseline >= 256U) {
        SampleTrials trials(source, baseline);
        if (policy != Policy::Palette) {
            const auto numeric_policy =
                policy == Policy::HybridPalette || is_portfolio_policy(policy) ? Policy::Hybrid : policy;
            if (const auto selected = select_candidate(trials, numeric_policy, codec, counters)) {
                consider(*selected);
            }
        }
        if (is_palette_policy(policy) || is_portfolio_policy(policy)) {
            if (auto palette = palette_record(source, baseline, trials, codec, counters);
                palette && palette->size() < result.size()) {
                result = std::move(*palette);
            }
        }
    }
    if (is_text_policy(policy) || is_portfolio_policy(policy)) {
        const auto encode = [&codec](View input) { return codec.encode(input); };
        const auto literal_policy = policy == Policy::Text          ? LiteralPolicy::Columns
                                    : policy == Policy::TextNumeric ? LiteralPolicy::Fixed
                                                                    : LiteralPolicy::Mixed;
        if (const auto payload = encode_literal_payload(source, baseline * 97U / 100U, literal_policy, encode)) {
            ++counters.full_trials;
            if (payload->size() < result.size() - kRecordBytes) {
                result = make_record_kind(source.size(), *payload, kLiteralRecordKind, 0U);
            }
        }
    }
    // Practical adaptive admission retains an already selected structured
    // representation. Only ordinary/raw blocks need the extra marker family.
    const auto marker_admitted = policy != Policy::PortfolioAdaptive || result[0] <= std::byte{1};
    if (is_marker_policy(policy) && marker_admitted) {
        const auto encode = [&codec](View input) { return codec.encode(input); };
        // A tighter complete-payload budget cannot lose a winning marker
        // record; it can skip numeric frames when the skeleton alone loses.
        const auto budget = std::min(baseline * 97U / 100U, result.size() - kRecordBytes - 1U);
        if (const auto payload = encode_marker_payload(source, budget, encode)) {
            ++counters.full_trials;
            result = make_record_kind(source.size(), *payload, kMarkerRecordKind, 0U);
        }
    }
    if (admit_high_ordinary(policy, baseline, result)) {
        consider_high_ordinary(source, codec, counters, result);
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
    } else if (kind == kMarkerRecordKind) {
        if (width != 0U) {
            throw std::runtime_error("marker research record width must be zero");
        }
        const auto decode = [&codec](View frame, std::span<std::byte> target) { codec.decode(frame, target, {}); };
        decode_marker_payload(payload, output, decode);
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
        const auto numeric = encode_record(input, Policy::HybridPalette, codec, numeric_counts);
        const auto text = encode_record(input, Policy::TextMixed, codec, literal_counts);
        const auto portfolio = encode_record(input, Policy::Portfolio, codec, combined_counts);
        Bytes restored(input.size());
        restore_record(portfolio, restored, codec);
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
    restore_record(record, restored, codec);
    if (!std::ranges::equal(input, restored)) {
        throw std::runtime_error("marker codec self-test exact frame readback differs");
    }
    Counters old_counts;
    Counters marker_counts;
    Counters combined_counts;
    const auto old = encode_record(input, Policy::Portfolio, codec, old_counts);
    const auto marker = encode_record(input, Policy::Markers, codec, marker_counts);
    const auto combined = encode_record(input, Policy::PortfolioMarkers, codec, combined_counts);
    const auto& expected = old.size() <= marker.size() ? old : marker;
    restore_record(combined, restored, codec);
    if (combined != expected || !std::ranges::equal(input, restored) || marker_counts.full_trials > 1U ||
        combined_counts.full_trials > 4U || combined_counts.sample_frames > 141U) {
        throw std::runtime_error("marker codec self-test extended portfolio differs");
    }
    Counters adaptive_counts;
    const auto adaptive = encode_record(input, Policy::PortfolioAdaptive, codec, adaptive_counts);
    const auto& adaptive_expected = old[0] <= std::byte{1} && marker.size() < old.size() ? marker : old;
    restore_record(adaptive, restored, codec);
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
        const auto prior = encode_record(source, Policy::PortfolioMarkers, base, base_counts);
        auto expected = prior;
        Counters high_counts;
        for (auto* reference : {&high19, &high22}) {
            const auto frame = encode_record(source, Policy::Plain, *reference, high_counts);
            if (frame.size() < expected.size()) {
                expected = frame;
            }
        }
        Counters maximum_counts;
        const auto actual = encode_record(source, Policy::PortfolioMaximum, codec, maximum_counts);
        Bytes restored(source.size());
        restore_record(actual, restored, codec);
        if (!std::ranges::equal(source, restored)) {
            throw std::runtime_error("maximum portfolio source restoration differs");
        }
        Counters adaptive_counts;
        const auto ordinary_record = encode_record(source, Policy::Plain, base, base_counts);
        const auto admitted =
            admit_high_ordinary(Policy::PortfolioMaximumAdaptive, ordinary_record.size() - kRecordBytes, prior);
        const auto adaptive = encode_record(source, Policy::PortfolioMaximumAdaptive, codec, adaptive_counts);
        if (adaptive != (admitted ? expected : prior) || adaptive_counts.high_plain_trials != (admitted ? 2U : 0U) ||
            adaptive_counts.full_trials > 4U || adaptive_counts.sample_frames > 141U) {
            throw std::runtime_error("adaptive maximum portfolio admission differs");
        }
        restore_record(adaptive, restored, codec);
        Counters after_counts;
        if (actual != expected || !std::ranges::equal(source, restored) || maximum_counts.high_plain_trials != 2U ||
            maximum_counts.full_trials > 4U || maximum_counts.sample_frames > 141U ||
            encode_record(source, Policy::PortfolioMarkers, codec, after_counts) != prior ||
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
    restore_record(plain, restored, reader);
    if (input != restored || reader.scratch_bytes() != 0U || reader.workspace_bytes() != 0U) {
        throw std::runtime_error("decode-only ordinary workspace differs");
    }
    const NumericTransform selected{NumericMode::DeltaBitPlane, 4U};
    const auto transformed = make_record(input.size(), writer.encode(input, selected), selected, false);
    restore_record(transformed, restored, reader);
    if (input != restored || reader.scratch_bytes() < input.size() || reader.scratch_bytes() > block_bytes ||
        reader.workspace_bytes() != 0U) {
        throw std::runtime_error("decode-only transformed workspace differs");
    }
    restore_record(plain, restored, reader);
    if (input != restored || reader.workspace_bytes() != 0U) {
        throw std::runtime_error("decode-only repeated ordinary readback differs");
    }
    std::cout << "decode_only_workspace_checks=3\n";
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
              << "full_transform_trials=" << summary.counters.full_trials << '\n';
    if (is_maximum_policy(policy)) {
        std::cout << "high_plain_trials=" << summary.counters.high_plain_trials << '\n';
    }
    std::cout << "archive_writes=0\nverified=1\n";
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
                                  Pair{L"hybrid-palette", Policy::HybridPalette},
                                  Pair{L"portfolio", Policy::Portfolio},
                                  Pair{L"markers", Policy::Markers},
                                  Pair{L"portfolio-markers", Policy::PortfolioMarkers},
                                  Pair{L"portfolio-adaptive", Policy::PortfolioAdaptive},
                                  Pair{L"portfolio-max", Policy::PortfolioMaximum},
                                  Pair{L"portfolio-max-adaptive", Policy::PortfolioMaximumAdaptive}};
    for (const auto& [name, policy] : policies) {
        if (text == name) {
            return policy;
        }
    }
    throw std::invalid_argument("policy must be plain, sampled, oracle, decimal, hybrid, text, text-numeric, "
                                "text-mixed, palette, hybrid-palette, portfolio, markers, portfolio-markers, "
                                "portfolio-adaptive, portfolio-max or portfolio-max-adaptive");
}

struct ProbeSettings {
    std::uint64_t max_bytes;
    std::size_t block_bytes;
    int level;
    Policy policy;
};

std::uint64_t parse_max_bytes(std::wstring_view text) {
    const auto max_mib = parse_unsigned(text);
    if (max_mib < 1U || max_mib > 2048U) {
        throw std::invalid_argument("research maximum MiB must be 1-2048");
    }
    return std::uint64_t{max_mib} * kMiB;
}

ProbeSettings parse_probe_settings(wchar_t** args) {
    const auto max_bytes = parse_max_bytes(args[0]);
    const auto block_kib = parse_unsigned(args[1]);
    const auto level = parse_unsigned(args[2]);
    const auto policy = parse_policy(args[3]);
    const auto maximum_level = policy == Policy::Plain ? 22U : 9U;
    if (block_kib < 64U || block_kib > 8192U || (block_kib & (block_kib - 1U)) != 0U || level < 1U ||
        level > maximum_level) {
        throw std::invalid_argument(
            "block KiB power-of-two 64-8192, Zstd level 1-22 plain or 1-9 other research policies required");
    }
    return {max_bytes, block_kib * 1024U, static_cast<int>(level), policy};
}

void print_scratch_report(std::string_view operation, const ScratchArchiveReport& report, const CodecWorkspace& codec,
                          Clock::time_point start) {
    const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << std::setprecision(12) << "schema=flitzzip.scratch-archive.v1\noperation=" << operation
              << "\narchive_bytes=" << report.archive_bytes << "\ndecoded_bytes=" << report.decoded_bytes
              << "\nrecords=" << report.records << "\noriginal_crc32=" << report.crc32
              << "\nelapsed_seconds=" << elapsed << "\ncodec_scratch_bytes=" << codec.scratch_bytes()
              << "\nencoder_workspace_bytes=" << codec.workspace_bytes() << "\nverified=1\n";
}

// Purpose: Materialize exactly the selected research records and read the actual file back.
// Inputs: Explicit source/output paths and admitted native research settings.
// Outputs: Verified FZC1 development file; ordinary product archives remain untouched.
void write_scratch(const std::filesystem::path& input, const std::filesystem::path& output, ProbeSettings settings) {
    const auto start = Clock::now();
    CodecWorkspace codec(settings.block_bytes, settings.level);
    Counters counters;
    const ResearchRecordEncoder encode = [&](View bytes) {
        return encode_record(bytes, settings.policy, codec, counters);
    };
    const ResearchRecordDecoder decode = [&](View record, std::span<std::byte> target) {
        restore_record(record, target, codec);
    };
    const auto report = write_scratch_archive(input, output, settings.max_bytes, settings.block_bytes, encode, decode);
    print_scratch_report("write", report, codec, start);
}

// Purpose: Verify or restore a just-created research file in a fresh process.
// Inputs: Explicit archive path, original extent cap and optional new output path.
// Outputs: Complete actual file readback; no production format accepted.
void read_scratch(const std::filesystem::path& archive, std::uint64_t max_bytes,
                  const std::optional<std::filesystem::path>& output) {
    const auto start = Clock::now();
    CodecWorkspace codec(kResearchMaxBlockBytes);
    const ResearchRecordDecoder decode = [&](View record, std::span<std::byte> target) {
        restore_record(record, target, codec);
    };
    const auto report = output ? restore_scratch_archive(archive, *output, max_bytes, decode)
                               : verify_scratch_archive(archive, max_bytes, decode);
    print_scratch_report(output ? "restore" : "verify", report, codec, start);
}

}  // namespace
}  // namespace flitzzip::research

// Purpose: Run an explicitly selected standalone CPU research lane.
// Inputs: UTF-16 arguments (Windows CRT); positional input, maximum MiB,
// block KiB, Zstd level and policy, --self-test, or explicit scratch-file modes.
// Outputs: Exact roundtrip diagnostics on stdout and zero on success, nonzero
// on invalid or failed work; never writes a FLZIP archive or release artifact.
int wmain(int argc, wchar_t** argv) {
    using namespace flitzzip::research;
    try {
        if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test") {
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
            return 0;
        }
        const auto command = argc > 1 ? std::wstring_view(argv[1]) : std::wstring_view{};
        if (command == L"--write-scratch" && argc == 8) {
            write_scratch(argv[2], argv[7], parse_probe_settings(argv + 3));
            return 0;
        }
        if (command == L"--verify-scratch" && argc == 4) {
            read_scratch(argv[2], parse_max_bytes(argv[3]), std::nullopt);
            return 0;
        }
        if (command == L"--restore-scratch" && argc == 5) {
            read_scratch(argv[2], parse_max_bytes(argv[3]), std::filesystem::path(argv[4]));
            return 0;
        }
        if (argc != 6 || command == L"--write-scratch" || command == L"--verify-scratch" ||
            command == L"--restore-scratch") {
            std::cerr
                << "Usage: flitzzip_numeric_research INPUT MAX_MIB BLOCK_KIB ZSTD_LEVEL "
                   "plain|sampled|oracle|decimal|hybrid|text|text-numeric|text-mixed|palette|hybrid-palette|portfolio|"
                   "markers|portfolio-markers|portfolio-adaptive|portfolio-max|portfolio-max-adaptive\n"
                << "       flitzzip_numeric_research --self-test\n"
                << "       flitzzip_numeric_research --write-scratch INPUT MAX_MIB BLOCK_KIB LEVEL POLICY OUTPUT\n"
                << "       flitzzip_numeric_research --verify-scratch ARCHIVE MAX_MIB\n"
                << "       flitzzip_numeric_research --restore-scratch ARCHIVE MAX_MIB OUTPUT\n";
            return 2;
        }
        const auto settings = parse_probe_settings(argv + 2);
        probe_file(std::filesystem::path(argv[1]), settings.max_bytes, settings.block_bytes, settings.level,
                   settings.policy);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "numeric research: " << error.what() << '\n';
        return 1;
    }
}

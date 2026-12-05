#include "structured_codec_detail.hpp"
#include "structured_policy_detail.hpp"
#include "numeric_transform.hpp"
#include "palette_codec.hpp"
#include "numeric_decimal.hpp"
#include "literal_codec.hpp"
#include "marker_codec.hpp"

#include "zstd/zstd_runtime.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace flitzzip::structured {

namespace structured_detail {

// Purpose: Identify the literal-only and numeric-literal policies.
// Inputs: One research policy. Outputs: True only for the named candidate family.
bool is_text_policy(Policy policy) {
    return policy == Policy::Text || policy == Policy::TextNumeric || policy == Policy::TextMixed;
}

// Purpose: Identify the palette-capable independent numeric policies.
// Inputs: One research policy. Outputs: True only for the named candidate family.
bool is_palette_policy(Policy policy) {
    return policy == Policy::Palette || policy == Policy::HybridPalette;
}

// Purpose: Identify policies combining numeric/palette and literal candidates.
// Inputs: One research policy. Outputs: True only for the named candidate family.
bool is_portfolio_policy(Policy policy) {
    return policy == Policy::Portfolio || policy == Policy::PortfolioMarkers || policy == Policy::PortfolioAdaptive ||
           policy == Policy::PortfolioMaximum || policy == Policy::PortfolioMaximumAdaptive;
}

// Purpose: Identify policies that admit digit marker candidates.
// Inputs: One research policy. Outputs: True only for the named candidate family.
bool is_marker_policy(Policy policy) {
    return policy == Policy::Markers || policy == Policy::PortfolioMarkers || policy == Policy::PortfolioAdaptive ||
           policy == Policy::PortfolioMaximum || policy == Policy::PortfolioMaximumAdaptive;
}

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

// A logical prior winner can be represented by size/kind alone in the
// native selector. Research retains its complete ordinary record because
// it may actually serialize that record; structured candidates own theirs.
struct RecordWinner {
    std::size_t stored_bytes = 0U;
    std::byte kind{};
    Bytes record;

    // Purpose: Replace the logical winner with a materialized complete record.
    // Inputs: Owned FZC1 candidate already selected by strict size comparison.
    // Outputs: Updates logical body size, subtype and exclusive record ownership.
    void retain(Bytes candidate) {
        stored_bytes = candidate.size() - kRecordBytes;
        kind = candidate.front();
        record = std::move(candidate);
    }
};

// Purpose: Admit expensive high ordinary trials after the complete base decision.
// Inputs: Exact ordinary baseline, selected subtype and selected stored body extent.
// Outputs: Adaptive high policy skips a structured winner saving at least 30%; exact maximum tries both.
bool admit_high_ordinary_choice(Policy policy, std::size_t baseline, std::byte kind, std::size_t stored_bytes) {
    if (!is_maximum_policy(policy)) {
        return false;
    }
    return policy == Policy::PortfolioMaximum || kind <= std::byte{1} || stored_bytes * 10U > baseline * 7U;
}

bool admit_high_ordinary(Policy policy, std::size_t baseline, View record) {
    if (!is_maximum_policy(policy)) {
        return false;
    }
    return admit_high_ordinary_choice(policy, baseline, record[0], record.size() - kRecordBytes);
}

// Purpose: Retain the exact minimum of the prior record and two high ordinary frames.
// Inputs: Immutable source, exclusive codec at base structured effort and
// current logical winner; counters record actual high-effort ordinary calls.
// Outputs: Replaces result only on strict complete-payload savings; ties retain the previous result.
void consider_high_ordinary(View source, CodecWorkspace& codec, Counters& counters, RecordWinner& result) {
    for (const auto level : {19, 22}) {
        const auto frame = codec.encode_high_ordinary(source, level);
        ++counters.high_plain_trials;
        if (frame.size() < result.stored_bytes) {
            result.retain(make_record(source.size(), frame, {}, false));
        }
    }
}

// Purpose: Evaluate the exact existing candidate policy against an admitted logical ordinary baseline.
// Inputs: Nonempty source, explicit policy, reusable codec, counters and current logical winner.
// Outputs: Retains the same strict candidate/tie ordering; materializes a record only for a selected representation.
void consider_record_candidates(View source, Policy policy, CodecWorkspace& codec, Counters& counters,
                                RecordWinner& result) {
    const auto baseline = result.stored_bytes;
    const auto consider = [&](const ResearchCandidate& candidate) {
        if (const auto frame = encode_candidate_frame(source, candidate, codec)) {
            ++counters.full_trials;
            if (frame->bytes.size() < result.stored_bytes &&
                (policy == Policy::Oracle || frame->bytes.size() * 100U <= baseline * 97U)) {
                result.retain(make_record_kind(source.size(), frame->bytes, frame->kind, frame->width));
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
                palette && palette->size() - kRecordBytes < result.stored_bytes) {
                result.retain(std::move(*palette));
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
            if (payload->size() < result.stored_bytes) {
                result.retain(make_record_kind(source.size(), *payload, kLiteralRecordKind, 0U));
            }
        }
    }
    // Practical adaptive admission retains an already selected structured
    // representation. Only ordinary/raw blocks need the extra marker family.
    const auto marker_admitted = policy != Policy::PortfolioAdaptive || result.kind <= std::byte{1};
    if (is_marker_policy(policy) && marker_admitted) {
        const auto encode = [&codec](View input) { return codec.encode(input); };
        // A tighter complete-payload budget cannot lose a winning marker
        // record; it can skip numeric frames when the skeleton alone loses.
        const auto budget = std::min(baseline * 97U / 100U, result.stored_bytes - 1U);
        if (const auto payload = encode_marker_payload(source, budget, encode)) {
            ++counters.full_trials;
            result.retain(make_record_kind(source.size(), *payload, kMarkerRecordKind, 0U));
        }
    }
    if (admit_high_ordinary_choice(policy, baseline, result.kind, result.stored_bytes)) {
        consider_high_ordinary(source, codec, counters, result);
    }
    codec.checkpoint();
}

// Purpose: Retain the complete prior research record or the exact smaller candidate.
// Inputs: Nonempty source, explicit policy and exclusive codec.
// Outputs: Owned FZC1 record; all previous research framing and candidate ordering remain identical.
Bytes encode_record_impl(View source, Policy policy, CodecWorkspace& codec, Counters& counters) {
    const auto plain = codec.encode(source);
    RecordWinner result;
    result.retain(plain.size() < source.size() ? make_record(source.size(), plain, {}, false)
                                               : make_record(source.size(), source, {}, true));
    consider_record_candidates(source, policy, codec, counters, result);
    return std::move(result.record);
}

// Purpose: Reuse the already measured native base frame as the logical research ordinary baseline.
// Inputs: Source, one explicit native structured policy and the actual unchecksummed base frame size.
// Outputs: Materialized structured candidate only if it wins the same logical selection as before.
Bytes select_record_from_native_reference(View source, Policy policy, CodecWorkspace& codec, Counters& counters,
                                          std::size_t ordinary_base_frame_bytes) {
    // The pinned Zstd one-shot paths share the source-sized parameters and
    // compression body. Setting the checksum flag changes one header bit and
    // appends exactly four bytes (RFC 8878). Preserve the prior raw tie rule.
    constexpr std::size_t content_checksum_bytes = 4U;
    const auto checksummed = ordinary_base_frame_bytes + content_checksum_bytes;
    RecordWinner result{.stored_bytes = std::min(source.size(), checksummed),
                        .kind = checksummed < source.size() ? std::byte{1} : std::byte{0}};
    codec.checkpoint();
    consider_record_candidates(source, policy, codec, counters, result);
    return std::move(result.record);
}

// Purpose: Restore an admitted subtype/width and body into the exact output extent.
// Inputs: Complete body, subtype metadata, exclusive output and decoder workspace.
// Outputs: Writes every output byte or raises the existing exact codec diagnostic.
void restore_record_body(unsigned kind, std::uint8_t width, View payload, std::span<std::byte> output,
                         CodecWorkspace& codec) {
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

// Purpose: Independently consume one complete serialized research record.
// Inputs: Borrowed research record and exact caller-owned output.
// Outputs: Restored bytes; descriptor and actual payload lengths must agree.
void restore_record_impl(View record, std::span<std::byte> output, CodecWorkspace& codec) {
    if (record.size() < kRecordBytes || get_u32(record, 2U) != output.size() ||
        get_u32(record, 6U) != record.size() - kRecordBytes) {
        throw std::runtime_error("research record geometry mismatch");
    }
    const auto kind = static_cast<unsigned>(record[0]);
    const auto width = static_cast<std::uint8_t>(record[1]);
    const auto payload = record.subspan(kRecordBytes);
    restore_record_body(kind, width, payload, output, codec);
}

}  // namespace structured_detail

bool is_maximum_policy(Policy policy) noexcept {
    const auto* descriptor = structured_detail::policy_descriptor(policy);
    return descriptor && descriptor->high_ordinary;
}

namespace {

// Purpose: Bound a reusable research codec extent before allocating its workspace.
// Inputs: Positive maximum record extent in bytes.
// Outputs: Returns the admitted extent or throws invalid_argument.
std::size_t validate_workspace_extent(std::size_t bytes) {
    if (bytes == 0U || bytes > kResearchMaxBlockBytes) {
        throw std::invalid_argument("structured codec workspace extent differs");
    }
    return bytes;
}

// Purpose: Admit a pinned research encoder effort before creating its context.
// Inputs: Numeric level; only the plain policy may later use levels above nine.
// Outputs: Returns an effort from one through 22 or throws invalid_argument.
int validate_workspace_effort(int level) {
    if (level < 1 || level > 22) {
        throw std::invalid_argument("structured codec workspace effort differs");
    }
    return level;
}

}  // namespace

struct StructuredCodecWorkspace::Impl {
    explicit Impl(std::size_t block_bytes) : extent(validate_workspace_extent(block_bytes)), codec(extent) {}
    Impl(std::size_t block_bytes, int requested_level, const ProgressCheckpoint* checkpoint)
        : extent(validate_workspace_extent(block_bytes)), level(validate_workspace_effort(requested_level)),
          codec(extent, level, checkpoint) {}

    // Purpose: Validate one reusable encoder request independently of its envelope.
    // Inputs: Borrowed source and named policy. Outputs: Returns or throws before codec work.
    void validate_encode(std::span<const std::byte> source, Policy policy) const {
        if (source.empty() || source.size() > extent || level == 0 || (level > 9 && policy != Policy::Plain) ||
            !structured_detail::policy_descriptor(policy)) {
            throw std::invalid_argument("structured codec encode request differs from its workspace policy");
        }
    }
    const std::size_t extent;
    const int level = 0;
    structured_detail::CodecWorkspace codec;
};

StructuredCodecWorkspace::StructuredCodecWorkspace(std::size_t block_bytes)
    : impl_(std::make_unique<Impl>(block_bytes)) {}

StructuredCodecWorkspace::StructuredCodecWorkspace(std::size_t block_bytes, int level,
                                                   const ProgressCheckpoint* checkpoint)
    : impl_(std::make_unique<Impl>(block_bytes, level, checkpoint)) {}

StructuredCodecWorkspace::~StructuredCodecWorkspace() = default;

std::vector<std::byte> StructuredCodecWorkspace::encode_record(std::span<const std::byte> source, Policy policy,
                                                               Counters& counters) {
    impl_->validate_encode(source, policy);
    return structured_detail::encode_record_impl(source, policy, impl_->codec, counters);
}

namespace {

// Purpose: Convert a selected complete structured record to its compact native body.
// Inputs: An optional materialized record and strict previous native stored-size ceiling.
// Outputs: Owned subtype/width/body, with no replacement on missing, ordinary, equal or larger results.
std::optional<std::vector<std::byte>> compact_record_if_smaller(std::vector<std::byte> record,
                                                                std::size_t previous_stored_bytes) {
    constexpr auto compact_prefix = kCompactPrefixBytes;
    constexpr auto omitted_lengths = kResearchRecordHeaderBytes - compact_prefix;
    if (record.empty() || record[0] <= std::byte{1} || record.size() - omitted_lengths >= previous_stored_bytes) {
        return std::nullopt;
    }
    record.erase(record.begin() + compact_prefix, record.begin() + kResearchRecordHeaderBytes);
    return std::optional{std::move(record)};
}

// Purpose: Admit the actual native winner size and avoid unnecessary candidate work.
// Inputs: Immutable source and previous stored extent. Outputs: True when a compact body might win.
bool admit_compact_ceiling(std::span<const std::byte> source, std::size_t previous_stored_bytes) {
    if (previous_stored_bytes > source.size()) {
        throw std::invalid_argument("structured compact payload ceiling exceeds source extent");
    }
    return previous_stored_bytes > kCompactPrefixBytes;
}

}  // namespace

std::optional<std::vector<std::byte>>
StructuredCodecWorkspace::select_compact_payload(std::span<const std::byte> source, Policy policy,
                                                 std::size_t previous_stored_bytes, Counters& counters) {
    impl_->validate_encode(source, policy);
    if (!admit_compact_ceiling(source, previous_stored_bytes)) {
        return std::nullopt;
    }
    return compact_record_if_smaller(structured_detail::encode_record_impl(source, policy, impl_->codec, counters),
                                     previous_stored_bytes);
}

std::optional<std::vector<std::byte>> StructuredCodecWorkspace::select_compact_payload_from_native_reference(
    std::span<const std::byte> source, Policy policy, std::size_t previous_stored_bytes,
    std::size_t ordinary_base_frame_bytes, Counters& counters) {
    impl_->validate_encode(source, policy);
    const auto& zstd = zstd_runtime();
    const auto bound = zstd.block_compress_bound(source.size());
    if ((policy != Policy::PortfolioAdaptive && policy != Policy::PortfolioMarkers) || zstd.is_error(bound) ||
        ordinary_base_frame_bytes == 0U || ordinary_base_frame_bytes > bound) {
        throw std::invalid_argument("structured native reference or policy differs");
    }
    if (!admit_compact_ceiling(source, previous_stored_bytes)) {
        return std::nullopt;
    }
    return compact_record_if_smaller(structured_detail::select_record_from_native_reference(
                                         source, policy, impl_->codec, counters, ordinary_base_frame_bytes),
                                     previous_stored_bytes);
}

// Purpose: Admit a full lag trial only when its aligned sample frames plausibly improve the actual incumbent.
// Inputs: Original block, selected lag, preceding complete payload and exclusive codec.
// Outputs: True for a bounded small full trial or a majority/aggregate sample improvement.
static bool admit_lag16_full_trial(std::span<const std::byte> source, std::uint8_t lag,
                                   std::size_t previous_stored_bytes, structured_detail::CodecWorkspace& codec,
                                   Counters& counters) {
    constexpr std::size_t sample_limit = 32768U;
    const auto row_bytes = 2U * static_cast<std::size_t>(lag);
    const auto sample_bytes = sample_limit / row_bytes * row_bytes;
    if (source.size() <= 3U * sample_bytes) {
        return true;
    }
    const auto last = (source.size() - sample_bytes) / row_bytes * row_bytes;
    const auto middle = ((source.size() - sample_bytes) / 2U) / row_bytes * row_bytes;
    const std::array starts{std::size_t{0}, middle, last};
    const auto scaled_previous = static_cast<std::uint64_t>(previous_stored_bytes) * sample_bytes;
    std::uint64_t stored = 0U;
    unsigned wins = 0U;
    for (const auto start : starts) {
        const auto frame = codec.encode_lag16(source.subspan(start, sample_bytes), lag);
        ++counters.sample_frames;
        const auto payload = frame.size() + kLag16PrefixBytes;
        stored += payload;
        wins += 100ULL * payload * source.size() <= 95ULL * scaled_previous;
    }
    // One atypical header/content window may be worse; two windows must
    // independently predict a 5% gain and the aggregate remains bounded.
    return wins >= 2U && 100ULL * stored * source.size() <= 115ULL * scaled_previous * starts.size();
}

std::optional<std::vector<std::byte>>
StructuredCodecWorkspace::select_native_lag16_payload(std::span<const std::byte> source,
                                                      std::size_t previous_stored_bytes, Counters& counters) {
    impl_->validate_encode(source, Policy::PortfolioAdaptive);
    if (!admit_compact_ceiling(source, previous_stored_bytes) || previous_stored_bytes <= kLag16PrefixBytes) {
        return std::nullopt;
    }
    const auto lag = select_lag16(source);
    if (!lag || !admit_lag16_full_trial(source, *lag, previous_stored_bytes, impl_->codec, counters)) {
        return std::nullopt;
    }
    const auto frame = impl_->codec.encode_lag16(source, *lag);
    ++counters.full_trials;
    const auto stored = frame.size() + kLag16PrefixBytes;
    // A new required wire version is worthwhile only for a meaningful gain.
    if (stored >= previous_stored_bytes || 100ULL * stored > 97ULL * previous_stored_bytes) {
        return std::nullopt;
    }
    std::vector<std::byte> payload;
    payload.reserve(stored);
    payload.push_back(static_cast<std::byte>(kLag16CompactKind));
    payload.push_back(std::byte{2});
    payload.push_back(static_cast<std::byte>(*lag));
    payload.insert(payload.end(), frame.begin(), frame.end());
    return payload;
}

void StructuredCodecWorkspace::restore_compact_payload(std::span<const std::byte> payload,
                                                       std::span<std::byte> output) {
    if (output.empty() || output.size() > impl_->extent || payload.size() < 3U || payload.size() >= output.size()) {
        throw std::invalid_argument("structured compact payload geometry differs");
    }
    const auto kind = std::to_integer<unsigned>(payload[0]);
    if (kind == kLag16CompactKind) {
        if (payload.size() <= kLag16PrefixBytes || payload[1] != std::byte{2}) {
            throw std::invalid_argument("structured lag-16 compact geometry differs");
        }
        const auto lag = std::to_integer<std::uint8_t>(payload[2]);
        if (lag < 2U || lag > 32U) {
            throw std::invalid_argument("structured lag-16 compact lag differs");
        }
        impl_->codec.decode_lag16(payload.subspan(kLag16PrefixBytes), output, lag);
        return;
    }
    if (kind < 2U || kind > structured_detail::kMarkerRecordKind) {
        throw std::invalid_argument("structured compact payload subtype differs");
    }
    structured_detail::restore_record_body(kind, std::to_integer<std::uint8_t>(payload[1]), payload.subspan(2U), output,
                                           impl_->codec);
}

void StructuredCodecWorkspace::restore_record(std::span<const std::byte> record, std::span<std::byte> output) {
    if (output.empty() || output.size() > impl_->extent || record.size() > output.size() + kResearchRecordHeaderBytes) {
        throw std::invalid_argument("structured codec restore request differs from its workspace extent");
    }
    structured_detail::restore_record_impl(record, output, impl_->codec);
}

std::size_t StructuredCodecWorkspace::workspace_bytes() const {
    return impl_->codec.workspace_bytes();
}

std::size_t StructuredCodecWorkspace::scratch_bytes() const noexcept {
    return impl_->codec.scratch_bytes();
}

}  // namespace flitzzip::structured

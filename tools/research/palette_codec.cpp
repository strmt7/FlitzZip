#include "palette_codec.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace flitzzip::research {
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
constexpr std::size_t kBlockBytes = 8U * 1024U * 1024U;
constexpr std::size_t kHeaderBytes = 11U;
constexpr std::array<std::uint8_t, 3> kWidths{2U, 4U, 8U};
constexpr std::array<std::size_t, 3> kCounts{1U, 4U, 16U};
constexpr std::array<NumericMode, 2> kPredictors{NumericMode::DeltaBitPlane, NumericMode::XorBitPlane};

bool valid_width(std::uint8_t width) {
    return std::ranges::find(kWidths, width) != kWidths.end();
}

bool valid_mode(NumericMode mode) {
    return std::ranges::find(kPredictors, mode) != kPredictors.end();
}

std::uint64_t get_uint(View source) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < source.size(); ++i) {
        value |= std::to_integer<std::uint64_t>(source[i]) << (8U * i);
    }
    return value;
}

void append_uint(Bytes& output, std::uint64_t value, std::size_t width) {
    for (std::size_t i = 0; i < width; ++i) {
        output.push_back(static_cast<std::byte>(value >> (8U * i)));
    }
}

struct Frequency {
    std::uint64_t value;
    std::size_t count;
};

bool more_frequent(const Frequency& a, const Frequency& b) {
    return a.count != b.count ? a.count > b.count : a.value < b.value;
}

void retain_frequency(std::vector<Frequency>& top, Frequency next) {
    if (top.size() < 16U || more_frequent(next, top.back())) {
        const auto pos = std::ranges::lower_bound(top, next, more_frequent);
        top.insert(pos, next);
        if (top.size() > 16U) {
            top.pop_back();
        }
    }
}

// An exact bounded histogram avoids sorting the dense 16-bit domain.
std::vector<Frequency> top_narrow_values(std::span<const View> samples) {
    std::vector<std::uint32_t> counts(65536U);
    for (const auto sample : samples) {
        for (std::size_t i = 0; i + 1U < sample.size(); i += 2U) {
            const auto value = std::to_integer<unsigned>(sample[i]) | (std::to_integer<unsigned>(sample[i + 1U]) << 8U);
            ++counts[value];
        }
    }
    std::vector<Frequency> top;
    top.reserve(17U);
    for (std::size_t value = 0; value < counts.size(); ++value) {
        if (counts[value] != 0U) {
            retain_frequency(top, {value, counts[value]});
        }
    }
    return top;
}

template <typename Word> Word load_word(const std::byte* source) {
    // Native Windows x64 is little endian. Retain an explicit portable path.
    if constexpr (std::endian::native == std::endian::little) {
        Word value = 0;
        std::memcpy(&value, source, sizeof(Word));
        return value;
    } else {
        return static_cast<Word>(get_uint(View(source, sizeof(Word))));
    }
}

// Keep the sorted top sixteen runs, not a node allocation per distinct word.
// Wide samples retain their actual word size rather than always widening to 64 bits.
template <typename Word> std::vector<Frequency> top_wide_values(std::span<const View> samples) {
    constexpr auto width = sizeof(Word);
    std::vector<Word> values;
    const auto words = std::accumulate(samples.begin(), samples.end(), std::size_t{0},
                                       [](std::size_t n, View sample) { return n + sample.size() / sizeof(Word); });
    values.reserve(words);
    constexpr std::size_t bucket_bits = 10U;
    std::array<std::uint32_t, 1U << bucket_bits> buckets{};
    for (const auto sample : samples) {
        for (std::size_t i = 0; i < sample.size() / width; ++i) {
            const auto value = load_word<Word>(sample.data() + i * width);
            values.push_back(value);
            // Only a conservative upper bound, never a frequency estimate
            // used by the final candidate. Collisions can only add counts.
            const auto wide = static_cast<std::uint64_t>(value);
            const auto mixed = (wide ^ (wide >> 32U)) * 0x9e3779b97f4a7c15ULL;
            ++buckets[mixed >> (64U - bucket_bits)];
        }
    }
    // At most sixteen distinct words can cover the admitted 20% threshold.
    // Each exact word count is no greater than its bucket count; if even
    // sixteen copies of the largest bucket fall short, no palette can pass.
    if (static_cast<std::size_t>(*std::ranges::max_element(buckets)) * kCounts.back() * 5U < words) {
        return {};
    }
    std::ranges::sort(values);
    std::vector<Frequency> top;
    top.reserve(17U);
    for (std::size_t start = 0; start < values.size();) {
        auto end = start + 1U;
        while (end < values.size() && values[end] == values[start]) {
            ++end;
        }
        retain_frequency(top, {values[start], end - start});
        start = end;
    }
    return top;
}

std::vector<Frequency> top_values(std::span<const View> samples, std::uint8_t width) {
    switch (width) {
    case 2U:
        return top_narrow_values(samples);
    case 4U:
        return top_wide_values<std::uint32_t>(samples);
    case 8U:
        return top_wide_values<std::uint64_t>(samples);
    default:
        throw std::invalid_argument("palette research sample word width differs");
    }
}

std::size_t token_extent(std::size_t words, std::uint8_t count) {
    return ((words + 7U) / 8U) * std::bit_width(static_cast<unsigned>(count));
}

// Each packed bit expands to the low bit of its own little-endian byte.
constexpr auto expanded_token_bytes() {
    std::array<std::uint64_t, 256> table{};
    for (std::size_t value = 0; value < table.size(); ++value) {
        for (std::size_t row = 0; row < 8U; ++row) {
            table[value] |= static_cast<std::uint64_t>((value >> row) & 1U) << (row * 8U);
        }
    }
    return table;
}
constexpr auto kExpandedTokens = expanded_token_bytes();

std::uint64_t load_token_group(View bytes) {
    if constexpr (std::endian::native == std::endian::little) {
        std::uint64_t result = 0;
        std::memcpy(&result, bytes.data(), bytes.size());
        return result;
    } else {
        return get_uint(bytes);
    }
}

Bytes token_planes(View tokens, std::uint8_t count) {
    const auto bits = static_cast<std::size_t>(std::bit_width(static_cast<unsigned>(count)));
    const auto groups = (tokens.size() + 7U) / 8U;
    Bytes result(groups * bits);
    for (std::size_t group = 0; group < groups; ++group) {
        const auto length = std::min<std::size_t>(8U, tokens.size() - group * 8U);
        const auto word = load_token_group(tokens.subspan(group * 8U, length));
        for (std::size_t bit = 0; bit < bits; ++bit) {
            // Gather the selected bit of each byte into one LSB-first byte.
            const auto lanes = (word >> bit) & 0x0101010101010101ULL;
            const auto packed = (lanes * 0x0102040810204080ULL) >> 56U;
            result[bit * groups + group] = static_cast<std::byte>(packed);
        }
    }
    return result;
}

// Read one LSB-first group without allocating the expanded token stream.
std::uint64_t expand_token_group(View packed, std::size_t groups, std::size_t group, std::size_t bits) {
    std::uint64_t expanded = 0U;
    for (std::size_t bit = 0; bit < bits; ++bit) {
        expanded |= kExpandedTokens[std::to_integer<unsigned>(packed[bit * groups + group])] << bit;
    }
    return expanded;
}

std::size_t count_raw_dense(View tokens, std::uint8_t count) {
    std::size_t dense = 0U;
    for (const auto token : tokens) {
        const auto value = std::to_integer<unsigned>(token);
        if (value > count) {
            throw std::runtime_error("palette research token differs");
        }
        dense += value == 0U ? 1U : 0U;
    }
    return dense;
}

// Count zero tokens directly in their planes; bitwise comparison to the
// palette count preserves the existing token-range check on every real word.
std::size_t count_packed_dense(View packed, std::size_t words, std::uint8_t count) {
    const auto bits = static_cast<std::size_t>(std::bit_width(static_cast<unsigned>(count)));
    const auto groups = (words + 7U) / 8U;
    std::size_t dense = 0U;
    for (std::size_t group = 0; group < groups; ++group) {
        const auto length = std::min<std::size_t>(8U, words - group * 8U);
        const auto valid = (1U << length) - 1U;
        unsigned present = 0U;
        unsigned equal = valid;
        unsigned greater = 0U;
        for (std::size_t bit = bits; bit-- > 0U;) {
            const auto plane = std::to_integer<unsigned>(packed[bit * groups + group]);
            present |= plane;
            if ((count & (1U << bit)) != 0U) {
                equal &= plane;
            } else {
                greater |= equal & plane;
                equal &= ~plane;
            }
        }
        if (greater != 0U) {
            throw std::runtime_error("palette research token differs");
        }
        dense += length - std::popcount(present & valid);
    }
    return dense;
}

struct Partition {
    Bytes tokens;
    Bytes dense;
};

template <typename Word, bool Single> Partition partition_words_impl(View source, const PalettePlan& plan) {
    const auto words = source.size() / sizeof(Word);
    Partition result{Bytes(words), Bytes(words * sizeof(Word))};
    std::size_t dense = 0;
    std::array<Word, 16> palette{};
    for (std::size_t i = 0; i < plan.count; ++i) {
        palette[i] = static_cast<Word>(plan.values[i]);
    }
    const auto admitted = std::span(palette).first(plan.count);
    for (std::size_t i = 0; i < words; ++i) {
        const auto* start = source.data() + i * sizeof(Word);
        const auto value = load_word<Word>(start);
        std::size_t token = 0U;
        if constexpr (Single) {
            token = value == palette[0] ? 1U : 0U;
        } else {
            const auto found = std::ranges::find(admitted, value);
            if (found != admitted.end()) {
                token = static_cast<std::size_t>(found - admitted.begin()) + 1U;
            }
        }
        if (token == 0U) {
            std::memcpy(result.dense.data() + dense * sizeof(Word), start, sizeof(Word));
            ++dense;
        } else {
            result.tokens[i] = static_cast<std::byte>(token);
        }
    }
    result.dense.resize(dense * sizeof(Word));
    return result;
}

template <typename Word> Partition partition_words(View source, const PalettePlan& plan) {
    return plan.count == 1U ? partition_words_impl<Word, true>(source, plan)
                            : partition_words_impl<Word, false>(source, plan);
}

Partition partition_words(View source, const PalettePlan& plan) {
    switch (plan.width) {
    case 2U:
        return partition_words<std::uint16_t>(source, plan);
    case 4U:
        return partition_words<std::uint32_t>(source, plan);
    case 8U:
        return partition_words<std::uint64_t>(source, plan);
    default:
        throw std::invalid_argument("palette research word width differs");
    }
}

struct Prepared {
    bool planes;
    Bytes tokens;
    Bytes dense;
    View tail;
};

std::optional<Prepared> prepare(View source, const PalettePlan& plan, const PaletteFrameEncoder& encode) {
    const auto words = source.size() / plan.width;
    if (words == 0U) {
        return std::nullopt;
    }
    auto partition = partition_words(source, plan);
    if ((words - partition.dense.size() / plan.width) * 5U < words) {
        return std::nullopt;
    }
    const auto raw = encode(partition.tokens, {});
    Bytes token_frame(raw.begin(), raw.end());
    const auto packed = token_planes(partition.tokens, plan.count);
    const auto candidate = encode(packed, {});
    const bool planes = candidate.size() < token_frame.size();
    if (planes) {
        token_frame.assign(candidate.begin(), candidate.end());
    }
    return Prepared{planes, std::move(token_frame), std::move(partition.dense), source.subspan(words * plan.width)};
}

View dense_frame(const Prepared& prepared, const PalettePlan& plan, const PaletteFrameEncoder& encode) {
    return prepared.dense.empty() ? View{} : encode(prepared.dense, {plan.residual, plan.width});
}

std::size_t payload_size(const Prepared& p, const PalettePlan& plan, std::size_t dense_bytes) {
    return kHeaderBytes + plan.count * plan.width + p.tokens.size() + dense_bytes + p.tail.size();
}

std::optional<PalettePlan> select_width(std::span<const View> samples, std::span<const std::size_t> ordinary,
                                        std::uint8_t width, const PaletteFrameEncoder& encode, std::size_t& best) {
    const auto top = top_values(samples, width);
    const auto words = std::accumulate(samples.begin(), samples.end(), std::size_t{0},
                                       [width](std::size_t n, View sample) { return n + sample.size() / width; });
    const auto baseline = std::accumulate(ordinary.begin(), ordinary.end(), std::size_t{0});
    std::optional<PalettePlan> selected;
    std::size_t last_count = 0U;
    for (const auto target : kCounts) {
        const auto count = std::min(target, top.size());
        if (count == 0U || count == last_count) {
            continue;
        }
        last_count = count;
        const auto coverage = std::accumulate(top.begin(), top.begin() + static_cast<std::ptrdiff_t>(count),
                                              std::size_t{0}, [](std::size_t n, Frequency f) { return n + f.count; });
        if (coverage * 5U < words) {
            continue;
        }
        PalettePlan plan{width, static_cast<std::uint8_t>(count), kPredictors[0], {}};
        for (std::size_t i = 0; i < count; ++i) {
            plan.values[i] = top[i].value;
        }
        std::array<std::size_t, kPredictors.size()> totals{};
        std::array<std::size_t, kPredictors.size()> wins{};
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const auto prepared = prepare(samples[i], plan, encode);
            for (std::size_t m = 0; m < kPredictors.size(); ++m) {
                plan.residual = kPredictors[m];
                const auto size = prepared ? payload_size(*prepared, plan, dense_frame(*prepared, plan, encode).size())
                                           : samples[i].size();
                totals[m] += size;
                wins[m] += size < ordinary[i] ? 1U : 0U;
            }
        }
        for (std::size_t m = 0; m < kPredictors.size(); ++m) {
            if (totals[m] < best && totals[m] * 10U <= baseline * 9U && wins[m] > samples.size() / 2U) {
                best = totals[m];
                plan.residual = kPredictors[m];
                selected = plan;
            }
        }
    }
    return selected;
}

template <std::size_t Width>
void restore_word(std::size_t token, View dense, View palette, std::span<std::byte> output, std::size_t word,
                  std::size_t& dense_pos) {
    if (token == 0U) {
        std::memcpy(output.data() + word * Width, dense.data() + dense_pos, Width);
        dense_pos += Width;
    } else {
        std::memcpy(output.data() + word * Width, palette.data() + (token - 1U) * Width, Width);
    }
}

template <std::size_t Width>
void restore_words_impl(View tokens, View dense, View palette, std::span<std::byte> output) {
    std::size_t dense_pos = 0U;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        restore_word<Width>(std::to_integer<std::size_t>(tokens[i]), dense, palette, output, i, dense_pos);
    }
}

template <std::size_t Width>
void restore_packed_words(View packed, std::size_t words, std::uint8_t count, View dense, View palette,
                          std::span<std::byte> output) {
    const auto bits = static_cast<std::size_t>(std::bit_width(static_cast<unsigned>(count)));
    const auto groups = (words + 7U) / 8U;
    std::size_t dense_pos = 0U;
    for (std::size_t group = 0; group < groups; ++group) {
        const auto length = std::min<std::size_t>(8U, words - group * 8U);
        auto expanded = expand_token_group(packed, groups, group, bits);
        for (std::size_t row = 0; row < length; ++row) {
            restore_word<Width>(expanded & 255U, dense, palette, output, group * 8U + row, dense_pos);
            expanded >>= 8U;
        }
    }
}

template <std::size_t Width>
void restore_words_typed(View tokens, bool packed, std::uint8_t count, View dense, View palette,
                         std::span<std::byte> output) {
    if (packed) {
        restore_packed_words<Width>(tokens, output.size() / Width, count, dense, palette, output);
    } else {
        restore_words_impl<Width>(tokens, dense, palette, output);
    }
}

void restore_words(View tokens, bool packed, std::uint8_t count, View dense, View palette, std::uint8_t width,
                   std::span<std::byte> output) {
    switch (width) {
    case 2U:
        return restore_words_typed<2U>(tokens, packed, count, dense, palette, output);
    case 4U:
        return restore_words_typed<4U>(tokens, packed, count, dense, palette, output);
    case 8U:
        return restore_words_typed<8U>(tokens, packed, count, dense, palette, output);
    default:
        throw std::invalid_argument("palette research word width differs");
    }
}

}  // namespace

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
            const auto packed = token_planes(tokens, count);
            if (count_packed_dense(packed, tokens.size(), count) != count_raw_dense(tokens, count)) {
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
        if (!top_wide_values<Word>(absent).empty()) {
            throw std::runtime_error("palette research unique sample was not pruned");
        }
        std::array<Word, 400U> boundary{};
        for (std::size_t i = 0; i < boundary.size(); ++i) {
            boundary[i] = static_cast<Word>(i < 80U ? i / 5U : i);
        }
        const std::array<View, 1> exact{std::as_bytes(std::span(boundary))};
        const auto top = top_wide_values<Word>(exact);
        if (top.size() != 16U || std::ranges::any_of(top, [](Frequency f) { return f.count != 5U; })) {
            throw std::runtime_error("palette research exact coverage boundary was lost");
        }
    };
    check.operator()<std::uint32_t>();
    check.operator()<std::uint64_t>();
}

std::optional<PalettePlan> select_palette_plan(std::span<const View> samples,
                                               std::span<const std::size_t> ordinary_sizes,
                                               const PaletteFrameEncoder& encode, std::size_t& frame_trials) {
    const auto total = std::accumulate(samples.begin(), samples.end(), std::size_t{0},
                                       [](std::size_t n, View sample) { return n + sample.size(); });
    if (samples.empty() || samples.size() > 3U || ordinary_sizes.size() != samples.size() || total > 96U * 1024U) {
        throw std::invalid_argument("palette research sample geometry differs");
    }
    auto best = std::accumulate(ordinary_sizes.begin(), ordinary_sizes.end(), std::size_t{0});
    if (best < 256U) {
        return std::nullopt;
    }
    const PaletteFrameEncoder counted = [&](View source, NumericTransform selected) {
        ++frame_trials;
        return encode(source, selected);
    };
    std::optional<PalettePlan> selected;
    for (const auto width : kWidths) {
        if (const auto plan = select_width(samples, ordinary_sizes, width, counted, best)) {
            selected = plan;
        }
    }
    return selected;
}

std::optional<Bytes> encode_palette_payload(View source, const PalettePlan& plan, const PaletteFrameEncoder& encode) {
    if (source.size() > kBlockBytes || !valid_width(plan.width) || plan.count == 0U || plan.count > 16U ||
        !valid_mode(plan.residual)) {
        throw std::invalid_argument("palette research source/plan geometry differs");
    }
    const auto prepared = prepare(source, plan, encode);
    if (!prepared) {
        return std::nullopt;
    }
    const auto frame = dense_frame(*prepared, plan, encode);
    Bytes result;
    result.reserve(payload_size(*prepared, plan, frame.size()));
    result.push_back(static_cast<std::byte>(plan.count));
    result.push_back(static_cast<std::byte>(prepared->planes));
    result.push_back(static_cast<std::byte>(plan.residual));
    append_uint(result, prepared->tokens.size(), 4U);
    append_uint(result, frame.size(), 4U);
    for (std::size_t i = 0; i < plan.count; ++i) {
        append_uint(result, plan.values[i], plan.width);
    }
    result.insert(result.end(), prepared->tokens.begin(), prepared->tokens.end());
    if (!frame.empty()) {
        result.insert(result.end(), frame.begin(), frame.end());
    }
    result.insert(result.end(), prepared->tail.begin(), prepared->tail.end());
    return result;
}

void decode_palette_payload(View payload, std::uint8_t width, std::span<std::byte> output,
                            const PaletteFrameDecoder& decode) {
    if (output.size() > kBlockBytes || !valid_width(width) || payload.size() < kHeaderBytes) {
        throw std::runtime_error("palette research record geometry differs");
    }
    const auto count = std::to_integer<std::uint8_t>(payload[0]);
    const auto plane = std::to_integer<unsigned>(payload[1]);
    const auto mode = static_cast<NumericMode>(payload[2]);
    const auto tokens_stored = static_cast<std::size_t>(get_uint(payload.subspan(3U, 4U)));
    const auto dense_stored = static_cast<std::size_t>(get_uint(payload.subspan(7U, 4U)));
    const auto words = output.size() / width;
    const auto tail = output.size() % width;
    const auto palette_bytes = static_cast<std::size_t>(count) * width;
    if (count == 0U || count > 16U || plane > 1U || !valid_mode(mode) || words == 0U || tokens_stored == 0U ||
        kHeaderBytes + palette_bytes + tokens_stored + dense_stored + tail != payload.size()) {
        throw std::runtime_error("palette research stream extents differ");
    }
    const auto palette = payload.subspan(kHeaderBytes, palette_bytes);
    const auto data = payload.subspan(kHeaderBytes + palette_bytes);
    Bytes tokens(plane != 0U ? token_extent(words, count) : words);
    decode(data.first(tokens_stored), tokens, {});
    const auto dense_words = plane != 0U ? count_packed_dense(tokens, words, count) : count_raw_dense(tokens, count);
    Bytes dense(dense_words * width);
    if (dense.empty() != (dense_stored == 0U)) {
        throw std::runtime_error("palette research dense extent differs");
    }
    if (!dense.empty()) {
        decode(data.subspan(tokens_stored, dense_stored), dense, {mode, width});
    }
    restore_words(tokens, plane != 0U, count, dense, palette, width, output);
    std::ranges::copy(payload.last(tail), output.last(tail).begin());
}

}  // namespace flitzzip::research

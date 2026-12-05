#include "numeric_decimal.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

#if defined(_M_X64) || defined(__x86_64__)
#include <emmintrin.h>
#endif

namespace flitzzip::structured {
namespace {

using View = std::span<const std::byte>;
using Bytes = std::vector<std::byte>;
constexpr std::size_t kHeaderBytes = 7U;
constexpr std::size_t kMaxSourceBytes = 8U * 1024U * 1024U;
constexpr std::size_t kMaxLag = 16U;
constexpr std::size_t kMaxLagSamples = 4096U;
constexpr std::array<double, 7> kScales{1., 10., 100., 1000., 10000., 100000., 1000000.};
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(float) == 4U && sizeof(double) == 8U);
static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559);

void require_rounding() {
    if (std::fegetround() != FE_TONEAREST) {
        throw std::invalid_argument("decimal research requires IEEE round-to-nearest");
    }
}

bool valid_width(std::uint8_t width) {
    return width == 4U || width == 8U;
}

bool valid_plan(DecimalPlan plan) {
    return valid_width(plan.width) && plan.exponent < kScales.size() && plan.lag >= 1U && plan.lag <= kMaxLag;
}

// The caller has admitted a finite value within +/-2^52 and checked
// FE_TONEAREST. x64's baseline SSE2 scalar conversion uses that same rounding
// mode directly. The portable path retains the ordinary IEEE library operation.
std::int64_t rounded_integer(double scaled) {
#if defined(_M_X64) || defined(__x86_64__)
    return _mm_cvtsd_si64(_mm_set_sd(scaled));
#else
    return static_cast<std::int64_t>(std::nearbyint(scaled));
#endif
}

// A decimal candidate is never accepted by numeric closeness. Classify
// nonfinite words by their original bits and reconstruct at the exact source
// precision; negative zero and all nonmatching bit patterns remain exceptions.
template <typename Float, typename UInt>
std::optional<std::int64_t> code_word(const std::byte* source, double scale, UInt exponent_mask) {
    UInt bits;
    std::memcpy(&bits, source, sizeof(bits));
    if ((bits & exponent_mask) == exponent_mask) {
        return std::nullopt;
    }
    const auto value = std::bit_cast<Float>(bits);
    const auto scaled = static_cast<double>(value) * scale;
    constexpr double limit = 4503599627370496.0;  // 2^52: bounded exact integers in binary64.
    if (!std::isfinite(scaled) || std::abs(scaled) > limit) {
        return std::nullopt;
    }
    const auto integer = rounded_integer(scaled);
    const auto reconstructed = static_cast<Float>(static_cast<double>(integer) / scale);
    return std::bit_cast<UInt>(reconstructed) == bits ? std::optional(integer) : std::nullopt;
}

std::optional<std::int64_t> decimal_code(const std::byte* source, std::uint8_t width, double scale) {
    if (width == 4U) {
        return code_word<float, std::uint32_t>(source, scale, 0x7F800000U);
    }
    return code_word<double, std::uint64_t>(source, scale, 0x7FF0000000000000ULL);
}

// Inputs: Complete probe words, source width and candidate scale.
// Outputs: Exact bitwise code fraction; no approximation of unavailable words.
double exact_fraction(View sample, std::uint8_t width, double scale) {
    const auto count = sample.size() / width;
    if (count == 0U) {
        return 0.0;
    }
    std::size_t matches = 0;
    for (std::size_t index = 0; index < count; ++index) {
        matches += decimal_code(sample.data() + index * width, width, scale).has_value();
    }
    return static_cast<double>(matches) / static_cast<double>(count);
}

template <typename Float, typename UInt> bool possible_decimal_word(const std::byte* source) {
    UInt raw;
    std::memcpy(&raw, source, sizeof(raw));
    if (raw == 0U) {
        return true;  // Only positive zero is reconstructed by integer zero.
    }
    constexpr auto sign = UInt{1} << (sizeof(UInt) * 8U - 1U);
    constexpr auto minimum = std::bit_cast<UInt>(static_cast<Float>(0.0000005));
    constexpr auto maximum = std::bit_cast<UInt>(static_cast<Float>(4503599627370496.0));
    const auto magnitude = raw & ~sign;
    // Under the admitted mapping, nonzero reconstructed magnitude cannot
    // be below half of 10^-6 or above 2^52. Positive IEEE magnitude bits
    // are ordered here; this also excludes nonfinite words and negative zero.
    return magnitude >= minimum && magnitude <= maximum;
}

// A necessary bound for every admitted scale. Rejecting an entire width here
// cannot remove a bit-exact candidate that would pass the 95% scale screen.
bool possible_decimal_width(std::span<const View> samples, std::uint8_t width) {
    double total = 0;
    std::size_t wins = 0;
    for (const auto sample : samples) {
        const auto count = sample.size() / width;
        std::size_t possible = 0;
        for (std::size_t index = 0; index < count; ++index) {
            const auto* word = sample.data() + index * width;
            possible += width == 4U ? possible_decimal_word<float, std::uint32_t>(word)
                                    : possible_decimal_word<double, std::uint64_t>(word);
        }
        const auto fraction = count == 0U ? 0.0 : static_cast<double>(possible) / static_cast<double>(count);
        total += fraction;
        wins += fraction >= 0.95;
    }
    return total >= 0.95 * static_cast<double>(samples.size()) && wins > samples.size() / 2U;
}

std::optional<std::uint8_t> select_exponent(std::span<const View> samples, std::uint8_t width) {
    for (std::uint8_t exponent = 0; exponent < kScales.size(); ++exponent) {
        double total = 0;
        std::size_t wins = 0;
        for (const auto sample : samples) {
            const auto fraction = exact_fraction(sample, width, kScales[exponent]);
            total += fraction;
            wins += fraction >= 0.95;
        }
        if (total >= 0.95 * static_cast<double>(samples.size()) && wins > samples.size() / 2U) {
            return exponent;
        }
    }
    return std::nullopt;
}

std::uint64_t zigzag(std::uint64_t value, unsigned bits) {
    const auto mask = bits == 64U ? ~std::uint64_t{0} : (std::uint64_t{1} << bits) - 1U;
    return ((value << 1U) ^ (std::uint64_t{0} - (value >> (bits - 1U)))) & mask;
}

std::uint64_t unzigzag(std::uint64_t value) {
    return (value >> 1U) ^ (std::uint64_t{0} - (value & 1U));
}

// Purpose: Screen column-interleaving lags by residual bit widths, not by type.
// Inputs: At most 4096 exact decimal codes per aligned probe; exceptions are
// represented by zero. Outputs: Mean signed-residual bit widths for lags 1–16.
std::array<double, kMaxLag> residual_costs(std::span<const std::int64_t> codes) {
    std::array<double, kMaxLag> costs{};
    for (std::size_t lag = 1; lag <= kMaxLag; ++lag) {
        std::uint64_t total = 0;
        for (std::size_t index = lag; index < codes.size(); ++index) {
            // Both codes have magnitude at most 2^52, so subtraction fits int64.
            const auto difference = static_cast<std::uint64_t>(codes[index] - codes[index - lag]);
            total += std::bit_width(zigzag(difference, 64U));
        }
        costs[lag - 1U] = static_cast<double>(total) / static_cast<double>(codes.size() - lag);
    }
    return costs;
}

std::uint8_t select_lag(std::span<const View> samples, std::uint8_t width, std::uint8_t exponent) {
    std::array<double, kMaxLag> gains{};
    std::array<std::size_t, kMaxLag> wins{};
    std::size_t used = 0;
    for (const auto sample : samples) {
        const auto count = std::min(kMaxLagSamples, sample.size() / width);
        if (count <= 2U * kMaxLag) {
            continue;
        }
        std::vector<std::int64_t> codes(count);
        for (std::size_t index = 0; index < count; ++index) {
            codes[index] = decimal_code(sample.data() + index * width, width, kScales[exponent]).value_or(0);
        }
        const auto costs = residual_costs(codes);
        for (std::size_t lag = 1; lag < kMaxLag; ++lag) {
            const auto gain = costs[0] - costs[lag];
            gains[lag] += gain;
            wins[lag] += gain > 0.25;
        }
        ++used;
    }
    double best = 0.0;
    for (std::size_t lag = 1; lag < kMaxLag; ++lag) {
        if (wins[lag] <= used / 2U) {
            gains[lag] = 0.0;
        }
        best = std::max(best, gains[lag]);
    }
    if (used == 0U || best < 0.5 * static_cast<double>(used)) {
        return 1U;
    }
    for (std::size_t lag = 1; lag < kMaxLag; ++lag) {
        if (gains[lag] >= 0.95 * best) {
            return static_cast<std::uint8_t>(lag + 1U);
        }
    }
    return 1U;
}

struct Codes {
    std::vector<std::int64_t> values;
    Bytes exceptions;
    std::size_t count = 0;
    std::int64_t minimum = 0;
    std::int64_t maximum = 0;
};

bool exception_at(View bitmap, std::size_t index) {
    return (static_cast<unsigned>(bitmap[index / 8U]) & (1U << (index % 8U))) != 0U;
}

Codes collect_codes(View source, DecimalPlan plan) {
    const auto count = source.size() / plan.width;
    Codes result{.values = std::vector<std::int64_t>(count), .exceptions = Bytes((count + 7U) / 8U)};
    for (std::size_t index = 0; index < count; ++index) {
        const auto code = decimal_code(source.data() + index * plan.width, plan.width, kScales[plan.exponent]);
        if (code) {
            result.values[index] = *code;
            result.minimum = std::min(result.minimum, *code);
            result.maximum = std::max(result.maximum, *code);
        } else {
            result.exceptions[index / 8U] |= static_cast<std::byte>(1U << (index % 8U));
            ++result.count;
        }
    }
    return result;
}

std::uint8_t packed_width(const Codes& codes) {
    for (const auto width : {1U, 2U, 4U}) {
        const auto limit = std::int64_t{1} << (width * 8U - 1U);
        if (codes.minimum >= -limit && codes.maximum < limit) {
            return static_cast<std::uint8_t>(width);
        }
    }
    return 8U;
}

std::uint64_t word_mask(unsigned width) {
    return width == 8U ? ~std::uint64_t{0} : (std::uint64_t{1} << (8U * width)) - 1U;
}

void put_word(std::span<std::byte> bytes, std::uint64_t value) {
    for (std::size_t lane = 0; lane < bytes.size(); ++lane) {
        bytes[lane] = static_cast<std::byte>(value >> (lane * 8U));
    }
}

std::uint64_t get_word(View bytes) {
    std::uint64_t value = 0;
    for (std::size_t lane = 0; lane < bytes.size(); ++lane) {
        value |= static_cast<std::uint64_t>(bytes[lane]) << (lane * 8U);
    }
    return value;
}

// Channel/byte/row order permits independent reconstruction per channel.
// Incomplete final rows remain literal packed integer words.
void write_integer_planes(std::span<const std::int64_t> values, std::span<std::byte> output, std::uint8_t width,
                          std::uint8_t lag) {
    const auto rows = values.size() / lag;
    const auto mask = word_mask(width);
    for (std::size_t channel = 0; channel < lag; ++channel) {
        std::uint64_t previous = 0;
        for (std::size_t row = 0; row < rows; ++row) {
            const auto word = static_cast<std::uint64_t>(values[row * lag + channel]) & mask;
            const auto residual = zigzag((word - previous) & mask, width * 8U);
            for (std::size_t lane = 0; lane < width; ++lane) {
                output[(channel * width + lane) * rows + row] = static_cast<std::byte>(residual >> (lane * 8U));
            }
            previous = word;
        }
    }
    for (auto index = rows * lag; index < values.size(); ++index) {
        put_word(output.subspan(index * width, width), static_cast<std::uint64_t>(values[index]));
    }
}

std::int64_t sign_extend(std::uint64_t word, std::uint8_t width) {
    const auto mask = word_mask(width);
    const auto sign = std::uint64_t{1} << (width * 8U - 1U);
    return std::bit_cast<std::int64_t>((word & sign) != 0U ? word | ~mask : word);
}

void restore_value(std::span<std::byte> output, std::int64_t integer, double scale) {
    const auto value = static_cast<double>(integer) / scale;
    if (output.size() == 4U) {
        const auto single = static_cast<float>(value);
        std::memcpy(output.data(), &single, sizeof(single));
    } else {
        std::memcpy(output.data(), &value, sizeof(value));
    }
}

void read_integer_planes(View input, std::span<std::byte> output, DecimalPlan plan, std::uint8_t width) {
    const auto count = output.size() / plan.width;
    const auto rows = count / plan.lag;
    const auto mask = word_mask(width);
    const auto scale = kScales[plan.exponent];
    for (std::size_t channel = 0; channel < plan.lag; ++channel) {
        std::uint64_t previous = 0;
        for (std::size_t row = 0; row < rows; ++row) {
            std::uint64_t residual = 0;
            for (std::size_t lane = 0; lane < width; ++lane) {
                residual |= static_cast<std::uint64_t>(input[(channel * width + lane) * rows + row]) << (lane * 8U);
            }
            const auto word = (previous + unzigzag(residual)) & mask;
            const auto index = row * plan.lag + channel;
            restore_value(output.subspan(index * plan.width, plan.width), sign_extend(word, width), scale);
            previous = word;
        }
    }
    for (auto index = rows * plan.lag; index < count; ++index) {
        const auto word = get_word(input.subspan(index * width, width));
        restore_value(output.subspan(index * plan.width, plan.width), sign_extend(word, width), scale);
    }
}

// Purpose: Restore original exceptional words in bitmap order, independently
// of the compact integer plane. Inputs: Exact bitmap, exception payload and
// word-aligned output. Outputs: Overrides each exceptional original bit pattern.
void restore_exceptions(View bitmap, View exceptions, std::span<std::byte> output, std::uint8_t width) {
    std::size_t position = 0;
    for (std::size_t index = 0; index < output.size() / width; ++index) {
        if (exception_at(bitmap, index)) {
            if (exceptions.size() - position < width) {
                throw std::runtime_error("decimal research exception bitmap differs from count");
            }
            std::ranges::copy(exceptions.subspan(position, width), output.subspan(index * width, width).begin());
            position += width;
        }
    }
    if (position != exceptions.size()) {
        throw std::runtime_error("decimal research exception count differs from bitmap");
    }
}

}  // namespace

std::vector<DecimalPlan> decimal_candidates(std::span<const View> samples) {
    require_rounding();
    if (samples.empty() || samples.size() > 3U ||
        std::ranges::any_of(samples, [](View s) { return s.size() > 96U * 1024U; })) {
        throw std::invalid_argument("decimal research sample geometry is outside its bound");
    }
    std::vector<DecimalPlan> result;
    for (const auto width : {4U, 8U}) {
        const auto w = static_cast<std::uint8_t>(width);
        if (!possible_decimal_width(samples, w)) {
            continue;
        }
        if (const auto exponent = select_exponent(samples, w)) {
            result.push_back({w, *exponent, 1U});
            const auto lag = select_lag(samples, w, *exponent);
            if (lag != 1U) {
                result.push_back({w, *exponent, lag});
            }
        }
    }
    return result;
}

std::optional<Bytes> encode_decimal_payload(View source, DecimalPlan plan) {
    require_rounding();
    if (!valid_plan(plan) || source.size() > kMaxSourceBytes) {
        throw std::invalid_argument("decimal research source geometry is invalid");
    }
    const auto count = source.size() / plan.width;
    if (count == 0U) {
        return std::nullopt;
    }
    const auto codes = collect_codes(source, plan);
    const auto width = packed_width(codes);
    const auto integer_bytes = count * width;
    const auto bitmap_bytes = codes.count != 0U ? codes.exceptions.size() : 0U;
    const auto tail = source.size() - count * plan.width;
    const auto extent = kHeaderBytes + integer_bytes + bitmap_bytes + codes.count * plan.width + tail;
    if (extent >= source.size()) {
        return std::nullopt;
    }
    Bytes payload(extent);
    payload[0] = static_cast<std::byte>(plan.exponent);
    payload[1] = static_cast<std::byte>(width);
    payload[2] = static_cast<std::byte>(plan.lag);
    put_word(std::span(payload).subspan(3U, 4U), codes.count);
    write_integer_planes(codes.values, std::span(payload).subspan(kHeaderBytes, integer_bytes), width, plan.lag);
    auto position = kHeaderBytes + integer_bytes;
    if (bitmap_bytes != 0U) {
        std::ranges::copy(codes.exceptions, payload.begin() + static_cast<std::ptrdiff_t>(position));
        position += bitmap_bytes;
        for (std::size_t index = 0; index < count; ++index) {
            if (exception_at(codes.exceptions, index)) {
                std::ranges::copy(source.subspan(index * plan.width, plan.width),
                                  payload.begin() + static_cast<std::ptrdiff_t>(position));
                position += plan.width;
            }
        }
    }
    std::ranges::copy(source.last(tail), payload.begin() + static_cast<std::ptrdiff_t>(position));
    return payload;
}

void decode_decimal_payload(View payload, std::uint8_t width, std::span<std::byte> output) {
    require_rounding();
    if (!valid_width(width) || output.size() > kMaxSourceBytes || payload.size() < kHeaderBytes ||
        payload.size() >= output.size()) {
        throw std::runtime_error("decimal research extent is invalid");
    }
    const DecimalPlan plan{width, static_cast<std::uint8_t>(payload[0]), static_cast<std::uint8_t>(payload[2])};
    const auto integer_width = static_cast<std::uint8_t>(payload[1]);
    const auto count = output.size() / width;
    const auto exceptions = get_word(payload.subspan(3U, 4U));
    if (!valid_plan(plan) ||
        (integer_width != 1U && integer_width != 2U && integer_width != 4U && integer_width != 8U) ||
        exceptions > count) {
        throw std::runtime_error("decimal research descriptor is invalid");
    }
    const auto integer_bytes = count * integer_width;
    const auto bitmap_bytes = exceptions != 0U ? (count + 7U) / 8U : 0U;
    const auto tail = output.size() - count * width;
    if (kHeaderBytes + integer_bytes + bitmap_bytes + exceptions * width + tail != payload.size()) {
        throw std::runtime_error("decimal research payload geometry differs");
    }
    read_integer_planes(payload.subspan(kHeaderBytes, integer_bytes), output.first(count * width), plan, integer_width);
    if (exceptions != 0U) {
        const auto bitmap = payload.subspan(kHeaderBytes + integer_bytes, bitmap_bytes);
        const auto words =
            payload.subspan(kHeaderBytes + integer_bytes + bitmap_bytes, static_cast<std::size_t>(exceptions) * width);
        restore_exceptions(bitmap, words, output.first(count * width), width);
    }
    std::ranges::copy(payload.last(tail), output.last(tail).begin());
}

}  // namespace flitzzip::structured

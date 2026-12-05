#include "lag16.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace flitzzip::structured {
namespace {

constexpr std::size_t kMaxLag = 32U;
constexpr std::size_t kSampleWords = 512U;
constexpr std::size_t kSampleWindows = 5U;
static_assert(std::endian::native == std::endian::little);

// Purpose: Read one little-endian word without requiring aligned storage.
// Inputs: Two borrowed bytes. Outputs: Exact unsigned word.
std::uint16_t read_word(const std::byte* source) noexcept {
    std::uint16_t word;
    std::memcpy(&word, source, sizeof(word));
    return word;
}

// Purpose: Store one reconstructed little-endian word.
// Inputs: Two exclusive output bytes and exact word. Outputs: Original word bytes.
void write_word(std::byte* destination, std::uint16_t word) noexcept {
    std::memcpy(destination, &word, sizeof(word));
}

// Purpose: Map a modular difference to its width-preserving zigzag code.
// Inputs: Current and preceding channel words. Outputs: Exact unsigned residual.
std::uint16_t zigzag_delta(std::uint16_t current, std::uint16_t previous) noexcept {
    const auto delta = static_cast<std::uint16_t>(current - previous);
    return static_cast<std::uint16_t>((delta << 1U) ^ static_cast<std::uint16_t>(0U - (delta >> 15U)));
}

// Purpose: Invert zigzag and modular channel prediction.
// Inputs: Unsigned residual and preceding reconstructed word. Outputs: Original word.
std::uint16_t restore_delta(std::uint16_t residual, std::uint16_t previous) noexcept {
    const auto delta = static_cast<std::uint16_t>((residual >> 1U) ^ static_cast<std::uint16_t>(0U - (residual & 1U)));
    return static_cast<std::uint16_t>(previous + delta);
}

// Purpose: Score an exact borrowed sample using signed modular residual bit widths.
// Inputs: Complete 512-word sample and one positive lag. Outputs: Mean residual bits.
double residual_cost(const std::array<std::uint16_t, kSampleWords>& sample, std::size_t lag) noexcept {
    std::size_t total = 0U;
    for (std::size_t i = lag; i < sample.size(); ++i) {
        total += std::bit_width(zigzag_delta(sample[i], sample[i - lag]));
    }
    return static_cast<double>(total) / static_cast<double>(sample.size() - lag);
}

}  // namespace

std::optional<std::uint8_t> select_lag16(std::span<const std::byte> source) noexcept {
    const auto words = source.size() / 2U;
    if (words < 2048U) {
        return std::nullopt;
    }
    std::array<double, kMaxLag> gains{};
    std::array<unsigned, kMaxLag> wins{};
    std::array<std::uint16_t, kSampleWords> sample{};
    for (std::size_t window = 0U; window < kSampleWindows; ++window) {
        const auto start = (words - sample.size()) * window / (kSampleWindows - 1U);
        for (std::size_t i = 0; i < sample.size(); ++i) {
            sample[i] = read_word(source.data() + 2U * (start + i));
        }
        const auto baseline = residual_cost(sample, 1U);
        for (std::size_t lag = 2U; lag <= kMaxLag; ++lag) {
            const auto gain = baseline - residual_cost(sample, lag);
            gains[lag - 1U] += gain;
            wins[lag - 1U] += gain > 0.25;
        }
    }
    double best = 0.0;
    for (std::size_t i = 1U; i < gains.size(); ++i) {
        gains[i] /= kSampleWindows;
        if (wins[i] < 3U || gains[i] < 0.5) {
            gains[i] = 0.0;
        }
        best = std::max(best, gains[i]);
    }
    if (best == 0.0) {
        return std::nullopt;
    }
    for (std::size_t i = 1U; i < gains.size(); ++i) {
        if (gains[i] >= 0.95 * best) {
            return static_cast<std::uint8_t>(i + 1U);
        }
    }
    return std::nullopt;
}

// Purpose: Transform complete channel rows with compile-time traversal direction.
// Inputs: Source/output spans, complete rows and selected lag. Outputs: Exact complete-row byte planes or words.
template <bool Inverse>
void transform_rows(std::span<const std::byte> source, std::span<std::byte> destination, std::size_t rows,
                    std::size_t lag) {
    const auto words = rows * lag;
    for (std::size_t channel = 0U; channel < lag; ++channel) {
        std::uint16_t previous = 0U;
        const auto base = channel * rows;
        auto position = channel * 2U;
        for (std::size_t row = 0U; row < rows; ++row) {
            if constexpr (Inverse) {
                const auto residual =
                    static_cast<std::uint16_t>(std::to_integer<std::uint16_t>(source[base + row]) |
                                               (std::to_integer<std::uint16_t>(source[words + base + row]) << 8U));
                previous = restore_delta(residual, previous);
                write_word(destination.data() + position, previous);
            } else {
                const auto current = read_word(source.data() + position);
                const auto residual = zigzag_delta(current, previous);
                destination[base + row] = static_cast<std::byte>(residual & 255U);
                destination[words + base + row] = static_cast<std::byte>(residual >> 8U);
                previous = current;
            }
            position += 2U * lag;
        }
    }
}

void transform_lag16(std::span<const std::byte> source, std::span<std::byte> destination, std::uint8_t lag,
                     bool inverse) {
    if (source.size() != destination.size() || lag < 2U || lag > kMaxLag) {
        throw std::invalid_argument("lag16 transform geometry differs");
    }
    const auto rows = source.size() / (2U * lag);
    if (inverse) {
        transform_rows<true>(source, destination, rows, lag);
    } else {
        transform_rows<false>(source, destination, rows, lag);
    }
    const auto extent = rows * lag * 2U;
    std::ranges::copy(source.subspan(extent), destination.subspan(extent).begin());
}

}  // namespace flitzzip::structured

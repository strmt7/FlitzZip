#include "numeric_transform.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <functional>
#include <stdexcept>

namespace flitzzip::structured {
namespace {

static_assert(std::endian::native == std::endian::little);

// Compare live byte ranges with the library pointer total order, not
// relational operators on unrelated allocations or integer address guesses.
// Empty spans have no overlapping bytes and need no pointer arithmetic.
void require_disjoint(std::span<const std::byte> source, std::span<std::byte> destination) {
    if (source.empty() || destination.empty()) {
        return;
    }
    const std::less<const std::byte*> before;
    const auto* source_begin = source.data();
    const auto* destination_begin = destination.data();
    if (before(source_begin, destination_begin + destination.size()) &&
        before(destination_begin, source_begin + source.size())) {
        throw std::invalid_argument("numeric source and destination overlap");
    }
}

// The transform treats all words as unsigned bit patterns. No float arithmetic,
// signed overflow, alignment assumptions or canonicalization of NaNs is needed.
template <typename Word> Word read_word(std::span<const std::byte, sizeof(Word)> source) {
    Word word;
    std::memcpy(&word, source.data(), source.size());
    return word;
}

template <typename Word> void write_word(std::span<std::byte, sizeof(Word)> destination, Word word) {
    std::memcpy(destination.data(), &word, destination.size());
}

template <typename Word, NumericMode Mode> Word predict(Word word, Word& previous) {
    Word result = word;
    if constexpr (Mode == NumericMode::DeltaShuffle || Mode == NumericMode::DeltaBitPlane) {
        constexpr auto bits = sizeof(Word) * 8U;
        const auto difference = static_cast<Word>(word - previous);
        result = static_cast<Word>(static_cast<Word>(difference << 1U) ^
                                   static_cast<Word>(Word{0} - (difference >> (bits - 1U))));
    } else if constexpr (Mode == NumericMode::XorShuffle || Mode == NumericMode::XorBitPlane) {
        result = static_cast<Word>(word ^ previous);
    }
    previous = word;
    return result;
}

template <typename Word, NumericMode Mode> Word restore(Word word, Word& previous) {
    if constexpr (Mode == NumericMode::DeltaShuffle || Mode == NumericMode::DeltaBitPlane) {
        const auto difference = static_cast<Word>((word >> 1U) ^ static_cast<Word>(Word{0} - (word & Word{1})));
        word = static_cast<Word>(previous + difference);
    } else if constexpr (Mode == NumericMode::XorShuffle || Mode == NumericMode::XorBitPlane) {
        word = static_cast<Word>(word ^ previous);
    }
    previous = word;
    return word;
}

// An involutive 8x8 bit transpose. Input bit (row*8+column) is moved to
// (column*8+row) by swapping the three corresponding index-bit pairs.
std::uint64_t transpose_bits(std::uint64_t rows) noexcept {
    auto swap = (rows ^ (rows >> 7U)) & 0x00AA00AA00AA00AAULL;
    rows ^= swap ^ (swap << 7U);
    swap = (rows ^ (rows >> 14U)) & 0x0000CCCC0000CCCCULL;
    rows ^= swap ^ (swap << 14U);
    swap = (rows ^ (rows >> 28U)) & 0x00000000F0F0F0F0ULL;
    return rows ^ swap ^ (swap << 28U);
}

template <typename Word, NumericMode Mode>
void byte_planes(std::span<const std::byte> source, std::span<std::byte> destination, bool inverse) {
    constexpr auto width = sizeof(Word);
    const auto words = source.size() / width;
    Word previous = 0;
    for (std::size_t index = 0; index < words; ++index) {
        if (!inverse) {
            const auto bytes = source.subspan(index * width).first<width>();
            const auto word = predict<Word, Mode>(read_word<Word>(bytes), previous);
            for (std::size_t lane = 0; lane < width; ++lane) {
                destination[lane * words + index] = static_cast<std::byte>((word >> (lane * 8U)) & Word{255});
            }
        } else {
            Word word = 0;
            for (std::size_t lane = 0; lane < width; ++lane) {
                word = static_cast<Word>(word | (static_cast<Word>(source[lane * words + index]) << (lane * 8U)));
            }
            auto bytes = destination.subspan(index * width).first<width>();
            write_word<Word>(bytes, restore<Word, Mode>(word, previous));
        }
    }
    std::ranges::copy(source.subspan(words * width), destination.subspan(words * width).begin());
}

template <typename Word>
void encode_bit_group(const std::array<Word, 8>& residuals, std::span<std::byte> destination, std::size_t groups,
                      std::size_t group) {
    for (std::size_t lane = 0; lane < sizeof(Word); ++lane) {
        std::uint64_t rows = 0;
        for (std::size_t row = 0; row < 8U; ++row) {
            const auto value = static_cast<std::uint64_t>((residuals[row] >> (lane * 8U)) & Word{255});
            rows |= value << (row * 8U);
        }
        const auto columns = transpose_bits(rows);
        for (std::size_t bit = 0; bit < 8U; ++bit) {
            destination[(lane * 8U + bit) * groups + group] = static_cast<std::byte>(columns >> (bit * 8U));
        }
    }
}

template <typename Word>
std::array<Word, 8> decode_bit_group(std::span<const std::byte> source, std::size_t groups, std::size_t group) {
    std::array<Word, 8> residuals{};
    for (std::size_t lane = 0; lane < sizeof(Word); ++lane) {
        std::uint64_t columns = 0;
        for (std::size_t bit = 0; bit < 8U; ++bit) {
            columns |= static_cast<std::uint64_t>(source[(lane * 8U + bit) * groups + group]) << (bit * 8U);
        }
        const auto rows = transpose_bits(columns);
        for (std::size_t row = 0; row < 8U; ++row) {
            const auto value = static_cast<Word>((rows >> (row * 8U)) & 255U);
            residuals[row] = static_cast<Word>(residuals[row] | (value << (lane * 8U)));
        }
    }
    return residuals;
}

template <typename Word, NumericMode Mode>
void bit_planes_direct(std::span<const std::byte> source, std::span<std::byte> destination, bool inverse) {
    constexpr auto group_bytes = 8U * sizeof(Word);
    const auto groups = source.size() / group_bytes;
    Word previous = 0;
    for (std::size_t group = 0; group < groups; ++group) {
        const auto offset = group * group_bytes;
        if (!inverse) {
            auto words = source.subspan(offset, group_bytes);
            std::array<Word, 8> residuals{};
            for (auto& residual : residuals) {
                residual = predict<Word, Mode>(read_word<Word>(words.first<sizeof(Word)>()), previous);
                words = words.subspan(sizeof(Word));
            }
            encode_bit_group(residuals, destination, groups, group);
        } else {
            auto words = destination.subspan(offset, group_bytes);
            const auto residuals = decode_bit_group<Word>(source, groups, group);
            for (const auto residual : residuals) {
                write_word<Word>(words.first<sizeof(Word)>(), restore<Word, Mode>(residual, previous));
                words = words.subspan(sizeof(Word));
            }
        }
    }
    // A partial group is not predicted or transposed. Keeping it byte-aligned
    // avoids hidden per-plane padding and makes the wire overhead exactly zero.
    std::ranges::copy(source.subspan(groups * group_bytes), destination.subspan(groups * group_bytes).begin());
}

template <typename Word, NumericMode Mode>
void bit_planes_tiled(std::span<const std::byte> source, std::span<std::byte> destination, bool inverse) {
    constexpr auto group_bytes = 8U * sizeof(Word);
    constexpr std::size_t tile_groups = 64U;
    const auto groups = source.size() / group_bytes;
    Word previous = 0;
    std::array<std::byte, tile_groups * group_bytes> storage{};
    // Preserve the exact complete-plane layout. Compute a cache-sized tile
    // first, then transfer each contiguous tile plane to its final location.
    // Prediction state continues across tiles; only memory order changes.
    for (std::size_t start = 0; start < groups; start += tile_groups) {
        const auto count = std::min(tile_groups, groups - start);
        auto tile = std::span(storage).first(count * group_bytes);
        if (inverse) {
            for (std::size_t plane = 0; plane < group_bytes; ++plane) {
                std::ranges::copy(source.subspan(plane * groups + start, count),
                                  tile.subspan(plane * count, count).begin());
            }
        }
        for (std::size_t group = 0; group < count; ++group) {
            const auto offset = (start + group) * group_bytes;
            if (!inverse) {
                auto words = source.subspan(offset, group_bytes);
                std::array<Word, 8> residuals{};
                for (auto& residual : residuals) {
                    residual = predict<Word, Mode>(read_word<Word>(words.first<sizeof(Word)>()), previous);
                    words = words.subspan(sizeof(Word));
                }
                encode_bit_group(residuals, tile, count, group);
            } else {
                auto words = destination.subspan(offset, group_bytes);
                const auto residuals = decode_bit_group<Word>(tile, count, group);
                for (const auto residual : residuals) {
                    write_word<Word>(words.first<sizeof(Word)>(), restore<Word, Mode>(residual, previous));
                    words = words.subspan(sizeof(Word));
                }
            }
        }
        if (!inverse) {
            for (std::size_t plane = 0; plane < group_bytes; ++plane) {
                std::ranges::copy(tile.subspan(plane * count, count),
                                  destination.subspan(plane * groups + start, count).begin());
            }
        }
    }
    std::ranges::copy(source.subspan(groups * group_bytes), destination.subspan(groups * group_bytes).begin());
}

template <typename Word, NumericMode Mode>
void bit_planes(std::span<const std::byte> source, std::span<std::byte> destination, bool inverse) {
    // Small extents already fit the direct memory access pattern; avoid an
    // extra tile copy unless a full large block can benefit from locality.
    constexpr std::size_t kTiledMinimumBytes = 4U * 1024U * 1024U;
    if (source.size() < kTiledMinimumBytes) {
        return bit_planes_direct<Word, Mode>(source, destination, inverse);
    }
    return bit_planes_tiled<Word, Mode>(source, destination, inverse);
}

template <typename Word>
void dispatch_mode(std::span<const std::byte> source, std::span<std::byte> destination, NumericMode mode,
                   bool inverse) {
    switch (mode) {
    case NumericMode::Shuffle:
        return byte_planes<Word, NumericMode::Shuffle>(source, destination, inverse);
    case NumericMode::DeltaShuffle:
        return byte_planes<Word, NumericMode::DeltaShuffle>(source, destination, inverse);
    case NumericMode::XorShuffle:
        return byte_planes<Word, NumericMode::XorShuffle>(source, destination, inverse);
    case NumericMode::BitPlane:
        return bit_planes<Word, NumericMode::BitPlane>(source, destination, inverse);
    case NumericMode::DeltaBitPlane:
        return bit_planes<Word, NumericMode::DeltaBitPlane>(source, destination, inverse);
    case NumericMode::XorBitPlane:
        return bit_planes<Word, NumericMode::XorBitPlane>(source, destination, inverse);
    default:
        throw std::invalid_argument("unknown research numeric mode");
    }
}

using Histogram = std::array<std::size_t, 256>;

double entropy(const Histogram& histogram, std::size_t total) {
    double weighted = 0;
    for (const auto count : histogram) {
        if (count != 0U) {
            const auto probability = static_cast<double>(count) / static_cast<double>(total);
            weighted -= probability * std::log2(probability);
        }
    }
    return weighted;
}

}  // namespace

void transform_numeric_bytes(std::span<const std::byte> source, std::span<std::byte> destination,
                             NumericTransform transform, bool inverse) {
    if (source.size() != destination.size()) {
        throw std::invalid_argument("numeric source and destination extents differ");
    }
    require_disjoint(source, destination);
    if (transform.mode == NumericMode::Plain && transform.width == 0U) {
        std::ranges::copy(source, destination.begin());
        return;
    }
    switch (transform.width) {
    case 2:
        return dispatch_mode<std::uint16_t>(source, destination, transform.mode, inverse);
    case 4:
        return dispatch_mode<std::uint32_t>(source, destination, transform.mode, inverse);
    case 8:
        return dispatch_mode<std::uint64_t>(source, destination, transform.mode, inverse);
    default:
        throw std::invalid_argument("invalid research numeric word width");
    }
}

void transform_numeric_byte_codes(std::span<const std::byte> source, std::span<std::byte> destination, NumericMode mode,
                                  bool inverse) {
    if (source.size() != destination.size()) {
        throw std::invalid_argument("numeric byte-code extents differ");
    }
    require_disjoint(source, destination);
    dispatch_mode<std::uint8_t>(source, destination, mode, inverse);
}

double numeric_lane_information(std::span<const std::byte> sample, std::uint8_t width) {
    if (width != 2U && width != 4U && width != 8U) {
        throw std::invalid_argument("invalid research numeric word width");
    }
    const auto words = sample.size() / width;
    if (words * width < 256U) {
        return 0;
    }
    std::array<Histogram, 8> lanes{};
    Histogram combined{};
    for (std::size_t word = 0; word < words; ++word) {
        for (std::size_t lane = 0; lane < width; ++lane) {
            const auto value = static_cast<std::uint8_t>(sample[word * width + lane]);
            ++lanes[lane][value];
            ++combined[value];
        }
    }
    double lane_entropy = 0;
    for (std::size_t lane = 0; lane < width; ++lane) {
        lane_entropy += entropy(lanes[lane], words);
    }
    return std::max(0.0, entropy(combined, words * width) - lane_entropy / width);
}

}  // namespace flitzzip::structured

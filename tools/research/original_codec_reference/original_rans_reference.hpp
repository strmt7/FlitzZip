#pragma once

// Private scalar reference for the existing first-party rANS payload grammar.
// Not a shipping encoder, CPU fallback, archive kind, or native GPU witness.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::rans_reference {

inline constexpr std::size_t kMaxSource = 65536U;
inline constexpr std::size_t kMaxCandidates = 405U;
inline constexpr std::uint32_t kLower = 1U << 23U;
inline constexpr std::uint64_t kUpper = 1ULL << 31U;
using Bytes = std::vector<std::byte>;
using Row = std::array<std::uint32_t, 256U>;

struct Options {
    unsigned precision;
    unsigned context_bits;
    unsigned segment_shift;
};
struct SearchResult {
    Bytes payload;
    std::size_t ordinal{};
};

inline void validate_options(Options o) {
    if (o.precision < 8U || o.precision > 16U || o.context_bits > 8U ||
        o.segment_shift < 8U || o.segment_shift > 12U) {
        throw std::invalid_argument("reference options");
    }
}
inline void validate_source(std::span<const std::byte> source, std::size_t limit) {
    if (source.empty() || source.size() > kMaxSource || limit > source.size()) {
        throw std::invalid_argument("reference source or budget");
    }
}

// Independently remove every presently subunit positive quota in one wave.
// This is not the GPU sorted-floor walk; the shared mathematical fixed point
// and actual symbol remainder tie are checked separately.
inline Row normalize(const Row& counts, unsigned precision) {
    if (precision < 8U || precision > 16U) {
        throw std::invalid_argument("reference precision");
    }
    const auto target = 1U << precision;
    Row frequencies{};
    std::array<bool, 256U> active{};
    std::uint64_t total = 0U;
    for (std::size_t i = 0U; i < counts.size(); ++i) {
        total += counts[i];
        active[i] = counts[i] != 0U;
    }
    if (total > kMaxSource) {
        throw std::invalid_argument("reference row extent");
    }
    if (total == 0U) {
        return frequencies;
    }
    auto remaining_count = total;
    auto remaining_mass = target;
    for (;;) {
        std::array<bool, 256U> fixed{};
        bool any = false;
        for (std::size_t symbol = 0U; symbol < counts.size(); ++symbol) {
            fixed[symbol] = active[symbol] &&
                            std::uint64_t{counts[symbol]} * remaining_mass < remaining_count;
            any = any || fixed[symbol];
        }
        if (!any) {
            break;
        }
        for (std::size_t symbol = 0U; symbol < counts.size(); ++symbol) {
            if (fixed[symbol]) {
                if (counts[symbol] >= remaining_count || remaining_mass <= 1U) {
                    throw std::logic_error("reference empty active mass");
                }
                active[symbol] = false;
                frequencies[symbol] = 1U;
                remaining_count -= counts[symbol];
                --remaining_mass;
            }
        }
    }
    struct Remainder {
        std::size_t symbol;
        std::uint64_t residue;
    };
    std::vector<Remainder> order;
    order.reserve(counts.size());
    std::uint32_t allocated = 0U;
    for (std::size_t symbol = 0U; symbol < counts.size(); ++symbol) {
        if (active[symbol]) {
            const auto ideal = std::uint64_t{counts[symbol]} * remaining_mass;
            const auto quotient = ideal / remaining_count;
            if (quotient == 0U || quotient > remaining_mass || quotient > remaining_mass - allocated) {
                throw std::logic_error("reference quota");
            }
            frequencies[symbol] = static_cast<std::uint32_t>(quotient);
            allocated += frequencies[symbol];
            order.push_back(Remainder{symbol, ideal % remaining_count});
        }
    }
    if (order.empty() || remaining_mass - allocated >= order.size()) {
        throw std::logic_error("reference remainder extent");
    }
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
        return a.residue != b.residue ? a.residue > b.residue : a.symbol < b.symbol;
    });
    for (std::size_t i = 0U; i < remaining_mass - allocated; ++i) {
        ++frequencies[order[i].symbol];
    }
    std::uint32_t check = 0U;
    for (std::size_t symbol = 0U; symbol < counts.size(); ++symbol) {
        if ((counts[symbol] == 0U) != (frequencies[symbol] == 0U) ||
            frequencies[symbol] > target - check) {
            throw std::logic_error("reference frequency mass");
        }
        check += frequencies[symbol];
    }
    if (check != target) {
        throw std::logic_error("reference mass differs");
    }
    return frequencies;
}

namespace detail {

struct Model {
    Row count{};
    Row frequency{};
    std::array<std::uint32_t, 257U> prefix{};
    std::uint32_t alphabet = 0U;
};

inline std::uint32_t sample(std::byte value) noexcept {
    return std::to_integer<std::uint32_t>(value);
}
inline std::size_t context(std::span<const std::byte> source, std::size_t i,
                           std::size_t begin, Options options) noexcept {
    return (i == begin ? 0U : sample(source[i - 1U])) >> (8U - options.context_bits);
}
inline void word(Bytes& bytes, std::uint32_t value, unsigned width) {
    for (unsigned i = 0U; i < width; ++i) {
        bytes.push_back(static_cast<std::byte>((value >> (8U * i)) & 255U));
    }
}

inline Bytes encode_segment(std::span<const std::byte> source, std::size_t begin, std::size_t end,
                            std::span<const Model> models, Options options) {
    const auto count = end - begin;
    Bytes reverse;
    reverse.reserve(2U * count);
    auto state = kLower;
    const auto scale = 1U << options.precision;
    for (auto i = end; i > begin;) {
        --i;
        const auto& model = models[context(source, i, begin, options)];
        const auto symbol = sample(source[i]);
        const auto frequency = model.frequency[symbol];
        if (frequency == 0U) {
            throw std::logic_error("reference absent symbol");
        }
        const auto threshold = (1ULL << (31U - options.precision)) * frequency;
        unsigned emitted = 0U;
        while (state >= threshold) {
            if (emitted == 2U) {
                throw std::logic_error("reference renormalization bound");
            }
            reverse.push_back(static_cast<std::byte>(state % 256U));
            state /= 256U;
            ++emitted;
        }
        // Independent exact integer division, not the device's reciprocal.
        const auto next = std::uint64_t{state / frequency} * scale +
                          state % frequency + model.prefix[symbol];
        if (next < kLower || next >= kUpper) {
            throw std::logic_error("reference state bound");
        }
        state = static_cast<std::uint32_t>(next);
    }
    Bytes stream;
    stream.reserve(4U + reverse.size());
    word(stream, state, 4U);
    stream.insert(stream.end(), reverse.rbegin(), reverse.rend());
    return stream;
}
}  // namespace detail

inline std::optional<Bytes> encode(std::span<const std::byte> source, Options options, std::size_t limit) {
    validate_source(source, limit);
    validate_options(options);
    const auto segment_bytes = std::size_t{1U} << options.segment_shift;
    const auto segments = 1U + (source.size() - 1U) / segment_bytes;
    if (11U + 8U * segments >= limit) {
        return std::nullopt;
    }
    const auto contexts = std::size_t{1U} << options.context_bits;
    std::vector<detail::Model> models(contexts);
    for (std::size_t begin = 0U; begin < source.size(); begin += segment_bytes) {
        const auto end = std::min(source.size(), begin + segment_bytes);
        for (auto i = begin; i < end; ++i) {
            ++models[detail::context(source, i, begin, options)].count[detail::sample(source[i])];
        }
    }
    std::size_t present = 0U;
    std::size_t model_bytes = 0U;
    for (auto& model : models) {
        model.frequency = normalize(model.count, options.precision);
        for (std::size_t symbol = 0U; symbol < model.frequency.size(); ++symbol) {
            const auto frequency = model.frequency[symbol];
            model.alphabet += frequency != 0U ? 1U : 0U;
            model.prefix[symbol + 1U] = model.prefix[symbol] + frequency;
        }
        if (model.alphabet != 0U) {
            ++present;
            model_bytes += 2U + (model.alphabet == 1U ? 1U : 3U * model.alphabet);
        }
    }
    const auto header = 4U + model_bytes + 4U * (segments + 1U);
    if (present == 0U || present > contexts) {
        throw std::logic_error("reference model inventory");
    }
    if (header + 4U * segments >= limit) {
        return std::nullopt;
    }
    Bytes streams;
    std::vector<std::uint32_t> offsets;
    offsets.reserve(segments + 1U);
    offsets.push_back(0U);
    for (std::size_t begin = 0U; begin < source.size(); begin += segment_bytes) {
        const auto end = std::min(source.size(), begin + segment_bytes);
        const auto next = detail::encode_segment(source, begin, end, models, options);
        const auto remaining = segments - offsets.size();
        if (header + streams.size() + next.size() + 4U * remaining >= limit) {
            return std::nullopt;
        }
        streams.insert(streams.end(), next.begin(), next.end());
        offsets.push_back(static_cast<std::uint32_t>(streams.size()));
    }
    if (offsets.size() != segments + 1U || header + streams.size() >= limit) {
        throw std::logic_error("reference payload extent");
    }
    Bytes payload;
    payload.reserve(header + streams.size());
    payload.insert(payload.end(), {static_cast<std::byte>(options.precision),
                                   static_cast<std::byte>(options.context_bits),
                                   static_cast<std::byte>(options.segment_shift),
                                   static_cast<std::byte>(present - 1U)});
    for (std::size_t row = 0U; row < models.size(); ++row) {
        const auto& model = models[row];
        if (model.alphabet == 0U) {
            continue;
        }
        payload.push_back(static_cast<std::byte>(row));
        payload.push_back(static_cast<std::byte>(model.alphabet - 1U));
        for (std::size_t symbol = 0U; symbol < model.frequency.size(); ++symbol) {
            const auto frequency = model.frequency[symbol];
            if (frequency != 0U) {
                payload.push_back(static_cast<std::byte>(symbol));
                if (model.alphabet != 1U) {
                    if (frequency > 65535U) {
                        throw std::logic_error("reference sparse frequency");
                    }
                    detail::word(payload, frequency, 2U);
                }
            }
        }
    }
    for (const auto offset : offsets) {
        detail::word(payload, offset, 4U);
    }
    if (payload.size() != header) {
        throw std::logic_error("reference header extent");
    }
    payload.insert(payload.end(), streams.begin(), streams.end());
    return payload;
}

inline std::optional<SearchResult> encode_best(std::span<const std::byte> source,
                                                std::span<const Options> candidates, std::size_t limit) {
    validate_source(source, limit);
    if (candidates.size() > kMaxCandidates) {
        throw std::invalid_argument("reference candidate count");
    }
    for (const auto candidate : candidates) {
        validate_options(candidate);
    }
    std::optional<SearchResult> best;
    for (std::size_t i = 0U; i < candidates.size(); ++i) {
        auto body = encode(source, candidates[i], best ? best->payload.size() : limit);
        if (body) {
            best = SearchResult{std::move(*body), i};
        }
    }
    return best;
}

}  // namespace flitzzip::research::rans_reference

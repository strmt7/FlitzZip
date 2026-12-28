#pragma once
// Independently authored bounded structural inverse of the exact original
// scalar private rANS writer grammar. No historical decoder implementation,
// archive method, product default, hardware, authority or integrity claim.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::rans_decode_reference {
using Byte = std::byte;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
inline constexpr std::size_t max_logical = 65536U;
inline constexpr std::uint32_t state_lower = 1U << 23U;
inline constexpr std::uint64_t state_upper = 1ULL << 31U;
inline constexpr std::size_t max_contexts = 256U;
inline constexpr std::size_t max_segments = 256U;
inline constexpr std::size_t named_bytes = 1072U * max_contexts + sizeof(std::uint32_t) * (max_segments + 1U);
static_assert(named_bytes == 275460U);

enum class Fault {
    budget,
    extent,
    header_options,
    model_inventory,
    row_order,
    symbol_order,
    model_extent,
    frequency,
    mass,
    offset_extent,
    offset_geometry,
    initial_state,
    context,
    slot,
    inverse_state,
    stream,
    terminal,
    inventory
};
class Refusal final : public std::runtime_error {
  public:
    explicit Refusal(Fault why) : std::runtime_error("original rANS inverse refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
struct Options {
    unsigned precision{}, context_bits{}, segment_shift{};
    bool operator==(const Options&) const = default;
};
struct Work {
    std::size_t models{}, modeled_symbols{}, segments{}, symbols{}, renorm_bytes{}, observed_symbols{};
    bool operator==(const Work&) const = default;
};
struct Decoded {
    Bytes logical;
    Options options;
    Work work;
};

namespace detail {
inline void need(bool good, Fault why) {
    if (!good)
        throw Refusal(why);
}
inline std::uint32_t octet(Byte x) noexcept {
    return std::to_integer<std::uint32_t>(x);
}
class Cursor {
  public:
    explicit Cursor(View wire) : wire_(wire) {}
    [[nodiscard]] std::size_t position() const noexcept {
        return at_;
    }
    [[nodiscard]] std::uint32_t read(unsigned width, Fault why) {
        need(width >= 1U && width <= 4U && at_ <= wire_.size() && static_cast<std::size_t>(width) <= wire_.size() - at_,
             why);
        std::uint32_t value = 0U;
        for (unsigned i = 0U; i < width; ++i)
            value |= octet(wire_[at_++]) << (8U * i);
        return value;
    }

  private:
    View wire_;
    std::size_t at_{};
};
struct Model {
    std::array<std::uint32_t, 257U> prefix{};
    std::array<std::uint64_t, 4U> observed{};
    std::uint16_t alphabet{}, observed_count{};
    bool present{};
};
static_assert(sizeof(Model) <= 1072U);

inline void read_model(Cursor& cursor, Model& model, std::size_t alphabet, std::uint32_t scale, Work& work) {
    need(!model.present && alphabet >= 1U && alphabet <= 256U, Fault::model_inventory);
    std::uint32_t total = 0U, prior = 0U;
    for (std::size_t i = 0U; i < alphabet; ++i) {
        const auto symbol = cursor.read(1U, Fault::model_extent);
        need(i == 0U || symbol > prior, Fault::symbol_order);
        const auto frequency = alphabet == 1U ? scale : cursor.read(2U, Fault::model_extent);
        need(frequency > 0U, Fault::frequency);
        need(total <= scale && frequency <= scale - total, Fault::mass);
        total += frequency;
        model.prefix[static_cast<std::size_t>(symbol) + 1U] = frequency;
        prior = symbol;
    }
    need(total == scale, Fault::mass);
    for (std::size_t i = 1U; i < model.prefix.size(); ++i)
        model.prefix[i] += model.prefix[i - 1U];
    need(model.prefix.front() == 0U && model.prefix.back() == scale, Fault::mass);
    model.alphabet = static_cast<std::uint16_t>(alphabet);
    model.present = true;
    ++work.models;
    work.modeled_symbols += alphabet;
}
inline std::uint32_t initial(View wire, std::size_t begin, std::size_t end) {
    need(begin <= end && end <= wire.size() && end - begin >= 4U, Fault::offset_geometry);
    std::uint32_t value = 0U;
    for (unsigned i = 0U; i < 4U; ++i)
        value |= octet(wire[begin + i]) << (8U * i);
    need(value >= state_lower && static_cast<std::uint64_t>(value) < state_upper, Fault::initial_state);
    return value;
}
inline std::size_t symbol_for(Model& model, std::uint32_t slot, Work& work) {
    need(model.present, Fault::context);
    const auto first = model.prefix.begin() + 1;
    const auto found = std::upper_bound(first, model.prefix.end(), slot);
    need(found != model.prefix.end(), Fault::slot);
    const auto symbol = static_cast<std::size_t>(found - first);
    need(symbol < 256U && model.prefix[symbol] <= slot && slot < model.prefix[symbol + 1U] &&
             model.prefix[symbol] < model.prefix[symbol + 1U],
         Fault::slot);
    const auto bit = std::uint64_t{1U} << static_cast<unsigned>(symbol % 64U);
    auto& bits = model.observed[symbol / 64U];
    if ((bits & bit) == 0U) {
        bits |= bit;
        need(model.observed_count < model.alphabet, Fault::inventory);
        ++model.observed_count;
        ++work.observed_symbols;
    }
    return symbol;
}
}  // namespace detail

[[nodiscard]] inline Decoded decode(View wire, std::size_t logical, std::size_t budget) {
    using detail::need;
    need(budget >= named_bytes, Fault::budget);
    need(logical > 0U && logical <= max_logical && wire.size() >= 19U && wire.size() < logical, Fault::extent);
    detail::Cursor cursor(wire);
    const Options options{cursor.read(1U, Fault::header_options), cursor.read(1U, Fault::header_options),
                          cursor.read(1U, Fault::header_options)};
    need(options.precision >= 8U && options.precision <= 16U && options.context_bits <= 8U &&
             options.segment_shift >= 8U && options.segment_shift <= 12U,
         Fault::header_options);
    const auto scale = std::uint32_t{1U} << options.precision;
    const auto contexts = std::size_t{1U} << options.context_bits;
    const auto segment_bytes = std::size_t{1U} << options.segment_shift;
    const auto segments = 1U + (logical - 1U) / segment_bytes;
    const auto present = std::size_t{1U} + cursor.read(1U, Fault::model_inventory);
    need(contexts >= 1U && contexts <= max_contexts && segments >= 1U && segments <= max_segments && present >= 1U &&
             present <= contexts,
         Fault::model_inventory);
    std::vector<detail::Model> models(contexts);
    need(models.capacity() <= contexts, Fault::budget);
    Work work{};
    std::size_t prior_row = 0U;
    for (std::size_t i = 0U; i < present; ++i) {
        const auto row = static_cast<std::size_t>(cursor.read(1U, Fault::model_extent));
        need(row < contexts && (i == 0U || row > prior_row), Fault::row_order);
        const auto alphabet = std::size_t{1U} + cursor.read(1U, Fault::model_extent);
        detail::read_model(cursor, models[row], alphabet, scale, work);
        prior_row = row;
    }
    std::array<std::uint32_t, max_segments + 1U> offsets{};
    for (std::size_t i = 0U; i <= segments; ++i)
        offsets[i] = cursor.read(4U, Fault::offset_extent);
    const auto stream_start = cursor.position();
    need(stream_start <= wire.size() && offsets.front() == 0U &&
             static_cast<std::size_t>(offsets[segments]) == wire.size() - stream_start,
         Fault::offset_geometry);
    for (std::size_t i = 0U; i < segments; ++i) {
        const auto remaining = logical - i * segment_bytes;
        const auto extent = (std::min)(remaining, segment_bytes);
        const auto from = static_cast<std::size_t>(offsets[i]), to = static_cast<std::size_t>(offsets[i + 1U]);
        need(from <= to && to <= wire.size() - stream_start && to - from >= 4U && to - from <= 4U + 2U * extent,
             Fault::offset_geometry);
    }
    Bytes output(logical);
    need(output.capacity() <= logical, Fault::budget);
    std::size_t written = 0U;
    for (std::size_t segment = 0U; segment < segments; ++segment) {
        const auto extent = (std::min)(logical - written, segment_bytes);
        auto at = stream_start + static_cast<std::size_t>(offsets[segment]);
        const auto end = stream_start + static_cast<std::size_t>(offsets[segment + 1U]);
        auto state = detail::initial(wire, at, end);
        at += 4U;
        std::uint32_t previous = 0U;  // context reset at every segment
        for (std::size_t i = 0U; i < extent; ++i) {
            need(written < logical, Fault::extent);
            const auto context = static_cast<std::size_t>(previous >> (8U - options.context_bits));
            need(context < models.size() && models[context].present, Fault::context);
            auto& model = models[context];
            const auto slot = state & (scale - 1U);
            const auto symbol = detail::symbol_for(model, slot, work);
            const auto prefix = model.prefix[symbol], frequency = model.prefix[symbol + 1U] - prefix;
            std::uint64_t inverse = std::uint64_t{frequency} * (state >> options.precision) + (slot - prefix);
            need(inverse >= 128U && inverse < state_upper, Fault::inverse_state);
            unsigned consumed = 0U;
            while (inverse < state_lower) {
                need(at < end && consumed < 2U, Fault::stream);
                inverse = inverse * 256U + detail::octet(wire[at++]);
                need(inverse < state_upper, Fault::inverse_state);
                ++consumed;
                ++work.renorm_bytes;
            }
            state = static_cast<std::uint32_t>(inverse);
            previous = static_cast<std::uint32_t>(symbol);
            output[written++] = static_cast<Byte>(symbol);
            ++work.symbols;
        }
        need(state == state_lower && at == end, Fault::terminal);
        ++work.segments;
    }
    need(written == logical && work.symbols == logical && work.segments == segments && work.models == present &&
             work.renorm_bytes <= 2U * logical,
         Fault::extent);
    for (const auto& model : models)
        need(!model.present || (model.alphabet > 0U && model.observed_count == model.alphabet), Fault::inventory);
    need(work.observed_symbols == work.modeled_symbols, Fault::inventory);
    return {std::move(output), options, work};
}
}  // namespace flitzzip::research::rans_decode_reference

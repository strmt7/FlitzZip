#pragma once

// Original dense/inclusive independent-block causal literal model.
#include "cr_jl_types.hpp"
#include <algorithm>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <utility>

namespace flitz::research::cr_joint_literal {
namespace primary_detail {
inline void need(bool ok, Fault why) {
    if (!ok)
        throw Hold(why);
}
struct Extent {
    std::size_t literals{}, bits{}, wire{};
};
[[nodiscard]] inline Extent extent_from_literals(std::size_t n, std::size_t literals) {
    need(n >= 1U && n <= kMaxLogical && literals >= 1U && literals <= n, Fault::geometry);
    const auto bits = 112U * literals + 34U;
    return {literals, bits, (bits + 7U) / 8U};
}
[[nodiscard]] inline Extent inspect(std::size_t n, Plan plan) {
    need(n >= 1U && n <= kMaxLogical && plan.size() <= kMaxPhrases, Fault::geometry);
    std::size_t offset = 0U, literals = 0U;
    for (const auto& step : plan) {
        need(step.run <= n - offset, Fault::geometry);
        offset += step.run;
        literals += step.run;
        need(step.length >= 4U && step.length <= n - offset && step.distance >= 1U && step.distance <= offset,
             Fault::geometry);
        offset += step.length;
    }
    literals += n - offset;
    return extent_from_literals(n, literals);
}
inline void source_matches(View input, Plan plan) {
    std::size_t offset = 0U;
    for (const auto& step : plan) {
        offset += step.run;
        for (std::size_t i = 0U; i < step.length; ++i, ++offset) {
            need(input[offset] == input[offset - step.distance], Fault::source);
        }
    }
}
struct Pair {
    std::uint16_t zero = 1U, one = 1U;
    [[nodiscard]] std::uint32_t count() const noexcept {
        return static_cast<std::uint32_t>(zero) + static_cast<std::uint32_t>(one);
    }
    [[nodiscard]] std::uint32_t frequency() const {
        const auto n = count();
        need(zero != 0U && one != 0U && n <= 1023U, Fault::model);
        return std::clamp(4096U * static_cast<std::uint32_t>(zero) / n, 1U, 4095U);
    }
    void update(unsigned bit, std::uint32_t& rescales) {
        need(bit <= 1U && zero != 0U && one != 0U && count() <= 1023U, Fault::model);
        auto& slot = bit != 0U ? one : zero;
        ++slot;
        if (count() == 1024U) {
            zero = static_cast<std::uint16_t>((static_cast<std::uint32_t>(zero) + 1U) / 2U);
            one = static_cast<std::uint16_t>((static_cast<std::uint32_t>(one) + 1U) / 2U);
            need(zero != 0U && one != 0U && count() <= 513U, Fault::model);
            ++rescales;
        }
    }
};
static_assert(sizeof(Pair) == 4U);
struct Model {
    std::array<Pair, 255U> global{};
    std::array<Pair, 65535U> previous{};
    std::array<Pair, 65536U> literal_two{};
    std::array<Pair, 65536U> output_two{};
};
static_assert(sizeof(Model) == kModelBytes);
struct History {
    std::uint32_t a = 256U, b = 256U;
    void advance(std::uint8_t octet) noexcept {
        a = b;
        b = octet;
    }
};
struct Indices {
    std::size_t zero, one, two;
};
[[nodiscard]] inline Indices indices(History h, std::uint32_t prefix) {
    need(h.a <= 256U && h.b <= 256U && prefix >= 1U && prefix <= 255U, Fault::model);
    const auto low = prefix - 1U, one = h.b * 255U + low, key = (h.a * 257U + h.b) * 255U + low;
    const auto mixed = static_cast<std::uint32_t>(static_cast<std::uint64_t>(key) * 2654435761ULL);
    need(low < 255U && one < 65535U && key <= 16842494U, Fault::model);
    return {low, one, mixed >> 16U};
}
[[nodiscard]] inline std::uint32_t probability(const Model& model, Indices i) {
    const auto& g = model.global[i.zero];
    const auto& p = model.previous[i.one];
    const auto& l = model.literal_two[i.two];
    const auto& o = model.output_two[i.two];
    const auto q0 = g.frequency(), q1 = p.frequency(), q2 = l.frequency(), q3 = o.frequency();
    const auto w1 = (std::min)(32U, p.count() - 2U), w2 = (std::min)(64U, l.count() - 2U),
               w3 = (std::min)(32U, o.count() - 2U);
    return std::clamp((8U * q0 + w1 * q1 + w2 * q2 + w3 * q3) / (8U + w1 + w2 + w3), 1U, 4095U);
}
inline void update(Model& model, Indices i, unsigned bit, bool copied, Work& w) {
    if (!copied) {
        model.global[i.zero].update(bit, w.rescales[0]);
        ++w.updates[0];
        model.previous[i.one].update(bit, w.rescales[1]);
        ++w.updates[1];
        model.literal_two[i.two].update(bit, w.rescales[2]);
        ++w.updates[2];
        ++w.decisions;
    } else
        ++w.training;
    model.output_two[i.two].update(bit, w.rescales[3]);
    ++w.updates[3];
}
inline constexpr std::uint64_t half = 2147483648ULL, quarter = 1073741824ULL, three = 3221225472ULL;
struct Interval {
    std::uint64_t lo = 0U, hi = 4294967295ULL;
    [[nodiscard]] std::uint64_t span() const {
        need(lo <= hi, Fault::interval);
        return hi - lo + 1U;
    }
    [[nodiscard]] std::uint64_t cut(std::uint32_t frequency) const {
        need(frequency >= 1U && frequency < 4096U && span() >= quarter, Fault::interval);
        const auto left = span() * frequency / 4096U;
        need(left > 0U && left < span(), Fault::interval);
        return lo + left - 1U;
    }
    void choose(std::uint64_t boundary, unsigned bit) noexcept {
        if (bit != 0U)
            lo = boundary + 1U;
        else
            hi = boundary;
    }
    enum class Step : std::uint8_t { done, zero, one, pending };
    [[nodiscard]] Step step() const noexcept {
        if (hi < half)
            return Step::zero;
        if (lo >= half)
            return Step::one;
        if (lo >= quarter && hi < three)
            return Step::pending;
        return Step::done;
    }
    [[nodiscard]] static std::uint64_t offset(Step kind) noexcept {
        return kind == Step::one ? half : kind == Step::pending ? quarter : 0U;
    }
    void normalize(Step kind) noexcept {
        const auto bias = offset(kind);
        lo = (lo - bias) * 2U;
        hi = (hi - bias) * 2U + 1U;
    }
};
struct Capacity {};
struct Writer {
    explicit Writer(std::size_t cap) : data(cap) {
        need(data.capacity() <= cap, Fault::capacity);
    }
    Bytes data;
    std::size_t position{};
    void put(unsigned bit) {
        if (position >= data.size() * 8U)
            throw Capacity{};
        const auto shift = static_cast<unsigned>(7U - position % 8U);
        data[position / 8U] = static_cast<std::uint8_t>(data[position / 8U] | (bit << shift));
        ++position;
    }
    void follow(unsigned bit, std::uint32_t& pending) {
        put(bit);
        while (pending != 0U) {
            put(1U - bit);
            --pending;
        }
    }
    [[nodiscard]] Bytes finish() {
        data.resize((position + 7U) / 8U);
        return std::move(data);
    }
};
struct Reader {
    View data;
    std::uint32_t bits{};
    std::uint32_t position{};
    [[nodiscard]] unsigned at(std::size_t i) const {
        return (static_cast<unsigned>(data[i / 8U]) >> static_cast<unsigned>(7U - i % 8U)) & 1U;
    }
    Reader(View wire, std::uint32_t meaningful, Extent extent) : data(wire), bits(meaningful) {
        need(bits >= 34U && bits <= extent.bits && data.size() == (static_cast<std::size_t>(bits) + 7U) / 8U,
             Fault::bits);
        for (std::size_t i = bits - 32U; i < bits; ++i)
            need(at(i) == 0U, Fault::suffix);
        for (std::size_t i = bits; i < data.size() * 8U; ++i)
            need(at(i) == 0U, Fault::padding);
    }
    [[nodiscard]] unsigned get() {
        need(position < bits, Fault::bits);
        const auto bit = at(position);
        ++position;
        return bit;
    }
};
inline void step_count(Work& w, unsigned& steps, Extent extent) {
    ++steps;
    ++w.renorm;
    need(steps <= 14U && w.renorm <= extent.bits - 34U, Fault::interval);
}
// One exact causal byte. The caller supplies only an already reconstructed
// predecessor for copied bytes; literal bytes are learned from the interval.
[[nodiscard]] inline std::uint8_t decode_octet(Model& model, History& h, Interval& state, Reader& reader,
                                               std::uint64_t& value, std::uint32_t& pending, Work& w, Extent extent,
                                               bool copied, std::uint8_t octet) {
    std::uint32_t prefix = 1U;
    for (unsigned digit = 0U; digit < 8U; ++digit) {
        const auto i = indices(h, prefix);
        auto bit = (static_cast<unsigned>(octet) >> (7U - digit)) & 1U;
        if (!copied) {
            need(value >= state.lo && value <= state.hi, Fault::interval);
            const auto boundary = state.cut(probability(model, i));
            bit = value > boundary ? 1U : 0U;
            state.choose(boundary, bit);
            unsigned steps = 0U;
            for (auto kind = state.step(); kind != Interval::Step::done; kind = state.step()) {
                step_count(w, steps, extent);
                if (kind == Interval::Step::pending) {
                    ++pending;
                    w.max_pending = (std::max)(w.max_pending, pending);
                } else
                    pending = 0U;
                const auto bias = Interval::offset(kind);
                need(value >= bias && value - bias < half, Fault::interval);
                value = (value - bias) * 2U + reader.get();
                state.normalize(kind);
                need(value >= state.lo && value <= state.hi, Fault::interval);
            }
            need(state.span() >= quarter, Fault::interval);
        }
        update(model, i, bit, copied, w);
        prefix = 2U * prefix + bit;
    }
    const auto result = prefix - 256U;
    need(result <= 255U && (!copied || result == octet), Fault::model);
    const auto completed = static_cast<std::uint8_t>(result);
    h.advance(completed);
    if (copied)
        ++w.copy;
    else
        ++w.literal;
    return completed;
}
template <class Emit> inline void walk(std::size_t n, Plan plan, Emit&& emit) {
    std::size_t position = 0U;
    for (const auto& step : plan) {
        for (std::size_t i = 0U; i < step.run; ++i, ++position)
            emit(position, std::size_t{0U});
        for (std::size_t i = 0U; i < step.length; ++i, ++position)
            emit(position, step.distance);
    }
    while (position < n) {
        emit(position, std::size_t{0U});
        ++position;
    }
}
inline void final_work(const Work& w, std::size_t n, Extent e) {
    need(w.literal == e.literals && w.copy == n - e.literals && w.decisions == 8U * e.literals &&
             w.training == 8U * (n - e.literals) && w.updates[0] == w.decisions && w.updates[1] == w.decisions &&
             w.updates[2] == w.decisions && w.updates[3] == 8U * n,
         Fault::model);
}
template <class T> [[nodiscard]] inline bool overlaps(std::span<const std::byte> bytes, T& object) noexcept {
    if (bytes.empty())
        return false;
    const auto repr = std::as_bytes(std::span<T, 1>{&object, 1U});
    const std::less<const void*> before{};
    return before(bytes.data(), repr.data() + repr.size()) && before(repr.data(), bytes.data() + bytes.size());
}
}  // namespace primary_detail

[[nodiscard]] inline std::optional<Encoded> encode(View input, Plan plan, std::size_t cap) {
    using namespace primary_detail;
    const auto extent = inspect(input.size(), plan);
    need(cap <= extent.wire, Fault::capacity);
    source_matches(input, plan);
    try {
        Bytes output(input.size());
        need(output.capacity() <= input.size(), Fault::capacity);
        auto model = std::make_unique<Model>();
        History h{};
        Interval state{};
        Work w{};
        Writer writer(cap);
        std::uint32_t pending = 0U;
        walk(input.size(), plan, [&](std::size_t pos, std::size_t distance) {
            const auto value = distance != 0U ? output[pos - distance] : input[pos];
            need(value == input[pos], Fault::source);
            std::uint32_t prefix = 1U;
            for (unsigned digit = 0U; digit < 8U; ++digit) {
                const auto bit = (static_cast<unsigned>(value) >> (7U - digit)) & 1U;
                const auto i = indices(h, prefix);
                if (distance == 0U) {
                    state.choose(state.cut(probability(*model, i)), bit);
                    unsigned steps = 0U;
                    for (auto kind = state.step(); kind != Interval::Step::done; kind = state.step()) {
                        step_count(w, steps, extent);
                        if (kind == Interval::Step::pending) {
                            ++pending;
                            w.max_pending = (std::max)(w.max_pending, pending);
                        } else
                            writer.follow(kind == Interval::Step::one ? 1U : 0U, pending);
                        state.normalize(kind);
                    }
                    need(state.span() >= quarter, Fault::interval);
                }
                update(*model, i, bit, distance != 0U, w);
                prefix = 2U * prefix + bit;
            }
            output[pos] = value;
            h.advance(value);
            if (distance != 0U)
                ++w.copy;
            else
                ++w.literal;
        });
        need(pending <= w.renorm && writer.position == w.renorm - pending, Fault::bits);
        ++pending;
        writer.follow(state.lo >= quarter ? 1U : 0U, pending);
        for (unsigned j = 0U; j < 32U; ++j)
            writer.put(0U);
        need(writer.position == w.renorm + 34U, Fault::bits);
        final_work(w, input.size(), extent);
        const auto bits = static_cast<std::uint32_t>(writer.position);
        return Encoded{writer.finish(), bits, w};
    } catch (const Capacity&) {
        return std::nullopt;
    }
}
[[nodiscard]] inline Decoded decode(View wire, std::uint32_t bits, std::size_t n, Plan plan) {
    using namespace primary_detail;
    const auto extent = inspect(n, plan);
    Reader reader(wire, bits, extent);
    Bytes output(n);
    need(output.capacity() <= n, Fault::capacity);
    Work w{};
    {
        auto model = std::make_unique<Model>();
        History h{};
        Interval state{};
        std::uint64_t value = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            value = value * 2U + reader.get();
        std::uint32_t pending = 0U;
        walk(n, plan, [&](std::size_t pos, std::size_t distance) {
            const auto copied = distance != 0U;
            const auto octet = copied ? output[pos - distance] : std::uint8_t{0U};
            output[pos] = decode_octet(*model, h, state, reader, value, pending, w, extent, copied, octet);
        });
        final_work(w, n, extent);
        need(bits == w.renorm + 34U && reader.position == bits - 2U, Fault::bits);
    }
    const auto cold = encode(output, plan, wire.size());  // decode model retired before replay
    need(cold.has_value() && cold->bits == bits && cold->work == w && std::ranges::equal(cold->payload, wire),
         Fault::canonical);
    return {std::move(output), reader.position, w};
}
[[nodiscard]] inline Status publish_offer(View input, Plan plan, std::size_t cap, Encoded& destination) noexcept {
    using namespace primary_detail;
    if (destination.payload.capacity() != 0U || destination.bits != 0U || destination.work != Work{})
        return Status::dirty;
    if (overlaps(std::as_bytes(input), destination) || overlaps(std::as_bytes(plan), destination))
        return Status::overlap;
    try {
        auto result = encode(input, plan, cap);
        if (!result)
            return Status::no_offer;
        destination = std::move(*result);
        return Status::success;
    } catch (const Hold&) {
        return Status::refused;
    } catch (const std::bad_alloc&) {
        return Status::refused;
    }
}
[[nodiscard]] inline Status publish_restore(View wire, std::uint32_t bits, std::size_t n, Plan plan,
                                            Decoded& destination) noexcept {
    using namespace primary_detail;
    if (destination.output.capacity() != 0U || destination.read_bits != 0U || destination.work != Work{})
        return Status::dirty;
    if (overlaps(std::as_bytes(wire), destination) || overlaps(std::as_bytes(plan), destination))
        return Status::overlap;
    try {
        auto result = decode(wire, bits, n, plan);
        destination = std::move(result);
        return Status::success;
    } catch (const Hold&) {
        return Status::refused;
    } catch (const std::bad_alloc&) {
        return Status::refused;
    }
}
}  // namespace flitz::research::cr_joint_literal

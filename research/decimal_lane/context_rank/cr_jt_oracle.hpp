#pragma once
// Original CR-JT independent packed model and half-open arithmetic.
#include "cr_jt_types.hpp"
#include "cr_jl_oracle.hpp"
#include <algorithm>
#include <memory>
#include <new>
#include <utility>

namespace flitz::research::cr_joint_tail::oracle {
namespace detail {
namespace prior = flitz::research::cr_joint_literal;
namespace od = prior::oracle::detail;
inline void require(bool ok, Fault why) {
    if (!ok)
        throw Hold(why);
}
[[nodiscard]] inline unsigned peek(View x, std::size_t n) {
    return (static_cast<unsigned>(x[n >> 3U]) >> (7U - static_cast<unsigned>(n & 7U))) & 1U;
}
struct Cursor {
    View bytes;
    std::size_t pos{};
    [[nodiscard]] std::uint32_t next() {
        std::uint32_t value = 0U, place = 1U;
        std::array<unsigned, 3U> codes{};
        std::size_t used = 0U;
        for (;;) {
            require(used < codes.size() && pos < bytes.size(), Fault::control);
            const auto v = static_cast<unsigned>(bytes[pos++]);
            codes[used++] = v;
            value += (v % 128U) * place;
            if (v < 128U)
                break;
            place *= 128U;
        }
        auto x = value;
        std::size_t at = 0U;
        do {
            const auto lo = x % 128U;
            x /= 128U;
            require(at < used && codes[at++] == lo + (x != 0U ? 128U : 0U), Fault::control_canonical);
        } while (x != 0U);
        require(at == used, Fault::control_canonical);
        return value;
    }
};
[[nodiscard]] inline std::uint32_t take_length(Shape s, std::size_t i) {
    const auto lo = static_cast<std::uint32_t>(s.length[i]), hi = static_cast<std::uint32_t>(s.length[s.phrases + i]);
    return 4U + lo + (hi << 8U);
}
[[nodiscard]] inline od::Shape admission(Shape s) {
    require(s.logical >= 5U && s.logical <= kMaxLogical && s.phrases > 0U && s.phrases < 16384U && s.literals > 0U &&
                4U * s.phrases <= s.logical && s.literals <= s.logical - 4U * s.phrases,
            Fault::geometry);
    require(s.length.size() == s.phrases * 2U && s.control.size() >= s.phrases + 1U &&
                s.control.size() <= 3U * s.phrases + 3U,
            Fault::shape_extent);
    Cursor c{s.control};
    std::uint64_t used = 0U, lit = 0U;
    for (std::size_t i = 0U; i <= s.phrases; ++i) {
        const auto r = c.next();
        require(i != 0U || r > 0U, Fault::prefix);
        lit += r;
        used += r;
        require(lit <= s.literals && used <= s.logical, Fault::coverage);
        if (i < s.phrases) {
            used += take_length(s, i);
            require(used <= s.logical, Fault::coverage);
        }
    }
    require(c.pos == s.control.size(), Fault::control_trailing);
    require(lit == s.literals && used == s.logical, Fault::coverage);
    const auto max = 308U * s.phrases + 34U;
    return {s.phrases, max, (max + 7U) / 8U};
}
inline void input(Shape s, Raw v) {
    require(v.tags.size() == s.phrases, Fault::tag_extent);
    std::uint32_t total = 0U;
    for (const auto t : v.tags) {
        require(t < 29U, Fault::tag_range);
        if (t >= 14U)
            total += t - 13U;
    }
    require(total == v.tail_bits && v.tail.size() == (static_cast<std::size_t>(total) + 7U) / 8U, Fault::tail_extent);
    for (std::size_t i = total; i < v.tail.size() * 8U; ++i)
        require(peek(v.tail, i) == 0U, Fault::tail_pad);
}
inline void packet(View p, std::uint32_t k, const od::Shape& limits) {
    require(k >= 34U && k <= limits.limit && p.size() == (static_cast<std::size_t>(k) + 7U) / 8U, Fault::wire_extent);
    for (auto at = k - 32U; at < k; ++at)
        require(peek(p, at) == 0U, Fault::wire_suffix);
    for (std::size_t at = k; at < p.size() * 8U; ++at)
        require(peek(p, at) == 0U, Fault::wire_pad);
}
struct Location {
    std::size_t bank, id;
    std::uint32_t weight;
};
struct Packed {
    std::array<std::uint32_t, kPairs> words{};
    Packed() {
        words.fill(0x00010001U);
    }
    template <class Digit> unsigned next(std::span<const Location> records, unsigned wanted, Work& w, Digit&& digit) {
        std::uint64_t n = 0U, d = 0U;
        for (const auto& r : records) {
            require(r.bank < 8U && r.id < words.size(), Fault::model);
            const auto v = words[r.id], zero = v & 65535U, one = v >> 16U, count = zero + one;
            require(zero > 0U && one > 0U && count <= 1023U, Fault::model);
            const auto f = std::clamp(4096U * zero / count, 1U, 4095U);
            const auto weight = r.weight == 8U ? 8U : (std::min)(r.weight, count);
            n += static_cast<std::uint64_t>(f) * weight;
            d += weight;
        }
        require(d != 0U && d <= 136U, Fault::model);
        const auto f = std::clamp(static_cast<std::uint32_t>(n / d), 1U, 4095U);
        w.min_f0 = (std::min)(w.min_f0, f);
        w.max_f0 = (std::max)(w.max_f0, f);
        const auto b = digit(f, wanted);
        require(b < 2U, Fault::model);
        for (const auto& r : records) {
            const auto word = words[r.id];
            auto z = word & 65535U, o = word >> 16U;
            z += 1U - b;
            o += b;
            ++w.updates[r.bank];
            if (z + o == 1024U) {
                z = (z + 1U) >> 1U;
                o = (o + 1U) >> 1U;
                ++w.rescales[r.bank];
            }
            require(z != 0U && o != 0U && z + o <= 1023U, Fault::model);
            words[r.id] = (o << 16U) | z;
        }
        return b;
    }
};
static_assert(sizeof(Packed) == kModelBytes);
template <class Digit>
inline void traverse(Shape s, const Raw* raw, Decoded* result, Packed& model, Work& w, Digit&& digit) {
    Cursor c{s.control};
    std::uint32_t tail_at = 0U;
    std::size_t last_kind = 3U, last_width = 17U;
    std::uint32_t last_low = 0U;
    for (std::size_t i = 0U; i < s.phrases; ++i) {
        const auto r = c.next(), l = take_length(s, i);
        const std::size_t rc =
            static_cast<std::size_t>(r >= 1U) + static_cast<std::size_t>(r >= 4U) + static_cast<std::size_t>(r >= 16U);
        const std::size_t lc =
            static_cast<std::size_t>(l >= 8U) + static_cast<std::size_t>(l >= 16U) + static_cast<std::size_t>(l >= 64U);
        const auto sc = 4U * rc + lc;
        const auto expect = raw ? static_cast<unsigned>(raw->tags[i]) : 0U;
        const auto tag = [&](std::size_t index, unsigned want) {
            const std::array<Location, 4U> locations{{{0U, index, 8U},
                                                      {1U, 43U * (1U + last_kind) + index, 32U},
                                                      {2U, 43U * (5U + sc) + index, 32U},
                                                      {3U, 891U + 31U * last_width + index, 64U}}};
            ++w.tag_decisions;
            return model.next(std::span<const Location>(locations).first(index >= 12U ? 4U : 3U), want, w, digit);
        };
        std::size_t kind = 0U;
        if (tag(0U, expect > 3U ? 1U : 0U) != 0U)
            kind = tag(1U, expect > 11U ? 1U : 0U) == 0U ? 1U : 2U;
        constexpr std::array<unsigned, 3U> starts{0U, 4U, 12U}, depths{2U, 3U, 5U};
        constexpr std::array<std::size_t, 3U> roots{2U, 5U, 12U};
        const auto start = starts[kind], depth = depths[kind];
        std::size_t node = 0U;
        for (unsigned j = 0U; j < depth; ++j) {
            const auto b = tag(roots[kind] + node, raw ? ((expect - start) >> (depth - j - 1U)) & 1U : 0U);
            node = node * 2U + 1U + b;
        }
        const auto v = node - ((std::size_t{1U} << depth) - 1U), t = static_cast<std::size_t>(start) + v;
        require(t < 29U && (!raw || t == expect), Fault::width);
        if (result)
            result->tags[i] = static_cast<std::uint8_t>(t);
        if (kind == 0U)
            ++w.repeat;
        else if (kind == 1U)
            ++w.ranked;
        else {
            ++w.fresh;
            const auto width = v, planes = width < 2U ? 0U : width - 1U;
            std::size_t high = 1U;
            std::uint32_t new_low = 0U;
            for (std::size_t j = 0U; j < planes; ++j) {
                const auto k = (width - 1U) * (width - 2U) / 2U + j;
                const auto older =
                    last_width == width ? (static_cast<std::size_t>(last_low) >> (planes - 1U - j)) & 1U : 2U;
                const std::array<Location, 4U> slots{{{4U, 1461U + k, 8U},
                                                      {5U, 1581U + high * 120U + k, 32U},
                                                      {6U, 1821U + older * 120U + k, 64U},
                                                      {7U, 2181U + lc * 120U + k, 32U}}};
                require(!raw || tail_at < raw->tail_bits, Fault::tail_extent);
                const auto b = model.next(slots, raw ? peek(raw->tail, tail_at) : 0U, w, digit);
                if (result) {
                    const auto byte = static_cast<std::size_t>(tail_at / 8U);
                    const auto shift = 7U - (tail_at % 8U);
                    require(byte < result->tail.size(), Fault::tail_extent);
                    result->tail[byte] = static_cast<std::uint8_t>(result->tail[byte] + (b << shift));
                }
                ++tail_at;
                ++w.tail_decisions;
                high = b;
                new_low = (new_low << 1U) | b;
            }
            last_width = width;
            last_low = new_low;
        }
        last_kind = kind;
    }
    require(w.tag_decisions == 3U * w.repeat + 5U * w.ranked + 7U * w.fresh && w.tail_decisions == tail_at &&
                w.repeat + w.ranked + w.fresh == s.phrases && w.tag_decisions + w.tail_decisions <= 22U * s.phrases,
            Fault::model);
    for (std::size_t j = 0U; j < 8U; ++j)
        require(w.updates[j] == (j < 3U ? w.tag_decisions : j == 3U ? 5U * w.fresh : tail_at), Fault::model);
    if (raw)
        require(tail_at == raw->tail_bits, Fault::tail_extent);
    if (result) {
        result->tail_bits = tail_at;
        result->tail.resize((static_cast<std::size_t>(tail_at) + 7U) / 8U);
    }
}
[[nodiscard]] inline Fault translate(prior::Fault f) {
    switch (f) {
    case prior::Fault::capacity:
        return Fault::capacity;
    case prior::Fault::bits:
        return Fault::read_exact;
    case prior::Fault::suffix:
        return Fault::wire_suffix;
    case prior::Fault::padding:
        return Fault::wire_pad;
    case prior::Fault::model:
        return Fault::model;
    default:
        return Fault::interval;
    }
}
}  // namespace detail
[[nodiscard]] inline std::optional<Encoded> encode(Shape s, Raw v, std::size_t capacity) {
    using namespace detail;
    const auto bounds = admission(s);
    input(s, v);
    const auto cap = (std::min)(capacity, bounds.extent);
    if (cap < 5U)
        return std::nullopt;
    try {
        od::Encoder arithmetic(cap);
        prior::Work prior_work{};
        Work w{};
        {
            auto m = std::make_unique<Packed>();
            traverse(s, &v, nullptr, *m, w, [&](std::uint32_t f, unsigned b) {
                arithmetic.digit(b, f, prior_work, bounds);
                return b;
            });
        }
        w.renorm = prior_work.renorm;
        w.pending_high = (std::max)(prior_work.max_pending, arithmetic.deferred + 1U);
        auto packet = arithmetic.finish(prior_work);
        require(packet.bits == w.renorm + 34U, Fault::interval);
        return Encoded{std::move(packet.payload), packet.bits, w};
    } catch (const od::Full&) {
        return std::nullopt;
    } catch (const prior::Hold& e) {
        throw Hold(translate(e.why()));
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::capacity);
    }
}
[[nodiscard]] inline Decoded decode(Shape s, View bytes, std::uint32_t meaningful) {
    using namespace detail;
    const auto bounds = admission(s);
    packet(bytes, meaningful, bounds);
    try {
        Decoded out{};
        out.tags.resize(s.phrases);
        out.tail.resize((15U * s.phrases + 7U) / 8U);
        require(out.tags.capacity() <= s.phrases && out.tail.capacity() <= (15U * s.phrases + 7U) / 8U,
                Fault::capacity);
        od::Decoder arithmetic(bytes, meaningful, bounds);
        prior::Work prior_work{};
        {
            auto m = std::make_unique<Packed>();
            traverse(s, nullptr, &out, *m, out.work,
                     [&](std::uint32_t f, unsigned) { return arithmetic.digit(f, prior_work, bounds); });
        }
        require(arithmetic.stream.at == meaningful - 2U, Fault::read_exact);
        out.read_bits = arithmetic.stream.at;
        out.work.renorm = prior_work.renorm;
        out.work.pending_high = (std::max)(prior_work.max_pending, arithmetic.deferred + 1U);
        const auto replay =
            ::flitz::research::cr_joint_tail::oracle::encode(s, {out.tags, out.tail, out.tail_bits}, bytes.size());
        require(replay && replay->bits == meaningful && replay->work == out.work &&
                    replay->payload.size() == bytes.size() &&
                    std::equal(replay->payload.begin(), replay->payload.end(), bytes.begin()),
                Fault::canonical);
        return out;
    } catch (const prior::Hold& e) {
        throw Hold(translate(e.why()));
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::capacity);
    }
}
}  // namespace flitz::research::cr_joint_tail::oracle

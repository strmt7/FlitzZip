#pragma once
// Original CR-JT primary dense model and inclusive arithmetic.
#include "cr_jt_types.hpp"
#include "cr_jl_reference.hpp"
#include <algorithm>
#include <memory>
#include <new>
#include <utility>

namespace flitz::research::cr_joint_tail {
namespace primary_detail {
namespace prior = flitz::research::cr_joint_literal;
namespace pd = prior::primary_detail;
inline void need(bool ok, Fault why) {
    if (!ok)
        throw Hold(why);
}
[[nodiscard]] inline unsigned bit(View wire, std::size_t at) {
    return (static_cast<unsigned>(wire[at / 8U]) >> static_cast<unsigned>(7U - at % 8U)) & 1U;
}
inline void set(Bytes& wire, std::size_t at, unsigned value) {
    need(at / 8U < wire.size() && value <= 1U, Fault::model);
    wire[at / 8U] = static_cast<std::uint8_t>(wire[at / 8U] | (value << static_cast<unsigned>(7U - at % 8U)));
}
[[nodiscard]] inline std::size_t run(View wire, std::size_t& at) {
    std::size_t value = 0U;
    for (unsigned shift = 0U; shift < 21U; shift += 7U) {
        need(at < wire.size(), Fault::control);
        const auto v = static_cast<unsigned>(wire[at++]);
        value += static_cast<std::size_t>(v & 127U) << shift;
        if (v < 128U) {
            need(shift == 0U || v != 0U, Fault::control_canonical);
            return value;
        }
    }
    throw Hold(Fault::control);
}
[[nodiscard]] inline std::size_t length(Shape s, std::size_t i) {
    return 4U + static_cast<std::size_t>(s.length[i]) + 256U * static_cast<std::size_t>(s.length[s.phrases + i]);
}
inline void shape(Shape s) {
    need(s.logical >= 5U && s.logical <= kMaxLogical && s.phrases >= 1U && s.phrases <= kMaxPhrases &&
             s.literals >= 1U && 4U * s.phrases <= s.logical && s.literals <= s.logical - 4U * s.phrases,
         Fault::geometry);
    need(s.control.size() >= s.phrases + 1U && s.control.size() <= 3U * (s.phrases + 1U) &&
             s.length.size() == 2U * s.phrases,
         Fault::shape_extent);
    std::size_t at = 0U, total = 0U, literals = 0U;
    for (std::size_t i = 0U; i <= s.phrases; ++i) {
        const auto r = run(s.control, at);
        need(i != 0U || r != 0U, Fault::prefix);
        need(r <= s.logical - total && r <= s.literals - literals, Fault::coverage);
        total += r;
        literals += r;
        if (i != s.phrases) {
            const auto l = length(s, i);
            need(l <= s.logical - total, Fault::coverage);
            total += l;
        }
    }
    need(at == s.control.size(), Fault::control_trailing);
    need(total == s.logical && literals == s.literals, Fault::coverage);
}
inline void raw(Shape s, Raw v) {
    need(v.tags.size() == s.phrases, Fault::tag_extent);
    std::size_t b = 0U;
    for (auto t : v.tags) {
        need(t <= 28U, Fault::tag_range);
        if (t >= 14U)
            b += static_cast<std::size_t>(t - 13U);
    }
    need(v.tail_bits == b && v.tail.size() == (b + 7U) / 8U, Fault::tail_extent);
    for (auto i = b; i < v.tail.size() * 8U; ++i)
        need(bit(v.tail, i) == 0U, Fault::tail_pad);
}
[[nodiscard]] inline std::size_t maxbits(Shape s) {
    return 308U * s.phrases + 34U;
}
inline void wire(Shape s, View p, std::uint32_t k) {
    need(k >= 34U && k <= maxbits(s) && p.size() == (static_cast<std::size_t>(k) + 7U) / 8U, Fault::wire_extent);
    for (std::size_t i = k - 32U; i < k; ++i)
        need(bit(p, i) == 0U, Fault::wire_suffix);
    for (std::size_t i = k; i < p.size() * 8U; ++i)
        need(bit(p, i) == 0U, Fault::wire_pad);
}
struct Slots {
    std::array<std::size_t, 4U> index{};
    std::size_t bank{}, count{};
};
struct Model {
    std::array<pd::Pair, kPairs> pairs{};
    [[nodiscard]] std::uint32_t probability(Slots s, Work& w) const {
        std::uint64_t total = 0U, weight = 0U;
        for (std::size_t j = 0U; j < s.count; ++j) {
            need(s.index[j] < pairs.size() && s.bank + j < 8U, Fault::model);
            const auto& p = pairs[s.index[j]];
            const auto bank = s.bank + j;
            const auto ww =
                (bank == 0U || bank == 4U) ? 8U : (std::min)(bank == 3U || bank == 6U ? 64U : 32U, p.count());
            total += static_cast<std::uint64_t>(ww) * p.frequency();
            weight += ww;
        }
        need(weight != 0U && weight <= 136U, Fault::model);
        const auto f = std::clamp(static_cast<std::uint32_t>(total / weight), 1U, 4095U);
        w.min_f0 = (std::min)(w.min_f0, f);
        w.max_f0 = (std::max)(w.max_f0, f);
        return f;
    }
    void update(Slots s, unsigned b, Work& w) {
        for (std::size_t j = 0U; j < s.count; ++j) {
            pairs[s.index[j]].update(b, w.rescales[s.bank + j]);
            ++w.updates[s.bank + j];
        }
    }
};
static_assert(sizeof(Model) == kModelBytes);
template <class Digit> inline void walk(Shape s, const Raw* src, Decoded* dst, Model& model, Work& w, Digit&& digit) {
    std::size_t at = 0U, tail = 0U;
    std::size_t prior_category = 3U, prior_width = 17U, prior_low = 0U;
    auto vote = [&](Slots slots, unsigned expected, bool is_tail) {
        const auto b = digit(model.probability(slots, w), expected);
        model.update(slots, b, w);
        if (is_tail)
            ++w.tail_decisions;
        else
            ++w.tag_decisions;
        return b;
    };
    for (std::size_t i = 0U; i < s.phrases; ++i) {
        const auto r = run(s.control, at), l = length(s, i);
        const auto rc = r == 0U ? 0U : r < 4U ? 1U : r < 16U ? 2U : 3U;
        const auto lc = l < 8U ? 0U : l < 16U ? 1U : l < 64U ? 2U : 3U;
        const auto sc = 4U * rc + lc;
        const unsigned expected = src ? static_cast<unsigned>(src->tags[i]) : 0U;
        auto tag = [&](std::size_t node, unsigned val, bool width = false) {
            Slots slots{{node, 43U + 43U * prior_category + node, 215U + 43U * sc + node, 0U}, 0U, width ? 4U : 3U};
            if (width)
                slots.index[3] = 903U + 31U * prior_width + node - 12U;
            return vote(slots, val, false);
        };
        const auto first = tag(0U, expected >= 4U ? 1U : 0U);
        const auto second = first != 0U ? tag(1U, expected >= 12U ? 1U : 0U) : 0U;
        const auto category = first == 0U ? 0U : second == 0U ? 1U : 2U;
        const unsigned base = category == 0U ? 0U : category == 1U ? 4U : 12U;
        const unsigned depth = category == 0U ? 2U : category == 1U ? 3U : 5U;
        const std::size_t offset = category == 0U ? 2U : category == 1U ? 5U : 12U;
        unsigned value = 0U, node = 1U;
        for (auto j = depth; j > 0U; --j) {
            const auto b = tag(offset + node - 1U, src ? ((expected - base) >> (j - 1U)) & 1U : 0U, category == 2U);
            node = 2U * node + b;
            value = 2U * value + b;
        }
        const auto t = base + value;
        need(t <= 28U && (!src || t == expected), Fault::width);
        if (dst)
            dst->tags[i] = static_cast<std::uint8_t>(t);
        if (category == 0U)
            ++w.repeat;
        else if (category == 1U)
            ++w.ranked;
        else {
            ++w.fresh;
            const std::size_t width = value, count = width < 2U ? 0U : width - 1U;
            std::size_t higher = 1U, now = 0U;
            for (std::size_t j = 0U; j < count; ++j) {
                const auto k = (width - 2U) * (width - 1U) / 2U + j;
                const auto previous = prior_width == width ? (prior_low >> (count - 1U - j)) & 1U : 2U;
                Slots slots{{1461U + k, 1581U + higher * 120U + k, 1821U + previous * 120U + k,
                             2181U + static_cast<std::size_t>(lc) * 120U + k},
                            4U,
                            4U};
                need(!src || tail < src->tail_bits, Fault::tail_extent);
                const auto b = vote(slots, src ? bit(src->tail, tail) : 0U, true);
                if (dst)
                    set(dst->tail, tail, b);
                ++tail;
                now = 2U * now + b;
                higher = b;
            }
            prior_width = width;
            prior_low = now;
        }
        prior_category = category;
    }
    need(w.tag_decisions == 3U * w.repeat + 5U * w.ranked + 7U * w.fresh && w.tail_decisions == tail &&
             w.tag_decisions + w.tail_decisions <= 22U * s.phrases && w.updates[0] == w.tag_decisions &&
             w.updates[1] == w.tag_decisions && w.updates[2] == w.tag_decisions && w.updates[3] == 5U * w.fresh &&
             w.updates[4] == tail && w.updates[5] == tail && w.updates[6] == tail && w.updates[7] == tail,
         Fault::model);
    if (src)
        need(tail == src->tail_bits, Fault::tail_extent);
    if (dst) {
        dst->tail_bits = static_cast<std::uint32_t>(tail);
        dst->tail.resize((tail + 7U) / 8U);
    }
}
[[nodiscard]] inline Fault old_fault(prior::Fault f) {
    if (f == prior::Fault::capacity)
        return Fault::capacity;
    if (f == prior::Fault::bits)
        return Fault::read_exact;
    if (f == prior::Fault::model)
        return Fault::model;
    if (f == prior::Fault::suffix)
        return Fault::wire_suffix;
    if (f == prior::Fault::padding)
        return Fault::wire_pad;
    return Fault::interval;
}
}  // namespace primary_detail

[[nodiscard]] inline std::optional<Encoded> encode(Shape s, Raw v, std::size_t capacity) {
    using namespace primary_detail;
    shape(s);
    raw(s, v);
    const auto cap = (std::min)(capacity, (maxbits(s) + 7U) / 8U);
    if (cap < 5U)
        return std::nullopt;
    try {
        pd::Writer writer(cap);
        pd::Interval interval{};
        Work w{};
        std::uint32_t pending = 0U;
        {
            auto model = std::make_unique<Model>();
            walk(s, &v, nullptr, *model, w, [&](std::uint32_t f, unsigned b) {
                interval.choose(interval.cut(f), b);
                unsigned steps = 0U;
                for (auto kind = interval.step(); kind != pd::Interval::Step::done; kind = interval.step()) {
                    need(++steps <= 14U && ++w.renorm <= maxbits(s) - 34U, Fault::interval);
                    if (kind == pd::Interval::Step::pending) {
                        ++pending;
                        w.pending_high = (std::max)(w.pending_high, pending);
                    } else
                        writer.follow(kind == pd::Interval::Step::one ? 1U : 0U, pending);
                    interval.normalize(kind);
                }
                need(interval.span() >= pd::quarter, Fault::interval);
                return b;
            });
        }
        need(pending <= w.renorm && writer.position == w.renorm - pending, Fault::interval);
        ++pending;
        w.pending_high = (std::max)(w.pending_high, pending);
        writer.follow(interval.lo < pd::quarter ? 0U : 1U, pending);
        for (unsigned j = 0U; j < 32U; ++j)
            writer.put(0U);
        need(writer.position == w.renorm + 34U, Fault::interval);
        const auto bits = static_cast<std::uint32_t>(writer.position);
        return Encoded{writer.finish(), bits, w};
    } catch (const pd::Capacity&) {
        return std::nullopt;
    } catch (const prior::Hold& e) {
        throw Hold(old_fault(e.why()));
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::capacity);
    }
}
[[nodiscard]] inline Decoded decode(Shape s, View packet, std::uint32_t meaningful) {
    using namespace primary_detail;
    shape(s);
    wire(s, packet, meaningful);
    try {
        Decoded out{};
        out.tags.resize(s.phrases);
        out.tail.resize((15U * s.phrases + 7U) / 8U);
        need(out.tags.capacity() <= s.phrases && out.tail.capacity() <= (15U * s.phrases + 7U) / 8U, Fault::capacity);
        pd::Reader reader(packet, meaningful, {s.phrases, maxbits(s), (maxbits(s) + 7U) / 8U});
        pd::Interval interval{};
        std::uint64_t value = 0U;
        std::uint32_t pending = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            value = 2U * value + reader.get();
        {
            auto model = std::make_unique<Model>();
            walk(s, nullptr, &out, *model, out.work, [&](std::uint32_t f, unsigned) {
                need(value >= interval.lo && value <= interval.hi, Fault::interval);
                const auto cut = interval.cut(f);
                const unsigned b = value > cut ? 1U : 0U;
                interval.choose(cut, b);
                unsigned steps = 0U;
                for (auto kind = interval.step(); kind != pd::Interval::Step::done; kind = interval.step()) {
                    need(++steps <= 14U && ++out.work.renorm <= maxbits(s) - 34U, Fault::interval);
                    if (kind == pd::Interval::Step::pending) {
                        ++pending;
                        out.work.pending_high = (std::max)(out.work.pending_high, pending);
                    } else
                        pending = 0U;
                    const auto bias = pd::Interval::offset(kind);
                    need(value >= bias && value - bias < pd::half, Fault::interval);
                    value = 2U * (value - bias) + reader.get();
                    interval.normalize(kind);
                    need(value >= interval.lo && value <= interval.hi, Fault::interval);
                }
                need(interval.span() >= pd::quarter, Fault::interval);
                return b;
            });
        }
        need(reader.position == meaningful - 2U, Fault::read_exact);
        out.read_bits = reader.position;
        out.work.pending_high = (std::max)(out.work.pending_high, pending + 1U);
        const auto replay = encode(s, {out.tags, out.tail, out.tail_bits}, packet.size());
        need(replay.has_value() && replay->bits == meaningful && replay->work == out.work &&
                 replay->payload.size() == packet.size() &&
                 std::equal(replay->payload.begin(), replay->payload.end(), packet.begin()),
             Fault::canonical);
        return out;
    } catch (const prior::Hold& e) {
        throw Hold(old_fault(e.why()));
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::capacity);
    }
}
}  // namespace flitz::research::cr_joint_tail

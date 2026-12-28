// Original CR-JR causal bounded schedule residual research; separate wire.
// Retains the exact old immutable Plan and canonical control/length rows.
#pragma once

#include "cr_joint_schedule_reference.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_residual {
namespace js = flitz::research::cr_joint_schedule;
namespace ac = flitz::research::adaptive_context;
using js::Bytes;
using js::cancel;
using js::Fault;
using js::Geometry;
using js::need;
using js::View;
inline constexpr std::uint32_t max_value = 65536U;
inline constexpr std::size_t max_count = 16383U;
inline constexpr std::uint32_t max_decisions = 1048480U, max_bits = 14678754U;
inline constexpr std::size_t max_payload = 1834845U, model_bytes = 217600U;
inline constexpr std::size_t named_bytes = model_bytes + 128U + 131068U + 49152U + 32766U + max_payload;
static_assert(named_bytes == 2265559U && max_decisions == 32U * (2U * max_count - 1U) &&
              max_bits == 14U * max_decisions + 34U && max_payload == (max_bits + 7U) / 8U);
using Triple = std::array<std::uint32_t, 3U>;
using DoubleTriple = std::array<Triple, 2U>;
struct Work {
    js::Work coding{};
    std::uint32_t coded{}, forced{}, scoreMax{};
    DoubleTriple choices{}, histories{}, scores{};
    bool operator==(const Work&) const = default;
};
struct Encoded {
    Bytes payload;
    std::uint32_t bits{};
    Work work{};
    bool retained{};
};
struct Decoded {
    Bytes control, length;
    Work work{};
};

inline std::uint32_t rank(std::uint32_t x, std::uint32_t p, std::uint32_t upper) {
    need(upper <= max_value && x <= upper && p <= upper, Fault::geometry);
    if (x == p)
        return 0U;
    const auto m = std::min(p, upper - p), d = x < p ? p - x : x - p;
    return d <= m ? (x < p ? 2U * d - 1U : 2U * d) : m + d;
}
inline std::uint32_t unrank(std::uint32_t r, std::uint32_t p, std::uint32_t upper) {
    need(upper <= max_value && r <= upper && p <= upper, Fault::geometry);
    if (!r)
        return p;
    const auto m = std::min(p, upper - p);
    if (r <= 2U * m) {
        const auto d = (r + 1U) / 2U;
        return r % 2U ? p - d : p + d;
    }
    const auto d = r - m;
    return p > upper - p ? p - d : p + d;
}

namespace detail {
inline unsigned width(std::uint32_t v) {
    need(v <= max_value, Fault::geometry);
    return static_cast<unsigned>(std::bit_width(v + 1U)) - 1U;
}
template <class Emit> unsigned pack_rank(std::uint32_t r, std::uint32_t upper, Emit emit) {
    need(upper <= max_value && r <= upper, Fault::geometry);
    const auto w = width(r), limit = width(upper);
    for (unsigned j = 0U; j < limit; ++j) {
        const bool bit = w > j;
        emit(false, 0U, j, bit);
        if (!bit)
            break;
    }
    const auto u = r + 1U;
    for (unsigned j = 0U; j < w; ++j)
        emit(true, w, j, ((u >> (w - 1U - j)) & 1U) != 0U);
    return w;
}
template <class Take> std::pair<std::uint32_t, unsigned> take_rank(std::uint32_t upper, Take take) {
    need(upper <= max_value, Fault::geometry);
    const auto limit = width(upper);
    unsigned w = 0U;
    while (w < limit && take(false, 0U, w))
        ++w;
    std::uint32_t u = 1U;
    for (unsigned j = 0U; j < w; ++j)
        u = 2U * u + static_cast<std::uint32_t>(take(true, w, j));
    need(u - 1U <= upper, Fault::coverage);
    return {u - 1U, w};
}
struct Remaining {
    std::uint32_t literals{}, excess{};
};
inline Remaining geometry(Geometry g) {
    need(g.n > 0U && g.n <= max_value && g.count > 0U && g.count <= max_count && 4U * g.count < g.n &&
             g.literals > 0U && g.literals <= g.n - 4U * g.count,
         Fault::geometry);
    return {static_cast<std::uint32_t>(g.literals), static_cast<std::uint32_t>(g.n - g.literals - 4U * g.count)};
}
inline std::uint32_t decisions_limit(Geometry g) {
    (void)geometry(g);
    return static_cast<std::uint32_t>(32U * (2U * g.count - 1U));
}
inline std::uint32_t bit_limit(Geometry g) {
    return 14U * decisions_limit(g) + 34U;
}
inline std::size_t octets(std::uint32_t bits) noexcept {
    return (bits + 7U) / 8U;
}
inline bool bit_at(View body, std::uint32_t at) {
    need(at / 8U < body.size(), Fault::bits);
    return (std::to_integer<unsigned>(body[at / 8U]) & (128U >> (at % 8U))) != 0U;
}
struct Choice {
    Triple centers{};
    unsigned which{};
};
class Predictor {
  public:
    Choice select(unsigned kind, std::uint32_t a, std::uint32_t b) const {
        need(kind < 2U && a <= b && b <= max_value, Fault::geometry);
        const auto& h = histories_[kind];
        const auto median = h[0] + h[1] + h[2] - std::min({h[0], h[1], h[2]}) - std::max({h[0], h[1], h[2]});
        Choice out{{std::clamp(0U, a, b) - a, std::clamp(h[0], a, b) - a, std::clamp(median, a, b) - a}, 0U};
        for (unsigned j = 1U; j < 3U; ++j)
            if (scores_[kind][j] < scores_[kind][out.which])
                out.which = j;
        return out;
    }
    void observe(unsigned kind, std::uint32_t a, std::uint32_t b, std::uint32_t v, const Choice& c, Work& w) {
        need(kind < 2U && a <= v && v <= b && c.which < 3U, Fault::geometry);
        const auto upper = b - a, x = v - a;
        for (std::size_t j = 0U; j < 3U; ++j) {
            auto& score = scores_[kind][j];
            const auto loss = 1U + 2U * width(rank(x, c.centers[j], upper));
            score = score - (score >> 4U) + loss;
            need(score <= 528U, Fault::model);
            w.scoreMax = std::max(w.scoreMax, score);
        }
        auto& h = histories_[kind];
        h[2] = h[1];
        h[1] = h[0];
        h[0] = v;
        ++w.choices[kind][c.which];
    }
    void finish(Work& w) const {
        w.histories = histories_;
        w.scores = scores_;
    }

  private:
    DoubleTriple histories_{}, scores_{};
};
static_assert(sizeof(Predictor) <= 48U);
inline void decision(Work& w, bool tail, std::uint32_t f, Geometry g) {
    auto& x = w.coding;
    need(x.decisions < decisions_limit(g) && f >= 1U && f <= 255U, Fault::arithmetic);
    ++x.decisions;
    ++(tail ? x.tail : x.width);
    x.minF0 = std::min(x.minF0, f);
    x.maxF0 = std::max(x.maxF0, f);
}
inline std::uint32_t renorm(const Work& w) noexcept {
    return js::detail::renorm_sum(w.coding);
}
inline void finish(Geometry g, const Work& w, std::uint32_t bits) {
    auto sum = [](const Triple& x) { return x[0] + x[1] + x[2]; };
    const auto& x = w.coding;
    need(x.integers == 2U * g.count + 1U && w.coded + w.forced == x.integers && w.coded <= 2U * g.count - 1U &&
             x.decisions <= 32U * w.coded && x.decisions == x.width + x.tail && renorm(w) <= 14U * x.decisions &&
             bits == renorm(w) + 34U && bits <= bit_limit(g) && sum(w.choices[0]) == g.count + 1U &&
             sum(w.choices[1]) == g.count && w.scoreMax <= 528U,
         Fault::arithmetic);
}
template <class Visit> void walk(Geometry g, View ctrl, View lengths, Visit visit, const std::atomic_bool* stop) {
    auto remain = geometry(g);
    std::size_t runs = 0U, qs = 0U;
    js::detail::walk(
        g, ctrl, lengths,
        [&](unsigned kind, std::uint32_t value) {
            auto& left = kind == 0U ? remain.literals : remain.excess;
            const auto lower = kind == 0U ? (runs == 0U        ? 1U
                                             : runs == g.count ? left
                                                               : 0U)
                                          : (qs + 1U == g.count ? left : 0U);
            need(lower <= value && value <= left, Fault::coverage);
            visit(kind, lower, left, value);
            left -= value;
            if (kind == 0U)
                ++runs;
            else
                ++qs;
        },
        stop);
    need(runs == g.count + 1U && qs == g.count && remain.literals == 0U && remain.excess == 0U, Fault::coverage);
}
class Writer {
  public:
    Writer(std::size_t cap, std::uint32_t limit) : cap_(cap), limit_(limit) {
        need(cap_ <= max_payload, Fault::budget);
        body_.reserve(cap_);
        need(body_.capacity() <= cap_, Fault::budget);
    }
    void write(bool bit) {
        need(bits_ < limit_, Fault::bits);
        if (kept_) {
            if (bits_ % 8U == 0U) {
                if (body_.size() == cap_) {
                    kept_ = false;
                    Bytes{}.swap(body_);
                } else
                    body_.push_back(std::byte{0U});
            }
            if (kept_ && bit)
                body_.back() |= static_cast<std::byte>(128U >> (bits_ % 8U));
        }
        ++bits_;
    }
    void emit(bool bit, std::uint32_t& pending) {
        write(bit);
        while (pending) {
            write(!bit);
            --pending;
        }
    }
    std::uint32_t bits() const noexcept {
        return bits_;
    }
    Encoded release(Work work) && {
        need(kept_ ? body_.size() == octets(bits_) : body_.empty(), Fault::bits);
        return {std::move(body_), bits_, work, kept_};
    }

  private:
    std::size_t cap_{};
    std::uint32_t limit_{}, bits_{};
    Bytes body_;
    bool kept_{true};
};
class Compare {
  public:
    Compare(View body, std::uint32_t bits) : body_(body), limit_(bits) {}
    void write(bool bit) {
        need(at_ < limit_ && bit_at(body_, at_) == bit, Fault::canonical);
        ++at_;
    }
    void emit(bool bit, std::uint32_t& pending) {
        write(bit);
        while (pending) {
            write(!bit);
            --pending;
        }
    }
    std::uint32_t bits() const noexcept {
        return at_;
    }
    void done() const {
        need(at_ == limit_, Fault::canonical);
    }

  private:
    View body_;
    std::uint32_t limit_{}, at_{};
};
class Reader {
  public:
    Reader(View body, std::uint32_t bits, Geometry g) : body_(body), bits_(bits) {
        need(bits_ >= 34U && bits_ <= bit_limit(g) && body_.size() == octets(bits_) && body_.size() <= max_payload,
             Fault::bits);
        for (std::uint32_t i = bits_ - 32U; i < static_cast<std::uint32_t>(8U * body_.size()); ++i)
            need(!bit_at(body_, i), Fault::bits);
    }
    bool read() {
        need(at_ < bits_, Fault::bits);
        return bit_at(body_, at_++);
    }
    void done() {
        need(at_ == bits_ - 2U && !read() && !read() && at_ == bits_, Fault::bits);
    }

  private:
    View body_;
    std::uint32_t bits_{}, at_{};
};
template <class Sink> Work encode_into(Geometry g, View ctrl, View lengths, Sink& sink, const std::atomic_bool* stop) {
    cancel(stop);
    walk(g, ctrl, lengths, [](unsigned, std::uint32_t, std::uint32_t, std::uint32_t) {}, stop);
    auto model = std::make_unique<js::detail::Model>();
    Predictor predictor{};
    ac::detail::Interval interval{};
    Work work{};
    std::uint32_t pending = 0U;
    walk(
        g, ctrl, lengths,
        [&](unsigned kind, std::uint32_t a, std::uint32_t b, std::uint32_t value) {
            const auto c = predictor.select(kind, a, b);
            const auto upper = b - a;
            const auto r = rank(value - a, c.centers[c.which], upper);
            if (upper)
                ++work.coded;
            else
                ++work.forced;
            auto emit = [&](bool tail, unsigned w, unsigned j, bool bit) {
                const auto idx = model->index(kind, tail, w, j);
                const auto f = model->frequency(idx);
                decision(work, tail, f, g);
                interval.select(interval.cut(16U * f), bit);
                unsigned count = 0U;
                using Step = ac::detail::Interval::Step;
                for (auto k = interval.step(); k != Step::done; k = interval.step()) {
                    need(count++ < 14U, Fault::arithmetic);
                    ++work.coding.renorm[js::detail::renorm_index(k)];
                    if (k == Step::pending) {
                        ++pending;
                        work.coding.pendingHigh = std::max(work.coding.pendingHigh, pending);
                    } else
                        sink.emit(k == Step::one, pending);
                    interval.double_interval(k);
                }
                need(interval.span() >= ac::kQuarter, Fault::arithmetic);
                model->observe(idx, bit, work.coding);
            };
            const auto w = pack_rank(r, upper, emit);
            model->finish(kind, w, work.coding);
            predictor.observe(kind, a, b, value, c, work);
        },
        stop);
    need(pending <= renorm(work) && sink.bits() == renorm(work) - pending, Fault::arithmetic);
    ++pending;
    work.coding.pendingHigh = std::max(work.coding.pendingHigh, pending);
    sink.emit(interval.low >= ac::kQuarter, pending);
    for (unsigned j = 0U; j < 32U; ++j)
        sink.write(false);
    predictor.finish(work);
    finish(g, work, sink.bits());
    cancel(stop);
    return work;
}
}  // namespace detail

inline Encoded encode(Geometry g, View ctrl, View lengths, std::size_t cap, std::size_t budget,
                      const std::atomic_bool* stop = nullptr) {
    (void)detail::geometry(g);
    need(budget >= named_bytes && cap <= max_payload, Fault::budget);
    cancel(stop);
    detail::walk(g, ctrl, lengths, [](unsigned, std::uint32_t, std::uint32_t, std::uint32_t) {}, stop);
    detail::Writer writer(cap, detail::bit_limit(g));
    const auto work = detail::encode_into(g, ctrl, lengths, writer, stop);
    return std::move(writer).release(work);
}
inline Decoded decode(Geometry g, View body, std::uint32_t meaningful, std::size_t budget,
                      const std::atomic_bool* stop = nullptr) {
    auto remain = detail::geometry(g);
    need(budget >= named_bytes, Fault::budget);
    cancel(stop);
    detail::Reader reader(body, meaningful, g);
    Decoded out{};
    const auto ceiling = 3U * (g.count + 1U);
    out.control.reserve(ceiling);
    out.length.resize(2U * g.count);
    need(out.control.capacity() <= ceiling && out.length.capacity() <= 2U * g.count, Fault::budget);
    {
        auto model = std::make_unique<js::detail::Model>();
        detail::Predictor predictor{};
        ac::detail::Interval interval{};
        std::uint32_t code = 0U, pending = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            code = 2U * code + static_cast<std::uint32_t>(reader.read());
        auto scalar = [&](unsigned kind, std::uint32_t a, std::uint32_t b) {
            cancel(stop);
            need(a <= b, Fault::coverage);
            const auto c = predictor.select(kind, a, b);
            const auto upper = b - a;
            if (upper)
                ++out.work.coded;
            else
                ++out.work.forced;
            auto take = [&](bool tail, unsigned w, unsigned j) {
                const auto idx = model->index(kind, tail, w, j);
                const auto f = model->frequency(idx);
                detail::decision(out.work, tail, f, g);
                need(code >= interval.low && code <= interval.high, Fault::arithmetic);
                const auto split = interval.cut(16U * f);
                const bool bit = code > split;
                interval.select(split, bit);
                unsigned local = 0U;
                using Step = ac::detail::Interval::Step;
                for (auto k = interval.step(); k != Step::done; k = interval.step()) {
                    need(local++ < 14U, Fault::arithmetic);
                    ++out.work.coding.renorm[js::detail::renorm_index(k)];
                    if (k == Step::pending) {
                        ++pending;
                        out.work.coding.pendingHigh = std::max(out.work.coding.pendingHigh, pending);
                    } else
                        pending = 0U;
                    const auto bias = ac::detail::Interval::offset(k);
                    need(code >= bias && code - bias < ac::kHalf, Fault::arithmetic);
                    code = 2U * (code - bias) + static_cast<std::uint32_t>(reader.read());
                    interval.double_interval(k);
                    need(code >= interval.low && code <= interval.high, Fault::arithmetic);
                }
                need(interval.span() >= ac::kQuarter, Fault::arithmetic);
                model->observe(idx, bit, out.work.coding);
                return bit;
            };
            const auto [r, w] = detail::take_rank(upper, take);
            const auto v = a + unrank(r, c.centers[c.which], upper);
            need(v >= a && v <= b, Fault::coverage);
            model->finish(kind, w, out.work.coding);
            predictor.observe(kind, a, b, v, c, out.work);
            return v;
        };
        std::size_t used = 0U;
        for (std::size_t i = 0U; i < g.count; ++i) {
            const auto r = scalar(0U, i == 0U ? 1U : 0U, remain.literals);
            remain.literals -= r;
            need(r <= g.n - used, Fault::coverage);
            used += r;
            js::detail::push_run(out.control, r, ceiling);
            const auto q = scalar(1U, i + 1U == g.count ? remain.excess : 0U, remain.excess);
            remain.excess -= q;
            need(used > 0U && g.n - used >= 4U && q <= g.n - used - 4U && q <= 65535U, Fault::coverage);
            used += 4U + q;
            out.length[i] = static_cast<std::byte>(q & 255U);
            out.length[g.count + i] = static_cast<std::byte>(q >> 8U);
        }
        const auto tail = scalar(0U, remain.literals, remain.literals);
        remain.literals -= tail;
        need(tail <= g.n - used, Fault::coverage);
        used += tail;
        js::detail::push_run(out.control, tail, ceiling);
        need(used == g.n && !remain.literals && !remain.excess, Fault::coverage);
        reader.done();
        ++pending;
        out.work.coding.pendingHigh = std::max(out.work.coding.pendingHigh, pending);
        predictor.finish(out.work);
        detail::finish(g, out.work, meaningful);
    }  // First model retired before streaming canonical comparison; no second payload.
    detail::Compare exact(body, meaningful);
    const auto repeat = detail::encode_into(g, out.control, out.length, exact, stop);
    exact.done();
    need(repeat == out.work, Fault::canonical);
    cancel(stop);
    return out;
}
}  // namespace flitz::research::cr_joint_residual

// Independent CR-JR oracle: disjoint old nested banks, half-open arithmetic,
// alternate rank inverse and causal state; canonical comparison streaming.
#pragma once

#include "cr_joint_residual_reference.hpp"
#include "cr_joint_schedule_oracle.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_residual::oracle {
namespace jr = flitz::research::cr_joint_residual;
namespace sj = flitz::research::cr_joint_schedule::oracle::independent;
using jr::Bytes;
using jr::Decoded;
using jr::DoubleTriple;
using jr::Encoded;
using jr::Fault;
using jr::Geometry;
using jr::need;
using jr::Triple;
using jr::View;
using jr::Work;
inline std::uint32_t rank(std::uint32_t x, std::uint32_t p, std::uint32_t upper) {
    need(upper <= 65536U && x <= upper && p <= upper, Fault::geometry);
    if (x < p) {
        const auto d = p - x;
        return d + std::min(d - 1U, upper - p);
    }
    if (x > p) {
        const auto d = x - p;
        return d + std::min(d, p);
    }
    return 0U;
}
inline std::uint32_t unrank(std::uint32_t r, std::uint32_t p, std::uint32_t upper) {
    need(upper <= 65536U && r <= upper && p <= upper, Fault::geometry);
    if (!r)
        return p;
    std::uint32_t lo = 1U, hi = std::max(p, upper - p);
    while (lo < hi) {
        const auto d = lo + (hi - lo) / 2U;
        if (std::min(p, d) + std::min(upper - p, d) >= r)
            hi = d;
        else
            lo = d + 1U;
    }
    const auto prior = std::min(p, lo - 1U) + std::min(upper - p, lo - 1U), slot = r - prior;
    if (lo <= p && slot == 1U)
        return p - lo;
    need(lo <= upper - p && slot == (lo <= p ? 2U : 1U), Fault::geometry);
    return p + lo;
}
namespace independent {
inline unsigned width(std::uint32_t rank) {
    need(rank <= 65536U, Fault::geometry);
    unsigned result = 0U;
    for (std::uint32_t bit = 2U; bit <= rank + 1U; bit *= 2U)
        ++result;
    return result;
}
template <class Emit> unsigned pack(std::uint32_t value, std::uint32_t upper, Emit emit) {
    need(value <= upper && upper <= 65536U, Fault::geometry);
    const auto w = width(value), limit = width(upper);
    for (unsigned j = 0U; j < w; ++j)
        emit(false, 0U, j, true);
    if (w < limit)
        emit(false, 0U, w, false);
    std::uint32_t power = 1U << w, tail = value + 1U - power;
    for (unsigned j = 0U; j < w; ++j) {
        power /= 2U;
        const bool bit = tail >= power;
        if (bit)
            tail -= power;
        emit(true, w, j, bit);
    }
    need(!tail, Fault::geometry);
    return w;
}
template <class Get> std::pair<std::uint32_t, unsigned> take(std::uint32_t upper, Get get) {
    need(upper <= 65536U, Fault::geometry);
    unsigned w = 0U;
    const auto limit = width(upper);
    for (unsigned j = 0U; j < limit; ++j) {
        if (!get(false, 0U, j))
            break;
        ++w;
    }
    std::uint32_t value = 1U << w;
    for (unsigned j = 0U; j < w; ++j)
        if (get(true, w, j))
            value += 1U << (w - 1U - j);
    need(value - 1U <= upper, Fault::coverage);
    return {value - 1U, w};
}
struct Budget {
    std::uint32_t run{}, extra{};
};
inline Budget geometry(Geometry g) {
    need(g.n <= 65536U && g.count >= 1U && g.count <= 16383U && g.n > 4U * g.count && g.literals >= 1U &&
             g.literals <= g.n - 4U * g.count,
         Fault::geometry);
    return {static_cast<std::uint32_t>(g.literals), static_cast<std::uint32_t>(g.n - 4U * g.count - g.literals)};
}
inline std::uint32_t decisions_limit(Geometry g) {
    (void)geometry(g);
    return static_cast<std::uint32_t>(64U * g.count - 32U);
}
inline std::uint32_t bit_limit(Geometry g) {
    return 34U + 14U * decisions_limit(g);
}
inline std::size_t extent(std::uint32_t bits) noexcept {
    return (bits + 7U) / 8U;
}
inline bool bit_at(View body, std::uint32_t position) {
    need(position / 8U < body.size(), Fault::bits);
    return (sj::u8(body[position / 8U]) / (128U >> (position % 8U))) % 2U != 0U;
}
struct Choice {
    Triple centers{};
    std::size_t best{};
};
struct Predictor {
    struct Bank {
        Triple known{}, score{};
    };
    std::array<Bank, 2U> lanes{};
    Choice select(unsigned kind, std::uint32_t lower, std::uint32_t upper) const {
        need(kind <= 1U && lower <= upper && upper <= 65536U, Fault::geometry);
        const auto& b = lanes[kind];
        auto sorted = b.known;
        std::sort(sorted.begin(), sorted.end());
        auto clip = [&](std::uint32_t value) {
            return value < lower ? 0U : value > upper ? upper - lower : value - lower;
        };
        const auto i = std::min_element(b.score.begin(), b.score.end()) - b.score.begin();
        need(i >= 0 && i < 3, Fault::model);
        return {{clip(0U), clip(b.known[0]), clip(sorted[1])}, static_cast<std::size_t>(i)};
    }
    void observe(unsigned kind, std::uint32_t a, std::uint32_t b, std::uint32_t actual, const Choice& c, Work& w) {
        need(kind <= 1U && a <= actual && actual <= b && c.best < 3U, Fault::geometry);
        auto& row = lanes[kind];
        for (std::size_t i = 0U; i < row.score.size(); ++i) {
            const auto code = oracle::rank(actual - a, c.centers[i], b - a), loss = 1U + 2U * width(code);
            const auto previous = row.score[i];
            row.score[i] = previous - previous / 16U + loss;
            need(row.score[i] <= 528U, Fault::model);
            if (row.score[i] > w.scoreMax)
                w.scoreMax = row.score[i];
        }
        row.known = {actual, row.known[0], row.known[1]};
        ++w.choices[kind][c.best];
    }
    void complete(Work& w) const {
        for (std::size_t i = 0U; i < lanes.size(); ++i) {
            w.histories[i] = lanes[i].known;
            w.scores[i] = lanes[i].score;
        }
    }
};
static_assert(sizeof(Predictor) <= 48U);
inline void decision(Work& w, bool tail, std::uint32_t f, Geometry g) {
    auto& p = w.coding;
    need(p.decisions < decisions_limit(g) && f >= 1U && f <= 255U, Fault::arithmetic);
    ++p.decisions;
    if (tail)
        ++p.tail;
    else
        ++p.width;
    if (f < p.minF0)
        p.minF0 = f;
    if (f > p.maxF0)
        p.maxF0 = f;
}
inline std::uint32_t steps(const Work& w) noexcept {
    return sj::steps(w.coding);
}
inline void finish(Geometry g, const Work& w, std::uint32_t bits) {
    auto sum = [](const Triple& a) {
        std::uint32_t s = 0U;
        for (auto v : a)
            s += v;
        return s;
    };
    const auto& p = w.coding;
    need(p.integers == 2U * g.count + 1U && p.integers == w.coded + w.forced && w.coded <= 2U * g.count - 1U &&
             p.decisions <= 32U * w.coded && p.decisions == p.width + p.tail && steps(w) <= 14U * p.decisions &&
             bits == steps(w) + 34U && bits <= bit_limit(g) && sum(w.choices[0]) == g.count + 1U &&
             sum(w.choices[1]) == g.count && w.scoreMax <= 528U,
         Fault::arithmetic);
}
template <class Visit> void schedule(Geometry g, View ctrl, View lengths, Visit visit, const std::atomic_bool* c) {
    auto left = geometry(g);
    std::size_t rcount = 0U, qcount = 0U;
    sj::read_schedule(
        g, ctrl, lengths,
        [&](unsigned kind, std::uint32_t v) {
            if (kind == 0U) {
                auto low = rcount == 0U ? 1U : 0U;
                if (rcount == g.count)
                    low = left.run;
                need(v >= low && v <= left.run, Fault::coverage);
                visit(kind, low, left.run, v);
                left.run -= v;
                ++rcount;
            } else {
                const auto low = qcount == g.count - 1U ? left.extra : 0U;
                need(v >= low && v <= left.extra, Fault::coverage);
                visit(kind, low, left.extra, v);
                left.extra -= v;
                ++qcount;
            }
        },
        c);
    need(rcount == g.count + 1U && qcount == g.count && left.run == 0U && left.extra == 0U, Fault::coverage);
}
class Writer {
  public:
    Writer(std::size_t cap, std::uint32_t limit) : cap_(cap), limit_(limit) {
        need(cap_ <= jr::max_payload, Fault::budget);
        body_.reserve(cap_);
        need(body_.capacity() <= cap_, Fault::budget);
    }
    void bit(bool value) {
        need(at_ < limit_, Fault::bits);
        if (kept_) {
            if (at_ % 8U == 0U) {
                if (body_.size() >= cap_) {
                    kept_ = false;
                    Bytes retired;
                    retired.swap(body_);
                } else
                    body_.push_back(std::byte{0U});
            }
            if (kept_ && value)
                body_[at_ / 8U] |= static_cast<std::byte>(128U >> (at_ % 8U));
        }
        ++at_;
    }
    void flush(unsigned value, std::uint32_t& queued) {
        need(value <= 1U, Fault::arithmetic);
        bit(value != 0U);
        for (std::uint32_t i = 0U; i < queued; ++i)
            bit(value == 0U);
        queued = 0U;
    }
    std::uint32_t size() const noexcept {
        return at_;
    }
    Encoded release(Work work) && {
        need(kept_ ? body_.size() == extent(at_) : body_.empty(), Fault::bits);
        return {std::move(body_), at_, work, kept_};
    }

  private:
    std::size_t cap_{};
    std::uint32_t limit_{}, at_{};
    Bytes body_;
    bool kept_{true};
};
class Compare {
  public:
    Compare(View body, std::uint32_t bits) : body_(body), limit_(bits) {}
    void bit(bool value) {
        need(at_ < limit_ && bit_at(body_, at_) == value, Fault::canonical);
        ++at_;
    }
    void flush(unsigned value, std::uint32_t& queued) {
        need(value <= 1U, Fault::arithmetic);
        bit(value != 0U);
        for (std::uint32_t i = 0U; i < queued; ++i)
            bit(value == 0U);
        queued = 0U;
    }
    std::uint32_t size() const noexcept {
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
        need(bits_ >= 34U && bits_ <= bit_limit(g) && body_.size() == extent(bits_) && body_.size() <= jr::max_payload,
             Fault::bits);
        for (std::uint32_t i = bits_ - 32U; i < bits_; ++i)
            need(!bit_at(body_, i), Fault::bits);
        const auto stop = static_cast<std::uint32_t>(8U * body_.size());
        for (std::uint32_t i = bits_; i < stop; ++i)
            need(!bit_at(body_, i), Fault::bits);
    }
    unsigned get() {
        need(next_ < bits_, Fault::bits);
        const auto value = bit_at(body_, next_);
        ++next_;
        return value ? 1U : 0U;
    }
    void done() {
        need(next_ + 2U == bits_, Fault::bits);
        const auto a = get(), b = get();
        need(a == 0U && b == 0U && next_ == bits_, Fault::bits);
    }

  private:
    View body_;
    std::uint32_t bits_{}, next_{};
};
template <class Sink> Work encode_into(Geometry g, View ctrl, View lengths, Sink& out, const std::atomic_bool* c) {
    sj::stop(c);
    schedule(g, ctrl, lengths, [](unsigned, std::uint32_t, std::uint32_t, std::uint32_t) {}, c);
    auto model = std::make_unique<sj::Banks>();
    std::array<unsigned, 2U> prior{8U, 8U};
    Predictor pred{};
    sj::HalfOpen interval{};
    Work w{};
    std::uint32_t queued = 0U;
    schedule(
        g, ctrl, lengths,
        [&](unsigned kind, std::uint32_t a, std::uint32_t b, std::uint32_t v) {
            const auto p = pred.select(kind, a, b);
            const auto upper = b - a, value = oracle::rank(v - a, p.centers[p.best], upper);
            if (upper)
                ++w.coded;
            else
                ++w.forced;
            auto emit = [&](bool tail, unsigned width, unsigned step, bool bit) {
                auto cells = model->select(kind, prior[kind], prior[1U - kind], tail, width, step);
                const auto f = sj::mix(cells);
                decision(w, tail, f, g);
                interval.select(interval.split(f), bit);
                unsigned local = 0U;
                for (auto k = interval.classify(); k >= 0; k = interval.classify()) {
                    need(local++ < 14U, Fault::arithmetic);
                    ++w.coding.renorm[static_cast<std::size_t>(k)];
                    if (k == 2) {
                        ++queued;
                        if (queued > w.coding.pendingHigh)
                            w.coding.pendingHigh = queued;
                    } else
                        out.flush(static_cast<unsigned>(k), queued);
                    interval.double_after(k);
                }
                need(interval.high - interval.low >= sj::HalfOpen::quarter, Fault::arithmetic);
                sj::observe(cells, bit, w.coding);
            };
            const auto q = pack(value, upper, emit);
            prior[kind] = q < 7U ? q : 7U;
            ++w.coding.integers;
            pred.observe(kind, a, b, v, p, w);
        },
        c);
    need(steps(w) >= queued && out.size() == steps(w) - queued, Fault::arithmetic);
    ++queued;
    if (queued > w.coding.pendingHigh)
        w.coding.pendingHigh = queued;
    out.flush(interval.low >= sj::HalfOpen::quarter ? 1U : 0U, queued);
    for (unsigned j = 0U; j < 32U; ++j)
        out.bit(false);
    pred.complete(w);
    finish(g, w, out.size());
    sj::stop(c);
    return w;
}
}  // namespace independent
inline Encoded encode(Geometry g, View ctrl, View lengths, std::size_t cap, std::size_t budget,
                      const std::atomic_bool* c = nullptr) {
    (void)independent::geometry(g);
    need(budget >= jr::named_bytes && cap <= jr::max_payload, Fault::budget);
    sj::stop(c);
    independent::schedule(g, ctrl, lengths, [](unsigned, std::uint32_t, std::uint32_t, std::uint32_t) {}, c);
    independent::Writer out(cap, independent::bit_limit(g));
    const auto w = independent::encode_into(g, ctrl, lengths, out, c);
    return std::move(out).release(w);
}
inline Decoded decode(Geometry g, View body, std::uint32_t bits, std::size_t budget,
                      const std::atomic_bool* c = nullptr) {
    auto remaining = independent::geometry(g);
    need(budget >= jr::named_bytes, Fault::budget);
    sj::stop(c);
    independent::Reader in(body, bits, g);
    Decoded out{};
    const auto cap = 3U * (g.count + 1U);
    out.control.reserve(cap);
    out.length.resize(g.count * 2U);
    need(out.control.capacity() <= cap && out.length.capacity() <= g.count * 2U, Fault::budget);
    {
        auto model = std::make_unique<sj::Banks>();
        std::array<unsigned, 2U> prior{8U, 8U};
        independent::Predictor pred{};
        sj::HalfOpen interval{};
        std::uint64_t code = 0U;
        std::uint32_t queued = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            code = 2U * code + in.get();
        auto scalar = [&](unsigned kind, std::uint32_t a, std::uint32_t b) {
            sj::stop(c);
            need(a <= b, Fault::coverage);
            const auto select = pred.select(kind, a, b);
            const auto upper = b - a;
            if (upper)
                ++out.work.coded;
            else
                ++out.work.forced;
            auto get = [&](bool tail, unsigned width, unsigned step) {
                auto cells = model->select(kind, prior[kind], prior[1U - kind], tail, width, step);
                const auto f = sj::mix(cells);
                independent::decision(out.work, tail, f, g);
                need(interval.low <= code && code < interval.high, Fault::arithmetic);
                const auto mid = interval.split(f);
                const bool bit = code >= mid;
                interval.select(mid, bit);
                unsigned local = 0U;
                for (auto k = interval.classify(); k >= 0; k = interval.classify()) {
                    need(local++ < 14U, Fault::arithmetic);
                    ++out.work.coding.renorm[static_cast<std::size_t>(k)];
                    if (k == 2) {
                        ++queued;
                        if (queued > out.work.coding.pendingHigh)
                            out.work.coding.pendingHigh = queued;
                    } else
                        queued = 0U;
                    const auto bias = interval.bias(k);
                    need(code >= bias && code - bias < sj::HalfOpen::half, Fault::arithmetic);
                    code = 2U * (code - bias) + in.get();
                    interval.double_after(k);
                    need(interval.low <= code && code < interval.high, Fault::arithmetic);
                }
                need(interval.high - interval.low >= sj::HalfOpen::quarter, Fault::arithmetic);
                sj::observe(cells, bit, out.work.coding);
                return bit;
            };
            const auto [r, w] = independent::take(upper, get);
            const auto value = a + oracle::unrank(r, select.centers[select.best], upper);
            need(value >= a && value <= b, Fault::coverage);
            prior[kind] = w < 7U ? w : 7U;
            ++out.work.coding.integers;
            pred.observe(kind, a, b, value, select, out.work);
            return value;
        };
        std::size_t used = 0U;
        for (std::size_t i = 0U; i < g.count; ++i) {
            const auto run = scalar(0U, i ? 0U : 1U, remaining.run);
            remaining.run -= run;
            need(run <= g.n - used, Fault::coverage);
            used += run;
            sj::append(out.control, run, cap);
            const auto q = scalar(1U, i == g.count - 1U ? remaining.extra : 0U, remaining.extra);
            remaining.extra -= q;
            need(used > 0U && g.n - used >= 4U && q <= g.n - used - 4U && q <= 65535U, Fault::coverage);
            used += q + 4U;
            out.length[i] = static_cast<std::byte>(q % 256U);
            out.length[i + g.count] = static_cast<std::byte>(q / 256U);
        }
        const auto run = scalar(0U, remaining.run, remaining.run);
        remaining.run -= run;
        need(run <= g.n - used, Fault::coverage);
        used += run;
        sj::append(out.control, run, cap);
        need(used == g.n && !remaining.run && !remaining.extra, Fault::coverage);
        in.done();
        ++queued;
        if (queued > out.work.coding.pendingHigh)
            out.work.coding.pendingHigh = queued;
        pred.complete(out.work);
        independent::finish(g, out.work, bits);
    }  // Independent model retired before streaming exact cold replay.
    independent::Compare exact(body, bits);
    const auto repeat = independent::encode_into(g, out.control, out.length, exact, c);
    exact.done();
    need(repeat == out.work, Fault::canonical);
    sj::stop(c);
    return out;
}
}  // namespace flitz::research::cr_joint_residual::oracle

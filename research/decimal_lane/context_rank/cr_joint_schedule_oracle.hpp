// Independent CR-JS cold oracle: nested disjoint banks and half-open interval.
#pragma once
#include "cr_joint_schedule_reference.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_schedule::oracle {
namespace js = flitz::research::cr_joint_schedule;
using js::Bytes;
using js::Decoded;
using js::Encoded;
using js::Fault;
using js::Geometry;
using js::need;
using js::View;
using js::Work;

namespace independent {
inline void validate_geometry(Geometry x) {
    need(x.n > 0U && x.n <= 65536U && x.count > 0U && x.count <= x.n / 4U && x.literals > 0U &&
             x.literals <= x.n - 4U * x.count,
         Fault::geometry);
}
inline std::uint32_t decisions_limit(Geometry g) {
    validate_geometry(g);
    return static_cast<std::uint32_t>(2U * (g.n - 4U * g.count) + 2U * g.count + 1U);
}
inline std::uint32_t bit_limit(Geometry g) {
    return static_cast<std::uint32_t>(28U * g.n + 48U);
}
inline void stop(const std::atomic_bool* c) {
    need(c == nullptr || !c->load(std::memory_order_relaxed), Fault::cancelled);
}
inline std::uint32_t u8(std::byte x) noexcept {
    return std::to_integer<std::uint32_t>(x);
}
template <class Visit> void read_schedule(Geometry g, View ctrl, View lengths, Visit visit, const std::atomic_bool* c) {
    validate_geometry(g);
    need(ctrl.size() >= g.count + 1U && ctrl.size() <= 3U * (g.count + 1U) && lengths.size() == g.count * 2U,
         Fault::geometry);
    std::size_t out = 0U, lits = 0U, cursor = 0U;
    for (std::size_t pair = 0U; pair <= g.count; ++pair) {
        stop(c);
        std::uint32_t v = 0U, mult = 1U;
        unsigned digits = 0U;
        for (;;) {
            need(cursor < ctrl.size() && digits < 3U, Fault::control);
            const auto code = u8(ctrl[cursor++]);
            v += (code % 128U) * mult;
            ++digits;
            if (code < 128U)
                break;
            mult *= 128U;
        }
        need(v <= 65536U && (digits == 1U || (digits == 2U ? v >= 128U : v >= 16384U)), Fault::control);
        need(v <= g.n - out && v <= g.literals - lits, Fault::coverage);
        out += v;
        lits += v;
        visit(0U, v);
        if (pair == g.count)
            break;
        const auto q = u8(lengths[pair]) + u8(lengths[pair + g.count]) * 256U;
        need(out > 0U && g.n - out >= 4U && q <= g.n - out - 4U, Fault::coverage);
        out += q + 4U;
        visit(1U, q);
    }
    need(out == g.n && lits == g.literals && cursor == ctrl.size(), Fault::coverage);
}
struct Cell {
    std::uint16_t z = 1U, o = 1U;
    std::uint32_t total() const noexcept {
        return static_cast<std::uint32_t>(z) + static_cast<std::uint32_t>(o);
    }
    std::uint32_t ratio() const {
        need(z > 0U && o > 0U && total() <= 1023U, Fault::model);
        auto p = static_cast<std::uint32_t>(z) * 256U / total();
        if (p < 1U)
            p = 1U;
        if (p > 255U)
            p = 255U;
        return p;
    }
    void record(bool bit, std::uint32_t& wraps) {
        if (bit)
            ++o;
        else
            ++z;
        if (total() == 1024U) {
            z = static_cast<std::uint16_t>(z / 2U + z % 2U);
            o = static_cast<std::uint16_t>(o / 2U + o % 2U);
            ++wraps;
        }
        need(z != 0U && o != 0U && total() <= 1023U, Fault::model);
    }
};
static_assert(sizeof(Cell) == 4U);
using Width = std::array<Cell, 16U>;
using Tail = std::array<Width, 16U>;
template <class Steps> using Global = std::array<Steps, 2U>;
template <class Steps> using One = std::array<std::array<Steps, 9U>, 2U>;
template <class Steps> using Both = std::array<std::array<std::array<Steps, 9U>, 9U>, 2U>;
struct Banks {
    Global<Width> width_global{};
    One<Width> width_same{}, width_cross{};
    Both<Width> width_joint{};
    Global<Tail> tail_global{};
    One<Tail> tail_same{}, tail_cross{};
    Both<Tail> tail_joint{};
    std::array<Cell*, 4U> select(unsigned kind, unsigned same, unsigned cross, bool tail, unsigned w, unsigned j) {
        need(kind <= 1U && same <= 8U && cross <= 8U && j < 16U, Fault::model);
        if (tail) {
            need(w >= 1U && w <= 16U && j < w, Fault::model);
            --w;
            return {&tail_global[kind][w][j], &tail_same[kind][same][w][j], &tail_cross[kind][cross][w][j],
                    &tail_joint[kind][same][cross][w][j]};
        }
        need(w == 0U, Fault::model);
        return {&width_global[kind][j], &width_same[kind][same][j], &width_cross[kind][cross][j],
                &width_joint[kind][same][cross][j]};
    }
};
static_assert(sizeof(Banks) == 217600U);
inline std::uint32_t mix(const std::array<Cell*, 4U>& cells) {
    constexpr std::array<std::uint32_t, 4U> ceilings{8U, 16U, 16U, 32U};
    std::uint32_t num = 0U, den = 0U;
    for (std::size_t b = 0U; b < cells.size(); ++b) {
        need(cells[b] != nullptr && cells[b]->total() >= 2U && cells[b]->total() <= 1023U, Fault::model);
        const auto uses = cells[b]->total() - 2U;
        const auto weight = b == 0U ? 8U : (uses < ceilings[b] ? uses : ceilings[b]);
        num += weight * cells[b]->ratio();
        den += weight;
    }
    need(den >= 8U && den <= 72U && num <= 18360U, Fault::model);
    const auto value = num / den;
    return value == 0U ? 1U : value > 255U ? 255U : value;
}
inline void counted(Work& w, bool tail, std::uint32_t f, Geometry g) {
    need(w.decisions < decisions_limit(g) && f >= 1U && f <= 255U, Fault::arithmetic);
    ++w.decisions;
    if (tail)
        ++w.tail;
    else
        ++w.width;
    if (f < w.minF0)
        w.minF0 = f;
    if (f > w.maxF0)
        w.maxF0 = f;
}
inline void observe(std::array<Cell*, 4U> cells, bool value, Work& w) {
    for (std::size_t i = 0U; i < cells.size(); ++i)
        cells[i]->record(value, w.rescales[i]);
}
inline std::uint32_t steps(const Work& w) noexcept {
    return w.renorm[0] + w.renorm[1] + w.renorm[2];
}
inline void complete(Geometry g, const Work& w, std::uint32_t bits) {
    need(w.integers == 2U * g.count + 1U && w.decisions == w.width + w.tail && w.decisions <= decisions_limit(g) &&
             steps(w) <= 14U * w.decisions && bits == steps(w) + 34U && bits <= bit_limit(g),
         Fault::arithmetic);
}
class Writer {
  public:
    Writer(std::size_t cap, std::uint32_t limit) : cap_(cap), limit_(limit) {
        need(cap_ <= 65536U, Fault::budget);
        body_.reserve(cap_);
        need(body_.capacity() <= cap_, Fault::budget);
    }
    void bit(bool x) {
        need(at_ < limit_, Fault::bits);
        if (kept_) {
            if (at_ % 8U == 0U) {
                if (body_.size() >= cap_) {
                    kept_ = false;
                    body_.clear();
                } else
                    body_.push_back(std::byte{0U});
            }
            if (kept_ && x) {
                const auto j = at_ / 8U;
                body_[j] |= static_cast<std::byte>(128U >> (at_ % 8U));
            }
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
    Encoded release(Work w) && {
        need(kept_ ? body_.size() == (at_ + 7U) / 8U : body_.empty(), Fault::bits);
        return {std::move(body_), at_, w, kept_};
    }
    std::uint32_t size() const noexcept {
        return at_;
    }

  private:
    std::size_t cap_{};
    std::uint32_t limit_{}, at_{};
    Bytes body_;
    bool kept_{true};
};
class Reader {
  public:
    Reader(View body, std::uint32_t bits, Geometry g) : body_(body), bits_(bits) {
        need(bits_ >= 34U && bits_ <= bit_limit(g) && body_.size() == (bits_ + 7U) / 8U && body_.size() <= 65536U,
             Fault::bits);
        for (std::uint32_t i = bits_ - 32U; i < bits_; ++i)
            need(!at(i), Fault::bits);
        const auto end = static_cast<std::uint32_t>(8U * body_.size());
        for (std::uint32_t i = bits_; i < end; ++i)
            need(!at(i), Fault::bits);
    }
    unsigned get() {
        need(next_ < bits_, Fault::bits);
        const auto got = at(next_);
        ++next_;
        return got ? 1U : 0U;
    }
    void done() {
        need(next_ + 2U == bits_, Fault::bits);
        const auto a = get(), b = get();
        need(a == 0U && b == 0U && next_ == bits_, Fault::bits);
    }

  private:
    bool at(std::uint32_t i) const {
        need(i / 8U < body_.size(), Fault::bits);
        return (u8(body_[i / 8U]) / (128U >> (i % 8U))) % 2U != 0U;
    }
    View body_;
    std::uint32_t bits_{}, next_{};
};
struct HalfOpen {
    static constexpr std::uint64_t full = UINT64_C(1) << 32U, half = full / 2U, quarter = full / 4U;
    std::uint64_t low = 0U, high = full;
    std::uint64_t split(std::uint32_t f) const {
        need(f >= 1U && f <= 255U && low < high && high <= full && high - low >= quarter, Fault::arithmetic);
        const auto mid = low + (high - low) * f / 256U;
        need(low < mid && mid < high, Fault::arithmetic);
        return mid;
    }
    void select(std::uint64_t mid, bool value) {
        need(low < mid && mid < high, Fault::arithmetic);
        if (value)
            low = mid;
        else
            high = mid;
    }
    int classify() const noexcept {
        if (high <= half)
            return 0;
        if (low >= half)
            return 1;
        if (low >= quarter && high <= 3U * quarter)
            return 2;
        return -1;
    }
    std::uint64_t bias(int k) const {
        need(k >= 0 && k <= 2, Fault::arithmetic);
        return k == 1 ? half : k == 2 ? quarter : 0U;
    }
    void double_after(int k) {
        const auto x = bias(k);
        need(k == classify() && low >= x && high - x <= half, Fault::arithmetic);
        low = (low - x) * 2U;
        high = (high - x) * 2U;
        need(low < high && high <= full, Fault::arithmetic);
    }
};
template <class Emit> unsigned integer_write(std::uint32_t value, Emit emit) {
    need(value <= 65536U, Fault::geometry);
    const auto u = value + 1U;
    unsigned w = 0U;
    std::uint32_t p = 1U;
    while (p * 2U <= u) {
        p *= 2U;
        ++w;
    }
    need(w <= 16U, Fault::geometry);
    for (unsigned j = 0U; j < w; ++j)
        emit(false, 0U, j, true);
    if (w < 16U)
        emit(false, 0U, w, false);
    auto tail = u - p;
    for (unsigned j = 0U; j < w; ++j) {
        p /= 2U;
        const bool b = tail >= p;
        if (b)
            tail -= p;
        emit(true, w, j, b);
    }
    need(tail == 0U, Fault::geometry);
    return w;
}
template <class Read> std::pair<std::uint32_t, unsigned> integer_read(Read get) {
    unsigned w = 0U;
    for (unsigned j = 0U; j < 16U; ++j) {
        if (!get(false, 0U, j))
            break;
        ++w;
    }
    std::uint32_t u = std::uint32_t{1} << w;
    for (unsigned j = 0U; j < w; ++j)
        if (get(true, w, j))
            u += std::uint32_t{1} << (w - 1U - j);
    need(u >= 1U && u <= 65537U, Fault::geometry);
    return {u - 1U, w};
}
inline void append(Bytes& a, std::uint32_t n, std::size_t cap) {
    for (;;) {
        const auto low = n % 128U;
        n /= 128U;
        need(a.size() < cap, Fault::control);
        a.push_back(static_cast<std::byte>(low + (n ? 128U : 0U)));
        if (!n)
            break;
    }
}
}  // namespace independent

inline Encoded encode(Geometry g, View ctrl, View lengths, std::size_t cap, std::size_t budget,
                      const std::atomic_bool* c = nullptr) {
    using namespace independent;
    need(budget >= js::named_bytes && cap <= 65536U, Fault::budget);
    stop(c);
    read_schedule(g, ctrl, lengths, [](unsigned, std::uint32_t) {}, c);
    auto model = std::make_unique<Banks>();
    std::array<unsigned, 2U> prior{8U, 8U};
    HalfOpen interval{};
    Writer out(cap, bit_limit(g));
    Work w{};
    std::uint32_t queued = 0U;
    read_schedule(
        g, ctrl, lengths,
        [&](unsigned kind, std::uint32_t value) {
            auto emit = [&](bool tail, unsigned width, unsigned step, bool bit) {
                auto cells = model->select(kind, prior[kind], prior[1U - kind], tail, width, step);
                const auto f = mix(cells);
                counted(w, tail, f, g);
                interval.select(interval.split(f), bit);
                unsigned kcount = 0U;
                for (auto k = interval.classify(); k >= 0; k = interval.classify()) {
                    need(kcount++ < 14U, Fault::arithmetic);
                    ++w.renorm[static_cast<std::size_t>(k)];
                    if (k == 2) {
                        ++queued;
                        if (queued > w.pendingHigh)
                            w.pendingHigh = queued;
                    } else
                        out.flush(static_cast<unsigned>(k), queued);
                    interval.double_after(k);
                }
                need(interval.high - interval.low >= HalfOpen::quarter, Fault::arithmetic);
                observe(cells, bit, w);
            };
            const auto width = integer_write(value, emit);
            prior[kind] = width < 7U ? width : 7U;
            ++w.integers;
        },
        c);
    need(steps(w) >= queued && out.size() == steps(w) - queued, Fault::arithmetic);
    ++queued;
    if (queued > w.pendingHigh)
        w.pendingHigh = queued;
    out.flush(interval.low >= HalfOpen::quarter ? 1U : 0U, queued);
    for (unsigned j = 0U; j < 32U; ++j)
        out.bit(false);
    complete(g, w, out.size());
    stop(c);
    return std::move(out).release(w);
}
inline Decoded decode(Geometry g, View body, std::uint32_t bits, std::size_t budget,
                      const std::atomic_bool* c = nullptr) {
    using namespace independent;
    validate_geometry(g);
    need(budget >= js::named_bytes, Fault::budget);
    stop(c);
    Reader in(body, bits, g);
    Decoded r{};
    const auto ceiling = 3U * (g.count + 1U);
    r.control.reserve(ceiling);
    r.length.resize(g.count * 2U);
    need(r.control.capacity() <= ceiling && r.length.capacity() <= g.count * 2U, Fault::budget);
    {
        auto model = std::make_unique<Banks>();
        std::array<unsigned, 2U> previous{8U, 8U};
        HalfOpen interval{};
        std::uint64_t code = 0U;
        std::uint32_t queued = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            code = 2U * code + in.get();
        auto take_integer = [&](unsigned kind) {
            stop(c);
            auto take = [&](bool tail, unsigned width, unsigned step) {
                auto cells = model->select(kind, previous[kind], previous[1U - kind], tail, width, step);
                const auto f = mix(cells);
                counted(r.work, tail, f, g);
                need(interval.low <= code && code < interval.high, Fault::arithmetic);
                const auto mid = interval.split(f);
                const bool one = code >= mid;
                interval.select(mid, one);
                unsigned local = 0U;
                for (auto k = interval.classify(); k >= 0; k = interval.classify()) {
                    need(local++ < 14U, Fault::arithmetic);
                    ++r.work.renorm[static_cast<std::size_t>(k)];
                    if (k == 2) {
                        ++queued;
                        if (queued > r.work.pendingHigh)
                            r.work.pendingHigh = queued;
                    } else
                        queued = 0U;
                    const auto shift = interval.bias(k);
                    need(code >= shift && code - shift < HalfOpen::half, Fault::arithmetic);
                    code = 2U * (code - shift) + in.get();
                    interval.double_after(k);
                    need(interval.low <= code && code < interval.high, Fault::arithmetic);
                }
                need(interval.high - interval.low >= HalfOpen::quarter, Fault::arithmetic);
                observe(cells, one, r.work);
                return one;
            };
            const auto [v, w] = integer_read(take);
            previous[kind] = w < 7U ? w : 7U;
            ++r.work.integers;
            return v;
        };
        std::size_t used = 0U, literals = 0U;
        for (std::size_t i = 0U; i <= g.count; ++i) {
            const auto run = take_integer(0U);
            need(run <= g.n - used && run <= g.literals - literals, Fault::coverage);
            used += run;
            literals += run;
            append(r.control, run, ceiling);
            if (i == g.count)
                break;
            const auto x = take_integer(1U);
            need(used > 0U && g.n - used >= 4U && x <= g.n - used - 4U && x <= 65535U, Fault::coverage);
            used += 4U + x;
            r.length[i] = static_cast<std::byte>(x % 256U);
            r.length[i + g.count] = static_cast<std::byte>(x / 256U);
        }
        need(used == g.n && literals == g.literals, Fault::coverage);
        in.done();
        ++queued;
        if (queued > r.work.pendingHigh)
            r.work.pendingHigh = queued;
        complete(g, r.work, bits);
    }
    const auto repeat = oracle::encode(g, r.control, r.length, body.size(), budget, c);
    need(repeat.retained && repeat.bits == bits && repeat.work == r.work && std::ranges::equal(repeat.payload, body),
         Fault::canonical);
    stop(c);
    return r;
}
}  // namespace flitz::research::cr_joint_schedule::oracle

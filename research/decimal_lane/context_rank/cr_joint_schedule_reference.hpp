// Original CR-JS bounded causal integer schedule research, not a product codec.
#pragma once

#include "../adaptive_context/adaptive_context_reference.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_schedule {
namespace ac = flitz::research::adaptive_context;
using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
inline constexpr std::size_t max_n = 65536U;
inline constexpr std::size_t max_count = max_n / 4U;
inline constexpr std::size_t model_pairs = 54400U;
inline constexpr std::size_t model_bytes = 4U * model_pairs;
inline constexpr std::size_t max_control = 3U * (max_count + 1U);
inline constexpr std::size_t max_length = 2U * max_count;
inline constexpr std::size_t named_bytes = model_bytes + max_control + max_length + 2U * max_n + 4096U;
static_assert(model_bytes == 217600U && named_bytes == 434691U && ac::kTotal == 4096U);

enum class Fault { budget, geometry, control, coverage, model, arithmetic, bits, canonical, cancelled };
class Refusal final : public std::runtime_error {
  public:
    explicit Refusal(Fault why) : std::runtime_error("private joint schedule refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
inline void need(bool good, Fault why) {
    if (!good)
        throw Refusal(why);
}
inline void cancel(const std::atomic_bool* stop) {
    need(stop == nullptr || !stop->load(std::memory_order_relaxed), Fault::cancelled);
}
struct Geometry {
    std::size_t n{}, count{}, literals{};
};
struct Work {
    std::uint32_t integers{}, decisions{}, width{}, tail{};
    std::array<std::uint32_t, 3U> renorm{};
    std::array<std::uint32_t, 4U> rescales{};
    std::uint32_t pendingHigh{}, minF0{256U}, maxF0{};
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

namespace detail {
inline void geometry(Geometry g) {
    need(g.n > 0U && g.n <= max_n && g.count > 0U && g.count <= g.n / 4U && g.literals > 0U &&
             g.literals <= g.n - 4U * g.count,
         Fault::geometry);
}
inline std::uint32_t max_decisions(Geometry g) {
    geometry(g);
    return static_cast<std::uint32_t>(2U * g.n - 6U * g.count + 1U);
}
inline std::uint32_t max_bits(Geometry g) {
    geometry(g);
    return static_cast<std::uint32_t>(28U * g.n + 48U);
}
inline std::size_t byte_count(std::uint32_t bits) noexcept {
    return (bits + 7U) / 8U;
}
inline std::uint32_t octet(std::byte b) noexcept {
    return std::to_integer<std::uint32_t>(b);
}
inline std::size_t run(View control, std::size_t& at) {
    std::uint32_t value = 0U;
    for (unsigned shift = 0U; shift <= 14U; shift += 7U) {
        need(at < control.size(), Fault::control);
        const auto v = octet(control[at++]);
        value |= (v & 127U) << shift;
        if ((v & 128U) == 0U) {
            need(value <= max_n && (shift == 0U || (shift == 7U ? value >= 128U : value >= 16384U)), Fault::control);
            return value;
        }
    }
    throw Refusal(Fault::control);
}
inline std::size_t extra(View length, std::size_t count, std::size_t i) {
    need(count <= max_count && i < count && length.size() == 2U * count, Fault::geometry);
    return octet(length[i]) + 256U * octet(length[count + i]);
}
template <class Visit> void walk(Geometry g, View control, View length, Visit visit, const std::atomic_bool* stop) {
    geometry(g);
    need(control.size() >= g.count + 1U && control.size() <= 3U * (g.count + 1U) && length.size() == 2U * g.count,
         Fault::geometry);
    std::size_t p = 0U, lit = 0U, at = 0U;
    for (std::size_t i = 0U; i <= g.count; ++i) {
        cancel(stop);
        const auto r = run(control, at);
        need(r <= g.n - p && r <= g.literals - lit, Fault::coverage);
        p += r;
        lit += r;
        visit(0U, static_cast<std::uint32_t>(r));
        if (i == g.count)
            break;
        const auto q = extra(length, g.count, i);
        need(p > 0U && g.n - p >= 4U && q <= g.n - p - 4U, Fault::coverage);
        p += 4U + q;
        visit(1U, static_cast<std::uint32_t>(q));
    }
    need(p == g.n && lit == g.literals && at == control.size(), Fault::coverage);
}
inline void push_run(Bytes& control, std::uint32_t v, std::size_t ceiling) {
    do {
        const auto oct = v & 127U;
        v >>= 7U;
        need(control.size() < ceiling, Fault::control);
        control.push_back(static_cast<std::byte>(oct | (v ? 128U : 0U)));
    } while (v != 0U);
}
inline unsigned width_of(std::uint32_t value) {
    need(value <= max_n, Fault::geometry);
    return static_cast<unsigned>(std::bit_width(value + 1U)) - 1U;
}
template <class Emit> unsigned emit_integer(std::uint32_t value, Emit emit) {
    const auto w = width_of(value);
    for (unsigned j = 0U; j < 16U; ++j) {
        const bool bit = w > j;
        emit(false, 0U, j, bit);
        if (!bit)
            break;
    }
    const auto u = value + 1U;
    for (unsigned j = 0U; j < w; ++j)
        emit(true, w, j, ((u >> (w - 1U - j)) & 1U) != 0U);
    return w;
}
template <class Take> std::pair<std::uint32_t, unsigned> take_integer(Take take) {
    unsigned w = 0U;
    while (w < 16U && take(false, 0U, w))
        ++w;
    std::uint32_t u = 1U;
    for (unsigned j = 0U; j < w; ++j)
        u = 2U * u + static_cast<std::uint32_t>(take(true, w, j));
    need(u >= 1U && u <= max_n + 1U, Fault::geometry);
    return {u - 1U, w};
}
struct Counts {
    std::uint16_t zero{1U}, one{1U};
    std::uint32_t sum() const noexcept {
        return static_cast<std::uint32_t>(zero) + static_cast<std::uint32_t>(one);
    }
    std::uint32_t prob() const {
        const auto n = sum();
        need(zero != 0U && one != 0U && n <= 1023U, Fault::model);
        return std::clamp(256U * static_cast<std::uint32_t>(zero) / n, 1U, 255U);
    }
    void update(bool bit, std::uint32_t& rescales) {
        auto& value = bit ? one : zero;
        ++value;
        if (sum() == 1024U) {
            zero = static_cast<std::uint16_t>((static_cast<std::uint32_t>(zero) + 1U) / 2U);
            one = static_cast<std::uint16_t>((static_cast<std::uint32_t>(one) + 1U) / 2U);
            ++rescales;
        }
        need(zero != 0U && one != 0U && sum() <= 1023U, Fault::model);
    }
};
static_assert(sizeof(Counts) == 4U);
using Index = std::array<std::size_t, 4U>;
struct Model {
    std::array<Counts, model_pairs> cells{};
    std::array<unsigned, 2U> prior{8U, 8U};
    Index index(unsigned kind, bool tail, unsigned w, unsigned j) const {
        need(kind < 2U && prior[0U] <= 8U && prior[1U] <= 8U && j < 16U &&
                 ((!tail && w == 0U) || (tail && w >= 1U && w <= 16U && j < w)),
             Fault::model);
        const auto same = static_cast<std::size_t>(prior[kind]);
        const auto cross = static_cast<std::size_t>(prior[1U - kind]);
        const auto k = static_cast<std::size_t>(kind);
        const std::size_t dim = tail ? 256U : 16U;
        const std::size_t u = tail ? (w - 1U) * 16U + j : j;
        const auto b = tail ? Index{3200U, 3712U, 8320U, 12928U} : Index{0U, 32U, 320U, 608U};
        const Index x{b[0U] + k * dim + u, b[1U] + (k * 9U + same) * dim + u, b[2U] + (k * 9U + cross) * dim + u,
                      b[3U] + ((k * 9U + same) * 9U + cross) * dim + u};
        need(x[0U] < x[1U] && x[1U] < x[2U] && x[2U] < x[3U] && x[3U] < cells.size(), Fault::model);
        return x;
    }
    std::uint32_t frequency(const Index& x) const {
        const std::array<std::uint32_t, 4U> w{8U, std::min(16U, cells[x[1U]].sum() - 2U),
                                              std::min(16U, cells[x[2U]].sum() - 2U),
                                              std::min(32U, cells[x[3U]].sum() - 2U)};
        std::uint32_t num = 0U, den = 0U;
        for (std::size_t i = 0U; i < x.size(); ++i) {
            num += w[i] * cells[x[i]].prob();
            den += w[i];
        }
        need(num <= 18360U && den >= 8U && den <= 72U, Fault::model);
        return std::clamp(num / den, 1U, 255U);
    }
    void observe(const Index& x, bool bit, Work& work) {
        for (std::size_t i = 0U; i < x.size(); ++i)
            cells[x[i]].update(bit, work.rescales[i]);
    }
    void finish(unsigned kind, unsigned width, Work& work) {
        need(kind < 2U && width <= 16U, Fault::model);
        prior[kind] = std::min(width, 7U);
        ++work.integers;
    }
};
static_assert(sizeof(Model) <= model_bytes + 32U);
inline void decision(Work& w, bool tail, std::uint32_t frequency, Geometry g) {
    need(w.decisions < max_decisions(g) && frequency >= 1U && frequency <= 255U, Fault::arithmetic);
    ++w.decisions;
    ++(tail ? w.tail : w.width);
    w.minF0 = std::min(w.minF0, frequency);
    w.maxF0 = std::max(w.maxF0, frequency);
}
inline std::uint32_t renorm_sum(const Work& w) noexcept {
    return w.renorm[0U] + w.renorm[1U] + w.renorm[2U];
}
inline std::size_t renorm_index(ac::detail::Interval::Step k) {
    using Step = ac::detail::Interval::Step;
    need(k != Step::done, Fault::arithmetic);
    return k == Step::zero ? 0U : k == Step::one ? 1U : 2U;
}
inline void close_work(Geometry g, const Work& w, std::uint32_t bits) {
    need(w.integers == 2U * g.count + 1U && w.width + w.tail == w.decisions && w.decisions <= max_decisions(g) &&
             renorm_sum(w) <= 14U * w.decisions && bits == renorm_sum(w) + 34U && bits <= max_bits(g),
         Fault::arithmetic);
}
class Sink {
  public:
    Sink(std::size_t cap, std::uint32_t limit) : cap_(cap), limit_(limit) {
        need(cap_ <= max_n, Fault::budget);
        payload_.reserve(cap_);
        need(payload_.capacity() <= cap_, Fault::budget);
    }
    void write(bool bit) {
        need(bits_ < limit_, Fault::bits);
        if (retained_) {
            if (bits_ % 8U == 0U) {
                if (payload_.size() == cap_) {
                    retained_ = false;
                    payload_.clear();
                } else
                    payload_.push_back(std::byte{0U});
            }
            if (retained_ && bit)
                payload_.back() |= static_cast<std::byte>(1U << (7U - bits_ % 8U));
        }
        ++bits_;
    }
    void emit(bool bit, std::uint32_t& pending) {
        write(bit);
        while (pending != 0U) {
            write(!bit);
            --pending;
        }
    }
    Encoded finish(Work w) && {
        need((retained_ && payload_.size() == byte_count(bits_)) || (!retained_ && payload_.empty()), Fault::bits);
        return {std::move(payload_), bits_, w, retained_};
    }
    std::uint32_t bits() const noexcept {
        return bits_;
    }

  private:
    std::size_t cap_{};
    std::uint32_t bits_{}, limit_{};
    Bytes payload_;
    bool retained_{true};
};
class Reader {
  public:
    Reader(View wire, std::uint32_t bits, Geometry g) : wire_(wire), bits_(bits) {
        need(bits_ >= 34U && bits_ <= max_bits(g) && wire_.size() == byte_count(bits_) && wire_.size() <= max_n,
             Fault::bits);
        for (std::uint32_t i = bits_ - 32U; i < static_cast<std::uint32_t>(wire_.size() * 8U); ++i)
            need(!at(i), Fault::bits);
    }
    bool read() {
        need(pos_ < bits_, Fault::bits);
        return at(pos_++);
    }
    void finish() {
        need(pos_ == bits_ - 2U && !read() && !read() && pos_ == bits_, Fault::bits);
    }

  private:
    bool at(std::uint32_t i) const {
        need(i / 8U < wire_.size(), Fault::bits);
        return (octet(wire_[i / 8U]) & (1U << (7U - i % 8U))) != 0U;
    }
    View wire_;
    std::uint32_t bits_{}, pos_{};
};
}  // namespace detail

inline Encoded encode(Geometry g, View control, View length, std::size_t cap, std::size_t budget,
                      const std::atomic_bool* stop = nullptr) {
    need(budget >= named_bytes && cap <= max_n, Fault::budget);
    cancel(stop);
    detail::walk(g, control, length, [](unsigned, std::uint32_t) {}, stop);
    auto model = std::make_unique<detail::Model>();
    ac::detail::Interval interval{};
    detail::Sink sink(cap, detail::max_bits(g));
    Work w{};
    std::uint32_t pending = 0U;
    detail::walk(
        g, control, length,
        [&](unsigned kind, std::uint32_t value) {
            auto emit = [&](bool tail, unsigned width, unsigned step, bool bit) {
                const auto idx = model->index(kind, tail, width, step);
                const auto f = model->frequency(idx);
                detail::decision(w, tail, f, g);
                interval.select(interval.cut(16U * f), bit);
                unsigned count = 0U;
                using Step = ac::detail::Interval::Step;
                for (auto k = interval.step(); k != Step::done; k = interval.step()) {
                    need(count++ < 14U, Fault::arithmetic);
                    ++w.renorm[detail::renorm_index(k)];
                    if (k == Step::pending) {
                        ++pending;
                        w.pendingHigh = std::max(w.pendingHigh, pending);
                    } else
                        sink.emit(k == Step::one, pending);
                    interval.double_interval(k);
                }
                need(interval.span() >= ac::kQuarter, Fault::arithmetic);
                model->observe(idx, bit, w);
            };
            model->finish(kind, detail::emit_integer(value, emit), w);
        },
        stop);
    need(pending <= detail::renorm_sum(w) && sink.bits() == detail::renorm_sum(w) - pending, Fault::arithmetic);
    ++pending;
    w.pendingHigh = std::max(w.pendingHigh, pending);
    sink.emit(interval.low >= ac::kQuarter, pending);
    for (unsigned j = 0U; j < 32U; ++j)
        sink.write(false);
    detail::close_work(g, w, sink.bits());
    cancel(stop);
    return std::move(sink).finish(w);
}
inline Decoded decode(Geometry g, View wire, std::uint32_t bits, std::size_t budget,
                      const std::atomic_bool* stop = nullptr) {
    detail::geometry(g);
    need(budget >= named_bytes, Fault::budget);
    cancel(stop);
    detail::Reader reader(wire, bits, g);
    Decoded out{};
    const auto cap = 3U * (g.count + 1U);
    out.control.reserve(cap);
    out.length.resize(2U * g.count);
    need(out.control.capacity() <= cap && out.length.capacity() <= 2U * g.count, Fault::budget);
    {
        auto model = std::make_unique<detail::Model>();
        ac::detail::Interval interval{};
        std::uint32_t code = 0U, pending = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            code = 2U * code + static_cast<std::uint32_t>(reader.read());
        auto integer = [&](unsigned kind) {
            cancel(stop);
            auto take = [&](bool tail, unsigned width, unsigned step) {
                const auto idx = model->index(kind, tail, width, step);
                const auto f = model->frequency(idx);
                detail::decision(out.work, tail, f, g);
                need(code >= interval.low && code <= interval.high, Fault::arithmetic);
                const auto split = interval.cut(16U * f);
                const bool bit = code > split;
                interval.select(split, bit);
                unsigned count = 0U;
                using Step = ac::detail::Interval::Step;
                for (auto k = interval.step(); k != Step::done; k = interval.step()) {
                    need(count++ < 14U, Fault::arithmetic);
                    ++out.work.renorm[detail::renorm_index(k)];
                    if (k == Step::pending) {
                        ++pending;
                        out.work.pendingHigh = std::max(out.work.pendingHigh, pending);
                    } else
                        pending = 0U;
                    const auto bias = ac::detail::Interval::offset(k);
                    need(code >= bias && code - bias < ac::kHalf, Fault::arithmetic);
                    code = 2U * (code - bias) + static_cast<std::uint32_t>(reader.read());
                    interval.double_interval(k);
                    need(code >= interval.low && code <= interval.high, Fault::arithmetic);
                }
                need(interval.span() >= ac::kQuarter, Fault::arithmetic);
                model->observe(idx, bit, out.work);
                return bit;
            };
            const auto [v, w] = detail::take_integer(take);
            model->finish(kind, w, out.work);
            return v;
        };
        std::size_t p = 0U, lit = 0U;
        for (std::size_t i = 0U; i <= g.count; ++i) {
            const auto r = integer(0U);
            need(r <= g.n - p && r <= g.literals - lit, Fault::coverage);
            p += r;
            lit += r;
            detail::push_run(out.control, r, cap);
            if (i == g.count)
                break;
            const auto q = integer(1U);
            need(p > 0U && g.n - p >= 4U && q <= g.n - p - 4U && q <= 65535U, Fault::coverage);
            p += 4U + q;
            out.length[i] = static_cast<std::byte>(q & 255U);
            out.length[g.count + i] = static_cast<std::byte>(q >> 8U);
        }
        need(p == g.n && lit == g.literals, Fault::coverage);
        reader.finish();
        ++pending;
        out.work.pendingHigh = std::max(out.work.pendingHigh, pending);
        detail::close_work(g, out.work, bits);
    }  // model retired before canonical replay
    const auto exact = encode(g, out.control, out.length, wire.size(), budget, stop);
    need(exact.retained && exact.bits == bits && exact.work == out.work && std::ranges::equal(exact.payload, wire),
         Fault::canonical);
    cancel(stop);
    return out;
}
}  // namespace flitz::research::cr_joint_schedule

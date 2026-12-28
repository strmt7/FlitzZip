#pragma once

// Original private causal context-ranked distance representation.
// This standalone CPU transform assigns no production format or GPU backend.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace flitz::research::context_rank {
using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
inline constexpr std::size_t kMaxLogical = 65536U;
inline constexpr std::size_t kMaxCount = kMaxLogical / 4U;
inline constexpr std::size_t kMaxTailBits = 15U * kMaxCount;
inline constexpr std::size_t kMaxTail = kMaxTailBits / 8U;
inline constexpr std::size_t kOldRawMaximum = 114691U;
inline constexpr std::size_t kRawMaximum = 129027U;
inline constexpr std::size_t kKeys = 65536U, kRank = 8U;
inline constexpr std::uint16_t kMissing = 65535U;
inline constexpr std::size_t kBankBytes = kKeys * kRank * sizeof(std::uint16_t);
inline constexpr std::size_t kNamed = 1274884U + kBankBytes + 2U * kMaxLogical;
static_assert(kBankBytes == 1048576U && kNamed == 2454532U && kMaxTail == 30720U && kMaxTailBits == 245760U);

enum class Fault { budget, geometry, control, coverage, source, tag, tail, canonical, work };
class Refusal final : public std::runtime_error {
  public:
    explicit Refusal(Fault why) : std::runtime_error("private context-ranked distance refusal"), why_(why) {}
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
struct Admission {
    std::size_t named_bytes{};
    std::uint64_t verify_bytes{};
};
struct Work {
    std::size_t repeat{}, ranked{}, fresh{}, repeat_probes{}, rank_queries{}, rank_probes{}, insertions{}, tail_bits{};
    bool operator==(const Work&) const = default;
};
struct RawLanes {
    View control, distance, length, literal;
};
struct WireLanes {
    View control, tags, tail, length, literal;
};
struct Packed {
    Bytes tags, tail;
    Work work{};
};
struct Restored {
    Bytes source, distance;
    Work work{};
    std::size_t rank_resolution_probes{};
};

namespace detail {
[[nodiscard]] inline std::size_t octet(std::byte x) noexcept {
    return std::to_integer<std::size_t>(x);
}
[[nodiscard]] inline std::size_t raw_plane(View lane, std::size_t c, std::size_t i) {
    need(c <= kMaxCount && i < c && lane.size() == 2U * c, Fault::geometry);
    return octet(lane[i]) + 256U * octet(lane[i + c]);
}
inline void put_plane(Bytes& lane, std::size_t c, std::size_t i, std::size_t value) {
    need(i < c && lane.size() == 2U * c && value <= 65535U, Fault::geometry);
    lane[i] = static_cast<std::byte>(value & 255U);
    lane[i + c] = static_cast<std::byte>(value >> 8U);
}
[[nodiscard]] inline std::size_t take_run(View control, std::size_t& pos) {
    std::size_t result = 0U;
    for (unsigned shift = 0U; shift <= 14U; shift += 7U) {
        need(pos < control.size(), Fault::control);
        const auto v = octet(control[pos++]);
        result |= (v & 127U) << shift;
        if ((v & 128U) == 0U) {
            need(result <= kMaxLogical && (shift == 0U || (shift == 7U ? result >= 128U : result >= 16384U)),
                 Fault::control);
            return result;
        }
    }
    throw Refusal(Fault::control);
}
inline void extent(std::size_t n, std::size_t c, View control, View length, View literal, Admission admitted) {
    need(admitted.named_bytes >= kNamed && admitted.verify_bytes >= n, Fault::budget);
    need(n != 0U && n <= kMaxLogical && c <= n / 4U && control.size() >= c + 1U && control.size() <= 3U * (c + 1U) &&
             length.size() == 2U * c && literal.size() <= n - 4U * c,
         Fault::geometry);
}
[[nodiscard]] inline std::size_t sum_lanes(std::size_t cap, std::span<const std::size_t> sizes) {
    std::size_t used = 0U;
    for (auto v : sizes) {
        need(v <= kMaxLogical && used <= cap && v <= cap - used, Fault::geometry);
        used += v;
    }
    return used;
}
// Verify the entire schedule, and on encode every literal and overlapping
// match byte, before bank/output allocation. The decode schedule does not
// pretend to know content-dependent ranks before reconstructing the prefix.
inline void schedule(std::size_t n, std::size_t c, View control, View length, View literal, const RawLanes* raw,
                     View source) {
    std::size_t p = 0U, cursor = 0U, lit = 0U;
    for (std::size_t i = 0U; i <= c; ++i) {
        auto run = take_run(control, cursor);
        need(p <= n && lit <= literal.size() && run <= n - p && run <= literal.size() - lit, Fault::coverage);
        if (raw != nullptr)
            for (std::size_t j = 0U; j < run; ++j)
                need(source[p + j] == literal[lit + j], Fault::source);
        p += run;
        lit += run;
        if (i == c)
            break;
        const auto len = 4U + raw_plane(length, c, i);
        need(p != 0U && len <= n - p, Fault::coverage);
        if (raw != nullptr) {
            const auto d = 1U + raw_plane(raw->distance, c, i);
            need(d <= p, Fault::coverage);
            for (std::size_t j = 0U; j < len; ++j)
                need(source[p + j] == source[p - d + j], Fault::source);
        }
        p += len;
    }
    need(p == n && cursor == control.size() && lit == literal.size(), Fault::coverage);
}
[[nodiscard]] inline std::size_t width(std::size_t value) noexcept {
    std::size_t w = 0U;
    for (; value != 0U; value >>= 1U)
        ++w;
    return w;
}
[[nodiscard]] inline std::size_t tail_width(std::size_t w) noexcept {
    return w == 0U ? 0U : w - 1U;
}
[[nodiscard]] inline std::size_t tail_bytes(std::size_t bits) {
    need(bits <= kMaxTailBits, Fault::tail);
    return (bits + 7U) / 8U;
}
inline void add_bits(std::size_t& bits, std::size_t w, std::size_t c) {
    const auto more = tail_width(w);
    need(w <= 16U && bits <= 15U * c && more <= 15U * c - bits, Fault::tail);
    bits += more;
}
[[nodiscard]] inline Bytes exact_bytes(std::size_t n, std::size_t cap) {
    need(n <= cap, Fault::budget);
    Bytes v(n);
    need(v.capacity() <= cap, Fault::budget);
    return v;
}
inline void pad(View tail, std::size_t bits) {
    need(tail.size() == tail_bytes(bits), Fault::tail);
    if (bits % 8U != 0U) {
        const auto mask = (std::size_t{1U} << (8U - bits % 8U)) - 1U;
        need((octet(tail.back()) & mask) == 0U, Fault::tail);
    }
}
inline void write_bit(Bytes& tail, std::size_t bits, std::size_t& at, bool one) {
    need(at < bits && at / 8U < tail.size(), Fault::tail);
    if (one)
        tail[at / 8U] |= static_cast<std::byte>(1U << (7U - at % 8U));
    ++at;
}
[[nodiscard]] inline bool read_bit(View tail, std::size_t bits, std::size_t& at) {
    need(at < bits && at / 8U < tail.size(), Fault::tail);
    const auto one = ((octet(tail[at / 8U]) >> (7U - at % 8U)) & 1U) != 0U;
    ++at;
    return one;
}
struct Recent {
    std::array<std::size_t, 4U> value{};
    std::size_t used{};
    void push(std::size_t d) noexcept {
        for (std::size_t i = 3U; i != 0U; --i)
            value[i] = value[i - 1U];
        value[0] = d;
        if (used < 4U)
            ++used;
    }
};
[[nodiscard]] inline std::size_t key(View prefix, std::size_t p) {
    need(p >= 2U && p <= prefix.size(), Fault::coverage);
    return 256U * octet(prefix[p - 2U]) + octet(prefix[p - 1U]);
}
// Exact 8-position shift bank; one heap owner at a time, no aliased model.
class Bank {
  public:
    Bank() : cells_(kKeys * kRank, kMissing) {
        need(cells_.capacity() <= kKeys * kRank, Fault::budget);
    }
    void insert(View prefix, std::size_t p, Work& work) {
        if (p < 2U || p >= kMissing)
            return;
        const auto at = key(prefix, p) * kRank;
        need(cells_[at] == kMissing || cells_[at] < p, Fault::work);
        for (std::size_t i = kRank - 1U; i != 0U; --i)
            cells_[at + i] = cells_[at + i - 1U];
        cells_[at] = static_cast<std::uint16_t>(p);
        ++work.insertions;
    }
    [[nodiscard]] std::size_t find(View prefix, std::size_t p, std::size_t from, Work& work) const {
        const auto at = key(prefix, p) * kRank;
        for (std::size_t i = 0U; i < kRank; ++i) {
            const auto v = cells_[at + i];
            if (v == kMissing)
                break;
            need(v < p && (i == 0U || v < cells_[at + i - 1U]), Fault::work);
            ++work.rank_probes;
            if (v == from)
                return i;
        }
        return kRank;
    }
    [[nodiscard]] std::size_t resolve(View prefix, std::size_t p, std::size_t rank) const {
        need(p >= 2U && rank < kRank, Fault::canonical);
        const auto v = cells_[key(prefix, p) * kRank + rank];
        need(v != kMissing && v < p, Fault::canonical);
        return p - v;
    }

  private:
    std::vector<std::uint16_t> cells_;
};
[[nodiscard]] inline std::size_t choose(const Bank& bank, const Recent& prior, View prefix, std::size_t p,
                                        std::size_t d, Work& work) {
    need(d != 0U && d <= p, Fault::coverage);
    for (std::size_t i = 0U; i < prior.used; ++i) {
        ++work.repeat_probes;
        if (prior.value[i] == d) {
            ++work.repeat;
            return i;
        }
    }
    if (p >= 2U) {
        ++work.rank_queries;
        const auto rank = bank.find(prefix, p, p - d, work);
        if (rank < kRank) {
            ++work.ranked;
            return 4U + rank;
        }
    }
    ++work.fresh;
    return 12U + width(d - 1U);
}
inline void close_work(const Work& w, std::size_t n, std::size_t c) {
    const auto before = std::min(n, static_cast<std::size_t>(kMissing));
    const auto expected = before > 2U ? before - 2U : 0U;
    need(w.repeat + w.ranked + w.fresh == c && w.repeat_probes <= 4U * c && w.rank_queries <= c &&
             w.rank_probes <= 8U * c && w.insertions == expected && w.tail_bits <= 15U * c,
         Fault::work);
}
}  // namespace detail

[[nodiscard]] inline Packed encode(View source, RawLanes lanes, std::size_t c, Admission admitted) {
    using namespace detail;
    const auto n = source.size();
    extent(n, c, lanes.control, lanes.length, lanes.literal, admitted);
    need(lanes.distance.size() == 2U * c, Fault::geometry);
    const std::array<std::size_t, 4U> sizes{lanes.control.size(), lanes.distance.size(), lanes.length.size(),
                                            lanes.literal.size()};
    (void)sum_lanes(n + 3U * c + 3U, sizes);
    schedule(n, c, lanes.control, lanes.length, lanes.literal, &lanes, source);
    Packed result{exact_bytes(c, kMaxCount), {}, {}};
    {
        Bank bank;
        Recent prior{};
        std::size_t p = 0U, control_at = 0U;
        for (std::size_t i = 0U; i <= c; ++i) {
            const auto run = take_run(lanes.control, control_at);
            for (std::size_t j = 0U; j < run; ++j)
                bank.insert(source, p++, result.work);
            if (i == c)
                break;
            const auto d = 1U + raw_plane(lanes.distance, c, i);
            const auto len = 4U + raw_plane(lanes.length, c, i);
            const auto t = choose(bank, prior, source, p, d, result.work);
            need(t <= 28U, Fault::tag);
            result.tags[i] = static_cast<std::byte>(t);
            if (t >= 12U)
                add_bits(result.work.tail_bits, t - 12U, c);
            prior.push(d);
            for (std::size_t j = 0U; j < len; ++j)
                bank.insert(source, p++, result.work);
        }
        need(p == n && control_at == lanes.control.size(), Fault::coverage);
    }  // Bank released before second pass/tail allocation.
    result.tail = exact_bytes(tail_bytes(result.work.tail_bits), kMaxTail);
    std::size_t at = 0U;
    for (std::size_t i = 0U; i < c; ++i) {
        const auto t = octet(result.tags[i]);
        if (t < 12U)
            continue;
        const auto u = raw_plane(lanes.distance, c, i);
        const auto w = t - 12U;
        need(width(u) == w, Fault::canonical);
        for (std::size_t k = tail_width(w); k != 0U;) {
            --k;
            write_bit(result.tail, result.work.tail_bits, at, ((u >> k) & 1U) != 0U);
        }
    }
    need(at == result.work.tail_bits, Fault::tail);
    pad(result.tail, at);
    close_work(result.work, n, c);
    return result;
}

[[nodiscard]] inline Restored decode(std::size_t n, std::size_t c, WireLanes lanes, Admission admitted) {
    using namespace detail;
    extent(n, c, lanes.control, lanes.length, lanes.literal, admitted);
    need(lanes.tags.size() == c && lanes.tail.size() <= (15U * c + 7U) / 8U, Fault::geometry);
    const std::array<std::size_t, 5U> sizes{lanes.control.size(), lanes.tags.size(), lanes.tail.size(),
                                            lanes.length.size(), lanes.literal.size()};
    (void)sum_lanes(n + 2U * c + 3U + (15U * c + 7U) / 8U, sizes);
    schedule(n, c, lanes.control, lanes.length, lanes.literal, nullptr, {});
    std::size_t bits = 0U;
    for (auto byte : lanes.tags) {
        const auto t = octet(byte);
        need(t <= 28U, Fault::tag);
        if (t >= 12U)
            add_bits(bits, t - 12U, c);
    }
    pad(lanes.tail, bits);
    Restored result{exact_bytes(n, kMaxLogical), exact_bytes(2U * c, 2U * kMaxCount), {}, 0U};
    {
        Bank bank;
        Recent prior{};
        std::size_t p = 0U, control_at = 0U, lit = 0U, bit = 0U;
        auto produce = [&](std::byte value) {
            need(p < n, Fault::coverage);
            bank.insert(result.source, p, result.work);
            result.source[p++] = value;
        };
        for (std::size_t i = 0U; i <= c; ++i) {
            const auto run = take_run(lanes.control, control_at);
            for (std::size_t j = 0U; j < run; ++j)
                produce(lanes.literal[lit++]);
            if (i == c)
                break;
            const auto t = octet(lanes.tags[i]);
            std::size_t d = 0U;
            if (t < 4U) {
                need(t < prior.used, Fault::canonical);
                d = prior.value[t];
            } else if (t < 12U) {
                d = bank.resolve(result.source, p, t - 4U);
                ++result.rank_resolution_probes;
            } else {
                const auto w = t - 12U;
                std::size_t u = w == 0U ? 0U : (std::size_t{1U} << (w - 1U));
                for (std::size_t k = tail_width(w); k != 0U;) {
                    --k;
                    if (read_bit(lanes.tail, bits, bit))
                        u |= std::size_t{1U} << k;
                }
                d = u + 1U;
            }
            const auto len = 4U + raw_plane(lanes.length, c, i);
            need(d != 0U && d <= p && len <= n - p, Fault::coverage);
            need(choose(bank, prior, result.source, p, d, result.work) == t, Fault::canonical);
            put_plane(result.distance, c, i, d - 1U);
            prior.push(d);
            for (std::size_t j = 0U; j < len; ++j)
                produce(result.source[p - d]);
        }
        need(p == n && control_at == lanes.control.size() && lit == lanes.literal.size() && bit == bits,
             Fault::coverage);
    }
    result.work.tail_bits = bits;
    need(result.rank_resolution_probes <= 8U * c, Fault::work);
    close_work(result.work, n, c);
    return result;
}
}  // namespace flitz::research::context_rank

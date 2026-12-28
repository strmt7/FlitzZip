#pragma once

// Independent private linked-predecessor implementation. The primary shift
// bank, control/plane cursors and width/bit helpers are not called here.
#include "context_rank_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace flitz::research::context_rank_oracle {
using context_rank::Admission;
using context_rank::Bytes;
using context_rank::Packed;
using context_rank::RawLanes;
using context_rank::Restored;
using context_rank::View;
using context_rank::WireLanes;
using context_rank::Work;
class Refusal final : public std::runtime_error {
  public:
    Refusal() : std::runtime_error("private context-ranked oracle refusal") {}
};
inline void ensure(bool accepted) {
    if (!accepted)
        throw Refusal();
}
namespace detail {
inline constexpr std::size_t maximum = 65536U, count_limit = 16384U, empty_position = 65535U;
inline constexpr std::size_t named = 2454532U, tail_limit = 30720U, link_bytes = 262144U;
static_assert(2U * maximum * sizeof(std::uint16_t) == link_bytes);
[[nodiscard]] inline unsigned byte(View s, std::size_t i) {
    ensure(i < s.size());
    return std::to_integer<unsigned>(s[i]);
}
[[nodiscard]] inline std::size_t word(View s, std::size_t i, std::size_t c) {
    ensure(c <= count_limit && i < c && s.size() == c * 2U);
    return static_cast<std::size_t>(byte(s, i + c)) * 256U + byte(s, i);
}
[[nodiscard]] inline Bytes fixed(std::size_t n, std::size_t limit) {
    ensure(n <= limit);
    Bytes b(n, std::byte{0U});
    ensure(b.capacity() <= limit);
    return b;
}
struct Controls {
    View bytes;
    std::size_t cursor{};
    [[nodiscard]] std::size_t run() {
        std::size_t accum = 0U, multiplier = 1U;
        for (std::size_t digits = 0U; digits < 3U; ++digits) {
            const auto v = byte(bytes, cursor++);
            accum += static_cast<std::size_t>(v % 128U) * multiplier;
            if (v < 128U) {
                ensure(accum <= maximum && (digits == 0U || v != 0U));
                return accum;
            }
            multiplier *= 128U;
        }
        throw Refusal();
    }
};
[[nodiscard]] inline std::size_t rank_width(std::size_t v) {
    std::size_t w = 0U;
    while (v != 0U) {
        v /= 2U;
        ++w;
    }
    return w;
}
[[nodiscard]] inline std::size_t extra(std::size_t tag) {
    ensure(tag <= 28U);
    return tag > 13U ? tag - 13U : 0U;
}
inline void preflight(std::size_t n, std::size_t c, View controls, View lengths, View literals, View known_distance,
                      View original, bool encoder, Admission admitted) {
    ensure(n != 0U && n <= maximum && c <= n / 4U && admitted.named_bytes >= named && admitted.verify_bytes >= n &&
           controls.size() >= c + 1U && controls.size() <= 3U * (c + 1U) && lengths.size() == 2U * c &&
           literals.size() <= n - 4U * c);
    if (encoder)
        ensure(original.size() == n && known_distance.size() == 2U * c &&
               controls.size() + known_distance.size() + lengths.size() + literals.size() <= n + 3U * c + 3U);
    Controls next{controls};
    std::size_t p = 0U, l = 0U;
    for (std::size_t i = 0U; i <= c; ++i) {
        const auto run = next.run();
        ensure(run <= n - p && run <= literals.size() - l);
        if (encoder)
            for (std::size_t k = 0U; k < run; ++k)
                ensure(byte(original, p + k) == byte(literals, l + k));
        p += run;
        l += run;
        if (i == c)
            break;
        const auto length = 4U + word(lengths, i, c);
        ensure(p > 0U && length <= n - p);
        if (encoder) {
            const auto d = word(known_distance, i, c) + 1U;
            ensure(d <= p);
            for (std::size_t k = 0U; k < length; ++k)
                ensure(byte(original, p + k) == byte(original, p - d + k));
        }
        p += length;
    }
    ensure(p == n && l == literals.size() && next.cursor == controls.size());
}
[[nodiscard]] inline std::size_t to_key(View input, std::size_t p) {
    ensure(p >= 2U && p <= input.size());
    return static_cast<std::size_t>(byte(input, p - 2U)) * 256U + byte(input, p - 1U);
}
class Links {
  public:
    Links()
        : head_(maximum, static_cast<std::uint16_t>(empty_position)),
          prev_(maximum, static_cast<std::uint16_t>(empty_position)) {
        ensure(head_.capacity() <= maximum && prev_.capacity() <= maximum);
    }
    void add(View prefix, std::size_t p, Work& w) {
        if (p < 2U || p >= empty_position)
            return;
        const auto k = to_key(prefix, p);
        ensure(head_[k] == empty_position || head_[k] < p);
        prev_[p] = head_[k];
        head_[k] = static_cast<std::uint16_t>(p);
        ++w.insertions;
    }
    [[nodiscard]] std::size_t head(View prefix, std::size_t p) const {
        return p < 2U ? empty_position : head_[to_key(prefix, p)];
    }
    [[nodiscard]] std::size_t previous(std::size_t p) const {
        ensure(p >= 2U && p < empty_position);
        const auto v = prev_[p];
        ensure(v == empty_position || v < p);
        return v;
    }

  private:
    std::vector<std::uint16_t> head_, prev_;
};
struct History {
    std::array<std::size_t, 4U> newest{};
    std::size_t size{};
    void add(std::size_t d) {
        newest = {d, newest[0], newest[1], newest[2]};
        size = std::min(size + 1U, std::size_t{4U});
    }
};
[[nodiscard]] inline std::size_t tag_for(const Links& links, const History& h, View prefix, std::size_t p,
                                         std::size_t d, Work& w) {
    ensure(d > 0U && d <= p);
    for (std::size_t r = 0U; r < h.size; ++r) {
        ++w.repeat_probes;
        if (d == h.newest[r]) {
            ++w.repeat;
            return r;
        }
    }
    if (p >= 2U) {
        ++w.rank_queries;
        auto at = links.head(prefix, p);
        for (std::size_t r = 0U; r < 8U && at != empty_position; ++r) {
            ensure(at < p);
            ++w.rank_probes;
            if (p - at == d) {
                ++w.ranked;
                return 4U + r;
            }
            at = links.previous(at);
        }
    }
    ++w.fresh;
    return 12U + rank_width(d - 1U);
}
[[nodiscard]] inline unsigned bit_at(View bytes, std::size_t bit) {
    const auto v = byte(bytes, bit / 8U);
    const auto divisor = 1U << (7U - bit % 8U);
    return (v / divisor) % 2U;
}
inline void tail_pad(View bytes, std::size_t bits) {
    ensure(bits <= 15U * count_limit && (bits + 7U) / 8U == bytes.size());
    for (std::size_t p = bits; p < bytes.size() * 8U; ++p)
        ensure(bit_at(bytes, p) == 0U);
}
inline void finish(Work w, std::size_t c, std::size_t n) {
    const auto last = std::min(n, empty_position);
    ensure(w.repeat + w.ranked + w.fresh == c && w.repeat_probes <= 4U * c && w.rank_queries <= c &&
           w.rank_probes <= 8U * c && w.insertions == (last >= 2U ? last - 2U : 0U) && w.tail_bits <= 15U * c);
}
}  // namespace detail

[[nodiscard]] inline Packed encode(View input, RawLanes lanes, std::size_t c, Admission admitted) {
    using namespace detail;
    preflight(input.size(), c, lanes.control, lanes.length, lanes.literal, lanes.distance, input, true, admitted);
    Packed answer{fixed(c, count_limit), {}, {}};
    {
        Links links;
        History history{};
        Controls controls{lanes.control};
        std::size_t p = 0U;
        for (std::size_t i = 0U; i <= c; ++i) {
            const auto end = p + controls.run();
            while (p != end)
                links.add(input, p++, answer.work);
            if (i == c)
                break;
            const auto d = word(lanes.distance, i, c) + 1U;
            const auto t = tag_for(links, history, input, p, d, answer.work);
            answer.tags[i] = static_cast<std::byte>(t);
            answer.work.tail_bits += extra(t);
            ensure(answer.work.tail_bits <= 15U * c);
            history.add(d);
            const auto match_end = p + 4U + word(lanes.length, i, c);
            while (p != match_end)
                links.add(input, p++, answer.work);
        }
        ensure(p == input.size() && controls.cursor == lanes.control.size());
    }
    answer.tail = fixed((answer.work.tail_bits + 7U) / 8U, tail_limit);
    std::size_t bit = 0U;
    for (std::size_t i = 0U; i < c; ++i) {
        const auto t = byte(answer.tags, i);
        const auto u = word(lanes.distance, i, c);
        if (t < 12U)
            continue;
        ensure(t == 12U + rank_width(u));
        for (auto place = extra(t); place != 0U; --place) {
            ensure(bit < answer.work.tail_bits);
            const auto value = (u / (std::size_t{1U} << (place - 1U))) % 2U;
            if (value)
                answer.tail[bit / 8U] |= static_cast<std::byte>(1U << (7U - bit % 8U));
            ++bit;
        }
    }
    ensure(bit == answer.work.tail_bits);
    tail_pad(answer.tail, bit);
    finish(answer.work, c, input.size());
    return answer;
}

[[nodiscard]] inline Restored decode(std::size_t n, std::size_t c, WireLanes lanes, Admission admitted) {
    using namespace detail;
    preflight(n, c, lanes.control, lanes.length, lanes.literal, {}, {}, false, admitted);
    ensure(lanes.tags.size() == c && lanes.tail.size() <= (15U * c + 7U) / 8U &&
           lanes.control.size() + lanes.tags.size() + lanes.tail.size() + lanes.length.size() + lanes.literal.size() <=
               n + 2U * c + 3U + (15U * c + 7U) / 8U);
    std::size_t bit_limit = 0U;
    for (std::size_t i = 0U; i < c; ++i) {
        bit_limit += extra(byte(lanes.tags, i));
        ensure(bit_limit <= 15U * c);
    }
    tail_pad(lanes.tail, bit_limit);
    Restored answer{{}, fixed(2U * c, 2U * count_limit), {}, 0U};
    answer.source.reserve(n);
    ensure(answer.source.capacity() <= maximum);
    {
        Controls controls{lanes.control};
        Links links;
        History h{};
        std::size_t lit = 0U, bit = 0U;
        auto append = [&](std::byte value) {
            const auto p = answer.source.size();
            ensure(p < n);
            links.add(answer.source, p, answer.work);
            answer.source.push_back(value);
        };
        for (std::size_t i = 0U; i <= c; ++i) {
            auto run = controls.run();
            while (run != 0U) {
                --run;
                append(lanes.literal[lit++]);
            }
            if (i == c)
                break;
            const auto p = answer.source.size();
            const auto t = byte(lanes.tags, i);
            std::size_t d = 0U;
            if (t < 4U) {
                ensure(t < h.size);
                d = h.newest[t];
            } else if (t < 12U) {
                auto at = links.head(answer.source, p);
                for (std::size_t r = 0U; r <= t - 4U; ++r) {
                    ensure(at != empty_position && at < p);
                    ++answer.rank_resolution_probes;
                    if (r == t - 4U) {
                        d = p - at;
                        break;
                    }
                    at = links.previous(at);
                }
            } else {
                const auto w = t - 12U;
                ensure(w <= 16U);
                std::size_t u = w == 0U ? 0U : 1U;
                for (std::size_t j = 0U; j < extra(t); ++j) {
                    ensure(bit < bit_limit);
                    u = u * 2U + bit_at(lanes.tail, bit++);
                }
                d = u + 1U;
            }
            const auto len = word(lanes.length, i, c) + 4U;
            ensure(d != 0U && d <= p && len <= n - p && tag_for(links, h, answer.source, p, d, answer.work) == t);
            answer.distance[i] = static_cast<std::byte>((d - 1U) % 256U);
            answer.distance[i + c] = static_cast<std::byte>((d - 1U) / 256U);
            h.add(d);
            for (std::size_t j = 0U; j < len; ++j)
                append(answer.source[answer.source.size() - d]);
        }
        ensure(answer.source.size() == n && lit == lanes.literal.size() && controls.cursor == lanes.control.size() &&
               bit == bit_limit);
    }
    answer.work.tail_bits = bit_limit;
    ensure(answer.rank_resolution_probes <= 8U * c);
    finish(answer.work, c, n);
    return answer;
}
}  // namespace flitz::research::context_rank_oracle

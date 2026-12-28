// Original independent bounded phrase primitives for the explicit clean V2 route.
// Mathematical compatibility with the earlier ordinary Plan/four raw lanes;
// no imported ZIP application header, entropy provider, archive/device/default.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitz::research::owned_phrase {
using Byte = std::byte;
using View = std::span<const Byte>;
using Mutable = std::span<Byte>;
using Bytes = std::vector<Byte>;
using Lanes = std::array<Bytes, 4U>;
inline constexpr std::size_t kMaxWindow = 65536U, kMinMatch = 4U, kMaxMatch = 65535U;
inline constexpr std::size_t kLaneRawMaximum = 114691U;
inline constexpr std::size_t graph_named_max = 2U * 1024U * 1024U;
inline constexpr std::size_t plan_named_max = 1847664U;
inline constexpr std::uint64_t verify_max = 2147450880ULL;
enum class Fault : std::uint8_t {
    graph_extent,
    graph_effort,
    graph_budget,
    graph_unmatched,
    graph_shape,
    graph_source,
    graph_work,
    plan_budget,
    plan_range,
    plan_price,
    lane_geometry,
    lane_plan,
    lane_source,
    lane_budget,
    lane_price,
    control_truncated,
    control_canonical,
    control_extent,
    lane_literal,
    lane_match,
    lane_terminal,
    capacity
};
class Refusal final : public std::runtime_error {
  public:
    explicit Refusal(Fault why) : std::runtime_error("owned phrase primitive refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
inline void require(bool good, Fault why) {
    if (!good)
        throw Refusal(why);
}
struct Match {
    std::uint16_t distance{}, length{}, candidates_examined{}, bytes_compared{};
    bool operator==(const Match&) const noexcept = default;
};
struct Effort {
    std::uint32_t max_candidates{}, max_byte_comparisons{};
    bool operator==(const Effort&) const noexcept = default;
};
inline constexpr Effort ordinary_effort{256U, 12288U};
struct GraphWork {
    std::uint64_t candidates{}, comparisons{};
    std::size_t named_bytes{};
};
struct Graph {
    std::vector<Match> rows;
    GraphWork work{};
};
struct MatchAdmission {
    std::size_t named_bytes{};
    std::uint64_t max_candidates{}, max_comparisons{};
};
struct Phrase {
    std::uint32_t start{}, distance{}, length{};
    bool operator==(const Phrase&) const noexcept = default;
};
struct Plan {
    std::vector<Phrase> phrases;
    std::size_t raw_lane_price{}, named_bytes{};
    std::uint64_t graph_verified_bytes{};
};
struct ParseAdmission {
    std::size_t named_bytes{};
    std::uint64_t max_verified_bytes{};
};
struct LaneAdmission {
    std::size_t named_bytes{};
    std::uint64_t max_verify_bytes{};
};
static_assert(sizeof(Match) == 8U && sizeof(Phrase) == 12U);
namespace detail {
inline constexpr std::uint32_t unavailable = (std::numeric_limits<std::uint32_t>::max)();
inline constexpr std::size_t arity = 16U, levels_max = 6U;
[[nodiscard]] inline unsigned octet(Byte v) noexcept {
    return std::to_integer<unsigned>(v);
}
[[nodiscard]] inline bool extent(std::size_t n) noexcept {
    return n > 0U && n <= kMaxWindow;
}
[[nodiscard]] inline std::size_t run_width(std::size_t v) {
    require(v <= kMaxWindow, Fault::control_extent);
    return v < 128U ? 1U : (v < 16384U ? 2U : 3U);
}
template <class T> inline void exact_vector(const std::vector<T>& v) {
    require(v.size() == v.capacity(), Fault::capacity);
}
struct Key {
    std::uint32_t prefix{}, ordinal{};
};
static_assert(sizeof(Key) == 8U);
[[nodiscard]] inline std::uint32_t prefix(View source, std::size_t pos) noexcept {
    // Big-endian key equality is sufficient; different-key order is irrelevant.
    std::uint32_t value = 0U;
    for (std::size_t i = 0U; i < kMinMatch; ++i)
        value = (value << 8U) | std::to_integer<std::uint32_t>(source[pos + i]);
    return value;
}
[[nodiscard]] inline std::vector<std::uint32_t> previous(View source) {
    const auto n = source.size();
    std::vector<Key> keys(n >= kMinMatch ? n - kMinMatch + 1U : 0U);
    std::vector<std::uint32_t> prior(n, unavailable);
    exact_vector(keys);
    exact_vector(prior);
    for (std::size_t i = 0U; i < keys.size(); ++i)
        keys[i] = {prefix(source, i), static_cast<std::uint32_t>(i)};
    std::sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) {
        return a.prefix < b.prefix || (a.prefix == b.prefix && a.ordinal < b.ordinal);
    });
    for (std::size_t i = 1U; i < keys.size(); ++i)
        if (keys[i].prefix == keys[i - 1U].prefix)
            prior[keys[i].ordinal] = keys[i - 1U].ordinal;
    return prior;
}
[[nodiscard]] inline std::size_t extension(View source, std::size_t at, std::size_t from, std::size_t limit,
                                           std::uint32_t& charged) noexcept {
    std::size_t matched = kMinMatch;
    while (limit - matched >= 4U && ordinary_effort.max_byte_comparisons - charged >= 4U) {
        std::size_t unequal = 4U;
        for (std::size_t i = 0U; i < 4U; ++i)
            if (source[at + matched + i] != source[from + matched + i] && unequal == 4U)
                unequal = i;
        charged += 4U;
        matched += unequal;
        if (unequal != 4U)
            return matched;
    }
    while (matched < limit && charged < ordinary_effort.max_byte_comparisons) {
        ++charged;
        if (source[at + matched] != source[from + matched])
            return matched;
        ++matched;
    }
    return matched;
}
[[nodiscard]] inline Match row(View source, std::span<const std::uint32_t> chain, std::size_t at) {
    const auto limit = (std::min)(kMaxMatch, source.size() - at);
    std::size_t best = 0U, distance = 0U;
    std::uint32_t examined = 0U, charged = 0U;
    auto current = chain[at];
    while (limit >= kMinMatch && current != unavailable && best < limit && examined < ordinary_effort.max_candidates &&
           charged < ordinary_effort.max_byte_comparisons) {
        require(current < at, Fault::graph_shape);
        const auto from = static_cast<std::size_t>(current);
        ++examined;
        bool try_match = true;
        if (best >= kMinMatch) {
            ++charged;
            try_match = source[at + best] == source[from + best];
        }
        if (try_match) {
            const auto length = extension(source, at, from, limit, charged);
            if (length > best) {
                best = length;
                distance = at - from;
            }
        }
        const auto next = chain[from];
        require(next == unavailable || next < current, Fault::graph_shape);
        current = next;
    }
    require(examined <= ordinary_effort.max_candidates && charged <= ordinary_effort.max_byte_comparisons,
            Fault::graph_work);
    return {static_cast<std::uint16_t>(distance), static_cast<std::uint16_t>(best),
            static_cast<std::uint16_t>(examined), static_cast<std::uint16_t>(charged)};
}
[[nodiscard]] inline std::uint64_t verify_geometry(View source, std::span<const Match> rows, std::uint64_t cap) {
    require(extent(source.size()) && rows.size() == source.size(), Fault::graph_extent);
    require(cap <= verify_max, Fault::graph_budget);
    std::uint64_t bytes = 0U;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& m = rows[i];
        if (m.length == 0U)
            require(m.distance == 0U, Fault::graph_unmatched);
        else {
            require(m.distance > 0U && m.distance <= i && m.length >= kMinMatch &&
                        m.length <= (std::min)(kMaxMatch, source.size() - i),
                    Fault::graph_shape);
            bytes += m.length;
        }
    }
    require(bytes <= cap, Fault::graph_budget);
    return bytes;
}
inline void verify_source_bytes(View source, std::span<const Match> rows) {
    // Internal body: complete geometry and logical budget were already admitted.
    for (std::size_t i = 0U; i < rows.size(); ++i)
        for (std::size_t j = 0U; j < rows[i].length; ++j)
            require(source[i + j] == source[i - rows[i].distance + j], Fault::graph_source);
}
[[nodiscard]] inline std::uint64_t verify(View source, std::span<const Match> rows, std::uint64_t cap) {
    const auto bytes = verify_geometry(source, rows, cap);
    verify_source_bytes(source, rows);
    return bytes;
}
struct Cell {
    std::uint32_t price{unavailable}, ordinal{};
};
static_assert(sizeof(Cell) == 8U);
[[nodiscard]] inline Cell minimum(Cell a, Cell b, bool later) noexcept {
    if (a.price != b.price)
        return a.price < b.price ? a : b;
    if (a.price == unavailable)
        return a;
    return (later ? a.ordinal >= b.ordinal : a.ordinal <= b.ordinal) ? a : b;
}
[[nodiscard]] inline constexpr std::size_t cell_count(std::size_t n) noexcept {
    std::size_t sum = 0U;
    for (;;) {
        sum += n;
        if (n == 1U)
            return sum;
        n = (n + arity - 1U) / arity;
    }
}
static_assert(kMaxWindow + 1U == 65537U && cell_count(kMaxWindow + 1U) == 69911U);
class Minima final {
  public:
    Minima(std::size_t n, bool later) : extent_(n), later_(later) {
        require(n > 0U && n <= kMaxWindow + 1U, Fault::plan_range);
        for (;;) {
            require(levels_ < table_.size(), Fault::plan_range);
            table_[levels_] = std::vector<Cell>(n);
            exact_vector(table_[levels_]);
            ++levels_;
            if (n == 1U)
                break;
            n = (n + arity - 1U) / arity;
        }
    }
    void set(std::size_t at, std::uint32_t price) {
        require(at < extent_ && price < unavailable, Fault::plan_range);
        table_[0U][at] = {price, static_cast<std::uint32_t>(at)};
        for (std::size_t level = 1U; level < levels_; ++level) {
            at /= arity;
            const auto& below = table_[level - 1U];
            Cell best{};
            const auto end = (std::min)(below.size(), arity * (at + 1U));
            for (std::size_t child = arity * at; child < end; ++child)
                best = minimum(best, below[child], later_);
            table_[level][at] = best;
        }
    }
    [[nodiscard]] Cell query(std::size_t first, std::size_t last) const {
        require(first < last && last <= extent_, Fault::plan_range);
        Cell result{};
        while (first < last) {
            std::size_t step = 1U, level = 0U;
            while (level + 1U < levels_ && step <= (last - first) / arity && first % (step * arity) == 0U) {
                step *= arity;
                ++level;
            }
            result = minimum(result, table_[level][first / step], later_);
            first += step;
        }
        return result;
    }

  private:
    std::array<std::vector<Cell>, levels_max> table_{};
    std::size_t extent_{}, levels_{};
    bool later_{};
};
static_assert(2U * sizeof(Minima) + 2U * sizeof(std::vector<std::uint32_t>) + sizeof(Plan) <= 8192U);
[[nodiscard]] inline std::uint32_t cost32(std::size_t value) {
    require(value < unavailable, Fault::plan_price);
    return static_cast<std::uint32_t>(value);
}
struct Choices {
    std::vector<std::uint32_t> start, length;
    std::size_t price{};
};
[[nodiscard]] inline Choices optimize(std::size_t n, std::span<const Match> rows) {
    Minima suffix(n + 1U, true), starts(n + 1U, false);
    Choices selected{std::vector<std::uint32_t>(n, static_cast<std::uint32_t>(n)), std::vector<std::uint32_t>(n), 0U};
    exact_vector(selected.start);
    exact_vector(selected.length);
    suffix.set(n, 1U);
    constexpr std::array<std::size_t, 4U> breaks{0U, 128U, 16384U, kMaxWindow + 1U};
    for (std::size_t i = n; i != 0U;) {
        --i;
        const auto length = static_cast<std::size_t>(rows[i].length);
        if (length != 0U) {
            const auto chosen = suffix.query(i + kMinMatch, i + length + 1U);
            require(chosen.price != unavailable && chosen.ordinal > i, Fault::plan_price);
            selected.length[i] = static_cast<std::uint32_t>(chosen.ordinal - i);
            starts.set(i, cost32(i + 4U + chosen.price));
        }
        auto best = n - i + run_width(n - i);
        for (std::size_t band = 0U; band + 1U < breaks.size(); ++band) {
            const auto low = i + breaks[band], high = (std::min)(n, i + breaks[band + 1U]);
            if (low >= high)
                continue;
            const auto chosen = starts.query(low, high);
            if (chosen.price == unavailable)
                continue;
            require(chosen.ordinal >= low && chosen.ordinal < high && chosen.price >= i, Fault::plan_price);
            const auto value = static_cast<std::size_t>(chosen.price) - i + band + 1U;
            if (value < best) {
                best = value;
                selected.start[i] = chosen.ordinal;
            }
        }
        suffix.set(i, cost32(best));
    }
    selected.price = suffix.query(0U, 1U).price;
    return selected;
}
[[nodiscard]] inline std::size_t emit_run(Mutable out, std::size_t at, std::size_t value) {
    const auto count = run_width(value);
    require(at <= out.size() && count <= out.size() - at, Fault::lane_geometry);
    for (std::size_t i = 0U; i < count; ++i) {
        const auto v = value % 128U;
        value /= 128U;
        out[at++] = static_cast<Byte>(v + (value != 0U ? 128U : 0U));
    }
    require(value == 0U, Fault::control_extent);
    return at;
}
[[nodiscard]] inline std::size_t read_run(View data, std::size_t& at) {
    std::size_t value = 0U, scale = 1U;
    for (std::size_t i = 0U; i < 3U; ++i) {
        require(at < data.size(), Fault::control_truncated);
        const auto b = octet(data[at++]);
        value += (b & 127U) * scale;
        if ((b & 128U) == 0U) {
            require(value <= kMaxWindow && run_width(value) == i + 1U, Fault::control_canonical);
            return value;
        }
        scale *= 128U;
    }
    throw Refusal(Fault::control_extent);
}
inline void put_plane(Mutable lane, std::size_t c, std::size_t i, std::size_t v) {
    require(i < c && lane.size() == 2U * c && v <= 65535U, Fault::lane_geometry);
    lane[i] = static_cast<Byte>(v % 256U);
    lane[c + i] = static_cast<Byte>(v / 256U);
}
[[nodiscard]] inline std::size_t get_plane(View lane, std::size_t c, std::size_t i) noexcept {
    return octet(lane[i]) + 256U * octet(lane[c + i]);
}
struct LaneSizes {
    std::size_t controls{}, literals{}, verified{}, total{};
};
[[nodiscard]] inline LaneSizes sizes(View source, const Plan& plan, LaneAdmission limits) {
    const auto n = source.size(), c = plan.phrases.size();
    require(extent(n) && c <= n / kMinMatch, Fault::lane_geometry);
    LaneSizes s{};
    std::size_t p = 0U;
    for (const auto& f : plan.phrases) {
        require(f.start >= p && f.start < n && f.distance > 0U && f.distance <= f.start && f.distance <= kMaxMatch &&
                    f.length >= kMinMatch && f.length <= (std::min)(kMaxMatch, n - f.start),
                Fault::lane_plan);
        const auto run = f.start - p;
        s.controls += run_width(run);
        s.literals += run;
        s.verified += f.length;
        p = static_cast<std::size_t>(f.start) + f.length;
    }
    s.controls += run_width(n - p);
    s.literals += n - p;
    s.total = s.controls + s.literals + 4U * c;
    require(s.total == plan.raw_lane_price && s.total <= n + 3U * c + 3U, Fault::lane_price);
    require(limits.max_verify_bytes <= kMaxWindow && s.verified <= limits.max_verify_bytes &&
                s.total + sizeof(Lanes) <= limits.named_bytes,
            Fault::lane_budget);
    for (const auto& f : plan.phrases)
        for (std::size_t j = 0U; j < f.length; ++j)
            require(source[f.start + j] == source[f.start - f.distance + j], Fault::lane_source);
    return s;
}
inline void lane_geometry(std::size_t n, std::size_t c, const Lanes& lanes) {
    require(extent(n) && c <= n / kMinMatch, Fault::lane_geometry);
    require(lanes[0U].size() >= c + 1U && lanes[0U].size() <= 3U * (c + 1U) && lanes[1U].size() == 2U * c &&
                lanes[2U].size() == 2U * c && lanes[3U].size() <= n - kMinMatch * c,
            Fault::lane_geometry);
    std::size_t total = 0U;
    for (const auto& v : lanes) {
        require(v.size() <= kMaxWindow && v.size() <= n + 3U * c + 3U - total, Fault::lane_geometry);
        total += v.size();
    }
}
inline void restore(std::size_t n, std::size_t c, const Lanes& lanes, Mutable output) {
    std::size_t p = 0U, ctrl = 0U, lit = 0U;
    for (std::size_t i = 0U; i <= c; ++i) {
        const auto run = read_run(lanes[0U], ctrl);
        require(run <= n - p && run <= lanes[3U].size() - lit, Fault::lane_literal);
        if (!output.empty())
            for (std::size_t j = 0U; j < run; ++j)
                output[p + j] = lanes[3U][lit + j];
        p += run;
        lit += run;
        if (i == c)
            break;
        const auto d = 1U + get_plane(lanes[1U], c, i), length = kMinMatch + get_plane(lanes[2U], c, i);
        require(d <= (std::min)(p, kMaxMatch) && length <= (std::min)(n - p, kMaxMatch), Fault::lane_match);
        if (!output.empty())
            for (std::size_t j = 0U; j < length; ++j)
                output[p + j] = output[p - d + j];
        p += length;
    }
    require(p == n && ctrl == lanes[0U].size() && lit == lanes[3U].size(), Fault::lane_terminal);
}
}  // namespace detail
[[nodiscard]] inline Graph discover(View source, Effort effort, MatchAdmission admitted) {
    const auto n = source.size();
    require(detail::extent(n), Fault::graph_extent);
    require(effort == ordinary_effort, Fault::graph_effort);
    const auto named = n * (sizeof(detail::Key) + sizeof(std::uint32_t) + sizeof(Match)) + sizeof(Graph) +
                       sizeof(std::vector<detail::Key>) + sizeof(std::vector<std::uint32_t>);
    const auto max_candidates = static_cast<std::uint64_t>(n) * effort.max_candidates,
               max_comparisons = static_cast<std::uint64_t>(n) * effort.max_byte_comparisons;
    require(named <= graph_named_max && named <= admitted.named_bytes && max_candidates <= admitted.max_candidates &&
                max_comparisons <= admitted.max_comparisons,
            Fault::graph_budget);
    const auto chain = detail::previous(source);
    Graph result{std::vector<Match>(n), {0U, 0U, named}};
    detail::exact_vector(result.rows);
    for (std::size_t i = 0U; i < n; ++i) {
        result.rows[i] = detail::row(source, chain, i);
        result.work.candidates += result.rows[i].candidates_examined;
        result.work.comparisons += result.rows[i].bytes_compared;
    }
    require(result.work.candidates <= max_candidates && result.work.comparisons <= max_comparisons, Fault::graph_work);
    return result;
}
namespace detail {
// The fixed default and separate exact development proof share only this
// post-admission Plan construction. No runtime-selected provider.
template <class Proof>
[[nodiscard]] inline Plan plan_with_proof(View source, std::span<const Match> rows, ParseAdmission admitted,
                                          Proof proof) {
    const auto n = source.size();
    require(detail::extent(n) && rows.size() == n, Fault::graph_extent);
    const auto named = 2U * detail::cell_count(n + 1U) * sizeof(detail::Cell) + 2U * n * sizeof(std::uint32_t) +
                       (n / kMinMatch) * sizeof(Phrase) + 8192U;
    require(named <= plan_named_max && named <= admitted.named_bytes, Fault::plan_budget);
    const auto verified = proof(source, rows, admitted.max_verified_bytes);
    const auto selected = detail::optimize(n, rows);
    Plan result{{}, selected.price, named, verified};
    result.phrases.reserve(n / kMinMatch);
    require(result.phrases.capacity() <= n / kMinMatch, Fault::capacity);
    std::size_t p = 0U, price = 0U;
    while (p < n && selected.start[p] != n) {
        const auto j = static_cast<std::size_t>(selected.start[p]), l = static_cast<std::size_t>(selected.length[j]);
        require(j >= p && j < n && l >= kMinMatch && l <= rows[j].length, Fault::plan_price);
        price += j - p + detail::run_width(j - p) + 4U;
        result.phrases.push_back({static_cast<std::uint32_t>(j), rows[j].distance, static_cast<std::uint32_t>(l)});
        p = j + l;
    }
    price += n - p + detail::run_width(n - p);
    require(price == result.raw_lane_price && result.phrases.size() <= n / kMinMatch, Fault::plan_price);
    return result;
}
}  // namespace detail
[[nodiscard]] inline Plan minimum_raw_lane_plan(View source, std::span<const Match> rows, ParseAdmission admitted) {
    return detail::plan_with_proof(source, rows, admitted, detail::verify);
}
[[nodiscard]] inline Lanes pack_raw_lanes(View source, const Plan& plan, LaneAdmission admitted) {
    const auto s = detail::sizes(source, plan, admitted);
    const auto c = plan.phrases.size();
    Lanes lanes{Bytes(s.controls), Bytes(2U * c), Bytes(2U * c), Bytes(s.literals)};
    for (const auto& v : lanes)
        detail::exact_vector(v);
    std::size_t p = 0U, ctrl = 0U, lit = 0U, index = 0U;
    for (const auto& f : plan.phrases) {
        ctrl = detail::emit_run(lanes[0U], ctrl, f.start - p);
        for (; p < f.start; ++p)
            lanes[3U][lit++] = source[p];
        detail::put_plane(lanes[1U], c, index, f.distance - 1U);
        detail::put_plane(lanes[2U], c, index, f.length - kMinMatch);
        p = static_cast<std::size_t>(f.start) + f.length;
        ++index;
    }
    ctrl = detail::emit_run(lanes[0U], ctrl, source.size() - p);
    for (; p < source.size(); ++p)
        lanes[3U][lit++] = source[p];
    require(ctrl == s.controls && lit == s.literals && index == c, Fault::lane_terminal);
    detail::lane_geometry(source.size(), c, lanes);
    return lanes;
}
[[nodiscard]] inline Bytes decode_raw_lanes(std::size_t n, std::size_t c, const Lanes& lanes, std::size_t budget) {
    require(n <= budget && budget <= kMaxWindow, Fault::lane_geometry);
    detail::lane_geometry(n, c, lanes);
    detail::restore(n, c, lanes, {});
    Bytes result(n);
    detail::exact_vector(result);
    detail::restore(n, c, lanes, result);
    return result;
}
}  // namespace flitz::research::owned_phrase

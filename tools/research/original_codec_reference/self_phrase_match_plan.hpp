#pragma once

#include "gpu/dictionary_matcher.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// Original independent-window private reference. Match discovery reuses the
// existing first-party nearest-prefix Neutron graph semantics, not its legacy
// LZ4 token wire. This private graph uses the Neutron full match cap at each
// fixed effort (the existing ordinary product graph may use a smaller cap).
// No native kind, production writer, or device path assigned.
namespace flitzzip::research::self_phrase {
using Match = flitzzip::dictionary::Match;
using Effort = flitzzip::dictionary::Effort;
inline constexpr std::size_t kMaxWindow = 65536U;
inline constexpr std::size_t kMinMatch = 4U;
inline constexpr std::size_t kMaxMatch = 65535U;
inline constexpr std::uint32_t kNoPrevious = std::numeric_limits<std::uint32_t>::max();
inline constexpr std::array<Effort, 9U> kEfforts{{{1U, 192U},
                                                  {2U, 256U},
                                                  {4U, 384U},
                                                  {8U, 512U},
                                                  {16U, 768U},
                                                  {32U, 1536U},
                                                  {64U, 3072U},
                                                  {128U, 6144U},
                                                  {256U, 12288U}}};
inline constexpr Effort kHighNeutron{1024U, 65535U};
static_assert(sizeof(Match) == 8U);

inline void need(bool passed, const char* message) {
    if (!passed)
        throw std::runtime_error(message);
}
[[nodiscard]] inline bool same_effort(Effort left, Effort right) noexcept {
    return left.max_candidates == right.max_candidates && left.max_byte_comparisons == right.max_byte_comparisons;
}
[[nodiscard]] inline std::size_t varint_size(std::size_t value) {
    need(value <= kMaxWindow, "literal run extent");
    return value < 128U ? 1U : value < 16384U ? 2U : 3U;
}
struct MatchWork {
    std::uint64_t candidates{}, comparisons{};
    std::size_t named_bytes{};
};
struct Graph {
    std::vector<Match> rows;
    MatchWork work;
};
struct MatchAdmission {
    std::size_t named_bytes{};
    std::uint64_t max_candidates{}, max_comparisons{};
};

namespace detail {
[[nodiscard]] inline std::uint32_t read_prefix(std::span<const std::byte> source, std::size_t position) {
    std::uint32_t word = 0U;
    for (unsigned byte = 0U; byte < 4U; ++byte)
        word |= std::to_integer<std::uint32_t>(source[position + byte]) << (8U * byte);
    return word;
}
[[nodiscard]] inline std::size_t first_difference(std::span<const std::byte> source, std::size_t left,
                                                  std::size_t right, std::size_t width) {
    // All width byte sites are compared, and the earliest mismatch returned.
    // The logical charge is the original word-load charge, not elapsed time.
    auto first = width;
    for (std::size_t i = 0U; i < width; ++i) {
        if (source[left + i] != source[right + i] && first == width)
            first = i;
    }
    return first;
}
[[nodiscard]] inline std::size_t extend(std::span<const std::byte> source, std::size_t position, std::size_t candidate,
                                        std::size_t limit, Effort effort, std::uint32_t& compared) {
    auto length = kMinMatch;
    if (effort.max_candidates == 1U) {
        while (limit - length >= 8U && effort.max_byte_comparisons - compared >= 8U) {
            const auto first = first_difference(source, position + length, candidate + length, 8U);
            compared += 8U;
            length += first;
            if (first != 8U)
                return length;
        }
    }
    while (limit - length >= 4U && effort.max_byte_comparisons - compared >= 4U) {
        const auto first = first_difference(source, position + length, candidate + length, 4U);
        compared += 4U;
        length += first;
        if (first != 4U)
            return length;
    }
    while (length < limit && compared < effort.max_byte_comparisons) {
        ++compared;
        if (source[position + length] != source[candidate + length])
            break;
        ++length;
    }
    return length;
}
[[nodiscard]] inline Match search(std::span<const std::byte> source, std::span<const std::uint32_t> previous,
                                  std::size_t pos, Effort effort) {
    Match best{};
    if (source.size() - pos < kMinMatch)
        return best;
    const auto limit = std::min(kMaxMatch, source.size() - pos);
    auto candidate = previous[pos];
    auto count = std::uint32_t{0U};
    auto compared = std::uint32_t{0U};
    while (candidate != kNoPrevious && candidate < pos && best.length < limit && count < effort.max_candidates &&
           compared < effort.max_byte_comparisons) {
        ++count;
        bool can_improve = true;
        if (best.length >= kMinMatch) {
            ++compared;
            can_improve = source[static_cast<std::size_t>(candidate) + best.length] == source[pos + best.length];
        }
        if (can_improve) {
            const auto length = extend(source, pos, candidate, limit, effort, compared);
            if (length > best.length) {
                best.distance = static_cast<std::uint16_t>(pos - candidate);
                best.length = static_cast<std::uint16_t>(length);
            }
        }
        const auto next = previous[candidate];
        need(next == kNoPrevious || next < candidate, "acyclic exact predecessor");
        candidate = next;
    }
    need(count <= effort.max_candidates && compared <= effort.max_byte_comparisons, "exact match work charge");
    best.candidates_examined = static_cast<std::uint16_t>(count);
    best.bytes_compared = static_cast<std::uint16_t>(compared);
    return best;
}
}  // namespace detail

[[nodiscard]] inline Graph discover(std::span<const std::byte> source, Effort effort, MatchAdmission admitted) {
    const auto n = source.size();
    need(n != 0U && n <= kMaxWindow, "nonempty independent window");
    need(same_effort(effort, kHighNeutron) ||
             std::any_of(kEfforts.begin(), kEfforts.end(), [effort](Effort e) { return same_effort(e, effort); }),
         "fixed historical effort roster");
    // Up-front conservative logical allocation and maximum operation charge.
    // Vector capacity/allocator/runtime overhead are not measured RSS.
    const auto named = n * (sizeof(std::uint64_t) + sizeof(std::uint32_t) + sizeof(Match)) + sizeof(Graph) +
                       sizeof(std::vector<std::uint64_t>) + sizeof(std::vector<std::uint32_t>);
    const auto candidate_bound = static_cast<std::uint64_t>(n) * effort.max_candidates;
    const auto compare_bound = static_cast<std::uint64_t>(n) * effort.max_byte_comparisons;
    need(named <= admitted.named_bytes && candidate_bound <= admitted.max_candidates &&
             compare_bound <= admitted.max_comparisons,
         "complete match discovery admission");
    std::vector<std::uint64_t> keys;
    keys.reserve(n);
    std::vector<std::uint32_t> previous(n, kNoPrevious);
    for (std::size_t pos = 0U; pos + kMinMatch <= n; ++pos) {
        const auto key = (static_cast<std::uint64_t>(detail::read_prefix(source, pos)) << 16U) | pos;
        keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    for (std::size_t i = 1U; i < keys.size(); ++i) {
        if ((keys[i - 1U] >> 16U) == (keys[i] >> 16U)) {
            const auto current = static_cast<std::uint32_t>(keys[i] & 65535U);
            const auto prior = static_cast<std::uint32_t>(keys[i - 1U] & 65535U);
            need(prior < current && current < n, "nearest earlier exact prefix");
            previous[current] = prior;
        }
    }
    Graph graph{std::vector<Match>(n), MatchWork{0U, 0U, named}};
    for (std::size_t pos = 0U; pos < n; ++pos) {
        auto row = detail::search(source, previous, pos, effort);
        graph.work.candidates += row.candidates_examined;
        graph.work.comparisons += row.bytes_compared;
        graph.rows[pos] = row;
    }
    need(graph.work.candidates <= candidate_bound && graph.work.comparisons <= compare_bound,
         "complete pre-admitted match work");
    return graph;
}

struct Phrase {
    std::uint32_t start{}, distance{}, length{};
    friend bool operator==(const Phrase&, const Phrase&) = default;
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

namespace detail {
inline constexpr std::uint32_t kInfinity = std::numeric_limits<std::uint32_t>::max();
struct Best {
    std::uint32_t price{kInfinity}, ordinal{};
};
[[nodiscard]] inline Best lesser(Best a, Best b, bool later_tie) noexcept {
    if (a.price != b.price)
        return a.price < b.price ? a : b;
    if (a.price == kInfinity)
        return a;
    return (later_tie ? a.ordinal >= b.ordinal : a.ordinal <= b.ordinal) ? a : b;
}
[[nodiscard]] inline std::size_t base_for(std::size_t extent) {
    need(extent != 0U && extent <= kMaxWindow + 1U, "tree extent");
    auto base = std::size_t{1U};
    while (base < extent)
        base *= 2U;
    return base;
}
class Tree {
  public:
    Tree(std::size_t extent, bool later_tie)
        : extent_(extent), base_(base_for(extent)), later_tie_(later_tie), rows_(2U * base_) {}
    void set(std::size_t index, Best value) {
        need(index < extent_, "tree update extent");
        auto pos = index + base_;
        rows_[pos] = value;
        while (pos > 1U) {
            pos /= 2U;
            rows_[pos] = lesser(rows_[2U * pos], rows_[2U * pos + 1U], later_tie_);
        }
    }
    [[nodiscard]] Best query(std::size_t first, std::size_t last) const {
        need(first <= last && last <= extent_, "tree query extent");
        auto low = first + base_;
        auto high = last + base_;
        Best answer{};
        while (low < high) {
            if ((low & 1U) != 0U)
                answer = lesser(answer, rows_[low++], later_tie_);
            if ((high & 1U) != 0U)
                answer = lesser(answer, rows_[--high], later_tie_);
            low /= 2U;
            high /= 2U;
        }
        return answer;
    }

  private:
    std::size_t extent_, base_;
    bool later_tie_;
    std::vector<Best> rows_;
};
[[nodiscard]] inline std::uint32_t price32(std::size_t price) {
    // Raw four-lane DP is bounded by the literal-only fallback plus one
    // literal-run header. The match-tree key additionally adds source position.
    need(price < kInfinity, "raw lane price integer admission");
    return static_cast<std::uint32_t>(price);
}
}  // namespace detail

[[nodiscard]] inline Plan minimum_raw_lane_plan(std::span<const std::byte> source, std::span<const Match> rows,
                                                ParseAdmission admitted) {
    const auto n = source.size();
    need(n != 0U && n <= kMaxWindow && rows.size() == n, "fixed match graph window");
    const auto base = detail::base_for(n + 1U);
    const auto named = 4U * base * sizeof(detail::Best) + 2U * n * sizeof(std::uint32_t) +
                       (n / kMinMatch) * sizeof(Phrase) + 2U * sizeof(detail::Tree) +
                       2U * sizeof(std::vector<std::uint32_t>) + sizeof(Plan);
    // A caller-supplied graph is independently reverified against identical
    // immutable source bytes. Sum all verification work before allocation.
    std::uint64_t verified = 0U;
    for (std::size_t j = 0U; j < n; ++j) {
        const auto& row = rows[j];
        if (row.length == 0U) {
            need(row.distance == 0U, "canonical unmatched row");
        } else {
            need(row.distance != 0U && row.distance <= j && row.length >= kMinMatch && row.length <= n - j,
                 "verified prior phrase extent");
            verified += row.length;
        }
    }
    need(named <= admitted.named_bytes && verified <= admitted.max_verified_bytes,
         "complete graph verification and parse admission");
    for (std::size_t j = 0U; j < n; ++j) {
        const auto& row = rows[j];
        for (std::size_t k = 0U; k < row.length; ++k)
            need(source[j + k] == source[j - row.distance + k], "exact graph source byte identity");
    }
    detail::Tree suffix(n + 1U, true);
    detail::Tree starts(n + 1U, false);
    std::vector<std::uint32_t> chosen_start(n, static_cast<std::uint32_t>(n));
    std::vector<std::uint32_t> match_length(n, 0U);
    suffix.set(n, {1U, static_cast<std::uint32_t>(n)});
    constexpr std::array<std::size_t, 3U> cuts{0U, 128U, 16384U};
    for (std::size_t i = n; i-- != 0U;) {
        if (rows[i].length != 0U) {
            // Fixed match-start distance/length lanes cost four raw bytes;
            // the earliest source predecessor is already fixed by the graph.
            const auto choice = suffix.query(i + kMinMatch, i + rows[i].length + 1U);
            need(choice.price != detail::kInfinity && choice.ordinal > i, "complete suffix match choice");
            match_length[i] = static_cast<std::uint32_t>(choice.ordinal - i);
            starts.set(
                i, {detail::price32(static_cast<std::size_t>(choice.price) + 4U + i), static_cast<std::uint32_t>(i)});
        }
        auto best = n - i + varint_size(n - i);
        for (std::size_t r = 0U; r < cuts.size(); ++r) {
            if (cuts[r] >= n - i)
                continue;
            const auto first = i + cuts[r];
            const auto last = r + 1U == cuts.size() ? n : std::min(n, i + cuts[r + 1U]);
            const auto choice = starts.query(first, last);
            if (choice.price == detail::kInfinity)
                continue;
            need(choice.ordinal >= first && choice.ordinal < last && choice.price >= i,
                 "complete literal-run match choice");
            const auto price = static_cast<std::size_t>(choice.price) - i + r + 1U;
            // The terminal choice wins ties; the ranges are strictly earlier
            // to later, with earliest match start and longest-prefix suffix ties.
            if (price < best) {
                best = price;
                chosen_start[i] = choice.ordinal;
            }
        }
        suffix.set(i, {detail::price32(best), static_cast<std::uint32_t>(i)});
    }
    Plan plan{{}, suffix.query(0U, 1U).price, named, verified};
    plan.phrases.reserve(n / kMinMatch);
    auto pos = std::size_t{0U};
    auto actual_price = std::size_t{0U};
    while (pos < n && chosen_start[pos] != n) {
        const auto start = static_cast<std::size_t>(chosen_start[pos]);
        need(start >= pos && start < n && match_length[start] >= kMinMatch && match_length[start] <= rows[start].length,
             "complete deterministic phrase choice");
        const auto run = start - pos;
        actual_price += run + varint_size(run) + 4U;
        plan.phrases.push_back({static_cast<std::uint32_t>(start), rows[start].distance, match_length[start]});
        pos = start + match_length[start];
    }
    actual_price += n - pos + varint_size(n - pos);
    need(plan.phrases.size() <= n / kMinMatch && actual_price == plan.raw_lane_price,
         "exact minimum raw four-lane price");
    return plan;
}

}  // namespace flitzzip::research::self_phrase

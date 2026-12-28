#pragma once
// Original separate CR-JR complete successor carrier. Explicit research only.
#if !defined(FLITZ_RAM_CLEAN_PHRASE_PROFILE) || FLITZ_RAM_CLEAN_PHRASE_PROFILE != 1
#error Explicit original clean phrase profile required for CR-JR complete research
#endif
#include "cr_joint_residual_reference.hpp"
#include "cr_joint_tail_frame.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>

namespace flitz::research::cr_joint_residual_frame {
namespace jr = flitz::research::cr_joint_residual;
namespace js = flitz::research::cr_joint_schedule;
namespace jl = flitz::research::cr_joint_literal_frame;
namespace jt = flitz::research::cr_joint_tail_frame;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace atom = flitz::research::selected_phrase_dependencies::wire;
using jl::Admission;
using js::Bytes;
using js::View;
inline constexpr std::size_t maximum = 65536U, outer = 64U, named = 9803580U;
static_assert(named == jt::named + jr::named_bytes + js::named_bytes + 6U * maximum + 8192U);
enum class Variant : std::uint8_t { literal, tail };
enum class Fault : std::uint8_t {
    magic,
    geometry,
    budget,
    crc,
    partition,
    row,
    schedule_bits,
    schedule_coverage,
    schedule_canonical,
    schedule_component,
    old_schedule,
    price,
    prior_frame,
    plan,
    canonical,
    cancelled
};
class Hold final : public std::runtime_error {
  public:
    explicit Hold(Fault why) : std::runtime_error("private CR-JR frame refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
using PriorWork = std::variant<jl::Work, jt::Work>;
struct Work {
    Variant variant{};
    jr::Work residual{};
    js::Work old_schedule{};
    PriorWork prior{};
    std::size_t old_row{}, new_row{}, old_complete{}, new_complete{};
    std::uint32_t old_bits{}, new_bits{};
    bool operator==(const Work&) const = default;
};
struct Restored {
    Bytes bytes, distance_plane;
    Work work{};
    std::size_t rank_resolution_probes{};
};
struct Candidate {
    Bytes body;
    Work work{};
    std::size_t rank_resolution_probes{};
};
namespace detail {
inline constexpr std::array<std::byte, 8U> old_literal{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                       std::byte{'J'}, std::byte{'L'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::array<std::byte, 8U> old_tail{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                    std::byte{'J'}, std::byte{'T'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::array<std::byte, 8U> new_literal{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                       std::byte{'J'}, std::byte{'R'}, std::byte{'1'}, std::byte{'1'}};
inline constexpr std::array<std::byte, 8U> new_tail{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                    std::byte{'J'}, std::byte{'R'}, std::byte{'2'}, std::byte{'1'}};
inline void need(bool v, Fault f) {
    if (!v)
        throw Hold(f);
}
inline void stop(const std::atomic_bool* c) {
    if (c && c->load())
        throw Hold(Fault::cancelled);
}
struct Row {
    std::size_t logical{}, stored{};
    std::uint32_t bits{}, mode{};
    View body{};
};
struct Layout {
    Variant variant{};
    std::size_t n{}, c{}, m{}, count{}, fixed{};
    std::array<Row, 4U> rows{};
};
inline View marker(Variant v, bool successor) {
    if (v == Variant::literal)
        return successor ? View(new_literal) : View(old_literal);
    return successor ? View(new_tail) : View(old_tail);
}
inline std::size_t fixed(Variant v) {
    return v == Variant::literal ? 92U : 76U;
}
inline Layout parse(View body, bool successor, std::size_t budget, std::size_t output) {
    need(budget >= named && output <= maximum, Fault::budget);
    need(body.size() >= 8U, Fault::magic);
    Layout a{};
    if (std::ranges::equal(body.first(8U), marker(Variant::literal, successor)))
        a.variant = Variant::literal;
    else if (std::ranges::equal(body.first(8U), marker(Variant::tail, successor)))
        a.variant = Variant::tail;
    else
        throw Hold(Fault::magic);
    a.count = a.variant == Variant::literal ? 4U : 3U;
    a.fixed = fixed(a.variant);
    need(body.size() >= a.fixed, Fault::magic);
    a.n = atom::get(body, 8U, 4U);
    a.c = atom::get(body, 12U, 4U);
    need(a.n >= 5U && a.n <= maximum && a.c >= 1U && a.c <= jr::max_count && 4U * a.c < a.n && body.size() < a.n &&
             atom::get(body, 16U, 4U) == a.count && atom::get(body, 20U, 4U) == 0U,
         Fault::geometry);
    need(a.n <= output, Fault::budget);
    const auto end = body.size() - 4U;
    need(atom::get(body, end, 4U) == atom::crc(body.first(end)), Fault::crc);
    auto cursor = a.fixed - 4U;
    for (std::size_t i = 0U; i < a.count; ++i) {
        const auto at = 24U + 16U * i;
        const auto l = static_cast<std::size_t>(atom::get(body, at, 4U)),
                   p = static_cast<std::size_t>(atom::get(body, at + 4U, 4U));
        const auto k = atom::get(body, at + 8U, 4U), mode = atom::get(body, at + 12U, 4U);
        need(cursor <= end && p <= end - cursor, Fault::partition);
        const auto coded = k >= 34U && p > 0U && p == (static_cast<std::size_t>(k) + 7U) / 8U;
        if (i == 0U) {
            need(l == 2U * a.c + 1U && mode == (successor ? 5U : 2U) && coded &&
                     k <= (successor ? 14U * 32U * (2U * a.c - 1U) + 34U : 28U * a.n + 48U),
                 Fault::row);
        } else if (i + 1U == a.count) {
            need(mode == 3U && l >= 1U && l <= a.n - 4U * a.c && p < l && coded && k <= 112U * l + 34U, Fault::row);
            a.m = l;
        } else if (a.variant == Variant::tail)
            need(mode == 4U && l == a.c && coded && k <= 308U * a.c + 34U, Fault::row);
        else {
            need((i == 1U ? l == a.c : l <= (15U * a.c + 7U) / 8U) &&
                     (mode == 0U ? (p == l && k == 0U)
                                 : (mode == 1U && l > 0U && p < l && coded && k <= 112U * l + 34U)),
                 Fault::row);
        }
        a.rows[i] = {l, p, k, mode, body.subspan(cursor, p)};
        cursor += p;
    }
    need(cursor == end, Fault::partition);
    return a;
}
inline void word(Bytes& b, std::size_t v) {
    need(v <= 0xffffffffULL, Fault::geometry);
    atom::put(b, static_cast<std::uint32_t>(v), 4U);
}
inline Bytes assemble(const Layout& l, View schedule, std::uint32_t bits, bool successor, std::size_t total) {
    need(total >= l.fixed && total < l.n && schedule.size() > 0U && schedule.size() <= total - l.fixed, Fault::price);
    auto sum = l.fixed + schedule.size();
    for (std::size_t i = 1U; i < l.count; ++i) {
        need(sum <= total && l.rows[i].stored <= total - sum, Fault::price);
        sum += l.rows[i].stored;
    }
    need(sum == total, Fault::price);
    Bytes b;
    b.reserve(total);
    need(b.capacity() <= total, Fault::budget);
    const auto mg = marker(l.variant, successor);
    b.insert(b.end(), mg.begin(), mg.end());
    for (auto x : std::array<std::size_t, 4U>{l.n, l.c, l.count, 0U})
        word(b, x);
    for (auto x : std::array<std::size_t, 4U>{2U * l.c + 1U, schedule.size(), bits, successor ? 5U : 2U})
        word(b, x);
    for (std::size_t i = 1U; i < l.count; ++i) {
        const auto& r = l.rows[i];
        for (auto x : std::array<std::size_t, 4U>{r.logical, r.stored, r.bits, r.mode})
            word(b, x);
    }
    b.insert(b.end(), schedule.begin(), schedule.end());
    for (std::size_t i = 1U; i < l.count; ++i) {
        const auto& r = l.rows[i];
        b.insert(b.end(), r.body.begin(), r.body.end());
    }
    need(b.size() == total - 4U, Fault::canonical);
    word(b, atom::crc(b));
    need(b.size() == total, Fault::canonical);
    return b;
}
inline Fault schedule_fault(js::Fault f) {
    if (f == js::Fault::cancelled)
        return Fault::cancelled;
    if (f == js::Fault::bits)
        return Fault::schedule_bits;
    if (f == js::Fault::coverage)
        return Fault::schedule_coverage;
    if (f == js::Fault::canonical)
        return Fault::schedule_canonical;
    if (f == js::Fault::budget)
        return Fault::budget;
    return Fault::schedule_component;
}
struct PriorResult {
    Bytes bytes, distance;
    PriorWork work{};
    std::size_t probes{};
};
inline PriorResult restore_prior(Variant v, View old, std::size_t budget, std::size_t output,
                                 const std::atomic_bool* c) {
    try {
        if (v == Variant::literal) {
            auto x = jl::decode(old, budget, output, c);
            return {std::move(x.bytes), std::move(x.distance_plane), std::move(x.work), x.rank_resolution_probes};
        }
        auto x = jt::decode(old, budget, output, c);
        return {std::move(x.bytes), std::move(x.distance_plane), std::move(x.work), x.rank_resolution_probes};
    } catch (const js::Refusal& e) {
        throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::prior_frame);
    } catch (const jt::Hold& e) {
        throw Hold(e.why() == jt::Fault::cancelled ? Fault::cancelled : Fault::prior_frame);
    } catch (const std::bad_alloc&) {
        throw;
    } catch (...) {
        throw Hold(c && c->load() ? Fault::cancelled : Fault::prior_frame);
    }
}
struct Proof {
    Restored restored;
    Bytes predecessor;
};
inline Proof proof(Variant expected, View body, std::size_t budget, std::size_t output, const std::atomic_bool* c) {
    stop(c);
    need(budget >= named && output <= maximum, Fault::budget);
    need((expected == Variant::literal || expected == Variant::tail) && body.size() >= 8U &&
             std::ranges::equal(body.first(8U), marker(expected, true)),
         Fault::magic);
    const auto l = parse(body, true, budget, output);
    need(l.variant == expected, Fault::magic);
    try {
        Work w{};
        w.variant = l.variant;
        Bytes old;
        {
            const auto& row = l.rows[0];
            jr::Decoded s;
            try {
                s = jr::decode({l.n, l.c, l.m}, row.body, row.bits, budget, c);
            } catch (const js::Refusal& e) {
                throw Hold(schedule_fault(e.why()));
            }
            w.residual = s.work;
            w.new_row = row.stored;
            w.new_bits = row.bits;
            w.new_complete = body.size() + outer;
            const auto base = body.size() - row.stored;
            need(base >= l.fixed && base < l.n, Fault::price);
            js::Encoded g;
            try {
                g = js::encode({l.n, l.c, l.m}, s.control, s.length, l.n - 1U - base, budget, c);
            } catch (const js::Refusal& e) {
                throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::old_schedule);
            }
            need(g.retained && g.payload.size() > row.stored && g.payload.size() <= l.n - 1U - base &&
                     g.payload.capacity() <= l.n - 1U - base,
                 Fault::price);
            w.old_schedule = g.work;
            w.old_row = g.payload.size();
            w.old_bits = g.bits;
            w.old_complete = base + w.old_row + outer;
            old = assemble(l, g.payload, g.bits, false, base + w.old_row);
        }
        stop(c);
        auto prior = restore_prior(l.variant, old, budget, output, c);
        need(prior.bytes.size() == l.n && prior.bytes.capacity() <= l.n && prior.distance.size() == 2U * l.c &&
                 prior.distance.capacity() <= 2U * l.c,
             Fault::canonical);
        w.prior = std::move(prior.work);
        stop(c);
        return {{std::move(prior.bytes), std::move(prior.distance), std::move(w), prior.probes}, std::move(old)};
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    }
}
}  // namespace detail
[[nodiscard]] inline Restored decode(Variant expected, View body, std::size_t budget, std::size_t output,
                                     const std::atomic_bool* c = nullptr) {
    auto p = detail::proof(expected, body, budget, output, c);
    return std::move(p.restored);
}
[[nodiscard]] inline std::optional<Candidate> encode_phrase(View source, const sp::Plan& plan, View old,
                                                            std::size_t incumbent, Admission a,
                                                            const std::atomic_bool* c = nullptr) {
    using namespace detail;
    stop(c);
    need(source.size() >= 5U && source.size() <= maximum && plan.phrases.size() >= 1U &&
             plan.phrases.size() <= jr::max_count && old.size() < source.size() && old.size() <= maximum &&
             incumbent == old.size() + outer,
         Fault::geometry);
    need(a.named_bytes >= named && a.body_cap >= old.size() && a.body_cap <= maximum && a.output_cap >= source.size() &&
             a.output_cap <= maximum && a.verify_bytes >= source.size() && a.verify_bytes <= maximum,
         Fault::budget);
    const auto l = parse(old, false, a.named_bytes, a.output_cap);
    need(l.n == source.size() && l.c == plan.phrases.size(), Fault::plan);
    try {
        js::Decoded sc;
        try {
            sc = js::decode({l.n, l.c, l.m}, l.rows[0].body, l.rows[0].bits, a.named_bytes, c);
        } catch (const js::Refusal& e) {
            throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::old_schedule);
        }
        std::size_t probes = 0U;
        PriorWork priorWork{};
        Bytes priorDistance;
        {
            auto prior = restore_prior(l.variant, old, a.named_bytes, a.output_cap, c);
            need(std::ranges::equal(prior.bytes, source), Fault::plan);
            try {
                jt::detail::compare_plan(source, plan, a, sc.control, sc.length, prior.distance, l.m);
            } catch (const jt::Hold& e) {
                throw Hold(e.why() == jt::Fault::budget ? Fault::budget : Fault::plan);
            } catch (const sp::Refusal&) {
                throw Hold(Fault::plan);
            }
            probes = prior.probes;
            priorWork = std::move(prior.work);
            priorDistance = std::move(prior.distance);
        }
        const auto& row = l.rows[0];
        stop(c);
        if (row.stored <= 1U)
            return std::nullopt;
        jr::Encoded s;
        try {
            s = jr::encode({l.n, l.c, l.m}, sc.control, sc.length, row.stored - 1U, a.named_bytes, c);
        } catch (const js::Refusal& e) {
            throw Hold(schedule_fault(e.why()));
        }
        stop(c);
        if (!s.retained)
            return std::nullopt;
        need(s.payload.size() > 0U && s.payload.size() < row.stored && s.payload.capacity() <= row.stored - 1U,
             Fault::price);
        const auto total = old.size() - row.stored + s.payload.size();
        auto body = assemble(l, s.payload, s.bits, true, total);
        stop(c);
        auto p = proof(l.variant, body, a.named_bytes, a.output_cap, c);
        const auto& w = p.restored.work;
        need(std::ranges::equal(p.predecessor, old) && std::ranges::equal(p.restored.bytes, source) &&
                 p.restored.rank_resolution_probes == probes && p.restored.distance_plane == priorDistance &&
                 w.prior == priorWork && w.old_schedule == sc.work && w.old_row == row.stored &&
                 w.old_bits == row.bits && w.residual == s.work && w.old_complete == incumbent &&
                 w.new_complete == body.size() + outer && w.new_row == s.payload.size() && w.new_bits == s.bits,
             Fault::canonical);
        stop(c);
        return Candidate{std::move(body), std::move(p.restored.work), probes};
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    }
}
}  // namespace flitz::research::cr_joint_residual_frame

#pragma once
// Original private explicit CR-JT carrier. No production dispatch or legacy ABI change.
#include "cr_joint_literal_frame.hpp"
#include "cr_jt_reference.hpp"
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

namespace flitz::research::cr_joint_tail_frame {
namespace prior = flitz::research::cr_joint_literal_frame;
namespace jt = flitz::research::cr_joint_tail;
namespace js = flitz::research::cr_joint_schedule;
namespace jl = flitz::research::cr_joint_literal;
namespace cr = flitz::research::context_rank;
namespace af = flitz::research::adaptive_frame;
namespace ac = flitz::research::adaptive_context;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace atom = flitz::research::selected_phrase_dependencies::wire;
using prior::Admission;
using prior::Bytes;
using prior::View;
inline constexpr std::array<std::byte, 8U> frame_magic{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                       std::byte{'J'}, std::byte{'T'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::size_t fixed = 76U, payload = 72U, outer = 64U, maximum = 65536U;
inline constexpr std::size_t named = prior::named + jt::kNamedBytes + 4U * maximum + 8192U;
static_assert(fixed == 24U + 3U * 16U + 4U && named == 6701922U);
enum class Fault : std::uint8_t {
    geometry,
    budget,
    magic,
    crc,
    row,
    partition,
    joint_price,
    prior_frame,
    plan,
    joint_component,
    schedule_component,
    literal_component,
    canonical,
    cancelled
};
class Hold final : public std::runtime_error {
  public:
    explicit Hold(Fault why) : std::runtime_error("private CR-JT frame refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
struct Work {
    js::Work schedule{};
    jt::Work joint{};
    jl::Work literal{};
    cr::Work distance{};
    std::size_t schedule_stored{}, old_tag{}, old_tail{}, joint_stored{}, literal_stored{}, generic_literal{};
    std::uint32_t schedule_bits{}, joint_bits{}, literal_bits{}, joint_read{}, literal_read{};
    bool operator==(const Work&) const = default;
};
struct Candidate {
    Bytes body;
    Work work{};
    std::size_t rank_resolution_probes{}, prior_complete{};
};
struct Restored {
    Bytes bytes, distance_plane;
    Work work{};
    std::size_t rank_resolution_probes{};
};
namespace detail {
inline void need(bool ok, Fault f) {
    if (!ok)
        throw Hold(f);
}
inline void stop(const std::atomic_bool* cancel) {
    need(cancel == nullptr || !cancel->load(std::memory_order_relaxed), Fault::cancelled);
}
[[nodiscard]] inline jt::View octets(View b) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(b.data()), b.size()};
}
[[nodiscard]] inline View bytes(const jt::Bytes& b) noexcept {
    return std::as_bytes(std::span<const std::uint8_t>(b));
}
inline void word(Bytes& b, std::size_t v) {
    need(v <= 0xffffffffULL, Fault::geometry);
    atom::put(b, static_cast<std::uint32_t>(v), 4U);
}
struct Row {
    std::size_t logical{}, stored{};
    std::uint32_t bits{}, mode{};
    View body{};
};
template <std::size_t Count> struct Layout {
    std::size_t n{}, c{};
    std::array<Row, Count> rows{};
};
inline void extent(std::size_t n, std::size_t c, std::size_t m) {
    need(n >= 5U && n <= maximum && c >= 1U && c <= jt::kMaxPhrases && 4U * c < n && m >= 1U && m <= n - 4U * c,
         Fault::geometry);
}
[[nodiscard]] inline Layout<3U> current(View body, std::size_t budget, std::size_t out) {
    need(budget >= named && out <= maximum, Fault::budget);
    need(body.size() >= fixed && body.size() < maximum, Fault::geometry);
    need(std::ranges::equal(body.first(frame_magic.size()), frame_magic), Fault::magic);
    Layout<3U> result{};
    result.n = static_cast<std::size_t>(atom::get(body, 8U, 4U));
    result.c = static_cast<std::size_t>(atom::get(body, 12U, 4U));
    const auto n = result.n, c = result.c;
    need(n >= 5U && n <= maximum && c >= 1U && c <= jt::kMaxPhrases && 4U * c < n && body.size() < n &&
             atom::get(body, 16U, 4U) == 3U && atom::get(body, 20U, 4U) == 0U,
         Fault::geometry);
    need(n <= out, Fault::budget);
    const auto end = body.size() - 4U;
    need(atom::get(body, end, 4U) == atom::crc(body.first(end)), Fault::crc);
    std::size_t cursor = payload;
    for (std::size_t i = 0U; i < 3U; ++i) {
        const auto at = 24U + 16U * i, l = static_cast<std::size_t>(atom::get(body, at, 4U)),
                   p = static_cast<std::size_t>(atom::get(body, at + 4U, 4U));
        const auto k = atom::get(body, at + 8U, 4U), mode = atom::get(body, at + 12U, 4U);
        need(cursor <= end && p <= end - cursor, Fault::partition);
        need(k >= 34U && p > 0U && p == (static_cast<std::size_t>(k) + 7U) / 8U, Fault::row);
        if (i == 0U)
            need(mode == 2U && l == 2U * c + 1U && k <= 28U * n + 48U, Fault::row);
        else if (i == 1U)
            need(mode == 4U && l == c && k <= 308U * c + 34U, Fault::row);
        else
            need(mode == 3U && l >= 1U && l <= n - 4U * c && p < l && k <= 112U * l + 34U, Fault::row);
        result.rows[i] = {l, p, k, mode, body.subspan(cursor, p)};
        cursor += p;
    }
    need(cursor == end, Fault::partition);
    extent(n, c, result.rows[2].logical);
    return result;
}
// Only called after the exact immutable prior CR-JL full cold decoder accepted.
[[nodiscard]] inline Layout<4U> previous(View body) {
    need(body.size() >= prior::fixed && body.size() < maximum && std::ranges::equal(body.first(8U), prior::magic),
         Fault::prior_frame);
    Layout<4U> result{};
    result.n = static_cast<std::size_t>(atom::get(body, 8U, 4U));
    result.c = static_cast<std::size_t>(atom::get(body, 12U, 4U));
    const auto end = body.size() - 4U;
    need(atom::get(body, 16U, 4U) == 4U && atom::get(body, 20U, 4U) == 0U &&
             atom::get(body, end, 4U) == atom::crc(body.first(end)),
         Fault::prior_frame);
    std::size_t off = prior::payload;
    for (std::size_t i = 0U; i < 4U; ++i) {
        const auto at = 24U + 16U * i, l = static_cast<std::size_t>(atom::get(body, at, 4U)),
                   p = static_cast<std::size_t>(atom::get(body, at + 4U, 4U));
        const auto k = atom::get(body, at + 8U, 4U), mode = atom::get(body, at + 12U, 4U);
        need(off <= end && p <= end - off, Fault::prior_frame);
        result.rows[i] = {l, p, k, mode, body.subspan(off, p)};
        off += p;
    }
    need(off == end, Fault::prior_frame);
    extent(result.n, result.c, result.rows[3].logical);
    return result;
}
[[nodiscard]] inline std::size_t old_price(View raw) {
    if (raw.empty())
        return 0U;
    const auto p = ac::encode(raw, raw.size() - 1U);
    return p ? p->bytes.size() : raw.size();
}
[[nodiscard]] inline Bytes old_row(const Row& r) {
    Bytes out;
    if (r.mode == 0U) {
        need(r.logical == r.stored && r.bits == 0U, Fault::prior_frame);
        need(r.logical == 0U || !ac::encode(r.body, r.logical - 1U), Fault::prior_frame);
        out.assign(r.body.begin(), r.body.end());
    } else {
        need(r.mode == 1U && r.logical > 0U && r.stored < r.logical, Fault::prior_frame);
        out = ac::decode(r.body, r.bits, r.logical).bytes;
    }
    need(out.size() == r.logical && out.capacity() <= r.logical, Fault::budget);
    return out;
}
inline void limits(View source, const sp::Plan& plan, View old, std::size_t incumbent, Admission a) {
    need(source.size() >= 5U && source.size() <= maximum && plan.phrases.size() >= 1U &&
             plan.phrases.size() <= jt::kMaxPhrases && old.size() >= prior::fixed && old.size() < source.size() &&
             incumbent == old.size() + outer,
         Fault::geometry);
    need(a.named_bytes >= named && a.body_cap >= old.size() && a.body_cap <= maximum && a.output_cap >= source.size() &&
             a.output_cap <= maximum && a.verify_bytes >= source.size() && a.verify_bytes <= maximum,
         Fault::budget);
}
[[nodiscard]] inline std::size_t strict_cap(std::size_t G, std::size_t old_body, std::size_t n, std::size_t schedule,
                                            std::size_t literal) {
    if (G <= 1U || old_body <= fixed || n <= fixed)
        return 0U;
    auto a = old_body - fixed, b = n - fixed;
    if (schedule >= a || schedule >= b)
        return 0U;
    a -= schedule;
    b -= schedule;
    if (literal >= a || literal >= b)
        return 0U;
    a -= literal;
    b -= literal;
    return (std::min)({G - 1U, a - 1U, b - 1U});
}
inline void compare_plan(View source, const sp::Plan& plan, Admission a, View control, View length, View distance,
                         std::size_t m) {
    std::size_t end = 0U, control_count = 0U, literal_count = 0U, verified = 0U;
    auto run_extent = [](std::size_t run) {
        std::size_t n = 1U;
        while (run >= 128U) {
            run >>= 7U;
            ++n;
        }
        return n;
    };
    for (const auto& row : plan.phrases) {
        const auto start = static_cast<std::size_t>(row.start), d = static_cast<std::size_t>(row.distance),
                   len = static_cast<std::size_t>(row.length);
        need(start >= end && start < source.size() && d >= 1U && d <= start && len >= 4U &&
                 len <= source.size() - start,
             Fault::plan);
        control_count += run_extent(start - end);
        literal_count += start - end;
        verified += len;
        for (std::size_t j = 0U; j < len; ++j)
            need(source[start + j] == source[start - d + j], Fault::plan);
        end = start + len;
    }
    control_count += run_extent(source.size() - end);
    literal_count += source.size() - end;
    const auto expected = control_count + literal_count + 4U * plan.phrases.size();
    need(control_count == control.size() && literal_count == m && expected == plan.raw_lane_price &&
             verified <= a.verify_bytes,
         Fault::plan);
    const auto raw = sp::pack_raw_lanes(source, plan, {sp::kLaneRawMaximum + sizeof(sp::Lanes), a.verify_bytes});
    for (const auto& lane : raw)
        need(lane.capacity() <= lane.size(), Fault::budget);
    need(raw[3].size() == m && std::ranges::equal(raw[0], control) && std::ranges::equal(raw[2], length) &&
             std::ranges::equal(raw[1], distance),
         Fault::plan);
}
}  // namespace detail

[[nodiscard]] inline Restored decode(View body, std::size_t budget, std::size_t output_cap,
                                     const std::atomic_bool* cancel = nullptr) {
    using namespace detail;
    stop(cancel);
    const auto layout = current(body, budget, output_cap);
    const auto n = layout.n, c = layout.c, m = layout.rows[2].logical;
    const auto& sc = layout.rows[0];
    const auto& dr = layout.rows[1];
    const auto& lr = layout.rows[2];
    Fault phase = Fault::schedule_component;
    try {
        const auto schedule = js::decode({n, c, m}, sc.body, sc.bits, budget, cancel);
        stop(cancel);
        phase = Fault::joint_component;
        auto distance =
            jt::decode({n, c, m, octets(schedule.control), octets(schedule.length)}, octets(dr.body), dr.bits);
        stop(cancel);
        const auto tags = bytes(distance.tags), tail = bytes(distance.tail);
        phase = Fault::canonical;
        const auto tg = old_price(tags), tl = old_price(tail);
        need(dr.stored < tg + tl, Fault::joint_price);
        phase = Fault::literal_component;
        auto cold =
            prior::detail::restore(n, c, schedule.control, tags, tail, schedule.length, m, lr.body, lr.bits, cancel);
        Work w{};
        w.schedule = schedule.work;
        w.joint = distance.work;
        w.literal = cold.literal;
        w.distance = cold.rank;
        w.schedule_stored = sc.stored;
        w.old_tag = tg;
        w.old_tail = tl;
        w.joint_stored = dr.stored;
        w.literal_stored = lr.stored;
        w.generic_literal = cold.generic;
        w.schedule_bits = sc.bits;
        w.joint_bits = dr.bits;
        w.literal_bits = lr.bits;
        w.joint_read = distance.read_bits;
        w.literal_read = cold.reads;
        need(body.size() == fixed + sc.stored + dr.stored + lr.stored && distance.tail_bits == cold.rank.tail_bits,
             Fault::canonical);
        stop(cancel);
        return {std::move(cold.output), std::move(cold.distance), w, cold.resolution};
    } catch (const Hold&) {
        throw;
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    } catch (const jt::Hold&) {
        throw Hold(Fault::joint_component);
    } catch (const js::Refusal& e) {
        throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : phase);
    } catch (const jl::Hold&) {
        throw Hold(Fault::literal_component);
    } catch (const ac::Hold&) {
        throw Hold(phase);
    } catch (const cr::Refusal&) {
        throw Hold(Fault::literal_component);
    }
}
[[nodiscard]] inline std::optional<Candidate> transcode(View source, const sp::Plan& plan, View old,
                                                        std::size_t incumbent_complete, Admission a,
                                                        const std::atomic_bool* cancel = nullptr) {
    using namespace detail;
    limits(source, plan, old, incumbent_complete, a);
    stop(cancel);
    try {
        Bytes distance_plane;
        prior::Work old_work{};
        std::size_t old_resolution = 0U;
        {
            auto checked = prior::decode(old, a.named_bytes, a.output_cap, cancel);
            need(std::ranges::equal(checked.bytes, source), Fault::prior_frame);
            distance_plane = std::move(checked.distance_plane);
            need(distance_plane.capacity() <= distance_plane.size(), Fault::budget);
            old_work = checked.work;
            old_resolution = checked.rank_resolution_probes;
        }
        stop(cancel);
        const auto p = previous(old);
        need(p.n == source.size() && p.c == plan.phrases.size(), Fault::plan);
        const auto& sc = p.rows[0];
        const auto& tr = p.rows[1];
        const auto& tailr = p.rows[2];
        const auto& lr = p.rows[3];
        const auto G = tr.stored + tailr.stored, cap = strict_cap(G, old.size(), p.n, sc.stored, lr.stored);
        need(G == old_work.prior_rows.byte_stored, Fault::prior_frame);
        Bytes packet;
        jt::Work new_work{};
        std::uint32_t new_bits = 0U;
        std::size_t new_price = 0U;
        {
            const auto schedule = js::decode({p.n, p.c, lr.logical}, sc.body, sc.bits, a.named_bytes, cancel);
            compare_plan(source, plan, a, schedule.control, schedule.length, distance_plane, lr.logical);
            stop(cancel);
            if (cap == 0U)
                return std::nullopt;
            const auto tags = old_row(tr), tail = old_row(tailr);
            need(old_price(tags) == tr.stored && old_price(tail) == tailr.stored, Fault::prior_frame);
            const auto tail_bits =
                prior::detail::preflight(p.n, p.c, schedule.control, tags, tail, schedule.length, lr.logical);
            auto joint = jt::encode({p.n, p.c, lr.logical, octets(schedule.control), octets(schedule.length)},
                                    {octets(tags), octets(tail), static_cast<std::uint32_t>(tail_bits)}, cap);
            stop(cancel);
            if (!joint)
                return std::nullopt;
            new_price = joint->payload.size();
            new_bits = joint->bits;
            new_work = joint->work;
            need(new_price > 0U && new_price < G && joint->payload.capacity() <= cap, Fault::joint_price);
            const auto total = fixed + sc.stored + new_price + lr.stored;
            need(total < old.size() && total < p.n && old.size() - total == 16U + G - new_price, Fault::joint_price);
            packet.reserve(total);
            need(packet.capacity() <= total, Fault::budget);
            packet.insert(packet.end(), frame_magic.begin(), frame_magic.end());
            for (auto v : std::array<std::size_t, 4U>{p.n, p.c, 3U, 0U})
                word(packet, v);
            for (auto v : std::array<std::size_t, 4U>{sc.logical, sc.stored, sc.bits, sc.mode})
                word(packet, v);
            for (auto v : std::array<std::size_t, 4U>{p.c, new_price, new_bits, 4U})
                word(packet, v);
            for (auto v : std::array<std::size_t, 4U>{lr.logical, lr.stored, lr.bits, lr.mode})
                word(packet, v);
            packet.insert(packet.end(), sc.body.begin(), sc.body.end());
            const auto jb = bytes(joint->payload);
            packet.insert(packet.end(), jb.begin(), jb.end());
            packet.insert(packet.end(), lr.body.begin(), lr.body.end());
            word(packet, atom::crc(packet));
            need(packet.size() == total, Fault::canonical);
        }
        stop(cancel);
        const auto cold = decode(packet, a.named_bytes, a.output_cap, cancel);
        const auto& w = cold.work;
        need(std::ranges::equal(cold.bytes, source) && cold.distance_plane == distance_plane &&
                 cold.rank_resolution_probes == old_resolution && w.schedule == old_work.prior_rows.schedule &&
                 w.literal == old_work.literal && w.distance == old_work.prior_rows.distance &&
                 w.generic_literal == old_work.generic_literal && w.schedule_stored == sc.stored &&
                 w.schedule_bits == sc.bits && w.literal_stored == lr.stored && w.literal_bits == lr.bits &&
                 w.literal_read == old_work.read_bits && w.old_tag == tr.stored && w.old_tail == tailr.stored &&
                 w.joint == new_work && w.joint_stored == new_price && w.joint_bits == new_bits,
             Fault::canonical);
        stop(cancel);
        return Candidate{std::move(packet), w, cold.rank_resolution_probes, incumbent_complete};
    } catch (const Hold&) {
        throw;
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    } catch (const jt::Hold&) {
        throw Hold(Fault::joint_component);
    } catch (const js::Refusal& e) {
        throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::prior_frame);
    } catch (const jl::Hold&) {
        throw Hold(Fault::prior_frame);
    } catch (const ac::Hold&) {
        throw Hold(Fault::prior_frame);
    } catch (const cr::Refusal&) {
        throw Hold(Fault::prior_frame);
    }
}
}  // namespace flitz::research::cr_joint_tail_frame

#pragma once
// Original independent CR-JT complete carrier: packed JT, linked CR, packed JL.
#include "cr_joint_tail_frame.hpp"
#include "cr_joint_literal_frame_oracle.hpp"
#include "cr_jt_oracle.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <utility>

namespace flitz::research::cr_joint_tail_frame::oracle {
namespace f = flitz::research::cr_joint_tail_frame;
namespace fo = flitz::research::cr_joint_literal_frame_oracle;
namespace jl = flitz::research::cr_joint_literal;
namespace js = flitz::research::cr_joint_schedule;
namespace so = js::oracle;
namespace jt = flitz::research::cr_joint_tail;
namespace jo = jt::oracle;
namespace ao = flitz::research::adaptive_oracle;
namespace co = flitz::research::context_rank_oracle;
namespace wire = flitz::research::context_rank_frame_oracle;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
using f::Admission;
using f::Bytes;
using f::Fault;
using f::Hold;
using f::View;
using f::Work;
inline constexpr std::size_t limit = 65536U, charge = 76U, named = 6701922U;
inline constexpr std::array<unsigned, 8U> kind{70U, 90U, 67U, 82U, 74U, 84U, 48U, 49U};
namespace detail {
inline void require(bool b, Fault reason) {
    if (!b)
        throw Hold(reason);
}
inline void stopped(const std::atomic_bool* c) {
    require(!c || !c->load(std::memory_order_relaxed), Fault::cancelled);
}
[[nodiscard]] inline jt::View u8(View b) noexcept {
    return {reinterpret_cast<const unsigned char*>(b.data()), b.size()};
}
[[nodiscard]] inline View bytes(const jt::Bytes& b) noexcept {
    return std::as_bytes(std::span<const unsigned char>(b));
}
struct Column {
    std::size_t logical{}, stored{}, offset{};
    std::uint32_t bits{}, mode{};
};
template <std::size_t N> struct Index {
    std::size_t n{}, c{};
    std::array<Column, N> rows{};
};
[[nodiscard]] inline Index<3U> index(View packet, std::size_t budget, std::size_t output) {
    require(budget >= named && output <= limit, Fault::budget);
    require(packet.size() >= charge && packet.size() < limit, Fault::geometry);
    for (std::size_t i = 0U; i < kind.size(); ++i)
        require(std::to_integer<unsigned>(packet[i]) == kind[i], Fault::magic);
    const auto get = [&](std::size_t at) { return wire::detail::load(packet, at); };
    Index<3U> x{};
    x.n = get(8U);
    x.c = get(12U);
    const auto n = x.n, c = x.c;
    require(n >= 5U && n <= limit && c > 0U && c < 16384U && c <= (n - 1U) / 4U && packet.size() < n &&
                get(16U) == 3U && get(20U) == 0U,
            Fault::geometry);
    require(n <= output, Fault::budget);
    const auto terminal = packet.size() - 4U;
    require(wire::detail::crc32(packet.first(terminal)) == get(terminal), Fault::crc);
    std::size_t cursor = 72U;
    for (std::size_t i = 0U; i < x.rows.size(); ++i) {
        const auto h = 24U + 16U * i, l = static_cast<std::size_t>(get(h)), p = static_cast<std::size_t>(get(h + 4U));
        const auto bits = get(h + 8U), mode = get(h + 12U);
        require(cursor <= terminal && p <= terminal - cursor, Fault::partition);
        require(p != 0U && bits >= 34U && p == bits / 8U + static_cast<std::size_t>(bits % 8U != 0U), Fault::row);
        switch (i) {
        case 0U:
            require(mode == 2U && l == 2U * c + 1U && bits <= 28U * n + 48U, Fault::row);
            break;
        case 1U:
            require(mode == 4U && l == c && bits <= 308U * c + 34U, Fault::row);
            break;
        default:
            require(mode == 3U && l != 0U && l <= n - 4U * c && p < l && bits <= 112U * l + 34U, Fault::row);
            break;
        }
        x.rows[i] = {l, p, cursor, bits, mode};
        cursor += p;
    }
    require(cursor == terminal, Fault::partition);
    return x;
}
// Exact prior full cold is mandatory before this separate old column walk.
[[nodiscard]] inline Index<4U> old_index(View p) {
    require(p.size() >= 92U && p.size() < limit, Fault::prior_frame);
    constexpr std::array<unsigned, 8U> old_magic{70U, 90U, 67U, 82U, 74U, 76U, 48U, 49U};
    for (std::size_t i = 0U; i < old_magic.size(); ++i)
        require(std::to_integer<unsigned>(p[i]) == old_magic[i], Fault::prior_frame);
    const auto get = [&](std::size_t n) { return wire::detail::load(p, n); };
    Index<4U> z{};
    z.n = get(8U);
    z.c = get(12U);
    const auto end = p.size() - 4U;
    require(z.n >= 5U && z.n <= limit && z.c > 0U && z.c < 16384U && z.c <= (z.n - 1U) / 4U && p.size() < z.n &&
                get(16U) == 4U && get(20U) == 0U && wire::detail::crc32(p.first(end)) == get(end),
            Fault::prior_frame);
    std::size_t at = 88U;
    for (std::size_t i = 0U; i < z.rows.size(); ++i) {
        const auto h = 24U + 16U * i, l = static_cast<std::size_t>(get(h)), v = static_cast<std::size_t>(get(h + 4U));
        require(at <= end && v <= end - at, Fault::prior_frame);
        z.rows[i] = {l, v, at, get(h + 8U), get(h + 12U)};
        at += v;
    }
    require(at == end && z.rows[3].logical > 0U && z.rows[3].logical <= z.n - 4U * z.c, Fault::prior_frame);
    return z;
}
[[nodiscard]] inline View portion(View packet, const Column& col) {
    return packet.subspan(col.offset, col.stored);
}
[[nodiscard]] inline std::size_t former_price(View raw) {
    if (raw.size() == 0U)
        return 0U;
    const auto value = ao::encode(raw, raw.size() - 1U);
    return value ? value->bytes.size() : raw.size();
}
[[nodiscard]] inline Bytes former_raw(View p, const Column& col) {
    const auto row = portion(p, col);
    Bytes value;
    if (col.mode == 0U) {
        require(col.logical == row.size() && col.bits == 0U, Fault::prior_frame);
        require(col.logical == 0U || !ao::encode(row, col.logical - 1U), Fault::prior_frame);
        value.assign(row.begin(), row.end());
    } else {
        require(col.mode == 1U && col.logical > 0U && row.size() < col.logical, Fault::prior_frame);
        value = ao::decode(row, col.bits, col.logical).bytes;
    }
    require(value.size() == col.logical && value.capacity() <= col.logical, Fault::budget);
    return value;
}
[[nodiscard]] inline std::size_t ceiling(std::size_t g, std::size_t old, std::size_t n, std::size_t s, std::size_t l) {
    if (g < 2U)
        return 0U;
    const auto floor = charge + s + l;
    if (floor >= old || floor >= n)
        return 0U;
    return (std::min)({g - 1U, old - floor - 1U, n - floor - 1U});
}
// No source-plan packing or new arrays: independently match exact validated
// schedule and distance planes against the same immutable ordinary Plan.
inline void plan_matches(const sp::Plan& plan, std::size_t n, std::size_t c, std::size_t m, View control, View lengths,
                         View distance) {
    require(plan.phrases.size() == c && lengths.size() == 2U * c && distance.size() == 2U * c, Fault::plan);
    co::detail::Controls runs{control};
    std::size_t p = 0U, l = 0U;
    for (std::size_t i = 0U; i < c; ++i) {
        const auto& row = plan.phrases[i];
        require(row.start >= p && row.start <= n && row.length >= 4U && row.length <= n - row.start &&
                    row.distance > 0U && row.distance <= row.start,
                Fault::plan);
        const auto r = static_cast<std::size_t>(row.start) - p;
        require(runs.run() == r && co::detail::word(lengths, i, c) == row.length - 4U &&
                    co::detail::word(distance, i, c) == row.distance - 1U,
                Fault::plan);
        l += r;
        p = static_cast<std::size_t>(row.start) + row.length;
    }
    require(runs.run() == n - p && runs.cursor == control.size() && l + n - p == m &&
                plan.raw_lane_price == control.size() + m + 4U * c,
            Fault::plan);
}
}  // namespace detail
[[nodiscard]] inline f::Restored decode(View packet, std::size_t budget, std::size_t output,
                                        const std::atomic_bool* cancel = nullptr) {
    using namespace detail;
    stopped(cancel);
    const auto x = index(packet, budget, output);
    const auto n = x.n, c = x.c, m = x.rows[2].logical;
    const auto& sc = x.rows[0];
    const auto& dr = x.rows[1];
    const auto& lr = x.rows[2];
    Fault stage = Fault::schedule_component;
    try {
        const auto schedule = so::decode({n, c, m}, portion(packet, sc), sc.bits, budget, cancel);
        stopped(cancel);
        stage = Fault::joint_component;
        auto raw = jo::decode({n, c, m, u8(schedule.control), u8(schedule.length)}, u8(portion(packet, dr)), dr.bits);
        stopped(cancel);
        const auto tags = bytes(raw.tags), tail = bytes(raw.tail);
        stage = Fault::canonical;
        const auto a = former_price(tags), b = former_price(tail);
        require(dr.stored < a + b, Fault::joint_price);
        stage = Fault::literal_component;
        auto restored = fo::detail::restore(n, c, schedule.control, tags, tail, schedule.length, m, portion(packet, lr),
                                            lr.bits, cancel);
        Work w{};
        w.schedule = schedule.work;
        w.joint = raw.work;
        w.literal = restored.literal;
        w.distance = restored.rank;
        w.schedule_stored = sc.stored;
        w.old_tag = a;
        w.old_tail = b;
        w.joint_stored = dr.stored;
        w.literal_stored = lr.stored;
        w.generic_literal = restored.generic;
        w.schedule_bits = sc.bits;
        w.joint_bits = dr.bits;
        w.literal_bits = lr.bits;
        w.joint_read = raw.read_bits;
        w.literal_read = restored.reads;
        require(packet.size() == charge + sc.stored + dr.stored + lr.stored && raw.tail_bits == restored.rank.tail_bits,
                Fault::canonical);
        stopped(cancel);
        return {std::move(restored.output), std::move(restored.distance), w, restored.resolution};
    } catch (const Hold&) {
        throw;
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    } catch (const jt::Hold&) {
        throw Hold(Fault::joint_component);
    } catch (const js::Refusal& e) {
        throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : stage);
    } catch (const jl::Hold&) {
        throw Hold(Fault::literal_component);
    } catch (const ao::Refused&) {
        throw Hold(stage);
    } catch (const co::Refusal&) {
        throw Hold(stage);
    }
}
[[nodiscard]] inline std::optional<f::Candidate> transcode(View source, const sp::Plan& plan, View old,
                                                           std::size_t incumbent_complete, Admission a,
                                                           const std::atomic_bool* cancel = nullptr) {
    using namespace detail;
    require(source.size() >= 5U && source.size() <= limit && plan.phrases.size() > 0U && plan.phrases.size() < 16384U &&
                old.size() >= 92U && old.size() < source.size() && incumbent_complete == old.size() + 64U,
            Fault::geometry);
    require(a.named_bytes >= named && a.body_cap >= old.size() && a.body_cap <= limit &&
                a.output_cap >= source.size() && a.output_cap <= limit && a.verify_bytes >= source.size() &&
                a.verify_bytes <= limit,
            Fault::budget);
    stopped(cancel);
    Fault stage = Fault::prior_frame;
    try {
        Bytes old_distance;
        flitz::research::cr_joint_literal_frame::Work old_work{};
        std::size_t resolution = 0U;
        {
            auto checked = fo::decode(old, a.named_bytes, a.output_cap, cancel);
            require(std::ranges::equal(checked.bytes, source), Fault::prior_frame);
            old_distance = std::move(checked.distance_plane);
            require(old_distance.capacity() <= old_distance.size(), Fault::budget);
            old_work = checked.work;
            resolution = checked.rank_resolution_probes;
        }
        stopped(cancel);
        const auto x = old_index(old);
        require(x.n == source.size() && x.c == plan.phrases.size(), Fault::plan);
        const auto& sc = x.rows[0];
        const auto& tag = x.rows[1];
        const auto& tail = x.rows[2];
        const auto& lr = x.rows[3];
        const auto g = tag.stored + tail.stored, cap = ceiling(g, old.size(), x.n, sc.stored, lr.stored);
        require(g == old_work.prior_rows.byte_stored, Fault::prior_frame);
        Bytes packet;
        std::uint32_t joint_bits = 0U;
        std::size_t joint_bytes = 0U;
        jt::Work joint_work{};
        {
            const auto schedule = so::decode({x.n, x.c, lr.logical}, portion(old, sc), sc.bits, a.named_bytes, cancel);
            stage = Fault::plan;
            plan_matches(plan, x.n, x.c, lr.logical, schedule.control, schedule.length, old_distance);
            stopped(cancel);
            if (cap == 0U)
                return std::nullopt;
            stage = Fault::prior_frame;
            const auto raw_tags = former_raw(old, tag), raw_tail = former_raw(old, tail);
            require(former_price(raw_tags) == tag.stored && former_price(raw_tail) == tail.stored, Fault::prior_frame);
            const auto bits =
                fo::detail::preflight(x.n, x.c, schedule.control, raw_tags, raw_tail, schedule.length, lr.logical);
            stage = Fault::joint_component;
            auto new_packet = jo::encode({x.n, x.c, lr.logical, u8(schedule.control), u8(schedule.length)},
                                         {u8(raw_tags), u8(raw_tail), static_cast<std::uint32_t>(bits)}, cap);
            stopped(cancel);
            if (!new_packet)
                return std::nullopt;
            joint_bytes = new_packet->payload.size();
            joint_bits = new_packet->bits;
            joint_work = new_packet->work;
            require(joint_bytes != 0U && joint_bytes < g && new_packet->payload.capacity() <= cap, Fault::joint_price);
            const auto extent = charge + sc.stored + joint_bytes + lr.stored;
            require(extent < old.size() && extent < x.n && old.size() - extent == 16U + g - joint_bytes,
                    Fault::joint_price);
            packet.resize(extent);
            require(packet.capacity() <= extent, Fault::budget);
            for (std::size_t i = 0U; i < kind.size(); ++i)
                packet[i] = static_cast<std::byte>(kind[i]);
            const auto save = [&](std::size_t at, std::size_t v) { wire::detail::save(packet, at, v); };
            save(8U, x.n);
            save(12U, x.c);
            save(16U, 3U);
            save(20U, 0U);
            save(24U, sc.logical);
            save(28U, sc.stored);
            save(32U, sc.bits);
            save(36U, 2U);
            save(40U, x.c);
            save(44U, joint_bytes);
            save(48U, joint_bits);
            save(52U, 4U);
            save(56U, lr.logical);
            save(60U, lr.stored);
            save(64U, lr.bits);
            save(68U, 3U);
            std::size_t at = 72U;
            for (const auto body : {portion(old, sc), bytes(new_packet->payload), portion(old, lr)}) {
                require(at <= extent - 4U && body.size() <= extent - 4U - at, Fault::partition);
                std::copy(body.begin(), body.end(), packet.begin() + static_cast<std::ptrdiff_t>(at));
                at += body.size();
            }
            require(at == extent - 4U, Fault::partition);
            save(at, wire::detail::crc32(View(packet).first(at)));
        }
        stopped(cancel);
        const auto round =
            ::flitz::research::cr_joint_tail_frame::oracle::decode(packet, a.named_bytes, a.output_cap, cancel);
        const auto& w = round.work;
        require(std::ranges::equal(round.bytes, source) && round.distance_plane == old_distance &&
                    round.rank_resolution_probes == resolution && w.schedule == old_work.prior_rows.schedule &&
                    w.literal == old_work.literal && w.distance == old_work.prior_rows.distance &&
                    w.generic_literal == old_work.generic_literal && w.schedule_stored == sc.stored &&
                    w.schedule_bits == sc.bits && w.literal_stored == lr.stored && w.literal_bits == lr.bits &&
                    w.literal_read == old_work.read_bits && w.old_tag == tag.stored && w.old_tail == tail.stored &&
                    w.joint == joint_work && w.joint_stored == joint_bytes && w.joint_bits == joint_bits,
                Fault::canonical);
        stopped(cancel);
        return f::Candidate{std::move(packet), w, round.rank_resolution_probes, incumbent_complete};
    } catch (const Hold&) {
        throw;
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    } catch (const jt::Hold&) {
        throw Hold(Fault::joint_component);
    } catch (const js::Refusal& e) {
        throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : stage);
    } catch (const jl::Hold&) {
        throw Hold(stage);
    } catch (const ao::Refused&) {
        throw Hold(stage);
    } catch (const co::Refusal&) {
        throw Hold(stage);
    }
}
}  // namespace flitz::research::cr_joint_tail_frame::oracle

// Original private CR-JL complete frame; no production/default dispatch.
#pragma once
#include "cr_joint_schedule_frame.hpp"
#include "cr_jl_reference.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_literal_frame {
namespace prior = flitz::research::cr_joint_schedule_frame;
namespace js = flitz::research::cr_joint_schedule;
namespace jl = flitz::research::cr_joint_literal;
namespace jd = jl::primary_detail;
namespace cr = flitz::research::context_rank;
namespace cd = cr::detail;
namespace af = flitz::research::adaptive_frame;
namespace ac = flitz::research::adaptive_context;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace atom = flitz::research::selected_phrase_dependencies::wire;
using js::Fault;
using js::need;
using prior::Admission;
using prior::Bytes;
using prior::View;
inline constexpr std::array<std::byte, 8U> magic{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                 std::byte{'J'}, std::byte{'L'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::size_t fixed = 92U, payload = 88U, outer = 64U, maximum = 65536U;
inline constexpr std::size_t named =
    prior::named + jl::kNamedBytes + sizeof(jl::Phrase) * jl::kMaxPhrases + 4U * maximum + 8192U;
static_assert(sizeof(jl::Phrase) == 12U && named == 5528056U && std::is_same_v<std::uint8_t, unsigned char>);
struct Work {
    prior::Work prior_rows{};
    jl::Work literal{};
    std::size_t literal_stored{}, generic_literal{};
    std::uint32_t literal_bits{}, read_bits{};
    bool operator==(const Work&) const = default;
};
struct Candidate {
    Bytes body;
    Work work{};
    std::size_t rank_resolution_probes{};
};
struct Restored {
    Bytes bytes, distance_plane;
    Work work{};
    std::size_t rank_resolution_probes{};
};
namespace detail {
using Sizes = std::array<std::size_t, 4U>;
struct Row {
    std::size_t logical{}, stored{};
    std::uint32_t bits{}, mode{};
    View bytes{};
};
inline jl::View octets(View b) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(b.data()), b.size()};
}
inline void geometry(std::size_t n, std::size_t c, const Sizes& raw) {
    need(c <= jl::kMaxPhrases, Fault::geometry);
    prior::detail::geometry(n, c, raw);
}
inline std::vector<jl::Phrase> known_plan(std::size_t n, const sp::Plan& plan) {
    need(n > 0U && n <= maximum && plan.phrases.size() <= jl::kMaxPhrases, Fault::geometry);
    std::vector<jl::Phrase> rows;
    rows.reserve(plan.phrases.size());
    need(rows.capacity() <= plan.phrases.size(), Fault::budget);
    std::size_t p = 0U;
    for (const auto& item : plan.phrases) {
        need(item.start >= p && item.start <= n && item.length >= 4U && item.length <= n - item.start &&
                 item.distance > 0U && item.distance <= item.start,
             Fault::geometry);
        rows.push_back({static_cast<std::uint32_t>(item.start - p), item.distance, item.length});
        p = static_cast<std::size_t>(item.start) + item.length;
    }
    return rows;
}
inline std::size_t generic_price(View literal) {
    need(!literal.empty() && literal.size() <= maximum, Fault::geometry);
    const auto old = ac::encode(literal, literal.size() - 1U);
    return old ? old->bytes.size() : literal.size();
}
inline std::size_t preflight(std::size_t n, std::size_t c, View control, View tags, View tail, View length,
                             std::size_t m) {
    geometry(n, c, {2U * c + 1U, tags.size(), tail.size(), m});
    need(control.size() >= c + 1U && control.size() <= 3U * (c + 1U) && length.size() == 2U * c, Fault::geometry);
    std::size_t p = 0U, l = 0U, cur = 0U, bits = 0U;
    for (std::size_t i = 0U; i <= c; ++i) {
        const auto run = cd::take_run(control, cur);
        need(p <= n && l <= m && run <= n - p && run <= m - l, Fault::geometry);
        p += run;
        l += run;
        if (i == c)
            break;
        const auto len = 4U + cd::raw_plane(length, c, i);
        const auto tag = cd::octet(tags[i]);
        need(p > 0U && len <= n - p && tag <= 28U, Fault::geometry);
        p += len;
        if (tag >= 12U)
            cd::add_bits(bits, tag - 12U, c);
    }
    need(p == n && l == m && cur == control.size(), Fault::geometry);
    cd::pad(tail, bits);
    return bits;
}
struct Joint {
    Bytes output, distance;
    jl::Work literal{};
    cr::Work rank{};
    std::size_t resolution{}, generic{};
    std::uint32_t reads{};
};
inline Joint restore(std::size_t n, std::size_t c, View control, View tags, View tail, View length, std::size_t m,
                     View wire, std::uint32_t meaningful, const std::atomic_bool* stop) {
    const auto tail_bits = preflight(n, c, control, tags, tail, length, m);
    const auto extent = jd::extent_from_literals(n, m);
    jd::Reader reader(octets(wire), meaningful, extent);
    Joint result{cd::exact_bytes(n, n), cd::exact_bytes(2U * c, 2U * c), {}, {}, 0U, 0U, 0U};
    Bytes literals = cd::exact_bytes(m, m);
    std::vector<jl::Phrase> plan;
    plan.reserve(c);
    need(plan.capacity() <= c, Fault::budget);
    {
        cd::Bank distances;
        cd::Recent recent{};
        auto model = std::make_unique<jd::Model>();
        jd::History history{};
        jd::Interval state{};
        std::uint64_t value = 0U;
        std::uint32_t pending = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            value = value * 2U + reader.get();
        std::size_t p = 0U, l = 0U, cur = 0U, bit = 0U;
        auto produce = [&](bool copied, std::byte known) {
            need(p < n, Fault::geometry);
            const auto prefix = View(result.output).first(p);
            const auto data = jd::decode_octet(*model, history, state, reader, value, pending, result.literal, extent,
                                               copied, std::to_integer<std::uint8_t>(known));
            const auto complete = static_cast<std::byte>(data);
            if (!copied) {
                need(l < m, Fault::geometry);
                literals[l++] = complete;
            }
            distances.insert(prefix, p, result.rank);
            result.output[p++] = complete;
        };
        for (std::size_t i = 0U; i <= c; ++i) {
            js::cancel(stop);
            const auto run = cd::take_run(control, cur);
            for (std::size_t j = 0U; j < run; ++j)
                produce(false, std::byte{0U});
            if (i == c)
                break;
            const auto prefix = View(result.output).first(p);
            const auto tag = cd::octet(tags[i]);
            std::size_t distance = 0U;
            if (tag < 4U) {
                need(tag < recent.used, Fault::canonical);
                distance = recent.value[tag];
            } else if (tag < 12U) {
                distance = distances.resolve(prefix, p, tag - 4U);
                ++result.resolution;
            } else {
                const auto w = tag - 12U;
                std::size_t u = w == 0U ? 0U : std::size_t{1U} << (w - 1U);
                for (auto k = cd::tail_width(w); k != 0U;) {
                    --k;
                    if (cd::read_bit(tail, tail_bits, bit))
                        u |= std::size_t{1U} << k;
                }
                distance = u + 1U;
            }
            const auto len = 4U + cd::raw_plane(length, c, i);
            need(distance > 0U && distance <= p && len <= n - p &&
                     cd::choose(distances, recent, prefix, p, distance, result.rank) == tag,
                 Fault::canonical);
            cd::put_plane(result.distance, c, i, distance - 1U);
            recent.push(distance);
            plan.push_back({static_cast<std::uint32_t>(run), static_cast<std::uint32_t>(distance),
                            static_cast<std::uint32_t>(len)});
            for (std::size_t j = 0U; j < len; ++j)
                produce(true, result.output[p - distance]);
        }
        need(p == n && l == m && cur == control.size() && bit == tail_bits && plan.size() == c, Fault::geometry);
        jd::final_work(result.literal, n, extent);
        jd::need(meaningful == result.literal.renorm + 34U && reader.position == meaningful - 2U, jl::Fault::bits);
    }  // Both causal banks retired before canonical replay and old row reprice.
    result.rank.tail_bits = tail_bits;
    cd::close_work(result.rank, n, c);
    need(result.resolution == result.rank.ranked, Fault::canonical);
    result.reads = reader.position;
    {
        const auto replay = jl::encode(octets(result.output), plan, wire.size());
        need(replay && replay->bits == meaningful && replay->work == result.literal &&
                 std::ranges::equal(replay->payload, octets(wire)),
             Fault::canonical);
    }
    result.generic = generic_price(literals);
    need(wire.size() < result.generic, Fault::canonical);
    js::cancel(stop);
    return result;
}
struct Packed {
    Candidate candidate;
    Bytes known_distance;
};
inline std::optional<Packed> assemble(View source, const sp::Plan& original, sp::Lanes raw, cr::Packed transformed,
                                      std::size_t incumbent, std::size_t budget, const std::atomic_bool* stop) {
    const auto n = source.size(), c = original.phrases.size(), m = raw[3].size();
    const Sizes shape{2U * c + 1U, transformed.tags.size(), transformed.tail.size(), m};
    geometry(n, c, shape);
    need(raw[1].size() == 2U * c && transformed.work.repeat + transformed.work.ranked + transformed.work.fresh == c &&
             transformed.work.tail_bits <= 15U * c && shape[2] == (transformed.work.tail_bits + 7U) / 8U,
         Fault::geometry);
    if (incumbent <= fixed)
        return std::nullopt;
    std::size_t left = incumbent - fixed - 1U;
    auto schedule = js::encode({n, c, m}, raw[0], raw[2], left, budget, stop);
    if (!schedule.retained) {
        js::cancel(stop);
        return std::nullopt;
    }
    need(schedule.payload.size() <= left && schedule.payload.capacity() <= left, Fault::budget);
    left -= schedule.payload.size();
    Work work{};
    work.prior_rows.schedule = schedule.work;
    work.prior_rows.schedule_bits = schedule.bits;
    work.prior_rows.schedule_stored = schedule.payload.size();
    work.prior_rows.distance = transformed.work;
    std::array<af::detail::Row, 2U> rows{};
    std::array<Bytes, 2U> lanes{std::move(transformed.tags), std::move(transformed.tail)};
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        js::cancel(stop);
        rows[i] = af::detail::choose(std::move(lanes[i]));
        const auto& r = rows[i];
        need(r.logical == shape[i + 1U] && r.body.capacity() <= r.logical, Fault::budget);
        if (r.body.size() > left)
            return std::nullopt;
        left -= r.body.size();
        prior::detail::count_byte(work.prior_rows, r.logical, r.body.size(), r.mode);
    }
    work.generic_literal = generic_price(raw[3]);
    if (work.generic_literal <= 1U || left == 0U)
        return std::nullopt;
    const auto cap = std::min(left, work.generic_literal - 1U);
    auto plan = known_plan(n, original);
    auto encoded = jl::encode(octets(source), plan, cap);
    if (!encoded) {
        js::cancel(stop);
        return std::nullopt;
    }
    need(encoded->payload.size() > 0U && encoded->payload.size() <= cap && encoded->payload.capacity() <= cap &&
             encoded->payload.size() < work.generic_literal,
         Fault::canonical);
    work.literal = encoded->work;
    work.literal_stored = encoded->payload.size();
    work.literal_bits = encoded->bits;
    work.read_bits = encoded->bits - 2U;
    const auto total = fixed + work.prior_rows.schedule_stored + work.prior_rows.byte_stored + work.literal_stored;
    need(total < incumbent && total < n, Fault::geometry);
    Bytes packet;
    packet.reserve(total);
    need(packet.capacity() <= total, Fault::budget);
    packet.insert(packet.end(), magic.begin(), magic.end());
    auto word = [&](std::size_t a) { prior::detail::word(packet, a); };
    word(n);
    word(c);
    word(4U);
    word(0U);
    for (const auto a : std::array<std::size_t, 4U>{shape[0], schedule.payload.size(), schedule.bits, 2U})
        word(a);
    for (const auto& r : rows)
        for (const auto a : std::array<std::size_t, 4U>{r.logical, r.body.size(), r.bits, r.mode})
            word(a);
    for (const auto a : std::array<std::size_t, 4U>{m, encoded->payload.size(), encoded->bits, 3U})
        word(a);
    packet.insert(packet.end(), schedule.payload.begin(), schedule.payload.end());
    for (const auto& r : rows)
        packet.insert(packet.end(), r.body.begin(), r.body.end());
    const auto lb = std::as_bytes(std::span<const std::uint8_t>(encoded->payload));
    packet.insert(packet.end(), lb.begin(), lb.end());
    word(atom::crc(packet));
    need(packet.size() == total, Fault::geometry);
    js::cancel(stop);
    return Packed{Candidate{std::move(packet), work, 0U}, std::move(raw[1])};
}
}  // namespace detail
[[nodiscard]] inline Restored decode(View wire, std::size_t budget, std::size_t output_cap,
                                     const std::atomic_bool* stop = nullptr) {
    js::cancel(stop);
    need(budget >= named && wire.size() >= fixed && wire.size() < maximum &&
             std::ranges::equal(wire.first(magic.size()), magic),
         Fault::geometry);
    const auto n = static_cast<std::size_t>(atom::get(wire, 8U, 4U));
    const auto c = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    need(n > 0U && n <= maximum && c > 0U && c <= jl::kMaxPhrases && c <= n / 4U && wire.size() < n &&
             n <= output_cap && output_cap <= maximum && atom::get(wire, 16U, 4U) == 4U &&
             atom::get(wire, 20U, 4U) == 0U,
         Fault::geometry);
    const auto end = wire.size() - 4U;
    need(atom::get(wire, end, 4U) == atom::crc(wire.first(end)), Fault::canonical);
    std::array<detail::Row, 4U> rows{};
    detail::Sizes sizes{};
    auto cursor = payload;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto at = 24U + 16U * i;
        const auto l = static_cast<std::size_t>(atom::get(wire, at, 4U)),
                   p = static_cast<std::size_t>(atom::get(wire, at + 4U, 4U));
        const auto k = atom::get(wire, at + 8U, 4U), mode = atom::get(wire, at + 12U, 4U);
        need(l <= maximum && cursor <= end && p <= end - cursor, Fault::geometry);
        if (i == 0U)
            need(mode == 2U && p > 0U && k >= 34U && k <= 28U * n + 48U && p == (k + 7U) / 8U, Fault::geometry);
        else if (i == 3U)
            need(mode == 3U && l > 0U && p > 0U && p < l && k >= 34U && k <= 112U * l + 34U && p == (k + 7U) / 8U,
                 Fault::geometry);
        else if (mode == 0U)
            need(p == l && k == 0U, Fault::geometry);
        else
            need(mode == 1U && l > 0U && p > 0U && p < l && k >= 34U && k <= 112U * l + 34U && p == (k + 7U) / 8U,
                 Fault::geometry);
        rows[i] = {l, p, k, mode, wire.subspan(cursor, p)};
        sizes[i] = l;
        cursor += p;
    }
    need(cursor == end, Fault::geometry);
    detail::geometry(n, c, sizes);
    auto schedule = js::decode({n, c, sizes[3]}, rows[0].bytes, rows[0].bits, budget, stop);
    Work work{};
    work.prior_rows.schedule = schedule.work;
    work.prior_rows.schedule_bits = rows[0].bits;
    work.prior_rows.schedule_stored = rows[0].stored;
    std::array<Bytes, 2U> decoded{};
    for (std::size_t j = 0U; j < decoded.size(); ++j) {
        js::cancel(stop);
        const auto& row = rows[j + 1U];
        if (row.mode == 0U) {
            need(row.logical == 0U || !ac::encode(row.bytes, row.logical - 1U), Fault::canonical);
            decoded[j].assign(row.bytes.begin(), row.bytes.end());
        } else
            decoded[j] = ac::decode(row.bytes, row.bits, row.logical).bytes;
        need(decoded[j].size() == row.logical && decoded[j].capacity() <= row.logical, Fault::budget);
        prior::detail::count_byte(work.prior_rows, row.logical, row.stored, row.mode);
    }
    const auto& literal = rows[3];
    auto cold = detail::restore(n, c, schedule.control, decoded[0], decoded[1], schedule.length, literal.logical,
                                literal.bytes, literal.bits, stop);
    work.prior_rows.distance = cold.rank;
    work.literal = cold.literal;
    work.generic_literal = cold.generic;
    work.literal_stored = literal.stored;
    work.literal_bits = literal.bits;
    work.read_bits = cold.reads;
    need(wire.size() == fixed + work.prior_rows.schedule_stored + work.prior_rows.byte_stored + work.literal_stored,
         Fault::geometry);
    return {std::move(cold.output), std::move(cold.distance), work, cold.resolution};
}
[[nodiscard]] inline std::optional<Candidate> encode_phrase(View input, const sp::Plan& plan, std::size_t incumbent,
                                                            Admission limits, const std::atomic_bool* stop = nullptr) {
    prior::detail::admit(input, incumbent, limits);
    need(limits.named_bytes >= named, Fault::budget);
    js::cancel(stop);
    auto built = [&]() -> std::optional<detail::Packed> {
        auto raw = sp::pack_raw_lanes(input, plan, {sp::kLaneRawMaximum + sizeof(sp::Lanes), limits.verify_bytes});
        for (const auto& row : raw)
            need(row.capacity() <= row.size(), Fault::budget);
        const auto c = plan.phrases.size();
        {
            const auto old = sp::decode_raw_lanes(input.size(), c, raw, limits.output_cap);
            need(old.capacity() <= input.size() && std::ranges::equal(old, input), Fault::canonical);
        }
        if (c == 0U || raw[3].empty() || incumbent <= fixed) {
            js::cancel(stop);
            return std::nullopt;
        }
        auto distance =
            cr::encode(input, {raw[0], raw[1], raw[2], raw[3]}, c, {limits.named_bytes, limits.verify_bytes});
        js::cancel(stop);
        return detail::assemble(input, plan, std::move(raw), std::move(distance), incumbent, limits.named_bytes, stop);
    }();
    if (!built) {
        js::cancel(stop);
        return std::nullopt;
    }
    auto cold = decode(built->candidate.body, limits.named_bytes, limits.output_cap, stop);
    need(cold.work == built->candidate.work && std::ranges::equal(cold.bytes, input) &&
             cold.distance_plane == built->known_distance,
         Fault::canonical);
    built->candidate.rank_resolution_probes = cold.rank_resolution_probes;
    js::cancel(stop);
    return std::move(built->candidate);
}
}  // namespace flitz::research::cr_joint_literal_frame

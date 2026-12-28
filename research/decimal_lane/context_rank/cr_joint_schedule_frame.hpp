// Original private CR-JS complete carrier; never a production/default format.
#pragma once

#include "context_rank_frame.hpp"
#include "cr_joint_schedule_reference.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_schedule_frame {
namespace js = flitz::research::cr_joint_schedule;
namespace old = flitz::research::context_rank_frame;
namespace cr = flitz::research::context_rank;
namespace af = flitz::research::adaptive_frame;
namespace ac = flitz::research::adaptive_context;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace atom = flitz::research::selected_phrase_dependencies::wire;
using js::Bytes;
using js::Fault;
using js::need;
using js::View;
using Admission = old::Admission;
inline constexpr std::array<std::byte, 8U> magic{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                 std::byte{'J'}, std::byte{'S'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::size_t fixed = 92U, payload = 88U, outer = 64U;
inline constexpr std::size_t named = old::kNamed + js::named_bytes + 5U * js::max_n + 4096U;
static_assert(fixed == 24U + 4U * 16U + 4U && named == 3220999U && old::kOldRaw == sp::kLaneRawMaximum);
struct Work {
    js::Work schedule{};
    std::size_t schedule_stored{}, schedule_bits{}, byte_logical{}, byte_stored{}, raw{}, arithmetic{};
    cr::Work distance{};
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
struct Spec {
    std::size_t logical{}, stored{};
    std::uint32_t bits{}, mode{};
    View bytes{};
};
inline void geometry(std::size_t n, std::size_t c, const Sizes& sizes) {
    need(n > 0U && n <= js::max_n && c > 0U && c <= n / 4U && sizes[0] == 2U * c + 1U && sizes[1] == c &&
             sizes[2] <= (15U * c + 7U) / 8U && sizes[3] > 0U && sizes[3] <= n - 4U * c,
         Fault::geometry);
}
inline void admit(View source, std::size_t incumbent, Admission limits) {
    need(!source.empty() && source.size() <= js::max_n && incumbent > 0U && incumbent <= source.size() &&
             limits.named_bytes >= named && limits.body_cap >= incumbent && limits.body_cap <= js::max_n &&
             source.size() <= limits.output_cap && limits.output_cap <= js::max_n &&
             source.size() <= limits.verify_bytes && limits.verify_bytes <= js::max_n,
         Fault::budget);
}
inline void word(Bytes& out, std::size_t value) {
    need(value <= 0xffffffffULL, Fault::geometry);
    atom::put(out, static_cast<std::uint32_t>(value), 4U);
}
inline void count_byte(Work& w, std::size_t logical, std::size_t stored, std::uint32_t mode) {
    w.byte_logical += logical;
    w.byte_stored += stored;
    if (mode == 0U)
        ++w.raw;
    else
        ++w.arithmetic;
}
struct Packed {
    Candidate candidate;
    Bytes distance;
};
[[nodiscard]] inline std::optional<Packed> assemble(sp::Lanes raw, cr::Packed transformed, std::size_t n, std::size_t c,
                                                    std::size_t incumbent, std::size_t budget,
                                                    const std::atomic_bool* stop) {
    const Sizes sizes{2U * c + 1U, transformed.tags.size(), transformed.tail.size(), raw[3].size()};
    geometry(n, c, sizes);
    need(transformed.work.repeat + transformed.work.ranked + transformed.work.fresh == c &&
             transformed.work.tail_bits <= 15U * c && sizes[2] == (transformed.work.tail_bits + 7U) / 8U &&
             raw[1].size() == 2U * c,
         Fault::geometry);
    if (incumbent <= fixed)
        return std::nullopt;
    std::size_t left = incumbent - fixed - 1U;
    auto schedule = js::encode({n, c, sizes[3]}, raw[0], raw[2], left, budget, stop);
    if (!schedule.retained) {
        js::cancel(stop);
        return std::nullopt;
    }
    need(schedule.payload.size() <= left && schedule.payload.capacity() <= left, Fault::budget);
    left -= schedule.payload.size();
    Work work{};
    work.schedule = schedule.work;
    work.schedule_bits = schedule.bits;
    work.schedule_stored = schedule.payload.size();
    work.distance = transformed.work;
    std::array<Bytes, 3U> lanes{std::move(transformed.tags), std::move(transformed.tail), std::move(raw[3])};
    std::array<std::optional<af::detail::Row>, 3U> chosen{};
    for (std::size_t i = 0U; i < chosen.size(); ++i) {
        js::cancel(stop);
        chosen[i].emplace(af::detail::choose(std::move(lanes[i])));
        const auto& row = *chosen[i];
        need(row.logical == sizes[i + 1U] && row.body.size() <= row.logical && row.body.capacity() <= row.logical,
             Fault::budget);
        if (row.body.size() > left) {
            js::cancel(stop);
            return std::nullopt;
        }
        left -= row.body.size();
        count_byte(work, row.logical, row.body.size(), row.mode);
    }
    const auto total = fixed + work.schedule_stored + work.byte_stored;
    need(total < incumbent && total < n, Fault::geometry);
    Bytes packet;
    packet.reserve(total);
    need(packet.capacity() <= total, Fault::budget);
    packet.insert(packet.end(), magic.begin(), magic.end());
    word(packet, n);
    word(packet, c);
    word(packet, 4U);
    word(packet, 0U);
    for (const auto x : std::array<std::size_t, 4U>{sizes[0], schedule.payload.size(), schedule.bits, 2U})
        word(packet, x);
    for (const auto& item : chosen) {
        const auto& row = *item;
        for (const auto x : std::array<std::size_t, 4U>{row.logical, row.body.size(), row.bits, row.mode})
            word(packet, x);
    }
    packet.insert(packet.end(), schedule.payload.begin(), schedule.payload.end());
    for (const auto& item : chosen)
        packet.insert(packet.end(), item->body.begin(), item->body.end());
    word(packet, atom::crc(packet));
    need(packet.size() == total, Fault::geometry);
    js::cancel(stop);
    return Packed{Candidate{std::move(packet), work, 0U}, std::move(raw[1])};
}
}  // namespace detail

[[nodiscard]] inline Restored decode(View wire, std::size_t budget, std::size_t output_cap,
                                     const std::atomic_bool* stop = nullptr) {
    js::cancel(stop);
    need(budget >= named && wire.size() >= fixed && wire.size() < js::max_n &&
             std::ranges::equal(wire.first(magic.size()), magic),
         Fault::geometry);
    const auto n = static_cast<std::size_t>(atom::get(wire, 8U, 4U));
    const auto c = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    need(n > 0U && n <= js::max_n && c > 0U && c <= n / 4U && wire.size() < n && n <= output_cap &&
             output_cap <= js::max_n && atom::get(wire, 16U, 4U) == 4U && atom::get(wire, 20U, 4U) == 0U,
         Fault::geometry);
    const auto end = wire.size() - 4U;
    need(atom::get(wire, end, 4U) == atom::crc(wire.first(end)), Fault::canonical);
    std::array<detail::Spec, 4U> rows{};
    detail::Sizes sizes{};
    auto cursor = payload;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto at = 24U + 16U * i;
        const auto logical = static_cast<std::size_t>(atom::get(wire, at, 4U));
        const auto stored = static_cast<std::size_t>(atom::get(wire, at + 4U, 4U));
        const auto bits = atom::get(wire, at + 8U, 4U), mode = atom::get(wire, at + 12U, 4U);
        need(logical <= js::max_n && cursor <= end && stored <= end - cursor, Fault::geometry);
        if (i == 0U)
            need(mode == 2U && stored > 0U && bits >= 34U && bits <= 28U * n + 48U && stored == (bits + 7U) / 8U,
                 Fault::geometry);
        else if (mode == 0U)
            need(stored == logical && bits == 0U, Fault::geometry);
        else
            need(mode == 1U && logical > 0U && stored > 0U && stored < logical && bits >= 34U &&
                     bits <= 112U * logical + 34U && stored == (bits + 7U) / 8U,
                 Fault::geometry);
        rows[i] = {logical, stored, bits, mode, wire.subspan(cursor, stored)};
        sizes[i] = logical;
        cursor += stored;
    }
    need(cursor == end, Fault::geometry);
    detail::geometry(n, c, sizes);
    // All declarations, CRC, exact row partition and caps admitted before allocation.
    auto schedule = js::decode({n, c, sizes[3]}, rows[0].bytes, rows[0].bits, budget, stop);
    Work work{};
    work.schedule = schedule.work;
    work.schedule_bits = rows[0].bits;
    work.schedule_stored = rows[0].stored;
    std::array<Bytes, 3U> decoded{};
    for (std::size_t j = 0U; j < decoded.size(); ++j) {
        js::cancel(stop);
        const auto& row = rows[j + 1U];
        if (row.mode == 0U) {
            need(row.logical == 0U || !ac::encode(row.bytes, row.logical - 1U).has_value(), Fault::canonical);
            decoded[j].assign(row.bytes.begin(), row.bytes.end());
        } else
            decoded[j] = ac::decode(row.bytes, row.bits, row.logical).bytes;
        need(decoded[j].size() == row.logical && decoded[j].capacity() <= row.logical, Fault::budget);
        detail::count_byte(work, row.logical, row.stored, row.mode);
    }
    js::cancel(stop);
    auto restored =
        cr::decode(n, c, {schedule.control, decoded[0], decoded[1], schedule.length, decoded[2]}, {budget, n});
    work.distance = restored.work;
    need(restored.source.size() == n && restored.source.capacity() <= n && restored.distance.size() == 2U * c &&
             wire.size() == fixed + work.schedule_stored + work.byte_stored,
         Fault::geometry);
    js::cancel(stop);
    return {std::move(restored.source), std::move(restored.distance), work, restored.rank_resolution_probes};
}
[[nodiscard]] inline std::optional<Candidate> encode_phrase(View input, const sp::Plan& plan, std::size_t incumbent,
                                                            Admission limits, const std::atomic_bool* stop = nullptr) {
    detail::admit(input, incumbent, limits);
    js::cancel(stop);
    auto packed = [&]() -> std::optional<detail::Packed> {
        auto raw = sp::pack_raw_lanes(input, plan, {old::kOldRaw + sizeof(sp::Lanes), limits.verify_bytes});
        for (const auto& r : raw)
            need(r.capacity() <= r.size(), Fault::budget);
        const auto c = plan.phrases.size();
        {
            const auto prior = sp::decode_raw_lanes(input.size(), c, raw, limits.output_cap);
            need(prior.capacity() <= input.size() && std::ranges::equal(prior, input), Fault::canonical);
        }
        js::cancel(stop);
        if (c == 0U || incumbent <= fixed)
            return std::nullopt;
        auto transformed =
            cr::encode(input, {raw[0], raw[1], raw[2], raw[3]}, c, {limits.named_bytes, limits.verify_bytes});
        js::cancel(stop);
        return detail::assemble(std::move(raw), std::move(transformed), input.size(), c, incumbent, limits.named_bytes,
                                stop);
    }();  // All lane and model owners retired before cold verification.
    if (!packed) {
        js::cancel(stop);
        return std::nullopt;
    }
    const auto cold = decode(packed->candidate.body, limits.named_bytes, limits.output_cap, stop);
    need(cold.work == packed->candidate.work && std::ranges::equal(cold.bytes, input) &&
             cold.distance_plane == packed->distance,
         Fault::canonical);
    packed->candidate.rank_resolution_probes = cold.rank_resolution_probes;
    js::cancel(stop);
    return std::move(packed->candidate);
}
}  // namespace flitz::research::cr_joint_schedule_frame

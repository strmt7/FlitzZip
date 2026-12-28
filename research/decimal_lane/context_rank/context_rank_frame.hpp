#pragma once

// Original private fixed causal-distance carrier; existing formats remain
// separate. The older phrase schedule and adaptive byte-row coder are reused,
// not a new codec default or device path.
#include "adaptive_context_frame.hpp"
#include "context_rank_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::context_rank_frame {
namespace ac = flitz::research::adaptive_context;
namespace af = flitz::research::adaptive_frame;
namespace cr = flitz::research::context_rank;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace atom = flitz::research::selected_phrase_dependencies::wire;
using ac::Bytes;
using ac::Fault;
using ac::need;
using ac::View;
using Lanes = std::array<Bytes, 5U>;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'R'},
                                                  std::byte{'0'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::size_t kFixed = 108U, kPayload = 104U;
inline constexpr std::size_t kOldRaw = 114691U, kRaw = 129027U, kNamed = 2454532U;
static_assert(kFixed == 24U + 5U * 16U + 4U && kOldRaw == cr::kOldRawMaximum && kOldRaw == sp::kLaneRawMaximum &&
              kRaw == cr::kRawMaximum && kNamed == cr::kNamed);
struct Admission {
    std::size_t named_bytes{}, body_cap{}, output_cap{};
    std::uint64_t verify_bytes{};
};
struct Work {
    std::size_t lane_count{}, arithmetic{}, raw{}, logical{}, stored{};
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
using Sizes = std::array<std::size_t, 5U>;
[[nodiscard]] inline Sizes sizes_of(const Lanes& lanes) {
    return {lanes[0].size(), lanes[1].size(), lanes[2].size(), lanes[3].size(), lanes[4].size()};
}
inline void geometry(std::size_t n, std::size_t count, const Sizes& sizes) {
    need(n != 0U && n <= ac::kMaxLogical && count != 0U && count <= n / 4U, Fault::frame);
    const auto tail = (15U * count + 7U) / 8U;
    const auto bound = n + 2U * count + 3U + tail;
    need(bound <= kRaw && sizes[0] >= count + 1U && sizes[0] <= 3U * (count + 1U) && sizes[1] == count &&
             sizes[2] <= tail && sizes[3] == 2U * count && sizes[4] != 0U && sizes[4] <= n - 4U * count,
         Fault::frame);
    std::size_t sum = 0U;
    for (const auto size : sizes) {
        need(size <= ac::kMaxLogical && size <= bound - sum, Fault::frame);
        sum += size;
    }
}
inline void admitted(View source, std::size_t incumbent, Admission limits) {
    need(!source.empty() && source.size() <= ac::kMaxLogical && incumbent != 0U && incumbent <= source.size() &&
             limits.named_bytes >= kNamed && incumbent <= limits.body_cap && limits.body_cap <= ac::kMaxLogical &&
             source.size() <= limits.output_cap && limits.output_cap <= ac::kMaxLogical &&
             source.size() <= limits.verify_bytes && limits.verify_bytes <= ac::kMaxLogical,
         Fault::extent);
}
inline void word(Bytes& out, std::size_t value) {
    need(value <= 0xffffffffULL, Fault::extent);
    atom::put(out, static_cast<std::uint32_t>(value), 4U);
}
inline void count_row(Work& work, std::size_t logical, std::size_t stored, std::uint32_t mode) {
    ++work.lane_count;
    work.logical += logical;
    work.stored += stored;
    if (mode == 0U)
        ++work.raw;
    else
        ++work.arithmetic;
}
struct PackedFrame {
    Candidate candidate;
    Bytes original_distance;
};
[[nodiscard]] inline std::optional<PackedFrame> body(Lanes lanes, cr::Work distance, Bytes original_distance,
                                                     std::size_t n, std::size_t count, std::size_t incumbent) {
    const auto sizes = sizes_of(lanes);
    geometry(n, count, sizes);
    need(distance.repeat + distance.ranked + distance.fresh == count && distance.tail_bits <= 15U * count &&
             sizes[2] == (distance.tail_bits + 7U) / 8U && original_distance.size() == 2U * count,
         Fault::frame);
    if (kFixed >= incumbent)
        return std::nullopt;
    std::array<std::optional<af::detail::Row>, 5U> selected{};
    Work work{};
    work.distance = distance;
    std::size_t remaining = incumbent - kFixed - 1U;  // exact strict upper boundary
    for (std::size_t i = 0U; i < selected.size(); ++i) {
        selected[i].emplace(af::detail::choose(std::move(lanes[i])));
        const auto& row = *selected[i];
        need(row.logical == sizes[i] && row.body.size() <= row.logical && row.body.capacity() <= row.logical,
             Fault::extent);
        if (row.body.size() > remaining)
            return std::nullopt;
        remaining -= row.body.size();
        count_row(work, row.logical, row.body.size(), row.mode);
    }
    const auto total = kFixed + work.stored;
    need(total < incumbent && total < n, Fault::frame);
    Bytes packet;
    packet.reserve(total);
    need(packet.capacity() <= total, Fault::extent);
    packet.insert(packet.end(), kMagic.begin(), kMagic.end());
    word(packet, n);
    word(packet, count);
    word(packet, 5U);
    word(packet, 0U);
    for (const auto& item : selected) {
        const auto& row = *item;
        for (const auto value : std::array<std::size_t, 4U>{row.logical, row.body.size(), row.bits, row.mode})
            word(packet, value);
    }
    for (const auto& item : selected)
        packet.insert(packet.end(), item->body.begin(), item->body.end());
    word(packet, atom::crc(packet));
    need(packet.size() == total, Fault::frame);
    return PackedFrame{Candidate{std::move(packet), work, 0U}, std::move(original_distance)};
}
struct Spec {
    std::size_t logical{}, stored{};
    std::uint32_t bits{}, mode{};
    View payload{};
};
}  // namespace detail

[[nodiscard]] inline Restored decode(View wire, std::size_t budget, std::size_t output_cap) {
    need(budget >= kNamed && wire.size() >= kFixed && wire.size() < ac::kMaxLogical &&
             std::ranges::equal(wire.first(kMagic.size()), kMagic),
         Fault::frame);
    const auto n = static_cast<std::size_t>(atom::get(wire, 8U, 4U));
    const auto count = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    need(n > 0U && n <= ac::kMaxLogical && wire.size() < n && n <= output_cap && output_cap <= ac::kMaxLogical &&
             atom::get(wire, 16U, 4U) == 5U && atom::get(wire, 20U, 4U) == 0U,
         Fault::frame);
    const auto end = wire.size() - 4U;
    need(atom::get(wire, end, 4U) == atom::crc(wire.first(end)), Fault::frame);
    std::array<detail::Spec, 5U> descriptors{};
    detail::Sizes logical{};
    auto cursor = kPayload;
    for (std::size_t i = 0U; i < descriptors.size(); ++i) {
        const auto at = 24U + 16U * i;
        const auto raw = static_cast<std::size_t>(atom::get(wire, at, 4U));
        const auto stored = static_cast<std::size_t>(atom::get(wire, at + 4U, 4U));
        const auto bits = atom::get(wire, at + 8U, 4U);
        const auto mode = atom::get(wire, at + 12U, 4U);
        need(raw <= ac::kMaxLogical && cursor <= end && stored <= end - cursor, Fault::frame);
        if (mode == 0U)
            need(stored == raw && bits == 0U, Fault::frame);
        else
            need(mode == 1U && raw > 0U && stored > 0U && stored < raw && bits >= 34U && bits <= 112U * raw + 34U &&
                     stored == (bits + 7U) / 8U,
                 Fault::frame);
        descriptors[i] = {raw, stored, bits, mode, wire.subspan(cursor, stored)};
        logical[i] = raw;
        cursor += stored;
    }
    need(cursor == end, Fault::frame);
    detail::geometry(n, count, logical);  // complete declarations before allocations
    Lanes lanes{};
    Work work{};
    for (std::size_t i = 0U; i < lanes.size(); ++i) {
        const auto& row = descriptors[i];
        if (row.mode == 0U) {
            need(row.logical == 0U || !ac::encode(row.payload, row.logical - 1U).has_value(), Fault::canonical);
            lanes[i].assign(row.payload.begin(), row.payload.end());
        } else
            lanes[i] = ac::decode(row.payload, row.bits, row.logical).bytes;
        need(lanes[i].size() == row.logical && lanes[i].capacity() <= row.logical, Fault::extent);
        detail::count_row(work, row.logical, row.stored, row.mode);
    }
    auto restored = cr::decode(n, count, {lanes[0], lanes[1], lanes[2], lanes[3], lanes[4]}, cr::Admission{budget, n});
    work.distance = restored.work;
    need(restored.source.size() == n && restored.source.capacity() <= n && restored.distance.size() == 2U * count &&
             wire.size() == kFixed + work.stored,
         Fault::extent);
    return {std::move(restored.source), std::move(restored.distance), work, restored.rank_resolution_probes};
}

[[nodiscard]] inline std::optional<Candidate> encode_phrase(View input, const sp::Plan& plan, std::size_t incumbent,
                                                            Admission limits) {
    detail::admitted(input, incumbent, limits);
    auto result = [&]() -> std::optional<detail::PackedFrame> {
        auto old = sp::pack_raw_lanes(input, plan, sp::LaneAdmission{kOldRaw + sizeof(sp::Lanes), limits.verify_bytes});
        for (const auto& row : old)
            need(row.capacity() <= row.size(), Fault::extent);
        const auto count = plan.phrases.size();
        {  // Verify exact existing cold semantics before any early no-offer.
            const auto prior = sp::decode_raw_lanes(input.size(), count, old, limits.output_cap);
            need(prior.capacity() <= input.size() && std::ranges::equal(prior, input), Fault::canonical);
        }
        if (count == 0U || kFixed >= incumbent)
            return std::nullopt;
        auto transformed = cr::encode(input, {old[0], old[1], old[2], old[3]}, count,
                                      cr::Admission{limits.named_bytes, limits.verify_bytes});
        Lanes lanes{std::move(old[0]), std::move(transformed.tags), std::move(transformed.tail), std::move(old[2]),
                    std::move(old[3])};
        return detail::body(std::move(lanes), transformed.work, std::move(old[1]), input.size(), count, incumbent);
    }();  // All row bodies and compression model owners retired before cold.
    if (!result)
        return std::nullopt;
    const auto cold = decode(result->candidate.body, limits.named_bytes, limits.output_cap);
    need(cold.work == result->candidate.work && std::ranges::equal(cold.bytes, input) &&
             cold.distance_plane == result->original_distance,
         Fault::canonical);
    result->candidate.rank_resolution_probes = cold.rank_resolution_probes;
    return std::move(result->candidate);
}
}  // namespace flitz::research::context_rank_frame

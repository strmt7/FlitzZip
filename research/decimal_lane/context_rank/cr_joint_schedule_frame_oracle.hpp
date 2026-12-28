// Independent private CR-JS complete carrier. Existing independent CR and
// adaptive byte-row oracles are reused, never the primary JS frame parser.
#pragma once

#include "cr_joint_schedule_frame.hpp"
#include "cr_joint_schedule_oracle.hpp"
#include "context_rank_frame_oracle.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_schedule_frame_oracle {
namespace f = flitz::research::cr_joint_schedule_frame;
namespace s = flitz::research::cr_joint_schedule::oracle;
namespace j = flitz::research::cr_joint_schedule;
namespace old = flitz::research::context_rank_frame_oracle;
namespace d = flitz::research::context_rank_oracle;
namespace a = flitz::research::adaptive_oracle;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
using d::ensure;
using f::Bytes;
using f::View;
inline constexpr std::array<unsigned, 8U> kind{70U, 90U, 67U, 82U, 74U, 83U, 48U, 49U};
inline constexpr std::size_t maximum = 65536U, named = 3220999U, fixed = 92U;
namespace detail {
using Sizes = std::array<std::size_t, 4U>;
inline void sizes(std::size_t n, std::size_t phrases, const Sizes& raw) {
    ensure(n > 0U && n <= maximum && phrases > 0U && phrases <= n / 4U);
    const auto tail_bits = 15U * phrases;
    ensure(raw[0] == phrases + phrases + 1U && raw[1] == phrases &&
           raw[2] <= tail_bits / 8U + static_cast<std::size_t>(tail_bits % 8U != 0U) && raw[3] > 0U &&
           raw[3] <= n - 4U * phrases);
}
struct Intermediate {
    f::Candidate candidate;
    Bytes known_distance;
};
[[nodiscard]] inline std::optional<Intermediate> assemble(sp::Lanes input,
                                                          flitz::research::context_rank::Packed representation,
                                                          std::size_t n, std::size_t phrases, std::size_t ceiling,
                                                          std::size_t budget, const std::atomic_bool* stop) {
    const Sizes shape{2U * phrases + 1U, representation.tags.size(), representation.tail.size(), input[3].size()};
    sizes(n, phrases, shape);
    const auto w = representation.work;
    ensure(w.repeat + w.ranked + w.fresh == phrases && w.tail_bits <= 15U * phrases &&
           shape[2] == w.tail_bits / 8U + static_cast<std::size_t>(w.tail_bits % 8U != 0U) &&
           input[1].size() == 2U * phrases);
    if (ceiling <= fixed)
        return std::nullopt;
    auto schedule = s::encode({n, phrases, shape[3]}, input[0], input[2], ceiling - 1U - fixed, budget, stop);
    if (!schedule.retained) {
        s::independent::stop(stop);
        return std::nullopt;
    }
    ensure(schedule.payload.capacity() <= ceiling - 1U - fixed);
    std::size_t extent = fixed + schedule.payload.size();
    ensure(extent < ceiling);
    std::array<old::detail::Column, 3U> columns{};
    std::array<Bytes, 3U> raw{std::move(representation.tags), std::move(representation.tail), std::move(input[3])};
    f::Work result{};
    result.schedule = schedule.work;
    result.schedule_stored = schedule.payload.size();
    result.schedule_bits = schedule.bits;
    result.distance = w;
    for (std::size_t i = 0U; i < columns.size(); ++i) {
        s::independent::stop(stop);
        columns[i] = old::detail::row(std::move(raw[i]));
        const auto& c = columns[i];
        ensure(c.logical == shape[i + 1U] && c.payload.size() <= c.logical && c.payload.capacity() <= c.logical);
        if (c.payload.size() >= ceiling - extent) {
            s::independent::stop(stop);
            return std::nullopt;
        }
        extent += c.payload.size();
        result.byte_logical += c.logical;
        result.byte_stored += c.payload.size();
        result.arithmetic += static_cast<std::size_t>(c.mode == 1U);
        result.raw += static_cast<std::size_t>(c.mode == 0U);
    }
    ensure(extent == fixed + result.schedule_stored + result.byte_stored && extent < n);
    Bytes packet(extent);
    ensure(packet.capacity() <= extent);
    for (std::size_t i = 0U; i < kind.size(); ++i)
        packet[i] = static_cast<std::byte>(kind[i]);
    auto save = [&](std::size_t at, std::size_t v) { old::detail::save(packet, at, v); };
    save(8U, n);
    save(12U, phrases);
    save(16U, 4U);
    save(20U, 0U);
    save(24U, shape[0]);
    save(28U, schedule.payload.size());
    save(32U, schedule.bits);
    save(36U, 2U);
    std::size_t next = 88U;
    auto transfer = [&](View source) {
        ensure(next <= extent - 4U && source.size() <= extent - 4U - next);
        std::copy(source.begin(), source.end(), packet.begin() + static_cast<std::ptrdiff_t>(next));
        next += source.size();
    };
    transfer(schedule.payload);
    for (std::size_t i = 0U; i < columns.size(); ++i) {
        const auto& c = columns[i];
        const auto h = 40U + 16U * i;
        save(h, c.logical);
        save(h + 4U, c.payload.size());
        save(h + 8U, c.bits);
        save(h + 12U, c.mode);
        transfer(c.payload);
    }
    ensure(next == extent - 4U);
    save(next, old::detail::crc32(View(packet).first(next)));
    s::independent::stop(stop);
    return Intermediate{{std::move(packet), result, 0U}, std::move(input[1])};
}
struct Column {
    std::size_t logical{}, stored{}, offset{};
    std::uint32_t bits{}, mode{};
};
}  // namespace detail
[[nodiscard]] inline f::Restored decode(View packet, std::size_t budget, std::size_t output,
                                        const std::atomic_bool* stop = nullptr) {
    s::independent::stop(stop);
    ensure(budget >= named && packet.size() >= fixed && packet.size() < maximum);
    for (std::size_t j = 0U; j < kind.size(); ++j)
        ensure(std::to_integer<unsigned>(packet[j]) == kind[j]);
    auto load = [&](std::size_t at) { return old::detail::load(packet, at); };
    const auto n = static_cast<std::size_t>(load(8U)), phrases = static_cast<std::size_t>(load(12U));
    ensure(n > 0U && n <= maximum && phrases > 0U && phrases <= n / 4U && packet.size() < n && n <= output &&
           output <= maximum && load(16U) == 4U && load(20U) == 0U);
    const auto finish = packet.size() - 4U;
    ensure(old::detail::crc32(packet.first(finish)) == load(finish));
    std::array<detail::Column, 4U> columns{};
    detail::Sizes raw{};
    std::size_t at = 88U;
    for (std::size_t i = 0U; i < columns.size(); ++i) {
        const auto h = 24U + 16U * i;
        const auto logical = static_cast<std::size_t>(load(h)), stored = static_cast<std::size_t>(load(h + 4U));
        const auto bits = load(h + 8U), mode = load(h + 12U);
        ensure(logical <= maximum && at <= finish && stored <= finish - at);
        if (i == 0U)
            ensure(mode == 2U && stored > 0U && bits >= 34U && bits <= 28U * n + 48U &&
                   stored == bits / 8U + static_cast<std::size_t>(bits % 8U != 0U));
        else if (mode == 0U)
            ensure(stored == logical && bits == 0U);
        else
            ensure(mode == 1U && logical > 0U && stored > 0U && stored < logical && bits >= 34U &&
                   bits <= 112U * logical + 34U && stored == bits / 8U + static_cast<std::size_t>(bits % 8U != 0U));
        columns[i] = {logical, stored, at, bits, mode};
        raw[i] = logical;
        at += stored;
    }
    ensure(at == finish);
    detail::sizes(n, phrases, raw);
    const auto& row = columns.front();
    auto schedule = s::decode({n, phrases, raw[3]}, packet.subspan(row.offset, row.stored), row.bits, budget, stop);
    f::Work result{};
    result.schedule = schedule.work;
    result.schedule_stored = row.stored;
    result.schedule_bits = row.bits;
    std::array<Bytes, 3U> lanes{};
    for (std::size_t i = 0U; i < lanes.size(); ++i) {
        s::independent::stop(stop);
        const auto& c = columns[i + 1U];
        const auto data = packet.subspan(c.offset, c.stored);
        if (c.mode == 0U) {
            ensure(c.logical == 0U || !a::encode(data, c.logical - 1U).has_value());
            lanes[i] = Bytes(data.begin(), data.end());
        } else
            lanes[i] = a::decode(data, c.bits, c.logical).bytes;
        ensure(lanes[i].size() == c.logical && lanes[i].capacity() <= c.logical);
        result.byte_logical += c.logical;
        result.byte_stored += c.stored;
        result.raw += static_cast<std::size_t>(c.mode == 0U);
        result.arithmetic += static_cast<std::size_t>(c.mode == 1U);
    }
    s::independent::stop(stop);
    auto restored =
        d::decode(n, phrases, {schedule.control, lanes[0], lanes[1], schedule.length, lanes[2]}, {budget, n});
    result.distance = restored.work;
    ensure(restored.source.size() == n && restored.source.capacity() <= n && restored.distance.size() == 2U * phrases &&
           packet.size() == fixed + result.schedule_stored + result.byte_stored);
    s::independent::stop(stop);
    return {std::move(restored.source), std::move(restored.distance), result, restored.rank_resolution_probes};
}

[[nodiscard]] inline std::optional<f::Candidate> phrase(View source, const sp::Plan& plan, std::size_t incumbent,
                                                        f::Admission limits, const std::atomic_bool* stop = nullptr) {
    ensure(!source.empty() && source.size() <= maximum && incumbent > 0U && incumbent <= source.size() &&
           limits.named_bytes >= named && limits.body_cap >= incumbent && limits.body_cap <= maximum &&
           limits.output_cap >= source.size() && limits.output_cap <= maximum && limits.verify_bytes >= source.size() &&
           limits.verify_bytes <= maximum);
    s::independent::stop(stop);
    const auto material = [&]() -> std::optional<detail::Intermediate> {
        auto raw = sp::pack_raw_lanes(source, plan, {114691U + sizeof(sp::Lanes), limits.verify_bytes});
        for (const auto& item : raw)
            ensure(item.capacity() <= item.size());
        const auto count = plan.phrases.size();
        {
            const auto prior = sp::decode_raw_lanes(source.size(), count, raw, limits.output_cap);
            ensure(prior.capacity() <= source.size() && std::ranges::equal(prior, source));
        }
        s::independent::stop(stop);
        if (count == 0U || incumbent <= fixed)
            return std::nullopt;
        auto transformed =
            d::encode(source, {raw[0], raw[1], raw[2], raw[3]}, count, {limits.named_bytes, limits.verify_bytes});
        s::independent::stop(stop);
        return detail::assemble(std::move(raw), std::move(transformed), source.size(), count, incumbent,
                                limits.named_bytes, stop);
    }();
    if (!material) {
        s::independent::stop(stop);
        return std::nullopt;
    }
    const auto cold = decode(material->candidate.body, limits.named_bytes, limits.output_cap, stop);
    ensure(cold.work == material->candidate.work && cold.bytes.size() == source.size() &&
           std::ranges::equal(cold.bytes, source) && cold.distance_plane == material->known_distance);
    // Material owns complete exact bytes. Copy only after verified cold closure;
    // the conservative named budget includes this bounded return body.
    f::Candidate result{material->candidate.body, material->candidate.work, cold.rank_resolution_probes};
    ensure(result.body.capacity() <= result.body.size());
    s::independent::stop(stop);
    return result;
}
}  // namespace flitz::research::cr_joint_schedule_frame_oracle

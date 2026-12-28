#pragma once

// Independent private causal-rank carrier reader/writer. The causal linked
// predecessor transform and half-open adaptive oracle are used throughout;
// no primary carrier encoder, parser, checksum or row selector is called.
#include "context_rank_frame.hpp"
#include "context_rank_oracle.hpp"
#include "adaptive_context_oracle.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::context_rank_frame_oracle {
namespace f = flitz::research::context_rank_frame;
namespace d = flitz::research::context_rank_oracle;
namespace a = flitz::research::adaptive_oracle;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
using d::ensure;
using f::Bytes;
using f::View;
inline constexpr std::array<unsigned, 8U> kind{70U, 90U, 67U, 82U, 48U, 48U, 48U, 49U};
inline constexpr std::size_t maximum = 65536U, named = 2454532U, old_raw = 114691U, new_raw = 129027U;
namespace detail {
[[nodiscard]] inline std::uint32_t crc32(View data) {
    std::uint32_t state = 0xffffffffU;
    for (const auto b : data) {
        state ^= std::to_integer<std::uint32_t>(b);
        for (unsigned j = 0U; j < 8U; ++j) {
            const bool last = state % 2U != 0U;
            state /= 2U;
            if (last)
                state ^= 0x82f63b78U;
        }
    }
    return ~state;
}
[[nodiscard]] inline std::uint32_t load(View data, std::size_t offset) {
    ensure(offset <= data.size() && 4U <= data.size() - offset);
    std::uint32_t value = 0U;
    for (auto j = 4U; j != 0U; --j)
        value = value * 256U + std::to_integer<std::uint32_t>(data[offset + j - 1U]);
    return value;
}
inline void save(Bytes& packet, std::size_t offset, std::size_t value) {
    ensure(value <= 0xffffffffULL && offset <= packet.size() && 4U <= packet.size() - offset);
    for (std::size_t j = 0U; j < 4U; ++j) {
        packet[offset + j] = static_cast<std::byte>(value % 256U);
        value /= 256U;
    }
}
inline void validate_sizes(std::size_t length, std::size_t phrases, const std::array<std::size_t, 5U>& sizes) {
    ensure(length > 0U && length <= maximum && phrases > 0U && phrases <= length / 4U);
    const auto sites = 15U * phrases;
    const auto limit = sites / 8U + static_cast<std::size_t>(sites % 8U != 0U);
    ensure(sizes[0] >= phrases + 1U && sizes[0] <= 3U * (phrases + 1U) && sizes[1] == phrases && sizes[2] <= limit &&
           sizes[3] == phrases * 2U && sizes[4] > 0U && sizes[4] <= length - 4U * phrases);
    std::size_t sum = 0U;
    for (auto n : sizes) {
        ensure(n <= maximum && n <= new_raw - sum);
        sum += n;
    }
    ensure(sum <= length + 2U * phrases + 3U + limit);
}
struct Column {
    std::size_t logical{};
    Bytes payload;
    std::uint32_t bits{}, mode{};
};
[[nodiscard]] inline Column row(Bytes data) {
    const auto n = data.size();
    ensure(n <= maximum);
    if (n != 0U) {
        auto compressed = a::encode(data, n - 1U);
        if (compressed) {
            ensure(compressed->bytes.size() < n && compressed->bytes.capacity() <= n);
            return {n, std::move(compressed->bytes), compressed->bits, 1U};
        }
    }
    ensure(data.capacity() <= n);
    return {n, std::move(data), 0U, 0U};
}
struct Intermediate {
    f::Candidate candidate;
    Bytes known_distance;
};
[[nodiscard]] inline std::optional<Intermediate> assemble(f::Lanes input, flitz::research::context_rank::Work counters,
                                                          Bytes known_distance, std::size_t n, std::size_t phrases,
                                                          std::size_t ceiling) {
    std::array<std::size_t, 5U> sizes{};
    for (std::size_t i = 0U; i < sizes.size(); ++i)
        sizes[i] = input[i].size();
    validate_sizes(n, phrases, sizes);
    ensure(counters.repeat + counters.ranked + counters.fresh == phrases && counters.tail_bits <= 15U * phrases &&
           sizes[2] == (counters.tail_bits + 7U) / 8U && known_distance.size() == 2U * phrases);
    if (ceiling <= 108U)
        return std::nullopt;
    std::array<Column, 5U> columns{};
    f::Work result{};
    result.distance = counters;
    std::size_t size = 108U;
    for (std::size_t i = 0U; i < columns.size(); ++i) {
        columns[i] = row(std::move(input[i]));
        const auto& c = columns[i];
        ensure(c.logical == sizes[i] && c.payload.size() <= c.logical);
        const auto available = ceiling - size;
        if (c.payload.size() >= available)
            return std::nullopt;
        size += c.payload.size();
        ++result.lane_count;
        result.logical += c.logical;
        result.stored += c.payload.size();
        result.arithmetic += static_cast<std::size_t>(c.mode == 1U);
        result.raw += static_cast<std::size_t>(c.mode == 0U);
    }
    ensure(size == 108U + result.stored && size < ceiling && size < n);
    Bytes packet(size);
    ensure(packet.capacity() <= size);
    for (std::size_t i = 0U; i < kind.size(); ++i)
        packet[i] = static_cast<std::byte>(kind[i]);
    save(packet, 8U, n);
    save(packet, 12U, phrases);
    save(packet, 16U, 5U);
    save(packet, 20U, 0U);
    std::size_t offset = 104U;
    for (std::size_t i = 0U; i < columns.size(); ++i) {
        const auto& c = columns[i];
        const auto h = 24U + 16U * i;
        save(packet, h, c.logical);
        save(packet, h + 4U, c.payload.size());
        save(packet, h + 8U, c.bits);
        save(packet, h + 12U, c.mode);
        ensure(offset <= size - 4U && c.payload.size() <= size - 4U - offset);
        std::copy(c.payload.begin(), c.payload.end(), packet.begin() + static_cast<std::ptrdiff_t>(offset));
        offset += c.payload.size();
    }
    ensure(offset == size - 4U);
    save(packet, offset, crc32(View(packet).first(offset)));
    return Intermediate{{std::move(packet), result, 0U}, std::move(known_distance)};
}
struct Descriptor {
    std::size_t logical{}, stored{}, offset{};
    std::uint32_t bits{}, mode{};
};
}  // namespace detail

[[nodiscard]] inline f::Restored decode(View packet, std::size_t budget, std::size_t output) {
    ensure(budget >= named && packet.size() >= 108U && packet.size() < maximum);
    for (std::size_t j = 0U; j < kind.size(); ++j)
        ensure(std::to_integer<unsigned>(packet[j]) == kind[j]);
    const auto n = static_cast<std::size_t>(detail::load(packet, 8U));
    const auto phrases = static_cast<std::size_t>(detail::load(packet, 12U));
    ensure(n != 0U && n <= maximum && packet.size() < n && n <= output && output <= maximum &&
           detail::load(packet, 16U) == 5U && detail::load(packet, 20U) == 0U);
    const auto finish = packet.size() - 4U;
    ensure(detail::crc32(packet.first(finish)) == detail::load(packet, finish));
    std::array<detail::Descriptor, 5U> columns{};
    std::array<std::size_t, 5U> sizes{};
    std::size_t pos = 104U;
    for (std::size_t j = 0U; j < columns.size(); ++j) {
        const auto at = 24U + 16U * j;
        const auto logical = static_cast<std::size_t>(detail::load(packet, at));
        const auto stored = static_cast<std::size_t>(detail::load(packet, at + 4U));
        const auto bits = detail::load(packet, at + 8U), mode = detail::load(packet, at + 12U);
        ensure(logical <= maximum && pos <= finish && stored <= finish - pos);
        if (mode == 0U)
            ensure(stored == logical && bits == 0U);
        else
            ensure(mode == 1U && logical != 0U && stored != 0U && stored < logical && bits >= 34U &&
                   bits <= 112U * logical + 34U && stored == bits / 8U + static_cast<std::size_t>(bits % 8U != 0U));
        columns[j] = {logical, stored, pos, bits, mode};
        sizes[j] = logical;
        pos += stored;
    }
    ensure(pos == finish);
    detail::validate_sizes(n, phrases, sizes);
    f::Lanes rows{};
    f::Work result{};
    for (std::size_t j = 0U; j < columns.size(); ++j) {
        const auto& c = columns[j];
        const auto bytes = packet.subspan(c.offset, c.stored);
        if (c.mode == 0U) {
            ensure(c.logical == 0U || !a::encode(bytes, c.logical - 1U).has_value());
            rows[j] = Bytes(bytes.begin(), bytes.end());
        } else {
            auto decoded = a::decode(bytes, c.bits, c.logical);
            rows[j] = std::move(decoded.bytes);
        }
        ensure(rows[j].size() == c.logical && rows[j].capacity() <= c.logical);
        ++result.lane_count;
        result.logical += c.logical;
        result.stored += c.stored;
        result.arithmetic += static_cast<std::size_t>(c.mode == 1U);
        result.raw += static_cast<std::size_t>(c.mode == 0U);
    }
    auto restored = d::decode(n, phrases, {rows[0], rows[1], rows[2], rows[3], rows[4]},
                              flitz::research::context_rank::Admission{budget, n});
    result.distance = restored.work;
    ensure(restored.source.size() == n && restored.source.capacity() <= n && restored.distance.size() == 2U * phrases &&
           packet.size() == 108U + result.stored);
    return {std::move(restored.source), std::move(restored.distance), result, restored.rank_resolution_probes};
}

[[nodiscard]] inline std::optional<f::Candidate> phrase(View source, const sp::Plan& plan, std::size_t incumbent,
                                                        f::Admission admission) {
    ensure(source.size() > 0U && source.size() <= maximum && incumbent > 0U && incumbent <= source.size() &&
           admission.named_bytes >= named && admission.body_cap >= incumbent && admission.body_cap <= maximum &&
           admission.output_cap >= source.size() && admission.output_cap <= maximum &&
           admission.verify_bytes >= source.size() && admission.verify_bytes <= maximum);
    auto prepared = [&]() -> std::optional<detail::Intermediate> {
        auto raw = sp::pack_raw_lanes(source, plan, {old_raw + sizeof(sp::Lanes), admission.verify_bytes});
        for (const auto& item : raw)
            ensure(item.capacity() <= item.size());
        const auto count = plan.phrases.size();
        {
            const auto checked = sp::decode_raw_lanes(source.size(), count, raw, admission.output_cap);
            ensure(checked.capacity() <= source.size() && std::ranges::equal(checked, source));
        }
        if (count == 0U || incumbent <= 108U)
            return std::nullopt;
        auto rep =
            d::encode(source, {raw[0], raw[1], raw[2], raw[3]}, count, {admission.named_bytes, admission.verify_bytes});
        f::Lanes columns{std::move(raw[0]), std::move(rep.tags), std::move(rep.tail), std::move(raw[2]),
                         std::move(raw[3])};
        return detail::assemble(std::move(columns), rep.work, std::move(raw[1]), source.size(), count, incumbent);
    }();
    if (!prepared)
        return std::nullopt;
    const auto cold = decode(prepared->candidate.body, admission.named_bytes, admission.output_cap);
    ensure(cold.work == prepared->candidate.work && std::ranges::equal(cold.bytes, source) &&
           cold.distance_plane == prepared->known_distance);
    prepared->candidate.rank_resolution_probes = cold.rank_resolution_probes;
    return std::move(prepared->candidate);
}
}  // namespace flitz::research::context_rank_frame_oracle

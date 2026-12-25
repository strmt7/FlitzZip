#pragma once

#include "self_phrase_match_plan.hpp"
#include "direct_context_range_cpu_provider.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// Original private self-window reference. This exact marker is research-only:
// no shipped archive kind, version, default writer or GPU backend is assigned.
namespace flitzzip::research::self_phrase {
namespace atom = flitzzip::research::direct_atom;
namespace context = flitzzip::research::direct_context;
namespace joined = flitzzip::research::direct_context_range;
namespace entropy = flitzzip::research::rans_reference;
using Bytes = std::vector<std::byte>;
using Lanes = std::array<Bytes, 4U>;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'S'}, std::byte{'P'},
                                                  std::byte{'H'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::size_t kHeader = 24U;
inline constexpr std::size_t kDescriptor = 12U;
inline constexpr std::size_t kLaneCount = 4U;
inline constexpr std::size_t kTerminal = 4U;
inline constexpr std::size_t kFixed = kHeader + kLaneCount * kDescriptor + kTerminal;
inline constexpr std::uint16_t kRawProfile = 65535U;
inline constexpr std::size_t kLaneRawMaximum = kMaxWindow + 3U * (kMaxWindow / kMinMatch) + 3U;
static_assert(kFixed == 76U && kLaneRawMaximum == 114691U);
static_assert(context::kProfiles.size() < kRawProfile);

namespace detail {
inline void put_varint(Bytes& bytes, std::size_t n) {
    (void)varint_size(n);
    while (n >= 128U) {
        bytes.push_back(static_cast<std::byte>((n & 127U) | 128U));
        n >>= 7U;
    }
    bytes.push_back(static_cast<std::byte>(n));
}
[[nodiscard]] inline std::size_t take_varint(std::span<const std::byte> bytes, std::size_t& pos) {
    const auto start = pos;
    auto value = std::size_t{0U};
    for (unsigned shift = 0U; shift <= 14U; shift += 7U) {
        need(pos < bytes.size(), "literal run truncated");
        const auto octet = std::to_integer<unsigned>(bytes[pos++]);
        value |= static_cast<std::size_t>(octet & 127U) << shift;
        if ((octet & 128U) == 0U) {
            need(value <= kMaxWindow && pos - start == varint_size(value), "canonical literal run");
            return value;
        }
    }
    throw std::runtime_error("literal run extent");
}
inline void put_plane(Bytes& lane, std::size_t count, std::size_t ordinal, std::size_t value) {
    need(value <= 65535U && ordinal < count && lane.size() == 2U * count, "exact 16-bit lane");
    lane[ordinal] = static_cast<std::byte>(value & 255U);
    lane[ordinal + count] = static_cast<std::byte>(value >> 8U);
}
[[nodiscard]] inline std::size_t get_plane(std::span<const std::byte> lane, std::size_t count, std::size_t ordinal) {
    need(ordinal < count && lane.size() == 2U * count, "exact 16-bit lane");
    return std::to_integer<std::size_t>(lane[ordinal]) | (std::to_integer<std::size_t>(lane[ordinal + count]) << 8U);
}
[[nodiscard]] inline std::size_t raw_bound(std::size_t n, std::size_t count) {
    need(n != 0U && n <= kMaxWindow && count <= n / kMinMatch, "bounded declared window and matches");
    return n + 3U * count + 3U;
}
inline void check_lane_sizes(std::size_t n, std::size_t count, const std::array<std::size_t, 4U>& sizes) {
    const auto limit = raw_bound(n, count);
    need(sizes[0] >= count + 1U && sizes[0] <= 3U * (count + 1U) && sizes[1] == 2U * count && sizes[2] == 2U * count &&
             sizes[3] <= n - kMinMatch * count,
         "bounded declared raw lane geometry");
    auto aggregate = std::size_t{0U};
    for (auto size : sizes) {
        need(size <= kMaxWindow && size <= limit - aggregate, "complete raw lane bound");
        aggregate += size;
    }
}
}  // namespace detail

struct LaneAdmission {
    std::size_t named_bytes{};
    std::uint64_t max_verify_bytes{};
};
[[nodiscard]] inline Lanes pack_raw_lanes(std::span<const std::byte> source, const Plan& plan, LaneAdmission admitted) {
    const auto n = source.size();
    const auto count = plan.phrases.size();
    const auto cap = detail::raw_bound(n, count);
    auto pos = std::size_t{0U};
    auto control = std::size_t{0U};
    auto literals = std::size_t{0U};
    std::uint64_t verify = 0U;
    for (const auto& phrase : plan.phrases) {
        const auto j = static_cast<std::size_t>(phrase.start);
        need(j >= pos && j < n && phrase.distance != 0U && phrase.distance <= std::min(j, kMaxMatch) &&
                 phrase.length >= kMinMatch && phrase.length <= std::min(n - j, kMaxMatch),
             "complete prior phrase extent");
        const auto run = j - pos;
        control += varint_size(run);
        literals += run;
        verify += phrase.length;
        pos = j + phrase.length;
    }
    control += varint_size(n - pos);
    literals += n - pos;
    const auto raw = control + literals + 4U * count;
    need(raw == plan.raw_lane_price && raw <= cap && raw + sizeof(Lanes) <= admitted.named_bytes &&
             verify <= admitted.max_verify_bytes,
         "complete original lane admission");
    // Match graph and source semantics are not inferred from a borrowed plan.
    // Reverify exact prior bytes before materializing any lane.
    for (const auto& phrase : plan.phrases) {
        const auto j = static_cast<std::size_t>(phrase.start);
        for (std::size_t k = 0U; k < phrase.length; ++k)
            need(source[j + k] == source[j - phrase.distance + k], "exact phrase source byte");
    }
    Lanes lanes{};
    lanes[0].reserve(control);
    lanes[1].resize(2U * count);
    lanes[2].resize(2U * count);
    lanes[3].reserve(literals);
    pos = 0U;
    auto ordinal = std::size_t{0U};
    for (const auto& phrase : plan.phrases) {
        const auto j = static_cast<std::size_t>(phrase.start);
        detail::put_varint(lanes[0], j - pos);
        for (; pos < j; ++pos)
            lanes[3].push_back(source[pos]);
        detail::put_plane(lanes[1], count, ordinal, phrase.distance - 1U);
        detail::put_plane(lanes[2], count, ordinal, phrase.length - kMinMatch);
        pos = j + phrase.length;
        ++ordinal;
    }
    detail::put_varint(lanes[0], n - pos);
    for (; pos < n; ++pos)
        lanes[3].push_back(source[pos]);
    const std::array<std::size_t, 4U> sizes{lanes[0].size(), lanes[1].size(), lanes[2].size(), lanes[3].size()};
    detail::check_lane_sizes(n, count, sizes);
    need(sizes[0] == control && sizes[3] == literals && ordinal == count, "complete canonical raw lanes");
    return lanes;
}

namespace detail {
inline void walk_lanes(std::size_t n, std::size_t count, const Lanes& lanes, Bytes* output) {
    const std::array<std::size_t, 4U> sizes{lanes[0].size(), lanes[1].size(), lanes[2].size(), lanes[3].size()};
    (void)raw_bound(n, count);
    check_lane_sizes(n, count, sizes);
    auto written = std::size_t{0U};
    auto control = std::size_t{0U};
    auto literal = std::size_t{0U};
    for (std::size_t i = 0U; i <= count; ++i) {
        const auto run = take_varint(lanes[0], control);
        need(run <= n - written && run <= lanes[3].size() - literal, "literal coverage");
        if (output != nullptr) {
            for (std::size_t k = 0U; k < run; ++k)
                (*output)[written + k] = lanes[3][literal + k];
        }
        written += run;
        literal += run;
        if (i == count)
            break;
        const auto distance = 1U + get_plane(lanes[1], count, i);
        const auto length = kMinMatch + get_plane(lanes[2], count, i);
        need(distance <= std::min(written, kMaxMatch) && length <= std::min(n - written, kMaxMatch),
             "invalid same-window match extent");
        if (output != nullptr) {
            for (std::size_t k = 0U; k < length; ++k)
                (*output)[written + k] = (*output)[written + k - distance];
        }
        written += length;
    }
    need(written == n && control == lanes[0].size() && literal == lanes[3].size(), "complete lane termination");
}
}  // namespace detail

[[nodiscard]] inline Bytes decode_raw_lanes(std::size_t n, std::size_t count, const Lanes& lanes,
                                            std::size_t output_budget) {
    need(n <= output_budget, "owned output admission");
    detail::walk_lanes(n, count, lanes, nullptr);
    Bytes output(n);
    detail::walk_lanes(n, count, lanes, &output);
    return output;
}

struct FrameAdmission {
    LaneAdmission packing;
    std::size_t row_budget{}, frame_budget{}, decode_budget{};
};
struct FrameWork {
    std::size_t raw_lane_bytes{}, selected_body_bytes{}, row_trials{}, row_wins{};
};
namespace detail {
struct Row {
    Bytes stored;
    std::size_t logical{};
    std::uint16_t profile{kRawProfile};
};
struct ScalarSession {
    std::span<const std::byte> logical;
    [[nodiscard]] std::optional<Bytes> operator()(entropy::Options options, std::size_t cap) const {
        return entropy::encode(logical, options, cap);
    }
};
struct ScalarProvider {
    [[nodiscard]] ScalarSession operator()(std::span<const std::byte> source) const noexcept {
        return {source};
    }
};
template <class Provider>
[[nodiscard]] Row choose_row(Bytes logical, std::size_t cutoff, const Provider& provider, FrameWork& work) {
    const auto extent = logical.size();
    if (extent == 0U)
        return {std::move(logical), 0U, kRawProfile};
    auto best = std::optional<Bytes>{};
    auto cap = extent;
    auto profile = kRawProfile;
    {
        auto session = provider(logical);
        for (std::size_t i = 0U; i < cutoff; ++i) {
            ++work.row_trials;
            auto next = session(context::kProfiles[i], cap);
            if (next) {
                need(!next->empty() && next->size() < cap, "strict selected row price");
                cap = next->size();
                profile = static_cast<std::uint16_t>(i);
                best = std::move(next);
                ++work.row_wins;
            }
        }
    }
    return {best ? std::move(*best) : std::move(logical), extent, profile};
}
struct WireRow {
    std::size_t logical{}, stored{};
    std::uint16_t profile{};
    std::uint8_t mode{};
    std::span<const std::byte> body;
};
}  // namespace detail

[[nodiscard]] inline Bytes decode_frame(std::span<const std::byte> wire, std::size_t decode_budget) {
    need(wire.size() >= kFixed && wire.size() < kMaxWindow && std::equal(kMagic.begin(), kMagic.end(), wire.begin()),
         "private self-phrase complete marker/extent");
    const auto n = static_cast<std::size_t>(atom::get(wire, 8U, 4U));
    const auto count = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    const auto source_crc = atom::get(wire, 16U, 4U);
    const auto raw_cap = detail::raw_bound(n, count);
    need(wire.size() < n && atom::get(wire, 20U, 4U) == 0U &&
             atom::get(wire, wire.size() - kTerminal, 4U) == atom::crc(wire.first(wire.size() - kTerminal)),
         "strict complete private body, reserved field and terminal CRC32C");
    std::array<detail::WireRow, kLaneCount> rows{};
    std::array<std::size_t, kLaneCount> sizes{};
    auto cursor = kHeader + kLaneCount * kDescriptor;
    const auto end = wire.size() - kTerminal;
    for (std::size_t i = 0U; i < kLaneCount; ++i) {
        const auto at = kHeader + i * kDescriptor;
        const auto logical = static_cast<std::size_t>(atom::get(wire, at, 4U));
        const auto stored = static_cast<std::size_t>(atom::get(wire, at + 4U, 4U));
        const auto mode = std::to_integer<std::uint8_t>(wire[at + 8U]);
        const auto profile = static_cast<std::uint16_t>(atom::get(wire, at + 9U, 2U));
        need(wire[at + 11U] == std::byte{0U} && cursor <= end && stored <= end - cursor,
             "exact lane descriptor and stored geometry");
        need((mode == 0U && stored == logical && profile == kRawProfile) ||
                 (mode == 1U && logical != 0U && stored != 0U && stored < logical &&
                  profile < context::kProfiles.size()),
             "canonical raw or rANS lane descriptor");
        rows[i] = {logical, stored, profile, mode, wire.subspan(cursor, stored)};
        sizes[i] = logical;
        cursor += stored;
    }
    need(cursor == end, "exact lane body coverage");
    detail::check_lane_sizes(n, count, sizes);
    // Whole static lane geometry and terminal CRC are admitted before allocation.
    // Existing verified reader supplies a per-row model workspace bound.
    constexpr auto model_bytes = context::kMaxWorkspaceWords * sizeof(std::uint32_t);
    need(raw_cap <= decode_budget && n <= decode_budget - raw_cap && model_bytes <= decode_budget - raw_cap - n,
         "complete logical lane/output/model decode admission");
    Lanes lanes{};
    for (std::size_t i = 0U; i < kLaneCount; ++i) {
        const auto& row = rows[i];
        if (row.mode == 0U) {
            lanes[i] = Bytes(row.body.begin(), row.body.end());
        } else {
            const flitzzip::GpuRansBlockView view(row.body, static_cast<std::uint32_t>(row.logical));
            need(context::checked_profile(view) == row.profile, "exact encoded lane profile identity");
            std::vector<std::uint32_t> model(view.model_workspace_words());
            lanes[i].resize(row.logical);
            view.decode(lanes[i], model);
        }
    }
    auto output = decode_raw_lanes(n, count, lanes, n);
    need(atom::crc(output) == source_crc, "exact restored source CRC32C");
    return output;
}

template <class Provider>
[[nodiscard]] std::optional<Bytes>
encode_candidate(std::span<const std::byte> source, const Plan& plan, std::size_t cutoff, std::size_t incumbent_body,
                 FrameAdmission admitted, const Provider& provider, FrameWork* observed = nullptr) {
    need(!source.empty() && source.size() <= kMaxWindow && incumbent_body <= source.size() &&
             std::find(context::kCutoffs.begin(), context::kCutoffs.end(), cutoff) != context::kCutoffs.end(),
         "exact fixed private candidate envelope");
    FrameWork local{};
    if (incumbent_body <= kFixed) {
        if (observed != nullptr)
            *observed = local;
        return std::nullopt;
    }
    const auto n = source.size();
    const auto raw_cap = detail::raw_bound(n, plan.phrases.size());
    constexpr auto model_bytes = context::kMaxWorkspaceWords * sizeof(std::uint32_t);
    need(raw_cap <= admitted.decode_budget && n <= admitted.decode_budget - raw_cap &&
             model_bytes <= admitted.decode_budget - raw_cap - n,
         "complete prospective cold lane decode admission");
    auto lanes = pack_raw_lanes(source, plan, admitted.packing);
    std::array<detail::Row, kLaneCount> selected{};
    auto total = kFixed;
    for (std::size_t i = 0U; i < kLaneCount; ++i) {
        local.raw_lane_bytes += lanes[i].size();
        selected[i] = detail::choose_row(std::move(lanes[i]), cutoff, provider, local);
        const auto& row = selected[i];
        need(row.stored.size() <= row.logical && row.logical <= kMaxWindow, "bounded complete row");
        total += row.stored.size();
    }
    local.selected_body_bytes = total;
    // The neutral envelope is shared by the incumbent and this candidate.
    // Only a genuinely smaller complete private body may be materialized.
    if (total >= incumbent_body) {
        if (observed != nullptr)
            *observed = local;
        return std::nullopt;
    }
    need(total <= admitted.frame_budget, "complete private body admission");
    Bytes wire;
    wire.reserve(total);
    wire.insert(wire.end(), kMagic.begin(), kMagic.end());
    atom::put(wire, static_cast<std::uint32_t>(source.size()), 4U);
    atom::put(wire, static_cast<std::uint32_t>(plan.phrases.size()), 4U);
    atom::put(wire, atom::crc(source), 4U);
    atom::put(wire, 0U, 4U);
    for (const auto& row : selected) {
        atom::put(wire, static_cast<std::uint32_t>(row.logical), 4U);
        atom::put(wire, static_cast<std::uint32_t>(row.stored.size()), 4U);
        wire.push_back(row.profile == kRawProfile ? std::byte{0U} : std::byte{1U});
        atom::put(wire, row.profile, 2U);
        wire.push_back(std::byte{0U});
    }
    for (const auto& row : selected)
        wire.insert(wire.end(), row.stored.begin(), row.stored.end());
    atom::put(wire, atom::crc(wire), 4U);
    const auto restored = decode_frame(wire, admitted.decode_budget);
    need(wire.size() == total && wire.size() < incumbent_body && std::ranges::equal(restored, source),
         "complete original private cold candidate parity");
    if (observed != nullptr)
        *observed = local;
    return wire;
}

[[nodiscard]] inline std::optional<Bytes> encode_cpu_candidate(std::span<const std::byte> source, const Plan& plan,
                                                               std::size_t cutoff, std::size_t incumbent_body,
                                                               FrameAdmission admitted, FrameWork* observed = nullptr) {
    return encode_candidate(source, plan, cutoff, incumbent_body, admitted, joined::CpuRowProvider{admitted.row_budget},
                            observed);
}
[[nodiscard]] inline std::optional<Bytes> encode_scalar_candidate(std::span<const std::byte> source, const Plan& plan,
                                                                  std::size_t cutoff, std::size_t incumbent_body,
                                                                  FrameAdmission admitted,
                                                                  FrameWork* observed = nullptr) {
    return encode_candidate(source, plan, cutoff, incumbent_body, admitted, detail::ScalarProvider{}, observed);
}

}  // namespace flitzzip::research::self_phrase

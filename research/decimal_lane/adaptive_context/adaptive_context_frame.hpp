#pragma once

// Original private T21-A adaptive one/four-lane carrier body; no product
// format/default. Exact prior original self-phrase lane grammar stays intact.
#include "adaptive_context_reference.hpp"
#include "phrase_dependency_profile.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::adaptive_frame {
namespace ac = flitz::research::adaptive_context;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace atom = flitz::research::selected_phrase_dependencies::wire;
using ac::Bytes;
using ac::Fault;
using ac::need;
using ac::View;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'A'}, std::byte{'C'},
                                                  std::byte{'0'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::size_t kHeader = 24U, kDescriptor = 16U, kTrailer = 4U;
inline constexpr std::size_t kDirectFixed = kHeader + kDescriptor + kTrailer;
inline constexpr std::size_t kPhraseFixed = kHeader + 4U * kDescriptor + kTrailer;
inline constexpr std::size_t kLaneMaximum = 114691U;
inline constexpr std::size_t kNamedLogicalBound = ac::kModelBytes + 2U * kLaneMaximum + 4U * ac::kMaxLogical;
static_assert(kDirectFixed == 44U && kPhraseFixed == 92U && kLaneMaximum == sp::kLaneRawMaximum &&
              kNamedLogicalBound == 1016830U);

// Named byte bound counts model, two lane aggregates and four maximum role
// extents. It is not physical allocation/RSS, external source storage or
// implementation allocator metadata. Model lifetime is sequential per lane.
struct Admission {
    std::size_t named_bytes{};
    std::size_t body_cap{};
    std::uint64_t verify_bytes{};
};
struct Work {
    std::size_t lane_count{}, arithmetic{}, raw{}, logical{}, stored{};
    bool operator==(const Work&) const = default;
};
struct Candidate {
    Bytes body;
    Work work;
};
namespace detail {
struct Row {
    std::size_t logical;
    std::uint32_t bits;
    std::uint32_t mode;
    Bytes body;
};
struct ReadRow {
    std::size_t logical;
    std::size_t stored;
    std::uint32_t bits;
    std::uint32_t mode;
    View body;
};

inline void geometry(std::size_t n, std::size_t count, std::uint32_t mode, const std::array<std::size_t, 4U>& sizes) {
    need(n > 0U && n <= ac::kMaxLogical && (mode == 1U || mode == 4U), Fault::frame);
    if (mode == 1U) {
        need(count == 0U && sizes[0] == n && sizes[1] == 0U && sizes[2] == 0U && sizes[3] == 0U, Fault::frame);
        return;
    }
    need(count <= n / sp::kMinMatch, Fault::frame);
    const auto bound = n + 3U * count + 3U;
    need(bound <= kLaneMaximum && sizes[0] >= count + 1U && sizes[0] <= 3U * (count + 1U) && sizes[1] == 2U * count &&
             sizes[2] == 2U * count && sizes[3] <= n - sp::kMinMatch * count,
         Fault::frame);
    std::size_t aggregate = 0U;
    for (auto size : sizes) {
        need(size <= ac::kMaxLogical && size <= bound - aggregate, Fault::frame);
        aggregate += size;
    }
}
[[nodiscard]] inline Row choose(Bytes raw) {
    const auto n = raw.size();
    need(n <= ac::kMaxLogical, Fault::extent);
    if (n > 0U) {
        auto coded = ac::encode(raw, n - 1U);
        if (coded) {
            need(coded->bytes.size() < n && coded->bits >= 34U, Fault::canonical);
            return {n, coded->bits, 1U, std::move(coded->bytes)};
        }
    }
    return {n, 0U, 0U, std::move(raw)};
}
inline void put32(Bytes& dst, std::uint32_t x) {
    atom::put(dst, x, 4U);
}
inline void put_size(Bytes& dst, std::size_t x) {
    need(x <= kLaneMaximum, Fault::extent);
    put32(dst, static_cast<std::uint32_t>(x));
}
[[nodiscard]] inline std::optional<Candidate> make_frame(sp::Lanes lanes, std::size_t n, std::size_t count,
                                                         std::uint32_t mode, std::size_t incumbent) {
    const auto rows = static_cast<std::size_t>(mode);
    const std::array<std::size_t, 4U> sizes{lanes[0].size(), lanes[1].size(), lanes[2].size(), lanes[3].size()};
    geometry(n, count, mode, sizes);
    std::array<std::optional<Row>, 4U> selected{};
    Work work{};
    work.lane_count = rows;
    auto total = kHeader + rows * kDescriptor + kTrailer;
    if (total >= incumbent)
        return std::nullopt;
    for (std::size_t i = 0U; i < rows; ++i) {
        selected[i].emplace(choose(std::move(lanes[i])));
        const auto& row = *selected[i];
        need(row.logical == sizes[i] && row.body.size() <= row.logical, Fault::canonical);
        if (row.body.size() >= incumbent - total)
            return std::nullopt;
        total += row.body.size();
        work.logical += row.logical;
        work.stored += row.body.size();
        if (row.mode == 1U)
            ++work.arithmetic;
        else
            ++work.raw;
    }
    need(total < incumbent && total < n, Fault::frame);
    Bytes out;
    out.reserve(total);
    need(out.capacity() <= total, Fault::extent);
    out.insert(out.end(), kMagic.begin(), kMagic.end());
    put_size(out, n);
    put_size(out, count);
    put32(out, mode);
    put32(out, 0U);
    for (std::size_t i = 0U; i < rows; ++i) {
        const auto& row = *selected[i];
        put_size(out, row.logical);
        put_size(out, row.body.size());
        put32(out, row.bits);
        put32(out, row.mode);
    }
    for (std::size_t i = 0U; i < rows; ++i) {
        const auto& body = selected[i]->body;
        out.insert(out.end(), body.begin(), body.end());
    }
    put32(out, atom::crc(out));
    need(out.size() == total && out.size() < incumbent, Fault::frame);
    return Candidate{std::move(out), work};
}
inline void admission(View input, std::size_t incumbent, Admission admitted) {
    need(!input.empty() && input.size() <= ac::kMaxLogical && incumbent > 0U && incumbent <= input.size() &&
             admitted.named_bytes >= kNamedLogicalBound && admitted.body_cap >= incumbent &&
             admitted.body_cap <= ac::kMaxLogical && admitted.verify_bytes <= ac::kMaxLogical,
         Fault::extent);
}
}  // namespace detail

struct Restored {
    Bytes bytes;
    Work work;
};
[[nodiscard]] inline Restored decode(View wire, std::size_t named_bytes) {
    need(named_bytes >= kNamedLogicalBound && wire.size() >= kDirectFixed && wire.size() < ac::kMaxLogical &&
             std::ranges::equal(wire.first(kMagic.size()), kMagic),
         Fault::frame);
    const auto n = static_cast<std::size_t>(atom::get(wire, 8U, 4U));
    const auto count = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    const auto mode = atom::get(wire, 16U, 4U);
    need(n > 0U && n <= ac::kMaxLogical && wire.size() < n && (mode == 1U || mode == 4U) &&
             atom::get(wire, 20U, 4U) == 0U,
         Fault::frame);
    const auto rows = static_cast<std::size_t>(mode);
    const auto fixed = kHeader + rows * kDescriptor + kTrailer;
    need(wire.size() >= fixed, Fault::frame);
    const auto end = wire.size() - kTrailer;
    need(atom::get(wire, end, 4U) == atom::crc(wire.first(end)), Fault::frame);
    std::array<detail::ReadRow, 4U> spec{};
    std::array<std::size_t, 4U> sizes{};
    auto cursor = kHeader + rows * kDescriptor;
    for (std::size_t i = 0U; i < rows; ++i) {
        const auto at = kHeader + i * kDescriptor;
        const auto logical = static_cast<std::size_t>(atom::get(wire, at, 4U));
        const auto stored = static_cast<std::size_t>(atom::get(wire, at + 4U, 4U));
        const auto bits = atom::get(wire, at + 8U, 4U), kind = atom::get(wire, at + 12U, 4U);
        need(logical <= ac::kMaxLogical && cursor <= end && stored <= end - cursor, Fault::frame);
        need((kind == 0U && stored == logical && bits == 0U) ||
                 (kind == 1U && logical > 0U && stored > 0U && stored < logical && bits >= 34U &&
                  bits <= 14U * 8U * logical + 34U && stored == (bits + 7U) / 8U),
             Fault::frame);
        spec[i] = {logical, stored, bits, kind, wire.subspan(cursor, stored)};
        sizes[i] = logical;
        cursor += stored;
    }
    need(cursor == end, Fault::frame);
    detail::geometry(n, count, mode, sizes);
    // All lengths, count, source extent, mode, frame CRC and bounded logical
    // geometry are admitted before allocating a predictor/output/decoded lane.
    sp::Lanes lanes{};
    Work work{};
    work.lane_count = rows;
    for (std::size_t i = 0U; i < rows; ++i) {
        const auto& row = spec[i];
        if (row.mode == 0U) {
            // The exact fixed row selector is canonical too: a structurally valid
            // raw row is rejected if the arithmetic row is strictly smaller.
            if (row.logical > 0U)
                need(!ac::encode(row.body, row.logical - 1U).has_value(), Fault::canonical);
            lanes[i].assign(row.body.begin(), row.body.end());
            ++work.raw;
        } else {
            auto restored = ac::decode(row.body, row.bits, row.logical);
            lanes[i] = std::move(restored.bytes);
            ++work.arithmetic;
        }
        need(lanes[i].size() == row.logical && lanes[i].capacity() <= row.logical, Fault::extent);
        work.logical += row.logical;
        work.stored += row.stored;
    }
    if (mode == 1U)
        return {std::move(lanes[0]), work};
    auto bytes = sp::decode_raw_lanes(n, count, lanes, n);
    need(bytes.size() == n && bytes.capacity() <= n, Fault::extent);
    return {std::move(bytes), work};
}

[[nodiscard]] inline std::optional<Candidate> encode_direct(View input, std::size_t incumbent, Admission admitted) {
    detail::admission(input, incumbent, admitted);
    if (kDirectFixed >= incumbent)
        return std::nullopt;
    // Source ownership is never transferred to the private row selector.
    auto candidate = [&]() {
        sp::Lanes lanes{};
        lanes[0].assign(input.begin(), input.end());
        need(lanes[0].capacity() <= input.size(), Fault::extent);
        return detail::make_frame(std::move(lanes), input.size(), 0U, 1U, incumbent);
    }();
    if (candidate) {
        const auto cold = decode(candidate->body, admitted.named_bytes);
        need(cold.work == candidate->work && std::ranges::equal(cold.bytes, input), Fault::canonical);
    }
    return candidate;
}
[[nodiscard]] inline std::optional<Candidate> encode_phrase(View input, const sp::Plan& plan, std::size_t incumbent,
                                                            Admission admitted) {
    detail::admission(input, incumbent, admitted);
    if (kPhraseFixed >= incumbent)
        return std::nullopt;
    auto candidate = [&]() {
        // Exact previously authored raw-lane packer verifies phrase source bytes
        // and role geometry separately before any lane body can be offered.
        auto lanes =
            sp::pack_raw_lanes(input, plan, sp::LaneAdmission{kLaneMaximum + sizeof(sp::Lanes), admitted.verify_bytes});
        for (const auto& lane : lanes)
            need(lane.capacity() <= lane.size(), Fault::extent);
        return detail::make_frame(std::move(lanes), input.size(), plan.phrases.size(), 4U, incumbent);
    }();
    if (candidate) {
        const auto cold = decode(candidate->body, admitted.named_bytes);
        need(cold.work == candidate->work && std::ranges::equal(cold.bytes, input), Fault::canonical);
    }
    return candidate;
}
}  // namespace flitz::research::adaptive_frame

// Original private fixed geometry, price and publication contract.
#pragma once
#include "block_codec_v1.hpp"
#include "owned_v2_sha256.hpp"
#include "owned_wire_primitives.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>

namespace flitz::codec::v1::detail {
namespace sha = flitz::research::app_owned_v2::digest;
namespace primitive = flitz::research::owned_wire;
using Header = std::array<Byte, fixed>;
using Marker = std::array<Byte, 8U>;
inline constexpr Marker magic{Byte{'F'}, Byte{'Z'}, Byte{'B'}, Byte{'C'}, Byte{'P'}, Byte{'U'}, Byte{'0'}, Byte{'1'}};
inline constexpr std::array<Marker, 6U> inner{
    {{},
     {Byte{'F'}, Byte{'Z'}, Byte{'C'}, Byte{'R'}, Byte{'J'}, Byte{'S'}, Byte{'0'}, Byte{'1'}},
     {Byte{'F'}, Byte{'Z'}, Byte{'C'}, Byte{'R'}, Byte{'J'}, Byte{'L'}, Byte{'0'}, Byte{'1'}},
     {Byte{'F'}, Byte{'Z'}, Byte{'C'}, Byte{'R'}, Byte{'J'}, Byte{'T'}, Byte{'0'}, Byte{'1'}},
     {Byte{'F'}, Byte{'Z'}, Byte{'C'}, Byte{'R'}, Byte{'J'}, Byte{'R'}, Byte{'1'}, Byte{'1'}},
     {Byte{'F'}, Byte{'Z'}, Byte{'C'}, Byte{'R'}, Byte{'J'}, Byte{'R'}, Byte{'2'}, Byte{'1'}}}};
inline constexpr std::array<std::uint32_t, 6U> minimum_body{0U, 92U, 92U, 76U, 92U, 76U};
inline constexpr std::uint32_t mask = 63U;
static_assert(sizeof(Header) == fixed && maximum_wire == 65600U && maximum <= sha::maximum && sizeof(Digest) == 32U);
[[nodiscard]] constexpr std::uint32_t ordinal(Codec codec) noexcept {
    return static_cast<std::uint32_t>(codec);
}
[[nodiscard]] constexpr std::uint32_t bit(std::uint32_t i) noexcept {
    return 1U << i;  // Only for the closed six-role geometry.
}
[[nodiscard]] inline bool overlap(View a, View b) noexcept {
    if (a.empty() || b.empty())
        return false;
    const auto less = std::less<const void*>{};
    return less(a.data(), b.data() + b.size()) && less(b.data(), a.data() + a.size());
}
[[nodiscard]] inline bool alias(View in, View out, const std::atomic_bool& stop) noexcept {
    const auto request = std::as_bytes(std::span<const std::atomic_bool, 1U>{std::addressof(stop), 1U});
    return overlap(in, out) || overlap(in, request) || overlap(out, request);
}
[[nodiscard]] inline bool cancelled(const std::atomic_bool& stop) noexcept {
    return stop.load(std::memory_order_seq_cst);
}
[[nodiscard]] constexpr bool budget(std::size_t supplied, std::size_t needed) noexcept {
    return supplied >= needed && supplied <= maximum_named;
}
[[nodiscard]] constexpr bool slice(std::size_t n, std::size_t p, std::size_t count) noexcept {
    return n >= 1U && n <= maximum && p < n && count >= 1U && count <= n - p;
}
// Call only after admitted span extent.
[[nodiscard]] inline std::uint32_t word(View b, std::size_t p) noexcept {
    std::uint32_t v = 0U;
    for (unsigned j = 0U; j < 4U; ++j)
        v |= std::to_integer<std::uint32_t>(b[p + j]) << (8U * j);
    return v;
}
inline void put(Mutable b, std::size_t p, std::uint32_t v) noexcept {
    for (unsigned j = 0U; j < 4U; ++j)
        b[p + j] = static_cast<Byte>((v >> (8U * j)) & 255U);
}
[[nodiscard]] inline Status body_shape(Meta meta, View b) noexcept {
    if (meta.logical == 0U || meta.logical > maximum)
        return Status::identity;
    const auto mode = ordinal(meta.codec);
    if (mode >= inner.size())
        return Status::codec;
    if (meta.body != b.size())
        return Status::body_extent;
    if (mode == 0U)
        return meta.body == meta.logical ? Status::ok : Status::body_extent;
    if (meta.body < minimum_body[mode] || meta.body >= meta.logical)
        return Status::body_extent;
    if (!std::ranges::equal(b.first(inner[mode].size()), inner[mode]))
        return Status::body_magic;
    return word(b, 8U) == meta.logical ? Status::ok : Status::identity;
}
[[nodiscard]] inline Inspection inspect_wire(View packet) noexcept {
    if (packet.size() < fixed + 1U || packet.size() > maximum_wire)
        return {Status::extent};
    if (!std::ranges::equal(packet.first(magic.size()), magic))
        return {Status::magic};
    if (word(packet, 60U) != primitive::crc(packet.first(60U)))
        return {Status::header_crc};
    Meta meta{word(packet, 8U), word(packet, 12U), static_cast<Codec>(word(packet, 16U)), {}};
    if (meta.logical == 0U || meta.logical > maximum || word(packet, 20U) != 0U)
        return {Status::identity};
    const auto body = packet.subspan(fixed);
    const auto shape = body_shape(meta, body);
    if (shape != Status::ok)
        return {shape};
    if (word(packet, 56U) != primitive::crc(body))
        return {Status::body_crc};
    std::ranges::copy(packet.subspan(24U, meta.digest.size()), meta.digest.begin());
    return {Status::ok, meta};
}
[[nodiscard]] inline Header header(Meta meta, View body) noexcept {
    Header h{};
    std::ranges::copy(magic, h.begin());
    put(h, 8U, meta.logical);
    put(h, 12U, meta.body);
    put(h, 16U, ordinal(meta.codec));
    std::ranges::copy(meta.digest, h.begin() + 24);
    put(h, 56U, primitive::crc(body));
    put(h, 60U, primitive::crc(View{h}.first(60U)));
    return h;
}
enum class PriceStatus : std::uint8_t { ok, geometry, dependency, price, strict };
struct Selection {
    PriceStatus status{PriceStatus::geometry};
    Codec codec{};
};
[[nodiscard]] constexpr Selection select_ready(std::uint32_t n, const std::array<std::uint32_t, 5U>& states,
                                               const std::array<std::uint32_t, 6U>& prices) noexcept {
    if (n <= 92U || n > maximum || prices[0] != n + fixed)
        return {PriceStatus::geometry};
    for (std::uint32_t i = 1U; i <= 5U; ++i) {
        const auto enabled = i <= 2U || (i <= 4U ? states[1] == 2U : states[2] == 2U);
        const auto state = states[i - 1U], p = prices[i];
        if (state > 2U || (enabled ? state == 0U : state != 0U))
            return {PriceStatus::dependency};
        if (state == 2U) {
            if (p < fixed + minimum_body[i] || p >= prices[0])
                return {PriceStatus::price};
            if (i >= 3U && p >= prices[i == 5U ? 3U : 2U])
                return {PriceStatus::strict};
        } else if (p != 0U)
            return {PriceStatus::price};
    }
    std::uint32_t best = 0U;
    for (std::uint32_t i = 1U; i <= 5U; ++i)
        if (states[i - 1U] == 2U && prices[i] < prices[best])
            best = i;
    return {PriceStatus::ok, static_cast<Codec>(best)};
}
[[nodiscard]] constexpr Selection select(std::uint32_t n, const Work& work) noexcept {
    if (n == 0U || n > maximum || work.complete_price[0] != n + fixed || (work.attempted_mask & ~mask) != 0U ||
        (work.offered_mask & ~mask) != 0U || (work.offered_mask & 1U) == 0U || (work.attempted_mask & 1U) != 0U)
        return {PriceStatus::geometry};
    if (work.plan == PlanState::small || work.plan == PlanState::no_phrases) {
        const bool geometry = work.plan == PlanState::small ? n <= 92U : n > 92U;
        if (!geometry || work.phrases != 0U || work.attempted_mask != 0U || work.offered_mask != 1U ||
            work.direct_rank_queries != 0U || work.linked_rank_steps != 0U ||
            (work.plan == PlanState::small &&
             (work.graph_candidates != 0U || work.graph_comparisons != 0U || work.graph_verified != 0U)))
            return {PriceStatus::dependency};
        for (std::size_t i = 1U; i < work.complete_price.size(); ++i)
            if (work.complete_price[i] != 0U)
                return {PriceStatus::price};
        return {PriceStatus::ok, Codec::raw};
    }
    if (work.plan != PlanState::ready || work.phrases == 0U || work.phrases >= 16384U || work.phrases > (n - 1U) / 4U)
        return {PriceStatus::geometry};
    std::array<std::uint32_t, 5U> states{};
    for (std::uint32_t i = 1U; i <= 5U; ++i) {
        const bool a = (work.attempted_mask & bit(i)) != 0U;
        const bool offered = (work.offered_mask & bit(i)) != 0U;
        if (offered && !a)
            return {PriceStatus::dependency};
        states[i - 1U] = offered ? 2U : a ? 1U : 0U;
    }
    return select_ready(n, states, work.complete_price);
}
// Private finite test seam: no public callback. Validate all extents before the
// last checked stop; copying byte spans cannot allocate or fail thereafter.
template <class Stop> [[nodiscard]] inline Status publish(const Header& h, View b, Mutable out, Stop stop) noexcept {
    if (out.size() < h.size() || b.size() > out.size() - h.size())
        return Status::extent;
    if (stop())
        return Status::cancelled;
    std::ranges::copy(h, out.begin());
    std::ranges::copy(b, out.begin() + static_cast<std::ptrdiff_t>(h.size()));
    return Status::ok;
}
template <class Stop>
[[nodiscard]] inline Status publish_slice(View source, std::size_t offset, Mutable out, Stop stop) noexcept {
    if (!slice(source.size(), offset, out.size()))
        return Status::extent;
    if (stop())
        return Status::cancelled;
    std::ranges::copy(source.subspan(offset, out.size()), out.begin());
    return Status::ok;
}
}  // namespace flitz::codec::v1::detail

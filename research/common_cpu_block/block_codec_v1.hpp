// Original explicit common scalar block codec, version 1.
// Portable wire; same-toolchain C++ ABI. No owner, OS, driver or provider API.
#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

namespace flitz::codec::v1 {
using Byte = std::byte;
using View = std::span<const Byte>;
using Mutable = std::span<Byte>;
using Digest = std::array<Byte, 32U>;

inline constexpr std::size_t maximum = 65536U;
inline constexpr std::size_t fixed = 64U;
inline constexpr std::size_t maximum_wire = maximum + fixed;
inline constexpr std::size_t maximum_named = 32U * 1024U * 1024U;
inline constexpr std::size_t encode_named = 21141308U;
inline constexpr std::size_t decode_named = 10131260U;

enum class Codec : std::uint32_t { raw = 0U, js = 1U, jl = 2U, jt = 3U, jr_literal = 4U, jr_tail = 5U };
enum class Status : std::uint8_t {
    ok,
    alias,
    extent,
    budget,
    magic,
    header_crc,
    identity,
    codec,
    body_extent,
    body_magic,
    body_crc,
    source_digest,
    codec_failed,
    decoded_bytes,
    cancelled
};
enum class PlanState : std::uint8_t { none, small, no_phrases, ready };
struct Meta {
    std::uint32_t logical{}, body{};
    Codec codec{};
    Digest digest{};
    bool operator==(const Meta&) const noexcept = default;
};
struct Work {
    // Complete prices include the 64-byte envelope. Zero means no offer.
    std::array<std::uint32_t, 6U> complete_price{};
    // Attempt mask covers compressed producers only. Raw offer bit0 is set on success.
    std::uint32_t attempted_mask{}, offered_mask{};
    PlanState plan{};
    std::uint64_t graph_candidates{}, graph_comparisons{}, graph_verified{};
    std::uint32_t phrases{}, direct_rank_queries{}, linked_rank_steps{};
    bool operator==(const Work&) const noexcept = default;
};
struct Inspection {
    Status status{Status::extent};
    Meta meta{};
};
struct EncodeResult {
    Status status{Status::extent};
    Meta meta{};
    std::size_t written{};
    Work work{};
};
// Inspect checks exact closed geometry and CRC, not decoded source digest or authenticity.
[[nodiscard]] Inspection inspect(View wire) noexcept;
// Capacity must be exactly fixed + input.size(); success changes only written prefix.
// Hold failure changes no output and returns no partial metadata or work.
[[nodiscard]] EncodeResult encode(View input, Mutable capacity, std::size_t named_budget,
                                  const std::atomic_bool& cancel) noexcept;
// Caller supplies separately admitted expected metadata; self-consistency is not
// authentication. Output must be a nonempty in-bounds slice. No partial output.
// The caller keeps all borrowed ranges valid/stable and non-overlapping for the
// call. The monotonic sequentially consistent stop request linearizes at the
// final checked load; an arbitrarily late concurrent stop need not veto success.
// Named budgets are prospective algorithm-level requested storage, not RSS.
[[nodiscard]] Status decode(View wire, Meta expected, std::size_t offset, Mutable output, std::size_t named_budget,
                            const std::atomic_bool& cancel) noexcept;
}  // namespace flitz::codec::v1

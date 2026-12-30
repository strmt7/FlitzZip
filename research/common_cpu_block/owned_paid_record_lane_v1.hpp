// Original independent record-lane cross-column research; no new V1 codec/default.
#pragma once
#include "block_codec_v1.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace flitz::research::paid_record_lane_v1 {
namespace v = flitz::codec::v1;
using v::Byte;
using v::Digest;
using v::Mutable;
using v::View;
using Cancel = const std::atomic_bool&;

inline constexpr std::size_t descriptor_bytes = 128U;
inline constexpr std::size_t retained_authority_bytes = 32U;
inline constexpr std::size_t paid_overhead = descriptor_bytes + retained_authority_bytes;
inline constexpr std::size_t maximum_frame = v::maximum_wire;
inline constexpr std::size_t maximum_paid = maximum_frame + paid_overhead;
inline constexpr std::size_t tile = 128U;
inline constexpr std::size_t minimum_rows = 16U;
inline constexpr std::uint64_t max_samples = 171520U;
inline constexpr std::uint64_t max_reads = 343040U;
inline constexpr std::size_t fixed_state = 4096U;
inline constexpr std::size_t encode_named =
    v::encode_named + 3U * maximum_frame + 3U * v::maximum + 3U * paid_overhead + 1024U + 96U + fixed_state;
inline constexpr std::size_t decode_named = v::decode_named + 2U * v::maximum + paid_overhead + fixed_state;
static_assert(maximum_frame == 65600U && maximum_paid == 65760U && encode_named == 21540412U &&
              decode_named == 10266588U && encode_named < 22U * 1024U * 1024U && decode_named < 12U * 1024U * 1024U);

enum class Status : std::uint8_t {
    ok,
    extent,
    alias,
    budget,
    cancelled,
    descriptor,
    identity,
    codec,
    source,
    internal
};
enum class Kind : std::uint8_t { ordinary = 0U, no_cross = 1U, cross = 2U };

struct Plan {
    std::uint8_t width{};
    std::array<std::uint8_t, 32U> modes{};
    bool operator==(const Plan&) const noexcept = default;
};
struct Arm {
    bool offered{}, fast_no_match{};
    Plan plan{};
    std::uint64_t numerator{}, denominator{};
    v::Meta meta{};
    v::Work old_work{};
    std::size_t frame{}, paid{};
    Digest descriptor_sha{};
    std::uint8_t full_cold{}, slice_cold{};
    bool operator==(const Arm&) const noexcept = default;
};
struct Work {
    std::array<Arm, 3U> arms{};
    std::uint64_t sample_values{}, histogram_cells{}, raw_reads{};
    Kind strongest{Kind::ordinary};
    std::size_t strongest_paid{}, selected_paid{};
    bool operator==(const Work&) const noexcept = default;
};
struct Result {
    Status status{Status::extent};
    Kind kind{Kind::ordinary};
    std::size_t written{};
    Digest descriptor_sha{};
    Work work{};
};
// Strong SHA256 of bounded bytes, including exactly the previous V1 wire cap.
[[nodiscard]] std::optional<Digest> hash_frame(View bytes) noexcept;
// Borrowed stable mutually disjoint source, descriptor128, capacity64+n and stop.
// On failure both outputs unchanged. Success publishes descriptor and exact frame
// prefix only after full checks. Retain the returned descriptor SHA independently.
[[nodiscard]] Result encode(View input, Mutable descriptor, Mutable frame_capacity, std::size_t named_bytes,
                            Cancel stop) noexcept;
// No new V1 wire: all arms are exact ordinary V1 frames over original or reversible
// transformed logical bytes. External expected descriptor SHA required; no self-auth.
// A complete source inverse precedes publication of any nonempty in-bounds slice.
[[nodiscard]] Status decode(View descriptor, Digest expected_descriptor_sha, View frame, std::size_t offset,
                            Mutable output, std::size_t named_bytes, Cancel stop) noexcept;
}  // namespace flitz::research::paid_record_lane_v1

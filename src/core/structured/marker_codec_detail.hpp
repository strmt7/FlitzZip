#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Private exact coordinate interfaces, independently exercised by the research contracts.
namespace flitzzip::structured::marker_detail {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;

inline constexpr std::size_t kDigits = 18U;

using Markers = std::array<std::byte, kDigits>;
using Positions = std::vector<std::size_t>;
using MarkerWidths = std::array<std::uint8_t, 256U>;

// The two grouping geometries share the same literal skeleton. The gap
// geometry has two numeric predictors; the prefix geometry retains earlier
// marker widths and punctuation across neighboring lexical fields.
enum class Plan : std::uint8_t { GapDelta, GapBits, PrefixBits };

struct Extents {
    std::size_t runs = 0U;
    std::size_t skeleton = 0U;
    std::size_t numeric = 0U;
};

struct Streams {
    Bytes skeleton;
    Bytes codes;
};

struct Geometry {
    Positions counts;
    std::vector<std::uint16_t> lanes;
    std::size_t runs = 0U;
    std::size_t original = 0U;
    std::size_t numeric = 0U;
};

// Purpose: Find a complete absent-byte marker set for the source.
// Inputs: Borrowed source bytes. Outputs: Markers or no admissible set.
std::optional<Markers> find_markers(View source);

// Purpose: Measure exact skeleton and compact digit-code extents.
// Inputs: Borrowed source. Outputs: Run, skeleton and numeric counts.
Extents measure_source(View source);

// Purpose: Separate the literal skeleton and original-order numeric codes.
// Inputs: Source, admitted markers and its measured extents.
// Outputs: Owned exact skeleton/code streams.
Streams separate(View source, const Markers& markers, Extents extents);

// Purpose: Map each admitted marker to its original digit width.
// Inputs: Complete marker set. Outputs: Fixed width lookup or duplicate-marker failure.
MarkerWidths marker_widths(View markers);

// Purpose: Count and locate exact grouping lanes without moving code bytes.
// Inputs: Skeleton, marker widths, grouping plan and expected run count.
// Outputs: Owned counts and compact lane identifiers with decoded geometry.
Geometry measure_markers(View skeleton, const MarkerWidths& widths, Plan plan, std::size_t expected_runs);

// Purpose: Group original-order compact codes by the selected geometry.
// Inputs: Exact code stream, measured geometry and plan. Outputs: Owned grouped bytes.
Bytes group_codes(View codes, const Geometry& geometry, Plan plan);

// Purpose: Apply or invert each group's exact numeric transform.
// Inputs: Source and exclusive destination, lane counts, plan and inverse flag.
// Outputs: Writes the complete transformed extent.
void transform_groups(View source, std::span<std::byte> dest, const Positions& counts, Plan plan, bool inverse);

// Purpose: Interleave the literal skeleton and exact grouped codes into the original bytes.
// Inputs: Skeleton, inverse numeric bytes, marker widths, geometry, plan and exact output.
// Outputs: Writes every original byte in source order.
void restore_streams(View skeleton, View numeric, const MarkerWidths& widths, const Geometry& geometry, Plan plan,
                     std::span<std::byte> output);

}  // namespace flitzzip::structured::marker_detail

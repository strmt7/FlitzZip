#include "core/structured/marker_codec_detail.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>

namespace flitzzip::research {

using namespace flitzzip::structured;

using namespace marker_detail;

// Purpose: Verify literal markers, compact original codes and every native plan.
// Inputs: None; exact padded digits and a long literal run.
// Outputs: Four direct coordinate/inverse checks, independent of the selected frame.
void test_marker_transform_contracts() {
    std::string source;
    for (unsigned row = 0U; row < 40U; ++row) {
        source += "x01;y002;";
    }
    source += "123456789012345678901";
    const auto input = std::as_bytes(std::span(source));
    const auto markers = find_markers(input);
    const auto extents = measure_source(input);
    if (!markers || extents.runs != 80U || extents.numeric != 120U) {
        throw std::runtime_error("marker research forward extent differs");
    }
    const auto streams = separate(input, *markers, extents);
    constexpr std::array expected_skeleton{std::byte{'x'}, std::byte{1}, std::byte{';'},
                                           std::byte{'y'}, std::byte{2}, std::byte{';'}};
    constexpr std::array expected_codes{std::byte{1}, std::byte{2}, std::byte{0}};
    if (!std::ranges::equal(View(streams.skeleton).first(expected_skeleton.size()), expected_skeleton) ||
        !std::ranges::equal(View(streams.codes).first(expected_codes.size()), expected_codes) ||
        !std::ranges::equal(View(streams.skeleton).last(21U), input.last(21U))) {
        throw std::runtime_error("marker research forward coordinate differs");
    }
    const auto widths = marker_widths(*markers);
    for (const auto plan : {Plan::GapDelta, Plan::GapBits, Plan::PrefixBits}) {
        const auto geometry = measure_markers(streams.skeleton, widths, plan, extents.runs);
        const auto grouped = group_codes(streams.codes, geometry, plan);
        Bytes transformed(grouped.size());
        Bytes inverse(grouped.size());
        transform_groups(grouped, transformed, geometry.counts, plan, false);
        transform_groups(transformed, inverse, geometry.counts, plan, true);
        Bytes restored(input.size());
        restore_streams(streams.skeleton, inverse, widths, geometry, plan, restored);
        if (grouped != inverse || !std::ranges::equal(input, restored)) {
            throw std::runtime_error("marker research plan coordinate readback differs");
        }
    }
}

}  // namespace flitzzip::research

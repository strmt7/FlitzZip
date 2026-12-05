#include "marker_codec.hpp"
#include "numeric_transform.hpp"

#include "core/checksum.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace flitzzip::research {
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
constexpr std::size_t kMaxBlock = 8U * 1024U * 1024U;
constexpr std::size_t kMaxRuns = 2000000U;
constexpr std::size_t kDigits = 18U;
constexpr std::size_t kBuckets = 1024U;
constexpr std::size_t kContext = 12U;
constexpr std::size_t kHeader = 1U + 5U * 4U + kDigits;
constexpr std::size_t kSample = 32U * 1024U;
using Markers = std::array<std::byte, kDigits>;
using Positions = std::vector<std::size_t>;
using MarkerWidths = std::array<std::uint8_t, 256U>;

// The two grouping geometries share the same literal skeleton. The gap
// geometry has two numeric predictors; the prefix geometry retains earlier
// marker widths and punctuation across neighboring lexical fields.
enum class Plan : std::uint8_t { GapDelta, GapBits, PrefixBits };

bool prefix_plan(Plan plan) {
    return plan == Plan::PrefixBits;
}

NumericMode numeric_mode(Plan plan) {
    return plan == Plan::GapDelta ? NumericMode::DeltaShuffle : NumericMode::DeltaBitPlane;
}

bool digit(std::byte value) {
    return value >= std::byte{'0'} && value <= std::byte{'9'};
}

std::size_t storage_width(std::size_t digits) {
    return digits <= 2U ? 1U : digits <= 4U ? 2U : digits <= 9U ? 4U : 8U;
}

std::size_t lane_width(Plan plan, std::size_t index) {
    const auto group = index / kBuckets;
    return prefix_plan(plan) ? std::size_t{1} << group : storage_width(group + 1U);
}

std::size_t lane_count(Plan plan) {
    return (prefix_plan(plan) ? 4U : kDigits) * kBuckets;
}

std::size_t lane(Plan plan, View skeleton, View gap, std::size_t marker, std::size_t digits) {
    const auto width = storage_width(digits);
    const auto context = prefix_plan(plan) ? skeleton.first(marker) : gap;
    const auto trailing = context.last(std::min(kContext, context.size()));
    const auto bucket = static_cast<std::size_t>(crc32(trailing)) & (kBuckets - 1U);
    const auto group = prefix_plan(plan) ? (width == 8U ? 3U : width == 4U ? 2U : width == 2U ? 1U : 0U) : digits - 1U;
    return group * kBuckets + bucket;
}

void put_uint(std::span<std::byte> target, std::uint64_t value) {
    for (std::size_t i = 0; i < target.size(); ++i) {
        target[i] = static_cast<std::byte>(value >> (i * 8U));
    }
}

std::uint64_t get_uint(View bytes) {
    std::uint64_t value = 0U;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        value |= std::to_integer<std::uint64_t>(bytes[i]) << (8U * i);
    }
    return value;
}

bool excessive_controls(View sample) {
    std::size_t count = 0U;
    for (const auto value : sample) {
        if (value < std::byte{32} && value != std::byte{'\n'} && value != std::byte{'\r'} && value != std::byte{'\t'} &&
            ++count > sample.size() / 100U) {
            return true;
        }
    }
    return false;
}

bool text_sample(View source) {
    if (source.size() <= 3U * kSample) {
        return !excessive_controls(source);
    }
    return !excessive_controls(source.first(kSample)) ||
           !excessive_controls(source.subspan((source.size() - kSample) / 2U, kSample)) ||
           !excessive_controls(source.last(kSample));
}

// Choose only bytes absent from the complete original block. The explicit
// mapping preserves arbitrary literal bytes, including Unicode and CRLF.
std::optional<Markers> find_markers(View source) {
    std::array<bool, 256U> present{};
    for (const auto byte : source) {
        present[std::to_integer<std::uint8_t>(byte)] = true;
    }
    Markers markers{};
    std::size_t count = 0U;
    for (std::size_t i = 0; i < present.size() && count < markers.size(); ++i) {
        if (!present[i]) {
            markers[count++] = static_cast<std::byte>(i);
        }
    }
    return count == markers.size() ? std::optional{markers} : std::nullopt;
}

// Visit maximal digit runs and preceding literal fragments. Runs longer
// than eighteen digits remain exact literal bytes in the following gap.
template <typename Consume> View visit_runs(View source, const Consume& consume) {
    std::size_t previous = 0U;
    for (std::size_t i = 0U; i < source.size();) {
        if (!digit(source[i])) {
            ++i;
            continue;
        }
        const auto start = i;
        while (i < source.size() && digit(source[i])) {
            ++i;
        }
        const auto count = i - start;
        if (count <= kDigits) {
            consume(source.subspan(previous, start - previous), source.subspan(start, count));
            previous = i;
        }
    }
    return source.subspan(previous);
}

struct Extents {
    std::size_t runs = 0U;
    std::size_t skeleton = 0U;
    std::size_t numeric = 0U;
};

Extents measure_source(View source) {
    Extents result{0U, source.size(), 0U};
    visit_runs(source, [&](View, View run) {
        ++result.runs;
        result.skeleton -= run.size() - 1U;
        result.numeric += storage_width(run.size());
    });
    return result;
}

std::uint64_t parse_digits(View digits) {
    std::uint64_t value = 0U;
    for (const auto byte : digits) {
        value = value * 10U + std::to_integer<std::uint8_t>(byte) - static_cast<unsigned>('0');
    }
    return value;
}

// The original-order compact codes and skeleton are parsed once and reused
// by both context geometries and all three numeric frame candidates.
struct Streams {
    Bytes skeleton;
    Bytes codes;
};

Streams separate(View source, const Markers& markers, Extents extents) {
    Streams result{Bytes(extents.skeleton), Bytes(extents.numeric)};
    std::size_t skeleton_pos = 0U;
    std::size_t code_pos = 0U;
    const auto tail = visit_runs(source, [&](View gap, View run) {
        std::ranges::copy(gap, result.skeleton.begin() + skeleton_pos);
        skeleton_pos += gap.size();
        result.skeleton[skeleton_pos++] = markers[run.size() - 1U];
        const auto width = storage_width(run.size());
        put_uint(std::span(result.codes).subspan(code_pos, width), parse_digits(run));
        code_pos += width;
    });
    std::ranges::copy(tail, result.skeleton.begin() + skeleton_pos);
    return result;
}

MarkerWidths marker_widths(View markers) {
    MarkerWidths result{};
    for (std::size_t i = 0; i < markers.size(); ++i) {
        auto& width = result[std::to_integer<std::uint8_t>(markers[i])];
        if (width != 0U) {
            throw std::runtime_error("marker research duplicate marker");
        }
        width = static_cast<std::uint8_t>(i + 1U);
    }
    return result;
}

template <typename Consume> View visit_markers(View skeleton, const MarkerWidths& widths, const Consume& consume) {
    std::size_t previous = 0U;
    for (std::size_t i = 0U; i < skeleton.size(); ++i) {
        const auto width = widths[std::to_integer<std::uint8_t>(skeleton[i])];
        if (width != 0U) {
            consume(skeleton.subspan(previous, i - previous), width, i);
            previous = i + 1U;
        }
    }
    return skeleton.subspan(previous);
}

struct Geometry {
    Positions counts;
    std::size_t runs = 0U;
    std::size_t original = 0U;
    std::size_t numeric = 0U;
};

Geometry measure_markers(View skeleton, const MarkerWidths& widths, Plan plan) {
    Geometry result{Positions(lane_count(plan)), 0U, skeleton.size(), 0U};
    visit_markers(skeleton, widths, [&](View gap, std::size_t digits, std::size_t marker) {
        ++result.runs;
        ++result.counts[lane(plan, skeleton, gap, marker, digits)];
        result.original += digits - 1U;
        result.numeric += storage_width(digits);
    });
    return result;
}

Positions offsets(const Positions& counts, Plan plan) {
    Positions result(counts.size());
    std::size_t position = 0U;
    for (std::size_t i = 0U; i < counts.size(); ++i) {
        result[i] = position;
        position += counts[i] * lane_width(plan, i);
    }
    return result;
}

Bytes group_codes(const Streams& streams, const MarkerWidths& widths, const Geometry& geometry, Plan plan) {
    Bytes result(geometry.numeric);
    auto positions = offsets(geometry.counts, plan);
    std::size_t code_pos = 0U;
    visit_markers(streams.skeleton, widths, [&](View gap, std::size_t digits, std::size_t marker) {
        const auto index = lane(plan, streams.skeleton, gap, marker, digits);
        const auto width = storage_width(digits);
        std::ranges::copy(View(streams.codes).subspan(code_pos, width), result.begin() + positions[index]);
        code_pos += width;
        positions[index] += width;
    });
    return result;
}

void transform_groups(View source, std::span<std::byte> dest, const Positions& counts, Plan plan, bool inverse) {
    std::size_t position = 0U;
    for (std::size_t i = 0U; i < counts.size(); ++i) {
        if (counts[i] == 0U) {
            continue;
        }
        const auto width = lane_width(plan, i);
        const auto bytes = counts[i] * width;
        const auto input = source.subspan(position, bytes);
        auto output = dest.subspan(position, bytes);
        if (width == 1U) {
            transform_numeric_byte_codes(input, output, numeric_mode(plan), inverse);
        } else {
            transform_numeric_bytes(input, output, {numeric_mode(plan), static_cast<std::uint8_t>(width)}, inverse);
        }
        position += bytes;
    }
}

struct NumericFrame {
    Plan plan;
    Bytes frame;
};

// Only numeric frames vary between the admitted candidates. The two gap
// predictors reuse the identical grouped codes and lane counts.
void consider_geometry(const Streams& streams, const MarkerWidths& widths, std::span<const Plan> plans,
                       std::size_t budget, const ResearchFrameEncoder& encode, std::optional<NumericFrame>& best) {
    const auto geometry = measure_markers(streams.skeleton, widths, plans.front());
    const auto grouped = group_codes(streams, widths, geometry, plans.front());
    Bytes transformed(grouped.size());
    for (const auto plan : plans) {
        transform_groups(grouped, transformed, geometry.counts, plan, false);
        const auto frame = encode(transformed);
        if (!frame.empty() && frame.size() <= budget && (!best || frame.size() < best->frame.size())) {
            best = NumericFrame{plan, Bytes(frame.begin(), frame.end())};
        }
    }
}

void write_digits(std::uint64_t value, std::span<std::byte> digits) {
    for (std::size_t i = digits.size(); i > 0U; --i) {
        digits[i - 1U] = static_cast<std::byte>('0' + value % 10U);
        value /= 10U;
    }
    if (value != 0U) {
        throw std::runtime_error("marker research digit width differs");
    }
}

void restore_streams(View skeleton, View numeric, const MarkerWidths& widths, const Geometry& geometry, Plan plan,
                     std::span<std::byte> output) {
    auto positions = offsets(geometry.counts, plan);
    std::size_t output_pos = 0U;
    const auto tail = visit_markers(skeleton, widths, [&](View gap, std::size_t digits, std::size_t marker) {
        std::ranges::copy(gap, output.begin() + output_pos);
        output_pos += gap.size();
        const auto index = lane(plan, skeleton, gap, marker, digits);
        const auto width = storage_width(digits);
        const auto value = get_uint(numeric.subspan(positions[index], width));
        positions[index] += width;
        write_digits(value, output.subspan(output_pos, digits));
        output_pos += digits;
    });
    std::ranges::copy(tail, output.begin() + output_pos);
}

}  // namespace

std::optional<Bytes> encode_marker_payload(View source, std::size_t budget, const ResearchFrameEncoder& encode) {
    if (source.empty() || source.size() > kMaxBlock || budget <= kHeader || budget > source.size() ||
        !text_sample(source)) {
        return std::nullopt;
    }
    const auto markers = find_markers(source);
    if (!markers) {
        return std::nullopt;
    }
    const auto extents = measure_source(source);
    if (extents.runs < 32U || extents.runs > kMaxRuns) {
        return std::nullopt;
    }
    const auto streams = separate(source, *markers, extents);
    const auto first = encode(streams.skeleton);
    if (first.empty() || first.size() > budget - kHeader) {
        return std::nullopt;
    }
    const auto first_size = first.size();
    Bytes result(kHeader);
    result.insert(result.end(), first.begin(), first.end());
    const auto widths = marker_widths(*markers);
    std::optional<NumericFrame> best;
    const std::array gap{Plan::GapDelta, Plan::GapBits};
    const std::array prefix{Plan::PrefixBits};
    const auto remaining = budget - result.size();
    consider_geometry(streams, widths, gap, remaining, encode, best);
    consider_geometry(streams, widths, prefix, remaining, encode, best);
    if (!best) {
        return std::nullopt;
    }
    auto header = std::span(result).first(kHeader);
    header[0] = static_cast<std::byte>(best->plan);
    put_uint(header.subspan(1U, 4U), extents.runs);
    put_uint(header.subspan(5U, 4U), streams.skeleton.size());
    put_uint(header.subspan(9U, 4U), streams.codes.size());
    put_uint(header.subspan(13U, 4U), first_size);
    put_uint(header.subspan(17U, 4U), best->frame.size());
    std::ranges::copy(*markers, header.begin() + 21U);
    result.insert(result.end(), best->frame.begin(), best->frame.end());
    return result;
}

void decode_marker_payload(View payload, std::span<std::byte> output, const ResearchFrameDecoder& decode) {
    if (output.size() > kMaxBlock || payload.size() < kHeader || payload.size() >= output.size()) {
        throw std::runtime_error("marker research payload extent differs");
    }
    const auto plan = static_cast<Plan>(payload[0]);
    const auto runs = static_cast<std::size_t>(get_uint(payload.subspan(1U, 4U)));
    const auto skeleton = static_cast<std::size_t>(get_uint(payload.subspan(5U, 4U)));
    const auto numeric = static_cast<std::size_t>(get_uint(payload.subspan(9U, 4U)));
    const auto first = static_cast<std::size_t>(get_uint(payload.subspan(13U, 4U)));
    const auto second = static_cast<std::size_t>(get_uint(payload.subspan(17U, 4U)));
    if (plan > Plan::PrefixBits || runs < 32U || runs > kMaxRuns || runs > skeleton || runs > numeric ||
        skeleton > output.size() || numeric > output.size() || first == 0U || second == 0U ||
        kHeader + first + second != payload.size()) {
        throw std::runtime_error("marker research stream extents differ");
    }
    const auto widths = marker_widths(payload.subspan(21U, kDigits));
    Bytes skeleton_bytes(skeleton);
    decode(payload.subspan(kHeader, first), skeleton_bytes);
    const auto geometry = measure_markers(skeleton_bytes, widths, plan);
    if (geometry.runs != runs || geometry.original != output.size() || geometry.numeric != numeric) {
        throw std::runtime_error("marker research reconstructed geometry differs");
    }
    Bytes transformed(numeric);
    decode(payload.subspan(kHeader + first, second), transformed);
    Bytes grouped(numeric);
    transform_groups(transformed, grouped, geometry.counts, plan, true);
    restore_streams(skeleton_bytes, grouped, widths, geometry, plan, output);
}

}  // namespace flitzzip::research

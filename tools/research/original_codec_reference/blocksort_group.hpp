#pragma once

// Original private complete group frame using a known block-sort transform.
// No product wire, device implementation, random-access equivalence or
// novelty claim. Existing lexical/phrase frames remain independently valid.
#include "blocksort_reference.hpp"
#include "lexical_split_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::blocksort_group {
namespace bs = flitzzip::research::cyclic_blocksort;
namespace split = flitzzip::research::lexical_split;
namespace atom = flitzzip::research::direct_atom;
using bs::Bytes;
using View = std::span<const std::byte>;
using Group = std::span<const Bytes>;
inline constexpr std::size_t kMaxRows = 12U;
inline constexpr std::size_t kMaxRow = 4096U;
inline constexpr std::size_t kMaxLogical = kMaxRows * kMaxRow;
inline constexpr std::size_t kMaxStream = 65536U;
inline constexpr std::size_t kHeader = 44U;
inline constexpr std::size_t kDirectory = 8U;
inline constexpr std::size_t kMaxWire = kHeader + kMaxRows * kDirectory + kMaxStream;
static_assert(kMaxLogical <= bs::kMax && kMaxStream <= split::kMax);
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'B'}, std::byte{'S'},
                                                  std::byte{'G'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
enum class Mode : std::uint32_t { original = 0U, column = 1U, recency = 2U, zero_run = 3U };
inline void need(bool value, const char* message) {
    bs::need(value, message);
}
inline std::size_t logical(Group source) {
    need(!source.empty() && source.size() <= kMaxRows, "group row count");
    std::size_t total = 0U;
    for (const auto& row : source) {
        need(!row.empty() && row.size() <= kMaxRow, "group row extent");
        total += row.size();
    }
    need(total <= kMaxLogical, "group total extent");
    return total;
}
// Zero is reserved as a run marker; every nonzero rank is a literal byte.
// A maximal run is represented by its shortest positive base-128 length.
inline Bytes encode_zero(View ranks) {
    need(!ranks.empty() && ranks.size() <= kMaxLogical, "zero run input");
    Bytes out;
    out.reserve(2U * ranks.size());
    std::size_t pos = 0U;
    while (pos < ranks.size()) {
        if (ranks[pos] != std::byte{}) {
            out.push_back(ranks[pos++]);
            continue;
        }
        const auto start = pos++;
        while (pos < ranks.size() && ranks[pos] == std::byte{}) {
            ++pos;
        }
        auto count = pos - start;
        out.push_back(std::byte{});
        while (count >= 128U) {
            out.push_back(bs::byte(static_cast<unsigned>(count & 127U) | 128U));
            count >>= 7U;
        }
        out.push_back(bs::byte(static_cast<unsigned>(count)));
    }
    need(!out.empty() && out.size() <= 2U * ranks.size(), "zero run encoded extent");
    return out;
}
inline Bytes decode_zero(View stream, std::size_t expected) {
    need(expected != 0U && expected <= kMaxLogical && !stream.empty() && stream.size() <= 2U * expected,
         "zero run extent");
    Bytes out;
    out.reserve(expected);
    std::size_t pos = 0U;
    while (pos < stream.size()) {
        need(out.size() < expected, "zero run output exceeded");
        const auto item = stream[pos++];
        if (item != std::byte{}) {
            out.push_back(item);
            continue;
        }
        std::uint32_t count = 0U;
        bool finished = false;
        for (unsigned group = 0U; group < 3U; ++group) {
            need(pos < stream.size(), "zero run truncated count");
            const auto code = bs::octet(stream[pos++]);
            const auto digit = code & 127U;
            count |= static_cast<std::uint32_t>(digit) << (7U * group);
            if ((code & 128U) == 0U) {
                need(count != 0U && (group == 0U || digit != 0U), "zero run noncanonical count");
                finished = true;
                break;
            }
        }
        need(finished && count <= expected - out.size(), "zero run count bound");
        out.insert(out.end(), count, std::byte{});
        need(pos == stream.size() || stream[pos] != std::byte{}, "zero run adjacent runs");
    }
    need(out.size() == expected, "zero run exact extent");
    return out;
}
inline std::uint32_t checksum(View wire) {
    need(wire.size() >= kHeader && wire.size() <= kMaxWire, "group checksum extent");
    std::uint32_t state = 0xffffffffU;
    for (std::size_t i = 0U; i < wire.size(); ++i) {
        state ^= i >= 40U && i < 44U ? 0U : bs::octet(wire[i]);
        for (unsigned j = 0U; j < 8U; ++j) {
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0x82f63b78U : 0U);
        }
    }
    return ~state;
}
inline void store32(Bytes& value, std::size_t offset, std::uint32_t item) {
    need(offset <= value.size() && value.size() - offset >= 4U, "group scalar extent");
    for (unsigned i = 0U; i < 4U; ++i) {
        value.at(offset + i) = bs::byte(item >> (8U * i));
    }
}
inline void push32(Bytes& output, std::size_t item) {
    need(item <= kMaxWire, "group scalar bound");
    atom::put(output, static_cast<std::uint32_t>(item), 4U);
}
inline Bytes make(Group source, Mode mode, std::size_t primary, std::size_t stream_logical, const split::Row& body) {
    const auto total = logical(source);
    const auto mode_value = static_cast<std::uint32_t>(mode);
    need(mode_value <= 3U && (mode == Mode::original ? primary == 0U : primary <= total) && stream_logical != 0U &&
             stream_logical <= kMaxStream &&
             (mode == Mode::zero_run ? stream_logical <= 2U * total : stream_logical == total) && !body.body.empty() &&
             (body.coded ? body.body.size() < stream_logical : body.body.size() == stream_logical),
         "group frame admission");
    Bytes out(kMagic.begin(), kMagic.end());
    const auto extent = kHeader + source.size() * kDirectory + body.body.size();
    for (const auto v : {extent, source.size(), total, static_cast<std::size_t>(mode_value), primary, stream_logical,
                         body.body.size(), static_cast<std::size_t>(body.coded), std::size_t{0U}}) {
        push32(out, v);
    }
    for (const auto& row : source) {
        push32(out, row.size());
        atom::put(out, atom::crc(row), 4U);
    }
    atom::append(out, body.body);
    need(out.size() == extent, "group exact wire extent");
    store32(out, 40U, checksum(out));
    return out;
}
inline std::vector<Bytes> decode(View wire) {
    need(wire.size() >= kHeader && wire.size() <= kMaxWire && std::equal(kMagic.begin(), kMagic.end(), wire.begin()) &&
             atom::get(wire, 8U, 4U) == wire.size() && atom::get(wire, 40U, 4U) == checksum(wire),
         "group frame checksum/extent");
    const auto num = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    const auto total = static_cast<std::size_t>(atom::get(wire, 16U, 4U));
    const auto tag = atom::get(wire, 20U, 4U);
    const auto primary = static_cast<std::size_t>(atom::get(wire, 24U, 4U));
    const auto stream = static_cast<std::size_t>(atom::get(wire, 28U, 4U));
    const auto stored = static_cast<std::size_t>(atom::get(wire, 32U, 4U));
    const auto coded = atom::get(wire, 36U, 4U);
    need(num != 0U && num <= kMaxRows && num <= (wire.size() - kHeader) / kDirectory && total != 0U &&
             total <= kMaxLogical && tag <= 3U && (tag == 0U ? primary == 0U : primary <= total) && stream != 0U &&
             stream <= kMaxStream && (tag == 3U ? stream <= 2U * total : stream == total) && coded <= 1U &&
             stored != 0U && (coded == 1U ? stored < stream : stored == stream),
         "group frame scalar admission");
    const auto start = kHeader + num * kDirectory;
    need(stored == wire.size() - start, "group payload/trailing extent");
    std::vector<std::pair<std::size_t, std::uint32_t>> rows;
    rows.reserve(num);
    std::size_t sum = 0U;
    for (std::size_t i = 0U; i < num; ++i) {
        const auto offset = kHeader + i * kDirectory;
        const auto n = static_cast<std::size_t>(atom::get(wire, offset, 4U));
        need(n != 0U && n <= kMaxRow && n <= total - sum, "group directory row extent");
        rows.emplace_back(n, atom::get(wire, offset + 4U, 4U));
        sum += n;
    }
    need(sum == total, "group directory coverage");
    auto data = split::restore_row(wire.subspan(start, stored), stream, coded == 1U);
    if (tag == 3U) {
        data = decode_zero(data, total);
    }
    if (tag == 2U || tag == 3U) {
        data = bs::inverse_recency(data);
    }
    if (tag != 0U) {
        data = bs::restore(data, primary);
    }
    need(data.size() == total, "group exact decoded extent");
    std::vector<Bytes> result;
    result.reserve(num);
    std::size_t cursor = 0U;
    for (const auto& [n, crc] : rows) {
        const auto row = View(data).subspan(cursor, n);
        need(atom::crc(row) == crc, "group row checksum");
        result.emplace_back(row.begin(), row.end());
        cursor += n;
    }
    return result;
}
struct Offer {
    Mode mode{};
    bool coded{};
    Bytes wire;
};
inline std::vector<Offer> offers(Group source) {
    const auto total = logical(source);
    Bytes joined;
    joined.reserve(total);
    for (const auto& row : source) {
        atom::append(joined, row);
    }
    const auto transformed = bs::sort(joined);
    const auto ranks = bs::recency(transformed.column);
    const auto runs = encode_zero(ranks);
    const std::array<View, 4U> candidates{joined, transformed.column, ranks, runs};
    std::vector<Offer> result;
    result.reserve(8U);
    for (std::size_t i = 0U; i < candidates.size(); ++i) {
        const auto item = candidates[i];
        if (item.size() > kMaxStream) {
            continue;
        }
        const auto mode = static_cast<Mode>(i);
        const auto primary = i == 0U ? 0U : transformed.primary;
        result.push_back(
            {mode, false, make(source, mode, primary, item.size(), {Bytes(item.begin(), item.end()), false})});
        const auto entropy = split::encode_row(item, 9U);
        if (entropy.coded) {
            result.push_back({mode, true, make(source, mode, primary, item.size(), entropy)});
        }
    }
    return result;
}
}  // namespace flitzzip::research::blocksort_group

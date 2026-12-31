#pragma once

#include "core/archive_index.hpp"
#include "core/archive_index_lanes.hpp"
#include "core/result.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace flitzzip_test::compact_index_malformed {

inline constexpr std::size_t kHeaderBytes = 20U;
inline constexpr std::size_t kLanes = 12U;
inline constexpr std::size_t kTableBytes = kHeaderBytes + 4U * kLanes;
inline constexpr std::size_t kDirectedRefusals = 19U;
using Streams = std::array<std::string, kLanes>;

inline void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("compact index malformed fixture contract differs");
    }
}

inline std::uint32_t read_u32(std::string_view bytes, std::size_t offset) {
    require(offset <= bytes.size() && bytes.size() - offset >= 4U);
    std::uint32_t value = 0U;
    for (std::size_t i = 0U; i < 4U; ++i) {
        value |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + i])) << (8U * i);
    }
    return value;
}

inline void put_u32(std::string& bytes, std::uint32_t value) {
    for (std::size_t i = 0U; i < 4U; ++i) {
        bytes.push_back(static_cast<char>(static_cast<unsigned char>(value >> (8U * i))));
    }
}

inline std::string variable(std::uint64_t value) {
    std::string encoded;
    do {
        const auto next = static_cast<unsigned char>((value & 127U) | (value >= 128U ? 128U : 0U));
        encoded.push_back(static_cast<char>(next));
        value >>= 7U;
    } while (value != 0U);
    return encoded;
}

inline void first_variable(std::string& stream, std::string_view replacement) {
    std::size_t count = 0U;
    do {
        require(count < stream.size() && count < 10U);
    } while ((static_cast<unsigned char>(stream[count++]) & 128U) != 0U);
    stream.replace(0U, count, replacement);
}

inline Streams separate(std::string_view bytes) {
    require(bytes.size() >= kTableBytes && bytes.substr(0U, 8U) == "SUZL0001");
    Streams streams;
    std::size_t at = kTableBytes;
    for (std::size_t i = 0U; i < kLanes; ++i) {
        const auto size = static_cast<std::size_t>(read_u32(bytes, kHeaderBytes + i * 4U));
        require(at <= bytes.size() && size <= bytes.size() - at);
        streams[i] = bytes.substr(at, size);
        at += size;
    }
    require(at == bytes.size());
    return streams;
}

inline std::string repack(std::string_view original, const Streams& streams) {
    require(original.size() >= kHeaderBytes);
    std::string bytes(original.substr(0U, kHeaderBytes));
    for (const auto& stream : streams) {
        require(stream.size() <= std::numeric_limits<std::uint32_t>::max());
        put_u32(bytes, static_cast<std::uint32_t>(stream.size()));
    }
    for (const auto& stream : streams) {
        bytes += stream;
    }
    return bytes;
}

inline void refuse(std::string_view bytes, std::size_t size, std::string_view reason) {
    try {
        (void)flitzzip::decode_compact_index_lanes(bytes, size, {});
    } catch (const flitzzip::ArchiveError& error) {
        require(std::string_view(error.what()) == reason);
        return;
    }
    throw std::runtime_error("compact index malformed lane was accepted");
}

// Exercise the real lane reader on the existing packed-leader/follower and
// ordinary-member fixture. Each mutation preserves all unrelated lanes and
// reprices lengths when the changed lane grows or shrinks.
inline std::size_t run(std::string_view original, std::string_view encoded) {
    require(flitzzip::decode_compact_index_lanes(encoded, original.size(), {}) == original);
    const auto streams = separate(encoded);
    require(streams[0U].starts_with(std::string_view("\0\6root/a", 8U)) && !streams[1U].empty() &&
            streams[1U].front() == '\2' && !streams[6U].empty() && streams[6U].front() == '\1');
    std::size_t checks = 0U;
    for (std::size_t cut = 0U; cut < encoded.size(); ++cut) {
        refuse(encoded.substr(0U, cut), original.size(), "compact index lane is incomplete");
        ++checks;
    }
    const auto directed = [&](std::string_view bytes, std::size_t extent, std::string_view reason) {
        refuse(bytes, extent, reason);
        ++checks;
    };
    const auto lanes = [&](const Streams& changed, std::string_view reason) {
        directed(repack(encoded, changed), original.size(), reason);
    };
    auto wire = std::string(encoded);
    wire[0U] = 'X';
    directed(wire, original.size(), "compact index lane framing differs");
    directed(encoded, flitzzip::kArchiveIndexHeaderBytes - 1U, "compact index lane framing differs");
    directed(encoded, flitzzip::kMaxCompactIndexBytes + 1U, "compact index lane framing differs");
    wire = encoded;
    wire[12U] = '\0';
    directed(wire, original.size(), "compact index lane header differs");
    wire = std::string(encoded) + '\0';
    directed(wire, original.size(), "compact index lane count differs");
    wire = encoded;
    wire.replace(16U, 4U, 4U, static_cast<char>(static_cast<unsigned char>(255U)));
    directed(wire, original.size(), "compact index lane count differs");
    auto changed = streams;
    changed[0U][0U] = '\1';
    lanes(changed, "compact index lane path extent differs");
    changed = streams;
    first_variable(changed[0U], std::string_view("\x80\0", 2U));
    lanes(changed, "compact index lane integer differs");
    changed = streams;
    changed[0U] = std::string("\0\x7f", 2U);
    lanes(changed, "compact index lane is incomplete");
    changed = streams;
    changed[0U] = std::string(1U, '\0') + variable(flitzzip::kMaxArchivePathBytes + 1U);
    lanes(changed, "compact index lane path extent differs");
    changed = streams;
    first_variable(changed[3U], variable(1U));
    lanes(changed, "compact index lane residual differs");
    changed = streams;
    first_variable(changed[3U], std::string(9U, static_cast<char>(static_cast<unsigned char>(128U))) + '\2');
    lanes(changed, "compact index lane integer differs");
    changed = streams;
    changed[1U][0U] = '\3';
    lanes(changed, "compact index lane entry extent differs");
    changed = streams;
    first_variable(changed[6U], variable(2U));
    lanes(changed, "compact index lane entry extent differs");
    changed = streams;
    changed[1U][0U] = '\0';
    first_variable(changed[6U], variable(2U));
    lanes(changed, "compact index lane block geometry differs");
    changed = streams;
    first_variable(changed[7U], variable(std::uint64_t{1U} << 32U));
    lanes(changed, "compact index lane slice extent differs");
    changed = streams;
    first_variable(changed[10U], variable(2U * ((std::uint64_t{1U} << 32U) - 130U)));
    lanes(changed, "compact index lane block extent differs");
    changed = streams;
    first_variable(changed[3U], variable(std::numeric_limits<std::uint64_t>::max() - 1U));
    first_variable(changed[4U], variable(std::numeric_limits<std::uint64_t>::max() - 1U));
    lanes(changed, "compact index lane payload extent differs");
    changed = streams;
    changed[11U].push_back('\0');
    lanes(changed, "compact index lane reconstruction differs");
    require(checks == encoded.size() + kDirectedRefusals);
    require(flitzzip::decode_compact_index_lanes(encoded, original.size(), {}) == original);
    return checks;
}

}  // namespace flitzzip_test::compact_index_malformed

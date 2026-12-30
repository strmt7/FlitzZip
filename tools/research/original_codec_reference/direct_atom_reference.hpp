#pragma once
#include "original_rans_reference.hpp"
#include "core/rans_block.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// Standalone private research grammar. One direct immutable dictionary atom at
// most, independently decoded row bodies; never a public FLZIP method.
namespace flitzzip::research::direct_atom {
namespace entropy = flitzzip::research::rans_reference;
using Bytes = entropy::Bytes;
using Pair = std::array<Bytes, 2U>;
inline constexpr std::size_t kMax = 65536U;
inline constexpr std::size_t kHeader = 24U;
inline constexpr std::size_t kRow = 20U;
inline constexpr std::size_t kFixed = kHeader + 2U * kRow;
inline constexpr std::array<std::size_t, 5U> kLengths{4U, 8U, 16U, 32U, 64U};
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'A'}, std::byte{'T'},
                                                  std::byte{'O'}, std::byte{'M'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr entropy::Options kEntropy{8U, 0U, 12U};
[[noreturn]] inline void refuse(const char* reason) {
    throw std::runtime_error(reason);
}
inline std::uint32_t crc(std::span<const std::byte> bytes) noexcept {
    std::uint32_t state = 0xFFFFFFFFU;
    for (auto value : bytes) {
        state ^= std::to_integer<std::uint32_t>(value);
        for (unsigned i = 0U; i < 8U; ++i)
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0x82F63B78U : 0U);
    }
    return ~state;
}
inline void put(Bytes& out, std::uint32_t x, unsigned width) {
    if ((width != 2U && width != 4U) || (width == 2U && x > 65535U))
        refuse("atom integer extent");
    for (unsigned i = 0U; i < width; ++i)
        out.push_back(static_cast<std::byte>((x >> (8U * i)) & 255U));
}
inline std::uint32_t get(std::span<const std::byte> in, std::size_t at, unsigned width) {
    if (at > in.size() || width > in.size() - at || width > 4U)
        refuse("atom truncated integer");
    std::uint32_t x = 0U;
    for (unsigned i = 0U; i < width; ++i)
        x |= std::to_integer<std::uint32_t>(in[at + i]) << (8U * i);
    return x;
}
inline void append(Bytes& out, std::span<const std::byte> bytes) {
    out.insert(out.end(), bytes.begin(), bytes.end());
}
struct Body {
    std::uint32_t count = 0U;
    std::uint32_t coded = 0U;
    Bytes bytes;
};
inline Body materialize(std::span<const std::byte> source, std::span<const std::byte> atom) {
    if (source.size() > kMax ||
        (!atom.empty() && std::find(kLengths.begin(), kLengths.end(), atom.size()) == kLengths.end()))
        refuse("atom body shape");
    Body body;
    Bytes literal;
    literal.reserve(source.size());
    for (std::size_t i = 0U; i < source.size();) {
        if (!atom.empty() && atom.size() <= source.size() - i &&
            std::equal(atom.begin(), atom.end(), source.begin() + static_cast<std::ptrdiff_t>(i))) {
            put(body.bytes, static_cast<std::uint32_t>(i), 2U);
            ++body.count;
            i += atom.size();
        } else {
            literal.push_back(source[i]);
            ++i;
        }
    }
    append(body.bytes, literal);
    if (!body.bytes.empty()) {
        auto compressed = entropy::encode(body.bytes, kEntropy, body.bytes.size());
        if (compressed) {
            body.coded = 1U;
            body.bytes = std::move(*compressed);
        }
    }
    return body;
}
inline Bytes candidate(const Pair& pair, std::span<const std::byte> atom) {
    if ((!atom.empty() && std::find(kLengths.begin(), kLengths.end(), atom.size()) == kLengths.end()) ||
        pair[0].size() > kMax || pair[1].size() > kMax)
        refuse("atom candidate shape");
    const std::array bodies{materialize(pair[0], atom), materialize(pair[1], atom)};
    if (!atom.empty() && bodies[0].count + bodies[1].count < 2U)
        return {};
    Bytes out(kMagic.begin(), kMagic.end());
    const auto full = kFixed + atom.size() + bodies[0].bytes.size() + bodies[1].bytes.size();
    put(out, static_cast<std::uint32_t>(full), 4U);
    put(out, static_cast<std::uint32_t>(atom.size()), 4U);
    put(out, 0U, 4U);
    put(out, 0U, 4U);
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto& body = bodies[member];
        put(out, static_cast<std::uint32_t>(pair[member].size()), 4U);
        put(out, body.count, 4U);
        put(out, static_cast<std::uint32_t>(body.bytes.size()), 4U);
        put(out, body.coded, 4U);
        put(out, crc(pair[member]), 4U);
    }
    append(out, atom);
    for (const auto& body : bodies)
        append(out, body.bytes);
    const auto sum = crc(std::span(out).subspan(kHeader));
    for (unsigned i = 0U; i < 4U; ++i)
        out[16U + i] = static_cast<std::byte>((sum >> (8U * i)) & 255U);
    if (out.size() != full)
        refuse("atom full extent");
    return out;
}
inline Bytes encode(const Pair& pair, unsigned effort) {
    if (effort < 1U || effort > 9U || pair[0].size() > kMax || pair[1].size() > kMax)
        refuse("atom input shape");
    auto best = candidate(pair, {});
    // Fixed nested schedule: each newly added length visits the first,
    // middle and last valid positions in member order. Higher levels carry
    // all earlier candidates; no claim optimal over unvisited substrings.
    for (std::size_t level = 0U; level < std::min<std::size_t>(effort, kLengths.size()); ++level) {
        const auto length = kLengths[level];
        for (const auto& member : pair) {
            if (member.size() < length)
                continue;
            const auto last = member.size() - length;
            const std::array positions{std::size_t{0U}, last / 2U, last};
            for (std::size_t position = 0U; position < positions.size(); ++position) {
                if (position != 0U && positions[position] == positions[position - 1U])
                    continue;
                auto trial = candidate(pair, std::span(member).subspan(positions[position], length));
                if (!trial.empty() && trial.size() < best.size())
                    best = std::move(trial);
            }
        }
    }
    return best;
}
inline Bytes restore_body(std::span<const std::byte> wire, std::size_t logical, std::uint32_t coded) {
    if (logical > kMax)
        refuse("atom logical extent");
    if (coded == 0U) {
        if (wire.size() != logical)
            refuse("atom raw extent");
        return Bytes(wire.begin(), wire.end());
    }
    if (coded != 1U || logical == 0U || wire.size() >= logical)
        refuse("atom encoded extent");
    const flitzzip::GpuRansBlockView view(wire, static_cast<std::uint32_t>(logical));
    if (view.precision() != kEntropy.precision || view.context_bits() != kEntropy.context_bits ||
        view.segment_shift() != kEntropy.segment_shift)
        refuse("atom entropy profile");
    std::vector<std::uint32_t> models(view.model_workspace_words());
    Bytes out(logical);
    view.decode(out, models);
    return out;
}
inline Pair decode(std::span<const std::byte> wire) {
    if (wire.size() < kFixed || wire.size() > kFixed + 2U * kMax ||
        !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || get(wire, 8U, 4U) != wire.size() ||
        get(wire, 20U, 4U) != 0U || get(wire, 16U, 4U) != crc(wire.subspan(kHeader)))
        refuse("atom frame");
    const auto atom_len = get(wire, 12U, 4U);
    if (atom_len > wire.size() - kFixed ||
        (atom_len != 0U && std::find(kLengths.begin(), kLengths.end(), atom_len) == kLengths.end()))
        refuse("atom dictionary extent");
    const auto atom = wire.subspan(kFixed, atom_len);
    auto cursor = kFixed + atom_len;
    std::uint32_t total_matches = 0U;
    Pair restored;
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto row = kHeader + member * kRow;
        const auto decoded = get(wire, row, 4U);
        const auto count = get(wire, row + 4U, 4U);
        const auto stored = get(wire, row + 8U, 4U);
        const auto coded = get(wire, row + 12U, 4U);
        const auto checksum = get(wire, row + 16U, 4U);
        if (decoded > kMax || cursor > wire.size() || stored > wire.size() - cursor ||
            (atom_len == 0U ? count != 0U : count > decoded / atom_len))
            refuse("atom row shape");
        total_matches += count;
        const auto logical = decoded - count * atom_len + 2U * count;
        const auto body = restore_body(wire.subspan(cursor, stored), logical, coded);
        auto& out = restored[member];
        out.reserve(decoded);
        std::size_t literal = 2U * count;
        std::size_t previous = 0U;
        for (std::size_t index = 0U; index < count; ++index) {
            const auto start = get(body, 2U * index, 2U);
            if (start < previous || start > decoded || atom_len > decoded - start ||
                start - previous > body.size() - literal)
                refuse("atom coordinate");
            append(out, std::span(body).subspan(literal, start - previous));
            literal += start - previous;
            append(out, atom);
            previous = start + atom_len;
        }
        if (decoded - previous != body.size() - literal)
            refuse("atom literal coverage");
        append(out, std::span(body).subspan(literal));
        if (out.size() != decoded || crc(out) != checksum)
            refuse("atom restored bytes");
        cursor += stored;
    }
    if (cursor != wire.size() || (atom_len != 0U && total_matches < 2U))
        refuse("atom complete group");
    return restored;
}
}  // namespace flitzzip::research::direct_atom

#pragma once
#include "direct_atom_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

// Separate private grammar. FZATOM01 is neither altered nor reinterpreted.
// The only new row mode is strict rANS-coded gap coordinates; no raw gap mode.
namespace flitzzip::research::direct_atom_gap {
namespace base = flitzzip::research::direct_atom;
namespace entropy = flitzzip::research::rans_reference;
using Bytes = base::Bytes;
using Pair = base::Pair;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'A'}, std::byte{'T'},
                                                  std::byte{'O'}, std::byte{'M'}, std::byte{'0'}, std::byte{'2'}};

inline Bytes unchanged_absolute(Bytes wire) {
    // Only the private version label changes. The old frame's CRC covers its
    // complete rows and bodies, not the label; all old tail bytes are preserved.
    if (wire.size() < base::kFixed || !std::equal(base::kMagic.begin(), base::kMagic.end(), wire.begin()))
        base::refuse("gap absolute source");
    std::copy(kMagic.begin(), kMagic.end(), wire.begin());
    return wire;
}

inline base::Body materialize(std::span<const std::byte> source, std::span<const std::byte> atom) {
    auto absolute = base::materialize(source, atom);
    if (absolute.count == 0U)
        return absolute;
    Bytes gaps, literals;
    literals.reserve(source.size());
    gaps.reserve(2U * absolute.count);
    std::size_t previous = 0U;
    std::uint32_t count = 0U;
    for (std::size_t i = 0U; i < source.size();) {
        if (atom.size() <= source.size() - i &&
            std::equal(atom.begin(), atom.end(), source.begin() + static_cast<std::ptrdiff_t>(i))) {
            base::put(gaps, static_cast<std::uint32_t>(i - previous), 2U);
            ++count;
            i += atom.size();
            previous = i;
        } else {
            literals.push_back(source[i]);
            ++i;
        }
    }
    base::append(gaps, literals);
    if (count != absolute.count ||
        gaps.size() != source.size() - static_cast<std::size_t>(count) * atom.size() + 2U * count)
        base::refuse("gap source geometry");
    // Same logical extent and original entropy profile. A raw gap tie is
    // never selected, and an encoded tie stays with the old absolute row.
    const auto limit = absolute.bytes.size();
    auto encoded = entropy::encode(gaps, base::kEntropy, limit);
    if (encoded && encoded->size() < limit) {
        absolute.coded = 3U;
        absolute.bytes = std::move(*encoded);
    }
    return absolute;
}

inline Bytes candidate(const Pair& pair, std::span<const std::byte> atom) {
    if (atom.empty() || std::find(base::kLengths.begin(), base::kLengths.end(), atom.size()) == base::kLengths.end() ||
        pair[0].size() > base::kMax || pair[1].size() > base::kMax)
        base::refuse("gap candidate shape");
    const std::array bodies{materialize(pair[0], atom), materialize(pair[1], atom)};
    if (bodies[0].count + bodies[1].count < 2U || (bodies[0].coded != 3U && bodies[1].coded != 3U))
        return {};
    Bytes out(kMagic.begin(), kMagic.end());
    const auto full = base::kFixed + atom.size() + bodies[0].bytes.size() + bodies[1].bytes.size();
    base::put(out, static_cast<std::uint32_t>(full), 4U);
    base::put(out, static_cast<std::uint32_t>(atom.size()), 4U);
    base::put(out, 0U, 4U);
    base::put(out, 0U, 4U);
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto& body = bodies[member];
        base::put(out, static_cast<std::uint32_t>(pair[member].size()), 4U);
        base::put(out, body.count, 4U);
        base::put(out, static_cast<std::uint32_t>(body.bytes.size()), 4U);
        base::put(out, body.coded, 4U);
        base::put(out, base::crc(pair[member]), 4U);
    }
    base::append(out, atom);
    for (const auto& body : bodies)
        base::append(out, body.bytes);
    const auto checksum = base::crc(std::span(out).subspan(base::kHeader));
    for (unsigned i = 0U; i < 4U; ++i)
        out[16U + i] = static_cast<std::byte>((checksum >> (8U * i)) & 255U);
    if (out.size() != full || full > base::kFixed + 2U * base::kMax)
        base::refuse("gap full extent");
    return out;
}

inline Bytes encode(const Pair& pair, unsigned effort) {
    // Preserve the actual entire FZATOM01 winner, even if a different
    // dictionary's gap candidate would tie it. Only a strictly smaller
    // complete FZATOM02 frame can replace it.
    auto best = unchanged_absolute(base::encode(pair, effort));
    for (std::size_t level = 0U; level < std::min<std::size_t>(effort, base::kLengths.size()); ++level) {
        const auto length = base::kLengths[level];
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

inline Pair decode(std::span<const std::byte> wire) {
    if (wire.size() < base::kFixed || wire.size() > base::kFixed + 2U * base::kMax ||
        !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || base::get(wire, 8U, 4U) != wire.size() ||
        base::get(wire, 20U, 4U) != 0U || base::get(wire, 16U, 4U) != base::crc(wire.subspan(base::kHeader)))
        base::refuse("gap frame");
    const auto atom_len = base::get(wire, 12U, 4U);
    if (atom_len > wire.size() - base::kFixed ||
        (atom_len != 0U && std::find(base::kLengths.begin(), base::kLengths.end(), atom_len) == base::kLengths.end()))
        base::refuse("gap dictionary extent");
    const auto atom = wire.subspan(base::kFixed, atom_len);
    auto cursor = base::kFixed + atom_len;
    std::uint32_t total_matches = 0U;
    Pair restored;
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto row = base::kHeader + member * base::kRow;
        const auto decoded = base::get(wire, row, 4U);
        const auto count = base::get(wire, row + 4U, 4U);
        const auto stored = base::get(wire, row + 8U, 4U);
        const auto coded = base::get(wire, row + 12U, 4U);
        const auto checksum = base::get(wire, row + 16U, 4U);
        if (decoded > base::kMax || cursor > wire.size() || stored > wire.size() - cursor ||
            (atom_len == 0U ? count != 0U : count > decoded / atom_len))
            base::refuse("gap row shape");
        if (coded != 0U && coded != 1U && coded != 3U)
            base::refuse("gap row mode");
        if (coded == 3U && count == 0U)
            base::refuse("gap mode without coordinates");
        total_matches += count;
        const auto logical = decoded - count * atom_len + 2U * count;
        const auto body = base::restore_body(wire.subspan(cursor, stored), logical, coded == 3U ? 1U : coded);
        auto& out = restored[member];
        out.reserve(decoded);
        std::size_t literal = 2U * count;
        std::size_t previous = 0U;
        for (std::size_t index = 0U; index < count; ++index) {
            const auto coordinate = base::get(body, 2U * index, 2U);
            if (coded == 3U && coordinate > decoded - previous)
                base::refuse("gap coordinate overflow");
            const auto start = coded == 3U ? previous + coordinate : static_cast<std::size_t>(coordinate);
            if (start < previous || start > decoded || atom_len > decoded - start ||
                start - previous > body.size() - literal)
                base::refuse("gap coordinate");
            base::append(out, std::span(body).subspan(literal, start - previous));
            literal += start - previous;
            base::append(out, atom);
            previous = start + atom_len;
        }
        if (decoded - previous != body.size() - literal)
            base::refuse("gap literal coverage");
        base::append(out, std::span(body).subspan(literal));
        if (out.size() != decoded || base::crc(out) != checksum)
            base::refuse("gap restored bytes");
        cursor += stored;
    }
    if (cursor != wire.size() || (atom_len != 0U && total_matches < 2U))
        base::refuse("gap complete group");
    return restored;
}
}  // namespace flitzzip::research::direct_atom_gap

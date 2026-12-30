#pragma once
#include "direct_atom_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

// Private independent-context-only frame; no atom/range reference, previous
// reader change, public mode or native GPU role.
namespace flitzzip::research::direct_context {
namespace atom = flitzzip::research::direct_atom;
namespace entropy = flitzzip::research::rans_reference;
using Bytes = atom::Bytes;
using Pair = atom::Pair;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'T'},
                                                  std::byte{'X'}, std::byte{'R'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::array<entropy::Options, 30U> kProfiles{
    entropy::Options{8U, 0U, 12U},  entropy::Options{8U, 0U, 10U},  entropy::Options{8U, 2U, 12U},
    entropy::Options{8U, 2U, 10U},  entropy::Options{8U, 4U, 12U},  entropy::Options{8U, 4U, 10U},
    entropy::Options{8U, 6U, 12U},  entropy::Options{8U, 6U, 10U},  entropy::Options{8U, 8U, 12U},
    entropy::Options{8U, 8U, 10U},  entropy::Options{10U, 0U, 12U}, entropy::Options{10U, 0U, 10U},
    entropy::Options{10U, 2U, 12U}, entropy::Options{10U, 2U, 10U}, entropy::Options{10U, 4U, 12U},
    entropy::Options{10U, 4U, 10U}, entropy::Options{10U, 6U, 12U}, entropy::Options{10U, 6U, 10U},
    entropy::Options{10U, 8U, 12U}, entropy::Options{10U, 8U, 10U}, entropy::Options{12U, 0U, 12U},
    entropy::Options{12U, 0U, 10U}, entropy::Options{12U, 2U, 12U}, entropy::Options{12U, 2U, 10U},
    entropy::Options{12U, 4U, 12U}, entropy::Options{12U, 4U, 10U}, entropy::Options{12U, 6U, 12U},
    entropy::Options{12U, 6U, 10U}, entropy::Options{12U, 8U, 12U}, entropy::Options{12U, 8U, 10U}};
inline constexpr std::array<std::size_t, 9U> kCutoffs{1U, 2U, 4U, 6U, 10U, 14U, 20U, 25U, 30U};
inline constexpr std::size_t kMaxWorkspaceWords = 66048U;
inline constexpr std::uint32_t kRawProfile = UINT32_MAX;

inline std::uint32_t profile_id(unsigned p, unsigned c, unsigned s) {
    for (std::size_t i = 0U; i < kProfiles.size(); ++i) {
        const auto& option = kProfiles[i];
        if (option.precision == p && option.context_bits == c && option.segment_shift == s)
            return static_cast<std::uint32_t>(i);
    }
    atom::refuse("context profile held");
}

inline Bytes retag_independent(Bytes wire) {
    if (wire.size() < atom::kFixed || !std::equal(atom::kMagic.begin(), atom::kMagic.end(), wire.begin()) ||
        atom::get(wire, 12U, 4U) != 0U || atom::get(wire, 28U, 4U) != 0U || atom::get(wire, 48U, 4U) != 0U)
        atom::refuse("context prior independent shape");
    std::copy(kMagic.begin(), kMagic.end(), wire.begin());
    return wire;
}

inline Bytes encode(const Pair& pair, unsigned effort) {
    if (effort > 9U || pair[0].size() > atom::kMax || pair[1].size() > atom::kMax)
        atom::refuse("context input extent");
    // Explicit level zero is exactly the previous actual independent row
    // baseline, with only this private distinct format marker.
    if (effort == 0U)
        return retag_independent(atom::candidate(pair, {}));
    std::array<Bytes, 2U> body = pair;
    std::array<std::uint32_t, 2U> modes{};
    const auto cutoff = kCutoffs[effort - 1U];
    for (std::size_t i = 0U; i < body.size(); ++i) {
        if (body[i].empty())
            continue;
        auto encoded = entropy::encode_best(body[i], std::span(kProfiles).first(cutoff), body[i].size());
        if (encoded) {
            body[i] = std::move(encoded->payload);
            modes[i] = 1U;
        }
    }
    const auto full = atom::kFixed + body[0].size() + body[1].size();
    Bytes out(kMagic.begin(), kMagic.end());
    atom::put(out, static_cast<std::uint32_t>(full), 4U);
    atom::put(out, 0U, 4U);
    atom::put(out, 0U, 4U);
    atom::put(out, 0U, 4U);
    for (std::size_t i = 0U; i < 2U; ++i) {
        atom::put(out, static_cast<std::uint32_t>(pair[i].size()), 4U);
        atom::put(out, 0U, 4U);
        atom::put(out, static_cast<std::uint32_t>(body[i].size()), 4U);
        atom::put(out, modes[i], 4U);
        atom::put(out, atom::crc(pair[i]), 4U);
    }
    for (const auto& row : body)
        atom::append(out, row);
    const auto checksum = atom::crc(std::span(out).subspan(atom::kHeader));
    for (unsigned i = 0U; i < 4U; ++i)
        out[16U + i] = static_cast<std::byte>((checksum >> (8U * i)) & 255U);
    if (out.size() != full || full > atom::kFixed + pair[0].size() + pair[1].size())
        atom::refuse("context complete extent");
    return out;
}

struct Row {
    std::uint32_t decoded{}, mode{}, checksum{};
    std::span<const std::byte> stored;
};
inline std::array<Row, 2U> inspect(std::span<const std::byte> wire) {
    if (wire.size() < atom::kFixed || wire.size() > atom::kFixed + 2U * atom::kMax ||
        !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || atom::get(wire, 8U, 4U) != wire.size() ||
        atom::get(wire, 12U, 4U) != 0U || atom::get(wire, 20U, 4U) != 0U ||
        atom::get(wire, 16U, 4U) != atom::crc(wire.subspan(atom::kHeader)))
        atom::refuse("context frame");
    std::array<Row, 2U> rows{};
    auto cursor = atom::kFixed;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto at = atom::kHeader + i * atom::kRow;
        const auto decoded = atom::get(wire, at, 4U), count = atom::get(wire, at + 4U, 4U),
                   size = atom::get(wire, at + 8U, 4U), mode = atom::get(wire, at + 12U, 4U),
                   checksum = atom::get(wire, at + 16U, 4U);
        if (decoded > atom::kMax || count != 0U || cursor > wire.size() || size > wire.size() - cursor ||
            (mode == 0U ? size != decoded : (mode != 1U || decoded == 0U || size >= decoded)))
            atom::refuse("context row extent");
        rows[i] = {decoded, mode, checksum, wire.subspan(cursor, size)};
        cursor += size;
    }
    if (cursor != wire.size())
        atom::refuse("context row coverage");
    return rows;
}
inline std::uint32_t checked_profile(const flitzzip::GpuRansBlockView& view) {
    const auto id = profile_id(static_cast<unsigned>(view.precision()), static_cast<unsigned>(view.context_bits()),
                               static_cast<unsigned>(view.segment_shift()));
    if (view.model_workspace_words() > kMaxWorkspaceWords)
        atom::refuse("context workspace extent");
    return id;
}
inline std::array<std::uint32_t, 2U> profiles(std::span<const std::byte> wire) {
    const auto rows = inspect(wire);
    std::array<std::uint32_t, 2U> result{kRawProfile, kRawProfile};
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        if (rows[i].mode == 1U) {
            const flitzzip::GpuRansBlockView view(rows[i].stored, rows[i].decoded);
            result[i] = checked_profile(view);
        }
    }
    return result;
}
inline Pair decode(std::span<const std::byte> wire) {
    const auto rows = inspect(wire);
    Pair result;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& row = rows[i];
        if (row.mode == 0U)
            result[i].assign(row.stored.begin(), row.stored.end());
        else {
            const flitzzip::GpuRansBlockView view(row.stored, row.decoded);
            (void)checked_profile(view);
            std::vector<std::uint32_t> workspace(view.model_workspace_words());
            result[i].resize(row.decoded);
            view.decode(result[i], workspace);
        }
        if (result[i].size() != row.decoded || atom::crc(result[i]) != row.checksum)
            atom::refuse("context restored bytes");
    }
    return result;
}
}  // namespace flitzzip::research::direct_context

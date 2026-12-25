#pragma once
#include "direct_context_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

// Original bounded per-window lexical substitution reference. The table is
// immutable and encoded with the window, not a trained or external dictionary.
// Private wire only; no native archive method, product default or device path.
namespace flitzzip::research::lexical {
namespace atom = flitzzip::research::direct_atom;
namespace context = flitzzip::research::direct_context;
namespace entropy = flitzzip::research::rans_reference;
using atom::Bytes;
inline constexpr std::size_t kMax = atom::kMax;
inline constexpr std::size_t kMaxWords = 128U;
inline constexpr std::size_t kMaxWord = 64U;
inline constexpr std::size_t kMaxExpanded = 1U + 2U * kMax + (2U + kMaxWord) * kMaxWords;
inline constexpr std::size_t kFixed = 36U;
inline constexpr std::array<std::size_t, 6U> kLimits{4U, 8U, 16U, 32U, 64U, 128U};
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'L'}, std::byte{'E'},
                                                  std::byte{'X'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
struct Transform {
    std::uint32_t count{};
    Bytes body;
};

inline bool word_byte(std::byte value) noexcept {
    const auto c = std::to_integer<unsigned>(value);
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

namespace detail {
template <class Visit> inline void words(std::span<const std::byte> source, Visit visit) {
    if (source.empty())
        return;
    const auto* text = reinterpret_cast<const char*>(source.data());
    for (std::size_t cursor = 0; cursor < source.size();) {
        if (!word_byte(source[cursor])) {
            ++cursor;
            continue;
        }
        const auto start = cursor;
        do {
            ++cursor;
        } while (cursor < source.size() && word_byte(source[cursor]));
        const auto count = cursor - start;
        if (count >= 4U && count <= kMaxWord)
            visit(start, std::string_view{text + start, count});
    }
}
struct Ranked {
    std::string_view word;
    std::size_t gain;
};
inline void append_literal(Bytes& body, std::span<const std::byte> source, const std::array<bool, 256U>& reserved,
                           std::byte escape) {
    for (auto value : source) {
        if (reserved[std::to_integer<unsigned>(value)])
            body.push_back(escape);
        body.push_back(value);
    }
}
inline std::uint32_t frame_crc(std::span<const std::byte> wire) {
    if (wire.size() < kFixed || wire.size() > kFixed + kMax)
        atom::refuse("lexical frame crc extent");
    Bytes copy(wire.begin(), wire.end());
    std::fill(copy.begin() + 32, copy.begin() + 36, std::byte{0});
    return atom::crc(copy);
}
inline void set_frame_crc(Bytes& wire) {
    const auto value = frame_crc(wire);
    for (unsigned i = 0; i < 4U; ++i)
        wire[32U + i] = static_cast<std::byte>((value >> (i * 8U)) & 255U);
}
inline Bytes wire(std::span<const std::byte> source, std::uint32_t mode, std::uint32_t count, std::size_t logical,
                  std::span<const std::byte> payload) {
    if (source.size() > kMax || logical > kMax || payload.size() > source.size())
        atom::refuse("lexical serialize extent");
    Bytes result(kMagic.begin(), kMagic.end());
    atom::put(result, static_cast<std::uint32_t>(kFixed + payload.size()), 4U);
    atom::put(result, static_cast<std::uint32_t>(source.size()), 4U);
    atom::put(result, static_cast<std::uint32_t>(logical), 4U);
    atom::put(result, mode, 4U);
    atom::put(result, count, 4U);
    atom::put(result, atom::crc(source), 4U);
    atom::put(result, 0U, 4U);
    atom::append(result, payload);
    set_frame_crc(result);
    return result;
}
inline void keep(Bytes& best, Bytes candidate) {
    if (candidate.size() < best.size())
        best = std::move(candidate);
}
}  // namespace detail

inline std::optional<Transform> transform(std::span<const std::byte> source, std::size_t limit) {
    if (source.size() > kMax || limit == 0U || limit > kMaxWords)
        atom::refuse("lexical transform admission");
    std::map<std::string_view, std::size_t> counts;
    detail::words(source, [&](std::size_t, std::string_view word) { ++counts[word]; });
    std::vector<detail::Ranked> ranked;
    ranked.reserve(counts.size());
    for (const auto& [word, count] : counts) {
        const auto gross = count * (word.size() - 1U), overhead = word.size() + 2U;
        if (count > 1U && gross > overhead)
            ranked.push_back({word, gross - overhead});
    }
    std::sort(ranked.begin(), ranked.end(),
              [](const auto& a, const auto& b) { return a.gain != b.gain ? a.gain > b.gain : a.word < b.word; });
    if (ranked.size() > limit)
        ranked.resize(limit);
    if (ranked.empty())
        return std::nullopt;

    std::array<std::size_t, 256U> frequency{};
    for (auto value : source)
        ++frequency[std::to_integer<unsigned>(value)];
    std::array<unsigned, 256U> codes{};
    std::iota(codes.begin(), codes.end(), 0U);
    std::sort(codes.begin(), codes.end(), [&](unsigned a, unsigned b) {
        return frequency[a] != frequency[b] ? frequency[a] < frequency[b] : a < b;
    });
    const auto escape = static_cast<std::byte>(codes[0]);
    std::array<bool, 256U> reserved{};
    std::array<std::string_view, 256U> table{};
    reserved[codes[0]] = true;
    std::map<std::string_view, std::byte> lookup;
    for (std::size_t i = 0; i < ranked.size(); ++i) {
        const auto code = codes[i + 1U];
        reserved[code] = true;
        table[code] = ranked[i].word;
        lookup.emplace(ranked[i].word, static_cast<std::byte>(code));
    }
    Transform result{static_cast<std::uint32_t>(ranked.size()), {escape}};
    result.body.reserve(std::min(kMaxExpanded, source.size() + 1U + ranked.size() * (2U + kMaxWord)));
    for (unsigned code = 0; code < table.size(); ++code) {
        const auto word = table[code];
        if (word.empty())
            continue;
        result.body.push_back(static_cast<std::byte>(code));
        result.body.push_back(static_cast<std::byte>(word.size()));
        atom::append(result.body, std::as_bytes(std::span{word.data(), word.size()}));
    }
    std::size_t cursor = 0;
    detail::words(source, [&](std::size_t start, std::string_view word) {
        const auto found = lookup.find(word);
        if (found == lookup.end())
            return;
        detail::append_literal(result.body, source.subspan(cursor, start - cursor), reserved, escape);
        result.body.push_back(found->second);
        cursor = start + word.size();
    });
    detail::append_literal(result.body, source.subspan(cursor), reserved, escape);
    if (result.body.size() > kMaxExpanded)
        atom::refuse("lexical physical transform extent");
    if (result.body.size() > kMax)
        return std::nullopt;
    return result;
}

inline Bytes restore(std::span<const std::byte> body, std::uint32_t count, std::size_t logical) {
    if (body.empty() || body.size() > kMax || count == 0U || count > kMaxWords || logical > kMax)
        atom::refuse("lexical dictionary admission");
    const auto escape = std::to_integer<unsigned>(body[0]);
    std::array<std::span<const std::byte>, 256U> table{};
    std::set<std::string_view> seen;
    std::size_t cursor = 1U;
    int prior = -1;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (cursor > body.size() || body.size() - cursor < 2U)
            atom::refuse("lexical truncated dictionary");
        const auto code = std::to_integer<unsigned>(body[cursor]);
        const auto extent = std::to_integer<std::size_t>(body[cursor + 1U]);
        cursor += 2U;
        if (static_cast<int>(code) <= prior || code == escape || extent < 4U || extent > kMaxWord ||
            extent > body.size() - cursor)
            atom::refuse("lexical dictionary entry");
        const auto word = body.subspan(cursor, extent);
        if (!std::all_of(word.begin(), word.end(), word_byte) ||
            !seen.emplace(reinterpret_cast<const char*>(word.data()), word.size()).second)
            atom::refuse("lexical duplicate or nonword");
        table[code] = word;
        cursor += extent;
        prior = static_cast<int>(code);
    }
    Bytes result;
    result.reserve(logical);
    while (cursor < body.size()) {
        const auto value = body[cursor++];
        const auto code = std::to_integer<unsigned>(value);
        if (code == escape) {
            if (cursor == body.size())
                atom::refuse("lexical trailing escape");
            const auto raw = body[cursor++];
            const auto raw_code = std::to_integer<unsigned>(raw);
            if ((raw_code != escape && table[raw_code].empty()) || result.size() == logical)
                atom::refuse("lexical noncanonical escape");
            result.push_back(raw);
        } else if (table[code].empty()) {
            if (result.size() == logical)
                atom::refuse("lexical literal extent");
            result.push_back(value);
        } else {
            if (table[code].size() > logical - result.size())
                atom::refuse("lexical word extent");
            atom::append(result, table[code]);
        }
    }
    if (result.size() != logical)
        atom::refuse("lexical decoded size");
    return result;
}

struct Selection {
    Bytes baseline;
    Bytes chosen;
    std::size_t tried{};
};

inline Selection encode(std::span<const std::byte> source, unsigned effort) {
    if (source.size() > kMax || effort < 1U || effort > 9U)
        atom::refuse("lexical encode admission");
    auto baseline = detail::wire(source, 0U, 0U, source.size(), source);
    if (source.empty())
        return {baseline, baseline, 0U};
    const auto profiles = std::span(context::kProfiles).first(context::kCutoffs[effort - 1U]);
    if (auto row = entropy::encode_best(source, profiles, source.size()))
        detail::keep(baseline, detail::wire(source, 1U, 0U, source.size(), row->payload));
    auto best = baseline;
    const auto cutoff = std::min(static_cast<std::size_t>(effort), kLimits.size());
    for (std::size_t i = 0; i < cutoff; ++i) {
        const auto candidate = transform(source, kLimits[i]);
        if (!candidate)
            continue;
        const auto logical = candidate->body.size();
        if (logical < source.size())
            detail::keep(best, detail::wire(source, 2U, candidate->count, logical, candidate->body));
        if (auto row = entropy::encode_best(candidate->body, profiles, std::min(logical, source.size())))
            detail::keep(best, detail::wire(source, 3U, candidate->count, logical, row->payload));
    }
    return {std::move(baseline), std::move(best), cutoff};
}

inline Bytes decode(std::span<const std::byte> wire) {
    if (wire.size() < kFixed || wire.size() > kFixed + kMax ||
        !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || atom::get(wire, 8U, 4U) != wire.size() ||
        atom::get(wire, 32U, 4U) != detail::frame_crc(wire))
        atom::refuse("lexical frame integrity");
    const auto logical = atom::get(wire, 12U, 4U), body_size = atom::get(wire, 16U, 4U),
               mode = atom::get(wire, 20U, 4U), count = atom::get(wire, 24U, 4U);
    const auto payload = wire.subspan(kFixed);
    if (logical > kMax || body_size > kMax || payload.size() > logical || mode > 3U ||
        (mode < 2U ? count != 0U || body_size != logical
                   : count == 0U || count > kMaxWords || body_size == 0U || payload.size() >= logical))
        atom::refuse("lexical frame fields");
    Bytes body;
    if ((mode & 1U) == 0U) {
        if (payload.size() != body_size)
            atom::refuse("lexical raw body");
        body.assign(payload.begin(), payload.end());
    } else {
        if (payload.empty() || payload.size() >= body_size)
            atom::refuse("lexical entropy body");
        const flitzzip::GpuRansBlockView view(payload, body_size);
        (void)context::checked_profile(view);
        std::vector<std::uint32_t> workspace(view.model_workspace_words());
        body.resize(body_size);
        view.decode(body, workspace);
    }
    auto result = mode < 2U ? std::move(body) : restore(body, count, logical);
    if (result.size() != logical || atom::crc(result) != atom::get(wire, 28U, 4U))
        atom::refuse("lexical content integrity");
    return result;
}
}  // namespace flitzzip::research::lexical

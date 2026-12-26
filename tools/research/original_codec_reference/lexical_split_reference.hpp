#pragma once

// Original private per-window lexical table/stream separation. Keep the
// existing transform, token grammar and complete old incumbent unchanged.
// No production archive method, device implementation or external dictionary.
#include "lexical_substitution_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::lexical_split {
namespace lex = flitzzip::research::lexical;
namespace atom = flitzzip::research::direct_atom;
namespace context = flitzzip::research::direct_context;
namespace entropy = flitzzip::research::rans_reference;
using atom::Bytes;
inline constexpr std::size_t kMax = lex::kMax;
inline constexpr std::size_t kMaxDictionary = 1U + lex::kMaxWords * (3U + lex::kMaxWord);
inline constexpr std::size_t kMaxBody = kMax + lex::kMaxWords;
inline constexpr std::size_t kHeader = 52U;
inline constexpr std::array<unsigned, 4U> kRestarts{0U, 4U, 8U, 16U};
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'L'}, std::byte{'S'},
                                                  std::byte{'P'}, std::byte{'L'}, std::byte{'0'}, std::byte{'1'}};

struct Entry {
    unsigned code{};
    Bytes word;
    friend bool operator==(const Entry&, const Entry&) = default;
};
struct Parts {
    std::byte escape{};
    std::vector<Entry> entries;
    // Borrows the caller's live immutable original transform body.
    std::span<const std::byte> tokens;
};
struct Row {
    Bytes body;
    bool coded{};
};

inline void need(bool condition, const char* message) {
    if (!condition) {
        throw std::invalid_argument(message);
    }
}
inline unsigned value(std::byte b) noexcept {
    return std::to_integer<unsigned>(b);
}
inline std::byte oct(unsigned b) noexcept {
    return static_cast<std::byte>(b & 255U);
}
inline bool restart_ok(unsigned restart) noexcept {
    return std::find(kRestarts.begin(), kRestarts.end(), restart) != kRestarts.end();
}
inline bool word_less(const Bytes& a, const Bytes& b) noexcept {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
}
inline std::size_t common_prefix(const Bytes& a, const Bytes& b) noexcept {
    std::size_t n = 0;
    while (n < a.size() && n < b.size() && a[n] == b[n]) {
        ++n;
    }
    return n;
}
inline void check_word(const Bytes& word) {
    need(word.size() >= 4U && word.size() <= lex::kMaxWord && std::all_of(word.begin(), word.end(), lex::word_byte),
         "lex split word extent");
}

// Parse only the closed original table; the remainder is the identical old
// token stream. This never introduces a second interpretation of token codes.
inline Parts split(std::span<const std::byte> body, std::size_t count) {
    need(!body.empty() && body.size() <= kMax && count != 0U && count <= lex::kMaxWords, "lex split original extent");
    Parts result{body[0], {}, {}};
    result.entries.reserve(count);
    std::size_t cursor = 1U;
    int prior = -1;
    for (std::size_t i = 0; i < count; ++i) {
        need(cursor <= body.size() && body.size() - cursor >= 2U, "lex split table header");
        const auto code = value(body[cursor++]);
        const auto n = static_cast<std::size_t>(value(body[cursor++]));
        need(static_cast<int>(code) > prior && code != value(result.escape) && n >= 4U && n <= lex::kMaxWord &&
                 n <= body.size() - cursor,
             "lex split table entry");
        const auto bytes = body.subspan(cursor, n);
        Entry entry{code, Bytes(bytes.begin(), bytes.end())};
        check_word(entry.word);
        need(std::none_of(result.entries.begin(), result.entries.end(),
                          [&](const Entry& before) { return before.word == entry.word; }),
             "lex split duplicate word");
        result.entries.push_back(std::move(entry));
        cursor += n;
        prior = static_cast<int>(code);
    }
    result.tokens = body.subspan(cursor);
    return result;
}

inline Bytes old_dictionary(std::byte escape, std::vector<Entry> entries) {
    need(!entries.empty() && entries.size() <= lex::kMaxWords, "lex split dictionary count");
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.code < b.code; });
    Bytes body{escape};
    std::array<bool, 256U> seen{};
    seen[value(escape)] = true;
    std::vector<Bytes> words;
    words.reserve(entries.size());
    for (const auto& entry : entries) {
        check_word(entry.word);
        need(entry.code < seen.size() && !seen[entry.code], "lex split duplicate code");
        seen[entry.code] = true;
        need(std::find(words.begin(), words.end(), entry.word) == words.end(), "lex split duplicate word");
        words.push_back(entry.word);
        body.push_back(oct(entry.code));
        body.push_back(oct(static_cast<unsigned>(entry.word.size())));
        atom::append(body, entry.word);
    }
    need(body.size() <= kMaxDictionary, "lex split dictionary bound");
    return body;
}

// Restart interval zero represents the original dictionary bytes. Otherwise
// lexical order is explicit and each restart begins with a complete word.
inline Bytes dictionary(const Parts& parts, unsigned restart) {
    need(restart_ok(restart), "lex split restart");
    const auto canonical = old_dictionary(parts.escape, parts.entries);
    if (restart == 0U) {
        return canonical;
    }
    auto entries = parts.entries;
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return word_less(a.word, b.word); });
    Bytes body{parts.escape};
    Bytes prior;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        const auto prefix = i % restart == 0U ? 0U : common_prefix(prior, entry.word);
        need(prefix < entry.word.size(), "lex split front prefix");
        const auto suffix = entry.word.size() - prefix;
        body.push_back(oct(entry.code));
        body.push_back(oct(static_cast<unsigned>(prefix)));
        body.push_back(oct(static_cast<unsigned>(suffix)));
        atom::append(body, std::span(entry.word).subspan(prefix));
        prior = entry.word;
    }
    need(body.size() <= kMaxDictionary, "lex split front dictionary bound");
    return body;
}

inline Bytes restore_dictionary(std::span<const std::byte> body, std::size_t count, unsigned restart) {
    need(restart_ok(restart) && !body.empty() && body.size() <= kMaxDictionary && count != 0U &&
             count <= lex::kMaxWords,
         "lex split dictionary admission");
    if (restart == 0U) {
        const auto p = split(body, count);
        need(p.tokens.empty(), "lex split raw dictionary trailing");
        return old_dictionary(p.escape, p.entries);
    }
    const auto escape = body[0];
    std::array<bool, 256U> seen{};
    seen[value(escape)] = true;
    std::vector<Entry> entries;
    entries.reserve(count);
    Bytes prior;
    std::size_t cursor = 1U;
    for (std::size_t i = 0; i < count; ++i) {
        need(cursor <= body.size() && body.size() - cursor >= 3U, "lex split front header");
        const auto code = value(body[cursor++]);
        const auto prefix = static_cast<std::size_t>(value(body[cursor++]));
        const auto suffix = static_cast<std::size_t>(value(body[cursor++]));
        need(!seen[code] && prefix <= prior.size() && suffix != 0U && suffix <= body.size() - cursor &&
                 prefix <= lex::kMaxWord && suffix <= lex::kMaxWord - prefix && (i % restart != 0U || prefix == 0U),
             "lex split front entry");
        seen[code] = true;
        Bytes word(prior.begin(), prior.begin() + static_cast<std::ptrdiff_t>(prefix));
        atom::append(word, body.subspan(cursor, suffix));
        check_word(word);
        need(i == 0U || word_less(prior, word), "lex split lexical order");
        if (i % restart != 0U) {
            need(prefix == common_prefix(prior, word), "lex split noncanonical prefix");
        }
        entries.push_back({code, word});
        prior = std::move(word);
        cursor += suffix;
    }
    need(cursor == body.size(), "lex split front trailing");
    return old_dictionary(escape, std::move(entries));
}

inline Row encode_row(std::span<const std::byte> source, unsigned effort) {
    need(!source.empty() && source.size() <= kMax && effort >= 1U && effort <= 9U, "lex split row admission");
    const auto profiles = std::span(context::kProfiles).first(context::kCutoffs[effort - 1U]);
    auto candidate = entropy::encode_best(source, profiles, source.size());
    if (candidate) {
        return {std::move(candidate->payload), true};
    }
    return {Bytes(source.begin(), source.end()), false};
}
inline Bytes restore_row(std::span<const std::byte> body, std::size_t logical, bool coded) {
    need(logical != 0U && logical <= kMax && !body.empty(), "lex split row extent");
    if (!coded) {
        need(body.size() == logical, "lex split raw row extent");
        return Bytes(body.begin(), body.end());
    }
    need(body.size() < logical, "lex split coded row extent");
    const GpuRansBlockView view(body, static_cast<std::uint32_t>(logical));
    (void)context::checked_profile(view);
    Bytes output(logical);
    std::vector<std::uint32_t> workspace(view.model_workspace_words());
    view.decode(output, workspace);
    return output;
}

inline std::uint32_t frame_crc(std::span<const std::byte> wire) {
    need(wire.size() >= kHeader && wire.size() <= kHeader + kMaxBody, "lex split frame crc extent");
    // Same CRC32C convention as atom::crc. The checksum field contributes
    // four zero bytes without constructing and modifying a second frame.
    std::uint32_t state = 0xffffffffU;
    for (std::size_t i = 0; i < wire.size(); ++i) {
        state ^= i >= 48U && i < 52U ? 0U : value(wire[i]);
        for (unsigned bit = 0; bit < 8U; ++bit) {
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0x82f63b78U : 0U);
        }
    }
    return ~state;
}
inline Bytes frame(std::span<const std::byte> source, std::size_t count, unsigned restart, std::size_t dlogical,
                   std::size_t tlogical, const Row& d, const Row& t) {
    need(!source.empty() && source.size() <= kMax && count != 0U && count <= lex::kMaxWords && restart_ok(restart) &&
             dlogical != 0U && dlogical <= kMaxDictionary && tlogical != 0U && tlogical <= kMax &&
             tlogical <= kMaxBody - dlogical && !d.body.empty() && !t.body.empty() &&
             (d.coded ? d.body.size() < dlogical : d.body.size() == dlogical) &&
             (t.coded ? t.body.size() < tlogical : t.body.size() == tlogical),
         "lex split serialize extent");
    const auto full = kHeader + d.body.size() + t.body.size();
    Bytes result(kMagic.begin(), kMagic.end());
    for (const auto v : {full, source.size(), count, static_cast<std::size_t>(restart), dlogical, d.body.size(),
                         tlogical, t.body.size(), static_cast<std::size_t>((d.coded ? 1U : 0U) + (t.coded ? 2U : 0U)),
                         static_cast<std::size_t>(atom::crc(source)), std::size_t{0U}}) {
        atom::put(result, static_cast<std::uint32_t>(v), 4U);
    }
    atom::append(result, d.body);
    atom::append(result, t.body);
    need(result.size() == full, "lex split serialized coverage");
    const auto check = frame_crc(result);
    for (unsigned j = 0; j < 4U; ++j) {
        result[48U + j] = oct(check >> (8U * j));
    }
    return result;
}

inline Bytes decode(std::span<const std::byte> wire) {
    if (wire.size() >= lex::kMagic.size() && std::equal(lex::kMagic.begin(), lex::kMagic.end(), wire.begin())) {
        return lex::decode(wire);
    }
    need(wire.size() >= kHeader && wire.size() <= kHeader + kMaxBody &&
             std::equal(kMagic.begin(), kMagic.end(), wire.begin()) && atom::get(wire, 8U, 4U) == wire.size() &&
             atom::get(wire, 48U, 4U) == frame_crc(wire),
         "lex split frame integrity");
    const auto logical = static_cast<std::size_t>(atom::get(wire, 12U, 4U));
    const auto count = static_cast<std::size_t>(atom::get(wire, 16U, 4U));
    const auto restart = atom::get(wire, 20U, 4U);
    const auto dlogical = static_cast<std::size_t>(atom::get(wire, 24U, 4U));
    const auto dsize = static_cast<std::size_t>(atom::get(wire, 28U, 4U));
    const auto tlogical = static_cast<std::size_t>(atom::get(wire, 32U, 4U));
    const auto tsize = static_cast<std::size_t>(atom::get(wire, 36U, 4U));
    const auto flags = atom::get(wire, 40U, 4U);
    need(logical != 0U && logical <= kMax && count != 0U && count <= lex::kMaxWords && restart_ok(restart) &&
             dlogical != 0U && dlogical <= kMaxDictionary && tlogical != 0U && tlogical <= kMax &&
             tlogical <= kMaxBody - dlogical && dsize <= wire.size() - kHeader &&
             tsize == wire.size() - kHeader - dsize && flags <= 3U,
         "lex split decode extent");
    const auto dr = restore_row(wire.subspan(kHeader, dsize), dlogical, (flags & 1U) != 0U);
    const auto tr = restore_row(wire.subspan(kHeader + dsize, tsize), tlogical, (flags & 2U) != 0U);
    auto old = restore_dictionary(dr, count, restart);
    need(old.size() <= kMax && tr.size() <= kMax - old.size(), "lex split reconstructed body extent");
    atom::append(old, tr);
    const auto result = lex::restore(old, static_cast<std::uint32_t>(count), logical);
    need(atom::crc(result) == atom::get(wire, 44U, 4U), "lex split decoded consistency");
    return result;
}

struct Selection {
    Bytes baseline;
    Bytes chosen;
    std::size_t complete_offers{}, updates{};
};
inline Selection encode(std::span<const std::byte> source, unsigned effort) {
    need(source.size() <= kMax && effort >= 1U && effort <= 9U, "lex split search admission");
    Selection result;
    result.baseline = lex::encode(source, effort).chosen;
    result.chosen = result.baseline;
    if (source.empty()) {
        return result;
    }
    const auto cutoff = std::min(static_cast<std::size_t>(effort), lex::kLimits.size());
    for (std::size_t i = 0; i < cutoff; ++i) {
        const auto transformed = lex::transform(source, lex::kLimits[i]);
        if (!transformed) {
            continue;
        }
        const auto parts = split(transformed->body, transformed->count);
        need(!parts.tokens.empty(), "lex split empty token stream");
        const auto token = encode_row(parts.tokens, effort);
        for (auto restart : kRestarts) {
            const auto dict = dictionary(parts, restart);
            const auto encoded = encode_row(dict, effort);
            auto wire = frame(source, transformed->count, restart, dict.size(), parts.tokens.size(), encoded, token);
            ++result.complete_offers;
            if (wire.size() < result.chosen.size()) {
                result.chosen = std::move(wire);
                ++result.updates;
            }
        }
    }
    return result;
}
}  // namespace flitzzip::research::lexical_split

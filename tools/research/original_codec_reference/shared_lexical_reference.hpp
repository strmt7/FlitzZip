#pragma once

// Original bounded private shared lexical bank; no product wire or device path.
#include "lexical_split_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace flitzzip::research::shared_lexical {
namespace split = flitzzip::research::lexical_split;
namespace lex = flitzzip::research::lexical;
namespace atom = flitzzip::research::direct_atom;
using split::Bytes;
using View = std::span<const std::byte>;
using Group = std::span<const Bytes>;
inline constexpr std::size_t kMaxRows = 12U;
inline constexpr std::size_t kMaxRow = 4096U;
inline constexpr std::size_t kHeader = 40U;
inline constexpr std::size_t kDirectory = 20U;
inline constexpr std::size_t kMaxWire =
    kHeader + split::kMaxDictionary + kMaxRows * (kDirectory + kMaxRow + lex::kFixed);
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'S'}, std::byte{'L'},
                                                  std::byte{'B'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
inline void need(bool value, const char* message) {
    split::need(value, message);
}
inline void check_group(Group input) {
    need(!input.empty() && input.size() <= kMaxRows, "shared lexical group rows");
    for (const auto& row : input) {
        need(!row.empty() && row.size() <= kMaxRow, "shared lexical row extent");
    }
}
enum class Mode : std::uint32_t { old = 0U, raw_tokens = 1U, coded_tokens = 2U };
struct Bank {
    std::byte escape{};
    std::vector<split::Entry> entries;
};
struct Row {
    Bytes body;
    std::size_t token_logical{};
    Mode mode{Mode::old};
};
inline std::optional<Bank> build_bank(Group input, std::size_t limit) {
    check_group(input);
    need(limit != 0U && limit <= lex::kMaxWords, "shared lexical bank slots");
    // All borrowed words point into the caller's live immutable group until
    // selected entries are copied. At most kMaxRows*kMaxRow source bytes.
    std::map<std::string_view, std::size_t> counts;
    std::array<std::size_t, 256U> frequency{};
    for (const auto& body : input) {
        lex::detail::words(body, [&](std::size_t, std::string_view word) { ++counts[word]; });
        for (auto value : body) {
            ++frequency[split::value(value)];
        }
    }
    struct Rank {
        std::string_view word;
        std::size_t saving{};
    };
    std::vector<Rank> ranks;
    ranks.reserve(counts.size());
    for (const auto& [word, count] : counts) {
        const auto gross = count * (word.size() - 1U);
        const auto charge = word.size() + 2U;
        if (count > 1U && gross > charge) {
            ranks.push_back({word, gross - charge});
        }
    }
    std::sort(ranks.begin(), ranks.end(), [](const Rank& a, const Rank& b) {
        return a.saving != b.saving ? a.saving > b.saving : a.word < b.word;
    });
    if (ranks.size() > limit) {
        ranks.resize(limit);
    }
    if (ranks.empty()) {
        return std::nullopt;
    }
    std::array<unsigned, 256U> codes{};
    std::iota(codes.begin(), codes.end(), 0U);
    std::sort(codes.begin(), codes.end(), [&](unsigned a, unsigned b) {
        return frequency[a] != frequency[b] ? frequency[a] < frequency[b] : a < b;
    });
    Bank result{split::oct(codes[0]), {}};
    result.entries.reserve(ranks.size());
    for (std::size_t i = 0; i < ranks.size(); ++i) {
        const auto word = std::as_bytes(std::span{ranks[i].word.data(), ranks[i].word.size()});
        result.entries.push_back({codes[i + 1U], Bytes(word.begin(), word.end())});
    }
    // Existing original validator establishes canonical unique code and word
    // extent. This bank does not own any source spans after construction.
    (void)split::old_dictionary(result.escape, result.entries);
    return result;
}
inline Bytes tokens(View source, const Bank& bank) {
    need(!source.empty() && source.size() <= kMaxRow, "shared lexical token source");
    (void)split::old_dictionary(bank.escape, bank.entries);
    std::array<bool, 256U> reserved{};
    reserved[split::value(bank.escape)] = true;
    std::map<std::string_view, std::byte> lookup;
    for (const auto& entry : bank.entries) {
        reserved[entry.code] = true;
        lookup.emplace(std::string_view{reinterpret_cast<const char*>(entry.word.data()), entry.word.size()},
                       split::oct(entry.code));
    }
    Bytes result;
    result.reserve(source.size());
    std::size_t cursor = 0;
    lex::detail::words(source, [&](std::size_t start, std::string_view word) {
        const auto found = lookup.find(word);
        if (found != lookup.end()) {
            lex::detail::append_literal(result, source.subspan(cursor, start - cursor), reserved, bank.escape);
            result.push_back(found->second);
            cursor = start + word.size();
        }
    });
    lex::detail::append_literal(result, source.subspan(cursor), reserved, bank.escape);
    need(!result.empty() && result.size() <= 2U * source.size(), "shared lexical token extent");
    return result;
}
inline std::uint32_t checksum(View wire) {
    need(wire.size() >= kHeader && wire.size() <= kMaxWire, "shared lexical checksum extent");
    std::uint32_t state = 0xffffffffU;
    for (std::size_t i = 0; i < wire.size(); ++i) {
        state ^= i >= 36U && i < 40U ? 0U : split::value(wire[i]);
        for (unsigned bit = 0; bit < 8U; ++bit) {
            state = (state >> 1U) ^ ((state & 1U) ? 0x82f63b78U : 0U);
        }
    }
    return ~state;
}
inline void push32(Bytes& body, std::size_t value) {
    need(value <= kMaxWire, "shared lexical scalar extent");
    atom::put(body, static_cast<std::uint32_t>(value), 4U);
}
inline void put_crc(Bytes& body, std::uint32_t crc) {
    atom::put(body, crc, 4U);
}
inline Bytes wire(Group source, const Bank& bank, unsigned restart, const split::Row& dictionary,
                  std::size_t dictionary_logical, const std::vector<Row>& rows) {
    check_group(source);
    need(rows.size() == source.size() && split::restart_ok(restart) && !bank.entries.empty() &&
             bank.entries.size() <= lex::kMaxWords && dictionary_logical != 0U &&
             dictionary_logical <= split::kMaxDictionary && !dictionary.body.empty() &&
             (dictionary.coded ? dictionary.body.size() < dictionary_logical
                               : dictionary.body.size() == dictionary_logical),
         "shared lexical header admission");
    std::size_t full = kHeader + kDirectory * rows.size() + dictionary.body.size();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        need(!row.body.empty() && row.body.size() <= source[i].size() + lex::kFixed &&
                 ((row.mode == Mode::old && row.token_logical == 0U) ||
                  (row.mode == Mode::raw_tokens && row.token_logical == row.body.size() &&
                   row.token_logical <= 2U * source[i].size()) ||
                  (row.mode == Mode::coded_tokens && row.token_logical > row.body.size() &&
                   row.token_logical <= 2U * source[i].size())),
             "shared lexical row serialization");
        full += row.body.size();
    }
    need(full <= kMaxWire, "shared lexical group serialized bound");
    Bytes result(kMagic.begin(), kMagic.end());
    for (auto value : {full, rows.size(), bank.entries.size(), static_cast<std::size_t>(restart), dictionary_logical,
                       dictionary.body.size(), static_cast<std::size_t>(dictionary.coded), std::size_t{0U}}) {
        push32(result, value);
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        push32(result, source[i].size());
        push32(result, row.body.size());
        push32(result, row.token_logical);
        push32(result, static_cast<std::size_t>(row.mode));
        put_crc(result, atom::crc(source[i]));
    }
    atom::append(result, dictionary.body);
    for (const auto& row : rows) {
        atom::append(result, row.body);
    }
    need(result.size() == full, "shared lexical full wire parity");
    const auto crc = checksum(result);
    for (unsigned i = 0; i < 4U; ++i) {
        result[36U + i] = split::oct(crc >> (8U * i));
    }
    return result;
}
struct Record {
    std::size_t logical{}, extent{}, tokens{};
    Mode mode{Mode::old};
    std::uint32_t crc{};
    std::size_t offset{};
};
struct Parsed {
    // Owned dictionary; record spans are offsets into caller-owned wire.
    Bytes dictionary;
    std::size_t count{};
    std::vector<Record> rows;
};
inline Parsed parse(View wire_bytes) {
    need(wire_bytes.size() >= kHeader && wire_bytes.size() <= kMaxWire &&
             std::equal(kMagic.begin(), kMagic.end(), wire_bytes.begin()) &&
             atom::get(wire_bytes, 8U, 4U) == wire_bytes.size() &&
             atom::get(wire_bytes, 36U, 4U) == checksum(wire_bytes),
         "shared lexical header integrity");
    const auto num = static_cast<std::size_t>(atom::get(wire_bytes, 12U, 4U));
    const auto count = static_cast<std::size_t>(atom::get(wire_bytes, 16U, 4U));
    const auto restart = atom::get(wire_bytes, 20U, 4U);
    const auto dlogical = static_cast<std::size_t>(atom::get(wire_bytes, 24U, 4U));
    const auto dsize = static_cast<std::size_t>(atom::get(wire_bytes, 28U, 4U));
    const auto flag = atom::get(wire_bytes, 32U, 4U);
    need(num != 0U && num <= kMaxRows && count != 0U && count <= lex::kMaxWords && split::restart_ok(restart) &&
             dlogical != 0U && dlogical <= split::kMaxDictionary && flag <= 1U &&
             num <= (wire_bytes.size() - kHeader) / kDirectory,
         "shared lexical directory admission");
    const auto dictionary_start = kHeader + num * kDirectory;
    need(dsize != 0U && dsize <= wire_bytes.size() - dictionary_start, "shared lexical dictionary extent");
    std::size_t position = dictionary_start + dsize;
    Parsed out{{}, count, {}};
    out.rows.reserve(num);
    for (std::size_t i = 0; i < num; ++i) {
        const auto entry = kHeader + i * kDirectory;
        Record row{};
        row.logical = atom::get(wire_bytes, entry, 4U);
        row.extent = atom::get(wire_bytes, entry + 4U, 4U);
        row.tokens = atom::get(wire_bytes, entry + 8U, 4U);
        const auto mode = atom::get(wire_bytes, entry + 12U, 4U);
        row.crc = atom::get(wire_bytes, entry + 16U, 4U);
        need(row.logical != 0U && row.logical <= kMaxRow && row.extent != 0U &&
                 row.extent <= row.logical + lex::kFixed && row.extent <= wire_bytes.size() - position && mode <= 2U &&
                 ((mode == 0U && row.tokens == 0U) ||
                  (mode == 1U && row.tokens == row.extent && row.tokens <= 2U * row.logical) ||
                  (mode == 2U && row.tokens > row.extent && row.tokens <= 2U * row.logical)),
             "shared lexical row directory");
        row.mode = static_cast<Mode>(mode);
        row.offset = position;
        position += row.extent;
        out.rows.push_back(row);
    }
    need(position == wire_bytes.size(), "shared lexical trailing");
    const auto dict = split::restore_row(wire_bytes.subspan(dictionary_start, dsize), dlogical, flag == 1U);
    out.dictionary = split::restore_dictionary(dict, count, restart);
    return out;
}
inline Bytes decode_row(View wire_bytes, std::size_t ordinal) {
    // Reparse exactly the supplied immutable frame; no caller-supplied offset,
    // foreign bank or stale Parsed binding can enter this interface.
    const auto parsed = parse(wire_bytes);
    need(ordinal < parsed.rows.size(), "shared lexical row ordinal");
    const auto& row = parsed.rows[ordinal];
    const auto body = wire_bytes.subspan(row.offset, row.extent);
    Bytes value;
    if (row.mode == Mode::old) {
        need(body.size() >= lex::kFixed && std::equal(lex::kMagic.begin(), lex::kMagic.end(), body.begin()) &&
                 atom::get(body, 8U, 4U) == body.size() && atom::get(body, 12U, 4U) == row.logical,
             "shared lexical old row binding");
        value = lex::decode(body);
    } else {
        const auto data = split::restore_row(body, row.tokens, row.mode == Mode::coded_tokens);
        auto expanded = parsed.dictionary;
        need(data.size() <= lex::kMax - expanded.size(), "shared lexical joined transform");
        atom::append(expanded, data);
        value = lex::restore(expanded, static_cast<std::uint32_t>(parsed.count), row.logical);
    }
    need(value.size() == row.logical && atom::crc(value) == row.crc, "shared lexical decoded row consistency");
    return value;
}
struct Selection {
    std::vector<Bytes> baseline;
    Bytes group;
    std::size_t baseline_bytes{}, offers{};
};
inline Selection encode(Group source) {
    check_group(source);
    Selection out{};
    for (const auto& row : source) {
        auto old = lex::encode(row, 9U).chosen;
        out.baseline_bytes += old.size();
        out.baseline.push_back(std::move(old));
    }
    for (const auto slots : lex::kLimits) {
        const auto bank = build_bank(source, slots);
        if (!bank) {
            continue;
        }
        const auto table_wire = split::old_dictionary(bank->escape, bank->entries);
        const auto parsed = split::split(table_wire, bank->entries.size());
        std::vector<Row> rows;
        rows.reserve(source.size());
        for (std::size_t i = 0; i < source.size(); ++i) {
            const auto body = tokens(source[i], *bank);
            auto encoded = split::encode_row(body, 9U);
            if (encoded.body.size() < out.baseline[i].size()) {
                rows.push_back(
                    {std::move(encoded.body), body.size(), encoded.coded ? Mode::coded_tokens : Mode::raw_tokens});
            } else {
                rows.push_back({out.baseline[i], 0U, Mode::old});
            }
        }
        for (const auto restart : split::kRestarts) {
            const auto dict = split::dictionary(parsed, restart);
            const auto encoded = split::encode_row(dict, 9U);
            auto candidate = wire(source, *bank, restart, encoded, dict.size(), rows);
            ++out.offers;
            const auto incumbent = out.group.empty() ? out.baseline_bytes : out.group.size();
            if (candidate.size() < incumbent) {
                out.group = std::move(candidate);
            }
        }
    }
    return out;
}
}  // namespace flitzzip::research::shared_lexical

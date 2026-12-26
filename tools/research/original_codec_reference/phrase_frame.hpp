#pragma once

// Original private complete group frame using arbitrary binary phrase bank.
// The older lexical group and per-row frames remain exact incumbents.
#include "primitives.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace flitzzip::research::shared_phrase_frame {
namespace p = flitzzip::research::shared_phrase;
namespace sl = flitzzip::research::shared_lexical;
namespace split = flitzzip::research::lexical_split;
namespace lex = flitzzip::research::lexical;
namespace atom = flitzzip::research::direct_atom;
using p::Bytes;
using p::Group;
using p::View;
using sl::Mode;
using sl::Record;
using sl::Row;

inline constexpr std::size_t kHeader = sl::kHeader;
inline constexpr std::size_t kDirectory = sl::kDirectory;
inline constexpr std::size_t kMaxWire =
    kHeader + p::kMaxDictionary + sl::kMaxRows * (kDirectory + sl::kMaxRow + lex::kFixed);
static_assert(kMaxWire <= sl::kMaxWire);
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'S'}, std::byte{'P'},
                                                  std::byte{'B'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};
inline constexpr std::array<unsigned, 4U> kMasks{1U, 2U, 4U, 7U};
inline void need(bool value, const char* message) {
    p::need(value, message);
}
inline std::uint32_t checksum(View wire) {
    need(wire.size() >= kHeader && wire.size() <= kMaxWire, "phrase frame checksum extent");
    // Same fixed zero-field CRC32C convention, not a cryptographic guarantee.
    return sl::checksum(wire);
}
inline Bytes wire(Group source, const p::Bank& bank, const split::Row& dictionary, std::size_t dictionary_logical,
                  const std::vector<Row>& rows) {
    sl::check_group(source);
    p::check_bank(bank);
    need(rows.size() == source.size() && dictionary_logical != 0U && dictionary_logical <= p::kMaxDictionary &&
             !dictionary.body.empty() &&
             (dictionary.coded ? dictionary.body.size() < dictionary_logical
                               : dictionary.body.size() == dictionary_logical),
         "phrase frame header");
    std::size_t full = kHeader + kDirectory * rows.size() + dictionary.body.size();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        need(!row.body.empty() && row.body.size() <= source[i].size() + lex::kFixed &&
                 ((row.mode == Mode::old && row.token_logical == 0U) ||
                  (row.mode == Mode::raw_tokens && row.token_logical == row.body.size() &&
                   row.token_logical <= 2U * source[i].size()) ||
                  (row.mode == Mode::coded_tokens && row.token_logical > row.body.size() &&
                   row.token_logical <= 2U * source[i].size())),
             "phrase frame row admission");
        full += row.body.size();
    }
    need(full <= kMaxWire, "phrase frame bound");
    Bytes out(kMagic.begin(), kMagic.end());
    // Offset20 is reserved zero. No build-time phrase mask enters decoder.
    for (auto v : {full, rows.size(), bank.entries.size(), std::size_t{0U}, dictionary_logical, dictionary.body.size(),
                   static_cast<std::size_t>(dictionary.coded), std::size_t{0U}}) {
        sl::push32(out, v);
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        sl::push32(out, source[i].size());
        sl::push32(out, row.body.size());
        sl::push32(out, row.token_logical);
        sl::push32(out, static_cast<std::size_t>(row.mode));
        sl::put_crc(out, atom::crc(source[i]));
    }
    atom::append(out, dictionary.body);
    for (const auto& row : rows) {
        atom::append(out, row.body);
    }
    need(out.size() == full, "phrase frame full body");
    const auto crc = checksum(out);
    for (unsigned i = 0U; i < 4U; ++i) {
        out[36U + i] = split::oct(crc >> (8U * i));
    }
    return out;
}
struct Parsed {
    p::Bank bank;
    std::vector<Record> rows;
};
inline Parsed parse(View encoded) {
    need(encoded.size() >= kHeader && encoded.size() <= kMaxWire &&
             std::equal(kMagic.begin(), kMagic.end(), encoded.begin()) &&
             atom::get(encoded, 8U, 4U) == encoded.size() && atom::get(encoded, 36U, 4U) == checksum(encoded),
         "phrase frame integrity");
    const auto num = static_cast<std::size_t>(atom::get(encoded, 12U, 4U));
    const auto count = static_cast<std::size_t>(atom::get(encoded, 16U, 4U));
    const auto dlogical = static_cast<std::size_t>(atom::get(encoded, 24U, 4U));
    const auto dsize = static_cast<std::size_t>(atom::get(encoded, 28U, 4U));
    const auto flag = atom::get(encoded, 32U, 4U);
    need(num != 0U && num <= sl::kMaxRows && count != 0U && count <= p::kMaxEntries &&
             atom::get(encoded, 20U, 4U) == 0U && dlogical != 0U && dlogical <= p::kMaxDictionary && flag <= 1U &&
             num <= (encoded.size() - kHeader) / kDirectory,
         "phrase directory admission");
    const auto start = kHeader + num * kDirectory;
    need(dsize != 0U && dsize <= encoded.size() - start, "phrase frame bank extent");
    std::size_t offset = start + dsize;
    Parsed out{};
    out.rows.reserve(num);
    for (std::size_t i = 0; i < num; ++i) {
        const auto entry = kHeader + i * kDirectory;
        Record row{};
        row.logical = atom::get(encoded, entry, 4U);
        row.extent = atom::get(encoded, entry + 4U, 4U);
        row.tokens = atom::get(encoded, entry + 8U, 4U);
        const auto mode = atom::get(encoded, entry + 12U, 4U);
        row.crc = atom::get(encoded, entry + 16U, 4U);
        need(row.logical != 0U && row.logical <= sl::kMaxRow && row.extent != 0U &&
                 row.extent <= row.logical + lex::kFixed && row.extent <= encoded.size() - offset && mode <= 2U &&
                 ((mode == 0U && row.tokens == 0U) ||
                  (mode == 1U && row.tokens == row.extent && row.tokens <= 2U * row.logical) ||
                  (mode == 2U && row.tokens > row.extent && row.tokens <= 2U * row.logical)),
             "phrase directory row");
        row.mode = static_cast<Mode>(mode);
        row.offset = offset;
        offset += row.extent;
        out.rows.push_back(row);
    }
    need(offset == encoded.size(), "phrase frame trailing");
    auto dictionary = split::restore_row(encoded.subspan(start, dsize), dlogical, flag == 1U);
    out.bank = p::parse_dictionary(dictionary, count);
    return out;
}
inline Bytes decode_row(View encoded, std::size_t ordinal) {
    const auto parsed = parse(encoded);
    need(ordinal < parsed.rows.size(), "phrase frame row index");
    const auto& row = parsed.rows[ordinal];
    const auto body = encoded.subspan(row.offset, row.extent);
    Bytes value;
    if (row.mode == Mode::old) {
        need(body.size() >= lex::kFixed && std::equal(lex::kMagic.begin(), lex::kMagic.end(), body.begin()) &&
                 atom::get(body, 8U, 4U) == body.size() && atom::get(body, 12U, 4U) == row.logical,
             "phrase old frame binding");
        value = lex::decode(body);
    } else {
        const auto raw = split::restore_row(body, row.tokens, row.mode == Mode::coded_tokens);
        value = p::restore(raw, parsed.bank, row.logical);
    }
    need(value.size() == row.logical && atom::crc(value) == row.crc, "phrase decoded consistency");
    return value;
}
struct Selection {
    sl::Selection incumbent;
    Bytes chosen;
    std::size_t incumbent_bytes{}, complete_offers{};
};
inline Selection encode(Group source) {
    sl::check_group(source);
    Selection result{};
    result.incumbent = sl::encode(source);
    result.incumbent_bytes =
        result.incumbent.group.empty() ? result.incumbent.baseline_bytes : result.incumbent.group.size();
    for (const auto slots : lex::kLimits) {
        for (const auto mask : kMasks) {
            const auto bank = p::build_bank(source, slots, mask);
            if (!bank) {
                continue;
            }
            const auto dict = p::dictionary(*bank);
            const auto coded_dict = split::encode_row(dict, 9U);
            std::vector<Row> rows;
            rows.reserve(source.size());
            for (std::size_t i = 0; i < source.size(); ++i) {
                const auto raw = p::tokenize(source[i], *bank);
                auto token = split::encode_row(raw, 9U);
                if (token.body.size() < result.incumbent.baseline[i].size()) {
                    rows.push_back(
                        {std::move(token.body), raw.size(), token.coded ? Mode::coded_tokens : Mode::raw_tokens});
                } else {
                    rows.push_back({result.incumbent.baseline[i], 0U, Mode::old});
                }
            }
            auto candidate = wire(source, *bank, coded_dict, dict.size(), rows);
            ++result.complete_offers;
            const auto incumbent = result.chosen.empty() ? result.incumbent_bytes : result.chosen.size();
            if (candidate.size() < incumbent) {
                result.chosen = std::move(candidate);
            }
        }
    }
    return result;
}
}  // namespace flitzzip::research::shared_phrase_frame

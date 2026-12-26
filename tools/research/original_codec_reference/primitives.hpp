#pragma once

// Original bounded private binary phrase-bank primitives. No production
// format, trained dictionary, file-spanning match, external data or GPU path.
#include "shared_lexical_reference.hpp"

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

namespace flitzzip::research::shared_phrase {
namespace sl = flitzzip::research::shared_lexical;
namespace atom = flitzzip::research::direct_atom;
using sl::Bytes;
using sl::Group;
using sl::View;
inline constexpr std::array<std::size_t, 3U> kLengths{4U, 8U, 16U};
inline constexpr std::size_t kMaxEntries = 128U;
inline constexpr std::size_t kMaxDictionary = 1U + kMaxEntries * (2U + kLengths.back());
inline constexpr std::size_t kMaxCandidates = sl::kMaxRows * sl::kMaxRow * kLengths.size();

struct Entry {
    unsigned code{};
    Bytes phrase;
    friend bool operator==(const Entry&, const Entry&) = default;
};
struct Bank {
    std::byte escape{};
    std::vector<Entry> entries;
    friend bool operator==(const Bank&, const Bank&) = default;
};
inline void need(bool value, const char* message) {
    sl::need(value, message);
}
inline unsigned value(std::byte item) noexcept {
    return std::to_integer<unsigned>(item);
}
inline std::byte oct(unsigned item) noexcept {
    return static_cast<std::byte>(item & 255U);
}
inline bool allowed(std::size_t length) noexcept {
    return std::find(kLengths.begin(), kLengths.end(), length) != kLengths.end();
}
inline std::string_view view(View source) noexcept {
    return {reinterpret_cast<const char*>(source.data()), source.size()};
}
inline void check_bank(const Bank& bank) {
    need(!bank.entries.empty() && bank.entries.size() <= kMaxEntries, "phrase count");
    std::array<bool, 256U> used{};
    used[value(bank.escape)] = true;
    unsigned previous = 0U;
    for (std::size_t i = 0; i < bank.entries.size(); ++i) {
        const auto& entry = bank.entries[i];
        need(entry.code <= 255U && !used[entry.code] && allowed(entry.phrase.size()) &&
                 (i == 0U || entry.code > previous),
             "phrase code/extent/order");
        used[entry.code] = true;
        previous = entry.code;
        for (std::size_t j = 0; j < i; ++j) {
            need(entry.phrase != bank.entries[j].phrase, "duplicate phrase");
        }
    }
}
inline Bytes dictionary(const Bank& bank) {
    check_bank(bank);
    Bytes out{bank.escape};
    for (const auto& entry : bank.entries) {
        out.push_back(oct(entry.code));
        out.push_back(oct(static_cast<unsigned>(entry.phrase.size())));
        atom::append(out, entry.phrase);
    }
    need(out.size() <= kMaxDictionary, "phrase dictionary bound");
    return out;
}
inline Bank parse_dictionary(View raw, std::size_t count) {
    need(!raw.empty() && raw.size() <= kMaxDictionary && count != 0U && count <= kMaxEntries,
         "phrase dictionary admission");
    Bank result{raw[0], {}};
    result.entries.reserve(count);
    std::size_t offset = 1U;
    for (std::size_t i = 0; i < count; ++i) {
        need(raw.size() - offset >= 2U, "phrase dictionary header");
        const auto code = value(raw[offset++]);
        const auto length = static_cast<std::size_t>(value(raw[offset++]));
        need(allowed(length) && length <= raw.size() - offset, "phrase dictionary extent");
        const auto item = raw.subspan(offset, length);
        result.entries.push_back({code, Bytes(item.begin(), item.end())});
        offset += length;
    }
    need(offset == raw.size(), "phrase dictionary trailing");
    check_bank(result);
    return result;
}
inline std::optional<Bank> build_bank(Group input, std::size_t slots, unsigned mask) {
    sl::check_group(input);
    need(slots != 0U && slots <= kMaxEntries && mask != 0U && mask <= 7U, "phrase search admission");
    std::array<std::size_t, 256U> frequency{};
    std::map<std::string_view, std::size_t> counts;
    std::size_t candidates = 0U;
    for (const auto& row : input) {
        for (auto item : row) {
            ++frequency[value(item)];
        }
        for (std::size_t j = 0; j < kLengths.size(); ++j) {
            if ((mask & (1U << j)) == 0U || row.size() < kLengths[j]) {
                continue;
            }
            const auto length = kLengths[j];
            for (std::size_t i = 0; i <= row.size() - length; ++i) {
                ++candidates;
                need(candidates <= kMaxCandidates, "phrase candidate bound");
                ++counts[view(View(row).subspan(i, length))];
            }
        }
    }
    struct Rank {
        std::string_view phrase;
        std::size_t saving{};
    };
    std::vector<Rank> ranks;
    ranks.reserve(counts.size());
    for (const auto& [phrase, count] : counts) {
        const auto gross = count * (phrase.size() - 1U);
        const auto price = phrase.size() + 2U;
        // Overlapping matches can overestimate gain; only complete wire
        // comparison can select an eventual encoding. This is ordering only.
        if (count > 1U && gross > price) {
            ranks.push_back({phrase, gross - price});
        }
    }
    std::sort(ranks.begin(), ranks.end(), [](const Rank& a, const Rank& b) {
        return a.saving != b.saving ? a.saving > b.saving : a.phrase < b.phrase;
    });
    if (ranks.size() > slots) {
        ranks.resize(slots);
    }
    if (ranks.empty()) {
        return std::nullopt;
    }
    std::array<unsigned, 256U> codes{};
    std::iota(codes.begin(), codes.end(), 0U);
    std::sort(codes.begin(), codes.end(), [&](unsigned a, unsigned b) {
        return frequency[a] != frequency[b] ? frequency[a] < frequency[b] : a < b;
    });
    Bank result{oct(codes[0]), {}};
    result.entries.reserve(ranks.size());
    for (std::size_t i = 0; i < ranks.size(); ++i) {
        const auto phrase = std::as_bytes(std::span{ranks[i].phrase.data(), ranks[i].phrase.size()});
        result.entries.push_back({codes[i + 1U], Bytes(phrase.begin(), phrase.end())});
    }
    std::sort(result.entries.begin(), result.entries.end(),
              [](const Entry& a, const Entry& b) { return a.code < b.code; });
    check_bank(result);
    return result;
}
inline Bytes tokenize(View source, const Bank& bank) {
    need(!source.empty() && source.size() <= sl::kMaxRow, "phrase input extent");
    check_bank(bank);
    std::array<bool, 256U> reserved{};
    reserved[value(bank.escape)] = true;
    std::map<std::string_view, unsigned> lookup;
    for (const auto& entry : bank.entries) {
        reserved[entry.code] = true;
        lookup.emplace(view(entry.phrase), entry.code);
    }
    Bytes result;
    result.reserve(source.size());
    std::size_t offset = 0;
    while (offset < source.size()) {
        bool matched = false;
        // Longest exact phrase first. No greedily overlapping source ranges.
        for (auto it = kLengths.rbegin(); it != kLengths.rend(); ++it) {
            const auto length = *it;
            if (length > source.size() - offset) {
                continue;
            }
            const auto found = lookup.find(view(source.subspan(offset, length)));
            if (found != lookup.end()) {
                result.push_back(oct(found->second));
                offset += length;
                matched = true;
                break;
            }
        }
        if (!matched) {
            const auto item = source[offset++];
            if (reserved[value(item)]) {
                result.push_back(bank.escape);
            }
            result.push_back(item);
        }
    }
    need(!result.empty() && result.size() <= 2U * source.size(), "phrase token bound");
    return result;
}
inline Bytes restore(View tokens, const Bank& bank, std::size_t logical) {
    need(logical != 0U && logical <= sl::kMaxRow && !tokens.empty() && tokens.size() <= 2U * logical,
         "phrase decode admission");
    check_bank(bank);
    std::array<View, 256U> entries{};
    for (const auto& entry : bank.entries) {
        entries[entry.code] = entry.phrase;
    }
    Bytes result;
    result.reserve(logical);
    std::size_t cursor = 0U;
    while (cursor < tokens.size()) {
        const auto item = tokens[cursor++];
        const auto code = value(item);
        if (item == bank.escape) {
            need(cursor < tokens.size(), "phrase trailing escape");
            const auto raw = tokens[cursor++];
            need((raw == bank.escape || !entries[value(raw)].empty()) && result.size() < logical,
                 "phrase noncanonical escape/extent");
            result.push_back(raw);
        } else if (entries[code].empty()) {
            need(result.size() < logical, "phrase literal extent");
            result.push_back(item);
        } else {
            need(entries[code].size() <= logical - result.size(), "phrase expansion extent");
            atom::append(result, entries[code]);
        }
    }
    need(result.size() == logical, "phrase exact output extent");
    return result;
}
}  // namespace flitzzip::research::shared_phrase

#include "lexical_split_reference.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace {
namespace split = flitzzip::research::lexical_split;
namespace lex = flitzzip::research::lexical;
using split::Bytes;
using split::Entry;

void check(bool result, const char* message) {
    if (!result) {
        throw std::runtime_error(message);
    }
}
template <class F> void refuses(F&& call) {
    bool caught = false;
    try {
        std::forward<F>(call)();
    } catch (const std::invalid_argument&) {
        caught = true;
    } catch (const std::runtime_error&) {
        // The existing original lexical and entropy readers use runtime_error
        // for bounded format refusals; preserve their exception contract.
        caught = true;
    }
    check(caught, "expected lexical split invariant refusal");
}
Bytes bytes(std::string_view text) {
    const auto view = std::as_bytes(std::span{text.data(), text.size()});
    return Bytes(view.begin(), view.end());
}
void append(Bytes& dest, std::string_view text) {
    const auto offered = bytes(text);
    dest.insert(dest.end(), offered.begin(), offered.end());
}
void replace_frame_crc(Bytes& wire) {
    const auto crc = split::frame_crc(wire);
    for (unsigned j = 0; j < 4U; ++j) {
        wire[48U + j] = split::oct(crc >> (8U * j));
    }
}
void controls() {
    const std::byte escape{1};
    const std::vector<Entry> words{{2U, bytes("alpha")},
                                   {7U, bytes("alphabet")},
                                   {11U, bytes("alphanumeric")},
                                   {15U, bytes("beta")},
                                   {19U, bytes("betatron")}};
    const auto dict = split::old_dictionary(escape, words);
    Bytes original = dict;
    const Bytes tokens{std::byte{2}, std::byte{' '}, std::byte{7}, std::byte{1}, std::byte{11}, std::byte{15}};
    const Bytes source = [] {
        auto value = bytes("alpha alphabet");
        value.push_back(std::byte{11});
        append(value, "beta");
        return value;
    }();
    split::atom::append(original, tokens);
    const auto parsed = split::split(original, words.size());
    check(parsed.escape == escape && parsed.entries == words &&
              std::equal(parsed.tokens.begin(), parsed.tokens.end(), tokens.begin(), tokens.end()),
          "exact table split");
    check(lex::restore(original, static_cast<std::uint32_t>(words.size()), source.size()) == source,
          "old grammar with reserved escape");
    for (const auto restart : split::kRestarts) {
        const auto candidate = split::dictionary(parsed, restart);
        auto restored = split::restore_dictionary(candidate, words.size(), restart);
        check(restored == dict, "exact dictionary code order roundtrip");
        split::atom::append(restored, tokens);
        check(restored == original, "exact original transformed bytes");
        const auto d = split::encode_row(candidate, 9U);
        const auto t = split::encode_row(tokens, 9U);
        const auto wire = split::frame(source, words.size(), restart, candidate.size(), tokens.size(), d, t);
        check(split::decode(wire) == source, "complete private lexical frame restore");
        auto reference_crc = wire;
        for (std::size_t j = 48U; j < 52U; ++j) {
            reference_crc.at(j) = std::byte{};
        }
        check(split::frame_crc(wire) == split::atom::crc(reference_crc), "independent CRC32C field-zero parity");
        for (auto offset : {0U, 8U, 12U, 16U, 20U, 24U, 28U, 32U, 36U, 40U, 44U, 48U}) {
            auto bad = wire;
            bad[offset] ^= std::byte{0x80};
            refuses([&] { (void)split::decode(bad); });
        }
        // Repair the frame CRC after each independent field mutation. This
        // exercises the semantic admission rather than only the outer CRC.
        for (auto offset : {8U, 12U, 16U, 20U, 24U, 28U, 32U, 36U, 40U, 44U}) {
            auto bad = wire;
            bad[offset] ^= std::byte{0x80};
            replace_frame_crc(bad);
            refuses([&] { (void)split::decode(bad); });
        }
        auto trailing = wire;
        trailing.push_back(std::byte{});
        refuses([&] { (void)split::decode(trailing); });
    }
    // Two entries, second shares maximal length five. Encode the valid
    // separate layout by hand, not by retagging the encoder's output.
    Bytes front{escape, std::byte{2}, std::byte{}, std::byte{5}};
    append(front, "alpha");
    front.insert(front.end(), {std::byte{7}, std::byte{5}, std::byte{3}});
    append(front, "bet");
    check(split::restore_dictionary(front, 2U, 4U) == split::old_dictionary(escape, {words[0], words[1]}),
          "explicit front-coded table");
    for (auto offset : {1U, 2U, 3U, 9U, 10U, 11U}) {
        auto bad = front;
        bad[offset] = offset == 1U || offset == 9U ? escape : std::byte{0xff};
        refuses([&] { (void)split::restore_dictionary(bad, 2U, 4U); });
    }
    {
        auto bad = front;
        bad[9U] = std::byte{2};
        refuses([&] { (void)split::restore_dictionary(bad, 2U, 4U); });
    }
    {
        auto bad = front;
        bad[10U] = std::byte{4};
        bad[11U] = std::byte{4};
        bad.insert(bad.begin() + 12, std::byte{'a'});
        // Same word alphabet, but an unnecessarily short common prefix.
        refuses([&] { (void)split::restore_dictionary(bad, 2U, 4U); });
    }
    refuses([&] { (void)split::restore_dictionary(front, 2U, 3U); });
    refuses([&] { (void)split::restore_dictionary(front, 1U, 4U); });
    refuses([&] { (void)split::restore_dictionary(front, 3U, 4U); });
    refuses([&] { (void)split::split(original, 0U); });
    refuses([&] { (void)split::split(original, 129U); });
    refuses([&] { (void)split::restore_row({}, 0U, false); });
    refuses([&] { (void)split::restore_row(tokens, tokens.size() + 1U, false); });
    refuses([&] { (void)split::restore_row(tokens, tokens.size(), true); });
    const Bytes oversized(split::kMax + 1U);
    refuses([&] { (void)split::split(oversized, 1U); });
    refuses([&] { (void)split::restore_row(tokens, oversized.size(), true); });
    {
        auto duplicate = words;
        duplicate[1].word = duplicate[0].word;
        refuses([&] { (void)split::old_dictionary(escape, duplicate); });
    }
    // All restart boundaries, exact maximum entry count and maximum word
    // extent. This is a dictionary-only geometric control, not a bulk test.
    std::vector<Entry> maximum;
    for (unsigned i = 1U; i <= lex::kMaxWords; ++i) {
        std::string word(60U, 'p');
        word += std::to_string(1000U + i);
        check(word.size() == lex::kMaxWord, "maximum dictionary word length");
        maximum.push_back({i, bytes(word)});
    }
    const auto full_table = split::old_dictionary(std::byte{}, maximum);
    const auto full = split::split(full_table, maximum.size());
    check(full.tokens.empty(), "maximum dictionary exact table");
    for (auto restart : split::kRestarts) {
        check(split::restore_dictionary(split::dictionary(full, restart), maximum.size(), restart) == full_table,
              "all maximum dictionary restart boundaries");
    }
    const auto empty = split::encode({}, 9U);
    check(empty.chosen == empty.baseline && split::decode(empty.chosen).empty() && empty.complete_offers == 0U,
          "empty original baseline unchanged");
}

// Freeze four synthetic generator families before measuring the candidate.
// The same source bytes are offered to the stronger original lexical incumbent.
Bytes specimen(unsigned family, std::size_t repetitions) {
    Bytes value;
    std::uint32_t state = 0xc81c2a61U ^ static_cast<std::uint32_t>(repetitions * 131U + family * 17U);
    const auto random = [&] {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        return state;
    };
    constexpr std::array<std::string_view, 8U> prefixed{
        "acquire_handle",   "acquire_handle_checked",   "acquire_handle_closed",     "acquire_handle_stable",
        "release_snapshot", "release_snapshot_durable", "release_snapshot_verified", "release_snapshot_empty"};
    constexpr std::array<std::string_view, 8U> distinct{"alpine", "bridge", "castle", "dragon",
                                                        "eagle",  "flower", "garden", "helium"};
    for (std::size_t i = 0; i < repetitions; ++i) {
        if (family == 0U || family == 1U) {
            const auto& group = family == 0U ? prefixed : distinct;
            for (std::size_t j = 0; j < group.size(); ++j) {
                append(value, group[(j + i) % group.size()]);
                value.push_back(split::oct(static_cast<unsigned>((i + j) % 4U == 0U ? '\n' : ' ')));
            }
        } else if (family == 2U) {
            append(value, prefixed[i % prefixed.size()]);
            value.push_back(std::byte{' '});
            for (unsigned j = 0; j < 11U; ++j) {
                value.push_back(split::oct(random()));
            }
            value.push_back(std::byte{'\n'});
        } else {
            for (unsigned j = 0; j < 31U; ++j) {
                value.push_back(split::oct(random()));
            }
        }
    }
    check(!value.empty() && value.size() <= split::kMax, "authored source bound");
    return value;
}

void study() {
    std::size_t raw = 0, stock = 0, chosen = 0, wins = 0, ties = 0, offers = 0;
    for (unsigned family = 0; family < 4U; ++family) {
        for (const auto repetitions : {4U, 8U, 16U, 32U}) {
            const auto source = specimen(family, repetitions);
            const auto baseline = lex::encode(source, 9U).chosen;
            const auto selected = split::encode(source, 9U);
            check(baseline == selected.baseline && lex::decode(baseline) == source, "literal lexical incumbent");
            check(split::decode(selected.chosen) == source, "complete selected cold frame");
            auto independent = baseline;
            std::size_t examined = 0;
            for (const auto limit : lex::kLimits) {
                const auto transform = lex::transform(source, limit);
                if (!transform) {
                    continue;
                }
                const auto table = split::split(transform->body, transform->count);
                for (const auto restart : split::kRestarts) {
                    const auto dict = split::dictionary(table, restart);
                    auto old = split::restore_dictionary(dict, transform->count, restart);
                    split::atom::append(old, table.tokens);
                    check(old == transform->body, "exact incumbent transform reconstruction");
                    const auto d = split::encode_row(dict, 9U);
                    const auto t = split::encode_row(table.tokens, 9U);
                    auto candidate =
                        split::frame(source, transform->count, restart, dict.size(), table.tokens.size(), d, t);
                    check(split::decode(candidate) == source, "complete alternative cold frame");
                    ++examined;
                    if (candidate.size() < independent.size()) {
                        independent = std::move(candidate);
                    }
                }
            }
            check(independent == selected.chosen && examined == selected.complete_offers &&
                      selected.chosen.size() <= baseline.size(),
                  "exact complete-wire incumbent retention");
            raw += source.size() + lex::kFixed;
            stock += baseline.size();
            chosen += selected.chosen.size();
            wins += selected.chosen.size() < baseline.size() ? 1U : 0U;
            ties += selected.chosen.size() == baseline.size() ? 1U : 0U;
            offers += examined;
            const bool new_frame = std::equal(split::kMagic.begin(), split::kMagic.end(), selected.chosen.begin());
            std::cout << "PAGE family=" << family << " repetitions=" << repetitions << " bytes=" << source.size()
                      << " stock=" << baseline.size() << " chosen=" << selected.chosen.size() << " new=" << new_frame
                      << " offers=" << examined << '\n';
        }
    }
    check(wins + ties == 16U, "complete synthetic cohort");
    std::cout << "TOTAL raw=" << raw << " stock=" << stock << " chosen=" << chosen << " wins=" << wins
              << " ties=" << ties << " offers=" << offers
              << " old_frame_parity=YES all_offers_cold=YES product=NO gpu=NO timing=NO\n";
}
}  // namespace

int main() {
    try {
        controls();
        study();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "LEXICAL_SPLIT_HOLD " << error.what() << '\n';
        return 1;
    }
}

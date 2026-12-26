#include "blocksort_group.hpp"
#include "phrase_frame.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace bg = flitzzip::research::blocksort_group;
namespace phrase = flitzzip::research::shared_phrase_frame;
namespace sl = flitzzip::research::shared_lexical;
namespace lex = flitzzip::research::lexical;
using bg::Bytes;
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}
template <typename F> void refuses(F&& call) {
    bool rejected = false;
    try {
        std::forward<F>(call)();
    } catch (const std::invalid_argument&) {
        rejected = true;
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    check(rejected, "expected checked group refusal");
}
void append(Bytes& out, std::string_view text) {
    bg::atom::append(out, std::as_bytes(std::span{text.data(), text.size()}));
}
Bytes bytes(std::string_view text) {
    Bytes out;
    append(out, text);
    return out;
}
void verify(const Bytes& wire, bg::Group source) {
    const auto decoded = bg::decode(wire);
    check(decoded.size() == source.size() && std::equal(decoded.begin(), decoded.end(), source.begin()),
          "complete group cold exact rows");
}
void repair(Bytes& wire) {
    bg::store32(wire, 40U, bg::checksum(wire));
}
void controls() {
    check(bg::encode_zero(Bytes{std::byte{1}, std::byte{}, std::byte{}, std::byte{255}, std::byte{}}) ==
              Bytes{std::byte{1}, std::byte{}, std::byte{2}, std::byte{255}, std::byte{}, std::byte{1}},
          "literal maximal-run exact directed bytes");
    const Bytes max_ranks(bg::kMaxLogical);
    const Bytes max_run{std::byte{}, std::byte{0x80}, std::byte{0x80}, std::byte{3}};
    check(bg::encode_zero(max_ranks) == max_run && bg::decode_zero(max_run, max_ranks.size()) == max_ranks,
          "actual maximum count encoding");
    std::size_t cases = 0U;
    for (std::size_t length = 1U, count = 3U; length <= 6U; ++length, count *= 3U) {
        for (std::size_t ordinal = 0U; ordinal < count; ++ordinal) {
            auto cursor = ordinal;
            Bytes ranks(length);
            for (auto& rank : ranks) {
                rank = static_cast<std::byte>(cursor % 3U);
                cursor /= 3U;
            }
            const auto code = bg::encode_zero(ranks);
            check(bg::decode_zero(code, ranks.size()) == ranks, "exact zero run exhaustive inverse");
            ++cases;
        }
    }
    check(cases == 1092U, "exact zero-run ternary count");
    refuses([] { (void)bg::encode_zero({}); });
    refuses([] { (void)bg::encode_zero(Bytes(bg::kMaxLogical + 1U)); });
    const std::array<Bytes, 8U> malformed{Bytes{},
                                          Bytes{std::byte{}},
                                          Bytes{std::byte{}, std::byte{}},
                                          Bytes{std::byte{}, std::byte{0x81}, std::byte{}},
                                          Bytes{std::byte{}, std::byte{0x80}, std::byte{0x80}, std::byte{0x80}},
                                          Bytes{std::byte{}, std::byte{5}},
                                          Bytes{std::byte{}, std::byte{1}, std::byte{}, std::byte{3}},
                                          Bytes{std::byte{}, std::byte{3}}};
    for (const auto& bad : malformed) {
        refuses([&] { (void)bg::decode_zero(bad, 4U); });
    }
    const std::vector<Bytes> input{bytes("banana banana"), bytes("AABBAAA"), bytes("  suffix suffix")};
    const auto offers = bg::offers(input);
    std::array<bool, 4U> raw{};
    for (const auto& offer : offers) {
        verify(offer.wire, input);
        if (!offer.coded) {
            raw[static_cast<std::size_t>(offer.mode)] = true;
        }
    }
    check(std::all_of(raw.begin(), raw.end(), [](bool found) { return found; }), "all four raw direct offers");
    const auto wire = offers.at(0U).wire;
    auto independent = wire;
    for (std::size_t j = 40U; j < 44U; ++j) {
        independent.at(j) = std::byte{};
    }
    check(bg::checksum(wire) == bg::atom::crc(independent), "independent zero-field checksum");
    for (auto offset : {0U, 8U, 12U, 16U, 20U, 24U, 28U, 32U, 36U, 40U, 44U, 48U}) {
        auto bad = wire;
        bad.at(offset) ^= std::byte{0x80};
        refuses([&] { (void)bg::decode(bad); });
    }
    for (auto offset : {11U, 15U, 19U, 23U, 27U, 31U, 35U, 39U, 47U, 51U}) {
        auto bad = wire;
        bad.at(offset) ^= std::byte{0x80};
        repair(bad);
        refuses([&] { (void)bg::decode(bad); });
    }
    auto trailing = wire;
    trailing.push_back(std::byte{});
    bg::store32(trailing, 8U, static_cast<std::uint32_t>(trailing.size()));
    repair(trailing);
    refuses([&] { (void)bg::decode(trailing); });
    auto short_wire = wire;
    short_wire.pop_back();
    bg::store32(short_wire, 8U, static_cast<std::uint32_t>(short_wire.size()));
    repair(short_wire);
    refuses([&] { (void)bg::decode(short_wire); });
    auto damaged = wire;
    damaged.back() ^= std::byte{1};
    repair(damaged);
    refuses([&] { (void)bg::decode(damaged); });
    refuses([] { (void)bg::offers({}); });
    refuses([] { (void)bg::offers(std::vector<Bytes>{Bytes{}}); });
    refuses([] { (void)bg::offers(std::vector<Bytes>{Bytes(bg::kMaxRow + 1U)}); });
    refuses([] { (void)bg::offers(std::vector<Bytes>(bg::kMaxRows + 1U, Bytes{std::byte{1}})); });
    std::cout << "CONTROLS zero_ternary=" << cases << " zero_refusals=10 frame_and_group_refusals=29\n";
}
struct Result {
    std::size_t raw{}, old{}, lexical{}, phrase_bytes{}, best{}, final{}, offered{}, cold{};
    std::array<std::size_t, 4U> mode_min{};
};
Result study(bg::Group source) {
    const auto prior = phrase::encode(source);
    Result r{};
    r.old = prior.incumbent.baseline_bytes;
    r.lexical = prior.incumbent_bytes;
    r.phrase_bytes = prior.chosen.empty() ? r.lexical : prior.chosen.size();
    r.raw = bg::logical(source);
    for (std::size_t i = 0U; i < source.size(); ++i) {
        check(lex::decode(prior.incumbent.baseline.at(i)) == source[i], "prior ordinary lexical cold");
        if (!prior.incumbent.group.empty()) {
            check(sl::decode_row(prior.incumbent.group, i) == source[i], "prior shared lexical cold");
        }
        if (!prior.chosen.empty()) {
            check(phrase::decode_row(prior.chosen, i) == source[i], "prior best phrase cold");
        }
    }
    const auto all = bg::offers(source);
    check(!all.empty() && all.size() <= 8U, "bounded complete offers");
    for (const auto& entry : all) {
        verify(entry.wire, source);
        const auto mode = static_cast<std::size_t>(entry.mode);
        const auto extent = entry.wire.size();
        if (r.mode_min[mode] == 0U || extent < r.mode_min[mode]) {
            r.mode_min[mode] = extent;
        }
        if (r.best == 0U || extent < r.best) {
            r.best = extent;
        }
        ++r.offered;
        r.cold += source.size();
    }
    r.final = std::min(r.best, r.phrase_bytes);
    check(r.final <= r.phrase_bytes && r.best != 0U, "strict complete size choice");
    return r;
}
std::vector<Bytes> synthetic(unsigned family) {
    constexpr std::array<std::string_view, 8U> words{
        "acquire_handle",   "acquire_handle_checked",   "acquire_handle_closed",     "acquire_handle_stable",
        "release_snapshot", "release_snapshot_durable", "release_snapshot_verified", "release_snapshot_empty"};
    std::vector<Bytes> rows(4U);
    for (unsigned r = 0U; r < 4U; ++r) {
        std::uint32_t state = 0xafe95b71U ^ (family * 831U + r * 193U);
        const auto next = [&] {
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            return bg::bs::byte(state);
        };
        for (unsigned k = 0U; k < 32U; ++k) {
            if (family == 0U || family == 2U) {
                append(rows[r], words[(r + k) % words.size()]);
                rows[r].push_back(std::byte{' '});
                if (family == 2U) {
                    for (unsigned j = 0U; j < 11U; ++j) {
                        rows[r].push_back(next());
                    }
                    rows[r].push_back(std::byte{'\n'});
                }
            } else if (family == 1U) {
                append(rows[r], "disjoint_");
                append(rows[r], std::to_string(r));
                append(rows[r], "_value_");
                append(rows[r], std::to_string(k % 8U));
                rows[r].push_back(std::byte{' '});
            } else {
                for (unsigned j = 0U; j < 31U; ++j) {
                    rows[r].push_back(next());
                }
            }
        }
    }
    return rows;
}
constexpr std::array<std::string_view, 12U> kRoles{"input/role-01.bin", "input/role-02.bin", "input/role-03.bin",
                                                   "input/role-04.bin", "input/role-05.bin", "input/role-06.bin",
                                                   "input/role-07.bin", "input/role-08.bin", "input/role-09.bin",
                                                   "input/role-10.bin", "input/role-11.bin", "input/role-12.bin"};
Bytes read_fixed(std::string_view role) {
    check(std::find(kRoles.begin(), kRoles.end(), role) != kRoles.end(), "fixed cohort role");
    std::ifstream input(role.data(), std::ios::binary);
    check(input.is_open(), "fixed cohort source open");
    Bytes value(4096U);
    input.read(reinterpret_cast<char*>(value.data()), static_cast<std::streamsize>(value.size()));
    check(input.good() && input.gcount() == static_cast<std::streamsize>(value.size()), "exact cohort source extent");
    check(input.get() == std::char_traits<char>::eof() && input.eof() && !input.bad(), "cohort source EOF");
    return value;
}
void report(std::string_view label, unsigned ordinal, const Result& r) {
    std::cout << label << " ordinal=" << ordinal << " raw=" << r.raw << " old=" << r.old << " lexical=" << r.lexical
              << " phrase=" << r.phrase_bytes << " best=" << r.best << " final=" << r.final << " offers=" << r.offered
              << " cold_rows=" << r.cold << " mode_min=" << r.mode_min[0] << ',' << r.mode_min[1] << ','
              << r.mode_min[2] << ',' << r.mode_min[3] << '\n';
}
void run(bool fixed_cohort) {
    controls();
    constexpr std::array<std::size_t, 4U> expected_raw{2768U, 2432U, 4304U, 3968U};
    constexpr std::array<std::size_t, 4U> expected_old{1128U, 784U, 2664U, 4112U};
    constexpr std::array<std::size_t, 4U> expected_lexical{463U, 548U, 2020U, 4112U};
    constexpr std::array<std::size_t, 4U> expected_phrase{463U, 465U, 2020U, 4112U};
    for (unsigned family = 0U; family < 4U; ++family) {
        const auto r = study(synthetic(family));
        check(r.raw == expected_raw[family] && r.old == expected_old[family] && r.lexical == expected_lexical[family] &&
                  r.phrase_bytes == expected_phrase[family],
              "prior synthetic complete baseline");
        report("SYNTHETIC", family, r);
    }
    if (!fixed_cohort) {
        std::cout << "FLITZ_BLOCKSORT_GROUP_R2_SYNTHETIC_ONLY all_offers_cold=YES product=NO gpu=NO timing=NO\n";
        return;
    }
    std::vector<Bytes> source;
    for (const auto role : kRoles) {
        source.push_back(read_fixed(role));
    }
    Result joint{};
    for (unsigned group = 0U; group < 3U; ++group) {
        const auto r = study(bg::Group(source).subspan(group * 4U, 4U));
        report("NATURAL", group, r);
        joint.raw += r.raw;
        joint.old += r.old;
        joint.lexical += r.lexical;
        joint.phrase_bytes += r.phrase_bytes;
        joint.best += r.best;
        joint.final += r.final;
        joint.offered += r.offered;
        joint.cold += r.cold;
        for (std::size_t mode = 0U; mode < joint.mode_min.size(); ++mode) {
            joint.mode_min[mode] += r.mode_min[mode];
        }
    }
    report("NATURAL_THREE", 0U, joint);
    const auto all = study(source);
    check(joint.raw == all.raw && joint.old == all.old && all.raw == 49152U && all.old == 31569U &&
              joint.lexical == 31411U && joint.phrase_bytes == 31411U && all.lexical == 30992U &&
              all.phrase_bytes == 30992U,
          "exact prior natural complete baseline");
    report("NATURAL_ALL", 0U, all);
    std::cout << "FLITZ_BLOCKSORT_GROUP_R2 all_offers_cold=YES random_access_equivalence=NO "
                 "exploratory=YES timing=NO product=NO gpu=NO\n";
}
}  // namespace
int main(int argc, char** argv) {
    try {
        const bool fixed_cohort = argc == 2 && std::string_view(argv[1]) == "--fixed-cohort";
        check(argc == 1 || fixed_cohort, "only the fixed private cohort is explicit");
        run(fixed_cohort);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "BLOCKSORT_GROUP_HOLD " << error.what() << '\n';
        return 1;
    }
}

#include "rank_remap_group.hpp"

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
namespace rr = flitzzip::research::rank_remap_group;
namespace bg = flitzzip::research::blocksort_group;
using rr::Bytes;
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
    check(rejected, "expected rank remap refusal");
}
void append(Bytes& out, std::string_view text) {
    rr::atom::append(out, std::as_bytes(std::span{text.data(), text.size()}));
}
Bytes bytes(std::string_view text) {
    Bytes out;
    append(out, text);
    return out;
}
void verify(const Bytes& wire, rr::Group source) {
    const auto decoded = rr::decode(wire);
    check(decoded.size() == source.size() && std::equal(decoded.begin(), decoded.end(), source.begin()),
          "rank full cold exact rows");
}
void repair(Bytes& wire) {
    bg::store32(wire, 40U, rr::checksum(wire));
}
void controls() {
    Bytes all;
    for (unsigned i = 0U; i < 256U; ++i) {
        all.push_back(rr::bs::byte(i));
    }
    for (unsigned i = 1U; i <= 5U; ++i) {
        const auto mode = static_cast<rr::Mode>(i);
        const auto mapped = rr::map(all, mode, false);
        check(rr::map(mapped, mode, true) == all, "all byte permutation inverse");
        std::array<bool, 256U> seen{};
        for (auto v : mapped) {
            const auto code = rr::bs::octet(v);
            check(!seen[code], "all byte permutation one-to-one");
            seen[code] = true;
        }
    }
    check(rr::remap(1U, rr::Mode::reverse, false) == 128U && rr::remap(1U, rr::Mode::rotate2, false) == 4U &&
              rr::remap(1U, rr::Mode::rotate4, false) == 16U && rr::remap(1U, rr::Mode::rotate6, false) == 64U &&
              rr::remap(2U, rr::Mode::gray_reverse, false) == 192U,
          "directed remap truth");
    const auto lanes = rr::factor(all);
    check(rr::unfactor(lanes.classes, lanes.residual, lanes.bits) == all, "all rank class exact inverse");
    const Bytes simple{std::byte{0}, std::byte{1},   std::byte{2},  std::byte{3},
                       std::byte{5}, std::byte{254}, std::byte{255}};
    const auto known = rr::factor(simple);
    const Bytes classes{std::byte{0}, std::byte{1}, std::byte{1}, std::byte{2},
                        std::byte{2}, std::byte{7}, std::byte{8}};
    const Bytes packed{std::byte{0xe2}, std::byte{0x1f}};
    check(known.classes == classes && known.residual == packed && known.bits == 13U &&
              rr::unfactor(classes, packed, 13U) == simple,
          "independent exact packed rank control");
    const Bytes max_ranks(bg::kMaxLogical, std::byte{254});
    const auto max_lanes = rr::factor(max_ranks);
    check(max_lanes.bits == 7U * bg::kMaxLogical &&
              rr::unfactor(max_lanes.classes, max_lanes.residual, max_lanes.bits) == max_ranks,
          "actual max factor extent");
    const Bytes singleton(bg::kMaxLogical, std::byte{255});
    const auto singleton_lanes = rr::factor(singleton);
    check(singleton_lanes.residual.empty() && singleton_lanes.bits == 0U &&
              rr::unfactor(singleton_lanes.classes, {}, 0U) == singleton,
          "max singleton exact");
    refuses([] { (void)rr::remap(256U, rr::Mode::reverse, false); });
    refuses([] { (void)rr::remap(0U, rr::Mode::classes, false); });
    refuses([] { (void)rr::factor({}); });
    refuses([] { (void)rr::factor(Bytes(bg::kMaxLogical + 1U)); });
    refuses([] { (void)rr::unfactor(Bytes{std::byte{9}}, {}, 0U); });
    refuses([] { (void)rr::unfactor(Bytes{std::byte{1}}, Bytes{std::byte{0x80}}, 1U); });
    refuses([] { (void)rr::unfactor(Bytes{std::byte{1}}, {}, 0U); });
    refuses([] { (void)rr::unfactor(Bytes{std::byte{8}}, Bytes{std::byte{0}}, 1U); });
    refuses([] { (void)rr::unfactor(Bytes{std::byte{0}}, Bytes{std::byte{0}}, 0U); });
    const std::vector<Bytes> source{bytes("banana banana"), bytes("AABBAAA"), bytes(" suffix suffix")};
    const auto all_forms = rr::offers(source);
    std::array<bool, 6U> raw{};
    for (const auto& f : all_forms) {
        verify(f.wire, source);
        if (f.flags == 0U) {
            raw[static_cast<std::size_t>(f.mode) - 1U] = true;
        }
    }
    check(std::all_of(raw.begin(), raw.end(), [](bool found) { return found; }), "all six raw rank modes");
    const auto wire = all_forms.front().wire;
    auto independent = wire;
    for (std::size_t i = 40U; i < 44U; ++i) {
        independent.at(i) = std::byte{};
    }
    check(rr::checksum(wire) == rr::atom::crc(independent), "independent rank frame checksum");
    for (auto off : {0U, 8U, 12U, 16U, 20U, 24U, 28U, 32U, 36U, 40U, 44U, 48U, 52U, 56U, 60U, 64U}) {
        auto bad = wire;
        bad.at(off) ^= std::byte{0x80};
        refuses([&] { (void)rr::decode(bad); });
    }
    for (auto off : {11U, 15U, 19U, 23U, 27U, 31U, 35U, 39U, 47U, 51U, 55U, 59U, 63U, 67U}) {
        auto bad = wire;
        bad.at(off) ^= std::byte{0x80};
        repair(bad);
        refuses([&] { (void)rr::decode(bad); });
    }
    auto trailing = wire;
    trailing.push_back(std::byte{});
    bg::store32(trailing, 8U, static_cast<std::uint32_t>(trailing.size()));
    repair(trailing);
    refuses([&] { (void)rr::decode(trailing); });
    auto short_wire = wire;
    short_wire.pop_back();
    bg::store32(short_wire, 8U, static_cast<std::uint32_t>(short_wire.size()));
    repair(short_wire);
    refuses([&] { (void)rr::decode(short_wire); });
    auto damaged = wire;
    damaged.back() ^= std::byte{1};
    repair(damaged);
    refuses([&] { (void)rr::decode(damaged); });
    std::cout << "CONTROLS permutation=1280 rank_classes=256 max_rows=2 rank_refusals=9 frame_refusals=33\n";
}
struct Result {
    std::size_t prior{}, best{}, final{}, offered{}, cold{};
    std::array<std::size_t, 6U> minima{};
};
Result study(rr::Group source, std::size_t measured_r2, std::size_t measured_final) {
    Result r{};
    std::size_t actual_r2 = 0U;
    for (const auto& offer : bg::offers(source)) {
        const auto values = bg::decode(offer.wire);
        check(values.size() == source.size() && std::equal(values.begin(), values.end(), source.begin()),
              "prior R2 cold exact");
        if (actual_r2 == 0U || offer.wire.size() < actual_r2) {
            actual_r2 = offer.wire.size();
        }
    }
    check(actual_r2 == measured_r2 && measured_final <= measured_r2, "exact prior R2 measured incumbent");
    // Previously measured R2 final includes the independently retained
    // older phrase incumbent where it was smaller (synthetic family2).
    r.prior = measured_final;
    const auto offers = rr::offers(source);
    for (const auto& f : offers) {
        verify(f.wire, source);
        const auto tag = static_cast<std::size_t>(f.mode) - 1U;
        const auto n = f.wire.size();
        if (r.minima[tag] == 0U || n < r.minima[tag]) {
            r.minima[tag] = n;
        }
        if (r.best == 0U || n < r.best) {
            r.best = n;
        }
        ++r.offered;
        r.cold += source.size();
    }
    r.final = std::min(r.prior, r.best);
    check(r.best != 0U && r.final <= r.prior, "complete rank selection");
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
            return rr::bs::byte(state);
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
    std::cout << label << " ordinal=" << ordinal << " prior=" << r.prior << " best=" << r.best << " final=" << r.final
              << " offers=" << r.offered << " cold_rows=" << r.cold << " mode_min=";
    for (std::size_t i = 0U; i < r.minima.size(); ++i) {
        std::cout << (i == 0U ? "" : ",") << r.minima[i];
    }
    std::cout << '\n';
}
void run(bool fixed_cohort) {
    controls();
    constexpr std::array<std::size_t, 4U> best{291U, 273U, 2076U, 4044U};
    constexpr std::array<std::size_t, 4U> final{291U, 273U, 2020U, 4044U};
    for (unsigned i = 0U; i < 4U; ++i) {
        report("SYNTHETIC", i, study(synthetic(i), best[i], final[i]));
    }
    if (!fixed_cohort) {
        std::cout << "FLITZ_BLOCKSORT_RANK_REMAP_R3_SYNTHETIC_ONLY complete_cold=YES product=NO gpu=NO timing=NO\n";
        return;
    }
    std::vector<Bytes> source;
    for (auto role : kRoles) {
        source.push_back(read_fixed(role));
    }
    constexpr std::array<std::size_t, 3U> expected{6158U, 6890U, 7111U};
    Result sum{};
    for (unsigned i = 0U; i < 3U; ++i) {
        const auto row = study(rr::Group(source).subspan(i * 4U, 4U), expected[i], expected[i]);
        report("NATURAL", i, row);
        sum.prior += row.prior;
        sum.best += row.best;
        sum.final += row.final;
        sum.offered += row.offered;
        sum.cold += row.cold;
        for (std::size_t j = 0U; j < sum.minima.size(); ++j) {
            sum.minima[j] += row.minima[j];
        }
    }
    check(sum.prior == 20159U, "exact three-group R2 prior");
    report("NATURAL_THREE", 0U, sum);
    report("NATURAL_ALL", 0U, study(source, 17455U, 17455U));
    std::cout
        << "FLITZ_BLOCKSORT_RANK_REMAP_R3 complete_cold=YES random_access_equivalence=NO product=NO gpu=NO timing=NO\n";
}
}  // namespace
int main(int argc, char** argv) {
    try {
        const bool fixed_cohort = argc == 2 && std::string_view(argv[1]) == "--fixed-cohort";
        check(argc == 1 || fixed_cohort, "only the fixed private cohort is explicit");
        run(fixed_cohort);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "BLOCKSORT_RANK_REMAP_HOLD " << e.what() << '\n';
        return 1;
    }
}

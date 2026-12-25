// Original private self-window source/graph/complete candidate tests.
// Only authored data below. No legacy archive-kind assignment or device call.
#include "self_phrase_lanes_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
namespace phrase = flitzzip::research::self_phrase;
namespace atom = flitzzip::research::direct_atom;
using Bytes = phrase::Bytes;
using Match = phrase::Match;
using Plan = phrase::Plan;
using Phrase = phrase::Phrase;
using Lanes = phrase::Lanes;
constexpr std::size_t kMiB = 1024U * 1024U;
constexpr phrase::ParseAdmission kParse{16U * kMiB, 65536ULL * 65535ULL};
constexpr phrase::LaneAdmission kPack{1U * kMiB, 65536U};
constexpr phrase::FrameAdmission kFrame{kPack, 4U * kMiB, 65536U, 1U * kMiB};

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
template <class Action> void refused(Action action, std::size_t& refusals) {
    try {
        action();
    } catch (const std::runtime_error&) {
        ++refusals;
        return;
    }
    throw std::runtime_error("missing deterministic refusal");
}
void hex(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    if (bytes.empty()) {
        std::cout << '-';
        return;
    }
    for (auto value : bytes) {
        const auto n = std::to_integer<unsigned>(value);
        std::cout << digits[n >> 4U] << digits[n & 15U];
    }
}
[[nodiscard]] Bytes pattern(std::size_t extent, std::size_t mask) {
    Bytes out(extent);
    for (std::size_t i = 0U; i < extent; ++i)
        out[i] = ((mask >> i) & 1U) != 0U ? std::byte{'B'} : std::byte{'A'};
    return out;
}
[[nodiscard]] Bytes periodic(std::size_t extent, std::size_t period) {
    require(period != 0U && period <= 26U, "fixed authored period");
    Bytes out(extent);
    for (std::size_t i = 0U; i < extent; ++i)
        out[i] = static_cast<std::byte>(65U + i % period);
    return out;
}
[[nodiscard]] phrase::MatchAdmission discovery_admission(std::size_t n, phrase::Effort e) {
    return {2U * kMiB, static_cast<std::uint64_t>(n) * e.max_candidates,
            static_cast<std::uint64_t>(n) * e.max_byte_comparisons};
}

void emit_tiny(std::size_t n, std::size_t mask) {
    const auto source = pattern(n, mask);
    const auto graph = phrase::discover(source, phrase::kHighNeutron, discovery_admission(n, phrase::kHighNeutron));
    auto plan = phrase::minimum_raw_lane_plan(source, graph.rows, kParse);
    const auto lanes = phrase::pack_raw_lanes(source, plan, kPack);
    require(phrase::decode_raw_lanes(n, plan.phrases.size(), lanes, n) == source, "tiny exact raw lane cold restore");
    require(plan.raw_lane_price == lanes[0].size() + lanes[1].size() + lanes[2].size() + lanes[3].size(),
            "tiny complete raw lane price");
    // Authored tiny graph evidence, not natural payload or a produced archive.
    std::cout << "T " << n << ' ' << mask << ' ' << graph.work.candidates << ' ' << graph.work.comparisons << ' '
              << plan.raw_lane_price << ' ';
    for (std::size_t i = 0U; i < graph.rows.size(); ++i) {
        const auto& row = graph.rows[i];
        std::cout << (i == 0U ? "" : ",") << row.distance << ':' << row.length << ':' << row.candidates_examined << ':'
                  << row.bytes_compared;
    }
    std::cout << ' ';
    if (plan.phrases.empty())
        std::cout << '-';
    for (std::size_t i = 0U; i < plan.phrases.size(); ++i) {
        const auto& p = plan.phrases[i];
        std::cout << (i == 0U ? "" : ",") << p.start << ':' << p.distance << ':' << p.length;
    }
    for (const auto& lane : lanes) {
        std::cout << ' ';
        hex(lane);
    }
    std::cout << '\n';
}
[[nodiscard]] std::vector<Match> one_graph(std::size_t n, std::size_t start, std::uint16_t distance,
                                           std::uint16_t length) {
    require(start < n, "fixed graph role");
    std::vector<Match> rows(n);
    rows[start].length = length;
    rows[start].distance = distance;
    return rows;
}
[[nodiscard]] Bytes test_frame(std::string_view label, const Bytes& source, std::span<const Match> rows,
                               std::size_t cutoff, bool expect_entropy) {
    const auto plan = phrase::minimum_raw_lane_plan(source, rows, kParse);
    require(!plan.phrases.empty(), "fixed positive phrase plan");
    phrase::FrameWork scalar_work{}, cpu_work{};
    const auto scalar = phrase::encode_scalar_candidate(source, plan, cutoff, source.size(), kFrame, &scalar_work);
    const auto cpu = phrase::encode_cpu_candidate(source, plan, cutoff, source.size(), kFrame, &cpu_work);
    require(scalar && cpu && *scalar == *cpu && scalar_work.raw_lane_bytes == cpu_work.raw_lane_bytes &&
                scalar_work.selected_body_bytes == cpu_work.selected_body_bytes &&
                scalar_work.row_trials == cpu_work.row_trials && scalar_work.row_wins == cpu_work.row_wins,
            "complete original CPU/scalar frame equality");
    require(cpu->size() < source.size() && phrase::decode_frame(*cpu, kFrame.decode_budget) == source,
            "complete exact original private cold frame");
    auto encoded = std::size_t{0U};
    for (std::size_t i = 0U; i < phrase::kLaneCount; ++i)
        encoded += (*cpu)[phrase::kHeader + i * phrase::kDescriptor + 8U] == std::byte{1U} ? 1U : 0U;
    require(!expect_entropy || encoded != 0U, "actual entropy lane witness");
    std::cout << "F " << label << ' ' << source.size() << ' ' << plan.phrases.size() << ' ' << plan.raw_lane_price
              << ' ' << cutoff << ' ' << cpu->size() << ' ' << encoded << ' ';
    hex(*cpu);
    std::cout << '\n';
    return *cpu;
}
void update_crc(Bytes& wire) {
    require(wire.size() >= 4U, "authored mutation extent");
    const auto checksum = atom::crc(std::span(wire).first(wire.size() - 4U));
    for (unsigned b = 0U; b < 4U; ++b)
        wire[wire.size() - 4U + b] = static_cast<std::byte>((checksum >> (8U * b)) & 255U);
}
void set_u32(Bytes& wire, std::size_t pos, std::uint32_t value) {
    require(pos <= wire.size() && wire.size() - pos >= 4U, "authored mutation u32");
    for (unsigned b = 0U; b < 4U; ++b)
        wire[pos + b] = static_cast<std::byte>((value >> (8U * b)) & 255U);
}
template <class Mutation>
void refuse_frame(const Bytes& valid, Mutation mutate, std::size_t& refusals, bool terminal_update = true) {
    auto wire = valid;
    mutate(wire);
    if (terminal_update)
        update_crc(wire);
    refused([&] { (void)phrase::decode_frame(wire, kFrame.decode_budget); }, refusals);
}
}  // namespace

int main() {
    try {
        auto tiny = std::size_t{0U};
        for (std::size_t n = 1U; n <= 12U; ++n) {
            for (std::size_t mask = 0U; mask < (std::size_t{1U} << n); ++mask) {
                emit_tiny(n, mask);
                ++tiny;
            }
        }
        require(tiny == 8190U, "fixed exhaustive binary tiny census");

        // Exact per-effort graph budget and charge witness, no expensive
        // full-window discovery on a repeated synthetic source.
        const auto budget_source = periodic(1024U, 1U);
        for (std::size_t i = 0U; i <= phrase::kEfforts.size(); ++i) {
            const auto effort = i < phrase::kEfforts.size() ? phrase::kEfforts[i] : phrase::kHighNeutron;
            const auto graph =
                phrase::discover(budget_source, effort, discovery_admission(budget_source.size(), effort));
            const auto& row = graph.rows[1];
            std::cout << "G " << i << ' ' << graph.work.candidates << ' ' << graph.work.comparisons << ' '
                      << row.distance << ' ' << row.length << ' ' << row.candidates_examined << ' '
                      << row.bytes_compared << '\n';
        }

        // Maximum match/distance and exact varint boundary cases use only one
        // explicitly admitted prior match, avoiding artificial quadratic search.
        auto boundaries = std::size_t{0U};
        for (const auto n : {127U, 128U, 16383U, 16384U, 65536U}) {
            const auto source = periodic(n, 1U);
            const std::vector<Match> none(n);
            const auto plan = phrase::minimum_raw_lane_plan(source, none, kParse);
            const auto lanes = phrase::pack_raw_lanes(source, plan, kPack);
            require(plan.phrases.empty() && lanes[0].size() == phrase::varint_size(n) &&
                        phrase::decode_raw_lanes(n, 0U, lanes, n) == source,
                    "exact canonical literal-run boundary");
            ++boundaries;
        }
        // The largest realizable distance in a 64 KiB window is N-4
        // because a legal match must still leave its complete four bytes.
        const auto far_source = periodic(65536U, 1U);
        const Plan far_plan{{Phrase{65532U, 65532U, 4U}}, 65540U, 0U, 0U};
        const auto far_lanes = phrase::pack_raw_lanes(far_source, far_plan, kPack);
        require(far_lanes[1] == Bytes{std::byte{0xfbU}, std::byte{0xffU}} &&
                    phrase::decode_raw_lanes(far_source.size(), 1U, far_lanes, far_source.size()) == far_source,
                "maximum realizable prior match distance and minimum match length");
        ++boundaries;
        const auto raw_source = periodic(256U, 1U);
        const auto raw_graph = one_graph(raw_source.size(), 1U, 1U, 255U);
        const auto raw = test_frame("raw", raw_source, raw_graph, 1U, false);
        require(raw.size() == 83U, "exact raw positive private frame geometry");
        const auto max_source = periodic(65536U, 1U);
        const auto max_graph = one_graph(max_source.size(), 1U, 1U, 65535U);
        (void)test_frame("max", max_source, max_graph, 1U, false);
        const auto period_source = periodic(4096U, 3U);
        const auto period_graph = one_graph(period_source.size(), 3U, 3U, 4093U);
        (void)test_frame("period", period_source, period_graph, 1U, false);
        const auto entropy_source = periodic(4096U, 1U);
        std::vector<Match> repeated(entropy_source.size());
        for (std::size_t pos = 1U; pos + 15U <= repeated.size(); pos += 16U) {
            repeated[pos].distance = 1U;
            repeated[pos].length = 15U;
        }
        const auto encoded = test_frame("entropy", entropy_source, repeated, 30U, true);
        const auto raw_plan = phrase::minimum_raw_lane_plan(raw_source, raw_graph, kParse);
        require(!phrase::encode_cpu_candidate(raw_source, raw_plan, 1U, raw.size(), kFrame),
                "complete tie retains incumbent");
        require(!phrase::encode_cpu_candidate(raw_source, raw_plan, 1U, phrase::kFixed, kFrame),
                "header-only bound refuses before lane trial");

        auto refusals = std::size_t{0U};
        refused(
            [&] {
                (void)phrase::discover(std::span<const std::byte>{}, phrase::kHighNeutron,
                                       {1U * kMiB, 999999U, 999999U});
            },
            refusals);
        refused([&] { (void)phrase::discover(raw_source, phrase::Effort{1U, 193U}, {1U * kMiB, 999999U, 999999U}); },
                refusals);
        refused([&] { (void)phrase::minimum_raw_lane_plan(raw_source, std::span(raw_graph).first(255U), kParse); },
                refusals);
        auto no_decode = kFrame;
        no_decode.decode_budget = 0U;
        refused([&] { (void)phrase::encode_cpu_candidate(raw_source, raw_plan, 1U, raw_source.size(), no_decode); },
                refusals);
        auto invalid_graph = raw_graph;
        invalid_graph[1].distance = 0U;
        refused([&] { (void)phrase::minimum_raw_lane_plan(raw_source, invalid_graph, kParse); }, refusals);
        invalid_graph = raw_graph;
        invalid_graph[1].length = 3U;
        refused([&] { (void)phrase::minimum_raw_lane_plan(raw_source, invalid_graph, kParse); }, refusals);
        invalid_graph = raw_graph;
        invalid_graph[0].distance = 1U;
        refused([&] { (void)phrase::minimum_raw_lane_plan(raw_source, invalid_graph, kParse); }, refusals);
        auto different = raw_source;
        different[2] = std::byte{'Z'};
        refused([&] { (void)phrase::minimum_raw_lane_plan(different, raw_graph, kParse); }, refusals);
        refused([&] { (void)phrase::minimum_raw_lane_plan(raw_source, raw_graph, {0U, 65536U}); }, refusals);
        refused([&] { (void)phrase::minimum_raw_lane_plan(raw_source, raw_graph, {1U * kMiB, 254U}); }, refusals);
        refused([&] { (void)phrase::discover(raw_source, phrase::kHighNeutron, {0U, 999999U, 999999U}); }, refusals);
        refused([&] { (void)phrase::discover(raw_source, phrase::kHighNeutron, {1U * kMiB, 0U, 999999U}); }, refusals);
        refused([&] { (void)phrase::discover(raw_source, phrase::kHighNeutron, {1U * kMiB, 999999U, 0U}); }, refusals);

        auto invalid_lanes = phrase::pack_raw_lanes(raw_source, raw_plan, kPack);
        invalid_lanes[0][0] = std::byte{0x81U};  // Overlong literal run.
        refused([&] { (void)phrase::decode_raw_lanes(256U, 1U, invalid_lanes, 256U); }, refusals);
        invalid_lanes = phrase::pack_raw_lanes(raw_source, raw_plan, kPack);
        invalid_lanes[1][0] = invalid_lanes[1][1] = std::byte{0xffU};
        refused([&] { (void)phrase::decode_raw_lanes(256U, 1U, invalid_lanes, 256U); }, refusals);
        invalid_lanes = phrase::pack_raw_lanes(raw_source, raw_plan, kPack);
        invalid_lanes[3].push_back(std::byte{'A'});
        refused([&] { (void)phrase::decode_raw_lanes(256U, 1U, invalid_lanes, 256U); }, refusals);

        refuse_frame(raw, [](Bytes& b) { b.back() ^= std::byte{1U}; }, refusals, false);
        refuse_frame(raw, [](Bytes& b) { b[0] ^= std::byte{1U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { set_u32(b, 20U, 1U); }, refusals);
        refuse_frame(raw, [](Bytes& b) { set_u32(b, 12U, 0xffffffffU); }, refusals);
        refuse_frame(raw, [](Bytes& b) { set_u32(b, 8U, static_cast<std::uint32_t>(b.size())); }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[phrase::kHeader + 11U] = std::byte{1U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[phrase::kHeader + 8U] = std::byte{2U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[phrase::kHeader + 9U] = std::byte{0U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { set_u32(b, phrase::kHeader + 4U, 0xffffffffU); }, refusals);
        constexpr auto payload = phrase::kHeader + phrase::kLaneCount * phrase::kDescriptor;
        refuse_frame(raw, [](Bytes& b) { b[payload] = std::byte{0x81U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[payload + 2U] = b[payload + 3U] = std::byte{0xffU}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[payload + 4U] = b[payload + 5U] = std::byte{0xffU}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[payload + 6U] ^= std::byte{1U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b[16U] ^= std::byte{1U}; }, refusals);
        refuse_frame(raw, [](Bytes& b) { b.insert(b.end() - 4, std::byte{0U}); }, refusals);
        refuse_frame(raw, [](Bytes& b) { b.pop_back(); }, refusals, false);

        auto entropy_role = phrase::kLaneCount;
        auto entropy_offset = payload;
        for (std::size_t i = 0U; i < phrase::kLaneCount; ++i) {
            const auto at = phrase::kHeader + i * phrase::kDescriptor;
            if (encoded[at + 8U] == std::byte{1U}) {
                entropy_role = i;
                break;
            }
            entropy_offset += atom::get(encoded, at + 4U, 4U);
        }
        require(entropy_role < phrase::kLaneCount && entropy_offset < encoded.size() - phrase::kTerminal,
                "encoded positive lane role");
        refuse_frame(
            encoded,
            [entropy_role](Bytes& b) {
                const auto at = phrase::kHeader + entropy_role * phrase::kDescriptor + 9U;
                const auto old = atom::get(b, at, 2U);
                b[at] = static_cast<std::byte>((old + 1U) % 30U);
                b[at + 1U] = std::byte{0U};
            },
            refusals);
        refuse_frame(encoded, [entropy_offset](Bytes& b) { b[entropy_offset] = std::byte{0U}; }, refusals);
        refused([&] { (void)phrase::decode_frame(raw, 0U); }, refusals);

        require(refusals == 35U && boundaries == 6U, "fixed authored controls");
        std::cout << "FLITZ_PRIVATE_SELF_PHRASE_TINY_R1 patterns=8190 effort_graphs=10 boundaries=6"
                     " frames=4 tie=2 refusals=35 exact=YES writer=NO native_gpu=NO\n";
        std::cout.flush();
        require(static_cast<bool>(std::cout), "whole tiny observation");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "private self-phrase tiny: " << error.what() << '\n';
        return 1;
    }
}

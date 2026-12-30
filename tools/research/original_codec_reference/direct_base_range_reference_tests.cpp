#include "direct_base_range_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

// Standalone portable exact research fixture. Binary stdout retains every
// directed complete frame for independent host-side oracle comparison.
namespace {
namespace range = flitzzip::research::direct_base_range;
namespace atom = flitzzip::research::direct_atom;
namespace gap = flitzzip::research::direct_atom_gap;
using Bytes = atom::Bytes;
using Pair = atom::Pair;
void require(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
template <typename Action> void rejected(Action action, std::string_view expected, std::uint32_t& count) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()) == expected, "range wrong refusal");
        ++count;
        return;
    }
    throw std::runtime_error("range expected refusal");
}
void bytes(Bytes& out, std::string_view text) {
    for (char ch : text)
        out.push_back(static_cast<std::byte>(static_cast<unsigned char>(ch)));
}
void edit(Bytes& out, std::size_t at, std::size_t width, std::uint32_t value) {
    require((width == 2U || width == 4U) && at <= out.size() && width <= out.size() - at, "range fixture edit extent");
    for (std::size_t i = 0U; i < width; ++i)
        out[at + i] = static_cast<std::byte>((value >> (8U * i)) & 255U);
}
void seal(Bytes& out) {
    edit(out, 8U, 4U, static_cast<std::uint32_t>(out.size()));
    edit(out, 16U, 4U, range::frame_crc(out));
}
Bytes random_bytes(std::size_t size) {
    Bytes out(size);
    std::uint32_t state = 0x9e3779b9U;
    for (auto& b : out) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        b = static_cast<std::byte>(state & 255U);
    }
    return out;
}
std::size_t brute_lce(std::span<const std::byte> source, std::span<const std::byte> target, std::size_t i,
                      std::size_t j) {
    std::size_t n = 0U;
    while (n < source.size() - i && n < target.size() - j && source[i + n] == target[j + n])
        ++n;
    return n;
}
std::vector<std::size_t> brute_max(const Pair& pair) {
    std::vector<std::size_t> result(pair[1].size());
    for (std::size_t j = 0U; j < pair[1].size(); ++j)
        for (std::size_t i = 0U; i < pair[0].size(); ++i)
            result[j] = std::max(result[j], brute_lce(pair[0], pair[1], i, j));
    return result;
}
struct Brute {
    std::size_t gain = 0U;
    std::vector<std::pair<std::size_t, std::size_t>> tokens;
};
bool earlier(const Brute& a, const Brute& b) {
    if (a.gain != b.gain)
        return a.gain > b.gain;
    for (std::size_t i = 0U; i < std::min(a.tokens.size(), b.tokens.size()); ++i) {
        if (a.tokens[i].first != b.tokens[i].first)
            return a.tokens[i].first < b.tokens[i].first;
        if (a.tokens[i].second != b.tokens[i].second)
            return a.tokens[i].second > b.tokens[i].second;
    }
    return a.tokens.size() < b.tokens.size();
}
// Independent tiny exhaustive first-token search only in the fixture, never
// the production matcher or decoder. Cases are bounded by 20 source bytes.
void brute_paths(const std::vector<std::size_t>& max, std::size_t at, Brute current, Brute& best) {
    if (earlier(current, best))
        best = current;
    for (std::size_t start = at; start < max.size(); ++start) {
        for (std::size_t length = 8U; length <= max[start]; ++length) {
            auto trial = current;
            trial.gain += length - 6U;
            trial.tokens.emplace_back(start, length);
            brute_paths(max, start + length, std::move(trial), best);
        }
    }
}
void prove_max(const Pair& pair, const std::vector<std::size_t>& expected) {
    const auto actual = range::discover(pair[0], pair[1]);
    require(actual.size() == expected.size(), "range complete discovery extent");
    for (std::size_t i = 0U; i < actual.size(); ++i) {
        require(actual[i].length == expected[i], "range exact maximal suffix length");
        if (actual[i].length != 0U)
            require(brute_lce(pair[0], pair[1], actual[i].offset, i) == expected[i], "range representative bytes");
    }
}
void prove_plan(const Pair& pair) {
    const auto max = brute_max(pair);
    Brute expected{};
    brute_paths(max, 0U, {}, expected);
    const auto actual = range::plan(pair[0], pair[1]);
    require(actual.savings == expected.gain && actual.tokens.size() == expected.tokens.size(),
            "range exact raw optimum");
    for (std::size_t i = 0U; i < actual.tokens.size(); ++i) {
        const auto& t = actual.tokens[i];
        require(t.target == expected.tokens[i].first && t.length == expected.tokens[i].second &&
                    brute_lce(pair[0], pair[1], t.base, t.target) >= t.length,
                "range exact raw tie geometry");
    }
}
constexpr std::array<std::size_t, 12U> kSizes{96U, 94U, 94U, 65606U, 65613U, 65612U, 89U, 8256U, 96U, 96U, 198U, 639U};
}  // namespace

int main() {
    std::vector<Bytes> binary{Bytes{}};
    for (unsigned n = 1U; n <= 6U; ++n) {
        for (unsigned v = 0U; v < (1U << n); ++v) {
            Bytes source(n);
            for (unsigned i = 0U; i < n; ++i)
                source[i] = static_cast<std::byte>((v >> i) & 1U);
            binary.push_back(std::move(source));
        }
    }
    std::uint32_t max_cases = 0U, plan_cases = 0U;
    for (const auto& a : binary)
        for (const auto& b : binary) {
            const Pair pair{a, b};
            prove_max(pair, brute_max(pair));
            ++max_cases;
        }
    std::array<Bytes, 16U> tiny_patterns;
    for (std::size_t g = 0U; g < tiny_patterns.size(); ++g) {
        auto& pattern = tiny_patterns[g];
        for (std::size_t i = 0U; i < 12U + g % 9U; ++i)
            pattern.push_back(static_cast<std::byte>((g >> (i % 4U)) & 1U));
    }
    for (const auto& a : tiny_patterns)
        for (const auto& b : tiny_patterns) {
            const Pair pair{a, b};
            prove_plan(pair);
            ++plan_cases;
        }
    require(max_cases == 16129U && plan_cases == 256U, "range complete tiny cases");

    Pair greedy;
    for (unsigned i = 0U; i < 8U; ++i)
        greedy[0].push_back(static_cast<std::byte>(i));
    greedy[0].push_back(std::byte{255});
    for (unsigned i = 1U; i <= 16U; ++i)
        greedy[0].push_back(static_cast<std::byte>(i));
    for (unsigned i = 0U; i <= 16U; ++i)
        greedy[1].push_back(static_cast<std::byte>(i));
    const auto planned = range::plan(greedy[0], greedy[1]);
    require(planned.savings == 10U && planned.tokens == std::vector<range::Token>{{1U, 9U, 16U}} &&
                planned.literal == Bytes{std::byte{0}},
            "range real variable-prefix optimum");
    const auto greedy_one = range::candidate(greedy, 1U), greedy_two = range::candidate(greedy, 2U);
    const auto greedy_best = range::encode(greedy), greedy_prior = gap::encode(greedy, 5U),
               greedy_chosen = range::choose(greedy, 5U);
    require(greedy_one.size() == 96U && atom::get(greedy_one, 32U, 4U) == 25U && atom::get(greedy_one, 52U, 4U) == 7U &&
                atom::get(greedy_one, 56U, 4U) == 0U && greedy_two.size() == 94U && greedy_best == greedy_two &&
                greedy_prior.size() == 94U && greedy_chosen == greedy_prior && greedy_chosen != greedy_best,
            "range full directions and old tie");
    require(range::decode(greedy_one) == greedy && range::decode(greedy_two) == greedy &&
                range::decode_chosen(greedy_chosen) == greedy,
            "range directional restored bytes");

    Bytes receipt;
    receipt.reserve(206617U);
    bytes(receipt, "FZRTEST1");
    atom::put(receipt, 12U, 4U);
    std::size_t receipt_id = 0U;
    const auto record = [&](const Bytes& wire, const Pair& pair) {
        require(receipt_id < kSizes.size() && wire.size() == kSizes[receipt_id] && range::decode_chosen(wire) == pair,
                "range complete directed frame");
        atom::put(receipt, static_cast<std::uint32_t>(receipt_id), 4U);
        atom::put(receipt, static_cast<std::uint32_t>(wire.size()), 4U);
        atom::append(receipt, wire);
        ++receipt_id;
    };
    record(greedy_one, greedy);
    record(greedy_two, greedy);
    record(greedy_chosen, greedy);
    const auto maximum = random_bytes(range::kMax);
    const Pair identity_pair{maximum, maximum};
    const auto identity = range::candidate(identity_pair, 1U);
    require(atom::get(identity, 48U, 4U) == 1U && atom::get(identity, 20U, 4U) == 6U &&
                atom::get(identity, identity.size() - 2U, 2U) == 65535U,
            "range maximum length minus one");
    record(identity, identity_pair);
    Pair shifted{maximum, Bytes{std::byte{250}, std::byte{251}, std::byte{252}, std::byte{253}, std::byte{254},
                                std::byte{255}, std::byte{1}}};
    shifted[1].insert(shifted[1].end(), maximum.begin(), maximum.end() - 7);
    const auto shifted_wire = range::candidate(shifted, 1U);
    require(atom::get(shifted_wire, 20U, 4U) == 13U, "range shifted logical body");
    record(shifted_wire, shifted);
    Pair reorder{maximum, Bytes(maximum.begin() + 32768, maximum.end())};
    reorder[1].insert(reorder[1].end(), maximum.begin(), maximum.begin() + 32768);
    const auto reordered = range::candidate(reorder, 1U);
    require(atom::get(reordered, 32U, 4U) == range::kMax && atom::get(reordered, 48U, 4U) == 2U &&
                atom::get(reordered, 52U, 4U) == 12U && atom::get(reordered, 56U, 4U) == 0U &&
                atom::get(reordered, 20U, 4U) == 12U,
            "range reordered disjoint targets");
    record(reordered, reorder);
    const Pair uniform{Bytes(4096U, std::byte{0}), Bytes(4096U, std::byte{0})};
    const auto uniform_wire = range::candidate(uniform, 1U);
    require(atom::get(uniform_wire, 36U, 4U) == 1U && atom::get(uniform_wire, 20U, 4U) == 6U,
            "range actual coded independent base");
    record(uniform_wire, uniform);
    Pair unrelated{Bytes(maximum.begin(), maximum.begin() + 4096), Bytes(4096U)};
    for (std::size_t i = 0U; i < unrelated[1].size(); ++i)
        unrelated[1][i] = static_cast<std::byte>((std::to_integer<unsigned>(unrelated[0][i]) + 1U) & 255U);
    require(range::candidate(unrelated, 1U).empty(), "range no matches no owner");
    record(range::candidate(unrelated, 0U), unrelated);
    const Pair empty_target{Bytes(maximum.begin(), maximum.begin() + 32), Bytes{}};
    const Pair empty_base{Bytes{}, Bytes(maximum.begin(), maximum.begin() + 32)};
    require(range::candidate(empty_target, 1U).empty() && range::candidate(empty_base, 1U).empty(),
            "range empty direct roles");
    record(range::candidate(empty_target, 0U), empty_target);
    record(range::candidate(empty_base, 0U), empty_base);
    const Pair small{Bytes(maximum.begin(), maximum.begin() + 128), Bytes(maximum.begin(), maximum.begin() + 128)};
    const auto small_prior = gap::encode(small, 5U), small_chosen = range::choose(small, 5U);
    require(small_prior.size() == 260U && small_chosen.size() == 198U &&
                std::equal(range::kMagic.begin(), range::kMagic.end(), small_chosen.begin()),
            "range strict prior winner");
    record(small_chosen, small);

    Pair repeated_target{Bytes{std::byte{0}, std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5},
                               std::byte{6}, std::byte{7}},
                         Bytes{}};
    for (std::size_t i = 0U; i < 128U; ++i) {
        atom::append(repeated_target[1], repeated_target[0]);
        repeated_target[1].insert(repeated_target[1].end(), 8U, std::byte{255});
    }
    const auto target_coded = range::candidate(repeated_target, 1U);
    require(atom::get(target_coded, 48U, 4U) == 128U && atom::get(target_coded, 20U, 4U) == 1792U &&
                atom::get(target_coded, 52U, 4U) == 567U && atom::get(target_coded, 56U, 4U) == 1U,
            "range actual coded variable logical target");
    record(target_coded, repeated_target);

    std::uint32_t refusals = 0U;
    auto wrong = greedy_one;
    edit(wrong, 12U, 4U, 3U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range owner", refusals);
    wrong = greedy_one;
    edit(wrong, 20U, 4U, 0U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range owner", refusals);
    wrong = greedy_one;
    edit(wrong, 48U, 4U, 0U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range row shape", refusals);
    wrong = greedy_one;
    edit(wrong, 20U, 4U, 18U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range row shape", refusals);
    wrong = range::candidate(greedy, 0U);
    edit(wrong, 20U, 4U, 1U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range owner", refusals);
    const auto direct_at = atom::kFixed + 25U;
    wrong = greedy_one;
    edit(wrong, direct_at + 4U, 2U, 6U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range coordinate", refusals);
    wrong = greedy_one;
    edit(wrong, direct_at + 2U, 2U, 65535U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range coordinate", refusals);
    wrong = greedy_one;
    edit(wrong, direct_at, 2U, 16U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range coordinate", refusals);
    wrong = reordered;
    edit(wrong, atom::kFixed + range::kMax + 6U, 2U, 0U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range coordinate", refusals);
    wrong = greedy_one;
    wrong.push_back(std::byte{0});
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range complete extent", refusals);
    wrong = greedy_one;
    wrong[16U] ^= std::byte{1};
    rejected([&] { (void)range::decode(wrong); }, "range frame", refusals);
    wrong = greedy_one;
    edit(wrong, 60U, 4U, 0U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range restored bytes", refusals);
    wrong = greedy_one;
    edit(wrong, 40U, 4U, 0U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range base bytes", refusals);
    wrong = greedy_one;
    edit(wrong, 20U, 4U, 6U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "atom raw extent", refusals);
    wrong = greedy_one;
    edit(wrong, direct_at + 4U, 2U, 14U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range literal coverage", refusals);
    wrong = greedy_one;
    edit(wrong, 12U, 4U, 0U);
    edit(wrong, 20U, 4U, 0U);
    seal(wrong);
    rejected([&] { (void)range::decode(wrong); }, "range row shape", refusals);
    rejected([&] { (void)range::decode(greedy_prior); }, "range frame", refusals);
    require(receipt_id == 12U && refusals == 17U, "range complete test inventory");
    bytes(receipt, "FZRDONE1");
    atom::put(receipt, max_cases, 4U);
    atom::put(receipt, plan_cases, 4U);
    atom::put(receipt, refusals, 4U);
    require(receipt.size() == 206617U, "range complete receipt size");
    require(std::fwrite(receipt.data(), 1U, receipt.size(), stdout) == receipt.size() && std::fflush(stdout) == 0,
            "range binary receipt output");
}

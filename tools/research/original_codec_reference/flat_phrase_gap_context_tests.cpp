#include "flat_phrase_gap_context.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace phrase = flitzzip::research::flat_phrase_pool;
namespace gap = flitzzip::research::flat_phrase_gap_context;
namespace context = flitzzip::research::direct_context;
namespace entropy = flitzzip::research::rans_reference;
using phrase::Bytes;
using phrase::Pair;
using phrase::Pool;
using phrase::Token;
using phrase::Work;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
Bytes arithmetic(unsigned first, unsigned step, std::size_t n) {
    Bytes out;
    for (std::size_t i = 0U; i < n; ++i)
        out.push_back(static_cast<std::byte>((first + step * i) & 255U));
    return out;
}
void byte(Bytes& out, unsigned value) {
    out.push_back(static_cast<std::byte>(value & 255U));
}
Bytes binary_phrase(std::string_view text) {
    Bytes out;
    for (const auto ch : text)
        out.insert(out.end(), 4U, ch == '0' ? std::byte{0} : std::byte{1});
    return out;
}
struct Example {
    Pair pair;
    Pool pool;
};
std::array<Example, 12U> examples() {
    const auto a = arithmetic(3U, 17U, 32U);
    const auto b = arithmetic(129U, 29U, 32U);
    const auto c = arithmetic(210U, 13U, 32U);
    std::array<Example, 12U> result{};
    result[0U].pool = {a, b};
    for (std::size_t member = 0U; member < 2U; ++member)
        for (unsigned j = 0U; j < 32U; ++j) {
            phrase::append(result[0U].pair[member], a);
            byte(result[0U].pair[member], 255U);
            byte(result[0U].pair[member], j);
            phrase::append(result[0U].pair[member], b);
            byte(result[0U].pair[member], 254U);
            byte(result[0U].pair[member], j ^ static_cast<unsigned>(member));
        }
    const auto p8 = arithmetic(48U, 1U, 8U);
    const auto p12 = arithmetic(48U, 1U, 12U);
    result[1U].pool = {p8, p12};
    for (std::size_t member = 0U; member < 2U; ++member)
        for (unsigned j = 0U; j < 5U; ++j) {
            phrase::append(result[1U].pair[member], p8);
            byte(result[1U].pair[member], 224U);
            byte(result[1U].pair[member], j);
            phrase::append(result[1U].pair[member], p12);
            byte(result[1U].pair[member], 225U);
        }
    result[2U].pool = {a, b, c};
    result[2U].pair = {a, a};
    phrase::append(result[2U].pair[0U], b);
    phrase::append(result[2U].pair[0U], a);
    result[3U].pool = {p8};
    for (std::size_t j = 0U; j < 8192U; ++j)
        phrase::append(result[3U].pair[0U], p8);
    for (unsigned id = 0U; id < 256U; ++id) {
        Bytes p{std::byte{0xa5}, static_cast<std::byte>(id)};
        for (unsigned i = 2U; i < 64U; ++i)
            byte(p, (id * 17U + i * 11U) % 129U + 1U);
        result[4U].pool.push_back(std::move(p));
    }
    for (std::size_t id = 0U; id < 256U; ++id) {
        phrase::append(result[4U].pair[0U], result[4U].pool[id]);
        phrase::append(result[4U].pair[1U], result[4U].pool[255U - id]);
    }
    result[5U].pool = {Bytes(8U, std::byte{'a'})};
    result[5U].pair = {Bytes(9U, std::byte{'a'}), Bytes(9U, std::byte{'a'})};
    result[6U].pool = {binary_phrase("00"), binary_phrase("010")};
    result[6U].pair = {binary_phrase("0010"), binary_phrase("0010")};
    result[7U].pool = {a, b, c};
    std::uint32_t state = 0xc001d00dU;
    for (std::size_t member = 0U; member < 2U; ++member)
        for (std::size_t j = 0U; j < (member == 0U ? 4097U : 8191U); ++j) {
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            byte(result[7U].pair[member], state & 255U);
        }
    result[8U].pair = {a, a};
    result[9U].pool = {a};
    // Exact maximum legal preceding literal gap; second member closes the shared use floor.
    result[10U].pool = {p8};
    result[10U].pair[0U] = Bytes(65528U, std::byte{236});
    phrase::append(result[10U].pair[0U], p8);
    result[10U].pair[1U] = p8;
    // One 12-byte phrase versus two 8-byte phrases: fixed cost4 ties,
    // literal-first keeps the middle; cost3 strictly chooses two.
    const auto cross = arithmetic(0U, 1U, 16U);
    result[11U].pool = {Bytes(cross.begin(), cross.begin() + 8), Bytes(cross.begin() + 2, cross.begin() + 14),
                        Bytes(cross.begin() + 8, cross.end())};
    for (unsigned member = 0U; member < 2U; ++member)
        for (unsigned j = 0U; j < 20U; ++j) {
            phrase::append(result[11U].pair[member], cross);
            byte(result[11U].pair[member], 160U + (j ^ member));
        }
    return result;
}
bool fits(std::span<const std::byte> source, std::size_t start, const Bytes& p) {
    return p.size() <= source.size() - start &&
           std::equal(p.begin(), p.end(), source.begin() + static_cast<std::ptrdiff_t>(start));
}
struct Tiny {
    std::uint64_t cases{}, nodes{}, ties{}, savings{}, greedy_worse{};
};
Tiny exhaustive(unsigned token_cost, std::vector<std::vector<Token>>& paths) {
    const Pool dictionary{binary_phrase("00"), binary_phrase("01"),  binary_phrase("010"),
                          binary_phrase("10"), binary_phrase("101"), binary_phrase("11")};
    Tiny result;
    for (unsigned length = 0U; length <= 6U; ++length)
        for (unsigned bits = 0U; bits < (1U << length); ++bits) {
            Bytes source;
            for (unsigned i = 0U; i < length; ++i)
                source.insert(source.end(), 4U, static_cast<std::byte>((bits >> (length - 1U - i)) & 1U));
            for (unsigned mask = 1U; mask < 64U; ++mask) {
                Pool pool;
                for (std::size_t i = 0U; i < dictionary.size(); ++i)
                    if ((mask & (1U << i)) != 0U)
                        pool.push_back(dictionary[i]);
                std::vector<Token> path, best;
                std::size_t price = source.size() + 1U, equal = 0U;
                std::function<void(std::size_t, std::size_t)> enumerate = [&](std::size_t start, std::size_t cost) {
                    ++result.nodes;
                    if (start == source.size()) {
                        if (cost < price) {
                            price = cost;
                            best = path;
                            equal = 1U;
                        } else if (cost == price) {
                            ++equal;
                        }
                        return;
                    }
                    enumerate(start + 1U, cost + 1U);
                    for (std::size_t id = 0U; id < pool.size(); ++id)
                        if (fits(source, start, pool[id])) {
                            path.push_back({static_cast<std::uint16_t>(start), static_cast<std::uint16_t>(id)});
                            enumerate(start + pool[id].size(), cost + token_cost);
                            path.pop_back();
                        }
                };
                enumerate(0U, 0U);
                Bytes literal;
                std::size_t prior = 0U;
                for (const auto token : best) {
                    phrase::append(literal, std::span(source).subspan(prior, token.target - prior));
                    prior = token.target + pool[token.id].size();
                }
                phrase::append(literal, std::span(source).subspan(prior));
                const auto actual = token_cost == 4U
                                        ? phrase::plan_fixed(source, pool)
                                        : gap::detail::gap_plan(source, pool, phrase::detail::Trie(pool), nullptr);
                require(actual.price == price && actual.tokens == best && actual.literal == literal,
                        "fixed-pool exhaustive parse");
                paths.push_back(actual.tokens);
                std::size_t greedy = 0U;
                for (std::size_t i = 0U; i < source.size();) {
                    std::size_t longest = 0U;
                    for (const auto& p : pool)
                        if (fits(source, i, p))
                            longest = std::max(longest, p.size());
                    i += longest > 0U ? longest : 1U;
                    greedy += longest > 0U ? token_cost : 1U;
                }
                ++result.cases;
                result.ties += equal > 1U ? 1U : 0U;
                result.savings += price < source.size() ? 1U : 0U;
                result.greedy_worse += greedy > price ? 1U : 0U;
            }
        }
    return result;
}
void set(Bytes& frame, std::size_t offset, std::uint32_t value, unsigned width) {
    require(offset <= frame.size() && width <= frame.size() - offset, "fixture field extent");
    for (unsigned i = 0U; i < width; ++i)
        frame[offset + i] = static_cast<std::byte>((value >> (8U * i)) & 255U);
}
void resign(Bytes& frame) {
    require(frame.size() >= 4U, "fixture checksum extent");
    set(frame, frame.size() - 4U, phrase::crc(std::span(frame).first(frame.size() - 4U)), 4U);
}
void expect_refusal(const std::function<void()>& test, std::string_view expected) {
    try {
        test();
    } catch (const std::runtime_error& error) {
        require(error.what() == expected, "incorrect refusal");
        return;
    }
    throw std::runtime_error("missing refusal");
}

bool magic(std::span<const std::byte> value, const std::array<std::byte, 8U>& marker) {
    return value.size() >= marker.size() && std::equal(marker.begin(), marker.end(), value.begin());
}
Pair decode_any(const Bytes& wire) {
    if (magic(wire, context::kMagic))
        return context::decode(wire);
    if (magic(wire, phrase::kMagic))
        return phrase::decode(wire);
    if (magic(wire, gap::kMagic))
        return gap::decode(wire);
    throw std::runtime_error("unknown fixture grammar");
}
using Offers = std::array<std::optional<Bytes>, 10U>;
struct Subject {
    gap::Frames prior, selected;
    std::optional<Bytes> old;
    std::array<Offers, 2U> direct;
    gap::Work work{};
};
Subject evaluate(const Example& e) {
    Subject out;
    for (unsigned level = 0U; level < 10U; ++level) {
        out.prior[level] = context::encode(e.pair, level);
        require(context::decode(out.prior[level]) == e.pair, "context complete decode");
        if (level != 0U)
            require(out.prior[level].size() <= out.prior[level - 1U].size(), "context monotone");
    }
    out.old = phrase::encode(e.pair, e.pool);
    if (out.old)
        require(phrase::decode(*out.old) == e.pair, "old phrase complete decode");
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned level = 0U; level < 10U; ++level) {
            out.direct[p][level] = gap::candidate(e.pair, e.pool, 4U - p, level);
            if (out.direct[p][level]) {
                require(gap::decode(*out.direct[p][level]) == e.pair, "direct gap complete decode");
                if (level != 0U)
                    require(out.direct[p][level - 1U] &&
                                out.direct[p][level]->size() <= out.direct[p][level - 1U]->size(),
                            "direct monotone");
            }
        }
    }
    out.selected = gap::offer_all(e.pair, e.pool, out.prior, &out.work);
    require(out.selected[0U] == out.prior[0U], "exact level zero");
    for (std::size_t l = 1U; l < out.selected.size(); ++l) {
        Bytes best = out.selected[l - 1U];
        const auto keep = [&best](const Bytes& frame) {
            if (frame.size() < best.size())
                best = frame;
        };
        keep(out.prior[l]);
        if (out.old)
            keep(*out.old);
        for (const auto& arm : out.direct)
            if (arm[l])
                keep(*arm[l]);
        require(out.selected[l] == best && decode_any(out.selected[l]) == e.pair, "whole earlier incumbent");
    }
    return out;
}
std::size_t token_start(const Bytes& raw, std::size_t member) {
    const auto start = gap::kHeader + phrase::get(raw, 20U, 4U);
    return member == 0U ? start : start + phrase::get(raw, 36U, 4U) + phrase::get(raw, 48U, 4U);
}
std::size_t negatives(const std::array<Example, 12U>& input, const std::array<Subject, 12U>& rows) {
    const auto& base = *rows[0U].direct[0U][0U];
    const auto& mixed = *rows[1U].direct[0U][0U];
    std::size_t count = 0U;
    const auto reject = [&](Bytes bytes, std::string_view reason, bool crc = true) {
        if (crc)
            resign(bytes);
        expect_refusal([&] { (void)gap::decode(bytes); }, reason);
        ++count;
    };
    const auto field = [&](std::size_t pos, std::uint32_t val, unsigned width, std::string_view reason) {
        auto bad = base;
        set(bad, pos, val, width);
        reject(std::move(bad), reason);
    };
    reject(Bytes(gap::kFixed - 1U), "phrase gap frame header", false);
    auto bad = base;
    bad[0U] ^= std::byte{1};
    reject(bad, "phrase gap frame header");
    field(8U, 93U, 2U, "phrase gap frame header");
    field(10U, 1U, 2U, "phrase gap frame header");
    bad = base;
    bad.back() ^= std::byte{1};
    reject(bad, "phrase gap frame checksum", false);
    field(12U, 0U, 4U, "phrase gap pool row");
    field(12U, 257U, 4U, "phrase gap pool row");
    field(16U, static_cast<std::uint32_t>(gap::kMaxPoolWire + 1U), 4U, "phrase gap pool row");
    field(16U, 19U, 4U, "phrase gap pool row");
    field(20U, 1U, 4U, "phrase gap stream extent");
    field(24U, 2U, 4U, "phrase gap stream extent");
    bad = base;
    set(bad, 24U, 1U, 4U);
    set(bad, 20U, 0U, 4U);
    reject(bad, "phrase gap stream extent");
    field(24U, 1U, 4U, "phrase gap stream extent");
    bad = base;
    bad.erase(bad.end() - 5);
    reject(bad, "phrase body extent");
    bad = base;
    bad.insert(bad.end() - 4, std::byte{0});
    reject(bad, "phrase gap body closure");
    field(28U, 65537U, 4U, "phrase gap member row");
    field(32U, phrase::get(base, 28U, 4U) / 8U + 1U, 4U, "phrase gap member row");
    field(44U, phrase::get(base, 28U, 4U) + 1U, 4U, "phrase gap member row");
    field(44U, phrase::get(base, 28U, 4U), 4U, "phrase gap member row");
    field(36U, 0U, 4U, "phrase gap stream extent");
    field(40U, 2U, 4U, "phrase gap stream extent");
    bad = base;
    set(bad, 40U, 1U, 4U);
    set(bad, 36U, 0U, 4U);
    reject(bad, "phrase gap stream extent");
    field(48U, 0U, 4U, "phrase gap stream extent");
    field(52U, 2U, 4U, "phrase gap stream extent");
    field(56U, phrase::get(base, 56U, 4U) ^ 1U, 4U, "phrase gap member checksum");
    field(gap::kHeader, 7U, 2U, "phrase gap pool geometry");
    field(gap::kHeader, 257U, 2U, "phrase gap pool geometry");
    bad = base;
    std::copy_n(bad.begin() + static_cast<std::ptrdiff_t>(gap::kHeader + 2U), 32U,
                bad.begin() + static_cast<std::ptrdiff_t>(gap::kHeader + 36U));
    reject(bad, "phrase gap pool order");
    bad = base;
    std::swap_ranges(bad.begin() + static_cast<std::ptrdiff_t>(gap::kHeader + 2U),
                     bad.begin() + static_cast<std::ptrdiff_t>(gap::kHeader + 34U),
                     bad.begin() + static_cast<std::ptrdiff_t>(gap::kHeader + 36U));
    reject(bad, "phrase gap pool order");
    bad = base;
    bad.insert(bad.begin() + static_cast<std::ptrdiff_t>(token_start(base, 0U)), std::byte{0});
    set(bad, 16U, phrase::get(base, 16U, 4U) + 1U, 4U);
    set(bad, 20U, phrase::get(base, 20U, 4U) + 1U, 4U);
    reject(bad, "phrase gap pool closure");
    field(token_start(base, 0U) + 2U, 255U, 1U, "phrase gap token id");
    field(token_start(base, 0U), 65535U, 2U, "phrase gap token geometry");
    field(token_start(base, 0U), phrase::get(base, 44U, 4U) + 1U, 2U, "phrase gap token geometry");
    bad = mixed;
    bool changed = false;
    for (std::size_t t = 0U; t < phrase::get(mixed, 32U, 4U); ++t) {
        const auto k = token_start(mixed, 0U) + t * 3U + 2U;
        if (bad[k] == std::byte{1}) {
            bad[k] = std::byte{0};
            changed = true;
            break;
        }
    }
    require(changed, "mixed token witness");
    reject(bad, "phrase gap literal coverage");
    bad = base;
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto row = 28U + member * 32U;
        for (std::size_t t = 0U; t < phrase::get(base, row + 4U, 4U); ++t)
            bad[token_start(base, member) + t * 3U + 2U] = std::byte{0};
    }
    reject(bad, "phrase gap pool usage");
    bad = base;
    bad[token_start(base, 0U) + phrase::get(base, 36U, 4U)] ^= std::byte{1};
    reject(bad, "phrase gap member checksum");
    reject(*rows[0U].old, "phrase gap frame header", false);
    expect_refusal([&] { (void)phrase::decode(base); }, "phrase frame header");
    ++count;
    const auto prepared = gap::detail::prepare(input[0U].pair, input[0U].pool, 4U, nullptr);
    require(prepared.has_value(), "coded refusal prepared");
    std::array<gap::detail::Choice, 5U> choices;
    std::array<const gap::detail::Choice*, 5U> views{};
    for (std::size_t k = 0U; k < choices.size(); ++k) {
        choices[k] = {prepared->streams[k], 0U};
        views[k] = &choices[k];
    }
    const auto outside = entropy::encode(prepared->streams[1U], {9U, 0U, 10U}, prepared->streams[1U].size());
    require(outside.has_value(), "actual outside-profile coded row");
    choices[1U] = {*outside, 1U};
    reject(gap::detail::wire(*prepared, views, nullptr), "context profile held", false);
    expect_refusal([&] { (void)gap::candidate(input[0U].pair, input[0U].pool, 4U, 10U); }, "phrase gap effort");
    ++count;
    expect_refusal([&] { (void)gap::candidate(input[0U].pair, input[0U].pool, 0U, 0U); }, "phrase gap parse price");
    ++count;
    auto over = input[0U].pair;
    over[0U].resize(gap::kMaxMember + 1U);
    expect_refusal([&] { (void)gap::candidate(over, input[0U].pool, 3U, 0U); }, "phrase gap member extent");
    ++count;
    auto invalid_prior = rows[0U].prior;
    invalid_prior[0U].clear();
    expect_refusal([&] { (void)gap::offer_all(input[0U].pair, input[0U].pool, invalid_prior); },
                   "phrase gap incumbent frontier");
    ++count;
    invalid_prior = rows[0U].prior;
    invalid_prior[1U].resize(invalid_prior[0U].size() + 1U);
    expect_refusal([&] { (void)gap::offer_all(input[0U].pair, input[0U].pool, invalid_prior); },
                   "phrase gap incumbent frontier");
    ++count;
    expect_refusal([&] { (void)gap::candidate(input[0U].pair, Pool{Bytes(7U)}, 3U, 0U); }, "phrase length");
    ++count;
    expect_refusal([&] { (void)gap::candidate(input[0U].pair, Pool{input[0U].pool[0U], input[0U].pool[0U]}, 3U, 0U); },
                   "phrase pool order");
    ++count;
    return count;
}
void u32(Bytes& packet, std::uint64_t value) {
    require(value <= UINT32_MAX, "evidence value width");
    phrase::put(packet, static_cast<std::uint32_t>(value), 4U);
}
void work_row(Bytes& packet, const Work& work) {
    for (const auto n : {work.passes, work.positions, work.options, work.emitted_tokens})
        u32(packet, n);
}
std::uint32_t enroll(std::vector<Bytes>& unique, const Bytes& wire) {
    require(!wire.empty(), "absent frame marker");
    const auto i = std::find(unique.begin(), unique.end(), wire);
    if (i != unique.end())
        return static_cast<std::uint32_t>(i - unique.begin());
    require(unique.size() < 41U, "complete candidate roster");
    unique.push_back(wire);
    return static_cast<std::uint32_t>(unique.size() - 1U);
}
void frame(Bytes& packet, const Bytes& wire) {
    u32(packet, wire.size());
    phrase::append(packet, wire);
}
}  // namespace
int main() {
    try {
        std::vector<std::vector<Token>> p4, p3;
        const auto t4 = exhaustive(4U, p4);
        const auto t3 = exhaustive(3U, p3);
        require(p4.size() == p3.size(), "tiny paired census");
        std::uint32_t different = 0U;
        for (std::size_t i = 0U; i < p4.size(); ++i)
            different += p4[i] != p3[i] ? 1U : 0U;
        const auto input = examples();
        std::array<Subject, 12U> rows{};
        for (std::size_t j = 0U; j < rows.size(); ++j) {
            rows[j] = evaluate(input[j]);
            const auto admitted = j < 7U || j >= 10U;
            require(rows[j].old.has_value() == admitted, "old cohort admission");
            for (const auto& arm : rows[j].direct)
                for (const auto& c : arm)
                    require(c.has_value() == admitted, "new cohort admission");
        }
        // Whole-frame tie at every effort remains earlier exact alternative.
        auto alternative = *rows[5U].direct[0U][0U];
        set(alternative, token_start(alternative, 0U), 0U, 2U);
        set(alternative, token_start(alternative, 1U), 0U, 2U);
        resign(alternative);
        require(alternative != *rows[5U].direct[0U][0U] && alternative.size() == rows[5U].direct[0U][0U]->size() &&
                    gap::decode(alternative) == input[5U].pair,
                "valid same-price alternative");
        gap::Frames incumbent;
        incumbent.fill(alternative);
        require(gap::offer_all(input[5U].pair, input[5U].pool, incumbent) == incumbent, "earlier whole tie");
        const auto larger = gap::candidate(input[0U].pair, Pool{input[0U].pool[0U]}, 3U, 0U);
        require(larger && larger->size() > rows[0U].direct[1U][0U]->size() && gap::decode(*larger) == input[0U].pair,
                "strict larger complete candidate");
        const auto rejected = negatives(input, rows);
        Bytes packet{std::byte{'F'}, std::byte{'Z'}, std::byte{'P'}, std::byte{'H'},
                     std::byte{'P'}, std::byte{'R'}, std::byte{'0'}, std::byte{'2'}};
        for (const auto& tiny : {t4, t3})
            for (const auto value : {tiny.cases, tiny.nodes, tiny.ties, tiny.savings, tiny.greedy_worse})
                u32(packet, value);
        u32(packet, different);
        u32(packet, rejected);
        u32(packet, rows.size());
        for (std::size_t j = 0U; j < rows.size(); ++j) {
            const auto& e = input[j];
            const auto& row = rows[j];
            u32(packet, j);
            u32(packet, e.pair[0U].size());
            u32(packet, e.pair[1U].size());
            u32(packet, e.pool.size());
            work_row(packet, row.work.prior_pool);
            for (const auto& w : row.work.parse)
                work_row(packet, w);
            for (const auto n : {row.work.profile_trials, row.work.row_wins, row.work.complete_frames})
                u32(packet, n);
            std::vector<Bytes> unique;
            std::vector<std::uint32_t> map;
            for (const auto& f : row.prior)
                map.push_back(enroll(unique, f));
            map.push_back(row.old ? enroll(unique, *row.old) : UINT32_MAX);
            for (const auto& arm : row.direct)
                for (const auto& f : arm)
                    map.push_back(f ? enroll(unique, *f) : UINT32_MAX);
            for (const auto& f : row.selected)
                map.push_back(enroll(unique, f));
            require(map.size() == 41U, "role map width");
            u32(packet, unique.size());
            for (const auto id : map)
                u32(packet, id);
            for (const auto& f : unique)
                frame(packet, f);
        }
        frame(packet, alternative);
        frame(packet, *larger);
        std::cout.write(reinterpret_cast<const char*>(packet.data()), static_cast<std::streamsize>(packet.size()));
        return std::cout ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

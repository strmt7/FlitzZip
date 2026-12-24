#include "flat_immutable_phrase_pool.hpp"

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
std::array<Example, 10U> examples() {
    const auto a = arithmetic(3U, 17U, 32U);
    const auto b = arithmetic(129U, 29U, 32U);
    const auto c = arithmetic(210U, 13U, 32U);
    std::array<Example, 10U> result{};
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
    return result;
}
bool fits(std::span<const std::byte> source, std::size_t start, const Bytes& p) {
    return p.size() <= source.size() - start &&
           std::equal(p.begin(), p.end(), source.begin() + static_cast<std::ptrdiff_t>(start));
}
struct Tiny {
    std::uint64_t cases{}, nodes{}, ties{}, savings{}, greedy_worse{};
};
Tiny exhaustive() {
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
                            enumerate(start + pool[id].size(), cost + 4U);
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
                const auto actual = phrase::plan_fixed(source, pool);
                require(actual.price == price && actual.tokens == best && actual.literal == literal,
                        "fixed-pool exhaustive parse");
                std::size_t greedy = 0U;
                for (std::size_t i = 0U; i < source.size();) {
                    std::size_t longest = 0U;
                    for (const auto& p : pool)
                        if (fits(source, i, p))
                            longest = std::max(longest, p.size());
                    i += longest > 0U ? longest : 1U;
                    greedy += longest > 0U ? 4U : 1U;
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
Bytes wrong_pool(const Pool& pool, bool once) {
    Bytes data(phrase::kMagic.begin(), phrase::kMagic.end());
    std::size_t extent = 0U;
    for (const auto& p : pool)
        extent += 2U + p.size();
    phrase::put(data, static_cast<std::uint32_t>(phrase::kHeader), 2U);
    phrase::put(data, 0U, 2U);
    phrase::put(data, static_cast<std::uint32_t>(pool.size()), 4U);
    phrase::put(data, static_cast<std::uint32_t>(extent), 4U);
    phrase::put(data, static_cast<std::uint32_t>(extent), 4U);
    phrase::put(data, 0U, 4U);
    for (unsigned row = 0U; row < 2U; ++row) {
        phrase::put(data, once && row == 0U ? 8U : 0U, 4U);
        phrase::put(data, once && row == 0U ? 1U : 0U, 4U);
        phrase::put(data, once && row == 0U ? 4U : 0U, 4U);
        for (unsigned field = 0U; field < 5U; ++field)
            phrase::put(data, 0U, 4U);
    }
    for (const auto& p : pool) {
        phrase::put(data, static_cast<std::uint32_t>(p.size()), 2U);
        phrase::append(data, p);
    }
    if (once) {
        phrase::put(data, 0U, 2U);
        phrase::put(data, 0U, 2U);
    }
    phrase::put(data, phrase::crc(data), 4U);
    return data;
}
std::size_t negatives(const std::array<Example, 10U>& input, const std::array<std::optional<Bytes>, 10U>& frames) {
    std::size_t tests = 0U;
    const auto& base = *frames[0U];
    const auto& prefix = *frames[1U];
    const auto token0 = phrase::kHeader + phrase::get(base, 20U, 4U);
    const auto prefix_token0 = phrase::kHeader + phrase::get(prefix, 20U, 4U);
    const auto read_refusal = [&](const Bytes& frame, const char* reason) {
        expect_refusal([&] { (void)phrase::decode(frame); }, reason);
        ++tests;
    };
    const auto field = [&](const Bytes& source, std::size_t offset, unsigned width, std::uint32_t value,
                           const char* reason) {
        auto changed = source;
        set(changed, offset, value, width);
        resign(changed);
        read_refusal(changed, reason);
    };
    read_refusal(Bytes(phrase::kFixed - 1U), "phrase frame extent");
    read_refusal(Bytes(phrase::kMaxFrame + 1U), "phrase frame extent");
    field(base, 0U, 2U, 0U, "phrase frame header");
    field(base, 8U, 2U, 91U, "phrase frame header");
    field(base, 10U, 2U, 1U, "phrase frame header");
    auto changed = base;
    changed.back() ^= std::byte{1};
    read_refusal(changed, "phrase frame checksum");
    changed = base;
    changed.insert(changed.end() - 4, std::byte{0});
    resign(changed);
    read_refusal(changed, "phrase complete extent");
    field(base, 12U, 4U, 0U, "phrase pool row");
    field(base, 12U, 4U, 257U, "phrase pool row");
    field(base, 16U, 4U, 16897U, "phrase pool row");
    field(base, 20U, 4U, 67U, "phrase pool row");
    field(base, 24U, 4U, 1U, "phrase pool row");
    field(base, 28U, 4U, 65537U, "phrase member row");
    field(base, 32U, 4U, 273U, "phrase member row");
    field(base, 36U, 4U, 255U, "phrase member row");
    field(base, 40U, 4U, 1U, "phrase member row");
    field(base, 44U, 4U, 2177U, "phrase member row");
    field(base, 48U, 4U, 127U, "phrase member row");
    field(base, 52U, 4U, 1U, "phrase member row");
    changed = base;
    set(changed, 44U, 2000U, 4U);
    set(changed, 48U, 2000U, 4U);
    resign(changed);
    read_refusal(changed, "phrase member row");
    field(base, phrase::kHeader, 2U, 7U, "phrase length");
    field(base, phrase::kHeader, 2U, 257U, "phrase length");
    field(base, 126U, 2U, 256U, "phrase body extent");
    changed = base;
    std::copy_n(changed.begin() + 94, 32U, changed.begin() + 128);
    resign(changed);
    read_refusal(changed, "phrase pool order");
    changed = base;
    std::swap_ranges(changed.begin() + 94, changed.begin() + 126, changed.begin() + 128);
    resign(changed);
    read_refusal(changed, "phrase pool order");
    changed = base;
    changed.insert(changed.begin() + static_cast<std::ptrdiff_t>(token0), std::byte{0});
    set(changed, 16U, 69U, 4U);
    set(changed, 20U, 69U, 4U);
    resign(changed);
    read_refusal(changed, "phrase pool closure");
    Pool too_many_octets;
    for (unsigned i = 0U; i < 65U; ++i)
        too_many_octets.push_back(arithmetic(i, 1U, 256U));
    read_refusal(wrong_pool(too_many_octets, false), "phrase pool octets");
    field(base, token0 + 2U, 2U, 2U, "phrase token id");
    field(base, token0, 2U, 65535U, "phrase token geometry");
    field(base, token0 + 4U, 2U, 0U, "phrase token geometry");
    field(prefix, prefix_token0 + 6U, 2U, 0U, "phrase literal coverage");
    read_refusal(wrong_pool(input[5U].pool, true), "phrase pool usage");
    field(base, 56U, 4U, phrase::get(base, 56U, 4U) ^ 1U, "phrase member checksum");
    field(base, 88U, 4U, phrase::get(base, 88U, 4U) ^ 1U, "phrase member checksum");
    const auto write_refusal = [&](const Pair& pair, const Pool& pool, const char* reason) {
        expect_refusal([&] { (void)phrase::encode(pair, pool); }, reason);
        ++tests;
    };
    write_refusal(Pair{Bytes(65537U), {}}, input[0U].pool, "phrase member extent");
    write_refusal(input[0U].pair, Pool(257U, Bytes(8U)), "phrase pool count");
    write_refusal(input[0U].pair, Pool{Bytes(7U)}, "phrase length");
    write_refusal(input[0U].pair, Pool{Bytes(257U)}, "phrase length");
    write_refusal(input[0U].pair, too_many_octets, "phrase pool octets");
    write_refusal(input[0U].pair, Pool{input[0U].pool[0U], input[0U].pool[0U]}, "phrase pool order");
    write_refusal(input[0U].pair, Pool{input[0U].pool[1U], input[0U].pool[0U]}, "phrase pool order");
    expect_refusal([&] { (void)phrase::offer(input[0U].pair, input[0U].pool, {}); }, "phrase incumbent extent");
    ++tests;
    return tests;
}
}  // namespace
int main() {
    try {
        const auto tiny = exhaustive();
        const auto input = examples();
        std::array<std::optional<Bytes>, 10U> frames{};
        std::array<Work, 10U> work{};
        for (std::size_t j = 0U; j < input.size(); ++j) {
            frames[j] = phrase::encode(input[j].pair, input[j].pool, &work[j]);
            require(frames[j].has_value() == (j < 7U), "phrase fixture admission");
            if (frames[j])
                require(phrase::decode(*frames[j]) == input[j].pair, "phrase fixture roundtrip");
        }
        const auto greedy = phrase::plan_fixed(input[6U].pair[0U], input[6U].pool);
        require(greedy.price == 8U && greedy.tokens == std::vector<Token>{{4U, 1U}}, "phrase greedy counterexample");
        const auto tie = phrase::plan_fixed(input[5U].pair[0U], input[5U].pool);
        require(tie.price == 5U && tie.tokens == std::vector<Token>{{1U, 0U}}, "phrase literal tie");
        auto alt = *frames[5U];
        const auto first = phrase::kHeader + phrase::get(alt, 20U, 4U);
        const auto second = first + phrase::get(alt, 36U, 4U) + phrase::get(alt, 48U, 4U);
        set(alt, first, 0U, 2U);
        set(alt, second, 0U, 2U);
        resign(alt);
        require(alt != *frames[5U] && alt.size() == frames[5U]->size() && phrase::decode(alt) == input[5U].pair &&
                    phrase::offer(input[5U].pair, input[5U].pool, alt) == alt,
                "phrase complete tie");
        const Pool only_a{input[0U].pool[0U]};
        const auto larger = phrase::encode(input[0U].pair, only_a);
        require(larger && larger->size() > frames[0U]->size() && phrase::decode(*larger) == input[0U].pair &&
                    phrase::offer(input[0U].pair, input[0U].pool, *larger) == *frames[0U] &&
                    phrase::offer(input[0U].pair, only_a, *frames[0U]) == *frames[0U] &&
                    phrase::offer(input[0U].pair, {}, *frames[0U]) == *frames[0U],
                "phrase strict complete selection");
        const auto rejected = negatives(input, frames);
        Bytes packet{std::byte{'F'}, std::byte{'Z'}, std::byte{'P'}, std::byte{'H'},
                     std::byte{'P'}, std::byte{'R'}, std::byte{'0'}, std::byte{'1'}};
        for (const auto value : {tiny.cases, tiny.nodes, tiny.ties, tiny.savings, tiny.greedy_worse})
            phrase::put(packet, static_cast<std::uint32_t>(value), 4U);
        phrase::put(packet, static_cast<std::uint32_t>(rejected), 4U);
        phrase::put(packet, static_cast<std::uint32_t>(frames.size()), 4U);
        for (std::size_t j = 0U; j < frames.size(); ++j) {
            phrase::put(packet, static_cast<std::uint32_t>(j), 4U);
            phrase::put(packet, static_cast<std::uint32_t>(input[j].pair[0U].size()), 4U);
            phrase::put(packet, static_cast<std::uint32_t>(input[j].pair[1U].size()), 4U);
            phrase::put(packet, static_cast<std::uint32_t>(work[j].passes), 4U);
            phrase::put(packet, static_cast<std::uint32_t>(work[j].positions), 4U);
            phrase::put(packet, static_cast<std::uint32_t>(work[j].options), 4U);
            phrase::put(packet, static_cast<std::uint32_t>(work[j].emitted_tokens), 4U);
            phrase::put(packet, frames[j] ? static_cast<std::uint32_t>(frames[j]->size()) : 0U, 4U);
            if (frames[j])
                phrase::append(packet, *frames[j]);
        }
        phrase::put(packet, static_cast<std::uint32_t>(alt.size()), 4U);
        phrase::append(packet, alt);
        phrase::put(packet, static_cast<std::uint32_t>(larger->size()), 4U);
        phrase::append(packet, *larger);
        std::cout.write(reinterpret_cast<const char*>(packet.data()), static_cast<std::streamsize>(packet.size()));
        return std::cout ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

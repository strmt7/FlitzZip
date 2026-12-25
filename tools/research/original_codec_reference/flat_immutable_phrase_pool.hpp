#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// Private original flat, immutable phrase-pool reference. No FLZIP method ID,
// source-level discovery, entropy coding, GPU backend or production archive.
namespace flitzzip::research::flat_phrase_pool {
using Bytes = std::vector<std::byte>;
using Pair = std::array<Bytes, 2U>;
using Pool = std::vector<Bytes>;
inline constexpr std::size_t kMaxMember = 65536U;
inline constexpr std::size_t kMaxEntries = 256U;
inline constexpr std::size_t kMinPhrase = 8U;
inline constexpr std::size_t kMaxPhrase = 256U;
inline constexpr std::size_t kMaxPoolOctets = 16384U;
inline constexpr std::size_t kMaxPoolWire = kMaxPoolOctets + 2U * kMaxEntries;
inline constexpr std::size_t kTokenBytes = 4U;
inline constexpr std::size_t kHeader = 92U;
inline constexpr std::size_t kFixed = kHeader + 4U;
inline constexpr std::size_t kMaxFrame = kFixed + kMaxPoolWire + 2U * kMaxMember;
inline constexpr std::uint16_t kNone = std::numeric_limits<std::uint16_t>::max();
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'P'}, std::byte{'H'},
                                                  std::byte{'R'}, std::byte{'A'}, std::byte{'0'}, std::byte{'1'}};
static_assert(kMaxPoolOctets + 1U < kNone && kMaxEntries < kNone);
struct Token {
    std::uint16_t target{}, id{};
    friend bool operator==(const Token&, const Token&) = default;
};
struct Plan {
    std::vector<Token> tokens;
    Bytes literal;
    std::uint32_t price{};
};
struct Work {
    std::uint64_t passes{}, positions{}, edge_checks{}, matched_edges{}, options{}, emitted_tokens{};
};
[[noreturn]] inline void refuse(const char* reason) {
    throw std::runtime_error(reason);
}
inline unsigned octet(std::byte value) {
    return std::to_integer<unsigned>(value);
}
inline bool less(std::span<const std::byte> a, std::span<const std::byte> b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](auto x, auto y) { return octet(x) < octet(y); });
}
inline std::uint32_t crc(std::span<const std::byte> source) {
    std::uint32_t state = 0xffffffffU;
    for (const auto value : source) {
        state ^= octet(value);
        for (unsigned bit = 0U; bit < 8U; ++bit)
            state = (state >> 1U) ^ ((state & 1U) ? 0x82f63b78U : 0U);
    }
    return state ^ 0xffffffffU;
}
inline void put(Bytes& out, std::uint32_t value, unsigned width) {
    if ((width != 2U && width != 4U) || (width == 2U && value > 65535U))
        refuse("phrase field value");
    for (unsigned i = 0U; i < width; ++i)
        out.push_back(static_cast<std::byte>((value >> (8U * i)) & 255U));
}
inline void append(Bytes& out, std::span<const std::byte> in) {
    out.insert(out.end(), in.begin(), in.end());
}
inline std::uint32_t get(std::span<const std::byte> source, std::size_t offset, unsigned width) {
    if ((width != 2U && width != 4U) || offset > source.size() || width > source.size() - offset)
        refuse("phrase field extent");
    std::uint32_t result = 0U;
    for (unsigned i = 0U; i < width; ++i)
        result |= static_cast<std::uint32_t>(octet(source[offset + i])) << (8U * i);
    return result;
}
inline std::size_t validate_pool(const Pool& pool) {
    if (pool.empty() || pool.size() > kMaxEntries)
        refuse("phrase pool count");
    std::size_t total = 0U;
    for (std::size_t j = 0U; j < pool.size(); ++j) {
        const auto n = pool[j].size();
        if (n < kMinPhrase || n > kMaxPhrase)
            refuse("phrase length");
        if (n > kMaxPoolOctets - total)
            refuse("phrase pool octets");
        if (j != 0U && !less(pool[j - 1U], pool[j]))
            refuse("phrase pool order");
        total += n;
    }
    return total;
}
namespace detail {
struct Node {
    std::uint16_t edge{kNone}, terminal{kNone};
};
struct Edge {
    std::uint16_t child{}, sibling{kNone};
    std::byte value{};
};
struct Trie {
    std::vector<Node> nodes;
    std::vector<Edge> edges;

    std::uint16_t find(std::uint16_t node, std::byte value, Work* work) const {
        for (auto e = nodes[node].edge; e != kNone; e = edges[e].sibling) {
            if (work)
                ++work->edge_checks;
            if (edges[e].value == value)
                return edges[e].child;
        }
        return kNone;
    }
    explicit Trie(const Pool& pool) {
        const auto total = validate_pool(pool);
        nodes.reserve(total + 1U);
        edges.reserve(total);
        nodes.emplace_back();
        for (std::size_t id = 0U; id < pool.size(); ++id) {
            std::uint16_t node = 0U;
            for (const auto value : pool[id]) {
                auto child = find(node, value, nullptr);
                if (child == kNone) {
                    if (nodes.size() >= total + 1U || edges.size() >= total)
                        refuse("phrase trie capacity");
                    child = static_cast<std::uint16_t>(nodes.size());
                    const auto e = static_cast<std::uint16_t>(edges.size());
                    const auto prior = nodes[node].edge;
                    nodes.emplace_back();
                    edges.push_back({child, prior, value});
                    nodes[node].edge = e;
                }
                node = child;
            }
            if (nodes[node].terminal != kNone)
                refuse("phrase trie duplicate");
            nodes[node].terminal = static_cast<std::uint16_t>(id);
        }
    }
};

inline Plan plan(std::span<const std::byte> source, const Pool& pool, const Trie& trie, Work* work) {
    if (source.size() > kMaxMember)
        refuse("phrase member extent");
    const auto n = source.size();
    std::vector<std::uint32_t> price(n + 1U, 0U);
    std::vector<std::uint16_t> choice(n, kNone);
    for (std::size_t i = n; i != 0U;) {
        --i;
        if (work)
            ++work->positions;
        price[i] = 1U + price[i + 1U];
        std::uint16_t node = 0U;
        const auto limit = std::min(kMaxPhrase, n - i);
        for (std::size_t len = 1U; len <= limit; ++len) {
            node = trie.find(node, source[i + len - 1U], work);
            if (node == kNone)
                break;
            if (work)
                ++work->matched_edges;
            const auto id = trie.nodes[node].terminal;
            if (id == kNone)
                continue;
            if (work)
                ++work->options;
            // All matching phrases at one position are prefixes of the
            // same suffix. Shorter matches therefore have earlier lex IDs.
            const auto candidate = static_cast<std::uint32_t>(kTokenBytes) + price[i + len];
            if (candidate < price[i]) {
                price[i] = candidate;
                choice[i] = id;
            }
        }
    }
    Plan result;
    result.price = price[0U];
    result.literal.reserve(n);
    result.tokens.reserve(n / kMinPhrase);
    for (std::size_t i = 0U; i < n;) {
        const auto id = choice[i];
        if (id == kNone) {
            result.literal.push_back(source[i++]);
        } else {
            const auto len = pool[id].size();
            if (len > n - i || i > std::numeric_limits<std::uint16_t>::max())
                refuse("phrase plan extent");
            result.tokens.push_back({static_cast<std::uint16_t>(i), id});
            i += len;
        }
    }
    if (result.tokens.size() * kTokenBytes + result.literal.size() != result.price)
        refuse("phrase plan coverage");
    if (work)
        work->emitted_tokens += result.tokens.size();
    return result;
}
struct Row {
    std::uint32_t logical{}, count{}, token_bytes{}, residual{}, member_crc{};
};
inline Row read_row(std::span<const std::byte> source, std::size_t offset) {
    const auto logical = get(source, offset, 4U);
    const auto count = get(source, offset + 4U, 4U);
    const auto tokens = get(source, offset + 8U, 4U);
    const auto token_mode = get(source, offset + 12U, 4U);
    const auto literal = get(source, offset + 16U, 4U);
    const auto stored = get(source, offset + 20U, 4U);
    const auto literal_mode = get(source, offset + 24U, 4U);
    if (logical > kMaxMember || count > logical / kMinPhrase || tokens != kTokenBytes * count || token_mode != 0U ||
        literal > logical || stored != literal || literal_mode != 0U || tokens > logical - literal)
        refuse("phrase member row");
    return {logical, count, tokens, literal, get(source, offset + 28U, 4U)};
}
inline void write_row(Bytes& out, const Bytes& member, const Plan& member_plan) {
    put(out, static_cast<std::uint32_t>(member.size()), 4U);
    put(out, static_cast<std::uint32_t>(member_plan.tokens.size()), 4U);
    put(out, static_cast<std::uint32_t>(kTokenBytes * member_plan.tokens.size()), 4U);
    put(out, 0U, 4U);
    put(out, static_cast<std::uint32_t>(member_plan.literal.size()), 4U);
    put(out, static_cast<std::uint32_t>(member_plan.literal.size()), 4U);
    put(out, 0U, 4U);
    put(out, crc(member), 4U);
}
inline std::span<const std::byte> take(std::span<const std::byte>& source, std::size_t count) {
    if (count > source.size())
        refuse("phrase body extent");
    const auto result = source.first(count);
    source = source.subspan(count);
    return result;
}
inline void check_tokens(std::span<const std::byte> tokens, const Row& row, const Pool& pool,
                         std::array<std::uint32_t, kMaxEntries>& usage) {
    std::size_t prior_end = 0U, matched = 0U;
    for (std::size_t i = 0U; i < row.count; ++i) {
        const auto offset = i * kTokenBytes;
        const auto start = get(tokens, offset, 2U);
        const auto id = get(tokens, offset + 2U, 2U);
        if (id >= pool.size())
            refuse("phrase token id");
        const auto len = pool[id].size();
        if (start < prior_end || start > row.logical || len > row.logical - start)
            refuse("phrase token geometry");
        prior_end = start + len;
        matched += len;
        ++usage[id];
    }
    if (matched > row.logical || row.residual != row.logical - matched)
        refuse("phrase literal coverage");
}
inline Bytes restore(std::span<const std::byte> tokens, std::span<const std::byte> literal, const Row& row,
                     const Pool& pool) {
    Bytes out;
    out.reserve(row.logical);
    std::size_t prior_end = 0U;
    for (std::size_t i = 0U; i < row.count; ++i) {
        const auto offset = i * kTokenBytes;
        const auto start = get(tokens, offset, 2U);
        const auto id = get(tokens, offset + 2U, 2U);
        append(out, take(literal, start - prior_end));
        append(out, pool[id]);
        prior_end = start + pool[id].size();
    }
    append(out, literal);
    if (out.size() != row.logical || crc(out) != row.member_crc)
        refuse("phrase member checksum");
    return out;
}
}  // namespace detail

inline Plan plan_fixed(std::span<const std::byte> source, const Pool& pool, Work* work = nullptr) {
    if (source.size() > kMaxMember)
        refuse("phrase member extent");
    const detail::Trie trie(pool);
    return detail::plan(source, pool, trie, work);
}

inline std::optional<Bytes> encode(const Pair& pair, const Pool& offered_pool, Work* work = nullptr) {
    for (const auto& member : pair)
        if (member.size() > kMaxMember)
            refuse("phrase member extent");
    if (offered_pool.empty())
        return std::nullopt;
    validate_pool(offered_pool);
    Pool pool = offered_pool;
    // Each unsuccessful pass removes at least one entry, never adds entries.
    // Reparse exactly after each deletion, without changing relative ID order.
    while (!pool.empty()) {
        if (work)
            ++work->passes;
        const detail::Trie trie(pool);
        const std::array<Plan, 2U> plans{detail::plan(pair[0U], pool, trie, work),
                                         detail::plan(pair[1U], pool, trie, work)};
        std::array<std::uint32_t, kMaxEntries> usage{};
        for (const auto& plan : plans)
            for (const auto token : plan.tokens)
                ++usage[token.id];
        const auto survivors = static_cast<std::size_t>(
            std::count_if(usage.begin(), usage.begin() + static_cast<std::ptrdiff_t>(pool.size()),
                          [](auto count) { return count >= 2U; }));
        if (survivors != pool.size()) {
            Pool next;
            next.reserve(survivors);
            for (std::size_t id = 0U; id < pool.size(); ++id)
                if (usage[id] >= 2U)
                    next.push_back(std::move(pool[id]));
            pool = std::move(next);
            continue;
        }
        const auto pool_wire = validate_pool(pool) + 2U * pool.size();
        const auto full = kFixed + pool_wire + plans[0U].price + plans[1U].price;
        if (full > kMaxFrame)
            refuse("phrase frame maximum");
        Bytes out(kMagic.begin(), kMagic.end());
        out.reserve(full);
        put(out, static_cast<std::uint32_t>(kHeader), 2U);
        put(out, 0U, 2U);
        put(out, static_cast<std::uint32_t>(pool.size()), 4U);
        put(out, static_cast<std::uint32_t>(pool_wire), 4U);
        put(out, static_cast<std::uint32_t>(pool_wire), 4U);
        put(out, 0U, 4U);
        for (std::size_t j = 0U; j < pair.size(); ++j)
            detail::write_row(out, pair[j], plans[j]);
        if (out.size() != kHeader)
            refuse("phrase header width");
        for (const auto& phrase : pool) {
            put(out, static_cast<std::uint32_t>(phrase.size()), 2U);
            append(out, phrase);
        }
        for (const auto& plan : plans) {
            for (const auto token : plan.tokens) {
                put(out, token.target, 2U);
                put(out, token.id, 2U);
            }
            append(out, plan.literal);
        }
        put(out, crc(out), 4U);
        if (out.size() != full)
            refuse("phrase complete extent");
        return out;
    }
    return std::nullopt;
}

// The incumbent is an already validated complete frame from another reference.
// An equal complete byte count never displaces it.
inline Bytes offer(const Pair& pair, const Pool& pool, Bytes incumbent) {
    if (incumbent.empty() || incumbent.size() > kMaxFrame)
        refuse("phrase incumbent extent");
    auto candidate = encode(pair, pool);
    if (candidate && candidate->size() < incumbent.size())
        return std::move(*candidate);
    return incumbent;
}

inline Pair decode(std::span<const std::byte> wire) {
    if (wire.size() < kFixed || wire.size() > kMaxFrame)
        refuse("phrase frame extent");
    if (!std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || get(wire, 8U, 2U) != kHeader ||
        get(wire, 10U, 2U) != 0U)
        refuse("phrase frame header");
    const auto payload = wire.first(wire.size() - 4U);
    if (crc(payload) != get(wire, payload.size(), 4U))
        refuse("phrase frame checksum");
    const auto count = get(wire, 12U, 4U);
    const auto pool_logical = get(wire, 16U, 4U);
    const auto pool_stored = get(wire, 20U, 4U);
    if (count == 0U || count > kMaxEntries || pool_logical > kMaxPoolWire || pool_logical < (2U + kMinPhrase) * count ||
        pool_stored != pool_logical || get(wire, 24U, 4U) != 0U)
        refuse("phrase pool row");
    const std::array<detail::Row, 2U> rows{detail::read_row(wire, 28U), detail::read_row(wire, 60U)};
    const std::size_t full =
        kFixed + pool_stored + rows[0U].token_bytes + rows[0U].residual + rows[1U].token_bytes + rows[1U].residual;
    if (full != wire.size())
        refuse("phrase complete extent");
    auto body = payload.subspan(kHeader);
    auto pool_source = detail::take(body, pool_stored);
    Pool pool;
    pool.reserve(count);
    std::size_t total = 0U;
    for (std::size_t j = 0U; j < count; ++j) {
        if (pool_source.size() < 2U)
            refuse("phrase body extent");
        const auto n = get(pool_source, 0U, 2U);
        (void)detail::take(pool_source, 2U);
        if (n < kMinPhrase || n > kMaxPhrase)
            refuse("phrase length");
        if (n > kMaxPoolOctets - total)
            refuse("phrase pool octets");
        const auto raw = detail::take(pool_source, n);
        if (!pool.empty() && !less(pool.back(), raw))
            refuse("phrase pool order");
        pool.emplace_back(raw.begin(), raw.end());
        total += n;
    }
    if (!pool_source.empty())
        refuse("phrase pool closure");
    std::array<std::span<const std::byte>, 2U> token_sources{}, literal_sources{};
    std::array<std::uint32_t, kMaxEntries> usage{};
    for (std::size_t j = 0U; j < rows.size(); ++j) {
        token_sources[j] = detail::take(body, rows[j].token_bytes);
        literal_sources[j] = detail::take(body, rows[j].residual);
        detail::check_tokens(token_sources[j], rows[j], pool, usage);
    }
    if (!body.empty())
        refuse("phrase body closure");
    for (std::size_t id = 0U; id < pool.size(); ++id)
        if (usage[id] < 2U)
            refuse("phrase pool usage");
    // All geometry and usage passed before either logical output allocation.
    Pair result{detail::restore(token_sources[0U], literal_sources[0U], rows[0U], pool),
                detail::restore(token_sources[1U], literal_sources[1U], rows[1U], pool)};
    return result;
}
}  // namespace flitzzip::research::flat_phrase_pool

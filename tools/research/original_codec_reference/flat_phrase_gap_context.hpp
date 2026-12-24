#pragma once
#include "direct_context_reference.hpp"
#include "flat_immutable_phrase_pool.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// Private original flat phrase-pool successor. Separate marker and grammar;
// old references, readers and product formats are unchanged.
namespace flitzzip::research::flat_phrase_gap_context {
namespace raw = flitzzip::research::flat_phrase_pool;
namespace context = flitzzip::research::direct_context;
namespace entropy = flitzzip::research::rans_reference;
using raw::Bytes;
using raw::Pair;
using raw::Pool;
using Frames = std::array<Bytes, 10U>;
inline constexpr auto kMaxMember = raw::kMaxMember;
inline constexpr auto kMaxEntries = raw::kMaxEntries;
inline constexpr auto kMaxPoolWire = raw::kMaxPoolWire;
inline constexpr auto kMaxFrame = raw::kMaxFrame;
inline constexpr auto kHeader = raw::kHeader;
inline constexpr auto kFixed = raw::kFixed;
inline constexpr std::size_t kTokenBytes = 3U;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'P'}, std::byte{'H'},
                                                  std::byte{'R'}, std::byte{'A'}, std::byte{'0'}, std::byte{'2'}};
static_assert(kMaxEntries == 256U && kMaxMember - raw::kMinPhrase <= 65535U);
struct Work {
    raw::Work prior_pool{};
    std::array<raw::Work, 2U> parse{};
    std::uint64_t profile_trials{}, row_wins{}, complete_frames{};
};

namespace detail {
inline raw::Plan gap_plan(std::span<const std::byte> source, const Pool& pool, const raw::detail::Trie& trie,
                          raw::Work* work) {
    if (source.size() > kMaxMember)
        raw::refuse("phrase gap member extent");
    const auto n = source.size();
    std::vector<std::uint32_t> price(n + 1U, 0U);
    std::vector<std::uint16_t> choice(n, raw::kNone);
    for (std::size_t i = n; i != 0U;) {
        --i;
        if (work)
            ++work->positions;
        price[i] = 1U + price[i + 1U];
        std::uint16_t node = 0U;
        const auto limit = std::min(raw::kMaxPhrase, n - i);
        for (std::size_t len = 1U; len <= limit; ++len) {
            node = trie.find(node, source[i + len - 1U], work);
            if (node == raw::kNone)
                break;
            if (work)
                ++work->matched_edges;
            const auto id = trie.nodes[node].terminal;
            if (id == raw::kNone)
                continue;
            if (work)
                ++work->options;
            const auto candidate = static_cast<std::uint32_t>(kTokenBytes) + price[i + len];
            if (candidate < price[i]) {
                price[i] = candidate;
                choice[i] = id;
            }
        }
    }
    raw::Plan out;
    out.price = price[0U];
    out.literal.reserve(n);
    out.tokens.reserve(n / raw::kMinPhrase);
    for (std::size_t i = 0U; i < n;) {
        const auto id = choice[i];
        if (id == raw::kNone) {
            out.literal.push_back(source[i++]);
        } else {
            if (id >= pool.size())
                raw::refuse("phrase gap plan identifier");
            const auto len = pool[id].size();
            if (len > n - i || i > 65535U)
                raw::refuse("phrase gap plan extent");
            out.tokens.push_back({static_cast<std::uint16_t>(i), id});
            i += len;
        }
    }
    if (kTokenBytes * out.tokens.size() + out.literal.size() != out.price)
        raw::refuse("phrase gap plan coverage");
    if (work)
        work->emitted_tokens += out.tokens.size();
    return out;
}

struct Member {
    std::uint32_t logical{}, count{}, residual{}, checksum{};
};
struct Prepared {
    std::uint32_t count{};
    std::array<Member, 2U> members{};
    std::array<Bytes, 5U> streams;
};

inline std::optional<Prepared> prepare(const Pair& pair, const Pool& offered_pool, unsigned price, raw::Work* work) {
    if (price != 3U && price != 4U)
        raw::refuse("phrase gap parse price");
    for (const auto& member : pair)
        if (member.size() > kMaxMember)
            raw::refuse("phrase gap member extent");
    if (offered_pool.empty())
        return std::nullopt;
    raw::validate_pool(offered_pool);
    auto pool = offered_pool;
    while (!pool.empty()) {
        if (work)
            ++work->passes;
        const raw::detail::Trie trie(pool);
        const auto plan = [&](const Bytes& member) {
            return price == 4U ? raw::detail::plan(member, pool, trie, work) : gap_plan(member, pool, trie, work);
        };
        std::array<raw::Plan, 2U> plans{plan(pair[0U]), plan(pair[1U])};
        std::array<std::uint32_t, kMaxEntries> usage{};
        for (const auto& p : plans) {
            for (const auto& token : p.tokens) {
                if (token.id >= pool.size())
                    raw::refuse("phrase gap planned identifier");
                ++usage[token.id];
            }
        }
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
        Prepared out;
        out.count = static_cast<std::uint32_t>(pool.size());
        for (const auto& phrase : pool) {
            raw::put(out.streams[0U], static_cast<std::uint32_t>(phrase.size()), 2U);
            raw::append(out.streams[0U], phrase);
        }
        for (std::size_t j = 0U; j < pair.size(); ++j) {
            auto& p = plans[j];
            auto& tokens = out.streams[2U * j + 1U];
            std::size_t prior_end = 0U;
            for (const auto& token : p.tokens) {
                const auto start = static_cast<std::size_t>(token.target);
                if (token.id >= pool.size() || token.id >= kMaxEntries)
                    raw::refuse("phrase gap planned identifier");
                const auto len = pool[token.id].size();
                if (start < prior_end || start > pair[j].size() || len > pair[j].size() - start)
                    raw::refuse("phrase gap planned token");
                raw::put(tokens, static_cast<std::uint32_t>(start - prior_end), 2U);
                tokens.push_back(static_cast<std::byte>(token.id));
                prior_end = start + len;
            }
            if (p.literal.size() > pair[j].size() || tokens.size() != kTokenBytes * p.tokens.size() ||
                tokens.size() > pair[j].size() - p.literal.size())
                raw::refuse("phrase gap planned coverage");
            out.members[j] = {static_cast<std::uint32_t>(pair[j].size()), static_cast<std::uint32_t>(p.tokens.size()),
                              static_cast<std::uint32_t>(p.literal.size()), raw::crc(pair[j])};
            out.streams[2U * j + 2U] = std::move(p.literal);
        }
        return out;
    }
    return std::nullopt;
}

struct Choice {
    Bytes bytes;
    std::uint32_t mode{};
};
using Frontier = std::array<Choice, 10U>;
inline Frontier frontier(const Bytes& logical, Work* work) {
    Frontier levels{};
    Choice best{logical, 0U};
    levels[0U] = best;
    std::size_t next = 0U;
    for (std::size_t level = 1U; level < levels.size(); ++level) {
        const auto cutoff = context::kCutoffs[level - 1U];
        for (; next < cutoff; ++next) {
            if (logical.empty())
                continue;
            if (work)
                ++work->profile_trials;
            auto trial = entropy::encode(logical, context::kProfiles[next], best.bytes.size());
            if (trial) {
                best = {std::move(*trial), 1U};
                if (work)
                    ++work->row_wins;
            }
        }
        levels[level] = best;
    }
    return levels;
}
inline void put_choice(Bytes& out, const Choice& choice, std::size_t logical) {
    if (choice.mode == 0U ? choice.bytes.size() != logical
                          : (choice.mode != 1U || choice.bytes.empty() || choice.bytes.size() >= logical))
        raw::refuse("phrase gap stream mode");
    raw::put(out, static_cast<std::uint32_t>(choice.bytes.size()), 4U);
    raw::put(out, choice.mode, 4U);
}
inline Bytes wire(const Prepared& p, const std::array<const Choice*, 5U>& bodies, Work* work) {
    Bytes out(kMagic.begin(), kMagic.end());
    raw::put(out, static_cast<std::uint32_t>(kHeader), 2U);
    raw::put(out, 0U, 2U);
    raw::put(out, p.count, 4U);
    raw::put(out, static_cast<std::uint32_t>(p.streams[0U].size()), 4U);
    put_choice(out, *bodies[0U], p.streams[0U].size());
    for (std::size_t j = 0U; j < p.members.size(); ++j) {
        const auto& m = p.members[j];
        raw::put(out, m.logical, 4U);
        raw::put(out, m.count, 4U);
        put_choice(out, *bodies[2U * j + 1U], kTokenBytes * m.count);
        raw::put(out, m.residual, 4U);
        put_choice(out, *bodies[2U * j + 2U], m.residual);
        raw::put(out, m.checksum, 4U);
    }
    if (out.size() != kHeader)
        raw::refuse("phrase gap header width");
    for (const auto* body : bodies)
        raw::append(out, body->bytes);
    raw::put(out, raw::crc(out), 4U);
    if (out.size() > kMaxFrame)
        raw::refuse("phrase gap frame maximum");
    if (work)
        ++work->complete_frames;
    return out;
}

struct Stream {
    std::uint32_t logical{}, stored{}, mode{};
};
inline Stream stream(std::uint32_t logical, std::uint32_t stored, std::uint32_t mode) {
    if (logical > kMaxMember || (mode == 0U ? (stored != logical) : (mode != 1U || stored == 0U || stored >= logical)))
        raw::refuse("phrase gap stream extent");
    return {logical, stored, mode};
}
inline Bytes restore_stream(std::span<const std::byte> body, const Stream& row, std::vector<std::uint32_t>& work) {
    if (body.size() != row.stored)
        raw::refuse("phrase gap body extent");
    if (row.mode == 0U)
        return Bytes(body.begin(), body.end());
    const flitzzip::GpuRansBlockView view(body, row.logical);
    (void)context::checked_profile(view);
    work.resize(view.model_workspace_words());
    Bytes bytes(row.logical);
    view.decode(bytes, work);
    return bytes;
}
inline Pool restore_pool(std::span<const std::byte> source, std::size_t count) {
    Pool pool;
    pool.reserve(count);
    std::size_t total = 0U;
    for (std::size_t i = 0U; i < count; ++i) {
        const auto n = raw::get(source, 0U, 2U);
        (void)raw::detail::take(source, 2U);
        if (n < raw::kMinPhrase || n > raw::kMaxPhrase || n > raw::kMaxPoolOctets - total)
            raw::refuse("phrase gap pool geometry");
        const auto phrase = raw::detail::take(source, n);
        if (!pool.empty() && !raw::less(pool.back(), phrase))
            raw::refuse("phrase gap pool order");
        pool.emplace_back(phrase.begin(), phrase.end());
        total += n;
    }
    if (!source.empty())
        raw::refuse("phrase gap pool closure");
    return pool;
}
inline void check_tokens(std::span<const std::byte> tokens, const Member& row, const Pool& pool,
                         std::array<std::uint32_t, kMaxEntries>& usage) {
    std::size_t prior = 0U, residual = row.residual;
    for (std::size_t i = 0U; i < row.count; ++i) {
        const auto gap = raw::get(tokens, i * kTokenBytes, 2U);
        const auto id = raw::octet(tokens[i * kTokenBytes + 2U]);
        if (id >= pool.size())
            raw::refuse("phrase gap token id");
        if (gap > row.logical - prior || gap > residual)
            raw::refuse("phrase gap token geometry");
        const auto start = prior + gap;
        if (pool[id].size() > row.logical - start)
            raw::refuse("phrase gap token geometry");
        prior = start + pool[id].size();
        residual -= gap;
        ++usage[id];
    }
    if (residual != row.logical - prior)
        raw::refuse("phrase gap literal coverage");
}
inline Bytes restore_member(std::span<const std::byte> tokens, std::span<const std::byte> literal, const Member& row,
                            const Pool& pool) {
    Bytes out;
    out.reserve(row.logical);
    for (std::size_t i = 0U; i < row.count; ++i) {
        const auto gap = raw::get(tokens, i * kTokenBytes, 2U);
        const auto id = raw::octet(tokens[i * kTokenBytes + 2U]);
        raw::append(out, raw::detail::take(literal, gap));
        raw::append(out, pool[id]);
    }
    raw::append(out, literal);
    if (out.size() != row.logical || raw::crc(out) != row.checksum)
        raw::refuse("phrase gap member checksum");
    return out;
}
inline void keep(Bytes& prior, const Bytes& candidate) {
    if (!candidate.empty() && candidate.size() < prior.size())
        prior = candidate;
}
}  // namespace detail

// A fixed cost3 or cost4 parse, raw-only effort zero or a nested admitted
// context profile cutoff. No supplied pool means no candidate.
inline std::optional<Bytes> candidate(const Pair& pair, const Pool& pool, unsigned price, unsigned effort) {
    if (effort > 9U)
        raw::refuse("phrase gap effort");
    const auto p = detail::prepare(pair, pool, price, nullptr);
    if (!p)
        return std::nullopt;
    std::array<detail::Choice, 5U> rows{};
    std::array<const detail::Choice*, 5U> refs{};
    for (std::size_t j = 0U; j < rows.size(); ++j) {
        rows[j] = {p->streams[j], 0U};
        if (effort != 0U && !p->streams[j].empty()) {
            auto encoded =
                entropy::encode_best(p->streams[j], std::span(context::kProfiles).first(context::kCutoffs[effort - 1U]),
                                     p->streams[j].size());
            if (encoded)
                rows[j] = {std::move(encoded->payload), 1U};
        }
        refs[j] = &rows[j];
    }
    return detail::wire(*p, refs, nullptr);
}

// Trusted caller supplies the complete, already validated previous level
// frontier. Preserve level zero exactly. Previous effort, old complete
// same-level candidate, R1 raw, then cost4 and cost3 R2 in that order.
inline Frames offer_all(const Pair& pair, const Pool& pool, const Frames& prior, Work* observed = nullptr) {
    for (std::size_t j = 0U; j < prior.size(); ++j) {
        if (prior[j].empty() || prior[j].size() > kMaxFrame || (j != 0U && prior[j].size() > prior[j - 1U].size()))
            raw::refuse("phrase gap incumbent frontier");
    }
    Work local{};
    auto* work = observed ? &local : nullptr;
    const auto old = raw::encode(pair, pool, work ? &work->prior_pool : nullptr);
    std::array<std::optional<detail::Prepared>, 2U> plans{
        detail::prepare(pair, pool, 4U, work ? &work->parse[0U] : nullptr),
        detail::prepare(pair, pool, 3U, work ? &work->parse[1U] : nullptr)};
    std::array<Frames, 2U> offered;
    for (std::size_t p = 0U; p < plans.size(); ++p) {
        if (!plans[p])
            continue;
        std::array<detail::Frontier, 5U> rows;
        for (std::size_t j = 0U; j < rows.size(); ++j)
            rows[j] = detail::frontier(plans[p]->streams[j], work);
        for (std::size_t level = 1U; level < prior.size(); ++level) {
            std::array<const detail::Choice*, 5U> refs{};
            for (std::size_t j = 0U; j < rows.size(); ++j)
                refs[j] = &rows[j][level];
            offered[p][level] = detail::wire(*plans[p], refs, work);
        }
    }
    Frames result{};
    result[0U] = prior[0U];
    for (std::size_t level = 1U; level < prior.size(); ++level) {
        auto best = result[level - 1U];
        detail::keep(best, prior[level]);
        if (old)
            detail::keep(best, *old);
        detail::keep(best, offered[0U][level]);
        detail::keep(best, offered[1U][level]);
        result[level] = std::move(best);
    }
    if (observed)
        *observed = local;
    return result;
}

inline Pair decode(std::span<const std::byte> wire) {
    if (wire.size() < kFixed || wire.size() > kMaxFrame || !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) ||
        raw::get(wire, 8U, 2U) != kHeader || raw::get(wire, 10U, 2U) != 0U)
        raw::refuse("phrase gap frame header");
    const auto payload = wire.first(wire.size() - 4U);
    if (raw::crc(payload) != raw::get(wire, payload.size(), 4U))
        raw::refuse("phrase gap frame checksum");
    const auto pool_count = raw::get(wire, 12U, 4U);
    const auto pool_logical = raw::get(wire, 16U, 4U);
    if (pool_count == 0U || pool_count > kMaxEntries || pool_logical > kMaxPoolWire ||
        pool_logical < (2U + raw::kMinPhrase) * pool_count)
        raw::refuse("phrase gap pool row");
    std::array<detail::Stream, 5U> streams{};
    streams[0U] = detail::stream(pool_logical, raw::get(wire, 20U, 4U), raw::get(wire, 24U, 4U));
    std::array<detail::Member, 2U> members{};
    for (std::size_t j = 0U; j < members.size(); ++j) {
        const auto at = 28U + j * 32U;
        const auto logical = raw::get(wire, at, 4U);
        const auto count = raw::get(wire, at + 4U, 4U);
        const auto residual = raw::get(wire, at + 16U, 4U);
        if (logical > kMaxMember || count > logical / raw::kMinPhrase || residual > logical ||
            kTokenBytes * count > logical - residual)
            raw::refuse("phrase gap member row");
        members[j] = {logical, count, residual, raw::get(wire, at + 28U, 4U)};
        streams[2U * j + 1U] = detail::stream(static_cast<std::uint32_t>(kTokenBytes * count),
                                              raw::get(wire, at + 8U, 4U), raw::get(wire, at + 12U, 4U));
        streams[2U * j + 2U] = detail::stream(residual, raw::get(wire, at + 20U, 4U), raw::get(wire, at + 24U, 4U));
    }
    auto body = payload.subspan(kHeader);
    std::array<std::span<const std::byte>, 5U> parts{};
    for (std::size_t j = 0U; j < streams.size(); ++j)
        parts[j] = raw::detail::take(body, streams[j].stored);
    if (!body.empty())
        raw::refuse("phrase gap body closure");
    std::array<Bytes, 5U> decoded;
    std::vector<std::uint32_t> workspace;
    for (std::size_t j = 0U; j < decoded.size(); ++j)
        decoded[j] = detail::restore_stream(parts[j], streams[j], workspace);
    const auto pool = detail::restore_pool(decoded[0U], pool_count);
    std::array<std::uint32_t, kMaxEntries> usage{};
    for (std::size_t j = 0U; j < members.size(); ++j)
        detail::check_tokens(decoded[2U * j + 1U], members[j], pool, usage);
    for (std::size_t id = 0U; id < pool.size(); ++id)
        if (usage[id] < 2U)
            raw::refuse("phrase gap pool usage");
    return {detail::restore_member(decoded[1U], decoded[2U], members[0U], pool),
            detail::restore_member(decoded[3U], decoded[4U], members[1U], pool)};
}
}  // namespace flitzzip::research::flat_phrase_gap_context

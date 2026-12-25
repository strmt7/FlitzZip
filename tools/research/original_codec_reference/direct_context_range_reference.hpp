#pragma once
#include "direct_context_reference.hpp"
#include "direct_base_range_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// Independent context-coded direct-range reference. This private frame does
// not change any earlier reader, native FLZIP method, or GPU backend.
namespace flitzzip::research::direct_context_range {
namespace atom = flitzzip::research::direct_atom;
namespace gap = flitzzip::research::direct_atom_gap;
namespace range = flitzzip::research::direct_base_range;
namespace context = flitzzip::research::direct_context;
namespace entropy = flitzzip::research::rans_reference;
using Bytes = atom::Bytes;
using Pair = atom::Pair;
inline constexpr std::array<std::byte, 8U> kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'R'}, std::byte{'A'},
                                                  std::byte{'N'}, std::byte{'G'}, std::byte{'E'}, std::byte{'2'}};
using Frames = std::array<Bytes, 10U>;
struct Work {
    std::size_t plans{}, orientations{}, profile_calls{}, context_frames{}, old_range_frames{}, new_range_frames{},
        gap_calls{};
    friend bool operator==(const Work&, const Work&) = default;
};

namespace detail {
struct RowChoice {
    Bytes bytes;
    std::uint32_t mode{}, profile{context::kRawProfile};
    friend bool operator==(const RowChoice&, const RowChoice&) = default;
};
using Frontier = std::array<RowChoice, 9U>;
static_assert(context::kProfiles.front().precision == atom::kEntropy.precision &&
              context::kProfiles.front().context_bits == atom::kEntropy.context_bits &&
              context::kProfiles.front().segment_shift == atom::kEntropy.segment_shift);
static_assert(context::kCutoffs.front() == 1U && context::kCutoffs.back() == context::kProfiles.size());

inline RowChoice single_row(std::span<const std::byte> source, std::size_t cutoff) {
    if (source.size() > atom::kMax || cutoff == 0U || cutoff > context::kProfiles.size())
        atom::refuse("range context row input");
    RowChoice row{Bytes(source.begin(), source.end())};
    if (!source.empty()) {
        auto selected = entropy::encode_best(source, std::span(context::kProfiles).first(cutoff), source.size());
        if (selected)
            row = {std::move(selected->payload), 1U, static_cast<std::uint32_t>(selected->ordinal)};
    }
    return row;
}

// A provider creates one row-local synchronous session. The historical
// scalar default and its exact wire/tie order remain the reference.
struct ScalarRowSession {
    std::span<const std::byte> source;
    [[nodiscard]] std::optional<Bytes> operator()(entropy::Options options, std::size_t exclusive_limit) const {
        return entropy::encode(source, options, exclusive_limit);
    }
};
struct ScalarRowProvider {
    [[nodiscard]] ScalarRowSession operator()(std::span<const std::byte> source) const noexcept {
        return {source};
    }
};

template <class Provider>
inline Frontier frontier_with_provider(std::span<const std::byte> source, Work* work, const Provider& provider) {
    if (source.size() > atom::kMax)
        atom::refuse("range context body maximum");
    Frontier result{};
    if (source.empty())
        return result;
    RowChoice incumbent{Bytes(source.begin(), source.end())};
    auto session = provider(source);
    std::size_t cut = 0U;
    for (std::size_t i = 0U; i < context::kProfiles.size(); ++i) {
        if (work)
            ++work->profile_calls;
        auto candidate = session(context::kProfiles[i], incumbent.bytes.size());
        if (candidate) {
            if (candidate->empty() || candidate->size() >= incumbent.bytes.size())
                atom::refuse("range context row price");
            incumbent = {std::move(*candidate), 1U, static_cast<std::uint32_t>(i)};
        }
        // Every prefix saw exactly the earlier incumbent and the same cap as
        // an independent encode_best invocation. A refusal changes nothing.
        if (cut < result.size() && i + 1U == context::kCutoffs[cut])
            result[cut++] = incumbent;
    }
    if (cut != result.size())
        atom::refuse("range context cutoff coverage");
    return result;
}

inline Frontier frontier(std::span<const std::byte> source, Work* work) {
    return frontier_with_provider(source, work, ScalarRowProvider{});
}

struct RawPlan {
    std::uint32_t count{};
    Bytes body;
};
inline std::optional<RawPlan> make_plan(const Pair& pair, unsigned owner, Work* work) {
    if (owner < 1U || owner > 2U || pair[0].size() > atom::kMax || pair[1].size() > atom::kMax)
        atom::refuse("range context owner input");
    const auto base = static_cast<std::size_t>(owner - 1U), target = 1U - base;
    if (pair[base].empty() || pair[target].empty())
        return std::nullopt;
    if (work)
        ++work->plans;
    const auto selected = range::plan(pair[base], pair[target]);
    if (selected.tokens.empty())
        return std::nullopt;
    if (selected.savings > pair[target].size() || selected.tokens.size() > pair[target].size() / range::kMin)
        atom::refuse("range context token capacity");
    RawPlan raw{static_cast<std::uint32_t>(selected.tokens.size()), {}};
    raw.body.reserve(pair[target].size() - selected.savings);
    for (const auto& token : selected.tokens) {
        if (token.length < range::kMin || token.length > atom::kMax)
            atom::refuse("range context token length");
        atom::put(raw.body, token.target, 2U);
        atom::put(raw.body, token.base, 2U);
        atom::put(raw.body, token.length - 1U, 2U);
    }
    atom::append(raw.body, selected.literal);
    if (raw.body.size() != pair[target].size() - selected.savings || raw.body.size() > pair[target].size() ||
        raw.body.size() < range::kTokenBytes * raw.count)
        atom::refuse("range context body coverage");
    if (work)
        ++work->orientations;
    return raw;
}

inline void check_row(const RowChoice& row, std::size_t logical) {
    if (logical > atom::kMax || (row.mode == 0U ? (row.profile != context::kRawProfile || row.bytes.size() != logical)
                                                : (row.mode != 1U || row.profile >= context::kProfiles.size() ||
                                                   row.bytes.size() >= logical || row.bytes.empty())))
        atom::refuse("range context serialized row");
}
inline void put_checksum(Bytes& wire, std::uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i)
        wire[16U + i] = static_cast<std::byte>((value >> (8U * i)) & 255U);
}
inline void write_rows(Bytes& wire, const Pair& pair, const std::array<const RowChoice*, 2U>& rows,
                       const std::array<std::uint32_t, 2U>& counts) {
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        atom::put(wire, static_cast<std::uint32_t>(pair[i].size()), 4U);
        atom::put(wire, counts[i], 4U);
        atom::put(wire, static_cast<std::uint32_t>(rows[i]->bytes.size()), 4U);
        atom::put(wire, rows[i]->mode, 4U);
        atom::put(wire, atom::crc(pair[i]), 4U);
    }
    for (const auto* row : rows)
        atom::append(wire, row->bytes);
}

// Preserve the earlier independent FZCTXR01 complete wire, not a new
// independent interpretation of its payload or checksum.
inline Bytes context_wire(const Pair& pair, const RowChoice& first, const RowChoice& second) {
    check_row(first, pair[0].size());
    check_row(second, pair[1].size());
    const auto full = atom::kFixed + first.bytes.size() + second.bytes.size();
    Bytes wire(context::kMagic.begin(), context::kMagic.end());
    atom::put(wire, static_cast<std::uint32_t>(full), 4U);
    atom::put(wire, 0U, 4U);
    atom::put(wire, 0U, 4U);
    atom::put(wire, 0U, 4U);
    write_rows(wire, pair, {&first, &second}, {});
    put_checksum(wire, atom::crc(std::span(wire).subspan(atom::kHeader)));
    if (wire.size() != full || full > atom::kFixed + pair[0].size() + pair[1].size())
        atom::refuse("range context full independent size");
    return wire;
}

// One serializer for the identical old fixed row geometry and the new
// profile-qualified grammar. The old marker is generated with only its
// actual fixed profile, and never obtained by retagging a new coded row.
inline Bytes range_wire(const Pair& pair, unsigned owner, std::uint32_t count, std::uint32_t target_logical,
                        const RowChoice& first, const RowChoice& second, bool fixed_old) {
    if (owner > 2U || (owner == 0U ? (!fixed_old || count != 0U || target_logical != 0U) : count == 0U))
        atom::refuse("range context serialization owner");
    const std::array<const RowChoice*, 2U> rows{&first, &second};
    std::array<std::uint32_t, 2U> counts{};
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        auto logical = pair[i].size();
        if (owner != 0U && i == 2U - owner) {
            if (count > logical / range::kMin || target_logical < range::kTokenBytes * count ||
                target_logical > logical)
                atom::refuse("range context serialization target");
            counts[i] = count;
            logical = target_logical;
        }
        check_row(*rows[i], logical);
        if (fixed_old && rows[i]->mode == 1U && rows[i]->profile != 0U)
            atom::refuse("range context old profile");
    }
    const auto& marker = fixed_old ? range::kMagic : kMagic;
    const auto full = atom::kFixed + first.bytes.size() + second.bytes.size();
    Bytes wire(marker.begin(), marker.end());
    atom::put(wire, static_cast<std::uint32_t>(full), 4U);
    atom::put(wire, owner, 4U);
    atom::put(wire, 0U, 4U);
    atom::put(wire, target_logical, 4U);
    write_rows(wire, pair, rows, counts);
    put_checksum(wire, range::frame_crc(wire));
    if (wire.size() != full || full > atom::kFixed + pair[0].size() + pair[1].size())
        atom::refuse("range context full direct size");
    return wire;
}
inline Bytes orientation_wire(const Pair& pair, unsigned owner, const RawPlan& raw, const RowChoice& base,
                              const RowChoice& target, bool fixed_old) {
    if (owner < 1U || owner > 2U)
        atom::refuse("range context orientation");
    const auto n = static_cast<std::uint32_t>(raw.body.size());
    return owner == 1U ? range_wire(pair, owner, raw.count, n, base, target, fixed_old)
                       : range_wire(pair, owner, raw.count, n, target, base, fixed_old);
}
inline void keep_smaller(Bytes& incumbent, Bytes trial) {
    if (!trial.empty() && trial.size() < incumbent.size())
        incumbent = std::move(trial);
}
}  // namespace detail

// Independent one-cutoff reference. Deliberately repeats the exact old
// raw plan and entropy::encode_best rather than using the batch frontier.
inline Bytes candidate(const Pair& pair, unsigned owner, unsigned effort) {
    if (effort < 1U || effort > 9U)
        atom::refuse("range context effort");
    const auto raw = detail::make_plan(pair, owner, nullptr);
    if (!raw)
        return {};
    const auto cutoff = context::kCutoffs[effort - 1U];
    const auto base = detail::single_row(pair[owner - 1U], cutoff);
    const auto target = detail::single_row(raw->body, cutoff);
    return detail::orientation_wire(pair, owner, *raw, base, target, false);
}

// Each original member row and each admitted direct logical row is tested
// once per declared profile. The two orientations reuse the original
// frontiers and the old fixed profile is the actual first cutoff.
template <class Provider>
inline Frames encode_all_with_provider(const Pair& pair, const Provider& provider, Work* observed = nullptr) {
    if (pair[0].size() > atom::kMax || pair[1].size() > atom::kMax)
        atom::refuse("range context pair extent");
    Work local{};
    auto* work = observed ? &local : nullptr;
    const std::array<detail::Frontier, 2U> raw_rows{detail::frontier_with_provider(pair[0], work, provider),
                                                    detail::frontier_with_provider(pair[1], work, provider)};
    std::array<std::optional<detail::RawPlan>, 2U> plans;
    std::array<detail::Frontier, 2U> targets;
    auto fixed = detail::range_wire(pair, 0U, 0U, 0U, raw_rows[0][0], raw_rows[1][0], true);
    if (work)
        ++work->old_range_frames;
    for (unsigned owner = 1U; owner <= 2U; ++owner) {
        const auto i = static_cast<std::size_t>(owner - 1U);
        plans[i] = detail::make_plan(pair, owner, work);
        if (!plans[i])
            continue;
        targets[i] = detail::frontier_with_provider(plans[i]->body, work, provider);
        detail::keep_smaller(fixed,
                             detail::orientation_wire(pair, owner, *plans[i], raw_rows[i][0], targets[i][0], true));
        if (work)
            ++work->old_range_frames;
    }
    Frames result{};
    result[0] = detail::context_wire(pair, raw_rows[0][0], raw_rows[1][0]);
    if (work)
        ++work->context_frames;
    for (std::size_t level = 1U; level < result.size(); ++level) {
        const auto cut = level - 1U;
        auto best = result[level - 1U];
        detail::keep_smaller(best, detail::context_wire(pair, raw_rows[0][cut], raw_rows[1][cut]));
        if (work)
            ++work->context_frames;
        auto prior = gap::encode(pair, static_cast<unsigned>(level));
        if (work)
            ++work->gap_calls;
        // Exact previous range::choose ordering: earlier whole gap wins ties
        // over the fixed-range incumbent; previous effort then context
        // remain earlier than this complete old choice.
        if (fixed.size() < prior.size())
            prior = fixed;
        detail::keep_smaller(best, std::move(prior));
        for (unsigned owner = 1U; owner <= 2U; ++owner) {
            const auto i = static_cast<std::size_t>(owner - 1U);
            if (!plans[i])
                continue;
            detail::keep_smaller(
                best, detail::orientation_wire(pair, owner, *plans[i], raw_rows[i][cut], targets[i][cut], false));
            if (work)
                ++work->new_range_frames;
        }
        result[level] = std::move(best);
    }
    if (observed)
        *observed = local;
    return result;
}

inline Frames encode_all(const Pair& pair, Work* observed = nullptr) {
    return encode_all_with_provider(pair, detail::ScalarRowProvider{}, observed);
}

namespace detail {
struct WireRow {
    std::uint32_t decoded{}, count{}, mode{}, checksum{};
    std::span<const std::byte> stored;
};
inline Bytes restore_row(const WireRow& row, std::uint32_t logical) {
    if (logical > atom::kMax)
        atom::refuse("range context logical maximum");
    if (row.mode == 0U) {
        if (row.stored.size() != logical)
            atom::refuse("range context raw extent");
        return Bytes(row.stored.begin(), row.stored.end());
    }
    if (row.mode != 1U || logical == 0U || row.stored.empty() || row.stored.size() >= logical)
        atom::refuse("range context coded extent");
    const flitzzip::GpuRansBlockView view(row.stored, logical);
    (void)context::checked_profile(view);
    std::vector<std::uint32_t> workspace(view.model_workspace_words());
    Bytes out(logical);
    view.decode(out, workspace);
    return out;
}
}  // namespace detail

inline Pair decode(std::span<const std::byte> wire) {
    if (wire.size() < atom::kFixed || wire.size() > atom::kFixed + 2U * atom::kMax ||
        !std::equal(kMagic.begin(), kMagic.end(), wire.begin()) || atom::get(wire, 8U, 4U) != wire.size() ||
        atom::get(wire, 16U, 4U) != range::frame_crc(wire))
        atom::refuse("range context frame");
    const auto owner = atom::get(wire, 12U, 4U), logical = atom::get(wire, 20U, 4U);
    if (owner < 1U || owner > 2U || logical == 0U)
        atom::refuse("range context frame owner");
    const auto base_index = static_cast<std::size_t>(owner - 1U), target_index = 1U - base_index;
    std::array<detail::WireRow, 2U> rows{};
    auto cursor = atom::kFixed;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto at = atom::kHeader + i * atom::kRow;
        const auto decoded = atom::get(wire, at, 4U), count = atom::get(wire, at + 4U, 4U),
                   size = atom::get(wire, at + 8U, 4U), mode = atom::get(wire, at + 12U, 4U),
                   checksum = atom::get(wire, at + 16U, 4U);
        if (decoded == 0U || decoded > atom::kMax || cursor > wire.size() || size > wire.size() - cursor ||
            (i == target_index ? (count == 0U || count > decoded / range::kMin ||
                                  logical < range::kTokenBytes * count || logical > decoded)
                               : count != 0U))
            atom::refuse("range context row shape");
        const auto row_logical = i == target_index ? logical : decoded;
        if (mode == 0U ? size != row_logical : (mode != 1U || size == 0U || size >= row_logical))
            atom::refuse("range context row extent");
        rows[i] = {decoded, count, mode, checksum, wire.subspan(cursor, size)};
        cursor += size;
    }
    if (cursor != wire.size())
        atom::refuse("range context complete extent");
    Pair result;
    auto& base = result[base_index];
    base = detail::restore_row(rows[base_index], rows[base_index].decoded);
    if (atom::crc(base) != rows[base_index].checksum)
        atom::refuse("range context base checksum");
    const auto& row = rows[target_index];
    const auto body = detail::restore_row(row, logical);
    auto& target = result[target_index];
    target.reserve(row.decoded);
    std::size_t literal = range::kTokenBytes * row.count, previous = 0U, covered = 0U;
    for (std::size_t i = 0U; i < row.count; ++i) {
        const auto at = range::kTokenBytes * i;
        const auto start = static_cast<std::size_t>(atom::get(body, at, 2U)),
                   from = static_cast<std::size_t>(atom::get(body, at + 2U, 2U)),
                   length = static_cast<std::size_t>(atom::get(body, at + 4U, 2U)) + 1U;
        if (start < previous || start > row.decoded || length < range::kMin || length > row.decoded - start ||
            from > base.size() || length > base.size() - from || literal > body.size() ||
            start - previous > body.size() - literal)
            atom::refuse("range context coordinate");
        atom::append(target, std::span(body).subspan(literal, start - previous));
        literal += start - previous;
        atom::append(target, std::span(base).subspan(from, length));
        previous = start + length;
        covered += length;
    }
    if (literal > body.size() || row.decoded - previous != body.size() - literal ||
        range::kTokenBytes * row.count + row.decoded - covered != logical)
        atom::refuse("range context literal coverage");
    atom::append(target, std::span(body).subspan(literal));
    if (target.size() != row.decoded || atom::crc(target) != row.checksum)
        atom::refuse("range context target checksum");
    return result;
}
inline Pair decode_chosen(std::span<const std::byte> wire) {
    if (wire.size() < kMagic.size())
        atom::refuse("range context marker");
    const auto matches = [&](const auto& marker) { return std::equal(marker.begin(), marker.end(), wire.begin()); };
    if (matches(kMagic))
        return decode(wire);
    if (matches(context::kMagic))
        return context::decode(wire);
    if (matches(range::kMagic))
        return range::decode(wire);
    if (matches(gap::kMagic))
        return gap::decode(wire);
    if (matches(atom::kMagic))
        return atom::decode(wire);
    atom::refuse("range context marker");
}
}  // namespace flitzzip::research::direct_context_range

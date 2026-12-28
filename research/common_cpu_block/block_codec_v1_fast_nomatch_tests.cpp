// Original exact V1 no-match fast path correctness controls only.
#include "block_codec_v1_fast_nomatch.hpp"
#include "block_codec_v1_test_fixtures.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <source_location>
#include <utility>
#include <vector>

namespace {
namespace v = flitz::codec::v1;
namespace td = flitz::codec::v1::test_data;
using v::Byte;
using v::Status;
using v::View;
using Bytes = std::vector<Byte>;
std::size_t checks = 0U, cases = 0U, no_match = 0U, matched = 0U, small = 0U, late_rows = 0U, full_reads = 0U,
            slice_reads = 0U, refused = 0U, raw_bytes = 0U, selected_bytes = 0U;
void check(bool good, std::source_location where = std::source_location::current()) {
    ++checks;
    if (!good) {
        std::cerr << "FAST_NOMATCH_CHECK case=" << cases << " line=" << where.line() << " ordinal=" << checks << '\n';
        std::abort();
    }
}
[[nodiscard]] bool equal(View a, View b) {
    return std::ranges::equal(a, b);
}
[[nodiscard]] bool filled(View b, Byte value) {
    return std::ranges::all_of(b, [&](Byte item) { return item == value; });
}
[[nodiscard]] bool identical(const v::EncodeResult& a, const v::EncodeResult& b) {
    return a.status == b.status && a.meta == b.meta && a.written == b.written && a.work == b.work;
}
// Independent complete exact key set, sorted by key and ordinal. Earliest
// second occurrence is independent of the maintained predecessor owner.
[[nodiscard]] std::size_t first_repeat(View source) {
    std::vector<std::pair<std::uint32_t, std::size_t>> keys;
    if (source.size() >= 4U)
        keys.resize(source.size() - 3U);
    for (std::size_t i = 0U; i < keys.size(); ++i) {
        std::uint32_t key = 0U;
        for (std::size_t j = 0U; j < 4U; ++j)
            key = (key << 8U) | std::to_integer<std::uint32_t>(source[i + j]);
        keys[i] = {key, i};
    }
    std::ranges::sort(keys);
    auto first = source.size();
    for (std::size_t i = 1U; i < keys.size(); ++i)
        if (keys[i - 1U].first == keys[i].first)
            first = (std::min)(first, keys[i].second);
    return first;
}
[[nodiscard]] Bytes unique_four() {
    // Exact frozen Euler traversal of all 16^4 directed edges, independently
    // verifies repeat absence before using it as a source proof control.
    std::array<std::uint32_t, 4096U> next{};
    std::vector<std::uint32_t> nodes{0U};
    Bytes digits, result;
    digits.reserve(65536U);
    result.reserve(65536U);
    while (!nodes.empty()) {
        const auto node = nodes.back();
        auto& edge = next[node];
        if (edge < 16U) {
            const auto d = edge;
            ++edge;
            nodes.push_back((16U * node + d) % 4096U);
            digits.push_back(Byte{static_cast<unsigned char>(d)});
        } else {
            nodes.pop_back();
            if (!digits.empty()) {
                result.push_back(digits.back());
                digits.pop_back();
            }
        }
    }
    check(result.size() == 65536U);
    std::reverse(result.begin(), result.end());
    check(first_repeat(result) == result.size());
    return result;
}
void cold(View wire, View source, const v::Meta& meta) {
    const std::atomic_bool stop{false};
    const auto parsed = v::inspect(wire);
    check(parsed.status == Status::ok && parsed.meta == meta && meta.logical == source.size() &&
          meta.digest == td::hash(source));
    const auto envelope = td::envelope(source, static_cast<std::uint32_t>(meta.codec), wire.subspan(v::fixed));
    check(equal(wire, envelope));
    Bytes out(source.size(), Byte{0x13U});
    check(v::decode(wire, meta, 0U, out, v::decode_named, stop) == Status::ok && equal(out, source));
    ++full_reads;
    const auto split = source.size() > 1U ? source.size() / 2U : 1U;
    Bytes first(split, Byte{0x24U});
    check(v::decode(wire, meta, 0U, first, v::decode_named, stop) == Status::ok && equal(first, source.first(split)));
    ++slice_reads;
    if (split < source.size()) {
        Bytes rest(source.size() - split, Byte{0x35U});
        check(v::decode(wire, meta, split, rest, v::decode_named, stop) == Status::ok &&
              equal(rest, source.subspan(split)));
        ++slice_reads;
    }
}
void trial(View source, bool late = false) {
    ++cases;
    const auto first = first_repeat(source);
    if (late) {
        check(first >= 65529U && first < source.size());
        ++late_rows;
    }
    const std::atomic_bool stop{false};
    Bytes old_buffer(v::fixed + source.size(), Byte{0xa5U}), candidate(old_buffer.size(), Byte{0x5aU});
    const auto old = v::encode(source, old_buffer, v::encode_named, stop);
    const auto fast = v::encode_nomatch_fast(source, candidate, v::encode_named, stop);
    check(old.status == Status::ok && identical(old, fast.selected) &&
          filled(View{old_buffer}.subspan(old.written), Byte{0xa5U}) &&
          filled(View{candidate}.subspan(fast.selected.written), Byte{0x5aU}));
    const auto old_wire = View{old_buffer}.first(old.written), fast_wire = View{candidate}.first(fast.selected.written);
    check(equal(old_wire, fast_wire));
    const bool expected_proof = source.size() > 92U && first == source.size();
    check(fast.no_match_proof == expected_proof);
    if (expected_proof) {
        ++no_match;
        check(old.meta.codec == v::Codec::raw && old.work.plan == v::PlanState::no_phrases &&
              old.work.graph_candidates == 0U && old.work.graph_comparisons == 0U && old.work.graph_verified == 0U &&
              old.work.phrases == 0U && old.work.offered_mask == 1U && old.work.attempted_mask == 0U &&
              old.written == source.size() + v::fixed);
    } else if (source.size() <= 92U) {
        ++small;
        check(old.work.plan == v::PlanState::small && !fast.no_match_proof);
    } else {
        ++matched;
        check(first < source.size() && old.work.graph_candidates > 0U && !fast.no_match_proof);
    }
    raw_bytes += source.size() + v::fixed;
    selected_bytes += old.written;
    cold(old_wire, source, old.meta);
    cold(fast_wire, source, fast.selected.meta);
}
void negative() {
    const std::atomic_bool stop{false}, stopped{true};
    const Bytes source(93U, Byte{0x41U}), too_large(v::maximum + 1U, Byte{0x41U});
    Bytes old_out(v::fixed + source.size(), Byte{0x96U}), fast_out(old_out);
    const auto before = old_out;
    const auto after = [&](const v::EncodeResult& old, const v::FastNoMatchResult& fast, Status why) {
        check(old.status == why && identical(old, fast.selected) && old.meta == v::Meta{} && old.written == 0U &&
              old.work == v::Work{} && !fast.no_match_proof && equal(old_out, before) && equal(fast_out, before));
        ++refused;
    };
    after(v::encode(source, old_out, v::encode_named - 1U, stop),
          v::encode_nomatch_fast(source, fast_out, v::encode_named - 1U, stop), Status::budget);
    after(v::encode(source, old_out, v::maximum_named + 1U, stop),
          v::encode_nomatch_fast(source, fast_out, v::maximum_named + 1U, stop), Status::budget);
    after(v::encode(source, old_out, v::encode_named, stopped),
          v::encode_nomatch_fast(source, fast_out, v::encode_named, stopped), Status::cancelled);
    after(v::encode({}, old_out, v::encode_named, stop), v::encode_nomatch_fast({}, fast_out, v::encode_named, stop),
          Status::extent);
    after(v::encode(too_large, old_out, v::encode_named, stop),
          v::encode_nomatch_fast(too_large, fast_out, v::encode_named, stop), Status::extent);
    after(v::encode(source, v::Mutable{old_out}.first(old_out.size() - 1U), v::encode_named, stop),
          v::encode_nomatch_fast(source, v::Mutable{fast_out}.first(fast_out.size() - 1U), v::encode_named, stop),
          Status::extent);
    after(v::encode(View{old_out}.first(source.size()), old_out, v::encode_named, stop),
          v::encode_nomatch_fast(View{fast_out}.first(source.size()), fast_out, v::encode_named, stop), Status::alias);
}
}  // namespace
int main() {
    for (std::size_t i = 0U; i < td::fresh_specs.size(); ++i) {
        const auto source = td::fresh(i);
        check(source.size() == td::fresh_specs[i].size && td::hash_hex(source) == td::fresh_specs[i].source_sha);
        trial(source);
    }
    const auto unique = unique_four();
    trial(unique);
    Bytes late(unique.begin(), unique.begin() + 65532);
    late.insert(late.end(), unique.begin(), unique.begin() + 4);
    check(late.size() == 65536U);
    trial(late, true);
    Bytes witness(4113U);
    for (std::size_t i = 0U; i < 9U; ++i) {
        witness[8U + i] = Byte{static_cast<unsigned char>(i + 1U)};
        witness[4104U + i] = Byte{static_cast<unsigned char>(i + 1U)};
        if (i < 8U)
            witness[4096U + i] = Byte{static_cast<unsigned char>(i + 1U)};
    }
    trial(witness);
    Bytes boundary(93U);
    for (std::size_t i = 0U; i < boundary.size(); ++i)
        boundary[i] = Byte{static_cast<unsigned char>(i)};
    trial(boundary);
    negative();
    check(cases == 16U && no_match + matched + small == cases && no_match >= 2U && matched >= 1U && late_rows == 1U &&
          refused == 7U && full_reads == 32U && slice_reads == 62U && raw_bytes >= selected_bytes);
    std::cout << "FLITZ_FAST_NOMATCH_V1_PASS fixtures=" << cases << " checks=" << checks << " raw=" << raw_bytes
              << " exact_selected=" << selected_bytes << " no_match=" << no_match << " matched=" << matched
              << " small=" << small << " late=" << late_rows << " full=" << full_reads << " slices=" << slice_reads
              << " refused=" << refused << " wire_work=IDENTICAL corpus=NO device=NO timing=NO\n";
}

#include "owned_paid_record_lane_v1.hpp"

#include "block_codec_v1_fast_nomatch.hpp"
#include "owned_v2_sha256.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace flitz::research::paid_record_lane_v1 {
namespace sha = flitz::research::app_owned_v2::digest;
static_assert(sha::maximum == 65599U);
std::optional<Digest> hash_frame(View frame) noexcept {
    if (frame.size() <= sha::maximum)
        return sha::sha256(frame);
    if (frame.size() != maximum_frame)
        return std::nullopt;
    // The only additional admitted extent is exactly1025 complete SHA blocks.
    // Reuse the exact original standard compression recurrence. Padding here
    // is one whole final block with big-endian bit length, no dynamic owner.
    static_assert(maximum_frame % 64U == 0U);
    sha::detail::Hash state{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                            0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U};
    for (std::size_t at = 0U; at < frame.size(); at += 64U)
        sha::detail::sha_block(state, std::span<const Byte, 64U>{frame.data() + at, 64U});
    std::array<Byte, 64U> last{};
    last[0] = Byte{0x80U};
    auto bits = static_cast<std::uint64_t>(maximum_frame) * 8U;
    for (std::size_t i = 0U; i < 8U; ++i) {
        last[63U - i] = static_cast<Byte>(bits & 255U);
        bits >>= 8U;
    }
    sha::detail::sha_block(state, last);
    Digest result{};
    for (std::size_t i = 0U; i < state.size(); ++i)
        for (std::size_t j = 0U; j < 4U; ++j)
            result[4U * i + j] = static_cast<Byte>((state[i] >> (8U * (3U - j))) & 255U);
    return result;
}
namespace {
using Bytes = std::vector<Byte>;
using Descriptor = std::array<Byte, descriptor_bytes>;
constexpr std::array<std::uint8_t, 8U> widths{3U, 5U, 6U, 9U, 12U, 16U, 24U, 32U};
constexpr std::array<Byte, 8U> magic{Byte{'F'}, Byte{'L'}, Byte{'R'}, Byte{'L'},
                                     Byte{'C'}, Byte{'0'}, Byte{'0'}, Byte{'1'}};
struct Refusal {
    Status status;
};
void need(bool good, Status fail = Status::internal) {
    if (!good)
        throw Refusal{fail};
}
void check_stop(Cancel stop) {
    need(!stop.load(std::memory_order_seq_cst), Status::cancelled);
}
[[nodiscard]] bool overlaps(View a, View b) noexcept {
    if (a.empty() || b.empty())
        return false;
    const auto less = std::less<const void*>{};
    return less(a.data(), b.data() + b.size()) && less(b.data(), a.data() + a.size());
}
[[nodiscard]] bool alias(View a, View b, View c, Cancel stop) noexcept {
    const auto flag = std::as_bytes(std::span<const std::atomic_bool, 1U>{std::addressof(stop), 1U});
    return overlaps(a, b) || overlaps(a, c) || overlaps(b, c) || overlaps(a, flag) || overlaps(b, flag) ||
           overlaps(c, flag);
}
[[nodiscard]] Digest hash(View bytes) {
    auto h = hash_frame(bytes);
    need(h.has_value(), Status::source);
    return *h;
}
[[nodiscard]] bool width_allowed(std::uint8_t width) noexcept {
    return std::ranges::find(widths, width) != widths.end();
}
[[nodiscard]] Kind plan_kind(const Plan& plan, std::size_t logical) {
    need(logical > 0U && logical <= v::maximum, Status::descriptor);
    need(width_allowed(plan.width), Status::descriptor);
    const auto width = static_cast<std::size_t>(plan.width);
    need(logical / width >= minimum_rows, Status::descriptor);
    bool cross = false;
    for (std::size_t lane = 0U; lane < plan.modes.size(); ++lane) {
        const auto mode = static_cast<std::size_t>(plan.modes[lane]);
        if (lane >= width) {
            need(mode == 0U, Status::descriptor);
        } else {
            need(mode <= 6U && (mode <= 2U || mode - 2U <= std::min(lane, std::size_t{4U})), Status::descriptor);
            cross = cross || mode > 2U;
        }
    }
    return cross ? Kind::cross : Kind::no_cross;
}
[[nodiscard]] unsigned octet(Byte x) noexcept {
    return std::to_integer<unsigned>(x);
}
struct Value {
    unsigned value{};
    std::uint64_t reads{};
};
[[nodiscard]] Value residual(View bytes, std::size_t w, std::size_t row, std::size_t lane, std::size_t mode) noexcept {
    const auto at = row * w + lane;
    const auto raw = octet(bytes[at]);
    if (mode == 0U || (mode <= 2U && row % tile == 0U))
        return {raw, 1U};
    if (mode == 1U)
        return {raw ^ octet(bytes[at - w]), 2U};
    if (mode == 2U)
        return {(raw + 256U - octet(bytes[at - w])) & 255U, 2U};
    return {raw ^ octet(bytes[at - (mode - 2U)]), 2U};
}
struct Ranked {
    bool offered{};
    Plan plan{};
    std::uint64_t numerator{}, denominator{};
};
[[nodiscard]] bool better(const Ranked& a, const Ranked& b) noexcept {
    if (!b.offered)
        return true;
    const auto left = a.numerator * b.denominator, right = b.numerator * a.denominator;
    return left > right || (left == right && a.plan.width < b.plan.width);
}
struct Selection {
    Ranked no_cross{}, cross{};
    std::uint64_t values{}, cells{}, reads{};
};
[[nodiscard]] Selection select(View source, Cancel stop) {
    Selection s{};
    for (const auto w8 : widths) {
        check_stop(stop);
        const auto w = static_cast<std::size_t>(w8), rows = source.size() / w;
        if (rows < minimum_rows)
            continue;
        const auto m = std::min(rows, std::size_t{256U});
        Ranked a{true, Plan{w8, {}}, 0U, static_cast<std::uint64_t>(w) * m * m}, b = a;
        for (std::size_t lane = 0U; lane < w; ++lane) {
            std::array<std::uint64_t, 7U> scores{};
            const auto modes = 3U + std::min(lane, std::size_t{4U});
            for (std::size_t mode = 0U; mode < modes; ++mode) {
                std::array<std::uint32_t, 256U> hist{};
                for (std::size_t i = 0U; i < m; ++i) {
                    const auto row = (2U * i + 1U) * rows / (2U * m);
                    const auto q = residual(source, w, row, lane, mode);
                    ++hist[q.value];
                    ++s.values;
                    s.reads += q.reads;
                }
                for (const auto c : hist) {
                    scores[mode] += static_cast<std::uint64_t>(c) * c;
                    ++s.cells;
                }
            }
            std::size_t base = 0U, full = 0U;
            for (std::size_t mode = 1U; mode < modes; ++mode) {
                if (mode < 3U && scores[mode] > scores[base])
                    base = mode;
                if (scores[mode] > scores[full])
                    full = mode;
            }
            a.plan.modes[lane] = static_cast<std::uint8_t>(base);
            b.plan.modes[lane] = static_cast<std::uint8_t>(full);
            a.numerator += scores[base];
            b.numerator += scores[full];
        }
        need(plan_kind(a.plan, source.size()) == Kind::no_cross);
        need(a.numerator <= a.denominator && b.numerator <= b.denominator && a.denominator <= 2097152U);
        if (better(a, s.no_cross))
            s.no_cross = a;
        if (plan_kind(b.plan, source.size()) == Kind::cross && better(b, s.cross))
            s.cross = b;
    }
    need(s.values <= max_samples && s.cells <= max_samples && s.reads <= max_reads);
    check_stop(stop);
    return s;
}
[[nodiscard]] Bytes make_bytes(std::size_t n) {
    Bytes out(n);
    need(out.capacity() <= n);
    return out;
}
[[nodiscard]] Bytes transform(View input, const Plan& plan, bool inverse, Cancel stop) {
    static_cast<void>(plan_kind(plan, input.size()));
    const auto w = static_cast<std::size_t>(plan.width), rows = input.size() / w;
    auto out = make_bytes(input.size());
    for (std::size_t start = 0U; start < rows; start += tile) {
        check_stop(stop);
        const auto count = std::min(tile, rows - start);
        if (!inverse) {
            for (std::size_t j = 0U; j < w; ++j)
                for (std::size_t i = 0U; i < count; ++i)
                    out[start * w + j * count + i] =
                        static_cast<Byte>(residual(input, w, start + i, j, plan.modes[j]).value);
        } else {
            for (std::size_t i = 0U; i < count; ++i)
                for (std::size_t j = 0U; j < w; ++j) {
                    const auto at = (start + i) * w + j;
                    const auto mode = static_cast<std::size_t>(plan.modes[j]);
                    const auto x = octet(input[start * w + j * count + i]);
                    unsigned value = x;
                    if (mode == 1U && i != 0U)
                        value = x ^ octet(out[at - w]);
                    else if (mode == 2U && i != 0U)
                        value = (x + octet(out[at - w])) & 255U;
                    else if (mode > 2U)
                        value = x ^ octet(out[at - (mode - 2U)]);
                    out[at] = static_cast<Byte>(value);
                }
        }
    }
    std::ranges::copy(input.subspan(rows * w), out.begin() + static_cast<std::ptrdiff_t>(rows * w));
    check_stop(stop);
    return out;
}
[[nodiscard]] std::uint32_t word(View body, std::size_t at) {
    need(at <= body.size() && 4U <= body.size() - at, Status::descriptor);
    std::uint32_t x = 0U;
    for (std::size_t i = 0U; i < 4U; ++i)
        x |= std::to_integer<std::uint32_t>(body[at + i]) << (8U * i);
    return x;
}
void put(Mutable body, std::size_t at, std::uint32_t x) {
    need(at <= body.size() && 4U <= body.size() - at);
    for (std::size_t i = 0U; i < 4U; ++i) {
        body[at + i] = static_cast<Byte>(x & 255U);
        x >>= 8U;
    }
}
[[nodiscard]] Digest take_digest(View bytes, std::size_t at) {
    Digest out{};
    need(at <= bytes.size() && out.size() <= bytes.size() - at, Status::descriptor);
    std::ranges::copy(bytes.subspan(at, out.size()), out.begin());
    return out;
}
[[nodiscard]] Descriptor describe(Kind kind, const Plan& plan, std::size_t logical, Digest source, View frame) {
    need(logical > 0U && logical <= v::maximum && frame.size() > v::fixed && frame.size() <= logical + v::fixed);
    Descriptor out{};
    std::ranges::copy(magic, out.begin());
    out[8] = static_cast<Byte>(kind);
    if (kind != Kind::ordinary) {
        need(plan_kind(plan, logical) == kind);
        out[9] = static_cast<Byte>(plan.width);
        out[10] = Byte{7U};
        put(out, 16U, static_cast<std::uint32_t>(logical / plan.width));
        put(out, 20U, static_cast<std::uint32_t>(logical % plan.width));
        for (std::size_t j = 0U; j < plan.modes.size(); ++j)
            out[96U + j] = static_cast<Byte>(plan.modes[j]);
    } else {
        need(plan == Plan{});
    }
    put(out, 12U, static_cast<std::uint32_t>(logical));
    put(out, 24U, static_cast<std::uint32_t>(frame.size()));
    const auto fh = hash(frame);
    std::ranges::copy(fh, out.begin() + 32);
    std::ranges::copy(source, out.begin() + 64);
    return out;
}
struct Meta {
    Kind kind{};
    Plan plan{};
    std::size_t logical{};
    Digest source{};
    v::Meta frame{};
};
[[nodiscard]] Meta parse(View descriptor, Digest expected, View frame) {
    need(descriptor.size() == descriptor_bytes && frame.size() > v::fixed && frame.size() <= maximum_frame,
         Status::extent);
    need(hash(descriptor) == expected, Status::identity);
    need(std::ranges::equal(descriptor.first(magic.size()), magic) && descriptor[11] == Byte{} &&
             word(descriptor, 28U) == 0U,
         Status::descriptor);
    const auto kind = octet(descriptor[8]), w = octet(descriptor[9]), t = octet(descriptor[10]);
    const auto logical = static_cast<std::size_t>(word(descriptor, 12U));
    const auto rows = static_cast<std::size_t>(word(descriptor, 16U)),
               tail = static_cast<std::size_t>(word(descriptor, 20U));
    need(kind <= 2U && logical > 0U && logical <= v::maximum && frame.size() <= logical + v::fixed &&
             word(descriptor, 24U) == frame.size(),
         Status::descriptor);
    need(hash(frame) == take_digest(descriptor, 32U), Status::identity);
    Plan plan{static_cast<std::uint8_t>(w), {}};
    for (std::size_t j = 0U; j < plan.modes.size(); ++j)
        plan.modes[j] = std::to_integer<std::uint8_t>(descriptor[96U + j]);
    const auto k = static_cast<Kind>(kind);
    if (k == Kind::ordinary)
        need(plan == Plan{} && t == 0U && rows == 0U && tail == 0U, Status::descriptor);
    else {
        need(plan_kind(plan, logical) == k && t == 7U, Status::descriptor);
        need(rows == logical / w && tail == logical % w, Status::descriptor);
    }
    const auto source = take_digest(descriptor, 64U);
    const auto info = v::inspect(frame);
    need(info.status == v::Status::ok, Status::codec);
    need(info.meta.logical == logical && static_cast<std::uint32_t>(info.meta.codec) <= 5U, Status::identity);
    if (k == Kind::ordinary)
        need(info.meta.digest == source, Status::identity);
    return {k, plan, logical, source, info.meta};
}
[[nodiscard]] Status from_v(v::Status status) noexcept {
    switch (status) {
    case v::Status::ok:
        return Status::ok;
    case v::Status::alias:
        return Status::alias;
    case v::Status::extent:
        return Status::extent;
    case v::Status::budget:
        return Status::budget;
    case v::Status::cancelled:
        return Status::cancelled;
    case v::Status::identity:
        return Status::identity;
    case v::Status::source_digest:
        return Status::source;
    default:
        return Status::codec;
    }
}
[[nodiscard]] Bytes restore(View descriptor, Digest expected, View frame, Cancel stop) {
    check_stop(stop);
    const auto m = parse(descriptor, expected, frame);
    auto decoded = make_bytes(m.logical);
    const auto status = v::decode(frame, m.frame, 0U, decoded, v::decode_named, stop);
    need(status == v::Status::ok, from_v(status));
    need(hash(decoded) == m.frame.digest, Status::source);
    if (m.kind != Kind::ordinary) {
        auto original = transform(decoded, m.plan, true, stop);
        need(hash(original) == m.source, Status::source);
        check_stop(stop);
        return original;
    }
    need(hash(decoded) == m.source, Status::source);
    check_stop(stop);
    return decoded;
}
struct Quote {
    Arm arm{};
    Descriptor descriptor{};
    Bytes frame{};
};
[[nodiscard]] Quote quote(View source, Digest source_digest, Kind kind, const Ranked& ranked, Cancel stop) {
    check_stop(stop);
    Bytes transformed;
    View input = source;
    if (kind != Kind::ordinary) {
        need(ranked.offered && plan_kind(ranked.plan, source.size()) == kind);
        transformed = transform(source, ranked.plan, false, stop);
        input = transformed;
    }
    const auto input_digest = hash(input);
    Quote out{};
    out.frame = make_bytes(input.size() + v::fixed);
    const auto old = v::encode(input, out.frame, v::encode_named, stop);
    need(old.status == v::Status::ok, from_v(old.status));
    need(old.written > v::fixed && old.written <= out.frame.size() && old.meta.logical == input.size() &&
         old.meta.digest == input_digest);
    out.frame.resize(old.written);
    bool no_match = false;
    {
        auto fast = make_bytes(input.size() + v::fixed);
        const auto checked = v::encode_nomatch_fast(input, fast, v::encode_named, stop);
        need(checked.selected.status == v::Status::ok, from_v(checked.selected.status));
        need(checked.selected.meta == old.meta && checked.selected.written == old.written &&
                 checked.selected.work == old.work && std::ranges::equal(View{fast}.first(old.written), out.frame),
             Status::codec);
        no_match = checked.no_match_proof;
    }
    out.descriptor = describe(kind, ranked.plan, source.size(), source_digest, out.frame);
    const auto authority = hash(out.descriptor);
    {
        const auto cold = restore(out.descriptor, authority, out.frame, stop);
        need(std::ranges::equal(cold, source), Status::source);
    }
    const auto k = std::min(source.size(), std::size_t{17U});
    const std::array<std::size_t, 3U> offsets{0U, (source.size() - k) / 2U, source.size() - k};
    for (const auto offset : offsets) {
        const auto cold = restore(out.descriptor, authority, out.frame, stop);
        need(cold.size() == source.size() &&
                 std::ranges::equal(View{cold}.subspan(offset, k), source.subspan(offset, k)),
             Status::source);
    }
    out.arm = {true,
               no_match,
               ranked.plan,
               ranked.numerator,
               ranked.denominator,
               old.meta,
               old.work,
               old.written,
               old.written + paid_overhead,
               authority,
               1U,
               3U};
    check_stop(stop);
    return out;
}
[[nodiscard]] Result run_encode(View source, Mutable descriptor, Mutable frame_capacity, std::size_t named,
                                Cancel stop) {
    need(source.size() > 0U && source.size() <= v::maximum && descriptor.size() == descriptor_bytes &&
             frame_capacity.size() == source.size() + v::fixed,
         Status::extent);
    need(!alias(source, descriptor, frame_capacity, stop), Status::alias);
    need(named >= encode_named && named <= v::maximum_named, Status::budget);
    check_stop(stop);
    const auto source_digest = hash(source);
    const auto ranked = select(source, stop);
    Work work{};
    work.sample_values = ranked.values;
    work.histogram_cells = ranked.cells;
    work.raw_reads = ranked.reads;
    auto incumbent = quote(source, source_digest, Kind::ordinary, Ranked{}, stop);
    work.arms[0] = incumbent.arm;
    Kind selected = Kind::ordinary;
    if (ranked.no_cross.offered) {
        auto candidate = quote(source, source_digest, Kind::no_cross, ranked.no_cross, stop);
        work.arms[1] = candidate.arm;
        if (candidate.arm.paid < incumbent.arm.paid) {
            incumbent = std::move(candidate);
            selected = Kind::no_cross;
        }
    }
    work.strongest = selected;
    work.strongest_paid = incumbent.arm.paid;
    if (ranked.cross.offered) {
        auto candidate = quote(source, source_digest, Kind::cross, ranked.cross, stop);
        work.arms[2] = candidate.arm;
        if (candidate.arm.paid < incumbent.arm.paid) {
            incumbent = std::move(candidate);
            selected = Kind::cross;
        }
    }
    need(incumbent.frame.size() <= frame_capacity.size() && incumbent.arm.paid <= work.strongest_paid);
    work.selected_paid = incumbent.arm.paid;
    const Result result{Status::ok, selected, incumbent.frame.size(), incumbent.arm.descriptor_sha, work};
    check_stop(stop);
    std::ranges::copy(incumbent.descriptor, descriptor.begin());
    std::ranges::copy(incumbent.frame, frame_capacity.begin());
    return result;
}
}  // namespace
Result encode(View input, Mutable descriptor, Mutable frame_capacity, std::size_t named, Cancel stop) noexcept {
    try {
        return run_encode(input, descriptor, frame_capacity, named, stop);
    } catch (const Refusal& e) {
        return Result{e.status};
    } catch (...) {
        return Result{Status::internal};
    }
}
Status decode(View descriptor, Digest expected, View frame, std::size_t offset, Mutable output, std::size_t named,
              Cancel stop) noexcept {
    try {
        need(descriptor.size() == descriptor_bytes && frame.size() > v::fixed && frame.size() <= maximum_frame &&
                 !output.empty() && output.size() <= v::maximum,
             Status::extent);
        need(!alias(descriptor, frame, output, stop), Status::alias);
        need(named >= decode_named && named <= v::maximum_named, Status::budget);
        check_stop(stop);
        const auto shape = parse(descriptor, expected, frame);
        need(offset < shape.logical && output.size() <= shape.logical - offset, Status::extent);
        const auto cold = restore(descriptor, expected, frame, stop);
        need(cold.size() == shape.logical, Status::source);
        check_stop(stop);
        std::ranges::copy(View{cold}.subspan(offset, output.size()), output.begin());
        return Status::ok;
    } catch (const Refusal& e) {
        return e.status;
    } catch (...) {
        return Status::internal;
    }
}
}  // namespace flitz::research::paid_record_lane_v1

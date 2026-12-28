// Independent CR-JL complete frame: linked CR and packed half-open JL.
#pragma once
#include "cr_joint_literal_frame.hpp"
#include "cr_joint_schedule_frame_oracle.hpp"
#include "cr_jl_oracle.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitz::research::cr_joint_literal_frame_oracle {
namespace f = flitz::research::cr_joint_literal_frame;
namespace jo = flitz::research::cr_joint_literal::oracle;
namespace jd = jo::detail;
namespace jl = flitz::research::cr_joint_literal;
namespace prior = flitz::research::cr_joint_schedule_frame_oracle;
namespace s = flitz::research::cr_joint_schedule::oracle;
namespace co = flitz::research::context_rank_oracle;
namespace cd = co::detail;
namespace ac = flitz::research::adaptive_oracle;
namespace old = flitz::research::context_rank_frame_oracle;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
using co::ensure;
using f::Bytes;
using f::View;
inline constexpr std::size_t maximum = 65536U, named = 5528056U, fixed = 92U;
inline constexpr std::array<unsigned, 8U> kind{70U, 90U, 67U, 82U, 74U, 76U, 48U, 49U};
namespace detail {
using Sizes = std::array<std::size_t, 4U>;
struct Column {
    std::size_t logical{}, stored{}, offset{};
    std::uint32_t bits{}, mode{};
};
inline jl::View octets(View b) noexcept {
    return {reinterpret_cast<const unsigned char*>(b.data()), b.size()};
}
inline void sizes(std::size_t n, std::size_t c, const Sizes& raw) {
    ensure(c < 16384U);
    prior::detail::sizes(n, c, raw);
}
inline std::vector<jl::Phrase> known_plan(std::size_t n, const sp::Plan& p) {
    ensure(n > 0U && n <= maximum && p.phrases.size() < 16384U);
    std::vector<jl::Phrase> result;
    result.reserve(p.phrases.size());
    ensure(result.capacity() <= p.phrases.size());
    std::size_t used = 0U;
    for (const auto& row : p.phrases) {
        const auto end = static_cast<std::uint64_t>(row.start) + row.length;
        ensure(row.start >= used && end <= n && row.length >= 4U && row.distance > 0U && row.distance <= row.start);
        result.push_back({static_cast<std::uint32_t>(row.start - used), row.distance, row.length});
        used = static_cast<std::size_t>(end);
    }
    return result;
}
inline std::size_t generic_price(View literal) {
    ensure(literal.size() > 0U && literal.size() <= maximum);
    auto previous = ac::encode(literal, literal.size() - 1U);
    return previous ? previous->bytes.size() : literal.size();
}
inline std::size_t preflight(std::size_t n, std::size_t c, View control, View tags, View tail, View lengths,
                             std::size_t m) {
    sizes(n, c, {c + c + 1U, tags.size(), tail.size(), m});
    ensure(control.size() >= c + 1U && control.size() <= 3U * (c + 1U) && lengths.size() == 2U * c);
    cd::Controls runs{control};
    std::size_t left = n, remaining = m, tail_length = 0U;
    for (std::size_t i = 0U; i <= c; ++i) {
        auto run = runs.run();
        ensure(run <= left && run <= remaining);
        left -= run;
        remaining -= run;
        if (i == c)
            break;
        const auto copied = 4U + cd::word(lengths, i, c);
        ensure(left < n && copied <= left);
        left -= copied;
        tail_length += cd::extra(cd::byte(tags, i));
        ensure(tail_length <= 15U * c);
    }
    ensure(left == 0U && remaining == 0U && runs.cursor == control.size());
    cd::tail_pad(tail, tail_length);
    return tail_length;
}
struct Joint {
    Bytes output, distance;
    jl::Work literal{};
    co::Work rank{};
    std::size_t resolution{}, generic{};
    std::uint32_t reads{};
};
inline Joint restore(std::size_t n, std::size_t c, View control, View tags, View tail, View lengths, std::size_t m,
                     View wire, std::uint32_t bits, const std::atomic_bool* stop) {
    const auto tail_limit = preflight(n, c, control, tags, tail, lengths, m);
    const auto shape = jd::shape_from_literals(n, m);
    jd::Decoder reader(octets(wire), bits, shape);
    Joint result{{}, cd::fixed(2U * c, 2U * c), {}, {}, 0U, 0U, 0U};
    jl::Bytes output;
    output.reserve(n);
    ensure(output.capacity() <= n);
    Bytes literals;
    literals.reserve(m);
    ensure(literals.capacity() <= m);
    std::vector<jl::Phrase> plan;
    plan.reserve(c);
    ensure(plan.capacity() <= c);
    {
        cd::Links links;
        cd::History recent{};
        auto model = std::make_unique<jd::PackedModel>();
        cd::Controls controls{control};
        std::size_t bit = 0U;
        auto produce = [&](std::size_t distance) {
            const auto pos = output.size();
            ensure(pos < n && distance <= pos);
            const auto known = distance ? output[pos - distance] : std::uint8_t{0U};
            const auto complete = jd::decode_octet(*model, output, pos, known, distance, result.literal, reader, shape);
            if (distance == 0U) {
                ensure(literals.size() < m);
                literals.push_back(static_cast<std::byte>(complete));
            }
            links.add(std::as_bytes(std::span<const std::uint8_t>(output)), pos, result.rank);
            output.push_back(complete);
        };
        for (std::size_t i = 0U; i <= c; ++i) {
            s::independent::stop(stop);
            const auto run = controls.run();
            for (auto count = run; count != 0U; --count)
                produce(0U);
            if (i == c)
                break;
            const auto pos = output.size();
            const auto prefix = std::as_bytes(std::span<const std::uint8_t>(output));
            const auto tag = cd::byte(tags, i);
            std::size_t distance = 0U;
            if (tag < 4U) {
                ensure(tag < recent.size);
                distance = recent.newest[tag];
            } else if (tag < 12U) {
                auto from = links.head(prefix, pos);
                for (std::size_t step = 0U; step <= tag - 4U; ++step) {
                    ensure(from != cd::empty_position && from < pos);
                    ++result.resolution;
                    if (step == tag - 4U) {
                        distance = pos - from;
                        break;
                    }
                    from = links.previous(from);
                }
            } else {
                auto v = tag == 12U ? std::size_t{0U} : std::size_t{1U};
                for (std::size_t j = 0U; j < cd::extra(tag); ++j) {
                    ensure(bit < tail_limit);
                    v = 2U * v + cd::bit_at(tail, bit++);
                }
                distance = v + 1U;
            }
            const auto len = 4U + cd::word(lengths, i, c);
            ensure(distance > 0U && distance <= pos && len <= n - pos &&
                   cd::tag_for(links, recent, prefix, pos, distance, result.rank) == tag);
            result.distance[i] = static_cast<std::byte>((distance - 1U) % 256U);
            result.distance[i + c] = static_cast<std::byte>((distance - 1U) / 256U);
            recent.add(distance);
            plan.push_back({static_cast<std::uint32_t>(run), static_cast<std::uint32_t>(distance),
                            static_cast<std::uint32_t>(len)});
            for (auto count = len; count != 0U; --count)
                produce(distance);
        }
        ensure(output.size() == n && literals.size() == m && bit == tail_limit && controls.cursor == control.size() &&
               plan.size() == c);
        jd::verify_work(result.literal, n, shape);
        jd::require(bits == result.literal.renorm + 34U && reader.stream.at == bits - 2U, jl::Fault::bits);
    }
    result.rank.tail_bits = tail_limit;
    cd::finish(result.rank, c, n);
    ensure(result.resolution >= result.rank.ranked && result.resolution <= 8U * result.rank.ranked);
    result.reads = reader.stream.at;
    {
        auto check = jo::encode(output, plan, wire.size());
        ensure(check && check->bits == bits && check->work == result.literal &&
               std::ranges::equal(check->payload, octets(wire)));
    }
    result.generic = generic_price(literals);
    ensure(wire.size() < result.generic);
    const auto raw = std::as_bytes(std::span<const std::uint8_t>(output));
    result.output.assign(raw.begin(), raw.end());
    ensure(result.output.capacity() <= n);
    s::independent::stop(stop);
    return result;
}
struct Intermediate {
    f::Candidate candidate;
    Bytes known_distance;
};
inline std::optional<Intermediate> assemble(View source, const sp::Plan& p, sp::Lanes input,
                                            flitz::research::context_rank::Packed representation, std::size_t ceiling,
                                            std::size_t budget, const std::atomic_bool* stop) {
    const auto n = source.size(), c = p.phrases.size(), m = input[3].size();
    const Sizes shape{c + c + 1U, representation.tags.size(), representation.tail.size(), m};
    sizes(n, c, shape);
    const auto rw = representation.work;
    ensure(rw.repeat + rw.ranked + rw.fresh == c && rw.tail_bits <= 15U * c &&
           shape[2] == rw.tail_bits / 8U + static_cast<std::size_t>(rw.tail_bits % 8U != 0U) &&
           input[1].size() == 2U * c);
    if (ceiling <= fixed)
        return std::nullopt;
    auto schedule = s::encode({n, c, m}, input[0], input[2], ceiling - 1U - fixed, budget, stop);
    if (!schedule.retained) {
        s::independent::stop(stop);
        return std::nullopt;
    }
    ensure(schedule.payload.capacity() <= ceiling - 1U - fixed);
    auto extent = fixed + schedule.payload.size();
    ensure(extent < ceiling);
    std::array<old::detail::Column, 2U> cols{};
    std::array<Bytes, 2U> raw{std::move(representation.tags), std::move(representation.tail)};
    f::Work work{};
    work.prior_rows.schedule = schedule.work;
    work.prior_rows.schedule_stored = schedule.payload.size();
    work.prior_rows.schedule_bits = schedule.bits;
    work.prior_rows.distance = rw;
    for (std::size_t i = 0U; i < cols.size(); ++i) {
        s::independent::stop(stop);
        cols[i] = old::detail::row(std::move(raw[i]));
        const auto& col = cols[i];
        ensure(col.logical == shape[i + 1U] && col.payload.capacity() <= col.logical);
        if (col.payload.size() >= ceiling - extent)
            return std::nullopt;
        extent += col.payload.size();
        work.prior_rows.byte_logical += col.logical;
        work.prior_rows.byte_stored += col.payload.size();
        work.prior_rows.raw += static_cast<std::size_t>(col.mode == 0U);
        work.prior_rows.arithmetic += static_cast<std::size_t>(col.mode == 1U);
    }
    work.generic_literal = generic_price(input[3]);
    if (work.generic_literal <= 1U || ceiling - extent <= 1U)
        return std::nullopt;
    const auto cap = std::min(work.generic_literal - 1U, ceiling - extent - 1U);
    auto plan = known_plan(n, p);
    auto encoded = jo::encode(octets(source), plan, cap);
    if (!encoded) {
        s::independent::stop(stop);
        return std::nullopt;
    }
    ensure(encoded->payload.size() > 0U && encoded->payload.size() < work.generic_literal &&
           encoded->payload.size() <= cap && encoded->payload.capacity() <= cap);
    work.literal = encoded->work;
    work.literal_stored = encoded->payload.size();
    work.literal_bits = encoded->bits;
    work.read_bits = encoded->bits - 2U;
    extent += work.literal_stored;
    ensure(extent == fixed + work.prior_rows.schedule_stored + work.prior_rows.byte_stored + work.literal_stored &&
           extent < ceiling && extent < n);
    Bytes packet(extent);
    ensure(packet.capacity() <= extent);
    for (std::size_t i = 0U; i < kind.size(); ++i)
        packet[i] = static_cast<std::byte>(kind[i]);
    auto save = [&](std::size_t at, std::size_t v) { old::detail::save(packet, at, v); };
    save(8U, n);
    save(12U, c);
    save(16U, 4U);
    save(20U, 0U);
    save(24U, shape[0]);
    save(28U, schedule.payload.size());
    save(32U, schedule.bits);
    save(36U, 2U);
    std::size_t cursor = 88U;
    auto write = [&](View v) {
        ensure(cursor <= extent - 4U && v.size() <= extent - 4U - cursor);
        std::copy(v.begin(), v.end(), packet.begin() + static_cast<std::ptrdiff_t>(cursor));
        cursor += v.size();
    };
    write(schedule.payload);
    for (std::size_t i = 0U; i < cols.size(); ++i) {
        const auto& col = cols[i];
        const auto h = 40U + 16U * i;
        save(h, col.logical);
        save(h + 4U, col.payload.size());
        save(h + 8U, col.bits);
        save(h + 12U, col.mode);
        write(col.payload);
    }
    save(72U, m);
    save(76U, work.literal_stored);
    save(80U, encoded->bits);
    save(84U, 3U);
    write(std::as_bytes(std::span<const std::uint8_t>(encoded->payload)));
    ensure(cursor == extent - 4U);
    save(cursor, old::detail::crc32(View(packet).first(cursor)));
    s::independent::stop(stop);
    return Intermediate{{std::move(packet), work, 0U}, std::move(input[1])};
}
}  // namespace detail
[[nodiscard]] inline f::Restored decode(View packet, std::size_t budget, std::size_t output,
                                        const std::atomic_bool* stop = nullptr) {
    s::independent::stop(stop);
    ensure(budget >= named && packet.size() >= fixed && packet.size() < maximum);
    for (std::size_t i = 0U; i < kind.size(); ++i)
        ensure(std::to_integer<unsigned>(packet[i]) == kind[i]);
    auto load = [&](std::size_t at) { return old::detail::load(packet, at); };
    const auto n = static_cast<std::size_t>(load(8U)), c = static_cast<std::size_t>(load(12U));
    ensure(n > 0U && n <= maximum && c > 0U && c < 16384U && c <= n / 4U && packet.size() < n && n <= output &&
           output <= maximum && load(16U) == 4U && load(20U) == 0U);
    const auto finish = packet.size() - 4U;
    ensure(old::detail::crc32(packet.first(finish)) == load(finish));
    std::array<detail::Column, 4U> cols{};
    detail::Sizes sizes{};
    std::size_t at = 88U;
    for (std::size_t i = 0U; i < cols.size(); ++i) {
        const auto h = 24U + 16U * i;
        const auto l = static_cast<std::size_t>(load(h)), p = static_cast<std::size_t>(load(h + 4U));
        const auto k = load(h + 8U), mode = load(h + 12U);
        ensure(l <= maximum && at <= finish && p <= finish - at);
        const auto ceil = k / 8U + static_cast<std::size_t>(k % 8U != 0U);
        if (i == 0U)
            ensure(mode == 2U && p > 0U && k >= 34U && k <= 28U * n + 48U && p == ceil);
        else if (i == 3U)
            ensure(mode == 3U && l > 0U && p > 0U && p < l && k >= 34U && k <= 112U * l + 34U && p == ceil);
        else if (mode == 0U)
            ensure(p == l && k == 0U);
        else
            ensure(mode == 1U && l > 0U && p > 0U && p < l && k >= 34U && k <= 112U * l + 34U && p == ceil);
        cols[i] = {l, p, at, k, mode};
        sizes[i] = l;
        at += p;
    }
    ensure(at == finish);
    detail::sizes(n, c, sizes);
    const auto& first = cols.front();
    auto schedule = s::decode({n, c, sizes[3]}, packet.subspan(first.offset, first.stored), first.bits, budget, stop);
    f::Work work{};
    work.prior_rows.schedule = schedule.work;
    work.prior_rows.schedule_stored = first.stored;
    work.prior_rows.schedule_bits = first.bits;
    std::array<Bytes, 2U> lanes{};
    for (std::size_t i = 0U; i < lanes.size(); ++i) {
        s::independent::stop(stop);
        const auto& col = cols[i + 1U];
        const auto wire = packet.subspan(col.offset, col.stored);
        if (col.mode == 0U) {
            ensure(col.logical == 0U || !ac::encode(wire, col.logical - 1U));
            lanes[i].assign(wire.begin(), wire.end());
        } else
            lanes[i] = ac::decode(wire, col.bits, col.logical).bytes;
        ensure(lanes[i].size() == col.logical && lanes[i].capacity() <= col.logical);
        work.prior_rows.byte_logical += col.logical;
        work.prior_rows.byte_stored += col.stored;
        work.prior_rows.raw += static_cast<std::size_t>(col.mode == 0U);
        work.prior_rows.arithmetic += static_cast<std::size_t>(col.mode == 1U);
    }
    const auto& last = cols.back();
    auto cold = detail::restore(n, c, schedule.control, lanes[0], lanes[1], schedule.length, last.logical,
                                packet.subspan(last.offset, last.stored), last.bits, stop);
    work.prior_rows.distance = cold.rank;
    work.literal = cold.literal;
    work.generic_literal = cold.generic;
    work.literal_stored = last.stored;
    work.literal_bits = last.bits;
    work.read_bits = cold.reads;
    ensure(packet.size() ==
           fixed + work.prior_rows.schedule_stored + work.prior_rows.byte_stored + work.literal_stored);
    return {std::move(cold.output), std::move(cold.distance), work, cold.resolution};
}
[[nodiscard]] inline std::optional<f::Candidate> phrase(View source, const sp::Plan& plan, std::size_t incumbent,
                                                        f::Admission limits, const std::atomic_bool* stop = nullptr) {
    ensure(!source.empty() && source.size() <= maximum && incumbent > 0U && incumbent <= source.size() &&
           limits.named_bytes >= named && limits.body_cap >= incumbent && limits.body_cap <= maximum &&
           limits.output_cap >= source.size() && limits.output_cap <= maximum && limits.verify_bytes >= source.size() &&
           limits.verify_bytes <= maximum);
    s::independent::stop(stop);
    auto material = [&]() -> std::optional<detail::Intermediate> {
        auto raw = sp::pack_raw_lanes(source, plan, {114691U + sizeof(sp::Lanes), limits.verify_bytes});
        for (const auto& row : raw)
            ensure(row.capacity() <= row.size());
        const auto c = plan.phrases.size();
        {
            const auto previous = sp::decode_raw_lanes(source.size(), c, raw, limits.output_cap);
            ensure(previous.capacity() <= source.size() && std::ranges::equal(previous, source));
        }
        if (c == 0U || raw[3].empty() || incumbent <= fixed) {
            s::independent::stop(stop);
            return std::nullopt;
        }
        auto representation =
            co::encode(source, {raw[0], raw[1], raw[2], raw[3]}, c, {limits.named_bytes, limits.verify_bytes});
        s::independent::stop(stop);
        return detail::assemble(source, plan, std::move(raw), std::move(representation), incumbent, limits.named_bytes,
                                stop);
    }();
    if (!material) {
        s::independent::stop(stop);
        return std::nullopt;
    }
    auto cold = decode(material->candidate.body, limits.named_bytes, limits.output_cap, stop);
    ensure(cold.work == material->candidate.work && std::ranges::equal(cold.bytes, source) &&
           cold.distance_plane == material->known_distance);
    material->candidate.rank_resolution_probes = cold.rank_resolution_probes;
    s::independent::stop(stop);
    return std::move(material->candidate);
}
}  // namespace flitz::research::cr_joint_literal_frame_oracle

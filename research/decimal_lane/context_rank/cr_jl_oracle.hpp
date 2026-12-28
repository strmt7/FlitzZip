#pragma once

// Original independently structured half-open arithmetic and packed model.
#include "cr_jl_types.hpp"
#include <algorithm>
#include <functional>
#include <memory>
#include <new>
#include <utility>

namespace flitz::research::cr_joint_literal::oracle {
namespace detail {
inline void require(bool condition, Fault why) {
    if (!condition)
        throw Hold(why);
}
struct Shape {
    std::size_t literals{}, limit{}, extent{};
};
[[nodiscard]] inline Shape shape_from_literals(std::size_t n, std::size_t literals) {
    require(n > 0U && n <= kMaxLogical && literals > 0U && literals <= n, Fault::geometry);
    const auto limit = 112U * literals + 34U;
    return {literals, limit, (limit + 7U) / 8U};
}
[[nodiscard]] inline Shape shape(std::size_t n, Plan schedule) {
    require(n > 0U && n <= kMaxLogical && schedule.size() < 16384U, Fault::geometry);
    std::size_t used = 0U, copied = 0U;
    for (const Phrase& row : schedule) {
        const auto start = static_cast<std::uint64_t>(used) + row.run;
        const auto end = start + row.length;
        require(start <= n && row.length >= 4U && end <= n && row.distance != 0U && row.distance <= start,
                Fault::geometry);
        used = static_cast<std::size_t>(end);
        copied += row.length;
    }
    return shape_from_literals(n, n - copied);
}
inline void check_input(View input, Plan plan) {
    std::size_t start = 0U;
    for (const Phrase& row : plan) {
        start += row.run;
        const auto end = start + row.length;
        const auto predecessor = start - row.distance;
        require(std::equal(input.begin() + static_cast<std::ptrdiff_t>(start),
                           input.begin() + static_cast<std::ptrdiff_t>(end),
                           input.begin() + static_cast<std::ptrdiff_t>(predecessor)),
                Fault::source);
        start = end;
    }
}
struct PackedModel {
    std::array<std::uint32_t, 196862U> words{};
    PackedModel() {
        words.fill(0x00010001U);
    }
    [[nodiscard]] static std::array<std::size_t, 4> slots(std::uint32_t second, std::uint32_t prev,
                                                          std::uint32_t node) {
        require(second <= 256U && prev <= 256U && node > 0U && node < 256U, Fault::model);
        const auto offset = static_cast<std::uint64_t>(node) - 1U;
        const auto key = (static_cast<std::uint64_t>(second) * 257U + prev) * 255U + offset;
        const auto hashed = static_cast<std::size_t>(((key * 2654435761ULL) & 0xffffffffULL) >> 16U);
        return {static_cast<std::size_t>(offset),
                255U + static_cast<std::size_t>(prev) * 255U + static_cast<std::size_t>(offset), 65790U + hashed,
                131326U + hashed};
    }
    [[nodiscard]] std::uint32_t mix(const std::array<std::size_t, 4>& locations) const {
        constexpr std::array<std::uint32_t, 4> caps{8U, 32U, 64U, 32U};
        std::uint64_t weighted = 0U, weights = 0U;
        for (std::size_t j = 0U; j < locations.size(); ++j) {
            const auto v = words[locations[j]], z = v & 65535U, o = v >> 16U, count = z + o;
            require(z > 0U && o > 0U && count <= 1023U, Fault::model);
            const auto q = std::clamp(4096U * z / count, 1U, 4095U);
            const auto weight = j == 0U ? 8U : (std::min)(caps[j], count - 2U);
            weighted += static_cast<std::uint64_t>(weight) * q;
            weights += weight;
        }
        return std::clamp(static_cast<std::uint32_t>(weighted / weights), 1U, 4095U);
    }
    void increment(const std::array<std::size_t, 4>& slots, unsigned bit, bool copied, Work& work) {
        auto first = copied ? std::size_t{3U} : std::size_t{0U};
        for (auto j = first; j < slots.size(); ++j) {
            auto& word = words[slots[j]];
            auto zero = word & 65535U, one = word >> 16U;
            require(bit < 2U && zero && one && zero + one <= 1023U, Fault::model);
            zero += 1U - bit;
            one += bit;
            if (zero + one == 1024U) {
                zero = (zero + 1U) >> 1U;
                one = (one + 1U) >> 1U;
                ++work.rescales[j];
            }
            require(zero && one && zero + one <= 1023U, Fault::model);
            word = (one << 16U) | zero;
            ++work.updates[j];
        }
        if (copied)
            ++work.training;
        else
            ++work.decisions;
    }
};
static_assert(sizeof(PackedModel) == kModelBytes);
inline constexpr std::uint64_t qtr = 0x40000000ULL, mid = 0x80000000ULL, top = 0x100000000ULL;
struct Full {};
struct WireWriter {
    Bytes bytes;
    std::uint32_t used = 0U;
    explicit WireWriter(std::size_t capacity) : bytes(capacity) {
        require(bytes.capacity() <= capacity, Fault::capacity);
    }
    void put(unsigned value) {
        if (used / 8U >= bytes.size())
            throw Full{};
        const auto at = static_cast<std::size_t>(used / 8U);
        const auto place = 7U - used % 8U;
        bytes[at] = static_cast<std::uint8_t>(bytes[at] | (value << place));
        ++used;
    }
    [[nodiscard]] Bytes release() {
        bytes.resize((static_cast<std::size_t>(used) + 7U) / 8U);
        return std::move(bytes);
    }
};
struct Encoder {
    std::uint64_t lower = 0U, upper = top;
    std::uint32_t deferred = 0U;
    WireWriter stream;
    explicit Encoder(std::size_t cap) : stream(cap) {}
    void emit(unsigned bit) {
        stream.put(bit);
        while (deferred) {
            stream.put(bit ^ 1U);
            --deferred;
        }
    }
    void digit(unsigned bit, std::uint32_t frequency, Work& w, const Shape& bounds) {
        require(upper - lower >= qtr && frequency > 0U && frequency < 4096U, Fault::interval);
        const auto pivot = lower + (upper - lower) * frequency / 4096U;
        require(pivot > lower && pivot < upper, Fault::interval);
        if (bit)
            lower = pivot;
        else
            upper = pivot;
        unsigned steps = 0U;
        while (true) {
            std::uint64_t bias = 0U;
            if (upper <= mid)
                emit(0U);
            else if (lower >= mid) {
                bias = mid;
                emit(1U);
            } else if (lower >= qtr && upper <= 3U * qtr) {
                bias = qtr;
                ++deferred;
                w.max_pending = (std::max)(w.max_pending, deferred);
            } else
                break;
            lower = 2U * (lower - bias);
            upper = 2U * (upper - bias);
            ++steps;
            ++w.renorm;
            require(steps <= 14U && w.renorm <= bounds.limit - 34U, Fault::interval);
        }
        require(upper - lower >= qtr, Fault::interval);
    }
    [[nodiscard]] Encoded finish(Work w) {
        require(deferred <= w.renorm && stream.used == w.renorm - deferred, Fault::bits);
        ++deferred;
        emit(lower >= qtr ? 1U : 0U);
        for (unsigned j = 0U; j < 32U; ++j)
            stream.put(0U);
        require(stream.used == w.renorm + 34U, Fault::bits);
        return {stream.release(), stream.used, w};
    }
};
struct WireReader {
    View bytes;
    std::uint32_t limit{}, at{};
    [[nodiscard]] unsigned peek(std::uint32_t bit) const {
        return (static_cast<unsigned>(bytes[bit >> 3U]) >> (7U - (bit & 7U))) & 1U;
    }
    WireReader(View wire, std::uint32_t bits, const Shape& bounds) : bytes(wire), limit(bits) {
        require(limit >= 34U && limit <= bounds.limit && bytes.size() == (static_cast<std::size_t>(limit) + 7U) / 8U,
                Fault::bits);
        for (auto p = limit - 32U; p < limit; ++p)
            require(peek(p) == 0U, Fault::suffix);
        const auto physical = static_cast<std::uint32_t>(bytes.size() * 8U);
        for (auto p = limit; p < physical; ++p)
            require(peek(p) == 0U, Fault::padding);
    }
    [[nodiscard]] unsigned next() {
        require(at < limit, Fault::bits);
        const auto digit = peek(at);
        ++at;
        return digit;
    }
};
struct Decoder {
    std::uint64_t lower = 0U, upper = top, code = 0U;
    std::uint32_t deferred = 0U;
    WireReader stream;
    Decoder(View wire, std::uint32_t bits, const Shape& bounds) : stream(wire, bits, bounds) {
        for (unsigned j = 0U; j < 32U; ++j)
            code = code * 2U + stream.next();
    }
    [[nodiscard]] unsigned digit(std::uint32_t frequency, Work& w, const Shape& bounds) {
        require(code >= lower && code < upper && upper - lower >= qtr && frequency > 0U && frequency < 4096U,
                Fault::interval);
        const auto pivot = lower + (upper - lower) * frequency / 4096U;
        require(pivot > lower && pivot < upper, Fault::interval);
        const unsigned bit = code >= pivot ? 1U : 0U;
        if (bit)
            lower = pivot;
        else
            upper = pivot;
        unsigned steps = 0U;
        for (;;) {
            std::uint64_t bias = 0U;
            if (upper <= mid)
                deferred = 0U;
            else if (lower >= mid) {
                bias = mid;
                deferred = 0U;
            } else if (lower >= qtr && upper <= 3U * qtr) {
                bias = qtr;
                ++deferred;
                w.max_pending = (std::max)(w.max_pending, deferred);
            } else
                break;
            require(code >= bias && code - bias < mid, Fault::interval);
            code = (code - bias) * 2U + stream.next();
            lower = 2U * (lower - bias);
            upper = 2U * (upper - bias);
            require(code >= lower && code < upper, Fault::interval);
            ++steps;
            ++w.renorm;
            require(steps <= 14U && w.renorm <= bounds.limit - 34U, Fault::interval);
        }
        require(upper - lower >= qtr, Fault::interval);
        return bit;
    }
};
template <class Visit> inline void traverse(std::size_t n, Plan schedule, Visit&& visit) {
    std::size_t end = 0U;
    for (const auto& row : schedule) {
        const auto literalsEnd = end + row.run, matchEnd = literalsEnd + row.length;
        while (end < literalsEnd) {
            visit(end, 0U);
            ++end;
        }
        while (end < matchEnd) {
            visit(end, row.distance);
            ++end;
        }
    }
    while (end < n) {
        visit(end, 0U);
        ++end;
    }
}
template <class Digit>
[[nodiscard]] inline std::uint8_t process(PackedModel& model, const Bytes& output, std::size_t position,
                                          std::uint8_t known, std::size_t distance, Work& w, Digit&& digit) {
    const auto previous = position == 0U ? 256U : static_cast<unsigned>(output[position - 1U]);
    const auto second = position < 2U ? 256U : static_cast<unsigned>(output[position - 2U]);
    std::uint32_t node = 1U;
    for (unsigned shift = 8U; shift != 0U; --shift) {
        const auto slots = PackedModel::slots(second, previous, node);
        auto bit = (static_cast<unsigned>(known) >> (shift - 1U)) & 1U;
        if (distance == 0U)
            bit = digit(bit, model.mix(slots));
        model.increment(slots, bit, distance != 0U, w);
        node = node * 2U + bit;
    }
    require(node >= 256U && node <= 511U, Fault::model);
    const auto result = static_cast<std::uint8_t>(node - 256U);
    if (distance == 0U)
        ++w.literal;
    else {
        require(result == known, Fault::model);
        ++w.copy;
    }
    return result;
}
// Separate packed/half-open causal byte route; only completed prefixes
// and copied predecessors supplied by the independently validated caller.
[[nodiscard]] inline std::uint8_t decode_octet(PackedModel& model, const Bytes& output, std::size_t position,
                                               std::uint8_t known, std::size_t distance, Work& work, Decoder& reader,
                                               const Shape& bounds) {
    return process(model, output, position, known, distance, work,
                   [&](unsigned, std::uint32_t f) { return reader.digit(f, work, bounds); });
}
inline void verify_work(Work w, std::size_t n, const Shape& bounds) {
    const auto literalBits = 8U * bounds.literals, copyBits = 8U * (n - bounds.literals);
    require(w.literal == bounds.literals && w.copy == n - bounds.literals && w.decisions == literalBits &&
                w.training == copyBits && w.updates[0] == literalBits && w.updates[1] == literalBits &&
                w.updates[2] == literalBits && w.updates[3] == 8U * n,
            Fault::model);
}
template <class T> [[nodiscard]] inline bool overlaps(std::span<const std::byte> source, T& dest) noexcept {
    if (source.empty())
        return false;
    const auto owner = std::as_bytes(std::span<T, 1>{&dest, 1U});
    const std::less<const void*> before{};
    return before(source.data(), owner.data() + owner.size()) && before(owner.data(), source.data() + source.size());
}
}  // namespace detail

[[nodiscard]] inline std::optional<Encoded> encode(View input, Plan schedule, std::size_t cap) {
    const auto bounds = detail::shape(input.size(), schedule);
    detail::require(cap <= bounds.extent, Fault::capacity);
    detail::check_input(input, schedule);
    try {
        Bytes output(input.size());
        detail::require(output.capacity() <= input.size(), Fault::capacity);
        auto model = std::make_unique<detail::PackedModel>();
        detail::Encoder writer(cap);
        Work work{};
        detail::traverse(input.size(), schedule, [&](std::size_t p, std::size_t distance) {
            const auto known = distance ? output[p - distance] : input[p];
            detail::require(known == input[p], Fault::source);
            output[p] = detail::process(*model, output, p, known, distance, work, [&](unsigned bit, std::uint32_t f) {
                writer.digit(bit, f, work, bounds);
                return bit;
            });
            detail::require(output[p] == known, Fault::source);
        });
        detail::verify_work(work, input.size(), bounds);
        return writer.finish(work);
    } catch (const detail::Full&) {
        return std::nullopt;
    }
}
[[nodiscard]] inline Decoded decode(View wire, std::uint32_t bits, std::size_t n, Plan schedule) {
    const auto bounds = detail::shape(n, schedule);
    detail::Decoder reader(wire, bits, bounds);  // validate bits/extent/suffix/pad before model allocation
    Bytes output(n);
    detail::require(output.capacity() <= n, Fault::capacity);
    Work work{};
    {
        auto model = std::make_unique<detail::PackedModel>();
        detail::traverse(n, schedule, [&](std::size_t p, std::size_t distance) {
            const auto known = distance ? output[p - distance] : std::uint8_t{0U};
            output[p] = detail::decode_octet(*model, output, p, known, distance, work, reader, bounds);
        });
        detail::verify_work(work, n, bounds);
        detail::require(bits == work.renorm + 34U && reader.stream.at == bits - 2U, Fault::bits);
    }
    const auto canonical = oracle::encode(output, schedule, wire.size());  // independent packed model retired first
    detail::require(canonical.has_value() && canonical->bits == bits && canonical->work == work &&
                        std::ranges::equal(canonical->payload, wire),
                    Fault::canonical);
    return {std::move(output), reader.stream.at, work};
}
[[nodiscard]] inline Status publish_offer(View input, Plan schedule, std::size_t cap, Encoded& destination) noexcept {
    if (destination.payload.capacity() != 0U || destination.bits != 0U || destination.work != Work{})
        return Status::dirty;
    if (detail::overlaps(std::as_bytes(input), destination) || detail::overlaps(std::as_bytes(schedule), destination))
        return Status::overlap;
    try {
        auto result = oracle::encode(input, schedule, cap);
        if (!result)
            return Status::no_offer;
        destination = std::move(*result);
        return Status::success;
    } catch (const Hold&) {
        return Status::refused;
    } catch (const std::bad_alloc&) {
        return Status::refused;
    }
}
[[nodiscard]] inline Status publish_restore(View wire, std::uint32_t bits, std::size_t n, Plan schedule,
                                            Decoded& destination) noexcept {
    if (destination.output.capacity() != 0U || destination.read_bits != 0U || destination.work != Work{})
        return Status::dirty;
    if (detail::overlaps(std::as_bytes(wire), destination) || detail::overlaps(std::as_bytes(schedule), destination))
        return Status::overlap;
    try {
        auto result = oracle::decode(wire, bits, n, schedule);
        destination = std::move(result);
        return Status::success;
    } catch (const Hold&) {
        return Status::refused;
    } catch (const std::bad_alloc&) {
        return Status::refused;
    }
}
}  // namespace flitz::research::cr_joint_literal::oracle

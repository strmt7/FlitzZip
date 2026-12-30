#pragma once

// A separately expressed original integer reference for the private T21-A
// arithmetic stream. Half-open 64-bit intervals and packed count cells,
// rather than the inclusive 32-bit production-shaped scalar representation.
// No candidate encoder/decoder is invoked by this reference.
#include "adaptive_context_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitz::research::adaptive_oracle {
using adaptive_context::Bytes;
using adaptive_context::View;
using adaptive_context::Work;
inline constexpr std::uint64_t full = 4294967296ULL, half = full / 2U, quarter = half / 2U;
inline constexpr std::size_t cells = 255U + 65535U + 65536U;
inline constexpr std::size_t max_source = 65536U;
inline constexpr std::uint32_t max_renorm = 7340032U, max_bits = max_renorm + 34U;
inline constexpr std::size_t max_wire = (max_bits + 7U) / 8U;
struct Refused final : std::runtime_error {
    Refused() : std::runtime_error("private adaptive oracle refusal") {}
};
inline void ensure(bool value) {
    if (!value)
        throw Refused{};
}
namespace detail {
struct Table {
    std::array<std::uint32_t, cells> cell{};
    Table() {
        cell.fill(0x00010001U);
    }
};
static_assert(sizeof(Table) == 525304U);
struct Context {
    std::uint32_t older = 256U, recent = 256U;
    [[nodiscard]] std::array<std::size_t, 3U> locations(unsigned prefix) const {
        ensure(older <= 256U && recent <= 256U && prefix > 0U && prefix < 256U);
        const auto node = prefix - 1U;
        const auto mixed =
            (static_cast<std::uint64_t>((older * 257U + recent) * 255U + node) * 2654435761ULL) & 0xffffffffULL;
        return {node, 255U + recent * 255U + node, 65790U + static_cast<std::size_t>(mixed / 65536U)};
    }
    void byte(unsigned x) {
        ensure(x <= 255U);
        older = recent;
        recent = x;
    }
};
[[nodiscard]] inline std::uint32_t probability(const Table& model, const std::array<std::size_t, 3U>& at) {
    std::uint32_t weighted = 0U, weights = 0U;
    for (std::size_t k = 0U; k < at.size(); ++k) {
        ensure(at[k] < cells);
        const auto v = model.cell[at[k]], zeros = v & 65535U, ones = v >> 16U, observations = zeros + ones;
        ensure(zeros > 0U && ones > 0U && observations <= 1023U);
        const auto q = std::clamp(4096U * zeros / observations, 1U, 4095U);
        const auto w = k == 0U ? 8U : (std::min)(k == 1U ? 32U : 64U, observations - 2U);
        weighted += q * w;
        weights += w;
    }
    ensure(weights >= 8U && weights <= 104U && weighted <= 425880U);
    return std::clamp(weighted / weights, 1U, 4095U);
}
inline void update(Table& model, const std::array<std::size_t, 3U>& at, unsigned bit, Work& work) {
    ensure(bit <= 1U && work.decisions < 8U * max_source);
    for (auto index : at) {
        ensure(index < cells);
        const auto old = model.cell[index];
        std::uint32_t z = (old & 65535U) + (1U - bit), o = (old >> 16U) + bit;
        ensure(z > 0U && o > 0U && z + o <= 1024U);
        if (z + o == 1024U) {
            z = (z + 1U) / 2U;
            o = (o + 1U) / 2U;
            ++work.rescales;
        }
        ensure(z > 0U && o > 0U && z + o <= 1023U);
        model.cell[index] = (o << 16U) | z;
    }
    ++work.decisions;
}
struct Range {
    std::uint64_t begin = 0U, end = full;
    [[nodiscard]] std::uint64_t boundary(std::uint32_t f) const {
        ensure(begin < end && end <= full && end - begin >= quarter && f > 0U && f < 4096U);
        const auto middle = begin + (end - begin) * f / 4096U;
        ensure(begin < middle && middle < end);
        return middle;
    }
    void retain(std::uint64_t middle, unsigned bit) {
        ensure(begin < middle && middle < end && bit <= 1U);
        if (bit == 0U)
            end = middle;
        else
            begin = middle;
    }
    // 0/1 emit, 2 defer, 3 normalized. Half-open upper endpoint is exact.
    [[nodiscard]] unsigned shape() const noexcept {
        if (end <= half)
            return 0U;
        if (begin >= half)
            return 1U;
        if (begin >= quarter && end <= 3U * quarter)
            return 2U;
        return 3U;
    }
    [[nodiscard]] static std::uint64_t adjustment(unsigned kind) {
        ensure(kind < 3U);
        return kind == 1U ? half : (kind == 2U ? quarter : 0U);
    }
    void scale(unsigned kind) {
        const auto b = adjustment(kind);
        ensure(kind == shape() && begin >= b && end >= b && end - b <= half);
        begin = 2U * (begin - b);
        end = 2U * (end - b);
        ensure(begin < end && end <= full);
    }
};
struct Full final {};
struct Output {
    Bytes data;
    std::size_t cap;
    std::uint32_t position = 0U;
    explicit Output(std::size_t limit) : cap(limit) {
        ensure(cap <= max_wire);
        data.reserve(cap);
        ensure(data.capacity() <= cap);
    }
    void bit(unsigned b) {
        ensure(b <= 1U && position < max_bits);
        if (position % 8U == 0U) {
            if (data.size() >= cap)
                throw Full{};
            data.emplace_back(std::byte{0U});
        }
        if (b != 0U)
            data.back() |= static_cast<std::byte>(128U >> (position % 8U));
        ++position;
    }
    void emit(unsigned b, std::uint32_t& deferred) {
        bit(b);
        while (deferred > 0U) {
            bit(b ^ 1U);
            --deferred;
        }
    }
};
struct Input {
    View data;
    std::uint32_t limit, pos = 0U;
    Input(View bytes, std::uint32_t bits, std::size_t n) : data(bytes), limit(bits) {
        ensure(n <= max_source && limit >= 34U && limit <= 112U * n + 34U && data.size() == (limit + 7U) / 8U);
        for (auto i = limit - 32U; i < limit; ++i)
            ensure(at(i) == 0U);
        for (auto i = limit; i < static_cast<std::uint32_t>(data.size() * 8U); ++i)
            ensure(at(i) == 0U);
    }
    [[nodiscard]] unsigned at(std::uint32_t i) const {
        ensure(i / 8U < data.size());
        return (std::to_integer<unsigned>(data[i / 8U]) >> (7U - i % 8U)) & 1U;
    }
    [[nodiscard]] unsigned next() {
        ensure(pos < limit);
        return at(pos++);
    }
};
inline void trace(unsigned kind, std::uint32_t& pending, Work& work, unsigned& local) {
    ensure(local < 14U && work.renorm < max_renorm && kind < 3U);
    ++local;
    ++work.renorm;
    if (kind == 2U) {
        ensure(pending < max_renorm);
        ++pending;
        ++work.deferred;
        work.max_pending = (std::max)(work.max_pending, pending);
    }
}
}  // namespace detail
struct Stream {
    Bytes bytes;
    std::uint32_t bits{};
    Work work{};
};
[[nodiscard]] inline std::optional<Stream> encode(View plain, std::size_t cap) {
    ensure(plain.size() <= max_source && cap <= max_wire);
    try {
        auto table = std::make_unique<detail::Table>();
        detail::Context context{};
        detail::Range range{};
        detail::Output out(cap);
        Work work{};
        std::uint32_t pending = 0U;
        for (const auto item : plain) {
            const auto x = std::to_integer<unsigned>(item);
            unsigned node = 1U;
            for (unsigned mask = 128U; mask != 0U; mask >>= 1U) {
                const auto bit = (x & mask) != 0U ? 1U : 0U;
                const auto where = context.locations(node);
                range.retain(range.boundary(detail::probability(*table, where)), bit);
                unsigned local = 0U;
                while (range.shape() != 3U) {
                    const auto kind = range.shape();
                    detail::trace(kind, pending, work, local);
                    if (kind < 2U)
                        out.emit(kind, pending);
                    range.scale(kind);
                }
                ensure(range.end - range.begin >= quarter);
                detail::update(*table, where, bit, work);
                node = 2U * node + bit;
            }
            context.byte(x);
        }
        ensure(pending <= work.renorm && out.position == work.renorm - pending);
        ++pending;
        out.emit(range.begin < quarter ? 0U : 1U, pending);
        for (unsigned i = 0U; i < 32U; ++i)
            out.bit(0U);
        ensure(out.position == work.renorm + 34U);
        return Stream{std::move(out.data), out.position, work};
    } catch (const detail::Full&) {
        return std::nullopt;
    }
}
struct Plain {
    Bytes bytes;
    Work work{};
};
[[nodiscard]] inline Plain decode(View wire, std::uint32_t bits, std::size_t n) {
    detail::Input in(wire, bits, n);
    Bytes result(n);
    ensure(result.capacity() <= n);
    Work work{};
    {
        auto table = std::make_unique<detail::Table>();
        detail::Context context{};
        detail::Range range{};
        std::uint64_t code = 0U;
        for (unsigned i = 0U; i < 32U; ++i)
            code = 2U * code + in.next();
        std::uint32_t pending = 0U;
        for (auto& x : result) {
            unsigned value = 0U, node = 1U;
            for (unsigned k = 0U; k < 8U; ++k) {
                ensure(range.begin <= code && code < range.end);
                const auto where = context.locations(node);
                const auto middle = range.boundary(detail::probability(*table, where));
                const auto bit = code < middle ? 0U : 1U;
                range.retain(middle, bit);
                unsigned local = 0U;
                while (range.shape() != 3U) {
                    const auto kind = range.shape();
                    detail::trace(kind, pending, work, local);
                    if (kind < 2U)
                        pending = 0U;
                    const auto bias = detail::Range::adjustment(kind);
                    ensure(code >= bias && code - bias < half);
                    code = 2U * (code - bias) + in.next();
                    range.scale(kind);
                    ensure(range.begin <= code && code < range.end);
                }
                ensure(range.end - range.begin >= quarter);
                detail::update(*table, where, bit, work);
                value = 2U * value + bit;
                node = (1U << (k + 1U)) + value;
            }
            ensure(value <= 255U);
            x = static_cast<std::byte>(value);
            context.byte(value);
        }
        ensure(in.limit == work.renorm + 34U && in.pos == work.renorm + 32U && in.limit - in.pos == 2U);
        ensure(in.next() == 0U && in.next() == 0U && in.pos == in.limit);
    }
    const auto canonical = encode(result, wire.size());
    ensure(canonical.has_value() && canonical->bits == bits && canonical->work == work &&
           std::ranges::equal(canonical->bytes, wire));
    return {std::move(result), work};
}
}  // namespace flitz::research::adaptive_oracle

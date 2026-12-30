#pragma once

// Original private bounded adaptive-context research reference. No product
// format/default, device, third-party implementation or release authority.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitz::research::adaptive_context {
using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
inline constexpr std::size_t kMaxLogical = 65536U;
inline constexpr std::uint32_t kQuarter = 0x40000000U;
inline constexpr std::uint32_t kHalf = 0x80000000U;
inline constexpr std::uint32_t kThreeQuarter = 0xc0000000U;
inline constexpr std::uint32_t kTotal = 4096U;
inline constexpr std::uint32_t kMaxR = 14U * 8U * static_cast<std::uint32_t>(kMaxLogical);
inline constexpr std::uint32_t kMaxBits = kMaxR + 34U;
inline constexpr std::size_t kMaxWireBytes = (kMaxBits + 7U) / 8U;
inline constexpr std::size_t kModelBytes = 525304U;

enum class Fault : std::uint8_t { extent, model, interval, renorm, bits, suffix, padding, canonical, frame };
class Hold final : public std::runtime_error {
  public:
    explicit Hold(Fault why) : std::runtime_error("private adaptive context refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
inline void need(bool good, Fault why) {
    if (!good)
        throw Hold(why);
}
struct Work {
    std::uint32_t decisions{};
    std::uint32_t renorm{};
    std::uint32_t deferred{};
    std::uint32_t rescales{};
    std::uint32_t max_pending{};
    bool operator==(const Work&) const = default;
};
struct Encoded {
    Bytes bytes;
    std::uint32_t bits{};
    Work work{};
};
namespace detail {
struct Counts {
    std::uint16_t zero = 1U;
    std::uint16_t one = 1U;
    [[nodiscard]] std::uint32_t sum() const noexcept {
        return static_cast<std::uint32_t>(zero) + static_cast<std::uint32_t>(one);
    }
    [[nodiscard]] std::uint32_t probability() const {
        const auto n = sum();
        need(zero != 0U && one != 0U && n <= 1023U, Fault::model);
        return std::clamp(kTotal * static_cast<std::uint32_t>(zero) / n, 1U, kTotal - 1U);
    }
    void observe(bool bit, Work& work) {
        need(zero != 0U && one != 0U && sum() <= 1023U, Fault::model);
        auto& value = bit ? one : zero;
        ++value;
        if (sum() == 1024U) {
            zero = static_cast<std::uint16_t>((static_cast<std::uint32_t>(zero) + 1U) / 2U);
            one = static_cast<std::uint16_t>((static_cast<std::uint32_t>(one) + 1U) / 2U);
            need(zero != 0U && one != 0U && sum() <= 513U, Fault::model);
            ++work.rescales;
        }
    }
};
static_assert(sizeof(Counts) == 4U);
struct Predictor {
    std::array<Counts, 255U> order0{};
    std::array<Counts, 65535U> order1{};
    std::array<Counts, 65536U> order2{};
};
static_assert(sizeof(Predictor) == kModelBytes);
struct History {
    std::uint32_t a = 256U;  // second-last complete byte
    std::uint32_t b = 256U;  // last complete byte
    void advance(std::uint32_t value) {
        need(value <= 255U, Fault::model);
        a = b;
        b = value;
    }
};
struct Indices {
    std::size_t zero, one, two;
};
[[nodiscard]] inline Indices indices(History h, std::uint32_t prefix) {
    need(h.a <= 256U && h.b <= 256U && prefix >= 1U && prefix <= 255U, Fault::model);
    const auto base = prefix - 1U;
    const auto one = h.b * 255U + base;
    const auto key = (h.a * 257U + h.b) * 255U + base;
    const auto mixed = static_cast<std::uint32_t>(static_cast<std::uint64_t>(key) * 2654435761ULL);
    const auto two = mixed >> 16U;
    need(base < 255U && one < 65535U && key <= 16842494U && two < 65536U, Fault::model);
    return {base, one, two};
}
[[nodiscard]] inline std::uint32_t frequency(const Predictor& model, Indices i) {
    const auto& z = model.order0[i.zero];
    const auto& a = model.order1[i.one];
    const auto& b = model.order2[i.two];
    const auto q0 = z.probability(), q1 = a.probability(), q2 = b.probability();
    const auto w1 = (std::min)(32U, a.sum() - 2U), w2 = (std::min)(64U, b.sum() - 2U);
    return std::clamp((8U * q0 + w1 * q1 + w2 * q2) / (8U + w1 + w2), 1U, kTotal - 1U);
}
inline void observe(Predictor& model, Indices i, bool bit, Work& work) {
    model.order0[i.zero].observe(bit, work);
    model.order1[i.one].observe(bit, work);
    model.order2[i.two].observe(bit, work);
    need(work.decisions < 8U * kMaxLogical, Fault::model);
    ++work.decisions;
}
struct Interval {
    std::uint32_t low = 0U, high = std::numeric_limits<std::uint32_t>::max();
    [[nodiscard]] std::uint64_t span() const {
        need(low <= high, Fault::interval);
        return static_cast<std::uint64_t>(high) - low + 1U;
    }
    [[nodiscard]] std::uint32_t cut(std::uint32_t f0) const {
        need(f0 >= 1U && f0 < kTotal && span() >= kQuarter, Fault::interval);
        const auto left = span() * f0 / kTotal;
        need(left != 0U && left < span(), Fault::interval);
        const auto split = static_cast<std::uint64_t>(low) + left - 1U;
        need(split >= low && split < high, Fault::interval);
        return static_cast<std::uint32_t>(split);
    }
    void select(std::uint32_t split, bool bit) {
        need(split >= low && split < high, Fault::interval);
        if (bit)
            low = split + 1U;
        else
            high = split;
    }
    enum class Step : std::uint8_t { done, zero, one, pending };
    [[nodiscard]] Step step() const noexcept {
        if (high < kHalf)
            return Step::zero;
        if (low >= kHalf)
            return Step::one;
        if (low >= kQuarter && high < kThreeQuarter)
            return Step::pending;
        return Step::done;
    }
    [[nodiscard]] static std::uint32_t offset(Step kind) noexcept {
        if (kind == Step::one)
            return kHalf;
        if (kind == Step::pending)
            return kQuarter;
        return 0U;
    }
    void double_interval(Step kind) {
        need(kind != Step::done && kind == step(), Fault::interval);
        const auto bias = offset(kind);
        need(low >= bias && high >= bias && high - bias < kHalf, Fault::interval);
        low = (low - bias) * 2U;
        high = (high - bias) * 2U + 1U;
    }
};
struct Capacity final {};
class BitWriter final {
  public:
    explicit BitWriter(std::size_t cap) : cap_(cap) {
        need(cap <= kMaxWireBytes, Fault::extent);
        bytes_.reserve(cap);
        need(bytes_.capacity() <= cap, Fault::extent);
    }
    void write(bool bit) {
        need(bits_ < kMaxBits, Fault::bits);
        const auto at = bits_ % 8U;
        if (at == 0U) {
            if (bytes_.size() == cap_)
                throw Capacity{};
            bytes_.push_back(std::byte{0U});
        }
        const auto word = static_cast<unsigned>(bit) << (7U - at);
        bytes_.back() |= static_cast<std::byte>(word);
        ++bits_;
    }
    [[nodiscard]] std::uint32_t bits() const noexcept {
        return bits_;
    }
    [[nodiscard]] Bytes take() && noexcept {
        return std::move(bytes_);
    }

  private:
    std::size_t cap_;
    std::uint32_t bits_ = 0U;
    Bytes bytes_{};
};
[[nodiscard]] inline bool bit_at(View bytes, std::uint32_t ordinal) {
    need(static_cast<std::size_t>(ordinal / 8U) < bytes.size(), Fault::bits);
    return (std::to_integer<unsigned>(bytes[ordinal / 8U]) & (1U << (7U - ordinal % 8U))) != 0U;
}
class BitReader final {
  public:
    BitReader(View bytes, std::uint32_t count, std::size_t logical) : bytes_(bytes), limit_(count) {
        need(logical <= kMaxLogical && count >= 34U && count <= 14U * 8U * logical + 34U &&
                 bytes.size() == (count + 7U) / 8U && bytes.size() <= kMaxWireBytes,
             Fault::extent);
        for (auto i = count - 32U; i < count; ++i)
            need(!bit_at(bytes_, i), Fault::suffix);
        for (auto i = count; i < static_cast<std::uint32_t>(bytes.size() * 8U); ++i)
            need(!bit_at(bytes_, i), Fault::padding);
    }
    [[nodiscard]] bool read() {
        need(position_ < limit_, Fault::bits);
        return bit_at(bytes_, position_++);
    }
    void finish(std::uint32_t renorm) {
        need(limit_ == renorm + 34U && position_ == renorm + 32U && limit_ - position_ == 2U, Fault::bits);
        need(!read() && !read() && position_ == limit_, Fault::suffix);
    }

  private:
    View bytes_;
    std::uint32_t limit_;
    std::uint32_t position_ = 0U;
};
inline void advance_renorm(Work& work, unsigned& steps) {
    need(steps < 14U && work.renorm < kMaxR, Fault::renorm);
    ++steps;
    ++work.renorm;
}
inline void defer(std::uint32_t& pending, Work& work) {
    need(pending < kMaxR, Fault::renorm);
    ++pending;
    ++work.deferred;
    work.max_pending = (std::max)(work.max_pending, pending);
}
inline void emit(BitWriter& writer, bool bit, std::uint32_t& pending) {
    writer.write(bit);
    while (pending != 0U) {
        writer.write(!bit);
        --pending;
    }
}
}  // namespace detail

// An insufficient byte ceiling refuses the offer, not an arithmetic/source
// error. Empty input exists only for isolated arithmetic KATs.
[[nodiscard]] inline std::optional<Encoded> encode(View input, std::size_t cap) {
    need(input.size() <= kMaxLogical && cap <= kMaxWireBytes, Fault::extent);
    try {
        auto model = std::make_unique<detail::Predictor>();
        detail::History history{};
        detail::Interval interval{};
        detail::BitWriter writer(cap);
        Work work{};
        std::uint32_t pending = 0U;
        for (const auto value : input) {
            const auto octet = std::to_integer<std::uint32_t>(value);
            auto prefix = 1U;
            for (unsigned j = 0U; j < 8U; ++j) {
                const auto bit = ((octet >> (7U - j)) & 1U) != 0U;
                const auto i = detail::indices(history, prefix);
                interval.select(interval.cut(detail::frequency(*model, i)), bit);
                unsigned steps = 0U;
                for (auto kind = interval.step(); kind != detail::Interval::Step::done; kind = interval.step()) {
                    detail::advance_renorm(work, steps);
                    if (kind == detail::Interval::Step::pending)
                        detail::defer(pending, work);
                    else
                        detail::emit(writer, kind == detail::Interval::Step::one, pending);
                    interval.double_interval(kind);
                }
                need(interval.span() >= kQuarter, Fault::interval);
                detail::observe(*model, i, bit, work);
                prefix = 2U * prefix + static_cast<std::uint32_t>(bit);
            }
            history.advance(octet);
        }
        need(pending <= work.renorm && writer.bits() == work.renorm - pending, Fault::bits);
        ++pending;
        detail::emit(writer, interval.low >= kQuarter, pending);
        for (unsigned j = 0U; j < 32U; ++j)
            writer.write(false);
        const auto count = writer.bits();
        need(count == work.renorm + 34U, Fault::bits);
        return Encoded{std::move(writer).take(), count, work};
    } catch (const detail::Capacity&) {
        return std::nullopt;
    }
}
struct Decoded {
    Bytes bytes;
    Work work;
};
[[nodiscard]] inline Decoded decode(View wire, std::uint32_t bits, std::size_t logical) {
    detail::BitReader reader(wire, bits, logical);
    Bytes output(logical);
    need(output.capacity() <= logical, Fault::extent);
    Work work{};
    {
        auto model = std::make_unique<detail::Predictor>();
        detail::History history{};
        detail::Interval interval{};
        std::uint32_t value = 0U;
        for (unsigned j = 0U; j < 32U; ++j)
            value = value * 2U + static_cast<std::uint32_t>(reader.read());
        std::uint32_t pending = 0U;
        for (auto& octet : output) {
            auto prefix = 1U;
            for (unsigned j = 0U; j < 8U; ++j) {
                need(value >= interval.low && value <= interval.high, Fault::interval);
                const auto i = detail::indices(history, prefix);
                const auto cut = interval.cut(detail::frequency(*model, i));
                const auto bit = value > cut;
                interval.select(cut, bit);
                unsigned steps = 0U;
                for (auto kind = interval.step(); kind != detail::Interval::Step::done; kind = interval.step()) {
                    detail::advance_renorm(work, steps);
                    if (kind == detail::Interval::Step::pending)
                        detail::defer(pending, work);
                    else
                        pending = 0U;
                    const auto bias = detail::Interval::offset(kind);
                    need(value >= bias && value - bias < kHalf, Fault::interval);
                    value = (value - bias) * 2U + static_cast<std::uint32_t>(reader.read());
                    interval.double_interval(kind);
                    need(value >= interval.low && value <= interval.high, Fault::interval);
                }
                need(interval.span() >= kQuarter, Fault::interval);
                detail::observe(*model, i, bit, work);
                prefix = 2U * prefix + static_cast<std::uint32_t>(bit);
            }
            const auto result = prefix - 256U;
            need(result <= 255U, Fault::model);
            octet = static_cast<std::byte>(result);
            history.advance(result);
        }
        reader.finish(work.renorm);
    }
    // Release decode model before allocating the canonical re-encode model.
    const auto canonical = encode(output, wire.size());
    need(canonical.has_value() && canonical->bits == bits && canonical->work == work &&
             std::ranges::equal(canonical->bytes, wire),
         Fault::canonical);
    return {std::move(output), work};
}
}  // namespace flitz::research::adaptive_context

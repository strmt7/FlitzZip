#pragma once
// Original CR-JT standalone research types. No carrier or product entry.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace flitz::research::cr_joint_tail {
using Bytes = std::vector<std::uint8_t>;
using View = std::span<const std::uint8_t>;
inline constexpr std::size_t kMaxLogical = 65536U;
inline constexpr std::size_t kMaxPhrases = 16383U;
inline constexpr std::size_t kPairs = 2661U;
inline constexpr std::size_t kModelBytes = 10644U;
inline constexpr std::size_t kMaxBits = 5045998U;
inline constexpr std::size_t kMaxWire = 630750U;
inline constexpr std::size_t kNamedBytes = 903530U;
static_assert(kMaxBits == 308U * kMaxPhrases + 34U);
static_assert(kMaxWire == (kMaxBits + 7U) / 8U);
static_assert(kNamedBytes == kModelBytes + 2U * (16383U + 30719U + 49152U + 32766U) + kMaxWire + 4096U);

enum class Fault : std::uint8_t {
    geometry,
    shape_extent,
    control,
    control_canonical,
    prefix,
    coverage,
    control_trailing,
    tag_extent,
    tag_range,
    tail_extent,
    tail_pad,
    wire_extent,
    wire_suffix,
    wire_pad,
    width,
    read_exact,
    canonical,
    model,
    interval,
    capacity
};
class Hold final : public std::runtime_error {
  public:
    explicit Hold(Fault why) : std::runtime_error("private CR-JT refusal"), why_(why) {}
    [[nodiscard]] Fault why() const noexcept {
        return why_;
    }

  private:
    Fault why_;
};
// Borrowed valid immutable spans, serialized calls. No future tag/tail in Shape.
struct Shape {
    std::size_t logical{}, phrases{}, literals{};
    View control{}, length{};
};
struct Raw {
    View tags{}, tail{};
    std::uint32_t tail_bits{};
};
struct Work {
    std::uint32_t repeat{}, ranked{}, fresh{}, tag_decisions{}, tail_decisions{};
    std::array<std::uint32_t, 8U> updates{}, rescales{};
    std::uint32_t renorm{}, pending_high{}, min_f0{4095U}, max_f0{1U};
    bool operator==(const Work&) const = default;
};
struct Encoded {
    Bytes payload;
    std::uint32_t bits{};
    Work work{};
};
struct Decoded {
    Bytes tags, tail;
    std::uint32_t tail_bits{}, read_bits{};
    Work work{};
};
}  // namespace flitz::research::cr_joint_tail

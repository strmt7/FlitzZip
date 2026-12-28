#pragma once

// Original CR-JL directed standalone research types. No frame or product entry.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace flitz::research::cr_joint_literal {
inline constexpr std::size_t kMaxLogical = 65536U;
inline constexpr std::size_t kMaxPhrases = 16383U;
inline constexpr std::size_t kModelBytes = 787448U;
inline constexpr std::size_t kNamedBytes = 1840125U;

using Bytes = std::vector<std::uint8_t>;
using View = std::span<const std::uint8_t>;
struct Phrase {
    std::uint32_t run{}, distance{}, length{};
};
using Plan = std::span<const Phrase>;

enum class Fault : std::uint8_t { geometry, source, capacity, model, interval, bits, suffix, padding, canonical };
class Hold final : public std::runtime_error {
  public:
    explicit Hold(Fault reason) : std::runtime_error("private CR-JL refusal"), reason_(reason) {}
    [[nodiscard]] Fault why() const noexcept {
        return reason_;
    }

  private:
    Fault reason_;
};

struct Work {
    std::uint32_t literal{}, copy{}, decisions{}, training{};
    std::array<std::uint32_t, 4> updates{}, rescales{};
    std::uint32_t renorm{}, max_pending{};
    bool operator==(const Work&) const = default;
};
struct Encoded {
    Bytes payload;
    std::uint32_t bits{};
    Work work{};
};
struct Decoded {
    Bytes output;
    std::uint32_t read_bits{};
    Work work{};
};
enum class Status : std::uint8_t { success, no_offer, refused, dirty, overlap };
}  // namespace flitz::research::cr_joint_literal

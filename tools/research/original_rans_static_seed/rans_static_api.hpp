#pragma once
// Original independent private development static API. Not a serialized
// archive method, product default, hardware path or authentication claim.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace flitzzip::research::rans_static {
using Byte = std::byte;
using View = std::span<const Byte>;
using Output = std::span<Byte>;
using Bytes = std::vector<Byte>;
inline constexpr std::size_t max_logical = 65536U;
enum class Kind : std::uint8_t { none, raw, rans };
enum class Policy : std::uint8_t { rans_only, raw_on_nooffer };
enum class Status : std::uint8_t {
    stored_rans,
    stored_raw,
    restored,
    no_offer,
    extent,
    options,
    payload_quota,
    overlap,
    malformed,
    noncanonical,
    allocation,
    record
};
struct Options {
    unsigned precision{}, context_bits{}, segment_shift{};
    bool operator==(const Options&) const noexcept = default;
};
struct Encoded {
    Status status{Status::record};
    Kind kind{Kind::none};
    std::size_t logical{};
    Options options{};
    Bytes payload{};
};
// Caller owns stable valid input for synchronous call. The payload cap is
// inclusive, not a process memory/RSS quota. No implicit default policy.
[[nodiscard]] Encoded encode(View input, Options options, std::size_t payload_cap, Policy policy) noexcept;
// Caller supplies independent kind, options and logical extent, together
// with exact valid, nonoverlapping output storage. Only canonical selected
// representation accepted. All refusals leave output unchanged. Canonical
// does not authenticate content; a different valid object may restore.
[[nodiscard]] Status restore(Kind expected_kind, View body, Options expected_options, std::size_t expected_logical,
                             Output output) noexcept;
}  // namespace flitzzip::research::rans_static

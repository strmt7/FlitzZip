#pragma once

// Original archive-level compression planning/restore contract. This is a
// typed memory envelope, not a serialized FLZIP archive or method registry.
#include "flzip_raw_multi.hpp"
#include "block_codec_v1.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace flitzzip::clean_compression {
namespace raw = clean_raw_v1_multi;
namespace common = ::flitz::codec::v1;
using raw::Byte;
using raw::InputMember;
using raw::Output;
using raw::OutputMember;
using raw::View;

enum class Storage { empty, raw_bytes, common_v1 };  // No wire ordinals.
enum class Status { ok, input, shape, budget, codec, crc, roster, overlap, stopped, allocation };

struct Entry {
    std::array<char, raw::max_path> path{};
    std::size_t path_size{};
    std::size_t logical{};
    std::size_t offset{};
    std::size_t stored{};
    std::uint32_t crc{};
    Storage storage{Storage::empty};
    common::Meta meta{};
    bool operator==(const Entry&) const noexcept = default;
};

// A caller-owned typed receipt, separately obtained during planning. The
// bytes referenced by offsets are NOT an archive. Neither CRC nor the common
// block digest authenticates this receipt. Unknown/invalid shapes fail closed.
struct Receipt {
    std::array<Entry, raw::max_members> entries{};
    std::size_t count{};
    std::size_t logical{};
    std::size_t stored{};
    std::size_t ordinary_framing{};
    std::size_t raw_complete_price{};
    std::size_t candidate_price{};
    bool operator==(const Receipt&) const noexcept = default;
};

struct Planned {
    Status status{Status::shape};
    Receipt receipt{};
    std::vector<Byte> bodies;
};

// Program-requested concurrent body/codec workspace bound only, not RSS,
// allocator overhead, metadata objects, or an OS allocation guarantee.
inline constexpr std::size_t plan_named =
    raw::max_complete + raw::max_logical + common::maximum_wire + raw::max_member + common::encode_named;
inline constexpr std::size_t restore_named =
    raw::max_logical + raw::max_index + raw::footer_bytes + common::decode_named;
static_assert(raw::max_member == common::maximum);
static_assert(plan_named == 23388384U && restore_named == 11198624U);

// Total quoted charge includes complete common V1 envelope and compares
// against the existing Raw payload with identical ordinary framing budget.
// An equal or larger offer is never selected. No serialized price claim.
[[nodiscard]] constexpr bool strict_common(std::size_t logical, std::size_t paid) noexcept {
    return logical != 0U && logical <= raw::max_member && paid >= common::fixed && paid < logical;
}

// Input and all borrowed ranges are valid/stable for the call. The stop
// object's representation must not overlap input descriptors, paths or bodies.
// A monotonic stop flag is checked before work, between members and before final return.
// Failure returns a default receipt and no bodies, never an incomplete plan.
[[nodiscard]] Planned plan(std::span<const InputMember> input, std::size_t named_budget,
                           const std::atomic_bool& stop) noexcept;

// Cold use: separate receipt + body bytes. Full output roster is in canonical
// receipt order, same grammar as the admitted Raw v1 facade. Selected restore
// checks global shape but only the selected member's body integrity. Full
// restore prevalidates the entire roster and all decoded bodies before any
// output copy. Output spans may not overlap the receipt, source bodies,
// output descriptors, any expected path bytes, the stop object or each other.
// The receipt, bodies and descriptors/path bytes may not overlap the live stop
// object. A final stop check linearizes successful output, not a later stop.
[[nodiscard]] Status restore_member(const Receipt& receipt, View bodies, std::string_view expected_path,
                                    std::size_t expected_size, Output output, std::size_t named_budget,
                                    const std::atomic_bool& stop) noexcept;
[[nodiscard]] Status restore_all(const Receipt& receipt, View bodies, std::span<const OutputMember> outputs,
                                 std::size_t named_budget, const std::atomic_bool& stop) noexcept;

}  // namespace flitzzip::clean_compression

#pragma once

// Original bounded ordinary FLZIP v1 Raw/Fill facade, based on the published
// native wire facts. No new method/version, OS I/O or historical app linkage.
#include "flzip_raw_multi.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace flitzzip::clean_raw_fill {
namespace raw = clean_raw_v1_multi;
using raw::Byte;
using raw::InputMember;
using raw::Output;
using raw::OutputMember;
using raw::View;

enum class Storage { empty, raw_bytes, fill };  // Internal, not serialized by cast.
enum class Status { ok, input, framing, version, shape, crc, roster, overlap, budget, stopped, allocation };

struct Entry {
    std::array<char, raw::max_path> path{};
    std::size_t path_size{};
    std::size_t offset{};
    std::size_t logical{};
    std::size_t stored{};
    std::uint32_t crc{};
    Storage storage{Storage::empty};
    Byte fill{};
    [[nodiscard]] std::string_view name() const noexcept {
        if (path_size > path.size()) {
            return {};
        }
        return {path.data(), path_size};
    }
};

struct Manifest {
    std::array<Entry, raw::max_members> entries{};
    std::size_t count{};
    std::size_t logical{};
    std::size_t payload{};
    std::size_t index_bytes{};
    std::uint32_t version{};
};
struct Metadata {
    Status status{Status::framing};
    Manifest manifest{};
};
struct Encoded {
    Status status{Status::framing};
    std::vector<Byte> archive;
};

// Named dynamic body allocations only, not RSS, allocator overhead or caller
// output. The path-admission Raw empty roster has at most index + footer bytes.
inline constexpr std::size_t inspect_named = raw::max_index + raw::footer_bytes;
inline constexpr std::size_t restore_named = inspect_named;
inline constexpr std::size_t pack_named = 2U * raw::max_complete + inspect_named;
static_assert(inspect_named == 18788U && pack_named == 2153516U);

// Canonical ordinary v1 output: dense payload windows, no directory or shared
// extent records, one block for each nonempty file. A Fill descriptor with
// zero encoded bytes wins every strictly smaller constant nonempty member;
// otherwise the existing Raw bytes win. An all-Raw result is the exact
// existing original Raw v1 producer result.
[[nodiscard]] Encoded pack(std::span<const InputMember> input, std::size_t named_budget,
                           const std::atomic_bool& stop) noexcept;

// Metadata-only: exact v1 or ordinary v3 narrow Raw/Fill subset; does not
// assert CRC coverage. No generalized v3/legacy method reader.
[[nodiscard]] Metadata inspect_metadata(View archive, std::size_t named_budget,
                                        const std::atomic_bool& stop) noexcept;
[[nodiscard]] Status verify_all(View archive, std::size_t named_budget, const std::atomic_bool& stop) noexcept;

// Caller keeps all borrowed ranges valid/stable. Live stop representation may
// not overlap source, descriptors, path bytes or output. Outputs do not alias
// source, expected path bytes, descriptors or each other. Selected restore
// checks global shape and selected CRC; full restore prevalidates all CRCs and
// the complete ordered output roster before any copy/fill. No refusal changes
// caller output. A final stop check linearizes successful output, not a later
// stop. CRC is consistency, not authenticity.
[[nodiscard]] Status restore_member(View archive, std::string_view expected_path, std::size_t expected_size,
                                    Output output, std::size_t named_budget, const std::atomic_bool& stop) noexcept;
[[nodiscard]] Status restore_all(View archive, std::span<const OutputMember> outputs, std::size_t named_budget,
                                 const std::atomic_bool& stop) noexcept;

}  // namespace flitzzip::clean_raw_fill

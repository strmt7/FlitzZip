#pragma once

// Original development-only versioned complete archive. No native FLZIP
// method ordinal, filesystem ownership, default selection or product dispatch.
#include "flzip_raw_multi.hpp"
#include "block_codec_v1.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace flitzzip::clean_archive_v1 {
namespace raw = clean_raw_v1_multi;
namespace common = ::flitz::codec::v1;
using raw::Byte;
using raw::InputMember;
using raw::Output;
using raw::OutputMember;
using raw::View;
using Digest = common::Digest;

inline constexpr std::size_t header_bytes = 64U;
inline constexpr std::size_t footer_bytes = 48U;
inline constexpr std::size_t index_prefix_bytes = 16U;
inline constexpr std::size_t member_fixed_bytes = 32U;
inline constexpr std::size_t chunk_record_bytes = 64U;
inline constexpr std::size_t max_members = raw::max_members;
inline constexpr std::size_t max_path = raw::max_path;
inline constexpr std::size_t chunk_bytes = common::maximum;
inline constexpr std::size_t max_logical = 64U * 1024U * 1024U;
inline constexpr std::size_t max_chunks = max_logical / chunk_bytes + max_members - 1U;
inline constexpr std::size_t max_index =
    index_prefix_bytes + max_members * (member_fixed_bytes + max_path) + max_chunks * chunk_record_bytes;
inline constexpr std::size_t max_complete = header_bytes + max_logical + max_index + footer_bytes;
inline constexpr std::size_t min_complete = header_bytes + footer_bytes + index_prefix_bytes + member_fixed_bytes + 1U;
inline constexpr std::size_t initial_logical_cap = 16U * 1024U * 1024U;
inline constexpr std::size_t physical_cap = 16U * 1024U * 1024U;
inline constexpr std::size_t initial_chunks = initial_logical_cap / chunk_bytes + max_members - 1U;
inline constexpr std::size_t initial_complete = header_bytes + initial_logical_cap + index_prefix_bytes +
                                                max_members * (member_fixed_bytes + max_path) +
                                                initial_chunks * chunk_record_bytes + footer_bytes;
inline constexpr std::size_t metadata_named = 512U * 1024U;
inline constexpr std::size_t maximum_named = 128U * 1024U * 1024U;
static_assert(sizeof(std::size_t) >= 8U);
static_assert(max_chunks == 1087U && max_index == 86992U && max_complete == 67195968U && min_complete == 161U);
static_assert(initial_complete == 16815168U && initial_complete - physical_cap == 37952U);

// Only these three outer development methods; not legacy native BlockKind.
enum class Method : std::uint8_t { raw_bytes = 0U, fill = 1U, common_v1 = 2U };
enum class Status : std::uint8_t {
    OK,
    EXTENT,
    HEADER_MAGIC,
    HEADER_VERSION,
    HEADER_CRC,
    HEADER_FLAGS,
    ADMISSION,
    FOOTER_MAGIC,
    FOOTER_VERSION,
    FOOTER_CRC,
    FRAME_GEOMETRY,
    INDEX_CRC,
    INDEX_MAGIC,
    INDEX_COUNTS,
    MEMBER_SHAPE,
    PATH,
    MEMBER_GEOMETRY,
    MEMBER_TOTAL,
    CHUNK_GEOMETRY,
    CHUNK_RESERVED,
    CHUNK_METHOD,
    CHUNK_METHOD_SHAPE,
    PAYLOAD_GEOMETRY,
    INNER_INSPECT_OR_META,
    BODY_CRC,
    BODY_SHA,
    MEMBER_CRC,
    ROSTER,
    OVERLAP,
    STOPPED,
    ALLOCATION,
    INTERNAL
};
enum class PhysicalStatus { ADMIT_PHYSICAL, REFUSE_RAW_UPPER, REFUSE_SELECTED_EXTENT_OR_PRICE };
struct Limits {
    std::size_t logical{};
    std::size_t complete{};
    std::size_t named{};
};
// Private physical first-cohort admission, not a filesystem API. Check the
// all-Raw upper before writer admission; check both again before file create.
[[nodiscard]] constexpr PhysicalStatus physical_admission(std::size_t raw_upper, std::size_t selected) noexcept {
    if (raw_upper < min_complete || raw_upper > physical_cap)
        return PhysicalStatus::REFUSE_RAW_UPPER;
    if (selected < min_complete || selected > raw_upper || selected > physical_cap)
        return PhysicalStatus::REFUSE_SELECTED_EXTENT_OR_PRICE;
    return PhysicalStatus::ADMIT_PHYSICAL;
}
[[nodiscard]] constexpr std::size_t pack_named(std::size_t raw_upper) noexcept {
    return raw_upper <= max_complete
               ? raw_upper + common::encode_named + common::maximum_wire + chunk_bytes + metadata_named
               : maximum_named + 1U;
}
[[nodiscard]] constexpr std::size_t restore_named(std::size_t logical) noexcept {
    return logical <= max_logical ? logical + common::decode_named + chunk_bytes + metadata_named : maximum_named + 1U;
}
static_assert(pack_named(max_complete) < maximum_named && restore_named(max_logical) < maximum_named);

struct Member {
    std::array<char, max_path> path{};
    std::size_t path_size{}, first_chunk{}, chunk_count{}, logical{};
    std::uint32_t crc{};
    [[nodiscard]] std::string_view name() const noexcept {
        return {path.data(), path_size};
    }
};
struct Chunk {
    std::size_t logical{}, stored{}, offset{};
    Method method{Method::raw_bytes};
    std::uint8_t fill{};
    std::uint32_t inner_codec{}, crc{};
    Digest digest{};
};
struct Manifest {
    std::array<Member, max_members> members{};
    std::array<Chunk, max_chunks> chunks{};
    std::size_t member_count{}, chunk_count{}, logical{}, payload{}, index_bytes{}, complete{};
};
struct MetadataResult {
    Status status{Status::EXTENT};
    Manifest manifest{};
};
struct Work {
    std::size_t raw_complete{}, selected_complete{}, logical{}, payload{};
    std::size_t raw_chunks{}, fill_chunks{}, common_chunks{}, common_offers{};
};
struct PackResult {
    Status status{Status::EXTENT};
    std::vector<Byte> archive;
    Work work{};
};
static_assert(3U * sizeof(Manifest) + raw::max_complete - raw::max_logical < metadata_named);

// The caller ensures all spans/strings and descriptors remain valid and stable.
// A monotonic stop flag cannot alias any source or destination representation.
// New format only; legacy Raw/Fill readers remain separate and unchanged.
[[nodiscard]] PackResult pack(std::span<const InputMember> input, Limits limits, const std::atomic_bool& stop) noexcept;
[[nodiscard]] MetadataResult inspect_metadata(View archive, Limits limits) noexcept;
[[nodiscard]] Status verify_all(View archive, Limits limits, const std::atomic_bool& stop) noexcept;
// Selected validates global metadata, all selected chunks and selected member
// CRC, not unselected bodies. Full validates all before any caller output copy.
[[nodiscard]] Status restore_member(View archive, std::string_view expected_path, std::size_t expected_size,
                                    Output output, Limits limits, const std::atomic_bool& stop) noexcept;
[[nodiscard]] Status restore_all(View archive, std::span<const OutputMember> outputs, Limits limits,
                                 const std::atomic_bool& stop) noexcept;
}  // namespace flitzzip::clean_archive_v1

#pragma once

// Original bounded ordinary v1 Raw development facade. No filesystem access,
// mature codec linkage, compressed methods, or replacement of the strict
// single-fixture API. All caller spans must be valid and stable.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace flitzzip::clean_raw_v1_multi {
using Byte = std::byte;
using View = std::span<const Byte>;
using Output = std::span<Byte>;
inline constexpr std::size_t max_members = 64U;
inline constexpr std::size_t max_member = 65536U;
inline constexpr std::size_t max_logical = 1048576U;
inline constexpr std::size_t max_path = 240U;
inline constexpr std::size_t max_segment = 63U;
inline constexpr std::size_t max_segments = 8U;
inline constexpr std::size_t footer_bytes = 24U;
inline constexpr std::size_t max_index = 12U + max_members * (53U + max_path);
inline constexpr std::size_t max_complete = max_logical + max_index + footer_bytes;

enum class Status {
    ok,
    count,
    path,
    conflict,
    extent,
    framing,
    version,
    order,
    entry,
    block,
    crc,
    roster,
    overlap,
    allocation
};
struct InputMember {
    std::string_view path;
    View bytes;
};
struct OutputMember {
    std::string_view path;
    std::size_t expected_size{};
    Output bytes;
};
struct Record {
    std::array<char, max_path> path{};
    std::size_t path_size{};
    std::size_t offset{};
    std::size_t size{};
    std::uint32_t crc{};
    [[nodiscard]] std::string_view name() const noexcept {
        return {path.data(), path_size};
    }
};
struct Manifest {
    std::array<Record, max_members> entries{};
    std::size_t count{};
    std::size_t logical{};
    std::size_t index_bytes{};
};
struct MetadataResult {
    Status status{Status::framing};
    Manifest manifest{};
};
struct PackResult {
    Status status{Status::framing};
    std::vector<Byte> archive;
};

[[nodiscard]] PackResult pack(std::span<const InputMember> input) noexcept;
[[nodiscard]] MetadataResult inspect_metadata(View archive) noexcept;
[[nodiscard]] Status verify_all(View archive) noexcept;
[[nodiscard]] Status restore_member(View archive, std::string_view expected_path, std::size_t expected_size,
                                    Output output) noexcept;
[[nodiscard]] Status restore_all(View archive, std::span<const OutputMember> outputs) noexcept;
}  // namespace flitzzip::clean_raw_v1_multi

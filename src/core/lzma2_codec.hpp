#pragma once

#include "core/progress.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace flitzzip {

inline constexpr std::size_t kNativeLzma2MaxBlockBytes = 8U * 1024U * 1024U;
inline constexpr std::uint64_t kNativeLzma2DecodeWorkspaceBytes = 5U * 1024U * 1024U;

// Purpose: Bound additional native LZMA2 allocation before starting an explicit maximum portfolio.
// Inputs: Largest eligible block (4 KiB through 8 MiB).
// Outputs: SDK allocator ceiling, trial/winner buffers and fixed ownership overhead.
[[nodiscard]] std::uint64_t estimate_native_lzma2_encode_workspace(std::size_t block_bytes);

// Purpose: Retain the strictly smaller property-prefixed raw LZMA2 frame across three pinned efforts.
// Inputs: Stable nonempty source, actual prior native stored-size ceiling and optional borrowed checkpoint.
// Outputs: Owned compact payload or no candidate; exact ties retain the previous winner.
// SDK trials are single-threaded, use a source-bounded dictionary, and never retain caller input.
[[nodiscard]] std::optional<std::vector<std::byte>>
select_native_lzma2_payload(std::span<const std::byte> source, std::size_t previous_stored_bytes,
                            const ProgressCheckpoint* checkpoint = nullptr);

// Purpose: Restore one complete independent raw LZMA2 frame using the pinned SDK decoder.
// Inputs: Property-prefixed payload and exclusive exactly sized output.
// Outputs: Original bytes with exact end marker, consumed input and output lengths; throws on failure.
void restore_native_lzma2_payload(std::span<const std::byte> payload, std::span<std::byte> output);

}  // namespace flitzzip

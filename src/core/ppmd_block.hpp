#pragma once

#include "core/archive_block_types.hpp"
#include "core/ppmd_codec.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

namespace flitzzip {

inline constexpr std::size_t kNativePpmdPrefixBytes = 1U;
inline constexpr std::size_t kNativePpmdMinPayloadBytes = kNativePpmdPrefixBytes + 5U;

// Purpose: Derive the immutable native PPMd model-memory tier from the decoded block extent.
// Inputs: Exact decoded block byte count. Outputs: 4, 16 or 64 MiB; rejects unsupported extents.
inline std::uint32_t native_ppmd_model_bytes(std::size_t decoded) {
    if (decoded < kMinArchiveBlockBytes || decoded > kNativePpmdMaxBlockBytes) {
        throw ArchiveError("native PPMd block extent is outside its limits");
    }
    constexpr std::uint32_t mib = 1024U * 1024U;
    return decoded <= mib / 2U ? 4U * mib : decoded <= 2U * mib ? 16U * mib : 64U * mib;
}

// Purpose: Identify the four explicitly defined native PPMd model orders.
// Inputs: Unsigned order prefix. Outputs: True only for an admitted order.
inline constexpr bool native_ppmd_order_valid(unsigned order) noexcept {
    return order == 6U || order == 8U || order == 10U || order == 12U;
}

// Purpose: Admit geometry before allocating a native PPMd model.
// Inputs: Parsed CPU PPMd descriptor. Outputs: Returns for a strictly smaller range payload with zero fill.
inline void validate_native_ppmd_descriptor(const BlockDescriptor& block) {
    (void)native_ppmd_model_bytes(block.uncompressed_len);
    if (block.fill_value != 0U || block.encoded_len < kNativePpmdMinPayloadBytes ||
        block.encoded_len >= block.uncompressed_len) {
        throw ArchiveError("native PPMd block metadata is invalid");
    }
}

// Purpose: Admit a native PPMd descriptor and its fixed order prefix.
// Inputs: Parsed descriptor and borrowed payload prefix. Outputs: Admitted order or throws before model setup.
inline void validate_native_ppmd_header(const BlockDescriptor& block, std::span<const std::byte> prefix) {
    validate_native_ppmd_descriptor(block);
    if (prefix.empty() || !native_ppmd_order_valid(std::to_integer<unsigned>(prefix.front()))) {
        throw ArchiveError("native PPMd order is invalid");
    }
}

}  // namespace flitzzip

#pragma once

#include "core/archive_block_types.hpp"
#include "core/lzma2_codec.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <bit>
#include <cstddef>
#include <span>

namespace flitzzip {

// Purpose: Bound native LZMA2 dictionaries by the enclosing independent source block.
// Inputs: Exact decoded block extent. Outputs: Smallest covering power of two, at most 8 MiB.
inline std::size_t native_lzma2_dictionary_bytes(std::size_t decoded) {
    if (decoded < kMinArchiveBlockBytes || decoded > kNativeLzma2MaxBlockBytes) {
        throw ArchiveError("native LZMA2 block extent is outside its limits");
    }
    return std::bit_ceil(decoded);
}

// Purpose: Admit the recorded raw LZMA2 dictionary property without accessing its frame body.
// Inputs: Property byte and exact decoded extent. Outputs: Returns for a source-bounded property.
inline void validate_native_lzma2_property(std::byte property, std::size_t decoded) {
    const auto dictionary = native_lzma2_dictionary_bytes(decoded);
    const auto value = std::to_integer<unsigned>(property);
    if (value > 22U || (static_cast<std::uint64_t>(2U | (value & 1U)) << (value / 2U + 11U)) > dictionary) {
        throw ArchiveError("native LZMA2 dictionary property exceeds its block");
    }
}

// Purpose: Admit the native outer method geometry before reading its raw frame.
// Inputs: Parsed CpuLzma2 descriptor. Outputs: Returns for strictly smaller, zero-fill payload geometry.
inline void validate_native_lzma2_descriptor(const BlockDescriptor& block) {
    (void)native_lzma2_dictionary_bytes(block.uncompressed_len);
    if (block.fill_value != 0U || block.encoded_len <= 2U || block.encoded_len >= block.uncompressed_len) {
        throw ArchiveError("native LZMA2 block metadata is invalid");
    }
}

// Purpose: Admit the descriptor and fixed one-byte property before codec dispatch.
// Inputs: Parsed descriptor and borrowed property prefix. Outputs: Returns or throws before decode setup.
inline void validate_native_lzma2_header(const BlockDescriptor& block, std::span<const std::byte> prefix) {
    validate_native_lzma2_descriptor(block);
    if (prefix.empty()) {
        throw ArchiveError("native LZMA2 property is incomplete");
    }
    validate_native_lzma2_property(prefix.front(), block.uncompressed_len);
}

}  // namespace flitzzip

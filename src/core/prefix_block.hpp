#pragma once

#include "core/archive_block_types.hpp"
#include "core/huffman_lookup.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace flitzzip {

enum class PrefixMetadataRoute {
    Cpu,
    Hip,
};

struct PrefixMetadataGeometry {
    std::size_t prefix_bytes;
    const char* invalid;
    const char* start;
    const char* nonmonotonic;
    const char* trailing;
};

// Keep existing CPU/HIP messages and wire-kind distinctions at the shared boundary.
inline PrefixMetadataGeometry prefix_metadata_geometry(BlockKind kind, PrefixMetadataRoute route) {
    const auto hip = route == PrefixMetadataRoute::Hip;
    switch (kind) {
    case BlockKind::GpuPrefix:
        return {0U, hip ? "GPU prefix decode block metadata is invalid" : "GPU prefix block metadata is invalid",
                hip ? "GPU prefix decode table must start at zero" : "GPU prefix block table must start at zero",
                hip ? "GPU prefix decode table is not monotonic" : "GPU prefix block table is not monotonic",
                hip ? "GPU prefix decode payload has trailing bytes" : "GPU prefix block payload has trailing bytes"};
    case BlockKind::GpuAdaptivePrefix:
        return {
            kGpuAdaptivePrefixCodebookBytes,
            hip ? "GPU adaptive prefix decode block metadata is invalid"
                : "GPU adaptive prefix block metadata is invalid",
            hip ? "GPU adaptive prefix decode table must start at zero"
                : "GPU adaptive prefix block table must start at zero",
            hip ? "GPU adaptive prefix decode table is not monotonic"
                : "GPU adaptive prefix block table is not monotonic",
            hip ? "GPU adaptive prefix decode payload has trailing bytes"
                : "GPU adaptive prefix block payload has trailing bytes",
        };
    case BlockKind::GpuHuffman:
        return {kGpuHuffmanLookupBytes,
                hip ? "GPU Huffman decode block metadata is invalid" : "GPU Huffman block metadata is invalid",
                hip ? "GPU Huffman decode table must start at zero" : "GPU Huffman table must start at zero",
                hip ? "GPU Huffman decode table is not monotonic" : "GPU Huffman table is not monotonic",
                hip ? "GPU Huffman decode payload has trailing bytes" : "GPU Huffman payload has trailing bytes"};
    default:
        throw ArchiveError("unknown GPU prefix-family block kind");
    }
}

inline std::uint32_t read_prefix_metadata_u32(std::span<const std::byte> table, std::size_t offset) {
    if (offset > table.size() || table.size() - offset < sizeof(std::uint32_t)) {
        throw ArchiveError("GPU prefix decode table is truncated");
    }
    std::uint32_t value = 0U;
    for (std::size_t i = 0U; i < sizeof(std::uint32_t); ++i) {
        value |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(table[offset + i])) << (i * 8U);
    }
    return value;
}

// Purpose: Admit all direct prefix-family table metadata before any CPU or HIP output write.
// Inputs: The exact encoded block extent, its wire kind, and bounded decoded length.
// Outputs: Throws on invalid metadata; allocates no heap storage on success.
// Equal consecutive offsets remain admitted framing; an empty segment is a separate body refusal.
inline void validate_prefix_block_metadata(std::span<const std::byte> encoded, BlockKind kind,
                                           std::size_t decoded_len,
                                           PrefixMetadataRoute route = PrefixMetadataRoute::Cpu) {
    const auto layout = prefix_metadata_geometry(kind, route);
    if (decoded_len == 0U || decoded_len > kMaxArchiveBlockBytes) {
        throw ArchiveError(layout.invalid);
    }
    const auto segments = 1U + (decoded_len - 1U) / kGpuPrefixSegmentBytes;
    const auto table_bytes = (segments + 1U) * sizeof(std::uint32_t);
    const auto header_bytes = layout.prefix_bytes + table_bytes;
    if (encoded.size() <= header_bytes || encoded.size() >= decoded_len) {
        throw ArchiveError(layout.invalid);
    }
    if (kind == BlockKind::GpuHuffman && !huffman_lookup_is_complete(encoded.first(kGpuHuffmanLookupBytes))) {
        throw ArchiveError("GPU Huffman lookup is invalid");
    }
    const auto table = encoded.subspan(layout.prefix_bytes, table_bytes);
    const auto bitstream_bytes = encoded.size() - header_bytes;
    auto previous = read_prefix_metadata_u32(table, 0U);
    if (previous != 0U) {
        throw ArchiveError(layout.start);
    }
    for (std::size_t segment = 0U; segment < segments; ++segment) {
        const auto next = read_prefix_metadata_u32(table, (segment + 1U) * sizeof(std::uint32_t));
        if (next < previous || next > bitstream_bytes) {
            throw ArchiveError(layout.nonmonotonic);
        }
        previous = next;
    }
    if (previous != bitstream_bytes) {
        throw ArchiveError(layout.trailing);
    }
}

}  // namespace flitzzip

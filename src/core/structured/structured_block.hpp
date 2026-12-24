#pragma once

#include "core/archive_block_types.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "core/structured/structured_record.hpp"

#include <cstddef>
#include <span>

namespace flitzzip::structured {

// Purpose: Check the version-twelve outer descriptor before reading its compact body.
// Inputs: Parsed or newly constructed CpuStructured descriptor.
// Outputs: Returns for a zero-fill, strictly smaller payload within the supported block extent.
inline void validate_compact_descriptor(const BlockDescriptor& block) {
    if (block.fill_value != 0U || block.uncompressed_len < kMinArchiveBlockBytes ||
        block.uncompressed_len > kResearchMaxBlockBytes || block.encoded_len <= kCompactPrefixBytes ||
        block.encoded_len >= block.uncompressed_len) {
        throw ArchiveError("structured CPU block metadata is invalid");
    }
}

// Purpose: Admit the fixed two-byte subtype/width prefix independently of the codec body.
// Inputs: Valid outer descriptor and borrowed prefix containing subtype and width.
// Outputs: Returns for a documented geometry or throws ArchiveError.
inline void validate_compact_header(const BlockDescriptor& block, std::span<const std::byte> prefix) {
    validate_compact_descriptor(block);
    if (prefix.size() < kCompactPrefixBytes) {
        throw ArchiveError("structured CPU block prefix is incomplete");
    }
    const auto kind = std::to_integer<unsigned>(prefix[0]);
    const auto width = std::to_integer<unsigned>(prefix[1]);
    if (kind == kLag16CompactKind) {
        if (width != 2U || block.encoded_len <= kLag16PrefixBytes) {
            throw ArchiveError("structured lag-16 block geometry is invalid");
        }
        return;
    }
    // Numeric, floating-word and byte-oriented bodies have different
    // complete prefix geometries. Keep the validation at this boundary.
    switch (kind) {
    case 2U:
    case 3U:
    case 4U:
    case 5U:
    case 6U:
    case 7U:
    case 10U:
        if (width == 2U || width == 4U || width == 8U) {
            return;
        }
        break;
    case 8U:
        if (width == 4U || width == 8U) {
            return;
        }
        break;
    case 9U:
    case 11U:
        if (width == 0U) {
            return;
        }
        break;
    default:
        break;
    }
    throw ArchiveError("structured CPU block subtype or width is invalid");
}

}  // namespace flitzzip::structured

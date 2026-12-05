#pragma once

#include <cstddef>
#include <cstdint>

namespace flitzzip::structured {

// Independent FZC1 record prefix and bounded reusable codec extent.
inline constexpr std::size_t kResearchRecordHeaderBytes = 10U;
inline constexpr std::size_t kResearchMaxBlockBytes = 8U * 1024U * 1024U;
inline constexpr std::size_t kCompactPrefixBytes = 2U;
// Native-only lag-16 compact subtype; existing FZC1 policies retain their wire kinds.
inline constexpr std::uint8_t kLag16CompactKind = 12U;
inline constexpr std::size_t kLag16PrefixBytes = 3U;
inline constexpr std::uint32_t kLag16MinimumVersion = 15U;

}  // namespace flitzzip::structured

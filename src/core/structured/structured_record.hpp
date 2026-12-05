#pragma once

#include <cstddef>

namespace flitzzip::structured {

// Independent FZC1 record prefix and bounded reusable codec extent.
inline constexpr std::size_t kResearchRecordHeaderBytes = 10U;
inline constexpr std::size_t kResearchMaxBlockBytes = 8U * 1024U * 1024U;
inline constexpr std::size_t kCompactPrefixBytes = 2U;

}  // namespace flitzzip::structured

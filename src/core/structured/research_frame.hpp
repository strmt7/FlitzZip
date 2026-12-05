#pragma once

#include <cstddef>
#include <functional>
#include <span>

namespace flitzzip::structured {

// Each frame is independent and checksummed. The encoder's returned view
// borrows its exclusive workspace until the next call. The decoder writes
// the exact caller-owned extent; neither callback retains input spans.
using ResearchFrameEncoder = std::function<std::span<const std::byte>(std::span<const std::byte>)>;
using ResearchFrameDecoder = std::function<void(std::span<const std::byte>, std::span<std::byte>)>;

}  // namespace flitzzip::structured

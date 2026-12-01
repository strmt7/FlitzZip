#pragma once

#include <cstdint>

namespace flitzzip {

// Select an exact byte extent inside a pinned regular file. Offsets are
// absolute from the beginning of that file. Readers count bytes within it.
struct ArchiveInputRange {
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
};

}  // namespace flitzzip

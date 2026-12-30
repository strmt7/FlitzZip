#pragma once

// Original frozen invented neutral controls; no real user path or file.
#include "flzip_user_root_snapshot.hpp"

#include <array>
#include <string_view>
#include <vector>

namespace flitzzip::clean_user_root_snapshot::fixture {
struct MemberControl {
    std::string_view path;
    std::size_t extent;
    std::string_view sha256;
    std::size_t chunks;
};
struct Positive {
    std::string_view id, lexical_id;
    std::vector<MemberControl> members;
    std::size_t logical, read_calls;
};
extern const std::array<Positive, 9U> snapshots;

}  // namespace flitzzip::clean_user_root_snapshot::fixture

#pragma once

// Original frozen invented neutral controls; no real user path or file.
#include "flzip_user_root_snapshot.hpp"

#include <array>
#include <string_view>
#include <vector>

namespace flitzzip::clean_user_root_snapshot::fixture {
struct ReferenceNode {
    std::string_view path;
    Index parent;
    unsigned depth;
    Kind kind;
    Access access;
};
struct ReferencePlan {
    std::string_view id, canonical_sha256;
    std::vector<ReferenceNode> nodes;
    Index source, destination;
    std::vector<Index> order;
};
extern const std::array<ReferencePlan, 8U> plans;

}  // namespace flitzzip::clean_user_root_snapshot::fixture

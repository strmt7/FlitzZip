#pragma once

// Original frozen invented neutral controls; no real user path or file.
#include "flzip_user_root_snapshot.hpp"

#include <array>
#include <string_view>
#include <vector>

namespace flitzzip::clean_user_root_snapshot::fixture {
struct Lexical {
    std::string_view id, source, destination, final_leaf, staging_leaf;
    std::vector<std::string_view> files;
    PlanStatus want;
    std::size_t absolute{}, directories{}, members{}, owners{};
};
extern const std::array<Lexical, 55U> lexical;

}  // namespace flitzzip::clean_user_root_snapshot::fixture

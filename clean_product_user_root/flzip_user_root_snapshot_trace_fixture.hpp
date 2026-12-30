#pragma once

// Original frozen invented neutral controls; no real user path or file.
#include "flzip_user_root_snapshot.hpp"

#include <array>
#include <string_view>
#include <vector>

namespace flitzzip::clean_user_root_snapshot::fixture {
struct Retained {
    Index index;
    Life life;
};
struct Trace {
    std::string_view id, trigger, hash_retained;
    bool stop_before;
    Status terminal;
    int close_fault;  // -1 none, -2 hash
    std::size_t calls;
    std::vector<Retained> retained;
    std::vector<std::string_view> events;
};
extern const std::array<Trace, 28U> traces;

}  // namespace flitzzip::clean_user_root_snapshot::fixture

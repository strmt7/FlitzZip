#pragma once

// Original-only scope: LICENSES/Flitz-Noncommercial-1.0.txt; prior and independently
// applicable terms remain unchanged.

#include "core/path_safety.hpp"
#include "core/result.hpp"

#include <string>
#include <string_view>

namespace flitzzip::cli {

// Purpose: Admit a Linux development CLI argument without guessing a locale encoding.
// Inputs: The complete byte string from the native narrow argument boundary.
// Outputs: Returns exactly the admitted UTF-8 bytes, including an empty argument; rejects malformed scalar encoding
// or an embedded NUL. Uses the existing strict scalar validator, not archive path-component normalization.
inline std::string encode_utf8_cli_argument(std::string_view argument) {
    if (argument.find('\0') != std::string_view::npos) {
        throw ArchiveError("command-line argument contains invalid Unicode");
    }
    try {
        validate_utf8_name(argument);
    } catch (const ArchiveError&) {
        throw ArchiveError("command-line argument contains invalid Unicode");
    }
    return std::string(argument);
}

}  // namespace flitzzip::cli

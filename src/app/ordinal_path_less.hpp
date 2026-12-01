#pragma once

#include "core/result.hpp"

#include <windows.h>

#include <string>

namespace flitzzip::app {

// Compare normalized Windows path spellings using the same ordinal case folding for Queue and extraction names.
struct OrdinalPathLess {
    bool operator()(const std::wstring& left, const std::wstring& right) const {
        const int result = CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE);
        if (result == 0) {
            throw ArchiveError("Windows path names could not be compared");
        }
        return result == CSTR_LESS_THAN;
    }
};

}  // namespace flitzzip::app

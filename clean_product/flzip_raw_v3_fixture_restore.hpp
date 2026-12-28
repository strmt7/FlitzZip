#pragma once
// Original development-only reverse bridge for one five-byte ordinary Raw
// fixture in the current mature writer's documented version-three layout.
// It does not expand the v1 core API, select a default, or accept other v3
// paths, methods, entries, sizes or version combinations.
#include "flzip_raw_core.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <string_view>

namespace flitzzip::clean_raw_v3_fixture {

using clean_raw_v1::Byte;
using clean_raw_v1::Output;
using clean_raw_v1::Status;
using clean_raw_v1::View;
inline constexpr std::size_t logical = 5U;
inline constexpr std::size_t complete = logical + clean_raw_v1::framing_bytes;
inline constexpr std::size_t index = logical;
inline constexpr std::size_t footer = index + 76U;
inline constexpr std::size_t index_version = index + 4U;
inline constexpr std::size_t footer_version = footer + 4U;
static_assert(complete == 105U && footer + 24U == complete);

inline bool equal_ascii(View bytes, std::size_t at, std::string_view value) noexcept {
    for (const char c : value) {
        if (bytes[at++] != static_cast<Byte>(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

inline bool exact_v3(View bytes, std::size_t at) noexcept {
    return bytes[at] == Byte{3} && bytes[at + 1U] == Byte{0} && bytes[at + 2U] == Byte{0} && bytes[at + 3U] == Byte{0};
}

// Caller owns stable valid spans. Refusal leaves output untouched. This
// explicit adapter requires the v3 discriminator on both records; it takes a
// bounded private copy and substitutes only the two version fields so that
// the existing independently qualified strict v1 ordinary Raw validator
// checks every other byte, fixed path and CRC before its sole output write.
[[nodiscard]] inline Status restore(View archive, Output output) noexcept {
    if (output.size() != logical) {
        return Status::extent;
    }
    if (archive.size() != complete) {
        return Status::framing;
    }
    const std::less<const Byte*> less{};
    if (less(archive.data(), output.data() + output.size()) && less(output.data(), archive.data() + archive.size())) {
        return Status::overlap;
    }
    if (!equal_ascii(archive, index, "SUZP") || !equal_ascii(archive, footer, "SUZF")) {
        return Status::framing;
    }
    if (!exact_v3(archive, index_version) || !exact_v3(archive, footer_version)) {
        return Status::version;
    }
    std::array<Byte, complete> copy{};
    std::copy(archive.begin(), archive.end(), copy.begin());
    copy[index_version] = Byte{1};
    copy[footer_version] = Byte{1};
    return clean_raw_v1::restore(View(copy), logical, output);
}

}  // namespace flitzzip::clean_raw_v3_fixture

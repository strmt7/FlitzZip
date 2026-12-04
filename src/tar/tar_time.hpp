#pragma once

#include "core/file_publish.hpp"

#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace flitzzip::tar_detail {

inline constexpr std::uint64_t ticks_per_second = 10'000'000;
inline constexpr std::uint64_t unix_epoch_ticks = 11644473600ULL * ticks_per_second;

// Purpose: Format an exact UTC modification time for a POSIX PAX record.
// Inputs: `modified` measures 100 ns units from the Unix epoch.
// Outputs: Returns locale-independent decimal seconds with a fraction when needed.
inline std::string pax_time_text(ArchiveTimestamp modified) {
    const auto ticks = modified.time_since_epoch().count();
    const auto encoded = static_cast<std::uint64_t>(ticks);
    const auto magnitude = ticks < 0 ? 0U - encoded : encoded;
    std::string value = ticks < 0 ? "-" : "";
    value += std::to_string(magnitude / ticks_per_second);
    const auto fraction = magnitude % ticks_per_second;
    if (fraction) {
        auto digits = std::to_string(ticks_per_second + fraction);
        digits.erase(0, 1);
        digits.erase(digits.find_last_not_of('0') + 1);
        value.push_back('.');
        value += digits;
    }
    return value;
}

// Purpose: Form a UTC timestamp within the Windows file time range.
// Inputs: The absolute `seconds` and 100 ns `fraction` represent one signed decimal time.
// Outputs: Returns an exact UTC instant or no value if the time cannot be applied.
inline std::optional<ArchiveTimestamp> archive_time(std::uint64_t seconds, std::uint32_t fraction, bool negative) {
    constexpr auto latest = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) - unix_epoch_ticks;
    // SetFileTime treats a zero FILETIME as an instruction to leave the field alone.
    const auto limit = negative ? unix_epoch_ticks - 1 : latest;
    if (seconds > limit / ticks_per_second) {
        return std::nullopt;
    }
    const auto whole = seconds * ticks_per_second;
    if (fraction > limit - whole) {
        return std::nullopt;
    }
    const auto ticks = static_cast<std::int64_t>(whole + fraction);
    return ArchiveTimestamp{ArchiveTimestamp::duration{negative ? -ticks : ticks}};
}

// Purpose: Decode the decimal timestamp in a PAX mtime record.
// Inputs: `value` is borrowed bytes for a single optional timestamp field.
// Outputs: Returns exact 100 ns units when representable. Truncates extra precision toward zero and ignores invalid
// data.
inline std::optional<ArchiveTimestamp> pax_time(std::string_view value) {
    const bool negative = value.starts_with('-');
    if (negative || value.starts_with('+')) {
        value.remove_prefix(1);
    }
    const auto dot = value.find('.');
    const auto whole = value.substr(0, dot);
    if (whole.empty()) {
        return std::nullopt;
    }
    std::uint64_t seconds = 0;
    const auto end = whole.data() + whole.size();
    const auto parsed = std::from_chars(whole.data(), end, seconds);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return std::nullopt;
    }
    if (dot == std::string_view::npos) {
        return archive_time(seconds, 0, negative);
    }
    const auto decimals = value.substr(dot + 1);
    if (decimals.empty()) {
        return std::nullopt;
    }
    std::uint32_t place = 1'000'000;
    std::uint32_t fraction = 0;
    for (const char digit : decimals) {
        if (digit < '0' || digit > '9') {
            return std::nullopt;
        }
        fraction += static_cast<std::uint32_t>(digit - '0') * place;
        place /= 10U;
    }
    return archive_time(seconds, fraction, negative);
}

// Purpose: Decode the signed whole-second time in a GNU base-256 TAR field.
// Inputs: `field` carries a known binary timestamp, including the encoding bit in its first byte.
// Outputs: Returns an exact UTC instant or no value for an unrepresentable timestamp.
inline std::optional<ArchiveTimestamp> binary_time(std::span<const unsigned char> field) {
    const bool negative = (field.front() & 0x40U) != 0;
    const unsigned int flip = negative ? 0xffU : 0U;
    std::uint64_t magnitude = (field.front() ^ flip) & 0x7fU;
    for (const auto digit : field.subspan(1)) {
        if (magnitude > (std::numeric_limits<std::uint64_t>::max() >> 8U)) {
            return std::nullopt;
        }
        magnitude = magnitude << 8U | (digit ^ flip);
    }
    if (negative) {
        if (magnitude == std::numeric_limits<std::uint64_t>::max()) {
            return std::nullopt;
        }
        ++magnitude;
    }
    return archive_time(magnitude, 0, negative);
}

// Purpose: Decode the optional time in a TAR header.
// Inputs: `field` is the borrowed 12-byte modification-time field.
// Outputs: Returns an exact second for valid octal or GNU base-256 fields. An empty or invalid field has no time.
inline std::optional<ArchiveTimestamp> header_time(std::span<const char, 12> field) {
    const auto first_byte = static_cast<unsigned char>(field.front());
    if ((first_byte & 0x80U) != 0) {
        return binary_time({reinterpret_cast<const unsigned char*>(field.data()), field.size()});
    }
    constexpr std::string_view padding{" \0", 2};
    const std::string_view raw(field.data(), field.size());
    const auto first = raw.find_first_not_of(padding);
    if (first == std::string_view::npos) {
        return std::nullopt;
    }
    const auto past = raw.find_last_not_of(padding) + 1;
    const auto digits = raw.substr(first, past - first);
    std::uint64_t seconds = 0;
    const auto end = digits.data() + digits.size();
    const auto parsed = std::from_chars(digits.data(), end, seconds, 8);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        return std::nullopt;
    }
    return archive_time(seconds, 0, false);
}

}  // namespace flitzzip::tar_detail

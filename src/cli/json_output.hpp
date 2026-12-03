#pragma once

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <string_view>

namespace flitzzip::cli::detail {

// Purpose: Append one JSON string token.
// Inputs: `output` is a borrowed stream and `value` is UTF-8 text.
// Outputs: Quotes the token and escapes control bytes, quotes, and backslashes. Copies the remaining bytes unchanged.
inline void write_json_string(std::ostream& output, std::string_view value) {
    constexpr std::string_view hex = "0123456789abcdef";
    output.put('"');
    std::size_t next = 0;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const auto byte = static_cast<unsigned char>(value[i]);
        if (byte >= 0x20U && byte != '"' && byte != '\\') {
            continue;
        }
        output << value.substr(next, i - next);
        if (byte < 0x20U) {
            output << "\\u00" << hex[byte >> 4U] << hex[byte & 0x0FU];
        } else {
            output << '\\' << value[i];
        }
        next = i + 1U;
    }
    output << value.substr(next) << '"';
}

// Purpose: Append an exact unsigned JSON integer.
// Inputs: `output` is a borrowed stream and `number` is an unsigned 64-bit count.
// Outputs: Writes decimal digits independently of stream locale and formatting flags.
inline void write_json_count(std::ostream& output, std::uint64_t number) {
    std::array<char, std::numeric_limits<std::uint64_t>::digits10 + 1> digits;
    const auto encoded = std::to_chars(digits.data(), digits.data() + digits.size(), number);
    output.write(digits.data(), static_cast<std::streamsize>(encoded.ptr - digits.data()));
}

}  // namespace flitzzip::cli::detail

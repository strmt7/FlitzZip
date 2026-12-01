#pragma once

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <string_view>

namespace flitzzip::cli::detail {

// Strings are supplied as UTF-8. Copy runs of unescaped bytes directly to the stream.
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

// Emit every count in base 10, independent of the output stream's locale and format flags.
inline void write_json_count(std::ostream& output, std::uint64_t number) {
    std::array<char, std::numeric_limits<std::uint64_t>::digits10 + 1> digits;
    const auto encoded = std::to_chars(digits.data(), digits.data() + digits.size(), number);
    output.write(digits.data(), static_cast<std::streamsize>(encoded.ptr - digits.data()));
}

}  // namespace flitzzip::cli::detail

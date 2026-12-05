#include "core/structured/literal_columns.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {

void require(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void check_partition(char separator, bool crlf, bool final_lf) {
    const std::string delim(1U, separator);
    std::string source;
    for (unsigned row = 0; row < 180U; ++row) {
        if (row != 0U) {
            source += crlf ? "\r\n" : "\n";
        }
        if (row == 0U || row == 33U || row == 109U) {
            source += "irregular row";
        } else {
            source += std::to_string(row) + delim + delim + "\"literal\"" + delim + "x";
            if (row == 83U) {
                source.push_back('\0');
            }
        }
    }
    if (final_lf) {
        source += crlf ? "\r\n" : "\n";
    }
    const auto layout = detect_literal_layout(source);
    require(layout == LiteralLayout{separator, 4U}, "literal research layout differs");
    const auto partition = partition_literal_columns(source, *layout);
    require(partition && partition->rows == 180U + static_cast<unsigned>(final_lf),
            "literal research partition geometry differs");
    require(restore_literal_columns(*partition, source.size()) == source, "literal research partition bytes differ");
}

void check_lexical(std::string_view token, std::uint8_t scale, std::uint8_t width, bool exceptions) {
    std::string values;
    for (unsigned index = 0; index < 100U; ++index) {
        if (index != 0U) {
            values.push_back('\n');
        }
        if (exceptions && index == 14U) {
            values += "-0.00";
        } else if (exceptions && index == 27U) {
            values += "000.1";
        } else if (exceptions && index == 52U) {
            values += "+1.00";
        } else if (exceptions && index == 99U) {
            // Empty, final exceptional token is still a value.
        } else {
            if ((index % 3U) == 0U) {
                values.push_back('-');
            }
            values += token;
        }
    }
    const auto payload = encode_lexical_column(values, 100U);
    require(payload && (*payload)[0] == static_cast<std::byte>(scale) && (*payload)[1] == static_cast<std::byte>(width),
            "literal research lexical scale or width differs");
    require(restore_lexical_column(*payload, 100U, values.size()) == values, "literal research lexical bytes differ");
}

// Purpose: Exercise ordinary and mixed cursor row assembly.
// Inputs: None; a fixed table with raw, fixed, mixed and exceptional tokens.
// Outputs: Checks exact rows from both cursor paths; throws on mismatch.
void check_compact_streams() {
    std::string source;
    constexpr std::array spellings{"123.000", "123.00", "123.0", "123"};
    for (std::size_t row = 0; row < 140U; ++row) {
        if (row == 0U || row == 71U) {
            source += "irregular\n";
            continue;
        }
        source += row % 2U == 0U ? "label;" : ";";
        source += row == 23U ? "-0.00" : spellings[row % spellings.size()];
        source += row == 92U ? ";\n" : ";17.50\n";
    }
    const auto partition = partition_literal_columns(source, {';', 3U});
    require(partition && partition->regular == 138U, "literal research compact stream fixture differs");
    const auto raw = [](std::string_view text) {
        const auto bytes = std::as_bytes(std::span(text));
        return LiteralDecodedStream{{bytes.begin(), bytes.end()}, text.size(), std::nullopt};
    };
    std::vector<LiteralDecodedStream> columns;
    columns.push_back(raw(partition->columns[0]));
    for (const auto mode : {LexicalMode::MixedScale, LexicalMode::FixedScale}) {
        const auto& text = partition->columns[columns.size()];
        auto packed = encode_lexical_column(text, partition->regular, mode);
        require(packed.has_value(), "literal research compact stream fixture not admitted");
        columns.push_back({std::move(*packed), text.size(), mode});
    }
    std::vector<std::byte> output(source.size(), std::byte{0xa7});
    restore_literal_streams(partition->layout, partition->rows, partition->regular, partition->bitmap,
                            raw(partition->exceptions), std::move(columns), output);
    require(std::ranges::equal(output, std::as_bytes(std::span(source))),
            "literal research compact stream row assembly differs");
    columns.clear();
    for (const auto& column : partition->columns) {
        columns.push_back(raw(column));
    }
    std::ranges::fill(output, std::byte{0xa7});
    restore_literal_streams(partition->layout, partition->rows, partition->regular, partition->bitmap,
                            raw(partition->exceptions), std::move(columns), output);
    require(std::ranges::equal(output, std::as_bytes(std::span(source))),
            "literal research ordinary stream row assembly differs");
}

// Purpose: Check delimiter geometry, exact exceptions and ordinary fallback.
// Inputs: None; deterministic literal rows and an opaque control.
// Outputs: Count of independently checked coordinate cases.
unsigned check_layout_cases() {
    unsigned checks = 0;
    for (const auto separator : {';', ',', '\t', '|'}) {
        for (const bool crlf : {false, true}) {
            for (const bool final_lf : {false, true}) {
                check_partition(separator, crlf, final_lf);
                ++checks;
            }
        }
    }
    require(!detect_literal_layout("ordinary\ntext\n") && !partition_literal_columns("plain", {';', 2U}),
            "literal research accepted ordinary text");
    ++checks;
    // Explicit forward column coordinates and exceptional row position.
    const std::string rows = "a;b\nbad\n0;x\n1;y\n2;z\n3;q\n4;r\n5;s\n6;t\n7;u\n8;v";
    const auto coordinates = partition_literal_columns(rows, {';', 2U});
    require(coordinates && coordinates->rows == 11U && coordinates->regular == 10U &&
                coordinates->bitmap == std::vector{std::byte{0xfd}, std::byte{0x07}} &&
                coordinates->exceptions == "bad" &&
                coordinates->columns ==
                    std::vector<std::string>{"a\n0\n1\n2\n3\n4\n5\n6\n7\n8", "b\nx\ny\nz\nq\nr\ns\nt\nu\nv"} &&
                restore_literal_columns(*coordinates, rows.size()) == rows,
            "literal research forward column coordinate mismatch");
    ++checks;
    std::vector<std::byte> direct(rows.size(), std::byte{0xa7});
    restore_literal_columns_into(*coordinates, direct);
    require(std::ranges::equal(direct, std::as_bytes(std::span(rows))),
            "literal research direct output differs from forward coordinates");
    ++checks;
    std::string opaque;
    for (unsigned row = 0; row < 100U; ++row) {
        opaque.append("\0\0;\0\0\n", 6U);
    }
    require(!detect_literal_layout(opaque), "literal research text screen retained opaque control rows");
    ++checks;
    return checks;
}

}  // namespace

// Purpose: Check literal layout, independent field/exception recovery and exact lexical coding.
// Inputs: None; fixed byte controls and all admitted delimiters and packed widths.
// Outputs: Counts verified cases and throws on incorrect forward coordinates or readback.
void test_literal_columns() {
    unsigned checks = check_layout_cases();
    // Explicit coordinate check: code 1, -1, 2 => signed differences 1,-2,3.
    const std::string fixed = "0.01\n-0.01\n0.02";
    const auto exact = encode_lexical_column(fixed, 3U);
    constexpr std::array expected{std::byte{2}, std::byte{1}, std::byte{0}, std::byte{0}, std::byte{0},
                                  std::byte{0}, std::byte{2}, std::byte{3}, std::byte{6}};
    require(exact && std::ranges::equal(*exact, expected) && restore_lexical_column(*exact, 3U, fixed.size()) == fixed,
            "literal research lexical coordinate mismatch");
    ++checks;
    const std::string wrapped = "321.00\n-321.00\n0.00";
    const auto wrapped_payload = encode_lexical_column(wrapped, 3U);
    constexpr std::array wrapped_expected{std::byte{2},    std::byte{2},    std::byte{0},    std::byte{0},
                                          std::byte{0},    std::byte{0},    std::byte{0xc8}, std::byte{0x70},
                                          std::byte{0xc8}, std::byte{0xfa}, std::byte{0x0a}, std::byte{0xfa}};
    require(wrapped_payload && std::ranges::equal(*wrapped_payload, wrapped_expected) &&
                restore_lexical_column(*wrapped_payload, 3U, wrapped.size()) == wrapped,
            "literal research modular word coordinate mismatch");
    ++checks;
    for (const bool exceptions : {false, true}) {
        check_lexical("0.99", 2U, 1U, exceptions);
        check_lexical("321.00", 2U, 2U, exceptions);
        check_lexical("123456789", 0U, 4U, exceptions);
        check_lexical("4503599627370496", 0U, 8U, exceptions);
        checks += 4U;
    }
    // Mixed lexical scale stream: all numerical values are 1, but the
    // exact original fractional spelling varies from three digits to zero.
    constexpr std::size_t mixed_count = 40U;
    const std::array<std::string_view, 4> spellings{"1.000", "1.00", "1.0", "1"};
    std::string mixed;
    for (std::size_t row = 0; row < mixed_count; ++row) {
        if (row != 0U) {
            mixed.push_back('\n');
        }
        mixed += spellings[row % spellings.size()];
    }
    std::vector<std::byte> mixed_expected(6U + mixed_count * 3U);
    mixed_expected[0] = std::byte{3};
    mixed_expected[1] = std::byte{2};
    // First common integer is 1000 => zigzag 2000 (0x07D0), all
    // following modular differences are zero, then literal scale bytes.
    mixed_expected[6U] = std::byte{0xd0};
    mixed_expected[6U + mixed_count] = std::byte{0x07};
    for (std::size_t row = 0; row < mixed_count; ++row) {
        mixed_expected[6U + mixed_count * 2U + row] = static_cast<std::byte>(3U - row % 4U);
    }
    const auto mixed_payload = encode_lexical_column(mixed, mixed_count, LexicalMode::MixedScale);
    require(!encode_lexical_column(mixed, mixed_count) && mixed_payload && *mixed_payload == mixed_expected &&
                restore_lexical_column(*mixed_payload, mixed_count, mixed.size(), LexicalMode::MixedScale) == mixed,
            "literal research mixed scale coordinate mismatch");
    ++checks;
    unsigned visits = 0U;
    visit_lexical_candidates(mixed, mixed_count, true, [&](LexicalMode mode, std::span<const std::byte> payload) {
        require(mode == LexicalMode::MixedScale && std::ranges::equal(payload, mixed_expected),
                "literal research shared sample candidate differs");
        ++visits;
    });
    require(visits == 1U, "literal research shared sample candidate count differs");
    ++checks;
    std::string varied;
    const std::array<std::string_view, 4> values{"123.40", "123.4", "123", "123.456"};
    for (std::size_t row = 0; row < 100U; ++row) {
        if (row != 0U) {
            varied.push_back('\n');
        }
        if (row == 11U) {
            varied += "-0.00";
        } else if (row == 22U) {
            varied += "4503599627370496";  // Cannot normalize within the exact code range.
        } else if (row == 33U) {
            varied += "1.234567";  // Rare scale outside the admitted common scale.
        } else if (row != 99U) {
            if (row % 2U == 1U) {
                varied.push_back('-');
            }
            varied += values[row % values.size()];
        }
    }
    const auto varied_payload = encode_lexical_column(varied, 100U, LexicalMode::MixedScale);
    require(varied_payload &&
                restore_lexical_column(*varied_payload, 100U, varied.size(), LexicalMode::MixedScale) == varied,
            "literal research mixed scale exceptional strings differ");
    ++checks;
    require(!encode_lexical_column("-0.0\n+1.0\n001.0\n1e3", 4U), "literal research normalized a noncanonical string");
    ++checks;
    check_compact_streams();
    checks += 2U;
    std::cout << "literal_column_exact_checks=" << checks << '\n';
}

}  // namespace flitzzip::research

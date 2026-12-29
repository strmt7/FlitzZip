#include "test_compat_fixture.hpp"
#include "test_sevenzip_unicode_fixture.hpp"
#include "test_stream_progress.hpp"
#include "test_util.hpp"

#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/checksum.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "core/resource_limits.hpp"
#include "core/stream_position.hpp"
#include "core/windows_handle.hpp"
#include "sevenzip/sevenzip_adapter.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>

namespace {

constexpr std::array<unsigned char, 174> kNestedSevenZipFixture{
    0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C, 0x00, 0x03, 0x3D, 0x43, 0x5A, 0x95, 0x6E, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x53, 0x98, 0x07, 0xA4, 0x01, 0x00, 0x0F, 0x73,
    0x65, 0x76, 0x65, 0x6E, 0x7A, 0x69, 0x70, 0x20, 0x70, 0x61, 0x79, 0x6C, 0x6F, 0x61, 0x64, 0x00, 0x00, 0x00,
    0x81, 0x33, 0x07, 0xAE, 0x0F, 0xCF, 0x39, 0xB0, 0x0C, 0x07, 0xC8, 0x43, 0x7F, 0x41, 0xB1, 0xFA, 0xFD, 0xE2,
    0xFB, 0x79, 0xDB, 0x20, 0x2B, 0xAD, 0x5E, 0x2C, 0x2A, 0x08, 0x11, 0x40, 0xDD, 0xAF, 0x93, 0x26, 0x4C, 0x87,
    0xDD, 0x72, 0x24, 0xFF, 0x4E, 0x59, 0xEE, 0xE8, 0x34, 0x54, 0xB0, 0xAD, 0x39, 0x27, 0x50, 0xB2, 0xAD, 0x8D,
    0xB6, 0xC9, 0xF8, 0x8C, 0x2D, 0xE1, 0x19, 0x25, 0x71, 0xE0, 0xDE, 0x9B, 0x28, 0xC7, 0x3A, 0xA1, 0x35, 0x2D,
    0x26, 0x09, 0xCC, 0xCB, 0xC8, 0xE1, 0xCC, 0x68, 0x28, 0x86, 0xDD, 0xFC, 0xEF, 0x33, 0xC0, 0x00, 0x17, 0x06,
    0x14, 0x01, 0x09, 0x5A, 0x00, 0x07, 0x0B, 0x01, 0x00, 0x01, 0x23, 0x03, 0x01, 0x01, 0x05, 0x5D, 0x00, 0x00,
    0x40, 0x00, 0x0C, 0x5E, 0x0A, 0x01, 0xA7, 0x80, 0x03, 0x07, 0x00, 0x00,
};

// Authored by bsdtar 3.8.11 with --format=7zip --options 7zip:compression=deflate.
constexpr std::array<unsigned char, 207> kDeflateSevenZipFixture{
    0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C, 0x00, 0x03, 0x78, 0x1B, 0xE7, 0xF4, 0x46, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x69, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB4, 0x3F, 0x91, 0xFB, 0xED, 0xC9, 0xA1, 0x15, 0x80, 0x20,
    0x14, 0x00, 0xC0, 0xEE, 0x14, 0x4C, 0x60, 0x75, 0x01, 0x0B, 0x63, 0xF0, 0x1E, 0xDF, 0xC4, 0x43, 0x02, 0x05, 0xA7,
    0xD7, 0x31, 0x0C, 0x57, 0xAE, 0x5C, 0xEE, 0x35, 0x46, 0x7C, 0xF4, 0x99, 0x8E, 0x27, 0x9D, 0x71, 0xB5, 0x32, 0x23,
    0x8D, 0xB2, 0xDA, 0x5D, 0xEA, 0xBE, 0x65, 0xEF, 0xBD, 0xF7, 0xDE, 0x7B, 0xEF, 0xBD, 0xF7, 0xDE, 0x7B, 0xEF, 0xBD,
    0xF7, 0xDE, 0x7B, 0xFF, 0xAB, 0x7F, 0x01, 0x01, 0x04, 0x06, 0x00, 0x01, 0x09, 0x46, 0x00, 0x07, 0x0B, 0x01, 0x00,
    0x01, 0x03, 0x04, 0x01, 0x08, 0x0C, 0x99, 0xE0, 0x00, 0x08, 0x0A, 0x01, 0x9B, 0x13, 0x97, 0xA6, 0x00, 0x00, 0x05,
    0x01, 0x11, 0x19, 0x00, 0x70, 0x00, 0x61, 0x00, 0x79, 0x00, 0x6C, 0x00, 0x6F, 0x00, 0x61, 0x00, 0x64, 0x00, 0x2E,
    0x00, 0x74, 0x00, 0x78, 0x00, 0x74, 0x00, 0x00, 0x00, 0x14, 0x0A, 0x01, 0x00, 0xDC, 0xE6, 0xC8, 0xED, 0x04, 0x83,
    0xDD, 0x01, 0x12, 0x0A, 0x01, 0x00, 0xDC, 0xE6, 0xC8, 0xED, 0x04, 0x83, 0xDD, 0x01, 0x13, 0x0A, 0x01, 0x00, 0x5E,
    0x21, 0xC8, 0xED, 0x04, 0x83, 0xDD, 0x01, 0x15, 0x06, 0x01, 0x00, 0x20, 0x80, 0x80, 0x81, 0x00, 0x00,
};

// 7-Zip 26.06 with -m0=Copy -ms=off -mhc=off and timestamps disabled.
// first.bin and second.bin occupy separate folders.
constexpr std::array<unsigned char, 200> kNonSolidSevenZipFixture{
    0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C, 0x00, 0x04, 0xE3, 0xD4, 0x85, 0xC4, 0x3E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x6A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x49, 0xD3, 0x94, 0x4A, 0x69, 0x6E, 0x64, 0x65, 0x70, 0x65,
    0x6E, 0x64, 0x65, 0x6E, 0x74, 0x20, 0x66, 0x69, 0x72, 0x73, 0x74, 0x20, 0x66, 0x6F, 0x6C, 0x64, 0x65, 0x72, 0x20,
    0x62, 0x79, 0x74, 0x65, 0x73, 0x73, 0x65, 0x63, 0x6F, 0x6E, 0x64, 0x20, 0x66, 0x6F, 0x6C, 0x64, 0x65, 0x72, 0x20,
    0x70, 0x61, 0x79, 0x6C, 0x6F, 0x61, 0x64, 0x20, 0x74, 0x6F, 0x20, 0x72, 0x65, 0x73, 0x74, 0x6F, 0x72, 0x65, 0x01,
    0x04, 0x06, 0x00, 0x02, 0x09, 0x1E, 0x20, 0x00, 0x07, 0x0B, 0x02, 0x00, 0x01, 0x01, 0x00, 0x01, 0x01, 0x00, 0x0C,
    0x1E, 0x20, 0x00, 0x08, 0x0A, 0x01, 0x0B, 0xE9, 0x01, 0x90, 0x71, 0xCC, 0x7A, 0xD1, 0x00, 0x00, 0x05, 0x02, 0x19,
    0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x2B, 0x00, 0x66, 0x00, 0x69, 0x00, 0x72, 0x00, 0x73, 0x00, 0x74, 0x00,
    0x2E, 0x00, 0x62, 0x00, 0x69, 0x00, 0x6E, 0x00, 0x00, 0x00, 0x73, 0x00, 0x65, 0x00, 0x63, 0x00, 0x6F, 0x00, 0x6E,
    0x00, 0x64, 0x00, 0x2E, 0x00, 0x62, 0x00, 0x69, 0x00, 0x6E, 0x00, 0x00, 0x00, 0x19, 0x00, 0x15, 0x0A, 0x01, 0x00,
    0x20, 0x80, 0x80, 0x81, 0x20, 0x80, 0x80, 0x81, 0x00, 0x00,
};

// Purpose: Write an embedded 7z fixture to disk.
// Inputs: `archive` is the destination and `bytes` are the exact archive bytes.
// Outputs: Creates or replaces a small 7z fixture.
void write_7z_fixture(const std::filesystem::path& archive,
                      std::span<const unsigned char> bytes = kNestedSevenZipFixture) {
    std::ofstream output(archive, std::ios::binary | std::ios::trunc);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();
}

// Purpose: Append a little-endian 32-bit field to a handcrafted 7z header.
// Inputs: `bytes` receives the encoding and `value` is the decoded integer.
// Outputs: Appends four bytes.
void append_le32(std::vector<unsigned char>& bytes, std::uint32_t value) {
    for (unsigned int shift = 0; shift < 32U; shift += 8U) {
        bytes.push_back(static_cast<unsigned char>((value >> shift) & 0xFFU));
    }
}

// Purpose: Append a little-endian 64-bit field to a handcrafted 7z header.
// Inputs: `bytes` receives the encoding and `value` is the decoded integer.
// Outputs: Appends eight bytes.
void append_le64(std::vector<unsigned char>& bytes, std::uint64_t value) {
    for (unsigned int shift = 0; shift < 64U; shift += 8U) {
        bytes.push_back(static_cast<unsigned char>((value >> shift) & 0xFFU));
    }
}

// Purpose: Calculate the standard 7z CRC-32 for a byte span.
// Inputs: `bytes` is the exact serialized header region.
// Outputs: Returns its CRC-32.
std::uint32_t sevenzip_crc32(std::span<const unsigned char> bytes) {
    return flitzzip::crc32(std::as_bytes(bytes));
}

// Purpose: Wrap an unencoded next-header body in a complete 7z signature header.
// Inputs: `next_header` contains a small attacker-controlled 7z metadata stream.
// Outputs: Returns a checksum-correct archive with an unencoded header and optional packed bytes.
std::vector<unsigned char> make_unencoded_7z(std::span<const unsigned char> next_header,
                                             std::span<const unsigned char> packed = {}) {
    std::vector<unsigned char> start_fields;
    append_le64(start_fields, packed.size());
    append_le64(start_fields, next_header.size());
    append_le32(start_fields, sevenzip_crc32(next_header));

    std::vector<unsigned char> archive{0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C, 0x00, 0x04};
    append_le32(archive, sevenzip_crc32(start_fields));
    archive.insert(archive.end(), start_fields.begin(), start_fields.end());
    archive.insert(archive.end(), packed.begin(), packed.end());
    archive.insert(archive.end(), next_header.begin(), next_header.end());
    return archive;
}

// Purpose: Read a full text file for extraction equality checks.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete file payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Count regular files below a directory for no-output assertions.
// Inputs: `root` is the directory tree to inspect.
// Outputs: Returns the number of regular files; missing roots count as zero.
std::uint64_t count_regular_files(const std::filesystem::path& root) {
    if (!std::filesystem::exists(root)) {
        return 0;
    }
    std::uint64_t count = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) {
            ++count;
        }
    }
    return count;
}

// Purpose: Independently frame one named empty 7z file using the SDK's published FilesInfo wire grammar.
// Inputs: UTF-16 name units; no packed data. Outputs: A checksum-correct archive with an explicit nine-byte size field.
std::vector<unsigned char> make_empty_named_7z(std::u16string_view name) {
    std::vector<unsigned char> header{1, 5, 1, 14, 1, 0x80, 15, 1, 0x80, 17, 0xFF};
    append_le64(header, 1U + (static_cast<std::uint64_t>(name.size()) + 1U) * 2U);
    header.push_back(0);
    for (const auto unit : name) {
        header.push_back(static_cast<unsigned char>(unit & 0xFFU));
        header.push_back(static_cast<unsigned char>(unit >> 8U));
    }
    header.insert(header.end(), {0, 0, 0, 0});
    return make_unencoded_7z(header);
}

// Independently frame one Copy-method folder. Nine-byte size fields avoid an
// additional variable-length integer encoder; CRCs cover exact serialized bytes.
std::filesystem::path make_7z_cancellation_archive(const std::filesystem::path& root, std::string_view expected) {
    const std::span<const unsigned char> payload(reinterpret_cast<const unsigned char*>(expected.data()),
                                                 expected.size());
    std::vector<unsigned char> header{1, 4, 6, 0, 1, 9, 0xFF};
    append_le64(header, payload.size());
    // End PackInfo; one inline folder with one Copy coder and its unpacked size.
    header.insert(header.end(), {0, 7, 11, 1, 0, 1, 1, 0, 12, 0xFF});
    append_le64(header, payload.size());
    header.insert(header.end(), {10, 1});
    append_le32(header, sevenzip_crc32(payload));
    // End UnpackInfo and MainStreamsInfo; one UTF-16 name in FilesInfo.
    header.insert(header.end(), {0, 0, 5, 1, 17, 25, 0});
    for (const auto unit : std::u16string_view(u"payload.bin")) {
        header.push_back(static_cast<unsigned char>(unit & 255U));
        header.push_back(static_cast<unsigned char>(unit >> 8U));
    }
    header.insert(header.end(), {0, 0, 0, 0});
    const auto archive = root / "input.7z";
    write_7z_fixture(archive, make_unencoded_7z(header, payload));
    return archive;
}

}  // namespace

// Purpose: Preserve logical 7z names and refuse ambiguous selected output before payload publication.
// Inputs: A Copy-method file with an optional empty-stream file and a separate single significant leading name.
// Outputs: Inventory and verification retain both names; direct/staged alias restore refuses; single readback succeeds.
TEST_CASE(sevenzip_materialization_alias_pairs_preserve_inventory_and_prevent_output) {
    const auto root = test_temp_dir("7z-materialization-aliases");
    const auto make_fixture = [](std::u16string_view name, std::string_view expected,
                                 std::optional<std::u16string_view> empty_name) {
        REQUIRE_TRUE(!name.empty() && name.size() <= 64U);
        REQUIRE_TRUE(!expected.empty() && expected.size() <= 16U);
        REQUIRE_TRUE(!empty_name || (!empty_name->empty() && empty_name->size() <= 64U));
        const std::span<const unsigned char> payload(reinterpret_cast<const unsigned char*>(expected.data()),
                                                     expected.size());
        // One packed Copy folder, one nonempty stream, optional second empty file.
        std::vector<unsigned char> header{1, 4, 6, 0, 1, 9, 0xFF};
        append_le64(header, payload.size());
        header.insert(header.end(), {0, 7, 11, 1, 0, 1, 1, 0, 12, 0xFF});
        append_le64(header, payload.size());
        header.insert(header.end(), {10, 1});
        append_le32(header, sevenzip_crc32(payload));
        header.insert(header.end(), {0, 0, 5, static_cast<unsigned char>(empty_name ? 2 : 1)});
        if (empty_name) {
            // EmptyStream selects file index one; EmptyFile marks that one selected stream as a file.
            header.insert(header.end(), {14, 1, 0x40, 15, 1, 0x80});
        }
        header.insert(header.end(), {17, 0xFF});
        const auto units = name.size() + 1U + (empty_name ? empty_name->size() + 1U : 0U);
        append_le64(header, 1U + static_cast<std::uint64_t>(units) * 2U);
        header.push_back(0);
        const auto append_name = [&](std::u16string_view value) {
            for (const auto unit : value) {
                header.push_back(static_cast<unsigned char>(unit & 255U));
                header.push_back(static_cast<unsigned char>(unit >> 8U));
            }
            header.insert(header.end(), {0, 0});
        };
        append_name(name);
        if (empty_name) {
            append_name(*empty_name);
        }
        header.insert(header.end(), {0, 0});
        return make_unencoded_7z(header, payload);
    };
    const auto archive = root / "pair.7z";
    write_7z_fixture(archive, make_fixture(u"plain.txt", "a", std::u16string_view(u" plain.txt")));
    const auto inventory = flitzzip::inspect_7z(archive);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.members[0].path, "plain.txt");
    REQUIRE_EQ(inventory.members[1].path, " plain.txt");
    const auto verified = flitzzip::verify_7z(archive);
    REQUIRE_EQ(verified.entries, 2U);
    REQUIRE_EQ(verified.output_bytes, 1U);
    const auto extract = [&](const flitzzip::ExtractionDestination& target) {
        (void)flitzzip::extract_7z_in_context(archive, target, {});
    };
    const auto absent = root / "absent";
    const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
        bool alias = false;
        try {
            flitzzip::ExtractionPublicationOptions options{};
            options.destination = output;
            options.validate_before_publish = staged;
            flitzzip::extract_with_publication_context(options, extract);
        } catch (const flitzzip::SecurityError& error) {
            const auto message = std::string_view(error.what());
            alias = message.find("ambiguous Windows leading-space aliases") != std::string_view::npos;
        }
        REQUIRE_TRUE(alias);
    };
    require_refusal(absent, false);
    REQUIRE_TRUE(!std::filesystem::exists(absent));
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        std::filesystem::create_directories(output);
        const auto sentinel = output / "existing.txt";
        std::ofstream(sentinel) << "retain";
        require_refusal(output, staged);
        REQUIRE_EQ(read_text_file(sentinel), "retain");
        const std::filesystem::directory_iterator end;
        const auto entries = std::distance(std::filesystem::directory_iterator(output), end);
        REQUIRE_EQ(entries, 1);
        REQUIRE_EQ(std::filesystem::directory_iterator(output)->path(), sentinel);
    }
    const auto single = root / "single.7z";
    write_7z_fixture(single, make_fixture(u" leading.txt", "b", std::nullopt));
    const auto positive = root / "positive";
    REQUIRE_EQ(flitzzip::extract_7z(single, positive, false).entries, 1U);
    const auto entry = std::filesystem::directory_iterator(positive)->path();
    REQUIRE_EQ(entry.filename().string(), " leading.txt");
    REQUIRE_EQ(read_text_file(entry), "b");
    REQUIRE_EQ(count_regular_files(positive), 1U);
    std::filesystem::remove_all(root);
}

TEST_CASE(sevenzip_cancellation_fixture_has_valid_stored_payload) {
    flitzzip_test::with_stream_cancellation_fixture("7z-cancel-valid", make_7z_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_stream_fixture_readback(
                                                            archive, output, expected, flitzzip::extract_7z);
                                                        flitzzip_test::export_compat_fixture(archive, output);
                                                    });
}

TEST_CASE(sevenzip_extraction_validation_is_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("7z-cancel-validation", make_7z_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_validation_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_7z, 3U);
                                                    });
}

TEST_CASE(sevenzip_extraction_payload_windows_are_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("7z-cancel-windows", make_7z_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_stream_window_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_7z, true);
                                                    });
}

// Purpose: Prove signed seek admission at every small position and the independently calculated 64-bit extremes.
// Inputs: Bounded exhaustive small arithmetic and explicit minimum/maximum signed/unsigned cases; no filesystem work.
// Outputs: Requires exact positions or rejection, including a constant-evaluated minimum signed displacement.
TEST_CASE(stream_seek_position_bounds_are_overflow_safe) {
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    constexpr auto signed_maximum = std::numeric_limits<std::int64_t>::max();
    constexpr auto signed_minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto half = std::uint64_t{1} << 63U;
    static_assert(flitzzip::checked_stream_seek_position(half, signed_minimum, maximum) == 0U);
    struct Case {
        std::uint64_t base;
        std::int64_t offset;
        std::uint64_t extent;
        std::optional<std::uint64_t> expected;
    };
    const Case cases[] = {
        {maximum, 0, maximum, maximum},
        {maximum, 1, maximum, std::nullopt},
        {maximum, -1, maximum, maximum - 1U},
        {0, signed_maximum, maximum, static_cast<std::uint64_t>(signed_maximum)},
        {maximum - signed_maximum, signed_maximum, maximum, maximum},
        {maximum - signed_maximum + 1U, signed_maximum, maximum, std::nullopt},
        {half, signed_minimum, maximum, 0U},
        {half - 1U, signed_minimum, maximum, std::nullopt},
        {half + 1U, signed_minimum, maximum, 1U},
        {0, signed_minimum, maximum, std::nullopt},
        {maximum, signed_minimum, maximum, static_cast<std::uint64_t>(signed_maximum)},
    };
    for (const auto& item : cases) {
        REQUIRE_EQ(flitzzip::checked_stream_seek_position(item.base, item.offset, item.extent), item.expected);
    }
    for (std::uint64_t extent = 0; extent <= 16U; ++extent) {
        for (std::uint64_t base = 0; base <= extent + 1U; ++base) {
            for (std::int64_t offset = -20; offset <= 20; ++offset) {
                const auto candidate = static_cast<std::int64_t>(base) + offset;
                const auto expected = base <= extent && candidate >= 0 && candidate <= static_cast<std::int64_t>(extent)
                                          ? std::optional<std::uint64_t>(static_cast<std::uint64_t>(candidate))
                                          : std::nullopt;
                REQUIRE_EQ(flitzzip::checked_stream_seek_position(base, offset, extent), expected);
            }
        }
    }
}

// Purpose: Distinguish UTF-16 metadata bounds from UTF-8 expansion bounds before any 7z file publication.
// Inputs: An independently framed valid scalar-width filename and oversized ASCII, two-, three- and four-byte names.
// Outputs: Exact empty-file extraction for valid scalars; specific size errors and no destination for all excessive
// names.
TEST_CASE(sevenzip_name_conversion_bounds_precede_publication) {
    const auto root = test_temp_dir("sevenzip-name-conversion-bounds");
    const auto archive = root / "input.7z";
    const std::u16string valid_name = u"\u00E9-\u07FF-\u0800-\uFFFD-\U00010000-\U0010FFFD.txt";
    write_7z_fixture(archive, make_empty_named_7z(valid_name));
    const auto stats = flitzzip::extract_7z(archive, root / "valid", false);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, 0U);
    REQUIRE_TRUE(std::filesystem::is_regular_file(root / "valid" / std::filesystem::path(valid_name)));
    REQUIRE_EQ(count_regular_files(root / "valid"), 1U);
    std::u16string supplementary;
    for (std::uint32_t index = 0; index <= flitzzip::kMaxArchivePathBytes / 4U; ++index) {
        supplementary += u"\U0001F9EA";
    }
    const std::pair<std::u16string, std::string_view> invalid[] = {
        {std::u16string(flitzzip::kMaxArchivePathBytes + 1U, u'a'), "7z filename exceeds FlitzZip resource limit"},
        {std::u16string(flitzzip::kMaxArchivePathBytes / 2U + 1U, u'\u00E9'),
         "7z filename exceeds FlitzZip path length limit"},
        {std::u16string(flitzzip::kMaxArchivePathBytes / 3U + 1U, u'\u754C'),
         "7z filename exceeds FlitzZip path length limit"},
        {supplementary, "7z filename exceeds FlitzZip path length limit"},
    };
    for (const auto& [name, diagnostic] : invalid) {
        write_7z_fixture(archive, make_empty_named_7z(name));
        bool rejected = false;
        try {
            (void)flitzzip::extract_7z(archive, root / "rejected", false);
        } catch (const flitzzip::ArchiveError& error) {
            if (std::string_view(error.what()).find(diagnostic) == std::string_view::npos) {
                throw std::runtime_error("7z name conversion expected " + std::string(diagnostic) + "; received " +
                                         error.what());
            }
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_TRUE(!std::filesystem::exists(root / "rejected"));
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify native `.7z` extraction reads a nested payload through the LZMA SDK decoder.
// Inputs: An embedded 7z archive with `nested/payload.txt`.
// Outputs: Throws if detection, registry state, extraction, or stats regress.
TEST_CASE(sevenzip_extraction_reads_nested_payload) {
    const auto root = test_temp_dir("sevenzip-basic");
    const auto archive = root / "sample.7z";
    write_7z_fixture(archive);

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::SevenZip);
    const auto info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::SevenZip);
    REQUIRE_TRUE(!info.can_create);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(info.bundled_native);
    REQUIRE_TRUE(!info.gpu_native);

    const auto output = root / "out";
    const auto stats = flitzzip::extract_7z(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(stats.output_bytes, static_cast<std::uint64_t>(std::string_view("sevenzip payload").size()));
    REQUIRE_TRUE(!stats.gpu_used);
    REQUIRE_EQ(read_text_file(output / "nested" / "payload.txt"), "sevenzip payload");
    flitzzip_test::export_compat_fixture(archive, output);
}

// Purpose: Preserve the modification times explicitly present in a 7z FilesInfo record.
// Inputs: An empty directory, a timed empty file and an empty file without a defined timestamp.
// Outputs: Checks exact FILETIME ticks for direct and staged restore, including overwrite on an existing directory.
TEST_CASE(sevenzip_restore_preserves_defined_modification_times) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("7z-modification-time")};
    constexpr auto unix_epoch = 11644473600ULL * 10'000'000;
    constexpr auto file_time = unix_epoch + 22722446461234567ULL;
    constexpr auto dir_time = unix_epoch - 11'234'567ULL;
    constexpr auto old_time = unix_epoch + 631152000ULL * 10'000'000;
    const std::array<std::u16string_view, 3> names{u"empty", u"timed.bin", u"absent.bin"};
    std::vector<unsigned char> name_field{0};
    for (const auto name : names) {
        for (const auto unit : name) {
            name_field.push_back(static_cast<unsigned char>(unit & 0xFFU));
            name_field.push_back(static_cast<unsigned char>(unit >> 8U));
        }
        name_field.insert(name_field.end(), {0, 0});
    }
    // FilesInfo has three empty streams. The second and third entries are regular empty files.
    std::vector<unsigned char> metadata{1, 5, 3, 14, 1, 0xE0, 15, 1, 0x60, 17, 0xFF};
    append_le64(metadata, name_field.size());
    metadata.insert(metadata.end(), name_field.begin(), name_field.end());
    // MTime contains a present-bit vector with dates for the first two entries only.
    metadata.insert(metadata.end(), {20, 19, 0, 0xC0, 0});
    append_le64(metadata, dir_time);
    append_le64(metadata, file_time);
    metadata.insert(metadata.end(), {0, 0});
    const auto archive = root.path / "times.7z";
    write_7z_fixture(archive, make_unencoded_7z(metadata));

    const auto get_time = [](const std::filesystem::path& path) {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        REQUIRE_TRUE(GetFileAttributesExW(flitzzip::windows_api_path(path).c_str(), GetFileExInfoStandard, &data));
        return static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32U |
               data.ftLastWriteTime.dwLowDateTime;
    };
    for (const bool staged : {false, true}) {
        const auto output = root.path / (staged ? "staged" : "direct");
        const auto empty = output / "empty";
        std::filesystem::create_directories(empty);
        {
            const auto path = flitzzip::windows_api_path(empty);
            const flitzzip::windows_detail::HandleOwner handle(
                CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
            REQUIRE_TRUE(handle.get() != INVALID_HANDLE_VALUE);
            const ULARGE_INTEGER encoded{.QuadPart = old_time};
            const FILETIME time{encoded.LowPart, encoded.HighPart};
            REQUIRE_TRUE(SetFileTime(handle.get(), nullptr, nullptr, &time) != 0);
        }
        for (const bool overwrite : {false, true}) {
            flitzzip::extract_with_publication_context(
                {.destination = output, .overwrite = overwrite, .validate_before_publish = staged},
                [&](const flitzzip::ExtractionDestination& target) {
                    const auto stats = flitzzip::extract_archive_as(
                        flitzzip::ArchiveFormat::SevenZip, archive, target.directory,
                        {.native = {.overwrite = target.overwrite}, .staging = target.staging});
                    REQUIRE_EQ(stats.entries, names.size());
                    REQUIRE_EQ(stats.output_bytes, 0U);
                });
            REQUIRE_EQ(std::filesystem::file_size(output / "timed.bin"), 0U);
            REQUIRE_EQ(std::filesystem::file_size(output / "absent.bin"), 0U);
            REQUIRE_EQ(get_time(output / "timed.bin"), file_time);
            REQUIRE_TRUE(get_time(output / "absent.bin") != file_time);
            REQUIRE_EQ(get_time(empty), overwrite ? dir_time : old_time);
        }
    }

    // The compatibility entry point hands directory times to the final merge.
    const auto stage = [&](flitzzip::DirectoryPublishTransaction& transaction, unsigned& finishing) {
        return flitzzip::extract_7z_staged(archive, transaction.staging_directory(), transaction,
                                           [&](const flitzzip::ProgressSnapshot& progress) {
                                               if (progress.note == "Finishing") {
                                                   ++finishing;
                                               }
                                           });
    };
    for (const bool existing : {false, true}) {
        for (const bool overwrite : {false, true}) {
            if (!existing && overwrite) {
                continue;
            }
            const auto output = root.path / (!existing ? "compat-new" : overwrite ? "compat-overwrite" : "compat-keep");
            const auto empty = output / "empty";
            if (existing) {
                std::filesystem::create_directories(empty);
                const auto path = flitzzip::windows_api_path(empty);
                const flitzzip::windows_detail::HandleOwner handle(CreateFileW(
                    path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
                REQUIRE_TRUE(handle.get() != INVALID_HANDLE_VALUE);
                const ULARGE_INTEGER encoded{.QuadPart = old_time};
                const FILETIME time{encoded.LowPart, encoded.HighPart};
                REQUIRE_TRUE(SetFileTime(handle.get(), nullptr, nullptr, &time) != 0);
            }
            flitzzip::DirectoryPublishTransaction transaction(output);
            const auto staging = transaction.staging_directory();
            unsigned finishing = 0;
            const auto stats = stage(transaction, finishing);
            REQUIRE_EQ(stats.entries, names.size());
            REQUIRE_EQ(stats.output_bytes, 0U);
            REQUIRE_EQ(finishing, 1U);
            REQUIRE_TRUE(std::filesystem::is_directory(staging / "empty"));
            REQUIRE_EQ(get_time(staging / "timed.bin"), file_time);
            REQUIRE_TRUE(!std::filesystem::exists(output / "timed.bin"));
            REQUIRE_TRUE(!std::filesystem::exists(output / "absent.bin"));
            if (existing) {
                REQUIRE_EQ(get_time(empty), old_time);
            } else {
                REQUIRE_TRUE(!std::filesystem::exists(empty));
            }
            transaction.publish(overwrite);
            REQUIRE_TRUE(!std::filesystem::exists(staging));
            REQUIRE_EQ(std::filesystem::file_size(output / "timed.bin"), 0U);
            REQUIRE_EQ(std::filesystem::file_size(output / "absent.bin"), 0U);
            REQUIRE_EQ(get_time(output / "timed.bin"), file_time);
            REQUIRE_TRUE(get_time(output / "absent.bin") != file_time);
            REQUIRE_EQ(get_time(empty), existing && !overwrite ? old_time : dir_time);
        }
    }

    // Cancellation at the old explicit finishing boundary must leave final archive members untouched.
    {
        const auto output = root.path / "compat-cancel";
        std::filesystem::path staging;
        unsigned finishing = 0;
        struct Interrupted {};
        bool cancelled = false;
        {
            flitzzip::DirectoryPublishTransaction transaction(output);
            staging = transaction.staging_directory();
            try {
                (void)flitzzip::extract_7z_staged(archive, staging, transaction,
                                                  [&](const flitzzip::ProgressSnapshot& progress) {
                                                      if (progress.note == "Finishing") {
                                                          ++finishing;
                                                          throw Interrupted{};
                                                      }
                                                  });
            } catch (const Interrupted&) {
                cancelled = true;
            }
            REQUIRE_TRUE(cancelled);
            REQUIRE_EQ(finishing, 1U);
            REQUIRE_TRUE(transaction.owns_staging_directory(staging));
            REQUIRE_TRUE(std::filesystem::is_directory(staging / "empty"));
            REQUIRE_TRUE(!std::filesystem::exists(output / "timed.bin"));
            REQUIRE_TRUE(!std::filesystem::exists(output / "absent.bin"));
            REQUIRE_TRUE(!std::filesystem::exists(output / "empty"));
        }
        REQUIRE_TRUE(!std::filesystem::exists(staging));
        REQUIRE_TRUE(!std::filesystem::exists(output / "timed.bin"));
        REQUIRE_TRUE(!std::filesystem::exists(output / "absent.bin"));
        REQUIRE_TRUE(!std::filesystem::exists(output / "empty"));
        REQUIRE_EQ(flitzzip::inspect_7z(archive).members.size(), names.size());
    }

    // A final file conflict must prevent the known preflight from starting the merge.
    {
        const auto output = root.path / "compat-conflict";
        std::filesystem::create_directory(output);
        const auto existing = output / "timed.bin";
        {
            std::ofstream sentinel(existing, std::ios::binary);
            sentinel.exceptions(std::ios::badbit | std::ios::failbit);
            sentinel << "previous bytes";
            sentinel.close();
        }
        const auto existing_time = get_time(existing);
        std::filesystem::path staging;
        {
            flitzzip::DirectoryPublishTransaction transaction(output);
            staging = transaction.staging_directory();
            unsigned finishing = 0;
            REQUIRE_EQ(stage(transaction, finishing).entries, names.size());
            REQUIRE_EQ(finishing, 1U);
            REQUIRE_EQ(read_text_file(existing), "previous bytes");
            bool refused = false;
            try {
                transaction.publish(false);
            } catch (const flitzzip::SecurityError& error) {
                refused = std::string_view(error.what()).find("refusing to overwrite existing file") !=
                          std::string_view::npos;
            }
            REQUIRE_TRUE(refused);
            REQUIRE_TRUE(transaction.owns_staging_directory(staging));
            REQUIRE_TRUE(!std::filesystem::exists(output / "empty"));
            REQUIRE_TRUE(!std::filesystem::exists(output / "absent.bin"));
        }
        REQUIRE_TRUE(!std::filesystem::exists(staging));
        REQUIRE_EQ(read_text_file(existing), "previous bytes");
        REQUIRE_EQ(get_time(existing), existing_time);
        REQUIRE_TRUE(!std::filesystem::exists(output / "empty"));
        REQUIRE_TRUE(!std::filesystem::exists(output / "absent.bin"));
    }
}

// Purpose: Read a Deflate-coded 7z archive from an independent writer.
// Inputs: Embedded libarchive fixture with one Deflate-compressed repeated-text file.
// Outputs: Inspection, verification and extraction agree on the filename and exact decoded bytes.
TEST_CASE(sevenzip_deflate_archive_lists_verifies_and_restores) {
    const auto root = test_temp_dir("sevenzip-deflate");
    const auto archive = root / "deflate.7z";
    write_7z_fixture(archive, kDeflateSevenZipFixture);
    std::string expected;
    for (int line = 0; line < 207; ++line) {
        expected += "Independent 7z Deflate payload.\n";
    }

    const auto inventory = flitzzip::inspect_7z(archive);
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members.front().path, std::string("payload.txt"));
    REQUIRE_EQ(inventory.members.front().size, expected.size());
    const auto verified = flitzzip::verify_7z(archive);
    REQUIRE_EQ(verified.output_bytes, expected.size());
    const auto destination = root / "out";
    const auto restored = flitzzip::extract_7z(archive, destination, false);
    REQUIRE_EQ(restored.output_bytes, expected.size());
    REQUIRE_EQ(read_text_file(destination / "payload.txt"), expected);
    flitzzip_test::export_compat_fixture(archive, destination);
}

TEST_CASE(sevenzip_private_publication_discards_decoded_folders_on_cancellation) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("sevenzip-private-publication")};
    const auto archive = root.path / "non-solid.7z";
    write_7z_fixture(archive, kNonSolidSevenZipFixture);
    const auto output = root.path / "restored";
    const auto original = output / "first.bin";
    const auto second = output / "second.bin";
    constexpr std::string_view expected_first = "independent first folder bytes";
    constexpr std::string_view expected_second = "second folder payload to restore";
    std::filesystem::create_directory(output);
    std::ofstream(original, std::ios::binary) << "previous bytes";
    const auto original_time = std::filesystem::last_write_time(original);

    const auto restore = [&](const std::filesystem::path& destination, bool staged,
                             const flitzzip::ProgressCallback& observer) {
        flitzzip::OperationStats stats;
        flitzzip::extract_with_publication_context(
            {.destination = destination, .overwrite = true, .validate_before_publish = staged},
            [&](const flitzzip::ExtractionDestination& target) {
                REQUIRE_EQ(target.staging != nullptr, staged);
                stats = flitzzip::extract_archive_as(
                    flitzzip::ArchiveFormat::SevenZip, archive, target.directory,
                    {.native = {.overwrite = target.overwrite}, .staging = target.staging}, observer);
            });
        return stats;
    };

    struct Interrupted {};
    bool cancelled = false;
    try {
        (void)restore(output, true, [&](const flitzzip::ProgressSnapshot& progress) {
            if (progress.completed_entries == 1 && progress.processed_bytes > expected_first.size()) {
                REQUIRE_EQ(progress.current_entry, "second.bin");
                REQUIRE_EQ(read_text_file(original), "previous bytes");
                REQUIRE_TRUE(!std::filesystem::exists(second));
                throw Interrupted{};
            }
        });
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(std::filesystem::last_write_time(original), original_time);
    REQUIRE_EQ(read_text_file(original), "previous bytes");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator()), 1);

    const auto staged = restore(output, true, {});
    REQUIRE_EQ(staged.entries, 2U);
    REQUIRE_EQ(staged.output_bytes, expected_first.size() + expected_second.size());
    REQUIRE_EQ(read_text_file(original), expected_first);
    REQUIRE_EQ(read_text_file(second), expected_second);

    const auto direct = root.path / "direct";
    REQUIRE_EQ(restore(direct, false, {}).output_bytes, staged.output_bytes);
    REQUIRE_EQ(read_text_file(direct / "first.bin"), expected_first);
    REQUIRE_EQ(read_text_file(direct / "second.bin"), expected_second);
}

TEST_CASE(sevenzip_private_publication_requires_its_active_stage) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("sevenzip-active-stage")};
    const auto archive = root.path / "non-solid.7z";
    write_7z_fixture(archive, kNonSolidSevenZipFixture);
    const auto destination = root.path / "restored";
    flitzzip::DirectoryPublishTransaction transaction(destination);
    const auto staging = transaction.staging_directory();
    const auto require_refusal = [&](const std::filesystem::path& output) {
        bool refused = false;
        try {
            (void)flitzzip::extract_7z_staged(archive, output, transaction);
        } catch (const flitzzip::ArchiveError&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
    };

    require_refusal(destination);
    REQUIRE_TRUE(!std::filesystem::exists(destination / "first.bin"));
    REQUIRE_EQ(flitzzip::extract_7z_staged(archive, staging, transaction).entries, 2U);
    transaction.publish(false);
    require_refusal(staging);
    REQUIRE_TRUE(!std::filesystem::exists(staging));
    REQUIRE_EQ(read_text_file(destination / "second.bin"), "second folder payload to restore");
}

// Interrupt metadata reads through the SDK callback and require the original exception and immediate reuse.
TEST_CASE(sevenzip_inspection_cancels_and_releases_source) {
    const auto root = test_temp_dir("sevenzip-inspection-cancel");
    const auto archive = root / "sample.7z";
    write_7z_fixture(archive);

    struct Interrupted {};
    unsigned checkpoints = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::inspect_7z(archive, [&] {
            if (++checkpoints == 2U) {
                throw Interrupted{};
            }
        });
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(checkpoints, 2U);

    const auto moved = root / "retry.7z";
    std::filesystem::rename(archive, moved);
    const auto inventory = flitzzip::inspect_7z(moved);
    REQUIRE_EQ(inventory.archive_bytes, std::filesystem::file_size(moved));
    REQUIRE_EQ(inventory.declared_output_bytes, std::string_view("sevenzip payload").size());
    REQUIRE_EQ(inventory.checked_member_payloads, 0U);
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members[0].path, "nested/payload.txt");
    REQUIRE_TRUE(!inventory.members[0].directory);
    REQUIRE_EQ(inventory.members[0].size, inventory.declared_output_bytes);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 1);
    std::filesystem::remove_all(root);
}

// A stateful checkpoint remains owned by the caller across separate native open phases.
TEST_CASE(sevenzip_inspection_preserves_original_checkpoint_state) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("sevenzip-inspection-state")};
    const auto archive = root.path / "sample.7z";
    write_7z_fixture(archive);
    struct Observer {
        unsigned calls = 0;
        void operator()() {
            ++calls;
        }
    };
    const flitzzip::ProgressCheckpoint checkpoint = Observer{};
    const auto first = flitzzip::inspect_7z(archive, checkpoint);
    const auto first_calls = checkpoint.target<Observer>()->calls;
    REQUIRE_TRUE(first_calls > 2U);
    REQUIRE_EQ(first.members.size(), 1U);
    REQUIRE_EQ(first.members[0].path, "nested/payload.txt");
    REQUIRE_EQ(first.members[0].size, std::string_view("sevenzip payload").size());
    const auto second = flitzzip::inspect_7z(archive, checkpoint);
    REQUIRE_EQ(checkpoint.target<Observer>()->calls, first_calls * 2U);
    REQUIRE_EQ(second.archive_bytes, first.archive_bytes);
    REQUIRE_EQ(second.declared_output_bytes, first.declared_output_bytes);
    REQUIRE_EQ(second.members.size(), first.members.size());
    REQUIRE_EQ(second.members[0].path, first.members[0].path);
    REQUIRE_EQ(second.members[0].size, first.members[0].size);
}

// Interrupt an SDK input callback with a stateful observer, then verify every byte on immediate reuse.
TEST_CASE(sevenzip_verify_cancels_during_decode_and_reports_completion) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("sevenzip-verify-cancel")};
    const auto expected = flitzzip_test::stream_cancellation_payload(512U * 1024U + 17U);
    const auto archive = make_7z_cancellation_archive(root.path, expected);
    struct Interrupted {};
    struct Observer {
        unsigned reading_member = 0;
        void operator()(const flitzzip::ProgressSnapshot& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
            REQUIRE_EQ(snapshot.processed_bytes, 0U);
            REQUIRE_EQ(snapshot.completed_entries, 0U);
            if (snapshot.current_entry == "payload.bin" && ++reading_member == 3U) {
                throw Interrupted{};
            }
        }
    };
    const flitzzip::ProgressCallback observer = Observer{};
    bool cancelled = false;
    try {
        (void)flitzzip::verify_7z(archive, observer);
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(observer.target<Observer>()->reading_member, 3U);

    const auto retry = root.path / "retry.7z";
    std::filesystem::rename(archive, retry);
    flitzzip::ProgressSnapshot completed;
    const auto stats = flitzzip::verify_7z(retry, [&](const auto& snapshot) { completed = snapshot; });
    REQUIRE_EQ(stats.input_bytes, std::filesystem::file_size(retry));
    REQUIRE_EQ(stats.output_bytes, expected.size());
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_TRUE(!stats.gpu_used);
    REQUIRE_EQ(completed.operation, flitzzip::OperationKind::Verify);
    REQUIRE_EQ(completed.processed_bytes, stats.output_bytes);
    REQUIRE_EQ(completed.completed_entries, stats.entries);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root.path), std::filesystem::directory_iterator{}), 1);
}

// Hold the source's native write exclusion during readback and release it after every outcome.
TEST_CASE(sevenzip_verify_pins_source_through_callbacks) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("sevenzip-verify-source")};
    const auto archive = root.path / "sample.7z";
    write_7z_fixture(archive);
    flitzzip_test::require_archive_verification_source_session(
        archive, std::string_view("sevenzip payload").size(),
        [&](const flitzzip::ProgressCallback& checkpoint) { return flitzzip::verify_7z(archive, checkpoint); });
}

// Two differently populated equal-sized Copy archives exercise independent held
// source cursors through reentry, chunked reads, cancellation and fresh reuse.
TEST_CASE(sevenzip_held_source_reentrant_reads_and_retry) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("sevenzip-held-source-reentry")};
    const auto outer_dir = root.path / "outer";
    const auto inner_dir = root.path / "inner";
    std::filesystem::create_directories(outer_dir);
    std::filesystem::create_directories(inner_dir);
    const auto outer_bytes = flitzzip_test::stream_cancellation_payload(512U * 1024U + 17U);
    auto inner_bytes = outer_bytes;
    inner_bytes[0] = static_cast<char>(static_cast<unsigned char>(inner_bytes[0]) ^ 1U);
    const auto outer = make_7z_cancellation_archive(outer_dir, outer_bytes);
    const auto inner = make_7z_cancellation_archive(inner_dir, inner_bytes);
    REQUIRE_EQ(std::filesystem::file_size(outer), std::filesystem::file_size(inner));
    const auto outer_before = read_text_file(outer);
    const auto inner_before = read_text_file(inner);
    REQUIRE_TRUE(outer_before != inner_before);

    struct Interrupted {};
    bool nested = false;
    bool stopped = false;
    unsigned outer_member_checks = 0;
    try {
        (void)flitzzip::verify_7z(outer, [&](const auto& snapshot) {
            if (snapshot.current_entry == "payload.bin" && ++outer_member_checks == 3U) {
                nested = true;
                REQUIRE_EQ(flitzzip::inspect_7z(inner).declared_output_bytes, inner_bytes.size());
                REQUIRE_EQ(flitzzip::verify_7z(inner).output_bytes, inner_bytes.size());
                throw Interrupted{};
            }
        });
    } catch (const Interrupted&) {
        stopped = true;
    }
    REQUIRE_TRUE(nested && stopped);
    REQUIRE_EQ(outer_member_checks, 3U);
    REQUIRE_EQ(read_text_file(outer), outer_before);
    REQUIRE_EQ(read_text_file(inner), inner_before);

    // Rename only test-owned files after the cancelled operation. Immediate
    // reuse proves that the interrupted owner holds no source handle afterward.
    const auto retry = outer_dir / "retry.7z";
    std::filesystem::rename(outer, retry);
    bool nested_during_success = false;
    unsigned retry_member_checks = 0;
    const auto verified = flitzzip::verify_7z(retry, [&](const auto& snapshot) {
        if (snapshot.current_entry == "payload.bin" && ++retry_member_checks == 3U) {
            nested_during_success = true;
            REQUIRE_EQ(flitzzip::verify_7z(inner).output_bytes, inner_bytes.size());
        }
    });
    REQUIRE_TRUE(nested_during_success);
    REQUIRE_EQ(verified.input_bytes, outer_before.size());
    REQUIRE_EQ(verified.output_bytes, outer_bytes.size());
    const auto outer_out = root.path / "outer-out";
    const auto inner_out = root.path / "inner-out";
    REQUIRE_EQ(flitzzip::extract_7z(retry, outer_out, false).output_bytes, outer_bytes.size());
    REQUIRE_EQ(flitzzip::extract_7z(inner, inner_out, false).output_bytes, inner_bytes.size());
    REQUIRE_EQ(read_text_file(outer_out / "payload.bin"), outer_bytes);
    REQUIRE_EQ(read_text_file(inner_out / "payload.bin"), inner_bytes);
    REQUIRE_EQ(read_text_file(retry), outer_before);
    REQUIRE_EQ(read_text_file(inner), inner_before);
}

// Purpose: Preserve UTF-16 archive names through extraction and explicit replacement.
// Inputs: An independently generated LZMA2 fixture with accented, CJK, and supplementary names.
// Outputs: Checks exact names and payloads, empty entries, and overwrite behavior.
TEST_CASE(sevenzip_unicode_names_extract_and_overwrite) {
    const auto root = test_temp_dir("sevenzip-unicode") / L"\u65e5\u672c";
    std::filesystem::create_directories(root);
    const auto archive = root / L"archive-\u03a9.7z";
    const auto output = root / L"output-\u00e9";
    const auto relative = std::filesystem::path(L"caf\u00e9") / L"\u65e5\u672c-\U0001f680.txt";
    write_7z_fixture(archive, flitzzip_test::kUnicodeSevenZipFixture);
    const auto stats = flitzzip::extract_7z(archive, output, false);
    REQUIRE_EQ(stats.entries, 4U);
    REQUIRE_EQ(stats.output_bytes, std::string_view("sevenzip unicode payload\n").size());
    REQUIRE_EQ(read_text_file(output / relative), "sevenzip unicode payload\n");
    REQUIRE_TRUE(std::filesystem::is_directory(output / L"empty-\u03a9"));
    REQUIRE_EQ(std::filesystem::file_size(output / L"empty-\u00e9.txt"), 0U);
    REQUIRE_EQ(count_regular_files(output), 2U);
    std::ofstream(output / relative, std::ios::binary | std::ios::trunc) << "old";
    bool refused = false;
    try {
        (void)flitzzip::extract_7z(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        refused = true;
    }
    REQUIRE_TRUE(refused);
    REQUIRE_EQ(read_text_file(output / relative), "old");
    (void)flitzzip::extract_7z(archive, output, true);
    REQUIRE_EQ(read_text_file(output / relative), "sevenzip unicode payload\n");
    flitzzip_test::export_compat_fixture(archive, output);
    std::filesystem::remove_all(root);
}

// Purpose: Verify 7z extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A 7z member path and a preexisting destination file of the same name.
// Outputs: Throws `SecurityError` and preserves the existing file.
TEST_CASE(sevenzip_extraction_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("sevenzip-overwrite");
    const auto archive = root / "sample.7z";
    write_7z_fixture(archive);
    const auto output = root / "out";
    std::filesystem::create_directories(output / "nested");
    std::ofstream(output / "nested" / "payload.txt") << "old";

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_7z(archive, output, false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "nested" / "payload.txt"), "old");
}

// Purpose: Reject every strict 7z prefix without modifying an existing destination or retaining source handles.
// Inputs: All truncation points of an independent nested archive, then the complete archive for recovery.
// Outputs: Every prefix rejects without staging debris; complete input still restores exact bytes beside the sentinel.
TEST_CASE(sevenzip_extraction_rejects_truncated_archive_before_output) {
    const auto root = test_temp_dir("sevenzip-truncated");
    const auto archive = root / "truncated.7z";
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    const auto sentinel = output / "existing.txt";
    {
        std::ofstream file(sentinel);
        file.exceptions(std::ios::badbit | std::ios::failbit);
        file << "retain";
        file.close();
    }
    for (std::size_t cut = 0; cut < kNestedSevenZipFixture.size(); ++cut) {
        write_7z_fixture(archive, std::span<const unsigned char>(kNestedSevenZipFixture.data(), cut));
        REQUIRE_EQ(std::filesystem::file_size(archive), cut);
        bool rejected = false;
        try {
            (void)flitzzip::extract_7z(archive, output, false);
        } catch (const flitzzip::Error&) {
            rejected = true;
        }
        if (!rejected) {
            throw std::runtime_error("7z strict prefix accepted at byte " + std::to_string(cut));
        }
        REQUIRE_EQ(count_regular_files(output), 1U);
        REQUIRE_EQ(std::distance(std::filesystem::recursive_directory_iterator(output),
                                 std::filesystem::recursive_directory_iterator()),
                   1);
        REQUIRE_EQ(read_text_file(sentinel), "retain");
        REQUIRE_EQ(read_text_file(archive),
                   std::string(reinterpret_cast<const char*>(kNestedSevenZipFixture.data()), cut));
    }
    write_7z_fixture(archive);
    const auto stats = flitzzip::extract_7z(archive, output, false);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(read_text_file(output / "nested" / "payload.txt"), "sevenzip payload");
    REQUIRE_EQ(read_text_file(sentinel), "retain");
    REQUIRE_EQ(count_regular_files(output), 2U);
    std::filesystem::remove_all(root);
}

// Purpose: Require both 7z readback and extraction to reject corrupt member bytes.
// Inputs: A valid 7z fixture with one payload byte flipped.
// Outputs: Throws `ArchiveError` and creates no extracted files.
TEST_CASE(sevenzip_extraction_rejects_corrupt_payload_crc_before_output) {
    const auto root = test_temp_dir("sevenzip-corrupt-payload");
    const auto archive = root / "corrupt.7z";
    auto bytes = std::vector<unsigned char>(kNestedSevenZipFixture.begin(), kNestedSevenZipFixture.end());
    bytes[35] ^= 0x01U;
    write_7z_fixture(archive, bytes);
    const auto inventory = flitzzip::inspect_7z(archive);
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members[0].path, "nested/payload.txt");
    REQUIRE_EQ(inventory.checked_member_payloads, 0U);

    bool readback_rejected = false;
    try {
        (void)flitzzip::verify_7z(archive);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("CRC") != std::string_view::npos);
        readback_rejected = true;
    }
    REQUIRE_TRUE(readback_rejected);
    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_7z(archive, root / "out", false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify hardened 7z FilesInfo singleton and bounded-slice parsing rejects malformed metadata.
// Inputs: Checksum-correct headers with zero-sized/duplicate Name, duplicate WinAttrib, and duplicate MTime records.
// Outputs: Every archive throws a normal error and publishes no output.
TEST_CASE(sevenzip_extraction_rejects_malformed_filesinfo_singletons) {
    const std::vector<std::vector<unsigned char>> next_headers{
        {0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x11, 0x00, 0x00, 0x00},
        {0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x11, 0x05, 0x00, 0x61, 0x00,
         0x00, 0x00, 0x11, 0x05, 0x00, 0x62, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x15, 0x06, 0x01, 0x00, 0x20, 0x00,
         0x00, 0x00, 0x15, 0x06, 0x01, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x14, 0x0A, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x14, 0x0A, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    };

    for (std::size_t index = 0; index < next_headers.size(); ++index) {
        const auto root = test_temp_dir("sevenzip-filesinfo-singleton-" + std::to_string(index));
        const auto archive = root / "malformed.7z";
        const auto bytes = make_unencoded_7z(next_headers[index]);
        write_7z_fixture(archive, bytes);

        bool rejected = false;
        try {
            static_cast<void>(flitzzip::extract_7z(archive, root / "out", false));
        } catch (const flitzzip::Error&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
    }
}

// Purpose: Verify a 7z archive with no Name property receives a defined empty SDK name instead of a null dereference.
// Inputs: One empty-stream entry with no FilesInfo Name record.
// Outputs: FlitzZip rejects the empty path through normal path validation and creates no output.
TEST_CASE(sevenzip_extraction_rejects_missing_name_property_without_crash) {
    constexpr std::array<unsigned char, 8> next_header{0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x00, 0x00};
    const auto root = test_temp_dir("sevenzip-missing-name");
    const auto archive = root / "missing-name.7z";
    const auto bytes = make_unencoded_7z(next_header);
    write_7z_fixture(archive, bytes);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_7z(archive, root / "out", false));
    } catch (const flitzzip::Error&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Reject ill-formed UTF-16 names returned by the bundled SDK before path conversion or publication.
// Inputs: Checksum-correct empty-file headers containing an unpaired high or low surrogate followed by a terminator.
// Outputs: Requires the specific Unicode security error and an untouched destination for both malformed sequences.
TEST_CASE(sevenzip_invalid_utf16_surrogates_fail_before_publication) {
    const std::array<std::pair<std::vector<unsigned char>, std::string_view>, 2> cases{
        std::pair{std::vector<unsigned char>{0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x11, 0x07, 0x00, 0x00, 0xD8, 'a',
                                             0x00, 0x00, 0x00, 0x00, 0x00},
                  "invalid UTF-16 surrogate pair"},
        std::pair{std::vector<unsigned char>{0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x11, 0x05, 0x00, 0x00, 0xDC, 0x00,
                                             0x00, 0x00, 0x00},
                  "unpaired UTF-16 low surrogate"},
    };
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const auto root = test_temp_dir("sevenzip-invalid-surrogate-" + std::to_string(index));
        const auto archive = root / "invalid.7z";
        write_7z_fixture(archive, make_unencoded_7z(cases[index].first));
        bool rejected = false;
        try {
            (void)flitzzip::extract_7z(archive, root / "out", false);
        } catch (const flitzzip::SecurityError& error) {
            rejected = std::string_view(error.what()).find(cases[index].second) != std::string_view::npos;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(count_regular_files(root / "out"), 0U);
        std::filesystem::remove_all(root);
    }
}

// Purpose: Refuse Windows reparse/device bits and POSIX special-file types from checksum-correct 7z metadata.
// Inputs: One named empty file with an independently encoded WinAttrib property for each unsupported class.
// Outputs: Requires SecurityError before the destination receives any filesystem object.
TEST_CASE(sevenzip_special_file_attributes_fail_before_publication) {
    const std::array<std::pair<std::uint32_t, std::string_view>, 3> cases{
        std::pair{0x00000040U, "unsupported Windows special-file attributes"},
        std::pair{0x00000400U, "unsupported Windows special-file attributes"},
        std::pair{0xA0000000U, "unsupported POSIX special-file attributes"},
    };
    for (std::size_t index = 0; index < cases.size(); ++index) {
        std::vector<unsigned char> header{0x01, 0x05, 0x01, 0x0E, 0x01, 0x80, 0x11, 0x05, 0x00,
                                          'x',  0x00, 0x00, 0x00, 0x15, 0x06, 0x01, 0x00};
        append_le32(header, cases[index].first);
        header.insert(header.end(), {0x00, 0x00});
        const auto root = test_temp_dir("sevenzip-special-attribute-" + std::to_string(index));
        const auto archive = root / "special.7z";
        write_7z_fixture(archive, make_unencoded_7z(header));
        bool rejected = false;
        try {
            (void)flitzzip::extract_7z(archive, root / "out", false);
        } catch (const flitzzip::SecurityError& error) {
            rejected = std::string_view(error.what()).find(cases[index].second) != std::string_view::npos;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(count_regular_files(root / "out"), 0U);

        // Explicit compatibility staging refuses the same reparse metadata before materialization.
        if (cases[index].first == 0x00000400U) {
            const auto output = root / "staged-out";
            std::filesystem::path staging;
            {
                flitzzip::DirectoryPublishTransaction transaction(output);
                staging = transaction.staging_directory();
                bool staged_rejected = false;
                try {
                    (void)flitzzip::extract_7z_staged(archive, staging, transaction);
                } catch (const flitzzip::SecurityError& error) {
                    staged_rejected =
                        std::string_view(error.what()).find(cases[index].second) != std::string_view::npos;
                }
                REQUIRE_TRUE(staged_rejected);
                REQUIRE_TRUE(transaction.owns_staging_directory(staging));
                REQUIRE_TRUE(!std::filesystem::exists(staging / "x"));
                REQUIRE_TRUE(!std::filesystem::exists(output / "x"));
            }
            REQUIRE_TRUE(!std::filesystem::exists(staging));
            REQUIRE_TRUE(!std::filesystem::exists(output / "x"));
        }
        std::filesystem::remove_all(root);
    }
}

// Purpose: Exercise bounded folder scanning through complete checksum-correct production archives.
// Inputs: A valid empty Copy folder and invalid coder counts, descriptors, properties and binding graphs.
// Outputs: The valid control extracts exactly one empty file; every invalid graph fails before output.
TEST_CASE(sevenzip_folder_scanner_preserves_descriptor_and_binding_bounds) {
    const std::vector<std::vector<unsigned char>> descriptors{
        {1, 1, 0},                            // Valid single Copy coder.
        {0},                                  // Missing coder.
        {65},                                 // Coder-count limit.
        {1, 0xC1, 0},                         // Reserved descriptor flags.
        {1, 9, 0},                            // Method identifier larger than eight bytes.
        {1, 0x11, 0, 65, 1},                  // Input-stream limit.
        {1, 0x11, 0, 1, 2},                   // Multiple coder outputs.
        {1, 0x21, 0, 127},                    // Property extent beyond the remaining header.
        {2, 1, 0, 1, 0, 2, 0},                // Bond input outside the graph.
        {2, 1, 0, 1, 0, 0, 2},                // Bond output outside the graph.
        {3, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1},    // Duplicate bound input.
        {3, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0},    // Duplicate bound output.
        {2, 0x11, 0, 0, 1, 0x11, 0, 0, 1},    // Fewer inputs than bonds.
        {2, 0x11, 0, 32, 1, 0x11, 0, 33, 1},  // Aggregate input-stream limit.
        {1, 0x11, 0, 2, 1, 0, 0},             // Duplicate packed-stream index.
    };
    for (std::size_t index = 0; index < descriptors.size(); ++index) {
        // Header/MainStreamsInfo/PackInfo: one zero-byte packed stream; one inline folder.
        std::vector<unsigned char> header{1, 4, 6, 0, 1, 9, 0, 0, 7, 11, 1, 0};
        header.insert(header.end(), descriptors[index].begin(), descriptors[index].end());
        header.push_back(12);  // CodersUnpackSize.
        header.insert(header.end(), descriptors[index][0], 0);
        // End unpack/main streams, then one named file and the header terminator.
        const std::array<unsigned char, 13> files{0, 0, 5, 1, 17, 5, 0, 'x', 0, 0, 0, 0, 0};
        header.insert(header.end(), files.begin(), files.end());
        const auto root = test_temp_dir("sevenzip-folder-graph-" + std::to_string(index));
        const auto archive = root / "folder.7z";
        write_7z_fixture(archive, make_unencoded_7z(header));
        if (index == 0) {
            static_cast<void>(flitzzip::extract_7z(archive, root / "out", false));
            REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(1));
            REQUIRE_EQ(std::filesystem::file_size(root / "out" / "x"), static_cast<std::uintmax_t>(0));
        } else {
            bool rejected = false;
            try {
                static_cast<void>(flitzzip::extract_7z(archive, root / "out", false));
            } catch (const flitzzip::ArchiveError&) {
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
            REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
        }
    }
}

// Purpose: Exercise file-map bitmap rollover and inline properties through the production decoder.
// Inputs: Nine named empty entries with alternating file/directory flags and defined Windows attributes.
// Outputs: Extracts all entries with correct types across the eighth-entry boundary and zero file bytes.
TEST_CASE(sevenzip_header_maps_empty_entries_across_bitmap_boundary) {
    std::vector<unsigned char> header{1, 5, 9, 14, 2, 0xFF, 0x80, 15, 2, 0xAA, 0x80, 17, 37, 0};
    for (unsigned char name = 'a'; name <= 'i'; ++name) {
        header.insert(header.end(), {name, 0, 0, 0});
    }
    header.insert(header.end(), {21, 38, 1, 0});
    for (unsigned int index = 0; index < 9; ++index) {
        append_le32(header, index % 2 == 0 ? 0x20U : 0x10U);
    }
    header.insert(header.end(), {0, 0});
    const auto root = test_temp_dir("sevenzip-header-bitmap-boundary");
    const auto archive = root / "empty-entries.7z";
    write_7z_fixture(archive, make_unencoded_7z(header));
    static_cast<void>(flitzzip::extract_7z(archive, root / "out", false));
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(5));
    for (unsigned int index = 0; index < 9; ++index) {
        const auto path = root / "out" / std::string(1, static_cast<char>('a' + index));
        if (index % 2 == 0) {
            REQUIRE_TRUE(std::filesystem::is_regular_file(path));
            REQUIRE_EQ(std::filesystem::file_size(path), static_cast<std::uintmax_t>(0));
        } else {
            REQUIRE_TRUE(std::filesystem::is_directory(path));
        }
    }
}

#include "test_compat_fixture.hpp"
#include "test_util.hpp"
#include "test_text_transfer_progress.hpp"

#include "base64/base64_adapter.hpp"
#include "core/archive_format.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"

#include <array>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// Purpose: Write exact binary bytes to disk for Base64 tests.
// Inputs: `path` is the output file and `bytes` is the exact payload.
// Outputs: Creates or replaces the file.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// Purpose: Write exact text bytes to disk for handcrafted Base64 fixtures.
// Inputs: `path` is the output file and `text` is the payload.
// Outputs: Creates or replaces the file.
void write_text_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

// Purpose: Read a full file as unsigned binary bytes for equality checks.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete file payload.
std::vector<unsigned char> read_binary_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::vector<unsigned char>(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Count regular files below a directory for cleanup assertions.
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

}  // namespace

// Purpose: Verify native Base64 compatibility roundtrip for a binary regular file.
// Inputs: A temporary source file encoded through the in-process Base64 adapter.
// Outputs: Throws if extraction fails, format detection is wrong, or restored bytes differ.
TEST_CASE(base64_compat_roundtrip) {
    const auto root = test_temp_dir("base64-compat");
    const auto input = root / "payload.bin";
    std::vector<unsigned char> payload(777);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<unsigned char>((i * 19U + 5U) & 0xFFU);
    }
    write_binary_file(input, payload);

    const auto archive = root / "payload.b64";
    const auto compress_stats = flitzzip::compress_base64_file(input, archive);
    REQUIRE_TRUE(compress_stats.output_bytes > payload.size());
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Base64);

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_base64_file(archive, output, false);
    REQUIRE_EQ(extract_stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(read_binary_file(output / "payload.bin"), payload);
    flitzzip_test::export_compat_fixture(archive, output);
    std::filesystem::remove_all(root);
}

// Purpose: Verify raw `.b64` payloads without a wrapper derive a safe output filename.
// Inputs: A raw RFC-style Base64 payload with line whitespace.
// Outputs: Throws if raw extraction fails or produces the wrong derived file.
TEST_CASE(base64_extracts_raw_payload_by_extension) {
    const auto root = test_temp_dir("base64-raw");
    const auto archive = root / "hello.txt.b64";
    write_text_file(archive, "U3VwZXJa\naXAgcmF3\nIGI2NA==\n");

    const auto output = root / "out";
    const auto stats = flitzzip::extract_base64_file(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(read_binary_file(output / "hello.txt"), std::vector<unsigned char>({
                                                           'S',
                                                           'u',
                                                           'p',
                                                           'e',
                                                           'r',
                                                           'Z',
                                                           'i',
                                                           'p',
                                                           ' ',
                                                           'r',
                                                           'a',
                                                           'w',
                                                           ' ',
                                                           'b',
                                                           '6',
                                                           '4',
                                                       }));
    std::filesystem::remove_all(root);
}

// Purpose: Preserve native Unicode filenames for raw payloads without interpreting them as legacy wire metadata.
// Inputs: Independent Base64 bytes for three known binary octets and ASCII, accented and supplementary filenames.
// Outputs: Exact native names/bytes, overwrite refusal without mutation, successful reuse and no staging debris.
TEST_CASE(base64_raw_native_unicode_filenames_preserve_bytes_and_overwrite_policy) {
    const auto root = test_temp_dir("base64-raw-native-unicode");
    const std::array names{std::filesystem::path(u8"plain.b64"), std::filesystem::path(u8"caf\u00e9.b64"),
                           std::filesystem::path(u8"\u65e5\u672c-\U0001F4C1.b64")};
    const std::vector<unsigned char> expected{0x00, 0xff, 0x80};
    unsigned ordinal = 0;
    for (const auto& name : names) {
        const auto archive = root / name;
        write_text_file(archive, "AP+A\n");
        const auto destination = root / ("out-" + std::to_string(ordinal++));
        const auto target = destination / name.stem();
        const auto first = flitzzip::extract_base64_file(archive, destination, false);
        REQUIRE_EQ(first.entries, 1U);
        REQUIRE_EQ(first.output_bytes, expected.size());
        REQUIRE_EQ(read_binary_file(target), expected);
        bool rejected = false;
        try {
            (void)flitzzip::extract_base64_file(archive, destination, false);
        } catch (const flitzzip::SecurityError& error) {
            REQUIRE_TRUE(std::string_view(error.what()).find(flitzzip::path_diagnostic_utf8(target.filename())) !=
                         std::string_view::npos);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(read_binary_file(target), expected);
        const auto replaced = flitzzip::extract_base64_file(archive, destination, true);
        REQUIRE_EQ(replaced.output_bytes, expected.size());
        REQUIRE_EQ(read_binary_file(target), expected);
        REQUIRE_EQ(static_cast<std::size_t>(std::distance(std::filesystem::directory_iterator(destination),
                                                          std::filesystem::directory_iterator{})),
                   1U);
    }
}

// Purpose: Verify Base64 extraction rejects hostile embedded output paths before publishing.
// Inputs: A handcrafted wrapped Base64 fixture whose begin line attempts traversal.
// Outputs: Throws if extraction succeeds or writes outside the destination.
TEST_CASE(base64_extract_rejects_unsafe_header_path) {
    const auto root = test_temp_dir("base64-unsafe-path");
    const auto archive = root / "unsafe.b64";
    write_text_file(archive, "begin-base64 644 ..\\escape.txt\nU2FmZQ==\n====\n");

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_base64_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify malformed Base64 payloads do not publish partial outputs.
// Inputs: A wrapped stream with valid safe header and invalid payload after padding.
// Outputs: Throws if extraction succeeds or leaves the final output file behind.
TEST_CASE(base64_extract_rejects_malformed_payload_without_output) {
    const auto root = test_temp_dir("base64-malformed-payload");
    const auto archive = root / "bad.b64";
    write_text_file(archive, "begin-base64 644 payload.txt\nU2FmZQ==QQ==\n====\n");

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_base64_file(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(output / "payload.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify Base64 extraction refuses to overwrite existing files by default.
// Inputs: A valid Base64 archive extracted over an existing destination file.
// Outputs: Throws if overwrite refusal is not enforced.
TEST_CASE(base64_extract_rejects_overwrite_by_default) {
    const auto root = test_temp_dir("base64-overwrite");
    const auto input = root / "sample.txt";
    write_text_file(input, "new payload");
    const auto archive = root / "sample.b64";
    (void)flitzzip::compress_base64_file(input, archive);

    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_text_file(output / "sample.txt", "old payload");

    bool rejected = false;
    try {
        (void)flitzzip::extract_base64_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_binary_file(output / "sample.txt"), std::vector<unsigned char>({
                                                            'o',
                                                            'l',
                                                            'd',
                                                            ' ',
                                                            'p',
                                                            'a',
                                                            'y',
                                                            'l',
                                                            'o',
                                                            'a',
                                                            'd',
                                                        }));
    std::filesystem::remove_all(root);
}

namespace {
void require_base64_transfer_progress(bool wrapped, flitzzip_test::TextTransferCheck check) {
    flitzzip_test::require_text_transfer_progress(
        "base64-transfer-progress", "b64",
        [wrapped](std::string_view payload, std::string_view newline) {
            const auto prefix =
                wrapped ? std::string("begin-base64 644 payload.bin") + std::string(newline) : std::string{};
            const auto suffix = wrapped ? std::string("====") + std::string(newline) : std::string{};
            return flitzzip_test::make_literal_transfer_text(payload, newline, prefix, "QUJD", suffix);
        },
        flitzzip::extract_base64_file, check);
}
}  // namespace

TEST_CASE(base64_raw_transfer_readback) {
    require_base64_transfer_progress(false, flitzzip_test::TextTransferCheck::Readback);
}

TEST_CASE(base64_wrapped_transfer_readback) {
    require_base64_transfer_progress(true, flitzzip_test::TextTransferCheck::Readback);
}

TEST_CASE(base64_raw_transfer_payload_cancellation) {
    require_base64_transfer_progress(false, flitzzip_test::TextTransferCheck::PayloadCancellation);
}

TEST_CASE(base64_wrapped_transfer_payload_cancellation) {
    require_base64_transfer_progress(true, flitzzip_test::TextTransferCheck::PayloadCancellation);
}

TEST_CASE(base64_raw_transfer_trailing_cancellation) {
    require_base64_transfer_progress(false, flitzzip_test::TextTransferCheck::TrailingCancellation);
}

TEST_CASE(base64_wrapped_transfer_trailing_cancellation) {
    require_base64_transfer_progress(true, flitzzip_test::TextTransferCheck::TrailingCancellation);
}

TEST_CASE(base64_raw_transfer_final_counters) {
    require_base64_transfer_progress(false, flitzzip_test::TextTransferCheck::FinalCounters);
}

TEST_CASE(base64_wrapped_transfer_final_counters) {
    require_base64_transfer_progress(true, flitzzip_test::TextTransferCheck::FinalCounters);
}

TEST_CASE(base64_raw_transfer_before_publication) {
    require_base64_transfer_progress(false, flitzzip_test::TextTransferCheck::BeforePublication);
}

TEST_CASE(base64_wrapped_transfer_before_publication) {
    require_base64_transfer_progress(true, flitzzip_test::TextTransferCheck::BeforePublication);
}

TEST_CASE(base64_raw_transfer_bounded_callbacks) {
    require_base64_transfer_progress(false, flitzzip_test::TextTransferCheck::BoundedCallbacks);
}

TEST_CASE(base64_wrapped_transfer_bounded_callbacks) {
    require_base64_transfer_progress(true, flitzzip_test::TextTransferCheck::BoundedCallbacks);
}

// Purpose: Reject an unsafe selected metadata alias before creating an absent destination.
// Inputs: A complete invented fixture with a leading-space reserved alias, an existing sentinel,
// and a positive complete fixture with a legitimate significant leading space.
TEST_CASE(base64_metadata_alias_refusal_preserves_absent_destination) {
    const auto root = test_temp_dir("base64-metadata-alias-admission");
    const auto archive = root / "input.b64";
    const auto missing = root / "absent" / "out";
    const auto existing = root / "existing";
    const std::vector<unsigned char> original{'o', 'l', 'd'};
    const std::vector<unsigned char> payload{'A', 'B', 'C'};
    std::filesystem::create_directories(existing);
    write_binary_file(existing / "sentinel.txt", original);
    write_text_file(archive, "begin-base64 644  CON.txt\nQUJD\n====\n");

    const auto expect_alias_refusal = [&](const std::filesystem::path& output) {
        bool rejected = false;
        try {
            (void)flitzzip::extract_base64_file(archive, output, true);
        } catch (const flitzzip::SecurityError& error) {
            rejected = std::string(error.what()).find("reserved Windows alias") != std::string::npos;
        }
        REQUIRE_TRUE(rejected);
    };
    expect_alias_refusal(missing);
    const bool absent_chain_preserved = !std::filesystem::exists(root / "absent");
    expect_alias_refusal(existing);
    REQUIRE_EQ(read_binary_file(existing / "sentinel.txt"), original);
    REQUIRE_EQ(count_regular_files(existing), 1U);

    write_text_file(archive, "begin-base64 644  leading.txt\nQUJD\n====\n");
    const auto positive = root / "positive";
    const auto result = flitzzip::extract_base64_file(archive, positive, false);
    REQUIRE_EQ(result.output_bytes, payload.size());
    {
        const auto first = std::filesystem::directory_iterator(positive);
        REQUIRE_TRUE(first != std::filesystem::directory_iterator{});
        REQUIRE_EQ(first->path().filename().string(), " leading.txt");
#ifdef _WIN32
        const auto actual = std::filesystem::path(flitzzip::windows_api_path(first->path()));
#else
        const auto actual = first->path();
#endif
        REQUIRE_EQ(read_binary_file(actual), payload);
    }
    REQUIRE_EQ(count_regular_files(positive), 1U);
    std::filesystem::remove_all(root);
    REQUIRE_TRUE(absent_chain_preserved);
}

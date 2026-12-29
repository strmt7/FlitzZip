#include "test_compat_fixture.hpp"
#include "test_util.hpp"
#include "test_text_transfer_progress.hpp"

#include "core/archive_format.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "xxe/xxe_adapter.hpp"

#include <fstream>
#include <iterator>
#include <cstdint>
#include <string>
#include <vector>

namespace {

// Purpose: Write exact binary bytes to disk for XXE tests.
// Inputs: `path` is the output file and `bytes` is the exact payload.
// Outputs: Creates or replaces the file.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// Purpose: Write exact text bytes to disk for handcrafted XXE fixtures.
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

// Purpose: Verify native XXEncode compatibility roundtrip for a binary regular file.
// Inputs: A temporary source file encoded through the in-process XXE adapter.
// Outputs: Throws if extraction fails, format detection is wrong, or restored bytes differ.
TEST_CASE(xxe_compat_roundtrip) {
    const auto root = test_temp_dir("xxe-compat");
    const auto input = root / "payload.bin";
    std::vector<unsigned char> payload(513);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<unsigned char>((i * 41U + 17U) & 0xFFU);
    }
    write_binary_file(input, payload);

    const auto archive = root / "payload.xxe";
    const auto compress_stats = flitzzip::compress_xxe_file(input, archive);
    REQUIRE_TRUE(compress_stats.output_bytes > payload.size());
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Xxe);

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_xxe_file(archive, output, false);
    REQUIRE_EQ(extract_stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(read_binary_file(output / "payload.bin"), payload);
    flitzzip_test::export_compat_fixture(archive, output);
    std::filesystem::remove_all(root);
}

// Purpose: Verify XXEncode compatibility enforces single-file source semantics.
// Inputs: Two temporary files passed as one XXE source set.
// Outputs: Throws if XXE compression accepts multiple sources.
TEST_CASE(xxe_compress_rejects_multiple_sources) {
    const auto root = test_temp_dir("xxe-multiple-sources");
    const auto first = root / "first.txt";
    const auto second = root / "second.txt";
    write_text_file(first, "first");
    write_text_file(second, "second");

    bool rejected = false;
    try {
        (void)flitzzip::compress_xxe({first, second}, root / "multi.xxe");
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    std::filesystem::remove_all(root);
}

// Purpose: Verify XXEncode extraction rejects hostile embedded output paths before publishing.
// Inputs: A handcrafted XXE fixture whose begin line attempts traversal.
// Outputs: Throws if extraction succeeds or writes outside the destination.
TEST_CASE(xxe_extract_rejects_unsafe_header_path) {
    const auto root = test_temp_dir("xxe-unsafe-path");
    const auto archive = root / "unsafe.xxe";
    write_text_file(archive, "begin 644 ..\\escape.txt\n+\nend\n");

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_xxe_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify malformed XXEncode payloads do not publish partial outputs.
// Inputs: An XXE stream with a valid safe header and an invalid payload character.
// Outputs: Throws if extraction succeeds or leaves the final output file behind.
TEST_CASE(xxe_extract_rejects_malformed_payload_without_output) {
    const auto root = test_temp_dir("xxe-malformed-payload");
    const auto archive = root / "bad.xxe";
    write_text_file(archive, "begin 644 payload.txt\n~\n+\nend\n");

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_xxe_file(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(output / "payload.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify unsupported historical trailer extensions are rejected rather than silently ignored.
// Inputs: A valid empty XXE stream followed by non-whitespace post-end trailer data.
// Outputs: Throws if extraction succeeds or publishes the final output file.
TEST_CASE(xxe_extract_rejects_post_end_trailer_data) {
    const auto root = test_temp_dir("xxe-post-end-trailer");
    const auto archive = root / "trailer.xxe";
    write_text_file(archive, "begin 644 payload.txt\n+\nend\nbytes 0\n");

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_xxe_file(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(output / "payload.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify XXEncode extraction accepts the historical space zero-length terminator.
// Inputs: A valid empty XXE stream that uses a space terminator instead of `+`.
// Outputs: Throws if extraction fails or writes unexpected bytes.
TEST_CASE(xxe_extract_accepts_space_zero_length_terminator) {
    const auto root = test_temp_dir("xxe-space-terminator");
    const auto archive = root / "empty.xxe";
    write_text_file(archive, "begin 644 empty.txt\n \nend\n");

    const auto output = root / "out";
    const auto stats = flitzzip::extract_xxe_file(archive, output, false);
    REQUIRE_EQ(stats.output_bytes, static_cast<std::uint64_t>(0));
    REQUIRE_TRUE(std::filesystem::exists(output / "empty.txt"));
    REQUIRE_EQ(read_binary_file(output / "empty.txt"), std::vector<unsigned char>{});
    std::filesystem::remove_all(root);
}

// Purpose: Verify XXEncode extraction refuses to overwrite existing files by default.
// Inputs: A valid XXE archive extracted over an existing destination file.
// Outputs: Throws if overwrite refusal is not enforced.
TEST_CASE(xxe_extract_rejects_overwrite_by_default) {
    const auto root = test_temp_dir("xxe-overwrite");
    const auto input = root / "sample.txt";
    write_text_file(input, "new payload");
    const auto archive = root / "sample.xxe";
    (void)flitzzip::compress_xxe_file(input, archive);

    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_text_file(output / "sample.txt", "old payload");

    bool rejected = false;
    try {
        (void)flitzzip::extract_xxe_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_binary_file(output / "sample.txt"),
               std::vector<unsigned char>({'o', 'l', 'd', ' ', 'p', 'a', 'y', 'l', 'o', 'a', 'd'}));
    std::filesystem::remove_all(root);
}

namespace {
void require_xxe_transfer_progress(flitzzip_test::TextTransferCheck check) {
    flitzzip_test::require_text_transfer_progress(
        "xxe-transfer-progress", "xxe",
        [](std::string_view payload, std::string_view newline) {
            const auto prefix = std::string("begin 644 payload.bin") + std::string(newline);
            const auto suffix = std::string("+") + std::string(newline) + "end" + std::string(newline);
            return flitzzip_test::make_literal_transfer_text(payload, newline, prefix, "1EI71", suffix);
        },
        flitzzip::extract_xxe_file, check);
}
}  // namespace

TEST_CASE(xxe_transfer_readback) {
    require_xxe_transfer_progress(flitzzip_test::TextTransferCheck::Readback);
}

TEST_CASE(xxe_transfer_payload_cancellation) {
    require_xxe_transfer_progress(flitzzip_test::TextTransferCheck::PayloadCancellation);
}

TEST_CASE(xxe_transfer_trailing_cancellation) {
    require_xxe_transfer_progress(flitzzip_test::TextTransferCheck::TrailingCancellation);
}

TEST_CASE(xxe_transfer_final_counters) {
    require_xxe_transfer_progress(flitzzip_test::TextTransferCheck::FinalCounters);
}

TEST_CASE(xxe_transfer_before_publication) {
    require_xxe_transfer_progress(flitzzip_test::TextTransferCheck::BeforePublication);
}

TEST_CASE(xxe_transfer_bounded_callbacks) {
    require_xxe_transfer_progress(flitzzip_test::TextTransferCheck::BoundedCallbacks);
}

// Purpose: Reject an unsafe selected metadata alias before creating an absent destination.
// Inputs: A complete invented fixture with a leading-space reserved alias, an existing sentinel,
// and a positive complete fixture with a legitimate significant leading space.
TEST_CASE(xxe_metadata_alias_refusal_preserves_absent_destination) {
    const auto root = test_temp_dir("xxe-metadata-alias-admission");
    const auto archive = root / "input.xxe";
    const auto missing = root / "absent" / "out";
    const auto existing = root / "existing";
    const std::vector<unsigned char> original{'o', 'l', 'd'};
    const std::vector<unsigned char> payload{'A', 'B', 'C'};
    std::filesystem::create_directories(existing);
    write_binary_file(existing / "sentinel.txt", original);
    write_text_file(archive, "begin 644  CON.txt\n1EI71\n+\nend\n");

    const auto expect_alias_refusal = [&](const std::filesystem::path& output) {
        bool rejected = false;
        try {
            (void)flitzzip::extract_xxe_file(archive, output, true);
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

    write_text_file(archive, "begin 644  leading.txt\n1EI71\n+\nend\n");
    const auto positive = root / "positive";
    const auto result = flitzzip::extract_xxe_file(archive, positive, false);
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

#include "test_flzip_helpers.hpp"
#include "test_util.hpp"
#include "test_source_session.hpp"

#include "core/archive_format.hpp"
#include "core/result.hpp"
#include "unix_compress/unix_compress_adapter.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// Purpose: Write exact text bytes to a fixture file.
// Inputs: `path` is the destination and `text` is the payload.
// Outputs: Creates or replaces the file.
void write_text_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

// Purpose: Read a full file as text bytes for equality checks.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Write exact unsigned bytes to a fixture file.
// Inputs: `path` is the destination and `bytes` is the payload.
// Outputs: Creates or replaces the file.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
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

// Purpose: Generate a deterministic mixed payload large enough to grow LZW code width.
// Inputs: `bytes` is the requested byte count.
// Outputs: Returns reproducible binary-looking content.
std::string mixed_payload(std::size_t bytes) {
    std::string payload;
    payload.reserve(bytes);
    for (std::size_t i = 0; i < bytes; ++i) {
        const auto value = static_cast<unsigned char>((i * 37U + (i >> 3U) + 11U) & 0xFFU);
        payload.push_back(static_cast<char>(value));
    }
    return payload;
}

}  // namespace

// Purpose: Verify a minimal handcrafted `.Z` stream decodes without relying on FlitzZip's encoder.
// Inputs: A standard block-mode header followed by one 9-bit literal `A` code.
// Outputs: Throws if extraction rejects the fixture or restores wrong bytes.
TEST_CASE(unix_compress_extracts_handcrafted_single_literal) {
    const auto root = test_temp_dir("unix-compress-handcrafted");
    const auto archive = root / "single.Z";
    write_binary_file(archive, {0x1FU, 0x9DU, 0x90U, 0x41U, 0x00U});

    const auto output = root / "out";
    const auto stats = flitzzip::extract_unix_compress_file(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(read_text_file(output / "single"), "A");
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::UnixCompress);
}

// Purpose: Preserve one immutable Unix Compress source identity throughout decoding and publication.
// Inputs: An independently packed literal stream and real Windows sharing probes; no bytes are changed.
// Outputs: Refused active/concurrent writers, exact output and recovery after admission refusal or interruption.
TEST_CASE(single_stream_source_session_unix_compress) {
    const auto root = test_temp_dir("unix-compress-source-session");
    const auto archive = root / "payload.Z";
    write_binary_file(archive, {0x1FU, 0x9DU, 0x90U, 0x41U, 0x00U});
    flitzzip_test::require_archive_source_session(archive, root, "payload", "A", &flitzzip::extract_unix_compress_file);
}

// Purpose: Preserve Unicode host filenames in Unix Compress extraction independently of its encoder.
// Inputs: A handcrafted literal stream stored under an uppercase suffix and a native Unicode filename.
// Outputs: Requires exact restored content and non-destructive overwrite refusal.
TEST_CASE(unix_compress_unicode_archive_filename_extracts) {
    const auto root = test_temp_dir("unix-compress-unicode-name");
    const auto filename = std::filesystem::path(u8"\u6E2C\u8A66\U0001F4E6.txt");
    auto archive = root / filename;
    archive += ".Z";
    write_binary_file(archive, {0x1FU, 0x9DU, 0x90U, 0x41U, 0x00U});
    const auto output = root / "out";
    (void)flitzzip::extract_unix_compress_file(archive, output, false);
    REQUIRE_EQ(read_text_file(output / filename), "A");
    bool refused = false;
    try {
        (void)flitzzip::extract_unix_compress_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        refused = true;
    }
    REQUIRE_TRUE(refused);
    REQUIRE_EQ(read_text_file(output / filename), "A");
}

// Purpose: Verify a non-block-mode `.Z` stream decodes with the same bounded reader.
// Inputs: A valid 9-bit non-block header followed by one literal `A` code.
// Outputs: Throws if extraction incorrectly requires block mode.
TEST_CASE(unix_compress_extracts_non_block_single_literal) {
    const auto root = test_temp_dir("unix-compress-non-block");
    const auto archive = root / "single.Z";
    write_binary_file(archive, {0x1FU, 0x9DU, 0x09U, 0x41U, 0x00U});

    const auto output = root / "out";
    const auto stats = flitzzip::extract_unix_compress_file(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(read_text_file(output / "single"), "A");
}

// Purpose: Verify an empty regular file remains valid through `.Z` compression and extraction.
// Inputs: A zero-byte source file compressed through the native adapter.
// Outputs: Throws if the empty payload is lost, rejected, or restored with extra bytes.
TEST_CASE(unix_compress_roundtrip_empty_file) {
    const auto root = test_temp_dir("unix-compress-empty");
    const auto input = root / "empty.bin";
    write_text_file(input, "");

    const auto archive = root / "empty.bin.Z";
    const auto compress_stats = flitzzip::compress_unix_compress_file(input, archive);
    REQUIRE_EQ(compress_stats.entries, static_cast<std::uint64_t>(1));

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_unix_compress_file(archive, output, false);
    REQUIRE_EQ(extract_stats.output_bytes, static_cast<std::uint64_t>(0));
    REQUIRE_EQ(read_text_file(output / "empty.bin"), "");
}

// Empty files still pass a cancellation checkpoint after closing private output and before replacing caller data.
TEST_CASE(unix_compress_cancellation_at_empty_file_publication) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("unix-compress-empty-publication")};
    const auto source = cleanup.path / "empty";
    const auto archive = cleanup.path / "empty.Z";
    const auto destination = cleanup.path / "out";
    const auto restored = destination / "empty";
    write_text_file(source, "");
    std::filesystem::create_directory(destination);
    for (const bool extracting : {false, true}) {
        const auto& target = extracting ? restored : archive;
        write_text_file(target, "existing bytes");
        unsigned checkpoints = 0;
        bool interrupted = false;
        const flitzzip::ProgressCallback observer = [&](const auto& progress) {
            if (progress.completed_entries == 0U && ++checkpoints == 2U) {
                throw flitzzip_test::SourceSessionInterrupted();
            }
        };
        try {
            if (extracting) {
                (void)flitzzip::extract_unix_compress_file(archive, destination, true, observer);
            } else {
                (void)flitzzip::compress_unix_compress_file(source, archive, observer);
            }
        } catch (const flitzzip_test::SourceSessionInterrupted&) {
            interrupted = true;
        }
        REQUIRE_TRUE(interrupted);
        REQUIRE_EQ(read_text_file(target), "existing bytes");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(target.parent_path()),
                                 std::filesystem::directory_iterator{}),
                   extracting ? 1 : 3);
        DWORD error = ERROR_SUCCESS;
        REQUIRE_TRUE(flitzzip_test::source_writer_available(extracting ? archive : source, error));
        const auto stats = extracting ? flitzzip::extract_unix_compress_file(archive, destination, true)
                                      : flitzzip::compress_unix_compress_file(source, archive);
        REQUIRE_EQ(stats.output_bytes, extracting ? 0U : 3U);
    }
    std::filesystem::remove_all(cleanup.path);
}

// Purpose: Verify native `.Z` compatibility roundtrip over enough data to exercise dictionary growth.
// Inputs: A deterministic regular file compressed and extracted through the Unix Compress adapter.
// Outputs: Throws if format detection, extraction, or restored bytes regress.
TEST_CASE(unix_compress_roundtrip_with_dictionary_growth) {
    const auto root = test_temp_dir("unix-compress-roundtrip");
    const auto input = root / "payload.bin";
    const auto payload = mixed_payload(192U * 1024U);
    write_text_file(input, payload);

    const auto archive = root / "payload.bin.Z";
    const auto compress_stats = flitzzip::compress_unix_compress_file(input, archive);
    REQUIRE_EQ(compress_stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_TRUE(compress_stats.output_bytes > 3U);
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::UnixCompress);

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_unix_compress_file(archive, output, false);
    REQUIRE_EQ(extract_stats.output_bytes, static_cast<std::uint64_t>(payload.size()));
    REQUIRE_EQ(read_text_file(output / "payload.bin"), payload);
}

// Purpose: Verify `.Z` compression enforces single-file source semantics.
// Inputs: Two files passed as one source set.
// Outputs: Throws if the adapter accepts multiple sources.
TEST_CASE(unix_compress_rejects_multiple_sources) {
    const auto root = test_temp_dir("unix-compress-multiple");
    const auto first = root / "first.txt";
    const auto second = root / "second.txt";
    write_text_file(first, "first");
    write_text_file(second, "second");

    bool rejected = false;
    try {
        (void)flitzzip::compress_unix_compress({first, second}, root / "multi.Z");
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify `.Z` extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A valid `.Z` stream and a preexisting destination file.
// Outputs: Throws if extraction overwrites while `overwrite` is false.
TEST_CASE(unix_compress_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("unix-compress-overwrite");
    const auto input = root / "sample.txt";
    write_text_file(input, "new payload");
    const auto archive = root / "sample.txt.Z";
    (void)flitzzip::compress_unix_compress_file(input, archive);

    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_text_file(output / "sample.txt", "old payload");

    bool rejected = false;
    try {
        (void)flitzzip::extract_unix_compress_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "sample.txt"), "old payload");
}

// Purpose: Verify malformed `.Z` headers do not publish output.
// Inputs: A file with the `.Z` extension but an invalid magic header.
// Outputs: Throws and leaves the destination without regular files.
TEST_CASE(unix_compress_rejects_bad_magic_without_output) {
    const auto root = test_temp_dir("unix-compress-bad-magic");
    const auto archive = root / "bad.Z";
    write_binary_file(archive, {0x1FU, 0x8BU, 0x90U, 0x00U});

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_unix_compress_file(archive, output, false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
}

// Purpose: Verify reserved `.Z` header flags are rejected before output publication.
// Inputs: A stream with valid magic but a reserved flag bit in the header byte.
// Outputs: Throws and leaves the destination without regular files.
TEST_CASE(unix_compress_rejects_reserved_flags_without_output) {
    const auto root = test_temp_dir("unix-compress-reserved-flags");
    const auto archive = root / "bad.Z";
    write_binary_file(archive, {0x1FU, 0x9DU, 0xB0U, 0x41U, 0x00U});

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_unix_compress_file(archive, output, false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
}

// Purpose: Verify unsupported `.Z` maxbits values are rejected before output publication.
// Inputs: Streams with valid magic but 8-, 17- and 31-bit maxbits declarations.
// Outputs: Each throws and leaves the destination without regular files.
TEST_CASE(unix_compress_rejects_bad_maxbits_without_output) {
    const auto root = test_temp_dir("unix-compress-bad-maxbits");
    const auto archive = root / "bad.Z";
    const auto output = root / "out";
    for (const auto maxbits : std::array<unsigned char, 3U>{0x88U, 0x91U, 0x9FU}) {
        write_binary_file(archive, {0x1FU, 0x9DU, maxbits, 0x41U, 0x00U});
        bool rejected = false;
        try {
            (void)flitzzip::extract_unix_compress_file(archive, output, false);
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    }
}

// Purpose: Exercise LZW's next-code special case and CLEAR group alignment using independent packed codes.
// Inputs: Fixed 9-bit codewords for literals, dictionary repetition and reset, without invoking the writer.
// Outputs: Exact decoded bytes, including a clean end directly after a padded CLEAR group.
TEST_CASE(unix_compress_independent_dictionary_and_clear_vectors) {
    struct Vector {
        std::vector<unsigned char> encoded;
        const char* decoded;
    };
    const std::array vectors{
        Vector{{0x1F, 0x9D, 0x90, 0x41, 0x02, 0x02}, "AAA"},  // A, next code 257.
        Vector{{0x1F, 0x9D, 0x90, 0x41, 0x00, 0x02, 0, 0, 0, 0, 0, 0, 0x42, 0}, "AB"},
        Vector{{0x1F, 0x9D, 0x90, 0x41, 0x00, 0x02, 0, 0, 0, 0, 0, 0}, "A"},
        Vector{{0x1F, 0x9D, 0x90, 0x41, 0x00, 0x02, 0, 0, 0, 0, 0, 0, 0x42, 0x02, 0x02}, "ABBB"},
        Vector{{0x1F, 0x9D, 0x09, 0x41, 0x00, 0x02}, "AAA"},  // Non-block mode's next code is 256.
    };
    const auto root = test_temp_dir("unix-compress-independent-dictionary");
    const auto archive = root / "payload.Z";
    for (const auto& vector : vectors) {
        write_binary_file(archive, vector.encoded);
        const auto stats = flitzzip::extract_unix_compress_file(archive, root / "out", true);
        REQUIRE_EQ(read_text_file(root / "out" / "payload"), vector.decoded);
        REQUIRE_EQ(stats.output_bytes, std::string_view(vector.decoded).size());
    }
    std::filesystem::remove_all(root);
}

namespace {

// 256 independent 9-bit literal codes occupy exactly 288 bytes after the three-byte header.
std::vector<unsigned char> unix_compress_first_group() {
    std::vector<unsigned char> archive(3U + 288U, 0U);
    archive[0] = 0x1FU;
    archive[1] = 0x9DU;
    archive[2] = 0x90U;
    for (unsigned code = 0; code < 256U; ++code) {
        const auto bit = code * 9U;
        const auto byte = 3U + bit / 8U;
        const auto packed = code << (bit % 8U);
        archive[byte] |= static_cast<unsigned char>(packed & 0xFFU);
        archive[byte + 1U] |= static_cast<unsigned char>(packed >> 8U);
    }
    return archive;
}

std::string first_group_plaintext() {
    std::string plaintext;
    for (unsigned code = 0; code < 256U; ++code) {
        plaintext.push_back(static_cast<char>(code));
    }
    return plaintext;
}

}  // namespace

// A complete nine-bit group is followed immediately by the ten-bit codes 0 and 5.
TEST_CASE(unix_compress_first_width_transition_matches_independent_wire) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("unix-compress-first-width-transition")};
    const auto source = cleanup.path / "input";
    const auto archive = cleanup.path / "input.Z";
    const auto destination = cleanup.path / "restored";
    const auto prefix = unix_compress_first_group();
    const auto plaintext = first_group_plaintext();
    // The last literal can coincide with the width transition or be followed by another literal.
    for (const bool second_wide_code : {false, true}) {
        auto encoded = prefix;
        encoded.push_back(0U);
        encoded.push_back(static_cast<unsigned char>(second_wide_code ? 0x14U : 0x00U));
        auto expected = plaintext;
        expected.push_back('\0');
        if (second_wide_code) {
            encoded.push_back(0U);
            expected.push_back('\x05');
        }
        write_binary_file(archive, encoded);
        REQUIRE_EQ(flitzzip::extract_unix_compress_file(archive, destination, true).output_bytes, expected.size());
        REQUIRE_EQ(read_text_file(destination / "input"), expected);
        write_text_file(source, expected);
        (void)flitzzip::compress_unix_compress_file(source, archive);
        REQUIRE_EQ(read_text_file(archive), std::string(encoded.begin(), encoded.end()));
    }
    std::filesystem::remove_all(cleanup.path);
}

// The historical six-byte gap forms five literal zeros and a CLEAR code under standard packing.
TEST_CASE(unix_compress_ambiguous_alignment_preserves_destination_and_supports_explicit_recovery) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("unix-compress-ambiguous-alignment")};
    const auto archive = cleanup.path / "input.Z";
    const auto destination = cleanup.path / "restored";
    const auto target = destination / "input";
    auto encoded = unix_compress_first_group();
    encoded.insert(encoded.end(), {0, 0, 0, 0, 0, 0, 0, 0x14, 0});
    write_binary_file(archive, encoded);
    std::filesystem::create_directory(destination);
    write_text_file(target, "keep original");
    bool cancelled = false;
    try {
        (void)flitzzip::extract_unix_compress_file(archive, destination, true, [&](const auto& progress) {
            REQUIRE_EQ(progress.note, "Validating");
            REQUIRE_EQ(progress.processed_bytes, 0U);
            throw flitzzip::ArchiveError("caller stopped alignment validation");
        });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_EQ(std::string_view(error.what()), "caller stopped alignment validation");
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(read_text_file(target), "keep original");
    bool refused = false;
    try {
        (void)flitzzip::extract_unix_compress_file(archive, destination, true);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("ambiguous Unix Compress alignment") !=
                     std::string_view::npos);
        refused = true;
    }
    REQUIRE_TRUE(refused);
    REQUIRE_EQ(read_text_file(target), "keep original");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
    const auto plaintext = first_group_plaintext();
    using flitzzip::UnixCompressAlignment;
    (void)flitzzip::extract_unix_compress_with_alignment(archive, destination, true, UnixCompressAlignment::Standard);
    REQUIRE_EQ(read_text_file(target), plaintext + std::string(5U, '\0'));
    (void)flitzzip::extract_unix_compress_with_alignment(archive, destination, true,
                                                         UnixCompressAlignment::FlitzZipLegacy);
    REQUIRE_EQ(read_text_file(target), plaintext + std::string("\0\x05", 2U));
    std::filesystem::remove_all(cleanup.path);
}

// A read-only request retains the original observer during layout selection and reports the decoded length
// of the chosen interpretation. Both interpretations share the same pinned physical input.
TEST_CASE(unix_compress_readback_uses_requested_alignment_without_output) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("unix-compress-readback-alignment")};
    const auto archive = cleanup.path / "both.Z";
    auto encoded = unix_compress_first_group();
    encoded.insert(encoded.end(), {0, 0, 0, 0, 0, 0, 0, 0x14, 0});
    write_binary_file(archive, encoded);
    using flitzzip::UnixCompressAlignment;
    struct Interrupted {};
    bool interrupted = false;
    try {
        (void)flitzzip::verify_unix_compress(archive, UnixCompressAlignment::Automatic, [](const auto& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
            throw Interrupted{};
        });
    } catch (const Interrupted&) {
        interrupted = true;
    }
    REQUIRE_TRUE(interrupted);
    bool ambiguous = false;
    try {
        (void)flitzzip::verify_unix_compress(archive);
    } catch (const flitzzip::ArchiveError& error) {
        ambiguous = std::string_view(error.what()).find("ambiguous Unix Compress alignment") != std::string_view::npos;
    }
    REQUIRE_TRUE(ambiguous);
    const auto standard = flitzzip::verify_unix_compress(archive, UnixCompressAlignment::Standard);
    REQUIRE_EQ(standard.input_bytes, encoded.size());
    REQUIRE_EQ(standard.output_bytes, 261U);
    REQUIRE_EQ(standard.entries, 1U);
    const auto historical = flitzzip::verify_unix_compress(archive, UnixCompressAlignment::FlitzZipLegacy);
    REQUIRE_EQ(historical.output_bytes, 258U);
    REQUIRE_EQ(count_regular_files(cleanup.path), 1U);
}

// The whole-file decoder can distinguish historical packing when only one layout admits every code.
TEST_CASE(unix_compress_unambiguous_historical_alignment_restores_original_bytes) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("unix-compress-historical-alignment")};
    const auto archive = cleanup.path / "input.Z";
    const auto destination = cleanup.path / "restored";
    auto encoded = unix_compress_first_group();
    encoded.insert(encoded.end(), {0, 0, 0, 0, 0, 0, 0, 0x1c, 0});  // Historical padding, then 0 and 7 at width 10.
    write_binary_file(archive, encoded);
    const auto expected = first_group_plaintext() + std::string("\0\x07", 2U);
    const auto stats = flitzzip::extract_unix_compress_file(archive, destination, false);
    REQUIRE_EQ(stats.output_bytes, expected.size());
    REQUIRE_EQ(read_text_file(destination / "input"), expected);
    std::filesystem::remove_all(cleanup.path);
}

// Purpose: Reject undefined LZW references and missing headers without replacing an existing target.
// Inputs: Fixed malformed codewords, including a nonliteral after CLEAR's 9-byte absolute group boundary.
// Outputs: Each malformed frame rejects, leaves no staging, and preserves the target's original bytes.
TEST_CASE(unix_compress_invalid_dictionary_codes_preserve_destination) {
    const std::vector<std::vector<unsigned char>> invalid{
        {},
        {0x1F},
        {0x1F, 0x9D},
        {0x1F, 0x9D, 0x90, 0x01, 0x01},
        {0x1F, 0x9D, 0x90, 0x41, 0x04, 0x02},
        {0x1F, 0x9D, 0x90, 0x41, 0x00, 0x02, 0, 0, 0, 0, 0, 0, 0x01, 0x01},
    };
    const auto root = test_temp_dir("unix-compress-invalid-dictionary");
    const auto archive = root / "payload.Z";
    const auto destination = root / "out";
    std::filesystem::create_directory(destination);
    write_text_file(destination / "payload", "original");
    for (const auto& bytes : invalid) {
        write_binary_file(archive, bytes);
        bool rejected = false;
        try {
            (void)flitzzip::extract_unix_compress_file(archive, destination, true);
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(read_text_file(destination / "payload"), "original");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
    }
    std::filesystem::remove_all(root);
}

// The checked creator keeps the ordinary bytes and permits interruption during private decoding or at its completion.
TEST_CASE(unix_compress_checked_writer_holds_destination_through_readback) {
    const auto root = test_temp_dir("unix-compress-checked-writer");
    const auto file = root / "input";
    struct Interrupted {};
    struct StopReadback {
        bool at_completion;
        unsigned checkpoints = 0;
        void operator()(const flitzzip::ProgressSnapshot& snapshot) {
            if (snapshot.operation == flitzzip::OperationKind::Compress) {
                REQUIRE_EQ(snapshot.completed_entries, 0U);
                return;
            }
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
            ++checkpoints;
            if (at_completion ? snapshot.completed_entries == 1U : checkpoints == 3U) {
                throw Interrupted{};
            }
        }
    };
    for (const std::size_t size : {0U, 384U * 1024U + 17U}) {
        const auto payload = mixed_payload(size);
        write_text_file(file, payload);
        const auto ordinary = root / "ordinary.Z";
        (void)flitzzip::compress_unix_compress_file(file, ordinary, [](const auto& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Compress);
        });
        for (const bool existing : {false, true}) {
            const auto directory = root / (std::to_string(size) + (existing ? "-existing" : "-absent"));
            std::filesystem::create_directory(directory);
            const auto archive = directory / "input.Z";
            if (existing) {
                write_text_file(archive, "old archive");
            }
            const flitzzip::ProgressCallback stop = StopReadback{existing || size == 0U};
            bool interrupted = false;
            try {
                (void)flitzzip::create_unix_compress_archive({file}, archive, {.verify_after_write = true}, stop);
            } catch (const Interrupted&) {
                interrupted = true;
            }
            REQUIRE_TRUE(interrupted);
            REQUIRE_TRUE(stop.target<StopReadback>()->checkpoints >= 2U);
            REQUIRE_EQ(std::filesystem::exists(archive), existing);
            if (existing) {
                REQUIRE_EQ(read_text_file(archive), "old archive");
            }
            REQUIRE_EQ(
                std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator{}),
                existing ? 1 : 0);
            bool verified = false;
            bool published = false;
            const auto stats = flitzzip::create_unix_compress_archive(
                {file}, archive, {.verify_after_write = true}, [&](const auto& snapshot) {
                    if (snapshot.operation == flitzzip::OperationKind::Verify && snapshot.completed_entries == 1U) {
                        REQUIRE_EQ(snapshot.processed_bytes, size);
                        REQUIRE_EQ(std::filesystem::exists(archive), existing);
                        if (existing) {
                            REQUIRE_EQ(read_text_file(archive), "old archive");
                        }
                        verified = true;
                    }
                    if (snapshot.operation == flitzzip::OperationKind::Compress && snapshot.completed_entries == 1U) {
                        REQUIRE_TRUE(verified);
                        REQUIRE_EQ(read_text_file(archive), read_text_file(ordinary));
                        published = true;
                    }
                });
            REQUIRE_TRUE(verified && published);
            REQUIRE_EQ(stats.input_bytes, size);
            REQUIRE_EQ(stats.output_bytes, std::filesystem::file_size(archive));
            REQUIRE_EQ(stats.entries, 1U);
            REQUIRE_EQ(
                std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator{}),
                1);
        }
        REQUIRE_EQ(read_text_file(file), payload);
    }
    std::filesystem::remove_all(root);
}

// Both replacement streams are valid LZW. One encodes the same output in more bytes, the other has the
// original physical length and decodes to a different size. Neither can complete a checked write.
TEST_CASE(unix_compress_checked_writer_rejects_each_length_mismatch) {
    const auto root = test_temp_dir("unix-compress-checked-lengths");
    const auto file = root / "input";
    const auto directory = root / "destination";
    std::filesystem::create_directory(directory);
    const auto archive = directory / "input.Z";
    write_text_file(archive, "original");
    struct Case {
        const char* source;
        std::vector<unsigned char> replacement;
    };
    const std::array cases{Case{"A", {0x1F, 0x9D, 0x90, 0x41, 0x00, 0x02, 0, 0, 0, 0, 0, 0}},
                           Case{"AA", {0x1F, 0x9D, 0x90, 0x41, 0x02, 0x02}}};
    for (const auto& item : cases) {
        const std::string payload = item.source;
        write_text_file(file, payload);
        unsigned full_progress = 0;
        bool replaced = false;
        bool rejected = false;
        try {
            (void)flitzzip::create_unix_compress_archive(
                {file}, archive, {.verify_after_write = true}, [&](const auto& snapshot) {
                    REQUIRE_EQ(snapshot.completed_entries, 0U);
                    if (snapshot.operation == flitzzip::OperationKind::Compress &&
                        snapshot.processed_bytes == payload.size() && ++full_progress == 2U) {
                        for (const auto& entry : std::filesystem::recursive_directory_iterator(directory)) {
                            if (entry.is_regular_file() && entry.path() != archive) {
                                REQUIRE_TRUE(!replaced);
                                write_binary_file(entry.path(), item.replacement);
                                replaced = true;
                            }
                        }
                    }
                });
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string(error.what()), "written Unix Compress stream readback size mismatch");
            rejected = true;
        }
        REQUIRE_TRUE(replaced && rejected);
        REQUIRE_EQ(read_text_file(archive), "original");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator{}),
                   1);
    }
    std::filesystem::remove_all(root);
}

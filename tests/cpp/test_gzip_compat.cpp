#include "test_util.hpp"
#include "test_archive_time.hpp"

#include "bzip2/bzip2_adapter.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/result.hpp"
#include "core/standalone_stream_verifier.hpp"
#include "gzip/gzip_adapter.hpp"
#include "gzip/gzip_stream.hpp"
#include "miniz.h"
#include "zstd/zstd_adapter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// Purpose: Write an exact text fixture to disk for Gzip roundtrip tests.
// Inputs: `path` is the destination file and `text` is the payload.
// Outputs: Creates or replaces the file.
void write_text_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

// Purpose: Read a full file as text bytes for equality checks.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete file payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Read a full file as unsigned bytes for handcrafted Gzip metadata tests.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete file payload.
std::vector<unsigned char> read_binary_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::vector<unsigned char> bytes;
    char value = 0;
    while (input.get(value)) {
        bytes.push_back(static_cast<unsigned char>(value));
    }
    return bytes;
}

// Purpose: Write unsigned binary bytes to disk for handcrafted Gzip metadata tests.
// Inputs: `path` is the output file and `bytes` is the exact payload.
// Outputs: Creates or replaces the file.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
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

// Purpose: Keep standalone extraction and container streaming on the same decoder and progress semantics.
// Inputs: One bounded Gzip archive and a callback capturing compressed-payload progress.
// Outputs: Requires exact bytes from both readers and monotonic progress excluding the 18-byte wrapper.
TEST_CASE(gzip_standalone_and_stream_readers_preserve_payload_progress) {
    const auto root = test_temp_dir("gzip-reader-parity");
    const auto source = root / "payload.bin";
    const std::string payload(192U * 1024U + 7U, 'p');
    write_text_file(source, payload);
    const auto archive = root / "payload.bin.gz";
    (void)flitzzip::compress_gzip_file(source, archive);
    const auto expected_total = std::filesystem::file_size(archive) - 18U;
    std::uint64_t previous = 0;
    flitzzip::ProgressSnapshot last;
    (void)flitzzip::extract_gzip_file(archive, root / "out", false, [&](const flitzzip::ProgressSnapshot& snapshot) {
        REQUIRE_EQ(snapshot.total_bytes, expected_total);
        REQUIRE_TRUE(snapshot.processed_bytes >= previous);
        REQUIRE_TRUE(snapshot.processed_bytes <= snapshot.total_bytes);
        previous = snapshot.processed_bytes;
        last = snapshot;
    });
    REQUIRE_EQ(last.processed_bytes, expected_total);
    REQUIRE_EQ(last.completed_entries, std::uint64_t{1});
    REQUIRE_EQ(read_text_file(root / "out" / "payload.bin"), payload);
    flitzzip::GzipInputStream input(archive);
    const std::string streamed(std::istreambuf_iterator<char>(input), {});
    input.finish();
    REQUIRE_EQ(streamed, payload);
}

// Interrupt the shared readback path after an actual decoded window and require successful reuse.
TEST_CASE(compatibility_stream_readback_cancels_and_counts_decoded_bytes) {
    const auto root = test_temp_dir("compatibility-stream-readback");
    const auto source = root / "input.bin";
    const std::string expected(192U * 1024U + 7U, 'p');
    write_text_file(source, expected);
    struct Stream {
        flitzzip::ArchiveFormat format;
        const char* extension;
    };
    constexpr std::array streams{Stream{flitzzip::ArchiveFormat::Gzip, ".gz"},
                                 Stream{flitzzip::ArchiveFormat::Bzip2, ".bz2"}};
    for (const auto& stream : streams) {
        const auto archive = root / (std::string("input") + stream.extension);
        (void)flitzzip::create_archive_as(stream.format, {source}, archive, {});
        const auto verify = flitzzip::archive_verifier_for(stream.format);
        REQUIRE_TRUE(verify != nullptr);
        struct Interrupted {};
        struct ObserveWindow {
            std::uint64_t decoded = 0;
            void operator()(const flitzzip::ProgressSnapshot& snapshot) {
                REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                REQUIRE_EQ(snapshot.total_bytes, 0U);
                REQUIRE_EQ(snapshot.completed_entries, 0U);
                if (snapshot.processed_bytes != 0U) {
                    decoded = snapshot.processed_bytes;
                    throw Interrupted{};
                }
            }
        };
        const flitzzip::ProgressCallback observer = ObserveWindow{};
        bool cancelled = false;
        try {
            (void)verify(archive, {}, observer);
        } catch (const Interrupted&) {
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_TRUE(observer.target<ObserveWindow>()->decoded > 0U);
        REQUIRE_TRUE(observer.target<ObserveWindow>()->decoded < expected.size());

        const auto retry = root / (std::string("retry") + stream.extension);
        std::filesystem::rename(archive, retry);
        flitzzip::ProgressSnapshot last;
        const auto stats = verify(retry, {}, [&](const auto& snapshot) { last = snapshot; });
        REQUIRE_EQ(stats.input_bytes, std::filesystem::file_size(retry));
        REQUIRE_EQ(stats.output_bytes, expected.size());
        REQUIRE_EQ(stats.entries, 1U);
        REQUIRE_EQ(last.operation, flitzzip::OperationKind::Verify);
        REQUIRE_EQ(last.processed_bytes, expected.size());
        REQUIRE_EQ(last.completed_entries, 1U);
        REQUIRE_TRUE(!stats.gpu_used);
    }
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 3);
    REQUIRE_EQ(read_text_file(source), expected);
    std::filesystem::remove_all(root);
}

// A stateful observer interrupts a decoded window or the final verification snapshot.
// Its own stored count proves the original callback received the private readback.
namespace {
struct StopStreamReadback {};
struct InterruptStreamReadback {
    const std::filesystem::path& target;
    std::uint64_t threshold;
    bool existing;
    std::uint64_t interrupted_at = 0;

    void operator()(const flitzzip::ProgressSnapshot& snapshot) {
        if (snapshot.operation == flitzzip::OperationKind::Compress) {
            REQUIRE_EQ(snapshot.completed_entries, 0U);
            return;
        }
        REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
        REQUIRE_EQ(snapshot.current_entry, target.filename().string());
        REQUIRE_EQ(std::filesystem::exists(target), existing);
        if (existing ? snapshot.completed_entries == 1U : snapshot.processed_bytes >= threshold) {
            interrupted_at = snapshot.processed_bytes;
            throw StopStreamReadback{};
        }
    }
};
}  // namespace

// Both destination states must survive a late observer error and produce the ordinary stream bytes on retry.
TEST_CASE(standalone_stream_writers_verify_before_publishing) {
    const auto root = test_temp_dir("standalone-stream-writer-readback");
    const auto source = root / "input.bin";
    const std::string payload(512U * 1024U + 11U, 'w');
    write_text_file(source, payload);
    struct Writer {
        const char* extension;
        decltype(&flitzzip::create_gzip_archive) create;
    };
    constexpr std::array writers{Writer{"gz", flitzzip::create_gzip_archive},
                                 Writer{"bz2", flitzzip::create_bzip2_archive},
                                 Writer{"zst", flitzzip::create_zstd_archive}};
    for (const auto& writer : writers) {
        const auto plain = root / (std::string("ordinary.") + writer.extension);
        const auto ordinary_stats = writer.create({source}, plain, {}, [](const auto& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Compress);
        });
        for (const bool existing : {false, true}) {
            const auto directory = root / (std::string(writer.extension) + (existing ? "-existing" : "-absent"));
            std::filesystem::create_directory(directory);
            const auto archive = directory / plain.filename();
            if (existing) {
                write_text_file(archive, "original destination");
            }
            const flitzzip::ProgressCallback interrupt =
                InterruptStreamReadback{archive, payload.size() / 2U, existing};
            bool stopped = false;
            try {
                (void)writer.create({source}, archive, {.verify_after_write = true}, interrupt);
            } catch (const StopStreamReadback&) {
                stopped = true;
            }
            REQUIRE_TRUE(stopped);
            const auto interrupted_at = interrupt.target<InterruptStreamReadback>()->interrupted_at;
            REQUIRE_TRUE(interrupted_at >= payload.size() / 2U);
            REQUIRE_EQ(interrupted_at == payload.size(), existing);
            REQUIRE_EQ(std::filesystem::exists(archive), existing);
            if (existing) {
                REQUIRE_EQ(read_text_file(archive), "original destination");
            }
            REQUIRE_EQ(
                std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator{}),
                existing ? 1 : 0);

            bool verified = false;
            bool published = false;
            const auto stats =
                writer.create({source}, archive, {.verify_after_write = true}, [&](const auto& snapshot) {
                    if (snapshot.operation == flitzzip::OperationKind::Verify && snapshot.completed_entries == 1U) {
                        REQUIRE_EQ(snapshot.processed_bytes, payload.size());
                        REQUIRE_EQ(std::filesystem::exists(archive), existing);
                        if (existing) {
                            REQUIRE_EQ(read_text_file(archive), "original destination");
                        }
                        verified = true;
                    }
                    if (snapshot.operation == flitzzip::OperationKind::Compress && snapshot.completed_entries == 1U) {
                        REQUIRE_TRUE(verified);
                        REQUIRE_EQ(read_text_file(archive), read_text_file(plain));
                        published = true;
                    }
                });
            REQUIRE_TRUE(verified && published);
            REQUIRE_EQ(stats.input_bytes, payload.size());
            REQUIRE_EQ(stats.output_bytes, std::filesystem::file_size(archive));
            REQUIRE_EQ(stats.entries, 1U);
            REQUIRE_EQ(stats.workers, ordinary_stats.workers);
            REQUIRE_EQ(stats.phases.has_value(), ordinary_stats.phases.has_value());
            REQUIRE_EQ(
                std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator{}),
                1);
        }
    }
    REQUIRE_EQ(read_text_file(source), payload);
    std::filesystem::remove_all(root);
}

// A valid Gzip stream must still agree with both finalized writer counts before verification can report completion.
TEST_CASE(standalone_stream_readback_checks_written_lengths_without_an_observer) {
    const auto root = test_temp_dir("standalone-stream-writer-lengths");
    const auto source = root / "input";
    const auto archive = root / "input.gz";
    write_text_file(source, "source bytes");
    const auto stats = flitzzip::compress_gzip_file(source, archive);
    for (const bool change_encoded_length : {false, true}) {
        const flitzzip::detail::WrittenStream expected{archive, stats.output_bytes + (change_encoded_length ? 1U : 0U),
                                                       stats.input_bytes + (change_encoded_length ? 0U : 1U)};
        bool rejected = false;
        try {
            (void)flitzzip::detail::verify_standalone_stream<flitzzip::GzipInputStream>(archive, {}, &expected);
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string(error.what()), "written stream readback size mismatch");
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify malformed zero-bit Huffman symbols fail instead of producing unbounded output without input progress.
// Inputs: The prefix of the upstream miniz pull-request-370 regression stream.
// Outputs: `mz_inflate` returns `MZ_DATA_ERROR` in one bounded call and produces no output.
TEST_CASE(miniz_inflate_rejects_zero_bit_huffman_symbol_without_progress) {
    constexpr std::array<unsigned char, 32> encoded{
        0x78, 0x01, 0xEC, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x77, 0x66, 0x1E, 0x28, 0xA0,
        0xFA, 0x3B, 0x3A, 0x3D, 0xDD, 0x49, 0xBD, 0x44, 0xC3, 0x80, 0xD8, 0x11, 0xA0, 0x36, 0x86, 0x15,
    };
    std::array<unsigned char, 64U * 1024U> output{};
    mz_stream stream{};
    REQUIRE_EQ(mz_inflateInit(&stream), MZ_OK);
    stream.next_in = encoded.data();
    stream.avail_in = static_cast<unsigned int>(encoded.size());
    stream.next_out = output.data();
    stream.avail_out = static_cast<unsigned int>(output.size());

    const auto status = mz_inflate(&stream, MZ_NO_FLUSH);
    REQUIRE_EQ(status, MZ_DATA_ERROR);
    REQUIRE_EQ(stream.total_out, static_cast<mz_ulong>(0));
    REQUIRE_EQ(mz_inflateEnd(&stream), MZ_OK);
}

// Purpose: Verify standalone Gzip creation and concatenated extraction modification times.
// Inputs: One pinned source at the unsigned 32-bit endpoint and independent members with different header dates.
// Outputs: Checks the written MTIME bytes and restores the last nonzero date after all payloads validate.
TEST_CASE(gzip_roundtrip_preserves_member_modification_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("gzip-member-times");
    const auto source = root / "source.bin";
    write_text_file(source, "sample");
    const auto expected = flitzzip_test::filesystem_time(sys_seconds{seconds{0xFFFFFFFFLL}});
    std::filesystem::last_write_time(source, expected);
    const auto encoded = root / "source.bin.gz";
    (void)flitzzip::create_gzip_archive({source}, encoded, {.verify_after_write = true});
    const auto wire = read_binary_file(encoded);
    for (std::size_t offset = 4; offset < 8; ++offset) {
        REQUIRE_EQ(wire.at(offset), 0xFFU);
    }
    auto other = wire;
    const std::array<unsigned char, 4> seconds_2000{0x80, 0x43, 0x6D, 0x38};
    std::copy(seconds_2000.begin(), seconds_2000.end(), other.begin() + 4);
    auto undated = wire;
    std::fill_n(undated.begin() + 4, 4, 0U);
    other.insert(other.end(), wire.begin(), wire.end());
    other.insert(other.end(), undated.begin(), undated.end());
    const auto archive = root / "joined.gz";
    write_binary_file(archive, other);
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                   [&](const flitzzip::ExtractionDestination& target) {
                                                       (void)flitzzip::extract_gzip_file(archive, target.directory,
                                                                                         target.overwrite);
                                                   });
        REQUIRE_EQ(read_text_file(output / "joined"), "samplesamplesample");
        REQUIRE_EQ(std::filesystem::last_write_time(output / "joined"), expected);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify native Gzip compatibility roundtrip for a regular file.
// Inputs: A temporary source file compressed through the miniz raw-deflate adapter.
// Outputs: Throws if extraction fails, format detection is wrong, or restored contents differ.
TEST_CASE(gzip_compat_roundtrip) {
    const auto root = test_temp_dir("gzip-compat");
    const auto input = root / "hello.txt";
    const std::string payload = "hello gzip\n" + std::string(128 * 1024, 'x');
    write_text_file(input, payload);

    const auto archive = root / "hello.txt.gz";
    const auto compress_stats = flitzzip::compress_gzip_file(input, archive);
    REQUIRE_TRUE(compress_stats.output_bytes > 0);
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Gzip);

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_gzip_file(archive, output, false);
    REQUIRE_EQ(extract_stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(read_text_file(output / "hello.txt"), payload);
    std::filesystem::remove_all(root);
}

// Purpose: Verify Gzip compatibility enforces single-file source semantics.
// Inputs: Two temporary files passed as one Gzip source set.
// Outputs: Throws if Gzip compression accepts multiple sources.
TEST_CASE(gzip_compress_rejects_multiple_sources) {
    const auto root = test_temp_dir("gzip-multiple-sources");
    const auto first = root / "first.txt";
    const auto second = root / "second.txt";
    write_text_file(first, "first");
    write_text_file(second, "second");

    bool rejected = false;
    try {
        (void)flitzzip::compress_gzip({first, second}, root / "multi.gz");
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    std::filesystem::remove_all(root);
}

// Purpose: Verify Gzip CRC failures do not publish partial output.
// Inputs: A valid Gzip stream whose trailer CRC is corrupted.
// Outputs: Throws if extraction succeeds or leaves a final output file.
TEST_CASE(gzip_extract_rejects_crc_mismatch_without_output) {
    const auto root = test_temp_dir("gzip-crc");
    const auto input = root / "payload.bin";
    write_text_file(input, std::string(96 * 1024, 'c'));
    const auto archive = root / "payload.bin.gz";
    (void)flitzzip::compress_gzip_file(input, archive);

    auto bytes = read_binary_file(archive);
    REQUIRE_TRUE(bytes.size() > 18U);
    bytes[bytes.size() - 8U] ^= 0xFFU;
    write_binary_file(archive, bytes);

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_gzip_file(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(output / "payload.bin"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify Gzip original-name metadata is not trusted as an extraction path.
// Inputs: A valid Gzip payload rewritten with hostile FNAME metadata.
// Outputs: Extracts to the archive-derived filename and does not create the hostile path.
TEST_CASE(gzip_extract_ignores_embedded_original_name) {
    const auto root = test_temp_dir("gzip-fname");
    const auto input = root / "safe";
    const std::string payload = "gzip embedded names are metadata only";
    write_text_file(input, payload);
    const auto original_archive = root / "original.gz";
    (void)flitzzip::compress_gzip_file(input, original_archive);

    const auto original = read_binary_file(original_archive);
    REQUIRE_TRUE(original.size() > 18U);
    std::vector<unsigned char> modified;
    modified.reserve(original.size() + 16U);
    modified.insert(modified.end(), original.begin(), original.begin() + 10);
    modified[3] |= 0x08U;
    const std::string hostile_name = "../escape.txt";
    modified.insert(modified.end(), hostile_name.begin(), hostile_name.end());
    modified.push_back(0U);
    modified.insert(modified.end(), original.begin() + 10, original.end());

    const auto archive = root / "safe.gz";
    write_binary_file(archive, modified);
    const auto output = root / "out";
    (void)flitzzip::extract_gzip_file(archive, output, false);
    REQUIRE_EQ(read_text_file(output / "safe"), payload);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    std::filesystem::remove_all(root);
}

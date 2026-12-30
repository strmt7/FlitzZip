#include "test_util.hpp"
#include "test_flzip_helpers.hpp"
#include "test_legacy_name.hpp"
#include "test_compat_fixture.hpp"
#include "test_archive_entry_progress.hpp"
#include "test_archive_time.hpp"

#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/result.hpp"
#include "cpio/cpio_adapter.hpp"
#include "cpio/cpio_numeric.hpp"
#include "gzip/gzip_adapter.hpp"
#include "gzip/gzip_stream.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr std::uint32_t kTestCpioRegularMode = 0100644U;
constexpr std::uint32_t kTestCpioSymlinkMode = 0120777U;

// Purpose: Read a full text file for roundtrip equality checks.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete file payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Read a full binary file for corruption tests.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete byte payload.
std::vector<unsigned char> read_binary_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::vector<unsigned char> bytes;
    char value = 0;
    while (input.get(value)) {
        bytes.push_back(static_cast<unsigned char>(value));
    }
    return bytes;
}

// Purpose: Write exact binary bytes for corruption tests.
// Inputs: `path` is the destination file and `bytes` is the payload.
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

// Purpose: Append one uppercase eight-digit CPIO hex field for handcrafted fixtures.
// Inputs: `header` receives bytes and `value` is the field value.
// Outputs: Appends exactly eight ASCII hex bytes.
void append_test_cpio_hex(std::string& header, std::uint32_t value) {
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::array<char, 8> encoded{};
    for (std::size_t i = 0; i < encoded.size(); ++i) {
        encoded[encoded.size() - 1U - i] = digits[value & 15U];
        value >>= 4U;
    }
    header.append(encoded.data(), encoded.size());
}

// Purpose: Compute new ASCII CPIO padding for a section length.
// Inputs: `size` is an unaligned byte count.
// Outputs: Returns a value in `[0, 3]`.
std::size_t cpio_padding(std::size_t size) {
    const auto remainder = size % 4U;
    return remainder == 0 ? 0 : 4U - remainder;
}

// Purpose: Compute the simple `070702` CPIO payload checksum.
// Inputs: `payload` is the file payload.
// Outputs: Returns the unsigned byte sum used by the CRC CPIO variant.
std::uint32_t cpio_payload_sum(std::string_view payload) {
    std::uint32_t sum = 0;
    for (const unsigned char ch : payload) {
        sum += ch;
    }
    return sum;
}

// Purpose: Write one CPIO header/name/payload entry for handcrafted parser tests.
// Inputs: `output` is the archive stream and the remaining values define one CPIO entry.
// Outputs: Appends a complete aligned CPIO entry.
void write_cpio_entry(std::ofstream& output, std::string_view magic, std::string_view path, std::uint32_t mode,
                      std::uint32_t nlink, std::string_view payload, std::uint32_t check, std::uint32_t modified = 0) {
    std::string header;
    header.reserve(110U);
    header.append(magic);
    append_test_cpio_hex(header, 1);
    append_test_cpio_hex(header, mode);
    append_test_cpio_hex(header, 0);
    append_test_cpio_hex(header, 0);
    append_test_cpio_hex(header, nlink);
    append_test_cpio_hex(header, modified);
    append_test_cpio_hex(header, static_cast<std::uint32_t>(payload.size()));
    append_test_cpio_hex(header, 0);
    append_test_cpio_hex(header, 0);
    append_test_cpio_hex(header, 0);
    append_test_cpio_hex(header, 0);
    append_test_cpio_hex(header, static_cast<std::uint32_t>(path.size() + 1U));
    append_test_cpio_hex(header, check);
    REQUIRE_EQ(header.size(), static_cast<std::size_t>(110));

    output.write(header.data(), static_cast<std::streamsize>(header.size()));
    output.write(path.data(), static_cast<std::streamsize>(path.size()));
    const char nul = '\0';
    output.write(&nul, 1);
    std::array<char, 4> zeros{};
    output.write(zeros.data(), static_cast<std::streamsize>(cpio_padding(110U + path.size() + 1U)));
    output.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    output.write(zeros.data(), static_cast<std::streamsize>(cpio_padding(payload.size())));
}

// Purpose: Write the required CPIO trailer entry.
// Inputs: `output` is the archive stream.
// Outputs: Appends a complete `TRAILER!!!` record.
void write_cpio_trailer(std::ofstream& output) {
    write_cpio_entry(output, "070701", "TRAILER!!!", 0, 1, "", 0);
}

// Purpose: Write a one-entry CPIO archive fixture.
// Inputs: `archive` is the output path and the remaining values define the sole non-trailer entry.
// Outputs: Creates a complete CPIO file.
void write_one_entry_cpio(const std::filesystem::path& archive, std::string_view magic, std::string_view path,
                          std::uint32_t mode, std::uint32_t nlink, std::string_view payload, std::uint32_t check) {
    std::ofstream output(archive, std::ios::binary);
    write_cpio_entry(output, magic, path, mode, nlink, payload, check);
    write_cpio_trailer(output);
}

}  // namespace

TEST_CASE(cpio_create_progress_reports_final_completed_entry) {
    for (const bool compressed : {false, true}) {
        flitzzip_test::require_archive_entry_completion(
            "cpio-create-entry-progress", false,
            [compressed](const auto& sources, const auto& archive, const auto& callback) {
                return compressed ? flitzzip::compress_cpio_gzip(sources, archive, 5, callback)
                                  : flitzzip::compress_cpio(sources, archive, callback);
            },
            [compressed](const auto& archive, const auto& output, bool overwrite, const auto& callback) {
                return compressed ? flitzzip::extract_cpio_gzip(archive, output, overwrite, callback)
                                  : flitzzip::extract_cpio(archive, output, overwrite, callback);
            });
    }
}

TEST_CASE(cpio_extract_progress_reports_final_completed_entry) {
    for (const bool compressed : {false, true}) {
        flitzzip_test::require_archive_entry_completion(
            "cpio-extract-entry-progress", true,
            [compressed](const auto& sources, const auto& archive, const auto& callback) {
                return compressed ? flitzzip::compress_cpio_gzip(sources, archive, 5, callback)
                                  : flitzzip::compress_cpio(sources, archive, callback);
            },
            [compressed](const auto& archive, const auto& output, bool overwrite, const auto& callback) {
                return compressed ? flitzzip::extract_cpio_gzip(archive, output, overwrite, callback)
                                  : flitzzip::extract_cpio(archive, output, overwrite, callback);
            });
    }
}

// Keep the caller's own callback state through validation cancellation and filtered completion.
TEST_CASE(cpio_validation_and_finish_keep_the_original_observer) {
    struct Interrupted {};
    struct Observer {
        bool cancel = false;
        unsigned validation = 0;
        unsigned finish = 0;
        void operator()(const flitzzip::ProgressSnapshot& state) {
            if (state.note == "Validating" && ++validation == 3U && cancel) {
                throw Interrupted{};
            }
            if (state.note == "Finishing") {
                ++finish;
            }
        }
    };
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("cpio-stateful-observer")};
    const auto cpio = cleanup.path / "input.cpio";
    const auto gz = cleanup.path / "input.cpgz";
    write_one_entry_cpio(cpio, "070701", "payload.txt", kTestCpioRegularMode, 1U, "read back", 0U);
    (void)flitzzip::compress_gzip_file(cpio, gz);
    for (const bool gzip : {false, true}) {
        const auto destination = cleanup.path / (gzip ? "filtered" : "plain");
        const auto extract = [&](const flitzzip::ProgressCallback& observer) {
            return gzip ? flitzzip::extract_cpio_gzip(gz, destination, false, observer)
                        : flitzzip::extract_cpio(cpio, destination, false, observer);
        };
        const flitzzip::ProgressCallback cancelling = Observer{.cancel = true};
        bool cancelled = false;
        try {
            (void)extract(cancelling);
        } catch (const Interrupted&) {
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(cancelling.target<Observer>()->validation, 3U);
        REQUIRE_TRUE(!std::filesystem::exists(destination));
        const flitzzip::ProgressCallback retry = Observer{};
        REQUIRE_EQ(extract(retry).output_bytes, 9U);
        REQUIRE_TRUE(retry.target<Observer>()->validation > 0U);
        REQUIRE_EQ(retry.target<Observer>()->finish > 0U, gzip);
    }
}

// Verify the first pass with the same observer through cancellation and retry.
TEST_CASE(cpio_gzip_readback_keeps_validation_and_completion_distinct) {
    struct Interrupted {};
    struct Observer {
        bool cancel = false;
        unsigned validating = 0;
        flitzzip::ProgressSnapshot complete;
        void operator()(const flitzzip::ProgressSnapshot& status) {
            REQUIRE_EQ(status.operation, flitzzip::OperationKind::Verify);
            if (status.note == "Validating") {
                REQUIRE_EQ(status.processed_bytes, 0U);
                REQUIRE_EQ(status.completed_entries, 0U);
                if (++validating == 3U && cancel) {
                    throw Interrupted{};
                }
            } else {
                complete = status;
            }
        }
    };
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("cpio-gzip-readback")};
    const auto cpio = cleanup.path / "source.cpio";
    const auto gzip = cleanup.path / "source.cpgz";
    const std::string payload(2U * 65536U + 17U, 'A');
    write_one_entry_cpio(cpio, "070702", "payload.txt", kTestCpioRegularMode, 1U, payload,
                         static_cast<std::uint32_t>(payload.size()) * 65U);
    (void)flitzzip::compress_gzip_file(cpio, gzip);
    const auto source_bytes = read_binary_file(gzip);
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_TRUE(verify != nullptr);
    const flitzzip::ProgressCallback cancelling = Observer{.cancel = true};
    bool cancelled = false;
    try {
        (void)verify(gzip, {}, cancelling);
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(cancelling.target<Observer>()->validating, 3U);
    REQUIRE_EQ(cancelling.target<Observer>()->complete.completed_entries, 0U);
    const auto renamed = cleanup.path / "retry.cpio.gz";
    std::filesystem::rename(gzip, renamed);

    const flitzzip::ProgressCallback retry = Observer{};
    const auto stats = verify(renamed, {}, retry);
    REQUIRE_EQ(stats.input_bytes, source_bytes.size());
    REQUIRE_EQ(stats.output_bytes, payload.size());
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_TRUE(!stats.gpu_used);
    REQUIRE_TRUE(retry.target<Observer>()->validating > 3U);
    REQUIRE_EQ(retry.target<Observer>()->complete.completed_entries, 1U);
    REQUIRE_EQ(retry.target<Observer>()->complete.processed_bytes, payload.size());
    REQUIRE_EQ(read_binary_file(renamed), source_bytes);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(cleanup.path), std::filesystem::directory_iterator{}),
               2);
}

// An unchecked newc member and its trailer padding each require real read
// windows. Keep the original callback and source through interruption and retry.
TEST_CASE(cpio_plain_verification_reads_unchecked_payload_and_padding) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("cpio-plain-readback")};
    const auto source = cleanup.path / "source.cpio";
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Cpio);
    REQUIRE_TRUE(verify != nullptr);
    struct Interrupted {};
    auto verify_bytes = [&](std::size_t size, std::size_t stop_after = 0U) {
        std::size_t validating = 0U;
        bool completed = false;
        const auto stats = verify(source, {}, [&](const auto& status) {
            REQUIRE_EQ(status.operation, flitzzip::OperationKind::Verify);
            if (status.note == "Validating") {
                REQUIRE_TRUE(!completed);
                REQUIRE_EQ(status.processed_bytes, 0U);
                REQUIRE_EQ(status.completed_entries, 0U);
                if (++validating == stop_after) {
                    throw Interrupted{};
                }
            } else {
                REQUIRE_TRUE(!completed);
                REQUIRE_EQ(status.processed_bytes, size);
                REQUIRE_EQ(status.completed_entries, 1U);
                completed = true;
            }
        });
        REQUIRE_TRUE(completed);
        REQUIRE_EQ(stats.input_bytes, std::filesystem::file_size(source));
        REQUIRE_EQ(stats.output_bytes, size);
        return validating;
    };
    write_one_entry_cpio(source, "070701", "payload.txt", kTestCpioRegularMode, 1U, "a", 0U);
    const auto small = verify_bytes(1U);
    const std::string payload(6U * 65536U + 1U, 'A');
    write_one_entry_cpio(source, "070701", "payload.txt", kTestCpioRegularMode, 1U, payload, 0U);
    const auto large = verify_bytes(payload.size());
    REQUIRE_TRUE(large >= small + 6U);
    std::ofstream(source, std::ios::binary | std::ios::app) << std::string(3U * 65536U + 1U, '\0');
    const auto bytes = read_binary_file(source);
    bool interrupted = false;
    try {
        (void)verify_bytes(payload.size(), large + 2U);
    } catch (const Interrupted&) {
        interrupted = true;
    }
    REQUIRE_TRUE(interrupted);
    REQUIRE_TRUE(verify_bytes(payload.size()) >= large + 3U);
    REQUIRE_EQ(read_binary_file(source), bytes);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(cleanup.path), std::filesystem::directory_iterator{}),
               1);
}

// Purpose: Check the production hex writer over every field width and unsigned boundary.
// Inputs: Fixed literal oracles, powers of two and their neighbors, and 65,536 deterministic 32-bit values.
// Outputs: Requires exactly eight uppercase ASCII bytes matching a separately constructed nibble oracle.
TEST_CASE(cpio_numeric_fields_have_exact_full_range_encoding) {
    for (const auto& [value, expected] :
         std::array<std::pair<std::uint32_t, std::string_view>, 7>{{{0U, "00000000"},
                                                                    {15U, "0000000F"},
                                                                    {16U, "00000010"},
                                                                    {0xABCDEFU, "00ABCDEF"},
                                                                    {0x12345678U, "12345678"},
                                                                    {0x80000000U, "80000000"},
                                                                    {0xFFFFFFFFU, "FFFFFFFF"}}}) {
        const auto encoded = flitzzip::detail::encode_cpio_hex_field(value);
        REQUIRE_EQ(std::string_view(encoded.data(), encoded.size()), expected);
    }
    // Purpose: Compare independent encoders; inputs: full-width integer; outputs: requires byte identity.
    auto check_value = [](std::uint32_t value) {
        std::string reference;
        append_test_cpio_hex(reference, value);
        const auto encoded = flitzzip::detail::encode_cpio_hex_field(value);
        REQUIRE_EQ(std::string_view(encoded.data(), encoded.size()), std::string_view(reference));
    };
    for (unsigned bit = 0; bit < 32U; ++bit) {
        const auto value = std::uint32_t{1} << bit;
        check_value(value - 1U);
        check_value(value);
        check_value(value + 1U);
    }
    std::uint32_t value = 0x67452301U;
    for (std::size_t i = 0; i < 65536U; ++i) {
        value = value * 1664525U + 1013904223U;
        check_value(value);
    }
}

// Purpose: Use the same explicit legacy decoder in seekable CPIO and both CPIO.GZ passes.
// Inputs: Independently encoded ANSI names with padding and a following ASCII entry.
// Outputs: Requires exact native names and contents from both extraction routes.
TEST_CASE(cpio_legacy_member_names_both_passes) {
    const auto root = test_temp_dir("cpio-legacy-members");
    const auto [raw, expected] = test_legacy_archive_name();
    const auto archive = root / "fixture.cpio";
    {
        std::ofstream stream(archive, std::ios::binary);
        write_cpio_entry(stream, "070701", raw, kTestCpioRegularMode, 1, "legacy", 0);
        write_cpio_entry(stream, "070701", "sibling.txt", kTestCpioRegularMode, 1, "next payload", 0);
        write_cpio_trailer(stream);
    }
    const auto gzip = root / "fixture.cpio.gz";
    (void)flitzzip::compress_gzip_file({archive}, gzip);
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_TRUE(verify != nullptr);
    REQUIRE_EQ(verify(gzip, {.name_encoding = flitzzip::ArchivePathEncoding::HostCodePage}, {}).entries, 2U);
    for (const bool compressed : {false, true}) {
        const auto output = root / (compressed ? "gzip" : "plain");
        const auto stats =
            compressed
                ? flitzzip::extract_cpio_gzip(gzip, output, false, {}, flitzzip::ArchivePathEncoding::HostCodePage)
                : flitzzip::extract_cpio(archive, output, false, {}, flitzzip::ArchivePathEncoding::HostCodePage);
        REQUIRE_EQ(stats.entries, 2U);
        REQUIRE_EQ(read_text_file(output / expected), "legacy");
        REQUIRE_EQ(read_text_file(output / "sibling.txt"), "next payload");
        REQUIRE_EQ(count_regular_files(output), 2U);
        if (!compressed) {
            flitzzip_test::export_compat_fixture(archive, output);
        }
    }
}

// Purpose: Reject invalid UTF-8 in the validation pass before any CPIO entry is published.
// Inputs: Plain and Gzip CPIO containing a valid member followed by malformed name bytes.
// Outputs: Requires ArchiveError and no destination creation in either route.
TEST_CASE(cpio_invalid_member_encoding_prevents_all_output) {
    const auto root = test_temp_dir("cpio-invalid-name-encoding");
    const auto archive = root / "fixture.cpio";
    {
        std::ofstream stream(archive, std::ios::binary);
        write_cpio_entry(stream, "070701", "valid.txt", kTestCpioRegularMode, 1, "valid", 0);
        write_cpio_entry(stream, "070701", "\xed\xa0\x80.txt", kTestCpioRegularMode, 1, "invalid", 0);
        write_cpio_trailer(stream);
    }
    const auto gzip = root / "fixture.cpio.gz";
    (void)flitzzip::compress_gzip_file({archive}, gzip);
    for (const bool compressed : {false, true}) {
        const auto output = root / (compressed ? "gzip" : "plain");
        bool rejected = false;
        try {
            if (compressed) {
                (void)flitzzip::extract_cpio_gzip(gzip, output, false);
            } else {
                (void)flitzzip::extract_cpio(archive, output, false);
            }
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_TRUE(!std::filesystem::exists(output));
    }
}

// Purpose: Verify native `.cpio` compatibility roundtrip for files and directories.
// Inputs: A temporary source tree compressed through the CPIO adapter.
// Outputs: Throws if extraction fails, format detection is wrong, or restored contents differ.
TEST_CASE(cpio_roundtrip_extracts_files_and_directories) {
    const auto root = test_temp_dir("cpio-roundtrip");
    const auto input = root / "input";
    std::filesystem::create_directories(input / "dir");
    {
        std::ofstream(input / "dir" / "hello.txt") << "hello from cpio\n";
        std::ofstream(input / "root.txt") << "root file\n";
    }

    const auto archive = root / "sample.cpio";
    const auto compress_stats = flitzzip::compress_cpio({input}, archive);
    REQUIRE_TRUE(compress_stats.entries >= 3);
    REQUIRE_TRUE(compress_stats.output_bytes > compress_stats.input_bytes);
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Cpio);

    const auto output = root / "output";
    const auto extract_stats = flitzzip::extract_cpio(archive, output, false);
    REQUIRE_EQ(extract_stats.output_bytes, compress_stats.input_bytes);
    REQUIRE_EQ(read_text_file(output / "input" / "dir" / "hello.txt"), read_text_file(input / "dir" / "hello.txt"));
    REQUIRE_EQ(read_text_file(output / "input" / "root.txt"), read_text_file(input / "root.txt"));
}

// Purpose: Verify `.cpgz` roundtrip through the Gzip-filtered CPIO stream path.
// Inputs: A temporary source tree compressed with the CPIO.GZ adapter.
// Outputs: Throws if detection, extraction, statistics, or restored contents are wrong.
TEST_CASE(cpio_gzip_roundtrip_extracts_files_and_directories) {
    const auto root = test_temp_dir("cpio-gzip-roundtrip");
    const auto input = root / "input";
    std::filesystem::create_directories(input / "dir");
    {
        std::ofstream(input / "dir" / "hello.txt") << "hello from cpgz\n";
        std::ofstream(input / "root.txt") << "compressed cpio\n";
    }

    const auto archive = root / "sample.cpgz";
    const auto compress_stats = flitzzip::compress_cpio_gzip({input}, archive);
    REQUIRE_TRUE(compress_stats.entries >= 3);
    REQUIRE_TRUE(compress_stats.output_bytes > 0);
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::CpioGzip);

    const auto output = root / "output";
    const auto extract_stats = flitzzip::extract_cpio_gzip(archive, output, false);
    REQUIRE_EQ(extract_stats.output_bytes, compress_stats.input_bytes);
    REQUIRE_EQ(read_text_file(output / "input" / "dir" / "hello.txt"), read_text_file(input / "dir" / "hello.txt"));
    REQUIRE_EQ(read_text_file(output / "input" / "root.txt"), read_text_file(input / "root.txt"));
}

// Purpose: Verify CPIO extraction rejects traversal metadata during the validation pass.
// Inputs: A handcrafted CPIO archive containing `../escape.txt`.
// Outputs: Throws if extraction accepts the unsafe path or writes any output.
TEST_CASE(cpio_extraction_rejects_traversal_before_output) {
    const auto root = test_temp_dir("cpio-traversal");
    const auto archive = root / "bad.cpio";
    write_one_entry_cpio(archive, "070701", "../escape.txt", kTestCpioRegularMode, 1, "bad", 0);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio(archive, root / "out", false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify CPIO.GZ extraction rejects traversal metadata during the decompressed validation pass.
// Inputs: A handcrafted unsafe CPIO stream wrapped in a valid Gzip member.
// Outputs: Throws if extraction accepts the unsafe path or writes any output.
TEST_CASE(cpio_gzip_extraction_rejects_traversal_before_output) {
    const auto root = test_temp_dir("cpio-gzip-traversal");
    const auto plain = root / "bad.cpio";
    const auto archive = root / "bad.cpgz";
    write_one_entry_cpio(plain, "070701", "../escape.txt", kTestCpioRegularMode, 1, "bad", 0);
    (void)flitzzip::compress_gzip_file(plain, archive);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio_gzip(archive, root / "out", false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Preserve logical CPIO names and refuse ambiguous file or implicit-directory aliases before publication.
// Inputs: Independent stored entries, both seekable and Gzip readers, and a single significant leading-space name.
// Outputs: Both verification routes retain the original inventory; restoration preserves absent roots and caller data.
TEST_CASE(cpio_materialization_aliases_preserve_inventory_and_prevent_output) {
    const auto root = test_temp_dir("cpio-materialization-aliases");
    const std::array<std::array<std::string_view, 2>, 2> names{{
        {"payload.txt", " payload.txt"},
        {"folder/a.txt", " folder/b.txt"},
    }};
    for (std::size_t index = 0; index < names.size(); ++index) {
        const auto plain = root / ("pair-" + std::to_string(index) + ".cpio");
        {
            std::ofstream stream(plain, std::ios::binary);
            write_cpio_entry(stream, "070701", names[index][0], kTestCpioRegularMode, 1, "first", 0);
            write_cpio_entry(stream, "070701", names[index][1], kTestCpioRegularMode, 1, "second", 0);
            write_cpio_trailer(stream);
        }
        const auto gzip = root / ("pair-" + std::to_string(index) + ".cpio.gz");
        (void)flitzzip::compress_gzip_file(plain, gzip);
        for (const bool compressed : {false, true}) {
            const auto& archive = compressed ? gzip : plain;
            const auto encoding = flitzzip::ArchivePathEncoding::Utf8;
            const auto inventory = flitzzip::inspect_cpio(archive, compressed, encoding);
            REQUIRE_EQ(inventory.members.size(), 2U);
            REQUIRE_EQ(inventory.members[0].path, names[index][0]);
            REQUIRE_EQ(inventory.members[1].path, names[index][1]);
            const auto verified =
                compressed ? flitzzip::verify_cpio_gzip(archive, encoding) : flitzzip::verify_cpio(archive, encoding);
            REQUIRE_EQ(verified.entries, 2U);
            REQUIRE_EQ(verified.output_bytes, 11U);
            const auto prefix = std::string(compressed ? "gzip-" : "plain-") + std::to_string(index);
            const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
                bool alias = false;
                try {
                    flitzzip::extract_with_publication_context(
                        {.destination = output, .validate_before_publish = staged},
                        [&](const flitzzip::ExtractionDestination& target) {
                            if (compressed) {
                                (void)flitzzip::extract_cpio_gzip_in_context(archive, target, {}, encoding);
                            } else {
                                (void)flitzzip::extract_cpio_in_context(archive, target, {}, encoding);
                            }
                        });
                } catch (const flitzzip::SecurityError& error) {
                    alias = std::string_view(error.what()).find("ambiguous Windows leading-space aliases") !=
                            std::string_view::npos;
                }
                REQUIRE_TRUE(alias);
            };
            const auto absent = root / (prefix + "-absent");
            require_refusal(absent, false);
            REQUIRE_TRUE(!std::filesystem::exists(absent));
            for (const bool staged : {false, true}) {
                const auto output = root / (prefix + (staged ? "-staged" : "-direct"));
                std::filesystem::create_directories(output);
                const auto sentinel = output / "existing.txt";
                std::ofstream(sentinel) << "retain";
                require_refusal(output, staged);
                REQUIRE_EQ(read_text_file(sentinel), "retain");
                REQUIRE_EQ(
                    std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                    1);
                REQUIRE_EQ(std::filesystem::directory_iterator(output)->path(), sentinel);
            }
        }
    }

    const auto plain = root / "single.cpio";
    write_one_entry_cpio(plain, "070701", " leading.txt", kTestCpioRegularMode, 1, "single", 0);
    const auto gzip = root / "single.cpio.gz";
    (void)flitzzip::compress_gzip_file(plain, gzip);
    for (const bool compressed : {false, true}) {
        const auto output = root / (compressed ? "positive-gzip" : "positive-plain");
        const auto result = compressed ? flitzzip::extract_cpio_gzip(gzip, output, false)
                                       : flitzzip::extract_cpio(plain, output, false);
        REQUIRE_EQ(result.entries, 1U);
        const auto entry = std::filesystem::directory_iterator(output)->path();
        REQUIRE_EQ(entry.filename().string(), " leading.txt");
        REQUIRE_EQ(read_text_file(entry), "single");
        REQUIRE_EQ(count_regular_files(output), 1U);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify CPIO extraction rejects links and special files instead of creating host filesystem objects.
// Inputs: A handcrafted CPIO archive with a symbolic-link mode entry.
// Outputs: Throws `SecurityError` before any target is created.
TEST_CASE(cpio_extraction_rejects_special_entries) {
    const auto root = test_temp_dir("cpio-special");
    const auto archive = root / "special.cpio";
    write_one_entry_cpio(archive, "070701", "link", kTestCpioSymlinkMode, 1, "target", 0);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio(archive, root / "out", false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify CPIO extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A CPIO file entry and a preexisting output file of the same name.
// Outputs: Throws if extraction overwrites while `overwrite` is false.
TEST_CASE(cpio_extraction_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("cpio-overwrite");
    const auto archive = root / "overwrite.cpio";
    write_one_entry_cpio(archive, "070701", "file.txt", kTestCpioRegularMode, 1, "new", 0);
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    std::ofstream(output / "file.txt") << "old";

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio(archive, output, false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "old");
}

// Purpose: Verify CPIO.GZ extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A compressed CPIO file entry and a preexisting output file of the same name.
// Outputs: Throws if extraction overwrites while `overwrite` is false.
TEST_CASE(cpio_gzip_extraction_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("cpio-gzip-overwrite");
    const auto plain = root / "overwrite.cpio";
    const auto archive = root / "overwrite.cpgz";
    write_one_entry_cpio(plain, "070701", "file.txt", kTestCpioRegularMode, 1, "new", 0);
    (void)flitzzip::compress_gzip_file(plain, archive);
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    std::ofstream(output / "file.txt") << "old";

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio_gzip(archive, output, false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "old");
}

// Purpose: Preserve overwrite diagnostics when a CPIO destination cannot use the host ANSI code page.
// Inputs: Plain and Gzip CPIO fixtures, an ASCII member, and a noncanonical supplementary Unicode destination.
// Outputs: Requires exact UTF-8 diagnostics, unchanged refused output, and successful explicit replacement.
TEST_CASE(cpio_unicode_destination_preserves_overwrite_diagnostic) {
    const auto root = test_temp_dir("cpio-unicode-diagnostic");
    const auto plain = root / "fixture.cpio";
    const auto compressed = root / "fixture.cpio.gz";
    write_one_entry_cpio(plain, "070701", "file.txt", kTestCpioRegularMode, 1, "new", 0);
    (void)flitzzip::compress_gzip_file(plain, compressed);
    for (const bool gzip : {false, true}) {
        const auto output = root / (gzip ? "gzip" : "plain") / L"\u65e5\u672c-\U0001f680" / ".";
        const auto fixture_output = std::filesystem::path(flitzzip::windows_api_path(output));
        const auto target = fixture_output / "file.txt";
        std::filesystem::create_directories(fixture_output);
        std::ofstream(target, std::ios::binary) << "old";
        const auto expected_path = (std::filesystem::weakly_canonical(fixture_output) / target.filename()).u8string();
        const std::string expected(reinterpret_cast<const char*>(expected_path.data()), expected_path.size());
        const auto extract = [&](bool overwrite) {
            return gzip ? flitzzip::extract_cpio_gzip(compressed, output, overwrite)
                        : flitzzip::extract_cpio(plain, output, overwrite);
        };
        bool rejected = false;
        try {
            (void)extract(false);
        } catch (const flitzzip::SecurityError& error) {
            const std::string message = error.what();
            REQUIRE_TRUE(message.find("refusing to overwrite") != std::string::npos);
            if (message.find(expected) == std::string::npos) {
                throw std::runtime_error("overwrite diagnostic path mismatch; expected " + expected + "; got " +
                                         message);
            }
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(read_text_file(target), "old");
        REQUIRE_EQ(count_regular_files(fixture_output), 1U);
        REQUIRE_EQ(extract(true).output_bytes, 3U);
        REQUIRE_EQ(read_text_file(target), "new");
        REQUIRE_EQ(count_regular_files(fixture_output), 1U);
    }
}

// Purpose: Preserve Unicode member names through both plain and compressed CPIO creation/extraction.
// Inputs: A nested Unicode file and empty directory serialized by the production writers.
// Outputs: Requires exact paths and payloads without additional files or garbled directory names.
TEST_CASE(cpio_unicode_member_names_roundtrip) {
    const auto root = test_temp_dir("cpio-unicode-members");
    const auto source = root / "source";
    const auto relative = std::filesystem::path(L"\u65e5\u672c") / L"\U0001f680.txt";
    const auto empty = std::filesystem::path(L"\u03b1-empty");
    std::filesystem::create_directories(source / relative.parent_path());
    std::filesystem::create_directories(source / empty);
    std::ofstream(source / relative, std::ios::binary) << "unicode payload";
    for (const bool gzip : {false, true}) {
        const auto archive = root / (gzip ? "fixture.cpio.gz" : "fixture.cpio");
        const auto output = root / (gzip ? "gzip" : "plain");
        if (gzip) {
            (void)flitzzip::compress_cpio_gzip({source}, archive);
            (void)flitzzip::extract_cpio_gzip(archive, output, false);
        } else {
            (void)flitzzip::compress_cpio({source}, archive);
            (void)flitzzip::extract_cpio(archive, output, false);
        }
        REQUIRE_EQ(read_text_file(output / "source" / relative), "unicode payload");
        REQUIRE_TRUE(std::filesystem::is_empty(output / "source" / empty));
        REQUIRE_EQ(count_regular_files(output), 1U);
    }
}

// Purpose: Verify CRC-format CPIO archives extract when their payload checksum is correct.
// Inputs: A handcrafted `070702` CPIO entry with a valid checksum.
// Outputs: Throws if extraction fails or restored contents differ.
TEST_CASE(cpio_crc_format_extracts_when_checksum_matches) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("cpio-crc-ok")};
    const auto& root = cleanup.path;
    const auto plain = root / "good-crc.cpio";
    const auto wrapped = root / "good-crc.cpgz";
    std::string large(2U * 65536U + 17U, '\0');
    for (std::size_t index = 0; index < large.size(); ++index) {
        large[index] = static_cast<char>(index & 255U);
    }
    REQUIRE_EQ(cpio_payload_sum(large), 16711816U);
    std::size_t index = 0;
    for (const auto& payload : {std::string{}, std::string("payload"), large}) {
        write_one_entry_cpio(plain, "070702", "payload.txt", kTestCpioRegularMode, 1, payload,
                             cpio_payload_sum(payload));
        (void)flitzzip::compress_gzip_file(plain, wrapped);
        for (const bool compressed : {false, true}) {
            const auto output = root / (std::to_string(index) + (compressed ? "-gzip" : "-plain"));
            const auto& archive = compressed ? wrapped : plain;
            const auto inventory = flitzzip::inspect_cpio(archive, compressed, flitzzip::ArchivePathEncoding::Utf8);
            REQUIRE_EQ(inventory.archive_bytes, std::filesystem::file_size(archive));
            REQUIRE_EQ(inventory.members.size(), 1U);
            REQUIRE_EQ(inventory.members.front().path, "payload.txt");
            REQUIRE_EQ(inventory.members.front().size, payload.size());
            REQUIRE_EQ(inventory.declared_output_bytes, payload.size());
            REQUIRE_EQ(inventory.checked_member_payloads, 1U);
            REQUIRE_EQ(inventory.compression_stream_validated, compressed);
            REQUIRE_TRUE(!std::filesystem::exists(output));
            const auto stats = compressed ? flitzzip::extract_cpio_gzip(wrapped, output, false)
                                          : flitzzip::extract_cpio(plain, output, false);
            REQUIRE_EQ(stats.output_bytes, payload.size());
            REQUIRE_EQ(read_text_file(output / "payload.txt"), payload);
        }
        ++index;
    }
}

// Purpose: Preserve small admitted CRC records and embedded-tail framing after early cumulative output admission.
// Inputs: A regular CRC payload, an empty regular CRC member, a directory and an exact nonaligned container prefix.
// Outputs: Both plain and tail readers retain the same inventory and restore only the intended bytes.
TEST_CASE(cpio_early_output_admission_preserves_crc_and_embedded_tail) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("cpio-output-admission")};
    const auto& root = cleanup.path;
    const auto plain = root / "plain.cpio";
    const auto tail = root / "container.bin";
    const auto write_entries = [](std::ofstream& output) {
        write_cpio_entry(output, "070702", "payload.txt", kTestCpioRegularMode, 1U, "abc", 294U);
        write_cpio_entry(output, "070702", "empty.txt", kTestCpioRegularMode, 1U, "", 0U);
        write_cpio_entry(output, "070702", "d", 0040755U, 1U, "", 0U);
        write_cpio_trailer(output);
    };
    {
        std::ofstream output(plain, std::ios::binary);
        write_entries(output);
        REQUIRE_TRUE(output.good());
    }
    {
        std::ofstream output(tail, std::ios::binary);
        constexpr std::string_view prefix = "prefix!";
        output.write(prefix.data(), static_cast<std::streamsize>(prefix.size()));
        write_entries(output);
        const std::array<char, 5> padding{};
        output.write(padding.data(), static_cast<std::streamsize>(padding.size()));
        REQUIRE_TRUE(output.good());
    }
    REQUIRE_EQ(std::filesystem::file_size(plain), 484U);
    REQUIRE_EQ(std::filesystem::file_size(tail), 496U);
    const auto plain_inventory = flitzzip::inspect_cpio(plain, false, flitzzip::ArchivePathEncoding::Utf8);
    const auto verified = flitzzip::verify_cpio(plain, flitzzip::ArchivePathEncoding::Utf8);
    REQUIRE_EQ(verified.output_bytes, 3U);
    REQUIRE_EQ(verified.entries, 3U);
    const auto source = flitzzip::pin_source_file(tail);
    const auto tail_inventory =
        flitzzip::inspect_cpio_payload_tail(source, 7U, flitzzip::ArchivePathEncoding::Utf8, {});
    for (const auto* inventory : {&plain_inventory, &tail_inventory}) {
        REQUIRE_EQ(inventory->members.size(), 3U);
        REQUIRE_EQ(inventory->declared_output_bytes, 3U);
        REQUIRE_EQ(inventory->checked_member_payloads, 2U);
        REQUIRE_EQ(inventory->members[0].path, "payload.txt");
        REQUIRE_EQ(inventory->members[0].size, 3U);
        REQUIRE_EQ(inventory->members[1].path, "empty.txt");
        REQUIRE_EQ(inventory->members[1].size, 0U);
        REQUIRE_EQ(inventory->members[2].path, "d");
        REQUIRE_TRUE(inventory->members[2].directory);
    }
    const auto plain_out = root / "plain-out";
    const auto tail_out = root / "tail-out";
    const auto plain_stats = flitzzip::extract_cpio(plain, plain_out, false);
    const auto tail_stats =
        flitzzip::extract_cpio_payload_tail(source, 7U, tail_out, false, {}, flitzzip::ArchivePathEncoding::Utf8);
    REQUIRE_EQ(plain_stats.output_bytes, 3U);
    REQUIRE_EQ(tail_stats.output_bytes, 3U);
    REQUIRE_EQ(plain_stats.entries, 3U);
    REQUIRE_EQ(tail_stats.entries, 3U);
    for (const auto& destination : {plain_out, tail_out}) {
        REQUIRE_EQ(read_text_file(destination / "payload.txt"), "abc");
        REQUIRE_EQ(std::filesystem::file_size(destination / "empty.txt"), 0U);
        REQUIRE_TRUE(std::filesystem::is_directory(destination / "d"));
        REQUIRE_EQ(count_regular_files(destination), 2U);
    }
}

// Purpose: Verify CRC-format CPIO archives fail closed when the payload checksum is wrong.
// Inputs: A handcrafted `070702` CPIO entry with an intentionally wrong checksum.
// Outputs: Throws before publishing any output file.
TEST_CASE(cpio_crc_format_rejects_checksum_mismatch_before_output) {
    const auto root = test_temp_dir("cpio-crc");
    const auto archive = root / "bad-crc.cpio";
    const std::string payload = "payload";
    write_one_entry_cpio(archive, "070702", "payload.txt", kTestCpioRegularMode, 1, payload,
                         cpio_payload_sum(payload) + 1U);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio(archive, root / "out", false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify CRC-format CPIO.GZ archives fail closed when the inner payload checksum is wrong.
// Inputs: A valid Gzip stream around a handcrafted `070702` CPIO entry with an intentionally wrong checksum.
// Outputs: Throws during validation before publishing any output file.
TEST_CASE(cpio_gzip_crc_format_rejects_checksum_mismatch_before_output) {
    const auto root = test_temp_dir("cpio-gzip-crc");
    const auto plain = root / "bad-crc.cpio";
    const auto archive = root / "bad-crc.cpgz";
    const std::string payload = "payload";
    write_one_entry_cpio(plain, "070702", "payload.txt", kTestCpioRegularMode, 1, payload,
                         cpio_payload_sum(payload) + 1U);
    (void)flitzzip::compress_gzip_file(plain, archive);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio_gzip(archive, root / "out", false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify Gzip trailer corruption in a CPIO.GZ archive does not publish output.
// Inputs: A valid compressed CPIO archive whose Gzip trailer CRC is corrupted.
// Outputs: Throws before the second extraction pass and leaves the destination empty.
TEST_CASE(cpio_gzip_rejects_gzip_crc_mismatch_before_output) {
    const auto root = test_temp_dir("cpio-gzip-trailer-crc");
    const auto input = root / "input";
    std::filesystem::create_directories(input);
    std::ofstream(input / "payload.txt") << "payload";
    const auto archive = root / "payload.cpgz";
    (void)flitzzip::compress_cpio_gzip({input}, archive);

    auto bytes = read_binary_file(archive);
    REQUIRE_TRUE(bytes.size() > 18U);
    bytes[bytes.size() - 8U] ^= 0xFFU;
    write_binary_file(archive, bytes);

    const auto output = root / "out";
    bool inspection_rejected = false;
    try {
        (void)flitzzip::inspect_cpio(archive, true, flitzzip::ArchivePathEncoding::Utf8);
    } catch (const flitzzip::ArchiveError& error) {
        inspection_rejected =
            std::string_view(error.what()).find("Gzip CRC32 verification failed") != std::string_view::npos;
    }
    REQUIRE_TRUE(inspection_rejected);
    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cpio_gzip(archive, output, false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
}

namespace {

// Purpose: Check identical fail-closed behavior in the seekable and two-pass CPIO readers.
// Inputs: Owned root and independently constructed malformed CPIO bytes. Outputs: Both readers preserve the sentinel.
void require_cpio_bytes_rejected(const std::filesystem::path& root, const std::vector<unsigned char>& bytes) {
    const auto plain = root / "mutation.cpio";
    const auto compressed = root / "mutation.cpio.gz";
    const auto destination = root / "out";
    std::filesystem::create_directories(destination);
    {
        std::ofstream sentinel(destination / "payload.txt", std::ios::binary);
        sentinel.exceptions(std::ios::badbit | std::ios::failbit);
        sentinel << "original";
    }
    write_binary_file(plain, bytes);
    {
        flitzzip::GzipOutputStream output(compressed, 1);
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        output.close();
    }
    for (const bool gzip : {false, true}) {
        bool rejected = false;
        try {
            if (gzip) {
                (void)flitzzip::extract_cpio_gzip(compressed, destination, true);
            } else {
                (void)flitzzip::extract_cpio(plain, destination, true);
            }
        } catch (const flitzzip::Error&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(read_text_file(destination / "payload.txt"), "original");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
    }
}

}  // namespace

// Purpose: Detect successful EOF before any required CPIO header, filename, payload or alignment byte.
// Inputs: Every strict prefix of a complete independently constructed one-file archive.
// Outputs: Both plain and compressed readers reject every prefix without replacing existing bytes.
TEST_CASE(cpio_all_truncation_boundaries_preserve_destination) {
    const auto root = test_temp_dir("cpio-all-truncations");
    const auto archive = root / "complete.cpio";
    write_one_entry_cpio(archive, "070701", "payload.txt", kTestCpioRegularMode, 1, "abc", 0);
    const auto complete = read_binary_file(archive);
    REQUIRE_TRUE(complete.size() < 1024U);
    for (std::size_t cut = 0; cut < complete.size(); ++cut) {
        try {
            require_cpio_bytes_rejected(root, {complete.begin(), complete.begin() + static_cast<std::ptrdiff_t>(cut)});
        } catch (const std::exception& error) {
            throw std::runtime_error("CPIO truncation at " + std::to_string(cut) + ": " + error.what());
        }
    }
    const auto valid = root / "valid";
    REQUIRE_EQ(flitzzip::extract_cpio(archive, valid, false).output_bytes, 3U);
    REQUIRE_EQ(read_text_file(valid / "payload.txt"), "abc");
    std::filesystem::remove_all(root);
}

// Purpose: Validate CPIO fields independently of payload checksum and reject invalid record types/shape.
// Inputs: Exact mutations of parsed numeric fields, name terminator, hard links, directory payload and trailer size.
// Outputs: Both reader paths reject before publication; valid lowercase hex and CRC data remain readable.
TEST_CASE(cpio_metadata_mutation_matrix_covers_both_readers) {
    const auto root = test_temp_dir("cpio-metadata-mutations");
    const auto archive = root / "complete.cpio";
    write_one_entry_cpio(archive, "070702", "payload.txt", kTestCpioRegularMode, 1, "abc", 294);
    const auto original = read_binary_file(archive);
    for (const std::size_t offset : {0U, 6U, 14U, 38U, 54U, 94U, 102U, 121U}) {
        auto changed = original;
        changed[offset] = '!';
        require_cpio_bytes_rejected(root, changed);
    }
    for (const std::string_view name_size : {"00000000", "FFFFFFFF"}) {
        auto changed = original;
        std::copy(name_size.begin(), name_size.end(), changed.begin() + 94);
        require_cpio_bytes_rejected(root, changed);
    }
    for (const auto& [mode, links] :
         std::array<std::pair<std::uint32_t, std::uint32_t>, 2>{{{0040000U, 1U}, {kTestCpioRegularMode, 2U}}}) {
        write_one_entry_cpio(archive, "070701", "payload.txt", mode, links, "abc", 0);
        require_cpio_bytes_rejected(root, read_binary_file(archive));
    }
    {
        std::ofstream output(archive, std::ios::binary | std::ios::trunc);
        write_cpio_entry(output, "070701", "TRAILER!!!", 0, 1, "x", 0);
    }
    require_cpio_bytes_rejected(root, read_binary_file(archive));
    write_one_entry_cpio(archive, "070702", "payload.txt", kTestCpioRegularMode, 1, "z", 122);
    auto lowercase = read_binary_file(archive);
    for (std::size_t index = 6; index < 110; ++index) {
        if (lowercase[index] >= 'A' && lowercase[index] <= 'F') {
            lowercase[index] = static_cast<unsigned char>(lowercase[index] + ('a' - 'A'));
        }
    }
    write_binary_file(archive, lowercase);
    const auto compressed = root / "complete.cpio.gz";
    (void)flitzzip::compress_gzip_file(archive, compressed);
    REQUIRE_EQ(flitzzip::extract_cpio(archive, root / "out", true).output_bytes, 1U);
    REQUIRE_EQ(flitzzip::extract_cpio_gzip(compressed, root / "out", true).output_bytes, 1U);
    REQUIRE_EQ(read_text_file(root / "out" / "payload.txt"), "z");
    std::filesystem::remove_all(root);
}

TEST_CASE(cpio_write_verification_precedes_replacement) {
    for (const auto format : {flitzzip::ArchiveFormat::Cpio, flitzzip::ArchiveFormat::CpioGzip}) {
        const auto create = [format](const std::vector<std::filesystem::path>& sources,
                                     const std::filesystem::path& output, const flitzzip::CompressOptions& options,
                                     const flitzzip::ProgressCallback& progress) {
            return flitzzip::create_cpio_as(format, sources, output, options, progress);
        };
        const auto extract = [format](const auto& archive, const auto& output) {
            if (format == flitzzip::ArchiveFormat::CpioGzip) {
                return flitzzip::extract_cpio_gzip(archive, output, false);
            }
            return flitzzip::extract_cpio(archive, output, false);
        };
        flitzzip_test::require_container_write_readback("cpio-checked-write", 4U, create, extract);
    }
}

// Purpose: Check exact CPIO modification times in both publication modes and both transports.
// Inputs: Independently authored CRC records with epoch and unsigned dates plus late explicit directories.
// Outputs: Restores the archived dates and payloads, and honors overwrite policy for existing explicit directories.
TEST_CASE(cpio_restore_preserves_unsigned_modification_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("cpio-unsigned-times");
    const auto plain = root / "input.cpio";
    constexpr auto directory_mode = 0040755U;
    {
        std::ofstream output(plain, std::ios::binary);
        write_cpio_entry(output, "070702", "tree/end.txt", kTestCpioRegularMode, 1, "abc", 294, 0xFFFFFFFFU);
        write_cpio_entry(output, "070702", "tree/epoch", kTestCpioRegularMode, 1, "", 0);
        write_cpio_entry(output, "070701", "tree/empty", directory_mode, 1, "", 0, 0x80000000U);
        write_cpio_entry(output, "070701", "tree", directory_mode, 1, "", 0, 1577836800U);
        write_cpio_trailer(output);
    }
    const auto wrapped = root / "input.cpio.gz";
    (void)flitzzip::compress_gzip_file(plain, wrapped);
    const auto date = [](std::uint64_t time) { return flitzzip_test::filesystem_time(sys_seconds{seconds{time}}); };
    for (const bool wrapped_input : {false, true}) {
        const auto format = wrapped_input ? flitzzip::ArchiveFormat::CpioGzip : flitzzip::ArchiveFormat::Cpio;
        for (const bool staged : {false, true}) {
            const auto destination = root / (std::to_string(wrapped_input) + std::to_string(staged));
            const auto existing = destination / "tree" / "empty";
            std::filesystem::create_directories(existing);
            const auto original = date(631152000);
            std::filesystem::last_write_time(existing, original);
            const auto extract = [&](bool overwrite) {
                flitzzip::extract_with_publication_context(
                    {.destination = destination, .overwrite = overwrite, .validate_before_publish = staged},
                    [&](const flitzzip::ExtractionDestination& target) {
                        const auto stats = flitzzip::extract_archive_as(
                            format, wrapped_input ? wrapped : plain, target.directory,
                            {.native = {.overwrite = target.overwrite}, .staging = target.staging});
                        REQUIRE_EQ(stats.output_bytes, 3U);
                    });
            };
            extract(false);
            REQUIRE_EQ(std::filesystem::last_write_time(existing), original);
            extract(true);
            REQUIRE_EQ(std::filesystem::last_write_time(existing), date(0x80000000ULL));
            REQUIRE_EQ(std::filesystem::last_write_time(destination / "tree" / "end.txt"), date(0xFFFFFFFFULL));
            REQUIRE_EQ(std::filesystem::last_write_time(destination / "tree" / "epoch"), date(0));
            REQUIRE_EQ(std::filesystem::last_write_time(destination / "tree"), date(1577836800));
            REQUIRE_EQ(read_text_file(destination / "tree" / "end.txt"), "abc");
            REQUIRE_TRUE(read_text_file(destination / "tree" / "epoch").empty());
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify that CPIO creation snapshots source timestamps before reserving output.
// Inputs: One tree with an unsigned endpoint date, a pre-epoch file, and distinct explicit directory dates.
// Outputs: Both transports preserve representable dates and payloads and use the epoch fallback outside the range.
TEST_CASE(cpio_creation_snapshots_representable_modification_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("cpio-source-times");
    const auto source = root / "tree";
    std::filesystem::create_directories(source / "empty");
    std::ofstream(source / "endpoint") << "last CPIO second";
    std::ofstream(source / "early") << "before epoch";
    const auto date = [](std::int64_t time) { return flitzzip_test::filesystem_time(sys_seconds{seconds{time}}); };
    std::filesystem::last_write_time(source / "endpoint", date(0xFFFFFFFFLL));
    std::filesystem::last_write_time(source / "early", date(-1));
    std::filesystem::last_write_time(source / "empty", date(1672531200));
    for (const bool wrapped : {false, true}) {
        const auto name = wrapped ? "archive.cpio.gz" : "archive.cpio";
        const auto archive = source / name;
        const auto format = wrapped ? flitzzip::ArchiveFormat::CpioGzip : flitzzip::ArchiveFormat::Cpio;
        std::filesystem::last_write_time(source, date(1577836800));
        const auto stats = flitzzip::create_cpio_as(format, {source}, archive, {.verify_after_write = true});
        REQUIRE_EQ(stats.entries, 4U);
        const auto destination = root / (wrapped ? "wrapped" : "plain");
        (void)flitzzip::extract_archive_as(format, archive, destination, {});
        const auto restored = destination / "tree";
        REQUIRE_EQ(std::filesystem::last_write_time(restored), date(1577836800));
        REQUIRE_EQ(std::filesystem::last_write_time(restored / "empty"), date(1672531200));
        REQUIRE_EQ(std::filesystem::last_write_time(restored / "endpoint"), date(0xFFFFFFFFLL));
        REQUIRE_EQ(std::filesystem::last_write_time(restored / "early"), date(0));
        REQUIRE_EQ(read_text_file(restored / "endpoint"), "last CPIO second");
        REQUIRE_EQ(read_text_file(restored / "early"), "before epoch");
        REQUIRE_TRUE(std::filesystem::remove(archive));
    }
    std::filesystem::remove_all(root);
}

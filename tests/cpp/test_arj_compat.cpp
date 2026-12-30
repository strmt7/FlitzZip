#include "test_compat_fixture.hpp"
#include "test_archive_time.hpp"
#include "test_util.hpp"
#include "test_source_session.hpp"
#include "test_stream_progress.hpp"

#include "arj/arj_adapter.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/checksum.hpp"
#include "core/file_publish.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"
#include "core/windows_handle.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct ArjFixtureEntry {
    std::string name;
    std::vector<unsigned char> payload;
    std::uint8_t method = 0;
    std::uint8_t file_type = 0;
    std::optional<std::uint32_t> crc_override;
    std::uint32_t dos_timestamp = 0;
};

// Purpose: Append one little-endian 16-bit fixture field.
// Inputs: `bytes` is the mutable ARJ fixture and `value` is the unsigned field value.
// Outputs: Appends two bytes.
void append_le16(std::vector<unsigned char>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
}

// Purpose: Append one little-endian 32-bit fixture field.
// Inputs: `bytes` is the mutable ARJ fixture and `value` is the unsigned field value.
// Outputs: Appends four bytes.
void append_le32(std::vector<unsigned char>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 24U) & 0xFFU));
}

// Purpose: Append one NUL-terminated ASCII ARJ fixture string.
// Inputs: `bytes` is the mutable ARJ header and `value` is the raw fixture text.
// Outputs: Appends `value` plus one NUL byte.
void append_c_string(std::vector<unsigned char>& bytes, const std::string& value) {
    bytes.insert(bytes.end(), value.begin(), value.end());
    bytes.push_back(0);
}

// Purpose: Compute CRC-32 over fixture bytes.
// Inputs: `bytes` is the fixture payload.
// Outputs: Returns the finalized CRC-32 value.
std::uint32_t fixture_crc32(std::span<const unsigned char> bytes) {
    return flitzzip::crc32(std::as_bytes(bytes));
}

// Purpose: Append an ARJ basic header with a zero extended-header terminator.
// Inputs: `archive` is the mutable archive and `header` contains bytes from first-header-size through comment NUL.
// Outputs: Appends header id, size, header bytes, header CRC, and zero extended-header size.
void append_arj_header(std::vector<unsigned char>& archive, const std::vector<unsigned char>& header) {
    archive.push_back(0x60);
    archive.push_back(0xEA);
    append_le16(archive, static_cast<std::uint16_t>(header.size()));
    archive.insert(archive.end(), header.begin(), header.end());
    append_le32(archive, fixture_crc32(header));
    append_le16(archive, 0);
}

// Purpose: Append one independently checksummed ARJ extended header after a basic header.
// Inputs: `archive` ends with the basic header's zero extension marker; `extension` is exact test metadata.
// Outputs: Replaces that marker with one extension and a new terminator.
void append_arj_extension(std::vector<unsigned char>& archive, const std::vector<unsigned char>& extension,
                          std::optional<std::uint32_t> crc_override = std::nullopt) {
    archive.resize(archive.size() - 2U);
    append_le16(archive, static_cast<std::uint16_t>(extension.size()));
    archive.insert(archive.end(), extension.begin(), extension.end());
    append_le32(archive, crc_override.value_or(fixture_crc32(extension)));
    append_le16(archive, 0U);
}

// Purpose: Build one ARJ basic header for tests.
// Inputs: The member name, compression method, type, sizes, CRC and optional packed DOS modification time.
// Outputs: Returns a complete basic header payload for `append_arj_header`.
std::vector<unsigned char> make_arj_basic_header(const std::string& name, std::uint8_t method, std::uint8_t file_type,
                                                 std::uint32_t compressed_size, std::uint32_t original_size,
                                                 std::uint32_t crc, std::uint32_t dos_timestamp = 0) {
    std::vector<unsigned char> header;
    header.reserve(32U + name.size());
    header.push_back(30);
    header.push_back(3);
    header.push_back(1);
    header.push_back(0);
    header.push_back(0);
    header.push_back(method);
    header.push_back(file_type);
    header.push_back(0);
    append_le32(header, dos_timestamp);
    append_le32(header, compressed_size);
    append_le32(header, original_size);
    append_le32(header, crc);
    append_le16(header, 0);
    append_le16(header, 0x20);
    append_le16(header, 0);
    append_c_string(header, name);
    append_c_string(header, "");
    return header;
}

// Purpose: Write one byte vector to disk for ARJ fixtures.
// Inputs: `path` is the target file and `bytes` is the exact archive content.
// Outputs: Creates or replaces `path`.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// Purpose: Write one text file for overwrite and comparison checks.
// Inputs: `path` is the target file and `text` is the payload.
// Outputs: Creates or replaces `path`.
void write_text_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

// Purpose: Read one text file for equality assertions.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete file payload as a string.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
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

// Purpose: Build a minimal ARJ archive with one main header and supplied local entries.
// Inputs: `entries` are exact local-entry fixtures.
// Outputs: Returns ARJ bytes ending in the standard zero-size end marker.
std::vector<unsigned char> make_arj_archive(const std::vector<ArjFixtureEntry>& entries) {
    std::vector<unsigned char> archive;
    append_arj_header(archive, make_arj_basic_header("fixture.arj", 2, 2, 0, 0, 0));
    for (const auto& entry : entries) {
        const auto crc = entry.crc_override.value_or(fixture_crc32(entry.payload));
        const auto size = static_cast<std::uint32_t>(entry.payload.size());
        append_arj_header(archive, make_arj_basic_header(entry.name, entry.method, entry.file_type, size, size, crc,
                                                         entry.dos_timestamp));
        archive.insert(archive.end(), entry.payload.begin(), entry.payload.end());
    }
    archive.push_back(0x60);
    archive.push_back(0xEA);
    append_le16(archive, 0);
    return archive;
}

// Purpose: Build an ARJ archive around one caller-controlled local header.
// Inputs: `header` is exact local metadata and `payload` is appended without reconciling declared sizes.
// Outputs: Returns a standard main header, the supplied record, and an end marker.
std::vector<unsigned char> make_arj_archive_with_local_header(const std::vector<unsigned char>& header,
                                                              std::span<const unsigned char> payload = {}) {
    std::vector<unsigned char> archive;
    append_arj_header(archive, make_arj_basic_header("fixture.arj", 2, 2, 0, 0, 0));
    append_arj_header(archive, header);
    archive.insert(archive.end(), payload.begin(), payload.end());
    archive.push_back(0x60U);
    archive.push_back(0xEAU);
    append_le16(archive, 0U);
    return archive;
}

// Purpose: Require malformed ARJ bytes to fail before changing an existing destination.
// Inputs: Exact fixture bytes, isolated directory and expected stable diagnostic.
// Outputs: Preserves the sentinel as the only output file and requires the exact error.
void require_arj_archive_rejected(const std::vector<unsigned char>& bytes, const std::filesystem::path& root,
                                  std::string_view expected) {
    std::filesystem::create_directories(root);
    const auto archive = root / "input.arj";
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_binary_file(archive, bytes);
    write_text_file(output / "sentinel.txt", "retain");
    std::string diagnostic;
    try {
        (void)flitzzip::extract_arj(archive, output, true);
    } catch (const flitzzip::Error& error) {
        diagnostic = error.what();
    }
    REQUIRE_EQ(diagnostic, expected);
    REQUIRE_EQ(read_text_file(output / "sentinel.txt"), std::string("retain"));
    REQUIRE_EQ(count_regular_files(output), 1U);
}

void check_arj_extraction_cancellation(bool validation) {
    const auto root = test_temp_dir(validation ? "arj-validation-cancellation" : "arj-window-cancellation");
    const auto archive = root / "payload.arj";
    const auto expected = flitzzip_test::stream_cancellation_payload();
    write_binary_file(
        archive, make_arj_archive({ArjFixtureEntry{.name = "payload", .payload = {expected.begin(), expected.end()}}}));
    if (validation) {
        // Pass main/local header and extension checkpoints before cancelling
        // inside the large stored-payload CRC scan.
        flitzzip_test::require_validation_cancellation(archive, root / "out", "payload", expected,
                                                       &flitzzip::extract_arj, 7U);
    } else {
        flitzzip_test::require_stream_window_cancellation(archive, root / "out", "payload", expected,
                                                          &flitzzip::extract_arj);
    }
}

}  // namespace

// Purpose: Check that ARJ file and explicit directory times survive both publication modes.
// Inputs: A valid stored file followed by its parent directory's record and their distinct DOS times.
// Outputs: Restores the same bytes and local date choices in direct and staged extraction.
TEST_CASE(arj_restore_preserves_dos_modification_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("arj-dos-times");
    const auto archive = root / "input.arj";
    constexpr auto packed_date = ((62U << 9U) | (1U << 5U) | 1U) << 16U;
    write_binary_file(
        archive, make_arj_archive({{.name = "tree/file.txt", .payload = {'X'}, .dos_timestamp = packed_date + 1U},
                                   {.name = "tree", .payload = {}, .file_type = 3, .dos_timestamp = packed_date}}));
    std::tm local{};
    local.tm_year = 142;
    local.tm_mday = 1;
    local.tm_isdst = -1;
    const auto midnight = sys_seconds{seconds{std::mktime(&local)}};
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                   [&](const flitzzip::ExtractionDestination& target) {
                                                       (void)flitzzip::extract_arj_in_context(archive, target, {});
                                                   });
        const auto tree = output / "tree";
        REQUIRE_EQ(std::filesystem::last_write_time(tree), flitzzip_test::filesystem_time(midnight));
        REQUIRE_EQ(std::filesystem::last_write_time(tree / "file.txt"),
                   flitzzip_test::filesystem_time(midnight + seconds{2}));
        REQUIRE_EQ(read_text_file(tree / "file.txt"), "X");
    }
    std::filesystem::remove_all(root);
}

TEST_CASE(arj_extraction_validation_is_cancellable) {
    check_arj_extraction_cancellation(true);
}

TEST_CASE(arj_extraction_payload_windows_are_cancellable) {
    check_arj_extraction_cancellation(false);
}

// Purpose: Verify native ARJ extraction for stored file and directory entries.
// Inputs: A handcrafted ARJ fixture with method-0 regular files and one directory.
// Outputs: Throws if detection, extraction, directory creation, or payload restoration fails.
TEST_CASE(arj_extracts_stored_files_and_directories) {
    const auto root = test_temp_dir("arj-stored");
    const auto archive = root / "sample.arj";
    write_binary_file(archive, make_arj_archive({
                                   ArjFixtureEntry{.name = "nested", .file_type = 3},
                                   ArjFixtureEntry{.name = "nested/hello.txt", .payload = {'h', 'e', 'l', 'l', 'o'}},
                                   ArjFixtureEntry{.name = "root.txt", .payload = {'r', 'o', 'o', 't'}},
                               }));

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Arj);
    const auto info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Arj);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(!info.can_create);

    const auto output = root / "out";
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Arj);
    REQUIRE_TRUE(verify != nullptr);
    const auto verified = verify(archive, {}, {});
    REQUIRE_EQ(verified.entries, 3U);
    REQUIRE_EQ(verified.output_bytes, 9U);
    REQUIRE_EQ(verified.input_bytes, std::filesystem::file_size(archive));
    REQUIRE_TRUE(!std::filesystem::exists(output));
    const auto stats = flitzzip::extract_arj(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(3));
    REQUIRE_TRUE(std::filesystem::is_directory(output / "nested"));
    REQUIRE_EQ(read_text_file(output / "nested" / "hello.txt"), std::string("hello"));
    REQUIRE_EQ(read_text_file(output / "root.txt"), std::string("root"));
    flitzzip_test::export_compat_fixture(archive, output);
    std::filesystem::remove_all(root);
}

// Purpose: Reject ambiguous selected ARJ directory aliases before creating output or applying timestamps.
// Inputs: Separate directory records and stored files below each, plus a single leading-space member.
// Outputs: Complete verification succeeds; pair restoration refuses and the exact single name remains restorable.
TEST_CASE(arj_materialization_directory_aliases_preserve_verification_and_prevent_output) {
    const auto root = test_temp_dir("arj-materialization-aliases");
    const auto archive = root / "pair.arj";
    write_binary_file(archive, make_arj_archive({
                                   {.name = "dir", .payload = {}, .file_type = 3},
                                   {.name = "dir/a.txt", .payload = {'a'}},
                                   {.name = " dir", .payload = {}, .file_type = 3},
                                   {.name = " dir/b.txt", .payload = {'b'}},
                               }));
    const auto verified = flitzzip::verify_arj(archive);
    REQUIRE_EQ(verified.entries, 4U);
    REQUIRE_EQ(verified.output_bytes, 2U);
    const auto absent = root / "absent";
    const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
        bool alias = false;
        try {
            flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                       [&](const flitzzip::ExtractionDestination& target) {
                                                           (void)flitzzip::extract_arj_in_context(archive, target, {});
                                                       });
        } catch (const flitzzip::SecurityError& error) {
            alias = std::string_view(error.what()).find("ambiguous Windows leading-space aliases") !=
                    std::string_view::npos;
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
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
        REQUIRE_EQ(std::filesystem::directory_iterator(output)->path(), sentinel);
    }
    const auto single = root / "single.arj";
    write_binary_file(single, make_arj_archive({{.name = " leading.txt", .payload = {'b'}}}));
    const auto positive = root / "positive";
    REQUIRE_EQ(flitzzip::extract_arj(single, positive, false).entries, 1U);
    const auto entry = std::filesystem::directory_iterator(positive)->path();
    REQUIRE_EQ(entry.filename().string(), " leading.txt");
    REQUIRE_EQ(read_text_file(entry), "b");
    REQUIRE_EQ(count_regular_files(positive), 1U);
    std::filesystem::remove_all(root);
}

// Purpose: Retain one ARJ source identity across its metadata and payload passes.
// Inputs: An independently framed stored entry. Outputs: Exact bytes, real sharing refusal and failure recovery.
TEST_CASE(archive_source_session_arj) {
    const auto root = test_temp_dir("arj-source-session");
    const auto archive = root / "input.arj";
    write_binary_file(archive, make_arj_archive({ArjFixtureEntry{.name = "payload", .payload = {'a', 'r', 'j'}}}));
    flitzzip_test::require_archive_source_session(archive, root, "payload", "arj", &flitzzip::extract_arj);
}

#ifdef _WIN32
// Deny the second extraction read on the already admitted source after a
// successful validation pass and one complete staged plaintext window.
TEST_CASE(arj_held_second_pass_read_refusal_preserves_existing_output) {
    const auto root = test_temp_dir("arj-held-second-pass-refusal");
    const auto archive = root / "payload.arj";
    const auto destination = root / "out";
    const auto target = destination / "payload";
    constexpr std::size_t window = 65536U;
    constexpr std::size_t header = 112U;  // main header + extension + local header
    std::vector<unsigned char> payload(2U * window + 31U);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<unsigned char>((i * 29U + i / 251U) & 0xFFU);
    }
    std::vector<unsigned char> wire;
    append_arj_header(wire, make_arj_basic_header("fixture.arj", 2U, 2U, 0U, 0U, 0U));
    append_arj_extension(wire, {'m', 'e', 't', 'a'});
    const auto extent = static_cast<std::uint32_t>(payload.size());
    append_arj_header(wire, make_arj_basic_header("payload", 0U, 0U, extent, extent, fixture_crc32(payload)));
    REQUIRE_EQ(wire.size(), header);
    wire.insert(wire.end(), payload.begin(), payload.end());
    wire.insert(wire.end(), {0x60U, 0xEAU, 0U, 0U});
    REQUIRE_EQ(wire.size(), header + payload.size() + 4U);
    write_binary_file(archive, wire);
    std::filesystem::create_directories(destination);
    write_text_file(target, "previous destination");

    flitzzip::windows_detail::HandleOwner blocker;
    OVERLAPPED position{};
    position.Offset = static_cast<DWORD>(header + window + 3U);
    bool locked = false;
    bool refused = false;
    try {
        (void)flitzzip::extract_arj(archive, destination, true, [&](const auto& snapshot) {
            if (!locked && snapshot.total_entries == 1U && snapshot.completed_entries == 0U &&
                snapshot.processed_bytes == window && snapshot.total_bytes == payload.size()) {
                blocker.reset(CreateFileW(archive.c_str(), GENERIC_READ,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
                REQUIRE_TRUE(blocker && blocker.get() != INVALID_HANDLE_VALUE);
                locked = LockFileEx(blocker.get(), LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1U, 0,
                                    &position) != FALSE;
                REQUIRE_TRUE(locked);
            }
        });
    } catch (const flitzzip::ArchiveError& error) {
        refused = std::string_view(error.what()) == "ARJ file payload is truncated";
    }
    REQUIRE_TRUE(locked && refused);
    REQUIRE_TRUE(UnlockFileEx(blocker.get(), 0, 1U, 0, &position) != FALSE);
    blocker.reset();
    REQUIRE_EQ(read_text_file(target), std::string("previous destination"));
    REQUIRE_EQ(count_regular_files(destination), 1U);
    REQUIRE_EQ(read_text_file(archive), std::string(reinterpret_cast<const char*>(wire.data()), wire.size()));
    {
        const flitzzip::windows_detail::HandleOwner probe(
            CreateFileW(archive.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        REQUIRE_TRUE(probe && probe.get() != INVALID_HANDLE_VALUE);
    }
    const auto stats = flitzzip::extract_arj(archive, destination, true);
    REQUIRE_EQ(stats.input_bytes, wire.size());
    REQUIRE_EQ(stats.output_bytes, payload.size());
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(read_text_file(target), std::string(reinterpret_cast<const char*>(payload.data()), payload.size()));
    REQUIRE_EQ(count_regular_files(destination), 1U);
    REQUIRE_EQ(read_text_file(archive), std::string(reinterpret_cast<const char*>(wire.data()), wire.size()));
    {
        const flitzzip::windows_detail::HandleOwner probe(
            CreateFileW(archive.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        REQUIRE_TRUE(probe && probe.get() != INVALID_HANDLE_VALUE);
    }
    std::filesystem::remove_all(root);
}
#endif

// Purpose: Verify ARJ extraction refuses existing output files unless overwrite is explicit.
// Inputs: A stored ARJ entry whose target already exists.
// Outputs: Throws if overwrite refusal is bypassed or existing content changes.
TEST_CASE(arj_extract_rejects_overwrite_by_default) {
    const auto root = test_temp_dir("arj-overwrite");
    const auto archive = root / "sample.arj";
    write_binary_file(archive, make_arj_archive({ArjFixtureEntry{.name = "same.txt", .payload = {'n', 'e', 'w'}}}));
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_text_file(output / "same.txt", "old");

    bool rejected = false;
    try {
        (void)flitzzip::extract_arj(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "same.txt"), std::string("old"));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ARJ extraction rejects unsafe embedded paths before publication.
// Inputs: A stored ARJ entry with parent-directory traversal.
// Outputs: Throws if extraction succeeds or writes outside the destination.
TEST_CASE(arj_extract_rejects_unsafe_paths) {
    const auto root = test_temp_dir("arj-unsafe-path");
    const auto archive = root / "unsafe.arj";
    write_binary_file(archive, make_arj_archive({ArjFixtureEntry{.name = "..\\escape.txt", .payload = {'x'}}}));

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_arj(archive, output, true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify compressed ARJ methods fail explicitly until a vetted decoder exists.
// Inputs: A valid ARJ header using compression method 1.
// Outputs: Throws if unsupported compressed ARJ data is accepted or publishes output.
TEST_CASE(arj_extract_rejects_compressed_methods_without_output) {
    const auto root = test_temp_dir("arj-compressed-method");
    const auto archive = root / "compressed.arj";
    write_binary_file(archive,
                      make_arj_archive({ArjFixtureEntry{.name = "compressed.txt", .payload = {'x'}, .method = 1}}));

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_arj(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ARJ CRC mismatches fail readback and prevent output publication.
// Inputs: A stored ARJ entry with a deliberately incorrect payload CRC.
// Outputs: Throws if corrupt payload is extracted or leaves final files behind.
TEST_CASE(arj_extract_rejects_payload_crc_mismatch_without_output) {
    const auto root = test_temp_dir("arj-crc-mismatch");
    const auto archive = root / "bad-crc.arj";
    write_binary_file(archive, make_arj_archive({ArjFixtureEntry{
                                   .name = "bad.txt", .payload = {'b', 'a', 'd'}, .crc_override = 0x12345678U}}));

    bool verification_rejected = false;
    try {
        (void)flitzzip::verify_arj(archive);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("payload CRC mismatch") != std::string_view::npos);
        verification_rejected = true;
    }
    REQUIRE_TRUE(verification_rejected);

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_arj(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Exercise strict ARJ basic-header framing before any entry or output admission.
// Inputs: Independent prefixes, sizes, CRCs and filename-string boundary mutations.
// Outputs: Requires precise rejection and preservation of the destination for every malformed header.
TEST_CASE(arj_basic_header_failure_matrix_preserves_destination) {
    const auto root = test_temp_dir("arj-basic-header-failures");
    std::vector<std::pair<std::vector<unsigned char>, std::string>> cases;
    cases.push_back({{0x60U, 0xEAU, 0x01U}, "ARJ header extends past the end of the archive"});
    cases.push_back({{0x00U, 0x00U, 0x00U, 0x00U}, "malformed ARJ header id"});
    cases.push_back({{0x60U, 0xEAU, 0x29U, 0x0AU}, "ARJ basic header exceeds format limit"});
    cases.push_back({{0x60U, 0xEAU, 30U, 0U}, "ARJ header extends past the end of the archive"});

    auto bad_crc = make_arj_archive({});
    bad_crc[4] ^= 1U;
    cases.push_back({std::move(bad_crc), "ARJ basic header CRC mismatch"});

    std::vector<unsigned char> malformed;
    append_arj_header(malformed, {0U});
    cases.push_back({std::move(malformed), "ARJ basic header is malformed"});

    std::vector<unsigned char> missing_string(30U, 0U);
    missing_string[0] = 30U;
    malformed.clear();
    append_arj_header(malformed, missing_string);
    cases.push_back({std::move(malformed), "ARJ header string is missing"});

    std::vector<unsigned char> unterminated(31U, 0U);
    unterminated[0] = 30U;
    unterminated[30] = 'x';
    malformed.clear();
    append_arj_header(malformed, unterminated);
    cases.push_back({std::move(malformed), "ARJ header string is not NUL terminated"});

    for (std::size_t index = 0; index < cases.size(); ++index) {
        require_arj_archive_rejected(cases[index].first, root / std::to_string(index), cases[index].second);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Enforce unsupported ARJ flags, entry types and declared-size relationships at scan time.
// Inputs: Independently altered local/main headers plus one deliberately out-of-range payload extent.
// Outputs: Every invalid policy fails before publication with a stable cause.
TEST_CASE(arj_metadata_policy_failure_matrix_preserves_destination) {
    const auto root = test_temp_dir("arj-policy-failures");
    std::vector<std::pair<std::vector<unsigned char>, std::string>> cases;
    for (const auto [flag, message] : std::array<std::pair<std::uint8_t, std::string_view>, 3>{{
             {0x01U, "encrypted ARJ entries are not supported"},
             {0x04U, "multi-volume ARJ entries are not supported"},
             {0x08U, "split ARJ file-position metadata is not supported"},
         }}) {
        auto header = make_arj_basic_header("entry", 0U, 0U, 0U, 0U, 0U);
        header[4] = flag;
        cases.push_back({make_arj_archive_with_local_header(header), std::string(message)});
    }
    auto header = make_arj_basic_header("entry", 0U, 4U, 0U, 0U, 0U);
    cases.push_back({make_arj_archive_with_local_header(header), "unsupported ARJ entry type"});

    header = make_arj_basic_header("entry", 0U, 0U, 1U, 2U, 0U);
    cases.push_back({make_arj_archive_with_local_header(header, std::array<unsigned char, 1>{'x'}),
                     "stored ARJ entry has mismatched compressed and original sizes"});

    header = make_arj_basic_header("directory", 0U, 3U, 1U, 1U, 0U);
    cases.push_back({make_arj_archive_with_local_header(header, std::array<unsigned char, 1>{'x'}),
                     "ARJ directory entry unexpectedly contains payload bytes"});

    header = make_arj_basic_header("entry", 0U, 0U, 32U, 32U, 0U);
    auto past_end = make_arj_archive_with_local_header(header, std::array<unsigned char, 1>{'x'});
    past_end.resize(past_end.size() - 4U);
    cases.push_back({std::move(past_end), "ARJ payload extends past the end of the archive"});

    std::vector<unsigned char> main_end{0x60U, 0xEAU, 0U, 0U};
    cases.push_back({std::move(main_end), "ARJ archive is missing the main header"});
    std::vector<unsigned char> wrong_main;
    append_arj_header(wrong_main, make_arj_basic_header("entry", 0U, 0U, 0U, 0U, 0U));
    cases.push_back({std::move(wrong_main), "ARJ archive is missing the main header"});
    auto volume_main_header = make_arj_basic_header("fixture.arj", 2U, 2U, 0U, 0U, 0U);
    volume_main_header[4] = 0x04U;
    std::vector<unsigned char> volume_main;
    append_arj_header(volume_main, volume_main_header);
    cases.push_back({std::move(volume_main), "multi-volume ARJ archives are not supported"});

    for (std::size_t index = 0; index < cases.size(); ++index) {
        require_arj_archive_rejected(cases[index].first, root / std::to_string(index), cases[index].second);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Validate ARJ extended-header CRC handling and scan-to-publication payload revalidation.
// Inputs: Valid extension metadata, corrupt extension/payload bytes and a real write-admission probe after scanning.
// Outputs: Exact valid output, corrupt-input refusal, denied late mutation and valid reuse after CRC rejection.
TEST_CASE(arj_extended_headers_and_second_pass_integrity_are_enforced) {
    const auto root = test_temp_dir("arj-extended-and-revalidation");
    const std::vector<unsigned char> extension{'m', 'e', 't', 'a'};
    const std::vector<unsigned char> payload{'u', 'n', 'i', 'q', 'u', 'e', '-', 'p', 'a', 'y', 'l', 'o', 'a', 'd'};

    std::vector<unsigned char> valid;
    const auto main_header = make_arj_basic_header("fixture.arj", 2U, 2U, 0U, 0U, 0U);
    append_arj_header(valid, main_header);
    append_arj_extension(valid, extension);
    const auto payload_header =
        make_arj_basic_header("payload.bin", 0U, 0U, static_cast<std::uint32_t>(payload.size()),
                              static_cast<std::uint32_t>(payload.size()), fixture_crc32(payload));
    append_arj_header(valid, payload_header);
    valid.insert(valid.end(), payload.begin(), payload.end());
    valid.insert(valid.end(), {0x60U, 0xEAU, 0U, 0U});
    const auto archive = root / "valid.arj";
    write_binary_file(archive, valid);
    const auto valid_output = root / "valid-output";
    (void)flitzzip::extract_arj(archive, valid_output, false);
    REQUIRE_EQ(read_text_file(valid_output / "payload.bin"), std::string(payload.begin(), payload.end()));

    auto bad_extension = valid;
    bad_extension[4U + main_header.size() + 4U + 2U] ^= 1U;
    require_arj_archive_rejected(bad_extension, root / "bad-extension", "ARJ extended header CRC mismatch");

    write_binary_file(archive, valid);
    const auto payload_offset = static_cast<std::size_t>(
        std::search(valid.begin(), valid.end(), payload.begin(), payload.end()) - valid.begin());
    REQUIRE_TRUE(payload_offset < valid.size());
    REQUIRE_TRUE(payload.size() <= valid.size() - payload_offset);
    unsigned probes = 0;
    const auto stable_output = root / "immutable-output";
    const auto stats = flitzzip::extract_arj(archive, stable_output, false, [&](const flitzzip::ProgressSnapshot&) {
        DWORD error = ERROR_SUCCESS;
        REQUIRE_TRUE(!flitzzip_test::source_writer_available(archive, error));
        REQUIRE_EQ(error, static_cast<DWORD>(ERROR_SHARING_VIOLATION));
        ++probes;
    });
    REQUIRE_TRUE(probes > 0U);
    REQUIRE_EQ(stats.output_bytes, payload.size());
    REQUIRE_EQ(read_text_file(stable_output / "payload.bin"), std::string(payload.begin(), payload.end()));
    REQUIRE_EQ(read_text_file(archive), std::string(valid.begin(), valid.end()));

    // Corruption present before admission must still fail the real CRC check without publishing payload bytes.
    auto bad_payload = valid;
    bad_payload[payload_offset] ^= 1U;
    const auto bad_root = root / "bad-payload";
    require_arj_archive_rejected(bad_payload, bad_root, "ARJ stored payload CRC mismatch");
    DWORD released_error = ERROR_SUCCESS;
    REQUIRE_TRUE(flitzzip_test::source_writer_available(bad_root / "input.arj", released_error));
    write_binary_file(bad_root / "input.arj", valid);
    REQUIRE_EQ(flitzzip::extract_arj(bad_root / "input.arj", bad_root / "out", true).output_bytes, payload.size());
    REQUIRE_EQ(read_text_file(bad_root / "out" / "payload.bin"), std::string(payload.begin(), payload.end()));
    REQUIRE_EQ(read_text_file(bad_root / "out" / "sentinel.txt"), std::string("retain"));
    std::filesystem::remove_all(root);
}

// Purpose: Preserve normal small stored archives while applying the existing aggregate resource policy.
// Inputs: The exact invented main/local extension metadata, one stored file, one directory, and one empty file.
// Outputs: Verification and restore agree on valid bytes; a corrupt payload CRC never replaces the sentinel.
TEST_CASE(arj_admission_order_preserves_tiny_stored_and_extended_entries) {
    const auto root = test_temp_dir("arj-admission-order");
    const std::vector<unsigned char> payload{'a', 'b', 'c'};
    const auto make_wire = [&](bool corrupt_crc) {
        std::vector<unsigned char> wire;
        append_arj_header(wire, make_arj_basic_header("fixture.arj", 2U, 2U, 0U, 0U, 0U));
        append_arj_extension(wire, {'m', 'e', 't', 'a'});
        const auto crc = fixture_crc32(payload) ^ static_cast<std::uint32_t>(corrupt_crc);
        append_arj_header(wire, make_arj_basic_header("payload.txt", 0U, 0U, 3U, 3U, crc));
        append_arj_extension(wire, {'e', 'x', 't'});
        wire.insert(wire.end(), payload.begin(), payload.end());
        append_arj_header(wire, make_arj_basic_header("d", 0U, 3U, 0U, 0U, 0U));
        append_arj_header(wire, make_arj_basic_header("empty", 0U, 0U, 0U, 0U, 0U));
        wire.insert(wire.end(), {0x60U, 0xEAU, 0U, 0U});
        return wire;
    };
    const auto wire = make_wire(false);
    REQUIRE_EQ(wire.size(), 222U);
    const auto archive = root / "tiny.arj";
    write_binary_file(archive, wire);
    const auto output = root / "out";
    const auto verified = flitzzip::verify_arj(archive);
    REQUIRE_EQ(verified.entries, 3U);
    REQUIRE_EQ(verified.output_bytes, 3U);
    REQUIRE_TRUE(!std::filesystem::exists(output));
    const auto restored = flitzzip::extract_arj(archive, output, false);
    REQUIRE_EQ(restored.entries, 3U);
    REQUIRE_EQ(restored.output_bytes, 3U);
    REQUIRE_EQ(read_text_file(output / "payload.txt"), std::string("abc"));
    REQUIRE_TRUE(std::filesystem::is_directory(output / "d"));
    REQUIRE_EQ(read_text_file(output / "empty"), std::string());
    require_arj_archive_rejected(make_wire(true), root / "bad-crc", "ARJ stored payload CRC mismatch");
    std::filesystem::remove_all(root);
}

// Purpose: Exercise the existing shared path-metadata policy at its exact boundary without large allocations.
TEST_CASE(arj_path_metadata_admission_arithmetic_is_bounded) {
    const auto cap = flitzzip::kMaxArchivePathMetadataBytes;
    REQUIRE_EQ(flitzzip::checked_add_archive_path_metadata_bytes(0U, 17U, "ARJ paths"), 17U);
    REQUIRE_EQ(flitzzip::checked_add_archive_path_metadata_bytes(cap - 17U, 17U, "ARJ paths"), cap);
    const auto refuse = [](std::uint64_t total, std::uint64_t bytes, std::string_view expected) {
        bool rejected = false;
        try {
            (void)flitzzip::checked_add_archive_path_metadata_bytes(total, bytes, "ARJ paths");
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string_view(error.what()), expected);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };
    refuse(cap - 10U, 11U, "ARJ paths exceeds FlitzZip path metadata limit");
    refuse(std::numeric_limits<std::uint64_t>::max(), 1U, "ARJ paths metadata byte count overflows");
}

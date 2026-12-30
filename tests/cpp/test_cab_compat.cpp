#include "test_compat_fixture.hpp"
#include "test_archive_time.hpp"
#include "test_stream_progress.hpp"
#include "test_source_session.hpp"
#include "test_util.hpp"

#include "cab/cab_adapter.hpp"
#include "cab/cab_file_descriptor.hpp"
#include "cab/cab_format.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"
#include "core/path_text.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <exception>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

constexpr std::uint16_t kCabFlagNextCabinet = 0x0002U;
constexpr std::size_t kCabHeaderBytes = 36U;
constexpr std::size_t kCabFolderBytes = 8U;
constexpr std::size_t kCabFileRecordBytes = 16U;
constexpr std::size_t kCabDataHeaderBytes = 8U;

struct CabFixtureEntry {
    std::string name;
    std::string payload;
    std::uint16_t attributes = 0x20U;
    std::uint16_t dos_date = 0;
    std::uint16_t dos_time = 0;
};

struct CabObserverMarker {
    int value;
};

// Purpose: Read a full text file for CAB extraction equality checks.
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

// Purpose: Append a little-endian 16-bit CAB fixture field.
// Inputs: `bytes` receives encoded output and `value` is the decoded integer.
// Outputs: Appends two bytes.
void append_le16(std::vector<unsigned char>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
}

// Purpose: Append a little-endian 32-bit CAB fixture field.
// Inputs: `bytes` receives encoded output and `value` is the decoded integer.
// Outputs: Appends four bytes.
void append_le32(std::vector<unsigned char>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 24U) & 0xFFU));
}

// Purpose: Append one NUL-terminated CAB filename in its declared byte encoding.
// Inputs: `bytes` receives encoded output and `name` is the raw CAB member path.
// Outputs: Appends the filename and terminating NUL byte.
void append_cab_name(std::vector<unsigned char>& bytes, std::string_view name) {
    bytes.insert(bytes.end(), name.begin(), name.end());
    bytes.push_back(0U);
}

// Purpose: Return the CFDATA header offset for a fixture with one folder.
// Inputs: `entries` are the exact entries written by `write_uncompressed_cab`.
// Outputs: Returns the absolute byte offset of the first data block header.
std::size_t cab_data_header_offset(const std::vector<CabFixtureEntry>& entries) {
    std::size_t offset = kCabHeaderBytes + kCabFolderBytes;
    for (const auto& entry : entries) {
        offset += kCabFileRecordBytes + entry.name.size() + 1U;
    }
    return offset;
}

// Purpose: Read a complete binary file into memory for fixture mutation.
// Inputs: `path` is the file to load.
// Outputs: Returns all bytes.
std::vector<unsigned char> read_binary_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::vector<unsigned char>(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Write a complete binary file from memory.
// Inputs: `path` is the output file and `bytes` are the payload.
// Outputs: Replaces the file contents.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// Purpose: Build a minimal uncompressed single-folder CAB fixture.
// Inputs: `archive` is the output path, `entries` are member paths/payloads, and `flags` can inject malformed
// spanned-CAB metadata. Outputs: Creates a CAB file that Windows FDI can extract when metadata is valid.
void write_uncompressed_cab(const std::filesystem::path& archive, const std::vector<CabFixtureEntry>& entries,
                            std::uint16_t flags = 0U) {
    REQUIRE_TRUE(entries.size() <= 0xFFFFU);
    std::uint64_t payload_size = 0;
    std::uint64_t file_table_size = 0;
    for (const auto& entry : entries) {
        REQUIRE_TRUE(!entry.name.empty());
        REQUIRE_TRUE(entry.name.find('\0') == std::string::npos);
        REQUIRE_TRUE(entry.payload.size() <= 0xFFFFFFFFULL);
        REQUIRE_TRUE(payload_size + entry.payload.size() <= 1024U * 1024U);
        payload_size += entry.payload.size();
        file_table_size += kCabFileRecordBytes + entry.name.size() + 1U;
    }
    REQUIRE_TRUE(payload_size <= 1024U * 1024U);
    REQUIRE_TRUE(file_table_size <= 0xFFFFFFFFULL);

    const auto file_table_offset = static_cast<std::uint32_t>(kCabHeaderBytes + kCabFolderBytes);
    const auto data_offset = static_cast<std::uint32_t>(file_table_offset + file_table_size);
    constexpr std::size_t block_size = 32768U;
    const auto blocks = std::max<std::uint64_t>(1U, (payload_size + block_size - 1U) / block_size);
    const auto cabinet_size = static_cast<std::uint32_t>(data_offset + blocks * kCabDataHeaderBytes + payload_size);

    std::vector<unsigned char> bytes;
    bytes.reserve(cabinet_size);
    bytes.insert(bytes.end(), {'M', 'S', 'C', 'F'});
    append_le32(bytes, 0U);
    append_le32(bytes, cabinet_size);
    append_le32(bytes, 0U);
    append_le32(bytes, file_table_offset);
    append_le32(bytes, 0U);
    bytes.push_back(3U);
    bytes.push_back(1U);
    append_le16(bytes, 1U);
    append_le16(bytes, static_cast<std::uint16_t>(entries.size()));
    append_le16(bytes, flags);
    append_le16(bytes, 0x1234U);
    append_le16(bytes, 0U);

    append_le32(bytes, data_offset);
    append_le16(bytes, static_cast<std::uint16_t>(blocks));
    append_le16(bytes, 0U);

    std::uint32_t folder_offset = 0;
    for (const auto& entry : entries) {
        append_le32(bytes, static_cast<std::uint32_t>(entry.payload.size()));
        append_le32(bytes, folder_offset);
        append_le16(bytes, 0U);
        append_le16(bytes, entry.dos_date);
        append_le16(bytes, entry.dos_time);
        append_le16(bytes, entry.attributes);
        append_cab_name(bytes, entry.name);
        folder_offset += static_cast<std::uint32_t>(entry.payload.size());
    }

    std::string payload;
    payload.reserve(static_cast<std::size_t>(payload_size));
    for (const auto& entry : entries) {
        payload += entry.payload;
    }
    for (std::size_t block = 0U; block < blocks; ++block) {
        const auto offset = block * block_size;
        const auto count = std::min(block_size, payload.size() - offset);
        append_le32(bytes, 0U);
        append_le16(bytes, static_cast<std::uint16_t>(count));
        append_le16(bytes, static_cast<std::uint16_t>(count));
        bytes.insert(bytes.end(), payload.begin() + offset, payload.begin() + offset + count);
    }
    REQUIRE_EQ(bytes.size(), static_cast<std::size_t>(cabinet_size));

    std::ofstream output(archive, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::filesystem::path make_cab_cancellation_archive(const std::filesystem::path& root, std::string_view expected) {
    const auto archive = root / "input.cab";
    write_uncompressed_cab(archive, {{.name = "payload.bin", .payload = std::string(expected)}});
    return archive;
}

}  // namespace

TEST_CASE(cab_cancellation_fixture_has_valid_multi_block_payload) {
    flitzzip_test::with_stream_cancellation_fixture("cab-cancel-valid", make_cab_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_stream_fixture_readback(
                                                            archive, output, expected, flitzzip::extract_cab);
                                                        flitzzip_test::export_compat_fixture(archive, output);
                                                    });
}

TEST_CASE(cab_extraction_validation_is_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("cab-cancel-validation", make_cab_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_validation_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_cab, 3U);
                                                    });
}

TEST_CASE(cab_extraction_payload_windows_are_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("cab-cancel-windows", make_cab_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_stream_window_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_cab, true);
                                                    });
}

// Purpose: Preserve a missing cabinet's Unicode filename in the archive error contract.
// Inputs: A nonexistent CAB beneath a test-owned path containing supplementary Unicode characters.
// Outputs: Requires ArchiveError with exact UTF-8 path text and no created source file.
TEST_CASE(cab_missing_unicode_source_has_actionable_error) {
    const auto root = test_temp_dir("cab-unicode-missing");
    const auto archive = root / std::filesystem::path(u"missing-\U0001F9EA.cab");
    bool rejected = false;
    try {
        (void)flitzzip::scan_cab_metadata(archive);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_EQ(std::string(error.what()),
                   "cannot read CAB archive size: " + flitzzip::path_diagnostic_utf8(archive));
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(archive));
}

// Purpose: Verify native `.cab` extraction reads uncompressed CAB payloads through Windows FDI.
// Inputs: A handcrafted single-folder CAB with one nested file.
// Outputs: Throws if detection, scanning, or extraction regresses.
TEST_CASE(cab_extraction_reads_uncompressed_payload) {
    const auto root = test_temp_dir("cab-basic");
    const auto archive = root / "sample.cab";
    write_uncompressed_cab(archive, {{.name = "input\\alpha.txt", .payload = "cab payload\n"}});

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Cab);
    const auto info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Cab);
    REQUIRE_TRUE(!info.can_create);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(info.bundled_native);
    const auto metadata = flitzzip::scan_cab_metadata(archive);
    REQUIRE_EQ(metadata.entries.size(), static_cast<std::size_t>(1));
    REQUIRE_EQ(metadata.entries.front().path, "input/alpha.txt");

    const auto output = root / "out";
    const auto stats = flitzzip::extract_cab(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_EQ(stats.output_bytes, static_cast<std::uint64_t>(std::string_view("cab payload\n").size()));
    REQUIRE_EQ(read_text_file(output / "input" / "alpha.txt"), "cab payload\n");
    flitzzip_test::export_compat_fixture(archive, output);
}

// Purpose: Qualify read-only CAB verification through the public operation registry.
// Inputs: One multi-block cabinet with a nested payload and an empty file.
// Outputs: Checks cancellation, verified counts, unchanged cabinet bytes and absence of extracted files.
TEST_CASE(cab_verification_reads_every_member_without_output) {
    const auto root = test_temp_dir("cab-readback");
    const auto archive = root / "sample.cab";
    const std::string payload(96U * 1024U, 'C');
    write_uncompressed_cab(
        archive, {{.name = "input\\alpha.bin", .payload = payload}, {.name = "input\\empty.bin", .payload = {}}});
    const auto before = read_binary_file(archive);
    REQUIRE_TRUE(flitzzip::archive_operation_support(flitzzip::ArchiveFormat::Cab).verify);
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Cab);
    REQUIRE_TRUE(verify != nullptr);

    std::uint64_t validating_checkpoints = 0;
    bool cancelled = false;
    try {
        (void)verify(archive, {}, [&](const flitzzip::ProgressSnapshot& progress) {
            REQUIRE_EQ(progress.operation, flitzzip::OperationKind::Verify);
            if (progress.note == "Validating" && ++validating_checkpoints == 3U) {
                throw CabObserverMarker{19};
            }
        });
    } catch (const CabObserverMarker& error) {
        REQUIRE_EQ(error.value, 19);
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(count_regular_files(root), 1U);

    flitzzip::ProgressSnapshot completed;
    const auto stats = verify(archive, {}, [&](const auto& progress) { completed = progress; });
    REQUIRE_EQ(stats.input_bytes, before.size());
    REQUIRE_EQ(stats.output_bytes, payload.size());
    REQUIRE_EQ(stats.entries, 2U);
    REQUIRE_TRUE(!stats.gpu_used);
    REQUIRE_EQ(completed.operation, flitzzip::OperationKind::Verify);
    REQUIRE_EQ(completed.processed_bytes, payload.size());
    REQUIRE_EQ(completed.completed_entries, 2U);
    REQUIRE_EQ(read_binary_file(archive), before);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator()), 1);
}

// Purpose: Verify that CAB's last representable DOS date survives both publication modes.
// Inputs: A valid DOS endpoint and an unspecified date in an independent uncompressed fixture.
// Outputs: Restores the exact local endpoint as UTC and gives the unspecified record its filesystem time.
TEST_CASE(cab_restore_preserves_a_valid_dos_date) {
#ifdef _WIN32
    using namespace std::chrono;
    const auto root = test_temp_dir("cab-dos-times");
    const auto archive = root / "input.cab";
    constexpr auto date = static_cast<std::uint16_t>((127U << 9U) | (12U << 5U) | 31U);
    constexpr auto time = static_cast<std::uint16_t>((23U << 11U) | (59U << 5U) | 29U);
    write_uncompressed_cab(archive,
                           {{.name = "last.txt", .payload = "last DOS time", .dos_date = date, .dos_time = time},
                            {.name = "unset.txt", .payload = "filesystem time"}});
    std::tm local{};
    local.tm_year = 207;
    local.tm_mon = 11;
    local.tm_mday = 31;
    local.tm_hour = 23;
    local.tm_min = 59;
    local.tm_sec = 58;
    local.tm_isdst = -1;
    const auto expected = flitzzip_test::filesystem_time(sys_seconds{seconds{std::mktime(&local)}});
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                   [&](const flitzzip::ExtractionDestination& target) {
                                                       (void)flitzzip::extract_cab(archive, target.directory,
                                                                                   target.overwrite);
                                                   });
        REQUIRE_EQ(std::filesystem::last_write_time(output / "last.txt"), expected);
        REQUIRE_TRUE(std::filesystem::last_write_time(output / "unset.txt") < expected);
        REQUIRE_EQ(read_text_file(output / "last.txt"), "last DOS time");
    }
    std::filesystem::remove_all(root);
#endif
}

// Purpose: Preserve CAB's declared UTF-8 filenames through preview and Windows FDI publication.
// Inputs: Independent CFFILE records with accented, Greek and supplementary Unicode names plus a legacy name.
// Outputs: Checks matching preview paths, decoded lengths, exact restored bytes and overwrite decisions.
TEST_CASE(cab_declared_utf8_names_extract_without_code_page_loss) {
    const auto root = test_temp_dir("cab-utf8-declared");
    const auto archive = root / "unicode.cab";
    const std::string name = "caf\xC3\xA9/\xCE\xA9-\xF0\x9F\x93\xA6.txt";
    write_uncompressed_cab(archive, {{.name = name, .payload = "unicode payload", .attributes = 0xA0U},
                                     {.name = "legacy.txt", .payload = "legacy payload"}});
    const auto metadata = flitzzip::scan_cab_metadata(archive);
    REQUIRE_EQ(metadata.entries.size(), 2U);
    REQUIRE_EQ(metadata.entries[0].encoding, flitzzip::ArchivePathEncoding::Utf8);
    REQUIRE_EQ(metadata.entries[1].encoding, flitzzip::ArchivePathEncoding::HostCodePage);
    const auto output = root / "out";
    const auto preview = flitzzip::inspect_archive(archive, {.destination = output});
    REQUIRE_EQ(preview.format, flitzzip::ArchiveFormat::Cab);
    REQUIRE_EQ(preview.inventory.archive_bytes, std::filesystem::file_size(archive));
    REQUIRE_EQ(preview.inventory.declared_output_bytes, 29U);
    REQUIRE_EQ(preview.inventory.checked_member_payloads, 0U);
    REQUIRE_TRUE(!preview.inventory.compression_stream_validated);
    REQUIRE_EQ(preview.inventory.members.size(), 2U);
    REQUIRE_EQ(preview.inventory.members[0].path, name);
    REQUIRE_EQ(preview.inventory.members[0].size, 15U);
    REQUIRE_EQ(preview.inventory.members[1].path, "legacy.txt");
    REQUIRE_EQ(preview.inventory.members[1].size, 14U);
    REQUIRE_TRUE(preview.destination.has_value());
    REQUIRE_EQ(preview.destination->blocked_members, 0U);
    REQUIRE_TRUE(!std::filesystem::exists(output));
    const auto target = output / std::filesystem::path(u"caf\u00E9") / std::filesystem::path(u"\u03A9-\U0001F4E6.txt");
    REQUIRE_EQ(flitzzip::extract_cab(archive, output, false).entries, 2U);
    REQUIRE_EQ(read_text_file(target), "unicode payload");
    REQUIRE_EQ(read_text_file(output / "legacy.txt"), "legacy payload");
    const auto occupied = flitzzip::inspect_archive(archive, {.destination = output});
    REQUIRE_TRUE(occupied.destination.has_value());
    REQUIRE_EQ(occupied.destination->blocked_members, 2U);
    REQUIRE_EQ(occupied.destination->members[0], flitzzip::DestinationStatus::ExistingFile);
    const auto replacement = flitzzip::inspect_archive(archive, {.destination = output, .overwrite = true});
    REQUIRE_TRUE(replacement.destination.has_value());
    REQUIRE_EQ(replacement.destination->replacement_members.value(), 2U);
    REQUIRE_EQ(replacement.destination->members[0], flitzzip::DestinationStatus::ReplaceExistingFile);
    bool rejected = false;
    try {
        (void)flitzzip::extract_cab(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(target), "unicode payload");
    REQUIRE_EQ(flitzzip::extract_cab(archive, output, true).entries, 2U);
    REQUIRE_EQ(count_regular_files(output), 2U);
}

// Purpose: Keep differently declared CAB names distinct while rejecting aliases on UTF-8 system code pages.
// Inputs: Identical raw filename bytes in UTF-8 and legacy records, interpreted independently by Win32.
// Outputs: Checks the distinct UTF-8 preview names and exact restored payloads, or rejects a decoded collision.
TEST_CASE(cab_mixed_encodings_use_decoded_identity) {
    const auto root = test_temp_dir("cab-mixed-encodings");
    const auto archive = root / "mixed.cab";
    const std::string name = "\xC3\xA9.txt";
    write_uncompressed_cab(
        archive, {{.name = name, .payload = "utf8", .attributes = 0x80U}, {.name = name, .payload = "legacy"}});
    const int length = MultiByteToWideChar(CP_ACP, 0, name.data(), static_cast<int>(name.size()), nullptr, 0);
    REQUIRE_TRUE(length > 0);
    std::wstring legacy_name(static_cast<std::size_t>(length), L'\0');
    REQUIRE_EQ(MultiByteToWideChar(CP_ACP, 0, name.data(), static_cast<int>(name.size()), legacy_name.data(), length),
               length);
    const auto output = root / "out";
    if (legacy_name == L"\u00E9.txt") {
        bool rejected = false;
        try {
            (void)flitzzip::extract_cab(archive, output, false);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(count_regular_files(output), 0U);
    } else {
        const auto inventory = flitzzip::inspect_cab(archive);
        const auto expected_legacy_path = std::filesystem::path(legacy_name).generic_u8string();
        REQUIRE_EQ(inventory.members.size(), 2U);
        REQUIRE_EQ(inventory.members[0].path, name);
        REQUIRE_EQ(inventory.members[1].path, std::string(expected_legacy_path.begin(), expected_legacy_path.end()));
        REQUIRE_EQ(flitzzip::extract_cab(archive, output, false).entries, 2U);
        REQUIRE_EQ(read_text_file(output / std::filesystem::path(u"\u00E9.txt")), "utf8");
        REQUIRE_EQ(read_text_file(output / legacy_name), "legacy");
        REQUIRE_EQ(count_regular_files(output), 2U);
    }
}

// Purpose: Reject malformed UTF-8 and cross-encoding aliases before any CAB payload is published.
// Inputs: Independent invalid byte sequences, mixed declaration duplicates and a file/descendant conflict.
// Outputs: Requires typed archive rejection, unchanged existing data and no staging debris.
TEST_CASE(cab_invalid_encoding_and_mixed_collisions_reject_before_output) {
    const auto root = test_temp_dir("cab-encoding-rejection");
    const std::vector<std::string> invalid_names = {"\xC0\xAF.txt", "\xED\xA0\x80.txt", "\xF4\x90\x80\x80.txt",
                                                    "truncated-\xE2\x82", "\x80.txt"};
    std::vector<std::vector<CabFixtureEntry>> cases;
    for (const auto& name : invalid_names) {
        cases.push_back(
            {{.name = "first.txt", .payload = "new"}, {.name = name, .payload = "invalid", .attributes = 0x80U}});
    }
    cases.push_back(
        {{.name = "same.txt", .payload = "first"}, {.name = "SAME.txt", .payload = "second", .attributes = 0x80U}});
    cases.push_back(
        {{.name = "parent", .payload = "file", .attributes = 0x80U}, {.name = "parent/child.txt", .payload = "child"}});
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const auto archive = root / (std::to_string(index) + ".cab");
        const auto output = root / std::to_string(index);
        std::filesystem::create_directory(output);
        std::ofstream(output / "first.txt", std::ios::binary) << "original";
        write_uncompressed_cab(archive, cases[index]);
        bool rejected = false;
        try {
            (void)flitzzip::extract_cab(archive, output, true);
        } catch (const flitzzip::ArchiveError&) {
            rejected = index < invalid_names.size();
        } catch (const flitzzip::SecurityError&) {
            rejected = index >= invalid_names.size();
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(read_text_file(output / "first.txt"), "original");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
    }
}

// Purpose: Preserve logical CAB names and refuse ambiguous selected output before any member publication.
// Inputs: Stored mixed-encoding aliases, implicit-directory aliases and an independent significant-space member.
// Outputs: Verification and inventory succeed; direct/staged aliases refuse; exact single name and bytes are preserved.
TEST_CASE(cab_materialization_alias_pairs_preserve_verification_and_prevent_output) {
    const auto root = test_temp_dir("cab-materialization-aliases");
    const std::vector<std::vector<CabFixtureEntry>> cases{
        {{.name = "plain.txt", .payload = "a"}, {.name = " plain.txt", .payload = "b", .attributes = 0xA0U}},
        {{.name = "dir/one.txt", .payload = "a", .attributes = 0xA0U}, {.name = " dir/two.txt", .payload = "b"}},
        {{.name = " parent", .payload = "a"}, {.name = "parent/child.txt", .payload = "b", .attributes = 0xA0U}},
    };
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const auto case_root = root / std::to_string(index);
        std::filesystem::create_directories(case_root);
        const auto archive = case_root / "pair.cab";
        write_uncompressed_cab(archive, cases[index]);
        const auto inventory = flitzzip::inspect_cab(archive);
        REQUIRE_EQ(inventory.members.size(), 2U);
        REQUIRE_EQ(inventory.members[0].path, cases[index][0].name);
        REQUIRE_EQ(inventory.members[1].path, cases[index][1].name);
        const auto verified = flitzzip::verify_cab(archive);
        REQUIRE_EQ(verified.entries, 2U);
        REQUIRE_EQ(verified.output_bytes, 2U);
        const auto extract = [&](const flitzzip::ExtractionDestination& target) {
            (void)flitzzip::extract_cab_in_context(archive, target, {});
        };
        const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
            bool alias = false;
            try {
                flitzzip::ExtractionPublicationOptions options{};
                options.destination = output;
                options.overwrite = true;
                options.validate_before_publish = staged;
                flitzzip::extract_with_publication_context(options, extract);
            } catch (const flitzzip::SecurityError& error) {
                const auto message = std::string_view(error.what());
                alias = message.find("ambiguous Windows leading-space aliases") != std::string_view::npos;
            }
            REQUIRE_TRUE(alias);
        };
        const auto absent = case_root / "absent";
        require_refusal(absent, false);
        REQUIRE_TRUE(!std::filesystem::exists(absent));
        for (const bool staged : {false, true}) {
            const auto output = case_root / (staged ? "staged" : "direct");
            std::filesystem::create_directories(output);
            const auto sentinel = output / "plain.txt";
            std::ofstream(sentinel) << "retain";
            require_refusal(output, staged);
            REQUIRE_EQ(read_text_file(sentinel), "retain");
            const std::filesystem::directory_iterator end;
            const auto entries = std::distance(std::filesystem::directory_iterator(output), end);
            REQUIRE_EQ(entries, 1);
            REQUIRE_EQ(std::filesystem::directory_iterator(output)->path(), sentinel);
        }
    }
    const auto single = root / "single.cab";
    write_uncompressed_cab(single, {{.name = " leading.txt", .payload = "exact", .attributes = 0xA0U}});
    const auto positive = root / "positive";
    const auto inventory = flitzzip::inspect_cab(single);
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members[0].path, " leading.txt");
    REQUIRE_EQ(flitzzip::extract_cab(single, positive, false).entries, 1U);
    const auto entry = std::filesystem::directory_iterator(positive)->path();
    REQUIRE_EQ(entry.filename().string(), " leading.txt");
    REQUIRE_EQ(read_text_file(std::filesystem::path{flitzzip::windows_api_path(entry)}), "exact");
    REQUIRE_EQ(count_regular_files(positive), 1U);
    std::filesystem::remove_all(root);
}

// Purpose: Verify CAB extraction rejects traversal paths before output.
// Inputs: A CAB whose member name attempts to escape the extraction root.
// Outputs: Throws `SecurityError` and creates no output files.
TEST_CASE(cab_extraction_rejects_traversal_before_output) {
    const auto root = test_temp_dir("cab-traversal");
    const auto archive = root / "bad.cab";
    write_uncompressed_cab(archive, {{.name = "..\\escape.txt", .payload = "bad"}});

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cab(archive, root / "out", false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify CAB extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A CAB member path and a preexisting destination file of the same name.
// Outputs: Preserves caller bytes on default or OS refusal, cleans staging, then permits explicit valid replacement.
TEST_CASE(cab_extraction_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("cab-overwrite");
    const auto archive = root / "overwrite.cab";
    write_uncompressed_cab(archive, {{.name = "file.txt", .payload = "new"}});
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    std::ofstream(output / "file.txt") << "old";

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_cab(archive, output, false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "old");
    flitzzip_test::require_archive_destination_recovery(archive, output, "file.txt", "new", flitzzip::extract_cab);
}

// Purpose: Verify CAB metadata scanning rejects spanned cabinet sets.
// Inputs: A CAB header with the next-cabinet flag set.
// Outputs: Throws `ArchiveError` before FDI is invoked.
TEST_CASE(cab_scanner_rejects_spanned_cabinet_sets) {
    const auto root = test_temp_dir("cab-spanned");
    const auto archive = root / "spanned.cab";
    write_uncompressed_cab(archive, {{.name = "file.txt", .payload = "payload"}}, kCabFlagNextCabinet);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::scan_cab_metadata(archive));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify CAB metadata scanning rejects data blocks whose declared payload extends past the cabinet.
// Inputs: A valid CAB fixture mutated to overstate its first CFDATA compressed size.
// Outputs: Throws `ArchiveError` before FDI is invoked.
TEST_CASE(cab_scanner_rejects_data_block_extent_past_cabinet_boundary) {
    const auto root = test_temp_dir("cab-data-block-boundary");
    const auto archive = root / "bad.cab";
    const std::vector<CabFixtureEntry> entries{{.name = "file.txt", .payload = "tiny"}};
    write_uncompressed_cab(archive, entries);

    auto bytes = read_binary_file(archive);
    const auto compressed_size_offset = cab_data_header_offset(entries) + 4U;
    REQUIRE_TRUE(compressed_size_offset + 1U < bytes.size());
    bytes[compressed_size_offset] = 0xFFU;
    bytes[compressed_size_offset + 1U] = 0x7FU;
    write_binary_file(archive, bytes);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::scan_cab_metadata(archive));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify CAB metadata scanning rejects duplicate paths after normalization.
// Inputs: Two CAB names that differ only by slash style.
// Outputs: Throws `SecurityError` before extraction creates output.
TEST_CASE(cab_scanner_rejects_duplicate_normalized_paths) {
    const auto root = test_temp_dir("cab-duplicate-path");
    const auto archive = root / "duplicate.cab";
    write_uncompressed_cab(archive, {
                                        {.name = "dir\\alpha.txt", .payload = "one"},
                                        {.name = "dir/alpha.txt", .payload = "two"},
                                    });

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::scan_cab_metadata(archive));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify CAB metadata scanning rejects file/child conflicts before output.
// Inputs: One CAB member named as a file and another member below that path.
// Outputs: Throws `SecurityError` during metadata validation.
TEST_CASE(cab_scanner_rejects_file_child_path_conflicts) {
    const auto root = test_temp_dir("cab-file-child-conflict");
    const auto archive = root / "conflict.cab";
    write_uncompressed_cab(archive, {
                                        {.name = "dir", .payload = "file"},
                                        {.name = "dir\\child.txt", .payload = "child"},
                                    });

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::scan_cab_metadata(archive));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

namespace {

// Purpose: Change an independently framed CAB field without a production serializer.
// Inputs: Small fixture, field offset/width and unsigned value. Outputs: Exact little-endian bytes.
void set_cab_field(std::vector<unsigned char>& bytes, std::size_t offset, std::size_t width, std::uint32_t value) {
    REQUIRE_TRUE(width > 0U && width <= 4U && offset + width <= bytes.size());
    for (std::size_t index = 0; index < width; ++index) {
        bytes[offset + index] = static_cast<unsigned char>(value >> (8U * index));
    }
}

// Purpose: Verify metadata rejection precedes FDI progress and all destination mutation.
// Inputs: Malformed CAB, owned existing destination and expected diagnostic fragment.
// Outputs: Requires the specific error, unchanged bytes and no temporary directory leakage.
void require_cab_admission_rejected(const std::filesystem::path& archive, const std::filesystem::path& destination,
                                    std::string_view diagnostic) {
    std::filesystem::create_directories(destination);
    const auto target = destination / "file.txt";
    {
        std::ofstream output(target, std::ios::binary | std::ios::trunc);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output << "retain";
    }
    unsigned callbacks = 0;
    bool rejected = false;
    try {
        (void)flitzzip::extract_cab(archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
            if (!flitzzip_test::is_prepublication_progress(snapshot)) {
                ++callbacks;
            }
        });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find(diagnostic) != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(callbacks, 0U);
    REQUIRE_EQ(read_text_file(target), "retain");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator()),
               1);
}

}  // namespace

// Purpose: Reject payload corruption after metadata admission without publishing or retaining decoder resources.
// Inputs: A stored CAB with either a false checksum or an MSZIP declaration over non-MSZIP bytes.
// Outputs: Both decoder failures preserve existing files; replacing the archive permits exact extraction.
TEST_CASE(cab_payload_failure_preserves_destination_and_recovers) {
    const auto root = test_temp_dir("cab-payload-failure");
    const auto archive = root / "sample.cab";
    const auto destination = root / "out";
    const std::vector<CabFixtureEntry> entries{{.name = "file.txt", .payload = "cab payload\n"}};
    write_uncompressed_cab(archive, entries);
    const auto original = read_binary_file(archive);
    std::filesystem::create_directories(destination);
    for (const bool invalid_mszip : {false, true}) {
        auto corrupted = original;
        if (invalid_mszip) {
            // CFFOLDER type 1 requires a CK-prefixed MSZIP stream, absent from this stored payload.
            corrupted[42] = 1U;
        } else {
            // This ASCII payload and its small CFDATA lengths cannot XOR to all high bits set.
            std::fill_n(corrupted.begin() + static_cast<std::ptrdiff_t>(cab_data_header_offset(entries)), 4, 0xFFU);
        }
        write_binary_file(archive, corrupted);
        const auto metadata = flitzzip::scan_cab_metadata(archive);
        REQUIRE_EQ(metadata.entries.size(), 1U);
        REQUIRE_EQ(metadata.entries.front().size, entries.front().payload.size());
        bool verification_rejected = false;
        try {
            (void)flitzzip::verify_cab(archive);
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_TRUE(std::string_view(error.what()).find("CAB decompression failed (fdi_error=") !=
                         std::string_view::npos);
            verification_rejected = true;
        }
        REQUIRE_TRUE(verification_rejected);
        {
            std::ofstream target(destination / "file.txt", std::ios::binary | std::ios::trunc);
            target.exceptions(std::ios::badbit | std::ios::failbit);
            target << "retain";
        }
        bool rejected = false;
        try {
            (void)flitzzip::extract_cab(archive, destination, true);
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_TRUE(std::string_view(error.what()).find("CAB decompression failed (fdi_error=") !=
                         std::string_view::npos);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(read_text_file(destination / "file.txt"), "retain");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator()), 1);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator()), 2);

        write_binary_file(archive, original);
        REQUIRE_EQ(read_binary_file(archive), original);
        const auto result = flitzzip::extract_cab(archive, destination, true);
        REQUIRE_EQ(result.entries, 1U);
        REQUIRE_EQ(result.output_bytes, entries.front().payload.size());
        REQUIRE_EQ(read_text_file(destination / "file.txt"), entries.front().payload);
    }
}

// Purpose: Check staged CAB cleanup after a decoder failure or cancellation after the first completed member.
// Inputs: A two-block cabinet, a copy with a bad checksum in the second block, and an occupied final destination.
// Outputs: Checks private writes, unchanged final bytes, staging cleanup and an exact-byte retry.
TEST_CASE(cab_staged_restore_preserves_destination_on_decoder_failure_and_cancellation) {
    const auto root = test_temp_dir("cab-stage-late-failure");
    const auto archive = root / "sample.cab";
    const auto destination = root / "restored";
    const auto occupied = destination / "first.bin";
    const std::vector<CabFixtureEntry> entries{{.name = "first.bin", .payload = std::string(32768U, 'A')},
                                               {.name = "second.bin", .payload = "late payload"}};
    write_uncompressed_cab(archive, entries);
    const auto original = read_binary_file(archive);
    const auto first_block = cab_data_header_offset(entries);
    const auto second_block = first_block + kCabDataHeaderBytes + entries.front().payload.size();
    auto corrupt = original;
    set_cab_field(corrupt, second_block, 4U, 0xFFFFFFFFU);
    std::filesystem::create_directories(destination);
    std::ofstream(occupied, std::ios::binary) << "retain";

    for (const bool damaged : {true, false}) {
        write_binary_file(archive, damaged ? corrupt : original);
        std::filesystem::path staging;
        {
            flitzzip::DirectoryPublishTransaction transaction(destination);
            staging = transaction.staging_directory();
            bool stopped = false;
            try {
                (void)flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Cab, archive, staging,
                                                   {.staging = &transaction}, [&](const auto& progress) {
                                                       if (!damaged && progress.completed_entries == 1U) {
                                                           throw CabObserverMarker{23};
                                                       }
                                                   });
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_TRUE(damaged);
                REQUIRE_TRUE(std::string_view(error.what()).starts_with("CAB decompression failed"));
                stopped = true;
            } catch (const CabObserverMarker& error) {
                REQUIRE_TRUE(!damaged);
                REQUIRE_EQ(error.value, 23);
                REQUIRE_EQ(read_text_file(staging / "first.bin"), entries.front().payload);
                stopped = true;
            }
            REQUIRE_TRUE(stopped);
            REQUIRE_EQ(read_text_file(occupied), "retain");
            REQUIRE_TRUE(!std::filesystem::exists(destination / "second.bin"));
        }
        REQUIRE_TRUE(!std::filesystem::exists(staging));
    }

    flitzzip::DirectoryPublishTransaction retry(destination);
    const auto stats = flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Cab, archive, retry.staging_directory(),
                                                    {.staging = &retry});
    REQUIRE_EQ(stats.entries, entries.size());
    retry.publish(true);
    REQUIRE_EQ(read_text_file(occupied), entries.front().payload);
    REQUIRE_EQ(read_text_file(destination / "second.bin"), entries.back().payload);
}

// Purpose: Exercise each binary CAB admission boundary independently of Windows decompression.
// Inputs: Known-good stored fixture and hostile sizes, offsets, versions, counts and folder references.
// Outputs: Each mutation rejects with the intended diagnostic before progress; the original still extracts.
TEST_CASE(cab_binary_metadata_failure_matrix_preserves_destination) {
    const auto root = test_temp_dir("cab-binary-metadata-matrix");
    const auto archive = root / "matrix.cab";
    const auto output = root / "out";
    write_uncompressed_cab(archive, {{"file.txt", "cab payload"}});
    const auto valid = read_binary_file(archive);
    const auto size = static_cast<std::uint32_t>(valid.size());
    struct Mutation {
        std::size_t offset;
        std::size_t width;
        std::uint32_t value;
        const char* diagnostic;
    };
    const Mutation mutations[] = {
        {0, 1, 0, "magic"},
        {24, 1, 2, "version"},
        {25, 1, 2, "version"},
        {8, 4, 35, "declared size"},
        {8, 4, size + 1U, "declared size"},
        {26, 2, 4097, "folder count"},
        {26, 2, 0, "no folder table"},
        {26, 2, 32, "folder table extends"},
        {36, 4, size, "folder data offset"},
        {40, 2, 0, "no data blocks"},
        {42, 2, 4, "compression type"},
        {16, 4, 35, "file table offset"},
        {16, 4, size, "file table offset"},
        {52, 2, 1, "invalid folder index"},
        {52, 2, 0xFFFDU, "spans cabinet"},
        {52, 2, 0xFFFEU, "spans cabinet"},
        {52, 2, 0xFFFFU, "spans cabinet"},
        {48, 4, 0xFFFFFFFFU, "folder offset overflows"},
        {60, 1, 0, "filename is empty"},
    };
    for (const auto& mutation : mutations) {
        auto changed = valid;
        set_cab_field(changed, mutation.offset, mutation.width, mutation.value);
        write_binary_file(archive, changed);
        require_cab_admission_rejected(archive, output, mutation.diagnostic);
    }
    write_binary_file(archive, valid);
    const auto stats = flitzzip::extract_cab(archive, output, true);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, 11U);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "cab payload");
}

// Purpose: Refuse members outside their declared folder without decoding or publishing payload data.
// Inputs: A two-block stored folder, an empty file at its exact end, and four bounded metadata mutations.
// Outputs: Exact valid ranges remain admitted; impossible ranges preserve the destination before FDI.
TEST_CASE(cab_declared_file_ranges_stay_within_folder_extent) {
    const auto root = test_temp_dir("cab-folder-extent");
    const auto archive = root / "bounded.cab";
#ifdef _WIN32
    const auto destination = root / "out";
#endif
    const std::vector<CabFixtureEntry> entries{{.name = "file.txt", .payload = std::string(32769U, 'a')},
                                               {.name = "empty.txt", .payload = ""}};
    write_uncompressed_cab(archive, entries);
    const auto original = read_binary_file(archive);
    const auto first = kCabHeaderBytes + kCabFolderBytes;
    const auto second = first + kCabFileRecordBytes + entries.front().name.size() + 1U;
    const auto final_block = cab_data_header_offset(entries) + kCabDataHeaderBytes + 32768U;
    const auto require_valid = [&] {
        const auto metadata = flitzzip::scan_cab_metadata(archive);
        REQUIRE_EQ(metadata.entries.size(), 2U);
        REQUIRE_EQ(metadata.entries[0].size, 32769U);
        REQUIRE_EQ(metadata.entries[1].size, 0U);
        REQUIRE_EQ(metadata.total_file_bytes, 32769U);
        const auto inventory = flitzzip::inspect_cab(archive);
        REQUIRE_EQ(inventory.members.size(), 2U);
        REQUIRE_EQ(inventory.declared_output_bytes, 32769U);
    };
    require_valid();
    struct Mutation {
        std::size_t offset;
        std::size_t width;
        std::uint32_t value;
    };
    const Mutation mutations[] = {
        {first, 4U, 32770U},
        {first + 4U, 4U, 1U},
        {second + 4U, 4U, 32770U},
        {final_block + 6U, 2U, 0U},
    };
    constexpr std::string_view diagnostic = "CAB file range exceeds declared folder uncompressed extent";
    for (const auto& mutation : mutations) {
        auto changed = original;
        set_cab_field(changed, mutation.offset, mutation.width, mutation.value);
        write_binary_file(archive, changed);
        for (const bool inspect : {false, true}) {
            bool refused = false;
            try {
                if (inspect) {
                    static_cast<void>(flitzzip::inspect_cab(archive));
                } else {
                    static_cast<void>(flitzzip::scan_cab_metadata(archive));
                }
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_EQ(std::string_view(error.what()), diagnostic);
                refused = true;
            }
            REQUIRE_TRUE(refused);
        }
#ifdef _WIN32
        bool verify_refused = false;
        try {
            static_cast<void>(flitzzip::verify_cab(archive));
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string_view(error.what()), diagnostic);
            verify_refused = true;
        }
        REQUIRE_TRUE(verify_refused);
        require_cab_admission_rejected(archive, destination, diagnostic);
#endif
    }
    write_binary_file(archive, original);
    require_valid();
#ifdef _WIN32
    const auto stats = flitzzip::extract_cab(archive, destination, true);
    REQUIRE_EQ(stats.entries, 2U);
    REQUIRE_EQ(stats.output_bytes, 32769U);
    REQUIRE_EQ(read_text_file(destination / "file.txt"), entries.front().payload);
    REQUIRE_EQ(std::filesystem::file_size(destination / "empty.txt"), 0U);
#endif
}

// Purpose: Reject every strict prefix of a complete CAB before invoking extraction callbacks.
// Inputs: A small independently framed cabinet, including its header, table and data block.
// Outputs: No prefix is accepted or changes an existing file; complete bytes retain exact readback.
TEST_CASE(cab_all_truncation_boundaries_preserve_destination) {
    const auto root = test_temp_dir("cab-all-truncations");
    const auto archive = root / "truncated.cab";
    const auto output = root / "out";
    write_uncompressed_cab(archive, {{"file.txt", "cab payload"}});
    const auto valid = read_binary_file(archive);
    for (std::size_t length = 0; length < valid.size(); ++length) {
        const std::vector<unsigned char> prefix(valid.begin(), valid.begin() + length);
        write_binary_file(archive, prefix);
        require_cab_admission_rejected(archive, output, length < 36U ? "too small" : "declared size");
    }
    write_binary_file(archive, valid);
    (void)flitzzip::extract_cab(archive, output, true);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "cab payload");
}

// Purpose: Refuse fixed CAB reads beyond its declared cabinet, even with physical neighbor bytes available.
// Inputs: A valid stored cabinet and bounded mutations of its reserve descriptor or file-record extent.
// Outputs: Both trailing byte patterns refuse at the same fixed-read guard; valid trailing bytes stay outside metadata.
TEST_CASE(cab_fixed_metadata_reads_stay_inside_declared_cabinet) {
    const auto root = test_temp_dir("cab-fixed-metadata-extents");
    const auto archive = root / "fixed.cab";
    write_uncompressed_cab(archive, {{.name = "file.txt", .payload = "cab payload", .attributes = 0xA0U}});
    const auto valid = read_binary_file(archive);
    const auto declared = static_cast<std::uint32_t>(valid.size());
    const auto require_metadata_refusal = [&](std::string_view expected) {
        bool rejected = false;
        try {
            static_cast<void>(flitzzip::scan_cab_metadata(archive));
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string_view(error.what()), expected);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };

    for (const auto neighbor : {static_cast<unsigned char>(0U), static_cast<unsigned char>(0xFFU)}) {
        for (std::uint32_t remaining = 0U; remaining < 4U; ++remaining) {
            auto bytes = valid;
            set_cab_field(bytes, 8U, 4U, static_cast<std::uint32_t>(kCabHeaderBytes) + remaining);
            set_cab_field(bytes, 30U, 2U, 4U);
            std::fill_n(bytes.begin() + kCabHeaderBytes, 4U, neighbor);
            write_binary_file(archive, bytes);
            require_metadata_refusal("CAB reserve-size descriptor extends past cabinet boundary");
        }

        for (std::uint32_t remaining = 1U; remaining < kCabFileRecordBytes; ++remaining) {
            auto bytes = valid;
            set_cab_field(bytes, 16U, 4U, declared - remaining);
            bytes.insert(bytes.end(), kCabFileRecordBytes, neighbor);
            write_binary_file(archive, bytes);
            require_metadata_refusal("CAB file record extends past cabinet boundary");
        }

        auto bytes = valid;
        bytes.insert(bytes.end(), kCabFileRecordBytes, neighbor);
        write_binary_file(archive, bytes);
        const auto metadata = flitzzip::scan_cab_metadata(archive);
        REQUIRE_EQ(metadata.entries.size(), 1U);
        REQUIRE_EQ(metadata.entries.front().path, std::string("file.txt"));
        REQUIRE_EQ(metadata.entries.front().size, 11U);
        REQUIRE_EQ(metadata.total_file_bytes, 11U);
    }
}

// Purpose: Exercise optional CAB header, folder and CFDATA reserve fields through the actual FDI consumer.
// Inputs: A valid stored cabinet with distinct opaque bytes inserted into all three reserve regions.
// Outputs: Exact payload readback and rejection when the header reserve crosses the declared cabinet bound.
TEST_CASE(cab_reserved_regions_are_bounded_and_extractable) {
    const auto root = test_temp_dir("cab-reserved-regions");
    const auto archive = root / "reserved.cab";
    const std::vector<CabFixtureEntry> entries{{"file.txt", "cab payload"}};
    write_uncompressed_cab(archive, entries);
    auto bytes = read_binary_file(archive);
    const auto original_data = cab_data_header_offset(entries);
    bytes.insert(bytes.begin() + original_data + 8U, {0xA1U, 0xA2U});
    bytes.insert(bytes.begin() + 44U, {0xB1U, 0xB2U, 0xB3U});
    bytes.insert(bytes.begin() + 36U, {2U, 0U, 3U, 2U, 0xC1U, 0xC2U});
    set_cab_field(bytes, 8, 4, static_cast<std::uint32_t>(bytes.size()));
    set_cab_field(bytes, 16, 4, 53U);
    set_cab_field(bytes, 30, 2, 4U);
    set_cab_field(bytes, 42, 4, static_cast<std::uint32_t>(original_data + 9U));
    write_binary_file(archive, bytes);
    const auto metadata = flitzzip::scan_cab_metadata(archive);
    REQUIRE_EQ(metadata.entries.size(), 1U);
    const auto stats = flitzzip::extract_cab(archive, root / "out", false);
    REQUIRE_EQ(stats.output_bytes, 11U);
    REQUIRE_EQ(read_text_file(root / "out" / "file.txt"), "cab payload");

    set_cab_field(bytes, 36, 2, 0xFFFFU);
    write_binary_file(archive, bytes);
    require_cab_admission_rejected(archive, root / "out", "header reserve extends");
}

// Purpose: Keep a validated CAB source immutable while the Windows decoder reopens it for extraction.
// Inputs: An owned valid cabinet and a callback that requests real Windows write access during extraction.
// Outputs: Write admission fails with a sharing violation until extraction finishes, then succeeds after cleanup.
TEST_CASE(cab_source_remains_pinned_through_extraction) {
    const auto root = test_temp_dir("cab-source-lifetime");
    const auto archive = root / "source.cab";
    write_uncompressed_cab(archive, {{"file.txt", "cab payload"}});
    const auto original = read_binary_file(archive);
    bool observed = false;
    bool writable = false;
    DWORD admission_error = ERROR_SUCCESS;
    const auto callback = [&](const flitzzip::ProgressSnapshot&) {
        if (observed) {
            return;
        }
        observed = true;
        const HANDLE writer =
            CreateFileW(archive.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        admission_error = writer == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        writable = writer != INVALID_HANDLE_VALUE;
        if (writable) {
            CloseHandle(writer);
        }
    };
    const auto stats = flitzzip::extract_cab(archive, root / "out", false, callback);
    REQUIRE_TRUE(observed);
    REQUIRE_TRUE(!writable);
    REQUIRE_EQ(admission_error, static_cast<DWORD>(ERROR_SHARING_VIOLATION));
    REQUIRE_EQ(stats.output_bytes, 11U);
    REQUIRE_EQ(read_binary_file(archive), original);
    REQUIRE_EQ(read_text_file(root / "out" / "file.txt"), "cab payload");
    const HANDLE released =
        CreateFileW(archive.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE_TRUE(released != INVALID_HANDLE_VALUE);
    REQUIRE_TRUE(CloseHandle(released) != FALSE);
}

// Purpose: Reject an actively writable CAB before metadata validation or destination creation.
// Inputs: A valid cabinet with an independently held Windows write handle, then the same cabinet after release.
// Outputs: Security rejection without callbacks or output, followed by successful exact extraction.
TEST_CASE(cab_active_writer_is_rejected_before_output_and_recovers) {
    const auto root = test_temp_dir("cab-active-writer");
    const auto archive = root / "source.cab";
    const auto output = root / "out";
    write_uncompressed_cab(archive, {{"file.txt", "cab payload"}});
    const HANDLE writer =
        CreateFileW(archive.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE_TRUE(writer != INVALID_HANDLE_VALUE);
    std::unique_ptr<void, decltype(&CloseHandle)> writer_owner(writer, &CloseHandle);
    bool rejected = false;
    unsigned callbacks = 0;
    try {
        (void)flitzzip::extract_cab(archive, output, false, [&](const flitzzip::ProgressSnapshot& snapshot) {
            if (!flitzzip_test::is_prepublication_progress(snapshot)) {
                ++callbacks;
            }
        });
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(callbacks, 0U);
    REQUIRE_TRUE(!std::filesystem::exists(output));
    writer_owner.reset();
    const auto stats = flitzzip::extract_cab(archive, output, false);
    REQUIRE_EQ(stats.output_bytes, 11U);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "cab payload");
}

namespace {

template <typename T> struct CabFailingAllocator {
    using value_type = T;
    bool* fail = nullptr;

    // Purpose: Bind a scoped allocation failure without changing the process allocator.
    // Inputs: A live test-owned switch. Outputs: An allocator sharing that switch with its rebound copies.
    explicit CabFailingAllocator(bool* value) : fail(value) {}

    // Purpose: Preserve the failure switch when the container allocates its internal node type.
    // Inputs: Another typed allocator. Outputs: A rebound allocator with identical admission behavior.
    template <typename U> CabFailingAllocator(const CabFailingAllocator<U>& other) : fail(other.fail) {}

    // Purpose: Fail one container allocation at the exact owner-transfer boundary.
    // Inputs: Element count and the scoped switch. Outputs: Ordinary storage, or one std::bad_alloc.
    T* allocate(std::size_t count) {
        if (std::exchange(*fail, false)) {
            throw std::bad_alloc();
        }
        return std::allocator<T>{}.allocate(count);
    }

    // Purpose: Release ordinary test-container storage regardless of the failure switch.
    // Inputs: Previously allocated storage and count. Outputs: Storage returned to its original allocator.
    void deallocate(T* pointer, std::size_t count) noexcept {
        std::allocator<T>{}.deallocate(pointer, count);
    }

    // Purpose: Identify interchangeable allocator instances for the standard container.
    // Inputs: Another allocator. Outputs: True only for the same scoped failure switch.
    bool operator==(const CabFailingAllocator& other) const noexcept {
        return fail == other.fail;
    }
};

// Purpose: Query the real Windows resource behind a borrowed CRT descriptor.
// Inputs: A live descriptor. Outputs: Its native handle, rejecting fixture setup failures.
HANDLE cab_descriptor_handle(int descriptor) {
    REQUIRE_TRUE(descriptor >= 0);
    const auto handle = reinterpret_cast<HANDLE>(_get_osfhandle(descriptor));
    REQUIRE_TRUE(handle != INVALID_HANDLE_VALUE);
    return handle;
}

// Purpose: Check resource lifetime independently from the owning class's bookkeeping.
// Inputs: A previously captured native handle. Outputs: Whether Windows still admits the handle.
bool cab_descriptor_is_open(HANDLE handle) {
    DWORD flags = 0;
    return GetHandleInformation(handle, &flags) != FALSE;
}

// Purpose: Produce distinct caller failures at real FDI callback boundaries.
// Inputs: A controlled failure kind. Outputs: Throws a standard, allocation or non-standard exception.
void throw_cab_observer_failure(unsigned kind) {
    if (kind == 0U) {
        throw std::runtime_error("independent CAB observer failure");
    }
    if (kind == 1U) {
        throw std::bad_alloc();
    }
    throw CabObserverMarker{31415};
}
}  // namespace

// Purpose: Prove CAB descriptors remain singly owned through moves, replacement and repeated close.
// Inputs: Real Windows CRT discard descriptors. Outputs: Replaced and completed handles close exactly once.
TEST_CASE(cab_descriptor_moves_release_the_previous_resource) {
    flitzzip::detail::CabFileDescriptor first(_open("NUL", _O_WRONLY | _O_BINARY));
    const HANDLE first_handle = cab_descriptor_handle(first.get());
    flitzzip::detail::CabFileDescriptor second(_open("NUL", _O_WRONLY | _O_BINARY));
    const HANDLE second_handle = cab_descriptor_handle(second.get());
    second = std::move(first);
    REQUIRE_EQ(first.get(), -1);
    REQUIRE_TRUE(!cab_descriptor_is_open(second_handle));
    REQUIRE_TRUE(cab_descriptor_is_open(first_handle));
    {
        flitzzip::detail::CabFileDescriptor third(std::move(second));
        REQUIRE_EQ(second.get(), -1);
        REQUIRE_TRUE(cab_descriptor_is_open(first_handle));
        REQUIRE_EQ(third.close(), 0);
        REQUIRE_EQ(third.get(), -1);
        REQUIRE_EQ(third.close(), 0);
        REQUIRE_TRUE(!cab_descriptor_is_open(first_handle));
    }
}

// Purpose: Prevent a descriptor leak if the callback output map cannot allocate its owning node.
// Inputs: The production descriptor owner, a real handle and a single controlled container-allocation failure.
// Outputs: Allocation fails, the map stays empty and Windows confirms the descriptor was closed during unwinding.
TEST_CASE(cab_descriptor_allocation_failure_preserves_ownership) {
    using Owner = flitzzip::detail::CabFileDescriptor;
    using Element = std::pair<const int, Owner>;
    bool fail = false;
    std::unordered_map<int, Owner, std::hash<int>, std::equal_to<int>, CabFailingAllocator<Element>> outputs(
        0, std::hash<int>{}, std::equal_to<int>{}, CabFailingAllocator<Element>(&fail));
    HANDLE handle = INVALID_HANDLE_VALUE;
    bool rejected = false;
    try {
        Owner descriptor(_open("NUL", _O_WRONLY | _O_BINARY));
        handle = cab_descriptor_handle(descriptor.get());
        const int key = descriptor.get();
        fail = true;
        outputs.emplace(key, std::move(descriptor));
    } catch (const std::bad_alloc&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!fail);
    REQUIRE_TRUE(outputs.empty());
    REQUIRE_TRUE(handle != INVALID_HANDLE_VALUE);
    REQUIRE_TRUE(!cab_descriptor_is_open(handle));
}

// Purpose: Keep every caller exception inside the C++ boundary while FDI closes files and releases its context.
// Inputs: A real cabinet and observer failures before publication or immediately after the first file commits.
// Outputs: Original exception identity, defined per-file publication, no temporary debris and successful reuse.
TEST_CASE(cab_callback_failures_preserve_types_cleanup_and_reuse) {
    const auto root = test_temp_dir("cab-observer-failures");
    const auto archive = root / "source.cab";
    for (unsigned phase = 0; phase < 2U; ++phase) {
        for (unsigned kind = 0; kind < 3U; ++kind) {
            write_uncompressed_cab(archive, {{"file.txt", "new CAB bytes"}, {"later.txt", "second file"}});
            const auto destination = root / (std::to_string(phase) + "-" + std::to_string(kind));
            std::filesystem::create_directory(destination);
            std::ofstream(destination / "file.txt", std::ios::binary) << "original";
            std::vector<std::uint64_t> completion_states;
            bool observed = false;
            try {
                (void)flitzzip::extract_cab(
                    archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
                        if (flitzzip_test::is_prepublication_progress(snapshot)) {
                            return;
                        }
                        if (completion_states.empty() || completion_states.back() != snapshot.completed_entries) {
                            completion_states.push_back(snapshot.completed_entries);
                        }
                        if (snapshot.completed_entries == phase) {
                            throw_cab_observer_failure(kind);
                        }
                    });
            } catch (const std::bad_alloc&) {
                REQUIRE_EQ(kind, 1U);
                observed = true;
            } catch (const std::runtime_error& error) {
                REQUIRE_EQ(kind, 0U);
                REQUIRE_EQ(std::string(error.what()), "independent CAB observer failure");
                observed = true;
            } catch (const CabObserverMarker& marker) {
                REQUIRE_EQ(kind, 2U);
                REQUIRE_EQ(marker.value, 31415);
                observed = true;
            }
            REQUIRE_TRUE(observed);
            const auto expected_states =
                phase == 0U ? std::vector<std::uint64_t>{0U} : std::vector<std::uint64_t>{0U, 1U};
            REQUIRE_EQ(completion_states, expected_states);
            REQUIRE_EQ(read_text_file(destination / "file.txt"), phase == 0U ? "original" : "new CAB bytes");
            REQUIRE_EQ(
                std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
                1);
            write_uncompressed_cab(archive, {{"file.txt", "new CAB bytes"}, {"later.txt", "second file"}});
            REQUIRE_EQ(flitzzip::extract_cab(archive, destination, true).entries, 2U);
            REQUIRE_EQ(read_text_file(destination / "file.txt"), "new CAB bytes");
            REQUIRE_EQ(read_text_file(destination / "later.txt"), "second file");
        }
    }
}

// Purpose: Enforce the total declared CAB output bound without allocating or decoding the claimed payload.
// Inputs: Independently framed impossible file records totaling exactly 64 GiB, then one byte more.
// Outputs: Exact-cap declarations still require valid folder ranges; excess reports the aggregate limit first.
TEST_CASE(cab_declared_output_limit_is_exact_and_precedes_decompression) {
    const auto root = test_temp_dir("cab-declared-output-limit");
    const auto archive = root / "declared.cab";
    std::vector<CabFixtureEntry> entries;
    for (unsigned index = 0; index < 17U; ++index)
        entries.push_back({.name = "file-" + std::to_string(index) + ".txt", .payload = ""});
    write_uncompressed_cab(archive, entries);
    auto bytes = read_binary_file(archive);
    std::size_t file_record = kCabHeaderBytes + kCabFolderBytes;
    for (unsigned index = 0; index < entries.size(); ++index) {
        set_cab_field(bytes, file_record, 4U, index < 16U ? 0xFFFFFFFFU : 16U);
        if (index + 1U < entries.size())
            file_record += kCabFileRecordBytes + entries[index].name.size() + 1U;
    }
    write_binary_file(archive, bytes);
    // The total limit does not authorize file ranges outside the empty folder.
    require_cab_admission_rejected(archive, root / "out", "file range exceeds declared folder");
    set_cab_field(bytes, file_record, 4U, 17U);
    write_binary_file(archive, bytes);
    require_cab_admission_rejected(archive, root / "out", "uncompressed payload exceeds");
    write_uncompressed_cab(archive, {{.name = "file.txt", .payload = "small valid recovery"}});
    const auto stats = flitzzip::extract_cab(archive, root / "out", true);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, std::string_view("small valid recovery").size());
    REQUIRE_EQ(read_text_file(root / "out" / "file.txt"), "small valid recovery");
}

// Purpose: Reject oversized filename and CFDATA-count declarations before FDI or destination mutation.
// Inputs: A 64 KiB member name and sixteen tiny folder records declaring 1,000,001 data blocks.
// Outputs: Each independent resource violation reports its own bound, preserves existing bytes and permits reuse.
TEST_CASE(cab_declared_name_and_block_limits_preserve_destination) {
    const auto root = test_temp_dir("cab-declared-name-block-limits");
    const auto archive = root / "bounded.cab";
    const auto destination = root / "out";
    write_uncompressed_cab(archive, {{.name = std::string(64U * 1024U, 'a'), .payload = ""}});
    REQUIRE_TRUE(std::filesystem::file_size(archive) < 66U * 1024U);
    require_cab_admission_rejected(archive, destination, "filename exceeds FlitzZip resource limit");

    const std::vector<CabFixtureEntry> entries{{.name = "file.txt", .payload = "small valid recovery"}};
    write_uncompressed_cab(archive, entries);
    const auto original = read_binary_file(archive);
    auto blocks = original;
    constexpr std::size_t extra_folder_bytes = 15U * kCabFolderBytes;
    blocks.insert(blocks.begin() + kCabHeaderBytes + kCabFolderBytes, extra_folder_bytes, 0U);
    const auto data_offset = static_cast<std::uint32_t>(cab_data_header_offset(entries) + extra_folder_bytes);
    set_cab_field(blocks, 8U, 4U, static_cast<std::uint32_t>(blocks.size()));
    set_cab_field(blocks, 16U, 4U, static_cast<std::uint32_t>(kCabHeaderBytes + 16U * kCabFolderBytes));
    set_cab_field(blocks, 26U, 2U, 16U);
    for (unsigned index = 0; index < 16U; ++index) {
        const auto folder = kCabHeaderBytes + index * kCabFolderBytes;
        set_cab_field(blocks, folder, 4U, data_offset);
        // 15 * 65,535 + 16,976 = 1,000,001, rejected before any declared block traversal.
        set_cab_field(blocks, folder + 4U, 2U, index < 15U ? 65'535U : 16'976U);
    }
    write_binary_file(archive, blocks);
    REQUIRE_TRUE(blocks.size() < 1024U);
    require_cab_admission_rejected(archive, destination, "data block count exceeds");
    write_binary_file(archive, original);
    const auto stats = flitzzip::extract_cab(archive, destination, true);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, entries.front().payload.size());
    REQUIRE_EQ(read_text_file(destination / "file.txt"), entries.front().payload);
}

// Purpose: Preserve the admitted mixed-encoding metadata geometry with the retained path budget.
TEST_CASE(cab_retained_path_metadata_admission_preserves_mixed_fixture) {
    const auto root = test_temp_dir("cab-path-metadata-admission");
    const auto archive = root / "small.cab";
    write_uncompressed_cab(archive, {
                                        {.name = "alpha.txt", .payload = "abc"},
                                        {.name = "dir\\beta.bin", .payload = "d"},
                                        {.name = "\xC3\xA9.txt", .payload = "", .attributes = 0xA0U},
                                    });
    REQUIRE_EQ(std::filesystem::file_size(archive), 134U);
    const auto metadata = flitzzip::scan_cab_metadata(archive);
    REQUIRE_EQ(metadata.entries.size(), 3U);
    REQUIRE_EQ(metadata.total_file_bytes, 4U);
    REQUIRE_EQ(metadata.entries[0].path, std::string("alpha.txt"));
    REQUIRE_EQ(metadata.entries[1].path, std::string("dir/beta.bin"));
    REQUIRE_EQ(metadata.entries[2].path, std::string("\xC3\xA9.txt"));
    REQUIRE_TRUE(metadata.entries[0].encoding == flitzzip::ArchivePathEncoding::HostCodePage);
    REQUIRE_TRUE(metadata.entries[1].encoding == flitzzip::ArchivePathEncoding::HostCodePage);
    REQUIRE_TRUE(metadata.entries[2].encoding == flitzzip::ArchivePathEncoding::Utf8);
    REQUIRE_EQ(metadata.entries[0].size, 3U);
    REQUIRE_EQ(metadata.entries[1].size, 1U);
    REQUIRE_EQ(metadata.entries[2].size, 0U);
    std::filesystem::remove_all(root);
}

// Purpose: Exercise the exact shared path-metadata cap without allocating a large cabinet.
TEST_CASE(cab_path_metadata_admission_arithmetic_is_bounded) {
    const auto cap = flitzzip::kMaxArchivePathMetadataBytes;
    REQUIRE_EQ(flitzzip::checked_add_archive_path_metadata_bytes(0U, 27U, "CAB paths"), 27U);
    REQUIRE_EQ(flitzzip::checked_add_archive_path_metadata_bytes(cap - 27U, 27U, "CAB paths"), cap);
    REQUIRE_EQ(flitzzip::checked_add_archive_path_metadata_bytes(cap, 0U, "CAB paths"), cap);
    const auto refuse = [](std::uint64_t total, std::uint64_t bytes, std::string_view expected) {
        bool rejected = false;
        try {
            (void)flitzzip::checked_add_archive_path_metadata_bytes(total, bytes, "CAB paths");
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string_view(error.what()), expected);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };
    refuse(cap - 10U, 11U, "CAB paths exceeds FlitzZip path metadata limit");
    refuse(std::numeric_limits<std::uint64_t>::max(), 1U, "CAB paths metadata byte count overflows");
}

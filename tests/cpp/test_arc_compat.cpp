#include "test_compat_fixture.hpp"
#include "test_archive_time.hpp"
#include "test_util.hpp"
#include "test_source_session.hpp"
#include "test_stream_progress.hpp"

#include "arc/arc_adapter.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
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
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

struct ArcFixtureEntry {
    std::string name;
    std::vector<unsigned char> payload;
    std::uint8_t method = 2;
    std::optional<std::uint16_t> crc_override;
    std::uint16_t dos_date = 0;
    std::uint16_t dos_time = 0;
};

// Purpose: Append one little-endian 16-bit fixture field.
// Inputs: `bytes` is the mutable ARC fixture and `value` is the unsigned field value.
// Outputs: Appends two bytes.
void append_le16(std::vector<unsigned char>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
}

// Purpose: Append one little-endian 32-bit fixture field.
// Inputs: `bytes` is the mutable ARC fixture and `value` is the unsigned field value.
// Outputs: Appends four bytes.
void append_le32(std::vector<unsigned char>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 24U) & 0xFFU));
}

// Purpose: Compute fixture CRC-16/ARC over payload bytes.
// Inputs: `bytes` is the fixture payload.
// Outputs: Returns the finalized CRC-16/ARC value.
std::uint16_t fixture_crc16(std::span<const unsigned char> bytes) {
    std::uint16_t crc = 0;
    for (const auto byte : bytes) {
        crc = static_cast<std::uint16_t>(crc ^ byte);
        for (int bit = 0; bit < 8; ++bit) {
            const bool carry = (crc & 1U) != 0U;
            crc = static_cast<std::uint16_t>(crc >> 1U);
            if (carry) {
                crc = static_cast<std::uint16_t>(crc ^ 0xA001U);
            }
        }
    }
    return crc;
}

// Purpose: Append one fixed-width ARC filename field.
// Inputs: `archive` is the mutable fixture and `name` is the ASCII path to encode.
// Outputs: Appends exactly 13 bytes or throws through the test assertion framework.
void append_arc_name(std::vector<unsigned char>& archive, const std::string& name) {
    REQUIRE_TRUE(name.size() <= 13U);
    archive.insert(archive.end(), name.begin(), name.end());
    archive.resize(archive.size() + (13U - name.size()), 0);
}

// Purpose: Append one ARC entry header and payload.
// Inputs: `archive` is the mutable fixture, and `entry` supplies wire metadata and payload.
// Outputs: Appends one complete ARC member.
void append_arc_entry(std::vector<unsigned char>& archive, const ArcFixtureEntry& entry) {
    const auto size = static_cast<std::uint32_t>(entry.payload.size());
    const auto crc = entry.crc_override.value_or(fixture_crc16(entry.payload));
    archive.push_back(0x1A);
    archive.push_back(entry.method);
    append_arc_name(archive, entry.name);
    append_le32(archive, size);
    append_le16(archive, entry.dos_date);
    append_le16(archive, entry.dos_time);
    append_le16(archive, crc);
    if (entry.method != 1U) {
        append_le32(archive, size);
    }
    archive.insert(archive.end(), entry.payload.begin(), entry.payload.end());
}

// Purpose: Build a minimal ARC archive with supplied local entries.
// Inputs: `entries` are exact local-entry fixtures.
// Outputs: Returns ARC bytes ending in the standard `0x1A 0x00` end marker.
std::vector<unsigned char> make_arc_archive(const std::vector<ArcFixtureEntry>& entries) {
    std::vector<unsigned char> archive;
    for (const auto& entry : entries) {
        append_arc_entry(archive, entry);
    }
    archive.push_back(0x1A);
    archive.push_back(0x00);
    return archive;
}

// Purpose: Write one byte vector to disk for ARC fixtures.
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

// Purpose: Require malformed ARC metadata to fail during preflight without publishing output.
// Inputs: Exact fixture bytes and a required diagnostic fragment.
// Outputs: Verifies ArchiveError identity and an absent extraction destination.
void require_arc_rejection_before_output(const std::filesystem::path& archive, const std::filesystem::path& destination,
                                         std::string_view diagnostic) {
    bool rejected = false;
    try {
        (void)flitzzip::extract_arc(archive, destination, false);
    } catch (const flitzzip::ArchiveError& error) {
        rejected = std::string_view(error.what()).find(diagnostic) != std::string_view::npos;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(destination));
}

void check_arc_extraction_cancellation(bool validation) {
    const auto root = test_temp_dir(validation ? "arc-validation-cancellation" : "arc-window-cancellation");
    const auto archive = root / "payload.arc";
    const auto expected = flitzzip_test::stream_cancellation_payload();
    write_binary_file(
        archive, make_arc_archive({ArcFixtureEntry{.name = "payload", .payload = {expected.begin(), expected.end()}}}));
    if (validation) {
        flitzzip_test::require_validation_cancellation(archive, root / "out", "payload", expected,
                                                       &flitzzip::extract_arc);
    } else {
        flitzzip_test::require_stream_window_cancellation(archive, root / "out", "payload", expected,
                                                          &flitzzip::extract_arc);
    }
}

}  // namespace

// Purpose: Check ARC's DOS dates for both stored header layouts and publication modes.
// Inputs: Two valid members with distinct local dates and the same payload.
// Outputs: Both modes restore the payload and the modification time of each member.
TEST_CASE(arc_restore_preserves_dos_modification_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("arc-dos-times");
    const auto archive = root / "input.arc";
    constexpr auto date = static_cast<std::uint16_t>((62U << 9U) | (1U << 5U) | 1U);
    write_binary_file(archive,
                      make_arc_archive({{.name = "old.txt", .payload = {'X'}, .method = 1, .dos_date = date},
                                        {.name = "new.txt", .payload = {'X'}, .dos_date = date, .dos_time = 1}}));
    std::tm local{};
    local.tm_year = 142;
    local.tm_mday = 1;
    local.tm_isdst = -1;
    const auto midnight = sys_seconds{seconds{std::mktime(&local)}};
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                   [&](const flitzzip::ExtractionDestination& target) {
                                                       (void)flitzzip::extract_arc(archive, target.directory,
                                                                                   target.overwrite);
                                                   });
        REQUIRE_EQ(std::filesystem::last_write_time(output / "old.txt"), flitzzip_test::filesystem_time(midnight));
        REQUIRE_EQ(std::filesystem::last_write_time(output / "new.txt"),
                   flitzzip_test::filesystem_time(midnight + seconds{2}));
        REQUIRE_EQ(read_text_file(output / "old.txt"), "X");
        REQUIRE_EQ(read_text_file(output / "new.txt"), "X");
    }
    std::filesystem::remove_all(root);
}

TEST_CASE(arc_extraction_validation_is_cancellable) {
    check_arc_extraction_cancellation(true);
}

TEST_CASE(arc_extraction_payload_windows_are_cancellable) {
    check_arc_extraction_cancellation(false);
}

// Purpose: Verify native ARC extraction for unpacked method-1 and method-2 files.
// Inputs: A handcrafted ARC fixture with old and new unpacked entries.
// Outputs: Throws if detection, extraction, or payload restoration fails.
TEST_CASE(arc_extracts_unpacked_files) {
    const auto root = test_temp_dir("arc-unpacked");
    const auto archive = root / "sample.arc";
    write_binary_file(archive,
                      make_arc_archive({
                          ArcFixtureEntry{.name = "hello.txt", .payload = {'h', 'e', 'l', 'l', 'o'}, .method = 2},
                          ArcFixtureEntry{.name = "old.txt", .payload = {'o', 'l', 'd'}, .method = 1},
                      }));

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Arc);
    const auto info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Arc);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(!info.can_create);

    const auto output = root / "out";
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Arc);
    REQUIRE_TRUE(verify != nullptr);
    const auto verified = verify(archive, {}, {});
    REQUIRE_EQ(verified.entries, 2U);
    REQUIRE_EQ(verified.output_bytes, 8U);
    REQUIRE_EQ(verified.input_bytes, std::filesystem::file_size(archive));
    REQUIRE_TRUE(!std::filesystem::exists(output));
    const auto stats = flitzzip::extract_arc(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(2));
    REQUIRE_EQ(read_text_file(output / "hello.txt"), std::string("hello"));
    REQUIRE_EQ(read_text_file(output / "old.txt"), std::string("old"));
    flitzzip_test::export_compat_fixture(archive, output);
    std::filesystem::remove_all(root);
}

// Purpose: Reject ambiguous ARC output aliases without changing complete logical verification.
// Inputs: Two independently framed stored entries and a separate single leading-space member.
// Outputs: Both payloads verify; direct and staged extraction refuse the pair and preserve the exact single name.
TEST_CASE(arc_materialization_alias_pairs_preserve_verification_and_prevent_output) {
    const auto root = test_temp_dir("arc-materialization-aliases");
    const auto archive = root / "pair.arc";
    write_binary_file(
        archive, make_arc_archive({{.name = "plain.txt", .payload = {'a'}}, {.name = " plain.txt", .payload = {'b'}}}));
    const auto verified = flitzzip::verify_arc(archive);
    REQUIRE_EQ(verified.entries, 2U);
    REQUIRE_EQ(verified.output_bytes, 2U);
    const auto absent = root / "absent";
    const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
        bool alias = false;
        try {
            flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                       [&](const flitzzip::ExtractionDestination& target) {
                                                           (void)flitzzip::extract_arc(archive, target.directory,
                                                                                       target.overwrite);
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
    const auto single = root / "single.arc";
    write_binary_file(single, make_arc_archive({{.name = " leading.txt", .payload = {'b'}}}));
    const auto positive = root / "positive";
    REQUIRE_EQ(flitzzip::extract_arc(single, positive, false).entries, 1U);
    const auto entry = std::filesystem::directory_iterator(positive)->path();
    REQUIRE_EQ(entry.filename().string(), " leading.txt");
    REQUIRE_EQ(read_text_file(entry), "b");
    REQUIRE_EQ(count_regular_files(positive), 1U);
    std::filesystem::remove_all(root);
}

// Purpose: Retain one ARC source identity across its metadata and payload passes.
// Inputs: An independently framed stored entry. Outputs: Exact bytes, real sharing refusal and failure recovery.
TEST_CASE(archive_source_session_arc) {
    const auto root = test_temp_dir("arc-source-session");
    const auto archive = root / "input.arc";
    write_binary_file(archive, make_arc_archive({ArcFixtureEntry{.name = "payload", .payload = {'a', 'r', 'c'}}}));
    flitzzip_test::require_archive_source_session(archive, root, "payload", "arc", &flitzzip::extract_arc);
}

#ifdef _WIN32
// Deny the second extraction read on the already admitted source after a
// successful validation pass and one complete staged plaintext window.
TEST_CASE(arc_held_second_pass_read_refusal_preserves_existing_output) {
    const auto root = test_temp_dir("arc-held-second-pass-refusal");
    const auto archive = root / "payload.arc";
    const auto destination = root / "out";
    const auto target = destination / "payload";
    constexpr std::size_t window = 65536U;
    constexpr std::size_t header = 29U;  // method 2 fixture header
    std::vector<unsigned char> payload(2U * window + 31U);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<unsigned char>((i * 29U + i / 251U) & 0xFFU);
    }
    const auto wire = make_arc_archive({ArcFixtureEntry{.name = "payload", .payload = payload}});
    REQUIRE_EQ(wire.size(), header + payload.size() + 2U);
    write_binary_file(archive, wire);
    std::filesystem::create_directories(destination);
    write_text_file(target, "previous destination");

    flitzzip::windows_detail::HandleOwner blocker;
    OVERLAPPED position{};
    position.Offset = static_cast<DWORD>(header + window + 3U);
    bool locked = false;
    bool refused = false;
    try {
        (void)flitzzip::extract_arc(archive, destination, true, [&](const auto& snapshot) {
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
        refused = std::string_view(error.what()) == "ARC file payload is truncated";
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
    const auto stats = flitzzip::extract_arc(archive, destination, true);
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

// Purpose: Exercise ARC framing boundaries before payload parsing or destination publication.
// Inputs: Empty, partial, mis-marked, truncated, size-inconsistent, nameless, extent-invalid, and trailing fixtures,
// including structural failures with a mismatched payload CRC.
// Outputs: Each exact malformed archive fails with its structural diagnostic and leaves no output tree.
TEST_CASE(arc_structural_header_boundaries_fail_before_publication) {
    const auto root = test_temp_dir("arc-structural-boundaries");
    auto mismatched = make_arc_archive({ArcFixtureEntry{.name = "size.txt", .payload = {'x'}}});
    mismatched[25] = 2U;
    auto nameless = make_arc_archive({ArcFixtureEntry{.name = "", .payload = {'x'}}});
    auto oversized = make_arc_archive({ArcFixtureEntry{.name = "extent.txt", .payload = {'x'}}});
    oversized[15] = 32U;
    auto mismatched_bad_crc =
        make_arc_archive({ArcFixtureEntry{.name = "size.txt", .payload = {'x'}, .crc_override = 0x1234U}});
    mismatched_bad_crc[25] = 2U;
    auto oversized_bad_crc =
        make_arc_archive({ArcFixtureEntry{.name = "extent.txt", .payload = {'x'}, .crc_override = 0x1234U}});
    oversized_bad_crc[15] = 32U;
    auto trailing = make_arc_archive({});
    trailing.push_back(0x7FU);
    const std::vector<std::pair<std::vector<unsigned char>, std::string_view>> cases{
        {{}, "missing the end marker"},
        {{0x1A}, "header prefix extends past"},
        {{0x00, 0x00}, "malformed ARC header marker"},
        {{0x1A, 0x01}, "old header extends past"},
        {{0x1A, 0x02}, "ARC header extends past"},
        {std::move(mismatched), "mismatched compressed and original sizes"},
        {std::move(nameless), "ARC entry name is empty"},
        {std::move(oversized), "payload extends past"},
        {std::move(trailing), "trailing data after the end marker"},
        {std::move(mismatched_bad_crc), "mismatched compressed and original sizes"},
        {std::move(oversized_bad_crc), "payload extends past"},
    };
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const auto archive = root / (std::to_string(index) + ".arc");
        write_binary_file(archive, cases[index].first);
        require_arc_rejection_before_output(archive, root / ("out-" + std::to_string(index)), cases[index].second);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify ARC extraction refuses existing output files unless overwrite is explicit.
// Inputs: An unpacked ARC entry whose target already exists.
// Outputs: Throws if overwrite refusal is bypassed or existing content changes.
TEST_CASE(arc_extract_rejects_overwrite_by_default) {
    const auto root = test_temp_dir("arc-overwrite");
    const auto archive = root / "sample.arc";
    write_binary_file(archive, make_arc_archive({ArcFixtureEntry{.name = "same.txt", .payload = {'n', 'e', 'w'}}}));
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_text_file(output / "same.txt", "old");

    bool rejected = false;
    try {
        (void)flitzzip::extract_arc(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "same.txt"), std::string("old"));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ARC extraction rejects unsafe embedded paths before publication.
// Inputs: An unpacked ARC entry with parent-directory traversal.
// Outputs: Throws if extraction succeeds or writes outside the destination.
TEST_CASE(arc_extract_rejects_unsafe_paths) {
    const auto root = test_temp_dir("arc-unsafe-path");
    const auto archive = root / "unsafe.arc";
    write_binary_file(archive, make_arc_archive({ArcFixtureEntry{.name = "..\\evil.txt", .payload = {'x'}}}));

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_arc(archive, output, true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "evil.txt"));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify compressed ARC methods fail explicitly until a vetted decoder exists.
// Inputs: A valid ARC header using compression method 3.
// Outputs: Throws if unsupported compressed ARC data is accepted or publishes output.
TEST_CASE(arc_extract_rejects_compressed_methods_without_output) {
    const auto root = test_temp_dir("arc-compressed-method");
    const auto archive = root / "compressed.arc";
    write_binary_file(archive,
                      make_arc_archive({ArcFixtureEntry{.name = "packed.txt", .payload = {'x'}, .method = 3}}));

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_arc(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ARC CRC mismatches fail readback and prevent output publication.
// Inputs: An unpacked ARC entry with a deliberately incorrect payload CRC.
// Outputs: Throws if corrupt payload is extracted or leaves final files behind.
TEST_CASE(arc_extract_rejects_payload_crc_mismatch_without_output) {
    const auto root = test_temp_dir("arc-crc-mismatch");
    const auto archive = root / "bad-crc.arc";
    write_binary_file(
        archive,
        make_arc_archive({ArcFixtureEntry{.name = "bad.txt", .payload = {'b', 'a', 'd'}, .crc_override = 0x1234U}}));

    bool verification_rejected = false;
    try {
        (void)flitzzip::verify_arc(archive);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("payload CRC mismatch") != std::string_view::npos);
        verification_rejected = true;
    }
    REQUIRE_TRUE(verification_rejected);

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_arc(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

#include "core/file_publish.hpp"
#include "core/archive_inspection.hpp"
#include "core/file_manifest.hpp"
#include "core/windows_directory.hpp"
#include <memory>
#include "core/path_safety.hpp"
#include "core/stream_archive_path.hpp"
#include "core/file_size.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "test_util.hpp"

#include <chrono>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>
#include <windows.h>
#include <algorithm>
#include <array>

namespace {

// Purpose: Snapshot Windows file identity without retaining a handle that could prevent publication.
// Inputs: `path` names an ordinary test payload on the local test volume.
// Outputs: Returns its volume and file identifier; fails the test if the snapshot cannot be read.
BY_HANDLE_FILE_INFORMATION publication_file_identity(const std::filesystem::path& path) {
    const auto handle =
        CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    REQUIRE_TRUE(handle != INVALID_HANDLE_VALUE);
    BY_HANDLE_FILE_INFORMATION identity{};
    const auto queried = GetFileInformationByHandle(handle, &identity);
    CloseHandle(handle);
    REQUIRE_TRUE(queried != 0);
    return identity;
}

}  // namespace

// Purpose: Keep test filesystem I/O independent of the temporary root's length, Unicode text and prefix form.
// Inputs: A nested Unicode parent beyond MAX_PATH in ordinary and extended Windows representations.
// Outputs: Creates, writes, reads and recreates the same owned directory without changing host configuration.
TEST_CASE(test_temporary_directories_support_long_unicode_roots) {
    const auto root = test_temp_dir("temporary-path-contract");
    auto parent = flitzzip::windows_regular_path(root) / L"temporary \u65e5\u672c \U0001f680";
    while (parent.native().size() < 320U)
        parent /= std::wstring(60U, L'p');
    for (const auto& candidate : {parent, std::filesystem::path(flitzzip::windows_api_path(parent))}) {
        const auto directory = test_temp_dir("nested", candidate);
        REQUIRE_TRUE(directory.native().starts_with(L"\\\\?\\"));
        const auto file = directory / L"payload \u03a9.txt";
        {
            std::ofstream output(file, std::ios::binary);
            REQUIRE_TRUE(output.is_open());
            output << "exact payload";
            output.close();
            REQUIRE_TRUE(!output.fail());
        }
        {
            std::ifstream input(file, std::ios::binary);
            REQUIRE_TRUE(input.is_open());
            const std::string bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
            REQUIRE_EQ(bytes, "exact payload");
        }
        REQUIRE_EQ(test_temp_dir("nested", candidate), directory);
        REQUIRE_TRUE(std::filesystem::is_empty(directory));
    }
    std::filesystem::remove_all(root);
}

// Purpose: Resolve long extraction-root aliases identically without relaxing archive-entry containment.
// Inputs: One real Unicode destination in ordinary, extended, trailing-separator and dot-component forms.
// Outputs: Every alias reaches the same payload; traversal and absolute archive entries remain rejected.
TEST_CASE(path_safety_long_destination_aliases_preserve_containment) {
    const auto root = test_temp_dir("destination-aliases");
    auto parent = flitzzip::windows_regular_path(root) / L"destination \u65e5\u672c";
    while (parent.native().size() < 320U)
        parent /= std::wstring(60U, L'p');
    const auto io_parent = std::filesystem::path(flitzzip::windows_api_path(parent));
    std::filesystem::create_directories(io_parent / "inside");
    {
        std::ofstream payload(io_parent / "inside" / "file.txt", std::ios::binary);
        REQUIRE_TRUE(payload.is_open());
        payload << "unchanged";
        payload.close();
        REQUIRE_TRUE(!payload.fail());
    }
    for (const auto& alias : {parent, parent / ".", std::filesystem::path(parent.native() + L"\\"), io_parent,
                              io_parent / ".", std::filesystem::path(io_parent.native() + L"\\")}) {
        const auto target = flitzzip::safe_join_archive_path(alias, "inside/file.txt");
        REQUIRE_TRUE(std::filesystem::equivalent(std::filesystem::path(flitzzip::windows_api_path(target)),
                                                 io_parent / "inside" / "file.txt"));
        for (const auto* name : {"../outside.txt", "inside/../../outside.txt", "/absolute.txt", "C:/absolute.txt"}) {
            bool rejected = false;
            try {
                (void)flitzzip::safe_join_archive_path(alias, name);
            } catch (const flitzzip::SecurityError&) {
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Keep Win32 path conversion independent of long-path registry settings and locale.
// Inputs: Normal drive, UNC, already-extended, relative-component, and device-namespace paths.
// Outputs: Preserves filesystem meaning with extended syntax and rejects non-filesystem namespaces.
TEST_CASE(windows_api_path_normalizes_filesystem_roots) {
    REQUIRE_EQ(flitzzip::windows_api_path(L"C:/root/one/../file.txt"), L"\\\\?\\C:\\root\\file.txt");
    REQUIRE_EQ(flitzzip::windows_api_path(L"\\\\server\\share\\file.txt"), L"\\\\?\\UNC\\server\\share\\file.txt");
    REQUIRE_EQ(flitzzip::windows_api_path(L"\\\\?\\C:\\root\\file.txt"), L"\\\\?\\C:\\root\\file.txt");
    REQUIRE_EQ(flitzzip::windows_api_path(L"\\\\?\\C:\\root\\nested/file.txt"), L"\\\\?\\C:\\root\\nested\\file.txt");
    REQUIRE_EQ(flitzzip::windows_api_path(L"\\\\?\\UNC\\server\\share\\file.txt"),
               L"\\\\?\\UNC\\server\\share\\file.txt");
    REQUIRE_EQ(flitzzip::windows_regular_path(L"\\\\?\\C:\\root\\file.txt"), L"C:\\root\\file.txt");
    REQUIRE_EQ(flitzzip::windows_regular_path(L"\\\\?\\UNC\\server\\share\\file.txt"), L"\\\\server\\share\\file.txt");
    REQUIRE_EQ(flitzzip::windows_regular_path(L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume1"),
               L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume1");
    for (const auto* path : {L"\\\\.\\PhysicalDrive0", L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume1"}) {
        bool rejected = false;
        try {
            static_cast<void>(flitzzip::windows_api_path(path));
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
}

// Purpose: Reject path representations that Win32 cannot consume as one complete filesystem pathname.
// Inputs: Embedded-NUL and oversized absolute paths without any filesystem writes.
// Outputs: Requires explicit rejection rather than truncation or reliance on host long-path configuration.
TEST_CASE(windows_api_path_rejects_unrepresentable_paths) {
    auto embedded_nul = std::wstring(L"C:\\root\\file");
    embedded_nul.push_back(L'\0');
    embedded_nul += L"hidden.txt";
    for (const auto& path :
         {embedded_nul, L"C:\\" + std::wstring(32760U, L'a'), L"C:\\" + std::wstring(32764U, L'a')}) {
        bool refused = false;
        try {
            static_cast<void>(flitzzip::windows_api_path(std::filesystem::path(path)));
        } catch (const std::invalid_argument&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
    }
}

// Purpose: Reject embedded NUL before publication reserves anything at the truncated prefix pathname.
// Inputs: A missing target followed by embedded NUL and suffix text in the native path value.
// Outputs: Rejects file and directory transactions while leaving the selected parent empty.
TEST_CASE(file_publish_rejects_nul_before_path_resolution) {
    const auto root = test_temp_dir("publish-nul");
    auto name = (root / "target").native();
    name.push_back(L'\0');
    name += L"suffix";
    for (const bool directory : {false, true}) {
        bool refused = false;
        try {
            if (directory) {
                const flitzzip::DirectoryPublishTransaction transaction{std::filesystem::path(name)};
            } else {
                const flitzzip::FilePublishTransaction transaction{std::filesystem::path(name)};
            }
        } catch (const std::invalid_argument&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
        REQUIRE_TRUE(std::filesystem::is_empty(root));
    }
    std::filesystem::remove_all(root);
}

// Purpose: Preserve exact payload identity and reservation cleanup beyond the legacy Windows path limit.
// Inputs: Long Unicode destinations and normal, overwritten, refused, and abandoned private file transactions.
// Outputs: Publishes the original file identity with exact bytes and leaves no temporary publication directories.
TEST_CASE(file_publish_long_paths_preserve_identity_and_cleanup) {
    const auto root = test_temp_dir("publish-long-path");
    auto parent = root;
    while (parent.native().size() < 320U)
        parent /= std::wstring(60U, L'p');
    const auto target = parent / L"\u65e5\u672c-\U0001f680.txt";
    const auto target_io = std::filesystem::path(flitzzip::windows_api_path(target));
    for (const bool overwrite : {false, true}) {
        flitzzip::FilePublishTransaction transaction(target);
        const auto stage = transaction.staging_path();
        REQUIRE_TRUE(stage.native().size() > 320U);
        std::ofstream(stage, std::ios::binary) << (overwrite ? "replacement" : "original");
        const auto before = publication_file_identity(stage);
        transaction.commit(overwrite);
        const auto after = publication_file_identity(target_io);
        REQUIRE_EQ(before.dwVolumeSerialNumber, after.dwVolumeSerialNumber);
        REQUIRE_EQ(before.nFileIndexHigh, after.nFileIndexHigh);
        REQUIRE_EQ(before.nFileIndexLow, after.nFileIndexLow);
        REQUIRE_TRUE(!std::filesystem::exists(stage.parent_path()));
        std::ifstream input(target_io, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), overwrite ? "replacement" : "original");
    }
    for (const bool commit : {false, true}) {
        std::filesystem::path stage;
        bool refused = false;
        {
            flitzzip::FilePublishTransaction transaction(target);
            stage = transaction.staging_path();
            std::ofstream(stage, std::ios::binary) << "unpublished";
            if (commit) {
                try {
                    transaction.commit(false);
                } catch (const flitzzip::SecurityError&) {
                    refused = true;
                }
            }
        }
        REQUIRE_EQ(refused, commit);
        REQUIRE_TRUE(!std::filesystem::exists(stage.parent_path()));
        std::ifstream input(target_io, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "replacement");
    }
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(target_io.parent_path()),
                             std::filesystem::directory_iterator{}),
               1);
    std::filesystem::remove_all(std::filesystem::path(flitzzip::windows_api_path(root)));
}

// Purpose: Prove private publication moves the original file rather than rewriting its payload.
// Inputs: Nested nonempty and empty Unicode staged files, existing destinations, and a fixed write timestamp.
// Outputs: Requires exact file identity, timestamp, and contents after publication, with private staging removed.
TEST_CASE(directory_publish_moves_payload_without_copying) {
    const auto root = test_temp_dir("publish-identity");
    for (const bool overwrite : {false, true}) {
        const auto destination = root / (overwrite ? "replace" : "new");
        flitzzip::DirectoryPublishTransaction transaction(destination);
        const auto stage = transaction.staging_directory();
        const auto relative = std::filesystem::path(u8"\u65e5\u672c/caf\u00e9.txt").lexically_normal();
        std::filesystem::create_directories((stage / relative).parent_path());
        std::ofstream(stage / relative, std::ios::binary) << "exact published bytes";
        std::ofstream(stage / "empty.txt", std::ios::binary).close();
        const auto timestamp = std::filesystem::file_time_type::clock::now() - std::chrono::hours(48);
        std::filesystem::last_write_time(stage / relative, timestamp);
        const auto before = publication_file_identity(stage / relative);
        const auto empty_before = publication_file_identity(stage / "empty.txt");
        const auto written_time = std::filesystem::last_write_time(stage / relative);
        if (overwrite) {
            std::filesystem::create_directories((destination / relative).parent_path());
            std::ofstream(destination / relative, std::ios::binary) << "old bytes";
        }
        transaction.publish(overwrite);
        const auto after = publication_file_identity(destination / relative);
        const auto empty_after = publication_file_identity(destination / "empty.txt");
        REQUIRE_EQ(before.dwVolumeSerialNumber, after.dwVolumeSerialNumber);
        REQUIRE_EQ(before.nFileIndexHigh, after.nFileIndexHigh);
        REQUIRE_EQ(before.nFileIndexLow, after.nFileIndexLow);
        REQUIRE_EQ(empty_before.nFileIndexHigh, empty_after.nFileIndexHigh);
        REQUIRE_EQ(empty_before.nFileIndexLow, empty_after.nFileIndexLow);
        REQUIRE_EQ(std::filesystem::last_write_time(destination / relative), written_time);
        std::ifstream input(destination / relative, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "exact published bytes");
        REQUIRE_TRUE(!std::filesystem::exists(stage));
    }
}

// Purpose: Preserve publication of read-only staged files when moving instead of copying payloads.
// Inputs: One complete private file marked read-only before directory publication.
// Outputs: Publishes exact bytes and removes private staging without requiring writable source attributes.
TEST_CASE(directory_publish_accepts_read_only_payload) {
    const auto root = test_temp_dir("publish-readonly");
    const auto destination = root / "output";
    flitzzip::DirectoryPublishTransaction transaction(destination);
    const auto stage = transaction.staging_directory();
    const auto source = stage / "readonly.txt";
    std::ofstream(source, std::ios::binary) << "read-only payload";
    REQUIRE_TRUE(SetFileAttributesW(source.c_str(), FILE_ATTRIBUTE_READONLY) != 0);
    const auto before = publication_file_identity(source);
    transaction.publish(false);
    const auto target = destination / "readonly.txt";
    const auto after = publication_file_identity(target);
    REQUIRE_EQ(before.dwVolumeSerialNumber, after.dwVolumeSerialNumber);
    REQUIRE_EQ(before.nFileIndexHigh, after.nFileIndexHigh);
    REQUIRE_EQ(before.nFileIndexLow, after.nFileIndexLow);
    std::ifstream input(target, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "read-only payload");
    REQUIRE_TRUE(!std::filesystem::exists(stage));
    input.close();
    REQUIRE_TRUE((GetFileAttributesW(target.c_str()) & FILE_ATTRIBUTE_READONLY) == 0U);
}

// Purpose: Prevent private read-only normalization from changing a file outside the publication transaction.
// Inputs: A read-only caller-owned file hard-linked into the private staging directory.
// Outputs: Rejects and cleans the alias without changing outside attributes, identity, bytes or final paths.
TEST_CASE(directory_publish_read_only_alias_keeps_attributes) {
    const auto root = test_temp_dir("publish-readonly-alias");
    const auto outside = root / "outside.txt";
    std::ofstream(outside, std::ios::binary) << "outside payload";
    REQUIRE_TRUE(SetFileAttributesW(outside.c_str(), FILE_ATTRIBUTE_READONLY) != 0);
    const auto before = publication_file_identity(outside);
    std::filesystem::path quarantine;
    bool rejected = false;
    {
        flitzzip::DirectoryPublishTransaction transaction(root / "output");
        quarantine = transaction.staging_directory();
        std::filesystem::create_hard_link(outside, quarantine / "alias.txt");
        try {
            transaction.publish(false);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
    }
    const auto attributes = GetFileAttributesW(outside.c_str());
    const auto after = publication_file_identity(outside);
    // Restore only the test-owned external file after the complete production cleanup has run.
    REQUIRE_TRUE(SetFileAttributesW(outside.c_str(), FILE_ATTRIBUTE_NORMAL) != 0);
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE((attributes & FILE_ATTRIBUTE_READONLY) != 0U);
    REQUIRE_EQ(after.dwVolumeSerialNumber, before.dwVolumeSerialNumber);
    REQUIRE_EQ(after.nFileIndexHigh, before.nFileIndexHigh);
    REQUIRE_EQ(after.nFileIndexLow, before.nFileIndexLow);
    REQUIRE_TRUE(!std::filesystem::exists(quarantine));
    REQUIRE_EQ(std::filesystem::hard_link_count(outside), 1U);
    REQUIRE_TRUE(!std::filesystem::exists(root / "output" / "alias.txt"));
    std::ifstream input(outside, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "outside payload");
}

// Purpose: Remove read-only private files when a transaction is abandoned or unwinds after failed inspection.
// Inputs: Nested Unicode staging files, directory attributes and an exception after complete staging.
// Outputs: Removes all private bytes while leaving the previously absent destination absent in both lifetime paths.
TEST_CASE(directory_publish_read_only_abandonment_cleans_quarantine) {
    struct InspectionFailure {};
    for (const bool unwind : {false, true}) {
        const auto root = test_temp_dir(unwind ? "readonly-quarantine-unwind" : "readonly-quarantine-return");
        const auto destination = root / "output";
        std::filesystem::path quarantine;
        bool unwound = false;
        try {
            flitzzip::DirectoryPublishTransaction transaction(destination);
            quarantine = transaction.staging_directory();
            const auto nested = quarantine / L"\u65e5\u672c";
            std::filesystem::create_directory(nested);
            const auto payload = nested / L"caf\u00e9.txt";
            std::ofstream(payload, std::ios::binary) << "private decoded payload";
            REQUIRE_TRUE(SetFileAttributesW(payload.c_str(), FILE_ATTRIBUTE_READONLY) != 0);
            REQUIRE_TRUE(SetFileAttributesW(nested.c_str(), FILE_ATTRIBUTE_READONLY) != 0);
            if (unwind)
                throw InspectionFailure{};
        } catch (const InspectionFailure&) {
            unwound = true;
        }
        REQUIRE_EQ(unwound, unwind);
        REQUIRE_TRUE(!std::filesystem::exists(quarantine));
        REQUIRE_EQ(flitzzip::inspect_path_object(destination), flitzzip::PathObject::Missing);
        std::filesystem::remove_all(root);
    }
}

// Purpose: Keep quarantine ownership exclusive when publication stops copying the payload.
// Inputs: A staged hard link to an existing caller-owned file.
// Outputs: Rejects publication and preserves the outside file without a final destination alias.
TEST_CASE(directory_publish_rejects_shared_file_identity) {
    const auto root = test_temp_dir("publish-linked");
    const auto outside = root / "original.txt";
    std::ofstream(outside, std::ios::binary) << "original bytes";
    const auto destination = root / "output";
    bool rejected = false;
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        std::filesystem::create_hard_link(outside, transaction.staging_directory() / "alias.txt");
        try {
            transaction.publish(false);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(destination / "alias.txt"));
    REQUIRE_EQ(std::filesystem::hard_link_count(outside), 1U);
    std::ifstream input(outside, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "original bytes");
}

// Purpose: Exercise one-decode publication policy independently of any archive adapter or GUI state.
// Inputs: Both validation settings, optional inspection, and overwrite enabled on the final destination.
// Outputs: Decodes once, never overwrites inside quarantine, inspects before final visibility, and publishes exact
// bytes.
TEST_CASE(extraction_publication_decodes_once_with_captured_policy) {
    const auto root = test_temp_dir("extract-publication-policy");
    for (const bool validate : {false, true}) {
        for (const bool inspect : {false, true}) {
            const auto destination = root / (std::to_string(validate) + std::to_string(inspect));
            int decodes = 0;
            int inspections = 0;
            std::filesystem::path decoded_path;
            std::function<void(const std::filesystem::path&)> inspector;
            if (inspect) {
                inspector = [&](const auto& path) {
                    ++inspections;
                    REQUIRE_EQ(path, decoded_path);
                    REQUIRE_TRUE(!std::filesystem::exists(destination / "file.txt"));
                    REQUIRE_EQ(std::filesystem::file_size(path / "file.txt"), 7U);
                };
            }
            flitzzip::extract_with_publication(
                {.destination = destination, .overwrite = true, .validate_before_publish = validate},
                [&](const auto& path, bool overwrite) {
                    ++decodes;
                    decoded_path = path;
                    REQUIRE_EQ(overwrite, !validate && !inspect);
                    REQUIRE_EQ(path == destination, !validate && !inspect);
                    std::filesystem::create_directories(path);
                    std::ofstream(path / "file.txt", std::ios::binary) << "payload";
                },
                inspector);
            REQUIRE_EQ(decodes, 1);
            REQUIRE_EQ(inspections, inspect ? 1 : 0);
            REQUIRE_EQ(std::filesystem::file_size(destination / "file.txt"), 7U);
            if (validate || inspect)
                REQUIRE_TRUE(!std::filesystem::exists(decoded_path));
        }
    }
}

// Purpose: Prevent late decode, inspection, or cancellation failures from exposing final extracted files.
// Inputs: A simulated two-file adapter, existing output, and exceptions at each pre-publication boundary.
// Outputs: Preserves existing bytes, withholds new files, invokes decoding once, and cleans private staging.
TEST_CASE(extraction_publication_failure_keeps_final_files_unchanged) {
    const auto root = test_temp_dir("extract-publication-failure");
    for (const int failure : {0, 1, 2}) {
        const auto destination = root / std::to_string(failure);
        std::filesystem::create_directories(destination);
        std::ofstream(destination / "existing.txt", std::ios::binary) << "old";
        std::filesystem::path stage;
        int decodes = 0;
        bool cancelled = false;
        bool rejected = false;
        try {
            flitzzip::extract_with_publication(
                {.destination = destination, .overwrite = true, .validate_before_publish = true},
                [&](const auto& path, bool overwrite) {
                    REQUIRE_TRUE(!overwrite);
                    ++decodes;
                    stage = path;
                    std::ofstream(path / "existing.txt", std::ios::binary) << "new";
                    std::ofstream(path / "added.txt", std::ios::binary) << "added";
                    if (failure == 0)
                        throw flitzzip::ArchiveError("late decode failure");
                },
                [&](const auto&) {
                    if (failure == 1)
                        throw flitzzip::ArchiveError("inspection failure");
                    cancelled = true;
                },
                [&] {
                    if (cancelled)
                        throw flitzzip::ArchiveError("operation cancelled");
                });
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(decodes, 1);
        REQUIRE_TRUE(!std::filesystem::exists(stage));
        REQUIRE_TRUE(!std::filesystem::exists(destination / "added.txt"));
        std::ifstream input(destination / "existing.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "old");
    }
}

// Purpose: Keep Unicode overwrite diagnostics and transaction cleanup equivalent to ASCII paths.
// Inputs: Existing Unicode files and new payloads in per-file and directory publication transactions.
// Outputs: Checks UTF-8 messages, preserved original bytes, explicit replacement, and absence of private leftovers.
TEST_CASE(file_publication_unicode_overwrite_diagnostics) {
    const auto root = test_temp_dir("publish-unicode") / L"caf\u00e9";
    std::filesystem::create_directories(root);
    const std::u8string utf8_name = u8"\u65e5\u672c-\U0001f680.txt";
    const std::string expected_name(utf8_name.begin(), utf8_name.end());
    const std::filesystem::path name(utf8_name);
    REQUIRE_EQ(flitzzip::path_diagnostic_utf8(name), expected_name);
    REQUIRE_EQ(flitzzip::path_diagnostic_utf8(std::filesystem::path{}), "");
    for (const bool directory : {false, true}) {
        const auto output = root / (directory ? "directory" : "file");
        std::filesystem::create_directories(output);
        const auto target = output / name;
        std::ofstream(target, std::ios::binary) << "old";
        bool refused = false;
        try {
            if (directory) {
                flitzzip::DirectoryPublishTransaction transaction(output);
                std::ofstream(transaction.staging_directory() / name, std::ios::binary) << "new";
                transaction.publish(false);
            } else {
                flitzzip::FilePublishTransaction transaction(target);
                std::ofstream(transaction.staging_path(), std::ios::binary) << "new";
                transaction.commit(false);
            }
        } catch (const flitzzip::SecurityError& error) {
            const std::string message(error.what());
            REQUIRE_TRUE(message.find("refusing to overwrite existing file:") != std::string::npos);
            REQUIRE_TRUE(message.find(expected_name) != std::string::npos);
            refused = true;
        }
        REQUIRE_TRUE(refused);
        {
            std::ifstream input(target, std::ios::binary);
            REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "old");
        }
        if (directory) {
            flitzzip::DirectoryPublishTransaction transaction(output);
            std::ofstream(transaction.staging_directory() / name, std::ios::binary) << "new";
            transaction.publish(true);
        } else {
            flitzzip::FilePublishTransaction transaction(target);
            std::ofstream(transaction.staging_path(), std::ios::binary) << "new";
            transaction.commit(true);
        }
        {
            std::ifstream input(target, std::ios::binary);
            REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "new");
        }
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Reject non-ASCII case aliases before Windows can map them to the same output path.
// Inputs: UTF-8 file duplicates and a file/child conflict using upper- and lowercase A-umlaut.
// Outputs: Requires rejection on Windows and preserves distinct names on case-sensitive hosts.
TEST_CASE(path_set_rejects_unicode_case_aliases) {
    const std::string upper = "\xC3\x84";
    const std::string lower = "\xC3\xA4";
    const std::array cases{
        std::array{upper + ".txt", lower + ".txt"},
        std::array{upper, lower + "/child.txt"},
    };
    for (const auto& paths : cases) {
        const std::array<flitzzip::ArchivePathValidationEntry, 2> entries{{
            {.path = paths[0], .directory = false, .encoding = flitzzip::ArchivePathEncoding::Utf8},
            {.path = paths[1], .directory = false, .encoding = flitzzip::ArchivePathEncoding::Utf8},
        }};
        bool rejected = false;
        try {
            flitzzip::validate_archive_path_set(entries);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
#ifdef _WIN32
        REQUIRE_TRUE(rejected);
#else
        REQUIRE_TRUE(!rejected);
#endif
    }
}

// Purpose: Reject file/descendant conflicts even when punctuation siblings separate their sorted keys.
// Inputs: All permutations of a file parent, a valid sibling, and a nested child, plus a directory-parent control.
// Outputs: Requires rejection of every file-parent set and acceptance of the corresponding directory-parent set.
TEST_CASE(path_set_rejects_nonadjacent_file_descendants) {
    for (const auto* sibling : {"root/a-sibling", "root/a.sibling", "root/a sibling", "root/a!sibling"}) {
        const std::array<flitzzip::ArchivePathValidationEntry, 3> entries{{
            {.path = "root/a", .directory = false},
            {.path = sibling, .directory = false},
            {.path = "root/a/b.txt", .directory = false},
        }};
        std::array<std::size_t, 3> order{0U, 1U, 2U};
        do {
            std::vector<flitzzip::ArchivePathValidationEntry> permuted;
            for (const auto index : order) {
                permuted.push_back(entries[index]);
            }
            bool rejected = false;
            try {
                flitzzip::validate_archive_path_set(permuted);
            } catch (const flitzzip::SecurityError&) {
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
            for (auto& entry : permuted) {
                if (entry.path == "root/a") {
                    entry.directory = true;
                }
            }
            flitzzip::validate_archive_path_set(permuted);
        } while (std::next_permutation(order.begin(), order.end()));
    }
}

// Purpose: Keep borrowed native-index path validation identical to the existing owning path validator.
// Inputs: Stable owning strings covering normal paths, collisions, malformed components, and ordering controls.
// Outputs: Both synchronous validators agree on acceptance and the exact diagnostic for each refused roster.
TEST_CASE(path_set_borrowed_matches_owning_entries) {
    using Entry = flitzzip::ArchivePathValidationEntry;
    using Ref = flitzzip::BorrowedArchivePathValidationEntry;
    struct Outcome {
        bool refused{};
        std::string diagnostic;
    };
    const auto observe = [](const auto& validate) -> Outcome {
        try {
            validate();
            return {};
        } catch (const flitzzip::SecurityError& error) {
            return {.refused = true, .diagnostic = error.what()};
        }
    };
    const auto compare = [&](const std::vector<Entry>& entries, bool refused) {
        std::vector<Ref> borrowed;
        borrowed.reserve(entries.size());
        for (const auto& entry : entries) {
            borrowed.push_back(
                {.path = std::cref(entry.path), .directory = entry.directory, .encoding = entry.encoding});
        }
        const auto owning = observe([&] { flitzzip::validate_archive_path_set(entries); });
        const auto view = observe([&] { flitzzip::validate_borrowed_archive_path_set(borrowed); });
        REQUIRE_EQ(owning.refused, refused);
        REQUIRE_EQ(view.refused, owning.refused);
        REQUIRE_EQ(view.diagnostic, owning.diagnostic);
    };
    const auto file = [](const std::string& path) -> Entry {
        return {.path = path, .directory = false, .encoding = flitzzip::ArchivePathEncoding::Utf8};
    };
    compare({}, false);
    compare({{.path = "root", .directory = true}, file("root/child.txt")}, false);
    compare({file("root/second"), file("root/first")}, false);
    compare({file("root/a"), file("root/a")}, true);
    compare({file("root\\a"), file("root/a")}, true);
    compare({file("root/./a"), file("root/a")}, true);
    compare({file("root/a"), file("root/a"), file("../escape")}, true);
    for (const auto* invalid : {"", ".", "../escape", "/absolute", "C:drive", "root/CON", "root/trailing.",
                                "root/trailing ", "root/bad?name"}) {
        compare({file(invalid)}, true);
    }
    for (const auto* sibling : {"root/a-sibling", "root/a.sibling", "root/a sibling", "root/a!sibling"}) {
        std::array<std::size_t, 3> order{0U, 1U, 2U};
        const std::array entries{file("root/a"), file(sibling), file("root/a/b.txt")};
        do {
            std::vector<Entry> permuted;
            for (const auto index : order) {
                permuted.push_back(entries[index]);
            }
            compare(permuted, true);
            for (auto& entry : permuted) {
                if (entry.path == "root/a") {
                    entry.directory = true;
                }
            }
            compare(permuted, false);
        } while (std::next_permutation(order.begin(), order.end()));
    }
#ifdef _WIN32
    constexpr bool case_alias_refused = true;
#else
    constexpr bool case_alias_refused = false;
#endif
    compare({file("root/A"), file("root/a")}, case_alias_refused);
    compare({file("\xC3\x84.txt"), file("\xC3\xA4.txt")}, case_alias_refused);
}

// Purpose: Verify archive path traversal is rejected before extraction.
// Inputs: A relative path containing a `..` segment.
// Outputs: Throws if traversal is accepted.
TEST_CASE(path_safety_rejects_traversal) {
    const auto root = test_temp_dir("path-safety");
    bool rejected = false;
    try {
        (void)flitzzip::safe_join_archive_path(root, "../escape.txt");
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    std::filesystem::remove_all(root);
}

// Purpose: Verify diagnostic rendering is bounded and does not permit a raw ASCII control byte.
// Inputs: Complete C0 and DEL bytes, literal escape markers, ordinary paths and valid international UTF-8.
// Outputs: Core rendering is unambiguous and terminal presentation does not double-escape it.
TEST_CASE(path_safety_diagnostic_text_escapes_control_bytes_without_changing_printable_text) {
    const std::string controls("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0A\x0B\x0C\x0D\x0E\x0F"
                               "\x10\x11\x12\x13\x14\x15\x16\x17\x18\x19\x1A\x1B\x1C\x1D\x1E\x1F\x7F",
                               33U);
    const std::string expected =
        "\\x00\\x01\\x02\\x03\\x04\\x05\\x06\\x07\\x08\\x09\\x0A\\x0B\\x0C\\x0D\\x0E\\x0F"
        "\\x10\\x11\\x12\\x13\\x14\\x15\\x16\\x17\\x18\\x19\\x1A\\x1B\\x1C\\x1D\\x1E\\x1F\\x7F";
    REQUIRE_EQ(flitzzip::render_untrusted_path_diagnostic(controls), expected);
    REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(controls), expected);
    REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(expected), expected);
    const std::string printable = "C:\\folder\\file- \xCE\xB1\xCE\xB2-\xE6\x97\xA5.txt";
    REQUIRE_EQ(flitzzip::render_untrusted_path_diagnostic(printable), printable);
    REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(printable), printable);
    const std::string marker_text = "\\x1b\\x7F\\x00\\xZZ\\X41";
    const std::string marker_expected = "\\x5Cx1b\\x5Cx7F\\x5Cx00\\xZZ\\X41";
    REQUIRE_EQ(flitzzip::render_untrusted_path_diagnostic(marker_text), marker_expected);
    REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(marker_expected), marker_expected);
    REQUIRE_EQ(flitzzip::render_untrusted_path_diagnostic(std::string(128U * 1024U, 'a')),
               std::string(128U * 1024U, 'a'));
    REQUIRE_EQ(flitzzip::render_untrusted_path_diagnostic(std::string(128U * 1024U + 1U, 'a')),
               std::string("[over-budget diagnostic text omitted]"));
    REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(std::string(1024U * 1024U, 'b')),
               std::string(1024U * 1024U, 'b'));
    REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(std::string(1024U * 1024U + 1U, 'b')),
               std::string("[over-budget diagnostic text omitted]"));
}

// Purpose: Exercise path admission's early refusal branches with complete synthetic control-bearing fields.
// Inputs: Five absolute/drive/traversal classes, literal escape marker text and a valid international suffix.
// Outputs: Same SecurityError class and diagnostic reason, complete escaped bytes, unchanged valid path admission.
TEST_CASE(path_safety_early_diagnostics_preserve_rejection_and_escape_complete_path) {
    const std::string suffix = "marker\\x41\r\n\x1B\x7F\xCE\xB1.txt";
    const std::string escaped_suffix = "marker\\x5Cx41\\x0D\\x0A\\x1B\\x7F\xCE\xB1.txt";
    struct DiagnosticCase {
        std::string_view prefix;
        std::string_view reason;
    };
    constexpr std::array<DiagnosticCase, 5> cases{{
        {"/", "archive entry uses an absolute or drive-rooted path: "},
        {"\\", "archive entry uses an absolute or drive-rooted path: "},
        {"C:", "archive entry uses an absolute or drive-rooted path: "},
        {"../", "archive entry attempts path traversal: "},
        {"dir/../", "archive entry attempts path traversal: "},
    }};
    for (const auto& test : cases) {
        const auto name = std::string(test.prefix) + suffix;
        const auto expected = std::string(test.reason) + std::string(test.prefix) + escaped_suffix;
        bool rejected = false;
        try {
            (void)flitzzip::normalize_archive_path_key(name);
        } catch (const flitzzip::SecurityError& error) {
            REQUIRE_EQ(std::string(error.what()), expected);
            REQUIRE_EQ(flitzzip::render_terminal_exception_diagnostic(error.what()), expected);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
    const std::string complete = std::string("/") + std::string("before\0after", 12U);
    bool rejected = false;
    try {
        (void)flitzzip::normalize_archive_path_key(complete);
    } catch (const flitzzip::SecurityError& error) {
        REQUIRE_EQ(std::string(error.what()),
                   std::string("archive entry uses an absolute or drive-rooted path: /before\\x00after"));
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    const std::string valid = "dir\\x41-\xCE\xB1.txt";
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(valid), std::string("dir/x41-\xCE\xB1.txt"));
    REQUIRE_EQ(flitzzip::normalize_archive_path_key("dir/file.txt"), std::string("dir/file.txt"));
}

// Purpose: Preserve existing component and archive-wide collision reasons while rendering their path fields.
// Inputs: Allowed DEL bytes combined with failing component conditions and archive-wide duplicate/child conflicts.
// Outputs: Refusals still occur in the same class and every displayed path is single-line escaped text.
TEST_CASE(path_safety_later_diagnostics_escape_component_and_collision_fields) {
    struct ComponentCase {
        std::string_view input;
        std::string_view expected;
    };
    constexpr std::array<ComponentCase, 5> cases{{
        {"dir/a\x7F.", "archive entry component has unsafe trailing characters: a\\x7F."},
        {"dir/a\x7F ", "archive entry component has unsafe trailing characters: a\\x7F "},
        {"dir/a\x7F?", "archive entry component contains Windows-invalid characters: a\\x7F?"},
        {"dir/CON.txt\x7F", "archive entry component uses a reserved Windows name: CON.txt\\x7F"},
        {"dir/a\r\n.txt", "archive entry component contains a Windows control character"},
    }};
    for (const auto& test : cases) {
        bool rejected = false;
        try {
            (void)flitzzip::normalize_archive_path_key(std::string(test.input));
        } catch (const flitzzip::SecurityError& error) {
            REQUIRE_EQ(std::string(error.what()), std::string(test.expected));
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
    const std::string name = "dir/a\x7F";
    // Existing admission accepts DEL and remains unchanged. Only diagnostic rendering is altered.
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(name), name);
    const auto require_collision = [&](const std::string& second, std::string_view expected) {
        const std::array<flitzzip::ArchivePathValidationEntry, 2> entries{{
            {.path = name, .directory = false, .encoding = flitzzip::ArchivePathEncoding::Utf8},
            {.path = second, .directory = false, .encoding = flitzzip::ArchivePathEncoding::Utf8},
        }};
        bool rejected = false;
        try {
            flitzzip::validate_archive_path_set(entries);
        } catch (const flitzzip::SecurityError& error) {
            REQUIRE_EQ(std::string(error.what()), std::string(expected));
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };
    require_collision(name, "archive contains duplicate entry path: dir/a\\x7F");
    require_collision(name + "/child", "archive file entry conflicts with child entry: dir/a\\x7F");
}

// Purpose: Verify Windows reserved names are rejected as archive components.
// Inputs: A path containing the reserved `CON` device name.
// Outputs: Throws if the reserved name is accepted.
TEST_CASE(path_safety_rejects_reserved_windows_names) {
    const auto root = test_temp_dir("reserved");
    bool rejected = false;
    try {
        (void)flitzzip::safe_join_archive_path(root, "CON.txt");
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    std::filesystem::remove_all(root);
}

// Purpose: Refuse conservative DOS-device basename aliases without opening a device-like path.
// Inputs: Synthetic names with console aliases, ASCII spaces before extensions, and leading-space shadows.
// Outputs: Reserved lexical/materialization paths fail, while adjacent ordinary names remain byte-exact.
TEST_CASE(path_safety_refuses_conservative_dos_device_basename_aliases) {
    using flitzzip::ArchiveMaterializationPath;
    using flitzzip::ArchivePathEncoding;
    using flitzzip::ArchivePathValidationEntry;
    const auto must_refuse = [](auto&& action) {
        bool refused = false;
        try {
            action();
        } catch (const flitzzip::SecurityError&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
    };
    const auto logical = [](const std::string& path, ArchivePathEncoding encoding = ArchivePathEncoding::Utf8) {
        const std::array<ArchivePathValidationEntry, 1> entries{{{.path = path, .encoding = encoding}}};
        flitzzip::validate_archive_path_set(entries);
    };
    const auto materialization = [](const std::string& path) {
        const std::array<ArchiveMaterializationPath, 1> entries{
            {{.path = path, .encoding = ArchivePathEncoding::Utf8}}};
        flitzzip::validate_archive_materialization_paths(entries);
    };
    const std::vector<std::string> direct = {
        "CONIN$",
        "dir/conin$.log",
        "dir/cOnIn$ .data",
        "dir/conout$.txt",
        "CONIN$ .log",
        "dir/CoNoUt$   .bin",
        "NUL .txt",
        "dir/PrN    .dat",
        "dir/cOm1 .txt",
        "AUX .a.b",
        "LPT9  .log",
        "dir/COM\xC2\xB9 .txt",
        "dir/LPT\xC2\xB2  .bin",
        "dir/COM\xC2\xB3 .txt",
        "dir/CONIN$/file",
        "aux .txt/file",
    };
    for (const auto& path : direct) {
        must_refuse([&] { (void)flitzzip::normalize_archive_path_key(path); });
        must_refuse([&] { logical(path); });
        must_refuse([&] { materialization(path); });
    }
    const std::vector<std::string> shadows = {
        " CONIN$.txt", "  CONOUT$", " NUL .txt", "dir/ COM1 .txt", "dir/ LPT\xC2\xB2 .bin", "dir/ CONIN$ .txt/child",
    };
    for (const auto& path : shadows) {
        REQUIRE_EQ(flitzzip::normalize_archive_path_key(path), path);
        logical(path);
        must_refuse([&] { materialization(path); });
    }
    const std::vector<std::string> ordinary = {
        "file .txt",  "CONIN$x",         "CONOUT$-notes.txt", "COM0 .txt",         "LPT10 .txt",
        "myNUL .txt", "folder/ CONIN$x", "file.CONOUT$",      "LPT\xC2\xB9x .txt", "  normal .txt",
    };
    for (const auto& path : ordinary) {
        REQUIRE_EQ(flitzzip::normalize_archive_path_key(path), path);
        logical(path);
        materialization(path);
    }
#ifdef _WIN32
    const std::array<std::pair<unsigned char, wchar_t>, 3> cp1252_digits{{
        {0xB9U, L'\u00b9'},
        {0xB2U, L'\u00b2'},
        {0xB3U, L'\u00b3'},
    }};
    for (const auto& [wire_digit, native_digit] : cp1252_digits) {
        const auto basename = std::string("cOm") + static_cast<char>(wire_digit);
        std::filesystem::path converted;
        try {
            converted = std::filesystem::path(basename);
        } catch (const std::filesystem::filesystem_error&) {
            continue;
        }
        if (converted.native() != std::wstring(L"cOm") + native_digit) {
            continue;
        }
        // Exercise the current native code-page conversion only; no file or directory is opened.
        must_refuse([&] { logical("dir/" + basename + " .txt", ArchivePathEncoding::HostCodePage); });
        logical("dir/" + basename + "x .txt", ArchivePathEncoding::HostCodePage);
    }
#endif
}

// Purpose: Reject reserved DOS names that become recognizable only after host code-page conversion.
// Inputs: Exact CP1252 superscript bytes, native conversion controls, and ordinary sibling names.
// Outputs: Both archive-wide and destination validation reject decoded reserved names without opening them.
TEST_CASE(path_safety_rejects_host_code_page_reserved_names_after_conversion) {
    const auto root = test_temp_dir("reserved-host-code-page");
    const auto require_admitted_or_rejected = [&](const std::string& path, bool should_reject) {
        bool join_rejected = false;
        try {
            (void)flitzzip::safe_join_archive_path(root, path, flitzzip::ArchivePathEncoding::HostCodePage);
        } catch (const flitzzip::SecurityError&) {
            join_rejected = true;
        }
        REQUIRE_EQ(join_rejected, should_reject);

        const std::array<flitzzip::ArchivePathValidationEntry, 1> entries{{
            {.path = path, .directory = false, .encoding = flitzzip::ArchivePathEncoding::HostCodePage},
        }};
        bool set_rejected = false;
        try {
            flitzzip::validate_archive_path_set(entries);
        } catch (const flitzzip::SecurityError&) {
            set_rejected = true;
        }
        REQUIRE_EQ(set_rejected, should_reject);
    };
    for (const auto* path : {"dir/COM0.txt", "dir/LPT0", "dir/com10.txt", "dir/myCON.txt"}) {
        require_admitted_or_rejected(path, false);
    }
    for (const auto* path : {"dir/cOm1.txt", "dir/lPt9", "dir/AuX.txt", "dir/file.", "dir/file "}) {
        require_admitted_or_rejected(path, true);
    }
#ifdef _WIN32
    const std::array<std::pair<unsigned char, wchar_t>, 3> cp1252_digits{{
        {0xB9U, L'\u00b9'},
        {0xB2U, L'\u00b2'},
        {0xB3U, L'\u00b3'},
    }};
    for (const auto& [wire_digit, native_digit] : cp1252_digits) {
        const auto narrow_digit = static_cast<char>(wire_digit);
        wchar_t decoded{};
        REQUIRE_EQ(MultiByteToWideChar(1252U, MB_ERR_INVALID_CHARS, &narrow_digit, 1, &decoded, 1), 1);
        REQUIRE_EQ(decoded, native_digit);
        const auto basename = std::string("cOm") + narrow_digit;
        const auto native_basename = std::wstring(L"cOm") + native_digit;
        // The narrow filesystem constructor selects the current host encoding. Do not change it for this test.
        std::filesystem::path converted;
        try {
            converted = std::filesystem::path(basename);
        } catch (const std::filesystem::filesystem_error&) {
            continue;
        }
        if (converted.native() != native_basename) {
            continue;
        }
        require_admitted_or_rejected("dir/" + basename + ".txt", true);
        require_admitted_or_rejected("dir/lPt" + std::string(1, narrow_digit), true);
        require_admitted_or_rejected("dir/" + basename + "x.txt", false);
        require_admitted_or_rejected("dir/my" + basename + ".txt", false);
    }
#endif
    std::filesystem::remove_all(root);
}

// Purpose: Verify archive path validation rejects Windows absolute, UNC, invalid-character, and trailing-character
// forms. Inputs: A table of untrusted archive entry names covering Windows path edge cases. Outputs: Throws if any
// unsafe path is accepted.
TEST_CASE(path_safety_rejects_windows_unsafe_forms) {
    const auto root = test_temp_dir("unsafe-forms");
    const std::vector<std::string> unsafe_paths = {
        "/absolute.txt",
        "\\absolute.txt",
        "\\\\server\\share\\file.txt",
        "C:drive.txt",
        "dir/file.",
        "dir/file ",
        "dir/a<b.txt",
        "dir/a>b.txt",
        "dir/a:b.txt",
        "dir/a\"b.txt",
        "dir/a|b.txt",
        "dir/a?b.txt",
        "dir/a*b.txt",
        ".",
        "./.",
        "dir/COM9.txt",
        "dir/LPT1",
        "dir/COM\xC2\xB9.txt",
        "dir/LPT\xC2\xB2",
        std::string("dir/control") + static_cast<char>(0x1F) + ".txt",
    };
    for (const auto& path : unsafe_paths) {
        bool rejected = false;
        try {
            (void)flitzzip::safe_join_archive_path(root, path);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Reject complete source-name metadata instead of silently accepting a prefix before an embedded NUL.
// Inputs: Native relative paths retaining a NUL in ASCII, nested and supplementary-Unicode components.
// Outputs: Security rejection for every complete invalid name, while adjacent valid source names remain unchanged.
TEST_CASE(path_safety_source_names_reject_embedded_nul_without_truncation) {
    for (const auto prefix : {L"file", L"dir/file", L"\u65e5\u672c/\U0001F4C1-file"}) {
        std::wstring name(prefix);
        const std::filesystem::path valid(name);
        const auto expected = valid.generic_u8string();
        REQUIRE_EQ(flitzzip::normalize_entry_name(valid),
                   std::string(reinterpret_cast<const char*>(expected.data()), expected.size()));
        name.push_back(L'\0');
        name += L"hidden.txt";
        const std::filesystem::path invalid(name);
        REQUIRE_EQ(invalid.native().size(), name.size());
        bool rejected = false;
        try {
            static_cast<void>(flitzzip::normalize_entry_name(invalid));
        } catch (const flitzzip::SecurityError& error) {
            rejected = std::string_view(error.what()).find("control character") != std::string_view::npos;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(invalid.native(), name);
        REQUIRE_EQ(flitzzip::normalize_entry_name(valid),
                   std::string(reinterpret_cast<const char*>(expected.data()), expected.size()));
    }
}

// Purpose: Preserve source-name normalization while rejecting empty and traversing relative inputs.
// Inputs: Dot, empty, nested and parent-traversal native paths without creating filesystem objects.
// Outputs: Exact portable keys for valid paths and specific SecurityError rejection for invalid inputs.
TEST_CASE(path_safety_source_names_enforce_relative_component_contract) {
    for (const auto name : {L"", L".", L"./.", L"dir/../escape.txt", L"../escape.txt"}) {
        bool rejected = false;
        try {
            static_cast<void>(flitzzip::normalize_entry_name(std::filesystem::path(name)));
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
    REQUIRE_EQ(flitzzip::normalize_entry_name(std::filesystem::path(L"./dir/./leaf.txt")), "dir/leaf.txt");
    REQUIRE_EQ(flitzzip::normalize_entry_name(std::filesystem::path(L"dir//leaf.txt")), "dir/leaf.txt");
}

// Purpose: Enforce independent metadata byte, component-byte and nesting limits before any filesystem work.
// Inputs: At-limit names and immediately over-limit neighbors, all constructed in bounded memory.
// Outputs: Exact accepted keys at each limit and SecurityError rejection beyond each separate bound.
TEST_CASE(path_safety_metadata_limits_preserve_inclusive_bounds) {
    // Purpose: Observe public metadata rejection; inputs: complete bytes; outputs: SecurityError classification.
    const auto rejects = [](const std::string& name) {
        bool rejected = false;
        try {
            static_cast<void>(flitzzip::normalize_archive_path_key(name));
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };
    const std::string component(1024, 'a');
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(component), component);
    rejects(component + 'a');
    std::string deep = "a";
    for (unsigned count = 1; count < 256; ++count) {
        deep += "/a";
    }
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(deep), deep);
    rejects(deep + "/a");
    std::string long_name;
    for (unsigned count = 0; count < 32; ++count) {
        if (count)
            long_name += '/';
        long_name.append(count == 31 ? 1024 : 1023, 'a');
    }
    REQUIRE_EQ(long_name.size(), 32768U);
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(long_name), long_name);
    rejects(long_name + "/a");
}

// Purpose: Keep logical names and selected materialization alias checks distinct.
// Inputs: Synthetic exact names, case policy, implicit directory aliases and reserved trimmed shadows.
// Outputs: Valid singles/selected rows retain exact names; only ambiguous selected prefixes or unsafe shadows refuse.
TEST_CASE(path_safety_materialization_aliases_do_not_change_logical_names) {
    using flitzzip::ArchiveMaterializationPath;
    using flitzzip::ArchivePathEncoding;
    const auto selected = [](const std::vector<std::string>& names) {
        std::vector<ArchiveMaterializationPath> paths;
        for (const auto& name : names) {
            paths.push_back({.path = name, .encoding = ArchivePathEncoding::Utf8});
        }
        flitzzip::validate_archive_materialization_paths(paths);
    };
    const auto must_refuse = [&](const std::vector<std::string>& names) {
        bool refused = false;
        try {
            selected(names);
        } catch (const flitzzip::SecurityError& error) {
            refused = std::string_view(error.what()).find("Windows") != std::string_view::npos;
        }
        REQUIRE_TRUE(refused);
    };
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(" leading.txt"), " leading.txt");
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(" nested/ child"), " nested/ child");
    selected({" leading.txt"});
    selected({" nested/a", " nested/b", "nested!", "two words.txt", ".hidden"});
    selected({"\xC2\xA0"
              "name",
              "name"});
    selected({"dir/a", "dir/b", "dir!"});
    for (const auto& names : std::vector<std::vector<std::string>>{{"foo", " foo"},
                                                                   {" foo", "  foo"},
                                                                   {"dir/a", " dir/b"},
                                                                   {"dir", "dir!", " dir/file"},
                                                                   {"parent/dir/a", "parent/ dir/b"},
                                                                   {"dir/a", "dir/a!", "dir/ a/x"}}) {
        std::vector<flitzzip::ArchivePathValidationEntry> logical;
        for (const auto& name : names) {
            logical.push_back({.path = name, .directory = false, .encoding = ArchivePathEncoding::Utf8});
        }
        flitzzip::validate_archive_path_set(logical);
        must_refuse(names);
        for (const auto& name : names) {
            selected({name});
        }
    }
#ifdef _WIN32
    must_refuse({"Parent/Dir/a", "parent/ dir/b"});
    selected({" Parent/a", " PARENT/b"});
#endif
    REQUIRE_EQ(flitzzip::normalize_archive_path_key(" CON.txt"), " CON.txt");
    must_refuse({" CON.txt"});
    must_refuse({"nested/ LPT\xC2\xB2.bin"});
    const auto root = test_temp_dir("materialization-alias-single");
    bool refused = false;
    try {
        (void)flitzzip::safe_join_archive_path(root, " CON.txt", ArchivePathEncoding::Utf8);
    } catch (const flitzzip::SecurityError&) {
        refused = true;
    }
    REQUIRE_TRUE(refused);
    const auto leading = flitzzip::safe_join_archive_path(root, " leading.txt", ArchivePathEncoding::Utf8);
    REQUIRE_EQ(leading.filename(), std::filesystem::path(" leading.txt"));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ordinary nested relative paths are accepted and joined safely.
// Inputs: A destination root and nested archive entry path.
// Outputs: Throws if the normalized target is not the expected child path.
TEST_CASE(path_safety_accepts_nested_relative_path) {
    const auto root = test_temp_dir("nested");
    const auto target = flitzzip::safe_join_archive_path(root, "dir/file.txt");
    REQUIRE_EQ(target.filename().string(), "file.txt");
    std::filesystem::remove_all(root);
}

// Purpose: Preserve explicit UTF-8 filenames independently of the Windows ANSI code page.
// Inputs: Nested Unicode components below a temporary root with a redundant current-directory component.
// Outputs: Requires native path equality and an exact UTF-8 archive-name roundtrip.
TEST_CASE(path_safety_utf8_filename_roundtrip) {
    const auto root = test_temp_dir("utf8-path-roundtrip") / ".";
    const auto canonical_root = std::filesystem::weakly_canonical(root);
    for (const auto* name : {u8"caf\u00e9/file.txt", u8"\u65e5\u672c/\U0001f4c1.txt", u8"e\u0301.txt"}) {
        const std::filesystem::path relative(name);
        const auto archive_name = flitzzip::normalize_entry_name(relative);
        const auto target = flitzzip::safe_join_archive_path(root, archive_name, flitzzip::ArchivePathEncoding::Utf8);
        REQUIRE_EQ(target, canonical_root / relative);
        REQUIRE_EQ(flitzzip::normalize_entry_name(target.lexically_relative(canonical_root)), archive_name);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Preserve UTF-8 names while publishing an internally inventoried extraction tree.
// Inputs: A staged Unicode directory and filename with an exact known payload.
// Outputs: Requires publication at the original native filename with unchanged content.
TEST_CASE(directory_publish_preserves_unicode_names) {
    const auto root = test_temp_dir("unicode-publication");
    const auto destination = root / "output";
    const auto relative = std::filesystem::path(u8"\u65e5\u672c/caf\u00e9-\U0001f4c1.txt").lexically_normal();
    flitzzip::DirectoryPublishTransaction transaction(destination);
    std::filesystem::create_directories((transaction.staging_directory() / relative).parent_path());
    std::ofstream(transaction.staging_directory() / relative, std::ios::binary) << "Unicode payload";
    transaction.publish(false);
    std::ifstream input(destination / relative, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()),
               std::string("Unicode payload"));
}

// Purpose: Verify existing destination junction parents cannot redirect archive entries outside the extraction root.
// Inputs: A destination root containing a real Windows directory junction to another temporary directory.
// Outputs: Throws if the joined archive path is accepted through the reparse parent.
TEST_CASE(path_safety_rejects_existing_reparse_parent_escape) {
    const auto root = test_temp_dir("path-safety-reparse-root");
    const auto outside = test_temp_dir("path-safety-reparse-outside");
    const auto junction = root / "linked";
    if (!flitzzip_test::try_create_test_directory_junction(junction, outside)) {
        std::filesystem::remove_all(root);
        std::filesystem::remove_all(outside);
        return;
    }

    bool rejected = false;
    try {
        (void)flitzzip::safe_join_archive_path(root, "linked/payload.txt");
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    flitzzip_test::remove_test_directory_junction(junction);
    std::filesystem::remove_all(root);
    std::filesystem::remove_all(outside);
}

// Preview both extraction policies using read-only checks on the target tree.
TEST_CASE(archive_destination_plan_reports_conflicts_without_writing) {
    using flitzzip::DestinationStatus;
    const auto root = test_temp_dir("archive-destination-plan");
    const auto destination = root / "restore";
    const flitzzip::ArchiveInventory inventory{.members = {{"keep", true},
                                                           {"keep/new.txt", false, 1U},
                                                           {"already.txt", false, 2U},
                                                           {"directory-as-file", false, 3U},
                                                           {"occupied-parent/child", false, 4U}}};
    const auto missing = flitzzip::plan_archive_destination(inventory, destination);
    REQUIRE_TRUE(!missing.has_conflicts());
    REQUIRE_TRUE(missing.root == DestinationStatus::Available);
    REQUIRE_TRUE(
        std::ranges::all_of(missing.members, [](auto state) { return state == DestinationStatus::Available; }));
    REQUIRE_TRUE(!std::filesystem::exists(destination));

    struct Interrupted {};
    unsigned checkpoints = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::plan_archive_destination(inventory, destination, [&] {
            if (++checkpoints == 2U) {
                throw Interrupted{};
            }
        });
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(checkpoints, 2U);
    REQUIRE_TRUE(!std::filesystem::exists(destination));

    std::filesystem::create_directories(destination / "keep");
    std::filesystem::create_directory(destination / "directory-as-file");
    const auto existing = destination / "already.txt";
    std::ofstream(existing, std::ios::binary) << "original";
    std::ofstream(destination / "occupied-parent", std::ios::binary) << "occupied parent";
    const auto plan = flitzzip::plan_archive_destination(inventory, destination);
    REQUIRE_TRUE(plan.root == DestinationStatus::ExistingDirectory);
    REQUIRE_TRUE(plan.has_conflicts());
    REQUIRE_EQ(plan.blocked_members, 3U);
    REQUIRE_TRUE(!plan.replacement_members);
    REQUIRE_TRUE(plan.members == std::vector({DestinationStatus::ExistingDirectory, DestinationStatus::Available,
                                              DestinationStatus::ExistingFile, DestinationStatus::ConflictingType,
                                              DestinationStatus::BlockedParent}));
    const auto overwrite = flitzzip::plan_archive_destination(inventory, destination, {}, true);
    REQUIRE_TRUE(overwrite.has_conflicts());
    REQUIRE_EQ(overwrite.blocked_members, 2U);
    REQUIRE_TRUE(overwrite.replacement_members == 1U);
    REQUIRE_TRUE(overwrite.members ==
                 std::vector({DestinationStatus::ExistingDirectory, DestinationStatus::Available,
                              DestinationStatus::ReplaceExistingFile, DestinationStatus::ConflictingType,
                              DestinationStatus::BlockedParent}));
    REQUIRE_TRUE(std::filesystem::is_empty(destination / "keep"));
    REQUIRE_TRUE(std::filesystem::is_empty(destination / "directory-as-file"));
    {
        std::ifstream input(existing, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "original");
    }
    const auto blocked_empty = flitzzip::plan_archive_destination({}, existing, {}, true);
    REQUIRE_TRUE(blocked_empty.root == DestinationStatus::ConflictingType);
    REQUIRE_TRUE(blocked_empty.has_conflicts());
    REQUIRE_EQ(blocked_empty.blocked_members, 0U);
    REQUIRE_TRUE(blocked_empty.replacement_members == 0U);
    std::filesystem::remove_all(root);
}

// Refuse replacement of the pinned input and its hard link before publishing earlier staged files.
TEST_CASE(extraction_preview_and_staging_protect_source_archive_identity) {
    using flitzzip::DestinationStatus;
    const auto root = test_temp_dir("protect-source-archive");
    const auto source_path = root / "z-source.zip";
    const auto linked = root / "z-linked.zip";
    const auto copied = root / "z-copy.zip";
    constexpr std::string_view original = "caller archive bytes";
    std::ofstream(source_path, std::ios::binary) << original;
    std::filesystem::create_hard_link(source_path, linked);
    std::filesystem::copy_file(source_path, copied);

    {
        const auto source = flitzzip::pin_source_file(source_path);
        const auto observed = flitzzip::plan_archive_destination(
            {.members = {{"z-source.zip"}, {"z-linked.zip"}, {"z-copy.zip"}}}, root, {}, true, &source);
        REQUIRE_TRUE(observed.has_conflicts());
        REQUIRE_EQ(observed.blocked_members, 2U);
        REQUIRE_TRUE(observed.replacement_members == 1U);
        REQUIRE_TRUE(observed.members ==
                     std::vector({DestinationStatus::SourceArchive, DestinationStatus::SourceArchive,
                                  DestinationStatus::ReplaceExistingFile}));

        for (const auto& conflict : {source_path, linked}) {
            std::filesystem::path staging;
            bool rejected = false;
            try {
                flitzzip::extract_with_publication(
                    {.destination = root, .overwrite = true, .validate_before_publish = true, .source = &source},
                    [&](const auto& directory, bool overwrite) {
                        REQUIRE_TRUE(!overwrite);
                        staging = directory;
                        std::ofstream(directory / "a-created.txt", std::ios::binary) << "first";
                        std::ofstream(directory / conflict.filename(), std::ios::binary) << "second";
                    });
            } catch (const flitzzip::SecurityError& error) {
                REQUIRE_TRUE(std::string_view(error.what()).find("is the source archive") != std::string_view::npos);
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
            REQUIRE_TRUE(!staging.empty() && !std::filesystem::exists(staging));
            REQUIRE_TRUE(!std::filesystem::exists(root / "a-created.txt"));
            for (const auto& path : {source_path, linked, copied}) {
                std::ifstream input(path, std::ios::binary);
                REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), original);
            }
        }

        flitzzip::extract_with_publication(
            {.destination = root, .overwrite = true, .validate_before_publish = true, .source = &source},
            [&](const auto& directory, bool) {
                std::ofstream(directory / "a-created.txt", std::ios::binary) << "first";
                std::ofstream(directory / copied.filename(), std::ios::binary) << "replacement";
            });
        std::ifstream input(copied, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "replacement");
        REQUIRE_TRUE(std::filesystem::exists(root / "a-created.txt"));
        REQUIRE_EQ(std::filesystem::hard_link_count(source_path), 2U);
    }
    std::filesystem::remove_all(root);
}

// A junction is a conflict both as a target and as an ancestor of a planned file.
TEST_CASE(archive_destination_plan_does_not_follow_junctions) {
    using flitzzip::DestinationStatus;
    const auto root = test_temp_dir("archive-destination-reparse");
    const auto outside = test_temp_dir("archive-destination-outside");
    const auto junction = root / "linked";
    REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(junction, outside));
    const auto plan = flitzzip::plan_archive_destination({.members = {{"linked", true}, {"linked/new.txt", false, 1U}}},
                                                         root, {}, true);
    const auto linked_root = flitzzip::plan_archive_destination({.members = {{"new.txt"}}}, junction, {}, true);
    flitzzip_test::remove_test_directory_junction(junction);
    REQUIRE_EQ(plan.blocked_members, 2U);
    REQUIRE_TRUE(plan.replacement_members == 0U);
    REQUIRE_TRUE(plan.members[0] == DestinationStatus::ReparsePoint);
    REQUIRE_TRUE(plan.members[1] == DestinationStatus::ReparsePoint);
    REQUIRE_TRUE(linked_root.root == DestinationStatus::ReparsePoint);
    REQUIRE_TRUE(linked_root.has_conflicts());
    REQUIRE_TRUE(linked_root.replacement_members == 0U);
    REQUIRE_TRUE(std::filesystem::is_empty(outside));
    std::filesystem::remove_all(root);
    std::filesystem::remove_all(outside);
}

// Purpose: Verify archive path key normalization collapses harmless separators and current-directory components.
// Inputs: A path with redundant separators and `.` components.
// Outputs: Throws if the normalized key is not the deterministic archive key used for collision checks.
TEST_CASE(path_safety_normalizes_archive_path_key) {
    REQUIRE_EQ(flitzzip::normalize_archive_path_key("dir//./nested/file.txt"), std::string("dir/nested/file.txt"));
}

// Purpose: Verify a publication reservation prevents its final parent from being renamed during commit.
// Inputs: A nested output target and an attempted parent move while the reservation is active.
// Outputs: The move fails, the exact staged file publishes, and private staging data is removed.
TEST_CASE(file_publish_pins_parent_identity_until_commit) {
    const auto root = test_temp_dir("file-publish-parent-pin");
    const auto target = root / "nested" / "payload.txt";
    const auto reservation = flitzzip::reserve_file_publish_target(target);
    std::ofstream(reservation.file, std::ios::binary) << "verified payload";

    const auto parent_text = target.parent_path().wstring();
    const auto moved_text = (root / "moved-parent").wstring();
    REQUIRE_TRUE(MoveFileExW(parent_text.c_str(), moved_text.c_str(), MOVEFILE_WRITE_THROUGH) == 0);

    flitzzip::commit_verified_file(reservation, target, false);
    flitzzip::cleanup_file_publish_target(reservation);
    std::ifstream input(target, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()),
               std::string("verified payload"));
    REQUIRE_TRUE(!std::filesystem::exists(reservation.directory));
}

// Purpose: Keep staging alive for shared owners and remove it when the last reservation unwinds or returns.
// Inputs: Two tiny private payloads, a copied reservation and normal/exceptional scope exit.
// Outputs: Preserves the live shared payload, then removes only staging without publishing a final target.
TEST_CASE(file_publish_last_reservation_owner_cleans_abandoned_staging) {
    struct ExpectedUnwind {};
    for (const bool unwind : {false, true}) {
        const auto root = test_temp_dir(unwind ? "reservation-unwind" : "reservation-return");
        const auto target = root / "final.txt";
        std::filesystem::path staging;
        bool unwound = false;
        try {
            flitzzip::ReservedFilePublishTarget survivor;
            {
                const auto original = flitzzip::reserve_file_publish_target(target);
                staging = original.directory;
                std::ofstream(original.file, std::ios::binary) << "private";
                survivor = original;
            }
            REQUIRE_TRUE(std::filesystem::is_regular_file(survivor.file));
            REQUIRE_TRUE(!std::filesystem::exists(target));
            if (unwind)
                throw ExpectedUnwind{};
        } catch (const ExpectedUnwind&) {
            unwound = true;
        }
        REQUIRE_EQ(unwound, unwind);
        REQUIRE_TRUE(!std::filesystem::exists(staging));
        REQUIRE_TRUE(!std::filesystem::exists(target));
        REQUIRE_TRUE(std::filesystem::is_directory(root));
    }
}

// Purpose: Verify publication state cannot be reused to redirect a verified payload to another path.
// Inputs: A valid reservation and a different final filename in the same parent.
// Outputs: Throws `SecurityError` and leaves both final paths absent.
TEST_CASE(file_publish_rejects_target_not_bound_to_reservation) {
    const auto root = test_temp_dir("file-publish-target-binding");
    const auto target = root / "expected.txt";
    const auto redirected = root / "redirected.txt";
    const auto reservation = flitzzip::reserve_file_publish_target(target);
    std::ofstream(reservation.file, std::ios::binary) << "verified payload";

    bool rejected = false;
    try {
        flitzzip::commit_verified_file(reservation, redirected, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(target));
    REQUIRE_TRUE(!std::filesystem::exists(redirected));
    flitzzip::cleanup_file_publish_target(reservation);
}

// Purpose: Verify publication never traverses a preexisting output-parent junction.
// Inputs: A final target below a junction that points outside the selected tree.
// Outputs: Reservation throws and no outside payload is created.
TEST_CASE(file_publish_rejects_reparse_parent_chain) {
    const auto root = test_temp_dir("file-publish-reparse-root");
    const auto outside = test_temp_dir("file-publish-reparse-outside");
    const auto junction = root / "linked";
    if (!flitzzip_test::try_create_test_directory_junction(junction, outside)) {
        return;
    }
    bool rejected = false;
    try {
        static_cast<void>(flitzzip::reserve_file_publish_target(junction / "payload.txt"));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(outside / "payload.txt"));
    flitzzip_test::remove_test_directory_junction(junction);
}

// Purpose: Verify quarantined extraction bytes remain private until explicit publication.
// Inputs: A staged nested file and an empty final destination.
// Outputs: Throws if the file appears early, fails to publish, or changes content during the merge.
TEST_CASE(directory_publish_quarantines_until_explicit_publish) {
    const auto root = test_temp_dir("directory-publish-success");
    const auto destination = root / "output";
    flitzzip::DirectoryPublishTransaction transaction(destination);
    std::filesystem::create_directories(transaction.staging_directory() / "nested");
    std::ofstream(transaction.staging_directory() / "nested" / "payload.txt", std::ios::binary) << "clean payload";
    REQUIRE_TRUE(!std::filesystem::exists(destination / "nested" / "payload.txt"));

    transaction.publish(false);
    std::ifstream input(destination / "nested" / "payload.txt", std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()),
               std::string("clean payload"));
}

// Purpose: Verify failed or abandoned security scans remove all quarantined extraction bytes.
// Inputs: An uncommitted directory publication transaction containing one payload.
// Outputs: Throws if destructor cleanup exposes a final file or leaves the private staging tree behind.
TEST_CASE(directory_publish_abandonment_removes_quarantine) {
    const auto root = test_temp_dir("directory-publish-abandon");
    const auto destination = root / "output";
    std::filesystem::path quarantine;
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        quarantine = transaction.staging_directory();
        std::ofstream(quarantine / "detected.bin", std::ios::binary) << "detected payload";
    }
    REQUIRE_TRUE(!std::filesystem::exists(quarantine));
    REQUIRE_TRUE(!std::filesystem::exists(destination / "detected.bin"));
}

// Purpose: Keep a missing leaf and missing ancestors absent during staging; a valid empty commit still creates them.
TEST_CASE(directory_publish_defers_missing_root_and_creates_empty_success) {
    const auto root = test_temp_dir("publish-deferred-empty");
    for (const bool nested : {false, true}) {
        for (const bool publish : {false, true}) {
            const auto leaf = root / (std::to_string(nested) + std::to_string(publish));
            const auto destination = nested ? leaf / "nested" : leaf;
            auto spelling = destination;
            spelling /= "";
            std::filesystem::path stage;
            {
                flitzzip::DirectoryPublishTransaction transaction(spelling);
                stage = transaction.staging_directory();
                REQUIRE_EQ(flitzzip::windows_api_path(stage.parent_path()), flitzzip::windows_api_path(root));
                REQUIRE_EQ(flitzzip::inspect_path_object(leaf), flitzzip::PathObject::Missing);
                REQUIRE_EQ(flitzzip::inspect_path_object(destination), flitzzip::PathObject::Missing);
                if (publish) {
                    transaction.publish(false);
                } else {
                    std::ofstream(stage / "private.txt", std::ios::binary) << "not published";
                }
            }
            REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
            REQUIRE_EQ(flitzzip::inspect_path_object(destination),
                       publish ? flitzzip::PathObject::Directory : flitzzip::PathObject::Missing);
            if (publish) {
                REQUIRE_TRUE(std::filesystem::is_empty(destination));
            } else {
                REQUIRE_EQ(flitzzip::inspect_path_object(leaf), flitzzip::PathObject::Missing);
            }
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify decode, inspection and cancellation failures never create the missing destination or ancestor.
TEST_CASE(extraction_publication_failures_keep_missing_roots_absent) {
    const auto root = test_temp_dir("publish-missing-failure");
    for (const int failure : {0, 1, 2}) {
        const auto leaf = root / std::to_string(failure);
        const auto destination = leaf / "output";
        std::filesystem::path stage;
        bool cancelled = false;
        bool rejected = false;
        int decodes = 0;
        int inspections = 0;
        try {
            flitzzip::extract_with_publication(
                {.destination = destination, .overwrite = true, .validate_before_publish = true},
                [&](const auto& directory, bool overwrite) {
                    ++decodes;
                    REQUIRE_TRUE(!overwrite);
                    stage = directory;
                    REQUIRE_EQ(flitzzip::inspect_path_object(leaf), flitzzip::PathObject::Missing);
                    std::ofstream(directory / "private.txt", std::ios::binary) << "private";
                    if (failure == 0) {
                        throw flitzzip::ArchiveError("test decode refusal");
                    }
                },
                [&](const auto& directory) {
                    ++inspections;
                    REQUIRE_EQ(directory, stage);
                    REQUIRE_EQ(flitzzip::inspect_path_object(leaf), flitzzip::PathObject::Missing);
                    if (failure == 1) {
                        throw flitzzip::ArchiveError("test inspection refusal");
                    }
                    cancelled = true;
                },
                [&] {
                    if (cancelled) {
                        throw flitzzip::ArchiveError("test cancellation");
                    }
                });
        } catch (const flitzzip::ArchiveError& error) {
            const std::string_view expected = failure == 0   ? "test decode refusal"
                                              : failure == 1 ? "test inspection refusal"
                                                             : "test cancellation";
            REQUIRE_EQ(std::string_view(error.what()), expected);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(decodes, 1);
        REQUIRE_EQ(inspections, failure == 0 ? 0 : 1);
        REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
        REQUIRE_EQ(flitzzip::inspect_path_object(destination), flitzzip::PathObject::Missing);
        REQUIRE_EQ(flitzzip::inspect_path_object(leaf), flitzzip::PathObject::Missing);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Refuse materializing a member into the transaction's own quarantine, including case and root aliases.
TEST_CASE(directory_publish_refuses_own_stage_targets) {
    const auto root = test_temp_dir("publish-self-overlap");
    for (const bool case_alias : {false, true}) {
        const auto destination = root / (case_alias ? "case" : "exact");
        std::filesystem::create_directory(destination);
        std::ofstream(destination / "keep.txt", std::ios::binary) << "keep";
        auto spelling = destination;
        spelling /= "";
        std::filesystem::path stage;
        bool rejected = false;
        {
            flitzzip::DirectoryPublishTransaction transaction(spelling);
            stage = transaction.staging_directory();
            auto name = stage.filename().native();
            if (case_alias) {
                for (auto& ch : name) {
                    if (ch >= L'a' && ch <= L'z') {
                        ch = static_cast<wchar_t>(ch - L'a' + L'A');
                    }
                }
            }
            const auto member = stage / name;
            std::filesystem::create_directory(member);
            std::ofstream(member / "payload.txt", std::ios::binary) << "private";
            try {
                transaction.publish(false);
            } catch (const flitzzip::SecurityError& error) {
                REQUIRE_TRUE(std::string_view(error.what()).find("overlaps its private quarantine") !=
                             std::string_view::npos);
                rejected = true;
            }
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
        std::ifstream sentinel(destination / "keep.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(sentinel), {}), "keep");
    }
    const auto alias_destination = root / "short-alias";
    std::filesystem::create_directory(alias_destination);
    {
        flitzzip::DirectoryPublishTransaction transaction(alias_destination);
        const auto stage = transaction.staging_directory();
        std::array<wchar_t, 32768U> short_path{};
        const auto length = GetShortPathNameW(stage.c_str(), short_path.data(), static_cast<DWORD>(short_path.size()));
        if (length > 0U && length < short_path.size()) {
            const auto alias = std::filesystem::path(short_path.data()).filename();
            if (alias != stage.filename()) {
                std::error_code error;
                REQUIRE_TRUE(std::filesystem::equivalent(alias_destination / alias, stage, error));
                REQUIRE_TRUE(!error);
                std::filesystem::create_directory(stage / alias);
                std::ofstream(stage / alias / "payload.txt", std::ios::binary) << "private";
                bool rejected = false;
                try {
                    transaction.publish(false);
                } catch (const flitzzip::SecurityError&) {
                    rejected = true;
                }
                REQUIRE_TRUE(rejected);
            }
        }
    }
    REQUIRE_TRUE(std::filesystem::is_empty(alias_destination));
    const auto destination = root / "prefix-distinct";
    std::filesystem::create_directory(destination);
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        const auto stage = transaction.staging_directory();
        const auto name = stage.filename().native() + L"-ordinary";
        std::filesystem::create_directory(stage / name);
        std::ofstream(stage / name / "payload.txt", std::ios::binary) << "published";
        transaction.publish(false);
        REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
        std::ifstream input(destination / name / "payload.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "published");
    }
    const auto absent = root / "sibling-stage";
    {
        flitzzip::DirectoryPublishTransaction transaction(absent);
        const auto stage = transaction.staging_directory();
        const auto name = stage.filename();
        std::filesystem::create_directory(stage / name);
        std::ofstream(stage / name / "payload.txt", std::ios::binary) << "published";
        transaction.publish(false);
        REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
        std::ifstream input(absent / name / "payload.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "published");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Check a destination appearing after private staging; refuse conflict and unsafe new root without publishing.
TEST_CASE(directory_publish_rechecks_new_destination_identity_and_conflict) {
    const auto root = test_temp_dir("publish-raced-root");
    const auto destination = root / "ordinary";
    std::filesystem::path stage;
    bool conflicted = false;
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        stage = transaction.staging_directory();
        REQUIRE_EQ(flitzzip::inspect_path_object(destination), flitzzip::PathObject::Missing);
        std::ofstream(stage / "a.txt", std::ios::binary) << "earlier";
        std::ofstream(stage / "z.txt", std::ios::binary) << "staged";
        std::filesystem::create_directory(destination);
        std::ofstream(destination / "z.txt", std::ios::binary) << "caller";
        try {
            transaction.publish(false);
        } catch (const flitzzip::SecurityError&) {
            conflicted = true;
        }
    }
    REQUIRE_TRUE(conflicted);
    REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
    REQUIRE_EQ(flitzzip::inspect_path_object(destination / "a.txt"), flitzzip::PathObject::Missing);
    {
        std::ifstream input(destination / "z.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "caller");
    }
    const auto junction = root / "junction";
    const auto outside = root / "outside";
    std::filesystem::create_directory(outside);
    std::ofstream(outside / "keep.txt", std::ios::binary) << "outside";
    bool refused = false;
    {
        flitzzip::DirectoryPublishTransaction transaction(junction);
        stage = transaction.staging_directory();
        REQUIRE_EQ(flitzzip::inspect_path_object(junction), flitzzip::PathObject::Missing);
        std::ofstream(stage / "payload.txt", std::ios::binary) << "private";
        REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(junction, outside));
        try {
            transaction.publish(false);
        } catch (const flitzzip::SecurityError&) {
            refused = true;
        }
    }
    REQUIRE_TRUE(refused);
    REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
    REQUIRE_EQ(flitzzip::inspect_path_object(outside / "payload.txt"), flitzzip::PathObject::Missing);
    REQUIRE_EQ(flitzzip::inspect_path_object(junction), flitzzip::PathObject::ReparsePoint);
    {
        std::ifstream input(outside / "keep.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "outside");
    }
    flitzzip_test::remove_test_directory_junction(junction);
    std::filesystem::remove_all(root);
}

// Purpose: New final root is pinned for the complete merge, including the first physical target preflight.
TEST_CASE(directory_publish_pins_new_root_before_merge) {
    const auto root = test_temp_dir("publish-pinned-new-root");
    const auto destination = root / "output";
    const auto displaced = root / "displaced";
    bool attempted = false;
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        const auto stage = transaction.staging_directory();
        std::ofstream(stage / "payload.txt", std::ios::binary) << "exact";
        const auto identity = publication_file_identity(stage / "payload.txt");
        transaction.publish(false, [&] {
            if (!attempted && flitzzip::inspect_path_object(destination) == flitzzip::PathObject::Directory) {
                attempted = true;
                std::error_code error;
                std::filesystem::rename(destination, displaced, error);
                REQUIRE_TRUE(static_cast<bool>(error));
            }
        });
        REQUIRE_TRUE(attempted);
        REQUIRE_EQ(flitzzip::inspect_path_object(displaced), flitzzip::PathObject::Missing);
        REQUIRE_EQ(flitzzip::inspect_path_object(stage), flitzzip::PathObject::Missing);
        const auto restored = publication_file_identity(destination / "payload.txt");
        REQUIRE_EQ(restored.dwVolumeSerialNumber, identity.dwVolumeSerialNumber);
        REQUIRE_EQ(restored.nFileIndexHigh, identity.nFileIndexHigh);
        REQUIRE_EQ(restored.nFileIndexLow, identity.nFileIndexLow);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify overwrite refusal happens before any quarantined file is published.
// Inputs: Two staged files and one conflicting final path with overwrite disabled.
// Outputs: Throws if the existing file changes or a nonconflicting staged file leaks through a partial publication.
TEST_CASE(directory_publish_preflights_overwrite_conflicts) {
    const auto root = test_temp_dir("directory-publish-conflict");
    const auto destination = root / "output";
    std::filesystem::create_directories(destination);
    std::ofstream(destination / "b.txt", std::ios::binary) << "existing";

    bool rejected = false;
    try {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        std::ofstream(transaction.staging_directory() / "a.txt", std::ios::binary) << "new a";
        std::ofstream(transaction.staging_directory() / "b.txt", std::ios::binary) << "new b";
        transaction.publish(false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(destination / "a.txt"));
    std::ifstream input(destination / "b.txt", std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()),
               std::string("existing"));
}

// An incompatible existing target must leave every earlier member staged and allow a clean retry.
TEST_CASE(directory_publish_preflights_file_directory_conflicts) {
    for (const bool existing_directory : {false, true}) {
        const auto root = test_temp_dir(existing_directory ? "publish-overwrite-directory" : "publish-overwrite-file");
        const auto destination = root / "output";
        const auto target = destination / "z-conflict";
        std::filesystem::create_directories(existing_directory ? target : destination);
        const auto original = existing_directory ? target / "original.txt" : target;
        std::ofstream(original, std::ios::binary) << "original data";
        const flitzzip::ExtractionPublicationOptions options{
            .destination = destination, .overwrite = true, .validate_before_publish = true};
        const auto stage = [existing_directory](const std::filesystem::path& directory, bool overwrite) {
            REQUIRE_TRUE(!overwrite);
            std::filesystem::create_directory(directory / "a-created");
            std::ofstream(directory / "a-created" / "new.txt", std::ios::binary) << "first member";
            const auto conflict = directory / "z-conflict";
            if (!existing_directory) {
                std::filesystem::create_directory(conflict);
            }
            std::ofstream(existing_directory ? conflict : conflict / "new.txt", std::ios::binary) << "second member";
        };

        bool rejected = false;
        try {
            flitzzip::extract_with_publication(options, stage);
        } catch (const flitzzip::SecurityError& error) {
            REQUIRE_TRUE(std::string_view(error.what()).find("publication target has conflicting type") !=
                         std::string_view::npos);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_TRUE(!std::filesystem::exists(destination / "a-created"));
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
        const auto saved = root / "saved";
        std::filesystem::rename(target, saved);
        flitzzip::extract_with_publication(options, stage);
        REQUIRE_TRUE(std::filesystem::is_regular_file(destination / "a-created" / "new.txt"));
        REQUIRE_TRUE(std::filesystem::is_regular_file(existing_directory ? target : target / "new.txt"));
        {
            std::ifstream input(existing_directory ? saved / "original.txt" : saved, std::ios::binary);
            REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "original data");
        }
        std::filesystem::remove_all(root);
    }
}

// Purpose: Preserve single-stream suffix semantics without interpreting Unicode bytes as ANSI text.
// Inputs: Native Unicode paths, uppercase aliases, hidden names, and unrecognized suffixes.
// Outputs: Requires exact UTF-8 names, preserved lzip TAR aliases, and rejection of unsafe output names.
TEST_CASE(single_stream_names_preserve_suffix_and_path_safety_rules) {
    const auto unicode = std::filesystem::path(u8"\u6E2C\u8A66\U0001F4E6");
    const auto expected = flitzzip::path_diagnostic_utf8(unicode);
    for (const auto* suffix : {".gz", ".bz2", ".xz", ".lzma", ".zst", ".zstd", ".z"}) {
        auto archive = unicode;
        archive += std::string(".bin") + suffix;
        REQUIRE_EQ(flitzzip::single_stream_entry_name(archive, {{suffix, ""}}), expected + ".bin");
    }
    REQUIRE_EQ(flitzzip::single_stream_entry_name("payload.TAR.LZ", {{".tlz", ".tar"}, {".lz", ""}}),
               std::string("payload.TAR"));
    REQUIRE_EQ(flitzzip::single_stream_entry_name("payload.TLZ", {{".tlz", ".tar"}, {".lz", ""}}),
               std::string("payload.tar"));
    REQUIRE_EQ(flitzzip::single_stream_entry_name(".gz", {{".gz", ""}}), std::string(".gz"));
    REQUIRE_EQ(flitzzip::single_stream_entry_name("", {{".gz", ""}}), std::string("payload"));
    REQUIRE_EQ(flitzzip::single_stream_entry_name("payload.other", {{".gz", ""}}), std::string("payload"));
    for (const auto* unsafe : {"CON.gz", "NUL.zst", "payload .bz2"}) {
        bool refused = false;
        try {
            (void)flitzzip::single_stream_entry_name(unsafe, {{".gz", ""}, {".zst", ""}, {".bz2", ""}});
        } catch (const flitzzip::SecurityError&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
    }
}

// Purpose: Admit derived single-stream names without opening any reserved-shadow host path.
// Inputs: In-memory archive names covering every existing single-stream suffix rule.
// Outputs: Rejects reserved shadows and preserves ordinary significant leading ASCII spaces.
TEST_CASE(single_stream_materialization_names_reject_only_unsafe_shadows) {
    const std::array<flitzzip::StreamArchiveSuffix, 9> rules{{
        {".bz2", ""},
        {".gz", ""},
        {".lz", ""},
        {".tlz", ".tar"},
        {".lzma", ""},
        {".z", ""},
        {".xz", ""},
        {".zst", ""},
        {".zstd", ""},
    }};
    for (const auto& rule : rules) {
        const auto suffix = rule.suffix == ".z" ? std::string(".Z") : std::string(rule.suffix);
        for (const auto* stem : {" CON.txt", " leading.txt", " CONSOLE.txt"}) {
            const auto archive_name = std::filesystem::path(std::string(stem) + suffix);
            const auto name = flitzzip::single_stream_entry_name(archive_name, {rule});
            REQUIRE_EQ(name, std::string(stem) + std::string(rule.replacement));
            bool refused = false;
            try {
                flitzzip::validate_single_stream_materialization_name(name);
            } catch (const flitzzip::SecurityError& error) {
                refused = true;
                REQUIRE_TRUE(std::string_view(error.what()).find("reserved Windows alias") != std::string_view::npos);
            }
            REQUIRE_EQ(refused, std::string_view(stem) == " CON.txt");
        }
    }
}

// Purpose: Keep file-size failures in the archive exception domain for non-ANSI native paths.
// Inputs: A missing Unicode filename and then a created file at the same test-owned path.
// Outputs: Requires an exact UTF-8 error diagnostic and accurate size when the file exists.
TEST_CASE(regular_file_size_preserves_unicode_error_diagnostics) {
    const auto root = test_temp_dir("unicode-file-size");
    const auto path = root / std::filesystem::path(u8"\u6E2C\u8A66\U0001F4E6.bin");
    bool refused = false;
    try {
        (void)flitzzip::regular_file_size(path);
    } catch (const flitzzip::ArchiveError& error) {
        refused = true;
        REQUIRE_EQ(std::string(error.what()), "cannot read file size: " + flitzzip::path_diagnostic_utf8(path));
    }
    REQUIRE_TRUE(refused);
    std::ofstream(path, std::ios::binary) << "size";
    REQUIRE_EQ(flitzzip::regular_file_size(path), std::uint64_t{4});
}

// Purpose: Reproduce an in-place junction conversion despite a live, non-delete-sharing parent handle.
// Inputs: Test-owned directories, a positive full-path redirection control and every relative admission mode.
// Outputs: Proves the attack setup, then rejects both changed parents and leaf reparses without outside creation.
TEST_CASE(relative_directory_rejects_reparse_after_parent_was_pinned) {
    using flitzzip::windows_detail::DirectoryOpenMode;
    using flitzzip::windows_detail::open_directory_relative;
    const auto root = test_temp_dir("relative-directory-reparse");
    const auto parent = root / "parent";
    const auto outside = root / "outside";
    std::filesystem::create_directory(parent);
    std::filesystem::create_directory(outside);
    {
        std::unique_ptr<void, decltype(&CloseHandle)> root_handle(
            CreateFileW(root.c_str(), FILE_LIST_DIRECTORY | FILE_TRAVERSE | SYNCHRONIZE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr),
            &CloseHandle);
        REQUIRE_TRUE(root_handle.get() != INVALID_HANDLE_VALUE);
        std::unique_ptr<void, decltype(&CloseHandle)> parent_handle(
            open_directory_relative(root_handle.get(), L"parent", DirectoryOpenMode::Existing), &CloseHandle);
        REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(
            parent, outside, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
        REQUIRE_TRUE(CreateDirectoryW((parent / "control").c_str(), nullptr) != 0);
        REQUIRE_TRUE(std::filesystem::is_directory(outside / "control"));
        for (const auto mode :
             {DirectoryOpenMode::Existing, DirectoryOpenMode::OpenOrCreate, DirectoryOpenMode::CreateNew}) {
            bool refused = false;
            try {
                const auto name = mode == DirectoryOpenMode::Existing ? L"control" : L"escaped";
                std::unique_ptr<void, decltype(&CloseHandle)> child(
                    open_directory_relative(parent_handle.get(), name, mode), &CloseHandle);
            } catch (const flitzzip::SecurityError&) {
                refused = true;
            }
            REQUIRE_TRUE(refused);
            REQUIRE_TRUE(!std::filesystem::exists(outside / "escaped"));
        }
        bool leaf_refused = false;
        try {
            std::unique_ptr<void, decltype(&CloseHandle)> leaf(
                open_directory_relative(root_handle.get(), L"parent", DirectoryOpenMode::Existing), &CloseHandle);
        } catch (const flitzzip::SecurityError&) {
            leaf_refused = true;
        }
        REQUIRE_TRUE(leaf_refused);
    }
    flitzzip_test::remove_test_directory_junction(parent);
    std::filesystem::remove_all(root);
}

// Purpose: Keep directory admission bounded to one name and preserve exclusive reservation semantics.
// Inputs: An ordinary pinned parent, unsafe components, a Unicode child and an existing-name collision.
// Outputs: Rejects path interpretation, opens Unicode exactly and reports exclusive collisions without mutation.
TEST_CASE(relative_directory_preserves_names_and_exclusive_creation) {
    using flitzzip::windows_detail::DirectoryOpenMode;
    using flitzzip::windows_detail::open_directory_relative;
    const auto root = test_temp_dir("relative-directory-names");
    {
        std::unique_ptr<void, decltype(&CloseHandle)> parent(
            CreateFileW(root.c_str(), FILE_LIST_DIRECTORY | FILE_TRAVERSE | SYNCHRONIZE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr),
            &CloseHandle);
        REQUIRE_TRUE(parent.get() != INVALID_HANDLE_VALUE);
        const auto unicode = L"\u65e5\u672c-\U0001f680";
        std::unique_ptr<void, decltype(&CloseHandle)> created(
            open_directory_relative(parent.get(), unicode, DirectoryOpenMode::CreateNew), &CloseHandle);
        std::unique_ptr<void, decltype(&CloseHandle)> reopened(
            open_directory_relative(parent.get(), unicode, DirectoryOpenMode::OpenOrCreate), &CloseHandle);
        REQUIRE_TRUE(std::filesystem::is_directory(root / unicode));
        REQUIRE_EQ(open_directory_relative(parent.get(), unicode, DirectoryOpenMode::CreateNew), INVALID_HANDLE_VALUE);
        for (const auto* component : {L"", L".", L"..", L"../escape", L"child\\escape", L"C:escape"}) {
            bool refused = false;
            try {
                std::unique_ptr<void, decltype(&CloseHandle)> unsafe(
                    open_directory_relative(parent.get(), component, DirectoryOpenMode::CreateNew), &CloseHandle);
            } catch (const flitzzip::SecurityError&) {
                refused = true;
            }
            REQUIRE_TRUE(refused);
        }
        bool invalid_mode_refused = false;
        try {
            std::unique_ptr<void, decltype(&CloseHandle)> invalid(
                open_directory_relative(parent.get(), L"invalid-mode", static_cast<DirectoryOpenMode>(-1)),
                &CloseHandle);
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string_view(error.what()), "invalid relative directory open mode");
            invalid_mode_refused = true;
        }
        REQUIRE_TRUE(invalid_mode_refused);
        REQUIRE_TRUE(!std::filesystem::exists(root / "invalid-mode"));
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 1);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Prove that private reservations stabilize their parent without blocking overlapping publications.
// Inputs: Two simultaneous Unicode file transactions and an attempted junction conversion of their shared parent.
// Outputs: Refuses redirection, publishes both exact payloads and removes staging without creating outside files.
TEST_CASE(file_publish_overlapping_reservations_keep_parent_stable) {
    const auto root = test_temp_dir("publish-overlapping-reservations");
    const auto parent = root / L"\u65e5\u672c";
    const auto outside = root / "outside";
    std::filesystem::create_directory(outside);
    {
        flitzzip::FilePublishTransaction first(parent / L"caf\u00e9.txt");
        flitzzip::FilePublishTransaction second(parent / L"\U0001f680.txt");
        REQUIRE_TRUE(!flitzzip_test::try_create_test_directory_junction(
            parent, outside, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
        std::ofstream(first.staging_path(), std::ios::binary) << "first bytes";
        std::ofstream(second.staging_path(), std::ios::binary) << "second bytes";
        first.commit(false);
        second.commit(false);
    }
    std::ifstream first(parent / L"caf\u00e9.txt", std::ios::binary);
    std::ifstream second(parent / L"\U0001f680.txt", std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(first), {}), "first bytes");
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(second), {}), "second bytes");
    first.close();
    second.close();
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(parent), std::filesystem::directory_iterator{}), 2);
    REQUIRE_TRUE(std::filesystem::is_empty(outside));
    std::filesystem::remove_all(root);
}

// Purpose: Keep a valid maximum-length output filename independent of private staging-name overhead.
// Inputs: A 255-character filename, private temporary payload and ordinary final publication.
// Outputs: Publishes the exact bytes and identity without exceeding a filesystem component's name limit.
TEST_CASE(file_publish_supports_maximum_length_filename) {
    const auto root = test_temp_dir("publish-component-limit");
    const auto target = root / (std::wstring(251U, L'x') + L".bin");
    const auto target_io = std::filesystem::path(flitzzip::windows_api_path(target));
    {
        flitzzip::FilePublishTransaction transaction(target);
        const auto staging = transaction.staging_path();
        REQUIRE_TRUE(staging.parent_path().filename().native().size() <= 255U);
        std::ofstream(staging, std::ios::binary) << "maximum filename payload";
        const auto before = publication_file_identity(staging);
        transaction.commit(false);
        const auto after = publication_file_identity(target_io);
        REQUIRE_EQ(before.dwVolumeSerialNumber, after.dwVolumeSerialNumber);
        REQUIRE_EQ(before.nFileIndexHigh, after.nFileIndexHigh);
        REQUIRE_EQ(before.nFileIndexLow, after.nFileIndexLow);
        std::ifstream input(target_io, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "maximum filename payload");
        input.close();
        REQUIRE_TRUE(!std::filesystem::exists(staging.parent_path()));
    }
    std::filesystem::remove_all(std::filesystem::path(flitzzip::windows_api_path(root)));
}

// Purpose: Verify public reservation fields cannot redirect either publication or recursive cleanup.
// Inputs: Two independently owned reservations with each mutable identity field forged in turn.
// Outputs: Refuses forged commits, preserves both owners, and permits the original reservations to publish.
TEST_CASE(file_publish_rejects_forged_reservation_without_cleaning_other_owners) {
    for (const int field : {0, 1, 2, 3}) {
        const auto root = test_temp_dir("publication-forged-owner-" + std::to_string(field));
        const auto target = root / "first.txt";
        const auto other_target = root / "second.txt";
        const auto original = flitzzip::reserve_file_publish_target(target);
        const auto other = flitzzip::reserve_file_publish_target(other_target);
        std::ofstream(original.file, std::ios::binary) << "first owner";
        std::ofstream(other.file, std::ios::binary) << "second owner";
        auto forged = original;
        switch (field) {
        case 0:
            forged.directory = other.directory;
            break;
        case 1:
            forged.file = other.file;
            break;
        case 2:
            forged.state = other.state;
            break;
        case 3:
            forged.state.reset();
            break;
        }
        flitzzip::cleanup_file_publish_target(forged);
        bool rejected = false;
        try {
            flitzzip::commit_verified_file(forged, target, true);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_TRUE(!std::filesystem::exists(target));
        REQUIRE_TRUE(!std::filesystem::exists(other_target));
        REQUIRE_TRUE(std::filesystem::is_regular_file(original.file));
        REQUIRE_TRUE(std::filesystem::is_regular_file(other.file));
        flitzzip::commit_verified_file(original, target, false);
        flitzzip::commit_verified_file(other, other_target, false);
        flitzzip::cleanup_file_publish_target(original);
        flitzzip::cleanup_file_publish_target(other);
        std::ifstream first(target, std::ios::binary), second(other_target, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(first), {}), "first owner");
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(second), {}), "second owner");
        REQUIRE_TRUE(!std::filesystem::exists(original.directory));
        REQUIRE_TRUE(!std::filesystem::exists(other.directory));
    }
}

// Purpose: Reject stale reservation copies after cleanup instead of recreating or publishing their staged files.
// Inputs: Two owners of one reservation, explicit repeated cleanup and a subsequent commit through the stale owner.
// Outputs: Leaves final paths absent, preserves the destination directory and permits a fresh transaction there.
TEST_CASE(file_publish_cleanup_invalidates_all_reservation_aliases) {
    const auto root = test_temp_dir("publication-cleaned-alias");
    const auto target = root / "output.txt";
    const auto reservation = flitzzip::reserve_file_publish_target(target);
    const auto alias = reservation;
    std::ofstream(reservation.file, std::ios::binary) << "abandoned";
    flitzzip::cleanup_file_publish_target(reservation);
    flitzzip::cleanup_file_publish_target(alias);
    REQUIRE_TRUE(!std::filesystem::exists(reservation.directory));
    bool rejected = false;
    try {
        flitzzip::commit_verified_file(alias, target, true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(target));
    flitzzip::FilePublishTransaction fresh(target);
    std::ofstream(fresh.staging_path(), std::ios::binary) << "fresh payload";
    fresh.commit(false);
    std::ifstream input(target, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "fresh payload");
}

// Purpose: Preserve existing output when staging is missing, a directory or locked by a competing reader.
// Inputs: Each invalid staged-object state followed by a valid file on the same live transaction.
// Outputs: Refuses invalid commits without losing the old file, then publishes once and rejects a second commit.
TEST_CASE(file_publish_invalid_staging_preserves_output_and_recovers) {
    for (const int failure : {0, 1, 2}) {
        const auto root = test_temp_dir("publication-invalid-staging-" + std::to_string(failure));
        const auto target = root / "output.txt";
        std::ofstream(target, std::ios::binary) << "old destination";
        flitzzip::FilePublishTransaction transaction(target);
        const auto stage = transaction.staging_path();
        std::unique_ptr<void, decltype(&CloseHandle)> blocker(nullptr, &CloseHandle);
        if (failure == 1) {
            std::filesystem::create_directory(stage);
        } else if (failure == 2) {
            std::ofstream(stage, std::ios::binary) << "locked payload";
            blocker.reset(CreateFileW(stage.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr));
            REQUIRE_TRUE(blocker.get() != INVALID_HANDLE_VALUE);
        }
        bool rejected = false;
        try {
            transaction.commit(true);
        } catch (const flitzzip::Error&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        {
            std::ifstream input(target, std::ios::binary);
            REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "old destination");
        }
        blocker.reset();
        if (failure == 1)
            REQUIRE_TRUE(std::filesystem::remove(stage));
        std::ofstream(stage, std::ios::binary) << "valid replacement";
        transaction.commit(true);
        bool repeated = false;
        try {
            transaction.commit(true);
        } catch (const flitzzip::SecurityError&) {
            repeated = true;
        }
        REQUIRE_TRUE(repeated);
        REQUIRE_TRUE(!std::filesystem::exists(stage.parent_path()));
        std::ifstream input(target, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "valid replacement");
    }
}

// Purpose: Reject a reparse object inside quarantine and prove destructor cleanup never follows its destination.
// Inputs: A private directory junction to an outside directory containing a read-only sentinel.
// Outputs: Rejects before publishing ordinary siblings and preserves the outside identity, attributes and bytes.
TEST_CASE(directory_publish_reparse_cleanup_preserves_outside_tree) {
    const auto root = test_temp_dir("quarantine-reparse-cleanup");
    const auto outside = root / "outside";
    std::filesystem::create_directory(outside);
    const auto sentinel = outside / "sentinel.txt";
    std::ofstream(sentinel, std::ios::binary) << "outside bytes";
    REQUIRE_TRUE(SetFileAttributesW(sentinel.c_str(), FILE_ATTRIBUTE_READONLY) != 0);
    const auto before = publication_file_identity(sentinel);
    const auto destination = root / "destination";
    std::filesystem::path quarantine;
    bool rejected = false;
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        quarantine = transaction.staging_directory();
        std::ofstream(quarantine / "ordinary.txt", std::ios::binary) << "ordinary sibling";
        REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(quarantine / "linked", outside));
        try {
            transaction.publish(false);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(quarantine));
    REQUIRE_EQ(flitzzip::inspect_path_object(destination), flitzzip::PathObject::Missing);
    const auto after = publication_file_identity(sentinel);
    const auto attributes = GetFileAttributesW(sentinel.c_str());
    REQUIRE_TRUE(SetFileAttributesW(sentinel.c_str(), FILE_ATTRIBUTE_NORMAL) != 0);
    REQUIRE_EQ(after.dwVolumeSerialNumber, before.dwVolumeSerialNumber);
    REQUIRE_EQ(after.nFileIndexHigh, before.nFileIndexHigh);
    REQUIRE_EQ(after.nFileIndexLow, before.nFileIndexLow);
    REQUIRE_TRUE((attributes & FILE_ATTRIBUTE_READONLY) != 0U);
    std::ifstream input(sentinel, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "outside bytes");
}

// Purpose: Exercise cancellation at every observed publication checkpoint without assuming traversal order.
// Inputs: A bounded two-file quarantine, one existing destination, and a selected callback interruption index.
// Outputs: Returns checkpoint count; cancellation preserves per-file atomicity, removes staging and allows reuse.
std::size_t exercise_publication_cancellation(std::size_t cancel_at) {
    struct Cancelled {};
    const auto root = test_temp_dir("publication-cancel-" + std::to_string(cancel_at));
    const auto destination = root / "output";
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "existing.txt", std::ios::binary) << "old bytes";
    std::filesystem::path quarantine;
    std::size_t checkpoints = 0;
    bool cancelled = false;
    try {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        quarantine = transaction.staging_directory();
        std::filesystem::create_directory(quarantine / "nested");
        std::ofstream(quarantine / "existing.txt", std::ios::binary) << "complete replacement";
        std::ofstream(quarantine / "nested" / "new.txt", std::ios::binary) << "complete new file";
        transaction.publish(true, [&] {
            REQUIRE_TRUE(++checkpoints <= 100U);
            if (checkpoints == cancel_at)
                throw Cancelled{};
        });
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_EQ(cancelled, cancel_at != 0U);
    REQUIRE_TRUE(!std::filesystem::exists(quarantine));
    {
        std::ifstream existing(destination / "existing.txt", std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(existing), {});
        REQUIRE_TRUE(bytes == "old bytes" || bytes == "complete replacement");
        if (!cancelled)
            REQUIRE_EQ(bytes, "complete replacement");
        const auto added = destination / "nested" / "new.txt";
        if (std::filesystem::exists(added)) {
            std::ifstream input(added, std::ios::binary);
            REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "complete new file");
        } else {
            REQUIRE_TRUE(cancelled);
        }
    }
    {
        flitzzip::DirectoryPublishTransaction recovered(destination);
        std::ofstream(recovered.staging_directory() / "recovered.txt", std::ios::binary) << "recovered bytes";
        recovered.publish(false);
        std::ifstream input(destination / "recovered.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "recovered bytes");
        bool repeated = false;
        try {
            recovered.publish(true);
        } catch (const flitzzip::ArchiveError&) {
            repeated = true;
        }
        REQUIRE_TRUE(repeated);
    }
    std::filesystem::remove_all(root);
    return checkpoints;
}

// Purpose: Prove every callback interruption preserves complete files and releases quarantine ownership.
// Inputs: The live callback count from a successful bounded directory publication.
// Outputs: Executes each interruption once with exact file assertions and successful subsequent publication.
TEST_CASE(directory_publish_cancellation_at_every_checkpoint_preserves_atomic_files) {
    const auto count = exercise_publication_cancellation(0);
    REQUIRE_TRUE(count > 0U);
    for (std::size_t cancel_at = 1; cancel_at <= count; ++cancel_at)
        REQUIRE_EQ(exercise_publication_cancellation(cancel_at), cancel_at);
}

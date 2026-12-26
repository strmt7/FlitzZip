#include "test_compat_fixture.hpp"
#include "test_source_session.hpp"
#include "test_stream_progress.hpp"
#include "test_util.hpp"

#include "core/archive_format.hpp"
#include "core/archive_inspection.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "core/windows_handle.hpp"
#include "wim/wim_adapter.hpp"

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#include "wim/classic/wim_raw_metadata.hpp"
#endif

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
#include "wimlib.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

#ifndef FLITZZIP_TEST_FIXTURES_DIR
#define FLITZZIP_TEST_FIXTURES_DIR "tests/fixtures"
#endif

// Purpose: Resolve a pinned WIM fixture path for tests.
// Inputs: `name` is the fixture filename under `tests/fixtures/wim`.
// Outputs: Returns the absolute or source-relative fixture path.
std::filesystem::path wim_fixture_path(const std::string& name) {
    return std::filesystem::path(FLITZZIP_TEST_FIXTURES_DIR) / "wim" / name;
}

// Purpose: Read a small text fixture result.
// Inputs: `path` is an extracted text file.
// Outputs: Returns the full text payload or throws on I/O failure.
std::string read_text(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("failed to open text file: " + flitzzip::path_diagnostic_utf8(path));
    }
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Resolve a fixture writer export from the already verified product runtime.
// Inputs: `module` is the loaded wimlib handle and `name` identifies an exact header-declared export.
// Outputs: Returns a typed function pointer or fails the test when the export is absent.
template <typename Function> Function require_wim_export(HMODULE module, const char* name) {
    const auto address = GetProcAddress(module, name);
    REQUIRE_TRUE(address != nullptr);
    return reinterpret_cast<Function>(address);
}

// Purpose: Create a bounded Unicode WIM fixture using the pinned library's independent writer API.
// Inputs: `source` is a tiny test tree, `archive` is its output path, and `images` is within 1..65.
// Outputs: Writes an integrity-checked WIM without capturing ACLs; requires prior product runtime initialization.
void write_unicode_wim_fixture(const std::filesystem::path& source, const std::filesystem::path& archive, int images) {
    REQUIRE_TRUE(images >= 1 && images <= 65);
    const auto module = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_TRUE(module != nullptr);
    const auto create = require_wim_export<decltype(&wimlib_create_new_wim)>(module, "wimlib_create_new_wim");
    const auto add = require_wim_export<decltype(&wimlib_add_image)>(module, "wimlib_add_image");
    const auto write = require_wim_export<decltype(&wimlib_write)>(module, "wimlib_write");
    const auto release = require_wim_export<decltype(&wimlib_free)>(module, "wimlib_free");
    WIMStruct* raw = nullptr;
    const auto status = create(WIMLIB_COMPRESSION_TYPE_NONE, &raw);
    const std::unique_ptr<WIMStruct, decltype(release)> wim(raw, release);
    REQUIRE_EQ(status, 0);
    REQUIRE_TRUE(wim != nullptr);
    for (int index = 1; index <= images; ++index) {
        const auto name = L"image-" + std::to_wstring(index);
        REQUIRE_EQ(add(wim.get(), source.c_str(), name.c_str(), nullptr,
                       WIMLIB_ADD_FLAG_NO_ACLS | WIMLIB_ADD_FLAG_NO_UNSUPPORTED_EXCLUDE),
                   0);
    }
    REQUIRE_EQ(write(wim.get(), archive.c_str(), WIMLIB_ALL_IMAGES, WIMLIB_WRITE_FLAG_CHECK_INTEGRITY, 1U), 0);
}

std::filesystem::path make_wim_cancellation_archive(const std::filesystem::path& root, std::string_view expected) {
    // Initialize the real checked runtime before resolving its independent writer.
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root / "initialize", false);
    const auto source = root / "source";
    std::filesystem::create_directory(source);
    {
        std::ofstream output(source / "payload.bin", std::ios::binary);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output.write(expected.data(), static_cast<std::streamsize>(expected.size()));
        output.close();
    }
    const auto archive = root / "input.wim";
    write_unicode_wim_fixture(source, archive, 1);
    return archive;
}

}  // namespace

TEST_CASE(wim_cancellation_fixture_has_valid_multi_window_payload) {
    flitzzip_test::with_stream_cancellation_fixture("wim-cancel-valid", make_wim_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_stream_fixture_readback(
                                                            archive, output, expected, flitzzip::extract_wim);
                                                        flitzzip_test::export_compat_fixture(archive, output);
                                                    });
}

TEST_CASE(wim_extraction_validation_is_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("wim-cancel-validation", make_wim_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_validation_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_wim, 3U);
                                                    });
}

TEST_CASE(wim_native_image_staging_is_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("wim-cancel-native", make_wim_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_validation_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_wim, 1U, "Decoding WIM image");
                                                    });
}

TEST_CASE(wim_extraction_payload_windows_are_cancellable) {
    flitzzip_test::with_stream_cancellation_fixture("wim-cancel-windows", make_wim_cancellation_archive,
                                                    [](const auto& archive, const auto& output, const auto& expected) {
                                                        flitzzip_test::require_stream_window_cancellation(
                                                            archive, output, "payload.bin", expected,
                                                            flitzzip::extract_wim, true);
                                                    });
}

// Purpose: Preserve the previous file when cancellation arrives at the last copy checkpoint.
// Inputs: One multi-window WIM file and an occupied destination, with both publication policies exercised.
// Outputs: Checks caller bytes and timestamp, private cleanup, source release and exact retry.
TEST_CASE(wim_last_copy_checkpoint_precedes_publication) {
    flitzzip_test::with_stream_cancellation_fixture(
        "wim-cancel-last-copy", make_wim_cancellation_archive,
        [](const auto& archive, const auto& output, const auto& expected) {
            const auto original_archive = flitzzip_test::source_session_fixture_bytes(archive);
            constexpr std::string_view original = "retain the previous file";
            for (const bool staged : {false, true}) {
                const auto destination = output / (staged ? "staged" : "direct");
                const auto target = destination / "payload.bin";
                std::filesystem::create_directories(destination);
                std::ofstream(target, std::ios::binary) << original;
                const auto original_time = std::filesystem::last_write_time(target);
                const flitzzip::ExtractionPublicationOptions options{
                    .destination = destination, .overwrite = true, .validate_before_publish = staged};
                bool interrupted = false;
                bool saw_copy_window = false;
                try {
                    flitzzip::extract_with_publication(options, [&](const auto& directory, bool overwrite) {
                        (void)flitzzip::extract_wim(archive, directory, overwrite, [&](const auto& snapshot) {
                            if (flitzzip_test::is_prepublication_progress(snapshot)) {
                                return;
                            }
                            REQUIRE_EQ(snapshot.total_bytes, expected.size());
                            REQUIRE_EQ(snapshot.completed_entries, 0U);
                            if (snapshot.processed_bytes == expected.size()) {
                                REQUIRE_TRUE(saw_copy_window);
                                throw flitzzip_test::SourceSessionInterrupted();
                            }
                            saw_copy_window |= snapshot.processed_bytes > 0U;
                        });
                    });
                } catch (const flitzzip_test::SourceSessionInterrupted&) {
                    interrupted = true;
                }
                REQUIRE_TRUE(interrupted);
                REQUIRE_EQ(read_text(target), original);
                REQUIRE_EQ(std::filesystem::last_write_time(target), original_time);
                REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination),
                                         std::filesystem::directory_iterator{}),
                           1);
                DWORD error = ERROR_SUCCESS;
                REQUIRE_TRUE(flitzzip_test::source_writer_available(archive, error));

                flitzzip::extract_with_publication(options, [&](const auto& directory, bool overwrite) {
                    const auto stats = flitzzip::extract_wim(archive, directory, overwrite);
                    REQUIRE_EQ(stats.output_bytes, expected.size());
                    REQUIRE_EQ(stats.entries, 1U);
                });
                REQUIRE_EQ(read_text(target), expected);
                REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(archive), original_archive);
            }
        });
}

// Purpose: Qualify source ownership and destination refusal through the real WIM library and publication path.
// Inputs: One tiny image from the pinned independent writer, active source/destination handles and cancellation.
// Outputs: Exact read-back, denied mutation, unchanged caller bytes, no staging debris and valid subsequent reuse.
TEST_CASE(wim_source_and_destination_sessions_preserve_ownership) {
    const auto root = test_temp_dir("wim-source-destination-sessions");
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root / "initialize", false);
    const auto source = root / "source";
    std::filesystem::create_directory(source);
    const std::string expected = "independent WIM session fixture\n";
    std::ofstream(source / "file.txt", std::ios::binary) << expected;
    const auto archive = root / "one-file.wim";
    write_unicode_wim_fixture(source, archive, 1);
    flitzzip_test::require_archive_source_session(archive, root, "file.txt", expected, flitzzip::extract_wim);
    std::filesystem::remove_all(root);
}

TEST_CASE(wim_fixture_extracts_with_native_adapter) {
    const auto root = test_temp_dir("wim-extract");
    const auto destination = root / "out";
    const auto fixture = wim_fixture_path("basic.wim");

    REQUIRE_EQ(flitzzip::detect_archive_format(fixture), flitzzip::ArchiveFormat::Wim);
    const auto& info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Wim);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(info.bundled_native);

    const auto stats = flitzzip::extract_wim(fixture, destination, false);
    REQUIRE_TRUE(stats.entries >= 2U);
    REQUIRE_EQ(read_text(destination / "root.txt"), std::string("wim-root"));
    REQUIRE_EQ(read_text(destination / "nested" / "hello.txt"), std::string("hello wim"));
    flitzzip_test::export_compat_fixture(fixture, destination);
}

// Purpose: Preserve WIM file and explicit directory times through public extraction.
// Inputs: A library-written WIM with a fractional future file time and a pre-epoch directory time.
// Outputs: Checks exact FILETIME ticks for both publication modes and the overwrite policy for an existing directory.
TEST_CASE(wim_restore_preserves_file_and_directory_times) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("wim-modification-times")};
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root.path / "initialize", false);
    const auto source = root.path / "source";
    std::filesystem::create_directories(source / "empty");
    std::ofstream(source / "data.bin", std::ios::binary) << "archived payload";
    constexpr auto unix_epoch = 11644473600ULL * 10'000'000;
    constexpr auto file_time = unix_epoch + 22722446461234567ULL;
    constexpr auto dir_time = unix_epoch - 11'234'567ULL;
    constexpr auto old_time = unix_epoch + 631152000ULL * 10'000'000;
    const auto set_time = [](const std::filesystem::path& path, std::uint64_t ticks) {
        const auto absolute = flitzzip::windows_api_path(path);
        const flitzzip::windows_detail::HandleOwner handle(
            CreateFileW(absolute.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
        REQUIRE_TRUE(handle.get() != INVALID_HANDLE_VALUE);
        const ULARGE_INTEGER encoded{.QuadPart = ticks};
        const FILETIME time{encoded.LowPart, encoded.HighPart};
        REQUIRE_TRUE(SetFileTime(handle.get(), nullptr, nullptr, &time) != 0);
    };
    const auto get_time = [](const std::filesystem::path& path) {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        REQUIRE_TRUE(GetFileAttributesExW(flitzzip::windows_api_path(path).c_str(), GetFileExInfoStandard, &data));
        return static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32U |
               data.ftLastWriteTime.dwLowDateTime;
    };
    set_time(source / "data.bin", file_time);
    set_time(source / "empty", dir_time);
    const auto archive = root.path / "dates.wim";
    write_unicode_wim_fixture(source, archive, 1);
    for (const bool staged : {false, true}) {
        const auto output = root.path / (staged ? "staged" : "direct");
        const auto empty = output / "empty";
        std::filesystem::create_directories(empty);
        set_time(empty, old_time);
        for (const bool overwrite : {false, true}) {
            flitzzip::extract_with_publication_context(
                {.destination = output, .overwrite = overwrite, .validate_before_publish = staged},
                [&](const flitzzip::ExtractionDestination& target) {
                    auto stats = flitzzip::extract_archive_as(
                        flitzzip::ArchiveFormat::Wim, archive, target.directory,
                        {.native = {.overwrite = target.overwrite}, .staging = target.staging});
                    REQUIRE_EQ(stats.entries, 2U);
                });
            REQUIRE_EQ(read_text(output / "data.bin"), "archived payload");
            REQUIRE_EQ(get_time(output / "data.bin"), file_time);
            REQUIRE_EQ(get_time(empty), overwrite ? dir_time : old_time);
        }
    }
}

TEST_CASE(wim_copy_window_preserves_mixed_sizes_and_nested_names) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("wim-mixed-copy-windows")};
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root.path / "initialize", false);
    const auto source = root.path / "source";
    const auto nested = std::filesystem::path(L"folder-\u03a9");
    const auto empty = nested / "00-empty.bin";
    const auto large = nested / "10-large.bin";
    const auto small = nested / L"20-small-\u65e5.bin";
    const std::string large_bytes(2U * 256U * 1024U + 17U, 'L');
    const std::string small_bytes("S\0tail", 6);
    std::filesystem::create_directories(source / nested);
    std::ofstream(source / empty, std::ios::binary).close();
    std::ofstream(source / large, std::ios::binary) << large_bytes;
    std::ofstream(source / small, std::ios::binary) << small_bytes;
    const auto archive = root.path / "mixed.wim";
    write_unicode_wim_fixture(source, archive, 1);
    for (const bool staged : {false, true}) {
        const auto output = root.path / (staged ? "staged" : "direct");
        flitzzip::OperationStats stats;
        flitzzip::extract_with_publication({.destination = output, .validate_before_publish = staged},
                                           [&](const auto& directory, bool overwrite) {
                                               stats = flitzzip::extract_wim(archive, directory, overwrite);
                                           });
        REQUIRE_EQ(stats.output_bytes, large_bytes.size() + small_bytes.size());
        REQUIRE_EQ(std::filesystem::file_size(output / empty), 0U);
        REQUIRE_EQ(read_text(output / large), large_bytes);
        REQUIRE_EQ(read_text(output / small), small_bytes);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator()),
                   1);
    }
}

// Purpose: Match WIM preview paths to the restored single- and multi-image contents.
// Inputs: Tiny library-generated images with accented, CJK, supplementary, empty-file, and directory names.
// Outputs: Checks the read-only preview, exact restored names and bytes, and private staging cleanup.
TEST_CASE(wim_unicode_names_extract_and_overwrite) {
    const auto root = test_temp_dir("wim-unicode") / L"\u65e5\u672c";
    std::filesystem::create_directories(root);
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root / "initialize", false);
    const auto source = root / L"source-\u03a9";
    const auto relative = std::filesystem::path(L"caf\u00e9") / L"\u65e5\u672c-\U0001f680.txt";
    std::filesystem::create_directories((source / relative).parent_path());
    std::filesystem::create_directories(source / L"empty-\u03a9");
    std::ofstream(source / relative, std::ios::binary) << "wim unicode payload\n";
    std::ofstream(source / L"empty-\u00e9.txt", std::ios::binary);
    for (const int images : {1, 2}) {
        const auto archive = root / (L"archive-\u03a9-" + std::to_wstring(images) + L".wim");
        const auto output = root / (L"output-\u00e9-" + std::to_wstring(images));
        write_unicode_wim_fixture(source, archive, images);
        const auto preview = flitzzip::inspect_archive(archive, {.destination = output});
        REQUIRE_EQ(preview.format, flitzzip::ArchiveFormat::Wim);
        REQUIRE_EQ(preview.inventory.members.size(), 4U * images);
        REQUIRE_EQ(preview.inventory.declared_output_bytes, std::string_view("wim unicode payload\n").size() * images);
        REQUIRE_EQ(preview.inventory.checked_member_payloads, 0U);
        REQUIRE_TRUE(preview.destination.has_value());
        REQUIRE_TRUE(!preview.destination->has_conflicts());
        REQUIRE_TRUE(!std::filesystem::exists(output));
        const auto verify = flitzzip::archive_verifier_for(preview.format);
        REQUIRE_TRUE(verify != nullptr);
        const auto verified = verify(archive, {}, {});
        REQUIRE_EQ(verified.entries, preview.inventory.members.size());
        REQUIRE_EQ(verified.output_bytes, preview.inventory.declared_output_bytes);
        REQUIRE_EQ(verified.input_bytes, std::filesystem::file_size(archive));
        REQUIRE_TRUE(!std::filesystem::exists(output));
        const auto stats = flitzzip::extract_wim(archive, output, false);
        REQUIRE_EQ(stats.output_bytes, std::string_view("wim unicode payload\n").size() * images);
        for (int index = 1; index <= images; ++index) {
            const auto image_root = images == 1 ? output : output / ("image-" + std::to_string(index));
            const auto key = (image_root / relative).lexically_relative(output).generic_u8string();
            const auto listed = std::ranges::find(preview.inventory.members, std::string(key.begin(), key.end()),
                                                  &flitzzip::ArchiveMemberInfo::path);
            REQUIRE_TRUE(listed != preview.inventory.members.end());
            REQUIRE_EQ(listed->size, std::string_view("wim unicode payload\n").size());
            REQUIRE_TRUE(!listed->directory);
            REQUIRE_EQ(read_text(image_root / relative), "wim unicode payload\n");
            REQUIRE_TRUE(std::filesystem::is_directory(image_root / L"empty-\u03a9"));
            REQUIRE_EQ(std::filesystem::file_size(image_root / L"empty-\u00e9.txt"), 0U);
            std::ofstream(image_root / relative, std::ios::binary | std::ios::trunc) << "old";
        }
        const auto occupied = flitzzip::inspect_archive(archive, {.destination = output});
        REQUIRE_TRUE(occupied.destination.has_value());
        REQUIRE_EQ(occupied.destination->blocked_members, static_cast<std::size_t>(images) * 2U);
        bool refused = false;
        try {
            (void)flitzzip::extract_wim(archive, output, false);
        } catch (const flitzzip::SecurityError&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
        for (int index = 1; index <= images; ++index) {
            const auto image_root = images == 1 ? output : output / ("image-" + std::to_string(index));
            REQUIRE_EQ(read_text(image_root / relative), "old");
        }
        (void)flitzzip::extract_wim(archive, output, true);
        for (int index = 1; index <= images; ++index) {
            const auto image_root = images == 1 ? output : output / ("image-" + std::to_string(index));
            REQUIRE_EQ(read_text(image_root / relative), "wim unicode payload\n");
        }
        for (const auto& entry : std::filesystem::directory_iterator(output)) {
            REQUIRE_TRUE(!entry.path().filename().wstring().starts_with(L".flitzzip"));
        }
        if (images == 2) {
            flitzzip_test::export_compat_fixture(archive, output);
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Exercise cancellation in the native WIM iterator and reopen the same archive.
// Inputs: One owned copy of the bundled WIM fixture and a throwing checkpoint.
// Outputs: Requires the original cancellation and a complete inventory on retry.
TEST_CASE(wim_inventory_cancellation_releases_source_for_retry) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("wim-inventory-retry")};
    const auto source = root.path / "source.wim";
    std::filesystem::copy_file(wim_fixture_path("basic.wim"), source);
    struct Cancelled {};
    unsigned checkpoints = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::inspect_wim(source, [&] {
            if (++checkpoints == 3U) {
                throw Cancelled{};
            }
        });
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    const auto retry = root.path / "retry.wim";
    std::filesystem::rename(source, retry);
    const auto inventory = flitzzip::inspect_wim(retry);
    REQUIRE_EQ(inventory.archive_bytes, std::filesystem::file_size(retry));
    REQUIRE_EQ(inventory.declared_output_bytes, 17U);
    REQUIRE_EQ(inventory.checked_member_payloads, 0U);
}

// Purpose: Preserve the observer's exception when the native WIM reader is verifying streams.
// Inputs: One owned standalone WIM and an observer that cancels at the first verification resource notification.
// Outputs: Checks the verification phase, original exception, source release and exact retry totals.
TEST_CASE(wim_resource_verification_cancellation_releases_source_for_retry) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("wim-verification-retry")};
    const auto source = root.path / "source.wim";
    std::filesystem::copy_file(wim_fixture_path("basic.wim"), source);
    struct Cancelled {};
    bool cancelled = false;
    try {
        (void)flitzzip::verify_wim(source, [](const flitzzip::ProgressSnapshot& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
            if (snapshot.note == "Verifying WIM resources") {
                throw Cancelled{};
            }
        });
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    const auto retry = root.path / "retry.wim";
    std::filesystem::rename(source, retry);
    flitzzip::ProgressSnapshot last;
    const auto stats = flitzzip::verify_wim(retry, [&](const auto& snapshot) { last = snapshot; });
    REQUIRE_TRUE(last.note.empty());
    REQUIRE_EQ(stats.input_bytes, std::filesystem::file_size(retry));
    REQUIRE_EQ(stats.entries, 3U);
    REQUIRE_EQ(stats.output_bytes, 17U);
    REQUIRE_EQ(last.completed_entries, stats.entries);
    REQUIRE_EQ(last.processed_bytes, stats.output_bytes);
}

// Purpose: Exercise nested WIM staging beyond legacy Win32 limits without machine-wide long-path opt-in.
// Inputs: A two-image Unicode fixture, long archive/destination paths, and both publication policies.
// Outputs: Checks exact names/bytes, empty entries, overwrite refusal/replacement, and complete staging cleanup.
TEST_CASE(wim_unicode_long_paths_preserve_publication_policy) {
    const auto root = test_temp_dir("wim-long-path");
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root / "initialize", false);
    const auto source = root / "source";
    const auto relative = std::filesystem::path(L"caf\u00e9") / L"\u65e5\u672c-\U0001f680.txt";
    std::filesystem::create_directories((source / relative).parent_path());
    std::filesystem::create_directories(source / L"empty-\u03a9");
    std::ofstream(source / relative, std::ios::binary) << "long path payload";
    std::ofstream(source / L"empty-\u00e9.txt", std::ios::binary);
    auto long_root = root;
    while (long_root.native().size() < 320U)
        long_root /= std::wstring(60U, L'p');
    const auto long_io = std::filesystem::path(flitzzip::windows_api_path(long_root));
    std::filesystem::create_directories(long_io);
    write_unicode_wim_fixture(source, long_io / L"archive-\u03a9.wim", 2);
    for (const bool validate : {false, true}) {
        const auto output = long_root / (validate ? "validated" : "direct");
        const auto output_io = std::filesystem::path(flitzzip::windows_api_path(output));
        int calls = 0;
        std::filesystem::path stage;
        const auto extract = [&](bool overwrite) {
            flitzzip::extract_with_publication(
                {.destination = output, .overwrite = overwrite, .validate_before_publish = validate},
                [&](const auto& destination, bool replace) {
                    ++calls;
                    stage = destination;
                    const auto stats = flitzzip::extract_wim(long_root / L"archive-\u03a9.wim", destination, replace);
                    REQUIRE_EQ(stats.output_bytes, 2U * std::string_view("long path payload").size());
                });
        };
        extract(false);
        REQUIRE_EQ(calls, 1);
        if (validate)
            REQUIRE_TRUE(!std::filesystem::exists(stage));
        for (const auto* image : {"image-1", "image-2"}) {
            REQUIRE_EQ(read_text(output_io / image / relative), "long path payload");
            REQUIRE_TRUE(std::filesystem::is_directory(output_io / image / L"empty-\u03a9"));
            REQUIRE_EQ(std::filesystem::file_size(output_io / image / L"empty-\u00e9.txt"), 0U);
            std::ofstream(output_io / image / relative, std::ios::binary | std::ios::trunc) << "old";
        }
        bool refused = false;
        try {
            extract(false);
        } catch (const flitzzip::SecurityError&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
        REQUIRE_EQ(calls, 2);
        if (validate)
            REQUIRE_TRUE(!std::filesystem::exists(stage));
        for (const auto* image : {"image-1", "image-2"})
            REQUIRE_EQ(read_text(output_io / image / relative), "old");
        extract(true);
        REQUIRE_EQ(calls, 3);
        for (const auto* image : {"image-1", "image-2"})
            REQUIRE_EQ(read_text(output_io / image / relative), "long path payload");
        for (const auto& entry : std::filesystem::recursive_directory_iterator(output_io))
            REQUIRE_TRUE(!entry.path().filename().wstring().starts_with(L".flitzzip"));
    }
    std::filesystem::remove_all(std::filesystem::path(flitzzip::windows_api_path(root)));
}

TEST_CASE(wim_extraction_refuses_to_overwrite_existing_files) {
    const auto root = test_temp_dir("wim-overwrite");
    const auto destination = root / "out";
    std::filesystem::create_directories(destination);
    {
        std::ofstream existing(destination / "root.txt", std::ios::binary);
        existing << "existing";
    }

    bool refused = false;
    try {
        (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), destination, false);
    } catch (const flitzzip::SecurityError&) {
        refused = true;
    }
    REQUIRE_TRUE(refused);
    REQUIRE_EQ(read_text(destination / "root.txt"), std::string("existing"));
}

TEST_CASE(wim_extraction_rejects_truncated_archives) {
    const auto root = test_temp_dir("wim-truncated");
    const auto corrupt = root / "truncated.wim";
    std::filesystem::copy_file(wim_fixture_path("basic.wim"), corrupt);
    std::filesystem::resize_file(corrupt, 128U);

    bool rejected = false;
    try {
        (void)flitzzip::extract_wim(corrupt, root / "out", false);
    } catch (const flitzzip::Error&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "out" / "root.txt"));
}

TEST_CASE(wim_extraction_rejects_split_wim_extension_until_multipart_support_exists) {
    const auto root = test_temp_dir("wim-swm-rejected");
    const auto split_part = root / "part.swm";
    std::filesystem::copy_file(wim_fixture_path("basic.wim"), split_part);

    REQUIRE_EQ(flitzzip::detect_archive_format(split_part), flitzzip::ArchiveFormat::SplitWim);
    bool rejected = false;
    try {
        (void)flitzzip::extract_wim(split_part, root / "out", false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "out" / "root.txt"));
}

namespace {

// Purpose: Prepare a tiny independent WIM source and admit the same pinned runtime used by production.
// Inputs: Owned fixture root. Outputs: Source directory containing one known payload; no unrelated files change.
std::filesystem::path wim_failure_source(const std::filesystem::path& root) {
    (void)flitzzip::extract_wim(wim_fixture_path("basic.wim"), root / "initialize", false);
    const auto source = root / "source";
    std::filesystem::create_directory(source);
    std::ofstream payload(source / "payload.txt", std::ios::binary);
    payload << "Independent WIM boundary payload.";
    payload.close();
    REQUIRE_TRUE(payload.good());
    return source;
}

// Purpose: Require metadata rejection before publication while preserving existing caller data.
// Inputs: Independent WIM, owned destination and the expected production error category text.
// Outputs: Requires the exact rejection, unchanged sentinel and no additional destination entries or staging debris.
void require_wim_metadata_rejected(const std::filesystem::path& archive, const std::filesystem::path& destination,
                                   std::string_view expected) {
    std::filesystem::create_directory(destination);
    {
        std::ofstream sentinel(destination / "sentinel.txt", std::ios::binary);
        sentinel << "preserve caller data";
    }
    unsigned callbacks = 0;
    bool rejected = false;
    try {
        (void)flitzzip::extract_wim(archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
            if (!flitzzip_test::is_prepublication_progress(snapshot)) {
                ++callbacks;
            }
        });
    } catch (const flitzzip::Error& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find(expected) != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(callbacks, 0U);
    REQUIRE_EQ(read_text(destination / "sentinel.txt"), std::string("preserve caller data"));
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
}
}  // namespace

// Purpose: Exercise the maximum supported image count and reject one further valid independent image.
// Inputs: Library-written uncompressed WIMs with one small file in each image.
// Outputs: All 64 images recover exactly; 65 images reject before changing destination contents.
TEST_CASE(wim_image_count_boundary_preserves_each_image) {
    const auto root = test_temp_dir("wim-image-boundary");
    const auto source = wim_failure_source(root);
    const auto accepted = root / "accepted.wim";
    write_unicode_wim_fixture(source, accepted, 64);
    const auto destination = root / "accepted";
    const auto stats = flitzzip::extract_wim(accepted, destination, false);
    REQUIRE_EQ(stats.entries, 64U);
    for (unsigned image = 1; image <= 64; ++image) {
        REQUIRE_EQ(read_text(destination / ("image-" + std::to_string(image)) / "payload.txt"),
                   std::string("Independent WIM boundary payload."));
    }
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               64);
    const auto rejected = root / "rejected.wim";
    write_unicode_wim_fixture(source, rejected, 65);
    require_wim_metadata_rejected(rejected, root / "rejected", "image count exceeds");
    REQUIRE_TRUE(std::filesystem::file_size(accepted) + std::filesystem::file_size(rejected) < 4U * 1024U * 1024U);
}

// Purpose: Reject a valid image that has no publishable entries.
// Inputs: A library-written WIM containing only the root directory.
// Outputs: Explicit empty-image error without staging or replacing existing destination data.
TEST_CASE(wim_empty_image_rejects_without_publication) {
    const auto root = test_temp_dir("wim-empty-image");
    const auto source = wim_failure_source(root);
    REQUIRE_TRUE(std::filesystem::remove(source / "payload.txt"));
    const auto archive = root / "empty.wim";
    write_unicode_wim_fixture(source, archive, 1);
    require_wim_metadata_rejected(archive, root / "out", "no extractable entries");
}

// Purpose: Keep captured hard links outside the standalone WIM extraction contract.
// Inputs: Two real same-volume names for one file, captured by the independent WIM writer.
// Outputs: Explicit hard-link rejection before destination publication.
TEST_CASE(wim_hard_link_metadata_rejects_without_publication) {
    const auto root = test_temp_dir("wim-hard-links");
    const auto source = wim_failure_source(root);
    std::filesystem::create_hard_link(source / "payload.txt", source / "linked.txt");
    REQUIRE_TRUE(std::filesystem::equivalent(source / "payload.txt", source / "linked.txt"));
    const auto archive = root / "links.wim";
    write_unicode_wim_fixture(source, archive, 1);
    require_wim_metadata_rejected(archive, root / "out", "hard links are not supported");
}

// Purpose: Reject named NTFS streams instead of silently dropping or publishing them.
// Inputs: A real owned file with an independent alternate stream, captured by the WIM writer.
// Outputs: Explicit stream rejection and unchanged destination data.
TEST_CASE(wim_named_stream_metadata_rejects_without_publication) {
    const auto root = test_temp_dir("wim-named-stream");
    const auto source = wim_failure_source(root);
    const auto stream = source / "payload.txt:hidden";
    {
        std::ofstream output(stream, std::ios::binary);
        output << "named stream payload";
        output.close();
        REQUIRE_TRUE(output.good());
    }
    REQUIRE_EQ(read_text(stream), std::string("named stream payload"));
    const auto archive = root / "stream.wim";
    write_unicode_wim_fixture(source, archive, 1);
    require_wim_metadata_rejected(archive, root / "out", "alternate data streams are not supported");
}

// Purpose: Preserve callback cancellation through staged extraction and permit a clean subsequent attempt.
// Inputs: Valid WIM and a callback throwing before the first entry is published.
// Outputs: Exact callback error, unchanged old payload, no staging debris, then successful byte-exact reuse.
TEST_CASE(wim_cancellation_cleans_staging_and_preserves_destination) {
    const auto root = test_temp_dir("wim-cancel");
    const auto source = wim_failure_source(root);
    const auto archive = root / "input.wim";
    write_unicode_wim_fixture(source, archive, 1);
    const auto destination = root / "out";
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "payload.txt", std::ios::binary) << "original payload";
    unsigned callbacks = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::extract_wim(archive, destination, true, [&](const flitzzip::ProgressSnapshot&) {
            ++callbacks;
            throw std::runtime_error("independent WIM cancellation");
        });
    } catch (const std::runtime_error& error) {
        REQUIRE_EQ(std::string(error.what()), std::string("independent WIM cancellation"));
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(callbacks, 1U);
    REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("original payload"));
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
    const auto stats = flitzzip::extract_wim(archive, destination, true);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("Independent WIM boundary payload."));
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
}

// Purpose: Recheck staged WIM payload sizes before replacing caller data and release failed staging state.
// Inputs: A valid independent image and a callback that shortens or extends its real private staged payload.
// Outputs: Both mismatches reject exactly, preserve the destination, remove staging and permit exact extraction.
TEST_CASE(wim_staged_size_changes_reject_before_publication_and_recover) {
    const auto root = test_temp_dir("wim-staged-size-change");
    const auto source = wim_failure_source(root);
    const auto archive = root / "input.wim";
    write_unicode_wim_fixture(source, archive, 1);
    const auto destination = root / "out";
    std::filesystem::create_directory(destination);
    for (const bool extend : {false, true}) {
        std::ofstream(destination / "payload.txt", std::ios::binary | std::ios::trunc) << "original payload";
        unsigned callbacks = 0;
        std::filesystem::path staged_payload;
        bool rejected = false;
        try {
            (void)flitzzip::extract_wim(archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
                if (flitzzip_test::is_prepublication_progress(snapshot)) {
                    return;
                }
                ++callbacks;
                REQUIRE_EQ(callbacks, 1U);
                for (const auto& candidate : std::filesystem::recursive_directory_iterator(destination)) {
                    if (candidate.path().filename() == L"payload.txt" &&
                        candidate.path().parent_path().filename() == L"image-1") {
                        REQUIRE_TRUE(staged_payload.empty());
                        staged_payload = candidate.path();
                    }
                }
                REQUIRE_TRUE(!staged_payload.empty());
                REQUIRE_EQ(read_text(staged_payload), std::string("Independent WIM boundary payload."));
                const auto size = std::filesystem::file_size(staged_payload);
                REQUIRE_TRUE(size > 0U);
                std::filesystem::resize_file(staged_payload, extend ? size + 1U : size - 1U);
            });
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_TRUE(
                std::string_view(error.what()).find("staged WIM payload size does not match validated metadata") !=
                std::string_view::npos);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(callbacks, 1U);
        REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("original payload"));
        REQUIRE_TRUE(!std::filesystem::exists(staged_payload));
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
        const auto stats = flitzzip::extract_wim(archive, destination, true);
        REQUIRE_EQ(stats.entries, 1U);
        REQUIRE_EQ(stats.output_bytes, std::string_view("Independent WIM boundary payload.").size());
        REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("Independent WIM boundary payload."));
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
    }
}

// Purpose: Admit ordinary captured Windows attributes while rejecting offline files before staging.
// Inputs: Independent WIMs capturing one owned file with hidden/archive attributes or the offline attribute.
// Outputs: Supported attributes preserve exact bytes; offline metadata preserves caller data and normal reuse works.
TEST_CASE(wim_captured_offline_attribute_rejects_before_publication) {
    const auto root = test_temp_dir("wim-offline-attribute");
    const auto source = wim_failure_source(root);
    const auto payload = source / "payload.txt";
    const auto accepted = root / "accepted.wim";
    REQUIRE_TRUE(SetFileAttributesW(payload.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE) != 0);
    write_unicode_wim_fixture(source, accepted, 1);
    REQUIRE_TRUE(SetFileAttributesW(payload.c_str(), FILE_ATTRIBUTE_NORMAL) != 0);
    const auto destination = root / "accepted";
    REQUIRE_EQ(flitzzip::extract_wim(accepted, destination, false).entries, 1U);
    REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("Independent WIM boundary payload."));

    const auto rejected = root / "offline.wim";
    REQUIRE_TRUE(SetFileAttributesW(payload.c_str(), FILE_ATTRIBUTE_OFFLINE) != 0);
    const auto attributes = GetFileAttributesW(payload.c_str());
    REQUIRE_TRUE(attributes != INVALID_FILE_ATTRIBUTES);
    REQUIRE_TRUE((attributes & FILE_ATTRIBUTE_OFFLINE) != 0U);
    write_unicode_wim_fixture(source, rejected, 1);
    REQUIRE_TRUE(SetFileAttributesW(payload.c_str(), FILE_ATTRIBUTE_NORMAL) != 0);
    require_wim_metadata_rejected(rejected, root / "rejected", "unsupported Windows file attributes");
    const auto stats = flitzzip::extract_wim(accepted, root / "rejected", false);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(read_text(root / "rejected" / "payload.txt"), std::string("Independent WIM boundary payload."));
    REQUIRE_EQ(read_text(root / "rejected" / "sentinel.txt"), std::string("preserve caller data"));
}

namespace {

using WimFixtureOwner = std::unique_ptr<WIMStruct, decltype(&wimlib_free)>;

// Purpose: Own a small fixture WIM opened through the pinned library's independent API.
// Inputs: Archive path; the product runtime must already be initialized and checksum-admitted.
// Outputs: Returns one RAII owner after integrity-checked opening, or fails fixture setup without leaking a handle.
WimFixtureOwner open_wim_resource_fixture(const std::filesystem::path& archive) {
    const auto module = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_TRUE(module != nullptr);
    const auto open = require_wim_export<decltype(&wimlib_open_wim)>(module, "wimlib_open_wim");
    const auto release = require_wim_export<decltype(&wimlib_free)>(module, "wimlib_free");
    WIMStruct* raw = nullptr;
    const auto status = open(archive.c_str(), WIMLIB_OPEN_FLAG_CHECK_INTEGRITY, &raw);
    WimFixtureOwner owner(raw, release);
    REQUIRE_EQ(status, 0);
    REQUIRE_TRUE(owner != nullptr);
    return owner;
}

// Purpose: Write an uncompressed standalone or delta WIM using supported external-resource controls.
// Inputs: One tiny source tree, output path, explicit write flags, and optional standalone resource WIM.
// Outputs: Writes one image; real target and external-library handles remain owned throughout capture and writing.
void write_wim_resource_fixture(const std::filesystem::path& source, const std::filesystem::path& archive,
                                int write_flags, const std::filesystem::path& external = {}) {
    const auto module = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_TRUE(module != nullptr);
    const auto create = require_wim_export<decltype(&wimlib_create_new_wim)>(module, "wimlib_create_new_wim");
    const auto add = require_wim_export<decltype(&wimlib_add_image)>(module, "wimlib_add_image");
    const auto write = require_wim_export<decltype(&wimlib_write)>(module, "wimlib_write");
    const auto reference =
        require_wim_export<decltype(&wimlib_reference_resources)>(module, "wimlib_reference_resources");
    const auto release = require_wim_export<decltype(&wimlib_free)>(module, "wimlib_free");
    auto external_owner = external.empty() ? WimFixtureOwner(nullptr, release) : open_wim_resource_fixture(external);
    WIMStruct* raw = nullptr;
    const auto status = create(WIMLIB_COMPRESSION_TYPE_NONE, &raw);
    WimFixtureOwner owner(raw, release);
    REQUIRE_EQ(status, 0);
    REQUIRE_TRUE(owner != nullptr);
    if (external_owner) {
        WIMStruct* resources[]{external_owner.get()};
        REQUIRE_EQ(reference(owner.get(), resources, 1U, 0), 0);
    }
    REQUIRE_EQ(add(owner.get(), source.c_str(), L"resource-boundary", nullptr,
                   WIMLIB_ADD_FLAG_NO_ACLS | WIMLIB_ADD_FLAG_NO_UNSUPPORTED_EXCLUDE),
               0);
    REQUIRE_EQ(write(owner.get(), archive.c_str(), WIMLIB_ALL_IMAGES, write_flags, 1U), 0);
    REQUIRE_TRUE(std::filesystem::file_size(archive) < 1024U * 1024U);
}

struct WimFixtureResourceObservation {
    unsigned files = 0;
    unsigned missing = 0;
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
    bool compressed = false;
};

// Purpose: Observe fixture resource identity without production metadata normalization or publication.
// Inputs: Pinned-library directory entry and one caller-owned, nonallocating observation record.
// Outputs: Records regular-file counts and raw resource bounds; reports invalid callback inputs without unwinding.
int observe_wim_fixture_resource(const wimlib_dir_entry* entry, void* context) noexcept {
    auto* observation = static_cast<WimFixtureResourceObservation*>(context);
    if (entry == nullptr || observation == nullptr)
        return 1;
    if ((entry->attributes & WIMLIB_FILE_ATTRIBUTE_DIRECTORY) == 0U) {
        if (entry->num_named_streams != 0U ||
            (entry->attributes & (WIMLIB_FILE_ATTRIBUTE_REPARSE_POINT | WIMLIB_FILE_ATTRIBUTE_ENCRYPTED)) != 0U)
            return 1;
        // The pinned API guarantees streams[0] exists, including when its file resource is missing.
        if (entry->streams[0].stream_name != nullptr)
            return 1;
        ++observation->files;
        const auto& resource = entry->streams[0].resource;
        observation->missing += resource.is_missing != 0U ? 1U : 0U;
        observation->offset = resource.offset;
        observation->size = resource.uncompressed_size;
        observation->compressed = resource.is_compressed != 0U;
    }
    return 0;
}

// Purpose: Inspect a fixture image while allowing absent external blobs to be observed explicitly.
// Inputs: Live fixture WIM handle. Outputs: One independent resource observation, or a setup failure.
WimFixtureResourceObservation inspect_wim_resource_fixture(WIMStruct* wim) {
    const auto module = GetModuleHandleW(L"libwim-15.dll");
    const auto iterate = require_wim_export<decltype(&wimlib_iterate_dir_tree)>(module, "wimlib_iterate_dir_tree");
    WimFixtureResourceObservation observation;
    constexpr int flags = WIMLIB_ITERATE_DIR_TREE_FLAG_RECURSIVE | WIMLIB_ITERATE_DIR_TREE_FLAG_CHILDREN;
    REQUIRE_EQ(iterate(wim, 1, nullptr, flags, observe_wim_fixture_resource, &observation), 0);
    return observation;
}

// Purpose: Persist exact bounded fixture bytes without a production serializer or text translation.
// Inputs: Owned archive path and fewer than one MiB of independently checked bytes.
// Outputs: Replaces the fixture and fails immediately on incomplete writing or finalization.
void write_wim_fixture_bytes(const std::filesystem::path& archive, std::string_view bytes) {
    REQUIRE_TRUE(bytes.size() < 1024U * 1024U);
    std::ofstream output(archive, std::ios::binary | std::ios::trunc);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
}

}  // namespace

// Purpose: Reject independently corrupted file data during WIM staging before caller files can be replaced.
// Inputs: A valid uncompressed WIM without a whole-archive integrity table, with one raw file byte changed.
// Outputs: Resource-hash failure, no publication callbacks or staging debris, preserved caller bytes and valid reuse.
TEST_CASE(wim_corrupt_payload_fails_staging_and_preserves_destination) {
    const auto root = test_temp_dir("wim-corrupt-resource");
    const auto source = wim_failure_source(root);
    const auto accepted = root / "accepted.wim";
    write_wim_resource_fixture(source, accepted, WIMLIB_WRITE_FLAG_NO_CHECK_INTEGRITY);
    const auto expected = read_text(source / "payload.txt");
    const auto original = read_text(accepted);
    REQUIRE_TRUE(!expected.empty());
    const auto offset = original.find(expected);
    REQUIRE_TRUE(offset != std::string::npos);
    REQUIRE_EQ(original.find(expected, offset + 1U), std::string::npos);
    {
        const auto wim = open_wim_resource_fixture(accepted);
        const auto module = GetModuleHandleW(L"libwim-15.dll");
        const auto info = require_wim_export<decltype(&wimlib_get_wim_info)>(module, "wimlib_get_wim_info");
        wimlib_wim_info metadata{};
        REQUIRE_EQ(info(wim.get(), &metadata), 0);
        REQUIRE_EQ(metadata.has_integrity_table, 0U);
        const auto resource = inspect_wim_resource_fixture(wim.get());
        REQUIRE_EQ(resource.files, 1U);
        REQUIRE_EQ(resource.missing, 0U);
        REQUIRE_TRUE(!resource.compressed);
        REQUIRE_EQ(resource.offset, offset);
        REQUIRE_EQ(resource.size, expected.size());
    }
    auto corrupted = original;
    corrupted[offset] ^= 1;
    const auto rejected_archive = root / "corrupted.wim";
    write_wim_fixture_bytes(rejected_archive, corrupted);
    {
        const auto wim = open_wim_resource_fixture(rejected_archive);
        const auto verify =
            require_wim_export<decltype(&wimlib_verify_wim)>(GetModuleHandleW(L"libwim-15.dll"), "wimlib_verify_wim");
        REQUIRE_EQ(verify(wim.get(), 0), WIMLIB_ERR_INVALID_RESOURCE_HASH);
    }
    REQUIRE_EQ(flitzzip::inspect_wim(rejected_archive).declared_output_bytes, expected.size());
    bool verification_rejected = false;
    try {
        (void)flitzzip::verify_wim(rejected_archive);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("failed to verify WIM resources") != std::string_view::npos);
        verification_rejected = true;
    }
    REQUIRE_TRUE(verification_rejected);
    const auto destination = root / "out";
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "payload.txt", std::ios::binary) << "preserve original payload";
    unsigned callbacks = 0;
    bool rejected = false;
    try {
        (void)flitzzip::extract_wim(rejected_archive, destination, true,
                                    [&](const flitzzip::ProgressSnapshot& snapshot) {
                                        if (!flitzzip_test::is_prepublication_progress(snapshot)) {
                                            ++callbacks;
                                        }
                                    });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("failed to stage WIM image") != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(callbacks, 0U);
    REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("preserve original payload"));
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
    const auto stats = flitzzip::extract_wim(accepted, destination, true);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, expected.size());
    REQUIRE_EQ(read_text(destination / "payload.txt"), expected);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
}

// Purpose: Reject a genuine delta WIM whose file blob exists only in an independently written base WIM.
// Inputs: Supported reference_resources/SKIP_EXTERNAL_WIMS construction and explicit missing/present resource controls.
// Outputs: Missing resources reject before publication; attaching the base verifies the fixture and standalone reuse
// works.
TEST_CASE(wim_missing_external_resource_rejects_before_staging_and_recovers) {
    const auto root = test_temp_dir("wim-missing-external-resource");
    const auto source = wim_failure_source(root);
    const auto base = root / "base.wim";
    const auto delta = root / "delta.wim";
    write_unicode_wim_fixture(source, base, 1);
    write_wim_resource_fixture(source, delta, WIMLIB_WRITE_FLAG_CHECK_INTEGRITY | WIMLIB_WRITE_FLAG_SKIP_EXTERNAL_WIMS,
                               base);
    REQUIRE_TRUE(std::filesystem::file_size(base) + std::filesystem::file_size(delta) < 1024U * 1024U);
    {
        const auto base_owner = open_wim_resource_fixture(base);
        const auto delta_owner = open_wim_resource_fixture(delta);
        const auto missing = inspect_wim_resource_fixture(delta_owner.get());
        REQUIRE_EQ(missing.files, 1U);
        REQUIRE_EQ(missing.missing, 1U);
        const auto module = GetModuleHandleW(L"libwim-15.dll");
        const auto iterate = require_wim_export<decltype(&wimlib_iterate_dir_tree)>(module, "wimlib_iterate_dir_tree");
        WimFixtureResourceObservation needed;
        constexpr int flags = WIMLIB_ITERATE_DIR_TREE_FLAG_CHILDREN | WIMLIB_ITERATE_DIR_TREE_FLAG_RECURSIVE |
                              WIMLIB_ITERATE_DIR_TREE_FLAG_RESOURCES_NEEDED;
        REQUIRE_EQ(iterate(delta_owner.get(), 1, nullptr, flags, observe_wim_fixture_resource, &needed),
                   WIMLIB_ERR_RESOURCE_NOT_FOUND);
        const auto reference =
            require_wim_export<decltype(&wimlib_reference_resources)>(module, "wimlib_reference_resources");
        WIMStruct* resources[]{base_owner.get()};
        REQUIRE_EQ(reference(delta_owner.get(), resources, 1U, 0), 0);
        const auto supplied = inspect_wim_resource_fixture(delta_owner.get());
        REQUIRE_EQ(supplied.files, 1U);
        REQUIRE_EQ(supplied.missing, 0U);
        REQUIRE_EQ(supplied.size, std::string_view("Independent WIM boundary payload.").size());
        const auto verify = require_wim_export<decltype(&wimlib_verify_wim)>(module, "wimlib_verify_wim");
        REQUIRE_EQ(verify(delta_owner.get(), 0), 0);
    }
    const auto destination = root / "out";
    require_wim_metadata_rejected(delta, destination, "failed to scan WIM image metadata");
    const auto stats = flitzzip::extract_wim(base, destination, false);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, std::string_view("Independent WIM boundary payload.").size());
    REQUIRE_EQ(read_text(destination / "payload.txt"), std::string("Independent WIM boundary payload."));
    REQUIRE_EQ(read_text(destination / "sentinel.txt"), std::string("preserve caller data"));
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               2);
}

namespace {

struct WimFixtureNameObservation {
    std::wstring_view expected;
    unsigned directories = 0;
    unsigned payloads = 0;
    unsigned ordinary_files = 0;
};

// Purpose: Compare library-owned, terminated filename units without normalizing or allocating.
// Inputs: Documented wimlib filename and the independently selected expected units.
// Outputs: True only for the complete exact filename, including any unpaired surrogate.
bool wim_fixture_name_equals(const wchar_t* actual, std::wstring_view expected) noexcept {
    if (actual == nullptr)
        return false;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        if (actual[index] == L'\0' || actual[index] != expected[index])
            return false;
    }
    return actual[expected.size()] == L'\0';
}

// Purpose: Independently observe the written WIM's native filename units and ordinary tree shape.
// Inputs: Real pinned-library entries and a caller-owned observation; root is excluded by iteration flags.
// Outputs: Counts the exact directory, ordinary file and renamed payload; never unwinds through the C callback.
int observe_wim_fixture_names(const wimlib_dir_entry* entry, void* context) noexcept {
    auto* observation = static_cast<WimFixtureNameObservation*>(context);
    if (entry == nullptr || observation == nullptr)
        return 1;
    if ((entry->attributes & WIMLIB_FILE_ATTRIBUTE_DIRECTORY) != 0U) {
        if (entry->depth != 1U || !wim_fixture_name_equals(entry->filename, L"ordinary"))
            return 1;
        ++observation->directories;
    } else {
        if (entry->depth != 2U || entry->num_named_streams != 0U)
            return 1;
        if (wim_fixture_name_equals(entry->filename, observation->expected))
            ++observation->payloads;
        else if (wim_fixture_name_equals(entry->filename, L"keep.txt"))
            ++observation->ordinary_files;
        else
            return 1;
    }
    return 0;
}

// Purpose: Build a tiny integrity-checked WIM using the documented native-name rename operation.
// Inputs: Existing ordinary source tree, output archive and exact destination filename code units.
// Outputs: Writes through supported independent APIs, then proves the raw name survived a real reopen.
void write_wim_native_name_fixture(const std::filesystem::path& source, const std::filesystem::path& archive,
                                   std::wstring_view name) {
    const auto module = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_TRUE(module != nullptr);
    const auto create = require_wim_export<decltype(&wimlib_create_new_wim)>(module, "wimlib_create_new_wim");
    const auto add = require_wim_export<decltype(&wimlib_add_image)>(module, "wimlib_add_image");
    const auto rename = require_wim_export<decltype(&wimlib_rename_path)>(module, "wimlib_rename_path");
    const auto write = require_wim_export<decltype(&wimlib_write)>(module, "wimlib_write");
    const auto release = require_wim_export<decltype(&wimlib_free)>(module, "wimlib_free");
    WIMStruct* raw = nullptr;
    const int status = create(WIMLIB_COMPRESSION_TYPE_NONE, &raw);
    WimFixtureOwner owner(raw, release);
    REQUIRE_EQ(status, 0);
    REQUIRE_TRUE(owner != nullptr);
    REQUIRE_EQ(add(owner.get(), source.c_str(), L"native-name", nullptr,
                   WIMLIB_ADD_FLAG_NO_ACLS | WIMLIB_ADD_FLAG_NO_UNSUPPORTED_EXCLUDE),
               0);
    const auto renamed = std::wstring(L"/ordinary/") + std::wstring(name);
    REQUIRE_EQ(rename(owner.get(), 1, L"/payload.txt", renamed.c_str()), 0);
    REQUIRE_EQ(write(owner.get(), archive.c_str(), WIMLIB_ALL_IMAGES, WIMLIB_WRITE_FLAG_CHECK_INTEGRITY, 1U), 0);
    owner.reset();
    REQUIRE_TRUE(std::filesystem::file_size(archive) < 1024U * 1024U);
    const auto reopened = open_wim_resource_fixture(archive);
    const auto iterate = require_wim_export<decltype(&wimlib_iterate_dir_tree)>(module, "wimlib_iterate_dir_tree");
    WimFixtureNameObservation observation{name};
    constexpr int flags = WIMLIB_ITERATE_DIR_TREE_FLAG_CHILDREN | WIMLIB_ITERATE_DIR_TREE_FLAG_RECURSIVE;
    REQUIRE_EQ(iterate(reopened.get(), 1, nullptr, flags, observe_wim_fixture_names, &observation), 0);
    REQUIRE_EQ(observation.directories, 1U);
    REQUIRE_EQ(observation.payloads, 1U);
    REQUIRE_EQ(observation.ordinary_files, 1U);
}

// Purpose: Reject the adapter's unsupported UTF-16 name before creating any output directory.
// Inputs: Real library-written archive, absent owned destination and the exact Windows conversion diagnosis.
// Outputs: No progress, no output creation and an explicit domain error rather than replacement-character output.
void require_wim_utf16_rejected_without_output(const std::filesystem::path& archive,
                                               const std::filesystem::path& destination) {
    REQUIRE_TRUE(!std::filesystem::exists(destination));
    unsigned callbacks = 0;
    bool rejected = false;
    try {
        (void)flitzzip::extract_wim(archive, destination, false, [&](const flitzzip::ProgressSnapshot& snapshot) {
            if (!flitzzip_test::is_prepublication_progress(snapshot)) {
                ++callbacks;
            }
        });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_EQ(std::string(error.what()), "wimlib returned invalid UTF-16 text: Windows error 1113");
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(callbacks, 0U);
    REQUIRE_TRUE(!std::filesystem::exists(destination));
}

}  // namespace

// Purpose: Enforce UTF-8 path admission while preserving valid ordinary and supplementary-character WIM names.
// Inputs: Independent writer renames to lone high/low surrogates and a legal pair in a real ordinary directory.
// Outputs: Clear prepublication rejection, exact source/caller preservation, released handles and valid reuse.
TEST_CASE(wim_native_utf16_name_boundary_preserves_output_and_recovers) {
    const auto root = test_temp_dir("wim-native-utf16-name-boundary");
    const auto source = wim_failure_source(root);
    std::filesystem::create_directory(source / L"ordinary");
    std::ofstream(source / L"ordinary" / L"keep.txt", std::ios::binary) << "keep";
    const std::string expected = "Independent WIM boundary payload.";
    const std::wstring paired = L"paired-\U0001f680.txt";
    const auto valid = root / "paired.wim";
    write_wim_native_name_fixture(source, valid, paired);
    const auto valid_bytes = flitzzip_test::source_session_fixture_bytes(valid);
    for (const wchar_t surrogate : {static_cast<wchar_t>(0xd800), static_cast<wchar_t>(0xdc00)}) {
        const auto directory = root / (surrogate == 0xd800 ? L"high" : L"low");
        std::filesystem::create_directory(directory);
        const std::wstring invalid = std::wstring(L"unpaired-") + surrogate + L".txt";
        const auto archive = directory / L"invalid.wim";
        write_wim_native_name_fixture(source, archive, invalid);
        const auto archive_bytes = flitzzip_test::source_session_fixture_bytes(archive);
        require_wim_utf16_rejected_without_output(archive, directory / "absent");
        const auto destination = directory / "out";
        require_wim_metadata_rejected(archive, destination, "wimlib returned invalid UTF-16 text: Windows error 1113");
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(archive), archive_bytes);
        DWORD error = ERROR_SUCCESS;
        REQUIRE_TRUE(flitzzip_test::source_writer_available(archive, error));
        const auto stats = flitzzip::extract_wim(valid, destination, false);
        REQUIRE_EQ(stats.entries, 3U);
        REQUIRE_EQ(stats.output_bytes, expected.size() + 4U);
        REQUIRE_EQ(read_text(destination / L"ordinary" / paired), expected);
        REQUIRE_EQ(read_text(destination / L"ordinary" / L"keep.txt"), "keep");
        REQUIRE_EQ(read_text(destination / "sentinel.txt"), "preserve caller data");
        REQUIRE_EQ(std::distance(std::filesystem::recursive_directory_iterator(destination),
                                 std::filesystem::recursive_directory_iterator{}),
                   4);
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(archive), archive_bytes);
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(valid), valid_bytes);
        REQUIRE_TRUE(flitzzip_test::source_writer_available(valid, error));
        REQUIRE_EQ(read_text(source / "payload.txt"), expected);
        REQUIRE_EQ(read_text(source / L"ordinary" / L"keep.txt"), "keep");
    }
}

// The valid multi-image, integrity-bearing archive remains supported by the
// existing engineering provider. The narrower original classic candidate
// must refuse explicitly; it must not fall through to that provider.
TEST_CASE(wim_classic_candidate_valid_legacy_profile_has_no_hidden_fallback) {
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-classic-legacy-profile-test");
    const auto root = reservation.directory;
    const auto output = root / "out";
    constexpr auto candidate = flitzzip::WimReadBackend::OriginalClassicCandidate;
    const auto archive = root / "legacy.wim";
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    (void)flitzzip::inspect_wim(wim_fixture_path("basic.wim"));
    const auto source = root / "source";
    flitzzip::create_verified_directories(source);
    {
        std::ofstream file(source / "payload.txt", std::ios::binary);
        REQUIRE_TRUE(file.good());
        file << "preserved legacy data";
        file.close();
        REQUIRE_TRUE(file.good());
    }
    write_unicode_wim_fixture(source, archive, 2);
    const auto legacy = flitzzip::inspect_wim(archive);
    REQUIRE_EQ(legacy.members.size(), 2U);
    REQUIRE_EQ(legacy.declared_output_bytes, 42U);
    REQUIRE_EQ(flitzzip::verify_wim(archive).output_bytes, 42U);
    const std::string_view expected = "classic WIM candidate profile or content refused";
#else
    const std::string_view expected = "classic WIM candidate is not built";
#endif
    const auto refuse = [&](auto action) {
        bool rejected = false;
        try {
            action();
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_TRUE(std::string_view(error.what()).starts_with(expected));
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };
    refuse([&] { (void)flitzzip::inspect_wim_with_backend(archive, {}, candidate); });
    refuse([&] { (void)flitzzip::verify_wim_with_backend(archive, {}, candidate); });
    refuse([&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, {}, candidate); });
    REQUIRE_TRUE(!std::filesystem::exists(output));
}

// Independently writer-generated, no-integrity single-image comparator for the
// explicit Unicode/empty candidate. The existing legacy runtime is used only
// to author/observe the synthetic fixture; this is not a module-absence claim.
TEST_CASE(wim_classic_unicode_empty_candidate_explicit_profile) {
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-classic-unicode-profile-test");
    const auto root = reservation.directory;
    const auto archive = root / "unicode.wim";
    const auto output = root / "out";
    constexpr auto candidate = flitzzip::WimReadBackend::OriginalClassicUnicodeCandidate;
    const auto refuse = [&](auto action) {
        bool rejected = false;
        try {
            action();
        } catch (const flitzzip::ArchiveError& error) {
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
            REQUIRE_TRUE(
                std::string_view(error.what()).starts_with("classic WIM candidate profile or content refused"));
#else
            REQUIRE_TRUE(std::string_view(error.what()).starts_with("classic WIM candidate is not built"));
#endif
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    };
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace w = flitz::research::wim;
    (void)flitzzip::inspect_wim(wim_fixture_path("basic.wim"));
    const auto legacy_module = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_TRUE(legacy_module != nullptr);
    const auto source = root / "source";
    const auto directory = std::filesystem::path(L"caf\u00e9");
    const auto relative = directory / L"\u65e5\u672c-\U0001f680.txt";
    const auto empty = std::filesystem::path(L"empty-\u00e9.txt");
    constexpr std::string_view payload = "independent Unicode payload";
    flitzzip::create_verified_directories(source / directory);
    {
        std::ofstream file(source / relative, std::ios::binary);
        REQUIRE_TRUE(file.good());
        file << payload;
        file.close();
        REQUIRE_TRUE(file.good());
    }
    {
        std::ofstream file(source / empty, std::ios::binary);
        REQUIRE_TRUE(file.good());
        file.close();
        REQUIRE_TRUE(file.good());
    }
    // Existing independent engineering writer, raw and explicitly without
    // integrity table (integrity admission remains a separate held profile).
    write_wim_resource_fixture(source, archive, 0);
    const auto legacy = flitzzip::inspect_wim(archive);
    REQUIRE_EQ(legacy.members.size(), 3U);
    REQUIRE_EQ(legacy.declared_output_bytes, payload.size());
    REQUIRE_EQ(legacy.checked_member_payloads, 0U);
    const auto original = flitzzip::inspect_wim_with_backend(archive, {}, candidate);
    REQUIRE_EQ(original.members.size(), legacy.members.size());
    REQUIRE_EQ(original.declared_output_bytes, legacy.declared_output_bytes);
    REQUIRE_EQ(original.checked_member_payloads, 2U);
    auto observed = original.members;
    auto expected = legacy.members;
    std::ranges::sort(observed, {}, &flitzzip::ArchiveMemberInfo::path);
    std::ranges::sort(expected, {}, &flitzzip::ArchiveMemberInfo::path);
    for (std::size_t i = 0U; i < observed.size(); ++i) {
        REQUIRE_EQ(observed[i].path, expected[i].path);
        REQUIRE_EQ(observed[i].size, expected[i].size);
        REQUIRE_EQ(observed[i].directory, expected[i].directory);
    }
    REQUIRE_EQ(flitzzip::verify_wim_with_backend(archive, {}, candidate).output_bytes, payload.size());
    REQUIRE_TRUE(!std::filesystem::exists(output));
    REQUIRE_EQ(flitzzip::extract_wim_with_backend(archive, output, false, {}, candidate).entries, 3U);
    REQUIRE_EQ(read_text(output / relative), payload);
    REQUIRE_EQ(std::filesystem::file_size(output / empty), 0U);
    REQUIRE_TRUE(std::filesystem::is_directory(output / directory));
    // The independently selected older bounded profile remains unchanged.
    refuse([&] {
        (void)flitzzip::inspect_wim_with_backend(archive, {}, flitzzip::WimReadBackend::OriginalClassicCandidate);
    });

    const auto original_bytes = flitzzip_test::source_session_fixture_bytes(archive);
    std::vector<w::Byte> bytes(original_bytes.size());
    std::ranges::transform(original_bytes, bytes.begin(),
                           [](char c) { return static_cast<w::Byte>(static_cast<unsigned char>(c)); });
    const auto summary = w::parse(bytes);
    const auto entry =
        std::ranges::find_if(summary.entries, [](const auto& item) { return item.resource.flags == 2U; });
    REQUIRE_TRUE(entry != summary.entries.end());
    const auto index = static_cast<std::size_t>(entry - summary.entries.begin());
    const auto metadata = w::extent(bytes, entry->resource);
    constexpr std::array<w::Byte, 4U> prefix{0xe5U, 0x65U, 0x2cU, 0x67U};
    const auto name = std::search(metadata.begin(), metadata.end(), prefix.begin(), prefix.end());
    REQUIRE_TRUE(name != metadata.end());
    REQUIRE_TRUE(std::search(name + static_cast<std::ptrdiff_t>(prefix.size()), metadata.end(), prefix.begin(),
                             prefix.end()) == metadata.end());
    const auto offset =
        static_cast<std::size_t>(entry->resource.stored.offset) + static_cast<std::size_t>(name - metadata.begin());
    const auto hash_at = static_cast<std::size_t>(summary.lookup.stored.offset) + 50U * index + 30U;
    REQUIRE_TRUE(offset + 2U <= bytes.size() && hash_at + entry->hash.size() <= bytes.size());
    REQUIRE_TRUE(
        std::equal(entry->hash.begin(), entry->hash.end(), bytes.begin() + static_cast<std::ptrdiff_t>(hash_at)));
    for (const w::Byte high : {w::Byte{0xd8U}, w::Byte{0xdcU}}) {
        auto wrong = bytes;
        wrong[offset] = 0U;
        wrong[offset + 1U] = high;
        const auto digest = w::legacy_sha1(w::extent(wrong, entry->resource));
        std::copy(digest.begin(), digest.end(), wrong.begin() + static_cast<std::ptrdiff_t>(hash_at));
        const auto rejected = root / (high == 0xd8U ? "lone-high.wim" : "lone-low.wim");
        const auto destination = root / (high == 0xd8U ? "lone-high" : "lone-low");
        write_wim_fixture_bytes(rejected, std::string_view(reinterpret_cast<const char*>(wrong.data()), wrong.size()));
        refuse([&] { (void)flitzzip::inspect_wim_with_backend(rejected, {}, candidate); });
        refuse([&] { (void)flitzzip::verify_wim_with_backend(rejected, {}, candidate); });
        refuse([&] { (void)flitzzip::extract_wim_with_backend(rejected, destination, false, {}, candidate); });
        REQUIRE_TRUE(!std::filesystem::exists(destination));
    }
    // Inert metadata-only reserved-device spelling. Never create or open
    // such a path on the host. A same-width replacement retains the dentry
    // geometry; rebind its metadata digest before explicit candidate checks.
    const auto utf16_bytes = [](std::u16string_view units) {
        std::vector<w::Byte> result;
        result.reserve(2U * units.size());
        for (const char16_t unit : units) {
            result.push_back(static_cast<w::Byte>(unit & 0xffU));
            result.push_back(static_cast<w::Byte>(unit >> 8U));
        }
        return result;
    };
    const auto empty_name = utf16_bytes(u"empty-\u00e9.txt");
    const auto reserved_name = utf16_bytes(u"COM\u00b9 .abcde");
    REQUIRE_EQ(reserved_name.size(), empty_name.size());
    const auto empty_at = std::search(metadata.begin(), metadata.end(), empty_name.begin(), empty_name.end());
    REQUIRE_TRUE(empty_at != metadata.end());
    REQUIRE_TRUE(std::search(empty_at + static_cast<std::ptrdiff_t>(empty_name.size()), metadata.end(),
                             empty_name.begin(), empty_name.end()) == metadata.end());
    const auto replacement_at =
        static_cast<std::size_t>(entry->resource.stored.offset) + static_cast<std::size_t>(empty_at - metadata.begin());
    REQUIRE_TRUE(replacement_at <= bytes.size() && reserved_name.size() <= bytes.size() - replacement_at);
    auto wrong = bytes;
    std::copy(reserved_name.begin(), reserved_name.end(), wrong.begin() + static_cast<std::ptrdiff_t>(replacement_at));
    const auto digest = w::legacy_sha1(w::extent(wrong, entry->resource));
    std::copy(digest.begin(), digest.end(), wrong.begin() + static_cast<std::ptrdiff_t>(hash_at));
    const auto reserved_archive = root / "reserved-stem.wim";
    const auto reserved_output = root / "reserved-stem-output";
    write_wim_fixture_bytes(reserved_archive,
                            std::string_view(reinterpret_cast<const char*>(wrong.data()), wrong.size()));
    refuse([&] { (void)flitzzip::inspect_wim_with_backend(reserved_archive, {}, candidate); });
    refuse([&] { (void)flitzzip::verify_wim_with_backend(reserved_archive, {}, candidate); });
    refuse([&] { (void)flitzzip::extract_wim_with_backend(reserved_archive, reserved_output, false, {}, candidate); });
    REQUIRE_TRUE(!std::filesystem::exists(reserved_output));
    REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(archive), original_bytes);
    REQUIRE_EQ(GetModuleHandleW(L"libwim-15.dll"), legacy_module);
#else
    refuse([&] { (void)flitzzip::inspect_wim_with_backend(archive, {}, candidate); });
    refuse([&] { (void)flitzzip::verify_wim_with_backend(archive, {}, candidate); });
    refuse([&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, {}, candidate); });
    REQUIRE_TRUE(!std::filesystem::exists(output));
#endif
}

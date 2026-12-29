#include "core/result.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_text.hpp"
#include "zip/zip_adapter.hpp"
#include "zip/zip_read_window.hpp"
#include "miniz.h"
#include "test_compat_fixture.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

// Purpose: Create bounded stored ZIP fixtures independently of the production filesystem writer.
// Inputs: `path` is test-owned, `entries` supplies names and bytes, `flags` selects member options,
// and `archive_flags` controls archive-wide output options.
// Outputs: Writes a complete ZIP or fails the test while releasing miniz state on all paths.
void write_verification_zip(const std::filesystem::path& path,
                            const std::vector<std::pair<std::string, std::string>>& entries, mz_uint flags = 0,
                            mz_uint archive_flags = 0) {
    const auto utf8 = path.generic_u8string();
    const std::string filename(utf8.begin(), utf8.end());
    mz_zip_archive zip{};
    REQUIRE_TRUE(mz_zip_writer_init_file_v2(&zip, filename.c_str(), 0, archive_flags));
    try {
        for (const auto& [name, bytes] : entries) {
            REQUIRE_TRUE(mz_zip_writer_add_mem(&zip, name.c_str(), bytes.data(), bytes.size(), flags));
        }
        REQUIRE_TRUE(mz_zip_writer_finalize_archive(&zip));
        REQUIRE_TRUE(mz_zip_writer_end(&zip));
    } catch (...) {
        mz_zip_writer_end(&zip);
        throw;
    }
}

// Purpose: Read a small file for byte-exact test assertions.
// Inputs: `path` is an existing test fixture.
// Outputs: Returns its contents or fails the test on open/read failure.
std::string read_zip_verification_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_TRUE(input.is_open());
    const std::string bytes(std::istreambuf_iterator<char>(input), {});
    REQUIRE_TRUE(!input.bad());
    return bytes;
}

// Purpose: Flip one byte in a test-owned ZIP header or stored payload.
// Inputs: `path` is the archive and `offset` is a known fixture byte position.
// Outputs: Changes one byte or fails the test on I/O failure.
void corrupt_verification_zip(const std::filesystem::path& path, std::streamoff offset) {
    std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
    REQUIRE_TRUE(file.is_open());
    file.seekg(offset);
    char value = 0;
    file.read(&value, 1);
    REQUIRE_EQ(file.gcount(), 1);
    file.seekp(offset);
    file.put(static_cast<char>(static_cast<unsigned char>(value) ^ 1U));
    file.flush();
    REQUIRE_TRUE(file.good());
}

// Purpose: Replace an exact field in a small independently written ZIP fixture.
// Inputs: `path` is test-owned, `offset` is a verified ZIP header position, and `bytes` are the replacement wire bytes.
// Outputs: Writes all bytes or fails the test on an I/O error.
void overwrite_verification_zip_field(const std::filesystem::path& path, std::streamoff offset,
                                      const std::string& bytes) {
    std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
    REQUIRE_TRUE(file.is_open());
    file.seekp(offset);
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.flush();
    REQUIRE_TRUE(file.good());
}

// Purpose: Assert that read-only verification rejects a fixture without creating any extraction files.
// Inputs: `archive` is a malformed or unsafe ZIP in an otherwise single-file test directory.
// Outputs: Requires an archive/security error and no filesystem additions.
void require_zip_verification_rejected(const std::filesystem::path& archive) {
    bool rejected = false;
    try {
        static_cast<void>(flitzzip::verify_zip(archive));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(archive.parent_path()),
                             std::filesystem::directory_iterator{}),
               1);
}

}  // namespace

TEST_CASE(zip64_verification_admits_small_members_with_32_bit_descriptors) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip64-member-descriptors")};
    const auto archive = cleanup.path / "descriptors.zip";
    const std::string expected = "Small members can use standard data descriptors.";
    write_verification_zip(archive, {{"first.txt", expected}, {"empty.txt", ""}}, MZ_NO_COMPRESSION,
                           MZ_ZIP_FLAG_WRITE_ZIP64);

    const auto inventory = flitzzip::inspect_zip(archive);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.members.front().size, expected.size());
    const auto readback = flitzzip::verify_zip(archive);
    REQUIRE_EQ(readback.entries, 2U);
    REQUIRE_EQ(readback.output_bytes, expected.size());
    const auto destination = cleanup.path / "restored";
    const auto extracted = flitzzip::extract_zip(archive, destination, false);
    REQUIRE_EQ(extracted.entries, 2U);
    REQUIRE_EQ(read_zip_verification_file(destination / "first.txt"), expected);
    REQUIRE_EQ(read_zip_verification_file(destination / "empty.txt"), "");
    flitzzip_test::export_compat_fixture(archive, destination);
}

// Purpose: Validate ZIP creation before replacing output and exercise both optional verification states.
// Inputs: A multi-window file, new/replacement archive paths, and verification enabled or disabled.
// Outputs: Requires read-back progress only when requested, unchanged output during verification, and correct bytes.
TEST_CASE(zip_write_verification_precedes_publication) {
    for (const bool existing : {false, true}) {
        for (const bool verify : {false, true}) {
            const auto root = test_temp_dir("zip-write-verification-order");
            const auto source = root / "source.txt";
            const auto archive = root / "output.zip";
            const std::string payload(192U * 1024U + 1U, 'Z');
            std::ofstream(source, std::ios::binary) << payload;
            if (existing) {
                std::ofstream(archive, std::ios::binary) << "existing ZIP bytes";
            }
            std::vector<flitzzip::ProgressSnapshot> snapshots;
            const auto created = flitzzip::compress_zip(
                {source}, archive, 5,
                [&](const auto& snapshot) {
                    if (snapshot.operation == flitzzip::OperationKind::Verify) {
                        REQUIRE_EQ(std::filesystem::exists(archive), existing);
                        if (existing) {
                            REQUIRE_EQ(read_zip_verification_file(archive), "existing ZIP bytes");
                        }
                        snapshots.push_back(snapshot);
                    }
                },
                verify);
            REQUIRE_EQ(!snapshots.empty(), verify);
            REQUIRE_EQ(created.input_bytes, payload.size());
            REQUIRE_EQ(created.output_bytes, std::filesystem::file_size(archive));
            if (verify) {
                REQUIRE_EQ(snapshots.front().processed_bytes, 0U);
                REQUIRE_EQ(snapshots.back().processed_bytes, payload.size());
                REQUIRE_EQ(snapshots.back().completed_entries, 1U);
            }
            const auto verified = flitzzip::verify_zip(archive);
            REQUIRE_EQ(verified.output_bytes, payload.size());
            REQUIRE_TRUE(!verified.gpu_used);
            REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}),
                       2);
            static_cast<void>(flitzzip::extract_zip(archive, root / "extracted", false));
            REQUIRE_EQ(read_zip_verification_file(root / "extracted" / source.filename()), payload);
            std::filesystem::remove_all(root);
        }
    }
}

// Purpose: Propagate cancellation from inside miniz's decoded-byte callback without publishing output.
// Inputs: A multi-window ZIP payload, initial/mid-file/final exceptions, and new/replacement destinations.
// Outputs: Requires the exact callback exception and removal of private output while preserving the original target.
TEST_CASE(zip_write_verification_cancellation_preserves_destination) {
    for (const bool existing : {false, true}) {
        for (const int phase : {0, 1, 2}) {
            const auto root = test_temp_dir("zip-write-verification-cancel");
            const auto source = root / "source.txt";
            const auto archive = root / "output.zip";
            std::ofstream(source, std::ios::binary) << std::string(192U * 1024U + 1U, 'C');
            if (existing) {
                std::ofstream(archive, std::ios::binary) << "existing ZIP bytes";
            }
            bool cancelled = false;
            try {
                static_cast<void>(flitzzip::compress_zip(
                    {source}, archive, 5,
                    [&](const auto& snapshot) {
                        if (snapshot.operation != flitzzip::OperationKind::Verify) {
                            return;
                        }
                        const bool at_start = snapshot.processed_bytes == 0;
                        const bool in_file =
                            snapshot.processed_bytes > 0 && snapshot.processed_bytes < snapshot.total_bytes;
                        const bool at_end = snapshot.completed_entries == snapshot.total_entries;
                        if ((phase == 0 && at_start) || (phase == 1 && in_file) || (phase == 2 && at_end)) {
                            throw flitzzip::ArchiveError("ZIP verification cancelled");
                        }
                    },
                    true));
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_EQ(std::string(error.what()), "ZIP verification cancelled");
                cancelled = true;
            }
            REQUIRE_TRUE(cancelled);
            REQUIRE_EQ(std::filesystem::exists(archive), existing);
            if (existing) {
                REQUIRE_EQ(read_zip_verification_file(archive), "existing ZIP bytes");
            }
            REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}),
                       existing ? 2 : 1);
            std::filesystem::remove_all(root);
        }
    }
}

// Inspect complete ordered ZIP member metadata independently of the payload CRC.
TEST_CASE(zip_inspection_reports_admitted_headers_without_decoding_payload) {
    const auto root = test_temp_dir("zip-inventory");
    const auto archive = root / "inventory.zipx";
    const std::string payload_name = "folder/caf\xC3\xA9.txt";
    write_verification_zip(archive, {{payload_name, "payload"}, {"folder/", ""}, {"empty.txt", ""}});
    corrupt_verification_zip(archive, static_cast<std::streamoff>(30U + payload_name.size()));
    const auto inventory = flitzzip::inspect_zip(archive);
    REQUIRE_EQ(inventory.archive_bytes, std::filesystem::file_size(archive));
    REQUIRE_EQ(inventory.declared_output_bytes, 7U);
    REQUIRE_EQ(inventory.members.size(), 3U);
    REQUIRE_EQ(inventory.members[0].path, payload_name);
    REQUIRE_EQ(inventory.members[0].size, 7U);
    REQUIRE_EQ(inventory.members[1].path, "folder");
    REQUIRE_TRUE(inventory.members[1].directory);
    REQUIRE_EQ(inventory.members[1].size, 0U);
    REQUIRE_EQ(inventory.members[2].path, "empty.txt");
    REQUIRE_TRUE(!inventory.members[2].directory);
    REQUIRE_EQ(inventory.members[2].size, 0U);
    require_zip_verification_rejected(archive);
    corrupt_verification_zip(archive, static_cast<std::streamoff>(30U + payload_name.size()));
    REQUIRE_EQ(flitzzip::verify_zip(archive).output_bytes, 7U);
    std::filesystem::remove_all(root);
}

// Purpose: Validate local headers even when the member has no decoded payload.
// Inputs: Otherwise valid empty-file and directory ZIPs with a corrupted local-header signature.
// Outputs: Requires rejection without output; central-directory-only validation must not report success.
TEST_CASE(zip_verification_rejects_corrupt_empty_entry_headers) {
    for (const auto* name : {"empty.txt", "empty/"}) {
        const auto root = test_temp_dir("zip-verification-empty-header");
        const auto archive = root / "empty.zip";
        write_verification_zip(archive, {{name, ""}});
        corrupt_verification_zip(archive, 0);
        require_zip_verification_rejected(archive);
        bool rejected = false;
        try {
            (void)flitzzip::inspect_zip(archive);
        } catch (const flitzzip::ArchiveError& error) {
            rejected =
                std::string_view(error.what()).find("ZIP entry headers failed verification") != std::string_view::npos;
        }
        REQUIRE_TRUE(rejected);
        std::filesystem::remove_all(root);
    }
}

// Purpose: Require empty regular members to have the CRC of their zero-byte payload before restore starts.
// Inputs: Two valid stored empty members, then a corruption of the second member's matching CRC fields only.
// Outputs: Verification and both restore routes reject the bad member before publication.
// Independent selection of the good member remains usable.
TEST_CASE(zip_restore_rejects_nonzero_empty_member_crc_before_output) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-empty-member-crc")};
    const auto archive = cleanup.path / "empty.zip";
    constexpr std::string_view good_name = "good.txt";
    constexpr std::string_view bad_name = "bad.txt";
    write_verification_zip(archive, {{std::string(good_name), ""}, {std::string(bad_name), ""}}, MZ_NO_COMPRESSION);

    const auto valid_bytes = read_zip_verification_file(archive);
    constexpr auto bad_local = 30U + good_name.size();
    constexpr auto central = bad_local + 30U + bad_name.size();
    constexpr auto bad_central = central + 46U + good_name.size();
    REQUIRE_EQ(valid_bytes.substr(bad_local, 4), std::string("PK\x03\x04", 4));
    REQUIRE_EQ(valid_bytes.substr(bad_local + 30U, bad_name.size()), bad_name);
    REQUIRE_EQ(valid_bytes.substr(central, 4), std::string("PK\x01\x02", 4));
    REQUIRE_EQ(valid_bytes.substr(bad_central, 4), std::string("PK\x01\x02", 4));
    REQUIRE_EQ(valid_bytes.substr(bad_central + 46U, bad_name.size()), bad_name);
    REQUIRE_EQ(valid_bytes.substr(bad_local + 14U, 12), std::string(12U, '\0'));
    REQUIRE_EQ(valid_bytes.substr(bad_central + 16U, 12), std::string(12U, '\0'));

    REQUIRE_EQ(flitzzip::verify_zip(archive).output_bytes, 0U);
    const auto valid_destination = cleanup.path / "valid";
    REQUIRE_EQ(flitzzip::extract_zip(archive, valid_destination, false).entries, 2U);
    REQUIRE_EQ(read_zip_verification_file(valid_destination / good_name), "");
    REQUIRE_EQ(read_zip_verification_file(valid_destination / bad_name), "");

    const std::string nonzero_crc("\x01\0\0\0", 4);
    overwrite_verification_zip_field(archive, static_cast<std::streamoff>(bad_local + 14U), nonzero_crc);
    overwrite_verification_zip_field(archive, static_cast<std::streamoff>(bad_central + 16U), nonzero_crc);
    auto expected = valid_bytes;
    expected.replace(bad_local + 14U, nonzero_crc.size(), nonzero_crc);
    expected.replace(bad_central + 16U, nonzero_crc.size(), nonzero_crc);
    REQUIRE_EQ(read_zip_verification_file(archive), expected);
    const auto inventory = flitzzip::inspect_zip(archive);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.members.back().size, 0U);
    REQUIRE_TRUE(!inventory.members.back().directory);

    bool verification_refused = false;
    try {
        (void)flitzzip::verify_zip(archive);
    } catch (const flitzzip::ArchiveError& error) {
        const auto message = std::string_view(error.what());
        verification_refused = message.find("payload failed verification") != std::string_view::npos;
    }
    REQUIRE_TRUE(verification_refused);

    const auto rejects_empty_crc = [](const auto& restore) {
        try {
            restore();
        } catch (const flitzzip::ArchiveError& error) {
            return std::string_view(error.what()).find("ZIP empty entry CRC is nonzero") != std::string_view::npos;
        }
        return false;
    };
    const auto absent = cleanup.path / "absent" / "restored";
    const bool full_refused = rejects_empty_crc([&] { (void)flitzzip::extract_zip(archive, absent, false); });
    const bool absent_unchanged = !std::filesystem::exists(absent.parent_path());

    const auto existing = cleanup.path / "existing";
    REQUIRE_TRUE(std::filesystem::create_directory(existing));
    {
        std::ofstream sentinel(existing / bad_name, std::ios::binary);
        sentinel << "unchanged";
        sentinel.close();
        REQUIRE_TRUE(sentinel.good());
    }
    const bool overwrite_refused = rejects_empty_crc([&] { (void)flitzzip::extract_zip(archive, existing, true); });
    const bool sentinel_unchanged = read_zip_verification_file(existing / bad_name) == "unchanged";
    const bool good_absent = !std::filesystem::exists(existing / good_name);

    const auto single_bad = cleanup.path / "single-bad";
    const bool member_refused = rejects_empty_crc(
        [&] { (void)flitzzip::extract_zip_member_in_context(archive, {.directory = single_bad}, bad_name); });
    const bool single_bad_unchanged = !std::filesystem::exists(single_bad);
    const auto single_good = cleanup.path / "single-good";
    const auto selected = flitzzip::extract_zip_member_in_context(archive, {.directory = single_good}, good_name);
    REQUIRE_EQ(selected.entries, 1U);
    REQUIRE_EQ(read_zip_verification_file(single_good / good_name), "");
    REQUIRE_TRUE(!std::filesystem::exists(single_good / bad_name));
    REQUIRE_EQ(read_zip_verification_file(archive), expected);

    REQUIRE_TRUE(full_refused);
    REQUIRE_TRUE(absent_unchanged);
    REQUIRE_TRUE(overwrite_refused);
    REQUIRE_TRUE(sentinel_unchanged);
    REQUIRE_TRUE(good_absent);
    REQUIRE_TRUE(member_refused);
    REQUIRE_TRUE(single_bad_unchanged);
}

// Purpose: Use complete central-directory names through validation and extraction beyond miniz's stat buffer.
// Inputs: A stored member with a safe nested path exceeding 511 bytes.
// Outputs: Requires successful header verification and byte-exact extraction under the complete path.
TEST_CASE(zip_verification_preserves_long_member_names) {
    const auto root = test_temp_dir("zip-verification-long-name");
    const auto archive = root / "long.zip";
    std::string name;
    for (unsigned index = 0; index < 7U; ++index) {
        name += std::string(80, static_cast<char>('a' + index)) + '/';
    }
    name += "payload.txt";
    REQUIRE_TRUE(name.size() > 511U);
    write_verification_zip(archive, {{name, "long member payload"}});
    const auto verified = flitzzip::verify_zip(archive);
    REQUIRE_EQ(verified.entries, 1U);
    static_cast<void>(flitzzip::extract_zip(archive, root / "extracted", false));
    const auto target =
        std::filesystem::path(flitzzip::windows_api_path(root / "extracted" / std::filesystem::path(name)));
    REQUIRE_EQ(read_zip_verification_file(target), "long member payload");
    std::filesystem::remove_all(std::filesystem::path(flitzzip::windows_api_path(root)));
}

// Purpose: Reject hostile central-directory names and unsupported entry properties before any extraction writes.
// Inputs: A valid stored ZIP control and bounded fixtures for NUL, encryption, method, empty and over-limit names.
// Outputs: Both public readers reject the exact unsafe property, retain existing files, and leave no private payloads.
TEST_CASE(zip_metadata_admission_rejects_hostile_names_and_methods) {
    const auto root = test_temp_dir("zip-hostile-metadata");
    const auto valid_archive = root / "valid.zip";
    write_verification_zip(valid_archive, {{"safe.txt", "payload"}});
    REQUIRE_EQ(flitzzip::verify_zip(valid_archive).output_bytes, 7U);
    static_cast<void>(flitzzip::extract_zip(valid_archive, root / "valid-output", false));
    REQUIRE_EQ(read_zip_verification_file(root / "valid-output" / "safe.txt"), "payload");

    for (const int variant : {0, 1, 2, 3, 4}) {
        const auto archive = root / ("hostile-" + std::to_string(variant) + ".zip");
        const auto name = variant == 4 ? std::string(32U * 1024U + 1U, 'A') : std::string("safe.txt");
        write_verification_zip(archive, {{name, "payload"}});
        const auto bytes = read_zip_verification_file(archive);
        REQUIRE_TRUE(bytes.starts_with(std::string("PK\x03\x04", 4)));
        const auto central = bytes.find(std::string("PK\x01\x02", 4));
        REQUIRE_TRUE(central != std::string::npos);
        REQUIRE_TRUE(central + 46U + 8U <= bytes.size());
        const char* expected = nullptr;
        if (variant == 0) {
            overwrite_verification_zip_field(archive, static_cast<std::streamoff>(central + 46U + 1U),
                                             std::string(1, '\0'));
            expected = "ZIP filename contains an embedded NUL";
        } else if (variant == 1) {
            // ZIP general-purpose flag bit 0 declares encryption.
            overwrite_verification_zip_field(archive, static_cast<std::streamoff>(central + 8U),
                                             std::string("\x01\x00", 2));
            expected = "ZIP entry uses an unsupported method or encryption";
        } else if (variant == 2) {
            // Method 99 is not in the supported ZIP method set.
            overwrite_verification_zip_field(archive, static_cast<std::streamoff>(central + 10U),
                                             std::string("\x63\x00", 2));
            expected = "ZIP entry uses an unsupported method or encryption";
        } else if (variant == 3) {
            // A central-directory member with no declared name cannot select an extraction target.
            overwrite_verification_zip_field(archive, static_cast<std::streamoff>(central + 28U),
                                             std::string("\x00\x00", 2));
            expected = "cannot open ZIP archive:";
        } else {
            expected = "ZIP filename is empty or exceeds FlitzZip resource limits";
        }

        const auto destination = root / ("output-" + std::to_string(variant));
        std::filesystem::create_directories(destination);
        std::ofstream(destination / "sentinel.txt", std::ios::binary) << "unchanged";
        const auto require_rejection = [&](auto&& operation) {
            bool rejected = false;
            try {
                operation();
            } catch (const flitzzip::SecurityError& error) {
                REQUIRE_EQ(variant, 0);
                REQUIRE_EQ(std::string(error.what()), expected);
                rejected = true;
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_TRUE(variant != 0);
                if (variant == 3) {
                    REQUIRE_TRUE(std::string(error.what()).starts_with(expected));
                } else {
                    REQUIRE_EQ(std::string(error.what()), expected);
                }
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
        };
        require_rejection([&] { static_cast<void>(flitzzip::verify_zip(archive)); });
        require_rejection([&] { static_cast<void>(flitzzip::extract_zip(archive, destination, true)); });
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
        REQUIRE_EQ(read_zip_verification_file(destination / "sentinel.txt"), "unchanged");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Detect stored payload corruption without writing a decompressed copy.
// Inputs: One stored ZIP member with a flipped first payload byte and intact headers.
// Outputs: Requires the production CRC validator to reject the archive without filesystem additions.
TEST_CASE(zip_verification_rejects_corrupt_payload) {
    const auto root = test_temp_dir("zip-verification-crc");
    const auto archive = root / "corrupt.zip";
    const std::string name = "payload.txt";
    write_verification_zip(archive, {{name, "uncorrupted payload"}});
    corrupt_verification_zip(archive, static_cast<std::streamoff>(30U + name.size()));
    require_zip_verification_rejected(archive);
    std::filesystem::remove_all(root);
}

// Purpose: Share path admission between read-only verification and extraction.
// Inputs: ZIPs containing traversal, reserved names, path collisions, or invalid declared UTF-8.
// Outputs: Requires each unsafe entry set to fail without creating extraction files.
TEST_CASE(zip_verification_rejects_unsafe_paths) {
    for (const auto& entries :
         std::vector<std::vector<std::pair<std::string, std::string>>>{{{"../escape.txt", "bytes"}},
                                                                       {{"CON.txt", "bytes"}},
                                                                       {{"same.txt", "first"}, {"same.txt", "second"}},
                                                                       {{"invalid-\xFF.txt", "bytes"}}}) {
        const auto root = test_temp_dir("zip-verification-unsafe-paths");
        const auto archive = root / "unsafe.zip";
        write_verification_zip(archive, entries);
        require_zip_verification_rejected(archive);
        std::filesystem::remove_all(root);
    }
}

// Purpose: Verify valid empty/directory entries and observable progress for an empty ZIP container.
// Inputs: Empty, empty-file, and directory-only ZIP fixtures.
// Outputs: Requires complete counters and no decompressed output on disk.
TEST_CASE(zip_verification_empty_archives_report_progress) {
    for (const auto& entries :
         std::vector<std::vector<std::pair<std::string, std::string>>>{{}, {{"empty.txt", ""}}, {{"empty/", ""}}}) {
        const auto root = test_temp_dir("zip-verification-empty-progress");
        const auto archive = root / "empty.zip";
        write_verification_zip(archive, entries);
        std::vector<flitzzip::ProgressSnapshot> snapshots;
        const auto stats = flitzzip::verify_zip(archive, [&](const auto& snapshot) { snapshots.push_back(snapshot); });
        REQUIRE_TRUE(!snapshots.empty());
        REQUIRE_EQ(snapshots.back().completed_entries, entries.size());
        REQUIRE_EQ(stats.entries, entries.size());
        REQUIRE_EQ(stats.output_bytes, 0U);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 1);
        std::filesystem::remove_all(root);
    }
}

// Purpose: Exercise two independently owned reader contexts across callback cancellation.
// Inputs: Test-owned stored members that touch several read windows and a second independent ZIP.
// Outputs: Cancellation after a completed member leaves both archives unchanged; a fresh verification and
// extraction must still restore every member, with no callback state borrowed from the interrupted reader.
TEST_CASE(zip_reader_ownership_reentrant_cancellation_preserves_fresh_reads) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-reader-ownership")};
    const auto archive = cleanup.path / "outer.zip";
    const auto nested = cleanup.path / "nested.zip";
    const std::string first = "first";
    const std::string second(9000U, 'B');
    const std::string third = "third";
    write_verification_zip(archive,
                           {{"first.txt", first}, {"second.txt", second}, {"third.txt", third}, {"empty.txt", ""}},
                           MZ_NO_COMPRESSION);
    write_verification_zip(nested, {{"inner.txt", "inner"}}, MZ_NO_COMPRESSION);
    const auto outer_before = read_zip_verification_file(archive);
    const auto nested_before = read_zip_verification_file(nested);
    bool interrupted = false;
    bool visited_nested = false;
    try {
        static_cast<void>(flitzzip::verify_zip(archive, [&](const auto& snapshot) {
            if (snapshot.operation == flitzzip::OperationKind::Verify && snapshot.completed_entries == 1U &&
                !visited_nested) {
                visited_nested = true;
                REQUIRE_EQ(flitzzip::inspect_zip(nested).members.size(), 1U);
                REQUIRE_EQ(flitzzip::verify_zip(nested).output_bytes, 5U);
                throw flitzzip::ArchiveError("ZIP owner interruption");
            }
        }));
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_EQ(std::string(error.what()), "ZIP owner interruption");
        interrupted = true;
    }
    REQUIRE_TRUE(interrupted && visited_nested);
    REQUIRE_EQ(read_zip_verification_file(archive), outer_before);
    REQUIRE_EQ(read_zip_verification_file(nested), nested_before);
    const auto fresh = flitzzip::verify_zip(archive);
    REQUIRE_EQ(fresh.entries, 4U);
    REQUIRE_EQ(fresh.output_bytes, first.size() + second.size() + third.size());
    const auto restored = cleanup.path / "restored";
    REQUIRE_EQ(flitzzip::extract_zip(archive, restored, false).entries, 4U);
    REQUIRE_EQ(read_zip_verification_file(restored / "first.txt"), first);
    REQUIRE_EQ(read_zip_verification_file(restored / "second.txt"), second);
    REQUIRE_EQ(read_zip_verification_file(restored / "third.txt"), third);
    REQUIRE_EQ(read_zip_verification_file(restored / "empty.txt"), "");
    REQUIRE_EQ(read_zip_verification_file(archive), outer_before);
    REQUIRE_EQ(read_zip_verification_file(nested), nested_before);
}

// Purpose: Read a real ZIP exclusively through the moved, self-owned pinned source, including EOF and cache boundaries.
// Inputs: Test-owned, independently written stored archives with distinct identities and equal payload extents.
// Outputs: Exact raw/decoded bytes through Miniz's user read callback; source and unrelated archive are unchanged.
TEST_CASE(zip_reader_uses_held_source_across_bounded_reads) {
    using flitzzip::zip_detail::ZipReadWindow;
    static_assert(!std::is_copy_constructible_v<ZipReadWindow>);
    static_assert(!std::is_move_constructible_v<ZipReadWindow>);

    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-reader-held-source")};
    const auto archive = cleanup.path / "held.zip";
    const auto foreign = cleanup.path / "other.zip";
    const auto relocated = cleanup.path / "released.zip";
    std::string payload(3U * 65536U + 19U, '\0');
    for (std::size_t i = 0U; i < payload.size(); ++i) {
        payload[i] = static_cast<char>(i % 251U);
    }
    write_verification_zip(archive, {{"payload.bin", payload}}, MZ_NO_COMPRESSION);
    write_verification_zip(foreign, {{"payload.bin", std::string(payload.size(), 'X')}}, MZ_NO_COMPRESSION);
    const auto before = read_zip_verification_file(archive);
    const auto foreign_before = read_zip_verification_file(foreign);
    REQUIRE_EQ(before.size(), foreign_before.size());
    REQUIRE_TRUE(before != foreign_before);
    {
        auto source = flitzzip::pin_source_file(archive);
        REQUIRE_TRUE(source.refers_to_same_file(archive));
        REQUIRE_TRUE(!source.refers_to_same_file(foreign));
        ZipReadWindow reader(std::move(source));
        auto& zip = reader.archive();
        REQUIRE_EQ(mz_zip_get_type(&zip), MZ_ZIP_TYPE_USER);
        REQUIRE_EQ(reader.source_size(), before.size());
        REQUIRE_EQ(mz_zip_get_archive_size(&zip), before.size());
        std::string raw(before.size(), '\0');
        const auto read = [&](mz_uint64 offset, void* output, std::size_t extent) {
            return zip.m_pRead(zip.m_pIO_opaque, offset, output, extent);
        };
        REQUIRE_EQ(read(0U, raw.data(), raw.size()), raw.size());
        REQUIRE_EQ(raw, before);
        std::string tail(19U, 'Z');
        REQUIRE_EQ(read(before.size() - 7U, tail.data(), tail.size()), 7U);
        REQUIRE_EQ(tail, before.substr(before.size() - 7U) + std::string(12U, 'Z'));
        REQUIRE_EQ(read(before.size(), tail.data(), tail.size()), 0U);
        REQUIRE_EQ(read(before.size() + 1U, nullptr, 0U), 0U);
        reader.begin_entry(0U, 0U, true);
        REQUIRE_TRUE(reader.local_extra().empty());
        reader.activate();
        reader.begin_entry(0U);
        reader.begin_entry(0U);
        REQUIRE_EQ(read(2U, raw.data(), 30U), 30U);
        REQUIRE_EQ(raw.substr(0U, 30U), before.substr(2U, 30U));
        REQUIRE_EQ(read(4090U, raw.data(), raw.size() - 4090U), raw.size() - 4090U);
        REQUIRE_EQ(raw.substr(0U, raw.size() - 4090U), before.substr(4090U));
        std::string decoded(payload.size(), '\0');
        REQUIRE_TRUE(mz_zip_reader_extract_to_mem(&zip, 0U, decoded.data(), decoded.size(), 0U));
        REQUIRE_EQ(decoded, payload);
        reader.require_current_source();
    }
    const auto check_lock = [&] {
        std::error_code error;
        std::filesystem::rename(archive, relocated, error);
        REQUIRE_TRUE(static_cast<bool>(error));
        REQUIRE_TRUE(!std::filesystem::exists(relocated));
    };
    bool inspected = false;
    const auto inventory = flitzzip::inspect_zip(archive, [&] {
        if (!inspected) {
            check_lock();
            inspected = true;
        }
    });
    REQUIRE_TRUE(inspected);
    REQUIRE_EQ(inventory.archive_bytes, before.size());
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members.front().size, payload.size());
    bool verified = false;
    const auto verification = flitzzip::verify_zip(archive, [&](const auto&) {
        if (!verified) {
            check_lock();
            verified = true;
        }
    });
    REQUIRE_TRUE(verified);
    REQUIRE_EQ(verification.input_bytes, before.size());
    REQUIRE_EQ(verification.output_bytes, payload.size());
    const auto destination = cleanup.path / "restored";
    bool extracted = false;
    const auto extraction = flitzzip::extract_zip(archive, destination, false, [&](const auto&) {
        if (!extracted) {
            check_lock();
            extracted = true;
        }
    });
    REQUIRE_TRUE(extracted);
    REQUIRE_EQ(extraction.input_bytes, before.size());
    REQUIRE_EQ(extraction.output_bytes, payload.size());
    REQUIRE_EQ(read_zip_verification_file(destination / "payload.bin"), payload);
    struct Stop {};
    bool cancelled = false;
    try {
        static_cast<void>(flitzzip::inspect_zip(archive, [&] {
            check_lock();
            throw Stop{};
        }));
    } catch (const Stop&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    // A prior same-parent rename was refused while held; it must now succeed after every owner retires.
    std::filesystem::rename(archive, relocated);
    std::filesystem::rename(relocated, archive);
    REQUIRE_EQ(read_zip_verification_file(archive), before);
    REQUIRE_EQ(read_zip_verification_file(foreign), foreign_before);
}

// Purpose: Preserve the Miniz reader's physical EOCD discovery and logical read origin for prefixed ZIPs.
// Inputs: Independently authored ordinary stored ZIP and writer-generated ZIP64, with nonzero unrelated prefix bytes.
// Outputs: Old file-reader reference and held user-reader agree on the start, logical extent, raw and decoded bytes.
TEST_CASE(zip_reader_preserves_prefixed_logical_offsets) {
    using flitzzip::zip_detail::ZipReadWindow;
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-reader-prefixed-extent")};
    const std::string payload(2U * 65536U + 17U, 'Q');
    const auto normal = cleanup.path / "normal.zip";
    const auto zip64 = cleanup.path / "zip64.zip";
    write_verification_zip(normal, {{"payload.bin", payload}}, MZ_NO_COMPRESSION);
    write_verification_zip(zip64, {{"payload.bin", payload}}, MZ_NO_COMPRESSION, MZ_ZIP_FLAG_WRITE_ZIP64);
    const auto normal_bytes = read_zip_verification_file(normal);
    const auto zip64_bytes = read_zip_verification_file(zip64);
    const auto exercise = [&](std::size_t prefix_size, const std::string& base, std::string_view suffix) {
        const auto name = std::string(suffix) + "-" + std::to_string(prefix_size);
        const auto archive = cleanup.path / (name + ".zip");
        const auto destination = cleanup.path / (name + "-restored");
        const std::string prefix(prefix_size, 'P');
        {
            std::ofstream output(archive, std::ios::binary);
            REQUIRE_TRUE(output.is_open());
            output.write(prefix.data(), static_cast<std::streamsize>(prefix.size()));
            output.write(base.data(), static_cast<std::streamsize>(base.size()));
            output.close();
            REQUIRE_TRUE(output.good());
        }
        const auto physical = read_zip_verification_file(archive);
        REQUIRE_EQ(physical, prefix + base);
        // The previous independent Miniz file path is only a fixture reference, never a production fallback.
        {
            const auto utf8 = archive.generic_u8string();
            const std::string filename(utf8.begin(), utf8.end());
            mz_zip_archive reference{};
            const bool opened =
                mz_zip_reader_init_file(&reference, filename.c_str(), MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY) != 0;
            REQUIRE_TRUE(opened);
            try {
                REQUIRE_EQ(mz_zip_get_archive_file_start_offset(&reference), prefix_size);
                REQUIRE_EQ(mz_zip_get_archive_size(&reference), base.size());
                std::string decoded(payload.size(), '\0');
                REQUIRE_TRUE(mz_zip_reader_extract_to_mem(&reference, 0U, decoded.data(), decoded.size(), 0U));
                REQUIRE_EQ(decoded, payload);
            } catch (...) {
                mz_zip_reader_end(&reference);
                throw;
            }
            REQUIRE_TRUE(mz_zip_reader_end(&reference));
        }
        {
            ZipReadWindow reader(flitzzip::pin_source_file(archive));
            auto& zip = reader.archive();
            REQUIRE_EQ(mz_zip_get_type(&zip), MZ_ZIP_TYPE_USER);
            REQUIRE_EQ(mz_zip_get_archive_file_start_offset(&zip), prefix_size);
            REQUIRE_EQ(mz_zip_get_archive_size(&zip), base.size());
            REQUIRE_EQ(reader.source_size(), physical.size());
            const auto read = [&](mz_uint64 offset, void* output, std::size_t extent) {
                return zip.m_pRead(zip.m_pIO_opaque, offset, output, extent);
            };
            std::string raw(base.size(), '\0');
            REQUIRE_EQ(read(0U, raw.data(), raw.size()), raw.size());
            REQUIRE_EQ(raw, base);
            std::string tail(19U, 'Z');
            REQUIRE_EQ(read(base.size() - 7U, tail.data(), tail.size()), 7U);
            REQUIRE_EQ(tail, base.substr(base.size() - 7U) + std::string(12U, 'Z'));
            REQUIRE_EQ(read(base.size(), tail.data(), tail.size()), 0U);
            REQUIRE_EQ(read(0U, nullptr, 1U), 0U);
            reader.activate();
            reader.begin_entry(0U);
            reader.begin_entry(0U);
            REQUIRE_EQ(read(0U, nullptr, 1U), 0U);
            REQUIRE_EQ(read(2U, raw.data(), 30U), 30U);
            REQUIRE_EQ(raw.substr(0U, 30U), base.substr(2U, 30U));
            REQUIRE_EQ(read(4090U, raw.data(), raw.size() - 4090U), raw.size() - 4090U);
            REQUIRE_EQ(raw.substr(0U, raw.size() - 4090U), base.substr(4090U));
            std::string decoded(payload.size(), '\0');
            REQUIRE_TRUE(mz_zip_reader_extract_to_mem(&zip, 0U, decoded.data(), decoded.size(), 0U));
            REQUIRE_EQ(decoded, payload);
            reader.require_current_source();
        }
        const auto inventory = flitzzip::inspect_zip(archive);
        REQUIRE_EQ(inventory.archive_bytes, physical.size());
        REQUIRE_EQ(inventory.members.size(), 1U);
        REQUIRE_EQ(inventory.members.front().size, payload.size());
        const auto verified = flitzzip::verify_zip(archive);
        REQUIRE_EQ(verified.input_bytes, physical.size());
        REQUIRE_EQ(verified.output_bytes, payload.size());
        const auto extracted = flitzzip::extract_zip(archive, destination, false);
        REQUIRE_EQ(extracted.input_bytes, physical.size());
        REQUIRE_EQ(extracted.output_bytes, payload.size());
        REQUIRE_EQ(read_zip_verification_file(destination / "payload.bin"), payload);
        REQUIRE_EQ(read_zip_verification_file(archive), physical);
    };
    for (const auto prefix : {std::size_t{1U}, std::size_t{4095U}, std::size_t{4096U}, std::size_t{65537U}}) {
        exercise(prefix, normal_bytes, "plain");
    }
    // This single writer-generated ZIP64 case is intentionally not a general ZIP64/SFX acceptance claim.
    exercise(4096U, zip64_bytes, "zip64");
}

// Independently frozen stored-member headers; the ZIP64 cases use small standard descriptors.
namespace {

constexpr std::string_view kRegularEmptyWire =
    "504b030414000000000000002100480383a3030000000300000008000000676f6f642e747874414243504b0304140000"
    "0000000000210000000000000000000000000009000000656d7074792e747874504b0102140014000000000000002100"
    "480383a30300000003000000080000000000000000000000000000000000676f6f642e747874504b0102140014000000"
    "000000002100000000000000000000000000090000000000000000000000000029000000656d7074792e747874504b05"
    "0600000000020002006d000000500000000000";

constexpr std::string_view kDirectoryEmptyWire =
    "504b030414000000000000002100480383a3030000000300000008000000676f6f642e747874414243504b0304140000"
    "0000000000210000000000000000000000000006000000656d7074792f504b0102140014000000000000002100480383"
    "a30300000003000000080000000000000000000000000000000000676f6f642e747874504b0102140014000000000000"
    "002100000000000000000000000000060000000000000000001000000029000000656d7074792f504b05060000000002"
    "0002006a0000004d0000000000";

constexpr std::string_view kDescriptorEmptyWire =
    "504b03041400080000000000210000000000000000000000000008000000676f6f642e747874414243504b0708480383"
    "a30300000003000000504b03041400080000000000210000000000000000000000000009000000656d7074792e747874"
    "504b0708000000000000000000000000504b03041400080000000000210000000000000000000000000006000000656d"
    "7074792f504b0708000000000000000000000000504b0102140014000800000000002100480383a30300000003000000"
    "080000000000000000000000000000000000676f6f642e747874504b0102140014000800000000002100000000000000"
    "000000000000090000000000000000000000000039000000656d7074792e747874504b01021400140008000000000021"
    "00000000000000000000000000060000000000000000001000000070000000656d7074792f504b050600000000030003"
    "00a1000000a40000000000";

constexpr std::string_view kZip64DescriptorEmptyWire =
    "504b03042d00080000000000210000000000000000000000000008000000676f6f642e747874414243504b0708480383"
    "a30300000003000000504b03042d00080000000000210000000000000000000000000009000000656d7074792e747874"
    "504b0708000000000000000000000000504b03042d00080000000000210000000000000000000000000006000000656d"
    "7074792f504b0708000000000000000000000000504b01022d002d000800000000002100480383a30300000003000000"
    "080000000000000000000000000000000000676f6f642e747874504b01022d002d000800000000002100000000000000"
    "000000000000090000000000000000000000000039000000656d7074792e747874504b01022d002d0008000000000021"
    "00000000000000000000000000060000000000000000001000000070000000656d7074792f504b06062c000000000000"
    "002d002d00000000000000000003000000000000000300000000000000a100000000000000a400000000000000504b06"
    "0700000000450100000000000001000000504b050600000000ffffffffffffffffffffffff0000";

constexpr std::string_view kZip64EmptyWire =
    "504b03042d000000000000002100480383a3030000000300000008000000676f6f642e747874414243504b03042d0000"
    "0000000000210000000000000000000000000009000000656d7074792e747874504b03042d0000000000000021000000"
    "0000000000000000000006000000656d7074792f504b01022d002d000000000000002100480383a30300000003000000"
    "080000000000000000000000000000000000676f6f642e747874504b01022d002d000000000000002100000000000000"
    "000000000000090000000000000000000000000029000000656d7074792e747874504b01022d002d0000000000000021"
    "00000000000000000000000000060000000000000000001000000050000000656d7074792f504b06062c000000000000"
    "002d002d00000000000000000003000000000000000300000000000000a1000000000000007400000000000000504b06"
    "0700000000150100000000000001000000504b050600000000ffffffffffffffffffffffff0000";

std::string frozen_empty_header_wire(std::string_view hex, std::size_t prefix = 0U) {
    REQUIRE_EQ(hex.size() % 2U, 0U);
    const auto nibble = [](char value) -> unsigned {
        if (value >= '0' && value <= '9') {
            return static_cast<unsigned>(value - '0');
        }
        REQUIRE_TRUE(value >= 'a' && value <= 'f');
        return static_cast<unsigned>(value - 'a') + 10U;
    };
    std::string result(prefix, 'P');
    for (std::size_t i = 0; i < hex.size(); i += 2U) {
        result.push_back(static_cast<char>((nibble(hex[i]) << 4U) | nibble(hex[i + 1U])));
    }
    return result;
}

void write_frozen_empty_header_wire(const std::filesystem::path& path, const std::string& bytes) {
    std::ofstream output(path, std::ios::binary);
    REQUIRE_TRUE(output.is_open());
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    REQUIRE_TRUE(output.good());
}

}  // namespace

// Purpose: Refuse selected empty regular/directory local-header mismatch before any restore output.
// Inputs: Independently frozen healthy first member and empty second member, with one local byte changed.
// Outputs: Full/eligible single restore preserves absent ancestors and existing sentinels.
// Healthy independent selection remains usable.
TEST_CASE(zip_restore_checks_selected_empty_local_headers_before_output) {
    for (const bool directory : {false, true}) {
        for (const std::size_t mutation : {41U, 71U}) {
            flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-empty-local-header")};
            const auto archive = cleanup.path / "archive.zip";
            const auto wire = frozen_empty_header_wire(directory ? kDirectoryEmptyWire : kRegularEmptyWire);
            write_frozen_empty_header_wire(archive, wire);
            const auto bad_name = directory ? "empty" : "empty.txt";
            REQUIRE_EQ(flitzzip::verify_zip(archive).output_bytes, 3U);
            const auto valid_destination = cleanup.path / "valid";
            REQUIRE_EQ(flitzzip::extract_zip(archive, valid_destination, false).entries, 2U);
            REQUIRE_EQ(read_zip_verification_file(valid_destination / "good.txt"), "ABC");
            if (directory) {
                REQUIRE_TRUE(std::filesystem::is_directory(valid_destination / bad_name));
            } else {
                REQUIRE_EQ(read_zip_verification_file(valid_destination / bad_name), "");
            }

            REQUIRE_EQ(wire.substr(41U, 4U), std::string("PK\x03\x04", 4U));
            REQUIRE_EQ(wire.at(71U), 'e');
            corrupt_verification_zip(archive, static_cast<std::streamoff>(mutation));
            auto expected = wire;
            expected.at(mutation) = static_cast<char>(static_cast<unsigned char>(expected.at(mutation)) ^ 1U);
            REQUIRE_EQ(read_zip_verification_file(archive), expected);
            const auto rejects_headers = [](const auto& operation) {
                try {
                    operation();
                } catch (const flitzzip::ArchiveError& error) {
                    return std::string_view(error.what()).find("ZIP entry headers failed verification") !=
                           std::string_view::npos;
                }
                return false;
            };
            REQUIRE_TRUE(rejects_headers([&] { (void)flitzzip::verify_zip(archive); }));
            REQUIRE_TRUE(rejects_headers([&] { (void)flitzzip::inspect_zip(archive); }));

            const auto absent = cleanup.path / "absent" / "restored";
            const bool full_refused = rejects_headers([&] { (void)flitzzip::extract_zip(archive, absent, false); });
            const bool absent_unchanged = !std::filesystem::exists(absent.parent_path());

            const auto existing = cleanup.path / "existing";
            REQUIRE_TRUE(std::filesystem::create_directory(existing));
            if (directory) {
                REQUIRE_TRUE(std::filesystem::create_directory(existing / bad_name));
            }
            const auto sentinel = directory ? existing / bad_name / "sentinel.txt" : existing / bad_name;
            write_frozen_empty_header_wire(sentinel, "unchanged");
            const bool overwrite_refused =
                rejects_headers([&] { (void)flitzzip::extract_zip(archive, existing, true); });
            const bool sentinel_unchanged = read_zip_verification_file(sentinel) == "unchanged";
            const bool good_absent = !std::filesystem::exists(existing / "good.txt");

            if (!directory) {
                const auto single_bad = cleanup.path / "single-bad";
                const bool member_refused = rejects_headers([&] {
                    (void)flitzzip::extract_zip_member_in_context(archive, {.directory = single_bad}, bad_name);
                });
                REQUIRE_TRUE(member_refused);
                REQUIRE_TRUE(!std::filesystem::exists(single_bad));
            }
            const auto single_good = cleanup.path / "single-good";
            const auto selected =
                flitzzip::extract_zip_member_in_context(archive, {.directory = single_good}, "good.txt");
            REQUIRE_EQ(selected.entries, 1U);
            REQUIRE_EQ(read_zip_verification_file(single_good / "good.txt"), "ABC");
            REQUIRE_TRUE(!std::filesystem::exists(single_good / bad_name));
            REQUIRE_EQ(read_zip_verification_file(archive), expected);

            REQUIRE_TRUE(full_refused);
            REQUIRE_TRUE(absent_unchanged);
            REQUIRE_TRUE(overwrite_refused);
            REQUIRE_TRUE(sentinel_unchanged);
            REQUIRE_TRUE(good_absent);
        }
    }
}

// Purpose: Preserve valid selected empty-header compatibility for descriptor, ZIP64 and prefixed archives.
// Inputs: Fixed independently authored wire controls with ordinary small descriptors and global ZIP64, plus a prefix.
// Outputs: Complete inventory, verify and restore remain exact, including empty file/directory and member selection.
TEST_CASE(zip_restore_preserves_selected_empty_header_compatible_formats) {
    const std::vector<std::pair<std::string_view, std::size_t>> cases{
        {kDescriptorEmptyWire, 0U},
        {kZip64DescriptorEmptyWire, 0U},
        {kZip64DescriptorEmptyWire, 4096U},
        {kZip64EmptyWire, 0U},
        {kZip64EmptyWire, 4096U},
    };
    for (const auto& [hex, prefix] : cases) {
        flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-empty-header-valid")};
        const auto archive = cleanup.path / "archive.zip";
        const auto bytes = frozen_empty_header_wire(hex, prefix);
        write_frozen_empty_header_wire(archive, bytes);
        const auto inventory = flitzzip::inspect_zip(archive);
        REQUIRE_EQ(inventory.members.size(), 3U);
        REQUIRE_EQ(inventory.declared_output_bytes, 3U);
        REQUIRE_EQ(flitzzip::verify_zip(archive).output_bytes, 3U);
        const auto restored = cleanup.path / "restored";
        REQUIRE_EQ(flitzzip::extract_zip(archive, restored, false).entries, 3U);
        REQUIRE_EQ(read_zip_verification_file(restored / "good.txt"), "ABC");
        REQUIRE_EQ(read_zip_verification_file(restored / "empty.txt"), "");
        REQUIRE_TRUE(std::filesystem::is_directory(restored / "empty"));
        const auto single = cleanup.path / "single";
        REQUIRE_EQ(flitzzip::extract_zip_member_in_context(archive, {.directory = single}, "empty.txt").entries, 1U);
        REQUIRE_EQ(read_zip_verification_file(single / "empty.txt"), "");
        REQUIRE_TRUE(!std::filesystem::exists(single / "good.txt"));
        REQUIRE_EQ(read_zip_verification_file(archive), bytes);
    }
}

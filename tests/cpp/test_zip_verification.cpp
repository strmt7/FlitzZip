#include "core/result.hpp"
#include "core/path_text.hpp"
#include "zip/zip_adapter.hpp"
#include "miniz.h"
#include "test_compat_fixture.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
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

#include "test_archive_entry_progress.hpp"
#include "test_compat_fixture.hpp"
#include "test_util.hpp"
#include "core/archive_format.hpp"
#include "core/file_publish.hpp"
#include "core/path_text.hpp"
#include "core/resource_limits.hpp"
#include "core/windows_handle.hpp"
#include "zip/zip_adapter.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <sys/utime.h>
#include <utility>
#include <vector>
#include <windows.h>

#include "miniz.h"

namespace {

// Purpose: Set a ZIP fixture's modification time through the Windows file API.
// Inputs: `path` names an existing file or directory and `unix_seconds` is a valid Windows timestamp.
// Outputs: Updates the fixture's modification time or fails the test.
void set_zip_fixture_modified_time(const std::filesystem::path& path, std::int64_t unix_seconds) {
    constexpr std::int64_t epoch_offset_seconds = 11644473600;
    constexpr std::uint64_t ticks_per_second = 10000000;
    ULARGE_INTEGER ticks{};
    ticks.QuadPart = static_cast<std::uint64_t>(unix_seconds + epoch_offset_seconds) * ticks_per_second;
    const FILETIME modified{ticks.LowPart, ticks.HighPart};
    const flitzzip::windows_detail::HandleOwner handle(
        CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    REQUIRE_TRUE(handle.get() != INVALID_HANDLE_VALUE);
    REQUIRE_TRUE(SetFileTime(handle.get(), nullptr, nullptr, &modified) != 0);
}

void require_zip_completion(bool extracting) {
    flitzzip_test::require_archive_entry_completion(
        "zip-final-entry", extracting,
        [](const auto& sources, const auto& archive, const auto& callback) {
            return flitzzip::compress_zip(sources, archive, 5, callback);
        },
        [](const auto& archive, const auto& output, bool overwrite, const auto& callback) {
            return flitzzip::extract_zip(archive, output, overwrite, callback);
        });
}

// Purpose: Write a little-endian 16-bit ZIP field to a binary stream.
// Inputs: `out` is the destination stream and `value` is the field value.
// Outputs: Appends two bytes to the stream.
void zip_write_u16(std::ostream& out, std::uint16_t value) {
    const char bytes[] = {
        static_cast<char>(value & 0xFF),
        static_cast<char>((value >> 8) & 0xFF),
    };
    out.write(bytes, sizeof(bytes));
}

// Purpose: Write a little-endian 32-bit ZIP field to a binary stream.
// Inputs: `out` is the destination stream and `value` is the field value.
// Outputs: Appends four bytes to the stream.
void zip_write_u32(std::ostream& out, std::uint32_t value) {
    const char bytes[] = {
        static_cast<char>(value & 0xFF),
        static_cast<char>((value >> 8) & 0xFF),
        static_cast<char>((value >> 16) & 0xFF),
        static_cast<char>((value >> 24) & 0xFF),
    };
    out.write(bytes, sizeof(bytes));
}

std::string zip_ntfs_modification_field(std::uint64_t ticks) {
    std::ostringstream bytes(std::ios::binary);
    zip_write_u16(bytes, 0x000a);
    zip_write_u16(bytes, 32);
    zip_write_u32(bytes, 0);
    zip_write_u16(bytes, 1);
    zip_write_u16(bytes, 24);
    zip_write_u32(bytes, static_cast<std::uint32_t>(ticks));
    zip_write_u32(bytes, static_cast<std::uint32_t>(ticks >> 32U));
    bytes << std::string(16, '\0');
    return bytes.str();
}

std::string zip_extended_modification_field(std::uint32_t seconds) {
    std::ostringstream bytes(std::ios::binary);
    zip_write_u16(bytes, 0x5455);
    zip_write_u16(bytes, 5);
    bytes.put(1);
    zip_write_u32(bytes, seconds);
    return bytes.str();
}

std::uint64_t zip_fixture_modified_ticks(const std::filesystem::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    REQUIRE_TRUE(GetFileAttributesExW(flitzzip::windows_api_path(path).c_str(), GetFileExInfoStandard, &data) != 0);
    const auto& time = data.ftLastWriteTime;
    return static_cast<std::uint64_t>(time.dwHighDateTime) << 32U | time.dwLowDateTime;
}

struct StoredZipEntry {
    std::string name;
    std::string payload;
    std::string extra;
    std::uint16_t flags = 0;
};

struct VirtualZipArchive {
    std::uint64_t archive_size = 0;
    std::uint64_t eocd_offset = 0;
    std::array<unsigned char, 22> eocd{};
};

struct BoundedZipAllocator {
    std::size_t largest_request = 0U;
    std::size_t allocation_limit = 1024U * 1024U;
};

// Purpose: Keep a hostile ZIP regression from allocating substantial memory if the production precheck regresses.
// Inputs: `opaque` is a BoundedZipAllocator and `items` times `size` is the requested allocation.
// Outputs: Returns malloc storage only within the test cap and records every bounded or rejected request.
void* bounded_zip_alloc(void* opaque, std::size_t items, std::size_t size) {
    auto& allocator = *static_cast<BoundedZipAllocator*>(opaque);
    if (size != 0U && items > std::numeric_limits<std::size_t>::max() / size) {
        allocator.largest_request = std::numeric_limits<std::size_t>::max();
        return nullptr;
    }
    const std::size_t bytes = items * size;
    allocator.largest_request = std::max(allocator.largest_request, bytes);
    return bytes <= allocator.allocation_limit ? std::malloc(bytes) : nullptr;
}

// Purpose: Resize miniz test storage while preserving the hostile-regression allocation ceiling.
// Inputs: `opaque` is a BoundedZipAllocator, `address` is realloc-compatible storage, and `items` times `size` is
// requested. Outputs: Returns resized storage only within the test cap and records rejected oversized requests.
void* bounded_zip_realloc(void* opaque, void* address, std::size_t items, std::size_t size) {
    auto& allocator = *static_cast<BoundedZipAllocator*>(opaque);
    if (size != 0U && items > std::numeric_limits<std::size_t>::max() / size) {
        allocator.largest_request = std::numeric_limits<std::size_t>::max();
        return nullptr;
    }
    const std::size_t bytes = items * size;
    allocator.largest_request = std::max(allocator.largest_request, bytes);
    return bytes <= allocator.allocation_limit ? std::realloc(address, bytes) : nullptr;
}

// Purpose: Release storage returned by the bounded ZIP test allocator.
// Inputs: `opaque` is unused and `address` is malloc-compatible storage.
// Outputs: Releases `address` through free.
void bounded_zip_free(void*, void* address) {
    std::free(address);
}

// Purpose: Serve a sparse synthetic ZIP view without allocating or writing its declared central directory.
// Inputs: `opaque` is a VirtualZipArchive; `file_offset`, `buffer`, and `size` describe one miniz read.
// Outputs: Returns `size` after copying overlapping EOCD bytes into an otherwise zero-filled response, or zero OOB.
std::size_t read_virtual_zip(void* opaque, mz_uint64 file_offset, void* buffer, std::size_t size) {
    const auto& archive = *static_cast<const VirtualZipArchive*>(opaque);
    if (file_offset > archive.archive_size || size > archive.archive_size - file_offset) {
        return 0U;
    }
    std::memset(buffer, 0, size);
    const std::uint64_t request_end = file_offset + size;
    const std::uint64_t eocd_end = archive.eocd_offset + archive.eocd.size();
    const std::uint64_t overlap_start = std::max(file_offset, archive.eocd_offset);
    const std::uint64_t overlap_end = std::min(request_end, eocd_end);
    if (overlap_start < overlap_end) {
        std::memcpy(static_cast<unsigned char*>(buffer) + (overlap_start - file_offset),
                    archive.eocd.data() + (overlap_start - archive.eocd_offset), overlap_end - overlap_start);
    }
    return size;
}

// Purpose: Write a little-endian integer into a synthetic ZIP record.
// Inputs: `record` is a fixed byte array, `offset` is in bounds, and `value` is the encoded integer.
// Outputs: Mutates four bytes at `offset`.
void set_zip_u32(std::array<unsigned char, 22>& record, std::size_t offset, std::uint32_t value) {
    for (std::size_t index = 0; index < 4U; ++index) {
        record[offset + index] = static_cast<unsigned char>((value >> (index * 8U)) & 0xFFU);
    }
}

// Purpose: Write a little-endian integer into a synthetic ZIP record.
// Inputs: `record` is a fixed byte array, `offset` is in bounds, and `value` is the encoded integer.
// Outputs: Mutates two bytes at `offset`.
void set_zip_u16(std::array<unsigned char, 22>& record, std::size_t offset, std::uint16_t value) {
    record[offset] = static_cast<unsigned char>(value & 0xFFU);
    record[offset + 1U] = static_cast<unsigned char>((value >> 8U) & 0xFFU);
}

// Purpose: Create a minimal stored ZIP with arbitrary raw entry names for hostile metadata tests.
// Inputs: `archive` is the output ZIP path and `entries` are written verbatim as stored file entries.
// Outputs: Writes a ZIP archive or throws through stream failure in the test body.
void write_stored_zip_with_entries(const std::filesystem::path& archive, const std::vector<StoredZipEntry>& entries,
                                   bool reverse_directory = false) {
    std::ofstream out(archive, std::ios::binary | std::ios::trunc);
    struct CentralEntry {
        StoredZipEntry entry;
        std::uint32_t crc = 0;
        std::uint32_t local_offset = 0;
    };
    std::vector<CentralEntry> central_entries;
    central_entries.reserve(entries.size());
    for (const auto& entry : entries) {
        const auto crc = static_cast<std::uint32_t>(mz_crc32(
            MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(entry.payload.data()), entry.payload.size()));
        const auto name_size = static_cast<std::uint16_t>(entry.name.size());
        const auto payload_size = static_cast<std::uint32_t>(entry.payload.size());
        const auto local_offset = static_cast<std::uint32_t>(out.tellp());

        zip_write_u32(out, 0x04034B50U);
        zip_write_u16(out, 20);
        zip_write_u16(out, entry.flags);
        zip_write_u16(out, 0);
        zip_write_u16(out, 0);
        zip_write_u16(out, 0);
        zip_write_u32(out, crc);
        zip_write_u32(out, payload_size);
        zip_write_u32(out, payload_size);
        zip_write_u16(out, name_size);
        zip_write_u16(out, static_cast<std::uint16_t>(entry.extra.size()));
        out.write(entry.name.data(), static_cast<std::streamsize>(entry.name.size()));
        out.write(entry.extra.data(), static_cast<std::streamsize>(entry.extra.size()));
        out.write(entry.payload.data(), static_cast<std::streamsize>(entry.payload.size()));
        central_entries.push_back(CentralEntry{
            .entry = entry,
            .crc = crc,
            .local_offset = local_offset,
        });
    }

    if (reverse_directory) {
        std::ranges::reverse(central_entries);
    }
    const auto central_offset = static_cast<std::uint32_t>(out.tellp());
    for (const auto& central_entry : central_entries) {
        const auto name_size = static_cast<std::uint16_t>(central_entry.entry.name.size());
        const auto payload_size = static_cast<std::uint32_t>(central_entry.entry.payload.size());
        zip_write_u32(out, 0x02014B50U);
        zip_write_u16(out, 20);
        zip_write_u16(out, 20);
        zip_write_u16(out, central_entry.entry.flags);
        zip_write_u16(out, 0);
        zip_write_u16(out, 0);
        zip_write_u16(out, 0);
        zip_write_u32(out, central_entry.crc);
        zip_write_u32(out, payload_size);
        zip_write_u32(out, payload_size);
        zip_write_u16(out, name_size);
        zip_write_u16(out, static_cast<std::uint16_t>(central_entry.entry.extra.size()));
        zip_write_u16(out, 0);
        zip_write_u16(out, 0);
        zip_write_u16(out, 0);
        zip_write_u32(out, 0);
        zip_write_u32(out, central_entry.local_offset);
        out.write(central_entry.entry.name.data(), static_cast<std::streamsize>(central_entry.entry.name.size()));
        out.write(central_entry.entry.extra.data(), static_cast<std::streamsize>(central_entry.entry.extra.size()));
    }

    const auto central_size = static_cast<std::uint32_t>(static_cast<std::uint64_t>(out.tellp()) - central_offset);
    zip_write_u32(out, 0x06054B50U);
    zip_write_u16(out, 0);
    zip_write_u16(out, 0);
    zip_write_u16(out, static_cast<std::uint16_t>(entries.size()));
    zip_write_u16(out, static_cast<std::uint16_t>(entries.size()));
    zip_write_u32(out, central_size);
    zip_write_u32(out, central_offset);
    zip_write_u16(out, 0);
}

// Purpose: Create a minimal stored ZIP with one arbitrary raw entry name for hostile metadata tests.
// Inputs: `archive` is the output ZIP path, `entry_name` is written verbatim, and `payload` is stored uncompressed.
// Outputs: Writes a one-entry ZIP archive or throws through stream failure in the test body.
void write_stored_zip_with_name(const std::filesystem::path& archive, const std::string& entry_name,
                                const std::string& payload) {
    write_stored_zip_with_entries(archive, {StoredZipEntry{.name = entry_name, .payload = payload}});
}

std::string unicode_path_extra(std::string_view legacy_name, std::string_view unicode_name, unsigned version = 1) {
    std::ostringstream extra;
    zip_write_u16(extra, 0x7075);
    zip_write_u16(extra, static_cast<std::uint16_t>(5U + unicode_name.size()));
    extra.put(static_cast<char>(version));
    const auto crc = mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const mz_uint8*>(legacy_name.data()), legacy_name.size());
    zip_write_u32(extra, static_cast<std::uint32_t>(crc));
    extra << unicode_name;
    return extra.str();
}

// Purpose: Flip one byte in the local-file payload of a handcrafted stored ZIP.
// Inputs: `archive` is a ZIP written by `write_stored_zip_with_name`, and `entry_name` gives the local name length.
// Outputs: Mutates the payload in place so extraction fails CRC validation after writing decoded bytes.
void corrupt_stored_zip_payload(const std::filesystem::path& archive, const std::string& entry_name) {
    constexpr std::streamoff local_header_bytes = 30;
    std::fstream file(archive, std::ios::binary | std::ios::in | std::ios::out);
    char value = 0;
    file.seekg(local_header_bytes + static_cast<std::streamoff>(entry_name.size()), std::ios::beg);
    file.read(&value, 1);
    value ^= 0x7F;
    file.seekp(local_header_bytes + static_cast<std::streamoff>(entry_name.size()), std::ios::beg);
    file.write(&value, 1);
}

// Purpose: Count files left under an extraction destination after a failed ZIP operation.
// Inputs: `root` is the extraction directory that may or may not exist.
// Outputs: Returns the number of regular files visible under `root`.
std::uint64_t count_regular_files(const std::filesystem::path& root) {
    if (!std::filesystem::exists(root)) {
        return 0;
    }
    std::uint64_t count = 0;
    for (const auto& item : std::filesystem::recursive_directory_iterator(root)) {
        if (item.is_regular_file()) {
            ++count;
        }
    }
    return count;
}

// Fixed binary input crosses multiple Miniz I/O windows without a benchmark.
std::string zip_progress_fixture() {
    std::string bytes(256U * 1024U + 19U, '\0');
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = static_cast<char>((index * 37U + (index >> 6U)) & 255U);
    }
    return bytes;
}

std::string read_zip_fixture(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_TRUE(input.good());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// Keep the pinned add_file implementation as an independent assembly/metadata
// oracle. Close before assertions and never unwind across the C calls.
void write_zip_file_reference(const std::filesystem::path& source, const std::filesystem::path& path, int effort) {
    const auto archive_path = path.u8string();
    const auto source_path = source.u8string();
    mz_zip_archive writer{};
    REQUIRE_TRUE(mz_zip_writer_init_file(&writer, reinterpret_cast<const char*>(archive_path.c_str()), 0));
    const bool added = mz_zip_writer_add_file(&writer, "source.bin", reinterpret_cast<const char*>(source_path.c_str()),
                                              nullptr, 0, static_cast<mz_uint>(effort)) != 0;
    const bool finalized = added && mz_zip_writer_finalize_archive(&writer) != 0;
    const bool closed = mz_zip_writer_end(&writer) != 0;
    REQUIRE_TRUE(added && finalized && closed);
}

struct ZipProgressAbort {};

}  // namespace

// Purpose: Exercise miniz's UTF-8 filesystem interface and ZIP EFS metadata at every supported effort.
// Inputs: Unicode source roots, nested names, archive names, and destinations with empty and nonempty entries.
// Outputs: Requires exact file restoration, UTF-8 metadata flags, and successful overwrite on repeated extraction.
TEST_CASE(zip_unicode_paths_roundtrip_all_efforts) {
    const auto root = test_temp_dir("zip-unicode");
    const auto source = root / std::filesystem::path(u8"\u65e5\u672c");
    const auto relative = std::filesystem::path(u8"caf\u00e9") / std::filesystem::path(u8"\U0001f4c1.txt");
    std::filesystem::create_directories((source / relative).parent_path());
    std::filesystem::create_directories(source / std::filesystem::path(u8"\u03a9"));
    const std::string payload(4097U, 'Z');
    {
        std::ofstream input(source / relative, std::ios::binary);
        REQUIRE_TRUE(input.is_open());
        input << payload;
        input.close();
        REQUIRE_TRUE(!input.fail());
    }
    std::ofstream(source / std::filesystem::path(u8"\u00e9.txt"), std::ios::binary);
    for (int effort = 1; effort <= 9; ++effort) {
        const auto archive = root / std::filesystem::path(u8"\u03a9.zip");
        const auto compressed = flitzzip::compress_zip({source}, archive, effort);
        REQUIRE_EQ(compressed.input_bytes, payload.size());
        mz_zip_archive reader{};
        const auto encoded = archive.u8string();
        REQUIRE_TRUE(mz_zip_reader_init_file(&reader, reinterpret_cast<const char*>(encoded.c_str()), 0));
        for (mz_uint index = 0; index < mz_zip_reader_get_num_files(&reader); ++index) {
            mz_zip_archive_file_stat entry{};
            REQUIRE_TRUE(mz_zip_reader_file_stat(&reader, index, &entry));
            REQUIRE_TRUE((entry.m_bit_flag & (1U << 11U)) != 0U);
        }
        REQUIRE_TRUE(mz_zip_reader_end(&reader));
        const auto destination = root / std::to_string(effort) / std::filesystem::path(u8"\u00e9");
        for (const bool overwrite : {false, true}) {
            const auto extracted = flitzzip::extract_zip(archive, destination, overwrite);
            REQUIRE_EQ(extracted.output_bytes, payload.size());
            std::ifstream restored(destination / source.filename() / relative, std::ios::binary);
            REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), std::istreambuf_iterator<char>()),
                       payload);
            REQUIRE_TRUE(
                std::filesystem::is_directory(destination / source.filename() / std::filesystem::path(u8"\u03a9")));
            REQUIRE_EQ(
                std::filesystem::file_size(destination / source.filename() / std::filesystem::path(u8"\u00e9.txt")),
                0U);
        }
    }
    std::filesystem::remove_all(root);
}

// An observer must be able to interrupt within a member, retaining the caller's
// destination and releasing every staging/source handle before it receives control.
TEST_CASE(zip_create_progress_aborts_within_member_before_publication) {
    const auto root = test_temp_dir("zip-create-progress-abort");
    const auto source = root / "source.bin";
    const auto archive = root / "output.zip";
    const auto bytes = zip_progress_fixture();
    std::ofstream(source, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    for (const bool at_end : {false, true}) {
        std::ofstream(archive, std::ios::binary) << "existing destination";
        bool checkpoint = false;
        bool aborted = false;
        try {
            (void)flitzzip::compress_zip({source}, archive, 5, [&](const flitzzip::ProgressSnapshot& snapshot) {
                const bool complete = snapshot.processed_bytes == snapshot.total_bytes;
                if (snapshot.processed_bytes > 0U && complete == at_end) {
                    checkpoint = true;
                    throw ZipProgressAbort{};
                }
            });
        } catch (const ZipProgressAbort&) {
            aborted = true;
        }
        REQUIRE_TRUE(checkpoint && aborted);
        REQUIRE_EQ(read_zip_fixture(archive), "existing destination");
        REQUIRE_EQ(read_zip_fixture(source), bytes);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator()), 2);
    }
    const auto renamed = root / "released.bin";
    std::filesystem::rename(source, renamed);
    std::filesystem::remove_all(root);
}

TEST_CASE(zip_create_streaming_preserves_pinned_file_bytes_all_efforts) {
    const auto root = test_temp_dir("zip-create-stream-parity");
    const auto source = root / "source.bin";
    const auto archive = root / "actual.zip";
    const auto reference = root / "reference.zip";
    for (const auto& bytes : {std::string{}, zip_progress_fixture()}) {
        std::ofstream(source, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        for (int effort = 1; effort <= 9; ++effort) {
            std::uint64_t observed = 0;
            bool partial = false;
            const auto stats =
                flitzzip::compress_zip({source}, archive, effort, [&](const flitzzip::ProgressSnapshot& snapshot) {
                    REQUIRE_EQ(snapshot.total_bytes, bytes.size());
                    REQUIRE_TRUE(snapshot.processed_bytes >= observed && snapshot.processed_bytes <= bytes.size());
                    REQUIRE_TRUE(snapshot.processed_bytes - observed <= 64U * 1024U);
                    observed = snapshot.processed_bytes;
                    partial = partial || (observed > 0U && observed < bytes.size());
                });
            REQUIRE_EQ(stats.input_bytes, bytes.size());
            REQUIRE_EQ(observed, bytes.size());
            REQUIRE_EQ(partial, !bytes.empty());
            write_zip_file_reference(source, reference, effort);
            REQUIRE_EQ(read_zip_fixture(archive), read_zip_fixture(reference));
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify ZIP directory entries keep the source folder modification times.
// Inputs: A directory tree with two distinct, even-second dates and stable file contents.
// Outputs: Requires matching ZIP directory metadata and identical output when staging inside the source tree.
TEST_CASE(zip_creation_preserves_directory_timestamps) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-directory-timestamps")};
    const auto source = root.path / "source";
    const auto nested = source / "empty";
    std::filesystem::create_directories(nested);
    std::ofstream(source / "payload.txt", std::ios::binary) << "payload";
    const auto date = std::chrono::sys_days{std::chrono::year{2001} / std::chrono::January / 1};
    const auto source_time = std::chrono::duration_cast<std::chrono::seconds>(date.time_since_epoch()).count();
    const auto nested_time = source_time + std::chrono::days(1) / std::chrono::seconds(1);
    set_zip_fixture_modified_time(nested, nested_time);
    set_zip_fixture_modified_time(source, source_time);

    const auto archive = root.path / "first.zip";
    const auto repeat = source / "second.zip";
    REQUIRE_EQ(flitzzip::compress_zip({source}, archive, 5).entries, 3U);
    REQUIRE_EQ(flitzzip::compress_zip({source}, repeat, 5).entries, 3U);

    mz_zip_archive reader{};
    const auto archive_path = archive.u8string();
    REQUIRE_TRUE(mz_zip_reader_init_file(&reader, reinterpret_cast<const char*>(archive_path.c_str()), 0));
    mz_zip_archive_file_stat source_info{};
    mz_zip_archive_file_stat nested_info{};
    const bool found_source = mz_zip_reader_file_stat(&reader, 0U, &source_info) != 0;
    const bool found_nested = mz_zip_reader_file_stat(&reader, 1U, &nested_info) != 0;
    const bool closed = mz_zip_reader_end(&reader) != 0;
    REQUIRE_TRUE(found_source && found_nested && closed);
    REQUIRE_EQ(std::string(source_info.m_filename), std::string("source/"));
    REQUIRE_EQ(std::string(nested_info.m_filename), std::string("source/empty/"));
    REQUIRE_TRUE(source_info.m_is_directory && nested_info.m_is_directory);
    REQUIRE_EQ(source_info.m_time, source_time);
    REQUIRE_EQ(nested_info.m_time, nested_time);
    REQUIRE_EQ(read_zip_fixture(archive), read_zip_fixture(repeat));
}

// Purpose: Check ZIP folder dates after direct and staged publication, including a late directory marker.
// Inputs: A ZIP with a nested file, three explicit directories, and fresh or partially occupied destinations.
// Outputs: Verifies exact file bytes and directory dates, including overwrite policy for an existing empty folder.
TEST_CASE(zip_restore_preserves_archive_directory_timestamps) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-restore-directory-timestamps")};
    const auto archive = root.path / "dates.zip";
    constexpr std::string_view payload = "known file bytes";
    const std::array<const char*, 3> names{"tree/leaf/", "tree/empty/", "tree/"};
    const std::array<MZ_TIME_T, names.size()> stamps{978307200, 1136073600, 1262304000};
    mz_zip_archive writer{};
    const auto archive_name = archive.u8string();
    REQUIRE_TRUE(mz_zip_writer_init_file(&writer, reinterpret_cast<const char*>(archive_name.c_str()), 0));
    bool written = mz_zip_writer_add_mem(&writer, "tree/leaf/payload.bin", payload.data(), payload.size(), 5) != 0;
    for (std::size_t index = 0; index < names.size(); ++index) {
        auto modified = stamps[index];
        written &= mz_zip_writer_add_mem_ex_v2(&writer, names[index], nullptr, 0, nullptr, 0, MZ_NO_COMPRESSION, 0, 0,
                                               &modified, nullptr, 0, nullptr, 0) != 0;
    }
    const bool finalized = written && mz_zip_writer_finalize_archive(&writer) != 0;
    const bool closed = mz_zip_writer_end(&writer) != 0;
    REQUIRE_TRUE(finalized && closed);

    const auto reference = root.path / "reference";
    std::filesystem::create_directory(reference);
    std::array<std::filesystem::file_time_type, names.size()> expected{};
    for (std::size_t index = 0; index < names.size(); ++index) {
        set_zip_fixture_modified_time(reference, stamps[index]);
        expected[index] = std::filesystem::last_write_time(reference);
    }
    const auto run = [&](const auto& destination, bool staged, bool overwrite) {
        flitzzip::extract_with_publication_context(
            {.destination = destination, .overwrite = overwrite, .validate_before_publish = staged},
            [&](const flitzzip::ExtractionDestination& target) {
                const auto result = flitzzip::extract_zip_in_context(archive, target);
                REQUIRE_EQ(result.entries, 4U);
            });
        REQUIRE_EQ(read_zip_fixture(destination / "tree" / "leaf" / "payload.bin"), std::string(payload));
        REQUIRE_EQ(std::filesystem::last_write_time(destination / "tree" / "leaf"), expected[0]);
    };
    for (const bool staged : {false, true}) {
        const auto branch = root.path / (staged ? "staged" : "direct");
        const auto fresh = branch / "fresh";
        run(fresh, staged, false);
        REQUIRE_EQ(std::filesystem::last_write_time(fresh / "tree" / "empty"), expected[1]);
        REQUIRE_EQ(std::filesystem::last_write_time(fresh / "tree"), expected[2]);

        const auto merge = branch / "merge";
        const auto existing = merge / "tree" / "empty";
        std::filesystem::create_directories(existing);
        const auto sentinel = merge / "tree" / "keep.txt";
        std::ofstream(sentinel, std::ios::binary) << "unrelated";
        set_zip_fixture_modified_time(existing, 631152000);
        const auto existing_time = std::filesystem::last_write_time(existing);
        run(merge, staged, false);
        REQUIRE_EQ(std::filesystem::last_write_time(existing), existing_time);
        run(merge, staged, true);
        REQUIRE_EQ(std::filesystem::last_write_time(existing), expected[1]);
        REQUIRE_EQ(std::filesystem::last_write_time(merge / "tree"), expected[2]);
        REQUIRE_EQ(read_zip_fixture(sentinel), "unrelated");
    }
}

// Purpose: Check that the selected ZIP modification time survives direct and staged file publication.
// Inputs: Independently written ZIP fields with conflicting UTC times, DOS fallback and post-2038 seconds.
// Outputs: Checks exact FILETIME ticks for files, empty files and explicit directories.
TEST_CASE(zip_restore_selects_precise_utc_modification_times) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-restore-utc-times")};
    const auto archive = root.path / "times.zip";
    constexpr auto ticks_per_second = 10'000'000ULL;
    constexpr auto unix_epoch = 11644473600ULL * ticks_per_second;
    constexpr auto dos_date = std::chrono::sys_days{std::chrono::year{2042} / std::chrono::January / 2};
    auto dos_seconds = std::chrono::duration_cast<std::chrono::seconds>(dos_date.time_since_epoch()).count();
    const auto dos_ticks = unix_epoch + static_cast<std::uint64_t>(dos_seconds) * ticks_per_second;
    const auto extended_2042 = zip_extended_modification_field(static_cast<std::uint32_t>(dos_seconds + 1));
    const auto extended_1969 = zip_extended_modification_field(0xffffffffU);
    const auto ntfs_a = zip_ntfs_modification_field(dos_ticks + 123'457);
    const auto ntfs_b = zip_ntfs_modification_field(dos_ticks + 123'459);
    const auto missing_ntfs = zip_ntfs_modification_field(0);
    struct Fixture {
        const char* name;
        std::string bytes;
        std::string local;
        std::string central;
        std::uint64_t expected;
    };
    const std::array<Fixture, 6> members{{
        {"outer/", {}, ntfs_b, ntfs_a, dos_ticks + 123'457},
        {"outer/inner/", {}, ntfs_b, extended_2042, dos_ticks + 123'459},
        {"outer/inner/large.bin", std::string(8192, 'z'), ntfs_a, extended_2042, dos_ticks + 123'457},
        {"outer/empty.bin", {}, extended_1969, missing_ntfs, unix_epoch - ticks_per_second},
        {"outer/extended.bin", "new", extended_1969, extended_2042, dos_ticks + ticks_per_second},
        {"dos.bin", "legacy", missing_ntfs, missing_ntfs, dos_ticks},
    }};
    mz_zip_archive writer{};
    const auto archive_name = archive.u8string();
    REQUIRE_TRUE(mz_zip_writer_init_file(&writer, reinterpret_cast<const char*>(archive_name.c_str()), 0));
    bool written = true;
    for (const auto& member : members) {
        written &= mz_zip_writer_add_mem_ex_v2(&writer, member.name, member.bytes.data(), member.bytes.size(), nullptr,
                                               0, MZ_NO_COMPRESSION, 0, 0, &dos_seconds, member.local.data(),
                                               static_cast<mz_uint>(member.local.size()), member.central.data(),
                                               static_cast<mz_uint>(member.central.size())) != 0;
    }
    const bool finalized = written && mz_zip_writer_finalize_archive(&writer) != 0;
    const bool closed = mz_zip_writer_end(&writer) != 0;
    REQUIRE_TRUE(finalized && closed);
    for (const bool staged : {false, true}) {
        const auto output = root.path / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context(
            {.destination = output, .validate_before_publish = staged},
            [&](const flitzzip::ExtractionDestination& target) {
                REQUIRE_EQ(flitzzip::extract_zip_in_context(archive, target).entries, members.size());
            });
        for (const auto& member : members) {
            auto name = std::string_view(member.name);
            const bool directory = name.ends_with('/');
            if (directory) {
                name.remove_suffix(1);
            }
            auto path = output / name;
            path.make_preferred();
            REQUIRE_EQ(zip_fixture_modified_ticks(path), member.expected);
            if (directory) {
                REQUIRE_TRUE(std::filesystem::is_directory(path));
            } else {
                REQUIRE_EQ(read_zip_fixture(path), member.bytes);
            }
        }
    }
}

// Purpose: Verify ZIP timestamps stay within the DOS calendar for both files and directories.
// Inputs: Source entries dated before the Unix epoch, before 1980, in 2107, and after 2107.
// Outputs: Requires out-of-range dates to use the nearest endpoint and the in-range date to survive.
TEST_CASE(zip_creation_bounds_source_dates_to_dos_range) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-dos-calendar")};
    const auto source = root.path / "source";
    const auto archive = root.path / "dates.zip";
    const auto utc_fixture_time = [](int year) {
        const auto date = std::chrono::sys_days{std::chrono::year{year} / std::chrono::July / 3};
        return std::chrono::duration_cast<std::chrono::seconds>((date + std::chrono::hours{12}).time_since_epoch())
            .count();
    };
    std::tm first{};
    first.tm_year = 1980 - 1900;
    first.tm_mday = 1;
    first.tm_isdst = -1;
    std::tm last{};
    last.tm_year = 2107 - 1900;
    last.tm_mon = 11;
    last.tm_mday = 31;
    last.tm_hour = 23;
    last.tm_min = 59;
    last.tm_sec = 58;
    last.tm_isdst = -1;
    const auto earliest = std::mktime(&first);
    const auto latest = std::mktime(&last);
    const std::array years{1965, 1975, 2107, 2120};
    const std::array<std::int64_t, years.size()> expected{earliest, earliest, utc_fixture_time(2107), latest};
    for (const auto year : years) {
        const auto folder = source / std::to_string(year);
        std::filesystem::create_directories(folder);
        const auto file = folder / "payload.txt";
        std::ofstream(file, std::ios::binary) << year;
        set_zip_fixture_modified_time(file, utc_fixture_time(year));
        set_zip_fixture_modified_time(folder, utc_fixture_time(year));
    }

    const auto entry_count = 1 + 2 * years.size();
    REQUIRE_EQ(flitzzip::compress_zip({source}, archive, 5).entries, entry_count);
    REQUIRE_EQ(flitzzip::verify_zip(archive).entries, entry_count);
    mz_zip_archive reader{};
    const auto archive_path = archive.u8string();
    REQUIRE_TRUE(mz_zip_reader_init_file(&reader, reinterpret_cast<const char*>(archive_path.c_str()), 0));
    std::array<mz_zip_archive_file_stat, 2 * years.size()> entries{};
    bool found = true;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        found &= mz_zip_reader_file_stat(&reader, static_cast<mz_uint>(index + 1), &entries[index]) != 0;
    }
    const bool closed = mz_zip_reader_end(&reader) != 0;
    REQUIRE_TRUE(found && closed);
    for (std::size_t index = 0; index < years.size(); ++index) {
        const auto base = "source/" + std::to_string(years[index]) + "/";
        const auto& directory = entries[2 * index];
        const auto& file = entries[2 * index + 1];
        REQUIRE_EQ(std::string(directory.m_filename), base);
        REQUIRE_EQ(std::string(file.m_filename), base + "payload.txt");
        REQUIRE_TRUE(directory.m_is_directory && !file.m_is_directory);
        REQUIRE_EQ(directory.m_time, expected[index]);
        REQUIRE_EQ(file.m_time, expected[index]);
    }
}

TEST_CASE(zip_creation_reports_final_completed_entry) {
    require_zip_completion(false);
}

TEST_CASE(zip_extraction_reports_final_completed_entry) {
    require_zip_completion(true);
}

TEST_CASE(zip_creation_completion_preserves_previous_archive_if_interrupted) {
    struct Stop {};
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-final-entry-cancellation")};
    const auto source = root.path / "empty";
    const auto archive = root.path / "output.zip";
    const std::string previous = "previous destination";
    std::filesystem::create_directory(source);
    std::ofstream(archive, std::ios::binary) << previous;
    bool cancelled = false;
    try {
        (void)flitzzip::compress_zip(
            {source}, archive, 5,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.completed_entries == 1) {
                    REQUIRE_EQ(progress.operation, flitzzip::OperationKind::Compress);
                    REQUIRE_EQ(progress.processed_bytes, 0U);
                    throw Stop{};
                }
            },
            true);
    } catch (const Stop&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    {
        std::ifstream input(archive, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), previous);
    }
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root.path), std::filesystem::directory_iterator()), 2);
    const auto replaced = flitzzip::compress_zip({source}, archive, 5, {}, true);
    REQUIRE_EQ(replaced.entries, 1U);
    REQUIRE_EQ(flitzzip::verify_zip(archive).entries, 1U);
}

TEST_CASE(zip_metadata_progress_can_cancel_verification_and_extraction) {
    struct Stop {};
    struct Observer {
        flitzzip::OperationKind expected;
        unsigned validation_calls = 0;
        void operator()(const flitzzip::ProgressSnapshot& progress) {
            REQUIRE_EQ(progress.operation, expected);
            if (progress.note == "Validating" && ++validation_calls == 4) {
                REQUIRE_EQ(progress.processed_bytes, 0U);
                REQUIRE_EQ(progress.completed_entries, 0U);
                throw Stop{};
            }
        }
    };
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-preparation-cancellation")};
    const auto source = root.path / "tree";
    const auto archive = root.path / "input.zip";
    const auto renamed = root.path / "renamed.zip";
    std::filesystem::create_directory(source);
    for (unsigned index = 0; index < 8; ++index) {
        std::ofstream(source / (std::to_string(index) + ".txt")) << "ordinary payload";
    }
    const auto created = flitzzip::compress_zip({source}, archive);
    for (const auto operation : {flitzzip::OperationKind::Verify, flitzzip::OperationKind::Extract}) {
        const auto output = root.path / "restored";
        flitzzip::ProgressCallback observer = Observer{.expected = operation};
        bool cancelled = false;
        try {
            if (operation == flitzzip::OperationKind::Verify) {
                (void)flitzzip::verify_zip(archive, observer);
            } else {
                (void)flitzzip::extract_zip(archive, output, false, observer);
            }
        } catch (const Stop&) {
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(observer.target<Observer>()->validation_calls, 4U);
        REQUIRE_TRUE(!std::filesystem::exists(output));
        std::filesystem::rename(archive, renamed);
        std::filesystem::rename(renamed, archive);
    }
    REQUIRE_EQ(flitzzip::verify_zip(archive).entries, created.entries);
    REQUIRE_EQ(flitzzip::extract_zip(archive, root.path / "restored", false).entries, created.entries);
}

// Cancellation must reach decoded windows before a member replaces an existing
// target, including the final output window. Archive locks must not survive it.
TEST_CASE(zip_extract_progress_aborts_within_member_before_publication) {
    const auto root = test_temp_dir("zip-extract-progress-abort");
    const auto source = root / "source.bin";
    const auto archive = root / "input.zip";
    const auto destination = root / std::filesystem::path(u8"output-\u03a9");
    const auto target = destination / "source.bin";
    const auto bytes = zip_progress_fixture();
    std::ofstream(source, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    std::filesystem::create_directory(destination);
    write_zip_file_reference(source, archive, 5);
    for (const bool at_end : {false, true}) {
        std::ofstream(target, std::ios::binary) << "existing destination";
        const auto original_time = std::filesystem::last_write_time(target);
        bool checkpoint = false;
        bool aborted = false;
        try {
            (void)flitzzip::extract_zip(archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
                const bool complete = snapshot.processed_bytes == snapshot.total_bytes;
                if (snapshot.processed_bytes > 0U && complete == at_end) {
                    checkpoint = true;
                    throw ZipProgressAbort{};
                }
            });
        } catch (const ZipProgressAbort&) {
            aborted = true;
        }
        REQUIRE_TRUE(checkpoint && aborted);
        REQUIRE_EQ(read_zip_fixture(target), "existing destination");
        REQUIRE_EQ(std::filesystem::last_write_time(target), original_time);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator()), 1);
        const auto renamed = root / "released.zip";
        std::filesystem::rename(archive, renamed);
        std::filesystem::rename(renamed, archive);
    }
    std::filesystem::remove_all(root);
}

TEST_CASE(zip_extraction_read_window_cancels_before_member_publication) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("zip-extraction-read-window")};
    const auto& root = cleanup.path;
    const auto archive = root / "input.zip";
    const auto reopened = root / "reopened.zip";
    constexpr std::size_t member_size = 2048;
    std::vector<std::filesystem::path> inputs;
    for (unsigned index = 0; index < 8; ++index) {
        const auto member = root / ("member-" + std::to_string(index) + ".txt");
        std::ofstream(member, std::ios::binary) << std::string(member_size, static_cast<char>('a' + index));
        inputs.push_back(member);
    }
    const auto written = flitzzip::compress_zip(inputs, archive);
    REQUIRE_TRUE(written.output_bytes < 4U * 1024U);
    for (const bool staged : {false, true}) {
        const auto destination = root / (staged ? "staged" : "direct");
        const auto target = destination / "member-3.txt";
        std::filesystem::create_directory(destination);
        std::ofstream(target, std::ios::binary) << "previous bytes";
        const auto original_time = std::filesystem::last_write_time(target);
        const auto count_items = [](const auto& directory) {
            return std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator());
        };
        const auto original_root_count = count_items(root);
        const auto restore = [&](const auto& input, const flitzzip::ProgressCallback& progress) {
            flitzzip::OperationStats stats;
            flitzzip::extract_with_publication(
                {.destination = destination, .overwrite = true, .validate_before_publish = staged},
                [&](const auto& output, bool overwrite) {
                    stats = flitzzip::extract_zip(input, output, overwrite, progress);
                });
            return stats;
        };

        struct Stop {};
        bool cancelled = false;
        try {
            (void)restore(archive, [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.completed_entries == 3 && progress.processed_bytes > 3U * member_size) {
                    REQUIRE_EQ(progress.current_entry, "member-3.txt");
                    throw Stop{};
                }
            });
        } catch (const Stop&) {
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(read_zip_fixture(target), "previous bytes");
        REQUIRE_EQ(std::filesystem::last_write_time(target), original_time);
        REQUIRE_EQ(count_items(root), original_root_count);
        REQUIRE_EQ(count_items(destination), staged ? 1 : 4);

        std::filesystem::rename(archive, reopened);
        REQUIRE_EQ(flitzzip::verify_zip(reopened).entries, inputs.size());
        REQUIRE_EQ(restore(reopened, {}).entries, inputs.size());
        for (const auto& member : inputs) {
            REQUIRE_EQ(read_zip_fixture(destination / member.filename()), read_zip_fixture(member));
        }
        std::filesystem::rename(reopened, archive);
    }
}

TEST_CASE(zip_extract_streaming_preserves_bytes_and_unicode_timestamp) {
    const auto root = test_temp_dir("zip-extract-stream-parity");
    const auto source = root / "source.bin";
    const auto archive = root / "input.zip";
    const auto destination = root / std::filesystem::path(u8"output-\u03a9");
    const auto target = destination / "source.bin";
    for (const auto& bytes : {std::string{}, zip_progress_fixture()}) {
        std::ofstream(source, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        const auto modified = std::chrono::sys_days{std::chrono::year{2000} / std::chrono::January / 1};
        const auto epoch_seconds =
            std::chrono::duration_cast<std::chrono::seconds>(modified.time_since_epoch()).count();
        struct __utimbuf64 times{epoch_seconds, epoch_seconds};
        REQUIRE_EQ(_wutime64(source.c_str(), &times), 0);
        for (const auto effort : {0, 9}) {
            write_zip_file_reference(source, archive, effort);
            mz_zip_archive reader{};
            const auto archive_path = archive.u8string();
            REQUIRE_TRUE(mz_zip_reader_init_file(&reader, reinterpret_cast<const char*>(archive_path.c_str()), 0));
            mz_zip_archive_file_stat metadata{};
            const bool found = mz_zip_reader_file_stat(&reader, 0U, &metadata) != 0;
            const bool closed = mz_zip_reader_end(&reader) != 0;
            REQUIRE_TRUE(found && closed);
            REQUIRE_EQ(metadata.m_time, epoch_seconds);
            std::uint64_t observed = 0;
            bool partial = false;
            const auto stats =
                flitzzip::extract_zip(archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
                    if (snapshot.note == "Validating") {
                        return;
                    }
                    REQUIRE_EQ(snapshot.total_bytes, bytes.size());
                    REQUIRE_TRUE(snapshot.processed_bytes >= observed && snapshot.processed_bytes <= bytes.size());
                    REQUIRE_TRUE(snapshot.processed_bytes - observed <= 64U * 1024U);
                    observed = snapshot.processed_bytes;
                    partial = partial || (observed > 0U && observed < bytes.size());
                });
            REQUIRE_EQ(stats.output_bytes, bytes.size());
            REQUIRE_EQ(observed, bytes.size());
            REQUIRE_EQ(partial, !bytes.empty());
            REQUIRE_EQ(read_zip_fixture(target), bytes);
            struct __stat64 actual{};
            REQUIRE_EQ(_wstat64(target.c_str(), &actual), 0);
            REQUIRE_EQ(actual.st_mtime, metadata.m_time);
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Decode legacy ZIP names using CP437 rather than a machine-dependent ANSI code page.
// Inputs: A handcrafted unmarked ZIP entry whose byte 0x82 represents an accented Latin character in CP437.
// Outputs: Requires the Unicode filename and payload mandated by the ZIP encoding contract.
TEST_CASE(zip_cp437_filename_roundtrip) {
    const auto root = test_temp_dir("zip-cp437");
    const auto archive = root / "legacy.zip";
    write_stored_zip_with_name(archive, "caf\x82.txt", "CP437 payload");
    const auto destination = root / "output";
    (void)flitzzip::extract_zip(archive, destination, false);
    std::ifstream restored(destination / std::filesystem::path(u8"caf\u00e9.txt"), std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), std::istreambuf_iterator<char>()),
               std::string("CP437 payload"));
    restored.close();
    std::filesystem::remove_all(root);
}

// Match the path reported by inspection with the name written during restore for each supported encoding route.
TEST_CASE(zip_unicode_path_extra_field_matches_inventory_and_restore_names) {
    const auto root = test_temp_dir("zip-unicode-path");
    const auto archive = root / "unicode-path.zip";
    const std::string unicode_name = "r\xC3\xA9union-\xE6\x97\xA5\xE6\x9C\xAC.txt";
    const std::string utf8_name = "explicit-\xC2\xB5.txt";
    const std::string unrelated_extra{"\xFE\xCA\x01\x00\x00", 5};
    const std::vector<StoredZipEntry> entries{
        {.name = "report-jp.txt",
         .payload = "unicode",
         .extra = unrelated_extra + unicode_path_extra("report-jp.txt", unicode_name)},
        {.name = "renamed.txt", .payload = "renamed", .extra = unicode_path_extra("older-name.txt", "older.txt")},
        {.name = "caf\x82.txt", .payload = "legacy", .extra = unicode_path_extra("caf\x82.txt", "future.txt", 2)},
        {.name = utf8_name,
         .payload = "utf8",
         .extra = unicode_path_extra(utf8_name, "conflicting.txt"),
         .flags = 1U << 11U},
    };
    write_stored_zip_with_entries(archive, entries);

    const std::array expected{unicode_name, std::string("renamed.txt"), std::string("caf\xC3\xA9.txt"), utf8_name};
    const auto inventory = flitzzip::inspect_zip(archive);
    REQUIRE_EQ(inventory.members.size(), expected.size());
    const auto verified = flitzzip::verify_zip(archive);
    REQUIRE_EQ(verified.entries, expected.size());
    const auto destination = root / "restore";
    (void)flitzzip::extract_zip(archive, destination, false);
    for (std::size_t index = 0; index < expected.size(); ++index) {
        REQUIRE_EQ(inventory.members[index].path, expected[index]);
        const auto name = std::filesystem::path(std::u8string(expected[index].begin(), expected[index].end()));
        std::ifstream restored(destination / name, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), std::istreambuf_iterator<char>()),
                   entries[index].payload);
    }
    REQUIRE_TRUE(!std::filesystem::exists(destination / "report-jp.txt"));
    flitzzip_test::export_compat_fixture(archive, destination);
    std::filesystem::remove_all(root);
}

// Reverse central-directory order exercises backwards reads, and a member header
// straddles the 64 KiB boundary. A subsequent inspection uses sparse local offsets.
TEST_CASE(zip_inspection_and_verification_across_read_windows) {
    const auto root = test_temp_dir("zip-header-read-window");
    const auto dense_archive = root / "dense-reversed.zip";
    const auto sparse_archive = root / "sparse.zip";
    constexpr std::size_t window = 64U * 1024U;
    const std::string first_name = "prefix.bin";
    std::vector<StoredZipEntry> dense{
        {.name = first_name, .payload = std::string(window - 5U - 30U - first_name.size(), 'p')},
    };
    for (unsigned index = 0; index < 2048; ++index) {
        dense.push_back({.name = "entry-" + std::to_string(index) + ".txt", .payload = "payload"});
    }
    write_stored_zip_with_entries(dense_archive, dense, true);

    // Measure both routes in the same process, outside fixture creation and assertions.
    // Win32 reports process read operations and bytes, including ordinary OS and CRT I/O.
    auto read_counters = []() -> std::optional<IO_COUNTERS> {
        IO_COUNTERS counters{};
        if (GetProcessIoCounters(GetCurrentProcess(), &counters)) {
            return counters;
        }
        return std::nullopt;
    };
    const auto validate_miniz = [&](mz_uint flags) {
        mz_zip_archive zip{};
        const auto native_path = std::filesystem::path(flitzzip::windows_api_path(dense_archive)).u8string();
        REQUIRE_TRUE(mz_zip_reader_init_file(&zip, reinterpret_cast<const char*>(native_path.c_str()),
                                             MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY));
        const std::unique_ptr<mz_zip_archive, decltype(&mz_zip_reader_end)> cleanup(&zip, mz_zip_reader_end);
        REQUIRE_EQ(mz_zip_reader_get_num_files(&zip), dense.size());
        for (mz_uint index = 0; index < dense.size(); ++index) {
            REQUIRE_TRUE(mz_zip_validate_file(&zip, index, flags));
        }
    };
    const auto report_io = [&](std::string_view operation, const auto& baseline_begin, const auto& baseline_end,
                               const auto& product_begin, const auto& product_end) {
        std::cout << "zip_" << operation << "_io";
        if (baseline_begin && baseline_end && product_begin && product_end &&
            baseline_end->ReadOperationCount > baseline_begin->ReadOperationCount) {
            std::cout << " entries=" << dense.size()
                      << " baseline_reads=" << baseline_end->ReadOperationCount - baseline_begin->ReadOperationCount
                      << " baseline_bytes=" << baseline_end->ReadTransferCount - baseline_begin->ReadTransferCount
                      << ' ' << operation
                      << "_reads=" << product_end->ReadOperationCount - product_begin->ReadOperationCount << ' '
                      << operation << "_bytes=" << product_end->ReadTransferCount - product_begin->ReadTransferCount
                      << '\n';
        } else {
            std::cout << "=unavailable\n";
        }
    };

    const auto header_baseline_begin = read_counters();
    validate_miniz(MZ_ZIP_FLAG_VALIDATE_HEADERS_ONLY);
    const auto header_baseline_end = read_counters();
    const auto inspection_begin = read_counters();
    const auto inventory = flitzzip::inspect_zip(dense_archive);
    const auto inspection_end = read_counters();
    report_io("inspection", header_baseline_begin, header_baseline_end, inspection_begin, inspection_end);

    // Flags zero make Miniz check local headers, decode the payload, and validate CRC.
    const auto payload_baseline_begin = read_counters();
    validate_miniz(0);
    const auto payload_baseline_end = read_counters();
    const auto verification_begin = read_counters();
    const auto verified = flitzzip::verify_zip(dense_archive);
    const auto verification_end = read_counters();
    report_io("verification", payload_baseline_begin, payload_baseline_end, verification_begin, verification_end);
    REQUIRE_EQ(verified.entries, inventory.members.size());
    REQUIRE_EQ(verified.output_bytes, inventory.declared_output_bytes);

    const auto expect_inventory = [](const flitzzip::ArchiveInventory& result,
                                     const std::vector<StoredZipEntry>& entries) {
        REQUIRE_EQ(result.members.size(), entries.size());
        std::uint64_t total = 0;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            REQUIRE_EQ(result.members[index].path, entries[index].name);
            REQUIRE_EQ(result.members[index].size, entries[index].payload.size());
            total += entries[index].payload.size();
        }
        REQUIRE_EQ(result.declared_output_bytes, total);
    };
    std::ranges::reverse(dense);
    expect_inventory(inventory, dense);

    std::size_t checkpoints = 0;
    bool cancelled = false;
    try {
        // The metadata pass has one checkpoint per member. Interrupt in the later header pass.
        (void)flitzzip::inspect_zip(dense_archive, [&] {
            if (++checkpoints == dense.size() + 8U) {
                throw std::runtime_error("stop ZIP inspection");
            }
        });
    } catch (const std::runtime_error& error) {
        cancelled = std::string_view(error.what()) == "stop ZIP inspection";
    }
    REQUIRE_TRUE(cancelled);
    const auto reopened = root / "reopened.zip";
    std::filesystem::rename(dense_archive, reopened);
    expect_inventory(flitzzip::inspect_zip(reopened), dense);

    bool verification_cancelled = false;
    try {
        // The small fourth member is decoded while neighbouring headers share a window.
        (void)flitzzip::verify_zip(reopened, [&](const flitzzip::ProgressSnapshot& progress) {
            if (progress.completed_entries == 3 && progress.processed_bytes > 3U * dense.front().payload.size()) {
                throw std::runtime_error("stop ZIP verification");
            }
        });
    } catch (const std::runtime_error& error) {
        verification_cancelled = std::string_view(error.what()) == "stop ZIP verification";
    }
    REQUIRE_TRUE(verification_cancelled);
    std::filesystem::rename(reopened, dense_archive);
    const auto verified_again = flitzzip::verify_zip(dense_archive);
    REQUIRE_EQ(verified_again.entries, verified.entries);
    REQUIRE_EQ(verified_again.output_bytes, verified.output_bytes);

    std::vector<StoredZipEntry> sparse;
    for (unsigned index = 0; index < 12; ++index) {
        sparse.push_back({.name = "sparse-" + std::to_string(index) + ".bin", .payload = std::string(window, 's')});
    }
    write_stored_zip_with_entries(sparse_archive, sparse);
    expect_inventory(flitzzip::inspect_zip(sparse_archive), sparse);
    std::filesystem::remove_all(root);
}

// Purpose: Verify standard ZIP compatibility roundtrip for regular files.
// Inputs: A temporary source file compressed through the miniz adapter.
// Outputs: Throws if extraction fails or restored contents differ.
TEST_CASE(zip_compat_roundtrip) {
    const auto root = test_temp_dir("zip-compat");
    const auto input = root / "input";
    std::filesystem::create_directories(input);
    std::ofstream(input / "hello.txt") << "hello zip";
    const auto archive = root / "archive.zip";
    const auto stats = flitzzip::compress_zip({input}, archive);
    REQUIRE_TRUE(stats.output_bytes > 0);
    const auto output = root / "out";
    (void)flitzzip::extract_zip(archive, output, true);
    REQUIRE_TRUE(std::filesystem::exists(output / "input" / "hello.txt"));
    std::filesystem::remove_all(root);
}

// Purpose: Verify `.zipx` files route through the ZIP-compatible reader without being treated as plain `.zip` in
// detection. Inputs: A standard ZIP archive copied to a `.zipx` path. Outputs: Throws if ZIPX detection or extraction
// regresses.
TEST_CASE(zipx_extracts_zip_compatible_records) {
    const auto root = test_temp_dir("zipx-compatible");
    const auto input = root / "input";
    std::filesystem::create_directories(input);
    std::ofstream(input / "hello.txt") << "hello zipx";
    const auto zip_archive = root / "archive.zip";
    const auto zipx_archive = root / "archive.zipx";
    (void)flitzzip::compress_zip({input}, zip_archive);
    std::filesystem::copy_file(zip_archive, zipx_archive);

    REQUIRE_EQ(flitzzip::detect_archive_format(zipx_archive), flitzzip::ArchiveFormat::Zipx);
    const auto output = root / "out";
    (void)flitzzip::extract_zip(zipx_archive, output, false);
    std::ifstream extracted(output / "input" / "hello.txt", std::ios::binary);
    const std::string payload((std::istreambuf_iterator<char>(extracted)), std::istreambuf_iterator<char>());
    REQUIRE_EQ(payload, std::string("hello zipx"));
    extracted.close();
    flitzzip_test::export_compat_fixture(zipx_archive, output);
    std::filesystem::remove_all(root);
}

// Purpose: Verify malicious ZIP traversal entries are rejected before writing.
// Inputs: A handcrafted ZIP containing `../escape.txt`.
// Outputs: Throws if extraction does not reject the unsafe entry.
TEST_CASE(zip_extract_rejects_traversal_entry) {
    const auto root = test_temp_dir("zip-traversal");
    const auto archive = root / "bad.zip";
    mz_zip_archive zip{};
    REQUIRE_TRUE(mz_zip_writer_init_file(&zip, archive.string().c_str(), 0) != 0);
    const char payload[] = "owned";
    REQUIRE_TRUE(mz_zip_writer_add_mem(&zip, "../escape.txt", payload, sizeof(payload) - 1, MZ_BEST_SPEED) != 0);
    REQUIRE_TRUE(mz_zip_writer_finalize_archive(&zip) != 0);
    mz_zip_writer_end(&zip);

    bool rejected = false;
    try {
        (void)flitzzip::extract_zip(archive, root / "out", true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
    std::filesystem::remove_all(root);
}

// Purpose: Verify malicious ZIP entries using absolute, drive-rooted, reserved, and invalid Windows paths are rejected.
// Inputs: Handcrafted ZIP archives with one unsafe entry name each.
// Outputs: Throws if extraction accepts any unsafe ZIP entry name.
TEST_CASE(zip_extract_rejects_windows_unsafe_entries) {
    const std::vector<std::string> names = {
        "/absolute.txt", "\\absolute.txt", "C:drive.txt", "dir/CON.txt",
        "dir/file.",     "dir/file ",      "dir/a?b.txt", std::string("dir/control") + static_cast<char>(0x1F) + ".txt",
    };
    for (const auto& name : names) {
        const auto root = test_temp_dir("zip-unsafe-entry");
        const auto archive = root / "bad.zip";
        write_stored_zip_with_name(archive, name, "owned");

        bool rejected = false;
        try {
            (void)flitzzip::extract_zip(archive, root / "out", true);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        std::filesystem::remove_all(root);
    }
}

// Purpose: Verify ZIP extraction rejects duplicate normalized entry paths before filesystem output.
// Inputs: A handcrafted ZIP containing `dir/file.txt` and equivalent `dir//file.txt` entries.
// Outputs: Throws if ZIP extraction accepts ambiguous duplicate metadata.
TEST_CASE(zip_extract_rejects_duplicate_normalized_entry_paths) {
    const auto root = test_temp_dir("zip-duplicate-paths");
    const auto archive = root / "duplicate.zip";
    write_stored_zip_with_entries(archive, {
                                               StoredZipEntry{.name = "dir/file.txt", .payload = "first"},
                                               StoredZipEntry{.name = "dir//file.txt", .payload = "second"},
                                           });

    bool rejected = false;
    try {
        (void)flitzzip::extract_zip(archive, root / "out", true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ZIP extraction rejects a file entry that conflicts with a child entry path.
// Inputs: A handcrafted ZIP containing file `dir` and child file `dir/child.txt`.
// Outputs: Throws before extraction creates either output file.
TEST_CASE(zip_extract_rejects_file_entry_with_child_entry) {
    const auto root = test_temp_dir("zip-file-child-conflict");
    const auto archive = root / "conflict.zip";
    write_stored_zip_with_entries(archive, {
                                               StoredZipEntry{.name = "dir", .payload = "parent"},
                                               StoredZipEntry{.name = "dir/child.txt", .payload = "child"},
                                           });

    bool rejected = false;
    try {
        (void)flitzzip::extract_zip(archive, root / "out", true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
    std::filesystem::remove_all(root);
}

// Purpose: Verify ZIP extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A ZIP archive and a preexisting output file with the same normalized name.
// Outputs: Throws if extraction overwrites the file while overwrite is false.
TEST_CASE(zip_extract_rejects_overwrite_by_default) {
    const auto root = test_temp_dir("zip-overwrite");
    const auto input = root / "input";
    std::filesystem::create_directories(input);
    std::ofstream(input / "hello.txt") << "from zip";
    const auto archive = root / "archive.zip";
    (void)flitzzip::compress_zip({input / "hello.txt"}, archive);
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    std::ofstream(output / "hello.txt") << "existing";

    bool rejected = false;
    try {
        (void)flitzzip::extract_zip(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    std::filesystem::remove_all(root);
}

// Purpose: Apply the materialization alias policy to the selected ZIP range, not the entire logical inventory.
// Inputs: Independent stored ZIP entries with a leading-space alias pair and distinct payloads.
// Outputs: Full restore refuses without output; either exact member restores its own unchanged filename and bytes.
TEST_CASE(zip_materialization_aliases_respect_exact_member_selection) {
    flitzzip_test::ScopedTestDirectory root{test_temp_dir("zip-materialization-aliases")};
    const auto archive = root.path / "input.zip";
    const auto archive_name = archive.u8string();
    mz_zip_archive writer{};
    REQUIRE_TRUE(mz_zip_writer_init_file(&writer, reinterpret_cast<const char*>(archive_name.c_str()), 0));
    const auto first = mz_zip_writer_add_mem(&writer, "plain.txt", "a", 1, MZ_NO_COMPRESSION);
    const auto second = mz_zip_writer_add_mem(&writer, " plain.txt", "b", 1, MZ_NO_COMPRESSION);
    const auto finalized = first && second && mz_zip_writer_finalize_archive(&writer);
    const auto closed = mz_zip_writer_end(&writer);
    REQUIRE_TRUE(finalized && closed);
    const auto inventory = flitzzip::inspect_zip(archive);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.members[0].path, "plain.txt");
    REQUIRE_EQ(inventory.members[1].path, " plain.txt");
    REQUIRE_EQ(flitzzip::verify_zip(archive).entries, 2U);
    const auto full = root.path / "full";
    std::filesystem::create_directories(full);
    const auto sentinel = full / "existing.txt";
    std::ofstream(sentinel) << "retain";
    bool alias = false;
    try {
        (void)flitzzip::extract_zip(archive, full, false);
    } catch (const flitzzip::SecurityError& error) {
        alias = std::string_view(error.what()).find("ambiguous Windows leading-space aliases") !=
                std::string_view::npos;
    }
    REQUIRE_TRUE(alias);
    REQUIRE_EQ(read_zip_fixture(sentinel), "retain");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(full), std::filesystem::directory_iterator{}), 1);
    for (const auto& [name, bytes] :
         std::array<std::pair<std::string_view, std::string_view>, 2>{{{"plain.txt", "a"}, {" plain.txt", "b"}}}) {
        const auto output = root.path / (name.front() == ' ' ? "leading" : "ordinary");
        REQUIRE_EQ(flitzzip::extract_zip_member_in_context(archive, {.directory = output}, name).entries, 1U);
        const auto entry = std::filesystem::directory_iterator(output)->path();
        REQUIRE_EQ(entry.filename().string(), name);
        REQUIRE_EQ(read_zip_fixture(entry), bytes);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output),
                                 std::filesystem::directory_iterator{}), 1);
    }
}


// Purpose: Recover one healthy ZIPX entry even when an unrelated stored file fails its CRC.
// Inputs: An independent stored archive with a UTF-8 path and explicit modification time.
// Outputs: Requires one matching file and timestamp. Whole verification must still detect the unrelated failure.
TEST_CASE(zip_extract_member_checks_only_the_selected_payload) {
    const auto root = test_temp_dir("zip-member");
    const auto archive = root / "archive.zipx";
    const std::string unrelated = "unrelated.bin";
    const std::string member = "nested/caf\xC3\xA9.bin";
    const std::string payload = "selected payload";
    constexpr std::uint64_t modified_ticks = 133536180001234560ULL;
    write_stored_zip_with_entries(
        archive,
        {{.name = unrelated, .payload = "irrelevant data"},
         {.name = member, .payload = payload, .extra = zip_ntfs_modification_field(modified_ticks), .flags = 0x0800}});
    corrupt_stored_zip_payload(archive, unrelated);
    const auto output = root / "out";
    const auto stats = flitzzip::extract_zip_member_in_context(archive, {.directory = output}, member);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(stats.output_bytes, payload.size());
    REQUIRE_EQ(stats.input_bytes, std::filesystem::file_size(archive));
    REQUIRE_EQ(count_regular_files(output), 1U);
    const auto target = output / "nested" / std::filesystem::path(u8"caf\u00e9.bin");
    REQUIRE_EQ(zip_fixture_modified_ticks(target), modified_ticks);
    {
        std::ifstream file(target, std::ios::binary);
        REQUIRE_TRUE(file.is_open());
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(file), {}), payload);
    }

    bool rejected = false;
    try {
        (void)flitzzip::verify_zip(archive);
    } catch (const flitzzip::ArchiveError& error) {
        rejected = std::string_view(error.what()).find(unrelated) != std::string_view::npos;
    }
    REQUIRE_TRUE(rejected);
    std::filesystem::remove_all(root);
}

// Purpose: Verify failed ZIP extraction removes temporary data before publishing a final file.
// Inputs: A stored ZIP with a corrupted payload byte that fails miniz CRC validation.
// Outputs: Throws if extraction succeeds, leaves a partial file, or replaces an existing target.
TEST_CASE(zip_extract_removes_partial_file_after_crc_failure) {
    const auto root = test_temp_dir("zip-crc-cleanup");
    const auto archive = root / "corrupt.zip";
    const std::string entry_name = "file.bin";
    std::string payload(64 * 1024, '\0');
    std::uint32_t state = 0x87654321U;
    for (auto& byte : payload) {
        state = (state * 1664525U) + 1013904223U;
        byte = static_cast<char>((state >> 24U) & 0xFFU);
    }
    write_stored_zip_with_name(archive, entry_name, payload);
    corrupt_stored_zip_payload(archive, entry_name);

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_zip(archive, output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(output / entry_name));
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));

    const auto overwrite_output = root / "overwrite-out";
    std::filesystem::create_directories(overwrite_output);
    const std::string preserved_text = "existing zip output should survive failed extraction";
    {
        std::ofstream preserved(overwrite_output / entry_name, std::ios::binary);
        preserved << preserved_text;
    }
    rejected = false;
    try {
        (void)flitzzip::extract_zip(archive, overwrite_output, true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(overwrite_output), static_cast<std::uint64_t>(1));
    REQUIRE_EQ(std::filesystem::file_size(overwrite_output / entry_name),
               static_cast<std::uintmax_t>(preserved_text.size()));
    std::ifstream preserved(overwrite_output / entry_name, std::ios::binary);
    std::string actual(preserved_text.size(), '\0');
    preserved.read(actual.data(), static_cast<std::streamsize>(actual.size()));
    preserved.close();
    REQUIRE_EQ(actual, preserved_text);
    std::filesystem::remove_all(root);
}

// Purpose: Verify malformed PNG dimensions fail before arithmetic or image access.
// Inputs: Small backing storage and invalid dimensions, channel counts, or null pointers.
// Outputs: Throws if an invalid request allocates output or leaves a nonzero output size.
TEST_CASE(miniz_png_rejects_invalid_dimensions_before_reading_pixels) {
    const std::array<unsigned char, 4> pixel{0, 1, 2, 255};
    const std::array<std::array<int, 3>, 9> invalid{{
        {0, 1, 4},
        {-1, 1, 4},
        {1, 0, 4},
        {1, 1, 0},
        {1, 1, 5},
        {65536, 1, 4},
        {1, 65536, 4},
        {65535, 65535, 4},
        {std::numeric_limits<int>::max(), 1, 4},
    }};
    for (const auto& dimensions : invalid) {
        std::size_t size = 123;
        void* output = tdefl_write_image_to_png_file_in_memory_ex(pixel.data(), dimensions[0], dimensions[1],
                                                                  dimensions[2], &size, 6, MZ_FALSE);
        mz_free(output);
        REQUIRE_TRUE(output == nullptr);
        REQUIRE_EQ(size, static_cast<std::size_t>(0));
    }
    std::size_t size = 123;
    REQUIRE_TRUE(tdefl_write_image_to_png_file_in_memory_ex(nullptr, 1, 1, 4, &size, 6, MZ_FALSE) == nullptr);
    REQUIRE_EQ(size, static_cast<std::size_t>(0));
    REQUIRE_TRUE(tdefl_write_image_to_png_file_in_memory_ex(pixel.data(), 1, 1, 4, nullptr, 6, MZ_FALSE) == nullptr);
    void* output = tdefl_write_image_to_png_file_in_memory_ex(pixel.data(), 1, 1, 4, &size, 6, MZ_FALSE);
    const bool encoded = output != nullptr && size > 8;
    mz_free(output);
    REQUIRE_TRUE(encoded);
}

// Purpose: Verify miniz rejects oversized central-directory metadata before attempting the declared allocation.
// Inputs: A sparse callback-backed ZIP declaring one entry and a central directory one byte over product policy.
// Outputs: Throws if reader initialization succeeds or reports any error other than the metadata-size limit.
TEST_CASE(zip_reader_rejects_central_directory_over_metadata_budget_before_allocation) {
    VirtualZipArchive archive;
    const auto central_size = static_cast<std::uint32_t>(flitzzip::kMaxArchiveIndexBytes + 1U);
    archive.eocd_offset = central_size;
    archive.archive_size = archive.eocd_offset + archive.eocd.size();
    set_zip_u32(archive.eocd, 0U, 0x06054B50U);
    set_zip_u16(archive.eocd, 8U, 1U);
    set_zip_u16(archive.eocd, 10U, 1U);
    set_zip_u32(archive.eocd, 12U, central_size);
    set_zip_u32(archive.eocd, 16U, 0U);

    mz_zip_archive zip{};
    BoundedZipAllocator allocator;
    zip.m_pRead = read_virtual_zip;
    zip.m_pIO_opaque = &archive;
    zip.m_pAlloc = bounded_zip_alloc;
    zip.m_pRealloc = bounded_zip_realloc;
    zip.m_pFree = bounded_zip_free;
    zip.m_pAlloc_opaque = &allocator;

    REQUIRE_TRUE(mz_zip_reader_init(&zip, archive.archive_size, 0U) == 0);
    REQUIRE_EQ(zip.m_last_error, MZ_ZIP_UNSUPPORTED_CDIR_SIZE);
    REQUIRE_TRUE(allocator.largest_request <= allocator.allocation_limit);
}

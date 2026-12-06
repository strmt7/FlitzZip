#pragma once

#include "core/archive_index.hpp"
#include "core/archive_index_codec.hpp"
#include "core/archive.hpp"
#include "test_util.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <sstream>
#include <system_error>
#include <utility>

namespace flitzzip_test {

inline constexpr std::uint32_t kTestFooterMagic = 0x465A5553;  // SUZF

// A preparation checkpoint may report the operation before an entry or payload is admitted.
// The phase label and zero byte/entry counters distinguish it from actual decoding progress.
inline void require_native_validation_progress(const flitzzip::ProgressSnapshot& snapshot,
                                               flitzzip::OperationKind operation) {
    REQUIRE_EQ(snapshot.operation, operation);
    REQUIRE_EQ(snapshot.note, "Validating");
    REQUIRE_TRUE(snapshot.current_entry.empty());
    REQUIRE_EQ(snapshot.processed_bytes, 0U);
    REQUIRE_EQ(snapshot.total_bytes, 0U);
    REQUIRE_EQ(snapshot.completed_entries, 0U);
    REQUIRE_EQ(snapshot.total_entries, 0U);
}

// Own only a directory acquired from test_temp_dir, including assertion paths.
// Normal completion must remove it explicitly so cleanup errors fail the test;
// unwinding preserves the original failure and reports any cleanup error.
struct ScopedTestDirectory {
    std::filesystem::path path;

    explicit ScopedTestDirectory(std::filesystem::path owned) noexcept : path(std::move(owned)) {}
    ScopedTestDirectory(const ScopedTestDirectory&) = delete;
    ScopedTestDirectory& operator=(const ScopedTestDirectory&) = delete;

    ~ScopedTestDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
        if (error) {
            std::cerr << "Native fixture directory cleanup failed: " << error.value() << '\n';
        }
    }
};

// Purpose: Overwrite a little-endian 64-bit field at a fixed archive byte offset.
// Inputs: `path` identifies the archive, `offset` is the zero-based byte offset, and `value` is the replacement value.
// Outputs: Mutates the archive in place or throws through the stream state checks in the test body.
inline void write_u64_at(const std::filesystem::path& path, std::streamoff offset, std::uint64_t value) {
    std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
    file.seekp(offset, std::ios::beg);
    for (int i = 0; i < 8; ++i) {
        const char byte = static_cast<char>((value >> (i * 8)) & 0xFF);
        file.write(&byte, 1);
    }
}

// Purpose: Write the native archive footer for handcrafted validation tests.
// Inputs: `file` is positioned after the serialized index; offsets and `version` describe the archive.
// Outputs: Appends a footer matching the production FLZIP footer layout.
inline void write_test_footer(std::ostream& file, std::uint64_t index_offset, std::uint64_t index_size,
                              std::uint32_t version = flitzzip::kFlitzZipVersion) {
    flitzzip::write_u32(file, kTestFooterMagic);
    flitzzip::write_u32(file, version);
    flitzzip::write_u64(file, index_offset);
    flitzzip::write_u64(file, index_size);
}

// Purpose: Read a test archive index through the public index serializer contract.
// Inputs: `path` identifies a native `.flzip` archive produced or handcrafted by a test.
// Outputs: Returns parsed index metadata so tests can assert block-kind contracts.
inline flitzzip::ArchiveIndex read_test_archive_index(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE_TRUE(file.is_open());
    file.seekg(0, std::ios::end);
    const auto end = file.tellg();
    REQUIRE_TRUE(end != std::streampos(-1));
    const auto size = static_cast<std::uint64_t>(end);
    REQUIRE_TRUE(size >= 24U);
    file.seekg(static_cast<std::streamoff>(size - 24U), std::ios::beg);
    REQUIRE_EQ(flitzzip::read_u32(file), kTestFooterMagic);
    const auto version = flitzzip::read_u32(file);
    REQUIRE_TRUE(version >= flitzzip::kFlitzZipMinReadableVersion && version <= flitzzip::kFlitzZipMaxReadableVersion);
    const auto index_offset = flitzzip::read_u64(file);
    const auto index_size = flitzzip::read_u64(file);
    REQUIRE_TRUE(index_offset <= size);
    REQUIRE_TRUE(index_size <= size - index_offset);
    file.seekg(static_cast<std::streamoff>(index_offset), std::ios::beg);
    std::string index_bytes(static_cast<std::size_t>(index_size), '\0');
    file.read(index_bytes.data(), static_cast<std::streamsize>(index_bytes.size()));
    REQUIRE_EQ(static_cast<std::uint64_t>(file.gcount()), index_size);
    std::istringstream index_stream(index_bytes, std::ios::binary);
    auto index = version == flitzzip::kFlitzZipCompactIndexVersion
                     ? flitzzip::read_compact_archive_index(index_stream, index_size, {})
                     : flitzzip::read_archive_index(index_stream);
    REQUIRE_EQ(index.version, version);
    return index;
}

// Purpose: Detect whether any archive entry contains one block kind.
// Inputs: `index` is parsed `.flzip` metadata and `kind` is the block kind to find.
// Outputs: Returns true when any file entry contains at least one matching block.
inline bool archive_contains_block_kind(const flitzzip::ArchiveIndex& index, flitzzip::BlockKind kind) {
    return std::ranges::any_of(index.entries, [kind](const flitzzip::ArchiveEntry& entry) {
        return std::ranges::any_of(entry.blocks,
                                   [kind](const flitzzip::BlockDescriptor& block) { return block.kind == kind; });
    });
}

// Purpose: Count files left under an extraction destination after a failed operation.
// Inputs: `root` is the extraction directory that may or may not exist.
// Outputs: Returns the number of regular files visible under `root`.
inline std::uint64_t count_regular_files(const std::filesystem::path& root) {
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

// Purpose: Compare two regular files byte-for-byte for roundtrip tests.
// Inputs: `lhs` and `rhs` are readable file paths, possibly composed from archive separators.
// Outputs: Returns true when size and full byte content match.
inline bool files_are_equal(const std::filesystem::path& lhs, const std::filesystem::path& rhs) {
    const auto left_path = std::filesystem::path(flitzzip::windows_api_path(lhs));
    const auto right_path = std::filesystem::path(flitzzip::windows_api_path(rhs));
    if (std::filesystem::file_size(left_path) != std::filesystem::file_size(right_path)) {
        return false;
    }
    std::ifstream left(left_path, std::ios::binary);
    std::ifstream right(right_path, std::ios::binary);
    std::array<char, 8192> left_buffer{};
    std::array<char, 8192> right_buffer{};
    while (left && right) {
        left.read(left_buffer.data(), static_cast<std::streamsize>(left_buffer.size()));
        right.read(right_buffer.data(), static_cast<std::streamsize>(right_buffer.size()));
        if (left.gcount() != right.gcount()) {
            return false;
        }
        if (!std::equal(left_buffer.begin(), left_buffer.begin() + left.gcount(), right_buffer.begin())) {
            return false;
        }
    }
    return left.eof() && right.eof();
}

// Purpose: Flip one byte in an archive file for corruption-detection tests.
// Inputs: `path` identifies the archive, `offset` is a validated byte position, and `mask` selects bits to flip.
// Outputs: Mutates one archive byte in place.
inline void xor_archive_byte(const std::filesystem::path& path, std::uint64_t offset, unsigned char mask) {
    std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
    REQUIRE_TRUE(file.is_open());
    file.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    char byte = 0;
    file.read(&byte, 1);
    REQUIRE_EQ(file.gcount(), std::streamsize{1});
    byte = static_cast<char>(static_cast<unsigned char>(byte) ^ mask);
    file.seekp(static_cast<std::streamoff>(offset), std::ios::beg);
    file.write(&byte, 1);
    REQUIRE_TRUE(file.good());
}

}  // namespace flitzzip_test

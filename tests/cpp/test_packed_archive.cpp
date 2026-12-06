#include "core/archive.hpp"
#include "core/archive_encode_batch.hpp"
#include "core/archive_index.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace flitzzip;
using namespace flitzzip_test;

// Purpose: Write one exact owned test member without changing its binary bytes.
// Inputs: Test-local path and original byte string. Outputs: Completed file or test failure.
void write_member(const std::filesystem::path& path, const std::string& bytes) {
    std::ofstream file(path, std::ios::binary);
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    REQUIRE_TRUE(file.good());
}

// Purpose: Construct related, individually nontrivial source data for exact grouping.
// Inputs: None. Outputs: Stable original text whose long common content spans file boundaries.
std::string related_source() {
    std::string text;
    std::uint32_t state = 1729U;
    for (unsigned i = 0U; i < 1200U; ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        text += "const record_" + std::to_string(i) + " = " + std::to_string(state) + ";\n";
    }
    return text;
}

// Purpose: Generate deterministic arbitrary bytes for ordinary mixed/fallback members.
// Inputs: Exact extent and evolving seed. Outputs: Original byte string, independent of any codec.
std::string opaque_source(std::size_t extent, std::uint32_t& state) {
    std::string bytes(extent, '\0');
    for (auto& byte : bytes) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<char>(state & 255U);
    }
    return bytes;
}

// Purpose: Exercise the independently specified version-16 entry flag and shared group geometry.
// Inputs: Literal index records with directory/empty rows between two slices.
// Outputs: Exact roundtrip metadata, and no version-15 serialization of a packed entry.
TEST_CASE(flzip_cpu_packed_index_contract) {
    const BlockDescriptor block{BlockKind::CpuZstd, 0U, 16U, 0U, 5U};
    ArchiveIndex index;
    index.version = kFlitzZipPackedVersion;
    index.entries = {
        {.path = "a",
         .uncompressed_size = 7U,
         .payload_size = 5U,
         .crc32 = 11U,
         .blocks = {block},
         .packed = PackedMember{0U, 1234U}},
        {.path = "nested", .directory = true, .payload_offset = 5U},
        {.path = "nested/empty", .payload_offset = 5U},
        {.path = "nested/b",
         .uncompressed_size = 9U,
         .payload_size = 5U,
         .crc32 = 22U,
         .blocks = {block},
         .packed = PackedMember{7U, 1234U}},
    };
    std::ostringstream output(std::ios::binary);
    write_archive_index(output, index);
    const auto wire = output.str();
    REQUIRE_EQ(static_cast<unsigned char>(wire[15]), 2U);
    REQUIRE_EQ(wire.size(), 209U);  // One 18-byte descriptor and two explicit slice offsets, not a repeated block.
    std::istringstream input(wire, std::ios::binary);
    const auto restored = read_archive_index(input);
    REQUIRE_EQ(restored.version, kFlitzZipPackedVersion);
    REQUIRE_EQ(restored.entries.size(), 4U);
    REQUIRE_EQ(restored.entries[0].packed, index.entries[0].packed);
    REQUIRE_EQ(restored.entries[3].packed, index.entries[3].packed);
    REQUIRE_TRUE(!restored.entries[1].packed && !restored.entries[2].packed);
    REQUIRE_EQ(packed_group_identity(restored.entries[0]), packed_group_identity(restored.entries[3]));
    index.version = kFlitzZipPackedVersion - 1U;
    std::ostringstream old_output(std::ios::binary);
    bool rejected = false;
    try {
        write_archive_index(old_output, index);
    } catch (const ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected && old_output.str().empty());
}

// Purpose: Prove bounded manifest planning for directories, empty, large and many small members.
// Inputs: Synthetic manifest geometry; no file I/O. Outputs: Exact admitted prefix or ordinary fallback.
TEST_CASE(flzip_cpu_packed_group_planning) {
    CompressOptions options;
    options.pack_small_files = true;
    options.block_size = 65536U;
    options.chunk_size = 65536U;
    std::vector<ManifestEntry> entries{
        {.archive_path = "root", .directory = true},
        {.archive_path = "root/a", .size = 32000U},
        {.archive_path = "root/empty"},
        {.archive_path = "root/b", .size = 32000U},
        {.archive_path = "root/large", .size = 200000U},
    };
    REQUIRE_EQ(archive_packed_group_count(entries, options), 4U);
    REQUIRE_EQ(archive_packed_group_count(std::span(entries).subspan(4U), options), 0U);
    entries.assign(kMaxPackedGroupFiles + 1U, ManifestEntry{.size = 256U});
    REQUIRE_EQ(archive_packed_group_count(entries, options), kMaxPackedGroupFiles);
    options.pack_small_files = false;
    REQUIRE_EQ(archive_packed_group_count(entries, options), 0U);
}

// Purpose: Prove actual bounded shared payloads and exact complete/selected recovery.
// Inputs: Related original file tree with index-only entries and a second admitted worker setting.
// Outputs: Smaller versioned native bytes, exact files and deterministic packed archive identity.
TEST_CASE(flzip_cpu_packed_native_roundtrip) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-packed")};
    const auto source = cleanup.path / "source";
    std::filesystem::create_directories(source / "nested");
    const auto text = related_source();
    write_member(source / "a.txt", "first\n" + text);
    write_member(source / "nested" / "b.txt", text + "second\n");
    write_member(source / "nested" / "empty.txt", "");
    write_member(source / "z.txt", text + "third\n");
    std::uint32_t state = 0x88374bdaU;
    write_member(source / "zz-large.bin", opaque_source(270U * 1024U, state));
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .chunk_size = 256U * 1024U,
                            .block_size = 256U * 1024U,
                            .worker_count = 1U,
                            .max_inflight_chunks = 1U,
                            .compression_level = 9,
                            .compression_mode = NativeCompressionMode::CpuDensity,
                            .verify_after_write = true};
    const auto ordinary = cleanup.path / "ordinary.flzip";
    const auto packed = cleanup.path / "packed.flzip";
    (void)compress_flzip({source}, ordinary, options);
    options.pack_small_files = true;
    (void)compress_flzip({source}, packed, options);
    REQUIRE_TRUE(std::filesystem::file_size(packed) < std::filesystem::file_size(ordinary));
    const auto index = read_test_archive_index(packed);
    REQUIRE_EQ(index.version, kFlitzZipPackedVersion);
    REQUIRE_EQ(std::ranges::count_if(index.entries, [](const ArchiveEntry& entry) { return entry.packed.has_value(); }),
               3);
    const ExtractOptions extraction{.gpu_required = false,
                                    .force_cpu = true,
                                    .chunk_size = 65536U,
                                    .block_size = 65536U,
                                    .worker_count = 1U,
                                    .max_inflight_chunks = 1U};
    REQUIRE_EQ(verify_flzip(packed, extraction).entries, index.entries.size());
    const auto full = cleanup.path / "full";
    const auto selected = cleanup.path / "selected";
    (void)extract_flzip(packed, full, extraction);
    (void)extract_flzip_member(packed, selected, "source/nested/b.txt", extraction);
    for (const auto* name : {"a.txt", "nested/b.txt", "nested/empty.txt", "z.txt", "zz-large.bin"}) {
        REQUIRE_TRUE(files_are_equal(source / name, full / "source" / name));
    }
    REQUIRE_TRUE(files_are_equal(source / "nested/b.txt", selected / "source/nested/b.txt"));
    REQUIRE_TRUE(!std::filesystem::exists(selected / "source/a.txt"));
    options.worker_count = 2U;
    const auto second = cleanup.path / "second.flzip";
    (void)compress_flzip({source}, second, options);
    REQUIRE_TRUE(files_are_equal(packed, second));
}

// Purpose: Retain ordinary density bytes and version for opaque and one-member workloads.
// Inputs: Fixed arbitrary-byte files and one explicit packed create option.
// Outputs: Exact previous archives, not merely equal compressed lengths.
TEST_CASE(flzip_cpu_packed_preserves_independent_fallback) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-packed-fallback")};
    const auto source = cleanup.path / "source";
    std::filesystem::create_directories(source);
    std::uint32_t state = 0x6ae173b9U;
    for (unsigned file = 0U; file < 3U; ++file) {
        write_member(source / (std::to_string(file) + ".bin"), opaque_source(16384U, state));
    }
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .chunk_size = 65536U,
                            .block_size = 65536U,
                            .worker_count = 1U,
                            .compression_level = 5,
                            .compression_mode = NativeCompressionMode::CpuDensity,
                            .verify_after_write = true};
    for (const auto& input : {source, source / "0.bin"}) {
        const auto base = cleanup.path / "base.flzip";
        const auto packed = cleanup.path / "packed.flzip";
        options.pack_small_files = false;
        (void)compress_flzip({input}, base, options);
        options.pack_small_files = true;
        (void)compress_flzip({input}, packed, options);
        REQUIRE_TRUE(files_are_equal(base, packed));
        REQUIRE_TRUE(read_test_archive_index(packed).version < kFlitzZipPackedVersion);
    }
}

// Purpose: Preserve the prior output through cancellation after packed source capture.
// Inputs: Two related locked files, occupied private target and live cancelling observer.
// Outputs: Prior bytes survive; an ordinary retry completes an exact packed archive.
TEST_CASE(flzip_cpu_packed_cancellation_preserves_destination) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-packed-cancel")};
    const auto source = cleanup.path / "source";
    std::filesystem::create_directories(source);
    const auto text = related_source();
    write_member(source / "a.txt", text);
    write_member(source / "b.txt", text + "second");
    const auto archive = cleanup.path / "archive.flzip";
    write_member(archive, "prior archive");
    const CompressOptions options{.gpu_required = false,
                                  .force_cpu = true,
                                  .chunk_size = 256U * 1024U,
                                  .block_size = 256U * 1024U,
                                  .worker_count = 1U,
                                  .compression_level = 9,
                                  .compression_mode = NativeCompressionMode::CpuDensity,
                                  .verify_after_write = true,
                                  .pack_small_files = true};
    unsigned completed = 0U;
    bool cancelled = false;
    try {
        (void)compress_flzip({source}, archive, options, [&](const auto& progress) {
            if (progress.processed_bytes == 2U * text.size() + 6U && ++completed == 3U) {
                throw ArchiveError("packed test cancellation");
            }
        });
    } catch (const ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "packed test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    std::ifstream saved(archive, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(saved), {}), "prior archive");
    saved.close();
    (void)compress_flzip({source}, archive, options);
    REQUIRE_EQ(read_test_archive_index(archive).version, kFlitzZipPackedVersion);
}

}  // namespace

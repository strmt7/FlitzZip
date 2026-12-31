#include "compact_index_malformed_controls.hpp"
#include "core/archive.hpp"
#include "core/archive_index.hpp"
#include "core/archive_index_codec.hpp"
#include "core/archive_index_lanes.hpp"
#include "core/archive_inspection.hpp"
#include "core/checksum.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using namespace flitzzip;
using namespace flitzzip_test;

// Purpose: Write one exact owned file for the native index integration tests.
// Inputs: Local path and original bytes. Outputs: Complete source file or test failure.
void write_member(const std::filesystem::path& path, std::string_view bytes) {
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    REQUIRE_TRUE(output.good());
}

// Purpose: Create stable related paths and exact tiny file data, including repeated members.
// Inputs: Local source root and desired distinct contents. Outputs: Original nested tree.
void make_members(const std::filesystem::path& source, bool related) {
    std::filesystem::create_directories(source / "nested");
    std::string common;
    std::uint32_t state = 1729U;
    for (unsigned i = 0U; i < 180U; ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        common += "field_" + std::to_string(i) + "=" + std::to_string(state) + "\n";
    }
    for (unsigned i = 0U; i < 120U; ++i) {
        const auto name = source / "nested" / ("member-" + std::to_string(1000U + i) + ".txt");
        if (related) {
            write_member(name, common + std::to_string(i));
        } else {
            write_member(name, "original repeated bytes " + std::to_string(i % 12U));
        }
    }
    write_member(source / "empty.txt", "");
}

// Purpose: Compare every original regular file and directory after full native recovery.
// Inputs: Original tree and its restored root. Outputs: Requires exact paths and file bytes.
void require_tree(const std::filesystem::path& source, const std::filesystem::path& restored) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator(source)) {
        const auto target = restored / entry.path().lexically_relative(source);
        if (entry.is_directory()) {
            REQUIRE_TRUE(std::filesystem::is_directory(target));
        } else {
            REQUIRE_TRUE(files_are_equal(entry.path(), target));
        }
    }
}

// Purpose: Construct exact serialized native metadata with ordinary and shared packed records.
// Inputs: None. Outputs: Completed version-16 source index with more than 4 KiB metadata.
ArchiveIndex lane_fixture() {
    ArchiveIndex index;
    index.version = kFlitzZipPackedVersion;
    const BlockDescriptor group{BlockKind::CpuZstd, 0U, 300U, 0U, 50U};
    index.entries = {
        {.path = "root/a",
         .uncompressed_size = 130U,
         .payload_size = 50U,
         .crc32 = 1U,
         .blocks = {group},
         .packed = PackedMember{0U, 7U}},
        {.path = "root/nested/", .directory = true, .payload_offset = 50U},
        {.path = "root/nested/empty.txt", .payload_offset = 50U},
        {.path = "root/nested/second",
         .uncompressed_size = 170U,
         .payload_size = 50U,
         .crc32 = 2U,
         .blocks = {group},
         .packed = PackedMember{130U, 7U}},
    };
    std::uint64_t offset = 50U;
    for (unsigned i = 0U; i < 180U; ++i) {
        index.entries.push_back({.path = "root/nested/opaque-" + std::to_string(i),
                                 .uncompressed_size = 32U,
                                 .payload_offset = offset,
                                 .payload_size = 32U,
                                 .crc32 = i * 2654435761U,
                                 .blocks = {{BlockKind::Raw, 0U, 32U, 0U, 32U}}});
        offset += 32U;
    }
    return index;
}

// Purpose: Reconstruct exact serialized index bytes across packed and independent entries.
// Inputs: Version-17 decoded native index and complete lane representation.
// Outputs: Exact original bytes, one compact envelope and identical parsed metadata.
TEST_CASE(flzip_compact_index_lane_contract) {
    auto index = lane_fixture();
    std::ostringstream raw(std::ios::binary);
    write_archive_index(raw, index, kFlitzZipCompactIndexVersion);
    const auto original = raw.str();
    const auto lanes = encode_compact_index_lanes(original, {});
    REQUIRE_TRUE(lanes.has_value());
    REQUIRE_EQ(decode_compact_index_lanes(*lanes, original.size(), {}), original);
    REQUIRE_EQ(compact_index_malformed::run(original, *lanes),
               lanes->size() + compact_index_malformed::kDirectedRefusals);

    std::ostringstream compact(std::ios::binary);
    REQUIRE_TRUE(try_write_compact_archive_index(compact, index, {}));
    REQUIRE_EQ(index.version, kFlitzZipCompactIndexVersion);
    REQUIRE_TRUE(compact.str().size() < original.size());
    std::istringstream input(compact.str(), std::ios::binary);
    const auto decoded = read_compact_archive_index(input, compact.str().size(), {});
    std::ostringstream restored(std::ios::binary);
    write_archive_index(restored, decoded);
    REQUIRE_EQ(restored.str(), original);
    REQUIRE_EQ(decoded.decoded_index_size, original.size());
}

// Purpose: Retain the previous index byte stream when small or outside the compact size limit.
// Inputs: One tiny metadata record and then a large ordinary index. Outputs: No output or version mutation.
TEST_CASE(flzip_compact_index_size_fallback) {
    ArchiveIndex index;
    index.entries.push_back({.path = "tiny", .directory = true});
    std::ostringstream output(std::ios::binary);
    REQUIRE_TRUE(!try_write_compact_archive_index(output, index, {}));
    REQUIRE_TRUE(output.str().empty());
    REQUIRE_EQ(index.version, kFlitzZipVersion);

    index.entries.assign(kMaxCompactIndexBytes / kMaxArchivePathBytes + 1U,
                         ArchiveEntry{.path = std::string(kMaxArchivePathBytes, 'a'), .directory = true});
    REQUIRE_TRUE(!try_write_compact_archive_index(output, index, {}));
    REQUIRE_TRUE(output.str().empty());
    REQUIRE_EQ(index.version, kFlitzZipVersion);
}

// Purpose: Preserve the private writer cursor and original version when compact work is cancelled.
// Inputs: Eligible complete metadata and cancelling callback. Outputs: No partial compact index publication.
TEST_CASE(flzip_compact_index_cancellation_preserves_output) {
    auto index = lane_fixture();
    std::ostringstream output(std::ios::binary);
    output << "prior";
    bool cancelled = false;
    try {
        (void)try_write_compact_archive_index(output, index, [] { throw ArchiveError("index test cancellation"); });
    } catch (const ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "index test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(output.str(), "prior");
    REQUIRE_EQ(index.version, kFlitzZipPackedVersion);
}

// Purpose: Combine explicit compact indexes with exact native deduplication and ordinary recovery.
// Inputs: Original repeated tiny members, independent ordinary and compact native archives.
// Outputs: Smaller deterministic archive, full and selected exact byte recovery, and inspectable metadata.
TEST_CASE(flzip_compact_index_dedup_roundtrip) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-compact-dedup")};
    const auto source = cleanup.path / "source";
    make_members(source, false);
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .worker_count = 1U,
                            .compression_level = 5,
                            .verify_after_write = true,
                            .deduplicate = true};
    const auto plain = cleanup.path / "plain.flzip";
    const auto compact = cleanup.path / "compact.flzip";
    (void)compress_flzip({source}, plain, options);
    options.compact_index = true;
    (void)compress_flzip({source}, compact, options);
    REQUIRE_TRUE(std::filesystem::file_size(compact) < std::filesystem::file_size(plain));
    REQUIRE_EQ(read_test_archive_index(compact).version, kFlitzZipCompactIndexVersion);
    const auto inventory = inspect_flzip(compact);
    REQUIRE_TRUE(inventory.flzip.has_value());
    REQUIRE_TRUE(inventory.flzip->decoded_index_bytes > inventory.flzip->stored_index_bytes);
    const ExtractOptions extraction{.gpu_required = false, .force_cpu = true, .worker_count = 1U};
    REQUIRE_EQ(verify_flzip(compact, extraction).entries, inventory.members.size());
    const auto full = cleanup.path / "full";
    const auto selected = cleanup.path / "selected";
    (void)extract_flzip(compact, full, extraction);
    (void)extract_flzip_member(compact, selected, "source/nested/member-1026.txt", extraction);
    require_tree(source, full / "source");
    REQUIRE_TRUE(files_are_equal(source / "nested/member-1026.txt", selected / "source/nested/member-1026.txt"));
    const auto repeated = cleanup.path / "repeated.flzip";
    (void)compress_flzip({source}, repeated, options);
    REQUIRE_TRUE(files_are_equal(compact, repeated));
}

// Purpose: Keep packed group geometry and full member recovery across the compact-index version boundary.
// Inputs: Related original files and explicit packed density plus compact index.
// Outputs: Version-17 archive with shared CPU groups and exact full/selected recovery.
TEST_CASE(flzip_compact_index_packed_roundtrip) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-compact-packed")};
    const auto source = cleanup.path / "source";
    make_members(source, true);
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .worker_count = 1U,
                            .compression_level = 5,
                            .compression_mode = NativeCompressionMode::CpuDensity,
                            .verify_after_write = true,
                            .pack_small_files = true,
                            .compact_index = true};
    const auto archive = cleanup.path / "packed.flzip";
    (void)compress_flzip({source}, archive, options);
    const auto index = read_test_archive_index(archive);
    REQUIRE_EQ(index.version, kFlitzZipCompactIndexVersion);
    REQUIRE_TRUE(std::ranges::any_of(index.entries, [](const auto& entry) { return entry.packed.has_value(); }));
    const ExtractOptions extraction{.gpu_required = false, .force_cpu = true, .worker_count = 1U};
    const auto full = cleanup.path / "full";
    const auto selected = cleanup.path / "selected";
    (void)extract_flzip(archive, full, extraction);
    (void)extract_flzip_member(archive, selected, "source/nested/member-1099.txt", extraction);
    require_tree(source, full / "source");
    REQUIRE_TRUE(files_are_equal(source / "nested/member-1099.txt", selected / "source/nested/member-1099.txt"));
}

// Purpose: Leave the complete ordinary archive and prior version unchanged for one small original file.
// Inputs: One short file and explicit compact-index option. Outputs: Exact same complete native archive bytes.
TEST_CASE(flzip_compact_index_single_member_fallback) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-compact-single")};
    const auto source = cleanup.path / "source.txt";
    write_member(source, "original short contents");
    CompressOptions options{.gpu_required = false, .force_cpu = true, .worker_count = 1U, .verify_after_write = true};
    const auto plain = cleanup.path / "plain.flzip";
    const auto compact = cleanup.path / "compact.flzip";
    (void)compress_flzip({source}, plain, options);
    options.compact_index = true;
    (void)compress_flzip({source}, compact, options);
    REQUIRE_TRUE(files_are_equal(plain, compact));
    REQUIRE_TRUE(read_test_archive_index(compact).version < kFlitzZipCompactIndexVersion);
}

}  // namespace

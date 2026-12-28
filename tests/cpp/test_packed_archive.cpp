#include "core/archive.hpp"
#include "core/archive_block_version.hpp"
#include "core/archive_encode_batch.hpp"
#include "core/archive_index.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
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

// Reconcile the existing on-disk footer and index, not planner-reported
// prices. A full fixed-header read charge is counted once per physical block;
// one member incurs the complete group payload when it is a packed slice.
NativePackedColdCost test_cold_native_price(const std::filesystem::path& path) {
    const auto index = read_test_archive_index(path);
    NativePackedColdCost price{};
    price.wire_version = index.version;
    price.complete = std::filesystem::file_size(path);
    REQUIRE_TRUE(price.complete >= 24U);
    std::ifstream input(path, std::ios::binary);
    input.seekg(static_cast<std::streamoff>(price.complete - 24U), std::ios::beg);
    REQUIRE_EQ(read_u32(input), kFlitzZipFooterMagic);
    REQUIRE_EQ(read_u32(input), index.version);
    price.payload = read_u64(input);
    price.index = read_u64(input);
    REQUIRE_EQ(price.payload + price.index + 24U, price.complete);
    std::uint64_t cursor = 0U;
    std::uint64_t index_price = 12U;
    std::uint64_t all_stored = 0U;
    std::uint64_t max_stored = 0U;
    for (const auto& entry : index.entries) {
        REQUIRE_TRUE(!entry.directory && entry.uncompressed_size >= 4096U);
        REQUIRE_EQ(entry.blocks.size(), 1U);
        const auto& block = entry.blocks.front();
        REQUIRE_EQ(block.encoded_offset, 0U);
        REQUIRE_EQ(block.encoded_len, entry.payload_size);
        index_price += 35U + entry.path.size();
        if (entry.packed && entry.packed->slice_offset != 0U) {
            index_price += 4U;
        } else {
            REQUIRE_EQ(entry.payload_offset, cursor);
            cursor += entry.payload_size;
            index_price += 18U;
            if (entry.packed) {
                index_price += 8U;
                ++price.packed_groups;
            }
            switch (block.kind) {
            case BlockKind::CpuStructured:
                price.prefixes += structured::kCompactPrefixBytes;
                break;
            case BlockKind::CpuLzma2:
            case BlockKind::CpuPpmd:
                ++price.prefixes;
                break;
            default:
                break;
            }
        }
        all_stored += entry.payload_size;
        max_stored = std::max(max_stored, entry.payload_size);
        price.decoded = std::max(price.decoded, static_cast<std::uint64_t>(block.uncompressed_len));
    }
    REQUIRE_EQ(cursor, price.payload);
    REQUIRE_EQ(index_price, price.index);
    const auto admitted = price.index + 24U + price.prefixes;
    price.cold = index.entries.size() * admitted + all_stored;
    price.cold_max = admitted + max_stored;
    return price;
}

// Purpose: Refuse every unsupported opt-in scope before obtaining source or output ownership.
// Inputs: Synthetic manifest geometry; no file I/O. Outputs: Exact positive bound and typed refusal.
TEST_CASE(flzip_cpu_packed_cold_v1_scope) {
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .chunk_size = 65536U,
                            .block_size = 65536U,
                            .compression_level = 5,
                            .compression_mode = NativeCompressionMode::CpuDensity,
                            .verify_after_write = true,
                            .pack_small_files = true,
                            .packed_cold_profile = NativePackedColdProfile::P1V1};
    const std::vector<ManifestEntry> good{{.archive_path = "a", .size = 4096U}, {.archive_path = "b", .size = 61440U}};
    validate_archive_packed_cold_manifest(good, options);
    const auto refused = [&](std::span<const ManifestEntry> entries, const CompressOptions& policy) {
        bool held = false;
        try {
            validate_archive_packed_cold_manifest(entries, policy);
        } catch (const ArchiveError&) {
            held = true;
        }
        REQUIRE_TRUE(held);
    };
    refused({}, options);
    auto bad = good;
    bad[0].directory = true;
    refused(bad, options);
    bad = good;
    bad[0].size = 4095U;
    refused(bad, options);
    bad[0].size = 0U;
    refused(bad, options);
    bad[0].size = 65537U;
    refused(bad, options);
    bad[0].size = std::numeric_limits<std::uint64_t>::max();
    refused(bad, options);
    bad = good;
    ++bad[1].size;
    refused(bad, options);
    bad = good;
    bad[0].archive_path.clear();
    refused(bad, options);
    bad[0].archive_path.assign(kMaxArchivePathBytes + 1U, 'x');
    refused(bad, options);
    bad.assign(25U, good.front());
    refused(bad, options);
    for (unsigned which = 0U; which < 8U; ++which) {
        auto wrong = options;
        switch (which) {
        case 0U:
            wrong.pack_small_files = false;
            break;
        case 1U:
            wrong.verify_after_write = false;
            break;
        case 2U:
            wrong.history = true;
            break;
        case 3U:
            wrong.deduplicate = true;
            break;
        case 4U:
            wrong.compact_index = true;
            break;
        case 5U:
            wrong.gpu_required = true;
            break;
        case 6U:
            wrong.force_cpu = false;
            break;
        default:
            wrong.packed_cold_profile = static_cast<NativePackedColdProfile>(255U);
            break;
        }
        refused(good, wrong);
    }
}

// Purpose: Exercise genuine existing-codec winners and the complete v16
// readback route under three explicit, bounded cold policies. Legacy remains
// the previous default; the receipt is checked against the actual wire.
TEST_CASE(flzip_cpu_packed_cold_v1_native_roundtrip) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-packed-cold-v1")};
    const auto source = cleanup.path / "source";
    std::filesystem::create_directories(source);
    const auto shared = related_source().substr(0U, 16384U);
    REQUIRE_EQ(shared.size(), 16384U);
    std::uint32_t state = 0x88374bdaU;
    const auto opaque = opaque_source(32768U, state);
    const std::vector<std::filesystem::path> inputs{source / "a.txt", source / "b.txt", source / "c.bin"};
    write_member(inputs[0], shared);
    write_member(inputs[1], shared);
    write_member(inputs[2], opaque);
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .chunk_size = 65536U,
                            .block_size = 65536U,
                            .worker_count = 1U,
                            .max_inflight_chunks = 1U,
                            .compression_level = 9,
                            .compression_mode = NativeCompressionMode::CpuDensity,
                            .verify_after_write = true};
    const auto ordinary = cleanup.path / "ordinary.flzip";
    const auto legacy = cleanup.path / "legacy.flzip";
    REQUIRE_TRUE(!compress_flzip(inputs, ordinary, options).packed_cold);
    const auto U = test_cold_native_price(ordinary);
    REQUIRE_EQ(U.packed_groups, 0U);
    REQUIRE_EQ(U.decoded, 32768U);
    options.pack_small_files = true;
    REQUIRE_TRUE(!compress_flzip(inputs, legacy, options).packed_cold);
    const std::array profiles{NativePackedColdProfile::P0V1, NativePackedColdProfile::P1V1,
                              NativePackedColdProfile::P2V1};
    constexpr std::array<std::uint64_t, 3U> numerator{1U, 5U, 3U};
    constexpr std::array<std::uint64_t, 3U> denominator{1U, 4U, 2U};
    NativePackedColdCost previous = U;
    std::array<std::filesystem::path, 5U> archives{ordinary, legacy};
    std::array<NativePackedColdCost, 5U> prices{U, test_cold_native_price(legacy)};
    for (std::size_t i = 0U; i < profiles.size(); ++i) {
        options.packed_cold_profile = profiles[i];
        const auto archive = cleanup.path / ("profile-" + std::to_string(i) + ".flzip");
        const auto result = compress_flzip(inputs, archive, options);
        REQUIRE_TRUE(result.packed_cold && result.packed_cold->assessed);
        REQUIRE_EQ(result.packed_cold->profile, profiles[i]);
        REQUIRE_EQ(result.packed_cold->independent, U);
        const auto selected = test_cold_native_price(archive);
        REQUIRE_EQ(result.packed_cold->selected, selected);
        REQUIRE_EQ(result.output_bytes, selected.complete);
        REQUIRE_TRUE(selected.complete <= previous.complete);
        REQUIRE_TRUE(selected.cold <= numerator[i] * U.cold / denominator[i]);
        REQUIRE_TRUE(selected.cold_max <= numerator[i] * U.cold_max / denominator[i]);
        REQUIRE_TRUE(selected.decoded <= numerator[i] * U.decoded / denominator[i]);
        REQUIRE_TRUE(selected.decoded <= 65536U);
        if (selected.packed_groups == 0U) {
            REQUIRE_TRUE(files_are_equal(archive, ordinary));
        } else {
            REQUIRE_EQ(selected.wire_version, kFlitzZipPackedVersion);
            REQUIRE_TRUE(selected.complete < U.complete);
        }
        previous = selected;
        archives[i + 2U] = archive;
        prices[i + 2U] = selected;
    }
    // A genuine group, not merely an independent fallback, is required on
    // this fixed related-file fixture before qualifying the product route.
    REQUIRE_TRUE(previous.packed_groups > 0U && previous.complete < U.complete);
    const ExtractOptions extraction{.gpu_required = false,
                                    .force_cpu = true,
                                    .chunk_size = 65536U,
                                    .block_size = 65536U,
                                    .worker_count = 1U,
                                    .max_inflight_chunks = 1U};
    std::size_t full_count = 0U;
    std::size_t cold_count = 0U;
    for (std::size_t a = 0U; a < archives.size(); ++a) {
        const auto index = read_test_archive_index(archives[a]);
        REQUIRE_EQ(index.entries.size(), inputs.size());
        REQUIRE_EQ(test_cold_native_price(archives[a]), prices[a]);
        const auto full = cleanup.path / ("full-" + std::to_string(a));
        REQUIRE_EQ(extract_flzip(archives[a], full, extraction).entries, inputs.size());
        ++full_count;
        for (std::size_t i = 0U; i < inputs.size(); ++i) {
            REQUIRE_TRUE(files_are_equal(inputs[i], full / inputs[i].filename()));
            const auto cold_root = cleanup.path / ("cold-" + std::to_string(a) + "-" + std::to_string(i));
            REQUIRE_EQ(index.entries[i].path, inputs[i].filename().string());
            REQUIRE_EQ(extract_flzip_member(archives[a], cold_root, index.entries[i].path, extraction).entries, 1U);
            REQUIRE_TRUE(files_are_equal(inputs[i], cold_root / inputs[i].filename()));
            REQUIRE_TRUE(!std::filesystem::exists(cold_root / inputs[(i + 1U) % inputs.size()].filename()));
            ++cold_count;
        }
    }
    REQUIRE_EQ(full_count, 5U);
    REQUIRE_EQ(cold_count, 15U);
    // One finite aggregate marker, only after every archive and every member
    // has restored exactly. All prices are actual native bytes or modeled
    // cold byte charges, not measured physical I/O or timing.
    const auto tuple = [](const NativePackedColdCost& cost) {
        return std::to_string(cost.payload) + "/" + std::to_string(cost.index) + "/" + std::to_string(cost.prefixes) +
               "/" + std::to_string(cost.complete) + "/" + std::to_string(cost.cold) + "/" +
               std::to_string(cost.cold_max) + "/" + std::to_string(cost.decoded) + "/" +
               std::to_string(cost.packed_groups) + "/" + std::to_string(cost.wire_version);
    };
    std::cout << "ZIP_PACKED_COLD_V1_NATIVE_PRICE roles=3 logical=65536 full=5 cold=15 U=" << tuple(prices[0])
              << " LEGACY=" << tuple(prices[1]) << " P0=" << tuple(prices[2]) << " P1=" << tuple(prices[3])
              << " P2=" << tuple(prices[4]) << '\n';
}

// Purpose: Prove exact no-offer fallback and cancellation's old-destination
// preservation in the explicit path. No new decoder or synthetic supplier.
TEST_CASE(flzip_cpu_packed_cold_v1_fallback_and_cancel) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-packed-cold-v1-fallback")};
    const auto source = cleanup.path / "source";
    std::filesystem::create_directories(source);
    std::uint32_t state = 0x6ae173b9U;
    const std::vector<std::filesystem::path> inputs{source / "a.bin", source / "b.bin", source / "c.bin"};
    for (const auto& path : inputs) {
        write_member(path, opaque_source(16384U, state));
    }
    CompressOptions options{.gpu_required = false,
                            .force_cpu = true,
                            .chunk_size = 65536U,
                            .block_size = 65536U,
                            .worker_count = 1U,
                            .max_inflight_chunks = 1U,
                            .compression_level = 5,
                            .compression_mode = NativeCompressionMode::CpuDensity,
                            .verify_after_write = true};
    const auto ordinary = cleanup.path / "ordinary.flzip";
    const auto packed = cleanup.path / "packed.flzip";
    (void)compress_flzip(inputs, ordinary, options);
    options.pack_small_files = true;
    options.packed_cold_profile = NativePackedColdProfile::P2V1;
    const auto result = compress_flzip(inputs, packed, options);
    REQUIRE_TRUE(result.packed_cold && result.packed_cold->assessed);
    REQUIRE_EQ(result.packed_cold->selected, result.packed_cold->independent);
    REQUIRE_TRUE(files_are_equal(ordinary, packed));
    REQUIRE_TRUE(read_test_archive_index(packed).version < kFlitzZipPackedVersion);

    const auto occupied = cleanup.path / "occupied.flzip";
    write_member(occupied, "prior archive");
    // Deterministic checkpoints: immediately after complete source capture,
    // and after the first actual staged member. No wall-clock observation count.
    for (const auto completed : {0U, 1U}) {
        bool cancelled = false;
        try {
            (void)compress_flzip(inputs, occupied, options, [&](const auto& progress) {
                if (progress.operation == OperationKind::Compress && progress.processed_bytes == 3U * 16384U &&
                    progress.completed_entries == completed) {
                    throw ArchiveError("packed cold V1 test cancellation");
                }
            });
        } catch (const ArchiveError& error) {
            cancelled = std::string_view(error.what()) == "packed cold V1 test cancellation";
        }
        REQUIRE_TRUE(cancelled);
        std::ifstream saved(occupied, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(saved), {}), "prior archive");
    }
    auto invalid = options;
    invalid.verify_after_write = false;
    bool held = false;
    try {
        (void)compress_flzip(inputs, occupied, invalid);
    } catch (const ArchiveError&) {
        held = true;
    }
    REQUIRE_TRUE(held);
    std::ifstream retained(occupied, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(retained), {}), "prior archive");
}

}  // namespace

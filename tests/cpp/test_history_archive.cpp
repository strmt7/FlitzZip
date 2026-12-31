#include "core/archive.hpp"
#include "core/archive_history_encode.hpp"
#include "core/archive_history_index.hpp"
#include "core/archive_index.hpp"
#include "core/archive_operations.hpp"
#include "core/checksum.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"
#include "zstd/zstd_prefix_codec.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace flitzzip;
using namespace flitzzip_test;

struct HistoryFixture {
    HistoryIndex index;
    std::string payload;
    std::vector<std::string> originals;
};

// Purpose: Append a complete fixture prefix unit and its physical frame.
// Inputs: Fixture, earlier original unit and target string. Outputs: Updated fixture with one dependent original.
void append_prefix(HistoryFixture& fixture, std::uint32_t base, std::string target) {
    NativePrefixEncoder encoder(9);
    const auto bytes = std::as_bytes(std::span(target));
    const auto frame = encoder.encode(bytes, std::as_bytes(std::span(fixture.originals[base])));
    REQUIRE_TRUE(frame.size() < target.size());
    fixture.index.units.push_back({.decoded_bytes = static_cast<std::uint32_t>(target.size()),
                                   .crc32 = crc32(bytes),
                                   .kind = HistoryUnitKind::Prefix,
                                   .depth = static_cast<std::uint8_t>(fixture.index.units[base].depth + 1U),
                                   .owner = base,
                                   .offset = fixture.payload.size(),
                                   .stored_bytes = static_cast<std::uint32_t>(frame.size())});
    fixture.payload.append(reinterpret_cast<const char*>(frame.data()), frame.size());
    fixture.originals.push_back(std::move(target));
}

// Purpose: Construct two literal slices, a two-hop prefix chain, one alias, directory and empty file.
// Inputs: None. Outputs: Complete valid history metadata, payload and original strings.
HistoryFixture make_fixture() {
    HistoryFixture fixture;
    std::uint32_t state = 0x31415927U;
    std::string base(16384U, '\0');
    for (auto& byte : base) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<char>(state & 255U);
    }
    const std::string note = "independent history literal";
    fixture.payload = base + note;
    const auto size = static_cast<std::uint32_t>(fixture.payload.size());
    fixture.index.slabs.push_back({.crc32 = crc32(std::as_bytes(std::span(fixture.payload))),
                                   .block = {.kind = BlockKind::Raw, .uncompressed_len = size, .encoded_len = size}});
    fixture.index.units = {
        {.decoded_bytes = static_cast<std::uint32_t>(base.size()),
         .crc32 = crc32(std::as_bytes(std::span(base))),
         .owner = 0U},
        {.decoded_bytes = static_cast<std::uint32_t>(note.size()),
         .crc32 = crc32(std::as_bytes(std::span(note))),
         .owner = 0U,
         .offset = base.size()},
        {},
    };
    fixture.originals = {base, note, {}};
    std::fill(base.begin() + 7000, base.begin() + 7128, 'Q');
    append_prefix(fixture, 0U, base);
    std::fill(base.begin() + 12000, base.begin() + 12128, 'X');
    append_prefix(fixture, 3U, std::move(base));
    fixture.index.members = {{"v1", kHistoryNoUnit}, {"v1/file.bin", 0U},  {"v1/note.txt", 1U}, {"v2/file.bin", 3U},
                             {"v3/file.bin", 4U},    {"v3/alias.bin", 4U}, {"v3/empty", 2U}};
    fixture.index.index_offset = fixture.payload.size();
    return fixture;
}

// Purpose: Write the complete native history archive from fixture data.
// Inputs: Fixture and private test path. Outputs: Complete footer-admitted file.
void write_fixture(const HistoryFixture& fixture, const std::filesystem::path& path) {
    std::ofstream output(path, std::ios::binary);
    output.write(fixture.payload.data(), static_cast<std::streamsize>(fixture.payload.size()));
    write_history_index(output, fixture.index);
    const auto size = static_cast<std::uint64_t>(output.tellp()) - fixture.index.index_offset;
    write_test_footer(output, fixture.index.index_offset, size, kFlitzZipHistoryVersion);
    output.close();
    REQUIRE_TRUE(output.good());
}

// Purpose: Read a test-local restored file without text conversion.
// Inputs: Restored path. Outputs: Exact original bytes.
std::string read_original(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input.good()) {
        throw std::runtime_error("missing restored history member: " + path.string());
    }
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// Purpose: Roundtrip the complete metadata record layout and exact original accounting.
// Inputs: Mixed valid history recipe. Outputs: Exact physical and logical counts and stable reserialization.
TEST_CASE(flzip_history_index_contract) {
    const auto fixture = make_fixture();
    const auto summary = validate_history_index(fixture.index);
    REQUIRE_EQ(summary.prefix_units, 2U);
    REQUIRE_EQ(summary.depth_two_units, 1U);
    REQUIRE_EQ(summary.duplicate_members, 1U);
    REQUIRE_EQ(summary.original_bytes, 4U * 16384U + fixture.originals[1].size());
    std::ostringstream output(std::ios::binary);
    write_history_index(output, fixture.index);
    const auto stored = output.str();
    std::istringstream input(stored, std::ios::binary);
    const auto admitted = read_history_index(input, fixture.index.index_offset, stored.size());
    REQUIRE_EQ(admitted.summary.original_bytes, summary.original_bytes);
    REQUIRE_EQ(admitted.index.units[4].owner, 3U);
    REQUIRE_EQ(admitted.index.members[5].path, "v3/alias.bin");
    std::ostringstream repeated(std::ios::binary);
    write_history_index(repeated, admitted.index);
    REQUIRE_EQ(repeated.str(), stored);
}

// Purpose: Independently pin every history slab's canonical metadata representation.
// Inputs: All byte-sized wire kinds, two fill values and seven boundary encoded extents.
// Outputs: Exact accepted/refused metadata cells, with no synthetic codec-body claim.
TEST_CASE(flzip_history_slab_representation_matrix) {
    constexpr std::array<std::uint32_t, 7> lengths{0U, 1U, 16384U, 16385U, 32767U, 32768U, 32769U};
    // Bits correspond to the literal encoded extents above. Each row is an
    // independent expected result for zero/nonzero fill; missing kinds reject.
    constexpr std::array<std::array<unsigned, 2>, 17> masks{{
        {0x20U, 0U},
        {0x01U, 0x01U},
        {0x1EU, 0U},
        {0x06U, 0U},
        {0U, 0U},
        {0U, 0U},
        {0U, 0U},
        {0x1EU, 0U},
        {0x1EU, 0U},
        {0x1EU, 0U},
        {0U, 0U},
        {0U, 0U},
        {0U, 0U},
        {0U, 0U},
        {0x1EU, 0U},
        {0x1EU, 0U},
        {0x1EU, 0U},
    }};
    unsigned accepted = 0U;
    unsigned descriptor_refusals = 0U;
    unsigned kind_refusals = 0U;
    for (unsigned kind = 0U; kind <= 255U; ++kind) {
        const bool admitted_kind = kind < masks.size() && masks[kind][0] != 0U;
        for (unsigned fill = 0U; fill < 2U; ++fill) {
            for (std::size_t extent = 0U; extent < lengths.size(); ++extent) {
                const bool expected = admitted_kind && (masks[kind][fill] & (1U << extent)) != 0U;
                HistoryIndex index;
                index.index_offset = lengths[extent];
                index.slabs.push_back({.block = {.kind = static_cast<BlockKind>(kind),
                                                 .fill_value = static_cast<std::uint8_t>(fill),
                                                 .uncompressed_len = 32768U,
                                                 .encoded_len = lengths[extent]}});
                index.units.push_back({.decoded_bytes = 32768U, .owner = 0U});
                index.members.push_back({"file.bin", 0U});
                bool admitted = false;
                try {
                    const auto summary = validate_history_index(index);
                    REQUIRE_EQ(summary.original_bytes, 32768U);
                    REQUIRE_EQ(summary.largest_slab_bytes, 32768U);
                    REQUIRE_EQ(summary.largest_unit_bytes, 32768U);
                    admitted = true;
                    ++accepted;
                } catch (const ArchiveError& error) {
                    const auto diagnostic = std::string_view(error.what());
                    if (admitted_kind) {
                        REQUIRE_EQ(diagnostic, "history slab descriptor differs");
                        ++descriptor_refusals;
                    } else {
                        REQUIRE_EQ(diagnostic, "history slab extent differs");
                        ++kind_refusals;
                    }
                }
                REQUIRE_EQ(admitted, expected);
            }
        }
    }
    REQUIRE_EQ(accepted, 33U);
    REQUIRE_EQ(descriptor_refusals, 107U);
    REQUIRE_EQ(kind_refusals, 3444U);

    // Independent outer descriptor/admission errors must precede any
    // canonical representation check or literal-unit interpretation.
    HistoryIndex valid;
    valid.index_offset = 32768U;
    valid.slabs.push_back({.block = {.kind = BlockKind::Raw, .uncompressed_len = 32768U, .encoded_len = 32768U}});
    valid.units.push_back({.decoded_bytes = 32768U, .owner = 0U});
    valid.members.push_back({"file.bin", 0U});
    for (unsigned invalid = 0U; invalid < 5U; ++invalid) {
        auto malformed = valid;
        auto& slab = malformed.slabs.front();
        switch (invalid) {
        case 0U:
            slab.payload_offset = 1U;
            break;
        case 1U:
            slab.block.encoded_offset = 1U;
            break;
        case 2U:
            slab.block.uncompressed_len = 0U;
            break;
        case 3U:
            slab.block.uncompressed_len = 8U * 1024U * 1024U + 1U;
            break;
        default:
            --malformed.index_offset;
            break;
        }
        // The malformed Raw descriptor also has a nonzero fill byte. The
        // outer admission failure must still be the original first error.
        slab.block.fill_value = 1U;
        bool refused = false;
        try {
            (void)validate_history_index(malformed);
        } catch (const ArchiveError& error) {
            REQUIRE_EQ(std::string_view(error.what()), "history slab extent differs");
            refused = true;
        }
        REQUIRE_TRUE(refused);
    }
}

// Purpose: Preserve the separate large-member slab coverage rule, rather than
//         assuming it is unreachable from the declared storage geometry.
// Inputs: Exact one/two literal slices at equal and above-target extents.
// Outputs: Complete equal-target split and oversized singleton admitted; the
//          oversized split rejects even though its physical coverage is complete.
TEST_CASE(flzip_history_large_slab_is_single_complete_member) {
    constexpr std::uint32_t target = 1024U * 1024U;
    for (const auto size : {target, target + 1U}) {
        for (const bool split : {false, true}) {
            HistoryIndex index;
            index.slab_target = target;
            index.index_offset = size;
            index.slabs.push_back({.block = {.kind = BlockKind::Raw, .uncompressed_len = size, .encoded_len = size}});
            const auto first = split ? size / 2U : size;
            index.units.push_back({.decoded_bytes = first, .owner = 0U});
            index.members.push_back({"first.bin", 0U});
            if (split) {
                index.units.push_back({.decoded_bytes = size - first, .owner = 0U, .offset = first});
                index.members.push_back({"second.bin", 1U});
            }
            bool admitted = false;
            try {
                const auto summary = validate_history_index(index);
                REQUIRE_EQ(summary.original_bytes, size);
                REQUIRE_EQ(summary.largest_slab_bytes, size);
                admitted = true;
            } catch (const ArchiveError& error) {
                REQUIRE_EQ(std::string_view(error.what()), "history slab literal coverage differs");
            }
            REQUIRE_EQ(admitted, size == target || !split);
        }
    }
}

// Purpose: Read an actual history archive through each public native reader, including one two-hop selected file.
// Inputs: Mixed literal, dependent, alias and empty original files. Outputs: Exact inventory, full and selected
// restore.
TEST_CASE(flzip_history_public_readers) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-readers")};
    const auto fixture = make_fixture();
    const auto archive = cleanup.path / "history.data";
    const auto full = cleanup.path / "full";
    const auto selected = cleanup.path / "selected";
    write_fixture(fixture, archive);
    const auto inventory = inspect_archive(archive);
    REQUIRE_EQ(inventory.format, ArchiveFormat::FlitzZip);
    REQUIRE_TRUE(inventory.inventory.flzip->history.has_value());
    REQUIRE_EQ(inventory.inventory.flzip->history->prefix_units, 2U);
    REQUIRE_EQ(inventory.inventory.members.size(), fixture.index.members.size());
    const ExtractOptions options{.gpu_required = false, .force_cpu = true};
    const auto verified = verify_flzip(archive, options);
    REQUIRE_EQ(verified.entries, fixture.index.members.size());
    REQUIRE_EQ(verified.output_bytes, inventory.inventory.declared_output_bytes);
    const auto restored = extract_flzip(archive, full, options);
    REQUIRE_EQ(restored.output_bytes, verified.output_bytes);
    for (const auto& member : fixture.index.members) {
        if (member.directory()) {
            REQUIRE_TRUE(std::filesystem::is_directory(full / std::filesystem::path(member.path).make_preferred()));
        } else {
            REQUIRE_EQ(read_original(full / std::filesystem::path(member.path).make_preferred()),
                       fixture.originals[member.unit]);
        }
    }
    const auto one = extract_flzip_member(archive, selected, "v3/file.bin", options);
    REQUIRE_EQ(one.entries, 1U);
    REQUIRE_EQ(read_original(selected / "v3" / "file.bin"), fixture.originals[4]);
    REQUIRE_TRUE(!std::filesystem::exists(selected / "v1"));
}

// Purpose: Refuse ambiguous materialization of a complete history while retaining exact selected members.
// Inputs: The complete independent history fixture with two file names differing by leading ASCII space.
// Outputs: Full verified inventory still admits all units; full restore preserves the sentinel and either selection
// succeeds.
TEST_CASE(flzip_history_materialization_aliases_respect_exact_member_selection) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-materialization-aliases")};
    auto fixture = make_fixture();
    fixture.index.members[1].path = "v1/file.bin";
    fixture.index.members[2].path = "v1/ file.bin";
    const auto archive = cleanup.path / "history.flzip";
    write_fixture(fixture, archive);
    const auto inventory = inspect_archive(archive).inventory;
    REQUIRE_EQ(inventory.members.size(), fixture.index.members.size());
    REQUIRE_EQ(inventory.members[1].path, "v1/file.bin");
    REQUIRE_EQ(inventory.members[2].path, "v1/ file.bin");
    const ExtractOptions options{.gpu_required = false, .force_cpu = true};
    REQUIRE_EQ(verify_flzip(archive, options).entries, fixture.index.members.size());
    const auto full = cleanup.path / "full";
    std::filesystem::create_directories(full);
    const auto sentinel = full / "existing.txt";
    std::ofstream(sentinel) << "retain";
    bool alias = false;
    try {
        (void)extract_flzip(archive, full, options);
    } catch (const SecurityError& error) {
        alias =
            std::string_view(error.what()).find("ambiguous Windows leading-space aliases") != std::string_view::npos;
    }
    REQUIRE_TRUE(alias);
    REQUIRE_EQ(read_original(sentinel), "retain");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(full), std::filesystem::directory_iterator{}), 1);
    for (std::size_t i = 1U; i <= 2U; ++i) {
        const auto& member = fixture.index.members[i];
        const auto output = cleanup.path / std::to_string(i);
        REQUIRE_EQ(extract_flzip_member(archive, output, member.path, options).entries, 1U);
        const auto entry = std::filesystem::directory_iterator(output / "v1")->path();
        REQUIRE_EQ(entry.filename(), std::filesystem::path(member.path).filename());
        REQUIRE_EQ(read_original(entry), fixture.originals[member.unit]);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(output / "v1"), std::filesystem::directory_iterator{}),
            1);
    }
}

// Purpose: Generate one deterministic arbitrary-byte snapshot that cannot be cheaply encoded alone.
// Inputs: Extent and seed. Outputs: Exact independent source bytes.
std::string history_source(std::size_t size, std::uint32_t state) {
    std::string data(size, '\0');
    for (auto& byte : data) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<char>(state & 255U);
    }
    return data;
}

// Purpose: Materialize one test snapshot directory and exact original file.
// Inputs: Directory path and data bytes. Outputs: Original file on disk.
void write_snapshot(const std::filesystem::path& root, std::string_view data) {
    std::filesystem::create_directories(root);
    std::ofstream output(root / "data.bin", std::ios::binary);
    output.write(data.data(), static_cast<std::streamsize>(data.size()));
    output.close();
    REQUIRE_TRUE(output.good());
}

// Purpose: Configure history's exact ordinary packed and compact density incumbent.
// Inputs: None. Outputs: Explicit single-worker CPU creation with verified readback.
CompressOptions history_options() {
    CompressOptions options;
    options.gpu_required = false;
    options.force_cpu = true;
    options.worker_count = 1U;
    options.compression_mode = NativeCompressionMode::CpuDensity;
    options.pack_small_files = true;
    options.compact_index = true;
    options.verify_after_write = true;
    return options;
}

// Purpose: Inspect physical version-18 slabs, independent of the writer's checksum source.
// Inputs: A completed private history fixture. Outputs: Admitted slabs in actual payload order.
std::vector<HistorySlab> read_history_slabs(const std::filesystem::path& archive) {
    std::ifstream input(archive, std::ios::binary);
    REQUIRE_TRUE(input.good());
    const auto size = std::filesystem::file_size(archive);
    REQUIRE_TRUE(size >= kFlitzZipFooterBytes);
    const auto footer = size - kFlitzZipFooterBytes;
    input.seekg(static_cast<std::streamoff>(footer));
    REQUIRE_EQ(read_u32(input), kTestFooterMagic);
    REQUIRE_EQ(read_u32(input), kFlitzZipHistoryVersion);
    const auto offset = read_u64(input);
    const auto stored = read_u64(input);
    REQUIRE_TRUE(offset <= footer);
    REQUIRE_EQ(stored, footer - offset);
    input.seekg(static_cast<std::streamoff>(offset));
    return read_history_index(input, offset, stored).index.slabs;
}

// Purpose: Exercise both owned and explicitly borrowed history encoders with valid nonempty zero-CRC data.
// Inputs: Sorted literal groups [a], [data], [x,y] and an exact duplicate in the next root.
// Outputs: A Raw singleton, Fill singleton and two split Raw owners; each CRC covers exactly its own source.
TEST_CASE(flzip_history_literal_slab_checksum_sources) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-slab-crc")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v1", cleanup.path / "v2"};
    const std::string zero("\x9d\x0a\xd9\x6d", 4U);
    const std::string fill(kHistorySmallSlabBytes, 'Q');
    const std::string left = "ab";
    const std::string right = "CD";
    REQUIRE_EQ(crc32(std::as_bytes(std::span(zero))), 0U);
    write_snapshot(roots[0] / "a", zero);
    write_snapshot(roots[0], fill);
    write_snapshot(roots[0] / "x", left);
    write_snapshot(roots[0] / "y", right);
    write_snapshot(roots[1], fill);
    const CompressOptions create{.gpu_required = false, .force_cpu = true, .block_size = kHistorySmallSlabBytes};
    const ExtractOptions extract{.gpu_required = false, .force_cpu = true};
    for (const auto trials : {HistoryPpmdTrials::CodecDefault, HistoryPpmdTrials::Order12}) {
        const bool owned = trials == HistoryPpmdTrials::CodecDefault;
        const auto path = cleanup.path / (owned ? "owned.flzip" : "borrowed.flzip");
        const auto out = cleanup.path / (owned ? "owned" : "borrowed");
        const auto manifest = build_creation_manifest(roots, path);
        const auto ordered = resolve_history_roots(roots, manifest);
        const HistoryCandidatePolicy policy{
            .prefix_effort = 9, .slab_mode = NativeCompressionMode::Standard, .ppmd_trials = trials};
        FilePublishTransaction candidate(path);
        const auto& staged = candidate.staging_path();
        REQUIRE_TRUE(try_write_history_candidate(manifest, ordered, create, staged, {}, policy));
        const auto slabs = read_history_slabs(staged);
        REQUIRE_EQ(slabs.size(), 4U);
        REQUIRE_EQ(slabs[0].block.kind, BlockKind::Raw);
        REQUIRE_EQ(slabs[0].crc32, 0U);
        REQUIRE_EQ(slabs[1].block.kind, BlockKind::Fill);
        REQUIRE_EQ(slabs[1].crc32, crc32(std::as_bytes(std::span(fill))));
        REQUIRE_EQ(slabs[2].block.kind, BlockKind::Raw);
        REQUIRE_EQ(slabs[2].crc32, crc32(std::as_bytes(std::span(left))));
        REQUIRE_EQ(slabs[3].block.kind, BlockKind::Raw);
        REQUIRE_EQ(slabs[3].crc32, crc32(std::as_bytes(std::span(right))));
        REQUIRE_EQ(verify_flzip(staged, extract).output_bytes, manifest.total_file_bytes);
        REQUIRE_EQ(extract_flzip(staged, out, extract).output_bytes, manifest.total_file_bytes);
        REQUIRE_EQ(read_original(out / "v1" / "a" / "data.bin"), zero);
        REQUIRE_EQ(read_original(out / "v1" / "data.bin"), fill);
        REQUIRE_EQ(read_original(out / "v1" / "x" / "data.bin"), left);
        REQUIRE_EQ(read_original(out / "v1" / "y" / "data.bin"), right);
        REQUIRE_EQ(read_original(out / "v2" / "data.bin"), fill);
    }
}

// Purpose: Create a real ordered history of independently generated changed originals.
// Inputs: Three distinct roots in explicit nonlexical chronological order. Outputs: Smaller native history and exact
// restore.
TEST_CASE(flzip_history_native_writer) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-writer")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v2", cleanup.path / "v1", cleanup.path / "v3"};
    const auto first = history_source(768U * 1024U, 1729U);
    auto second = first;
    std::fill(second.begin() + 10000, second.begin() + 10256, 'Q');
    auto third = second;
    std::fill(third.begin() + 20000, third.begin() + 20256, 'X');
    write_snapshot(roots[0], first);
    write_snapshot(roots[1], second);
    write_snapshot(roots[2], third);
    const auto incumbent = cleanup.path / "incumbent.flzip";
    const auto history = cleanup.path / "history.flzip";
    auto options = history_options();
    const auto baseline = compress_flzip(roots, incumbent, options);
    options.history = true;
    bool selected_early = false;
    ProgressSnapshot completed;
    const auto written = compress_flzip(roots, history, options, [&](const ProgressSnapshot& snapshot) {
        if (snapshot.operation == OperationKind::Compress) {
            selected_early |= snapshot.note == "History candidate selected";
            completed = snapshot;
        }
    });
    REQUIRE_TRUE(selected_early);
    REQUIRE_EQ(completed.total_bytes, completed.processed_bytes);
    REQUIRE_EQ(completed.total_entries, completed.completed_entries);
    REQUIRE_TRUE(written.output_bytes + 1024U < baseline.output_bytes);
    const auto inspected = inspect_flzip(history);
    REQUIRE_EQ(inspected.flzip->wire_version, kFlitzZipHistoryVersion);
    REQUIRE_EQ(inspected.flzip->history->prefix_units, 2U);
    REQUIRE_EQ(inspected.flzip->history->depth_two_units, 1U);
    const auto slabs = read_history_slabs(history);
    REQUIRE_EQ(slabs.size(), 1U);
    REQUIRE_EQ(slabs.front().crc32, crc32(std::as_bytes(std::span(first))));
    const ExtractOptions extract{.gpu_required = false, .force_cpu = true};
    const auto out = cleanup.path / "restored";
    extract_flzip(history, out, extract);
    REQUIRE_EQ(read_original(out / "v2" / "data.bin"), first);
    REQUIRE_EQ(read_original(out / "v1" / "data.bin"), second);
    REQUIRE_EQ(read_original(out / "v3" / "data.bin"), third);
    const auto repeated = cleanup.path / "repeat.flzip";
    options.worker_count = 2U;
    compress_flzip(roots, repeated, options);
    REQUIRE_EQ(read_original(history), read_original(repeated));
}

// Purpose: Preserve complete ordinary incumbent bytes when unique opaque snapshots offer no real reference gain.
// Inputs: Distinct small arbitrary originals. Outputs: Exact packed+compact fallback, including archive version.
TEST_CASE(flzip_history_exact_fallback) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-fallback")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v1", cleanup.path / "v2"};
    write_snapshot(roots[0], history_source(32768U, 1729U));
    write_snapshot(roots[1], history_source(32768U, 314159U));
    const auto incumbent = cleanup.path / "incumbent.flzip";
    const auto history = cleanup.path / "history.flzip";
    auto options = history_options();
    compress_flzip(roots, incumbent, options);
    options.history = true;
    compress_flzip(roots, history, options);
    REQUIRE_EQ(read_original(incumbent), read_original(history));
    REQUIRE_TRUE(!inspect_flzip(history).flzip->history.has_value());
}

// Purpose: Keep the earlier complete archive when reference savings do not justify a separate wire.
// Inputs: Two exact highly compressible original snapshots. Outputs: Byte-identical small ordinary fallback.
TEST_CASE(flzip_history_small_candidate_fallback) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-small-candidate")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v1", cleanup.path / "v2"};
    const std::string repeated(32768U, 'A');
    for (const auto& root : roots) {
        write_snapshot(root, repeated);
    }
    const auto incumbent = cleanup.path / "incumbent.flzip";
    const auto history = cleanup.path / "history.flzip";
    auto options = history_options();
    const auto baseline = compress_flzip(roots, incumbent, options);
    REQUIRE_TRUE(baseline.output_bytes < 1024U);
    options.history = true;
    compress_flzip(roots, history, options);
    REQUIRE_EQ(read_original(incumbent), read_original(history));
    REQUIRE_TRUE(!inspect_flzip(history).flzip->history.has_value());
}

// Purpose: Preserve an existing final archive when the optional historical candidate phase is cancelled.
// Inputs: Two admitted source roots, prior complete destination bytes and a cancelling observer.
// Outputs: Original destination remains byte-identical and the observer's exception propagates.
TEST_CASE(flzip_history_cancellation_preserves_destination) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-cancel")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v1", cleanup.path / "v2"};
    write_snapshot(roots[0], history_source(32768U, 1729U));
    write_snapshot(roots[1], history_source(32768U, 314159U));
    const auto target = cleanup.path / "history.flzip";
    auto options = history_options();
    compress_flzip(roots, target, options);
    const auto prior = read_original(target);
    options.history = true;
    bool cancelled = false;
    try {
        compress_flzip(roots, target, options, [](const ProgressSnapshot& snapshot) {
            if (snapshot.note == "Evaluating historical originals") {
                throw ArchiveError("history test cancellation");
            }
        });
    } catch (const ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "history test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(read_original(target), prior);
}

// Purpose: Preserve one stateful observer identity throughout history metadata and selected decode.
// Inputs: Independent complete history fixture and mutable observation counter.
// Outputs: Exact selected bytes and strictly increasing observer sequence without copied target state.
TEST_CASE(flzip_history_selected_observer_identity) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-observer")};
    const auto fixture = make_fixture();
    const auto archive = cleanup.path / "history.flzip";
    write_fixture(fixture, archive);
    std::vector<unsigned> observations;
    ProgressCallback observer = [count = 0U, &observations](const ProgressSnapshot&) mutable {
        observations.push_back(++count);
    };
    const ExtractOptions options{.gpu_required = false, .force_cpu = true};
    const auto out = cleanup.path / "out";
    extract_flzip_member(archive, out, "v3/file.bin", options, observer);
    REQUIRE_EQ(read_original(out / "v3" / "file.bin"), fixture.originals[4]);
    REQUIRE_TRUE(observations.size() > 1U);
    for (std::size_t i = 0; i < observations.size(); ++i) {
        REQUIRE_EQ(observations[i], i + 1U);
    }
}

// Purpose: Configure the exact ordinary practical history incumbent.
// Inputs: None. Outputs: Standard CPU streaming deduplication and compact metadata with readback.
CompressOptions practical_history_options() {
    CompressOptions options;
    options.force_cpu = true;
    options.gpu_required = false;
    options.worker_count = 1U;
    options.deduplicate = true;
    options.deduplicate_streaming = true;
    options.compact_index = true;
    options.verify_after_write = true;
    return options;
}

// Purpose: Create a real practical history with the same bounded original-member recipe.
// Inputs: Three related arbitrary-byte originals. Outputs: Smaller verified history and exact selected target.
TEST_CASE(flzip_history_practical_writer) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-practical")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v1", cleanup.path / "v2", cleanup.path / "v3"};
    const auto first = history_source(768U * 1024U, 1729U);
    auto second = first;
    std::fill(second.begin() + 10000, second.begin() + 10256, 'Q');
    auto third = second;
    std::fill(third.begin() + 20000, third.begin() + 20256, 'X');
    write_snapshot(roots[0], first);
    write_snapshot(roots[1], second);
    write_snapshot(roots[2], third);
    const auto incumbent = cleanup.path / "incumbent.flzip";
    const auto history = cleanup.path / "practical.flzip";
    auto options = practical_history_options();
    const auto baseline = compress_flzip(roots, incumbent, options);
    options.history = true;
    options.history_profile = NativeHistoryProfile::Practical;
    const auto result = compress_flzip(roots, history, options);
    REQUIRE_TRUE(result.output_bytes + 1024U < baseline.output_bytes);
    const auto inspected = inspect_flzip(history);
    REQUIRE_EQ(inspected.flzip->wire_version, kFlitzZipHistoryVersion);
    REQUIRE_EQ(inspected.flzip->history->prefix_units, 2U);
    REQUIRE_EQ(inspected.flzip->history->depth_two_units, 1U);
    const auto slabs = read_history_slabs(history);
    REQUIRE_EQ(slabs.size(), 1U);
    REQUIRE_EQ(slabs.front().crc32, crc32(std::as_bytes(std::span(first))));
    const ExtractOptions extract{.gpu_required = false, .force_cpu = true};
    const auto out = cleanup.path / "out";
    extract_flzip_member(history, out, "v3/data.bin", extract);
    REQUIRE_EQ(read_original(out / "v3" / "data.bin"), third);
}

// Purpose: Retain the exact practical ordinary route for opaque and tiny losing candidates.
// Inputs: Distinct opaque originals, then two identical fill originals. Outputs: Exact incumbent bytes in both cases.
TEST_CASE(flzip_history_practical_exact_fallback) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-history-practical-fallback")};
    const std::vector<std::filesystem::path> roots{cleanup.path / "v1", cleanup.path / "v2"};
    const auto incumbent = cleanup.path / "incumbent.flzip";
    const auto history = cleanup.path / "practical.flzip";
    for (const auto repeated : {false, true}) {
        write_snapshot(roots[0], repeated ? std::string(32768U, 'A') : history_source(32768U, 1729U));
        write_snapshot(roots[1], repeated ? std::string(32768U, 'A') : history_source(32768U, 314159U));
        auto options = practical_history_options();
        compress_flzip(roots, incumbent, options);
        options.history = true;
        options.history_profile = NativeHistoryProfile::Practical;
        compress_flzip(roots, history, options);
        REQUIRE_EQ(read_original(incumbent), read_original(history));
        REQUIRE_TRUE(!inspect_flzip(history).flzip->history.has_value());
    }
}

// Purpose: Exercise the public archive registry with its borrowed directory publication context.
// Inputs: Archive and private/direct context, optional selected file, observer. Outputs: Actual native restore stats.
OperationStats restore_context(const std::filesystem::path& archive, const ExtractionDestination& output,
                               std::optional<std::string_view> member = {}, const ProgressCallback& observer = {}) {
    return extract_archive_as(ArchiveFormat::FlitzZip, archive, output.directory,
                              {.native = {.gpu_required = false, .force_cpu = true, .overwrite = output.overwrite},
                               .staging = output.staging,
                               .member = member},
                              observer);
}

// Purpose: Exercise both native wire families using complete staged output and ordinary overwrite semantics.
// Inputs: Exact originals, selected file and existing destination. Outputs: Verified private tree, selected/full
// final files, explicit directory and unrelated original preserved.
void check_staged_restore(const std::filesystem::path& archive, const std::filesystem::path& root,
                          const std::vector<std::pair<std::string, std::string>>& files,
                          std::string_view explicit_directory) {
    const auto destination = root / "full";
    const auto member = files.front().first;
    const auto existing = destination / std::filesystem::path(member).make_preferred();
    std::filesystem::create_directories(existing.parent_path());
    std::ofstream(existing, std::ios::binary) << "previous";
    std::ofstream(destination / "unrelated.txt", std::ios::binary) << "unrelated";
    std::size_t observations = 0;
    extract_with_publication_context(
        {.destination = destination, .overwrite = true, .validate_before_publish = true},
        [&](const ExtractionDestination& output) { restore_context(archive, output); },
        [&](const auto& private_root) {
            ++observations;
            REQUIRE_EQ(read_original(existing), "previous");
            REQUIRE_TRUE(std::filesystem::is_directory(private_root /
                                                       std::filesystem::path(explicit_directory).make_preferred()));
            for (const auto& [name, data] : files) {
                REQUIRE_EQ(read_original(private_root / std::filesystem::path(name).make_preferred()), data);
            }
        });
    REQUIRE_EQ(observations, 1U);
    for (const auto& [name, data] : files) {
        REQUIRE_EQ(read_original(destination / std::filesystem::path(name).make_preferred()), data);
    }
    REQUIRE_EQ(read_original(destination / "unrelated.txt"), "unrelated");
    REQUIRE_TRUE(
        std::filesystem::is_directory(destination / std::filesystem::path(explicit_directory).make_preferred()));

    const auto selected = root / "selected";
    extract_with_publication_context(
        {.destination = selected, .validate_before_publish = true},
        [&](const ExtractionDestination& output) { REQUIRE_EQ(restore_context(archive, output, member).entries, 1U); });
    REQUIRE_EQ(read_original(selected / std::filesystem::path(member).make_preferred()), files.front().second);
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(selected)) {
        count += entry.is_regular_file() ? 1U : 0U;
    }
    REQUIRE_EQ(count, 1U);
}

// Purpose: Cancel a staged native restore after some original bytes were processed.
// Inputs: Complete archive with ordinary files, existing independent output and cancellation observer.
// Outputs: Existing output remains unchanged and unpublished private work is cleaned.
void check_staged_cancellation(const std::filesystem::path& archive, const std::filesystem::path& destination) {
    std::filesystem::create_directories(destination);
    std::ofstream(destination / "keep.txt", std::ios::binary) << "existing";
    bool cancelled = false;
    try {
        extract_with_publication_context(
            {.destination = destination, .overwrite = true, .validate_before_publish = true},
            [&](const ExtractionDestination& output) {
                restore_context(archive, output, {}, [](const ProgressSnapshot& snapshot) {
                    if (snapshot.operation == OperationKind::Extract && snapshot.processed_bytes > 0U) {
                        throw ArchiveError("staged restore test cancellation");
                    }
                });
            });
    } catch (const ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "staged restore test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(read_original(destination / "keep.txt"), "existing");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
}

// Purpose: Restore complete and selected history members through the private-root registry path.
// Inputs: Literal, prefix, duplicate and empty originals. Outputs: Exact full/selected and cancellation contracts.
TEST_CASE(flzip_history_staged_restore) {
    ScopedTestDirectory cleanup{test_temp_dir("history-staged-restore")};
    const auto fixture = make_fixture();
    const auto archive = cleanup.path / "history.flzip";
    write_fixture(fixture, archive);
    std::vector<std::pair<std::string, std::string>> files;
    for (const auto& member : fixture.index.members) {
        if (!member.directory()) {
            files.emplace_back(member.path, fixture.originals[member.unit]);
        }
    }
    const auto two_hop = std::ranges::find_if(files, [](const auto& file) { return file.first == "v3/file.bin"; });
    REQUIRE_TRUE(two_hop != files.end());
    std::rotate(files.begin(), two_hop, std::next(two_hop));
    check_staged_restore(archive, cleanup.path, files, "v1");
    check_staged_cancellation(archive, cleanup.path / "cancelled");
}

// Purpose: Restore complete and selected ordinary packed/native members via the same staged context.
// Inputs: Actual packed/compact archive, ordinary file, empty file and explicit empty directory.
// Outputs: Exact full/selected and cancellation contracts without changing direct archive layout.
TEST_CASE(flzip_ordinary_staged_restore) {
    ScopedTestDirectory cleanup{test_temp_dir("ordinary-staged-restore")};
    const auto source = cleanup.path / "source";
    const auto data = history_source(32768U, 723U);
    write_snapshot(source, data);
    std::filesystem::create_directory(source / "empty-dir");
    std::ofstream(source / "empty", std::ios::binary);
    const auto archive = cleanup.path / "ordinary.flzip";
    compress_flzip({source}, archive, history_options());
    check_staged_restore(archive, cleanup.path, {{"source/data.bin", data}, {"source/empty", ""}}, "source/empty-dir");
    check_staged_cancellation(archive, cleanup.path / "cancelled");
}

// Purpose: Materialize complete and selected originals at extended-length private output paths.
// Inputs: Actual native archive, owned root, exact member key and expected bytes.
// Outputs: Verifies the native staged adapter's pathname and exact private bytes before final directory merge.
void check_long_staged_restore(const std::filesystem::path& archive, std::filesystem::path root,
                               std::string_view member, const std::string& expected) {
    // Keep the private root canonicalizable on development hosts while the actual member crosses MAX_PATH.
    while (root.native().size() < 204U) {
        const auto count = std::min<std::size_t>(64U, 204U - root.native().size());
        root /= std::string(count, 'a');
    }
    create_verified_directories(root);
    const auto relative = std::filesystem::path(member).make_preferred();
    for (const bool selected : {false, true}) {
        const auto destination = root / (selected ? "one" : "full");
        REQUIRE_EQ(inspect_path_object(destination), PathObject::Missing);
        DirectoryPublishTransaction transaction(destination);
        REQUIRE_EQ(inspect_path_object(destination), PathObject::Missing);
        const ExtractionDestination output{.directory = transaction.staging_directory(), .staging = &transaction};
        REQUIRE_TRUE((output.directory / relative).native().size() > 264U);
        {
            const ExtractionFileTransaction path_probe(output, std::string(member));
            REQUIRE_TRUE(path_probe.output_path().native().starts_with(LR"(\\?\)"));
        }
        const auto stats = restore_context(archive, output, selected ? std::optional(member) : std::nullopt);
        if (selected) {
            REQUIRE_EQ(stats.entries, 1U);
        }
        REQUIRE_EQ(read_original(output.directory / relative), expected);
        REQUIRE_EQ(inspect_path_object(destination), PathObject::Missing);
    }
}

// Purpose: Keep the operation-owned output path usable beyond the ordinary Win32 path limit.
// Inputs: Actual ordinary packed archive and independent two-hop native history fixture.
// Outputs: Exact full and selected private staged bytes in both native wire families.
TEST_CASE(flzip_staged_restore_extended_destination) {
    ScopedTestDirectory cleanup{test_temp_dir("native-staged-extended-destination")};
    const auto filename = std::string(64U, 'p') + ".bin";
    const auto source = cleanup.path / filename;
    const auto data = history_source(32768U, 1729U);
    std::ofstream(source, std::ios::binary).write(data.data(), static_cast<std::streamsize>(data.size()));
    const auto ordinary = cleanup.path / "ordinary.flzip";
    compress_flzip({source}, ordinary, history_options());
    check_long_staged_restore(ordinary, cleanup.path / "ordinary-root", filename, data);

    auto fixture = make_fixture();
    const auto history = cleanup.path / "history.flzip";
    const auto member = "v3/" + filename;
    fixture.index.members[4].path = member;
    write_fixture(fixture, history);
    check_long_staged_restore(history, cleanup.path / "history-root", member, fixture.originals[4]);
}

}  // namespace

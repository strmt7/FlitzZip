#include "core/archive.hpp"
#include "core/archive_history_index.hpp"
#include "core/checksum.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"
#include "zstd/zstd_prefix_codec.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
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

}  // namespace

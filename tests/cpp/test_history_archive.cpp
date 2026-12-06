#include "core/archive.hpp"
#include "core/archive_history_index.hpp"
#include "core/checksum.hpp"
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

}  // namespace

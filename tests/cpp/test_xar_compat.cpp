#include "test_compat_fixture.hpp"
#include "test_archive_time.hpp"
#include "test_stream_progress.hpp"
#include "test_util.hpp"

#include "core/archive_format.hpp"
#include "core/archive_inspection.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "xar/xar_adapter.hpp"
#include "xar/xar_checksum.hpp"

#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "miniz.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// Purpose: Append one big-endian unsigned 16-bit field to a byte vector.
// Inputs: `bytes` receives output and `value` is the decoded integer.
// Outputs: Appends two bytes.
void append_be16(std::vector<unsigned char>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
}

// Purpose: Append one big-endian unsigned 32-bit field to a byte vector.
// Inputs: `bytes` receives output and `value` is the decoded integer.
// Outputs: Appends four bytes.
void append_be32(std::vector<unsigned char>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<unsigned char>((value >> 24U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
}

// Purpose: Append one big-endian unsigned 64-bit field to a byte vector.
// Inputs: `bytes` receives output and `value` is the decoded integer.
// Outputs: Appends eight bytes.
void append_be64(std::vector<unsigned char>& bytes, std::uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        bytes.push_back(static_cast<unsigned char>((value >> static_cast<unsigned int>(shift)) & 0xFFU));
    }
}

// Purpose: Compress a small fixture buffer with the zlib wrapper used by XAR.
// Inputs: `text` is the source payload.
// Outputs: Returns a zlib-compressed byte buffer.
std::vector<unsigned char> zlib_compress(std::string_view text) {
    auto capacity = mz_compressBound(static_cast<mz_ulong>(text.size()));
    std::vector<unsigned char> output(static_cast<std::size_t>(capacity));
    auto output_size = capacity;
    const auto status = mz_compress2(output.data(), &output_size, reinterpret_cast<const unsigned char*>(text.data()),
                                     static_cast<mz_ulong>(text.size()), MZ_BEST_COMPRESSION);
    REQUIRE_EQ(status, MZ_OK);
    output.resize(static_cast<std::size_t>(output_size));
    return output;
}

void write_xar_encoded_fixture(const std::filesystem::path& archive, std::span<const unsigned char> compressed_toc,
                               std::uint64_t toc_size, std::span<const unsigned char> heap,
                               std::uint32_t checksum_algorithm) {
    std::vector<unsigned char> bytes;
    bytes.reserve(28U + compressed_toc.size() + heap.size());
    append_be32(bytes, 0x78617221U);
    append_be16(bytes, 28U);
    append_be16(bytes, 1U);
    append_be64(bytes, static_cast<std::uint64_t>(compressed_toc.size()));
    append_be64(bytes, toc_size);
    append_be32(bytes, checksum_algorithm);
    bytes.insert(bytes.end(), compressed_toc.begin(), compressed_toc.end());
    bytes.insert(bytes.end(), heap.begin(), heap.end());

    std::ofstream output(archive, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// Assemble a complete archive using the fixture's XML and heap.
void write_xar_fixture(const std::filesystem::path& archive, const std::string& toc,
                       std::span<const unsigned char> heap, std::uint32_t checksum_algorithm = 0U) {
    const auto compressed_toc = zlib_compress(toc);
    write_xar_encoded_fixture(archive, compressed_toc, toc.size(), heap, checksum_algorithm);
}

// Purpose: Create a nested XAR fixture with one directory and one file.
// Inputs: `archive` is the destination and `payload` is the regular-file text.
// Outputs: Writes a zlib-compressed XAR with stored length and decoded size in their standard fields.
void write_nested_xar_fixture(const std::filesystem::path& archive, std::string_view payload) {
    const auto compressed_payload = zlib_compress(payload);
    const std::string toc = "<?xml version=\"1.0\"?>"
                            "<xar><toc>"
                            "<file id=\"1\"><name>subdir</name><type>directory</type>"
                            "<file id=\"2\"><name>hello.txt</name><type>file</type>"
                            "<data><length>" +
                            std::to_string(compressed_payload.size()) +
                            "</length>"
                            "<offset>0</offset>"
                            "<size>" +
                            std::to_string(payload.size()) +
                            "</size>"
                            "<encoding style=\"application/x-gzip\"/>"
                            "</data></file>"
                            "</file>"
                            "</toc></xar>";
    write_xar_fixture(archive, toc, compressed_payload);
}

// Purpose: Read a full text file for extraction assertions.
// Inputs: `path` is the extracted file path.
// Outputs: Returns its full binary text payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Count regular files below a directory for no-output assertions.
// Inputs: `root` is the directory to inspect.
// Outputs: Returns zero for missing roots or the number of regular files.
std::uint64_t count_regular_files(const std::filesystem::path& root) {
    if (!std::filesystem::exists(root)) {
        return 0;
    }
    std::uint64_t count = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) {
            ++count;
        }
    }
    return count;
}

}  // namespace

namespace {

// Purpose: Build an independently specified one-byte stored XAR entry for parser boundary tests.
// Inputs: XML filename text and optional raw data fields. Outputs: A complete file element, not an archive.
std::string
stored_xar_entry(std::string_view name,
                 std::string_view data =
                     "<length>1</length><offset>0</offset><size>1</size><encoding style='application/octet-stream'/>") {
    return "<file><name>" + std::string(name) + "</name><type>file</type><data>" + std::string(data) + "</data></file>";
}

void write_xar_progress_fixture(const std::filesystem::path& archive, std::string_view payload, bool compressed) {
    const auto encoded = compressed ? zlib_compress(payload) : std::vector<unsigned char>{};
    const auto stored = std::span(reinterpret_cast<const unsigned char*>(payload.data()), payload.size());
    const auto heap = compressed ? std::span<const unsigned char>(encoded) : stored;
    const auto style = compressed ? "application/x-gzip" : "application/octet-stream";
    const auto data = "<length>" + std::to_string(heap.size()) + "</length><offset>0</offset><size>" +
                      std::to_string(payload.size()) + "</size><encoding style='" + style + "'/>";
    write_xar_fixture(archive, "<xar><toc>" + stored_xar_entry("payload.bin", data) + "</toc></xar>", heap);
}

// Purpose: Require malformed metadata to fail before modifying an existing destination.
// Inputs: Bounded XML TOC, owned paths and optional expected error text. Outputs: Rejection and unchanged sentinel
// bytes.
void require_xar_metadata_rejected(const std::filesystem::path& archive, const std::filesystem::path& destination,
                                   const std::string& toc, std::string_view expected_error = {}) {
    const std::array<unsigned char, 1> heap{'z'};
    write_xar_fixture(archive, toc, heap);
    std::filesystem::create_directories(destination);
    const auto sentinel = destination / "existing.txt";
    {
        std::ofstream output(sentinel);
        output << "retain";
    }
    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, destination, false);
    } catch (const flitzzip::Error& error) {
        if (!expected_error.empty() && std::string_view(error.what()).find(expected_error) == std::string_view::npos) {
            throw std::runtime_error("XAR metadata expected " + std::string(expected_error) + "; received " +
                                     error.what());
        }
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(destination), 1U);
    REQUIRE_EQ(read_text_file(sentinel), "retain");
}

}  // namespace

// Purpose: Verify that XAR UTC dates survive both publication modes.
// Inputs: Independent XML with a pre-epoch file date, a future directory date and a file without a date.
// Outputs: Preserves exact member times and payloads and uses the filesystem time for the undated member.
TEST_CASE(xar_restore_preserves_explicit_utc_modification_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("xar-utc-times");
    const auto archive = root / "input.xar";
    const std::string toc = "<xar><toc><file><name>tree</name><type>directory</type><mtime>2042-01-01T19:04:06Z</mtime>"
                            "<file><name>early.txt</name><type>file</type><mtime>1969-12-31T23:59:43Z</mtime>"
                            "<data><length>1</length><offset>0</offset><size>1</size></data></file>"
                            "<file><name>unset.txt</name><type>file</type>"
                            "<data><length>1</length><offset>1</offset><size>1</size></data></file></file></toc></xar>";
    const std::array<unsigned char, 2> heap{'a', 'b'};
    write_xar_fixture(archive, toc, heap);
    const auto expected = [](std::int64_t time) { return flitzzip_test::filesystem_time(sys_seconds{seconds{time}}); };
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                   [&](const flitzzip::ExtractionDestination& target) {
                                                       (void)flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Xar,
                                                                                          archive, target.directory,
                                                                                          {.staging = target.staging});
                                                   });
        REQUIRE_EQ(std::filesystem::last_write_time(output / "tree"), expected(2272215846));
        REQUIRE_EQ(std::filesystem::last_write_time(output / "tree" / "early.txt"), expected(-17));
        REQUIRE_TRUE(std::filesystem::last_write_time(output / "tree" / "unset.txt") > expected(0));
        REQUIRE_EQ(read_text_file(output / "tree" / "early.txt"), "a");
        REQUIRE_EQ(read_text_file(output / "tree" / "unset.txt"), "b");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Reject malformed entities and forbidden Unicode scalars before any filesystem publication.
// Inputs: Empty, overflow, surrogate, out-of-range, unknown and unterminated XML references.
// Outputs: All invalid references reject while preserving existing files.
TEST_CASE(xar_invalid_xml_entities_do_not_publish) {
    const auto root = test_temp_dir("xar-entity-rejection");
    for (const auto name : {"&#x;", "&#xD800;", "&#xDFFF;", "&#x110000;", "&#4294967296;", "&#-1;", "&#12q;",
                            "&unknown;", "&amp", "&#0;", "&#47;", "&#92;"}) {
        require_xar_metadata_rejected(root / "input.xar", root / "output",
                                      "<xar><toc>" + stored_xar_entry(name) + "</toc></xar>");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Validate independent two-, three- and four-byte Unicode decoding and numeric XML field normalization.
// Inputs: Known scalar references and whitespace-wrapped decimal payload metadata. Outputs: Exact names and bytes.
TEST_CASE(xar_numeric_entities_preserve_unicode_scalar_widths) {
    const auto root = test_temp_dir("xar-entity-widths");
    const std::array<std::string_view, 3> names{"&#162;.txt", "&#x20AC;.txt", "&#x1F680;.txt"};
    const std::array<std::filesystem::path, 3> expected{u8"\u00a2.txt", u8"\u20ac.txt", u8"\U0001f680.txt"};
    const std::array<unsigned char, 1> heap{'z'};
    const std::string fields = "<length> 1 </length><offset>\t0\n</offset><size> 1 </size>"
                               "<encoding ignored='metadata' style = 'application/octet-stream'/>";
    for (std::size_t index = 0; index < names.size(); ++index) {
        const auto destination = root / std::to_string(index);
        write_xar_fixture(root / "input.xar", "<xar><toc>" + stored_xar_entry(names[index], fields) + "</toc></xar>",
                          heap);
        (void)flitzzip::extract_xar(root / "input.xar", destination, false);
        REQUIRE_EQ(count_regular_files(destination), 1U);
        REQUIRE_EQ(read_text_file(destination / expected[index]), "z");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Preserve significant filename whitespace independently from numeric/type field formatting.
// Inputs: Literal/entity leading spaces and XML punctuation in valid Windows names.
// Outputs: Exact names and bytes are restored without silently creating trimmed aliases.
TEST_CASE(xar_filename_text_preserves_whitespace_and_entities) {
    const auto root = test_temp_dir("xar-filename-text");
    const std::array<std::pair<std::string_view, std::string_view>, 4> names{
        {{" leading.txt", " leading.txt"},
         {"&#32;leading.txt", " leading.txt"},
         {"two words.txt", "two words.txt"},
         {"rock&apos;n&amp;roll.txt", "rock'n&roll.txt"}}};
    const std::array<unsigned char, 1> heap{'z'};
    for (std::size_t index = 0; index < names.size(); ++index) {
        const auto destination = root / std::to_string(index);
        const auto& [xml_name, expected_name] = names[index];
        write_xar_fixture(root / "input.xar", "<xar><toc>" + stored_xar_entry(xml_name) + "</toc></xar>", heap);
        (void)flitzzip::extract_xar(root / "input.xar", destination, false);
        REQUIRE_EQ(count_regular_files(destination), 1U);
        REQUIRE_EQ(read_text_file(destination / expected_name), "z");
        REQUIRE_EQ(std::filesystem::directory_iterator(destination)->path().filename().string(), expected_name);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Refuse selected materialization aliases without altering logical XAR member names.
// Inputs: Independent stored-file and implicit-directory alias XML, including an escaped leading space.
// Outputs: Verification/inspection retain both payloads; direct and staged extraction preserve the sentinel.
TEST_CASE(xar_materialization_alias_pairs_do_not_publish_or_change_inventory) {
    const auto root = test_temp_dir("xar-materialization-aliases");
    const std::string second_fields = "<length>1</length><offset>1</offset><size>1</size>";
    const std::array<std::string, 2> toc{"<xar><toc>" + stored_xar_entry("plain.txt") +
                                             stored_xar_entry("&#32;plain.txt", second_fields) + "</toc></xar>",
                                         "<xar><toc><file><name>dir</name><type>directory</type>" +
                                             stored_xar_entry("a.txt") +
                                             "</file><file><name> dir</name><type>directory</type>" +
                                             stored_xar_entry("b.txt", second_fields) + "</file></toc></xar>"};
    const std::array<std::vector<std::string>, 2> expected{
        {{"plain.txt", " plain.txt"}, {"dir", "dir/a.txt", " dir", " dir/b.txt"}}};
    const std::array<unsigned char, 2> heap{'a', 'b'};
    for (std::size_t index = 0; index < toc.size(); ++index) {
        const auto archive = root / "input.xar";
        write_xar_fixture(archive, toc[index], heap);
        const auto inventory = flitzzip::inspect_xar(archive);
        std::vector<std::string> actual;
        for (const auto& member : inventory.members) {
            actual.push_back(member.path);
        }
        auto wanted = expected[index];
        std::sort(actual.begin(), actual.end());
        std::sort(wanted.begin(), wanted.end());
        REQUIRE_EQ(actual, wanted);
        REQUIRE_EQ(flitzzip::verify_xar(archive).output_bytes, 2U);
        for (const bool staged : {false, true}) {
            const auto destination = root / (std::to_string(index) + (staged ? "-staged" : "-direct"));
            std::filesystem::create_directories(destination);
            const auto sentinel = destination / "existing.txt";
            std::ofstream(sentinel) << "retain";
            bool alias = false;
            try {
                flitzzip::extract_with_publication_context(
                    {.destination = destination, .validate_before_publish = staged},
                    [&](const flitzzip::ExtractionDestination& target) {
                        (void)flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Xar, archive, target.directory,
                                                           {.staging = target.staging});
                    });
            } catch (const flitzzip::SecurityError& error) {
                alias = std::string_view(error.what()).find("ambiguous Windows leading-space aliases") !=
                        std::string_view::npos;
            }
            REQUIRE_TRUE(alias);
            REQUIRE_EQ(read_text_file(sentinel), "retain");
            REQUIRE_EQ(
                std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
                1);
            REQUIRE_EQ(std::filesystem::directory_iterator(destination)->path(), sentinel);
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Apply the same Windows name policy to literal and XML-escaped whitespace and reserved characters.
// Inputs: Trailing spaces, control characters and punctuation that cannot name a safe Windows file.
// Outputs: Every representation rejects before altering the destination sentinel or creating a normalized alias.
TEST_CASE(xar_filename_whitespace_cannot_bypass_path_validation) {
    const auto root = test_temp_dir("xar-filename-policy");
    for (const auto name : {"unsafe.txt ", "unsafe.txt&#32;", "\tunsafe.txt", "unsafe.txt\t", "\nunsafe.txt",
                            "unsafe.txt\n", "\runsafe.txt", "unsafe.txt\r", "&#9;unsafe.txt", "unsafe.txt&#13;",
                            "&lt;unsafe.txt", "&gt;unsafe.txt", "&quot;unsafe.txt", " &#32; "}) {
        require_xar_metadata_rejected(root / "input.xar", root / "output",
                                      "<xar><toc>" + stored_xar_entry(name) + "</toc></xar>");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Reject ambiguous metadata and hostile byte ranges rather than selecting a convenient field value.
// Inputs: Duplicate/missing fields, decimal overflow, impossible heap extents and malformed encoding attributes.
// Outputs: Every invalid record fails without replacing a sentinel destination file.
TEST_CASE(xar_data_fields_are_unique_and_range_checked) {
    const auto root = test_temp_dir("xar-data-fields");
    const std::string base = "<length>1</length><offset>0</offset><size>1</size>";
    const std::array<std::string, 12> fields{
        base + "<offset>0</offset>",
        base + "<length>1</length>",
        base + "<size>1</size>",
        "<length>1</length><offset>0</offset>",
        "<length>1</length><offset>18446744073709551616</offset><size>1</size>",
        "<length>1</length><offset>18446744073709551615</offset><size>1</size>",
        "<length>1</length><offset>-1</offset><size>1</size>",
        "<length>1</length><offset>0x0</offset><size>1</size>",
        "<length>2</length><offset>0</offset><size>2</size>",
        "<length>1</length><offset>0</offset><size>2</size>",
        base + "<encoding style=unquoted/>",
        base + "<encoding style='application/octet-stream'/><encoding style='application/zlib'/>"};
    for (const auto& data : fields) {
        require_xar_metadata_rejected(root / "input.xar", root / "output",
                                      "<xar><toc>" + stored_xar_entry("payload", data) + "</toc></xar>");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Refuse more than one payload container for the same file before any destination write.
// Inputs: Split, empty and duplicate data containers, plus one valid stored byte.
// Outputs: Ambiguous containers reject; one complete container still extracts exactly the declared byte.
TEST_CASE(xar_data_container_is_unique_before_extraction) {
    const auto root = test_temp_dir("xar-data-container");
    const std::string file = "<file><name>payload</name><type>file</type>";
    const std::string complete = "<data><length>1</length><offset>0</offset><size>1</size></data>";
    const std::array<std::string, 5> ambiguous{
        "<data><offset>0</offset></data><data><length>1</length><size>1</size></data>",
        "<data><length>1</length></data><data><offset>0</offset><size>1</size></data>",
        "<data/>" + complete,
        complete + "<data/>",
        complete + complete,
    };
    for (const auto& data : ambiguous) {
        require_xar_metadata_rejected(root / "input.xar", root / "output",
                                      "<xar><toc>" + file + data + "</file></toc></xar>", "duplicate data metadata");
    }
    const auto valid = root / "valid.xar";
    const auto destination = root / "valid-output";
    const std::array<unsigned char, 1> heap{'z'};
    write_xar_fixture(valid, "<xar><toc>" + file + complete + "</file></toc></xar>", heap);
    REQUIRE_EQ(flitzzip::verify_xar(valid).output_bytes, 1U);
    REQUIRE_EQ(flitzzip::extract_xar(valid, destination, false).output_bytes, 1U);
    REQUIRE_EQ(read_text_file(destination / "payload"), std::string("z"));
    std::filesystem::remove_all(root);
}

// Purpose: Reject structurally invalid TOCs before exposing any of their entries.
// Inputs: Truncated/mismatched tags, misplaced data, invalid file nesting and missing/duplicate identity metadata.
// Outputs: Every invalid tree fails without changing existing destination bytes.
TEST_CASE(xar_xml_structure_is_validated_before_extraction) {
    const auto root = test_temp_dir("xar-xml-structure");
    const std::array<std::string, 10> entries{"<file/>",
                                              "<data/>",
                                              "<file><name>a</name><type>directory</type></wrong>",
                                              "<file><name>a</name><type>directory</type>",
                                              "<file><name>a</name><name>b</name><type>directory</type></file>",
                                              "<file><name>a</name><type>directory</type><type>file</type></file>",
                                              "<file><type>directory</type></file>",
                                              "<file><name>a</name></file>",
                                              "<file><name>a</name><type>file</type>" + stored_xar_entry("child") +
                                                  "</file>",
                                              "<file><name>a</name><type>socket</type></file>"};
    for (const auto& entry : entries) {
        require_xar_metadata_rejected(root / "input.xar", root / "output", "<xar><toc>" + entry + "</toc></xar>");
    }
    require_xar_metadata_rejected(root / "input.xar", root / "output", "<xar><toc><file");
    std::filesystem::remove_all(root);
}

// Purpose: Exercise XML tokenizer boundaries independently from payload decompression and filesystem publication.
// Inputs: Empty/malformed tags, unterminated attributes, declarations, empty documents, oversized names and totals.
// Outputs: Rejects every hostile grammar/resource case while preserving the destination sentinel.
TEST_CASE(xar_xml_tokenizer_and_resource_boundaries_fail_closed) {
    const auto root = test_temp_dir("xar-xml-tokenizer-boundaries");
    const auto archive = root / "input.xar";
    const auto output = root / "output";
    const std::string prefix = "<xar><toc>";
    const std::string suffix = "</toc></xar>";
    const std::string data = "<length>1</length><offset>0</offset><size>1</size>";

    const std::vector<std::string> invalid{
        prefix + "</>" + suffix,
        prefix + "</ />" + suffix,
        prefix + "<>" + suffix,
        "<!DOCTYPE xar>" + prefix + stored_xar_entry("file.txt") + suffix,
        prefix + suffix,
        prefix + "</file>" + suffix,
        prefix + stored_xar_entry("a//b") + suffix,
        prefix + stored_xar_entry(std::string(flitzzip::kMaxArchivePathComponentBytes + 1U, 'a')) + suffix,
        prefix + stored_xar_entry("file.txt", data + "<encoding style='application/octet-stream/>") + suffix,
        prefix +
            stored_xar_entry("file.txt", "<length>1</length><offset>0</offset><size>" +
                                             std::to_string(flitzzip::kMaxPipelineMemoryBytes + 1U) + "</size>") +
            suffix,
    };
    for (const auto& toc : invalid) {
        require_xar_metadata_rejected(archive, output, toc);
    }

    std::string nested = prefix;
    constexpr std::size_t component_bytes = 1000U;
    const auto components = static_cast<std::size_t>(flitzzip::kMaxArchivePathBytes / component_bytes) + 2U;
    for (std::size_t index = 0; index < components; ++index) {
        nested += "<file><name>" + std::string(component_bytes, static_cast<char>('a' + (index % 26U))) +
                  "</name><type>directory</type>";
    }
    for (std::size_t index = 0; index < components; ++index) {
        nested += "</file>";
    }
    nested += suffix;
    require_xar_metadata_rejected(archive, output, nested);
    std::filesystem::remove_all(root);
}

// Purpose: Qualify XML depth and token-byte limits with valid controls at their exact inclusive boundaries.
// Inputs: Independent XML metadata around a stored byte; no large payload or excessive filesystem work.
// Outputs: Boundary documents restore exact bytes; excessive or structurally incomplete metadata preserves a sentinel.
TEST_CASE(xar_xml_depth_and_token_extents_match_contract) {
    const auto root = test_temp_dir("xar-xml-exact-boundaries");
    const auto archive = root / "input.xar";
    const auto entry = stored_xar_entry("file.txt");
    const std::array<unsigned char, 1> heap{'z'};
    constexpr std::size_t max_xml_depth = flitzzip::kMaxArchivePathComponents + 32U;
    constexpr std::size_t max_tag_bytes = 1024U;
    // Purpose: Frame unknown metadata at a chosen stack depth. Inputs: Nested meta count. Outputs: Complete XML.
    const auto nested = [&](std::size_t count) {
        std::string xml = "<xar><toc>";
        for (std::size_t index = 0; index < count; ++index) {
            xml += "<meta>";
        }
        for (std::size_t index = 0; index < count; ++index) {
            xml += "</meta>";
        }
        return xml + entry + "</toc></xar>";
    };
    // Purpose: Build a well-formed token with an exact raw byte extent. Inputs: Tag bytes. Outputs: Complete XML.
    const auto token = [&](std::size_t bytes) {
        const std::string prefix = "meta a='";
        REQUIRE_TRUE(bytes > prefix.size());
        return "<xar><toc><" + prefix + std::string(bytes - prefix.size() - 1U, 'x') + "'></meta>" + entry +
               "</toc></xar>";
    };
    const std::array<std::string, 4> valid{nested(max_xml_depth - 3U), nested(max_xml_depth - 2U),
                                           token(max_tag_bytes - 1U), token(max_tag_bytes)};
    for (std::size_t index = 0; index < valid.size(); ++index) {
        write_xar_fixture(archive, valid[index], heap);
        const auto destination = root / ("valid-" + std::to_string(index));
        const auto stats = flitzzip::extract_xar(archive, destination, false);
        REQUIRE_EQ(stats.entries, 1U);
        REQUIRE_EQ(stats.output_bytes, 1U);
        REQUIRE_EQ(count_regular_files(destination), 1U);
        REQUIRE_EQ(read_text_file(destination / "file.txt"), "z");
    }
    const std::pair<std::string, std::string_view> invalid[] = {
        {nested(max_xml_depth - 1U), "XAR XML nesting exceeds FlitzZip limits"},
        {token(max_tag_bytes + 1U), "XAR TOC XML element exceeds FlitzZip metadata limits"},
        {"<xar><toc><meta><xar/></meta></toc></xar>", "XAR root and toc elements cannot be nested or repeated"},
        {"<xar><toc><meta><toc/></meta></toc></xar>", "XAR root and toc elements cannot be nested or repeated"},
        {"<xar><toc><meta>", "XAR TOC ended with unclosed XML elements"},
        {"<?xml version='1.0'?>", "XAR TOC is missing its xar/toc document structure"},
        {"<xar><toc>" + stored_xar_entry("") + "</toc></xar>", "XAR file entry is missing a name"},
    };
    for (const auto& [toc, diagnostic] : invalid) {
        require_xar_metadata_rejected(archive, root / "rejected", toc, diagnostic);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Accept XML trailing whitespace and encoding attributes without a style while retaining exact bytes.
// Inputs: A complete stored entry followed by XML whitespace and an unrelated encoding attribute.
// Outputs: Exercises absent-attribute and terminal-text paths without relaxing document structure validation.
TEST_CASE(xar_terminal_whitespace_and_absent_encoding_style_extract) {
    const auto root = test_temp_dir("xar-terminal-text");
    const auto archive = root / "input.xar";
    const std::array<unsigned char, 1> heap{'z'};
    const auto data = "<length>1</length><offset>0</offset><size>1</size><encoding other='metadata'/>";
    write_xar_fixture(archive, "<xar><toc>" + stored_xar_entry("file.txt", data) + "</toc></xar> \r\n\t", heap);
    const auto stats = flitzzip::extract_xar(archive, root / "output", false);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(read_text_file(root / "output" / "file.txt"), "z");
    std::filesystem::remove_all(root);
}

// Purpose: Reject files/fields outside their canonical XAR owners and any non-whitespace bytes outside the root.
// Inputs: Wrong/duplicate roots, misplaced TOCs and file/data scalar fields, plus trailing character data.
// Outputs: Every structurally ambiguous document fails before changing the destination.
TEST_CASE(xar_document_hierarchy_rejects_ambiguous_metadata) {
    const auto root = test_temp_dir("xar-document-hierarchy");
    const auto entry = stored_xar_entry("file.txt");
    const std::vector<std::string> invalid{
        entry,
        "<toc>" + entry + "</toc>",
        "<xar>" + entry + "</xar>",
        "<xar><toc>" + entry + "</toc><toc></toc></xar>",
        "<xar><toc>" + entry + "</toc></xar><xar><toc></toc></xar>",
        "<xar><toc><meta>" + entry + "</meta></toc></xar>",
        "<xar><toc><name>file.txt</name>" + entry + "</toc></xar>",
        "<xar><toc><file><name>file.txt</name><type>file</type><meta><data/></meta></file></toc></xar>",
        "<xar><toc><file><name>file.txt</name><type>file</type><offset>0</offset></file></toc></xar>",
        "<xar><toc>" + entry + "</toc></xar>trailing",
    };
    for (const auto& toc : invalid) {
        require_xar_metadata_rejected(root / "input.xar", root / "output", toc);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify native `.xar` extraction reads a nested zlib-compressed payload.
// Inputs: A handcrafted XAR archive with `subdir/hello.txt`.
// Outputs: Throws if detection, extraction stats, or payload bytes regress.
TEST_CASE(xar_extraction_reads_nested_zlib_payload) {
    const auto root = test_temp_dir("xar-basic");
    const auto archive = root / "sample.xar";
    write_nested_xar_fixture(archive, "hello xar\n");

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Xar);
    const auto info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Xar);
    REQUIRE_TRUE(!info.can_create);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(info.bundled_native);
    REQUIRE_TRUE(!info.gpu_native);

    const auto inventory = flitzzip::inspect_xar(archive);
    REQUIRE_EQ(inventory.archive_bytes, std::filesystem::file_size(archive));
    REQUIRE_EQ(inventory.declared_output_bytes, 10U);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.members[0].path, "subdir/hello.txt");
    REQUIRE_EQ(inventory.members[0].size, 10U);
    REQUIRE_EQ(inventory.members[1].path, "subdir");
    REQUIRE_TRUE(inventory.members[1].directory);
    REQUIRE_TRUE(!inventory.compression_stream_validated);

    const auto output = root / "out";
    const auto stats = flitzzip::extract_xar(archive, output, false);
    REQUIRE_EQ(stats.entries, static_cast<std::uint64_t>(2));
    REQUIRE_EQ(stats.output_bytes, static_cast<std::uint64_t>(std::string_view("hello xar\n").size()));
    REQUIRE_TRUE(!stats.gpu_used);
    REQUIRE_EQ(read_text_file(output / "subdir" / "hello.txt"), "hello xar\n");
    flitzzip_test::export_compat_fixture(archive, output);
}

// Purpose: Reject the formerly accepted, nonstandard reversal of XAR stored and decoded extents.
// Inputs: A valid zlib payload whose length and size metadata are deliberately reversed and materially different.
// Outputs: Requires ArchiveError before publishing files; never guesses an alternate metadata interpretation.
TEST_CASE(xar_extraction_rejects_reversed_payload_extents) {
    const auto root = test_temp_dir("xar-reversed-extents");
    const auto archive = root / "reversed.xar";
    const std::string payload(128U * 1024U, 'x');
    const auto compressed = zlib_compress(payload);
    REQUIRE_TRUE(compressed.size() < payload.size());
    const std::string toc = "<xar><toc><file id=\"1\"><name>payload.txt</name><type>file</type>"
                            "<data><length>" +
                            std::to_string(payload.size()) + "</length><offset>0</offset><size>" +
                            std::to_string(compressed.size()) +
                            "</size><encoding style=\"application/x-gzip\"/></data></file></toc></xar>";
    write_xar_fixture(archive, toc, compressed);
    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, root / "out", false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), 0U);
}

// Purpose: Preserve XML UTF-8 and character-reference names through extraction and replacement.
// Inputs: Stored and zlib fixtures mix raw UTF-8 with numeric and named XML entities.
// Outputs: Checks Unicode filesystem paths, exact content, and unchanged overwrite semantics.
TEST_CASE(xar_unicode_names_extract_and_overwrite) {
    const auto root = test_temp_dir("xar-unicode") / L"\u65e5\u672c";
    std::filesystem::create_directories(root);
    const std::string payload = "xar unicode payload\n";
    for (const bool compressed : {false, true}) {
        const auto archive = root / (compressed ? L"compressed-\u03a9.xar" : L"stored-\u03a9.xar");
        const auto output = root / (compressed ? L"compressed-\u00e9" : L"stored-\u00e9");
        const auto relative = std::filesystem::path(L"caf\u00e9") / L"\u65e5\u672c-\U0001f680&.txt";
        const auto heap =
            compressed ? zlib_compress(payload) : std::vector<unsigned char>(payload.begin(), payload.end());
        const std::string toc = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><xar><toc>"
                                "<file id=\"1\"><name>caf\xC3\xA9</name><type>directory</type>"
                                "<file id=\"2\"><name>&#26085;&#x672C;-&#x1F680;&amp;.txt</name><type>file</type>"
                                "<data><length>" +
                                std::to_string(heap.size()) + "</length><offset>0</offset><size>" +
                                std::to_string(payload.size()) + "</size><encoding style=\"" +
                                (compressed ? "application/x-gzip" : "application/octet-stream") +
                                "\"/></data></file></file></toc></xar>";
        write_xar_fixture(archive, toc, heap);
        const auto stats = flitzzip::extract_xar(archive, output, false);
        REQUIRE_EQ(stats.entries, 2U);
        REQUIRE_EQ(stats.output_bytes, payload.size());
        REQUIRE_EQ(read_text_file(output / relative), payload);
        REQUIRE_EQ(count_regular_files(output), 1U);
        std::ofstream(output / relative, std::ios::binary | std::ios::trunc) << "old";
        bool refused = false;
        try {
            (void)flitzzip::extract_xar(archive, output, false);
        } catch (const flitzzip::SecurityError&) {
            refused = true;
        }
        REQUIRE_TRUE(refused);
        REQUIRE_EQ(read_text_file(output / relative), "old");
        (void)flitzzip::extract_xar(archive, output, true);
        REQUIRE_EQ(read_text_file(output / relative), payload);
        if (compressed) {
            flitzzip_test::export_compat_fixture(archive, output);
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify XAR extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A nested XAR member and a preexisting destination file of the same name.
// Outputs: Throws `SecurityError` and preserves the original file.
TEST_CASE(xar_extraction_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("xar-overwrite");
    const auto archive = root / "sample.xar";
    write_nested_xar_fixture(archive, "hello xar\n");
    const auto output = root / "out";
    std::filesystem::create_directories(output / "subdir");
    std::ofstream(output / "subdir" / "hello.txt") << "old";

    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "subdir" / "hello.txt"), "old");
}

// Purpose: Verify parent-directory XAR paths are rejected before output publication.
// Inputs: A XAR TOC containing `../escape.txt`.
// Outputs: Throws `SecurityError` and produces no extracted files.
TEST_CASE(xar_extraction_rejects_parent_directory_paths) {
    const auto root = test_temp_dir("xar-dotdot");
    const auto archive = root / "dotdot.xar";
    const std::string payload = "bad\n";
    const auto compressed_payload = zlib_compress(payload);
    const std::string toc = "<xar><toc><file id=\"1\"><name>../escape.txt</name><type>file</type>"
                            "<data><length>" +
                            std::to_string(compressed_payload.size()) +
                            "</length><offset>0</offset>"
                            "<size>" +
                            std::to_string(payload.size()) +
                            "</size>"
                            "<encoding style=\"application/x-gzip\"/></data></file></toc></xar>";
    write_xar_fixture(archive, toc, compressed_payload);

    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, root / "out", false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
    REQUIRE_TRUE(!std::filesystem::exists(root / "escape.txt"));
}

// Purpose: Verify XAR symbolic links are rejected instead of materialized.
// Inputs: A XAR TOC entry with type `symlink`.
// Outputs: Throws `SecurityError` and creates no output files.
TEST_CASE(xar_extraction_rejects_symbolic_links) {
    const auto root = test_temp_dir("xar-symlink");
    const auto archive = root / "symlink.xar";
    const std::string toc = "<xar><toc><file id=\"1\"><name>link.txt</name><type>symlink</type></file></toc></xar>";
    const std::array<unsigned char, 1> empty_heap{0};
    write_xar_fixture(archive, toc, std::span<const unsigned char>(empty_heap.data(), 0));

    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, root / "out", false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify unsupported XAR heap encodings fail closed.
// Inputs: A XAR file entry declaring Bzip2 payload encoding.
// Outputs: Throws `ArchiveError` before output publication.
TEST_CASE(xar_extraction_rejects_unsupported_encoding) {
    const auto root = test_temp_dir("xar-unsupported-encoding");
    const auto archive = root / "unsupported.xar";
    const std::string payload = "plain";
    const std::string toc = "<xar><toc><file id=\"1\"><name>payload.txt</name><type>file</type>"
                            "<data><length>" +
                            std::to_string(payload.size()) +
                            "</length><offset>0</offset>"
                            "<size>" +
                            std::to_string(payload.size()) +
                            "</size>"
                            "<encoding style=\"application/x-bzip2\"/></data></file></toc></xar>";
    write_xar_fixture(
        archive, toc,
        std::span<const unsigned char>(reinterpret_cast<const unsigned char*>(payload.data()), payload.size()));

    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, root / "out", false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// The exact legacy table is a format contract, not an authenticity policy.
TEST_CASE(xar_checksum_algorithm_table_rejects_invalid_internal_identifiers) {
    using flitzzip::xar_detail::checksum_info;
    using flitzzip::xar_detail::ChecksumAlgorithm;
    constexpr std::array<std::size_t, 5> sizes{0U, 20U, 16U, 32U, 64U};
    constexpr std::array<std::string_view, 5> names{"none", "SHA-1", "MD5", "SHA-256", "SHA-512"};
    for (std::uint32_t index = 0; index < sizes.size(); ++index) {
        const auto& info = checksum_info(static_cast<ChecksumAlgorithm>(index));
        REQUIRE_EQ(info.size, sizes[index]);
        REQUIRE_EQ(info.name, names[index]);
    }
    for (const auto invalid : {std::uint32_t{5}, std::numeric_limits<std::uint32_t>::max()}) {
        bool rejected = false;
        try {
            (void)checksum_info(static_cast<ChecksumAlgorithm>(invalid));
        } catch (const flitzzip::ArchiveError& error) {
            rejected = std::string_view(error.what()) == "unsupported XAR checksum algorithm identifier";
        }
        REQUIRE_TRUE(rejected);
    }
}

// Purpose: Verify XAR archives declaring an unsupported TOC checksum mode fail closed.
// Inputs: A valid XAR body whose header declares an unassigned TOC checksum mode.
// Outputs: Throws `ArchiveError` before parsing or extracting archive entries.
TEST_CASE(xar_extraction_rejects_unverified_toc_checksum_algorithm) {
    const auto root = test_temp_dir("xar-toc-checksum");
    const auto archive = root / "checksum.xar";
    const std::string payload = "plain";
    const std::string toc = "<xar><toc><file id=\"1\"><name>payload.txt</name><type>file</type>"
                            "<data><length>" +
                            std::to_string(payload.size()) +
                            "</length><offset>0</offset>"
                            "<size>" +
                            std::to_string(payload.size()) + "</size></data></file></toc></xar>";
    write_xar_fixture(
        archive, toc,
        std::span<const unsigned char>(reinterpret_cast<const unsigned char*>(payload.data()), payload.size()), 5U);

    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, root / "out", false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// A no-checksum header admits an absent declaration or one empty legacy leaf.
// Contradictory or ambiguous explicit digest metadata must not become an unchecked TOC.
TEST_CASE(xar_none_header_checks_explicit_toc_checksum_style_before_admission) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-none-header-style")};
    const auto archive = cleanup.path / "archive.xar";
    const std::array<unsigned char, 1U> heap{'z'};
    const auto toc = [](std::string_view declaration) {
        return "<xar><toc>" + std::string(declaration) + stored_xar_entry("payload.bin") + "</toc></xar>";
    };
    const std::array<std::string_view, 6U> valid{"",
                                                 "<checksum/>",
                                                 "<checksum style=''/>",
                                                 "<checksum style='none'/>",
                                                 "<checksum style='NONE'></checksum>",
                                                 "<checksum style='none'> \t\r\n </checksum>"};
    for (std::size_t i = 0; i < valid.size(); ++i) {
        write_xar_fixture(archive, toc(valid[i]), heap);
        const auto output = cleanup.path / ("valid-" + std::to_string(i));
        const auto inventory = flitzzip::inspect_xar(archive);
        REQUIRE_EQ(inventory.members.size(), 1U);
        REQUIRE_EQ(inventory.members.front().path, "payload.bin");
        REQUIRE_EQ(flitzzip::verify_xar(archive).entries, 1U);
        REQUIRE_EQ(flitzzip::extract_xar(archive, output, false).entries, 1U);
        REQUIRE_EQ(read_text_file(output / "payload.bin"), "z");
    }

    const auto output = cleanup.path / "existing";
    REQUIRE_TRUE(std::filesystem::create_directory(output));
    const auto sentinel = output / "payload.bin";
    {
        std::ofstream file(sentinel, std::ios::binary);
        file << "retain";
    }
    const auto expect_rejection = [](const auto& operation, std::string_view message) {
        bool rejected = false;
        try {
            operation();
        } catch (const flitzzip::ArchiveError& error) {
            rejected = std::string_view(error.what()) == message;
        }
        REQUIRE_TRUE(rejected);
    };
    const std::array<std::string_view, 7U> invalid{"<checksum style='sha1'/>",
                                                   "<checksum style='md5'/>",
                                                   "<checksum style='sha256'/>",
                                                   "<checksum style='SHA512'/>",
                                                   "<checksum style='unknown'/>",
                                                   "<checksum style='none' style='sha1'/>",
                                                   "<checksum style='none' style='none'/>"};
    for (std::size_t i = 0; i < invalid.size(); ++i) {
        write_xar_fixture(archive, toc(invalid[i]), heap);
        const auto message = i < 5U ? "XAR TOC checksum style contradicts the archive header"
                                    : "XAR TOC contains a duplicate XML attribute";
        expect_rejection([&] { (void)flitzzip::inspect_xar(archive); }, message);
        expect_rejection([&] { (void)flitzzip::verify_xar(archive); }, message);
        expect_rejection([&] { (void)flitzzip::extract_xar(archive, output, true); }, message);
        REQUIRE_EQ(count_regular_files(output), 1U);
        REQUIRE_EQ(read_text_file(sentinel), "retain");
    }

    struct InvalidLeaf {
        std::string_view declaration;
        std::string_view message;
    };
    constexpr std::string_view duplicate = "XAR TOC checksum declaration is duplicate or invalid";
    constexpr std::string_view nested = "XAR no-checksum TOC declaration must be empty";
    constexpr std::string_view text = "XAR TOC checksum contains unexpected text";
    constexpr std::string_view signature = "XAR TOC signature contradicts the archive header";
    const std::array<InvalidLeaf, 10U> invalid_leaves{{
        {"<checksum/><checksum style='none'/>", duplicate},
        {"<checksum style='none'></checksum><checksum/>", duplicate},
        {"<checksum style='none'/><checksum style='sha1'/>", duplicate},
        {"<checksum style='none'>digest</checksum>", text},
        {"<checksum style='none'><unknown/></checksum>", nested},
        {"<checksum style='none'><offset>0</offset></checksum>", nested},
        {"<checksum style='none'><checksum/></checksum>", nested},
        {"<checksum style='none'><?probe?></checksum>", nested},
        {"<signature style='RSA'/>", signature},
        {"<checksum style='none'/><signature style='RSA'></signature>", signature},
    }};
    for (const auto& entry : invalid_leaves) {
        write_xar_fixture(archive, toc(entry.declaration), heap);
        expect_rejection([&] { (void)flitzzip::inspect_xar(archive); }, entry.message);
        expect_rejection([&] { (void)flitzzip::verify_xar(archive); }, entry.message);
        expect_rejection([&] { (void)flitzzip::extract_xar(archive, output, true); }, entry.message);
        REQUIRE_EQ(count_regular_files(output), 1U);
        REQUIRE_EQ(read_text_file(sentinel), "retain");
    }
}

#ifdef _WIN32
TEST_CASE(xar_checks_sha1_over_encoded_toc_before_admission) {
    // Python zlib and hashlib generated this TOC and digest. Its file occupies
    // heap bytes 0 through 4, while the declared checksum starts at byte 8.
    constexpr std::array<unsigned char, 134> encoded{
        0x78U, 0xDAU, 0x5DU, 0x8FU, 0x51U, 0x0AU, 0xC2U, 0x30U, 0x10U, 0x44U, 0xAFU, 0x22U, 0x3DU, 0x80U, 0x5BU,
        0x85U, 0x82U, 0x1FU, 0xE3U, 0xDEU, 0x65U, 0x4DU, 0x37U, 0xA6U, 0x98U, 0x26U, 0xC5U, 0x44U, 0x68U, 0x3CU,
        0xBDU, 0x36U, 0x6DU, 0xFDU, 0xF0U, 0xEFU, 0x31U, 0xECU, 0xF0U, 0x66U, 0x31U, 0xCBU, 0x93U, 0x91U, 0xA3U,
        0x61U, 0x18U, 0xA7U, 0xE6U, 0x91U, 0x5EU, 0xE3U, 0x21U, 0xE5U, 0xE2U, 0xF5U, 0xDAU, 0x24U, 0x27U, 0xA7U,
        0x86U, 0x11U, 0xADU, 0x4DU, 0x9AU, 0xF9U, 0x02U, 0xDAU, 0x08U, 0x69U, 0x78U, 0x2BU, 0x9FU, 0x5BU, 0x50U,
        0x05U, 0xD0U, 0x5EU, 0x64U, 0xD8U, 0xC1U, 0x7FU, 0x83U, 0x20U, 0xA3U, 0xF2U, 0x24U, 0xC5U, 0x47U, 0xE9U,
        0x8FU, 0xB7U, 0x21U, 0x80U, 0x6AU, 0x82U, 0x5CU, 0x26U, 0xE5U, 0xE5U, 0x04U, 0x54U, 0x11U, 0xBDU, 0x64U,
        0x61U, 0x78U, 0x0DU, 0xF7U, 0xECU, 0xB8U, 0x03U, 0x6DU, 0xB4U, 0x2BU, 0xDBU, 0x3FU, 0x65U, 0xF7U, 0x33U,
        0xAEU, 0x45U, 0x5AU, 0x75U, 0x54U, 0xD7U, 0xD3U, 0xF2U, 0xC8U, 0x07U, 0x68U, 0xE3U, 0x48U, 0x17U,
    };
    constexpr std::array<unsigned char, 28> heap{
        'h',   'e',   'l',   'l',   'o',   0U,    0U,    0U,    0xD6U, 0x7BU, 0xA0U, 0x8FU, 0xE2U, 0x23U,
        0xF5U, 0xA1U, 0xC8U, 0xC7U, 0xE9U, 0x15U, 0x2BU, 0x26U, 0x29U, 0xDCU, 0x63U, 0x8AU, 0xDCU, 0xD0U,
    };
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-sha1-toc")};
    const auto archive = cleanup.path / "archive.xar";
    const auto output = cleanup.path / "out";
    const auto file = output / "payload.bin";
    write_xar_encoded_fixture(archive, encoded, 206U, heap, 1U);
    const auto wire = read_text_file(archive);
    unsigned checkpoints = 0;
    const auto inventory = flitzzip::inspect_xar(archive, [&] { ++checkpoints; });
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members.front().path, "payload.bin");
    // The final checkpoint appends the single inventory row. Interrupt the
    // preceding checksum checkpoint and confirm the exact source can be read again.
    REQUIRE_TRUE(checkpoints >= 2U);
    struct Interrupted {};
    unsigned observed = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::inspect_xar(archive, [&] {
            if (++observed == checkpoints - 1U) {
                throw Interrupted{};
            }
        });
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(read_text_file(archive), wire);
    const auto verified = flitzzip::verify_xar(archive);
    REQUIRE_EQ(verified.input_bytes, wire.size());
    REQUIRE_EQ(verified.output_bytes, 5U);
    REQUIRE_EQ(verified.entries, 1U);
    (void)flitzzip::extract_xar(archive, output, false);
    REQUIRE_EQ(read_text_file(file), "hello");

    auto invalid_heap = heap;
    invalid_heap.back() ^= 1U;
    write_xar_encoded_fixture(archive, encoded, 206U, invalid_heap, 1U);
    const auto require_mismatch = [](const auto& operation) {
        bool rejected = false;
        try {
            operation();
        } catch (const flitzzip::ArchiveError& error) {
            rejected = std::string_view(error.what()).find("XAR TOC SHA-1 checksum mismatch") != std::string_view::npos;
        }
        REQUIRE_TRUE(rejected);
    };
    require_mismatch([&] { (void)flitzzip::inspect_xar(archive); });
    require_mismatch([&] { (void)flitzzip::verify_xar(archive); });
    require_mismatch([&] { (void)flitzzip::extract_xar(archive, output, true); });
    REQUIRE_EQ(read_text_file(file), "hello");
    write_xar_encoded_fixture(archive, encoded, 206U, heap, 1U);
    REQUIRE_EQ(read_text_file(archive), wire);
    REQUIRE_EQ(flitzzip::verify_xar(archive).entries, 1U);
}

TEST_CASE(xar_checks_both_file_digest_scopes_and_empty_members) {
    // Python zlib encoded "hello". Independent hashlib values cover the
    // encoded sequence, its decoded text and an empty stored member.
    constexpr std::array<unsigned char, 13U> encoded{0x78U, 0xDAU, 0xCBU, 0x48U, 0xCDU, 0xC9U, 0xC9U,
                                                     0x07U, 0x00U, 0x06U, 0x2CU, 0x02U, 0x15U};
    constexpr std::string_view decoded_digest = "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824";
    constexpr std::string_view data =
        "<length>13</length><offset>0</offset><size>5</size><encoding style='application/x-gzip'/>"
        "<archived-checksum style='sha512'>"
        "5666560092ad5134519618d44bad69fb667a546d3d251082e28dc981475a56dbd81"
        "d14072c5f36b3669c4347628264182e2382e553f5e49e01c7dda152409517"
        "</archived-checksum>";
    auto toc = "<xar><toc>" +
               stored_xar_entry("payload.bin", std::string(data) + "<unarchived-checksum style='SHA256'>" +
                                                   std::string(decoded_digest) + "</unarchived-checksum>") +
               stored_xar_entry("empty.bin", "<length>0</length><offset>13</offset><size>0</size>"
                                             "<archived-checksum style='none'/>"
                                             "<extracted-checksum style='md5'>d41d8cd98f00b204e9800998ecf8427e"
                                             "</extracted-checksum>") +
               "</toc></xar>";
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-member-digests")};
    const auto archive = cleanup.path / "archive.xar";
    const auto output = cleanup.path / "out";
    const auto restored = output / "payload.bin";
    write_xar_fixture(archive, toc, encoded);
    auto stats = flitzzip::verify_xar(archive);
    REQUIRE_EQ(stats.output_bytes, 5U);
    REQUIRE_EQ(stats.entries, 2U);
    (void)flitzzip::extract_xar(archive, output, false);
    REQUIRE_EQ(read_text_file(restored), "hello");
    REQUIRE_EQ(std::filesystem::file_size(output / "empty.bin"), 0U);
    const auto before = read_text_file(archive);
    const auto digest_offset = toc.find(decoded_digest);
    REQUIRE_TRUE(digest_offset != std::string::npos);
    toc[digest_offset] = '3';
    write_xar_fixture(archive, toc, encoded);
    const auto inventory = flitzzip::inspect_xar(archive);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.checked_member_payloads, 0U);
    bool completed = false;
    bool rejected = false;
    try {
        (void)flitzzip::verify_xar(archive, [&](const flitzzip::ProgressSnapshot& progress) {
            completed = completed || progress.completed_entries != 0U;
        });
    } catch (const flitzzip::ArchiveError& error) {
        rejected =
            std::string_view(error.what()).find("XAR extracted payload checksum mismatch") != std::string_view::npos;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!completed);
    rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, output, true);
    } catch (const flitzzip::ArchiveError& error) {
        rejected =
            std::string_view(error.what()).find("XAR extracted payload checksum mismatch") != std::string_view::npos;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(restored), "hello");
    toc[digest_offset] = '2';
    write_xar_fixture(archive, toc, encoded);
    REQUIRE_EQ(read_text_file(archive), before);
    REQUIRE_EQ(flitzzip::verify_xar(archive).entries, 2U);
}

TEST_CASE(xar_checks_sha512_toc_with_full_width_heap_digest) {
    // Independent zlib-compressed XML declares a 64-byte SHA-512 digest
    // at heap offset zero and a one-byte stored file immediately after it.
    constexpr std::array<unsigned char, 128> encoded{
        0x78U, 0xDAU, 0x55U, 0x8FU, 0xD1U, 0x0EU, 0x82U, 0x30U, 0x0CU, 0x45U, 0x7FU, 0xC5U, 0xF0U, 0x03U, 0x75U, 0x46U,
        0x79U, 0xBAU, 0xF6U, 0x5FU, 0x96U, 0xD9U, 0x31U, 0xE2U, 0x00U, 0x63U, 0x6BU, 0x02U, 0x7EU, 0xBDU, 0x6EU, 0x80U,
        0x89U, 0x4FU, 0x3DU, 0x69U, 0x73U, 0x7BU, 0x5AU, 0xCCU, 0xFEU, 0xC9U, 0xB0U, 0x29U, 0x30U, 0x42U, 0x92U, 0x70U,
        0xD7U, 0xD7U, 0x70U, 0x50U, 0x5BU, 0xB2U, 0x5CU, 0x1BU, 0x4DU, 0xFEU, 0xE2U, 0x4EU, 0x0DU, 0x63U, 0x8AU, 0x51U,
        0xC5U, 0xF8U, 0x08U, 0xDAU, 0x08U, 0xDAU, 0xBFU, 0x85U, 0xDBU, 0x33U, 0xA8U, 0x02U, 0x68U, 0x8FU, 0x32U, 0x62U,
        0x9FU, 0xBFU, 0x8DU, 0xD1U, 0x0FU, 0xC2U, 0x33U, 0xA8U, 0x56U, 0xD8U, 0xF2U, 0x10U, 0x2EU, 0x03U, 0x50U, 0x45U,
        0xDCU, 0xBCU, 0x79U, 0x46U, 0x96U, 0xB1U, 0xB3U, 0xC4U, 0x0EU, 0xB4U, 0xD1U, 0x2EU, 0x2AU, 0x8BU, 0xFFU, 0x4CU,
        0xEEU, 0x27U, 0x5AU, 0x93U, 0xB4U, 0x5AU, 0xA8U, 0x9EU, 0x4DU, 0xE5U, 0x83U, 0x0FU, 0x16U, 0x1AU, 0x44U, 0xD7U,
    };
    constexpr std::array<unsigned char, 65> heap{
        0xDFU, 0xA3U, 0x9FU, 0xFAU, 0x30U, 0xAEU, 0x76U, 0xAFU, 0x95U, 0x05U, 0xF1U, 0x66U, 0xDBU,
        0xF6U, 0xFBU, 0x95U, 0xCBU, 0x65U, 0x58U, 0x92U, 0x35U, 0x2CU, 0xC3U, 0xA2U, 0xCDU, 0x7EU,
        0x21U, 0x9FU, 0x23U, 0xD8U, 0x90U, 0x5BU, 0xEAU, 0x66U, 0x55U, 0xA4U, 0xA3U, 0x49U, 0x3EU,
        0x55U, 0x7EU, 0xCCU, 0x1FU, 0x0AU, 0xFFU, 0xB4U, 0x56U, 0x38U, 0x5FU, 0x67U, 0xBAU, 0x47U,
        0x56U, 0x71U, 0xA6U, 0x9BU, 0xB4U, 0x0DU, 0x51U, 0x0FU, 0x7FU, 0xB1U, 0x52U, 0xD3U, 0x78U,
    };
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-sha512-toc")};
    const auto archive = cleanup.path / "archive.xar";
    write_xar_encoded_fixture(archive, encoded, 199U, heap, 4U);
    const auto inventory = flitzzip::inspect_xar(archive);
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members.front().path, "x");
    REQUIRE_EQ(flitzzip::verify_xar(archive).output_bytes, 1U);
    auto invalid_heap = heap;
    invalid_heap[63] ^= 1U;
    write_xar_encoded_fixture(archive, encoded, 199U, invalid_heap, 4U);
    bool rejected = false;
    try {
        (void)flitzzip::verify_xar(archive);
    } catch (const flitzzip::ArchiveError& error) {
        rejected = std::string_view(error.what()).find("XAR TOC SHA-512 checksum mismatch") != std::string_view::npos;
    }
    REQUIRE_TRUE(rejected);
}
#endif

// Purpose: Verify corrupt compressed XAR payloads are rejected before publication.
// Inputs: A valid XAR fixture with one heap byte flipped.
// Outputs: Throws `ArchiveError` and creates no regular files.
TEST_CASE(xar_extraction_rejects_corrupt_zlib_payload_before_output) {
    const auto root = test_temp_dir("xar-corrupt-payload");
    const auto archive = root / "corrupt.xar";
    const std::string payload = "hello xar\n";
    auto compressed_payload = zlib_compress(payload);
    compressed_payload.back() ^= 0x01U;
    const std::string toc = "<xar><toc><file id=\"1\"><name>payload.txt</name><type>file</type>"
                            "<data><length>" +
                            std::to_string(compressed_payload.size()) +
                            "</length><offset>0</offset>"
                            "<size>" +
                            std::to_string(payload.size()) +
                            "</size>"
                            "<encoding style=\"application/x-gzip\"/></data></file></toc></xar>";
    write_xar_fixture(archive, toc, compressed_payload);

    const auto inventory = flitzzip::inspect_xar(archive);
    REQUIRE_EQ(inventory.members.size(), 1U);
    REQUIRE_EQ(inventory.members[0].path, "payload.txt");
    REQUIRE_EQ(inventory.members[0].size, payload.size());
    REQUIRE_TRUE(!std::filesystem::exists(root / "out"));

    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, root / "out", false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

namespace {

// Purpose: Write independently mutated XAR bytes without invoking its production encoder.
// Inputs: Small bounded byte string and test-owned path. Outputs: Closed file or an explicit I/O failure.
void write_xar_bytes(const std::filesystem::path& archive, std::string_view bytes) {
    std::ofstream output(archive, std::ios::binary | std::ios::trunc);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
}

// Purpose: Mutate an XAR binary-header field independently of the production parser.
// Inputs: Complete small fixture, offset, width and unsigned value. Outputs: Exact big-endian replacement.
void set_xar_field(std::string& bytes, std::size_t offset, std::size_t width, std::uint64_t value) {
    REQUIRE_TRUE(width > 0U && width <= 8U && offset + width <= bytes.size());
    for (std::size_t index = 0; index < width; ++index) {
        bytes[offset + width - index - 1U] = static_cast<char>(value >> (8U * index));
    }
}

// Purpose: Verify corrupt XAR input fails before publication and extraction progress.
// Inputs: Malformed archive, owned destination and required diagnostic fragment.
// Outputs: Requires rejection, exact original content and no leaked extraction artifacts.
void require_xar_archive_rejected(const std::filesystem::path& archive, const std::filesystem::path& destination,
                                  std::string_view diagnostic) {
    std::filesystem::create_directories(destination);
    write_xar_bytes(destination / "file.txt", "retain");
    unsigned validation_callbacks = 0;
    bool rejected = false;
    try {
        (void)flitzzip::extract_xar(archive, destination, true, [&](const flitzzip::ProgressSnapshot& progress) {
            REQUIRE_TRUE(flitzzip_test::is_prepublication_progress(progress));
            REQUIRE_EQ(progress.note, "Validating");
            ++validation_callbacks;
        });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find(diagnostic) != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(validation_callbacks > 0U);
    REQUIRE_EQ(read_text_file(destination / "file.txt"), "retain");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator()),
               1);
}

}  // namespace

// Purpose: Exercise binary XAR framing independently of XML and decompression error handling.
// Inputs: A known-good stored entry and hostile header/TOC sizes, versions and checksum algorithms.
// Outputs: Precise admission errors with validation-only progress, preserved files and exact valid readback.
TEST_CASE(xar_binary_header_failure_matrix_preserves_destination) {
    const auto root = test_temp_dir("xar-binary-header-matrix");
    const auto archive = root / "header.xar";
    const auto output = root / "out";
    const std::array<unsigned char, 1> heap{'z'};
    write_xar_fixture(archive, "<xar><toc>" + stored_xar_entry("file.txt") + "</toc></xar>", heap);
    const auto valid = read_text_file(archive);
    struct Mutation {
        std::size_t offset;
        std::size_t width;
        std::uint64_t value;
        const char* diagnostic;
    };
    const Mutation mutations[] = {
        {0, 4, 0, "magic"},
        {4, 2, 27, "header size"},
        {4, 2, 0xFFFFU, "header size"},
        {6, 2, 0, "version"},
        {6, 2, 2, "version"},
        {8, 8, 0, "TOC size"},
        {16, 8, 0, "TOC size"},
        {8, 8, 0xFFFFFFFFFFFFFFFFULL, "TOC size"},
        {16, 8, 0xFFFFFFFFFFFFFFFFULL, "TOC size"},
        {8, 8, static_cast<std::uint64_t>(valid.size()), "TOC extends"},
        {16, 8, 1, "inflate XAR TOC"},
        {24, 4, 0xFFFFFFFFU, "checksum algorithms"},
    };
    for (const auto& mutation : mutations) {
        auto bytes = valid;
        set_xar_field(bytes, mutation.offset, mutation.width, mutation.value);
        write_xar_bytes(archive, bytes);
        require_xar_archive_rejected(archive, output, mutation.diagnostic);
    }
    auto padded = valid;
    padded.insert(padded.size() - heap.size(), 1U, '\0');
    set_xar_field(padded, 8U, 8U, padded.size() - 28U - heap.size());
    write_xar_bytes(archive, padded);
    require_xar_archive_rejected(archive, output, "inflate XAR TOC");
    write_xar_bytes(archive, valid);
    const auto stats = flitzzip::extract_xar(archive, output, true);
    REQUIRE_EQ(stats.output_bytes, 1U);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "z");
}

// Refuse mathematically impossible DEFLATE TOC declarations before reserving decoded storage.
// An equal upper-bound declaration is admitted to the original exact inflater and still must match its actual extent.
TEST_CASE(xar_deflate_toc_capacity_refuses_impossible_declarations) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-deflate-toc-capacity")};
    const auto archive = cleanup.path / "input.xar";
    const auto output = cleanup.path / "out";
    // Independently framed zlib: one stored block containing 43 XML bytes and its exact Adler-32.
    constexpr std::array<unsigned char, 54> encoded{
        0x78, 0x01, 0x01, 0x2B, 0x00, 0xD4, 0xFF, 0x3C, 0x3F, 0x78, 0x6D, 0x6C, 0x20, 0x76, 0x65,
        0x72, 0x73, 0x69, 0x6F, 0x6E, 0x3D, 0x22, 0x31, 0x2E, 0x30, 0x22, 0x3F, 0x3E, 0x3C, 0x78,
        0x61, 0x72, 0x3E, 0x3C, 0x74, 0x6F, 0x63, 0x3E, 0x3C, 0x2F, 0x74, 0x6F, 0x63, 0x3E, 0x3C,
        0x2F, 0x78, 0x61, 0x72, 0x3E, 0x34, 0x0C, 0x0D, 0xE8,
    };
    struct Case {
        std::uint64_t declared;
        const char* diagnostic;
    };
    constexpr Case cases[] = {
        {111456U, "inflate XAR TOC"},
        {111457U, "XAR TOC decoded extent exceeds possible DEFLATE capacity"},
        {268435456U, "XAR TOC decoded extent exceeds possible DEFLATE capacity"},
    };
    for (const auto& fixture : cases) {
        write_xar_encoded_fixture(archive, encoded, fixture.declared, {}, 0U);
        const auto expect_rejection = [&](const auto& operation) {
            bool rejected = false;
            try {
                operation();
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_TRUE(std::string_view(error.what()).find(fixture.diagnostic) != std::string_view::npos);
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
        };
        expect_rejection([&] { (void)flitzzip::inspect_xar(archive); });
        expect_rejection([&] { (void)flitzzip::verify_xar(archive); });
        require_xar_archive_rejected(archive, output, fixture.diagnostic);
    }

    const std::array<unsigned char, 1> heap{'z'};
    write_xar_fixture(archive, "<xar><toc>" + stored_xar_entry("file.txt") + "</toc></xar>", heap);
    const auto verified = flitzzip::verify_xar(archive);
    REQUIRE_EQ(verified.entries, 1U);
    REQUIRE_EQ(verified.output_bytes, 1U);
    const auto restored = flitzzip::extract_xar(archive, output, true);
    REQUIRE_EQ(restored.output_bytes, 1U);
    REQUIRE_EQ(read_text_file(output / "file.txt"), "z");
}

// Purpose: Verify every strict prefix of a complete compressed XAR fails its two-pass admission.
// Inputs: An independently framed nested entry with a zlib payload and all byte truncation positions.
// Outputs: No truncated prefix starts extraction, changes a sentinel or leaves temporary artifacts.
TEST_CASE(xar_all_truncation_boundaries_preserve_destination) {
    const auto root = test_temp_dir("xar-all-truncations");
    const auto archive = root / "truncated.xar";
    write_nested_xar_fixture(archive, "xar payload");
    const auto valid = read_text_file(archive);
    for (std::size_t length = 0; length < valid.size(); ++length) {
        write_xar_bytes(archive, std::string_view(valid).substr(0, length));
        require_xar_archive_rejected(archive, root / "out", "");
    }
    write_xar_bytes(archive, valid);
    const auto stats = flitzzip::extract_xar(archive, root / "out", true);
    REQUIRE_EQ(stats.output_bytes, 11U);
    REQUIRE_EQ(read_text_file(root / "out" / "subdir" / "hello.txt"), "xar payload");
}

// Purpose: Distinguish complete zlib streams from truncated, trailing and incorrect decoded-size payloads.
// Inputs: One valid compressed payload, independent XML sizes, and corruptions inside admitted heap extents.
// Outputs: Validation rejects each malformed stream before publication and accepts the exact original.
TEST_CASE(xar_payload_validation_rejects_inexact_streams_before_output) {
    const auto root = test_temp_dir("xar-payload-inexact-streams");
    const auto archive = root / "payload.xar";
    const auto output = root / "out";
    const std::string payload = "a payload with independently known length";
    const auto valid = zlib_compress(payload);
    for (unsigned scenario = 0; scenario < 5U; ++scenario) {
        auto heap = valid;
        std::uint64_t decoded_size = payload.size();
        if (scenario == 0U) {
            heap.pop_back();
        } else if (scenario == 1U) {
            heap.push_back(0U);
        } else if (scenario == 2U) {
            --decoded_size;
        } else if (scenario == 3U) {
            ++decoded_size;
        }
        const auto data = "<length>" + std::to_string(heap.size()) + "</length><offset>0</offset><size>" +
                          std::to_string(decoded_size) + "</size><encoding style='application/x-gzip'/>";
        write_xar_fixture(archive, "<xar><toc>" + stored_xar_entry("file.txt", data) + "</toc></xar>", heap);
        if (scenario < 4U) {
            require_xar_archive_rejected(archive, output, "");
        } else {
            const auto stats = flitzzip::extract_xar(archive, output, true);
            REQUIRE_EQ(stats.output_bytes, payload.size());
            REQUIRE_EQ(read_text_file(output / "file.txt"), payload);
        }
    }
}

// The decoded TOC occupies several windows even though its stored payload is one byte.
TEST_CASE(xar_extraction_cancels_during_toc_inflation) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-toc-validation-cancel")};
    const auto archive = cleanup.path / "input.xar";
    const auto output = cleanup.path / "output";
    const std::array<unsigned char, 1> heap{'z'};
    const auto toc =
        "<xar><toc>" + std::string(4U * 65536U + 17U, ' ') + stored_xar_entry("payload.bin") + "</toc></xar>";
    write_xar_fixture(archive, toc, heap);
    flitzzip_test::require_stream_fixture_readback(archive, output, "z", flitzzip::extract_xar);
    flitzzip_test::require_validation_cancellation(archive, output, "payload.bin", "z", flitzzip::extract_xar, 5U,
                                                   "Validating");
    std::filesystem::remove_all(cleanup.path);
}

// Caps the fixture below one MiB while exercising multiple stored reads and inflate output windows.
TEST_CASE(xar_extraction_cancels_during_payload_prevalidation) {
    for (const bool compressed : {false, true}) {
        flitzzip_test::with_stream_cancellation_fixture(
            compressed ? "xar-zlib-validation-cancel" : "xar-stored-validation-cancel",
            [compressed](const auto& root, const auto& expected) {
                const auto archive = root / "input.xar";
                write_xar_progress_fixture(archive, expected, compressed);
                return archive;
            },
            [](const auto& archive, const auto& output, const auto& expected) {
                flitzzip_test::require_stream_fixture_readback(archive, output, expected, flitzzip::extract_xar);
                // This checkpoint is beyond the phase and entry boundaries even for a single-file archive.
                flitzzip_test::require_validation_cancellation(archive, output, "payload.bin", expected,
                                                               flitzzip::extract_xar, 7U, "Validating");
            });
    }
}

// The read-only route shares all payload checkpoints and releases the source
// after cancellation, including for stored members without a stream checksum.
TEST_CASE(xar_readback_reports_only_complete_payloads) {
    struct Interrupted {};
    struct Observer {
        bool cancel = false;
        unsigned validating = 0;
        flitzzip::ProgressSnapshot complete;
        void operator()(const flitzzip::ProgressSnapshot& status) {
            REQUIRE_EQ(status.operation, flitzzip::OperationKind::Verify);
            if (status.note == "Validating") {
                REQUIRE_EQ(status.processed_bytes, 0U);
                REQUIRE_EQ(status.completed_entries, 0U);
                if (++validating == 7U && cancel) {
                    throw Interrupted{};
                }
            } else {
                complete = status;
            }
        }
    };
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Xar);
    REQUIRE_TRUE(verify != nullptr);
    const std::string payload(3U * 65536U + 17U, 'x');
    for (const bool compressed : {false, true}) {
        flitzzip_test::ScopedTestDirectory cleanup{
            test_temp_dir(compressed ? "xar-zlib-readback" : "xar-stored-readback")};
        const auto archive = cleanup.path / "source.xar";
        write_xar_progress_fixture(archive, payload, compressed);
        const auto wire = read_text_file(archive);
        const flitzzip::ProgressCallback cancelling = Observer{.cancel = true};
        bool cancelled = false;
        try {
            (void)verify(archive, {}, cancelling);
        } catch (const Interrupted&) {
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(cancelling.target<Observer>()->validating, 7U);
        REQUIRE_EQ(cancelling.target<Observer>()->complete.completed_entries, 0U);

        const auto renamed = cleanup.path / "retry.xar";
        std::filesystem::rename(archive, renamed);
        const flitzzip::ProgressCallback retry = Observer{};
        const auto stats = verify(renamed, {}, retry);
        REQUIRE_EQ(stats.input_bytes, wire.size());
        REQUIRE_EQ(stats.output_bytes, payload.size());
        REQUIRE_EQ(stats.entries, 1U);
        REQUIRE_TRUE(!stats.gpu_used);
        REQUIRE_TRUE(retry.target<Observer>()->validating > 7U);
        REQUIRE_EQ(retry.target<Observer>()->complete.completed_entries, 1U);
        REQUIRE_EQ(retry.target<Observer>()->complete.processed_bytes, payload.size());
        REQUIRE_EQ(read_text_file(renamed), wire);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(cleanup.path), std::filesystem::directory_iterator{}), 1);
    }
}

// The observer can still interrupt after the file's final write and before the destination is replaced.
TEST_CASE(xar_extraction_cancels_after_output_close_before_publish) {
    flitzzip_test::ScopedTestDirectory cleanup{test_temp_dir("xar-before-publish-cancel")};
    const auto archive = cleanup.path / "input.xar";
    const auto output = cleanup.path / "output";
    const auto target = output / "payload.bin";
    std::filesystem::create_directory(output);
    for (const auto size : {0U, 65536U + 17U}) {
        const auto expected = flitzzip_test::stream_cancellation_payload(size);
        write_xar_progress_fixture(archive, expected, false);
        std::ofstream(target, std::ios::binary | std::ios::trunc) << "existing file";
        unsigned full_snapshots = 0;
        bool interrupted = false;
        try {
            (void)flitzzip::extract_xar(archive, output, true, [&](const auto& state) {
                if (state.total_entries == 1U && state.completed_entries == 0U &&
                    state.current_entry == "payload.bin" && state.processed_bytes == state.total_bytes &&
                    ++full_snapshots == 2U) {
                    throw flitzzip_test::SourceSessionInterrupted();
                }
            });
        } catch (const flitzzip_test::SourceSessionInterrupted&) {
            interrupted = true;
        }
        REQUIRE_TRUE(interrupted);
        REQUIRE_EQ(read_text_file(target), "existing file");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
        DWORD error = ERROR_SUCCESS;
        REQUIRE_TRUE(flitzzip_test::source_writer_available(archive, error));
        const auto stats = flitzzip::extract_xar(archive, output, true);
        REQUIRE_EQ(stats.output_bytes, expected.size());
        REQUIRE_EQ(read_text_file(target), expected);
    }
    std::filesystem::remove_all(cleanup.path);
}

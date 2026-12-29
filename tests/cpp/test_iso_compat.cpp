#include "test_compat_fixture.hpp"
#include "test_archive_time.hpp"
#include "test_util.hpp"
#include "test_stream_progress.hpp"

#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/result.hpp"
#include "iso/iso_adapter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::uint32_t kTestIsoSectorBytes = 2048U;
constexpr std::uint32_t kTestIsoPvdSector = 16U;
constexpr std::uint32_t kTestIsoTerminatorSector = 17U;
constexpr std::uint32_t kTestIsoRootSector = 20U;
constexpr std::uint32_t kTestIsoDirSector = 21U;
constexpr std::uint32_t kTestIsoRootFileSector = 22U;
constexpr std::uint32_t kTestIsoNestedFileSector = 23U;

enum class IsoFixtureMode {
    Good,
    TruncatedFileExtent,
    MultiExtentFile,
    ReservedName,
    DirectoryCycle,
};

// Purpose: Read a full text file for ISO extraction equality checks.
// Inputs: `path` is the extracted file to read.
// Outputs: Returns the complete file payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Count regular files below a directory for no-output assertions.
// Inputs: `root` is the directory tree to inspect.
// Outputs: Returns the number of regular files; missing roots count as zero.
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

// Purpose: Convert a text ISO identifier into raw directory-record bytes.
// Inputs: `text` is an ISO file identifier such as `README.TXT;1`.
// Outputs: Returns byte-for-byte identifier data.
std::vector<unsigned char> iso_identifier(std::string_view text) {
    return std::vector<unsigned char>(text.begin(), text.end());
}

// Purpose: Return the byte offset for a logical ISO sector.
// Inputs: `sector` is a 2048-byte logical block number.
// Outputs: Returns the byte offset inside a fixture image.
std::size_t sector_offset(std::uint32_t sector) {
    return static_cast<std::size_t>(sector) * kTestIsoSectorBytes;
}

// Purpose: Write an ISO 9660 both-endian 32-bit field.
// Inputs: `buffer` receives bytes, `offset` is the first field byte, and `value` is the decoded number.
// Outputs: Writes little-endian and big-endian copies.
void put_both_endian_u32(std::span<unsigned char> buffer, std::size_t offset, std::uint32_t value) {
    buffer[offset + 0U] = static_cast<unsigned char>(value & 0xFFU);
    buffer[offset + 1U] = static_cast<unsigned char>((value >> 8U) & 0xFFU);
    buffer[offset + 2U] = static_cast<unsigned char>((value >> 16U) & 0xFFU);
    buffer[offset + 3U] = static_cast<unsigned char>((value >> 24U) & 0xFFU);
    buffer[offset + 4U] = static_cast<unsigned char>((value >> 24U) & 0xFFU);
    buffer[offset + 5U] = static_cast<unsigned char>((value >> 16U) & 0xFFU);
    buffer[offset + 6U] = static_cast<unsigned char>((value >> 8U) & 0xFFU);
    buffer[offset + 7U] = static_cast<unsigned char>(value & 0xFFU);
}

// Purpose: Write an ISO 9660 both-endian 16-bit field.
// Inputs: `buffer` receives bytes, `offset` is the first field byte, and `value` is the decoded number.
// Outputs: Writes little-endian and big-endian copies.
void put_both_endian_u16(std::span<unsigned char> buffer, std::size_t offset, std::uint16_t value) {
    buffer[offset + 0U] = static_cast<unsigned char>(value & 0xFFU);
    buffer[offset + 1U] = static_cast<unsigned char>((value >> 8U) & 0xFFU);
    buffer[offset + 2U] = static_cast<unsigned char>((value >> 8U) & 0xFFU);
    buffer[offset + 3U] = static_cast<unsigned char>(value & 0xFFU);
}

// Purpose: Build one ISO 9660 directory record for handcrafted fixtures.
// Inputs: `extent_sector`/`data_length` describe payload location, `flags` controls file/directory bits, and
// `identifier` is the raw file identifier and `recorded` holds the optional seven recording-time bytes.
// Outputs: Returns a padded directory record for a directory extent or the PVD root field.
std::vector<unsigned char> make_iso_record(std::uint32_t extent_sector, std::uint32_t data_length, std::uint8_t flags,
                                           const std::vector<unsigned char>& identifier,
                                           const std::array<unsigned char, 7>& recorded = {}) {
    const auto raw_length = 33U + identifier.size();
    const auto record_length = raw_length + (raw_length % 2U == 0U ? 0U : 1U);
    REQUIRE_TRUE(record_length <= 255U);
    std::vector<unsigned char> record(record_length, 0);
    record[0] = static_cast<unsigned char>(record_length);
    put_both_endian_u32(std::span<unsigned char>(record.data(), record.size()), 2U, extent_sector);
    put_both_endian_u32(std::span<unsigned char>(record.data(), record.size()), 10U, data_length);
    std::copy(recorded.begin(), recorded.end(), record.begin() + 18);
    record[25] = flags;
    record[26] = 0U;
    record[27] = 0U;
    put_both_endian_u16(std::span<unsigned char>(record.data(), record.size()), 28U, 1U);
    record[32] = static_cast<unsigned char>(identifier.size());
    std::copy(identifier.begin(), identifier.end(), record.begin() + 33);
    return record;
}

// Purpose: Append a directory record inside a sector without crossing the sector boundary.
// Inputs: `image` receives bytes, `sector` selects the directory extent, `cursor` is advanced, and `record` is the
// encoded entry. Outputs: Copies `record` into the fixture image.
void append_iso_directory_record(std::vector<unsigned char>& image, std::uint32_t sector, std::size_t& cursor,
                                 const std::vector<unsigned char>& record) {
    REQUIRE_TRUE(cursor + record.size() <= kTestIsoSectorBytes);
    const auto offset = sector_offset(sector) + cursor;
    std::copy(record.begin(), record.end(), image.begin() + static_cast<std::ptrdiff_t>(offset));
    cursor += record.size();
}

// Purpose: Write a small file payload into one ISO sector.
// Inputs: `image` receives bytes, `sector` selects the file extent, and `payload` is copied at the sector start.
// Outputs: Writes the payload and leaves remaining sector bytes zero-filled.
void write_iso_payload(std::vector<unsigned char>& image, std::uint32_t sector, std::string_view payload) {
    REQUIRE_TRUE(payload.size() <= kTestIsoSectorBytes);
    const auto offset = sector_offset(sector);
    std::copy(payload.begin(), payload.end(), image.begin() + static_cast<std::ptrdiff_t>(offset));
}

// Purpose: Write Primary Volume Descriptor and terminator sectors for a fixture.
// Inputs: `image` receives descriptor bytes and `root_record` is the encoded root directory record.
// Outputs: Creates enough ISO metadata for FlitzZip format detection and parsing.
void write_iso_descriptors(std::vector<unsigned char>& image, const std::vector<unsigned char>& root_record) {
    const auto pvd_offset = sector_offset(kTestIsoPvdSector);
    image[pvd_offset] = 1U;
    std::copy_n("CD001", 5, image.begin() + static_cast<std::ptrdiff_t>(pvd_offset + 1U));
    image[pvd_offset + 6U] = 1U;
    const auto descriptor = std::span<unsigned char>(image).subspan(pvd_offset, kTestIsoSectorBytes);
    put_both_endian_u32(descriptor, 80U, static_cast<std::uint32_t>(image.size() / kTestIsoSectorBytes));
    put_both_endian_u16(descriptor, 120U, 1U);
    put_both_endian_u16(descriptor, 124U, 1U);
    put_both_endian_u16(descriptor, 128U, kTestIsoSectorBytes);
    std::copy(root_record.begin(), root_record.end(), image.begin() + static_cast<std::ptrdiff_t>(pvd_offset + 156U));

    const auto terminator_offset = sector_offset(kTestIsoTerminatorSector);
    image[terminator_offset] = 255U;
    std::copy_n("CD001", 5, image.begin() + static_cast<std::ptrdiff_t>(terminator_offset + 1U));
    image[terminator_offset + 6U] = 1U;
}

// Purpose: Write a compact ISO 9660 image fixture with optional malformed entry mode.
// Inputs: `archive` is the output path, `mode` selects the scenario, and `with_recording_times` sets two dates.
// Outputs: Creates a complete fixture image on disk.
void write_iso_fixture(const std::filesystem::path& archive, IsoFixtureMode mode, bool with_recording_times = false) {
    std::vector<unsigned char> image(32U * kTestIsoSectorBytes, 0);
    const std::string root_payload = "root payload\n";
    const std::string nested_payload = "nested payload\n";
    const std::vector<unsigned char> current{0U};
    const std::vector<unsigned char> parent{1U};
    const auto root_record = make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 0x02U, current);
    write_iso_descriptors(image, root_record);

    const bool truncated = mode == IsoFixtureMode::TruncatedFileExtent;
    const bool multi_extent = mode == IsoFixtureMode::MultiExtentFile;
    const bool reserved = mode == IsoFixtureMode::ReservedName;
    const bool directory_cycle = mode == IsoFixtureMode::DirectoryCycle;
    const std::uint32_t root_file_sector = truncated ? 31U : kTestIsoRootFileSector;
    const std::uint32_t root_file_size =
        truncated ? (2U * kTestIsoSectorBytes) : static_cast<std::uint32_t>(root_payload.size());
    const std::uint8_t root_file_flags = multi_extent ? 0x80U : 0U;
    const auto root_file_name = reserved ? iso_identifier("CON.TXT;1") : iso_identifier("ROOT.TXT;1");

    std::size_t root_cursor = 0;
    append_iso_directory_record(image, kTestIsoRootSector, root_cursor, root_record);
    append_iso_directory_record(image, kTestIsoRootSector, root_cursor,
                                make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 0x02U, parent));
    if (directory_cycle) {
        append_iso_directory_record(
            image, kTestIsoRootSector, root_cursor,
            make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 0x02U, iso_identifier("LOOP")));
    }
    using Date = std::array<unsigned char, 7>;
    const auto directory_date = with_recording_times ? Date{120, 1, 1, 0, 0, 0, 0} : Date{};
    const auto file_date = with_recording_times ? Date{142, 1, 2, 0, 49, 6, 23} : Date{};
    append_iso_directory_record(
        image, kTestIsoRootSector, root_cursor,
        make_iso_record(kTestIsoDirSector, kTestIsoSectorBytes, 0x02U, iso_identifier("DIR"), directory_date));
    append_iso_directory_record(
        image, kTestIsoRootSector, root_cursor,
        make_iso_record(root_file_sector, root_file_size, root_file_flags, root_file_name, file_date));

    std::size_t dir_cursor = 0;
    append_iso_directory_record(image, kTestIsoDirSector, dir_cursor,
                                make_iso_record(kTestIsoDirSector, kTestIsoSectorBytes, 0x02U, current));
    append_iso_directory_record(image, kTestIsoDirSector, dir_cursor,
                                make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 0x02U, parent));
    append_iso_directory_record(image, kTestIsoDirSector, dir_cursor,
                                make_iso_record(kTestIsoNestedFileSector,
                                                static_cast<std::uint32_t>(nested_payload.size()), 0U,
                                                iso_identifier("README.;1")));

    if (!truncated) {
        write_iso_payload(image, kTestIsoRootFileSector, root_payload);
    }
    write_iso_payload(image, kTestIsoNestedFileSector, nested_payload);

    std::ofstream output(archive, std::ios::binary);
    output.write(reinterpret_cast<const char*>(image.data()), static_cast<std::streamsize>(image.size()));
}

// One independently authored file extent spans several copy windows; volume and
// directory fields use the existing fixture builders, never the product reader.
void check_iso_extraction_cancellation(bool validation) {
    const auto root = test_temp_dir(validation ? "iso-validation-cancellation" : "iso-window-cancellation");
    const auto archive = root / "payload.iso";
    const auto expected = flitzzip_test::stream_cancellation_payload();
    constexpr std::uint32_t payload_sector = 24U;
    const auto sectors = (expected.size() + kTestIsoSectorBytes - 1U) / kTestIsoSectorBytes;
    std::vector<unsigned char> image(sector_offset(payload_sector) + sectors * kTestIsoSectorBytes, 0U);
    const auto directory = make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 2U, {0U});
    write_iso_descriptors(image, directory);
    std::size_t cursor = 0U;
    append_iso_directory_record(image, kTestIsoRootSector, cursor, directory);
    append_iso_directory_record(image, kTestIsoRootSector, cursor,
                                make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 2U, {1U}));
    append_iso_directory_record(
        image, kTestIsoRootSector, cursor,
        make_iso_record(payload_sector, static_cast<std::uint32_t>(expected.size()), 0U, iso_identifier("PAYLOAD;1")));
    std::copy(expected.begin(), expected.end(),
              image.begin() + static_cast<std::ptrdiff_t>(sector_offset(payload_sector)));
    {
        std::ofstream output(archive, std::ios::binary);
        output.write(reinterpret_cast<const char*>(image.data()), static_cast<std::streamsize>(image.size()));
    }
    if (validation) {
        flitzzip_test::require_validation_cancellation(archive, root / "out", "PAYLOAD", expected,
                                                       &flitzzip::extract_iso);
    } else {
        flitzzip_test::require_stream_window_cancellation(archive, root / "out", "PAYLOAD", expected,
                                                          &flitzzip::extract_iso);
    }
}

}  // namespace

// Purpose: Verify that primary ISO recording dates survive both publication modes.
// Inputs: Independently encoded UTC and UTC+05:45 dates plus an unspecified member date.
// Outputs: Restores exact UTC file and directory times, with filesystem time for the unspecified date.
TEST_CASE(iso_restore_preserves_primary_recording_times) {
    using namespace std::chrono;
    const auto root = test_temp_dir("iso-recording-times");
    const auto archive = root / "input.iso";
    write_iso_fixture(archive, IsoFixtureMode::Good, true);
    const auto expected = [](std::int64_t time) { return flitzzip_test::filesystem_time(sys_seconds{seconds{time}}); };
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                   [&](const flitzzip::ExtractionDestination& target) {
                                                       (void)flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Iso,
                                                                                          archive, target.directory,
                                                                                          {.staging = target.staging});
                                                   });
        REQUIRE_EQ(std::filesystem::last_write_time(output / "ROOT.TXT"), expected(2272215846));
        REQUIRE_EQ(std::filesystem::last_write_time(output / "DIR"), expected(1577836800));
        REQUIRE_TRUE(std::filesystem::last_write_time(output / "DIR" / "README") > expected(0));
        REQUIRE_EQ(read_text_file(output / "ROOT.TXT"), "root payload\n");
        REQUIRE_EQ(read_text_file(output / "DIR" / "README"), "nested payload\n");
    }
    std::filesystem::remove_all(root);
}

TEST_CASE(iso_extraction_validation_is_cancellable) {
    check_iso_extraction_cancellation(true);
}

TEST_CASE(iso_extraction_payload_windows_are_cancellable) {
    check_iso_extraction_cancellation(false);
}

// Purpose: Verify native `.iso` extraction reads files and directories from a basic ISO 9660 image.
// Inputs: A handcrafted ISO fixture with root and nested file records.
// Outputs: Throws if extraction fails, format detection is wrong, or restored contents differ.
TEST_CASE(iso_extraction_reads_basic_iso9660_files_and_directories) {
    const auto root = test_temp_dir("iso-basic");
    const auto archive = root / "sample.iso";
    write_iso_fixture(archive, IsoFixtureMode::Good);

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Iso);
    const auto info = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Iso);
    REQUIRE_TRUE(!info.can_create);
    REQUIRE_TRUE(info.can_extract);
    REQUIRE_TRUE(info.bundled_native);

    const auto output = root / "out";
    const auto stats = flitzzip::extract_iso(archive, output, false);
    REQUIRE_EQ(stats.output_bytes, static_cast<std::uint64_t>(std::string_view("root payload\n").size() +
                                                              std::string_view("nested payload\n").size()));
    REQUIRE_EQ(read_text_file(output / "ROOT.TXT"), "root payload\n");
    REQUIRE_EQ(read_text_file(output / "DIR" / "README"), "nested payload\n");
    flitzzip_test::export_compat_fixture(archive, output);
}

// Purpose: Preserve previously accepted noncanonical leading-space identifiers while refusing ambiguous restore.
// Inputs: A bounded primary-tree fixture with two distinct names and a separate single-name image.
// Outputs: Logical inspection/verification retain the original identifiers; selected alias pairs create no output.
TEST_CASE(iso_materialization_alias_pairs_preserve_inventory_and_prevent_output) {
    const auto root = test_temp_dir("iso-materialization-aliases");
    const auto archive = root / "pair.iso";
    const auto write_image = [&](const std::filesystem::path& path, bool pair) {
        std::vector<unsigned char> image(32U * kTestIsoSectorBytes, 0U);
        const auto directory = make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 2U, {0U});
        write_iso_descriptors(image, directory);
        std::size_t cursor = 0U;
        append_iso_directory_record(image, kTestIsoRootSector, cursor, directory);
        append_iso_directory_record(image, kTestIsoRootSector, cursor,
                                    make_iso_record(kTestIsoRootSector, kTestIsoSectorBytes, 2U, {1U}));
        if (pair) {
            append_iso_directory_record(image, kTestIsoRootSector, cursor,
                                        make_iso_record(kTestIsoRootFileSector, 1U, 0U, iso_identifier("PLAIN.TXT;1")));
            write_iso_payload(image, kTestIsoRootFileSector, "a");
        }
        append_iso_directory_record(image, kTestIsoRootSector, cursor,
                                    make_iso_record(kTestIsoNestedFileSector, 1U, 0U, iso_identifier(" PLAIN.TXT;1")));
        write_iso_payload(image, kTestIsoNestedFileSector, "b");
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(image.data()), static_cast<std::streamsize>(image.size()));
    };
    write_image(archive, true);
    const auto inventory = flitzzip::inspect_iso(archive);
    REQUIRE_EQ(inventory.members.size(), 2U);
    REQUIRE_EQ(inventory.members[0].path, "PLAIN.TXT");
    REQUIRE_EQ(inventory.members[1].path, " PLAIN.TXT");
    REQUIRE_EQ(flitzzip::verify_iso(archive).entries, 2U);
    const auto absent = root / "absent";
    const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
        bool alias = false;
        try {
            flitzzip::extract_with_publication_context({.destination = output, .validate_before_publish = staged},
                                                       [&](const flitzzip::ExtractionDestination& target) {
                                                           (void)flitzzip::extract_iso_in_context(archive, target, {});
                                                       });
        } catch (const flitzzip::SecurityError& error) {
            alias = std::string_view(error.what()).find("ambiguous Windows leading-space aliases") !=
                    std::string_view::npos;
        }
        REQUIRE_TRUE(alias);
    };
    require_refusal(absent, false);
    REQUIRE_TRUE(!std::filesystem::exists(absent));
    for (const bool staged : {false, true}) {
        const auto output = root / (staged ? "staged" : "direct");
        std::filesystem::create_directories(output);
        const auto sentinel = output / "existing.txt";
        std::ofstream(sentinel) << "retain";
        require_refusal(output, staged);
        REQUIRE_EQ(read_text_file(sentinel), "retain");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
        REQUIRE_EQ(std::filesystem::directory_iterator(output)->path(), sentinel);
    }
    const auto single = root / "single.iso";
    write_image(single, false);
    const auto positive = root / "positive";
    REQUIRE_EQ(flitzzip::extract_iso(single, positive, false).entries, 1U);
    const auto entry = std::filesystem::directory_iterator(positive)->path();
    REQUIRE_EQ(entry.filename().string(), " PLAIN.TXT");
    REQUIRE_EQ(read_text_file(entry), "b");
    REQUIRE_EQ(count_regular_files(positive), 1U);
    std::filesystem::remove_all(root);
}

// Interrupt primary-volume inspection, then inventory the same file after releasing the source session.
TEST_CASE(iso_inspection_reports_primary_records_and_releases_source) {
    const auto root = test_temp_dir("iso-inspection");
    const auto archive = root / "sample.iso";
    write_iso_fixture(archive, IsoFixtureMode::Good);
    struct Interrupted {};
    unsigned checkpoints = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::inspect_iso(archive, [&] {
            if (++checkpoints == 3U) {
                throw Interrupted{};
            }
        });
    } catch (const Interrupted&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(checkpoints, 3U);

    const auto moved = root / "retry.iso";
    std::filesystem::rename(archive, moved);
    const auto inventory = flitzzip::inspect_iso(moved);
    const auto root_bytes = std::string_view("root payload\n").size();
    const auto nested_bytes = std::string_view("nested payload\n").size();
    REQUIRE_EQ(inventory.archive_bytes, std::filesystem::file_size(moved));
    REQUIRE_EQ(inventory.declared_output_bytes, root_bytes + nested_bytes);
    REQUIRE_EQ(inventory.checked_member_payloads, 0U);
    REQUIRE_EQ(inventory.members.size(), 3U);
    REQUIRE_EQ(inventory.members[0].path, "DIR");
    REQUIRE_TRUE(inventory.members[0].directory);
    REQUIRE_EQ(inventory.members[0].size, 0U);
    REQUIRE_EQ(inventory.members[1].path, "ROOT.TXT");
    REQUIRE_EQ(inventory.members[1].size, root_bytes);
    REQUIRE_EQ(inventory.members[2].path, "DIR/README");
    REQUIRE_EQ(inventory.members[2].size, nested_bytes);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 1);
    std::filesystem::remove_all(root);
}

// Purpose: Verify ISO extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A valid ISO file entry and a preexisting output file of the same name.
// Outputs: Throws if extraction overwrites while `overwrite` is false.
TEST_CASE(iso_extraction_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("iso-overwrite");
    const auto archive = root / "sample.iso";
    write_iso_fixture(archive, IsoFixtureMode::Good);
    const auto output = root / "out";
    std::filesystem::create_directories(output);
    std::ofstream(output / "ROOT.TXT") << "old";

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_iso(archive, output, false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "ROOT.TXT"), "old");
}

// Purpose: Verify ISO inspection and extraction reject extents that would read past the image.
// Inputs: A handcrafted ISO with one file record pointing past EOF.
// Outputs: Throws without writing regular files to the destination tree.
TEST_CASE(iso_extraction_rejects_truncated_file_extent_before_output) {
    const auto root = test_temp_dir("iso-truncated");
    const auto archive = root / "bad.iso";
    write_iso_fixture(archive, IsoFixtureMode::TruncatedFileExtent);

    bool inspection_rejected = false;
    try {
        (void)flitzzip::inspect_iso(archive);
    } catch (const flitzzip::ArchiveError&) {
        inspection_rejected = true;
    }
    REQUIRE_TRUE(inspection_rejected);
    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_iso(archive, root / "out", false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify ISO extraction fails closed for unsupported multi-extent records.
// Inputs: A handcrafted ISO with the multi-extent flag set on a file.
// Outputs: Throws before any output files are created.
TEST_CASE(iso_extraction_rejects_multi_extent_records_before_output) {
    const auto root = test_temp_dir("iso-multiextent");
    const auto archive = root / "bad.iso";
    write_iso_fixture(archive, IsoFixtureMode::MultiExtentFile);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_iso(archive, root / "out", false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify ISO extraction applies Windows-safe archive path validation before output.
// Inputs: A handcrafted ISO with a reserved Windows device name.
// Outputs: Throws `SecurityError` and creates no extracted files.
TEST_CASE(iso_extraction_rejects_reserved_windows_names_before_output) {
    const auto root = test_temp_dir("iso-reserved");
    const auto archive = root / "bad.iso";
    write_iso_fixture(archive, IsoFixtureMode::ReservedName);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_iso(archive, root / "out", false));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

// Purpose: Verify ISO extraction rejects named directory cycles before repeated scanning can exhaust resources.
// Inputs: A handcrafted ISO with a child directory record pointing back to the root extent.
// Outputs: Throws `ArchiveError` and creates no extracted files.
TEST_CASE(iso_extraction_rejects_directory_extent_cycles_before_output) {
    const auto root = test_temp_dir("iso-cycle");
    const auto archive = root / "bad.iso";
    write_iso_fixture(archive, IsoFixtureMode::DirectoryCycle);

    bool rejected = false;
    try {
        static_cast<void>(flitzzip::extract_iso(archive, root / "out", false));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(root / "out"), static_cast<std::uint64_t>(0));
}

namespace {

// Purpose: Load a small independent ISO image for controlled metadata mutations.
// Inputs: Owned fixture path. Outputs: Complete known-good image bytes, bounded to the fixture's 32 sectors.
std::vector<unsigned char> iso_boundary_fixture(const std::filesystem::path& archive) {
    write_iso_fixture(archive, IsoFixtureMode::Good);
    std::ifstream input(archive, std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>(input), {});
    REQUIRE_EQ(bytes.size(), 32U * kTestIsoSectorBytes);
    return bytes;
}

// Purpose: Persist one bounded ISO metadata mutation without touching the expected output data.
// Inputs: Owned archive path and at most 64 KiB of fixture bytes. Outputs: A complete checked fixture file.
void write_iso_boundary_bytes(const std::filesystem::path& archive, std::span<const unsigned char> bytes) {
    REQUIRE_TRUE(bytes.size() <= 64U * 1024U);
    std::ofstream output(archive, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();
    REQUIRE_TRUE(output.good());
}

// Purpose: Require malformed or unsupported ISO metadata to fail before any output publication.
// Inputs: Mutated archive, isolated destination, expected error category. Outputs: Unchanged sentinel and no debris.
void require_iso_boundary_rejected(const std::filesystem::path& archive, const std::filesystem::path& destination,
                                   std::string_view category) {
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "sentinel.txt", std::ios::binary) << "preserve caller data";
    bool rejected = false;
    try {
        (void)flitzzip::extract_iso(archive, destination, true);
    } catch (const flitzzip::Error& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find(category) != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(destination / "sentinel.txt"), "preserve caller data");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
}
}  // namespace

// Purpose: Reject attribute-bearing extents instead of treating attribute bytes as file or directory data.
// Inputs: Independent ISO records in the PVD, root, child directory and regular-file positions.
// Outputs: Every unsupported record rejects before publication; the unchanged base image still reads exactly.
TEST_CASE(iso_attribute_extents_reject_before_any_publication) {
    const auto root = test_temp_dir("iso-attribute-extents");
    const auto archive = root / "input.iso";
    const auto original = iso_boundary_fixture(archive);
    constexpr std::array record_offsets{16U * 2048U + 156U, 20U * 2048U,        20U * 2048U + 34U,
                                        20U * 2048U + 68U,  20U * 2048U + 104U, 21U * 2048U + 68U};
    for (const auto offset : record_offsets) {
        auto bytes = original;
        REQUIRE_TRUE(bytes.at(offset) >= 34U);
        bytes.at(offset + 1U) = 1U;
        write_iso_boundary_bytes(archive, bytes);
        require_iso_boundary_rejected(archive, root / std::to_string(offset), "extended attribute records");
    }
    write_iso_boundary_bytes(archive, original);
    const auto destination = root / "valid";
    REQUIRE_EQ(flitzzip::extract_iso(archive, destination, false).entries, 3U);
    REQUIRE_EQ(read_text_file(destination / "ROOT.TXT"), "root payload\n");
    REQUIRE_EQ(read_text_file(destination / "DIR" / "README"), "nested payload\n");
}

// Purpose: Keep ISO logical-block units explicit and bound every extent by the declared volume.
// Inputs: Independently encoded block sizes, duplicated-field mismatches and volume lengths.
// Outputs: Unsupported geometry and out-of-volume metadata fail without changing caller data.
TEST_CASE(iso_volume_geometry_rejects_mismatch_and_outside_extents) {
    const auto root = test_temp_dir("iso-volume-geometry");
    const auto archive = root / "input.iso";
    const auto original = iso_boundary_fixture(archive);
    constexpr std::size_t pvd = 16U * 2048U;
    constexpr std::array<std::uint16_t, 4> block_sizes{0U, 512U, 1024U, 4096U};
    for (const auto block_size : block_sizes) {
        auto bytes = original;
        put_both_endian_u16(bytes, pvd + 128U, block_size);
        write_iso_boundary_bytes(archive, bytes);
        require_iso_boundary_rejected(archive, root / ("block-" + std::to_string(block_size)), "logical block sizes");
    }
    for (const std::uint32_t blocks : {0U, 21U, 33U}) {
        auto bytes = original;
        put_both_endian_u32(bytes, pvd + 80U, blocks);
        write_iso_boundary_bytes(archive, bytes);
        require_iso_boundary_rejected(archive, root / ("volume-" + std::to_string(blocks)),
                                      blocks == 21U ? "extent extends past" : "declared volume size");
    }
    for (const std::size_t mismatch : {pvd + 130U, pvd + 84U}) {
        auto bytes = original;
        bytes.at(mismatch) ^= 1U;
        write_iso_boundary_bytes(archive, bytes);
        require_iso_boundary_rejected(archive, root / ("mismatch-" + std::to_string(mismatch)),
                                      "both-endian field mismatch");
    }
}

// Purpose: Exercise malformed directory fields and names through the complete ISO extraction boundary.
// Inputs: One-field mutations of independently framed root and member records.
// Outputs: Specific metadata errors precede publication and preserve all caller data.
TEST_CASE(iso_record_boundaries_reject_before_publication) {
    const auto root = test_temp_dir("iso-record-boundaries");
    const auto archive = root / "input.iso";
    const auto original = iso_boundary_fixture(archive);
    constexpr std::size_t pvd = 16U * 2048U;
    constexpr std::size_t file = 20U * 2048U + 104U;
    struct Mutation {
        std::size_t offset;
        unsigned char value;
        std::string_view category;
    };
    constexpr std::array mutations{
        Mutation{pvd + 156U, 0U, "root directory record length"},
        Mutation{pvd + 156U, 1U, "record is too short"},
        Mutation{pvd + 181U, 0U, "not a directory"},
        Mutation{file, 1U, "record length is invalid"},
        Mutation{file + 26U, 1U, "interleaved files"},
        Mutation{file + 27U, 1U, "interleaved files"},
        Mutation{file + 32U, 0U, "identifier length is invalid"},
        Mutation{file + 32U, 255U, "identifier length is invalid"},
        Mutation{file + 33U, '/', "path separator"},
        Mutation{file + 33U, '\\', "path separator"},
        Mutation{file + 6U, 1U, "both-endian field mismatch"},
        Mutation{pvd + 1U, 0U, "primary volume descriptor was not found"},
    };
    unsigned index = 0;
    for (const auto& mutation : mutations) {
        auto bytes = original;
        bytes.at(mutation.offset) = mutation.value;
        write_iso_boundary_bytes(archive, bytes);
        require_iso_boundary_rejected(archive, root / std::to_string(index++), mutation.category);
    }
}

// Purpose: Preserve caller cancellation and release the pinned ISO source before a subsequent extraction.
// Inputs: Valid image, existing destination data and a callback failing before the first entry is published.
// Outputs: Exact cancellation, unchanged old data, no debris, then complete byte-exact extraction on reuse.
TEST_CASE(iso_cancellation_preserves_destination_and_allows_reuse) {
    const auto root = test_temp_dir("iso-cancellation");
    const auto archive = root / "input.iso";
    write_iso_fixture(archive, IsoFixtureMode::Good);
    const auto destination = root / "out";
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "ROOT.TXT", std::ios::binary) << "original";
    unsigned callbacks = 0;
    bool cancelled = false;
    try {
        (void)flitzzip::extract_iso(archive, destination, true, [&](const flitzzip::ProgressSnapshot&) {
            ++callbacks;
            throw std::runtime_error("independent ISO cancellation");
        });
    } catch (const std::runtime_error& error) {
        REQUIRE_EQ(std::string(error.what()), "independent ISO cancellation");
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(callbacks, 1U);
    REQUIRE_EQ(read_text_file(destination / "ROOT.TXT"), "original");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
    // Rewriting also requires the previous operation's archive pin to have been released.
    write_iso_fixture(archive, IsoFixtureMode::Good);
    REQUIRE_EQ(flitzzip::extract_iso(archive, destination, true).entries, 3U);
    REQUIRE_EQ(read_text_file(destination / "ROOT.TXT"), "root payload\n");
    REQUIRE_EQ(read_text_file(destination / "DIR" / "README"), "nested payload\n");
}

namespace {

// Purpose: Require ISO admission failure before extraction progress, then prove source release and same-destination
// reuse. Inputs: Owned archive/destination, independently mutated bytes, complete good bytes and exact rejection
// category. Outputs: Preserves two caller files and the full destination inventory; restoring the archive recovers
// exact payloads.
void require_iso_admission_failure_and_recovery(const std::filesystem::path& archive,
                                                const std::filesystem::path& destination,
                                                std::span<const unsigned char> changed,
                                                std::span<const unsigned char> original, std::string_view diagnostic) {
    write_iso_boundary_bytes(archive, changed);
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "ROOT.TXT", std::ios::binary) << "retain original root";
    std::ofstream(destination / "sentinel.txt", std::ios::binary) << "retain unrelated caller data";
    unsigned extraction_callbacks = 0;
    bool rejected = false;
    try {
        (void)flitzzip::extract_iso(archive, destination, true, [&](const flitzzip::ProgressSnapshot& snapshot) {
            if (snapshot.total_bytes == 0U && snapshot.total_entries == 0U) {
                REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Extract);
                REQUIRE_EQ(snapshot.processed_bytes, 0U);
                REQUIRE_EQ(snapshot.completed_entries, 0U);
            } else {
                ++extraction_callbacks;
            }
        });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find(diagnostic) != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(extraction_callbacks, 0U);
    REQUIRE_EQ(read_text_file(destination / "ROOT.TXT"), "retain original root");
    REQUIRE_EQ(read_text_file(destination / "sentinel.txt"), "retain unrelated caller data");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               2);
    // Rewriting the same source must succeed only after the failed extraction releases its archive pin.
    write_iso_boundary_bytes(archive, original);
    const auto stats = flitzzip::extract_iso(archive, destination, true);
    REQUIRE_EQ(stats.entries, 3U);
    REQUIRE_EQ(stats.output_bytes,
               std::string_view("root payload\n").size() + std::string_view("nested payload\n").size());
    REQUIRE_EQ(read_text_file(destination / "ROOT.TXT"), "root payload\n");
    REQUIRE_EQ(read_text_file(destination / "DIR" / "README"), "nested payload\n");
    REQUIRE_EQ(read_text_file(destination / "sentinel.txt"), "retain unrelated caller data");
    REQUIRE_EQ(count_regular_files(destination), 3U);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               3);
}

}  // namespace

// Purpose: Reject partially aliased and empty ISO directory extents without reinterpreting admitted metadata bytes.
// Inputs: The independent 64 KiB ISO with adjacent root/child sectors, then one-field both-endian mutations.
// Outputs: Specific admission errors preserve caller files and staging inventory; original adjacency remains
// extractable.
TEST_CASE(iso_partial_directory_overlap_and_empty_extent_preserve_destination) {
    const auto root = test_temp_dir("iso-partial-directory-overlap");
    const auto archive = root / "input.iso";
    const auto original = iso_boundary_fixture(archive);
    constexpr std::size_t root_record = 16U * 2048U + 156U;
    constexpr std::size_t child_record = 20U * 2048U + 68U;
    REQUIRE_EQ(original.at(root_record + 10U), 0U);
    REQUIRE_EQ(original.at(root_record + 11U), 8U);
    REQUIRE_EQ(original.at(child_record + 2U), 21U);

    auto overlapping = original;
    // Root [20*2048,22*2048) now contains the child [21*2048,22*2048); no exact-offset cycle is used.
    put_both_endian_u32(overlapping, root_record + 10U, 2U * 2048U);
    require_iso_admission_failure_and_recovery(archive, root / "overlap", overlapping, original,
                                               "directory extents overlap or reinterpret the same bytes");

    auto empty = original;
    put_both_endian_u32(empty, child_record + 10U, 0U);
    require_iso_admission_failure_and_recovery(archive, root / "empty", empty, original,
                                               "ISO directory extent is empty");
}

// Some ISO writers assign an unused sector to a regular file whose declared size is zero.
TEST_CASE(iso_empty_file_ignores_placeholder_extent) {
    const auto root = test_temp_dir("iso-empty-file-extent");
    const auto archive = root / "input.iso";
    auto bytes = iso_boundary_fixture(archive);
    constexpr std::size_t root_file_record = 20U * 2048U + 104U;
    put_both_endian_u32(bytes, root_file_record + 2U, 0xFFFFFFF0U);
    put_both_endian_u32(bytes, root_file_record + 10U, 0U);
    write_iso_boundary_bytes(archive, bytes);

    const auto inventory = flitzzip::inspect_iso(archive);
    REQUIRE_EQ(inventory.members.size(), 3U);
    REQUIRE_EQ(inventory.members[1].path, "ROOT.TXT");
    REQUIRE_TRUE(!inventory.members[1].directory);
    REQUIRE_EQ(inventory.members[1].size, 0U);
    const auto output = root / "out";
    REQUIRE_TRUE(!std::filesystem::exists(output));
    const auto stats = flitzzip::extract_iso(archive, output, false);
    REQUIRE_EQ(stats.output_bytes, std::string_view("nested payload\n").size());
    REQUIRE_EQ(std::filesystem::file_size(output / "ROOT.TXT"), 0U);
    REQUIRE_EQ(read_text_file(output / "DIR" / "README"), "nested payload\n");
    std::filesystem::remove_all(root);
}

// Purpose: Reject identifiers emptied by numeric-version/trailing-dot normalization while preserving nonnumeric
// suffixes. Inputs: Independent canonical member records for FILE;A, ;1 and .;1, replacing only the final root file
// record. Outputs: FILE;A keeps exact name/bytes; empty normalized names cannot publish, and complete original bytes
// recover.
TEST_CASE(iso_normalized_empty_identifiers_reject_and_nonnumeric_versions_preserve_names) {
    const auto root = test_temp_dir("iso-normalized-empty-identifiers");
    const auto archive = root / "input.iso";
    const auto original = iso_boundary_fixture(archive);
    constexpr std::size_t file_record = 20U * 2048U + 104U;
    REQUIRE_EQ(original.at(file_record + 32U), std::string_view("ROOT.TXT;1").size());
    // Purpose: Substitute one independently serialized record. Inputs: Exact raw identifier. Outputs: Bounded ISO
    // bytes.
    const auto with_identifier = [&](std::string_view name) {
        auto bytes = original;
        const auto record = make_iso_record(kTestIsoRootFileSector,
                                            static_cast<std::uint32_t>(std::string_view("root payload\n").size()), 0U,
                                            iso_identifier(name));
        const auto capacity = static_cast<std::size_t>(original.at(file_record));
        REQUIRE_TRUE(record.size() <= capacity && file_record + capacity <= bytes.size());
        const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(file_record);
        std::fill_n(first, capacity, 0U);
        std::copy(record.begin(), record.end(), first);
        return bytes;
    };
    write_iso_boundary_bytes(archive, with_identifier("FILE;A"));
    const auto valid_output = root / "nonnumeric";
    const auto valid = flitzzip::extract_iso(archive, valid_output, false);
    REQUIRE_EQ(valid.entries, 3U);
    REQUIRE_EQ(read_text_file(valid_output / "FILE;A"), "root payload\n");
    REQUIRE_EQ(read_text_file(valid_output / "DIR" / "README"), "nested payload\n");
    REQUIRE_TRUE(!std::filesystem::exists(valid_output / "FILE"));
    REQUIRE_TRUE(!std::filesystem::exists(valid_output / "ROOT.TXT"));
    REQUIRE_EQ(count_regular_files(valid_output), 2U);

    unsigned index = 0;
    for (const std::string_view name : {";1", ".;1"}) {
        require_iso_admission_failure_and_recovery(archive, root / std::to_string(index++), with_identifier(name),
                                                   original, "ISO identifier normalizes to an empty name");
    }
}

namespace {

// Count verification checkpoints while checking the public observer and exact logical and physical totals.
// The fixture contains one directory and two files sharing the same start sector.
unsigned observe_iso_readback(const std::filesystem::path& archive, std::uint64_t logical_bytes) {
    unsigned checkpoints = 0;
    bool complete = false;
    const auto stats = flitzzip::verify_iso(archive, [&](const flitzzip::ProgressSnapshot& progress) {
        REQUIRE_TRUE(!complete);
        REQUIRE_EQ(progress.operation, flitzzip::OperationKind::Verify);
        if (progress.note == "Validating") {
            ++checkpoints;
            REQUIRE_EQ(progress.total_bytes, 0U);
            REQUIRE_EQ(progress.processed_bytes, 0U);
            REQUIRE_EQ(progress.total_entries, 0U);
            REQUIRE_EQ(progress.completed_entries, 0U);
        } else {
            complete = true;
            REQUIRE_EQ(progress.total_bytes, logical_bytes);
            REQUIRE_EQ(progress.processed_bytes, logical_bytes);
            REQUIRE_EQ(progress.total_entries, 3U);
            REQUIRE_EQ(progress.completed_entries, 3U);
        }
    });
    REQUIRE_TRUE(complete);
    REQUIRE_TRUE(checkpoints != 0U);
    REQUIRE_EQ(stats.input_bytes, std::filesystem::file_size(archive));
    REQUIRE_EQ(stats.output_bytes, logical_bytes);
    REQUIRE_EQ(stats.entries, 3U);
    REQUIRE_TRUE(!stats.gpu_used);
    return checkpoints;
}

// A rejected primary tree must only have published indeterminate validation snapshots.
void require_iso_verify_metadata_failure(const std::filesystem::path& archive, std::string_view diagnostic) {
    bool rejected = false;
    try {
        (void)flitzzip::verify_iso(archive, [](const flitzzip::ProgressSnapshot& progress) {
            REQUIRE_EQ(progress.operation, flitzzip::OperationKind::Verify);
            REQUIRE_EQ(progress.note, "Validating");
            REQUIRE_EQ(progress.completed_entries, 0U);
        });
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find(diagnostic) != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

}  // namespace

// A directory record must end inside its starting logical sector (ECMA-119, 7.8.1.2).
TEST_CASE(iso_directory_records_must_not_cross_logical_sector_boundaries) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("iso-directory-sector-boundary")};
    const auto archive = root.path / "sector-boundary.iso";
    constexpr auto directory_bytes = 2U * kTestIsoSectorBytes;
    for (const bool crossing : {true, false}) {
        std::vector<unsigned char> image(32U * kTestIsoSectorBytes, 0U);
        const auto current = make_iso_record(kTestIsoRootSector, directory_bytes, 2U, {0U});
        const auto parent = make_iso_record(kTestIsoRootSector, directory_bytes, 2U, {1U});
        REQUIRE_EQ(current.size(), 34U);
        REQUIRE_EQ(parent.size(), 34U);
        write_iso_descriptors(image, current);
        std::size_t cursor = 0;
        append_iso_directory_record(image, kTestIsoRootSector, cursor, current);
        append_iso_directory_record(image, kTestIsoRootSector, cursor, parent);
        for (unsigned index = 0; index < 8U; ++index) {
            auto record = make_iso_record(0U, 0U, 0U, iso_identifier("FILL" + std::to_string(index) + ";1"));
            const std::size_t padded_length = index == 7U ? (crossing ? 194U : 162U) : 254U;
            REQUIRE_TRUE(record.size() <= padded_length);
            // The System Use bytes are arbitrary zeroes and inside this record.
            record.resize(padded_length, 0U);
            record[0] = static_cast<unsigned char>(padded_length);
            append_iso_directory_record(image, kTestIsoRootSector, cursor, record);
        }
        const auto tail = make_iso_record(kTestIsoRootFileSector, 5U, 0U, iso_identifier("TAIL;1"));
        REQUIRE_EQ(tail.size(), 40U);
        REQUIRE_EQ(cursor, crossing ? 2040U : 2008U);
        if (crossing) {
            // Deliberately violate only the sector boundary, staying inside the directory extent.
            const auto offset = sector_offset(kTestIsoRootSector) + cursor;
            REQUIRE_TRUE(cursor + tail.size() <= directory_bytes);
            std::copy(tail.begin(), tail.end(), image.begin() + static_cast<std::ptrdiff_t>(offset));
        } else {
            append_iso_directory_record(image, kTestIsoRootSector, cursor, tail);
            REQUIRE_EQ(cursor, kTestIsoSectorBytes);
            std::size_t next_cursor = 0;
            append_iso_directory_record(image, kTestIsoRootSector + 1U, next_cursor,
                                        make_iso_record(kTestIsoNestedFileSector, 9U, 0U, iso_identifier("NEXT;1")));
            write_iso_payload(image, kTestIsoNestedFileSector, "neighbor\n");
        }
        write_iso_payload(image, kTestIsoRootFileSector, "tail\n");
        write_iso_boundary_bytes(archive, image);
        if (crossing) {
            constexpr std::string_view diagnostic = "directory record crosses a logical sector boundary";
            bool inspection_rejected = false;
            try {
                (void)flitzzip::inspect_iso(archive);
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_TRUE(std::string_view(error.what()).find(diagnostic) != std::string_view::npos);
                inspection_rejected = true;
            }
            REQUIRE_TRUE(inspection_rejected);
            require_iso_verify_metadata_failure(archive, diagnostic);
            require_iso_boundary_rejected(archive, root.path / "refused", diagnostic);
        } else {
            const auto inventory = flitzzip::inspect_iso(archive);
            REQUIRE_EQ(inventory.members.size(), 10U);
            const auto stats = flitzzip::verify_iso(archive);
            REQUIRE_EQ(stats.entries, 10U);
            REQUIRE_EQ(stats.output_bytes, 14U);
            const auto destination = root.path / "accepted";
            REQUIRE_EQ(flitzzip::extract_iso(archive, destination, false).entries, 10U);
            REQUIRE_EQ(read_text_file(destination / "TAIL"), "tail\n");
            REQUIRE_EQ(read_text_file(destination / "NEXT"), "neighbor\n");
        }
    }
}

// The PVD root record is exactly 34 bytes; the following descriptor field is not its System Use area.
TEST_CASE(iso_primary_root_record_cannot_extend_into_neighbor_descriptor_fields) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("iso-pvd-root-record-boundary")};
    const auto archive = root.path / "root-boundary.iso";
    auto original = iso_boundary_fixture(archive);
    constexpr std::size_t root_offset = 16U * kTestIsoSectorBytes + 156U;
    REQUIRE_EQ(original.at(root_offset), 34U);
    // The following byte belongs to the Volume Set Identifier, not the root record.
    original.at(root_offset + 34U) = 'V';
    constexpr std::array<unsigned char, 4> oversized_lengths{35U, 36U, 64U, 255U};
    constexpr std::string_view diagnostic = "root directory record length exceeds fixed descriptor field";
    for (const auto length : oversized_lengths) {
        auto bytes = original;
        bytes.at(root_offset) = length;
        write_iso_boundary_bytes(archive, bytes);
        bool inspection_rejected = false;
        try {
            (void)flitzzip::inspect_iso(archive);
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_TRUE(std::string_view(error.what()).find(diagnostic) != std::string_view::npos);
            inspection_rejected = true;
        }
        REQUIRE_TRUE(inspection_rejected);
        require_iso_verify_metadata_failure(archive, diagnostic);
        require_iso_boundary_rejected(archive, root.path / ("refused-" + std::to_string(length)), diagnostic);
    }
    write_iso_boundary_bytes(archive, original);
    REQUIRE_EQ(flitzzip::inspect_iso(archive).members.size(), 3U);
    REQUIRE_EQ(flitzzip::verify_iso(archive).entries, 3U);
    const auto destination = root.path / "accepted";
    REQUIRE_EQ(flitzzip::extract_iso(archive, destination, false).entries, 3U);
    REQUIRE_EQ(read_text_file(destination / "ROOT.TXT"), "root payload\n");
    REQUIRE_EQ(read_text_file(destination / "DIR" / "README"), "nested payload\n");
}

// Both named files use one multi-window extent. Adding a trailer does not change either file's logical size.
TEST_CASE(iso_verify_reads_shared_extents_once_and_reaches_the_physical_tail) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("iso-verify-shared-tail")};
    const auto archive = root.path / "shared.iso";
    auto header = iso_boundary_fixture(archive);
    constexpr std::uint32_t payload_sector = 24U;
    constexpr std::uint32_t payload_bytes = 12U * 65536U + 17U;
    constexpr std::uint32_t volume_sectors =
        payload_sector + (payload_bytes + kTestIsoSectorBytes - 1U) / kTestIsoSectorBytes;
    const auto volume_bytes = sector_offset(volume_sectors);
    put_both_endian_u32(header, sector_offset(kTestIsoPvdSector) + 80U, volume_sectors);
    const auto root_file = sector_offset(kTestIsoRootSector) + 104U;
    const auto nested_file = sector_offset(kTestIsoDirSector) + 68U;
    for (const auto offset : {root_file, nested_file}) {
        put_both_endian_u32(header, offset + 2U, payload_sector);
        put_both_endian_u32(header, offset + 10U, 0U);
    }
    write_iso_boundary_bytes(archive, header);
    std::filesystem::resize_file(archive, volume_bytes);
    const auto empty_file_checkpoints = observe_iso_readback(archive, 0U);

    put_both_endian_u32(header, root_file + 10U, payload_bytes);
    put_both_endian_u32(header, nested_file + 10U, payload_bytes);
    write_iso_boundary_bytes(archive, header);
    std::filesystem::resize_file(archive, volume_bytes);
    constexpr auto logical_bytes = 2ULL * payload_bytes;
    const auto shared_checkpoints = observe_iso_readback(archive, logical_bytes);
    REQUIRE_EQ(shared_checkpoints, empty_file_checkpoints);

    std::filesystem::resize_file(archive, volume_bytes + 8U * 65536U + 1U);
    struct TailInterrupted {};
    unsigned calls = 0;
    bool interrupted = false;
    try {
        (void)flitzzip::verify_iso(archive, [&](const flitzzip::ProgressSnapshot& progress) {
            REQUIRE_EQ(progress.note, "Validating");
            if (++calls == shared_checkpoints + 2U) {
                throw TailInterrupted{};
            }
        });
    } catch (const TailInterrupted&) {
        interrupted = true;
    }
    REQUIRE_TRUE(interrupted);
    const auto renamed = root.path / "retry.iso";
    std::filesystem::rename(archive, renamed);
    REQUIRE_TRUE(observe_iso_readback(renamed, logical_bytes) > shared_checkpoints + 2U);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root.path), std::filesystem::directory_iterator{}), 1);
    std::filesystem::remove_all(root.path);
}

// Volume membership is recorded twice in the PVD and in every directory record, including the root and dot entries.
TEST_CASE(iso_verify_requires_a_single_local_volume_and_releases_the_source_on_rejection) {
    const flitzzip_test::ScopedTestDirectory root{test_temp_dir("iso-verify-volume")};
    const auto archive = root.path / "volume.iso";
    const auto original = iso_boundary_fixture(archive);
    const auto pvd = sector_offset(kTestIsoPvdSector);
    const auto root_extent = sector_offset(kTestIsoRootSector);
    const auto require_extract_refusal = [&](std::string_view category) {
        const auto absent = root.path / "absent";
        const auto existing = root.path / "existing";
        const auto refused = [&](const std::filesystem::path& target, bool overwrite) {
            bool rejected = false;
            try {
                (void)flitzzip::extract_iso(archive, target, overwrite);
            } catch (const flitzzip::ArchiveError& error) {
                REQUIRE_TRUE(std::string_view(error.what()).find(category) != std::string_view::npos);
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
        };
        REQUIRE_TRUE(!std::filesystem::exists(absent));
        refused(absent, false);
        REQUIRE_TRUE(!std::filesystem::exists(absent));

        REQUIRE_TRUE(std::filesystem::create_directory(existing));
        std::ofstream(existing / "ROOT.TXT", std::ios::binary) << "preserve caller data";
        refused(existing, true);
        REQUIRE_EQ(read_text_file(existing / "ROOT.TXT"), "preserve caller data");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(existing),
                                 std::filesystem::directory_iterator{}),
                   1);
        std::filesystem::remove_all(existing);
    };
    for (const auto offset : {pvd + 120U, pvd + 124U, pvd + 156U + 28U, root_extent + 28U, root_extent + 34U + 28U,
                              root_extent + 104U + 28U, sector_offset(kTestIsoDirSector) + 68U + 28U}) {
        auto bytes = original;
        put_both_endian_u16(bytes, offset, 2U);
        write_iso_boundary_bytes(archive, bytes);
        const auto category = offset < pvd + 156U ? "single-volume" : "different volume";
        require_iso_verify_metadata_failure(archive, category);
        REQUIRE_EQ(flitzzip::inspect_iso(archive).members.size(), 3U);
        require_extract_refusal(category);
        bytes[offset + 3U] = 1U;
        write_iso_boundary_bytes(archive, bytes);
        require_iso_verify_metadata_failure(archive, "both-endian field mismatch");
        REQUIRE_EQ(flitzzip::inspect_iso(archive).members.size(), 3U);
        require_extract_refusal("both-endian field mismatch");
    }
    auto outside_volume = original;
    put_both_endian_u32(outside_volume, pvd + 80U, kTestIsoPvdSector);
    write_iso_boundary_bytes(archive, outside_volume);
    require_iso_verify_metadata_failure(archive, "primary volume descriptor lies outside");
    require_extract_refusal("primary volume descriptor lies outside");
    write_iso_boundary_bytes(archive, original);
    const auto stats = flitzzip::verify_iso(archive);
    REQUIRE_EQ(stats.entries, 3U);
    REQUIRE_EQ(stats.output_bytes,
               std::string_view("root payload\n").size() + std::string_view("nested payload\n").size());
    const auto valid = root.path / "valid";
    const auto restored = flitzzip::extract_iso(archive, valid, false);
    REQUIRE_EQ(restored.entries, stats.entries);
    REQUIRE_EQ(restored.output_bytes, stats.output_bytes);
    REQUIRE_EQ(read_text_file(valid / "ROOT.TXT"), "root payload\n");
    REQUIRE_EQ(read_text_file(valid / "DIR" / "README"), "nested payload\n");
    std::filesystem::remove_all(valid);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root.path), std::filesystem::directory_iterator{}), 1);
    std::filesystem::remove_all(root.path);
}

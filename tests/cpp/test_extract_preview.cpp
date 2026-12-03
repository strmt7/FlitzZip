#include "test_util.hpp"

#include "app/extract_preflight.hpp"
#include "app/extract_preview.hpp"
#include "zip/zip_adapter.hpp"

#include <array>
#include <fstream>
#include <optional>

namespace {

std::filesystem::path preview_zip(const std::filesystem::path& directory, const std::filesystem::path& source) {
    std::filesystem::create_directories(directory);
    const auto archive = directory / L"report.zip";
    flitzzip::compress_zip({source}, archive);
    return archive;
}

}  // namespace

TEST_CASE(extract_preview_groups_mixed_sources_under_their_actual_destinations) {
    const auto root = test_temp_dir("extract-preview-mixed");
    const auto source = root / L"notes.txt";
    std::ofstream(source, std::ios::binary) << "notes";
    const auto first = preview_zip(root / L"first", source);
    const auto second = preview_zip(root / L"second", source);
    const auto unlisted = root / L"plain.gz";
    std::ofstream(unlisted, std::ios::binary).write("\x1f\x8b\x08", 3);
    const auto broken = root / L"broken.zip";
    std::ofstream(broken, std::ios::binary) << "broken";
    const auto destination = root / L"restore";
    const std::vector<std::filesystem::path> sources{first, unlisted, broken, second};
    const auto result =
        flitzzip::app::preview_extract_archives(sources, destination, flitzzip::ArchivePathEncoding::Utf8, false);
    REQUIRE_EQ(result.row_count, 6U);
    REQUIRE_EQ(result.archives.size(), 4U);
    REQUIRE_TRUE(!std::filesystem::exists(destination));
    REQUIRE_EQ(result.archive_at_row(1).source, first);
    REQUIRE_EQ(result.archive_at_row(1).destination, destination / L"report");
    REQUIRE_EQ(result.archive_at_row(2).source, unlisted);
    REQUIRE_TRUE(!result.archives[1].inspection && result.archives[1].error.empty());
    REQUIRE_TRUE(!result.archives[2].inspection && !result.archives[2].error.empty());
    const auto& group = result.archive_at_row(5);
    REQUIRE_EQ(group.source, second);
    REQUIRE_EQ(group.destination, destination / L"report (2)");
    REQUIRE_EQ(group.total_members, 1U);
    REQUIRE_EQ(group.inspection->inventory.members.front().path, std::string("notes.txt"));
    REQUIRE_EQ(group.inspection->inventory.members.front().size, 5U);
    REQUIRE_TRUE(!group.inspection->inventory.members.front().directory);
    REQUIRE_EQ(group.inspection->destination->members.front(), flitzzip::DestinationStatus::Available);
}

// Purpose: Report a source that vanished after queue admission as a restore error.
// Inputs: The selected path formerly contained a stream without an inventory reader.
// Outputs: Preview and occupied-destination preflight report the same open failure without writing files.
TEST_CASE(extract_preview_reports_a_missing_unlisted_source_as_an_error) {
    const auto root = test_temp_dir("missing-unlisted-preview");
    const auto archive = root / "plain.gz";
    std::ofstream(archive, std::ios::binary).write("\x1f\x8b\x08", 3);
    const auto destination = root / "restore";
    const std::array sources{archive};
    const auto present = flitzzip::app::preview_extract_archives(sources, destination, std::nullopt, false);
    REQUIRE_TRUE(!present.archives.front().inspection && present.archives.front().error.empty());
    std::filesystem::remove(archive);
    const auto missing = flitzzip::app::preview_extract_archives(sources, destination, std::nullopt, false);
    REQUIRE_EQ(missing.row_count, 1U);
    REQUIRE_EQ(missing.archives.front().source, archive);
    REQUIRE_TRUE(!missing.archives.front().inspection && !missing.archives.front().error.empty());
    REQUIRE_TRUE(!std::filesystem::exists(destination));

    std::filesystem::create_directory(destination);
    const auto sentinel = destination / "keep.txt";
    std::ofstream(sentinel) << "keep";
    const std::array outputs{destination};
    bool reported = false;
    try {
        (void)flitzzip::app::review_extract_destinations(sources, outputs, std::nullopt);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_EQ(std::string(error.what()), missing.archives.front().error);
        reported = true;
    }
    REQUIRE_TRUE(reported);
    REQUIRE_EQ(std::filesystem::file_size(sentinel), 4U);
}

TEST_CASE(extract_preview_rechecks_existing_files_and_propagates_one_shot_cancellation) {
    const auto root = test_temp_dir("extract-preview-occupancy");
    const auto source = root / L"notes.txt";
    const auto obstructed = root / L"obstructed.txt";
    std::ofstream(source, std::ios::binary) << "notes";
    std::ofstream(obstructed, std::ios::binary) << "archive data";
    const auto archive = root / L"report.zip";
    flitzzip::compress_zip({source, obstructed}, archive);
    const std::array sources{archive};
    const auto destination = root / L"restore";
    std::filesystem::create_directory(destination);
    std::ofstream(destination / L"unrelated", std::ios::binary) << "keep";
    unsigned checks = 0;
    bool stopped = false;
    try {
        (void)flitzzip::app::preview_extract_archives(sources, destination, flitzzip::ArchivePathEncoding::Utf8, false,
                                                      [&] {
                                                          if (++checks == 3) {
                                                              throw std::logic_error("one stop");
                                                          }
                                                      });
    } catch (const std::logic_error& error) {
        stopped = std::string(error.what()) == "one stop";
    }
    REQUIRE_TRUE(stopped);
    const auto clear =
        flitzzip::app::preview_extract_archives(sources, destination, flitzzip::ArchivePathEncoding::Utf8, false);
    REQUIRE_EQ(clear.archives.front().destination, destination);
    REQUIRE_TRUE(!clear.archives.front().inspection->destination->has_conflicts());
    const auto target = destination / source.filename();
    std::ofstream(target, std::ios::binary) << "keep";
    const auto conflicting_folder = destination / obstructed.filename();
    std::filesystem::create_directory(conflicting_folder);
    for (const bool overwrite : {false, true}) {
        const auto result = flitzzip::app::preview_extract_archives(sources, destination,
                                                                    flitzzip::ArchivePathEncoding::Utf8, overwrite);
        const auto& group = result.archives.front();
        const auto& plan = *group.inspection->destination;
        REQUIRE_EQ(plan.root, flitzzip::DestinationStatus::ExistingDirectory);
        REQUIRE_EQ(group.existing_files, overwrite ? 0U : 1U);
        REQUIRE_EQ(plan.blocked_members, overwrite ? 1U : 2U);
        REQUIRE_EQ(plan.members.front(), overwrite ? flitzzip::DestinationStatus::ReplaceExistingFile
                                                   : flitzzip::DestinationStatus::ExistingFile);
        REQUIRE_EQ(plan.members.back(), flitzzip::DestinationStatus::ConflictingType);
        const auto description = flitzzip::app::extract_preview_row_description(result, group.first_row);
        const auto expected = overwrite ? L"2 entries  /  Blocked: 1  /  Replacements: 1"
                                        : L"2 entries  /  Blocked: 1  /  Existing files: 1";
        REQUIRE_TRUE(description.find(expected) != std::wstring::npos);
        REQUIRE_EQ(std::filesystem::file_size(target), 4U);
        REQUIRE_TRUE(std::filesystem::is_directory(conflicting_folder));
    }
}

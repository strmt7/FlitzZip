#include "app/extract_preflight.hpp"
#include "app/extraction_destinations.hpp"
#include "app/operation_destination.hpp"
#include "gzip/gzip_adapter.hpp"
#include "test_legacy_name.hpp"
#include "test_util.hpp"
#include "zip/zip_adapter.hpp"

#include <fstream>
#include <iomanip>

TEST_CASE(extraction_confirmation_requires_proven_empty_destination) {
    using flitzzip::app::extraction_destination_needs_confirmation;
    const auto root = test_temp_dir("extraction-confirmation");
    REQUIRE_TRUE(!extraction_destination_needs_confirmation(root / "absent"));
    REQUIRE_TRUE(!extraction_destination_needs_confirmation(root));
    const auto child = root / "child";
    std::filesystem::create_directory(child);
    REQUIRE_TRUE(extraction_destination_needs_confirmation(root));
    REQUIRE_TRUE(!extraction_destination_needs_confirmation(child));
    const auto file = child / "data";
    const HANDLE fixture =
        CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE_TRUE(fixture != INVALID_HANDLE_VALUE);
    REQUIRE_TRUE(CloseHandle(fixture) != FALSE);
    REQUIRE_TRUE(extraction_destination_needs_confirmation(file));
    REQUIRE_TRUE(extraction_destination_needs_confirmation(child));
    std::filesystem::remove_all(root);
}

TEST_CASE(operation_destination_uses_output_and_captured_preference_for_each_job_kind) {
    using flitzzip::OperationKind;
    using flitzzip::app::operation_destination_path;
    const auto directory = std::filesystem::path(u8"C:/output folder/\u03a9");
    const auto archive = directory / L"archive.flzip";
    for (const bool global : {false, true}) {
        for (const bool extraction : {false, true}) {
            REQUIRE_EQ(operation_destination_path(OperationKind::Compress, archive, global, extraction),
                       global ? directory : std::filesystem::path{});
            REQUIRE_EQ(operation_destination_path(OperationKind::Extract, directory, global, extraction),
                       (global || extraction) ? directory : std::filesystem::path{});
            REQUIRE_TRUE(operation_destination_path(OperationKind::Verify, archive, global, extraction).empty());
            REQUIRE_TRUE(operation_destination_path(OperationKind::Idle, archive, global, extraction).empty());
        }
    }
    REQUIRE_TRUE(operation_destination_path(OperationKind::Compress, {}, true, true).empty());
    REQUIRE_TRUE(operation_destination_path(OperationKind::Extract, {}, true, true).empty());
}

TEST_CASE(operation_destination_is_success_only_and_consumed_once) {
    flitzzip::app::OperationDestination completion;
    const auto folder = std::filesystem::path(u8"C:/output/\u03a9");
    REQUIRE_TRUE(completion.take().empty());
    completion.begin(folder);
    REQUIRE_TRUE(completion.take().empty());
    completion.complete(true);
    REQUIRE_EQ(completion.take(), folder);
    REQUIRE_TRUE(completion.take().empty());
    completion.complete(true);
    REQUIRE_TRUE(completion.take().empty());
    completion.begin(folder);
    completion.complete(false);
    REQUIRE_TRUE(completion.take().empty());
    completion.complete(true);
    REQUIRE_TRUE(completion.take().empty());
    completion.begin({});
    completion.complete(true);
    REQUIRE_TRUE(completion.take().empty());
}

TEST_CASE(operation_destination_new_job_drops_stale_output_and_owns_its_snapshot) {
    flitzzip::app::OperationDestination completion;
    std::filesystem::path folder = L"C:/original";
    completion.begin(folder);
    folder = L"C:/changed";
    completion.complete(true);
    REQUIRE_EQ(completion.take(), std::filesystem::path(L"C:/original"));
    completion.begin(folder);
    completion.complete(true);
    completion.begin(L"C:/next");
    REQUIRE_TRUE(completion.take().empty());
    completion.complete(true);
    REQUIRE_EQ(completion.take(), std::filesystem::path(L"C:/next"));
}

// Purpose: Preserve explicit single-archive destinations and reject inadmissible batch cardinality before I/O.
// Inputs: Empty, single and over-capacity archive lists with a caller-selected Unicode destination.
// Outputs: No outputs for no inputs; exact root for one archive; oversized batches fail explicitly.
TEST_CASE(extraction_outputs_preserve_single_root_and_enforce_queue_capacity) {
    const std::filesystem::path root(L"C:/selected destination/\u03a9");
    REQUIRE_TRUE(flitzzip::app::extraction_outputs_for_archives({}, root).empty());
    const std::vector<std::filesystem::path> single{L"incoming/archive.tar.gz"};
    REQUIRE_EQ(flitzzip::app::extraction_outputs_for_archives(single, root), std::vector<std::filesystem::path>{root});
    std::vector<std::filesystem::path> oversized(flitzzip::app::kMaxQueueItems + 1U, L"archive.zip");
    bool rejected = false;
    try {
        (void)flitzzip::app::extraction_outputs_for_archives(oversized, root);
    } catch (const flitzzip::ArchiveError& error) {
        rejected = std::string_view(error.what()).find("Queue item limit") != std::string_view::npos;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Keep case-equivalent archives and existing numeric suffixes in separate batch destinations.
// Inputs: Different source directories and formats with overlapping Windows filename identities.
// Outputs: Independently specified distinct names, preserving spelling and complete compound-extension removal.
TEST_CASE(extraction_outputs_disambiguate_case_and_existing_suffixes) {
    const std::filesystem::path root(L"C:/selected");
    const std::vector<std::filesystem::path> archives{L"one/Report.zip", L"two/report.TAR.GZ",
                                                      L"three/REPORT (2).flzip", L"four/Report.7z"};
    const std::vector<std::filesystem::path> expected{root / L"Report", root / L"report (2)", root / L"REPORT (2) (2)",
                                                      root / L"Report (3)"};
    REQUIRE_EQ(flitzzip::app::extraction_outputs_for_archives(archives, root), expected);
}

// Purpose: Check Unicode case collisions against real Windows directory identity and independent payload readback.
// Inputs: Two Latin and two Greek case-equivalent names, each assigned different same-name file contents.
// Outputs: Every planned directory is created separately and each original payload remains unchanged.
TEST_CASE(extraction_outputs_keep_unicode_case_collisions_physically_separate) {
    const auto root = test_temp_dir("batch-extraction-names");
    const std::vector<std::filesystem::path> archives{L"first/\u00c5ngstr\u00f6m.zip", L"second/\u00e5NGSTR\u00d6M.tar",
                                                      L"third/\u03a9.flzip", L"fourth/\u03c9.cpio"};
    const auto outputs = flitzzip::app::extraction_outputs_for_archives(archives, root);
    REQUIRE_EQ(outputs.size(), archives.size());
    const std::vector<std::wstring> names{L"\u00c5ngstr\u00f6m", L"\u00e5NGSTR\u00d6M (2)", L"\u03a9", L"\u03c9 (2)"};
    for (std::size_t index = 0; index < outputs.size(); ++index) {
        REQUIRE_EQ(outputs[index].filename().native(), names[index]);
        REQUIRE_EQ(outputs[index].parent_path(), root);
        REQUIRE_TRUE(std::filesystem::create_directory(outputs[index]));
        std::ofstream file(outputs[index] / "same.txt", std::ios::binary);
        file << "independent payload " << index;
        file.close();
        REQUIRE_TRUE(file.good());
    }
    for (std::size_t index = 0; index < outputs.size(); ++index) {
        std::ifstream file(outputs[index] / "same.txt", std::ios::binary);
        const std::string actual{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        REQUIRE_EQ(actual, "independent payload " + std::to_string(index));
        for (std::size_t earlier = 0; earlier < index; ++earlier) {
            REQUIRE_TRUE(!std::filesystem::equivalent(outputs[earlier], outputs[index]));
        }
    }
    std::filesystem::remove_all(root);
}

// Purpose: Keep duplicate suffixes within the Windows component limit without breaking supplementary characters.
// Inputs: Twelve maximum-length archive filenames whose last stem character occupies a UTF-16 pair.
// Outputs: Real distinct directories, valid UTF-16, and full suffixes including the two-digit transition.
TEST_CASE(extraction_outputs_bound_long_unicode_components_and_suffixes) {
    const auto root = test_temp_dir("batch-long-extraction-names");
    const auto base = std::wstring(249U, L'x') + L"\U0001f4c1";
    const std::vector<std::filesystem::path> archives(12U, base + L".zip");
    const auto outputs = flitzzip::app::extraction_outputs_for_archives(archives, root);
    REQUIRE_EQ(outputs.size(), archives.size());
    REQUIRE_EQ(outputs[0].filename().native(), base);
    REQUIRE_EQ(outputs[8].filename().native(), base + L" (9)");
    REQUIRE_EQ(outputs[9].filename().native(), std::wstring(249U, L'x') + L" (10)");
    for (const auto& output : outputs) {
        const auto component = output.filename().native();
        REQUIRE_TRUE(component.size() <= 255U);
        REQUIRE_TRUE(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, component.data(),
                                         static_cast<int>(component.size()), nullptr, 0, nullptr, nullptr) > 0);
        REQUIRE_TRUE(std::filesystem::create_directory(output));
    }
    std::filesystem::remove_all(root);
}

// Purpose: Retain derived-name sanitization while disambiguating names that become equal after sanitization.
// Inputs: Forbidden filename characters, empty visible stems, and an unknown-extension input.
// Outputs: Independently specified relative components; no component escapes the selected parent.
TEST_CASE(extraction_outputs_disambiguate_sanitized_names) {
    const std::filesystem::path root(L"C:/selected");
    const std::vector<std::filesystem::path> archives{L"alpha?.zip", L"alpha*.tar", L"...", L"  .tar", L"plain.custom"};
    const std::vector<std::filesystem::path> expected{root / L"alpha_", root / L"alpha_ (2)", root / L"archive",
                                                      root / L"archive (2)", root / L"plain"};
    REQUIRE_EQ(flitzzip::app::extraction_outputs_for_archives(archives, root), expected);
}

// Purpose: Admit the full Queue capacity without losing input order or assigning shared output paths.
// Inputs: Maximum-sized batches of distinct and identical stems; no filesystem payload is created.
// Outputs: Exactly one stable caller-rooted destination per input, including both boundary items.
TEST_CASE(extraction_outputs_admit_the_complete_queue_capacity) {
    std::vector<std::filesystem::path> archives;
    archives.reserve(flitzzip::app::kMaxQueueItems);
    for (std::size_t index = 0; index < flitzzip::app::kMaxQueueItems; ++index) {
        archives.emplace_back(std::to_wstring(index) + L".zip");
    }
    const std::filesystem::path root(L"C:/selected");
    const auto outputs = flitzzip::app::extraction_outputs_for_archives(archives, root);
    REQUIRE_EQ(outputs.size(), archives.size());
    for (std::size_t index = 0; index < outputs.size(); ++index) {
        REQUIRE_EQ(outputs[index], root / std::to_wstring(index));
    }
    archives.assign(flitzzip::app::kMaxQueueItems, L"same.zip");
    const auto duplicates = flitzzip::app::extraction_outputs_for_archives(archives, root);
    REQUIRE_EQ(duplicates.size(), archives.size());
    REQUIRE_EQ(duplicates.front(), root / L"same");
    for (std::size_t index = 1; index < duplicates.size(); ++index) {
        REQUIRE_EQ(duplicates[index], root / (L"same (" + std::to_wstring(index + 1U) + L")"));
    }
}

// Purpose: Match archive entries against their own destinations before an Extract worker can replace anything.
// Inputs: A real ZIP and Gzip share a stem; their checked destinations include unrelated files and a Unicode match.
// Outputs: Available, replaceable and unlisted outputs stay distinct, including the suffix allocated to the Gzip.
TEST_CASE(extraction_review_names_only_matching_files_and_preserves_mixed_batch_fallback) {
    using namespace flitzzip;
    using namespace flitzzip::app;
    const auto root = test_temp_dir("extract-member-review");
    const auto member = root / L"r\u00e9sum\u00e9.txt";
    const auto other = root / L"second.txt";
    std::ofstream(member, std::ios::binary) << "archive member";
    std::ofstream(other, std::ios::binary) << "second member";
    const auto zip = root / L"same.zip";
    const auto gzip = root / L"same.gz";
    compress_zip({member, other}, zip);
    compress_gzip_file(member, gzip);
    const std::vector<std::filesystem::path> archives{zip, gzip};
    const auto destination = root / L"output";
    const auto outputs = extraction_outputs_for_archives(archives, destination);
    const auto review = [&] {
        return review_extract_destinations(archives, outputs, ArchivePathEncoding::HostCodePage);
    };
    REQUIRE_TRUE(!review().needs_confirmation());
    REQUIRE_TRUE(!std::filesystem::exists(destination));
    std::filesystem::create_directories(outputs[0]);
    std::ofstream(destination / L"parent-only.txt") << "parent";
    std::ofstream(outputs[0] / L"unrelated.txt") << "unrelated";
    REQUIRE_TRUE(!review().needs_confirmation());
    const auto match = outputs[0] / member.filename();
    std::ofstream(match, std::ios::binary) << "keep";
    auto decision = review();
    REQUIRE_EQ(decision.replacements, 1U);
    REQUIRE_EQ(decision.first_replacement, match);
    REQUIRE_TRUE(decision.unlisted_destination.empty());
    std::ifstream unchanged(match, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(unchanged), {}), "keep");
    unchanged.close();
    std::ofstream(outputs[0] / other.filename(), std::ios::binary) << "keep second";
    std::filesystem::create_directories(outputs[1]);
    std::ofstream(outputs[1] / L"unrelated.txt") << "unlisted";
    decision = review();
    REQUIRE_TRUE(decision.needs_confirmation());
    REQUIRE_EQ(decision.replacements, 2U);
    REQUIRE_EQ(decision.unlisted_destination, destination / L"same (2)");
    REQUIRE_TRUE(decision.explanation().find(L"2 existing files") != std::wstring::npos);
    std::filesystem::remove(match);
    std::filesystem::remove(outputs[0] / other.filename());
    decision = review();
    REQUIRE_TRUE(decision.needs_confirmation());
    REQUIRE_EQ(decision.replacements, 0U);
    REQUIRE_TRUE(decision.first_replacement.empty());
    REQUIRE_EQ(decision.unlisted_destination, outputs[1]);
    std::filesystem::remove_all(root);
}

// Purpose: Keep an overwrite dialog from offering to resolve a blocked member, parent or source archive.
// Inputs: An occupied unlisted output followed by a ZIP with independently controlled output objects.
// Outputs: The exact obstructed path is reported before either output changes; cancellation retains its exception.
TEST_CASE(extraction_review_blocks_irreconcilable_paths_before_mixed_batch_writes) {
    using namespace flitzzip;
    using namespace flitzzip::app;
    const auto root = test_temp_dir("extract-blocked-review");
    const auto source_dir = root / L"folder";
    std::filesystem::create_directory(source_dir);
    const auto member = source_dir / L"item.txt";
    std::ofstream(member) << "archive member";
    const auto zip = root / L"input.zip";
    const auto gzip = root / L"data.gz";
    compress_zip({source_dir}, zip);
    compress_gzip_file(member, gzip);
    const std::vector<std::filesystem::path> archives{gzip, zip};
    const auto outputs = extraction_outputs_for_archives(archives, root / L"out");
    std::filesystem::create_directories(outputs[0]);
    const auto sentinel = outputs[0] / L"untouched";
    std::ofstream(sentinel, std::ios::binary) << "keep";
    const auto review = [&](const ProgressCheckpoint& checkpoint = {}) {
        return review_extract_destinations(archives, outputs, ArchivePathEncoding::Utf8, checkpoint);
    };
    const auto require_blocked = [&](const std::filesystem::path& target, std::string_view reason) {
        std::string diagnostic;
        try {
            (void)review();
        } catch (const ArchiveError& error) {
            diagnostic = error.what();
        }
        const auto path = path_diagnostic_utf8(target);
        if (diagnostic.find(path) == std::string::npos || diagnostic.find(reason) == std::string::npos) {
            throw std::runtime_error("Expected " + path + " (" + std::string(reason) + "), got " + diagnostic);
        }
        REQUIRE_EQ(std::filesystem::file_size(sentinel), 4U);
    };
    const auto blocked_parent = root / L"parent-file";
    std::ofstream(blocked_parent) << "keep parent";
    const auto blocked_outputs = extraction_outputs_for_archives(archives, blocked_parent);
    std::string root_diagnostic;
    try {
        (void)review_extract_destinations(archives, blocked_outputs, ArchivePathEncoding::Utf8);
    } catch (const ArchiveError& error) {
        root_diagnostic = error.what();
    }
    REQUIRE_TRUE(root_diagnostic.find(path_diagnostic_utf8(blocked_outputs.front())) != std::string::npos);
    REQUIRE_TRUE(root_diagnostic.find("a parent is not a directory") != std::string::npos);
    std::ofstream(outputs[1]) << "root file";
    require_blocked(outputs[1], "incompatible type");
    std::filesystem::remove(outputs[1]);
    const auto directory = outputs[1] / source_dir.filename();
    const auto target = directory / member.filename();
    std::filesystem::create_directories(target);
    require_blocked(target, "incompatible type");
    std::filesystem::remove_all(target);
    REQUIRE_TRUE(!review().replacements);
    REQUIRE_TRUE(CreateHardLinkW(target.c_str(), zip.c_str(), nullptr) != FALSE);
    require_blocked(target, "source archive");
    std::filesystem::remove(target);
    std::filesystem::remove(directory);
    std::ofstream(directory) << "blocked parent";
    require_blocked(directory, "incompatible type");
    bool cancelled = false;
    unsigned checkpoints = 0;
    try {
        (void)review([&] {
            if (++checkpoints == 3) {
                throw std::runtime_error("stop during preflight");
            }
        });
    } catch (const std::runtime_error& error) {
        cancelled = std::string_view(error.what()) == "stop during preflight";
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(checkpoints, 3U);
    REQUIRE_EQ(std::filesystem::file_size(sentinel), 4U);
    std::filesystem::remove_all(root);
}

// Purpose: Apply the Extract page's selected filename encoding to the same member path the reader will restore.
// Inputs: One independently written short-name AR with an exactly representable host-code-page filename.
// Outputs: The ordinary existing Unicode file is named as a replacement and retains its original contents.
TEST_CASE(extraction_review_matches_explicit_legacy_member_encoding) {
    using namespace flitzzip;
    const auto root = test_temp_dir("extract-legacy-review");
    const auto [raw, decoded] = test_legacy_archive_name();
    const std::array<std::filesystem::path, 1> archives{root / L"input.ar"};
    const std::array<std::filesystem::path, 1> outputs{root / L"out"};
    {
        std::ofstream ar(archives.front(), std::ios::binary);
        ar << "!<arch>\n"
           << std::left << std::setw(16) << (raw + '/') << std::setw(12) << 0 << std::setw(6) << 0 << std::setw(6) << 0
           << std::setw(8) << "100644" << std::setw(10) << 2 << "`\nOK";
        REQUIRE_TRUE(ar.good());
    }
    std::filesystem::create_directory(outputs.front());
    const auto target = outputs.front() / decoded;
    std::ofstream(target, std::ios::binary) << "existing";
    const auto review =
        flitzzip::app::review_extract_destinations(archives, outputs, ArchivePathEncoding::HostCodePage);
    REQUIRE_EQ(review.replacements, 1U);
    REQUIRE_EQ(review.first_replacement, target);
    REQUIRE_TRUE(review.unlisted_destination.empty());
    std::ifstream input(target, std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), {}), "existing");
    input.close();
    std::filesystem::remove_all(root);
}

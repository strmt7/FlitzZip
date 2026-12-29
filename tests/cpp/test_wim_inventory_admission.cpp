#include "test_util.hpp"

#include "wim/wim_inventory_admission.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using flitzzip::wim_detail::DefaultStreamFacts;
using flitzzip::wim_detail::EntryKindFacts;
using flitzzip::wim_detail::WimMetadata;

struct AdmissionFixture {
    WimMetadata metadata;
    std::vector<flitzzip::ArchivePathValidationEntry> validation;
    std::vector<char> callbacks;

    void record(std::uint32_t image, bool multi, std::uint64_t depth, EntryKindFacts kind, DefaultStreamFacts stream,
                std::string path, std::uint64_t size, std::optional<flitzzip::ArchiveTimestamp> time = {}) {
        flitzzip::wim_detail::record_wim_entry(
            metadata, validation, image, multi, depth, kind,
            [&] {
                callbacks.push_back('f');
                return stream;
            },
            [&] {
                callbacks.push_back('p');
                return path;
            },
            [&] {
                callbacks.push_back('s');
                return size;
            },
            [&] {
                callbacks.push_back('t');
                return time;
            });
    }
};

template <typename Error, typename Action> void require_wim_error(Action action, std::string_view expected) {
    bool rejected = false;
    try {
        action();
    } catch (const Error& error) {
        REQUIRE_EQ(std::string_view(error.what()), expected);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

std::string markers(const AdmissionFixture& fixture) {
    return {fixture.callbacks.begin(), fixture.callbacks.end()};
}

constexpr EntryKindFacts regular{false, false, 1U, 0U};
constexpr EntryKindFacts directory{false, true, 1U, 0U};
constexpr DefaultStreamFacts present{false, false};

}  // namespace

TEST_CASE(wim_provider_neutral_inventory_preserves_image_paths_sizes_and_times) {
    AdmissionFixture fixture;
    fixture.metadata.image_count = 2U;
    const auto time = flitzzip::ArchiveTimestamp{flitzzip::ArchiveTimestamp::duration{123}};
    fixture.record(0U, false, 0U, {true, false, 9U, 9U}, {true, true}, "", 99U);
    REQUIRE_TRUE(fixture.callbacks.empty() && fixture.metadata.entries.empty());
    fixture.record(1U, true, 1U, directory, {true, true}, "\\dir", 99U, time);
    fixture.record(1U, true, 2U, regular, present, "\\dir\\a.bin", 7U, time);
    fixture.record(2U, true, 1U, regular, present, "/leaf", 11U);
    REQUIRE_EQ(markers(fixture), "ptfpstfpst");
    REQUIRE_EQ(fixture.metadata.image_count, 2U);
    REQUIRE_EQ(fixture.metadata.entries.size(), 3U);
    REQUIRE_EQ(fixture.metadata.total_file_bytes, 18U);
    REQUIRE_EQ(fixture.metadata.path_metadata_bytes, 112U);
    const auto& d = fixture.metadata.entries.at(0U);
    const auto& f = fixture.metadata.entries.at(1U);
    const auto& g = fixture.metadata.entries.at(2U);
    REQUIRE_EQ(d.image, 1U);
    REQUIRE_EQ(d.source_path, "dir");
    REQUIRE_EQ(d.output_path, "image-1/dir");
    REQUIRE_TRUE(d.directory && d.modified == time);
    REQUIRE_EQ(d.size, 0U);
    REQUIRE_EQ(f.source_path, "dir/a.bin");
    REQUIRE_EQ(f.output_path, "image-1/dir/a.bin");
    REQUIRE_TRUE(!f.directory && f.modified == time);
    REQUIRE_EQ(f.size, 7U);
    REQUIRE_EQ(g.image, 2U);
    REQUIRE_EQ(g.output_path, "image-2/leaf");
    REQUIRE_EQ(g.size, 11U);
    REQUIRE_TRUE(!g.modified);
    REQUIRE_EQ(fixture.validation.size(), fixture.metadata.entries.size());
    for (std::size_t i = 0U; i < fixture.validation.size(); ++i) {
        REQUIRE_EQ(fixture.validation[i].path, fixture.metadata.entries[i].output_path);
        REQUIRE_EQ(fixture.validation[i].directory, fixture.metadata.entries[i].directory);
        REQUIRE_EQ(fixture.validation[i].encoding, flitzzip::ArchivePathEncoding::Utf8);
    }
    flitzzip::validate_archive_path_set(fixture.validation);

    AdmissionFixture single;
    single.metadata.image_count = 1U;
    single.record(1U, false, 2U, regular, present, "\\folder\\a.bin", 5U);
    REQUIRE_EQ(single.metadata.entries[0].source_path, "folder/a.bin");
    REQUIRE_EQ(single.metadata.entries[0].output_path, "folder/a.bin");
    REQUIRE_EQ(single.metadata.path_metadata_bytes, 48U);
    REQUIRE_EQ(markers(single), "fpst");
}

TEST_CASE(wim_provider_neutral_inventory_refuses_unsafe_facts_before_provider_callbacks) {
    AdmissionFixture fixture;
    fixture.metadata.image_count = 1U;
    require_wim_error<flitzzip::ArchiveError>([&] { fixture.record(2U, false, 1U, regular, present, "file", 1U); },
                                              "WIM scanner image context is invalid");
    require_wim_error<flitzzip::ArchiveError>([&] { fixture.record(1U, true, 1U, regular, present, "file", 1U); },
                                              "WIM scanner image context is invalid");
    require_wim_error<flitzzip::ArchiveError>(
        [&] { fixture.record(1U, false, flitzzip::kMaxArchivePathComponents + 1U, regular, present, "file", 1U); },
        "WIM entry depth exceeds FlitzZip resource limit");
    require_wim_error<flitzzip::SecurityError>(
        [&] { fixture.record(1U, false, 1U, {true, false, 1U, 0U}, present, "file", 1U); },
        "WIM entry uses unsupported Windows file attributes");
    require_wim_error<flitzzip::SecurityError>(
        [&] { fixture.record(1U, false, 1U, {false, false, 2U, 0U}, present, "file", 1U); },
        "WIM hard links are not supported");
    require_wim_error<flitzzip::SecurityError>(
        [&] { fixture.record(1U, false, 1U, {false, false, 1U, 1U}, present, "file", 1U); },
        "WIM alternate data streams are not supported");
    REQUIRE_TRUE(fixture.callbacks.empty() && fixture.metadata.entries.empty() && fixture.validation.empty());
    require_wim_error<flitzzip::SecurityError>(
        [&] { fixture.record(1U, false, 1U, regular, {true, false}, "file", 1U); },
        "WIM regular file has an unexpected named default stream");
    require_wim_error<flitzzip::ArchiveError>(
        [&] { fixture.record(1U, false, 1U, regular, {false, true}, "file", 1U); },
        "WIM file payload resource is missing");
    REQUIRE_EQ(markers(fixture), "ff");
    REQUIRE_TRUE(fixture.metadata.entries.empty() && fixture.validation.empty());
}

TEST_CASE(wim_provider_neutral_inventory_refuses_paths_and_charges_before_publication) {
    AdmissionFixture fixture;
    fixture.metadata.image_count = 1U;
    require_wim_error<flitzzip::SecurityError>(
        [&] { fixture.record(1U, false, 1U, regular, present, "\\\\server\\file", 1U); },
        "WIM entry uses a UNC-like path");
    REQUIRE_EQ(markers(fixture), "fp");
    REQUIRE_TRUE(fixture.metadata.entries.empty() && fixture.validation.empty());
    fixture.callbacks.clear();
    fixture.metadata.path_metadata_bytes = flitzzip::kMaxArchivePathMetadataBytes;
    require_wim_error<flitzzip::ArchiveError>([&] { fixture.record(1U, false, 1U, regular, present, "file", 1U); },
                                              "WIM retained source path metadata exceeds FlitzZip path metadata limit");
    REQUIRE_EQ(markers(fixture), "fp");
    REQUIRE_TRUE(fixture.metadata.entries.empty() && fixture.validation.empty());
    fixture.callbacks.clear();
    fixture.metadata.path_metadata_bytes = 0U;
    fixture.metadata.total_file_bytes = flitzzip::kMaxPipelineMemoryBytes;
    require_wim_error<flitzzip::ArchiveError>([&] { fixture.record(1U, false, 1U, regular, present, "file", 1U); },
                                              "WIM uncompressed payload exceeds FlitzZip resource limit");
    REQUIRE_EQ(markers(fixture), "fps");
    REQUIRE_TRUE(fixture.metadata.entries.empty() && fixture.validation.empty());
    REQUIRE_EQ(flitzzip::wim_detail::checked_add_wim_bytes(flitzzip::kMaxPipelineMemoryBytes - 1U, 1U),
               flitzzip::kMaxPipelineMemoryBytes);
    require_wim_error<flitzzip::ArchiveError>(
        [&] { (void)flitzzip::wim_detail::checked_add_wim_bytes(std::numeric_limits<std::uint64_t>::max(), 1U); },
        "WIM uncompressed payload byte count overflows");
}

TEST_CASE(wim_materialization_paths_preserve_logical_names_and_image_namespaces) {
    const auto check = [](const AdmissionFixture& fixture, bool expect_alias) {
        flitzzip::validate_archive_path_set(fixture.validation);
        std::size_t checkpoints = 0;
        bool alias = false;
        try {
            flitzzip::wim_detail::validate_wim_materialization_paths(fixture.metadata, [&] { ++checkpoints; });
        } catch (const flitzzip::SecurityError& error) {
            const auto message = std::string_view(error.what());
            alias = message.find("ambiguous Windows leading-space aliases") != std::string_view::npos;
        }
        REQUIRE_EQ(alias, expect_alias);
        REQUIRE_EQ(checkpoints, fixture.metadata.entries.size());
        for (std::size_t i = 0; i < fixture.metadata.entries.size(); ++i) {
            REQUIRE_EQ(fixture.metadata.entries[i].output_path, fixture.validation[i].path);
            REQUIRE_EQ(fixture.metadata.entries[i].directory, fixture.validation[i].directory);
        }
        flitzzip::validate_archive_path_set(fixture.validation);
    };

    AdmissionFixture leaf;
    leaf.metadata.image_count = 1U;
    leaf.record(1U, false, 1U, regular, present, "plain.txt", 1U);
    leaf.record(1U, false, 1U, regular, present, " plain.txt", 1U);
    REQUIRE_EQ(leaf.metadata.entries[1].source_path, " plain.txt");
    check(leaf, true);

    AdmissionFixture nested;
    nested.metadata.image_count = 1U;
    nested.record(1U, false, 1U, directory, present, "dir", 0U);
    nested.record(1U, false, 2U, regular, present, "dir/one.txt", 1U);
    nested.record(1U, false, 1U, directory, present, " dir", 0U);
    nested.record(1U, false, 2U, regular, present, " dir/two.txt", 1U);
    check(nested, true);

    AdmissionFixture same_image;
    same_image.metadata.image_count = 2U;
    same_image.record(1U, true, 1U, regular, present, "plain.txt", 1U);
    same_image.record(1U, true, 1U, regular, present, " plain.txt", 1U);
    same_image.record(2U, true, 1U, regular, present, "other.txt", 1U);
    REQUIRE_EQ(same_image.metadata.entries[1].output_path, "image-1/ plain.txt");
    check(same_image, true);

    AdmissionFixture separate_images;
    separate_images.metadata.image_count = 2U;
    separate_images.record(1U, true, 1U, regular, present, " plain.txt", 1U);
    separate_images.record(2U, true, 1U, regular, present, "plain.txt", 1U);
    REQUIRE_EQ(separate_images.metadata.entries[0].output_path, "image-1/ plain.txt");
    REQUIRE_EQ(separate_images.metadata.entries[1].output_path, "image-2/plain.txt");
    check(separate_images, false);

    AdmissionFixture positive;
    positive.metadata.image_count = 1U;
    positive.record(1U, false, 1U, regular, present, " leading.txt", 1U);
    positive.record(1U, false, 1U, regular, present, "two words.txt", 1U);
    check(positive, false);
    REQUIRE_EQ(positive.metadata.entries[0].source_path, " leading.txt");
    REQUIRE_EQ(positive.metadata.entries[0].output_path, " leading.txt");
}

TEST_CASE(wim_provider_neutral_inventory_keeps_complete_path_set_and_count_gates) {
    AdmissionFixture fixture;
    fixture.metadata.image_count = 1U;
    fixture.record(1U, false, 1U, regular, present, "\\same", 1U);
    fixture.record(1U, false, 1U, regular, present, "/same", 1U);
    bool duplicate_rejected = false;
    try {
        flitzzip::validate_archive_path_set(fixture.validation);
    } catch (const flitzzip::SecurityError&) {
        duplicate_rejected = true;
    }
    REQUIRE_TRUE(duplicate_rejected);

    AdmissionFixture capacity;
    capacity.metadata.image_count = 1U;
    capacity.metadata.entries.resize(flitzzip::kMaxArchiveEntries);
    require_wim_error<flitzzip::ArchiveError>([&] { capacity.record(1U, false, 1U, regular, present, "file", 1U); },
                                              "WIM entry count exceeds FlitzZip resource limit");
    REQUIRE_TRUE(capacity.callbacks.empty() && capacity.validation.empty());
    REQUIRE_EQ(capacity.metadata.entries.size(), flitzzip::kMaxArchiveEntries);
}

#pragma once

#include "test_flzip_helpers.hpp"

#include "core/archive.hpp"
#include "core/progress.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace flitzzip_test {

// Observe the last completed entry separately from final byte progress. All
// fixture files must exist by the extraction completion notification.
template <class Create, class Extract>
void require_archive_entry_completion(const char* label, bool extracting, Create create, Extract extract) {
    ScopedTestDirectory cleanup{test_temp_dir(label)};
    const auto source = cleanup.path / "input";
    const auto archive = cleanup.path / "input.archive";
    const auto output = cleanup.path / "output";
    std::filesystem::create_directory(source);
    const std::string expected = "final member";
    std::ofstream(source / "data.bin", std::ios::binary) << expected;
    std::ofstream(source / "empty.bin", std::ios::binary).close();
    flitzzip::ProgressSnapshot last;
    const flitzzip::ProgressCallback observer = [&](const auto& snapshot) {
        if (snapshot.total_entries == 0U) {
            return;
        }
        REQUIRE_EQ(snapshot.total_entries, 3U);
        REQUIRE_EQ(snapshot.total_bytes, expected.size());
        REQUIRE_TRUE(snapshot.completed_entries >= last.completed_entries && snapshot.completed_entries <= 3U);
        REQUIRE_TRUE(snapshot.processed_bytes >= last.processed_bytes && snapshot.processed_bytes <= expected.size());
        last = snapshot;
        if (extracting && snapshot.completed_entries == 3U) {
            REQUIRE_TRUE(std::filesystem::is_regular_file(output / "input" / "data.bin"));
            REQUIRE_TRUE(std::filesystem::is_regular_file(output / "input" / "empty.bin"));
        }
    };
    const auto created = create(std::vector<std::filesystem::path>{source}, archive,
                                extracting ? flitzzip::ProgressCallback{} : observer);
    REQUIRE_EQ(created.entries, 3U);
    if (!extracting) {
        REQUIRE_EQ(last.operation, flitzzip::OperationKind::Compress);
        REQUIRE_EQ(last.completed_entries, 3U);
        REQUIRE_EQ(last.processed_bytes, expected.size());
    }
    const auto restored = extract(archive, output, false, extracting ? observer : flitzzip::ProgressCallback{});
    REQUIRE_EQ(restored.entries, 3U);
    REQUIRE_EQ(restored.output_bytes, expected.size());
    if (extracting) {
        REQUIRE_EQ(last.operation, flitzzip::OperationKind::Extract);
        REQUIRE_EQ(last.completed_entries, 3U);
        REQUIRE_EQ(last.processed_bytes, expected.size());
    }
    {
        std::ifstream input(output / "input" / "data.bin", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()), expected);
    }
    REQUIRE_EQ(std::filesystem::file_size(output / "input" / "empty.bin"), 0U);
    std::filesystem::remove_all(cleanup.path);
}

// A checked writer must verify its closed private archive while the caller still
// sees the previous destination. Exercise cancellation before and at completion,
// exact retry, and directory accounting for each container's wire format.
template <class Create, class Extract>
void require_container_write_readback(const char* label, std::uint64_t expected_entries, Create create,
                                      Extract extract) {
    ScopedTestDirectory cleanup{test_temp_dir(label)};
    const auto source = cleanup.path / "tree";
    const auto archive = cleanup.path / "private-format.bin";
    const auto restored = cleanup.path / "restored";
    std::filesystem::create_directories(source / "empty-directory");
    const std::string payload(3U * 65536U + 17U, 'Q');
    std::ofstream(source / "payload.bin", std::ios::binary) << payload;
    std::ofstream(source / "empty.txt", std::ios::binary).close();
    struct Interrupted {};
    for (const bool existing : {false, true}) {
        if (existing) {
            std::ofstream(archive, std::ios::binary) << "previous archive";
        }
        auto require_previous = [&] {
            REQUIRE_EQ(std::filesystem::exists(archive), existing);
            if (existing) {
                std::ifstream input(archive, std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(input)), {});
                REQUIRE_EQ(bytes, "previous archive");
            }
        };
        auto checked_create = [&](bool interrupt) {
            bool complete = false;
            const auto stats = create({source}, archive, {.compression_level = 6, .verify_after_write = true},
                                      [&](const flitzzip::ProgressSnapshot& status) {
                                          if (status.operation != flitzzip::OperationKind::Verify) {
                                              return;
                                          }
                                          require_previous();
                                          if (status.completed_entries == expected_entries) {
                                              REQUIRE_EQ(status.processed_bytes, payload.size());
                                              complete = true;
                                          }
                                          if (interrupt && (!existing || complete)) {
                                              throw Interrupted{};
                                          }
                                      });
            REQUIRE_TRUE(complete);
            return stats;
        };
        bool interrupted = false;
        try {
            (void)checked_create(true);
        } catch (const Interrupted&) {
            interrupted = true;
        }
        REQUIRE_TRUE(interrupted);
        require_previous();
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(cleanup.path), std::filesystem::directory_iterator{}),
            existing ? 2 : 1);
        const auto written = checked_create(false);
        REQUIRE_EQ(written.entries, expected_entries);
        REQUIRE_EQ(written.input_bytes, payload.size());
        REQUIRE_EQ(written.output_bytes, std::filesystem::file_size(archive));
        REQUIRE_EQ(extract(archive, restored).entries, expected_entries);
        std::ifstream input(restored / "tree" / "payload.bin", std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)), {});
        REQUIRE_EQ(bytes, payload);
        input.close();
        REQUIRE_EQ(std::filesystem::file_size(restored / "tree" / "empty.txt"), 0U);
        std::filesystem::remove_all(restored);
        REQUIRE_TRUE(std::filesystem::remove(archive));
    }
}

}  // namespace flitzzip_test

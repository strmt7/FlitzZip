#include "core/file_publish.hpp"
#include "core/result.hpp"
#include "core/windows_handle.hpp"
#include "test_util.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <windows.h>
#include <string>
#include <vector>

namespace {

// Purpose: Read small publication fixtures independently of the archive implementation.
// Inputs: An existing ordinary test file. Outputs: Its exact bytes; throws if opening fails.
std::string publication_bytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_TRUE(input.is_open());
    return {std::istreambuf_iterator<char>(input), {}};
}

struct PublicationCancelled {};

}  // namespace

// Purpose: Reject missing adapters before acquiring staging or invoking caller work.
// Inputs: Both publication policies, an absent adapter, and observable callbacks.
// Outputs: Rejects each request without filesystem side effects or callback invocation.
TEST_CASE(publication_state_requires_adapter_before_any_work) {
    const auto root = test_temp_dir("publication-no-adapter");
    for (const bool validate : {false, true}) {
        const auto target = root / (validate ? "validated" : "direct");
        int callbacks = 0;
        bool rejected = false;
        try {
            flitzzip::extract_with_publication(
                {.destination = target, .validate_before_publish = validate}, {}, [&](const auto&) { ++callbacks; },
                [&] { ++callbacks; });
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(callbacks, 0);
        REQUIRE_TRUE(!std::filesystem::exists(target));
    }
}

// Purpose: Ensure caller-mutated reservation fields cannot redirect cleanup or publication.
// Inputs: A real reservation, foreign canary directory, and copies with independently altered fields.
// Outputs: Keeps both the canary and original payload intact, then publishes the original successfully.
TEST_CASE(publication_state_rejects_forged_reservation_fields) {
    const auto root = test_temp_dir("publication-forged-reservation");
    const auto target = root / "final.txt";
    const auto canary = root / "foreign";
    std::filesystem::create_directory(canary);
    std::ofstream(canary / "keep.txt", std::ios::binary) << "unrelated";
    const auto original = flitzzip::reserve_file_publish_target(target);
    std::ofstream(original.file, std::ios::binary) << "verified";
    for (const int field : {0, 1, 2}) {
        auto forged = original;
        if (field == 0)
            forged.directory = canary;
        else if (field == 1)
            forged.file = canary / "keep.txt";
        else
            forged.state.reset();
        flitzzip::cleanup_file_publish_target(forged);
        bool rejected = false;
        try {
            flitzzip::commit_verified_file(forged, target, true);
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(publication_bytes(canary / "keep.txt"), "unrelated");
        REQUIRE_EQ(publication_bytes(original.file), "verified");
        REQUIRE_TRUE(!std::filesystem::exists(target));
    }
    flitzzip::cleanup_file_publish_target({});
    flitzzip::commit_verified_file(original, target, false);
    flitzzip::cleanup_file_publish_target(original);
    REQUIRE_EQ(publication_bytes(target), "verified");
    REQUIRE_EQ(publication_bytes(canary / "keep.txt"), "unrelated");
}

// Purpose: Keep a failed publication recoverable while preventing use after commit.
// Inputs: A transaction with no payload, followed by a complete payload and a repeated commit.
// Outputs: Preserves existing bytes on failure, publishes a complete replacement, and rejects the second commit.
TEST_CASE(publication_state_missing_payload_can_recover_once) {
    const auto root = test_temp_dir("publication-missing-payload");
    const auto target = root / "final.txt";
    std::ofstream(target, std::ios::binary) << "original";
    flitzzip::FilePublishTransaction transaction(target);
    bool rejected = false;
    try {
        transaction.commit(true);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(publication_bytes(target), "original");
    std::ofstream(transaction.staging_path(), std::ios::binary) << "replacement";
    transaction.commit(true);
    REQUIRE_EQ(publication_bytes(target), "replacement");
    REQUIRE_TRUE(!std::filesystem::exists(transaction.staging_path().parent_path()));
    rejected = false;
    try {
        transaction.commit(true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(publication_bytes(target), "replacement");
}

// Purpose: Refuse an alias of caller-owned bytes as a supposedly private publication payload.
// Inputs: A real staged hard link beside an existing target, followed by an ordinary staged file.
// Outputs: Preserves both caller files on refusal and publishes only the independently written retry.
TEST_CASE(publication_state_rejects_aliased_staging_payload_and_recovers) {
    const auto root = test_temp_dir("publication-aliased-payload");
    const auto outside = root / "outside.txt";
    const auto target = root / "final.txt";
    std::ofstream(outside, std::ios::binary) << "caller-owned";
    std::ofstream(target, std::ios::binary) << "original";

    flitzzip::FilePublishTransaction transaction(target);
    const auto stage = transaction.staging_path();
    std::filesystem::create_hard_link(outside, stage);
    REQUIRE_EQ(std::filesystem::hard_link_count(outside), 2U);

    bool rejected = false;
    try {
        transaction.commit(true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(publication_bytes(target), "original");
    REQUIRE_EQ(publication_bytes(outside), "caller-owned");
    REQUIRE_EQ(std::filesystem::hard_link_count(outside), 2U);

    std::filesystem::remove(stage);
    REQUIRE_EQ(std::filesystem::hard_link_count(outside), 1U);
    std::ofstream(stage, std::ios::binary) << "verified replacement";
    transaction.commit(true);
    REQUIRE_EQ(publication_bytes(target), "verified replacement");
    REQUIRE_EQ(publication_bytes(outside), "caller-owned");
    REQUIRE_EQ(std::filesystem::hard_link_count(outside), 1U);
}

// Purpose: Ensure explicit cleanup invalidates every shared reservation owner permanently.
// Inputs: Two owners of one staging file, repeated cleanup, and a later attempted commit.
// Outputs: Removes private bytes exactly once, rejects the stale owner, and preserves the existing output.
TEST_CASE(publication_state_cleanup_expires_shared_owners) {
    const auto root = test_temp_dir("publication-expired-owner");
    const auto target = root / "final.txt";
    std::ofstream(target, std::ios::binary) << "original";
    const auto original = flitzzip::reserve_file_publish_target(target);
    const auto survivor = original;
    std::ofstream(original.file, std::ios::binary) << "private";
    flitzzip::cleanup_file_publish_target(original);
    flitzzip::cleanup_file_publish_target(survivor);
    bool rejected = false;
    try {
        flitzzip::commit_verified_file(survivor, target, true);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_TRUE(!std::filesystem::exists(original.directory));
    REQUIRE_EQ(publication_bytes(target), "original");
}

// Purpose: Exercise cancellation at every observable publication boundary and verify safe retry.
// Inputs: Two tiny staged files, one existing output, and a failure at each callback seen in a successful run.
// Outputs: Never exposes partial file bytes, cleans staging on unwind, and replaces all files on a fresh retry.
TEST_CASE(publication_state_cancellation_is_atomic_per_file_and_retryable) {
    const auto root = test_temp_dir("publication-cancellation-boundaries");
    int successful_checkpoints = 0;
    for (int failure = -1; failure < successful_checkpoints; ++failure) {
        const auto target = root / std::to_string(failure);
        std::filesystem::create_directories(target / "nested");
        std::ofstream(target / "nested" / "old.txt", std::ios::binary) << "old complete bytes";
        std::filesystem::path staging;
        int checkpoints = 0;
        bool cancelled = false;
        try {
            flitzzip::DirectoryPublishTransaction transaction(target);
            staging = transaction.staging_directory();
            std::filesystem::create_directory(staging / "nested");
            std::ofstream(staging / "nested" / "old.txt", std::ios::binary) << "new complete bytes";
            std::ofstream(staging / "added.txt", std::ios::binary) << "added complete bytes";
            transaction.publish(true, [&] {
                if (checkpoints++ == failure)
                    throw PublicationCancelled{};
            });
            bool repeated_rejected = false;
            try {
                transaction.publish(true);
            } catch (const flitzzip::ArchiveError&) {
                repeated_rejected = true;
            }
            REQUIRE_TRUE(repeated_rejected);
        } catch (const PublicationCancelled&) {
            cancelled = true;
        }
        REQUIRE_EQ(cancelled, failure >= 0);
        REQUIRE_TRUE(!std::filesystem::exists(staging));
        const auto old_bytes = publication_bytes(target / "nested" / "old.txt");
        REQUIRE_TRUE(old_bytes == "old complete bytes" || old_bytes == "new complete bytes");
        if (std::filesystem::exists(target / "added.txt"))
            REQUIRE_EQ(publication_bytes(target / "added.txt"), "added complete bytes");
        if (failure < 0) {
            successful_checkpoints = checkpoints;
            REQUIRE_TRUE(successful_checkpoints > 0);
        } else {
            REQUIRE_EQ(checkpoints, failure + 1);
            flitzzip::DirectoryPublishTransaction retry(target);
            std::filesystem::create_directory(retry.staging_directory() / "nested");
            std::ofstream(retry.staging_directory() / "nested" / "old.txt", std::ios::binary) << "retry complete";
            std::ofstream(retry.staging_directory() / "added.txt", std::ios::binary) << "retry added";
            retry.publish(true);
            REQUIRE_EQ(publication_bytes(target / "nested" / "old.txt"), "retry complete");
            REQUIRE_EQ(publication_bytes(target / "added.txt"), "retry added");
        }
    }
}

// Purpose: Refuse directory-only spellings before reserving a file publication beside the caller's directory.
// Inputs: An owned populated directory with an explicit trailing separator, then a normal file target.
// Outputs: No staging or caller changes after refusal; the same parent still supports normal publication.
TEST_CASE(publication_state_file_target_requires_a_filename_before_reservation) {
    const auto root = test_temp_dir("publication-directory-target");
    const auto directory = root / "nested";
    std::filesystem::create_directory(directory);
    std::ofstream(directory / "keep.txt", std::ios::binary) << "caller-owned";
    bool refused = false;
    try {
        const flitzzip::FilePublishTransaction invalid(directory / "");
    } catch (const flitzzip::SecurityError&) {
        refused = true;
    }
    REQUIRE_TRUE(refused);
    REQUIRE_EQ(publication_bytes(directory / "keep.txt"), "caller-owned");
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 1);
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator{}), 1);
    flitzzip::FilePublishTransaction valid(directory / "result.txt");
    std::ofstream(valid.staging_path(), std::ios::binary) << "verified result";
    valid.commit(false);
    REQUIRE_EQ(publication_bytes(directory / "result.txt"), "verified result");
    REQUIRE_EQ(publication_bytes(directory / "keep.txt"), "caller-owned");
}

// Purpose: Challenge actual inventory and publication transitions when a staged file disappears between checks.
// Inputs: Tiny private trees and deletion at each observable checkpoint, discovered from a successful control.
// Outputs: No caller data changes, no partial payload, at least one stale-inventory refusal and successful reuse.
TEST_CASE(publication_state_disappearing_quarantine_entries_preserve_caller_and_recover) {
    const auto root = test_temp_dir("publication-disappearing-entry");
    int successful_checkpoints = 0;
    int stale_inventory_refusals = 0;
    for (int mutation = -1; mutation < successful_checkpoints; ++mutation) {
        const auto destination = root / std::to_string(mutation);
        std::filesystem::create_directories(destination);
        std::ofstream(destination / "keep.txt", std::ios::binary) << "caller-owned";
        std::filesystem::path staging;
        int checkpoints = 0;
        bool removed = false;
        bool rejected = false;
        try {
            flitzzip::DirectoryPublishTransaction transaction(destination);
            staging = transaction.staging_directory();
            const auto payload = staging / "payload.txt";
            std::ofstream(payload, std::ios::binary) << "complete verified payload";
            transaction.publish(false, [&] {
                if (checkpoints++ == mutation) {
                    removed = std::filesystem::remove(payload);
                }
            });
        } catch (const flitzzip::SecurityError&) {
            rejected = true;
            ++stale_inventory_refusals;
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        if (mutation < 0) {
            successful_checkpoints = checkpoints;
            REQUIRE_TRUE(successful_checkpoints > 1);
            REQUIRE_TRUE(!rejected);
        }
        REQUIRE_TRUE(!std::filesystem::exists(staging));
        REQUIRE_EQ(publication_bytes(destination / "keep.txt"), "caller-owned");
        const auto published = destination / "payload.txt";
        if (std::filesystem::exists(published)) {
            REQUIRE_EQ(publication_bytes(published), "complete verified payload");
        } else {
            // Removal before inventory may leave a valid empty tree; an observed stale entry must be rejected.
            REQUIRE_TRUE(removed || rejected);
        }
        flitzzip::DirectoryPublishTransaction retry(destination);
        std::ofstream(retry.staging_directory() / "payload.txt", std::ios::binary) << "retry complete";
        retry.publish(true);
        REQUIRE_EQ(publication_bytes(published), "retry complete");
        REQUIRE_EQ(publication_bytes(destination / "keep.txt"), "caller-owned");
    }
    REQUIRE_TRUE(stale_inventory_refusals > 0);
}

// Purpose: Refuse ambiguous names in a completed private quarantine before merging any member into the destination.
// Inputs: Two exact distinct staged names with an ASCII-leading-space alias and an existing destination sentinel.
// Outputs: Both staged names are observed before publication; final destination retains only its sentinel.
TEST_CASE(publication_state_materialization_alias_pair_is_never_merged) {
    const auto root = test_temp_dir("publication-materialization-aliases");
    const auto destination = root / "out";
    std::filesystem::create_directories(destination);
    const auto sentinel = destination / "keep.txt";
    std::ofstream(sentinel, std::ios::binary) << "retain";
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        const auto staging = transaction.staging_directory();
        std::ofstream(staging / "plain.txt", std::ios::binary) << "a";
        std::ofstream(staging / " plain.txt", std::ios::binary) << "b";
        std::size_t names = 0;
        for (const auto& entry : std::filesystem::directory_iterator(staging)) {
            const auto name = entry.path().filename();
            REQUIRE_TRUE(name == std::filesystem::path("plain.txt") || name == std::filesystem::path(" plain.txt"));
            ++names;
        }
        REQUIRE_EQ(names, 2U);
        bool alias = false;
        try {
            transaction.publish(false);
        } catch (const flitzzip::SecurityError& error) {
            alias = std::string_view(error.what()).find("ambiguous Windows leading-space aliases") !=
                    std::string_view::npos;
        }
        REQUIRE_TRUE(alias);
        REQUIRE_EQ(publication_bytes(sentinel), "retain");
    }
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}),
               1);
    REQUIRE_EQ(std::filesystem::directory_iterator(destination)->path(), sentinel);
    REQUIRE_EQ(publication_bytes(sentinel), "retain");
    std::filesystem::remove_all(root);
}

// Purpose: Retain caller files when a real Windows sharing owner prevents complete quarantine inventory.
// Inputs: A tiny staged child directory held exclusively, then released on the same live transaction.
// Outputs: Refuses incomplete inventory, retains staged bytes, then publishes exact files after owner release.
TEST_CASE(publication_state_shared_directory_inventory_refusal_recovers_same_transaction) {
    const auto root = test_temp_dir("publication-inventory-sharing");
    const auto destination = root / "out";
    std::filesystem::create_directory(destination);
    std::ofstream(destination / "keep.txt", std::ios::binary) << "caller-owned";
    std::filesystem::path staging;
    {
        flitzzip::DirectoryPublishTransaction transaction(destination);
        staging = transaction.staging_directory();
        const auto child = staging / "nested";
        std::filesystem::create_directory(child);
        std::ofstream(child / "payload.txt", std::ios::binary) << "verified inventory payload";
        const auto raw_blocker = CreateFileW(child.c_str(), FILE_LIST_DIRECTORY, 0, nullptr, OPEN_EXISTING,
                                             FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        std::unique_ptr<void, decltype(&CloseHandle)> blocker(
            raw_blocker == INVALID_HANDLE_VALUE ? nullptr : raw_blocker, &CloseHandle);
        REQUIRE_TRUE(blocker != nullptr);
        // Calibrate actual filesystem refusal and separately establish that object metadata stays readable.
        std::error_code probe_error;
        const std::filesystem::directory_iterator probe(child, probe_error);
        REQUIRE_EQ(probe_error.value(), static_cast<int>(ERROR_SHARING_VIOLATION));
        probe_error.clear();
        REQUIRE_TRUE(std::filesystem::is_directory(std::filesystem::symlink_status(child, probe_error)));
        REQUIRE_TRUE(!probe_error);
        bool rejected = false;
        try {
            transaction.publish(false);
        } catch (const flitzzip::ArchiveError& error) {
            rejected = std::string_view(error.what()).starts_with("cannot enumerate complete extraction quarantine:");
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(publication_bytes(destination / "keep.txt"), "caller-owned");
        REQUIRE_TRUE(!std::filesystem::exists(destination / "nested"));
        blocker.reset();
        REQUIRE_EQ(publication_bytes(child / "payload.txt"), "verified inventory payload");
        transaction.publish(false);
        REQUIRE_TRUE(!std::filesystem::exists(staging));
    }
    REQUIRE_TRUE(!std::filesystem::exists(staging));
    REQUIRE_EQ(publication_bytes(destination / "keep.txt"), "caller-owned");
    REQUIRE_EQ(publication_bytes(destination / "nested" / "payload.txt"), "verified inventory payload");
}

namespace {

// Purpose: Observe a real Windows file identity without retaining a sharing restriction during publication.
// Inputs: Owned ordinary fixture path. Outputs: Its volume and file identifier, or a failed test assertion.
std::array<DWORD, 3> publication_file_key(const std::filesystem::path& path) {
    flitzzip::windows_detail::HandleOwner handle(
        CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    REQUIRE_TRUE(handle != nullptr && handle.get() != INVALID_HANDLE_VALUE);
    BY_HANDLE_FILE_INFORMATION information{};
    REQUIRE_TRUE(GetFileInformationByHandle(handle.get(), &information) != FALSE);
    return {information.dwVolumeSerialNumber, information.nFileIndexHigh, information.nFileIndexLow};
}

// Purpose: Check exact bytes and object identity independently of the publication implementation.
// Inputs: Existing path, previously observed native key and literal expected bytes. Outputs: Exact assertions.
void require_publication_snapshot(const std::filesystem::path& path, const std::array<DWORD, 3>& identity,
                                  std::string_view bytes) {
    REQUIRE_EQ(publication_file_key(path), identity);
    REQUIRE_EQ(publication_bytes(path), std::string(bytes));
}

}  // namespace

// Purpose: Keep a refused final rename retryable through the same transaction without disturbing another owner.
// Inputs: Tiny real files, an existing target held without delete sharing, and a separate live reservation.
// Outputs: Preserves target/stage identities and bytes, publishes once after release, and cleans only its own staging.
TEST_CASE(publication_state_final_rename_refusal_retains_live_owner_and_exact_payload) {
    const auto root = test_temp_dir("publication-final-rename-refusal");
    const auto target = root / "target.bin";
    const auto sibling_target = root / "sibling.bin";
    std::ofstream(target, std::ios::binary) << "caller-owned target";
    flitzzip::FilePublishTransaction publication(target);
    const auto stage = publication.staging_path();
    std::ofstream(stage, std::ios::binary) << "complete verified replacement";
    flitzzip::FilePublishTransaction sibling(sibling_target);
    const auto sibling_stage = sibling.staging_path();
    std::ofstream(sibling_stage, std::ios::binary) << "independently owned sibling";
    const auto target_key = publication_file_key(target);
    const auto stage_key = publication_file_key(stage);
    const auto sibling_key = publication_file_key(sibling_stage);
    REQUIRE_TRUE(target_key != stage_key);
    REQUIRE_TRUE(stage_key != sibling_key);
    flitzzip::windows_detail::HandleOwner blocker(CreateFileW(target.c_str(), GENERIC_READ,
                                                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    REQUIRE_TRUE(blocker != nullptr && blocker.get() != INVALID_HANDLE_VALUE);
    bool refused = false;
    try {
        publication.commit(true);
    } catch (const flitzzip::ArchiveError& error) {
        const std::string_view text(error.what());
        refused = text.starts_with("failed to publish verified output:") &&
                  (text.find("(Windows error 5)") != text.npos || text.find("(Windows error 32)") != text.npos);
    }
    REQUIRE_TRUE(refused);
    require_publication_snapshot(target, target_key, "caller-owned target");
    require_publication_snapshot(stage, stage_key, "complete verified replacement");
    require_publication_snapshot(sibling_stage, sibling_key, "independently owned sibling");
    REQUIRE_TRUE(!std::filesystem::exists(sibling_target));
    blocker.reset();
    publication.commit(true);
    require_publication_snapshot(target, stage_key, "complete verified replacement");
    REQUIRE_TRUE(!std::filesystem::exists(stage.parent_path()));
    require_publication_snapshot(sibling_stage, sibling_key, "independently owned sibling");
    bool repeated = false;
    try {
        publication.commit(true);
    } catch (const flitzzip::SecurityError& error) {
        repeated = std::string_view(error.what()) == "publication transaction is already committed";
    }
    REQUIRE_TRUE(repeated);
    require_publication_snapshot(target, stage_key, "complete verified replacement");
    sibling.commit(false);
    require_publication_snapshot(sibling_target, sibling_key, "independently owned sibling");
    REQUIRE_TRUE(!std::filesystem::exists(sibling_stage.parent_path()));
    REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{}), 2);
}

// Purpose: Preserve ordinary staged output bytes, file dates and ordinary archived attributes.
// Inputs: A complete private tree containing an archived regular file, an empty directory and occupied final root.
// Outputs: Replaces the selected file, retains its exact recorded time, preserves unrelated bytes and removes staging.
TEST_CASE(publication_state_staged_file_date_and_attributes) {
    const auto root = test_temp_dir("publication-staged-metadata");
    const auto destination = root / "destination";
    std::filesystem::create_directories(destination / "nested");
    const auto final_file = destination / "nested" / "file.txt";
    std::ofstream(final_file, std::ios::binary) << "old complete bytes";
    std::ofstream(destination / "keep.txt", std::ios::binary) << "unrelated";

    flitzzip::DirectoryPublishTransaction transaction(destination);
    const auto staging = transaction.staging_directory();
    std::filesystem::create_directory(staging / "nested");
    std::filesystem::create_directory(staging / "empty");
    const auto private_file = staging / "nested" / "file.txt";
    std::ofstream(private_file, std::ios::binary) << "new complete bytes";
    const auto requested = std::filesystem::last_write_time(private_file) - std::chrono::hours(48);
    std::filesystem::last_write_time(private_file, requested);
    const auto recorded = std::filesystem::last_write_time(private_file);
    REQUIRE_TRUE(SetFileAttributesW(private_file.c_str(), FILE_ATTRIBUTE_ARCHIVE) != 0);

    transaction.publish(true);
    REQUIRE_EQ(publication_bytes(final_file), "new complete bytes");
    REQUIRE_EQ(std::filesystem::last_write_time(final_file), recorded);
    const auto attributes = GetFileAttributesW(final_file.c_str());
    REQUIRE_TRUE(attributes != INVALID_FILE_ATTRIBUTES);
    REQUIRE_TRUE((attributes & FILE_ATTRIBUTE_ARCHIVE) != 0U);
    REQUIRE_EQ(publication_bytes(destination / "keep.txt"), "unrelated");
    REQUIRE_TRUE(std::filesystem::is_directory(destination / "empty"));
    REQUIRE_TRUE(!std::filesystem::exists(staging));
}

namespace {

struct PublicationSnapshot128 {
    std::uint64_t volume;
    std::array<std::uint8_t, 16> file_id;
    std::int64_t write_ticks;

    bool operator==(const PublicationSnapshot128&) const = default;
};

// Compare the full native file identity, not a possibly narrower legacy file index.
PublicationSnapshot128 publication_snapshot_128(const std::filesystem::path& path, bool directory = false) {
    const auto flags = FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0U);
    flitzzip::windows_detail::HandleOwner handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                             nullptr, OPEN_EXISTING, flags, nullptr));
    REQUIRE_TRUE(handle != nullptr && handle.get() != INVALID_HANDLE_VALUE);
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    REQUIRE_TRUE(GetFileInformationByHandleEx(handle.get(), FileIdInfo, &id, sizeof(id)) != 0);
    REQUIRE_TRUE(GetFileInformationByHandleEx(handle.get(), FileBasicInfo, &basic, sizeof(basic)) != 0);
    REQUIRE_TRUE((basic.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U);
    REQUIRE_EQ((basic.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U, directory);
    PublicationSnapshot128 result{
        static_cast<std::uint64_t>(id.VolumeSerialNumber), {}, static_cast<std::int64_t>(basic.LastWriteTime.QuadPart)};
    for (std::size_t i = 0; i < result.file_id.size(); ++i)
        result.file_id[i] = id.FileId.Identifier[i];
    return result;
}

}  // namespace

// Purpose: Verify lower/upper Windows timestamp boundaries and POSIX sub-tick precision without filesystem effects.
TEST_CASE(publication_timestamp_exact_epoch_and_precision_boundaries) {
    constexpr std::int64_t epoch_seconds = 11'644'473'600LL;
    constexpr std::int64_t epoch_ticks = 116'444'736'000'000'000LL;
    constexpr std::int64_t ticks_per_second = 10'000'000LL;
    constexpr auto maximum = (std::numeric_limits<std::int64_t>::max)();
    constexpr auto last_second = maximum / ticks_per_second - epoch_seconds;
    constexpr auto last_fraction = static_cast<std::int32_t>((maximum % ticks_per_second) * 100LL);

    const auto exact = [](const std::optional<flitzzip::ArchiveTimestamp>& observed, std::int64_t expected) {
        REQUIRE_TRUE(observed.has_value());
        REQUIRE_EQ(observed->time_since_epoch().count(), expected);
    };
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_windows_ticks(0U));
    exact(flitzzip::archive_timestamp_from_windows_ticks(1U), 1LL - epoch_ticks);
    exact(flitzzip::archive_timestamp_from_windows_ticks(epoch_ticks), 0LL);
    exact(flitzzip::archive_timestamp_from_windows_ticks(static_cast<std::uint64_t>(maximum)), maximum - epoch_ticks);
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_windows_ticks(static_cast<std::uint64_t>(maximum) + 1U));
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_windows_ticks((std::numeric_limits<std::uint64_t>::max)()));

    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_posix(-epoch_seconds - 1LL, 999'999'999));
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_posix(-epoch_seconds, 99));
    exact(flitzzip::archive_timestamp_from_posix(-epoch_seconds, 100), 1LL - epoch_ticks);
    exact(flitzzip::archive_timestamp_from_posix(-epoch_seconds, 199), 1LL - epoch_ticks);
    exact(flitzzip::archive_timestamp_from_posix(0, 0), 0LL);
    exact(flitzzip::archive_timestamp_from_posix(0, 999'999'999), ticks_per_second - 1LL);
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_posix(0, -1));
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_posix(0, 1'000'000'000));
    exact(flitzzip::archive_timestamp_from_posix(last_second, last_fraction), maximum - epoch_ticks);
    exact(flitzzip::archive_timestamp_from_posix(last_second, last_fraction + 99), maximum - epoch_ticks);
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_posix(last_second, last_fraction + 100));
    REQUIRE_TRUE(!flitzzip::archive_timestamp_from_posix(last_second + 1LL, 0));
}

// Purpose: Invalid archive timestamps must not replace the original or consume the private publication transaction.
TEST_CASE(publication_state_invalid_timestamp_refusal_preserves_payload_and_retry) {
    const auto owned = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                             "flitzzip-publication-timestamp-contract");
    const auto target = owned.directory / "final.txt";
    const auto sentinel = owned.directory / "unrelated.txt";
    std::ofstream(target, std::ios::binary) << "original complete bytes";
    std::ofstream(sentinel, std::ios::binary) << "unrelated canary";
    const auto original = publication_snapshot_128(target);
    const auto other = publication_snapshot_128(sentinel);

    flitzzip::FilePublishTransaction transaction(target);
    const auto stage = transaction.staging_path();
    std::ofstream(stage, std::ios::binary) << "verified replacement bytes";
    const auto staged = publication_snapshot_128(stage);

    constexpr std::int64_t epoch_ticks = 116'444'736'000'000'000LL;
    constexpr auto maximum = (std::numeric_limits<std::int64_t>::max)();
    for (const auto invalid_ticks : std::array<std::int64_t, 2>{-epoch_ticks, maximum - epoch_ticks + 1LL}) {
        const auto invalid = flitzzip::ArchiveTimestamp{flitzzip::ArchiveTimestamp::duration{invalid_ticks}};
        bool refused = false;
        try {
            transaction.commit(true, invalid);
        } catch (const flitzzip::ArchiveError& error) {
            refused = std::string_view(error.what()) == "archive timestamp is outside the Windows file time range";
        }
        REQUIRE_TRUE(refused);
        REQUIRE_EQ(publication_bytes(target), "original complete bytes");
        REQUIRE_EQ(publication_snapshot_128(target), original);
        REQUIRE_EQ(publication_bytes(stage), "verified replacement bytes");
        REQUIRE_EQ(publication_snapshot_128(stage), staged);
        REQUIRE_EQ(publication_bytes(sentinel), "unrelated canary");
        REQUIRE_EQ(publication_snapshot_128(sentinel), other);
    }

    const auto modified = flitzzip::archive_timestamp_from_posix(1'704'067'200LL, 0);
    REQUIRE_TRUE(modified.has_value());
    transaction.commit(true, modified);
    REQUIRE_TRUE(!std::filesystem::exists(stage.parent_path()));
    REQUIRE_EQ(publication_bytes(target), "verified replacement bytes");
    auto published = staged;
    published.write_ticks = 133'485'408'000'000'000LL;
    REQUIRE_EQ(publication_snapshot_128(target), published);
    bool terminal_refused = false;
    try {
        transaction.commit(true, modified);
    } catch (const flitzzip::SecurityError&) {
        terminal_refused = true;
    }
    REQUIRE_TRUE(terminal_refused);
    REQUIRE_EQ(publication_snapshot_128(target), published);
    REQUIRE_EQ(publication_bytes(sentinel), "unrelated canary");
    REQUIRE_EQ(publication_snapshot_128(sentinel), other);
}

// Purpose: Refuse wrong or retired staging capabilities before writing, without affecting distinct private owners.
TEST_CASE(publication_state_directory_capability_refusal_preserves_independent_owners) {
    const auto owned = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                             "flitzzip-publication-capability-contract");
    const auto left = owned.directory / "left";
    const auto right = owned.directory / "right";
    std::filesystem::create_directory(left);
    std::filesystem::create_directory(right);
    std::ofstream(left / "keep.txt", std::ios::binary) << "left canary";
    std::ofstream(right / "keep.txt", std::ios::binary) << "right canary";
    const auto left_keep = publication_snapshot_128(left / "keep.txt");
    const auto right_keep = publication_snapshot_128(right / "keep.txt");
    flitzzip::DirectoryPublishTransaction first(left);
    flitzzip::DirectoryPublishTransaction second(right);
    const auto first_root = first.staging_directory();
    const auto second_root = second.staging_directory();
    std::filesystem::create_directory(first_root / "child");
    std::ofstream(first_root / "child" / "value.txt", std::ios::binary) << "first complete bytes";
    std::ofstream(second_root / "value.txt", std::ios::binary) << "second complete bytes";
    const auto first_payload = publication_snapshot_128(first_root / "child" / "value.txt");
    const auto second_payload = publication_snapshot_128(second_root / "value.txt");
    const auto modified = flitzzip::archive_timestamp_from_posix(1'704'067'200LL, 0);
    REQUIRE_TRUE(modified.has_value());
    const std::vector<flitzzip::ArchiveDirectoryTimestamp> timestamps{{"child", *modified}};

    const auto refuse_output = [&](const flitzzip::ExtractionDestination& output) {
        bool refused = false;
        try {
            flitzzip::ExtractionFileTransaction invalid(output, "must-not-appear.txt");
        } catch (const flitzzip::ArchiveError& error) {
            refused = std::string_view(error.what()) ==
                      "extraction output must use its active private directory without overwrite";
        }
        REQUIRE_TRUE(refused);
    };
    const auto refuse_timestamps = [&](const std::filesystem::path& root) {
        bool refused = false;
        try {
            first.set_directory_timestamps(root, timestamps);
        } catch (const flitzzip::ArchiveError& error) {
            refused = std::string_view(error.what()) ==
                      "directory timestamps require their active extraction staging directory";
        }
        REQUIRE_TRUE(refused);
    };
    refuse_output({second_root, false, &first});
    refuse_output({left, false, &first});
    refuse_output({first_root, true, &first});
    refuse_timestamps(second_root);
    refuse_timestamps(left);
    REQUIRE_TRUE(first.owns_staging_directory(first_root));
    REQUIRE_TRUE(second.owns_staging_directory(second_root));
    for (const auto& directory : {first_root, second_root, left, right})
        REQUIRE_TRUE(!std::filesystem::exists(directory / "must-not-appear.txt"));
    REQUIRE_TRUE(!std::filesystem::exists(left / "child"));
    REQUIRE_TRUE(!std::filesystem::exists(right / "value.txt"));
    REQUIRE_EQ(publication_snapshot_128(first_root / "child" / "value.txt"), first_payload);
    REQUIRE_EQ(publication_snapshot_128(second_root / "value.txt"), second_payload);
    REQUIRE_EQ(publication_bytes(first_root / "child" / "value.txt"), "first complete bytes");
    REQUIRE_EQ(publication_bytes(second_root / "value.txt"), "second complete bytes");

    flitzzip::validate_extraction_destination({first_root, false, &first});
    first.set_directory_timestamps(first_root, timestamps);
    first.publish(false);
    REQUIRE_TRUE(!first.owns_staging_directory(first_root));
    REQUIRE_TRUE(!std::filesystem::exists(first_root));
    refuse_output({first_root, false, &first});
    refuse_timestamps(first_root);
    REQUIRE_EQ(publication_bytes(left / "child" / "value.txt"), "first complete bytes");
    REQUIRE_EQ(publication_snapshot_128(left / "child", true).write_ticks, 133'485'408'000'000'000LL);
    REQUIRE_TRUE(second.owns_staging_directory(second_root));
    REQUIRE_EQ(publication_snapshot_128(second_root / "value.txt"), second_payload);
    REQUIRE_TRUE(!std::filesystem::exists(right / "value.txt"));
    second.publish(false);
    REQUIRE_TRUE(!std::filesystem::exists(second_root));
    REQUIRE_EQ(publication_bytes(right / "value.txt"), "second complete bytes");
    REQUIRE_EQ(publication_bytes(left / "keep.txt"), "left canary");
    REQUIRE_EQ(publication_bytes(right / "keep.txt"), "right canary");
    REQUIRE_EQ(publication_snapshot_128(left / "keep.txt"), left_keep);
    REQUIRE_EQ(publication_snapshot_128(right / "keep.txt"), right_keep);
}

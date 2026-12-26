#include "test_util.hpp"

#include "core/archive_inspection.hpp"
#include "core/file_publish.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "wim/classic/wim_ingress.hpp"
#include "wim/wim_adapter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined(_WIN32)
namespace {
constexpr auto kClassicCandidate = flitzzip::WimReadBackend::OriginalClassicCandidate;
// The ordinary API must remain a unique, addressable function: existing
// generic archive routing deduces these names as non-type template arguments.
using LegacyInspect = flitzzip::ArchiveInventory (*)(const std::filesystem::path&, const flitzzip::ProgressCheckpoint&);
using LegacyVerify = flitzzip::OperationStats (*)(const std::filesystem::path&, const flitzzip::ProgressCallback&);
using LegacyExtract = flitzzip::OperationStats (*)(const std::filesystem::path&, const std::filesystem::path&, bool,
                                                   const flitzzip::ProgressCallback&);
using LegacyContextExtract = flitzzip::OperationStats (*)(const std::filesystem::path&,
                                                          const flitzzip::ExtractionDestination&,
                                                          const flitzzip::ProgressCallback&);
static_assert(std::is_same_v<decltype(&flitzzip::inspect_wim), LegacyInspect>);
static_assert(std::is_same_v<decltype(&flitzzip::verify_wim), LegacyVerify>);
static_assert(std::is_same_v<decltype(&flitzzip::extract_wim), LegacyExtract>);
static_assert(std::is_same_v<decltype(&flitzzip::extract_wim_in_context), LegacyContextExtract>);

std::filesystem::path classic_wim_fixture() {
    return std::filesystem::path(FLITZZIP_TEST_FIXTURES_DIR) / "wim" / "basic.wim";
}

void require_unchanged_legacy_module(HMODULE before) {
    const auto after = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_EQ(after, before);
    std::cout << "FLITZ_WIM_CLASSIC_CANDIDATE_MODULE before=" << (before == nullptr ? "ABSENT" : "PRESENT")
              << " after=" << (after == nullptr ? "ABSENT" : "PRESENT") << '\n';
}

template <typename Action> void require_archive_refusal(Action&& action, std::string_view expected) {
    bool refused = false;
    try {
        action();
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).starts_with(expected));
        refused = true;
    }
    REQUIRE_TRUE(refused);
}

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
namespace wim = flitz::research::wim;
using Bytes = std::vector<wim::Byte>;

std::string read_small_classic_file(const std::filesystem::path& path, std::size_t extent) {
    REQUIRE_EQ(std::filesystem::file_size(path), extent);
    std::ifstream input(path, std::ios::binary);
    REQUIRE_TRUE(input.good());
    std::string bytes(extent, '\0');
    input.read(bytes.data(), static_cast<std::streamsize>(extent));
    REQUIRE_EQ(input.gcount(), static_cast<std::streamsize>(extent));
    REQUIRE_EQ(input.peek(), std::char_traits<char>::eof());
    REQUIRE_TRUE(!input.bad());
    return bytes;
}

void write_owned_classic_fixture(const std::filesystem::path& target, wim::View bytes) {
    const auto reservation = flitzzip::reserve_file_publish_target(target);
    std::ofstream output(reservation.file, std::ios::binary);
    REQUIRE_TRUE(output.good());
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();
    REQUIRE_TRUE(output.good());
    flitzzip::commit_verified_file(reservation, target, false);
}

std::uint64_t classic_modified_ticks(const std::filesystem::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    REQUIRE_TRUE(GetFileAttributesExW(flitzzip::windows_api_path(path).c_str(), GetFileExInfoStandard, &data));
    return (static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32U) |
           data.ftLastWriteTime.dwLowDateTime;
}

void check_classic_restored_basic(const std::filesystem::path& destination) {
    REQUIRE_EQ(read_small_classic_file(destination / "root.txt", 8U), "wim-root");
    REQUIRE_EQ(read_small_classic_file(destination / "nested" / "hello.txt", 9U), "hello wim");
    REQUIRE_EQ(classic_modified_ticks(destination / "root.txt"), UINT64_C(134261113356411929));
    REQUIRE_EQ(classic_modified_ticks(destination / "nested"), UINT64_C(134261113356421924));
    REQUIRE_EQ(classic_modified_ticks(destination / "nested" / "hello.txt"), UINT64_C(134261113356421924));
}
#endif
}  // namespace

// Both ordinary and explicit candidate builds register these same cases.
// Ordinary engineering builds affirm the candidate is unavailable, rather
// than silently falling back to the legacy runtime or claiming coverage.
TEST_CASE(wim_classic_candidate_explicit_profile_availability) {
    constexpr auto unknown = static_cast<flitzzip::WimReadBackend>(255U);
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-classic-profile-test");
    const auto absent = reservation.directory / "absent.wim";
    const auto output = reservation.directory / "out";
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, unknown); },
                            "unknown WIM read backend");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, unknown); },
                            "unknown WIM read backend");
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(absent, output, false, {}, unknown); },
                            "unknown WIM read backend");
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    const auto inventory = flitzzip::inspect_wim_with_backend(classic_wim_fixture(), {}, kClassicCandidate);
    REQUIRE_EQ(inventory.archive_bytes, 1715U);
    REQUIRE_EQ(inventory.declared_output_bytes, 17U);
    REQUIRE_EQ(inventory.checked_member_payloads, 2U);
    auto members = inventory.members;
    std::ranges::sort(members, {}, &flitzzip::ArchiveMemberInfo::path);
    REQUIRE_EQ(members.size(), 3U);
    REQUIRE_EQ(members[0U].path, "nested");
    REQUIRE_TRUE(members[0U].directory);
    REQUIRE_EQ(members[0U].size, 0U);
    REQUIRE_EQ(members[1U].path, "nested/hello.txt");
    REQUIRE_TRUE(!members[1U].directory);
    REQUIRE_EQ(members[1U].size, 9U);
    REQUIRE_EQ(members[2U].path, "root.txt");
    REQUIRE_TRUE(!members[2U].directory);
    REQUIRE_EQ(members[2U].size, 8U);
    const auto checked = flitzzip::verify_wim_with_backend(classic_wim_fixture(), {}, kClassicCandidate);
    REQUIRE_EQ(checked.input_bytes, 1715U);
    REQUIRE_EQ(checked.output_bytes, 17U);
    REQUIRE_EQ(checked.entries, 3U);
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, kClassicCandidate); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, kClassicCandidate); },
                            "classic WIM candidate is not built");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(absent, output, false, {}, kClassicCandidate); },
        "classic WIM candidate is not built");
#endif
    REQUIRE_TRUE(!std::filesystem::exists(output));
    require_unchanged_legacy_module(initial_module);
}

TEST_CASE(wim_classic_candidate_raw_restore_and_prepublication_refusals) {
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-classic-restore-test");
    const auto root = reservation.directory;
    const auto archive = classic_wim_fixture();
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    const auto direct = root / "direct";
    const auto restored = flitzzip::extract_wim_with_backend(archive, direct, false, {}, kClassicCandidate);
    REQUIRE_EQ(restored.input_bytes, 1715U);
    REQUIRE_EQ(restored.output_bytes, 17U);
    REQUIRE_EQ(restored.entries, 3U);
    REQUIRE_TRUE(!restored.gpu_used);
    check_classic_restored_basic(direct);
    const auto staged = root / "staged";
    flitzzip::extract_with_publication_context(
        {.destination = staged, .overwrite = false, .validate_before_publish = true},
        [&](const flitzzip::ExtractionDestination& destination) {
            const auto stats =
                flitzzip::extract_wim_in_context_with_backend(archive, destination, {}, kClassicCandidate);
            REQUIRE_EQ(stats.output_bytes, 17U);
            REQUIRE_EQ(stats.entries, 3U);
        });
    check_classic_restored_basic(staged);
    bool refused_overwrite = false;
    try {
        (void)flitzzip::extract_wim_with_backend(archive, direct, false, {}, kClassicCandidate);
    } catch (const flitzzip::SecurityError&) {
        refused_overwrite = true;
    }
    REQUIRE_TRUE(refused_overwrite);
    check_classic_restored_basic(direct);

    const auto bytes = read_small_classic_file(archive, 1715U);
    REQUIRE_EQ(bytes.size(), 1715U);
    Bytes corrupt(bytes.size());
    std::ranges::transform(bytes, corrupt.begin(),
                           [](char value) { return static_cast<wim::Byte>(static_cast<unsigned char>(value)); });
    const auto summary = wim::parse(corrupt);
    const auto resource =
        std::ranges::find_if(summary.entries, [](const auto& entry) { return entry.resource.flags == 0U; });
    REQUIRE_TRUE(resource != summary.entries.end());
    const auto at = static_cast<std::size_t>(resource->resource.stored.offset);
    REQUIRE_TRUE(at < corrupt.size());
    corrupt[at] = static_cast<wim::Byte>(corrupt[at] ^ 1U);
    const auto rejected = root / "corrupt.wim";
    write_owned_classic_fixture(rejected, corrupt);
    const auto rejected_output = root / "rejected";
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(rejected, {}, kClassicCandidate); },
                            "classic WIM candidate profile or content refused");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(rejected, {}, kClassicCandidate); },
                            "classic WIM candidate profile or content refused");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(rejected, rejected_output, false, {}, kClassicCandidate); },
        "classic WIM candidate profile or content refused");
    REQUIRE_TRUE(!std::filesystem::exists(rejected_output));

    struct Cancelled {};
    const auto cancelled_output = root / "cancelled";
    bool cancelled = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            archive, cancelled_output, false, [](const flitzzip::ProgressSnapshot&) { throw Cancelled{}; },
            kClassicCandidate);
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_TRUE(!std::filesystem::exists(cancelled_output));
    const auto retry = root / "retry";
    REQUIRE_EQ(flitzzip::extract_wim_with_backend(archive, retry, false, {}, kClassicCandidate).output_bytes, 17U);
    check_classic_restored_basic(retry);
#else
    const auto output = root / "unsupported";
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, {}, kClassicCandidate); },
        "classic WIM candidate is not built");
    REQUIRE_TRUE(!std::filesystem::exists(output));
#endif
    require_unchanged_legacy_module(initial_module);
}

// Separate explicit ASCII streamed candidate; prior established owned
// candidate and ordinary API remain independent. Compare the same original
// synthetic raw file, require every resource verified and no restore route.
TEST_CASE(wim_classic_streamed_candidate_held_read_at_inspect_verify) {
    constexpr auto streamed = flitzzip::WimReadBackend::OriginalClassicStreamedCandidate;
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-classic-streamed-test");
    const auto root = reservation.directory;
    const auto archive = classic_wim_fixture();
    const auto absent = root / "absent.wim";
    const auto output = root / "out";
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    const auto prior = flitzzip::inspect_wim_with_backend(archive, {}, kClassicCandidate);
    const auto selected = flitzzip::inspect_wim_with_backend(archive, {}, streamed);
    REQUIRE_EQ(prior.archive_bytes, 1715U);
    REQUIRE_EQ(selected.archive_bytes, prior.archive_bytes);
    REQUIRE_EQ(prior.declared_output_bytes, 17U);
    REQUIRE_EQ(selected.declared_output_bytes, prior.declared_output_bytes);
    REQUIRE_EQ(prior.checked_member_payloads, 2U);
    REQUIRE_EQ(selected.checked_member_payloads, prior.checked_member_payloads);
    auto a = prior.members;
    auto b = selected.members;
    std::ranges::sort(a, {}, &flitzzip::ArchiveMemberInfo::path);
    std::ranges::sort(b, {}, &flitzzip::ArchiveMemberInfo::path);
    REQUIRE_EQ(a.size(), 3U);
    REQUIRE_EQ(b.size(), a.size());
    for (std::size_t i = 0U; i < a.size(); ++i) {
        REQUIRE_EQ(b[i].path, a[i].path);
        REQUIRE_EQ(b[i].directory, a[i].directory);
        REQUIRE_EQ(b[i].size, a[i].size);
    }
    const auto verified = flitzzip::verify_wim_with_backend(archive, {}, streamed);
    REQUIRE_EQ(verified.input_bytes, 1715U);
    REQUIRE_EQ(verified.output_bytes, 17U);
    REQUIRE_EQ(verified.entries, 3U);
    REQUIRE_TRUE(!verified.gpu_used);

    const auto before = read_small_classic_file(archive, 1715U);
    Bytes corrupt(before.size());
    std::ranges::transform(before, corrupt.begin(),
                           [](char value) { return static_cast<wim::Byte>(static_cast<unsigned char>(value)); });
    const auto summary = wim::parse(corrupt);
    const auto resource =
        std::ranges::find_if(summary.entries, [](const auto& entry) { return entry.resource.flags == 0U; });
    REQUIRE_TRUE(resource != summary.entries.end());
    const auto at = static_cast<std::size_t>(resource->resource.stored.offset);
    REQUIRE_TRUE(at < corrupt.size());
    corrupt[at] = static_cast<wim::Byte>(corrupt[at] ^ 1U);
    const auto rejected = root / "corrupt.wim";
    write_owned_classic_fixture(rejected, corrupt);
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(rejected, {}, streamed); },
                            "classic streamed WIM candidate profile or content refused");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(rejected, {}, streamed); },
                            "classic streamed WIM candidate profile or content refused");
    // Refuse the explicit unsupported operation before even trying to pin a
    // missing archive or reserve a restore destination.
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(absent, output, false, {}, streamed); },
                            "classic streamed WIM candidate supports inspection and verification only");
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, {}, streamed); },
                            "classic streamed WIM candidate supports inspection and verification only");
    struct Cancelled {};
    std::size_t checkpoints = 0U;
    bool cancelled = false;
    try {
        (void)flitzzip::inspect_wim_with_backend(
            archive,
            [&] {
                if (++checkpoints == 5U)
                    throw Cancelled{};
            },
            streamed);
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(checkpoints, 5U);
    REQUIRE_EQ(read_small_classic_file(archive, 1715U), before);
    REQUIRE_EQ(flitzzip::verify_wim_with_backend(archive, {}, streamed).output_bytes, 17U);
#else
    (void)archive;
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, streamed); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, streamed); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(absent, output, false, {}, streamed); },
                            "classic WIM candidate is not built");
#endif
    REQUIRE_TRUE(!std::filesystem::exists(output));
    require_unchanged_legacy_module(initial_module);
}
#endif

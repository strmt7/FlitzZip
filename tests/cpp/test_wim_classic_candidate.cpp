#include "test_util.hpp"

#include "core/archive_inspection.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/integrity.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "wim/classic/wim_ingress.hpp"
#include "wim/wim_adapter.hpp"

#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#include "wim_cabinet_xpress_fixture.hpp"
#include "wim_streamed_extraction_fixture.hpp"
#include "wim_streamed_multi_image_fixture.hpp"
#include "wim_streamed_ordinary_attributes_fixture.hpp"
#include "wim_streamed_security_reference_fixture.hpp"
#include "wim_streamed_unicode_fixture.hpp"
#include "wim_valid_compressed_metadata_fixture.hpp"
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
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

TEST_CASE(wim_classic_checked_payload_publication) {
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    const auto expect_refusal = [](const auto& operation, std::string_view expected) {
        bool refused = false;
        try {
            operation();
        } catch (const flitzzip::Error& error) {
            REQUIRE_TRUE(std::string_view(error.what()).starts_with(expected));
            refused = true;
        }
        REQUIRE_TRUE(refused);
    };
    constexpr std::string_view abc_text = "abc";
    const auto abc = std::as_bytes(std::span(abc_text.data(), abc_text.size()));
    const flitzzip::CheckedSha256Digest abc_digest{
        std::byte{0xbaU}, std::byte{0x78U}, std::byte{0x16U}, std::byte{0xbfU}, std::byte{0x8fU}, std::byte{0x01U},
        std::byte{0xcfU}, std::byte{0xeaU}, std::byte{0x41U}, std::byte{0x41U}, std::byte{0x40U}, std::byte{0xdeU},
        std::byte{0x5dU}, std::byte{0xaeU}, std::byte{0x22U}, std::byte{0x23U}, std::byte{0xb0U}, std::byte{0x03U},
        std::byte{0x61U}, std::byte{0xa3U}, std::byte{0x96U}, std::byte{0x17U}, std::byte{0x7aU}, std::byte{0x9cU},
        std::byte{0xb4U}, std::byte{0x10U}, std::byte{0xffU}, std::byte{0x61U}, std::byte{0xf2U}, std::byte{0x00U},
        std::byte{0x15U}, std::byte{0xadU}};
    const flitzzip::CheckedSha256Digest pattern_digest{
        std::byte{0x23U}, std::byte{0x73U}, std::byte{0x56U}, std::byte{0xe1U}, std::byte{0x8bU}, std::byte{0x50U},
        std::byte{0x36U}, std::byte{0x16U}, std::byte{0x91U}, std::byte{0x2aU}, std::byte{0xbbU}, std::byte{0x8fU},
        std::byte{0xfaU}, std::byte{0xedU}, std::byte{0x3aU}, std::byte{0x72U}, std::byte{0x59U}, std::byte{0x1eU},
        std::byte{0x39U}, std::byte{0x7dU}, std::byte{0x4aU}, std::byte{0xc2U}, std::byte{0x94U}, std::byte{0xc4U},
        std::byte{0x63U}, std::byte{0x79U}, std::byte{0x17U}, std::byte{0xd4U}, std::byte{0x8aU}, std::byte{0x3fU},
        std::byte{0x52U}, std::byte{0x9dU}};
    REQUIRE_TRUE(flitzzip::checked_sha256_bytes(abc) == abc_digest);
    flitzzip::CheckedSha256Stream split(3U);
    split.append(abc.first(1U));
    split.append(abc.subspan(1U));
    REQUIRE_TRUE(split.finish() == abc_digest);
    expect_refusal([&] { (void)split.finish(); }, "checked SHA-256 incomplete input");
    std::vector<std::byte> pattern(65537U);
    for (std::size_t i = 0U; i < pattern.size(); ++i)
        pattern[i] = static_cast<std::byte>(i % 251U);
    REQUIRE_TRUE(flitzzip::checked_sha256_bytes(pattern) == pattern_digest);
    flitzzip::CheckedSha256Stream incomplete(4U);
    incomplete.append(abc);
    expect_refusal([&] { (void)incomplete.finish(); }, "checked SHA-256 incomplete input");
    expect_refusal([&] { incomplete.append(abc.first(1U)); }, "checked SHA-256 window or extent refused");
    flitzzip::CheckedSha256Stream oversized(2U);
    expect_refusal([&] { oversized.append(abc); }, "checked SHA-256 window or extent refused");
    expect_refusal([&] { (void)oversized.finish(); }, "checked SHA-256 incomplete input");
    expect_refusal([&] { (void)flitzzip::checked_sha256_bytes({}); }, "checked SHA-256 extent exceeds");
    expect_refusal([&] { flitzzip::CheckedSha256Stream invalid(flitzzip::kCheckedSha256Maximum + 1U); },
                   "checked SHA-256 extent exceeds");
    const auto ownership = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                 "flitzzip-wim-checked-publish-test");
    const auto target = ownership.directory / "leaf.bin";
    const Bytes old_bytes{0x6fU, 0x6cU, 0x64U};
    write_owned_classic_fixture(target, old_bytes);
    const auto write_temp = [&](const std::filesystem::path& path) {
        std::ofstream out(path, std::ios::binary);
        REQUIRE_TRUE(out.good());
        out.write(abc_text.data(), static_cast<std::streamsize>(abc_text.size()));
        out.close();
        REQUIRE_TRUE(out.good());
    };
    {
        flitzzip::FilePublishTransaction bad(target);
        write_temp(bad.staging_path());
        auto other_digest = abc_digest;
        other_digest.front() ^= std::byte{1U};
        expect_refusal([&] { bad.commit_checked_sha256(true, {}, 3U, other_digest); },
                       "checked publication payload digest mismatch");
        REQUIRE_EQ(read_small_classic_file(target, 3U), "old");
    }
    {
        flitzzip::FilePublishTransaction bad(target);
        write_temp(bad.staging_path());
        expect_refusal([&] { bad.commit_checked_sha256(true, {}, 4U, abc_digest); },
                       "checked publication payload identity or extent refused");
        REQUIRE_EQ(read_small_classic_file(target, 3U), "old");
    }
    const auto modified = flitzzip::archive_timestamp_from_windows_ticks(UINT64_C(134261113356411929));
    REQUIRE_TRUE(modified.has_value());
    {
        flitzzip::FilePublishTransaction good(target);
        write_temp(good.staging_path());
        good.commit_checked_sha256(true, modified, 3U, abc_digest);
    }
    REQUIRE_EQ(read_small_classic_file(target, 3U), "abc");
    REQUIRE_EQ(classic_modified_ticks(target), UINT64_C(134261113356411929));
#endif
    require_unchanged_legacy_module(initial_module);
}

TEST_CASE(wim_classic_checked_empty_payload_publication) {
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    const auto expect_refusal = [](const auto& operation, std::string_view expected) {
        bool refused = false;
        try {
            operation();
        } catch (const flitzzip::Error& error) {
            REQUIRE_TRUE(std::string_view(error.what()).starts_with(expected));
            refused = true;
        }
        REQUIRE_TRUE(refused);
    };
    constexpr flitzzip::CheckedSha256Digest empty_digest{
        std::byte{0xe3U}, std::byte{0xb0U}, std::byte{0xc4U}, std::byte{0x42U}, std::byte{0x98U}, std::byte{0xfcU},
        std::byte{0x1cU}, std::byte{0x14U}, std::byte{0x9aU}, std::byte{0xfbU}, std::byte{0xf4U}, std::byte{0xc8U},
        std::byte{0x99U}, std::byte{0x6fU}, std::byte{0xb9U}, std::byte{0x24U}, std::byte{0x27U}, std::byte{0xaeU},
        std::byte{0x41U}, std::byte{0xe4U}, std::byte{0x64U}, std::byte{0x9bU}, std::byte{0x93U}, std::byte{0x4cU},
        std::byte{0xa4U}, std::byte{0x95U}, std::byte{0x99U}, std::byte{0x1bU}, std::byte{0x78U}, std::byte{0x52U},
        std::byte{0xb8U}, std::byte{0x55U}};
    constexpr wim::Hash empty_legacy{0xdaU, 0x39U, 0xa3U, 0xeeU, 0x5eU, 0x6bU, 0x4bU, 0x0dU, 0x32U, 0x55U,
                                     0xbfU, 0xefU, 0x95U, 0x60U, 0x18U, 0x90U, 0xafU, 0xd8U, 0x07U, 0x09U};
    REQUIRE_TRUE(flitzzip::checked_empty_sha256() == empty_digest);
    REQUIRE_TRUE(wim::legacy_sha1(wim::View{}) == empty_legacy);
    REQUIRE_TRUE(empty_legacy != wim::Hash{});
    expect_refusal([&] { (void)flitzzip::checked_sha256_bytes({}); }, "checked SHA-256 extent exceeds");
    expect_refusal([&] { flitzzip::CheckedSha256Stream invalid(0U); }, "checked SHA-256 extent exceeds");

    const auto ownership = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                 "flitzzip-wim-checked-empty-test");
    const auto zero = ownership.directory / "empty.bin";
    const auto nonempty = ownership.directory / "nonempty.bin";
    const auto target = ownership.directory / "leaf.bin";
    const auto create_empty = [](const std::filesystem::path& path) {
        const auto handle =
            CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(handle != INVALID_HANDLE_VALUE);
        REQUIRE_TRUE(CloseHandle(handle) != 0);
        REQUIRE_EQ(std::filesystem::file_size(path), 0U);
    };
    const Bytes old_bytes{0x6fU, 0x6cU, 0x64U};
    create_empty(zero);
    write_owned_classic_fixture(nonempty, old_bytes);
    write_owned_classic_fixture(target, old_bytes);
    {
        auto pin = flitzzip::pin_source_file(zero);
        pin.require_held_empty_eof();
        std::array<std::uint8_t, 1U> scratch{0xa5U};
        expect_refusal([&] { (void)pin.exact_read_at(0U, scratch); }, "held source read extent");
        REQUIRE_EQ(scratch.front(), 0xa5U);
        const auto writer = CreateFileW(flitzzip::windows_api_path(zero).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        const auto writer_error = writer == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        if (writer != INVALID_HANDLE_VALUE)
            REQUIRE_TRUE(CloseHandle(writer) != 0);
        REQUIRE_TRUE(writer == INVALID_HANDLE_VALUE && writer_error == ERROR_SHARING_VIOLATION);
        auto moved = std::move(pin);
        expect_refusal([&] { pin.require_held_empty_eof(); }, "source session is no longer active");
        moved.require_held_empty_eof();
    }
    {
        const auto pin = flitzzip::pin_source_file(nonempty);
        expect_refusal([&] { pin.require_held_empty_eof(); }, "held empty source extent refused");
        REQUIRE_EQ(read_small_classic_file(nonempty, 3U), "old");
    }
    {
        const auto alias = ownership.directory / "empty-alias.bin";
        REQUIRE_TRUE(CreateHardLinkW(flitzzip::windows_api_path(alias).c_str(),
                                     flitzzip::windows_api_path(zero).c_str(), nullptr) != 0);
        {
            const auto pin = flitzzip::pin_source_file(zero);
            expect_refusal([&] { pin.require_held_empty_eof(); },
                           "held empty source regular single-link extent refused");
        }
        REQUIRE_TRUE(std::filesystem::remove(alias));
        flitzzip::pin_source_file(zero).require_held_empty_eof();
    }
    const auto write_nonempty_temp = [&](const std::filesystem::path& path) {
        std::ofstream out(path, std::ios::binary);
        REQUIRE_TRUE(out.good());
        out.put('x');
        out.close();
        REQUIRE_TRUE(out.good());
    };
    const auto preserved = [&] { REQUIRE_EQ(read_small_classic_file(target, 3U), "old"); };
    {
        flitzzip::FilePublishTransaction wrong(target);
        create_empty(wrong.staging_path());
        auto other_digest = empty_digest;
        other_digest.front() ^= std::byte{1U};
        expect_refusal([&] { wrong.commit_checked_empty_sha256(true, {}, other_digest); },
                       "checked empty publication payload digest mismatch");
        preserved();
    }
    {
        flitzzip::FilePublishTransaction wrong(target);
        write_nonempty_temp(wrong.staging_path());
        expect_refusal([&] { wrong.commit_checked_empty_sha256(true, {}, empty_digest); },
                       "checked empty publication payload identity or extent refused");
        preserved();
    }
    {
        flitzzip::FilePublishTransaction wrong(target);
        create_empty(wrong.staging_path());
        expect_refusal([&] { wrong.commit_checked_sha256(true, {}, 0U, empty_digest); },
                       "checked publication payload identity or extent refused");
        preserved();
    }
    {
        flitzzip::FilePublishTransaction wrong(target);
        REQUIRE_TRUE(CreateHardLinkW(flitzzip::windows_api_path(wrong.staging_path()).c_str(),
                                     flitzzip::windows_api_path(zero).c_str(), nullptr) != 0);
        expect_refusal([&] { wrong.commit_checked_empty_sha256(true, {}, empty_digest); },
                       "publication payload is not an unlinked ordinary file");
        preserved();
    }
    {
        flitzzip::FilePublishTransaction wrong(target);
        create_empty(wrong.staging_path());
        expect_refusal([&] { wrong.commit_checked_empty_sha256(false, {}, empty_digest); },
                       "refusing to overwrite existing file");
        preserved();
    }
    const auto modified = flitzzip::archive_timestamp_from_windows_ticks(UINT64_C(134261113356411929));
    REQUIRE_TRUE(modified.has_value());
    {
        flitzzip::FilePublishTransaction good(target);
        create_empty(good.staging_path());
        good.commit_checked_empty_sha256(true, modified, empty_digest);
    }
    REQUIRE_EQ(std::filesystem::file_size(target), 0U);
    REQUIRE_EQ(classic_modified_ticks(target), UINT64_C(134261113356411929));
    flitzzip::pin_source_file(target).require_held_empty_eof();
    const auto new_target = ownership.directory / "new-empty.bin";
    {
        flitzzip::FilePublishTransaction good(new_target);
        create_empty(good.staging_path());
        good.commit_checked_empty_sha256(false, modified, empty_digest);
    }
    REQUIRE_EQ(std::filesystem::file_size(new_target), 0U);
    REQUIRE_EQ(classic_modified_ticks(new_target), UINT64_C(134261113356411929));
    flitzzip::pin_source_file(new_target).require_held_empty_eof();
    REQUIRE_EQ(read_small_classic_file(nonempty, 3U), "old");
    flitzzip::pin_source_file(zero).require_held_empty_eof();
#endif
    require_unchanged_legacy_module(initial_module);
}

TEST_CASE(wim_classic_materialization_alias_pairs_preserve_verification_and_prevent_output) {
    using Backend = flitzzip::WimReadBackend;
    struct Profile {
        Backend inspect;
        Backend extract;
    };
    constexpr std::array<Profile, 3> profiles{{
        {Backend::OriginalClassicCandidate, Backend::OriginalClassicCandidate},
        {Backend::OriginalClassicStreamedCandidate, Backend::OriginalClassicStreamedExtractionCandidate},
        {Backend::OriginalClassicStreamedUnicodeCandidate, Backend::OriginalClassicStreamedUnicodeExtractionCandidate},
    }};
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-materialization-alias-test");
    const auto root = reservation.directory;
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    const Bytes first{0x61U};
    const Bytes second{0x62U};
    constexpr auto time = UINT64_C(132537600000000000);
    const auto make = [&](std::size_t which) {
        wim::RawWriteImage image;
        image.guid[0] = 0x57U;
        image.guid[1] = static_cast<wim::Byte>(which + 1U);
        image.name = "Materialization path fixture";
        image.root_filetimes = {time, time, time};
        if (which == 0U) {
            image.entries = {
                {.path = "plain.txt", .directory = false, .filetimes = {time, time, time}, .bytes = first},
                {.path = " plain.txt", .directory = false, .filetimes = {time, time, time}, .bytes = second},
            };
        } else if (which == 1U) {
            image.entries = {
                {.path = "dir", .directory = true, .filetimes = {time, time, time}, .bytes = {}},
                {.path = "dir/one.txt", .directory = false, .filetimes = {time, time, time}, .bytes = first},
                {.path = " dir", .directory = true, .filetimes = {time, time, time}, .bytes = {}},
                {.path = " dir/two.txt", .directory = false, .filetimes = {time, time, time}, .bytes = second},
            };
        } else {
            REQUIRE_EQ(which, 2U);
            image.entries = {
                {.path = " leading.txt", .directory = false, .filetimes = {time, time, time}, .bytes = second},
            };
        }
        return wim::write_raw_image(image);
    };
    const std::array<std::vector<std::string>, 2> names{{
        {"plain.txt", " plain.txt"},
        {"dir", "dir/one.txt", " dir", " dir/two.txt"},
    }};
    for (std::size_t which = 0; which < names.size(); ++which) {
        const auto archive = root / ("alias-" + std::to_string(which) + ".wim");
        const auto bytes = make(which);
        write_owned_classic_fixture(archive, bytes);
        for (std::size_t lane = 0; lane < profiles.size(); ++lane) {
            const auto profile = profiles[lane];
            const auto inventory = flitzzip::inspect_wim_with_backend(archive, {}, profile.inspect);
            REQUIRE_EQ(inventory.members.size(), names[which].size());
            for (const auto& name : names[which]) {
                REQUIRE_TRUE(std::ranges::any_of(inventory.members, [&](const auto& row) { return row.path == name; }));
            }
            const auto verified = flitzzip::verify_wim_with_backend(archive, {}, profile.inspect);
            REQUIRE_EQ(verified.entries, names[which].size());
            REQUIRE_EQ(verified.output_bytes, 2U);
            const auto extract = [&](const flitzzip::ExtractionDestination& target) {
                (void)flitzzip::extract_wim_in_context_with_backend(archive, target, {}, profile.extract);
            };
            const auto require_refusal = [&](const std::filesystem::path& output, bool staged) {
                bool alias = false;
                try {
                    flitzzip::ExtractionPublicationOptions options{};
                    options.destination = output;
                    options.overwrite = true;
                    options.validate_before_publish = staged;
                    flitzzip::extract_with_publication_context(options, extract);
                } catch (const flitzzip::SecurityError& error) {
                    const auto message = std::string_view(error.what());
                    alias = message.find("ambiguous Windows leading-space aliases") != std::string_view::npos;
                }
                REQUIRE_TRUE(alias);
            };
            const auto prefix = "case-" + std::to_string(which) + "-" + std::to_string(lane);
            const auto absent = root / (prefix + "-absent");
            require_refusal(absent, false);
            REQUIRE_TRUE(!std::filesystem::exists(absent));
            for (const bool staged : {false, true}) {
                const auto output = root / (prefix + (staged ? "-staged" : "-direct"));
                flitzzip::create_verified_directories(output);
                const auto sentinel = output / "plain.txt";
                write_owned_classic_fixture(sentinel, first);
                require_refusal(output, staged);
                REQUIRE_EQ(read_small_classic_file(sentinel, first.size()), "a");
                const std::filesystem::directory_iterator end;
                const auto count = std::distance(std::filesystem::directory_iterator(output), end);
                REQUIRE_EQ(count, 1);
                REQUIRE_EQ(std::filesystem::directory_iterator(output)->path(), sentinel);
            }
        }
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()),
                   std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }
    const auto single = root / "single.wim";
    const auto single_bytes = make(2U);
    write_owned_classic_fixture(single, single_bytes);
    for (std::size_t lane = 0; lane < profiles.size(); ++lane) {
        const auto profile = profiles[lane];
        const auto inventory = flitzzip::inspect_wim_with_backend(single, {}, profile.inspect);
        REQUIRE_EQ(inventory.members.size(), 1U);
        REQUIRE_EQ(inventory.members[0].path, " leading.txt");
        const auto output = root / ("positive-" + std::to_string(lane));
        REQUIRE_EQ(flitzzip::extract_wim_with_backend(single, output, false, {}, profile.extract).entries, 1U);
        const auto entry = std::filesystem::directory_iterator(output)->path();
        REQUIRE_EQ(entry.filename().string(), " leading.txt");
        REQUIRE_EQ(read_small_classic_file(std::filesystem::path{flitzzip::windows_api_path(entry)}, 1U), "b");
        const std::filesystem::directory_iterator end;
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), end), 1);
    }
#else
    const auto absent = root / "absent.wim";
    const auto output = root / "absent-output";
    for (const auto& profile : profiles) {
        require_archive_refusal(
            [&] { (void)flitzzip::extract_wim_with_backend(absent, output, false, {}, profile.extract); },
            "classic WIM candidate is not built");
    }
    REQUIRE_TRUE(!std::filesystem::exists(output));
#endif
    require_unchanged_legacy_module(initial_module);
}

TEST_CASE(wim_classic_streamed_extraction_candidate_checked_publish) {
    constexpr auto extraction = flitzzip::WimReadBackend::OriginalClassicStreamedExtractionCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto owned = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                             "flitzzip-wim-streamed-extraction-test");
    const auto root = owned.directory;
    const auto absent = root / "absent.wim";
    const auto absent_output = root / "absent-output";
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, extraction); },
                            "classic streamed WIM extraction candidate supports extraction only");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, extraction); },
                            "classic streamed WIM extraction candidate supports extraction only");
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));

    const auto raw_basic = read_small_classic_file(classic_wim_fixture(), 1715U);
    Bytes basic(raw_basic.size());
    std::ranges::transform(raw_basic, basic.begin(),
                           [](char value) { return static_cast<wim::Byte>(static_cast<unsigned char>(value)); });
    const auto basic_archive = root / "basic.wim";
    write_owned_classic_fixture(basic_archive, basic);
    const auto basic_out = root / "basic-restored";
    const auto basic_stats = flitzzip::extract_wim_with_backend(basic_archive, basic_out, false, {}, extraction);
    REQUIRE_EQ(basic_stats.input_bytes, 1715U);
    REQUIRE_EQ(basic_stats.output_bytes, 17U);
    REQUIRE_EQ(basic_stats.entries, 3U);
    REQUIRE_TRUE(!basic_stats.gpu_used);
    check_classic_restored_basic(basic_out);
    REQUIRE_EQ(read_small_classic_file(basic_archive, 1715U), raw_basic);

    // Prior exact original raw and genuine LZX two compressed / one stored
    // windows. Three separate output refs, including duplicate data ownership.
    const auto fixture = flitz::research::wim_streamed_fixture::make_fixture();
    const auto check_duplicates = [&](const std::filesystem::path& output) {
        const std::string plain(reinterpret_cast<const char*>(fixture.plain.data()), fixture.plain.size());
        const std::string tiny(reinterpret_cast<const char*>(fixture.tiny.data()), fixture.tiny.size());
        REQUIRE_EQ(read_small_classic_file(output / "folder" / "alpha.bin", fixture.plain.size()), plain);
        REQUIRE_EQ(read_small_classic_file(output / "folder" / "repeat.bin", fixture.plain.size()), plain);
        REQUIRE_EQ(read_small_classic_file(output / "tiny.bin", fixture.tiny.size()), tiny);
        const auto first = flitzzip::pin_source_file(output / "folder" / "alpha.bin");
        REQUIRE_TRUE(!first.refers_to_same_file(output / "folder" / "repeat.bin"));
    };
    for (const bool packed : {false, true}) {
        const auto& bytes = packed ? fixture.packed : fixture.raw;
        const auto archive = root / (packed ? "authored-lzx.wim" : "authored-raw.wim");
        const auto output = root / (packed ? "authored-lzx-out" : "authored-raw-out");
        write_owned_classic_fixture(archive, bytes);
        const auto stats = flitzzip::extract_wim_with_backend(archive, output, false, {}, extraction);
        REQUIRE_EQ(stats.input_bytes, bytes.size());
        REQUIRE_EQ(stats.output_bytes, 131111U);
        REQUIRE_EQ(stats.entries, 4U);
        REQUIRE_TRUE(!stats.gpu_used);
        check_duplicates(output);
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()),
                   std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }

    // Exact previously maintained independently authored native Cabinet
    // fixture: two real XPRESS-HUFF windows and one stored window. No archive
    // writer/provider acquisition and no new compression profile.
    const auto xpress_plain = flitz::research::wim_cabinet_fixture::independent_expected();
    const auto xpress_bytes = flitz::research::wim_cabinet_fixture::independent_archive(xpress_plain);
    const auto xpress_archive = root / "authored-xpress.wim";
    const auto xpress_out = root / "authored-xpress-out";
    write_owned_classic_fixture(xpress_archive, xpress_bytes);
    const auto xpress = flitzzip::extract_wim_with_backend(xpress_archive, xpress_out, false, {}, extraction);
    REQUIRE_EQ(xpress.input_bytes, 33864U);
    REQUIRE_EQ(xpress.output_bytes, 65836U);
    REQUIRE_EQ(xpress.entries, 1U);
    REQUIRE_TRUE(!xpress.gpu_used);
    REQUIRE_EQ(read_small_classic_file(xpress_out / "data.bin", xpress_plain.size()),
               std::string(reinterpret_cast<const char*>(xpress_plain.data()), xpress_plain.size()));
    REQUIRE_EQ(read_small_classic_file(xpress_archive, xpress_bytes.size()),
               std::string(reinterpret_cast<const char*>(xpress_bytes.data()), xpress_bytes.size()));

    // Metadata/profile/digest refusal precedes any intended destination
    // file. Existing owned sentinel and absent nested directory survive.
    auto corrupt = basic;
    const auto summary = wim::parse(corrupt);
    const auto resource =
        std::ranges::find_if(summary.entries, [](const auto& entry) { return entry.resource.flags == 0U; });
    REQUIRE_TRUE(resource != summary.entries.end());
    const auto at = static_cast<std::size_t>(resource->resource.stored.offset);
    REQUIRE_TRUE(at < corrupt.size());
    corrupt[at] = static_cast<wim::Byte>(corrupt[at] ^ 1U);
    const auto corrupt_archive = root / "corrupt.wim";
    write_owned_classic_fixture(corrupt_archive, corrupt);
    const Bytes old_bytes{0x6fU, 0x6cU, 0x64U};
    const auto refused_out = root / "refused-out";
    flitzzip::create_verified_directories(refused_out);
    write_owned_classic_fixture(refused_out / "root.txt", old_bytes);
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(corrupt_archive, refused_out, true, {}, extraction); },
        "classic streamed WIM candidate profile or content refused");
    REQUIRE_EQ(read_small_classic_file(refused_out / "root.txt", 3U), "old");
    REQUIRE_TRUE(!std::filesystem::exists(refused_out / "nested"));

    // Cooperatively cancel only once the operation has created its owned
    // private stage during validation/staging, before final publication.
    const auto cancelled_out = root / "cancelled-out";
    flitzzip::create_verified_directories(cancelled_out);
    write_owned_classic_fixture(cancelled_out / "root.txt", old_bytes);
    struct Cancelled {};
    bool stage_seen = false, cancelled = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            basic_archive, cancelled_out, true,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note != "Validating")
                    return;
                for (const auto& child : std::filesystem::directory_iterator(cancelled_out)) {
                    if (child.path().filename().native().starts_with(L".fztmp-")) {
                        stage_seen = true;
                        throw Cancelled{};
                    }
                }
            },
            extraction);
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_TRUE(stage_seen && cancelled);
    REQUIRE_EQ(read_small_classic_file(cancelled_out / "root.txt", 3U), "old");
    REQUIRE_TRUE(!std::filesystem::exists(cancelled_out / "nested"));
    std::size_t remaining = 0U;
    for (const auto& child : std::filesystem::directory_iterator(cancelled_out)) {
        REQUIRE_EQ(child.path().filename(), std::filesystem::path("root.txt"));
        ++remaining;
    }
    REQUIRE_EQ(remaining, 1U);
    REQUIRE_EQ(read_small_classic_file(basic_archive, 1715U), raw_basic);

    // Same-owner synchronous callback controls. A directory can be converted
    // in place even while an ordinary no-delete directory handle is held;
    // the actual candidate must refuse before any foreign write or cleanup.
    const auto outside = root / "callback-outside";
    flitzzip::create_verified_directories(outside);
    const auto outside_sentinel = outside / "sentinel.txt";
    const Bytes outside_bytes{0x6fU, 0x75U, 0x74U, 0x73U, 0x69U, 0x64U, 0x65U};
    write_owned_classic_fixture(outside_sentinel, outside_bytes);
    const auto identity_of = [&](const std::filesystem::path& path) {
        const auto h = CreateFileW(flitzzip::windows_api_path(path).c_str(), FILE_READ_ATTRIBUTES,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                   FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(h != INVALID_HANDLE_VALUE);
        BY_HANDLE_FILE_INFORMATION identity{};
        const auto queried = GetFileInformationByHandle(h, &identity);
        REQUIRE_TRUE(CloseHandle(h) != 0);
        REQUIRE_TRUE(queried != 0);
        return identity;
    };
    const auto before_outside = identity_of(outside_sentinel);
    const auto check_outside = [&](const std::filesystem::path& output) {
        REQUIRE_EQ(read_small_classic_file(outside_sentinel, 7U), "outside");
        const auto after = identity_of(outside_sentinel);
        REQUIRE_EQ(after.dwVolumeSerialNumber, before_outside.dwVolumeSerialNumber);
        REQUIRE_EQ(after.nFileIndexHigh, before_outside.nFileIndexHigh);
        REQUIRE_EQ(after.nFileIndexLow, before_outside.nFileIndexLow);
        REQUIRE_EQ(after.nNumberOfLinks, before_outside.nNumberOfLinks);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(outside), std::filesystem::directory_iterator{}),
                   1);
        REQUIRE_EQ(read_small_classic_file(output / "root.txt", 3U), "old");
        REQUIRE_TRUE(!std::filesystem::exists(output / "nested"));
        std::size_t count = 0U;
        for (const auto& child : std::filesystem::directory_iterator(output)) {
            REQUIRE_EQ(child.path().filename(), std::filesystem::path("root.txt"));
            ++count;
        }
        REQUIRE_EQ(count, 1U);
    };
    const auto find_stage_image = [](const std::filesystem::path& output) {
        for (const auto& child : std::filesystem::directory_iterator(output)) {
            if (child.path().filename().native().starts_with(L".fztmp-")) {
                const auto image = child.path() / "image-1";
                if (std::filesystem::is_directory(image))
                    return image;
            }
        }
        return std::filesystem::path{};
    };
    const auto image_swap = root / "callback-image-swap";
    flitzzip::create_verified_directories(image_swap);
    write_owned_classic_fixture(image_swap / "root.txt", old_bytes);
    bool image_changed = false, image_refused = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            basic_archive, image_swap, true,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note != "Validating" || image_changed)
                    return;
                const auto image = find_stage_image(image_swap);
                if (!image.empty() && std::filesystem::is_empty(image)) {
                    REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(
                        image, outside, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
                    image_changed = true;
                }
            },
            extraction);
    } catch (const flitzzip::SecurityError&) {
        image_refused = true;
    }
    REQUIRE_TRUE(image_changed && image_refused);
    check_outside(image_swap);

    // After both staged files exist, replace a previously admitted directory
    // before roster enumeration. Its private old ordinary directory stays
    // beneath the stage; the replacement points at the owned outside sentinel.
    const auto roster_swap = root / "callback-roster-swap";
    flitzzip::create_verified_directories(roster_swap);
    write_owned_classic_fixture(roster_swap / "root.txt", old_bytes);
    bool roster_changed = false, roster_refused = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            basic_archive, roster_swap, true,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note != "Validating" || roster_changed)
                    return;
                const auto image = find_stage_image(roster_swap);
                if (image.empty() || !std::filesystem::exists(image / "root.txt") ||
                    !std::filesystem::exists(image / "nested" / "hello.txt"))
                    return;
                std::error_code rename_error;
                std::filesystem::rename(image / "nested", image / "saved-nested", rename_error);
                REQUIRE_TRUE(!rename_error);
                REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(
                    image / "nested", outside, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
                roster_changed = true;
            },
            extraction);
    } catch (const flitzzip::SecurityError&) {
        roster_refused = true;
    }
    REQUIRE_TRUE(roster_changed && roster_refused);
    check_outside(roster_swap);

    // A data-proof callback cannot see a reserved but unopened payload now.
    // Once a private reservation becomes visible, its CREATE_NEW ordinary
    // payload is already held: an alias-at-name and a writable reopen both
    // refuse before the callback cancels. No foreign bytes are written.
    const auto alias_out = root / "callback-leaf-alias";
    flitzzip::create_verified_directories(alias_out);
    write_owned_classic_fixture(alias_out / "root.txt", old_bytes);
    bool leaf_seen = false, leaf_cancelled = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            basic_archive, alias_out, true,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note != "Validating")
                    return;
                const auto image = find_stage_image(alias_out);
                if (image.empty())
                    return;
                for (const auto& parent : {image, image / "nested"}) {
                    if (!std::filesystem::is_directory(parent))
                        continue;
                    for (const auto& child : std::filesystem::directory_iterator(parent)) {
                        if (!child.path().filename().native().starts_with(L".fztmp-"))
                            continue;
                        const auto payload = child.path() / "payload.tmp";
                        REQUIRE_TRUE(std::filesystem::is_regular_file(payload));
                        leaf_seen = true;
                        const auto payload_native = flitzzip::windows_api_path(payload);
                        const auto sentinel_native = flitzzip::windows_api_path(outside_sentinel);
                        const auto linked = CreateHardLinkW(payload_native.c_str(), sentinel_native.c_str(), nullptr);
                        const auto link_error = GetLastError();
                        REQUIRE_TRUE(linked == 0 &&
                                     (link_error == ERROR_ALREADY_EXISTS || link_error == ERROR_FILE_EXISTS));
                        const auto writer = CreateFileW(payload_native.c_str(), GENERIC_WRITE,
                                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
                        const auto writer_error = GetLastError();
                        if (writer != INVALID_HANDLE_VALUE)
                            REQUIRE_TRUE(CloseHandle(writer) != 0);
                        REQUIRE_TRUE(writer == INVALID_HANDLE_VALUE && writer_error == ERROR_SHARING_VIOLATION);
                        throw Cancelled{};
                    }
                }
            },
            extraction);
    } catch (const Cancelled&) {
        leaf_cancelled = true;
    }
    REQUIRE_TRUE(leaf_seen && leaf_cancelled);
    check_outside(alias_out);
    REQUIRE_EQ(read_small_classic_file(basic_archive, 1715U), raw_basic);
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, extraction); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, extraction); },
                            "classic WIM candidate is not built");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(absent, absent_output, false, {}, extraction); },
        "classic WIM candidate is not built");
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));
#endif
    require_unchanged_legacy_module(initial_module);
}

TEST_CASE(wim_classic_streamed_unicode_candidate_held_inspect_verify) {
    constexpr auto streamed = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeCandidate;
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-streamed-unicode-test");
    const auto root = reservation.directory;
    const auto absent = root / "absent.wim";
    const auto output = root / "out";
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace u = flitz::research::wim_streamed_unicode_fixture;
    constexpr auto prior = flitzzip::WimReadBackend::OriginalClassicUnicodeCandidate;
    constexpr auto ascii = flitzzip::WimReadBackend::OriginalClassicStreamedCandidate;
    const auto raw = u::make(u::kTiny, wim::Codec::none, u::kTiny);
    const auto metadata = u::make(u::kTiny, wim::Codec::none, u::kTiny, u::Variant::metadata_only);
    const auto old_lzx = flitz::research::wim_streamed_fixture::make_fixture();
    const auto lzx_record = flitz::research::wim_streamed_fixture::compressed_record();
    const auto lzx = u::make(old_lzx.plain, wim::Codec::lzx, lzx_record);
    const auto xpress_body = flitz::research::wim_cabinet_fixture::independent_expected();
    const auto xpress_original = flitz::research::wim_cabinet_fixture::independent_archive(xpress_body);
    const auto xpress_summary = wim::parse(xpress_original, wim::kStreamedClassicIngress);
    const auto data =
        std::ranges::find_if(xpress_summary.entries, [](const auto& entry) { return entry.resource.flags == 4U; });
    REQUIRE_TRUE(data != xpress_summary.entries.end());
    REQUIRE_EQ(data->resource.logical, xpress_body.size());
    REQUIRE_EQ(data->hash, wim::legacy_sha1(xpress_body));
    const auto xpress = u::make(xpress_body, wim::Codec::xpress, wim::extent(xpress_original, data->resource));

    REQUIRE_EQ(raw.size(), 1758U);
    REQUIRE_TRUE(
        (flitz::research::wim_cabinet_fixture::fixture_sha256(raw) ==
         std::array<wim::Byte, 32U>{0x4fU, 0x40U, 0x27U, 0x81U, 0x5fU, 0x34U, 0x93U, 0x3cU, 0x16U, 0x29U, 0xddU,
                                    0x81U, 0x94U, 0x6fU, 0xfcU, 0xa3U, 0x7eU, 0x8aU, 0x61U, 0x64U, 0xfdU, 0xccU,
                                    0x66U, 0xc2U, 0xa9U, 0xaeU, 0xb7U, 0xf5U, 0x60U, 0xfeU, 0x76U, 0x75U}));
    REQUIRE_EQ(metadata.size(), 1690U);
    REQUIRE_TRUE(
        (flitz::research::wim_cabinet_fixture::fixture_sha256(metadata) ==
         std::array<wim::Byte, 32U>{0x77U, 0x4bU, 0x4cU, 0x0cU, 0xdbU, 0x4aU, 0x5bU, 0x92U, 0x95U, 0x90U, 0xdfU,
                                    0x51U, 0x13U, 0xd4U, 0x7aU, 0xceU, 0x1cU, 0xaaU, 0x75U, 0xfaU, 0xb8U, 0xbfU,
                                    0x05U, 0x13U, 0x8eU, 0x87U, 0x2cU, 0x94U, 0xa3U, 0xc1U, 0x5aU, 0x29U}));
    REQUIRE_EQ(lzx.size(), 1965U);
    REQUIRE_TRUE(
        (flitz::research::wim_cabinet_fixture::fixture_sha256(lzx) ==
         std::array<wim::Byte, 32U>{0x4cU, 0xb2U, 0xf5U, 0xd7U, 0x7bU, 0x9cU, 0x83U, 0x05U, 0x27U, 0x75U, 0x46U,
                                    0x02U, 0x00U, 0x6aU, 0xeaU, 0x9dU, 0xe8U, 0xeaU, 0xb7U, 0x3cU, 0x43U, 0xa2U,
                                    0xe1U, 0x30U, 0xb9U, 0x9eU, 0x61U, 0xa7U, 0x68U, 0x77U, 0xaeU, 0x26U}));
    REQUIRE_EQ(xpress.size(), 35060U);
    REQUIRE_TRUE(
        (flitz::research::wim_cabinet_fixture::fixture_sha256(xpress) ==
         std::array<wim::Byte, 32U>{0x88U, 0x20U, 0x27U, 0x31U, 0x7dU, 0xedU, 0xd9U, 0x95U, 0x18U, 0x76U, 0xaeU,
                                    0x9dU, 0x76U, 0x31U, 0xe4U, 0x60U, 0x03U, 0x8bU, 0x2fU, 0xa9U, 0xebU, 0xbbU,
                                    0xf6U, 0x9aU, 0x71U, 0xa1U, 0x8eU, 0xd6U, 0x49U, 0x25U, 0xd4U, 0x71U}));

    const auto check_archive = [&](std::string_view label, const Bytes& bytes, std::uint64_t logical) {
        const auto archive = root / (std::string(label) + ".wim");
        write_owned_classic_fixture(archive, bytes);
        const auto first = flitzzip::inspect_wim_with_backend(archive, {}, prior);
        const auto second = flitzzip::inspect_wim_with_backend(archive, {}, streamed);
        REQUIRE_EQ(first.archive_bytes, bytes.size());
        REQUIRE_EQ(second.archive_bytes, first.archive_bytes);
        REQUIRE_EQ(first.declared_output_bytes, logical);
        REQUIRE_EQ(second.declared_output_bytes, logical);
        REQUIRE_EQ(first.checked_member_payloads, 3U);
        REQUIRE_EQ(second.checked_member_payloads, first.checked_member_payloads);
        auto a = first.members;
        auto b = second.members;
        std::ranges::sort(a, {}, &flitzzip::ArchiveMemberInfo::path);
        std::ranges::sort(b, {}, &flitzzip::ArchiveMemberInfo::path);
        REQUIRE_EQ(a.size(), 4U);
        REQUIRE_EQ(b.size(), a.size());
        for (std::size_t i = 0U; i < a.size(); ++i) {
            REQUIRE_EQ(b[i].path, a[i].path);
            REQUIRE_EQ(b[i].directory, a[i].directory);
            REQUIRE_EQ(b[i].size, a[i].size);
        }
        const auto member = [&](std::string_view path, bool directory, std::uint64_t extent) {
            const auto found = std::ranges::find_if(b, [path](const auto& entry) { return entry.path == path; });
            REQUIRE_TRUE(found != b.end());
            REQUIRE_EQ(found->directory, directory);
            REQUIRE_EQ(found->size, extent);
        };
        member(u::kDir, true, 0U);
        member(u::kNested, false, logical / 2U);
        member(u::kEmpty, false, 0U);
        member(u::kRepeat, false, logical / 2U);
        const auto verified = flitzzip::verify_wim_with_backend(archive, {}, streamed);
        REQUIRE_EQ(verified.input_bytes, bytes.size());
        REQUIRE_EQ(verified.output_bytes, logical);
        REQUIRE_EQ(verified.entries, 4U);
        REQUIRE_TRUE(!verified.gpu_used);
        require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(archive, {}, ascii); },
                                "classic streamed WIM candidate profile or content refused");
        require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, {}, streamed); },
                                "classic streamed WIM candidate supports inspection and verification only");
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()),
                   std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
        REQUIRE_TRUE(!std::filesystem::exists(output));
    };
    check_archive("raw", raw, 32U);
    check_archive("metadata", metadata, 0U);
    check_archive("lzx", lzx, 131106U);
    check_archive("xpress", xpress, 131672U);
    const std::array invalid{u::Variant::foreign_alias, u::Variant::nul, u::Variant::unpaired,
                             u::Variant::reserved_stem, u::Variant::bad_refs};
    for (std::size_t i = 0U; i < invalid.size(); ++i) {
        const auto bytes = u::make(old_lzx.plain, wim::Codec::lzx, lzx_record, invalid[i]);
        const auto archive = root / ("refused-" + std::to_string(i) + ".wim");
        write_owned_classic_fixture(archive, bytes);
        require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(archive, {}, streamed); },
                                "classic streamed WIM candidate profile or content refused");
        require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(archive, {}, streamed); },
                                "classic streamed WIM candidate profile or content refused");
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()),
                   std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }
    auto corrupt = raw;
    const auto shape = wim::parse(corrupt, wim::kStreamedClassicIngress);
    REQUIRE_EQ(shape.entries.size(), 2U);
    const auto at = static_cast<std::size_t>(shape.entries[1U].resource.stored.offset);
    REQUIRE_TRUE(at < corrupt.size());
    corrupt.at(at) = static_cast<wim::Byte>(corrupt.at(at) ^ 1U);
    const auto bad_data = root / "bad-data.wim";
    write_owned_classic_fixture(bad_data, corrupt);
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(bad_data, {}, streamed); },
                            "classic streamed WIM candidate profile or content refused");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(bad_data, {}, streamed); },
                            "classic streamed WIM candidate profile or content refused");
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(absent, output, false, {}, streamed); },
                            "classic streamed WIM candidate supports inspection and verification only");
    struct Cancelled {};
    std::size_t checkpoints = 0U;
    bool cancelled = false;
    try {
        (void)flitzzip::inspect_wim_with_backend(
            root / "lzx.wim",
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
    REQUIRE_EQ(flitzzip::verify_wim_with_backend(root / "lzx.wim", {}, streamed).output_bytes, 131106U);
#else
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

TEST_CASE(wim_classic_streamed_unicode_extraction_candidate_checked_publish) {
    constexpr auto extraction = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate;
    constexpr auto verify_only = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-streamed-unicode-extraction-test");
    const auto root = reservation.directory;
    const auto absent = root / "absent.wim";
    const auto absent_output = root / "absent-output";
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace u = flitz::research::wim_streamed_unicode_fixture;
    constexpr auto owned = flitzzip::WimReadBackend::OriginalClassicUnicodeCandidate;
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, extraction); },
                            "classic streamed WIM extraction candidate supports extraction only");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, extraction); },
                            "classic streamed WIM extraction candidate supports extraction only");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(absent, absent_output, false, {}, verify_only); },
        "classic streamed WIM candidate supports inspection and verification only");
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));

    const auto raw = u::make(u::kTiny, wim::Codec::none, u::kTiny);
    const auto metadata = u::make(u::kTiny, wim::Codec::none, u::kTiny, u::Variant::metadata_only);
    const auto names_only = u::make(u::kTiny, wim::Codec::none, u::kTiny, u::Variant::names_only);
    const auto old_lzx = flitz::research::wim_streamed_fixture::make_fixture();
    const auto lzx_record = flitz::research::wim_streamed_fixture::compressed_record();
    const auto lzx = u::make(old_lzx.plain, wim::Codec::lzx, lzx_record);
    const auto xpress_body = flitz::research::wim_cabinet_fixture::independent_expected();
    const auto xpress_original = flitz::research::wim_cabinet_fixture::independent_archive(xpress_body);
    const auto xpress_summary = wim::parse(xpress_original, wim::kStreamedClassicIngress);
    const auto data =
        std::ranges::find_if(xpress_summary.entries, [](const auto& entry) { return entry.resource.flags == 4U; });
    REQUIRE_TRUE(data != xpress_summary.entries.end());
    REQUIRE_EQ(data->resource.logical, xpress_body.size());
    REQUIRE_EQ(data->hash, wim::legacy_sha1(xpress_body));
    const auto xpress = u::make(xpress_body, wim::Codec::xpress, wim::extent(xpress_original, data->resource));
    REQUIRE_EQ(raw.size(), 1758U);
    REQUIRE_EQ(metadata.size(), 1690U);
    REQUIRE_EQ(names_only.size(), 1758U);
    REQUIRE_EQ(lzx.size(), 1965U);
    REQUIRE_EQ(xpress.size(), 35060U);

    const std::filesystem::path folder(L"caf\u00e9");
    const auto nested = folder / L"\u65e5\u672c-\U0001f680.txt";
    const std::filesystem::path empty_name(L"empty-\u00e9.txt");
    const std::filesystem::path repeat_name(L"empty-b.txt");
    constexpr auto fixture_time = UINT64_C(132537600000000000);
    const auto expected_bytes = [](wim::View body) {
        return body.empty() ? std::string{} : std::string(reinterpret_cast<const char*>(body.data()), body.size());
    };
    const auto check_output = [&](const std::filesystem::path& output, wim::View body, bool empty_only,
                                  bool all_nonempty) {
        const auto plain = expected_bytes(body);
        const auto regular = empty_only ? std::string{} : plain;
        const auto absent_body = all_nonempty ? plain : std::string{};
        REQUIRE_TRUE(std::filesystem::is_directory(output / folder));
        REQUIRE_EQ(read_small_classic_file(output / nested, regular.size()), regular);
        REQUIRE_EQ(read_small_classic_file(output / repeat_name, regular.size()), regular);
        REQUIRE_EQ(read_small_classic_file(output / empty_name, absent_body.size()), absent_body);
        const auto first = flitzzip::pin_source_file(output / nested);
        const auto second = flitzzip::pin_source_file(output / repeat_name);
        const auto third = flitzzip::pin_source_file(output / empty_name);
        REQUIRE_TRUE(!first.refers_to_same_file(output / repeat_name));
        REQUIRE_TRUE(!first.refers_to_same_file(output / empty_name));
        REQUIRE_TRUE(!second.refers_to_same_file(output / empty_name));
        if (empty_only) {
            first.require_held_empty_eof();
            second.require_held_empty_eof();
        }
        if (!all_nonempty)
            third.require_held_empty_eof();
        for (const auto& path : {folder, nested, empty_name, repeat_name})
            REQUIRE_EQ(classic_modified_ticks(output / path), fixture_time);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   3);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(output / folder), std::filesystem::directory_iterator{}),
            1);
    };
    const auto positive = [&](std::string_view label, const Bytes& bytes, wim::View body, bool empty_only,
                              bool all_nonempty, std::uint64_t logical) {
        const auto archive = root / (std::string(label) + ".wim");
        const auto output = root / (std::string(label) + "-streamed");
        const auto comparison = root / (std::string(label) + "-owned");
        write_owned_classic_fixture(archive, bytes);
        std::uint64_t last_bytes = 0U, last_entries = 0U;
        bool seen = false;
        const auto stats = flitzzip::extract_wim_with_backend(
            archive, output, false,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note == "Validating")
                    return;
                REQUIRE_TRUE(progress.processed_bytes >= last_bytes && progress.processed_bytes <= logical);
                REQUIRE_TRUE(progress.completed_entries >= last_entries && progress.completed_entries <= 4U);
                last_bytes = progress.processed_bytes;
                last_entries = progress.completed_entries;
                seen = true;
            },
            extraction);
        REQUIRE_TRUE(seen);
        REQUIRE_EQ(last_bytes, logical);
        REQUIRE_EQ(last_entries, 4U);
        REQUIRE_EQ(stats.input_bytes, bytes.size());
        REQUIRE_EQ(stats.output_bytes, logical);
        REQUIRE_EQ(stats.entries, 4U);
        REQUIRE_TRUE(!stats.gpu_used);
        check_output(output, body, empty_only, all_nonempty);

        // Independent, existing explicit original owned candidate comparator,
        // never a fallback for the new streamed extraction route.
        const auto previous = flitzzip::extract_wim_with_backend(archive, comparison, false, {}, owned);
        REQUIRE_EQ(previous.input_bytes, stats.input_bytes);
        REQUIRE_EQ(previous.output_bytes, stats.output_bytes);
        REQUIRE_EQ(previous.entries, stats.entries);
        REQUIRE_TRUE(!previous.gpu_used);
        check_output(comparison, body, empty_only, all_nonempty);
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()), expected_bytes(bytes));
    };
    positive("raw", raw, u::kTiny, false, false, 32U);
    positive("metadata", metadata, u::kTiny, true, false, 0U);
    positive("names-only", names_only, u::kTiny, false, true, 48U);
    positive("lzx", lzx, old_lzx.plain, false, false, 131106U);
    positive("xpress", xpress, xpress_body, false, false, 131672U);

    const Bytes old_bytes{0x6fU, 0x6cU, 0x64U};
    const auto overwrite_out = root / "overwrite";
    flitzzip::create_verified_directories(overwrite_out);
    write_owned_classic_fixture(overwrite_out / empty_name, old_bytes);
    bool overwrite_refused = false;
    try {
        (void)flitzzip::extract_wim_with_backend(root / "metadata.wim", overwrite_out, false, {}, extraction);
    } catch (const flitzzip::Error& error) {
        REQUIRE_TRUE(std::string_view(error.what()).starts_with("refusing to overwrite existing file"));
        overwrite_refused = true;
    }
    REQUIRE_TRUE(overwrite_refused);
    REQUIRE_EQ(read_small_classic_file(overwrite_out / empty_name, 3U), "old");
    // Earlier individual files, if any, are not claimed archive-atomically
    // rolled back. Explicit overwrite then verifies all three empty files.
    const auto replaced =
        flitzzip::extract_wim_with_backend(root / "metadata.wim", overwrite_out, true, {}, extraction);
    REQUIRE_EQ(replaced.output_bytes, 0U);
    REQUIRE_EQ(replaced.entries, 4U);
    check_output(overwrite_out, u::kTiny, true, false);

    const auto make_sentinel = [&](const std::filesystem::path& output) {
        flitzzip::create_verified_directories(output);
        write_owned_classic_fixture(output / empty_name, old_bytes);
    };
    const auto preserved = [&](const std::filesystem::path& output) {
        REQUIRE_EQ(read_small_classic_file(output / empty_name, old_bytes.size()), "old");
        REQUIRE_TRUE(!std::filesystem::exists(output / folder));
        REQUIRE_TRUE(!std::filesystem::exists(output / repeat_name));
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
    };
    const std::array invalid{u::Variant::foreign_alias, u::Variant::nul, u::Variant::unpaired,
                             u::Variant::reserved_stem, u::Variant::bad_refs};
    for (std::size_t i = 0U; i < invalid.size(); ++i) {
        const auto bytes = u::make(old_lzx.plain, wim::Codec::lzx, lzx_record, invalid[i]);
        const auto archive = root / ("refused-" + std::to_string(i) + ".wim");
        const auto output = root / ("refused-" + std::to_string(i));
        write_owned_classic_fixture(archive, bytes);
        make_sentinel(output);
        require_archive_refusal(
            [&] { (void)flitzzip::extract_wim_with_backend(archive, output, true, {}, extraction); },
            "classic streamed WIM candidate profile or content refused");
        preserved(output);
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()), expected_bytes(bytes));
    }
    const auto shape = wim::parse(raw, wim::kStreamedClassicIngress);
    REQUIRE_EQ(shape.entries.size(), 2U);
    for (std::size_t index = 0U; index < shape.entries.size(); ++index) {
        auto wrong = raw;
        const auto offset = static_cast<std::size_t>(shape.entries[index].resource.stored.offset);
        REQUIRE_TRUE(offset < wrong.size());
        wrong.at(offset) = static_cast<wim::Byte>(wrong.at(offset) ^ 1U);
        const auto archive = root / ("corrupt-" + std::to_string(index) + ".wim");
        const auto output = root / ("corrupt-" + std::to_string(index));
        write_owned_classic_fixture(archive, wrong);
        make_sentinel(output);
        require_archive_refusal(
            [&] { (void)flitzzip::extract_wim_with_backend(archive, output, true, {}, extraction); },
            "classic streamed WIM candidate profile or content refused");
        preserved(output);
    }

    const auto outside = root / "unicode-callback-outside";
    flitzzip::create_verified_directories(outside);
    const auto outside_sentinel = outside / "sentinel.txt";
    const Bytes outside_bytes{0x6fU, 0x75U, 0x74U, 0x73U, 0x69U, 0x64U, 0x65U};
    write_owned_classic_fixture(outside_sentinel, outside_bytes);
    const auto outside_identity = [&](const std::filesystem::path& path) {
        const auto handle = CreateFileW(flitzzip::windows_api_path(path).c_str(), FILE_READ_ATTRIBUTES,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(handle != INVALID_HANDLE_VALUE);
        BY_HANDLE_FILE_INFORMATION identity{};
        const auto queried = GetFileInformationByHandle(handle, &identity);
        REQUIRE_TRUE(CloseHandle(handle) != 0);
        REQUIRE_TRUE(queried != 0);
        return identity;
    };
    const auto before_outside = outside_identity(outside_sentinel);
    const auto check_outside = [&] {
        REQUIRE_EQ(read_small_classic_file(outside_sentinel, outside_bytes.size()), "outside");
        const auto after = outside_identity(outside_sentinel);
        REQUIRE_EQ(after.dwVolumeSerialNumber, before_outside.dwVolumeSerialNumber);
        REQUIRE_EQ(after.nFileIndexHigh, before_outside.nFileIndexHigh);
        REQUIRE_EQ(after.nFileIndexLow, before_outside.nFileIndexLow);
        REQUIRE_EQ(after.nNumberOfLinks, before_outside.nNumberOfLinks);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(outside), std::filesystem::directory_iterator{}),
                   1);
    };
    // The candidate owns its absolute input/output spelling before calling
    // synchronous application code. A changed borrowed caller path must not
    // redirect directories, files or finishing timestamp publication.
    const auto snapshot_out = root / "snapshot-output";
    auto borrowed_output = snapshot_out;
    auto borrowed_archive = root / "metadata.wim";
    bool changed_borrow = false;
    const auto snapshot = flitzzip::extract_wim_with_backend(
        borrowed_archive, borrowed_output, false,
        [&](const flitzzip::ProgressSnapshot& progress) {
            if (progress.note == "Validating" && !changed_borrow) {
                borrowed_output = outside;
                borrowed_archive = absent;
                changed_borrow = true;
            }
        },
        extraction);
    REQUIRE_TRUE(changed_borrow);
    REQUIRE_EQ(snapshot.output_bytes, 0U);
    REQUIRE_EQ(snapshot.entries, 4U);
    check_output(snapshot_out, u::kTiny, true, false);
    check_outside();

    const auto find_stage_image = [](const std::filesystem::path& output) {
        for (const auto& child : std::filesystem::directory_iterator(output)) {
            if (child.path().filename().native().starts_with(L".fztmp-")) {
                const auto image = child.path() / "image-1";
                if (std::filesystem::is_directory(image))
                    return image;
            }
        }
        return std::filesystem::path{};
    };
    // Empty-only leaf alias + writable sharing attempt while that actual
    // CREATE_NEW zero-length private payload is held, then cancellation.
    const auto cancelled_out = root / "cancelled-empty";
    make_sentinel(cancelled_out);
    struct Cancelled {};
    bool empty_seen = false, cancelled = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            root / "metadata.wim", cancelled_out, true,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note != "Validating")
                    return;
                const auto image = find_stage_image(cancelled_out);
                if (image.empty())
                    return;
                for (const auto& parent : {image, image / folder}) {
                    if (!std::filesystem::is_directory(parent))
                        continue;
                    for (const auto& child : std::filesystem::directory_iterator(parent)) {
                        if (!child.path().filename().native().starts_with(L".fztmp-"))
                            continue;
                        const auto payload = child.path() / "payload.tmp";
                        REQUIRE_TRUE(std::filesystem::is_regular_file(payload));
                        REQUIRE_EQ(std::filesystem::file_size(payload), 0U);
                        empty_seen = true;
                        const auto native = flitzzip::windows_api_path(payload);
                        const auto linked = CreateHardLinkW(
                            native.c_str(), flitzzip::windows_api_path(outside_sentinel).c_str(), nullptr);
                        const auto link_error = GetLastError();
                        REQUIRE_TRUE(linked == 0 &&
                                     (link_error == ERROR_ALREADY_EXISTS || link_error == ERROR_FILE_EXISTS));
                        const auto writer = CreateFileW(native.c_str(), GENERIC_WRITE,
                                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
                        const auto writer_error = writer == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
                        if (writer != INVALID_HANDLE_VALUE)
                            REQUIRE_TRUE(CloseHandle(writer) != 0);
                        REQUIRE_TRUE(writer == INVALID_HANDLE_VALUE && writer_error == ERROR_SHARING_VIOLATION);
                        throw Cancelled{};
                    }
                }
            },
            extraction);
    } catch (const Cancelled&) {
        cancelled = true;
    }
    REQUIRE_TRUE(empty_seen && cancelled);
    preserved(cancelled_out);
    check_outside();

    // Existing stage tree identity authority must reject a same-owner
    // callback converting the just-created private image into a junction.
    const auto swapped_out = root / "swapped-empty";
    make_sentinel(swapped_out);
    bool swapped = false, swap_refused = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            root / "metadata.wim", swapped_out, true,
            [&](const flitzzip::ProgressSnapshot& progress) {
                if (progress.note != "Validating" || swapped)
                    return;
                const auto image = find_stage_image(swapped_out);
                if (!image.empty() && std::filesystem::is_empty(image)) {
                    REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(
                        image, outside, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
                    swapped = true;
                }
            },
            extraction);
    } catch (const flitzzip::SecurityError&) {
        swap_refused = true;
    }
    REQUIRE_TRUE(swapped && swap_refused);
    preserved(swapped_out);
    check_outside();
    REQUIRE_EQ(read_small_classic_file(root / "metadata.wim", metadata.size()), expected_bytes(metadata));
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, extraction); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, extraction); },
                            "classic WIM candidate is not built");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(absent, absent_output, false, {}, extraction); },
        "classic WIM candidate is not built");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(absent, absent_output, false, {}, verify_only); },
        "classic WIM candidate is not built");
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));
#endif
    require_unchanged_legacy_module(initial_module);
}

TEST_CASE(wim_classic_candidate_valid_compressed_metadata_checked_publish) {
    constexpr auto ascii_verify = flitzzip::WimReadBackend::OriginalClassicStreamedCandidate;
    constexpr auto unicode_verify = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeCandidate;
    constexpr auto ascii_extract = flitzzip::WimReadBackend::OriginalClassicStreamedExtractionCandidate;
    constexpr auto unicode_extract = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-compressed-metadata-test");
    const auto root = reservation.directory;
    const auto absent = root / "absent.wim";
    const auto absent_output = root / "absent-output";
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace f = flitz::research::wim_valid_compressed_metadata_fixture;
    namespace u = flitz::research::wim_streamed_unicode_fixture;
    constexpr auto ascii_owned = flitzzip::WimReadBackend::OriginalClassicCandidate;
    constexpr auto unicode_owned = flitzzip::WimReadBackend::OriginalClassicUnicodeCandidate;
    const auto expected_bytes = [](wim::View body) {
        return body.empty() ? std::string{} : std::string(reinterpret_cast<const char*>(body.data()), body.size());
    };
    for (const auto backend : {ascii_extract, unicode_extract}) {
        require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, backend); },
                                "classic streamed WIM extraction candidate supports extraction only");
        require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, backend); },
                                "classic streamed WIM extraction candidate supports extraction only");
    }
    for (const auto backend : {ascii_verify, unicode_verify})
        require_archive_refusal(
            [&] { (void)flitzzip::extract_wim_with_backend(absent, absent_output, false, {}, backend); },
            "classic streamed WIM candidate supports inspection and verification only");
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));
    std::size_t positives = 0U, refused = 0U;
    const auto check_paths = [&](const f::ExactPair& expected, const flitzzip::ArchiveInventory& inventory) {
        const auto ascii_names = expected.role == f::Good::ascii_absent || expected.role == f::Good::ascii_nonempty;
        const auto first_size = expected.data_refs == 0U ? 0U : u::kTiny.size();
        const auto third_size = expected.absent == 0U ? u::kTiny.size() : 0U;
        REQUIRE_EQ(inventory.members.size(), 4U);
        REQUIRE_EQ(inventory.declared_output_bytes, expected.logical);
        REQUIRE_EQ(inventory.checked_member_payloads, 3U);
        const auto member = [&](std::string_view path, bool directory, std::uint64_t size) {
            const auto found =
                std::ranges::find_if(inventory.members, [path](const auto& entry) { return entry.path == path; });
            REQUIRE_TRUE(found != inventory.members.end());
            REQUIRE_EQ(found->directory, directory);
            REQUIRE_EQ(found->size, size);
        };
        member(ascii_names ? std::string_view("CAFE") : u::kDir, true, 0U);
        member(ascii_names ? std::string_view("CAFE/12345.txt") : u::kNested, false, first_size);
        member(ascii_names ? std::string_view("empty-a.txt") : u::kEmpty, false, third_size);
        member(u::kRepeat, false, first_size);
    };
    const auto check_output = [&](const f::ExactPair& expected, const std::filesystem::path& output) {
        const auto ascii_names = expected.role == f::Good::ascii_absent || expected.role == f::Good::ascii_nonempty;
        const std::filesystem::path folder(ascii_names ? L"CAFE" : L"caf\u00e9");
        const auto nested = folder / (ascii_names ? L"12345.txt" : L"\u65e5\u672c-\U0001f680.txt");
        const std::filesystem::path third_name(ascii_names ? L"empty-a.txt" : L"empty-\u00e9.txt");
        const std::filesystem::path repeat_name(L"empty-b.txt");
        const auto first_body = expected.data_refs == 0U ? std::string{} : expected_bytes(u::kTiny);
        const auto third_body = expected.absent == 0U ? expected_bytes(u::kTiny) : std::string{};
        REQUIRE_TRUE(std::filesystem::is_directory(output / folder));
        REQUIRE_EQ(read_small_classic_file(output / nested, first_body.size()), first_body);
        REQUIRE_EQ(read_small_classic_file(output / repeat_name, first_body.size()), first_body);
        REQUIRE_EQ(read_small_classic_file(output / third_name, third_body.size()), third_body);
        const auto first = flitzzip::pin_source_file(output / nested);
        const auto second = flitzzip::pin_source_file(output / repeat_name);
        const auto third = flitzzip::pin_source_file(output / third_name);
        REQUIRE_TRUE(!first.refers_to_same_file(output / repeat_name));
        REQUIRE_TRUE(!first.refers_to_same_file(output / third_name));
        REQUIRE_TRUE(!second.refers_to_same_file(output / third_name));
        if (first_body.empty()) {
            first.require_held_empty_eof();
            second.require_held_empty_eof();
        }
        if (third_body.empty())
            third.require_held_empty_eof();
        for (const auto& path : {folder, nested, third_name, repeat_name})
            REQUIRE_EQ(classic_modified_ticks(output / path), f::kTime);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   3);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(output / folder), std::filesystem::directory_iterator{}),
            1);
    };
    const auto check_stats = [](const flitzzip::OperationStats& stats, std::size_t input, std::uint64_t logical) {
        REQUIRE_EQ(stats.input_bytes, input);
        REQUIRE_EQ(stats.output_bytes, logical);
        REQUIRE_EQ(stats.entries, 4U);
        REQUIRE_TRUE(!stats.gpu_used);
    };
    const auto positive = [&](const f::ExactPair& expected, wim::View bytes) {
        const auto label = std::to_string(positives);
        const auto archive = root / ("positive-" + label + ".wim");
        const auto output = root / ("positive-" + label + "-streamed");
        const auto comparison = root / ("positive-" + label + "-owned");
        const auto ascii_profile = expected.role == f::Good::ascii_nonempty;
        const auto inspect = ascii_profile ? ascii_verify : unicode_verify;
        const auto extract = ascii_profile ? ascii_extract : unicode_extract;
        const auto owned = ascii_profile ? ascii_owned : unicode_owned;
        write_owned_classic_fixture(archive, bytes);
        const auto inventory = flitzzip::inspect_wim_with_backend(archive, {}, inspect);
        const auto reference = flitzzip::inspect_wim_with_backend(archive, {}, owned);
        REQUIRE_EQ(inventory.archive_bytes, bytes.size());
        REQUIRE_EQ(reference.archive_bytes, bytes.size());
        check_paths(expected, inventory);
        check_paths(expected, reference);
        check_stats(flitzzip::verify_wim_with_backend(archive, {}, inspect), bytes.size(), expected.logical);
        check_stats(flitzzip::extract_wim_with_backend(archive, output, false, {}, extract), bytes.size(),
                    expected.logical);
        check_stats(flitzzip::extract_wim_with_backend(archive, comparison, false, {}, owned), bytes.size(),
                    expected.logical);
        check_output(expected, output);
        check_output(expected, comparison);
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()), expected_bytes(bytes));
        ++positives;
    };
    const Bytes old_bytes{0x6fU, 0x6cU, 0x64U};
    const auto refusal = [&](wim::View bytes, bool use_ascii, std::string_view message) {
        const auto label = std::to_string(refused);
        const auto archive = root / ("refused-" + label + ".wim");
        const auto output = root / ("refused-" + label + "-out");
        const auto sentinel = output / "empty-b.txt";
        write_owned_classic_fixture(archive, bytes);
        flitzzip::create_verified_directories(output);
        write_owned_classic_fixture(sentinel, old_bytes);
        const auto held = flitzzip::pin_source_file(sentinel);
        const auto error =
            std::string("classic streamed WIM candidate profile or content refused: ") + std::string(message);
        require_archive_refusal(
            [&] { (void)flitzzip::verify_wim_with_backend(archive, {}, use_ascii ? ascii_verify : unicode_verify); },
            error);
        require_archive_refusal(
            [&] {
                (void)flitzzip::extract_wim_with_backend(archive, output, true, {},
                                                         use_ascii ? ascii_extract : unicode_extract);
            },
            error);
        REQUIRE_TRUE(held.refers_to_same_file(sentinel));
        REQUIRE_EQ(read_small_classic_file(sentinel, old_bytes.size()), "old");
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
        REQUIRE_EQ(read_small_classic_file(archive, bytes.size()), expected_bytes(bytes));
        ++refused;
    };
    for (const auto& expected : f::kGood) {
        const auto raw = f::make_raw(expected.role);
        const auto metadata = f::metadata(raw);
        REQUIRE_EQ(raw.size(), expected.raw_bytes);
        REQUIRE_EQ(wim::legacy_sha1(raw), f::fixture_hash(expected.raw_sha1));
        REQUIRE_EQ(metadata.size(), f::kMetadataBytes);
        const auto encoded = f::encode_exact_metadata(metadata, expected.encoded);
        const auto packed = f::packed(raw, encoded, expected.logical);
        REQUIRE_EQ(packed.size(), expected.packed_bytes);
        REQUIRE_EQ(wim::legacy_sha1(packed), f::fixture_hash(expected.packed_sha1));
        positive(expected, raw);
        positive(expected, packed);
        const auto use_ascii = expected.role == f::Good::ascii_nonempty;
        auto malformed = encoded;
        REQUIRE_TRUE(expected.encoded.padding != 0U);
        malformed.at(malformed.size() - 2U) ^= wim::Byte{1U};
        refusal(f::packed(raw, malformed, expected.logical), use_ascii, "classic stream decoder refusal");
        malformed = encoded;
        malformed.insert(malformed.end(), {0U, 0U});
        refusal(f::packed(raw, malformed, expected.logical), use_ascii, "classic stream decoder refusal");
        malformed = encoded;
        malformed.resize(malformed.size() - 2U);
        refusal(f::packed(raw, malformed, expected.logical), use_ascii, "classic stream decoder refusal");
        refusal(f::packed(raw, encoded, expected.logical, true), use_ascii, "classic stream resource digest mismatch");
        if (expected.role == f::Good::mixed) {
            refusal(f::packed(raw, encoded, expected.logical, false, true), false,
                    "classic stream resource digest mismatch");
            refusal(packed, true, "raw ASCII name profile held");
        } else if (expected.role == f::Good::ascii_absent) {
            refusal(packed, true, "raw data hash missing");
        }
    }
    constexpr std::array bad_roles{f::Bad::alias, f::Bad::nul, f::Bad::unpaired, f::Bad::reserved};
    constexpr std::array<std::string_view, 4U> expected_errors{"raw sibling alias", "raw Unicode name NUL",
                                                               "raw Unicode name surrogate", "raw unsafe Unicode name"};
    for (std::size_t i = 0U; i < bad_roles.size(); ++i) {
        const auto raw = f::make_bad_raw(bad_roles[i]);
        const auto encoded = f::encode_exact_metadata(f::metadata(raw), f::kBad[i]);
        refusal(f::packed(raw, encoded, 32U), false, expected_errors[i]);
    }
    const auto bad_refs = u::make(u::kTiny, wim::Codec::none, u::kTiny, u::Variant::bad_refs);
    const auto compressed = f::encode_exact_metadata(f::metadata(bad_refs), f::kGood.front().encoded);
    refusal(f::packed(bad_refs, compressed, 32U), false, "raw lookup reference closure");
    REQUIRE_EQ(positives, 8U);
    REQUIRE_EQ(refused, 24U);
    std::cout << "FLITZ_WIM_VALID_COMPRESSED_METADATA_NATIVE pairs=4 positives=8 inspect=8 verify=8 checked_extract=8 "
                 "owned_compare=8 refused_archives=24 verify_refusals=24 extraction_refusals=24 sentinels=24\n";
#else
    for (const auto backend : {ascii_verify, unicode_verify}) {
        require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, {}, backend); },
                                "classic WIM candidate is not built");
        require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, {}, backend); },
                                "classic WIM candidate is not built");
    }
    for (const auto backend : {ascii_extract, unicode_extract})
        require_archive_refusal(
            [&] { (void)flitzzip::extract_wim_with_backend(absent, absent_output, false, {}, backend); },
            "classic WIM candidate is not built");
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));
#endif
    require_unchanged_legacy_module(initial_module);
}

// Separate aggregate verify-only route. The two private lookup ordinals
// deliberately share a relative filename without imposing an XML mapping.
TEST_CASE(wim_classic_streamed_multi_image_verification_candidate) {
    constexpr auto multi = flitzzip::WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-multi-verify-test");
    const auto root = reservation.directory;
    const auto missing = root / "missing.wim";
    const auto output = root / "absent-output";
    std::size_t forbidden_callbacks = 0U;
    const auto checkpoint = [&] { ++forbidden_callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++forbidden_callbacks; };
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace f = flitz::research::wim_multi_image_fixture;
    namespace rw = flitz::research::wim::raw_writer_detail;
    constexpr auto old_single = flitzzip::WimReadBackend::OriginalClassicStreamedCandidate;
    constexpr std::string_view verify_only = "classic streamed multi-image WIM candidate supports verification only";
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, multi); }, verify_only);
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(missing, output, false, progress, multi); },
                            verify_only);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    REQUIRE_TRUE(!std::filesystem::exists(output));

    const auto single = f::originals();
    const auto one = root / "prior-one.wim";
    const auto two = root / "prior-two.wim";
    write_owned_classic_fixture(one, single.first);
    write_owned_classic_fixture(two, single.second);
    const auto old_one = flitzzip::verify_wim_with_backend(one, {}, old_single);
    const auto old_two = flitzzip::verify_wim_with_backend(two, {}, old_single);
    REQUIRE_EQ(old_one.output_bytes, 37U);
    REQUIRE_EQ(old_one.entries, 3U);
    REQUIRE_EQ(old_two.output_bytes, 23U);
    REQUIRE_EQ(old_two.entries, 2U);

    const auto write_excluded = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        const auto error = GetLastError();
        if (writer != INVALID_HANDLE_VALUE) {
            REQUIRE_TRUE(CloseHandle(writer));
        }
        REQUIRE_EQ(writer, INVALID_HANDLE_VALUE);
        REQUIRE_EQ(error, ERROR_SHARING_VIOLATION);
    };
    const auto write_released = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(writer != INVALID_HANDLE_VALUE);
        REQUIRE_TRUE(CloseHandle(writer));
    };
    const auto raw = f::fixture(single, wim::Codec::none);
    const auto lzx = f::fixture(single, wim::Codec::lzx);
    const auto xpress = f::fixture(single, wim::Codec::xpress);
    const std::array paths{root / "raw.wim", root / "lzx-stored.wim", root / "xpress-stored.wim"};
    const std::array bodies{wim::View(raw), wim::View(lzx), wim::View(xpress)};
    std::size_t positives = 0U, completion_callbacks = 0U, held_controls = 0U, retired_controls = 0U;
    for (std::size_t i = 0U; i < paths.size(); ++i) {
        const auto& archive = paths[i];
        write_owned_classic_fixture(archive, bodies[i]);
        const auto before = read_small_classic_file(archive, f::kWire);
        REQUIRE_EQ(before, std::string(reinterpret_cast<const char*>(bodies[i].data()), bodies[i].size()));
        std::size_t validation = 0U, complete = 0U;
        const auto verified = flitzzip::verify_wim_with_backend(
            archive,
            [&](const flitzzip::ProgressSnapshot& snapshot) {
                REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                if (snapshot.note == "Validating") {
                    REQUIRE_EQ(complete, 0U);
                    if (++validation == 1U) {
                        write_excluded(archive);
                        ++held_controls;
                    }
                    REQUIRE_EQ(snapshot.processed_bytes, 0U);
                    REQUIRE_EQ(snapshot.completed_entries, 0U);
                } else {
                    REQUIRE_TRUE(snapshot.note.empty());
                    REQUIRE_TRUE(validation > 0U);
                    REQUIRE_EQ(++complete, 1U);
                    REQUIRE_EQ(snapshot.total_bytes, 60U);
                    REQUIRE_EQ(snapshot.processed_bytes, 60U);
                    REQUIRE_EQ(snapshot.total_entries, 5U);
                    REQUIRE_EQ(snapshot.completed_entries, 5U);
                    REQUIRE_TRUE(snapshot.current_entry.empty());
                    write_excluded(archive);
                    ++held_controls;
                }
            },
            multi);
        REQUIRE_EQ(verified.input_bytes, f::kWire);
        REQUIRE_EQ(verified.output_bytes, 60U);
        REQUIRE_EQ(verified.entries, 5U);
        REQUIRE_TRUE(!verified.gpu_used);
        REQUIRE_EQ(complete, 1U);
        completion_callbacks += complete;
        write_released(archive);
        ++retired_controls;
        REQUIRE_EQ(read_small_classic_file(archive, f::kWire), before);
        require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(archive, checkpoint, multi); },
                                verify_only);
        require_archive_refusal(
            [&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, progress, multi); }, verify_only);
        require_archive_refusal(
            [&] { (void)flitzzip::verify_wim_with_backend(archive, {}, old_single); },
            "classic streamed WIM candidate profile or content refused: classic streamed inventory profile");
        ++positives;
    }

    std::size_t data_refusals = 0U;
    const auto refuse = [&](const std::filesystem::path& path, std::string_view reason) {
        std::size_t completed = 0U;
        const std::string expected =
            "classic streamed multi-image WIM candidate profile or content refused: " + std::string(reason);
        require_archive_refusal(
            [&] {
                (void)flitzzip::verify_wim_with_backend(
                    path,
                    [&](const flitzzip::ProgressSnapshot& snapshot) {
                        REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                        if (snapshot.note.empty())
                            ++completed;
                    },
                    multi);
            },
            expected);
        REQUIRE_EQ(completed, 0U);
        write_released(path);
        ++retired_controls;
        ++data_refusals;
    };
    refuse(one, "classic multi-image inventory profile");
    refuse(two, "classic multi-image inventory profile");
    const auto mutate = [&](std::string_view name, const auto& change, std::string_view reason) {
        auto body = raw;
        change(body);
        const auto path = root / std::string(name);
        write_owned_classic_fixture(path, body);
        refuse(path, reason);
        REQUIRE_EQ(read_small_classic_file(path, f::kWire),
                   std::string(reinterpret_cast<const char*>(body.data()), body.size()));
    };
    mutate(
        "refs-low.wim", [](Bytes& bytes) { rw::put(bytes, f::kLookup + 100U + 26U, 4U, 2U); },
        "raw data reference count");
    mutate(
        "refs-high.wim", [](Bytes& bytes) { rw::put(bytes, f::kLookup + 100U + 26U, 4U, 4U); },
        "classic multi-image reference closure");
    mutate(
        "refs-extreme.wim", [](Bytes& bytes) { rw::put(bytes, f::kLookup + 100U + 26U, 4U, UINT32_MAX); },
        "classic multi-image reference budget");
    mutate(
        "second-metadata-digest.wim", [](Bytes& bytes) { bytes[f::kMetadata2 + 120U + 24U] = 1U; },
        "classic stream resource digest mismatch");
    mutate(
        "second-metadata-reserved.wim",
        [](Bytes& bytes) {
            bytes[f::kMetadata2 + 120U + 24U] = 1U;
            f::repair_second_metadata_hash(bytes);
        },
        "raw reserved dentry held");
    mutate(
        "shared-data-digest.wim", [](Bytes& bytes) { bytes[208U] ^= 1U; }, "classic stream resource digest mismatch");
    mutate(
        "resource-geometry.wim", [](Bytes& bytes) { rw::put(bytes, f::kLookup + 100U + 16U, 8U, UINT64_MAX); },
        "logical resource limit");

    struct Cancelled {};
    std::size_t cancelled = 0U;
    for (const bool at_completion : {false, true}) {
        std::size_t phases = 0U, finished = 0U;
        bool observed = false;
        try {
            (void)flitzzip::verify_wim_with_backend(
                paths.front(),
                [&](const flitzzip::ProgressSnapshot& snapshot) {
                    if (snapshot.note == "Validating") {
                        ++phases;
                        if (!at_completion && phases == 5U) {
                            write_excluded(paths.front());
                            ++held_controls;
                            throw Cancelled{};
                        }
                    } else {
                        REQUIRE_TRUE(snapshot.note.empty());
                        ++finished;
                        if (at_completion) {
                            write_excluded(paths.front());
                            ++held_controls;
                            throw Cancelled{};
                        }
                    }
                },
                multi);
        } catch (const Cancelled&) {
            observed = true;
        }
        REQUIRE_TRUE(observed);
        if (at_completion)
            REQUIRE_EQ(finished, 1U);
        else {
            REQUIRE_EQ(phases, 5U);
            REQUIRE_EQ(finished, 0U);
        }
        write_released(paths.front());
        ++retired_controls;
        ++cancelled;
        REQUIRE_EQ(read_small_classic_file(paths.front(), f::kWire),
                   std::string(reinterpret_cast<const char*>(raw.data()), raw.size()));
    }
    const auto repeated = flitzzip::verify_wim_with_backend(paths.front(), {}, multi);
    REQUIRE_EQ(repeated.entries, 5U);
    REQUIRE_EQ(repeated.output_bytes, 60U);
    write_released(paths.front());
    ++retired_controls;
    REQUIRE_EQ(positives, 3U);
    REQUIRE_EQ(completion_callbacks, 3U);
    REQUIRE_EQ(data_refusals, 9U);
    REQUIRE_EQ(cancelled, 2U);
    REQUIRE_EQ(held_controls, 8U);
    REQUIRE_EQ(retired_controls, 15U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    std::cout << "FLITZ_WIM_MULTI_IMAGE_NATIVE positive=3 raw=1 stored_packed=2 entries=5 expanded=60 "
                 "prior_single=2 old_multi_refused=3 data_refused=9 no_complete=9 verify_only=8 "
                 "cancelled=2 completion=3 held=8 retired=15 repeat=1 no_output=YES\n";
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, multi); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(missing, progress, multi); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(missing, output, false, progress, multi); },
                            "classic WIM candidate is not built");
    REQUIRE_EQ(forbidden_callbacks, 0U);
#endif
    REQUIRE_TRUE(!std::filesystem::exists(output));
    require_unchanged_legacy_module(initial_module);
}
// Separate ordinary-attribute verification only. The literal base body and
// every mutation digest were frozen independently of the candidate parser.
TEST_CASE(wim_classic_streamed_ordinary_attributes_verification_candidate) {
    constexpr auto attrs = flitzzip::WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-attrs-verify-test");
    const auto root = reservation.directory;
    const auto missing = root / "missing.wim";
    const auto output = root / "absent-output";
    std::size_t forbidden_callbacks = 0U;
    const auto checkpoint = [&] { ++forbidden_callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++forbidden_callbacks; };
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace u = flitz::research::wim_streamed_unicode_fixture;
    namespace rw = flitz::research::wim::raw_writer_detail;
    constexpr auto old_unicode = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeCandidate;
    constexpr std::string_view verify_only =
        "classic streamed ordinary-attribute WIM candidate supports verification only";
    constexpr std::string_view content_refusal = "classic streamed WIM candidate profile or content refused: ";
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, attrs); }, verify_only);
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(missing, output, false, progress, attrs); },
                            verify_only);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    REQUIRE_TRUE(!std::filesystem::exists(output));
    namespace attrs_fixture = flitz::research::wim_streamed_ordinary_attributes_fixture;
    constexpr auto wire = attrs_fixture::kWire, metadata_at = attrs_fixture::kMetadataAt,
                   metadata_size = attrs_fixture::kMetadataSize, digest_at = attrs_fixture::kDigestAt;
    constexpr auto base_hex = attrs_fixture::kBaseHex;
    const auto check_hex = [](wim::View actual, std::string_view expected) {
        REQUIRE_EQ(expected.size(), actual.size() * 2U);
        const auto nibble = [](char ch) -> unsigned {
            REQUIRE_TRUE((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'));
            return ch <= '9' ? static_cast<unsigned>(ch - '0') : static_cast<unsigned>(ch - 'a') + 10U;
        };
        for (std::size_t i = 0U; i < actual.size(); ++i) {
            REQUIRE_EQ(static_cast<unsigned>(actual[i]),
                       16U * nibble(expected[2U * i]) + nibble(expected[2U * i + 1U]));
        }
    };
    const auto base = u::make(u::kTiny, wim::Codec::none, u::kTiny, u::Variant::mixed);
    REQUIRE_EQ(base.size(), wire);
    check_hex(base, base_hex);

    constexpr const auto& cases = attrs_fixture::kCases;
    const auto write_excluded = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        const auto error = GetLastError();
        if (writer != INVALID_HANDLE_VALUE) {
            REQUIRE_TRUE(CloseHandle(writer));
        }
        REQUIRE_EQ(writer, INVALID_HANDLE_VALUE);
        REQUIRE_EQ(error, ERROR_SHARING_VIOLATION);
    };
    const auto write_released = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(writer != INVALID_HANDLE_VALUE);
        REQUIRE_TRUE(CloseHandle(writer));
    };
    const auto check_stats = [](const flitzzip::OperationStats& verified) {
        REQUIRE_EQ(verified.input_bytes, 1758U);
        REQUIRE_EQ(verified.output_bytes, 32U);
        REQUIRE_EQ(verified.entries, 4U);
        REQUIRE_TRUE(!verified.gpu_used);
    };
    std::size_t positives = 0U, completion_callbacks = 0U, data_refusals = 0U;
    std::size_t old_positive = 0U, old_refusals = 0U, held_controls = 0U, retired_controls = 0U;
    for (const auto& row : cases) {
        Bytes body = base;
        REQUIRE_TRUE(row.edits_count <= row.edits.size());
        for (std::size_t i = 0U; i < row.edits_count; ++i) {
            const auto& edit = row.edits[i];
            rw::put(body, edit.offset, edit.width, edit.value);
        }
        if (row.repair_metadata) {
            const auto digest = wim::legacy_sha1(wim::View(body).subspan(metadata_at, metadata_size));
            std::copy(digest.begin(), digest.end(), body.begin() + static_cast<std::ptrdiff_t>(digest_at));
        }
        // Independent expected bytes and digest for every selected variant
        // are checked before any native source file is written.
        REQUIRE_EQ(body.size(), wire);
        const auto strong = flitzzip::checked_sha256_bytes(std::as_bytes(wim::View(body)));
        std::array<wim::Byte, 32U> strong_bytes{};
        for (std::size_t i = 0U; i < strong.size(); ++i) {
            strong_bytes[i] = std::to_integer<wim::Byte>(strong[i]);
        }
        check_hex(strong_bytes, row.strong_hex);
        check_hex(wim::legacy_sha1(body), row.legacy_hex);
        const auto archive = root / (std::string(row.name) + ".wim");
        write_owned_classic_fixture(archive, body);
        const auto before = read_small_classic_file(archive, wire);
        REQUIRE_EQ(before, std::string(reinterpret_cast<const char*>(body.data()), body.size()));
        std::size_t validation = 0U, complete = 0U;
        const auto on_progress = [&](const flitzzip::ProgressSnapshot& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
            if (snapshot.note == "Validating") {
                REQUIRE_EQ(complete, 0U);
                if (++validation == 1U && row.reason == "PASS") {
                    write_excluded(archive);
                    ++held_controls;
                }
                REQUIRE_EQ(snapshot.processed_bytes, 0U);
                REQUIRE_EQ(snapshot.completed_entries, 0U);
            } else {
                REQUIRE_TRUE(snapshot.note.empty());
                REQUIRE_TRUE(validation > 0U);
                REQUIRE_EQ(++complete, 1U);
                REQUIRE_EQ(snapshot.total_bytes, 32U);
                REQUIRE_EQ(snapshot.processed_bytes, 32U);
                REQUIRE_EQ(snapshot.total_entries, 4U);
                REQUIRE_EQ(snapshot.completed_entries, 4U);
                REQUIRE_TRUE(snapshot.current_entry.empty());
                write_excluded(archive);
                ++held_controls;
            }
        };
        if (row.reason == "PASS") {
            check_stats(flitzzip::verify_wim_with_backend(archive, on_progress, attrs));
            REQUIRE_EQ(complete, 1U);
            completion_callbacks += complete;
            ++positives;
            require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(archive, checkpoint, attrs); },
                                    verify_only);
            require_archive_refusal(
                [&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, progress, attrs); },
                verify_only);
            if (row.old_reason == "PASS") {
                check_stats(flitzzip::verify_wim_with_backend(archive, {}, old_unicode));
                ++old_positive;
            } else {
                const auto expected = std::string(content_refusal) + std::string(row.old_reason);
                require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(archive, {}, old_unicode); },
                                        expected);
                ++old_refusals;
            }
        } else {
            const auto expected = std::string(content_refusal) + std::string(row.reason);
            require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(archive, on_progress, attrs); },
                                    expected);
            REQUIRE_EQ(complete, 0U);
            ++data_refusals;
        }
        write_released(archive);
        ++retired_controls;
        REQUIRE_EQ(read_small_classic_file(archive, wire), before);
        REQUIRE_TRUE(!std::filesystem::exists(output));
    }

    struct Cancelled {};
    const auto baseline = root / "baseline.wim";
    std::size_t cancelled = 0U;
    for (const bool at_completion : {false, true}) {
        std::size_t phases = 0U, finished = 0U;
        bool observed = false;
        try {
            (void)flitzzip::verify_wim_with_backend(
                baseline,
                [&](const flitzzip::ProgressSnapshot& snapshot) {
                    if (snapshot.note == "Validating") {
                        ++phases;
                        if (!at_completion && phases == 1U) {
                            write_excluded(baseline);
                            ++held_controls;
                            throw Cancelled{};
                        }
                    } else {
                        REQUIRE_TRUE(snapshot.note.empty());
                        ++finished;
                        if (at_completion) {
                            write_excluded(baseline);
                            ++held_controls;
                            throw Cancelled{};
                        }
                    }
                },
                attrs);
        } catch (const Cancelled&) {
            observed = true;
        }
        REQUIRE_TRUE(observed);
        if (at_completion) {
            REQUIRE_EQ(finished, 1U);
        } else {
            REQUIRE_EQ(phases, 1U);
            REQUIRE_EQ(finished, 0U);
        }
        write_released(baseline);
        ++retired_controls;
        ++cancelled;
        REQUIRE_EQ(read_small_classic_file(baseline, wire),
                   std::string(reinterpret_cast<const char*>(base.data()), base.size()));
    }
    check_stats(flitzzip::verify_wim_with_backend(baseline, {}, attrs));
    write_released(baseline);
    ++retired_controls;
    REQUIRE_EQ(positives, 4U);
    REQUIRE_EQ(completion_callbacks, 4U);
    REQUIRE_EQ(data_refusals, 27U);
    REQUIRE_EQ(old_positive, 1U);
    REQUIRE_EQ(old_refusals, 3U);
    REQUIRE_EQ(cancelled, 2U);
    REQUIRE_EQ(held_controls, 10U);
    REQUIRE_EQ(retired_controls, 34U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    REQUIRE_EQ(read_small_classic_file(baseline, wire),
               std::string(reinterpret_cast<const char*>(base.data()), base.size()));
    std::cout << "FLITZ_WIM_ORDINARY_ATTRIBUTES_NATIVE positive=4 entries=4 expanded=32 prior_unicode=1 "
                 "prior_unicode_refused=3 data_refused=27 no_complete=27 verify_only=10 cancelled=2 "
                 "completion=4 held=10 retired=34 repeat=1 no_output=YES\n";
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, attrs); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(missing, progress, attrs); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::extract_wim_with_backend(missing, output, false, progress, attrs); },
                            "classic WIM candidate is not built");
    REQUIRE_EQ(forbidden_callbacks, 0U);
#endif
    REQUIRE_TRUE(!std::filesystem::exists(output));
    require_unchanged_legacy_module(initial_module);
}

// Distinct explicit payload-only profile. The same independently pinned raw
// archive variants as the verify-only route are used; archived ordinary
// attributes are never interpreted as destination filesystem instructions.
TEST_CASE(wim_classic_streamed_ordinary_attributes_payload_candidate) {
    constexpr auto payload = flitzzip::WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-attrs-payload-test");
    const auto root = reservation.directory;
    const auto missing = root / "missing.wim";
    const auto absent_output = root / "absent-output";
    std::size_t forbidden_callbacks = 0U;
    const auto checkpoint = [&] { ++forbidden_callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++forbidden_callbacks; };
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace u = flitz::research::wim_streamed_unicode_fixture;
    namespace f = flitz::research::wim_streamed_ordinary_attributes_fixture;
    namespace rw = flitz::research::wim::raw_writer_detail;
    constexpr auto prior_verify =
        flitzzip::WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate;
    constexpr auto prior_read = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeCandidate;
    constexpr auto prior_extract = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate;
    constexpr std::string_view content_refusal = "classic streamed WIM candidate profile or content refused: ";
    constexpr std::string_view verify_only =
        "classic streamed ordinary-attribute WIM candidate supports verification only";
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, prior_verify); },
                            verify_only);
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(missing, absent_output, false, progress, prior_verify); },
        verify_only);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));
    const std::filesystem::path folder(L"caf\u00e9");
    const auto nested = folder / L"\u65e5\u672c-\U0001f680.txt";
    const std::filesystem::path empty_name(L"empty-\u00e9.txt");
    const std::filesystem::path repeat_name(L"empty-b.txt");
    constexpr auto fixture_time = UINT64_C(132537600000000000);
    const auto plain = std::string(reinterpret_cast<const char*>(u::kTiny.data()), u::kTiny.size());
    const auto bytes_string = [](wim::View body) {
        return std::string(reinterpret_cast<const char*>(body.data()), body.size());
    };
    const auto check_hex = [](wim::View actual, std::string_view expected) {
        REQUIRE_EQ(expected.size(), actual.size() * 2U);
        constexpr std::string_view hex = "0123456789abcdef";
        for (std::size_t i = 0U; i < actual.size(); ++i) {
            REQUIRE_EQ(hex[static_cast<std::size_t>(actual[i] >> 4U)], expected[2U * i]);
            REQUIRE_EQ(hex[static_cast<std::size_t>(actual[i] & 15U)], expected[2U * i + 1U]);
        }
    };
    const auto base = u::make(u::kTiny, wim::Codec::none, u::kTiny, u::Variant::mixed);
    REQUIRE_EQ(base.size(), f::kWire);
    check_hex(base, f::kBaseHex);
    const auto make_variant = [&](const f::Variant& row) {
        auto body = base;
        REQUIRE_TRUE(row.edits_count <= row.edits.size());
        for (std::size_t i = 0U; i < row.edits_count; ++i) {
            const auto& edit = row.edits[i];
            rw::put(body, edit.offset, edit.width, edit.value);
        }
        if (row.repair_metadata) {
            const auto digest = wim::legacy_sha1(wim::View(body).subspan(f::kMetadataAt, f::kMetadataSize));
            std::copy(digest.begin(), digest.end(), body.begin() + static_cast<std::ptrdiff_t>(f::kDigestAt));
        }
        REQUIRE_EQ(body.size(), f::kWire);
        const auto strong = flitzzip::checked_sha256_bytes(std::as_bytes(wim::View(body)));
        std::array<wim::Byte, 32U> strong_bytes{};
        for (std::size_t i = 0U; i < strong.size(); ++i)
            strong_bytes[i] = std::to_integer<wim::Byte>(strong[i]);
        check_hex(strong_bytes, row.strong_hex);
        check_hex(wim::legacy_sha1(body), row.legacy_hex);
        return body;
    };
    const auto write_excluded = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        const auto error = GetLastError();
        if (writer != INVALID_HANDLE_VALUE)
            REQUIRE_TRUE(CloseHandle(writer));
        REQUIRE_EQ(writer, INVALID_HANDLE_VALUE);
        REQUIRE_EQ(error, ERROR_SHARING_VIOLATION);
    };
    const auto write_released = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(writer != INVALID_HANDLE_VALUE);
        REQUIRE_TRUE(CloseHandle(writer));
    };
    const auto flags_of = [](const std::filesystem::path& path) {
        const auto flags = GetFileAttributesW(flitzzip::windows_api_path(path).c_str());
        REQUIRE_TRUE(flags != INVALID_FILE_ATTRIBUTES);
        return flags;
    };
    const auto check_stats = [](const flitzzip::OperationStats& stats) {
        REQUIRE_EQ(stats.input_bytes, f::kWire);
        REQUIRE_EQ(stats.output_bytes, 32U);
        REQUIRE_EQ(stats.entries, 4U);
        REQUIRE_TRUE(!stats.gpu_used);
    };
    const auto check_inventory = [](const flitzzip::ArchiveInventory& inventory) {
        constexpr std::array<std::string_view, 4U> expected{u::kDir, u::kEmpty, u::kRepeat, u::kNested};
        REQUIRE_EQ(inventory.archive_bytes, f::kWire);
        REQUIRE_EQ(inventory.declared_output_bytes, 32U);
        REQUIRE_EQ(inventory.checked_member_payloads, 3U);
        REQUIRE_EQ(inventory.members.size(), expected.size());
        for (std::size_t i = 0U; i < expected.size(); ++i) {
            const auto& member = inventory.members[i];
            REQUIRE_EQ(member.path, expected[i]);
            REQUIRE_EQ(member.directory, i == 0U);
            REQUIRE_EQ(member.size, i < 2U ? 0U : 16U);
        }
    };
    enum class TimeRoute : unsigned { ExistingNoOverwrite, FreshNoOverwrite, PriorUnicode, Overwrite, Borrowed };
    const auto require_payload_time = [&](std::uint64_t observed, bool archived, std::string_view variant,
                                          TimeRoute route, std::size_t node, std::string_view phase) {
        if ((observed == fixture_time) != archived) {
            std::cerr << "FLITZ_WIM_ORDINARY_ATTRIBUTES_PAYLOAD_TIME_HOLD variant=" << variant
                      << " route=" << static_cast<unsigned>(route) << " node=" << node << " phase=" << phase
                      << " expected_relation=" << (archived ? "ARCHIVED" : "NOT_FORCED") << " actual_ticks=" << observed
                      << " archived_ticks=" << fixture_time << '\n';
        }
        if (archived)
            REQUIRE_EQ(observed, fixture_time);
        else
            REQUIRE_TRUE(observed != fixture_time);
    };
    const auto check_output = [&](const std::filesystem::path& output, std::string_view variant, TimeRoute route) {
        REQUIRE_TRUE(std::filesystem::is_directory(output / folder));
        REQUIRE_EQ(read_small_classic_file(output / empty_name, 0U), "");
        REQUIRE_EQ(read_small_classic_file(output / repeat_name, plain.size()), plain);
        REQUIRE_EQ(read_small_classic_file(output / nested, plain.size()), plain);
        const auto first = flitzzip::pin_source_file(output / empty_name);
        const auto second = flitzzip::pin_source_file(output / repeat_name);
        const auto third = flitzzip::pin_source_file(output / nested);
        REQUIRE_TRUE(!first.refers_to_same_file(output / repeat_name));
        REQUIRE_TRUE(!first.refers_to_same_file(output / nested));
        REQUIRE_TRUE(!second.refers_to_same_file(output / nested));
        first.require_held_empty_eof();
        // Direct no-overwrite deliberately skips an already existing
        // directory's archived date; child creation may update its date
        // naturally. Every regular file always retains exact archived time.
        std::size_t node = 0U;
        for (const auto& path : {folder, empty_name, repeat_name, nested}) {
            const bool archived = node != 0U || route != TimeRoute::ExistingNoOverwrite;
            require_payload_time(classic_modified_ticks(output / path), archived, variant, route, node, "after");
            ++node;
        }
        REQUIRE_EQ(node, 4U);
        require_payload_time(classic_modified_ticks(output), false, variant, route, node, "after");
        // Do not infer identity of OS-generated ARCHIVE/NORMAL or inherited
        // access attributes. The specific archived hidden/readonly bits must
        // not be applied to the newly emitted ordinary files.
        REQUIRE_EQ(flags_of(output / empty_name) & FILE_ATTRIBUTE_HIDDEN, 0U);
        REQUIRE_EQ(flags_of(output / repeat_name) & FILE_ATTRIBUTE_READONLY, 0U);
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   3);
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(output / folder), std::filesystem::directory_iterator{}),
            1);
    };
    const Bytes old_bytes{0x6fU, 0x6cU, 0x64U};
    const auto make_sentinel = [&](const std::filesystem::path& output) {
        flitzzip::create_verified_directories(output);
        write_owned_classic_fixture(output / empty_name, old_bytes);
    };
    const auto preserved = [&](const std::filesystem::path& output) {
        REQUIRE_EQ(read_small_classic_file(output / empty_name, old_bytes.size()), "old");
        REQUIRE_TRUE(!std::filesystem::exists(output / folder));
        REQUIRE_TRUE(!std::filesystem::exists(output / repeat_name));
        REQUIRE_EQ(std::distance(std::filesystem::directory_iterator(output), std::filesystem::directory_iterator{}),
                   1);
    };
    const auto negative_sentinel = root / "negative-sentinel";
    make_sentinel(negative_sentinel);
    std::size_t positive = 0U, inspected = 0U, verified = 0U, restored = 0U, prior_positive = 0U, prior_refused = 0U;
    std::size_t refused_archives = 0U, inspect_refused = 0U, verify_refused = 0U, extract_refused = 0U;
    std::size_t sentinel_refused = 0U, no_complete = 0U, held = 0U, retired = 0U, attrs_observed = 0U;
    std::size_t existing_skipped = 0U, fresh_restored = 0U, fresh_attrs_observed = 0U;
    for (const auto& row : f::kCases) {
        const auto body = make_variant(row);
        const auto archive = root / (std::string(row.name) + "-payload.wim");
        const auto output = root / (std::string(row.name) + "-payload");
        write_owned_classic_fixture(archive, body);
        REQUIRE_EQ(read_small_classic_file(archive, body.size()), bytes_string(body));
        if (row.reason == "PASS") {
            std::size_t inspections = 0U;
            const auto inventory = flitzzip::inspect_wim_with_backend(
                archive,
                [&] {
                    if (++inspections == 1U) {
                        write_excluded(archive);
                        ++held;
                    }
                },
                payload);
            REQUIRE_TRUE(inspections > 0U);
            check_inventory(inventory);
            ++inspected;
            std::size_t validations = 0U, completions = 0U;
            const auto stats = flitzzip::verify_wim_with_backend(
                archive,
                [&](const flitzzip::ProgressSnapshot& snapshot) {
                    REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                    if (snapshot.note == "Validating") {
                        if (++validations == 1U) {
                            write_excluded(archive);
                            ++held;
                        }
                    } else {
                        REQUIRE_TRUE(snapshot.note.empty());
                        REQUIRE_EQ(++completions, 1U);
                        REQUIRE_EQ(snapshot.processed_bytes, 32U);
                        REQUIRE_EQ(snapshot.completed_entries, 4U);
                        write_excluded(archive);
                        ++held;
                    }
                },
                payload);
            check_stats(stats);
            REQUIRE_TRUE(validations > 0U && completions == 1U);
            ++verified;
            // Deliberately pre-existing ordinary root and directory prove
            // archive hidden/system/indexing instructions are not applied.
            flitzzip::create_verified_directories(output / folder);
            constexpr DWORD observed_mask = FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_READONLY |
                                            FILE_ATTRIBUTE_NOT_CONTENT_INDEXED;
            const auto root_flags = flags_of(output) & observed_mask;
            const auto dir_flags = flags_of(output / folder) & observed_mask;
            REQUIRE_EQ(root_flags & FILE_ATTRIBUTE_HIDDEN, 0U);
            REQUIRE_EQ(dir_flags & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM), 0U);
            require_payload_time(classic_modified_ticks(output / folder), false, row.name,
                                 TimeRoute::ExistingNoOverwrite, 0U, "before");
            std::size_t validation = 0U;
            bool publication = false;
            std::uint64_t last_bytes = 0U, last_entries = 0U;
            const auto extracted = flitzzip::extract_wim_with_backend(
                archive, output, false,
                [&](const flitzzip::ProgressSnapshot& snapshot) {
                    if (snapshot.note == "Validating") {
                        if (++validation == 1U) {
                            write_excluded(archive);
                            ++held;
                        }
                        return;
                    }
                    if (!publication) {
                        write_excluded(archive);
                        ++held;
                        publication = true;
                    }
                    REQUIRE_TRUE(snapshot.processed_bytes >= last_bytes && snapshot.processed_bytes <= 32U);
                    REQUIRE_TRUE(snapshot.completed_entries >= last_entries && snapshot.completed_entries <= 4U);
                    last_bytes = snapshot.processed_bytes;
                    last_entries = snapshot.completed_entries;
                },
                payload);
            check_stats(extracted);
            REQUIRE_TRUE(validation > 0U && publication);
            REQUIRE_EQ(last_bytes, 32U);
            REQUIRE_EQ(last_entries, 4U);
            check_output(output, row.name, TimeRoute::ExistingNoOverwrite);
            REQUIRE_EQ(flags_of(output) & observed_mask, root_flags);
            REQUIRE_EQ(flags_of(output / folder) & observed_mask, dir_flags);
            ++attrs_observed;
            ++existing_skipped;
            ++restored;
            write_released(archive);
            ++retired;

            // Separately admit a completely fresh direct no-overwrite
            // destination. The directory now must receive its archived time,
            // just like all three regular files. Do not silently drop the
            // original exact-time assertion on the existing test route.
            const auto fresh_output = root / (std::string(row.name) + "-fresh-payload");
            REQUIRE_TRUE(!std::filesystem::exists(fresh_output));
            check_stats(flitzzip::extract_wim_with_backend(archive, fresh_output, false, {}, payload));
            check_output(fresh_output, row.name, TimeRoute::FreshNoOverwrite);
            REQUIRE_EQ(flags_of(fresh_output) & FILE_ATTRIBUTE_HIDDEN, 0U);
            REQUIRE_EQ(flags_of(fresh_output / folder) & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM), 0U);
            ++fresh_attrs_observed;
            ++fresh_restored;
            if (row.old_reason == "PASS") {
                check_inventory(flitzzip::inspect_wim_with_backend(archive, {}, prior_read));
                check_stats(flitzzip::verify_wim_with_backend(archive, {}, prior_read));
                const auto old_output = root / "prior-unicode-payload";
                check_stats(flitzzip::extract_wim_with_backend(archive, old_output, false, {}, prior_extract));
                check_output(old_output, row.name, TimeRoute::PriorUnicode);
                ++prior_positive;
            } else {
                const auto reason = std::string(content_refusal) + std::string(row.old_reason);
                const auto old_output = root / "prior-refused-payload";
                require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(archive, {}, prior_read); },
                                        reason);
                require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(archive, {}, prior_read); },
                                        reason);
                require_archive_refusal(
                    [&] { (void)flitzzip::extract_wim_with_backend(archive, old_output, false, {}, prior_extract); },
                    reason);
                REQUIRE_TRUE(!std::filesystem::exists(old_output));
                prior_refused += 3U;
            }
            ++positive;
        } else {
            const auto reason = std::string(content_refusal) + std::string(row.reason);
            require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(archive, {}, payload); }, reason);
            ++inspect_refused;
            std::size_t completions = 0U;
            require_archive_refusal(
                [&] {
                    (void)flitzzip::verify_wim_with_backend(
                        archive,
                        [&](const flitzzip::ProgressSnapshot& snapshot) {
                            if (snapshot.note != "Validating")
                                ++completions;
                        },
                        payload);
                },
                reason);
            REQUIRE_EQ(completions, 0U);
            ++no_complete;
            ++verify_refused;
            require_archive_refusal(
                [&] { (void)flitzzip::extract_wim_with_backend(archive, output, false, {}, payload); }, reason);
            REQUIRE_TRUE(!std::filesystem::exists(output));
            ++extract_refused;
            require_archive_refusal(
                [&] { (void)flitzzip::extract_wim_with_backend(archive, negative_sentinel, true, {}, payload); },
                reason);
            preserved(negative_sentinel);
            ++sentinel_refused;
            ++refused_archives;
        }
        write_released(archive);
        ++retired;
        REQUIRE_EQ(read_small_classic_file(archive, body.size()), bytes_string(body));
    }
    const auto baseline = root / "baseline-payload.wim";
    const auto overwrite_out = root / "overwrite-payload";
    make_sentinel(overwrite_out);
    bool overwrite_refused = false;
    try {
        (void)flitzzip::extract_wim_with_backend(baseline, overwrite_out, false, {}, payload);
    } catch (const flitzzip::Error& error) {
        REQUIRE_TRUE(std::string_view(error.what()).starts_with("refusing to overwrite existing file"));
        overwrite_refused = true;
    }
    REQUIRE_TRUE(overwrite_refused);
    REQUIRE_EQ(read_small_classic_file(overwrite_out / empty_name, old_bytes.size()), "old");
    write_released(baseline);
    ++retired;
    check_stats(flitzzip::extract_wim_with_backend(baseline, overwrite_out, true, {}, payload));
    check_output(overwrite_out, "baseline", TimeRoute::Overwrite);
    write_released(baseline);
    ++retired;

    const auto find_stage_image = [](const std::filesystem::path& output) {
        for (const auto& child : std::filesystem::directory_iterator(output)) {
            if (child.path().filename().native().starts_with(L".fztmp-")) {
                const auto image = child.path() / "image-1";
                if (std::filesystem::is_directory(image))
                    return image;
            }
        }
        return std::filesystem::path{};
    };
    struct Cancelled {};
    std::size_t cancelled = 0U, cancel_held = 0U, private_held = 0U;
    for (unsigned cut = 0U; cut < 4U; ++cut) {
        const auto output = root / ("cancel-payload-" + std::to_string(cut));
        make_sentinel(output);
        bool fired = false, observed = false;
        try {
            (void)flitzzip::extract_wim_with_backend(
                baseline, output, true,
                [&](const flitzzip::ProgressSnapshot& snapshot) {
                    if (cut == 0U && snapshot.note == "Validating") {
                        fired = true;
                        write_excluded(baseline);
                        ++cancel_held;
                        throw Cancelled{};
                    }
                    if (cut == 3U && snapshot.note.empty() && snapshot.current_entry == u::kEmpty &&
                        snapshot.completed_entries == 1U) {
                        fired = true;
                        write_excluded(baseline);
                        ++cancel_held;
                        throw Cancelled{};
                    }
                    if ((cut != 1U && cut != 2U) || snapshot.note != "Validating")
                        return;
                    const auto image = find_stage_image(output);
                    if (image.empty() || (std::filesystem::exists(image / empty_name) != (cut == 2U)))
                        return;
                    for (const auto& child : std::filesystem::directory_iterator(image)) {
                        if (!child.path().filename().native().starts_with(L".fztmp-"))
                            continue;
                        const auto temporary = child.path() / "payload.tmp";
                        REQUIRE_TRUE(std::filesystem::is_regular_file(temporary));
                        if (cut == 1U)
                            REQUIRE_EQ(std::filesystem::file_size(temporary), 0U);
                        write_excluded(temporary);
                        ++private_held;
                        fired = true;
                        write_excluded(baseline);
                        ++cancel_held;
                        throw Cancelled{};
                    }
                },
                payload);
        } catch (const Cancelled&) {
            observed = true;
        }
        REQUIRE_TRUE(fired && observed);
        if (cut < 3U) {
            preserved(output);
        } else {
            // Publication is per-file: a prior ordinary directory may have
            // been created, but the selected regular sentinel is unchanged.
            REQUIRE_EQ(read_small_classic_file(output / empty_name, old_bytes.size()), "old");
            REQUIRE_TRUE(!std::filesystem::exists(output / repeat_name));
            REQUIRE_TRUE(!std::filesystem::exists(output / nested));
        }
        write_released(baseline);
        ++retired;
        ++cancelled;
    }

    const auto outside = root / "outside-payload";
    make_sentinel(outside);
    const auto snapshot_out = root / "snapshot-payload";
    auto borrowed_output = snapshot_out;
    auto borrowed_archive = baseline;
    bool changed_borrow = false;
    check_stats(flitzzip::extract_wim_with_backend(
        borrowed_archive, borrowed_output, false,
        [&](const flitzzip::ProgressSnapshot& snapshot) {
            if (snapshot.note == "Validating" && !changed_borrow) {
                borrowed_output = outside;
                borrowed_archive = missing;
                changed_borrow = true;
            }
        },
        payload));
    REQUIRE_TRUE(changed_borrow);
    check_output(snapshot_out, "baseline", TimeRoute::Borrowed);
    preserved(outside);
    write_released(baseline);
    ++retired;

    const auto swapped_out = root / "swapped-payload";
    make_sentinel(swapped_out);
    bool swapped = false, swap_refused = false;
    try {
        (void)flitzzip::extract_wim_with_backend(
            baseline, swapped_out, true,
            [&](const flitzzip::ProgressSnapshot& snapshot) {
                if (snapshot.note != "Validating" || swapped)
                    return;
                const auto image = find_stage_image(swapped_out);
                if (!image.empty() && std::filesystem::is_empty(image)) {
                    REQUIRE_TRUE(flitzzip_test::try_create_test_directory_junction(
                        image, outside, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE));
                    swapped = true;
                }
            },
            payload);
    } catch (const flitzzip::SecurityError&) {
        swap_refused = true;
    }
    REQUIRE_TRUE(swapped && swap_refused);
    preserved(swapped_out);
    preserved(outside);
    write_released(baseline);
    ++retired;
    REQUIRE_EQ(read_small_classic_file(baseline, base.size()), bytes_string(base));
    REQUIRE_EQ(positive, 4U);
    REQUIRE_EQ(inspected, 4U);
    REQUIRE_EQ(verified, 4U);
    REQUIRE_EQ(restored, 4U);
    REQUIRE_EQ(prior_positive, 1U);
    REQUIRE_EQ(prior_refused, 9U);
    REQUIRE_EQ(refused_archives, 27U);
    REQUIRE_EQ(inspect_refused, 27U);
    REQUIRE_EQ(verify_refused, 27U);
    REQUIRE_EQ(extract_refused, 27U);
    REQUIRE_EQ(sentinel_refused, 27U);
    REQUIRE_EQ(no_complete, 27U);
    REQUIRE_EQ(held, 20U);
    REQUIRE_EQ(retired, 43U);
    REQUIRE_EQ(attrs_observed, 4U);
    REQUIRE_EQ(existing_skipped, 4U);
    REQUIRE_EQ(fresh_restored, 4U);
    REQUIRE_EQ(fresh_attrs_observed, 4U);
    REQUIRE_EQ(cancelled, 4U);
    REQUIRE_EQ(cancel_held, 4U);
    REQUIRE_EQ(private_held, 2U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    std::cout << "FLITZ_WIM_ORDINARY_ATTRIBUTES_PAYLOAD_NATIVE positive=4 inspect=4 verify=4 restore=4 fresh_restore=4 "
                 "existing_skip=4 entries=4 expanded=32 prior_unicode=1 prior_refused=9 inspect_refused=27 "
                 "verify_refused=27 extract_refused=27 sentinel_refused=27 no_complete=27 held=20 retired=43 "
                 "attrs_observed=4 fresh_attrs=4 cancelled=4 cancel_held=4 private_held=2 overwrite=2 borrowed=1 "
                 "swapped=1 apply=NO\n";
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, payload); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(missing, progress, payload); },
                            "classic WIM candidate is not built");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(missing, absent_output, false, progress, payload); },
        "classic WIM candidate is not built");
    REQUIRE_EQ(forbidden_callbacks, 0U);
#endif
    REQUIRE_TRUE(!std::filesystem::exists(absent_output));
    require_unchanged_legacy_module(initial_module);
}

// Separate single-image security-reference verification only. The same 18
// positive and 30 directed original fixture wires were established by the
// portable verifier. Native progress, source retirement and the old explicit
// reader are checked independently; descriptor application is never attempted.
TEST_CASE(wim_classic_streamed_security_references_verification_candidate) {
    constexpr auto candidate = flitzzip::WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-security-reference-verify-test");
    const auto root = reservation.directory;
    const auto missing = root / "missing.wim";
    const auto output = root / "absent-output";
    std::size_t forbidden_callbacks = 0U;
    const auto checkpoint = [&] { ++forbidden_callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++forbidden_callbacks; };
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    namespace sf = flitz::research::wim_streamed_security_reference_fixture;
    namespace mf = flitz::research::wim_multi_image_fixture;
    constexpr auto previous = flitzzip::WimReadBackend::OriginalClassicStreamedCandidate;
    constexpr std::string_view verify_only =
        "classic streamed security-reference WIM candidate supports verification only";
    constexpr std::string_view refused =
        "classic streamed security-reference WIM candidate profile or content refused: ";
    // Finite diagnostic for this synthetic test only. Neither paths nor exception text leave the test.
    // Codes 1/2/3 are exact families; 100+n is a listed new-observer predicate, 199 an unlisted suffix.
    const auto refusal_code = [&](std::string_view message) {
        if (message.starts_with(verify_only))
            return 1U;
        if (message.starts_with("split WIM (.swm) verification is not implemented yet"))
            return 2U;
        if (message.starts_with("classic streamed WIM candidate profile or content refused: raw security table held"))
            return 3U;
        if (message.starts_with("classic streamed WIM candidate profile or content refused:"))
            return 4U;
        if (message == refused)
            return 5U;
        if (!message.starts_with(refused))
            return 0U;
        message.remove_prefix(refused.size());
        constexpr std::array<std::string_view, 20U> predicates{"classic stream resource digest mismatch",
                                                               "security dentry reference index",
                                                               "security prefix count",
                                                               "security prefix table alignment",
                                                               "security dentry data reference closure",
                                                               "lookup part or references",
                                                               "security dentry reserved",
                                                               "security dentry data hash missing",
                                                               "raw extent mismatch",
                                                               "classic stream decoder refusal",
                                                               "classic streamed security reference profile",
                                                               "classic stream raw extent",
                                                               "classic streamed security reference relation closure",
                                                               "classic streamed security reference proof closure",
                                                               "zero lookup hash",
                                                               "unsupported resource flags",
                                                               "compressed resource geometry",
                                                               "classic stream invalid chunk extent",
                                                               "security dentry data entry",
                                                               "security prefix duplicate descriptor"};
        for (std::size_t n = 0U; n < predicates.size(); ++n) {
            if (message.starts_with(predicates[n]))
                return 100U + static_cast<unsigned>(n);
        }
        return 199U;
    };
    const auto scoped_refusal = [&](auto&& action, std::string_view expected, unsigned phase, std::size_t ordinal) {
        bool observed = false;
        try {
            action();
        } catch (const flitzzip::ArchiveError& error) {
            const bool match = std::string_view(error.what()).starts_with(expected);
            if (!match) {
                std::cout << "FLITZ_WIM_SECURITY_REFERENCE_REFUSAL_DIAGNOSTIC phase=" << phase << " ordinal=" << ordinal
                          << " expected_code=" << refusal_code(expected)
                          << " actual_code=" << refusal_code(error.what()) << '\n';
            }
            REQUIRE_TRUE(match);
            observed = true;
        }
        if (!observed)
            std::cout << "FLITZ_WIM_SECURITY_REFERENCE_REFUSAL_DIAGNOSTIC phase=" << phase << " ordinal=" << ordinal
                      << " expected_code=" << refusal_code(expected) << " actual_code=255\n";
        REQUIRE_TRUE(observed);
    };
    constexpr std::array<std::string_view, 18U> positive_sha256{
        "59aee4e8d6269591e874e59369171115fd21458daf5e6c1fcd11619661ccd116",
        "83d656faf55711c9b4257c52130e3c0a40d9d48adc85418c492a8cf7c3e54798",
        "bcd019b53dd7660d841eaa54df02f2d598ec0e7e1b2b01aa462c13a4b5c18394",
        "4048d4c5a99060b01ee07295983b8d447a91b0208187a716822c954f38c50840",
        "28c0c28bd3fb4027a79cde81c90cc15a3dcef2dd79b913aa927452263f15c20a",
        "e07f2b48c0ac0306a896f2d0ba09363238466d355bb38505f86c0a8b15f30ab8",
        "cbe6acfdf1420c81dfba06670b3b981a9ab45688c001ab10545e0da1fc9df3db",
        "091c3f80591c02991befbecf28b21d1bfc9a0aba061f03e9566ff911dbb8b3f1",
        "489f304b8245bd20b14cc1ce21104d3a3a0ebd1aba43256ad849463aa13503a7",
        "a96d6b23e525410b7744970d15ac0fc43914162308e1d9a798e4cc6e336758bc",
        "eb025a8a54e5b58b6273ed7e6dcb2b3206d4b8f973b425e044fa878ed30a9782",
        "143db36f6483f8d135d3693540190feeb07d3b0d236167ae7e87a7f49dea339f",
        "ec31a4208ae44c51ecc780a926c3518beb2a41d214bdc7cdc69745b9d81f1308",
        "8302f23c4b30020b4bcb76fa1a757c245e058388459ce275ae1fcbc0194f0cbe",
        "916ec016826a2a04d3da6da2b7407b43b8b1c84af4256fdd54839271d7f9e661",
        "6b0b5158534063b0019247233e1dfa4d4555eed71264f66bc1396b0978adc99a",
        "89e854e60fc2804a0c84aa53622d16d732493c95ea44ee9a3ffdd6bd975546d8",
        "facc3301b1c0ac3bf568e8d867b5ef46177e4ccb2361d98610b0115f0e54c698",
    };
    constexpr std::array<std::string_view, 30U> mutation_sha256{
        "457ad7ec4dda2577fc460d1d700fcce47444228037fa9511b6ee394eab439b14",
        "f59aa95c4b29aa3a07365a462812acfada8f37417dc8aed2b9c9b123b6308e42",
        "404b156dc61efae7ea11508b5cbde6b99f48ac66ca8c5fa1d2ed7e06787f514e",
        "2528af3504ed55ac23e5136de91344f6927dc2c4a260798cb5e93333be917c20",
        "116ddbc306d91c553ca7844ce362be96ca0f6d2836a553ef805646033fbea391",
        "3b7829b3e340ec15ce669fc9be9bf47a98465ed26b0746c0e752709aea0d67c5",
        "3c5d40f21932142771613e253a56bb2e34cba8d48c5784c4dbb5f02d83f9c2e8",
        "c718278c8a659d84ea923dc067067026ce28662804c204fb1baf19908bdf58d1",
        "b59b7c4c9a320f128a3bcbc282bc1ccbe03c2f2f2364d069bc8b8a8bfcb63850",
        "d02f4b5a35d99080e1182096cf05eb433452c2b1402606f2754c5f1b6384db8d",
        "39f2d3e981e7f724e37b93f0215e888efb37da39ed4f818f9ec056485544061f",
        "f02302f0c794741e775d57e0661f9d8d554de54fb8337039e13786fc0008c4a8",
        "6642bfaf9b27ef01de687d1066df0853c8e127663d1195f5bd515041537dc0a0",
        "9df821c2715931313b21ea4ab26ec12a15c7cef99bce4ce17f5d908823350f5e",
        "1bf07594391d4f464a456c2608b885535674d4fd5ea9b970093c99f7263bf2db",
        "3206389dbdc0bc423318026e5b1c74718cec9a1f0a4be1fb86bc476c6aca8534",
        "453290331ae6122e5b5a83865567a629233864b0ededdc79e014493f4eba67b8",
        "e33fd7ed87bc3c6f423f353de2c8e9e41038eccd639e18ae016341b120bc8198",
        "3b0317e12332754da7412a743559bc8c068f0e206d49a0eb4eaa05b6ab96fbfd",
        "183f6d0f8aa8339f1497f1b9c1f7cc17702ed10c52d853c48db787fcd90b6fdb",
        "7b63ceda0d89e2acdb182e3959a1b71023e851b703918471388dd6add867d7af",
        "65c9f3984eef322c137416463f6070a7c5e5bd6ec50d3429483c0bd3a0e758fc",
        "ebf8874ab4001c3b16dba595d2e20331de1f8f444d19503b3e11a8ff5085343c",
        "b208db21766916ee985683ec3f7fd577a50796b473de67e95dfac065d52d07e1",
        "0667d1fdafa106b56a629bff85e479e7488e693f3e942d906fdc94188cb107dc",
        "63828d4592bf94d4485242b438a5709d913857fc6e3e0879b0379900f75c8303",
        "8aeced09e1c37f225568159e213522a208f79980cf75e7f35e134489716b3cdf",
        "b5db3bf7464d9c5e2c63c74a86292f55ec74a67212ed9e5cafa7eecb4b77d1d5",
        "181ac1bdd66a9d66389a0b20c6de0fb89a6fcab9a109c4491473a30670d0877f",
        "041a55324a7f66e1b81b8dd912db92d2d814f8a3f05d45296e7a1ed1f0069875",
    };
    const auto check_strong = [](wim::View body, std::string_view expected) {
        const auto digest = flitzzip::checked_sha256_bytes(std::as_bytes(body));
        REQUIRE_EQ(expected.size(), digest.size() * 2U);
        constexpr std::string_view hex = "0123456789abcdef";
        for (std::size_t i = 0U; i < digest.size(); ++i) {
            const auto v = std::to_integer<unsigned>(digest[i]);
            REQUIRE_EQ(expected[i * 2U], hex[v >> 4U]);
            REQUIRE_EQ(expected[i * 2U + 1U], hex[v & 15U]);
        }
    };
    std::size_t positive = 0U, raw = 0U, packed = 0U, old_positive = 0U, old_refused = 0U;
    std::size_t mutations = 0U, completion = 0U, no_complete = 0U, held = 0U, retired = 0U, verify_only_count = 0U;
    std::size_t strong_count = 0U;
    const auto reject_output = [&](const std::filesystem::path& path, std::size_t ordinal) {
        scoped_refusal([&] { (void)flitzzip::inspect_wim_with_backend(path, checkpoint, candidate); }, verify_only, 1U,
                       ordinal);
        scoped_refusal([&] { (void)flitzzip::extract_wim_with_backend(path, output, false, progress, candidate); },
                       verify_only, 2U, ordinal);
        verify_only_count += 2U;
        REQUIRE_EQ(forbidden_callbacks, 0U);
        REQUIRE_TRUE(!std::filesystem::exists(output));
    };
    reject_output(missing, 18U);
    scoped_refusal([&] { (void)flitzzip::verify_wim_with_backend(root / "absent.swm", progress, candidate); },
                   "split WIM (.swm) verification is not implemented yet", 3U, 0U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    const auto write_excluded = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        const auto error = GetLastError();
        if (writer != INVALID_HANDLE_VALUE)
            REQUIRE_TRUE(CloseHandle(writer));
        REQUIRE_EQ(writer, INVALID_HANDLE_VALUE);
        REQUIRE_EQ(error, ERROR_SHARING_VIOLATION);
    };
    const auto write_released = [](const std::filesystem::path& path) {
        const auto writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        REQUIRE_TRUE(writer != INVALID_HANDLE_VALUE);
        REQUIRE_TRUE(CloseHandle(writer));
    };
    const auto write_fixture = [&](const std::filesystem::path& path, wim::View body) {
        write_owned_classic_fixture(path, body);
        const auto before = read_small_classic_file(path, body.size());
        REQUIRE_EQ(before, std::string(reinterpret_cast<const char*>(body.data()), body.size()));
        return before;
    };
    const auto retire = [&](const std::filesystem::path& path, std::size_t extent, const std::string& before) {
        write_released(path);
        ++retired;
        REQUIRE_EQ(read_small_classic_file(path, extent), before);
        REQUIRE_TRUE(!std::filesystem::exists(output));
        REQUIRE_EQ(forbidden_callbacks, 0U);
    };
    const auto stats = [](const flitzzip::OperationStats& verified, std::size_t extent) {
        REQUIRE_EQ(verified.input_bytes, extent);
        REQUIRE_EQ(verified.output_bytes, 3U);
        REQUIRE_EQ(verified.entries, 2U);
        REQUIRE_TRUE(!verified.gpu_used);
    };
    for (std::size_t row = 0U; row < sf::f::kCases.size(); ++row) {
        for (const auto codec : sf::kCodecs) {
            const auto selected = sf::fixture(row, codec);
            REQUIRE_TRUE(positive < positive_sha256.size());
            check_strong(selected.bytes, positive_sha256[positive]);
            ++strong_count;
            const auto archive = root / ("positive-" + std::to_string(positive) + ".wim");
            const auto before = write_fixture(archive, selected.bytes);
            std::size_t validations = 0U, completed = 0U;
            const auto on_progress = [&](const flitzzip::ProgressSnapshot& snapshot) {
                REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                if (snapshot.note == "Validating") {
                    REQUIRE_EQ(completed, 0U);
                    if (++validations == 1U) {
                        write_excluded(archive);
                        ++held;
                    }
                    REQUIRE_EQ(snapshot.processed_bytes, 0U);
                    REQUIRE_EQ(snapshot.completed_entries, 0U);
                } else {
                    REQUIRE_TRUE(snapshot.note.empty());
                    REQUIRE_TRUE(validations > 0U);
                    REQUIRE_EQ(++completed, 1U);
                    REQUIRE_EQ(snapshot.total_bytes, 3U);
                    REQUIRE_EQ(snapshot.processed_bytes, 3U);
                    REQUIRE_EQ(snapshot.total_entries, 2U);
                    REQUIRE_EQ(snapshot.completed_entries, 2U);
                    REQUIRE_TRUE(snapshot.current_entry.empty());
                    write_excluded(archive);
                    ++held;
                }
            };
            stats(flitzzip::verify_wim_with_backend(archive, on_progress, candidate), selected.bytes.size());
            REQUIRE_EQ(completed, 1U);
            completion += completed;
            reject_output(archive, positive);
            if (row == 0U) {
                stats(flitzzip::verify_wim_with_backend(archive, {}, previous), selected.bytes.size());
                ++old_positive;
            } else {
                scoped_refusal([&] { (void)flitzzip::verify_wim_with_backend(archive, {}, previous); },
                               "classic streamed WIM candidate profile or content refused: raw security table held", 4U,
                               positive);
                ++old_refused;
            }
            if (codec == wim::Codec::none)
                ++raw;
            else
                ++packed;
            ++positive;
            retire(archive, selected.bytes.size(), before);
        }
    }
    const auto negative = [&](const std::filesystem::path& archive, wim::View body, std::string_view predicate,
                              unsigned phase, std::size_t ordinal) {
        const auto before = write_fixture(archive, body);
        std::size_t completed = 0U;
        scoped_refusal(
            [&] {
                (void)flitzzip::verify_wim_with_backend(
                    archive,
                    [&](const flitzzip::ProgressSnapshot& snapshot) {
                        REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                        if (snapshot.note.empty())
                            ++completed;
                        else
                            REQUIRE_EQ(snapshot.note, "Validating");
                    },
                    candidate);
            },
            predicate, phase, ordinal);
        REQUIRE_EQ(completed, 0U);
        ++no_complete;
        retire(archive, body.size(), before);
    };
    for (std::size_t i = 0U; i < sf::kMutations.size(); ++i) {
        const auto& row = sf::kMutations[i];
        const auto selected = sf::mutated(i);
        REQUIRE_TRUE(i < mutation_sha256.size());
        check_strong(selected.bytes, mutation_sha256[i]);
        ++strong_count;
        // The native decoder is not the portable refusing callback. Both
        // decoder-directed corruptions must refuse before completion, but
        // their exact first failure need not be the same decoder predicate.
        const auto reason =
            row.decoder_calls != 0U ? std::string(refused) : std::string(refused) + std::string(row.predicate);
        negative(root / ("mutation-" + std::to_string(i) + ".wim"), selected.bytes, reason, 5U, i);
        ++mutations;
    }
    const auto multi = mf::fixture(mf::originals(), wim::Codec::none);
    negative(root / "multi.wim", multi, std::string(refused) + "classic streamed security reference profile", 6U, 0U);
    const auto baseline = root / "positive-3.wim";
    const auto base = sf::fixture(1U, wim::Codec::none);
    const auto initial = std::string(reinterpret_cast<const char*>(base.bytes.data()), base.bytes.size());
    REQUIRE_EQ(read_small_classic_file(baseline, base.bytes.size()), initial);
    struct Cancelled {};
    std::size_t cancelled = 0U;
    for (const bool at_completion : {false, true}) {
        bool observed = false;
        std::size_t validation = 0U, completed = 0U;
        try {
            (void)flitzzip::verify_wim_with_backend(
                baseline,
                [&](const flitzzip::ProgressSnapshot& snapshot) {
                    REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
                    if (snapshot.note == "Validating") {
                        ++validation;
                        if (!at_completion && validation == 1U) {
                            write_excluded(baseline);
                            ++held;
                            throw Cancelled{};
                        }
                    } else {
                        REQUIRE_TRUE(snapshot.note.empty());
                        ++completed;
                        if (at_completion) {
                            write_excluded(baseline);
                            ++held;
                            throw Cancelled{};
                        }
                    }
                },
                candidate);
        } catch (const Cancelled&) {
            observed = true;
        }
        REQUIRE_TRUE(observed);
        if (at_completion)
            REQUIRE_EQ(completed, 1U);
        else {
            REQUIRE_EQ(validation, 1U);
            REQUIRE_EQ(completed, 0U);
        }
        ++cancelled;
        retire(baseline, base.bytes.size(), initial);
    }
    stats(flitzzip::verify_wim_with_backend(baseline, {}, candidate), base.bytes.size());
    retire(baseline, base.bytes.size(), initial);
    REQUIRE_EQ(positive, 18U);
    REQUIRE_EQ(raw, 6U);
    REQUIRE_EQ(packed, 12U);
    REQUIRE_EQ(old_positive, 3U);
    REQUIRE_EQ(old_refused, 15U);
    REQUIRE_EQ(mutations, 30U);
    REQUIRE_EQ(no_complete, 31U);
    REQUIRE_EQ(verify_only_count, 38U);
    REQUIRE_EQ(cancelled, 2U);
    REQUIRE_EQ(completion, 18U);
    REQUIRE_EQ(held, 38U);
    REQUIRE_EQ(retired, 52U);
    REQUIRE_EQ(strong_count, 48U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    std::cout << "FLITZ_WIM_SECURITY_REFERENCE_NATIVE positive=18 raw=6 packed=12 entries=2 expanded=3 prior=3 "
                 "prior_refused=15 mutation=30 multi_refused=1 no_complete=31 verify_only=38 split_refused=1 "
                 "cancelled=2 completion=18 held=38 retired=52 strong=48 repeat=1 no_output=YES\n";
#else
    require_archive_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, candidate); },
                            "classic WIM candidate is not built");
    require_archive_refusal([&] { (void)flitzzip::verify_wim_with_backend(missing, progress, candidate); },
                            "classic WIM candidate is not built");
    require_archive_refusal(
        [&] { (void)flitzzip::extract_wim_with_backend(missing, output, false, progress, candidate); },
        "classic WIM candidate is not built");
    REQUIRE_EQ(forbidden_callbacks, 0U);
#endif
    REQUIRE_TRUE(!std::filesystem::exists(output));
    require_unchanged_legacy_module(initial_module);
}

#endif

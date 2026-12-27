#include "test_util.hpp"

#include "core/archive_inspection.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/integrity.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "wim/wim_adapter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#include "wim_streamed_multi_security_reference_fixture.hpp"
#endif

namespace {
constexpr std::string_view kVerifyOnly =
    "classic streamed multi-image security-reference WIM candidate supports verification only";
constexpr std::string_view kSplit =
    "split WIM (.swm) verification is not implemented yet; use a standalone .wim archive";
constexpr std::string_view kDisabled = "classic WIM candidate is not built";
constexpr std::string_view kRefused =
    "classic streamed multi-image security-reference WIM candidate profile or content refused: ";
constexpr std::string_view kSingleRefused =
    "classic streamed security-reference WIM candidate profile or content refused: "
    "classic streamed security reference profile";
constexpr std::string_view kMultiRefused =
    "classic streamed multi-image security-reference WIM candidate profile or content refused: "
    "classic multi-image security reference profile";

unsigned refusal_code(std::string_view message) {
    if (message == kVerifyOnly)
        return 1U;
    if (message == kSplit)
        return 2U;
    if (message == kDisabled)
        return 3U;
    if (message == kSingleRefused)
        return 4U;
    if (message == kMultiRefused)
        return 5U;
    if (message.starts_with(kRefused)) {
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
        message.remove_prefix(kRefused.size());
        const auto& mutations = flitz::research::wim_streamed_multi_security_reference_fixture::kMutations;
        for (std::size_t i = 0U; i < mutations.size(); ++i)
            if (message == mutations[i].predicate)
                return 100U + static_cast<unsigned>(i);
#endif
        return 199U;
    }
    return 0U;
}

template <typename Action>
void expect_refusal(Action&& action, std::string_view expected, unsigned phase, std::size_t ordinal) {
    bool refused = false;
    try {
        action();
    } catch (const flitzzip::ArchiveError& error) {
        const std::string_view actual(error.what());
        if (actual != expected)
            std::cout << "FLITZ_WIM_MULTI_SECURITY_REFERENCE_REFUSAL_DIAGNOSTIC phase=" << phase
                      << " ordinal=" << ordinal << " expected_code=" << refusal_code(expected)
                      << " actual_code=" << refusal_code(actual) << '\n';
        REQUIRE_TRUE(actual == expected);
        refused = true;
    }
    if (!refused)
        std::cout << "FLITZ_WIM_MULTI_SECURITY_REFERENCE_REFUSAL_DIAGNOSTIC phase=" << phase << " ordinal=" << ordinal
                  << " expected_code=" << refusal_code(expected) << " actual_code=255\n";
    REQUIRE_TRUE(refused);
}

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
namespace w = flitz::research::wim;
namespace sf = flitz::research::wim_streamed_security_reference_fixture;
namespace mf = flitz::research::wim_streamed_multi_security_reference_fixture;

void strong_pin(w::View body, std::string_view expected) {
    const auto digest = flitzzip::checked_sha256_bytes(std::as_bytes(body));
    REQUIRE_EQ(expected.size(), digest.size() * 2U);
    constexpr std::string_view hex = "0123456789abcdef";
    for (std::size_t i = 0U; i < digest.size(); ++i) {
        const auto value = std::to_integer<unsigned>(digest[i]);
        REQUIRE_EQ(expected[i * 2U], hex[value >> 4U]);
        REQUIRE_EQ(expected[i * 2U + 1U], hex[value & 15U]);
    }
}

void cold(const std::filesystem::path& path, w::View expected) {
    const auto source = flitzzip::pin_source_file(path);
    REQUIRE_TRUE(!expected.empty());
    REQUIRE_EQ(source.size(), expected.size());
    std::vector<w::Byte> actual(expected.size());
    REQUIRE_EQ(source.exact_read_at(0U, actual), expected.size());
    REQUIRE_TRUE(std::ranges::equal(actual, expected));
    source.require_held_source_current();
    REQUIRE_TRUE(source.refers_to_same_file(path));
}

void write_fixture(const std::filesystem::path& path, w::View body) {
    const auto reservation = flitzzip::reserve_file_publish_target(path);
    std::ofstream out(reservation.file, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.write(reinterpret_cast<const char*>(body.data()), static_cast<std::streamsize>(body.size()));
    out.close();
    flitzzip::commit_verified_file(reservation, path, false);
    cold(path, body);
}

void write_excluded(const std::filesystem::path& path) {
    const HANDLE writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    const auto error = GetLastError();
    if (writer != INVALID_HANDLE_VALUE)
        REQUIRE_TRUE(CloseHandle(writer));
    REQUIRE_EQ(writer, INVALID_HANDLE_VALUE);
    REQUIRE_EQ(error, ERROR_SHARING_VIOLATION);
}

void write_released(const std::filesystem::path& path) {
    const HANDLE writer = CreateFileW(flitzzip::windows_api_path(path).c_str(), GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    REQUIRE_TRUE(writer != INVALID_HANDLE_VALUE);
    REQUIRE_TRUE(CloseHandle(writer));
}
#endif

}  // namespace

TEST_CASE(wim_classic_streamed_multi_image_security_references_verification_candidate) {
    constexpr auto candidate =
        flitzzip::WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate;
    const auto initial_module = GetModuleHandleW(L"libwim-15.dll");
    const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                   "flitzzip-wim-multi-security-reference-verify-test");
    const auto root = reservation.directory;
    const auto missing = root / "missing.wim";
    const auto output = root / "absent-output";
    const flitzzip::ExtractionDestination context{output};
    unsigned forbidden_callbacks = 0U;
    const auto checkpoint = [&] { ++forbidden_callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++forbidden_callbacks; };
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    constexpr auto previous = flitzzip::WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate;
    constexpr std::array<std::string_view, 3U> single_sha256{
        "4048d4c5a99060b01ee07295983b8d447a91b0208187a716822c954f38c50840",
        "28c0c28bd3fb4027a79cde81c90cc15a3dcef2dd79b913aa927452263f15c20a",
        "e07f2b48c0ac0306a896f2d0ba09363238466d355bb38505f86c0a8b15f30ab8"};
    std::size_t positive = 0U, raw = 0U, packed = 0U, shared = 0U, distinct = 0U, directory_only = 0U;
    std::size_t mutation = 0U, no_complete = 0U, prior = 0U, old_multi_refused = 0U, new_single_refused = 0U;
    std::size_t completion = 0U, held = 0U, retired = 0U, verify_only = 0U, strong = 0U;
    std::uint64_t total_entries = 0U, total_expanded = 0U;
    const auto reject_output = [&](const std::filesystem::path& path, std::size_t ordinal) {
        expect_refusal([&] { (void)flitzzip::inspect_wim_with_backend(path, checkpoint, candidate); }, kVerifyOnly, 1U,
                       ordinal);
        expect_refusal([&] { (void)flitzzip::extract_wim_with_backend(path, output, true, progress, candidate); },
                       kVerifyOnly, 2U, ordinal);
        expect_refusal([&] { (void)flitzzip::extract_wim_in_context_with_backend(path, context, progress, candidate); },
                       kVerifyOnly, 3U, ordinal);
        verify_only += 3U;
        REQUIRE_EQ(forbidden_callbacks, 0U);
        REQUIRE_TRUE(!std::filesystem::exists(output));
    };
    reject_output(missing, mf::kWires.size());
    expect_refusal([&] { (void)flitzzip::verify_wim_with_backend(root / "absent.swm", progress, candidate); }, kSplit,
                   4U, 0U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    const auto retire = [&](const std::filesystem::path& path, w::View body) {
        write_released(path);
        ++retired;
        cold(path, body);
        REQUIRE_TRUE(!std::filesystem::exists(output));
        REQUIRE_EQ(forbidden_callbacks, 0U);
    };
    const auto stats = [](const flitzzip::OperationStats& verified, std::size_t extent, std::uint64_t entries,
                          std::uint64_t logical) {
        REQUIRE_EQ(verified.input_bytes, extent);
        REQUIRE_EQ(verified.entries, entries);
        REQUIRE_EQ(verified.output_bytes, logical);
        REQUIRE_TRUE(!verified.gpu_used);
    };
    for (const auto& row : mf::kWires) {
        const auto wire = mf::fixture(row.pair, row.codec, row.variant);
        REQUIRE_EQ(wire.bytes.size(), row.extent);
        REQUIRE_EQ(w::legacy_sha1(wire.bytes), sf::hash_text(row.legacy));
        strong_pin(wire.bytes, mf::kPositiveSha256.at(positive));
        ++strong;
        const auto archive = root / ("positive-" + std::to_string(positive) + ".wim");
        write_fixture(archive, wire.bytes);
        const auto expanded = row.variant == 0U ? UINT64_C(6) : row.variant == 1U ? UINT64_C(5) : UINT64_C(0);
        const auto entries = static_cast<std::uint64_t>(row.records - 2U);
        std::size_t validation = 0U, completed = 0U;
        const auto observer = [&](const flitzzip::ProgressSnapshot& snapshot) {
            REQUIRE_EQ(snapshot.operation, flitzzip::OperationKind::Verify);
            if (snapshot.note == "Validating") {
                REQUIRE_EQ(completed, 0U);
                if (++validation == 1U) {
                    write_excluded(archive);
                    ++held;
                }
                REQUIRE_EQ(snapshot.processed_bytes, 0U);
                REQUIRE_EQ(snapshot.completed_entries, 0U);
            } else {
                REQUIRE_TRUE(snapshot.note.empty() && snapshot.current_entry.empty() && validation != 0U);
                REQUIRE_EQ(++completed, 1U);
                REQUIRE_EQ(snapshot.total_bytes, expanded);
                REQUIRE_EQ(snapshot.processed_bytes, expanded);
                REQUIRE_EQ(snapshot.total_entries, entries);
                REQUIRE_EQ(snapshot.completed_entries, entries);
                write_excluded(archive);
                ++held;
            }
        };
        stats(flitzzip::verify_wim_with_backend(archive, observer, candidate), wire.bytes.size(), entries, expanded);
        REQUIRE_EQ(completed, 1U);
        completion += completed;
        total_entries += entries;
        total_expanded += expanded;
        reject_output(archive, positive);
        if (row.codec == w::Codec::none)
            ++raw;
        else
            ++packed;
        if (row.variant == 0U)
            ++shared;
        else if (row.variant == 1U)
            ++distinct;
        else
            ++directory_only;
        ++positive;
        retire(archive, wire.bytes);
    }
    const auto reject_verification = [&](const std::filesystem::path& archive, flitzzip::WimReadBackend backend,
                                         std::string_view predicate, unsigned phase, std::size_t ordinal) {
        std::size_t completed = 0U;
        expect_refusal(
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
                    backend);
            },
            predicate, phase, ordinal);
        REQUIRE_EQ(completed, 0U);
        ++no_complete;
    };
    for (const auto& row : mf::kMutations) {
        const auto wire = mf::mutated(row);
        strong_pin(wire.bytes, mf::kMutationSha256.at(mutation));
        ++strong;
        const auto archive = root / ("mutation-" + std::to_string(mutation) + ".wim");
        write_fixture(archive, wire.bytes);
        reject_verification(archive, candidate, std::string(kRefused) + std::string(row.predicate), 5U, mutation);
        ++mutation;
        retire(archive, wire.bytes);
    }
    for (std::size_t i = 0U; i < sf::kCodecs.size(); ++i) {
        const auto single = sf::fixture(1U, sf::kCodecs[i]);
        strong_pin(single.bytes, single_sha256.at(i));
        ++strong;
        const auto single_path = root / ("single-" + std::to_string(i) + ".wim");
        write_fixture(single_path, single.bytes);
        stats(flitzzip::verify_wim_with_backend(single_path, {}, previous), single.bytes.size(), 2U, 3U);
        ++prior;
        reject_verification(single_path, candidate, kMultiRefused, 6U, i);
        ++new_single_refused;
        retire(single_path, single.bytes);

        const auto old_multi = mf::fixture(0U, sf::kCodecs[i], 0U);
        const auto old_multi_path = root / ("positive-" + std::to_string(i) + ".wim");
        cold(old_multi_path, old_multi.bytes);
        reject_verification(old_multi_path, previous, kSingleRefused, 7U, i);
        ++old_multi_refused;
        retire(old_multi_path, old_multi.bytes);
    }
    const auto baseline = root / "positive-0.wim";
    const auto base = mf::fixture(0U, w::Codec::none, 0U);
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
        retire(baseline, base.bytes);
    }
    stats(flitzzip::verify_wim_with_backend(baseline, {}, candidate), base.bytes.size(), 4U, 6U);
    retire(baseline, base.bytes);
    REQUIRE_EQ(positive, 18U);
    REQUIRE_EQ(raw, 6U);
    REQUIRE_EQ(packed, 12U);
    REQUIRE_EQ(shared, 12U);
    REQUIRE_EQ(distinct, 3U);
    REQUIRE_EQ(directory_only, 3U);
    REQUIRE_EQ(total_entries, 66U);
    REQUIRE_EQ(total_expanded, 87U);
    REQUIRE_EQ(mutation, 24U);
    REQUIRE_EQ(prior, 3U);
    REQUIRE_EQ(old_multi_refused, 3U);
    REQUIRE_EQ(new_single_refused, 3U);
    REQUIRE_EQ(no_complete, 30U);
    REQUIRE_EQ(completion, 18U);
    REQUIRE_EQ(verify_only, 57U);
    REQUIRE_EQ(cancelled, 2U);
    REQUIRE_EQ(held, 38U);
    REQUIRE_EQ(retired, 51U);
    REQUIRE_EQ(strong, 45U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
    std::cout << "FLITZ_WIM_MULTI_SECURITY_REFERENCE_NATIVE positive=18 raw=6 packed=12 shared=12 distinct=3 "
                 "directory_only=3 entries=66 expanded=87 mutation=24 prior_single=3 old_multi_refused=3 "
                 "new_single_refused=3 no_complete=30 verify_only=57 split_refused=1 cancelled=2 completion=18 "
                 "held=38 retired=51 strong=45 repeat=1 no_output=YES acl=NO\n";
#else
    expect_refusal([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, candidate); }, kDisabled, 8U,
                   0U);
    expect_refusal([&] { (void)flitzzip::verify_wim_with_backend(missing, progress, candidate); }, kDisabled, 8U, 1U);
    expect_refusal([&] { (void)flitzzip::extract_wim_with_backend(missing, output, true, progress, candidate); },
                   kDisabled, 8U, 2U);
    expect_refusal([&] { (void)flitzzip::extract_wim_in_context_with_backend(missing, context, progress, candidate); },
                   kDisabled, 8U, 3U);
    REQUIRE_EQ(forbidden_callbacks, 0U);
#endif
    REQUIRE_TRUE(!std::filesystem::exists(missing) && !std::filesystem::exists(output));
    const auto after = GetModuleHandleW(L"libwim-15.dll");
    REQUIRE_EQ(after, initial_module);
    std::cout << "FLITZ_WIM_CLASSIC_CANDIDATE_MODULE before=" << (initial_module == nullptr ? "ABSENT" : "PRESENT")
              << " after=" << (after == nullptr ? "ABSENT" : "PRESENT") << '\n';
}
#endif

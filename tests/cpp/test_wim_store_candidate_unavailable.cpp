// Explicit candidate-only source boundary. No stock WIM or vendor data fixture.
#if !defined(_WIN32) || !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64EC)
#error Original Store candidate fixture requires Windows x64
#endif
#if !defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) || FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE != 1
#error This fixture requires the explicit Store candidate
#endif
#if !defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) || FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING != 0
#error This fixture requires the historical WIM backend disabled
#endif
#if !defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) || FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE != 0
#error This fixture requires the classic candidate disabled
#endif

#include "core/archive_inspection.hpp"
#include "core/archive_operations.hpp"
#include "core/file_publish.hpp"
#include "core/result.hpp"
#include "wim/wim_adapter.hpp"

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <windows.h>

namespace {

using flitzzip::ArchiveFormat;
using flitzzip::WimReadBackend;
constexpr std::string_view kUnavailable = "WIM/ESD support is not available in this Store candidate";

struct FixtureFailure {
    unsigned code;
};

void need(bool accepted, unsigned code) {
    if (!accepted)
        throw FixtureFailure{code};
}

template <typename Action> void require_refused(Action action, std::string_view expected) {
    bool refused = false;
    try {
        action();
    } catch (const flitzzip::ArchiveError& error) {
        need((std::string_view(error.what())) == (expected), 100U);
        refused = true;
    }
    need(refused, 101U);
}

void write_magic(const std::filesystem::path& path) {
    // Identification only: not a valid complete archive or claim of decoder support.
    constexpr std::array<char, 8U> magic{'M', 'S', 'W', 'I', 'M', 0, 0, 0};
    const auto reservation = flitzzip::reserve_file_publish_target(path);
    std::ofstream out(reservation.file, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.write(magic.data(), static_cast<std::streamsize>(magic.size()));
    out.close();
    flitzzip::commit_verified_file(reservation, path, false);
}

void run_tests(const std::filesystem::path& root) {
    need(GetModuleHandleW(L"libwim-15.dll") == nullptr, 102U);
    const auto missing = root / "missing.wim";
    const auto output = root / "absent-output";
    const flitzzip::ExtractionDestination context{output};
    need(!std::filesystem::exists(missing) && !std::filesystem::exists(output), 103U);
    unsigned callbacks = 0U;
    const auto checkpoint = [&] { ++callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++callbacks; };

    require_refused([&] { (void)flitzzip::inspect_wim(missing, checkpoint); }, kUnavailable);
    require_refused([&] { (void)flitzzip::verify_wim(missing, progress); }, kUnavailable);
    require_refused([&] { (void)flitzzip::extract_wim(missing, output, true, progress); }, kUnavailable);
    require_refused([&] { (void)flitzzip::extract_wim_in_context(missing, context, progress); }, kUnavailable);

    constexpr std::array<WimReadBackend, 13U> backends{
        WimReadBackend::LegacyEngineeringWimlib,
        WimReadBackend::OriginalClassicCandidate,
        WimReadBackend::OriginalClassicUnicodeCandidate,
        WimReadBackend::OriginalClassicStreamedCandidate,
        WimReadBackend::OriginalClassicStreamedExtractionCandidate,
        WimReadBackend::OriginalClassicStreamedUnicodeCandidate,
        WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate,
        WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate,
        WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate,
        WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate,
        WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate,
        WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate,
        static_cast<WimReadBackend>(255U)};
    for (const auto backend : backends) {
        const auto expected = backend == backends.front()
                                  ? std::string_view("legacy WIM engineering backend is not built")
                              : backend == backends.back() ? std::string_view("unknown WIM read backend")
                                                           : std::string_view("classic WIM candidate is not built");
        require_refused([&] { (void)flitzzip::inspect_wim_with_backend(missing, checkpoint, backend); }, expected);
        require_refused([&] { (void)flitzzip::verify_wim_with_backend(missing, progress, backend); }, expected);
        require_refused([&] { (void)flitzzip::extract_wim_with_backend(missing, output, true, progress, backend); },
                        expected);
        require_refused(
            [&] { (void)flitzzip::extract_wim_in_context_with_backend(missing, context, progress, backend); },
            expected);
    }
    for (const auto format : {ArchiveFormat::Wim, ArchiveFormat::SplitWim}) {
        need(flitzzip::store_candidate_disables_archive_format(format), 104U);
        const auto& info = flitzzip::archive_format_info(format);
        need(!info.can_create && !info.can_extract && !info.bundled_native, 105U);
        const auto support = flitzzip::archive_operation_support(format);
        need(!support.create && !support.extract && !support.verify && !support.inspect &&
                 !support.verify_after_write && !support.extract_member,
             106U);
        need(!flitzzip::archive_supports_inspection(format), 107U);
        need(flitzzip::archive_verifier_for(format) == nullptr, 108U);
        const auto tuning = flitzzip::archive_tuning_support(format);
        need(tuning.create_label.empty() && tuning.extract_label.empty() && !tuning.accepts_compression_level, 109U);
        require_refused([&] { (void)flitzzip::create_archive_as(format, {missing}, output, {}, progress); },
                        kUnavailable);
        require_refused([&] { (void)flitzzip::extract_archive_as(format, missing, output, {}, progress); },
                        kUnavailable);
    }
    need((flitzzip::parse_archive_format_token("wim").value()) == (ArchiveFormat::Wim), 110U);
    need((flitzzip::parse_archive_format_token("swm").value()) == (ArchiveFormat::SplitWim), 111U);
    need(!flitzzip::archive_format_extension_info_for_extension(".wim").can_extract, 112U);
    need(!flitzzip::archive_format_extension_info_for_extension(".swm").can_extract, 113U);
    for (const auto format : {ArchiveFormat::FlitzZip, ArchiveFormat::Zip}) {
        need(!flitzzip::store_candidate_disables_archive_format(format), 114U);
        const auto support = flitzzip::archive_operation_support(format);
        need(support.create && support.extract && support.verify && support.inspect, 115U);
    }
    const flitzzip::ArchiveInspectionOptions inspection{
        .destination = output, .expected_sha256 = std::string(64U, '0'), .overwrite = true};
    for (const auto name : {"sample.wim", "sample.esd", "sample.swm"}) {
        const auto source = root / name;
        write_magic(source);
        const auto expected = std::string_view(name).ends_with(".swm") ? ArchiveFormat::SplitWim : ArchiveFormat::Wim;
        need((flitzzip::detect_archive_format(source)) == (expected), 116U);
        require_refused([&] { (void)flitzzip::inspect_archive(source, inspection, checkpoint); }, kUnavailable);
        require_refused([&] { (void)flitzzip::inspect_archive_if_supported(source, inspection, checkpoint); },
                        kUnavailable);
        need((std::filesystem::file_size(source)) == (8U), 117U);
    }
    need((callbacks) == (0U), 118U);
    need(!std::filesystem::exists(missing) && !std::filesystem::exists(output), 119U);
    need(GetModuleHandleW(L"libwim-15.dll") == nullptr, 120U);
}

}  // namespace

int main() {
    try {
        {
            const auto reservation = flitzzip::reserve_file_publish_target(std::filesystem::temp_directory_path() /
                                                                           "flitz-wim-store-candidate-unavailable");
            run_tests(reservation.directory);
        }
        need(GetModuleHandleW(L"libwim-15.dll") == nullptr, 254U);
        std::cout << "FLITZ_WIM_STORE_CANDIDATE_DISABLED ordinary=4 explicit=52 route=4 "
                     "magic=3 inspection=6 callbacks=0 output=NO legacy_module=ABSENT retail=UNASSESSED\n";
        return 0;
    } catch (const FixtureFailure& failure) {
        std::fprintf(stderr, "FLITZ_WIM_STORE_CANDIDATE_DISABLED HOLD control=%u\n", failure.code);
        return 1;
    } catch (...) {
        std::fputs("FLITZ_WIM_STORE_CANDIDATE_DISABLED HOLD unexpected_exception\n", stderr);
        return 1;
    }
}

// Original standalone, non-installed Windows original-only WIM engineering
// qualification. No GPL header, writer, loader, vendor fixture or user data.
#if !defined(_WIN32) || !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64EC)
#error Original-only WIM engineering test requires Windows x64
#endif
#if !defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) || FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING != 0
#error Original-only WIM engineering test requires the explicit legacy-disabled profile
#endif
#if !defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) || FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE != 1
#error Original-only WIM engineering test requires the original candidate
#endif

#include "core/archive_inspection.hpp"
#include "core/archive_operations.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "wim/wim_adapter.hpp"
#include "wim_cabinet_xpress_fixture.hpp"
#include "wim_streamed_extraction_fixture.hpp"
#include "wim_streamed_unicode_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>

namespace {
namespace w = flitz::research::wim;
namespace u = flitz::research::wim_streamed_unicode_fixture;
namespace fs = std::filesystem;
using Bytes = std::vector<w::Byte>;

#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE
constexpr bool kStoreClassicCandidate = true;
#else
constexpr bool kStoreClassicCandidate = false;
#endif

void need(bool accepted, const char* reason) {
    if (!accepted)
        throw std::runtime_error(reason);
}

void module_absent() {
    // Observation only: this test never opens or requests the legacy module.
    need(GetModuleHandleW(L"libwim-15.dll") == nullptr, "legacy WIM runtime unexpectedly present");
}

void write_fixture(const fs::path& target, w::View bytes) {
    const auto reservation = flitzzip::reserve_file_publish_target(target);
    std::ofstream out(reservation.file, std::ios::binary);
    need(out.good(), "private original fixture open");
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    need(out.good(), "private original fixture write");
    flitzzip::commit_verified_file(reservation, target, false);
}

void write_oversize_fixture(const fs::path& target, w::View prefix) {
    constexpr std::uint64_t limit_plus_one = UINT64_C(33554433);
    need(!prefix.empty() && prefix.size() < limit_plus_one, "fixed oversized fixture prefix");
    const auto reservation = flitzzip::reserve_file_publish_target(target);
    std::ofstream out(reservation.file, std::ios::binary);
    need(out.good(), "private oversized fixture open");
    out.write(reinterpret_cast<const char*>(prefix.data()), static_cast<std::streamsize>(prefix.size()));
    std::array<char, 65536U> zeros{};
    std::uint64_t left = limit_plus_one - prefix.size();
    while (left != 0U) {
        const auto count = static_cast<std::size_t>((std::min)(left, static_cast<std::uint64_t>(zeros.size())));
        out.write(zeros.data(), static_cast<std::streamsize>(count));
        need(out.good(), "bounded oversized fixture write");
        left -= count;
    }
    out.close();
    need(out.good(), "private oversized fixture close");
    flitzzip::commit_verified_file(reservation, target, false);
}

void cold(const fs::path& path, w::View expected) {
    const auto held = flitzzip::pin_source_file(path);
    need(held.size() == expected.size(), "ordinary private cold extent");
    if (expected.empty()) {
        held.require_held_empty_eof();
    } else {
        std::array<w::Byte, 65536U> scratch{};
        std::size_t offset = 0U;
        while (offset < expected.size()) {
            const auto count = (std::min)(scratch.size(), expected.size() - offset);
            auto view = std::span(scratch).first(count);
            need(held.exact_read_at(offset, view) == count && std::ranges::equal(view, expected.subspan(offset, count)),
                 "ordinary private cold content");
            offset += count;
        }
    }
    held.require_held_source_current();
    need(held.refers_to_same_file(path), "ordinary private cold identity");
}

std::uint64_t modified_ticks(const fs::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA value{};
    need(GetFileAttributesExW(flitzzip::windows_api_path(path).c_str(), GetFileExInfoStandard, &value) != 0,
         "ordinary private output timestamp");
    return (static_cast<std::uint64_t>(value.ftLastWriteTime.dwHighDateTime) << 32U) |
           value.ftLastWriteTime.dwLowDateTime;
}

void check_output(const fs::path& root, w::View plain, bool all_empty, bool all_nonempty) {
    const fs::path folder(L"caf\u00e9");
    const auto nested = folder / L"\u65e5\u672c-\U0001f680.txt";
    const fs::path empty_name(L"empty-\u00e9.txt");
    const fs::path repeat_name(L"empty-b.txt");
    const auto regular = all_empty ? w::View{} : plain;
    const auto third = all_nonempty ? plain : w::View{};
    need(fs::is_directory(root / folder), "ordinary restored folder");
    cold(root / nested, regular);
    cold(root / repeat_name, regular);
    cold(root / empty_name, third);
    const auto first = flitzzip::pin_source_file(root / nested);
    const auto second = flitzzip::pin_source_file(root / repeat_name);
    need(!first.refers_to_same_file(root / repeat_name) && !first.refers_to_same_file(root / empty_name) &&
             !second.refers_to_same_file(root / empty_name),
         "distinct ordinary restored file identities");
    for (const auto& path : {folder, nested, empty_name, repeat_name})
        need(modified_ticks(root / path) == UINT64_C(132537600000000000), "ordinary restored timestamp");
    need(std::distance(fs::directory_iterator(root), fs::directory_iterator{}) == 3 &&
             std::distance(fs::directory_iterator(root / folder), fs::directory_iterator{}) == 1,
         "ordinary restored exact roster");
}

void check_inventory(const flitzzip::ArchiveInventory& result, std::size_t archive_bytes, std::uint64_t logical,
                     std::size_t regular, std::size_t third) {
    need(result.archive_bytes == archive_bytes && result.declared_output_bytes == logical &&
             result.checked_member_payloads == 3U && result.members.size() == 4U,
         "ordinary original inventory totals");
    const auto member = [&](std::string_view path, bool directory, std::size_t size) {
        const auto found = std::ranges::find_if(result.members, [path](const auto& row) { return row.path == path; });
        need(found != result.members.end() && found->directory == directory && found->size == size,
             "ordinary original inventory member");
    };
    member(u::kDir, true, 0U);
    member(u::kNested, false, regular);
    member(u::kEmpty, false, third);
    member(u::kRepeat, false, regular);
}

void check_stats(const flitzzip::OperationStats& result, std::size_t archive_bytes, std::uint64_t logical) {
    need(result.input_bytes == archive_bytes && result.output_bytes == logical && result.entries == 4U &&
             !result.gpu_used,
         "ordinary original operation totals");
}

template <class Action> void requires_refusal(Action&& action, std::string_view reason) {
    bool refused = false;
    try {
        action();
    } catch (const flitzzip::ArchiveError& error) {
        need(std::string_view(error.what()).starts_with(reason), "different ordinary engineering refusal");
        refused = true;
    }
    need(refused, "missing ordinary engineering refusal");
    module_absent();
}

void run_tests(const fs::path& root) {
    constexpr auto explicit_inspect = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeCandidate;
    constexpr auto explicit_extract = flitzzip::WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate;
    constexpr auto legacy = flitzzip::WimReadBackend::LegacyEngineeringWimlib;
    const auto verifier = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Wim);
    need(verifier != nullptr, "ordinary product WIM verifier registration");
    const auto support = flitzzip::archive_operation_support(flitzzip::ArchiveFormat::Wim);
    need(support.inspect && support.verify && support.extract && !support.create && !support.extract_member,
         "ordinary product WIM operation roster");
    module_absent();
    std::size_t positives = 0U, refused = 0U;
    const auto positive = [&](const Bytes& bytes, w::View plain, bool all_empty, bool all_nonempty,
                              std::uint64_t logical) {
        module_absent();
        const auto label = std::to_string(positives);
        const auto suffix = kStoreClassicCandidate && positives == 0U ? ".WIM" : ".wim";
        const auto archive = root / ("positive-" + label + suffix);
        const auto direct_out = root / ("direct-" + label);
        const auto generic_out = root / ("generic-" + label);
        const auto explicit_out = root / ("explicit-" + label);
        write_fixture(archive, bytes);
        const auto regular = all_empty ? 0U : plain.size();
        const auto third = all_nonempty ? plain.size() : 0U;
        check_inventory(flitzzip::inspect_wim(archive), bytes.size(), logical, regular, third);
        const auto generic = flitzzip::inspect_archive(archive);
        need(generic.format == flitzzip::ArchiveFormat::Wim, "ordinary product detected WIM");
        if constexpr (kStoreClassicCandidate) {
            const auto& row = flitzzip::archive_format_extension_info_for_path(generic.format, archive);
            need(row.format == generic.format && row.can_extract && !row.can_create,
                 "classic Store candidate WIM path metadata");
        }
        check_inventory(generic.inventory, bytes.size(), logical, regular, third);
        check_inventory(flitzzip::inspect_wim_with_backend(archive, {}, explicit_inspect), bytes.size(), logical,
                        regular, third);
        check_stats(flitzzip::verify_wim(archive), bytes.size(), logical);
        check_stats(verifier(archive, {}, {}), bytes.size(), logical);
        check_stats(flitzzip::verify_wim_with_backend(archive, {}, explicit_inspect), bytes.size(), logical);
        check_stats(flitzzip::extract_wim(archive, direct_out, false), bytes.size(), logical);
        check_stats(flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Wim, archive, generic_out, {}), bytes.size(),
                    logical);
        check_stats(flitzzip::extract_wim_with_backend(archive, explicit_out, false, {}, explicit_extract),
                    bytes.size(), logical);
        for (const auto& output : {direct_out, generic_out, explicit_out})
            check_output(output, plain, all_empty, all_nonempty);
        cold(archive, bytes);
        module_absent();
        ++positives;
    };
    const auto mixed = u::make(u::kTiny, w::Codec::none, u::kTiny);
    positive(mixed, u::kTiny, false, false, 32U);
    positive(u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::metadata_only), u::kTiny, true, false, 0U);
    positive(u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::names_only), u::kTiny, false, true, 48U);
    const auto lzx = flitz::research::wim_streamed_fixture::make_fixture();
    const auto encoded_lzx = flitz::research::wim_streamed_fixture::compressed_record();
    positive(u::make(lzx.plain, w::Codec::lzx, encoded_lzx), lzx.plain, false, false, 131106U);
    const auto xpress_body = flitz::research::wim_cabinet_fixture::independent_expected();
    const auto xpress_archive = flitz::research::wim_cabinet_fixture::independent_archive(xpress_body);
    const auto summary = w::parse(xpress_archive, w::kStreamedClassicIngress);
    const auto resource =
        std::ranges::find_if(summary.entries, [](const auto& entry) { return entry.resource.flags == 4U; });
    need(resource != summary.entries.end() && resource->hash == w::legacy_sha1(xpress_body) &&
             resource->resource.logical == xpress_body.size(),
         "exact maintained native XPRESS role");
    positive(u::make(xpress_body, w::Codec::xpress, w::extent(xpress_archive, resource->resource)), xpress_body, false,
             false, 131672U);

    const Bytes sentinel_bytes{0x6fU, 0x6cU, 0x64U};
    const auto sentinel_root = root / "sentinel";
    flitzzip::create_verified_directories(sentinel_root);
    const auto sentinel = sentinel_root / "keep.txt";
    write_fixture(sentinel, sentinel_bytes);
    const auto held_sentinel = flitzzip::pin_source_file(sentinel);
    const auto preserved = [&] {
        cold(sentinel, sentinel_bytes);
        need(held_sentinel.refers_to_same_file(sentinel) &&
                 std::distance(fs::directory_iterator(sentinel_root), fs::directory_iterator{}) == 1,
             "ordinary refusal preserved exact sentinel");
    };
    const auto absent = root / "not-present.wim";
    std::size_t callbacks = 0U;
    const auto checkpoint = [&] { ++callbacks; };
    const auto progress = [&](const flitzzip::ProgressSnapshot&) { ++callbacks; };
    constexpr std::string_view disabled = "legacy WIM engineering backend is not built";
    requires_refusal([&] { (void)flitzzip::inspect_wim_with_backend(absent, checkpoint, legacy); }, disabled);
    requires_refusal([&] { (void)flitzzip::verify_wim_with_backend(absent, progress, legacy); }, disabled);
    requires_refusal([&] { (void)flitzzip::extract_wim_with_backend(absent, sentinel_root, true, progress, legacy); },
                     disabled);
    need(callbacks == 0U && !fs::exists(absent), "disabled legacy refusal preceded source, output and callback");
    preserved();

    const auto reject_path = [&](const fs::path& archive, std::string_view reason) {
        flitzzip::ArchiveExtractionOptions options;
        options.native.overwrite = true;
        requires_refusal([&] { (void)flitzzip::inspect_wim(archive); }, reason);
        requires_refusal([&] { (void)flitzzip::inspect_archive(archive); }, reason);
        requires_refusal([&] { (void)flitzzip::verify_wim(archive); }, reason);
        requires_refusal([&] { (void)verifier(archive, {}, {}); }, reason);
        requires_refusal([&] { (void)flitzzip::extract_wim(archive, sentinel_root, true); }, reason);
        requires_refusal(
            [&] { (void)flitzzip::extract_archive_as(flitzzip::ArchiveFormat::Wim, archive, sentinel_root, options); },
            reason);
        preserved();
        ++refused;
    };
    const auto rejection = [&](const Bytes& bytes, std::string_view reason) {
        const auto archive = root / ("refused-" + std::to_string(refused) + ".wim");
        write_fixture(archive, bytes);
        reject_path(archive,
                    std::string("classic streamed WIM candidate profile or content refused: ") + std::string(reason));
        cold(archive, bytes);
    };
    // These are deliberate synthetic boundary mutations, not claims about
    // valid legacy multi-image, integrity or solid ESD input.
    auto unknown = mixed;
    w::raw_writer_detail::put(unknown, 12U, 4U, 0x10e00U);
    rejection(unknown, "classic header profile");
    auto integrity = mixed;
    integrity.at(124U) = 1U;
    rejection(integrity, "integrity table held");
    auto corrupt = mixed;
    const auto shape = w::parse(corrupt, w::kStreamedClassicIngress);
    need(shape.entries.size() == 2U && shape.entries[1U].resource.flags == 0U, "fixed raw corrupt-data resource");
    const auto data_at = static_cast<std::size_t>(shape.entries[1U].resource.stored.offset);
    need(data_at < corrupt.size(), "fixed raw corrupt-data offset");
    corrupt.at(data_at) ^= w::Byte{1U};
    rejection(corrupt, "classic stream resource digest mismatch");

    const auto oversized = root / "oversized.wim";
    write_oversize_fixture(oversized, mixed);
    const auto held_oversized = flitzzip::pin_source_file(oversized);
    need(held_oversized.size() == UINT64_C(33554433), "fixed one-byte-above original source cap");
    reject_path(oversized, "classic streamed WIM candidate source extent held");
    held_oversized.require_held_source_current();
    need(held_oversized.refers_to_same_file(oversized), "oversized rejected source identity");
    need(positives == 5U && refused == 4U, "exact ordinary original-only cohort");

    if constexpr (kStoreClassicCandidate) {
        constexpr auto wim = flitzzip::ArchiveFormat::Wim;
        constexpr auto split = flitzzip::ArchiveFormat::SplitWim;
        const auto split_support = flitzzip::archive_operation_support(split);
        need(!flitzzip::store_candidate_disables_archive_format(wim) &&
                 flitzzip::store_candidate_disables_archive_format(split) && !split_support.inspect &&
                 !split_support.create && !split_support.verify && !split_support.extract &&
                 !split_support.extract_member && flitzzip::archive_verifier_for(split) == nullptr &&
                 flitzzip::archive_format_extension_info_for_extension(".wim").can_extract &&
                 !flitzzip::archive_format_extension_info_for_extension(".esd").can_extract &&
                 !flitzzip::archive_format_extension_info_for_extension(".swm").can_extract,
             "classic Store candidate operation and extension roster");
        constexpr std::string_view alias_reason =
            "Original classic Store candidate supports only standalone .wim input";
        std::size_t aliases = 0U;
        for (const auto suffix : {".esd", ".SWM", ".zip", ".wimx"}) {
            const auto archive = root / (std::string("unsupported") + suffix);
            write_fixture(archive, mixed);
            const auto detected = flitzzip::detect_archive_format(archive);
            const auto expected = std::string_view(suffix) == ".SWM" ? split : wim;
            need(detected == expected, "classic Store candidate synthetic alias detection");
            const auto& row = flitzzip::archive_format_extension_info_for_path(detected, archive);
            const auto& explicit_row = flitzzip::archive_format_extension_info_for_path(wim, archive);
            need(!row.can_extract && !row.can_create && !explicit_row.can_extract && !explicit_row.can_create &&
                     row.format == (detected == split ? split : flitzzip::ArchiveFormat::Unknown) &&
                     explicit_row.format == flitzzip::ArchiveFormat::Unknown,
                 "classic Store candidate unsupported alias path metadata");
            flitzzip::ArchiveExtractionOptions options;
            options.native.overwrite = true;
            const auto before = callbacks;
            requires_refusal([&] { (void)flitzzip::inspect_wim(archive, checkpoint); }, alias_reason);
            requires_refusal([&] { (void)flitzzip::inspect_archive(archive, {}, checkpoint); }, alias_reason);
            requires_refusal([&] { (void)flitzzip::verify_wim(archive, progress); }, alias_reason);
            requires_refusal([&] { (void)verifier(archive, {}, progress); }, alias_reason);
            requires_refusal([&] { (void)flitzzip::extract_wim(archive, sentinel_root, true, progress); },
                             alias_reason);
            requires_refusal(
                [&] { (void)flitzzip::extract_archive_as(wim, archive, sentinel_root, options, progress); },
                alias_reason);
            requires_refusal(
                [&] { (void)flitzzip::extract_archive_as(detected, archive, sentinel_root, options, progress); },
                alias_reason);
            need(callbacks == before, "classic Store alias refused before callback");
            preserved();
            cold(archive, mixed);
            ++aliases;
        }
        need(aliases == 4U, "exact classic Store synthetic alias roster");
    }
    module_absent();
}
}  // namespace

int main() {
    try {
        module_absent();
        const auto reservation =
            flitzzip::reserve_file_publish_target(fs::temp_directory_path() / "flitz-wim-original-only-engineering");
        run_tests(reservation.directory);
        module_absent();
        if constexpr (kStoreClassicCandidate) {
            std::puts("FLITZ_WIM_ORIGINAL_STORE_CLASSIC_CANDIDATE state=PASS positive_archives=5 "
                      "ordinary_inspect=5 generic_inspect=5 explicit_inspect=5 ordinary_verify=5 generic_verify=5 "
                      "explicit_verify=5 ordinary_extract=5 generic_extract=5 explicit_extract=5 refused_archives=4 "
                      "ordinary_generic_refusals=24 aliases=4 alias_refusals=28 alias_callbacks=0 alias_metadata=8 "
                      "legacy_disabled_refusals=3 legacy_module=ABSENT parity=NO acl_apply=NO install=NO shipping=NO");
        } else {
            std::puts("FLITZ_WIM_ORIGINAL_ONLY_ENGINEERING state=PASS positive_archives=5 ordinary_inspect=5 "
                      "generic_inspect=5 "
                      "explicit_inspect=5 ordinary_verify=5 generic_verify=5 explicit_verify=5 ordinary_extract=5 "
                      "generic_extract=5 explicit_extract=5 refused_archives=4 ordinary_generic_refusals=24 "
                      "legacy_disabled_refusals=3 legacy_module=ABSENT install=NO shipping=NO");
        }
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

#include "core/archive_operations.hpp"

#include "ar/ar_adapter.hpp"
#include "arc/arc_adapter.hpp"
#include "arj/arj_adapter.hpp"
#include "base64/base64_adapter.hpp"
#include "bzip2/bzip2_adapter.hpp"
#include "bzip2/bzip2_stream.hpp"
#include "cab/cab_adapter.hpp"
#include "core/file_publish.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "core/standalone_stream_verifier.hpp"
#include "cpio/cpio_adapter.hpp"
#include "gzip/gzip_adapter.hpp"
#include "gzip/gzip_stream.hpp"
#include "hqx/hqx_adapter.hpp"
#include "iso/iso_adapter.hpp"
#include "lha/lha_adapter.hpp"
#include "lzip/lzip_adapter.hpp"
#include "lzip/lzip_stream.hpp"
#include "lzma/lzma_adapter.hpp"
#include "macbinary/macbinary_adapter.hpp"
#include "rpm/rpm_adapter.hpp"
#include "sevenzip/sevenzip_adapter.hpp"
#include "tar/tar_adapter.hpp"
#include "uue/uue_adapter.hpp"
#include "wim/wim_adapter.hpp"
#include "xar/xar_adapter.hpp"
#include "xxe/xxe_adapter.hpp"
#include "xz/xz_adapter.hpp"
#include "xz/xz_stream.hpp"
#include "zip/zip_adapter.hpp"
#include "zstd/zstd_adapter.hpp"
#include "zstd/zstd_stream.hpp"

#include <algorithm>
#include <array>

namespace flitzzip {
namespace {

using Path = std::filesystem::path;
using Sources = std::vector<Path>;
using Creator = OperationStats (*)(const Sources&, const Path&, const CompressOptions&, const ProgressCallback&);
using Extractor = OperationStats (*)(const Path&, const Path&, const ArchiveExtractionOptions&,
                                     const ProgressCallback&);
using CompatExtractor = OperationStats (*)(const Path&, const Path&, bool, const ProgressCallback&);
using EncodedExtractor = OperationStats (*)(const Path&, const Path&, bool, const ProgressCallback&,
                                            ArchivePathEncoding);
using CompatVerifier = OperationStats (*)(const Path&, const ProgressCallback&);
using EncodedVerifier = OperationStats (*)(const Path&, ArchivePathEncoding, const ProgressCallback&);

// Private output filenames carry no format suffix. Keep the chosen container
// explicit for the writer and its subsequent readback.
template <ArchiveFormat Format, auto Create>
OperationStats create_container(const Sources& sources, const Path& output, const CompressOptions& options,
                                const ProgressCallback& progress) {
    return Create(Format, sources, output, options, progress);
}

// ZIP has its own verify-before-publication path.
OperationStats create_zip(const Sources& sources, const Path& output, const CompressOptions& options,
                          const ProgressCallback& progress) {
    return compress_zip(sources, output, options.compression_level, progress, options.verify_after_write);
}

// Adapt the shared extraction policies to readers with and without a filename encoding option.
template <CompatExtractor Extract>
OperationStats extract_compat(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                              const ProgressCallback& progress) {
    return Extract(archive, output, options.native.overwrite, progress);
}

// Purpose: Route extraction with the active directory timestamp transaction, if any.
// Inputs: `archive` and `output` select the restore paths. `options` defines publication and `progress` observes it.
// Outputs: Returns the selected adapter's statistics or propagates its failures.
template <auto Extract>
OperationStats extract_context_route(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                                     const ProgressCallback& progress) {
    return Extract(archive, {.directory = output, .overwrite = options.native.overwrite, .staging = options.staging},
                   progress);
}

template <EncodedExtractor Extract>
OperationStats extract_encoded(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                               const ProgressCallback& progress) {
    return Extract(archive, output, options.native.overwrite, progress,
                   options.name_encoding.value_or(ArchivePathEncoding::Utf8));
}

// Purpose: Route extraction with an explicit name encoding and the active directory publication context.
// Inputs: `archive` and `output` select the restore paths. `options` defines publication and name decoding.
// `progress` observes the operation and may cancel.
// Outputs: Returns the selected adapter's statistics or propagates its failures.
template <auto Extract>
OperationStats extract_context_encoded(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                                       const ProgressCallback& progress) {
    return Extract(archive, {.directory = output, .overwrite = options.native.overwrite, .staging = options.staging},
                   progress, options.name_encoding.value_or(ArchivePathEncoding::Utf8));
}

// Purpose: Apply the TAR default only after the registry selects its reader.
// Inputs: Batch extraction options and the detected transport. Outputs: The adapter's completed statistics.
template <ArchiveFormat Format>
OperationStats extract_tar_route(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                                 const ProgressCallback& progress) {
    return extract_tar_in_context(
        Format, archive, {.directory = output, .overwrite = options.native.overwrite, .staging = options.staging},
        progress, options.name_encoding.value_or(kDefaultTarNameEncoding));
}

// A format with two valid interpretations can use an explicit recovery choice.
OperationStats extract_unix_compress(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                                     const ProgressCallback& progress) {
    return extract_unix_compress_with_alignment(archive, output, options.native.overwrite,
                                                options.unix_compress_alignment, progress);
}

// Purpose: Restore native FLZIP members through the active directory publication context.
// Inputs: Source/output paths, native options and borrowed transaction, optional member, and progress observer.
// Outputs: Full or selected native restore statistics; admission, I/O and callback failures propagate.
OperationStats extract_native(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                              const ProgressCallback& progress) {
    const ExtractionDestination destination{
        .directory = output, .overwrite = options.native.overwrite, .staging = options.staging};
    if (options.member) {
        return extract_flzip_member_in_context(archive, destination, *options.member, options.native, progress);
    }
    return extract_flzip_in_context(archive, destination, options.native, progress);
}

// Purpose: Restore all ZIP entries or one exact file through the active publication policy.
// Inputs: `archive` and `output` identify the source and restore root. `options` carries selection and publication.
// Outputs: Returns ZIP adapter statistics or propagates admission and restore failures.
OperationStats extract_zip_route(const Path& archive, const Path& output, const ArchiveExtractionOptions& options,
                                 const ProgressCallback& progress) {
    if (options.member) {
        return extract_zip_member_in_context(
            archive, {.directory = output, .overwrite = options.native.overwrite, .staging = options.staging},
            *options.member, progress);
    }
    return extract_context_route<extract_zip_in_context>(archive, output, options, progress);
}

template <CompatVerifier Verify>
OperationStats verify_compat(const Path& archive, const ArchiveVerificationOptions&, const ProgressCallback& progress) {
    return Verify(archive, progress);
}

template <ArchiveFormat Format>
OperationStats verify_tar_route(const Path& archive, const ArchiveVerificationOptions& options,
                                const ProgressCallback& progress) {
    return verify_tar(archive, Format, progress, options.name_encoding.value_or(kDefaultTarNameEncoding));
}

// Apply the same explicit recovery choice used for extracting a historical .Z stream.
OperationStats verify_unix_compress_route(const Path& archive, const ArchiveVerificationOptions& options,
                                          const ProgressCallback& progress) {
    return verify_unix_compress(archive, options.unix_compress_alignment, progress);
}

OperationStats verify_native(const Path& archive, const ArchiveVerificationOptions& options,
                             const ProgressCallback& progress) {
    return verify_flzip(archive, options.native, progress);
}

template <EncodedVerifier Verify>
OperationStats verify_encoded(const Path& archive, const ArchiveVerificationOptions& options,
                              const ProgressCallback& progress) {
    return Verify(archive, options.name_encoding.value_or(ArchivePathEncoding::Utf8), progress);
}

// Drain the reader's owned windows and complete its existing integrity checks without an output sink.
template <class Reader>
OperationStats verify_stream(const Path& archive, const ArchiveVerificationOptions&, const ProgressCallback& observer) {
    return detail::verify_standalone_stream<Reader>(archive, observer);
}

struct ArchiveRoute {
    ArchiveFormat format;
    std::string_view label;
    Extractor extract;
    Creator create = nullptr;
    bool accepts_compression_level = false;
    std::string_view create_label{};
    bool verify_after_write = false;
    ArchiveVerifier verify = nullptr;
    bool extract_member = false;
};

constexpr auto kArchiveRoutes = std::to_array<ArchiveRoute>({
    {.format = ArchiveFormat::FlitzZip,
     .label = {},
     .extract = extract_native,
     .create = compress_flzip,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_native,
     .extract_member = true},
    {.format = ArchiveFormat::Zip,
     .label = "ZIP/ZIPX",
     .extract = extract_zip_route,
     .create = create_zip,
     .accepts_compression_level = true,
     .create_label = "ZIP",
     .verify_after_write = true,
     .verify = verify_compat<verify_zip>,
     .extract_member = true},
    {.format = ArchiveFormat::Zipx,
     .label = "ZIP/ZIPX",
     .extract = extract_zip_route,
     .verify = verify_compat<verify_zip>,
     .extract_member = true},
    {.format = ArchiveFormat::SevenZip,
     .label = "7z",
     .extract = extract_context_route<extract_7z_in_context>,
     .verify = verify_compat<verify_7z>},
    {.format = ArchiveFormat::Tar,
     .label = "TAR",
     .extract = extract_tar_route<ArchiveFormat::Tar>,
     .create = create_container<ArchiveFormat::Tar, create_tar_as>,
     .verify_after_write = true,
     .verify = verify_tar_route<ArchiveFormat::Tar>},
    {.format = ArchiveFormat::TarGzip,
     .label = "TAR.GZ",
     .extract = extract_tar_route<ArchiveFormat::TarGzip>,
     .create = create_container<ArchiveFormat::TarGzip, create_tar_as>,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_tar_route<ArchiveFormat::TarGzip>},
    {.format = ArchiveFormat::TarBzip2,
     .label = "TAR.BZ2",
     .extract = extract_tar_route<ArchiveFormat::TarBzip2>,
     .create = create_container<ArchiveFormat::TarBzip2, create_tar_as>,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_tar_route<ArchiveFormat::TarBzip2>},
    {.format = ArchiveFormat::TarXz,
     .label = "TAR.XZ",
     .extract = extract_tar_route<ArchiveFormat::TarXz>,
     .verify = verify_tar_route<ArchiveFormat::TarXz>},
    {.format = ArchiveFormat::TarLzip,
     .label = "TAR.LZ",
     .extract = extract_tar_route<ArchiveFormat::TarLzip>,
     .verify = verify_tar_route<ArchiveFormat::TarLzip>},
    {.format = ArchiveFormat::TarZstd,
     .label = "TAR.ZST",
     .extract = extract_tar_route<ArchiveFormat::TarZstd>,
     .create = create_container<ArchiveFormat::TarZstd, create_tar_as>,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_tar_route<ArchiveFormat::TarZstd>},
    {.format = ArchiveFormat::Gzip,
     .label = "Gzip",
     .extract = extract_compat<extract_gzip_file>,
     .create = create_gzip_archive,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_stream<GzipInputStream>},
    {.format = ArchiveFormat::Bzip2,
     .label = "Bzip2",
     .extract = extract_compat<extract_bzip2_file>,
     .create = create_bzip2_archive,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_stream<Bzip2InputStream>},
    {.format = ArchiveFormat::Xz,
     .label = "XZ",
     .extract = extract_compat<extract_xz_file>,
     .verify = verify_stream<XzInputStream>},
    {.format = ArchiveFormat::Lzma,
     .label = "LZMA",
     .extract = extract_compat<extract_lzma_file>,
     .verify = verify_compat<verify_lzma_file>},
    {.format = ArchiveFormat::Lzip,
     .label = "lzip",
     .extract = extract_compat<extract_lzip_file>,
     .verify = verify_stream<LzipInputStream>},
    {.format = ArchiveFormat::Zstd,
     .label = "Zstandard",
     .extract = extract_compat<extract_zstd_file>,
     .create = create_zstd_archive,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_stream<ZstdInputStream>},
    {.format = ArchiveFormat::UnixCompress,
     .label = "Unix Compress",
     .extract = extract_unix_compress,
     .create = create_unix_compress_archive,
     .verify_after_write = true,
     .verify = verify_unix_compress_route},
    {ArchiveFormat::Base64, "Base64", extract_compat<extract_base64_file>},
    {ArchiveFormat::Hqx, "HQX", extract_compat<extract_hqx_file>},
    {ArchiveFormat::MacBinary, "MacBinary", extract_compat<extract_macbinary_file>},
    {ArchiveFormat::Xxe, "XXE", extract_compat<extract_xxe_file>},
    {ArchiveFormat::Uue, "UUE", extract_compat<extract_uue_file>},
    {.format = ArchiveFormat::Cab,
     .label = "CAB",
     .extract = extract_context_route<extract_cab_in_context>,
     .verify = verify_compat<verify_cab>},
    {.format = ArchiveFormat::Iso,
     .label = "ISO",
     .extract = extract_context_route<extract_iso_in_context>,
     .verify = verify_compat<verify_iso>},
    {.format = ArchiveFormat::Cpio,
     .label = "CPIO",
     .extract = extract_context_encoded<extract_cpio_in_context>,
     .create = create_container<ArchiveFormat::Cpio, create_cpio_as>,
     .verify_after_write = true,
     .verify = verify_encoded<verify_cpio>},
    {.format = ArchiveFormat::CpioGzip,
     .label = "CPIO.GZ",
     .extract = extract_context_encoded<extract_cpio_gzip_in_context>,
     .create = create_container<ArchiveFormat::CpioGzip, create_cpio_as>,
     .accepts_compression_level = true,
     .verify_after_write = true,
     .verify = verify_encoded<verify_cpio_gzip>},
    {.format = ArchiveFormat::Ar,
     .label = "AR/DEB",
     .extract = extract_encoded<extract_ar>,
     .create = create_ar_archive,
     .create_label = "AR",
     .verify_after_write = true,
     .verify = verify_encoded<verify_ar>},
    {.format = ArchiveFormat::Deb,
     .label = "AR/DEB",
     .extract = extract_encoded<extract_ar>,
     .verify = verify_encoded<verify_ar>},
    {.format = ArchiveFormat::Arj,
     .label = "ARJ",
     .extract = extract_context_route<extract_arj_in_context>,
     .verify = verify_compat<verify_arj>},
    {.format = ArchiveFormat::Arc,
     .label = "ARC",
     .extract = extract_compat<extract_arc>,
     .verify = verify_compat<verify_arc>},
    {.format = ArchiveFormat::Rpm,
     .label = "RPM",
     .extract = extract_context_encoded<extract_rpm_in_context>,
     .verify = verify_encoded<verify_rpm>},
    {.format = ArchiveFormat::Lha,
     .label = "LHA",
     .extract = extract_context_route<extract_lha_in_context>,
     .verify = verify_compat<verify_lha>},
    {.format = ArchiveFormat::Wim,
     .label = "WIM",
     .extract = extract_context_route<extract_wim_in_context>,
     .verify = verify_compat<verify_wim>},
    {.format = ArchiveFormat::Xar,
     .label = "XAR",
     .extract = extract_context_route<extract_xar_in_context>,
     .verify = verify_compat<verify_xar>},
});

// Resolve a concrete format or leave unsupported and synthetic format tokens unrouted.
const ArchiveRoute* route_for(ArchiveFormat format) {
    if (store_candidate_disables_archive_format(format))
        return nullptr;
    const auto match = std::ranges::find(kArchiveRoutes, format, &ArchiveRoute::format);
    return match == kArchiveRoutes.end() ? nullptr : &*match;
}

}  // namespace

ArchiveTuningSupport archive_tuning_support(ArchiveFormat format) {
    const auto* route = route_for(format);
    if (!route) {
        return {};
    }
    auto label = route->create_label;
    if (label.empty() && route->create) {
        label = route->label;
    }
    return {.create_label = label,
            .extract_label = route->label,
            .accepts_compression_level = route->accepts_compression_level};
}

ArchiveOperationSupport archive_operation_support(ArchiveFormat format) {
    const auto* route = route_for(format);
    return {.inspect = archive_supports_inspection(format),
            .verify = route && route->verify,
            .verify_after_write = route && route->verify_after_write,
            .create = route && route->create,
            .extract = route && route->extract,
            .extract_member = route && route->extract_member};
}

ArchiveVerifier archive_verifier_for(ArchiveFormat format) {
    const auto* route = route_for(format);
    return route ? route->verify : nullptr;
}

OperationStats create_archive_as(ArchiveFormat format, const Sources& sources, const Path& output,
                                 const CompressOptions& options, const ProgressCallback& progress) {
    require_store_candidate_archive_format_available(format);
    if (options.history && format != ArchiveFormat::FlitzZip) {
        throw ArchiveError("CPU history mode is available only for native FLZIP creation");
    }
    if (options.compact_index && format != ArchiveFormat::FlitzZip) {
        throw ArchiveError("compact index is available only for native FLZIP creation");
    }
    if (options.pack_small_files && format != ArchiveFormat::FlitzZip) {
        throw ArchiveError("CPU packed mode is available only for native FLZIP creation");
    }
    if (native_mode_uses_cpu_lzma2(options.compression_mode) && format != ArchiveFormat::FlitzZip) {
        throw ArchiveError(native_mode_uses_cpu_ppmd(options.compression_mode)
                               ? "CPU density mode is available only for native FLZIP creation"
                               : "CPU portfolio mode is available only for native FLZIP creation");
    }
    if ((native_mode_uses_cpu_maximum(options.compression_mode) ||
         native_mode_uses_cpu_structured(options.compression_mode)) &&
        format != ArchiveFormat::FlitzZip) {
        throw ArchiveError(native_mode_uses_cpu_structured(options.compression_mode)
                               ? "CPU structured mode is available only for native FLZIP creation"
                               : "CPU maximum mode is available only for native FLZIP creation");
    }
    if ((options.deduplicate || options.deduplication_cache_bytes != 0U || options.deduplicate_streaming) &&
        format != ArchiveFormat::FlitzZip) {
        throw ArchiveError("deduplication is supported only for native FLZIP compression");
    }
    if (options.deduplication_cache_bytes != 0U && !options.deduplicate) {
        throw ArchiveError("deduplication cache requires --deduplicate");
    }
    if (options.deduplicate_streaming && !options.deduplicate) {
        throw ArchiveError("streaming deduplication requires --deduplicate");
    }
    const auto* route = route_for(format);
    if (options.verify_after_write && (!route || !route->verify_after_write)) {
        throw ArchiveError(
            "verify-after-write requires a format marked can_verify_after_write=true in formats --operations");
    }
    if (route && route->create) {
        return route->create(sources, output, options, progress);
    }
    throw ArchiveError(std::string("archive format recognized but not implemented for compression: ") +
                       archive_format_info(format).key);
}

OperationStats extract_archive_as(ArchiveFormat format, const Path& archive, const Path& destination,
                                  const ArchiveExtractionOptions& options, const ProgressCallback& progress) {
    require_store_candidate_archive_path_available(format, archive);
    if (format == ArchiveFormat::Unknown) {
        throw ArchiveError("unable to detect archive format: " + path_diagnostic_utf8(archive));
    }
    const auto* route = route_for(format);
    if (options.member && (!route || !route->extract_member)) {
        throw ArchiveError(std::string("member selection is unavailable for ") + archive_format_info(format).key);
    }
    if (route) {
        return route->extract(archive, destination, options, progress);
    }
    throw ArchiveError(std::string("archive format recognized but not implemented for extraction: ") +
                       archive_format_info(format).key);
}

}  // namespace flitzzip

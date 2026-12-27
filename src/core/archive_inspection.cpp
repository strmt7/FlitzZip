#include "core/archive_inspection.hpp"

#include "ar/ar_adapter.hpp"
#include "cab/cab_adapter.hpp"
#include "core/archive.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/integrity.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "cpio/cpio_adapter.hpp"
#include "iso/iso_adapter.hpp"
#include "rpm/rpm_adapter.hpp"
#include "sevenzip/sevenzip_adapter.hpp"
#include "tar/tar_adapter.hpp"
#include "wim/wim_adapter.hpp"
#include "xar/xar_adapter.hpp"
#include "zip/zip_adapter.hpp"

#include <utility>

namespace flitzzip {
namespace {

enum class InventoryReader { None, FlitzZip, Zip, Tar, Xar, Cpio, Ar, SevenZip, Iso, Rpm, Cab, Wim };

InventoryReader inventory_reader_for(ArchiveFormat format) noexcept {
    if (store_candidate_disables_archive_format(format))
        return InventoryReader::None;
    switch (format) {
    case ArchiveFormat::FlitzZip:
        return InventoryReader::FlitzZip;
    case ArchiveFormat::Zip:
    case ArchiveFormat::Zipx:
        return InventoryReader::Zip;
    case ArchiveFormat::Tar:
    case ArchiveFormat::TarGzip:
    case ArchiveFormat::TarBzip2:
    case ArchiveFormat::TarXz:
    case ArchiveFormat::TarLzip:
    case ArchiveFormat::TarZstd:
        return InventoryReader::Tar;
    case ArchiveFormat::Xar:
        return InventoryReader::Xar;
    case ArchiveFormat::Cpio:
    case ArchiveFormat::CpioGzip:
        return InventoryReader::Cpio;
    case ArchiveFormat::Ar:
    case ArchiveFormat::Deb:
        return InventoryReader::Ar;
    case ArchiveFormat::SevenZip:
        return InventoryReader::SevenZip;
    case ArchiveFormat::Iso:
        return InventoryReader::Iso;
    case ArchiveFormat::Rpm:
        return InventoryReader::Rpm;
    case ArchiveFormat::Cab:
        return InventoryReader::Cab;
    case ArchiveFormat::Wim:
        return InventoryReader::Wim;
    default:
        return InventoryReader::None;
    }
}

// Read the admitted inventory while the caller retains the pin used for detection.
ArchiveInventory read_archive_inventory(const std::filesystem::path& path, ArchiveFormat format,
                                        std::optional<ArchivePathEncoding> encoding,
                                        const ProgressCheckpoint& checkpoint) {
    switch (inventory_reader_for(format)) {
    case InventoryReader::FlitzZip:
        return inspect_flzip(path, checkpoint);
    case InventoryReader::Zip:
        return inspect_zip(path, checkpoint);
    case InventoryReader::Tar:
        return inspect_tar(path, format, checkpoint, encoding.value_or(kDefaultTarNameEncoding));
    case InventoryReader::Xar:
        return inspect_xar(path, checkpoint);
    case InventoryReader::Cpio:
        return inspect_cpio(path, format == ArchiveFormat::CpioGzip, encoding.value_or(ArchivePathEncoding::Utf8),
                            checkpoint);
    case InventoryReader::Ar:
        return inspect_ar(path, encoding.value_or(ArchivePathEncoding::Utf8), checkpoint);
    case InventoryReader::SevenZip:
        return inspect_7z(path, checkpoint);
    case InventoryReader::Iso:
        return inspect_iso(path, checkpoint);
    case InventoryReader::Rpm:
        return inspect_rpm(path, encoding.value_or(ArchivePathEncoding::Utf8), checkpoint);
    case InventoryReader::Cab:
        return inspect_cab(path, checkpoint);
    case InventoryReader::Wim:
        return inspect_wim(path, checkpoint);
    case InventoryReader::None:
        break;
    }
    throw ArchiveError("archive inspection is currently supported only for formats marked can_inspect=true in "
                       "formats --operations");
}

DestinationStatus inspect_target(PathObject object, bool directory) {
    switch (object) {
    case PathObject::Missing:
        return DestinationStatus::Available;
    case PathObject::Directory:
        return directory ? DestinationStatus::ExistingDirectory : DestinationStatus::ConflictingType;
    case PathObject::File:
        return directory ? DestinationStatus::ConflictingType : DestinationStatus::ExistingFile;
    case PathObject::ReparsePoint:
        return DestinationStatus::ReparsePoint;
    case PathObject::Other:
        return DestinationStatus::ConflictingType;
    }
    throw ArchiveError("unknown destination object kind");
}

// `base` is an observed directory, and `relative` uses validated components. Stop before a linked or blocked parent.
DestinationStatus inspect_relative_target(std::filesystem::path base, const std::filesystem::path& relative,
                                          bool directory, const ProgressCheckpoint& checkpoint) {
    for (const auto& component : relative.parent_path()) {
        base /= component;
        invoke_archive_checkpoint(checkpoint);
        const auto object = inspect_path_object(base);
        if (object == PathObject::Missing) {
            return DestinationStatus::Available;
        }
        if (object == PathObject::ReparsePoint) {
            return DestinationStatus::ReparsePoint;
        }
        if (object != PathObject::Directory) {
            return DestinationStatus::BlockedParent;
        }
    }
    if (!relative.filename().empty()) {
        base /= relative.filename();
    }
    invoke_archive_checkpoint(checkpoint);
    return inspect_target(inspect_path_object(base), directory);
}

}  // namespace

bool archive_supports_inspection(ArchiveFormat format) noexcept {
    return inventory_reader_for(format) != InventoryReader::None;
}

ArchiveDestinationPlan plan_archive_destination(const ArchiveInventory& inventory,
                                                const std::filesystem::path& destination,
                                                const ProgressCheckpoint& checkpoint, bool overwrite,
                                                const PinnedSourceFile* source) {
    if (destination.empty()) {
        throw ArchiveError("inspect requires a nonempty destination path");
    }
#ifdef _WIN32
    const auto absolute = windows_regular_path(std::filesystem::path(windows_api_path(destination)));
#else
    const auto absolute = std::filesystem::absolute(destination).lexically_normal();
#endif
    const auto volume_root = absolute.root_path();
    invoke_archive_checkpoint(checkpoint);
    if (inspect_path_object(volume_root) != PathObject::Directory) {
        throw ArchiveError("cannot inspect destination volume root: " + path_diagnostic_utf8(volume_root));
    }
    ArchiveDestinationPlan plan;
    if (overwrite) {
        plan.replacement_members = 0;
    }
    const auto relative_root = absolute.relative_path();
    const auto root_target = relative_root.has_filename() ? relative_root : relative_root.parent_path();
    plan.root = inspect_relative_target(volume_root, root_target, true, checkpoint);
    plan.members.reserve(inventory.members.size());
    for (const auto& member : inventory.members) {
        invoke_archive_checkpoint(checkpoint);
        auto status = plan.root;
        if (status == DestinationStatus::ExistingDirectory) {
            const auto key = normalize_archive_path_key(member.path);
            const auto relative = std::filesystem::path(std::u8string(key.begin(), key.end()));
            status = inspect_relative_target(absolute, relative, member.directory, checkpoint);
            if (overwrite && status == DestinationStatus::ExistingFile) {
                status = source && source->refers_to_same_file(absolute / relative)
                             ? DestinationStatus::SourceArchive
                             : DestinationStatus::ReplaceExistingFile;
            }
        } else if (status == DestinationStatus::ConflictingType) {
            status = DestinationStatus::BlockedParent;
        }
        if (status == DestinationStatus::ReplaceExistingFile) {
            ++*plan.replacement_members;
        } else if (status != DestinationStatus::Available && status != DestinationStatus::ExistingDirectory) {
            ++plan.blocked_members;
        }
        plan.members.push_back(status);
    }
    return plan;
}

namespace {

enum class InspectionRequirement { ListMembers, AllowUnlisted };

// Purpose: Use one source session for format selection, optional digest and destination inspection.
// Inputs: The source, caller policies and synchronous checkpoint. Outputs: The inventory or an admitted unlisted case.
std::optional<ArchiveInspection> inspect_archive_with_requirement(const std::filesystem::path& archive_path,
                                                                  const ArchiveInspectionOptions& options,
                                                                  const ProgressCheckpoint& checkpoint,
                                                                  InspectionRequirement requirement) {
    if (options.overwrite && !options.destination) {
        throw ArchiveError("inspect --overwrite requires --output");
    }
    const auto expected =
        options.expected_sha256 ? std::optional(normalize_expected_sha256(*options.expected_sha256)) : std::nullopt;
    const auto source = pin_source_file(archive_path);
#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
    const auto format = detect_archive_format(source.path());
    require_store_candidate_archive_path_available(format, source.path());
    invoke_archive_checkpoint(checkpoint);
#else
    invoke_archive_checkpoint(checkpoint);
    const auto format = detect_archive_format(source.path());
#endif
    if (requirement == InspectionRequirement::AllowUnlisted && !archive_supports_inspection(format)) {
        return std::nullopt;
    }
    if (format == ArchiveFormat::Unknown) {
        throw ArchiveError("unable to detect archive format: " + path_diagnostic_utf8(source.path()));
    }
    auto name_encoding = options.name_encoding;
    if (name_encoding && !archive_format_info(format).supports_name_encoding) {
        if (requirement == InspectionRequirement::ListMembers) {
            throw ArchiveError("--name-encoding is supported only for formats with selectable member name encoding");
        }
        name_encoding.reset();
    }
    std::optional<std::string> source_sha256;
    if (expected && archive_supports_inspection(format)) {
        source_sha256 = require_matching_sha256(source.path(), *expected, checkpoint).hex_digest;
    }
    auto inventory = read_archive_inventory(source.path(), format, name_encoding, checkpoint);
    auto plan = options.destination ? std::optional(plan_archive_destination(inventory, *options.destination,
                                                                             checkpoint, options.overwrite, &source))
                                    : std::nullopt;
    invoke_archive_checkpoint(checkpoint);
    return ArchiveInspection{.format = format,
                             .inventory = std::move(inventory),
                             .destination = std::move(plan),
                             .source_sha256 = std::move(source_sha256)};
}

}  // namespace

ArchiveInspection inspect_archive(const std::filesystem::path& archive_path, const ArchiveInspectionOptions& options,
                                  const ProgressCheckpoint& checkpoint) {
    return *inspect_archive_with_requirement(archive_path, options, checkpoint, InspectionRequirement::ListMembers);
}

std::optional<ArchiveInspection> inspect_archive_if_supported(const std::filesystem::path& archive_path,
                                                              const ArchiveInspectionOptions& options,
                                                              const ProgressCheckpoint& checkpoint) {
    return inspect_archive_with_requirement(archive_path, options, checkpoint, InspectionRequirement::AllowUnlisted);
}

}  // namespace flitzzip

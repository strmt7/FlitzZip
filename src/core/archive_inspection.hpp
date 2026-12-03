#pragma once

#include "core/archive_format.hpp"
#include "core/path_safety.hpp"
#include "core/progress.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace flitzzip {

class PinnedSourceFile;

struct ArchiveMemberInfo {
    std::string path;
    bool directory = false;
    std::uint64_t size = 0;
};

struct FlzipBlockMethodCount {
    std::uint8_t id;
    std::uint32_t blocks;
};

// Only the admitted native index supplies these values. Counts include top-level descriptors
// across all entries, in ascending physical method ID order.
struct FlzipWireInfo {
    std::uint32_t wire_version = 0;
    std::vector<FlzipBlockMethodCount> block_methods;
};

// Metadata admitted by the selected reader. Paths are normalized UTF-8 extraction keys in reader order.
struct ArchiveInventory {
    std::uint64_t archive_bytes = 0;
    std::uint64_t declared_output_bytes = 0;
    bool compression_stream_validated = false;
    std::uint64_t checked_member_payloads = 0;
    std::vector<ArchiveMemberInfo> members;
    std::optional<FlzipWireInfo> flzip;
};

enum class DestinationStatus {
    Available,
    ExistingDirectory,
    ExistingFile,
    ConflictingType,
    BlockedParent,
    ReparsePoint,
    ReplaceExistingFile,
    SourceArchive
};

struct ArchiveDestinationPlan {
    DestinationStatus root = DestinationStatus::Available;
    std::vector<DestinationStatus> members;
    std::size_t blocked_members = 0;
    // Present when the caller requests a preview of the explicit overwrite policy.
    std::optional<std::size_t> replacement_members;

    [[nodiscard]] bool has_conflicts() const noexcept {
        return blocked_members != 0 ||
               (root != DestinationStatus::Available && root != DestinationStatus::ExistingDirectory);
    }
};

// Describe current target paths for an admitted inventory. Explicit overwrite marks regular-file replacements and
// protects a borrowed source session, including its aliases. No files are created. Inaccessible paths fail the check.
ArchiveDestinationPlan plan_archive_destination(const ArchiveInventory& inventory,
                                                const std::filesystem::path& destination,
                                                const ProgressCheckpoint& checkpoint = {}, bool overwrite = false,
                                                const PinnedSourceFile* source = nullptr);

struct ArchiveInspection {
    ArchiveFormat format = ArchiveFormat::Unknown;
    ArchiveInventory inventory;
    std::optional<ArchiveDestinationPlan> destination;
    std::optional<std::string> source_sha256;
};

struct ArchiveInspectionOptions {
    std::optional<std::filesystem::path> destination;
    std::optional<ArchivePathEncoding> name_encoding;
    std::optional<std::string> expected_sha256;
    bool overwrite = false;
};

// Test whether a concrete archive format has an inventory reader without opening a file.
bool archive_supports_inspection(ArchiveFormat format) noexcept;

// Select an inventory reader and optionally check destination occupancy while retaining the same pinned source.
// The synchronous checkpoint can interrupt work before a result is returned. The operation creates no output.
// Explicit filename encoding applies only to admitted formats with unmarked names. An absent selection uses the
// format's existing default. An expected source digest applies to the same pinned file and is checked before inventory
// admission. Overwrite requires a destination and adjusts the preview without performing any replacements.
ArchiveInspection inspect_archive(const std::filesystem::path& archive_path,
                                  const ArchiveInspectionOptions& options = {},
                                  const ProgressCheckpoint& checkpoint = {});

// Allow batch preview to report a pinned source whose format has no inventory reader. Apply an explicit name
// override only when the detected format supports it. A failure opening or inspecting the source still propagates.
std::optional<ArchiveInspection> inspect_archive_if_supported(const std::filesystem::path& archive_path,
                                                              const ArchiveInspectionOptions& options,
                                                              const ProgressCheckpoint& checkpoint = {});

}  // namespace flitzzip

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

struct FlzipHistoryInfo {
    std::uint32_t units = 0U;
    std::uint32_t slabs = 0U;
    std::uint32_t prefix_units = 0U;
    std::uint32_t depth_two_units = 0U;
    std::uint32_t duplicate_members = 0U;
};

// Only the admitted native index supplies these values. Counts include top-level descriptors
// across all entries, in ascending physical method ID order.
struct FlzipWireInfo {
    std::uint32_t wire_version = 0;
    std::vector<FlzipBlockMethodCount> block_methods;
    std::uint32_t packed_members = 0U;
    std::uint32_t packed_groups = 0U;
    std::uint32_t decoded_index_bytes = 0U;
    std::uint64_t stored_index_bytes = 0U;
    bool compact_index_lanes = false;
    std::optional<FlzipHistoryInfo> history;
};

// Metadata admitted by the selected reader. Paths are normalized UTF-8 extraction keys in reader order.
struct ArchiveInventory {
    std::uint64_t archive_bytes = 0;
    std::uint64_t declared_output_bytes = 0;
    bool compression_stream_validated = false;
    std::uint64_t checked_member_payloads = 0;
    std::vector<ArchiveMemberInfo> members{};
    std::optional<FlzipWireInfo> flzip{};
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

// Purpose: Preview destination occupancy for an admitted inventory.
// Inputs: `inventory` supplies normalized member paths and `destination` is a nonempty directory path. `overwrite`
// allows eligible regular-file replacements. Optional `source` and `checkpoint` are borrowed for this call.
// Outputs: Returns the root status and one decision per member in inventory order without writing output.
// An eligible target referring to the borrowed source is blocked. Inaccessible paths and cancellations throw.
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

// Purpose: Check inventory-reader support.
// Inputs: `format` is the archive format to query.
// Outputs: Returns the built-in capability without opening a file.
bool archive_supports_inspection(ArchiveFormat format) noexcept;

// Purpose: Read an inventory and optionally preview the restore destination from the same pinned source.
// Inputs: `archive_path` names the input. `options` can supply a 64-digit expected SHA-256, filename encoding for
// eligible formats, and a destination. Previewing overwrite requires a destination. `checkpoint` may cancel the call.
// Outputs: Returns the format, inventory, and requested digest and destination results without writing output.
// Source admission, unsupported options, a failed digest comparison, and reader failures throw.
ArchiveInspection inspect_archive(const std::filesystem::path& archive_path,
                                  const ArchiveInspectionOptions& options = {},
                                  const ProgressCheckpoint& checkpoint = {});

// Purpose: Preview one item in a batch that can contain archives without inventory support.
// Inputs: `archive_path`, `options`, and `checkpoint` follow `inspect_archive`. An explicit encoding is used only
// when the detected format supports it. The expected digest is checked when an inventory reader is selected.
// Outputs: Returns an inspection or an empty result when the detected format has no reader. A failure opening,
// verifying, or inspecting an admitted source still propagates.
std::optional<ArchiveInspection> inspect_archive_if_supported(const std::filesystem::path& archive_path,
                                                              const ArchiveInspectionOptions& options,
                                                              const ProgressCheckpoint& checkpoint = {});

}  // namespace flitzzip

#pragma once

#include "core/archive_stream_progress.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace flitzzip::wim_detail {

// Provider-neutral metadata for the existing verified staging/publication path.
// No provider API handle, pointer, native file action or resource decoder enters.
struct WimEntry {
    std::uint32_t image = 0;
    std::string source_path;
    std::string output_path;
    bool directory = false;
    std::uint64_t size = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct WimMetadata {
    std::vector<WimEntry> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
    std::uint32_t image_count = 0;
};

struct EntryKindFacts {
    bool unsupported_attributes;
    bool directory;
    std::uint64_t link_count;
    std::uint64_t named_stream_count;
};

struct DefaultStreamFacts {
    bool named;
    bool missing;
};

inline std::uint64_t checked_add_wim_bytes(std::uint64_t total, std::uint64_t size) {
    if (size > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError("WIM uncompressed payload byte count overflows");
    }
    total += size;
    if (total > kMaxPipelineMemoryBytes) {
        throw ArchiveError("WIM uncompressed payload exceeds FlitzZip resource limit");
    }
    return total;
}

inline std::string normalized_wim_source_path(std::string raw) {
    if (raw.size() >= 2U && (raw[0] == '/' || raw[0] == '\\') && (raw[1] == '/' || raw[1] == '\\')) {
        throw SecurityError("WIM entry uses a UNC-like path");
    }
    if (!raw.empty() && (raw.front() == '/' || raw.front() == '\\')) {
        raw.erase(raw.begin());
    }
    std::ranges::replace(raw, '\\', '/');
    return normalize_archive_path_key(raw);
}

inline std::string wim_output_path(std::uint32_t image, const std::string& source_path, bool multi_image) {
    if (!multi_image) {
        return source_path;
    }
    const auto prefix = "image-" + std::to_string(image) + "/";
    if (source_path.size() > kMaxArchivePathBytes - prefix.size()) {
        throw ArchiveError("WIM output path exceeds FlitzZip path length limit");
    }
    return prefix + source_path;
}

// Purpose: Validate only the complete selected WIM output roster before filesystem materialization.
// Inputs: The provider-neutral metadata already owns every normalized UTF-8 output path; checkpoint may cancel.
// Outputs: Rejects ambiguous leading-space materialization aliases without altering logical inspection names.
inline void validate_wim_materialization_paths(const WimMetadata& metadata, const ProgressCheckpoint& checkpoint) {
    if (metadata.entries.size() > kMaxArchiveEntries) {
        throw SecurityError("archive materialization path count exceeds FlitzZip resource limits");
    }
    std::vector<ArchiveMaterializationPath> materialization_paths;
    materialization_paths.reserve(metadata.entries.size());
    for (const auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        materialization_paths.push_back({.path = entry.output_path, .encoding = ArchivePathEncoding::Utf8});
    }
    validate_archive_materialization_paths(materialization_paths);
}

// Provider facts must represent the exact current entry. The four synchronous
// callbacks are not retained. The default stream is never observed for a
// directory or rejected unsupported entry; path and time are requested only
// after their preceding admission checks. As previously, an exception aborts
// the whole scanner; partially accumulated private metadata is not published.
template <typename ReadFile, typename ReadPath, typename ReadSize, typename ReadTime>
void record_wim_entry(WimMetadata& metadata, std::vector<ArchivePathValidationEntry>& validation_entries,
                      std::uint32_t image, bool multi_image, std::uint64_t depth, EntryKindFacts kind,
                      ReadFile&& read_file, ReadPath&& read_path, ReadSize&& read_size, ReadTime&& read_time) {
    if (depth == 0U) {
        return;
    }
    if (metadata.image_count == 0U || metadata.image_count > 64U || image == 0U || image > metadata.image_count ||
        multi_image != (metadata.image_count > 1U)) {
        throw ArchiveError("WIM scanner image context is invalid");
    }
    if (metadata.entries.size() >= kMaxArchiveEntries) {
        throw ArchiveError("WIM entry count exceeds FlitzZip resource limit");
    }
    if (depth > kMaxArchivePathComponents) {
        throw ArchiveError("WIM entry depth exceeds FlitzZip resource limit");
    }
    if (kind.unsupported_attributes) {
        throw SecurityError("WIM entry uses unsupported Windows file attributes");
    }
    if (kind.link_count > 1U) {
        throw SecurityError("WIM hard links are not supported");
    }
    if (kind.named_stream_count != 0U) {
        throw SecurityError("WIM alternate data streams are not supported");
    }
    DefaultStreamFacts file{};
    if (!kind.directory) {
        file = read_file();
        if (file.named) {
            throw SecurityError("WIM regular file has an unexpected named default stream");
        }
        if (file.missing) {
            throw ArchiveError("WIM file payload resource is missing");
        }
    }
    const auto source_path = normalized_wim_source_path(read_path());
    const auto output_path = wim_output_path(image, source_path, multi_image);
    metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
        metadata.path_metadata_bytes, static_cast<std::uint64_t>(source_path.size()) * 2U,
        "WIM retained source path metadata");
    metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
        metadata.path_metadata_bytes, static_cast<std::uint64_t>(output_path.size()) * 2U,
        "WIM retained output path metadata");
    const std::uint64_t size = kind.directory ? 0U : read_size();
    if (!kind.directory) {
        metadata.total_file_bytes = checked_add_wim_bytes(metadata.total_file_bytes, size);
    }
    metadata.entries.push_back(WimEntry{
        .image = image,
        .source_path = source_path,
        .output_path = output_path,
        .directory = kind.directory,
        .size = size,
        .modified = read_time(),
    });
    validation_entries.push_back(ArchivePathValidationEntry{
        .path = output_path,
        .directory = kind.directory,
        .encoding = ArchivePathEncoding::Utf8,
    });
}

}  // namespace flitzzip::wim_detail

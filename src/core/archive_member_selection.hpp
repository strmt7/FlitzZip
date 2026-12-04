#pragma once

#include "core/archive_stream_progress.hpp"
#include "core/path_safety.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <string_view>

namespace flitzzip {

// Purpose: Resolve one file by the case-sensitive archive path reported by inspection.
// Inputs: `entries` borrows admitted metadata. `member` is the requested UTF-8 archive path.
// Outputs: Returns a borrowed entry or throws for a missing member or directory.
template <typename Entry>
const Entry& find_archive_file(std::span<const Entry> entries, std::string_view member,
                               const ProgressCheckpoint& checkpoint) {
    const auto key = normalize_archive_path_key(std::string(member));
    auto match = std::ranges::find(entries, key, &Entry::path);
    if (match == entries.end()) {
        match = std::ranges::find_if(entries, [&](const Entry& entry) {
            invoke_archive_checkpoint(checkpoint);
            return normalize_archive_path_key(entry.path) == key;
        });
    }
    if (match == entries.end()) {
        throw ArchiveError("archive member not found: " + key);
    }
    if (match->directory) {
        throw ArchiveError("archive member is a directory: " + key);
    }
    return *match;
}

}  // namespace flitzzip

#pragma once

#include "core/archive_inspection.hpp"

#include <optional>

namespace flitzzip::app {

// Inspect one source against the exact output allocated for it. An absent value means this format has no
// inventory reader. Read and cancellation errors retain their original exception.
inline std::optional<ArchiveInspection> inspect_extract_archive(const std::filesystem::path& source,
                                                                const std::filesystem::path& destination,
                                                                std::optional<ArchivePathEncoding> encoding,
                                                                bool overwrite, const ProgressCheckpoint& checkpoint) {
    return inspect_archive_if_supported(
        source, {.destination = destination, .name_encoding = encoding, .overwrite = overwrite}, checkpoint);
}

}  // namespace flitzzip::app

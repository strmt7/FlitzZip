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
    const auto format = detect_archive_format(source);
    if (!archive_supports_inspection(format)) {
        return std::nullopt;
    }
    ArchiveInspectionOptions options{.destination = destination, .overwrite = overwrite};
    if (archive_format_info(format).supports_name_encoding) {
        options.name_encoding = encoding;
    }
    return inspect_archive(source, options, checkpoint);
}

}  // namespace flitzzip::app

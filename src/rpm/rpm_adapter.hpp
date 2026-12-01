#pragma once

#include "core/archive.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>

namespace flitzzip {

// Inspect the supported CPIO payload directly in a pinned RPM package. Reports
// path metadata, CPIO member checks and a completed compression wrapper when present.
ArchiveInventory inspect_rpm(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                             const ProgressCheckpoint& checkpoint = {});

// Verify the RPM payload in place, with the same checks as inspect_rpm and no
// temporary payload files. The observer may cancel before completion.
OperationStats verify_rpm(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                          const ProgressCallback& progress_callback = {});

// Purpose: Extract the CPIO payload from an RPM package with FlitzZip path-safety checks.
// Inputs: `archive_path` is an RPM package, `destination` is the extraction root, `overwrite` allows existing targets
// only when true. The optional progress callback is synchronously borrowed during metadata, preparation, decoding
// and CPIO publication. Stored CPIO is read and restored in place from the pinned package. Compressed payloads
// use one private decoded CPIO file with scoped cleanup. Preparation has unknown totals and zero published counters.
// The original observer exception propagates. Returns statistics or throws on metadata, payload or publication failure.
OperationStats extract_rpm(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract an RPM CPIO payload using explicitly encoded member names.
// Inputs: Archive, destination, overwrite policy, progress callback, and the selected name encoding.
// Outputs: Returns extraction statistics or throws on invalid encoding, metadata, or payload.
OperationStats extract_rpm(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

}  // namespace flitzzip

#pragma once

#include "core/archive.hpp"
#include "core/archive_name_encoding.hpp"

#include <filesystem>

namespace flitzzip {

struct ExtractionDestination;

// Purpose: Inspect the CPIO payload in a pinned RPM package.
// Inputs: `archive_path` names the package, `encoding` applies to CPIO names, and optional `checkpoint` may cancel
// the scan.
// Outputs: Returns member metadata, CPIO checks, and the completed compression wrapper result when present.
ArchiveInventory inspect_rpm(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                             const ProgressCheckpoint& checkpoint = {});

// Purpose: Read back and verify the RPM payload in place.
// Inputs: `archive_path` and `encoding` follow `inspect_rpm`. Optional `progress_callback` may cancel work.
// Outputs: Returns the completed member and byte counts with the same checks as `inspect_rpm`, without staging a
// payload file.
OperationStats verify_rpm(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                          const ProgressCallback& progress_callback = {});

// Purpose: Extract the CPIO payload from an RPM package with FlitzZip path-safety checks.
// Inputs: `archive_path` is an RPM package, `destination` is the extraction root, `overwrite` allows existing targets
// only when true. Optional `progress_callback` may cancel metadata admission, payload preparation, decoding, or
// CPIO publication. Preparation has unknown totals and zero published counts.
// Outputs: Returns extraction statistics. Stored CPIO is restored in place from the pinned package, and compressed
// payloads use a private decoded CPIO file with scoped cleanup. Archive, I/O, and observer failures propagate.
OperationStats extract_rpm(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Extract an RPM CPIO payload using explicitly encoded member names.
// Inputs: `archive_path`, `destination`, `overwrite`, and `progress_callback` follow the default overload. `encoding`
// selects how to decode unmarked CPIO member names.
// Outputs: Returns extraction statistics or throws on invalid encoding, metadata, or payload.
OperationStats extract_rpm(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

// Purpose: Restore an RPM's CPIO contents using the caller's directory publication context.
// Inputs: `archive_path`, `progress_callback`, and `encoding` follow `extract_rpm`. `output` supplies the
// destination, overwrite policy and optional active publication transaction.
// Outputs: Returns extraction statistics and hands off explicit CPIO directory dates for final publication.
OperationStats extract_rpm_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback, ArchivePathEncoding encoding);

}  // namespace flitzzip

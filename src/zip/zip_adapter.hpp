#pragma once

#include "core/archive.hpp"

#include <filesystem>
#include <string_view>
#include <vector>

namespace flitzzip {

struct ExtractionDestination;

// Purpose: Create a standard ZIP from filesystem inputs.
// Inputs: `sources` supplies existing input roots and `output_archive` is the final file path. `compression_level`
// is 1–9. Optional `progress_callback` can cancel before publication, including after the private ZIP closes.
// `verify_after_write` requests readback of that private ZIP before replacement.
// Outputs: Returns archive statistics after publication. An earlier failure preserves any existing archive.
OperationStats compress_zip(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive,
                            int compression_level = kDefaultCompressionLevel,
                            const ProgressCallback& progress_callback = {}, bool verify_after_write = false);

// Purpose: Read ZIP or ZIPX inventory metadata without decoding member payloads.
// Inputs: `archive_path` names the source to pin and optional `checkpoint` may cancel metadata work.
// Outputs: Returns admitted central and local header information. Reader and checkpoint failures propagate.
ArchiveInventory inspect_zip(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Verify ZIP metadata, decoded member sizes, and CRCs without extracting.
// Inputs: `archive_path` names the source. Optional `progress_callback` can cancel metadata or bounded decode work.
// Outputs: Returns completed readback statistics. Archive, decoder, and observer failures throw.
OperationStats verify_zip(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Restore ZIP members with verification before publishing each file.
// Inputs: `archive_path` names the source. `destination` is the restore root and `overwrite` controls regular-file
// replacement and explicit directory times on existing targets. `progress_callback` may cancel ongoing work.
// Outputs: Returns extraction statistics. Directory times are applied after restoring children. Failure can leave
// files already published to the final destination.
OperationStats extract_zip(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore ZIP members and pass their directory times to an active staged merge when supplied.
// Inputs: `archive_path` names the source. `output` supplies the direct root or active staging directory and its
// overwrite policy. Optional `progress_callback` follows the direct extraction contract.
// Outputs: Returns extraction statistics and registers explicit directory times for a staged merge. Otherwise
// applies them to the direct output. A mismatched private directory or failed restore throws.
OperationStats extract_zip_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback = {});

// Purpose: Restore one exact ZIP or supported ZIPX file through the normal verified publication route.
// Inputs: `member` is the case-sensitive UTF-8 path from inspection. `output` specifies direct or staged publication.
// Outputs: Returns statistics for one file. Metadata, missing member, CRC, I/O and observer failures propagate.
OperationStats extract_zip_member_in_context(const std::filesystem::path& archive_path,
                                             const ExtractionDestination& output, std::string_view member,
                                             const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

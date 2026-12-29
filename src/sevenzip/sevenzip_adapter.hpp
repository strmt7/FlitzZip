#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

class DirectoryPublishTransaction;
struct ExtractionDestination;

// Purpose: Inventory a 7z archive using the SDK's bounded metadata reader.
// Inputs: `archive_path` names the archive to pin and optional `checkpoint` may cancel metadata work.
// Outputs: Returns admitted filenames, sizes and directory entries. Payload verification is a separate operation.
ArchiveInventory inspect_7z(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Verify decoded sizes and available CRCs for every regular member of a 7z archive.
// Inputs: `archive_path` names the source and optional `progress_callback` may cancel metadata or decode work.
// Outputs: Returns completed readback statistics without extracting. Archive, decoder, and callback failures throw.
OperationStats verify_7z(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Validate and restore a 7z archive into a caller-selected directory.
// Inputs: `archive_path` names the source and `destination` is the final restore root. `overwrite` controls
// regular-file replacement and optional `progress_callback` observes validation and publication.
// Outputs: Returns extraction statistics. All regular members are validated before destination writes begin.
// Admission, decode, I/O, and callback failures throw. Files already published can remain after a later failure.
OperationStats extract_7z(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Decode and verify a 7z archive in one pass into a private restore directory.
// Inputs: `archive_path` names the source. `destination` must be the exact private path of the live, borrowed
// `staging` transaction. Optional `progress_callback` may cancel metadata admission, decoding or finishing.
// The borrowed transaction must be mutable: callers of the former const-reference API pass their live owner instead.
// Outputs: Returns extraction statistics after every member validates in private and hands off directory times.
// The caller owns the final merge and cleanup. A wrong staging path throws before opening the archive.
OperationStats extract_7z_staged(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 DirectoryPublishTransaction& staging,
                                 const ProgressCallback& progress_callback = {});

// Purpose: Restore 7z payloads and modification times through direct or staged publication.
// Inputs: `archive_path` names the source, `output` specifies the destination and transaction, and
// `progress_callback` may cancel during validation or publication.
// Outputs: Returns completed archive statistics. Applies explicit directory times after direct restore or
// transfers them to the transaction. Staged extraction decodes payloads once.
OperationStats extract_7z_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                     const ProgressCallback& progress_callback);

}  // namespace flitzzip

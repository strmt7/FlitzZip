#pragma once

#include "core/archive.hpp"

#include <filesystem>

namespace flitzzip {

// Purpose: List the regular files admitted by the CAB metadata reader.
// Inputs: `archive_path` names a cabinet. The borrowed `checkpoint` may cancel synchronously.
// Outputs: Returns UTF-8 paths, input size and declared output sizes. Payloads remain unchecked.
ArchiveInventory inspect_cab(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Decode the members of a single cabinet without creating extracted files.
// Inputs: `archive_path` names the source to pin. `progress_callback` observes verification and may cancel
// synchronously. Outputs: Returns verified member and byte counts or throws on a source, metadata, decoder, or observer
// failure.
OperationStats verify_cab(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract files from a CAB archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is a CAB archive, `destination` is the extraction root, `overwrite` allows existing targets
// only when true, and `progress_callback` receives extraction progress snapshots.
// Outputs: Returns extraction statistics or throws on malformed CAB metadata, unsafe paths, refused overwrite, or
// verified-file publication failure.
OperationStats extract_cab(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

}  // namespace flitzzip

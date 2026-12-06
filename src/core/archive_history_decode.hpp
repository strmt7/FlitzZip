#pragma once

#include "core/archive.hpp"
#include "core/archive_history_index.hpp"

#include <iosfwd>

namespace flitzzip {

// Purpose: Report an admitted history recipe's original members and physical storage methods.
// Inputs: Fully admitted index, pinned archive extent and optional synchronous observer.
// Outputs: Archive inventory without decoding any literal slab or prefix frame.
ArchiveInventory inspect_history(AdmittedHistoryIndex admitted, std::uint64_t archive_bytes,
                                 const ProgressCheckpoint& checkpoint);

// Purpose: Restore or verify a complete history or one selected original file.
// Inputs: Open pinned stream, admitted index, borrowed destination context (null verifies), optional member,
// and normal extraction options.
// Outputs: Completed CPU statistics; each restored member is verified before publication.
OperationStats read_history(std::istream& input, const AdmittedHistoryIndex& admitted, std::uint64_t archive_bytes,
                            const ExtractOptions& options, const ExtractionDestination* destination,
                            std::optional<std::string_view> member, const ProgressCallback& observer);

}  // namespace flitzzip

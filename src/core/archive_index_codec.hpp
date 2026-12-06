#pragma once

#include "core/archive_index.hpp"

namespace flitzzip {

// Purpose: Write a profitable compact version-17 index without changing earlier native payload bytes.
// Inputs: Private archive stream at index start, completed ordinary index and cancellation checkpoint.
// Outputs: True and selected version/decoded metadata on success; false leaves the stream and version unchanged.
bool try_write_compact_archive_index(std::ostream& output, ArchiveIndex& index, const ProgressCheckpoint& checkpoint);

// Purpose: Decode one complete footer-admitted compact index and reuse ordinary index parsing.
// Inputs: Archive stream at compact magic, exact stored extent and cancellation checkpoint.
// Outputs: Parsed version-17 index with decoded extent/layout; throws ArchiveError on inconsistent framing.
ArchiveIndex read_compact_archive_index(std::istream& input, std::uint64_t stored_bytes,
                                        const ProgressCheckpoint& checkpoint);

// Purpose: Reserve the optional bounded index encoder's complete byte owners and pinned runtime workspace.
// Inputs: None. Outputs: Conservative bounded workspace bytes, independent of native payload profile.
std::uint64_t compact_archive_index_encode_reserve_bytes();

}  // namespace flitzzip

#pragma once

#include "core/archive.hpp"

#include <cstdint>
#include <filesystem>

namespace flitzzip {

struct ExtractionDestination;

namespace lha_detail {

// Directory payload lengths are not materialized. A regular member must retain the validated decoded length.
constexpr bool second_pass_length_matches(bool directory, std::uint64_t observed, std::uint64_t validated) noexcept {
    return directory || observed == validated;
}

}  // namespace lha_detail

// Purpose: Read back every LHA/LZH member without creating extracted files.
// Inputs: `archive_path` names the source to pin and `progress_callback` is borrowed synchronously for cancellation.
// Outputs: Returns verified entry and decoded byte counts or throws on invalid metadata, decode or observer failure.
OperationStats verify_lha(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Extract files from an LHA/LZH archive with FlitzZip path-safety checks.
// Inputs: `archive_path` is an LHA/LZH archive, `destination` is the extraction root, `overwrite` allows existing
// targets only when true. `progress_callback` is synchronously borrowed through validation and bounded payload
// windows; its original exception propagates, and a final checkpoint precedes each file's publication.
// Outputs: Returns operation statistics or throws on invalid metadata, unsafe paths, symlink entries, resource limits,
// refused overwrite, decode failure, CRC mismatch, or verified-file publication failure.
OperationStats extract_lha(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore LHA contents and modification times using the selected publication context.
// Inputs: `archive_path` and `progress_callback` follow `extract_lha`. `destination` supplies the path,
// overwrite policy and active staged publication transaction when present.
// Outputs: Returns completed archive statistics and hands off explicit directory dates for final publication.
OperationStats extract_lha_in_context(const std::filesystem::path& archive_path,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback);

}  // namespace flitzzip

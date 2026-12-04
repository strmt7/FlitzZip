#pragma once

#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/path_safety.hpp"
#include "unix_compress/unix_compress_adapter.hpp"

#include <optional>
#include <string_view>

namespace flitzzip {

class DirectoryPublishTransaction;

struct ArchiveTuningSupport {
    std::string_view create_label;
    std::string_view extract_label;
    bool accepts_compression_level = false;
};

// Purpose: Look up command diagnostics and numeric compression-level support for a format.
// Inputs: `format` is a concrete archive format.
// Outputs: Returns compatibility labels and the writer's level capability. FLZIP has its own tuning contract.
ArchiveTuningSupport archive_tuning_support(ArchiveFormat format);

struct ArchiveVerificationOptions {
    ExtractOptions native;
    std::optional<ArchivePathEncoding> name_encoding;
    UnixCompressAlignment unix_compress_alignment = UnixCompressAlignment::Automatic;
};

using ArchiveVerifier = OperationStats (*)(const std::filesystem::path&, const ArchiveVerificationOptions&,
                                           const ProgressCallback&);

// Purpose: Select the dedicated read-only verifier.
// Inputs: `format` is a concrete archive format.
// Outputs: Returns the verifier or null. The verifier borrows the archive path, options, and observer for its call.
// Native decode options apply to FLZIP. Compatibility verifiers use supported format-specific settings.
ArchiveVerifier archive_verifier_for(ArchiveFormat format);

struct ArchiveOperationSupport {
    bool inspect = false;
    bool verify = false;
    bool verify_after_write = false;
    bool create = false;
    bool extract = false;
    bool extract_member = false;
};

// Purpose: Report the operations registered for a concrete archive format.
// Inputs: `format` is the format to query. Resolve `Unknown` or `Auto` before dispatching an operation.
// Outputs: Returns the built-in capability flags independently of files and devices.
ArchiveOperationSupport archive_operation_support(ArchiveFormat format);

// Purpose: Create an archive using the writer registered for `format`.
// Inputs: `sources` supplies existing input roots and `output` is the final path. `options` contains admitted writer
// settings. `progress` is the original observer and remains alive until the operation returns.
// Outputs: Returns the writer's completed statistics. Unsupported formats or write verification fail before I/O.
// The selected writer owns publication, cancellation, and cleanup.
OperationStats create_archive_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output, const CompressOptions& options,
                                 const ProgressCallback& progress = {});

struct ArchiveExtractionOptions {
    ExtractOptions native;
    std::optional<ArchivePathEncoding> name_encoding;
    UnixCompressAlignment unix_compress_alignment = UnixCompressAlignment::Automatic;
    // The active transaction is borrowed for this exact private output directory and may receive adapter metadata.
    DirectoryPublishTransaction* staging = nullptr;
    // Exact file path from inspection, borrowed until extraction returns.
    std::optional<std::string_view> member;
};

// Purpose: Restore an archive using the reader registered for `format`.
// Inputs: `archive` is the input and `destination` is the reader's output root. `options` carries overwrite and
// format-specific policy, including any active transaction for that exact root. `progress` is borrowed for the call.
// Outputs: Returns the reader's completed statistics or propagates a refusal, decode failure, or observer exception.
// The caller publishes an outer staging transaction after its validation finishes.
OperationStats extract_archive_as(ArchiveFormat format, const std::filesystem::path& archive,
                                  const std::filesystem::path& destination, const ArchiveExtractionOptions& options,
                                  const ProgressCallback& progress = {});

}  // namespace flitzzip

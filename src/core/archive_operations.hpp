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

// Describe the existing compatibility diagnostics and whether the creator accepts a numeric compression level.
// The diagnostic labels are empty for FLZIP, which admits native tuning independently.
ArchiveTuningSupport archive_tuning_support(ArchiveFormat format);

struct ArchiveVerificationOptions {
    ExtractOptions native;
    std::optional<ArchivePathEncoding> name_encoding;
    UnixCompressAlignment unix_compress_alignment = UnixCompressAlignment::Automatic;
};

using ArchiveVerifier = OperationStats (*)(const std::filesystem::path&, const ArchiveVerificationOptions&,
                                           const ProgressCallback&);

// Select the read-only verifier without opening the archive. Null means the format has no dedicated verifier.
// Compatibility verifiers use the selected name encoding where supported and invoke the original observer
// synchronously. Native decode options apply to FLZIP.
ArchiveVerifier archive_verifier_for(ArchiveFormat format);

struct ArchiveOperationSupport {
    bool inspect = false;
    bool verify = false;
    bool verify_after_write = false;
    bool create = false;
    bool extract = false;
};

// Report executable operations for a concrete format without probing files or devices.
// Unknown and Auto require format resolution before they have a route.
ArchiveOperationSupport archive_operation_support(ArchiveFormat format);

// Create the explicitly selected format from filesystem sources. The frontend admits its own option syntax.
// A request for unsupported write verification fails before filesystem work. The chosen writer receives the
// supported compression options and the original synchronous observer.
OperationStats create_archive_as(ArchiveFormat format, const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output, const CompressOptions& options,
                                 const ProgressCallback& progress = {});

struct ArchiveExtractionOptions {
    ExtractOptions native;
    std::optional<ArchivePathEncoding> name_encoding;
    UnixCompressAlignment unix_compress_alignment = UnixCompressAlignment::Automatic;
    // When present, the caller borrows the active transaction for this exact private output directory.
    const DirectoryPublishTransaction* staging = nullptr;
};

// Extract a concrete format using the appropriate backend. All routes receive the caller's overwrite policy
// and synchronous observer. Compatibility-only settings are used by the formats that support them.
OperationStats extract_archive_as(ArchiveFormat format, const std::filesystem::path& archive,
                                  const std::filesystem::path& destination, const ArchiveExtractionOptions& options,
                                  const ProgressCallback& progress = {});

}  // namespace flitzzip

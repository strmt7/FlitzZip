#pragma once

#include "core/file_publish.hpp"
#include "core/resource_limits.hpp"
#include "tar/tar_adapter.hpp"

#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <vector>

namespace flitzzip::detail {

// Count extension framing work independently of file entries and metadata payload bytes.
[[nodiscard]] constexpr bool try_charge_tar_extension_record(std::uint32_t& record_count) noexcept {
    if (record_count >= kMaxArchiveBlocks) {
        return false;
    }
    ++record_count;
    return true;
}

// Purpose: Own one validated TAR entry independently of its input stream.
// Inputs: Decoded path, name encoding, entry kind, bounded payload geometry and optional UTC modification time.
// Outputs: Describes a regular file or directory without retaining borrowed storage. Logical directory size is zero;
// wire_size independently retains the effective payload size for exact second-pass geometry.
struct TarEntryMetadata {
    std::string path;
    ArchivePathEncoding encoding = kDefaultTarNameEncoding;
    bool directory = false;
    std::uint64_t size = 0;
    std::uint64_t wire_size = 0;
    std::uint64_t payload_offset = 0;
    std::optional<ArchiveTimestamp> modified = std::nullopt;
};

// Purpose: Retain the complete TAR publication plan before extraction begins.
// Inputs: Validated entries accumulated within output and metadata limits.
// Outputs: Owns entries, aggregate file bytes and the retained pathname budget.
struct TarScanResult {
    std::vector<TarEntryMetadata> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
    ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding;
};

// Purpose: Validate TAR metadata through the same reader used by filesystem and filtered extraction.
// Inputs: A borrowed stream beginning at zero; seekable skips payloads and requires an independently established
// archive_size. An optional size during sequential file readback bounds the header positions. Omit it for non-seekable
// streams. Outputs: Owns the publication plan or throws on invalid metadata, incomplete input or a read failure. The
// optional synchronous checkpoint may cancel at record/bounded-read boundaries; its original exception propagates
// before destination work starts.
TarScanResult scan_tar_stream(std::istream& input, bool seekable,
                              std::optional<std::uint64_t> archive_size = std::nullopt,
                              const ProgressCheckpoint& checkpoint = {},
                              ArchivePathEncoding unmarked_encoding = kDefaultTarNameEncoding);

// Purpose: Restore a filtered TAR stream while independently checking every record against its admitted plan.
// Inputs: Borrowed input starts at zero; scanned came from scan_tar_stream; destination and overwrite select output.
// Outputs: Publishes verified files, reports synchronous progress or throws on changed metadata/read failure.
void extract_validated_tar_stream(std::istream& input, const TarScanResult& scanned,
                                  const std::filesystem::path& destination, bool overwrite,
                                  const ProgressCallback& progress_callback);

}  // namespace flitzzip::detail

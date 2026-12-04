#pragma once

#include "core/path_safety.hpp"
#include "core/progress.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace flitzzip {

struct CabEntryInfo {
    std::string path;
    std::uint64_t size = 0;
    ArchivePathEncoding encoding = ArchivePathEncoding::HostCodePage;
    std::uint16_t dos_date = 0;
    std::uint16_t dos_time = 0;
};

struct CabMetadata {
    std::vector<CabEntryInfo> entries;
    std::uint64_t total_file_bytes = 0;
};

// Purpose: Interpret the CAB filename declaration consistently in metadata and FDI callbacks.
// Inputs: A CFFILE attribute word. Outputs: UTF-8 when bit 7 is set, otherwise the legacy host code page.
constexpr ArchivePathEncoding cab_entry_path_encoding(std::uint16_t attributes) noexcept {
    return (attributes & 0x0080U) != 0U ? ArchivePathEncoding::Utf8 : ArchivePathEncoding::HostCodePage;
}

// Purpose: Normalize a CAB entry path before archive-wide path validation.
// Inputs: `raw_path` is untrusted CAB metadata and may contain backslashes.
// Outputs: Returns a slash-separated safe relative path key or throws `SecurityError`.
std::string normalize_cab_entry_path(std::string raw_path);

// Purpose: Parse and validate CAB metadata without decompressing file payloads.
// Inputs: `archive_path` is a CAB file candidate. Optional checkpoints are borrowed
// synchronously between metadata records; their original exceptions propagate.
// Outputs: Returns validated file names/sizes; throws on malformed headers, spanning cabinets, unsafe paths, or
// resource-limit violations.
CabMetadata scan_cab_metadata(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

}  // namespace flitzzip

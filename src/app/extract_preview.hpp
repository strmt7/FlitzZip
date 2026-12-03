#pragma once

#include "core/archive_inspection.hpp"

#include <optional>
#include <span>

namespace flitzzip::app {

struct ExtractPreviewArchive {
    std::filesystem::path source;
    std::filesystem::path destination;
    std::size_t first_row = 0;
    std::size_t total_members = 0;
    std::size_t existing_files = 0;
    std::optional<ArchiveInspection> inspection;
    std::string error;
};

struct ExtractPreview {
    std::vector<ExtractPreviewArchive> archives;
    std::size_t row_count = 0;

    // An archive header occupies first_row. Following rows index its retained members in inventory order.
    [[nodiscard]] const ExtractPreviewArchive& archive_at_row(std::size_t row) const;
};

// Describe a retained row for both the painted details and assistive clients.
std::wstring extract_preview_row_description(const ExtractPreview& view, std::size_t row);

// Scan captured sources in extraction order without creating a destination. Each source receives its actual
// batch output and a separate outcome. The synchronous checkpoint can interrupt any source or the whole batch.
// Retain at most one archive's supported entry and path-byte budgets across the visible batch. Group totals,
// destination conflicts and validation evidence still describe each complete inventory.
ExtractPreview preview_extract_archives(std::span<const std::filesystem::path> sources,
                                        const std::filesystem::path& destination,
                                        std::optional<ArchivePathEncoding> encoding, bool overwrite,
                                        const ProgressCheckpoint& checkpoint = {});

}  // namespace flitzzip::app

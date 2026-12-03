#include "app/extract_preview.hpp"

#include "app/extract_archive_inspection.hpp"
#include "app/extraction_destinations.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/resource_limits.hpp"

#include <algorithm>
#include <iterator>
#include <new>
#include <stdexcept>

namespace flitzzip::app {
namespace {

// Bound retained metadata across many archives. Preserve the reader's complete counts before dropping excess rows.
void retain_preview_members(ExtractPreviewArchive& group, std::size_t& remaining_rows,
                            std::size_t& remaining_path_bytes, const ProgressCheckpoint& checkpoint) {
    auto& inventory = group.inspection->inventory;
    auto& statuses = group.inspection->destination->members;
    group.total_members = inventory.members.size();
    group.existing_files = static_cast<std::size_t>(std::ranges::count(statuses, DestinationStatus::ExistingFile));
    std::size_t retained = 0;
    while (retained < std::min(group.total_members, remaining_rows)) {
        if (retained % 1024 == 0) {
            invoke_archive_checkpoint(checkpoint);
        }
        const auto bytes = inventory.members[retained].path.size();
        if (bytes > remaining_path_bytes) {
            break;
        }
        remaining_path_bytes -= bytes;
        ++retained;
    }
    remaining_rows -= retained;
    if (retained != group.total_members) {
        // Shrinking a vector leaves its backing storage alive. A batch can include thousands of further sources.
        std::vector<ArchiveMemberInfo> members(std::make_move_iterator(inventory.members.begin()),
                                               std::make_move_iterator(inventory.members.begin() + retained));
        std::vector<DestinationStatus> destinations(statuses.begin(), statuses.begin() + retained);
        inventory.members.swap(members);
        statuses.swap(destinations);
    }
}

}  // namespace

const ExtractPreviewArchive& ExtractPreview::archive_at_row(std::size_t row) const {
    if (row >= row_count) {
        throw std::out_of_range("extract preview row");
    }
    const auto next = std::upper_bound(archives.begin(), archives.end(), row,
                                       [](std::size_t index, const auto& group) { return index < group.first_row; });
    return *std::prev(next);
}

ExtractPreview preview_extract_archives(std::span<const std::filesystem::path> sources,
                                        const std::filesystem::path& destination,
                                        std::optional<ArchivePathEncoding> encoding, bool overwrite,
                                        const ProgressCheckpoint& checkpoint) {
    const auto outputs = extraction_outputs_for_archives(sources, destination);
    ExtractPreview preview;
    preview.archives.reserve(sources.size());
    std::size_t remaining_rows = kMaxArchiveEntries;
    std::size_t remaining_path_bytes = kMaxArchiveIndexBytes;
    bool observer_failed = false;
    const ProgressCheckpoint observed = [&] {
        observer_failed = true;
        invoke_archive_checkpoint(checkpoint);
        observer_failed = false;
    };
    for (std::size_t index = 0; index < sources.size(); ++index) {
        observed();
        auto& group = preview.archives.emplace_back();
        group.source = sources[index];
        group.destination = outputs[index];
        group.first_row = preview.row_count++;
        try {
            group.inspection = inspect_extract_archive(group.source, group.destination, encoding, overwrite, observed);
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const std::exception& error) {
            if (observer_failed) {
                throw;
            }
            group.error = error.what();
        }
        if (group.inspection) {
            retain_preview_members(group, remaining_rows, remaining_path_bytes, checkpoint);
            preview.row_count += group.inspection->inventory.members.size();
        }
    }
    invoke_archive_checkpoint(checkpoint);
    return preview;
}

}  // namespace flitzzip::app

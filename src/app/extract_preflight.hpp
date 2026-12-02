#pragma once

#include "app/extract_archive_inspection.hpp"
#include "app/operation_destination.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"

#include <optional>
#include <span>

namespace flitzzip::app {

// The whole batch is checked before extraction. Retain only the count and the first affected paths for the modal.
struct ExtractOverwriteReview {
    std::uint64_t replacements = 0;
    std::filesystem::path first_replacement;
    std::filesystem::path unlisted_destination;

    // Purpose: Decide whether Ask before overwriting requires consent. Inputs: Completed read-only review.
    // Outputs: True for known replacements or an occupied destination without an inventory reader.
    [[nodiscard]] bool needs_confirmation() const noexcept {
        return replacements != 0 || !unlisted_destination.empty();
    }

    // Purpose: Explain the scope of consent in the existing overwrite dialog.
    // Inputs: Known replacement count and any occupied unlisted output. Outputs: Text for one captured extraction.
    [[nodiscard]] std::wstring explanation() const {
        if (replacements == 0) {
            return L"FlitzZip cannot list the archive entries or confirm that this destination is empty. "
                   L"Allow overwrite if matching files may be replaced.";
        }
        auto text = std::to_wstring(replacements) + (replacements == 1 ? L" existing file matches an archive entry."
                                                                       : L" existing files match archive entries.");
        text += unlisted_destination.empty() ? L" Allow overwrite to replace matching files for this extraction."
                                             : L" Another archive could not be listed. Allow overwrite if matching "
                                               L"files may be replaced.";
        return text;
    }
};

// Purpose: Explain a destination obstruction that granting overwrite cannot resolve.
// Inputs: Concrete output path and its inventory status. Outputs: Throws a diagnostic naming the affected path.
[[noreturn]] inline void reject_extract_destination(const std::filesystem::path& target, DestinationStatus status) {
    const char* reason = "the existing item has an incompatible type";
    if (status == DestinationStatus::BlockedParent) {
        reason = "a parent is not a directory";
    } else if (status == DestinationStatus::SourceArchive) {
        reason = "the target is the source archive";
    } else if (status == DestinationStatus::ReparsePoint) {
        reason = "the path crosses a reparse point";
    }
    throw ArchiveError("Cannot extract to " + path_diagnostic_utf8(target) + " because " + reason);
}

// Purpose: Classify writes to occupied per-archive roots without creating or modifying a destination.
// Inputs: Captured source order, matching allocated outputs, selected text encoding and cancellation checkpoint.
// Outputs: Known regular-file replacements and uncertain occupied roots; obstructed or unreadable plans fail.
inline ExtractOverwriteReview review_extract_destinations(std::span<const std::filesystem::path> archives,
                                                          std::span<const std::filesystem::path> outputs,
                                                          std::optional<ArchivePathEncoding> encoding,
                                                          const ProgressCheckpoint& checkpoint = {}) {
    if (archives.size() != outputs.size()) {
        throw ArchiveError("extraction destination count does not match the selected archives");
    }
    ExtractOverwriteReview review;
    for (std::size_t i = 0; i < archives.size(); ++i) {
        const auto& output = outputs[i];
        const auto root = plan_archive_destination({}, output, checkpoint).root;
        if (root == DestinationStatus::Available) {
            continue;
        }
        if (root != DestinationStatus::ExistingDirectory) {
            reject_extract_destination(output, root);
        }
        if (!extraction_destination_needs_confirmation(output)) {
            continue;
        }
        const auto inspection = inspect_extract_archive(archives[i], output, encoding, true, checkpoint);
        if (!inspection) {
            if (review.unlisted_destination.empty()) {
                review.unlisted_destination = output;
            }
            continue;
        }
        const auto& plan = *inspection->destination;
        if (plan.root != DestinationStatus::Available && plan.root != DestinationStatus::ExistingDirectory) {
            reject_extract_destination(output, plan.root);
        }
        review.replacements += *plan.replacement_members;
        if (!plan.has_conflicts() && (*plan.replacement_members == 0 || !review.first_replacement.empty())) {
            continue;
        }
        for (std::size_t member = 0; member < plan.members.size(); ++member) {
            invoke_archive_checkpoint(checkpoint);
            const auto status = plan.members[member];
            if (status == DestinationStatus::Available || status == DestinationStatus::ExistingDirectory) {
                continue;
            }
            if (status == DestinationStatus::ReplaceExistingFile && !review.first_replacement.empty()) {
                continue;
            }
            const auto& key = inspection->inventory.members[member].path;
            auto target = output / std::filesystem::path(std::u8string(key.begin(), key.end()));
            target.make_preferred();
            if (status != DestinationStatus::ReplaceExistingFile) {
                reject_extract_destination(target, status);
            }
            review.first_replacement = std::move(target);
        }
    }
    invoke_archive_checkpoint(checkpoint);
    return review;
}

}  // namespace flitzzip::app

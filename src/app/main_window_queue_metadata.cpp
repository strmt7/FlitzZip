#include "app/main_window_impl.hpp"

namespace flitzzip::app {

// Purpose: Format a queued row's type without I/O; inputs: queued path; outputs: cached metadata plus extension label.
std::wstring MainWindow::queue_entry_type_text(const std::filesystem::path& path) const {
    switch (queue_metadata_.get(path).kind) {
    case QueueFileKind::Directory:
        return L"Folder";
    case QueueFileKind::File:
        if (archive_format_info(detect_archive_format_by_extension(path)).can_extract) {
            return L"Archive";
        }
        return L"File";
    case QueueFileKind::Missing:
        return L"Missing";
    case QueueFileKind::Unavailable:
        return L"Unavailable";
    case QueueFileKind::Pending:
        return L"...";
    }
    return L"Unavailable";
}

// Capture the complete ordered batch used by Preview and Start. An unsettled selection cannot launch a partial job.
std::vector<std::filesystem::path> MainWindow::selected_extract_archive_paths(const UiState& state) const {
    std::vector<std::filesystem::path> archives;
    (void)assess_extract_selection(state, &archives);
    return archives;
}

// Use the same selection for user feedback and job admission without copying paths merely to enable buttons.
QueueArchiveSelection MainWindow::assess_extract_selection(const UiState& state,
                                                           std::vector<std::filesystem::path>* archives) const {
    return inspect_queue_archives(state.queued_paths, state.queued_enabled, queue_metadata_, archives);
}

}  // namespace flitzzip::app

#include "app/main_window_impl.hpp"

#include "app/extract_preview.hpp"

namespace flitzzip::app {
namespace {

// UI Automation and MSAA both report bounds in screen coordinates.
void to_screen(HWND window, RECT& rect) {
    MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&rect), 2);
}

}  // namespace

// Derive control geometry and focus from the same layout and keyboard target used for painting and input.
void MainWindow::project_extract_accessibility(AccessibleRestoreLayout& layout, bool has_focus) const {
    const auto content = content_rect();
    const auto controls = extract_layout(content);
    if (layout.preview) {
        layout.button = controls.start;
        layout.rows = extract_preview_rows_rect(content);
        layout.row_height = scale(kPreviewRowHeight);
        layout.visible_rows = visible_preview_rows(layout.rows, layout.row_height);
        const auto count = static_cast<int>(layout.preview->row_count);
        layout.first_row = std::clamp(layout.first_row, 0, std::max(0, count - layout.visible_rows));
        if (count > layout.visible_rows) {
            layout.rows.right = extract_preview_scroll_track(layout.rows).left - scale(3);
        }
        to_screen(hwnd_, layout.button);
        to_screen(hwnd_, layout.rows);
        if (has_focus && keyboard_focus_.matches(FocusTargetKind::ExtractPreviewClose, 0)) {
            layout.focused_child = RestoreAccessibility::button_child;
        } else if (has_focus && keyboard_focus_.matches(FocusTargetKind::ExtractPreviewRows, 0)) {
            layout.focused_child = RestoreAccessibility::first_row_child + layout.selected_row;
        }
        return;
    }
    layout.controls = {controls.stop, controls.start, controls.destination};
    if (layout.destination.empty()) {
        layout.destination = default_extraction_output_directory().wstring();
    }
    for (auto& rect : layout.controls) {
        to_screen(hwnd_, rect);
    }
    auto& policy = *layout.policy;
    policy.bounds = controls.overwrite_policy;
    to_screen(hwnd_, policy.bounds);
    if (policy.expanded) {
        const auto popup =
            dropdown_layout(DropdownId::ExtractOverwrite, content, static_cast<int>(policy.options.size()));
        for (std::size_t i = 0; i < policy.options.size(); ++i) {
            policy.options[i] = dropdown_option_rect(popup, static_cast<int>(i), scale(1));
            if (!IsRectEmpty(&policy.options[i])) {
                to_screen(hwnd_, policy.options[i]);
            }
        }
    }
    if (has_focus) {
        const auto first = layout.form == AccessibleExtractForm::Running ? FocusTargetKind::ExtractStop
                                                                         : FocusTargetKind::ExtractPreviewOpen;
        const std::array targets{FocusTarget{first, {}}, FocusTarget{FocusTargetKind::ExtractStart, {}},
                                 FocusTarget{FocusTargetKind::ExtractDestination, {}}};
        if (const auto focus = keyboard_focus_.position(targets)) {
            const auto child = static_cast<LONG>(*focus + 1);
            if (!layout.action_unavailable(child)) {
                layout.focused_child = child;
            }
        }
        if (policy.expanded && dropdown_keyboard_index_ >= 0) {
            layout.focused_child = AccessibleOverwritePolicy::first_option + dropdown_keyboard_index_;
        } else if (keyboard_focus_.matches(FocusTargetKind::ExtractOverwrite, 0)) {
            layout.focused_child = AccessibleOverwritePolicy::field;
        }
    }
}

// Snapshot shared job state under the UI lock. Geometry, COM calls and notifications run after unlocking.
void MainWindow::update_restore_accessibility(bool notify) {
    if (notify && !restore_accessibility_.has_listener()) {
        return;
    }
    AccessibleRestoreLayout layout;
    const bool has_focus = GetFocus() == hwnd_;
    layout.focused_child = has_focus ? CHILDID_SELF : -1;
    {
        std::lock_guard lock(mutex_);
        if (state_.extract_overwrite_prompt) {
            layout.prompt = state_.extract_overwrite_prompt;
        } else if (!state_.license_notices_dialog_visible) {
            if (state_.page == Page::Extract) {
                layout.preview = state_.extract_preview;
                if (layout.preview) {
                    layout.first_row = state_.preview_first_row;
                    layout.selected_row = state_.preview_row;
                } else {
                    if (state_.active_operation == OperationKind::Extract) {
                        layout.form = AccessibleExtractForm::Running;
                    } else {
                        const auto selection = assess_extract_selection(state_);
                        const bool idle = !operation_running(state_);
                        layout.form = idle && selection.readiness == QueueArchiveReadiness::Ready
                                          ? AccessibleExtractForm::Ready
                                          : AccessibleExtractForm::Waiting;
                        if (idle && layout.form == AccessibleExtractForm::Waiting) {
                            layout.action_help = selected_extract_archive_text(selection, state_.queued_paths);
                        }
                    }
                    layout.destination = state_.destination_directory.wstring();
                    layout.policy = AccessibleOverwritePolicy{state_.overwrite,
                                                              state_.active_dropdown == DropdownId::ExtractOverwrite};
                }
            }
            if (!layout.preview) {
                layout.page = state_.page;
                layout.navigation_locked = state_.active_operation != OperationKind::Idle;
            }
        }
    }
    if (layout.prompt) {
        const auto modal = extract_overwrite_prompt_rect(content_rect());
        const auto buttons = extract_overwrite_prompt_buttons(modal);
        layout.controls = {
            RECT{modal.left + scale(24), modal.top + scale(68), modal.right - scale(24), modal.top + scale(186)},
            buttons[1], buttons[0]};
        for (auto& rect : layout.controls) {
            to_screen(hwnd_, rect);
        }
        if (has_focus) {
            layout.focused_child =
                modal_focus_index_ == 0 ? RestoreAccessibility::prompt_allow : RestoreAccessibility::prompt_cancel;
        }
    } else if (layout.preview || layout.form != AccessibleExtractForm::Hidden) {
        project_extract_accessibility(layout, has_focus);
    }
    if (layout.page) {
        layout.navigation = navigation_rail();
        to_screen(hwnd_, layout.navigation.bounds);
        if (*layout.page == Page::Queue) {
            const auto queue = queue_layout(content_rect());
            layout.queue_inputs = std::array{queue.add_files, queue.add_folder};
            for (auto& rect : *layout.queue_inputs) {
                to_screen(hwnd_, rect);
            }
            if (has_focus && keyboard_focus_.matches(FocusTargetKind::QueueAddFiles, 0)) {
                layout.focused_child = layout.first_queue_input();
            } else if (has_focus && keyboard_focus_.matches(FocusTargetKind::QueueAddFolder, 0)) {
                layout.focused_child = layout.first_queue_input() + 1;
            }
        }
        if (has_focus && !(layout.policy && layout.policy->expanded)) {
            for (int index = 0; index < kPageCount; ++index) {
                if (keyboard_focus_.matches(FocusTargetKind::Navigation, index)) {
                    layout.focused_child = layout.navigation_child(static_cast<Page>(index));
                    break;
                }
            }
        }
    }
    if (layout.available()) {
        GetClientRect(hwnd_, &layout.client);
        to_screen(hwnd_, layout.client);
    }
    restore_accessibility_.update(hwnd_, std::move(layout), notify);
}

// Route absolute expansion, focus and selection through the existing keyboard and pointer dropdown controller.
bool MainWindow::route_overwrite_policy_action(const AccessibleRestoreAction& action) {
    switch (action.target) {
    case RestoreActionTarget::ExpandOverwrite:
        open_dropdown(DropdownId::ExtractOverwrite);
        break;
    case RestoreActionTarget::CollapseOverwrite:
        close_active_dropdown();
        break;
    case RestoreActionTarget::OverwriteOption:
        if (action.invoke) {
            select_dropdown_option(DropdownId::ExtractOverwrite, action.row);
        } else {
            dropdown_keyboard_index_ = action.row;
            reveal_dropdown_selection(DropdownId::ExtractOverwrite);
        }
        break;
    case RestoreActionTarget::OverwriteField:
        break;
    default:
        return false;
    }
    keyboard_focus_.select({FocusTargetKind::ExtractOverwrite, {}});
    request_repaint();
    return true;
}

// Marshal accessible actions onto the window thread and recheck the active page before using its real controls.
void MainWindow::route_restore_accessibility_action(WPARAM generation, LPARAM child) {
    update_restore_accessibility(false);
    const auto action = restore_accessibility_.action(generation, child);
    if (!action) {
        return;
    }
    if (action->focus) {
        SetFocus(hwnd_);
    }
    if (route_overwrite_policy_action(*action)) {
        return;
    }
    if (action->target == RestoreActionTarget::AddFiles || action->target == RestoreActionTarget::AddFolder) {
        const bool files = action->target == RestoreActionTarget::AddFiles;
        const auto layout = queue_layout(content_rect());
        const FocusTarget target{files ? FocusTargetKind::QueueAddFiles : FocusTargetKind::QueueAddFolder,
                                 files ? layout.add_files : layout.add_folder};
        keyboard_focus_.select(target);
        if (action->invoke) {
            activate_focus_target(target, VK_RETURN);
        }
        request_repaint();
        return;
    }
    if (action->target == RestoreActionTarget::Navigation) {
        const FocusTarget target{FocusTargetKind::Navigation, {}, static_cast<int>(action->page)};
        if (action->invoke) {
            activate_focus_target(target, VK_RETURN);
        }
        keyboard_focus_.select(target);
        request_repaint();
        return;
    }
    if (action->target == RestoreActionTarget::Cancel || action->target == RestoreActionTarget::Allow) {
        {
            std::lock_guard lock(mutex_);
            if (state_.extract_overwrite_prompt != action->prompt) {
                return;
            }
        }
        modal_focus_index_ = action->target == RestoreActionTarget::Allow ? 0 : 1;
        if (action->invoke) {
            handle_extract_overwrite_prompt_key(VK_RETURN);
        } else {
            request_repaint();
        }
        return;
    }
    if (action->target == RestoreActionTarget::Stop) {
        keyboard_focus_.select({FocusTargetKind::ExtractStop, {}});
        if (action->invoke) {
            request_stop_operation();
        }
        request_repaint();
        return;
    }
    if (action->target == RestoreActionTarget::Start || action->target == RestoreActionTarget::Destination) {
        const bool start = action->target == RestoreActionTarget::Start;
        keyboard_focus_.select({start ? FocusTargetKind::ExtractStart : FocusTargetKind::ExtractDestination, {}});
        if (action->invoke) {
            if (start) {
                start_extract();
            } else {
                choose_destination();
            }
        }
        request_repaint();
        return;
    }
    bool preview_open;
    int selected;
    {
        std::lock_guard lock(mutex_);
        preview_open = static_cast<bool>(state_.extract_preview);
        selected = state_.preview_row;
    }
    if (action->target == RestoreActionTarget::Member) {
        move_extract_preview_row(action->row - selected, false, action->focus);
    } else if (action->invoke) {
        if (preview_open) {
            close_extract_preview();
        } else {
            start_extract_preview();
        }
    } else {
        keyboard_focus_.select(
            {preview_open ? FocusTargetKind::ExtractPreviewClose : FocusTargetKind::ExtractPreviewOpen, {}});
        request_repaint();
    }
}

}  // namespace flitzzip::app

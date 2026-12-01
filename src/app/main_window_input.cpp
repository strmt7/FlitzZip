#include "app/main_window_impl.hpp"

#include <cmath>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef MSGFLT_ALLOW
#define MSGFLT_ALLOW 1
#endif

namespace flitzzip::app {

// Purpose: Track pointer hover state and arm native leave notifications.
// Inputs: `lparam` contains client-coordinate mouse position from `WM_MOUSEMOVE`.
// Outputs: Updates hover state, resize cursors, tooltip tracking, and returns the handled Win32 result.
LRESULT MainWindow::handle_mouse_move(LPARAM lparam) {
    mouse_position_ = POINT{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    mouse_inside_client_ = true;
    if (primary_mouse_down_ && queue_column_resize_separator_ >= 0) {
        update_queue_column_resize(mouse_position_.x);
    } else if (primary_mouse_down_ && history_column_resize_separator_ >= 0) {
        update_history_column_resize(mouse_position_.x);
    } else if (primary_mouse_down_ && preview_drag_offset_ >= 0) {
        update_extract_preview_scroll_drag(mouse_position_.y);
    } else if (primary_mouse_down_ && queue_scroll_dragging_) {
        update_queue_scroll_drag(mouse_position_.y);
    } else if (primary_mouse_down_ && history_scroll_dragging_) {
        update_history_scroll_drag(mouse_position_.y);
    } else if (primary_mouse_down_ && history_details_scroll_dragging_) {
        update_history_details_scroll_drag(mouse_position_.y);
    } else if (primary_mouse_down_ && license_notices_scroll_dragging_) {
        update_license_notices_scroll_drag(mouse_position_.y);
    }
    if (!mouse_tracking_) {
        TRACKMOUSEEVENT event{};
        event.cbSize = sizeof(event);
        event.dwFlags = TME_LEAVE;
        event.hwndTrack = hwnd_;
        mouse_tracking_ = TrackMouseEvent(&event) != FALSE;
    }
    if (queue_column_resize_separator_ >= 0 || history_column_resize_separator_ >= 0) {
        SetCursor(LoadCursor(nullptr, IDC_SIZEWE));
    } else {
        const bool over_resize_grip = pointer_over_column_resize_grip();
        SetCursor(LoadCursor(nullptr, over_resize_grip ? IDC_SIZEWE : IDC_ARROW));
    }
    update_text_tooltip_tracking();
    request_repaint();
    return 0;
}

// Purpose: Resolve the column resize cursor without unrelated state copies or native window/GDI calls under lock.
// Inputs: Current pointer position, cached DPI/layout and mutex-protected queue/history state.
// Outputs: Returns true for an eligible Queue/History header grip; native cursor updates remain with the caller.
bool MainWindow::pointer_over_column_resize_grip() {
    const RECT content = content_rect();
    std::lock_guard lock(mutex_);
    if (state_.extract_overwrite_prompt_visible || state_.license_notices_dialog_visible) {
        return false;
    }
    if (state_.page == Page::Queue) {
        const auto layout = queue_layout(content);
        const int header_bottom = layout.table.top + scale(kQueueHeaderHeight);
        if (mouse_position_.y >= layout.table.top && mouse_position_.y < header_bottom) {
            const RECT header_row{layout.table.left, layout.table.top, layout.table.right, header_bottom};
            const auto columns =
                queue_column_layout(queue_columns_table(layout.table, state_.queued_paths.size()), header_row);
            return std::ranges::any_of(columns.resize_grips, [this](const RECT& grip) {
                return contains_point(grip, mouse_position_.x, mouse_position_.y);
            });
        }
    } else if (state_.page == Page::History) {
        const RECT table = history_table_rect(content);
        const int header_bottom = table.top + scale(kQueueHeaderHeight);
        if (mouse_position_.y >= table.top && mouse_position_.y < header_bottom) {
            const auto visible = filtered_history_indices(state_);
            const RECT columns_table = history_columns_table(table, visible.size());
            const RECT header_row{table.left, table.top, table.right, header_bottom};
            const auto columns = history_column_layout(columns_table, header_row);
            return std::ranges::any_of(columns.resize_grips, [this](const RECT& grip) {
                return contains_point(grip, mouse_position_.x, mouse_position_.y);
            });
        }
    }
    return false;
}

// Purpose: Clear pointer hover state after the cursor leaves the client area.
// Inputs: None; uses current capture state.
// Outputs: Updates mouse state and returns the handled Win32 result.
LRESULT MainWindow::handle_mouse_leave() {
    mouse_inside_client_ = false;
    if (!mouse_capture_active_) {
        primary_mouse_down_ = false;
        preview_drag_offset_ = -1;
    }
    mouse_tracking_ = false;
    KillTimer(hwnd_, kTextTooltipTimer);
    text_tooltip_cell_active_ = false;
    text_tooltip_visible_ = false;
    text_tooltip_text_.clear();
    request_repaint();
    return 0;
}

// Purpose: Decide whether a text value overflows the visible cell.
// Inputs: `text` is rendered in `cell` with `font`.
// Outputs: Returns true when the text would be ellipsized.
bool MainWindow::text_overflows_cell(std::wstring_view text, const RECT& cell, HFONT font) const {
    if (text.empty() || cell.right <= cell.left) {
        return false;
    }
    return text_width(text, font) > (cell.right - cell.left);
}

// Purpose: Measure text with an existing GDI font.
// Inputs: `text` is UTF-16 content and `font` is one of the window-owned fonts.
// Outputs: Returns the text width in physical pixels, or zero when measurement is unavailable.
int MainWindow::text_width(std::wstring_view text, HFONT font) const {
    if (text.empty() || font == nullptr) {
        return 0;
    }
    HDC dc = GetDC(hwnd_);
    if (dc == nullptr) {
        return 0;
    }
    HGDIOBJ previous = SelectObject(dc, font);
    SIZE size{};
    const BOOL measured =
        GetTextExtentPoint32W(dc, text.data(), static_cast<int>(std::min<std::size_t>(text.size(), INT_MAX)), &size);
    SelectObject(dc, previous);
    ReleaseDC(hwnd_, dc);
    return measured == FALSE ? 0 : size.cx;
}

// Purpose: Return the ellipsized text under the current mouse, if any.
// Inputs: None; uses current page layout, queue/form state, and selected fonts.
// Outputs: Returns true with cell/text set only for eligible truncated text targets.
bool MainWindow::text_tooltip_candidate_at_mouse(RECT& cell, std::wstring& text) {
    if (!mouse_inside_client_ || primary_mouse_down_) {
        return false;
    }
    const RECT content = content_rect();
    std::optional<TextTooltipSource> source;
    {
        std::lock_guard lock(mutex_);
        if (state_.extract_overwrite_prompt_visible || state_.license_notices_dialog_visible) {
            return false;
        }
        source = queue_text_tooltip_source_at_mouse(state_, content);
        if (!source) {
            source = history_text_tooltip_source_at_mouse(state_, content);
        }
        if (!source) {
            source = field_text_tooltip_source_at_mouse(state_, content);
        }
    }
    if (!source) {
        return false;
    }
    cell = source->cell;
    // Native folder lookup and GDI measurement can run only after the borrowed state has been released.
    switch (source->kind) {
    case TextTooltipSource::Kind::Literal:
        text = std::move(source->text);
        break;
    case TextTooltipSource::Kind::CompressionDestination:
        text = current_user_downloads_directory().wstring();
        break;
    case TextTooltipSource::Kind::ExtractionDestination:
        text = default_extraction_output_directory().wstring();
        break;
    }
    return text_overflows_cell(text, cell, tiny_font_);
}

// Purpose: Own only the hovered Queue value before releasing its borrowed state.
// Inputs: Mutex-protected state and physical-pixel content bounds; layout uses cached UI-thread geometry.
// Outputs: An owned text/cell projection or no candidate, with no GDI, shell calls or whole-state copy.
std::optional<MainWindow::TextTooltipSource> MainWindow::queue_text_tooltip_source_at_mouse(const UiState& state,
                                                                                            const RECT& content) {
    if (state.page != Page::Queue || state.queued_paths.empty()) {
        return std::nullopt;
    }
    const auto layout = queue_layout(content);
    const int header_bottom = layout.table.top + scale(kQueueHeaderHeight);
    const int row_height = scale(kQueueRowHeight);
    const RECT columns_table = queue_columns_table(layout.table, state.queued_paths.size());
    if (row_height <= 0 || mouse_position_.y < header_bottom || mouse_position_.y >= layout.table.bottom ||
        mouse_position_.x >= columns_table.right) {
        return std::nullopt;
    }
    const int first_visible_row =
        std::clamp(queue_scroll_first_row_, 0, queue_max_scroll_offset(layout.table, state.queued_paths.size()));
    const int visible_index = (mouse_position_.y - header_bottom) / row_height;
    const int row_index = first_visible_row + visible_index;
    if (row_index < 0 || row_index >= static_cast<int>(state.queued_paths.size())) {
        return std::nullopt;
    }
    const RECT row{columns_table.left, header_bottom + (visible_index * row_height), columns_table.right,
                   header_bottom + ((visible_index + 1) * row_height)};
    const auto columns = queue_column_layout(columns_table, row);
    const auto& path = state.queued_paths[static_cast<std::size_t>(row_index)];
    const RECT name_cell = inset_rect(columns.name, scale(8), 0);
    const RECT path_cell = inset_rect(columns.path, scale(8), 0);
    if (contains_point(name_cell, mouse_position_.x, mouse_position_.y)) {
        auto value = path.filename().wstring();
        return TextTooltipSource{name_cell, std::move(value)};
    }
    if (contains_point(path_cell, mouse_position_.x, mouse_position_.y)) {
        auto value = path.wstring();
        return TextTooltipSource{path_cell, std::move(value)};
    }
    return std::nullopt;
}

// Purpose: Own only the hovered History value before releasing its borrowed state.
// Inputs: Mutex-protected state and physical-pixel content bounds; layout uses cached UI-thread geometry.
// Outputs: An owned text/cell projection or no candidate, with no GDI, shell calls or whole-history copy.
std::optional<MainWindow::TextTooltipSource> MainWindow::history_text_tooltip_source_at_mouse(const UiState& state,
                                                                                              const RECT& content) {
    if (state.page != Page::History || state.history.empty()) {
        return std::nullopt;
    }
    const RECT table = history_table_rect(content);
    const int header_bottom = table.top + scale(kQueueHeaderHeight);
    const int row_height = scale(kQueueRowHeight);
    const auto visible = filtered_history_indices(state);
    const RECT columns_table = history_columns_table(table, visible.size());
    if (row_height <= 0 || mouse_position_.y < header_bottom || mouse_position_.y >= table.bottom ||
        mouse_position_.x >= columns_table.right) {
        return std::nullopt;
    }
    const int first_visible_row =
        std::clamp(history_scroll_first_row_, 0, history_max_scroll_offset(table, visible.size()));
    const int visible_index = (mouse_position_.y - header_bottom) / row_height;
    const int filtered_index = first_visible_row + visible_index;
    if (filtered_index < 0 || filtered_index >= static_cast<int>(visible.size())) {
        return std::nullopt;
    }
    const RECT row{columns_table.left, header_bottom + (visible_index * row_height), columns_table.right,
                   header_bottom + ((visible_index + 1) * row_height)};
    const auto columns = history_column_layout(columns_table, row);
    const auto& entry = state.history[visible[static_cast<std::size_t>(filtered_index)]];
    const RECT name_cell = inset_rect(columns.archive_name, scale(8), 0);
    const RECT path_cell = inset_rect(columns.archive_path, scale(8), 0);
    if (contains_point(name_cell, mouse_position_.x, mouse_position_.y)) {
        auto value = widen(entry.archive_name);
        return TextTooltipSource{name_cell, std::move(value)};
    }
    if (contains_point(path_cell, mouse_position_.x, mouse_position_.y)) {
        auto value = widen(entry.archive_path);
        return TextTooltipSource{path_cell, std::move(value)};
    }
    return std::nullopt;
}

// Purpose: Project only the hovered form value without native folder lookup or text measurement.
// Inputs: Mutex-protected state, cached layout and physical-pixel content bounds.
// Outputs: Owned text/cell or an explicit default-directory selection; no unrelated field evaluation.
std::optional<MainWindow::TextTooltipSource> MainWindow::field_text_tooltip_source_at_mouse(const UiState& state,
                                                                                            const RECT& content) {
    RECT archive_field{};
    RECT destination_field{};
    if (state.page == Page::Compress) {
        const auto layout = compress_layout(content);
        archive_field = layout.archive_name;
        destination_field = layout.destination;
    } else if (state.page == Page::Extract) {
        if (state.extract_preview) {
            return extract_preview_tooltip(state, content);
        }
        const auto layout = extract_layout(content);
        archive_field = layout.archive;
        destination_field = layout.destination;
    } else {
        return std::nullopt;
    }
    const RECT archive_cell = field_value_cell(archive_field, false);
    if (contains_point(archive_cell, mouse_position_.x, mouse_position_.y)) {
        auto value = state.page == Page::Compress
                         ? compression_output_filename_for(state)
                         : selected_extract_archive_text(selected_extract_archive_paths(state));
        return TextTooltipSource{archive_cell, std::move(value)};
    }
    const RECT destination_cell = field_value_cell(destination_field, false);
    if (!contains_point(destination_cell, mouse_position_.x, mouse_position_.y)) {
        return std::nullopt;
    }
    if (!state.destination_directory.empty()) {
        return TextTooltipSource{destination_cell, state.destination_directory.wstring()};
    }
    const auto kind = state.page == Page::Compress ? TextTooltipSource::Kind::CompressionDestination
                                                   : TextTooltipSource::Kind::ExtractionDestination;
    return TextTooltipSource{destination_cell, {}, kind};
}

// Purpose: Resolve the drawn value area inside a labeled field.
// Inputs: `field` is the full labeled field rectangle and `select` reserves space for a dropdown arrow when true.
// Outputs: Returns the value text rectangle used by both drawing and tooltip hit testing.
RECT MainWindow::field_value_cell(const RECT& field, bool select) const {
    const RECT box{field.left, field.top + scale(20), field.right, field.bottom};
    return RECT{box.left + scale(10), box.top, box.right - scale(select ? 30 : 10), box.bottom};
}

// Purpose: Update delayed text-tooltip tracking from the current mouse position.
// Inputs: None; reads current page, eligible text cells, and mouse coordinates.
// Outputs: Arms, hides, or preserves the tooltip timer based on ellipsized hover state.
void MainWindow::update_text_tooltip_tracking() {
    RECT candidate_cell{};
    std::wstring candidate_text;
    if (!text_tooltip_candidate_at_mouse(candidate_cell, candidate_text)) {
        KillTimer(hwnd_, kTextTooltipTimer);
        if (text_tooltip_cell_active_ || text_tooltip_visible_) {
            text_tooltip_cell_active_ = false;
            text_tooltip_visible_ = false;
            text_tooltip_text_.clear();
            request_repaint();
        }
        return;
    }
    const bool same_cell = text_tooltip_cell_active_ && EqualRect(&text_tooltip_cell_, &candidate_cell) != FALSE &&
                           text_tooltip_text_ == candidate_text;
    const bool same_point =
        text_tooltip_anchor_point_.x == mouse_position_.x && text_tooltip_anchor_point_.y == mouse_position_.y;
    if (same_cell && same_point) {
        return;
    }
    text_tooltip_cell_ = candidate_cell;
    text_tooltip_anchor_point_ = mouse_position_;
    text_tooltip_cell_active_ = true;
    text_tooltip_visible_ = false;
    text_tooltip_text_ = std::move(candidate_text);
    KillTimer(hwnd_, kTextTooltipTimer);
    SetTimer(hwnd_, kTextTooltipTimer, kTextTooltipDelayMs, nullptr);
    request_repaint();
}

// Purpose: Handle primary-button press using the same geometry as rendering.
// Inputs: `lparam` contains client-coordinate click position from `WM_LBUTTONDOWN`.
// Outputs: Updates capture/pressed state, dispatches page or content clicks, and returns the handled Win32 result.
LRESULT MainWindow::handle_primary_mouse_down(LPARAM lparam) {
    // Use the same scaled geometry for hit testing that the renderer uses, so
    // high-DPI displays do not create visual/click drift.
    const int x = GET_X_LPARAM(lparam);
    const int y = GET_Y_LPARAM(lparam);
    mouse_position_ = POINT{x, y};
    mouse_inside_client_ = true;
    primary_mouse_down_ = true;
    SetCapture(hwnd_);
    mouse_capture_active_ = true;
    request_repaint();

    bool overwrite_modal_visible = false;
    bool license_modal_visible = false;
    {
        std::lock_guard lock(mutex_);
        overwrite_modal_visible = state_.extract_overwrite_prompt_visible;
        license_modal_visible = state_.license_notices_dialog_visible;
    }
    if (license_modal_visible) {
        (void)handle_license_notices_dialog_click(x, y);
        return 0;
    }
    if (overwrite_modal_visible) {
        (void)handle_extract_overwrite_prompt_click(x, y);
        return 0;
    }

    const int rail_width = scale(kRailWidth);
    const int top_bar = scale(kTopBar);
    if (y < top_bar) {
        close_active_dropdown();
    } else if (x < rail_width) {
        const int nav_top = top_bar + scale(10);
        const int item_height = scale(63);
        const int item = item_height > 0 ? (y - nav_top) / item_height : -1;
        if (item >= 0 && item < 8) {
            close_active_dropdown();
            set_page(static_cast<Page>(item));
        }
    } else {
        (void)handle_content_click(x, y);
    }
    return 0;
}

// Purpose: Handle primary-button release and trigger the shared command release pulse.
// Inputs: `lparam` contains client-coordinate release position from `WM_LBUTTONUP`.
// Outputs: Releases capture, updates mouse state, queues animation, and returns the handled Win32 result.
LRESULT MainWindow::handle_primary_mouse_up(LPARAM lparam) {
    mouse_position_ = POINT{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    primary_mouse_down_ = false;
    preview_drag_offset_ = -1;
    const bool deferred_command_released = release_deferred_mouse_command(mouse_position_);
    if (mouse_capture_active_) {
        ReleaseCapture();
        mouse_capture_active_ = false;
    }
    end_queue_column_resize();
    end_history_column_resize();
    end_queue_scroll_drag();
    end_history_scroll_drag();
    end_history_details_scroll_drag();
    end_license_notices_scroll_drag();
    if (!deferred_command_released && mouse_inside_client_) {
        start_button_release_animation(mouse_position_);
    }
    request_repaint();
    return 0;
}

// Purpose: Record a command button action that must execute only after a valid mouse release.
// Inputs: `command` identifies the action and `rect` is the command button pressed on mouse down.
// Outputs: Stores the pending command and its release hit-test rectangle.
void MainWindow::arm_deferred_mouse_command(DeferredMouseCommand command, const RECT& rect) {
    pending_mouse_command_ = command;
    pending_mouse_command_rect_ = rect;
}

// Purpose: Consume a pending command when mouse-up occurs inside its original command rectangle.
// Inputs: `point` is the mouse-up client coordinate.
// Outputs: Starts the normal button release pulse and schedules the command, or discards it on cancel.
bool MainWindow::release_deferred_mouse_command(POINT point) {
    if (pending_mouse_command_ == DeferredMouseCommand::None) {
        return false;
    }
    const DeferredMouseCommand command = pending_mouse_command_;
    const RECT rect = pending_mouse_command_rect_;
    pending_mouse_command_ = DeferredMouseCommand::None;
    pending_mouse_command_rect_ = RECT{};
    if (!contains_point(rect, point.x, point.y)) {
        request_repaint();
        return true;
    }
    start_button_release_animation(point);
    schedule_deferred_mouse_command(command);
    return true;
}

// Purpose: Execute a command after its button release pulse has had a visible frame.
// Inputs: `command` is the deferred action to execute.
// Outputs: Arms a short timer that dispatches the command on the UI thread.
void MainWindow::schedule_deferred_mouse_command(DeferredMouseCommand command) {
    delayed_mouse_command_ = command;
    SetTimer(hwnd_, kDeferredCommandTimer, 85, nullptr);
}

// Purpose: Dispatch any command delayed behind command-button release feedback.
// Inputs: None.
// Outputs: Executes the pending command and clears deferred state.
void MainWindow::run_deferred_mouse_command() {
    KillTimer(hwnd_, kDeferredCommandTimer);
    const DeferredMouseCommand command = delayed_mouse_command_;
    delayed_mouse_command_ = DeferredMouseCommand::None;
    switch (command) {
    case DeferredMouseCommand::ShowLicenseNotices:
        show_license_notices_dialog();
        break;
    case DeferredMouseCommand::CloseLicenseNotices:
        close_license_notices_dialog();
        break;
    case DeferredMouseCommand::None:
        request_repaint();
        break;
    }
}

// Purpose: Normalize mouse state after Windows changes capture ownership.
// Inputs: None.
// Outputs: Clears pressed/capture flags and returns the handled Win32 result.
LRESULT MainWindow::handle_capture_changed() {
    primary_mouse_down_ = false;
    preview_drag_offset_ = -1;
    mouse_capture_active_ = false;
    pending_mouse_command_ = DeferredMouseCommand::None;
    pending_mouse_command_rect_ = RECT{};
    end_queue_column_resize();
    end_history_column_resize();
    end_queue_scroll_drag();
    end_history_scroll_drag();
    end_history_details_scroll_drag();
    end_license_notices_scroll_drag();
    request_repaint();
    return 0;
}

// Purpose: Scroll the Queue table with native mouse-wheel semantics.
// Inputs: `wparam` contains wheel delta and `lparam` contains screen coordinates.
// Outputs: Updates the first visible Queue row when the pointer is over an overflowing Queue table.
LRESULT MainWindow::handle_mouse_wheel(WPARAM wparam, LPARAM lparam) {
    POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    ScreenToClient(hwnd_, &point);
    UiState state;
    {
        std::lock_guard lock(mutex_);
        state = state_;
    }
    if (state.extract_preview && contains_point(extract_preview_rows_rect(content_rect()), point.x, point.y)) {
        preview_wheel_delta_remainder_ += GET_WHEEL_DELTA_WPARAM(wparam);
        const int steps = preview_wheel_delta_remainder_ / WHEEL_DELTA;
        preview_wheel_delta_remainder_ %= WHEEL_DELTA;
        if (steps != 0) {
            move_extract_preview_row(-3 * steps, true);
        }
        return 0;
    }
    if (state.license_notices_dialog_visible) {
        const int delta = GET_WHEEL_DELTA_WPARAM(wparam);
        license_notices_wheel_pixel_remainder_ +=
            -static_cast<double>(delta) / static_cast<double>(WHEEL_DELTA) * static_cast<double>(scale(52));
        const int pixels = static_cast<int>(std::trunc(license_notices_wheel_pixel_remainder_));
        license_notices_wheel_pixel_remainder_ -= static_cast<double>(pixels);
        if (pixels != 0) {
            (void)scroll_license_notices_dialog(pixels);
        }
        return 0;
    }
    if (state.active_dropdown != DropdownId::None) {
        const auto layout = dropdown_layout(state.active_dropdown, content_rect(),
                                            static_cast<int>(dropdown_options(state.active_dropdown, state).size()));
        if (contains_point(layout.menu, point.x, point.y)) {
            dropdown_wheel_delta_remainder_ += GET_WHEEL_DELTA_WPARAM(wparam);
            const int steps = dropdown_wheel_delta_remainder_ / WHEEL_DELTA;
            dropdown_wheel_delta_remainder_ %= WHEEL_DELTA;
            if (steps != 0) {
                scroll_dropdown_rows(state.active_dropdown, -steps * 3);
            }
        }
        return 0;
    }
    if (state.page == Page::Queue && !state.queued_paths.empty()) {
        const auto layout = queue_layout(content_rect());
        if (!contains_point(layout.table, point.x, point.y) ||
            queue_max_scroll_offset(layout.table, state.queued_paths.size()) == 0) {
            return DefWindowProcW(hwnd_, WM_MOUSEWHEEL, wparam, lparam);
        }
        queue_wheel_delta_remainder_ += GET_WHEEL_DELTA_WPARAM(wparam);
        const int wheel_steps = queue_wheel_delta_remainder_ / WHEEL_DELTA;
        queue_wheel_delta_remainder_ %= WHEEL_DELTA;
        if (wheel_steps != 0) {
            (void)scroll_queue_rows(-wheel_steps * 3);
        }
        return 0;
    }
    if (state.page == Page::History && !state.history.empty()) {
        const auto layout = history_layout(content_rect());
        if (contains_point(layout.details, point.x, point.y)) {
            const int delta = GET_WHEEL_DELTA_WPARAM(wparam);
            history_details_wheel_pixel_remainder_ +=
                -static_cast<double>(delta) / static_cast<double>(WHEEL_DELTA) * static_cast<double>(scale(52));
            const int pixels = static_cast<int>(std::trunc(history_details_wheel_pixel_remainder_));
            history_details_wheel_pixel_remainder_ -= static_cast<double>(pixels);
            if (pixels != 0) {
                (void)scroll_history_details(pixels);
            }
            return 0;
        }
        const RECT table = layout.table;
        const auto visible = filtered_history_indices(state);
        if (!contains_point(table, point.x, point.y) || history_max_scroll_offset(table, visible.size()) == 0) {
            return DefWindowProcW(hwnd_, WM_MOUSEWHEEL, wparam, lparam);
        }
        history_wheel_delta_remainder_ += GET_WHEEL_DELTA_WPARAM(wparam);
        const int wheel_steps = history_wheel_delta_remainder_ / WHEEL_DELTA;
        history_wheel_delta_remainder_ %= WHEEL_DELTA;
        if (wheel_steps != 0) {
            (void)scroll_history_rows(-wheel_steps * 3);
        }
        return 0;
    }
    return DefWindowProcW(hwnd_, WM_MOUSEWHEEL, wparam, lparam);
}

}  // namespace flitzzip::app

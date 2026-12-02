#include "app/main_window_impl.hpp"

#include "app/extract_preview.hpp"

namespace flitzzip::app {
namespace {

constexpr int kPreviewRowHeight = 28;

int visible_preview_rows(const RECT& rows, int row_height) {
    return std::max(1, static_cast<int>(rows.bottom - rows.top) / row_height);
}

std::wstring_view destination_label(DestinationStatus status) {
    switch (status) {
    case DestinationStatus::Available:
        return L"New";
    case DestinationStatus::ExistingDirectory:
        return L"Use folder";
    case DestinationStatus::ExistingFile:
        return L"File exists";
    case DestinationStatus::ConflictingType:
        return L"Type conflict";
    case DestinationStatus::BlockedParent:
        return L"Blocked parent";
    case DestinationStatus::ReparsePoint:
        return L"Reparse point";
    case DestinationStatus::ReplaceExistingFile:
        return L"Replace file";
    case DestinationStatus::SourceArchive:
        return L"Source archive";
    }
    throw ArchiveError("unknown preview destination status");
}

std::wstring group_status(const ExtractPreviewArchive& group) {
    if (!group.error.empty()) {
        return widen(group.error);
    }
    if (!group.inspection) {
        return L"Contents unavailable for this format";
    }
    const auto& inspection = *group.inspection;
    const auto& plan = *inspection.destination;
    std::wstring result = std::to_wstring(group.total_members) + (group.total_members == 1 ? L" entry" : L" entries");
    if (group.total_members != inspection.inventory.members.size()) {
        result += L" (" + std::to_wstring(inspection.inventory.members.size()) + L" shown)";
    }
    if (plan.root != DestinationStatus::Available && plan.root != DestinationStatus::ExistingDirectory) {
        result += L"  /  Destination: ";
        result += destination_label(plan.root);
    }
    if (plan.blocked_members) {
        result += L"  /  Blocked: " + std::to_wstring(plan.blocked_members);
    }
    if (plan.replacement_members.value_or(0) != 0) {
        result += L"  /  Replacements: " + std::to_wstring(*plan.replacement_members);
    }
    return result;
}

}  // namespace

// The painted details and accessible name describe the same complete path, byte count and destination state.
std::wstring extract_preview_row_description(const ExtractPreview& view, std::size_t row) {
    const auto& group = view.archive_at_row(row);
    const auto local = static_cast<std::size_t>(row) - group.first_row;
    std::wstring detail = group.source.wstring() + L"  \u2192  " + group.destination.wstring() + L"\n";
    if (local == 0) {
        detail += group_status(group);
        if (group.inspection) {
            const auto& inventory = group.inspection->inventory;
            detail += L"  /  Member payload checks: " + std::to_wstring(inventory.checked_member_payloads);
            if (inventory.compression_stream_validated) {
                detail += L"  /  Compression stream checked";
            }
        }
    } else {
        const auto& entry = group.inspection->inventory.members[local - 1];
        detail += widen(entry.path) + (entry.directory ? L"  /  Folder  /  " : L"  /  File  /  ") +
                  std::to_wstring(entry.size) + L" bytes  /  ";
        detail += destination_label(group.inspection->destination->members[local - 1]);
    }
    return detail;
}

// Capture the same queue and destination used by extraction. Only the matching request may publish a view.
void MainWindow::start_extract_preview() {
    ExtractJobRequest request;
    {
        std::lock_guard lock(mutex_);
        if (operation_running(state_)) {
            return;
        }
        request.archives = selected_extract_archive_paths(state_);
        request.output = state_.destination_directory;
        request.name_encoding = selected_name_encoding(state_).encoding;
        request.overwrite = state_.overwrite;
    }
    if (request.archives.empty()) {
        return;
    }
    const auto output = request.output.empty() ? default_extraction_output_directory() : request.output;
    preview_wheel_delta_remainder_ = 0;
    preview_drag_offset_ = -1;
    keyboard_focus_.select({FocusTargetKind::ExtractPreviewRows, {}});
    run_job(
        [this, request = std::move(request), output] {
            const auto checkpoint = [this] {
                if (operation_cancel_requested_.load()) {
                    throw ArchiveError("operation cancelled");
                }
            };
            auto result = std::make_shared<ExtractPreview>(preview_extract_archives(
                request.archives, output, request.name_encoding, request.overwrite, checkpoint));
            std::lock_guard lock(mutex_);
            if (!operation_cancel_requested_.load() && state_.page == Page::Extract &&
                state_.destination_directory == request.output && state_.overwrite == request.overwrite &&
                selected_name_encoding(state_).encoding == request.name_encoding &&
                selected_extract_archive_paths(state_) == request.archives) {
                state_.extract_preview = std::move(result);
                state_.preview_first_row = 0;
                state_.preview_row = 0;
            }
        },
        "Inspecting archive contents", OperationKind::Extract);
}

void MainWindow::close_extract_preview() {
    preview_drag_offset_ = -1;
    {
        std::lock_guard lock(mutex_);
        state_.extract_preview.reset();
        keyboard_focus_.select({FocusTargetKind::ExtractPreviewOpen, {}});
    }
    request_repaint();
}

RECT MainWindow::extract_preview_rows_rect(const RECT& content) const {
    const auto area = extract_layout(content).area;
    const LONG top = area.top + scale(76);
    return {area.left, top, area.right, std::max(top, area.bottom - scale(84))};
}

RECT MainWindow::extract_preview_scroll_track(const RECT& rows) const {
    return {rows.right - scale(kQueueScrollbarWidth) - scale(5), rows.top + scale(3), rows.right - scale(5),
            rows.bottom - scale(3)};
}

// Copy the same bounded inventory used by painting. Screen-reader requests and WinEvents never hold the UI lock.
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
                layout.form = !layout.preview && can_start_extract(state_);
                layout.first_row = state_.preview_first_row;
                layout.selected_row = state_.preview_row;
            }
            if (!layout.preview) {
                layout.page = state_.page;
                layout.navigation_locked = state_.active_operation != OperationKind::Idle;
            }
            if (layout.form) {
                layout.destination = state_.destination_directory.wstring();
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
            MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT*>(&rect), 2);
        }
        layout.focused_child = !has_focus ? -1
                                          : (modal_focus_index_ == 0 ? RestoreAccessibility::prompt_allow
                                                                     : RestoreAccessibility::prompt_cancel);
    } else if (layout.form || layout.preview) {
        const auto content = content_rect();
        const auto controls = extract_layout(content);
        layout.button = layout.preview ? controls.start : controls.stop;
        if (!layout.preview) {
            layout.controls = {controls.stop, controls.start, controls.destination};
            if (layout.destination.empty()) {
                layout.destination = default_extraction_output_directory().wstring();
            }
            for (auto& rect : layout.controls) {
                MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT*>(&rect), 2);
            }
        }
        layout.rows = extract_preview_rows_rect(content);
        layout.row_height = scale(kPreviewRowHeight);
        layout.visible_rows = visible_preview_rows(layout.rows, layout.row_height);
        if (layout.preview) {
            const auto count = static_cast<int>(layout.preview->row_count);
            layout.first_row = std::clamp(layout.first_row, 0, std::max(0, count - layout.visible_rows));
            if (count > layout.visible_rows) {
                layout.rows.right = extract_preview_scroll_track(layout.rows).left - scale(3);
            }
        }
        for (auto* rect : {&layout.button, &layout.rows}) {
            MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT*>(rect), 2);
        }
        layout.focused_child = -1;
        if (has_focus) {
            const std::array targets{
                FocusTarget{layout.preview ? FocusTargetKind::ExtractPreviewClose : FocusTargetKind::ExtractPreviewOpen,
                            {}},
                FocusTarget{layout.preview ? FocusTargetKind::ExtractPreviewRows : FocusTargetKind::ExtractStart, {}},
                FocusTarget{FocusTargetKind::ExtractDestination, {}}};
            const auto focus = keyboard_focus_.position(targets);
            if (layout.preview && focus == 1) {
                layout.focused_child = RestoreAccessibility::first_row_child + layout.selected_row;
            } else if (focus && (!layout.preview || *focus == 0)) {
                layout.focused_child = static_cast<LONG>(*focus + 1);
            } else {
                layout.focused_child = CHILDID_SELF;
            }
        }
    }
    if (layout.page) {
        layout.navigation = navigation_rail();
        MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT*>(&layout.navigation.bounds), 2);
        if (has_focus) {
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
        MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT*>(&layout.client), 2);
    }
    restore_accessibility_.update(hwnd_, std::move(layout), notify);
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

// Project a hovered path without copying rows, reading files or measuring text under the window lock.
std::optional<MainWindow::TextTooltipSource> MainWindow::extract_preview_tooltip(const UiState& state,
                                                                                 const RECT& content) const {
    const auto rows = extract_preview_rows_rect(content);
    if (!contains_point(rows, mouse_position_.x, mouse_position_.y)) {
        return std::nullopt;
    }
    const int height = scale(kPreviewRowHeight);
    const int visible = visible_preview_rows(rows, height);
    const int count = static_cast<int>(state.extract_preview->row_count);
    const int first = std::clamp(state.preview_first_row, 0, std::max(0, count - visible));
    const int slot = (mouse_position_.y - rows.top) / height;
    if (slot >= visible || first + slot >= count) {
        return std::nullopt;
    }
    const auto width =
        count > visible ? extract_preview_scroll_track(rows).left - scale(3) - rows.left : rows.right - rows.left;
    const auto percent = rows.right - rows.left >= scale(560) ? 52 : 64;
    const auto top = rows.top + slot * height;
    const RECT cell{rows.left + scale(6), top, rows.left + width * percent / 100 - scale(4), top + height};
    if (!contains_point(cell, mouse_position_.x, mouse_position_.y)) {
        return std::nullopt;
    }
    const auto index = static_cast<std::size_t>(first + slot);
    const auto& group = state.extract_preview->archive_at_row(index);
    const auto offset = index - group.first_row;
    return TextTooltipSource{cell, offset ? widen(group.inspection->inventory.members[offset - 1].path)
                                          : group.source.wstring()};
}

// The snapshot is immutable. Resolve strings and destination states for visible rows only.
void MainWindow::draw_extract_preview(HDC dc, const RECT& rect, const UiState& state) {
    const auto& view = *state.extract_preview;
    const auto layout = extract_layout(rect);
    const auto rows = extract_preview_rows_rect(rect);
    const int height = scale(kPreviewRowHeight);
    const int capacity = visible_preview_rows(rows, height);
    const int count = static_cast<int>(view.row_count);
    const int first = std::clamp(state.preview_first_row, 0, std::max(0, count - capacity));
    const int max_offset = std::max(0, count - capacity);
    const RECT track = extract_preview_scroll_track(rows);
    const LONG text_right = max_offset ? track.left - scale(3) : rows.right;
    SelectObject(dc, title_font_);
    draw_text(dc, page_title_rect(layout.area), L"Archive contents", kText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_button(dc, layout.start, L"Back", false);
    SelectObject(dc, small_font_);
    const auto cell = [&](const RECT& row, int from, int to, std::wstring_view text, COLORREF color) {
        const auto width = row.right - row.left;
        const RECT bounds{row.left + width * from / 100 + scale(6), row.top, row.left + width * to / 100 - scale(4),
                          row.bottom};
        draw_text(dc, bounds, text, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    const RECT header{rows.left, rows.top - height, text_right, rows.top};
    fill_rect(dc, header, kPanel3);
    const bool wide = rows.right - rows.left >= scale(560);
    const int name_end = wide ? 52 : 64;
    const int status_start = wide ? 79 : name_end;
    cell(header, 0, name_end, L"Archive / member", kText);
    if (wide) {
        cell(header, name_end, 64, L"Kind", kText);
        cell(header, 64, status_start, L"Bytes", kText);
    }
    cell(header, status_start, 100, L"Destination", kText);
    fill_rect(dc, rows, kPanel);
    for (int i = first; i < std::min(count, first + capacity); ++i) {
        const LONG top = rows.top + (i - first) * height;
        const RECT row{rows.left, top, text_right, std::min<LONG>(rows.bottom, top + height)};
        const auto& group = view.archive_at_row(i);
        const auto local = static_cast<std::size_t>(i) - group.first_row;
        if (i == state.preview_row) {
            fill_rect(dc, row, kPanel3);
            stroke_rect(dc, row, kInfo);
        }
        if (local == 0) {
            cell(row, 0, name_end, group.source.filename().wstring(), kText);
            cell(row, name_end, 100, group_status(group), group.inspection ? kMuted : kWarn);
            continue;
        }
        const auto& inspection = *group.inspection;
        const auto& entry = inspection.inventory.members[local - 1];
        cell(row, 0, name_end, widen(entry.path), kText);
        if (wide) {
            cell(row, name_end, 64, entry.directory ? L"Folder" : L"File", kMuted);
            cell(row, 64, status_start, std::to_wstring(entry.size), kMuted);
        }
        cell(row, status_start, 100, destination_label(inspection.destination->members[local - 1]), kText);
    }
    if (max_offset) {
        fill_round_rect(dc, track, kPanel2, scale(5));
        const auto thumb = row_scrollbar_thumb(track, view.row_count, max_offset, first);
        fill_round_rect(dc, thumb, interactive_fill(kSubtle, thumb), scale(5));
    }
    if (count == 0) {
        return;
    }
    const auto detail = extract_preview_row_description(view, state.preview_row);
    const RECT details{rows.left + scale(6), rows.bottom + scale(4), layout.start.left - scale(10), layout.area.bottom};
    draw_text(dc, details, detail, kText, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
}

void MainWindow::move_extract_preview_row(int offset, bool scroll_view, bool focus_rows) {
    const auto rows = extract_preview_rows_rect(content_rect());
    const int visible = visible_preview_rows(rows, scale(kPreviewRowHeight));
    {
        std::lock_guard lock(mutex_);
        if (!state_.extract_preview || state_.extract_preview->row_count == 0) {
            return;
        }
        const int last = static_cast<int>(state_.extract_preview->row_count) - 1;
        auto& first = state_.preview_first_row;
        auto& row = state_.preview_row;
        if (scroll_view) {
            first = std::clamp(first + offset, 0, std::max(0, last + 1 - visible));
            row = std::clamp(row, first, std::min(last, first + visible - 1));
        } else {
            row = std::clamp(row + offset, 0, last);
            first = std::clamp(first, std::max(0, row + 1 - visible), row);
        }
        if (focus_rows) {
            keyboard_focus_.select({FocusTargetKind::ExtractPreviewRows, {}});
        }
    }
    request_repaint();
}

void MainWindow::update_extract_preview_scroll_drag(int y) {
    const auto rows = extract_preview_rows_rect(content_rect());
    const auto track = extract_preview_scroll_track(rows);
    const int visible = visible_preview_rows(rows, scale(kPreviewRowHeight));
    {
        std::lock_guard lock(mutex_);
        if (!state_.extract_preview || preview_drag_offset_ < 0) {
            return;
        }
        const int count = static_cast<int>(state_.extract_preview->row_count);
        const int maximum = count - visible;
        const auto thumb = row_scrollbar_thumb(track, count, maximum, state_.preview_first_row);
        const LONG travel = (track.bottom - track.top) - (thumb.bottom - thumb.top);
        if (maximum <= 0 || travel <= 0) {
            return;
        }
        const auto position = std::clamp<LONG>(y - track.top - preview_drag_offset_, 0, travel);
        const int first = static_cast<int>(static_cast<std::int64_t>(position) * maximum / travel);
        state_.preview_first_row = first;
        state_.preview_row = std::clamp(state_.preview_row, first, std::min(count - 1, first + visible - 1));
    }
    request_repaint();
}

bool MainWindow::handle_extract_preview_click(const RECT& content, int x, int y) {
    if (contains_point(extract_layout(content).start, x, y)) {
        close_extract_preview();
        return true;
    }
    const auto rows = extract_preview_rows_rect(content);
    if (contains_point(rows, x, y)) {
        const int height = scale(kPreviewRowHeight);
        const int visible = visible_preview_rows(rows, height);
        const auto track = extract_preview_scroll_track(rows);
        {
            std::lock_guard lock(mutex_);
            if (!state_.extract_preview) {
                return true;
            }
            const int count = static_cast<int>(state_.extract_preview->row_count);
            const int maximum = std::max(0, count - visible);
            const int first = std::clamp(state_.preview_first_row, 0, maximum);
            if (maximum && contains_point(track, x, y)) {
                const auto thumb = row_scrollbar_thumb(track, count, maximum, first);
                preview_drag_offset_ = contains_point(thumb, x, y) ? y - thumb.top : (thumb.bottom - thumb.top) / 2;
            } else {
                const int slot = (y - rows.top) / height;
                if (slot < visible && first + slot < count) {
                    state_.preview_row = first + slot;
                    state_.preview_first_row = first;
                }
            }
            keyboard_focus_.select({FocusTargetKind::ExtractPreviewRows, {}});
        }
        if (preview_drag_offset_ >= 0) {
            update_extract_preview_scroll_drag(y);
        } else {
            request_repaint();
        }
    }
    return true;
}

bool MainWindow::handle_extract_preview_key(WPARAM key) {
    int count = 0;
    {
        std::lock_guard lock(mutex_);
        if (!state_.extract_preview) {
            return false;
        }
        count = static_cast<int>(state_.extract_preview->row_count);
    }
    if (key == VK_ESCAPE) {
        close_extract_preview();
        return true;
    }
    constexpr std::array row_target{FocusTarget{FocusTargetKind::ExtractPreviewRows, {}}};
    if (!keyboard_focus_.position(row_target)) {
        return false;
    }
    const auto rows = extract_preview_rows_rect(content_rect());
    const int page = visible_preview_rows(rows, scale(kPreviewRowHeight));
    switch (key) {
    case VK_UP:
        move_extract_preview_row(-1, false);
        break;
    case VK_DOWN:
        move_extract_preview_row(1, false);
        break;
    case VK_PRIOR:
        move_extract_preview_row(-page, false);
        break;
    case VK_NEXT:
        move_extract_preview_row(page, false);
        break;
    case VK_HOME:
        move_extract_preview_row(-count, false);
        break;
    case VK_END:
        move_extract_preview_row(count, false);
        break;
    default:
        return false;
    }
    return true;
}

}  // namespace flitzzip::app

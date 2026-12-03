#include "app/main_window_impl.hpp"

#include <uiautomation.h>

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

// Purpose: Construct a main window controller with default UI state.
// Inputs: launcher outlives the controller and supplies archive-job and folder-worker admission.
// Outputs: Initializes lazy metadata callbacks only; the native HWND is created by `run`.
MainWindow::MainWindow(const JobThreadLauncher& launcher)
    : thread_launcher_(launcher), worker_(launcher),
      queue_metadata_(read_queue_archive_metadata, [this](const std::filesystem::path& path, bool kind_changed) {
          if (kind_changed) {
              std::lock_guard lock(folder_size_mutex_);
              folder_size_cache_.invalidate(path);
          }
          request_repaint();
      }) {}

// Purpose: Join worker threads and release GDI/GDI+ handles.
// Inputs: None.
// Outputs: Blocks until active work finishes, then frees owned native resources.
MainWindow::~MainWindow() {
    queue_metadata_.stop();
    stop_folder_size_worker();
    operation_cancel_requested_.store(true);
    worker_.join();
    shutdown_performance_monitor();
    for (HFONT font : {title_font_, body_font_, small_font_, tiny_font_, mono_font_}) {
        if (font != nullptr) {
            DeleteObject(font);
        }
    }
    if (gdiplus_token_ != 0) {
        Gdiplus::GdiplusShutdown(gdiplus_token_);
        gdiplus_token_ = 0;
    }
}

// Purpose: Register and show the native Win32 FlitzZip window.
// Inputs: Process instance, show mode, and optional complete Windows command line borrowed during startup.
// Outputs: Runs the message loop and returns the process exit code.
int MainWindow::run(HINSTANCE instance, int show_command, const wchar_t* command_line) {
    Gdiplus::GdiplusStartupInput gdiplus_startup_input{};
    if (Gdiplus::GdiplusStartup(&gdiplus_token_, &gdiplus_startup_input, nullptr) != Gdiplus::Ok) {
        gdiplus_token_ = 0;
        return 1;
    }

    refresh_gpu_status();
    const UINT initial_dpi = GetDpiForSystem();
    const DWORD style = window_style();
    RECT initial_window{0, 0, MulDiv(kDesignClientWidth, static_cast<int>(initial_dpi), 96),
                        MulDiv(kDesignClientHeight, static_cast<int>(initial_dpi), 96)};
    AdjustWindowRectExForDpi(&initial_window, style, FALSE, 0, initial_dpi);
    const int initial_width = initial_window.right - initial_window.left;
    const int initial_height = initial_window.bottom - initial_window.top;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MainWindow::window_proc;
    wc.hInstance = instance;
    wc.lpszClassName = L"FlitzZipMainWindow";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_FLITZZIP_APP));
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_FLITZZIP_APP), IMAGE_ICON,
                                               MulDiv(16, static_cast<int>(initial_dpi), 96),
                                               MulDiv(16, static_cast<int>(initial_dpi), 96), LR_DEFAULTCOLOR));
    HBRUSH class_background = CreateSolidBrush(kBg);
    wc.hbrBackground = class_background;
    if (RegisterClassExW(&wc) == 0) {
        if (class_background != nullptr) {
            DeleteObject(class_background);
        }
        return 1;
    }

    hwnd_ = CreateWindowExW(0, wc.lpszClassName, L"FlitzZip", style, CW_USEDEFAULT, CW_USEDEFAULT, initial_width,
                            initial_height, nullptr, nullptr, instance, this);
    if (hwnd_ == nullptr) {
        UnregisterClassW(wc.lpszClassName, instance);
        if (class_background != nullptr) {
            DeleteObject(class_background);
        }
        return 1;
    }

    BOOL dark = TRUE;
    COLORREF caption = RGB(31, 31, 31);
    COLORREF caption_text = RGB(238, 241, 245);
    COLORREF border = RGB(54, 72, 78);
    (void)DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    (void)DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    (void)DwmSetWindowAttribute(hwnd_, DWMWA_TEXT_COLOR, &caption_text, sizeof(caption_text));
    (void)DwmSetWindowAttribute(hwnd_, DWMWA_BORDER_COLOR, &border, sizeof(border));

    dpi_ = GetDpiForWindow(hwnd_);
    rebuild_fonts();
    fit_window_to_work_area();

    apply_startup_paths(command_line);
    ShowWindow(hwnd_, show_command);
    UpdateWindow(hwnd_);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    const int exit_code = static_cast<int>(msg.wParam);
    UnregisterClassW(wc.lpszClassName, instance);
    if (class_background != nullptr) {
        DeleteObject(class_background);
    }
    return exit_code;
}

// Purpose: Apply monitor-aware fixed-style sizing at startup and after work-area or DPI changes.
// Inputs: suggested optionally supplies Windows' proposed position; hwnd_ and dpi_ identify this window.
// Outputs: Resizes/repositions only this normal window; leaves existing geometry intact and logs OS failures.
void MainWindow::fit_window_to_work_area(const RECT* suggested) {
    if (IsIconic(hwnd_)) {
        return;
    }
    RECT current{};
    if (!GetWindowRect(hwnd_, &current)) {
        append_log_entry(LogSeverity::Warning, "Window bounds unavailable; work-area fitting deferred");
        return;
    }
    const RECT desired = suggested ? *suggested : current;
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    RECT frame{};
    if (!GetMonitorInfoW(MonitorFromRect(&desired, MONITOR_DEFAULTTONEAREST), &monitor) ||
        !AdjustWindowRectExForDpi(&frame, window_style(), FALSE, 0, dpi_)) {
        append_log_entry(LogSeverity::Warning, "Monitor or frame geometry unavailable; work-area fitting deferred");
        return;
    }
    const auto layout =
        make_window_layout(monitor.rcWork, desired, SIZE{frame.right - frame.left, frame.bottom - frame.top}, dpi_);
    if (!layout) {
        append_log_entry(LogSeverity::Warning, "Invalid monitor geometry; work-area fitting deferred");
        return;
    }
    if (!layout->minimum_fits) {
        append_log_entry(LogSeverity::Warning, "Display work area is below the 960x600-DIP minimum plus window frame");
    }
    const auto& bounds = layout->bounds;
    if (!EqualRect(&current, &bounds) &&
        !SetWindowPos(hwnd_, nullptr, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
                      SWP_NOZORDER | SWP_NOACTIVATE)) {
        append_log_entry(LogSeverity::Warning, "Window positioning failed; work-area fitting deferred");
    }
}

// Purpose: Route Win32 messages from the static window procedure to the C++ instance.
// Inputs: Standard Win32 `hwnd`, `message`, `wparam`, and `lparam` arguments.
// Outputs: Returns the message result expected by Win32.
LRESULT CALLBACK MainWindow::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    MainWindow* self = nullptr;
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = static_cast<MainWindow*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self != nullptr) {
        return self->handle_message(message, wparam, lparam);
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

// Purpose: Dispatch Win32 messages to narrow handlers while preserving default processing.
// Inputs: `message`, `wparam`, and `lparam` are the native window message payload.
// Outputs: Returns the Win32 message result for handled or defaulted messages.
LRESULT MainWindow::handle_message(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_GETOBJECT:
        if (static_cast<LONG>(lparam) == OBJID_CLIENT || static_cast<LONG>(lparam) == UiaRootObjectId) {
            update_restore_accessibility(false);
            if (const auto result = restore_accessibility_.object(hwnd_, wparam, lparam)) {
                return *result;
            }
        }
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    case RestoreAccessibility::action_message:
        route_restore_accessibility_action(wparam, lparam);
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_MOVE:
        if (restore_accessibility_.has_listener()) {
            request_repaint();
        }
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    case WM_DISPLAYCHANGE:
        back_buffer_.reset();
        fit_window_to_work_area();
        request_repaint();
        return 0;
    case WM_SETTINGCHANGE:
        if (wparam == SPI_SETWORKAREA) {
            fit_window_to_work_area();
        }
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    case WM_EXITSIZEMOVE:
        fit_window_to_work_area();
        return 0;
    case WM_DPICHANGED: {
        cancel_column_resize_for_geometry_change();
        back_buffer_.reset();
        dpi_ = HIWORD(wparam);
        rebuild_fonts();
        fit_window_to_work_area(reinterpret_cast<const RECT*>(lparam));
        request_repaint();
        return 0;
    }
    case WM_PAINT:
        paint();
        return 0;
    case WM_SIZE:
        cancel_column_resize_for_geometry_change();
        if (wparam == SIZE_MINIMIZED) {
            window_was_minimized_ = true;
            repaint_request_.acknowledge();
            return 0;
        }
        if (window_was_minimized_) {
            window_was_minimized_ = false;
            repaint_request_.acknowledge();
            fit_window_to_work_area();
            RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
        }
        request_repaint();
        return 0;
    case WM_PRINT:
    case WM_PRINTCLIENT:
        print_client(reinterpret_cast<HDC>(wparam));
        return 0;
    case WM_ERASEBKGND: {
        return 1;
    }
    case WM_MOUSEMOVE:
        return handle_mouse_move(lparam);
    case WM_MOUSEWHEEL:
        return handle_mouse_wheel(wparam, lparam);
    case WM_MOUSELEAVE:
        return handle_mouse_leave();
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTTAB | DLGC_WANTCHARS;
    case WM_KEYDOWN:
        return handle_key_down(wparam, lparam);
    case WM_LBUTTONDOWN:
        return handle_primary_mouse_down(lparam);
    case WM_LBUTTONUP:
        return handle_primary_mouse_up(lparam);
    case WM_CAPTURECHANGED:
        return handle_capture_changed();
    case WM_DROPFILES:
        return handle_drop_files(wparam);
    case WM_CREATE:
        return handle_create();
    case WM_CLOSE:
        request_window_close();
        return 0;
    case WM_APP + 1:
        repaint_request_.acknowledge();
        if (complete_window_close()) {
            return 0;
        }
        consume_worker_failure();
        show_pending_extract_overwrite_prompt();
        open_pending_operation_destination();
        show_pending_operation_summary();
        dismiss_unavailable_encoding_dropdown();
        update_restore_accessibility(true);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_TIMER:
        return handle_timer(wparam);
    case WM_DESTROY:
        restore_accessibility_.disconnect(hwnd_);
        return handle_destroy();
    default:
        return DefWindowProcW(hwnd_, message, wparam, lparam);
    }
}

// Purpose: Track pointer hover state and arm native leave notifications.
// Inputs: `lparam` contains client-coordinate mouse position from `WM_MOUSEMOVE`.
// Outputs: Updates hover state and returns the handled Win32 result.

}  // namespace flitzzip::app

#pragma once

// Original bounded standard-control engineering shell.
// The caller owns its operation and any outstanding worker for process life.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <string_view>

namespace flitz::ui::win32_r0 {

enum class Action { list, verify, help, cancel, close };
enum class TextResult { exact, known_refused, unknown };
class Shell;

class Client {
  public:
    virtual void action(Shell&, Action) noexcept = 0;
    virtual void tick(Shell&) noexcept = 0;
    virtual void stop_only() noexcept = 0;
    [[nodiscard]] virtual bool possible_worker() const noexcept = 0;
    [[nodiscard]] virtual bool held_unknown() const noexcept = 0;

  protected:
    virtual ~Client() = default;
};

class Shell final {
  public:
    static constexpr std::size_t input_cap = 240U;
    static constexpr std::size_t result_cap = 18432U;
    using Input = std::array<char16_t, input_cap>;
    Shell() = default;
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    Shell(Shell&&) = delete;
    Shell& operator=(Shell&&) = delete;

    [[nodiscard]] bool terminal() const noexcept {
        return fault_ || unknown_exit_;
    }
    void ui_unknown() noexcept {
        fault_ = true;
    }
    void close_unknown() noexcept {
        unknown_exit_ = true;
    }
    void close_known() noexcept {
        if (!terminal())
            close_requested_ = true;
    }

    [[nodiscard]] bool open(HINSTANCE instance, Client& client) noexcept {
        if (active_ != nullptr || instance == nullptr)
            return false;
        active_ = this;
        client_ = &client;
        instance_ = instance;
        busy_ = true;
        thread_ = GetCurrentThreadId();
        pid_ = GetCurrentProcessId();
        if (thread_ == 0U || pid_ == 0U)
            return false;
        WNDCLASSEXW wc{};
        wc.cbSize = static_cast<UINT>(sizeof(wc));
        wc.lpfnWndProc = window_proc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (terminal() || wc.hCursor == nullptr)
            return false;
        wc.hbrBackground = reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_WINDOW + 1));
        wc.lpszClassName = class_name;
        if (RegisterClassExW(&wc) == 0U || terminal())
            return false;
        creating_ = true;
        const HWND created =
            CreateWindowExW(WS_EX_CONTROLPARENT, class_name, L"FlitzZip - Read-only engineering", WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, 760, 580, nullptr, nullptr, instance, this);
        creating_ = false;
        if (terminal())
            return false;
        if (created == nullptr || created != window_ || !root_owned())
            return false;

        const auto font = GetStockObject(DEFAULT_GUI_FONT);
        if (terminal() || font == nullptr)
            return false;
        constexpr const wchar_t* labels[] = {L"Archive root", L"",      L"Archive file", L"",       L"&List contents",
                                             L"&Verify CRCs", L"&Help", L"&Cancel",      L"Result", L"",
                                             L"Status",       L"Cl&ose"};
        constexpr DWORD styles[] = {WS_CHILD | WS_VISIBLE,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL,
                                    WS_CHILD | WS_VISIBLE,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    WS_CHILD | WS_VISIBLE,
                                    WS_CHILD | WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
                                        ES_READONLY,
                                    WS_CHILD | WS_VISIBLE,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON};
        static_assert(sizeof(labels) / sizeof(labels[0]) == 12U && sizeof(styles) / sizeof(styles[0]) == 12U);
        for (std::size_t i = 0U; i < controls_.size(); ++i) {
            if (!root_owned())
                return false;
            const auto id = id_of(i);
            controls_[i] = CreateWindowExW(0U, classes_[i], labels[i], styles[i], 0, 0, 1, 1, window_,
                                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
            if (terminal() || !owned(i))
                return false;
            SendMessageW(controls_[i], WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
            if (terminal() || !owned(i))
                return false;
        }
        for (const auto i : {root_edit, leaf_edit}) {
            if (!owned(i))
                return false;
            SendMessageW(controls_[i], EM_SETLIMITTEXT, static_cast<WPARAM>(input_cap), 0);
            if (terminal() || !owned(i))
                return false;
        }
        ready_ = true;
        if (!set_enabled(cancel_button, false) || !layout() || !root_owned())
            return false;
        ShowWindow(window_, SW_SHOW);
        if (terminal() || !root_owned())
            return false;
        LONG_PTR style{};
        if (!style_of(window_, style) || (style & WS_VISIBLE) == 0)
            return fail();
        if (status(L"Ready. One operation per engineering window.") != TextResult::exact || terminal())
            return false;
        if (!UpdateWindow(window_) || terminal() || !root_owned() || !owned(root_edit))
            return false;
        SetFocus(controls_[root_edit]);
        if (terminal() || !owned(root_edit))
            return false;
        const bool focused = GetFocus() == controls_[root_edit] && !terminal();
        busy_ = false;
        return focused;
    }

    [[nodiscard]] int run() noexcept {
        while (!terminal() && !close_requested_) {
            MSG message{};
            unsigned pumped = 0U;
            while (!terminal() && !close_requested_ && pumped < 64U) {
                const auto got = PeekMessageW(&message, nullptr, 0U, 0U, PM_REMOVE);
                // Peek can execute sent messages before returning.
                if (terminal() || close_requested_)
                    break;
                if (!got)
                    break;
                ++pumped;
                if (message.message == WM_QUIT) {
                    ui_unknown();
                    break;
                }
                bool filtered = false;
                if (!client_->held_unknown()) {
                    if (!root_owned())
                        break;
                    filtered = IsDialogMessageW(window_, &message) != FALSE;
                    if (terminal() || close_requested_)
                        break;
                }
                if (!filtered) {
                    TranslateMessage(&message);
                    if (terminal() || close_requested_)
                        break;
                    DispatchMessageW(&message);
                    if (terminal() || close_requested_)
                        break;
                }
            }
            if (terminal() || close_requested_)
                break;
            if (!client_->held_unknown()) {
                busy_ = true;
                client_->tick(*this);
                busy_ = false;
            }
            if (terminal() || close_requested_)
                break;
            const DWORD wait = MsgWaitForMultipleObjectsEx(0U, nullptr, 50U, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (terminal() || close_requested_)
                break;
            if (wait != WAIT_TIMEOUT && wait != WAIT_OBJECT_0)
                ui_unknown();
        }
        if (terminal() || client_->possible_worker() || !close_requested_ || !root_owned())
            return 79;
        // Only the ordinary, separately known no-worker path retires a window.
        retiring_ = true;
        const BOOL destroyed = DestroyWindow(window_);
        if (terminal() || !destroyed || !destroy_observed_ || !nc_destroy_observed_)
            return 79;
        if (!UnregisterClassW(class_name, instance_) || terminal())
            return 79;
        return 0;
    }

    [[nodiscard]] TextResult input(bool leaf, Input& output, std::size_t& size) noexcept {
        const auto i = leaf ? leaf_edit : root_edit;
        if (!owned(i))
            return TextResult::unknown;
        SetLastError(ERROR_SUCCESS);
        const int length = GetWindowTextLengthW(controls_[i]);
        const DWORD error = GetLastError();
        if (terminal() || !owned(i))
            return TextResult::unknown;
        if (error != ERROR_SUCCESS || length <= 0 || length > static_cast<int>(input_cap))
            return TextResult::known_refused;
        std::array<wchar_t, input_cap + 2U> a{}, b{};
        a.fill(L'\x7f');
        b.fill(L'\x7f');
        const int first = GetWindowTextW(controls_[i], a.data(), static_cast<int>(a.size()));
        if (terminal() || !owned(i))
            return TextResult::unknown;
        if (first != length || a[static_cast<std::size_t>(length)] != L'\0')
            return TextResult::known_refused;
        const int second = GetWindowTextW(controls_[i], b.data(), static_cast<int>(b.size()));
        if (terminal() || !owned(i))
            return TextResult::unknown;
        const int repeated = GetWindowTextLengthW(controls_[i]);
        if (terminal() || !owned(i))
            return TextResult::unknown;
        if (second != first || repeated != first || b[static_cast<std::size_t>(length)] != L'\0' || a != b)
            return TextResult::known_refused;
        const auto n = static_cast<std::size_t>(length);
        for (std::size_t k = 0U; k < n; ++k) {
            if (a[k] < L' ' || a[k] > L'~')
                return TextResult::known_refused;
            output[k] = static_cast<char16_t>(a[k]);
        }
        size = n;
        return TextResult::exact;
    }

    [[nodiscard]] bool freeze_inputs() noexcept {
        for (const auto i : {root_edit, leaf_edit, list_button, verify_button, help_button}) {
            if (!set_enabled(i, false))
                return false;
        }
        return true;
    }
    [[nodiscard]] bool enable_cancel(bool enabled) noexcept {
        return set_enabled(cancel_button, enabled);
    }
    [[nodiscard]] TextResult status(std::wstring_view text) noexcept {
        return write_exact(status_text, text, 255U);
    }
    [[nodiscard]] TextResult show_result(std::wstring_view text) noexcept {
        LONG_PTR original_style{};
        if (!owned(result_edit) || !style_of(controls_[result_edit], original_style))
            return TextResult::unknown;
        if ((original_style & WS_VISIBLE) != 0) {
            ShowWindow(controls_[result_edit], SW_HIDE);
            if (terminal())
                return TextResult::unknown;
        }
        if (!text_owner(result_edit))
            return TextResult::unknown;
        const auto written = write_exact(result_edit, text, result_cap);
        if (written != TextResult::exact)
            return written;
        if (!text_owner(result_edit))
            return TextResult::unknown;
        LONG_PTR style{};
        ShowWindow(controls_[result_edit], SW_SHOW);
        if (terminal() || !owned(result_edit) || !style_of(controls_[result_edit], style) || (style & WS_VISIBLE) == 0)
            return unknown_text();
        return TextResult::exact;
    }
    [[nodiscard]] bool visible_result() noexcept {
        LONG_PTR style{};
        if (!owned(result_edit) || !style_of(controls_[result_edit], style) || (style & WS_VISIBLE) == 0)
            return fail();
        return true;
    }

  private:
    inline static Shell* active_{};
    inline static constexpr wchar_t class_name[] = L"FlitzCleanReadOnlyWindowR0";
    static constexpr std::size_t root_label = 0U, root_edit = 1U, leaf_label = 2U, leaf_edit = 3U;
    static constexpr std::size_t list_button = 4U, verify_button = 5U, help_button = 6U, cancel_button = 7U;
    static constexpr std::size_t result_edit = 9U, status_text = 10U, close_button = 11U;
    inline static constexpr std::array<const wchar_t*, 12U> classes_{{L"Static", L"Edit", L"Static", L"Edit", L"Button",
                                                                      L"Button", L"Button", L"Button", L"Static",
                                                                      L"Edit", L"Static", L"Button"}};
    std::array<HWND, 12U> controls_{};
    std::array<wchar_t, result_cap + 2U> readback_{};
    HWND window_{};
    HINSTANCE instance_{};
    Client* client_{};
    DWORD thread_{}, pid_{};
    bool fault_{}, unknown_exit_{}, close_requested_{}, ready_{}, busy_{}, creating_{}, retiring_{};
    bool destroy_observed_{}, nc_destroy_observed_{};

    [[nodiscard]] static int id_of(std::size_t i) noexcept {
        return static_cast<int>(101U + i);
    }
    [[nodiscard]] bool fail() noexcept {
        ui_unknown();
        return false;
    }
    [[nodiscard]] TextResult unknown_text() noexcept {
        ui_unknown();
        return TextResult::unknown;
    }
    [[nodiscard]] bool same_window(HWND hwnd, const wchar_t* name) noexcept {
        if (terminal() || hwnd == nullptr)
            return fail();
        DWORD pid{};
        const DWORD thread = GetWindowThreadProcessId(hwnd, &pid);
        if (terminal() || thread != thread_ || pid != pid_)
            return fail();
        if (!IsWindowUnicode(hwnd) || terminal())
            return fail();
        std::array<wchar_t, 64U> actual{};
        const int n = GetClassNameW(hwnd, actual.data(), static_cast<int>(actual.size()));
        if (terminal() || n <= 0 || n >= static_cast<int>(actual.size()))
            return fail();
        if (CompareStringOrdinal(actual.data(), n, name, -1, TRUE) != CSTR_EQUAL || terminal())
            return fail();
        return true;
    }
    [[nodiscard]] bool root_owned() noexcept {
        return same_window(window_, class_name);
    }
    [[nodiscard]] bool owned(std::size_t i) noexcept {
        if (i >= controls_.size() || !root_owned() || !same_window(controls_[i], classes_[i]))
            return fail();
        if (GetParent(controls_[i]) != window_ || terminal())
            return fail();
        if (GetDlgCtrlID(controls_[i]) != id_of(i) || terminal())
            return fail();
        return true;
    }
    [[nodiscard]] bool style_of(HWND hwnd, LONG_PTR& out) noexcept {
        if (terminal())
            return false;
        SetLastError(ERROR_SUCCESS);
        out = GetWindowLongPtrW(hwnd, GWL_STYLE);
        const DWORD error = GetLastError();
        if (terminal() || (out == 0 && error != ERROR_SUCCESS))
            return fail();
        return true;
    }
    [[nodiscard]] bool set_enabled(std::size_t i, bool enabled) noexcept {
        if (!owned(i))
            return false;
        EnableWindow(controls_[i], enabled ? TRUE : FALSE);
        if (terminal() || !owned(i))
            return false;
        const bool observed = IsWindowEnabled(controls_[i]) != FALSE;
        return !terminal() && observed == enabled ? true : fail();
    }
    // Every result text operation must be bounded by exact same-child hidden
    // style observations, not merely an ancestor-hidden visibility report.
    [[nodiscard]] bool text_owner(std::size_t i) noexcept {
        if (!owned(i))
            return false;
        if (i != result_edit)
            return true;
        LONG_PTR style{};
        if (!style_of(controls_[i], style) || (style & WS_VISIBLE) != 0)
            return fail();
        return true;
    }
    [[nodiscard]] TextResult write_exact(std::size_t i, std::wstring_view text, std::size_t cap) noexcept {
        if (!text_owner(i))
            return TextResult::unknown;
        if (text.empty() || text.size() > cap || text.size() >= readback_.size() ||
            text.find(L'\0') != std::wstring_view::npos)
            return TextResult::known_refused;
        // Caller text is copied, never assume a string_view terminator.
        std::array<wchar_t, result_cap + 1U> pending{};
        std::copy(text.begin(), text.end(), pending.begin());
        const BOOL set = SetWindowTextW(controls_[i], pending.data());
        if (terminal() || !text_owner(i))
            return TextResult::unknown;
        if (!set)
            return TextResult::known_refused;
        const int length = GetWindowTextLengthW(controls_[i]);
        if (terminal() || !text_owner(i))
            return TextResult::unknown;
        if (length != static_cast<int>(text.size()))
            return TextResult::known_refused;
        readback_.fill(L'\x7f');
        const int got = GetWindowTextW(controls_[i], readback_.data(), static_cast<int>(text.size() + 2U));
        if (terminal() || !text_owner(i))
            return TextResult::unknown;
        if (got != length || readback_[text.size()] != L'\0' ||
            std::wstring_view(readback_.data(), text.size()) != text)
            return TextResult::known_refused;
        const int repeated = GetWindowTextLengthW(controls_[i]);
        if (terminal() || !text_owner(i))
            return TextResult::unknown;
        if (repeated != length)
            return TextResult::known_refused;
        return TextResult::exact;
    }
    [[nodiscard]] bool layout() noexcept {
        if (!ready_ || terminal() || client_->held_unknown())
            return !terminal();
        if (!root_owned())
            return false;
        RECT rect{};
        if (!GetClientRect(window_, &rect) || terminal() || !root_owned())
            return fail();
        if (rect.left != 0 || rect.top != 0 || rect.right < 0 || rect.bottom < 0 || rect.right > 32768 ||
            rect.bottom > 32768)
            return fail();
        const UINT dpi = GetDpiForWindow(window_);
        if (terminal() || !root_owned() || dpi < 96U || dpi > 480U)
            return fail();
        const auto scale = [dpi](int value) noexcept { return (value * static_cast<int>(dpi) + 48) / 96; };
        const int width = std::max(520, static_cast<int>(rect.right) * 96 / static_cast<int>(dpi));
        const int height = std::max(410, static_cast<int>(rect.bottom) * 96 / static_cast<int>(dpi));
        struct Box {
            int x, y, w, h;
        };
        const std::array<Box, 12U> boxes{{{12, 12, 210, 22},
                                          {12, 36, width - 24, 26},
                                          {12, 70, 210, 22},
                                          {12, 94, width - 24, 26},
                                          {12, 132, 118, 30},
                                          {138, 132, 118, 30},
                                          {264, 132, 100, 30},
                                          {372, 132, 100, 30},
                                          {12, 174, 210, 22},
                                          {12, 198, width - 24, height - 272},
                                          {12, height - 62, width - 136, 48},
                                          {width - 112, height - 54, 100, 36}}};
        for (std::size_t i = 0U; i < boxes.size(); ++i) {
            if (!owned(i))
                return false;
            const auto b = boxes[i];
            if (!MoveWindow(controls_[i], scale(b.x), scale(b.y), scale(b.w), scale(b.h), TRUE) || terminal() ||
                !owned(i))
                return fail();
        }
        return true;
    }
    [[nodiscard]] bool refresh_system_font() noexcept {
        if (!root_owned())
            return false;
        const auto font = GetStockObject(DEFAULT_GUI_FONT);
        if (terminal() || !root_owned() || font == nullptr)
            return fail();
        for (std::size_t i = 0U; i < controls_.size(); ++i) {
            if (!owned(i))
                return false;
            SendMessageW(controls_[i], WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            if (terminal() || !owned(i))
                return false;
        }
        if (!root_owned() || !InvalidateRect(window_, nullptr, TRUE) || terminal() || !root_owned())
            return fail();
        return true;
    }
    void command(Action action) noexcept {
        if (terminal() || close_requested_)
            return;
        if (busy_) {
            if (action == Action::close) {
                if (client_->held_unknown())
                    close_unknown();
                else if (client_->possible_worker())
                    client_->stop_only();
                else
                    ui_unknown();
            }
            return;
        }
        busy_ = true;
        client_->action(*this, action);
        busy_ = false;
    }
    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM w, LPARAM l) noexcept {
        auto* s = active_;
        if (s == nullptr || s->terminal())
            return 0;
        // The system can send WM_GETMINMAXINFO before the first NCCREATE.
        // Only the active, synchronous CreateWindowExW interval and the
        // same thread/process, Unicode root class admit this single route.
        if (s->window_ == nullptr && s->creating_ && s->busy_ && !s->ready_ && message == WM_GETMINMAXINFO) {
            if (!s->same_window(hwnd, class_name))
                return 0;
            const LRESULT result = DefWindowProcW(hwnd, message, w, l);
            return s->terminal() ? 0 : result;
        }
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(l);
            if (!s->creating_ || create == nullptr || create->lpCreateParams != s || s->window_ != nullptr) {
                s->ui_unknown();
                return FALSE;
            }
            s->window_ = hwnd;
        } else if (s->window_ != hwnd) {
            s->ui_unknown();
            return 0;
        }
        if (message == WM_CLOSE) {
            s->command(Action::close);
            return 0;
        }
        if (message == WM_QUERYENDSESSION)
            return s->client_->possible_worker() ? FALSE : TRUE;
        if (message == WM_ENDSESSION && w != FALSE) {
            if (s->client_->possible_worker())
                s->ui_unknown();
            else
                s->close_known();
            return 0;
        }
        if (message == WM_COMMAND && HIWORD(w) == BN_CLICKED && l != 0) {
            const auto id = static_cast<int>(LOWORD(w));
            for (const auto i : {list_button, verify_button, help_button, cancel_button, close_button}) {
                if (id == id_of(i)) {
                    if (reinterpret_cast<HWND>(l) != s->controls_[i])
                        return 0;  // never dispatch an unrelated control
                    if (s->client_->held_unknown() && i != close_button)
                        return 0;
                    if (!s->client_->held_unknown() && !s->owned(i))
                        return 0;
                    const Action action = i == list_button     ? Action::list
                                          : i == verify_button ? Action::verify
                                          : i == help_button   ? Action::help
                                          : i == cancel_button ? Action::cancel
                                                               : Action::close;
                    s->command(action);
                    return 0;
                }
            }
        }
        if ((message == WM_SIZE || message == WM_DPICHANGED || message == WM_SETTINGCHANGE ||
             message == WM_SYSCOLORCHANGE) &&
            s->ready_ && !s->busy_ && !s->client_->held_unknown()) {
            s->busy_ = true;
            if (message == WM_SIZE || s->refresh_system_font())
                static_cast<void>(s->layout());
            s->busy_ = false;
            return 0;
        }
        if (message == WM_DESTROY || message == WM_NCDESTROY) {
            if (!s->retiring_ || s->client_->possible_worker()) {
                s->ui_unknown();
                return 0;
            }
            if (message == WM_DESTROY)
                s->destroy_observed_ = true;
            else
                s->nc_destroy_observed_ = true;
        }
        if (s->terminal())
            return 0;
        const LRESULT result = DefWindowProcW(hwnd, message, w, l);
        return s->terminal() ? 0 : result;
    }
};

}  // namespace flitz::ui::win32_r0

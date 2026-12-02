#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <windows.h>

struct IRawElementProviderSimple;

namespace flitzzip::app {

struct ExtractPreview;
struct ExtractOverwritePrompt;
struct RestoreAccessibilityState;

// Screen-coordinate projection of the GDI controls. The prompt snapshot identifies exactly one overwrite review.
struct AccessibleRestoreLayout {
    std::shared_ptr<const ExtractPreview> preview;
    std::shared_ptr<const ExtractOverwritePrompt> prompt;
    std::array<RECT, 3> controls{};
    std::wstring destination;
    RECT client{};
    RECT button{};
    RECT rows{};
    int row_height = 1;
    int visible_rows = 0;
    int first_row = 0;
    int selected_row = 0;
    LONG focused_child = 0;
    bool available = false;
};

enum class RestoreActionTarget { PageButton, Member, Start, Destination, Cancel, Allow };

struct AccessibleRestoreAction {
    RestoreActionTarget target = RestoreActionTarget::PageButton;
    int row = -1;
    bool invoke = false;
    bool focus = true;
    std::shared_ptr<const ExtractOverwritePrompt> prompt;
};

class RestoreAccessibility {
  public:
    static constexpr LONG button_child = 1;
    static constexpr LONG first_row_child = 2;
    static constexpr LONG form_start = 2;
    static constexpr LONG form_destination = 3;
    static constexpr LONG prompt_message = 1;
    static constexpr LONG prompt_cancel = 2;
    static constexpr LONG prompt_allow = 3;
    static constexpr UINT action_message = WM_APP + 2;

    [[nodiscard]] bool has_listener() const;
    // Publish a cheap projection on the UI thread and report changed children to accessibility clients.
    void update(HWND window, AccessibleRestoreLayout layout, bool notify);
    // Marshal the live client object for WM_GETOBJECT. An empty result requests the standard window provider.
    std::optional<LRESULT> object(HWND window, WPARAM request, LPARAM object_id);
    // The window owns one UI Automation root across page transitions.
    IRawElementProviderSimple* automation(HWND window);
    void disconnect(HWND window);
    // Resolve actions against the current inventory or the identity of the specific pending confirmation.
    std::optional<AccessibleRestoreAction> action(WPARAM generation, LPARAM child) const;

  private:
    std::shared_ptr<RestoreAccessibilityState> state_;
};

}  // namespace flitzzip::app

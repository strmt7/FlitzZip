#pragma once

#include <memory>
#include <optional>
#include <windows.h>

namespace flitzzip::app {

struct ExtractPreview;
struct PreviewAccessibilityState;

// Screen-coordinate projection of the GDI controls. Child one is Preview or Back. Subsequent children are rows.
struct AccessiblePreviewLayout {
    std::shared_ptr<const ExtractPreview> preview;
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

struct AccessiblePreviewAction {
    int row = -1;  // A negative row addresses the page button.
    bool invoke = false;
    bool focus = true;
};

class PreviewAccessibility {
  public:
    static constexpr LONG button_child = 1;
    static constexpr LONG first_row_child = 2;
    static constexpr UINT action_message = WM_APP + 2;

    [[nodiscard]] bool has_listener() const;
    // Publish a cheap projection on the UI thread and report changed children to accessibility clients.
    void update(HWND window, AccessiblePreviewLayout layout, bool notify);
    // Marshal the live client object for WM_GETOBJECT. An empty result requests the standard window provider.
    std::optional<LRESULT> object(HWND window, WPARAM request) const;
    // Resolve only actions for the current page and inventory. Clients can request navigation and preview.
    std::optional<AccessiblePreviewAction> action(WPARAM generation, LPARAM child) const;

  private:
    std::shared_ptr<PreviewAccessibilityState> state_;
};

}  // namespace flitzzip::app

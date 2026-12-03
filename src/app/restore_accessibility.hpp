#pragma once

#include "app/navigation_rail.hpp"

#include <array>
#include <climits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <windows.h>

struct IRawElementProviderSimple;

namespace flitzzip::app {

struct ExtractPreview;
struct ExtractOverwritePrompt;
struct RestoreAccessibilityState;

enum class AccessibleExtractForm { Hidden, Waiting, Ready, Running };

// The existing overwrite control keeps its child IDs. The encoding control follows it.
enum class RestoreComboKind { Overwrite, NameEncoding };

struct RestoreComboIds {
    LONG field;
    LONG last_option;
    LONG expand_request;

    [[nodiscard]] constexpr LONG first_option() const noexcept {
        return field + 1;
    }
    [[nodiscard]] constexpr LONG collapse_request() const noexcept {
        return expand_request - 1;
    }
    [[nodiscard]] constexpr bool is_option(LONG child) const noexcept {
        return child >= first_option() && child <= last_option;
    }
    [[nodiscard]] constexpr bool contains(LONG child) const noexcept {
        return child == field || is_option(child);
    }
};

inline constexpr std::array kRestoreComboIds{
    RestoreComboIds{4 + kPageCount, 6 + kPageCount, LONG_MAX},
    RestoreComboIds{7 + kPageCount, 10 + kPageCount, LONG_MAX - 2},
};

struct AccessibleRestoreCombo {
    std::wstring_view label;
    std::wstring_view description;
    std::span<const std::wstring_view> choices;
    int selected = 0;
    bool enabled = true;
    bool expanded = false;
    RECT bounds{};
    std::array<RECT, 3> options{};
};

// Screen-coordinate projection of the GDI controls. The prompt snapshot identifies exactly one overwrite review.
struct AccessibleRestoreLayout {
    std::shared_ptr<const ExtractPreview> preview;
    std::shared_ptr<const ExtractOverwritePrompt> prompt;
    std::array<RECT, 3> controls{};
    std::wstring destination;
    std::wstring action_help;
    RECT client{};
    RECT button{};
    RECT rows{};
    int row_height = 1;
    int visible_rows = 0;
    int first_row = 0;
    int selected_row = 0;
    LONG focused_child = 0;
    std::optional<Page> page;
    NavigationRail navigation;
    std::optional<std::array<RECT, 2>> queue_inputs;
    std::array<std::optional<AccessibleRestoreCombo>, kRestoreComboIds.size()> combos;

    // Return the owning combo index for a visible field or one of its stable option IDs.
    [[nodiscard]] std::optional<std::size_t> combo_for_child(LONG id) const noexcept {
        for (std::size_t index = 0; index < combos.size(); ++index) {
            if (combos[index] && kRestoreComboIds[index].contains(id)) {
                return index;
            }
        }
        return std::nullopt;
    }
    bool navigation_locked = false;
    AccessibleExtractForm form = AccessibleExtractForm::Hidden;

    [[nodiscard]] bool available() const noexcept {
        return page || form != AccessibleExtractForm::Hidden || preview || prompt;
    }
    [[nodiscard]] LONG form_child_count() const noexcept {
        return form == AccessibleExtractForm::Hidden ? 0 : static_cast<LONG>(controls.size());
    }
    // Keep existing form child IDs stable. Navigation occupies consecutive IDs on ordinary pages.
    [[nodiscard]] LONG navigation_child(Page target) const noexcept {
        return form_child_count() + 1 + static_cast<LONG>(target);
    }
    [[nodiscard]] std::optional<Page> child_page(LONG id) const noexcept {
        const auto index = id - navigation_child(Page::Queue);
        return page && index >= 0 && index < kPageCount ? std::optional{static_cast<Page>(index)} : std::nullopt;
    }
    // Report and enforce availability for the same visible controls, including when a posted action is delivered.
    [[nodiscard]] bool action_unavailable(LONG id) const noexcept;
    // Queue input buttons follow the navigation rail in keyboard order.
    [[nodiscard]] LONG first_queue_input() const noexcept {
        return navigation_child(Page::About) + 1;
    }
    [[nodiscard]] std::optional<std::size_t> queue_input(LONG id) const noexcept {
        const auto index = id - first_queue_input();
        return queue_inputs && index >= 0 && static_cast<std::size_t>(index) < queue_inputs->size()
                   ? std::optional{static_cast<std::size_t>(index)}
                   : std::nullopt;
    }
};

enum class RestoreActionTarget {
    PageButton,
    Member,
    Start,
    Stop,
    Destination,
    Cancel,
    Allow,
    Navigation,
    AddFiles,
    AddFolder,
    ComboField,
    ExpandCombo,
    CollapseCombo,
    ComboOption
};

struct AccessibleRestoreAction {
    RestoreActionTarget target = RestoreActionTarget::PageButton;
    int row = -1;
    bool invoke = false;
    bool focus = true;
    std::shared_ptr<const ExtractOverwritePrompt> prompt;
    Page page = Page::Queue;
    RestoreComboKind combo = RestoreComboKind::Overwrite;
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

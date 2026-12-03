#include "app/restore_accessibility.hpp"

#include "app/extract_preview.hpp"
#include "app/main_window_state.hpp"
#include "app/restore_automation.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <new>
#include <oleacc.h>
#include <utility>
#include <wrl/client.h>

namespace flitzzip::app {

struct RestoreAccessibilityState {
    std::mutex mutex;
    AccessibleRestoreLayout layout;
    ULONG_PTR generation = 1;
    ULONG_PTR announced_generation = 1;
    LONG announced_selection = 0;
    LONG announced_focus = 0;
    bool announced_prompt = false;
    struct ComboState {
        int selected = 0;
        bool expanded = false;
        bool enabled = true;
    };
    std::array<ComboState, kRestoreComboIds.size()> announced_combos;
    Microsoft::WRL::ComPtr<IRawElementProviderSimple> automation;
};

namespace {

using Microsoft::WRL::ComPtr;

constexpr LONG kButton = RestoreAccessibility::button_child;
constexpr LONG kFirstRow = RestoreAccessibility::first_row_child;

LONG child_count(const AccessibleRestoreLayout& layout) {
    if (layout.prompt) {
        return RestoreAccessibility::prompt_allow;
    }
    if (layout.preview) {
        return static_cast<LONG>(layout.preview->row_count) + 1;
    }
    for (std::size_t index = layout.combos.size(); index > 0; --index) {
        if (layout.combos[index - 1]) {
            return kRestoreComboIds[index - 1].last_option;
        }
    }
    if (layout.page) {
        return layout.navigation_child(Page::About) +
               (layout.queue_inputs ? static_cast<LONG>(layout.queue_inputs->size()) : 0L);
    }
    return layout.form_child_count();
}

bool is_button(const AccessibleRestoreLayout& layout, LONG child) {
    if (layout.combo_for_child(child).has_value()) {
        return false;
    }
    return layout.prompt ? child == RestoreAccessibility::prompt_allow || child == RestoreAccessibility::prompt_cancel
                         : child > CHILDID_SELF && (!layout.preview || child == kButton);
}

bool is_member(const AccessibleRestoreLayout& layout, LONG child) {
    return layout.preview && child >= kFirstRow;
}

// Match the visible request, including the complete first file or the unlistable archive's destination.
std::wstring prompt_description(const ExtractOverwritePrompt& prompt) {
    return prompt.message + L" " + prompt.target_label() + L": " + prompt.target;
}

// MSAA simple children have contiguous positive IDs. Publish a rectangle only for rows actually on screen.
RECT child_bounds(const AccessibleRestoreLayout& layout, LONG child) {
    if (child == CHILDID_SELF) {
        return layout.client;
    }
    if (const auto page = layout.child_page(child)) {
        return layout.navigation.button(*page);
    }
    if (const auto input = layout.queue_input(child)) {
        return (*layout.queue_inputs)[*input];
    }
    if (const auto index = layout.combo_for_child(child)) {
        const auto& combo = *layout.combos[*index];
        const auto& ids = kRestoreComboIds[*index];
        if (child == ids.field) {
            return combo.bounds;
        }
        return combo.expanded ? combo.options[static_cast<std::size_t>(child - ids.first_option())] : RECT{};
    }
    if (!layout.preview) {
        return layout.controls[static_cast<std::size_t>(child - 1)];
    }
    if (child == kButton) {
        return layout.button;
    }
    const LONG slot = child - kFirstRow - layout.first_row;
    if (slot < 0 || slot >= layout.visible_rows) {
        return {};
    }
    const LONG top = layout.rows.top + slot * layout.row_height;
    return {layout.rows.left, top, layout.rows.right, top + layout.row_height};
}

HRESULT integer(VARIANT* value, LONG number) {
    if (!value) {
        return E_POINTER;
    }
    VariantInit(value);
    value->vt = VT_I4;
    value->lVal = number;
    return S_OK;
}

HRESULT absent(BSTR* value) {
    if (!value) {
        return E_POINTER;
    }
    *value = nullptr;
    return S_FALSE;
}

HRESULT string_result(BSTR* value, std::wstring_view text) {
    if (!value) {
        return E_POINTER;
    }
    *value = SysAllocStringLen(text.data(), static_cast<UINT>(text.size()));
    return *value ? S_OK : E_OUTOFMEMORY;
}

// The system marshals this object for MSAA and its UI Automation bridge. Queries only copy a shared snapshot.
// Closing or reopening the view disconnects old children, including actions still queued on the UI thread.
class RestoreAccessible final : public IAccessible {
  public:
    RestoreAccessible(HWND window, const std::shared_ptr<RestoreAccessibilityState>& state, ULONG_PTR generation,
                      ComPtr<IAccessible> standard)
        : window_(window), state_(state), generation_(generation), standard_(std::move(standard)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_IDispatch && iid != IID_IAccessible) {
            return E_NOINTERFACE;
        }
        *result = static_cast<IAccessible*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refs_;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG left = --refs_;
        if (left == 0) {
            delete this;
        }
        return left;
    }
    HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* count) override {
        return standard_->GetTypeInfoCount(count);
    }
    HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT index, LCID locale, ITypeInfo** info) override {
        return standard_->GetTypeInfo(index, locale, info);
    }
    HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID iid, LPOLESTR* names, UINT count, LCID locale,
                                            DISPID* ids) override {
        return standard_->GetIDsOfNames(iid, names, count, locale, ids);
    }
    HRESULT STDMETHODCALLTYPE Invoke(DISPID id, REFIID iid, LCID locale, WORD flags, DISPPARAMS* params,
                                     VARIANT* result, EXCEPINFO* exception, UINT* error) override {
        if (iid != IID_NULL) {
            return DISP_E_UNKNOWNINTERFACE;
        }
        ComPtr<ITypeInfo> info;
        HRESULT status = GetTypeInfo(0, locale, info.GetAddressOf());
        if (SUCCEEDED(status)) {
            status =
                DispInvoke(static_cast<IAccessible*>(this), info.Get(), id, flags, params, result, exception, error);
        }
        return status;
    }

    HRESULT STDMETHODCALLTYPE get_accParent(IDispatch** parent) override {
        return standard_->get_accParent(parent);
    }
    HRESULT STDMETHODCALLTYPE get_accChildCount(LONG* count) override {
        if (!count) {
            return E_POINTER;
        }
        *count = 0;
        const auto view = snapshot();
        if (!view) {
            return CO_E_OBJNOTCONNECTED;
        }
        *count = child_count(*view);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_accChild(VARIANT id, IDispatch** child) override {
        if (!child) {
            return E_POINTER;
        }
        *child = nullptr;
        return query(id, [](const auto&, LONG) { return S_FALSE; });
    }
    HRESULT STDMETHODCALLTYPE get_accName(VARIANT id, BSTR* name) override {
        if (!name) {
            return E_POINTER;
        }
        *name = nullptr;
        return query(id, [&](const auto& view, LONG child) {
            if (const auto page = view.child_page(child)) {
                return string_result(name, kPageNames[static_cast<std::size_t>(*page)]);
            }
            if (const auto input = view.queue_input(child)) {
                return string_result(name, *input == 0 ? L"Add files" : L"Add folder");
            }
            if (const auto index = view.combo_for_child(child)) {
                const auto& combo = *view.combos[*index];
                const auto& ids = kRestoreComboIds[*index];
                return string_result(name, child == ids.field
                                               ? combo.label
                                               : combo.choices[static_cast<std::size_t>(child - ids.first_option())]);
            }
            if (view.prompt) {
                switch (child) {
                case CHILDID_SELF:
                    return string_result(name, ExtractOverwritePrompt::title);
                case RestoreAccessibility::prompt_cancel:
                    return string_result(name, ExtractOverwritePrompt::cancel);
                case RestoreAccessibility::prompt_allow:
                    return string_result(name, ExtractOverwritePrompt::allow);
                default:
                    return string_result(name, prompt_description(*view.prompt).c_str());
                }
            }
            if (view.form == AccessibleExtractForm::Running && child == kButton) {
                return string_result(name, L"Stop");
            }
            if (view.form != AccessibleExtractForm::Hidden && child == RestoreAccessibility::form_start) {
                return string_result(name, view.form == AccessibleExtractForm::Running ? L"Running..." : L"Start");
            }
            if (view.form != AccessibleExtractForm::Hidden && child == RestoreAccessibility::form_destination) {
                return string_result(name, (L"Destination: " + view.destination).c_str());
            }
            if (child == CHILDID_SELF) {
                if (view.page) {
                    return string_result(name, kPageNames[static_cast<std::size_t>(*view.page)]);
                }
                return string_result(name, view.preview ? L"Archive contents" : L"Extract");
            }
            if (child == kButton) {
                return string_result(name, view.preview ? L"Back" : L"Preview");
            }
            return string_result(name, extract_preview_row_description(*view.preview, child - kFirstRow).c_str());
        });
    }
    HRESULT STDMETHODCALLTYPE get_accRole(VARIANT id, VARIANT* role) override {
        return query(id, [&](const auto& view, LONG child) {
            if (const auto index = view.combo_for_child(child)) {
                return integer(role,
                               child == kRestoreComboIds[*index].field ? ROLE_SYSTEM_COMBOBOX : ROLE_SYSTEM_LISTITEM);
            }
            if (view.prompt) {
                if (child == CHILDID_SELF) {
                    return integer(role, ROLE_SYSTEM_DIALOG);
                }
                return integer(role, is_button(view, child) ? ROLE_SYSTEM_PUSHBUTTON : ROLE_SYSTEM_STATICTEXT);
            }
            if (child == CHILDID_SELF) {
                return integer(role, view.preview ? ROLE_SYSTEM_LIST : ROLE_SYSTEM_PANE);
            }
            return integer(role, is_button(view, child) ? ROLE_SYSTEM_PUSHBUTTON : ROLE_SYSTEM_LISTITEM);
        });
    }
    HRESULT STDMETHODCALLTYPE get_accState(VARIANT id, VARIANT* state) override {
        return query(id, [&](const auto& view, LONG child) {
            LONG flags = is_button(view, child) || is_member(view, child) ? STATE_SYSTEM_FOCUSABLE : 0;
            if (view.action_unavailable(child)) {
                flags = STATE_SYSTEM_UNAVAILABLE;
            }
            if (const auto index = view.combo_for_child(child)) {
                const auto& combo = *view.combos[*index];
                const auto& ids = kRestoreComboIds[*index];
                if (child == ids.field) {
                    flags |= STATE_SYSTEM_HASPOPUP | (combo.expanded ? STATE_SYSTEM_EXPANDED : STATE_SYSTEM_COLLAPSED);
                    if (combo.enabled) {
                        flags |= STATE_SYSTEM_FOCUSABLE;
                    }
                } else {
                    flags |= STATE_SYSTEM_SELECTABLE;
                    flags |= combo.expanded ? STATE_SYSTEM_FOCUSABLE : STATE_SYSTEM_INVISIBLE;
                    const auto bounds = child_bounds(view, child);
                    if (IsRectEmpty(&bounds)) {
                        flags |= STATE_SYSTEM_OFFSCREEN;
                    }
                    if (child == ids.first_option() + combo.selected) {
                        flags |= STATE_SYSTEM_SELECTED;
                    }
                }
            }
            if (const auto page = view.child_page(child)) {
                if (page == view.page) {
                    flags |= STATE_SYSTEM_PRESSED;
                }
                const auto bounds = view.navigation.button(*page);
                if (IsRectEmpty(&bounds)) {
                    flags |= STATE_SYSTEM_OFFSCREEN;
                }
            }
            if (view.prompt && child == RestoreAccessibility::prompt_cancel) {
                flags |= STATE_SYSTEM_DEFAULT;
            }
            if (view.prompt && child == RestoreAccessibility::prompt_message) {
                flags |= STATE_SYSTEM_READONLY;
            }
            if (child == view.focused_child) {
                flags |= STATE_SYSTEM_FOCUSED;
            }
            if (is_member(view, child)) {
                flags |= STATE_SYSTEM_SELECTABLE | STATE_SYSTEM_READONLY;
                if (child - kFirstRow == view.selected_row) {
                    flags |= STATE_SYSTEM_SELECTED;
                }
                const auto bounds = child_bounds(view, child);
                if (IsRectEmpty(&bounds)) {
                    flags |= STATE_SYSTEM_OFFSCREEN;
                }
            }
            return integer(state, flags);
        });
    }
    HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT* result) override {
        if (!result) {
            return E_POINTER;
        }
        VariantInit(result);
        const auto view = snapshot();
        if (!view) {
            return CO_E_OBJNOTCONNECTED;
        }
        return view->focused_child < 0 ? S_FALSE : integer(result, view->focused_child);
    }
    HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT* result) override {
        if (!result) {
            return E_POINTER;
        }
        VariantInit(result);
        const auto view = snapshot();
        if (!view) {
            return CO_E_OBJNOTCONNECTED;
        }
        return view->preview && view->preview->row_count ? integer(result, kFirstRow + view->selected_row) : S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE accLocation(LONG* x, LONG* y, LONG* width, LONG* height, VARIANT id) override {
        if (!x || !y || !width || !height) {
            return E_POINTER;
        }
        *x = *y = *width = *height = 0;
        return query(id, [&](const auto& view, LONG child) {
            const auto bounds = child_bounds(view, child);
            *x = bounds.left;
            *y = bounds.top;
            *width = bounds.right - bounds.left;
            *height = bounds.bottom - bounds.top;
            return S_OK;
        });
    }
    HRESULT STDMETHODCALLTYPE accHitTest(LONG x, LONG y, VARIANT* result) override {
        if (!result) {
            return E_POINTER;
        }
        VariantInit(result);
        const auto view = snapshot();
        if (!view) {
            return CO_E_OBJNOTCONNECTED;
        }
        const POINT point{x, y};
        if (!PtInRect(&view->client, point)) {
            return S_FALSE;
        }
        if (!view->preview) {
            for (std::size_t position = view->combos.size(); position > 0; --position) {
                const auto index = position - 1;
                if (!view->combos[index]) {
                    continue;
                }
                const auto& ids = kRestoreComboIds[index];
                for (LONG child = ids.last_option; child >= ids.field; --child) {
                    const auto bounds = child_bounds(*view, child);
                    if (PtInRect(&bounds, point)) {
                        return integer(result, child);
                    }
                }
            }
            if (view->page) {
                if (const auto page = view->navigation.hit(point)) {
                    return integer(result, view->navigation_child(*page));
                }
            }
            if (view->queue_inputs) {
                for (std::size_t i = 0; i < view->queue_inputs->size(); ++i) {
                    if (PtInRect(&(*view->queue_inputs)[i], point)) {
                        return integer(result, view->first_queue_input() + static_cast<LONG>(i));
                    }
                }
            }
            const LONG count = view->prompt ? RestoreAccessibility::prompt_allow : view->form_child_count();
            for (LONG index = 0; index < count; ++index) {
                if (PtInRect(&view->controls[static_cast<std::size_t>(index)], point)) {
                    return integer(result, index + 1);
                }
            }
            return integer(result, CHILDID_SELF);
        }
        if (PtInRect(&view->button, point)) {
            return integer(result, kButton);
        }
        if (view->preview && PtInRect(&view->rows, point)) {
            const auto slot = (y - view->rows.top) / view->row_height;
            const auto child = kFirstRow + view->first_row + slot;
            if (slot < view->visible_rows && child <= child_count(*view)) {
                return integer(result, child);
            }
        }
        return integer(result, CHILDID_SELF);
    }
    HRESULT STDMETHODCALLTYPE accNavigate(LONG direction, VARIANT id, VARIANT* result) override {
        if (!result) {
            return E_POINTER;
        }
        VariantInit(result);
        return query(id, [&](const auto& view, LONG child) {
            const auto last = child_count(view);
            if (child == CHILDID_SELF) {
                if (direction == NAVDIR_FIRSTCHILD) {
                    return integer(result, kButton);
                }
                if (direction == NAVDIR_LASTCHILD) {
                    return integer(result, last);
                }
            } else {
                if ((direction == NAVDIR_NEXT || direction == NAVDIR_DOWN) && child < last) {
                    return integer(result, child + 1);
                }
                if ((direction == NAVDIR_PREVIOUS || direction == NAVDIR_UP) && child > kButton) {
                    return integer(result, child - 1);
                }
            }
            return S_FALSE;
        });
    }
    HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT id, BSTR* name) override {
        if (!name) {
            return E_POINTER;
        }
        *name = nullptr;
        return query(id, [&](const auto& view, LONG child) {
            if (const auto index = view.combo_for_child(child)) {
                if (child == kRestoreComboIds[*index].field) {
                    return string_result(name, view.combos[*index]->expanded ? L"Close" : L"Open");
                }
                return string_result(name, L"Select");
            }
            return is_button(view, child) ? string_result(name, L"Press") : S_FALSE;
        });
    }
    HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT id) override {
        return query(id, [&](const auto& view, LONG child) {
            if (view.action_unavailable(child)) {
                return E_ACCESSDENIED;
            }
            if (const auto index = view.combo_for_child(child)) {
                const auto& ids = kRestoreComboIds[*index];
                if (child == ids.field) {
                    return post(view.combos[*index]->expanded ? ids.collapse_request() : ids.expand_request);
                }
                return post(-child);
            }
            return is_button(view, child) ? post(-child) : S_FALSE;
        });
    }
    HRESULT STDMETHODCALLTYPE accSelect(LONG flags, VARIANT id) override {
        if (!flags || (flags & ~(SELFLAG_TAKEFOCUS | SELFLAG_TAKESELECTION))) {
            return E_INVALIDARG;
        }
        return query(id, [&](const auto& view, LONG child) {
            if (view.action_unavailable(child)) {
                return E_ACCESSDENIED;
            }
            if (const auto index = view.combo_for_child(child)) {
                if (child == kRestoreComboIds[*index].field) {
                    return flags == SELFLAG_TAKEFOCUS ? post(child) : E_INVALIDARG;
                }
                return post((flags & SELFLAG_TAKESELECTION) ? -child : child);
            }
            if ((!is_button(view, child) && !is_member(view, child)) ||
                (!is_member(view, child) && (flags & SELFLAG_TAKESELECTION))) {
                return E_INVALIDARG;
            }
            return post((flags & SELFLAG_TAKEFOCUS) ? child : -child);
        });
    }

    HRESULT STDMETHODCALLTYPE get_accValue(VARIANT id, BSTR* value) override {
        if (!value) {
            return E_POINTER;
        }
        *value = nullptr;
        return query(id, [&](const auto& view, LONG child) {
            if (const auto index = view.combo_for_child(child); index && child == kRestoreComboIds[*index].field) {
                const auto& combo = *view.combos[*index];
                return string_result(value, combo.choices[static_cast<std::size_t>(combo.selected)]);
            }
            if (view.form != AccessibleExtractForm::Hidden && !view.prompt &&
                child == RestoreAccessibility::form_destination) {
                return string_result(value, view.destination.c_str());
            }
            return S_FALSE;
        });
    }
    HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT id, BSTR* value) override {
        if (!value) {
            return E_POINTER;
        }
        *value = nullptr;
        return query(id, [&](const auto& view, LONG child) {
            if (const auto index = view.combo_for_child(child); index && child == kRestoreComboIds[*index].field) {
                return string_result(value, view.combos[*index]->description);
            }
            if (!view.action_help.empty() && (child == kButton || child == RestoreAccessibility::form_start)) {
                return string_result(value, view.action_help.c_str());
            }
            if (view.prompt && (child == CHILDID_SELF || is_button(view, child))) {
                return string_result(value, prompt_description(*view.prompt).c_str());
            }
            return S_FALSE;
        });
    }
    HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT, BSTR* value) override {
        return absent(value);
    }
    HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR* value) override {
        return absent(value);
    }
    HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR* file, VARIANT, LONG* topic) override {
        if (!topic) {
            return E_POINTER;
        }
        *topic = 0;
        return absent(file);
    }
    HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) override {
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE put_accValue(VARIANT, BSTR) override {
        return E_NOTIMPL;
    }

  private:
    ~RestoreAccessible() = default;
    std::optional<AccessibleRestoreLayout> snapshot() const {
        if (const auto shared = state_.lock()) {
            std::lock_guard lock(shared->mutex);
            if (generation_ == shared->generation && shared->layout.available()) {
                return shared->layout;
            }
        }
        return {};
    }

    template <class Function> HRESULT query(const VARIANT& id, Function&& function) const noexcept {
        try {
            const auto view = snapshot();
            if (!view) {
                return CO_E_OBJNOTCONNECTED;
            }
            if (id.vt != VT_I4 || id.lVal < 0 || id.lVal > child_count(*view)) {
                return E_INVALIDARG;
            }
            return function(*view, id.lVal);
        } catch (const std::bad_alloc&) {
            return E_OUTOFMEMORY;
        } catch (...) {
            return E_FAIL;
        }
    }
    HRESULT post(LONG child) const {
        return PostMessageW(window_, RestoreAccessibility::action_message, generation_, child) ? S_OK : E_FAIL;
    }

    std::atomic<ULONG> refs_{1};
    HWND window_;
    std::weak_ptr<RestoreAccessibilityState> state_;
    ULONG_PTR generation_;
    ComPtr<IAccessible> standard_;
};

}  // namespace

bool AccessibleRestoreLayout::action_unavailable(LONG id) const noexcept {
    if (const auto index = combo_for_child(id)) {
        const auto& combo = *combos[*index];
        return !combo.enabled || (kRestoreComboIds[*index].is_option(id) && !combo.expanded);
    }
    if (const auto target = child_page(id)) {
        return navigation_locked && target != page;
    }
    if (form == AccessibleExtractForm::Waiting) {
        return id == RestoreAccessibility::button_child || id == RestoreAccessibility::form_start;
    }
    return form == AccessibleExtractForm::Running && id == RestoreAccessibility::form_start;
}

bool RestoreAccessibility::has_listener() const {
    return state_ || IsWinEventHookInstalled(EVENT_OBJECT_FOCUS) || IsWinEventHookInstalled(EVENT_OBJECT_REORDER) ||
           IsWinEventHookInstalled(EVENT_OBJECT_SELECTION) || IsWinEventHookInstalled(EVENT_SYSTEM_DIALOGSTART) ||
           IsWinEventHookInstalled(EVENT_SYSTEM_DIALOGEND);
}

void RestoreAccessibility::update(HWND window, AccessibleRestoreLayout layout, bool notify) {
    if (!state_) {
        if (!layout.available()) {
            return;
        }
        try {
            state_ = std::make_shared<RestoreAccessibilityState>();
        } catch (const std::bad_alloc&) {
            return;
        }
    }
    bool reordered = false;
    bool selected = false;
    bool focused = false;
    std::array<RestoreComboChange, kRestoreComboIds.size()> changes;
    DWORD dialog_event = 0;
    const LONG focus = layout.focused_child;
    const LONG selection = kFirstRow + layout.selected_row;
    {
        std::lock_guard lock(state_->mutex);
        const auto& prior = state_->layout;
        if (layout.page != prior.page || layout.form != prior.form ||
            layout.queue_inputs.has_value() != prior.queue_inputs.has_value() ||
            child_count(layout) != child_count(prior) || layout.navigation_locked != prior.navigation_locked ||
            layout.preview != prior.preview || layout.prompt != prior.prompt ||
            layout.destination != prior.destination || layout.action_help != prior.action_help) {
            ++state_->generation;
        }
        state_->layout = std::move(layout);
        if (notify) {
            reordered = state_->announced_generation != state_->generation;
            for (std::size_t index = 0; index < changes.size(); ++index) {
                if (const auto& current = state_->layout.combos[index]) {
                    changes[index].present = true;
                    auto& announced = state_->announced_combos[index];
                    if (!reordered && current->expanded != announced.expanded) {
                        changes[index].expanded = current->expanded;
                    }
                    if (!reordered && current->selected != announced.selected) {
                        changes[index].selected = current->selected;
                    }
                    if (!reordered && current->enabled != announced.enabled) {
                        changes[index].enabled = current->enabled;
                    }
                    announced = {current->selected, current->expanded, current->enabled};
                }
            }
            selected = state_->layout.preview && (reordered || selection != state_->announced_selection);
            focused = state_->layout.available() && focus > 0 && (reordered || focus != state_->announced_focus);
            const bool confirming = static_cast<bool>(state_->layout.prompt);
            if (state_->announced_prompt != confirming) {
                dialog_event = confirming ? EVENT_SYSTEM_DIALOGSTART : EVENT_SYSTEM_DIALOGEND;
            }
            state_->announced_prompt = confirming;
            state_->announced_generation = state_->generation;
            state_->announced_selection = selection;
            state_->announced_focus = focus;
        }
    }
    if (notify) {
        notify_restore_automation(state_->automation.Get(), reordered, selected, focused, changes);
        for (std::size_t index = 0; index < changes.size(); ++index) {
            const auto& change = changes[index];
            const auto& ids = kRestoreComboIds[index];
            if (change.expanded || change.enabled) {
                NotifyWinEvent(EVENT_OBJECT_STATECHANGE, window, OBJID_CLIENT, ids.field);
            }
            if (change.expanded) {
                NotifyWinEvent(EVENT_OBJECT_REORDER, window, OBJID_CLIENT, ids.field);
            }
            if (change.selected) {
                NotifyWinEvent(EVENT_OBJECT_VALUECHANGE, window, OBJID_CLIENT, ids.field);
                NotifyWinEvent(EVENT_OBJECT_SELECTION, window, OBJID_CLIENT, ids.first_option() + *change.selected);
            }
        }
        if (dialog_event) {
            NotifyWinEvent(dialog_event, window, OBJID_CLIENT, CHILDID_SELF);
        }
        if (reordered) {
            NotifyWinEvent(EVENT_OBJECT_REORDER, window, OBJID_CLIENT, CHILDID_SELF);
        }
        if (selected) {
            NotifyWinEvent(EVENT_OBJECT_SELECTION, window, OBJID_CLIENT, selection);
        }
        if (focused) {
            NotifyWinEvent(EVENT_OBJECT_FOCUS, window, OBJID_CLIENT, focus);
        }
    }
}

RestoreClient current_restore_client(HWND window, const std::weak_ptr<RestoreAccessibilityState>& owner) {
    const auto state = owner.lock();
    if (!state) {
        return {};
    }
    RestoreClient client;
    {
        std::lock_guard lock(state->mutex);
        if (!state->layout.available()) {
            return {};
        }
        client.generation = state->generation;
        for (std::size_t index = 0; index < client.combos.size(); ++index) {
            client.combos[index] = state->layout.combos[index].has_value();
        }
    }
    ComPtr<IAccessible> standard;
    if (SUCCEEDED(CreateStdAccessibleObject(window, OBJID_CLIENT, IID_IAccessible,
                                            reinterpret_cast<void**>(standard.GetAddressOf())))) {
        client.object.Attach(new (std::nothrow)
                                 RestoreAccessible(window, state, client.generation, std::move(standard)));
    }
    return client;
}

IRawElementProviderSimple* RestoreAccessibility::automation(HWND window) {
    if (!state_) {
        try {
            state_ = std::make_shared<RestoreAccessibilityState>();
        } catch (const std::bad_alloc&) {
            return nullptr;
        }
    }
    if (!state_->automation) {
        state_->automation = make_restore_automation(window, state_);
    }
    return state_->automation.Get();
}

std::optional<LRESULT> RestoreAccessibility::object(HWND window, WPARAM request, LPARAM object_id) {
    if (static_cast<LONG>(object_id) == UiaRootObjectId) {
        if (auto* provider = automation(window)) {
            return UiaReturnRawElementProvider(window, request, object_id, provider);
        }
    } else if (static_cast<LONG>(object_id) == OBJID_CLIENT) {
        const auto client = current_restore_client(window, state_);
        if (client.object) {
            return LresultFromObject(IID_IAccessible, request, client.object.Get());
        }
    }
    return {};
}

void RestoreAccessibility::disconnect(HWND window) {
    if (state_ && state_->automation) {
        UiaReturnRawElementProvider(window, 0, 0, nullptr);
    }
    state_.reset();
}

std::optional<AccessibleRestoreAction> RestoreAccessibility::action(WPARAM generation, LPARAM child) const {
    if (!state_) {
        return {};
    }
    std::lock_guard lock(state_->mutex);
    if (generation != state_->generation || !state_->layout.available()) {
        return {};
    }
    const auto& layout = state_->layout;
    for (std::size_t index = 0; index < layout.combos.size(); ++index) {
        const auto& ids = kRestoreComboIds[index];
        const auto& combo = layout.combos[index];
        const bool expand = child == ids.expand_request;
        if (!expand && child != ids.collapse_request()) {
            continue;
        }
        if (!combo || !combo->enabled || expand == combo->expanded) {
            return {};
        }
        return AccessibleRestoreAction{.target = expand ? RestoreActionTarget::ExpandCombo
                                                        : RestoreActionTarget::CollapseCombo,
                                       .combo = static_cast<RestoreComboKind>(index)};
    }
    const LONG count = child_count(layout);
    if (child < -count || child == CHILDID_SELF || child > count) {
        return {};
    }
    const auto id = static_cast<LONG>(child < 0 ? -child : child);
    if (layout.action_unavailable(id)) {
        return {};
    }
    if (const auto index = layout.combo_for_child(id)) {
        const auto& ids = kRestoreComboIds[*index];
        const bool field = id == ids.field;
        return AccessibleRestoreAction{.target =
                                           field ? RestoreActionTarget::ComboField : RestoreActionTarget::ComboOption,
                                       .row = field ? -1 : static_cast<int>(id - ids.first_option()),
                                       .invoke = !field && child < 0,
                                       .combo = static_cast<RestoreComboKind>(*index)};
    }
    if (const auto page = layout.child_page(id)) {
        return AccessibleRestoreAction{RestoreActionTarget::Navigation, -1, child < 0, true, {}, *page};
    }
    if (const auto input = layout.queue_input(id)) {
        return AccessibleRestoreAction{*input == 0 ? RestoreActionTarget::AddFiles : RestoreActionTarget::AddFolder, -1,
                                       child < 0, true};
    }
    if (layout.prompt) {
        if (!is_button(layout, id)) {
            return {};
        }
        const auto target =
            id == RestoreAccessibility::prompt_cancel ? RestoreActionTarget::Cancel : RestoreActionTarget::Allow;
        return AccessibleRestoreAction{target, -1, child < 0, true, layout.prompt};
    }
    if (layout.form == AccessibleExtractForm::Running && id == kButton) {
        return AccessibleRestoreAction{RestoreActionTarget::Stop, -1, child < 0, true};
    }
    if (layout.form != AccessibleExtractForm::Hidden && id != kButton) {
        const auto target =
            id == RestoreAccessibility::form_start ? RestoreActionTarget::Start : RestoreActionTarget::Destination;
        return AccessibleRestoreAction{target, -1, child < 0, true};
    }
    if (id == kButton) {
        return AccessibleRestoreAction{RestoreActionTarget::PageButton, -1, child < 0, true};
    }
    return AccessibleRestoreAction{RestoreActionTarget::Member, static_cast<int>(id - kFirstRow), false, child > 0};
}

}  // namespace flitzzip::app

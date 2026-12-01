#include "app/preview_accessibility.hpp"

#include "app/extract_preview.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <new>
#include <oleacc.h>
#include <utility>
#include <wrl/client.h>

namespace flitzzip::app {

struct PreviewAccessibilityState {
    std::mutex mutex;
    AccessiblePreviewLayout layout;
    ULONG_PTR generation = 1;
    ULONG_PTR announced_generation = 1;
    LONG announced_selection = 0;
    LONG announced_focus = 0;
};

namespace {

using Microsoft::WRL::ComPtr;

constexpr LONG kButton = PreviewAccessibility::button_child;
constexpr LONG kFirstRow = PreviewAccessibility::first_row_child;

LONG child_count(const AccessiblePreviewLayout& layout) {
    return layout.preview ? static_cast<LONG>(layout.preview->row_count) + 1 : 1;
}

// MSAA simple children have contiguous positive IDs. Publish a rectangle only for rows actually on screen.
RECT child_bounds(const AccessiblePreviewLayout& layout, LONG child) {
    if (child == CHILDID_SELF) {
        return layout.client;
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

HRESULT string_result(BSTR* value, const wchar_t* text) {
    if (!value) {
        return E_POINTER;
    }
    *value = SysAllocString(text);
    return *value ? S_OK : E_OUTOFMEMORY;
}

// The system marshals this object for MSAA and its UI Automation bridge. Queries only copy a shared snapshot.
// Closing or reopening the view disconnects old children, including actions still queued on the UI thread.
class PreviewAccessible final : public IAccessible {
  public:
    PreviewAccessible(HWND window, const std::shared_ptr<PreviewAccessibilityState>& state, ULONG_PTR generation,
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
            if (child == CHILDID_SELF) {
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
            if (child == CHILDID_SELF) {
                return integer(role, view.preview ? ROLE_SYSTEM_LIST : ROLE_SYSTEM_PANE);
            }
            return integer(role, child == kButton ? ROLE_SYSTEM_PUSHBUTTON : ROLE_SYSTEM_LISTITEM);
        });
    }
    HRESULT STDMETHODCALLTYPE get_accState(VARIANT id, VARIANT* state) override {
        return query(id, [&](const auto& view, LONG child) {
            LONG flags = child == CHILDID_SELF ? 0 : STATE_SYSTEM_FOCUSABLE;
            if (child == view.focused_child) {
                flags |= STATE_SYSTEM_FOCUSED;
            }
            if (child >= kFirstRow) {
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
        return query(
            id, [&](const auto&, LONG child) { return child == kButton ? string_result(name, L"Press") : S_FALSE; });
    }
    HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT id) override {
        return query(id, [&](const auto&, LONG child) { return child == kButton ? post(-child) : S_FALSE; });
    }
    HRESULT STDMETHODCALLTYPE accSelect(LONG flags, VARIANT id) override {
        if (!flags || (flags & ~(SELFLAG_TAKEFOCUS | SELFLAG_TAKESELECTION))) {
            return E_INVALIDARG;
        }
        return query(id, [&](const auto&, LONG child) {
            if (child == CHILDID_SELF || (child == kButton && (flags & SELFLAG_TAKESELECTION))) {
                return E_INVALIDARG;
            }
            return post((flags & SELFLAG_TAKEFOCUS) ? child : -child);
        });
    }

    HRESULT STDMETHODCALLTYPE get_accValue(VARIANT, BSTR* value) override {
        return absent(value);
    }
    HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT, BSTR* value) override {
        return absent(value);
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
    ~PreviewAccessible() = default;
    std::optional<AccessiblePreviewLayout> snapshot() const {
        if (const auto shared = state_.lock()) {
            std::lock_guard lock(shared->mutex);
            if (generation_ == shared->generation && shared->layout.available) {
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
        return PostMessageW(window_, PreviewAccessibility::action_message, generation_, child) ? S_OK : E_FAIL;
    }

    std::atomic<ULONG> refs_{1};
    HWND window_;
    std::weak_ptr<PreviewAccessibilityState> state_;
    ULONG_PTR generation_;
    ComPtr<IAccessible> standard_;
};

}  // namespace

bool PreviewAccessibility::has_listener() const {
    return state_ || IsWinEventHookInstalled(EVENT_OBJECT_FOCUS) || IsWinEventHookInstalled(EVENT_OBJECT_REORDER) ||
           IsWinEventHookInstalled(EVENT_OBJECT_SELECTION);
}

void PreviewAccessibility::update(HWND window, AccessiblePreviewLayout layout, bool notify) {
    if (!state_) {
        if (!layout.available) {
            return;
        }
        try {
            state_ = std::make_shared<PreviewAccessibilityState>();
        } catch (const std::bad_alloc&) {
            return;
        }
    }
    bool reordered = false;
    bool selected = false;
    bool focused = false;
    const LONG focus = layout.focused_child;
    const LONG selection = kFirstRow + layout.selected_row;
    {
        std::lock_guard lock(state_->mutex);
        const auto& prior = state_->layout;
        if (layout.available != prior.available || layout.preview != prior.preview) {
            ++state_->generation;
        }
        state_->layout = std::move(layout);
        if (notify) {
            reordered = state_->announced_generation != state_->generation;
            selected = state_->layout.preview && (reordered || selection != state_->announced_selection);
            focused = state_->layout.available && focus > 0 && (reordered || focus != state_->announced_focus);
            state_->announced_generation = state_->generation;
            state_->announced_selection = selection;
            state_->announced_focus = focus;
        }
    }
    if (notify) {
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

std::optional<LRESULT> PreviewAccessibility::object(HWND window, WPARAM request) const {
    if (!state_) {
        return {};
    }
    ULONG_PTR generation;
    {
        std::lock_guard lock(state_->mutex);
        if (!state_->layout.available) {
            return {};
        }
        generation = state_->generation;
    }
    ComPtr<IAccessible> standard;
    if (FAILED(CreateStdAccessibleObject(window, OBJID_CLIENT, IID_IAccessible,
                                         reinterpret_cast<void**>(standard.GetAddressOf())))) {
        return {};
    }
    ComPtr<PreviewAccessible> provider;
    provider.Attach(new (std::nothrow) PreviewAccessible(window, state_, generation, std::move(standard)));
    if (!provider) {
        return {};
    }
    return LresultFromObject(IID_IAccessible, request, provider.Get());
}

std::optional<AccessiblePreviewAction> PreviewAccessibility::action(WPARAM generation, LPARAM child) const {
    if (!state_) {
        return {};
    }
    std::lock_guard lock(state_->mutex);
    if (generation != state_->generation || !state_->layout.available) {
        return {};
    }
    if (child == -kButton) {
        return AccessiblePreviewAction{-1, true};
    }
    const LONG count = child_count(state_->layout);
    if (child < -count || child == CHILDID_SELF || child > count) {
        return {};
    }
    const bool focus = child > 0;
    const auto selected = static_cast<int>(focus ? child : -child);
    return AccessiblePreviewAction{selected - kFirstRow, false, focus};
}

}  // namespace flitzzip::app

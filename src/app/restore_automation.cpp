#include "app/restore_automation.hpp"
#include "app/restore_accessibility.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <new>
#include <utility>

namespace flitzzip::app {
namespace {

using Microsoft::WRL::ComPtr;

VARIANT child_id(LONG id) {
    VARIANT value{};
    value.vt = VT_I4;
    value.lVal = id;
    return value;
}

HRESULT automation_status(HRESULT status) {
    if (status == E_ACCESSDENIED) {
        return UIA_E_ELEMENTNOTENABLED;
    }
    return status == CO_E_OBJNOTCONNECTED ? static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE) : status;
}

CONTROLTYPEID control_type(LONG role) {
    switch (role) {
    case ROLE_SYSTEM_PUSHBUTTON:
        return UIA_ButtonControlTypeId;
    case ROLE_SYSTEM_STATICTEXT:
        return UIA_TextControlTypeId;
    case ROLE_SYSTEM_LIST:
        return UIA_ListControlTypeId;
    case ROLE_SYSTEM_LISTITEM:
        return UIA_ListItemControlTypeId;
    case ROLE_SYSTEM_COMBOBOX:
        return UIA_ComboBoxControlTypeId;
    case ROLE_SYSTEM_DIALOG:
        return UIA_WindowControlTypeId;
    default:
        return UIA_PaneControlTypeId;
    }
}

// Windows clients may retain the HWND provider across several dialogs. Children hold their original MSAA client.
class RestoreAutomation final : public IRawElementProviderSimple,
                                public IRawElementProviderFragment,
                                public IRawElementProviderFragmentRoot,
                                public IInvokeProvider,
                                public IExpandCollapseProvider,
                                public ISelectionProvider,
                                public ISelectionItemProvider {
  public:
    RestoreAutomation(HWND window, const std::shared_ptr<RestoreAccessibilityState>& state)
        : window_(window), state_(state) {}
    RestoreAutomation(RestoreAutomation* root, RestoreClient client, LONG child)
        : window_(root->window_), root_(root), client_(std::move(client)), child_(child) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        if (iid == IID_IUnknown || iid == __uuidof(IRawElementProviderSimple)) {
            *result = static_cast<IRawElementProviderSimple*>(this);
        } else if (iid == __uuidof(IRawElementProviderFragment)) {
            *result = static_cast<IRawElementProviderFragment*>(this);
        } else if (!child_ && iid == __uuidof(IRawElementProviderFragmentRoot)) {
            *result = static_cast<IRawElementProviderFragmentRoot*>(this);
        } else if (child_ && iid == __uuidof(IInvokeProvider)) {
            *result = static_cast<IInvokeProvider*>(this);
        } else if (is_policy_field() && iid == __uuidof(IExpandCollapseProvider)) {
            *result = static_cast<IExpandCollapseProvider*>(this);
        } else if ((!child_ || is_policy_field()) && iid == __uuidof(ISelectionProvider)) {
            *result = static_cast<ISelectionProvider*>(this);
        } else if (child_ && iid == __uuidof(ISelectionItemProvider)) {
            *result = static_cast<ISelectionItemProvider*>(this);
        } else {
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++references_;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = --references_;
        if (!remaining) {
            delete this;
        }
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* options) override {
        if (!options) {
            return E_POINTER;
        }
        *options = ProviderOptions_ServerSideProvider;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** provider) override {
        if (!provider) {
            return E_POINTER;
        }
        *provider = nullptr;
        return child_ ? S_OK : UiaHostProviderFromHwnd(window_, provider);
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID pattern, IUnknown** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        const auto current = client();
        if (!current.object) {
            return S_OK;
        }
        VARIANT role{};
        const auto status = current.object->get_accRole(child_id(child_), &role);
        if (FAILED(status)) {
            return automation_status(status);
        }
        if (pattern == UIA_InvokePatternId && role.lVal == ROLE_SYSTEM_PUSHBUTTON) {
            *result = static_cast<IInvokeProvider*>(this);
        } else if (pattern == UIA_SelectionItemPatternId && role.lVal == ROLE_SYSTEM_LISTITEM) {
            *result = static_cast<ISelectionItemProvider*>(this);
        } else if (pattern == UIA_ExpandCollapsePatternId && role.lVal == ROLE_SYSTEM_COMBOBOX) {
            *result = static_cast<IExpandCollapseProvider*>(this);
        } else if (pattern == UIA_SelectionPatternId &&
                   (role.lVal == ROLE_SYSTEM_LIST || role.lVal == ROLE_SYSTEM_COMBOBOX)) {
            *result = static_cast<ISelectionProvider*>(this);
        }
        if (*result) {
            AddRef();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID property, VARIANT* result) override {
        if (!result) {
            return E_POINTER;
        }
        VariantInit(result);
        const auto current = client();
        if (!current.object) {
            return S_OK;
        }
        const auto id = child_id(child_);
        if (property == UIA_NamePropertyId) {
            result->vt = VT_BSTR;
            return automation_status(current.object->get_accName(id, &result->bstrVal));
        }
        if (property == UIA_HelpTextPropertyId) {
            const auto status = current.object->get_accDescription(id, &result->bstrVal);
            if (status == S_OK) {
                result->vt = VT_BSTR;
            }
            return status == S_FALSE ? S_OK : automation_status(status);
        }
        if (property == UIA_ControlTypePropertyId || property == UIA_IsDialogPropertyId) {
            VARIANT role{};
            const auto status = current.object->get_accRole(id, &role);
            if (FAILED(status)) {
                return automation_status(status);
            }
            if (property == UIA_ControlTypePropertyId) {
                result->vt = VT_I4;
                result->lVal = control_type(role.lVal);
            } else {
                result->vt = VT_BOOL;
                result->boolVal = role.lVal == ROLE_SYSTEM_DIALOG ? VARIANT_TRUE : VARIANT_FALSE;
            }
            return S_OK;
        }
        if (property == UIA_HasKeyboardFocusPropertyId || property == UIA_IsKeyboardFocusablePropertyId ||
            property == UIA_IsOffscreenPropertyId || property == UIA_IsEnabledPropertyId ||
            property == UIA_IsControlElementPropertyId || property == UIA_IsContentElementPropertyId) {
            VARIANT flags{};
            const auto status = current.object->get_accState(id, &flags);
            if (FAILED(status)) {
                return automation_status(status);
            }
            bool value = true;
            if (property == UIA_HasKeyboardFocusPropertyId) {
                value = (flags.lVal & STATE_SYSTEM_FOCUSED) != 0;
            }
            if (property == UIA_IsKeyboardFocusablePropertyId) {
                value = (flags.lVal & STATE_SYSTEM_FOCUSABLE) != 0;
            }
            if (property == UIA_IsOffscreenPropertyId) {
                value = (flags.lVal & STATE_SYSTEM_OFFSCREEN) != 0;
            }
            if (property == UIA_IsEnabledPropertyId) {
                value = (flags.lVal & STATE_SYSTEM_UNAVAILABLE) == 0;
            }
            result->vt = VT_BOOL;
            result->boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection direction, IRawElementProviderFragment** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        const auto current = client();
        if (!current.object) {
            return S_OK;
        }
        LONG count = 0;
        const auto status = current.object->get_accChildCount(&count);
        if (FAILED(status)) {
            return automation_status(status);
        }
        if (current.has_overwrite_policy) {
            if (AccessibleOverwritePolicy::is_option(child_)) {
                if (direction == NavigateDirection_Parent) {
                    return make_child(current, AccessibleOverwritePolicy::field, result);
                }
                if ((direction == NavigateDirection_NextSibling && child_ == AccessibleOverwritePolicy::first_option) ||
                    (direction == NavigateDirection_PreviousSibling &&
                     child_ == AccessibleOverwritePolicy::last_option)) {
                    VARIANT flags{};
                    const auto read = current.object->get_accState(child_id(child_), &flags);
                    if (FAILED(read)) {
                        return automation_status(read);
                    }
                    if (!(flags.lVal & STATE_SYSTEM_INVISIBLE)) {
                        return make_child(current, child_ + (direction == NavigateDirection_NextSibling ? 1 : -1),
                                          result);
                    }
                }
                return S_OK;
            }
            if (is_policy_field() &&
                (direction == NavigateDirection_FirstChild || direction == NavigateDirection_LastChild)) {
                ExpandCollapseState state;
                const auto read = get_ExpandCollapseState(&state);
                if (FAILED(read) || state != ExpandCollapseState_Expanded) {
                    return read;
                }
                return make_child(current,
                                  direction == NavigateDirection_FirstChild ? AccessibleOverwritePolicy::first_option
                                                                            : AccessibleOverwritePolicy::last_option,
                                  result);
            }
            count = AccessibleOverwritePolicy::field;
        }
        if (child_ && direction == NavigateDirection_Parent) {
            return root_.CopyTo(result);
        }
        LONG next = 0;
        if (!child_ && direction == NavigateDirection_FirstChild && count) {
            next = 1;
        }
        if (!child_ && direction == NavigateDirection_LastChild) {
            next = count;
        }
        if (child_ && direction == NavigateDirection_NextSibling && child_ < count) {
            next = child_ + 1;
        }
        if (child_ > 1 && direction == NavigateDirection_PreviousSibling) {
            next = child_ - 1;
        }
        return next ? make_child(current, next, result) : S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** ids) override {
        if (!ids) {
            return E_POINTER;
        }
        *ids = nullptr;
        if (!child_) {
            return S_OK;  // The host supplies the root's runtime ID.
        }
        const auto generation = static_cast<std::uint64_t>(client_.generation);
        LONG values[] = {UiaAppendRuntimeId, static_cast<LONG>(generation >> 32), static_cast<LONG>(generation),
                         child_};
        auto array = SafeArrayCreateVector(VT_I4, 0, 4);
        if (!array) {
            return E_OUTOFMEMORY;
        }
        for (LONG i = 0; i < 4; ++i) {
            const auto status = SafeArrayPutElement(array, &i, &values[i]);
            if (FAILED(status)) {
                SafeArrayDestroy(array);
                return status;
            }
        }
        *ids = array;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* bounds) override {
        if (!bounds) {
            return E_POINTER;
        }
        *bounds = {};
        const auto current = client();
        if (!current.object) {
            return S_OK;
        }
        LONG left{}, top{}, width{}, height{};
        const auto status = current.object->accLocation(&left, &top, &width, &height, child_id(child_));
        if (FAILED(status)) {
            return automation_status(status);
        }
        *bounds = {static_cast<double>(left), static_cast<double>(top), static_cast<double>(width),
                   static_cast<double>(height)};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** roots) override {
        if (!roots) {
            return E_POINTER;
        }
        *roots = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFocus() override {
        return select(SELFLAG_TAKEFOCUS);
    }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** result) override {
        if (!result) {
            return E_POINTER;
        }
        return root_node()->QueryInterface(IID_PPV_ARGS(result));
    }
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y,
                                                       IRawElementProviderFragment** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        const auto current = client();
        constexpr auto minimum = (std::numeric_limits<LONG>::min)();
        constexpr auto maximum = (std::numeric_limits<LONG>::max)();
        if (!current.object || !(x >= minimum && x <= maximum && y >= minimum && y <= maximum)) {
            return S_OK;
        }
        VARIANT hit{};
        // A physical pixel contains its left and top edges, including at negative screen coordinates.
        const auto status =
            current.object->accHitTest(static_cast<LONG>(std::floor(x)), static_cast<LONG>(std::floor(y)), &hit);
        return from_id(current, status, hit, result);
    }
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        const auto current = client();
        if (!current.object) {
            return S_OK;
        }
        VARIANT focused{};
        const auto status = current.object->get_accFocus(&focused);
        return from_id(current, status, focused, result);
    }
    HRESULT STDMETHODCALLTYPE Invoke() override {
        return client_.object ? automation_status(client_.object->accDoDefaultAction(child_id(child_)))
                              : UIA_E_INVALIDOPERATION;
    }
    HRESULT STDMETHODCALLTYPE Expand() override {
        return set_policy_expanded(true);
    }
    HRESULT STDMETHODCALLTYPE Collapse() override {
        return set_policy_expanded(false);
    }
    HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(ExpandCollapseState* state) override {
        if (!state) {
            return E_POINTER;
        }
        *state = ExpandCollapseState_Collapsed;
        if (!is_policy_field()) {
            return UIA_E_INVALIDOPERATION;
        }
        VARIANT flags{};
        const auto status = client_.object->get_accState(child_id(child_), &flags);
        if (SUCCEEDED(status) && (flags.lVal & STATE_SYSTEM_EXPANDED)) {
            *state = ExpandCollapseState_Expanded;
        }
        return automation_status(status);
    }
    HRESULT STDMETHODCALLTYPE Select() override {
        return select(SELFLAG_TAKESELECTION);
    }
    HRESULT STDMETHODCALLTYPE AddToSelection() override {
        BOOL selected = FALSE;
        const auto status = get_IsSelected(&selected);
        return FAILED(status) || selected ? status : static_cast<HRESULT>(UIA_E_INVALIDOPERATION);
    }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override {
        BOOL selected = FALSE;
        const auto status = get_IsSelected(&selected);
        return FAILED(status) || !selected ? status : static_cast<HRESULT>(UIA_E_INVALIDOPERATION);
    }
    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL* selected) override {
        if (!selected) {
            return E_POINTER;
        }
        *selected = FALSE;
        if (!client_.object) {
            return UIA_E_INVALIDOPERATION;
        }
        VARIANT flags{};
        const auto status = client_.object->get_accState(child_id(child_), &flags);
        if (SUCCEEDED(status)) {
            *selected = (flags.lVal & STATE_SYSTEM_SELECTED) != 0;
        }
        return automation_status(status);
    }
    HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        if (client_.has_overwrite_policy && AccessibleOverwritePolicy::is_option(child_)) {
            BOOL selected;
            const auto status = get_IsSelected(&selected);
            if (FAILED(status)) {
                return status;
            }
            ComPtr<IRawElementProviderFragment> field;
            const auto created = make_child(client_, AccessibleOverwritePolicy::field, field.GetAddressOf());
            return FAILED(created) ? created : field.CopyTo(result);
        }
        return root_node()->QueryInterface(IID_PPV_ARGS(result));
    }
    HRESULT STDMETHODCALLTYPE GetSelection(SAFEARRAY** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        const auto current = client();
        if (!current.object) {
            return S_OK;
        }
        VARIANT id{};
        HRESULT status;
        if (is_policy_field()) {
            VARIANT flags{};
            status = current.object->get_accState(child_id(AccessibleOverwritePolicy::first_option), &flags);
            id = child_id((flags.lVal & STATE_SYSTEM_SELECTED) ? AccessibleOverwritePolicy::first_option
                                                               : AccessibleOverwritePolicy::last_option);
        } else {
            status = current.object->get_accSelection(&id);
        }
        if (status != S_OK || id.vt != VT_I4 || id.lVal <= 0) {
            return FAILED(status) ? automation_status(status) : S_OK;
        }
        ComPtr<IRawElementProviderFragment> item;
        const auto created = make_child(current, id.lVal, item.GetAddressOf());
        if (FAILED(created)) {
            return created;
        }
        ComPtr<IRawElementProviderSimple> selected;
        if (const auto queried = item.As(&selected); FAILED(queried)) {
            return queried;
        }
        auto array = SafeArrayCreateVector(VT_UNKNOWN, 0, 1);
        if (!array) {
            return E_OUTOFMEMORY;
        }
        LONG index = 0;
        const auto inserted = SafeArrayPutElement(array, &index, selected.Get());
        if (FAILED(inserted)) {
            SafeArrayDestroy(array);
            return inserted;
        }
        *result = array;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_CanSelectMultiple(BOOL* value) override {
        if (!value) {
            return E_POINTER;
        }
        *value = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_IsSelectionRequired(BOOL* value) override {
        if (!value) {
            return E_POINTER;
        }
        *value = TRUE;
        return S_OK;
    }

  private:
    bool is_policy_field() const {
        return client_.has_overwrite_policy && child_ == AccessibleOverwritePolicy::field;
    }
    // Send an absolute request even if another client has an opposite action waiting on the UI thread.
    HRESULT set_policy_expanded(bool expand) {
        ExpandCollapseState state;
        const auto status = get_ExpandCollapseState(&state);
        if (FAILED(status)) {
            return status;
        }
        const auto request =
            expand ? AccessibleOverwritePolicy::expand_request : AccessibleOverwritePolicy::collapse_request;
        return PostMessageW(window_, RestoreAccessibility::action_message, client_.generation, request) ? S_OK : E_FAIL;
    }
    RestoreAutomation* root_node() {
        return child_ ? root_.Get() : this;
    }
    RestoreClient client() const {
        return child_ ? client_ : current_restore_client(window_, state_);
    }
    HRESULT select(LONG flags) {
        return client_.object ? automation_status(client_.object->accSelect(flags, child_id(child_)))
                              : UIA_E_INVALIDOPERATION;
    }
    HRESULT make_child(const RestoreClient& current, LONG id, IRawElementProviderFragment** result) {
        *result = new (std::nothrow) RestoreAutomation(root_node(), current, id);
        return *result ? S_OK : E_OUTOFMEMORY;
    }
    HRESULT from_id(const RestoreClient& current, HRESULT status, const VARIANT& id,
                    IRawElementProviderFragment** result) {
        if (FAILED(status)) {
            return automation_status(status);
        }
        if (status != S_OK || id.vt != VT_I4) {
            return S_OK;
        }
        if (id.lVal == CHILDID_SELF) {
            return root_node()->QueryInterface(IID_PPV_ARGS(result));
        }
        return make_child(current, id.lVal, result);
    }
    std::atomic<ULONG> references_{1};
    HWND window_;
    std::weak_ptr<RestoreAccessibilityState> state_;
    ComPtr<RestoreAutomation> root_;
    RestoreClient client_;
    LONG child_ = CHILDID_SELF;
};

}  // namespace

ComPtr<IRawElementProviderSimple> make_restore_automation(HWND window,
                                                          const std::shared_ptr<RestoreAccessibilityState>& state) {
    ComPtr<IRawElementProviderSimple> provider;
    provider.Attach(new (std::nothrow) RestoreAutomation(window, state));
    return provider;
}

// Publish policy changes on the field that owns the two choices, including the selected item after its popup closes.
static void notify_overwrite_policy(IRawElementProviderSimple* root, const OverwritePolicyChange& change) {
    if (!change.expanded && !change.overwrite) {
        return;
    }
    ComPtr<IRawElementProviderFragment> tree, field;
    ComPtr<IRawElementProviderSimple> control;
    if (FAILED(root->QueryInterface(IID_PPV_ARGS(tree.GetAddressOf()))) ||
        FAILED(tree->Navigate(NavigateDirection_LastChild, field.GetAddressOf())) || !field ||
        FAILED(field.As(&control))) {
        return;
    }
    if (change.expanded) {
        const auto opened = child_id(ExpandCollapseState_Expanded);
        const auto closed = child_id(ExpandCollapseState_Collapsed);
        UiaRaiseAutomationPropertyChangedEvent(control.Get(), UIA_ExpandCollapseExpandCollapseStatePropertyId,
                                               *change.expanded ? closed : opened, *change.expanded ? opened : closed);
        UiaRaiseStructureChangedEvent(control.Get(), StructureChangeType_ChildrenInvalidated, nullptr, 0);
    }
    if (change.overwrite) {
        ComPtr<ISelectionProvider> selection;
        SAFEARRAY* items = nullptr;
        if (SUCCEEDED(control.As(&selection)) && SUCCEEDED(selection->GetSelection(&items)) && items) {
            LONG index = 0;
            ComPtr<IUnknown> selected;
            ComPtr<IRawElementProviderSimple> option;
            if (SUCCEEDED(SafeArrayGetElement(items, &index, selected.GetAddressOf())) && selected &&
                SUCCEEDED(selected.As(&option))) {
                UiaRaiseAutomationEvent(option.Get(), UIA_SelectionItem_ElementSelectedEventId);
            }
            SafeArrayDestroy(items);
        }
    }
}

void notify_restore_automation(IRawElementProviderSimple* root, bool reordered, bool selected, bool focused,
                               const OverwritePolicyChange& policy) {
    if (!root || !UiaClientsAreListening()) {
        return;
    }
    if (reordered) {
        UiaRaiseStructureChangedEvent(root, StructureChangeType_ChildrenInvalidated, nullptr, 0);
    }
    notify_overwrite_policy(root, policy);
    ComPtr<IRawElementProviderFragmentRoot> fragment;
    ComPtr<IRawElementProviderFragment> item;
    if (focused && SUCCEEDED(root->QueryInterface(IID_PPV_ARGS(fragment.GetAddressOf()))) &&
        SUCCEEDED(fragment->GetFocus(item.GetAddressOf())) && item) {
        ComPtr<IRawElementProviderSimple> control;
        if (SUCCEEDED(item.As(&control))) {
            UiaRaiseAutomationEvent(control.Get(), UIA_AutomationFocusChangedEventId);
        }
    }
    if (selected) {
        UiaRaiseAutomationEvent(root, UIA_Selection_InvalidatedEventId);
    }
}

}  // namespace flitzzip::app

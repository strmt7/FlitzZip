#include "app/restore_accessibility.hpp"
#include "app/extract_preview.hpp"
#include "app/main_window_state.hpp"
#include "native_accessibility_apartment.hpp"

#include <type_traits>
#include <uiautomation.h>
#include <wrl/client.h>

namespace {

using flitzzip_test::NativeAccessibilityApartment;
using Microsoft::WRL::ComPtr;

// Give the provider a real HWND and a COM apartment without starting the desktop or a background operation.
struct AutomationFixture {
    NativeAccessibilityApartment apartment;
    std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> window{
        CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr), &DestroyWindow};
    flitzzip::app::RestoreAccessibility server;
    ComPtr<IRawElementProviderSimple> root;

    AutomationFixture() {
        REQUIRE_TRUE(window != nullptr);
        root = server.automation(window.get());
        REQUIRE_TRUE(root != nullptr);
    }
    ~AutomationFixture() {
        server.disconnect(window.get());
    }
};

}  // namespace

// Windows may queue opposite requests from different clients before the first expansion reaches the UI thread.
TEST_CASE(main_window_automation_overwrite_combo_owns_choices_and_orders_absolute_requests) {
    using namespace flitzzip::app;
    AutomationFixture fixture;
    AccessibleRestoreLayout layout;
    layout.page = Page::Extract;
    layout.form = AccessibleExtractForm::Waiting;
    constexpr std::array<std::wstring_view, 2> choices{L"Ask before overwriting", L"Overwrite without asking"};
    layout.combos[0] = AccessibleRestoreCombo{.label = L"Overwrite policy", .choices = choices};
    const auto publish = [&] { fixture.server.update(fixture.window.get(), layout, false); };
    publish();
    ComPtr<IRawElementProviderFragment> root, field, option;
    REQUIRE_EQ(fixture.root.As(&root), S_OK);
    REQUIRE_EQ(root->Navigate(NavigateDirection_LastChild, field.GetAddressOf()), S_OK);
    ComPtr<IRawElementProviderSimple> combo;
    REQUIRE_EQ(field.As(&combo), S_OK);
    ComPtr<IUnknown> pattern;
    REQUIRE_EQ(combo->GetPatternProvider(UIA_ExpandCollapsePatternId, pattern.GetAddressOf()), S_OK);
    ComPtr<IExpandCollapseProvider> dropdown;
    REQUIRE_EQ(pattern.As(&dropdown), S_OK);
    auto next_action = [&] {
        MSG message{};
        REQUIRE_TRUE(PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                                  RestoreAccessibility::action_message, PM_REMOVE) != FALSE);
        return fixture.server.action(message.wParam, message.lParam);
    };
    REQUIRE_EQ(field->Navigate(NavigateDirection_FirstChild, option.GetAddressOf()), S_OK);
    REQUIRE_TRUE(!option);
    REQUIRE_EQ(dropdown->Expand(), S_OK);
    REQUIRE_EQ(dropdown->Expand(), S_OK);
    REQUIRE_EQ(dropdown->Collapse(), S_OK);
    const auto open = next_action();
    REQUIRE_TRUE(open && open->target == RestoreActionTarget::ExpandCombo);
    layout.combos[0]->expanded = true;
    publish();
    REQUIRE_TRUE(!next_action());
    const auto close = next_action();
    REQUIRE_TRUE(close && close->target == RestoreActionTarget::CollapseCombo);
    ExpandCollapseState state;
    REQUIRE_EQ(dropdown->get_ExpandCollapseState(&state), S_OK);
    REQUIRE_EQ(state, ExpandCollapseState_Expanded);
    REQUIRE_EQ(field->Navigate(NavigateDirection_LastChild, option.GetAddressOf()), S_OK);
    ComPtr<IRawElementProviderSimple> item;
    REQUIRE_EQ(option.As(&item), S_OK);
    REQUIRE_EQ(item->GetPatternProvider(UIA_SelectionItemPatternId, pattern.ReleaseAndGetAddressOf()), S_OK);
    ComPtr<ISelectionItemProvider> choice;
    REQUIRE_EQ(pattern.As(&choice), S_OK);
    BOOL selected = TRUE;
    REQUIRE_EQ(choice->get_IsSelected(&selected), S_OK);
    REQUIRE_EQ(selected, FALSE);
    REQUIRE_EQ(choice->Select(), S_OK);
    const auto select = next_action();
    REQUIRE_TRUE(select && select->target == RestoreActionTarget::ComboOption && select->row == 1 && select->invoke);
    layout.combos[0]->expanded = false;
    layout.combos[0]->selected = 1;
    publish();
    REQUIRE_EQ(choice->get_IsSelected(&selected), S_OK);
    REQUIRE_EQ(selected, TRUE);
    REQUIRE_EQ(choice->Select(), static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED));
    REQUIRE_EQ(dropdown->get_ExpandCollapseState(&state), S_OK);
    REQUIRE_EQ(state, ExpandCollapseState_Collapsed);
    REQUIRE_EQ(dropdown->Expand(), S_OK);
    layout = {};
    layout.page = Page::Queue;
    publish();
    REQUIRE_TRUE(!next_action());
    REQUIRE_EQ(dropdown->Expand(), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
}

// Purpose: Test the independent encoding combo as a Windows selection control.
// Inputs: Both Extract combos, an expanded three-choice menu and a disabled encoding field.
// Outputs: Native navigation reaches each choice and refuses stale selection after availability changes.
TEST_CASE(main_window_automation_encoding_combo_exposes_three_choices_and_disabled_state) {
    using namespace flitzzip::app;
    AutomationFixture fixture;
    constexpr std::array<std::wstring_view, 2> overwrite_choices{L"Ask before overwriting",
                                                                 L"Overwrite without asking"};
    constexpr std::array<std::wstring_view, 3> encoding_choices{L"UTF-8", L"Windows ANSI", L"Format default"};
    AccessibleRestoreLayout layout;
    layout.page = Page::Extract;
    layout.form = AccessibleExtractForm::Ready;
    layout.combos[0] = AccessibleRestoreCombo{.label = L"Overwrite policy", .choices = overwrite_choices};
    layout.combos[1] = AccessibleRestoreCombo{
        .label = L"Member name encoding", .choices = encoding_choices, .selected = 2, .expanded = true};
    const auto publish = [&] { fixture.server.update(fixture.window.get(), layout, false); };
    publish();

    ComPtr<IRawElementProviderFragment> root, encoding, overwrite, previous, option;
    REQUIRE_EQ(fixture.root.As(&root), S_OK);
    REQUIRE_EQ(root->Navigate(NavigateDirection_LastChild, encoding.GetAddressOf()), S_OK);
    REQUIRE_TRUE(encoding);
    REQUIRE_EQ(encoding->Navigate(NavigateDirection_PreviousSibling, overwrite.GetAddressOf()), S_OK);
    REQUIRE_TRUE(overwrite);
    REQUIRE_EQ(overwrite->Navigate(NavigateDirection_NextSibling, previous.GetAddressOf()), S_OK);
    REQUIRE_TRUE(previous);
    REQUIRE_EQ(previous->Navigate(NavigateDirection_FirstChild, option.GetAddressOf()), S_OK);
    for (std::size_t row = 0; row < encoding_choices.size(); ++row) {
        REQUIRE_TRUE(option);
        ComPtr<IRawElementProviderSimple> item;
        REQUIRE_EQ(option.As(&item), S_OK);
        VARIANT name{};
        REQUIRE_EQ(item->GetPropertyValue(UIA_NamePropertyId, &name), S_OK);
        const std::wstring label(name.bstrVal, SysStringLen(name.bstrVal));
        VariantClear(&name);
        REQUIRE_EQ(label, encoding_choices[row]);
        ComPtr<ISelectionItemProvider> choice;
        REQUIRE_EQ(item.As(&choice), S_OK);
        BOOL selected = FALSE;
        REQUIRE_EQ(choice->get_IsSelected(&selected), S_OK);
        REQUIRE_EQ(selected != FALSE, row == 2);
        REQUIRE_EQ(option->Navigate(NavigateDirection_NextSibling, previous.ReleaseAndGetAddressOf()), S_OK);
        option = std::move(previous);
    }
    REQUIRE_TRUE(!option);
    ComPtr<IExpandCollapseProvider> dropdown;
    REQUIRE_EQ(encoding.As(&dropdown), S_OK);
    layout.combos[1]->expanded = false;
    layout.combos[1]->enabled = false;
    publish();
    REQUIRE_EQ(dropdown->Expand(), static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED));

    ComPtr<ISelectionProvider> selection_provider;
    REQUIRE_EQ(encoding.As(&selection_provider), S_OK);
    SAFEARRAY* selection = nullptr;
    REQUIRE_EQ(selection_provider->GetSelection(&selection), S_OK);
    const std::unique_ptr<SAFEARRAY, decltype(&SafeArrayDestroy)> selected(selection, &SafeArrayDestroy);
    REQUIRE_TRUE(selected != nullptr);
    LONG index = 0;
    ComPtr<IUnknown> value;
    REQUIRE_EQ(SafeArrayGetElement(selected.get(), &index, value.GetAddressOf()), S_OK);
    ComPtr<IRawElementProviderSimple> named_value;
    REQUIRE_EQ(value.As(&named_value), S_OK);
    VARIANT name{};
    REQUIRE_EQ(named_value->GetPropertyValue(UIA_NamePropertyId, &name), S_OK);
    REQUIRE_EQ(name.vt, VT_BSTR);
    const std::wstring label(name.bstrVal, SysStringLen(name.bstrVal));
    VariantClear(&name);
    REQUIRE_EQ(label, L"Format default");
}

// Exercise the same native UI Automation root before a view exists, through a change, and after disconnection.
TEST_CASE(main_window_restore_automation_root_tracks_views_and_rejects_stale_actions) {
    using flitzzip::app::AccessibleRestoreLayout;
    using flitzzip::app::RestoreAccessibility;
    using flitzzip::app::RestoreActionTarget;
    using Microsoft::WRL::ComPtr;
    AutomationFixture fixture;
    ComPtr<IRawElementProviderFragment> tree;
    REQUIRE_EQ(fixture.root.As(&tree), S_OK);
    ComPtr<IRawElementProviderFragment> child;
    REQUIRE_EQ(tree->Navigate(NavigateDirection_FirstChild, child.GetAddressOf()), S_OK);
    REQUIRE_TRUE(!child);

    AccessibleRestoreLayout form;
    form.form = flitzzip::app::AccessibleExtractForm::Waiting;
    form.action_help = L"Restore the missing archive.";
    form.destination = L"chosen";
    form.controls[2] = RECT{42, 64, 142, 84};
    fixture.server.update(fixture.window.get(), form, false);
    REQUIRE_EQ(tree->Navigate(NavigateDirection_FirstChild, child.GetAddressOf()), S_OK);
    ComPtr<IRawElementProviderSimple> preview;
    REQUIRE_EQ(child.As(&preview), S_OK);
    for (const PROPERTYID property : {UIA_IsEnabledPropertyId, UIA_IsKeyboardFocusablePropertyId}) {
        VARIANT flag{};
        REQUIRE_EQ(preview->GetPropertyValue(property, &flag), S_OK);
        REQUIRE_TRUE(flag.vt == VT_BOOL && flag.boolVal == VARIANT_FALSE);
    }
    VARIANT help{};
    REQUIRE_EQ(preview->GetPropertyValue(UIA_HelpTextPropertyId, &help), S_OK);
    REQUIRE_TRUE(help.vt == VT_BSTR && std::wstring_view(help.bstrVal) == form.action_help);
    VariantClear(&help);
    REQUIRE_EQ(child->SetFocus(), static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED));
    ComPtr<IUnknown> disabled_pattern;
    REQUIRE_EQ(preview->GetPatternProvider(UIA_InvokePatternId, disabled_pattern.GetAddressOf()), S_OK);
    ComPtr<IInvokeProvider> disabled;
    REQUIRE_EQ(disabled_pattern.As(&disabled), S_OK);
    REQUIRE_EQ(disabled->Invoke(), static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED));
    child.Reset();
    REQUIRE_EQ(tree->Navigate(NavigateDirection_LastChild, child.GetAddressOf()), S_OK);
    REQUIRE_TRUE(child != nullptr);
    ComPtr<IRawElementProviderSimple> destination;
    REQUIRE_EQ(child.As(&destination), S_OK);
    REQUIRE_EQ(destination->GetPropertyValue(UIA_HelpTextPropertyId, &help), S_OK);
    REQUIRE_EQ(help.vt, VT_EMPTY);
    VARIANT name{};
    REQUIRE_EQ(destination->GetPropertyValue(UIA_NamePropertyId, &name), S_OK);
    const std::wstring label(name.bstrVal, SysStringLen(name.bstrVal));
    VariantClear(&name);
    REQUIRE_EQ(label, L"Destination: chosen");
    UiaRect bounds{};
    REQUIRE_EQ(child->get_BoundingRectangle(&bounds), S_OK);
    REQUIRE_TRUE(bounds.left == 42 && bounds.top == 64 && bounds.width == 100 && bounds.height == 20);
    ComPtr<IUnknown> pattern;
    REQUIRE_EQ(destination->GetPatternProvider(UIA_InvokePatternId, pattern.GetAddressOf()), S_OK);
    REQUIRE_TRUE(pattern != nullptr);
    ComPtr<IInvokeProvider> invoke;
    REQUIRE_EQ(pattern.As(&invoke), S_OK);
    REQUIRE_EQ(invoke->Invoke(), S_OK);
    MSG message{};
    REQUIRE_TRUE(PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                              RestoreAccessibility::action_message, PM_REMOVE) != FALSE);
    const auto action = fixture.server.action(message.wParam, message.lParam);
    REQUIRE_TRUE(action && action->target == RestoreActionTarget::Destination && action->invoke);

    form = {};
    form.prompt =
        std::make_shared<const flitzzip::app::ExtractOverwritePrompt>(L"1 existing file", L"chosen/file", true);
    form.focused_child = RestoreAccessibility::prompt_cancel;
    fixture.server.update(fixture.window.get(), form, false);
    REQUIRE_EQ(invoke->Invoke(), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
    ComPtr<IRawElementProviderFragmentRoot> fragment;
    REQUIRE_EQ(fixture.root.As(&fragment), S_OK);
    ComPtr<IRawElementProviderFragment> focus;
    REQUIRE_EQ(fragment->GetFocus(focus.GetAddressOf()), S_OK);
    REQUIRE_TRUE(focus != nullptr);
    ComPtr<IRawElementProviderSimple> cancel;
    REQUIRE_EQ(focus.As(&cancel), S_OK);
    REQUIRE_EQ(cancel->GetPropertyValue(UIA_NamePropertyId, &name), S_OK);
    const std::wstring focused_label(name.bstrVal, SysStringLen(name.bstrVal));
    VariantClear(&name);
    REQUIRE_EQ(focused_label, L"Cancel");
    fixture.server.disconnect(fixture.window.get());
    REQUIRE_EQ(cancel->GetPropertyValue(UIA_NamePropertyId, &name), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
    REQUIRE_TRUE(!PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                               RestoreAccessibility::action_message, PM_REMOVE));
}

// Windows uses signed physical screen coordinates for monitors above or left of the primary display.
TEST_CASE(main_window_automation_hit_test_agrees_with_fractional_negative_screen_bounds) {
    using namespace flitzzip::app;
    using Microsoft::WRL::ComPtr;
    AutomationFixture fixture;
    ComPtr<IRawElementProviderFragmentRoot> tree;
    REQUIRE_EQ(fixture.root.As(&tree), S_OK);
    AccessibleRestoreLayout layout;
    layout.page = Page::About;
    layout.client = {-250, -170, 350, 240};
    layout.navigation = {{-180, -120, -80, 120}, 30};
    fixture.server.update(fixture.window.get(), layout, false);
    const auto at = [&](double x, double y) {
        ComPtr<IRawElementProviderFragment> item;
        REQUIRE_EQ(tree->ElementProviderFromPoint(x, y, item.GetAddressOf()), S_OK);
        return item;
    };
    const auto require_bounds = [&](double x, double y, const RECT& expected) {
        const auto item = at(x, y);
        REQUIRE_TRUE(item != nullptr);
        UiaRect bounds{};
        REQUIRE_EQ(item->get_BoundingRectangle(&bounds), S_OK);
        REQUIRE_EQ(bounds.left, expected.left);
        REQUIRE_EQ(bounds.top, expected.top);
        REQUIRE_EQ(bounds.width, expected.right - expected.left);
        REQUIRE_EQ(bounds.height, expected.bottom - expected.top);
    };
    require_bounds(-80.5, -90.5, layout.navigation.button(Page::Queue));
    require_bounds(-120.0, -90.0, layout.navigation.button(Page::Compress));
    require_bounds(-180.25, -105.0, layout.client);
    require_bounds(-80.0, -105.0, layout.client);
    REQUIRE_TRUE(!at(-250.25, -105.0));
    fixture.server.disconnect(fixture.window.get());
}

// An invocation posted before work starts cannot switch tabs later. A newly acquired locked button reports why.
TEST_CASE(main_window_automation_navigation_tracks_operation_lock) {
    using namespace flitzzip::app;
    using Microsoft::WRL::ComPtr;
    AutomationFixture fixture;
    ComPtr<IRawElementProviderFragment> tree;
    REQUIRE_EQ(fixture.root.As(&tree), S_OK);
    AccessibleRestoreLayout layout;
    layout.page = Page::Queue;
    layout.navigation = {{10, 50, 90, 520}, 60};
    fixture.server.update(fixture.window.get(), layout, false);
    auto last_button = [&] {
        ComPtr<IRawElementProviderFragment> last;
        REQUIRE_EQ(tree->Navigate(NavigateDirection_LastChild, last.GetAddressOf()), S_OK);
        REQUIRE_TRUE(last != nullptr);
        ComPtr<IRawElementProviderSimple> button;
        REQUIRE_EQ(last.As(&button), S_OK);
        return button;
    };
    auto invoke = [](IRawElementProviderSimple* button) {
        ComPtr<IUnknown> pattern;
        REQUIRE_EQ(button->GetPatternProvider(UIA_InvokePatternId, pattern.GetAddressOf()), S_OK);
        REQUIRE_TRUE(pattern != nullptr);
        ComPtr<IInvokeProvider> action;
        REQUIRE_EQ(pattern.As(&action), S_OK);
        return action;
    };
    auto about = last_button();
    auto original = invoke(about.Get());
    REQUIRE_EQ(original->Invoke(), S_OK);
    MSG message{};
    REQUIRE_TRUE(PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                              RestoreAccessibility::action_message, PM_REMOVE) != FALSE);
    layout.navigation_locked = true;
    fixture.server.update(fixture.window.get(), layout, false);
    REQUIRE_TRUE(!fixture.server.action(message.wParam, message.lParam));
    REQUIRE_EQ(original->Invoke(), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
    about = last_button();
    VARIANT enabled{};
    REQUIRE_EQ(about->GetPropertyValue(UIA_IsEnabledPropertyId, &enabled), S_OK);
    REQUIRE_TRUE(enabled.vt == VT_BOOL && enabled.boolVal == VARIANT_FALSE);
    REQUIRE_EQ(invoke(about.Get())->Invoke(), static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED));
    REQUIRE_TRUE(!PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                               RestoreAccessibility::action_message, PM_REMOVE));
    layout.navigation_locked = false;
    fixture.server.update(fixture.window.get(), layout, false);
    REQUIRE_EQ(invoke(last_button().Get())->Invoke(), S_OK);
    REQUIRE_TRUE(PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                              RestoreAccessibility::action_message, PM_REMOVE) != FALSE);
    const auto action = fixture.server.action(message.wParam, message.lParam);
    REQUIRE_TRUE(action && action->target == RestoreActionTarget::Navigation && action->page == Page::About &&
                 action->invoke);
    fixture.server.disconnect(fixture.window.get());
}

// Exercise the selection container through its public COM ABI, including off-screen rows and stale selection.
TEST_CASE(main_window_restore_automation_returns_selected_simple_provider) {
    using flitzzip::app::AccessibleRestoreLayout;
    using flitzzip::app::ExtractPreview;
    using flitzzip::app::RestoreAccessibility;
    using flitzzip::app::RestoreActionTarget;
    using Microsoft::WRL::ComPtr;
    AutomationFixture fixture;
    const auto preview = std::make_shared<ExtractPreview>();
    preview->archives.resize(2);
    preview->archives[1].first_row = 1;
    preview->row_count = 2;
    AccessibleRestoreLayout layout;
    layout.preview = preview;
    layout.rows = RECT{20, 40, 220, 60};
    layout.row_height = 20;
    layout.visible_rows = 1;
    fixture.server.update(fixture.window.get(), layout, false);

    ComPtr<IUnknown> pattern;
    REQUIRE_EQ(fixture.root->GetPatternProvider(UIA_SelectionPatternId, pattern.GetAddressOf()), S_OK);
    REQUIRE_TRUE(pattern != nullptr);
    ComPtr<ISelectionProvider> selection;
    REQUIRE_EQ(pattern.As(&selection), S_OK);
    SAFEARRAY* raw_selection = nullptr;
    REQUIRE_EQ(selection->GetSelection(&raw_selection), S_OK);
    const std::unique_ptr<SAFEARRAY, decltype(&SafeArrayDestroy)> selected(raw_selection, &SafeArrayDestroy);
    REQUIRE_TRUE(selected != nullptr);
    LONG index = 0;
    ComPtr<IUnknown> actual;
    REQUIRE_EQ(SafeArrayGetElement(selected.get(), &index, actual.GetAddressOf()), S_OK);
    REQUIRE_TRUE(actual != nullptr);
    ComPtr<IRawElementProviderSimple> expected;
    REQUIRE_EQ(actual.As(&expected), S_OK);
    REQUIRE_TRUE(actual.Get() == static_cast<IUnknown*>(expected.Get()));

    ComPtr<IRawElementProviderFragment> tree;
    REQUIRE_EQ(fixture.root.As(&tree), S_OK);
    ComPtr<IRawElementProviderFragment> last_row;
    REQUIRE_EQ(tree->Navigate(NavigateDirection_LastChild, last_row.GetAddressOf()), S_OK);
    REQUIRE_TRUE(last_row != nullptr);
    UiaRect bounds{};
    REQUIRE_EQ(last_row->get_BoundingRectangle(&bounds), S_OK);
    REQUIRE_TRUE(bounds.height == 0);
    ComPtr<IRawElementProviderSimple> row;
    REQUIRE_EQ(last_row.As(&row), S_OK);
    REQUIRE_EQ(row->GetPatternProvider(UIA_SelectionItemPatternId, pattern.ReleaseAndGetAddressOf()), S_OK);
    REQUIRE_TRUE(pattern != nullptr);
    ComPtr<ISelectionItemProvider> item;
    REQUIRE_EQ(pattern.As(&item), S_OK);
    REQUIRE_EQ(item->AddToSelection(), static_cast<HRESULT>(UIA_E_INVALIDOPERATION));
    REQUIRE_EQ(item->Select(), S_OK);
    MSG message{};
    REQUIRE_TRUE(PeekMessageW(&message, fixture.window.get(), RestoreAccessibility::action_message,
                              RestoreAccessibility::action_message, PM_REMOVE) != FALSE);
    const auto action = fixture.server.action(message.wParam, message.lParam);
    REQUIRE_TRUE(action && action->target == RestoreActionTarget::Member && action->row == 1);
    layout.selected_row = 1;
    layout.first_row = 1;
    fixture.server.update(fixture.window.get(), layout, false);
    BOOL is_selected = FALSE;
    REQUIRE_EQ(item->get_IsSelected(&is_selected), S_OK);
    REQUIRE_EQ(is_selected, TRUE);
    REQUIRE_EQ(last_row->get_BoundingRectangle(&bounds), S_OK);
    REQUIRE_TRUE(bounds.top == 40 && bounds.height == 20);
    REQUIRE_EQ(item->RemoveFromSelection(), static_cast<HRESULT>(UIA_E_INVALIDOPERATION));
    fixture.server.disconnect(fixture.window.get());
    REQUIRE_EQ(item->Select(), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
}

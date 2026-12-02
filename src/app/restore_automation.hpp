#pragma once

#include <memory>
#include <windows.h>
#include <oleacc.h>
#include <uiautomation.h>
#include <wrl/client.h>

namespace flitzzip::app {

struct RestoreAccessibilityState;

// A child always uses the client and generation that introduced it. The HWND root follows the current view.
struct RestoreClient {
    Microsoft::WRL::ComPtr<IAccessible> object;
    ULONG_PTR generation{};
};

RestoreClient current_restore_client(HWND window, const std::weak_ptr<RestoreAccessibilityState>& state);
Microsoft::WRL::ComPtr<IRawElementProviderSimple>
make_restore_automation(HWND window, const std::shared_ptr<RestoreAccessibilityState>& state);
void notify_restore_automation(IRawElementProviderSimple* root, bool reordered, bool selected, bool focused);

}  // namespace flitzzip::app

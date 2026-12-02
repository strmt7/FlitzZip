#pragma once

#include <memory>
#include <optional>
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
    bool has_overwrite_policy = false;
};

RestoreClient current_restore_client(HWND window, const std::weak_ptr<RestoreAccessibilityState>& state);
Microsoft::WRL::ComPtr<IRawElementProviderSimple>
make_restore_automation(HWND window, const std::shared_ptr<RestoreAccessibilityState>& state);
struct OverwritePolicyChange {
    std::optional<bool> expanded;
    std::optional<bool> overwrite;
};
void notify_restore_automation(IRawElementProviderSimple* root, bool reordered, bool selected, bool focused,
                               const OverwritePolicyChange& policy);

}  // namespace flitzzip::app

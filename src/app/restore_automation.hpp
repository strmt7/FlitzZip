#pragma once

#include "app/restore_accessibility.hpp"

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
    std::array<bool, kRestoreComboIds.size()> combos{};

    [[nodiscard]] std::optional<std::size_t> combo_for_child(LONG id) const noexcept {
        for (std::size_t index = 0; index < combos.size(); ++index) {
            if (combos[index] && kRestoreComboIds[index].contains(id)) {
                return index;
            }
        }
        return std::nullopt;
    }
};

RestoreClient current_restore_client(HWND window, const std::weak_ptr<RestoreAccessibilityState>& state);
Microsoft::WRL::ComPtr<IRawElementProviderSimple>
make_restore_automation(HWND window, const std::shared_ptr<RestoreAccessibilityState>& state);
struct RestoreComboChange {
    bool present = false;
    std::optional<bool> enabled;
    std::optional<bool> expanded;
    std::optional<int> selected;
};
void notify_restore_automation(IRawElementProviderSimple* root, bool reordered, bool selected, bool focused,
                               const std::array<RestoreComboChange, kRestoreComboIds.size()>& changes);

}  // namespace flitzzip::app

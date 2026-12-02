#pragma once

#include <algorithm>
#include <array>
#include <optional>
#include <windows.h>

namespace flitzzip::app {

enum class Page { Queue, Compress, Extract, Security, History, Gpu, Settings, About };

inline constexpr std::array kPageNames{L"Queue",   L"Compress", L"Extract",  L"Security",
                                       L"History", L"System",   L"Settings", L"About"};
inline constexpr int kPageCount = static_cast<int>(kPageNames.size());
static_assert(kPageCount == static_cast<int>(Page::About) + 1);

// Coordinates belong to the caller's client or screen space. Only the area below the upper gap holds buttons.
struct NavigationRail {
    RECT bounds{};
    int item_height = 1;

    // Clip the requested page to the rail. A page below the client has an empty rectangle.
    [[nodiscard]] RECT button(Page page) const noexcept {
        const LONG top = (std::min)(bounds.top + static_cast<int>(page) * item_height, bounds.bottom);
        return {bounds.left, top, bounds.right, (std::min)(top + item_height, bounds.bottom)};
    }

    // Admit the point against the painted rail before mapping its vertical offset to a page.
    [[nodiscard]] std::optional<Page> hit(POINT point) const noexcept {
        if (!PtInRect(&bounds, point) || item_height <= 0) {
            return {};
        }
        const auto index = (point.y - bounds.top) / item_height;
        return index < kPageCount ? std::optional{static_cast<Page>(index)} : std::nullopt;
    }
};

}  // namespace flitzzip::app

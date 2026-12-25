#pragma once

#if defined(_WIN32)
#include "core/result.hpp"

#include <windows.h>
#include <compressapi.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Original inbox decoder seam for admitted independent classic WIM XPRESS-HUFF
// windows. The Windows SDK and OS Cabinet implementation are used in place;
// neither a supplier codec nor a redistributable DLL is provided here.
// A successful native count is not integrity proof. The resource owner must
// establish full same-view geometry and compare the complete WIM resource hash.
namespace flitzzip::wim_detail {

using CabinetBytes = std::vector<std::uint8_t>;

struct CabinetXpressChunkResult {
    bool native_success{};
    std::uint32_t native_status{};
    std::size_t reported_bytes{};
    // Only present when the native call both succeeded and returned the exact
    // requested logical extent. Never expose a failed or partial output.
    CabinetBytes exact_count_bytes;
};

inline constexpr std::size_t kClassicXpressWindow = 32768U;
inline constexpr std::size_t kXpressCodebookBytes = 256U;

// Confirm the imported module resolves to the current process's normal inbox
// system directory. This is post-load path corroboration, not a pre-main loader,
// signature, arbitrary-memory, or commercial-rights assurance.
inline void require_inbox_cabinet_path() {
    std::array<wchar_t, 32768U> module_path{};
    std::array<wchar_t, 32768U> system_path{};
    const auto module = GetModuleHandleW(L"Cabinet.dll");
    if (module == nullptr) {
        throw ArchiveError("WIM inbox Cabinet module is unavailable");
    }
    const auto module_count = GetModuleFileNameW(module, module_path.data(), static_cast<DWORD>(module_path.size()));
    const auto system_count = GetSystemDirectoryW(system_path.data(), static_cast<UINT>(system_path.size()));
    if (module_count == 0U || module_count >= module_path.size() || system_count == 0U ||
        system_count >= system_path.size()) {
        throw ArchiveError("WIM inbox Cabinet module path extent");
    }
    std::wstring expected(system_path.data(), static_cast<std::size_t>(system_count));
    expected += L"\\Cabinet.dll";
    if (CompareStringOrdinal(module_path.data(), static_cast<int>(module_count), expected.data(),
                             static_cast<int>(expected.size()), TRUE) != CSTR_EQUAL) {
        throw SecurityError("WIM Cabinet module path is not inbox");
    }
}

// Input is one already admitted compressed classic WIM chunk, not an arbitrary
// Cabinet file/buffer-mode stream. A fresh RAW handle per independent chunk,
// bounded detached output, checked close and canaries precede any returned bytes.
// The caller owns the complete resource integrity and publication decision.
inline constexpr bool cabinet_xpress_geometry_allowed(std::size_t packed, std::size_t logical) noexcept {
    return logical != 0U && logical <= kClassicXpressWindow && packed >= kXpressCodebookBytes && packed < logical;
}

inline CabinetXpressChunkResult decode_cabinet_xpress_chunk(std::span<const std::uint8_t> packed, std::size_t logical) {
    if (!cabinet_xpress_geometry_allowed(packed.size(), logical)) {
        throw ArchiveError("WIM XPRESS-HUFF compressed chunk geometry");
    }
    require_inbox_cabinet_path();
    constexpr std::size_t guard = 16U;
    constexpr std::uint8_t canary = 0xa5U;
    CabinetBytes storage(logical + 2U * guard, canary);
    auto output = std::span(storage).subspan(guard, logical);
    DECOMPRESSOR_HANDLE handle = nullptr;
    if (CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF | COMPRESS_RAW, nullptr, &handle) == FALSE ||
        handle == nullptr) {
        throw ArchiveError("WIM inbox XPRESS-HUFF create refused");
    }
    SIZE_T count = 0U;
    const bool success = Decompress(handle, packed.data(), packed.size(), output.data(), logical, &count) != FALSE;
    const auto native_status = success ? ERROR_SUCCESS : GetLastError();
    // Exactly one close of the successfully returned handle, before allocations,
    // error handling or exposing output. Never reuse an unknown-close handle.
    if (CloseDecompressor(handle) == FALSE) {
        throw ArchiveError("WIM inbox XPRESS-HUFF close unconfirmed");
    }
    if (!std::ranges::all_of(std::span(storage).first(guard), [](std::uint8_t b) { return b == canary; }) ||
        !std::ranges::all_of(std::span(storage).last(guard), [](std::uint8_t b) { return b == canary; })) {
        throw SecurityError("WIM inbox XPRESS-HUFF output canary changed");
    }
    CabinetXpressChunkResult result{
        .native_success = success,
        .native_status = static_cast<std::uint32_t>(native_status),
        .reported_bytes = count,
        .exact_count_bytes = {},
    };
    if (success && count == logical) {
        result.exact_count_bytes.assign(output.begin(), output.end());
    }
    return result;
}

}  // namespace flitzzip::wim_detail
#endif

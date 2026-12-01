#pragma once

#include "app/drop_payload.hpp"
#include "app/ordinal_path_less.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"

#include <shellapi.h>

#include <filesystem>
#include <memory>
#include <set>
#include <span>
#include <vector>

namespace flitzzip::app {

// Copy the operands from a complete Windows process command line. Shell32 returns one LocalFree-owned block.
// The executable is argv[0], and every subsequent argument is a literal filesystem path.
inline std::vector<std::filesystem::path> startup_path_arguments(const wchar_t* command_line) {
    if (command_line == nullptr || *command_line == L'\0') {
        return {};
    }
    int count = 0;
    const std::unique_ptr<LPWSTR, decltype(&LocalFree)> arguments(CommandLineToArgvW(command_line, &count), &LocalFree);
    if (!arguments || count < 1) {
        throw ArchiveError("Windows could not read the files selected at startup");
    }
    if (static_cast<std::size_t>(count - 1) > kMaxQueueItems) {
        throw ArchiveError("Select at most 4,096 items at startup");
    }
    std::vector<std::filesystem::path> paths;
    paths.reserve(static_cast<std::size_t>(count - 1));
    for (int index = 1; index < count; ++index) {
        paths.emplace_back(arguments.get()[index]);
    }
    return paths;
}

// Keep equivalent separators and a directory's optional trailing separator out of Queue comparisons.
inline std::filesystem::path normalize_startup_queue_path(std::filesystem::path path) {
    path = path.lexically_normal();
    if (!path.has_filename() && path.has_relative_path()) {
        path = path.parent_path();
    }
    return path.make_preferred();
}

// Resolve relative operands using the process working directory. Retain UTF-16 paths, including a drive root.
inline std::filesystem::path startup_queue_path(const std::filesystem::path& path) {
    if (path.empty() || (!path.is_absolute() && (path.has_root_directory() || path.has_root_name()))) {
        throw ArchiveError("Select an existing local file or folder at startup");
    }
    std::error_code error;
    auto full = normalize_startup_queue_path(std::filesystem::absolute(path, error));
    if (error || !is_supported_local_drop_path(full)) {
        throw ArchiveError("Select an existing local file or folder at startup");
    }
    return full;
}

// Compare file identity only for different spellings that Windows would normally fold together. Case-sensitive
// directories can contain two distinct inputs with the same folded name. Differently named hard links stay distinct.
inline bool remember_startup_queue_path(std::multiset<std::wstring, OrdinalPathLess>& seen,
                                        const std::filesystem::path& path) {
    const auto [first, last] = seen.equal_range(path.native());
    for (auto spelling = first; spelling != last; ++spelling) {
        if (*spelling == path.native()) {
            return false;
        }
        std::error_code error;
        if (std::filesystem::equivalent(windows_api_path(*spelling), windows_api_path(path), error) && !error) {
            return false;
        }
    }
    seen.emplace_hint(last, path.native());
    return true;
}

// Admit the entire selection before appending. Preserve the first spelling and order of each new path and every
// existing row. File and folder checks read attributes only and never open archive contents.
inline std::vector<std::filesystem::path> select_startup_queue_paths(std::span<const std::filesystem::path> arguments,
                                                                     std::span<const std::filesystem::path> existing) {
    std::multiset<std::wstring, OrdinalPathLess> seen;
    for (const auto& queued : existing) {
        std::error_code error;
        auto full = std::filesystem::absolute(queued, error);
        if (!error && !queued.empty()) {
            seen.insert(normalize_startup_queue_path(std::move(full)).native());
        }
    }
    std::vector<std::filesystem::path> additions;
    for (const auto& argument : arguments) {
        auto path = startup_queue_path(argument);
        const auto kind = inspect_path_object(path);
        if (kind != PathObject::File && kind != PathObject::Directory) {
            throw ArchiveError("Startup item is unavailable or is not a regular file or folder: " +
                               path_diagnostic_utf8(path));
        }
        if (remember_startup_queue_path(seen, path)) {
            if (existing.size() + additions.size() >= kMaxQueueItems) {
                throw ArchiveError("Queue limit reached (4,096 items)");
            }
            additions.emplace_back(std::move(path));
        }
    }
    return additions;
}

}  // namespace flitzzip::app

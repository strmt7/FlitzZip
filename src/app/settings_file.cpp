#include "app/main_window_support.hpp"
#include "app/settings_json.hpp"
#include "app/settings_migration.hpp"
#include "app/settings_storage.hpp"

#include <array>
#include <fstream>

namespace flitzzip::app {
namespace {

// Preserve the current document's exact spelling on an unchanged Apply. Validate its schema and typed values first.
std::string merge_settings_revision(const std::string& original, const AppSettings& draft,
                                    const AppSettings* baseline) {
    const SettingsJson document(original);
    (void)parse_settings_json(document);
    if (!baseline || !document.string_equals(L"schema", current_settings_schema())) {
        return document.overlay(SettingsJson(settings_to_json(draft)));
    }
    if (settings_equal(draft, *baseline)) {
        return original;
    }
    constexpr std::array<std::wstring_view, 4> compression_group{L"compressionFormat", L"compressionLevel",
                                                                 L"neutronStarMode", L"gpuRequired"};
    const SettingsJson applied(settings_to_json(*baseline));
    return document.overlay(SettingsJson(settings_to_json(draft)), &applied, compression_group);
}

}  // namespace

// Purpose: Read the exact per-user settings revision when it exists.
// Inputs: `path` is the settings file location.
// Outputs: Returns bounded bytes or nullopt only when absent; read errors throw.
std::optional<std::string> read_settings_document(const std::filesystem::path& path) {
    const auto native_path = std::filesystem::path(windows_api_path(path));
    std::error_code ec;
    const bool exists = std::filesystem::exists(native_path, ec);
    if (ec) {
        throw ArchiveError("could not inspect settings file");
    }
    if (!exists) {
        const auto parent = native_path.parent_path();
        if (!parent.empty()) {
            const auto parent_status = std::filesystem::status(parent, ec);
            if (ec && ec != std::errc::no_such_file_or_directory) {
                throw ArchiveError("could not inspect settings file");
            }
            if (!ec && std::filesystem::exists(parent_status) && !std::filesystem::is_directory(parent_status)) {
                throw ArchiveError("could not inspect settings file");
            }
        }
        return std::nullopt;
    }
    std::ifstream input(native_path, std::ios::binary);
    if (!input) {
        throw ArchiveError("could not open settings file for reading");
    }
    return read_settings_json_text(input);
}

// Purpose: Decode a complete supported profile; absent files alone select defaults.
// Inputs: Trusted settings path. Outputs: Typed settings or an I/O/schema error with no file changes.
AppSettings read_settings_file(const std::filesystem::path& path) {
    const auto document = read_settings_document(path);
    return document ? parse_settings_json(*document) : AppSettings{};
}

// Publish the revision and its recovery copy under the same writer lock. Check the caller's expected bytes for every
// Apply, including an unchanged draft. A first migration still publishes the new file.
std::string write_settings_file(const std::filesystem::path& path, const AppSettings& settings,
                                const std::optional<std::string>& expected_document, const AppSettings* baseline) {
    const SettingsWriterLock lock(path);
    auto original = read_settings_document(path);
    if (original != expected_document) {
        throw ArchiveError("settings changed in another window; reopen FlitzZip before applying changes");
    }
    const bool replacing = original.has_value();
    if (!replacing) {
        original = read_settings_document(settings_read_path(path));
    }
    auto json = original ? merge_settings_revision(*original, settings, baseline) : settings_to_json(settings);
    if (replacing) {
        if (*original == json) {
            return json;
        }
        publish_settings_json(path.wstring() + L".bak", *original);
    }
    publish_settings_json(path, json);
    return json;
}

}  // namespace flitzzip::app

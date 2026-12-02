#pragma once

#include "app/navigation_rail.hpp"
#include "core/progress.hpp"
#include "core/resource_limits.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <windows.h>

namespace flitzzip::app {

constexpr int kDefaultCompressionBlockSizeIndex = 5;
constexpr int kCompressionLevelOptionCount = kMaxCompressionLevel - kMinCompressionLevel + 1;
constexpr int kDefaultCompressionLevelIndex = kDefaultCompressionLevel - kMinCompressionLevel;
constexpr int kNeutronCompressionLevelIndex = kCompressionLevelOptionCount;

enum class SecurityCheckState {
    NotRun,
    Running,
    Passed,
    Failed,
    Incomplete,
};

enum class ToggleId {
    None,
    VerifyAfterWrite,
    IntegrityHash,
    DefenderScan,
    GpuRequired,
    ValidateBeforePublish,
    OpenDestinationAfterExtract,
    OpenDestinationAfterOperation,
    ShowOperationSummary,
};

enum class DropdownId {
    None,
    CompressFormat,
    CompressLevel,
    CompressMethod,
    CompressBlockSize,
    ExtractOverwrite,
    ExtractNameEncoding,
    HistoryOperation,
    HistoryStatus,
    GpuUpdateSpeed,
    SystemIoDrive,
    SettingsLogLevel,
    SettingsLogRetention,
};

enum class LogSeverity {
    Information,
    Warning,
    Debug,
};

enum class FocusTargetKind {
    Navigation,
    QueueAddFiles,
    QueueAddFolder,
    QueueRemoveSelected,
    QueueClear,
    QueueHeaderCheckbox,
    QueueRow,
    CompressStart,
    CompressStop,
    CompressDestination,
    CompressFormat,
    CompressLevel,
    CompressMethod,
    CompressBlockSize,
    CompressVerifyAfterWrite,
    CompressIntegrityHash,
    CompressDefenderScan,
    ExtractStart,
    ExtractPreviewOpen,
    ExtractPreviewRows,
    ExtractPreviewClose,
    ExtractStop,
    ExtractDestination,
    ExtractOverwrite,
    ExtractNameEncoding,
    ExtractValidateBeforePublish,
    ExtractOpenDestination,
    ExtractIntegrityHash,
    ExtractDefenderScan,
    SecurityVerify,
    SecurityStop,
    HistoryOperation,
    HistoryStatus,
    HistoryClear,
    HistoryRow,
    SystemUpdateSpeed,
    SystemIoDrive,
    SettingsOpenDestination,
    SettingsShowSummary,
    SettingsIntegrityHash,
    SettingsDefenderScan,
    SettingsGpuRequired,
    SettingsVerifyAfterWrite,
    SettingsLogLevel,
    SettingsLogRetention,
    SettingsOpenLogFile,
    SettingsRestoreDefaults,
    SettingsApply,
    AboutLicenses,
};

struct FocusTarget {
    FocusTargetKind kind = FocusTargetKind::Navigation;
    RECT rect{};
    int index = 0;
};

struct PerformanceMonitorSample {
    bool live = false;
    bool gpu_utilization_available = false;
    std::optional<double> cpu_percent;
    std::optional<double> process_cpu_percent;
    double gpu_utilization_percent = 0.0;
    double system_memory_percent = 0.0;
    std::wstring io_drive;
    std::optional<double> io_busy_percent;
    std::optional<double> io_read_bytes_per_second;
    std::optional<double> io_write_bytes_per_second;
    std::uint64_t private_bytes = 0;
    std::uint64_t system_memory_total_bytes = 0;
    std::uint64_t system_memory_used_bytes = 0;
    std::uint64_t vram_total_bytes = 0;
    std::uint64_t vram_free_bytes = 0;
    std::uint64_t process_dedicated_vram_bytes = 0;
};

struct HistoryEntry {
    std::string operation;
    std::string archive_name;
    std::string archive_path;
    std::string detail;
    bool success = true;
    std::chrono::system_clock::time_point timestamp = std::chrono::system_clock::now();
};

struct LogEntry {
    LogSeverity severity = LogSeverity::Information;
    std::string message;
    std::chrono::system_clock::time_point timestamp = std::chrono::system_clock::now();
};

struct AppSettings {
    int compression_format_index = 0;
    int compression_level_index = kDefaultCompressionLevelIndex;
    int compression_block_size_index = kDefaultCompressionBlockSizeIndex;
    int log_level_index = 0;
    int log_retention_index = 0;
    int performance_update_seconds = 3;
    bool open_destination_after_operation = false;
    bool show_operation_summary = true;
    bool validate_before_publish = true;
    bool open_destination_after_extract = false;
    bool gpu_required = true;
    bool overwrite = false;
    bool integrity_hash_opt_in = false;
    bool defender_scan_opt_in = false;
    bool verify_after_write_opt_in = false;
    bool operator==(const AppSettings&) const = default;
};

inline constexpr std::array kOverwritePolicyOptions{L"Ask before overwriting", L"Overwrite without asking"};

struct ExtractOverwritePrompt {
    static constexpr wchar_t title[] = L"Confirm overwrite";
    static constexpr wchar_t allow[] = L"Allow overwrite";
    static constexpr wchar_t cancel[] = L"Cancel";
    std::wstring message;
    std::wstring target;
    bool names_file = false;

    const wchar_t* target_label() const noexcept {
        return names_file ? L"First matching file" : L"Destination";
    }
};

struct ExtractPreview;

struct UiState {
    std::shared_ptr<const ExtractPreview> extract_preview;
    int preview_row = 0;
    int preview_first_row = 0;
    Page page = Page::Queue;
    std::vector<std::filesystem::path> queued_paths;
    std::vector<bool> queued_enabled;
    std::vector<HistoryEntry> history;
    std::vector<LogEntry> logs;
    std::string status = "Ready";
    std::string gpu_status;
    bool gpu_available = false;
    std::string gpu_runtime_name;
    std::string gpu_device_name;
    std::string gpu_arch;
    ProgressSnapshot progress;
    OperationKind active_operation = OperationKind::Idle;
    std::chrono::steady_clock::time_point progress_visible_until{};
    double smoothed_time_remaining_seconds = -1.0;
    PerformanceMonitorSample performance;
    std::filesystem::path destination_directory;
    int selected_queue_index = -1;
    int compression_format_index = 0;
    int compression_level_index = kDefaultCompressionLevelIndex;
    int compression_block_size_index = kDefaultCompressionBlockSizeIndex;
    int log_level_index = 0;
    int log_retention_index = 0;
    int selected_history_index = -1;
    bool history_details_reset_pending = false;
    int history_operation_filter_index = 0;
    int history_status_filter_index = 0;
    int io_drive_index = 0;
    int performance_update_seconds = 3;
    bool open_destination_after_operation = false;
    bool show_operation_summary = true;
    bool validate_before_publish = true;
    bool open_destination_after_extract = false;
    bool prefer_flzip = true;
    bool gpu_required = true;
    bool overwrite = false;
    // A negative value keeps each archive format's legacy default until the user chooses an encoding.
    int extract_name_encoding_index = -1;
    bool integrity_hash_opt_in = false;
    bool defender_scan_opt_in = false;
    bool verify_after_write_opt_in = false;
    SecurityCheckState security_archive_paths = SecurityCheckState::NotRun;
    SecurityCheckState security_payload_integrity = SecurityCheckState::NotRun;
    SecurityCheckState security_sha256 = SecurityCheckState::NotRun;
    SecurityCheckState security_defender = SecurityCheckState::NotRun;
    bool license_notices_dialog_visible = false;
    bool operation_cancel_requested = false;
    std::shared_ptr<const ExtractOverwritePrompt> extract_overwrite_prompt;
    DropdownId active_dropdown = DropdownId::None;
};

}  // namespace flitzzip::app

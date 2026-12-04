#include "wim/wim_adapter.hpp"

#include "core/archive_inspection.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "core/trusted_runtime.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <cwctype>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
#include "wimlib.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#endif

namespace flitzzip {
namespace {

constexpr std::size_t kWimCopyBufferBytes = 256U * 1024U;
constexpr std::uint64_t kMaxWimTotalFileBytes = kMaxPipelineMemoryBytes;
constexpr std::size_t kMaxWimTextUtf16Units = kMaxArchivePathBytes;

#if defined(_WIN32)
constexpr std::uint32_t kExpectedWimlibVersionNumber = 1062917U;
constexpr const wchar_t* kWimlibDllName = L"libwim-15.dll";

enum class WimOpenMode { Inventory, CheckIntegrity };

struct WimEntry {
    std::uint32_t image = 0;
    std::string source_path;
    std::string output_path;
    bool directory = false;
    std::uint64_t size = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct WimMetadata {
    std::vector<WimEntry> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
    std::uint32_t image_count = 0;
};

// Purpose: Format a Windows error code for diagnostics without exposing unrelated host state.
// Inputs: `code` is a value returned by `GetLastError`.
// Outputs: Returns a compact ASCII diagnostic string.
std::string windows_error_text(DWORD code) {
    std::ostringstream out;
    out << "Windows error " << code;
    return out.str();
}

// Purpose: Find a required terminator in bounded wimlib UTF-16 text.
// Inputs: `value` points to wimlib-owned text and `max_units` is the maximum permitted non-NUL length.
// Outputs: Returns the length before NUL or throws without reading beyond `max_units + 1` code units.
std::size_t bounded_wide_length(const wchar_t* value, std::size_t max_units) {
    if (value == nullptr) {
        return 0U;
    }
    for (std::size_t length = 0; length <= max_units; ++length) {
        if (value[length] == L'\0') {
            return length;
        }
    }
    throw ArchiveError("wimlib text exceeds FlitzZip metadata limits or is not terminated");
}

// Purpose: Convert bounded UTF-16 text returned by wimlib into UTF-8 for path handling and diagnostics.
// Inputs: `value` is wimlib-owned text that must terminate within the shared metadata limit.
// Outputs: Returns a UTF-8 string or throws if Windows reports invalid UTF-16 input.
std::string wide_to_utf8(const wchar_t* value) {
    if (value == nullptr) {
        return {};
    }
    const auto length = bounded_wide_length(value, kMaxWimTextUtf16Units);
    if (length == 0U) {
        return {};
    }
    const int required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, static_cast<int>(length), nullptr, 0,
                                             nullptr, nullptr);
    if (required <= 0) {
        throw ArchiveError("wimlib returned invalid UTF-16 text: " + windows_error_text(GetLastError()));
    }
    if (static_cast<std::size_t>(required) > kMaxArchivePathBytes) {
        throw ArchiveError("wimlib UTF-8 text exceeds FlitzZip metadata limits");
    }
    std::string result(static_cast<std::size_t>(required), '\0');
    const int written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, static_cast<int>(length),
                                            result.data(), required, nullptr, nullptr);
    if (written != required) {
        throw ArchiveError("failed to convert wimlib UTF-16 text: " + windows_error_text(GetLastError()));
    }
    return result;
}

// A WIMStruct borrows this observer only during synchronous open/scan/extract
// calls. It outlives every handle carrying its progress context. No exception
// may cross wimlib's C ABI; retain the first one and rethrow after native return.
class WimProgressObserver final {
  public:
    WimProgressObserver(const ProgressCallback& observer, OperationKind operation) noexcept
        : observer_(observer), operation_(operation) {}
    WimProgressObserver(const WimProgressObserver&) = delete;
    WimProgressObserver& operator=(const WimProgressObserver&) = delete;

    void set_phase(const char* note) noexcept {
        note_ = note;
    }
    [[nodiscard]] bool failed() const noexcept {
        return static_cast<bool>(failure_);
    }
    void rethrow_failure() const {
        if (failure_) {
            std::rethrow_exception(failure_);
        }
    }
    [[nodiscard]] wimlib_progress_func_t native_function() const noexcept {
        return observer_ ? notify : nullptr;
    }

  private:
    static wimlib_progress_status notify(wimlib_progress_msg message, wimlib_progress_info*, void* context) noexcept {
        auto& self = *static_cast<WimProgressObserver*>(context);
        if (self.failure_) {
            return WIMLIB_PROGRESS_STATUS_ABORT;
        }
        try {
            const auto* note = message == WIMLIB_PROGRESS_MSG_VERIFY_STREAMS ? "Verifying WIM resources" : self.note_;
            self.observer_({.operation = self.operation_, .note = note});
            return WIMLIB_PROGRESS_STATUS_CONTINUE;
        } catch (...) {
            self.failure_ = std::current_exception();
            return WIMLIB_PROGRESS_STATUS_ABORT;
        }
    }

    const ProgressCallback& observer_;
    const OperationKind operation_;
    const char* note_ = "Validating";
    std::exception_ptr failure_;
};

class WimRuntime final {
  public:
    using OpenWimFn = decltype(&wimlib_open_wim_with_progress);
    using GetWimInfoFn = int (*)(WIMStruct*, wimlib_wim_info*);
    using IterateDirTreeFn = int (*)(WIMStruct*, int, const wimlib_tchar*, int, wimlib_iterate_dir_tree_callback_t,
                                     void*);
    using ExtractImageFn = int (*)(WIMStruct*, int, const wimlib_tchar*, int);
    using VerifyWimFn = decltype(&wimlib_verify_wim);
    using FreeWimFn = void (*)(WIMStruct*);
    using ErrorStringFn = const wimlib_tchar* (*)(wimlib_error_code);
    using VersionNumberFn = std::uint32_t (*)();
    using GlobalInitFn = int (*)(int);
    using GlobalCleanupFn = void (*)();

    // Purpose: Load and validate the app-local wimlib runtime once for the process.
    // Inputs: None.
    // Outputs: Owns the checked DLL handle and required ABI symbols or throws on loader/version/init failure.
    WimRuntime() : module_(load_trusted_app_local_runtime(kWimlibDllName, FLITZZIP_WIMLIB_RUNTIME_DLL_SHA256)) {
        open_wim_ = load_required_symbol<OpenWimFn>("wimlib_open_wim_with_progress");
        get_wim_info_ = load_required_symbol<GetWimInfoFn>("wimlib_get_wim_info");
        iterate_dir_tree_ = load_required_symbol<IterateDirTreeFn>("wimlib_iterate_dir_tree");
        extract_image_ = load_required_symbol<ExtractImageFn>("wimlib_extract_image");
        verify_wim_ = load_required_symbol<VerifyWimFn>("wimlib_verify_wim");
        free_wim_ = load_required_symbol<FreeWimFn>("wimlib_free");
        get_error_string_ = load_required_symbol<ErrorStringFn>("wimlib_get_error_string");
        version_number_ = load_required_symbol<VersionNumberFn>("wimlib_get_version");
        global_init_ = load_required_symbol<GlobalInitFn>("wimlib_global_init");
        global_cleanup_ = load_required_symbol<GlobalCleanupFn>("wimlib_global_cleanup");

        const auto version = version_number_();
        if (version != kExpectedWimlibVersionNumber) {
            std::ostringstream out;
            out << "bundled wimlib runtime version mismatch: expected " << kExpectedWimlibVersionNumber << ", loaded "
                << version;
            throw ArchiveError(out.str());
        }
        const int init_status = global_init_(0);
        if (init_status != 0) {
            throw ArchiveError("wimlib initialization failed: " + error_message(init_status));
        }
    }

    WimRuntime(const WimRuntime&) = delete;
    WimRuntime& operator=(const WimRuntime&) = delete;

    // Purpose: Release global wimlib resources and the runtime DLL at process shutdown.
    // Inputs: None.
    // Outputs: Frees resources owned by this runtime object; never throws.
    ~WimRuntime() {
        if (global_cleanup_ != nullptr) {
            global_cleanup_();
        }
    }

    // Purpose: Open a standalone WIM with an optional integrity-table check.
    // Inputs: `archive_path` identifies the pinned source, `mode` selects integrity-table readback,
    // and `progress` must outlive the returned handle.
    // Outputs: Returns a raw WIM handle owned by the caller or throws with a wimlib diagnostic.
    [[nodiscard]] WIMStruct* open_wim(const std::filesystem::path& archive_path, WimOpenMode mode,
                                      WimProgressObserver& progress) const {
        WIMStruct* wim = nullptr;
        const int flags = WIMLIB_OPEN_FLAG_ERROR_IF_SPLIT |
                          (mode == WimOpenMode::CheckIntegrity ? WIMLIB_OPEN_FLAG_CHECK_INTEGRITY : 0);
        progress.set_phase("Validating");
        const int status =
            open_wim_(archive_path.wstring().c_str(), flags, &wim, progress.native_function(), &progress);
        if (progress.failed()) {
            if (status == 0 && wim != nullptr) {
                free_wim_(wim);
            }
            progress.rethrow_failure();
        }
        if (status != 0 || wim == nullptr) {
            throw ArchiveError("failed to open standalone WIM archive: " + error_message(status));
        }
        return wim;
    }

    // Purpose: Return general metadata for an open WIM handle.
    // Inputs: `wim` is a non-null handle returned by `open_wim`.
    // Outputs: Returns wimlib's info structure or throws on API failure.
    [[nodiscard]] wimlib_wim_info info(WIMStruct* wim) const {
        wimlib_wim_info result{};
        const int status = get_wim_info_(wim, &result);
        if (status != 0) {
            throw ArchiveError("failed to read WIM metadata: " + error_message(status));
        }
        return result;
    }

    // Purpose: Iterate one image tree through wimlib.
    // Inputs: `wim`, `image`, `callback`, and `context` are passed directly to wimlib's recursive tree iterator.
    // Outputs: Returns wimlib status; callback-owned failures are carried in the callback context.
    [[nodiscard]] int iterate_image(WIMStruct* wim, std::uint32_t image, wimlib_iterate_dir_tree_callback_t callback,
                                    void* context) const {
        constexpr int kIterateFlags = WIMLIB_ITERATE_DIR_TREE_FLAG_RECURSIVE | WIMLIB_ITERATE_DIR_TREE_FLAG_CHILDREN |
                                      WIMLIB_ITERATE_DIR_TREE_FLAG_RESOURCES_NEEDED;
        return iterate_dir_tree_(wim, static_cast<int>(image), nullptr, kIterateFlags, callback, context);
    }

    // Purpose: Extract one validated WIM image into a private staging directory.
    // Inputs: `wim` is an open handle, `image` is one-based, and `target` is the staging root for that image.
    // Outputs: Writes staged files or throws with a wimlib diagnostic.
    void extract_image(WIMStruct* wim, std::uint32_t image, const std::filesystem::path& target,
                       WimProgressObserver& progress) const {
        constexpr int kExtractFlags =
            WIMLIB_EXTRACT_FLAG_NO_ACLS | WIMLIB_EXTRACT_FLAG_NORPFIX | WIMLIB_EXTRACT_FLAG_NO_ATTRIBUTES;
        progress.set_phase("Decoding WIM image");
        const int status = extract_image_(wim, static_cast<int>(image), target.wstring().c_str(), kExtractFlags);
        progress.rethrow_failure();
        if (status != 0) {
            throw ArchiveError("failed to stage WIM image: " + error_message(status));
        }
    }

    // Purpose: Decode and verify the WIM's resources without staging them.
    // Inputs: `wim` is an open standalone handle and `progress` is its registered observer.
    // Outputs: Checks resource hashes or propagates a callback or wimlib failure.
    void verify_resources(WIMStruct* wim, WimProgressObserver& progress) const {
        const int status = verify_wim_(wim, 0);
        progress.rethrow_failure();
        if (status != 0) {
            throw ArchiveError("failed to verify WIM resources: " + error_message(status));
        }
    }

    // Purpose: Release an open WIM handle returned by this runtime.
    // Inputs: `wim` is null or a wimlib handle.
    // Outputs: Frees the handle; never throws.
    void free_wim(WIMStruct* wim) const noexcept {
        if (wim != nullptr && free_wim_ != nullptr) {
            free_wim_(wim);
        }
    }

    // Purpose: Resolve one wimlib status code into an ASCII diagnostic.
    // Inputs: `status` is a wimlib error code.
    // Outputs: Returns a stable error string suitable for exceptions.
    [[nodiscard]] std::string error_message(int status) const {
        const auto* message = get_error_string_(static_cast<wimlib_error_code>(status));
        auto text = wide_to_utf8(message);
        return text.empty() ? "unknown wimlib error" : text;
    }

  private:
    // Purpose: Resolve one required wimlib export from the loaded runtime.
    // Inputs: `name` is the exact exported C ABI symbol.
    // Outputs: Returns the typed function pointer or throws when the runtime is incompatible.
    template <typename Function> [[nodiscard]] Function load_required_symbol(const char* name) const {
        const auto proc = GetProcAddress(static_cast<HMODULE>(module_.native_handle()), name);
        if (proc == nullptr) {
            throw ArchiveError(std::string("bundled wimlib runtime is missing export: ") + name);
        }
        return reinterpret_cast<Function>(proc);
    }

    TrustedRuntimeModule module_;
    OpenWimFn open_wim_ = nullptr;
    GetWimInfoFn get_wim_info_ = nullptr;
    IterateDirTreeFn iterate_dir_tree_ = nullptr;
    ExtractImageFn extract_image_ = nullptr;
    VerifyWimFn verify_wim_ = nullptr;
    FreeWimFn free_wim_ = nullptr;
    ErrorStringFn get_error_string_ = nullptr;
    VersionNumberFn version_number_ = nullptr;
    GlobalInitFn global_init_ = nullptr;
    GlobalCleanupFn global_cleanup_ = nullptr;
};

class WimHandle final {
  public:
    // Purpose: Bind a runtime-owned WIM handle to RAII lifetime management.
    // Inputs: `runtime` must outlive this handle, and `handle` must be null or allocated by wimlib.
    // Outputs: Stores the handle for automatic release.
    WimHandle(const WimRuntime& runtime, WIMStruct* handle) : runtime_(runtime), handle_(handle) {}

    WimHandle(const WimHandle&) = delete;
    WimHandle& operator=(const WimHandle&) = delete;

    // Purpose: Release the WIM handle.
    // Inputs: None.
    // Outputs: Calls wimlib_free for the owned handle; never throws.
    ~WimHandle() {
        runtime_.free_wim(handle_);
    }

    // Purpose: Return the underlying WIM handle.
    // Inputs: None.
    // Outputs: Returns a non-null wimlib handle while this object is alive.
    [[nodiscard]] WIMStruct* get() const {
        return handle_;
    }

  private:
    const WimRuntime& runtime_;
    WIMStruct* handle_ = nullptr;
};

// Purpose: Return the process-wide checked wimlib runtime.
// Inputs: None.
// Outputs: Returns a runtime object or throws if the app-local DLL cannot be loaded.
[[nodiscard]] const WimRuntime& wim_runtime() {
    static const WimRuntime runtime;
    return runtime;
}

// Purpose: Detect split-WIM path extensions that need multipart handling before extraction is safe.
// Inputs: `archive_path` is the user-selected archive path.
// Outputs: Returns true when the filename extension is `.swm` case-insensitively.
bool has_split_wim_extension(const std::filesystem::path& archive_path) {
    auto extension = archive_path.extension().wstring();
    std::ranges::transform(extension, extension.begin(),
                           [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return extension == L".swm";
}

// Purpose: Add one file size to a bounded WIM extraction total.
// Inputs: `total` is the running total and `size` is the next uncompressed stream size.
// Outputs: Returns the updated total or throws before overflow/resource exhaustion.
std::uint64_t checked_add_wim_bytes(std::uint64_t total, std::uint64_t size) {
    if (size > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError("WIM uncompressed payload byte count overflows");
    }
    total += size;
    if (total > kMaxWimTotalFileBytes) {
        throw ArchiveError("WIM uncompressed payload exceeds FlitzZip resource limit");
    }
    return total;
}

// Purpose: Normalize one wimlib image path into FlitzZip's archive-path key form.
// Inputs: `entry` is untrusted metadata returned by wimlib.
// Outputs: Returns a slash-separated relative key or throws on malformed/unsafe path metadata.
std::string normalized_wim_source_path(const wimlib_dir_entry& entry) {
    if (entry.full_path == nullptr) {
        throw SecurityError("WIM entry is missing a full path");
    }
    auto raw = wide_to_utf8(entry.full_path);
    if (raw.size() >= 2U && (raw[0] == '/' || raw[0] == '\\') && (raw[1] == '/' || raw[1] == '\\')) {
        throw SecurityError("WIM entry uses a UNC-like path");
    }
    if (!raw.empty() && (raw.front() == '/' || raw.front() == '\\')) {
        raw.erase(raw.begin());
    }
    std::ranges::replace(raw, '\\', '/');
    return normalize_archive_path_key(raw);
}

// Purpose: Prefix a WIM member path when the archive contains multiple images.
// Inputs: `image` is one-based, `source_path` is already normalized, and `multi_image` indicates whether image folders
// are needed. Outputs: Returns the final archive path used below the destination.
std::string wim_output_path(std::uint32_t image, const std::string& source_path, bool multi_image) {
    if (!multi_image) {
        return source_path;
    }
    const auto prefix = "image-" + std::to_string(image) + "/";
    if (source_path.size() > kMaxArchivePathBytes - prefix.size()) {
        throw ArchiveError("WIM output path exceeds FlitzZip path length limit");
    }
    return prefix + source_path;
}

// Purpose: Reject WIM entry features that FlitzZip does not publish safely.
// Inputs: `entry` is the untrusted wimlib directory entry being scanned.
// Outputs: Returns normally for directories and regular unnamed data streams; throws on links, reparse points, devices,
// named streams, or other unsupported attributes.
void validate_wim_entry_kind(const wimlib_dir_entry& entry) {
    constexpr std::uint32_t kUnsupportedAttributes =
        WIMLIB_FILE_ATTRIBUTE_DEVICE | WIMLIB_FILE_ATTRIBUTE_REPARSE_POINT | WIMLIB_FILE_ATTRIBUTE_OFFLINE |
        WIMLIB_FILE_ATTRIBUTE_ENCRYPTED | WIMLIB_FILE_ATTRIBUTE_VIRTUAL;
    if ((entry.attributes & kUnsupportedAttributes) != 0U) {
        throw SecurityError("WIM entry uses unsupported Windows file attributes");
    }
    if (entry.num_links > 1U) {
        throw SecurityError("WIM hard links are not supported");
    }
    if (entry.num_named_streams != 0U) {
        throw SecurityError("WIM alternate data streams are not supported");
    }
    const bool directory = (entry.attributes & WIMLIB_FILE_ATTRIBUTE_DIRECTORY) != 0U;
    if (!directory && entry.streams[0].stream_name != nullptr) {
        throw SecurityError("WIM regular file has an unexpected named default stream");
    }
    if (!directory && entry.streams[0].resource.is_missing) {
        throw ArchiveError("WIM file payload resource is missing");
    }
}

struct WimScanContext {
    WimMetadata* metadata = nullptr;
    std::vector<ArchivePathValidationEntry>* validation_entries = nullptr;
    std::uint32_t image = 0;
    bool multi_image = false;
    std::exception_ptr failure;
    const ProgressCheckpoint* checkpoint = nullptr;
};

// Purpose: Record one validated WIM directory tree entry during wimlib iteration.
// Inputs: `context` receives metadata and `entry` is the untrusted wimlib entry.
// Outputs: Appends safe metadata or throws on resource-limit or security violations.
void record_wim_entry(WimScanContext& context, const wimlib_dir_entry& entry) {
    if (entry.depth == 0U) {
        return;
    }
    if (context.metadata == nullptr || context.validation_entries == nullptr) {
        throw ArchiveError("WIM scanner context is not initialized");
    }
    if (context.metadata->entries.size() >= kMaxArchiveEntries) {
        throw ArchiveError("WIM entry count exceeds FlitzZip resource limit");
    }
    if (entry.depth > kMaxArchivePathComponents) {
        throw ArchiveError("WIM entry depth exceeds FlitzZip resource limit");
    }

    validate_wim_entry_kind(entry);
    const bool directory = (entry.attributes & WIMLIB_FILE_ATTRIBUTE_DIRECTORY) != 0U;
    const auto source_path = normalized_wim_source_path(entry);
    const auto output_path = wim_output_path(context.image, source_path, context.multi_image);
    context.metadata->path_metadata_bytes = checked_add_archive_path_metadata_bytes(
        context.metadata->path_metadata_bytes, static_cast<std::uint64_t>(source_path.size()) * 2U,
        "WIM retained source path metadata");
    context.metadata->path_metadata_bytes = checked_add_archive_path_metadata_bytes(
        context.metadata->path_metadata_bytes, static_cast<std::uint64_t>(output_path.size()) * 2U,
        "WIM retained output path metadata");
    const auto size = directory ? 0U : entry.streams[0].resource.uncompressed_size;
    if (!directory) {
        context.metadata->total_file_bytes = checked_add_wim_bytes(context.metadata->total_file_bytes, size);
    }
    context.metadata->entries.push_back(WimEntry{
        .image = context.image,
        .source_path = source_path,
        .output_path = output_path,
        .directory = directory,
        .size = size,
        .modified = archive_timestamp_from_posix(entry.last_write_time.tv_sec, entry.last_write_time.tv_nsec),
    });
    context.validation_entries->push_back(ArchivePathValidationEntry{
        .path = output_path,
        .directory = directory,
        .encoding = ArchivePathEncoding::Utf8,
    });
}

// Purpose: Bridge wimlib's C callback into exception-safe C++ metadata collection.
// Inputs: `entry` is provided by wimlib for the active image and `user_context` points to `WimScanContext`.
// Outputs: Returns 0 on success or 1 after storing an exception for the caller to rethrow.
int wim_scan_callback(const wimlib_dir_entry* entry, void* user_context) noexcept {
    auto* context = static_cast<WimScanContext*>(user_context);
    try {
        if (entry == nullptr || context == nullptr) {
            throw ArchiveError("WIM scanner received an invalid callback");
        }
        if (context->checkpoint != nullptr) {
            invoke_archive_checkpoint(*context->checkpoint);
        }
        record_wim_entry(*context, *entry);
        return 0;
    } catch (...) {
        if (context != nullptr) {
            context->failure = std::current_exception();
        }
        return 1;
    }
}

// Purpose: Scan all WIM images and validate their archive-wide restore paths.
// Inputs: `runtime` dispatches wimlib calls, `wim` owns the pinned archive handle, and `checkpoint` may cancel.
// Outputs: Returns validated metadata or throws on malformed, unsupported, or unsafe archive contents.
WimMetadata scan_wim_metadata(const WimRuntime& runtime, const WimHandle& wim, const ProgressCheckpoint& checkpoint) {
    const auto info = runtime.info(wim.get());
    if (info.image_count == 0U) {
        throw ArchiveError("WIM archive contains no images");
    }
    if (info.image_count > 64U) {
        throw ArchiveError("WIM image count exceeds FlitzZip resource limit");
    }

    WimMetadata metadata;
    metadata.image_count = info.image_count;
    std::vector<ArchivePathValidationEntry> validation_entries;
    const bool multi_image = info.image_count > 1U;
    for (std::uint32_t image = 1; image <= info.image_count; ++image) {
        invoke_archive_checkpoint(checkpoint);
        WimScanContext context{
            .metadata = &metadata,
            .validation_entries = &validation_entries,
            .image = image,
            .multi_image = multi_image,
            .checkpoint = &checkpoint,
        };
        const int status = runtime.iterate_image(wim.get(), image, wim_scan_callback, &context);
        if (context.failure) {
            std::rethrow_exception(context.failure);
        }
        if (status != 0) {
            throw ArchiveError("failed to scan WIM image metadata: " + runtime.error_message(status));
        }
    }
    if (metadata.entries.empty()) {
        throw ArchiveError("WIM archive contains no extractable entries");
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    return metadata;
}

// Purpose: Join a normalized UTF-8 archive key under a trusted staging root.
// Inputs: `root` is a FlitzZip-created staging directory and UTF-8 `normalized_path` has already passed
// `normalize_archive_path_key`. Outputs: Returns a native-separated path below `root`; this function does not validate
// untrusted input.
std::filesystem::path join_normalized_path(const std::filesystem::path& root, const std::string& normalized_path) {
    auto relative = std::filesystem::path(std::u8string(normalized_path.begin(), normalized_path.end()));
    // The member path is already normalized. Preserve the staging root's extended Windows prefix.
    return root / relative.make_preferred();
}

// Purpose: Reserve a private staging directory for a wimlib image apply operation.
// Inputs: `destination` is the caller-selected extraction root.
// Outputs: Returns a unique staging directory below `destination` or throws on reservation failure.
ReservedFilePublishTarget reserve_wim_stage(const std::filesystem::path& destination) {
    return reserve_file_publish_target(destination / ".flitzzip-wim-stage");
}

// Purpose: Copy one staged WIM payload through the standard verified publication path.
// Inputs: `source` is the private staged file, `target` is the final safe output path, and `entry` supplies
// the validated size and archived modification time. `overwrite` controls replacement. The caller lends
// `buffer` for successive payloads. `progress` and `progress_callback` report transfer and allow cancellation.
// Outputs: Publishes the file atomically or throws after cleaning the temporary publication target.
void publish_staged_wim_file(const std::filesystem::path& source, const std::filesystem::path& target,
                             const WimEntry& entry, bool overwrite, std::vector<char>& buffer, ProgressState& progress,
                             const ProgressCallback& progress_callback) {
    const auto expected_size = entry.size;
    const auto staged_source = pin_source_file(source);
    if (staged_source.size() != expected_size) {
        throw ArchiveError("staged WIM payload size does not match validated metadata: " +
                           path_diagnostic_utf8(source));
    }
    const auto temporary = reserve_file_publish_target(target);
    std::ifstream input(staged_source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("failed to open staged WIM payload: " + path_diagnostic_utf8(source));
    }
    std::ofstream output(temporary.file, std::ios::binary);
    if (!output) {
        throw ArchiveError("failed to create temporary WIM extraction target: " + path_diagnostic_utf8(target));
    }
    if (expected_size != 0U && buffer.empty()) {
        buffer.resize(kWimCopyBufferBytes);
    }
    std::uint64_t copied = 0;
    while (copied < expected_size) {
        publish_progress(progress, progress_callback);
        const auto remaining = expected_size - copied;
        const auto requested = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read(buffer.data(), static_cast<std::streamsize>(requested));
        const auto read = static_cast<std::size_t>(input.gcount());
        if (read == 0U) {
            throw ArchiveError("staged WIM payload ended early: " + path_diagnostic_utf8(source));
        }
        output.write(buffer.data(), static_cast<std::streamsize>(read));
        if (!output) {
            throw ArchiveError("failed to write temporary WIM extraction target: " + path_diagnostic_utf8(target));
        }
        copied += read;
        progress.add_bytes(read);
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize temporary WIM extraction target: " + path_diagnostic_utf8(target));
    }
    publish_progress(progress, progress_callback);
    commit_verified_file(temporary, target, overwrite, entry.modified);
}

// Purpose: Stage every WIM image through wimlib after metadata validation.
// Inputs: `runtime`, `wim`, and `metadata` identify the open archive and image count. `stage` is the private root,
// `checkpoint` may cancel between images, and `progress` is the observer registered with the handle.
// Outputs: Writes staged files below image-specific stage directories or throws on wimlib failure.
void stage_wim_images(const WimRuntime& runtime, const WimHandle& wim, const WimMetadata& metadata,
                      const std::filesystem::path& stage, const ProgressCheckpoint& checkpoint,
                      WimProgressObserver& progress) {
    for (std::uint32_t image = 1; image <= metadata.image_count; ++image) {
        invoke_archive_checkpoint(checkpoint);
        const auto image_stage = stage / ("image-" + std::to_string(image));
        create_verified_directories(image_stage);
        runtime.extract_image(wim.get(), image, image_stage, progress);
    }
}

// Purpose: Publish validated staged WIM files into the requested destination.
// Inputs: `metadata` contains prevalidated UTF-8 entries, `destination` is the extraction root, `stage` is the private
// staging root, and `overwrite`/`progress_callback` control publication. Outputs: Creates directories and verified
// files below `destination` or throws without intentionally deleting caller-owned output.
void publish_wim_entries(const WimMetadata& metadata, const std::filesystem::path& destination,
                         const std::filesystem::path& stage, bool overwrite,
                         const ProgressCallback& progress_callback) {
    ProgressState progress;
    progress.start(OperationKind::Extract, metadata.total_file_bytes, metadata.entries.size());
    std::vector<char> buffer;
    for (const auto& entry : metadata.entries) {
        progress.set_current(entry.output_path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination, entry.output_path, ArchivePathEncoding::Utf8);
        if (entry.directory) {
            create_verified_directories(target);
        } else {
            const auto image_stage = stage / ("image-" + std::to_string(entry.image));
            const auto source = join_normalized_path(image_stage, entry.source_path);
            publish_staged_wim_file(source, target, entry, overwrite, buffer, progress, progress_callback);
        }
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
}

#endif

}  // namespace

ArchiveInventory inspect_wim(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
#if defined(_WIN32)
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) inspection is not implemented yet; use a standalone .wim archive");
    }
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
    const auto& runtime = wim_runtime();
    const ProgressCallback observer;
    WimProgressObserver native_progress(observer, OperationKind::Idle);
    const WimHandle wim(runtime, runtime.open_wim(source.path(), WimOpenMode::Inventory, native_progress));
    auto metadata = scan_wim_metadata(runtime, wim, checkpoint);

    ArchiveInventory inventory;
    inventory.archive_bytes = source.size();
    inventory.declared_output_bytes = metadata.total_file_bytes;
    inventory.members.reserve(metadata.entries.size());
    for (auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        inventory.members.push_back({std::move(entry.output_path), entry.directory, entry.size});
    }
    return inventory;
#else
    (void)archive_path;
    (void)checkpoint;
    throw ArchiveError("WIM inspection is available only in Windows x64 builds");
#endif
}

OperationStats verify_wim(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
#if defined(_WIN32)
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) verification is not implemented yet; use a standalone .wim archive");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    invoke_archive_checkpoint(checkpoint);
    const auto& runtime = wim_runtime();
    WimProgressObserver native_progress(progress_callback, OperationKind::Verify);
    const WimHandle wim(runtime, runtime.open_wim(source.path(), WimOpenMode::CheckIntegrity, native_progress));
    const auto metadata = scan_wim_metadata(runtime, wim, checkpoint);
    runtime.verify_resources(wim.get(), native_progress);

    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
#else
    (void)archive_path;
    (void)progress_callback;
    throw ArchiveError("WIM verification is available only in Windows x64 builds");
#endif
}

OperationStats extract_wim(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_wim_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_wim_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback) {
#if defined(_WIN32)
    const auto started = std::chrono::steady_clock::now();
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("WIM restore requires its active extraction staging directory");
    }
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) extraction is not implemented yet; use a standalone .wim archive");
    }
    const auto archive_source = pin_source_file(archive_path);
    const auto& runtime = wim_runtime();
    WimProgressObserver native_progress(progress_callback, OperationKind::Extract);
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    invoke_archive_checkpoint(validation_checkpoint);
    const WimHandle wim(runtime, runtime.open_wim(archive_source.path(), WimOpenMode::CheckIntegrity, native_progress));
    const auto metadata = scan_wim_metadata(runtime, wim, validation_checkpoint);
    auto timestamps =
        collect_archive_directory_timestamps(metadata.entries, output, &WimEntry::output_path, validation_checkpoint);
    create_verified_directories(output.directory);
    {
        const auto stage = reserve_wim_stage(output.directory);
        stage_wim_images(runtime, wim, metadata, stage.directory, validation_checkpoint, native_progress);
        publish_wim_entries(metadata, output.directory, stage.directory, output.overwrite, progress_callback);
    }
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    publish_archive_directory_timestamps(
        output, std::move(timestamps),
        make_archive_finishing_checkpoint(observer, metadata.total_file_bytes, metadata.entries.size()));

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
#else
    (void)archive_path;
    (void)output;
    (void)progress_callback;
    throw ArchiveError("WIM extraction is available only in Windows x64 builds");
#endif
}

}  // namespace flitzzip

#include "wim/wim_adapter.hpp"
#include "wim/wim_inventory_admission.hpp"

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
#include <span>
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

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#include "wim/classic/wim_classic_owned.hpp"
#include "wim/classic/wim_classic_streamed_inventory.hpp"
#include "wim/classic/wim_lzx32_decode.hpp"
#include "wim/wim_cabinet_codec.hpp"
#endif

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
constexpr std::size_t kMaxWimTextUtf16Units = kMaxArchivePathBytes;

#if defined(_WIN32)
constexpr std::uint32_t kExpectedWimlibVersionNumber = 1062917U;
constexpr const wchar_t* kWimlibDllName = L"libwim-15.dll";

enum class WimOpenMode { Inventory, CheckIntegrity };

using wim_detail::WimEntry;
using wim_detail::WimMetadata;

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

struct WimScanContext {
    WimMetadata* metadata = nullptr;
    std::vector<ArchivePathValidationEntry>* validation_entries = nullptr;
    std::uint32_t image = 0;
    bool multi_image = false;
    std::exception_ptr failure;
    const ProgressCheckpoint* checkpoint = nullptr;
};

// Purpose: Adapt one wimlib directory entry to the provider-neutral admission path.
// The supplier pointers and default stream are read only at their original admitted scope.
void record_wim_entry(WimScanContext& context, const wimlib_dir_entry& entry) {
    if (entry.depth == 0U) {
        return;
    }
    if (context.metadata == nullptr || context.validation_entries == nullptr) {
        throw ArchiveError("WIM scanner context is not initialized");
    }
    constexpr std::uint32_t kUnsupportedAttributes =
        WIMLIB_FILE_ATTRIBUTE_DEVICE | WIMLIB_FILE_ATTRIBUTE_REPARSE_POINT | WIMLIB_FILE_ATTRIBUTE_OFFLINE |
        WIMLIB_FILE_ATTRIBUTE_ENCRYPTED | WIMLIB_FILE_ATTRIBUTE_VIRTUAL;
    const wim_detail::EntryKindFacts kind{
        .unsupported_attributes = (entry.attributes & kUnsupportedAttributes) != 0U,
        .directory = (entry.attributes & WIMLIB_FILE_ATTRIBUTE_DIRECTORY) != 0U,
        .link_count = entry.num_links,
        .named_stream_count = entry.num_named_streams,
    };
    wim_detail::record_wim_entry(
        *context.metadata, *context.validation_entries, context.image, context.multi_image, entry.depth, kind,
        [&entry] {
            return wim_detail::DefaultStreamFacts{
                .named = entry.streams[0].stream_name != nullptr,
                .missing = entry.streams[0].stream_name == nullptr && entry.streams[0].resource.is_missing != 0U,
            };
        },
        [&entry] {
            if (entry.full_path == nullptr) {
                throw SecurityError("WIM entry is missing a full path");
            }
            return wide_to_utf8(entry.full_path);
        },
        [&entry] { return entry.streams[0].resource.uncompressed_size; },
        [&entry] { return archive_timestamp_from_posix(entry.last_write_time.tv_sec, entry.last_write_time.tv_nsec); });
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

// Keep the legacy engineering engine explicitly selected. Unknown or
// unavailable candidates fail closed; there is no fallback on refusal.
void require_wim_backend(WimReadBackend backend) {
    switch (backend) {
    case WimReadBackend::LegacyEngineeringWimlib:
        return;
    case WimReadBackend::OriginalClassicCandidate:
    case WimReadBackend::OriginalClassicUnicodeCandidate:
    case WimReadBackend::OriginalClassicStreamedCandidate:
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
        return;
#else
        throw ArchiveError("classic WIM candidate is not built");
#endif
    }
    throw ArchiveError("unknown WIM read backend");
}

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
namespace classic_wim = flitz::research::wim;

// The explicit candidate build is deliberately bounded more tightly than
// the legacy engineering engine. It remains in-memory, not a general WIM
// streaming, Unicode, multi-image, integrity-table, or solid ESD backend.
constexpr std::uint64_t kClassicInputBytes = 32U * 1024U * 1024U;
constexpr std::uint64_t kClassicResourceBytes = 32U * 1024U * 1024U;
constexpr std::uint64_t kClassicOwnedBytes = 32U * 1024U * 1024U;

struct ClassicWimSession {
    classic_wim::RawDecodedImage image;
    WimMetadata metadata;
};

std::vector<classic_wim::Byte> read_classic_wim_source(const PinnedSourceFile& source,
                                                       const ProgressCheckpoint& checkpoint) {
    if (source.size() == 0U || source.size() > kClassicInputBytes) {
        throw ArchiveError("classic WIM candidate source extent held");
    }
    std::vector<classic_wim::Byte> bytes(static_cast<std::size_t>(source.size()));
    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("failed to open pinned classic WIM candidate source");
    }
    std::size_t copied = 0U;
    while (copied < bytes.size()) {
        invoke_archive_checkpoint(checkpoint);
        const auto count = std::min(bytes.size() - copied, kWimCopyBufferBytes);
        input.read(reinterpret_cast<char*>(bytes.data() + copied), static_cast<std::streamsize>(count));
        if (input.gcount() != static_cast<std::streamsize>(count)) {
            throw ArchiveError("pinned classic WIM candidate source ended early");
        }
        copied += count;
    }
    if (input.peek() != std::char_traits<char>::eof() || input.bad() || !source.refers_to_same_file(source.path())) {
        throw SecurityError("pinned classic WIM candidate source identity or extent changed");
    }
    invoke_archive_checkpoint(checkpoint);
    return bytes;
}

bool decode_classic_wim_chunk(classic_wim::Codec codec, classic_wim::View packed, std::span<classic_wim::Byte> output) {
    if (codec == classic_wim::Codec::xpress) {
        auto body = wim_detail::decode_cabinet_xpress_chunk(packed, output.size());
        if (!body.native_success || body.reported_bytes != output.size() ||
            body.exact_count_bytes.size() != output.size()) {
            return false;
        }
        std::ranges::copy(body.exact_count_bytes, output.begin());
        return true;
    }
    if (codec == classic_wim::Codec::lzx) {
        const auto result = classic_wim::lzx32::decode_window(packed, output);
        return result.error == classic_wim::lzx32::Err::none && result.written == output.size();
    }
    return false;
}

// Retain the production path policy for every long or short component.
// Raw metadata has independently checked UTF16 scalar and component syntax.
bool classic_unicode_component(std::string_view name) {
    try {
        validate_utf8_name(name);
        return normalize_archive_path_key(std::string(name)) == name;
    } catch (const Error&) {
        return false;
    }
}

// Use the same Windows ordinal ignore-case relation as the existing archive
// collision policy. Copy at most 127 counted UTF16 units into fixed wchar_t
// arrays; no reinterpreted char16_t storage or locale-dependent folding.
int compare_classic_unicode_alias(std::u16string_view left, std::u16string_view right) {
    constexpr std::size_t kMaxUnits = classic_wim::RawMetadataLimits{}.name_bytes / 2U;
    static_assert(sizeof(wchar_t) == sizeof(char16_t));
    classic_wim::require(!left.empty() && !right.empty() && left.size() <= kMaxUnits && right.size() <= kMaxUnits,
                         "raw Unicode alias extent");
    std::array<wchar_t, kMaxUnits> a{}, b{};
    for (std::size_t i = 0U; i < left.size(); ++i)
        a[i] = static_cast<wchar_t>(left[i]);
    for (std::size_t i = 0U; i < right.size(); ++i)
        b[i] = static_cast<wchar_t>(right[i]);
    const auto compared =
        CompareStringOrdinal(a.data(), static_cast<int>(left.size()), b.data(), static_cast<int>(right.size()), TRUE);
    classic_wim::require(compared == CSTR_LESS_THAN || compared == CSTR_EQUAL || compared == CSTR_GREATER_THAN,
                         "raw Unicode alias comparison");
    return compared - CSTR_EQUAL;
}

ClassicWimSession read_classic_wim(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint,
                                   WimReadBackend backend) {
    const auto archive = read_classic_wim_source(source, checkpoint);
    constexpr classic_wim::Limits ingress{
        .entries = 16384U,
        .chunks = 512U,
        .total_chunks = 32768U,
        .logical_resource = classic_wim::classic_owned_resource_bytes,
        .logical_total = classic_wim::classic_owned_hard_bytes,
    };
    constexpr classic_wim::RawMetadataLimits paths{
        .records = 16384U,
        .depth = 256U,
        .name_bytes = 254U,
        .path_bytes = 32768U,
        .path_metadata_bytes = 16U * 1024U * 1024U,
        .output_bytes = kClassicOwnedBytes,
    };
    const auto profile =
        backend == WimReadBackend::OriginalClassicUnicodeCandidate
            ? classic_wim::RawMetadataProfile{.kind =
                                                  classic_wim::RawMetadataProfileKind::unicode_names_and_empty_files,
                                              .component = classic_unicode_component,
                                              .compare = compare_classic_unicode_alias}
            : classic_wim::RawMetadataProfile{};
    ClassicWimSession session;
    try {
        session.image = classic_wim::decode_classic_image_owned(
            archive, kClassicOwnedBytes, kClassicResourceBytes, decode_classic_wim_chunk,
            [&checkpoint] { invoke_archive_checkpoint(checkpoint); }, ingress, paths, profile);
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic WIM candidate profile or content refused: ") + error.what());
    }
    // Existing production namespace admission remains the authority for
    // normalized output paths, even after the bounded raw metadata walk.
    session.metadata.image_count = 1U;
    std::vector<ArchivePathValidationEntry> validation_entries;
    for (const auto& member : session.image.members) {
        invoke_archive_checkpoint(checkpoint);
        const auto depth = static_cast<std::uint64_t>(std::ranges::count(member.path, '/')) + 1U;
        wim_detail::record_wim_entry(
            session.metadata, validation_entries, 1U, false, depth,
            {.unsupported_attributes = false,
             .directory = member.directory,
             .link_count = 1U,
             .named_stream_count = 0U},
            [] { return wim_detail::DefaultStreamFacts{.named = false, .missing = false}; },
            [&member] { return member.path; }, [&member] { return static_cast<std::uint64_t>(member.bytes.size()); },
            [&member] { return archive_timestamp_from_windows_ticks(member.modified_ticks); });
        const auto& admitted = session.metadata.entries.back();
        if (admitted.source_path != member.path || admitted.output_path != member.path ||
            admitted.directory != member.directory || admitted.size != member.bytes.size()) {
            throw SecurityError("classic WIM candidate detached member does not match normalized entry");
        }
    }
    if (session.metadata.entries.empty() || session.metadata.entries.size() != session.image.members.size() ||
        session.metadata.total_file_bytes != session.image.logical_bytes) {
        throw ArchiveError("classic WIM candidate detached inventory mismatch");
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    invoke_archive_checkpoint(checkpoint);
    if (!source.refers_to_same_file(source.path())) {
        throw SecurityError("classic WIM candidate pinned source identity changed");
    }
    return session;
}

// Separate explicit ASCII-only held-source inventory and full resource
// verification. No whole archive copy, no retained data payload, no sink,
// no default or fallback to the legacy engineering engine.
WimMetadata read_streamed_classic_wim(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    if (source.size() == 0U || source.size() > classic_wim::kStreamedClassicInputBytes) {
        throw ArchiveError("classic streamed WIM candidate source extent held");
    }
    source.require_held_source_current();
    if (!source.refers_to_same_file(source.path())) {
        throw SecurityError("classic streamed WIM candidate source path identity changed");
    }
    auto work = std::make_unique<classic_wim::ClassicStreamedInventoryScratch>();
    classic_wim::ClassicStreamedInventory verified;
    try {
        verified = classic_wim::verify_classic_streamed_inventory(
            source.size(), *work,
            [&source](std::uint64_t offset, std::span<classic_wim::Byte> scratch) {
                return source.exact_read_at(offset, scratch);
            },
            decode_classic_wim_chunk, [&checkpoint] { invoke_archive_checkpoint(checkpoint); },
            [&source] {
                source.require_held_source_current();
                return true;
            });
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic streamed WIM candidate profile or content refused: ") + error.what());
    }
    // The original verifier has already admitted complete structural layout,
    // ASCII metadata/reference closure and every unique data resource digest.
    // The existing product namespace policy remains a separate final gate.
    const auto& inventory = verified.inventory;
    if (inventory.nodes.size() <= 1U || !inventory.nodes.front().directory || !inventory.nodes.front().path.empty() ||
        verified.resources.empty() || verified.unique_data_resources + 1U != verified.resources.size()) {
        throw ArchiveError("classic streamed WIM candidate inventory receipt mismatch");
    }
    WimMetadata result;
    result.image_count = 1U;
    std::vector<ArchivePathValidationEntry> validation_entries;
    for (std::size_t i = 1U; i < inventory.nodes.size(); ++i) {
        source.require_held_source_current();
        invoke_archive_checkpoint(checkpoint);
        source.require_held_source_current();
        const auto& row = inventory.nodes[i];
        const auto depth = static_cast<std::uint64_t>(std::ranges::count(row.path, '/')) + 1U;
        const auto logical = row.directory ? UINT64_C(0) : row.file.logical;
        if (row.path.empty() || row.depth != depth || (row.directory && row.file.logical != 0U)) {
            throw ArchiveError("classic streamed WIM candidate node geometry mismatch");
        }
        wim_detail::record_wim_entry(
            result, validation_entries, 1U, false, depth,
            {.unsupported_attributes = false, .directory = row.directory, .link_count = 1U, .named_stream_count = 0U},
            [] { return wim_detail::DefaultStreamFacts{.named = false, .missing = false}; },
            [&row] { return row.path; }, [logical] { return logical; },
            [&row] { return archive_timestamp_from_windows_ticks(row.filetimes[2U]); });
        const auto& admitted = result.entries.back();
        if (admitted.source_path != row.path || admitted.output_path != row.path ||
            admitted.directory != row.directory || admitted.size != logical) {
            throw SecurityError("classic streamed WIM candidate normalized inventory mismatch");
        }
    }
    if (result.entries.size() != inventory.nodes.size() - 1U || result.total_file_bytes != inventory.output_bytes) {
        throw ArchiveError("classic streamed WIM candidate inventory total mismatch");
    }
    source.require_held_source_current();
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    invoke_archive_checkpoint(checkpoint);
    source.require_held_source_current();
    if (!source.refers_to_same_file(source.path())) {
        throw SecurityError("classic streamed WIM candidate source path identity changed");
    }
    return result;
}

void stage_classic_wim_images(const ClassicWimSession& session, const std::filesystem::path& stage,
                              const ProgressCheckpoint& checkpoint) {
    const auto image_stage = stage / "image-1";
    create_verified_directories(image_stage);
    for (std::size_t i = 0U; i < session.metadata.entries.size(); ++i) {
        invoke_archive_checkpoint(checkpoint);
        const auto& entry = session.metadata.entries[i];
        const auto& member = session.image.members[i];
        const auto target = safe_join_archive_path(image_stage, entry.source_path, ArchivePathEncoding::Utf8);
        if (entry.directory) {
            create_verified_directories(target);
            continue;
        }
        create_verified_directories(target.parent_path());
        const auto temporary = reserve_file_publish_target(target);
        std::ofstream output(temporary.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create private classic WIM candidate staged file");
        }
        std::size_t copied = 0U;
        while (copied < member.bytes.size()) {
            invoke_archive_checkpoint(checkpoint);
            const auto count = std::min(member.bytes.size() - copied, kWimCopyBufferBytes);
            output.write(reinterpret_cast<const char*>(member.bytes.data() + copied),
                         static_cast<std::streamsize>(count));
            if (!output) {
                throw ArchiveError("failed to write private classic WIM candidate staged file");
            }
            copied += count;
        }
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize private classic WIM candidate staged file");
        }
        invoke_archive_checkpoint(checkpoint);
        commit_verified_file(temporary, target, false);
    }
}
#endif

ArchiveInventory wim_metadata_inventory(const PinnedSourceFile& source, WimMetadata metadata,
                                        const ProgressCheckpoint& checkpoint) {
    ArchiveInventory inventory;
    inventory.archive_bytes = source.size();
    inventory.declared_output_bytes = metadata.total_file_bytes;
    inventory.members.reserve(metadata.entries.size());
    for (auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        inventory.members.push_back({std::move(entry.output_path), entry.directory, entry.size});
    }
    return inventory;
}

OperationStats finish_wim_verification(const PinnedSourceFile& source, const WimMetadata& metadata,
                                       std::chrono::steady_clock::time_point started,
                                       const ProgressCallback& progress_callback) {
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

template <typename StageImages>
OperationStats publish_wim_restore(const PinnedSourceFile& archive_source, const ExtractionDestination& output,
                                   const WimMetadata& metadata, std::chrono::steady_clock::time_point started,
                                   const ProgressCheckpoint& validation_checkpoint,
                                   const ProgressCallback& progress_callback, StageImages&& stage_images) {
    auto timestamps =
        collect_archive_directory_timestamps(metadata.entries, output, &WimEntry::output_path, validation_checkpoint);
    create_verified_directories(output.directory);
    {
        const auto stage = reserve_wim_stage(output.directory);
        stage_images(stage.directory);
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
}

#endif

}  // namespace

ArchiveInventory inspect_wim(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    return inspect_wim_with_backend(archive_path, checkpoint, WimReadBackend::LegacyEngineeringWimlib);
}

ArchiveInventory inspect_wim_with_backend(const std::filesystem::path& archive_path,
                                          const ProgressCheckpoint& checkpoint, WimReadBackend backend) {
#if defined(_WIN32)
    require_wim_backend(backend);
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) inspection is not implemented yet; use a standalone .wim archive");
    }
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicStreamedCandidate) {
        auto metadata = read_streamed_classic_wim(source, checkpoint);
        auto inventory = wim_metadata_inventory(source, std::move(metadata), checkpoint);
        inventory.checked_member_payloads = static_cast<std::uint64_t>(
            std::ranges::count_if(inventory.members, [](const auto& member) { return !member.directory; }));
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed WIM candidate source path identity changed");
        }
        return inventory;
    }
    if (backend == WimReadBackend::OriginalClassicCandidate ||
        backend == WimReadBackend::OriginalClassicUnicodeCandidate) {
        auto classic = read_classic_wim(source, checkpoint, backend);
        auto inventory = wim_metadata_inventory(source, std::move(classic.metadata), checkpoint);
        inventory.checked_member_payloads = static_cast<std::uint64_t>(
            std::ranges::count_if(inventory.members, [](const auto& member) { return !member.directory; }));
        return inventory;
    }
#endif
    const auto& runtime = wim_runtime();
    const ProgressCallback observer;
    WimProgressObserver native_progress(observer, OperationKind::Idle);
    const WimHandle wim(runtime, runtime.open_wim(source.path(), WimOpenMode::Inventory, native_progress));
    auto metadata = scan_wim_metadata(runtime, wim, checkpoint);
    return wim_metadata_inventory(source, std::move(metadata), checkpoint);
#else
    (void)archive_path;
    (void)checkpoint;
    (void)backend;
    throw ArchiveError("WIM inspection is available only in Windows x64 builds");
#endif
}

OperationStats verify_wim(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    return verify_wim_with_backend(archive_path, progress_callback, WimReadBackend::LegacyEngineeringWimlib);
}

OperationStats verify_wim_with_backend(const std::filesystem::path& archive_path,
                                       const ProgressCallback& progress_callback, WimReadBackend backend) {
#if defined(_WIN32)
    require_wim_backend(backend);
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) verification is not implemented yet; use a standalone .wim archive");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    invoke_archive_checkpoint(checkpoint);
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicStreamedCandidate) {
        const auto metadata = read_streamed_classic_wim(source, checkpoint);
        source.require_held_source_current();
        auto stats = finish_wim_verification(source, metadata, started, progress_callback);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed WIM candidate source path identity changed");
        }
        return stats;
    }
    if (backend == WimReadBackend::OriginalClassicCandidate ||
        backend == WimReadBackend::OriginalClassicUnicodeCandidate) {
        const auto classic = read_classic_wim(source, checkpoint, backend);
        return finish_wim_verification(source, classic.metadata, started, progress_callback);
    }
#endif
    const auto& runtime = wim_runtime();
    WimProgressObserver native_progress(progress_callback, OperationKind::Verify);
    const WimHandle wim(runtime, runtime.open_wim(source.path(), WimOpenMode::CheckIntegrity, native_progress));
    const auto metadata = scan_wim_metadata(runtime, wim, checkpoint);
    runtime.verify_resources(wim.get(), native_progress);
    return finish_wim_verification(source, metadata, started, progress_callback);
#else
    (void)archive_path;
    (void)progress_callback;
    (void)backend;
    throw ArchiveError("WIM verification is available only in Windows x64 builds");
#endif
}

OperationStats extract_wim(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_wim_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_wim_with_backend(const std::filesystem::path& archive_path,
                                        const std::filesystem::path& destination, bool overwrite,
                                        const ProgressCallback& progress_callback, WimReadBackend backend) {
    return extract_wim_in_context_with_backend(archive_path, {.directory = destination, .overwrite = overwrite},
                                               progress_callback, backend);
}

OperationStats extract_wim_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback) {
    return extract_wim_in_context_with_backend(archive_path, output, progress_callback,
                                               WimReadBackend::LegacyEngineeringWimlib);
}

OperationStats extract_wim_in_context_with_backend(const std::filesystem::path& archive_path,
                                                   const ExtractionDestination& output,
                                                   const ProgressCallback& progress_callback, WimReadBackend backend) {
#if defined(_WIN32)
    const auto started = std::chrono::steady_clock::now();
    require_wim_backend(backend);
    if (backend == WimReadBackend::OriginalClassicStreamedCandidate) {
        throw ArchiveError("classic streamed WIM candidate supports inspection and verification only");
    }
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("WIM restore requires its active extraction staging directory");
    }
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) extraction is not implemented yet; use a standalone .wim archive");
    }
    const auto archive_source = pin_source_file(archive_path);
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicCandidate ||
        backend == WimReadBackend::OriginalClassicUnicodeCandidate) {
        const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
        const auto classic = read_classic_wim(archive_source, validation_checkpoint, backend);
        return publish_wim_restore(archive_source, output, classic.metadata, started, validation_checkpoint,
                                   progress_callback, [&classic, &validation_checkpoint](const auto& stage) {
                                       stage_classic_wim_images(classic, stage, validation_checkpoint);
                                   });
    }
#endif
    const auto& runtime = wim_runtime();
    WimProgressObserver native_progress(progress_callback, OperationKind::Extract);
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    invoke_archive_checkpoint(validation_checkpoint);
    const WimHandle wim(runtime, runtime.open_wim(archive_source.path(), WimOpenMode::CheckIntegrity, native_progress));
    const auto metadata = scan_wim_metadata(runtime, wim, validation_checkpoint);
    return publish_wim_restore(
        archive_source, output, metadata, started, validation_checkpoint, progress_callback, [&](const auto& stage) {
            stage_wim_images(runtime, wim, metadata, stage, validation_checkpoint, native_progress);
        });
#else
    (void)archive_path;
    (void)output;
    (void)progress_callback;
    (void)backend;
    throw ArchiveError("WIM extraction is available only in Windows x64 builds");
#endif
}

}  // namespace flitzzip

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
#if defined(_WIN32) && defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) && FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
#include "core/trusted_runtime.hpp"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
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
#if !defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
#error Exact Windows WIM engineering backend definition required
#elif FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING != 0 && FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING != 1
#error Windows WIM engineering backend definition must be zero or one
#endif
#if !FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
#if !defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) || !FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#error Original-only WIM engineering requires the bounded candidate
#endif
#endif
#if !FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING && (!defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64EC))
#error Original-only WIM engineering requires Windows x64
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#include "core/windows_directory.hpp"
#include "wim/classic/wim_classic_data_bindings.hpp"
#include "wim/classic/wim_classic_multi_image_inventory.hpp"
#include "wim/classic/wim_classic_multi_image_security_reference_inventory.hpp"
#include "wim/classic/wim_classic_ordinary_attribute_payload_bindings.hpp"
#include "wim/classic/wim_classic_owned.hpp"
#include "wim/classic/wim_classic_security_reference_inventory.hpp"
#include "wim/classic/wim_classic_streamed_inventory.hpp"
#include "wim/classic/wim_classic_unicode_data_bindings.hpp"
#include "wim/classic/wim_lzx32_decode.hpp"
#include "wim/wim_cabinet_codec.hpp"
#endif

#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
#include "wimlib.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#endif
#endif

namespace flitzzip {
namespace {

constexpr std::size_t kWimCopyBufferBytes = 256U * 1024U;

#if defined(_WIN32)
using wim_detail::WimEntry;
using wim_detail::WimMetadata;

#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
constexpr std::size_t kMaxWimTextUtf16Units = kMaxArchivePathBytes;
constexpr std::uint32_t kExpectedWimlibVersionNumber = 1062917U;
constexpr const wchar_t* kWimlibDllName = L"libwim-15.dll";

enum class WimOpenMode { Inventory, CheckIntegrity };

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
#endif

// Purpose: Detect split-WIM path extensions that need multipart handling before extraction is safe.
// Inputs: `archive_path` is the user-selected archive path.
// Outputs: Returns true when the filename extension is `.swm` case-insensitively.
bool has_split_wim_extension(const std::filesystem::path& archive_path) {
    auto extension = archive_path.extension().wstring();
    std::ranges::transform(extension, extension.begin(),
                           [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return extension == L".swm";
}

#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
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
#endif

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

#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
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
#endif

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
#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
        return;
#else
        throw ArchiveError("legacy WIM engineering backend is not built");
#endif
    case WimReadBackend::OriginalClassicCandidate:
    case WimReadBackend::OriginalClassicUnicodeCandidate:
    case WimReadBackend::OriginalClassicStreamedCandidate:
    case WimReadBackend::OriginalClassicStreamedExtractionCandidate:
    case WimReadBackend::OriginalClassicStreamedUnicodeCandidate:
    case WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate:
    case WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate:
    case WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate:
    case WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate:
    case WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate:
    case WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate:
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

// The distinct security-reference verifier reports impossible XPRESS geometry
// through the existing checked stream refusal, without entering Cabinet.
bool decode_classic_wim_security_reference_chunk(classic_wim::Codec codec, classic_wim::View packed,
                                                 std::span<classic_wim::Byte> output) {
    if (codec == classic_wim::Codec::xpress &&
        !wim_detail::cabinet_xpress_geometry_allowed(packed.size(), output.size())) {
        return false;
    }
    return decode_classic_wim_chunk(codec, packed, output);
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

classic_wim::RawMetadataProfile classic_metadata_profile(bool unicode) {
    return unicode
               ? classic_wim::RawMetadataProfile{.kind =
                                                     classic_wim::RawMetadataProfileKind::unicode_names_and_empty_files,
                                                 .component = classic_unicode_component,
                                                 .compare = compare_classic_unicode_alias}
               : classic_wim::RawMetadataProfile{};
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
    const auto profile = classic_metadata_profile(backend == WimReadBackend::OriginalClassicUnicodeCandidate);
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

// Separate explicit held-source inventory and full resource
// verification. No whole archive copy, no retained data payload, no sink,
// no default or fallback to the legacy engineering engine.
struct StreamedClassicSession {
    WimMetadata metadata;
    classic_wim::ClassicStreamedInventory verified;
};
classic_wim::ClassicStreamedInventory verify_streamed_classic_source(const PinnedSourceFile& source,
                                                                     const ProgressCheckpoint& checkpoint,
                                                                     const classic_wim::RawMetadataProfile& profile) {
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
            },
            {}, profile);
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic streamed WIM candidate profile or content refused: ") + error.what());
    }
    return verified;
}

StreamedClassicSession read_streamed_classic_session(const PinnedSourceFile& source,
                                                     const ProgressCheckpoint& checkpoint,
                                                     const classic_wim::RawMetadataProfile& profile = {}) {
    auto verified = verify_streamed_classic_source(source, checkpoint, profile);
    // The original verifier has already admitted complete structural layout,
    // selected metadata/reference closure and every unique data resource digest.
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
    return {std::move(result), std::move(verified)};
}
WimMetadata read_streamed_classic_wim(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint,
                                      WimReadBackend backend) {
    const auto profile = classic_metadata_profile(backend == WimReadBackend::OriginalClassicStreamedUnicodeCandidate);
    return read_streamed_classic_session(source, checkpoint, profile).metadata;
}

// This separate explicit profile verifies ordinary Windows attribute words
// without projecting them into attribute-blind restore metadata or paths.
struct StreamedClassicOrdinaryAttributeTotals {
    std::uint64_t entries{};
    std::uint64_t logical{};
};

StreamedClassicOrdinaryAttributeTotals
read_streamed_classic_ordinary_attribute_totals(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    const auto require_current = [&source] {
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed ordinary-attribute WIM candidate source path identity changed");
        }
    };
    constexpr auto kind = classic_wim::RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes;
    const auto profile = classic_wim::RawMetadataProfile{
        .kind = kind, .component = classic_unicode_component, .compare = compare_classic_unicode_alias};
    require_current();
    const auto verified = verify_streamed_classic_source(source, checkpoint, profile);
    require_current();
    const auto& inventory = verified.inventory;
    if (verified.source_extent != source.size() || verified.profile_kind != kind || inventory.nodes.size() <= 1U ||
        verified.resources.empty() || verified.unique_data_resources != verified.resources.size() - 1U) {
        throw ArchiveError("classic streamed ordinary-attribute WIM candidate inventory receipt mismatch");
    }
    const auto valid_attributes = [](const classic_wim::RawNode& row) {
        return classic_wim::raw_metadata_detail::ordinary_attributes(row.attributes) &&
               ((row.attributes & UINT32_C(0x10)) != 0U) == row.directory;
    };
    const auto& root = inventory.nodes.front();
    if (!valid_attributes(root) || !root.directory || !root.path.empty() || root.depth != 0U ||
        root.file.logical != 0U || root.empty_without_resource) {
        throw ArchiveError("classic streamed ordinary-attribute WIM candidate root geometry mismatch");
    }

    StreamedClassicOrdinaryAttributeTotals totals;
    std::uint64_t path_metadata_bytes = 0U;
    std::vector<ArchivePathValidationEntry> validation_entries;
    for (std::size_t i = 1U; i < inventory.nodes.size(); ++i) {
        require_current();
        invoke_archive_checkpoint(checkpoint);
        require_current();
        const auto& row = inventory.nodes[i];
        const auto depth = static_cast<std::uint64_t>(std::ranges::count(row.path, '/')) + 1U;
        if (!valid_attributes(row) || row.path.empty() || row.depth != depth || depth > kMaxArchivePathComponents ||
            totals.entries >= kMaxArchiveEntries ||
            (row.directory && (row.file.logical != 0U || row.empty_without_resource)) ||
            (!row.directory && row.empty_without_resource && row.file.logical != 0U)) {
            throw ArchiveError("classic streamed ordinary-attribute WIM candidate node geometry mismatch");
        }
        const auto path = wim_detail::normalized_wim_source_path(row.path);
        if (path != row.path) {
            throw SecurityError("classic streamed ordinary-attribute WIM candidate normalized inventory mismatch");
        }
        // Keep both existing retained-path budgets even though this route
        // does not expose a restore path or construct a WimEntry.
        path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            path_metadata_bytes, static_cast<std::uint64_t>(path.size()) * 2U, "WIM retained source path metadata");
        path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            path_metadata_bytes, static_cast<std::uint64_t>(path.size()) * 2U, "WIM retained output path metadata");
        if (!row.directory) {
            totals.logical = wim_detail::checked_add_wim_bytes(totals.logical, row.file.logical);
        }
        static_cast<void>(archive_timestamp_from_windows_ticks(row.filetimes[2U]));
        validation_entries.push_back({.path = path, .directory = row.directory, .encoding = ArchivePathEncoding::Utf8});
        ++totals.entries;
    }
    if (totals.entries != inventory.nodes.size() - 1U || totals.logical != inventory.output_bytes) {
        throw ArchiveError("classic streamed ordinary-attribute WIM candidate inventory total mismatch");
    }
    require_current();
    invoke_archive_checkpoint(checkpoint);
    require_current();
    validate_archive_path_set(validation_entries);
    invoke_archive_checkpoint(checkpoint);
    require_current();
    return totals;
}

// Separately explicit payload-only profile. The original verified inventory and
// every full unmasked attribute-bearing row proof remain private and immutable
// through the path projection, second resource capture and final publication.
struct StreamedOrdinaryAttributePayloadSession {
    WimMetadata metadata;
    classic_wim::ClassicStreamedInventory verified;
    std::vector<classic_wim::ClassicOrdinaryAttributePayloadBinding> bindings;
    std::size_t file_count{};
};

void require_ordinary_attribute_payload_source(const PinnedSourceFile& source) {
    source.require_held_source_current();
    if (!source.refers_to_same_file(source.path()))
        throw SecurityError("classic streamed ordinary-attribute payload source path identity changed");
}

const classic_wim::RawNode&
require_ordinary_attribute_payload_node(const StreamedOrdinaryAttributePayloadSession& session,
                                        std::size_t node_index) {
    if (node_index >= session.bindings.size())
        throw ArchiveError("classic streamed ordinary-attribute payload node index");
    try {
        return classic_wim::require_classic_ordinary_attribute_payload_binding(
            session.verified, session.bindings[node_index], node_index);
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic streamed ordinary-attribute payload binding refused: ") + error.what());
    }
}

void require_ordinary_attribute_payload_entry(const StreamedOrdinaryAttributePayloadSession& session, std::size_t index,
                                              const WimEntry& entry) {
    if (index >= session.metadata.entries.size() || index + 1U >= session.bindings.size())
        throw ArchiveError("classic streamed ordinary-attribute payload entry index");
    const auto& row = require_ordinary_attribute_payload_node(session, index + 1U);
    const auto logical = row.directory ? UINT64_C(0) : row.file.logical;
    if (entry.image != 1U || entry.source_path != row.path || entry.output_path != row.path ||
        entry.directory != row.directory || entry.size != logical ||
        entry.modified != archive_timestamp_from_windows_ticks(row.filetimes[2U]))
        throw SecurityError("classic streamed ordinary-attribute payload projection mismatch");
}

void require_ordinary_attribute_payload_session(const PinnedSourceFile& source,
                                                const StreamedOrdinaryAttributePayloadSession& session) {
    require_ordinary_attribute_payload_source(source);
    if (session.verified.source_extent != source.size() || session.metadata.image_count != 1U ||
        session.bindings.size() != session.verified.inventory.nodes.size() || session.bindings.size() <= 1U ||
        session.metadata.entries.size() != session.bindings.size() - 1U ||
        session.metadata.total_file_bytes != session.verified.inventory.output_bytes)
        throw ArchiveError("classic streamed ordinary-attribute payload session shape");
    static_cast<void>(require_ordinary_attribute_payload_node(session, 0U));
    std::size_t files = 0U;
    std::uint64_t total = 0U;
    std::uint64_t paths = 0U;
    for (std::size_t i = 0U; i < session.metadata.entries.size(); ++i) {
        const auto& entry = session.metadata.entries[i];
        require_ordinary_attribute_payload_entry(session, i, entry);
        paths = checked_add_archive_path_metadata_bytes(
            paths, static_cast<std::uint64_t>(entry.source_path.size()) * 2U, "WIM retained source path metadata");
        paths = checked_add_archive_path_metadata_bytes(
            paths, static_cast<std::uint64_t>(entry.output_path.size()) * 2U, "WIM retained output path metadata");
        if (!entry.directory) {
            ++files;
            total = wim_detail::checked_add_wim_bytes(total, entry.size);
        }
    }
    if (files != session.file_count || total != session.metadata.total_file_bytes ||
        paths != session.metadata.path_metadata_bytes)
        throw ArchiveError("classic streamed ordinary-attribute payload projection totals");
    require_ordinary_attribute_payload_source(source);
}

StreamedOrdinaryAttributePayloadSession read_streamed_ordinary_attribute_payload(const PinnedSourceFile& source,
                                                                                 const ProgressCheckpoint& checkpoint) {
    constexpr auto kind = classic_wim::RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes;
    const auto profile = classic_wim::RawMetadataProfile{
        .kind = kind, .component = classic_unicode_component, .compare = compare_classic_unicode_alias};
    const ProgressCheckpoint guarded = [&] {
        require_ordinary_attribute_payload_source(source);
        invoke_archive_checkpoint(checkpoint);
        require_ordinary_attribute_payload_source(source);
    };
    invoke_archive_checkpoint(guarded);
    StreamedOrdinaryAttributePayloadSession session;
    session.verified = verify_streamed_classic_source(source, guarded, profile);
    require_ordinary_attribute_payload_source(source);
    try {
        session.bindings = classic_wim::bind_classic_ordinary_attribute_payload(session.verified);
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic streamed ordinary-attribute payload binding refused: ") + error.what());
    }
    if (session.verified.source_extent != source.size() || session.verified.profile_kind != kind ||
        session.bindings.size() != session.verified.inventory.nodes.size() || session.bindings.size() <= 1U)
        throw ArchiveError("classic streamed ordinary-attribute payload inventory receipt mismatch");
    static_cast<void>(require_ordinary_attribute_payload_node(session, 0U));
    session.metadata.image_count = 1U;
    std::vector<ArchivePathValidationEntry> validation_entries;
    for (std::size_t i = 1U; i < session.bindings.size(); ++i) {
        invoke_archive_checkpoint(guarded);
        const auto& row = require_ordinary_attribute_payload_node(session, i);
        const auto depth = static_cast<std::uint64_t>(std::ranges::count(row.path, '/')) + 1U;
        const auto logical = row.directory ? UINT64_C(0) : row.file.logical;
        if (row.path.empty() || row.depth != depth)
            throw ArchiveError("classic streamed ordinary-attribute payload node geometry mismatch");
        // The entire attribute-bearing resource and reference binding has
        // already succeeded. Project only the payload namespace and time;
        // the full raw word remains in the same private session, never an
        // attribute setter or an old profile cast.
        wim_detail::record_wim_entry(
            session.metadata, validation_entries, 1U, false, depth,
            {.unsupported_attributes = false, .directory = row.directory, .link_count = 1U, .named_stream_count = 0U},
            [] { return wim_detail::DefaultStreamFacts{.named = false, .missing = false}; },
            [&row] { return row.path; }, [logical] { return logical; },
            [&row] { return archive_timestamp_from_windows_ticks(row.filetimes[2U]); });
        require_ordinary_attribute_payload_entry(session, i - 1U, session.metadata.entries.back());
        if (!row.directory)
            ++session.file_count;
    }
    invoke_archive_checkpoint(guarded);
    validate_archive_path_set(validation_entries);
    invoke_archive_checkpoint(guarded);
    require_ordinary_attribute_payload_session(source, session);
    return session;
}

ArchiveInventory inspect_streamed_ordinary_attribute_payload(const PinnedSourceFile& source,
                                                             const ProgressCheckpoint& checkpoint) {
    const auto session = read_streamed_ordinary_attribute_payload(source, checkpoint);
    ArchiveInventory inventory;
    inventory.archive_bytes = source.size();
    inventory.declared_output_bytes = session.metadata.total_file_bytes;
    inventory.members.reserve(session.metadata.entries.size());
    for (std::size_t i = 0U; i < session.metadata.entries.size(); ++i) {
        const auto& entry = session.metadata.entries[i];
        require_ordinary_attribute_payload_source(source);
        require_ordinary_attribute_payload_entry(session, i, entry);
        invoke_archive_checkpoint(checkpoint);
        require_ordinary_attribute_payload_source(source);
        require_ordinary_attribute_payload_entry(session, i, entry);
        inventory.members.push_back({entry.output_path, entry.directory, entry.size});
        if (!entry.directory)
            ++inventory.checked_member_payloads;
    }
    require_ordinary_attribute_payload_session(source, session);
    return inventory;
}

// Security references are admitted and verified on a distinct aggregate
// path. The private observer's bounded ASCII components and sibling alias
// relation are intentionally narrower than a general Windows namespace. No
// descriptor/body/name inventory or restore instruction leaves this path.
struct StreamedClassicSecurityReferenceTotals {
    std::uint64_t entries{};
    std::uint64_t logical{};
};

StreamedClassicSecurityReferenceTotals
read_streamed_classic_security_reference_totals(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    if (source.size() == 0U || source.size() > classic_wim::kStreamedClassicInputBytes) {
        throw ArchiveError("classic streamed security-reference WIM candidate source extent held");
    }
    const auto require_current = [&source] {
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed security-reference WIM candidate source path identity changed");
        }
    };
    require_current();
    auto work = std::make_unique<classic_wim::ClassicStreamedInventoryScratch>();
    classic_wim::ClassicStreamedSecurityReferenceReceipt verified;
    try {
        verified = classic_wim::verify_classic_streamed_security_references(
            source.size(), *work,
            [&source](std::uint64_t offset, std::span<classic_wim::Byte> scratch) {
                return source.exact_read_at(offset, scratch);
            },
            decode_classic_wim_security_reference_chunk,
            [&] {
                require_current();
                invoke_archive_checkpoint(checkpoint);
                require_current();
            },
            [&] {
                require_current();
                return true;
            });
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(
            std::string("classic streamed security-reference WIM candidate profile or content refused: ") +
            error.what());
    }
    require_current();
    const auto& references = verified.references;
    const auto& metadata = references.metadata;
    if (verified.source_extent != source.size() ||
        !((verified.codec == classic_wim::Codec::none && verified.logical_chunk == 0U) ||
          ((verified.codec == classic_wim::Codec::xpress || verified.codec == classic_wim::Codec::lzx) &&
           verified.logical_chunk == classic_wim::kClassicStreamChunk)) ||
        metadata.records <= 1U || metadata.records > classic_wim::kStreamedClassicPaths.records ||
        metadata.records - 1U > kMaxArchiveEntries || metadata.directories == 0U ||
        metadata.directories > metadata.records || metadata.files != metadata.records - metadata.directories ||
        metadata.maximum_record_depth > kMaxArchivePathComponents ||
        metadata.retained_path_charge > kMaxArchivePathMetadataBytes ||
        metadata.descriptor_count > metadata.references.size() || metadata.absent > metadata.records ||
        references.data_references != metadata.files || references.unique_data_resources > references.data_references ||
        references.unique_data_resources > classic_wim::kSecurityReferenceDataEntries ||
        verified.data_proofs != references.unique_data_resources ||
        verified.lookup_proofs != verified.data_proofs + 1U ||
        references.unique_logical_bytes > references.expanded_logical_bytes ||
        references.expanded_logical_bytes > classic_wim::kStreamedClassicOutputBytes ||
        verified.decoded_resource_bytes > classic_wim::kStreamedClassicResourceBytes ||
        references.unique_logical_bytes >= verified.decoded_resource_bytes || metadata.table_bytes < 8U ||
        metadata.table_bytes > verified.decoded_resource_bytes - references.unique_logical_bytes) {
        throw ArchiveError("classic streamed security-reference WIM candidate aggregate receipt mismatch");
    }
    std::size_t accounted = metadata.absent;
    std::size_t used = 0U, unused = 0U;
    for (std::size_t i = 0U; i < metadata.references.size(); ++i) {
        const auto count = metadata.references[i];
        if (i >= metadata.descriptor_count) {
            if (count != 0U)
                throw ArchiveError("classic streamed security-reference WIM candidate histogram tail mismatch");
            continue;
        }
        if (count > metadata.records - accounted)
            throw ArchiveError("classic streamed security-reference WIM candidate histogram count mismatch");
        accounted += count;
        if (count == 0U)
            ++unused;
        else
            ++used;
    }
    if (accounted != metadata.records || used != metadata.used || unused != metadata.unused ||
        used + unused != metadata.descriptor_count) {
        throw ArchiveError("classic streamed security-reference WIM candidate histogram closure mismatch");
    }
    require_current();
    return {static_cast<std::uint64_t>(metadata.records - 1U), references.expanded_logical_bytes};
}

// Distinct verification-only aggregate. The parser owns each image's
// descriptor histogram and namespace and joins only counted payload references
// globally. No name, image ordinal, descriptor or restore instruction leaves it.
StreamedClassicSecurityReferenceTotals
read_streamed_classic_multi_image_security_reference_totals(const PinnedSourceFile& source,
                                                            const ProgressCheckpoint& checkpoint) {
    if (source.size() == 0U || source.size() > classic_wim::kStreamedClassicInputBytes) {
        throw ArchiveError("classic streamed multi-image security-reference WIM candidate source extent held");
    }
    const auto require_current = [&source] {
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError(
                "classic streamed multi-image security-reference WIM candidate source path identity changed");
        }
    };
    require_current();
    auto work = std::make_unique<classic_wim::ClassicStreamedInventoryScratch>();
    classic_wim::ClassicStreamedMultiImageSecurityReferenceReceipt verified;
    try {
        verified = classic_wim::verify_classic_streamed_multi_image_security_references(
            source.size(), *work,
            [&source](std::uint64_t offset, std::span<classic_wim::Byte> scratch) {
                return source.exact_read_at(offset, scratch);
            },
            decode_classic_wim_security_reference_chunk,
            [&] {
                require_current();
                invoke_archive_checkpoint(checkpoint);
                require_current();
            },
            [&] {
                require_current();
                return true;
            });
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(
            std::string("classic streamed multi-image security-reference WIM candidate profile or content refused: ") +
            error.what());
    }
    require_current();
    const auto& r = verified;
    if (r.source_extent != source.size() ||
        !((r.codec == classic_wim::Codec::none && r.logical_chunk == 0U && r.chunks == 0U) ||
          ((r.codec == classic_wim::Codec::xpress || r.codec == classic_wim::Codec::lzx) &&
           r.logical_chunk == classic_wim::kClassicStreamChunk)) ||
        r.images < 2U || r.images > classic_wim::kClassicStreamedMultiImageMaximum || r.records < 2U * r.images ||
        r.records > classic_wim::kStreamedClassicPaths.records || r.records - r.images > kMaxArchiveEntries ||
        r.directories < r.images || r.directories > r.records || r.files != r.records - r.directories ||
        r.absent > r.records || r.present_references != r.records - r.absent ||
        r.descriptor_count > r.images * classic_wim::kSecurityPrefixEntries ||
        r.used_descriptors > r.descriptor_count || r.unused_descriptors != r.descriptor_count - r.used_descriptors ||
        r.used_descriptors > r.present_references || r.maximum_record_depth > kMaxArchivePathComponents ||
        r.retained_path_charge > kMaxArchivePathMetadataBytes || r.data_references != r.files ||
        r.unique_data_resources > r.data_references ||
        r.unique_data_resources > classic_wim::kSecurityReferenceDataEntries ||
        (r.unique_data_resources == 0U) != (r.files == 0U) || r.data_proofs != r.unique_data_resources ||
        r.lookup_proofs > classic_wim::kStreamedClassicIngress.entries || r.lookup_proofs < r.images ||
        r.data_proofs != r.lookup_proofs - r.images || r.chunks > classic_wim::kStreamedClassicIngress.total_chunks ||
        r.unique_data_logical_bytes > r.expanded_logical_bytes ||
        r.expanded_logical_bytes > classic_wim::kStreamedClassicOutputBytes ||
        r.decoded_resource_bytes > classic_wim::kStreamedClassicResourceBytes ||
        r.metadata_logical_bytes > r.decoded_resource_bytes ||
        r.unique_data_logical_bytes != r.decoded_resource_bytes - r.metadata_logical_bytes ||
        r.security_table_bytes < 8U * r.images || r.security_table_bytes > r.metadata_logical_bytes) {
        throw ArchiveError("classic streamed multi-image security-reference WIM candidate aggregate receipt mismatch");
    }
    require_current();
    return {static_cast<std::uint64_t>(r.records - r.images), r.expanded_logical_bytes};
}

// Separate aggregate verification. Lookup-prefix ordinals are private and are
// never projected to image-N paths, XML identities, or user-facing members.
struct StreamedClassicMultiTotals {
    std::uint64_t entries{};
    std::uint64_t logical{};
};

StreamedClassicMultiTotals read_streamed_classic_multi_image_totals(const PinnedSourceFile& source,
                                                                    const ProgressCheckpoint& checkpoint) {
    if (source.size() == 0U || source.size() > classic_wim::kStreamedClassicInputBytes) {
        throw ArchiveError("classic streamed multi-image WIM candidate source extent held");
    }
    const auto require_current = [&source] {
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed multi-image WIM candidate source path identity changed");
        }
    };
    require_current();
    auto work = std::make_unique<classic_wim::ClassicStreamedInventoryScratch>();
    classic_wim::ClassicStreamedMultiImageInventory verified;
    try {
        verified = classic_wim::verify_classic_streamed_multi_image_inventory(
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
        throw ArchiveError(std::string("classic streamed multi-image WIM candidate profile or content refused: ") +
                           error.what());
    }
    require_current();
    if (verified.source_extent != source.size() || verified.images.size() < 2U ||
        verified.images.size() > classic_wim::kClassicStreamedMultiImageMaximum ||
        verified.records < verified.images.size() || verified.resources.size() < verified.images.size() ||
        verified.unique_data_resources != verified.resources.size() - verified.images.size() ||
        verified.data_references > verified.records - verified.images.size()) {
        throw ArchiveError("classic streamed multi-image WIM candidate inventory receipt mismatch");
    }

    StreamedClassicMultiTotals totals;
    std::size_t ordinal = 0U, data_references = 0U;
    for (const auto& proof : verified.images) {
        require_current();
        invoke_archive_checkpoint(checkpoint);
        require_current();
        const auto& inventory = proof.inventory;
        ++ordinal;
        if (proof.ordinal != ordinal || inventory.nodes.size() <= 1U || !inventory.nodes.front().directory ||
            !inventory.nodes.front().path.empty()) {
            throw ArchiveError("classic streamed multi-image WIM candidate private image receipt mismatch");
        }
        // Every private image has its own path namespace. Validate the existing
        // maintained product namespace policy without inventing image names.
        std::vector<ArchivePathValidationEntry> validation_entries;
        for (std::size_t i = 1U; i < inventory.nodes.size(); ++i) {
            source.require_held_source_current();
            invoke_archive_checkpoint(checkpoint);
            source.require_held_source_current();
            const auto& row = inventory.nodes[i];
            const auto depth = static_cast<std::uint64_t>(std::ranges::count(row.path, '/')) + 1U;
            if (row.path.empty() || row.depth != depth || depth > kMaxArchivePathComponents ||
                (row.directory && row.file.logical != 0U) || (!row.directory && row.empty_without_resource) ||
                totals.entries >= kMaxArchiveEntries) {
                throw ArchiveError("classic streamed multi-image WIM candidate node geometry mismatch");
            }
            const auto path = wim_detail::normalized_wim_source_path(row.path);
            if (path != row.path) {
                throw SecurityError("classic streamed multi-image WIM candidate normalized inventory mismatch");
            }
            validation_entries.push_back(
                {.path = path, .directory = row.directory, .encoding = ArchivePathEncoding::Utf8});
            ++totals.entries;
            if (!row.directory) {
                if (data_references >= verified.data_references) {
                    throw ArchiveError("classic streamed multi-image WIM candidate reference total mismatch");
                }
                ++data_references;
                totals.logical = wim_detail::checked_add_wim_bytes(totals.logical, row.file.logical);
            }
        }
        require_current();
        invoke_archive_checkpoint(checkpoint);
        validate_archive_path_set(validation_entries);
        invoke_archive_checkpoint(checkpoint);
        require_current();
    }
    if (totals.entries != verified.records - verified.images.size() || data_references != verified.data_references ||
        totals.logical != verified.expanded_output_bytes) {
        throw ArchiveError("classic streamed multi-image WIM candidate inventory total mismatch");
    }
    require_current();
    return totals;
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

// Candidate-only held directory identities. No timestamp comparison: adding
// an ordinary child legitimately changes its parent's directory timestamps.
// The existing no-delete handles do not by themselves prohibit an in-place
// junction conversion, so every callback is followed by held and relative
// path re-admission before path operations. The private synchronous callback
// contract does not claim containment against arbitrary concurrent same-owner
// namespace or mapping mutation.
struct ClassicStageIdentity {
    std::uint64_t volume{};
    std::array<std::uint8_t, 16U> id{};
    bool operator==(const ClassicStageIdentity&) const = default;
};

constexpr DWORD kUnsafeClassicStageAttributes = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE |
                                                FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS |
                                                FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_VIRTUAL;
using ClassicStageHandle = std::unique_ptr<void, decltype(&CloseHandle)>;

ClassicStageHandle own_classic_stage_handle(HANDLE handle) {
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
        throw SecurityError("classic streamed extraction stage handle refused");
    return ClassicStageHandle(handle, &CloseHandle);
}

ClassicStageIdentity classic_stage_identity(HANDLE handle, bool directory, std::uint64_t extent = 0U) {
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    FILE_ID_INFO id{};
    FILE_STANDARD_INFO standard{};
    if (GetFileType(handle) != FILE_TYPE_DISK ||
        GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &attributes, sizeof(attributes)) == 0 ||
        GetFileInformationByHandleEx(handle, FileIdInfo, &id, sizeof(id)) == 0 ||
        GetFileInformationByHandleEx(handle, FileStandardInfo, &standard, sizeof(standard)) == 0 ||
        (attributes.FileAttributes & kUnsafeClassicStageAttributes) != 0U ||
        ((attributes.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) != directory ||
        (standard.Directory != FALSE) != directory || standard.DeletePending != FALSE ||
        (!directory && (standard.NumberOfLinks != 1U || standard.EndOfFile.QuadPart < 0 ||
                        static_cast<std::uint64_t>(standard.EndOfFile.QuadPart) != extent)))
        throw SecurityError("classic streamed extraction stage identity or type refused");
    ClassicStageIdentity result{id.VolumeSerialNumber, {}};
    std::copy_n(id.FileId.Identifier, result.id.size(), result.id.begin());
    if (result.volume == 0U || std::ranges::all_of(result.id, [](auto value) { return value == 0U; }))
        throw SecurityError("classic streamed extraction missing stage identity");
    return result;
}

std::filesystem::path classic_stage_path(const std::filesystem::path& path) {
    return std::filesystem::path(windows_api_path(path));
}

class ClassicStageDirectory {
  public:
    struct Step {
        std::filesystem::path path;
        ClassicStageHandle handle;
        ClassicStageIdentity identity;
    };
    explicit ClassicStageDirectory(const std::filesystem::path& path) : path_(classic_stage_path(path)) {
        const auto regular = windows_regular_path(path_);
        auto current = regular.root_path();
        if (current.empty())
            throw SecurityError("classic streamed extraction stage root refused");
        const auto root = windows_api_path(current);
        constexpr auto access = FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | SYNCHRONIZE;
        append(current, own_classic_stage_handle(CreateFileW(
                            root.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)));
        for (const auto& part : regular.relative_path()) {
            if (part.empty() || part == L".")
                continue;
            if (part == L".." || steps_.size() >= 512U)
                throw SecurityError("classic streamed extraction stage chain bound");
            auto child = own_classic_stage_handle(windows_detail::open_directory_relative(
                steps_.back().handle.get(), part.native(), windows_detail::DirectoryOpenMode::Existing));
            current /= part;
            append(current, std::move(child));
        }
        if (steps_.back().path != path_)
            throw SecurityError("classic streamed extraction stage path mismatch");
    }
    ClassicStageDirectory(const ClassicStageDirectory&) = delete;
    ClassicStageDirectory& operator=(const ClassicStageDirectory&) = delete;
    ClassicStageDirectory(ClassicStageDirectory&&) = default;
    ClassicStageDirectory& operator=(ClassicStageDirectory&&) = default;
    [[nodiscard]] const std::filesystem::path& path() const noexcept {
        return path_;
    }
    [[nodiscard]] HANDLE leaf() const noexcept {
        return steps_.back().handle.get();
    }
    [[nodiscard]] const std::vector<Step>& steps() const noexcept {
        return steps_;
    }
    [[nodiscard]] bool is_prefix_of(const ClassicStageDirectory& other) const {
        if (steps_.size() > other.steps_.size())
            return false;
        for (std::size_t i = 0U; i < steps_.size(); ++i)
            if (steps_[i].path != other.steps_[i].path || steps_[i].identity != other.steps_[i].identity)
                return false;
        return true;
    }
    void require_current() const {
        for (const auto& step : steps_)
            if (classic_stage_identity(step.handle.get(), true) != step.identity)
                throw SecurityError("classic streamed extraction held stage directory changed");
        const ClassicStageDirectory fresh(path_);
        if (steps_.size() != fresh.steps_.size() || !is_prefix_of(fresh))
            throw SecurityError("classic streamed extraction stage directory path changed");
    }

  private:
    void append(const std::filesystem::path& path, ClassicStageHandle handle) {
        const auto identity = classic_stage_identity(handle.get(), true);
        steps_.push_back({classic_stage_path(path), std::move(handle), identity});
    }
    std::filesystem::path path_;
    std::vector<Step> steps_;
};

// A fixed bounded identity ledger, rather than one held ancestor chain per
// member. Only the private stage/image roots and the active path chains stay
// pinned while invoking callbacks. Every previously admitted directory on
// an active path must still be the same object on relative re-admission.
class ClassicStageTree {
  public:
    ClassicStageTree(const std::filesystem::path& stage, std::size_t maximum) : root_(stage), maximum_(maximum) {
        if (maximum_ == 0U || maximum_ > 16384U)
            throw SecurityError("classic streamed extraction stage directory bound");
        root_.require_current();
        const auto image_path = root_.path() / L"image-1";
        auto created = create_child(root_, image_path);
        const auto id = classic_stage_identity(created.get(), true);
        image_ = std::make_unique<ClassicStageDirectory>(image_path);
        if (!root_.is_prefix_of(*image_) || image_->steps().back().identity != id)
            throw SecurityError("classic streamed extraction stage image identity changed");
        known_.emplace(image_->path(), id);
    }
    [[nodiscard]] const std::filesystem::path& stage_path() const noexcept {
        return root_.path();
    }
    [[nodiscard]] const std::filesystem::path& image_path() const noexcept {
        return image_->path();
    }
    [[nodiscard]] std::filesystem::path path_for(const std::string& admitted) const {
        return classic_stage_path(join_normalized_path(image_path(), admitted));
    }
    void require_current() const {
        image_->require_current();
    }
    [[nodiscard]] ClassicStageDirectory pin_known(const std::filesystem::path& path) const {
        ClassicStageDirectory chain(path);
        if (!image_->is_prefix_of(chain))
            throw SecurityError("classic streamed extraction unknown stage directory chain");
        for (std::size_t i = image_->steps().size() - 1U; i < chain.steps().size(); ++i) {
            const auto& step = chain.steps()[i];
            const auto it = known_.find(step.path);
            if (it == known_.end() || it->second != step.identity)
                throw SecurityError("classic streamed extraction replaced stage directory");
        }
        return chain;
    }
    void create_known(const ClassicStageDirectory& parent, const std::filesystem::path& target) {
        if (known_.size() >= maximum_ || target.parent_path() != parent.path() || known_.contains(target))
            throw SecurityError("classic streamed extraction unexpected stage directory creation");
        parent.require_current();
        auto created = create_child(parent, target);
        const auto identity = classic_stage_identity(created.get(), true);
        known_.emplace(target, identity);
        const auto checked = pin_known(target);
        checked.require_current();
    }

  private:
    static ClassicStageHandle create_child(const ClassicStageDirectory& parent, const std::filesystem::path& target) {
        if (classic_stage_path(target.parent_path()) != parent.path())
            throw SecurityError("classic streamed extraction stage child parent refused");
        return own_classic_stage_handle(windows_detail::open_directory_relative(
            parent.leaf(), target.filename().native(), windows_detail::DirectoryOpenMode::CreateNew));
    }
    ClassicStageDirectory root_;
    std::size_t maximum_{};
    std::unique_ptr<ClassicStageDirectory> image_;
    std::map<std::filesystem::path, ClassicStageIdentity> known_;
};

// Candidate-only exclusive, ordinary private payload. The writer never
// truncates or follows an existing name, and all writes use its held handle.
// The checked publication transaction separately verifies the complete
// digest on its own final rename handle; no callback occurs between close
// of this writer and that commit.
class ClassicStageWriter {
  public:
    ClassicStageWriter(const std::filesystem::path& path, std::uint64_t expected)
        : path_(classic_stage_path(path)), expected_(expected), handle_(open_new(path_, expected_)) {
        identity_ = classic_stage_identity(handle_.get(), false, 0U);
        require_current();
    }
    void require_current() const {
        if (!handle_ || classic_stage_identity(handle_.get(), false, written_) != identity_)
            throw SecurityError("classic streamed extraction held private payload changed");
        const auto named = own_classic_stage_handle(
            CreateFileW(path_.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (classic_stage_identity(named.get(), false, written_) != identity_)
            throw SecurityError("classic streamed extraction private payload path changed");
    }
    void append(std::span<const classic_wim::Byte> window) {
        require_current();
        if (window.empty() || window.size() > kCheckedSha256Window || written_ > expected_ ||
            window.size() > expected_ - written_)
            throw ArchiveError("classic streamed extraction private writer bounds");
        DWORD actual = 0U;
        if (WriteFile(handle_.get(), window.data(), static_cast<DWORD>(window.size()), &actual, nullptr) == 0 ||
            actual != static_cast<DWORD>(window.size()))
            throw ArchiveError("classic streamed extraction private write count refused");
        written_ += actual;
        require_current();
    }
    void close() {
        require_current();
        if (written_ != expected_)
            throw ArchiveError("classic streamed extraction private writer incomplete");
        const auto handle = handle_.release();
        if (CloseHandle(handle) == 0)
            throw ArchiveError("classic streamed extraction private writer close refused");
    }

  private:
    static ClassicStageHandle open_new(const std::filesystem::path& path, std::uint64_t expected) {
        if (expected == 0U || expected > classic_wim::kClassicStreamDataMaximum)
            throw ArchiveError("classic streamed extraction private writer extent");
        return own_classic_stage_handle(CreateFileW(path.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                                                    nullptr, CREATE_NEW,
                                                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    }
    std::filesystem::path path_;
    std::uint64_t expected_{};
    std::uint64_t written_{};
    ClassicStageHandle handle_;
    ClassicStageIdentity identity_{};
};

// Distinct fixed-drive admission for the new Unicode extraction profile.
// The earlier ASCII restore and verification-only profiles do not use it.
void require_unicode_extraction_fixed_root(const std::filesystem::path& path) {
    const auto ordinary = windows_regular_path(classic_stage_path(path));
    const auto name = ordinary.root_name().native();
    const auto root = ordinary.root_path();
    const auto spelling = root.native();
    if (name.size() != 2U || name[1U] != L':' ||
        !((name[0U] >= L'A' && name[0U] <= L'Z') || (name[0U] >= L'a' && name[0U] <= L'z')) || spelling.size() != 3U ||
        spelling[2U] != L'\\' || !ordinary.is_absolute() || GetDriveTypeW(root.c_str()) != DRIVE_FIXED)
        throw SecurityError("classic streamed Unicode extraction fixed drive refused");
}

// Closed source-callsite ordinals for a terminal parent-identity refusal.
// The diagnostic reports only depth and equality, never a path or a file ID.
enum class UnicodeStageParentPhase : std::uint8_t {
    ScopeRoot = 0,
    EmptyStage = 1,
    EmptyOutput = 2,
    StageEntryParent = 3,
    StagePrivateParent = 4,
    StageInventoryParent = 5,
    PublishStageParent = 6,
    PublishDestinationParent = 7,
    PublishPlacedDirectory = 8,
    PublishFileParent = 9,
    PublishRepeatParent = 10,
    PublishPrivateParent = 11,
    PublishCommitParent = 12,
    InitialStageImage = 13
};

[[noreturn]] void refuse_unicode_stage_parent_identity(const ClassicStageDirectory& directory,
                                                       const ClassicStageDirectory& output_root,
                                                       UnicodeStageParentPhase phase) {
    const auto& expected = output_root.steps();
    const auto& observed = directory.steps();
    const auto common = std::min(expected.size(), observed.size());
    std::size_t first = common;
    bool same_path = false;
    bool same_identity = false;
    // 0: inconsistent diagnostic; 1: empty; 2: short; 3: first differing
    // step. Equality fields are meaningful only in case 3. No new admission.
    unsigned reason = 0U;
    if (expected.empty() || observed.empty())
        reason = 1U;
    else if (expected.size() > observed.size())
        reason = 2U;
    else {
        for (std::size_t i = 0U; i < common; ++i) {
            const bool path_equal = expected[i].path == observed[i].path;
            const bool identity_equal = expected[i].identity == observed[i].identity;
            if (!path_equal || !identity_equal) {
                reason = 3U;
                first = i;
                same_path = path_equal;
                same_identity = identity_equal;
                break;
            }
        }
    }
    throw SecurityError("classic streamed Unicode extraction output parent identity: phase=" +
                        std::to_string(static_cast<unsigned>(phase)) + " reason=" + std::to_string(reason) +
                        " expected_depth=" + std::to_string(expected.size()) +
                        " observed_depth=" + std::to_string(observed.size()) + " first=" + std::to_string(first) +
                        " path_equal=" + std::to_string(same_path) +
                        " identity_equal=" + std::to_string(same_identity));
}

void require_unicode_stage_directory_current(const ClassicStageDirectory& directory,
                                             const ClassicStageDirectory& output_root, UnicodeStageParentPhase phase) {
    require_unicode_extraction_fixed_root(output_root.path());
    require_unicode_extraction_fixed_root(directory.path());
    output_root.require_current();
    if (&directory != &output_root)
        directory.require_current();
    if (!output_root.is_prefix_of(directory) || directory.steps().empty() || output_root.steps().empty())
        refuse_unicode_stage_parent_identity(directory, output_root, phase);
    const auto volume = output_root.steps().front().identity.volume;
    if (volume == 0U ||
        std::ranges::any_of(directory.steps(), [volume](const auto& step) { return step.identity.volume != volume; }))
        throw SecurityError("classic streamed Unicode extraction stage volume");
}

// Empty-only private writer: CREATE_NEW/no-follow/same-held ordinary file.
// No append or zero-byte write API exists. The C1 checked-empty transaction
// subsequently proves synchronous EOF and its own held digest/rename handle.
class ClassicEmptyStageWriter {
  public:
    explicit ClassicEmptyStageWriter(const std::filesystem::path& path)
        : path_(classic_stage_path(path)), handle_(open_new_empty(path_)) {
        identity_ = classic_stage_identity(handle_.get(), false, 0U);
        basic_ = basic_mark(handle_.get());
        require_current();
    }
    void require_current() const {
        require_unicode_extraction_fixed_root(path_);
        if (!handle_ || classic_stage_identity(handle_.get(), false, 0U) != identity_ ||
            basic_mark(handle_.get()) != basic_)
            throw SecurityError("classic streamed Unicode extraction held empty private payload changed");
        const auto named = own_classic_stage_handle(
            CreateFileW(path_.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (classic_stage_identity(named.get(), false, 0U) != identity_ || basic_mark(named.get()) != basic_)
            throw SecurityError("classic streamed Unicode extraction empty private payload path changed");
    }
    void close() {
        require_current();
        const auto handle = handle_.release();
        if (CloseHandle(handle) == 0)
            throw ArchiveError("classic streamed Unicode extraction empty private writer close refused");
    }

  private:
    struct BasicMark {
        std::int64_t created{}, written{}, changed{};
        DWORD attributes{};
        bool operator==(const BasicMark&) const = default;
    };
    static BasicMark basic_mark(HANDLE handle) {
        FILE_BASIC_INFO info{};
        if (GetFileInformationByHandleEx(handle, FileBasicInfo, &info, sizeof(info)) == 0)
            throw SecurityError("classic streamed Unicode extraction empty private payload metadata");
        return {static_cast<std::int64_t>(info.CreationTime.QuadPart),
                static_cast<std::int64_t>(info.LastWriteTime.QuadPart),
                static_cast<std::int64_t>(info.ChangeTime.QuadPart), info.FileAttributes};
    }
    static ClassicStageHandle open_new_empty(const std::filesystem::path& path) {
        require_unicode_extraction_fixed_root(path);
        return own_classic_stage_handle(CreateFileW(path.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                                                    nullptr, CREATE_NEW,
                                                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    }
    std::filesystem::path path_;
    ClassicStageHandle handle_;
    ClassicStageIdentity identity_{};
    BasicMark basic_{};
};

struct StreamedStageProof {
    std::uint64_t extent{};
    classic_wim::Hash legacy{};
    CheckedSha256Digest strong{};
};

void require_streamed_archive_current(const PinnedSourceFile& source) {
    source.require_held_source_current();
    if (!source.refers_to_same_file(source.path()))
        throw SecurityError("classic streamed extraction archive identity changed");
}

void require_streamed_stage_current(const PinnedSourceFile& source, std::uint64_t extent) {
    source.require_held_source_current();
    if (source.size() != extent || !source.refers_to_same_file(source.path()))
        throw SecurityError("classic streamed extraction staged file identity changed");
}

// The only optional output is the operation's own exclusive private final
// temp. Nothing reaches the final destination until complete legacy and
// strong digests have been checked, followed by checked same-handle commit.
void check_streamed_stage_file(const PinnedSourceFile& archive, const PinnedSourceFile& staged,
                               const StreamedStageProof& expected, const ClassicStageDirectory& stage_parent,
                               const ProgressCheckpoint& checkpoint, ClassicStageWriter* private_output = nullptr,
                               const ClassicStageDirectory* output_parent = nullptr, ProgressState* progress = nullptr,
                               const ProgressCallback* callback = nullptr) {
    if ((private_output == nullptr) != (progress == nullptr) || (progress == nullptr) != (callback == nullptr) ||
        (private_output == nullptr) != (output_parent == nullptr) || expected.extent == 0U ||
        expected.extent > classic_wim::kClassicStreamDataMaximum)
        throw ArchiveError("classic streamed extraction staged read profile");
    classic_wim::LegacySha1Stream legacy(expected.extent);
    CheckedSha256Stream strong(expected.extent);
    std::array<classic_wim::Byte, kCheckedSha256Window> buffer{};
    const auto repeat = [&] {
        require_streamed_archive_current(archive);
        stage_parent.require_current();
        require_streamed_stage_current(staged, expected.extent);
        if (private_output != nullptr) {
            output_parent->require_current();
            private_output->require_current();
        }
    };
    repeat();
    for (std::uint64_t copied = 0U; copied < expected.extent;) {
        repeat();
        if (progress != nullptr)
            publish_progress(*progress, *callback);
        else
            invoke_archive_checkpoint(checkpoint);
        repeat();
        const auto count =
            static_cast<std::size_t>((std::min)(expected.extent - copied, static_cast<std::uint64_t>(buffer.size())));
        const auto window = std::span(buffer).first(count);
        if (staged.exact_read_at(copied, window) != count)
            throw ArchiveError("classic streamed extraction staged read count");
        repeat();
        legacy.append(classic_wim::View(window));
        strong.append(std::as_bytes(window));
        if (private_output != nullptr) {
            private_output->append(window);
            progress->add_bytes(count);
        }
        copied += count;
    }
    repeat();
    const auto actual_legacy = legacy.finish();
    const auto actual_strong = strong.finish();
    repeat();
    if (actual_legacy != expected.legacy || actual_strong != expected.strong)
        throw SecurityError("classic streamed extraction staged digest mismatch");
}

void check_streamed_stage_roster(const PinnedSourceFile& archive, const WimMetadata& metadata,
                                 const ClassicStageTree& tree, const ProgressCheckpoint& checkpoint) {
    tree.require_current();
    const auto& image_stage = tree.image_path();
    std::size_t stage_children = 0U;
    for (const auto& child : std::filesystem::directory_iterator(tree.stage_path())) {
        tree.require_current();
        if (++stage_children != 1U || classic_stage_path(child.path()) != image_stage)
            throw SecurityError("classic streamed extraction unexpected stage child");
        const auto image = tree.pin_known(child.path());
        image.require_current();
    }
    if (stage_children != 1U)
        throw SecurityError("classic streamed extraction missing stage image");
    std::map<std::filesystem::path, bool> expected;
    for (const auto& entry : metadata.entries) {
        const auto relative = join_normalized_path(std::filesystem::path{}, entry.source_path);
        if (!expected.emplace(relative, entry.directory).second)
            throw SecurityError("classic streamed extraction duplicate stage role");
    }
    std::vector<std::filesystem::path> pending{image_stage};
    std::size_t seen = 0U;
    while (!pending.empty()) {
        const auto directory = std::move(pending.back());
        pending.pop_back();
        const auto parent = tree.pin_known(directory);
        require_streamed_archive_current(archive);
        parent.require_current();
        invoke_archive_checkpoint(checkpoint);
        require_streamed_archive_current(archive);
        parent.require_current();
        for (const auto& child : std::filesystem::directory_iterator(parent.path())) {
            require_streamed_archive_current(archive);
            parent.require_current();
            invoke_archive_checkpoint(checkpoint);
            require_streamed_archive_current(archive);
            parent.require_current();
            if (++seen > metadata.entries.size())
                throw SecurityError("classic streamed extraction extra stage role");
            auto relative = classic_stage_path(child.path()).lexically_relative(image_stage);
            relative.make_preferred();
            const auto admitted = expected.find(relative);
            if (admitted == expected.end())
                throw SecurityError("classic streamed extraction foreign stage role");
            const auto object = inspect_path_object(child.path());
            if ((admitted->second && object != PathObject::Directory) ||
                (!admitted->second && object != PathObject::File))
                throw SecurityError("classic streamed extraction stage role type");
            if (admitted->second) {
                const auto admitted_child = tree.pin_known(child.path());
                admitted_child.require_current();
                pending.push_back(admitted_child.path());
            }
            expected.erase(admitted);
        }
    }
    tree.require_current();
    if (!expected.empty() || seen != metadata.entries.size())
        throw SecurityError("classic streamed extraction incomplete stage roster");
}

std::vector<std::optional<StreamedStageProof>>
stage_streamed_classic_files(const PinnedSourceFile& archive, const StreamedClassicSession& session,
                             const std::vector<classic_wim::ClassicStreamedDataBinding>& bindings,
                             ClassicStageTree& tree, const ProgressCheckpoint& checkpoint) {
    std::vector<std::optional<StreamedStageProof>> proofs(session.metadata.entries.size());
    auto work = std::make_unique<classic_wim::ClassicResourceScratch>();
    std::size_t binding_index = 0U;
    std::uint64_t expanded = 0U;
    for (std::size_t i = 0U; i < session.metadata.entries.size(); ++i) {
        const auto& entry = session.metadata.entries[i];
        const auto target = tree.path_for(entry.source_path);
        const auto parent = tree.pin_known(target.parent_path());
        require_streamed_archive_current(archive);
        parent.require_current();
        invoke_archive_checkpoint(checkpoint);
        require_streamed_archive_current(archive);
        parent.require_current();
        if (entry.directory) {
            tree.create_known(parent, target);
            continue;
        }
        if (binding_index >= bindings.size() || bindings[binding_index].node_index != i + 1U ||
            expanded > session.metadata.total_file_bytes || entry.size > session.metadata.total_file_bytes - expanded)
            throw ArchiveError("classic streamed extraction staged binding extent");
        // Verify exactly one data resource again before reserving any
        // new private payload path visible to a callback.
        std::optional<classic_wim::ClassicVerifiedData> data;
        try {
            data = classic_wim::collect_classic_streamed_bound_data(
                session.verified, bindings[binding_index], *work,
                [&archive](std::uint64_t offset, std::span<classic_wim::Byte> window) {
                    return archive.exact_read_at(offset, window);
                },
                decode_classic_wim_chunk,
                [&] {
                    require_streamed_archive_current(archive);
                    parent.require_current();
                    invoke_archive_checkpoint(checkpoint);
                    require_streamed_archive_current(archive);
                    parent.require_current();
                },
                [&] {
                    require_streamed_archive_current(archive);
                    parent.require_current();
                    return true;
                });
        } catch (const classic_wim::Refusal& error) {
            throw ArchiveError(std::string("classic streamed extraction second resource refused: ") + error.what());
        }
        if (!data.has_value() || data->body.size() != entry.size)
            throw ArchiveError("classic streamed extraction staged data extent");
        proofs[i] = StreamedStageProof{entry.size, data->receipt.digest,
                                       checked_sha256_bytes(std::as_bytes(std::span(data->body)))};
        require_streamed_archive_current(archive);
        parent.require_current();
        FilePublishTransaction transaction(target);
        {
            const ClassicStageDirectory temporary(transaction.staging_path().parent_path());
            if (!parent.is_prefix_of(temporary) || temporary.path().parent_path() != parent.path())
                throw SecurityError("classic streamed extraction private stage parent changed");
            temporary.require_current();
            ClassicStageWriter output(transaction.staging_path(), entry.size);
            for (std::size_t copied = 0U; copied < data->body.size();) {
                require_streamed_archive_current(archive);
                parent.require_current();
                temporary.require_current();
                output.require_current();
                invoke_archive_checkpoint(checkpoint);
                require_streamed_archive_current(archive);
                parent.require_current();
                temporary.require_current();
                output.require_current();
                const auto count = (std::min)(data->body.size() - copied, kCheckedSha256Window);
                output.append(std::span(data->body).subspan(copied, count));
                copied += count;
            }
            temporary.require_current();
            output.close();
            temporary.require_current();
        }  // Release only the additional temp chain; the reservation still owns its locks.
        data.reset();
        require_streamed_archive_current(archive);
        parent.require_current();
        transaction.commit_checked_sha256(false, {}, proofs[i]->extent, proofs[i]->strong);
        expanded += entry.size;
        ++binding_index;
    }
    if (binding_index != bindings.size() || expanded != session.metadata.total_file_bytes)
        throw ArchiveError("classic streamed extraction staged whole charge");
    check_streamed_stage_roster(archive, session.metadata, tree, checkpoint);
    // Independent entire-stage readback before the first destination file.
    for (std::size_t i = 0U; i < session.metadata.entries.size(); ++i) {
        const auto& entry = session.metadata.entries[i];
        if (entry.directory) {
            if (proofs[i].has_value())
                throw ArchiveError("classic streamed extraction directory proof mismatch");
            continue;
        }
        if (!proofs[i].has_value() || proofs[i]->extent != entry.size)
            throw ArchiveError("classic streamed extraction absent or mismatched stage proof");
        const auto path = tree.path_for(entry.source_path);
        const auto parent = tree.pin_known(path.parent_path());
        parent.require_current();
        const auto staged = pin_source_file(path);
        check_streamed_stage_file(archive, staged, *proofs[i], parent, checkpoint);
    }
    check_streamed_stage_roster(archive, session.metadata, tree, checkpoint);
    require_streamed_archive_current(archive);
    return proofs;
}

void publish_streamed_classic_files(const PinnedSourceFile& archive, const WimMetadata& metadata,
                                    const std::vector<std::optional<StreamedStageProof>>& proofs,
                                    const ClassicStageTree& tree, const ExtractionDestination& output,
                                    const ProgressCheckpoint& checkpoint, const ProgressCallback& progress_callback) {
    if (proofs.size() != metadata.entries.size())
        throw ArchiveError("classic streamed extraction publication proof shape");
    ProgressState progress;
    progress.start(OperationKind::Extract, metadata.total_file_bytes, metadata.entries.size());
    for (std::size_t i = 0U; i < metadata.entries.size(); ++i) {
        const auto& entry = metadata.entries[i];
        const auto staged_path = tree.path_for(entry.source_path);
        const auto stage_parent = tree.pin_known(entry.directory ? staged_path : staged_path.parent_path());
        require_streamed_archive_current(archive);
        stage_parent.require_current();
        progress.set_current(entry.output_path);
        publish_progress(progress, progress_callback);
        require_streamed_archive_current(archive);
        stage_parent.require_current();
        const auto target = safe_join_archive_path(output.directory, entry.output_path, ArchivePathEncoding::Utf8);
        if (entry.directory) {
            if (proofs[i].has_value())
                throw ArchiveError("classic streamed extraction directory publication proof");
            create_verified_directories(target);
        } else {
            if (!proofs[i].has_value() || proofs[i]->extent != entry.size)
                throw ArchiveError("classic streamed extraction file publication proof");
            if (archive.refers_to_same_file(target))
                throw SecurityError("classic streamed extraction target is source archive");
            const auto staged = pin_source_file(staged_path);
            FilePublishTransaction transaction(target);
            {
                const ClassicStageDirectory temporary(transaction.staging_path().parent_path());
                if (temporary.path().parent_path() != classic_stage_path(target.parent_path()))
                    throw SecurityError("classic streamed extraction private final parent changed");
                temporary.require_current();
                ClassicStageWriter private_output(transaction.staging_path(), entry.size);
                check_streamed_stage_file(archive, staged, *proofs[i], stage_parent, checkpoint, &private_output,
                                          &temporary, &progress, &progress_callback);
                publish_progress(progress, progress_callback);
                require_streamed_archive_current(archive);
                stage_parent.require_current();
                require_streamed_stage_current(staged, proofs[i]->extent);
                temporary.require_current();
                private_output.require_current();
                private_output.close();
                temporary.require_current();
            }  // The reservation retains its own temp and final-parent locks.
            require_streamed_archive_current(archive);
            stage_parent.require_current();
            require_streamed_stage_current(staged, proofs[i]->extent);
            transaction.commit_checked_sha256(output.overwrite, entry.modified, proofs[i]->extent, proofs[i]->strong);
        }
        progress.finish_entry();
        publish_progress(progress, progress_callback);
        require_streamed_archive_current(archive);
        stage_parent.require_current();
    }
}

// Distinct Unicode proof: a real lookup resource retains its complete
// nonempty SHA-1/SHA-256 proof; absent-empty retains only the checked empty
// content SHA-256. The WIM zero sentinel is never a content digest.
struct StreamedUnicodeStageProof {
    classic_wim::ClassicStreamedUnicodeDataKind kind{classic_wim::ClassicStreamedUnicodeDataKind::AbsentEmpty};
    std::optional<StreamedStageProof> resource;
    std::optional<CheckedSha256Digest> empty_strong;
};

[[nodiscard]] bool streamed_unicode_empty(const StreamedUnicodeStageProof& proof, std::uint64_t extent) {
    using Kind = classic_wim::ClassicStreamedUnicodeDataKind;
    if (proof.kind == Kind::AbsentEmpty && extent == 0U && !proof.resource.has_value() &&
        proof.empty_strong.has_value())
        return true;
    if (proof.kind == Kind::Resource && extent != 0U && extent <= classic_wim::kClassicStreamDataMaximum &&
        proof.resource.has_value() && proof.resource->extent == extent && !proof.empty_strong.has_value())
        return false;
    throw ArchiveError("classic streamed Unicode extraction staged proof shape");
}

void require_streamed_unicode_scope(const PinnedSourceFile& archive, const ClassicStageDirectory& output_root) {
    require_unicode_extraction_fixed_root(archive.path());
    require_streamed_archive_current(archive);
    require_unicode_stage_directory_current(output_root, output_root, UnicodeStageParentPhase::ScopeRoot);
}

void require_streamed_unicode_staged(const PinnedSourceFile& staged, const StreamedUnicodeStageProof& proof,
                                     std::uint64_t extent) {
    require_unicode_extraction_fixed_root(staged.path());
    require_streamed_stage_current(staged, extent);
    if (streamed_unicode_empty(proof, extent))
        staged.require_held_empty_eof();
}

// No resource read, decoder, zero-byte read/write or progress byte charge for
// absent empty. The independently admitted C1 primitive proves positive-byte
// synchronous EOF on the exact held file, including its parent chain. The
// empty strong digest is a separate known CNG retirement.
void check_streamed_unicode_empty_file(const PinnedSourceFile& archive, const PinnedSourceFile& staged,
                                       const StreamedUnicodeStageProof& expected,
                                       const ClassicStageDirectory& stage_parent,
                                       const ClassicStageDirectory& output_root, const ProgressCheckpoint& checkpoint,
                                       ClassicEmptyStageWriter* private_output = nullptr,
                                       const ClassicStageDirectory* output_parent = nullptr,
                                       ProgressState* progress = nullptr, const ProgressCallback* callback = nullptr) {
    if (!streamed_unicode_empty(expected, 0U) || (private_output == nullptr) != (progress == nullptr) ||
        (progress == nullptr) != (callback == nullptr) || (private_output == nullptr) != (output_parent == nullptr))
        throw ArchiveError("classic streamed Unicode extraction empty stage profile");
    const auto repeat = [&] {
        require_streamed_unicode_scope(archive, output_root);
        require_unicode_stage_directory_current(stage_parent, output_root, UnicodeStageParentPhase::EmptyStage);
        require_streamed_unicode_staged(staged, expected, 0U);
        if (private_output != nullptr) {
            require_unicode_stage_directory_current(*output_parent, output_root, UnicodeStageParentPhase::EmptyOutput);
            private_output->require_current();
        }
    };
    repeat();
    if (progress != nullptr)
        publish_progress(*progress, *callback);
    else
        invoke_archive_checkpoint(checkpoint);
    repeat();
    const auto actual = checked_empty_sha256();
    repeat();
    if (actual != *expected.empty_strong)
        throw SecurityError("classic streamed Unicode extraction empty staged digest mismatch");
}

struct StreamedUnicodeStagedPayload {
    StreamedUnicodeStageProof proof;
    std::optional<classic_wim::ClassicVerifiedData> data;
};

template <typename ValidateEntry, typename BindingIndexCurrent, typename CapturePayload>
std::vector<std::optional<StreamedUnicodeStageProof>> stage_streamed_unicode_files_shared(
    const PinnedSourceFile& archive, const WimMetadata& metadata, std::size_t binding_count, ClassicStageTree& tree,
    const ClassicStageDirectory& output_root, const ProgressCheckpoint& checkpoint, const ValidateEntry& validate_entry,
    const BindingIndexCurrent& binding_index_current, const CapturePayload& capture_payload) {
    std::vector<std::optional<StreamedUnicodeStageProof>> proofs(metadata.entries.size());
    auto work = std::make_unique<classic_wim::ClassicResourceScratch>();
    const ProgressCheckpoint root_checkpoint = [&] {
        require_streamed_unicode_scope(archive, output_root);
        invoke_archive_checkpoint(checkpoint);
        require_streamed_unicode_scope(archive, output_root);
    };
    std::size_t binding_index = 0U;
    std::uint64_t expanded = 0U;
    for (std::size_t i = 0U; i < metadata.entries.size(); ++i) {
        const auto& entry = metadata.entries[i];
        validate_entry(i, entry);
        const auto target = tree.path_for(entry.source_path);
        const auto parent = tree.pin_known(target.parent_path());
        const auto repeat_parent = [&] {
            validate_entry(i, entry);
            require_streamed_unicode_scope(archive, output_root);
            require_unicode_stage_directory_current(parent, output_root, UnicodeStageParentPhase::StageEntryParent);
        };
        repeat_parent();
        invoke_archive_checkpoint(root_checkpoint);
        repeat_parent();
        if (entry.directory) {
            tree.create_known(parent, target);
            continue;
        }
        if (binding_index >= binding_count || !binding_index_current(i, binding_index) ||
            expanded > metadata.total_file_bytes || entry.size > metadata.total_file_bytes - expanded)
            throw ArchiveError("classic streamed Unicode extraction staged binding extent");
        auto payload = capture_payload(i, binding_index, entry, *work, repeat_parent, root_checkpoint);
        auto& proof = payload.proof;
        auto& data = payload.data;
        const bool empty = streamed_unicode_empty(proof, entry.size);
        if (empty == data.has_value())
            throw ArchiveError("classic streamed Unicode extraction private body shape");
        // Full selected resource proof (or exact absent metadata, not a
        // fabricated zero resource) precedes any private reservation.
        repeat_parent();
        FilePublishTransaction transaction(target);
        {
            const ClassicStageDirectory temporary(transaction.staging_path().parent_path());
            if (!parent.is_prefix_of(temporary) || temporary.path().parent_path() != parent.path())
                throw SecurityError("classic streamed Unicode extraction private stage parent changed");
            const auto repeat_temp = [&] {
                repeat_parent();
                require_unicode_stage_directory_current(temporary, output_root,
                                                        UnicodeStageParentPhase::StagePrivateParent);
            };
            repeat_temp();
            if (empty) {
                ClassicEmptyStageWriter output(transaction.staging_path());
                // A real synchronous callback while the exclusive empty
                // private file is held; no unseen reserved/unopened alias.
                repeat_temp();
                output.require_current();
                invoke_archive_checkpoint(root_checkpoint);
                repeat_temp();
                output.require_current();
                output.close();
            } else {
                ClassicStageWriter output(transaction.staging_path(), entry.size);
                for (std::size_t copied = 0U; copied < data->body.size();) {
                    repeat_temp();
                    output.require_current();
                    invoke_archive_checkpoint(root_checkpoint);
                    repeat_temp();
                    output.require_current();
                    const auto count = (std::min)(data->body.size() - copied, kCheckedSha256Window);
                    output.append(std::span(data->body).subspan(copied, count));
                    copied += count;
                }
                repeat_temp();
                output.require_current();
                output.close();
            }
            repeat_temp();
        }  // Reservation retains its own pinned temporary and target parents.
        data.reset();
        repeat_parent();
        if (empty)
            transaction.commit_checked_empty_sha256(false, {}, *proof.empty_strong);
        else
            transaction.commit_checked_sha256(false, {}, proof.resource->extent, proof.resource->strong);
        proofs[i] = proof;
        expanded += entry.size;
        ++binding_index;
    }
    if (binding_index != binding_count || expanded != metadata.total_file_bytes)
        throw ArchiveError("classic streamed Unicode extraction staged whole charge");
    check_streamed_stage_roster(archive, metadata, tree, root_checkpoint);
    // Whole private roster and every regular payload checked independently
    // before the first destination file; later each file is rechecked on its
    // held source and its private final temp before that file's publication.
    for (std::size_t i = 0U; i < metadata.entries.size(); ++i) {
        const auto& entry = metadata.entries[i];
        validate_entry(i, entry);
        if (entry.directory) {
            if (proofs[i].has_value())
                throw ArchiveError("classic streamed Unicode extraction directory proof mismatch");
            continue;
        }
        if (!proofs[i].has_value())
            throw ArchiveError("classic streamed Unicode extraction missing stage proof");
        const auto& proof = *proofs[i];
        const auto empty = streamed_unicode_empty(proof, entry.size);
        const auto path = tree.path_for(entry.source_path);
        const auto parent = tree.pin_known(path.parent_path());
        require_streamed_unicode_scope(archive, output_root);
        require_unicode_stage_directory_current(parent, output_root, UnicodeStageParentPhase::StageInventoryParent);
        require_unicode_extraction_fixed_root(path);
        const auto staged = pin_source_file(path);
        if (empty)
            check_streamed_unicode_empty_file(archive, staged, proof, parent, output_root, root_checkpoint);
        else
            check_streamed_stage_file(archive, staged, *proof.resource, parent, root_checkpoint);
    }
    check_streamed_stage_roster(archive, metadata, tree, root_checkpoint);
    require_streamed_unicode_scope(archive, output_root);
    return proofs;
}

std::vector<std::optional<StreamedUnicodeStageProof>>
stage_streamed_unicode_files(const PinnedSourceFile& archive, const StreamedClassicSession& session,
                             const std::vector<classic_wim::ClassicStreamedUnicodeDataBinding>& bindings,
                             ClassicStageTree& tree, const ClassicStageDirectory& output_root,
                             const ProgressCheckpoint& checkpoint) {
    using Kind = classic_wim::ClassicStreamedUnicodeDataKind;
    const auto validate_entry = [](std::size_t, const WimEntry&) {};
    const auto binding_index_current = [&](std::size_t i, std::size_t binding_index) {
        return bindings[binding_index].node_index == i + 1U;
    };
    const auto capture_payload = [&](std::size_t, std::size_t binding_index, const WimEntry& entry,
                                     classic_wim::ClassicResourceScratch& work, const auto& repeat_parent,
                                     const ProgressCheckpoint& root_checkpoint) {
        const auto& binding = bindings[binding_index];
        StreamedUnicodeStageProof proof;
        proof.kind = binding.kind;
        std::optional<classic_wim::ClassicVerifiedData> data;
        try {
            if (binding.kind == Kind::AbsentEmpty) {
                classic_wim::require_classic_streamed_unicode_empty_binding(session.verified, binding);
                if (entry.size != 0U)
                    throw ArchiveError("classic streamed Unicode extraction nonzero absent extent");
                proof.empty_strong = checked_empty_sha256();
            } else if (binding.kind == Kind::Resource) {
                data = classic_wim::collect_classic_streamed_unicode_bound_data(
                    session.verified, binding, work,
                    [&archive](std::uint64_t offset, std::span<classic_wim::Byte> window) {
                        return archive.exact_read_at(offset, window);
                    },
                    decode_classic_wim_chunk,
                    [&] {
                        repeat_parent();
                        invoke_archive_checkpoint(root_checkpoint);
                        repeat_parent();
                    },
                    [&] {
                        repeat_parent();
                        return true;
                    });
                if (!data.has_value() || data->body.empty() || data->body.size() != entry.size)
                    throw ArchiveError("classic streamed Unicode extraction staged data extent");
                proof.resource = StreamedStageProof{entry.size, data->receipt.digest,
                                                    checked_sha256_bytes(std::as_bytes(std::span(data->body)))};
            } else {
                throw ArchiveError("classic streamed Unicode extraction unknown binding kind");
            }
        } catch (const classic_wim::Refusal& error) {
            throw ArchiveError(std::string("classic streamed Unicode extraction second resource refused: ") +
                               error.what());
        }
        return StreamedUnicodeStagedPayload{std::move(proof), std::move(data)};
    };
    return stage_streamed_unicode_files_shared(archive, session.metadata, bindings.size(), tree, output_root,
                                               checkpoint, validate_entry, binding_index_current, capture_payload);
}

std::vector<std::optional<StreamedUnicodeStageProof>> stage_streamed_ordinary_attribute_payload_files(
    const PinnedSourceFile& archive, const StreamedOrdinaryAttributePayloadSession& session, ClassicStageTree& tree,
    const ClassicStageDirectory& output_root, const ProgressCheckpoint& checkpoint) {
    using Kind = classic_wim::ClassicOrdinaryAttributePayloadKind;
    using StageKind = classic_wim::ClassicStreamedUnicodeDataKind;
    const auto validate_entry = [&](std::size_t i, const WimEntry& entry) {
        require_ordinary_attribute_payload_entry(session, i, entry);
    };
    const auto binding_index_current = [&](std::size_t i, std::size_t) {
        return i + 1U < session.bindings.size() && session.bindings[i + 1U].node_index == i + 1U &&
               session.bindings[i + 1U].kind != Kind::Directory;
    };
    const auto capture_payload = [&](std::size_t i, std::size_t, const WimEntry& entry,
                                     classic_wim::ClassicResourceScratch& work, const auto& repeat_parent,
                                     const ProgressCheckpoint& root_checkpoint) {
        validate_entry(i, entry);
        const auto& binding = session.bindings[i + 1U];
        StreamedUnicodeStageProof proof;
        std::optional<classic_wim::ClassicVerifiedData> data;
        try {
            if (binding.kind == Kind::AbsentEmpty) {
                if (entry.size != 0U)
                    throw ArchiveError("classic streamed ordinary-attribute payload nonzero absent extent");
                proof.kind = StageKind::AbsentEmpty;
                proof.empty_strong = checked_empty_sha256();
            } else if (binding.kind == Kind::Resource) {
                proof.kind = StageKind::Resource;
                data = classic_wim::collect_classic_ordinary_attribute_bound_data(
                    session.verified, binding, i + 1U, work,
                    [&archive](std::uint64_t offset, std::span<classic_wim::Byte> window) {
                        return archive.exact_read_at(offset, window);
                    },
                    decode_classic_wim_chunk,
                    [&] {
                        repeat_parent();
                        invoke_archive_checkpoint(root_checkpoint);
                        repeat_parent();
                    },
                    [&] {
                        repeat_parent();
                        return true;
                    });
                if (!data.has_value() || data->body.empty() || data->body.size() != entry.size)
                    throw ArchiveError("classic streamed ordinary-attribute payload staged data extent");
                proof.resource = StreamedStageProof{entry.size, data->receipt.digest,
                                                    checked_sha256_bytes(std::as_bytes(std::span(data->body)))};
            } else {
                throw ArchiveError("classic streamed ordinary-attribute payload unknown file binding kind");
            }
        } catch (const classic_wim::Refusal& error) {
            throw ArchiveError(std::string("classic streamed ordinary-attribute payload second resource refused: ") +
                               error.what());
        }
        validate_entry(i, entry);
        return StreamedUnicodeStagedPayload{std::move(proof), std::move(data)};
    };
    require_ordinary_attribute_payload_session(archive, session);
    return stage_streamed_unicode_files_shared(archive, session.metadata, session.file_count, tree, output_root,
                                               checkpoint, validate_entry, binding_index_current, capture_payload);
}

// The canonical containment validator and the held output root can spell
// an ordinary Windows ancestor differently (for example a normalized name).
// Canonical spelling is never a publication path: both parent chains remain
// held and must identify the same object at every exact depth.
void require_unicode_validation_parent_current(const ClassicStageDirectory& validated,
                                               const ClassicStageDirectory& lexical) {
    require_unicode_extraction_fixed_root(validated.path());
    require_unicode_extraction_fixed_root(lexical.path());
    validated.require_current();
    lexical.require_current();
    const auto& expected = lexical.steps();
    const auto& observed = validated.steps();
    if (expected.empty() || expected.size() != observed.size())
        throw SecurityError("classic streamed Unicode extraction validation parent depth");
    for (std::size_t index = 0U; index < expected.size(); ++index) {
        if (expected[index].identity != observed[index].identity)
            throw SecurityError("classic streamed Unicode extraction validation parent identity");
    }
}

template <typename ValidateEntry>
void publish_streamed_unicode_files(const PinnedSourceFile& archive, const WimMetadata& metadata,
                                    const std::vector<std::optional<StreamedUnicodeStageProof>>& proofs,
                                    const ClassicStageTree& tree, const ClassicStageDirectory& output_root,
                                    const ExtractionDestination& output, const ProgressCheckpoint& checkpoint,
                                    const ProgressCallback& progress_callback, const ValidateEntry& validate_entry) {
    if (proofs.size() != metadata.entries.size())
        throw ArchiveError("classic streamed Unicode extraction publication proof shape");
    ProgressState progress;
    progress.start(OperationKind::Extract, metadata.total_file_bytes, metadata.entries.size());
    const ProgressCheckpoint root_checkpoint = [&] {
        require_streamed_unicode_scope(archive, output_root);
        invoke_archive_checkpoint(checkpoint);
        require_streamed_unicode_scope(archive, output_root);
    };
    for (std::size_t i = 0U; i < metadata.entries.size(); ++i) {
        const auto& entry = metadata.entries[i];
        validate_entry(i, entry);
        const auto staged_path = tree.path_for(entry.source_path);
        const auto stage_parent = tree.pin_known(entry.directory ? staged_path : staged_path.parent_path());
        const auto repeat_source = [&] {
            validate_entry(i, entry);
            validate_extraction_destination(output);
            require_streamed_unicode_scope(archive, output_root);
            require_unicode_stage_directory_current(stage_parent, output_root,
                                                    UnicodeStageParentPhase::PublishStageParent);
        };
        const ProgressCallback guarded_progress = [&](const ProgressSnapshot& snapshot) {
            repeat_source();
            if (progress_callback)
                progress_callback(snapshot);
            repeat_source();
        };
        repeat_source();
        progress.set_current(entry.output_path);
        publish_progress(progress, guarded_progress);
        repeat_source();
        const auto validated = safe_join_archive_path(output_root.path(), entry.output_path, ArchivePathEncoding::Utf8);
        const auto admitted = normalize_archive_path_key(entry.output_path);
        const auto relative = std::filesystem::path(std::u8string(admitted.begin(), admitted.end()));
        const auto target = classic_stage_path(join_normalized_path(output_root.path(), admitted));
        require_unicode_extraction_fixed_root(target);
        require_unicode_extraction_fixed_root(validated);
        if (relative.filename().empty() || relative.filename() != target.filename() ||
            relative.filename() != validated.filename())
            throw SecurityError("classic streamed Unicode extraction validation filename");
        const ClassicStageDirectory final_parent(target.parent_path());
        const ClassicStageDirectory validation_parent(validated.parent_path());
        const auto repeat_parent_pair = [&](UnicodeStageParentPhase phase) {
            require_unicode_stage_directory_current(final_parent, output_root, phase);
            require_unicode_validation_parent_current(validation_parent, final_parent);
        };
        repeat_parent_pair(UnicodeStageParentPhase::PublishDestinationParent);
        if (entry.directory) {
            if (proofs[i].has_value())
                throw ArchiveError("classic streamed Unicode extraction directory publication proof");
            create_verified_directories(target);
            const ClassicStageDirectory placed(target);
            require_unicode_stage_directory_current(placed, output_root,
                                                    UnicodeStageParentPhase::PublishPlacedDirectory);
            repeat_parent_pair(UnicodeStageParentPhase::PublishDestinationParent);
        } else {
            if (!proofs[i].has_value())
                throw ArchiveError("classic streamed Unicode extraction file publication proof");
            const auto& proof = *proofs[i];
            const bool empty = streamed_unicode_empty(proof, entry.size);
            if (archive.refers_to_same_file(target))
                throw SecurityError("classic streamed Unicode extraction target is source archive");
            require_unicode_extraction_fixed_root(staged_path);
            const auto staged = pin_source_file(staged_path);
            require_streamed_unicode_staged(staged, proof, entry.size);
            repeat_parent_pair(UnicodeStageParentPhase::PublishFileParent);
            FilePublishTransaction transaction(target);
            {
                const ClassicStageDirectory temporary(transaction.staging_path().parent_path());
                if (!final_parent.is_prefix_of(temporary) || temporary.path().parent_path() != final_parent.path())
                    throw SecurityError("classic streamed Unicode extraction private final parent changed");
                const auto repeat_final = [&] {
                    repeat_source();
                    repeat_parent_pair(UnicodeStageParentPhase::PublishRepeatParent);
                    require_unicode_stage_directory_current(temporary, output_root,
                                                            UnicodeStageParentPhase::PublishPrivateParent);
                    require_streamed_unicode_staged(staged, proof, entry.size);
                };
                const ProgressCallback final_progress = [&](const ProgressSnapshot& snapshot) {
                    repeat_final();
                    guarded_progress(snapshot);
                    repeat_final();
                };
                repeat_final();
                if (empty) {
                    ClassicEmptyStageWriter private_output(transaction.staging_path());
                    check_streamed_unicode_empty_file(archive, staged, proof, stage_parent, output_root,
                                                      root_checkpoint, &private_output, &temporary, &progress,
                                                      &final_progress);
                    publish_progress(progress, final_progress);
                    repeat_final();
                    private_output.require_current();
                    private_output.close();
                } else {
                    ClassicStageWriter private_output(transaction.staging_path(), entry.size);
                    check_streamed_stage_file(archive, staged, *proof.resource, stage_parent, root_checkpoint,
                                              &private_output, &temporary, &progress, &final_progress);
                    publish_progress(progress, final_progress);
                    repeat_final();
                    private_output.require_current();
                    private_output.close();
                }
                repeat_final();
            }  // Reservation and both parent chains remain held, no callback.
            repeat_source();
            repeat_parent_pair(UnicodeStageParentPhase::PublishCommitParent);
            require_streamed_unicode_staged(staged, proof, entry.size);
            if (empty)
                transaction.commit_checked_empty_sha256(output.overwrite, entry.modified, *proof.empty_strong);
            else
                transaction.commit_checked_sha256(output.overwrite, entry.modified, proof.resource->extent,
                                                  proof.resource->strong);
        }
        // Every regular file, even an empty one, completes exactly one
        // entry. Only actual nonempty captured windows add progress bytes.
        progress.finish_entry();
        publish_progress(progress, guarded_progress);
        repeat_source();
        repeat_parent_pair(UnicodeStageParentPhase::PublishDestinationParent);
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
    wim_detail::validate_wim_materialization_paths(metadata, validation_checkpoint);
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

#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
OperationStats publish_streamed_classic_restore(const PinnedSourceFile& archive_source,
                                                const ExtractionDestination& output,
                                                const StreamedClassicSession& session,
                                                std::chrono::steady_clock::time_point started,
                                                const ProgressCheckpoint& validation_checkpoint,
                                                const ProgressCallback& progress_callback) {
    std::vector<classic_wim::ClassicStreamedDataBinding> bindings;
    try {
        bindings = classic_wim::bind_classic_streamed_data(session.verified);
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic streamed extraction proof binding refused: ") + error.what());
    }
    require_streamed_archive_current(archive_source);
    wim_detail::validate_wim_materialization_paths(session.metadata, validation_checkpoint);
    auto timestamps = collect_archive_directory_timestamps(session.metadata.entries, output, &WimEntry::output_path,
                                                           validation_checkpoint);
    require_streamed_archive_current(archive_source);
    create_verified_directories(output.directory);
    const ClassicStageDirectory output_root(output.directory);
    {
        output_root.require_current();
        const auto stage = reserve_wim_stage(output.directory);
        ClassicStageTree tree(stage.directory, session.metadata.entries.size() + 1U);
        const auto proofs =
            stage_streamed_classic_files(archive_source, session, bindings, tree, validation_checkpoint);
        require_streamed_archive_current(archive_source);
        tree.require_current();
        output_root.require_current();
        publish_streamed_classic_files(archive_source, session.metadata, proofs, tree, output, validation_checkpoint,
                                       progress_callback);
    }
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto finishing =
        make_archive_finishing_checkpoint(observer, session.metadata.total_file_bytes, session.metadata.entries.size());
    publish_archive_directory_timestamps(output, std::move(timestamps), [&] {
        require_streamed_archive_current(archive_source);
        output_root.require_current();
        invoke_archive_checkpoint(finishing);
        require_streamed_archive_current(archive_source);
        output_root.require_current();
    });
    require_streamed_archive_current(archive_source);
    output_root.require_current();
    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = session.metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(session.metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

template <typename ValidateEntry, typename ValidateSession, typename StageFiles>
OperationStats
publish_streamed_unicode_restore_shared(const PinnedSourceFile& archive_source, const ExtractionDestination& output,
                                        const WimMetadata& metadata, std::chrono::steady_clock::time_point started,
                                        const ProgressCheckpoint& validation_checkpoint,
                                        const ProgressCallback& progress_callback, const ValidateEntry& validate_entry,
                                        const ValidateSession& validate_session, const StageFiles& stage_files) {
    require_unicode_extraction_fixed_root(archive_source.path());
    require_unicode_extraction_fixed_root(output.directory);
    require_streamed_archive_current(archive_source);
    validate_session();
    wim_detail::validate_wim_materialization_paths(metadata, validation_checkpoint);
    auto timestamps =
        collect_archive_directory_timestamps(metadata.entries, output, &WimEntry::output_path, validation_checkpoint);
    require_unicode_extraction_fixed_root(output.directory);
    require_streamed_archive_current(archive_source);
    validate_session();
    // Existing output-root creation semantics remain per-file, not an
    // archive-wide atomic replacement. No destination file is written until
    // the complete private roster and all staged payload proofs are checked.
    create_verified_directories(output.directory);
    const ClassicStageDirectory output_root(output.directory);
    require_streamed_unicode_scope(archive_source, output_root);
    {
        const auto stage = reserve_wim_stage(output_root.path());
        ClassicStageTree tree(stage.directory, metadata.entries.size() + 1U);
        const auto image = tree.pin_known(tree.image_path());
        require_unicode_stage_directory_current(image, output_root, UnicodeStageParentPhase::InitialStageImage);
        const auto proofs = stage_files(tree, output_root);
        require_streamed_unicode_scope(archive_source, output_root);
        tree.require_current();
        validate_session();
        publish_streamed_unicode_files(archive_source, metadata, proofs, tree, output_root, output,
                                       validation_checkpoint, progress_callback, validate_entry);
    }
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto finishing =
        make_archive_finishing_checkpoint(observer, metadata.total_file_bytes, metadata.entries.size());
    validate_extraction_destination(output);
    publish_archive_directory_timestamps(output, std::move(timestamps), [&] {
        validate_extraction_destination(output);
        require_streamed_unicode_scope(archive_source, output_root);
        invoke_archive_checkpoint(finishing);
        validate_extraction_destination(output);
        require_streamed_unicode_scope(archive_source, output_root);
    });
    validate_extraction_destination(output);
    require_streamed_unicode_scope(archive_source, output_root);
    validate_session();
    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}
OperationStats publish_streamed_unicode_restore(const PinnedSourceFile& archive_source,
                                                const ExtractionDestination& output,
                                                const StreamedClassicSession& session,
                                                std::chrono::steady_clock::time_point started,
                                                const ProgressCheckpoint& validation_checkpoint,
                                                const ProgressCallback& progress_callback) {
    std::vector<classic_wim::ClassicStreamedUnicodeDataBinding> bindings;
    try {
        bindings = classic_wim::bind_classic_streamed_unicode_data(session.verified);
    } catch (const classic_wim::Refusal& error) {
        throw ArchiveError(std::string("classic streamed Unicode extraction proof binding refused: ") + error.what());
    }
    const auto validate_entry = [](std::size_t, const WimEntry&) {};
    const auto validate_session = [] {};
    const auto stage_files = [&](ClassicStageTree& tree, const ClassicStageDirectory& output_root) {
        return stage_streamed_unicode_files(archive_source, session, bindings, tree, output_root,
                                            validation_checkpoint);
    };
    return publish_streamed_unicode_restore_shared(archive_source, output, session.metadata, started,
                                                   validation_checkpoint, progress_callback, validate_entry,
                                                   validate_session, stage_files);
}

OperationStats publish_streamed_ordinary_attribute_payload_restore(
    const PinnedSourceFile& archive_source, const ExtractionDestination& output,
    const StreamedOrdinaryAttributePayloadSession& session, std::chrono::steady_clock::time_point started,
    const ProgressCheckpoint& validation_checkpoint, const ProgressCallback& progress_callback) {
    const auto validate_entry = [&](std::size_t i, const WimEntry& entry) {
        require_ordinary_attribute_payload_entry(session, i, entry);
    };
    const auto validate_session = [&] { require_ordinary_attribute_payload_session(archive_source, session); };
    const auto stage_files = [&](ClassicStageTree& tree, const ClassicStageDirectory& output_root) {
        return stage_streamed_ordinary_attribute_payload_files(archive_source, session, tree, output_root,
                                                               validation_checkpoint);
    };
    return publish_streamed_unicode_restore_shared(archive_source, output, session.metadata, started,
                                                   validation_checkpoint, progress_callback, validate_entry,
                                                   validate_session, stage_files);
}

#endif

#endif

}  // namespace

ArchiveInventory inspect_wim(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
#if defined(_WIN32) && defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) && !FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
    return inspect_wim_with_backend(archive_path, checkpoint, WimReadBackend::OriginalClassicStreamedUnicodeCandidate);
#else
    return inspect_wim_with_backend(archive_path, checkpoint, WimReadBackend::LegacyEngineeringWimlib);
#endif
}

ArchiveInventory inspect_wim_with_backend(const std::filesystem::path& archive_path,
                                          const ProgressCheckpoint& checkpoint, WimReadBackend backend) {
#if defined(_WIN32)
    require_wim_backend(backend);
    require_store_candidate_archive_path_available(ArchiveFormat::Wim, archive_path);
    if (backend == WimReadBackend::OriginalClassicStreamedExtractionCandidate ||
        backend == WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate)
        throw ArchiveError("classic streamed WIM extraction candidate supports extraction only");
    if (backend == WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate)
        throw ArchiveError("classic streamed multi-image WIM candidate supports verification only");
    if (backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate)
        throw ArchiveError("classic streamed ordinary-attribute WIM candidate supports verification only");
    if (backend == WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate)
        throw ArchiveError("classic streamed security-reference WIM candidate supports verification only");
    if (backend == WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate)
        throw ArchiveError("classic streamed multi-image security-reference WIM candidate supports verification only");
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) inspection is not implemented yet; use a standalone .wim archive");
    }
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate)
        return inspect_streamed_ordinary_attribute_payload(source, checkpoint);
    if (backend == WimReadBackend::OriginalClassicStreamedCandidate ||
        backend == WimReadBackend::OriginalClassicStreamedUnicodeCandidate) {
        auto metadata = read_streamed_classic_wim(source, checkpoint, backend);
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
#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
    const auto& runtime = wim_runtime();
    const ProgressCallback observer;
    WimProgressObserver native_progress(observer, OperationKind::Idle);
    const WimHandle wim(runtime, runtime.open_wim(source.path(), WimOpenMode::Inventory, native_progress));
    auto metadata = scan_wim_metadata(runtime, wim, checkpoint);
    return wim_metadata_inventory(source, std::move(metadata), checkpoint);
#else
    throw ArchiveError("unknown WIM read backend");
#endif
#else
    (void)archive_path;
    (void)checkpoint;
    (void)backend;
    throw ArchiveError("WIM inspection is available only in Windows x64 builds");
#endif
}

OperationStats verify_wim(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
#if defined(_WIN32) && defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) && !FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
    return verify_wim_with_backend(archive_path, progress_callback,
                                   WimReadBackend::OriginalClassicStreamedUnicodeCandidate);
#else
    return verify_wim_with_backend(archive_path, progress_callback, WimReadBackend::LegacyEngineeringWimlib);
#endif
}

OperationStats verify_wim_with_backend(const std::filesystem::path& archive_path,
                                       const ProgressCallback& progress_callback, WimReadBackend backend) {
#if defined(_WIN32)
    require_wim_backend(backend);
    require_store_candidate_archive_path_available(ArchiveFormat::Wim, archive_path);
    if (backend == WimReadBackend::OriginalClassicStreamedExtractionCandidate ||
        backend == WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate)
        throw ArchiveError("classic streamed WIM extraction candidate supports extraction only");
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) verification is not implemented yet; use a standalone .wim archive");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    invoke_archive_checkpoint(checkpoint);
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate) {
        const auto totals = read_streamed_classic_multi_image_security_reference_totals(source, checkpoint);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError(
                "classic streamed multi-image security-reference WIM candidate source path identity changed");
        }
        OperationStats stats;
        stats.input_bytes = source.size();
        stats.output_bytes = totals.logical;
        stats.entries = totals.entries;
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError(
                "classic streamed multi-image security-reference WIM candidate source path identity changed");
        }
        return stats;
    }
    if (backend == WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate) {
        const auto totals = read_streamed_classic_security_reference_totals(source, checkpoint);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed security-reference WIM candidate source path identity changed");
        }
        OperationStats stats;
        stats.input_bytes = source.size();
        stats.output_bytes = totals.logical;
        stats.entries = totals.entries;
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed security-reference WIM candidate source path identity changed");
        }
        return stats;
    }
    if (backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate) {
        const auto totals = read_streamed_classic_ordinary_attribute_totals(source, checkpoint);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed ordinary-attribute WIM candidate source path identity changed");
        }
        OperationStats stats;
        stats.input_bytes = source.size();
        stats.output_bytes = totals.logical;
        stats.entries = totals.entries;
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed ordinary-attribute WIM candidate source path identity changed");
        }
        return stats;
    }
    if (backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate) {
        const auto session = read_streamed_ordinary_attribute_payload(source, checkpoint);
        require_ordinary_attribute_payload_session(source, session);
        const auto stats = finish_wim_verification(source, session.metadata, started, progress_callback);
        require_ordinary_attribute_payload_session(source, session);
        return stats;
    }
    if (backend == WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate) {
        const auto totals = read_streamed_classic_multi_image_totals(source, checkpoint);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed multi-image WIM candidate source path identity changed");
        }
        OperationStats stats;
        stats.input_bytes = source.size();
        stats.output_bytes = totals.logical;
        stats.entries = totals.entries;
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
        source.require_held_source_current();
        if (!source.refers_to_same_file(source.path())) {
            throw SecurityError("classic streamed multi-image WIM candidate source path identity changed");
        }
        return stats;
    }
    if (backend == WimReadBackend::OriginalClassicStreamedCandidate ||
        backend == WimReadBackend::OriginalClassicStreamedUnicodeCandidate) {
        const auto metadata = read_streamed_classic_wim(source, checkpoint, backend);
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
#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
    const auto& runtime = wim_runtime();
    WimProgressObserver native_progress(progress_callback, OperationKind::Verify);
    const WimHandle wim(runtime, runtime.open_wim(source.path(), WimOpenMode::CheckIntegrity, native_progress));
    const auto metadata = scan_wim_metadata(runtime, wim, checkpoint);
    runtime.verify_resources(wim.get(), native_progress);
    return finish_wim_verification(source, metadata, started, progress_callback);
#else
    throw ArchiveError("unknown WIM read backend");
#endif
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
#if defined(_WIN32) && defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) && !FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
    return extract_wim_in_context_with_backend(archive_path, output, progress_callback,
                                               WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate);
#else
    return extract_wim_in_context_with_backend(archive_path, output, progress_callback,
                                               WimReadBackend::LegacyEngineeringWimlib);
#endif
}

OperationStats extract_wim_in_context_with_backend(const std::filesystem::path& archive_path,
                                                   const ExtractionDestination& output,
                                                   const ProgressCallback& progress_callback, WimReadBackend backend) {
#if defined(_WIN32)
    const auto started = std::chrono::steady_clock::now();
    require_wim_backend(backend);
    require_store_candidate_archive_path_available(ArchiveFormat::Wim, archive_path);
    if (backend == WimReadBackend::OriginalClassicStreamedCandidate ||
        backend == WimReadBackend::OriginalClassicStreamedUnicodeCandidate) {
        throw ArchiveError("classic streamed WIM candidate supports inspection and verification only");
    }
    if (backend == WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate)
        throw ArchiveError("classic streamed multi-image WIM candidate supports verification only");
    if (backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate)
        throw ArchiveError("classic streamed ordinary-attribute WIM candidate supports verification only");
    if (backend == WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate)
        throw ArchiveError("classic streamed security-reference WIM candidate supports verification only");
    if (backend == WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate)
        throw ArchiveError("classic streamed multi-image security-reference WIM candidate supports verification only");
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("WIM restore requires its active extraction staging directory");
    }
    if (has_split_wim_extension(archive_path)) {
        throw ArchiveError("split WIM (.swm) extraction is not implemented yet; use a standalone .wim archive");
    }
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate ||
        backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate) {
        // Freeze both borrowed path spellings before any synchronous callback.
        // Subsequently neither a changed caller path nor a changed working
        // directory may retarget any candidate operation.
        const auto fixed_archive = classic_stage_path(archive_path);
        const auto fixed_output = classic_stage_path(output.directory);
        const ExtractionDestination selected{
            .directory = fixed_output, .overwrite = output.overwrite, .staging = output.staging};
        validate_extraction_destination(selected);
        require_unicode_extraction_fixed_root(fixed_archive);
        require_unicode_extraction_fixed_root(selected.directory);
        const auto archive_source = pin_source_file(fixed_archive);
        const auto base_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
        const ProgressCheckpoint validation_checkpoint = [&] {
            validate_extraction_destination(selected);
            require_unicode_extraction_fixed_root(archive_source.path());
            require_unicode_extraction_fixed_root(selected.directory);
            require_streamed_archive_current(archive_source);
            invoke_archive_checkpoint(base_checkpoint);
            validate_extraction_destination(selected);
            require_unicode_extraction_fixed_root(archive_source.path());
            require_unicode_extraction_fixed_root(selected.directory);
            require_streamed_archive_current(archive_source);
        };
        if (backend == WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate) {
            const auto payload = read_streamed_ordinary_attribute_payload(archive_source, validation_checkpoint);
            return publish_streamed_ordinary_attribute_payload_restore(archive_source, selected, payload, started,
                                                                       validation_checkpoint, progress_callback);
        }
        const auto session =
            read_streamed_classic_session(archive_source, validation_checkpoint, classic_metadata_profile(true));
        return publish_streamed_unicode_restore(archive_source, selected, session, started, validation_checkpoint,
                                                progress_callback);
    }
#endif
    const auto archive_source = pin_source_file(archive_path);
#if defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    if (backend == WimReadBackend::OriginalClassicStreamedExtractionCandidate) {
        const auto base_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
        const ProgressCheckpoint validation_checkpoint = [&] {
            require_streamed_archive_current(archive_source);
            invoke_archive_checkpoint(base_checkpoint);
            require_streamed_archive_current(archive_source);
        };
        const auto session = read_streamed_classic_session(archive_source, validation_checkpoint);
        return publish_streamed_classic_restore(archive_source, output, session, started, validation_checkpoint,
                                                progress_callback);
    }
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
#if FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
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
    throw ArchiveError("unknown WIM read backend");
#endif
#else
    (void)archive_path;
    (void)output;
    (void)progress_callback;
    (void)backend;
    throw ArchiveError("WIM extraction is available only in Windows x64 builds");
#endif
}

}  // namespace flitzzip

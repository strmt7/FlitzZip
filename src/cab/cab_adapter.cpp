#include "cab/cab_adapter.hpp"

#include "cab/cab_file_descriptor.hpp"
#include "cab/cab_format.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/progress.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <fcntl.h>
#include <fdi.h>
#include <io.h>
#include <sys/stat.h>
#endif

namespace flitzzip {
namespace {

#ifdef _WIN32

constexpr const char* kCabFdiVirtualCabinetName = "flitzzip-input.cab";

enum class CabFdiPass {
    Validate,
    Extract,
};

using CabEntryMap = std::map<std::pair<std::string_view, ArchivePathEncoding>, const CabEntryInfo*>;

struct CabOutputTarget {
    ReservedFilePublishTarget temporary;
    std::filesystem::path final_path;
    std::optional<ArchiveTimestamp> modified;
    // Destruction closes the payload before the reservation removes its private tree.
    detail::CabFileDescriptor descriptor{};
};

struct CabFdiContext {
    std::filesystem::path archive_path;
    std::filesystem::path destination;
    CabFdiPass pass = CabFdiPass::Validate;
    bool overwrite = false;
    bool progress_enabled = false;
    ProgressState progress;
    // FDICopy and its teardown finish before the caller's observer expires.
    const ProgressCallback* progress_callback = nullptr;
    ProgressCheckpoint validation_checkpoint;
    CabEntryMap entries;
    std::unordered_map<INT_PTR, CabOutputTarget> outputs;
    std::string error_message;
    bool security_error = false;
    std::exception_ptr callback_exception;
};

thread_local std::shared_ptr<CabFdiContext> g_cab_fdi_context;

class ScopedCabFdiContextBinding {
  public:
    // Purpose: Bind one CAB FDI context to the current thread for callback path remapping.
    // Inputs: `context` is the heap-owned CAB pass context used by callbacks.
    // Outputs: Restores the previous thread-local context when destroyed.
    explicit ScopedCabFdiContextBinding(std::shared_ptr<CabFdiContext> context)
        : previous_(std::move(g_cab_fdi_context)) {
        g_cab_fdi_context = std::move(context);
    }

    ScopedCabFdiContextBinding(const ScopedCabFdiContextBinding&) = delete;
    ScopedCabFdiContextBinding& operator=(const ScopedCabFdiContextBinding&) = delete;

    // Purpose: Restore the thread-local FDI context after one `FDICopy` call.
    // Inputs: None.
    // Outputs: Leaves the thread in its prior callback-binding state.
    ~ScopedCabFdiContextBinding() {
        g_cab_fdi_context = std::move(previous_);
    }

  private:
    std::shared_ptr<CabFdiContext> previous_;
};

// Purpose: Set a callback error once without throwing through the C FDI ABI.
// Inputs: `context` owns callback state and `message` is safe diagnostic text.
// Outputs: Stores the first error message for the caller to throw after `FDICopy`.
void set_cab_callback_error(CabFdiContext& context, std::string message, bool security_error = false) {
    if (context.error_message.empty() && !context.callback_exception) {
        context.error_message = std::move(message);
        context.security_error = security_error;
    }
}

// Purpose: Preserve a callback failure without allocating another diagnostic or unwinding through Windows FDI.
// Inputs: Context and the exception currently being handled. Outputs: Retains the first failure for later rethrow.
void capture_cab_callback_exception(CabFdiContext& context) noexcept {
    if (context.error_message.empty() && !context.callback_exception) {
        context.callback_exception = std::current_exception();
    }
}

// Purpose: Return a stable diagnostics string for an FDI failure.
// Inputs: `perf` contains FDI error state from `FDICreate`/`FDICopy`.
// Outputs: Returns a compact message with FDI operation/type/native error fields.
std::string cab_fdi_error_message(const ERF& perf) {
    return "CAB decompression failed (fdi_error=" + std::to_string(perf.erfOper) +
           ", fdi_type=" + std::to_string(perf.erfType) + ", native_error=" + std::to_string(perf.fError) + ")";
}

bool cab_callback_failed(const CabFdiContext& context) noexcept {
    return context.callback_exception || !context.error_message.empty();
}

// Purpose: Publish progress from inside a CAB callback.
// Inputs: `context` owns optional progress state and callback.
// Outputs: Calls the user's progress callback when progress tracking is active.
void publish_cab_progress(CabFdiContext& context) {
    if (!cab_callback_failed(context) && context.progress_enabled && context.progress_callback != nullptr &&
        *context.progress_callback) {
        publish_progress(context.progress, *context.progress_callback);
    }
}

// Native read/write callbacks use this only inside their exception barrier.
void checkpoint_cab_pass(CabFdiContext& context) {
    if (context.pass == CabFdiPass::Validate) {
        invoke_archive_checkpoint(context.validation_checkpoint);
    } else {
        publish_cab_progress(context);
    }
}

// Purpose: Convert one FDI file name to a prevalidated FlitzZip path key.
// Inputs: `name` is an FDI-provided CAB filename pointer.
// Outputs: Returns a normalized path or throws on unsafe metadata.
std::string normalize_fdi_cab_name(const char* name) {
    if (name == nullptr) {
        throw ArchiveError("CAB file callback did not provide a name");
    }
    return normalize_cab_entry_path(name);
}

// Purpose: Allocate memory for the Windows FDI engine.
// Inputs: `cb` is the requested byte count.
// Outputs: Returns a C-heap allocation or null.
FNALLOC(cab_fdi_alloc) {
    const auto bytes = static_cast<std::size_t>(cb == 0 ? 1 : cb);
    return std::calloc(1U, bytes);
}

// Purpose: Free memory allocated by the Windows FDI engine.
// Inputs: `pv` is a pointer previously returned by `cab_fdi_alloc`.
// Outputs: Releases the allocation.
FNFREE(cab_fdi_free) {
    std::free(pv);
}

// Purpose: Open the virtual CAB path requested by FDI.
// Inputs: `pszFile` is the FDI path token, `oflag`/`pmode` are CRT open flags.
// Outputs: Returns a CRT descriptor or -1; retains exceptions for rethrow after FDI returns.
FNOPEN(cab_fdi_open) {
    try {
        if (g_cab_fdi_context != nullptr && pszFile != nullptr &&
            std::strcmp(pszFile, kCabFdiVirtualCabinetName) == 0) {
            return static_cast<INT_PTR>(
                _wopen(g_cab_fdi_context->archive_path.wstring().c_str(), oflag | _O_BINARY, pmode));
        }
        if (g_cab_fdi_context != nullptr) {
            set_cab_callback_error(*g_cab_fdi_context,
                                   "CAB decompressor requested an unexpected external cabinet path");
        }
    } catch (...) {
        if (g_cab_fdi_context != nullptr) {
            capture_cab_callback_exception(*g_cab_fdi_context);
        }
    }
    return -1;
}

// Bound each CRT operation while preserving FDI's short-transfer/error contract.
// The caller-owned buffer and observer stay borrowed only through this callback;
// cancellation is latched here rather than unwound through the Windows C ABI.
template <class Transfer> UINT transfer_cab_windows(UINT requested, Transfer transfer) noexcept {
    UINT completed = 0U;
    try {
        while (completed < requested) {
            if (g_cab_fdi_context != nullptr) {
                if (cab_callback_failed(*g_cab_fdi_context)) {
                    return static_cast<UINT>(-1);
                }
                checkpoint_cab_pass(*g_cab_fdi_context);
            }
            const auto count =
                static_cast<UINT>(std::min<std::size_t>(requested - completed, detail::kStreamConsumerWindowBytes));
            const auto transferred = transfer(completed, count);
            if (transferred < 0) {
                return static_cast<UINT>(-1);
            }
            completed += static_cast<UINT>(transferred);
            if (static_cast<UINT>(transferred) != count) {
                return completed;
            }
        }
        return completed;
    } catch (...) {
        if (g_cab_fdi_context != nullptr) {
            capture_cab_callback_exception(*g_cab_fdi_context);
        }
        return static_cast<UINT>(-1);
    }
}

// Purpose: Read bytes for the Windows FDI engine.
// Inputs: `hf` is a CRT file descriptor, `pv` receives bytes, and `cb` is the requested byte count.
// Outputs: Returns bytes read, or UINT_MAX after native failure or a latched observer exception.
FNREAD(cab_fdi_read) {
    return transfer_cab_windows(cb, [&](UINT offset, UINT count) {
        return _read(static_cast<int>(hf), static_cast<char*>(pv) + offset, count);
    });
}

// Purpose: Write decompressed bytes for the Windows FDI engine.
// Inputs: `hf` is a CRT file descriptor, `pv` provides bytes, and `cb` is the byte count.
// Outputs: Returns bytes written and counts only successful member bytes; latches observer exceptions and returns
// UINT_MAX.
FNWRITE(cab_fdi_write) {
    return transfer_cab_windows(cb, [&](UINT offset, UINT count) {
        const auto written = _write(static_cast<int>(hf), static_cast<const char*>(pv) + offset, count);
        if (written > 0 && g_cab_fdi_context != nullptr && g_cab_fdi_context->progress_enabled &&
            g_cab_fdi_context->outputs.contains(hf)) {
            g_cab_fdi_context->progress.add_bytes(static_cast<std::uint64_t>(written));
        }
        return written;
    });
}

// Purpose: Close a CRT file descriptor opened for FDI.
// Inputs: `hf` is a CRT file descriptor.
// Outputs: Closes once and retires any tracked output reservation, returning the CRT status.
FNCLOSE(cab_fdi_close) {
    if (g_cab_fdi_context != nullptr) {
        auto& outputs = g_cab_fdi_context->outputs;
        const auto output = outputs.find(hf);
        if (output != outputs.end()) {
            const int status = output->second.descriptor.close();
            outputs.erase(output);
            return status;
        }
    }
    return _close(static_cast<int>(hf));
}

// Purpose: Seek within a CRT file descriptor for FDI.
// Inputs: `hf` is a CRT file descriptor, `dist` is the requested offset, and `seektype` is the CRT seek origin.
// Outputs: Returns the resulting offset or -1 on failure.
FNSEEK(cab_fdi_seek) {
    return _lseek(static_cast<int>(hf), dist, seektype);
}

// Purpose: Open a discard sink for the CAB validation pass.
// Inputs: None.
// Outputs: Returns a CRT descriptor for the Windows NUL device or -1 on failure.
INT_PTR open_cab_discard_sink() {
    return static_cast<INT_PTR>(_open("NUL", _O_WRONLY | _O_BINARY));
}

// Purpose: Start extracting one validated CAB file to a private temporary file.
// Inputs: `context` owns extraction state. `entry` supplies the admitted name, encoding and date.
// Outputs: Returns a tracked descriptor or records the callback error and returns -1.
INT_PTR open_cab_extract_target(CabFdiContext& context, const CabEntryInfo& entry) {
    try {
        if (cab_callback_failed(context)) {
            return -1;
        }
        if (context.progress_enabled) {
            context.progress.set_current(entry.path);
            publish_cab_progress(context);
        }
        const auto target = safe_join_archive_path(context.destination, entry.path, entry.encoding);
        CabOutputTarget output{.temporary = reserve_file_publish_target(target),
                               .final_path = target,
                               .modified = archive_timestamp_from_local_dos(entry.dos_date, entry.dos_time)};
        output.descriptor =
            detail::CabFileDescriptor(_wopen(output.temporary.file.wstring().c_str(),
                                             _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE));
        const int fd = output.descriptor.get();
        if (fd < 0) {
            set_cab_callback_error(context,
                                   "failed to create temporary CAB extraction target: " + path_diagnostic_utf8(target));
            return -1;
        }
        context.outputs.emplace(static_cast<INT_PTR>(fd), std::move(output));
        return static_cast<INT_PTR>(fd);
    } catch (...) {
        capture_cab_callback_exception(context);
        return -1;
    }
}

// Purpose: Finish one FDI-emitted CAB file and publish it atomically.
// Inputs: `context` owns extraction state and `hf` is the FDI file descriptor.
// Outputs: Returns true on successful close/publish; records callback error and returns false otherwise.
bool close_and_publish_cab_output(CabFdiContext& context, INT_PTR hf) {
    auto it = context.outputs.find(hf);
    if (it == context.outputs.end()) {
        if (_close(static_cast<int>(hf)) != 0) {
            set_cab_callback_error(context, "failed to close CAB validation output");
            return false;
        }
        return true;
    }

    auto output = std::move(it->second);
    context.outputs.erase(it);
    if (output.descriptor.close() != 0) {
        cleanup_file_publish_target(output.temporary);
        set_cab_callback_error(context,
                               "failed to close CAB extraction target: " + path_diagnostic_utf8(output.final_path));
        return false;
    }

    try {
        if (cab_callback_failed(context)) {
            cleanup_file_publish_target(output.temporary);
            return false;
        }
        publish_cab_progress(context);
        commit_verified_file(output.temporary, output.final_path, context.overwrite, output.modified);
        cleanup_file_publish_target(output.temporary);
        if (context.progress_enabled) {
            context.progress.finish_entry();
            publish_cab_progress(context);
        }
        return true;
    } catch (...) {
        cleanup_file_publish_target(output.temporary);
        capture_cab_callback_exception(context);
        return false;
    }
}

// Purpose: Handle Windows FDI extraction notifications.
// Inputs: `fdint` identifies the notification and `pfdin` carries FDI fields.
// Outputs: Returns FDI-compatible status/handle values without throwing through the C ABI.
FNFDINOTIFY(cab_fdi_notify) {
    auto* context = static_cast<CabFdiContext*>(pfdin == nullptr ? nullptr : pfdin->pv);
    if (context == nullptr) {
        return -1;
    }
    try {
        switch (fdint) {
        case fdintCABINET_INFO:
        case fdintENUMERATE:
            return 0;
        case fdintPARTIAL_FILE:
        case fdintNEXT_CABINET:
            set_cab_callback_error(*context, "spanned CAB sets are not supported");
            return -1;
        case fdintCOPY_FILE: {
            if (pfdin->cb < 0) {
                set_cab_callback_error(*context, "CAB file size is negative");
                return -1;
            }
            const auto path = normalize_fdi_cab_name(pfdin->psz1);
            const auto size = static_cast<std::uint64_t>(pfdin->cb);
            const auto encoding = cab_entry_path_encoding(pfdin->attribs);
            const auto entry = context->entries.find({path, encoding});
            if (entry == context->entries.end()) {
                set_cab_callback_error(*context, "CAB decompressor exposed an unvalidated path or encoding: " + path);
                return -1;
            }
            if (entry->second->size != size) {
                set_cab_callback_error(*context, "CAB decompressor size does not match validated metadata: " + path);
                return -1;
            }
            if (context->pass == CabFdiPass::Validate) {
                const auto sink = open_cab_discard_sink();
                if (sink < 0) {
                    set_cab_callback_error(*context, "failed to open CAB validation sink");
                    return -1;
                }
                context->entries.erase(entry);
                return sink;
            }
            const auto target = open_cab_extract_target(*context, *entry->second);
            if (target >= 0) {
                context->entries.erase(entry);
            }
            return target;
        }
        case fdintCLOSE_FILE_INFO:
            return close_and_publish_cab_output(*context, pfdin->hf) ? TRUE : FALSE;
        }
    } catch (...) {
        capture_cab_callback_exception(*context);
        return -1;
    }
    return 0;
}

class ScopedFdiContext {
  public:
    // Purpose: Create a Windows FDI context with FlitzZip callback functions.
    // Inputs: None.
    // Outputs: Owns an HFDI handle or throws if FDI initialization fails.
    ScopedFdiContext() {
        handle_ = FDICreate(cab_fdi_alloc, cab_fdi_free, cab_fdi_open, cab_fdi_read, cab_fdi_write, cab_fdi_close,
                            cab_fdi_seek, cpuUNKNOWN, &error_);
        if (handle_ == nullptr) {
            throw ArchiveError(cab_fdi_error_message(error_));
        }
    }

    ScopedFdiContext(const ScopedFdiContext&) = delete;
    ScopedFdiContext& operator=(const ScopedFdiContext&) = delete;

    // Purpose: Destroy the Windows FDI context.
    // Inputs: None.
    // Outputs: Releases FDI state.
    ~ScopedFdiContext() {
        if (handle_ != nullptr) {
            FDIDestroy(handle_);
        }
    }

    // Purpose: Run one FDI copy/decompression pass.
    // Inputs: `context` carries pass-specific state and receives callback errors.
    // Outputs: Returns normally on success or throws on callback/FDI failure.
    void copy(const std::shared_ptr<CabFdiContext>& context) {
        ScopedCabFdiContextBinding binding(context);
        char cabinet_name[] = "flitzzip-input.cab";
        char cabinet_path[] = "";
        const BOOL ok = FDICopy(handle_, cabinet_name, cabinet_path, 0, cab_fdi_notify, nullptr, context.get());
        const bool completed_members = context->entries.empty() && context->outputs.empty();
        context->outputs.clear();
        if (context->callback_exception) {
            std::rethrow_exception(context->callback_exception);
        }
        if (!context->error_message.empty()) {
            if (context->security_error) {
                throw SecurityError(context->error_message);
            }
            throw ArchiveError(context->error_message);
        }
        if (ok == FALSE) {
            throw ArchiveError(cab_fdi_error_message(error_));
        }
        if (!completed_members) {
            throw ArchiveError("CAB decompressor did not complete every declared member");
        }
    }

  private:
    HFDI handle_ = nullptr;
    ERF error_{};
};

// Purpose: Build a lookup map from scanner-validated CAB entries.
// Inputs: `metadata` owns the prevalidated entries and outlives the synchronous FDI pass.
// Outputs: Returns a path-and-encoding map borrowing the admitted entries.
CabEntryMap build_cab_entry_map(const CabMetadata& metadata) {
    CabEntryMap entries;
    for (const auto& entry : metadata.entries) {
        entries.emplace(std::make_pair(std::string_view{entry.path}, entry.encoding), &entry);
    }
    return entries;
}

// Purpose: Run one CAB FDI pass with the provided scanner metadata.
// Inputs: `archive_path` is the CAB, `destination` is used by extraction, `metadata` is prevalidated, `pass` selects
// validation or extraction. Both progress arguments are synchronous borrows. Outputs: Returns normally on success or
// throws on decompression, path, I/O, or publication failures.
void run_cab_fdi_pass(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                      const CabMetadata& metadata, CabFdiPass pass, bool overwrite,
                      const ProgressCallback& progress_callback, const ProgressCheckpoint& validation_checkpoint) {
    auto context = std::make_shared<CabFdiContext>();
    context->archive_path = archive_path;
    context->destination = destination;
    context->pass = pass;
    context->overwrite = overwrite;
    context->entries = build_cab_entry_map(metadata);
    context->validation_checkpoint = validation_checkpoint;
    if (pass == CabFdiPass::Extract && progress_callback) {
        context->progress_enabled = true;
        context->progress_callback = &progress_callback;
        context->progress.start(OperationKind::Extract, metadata.total_file_bytes, metadata.entries.size());
    }

    ScopedFdiContext fdi;
    fdi.copy(context);
}

// Purpose: Read cabinet metadata and decode every admitted member without creating an output tree.
// Inputs: `archive_path` is pinned by the caller and `checkpoint` polls the current operation for cancellation.
// Outputs: Returns metadata after the Windows decoder accepts all members, or propagates a readback failure.
CabMetadata decode_cab_without_output(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    auto metadata = scan_cab_metadata(archive_path, checkpoint);
    run_cab_fdi_pass(archive_path, {}, metadata, CabFdiPass::Validate, false, {}, checkpoint);
    return metadata;
}

#endif

}  // namespace

ArchiveInventory inspect_cab(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    const auto source = pin_source_file(archive_path);
    auto metadata = scan_cab_metadata(source.path(), checkpoint);
    ArchiveInventory inventory{.archive_bytes = source.size(), .declared_output_bytes = metadata.total_file_bytes};
    inventory.members.reserve(metadata.entries.size());
    std::uint64_t path_bytes = 0;
    for (auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        if (entry.encoding == ArchivePathEncoding::HostCodePage) {
            entry.path = normalize_entry_name(std::filesystem::path(entry.path));
            validate_utf8_name(entry.path);
        }
        path_bytes = checked_add_archive_path_metadata_bytes(path_bytes, entry.path.size(), "CAB inspection paths");
        inventory.members.push_back({std::move(entry.path), false, entry.size});
    }
    return inventory;
}

OperationStats verify_cab(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
#ifndef _WIN32
    (void)archive_path;
    (void)progress_callback;
    throw ArchiveError("CAB verification requires the Windows Cabinet API");
#else
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto metadata =
        decode_cab_without_output(source.path(), make_archive_verification_checkpoint(progress_callback));
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
#endif
}

// Purpose: Extract a validated CAB archive through the Windows FDI engine.
// Inputs: `archive_path` is pinned for both passes; `destination` receives safe entries, `overwrite` controls existing
// output replacement, and `progress_callback` receives extraction progress.
// Outputs: Returns extraction statistics while preserving one source identity, or throws on unsupported platform,
// malformed CAB data, unsafe paths, source mutation admission, or I/O failures.
OperationStats extract_cab(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_cab_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_cab_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback) {
#ifndef _WIN32
    (void)archive_path;
    (void)output;
    (void)progress_callback;
    throw ArchiveError("CAB extraction requires the Windows Cabinet API");
#else
    const auto started = std::chrono::steady_clock::now();
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("CAB restore requires its active extraction staging directory");
    }
    const auto archive_source = pin_source_file(archive_path);
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto metadata = output.staging ? scan_cab_metadata(archive_source.path(), validation_checkpoint)
                                         : decode_cab_without_output(archive_source.path(), validation_checkpoint);
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(metadata.entries.size());
        for (const auto& entry : metadata.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            materialization_paths.push_back({.path = entry.path, .encoding = entry.encoding});
        }
        validate_archive_materialization_paths(materialization_paths);
    }

    create_verified_directories(output.directory);

    run_cab_fdi_pass(archive_source.path(), output.directory, metadata, CabFdiPass::Extract, output.overwrite,
                     progress_callback, {});

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
#endif
}

}  // namespace flitzzip

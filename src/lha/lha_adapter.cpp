#include "lha/lha_adapter.hpp"
#include "core/path_text.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

extern "C" {
#include "lha_input_stream.h"
#include "lha_reader.h"
}

namespace flitzzip {
namespace {

constexpr std::size_t kLhaReadBufferBytes = 256U * 1024U;
constexpr std::uint64_t kMaxLhaTotalFileBytes = kMaxPipelineMemoryBytes;

struct LhaEntry {
    std::string path;
    bool directory = false;
    std::uint64_t size = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct LhaMetadata {
    std::vector<LhaEntry> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
};

// Purpose: Add an LHA file size to a bounded archive total.
// Inputs: `total` is the running byte count and `size` is the next file size.
// Outputs: Returns the updated total or throws before overflow/resource exhaustion.
std::uint64_t checked_add_lha_bytes(std::uint64_t total, std::uint64_t size) {
    if (size > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError("LHA uncompressed payload byte count overflows");
    }
    total += size;
    if (total > kMaxLhaTotalFileBytes) {
        throw ArchiveError("LHA uncompressed payload exceeds FlitzZip resource limit");
    }
    return total;
}

// The caller owns the admitted archive file for both synchronous passes.
// Only the non-Windows reference lane opens a pathname payload stream.
struct LhaInputContext {
#ifdef _WIN32
    const PinnedSourceFile* source = nullptr;
#else
    std::ifstream input;
#endif
    std::uint64_t size = 0;
    std::uint64_t delivered = 0;
    bool failed = false;
};

// Purpose: Distinguish verified physical EOF from an unreadable extent across the Lhasa C boundary.
// Inputs: `handle` borrows a session-owned context bound to a live pinned source; `buffer_len` bounds `buffer`.
// Outputs: Returns complete bounded reads, zero at the sealed extent or for an empty request, or sticky -1; never
// throws.
int lha_stream_read(void* handle, void* buffer, std::size_t buffer_len) noexcept {
    constexpr auto kMaxCallbackRead = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (handle == nullptr) {
        return -1;
    }
    auto& context = *static_cast<LhaInputContext*>(handle);
    if (context.failed || context.delivered > context.size || buffer_len > kMaxCallbackRead ||
        (buffer == nullptr && buffer_len != 0)) {
        context.failed = true;
        return -1;
    }
    const auto request =
        static_cast<std::streamsize>(std::min<std::uint64_t>(buffer_len, context.size - context.delivered));
    if (request == 0) {
        return 0;
    }
    try {
#ifdef _WIN32
        if (context.source == nullptr) {
            context.failed = true;
            return -1;
        }
        auto* const bytes = static_cast<std::uint8_t*>(buffer);
        const auto count = static_cast<std::size_t>(request);
        constexpr std::size_t window_bytes = 64U * 1024U;
        std::size_t copied = 0;
        while (copied < count) {
            const auto part = std::min(window_bytes, count - copied);
            if (context.source->exact_read_at(context.delivered + copied, {bytes + copied, part}) != part) {
                context.failed = true;
                return -1;
            }
            copied += part;
        }
        context.delivered += copied;
        return static_cast<int>(request);
#else
        context.input.read(static_cast<char*>(buffer), request);
        // Some CRT read failures set eofbit as well as failbit. A short read
        // before the pinned size is an error regardless of the stream's EOF flag.
        if (context.input.gcount() == request && !context.input.fail()) {
            context.delivered += static_cast<std::uint64_t>(request);
            return static_cast<int>(request);
        }
#endif
    } catch (...) {
        // Never unwind C++ exceptions through Lhasa callbacks.
    }
    context.failed = true;
    return -1;
}

const LHAInputStreamType kFlitzZipLhaInputStreamType{
    lha_stream_read,
    // Consume skipped bytes through the bounded read path: seekg can succeed
    // beyond EOF and does not prove that a declared compressed extent exists.
    nullptr,
    nullptr,
};

// Purpose: Recheck the admitted Windows source at observer and publication boundaries.
// Inputs: The caller-owned source remains live across both synchronous passes.
// Outputs: Throws if its held identity or named relation differs; POSIX reference unchanged.
void require_lha_source_current(const PinnedSourceFile& source) {
#ifdef _WIN32
    source.require_held_source_current();
    if (!source.refers_to_same_file(source.path())) {
        throw SecurityError("LHA source path identity changed");
    }
    source.require_held_source_current();
#else
    (void)source;
#endif
}

class LhaReaderSession {
  public:
    // Purpose: Open one LHA/LZH archive and bind it to a Lhasa reader.
    // Inputs: `source` pins the exact archive object and byte extent throughout this session.
    // Outputs: Owns the C stream/reader state or throws on open/allocation failure.
    explicit LhaReaderSession(const PinnedSourceFile& source) {
        input_ = std::make_unique<LhaInputContext>();
        input_->size = source.size();
#ifdef _WIN32
        require_lha_source_current(source);
        input_->source = &source;
#else
        input_->input.open(source.path(), std::ios::binary);
        if (!input_->input) {
            throw ArchiveError("cannot open LHA archive: " + path_diagnostic_utf8(source.path()));
        }
#endif
        stream_ = lha_input_stream_new(&kFlitzZipLhaInputStreamType, input_.get());
        if (stream_ == nullptr) {
            throw ArchiveError("failed to initialize LHA input stream");
        }
        reader_ = lha_reader_new(stream_);
        if (reader_ == nullptr) {
            lha_input_stream_free(stream_);
            stream_ = nullptr;
            throw ArchiveError("failed to initialize LHA reader");
        }
    }

    // A temporary source cannot outlive this borrowed synchronous session.
    LhaReaderSession(const PinnedSourceFile&&) = delete;
    LhaReaderSession(const LhaReaderSession&) = delete;
    LhaReaderSession& operator=(const LhaReaderSession&) = delete;

    // Purpose: Release Lhasa reader/stream resources.
    // Inputs: None.
    // Outputs: Frees C resources before closing the C++ stream.
    ~LhaReaderSession() {
        if (reader_ != nullptr) {
            lha_reader_free(reader_);
        }
        if (stream_ != nullptr) {
            lha_input_stream_free(stream_);
        }
    }

    // Purpose: Return the active C reader.
    // Inputs: None.
    // Outputs: Returns a non-null pointer while the session is alive.
    LHAReader* reader() const {
        return reader_;
    }

    // Purpose: Refuse a sticky input failure even if a C decoder returns an ordinary boundary.
    // Inputs: The bound input context survives all C calls. Outputs: Throws the existing archive error.
    void require_input_ok() const {
        if (input_->failed) {
            throw ArchiveError("LHA compressed input is unreadable");
        }
    }

    // Purpose: Advance only across an explicitly validated LHA member boundary.
    // Inputs: The session's current header/payload position.
    // Outputs: Returns a borrowed header, nullptr for permitted termination, or throws on any reader error.
    LHAFileHeader* next_header() {
        LHAFileHeader* header = nullptr;
        const auto result = lha_reader_next_file(reader_, &header);
        require_input_ok();
        if (result == LHA_READ_END) {
            return nullptr;
        }
        if (result != LHA_READ_OK || header == nullptr) {
            throw ArchiveError("LHA header or compressed extent is truncated, malformed, or unreadable");
        }
        return header;
    }

  private:
    std::unique_ptr<LhaInputContext> input_;
    LHAInputStream* stream_ = nullptr;
    LHAReader* reader_ = nullptr;
};

// Purpose: Return whether an LHA header represents a directory.
// Inputs: `header` is the current Lhasa header pointer.
// Outputs: Returns true for directory members and false for regular payloads.
bool lha_header_is_directory(const LHAFileHeader& header) {
    return std::strcmp(header.compress_method, LHA_COMPRESS_TYPE_DIR) == 0 && header.symlink_target == nullptr;
}

// Purpose: Select an LHA member's most precise modification time already decoded by Lhasa.
// Inputs: `header` carries Unix seconds and optional Windows FILETIME metadata.
// Outputs: Returns the representable precise time, falls back to nonzero Unix seconds, or returns no value.
std::optional<ArchiveTimestamp> lha_modification_time(const LHAFileHeader& header) {
    if ((header.extra_flags & LHA_FILE_WINDOWS_TIMESTAMPS) != 0U) {
        if (const auto time = archive_timestamp_from_windows_ticks(header.win_modification_time)) {
            return time;
        }
    }
    return header.timestamp == 0 ? std::nullopt : archive_timestamp_from_posix(header.timestamp, 0);
}

// Purpose: Copy one required NUL-terminated Lhasa metadata string under an explicit byte bound.
// Inputs: `value` is null or library-owned text, `max_bytes` is the permitted length, and `label` names diagnostics.
// Outputs: Returns a bounded copy or throws without reading beyond `max_bytes + 1` bytes.
std::string bounded_lha_string(const char* value, std::size_t max_bytes, const char* label) {
    if (value == nullptr) {
        return {};
    }
    std::size_t length = 0;
    while (length <= max_bytes && value[length] != '\0') {
        ++length;
    }
    if (length > max_bytes) {
        throw ArchiveError(std::string("LHA ") + label + " exceeds FlitzZip path limits");
    }
    return std::string(value, length);
}

// Purpose: Build the full archive path from Lhasa's split path/name fields.
// Inputs: `header` is untrusted archive metadata decoded by Lhasa.
// Outputs: Returns the raw archive path string for strict FlitzZip normalization.
std::string lha_header_path(const LHAFileHeader& header) {
    if (header.symlink_target != nullptr) {
        throw SecurityError("LHA symbolic links are not supported");
    }

    std::string path = bounded_lha_string(header.path, kMaxArchivePathBytes, "directory path");
    const std::string filename = bounded_lha_string(header.filename, kMaxArchivePathComponentBytes, "filename");
    if (filename.empty()) {
        return path;
    }
    if (!path.empty() && path.back() != '/') {
        if (path.size() >= kMaxArchivePathBytes) {
            throw ArchiveError("LHA member path exceeds FlitzZip path limits");
        }
        path.push_back('/');
    }
    if (filename.size() > kMaxArchivePathBytes - path.size()) {
        throw ArchiveError("LHA member path exceeds FlitzZip path limits");
    }
    path.append(filename);
    return path;
}

// Drain through bounded native reads before the original CRC/length check.
// The checkpoint is a synchronous borrow invoked only outside Lhasa C calls;
// its original exception propagates without crossing the library boundary.
bool check_lha_payload(LHAReader* reader, std::span<unsigned char> buffer, const ProgressCheckpoint& checkpoint) {
    for (;;) {
        invoke_archive_checkpoint(checkpoint);
        if (lha_reader_read(reader, buffer.data(), buffer.size()) == 0U) {
            break;
        }
    }
    return lha_reader_check(reader, nullptr, nullptr) != 0;
}

// Purpose: Read every member through the existing LHA length and CRC checks.
// Inputs: `source` holds the archive identity and `checkpoint` may cancel synchronously during readback.
// Outputs: Returns the validated metadata and decoded byte total. Validation never publishes files or progress totals.
LhaMetadata validate_lha_contents(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    LhaReaderSession session(source);
    LhaMetadata metadata;
    std::vector<ArchivePathValidationEntry> validation_entries;
    std::uint32_t entry_count = 0;
    std::array<unsigned char, kLhaReadBufferBytes> buffer{};

    for (;;) {
        invoke_archive_checkpoint(checkpoint);
        LHAFileHeader* header = session.next_header();
        if (header == nullptr) {
            break;
        }
        if (entry_count >= kMaxArchiveEntries) {
            throw ArchiveError("LHA entry count exceeds FlitzZip resource limit");
        }
        ++entry_count;

        const bool directory = lha_header_is_directory(*header);
        const auto normalized_path = normalize_archive_path_key(lha_header_path(*header));
        metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            metadata.path_metadata_bytes, static_cast<std::uint64_t>(normalized_path.size()) * 2U,
            "LHA retained path metadata");
        if (!directory) {
            metadata.total_file_bytes = checked_add_lha_bytes(metadata.total_file_bytes, header->length);
            if (!check_lha_payload(session.reader(), buffer, checkpoint)) {
                throw ArchiveError("LHA payload CRC or size check failed: " + normalized_path);
            }
            session.require_input_ok();
        }
        metadata.entries.push_back(LhaEntry{
            .path = normalized_path,
            .directory = directory,
            .size = directory ? 0U : header->length,
            .modified = lha_modification_time(*header),
        });
        validation_entries.push_back(ArchivePathValidationEntry{
            .path = normalized_path,
            .directory = directory,
        });
    }

    if (metadata.entries.empty()) {
        throw ArchiveError("LHA archive contains no readable entries");
    }
    invoke_archive_checkpoint(checkpoint);
    session.require_input_ok();
    require_lha_source_current(source);
    validate_archive_path_set(validation_entries);
    return metadata;
}

// Purpose: Write one decoded LHA payload through FlitzZip's atomic publication path.
// Inputs: `session` is positioned on `entry`, `source` owns its held input, and `destination` is the extraction root.
// Progress counts successful writes once; the borrowed checkpoint may throw before commit.
// Outputs: Publishes the verified file or throws after cleanup; completion is the caller's post-commit transition.
void publish_lha_payload(LhaReaderSession& session, const PinnedSourceFile& source, const LhaEntry& entry,
                         const std::filesystem::path& destination, bool overwrite, ProgressState& progress,
                         const ProgressCheckpoint& checkpoint) {
    session.require_input_ok();
    require_lha_source_current(source);
    auto* const reader = session.reader();
    const auto target = safe_join_archive_path(destination, entry.path);
    auto temporary = reserve_file_publish_target(target);
    try {
        std::ofstream output(temporary.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create temporary LHA extraction target: " + path_diagnostic_utf8(target));
        }

        std::array<unsigned char, kLhaReadBufferBytes> buffer{};
        std::uint64_t written = 0;
        while (written < entry.size) {
            invoke_archive_checkpoint(checkpoint);
            const auto remaining = entry.size - written;
            const auto request = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
            const auto decoded = lha_reader_read(reader, buffer.data(), request);
            session.require_input_ok();
            if (decoded == 0) {
                throw ArchiveError("LHA decoder ended before expected payload size: " + entry.path);
            }
            if (decoded > request || decoded > std::numeric_limits<std::uint64_t>::max() - written) {
                throw ArchiveError("LHA decoder returned an invalid payload window: " + entry.path);
            }
            output.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(decoded));
            if (!output) {
                throw ArchiveError("failed to write temporary LHA extraction target: " + path_diagnostic_utf8(target));
            }
            written += static_cast<std::uint64_t>(decoded);
            progress.add_bytes(static_cast<std::uint64_t>(decoded));
        }
        if (!check_lha_payload(reader, buffer, checkpoint)) {
            throw ArchiveError("LHA payload CRC or size changed during publication: " + entry.path);
        }
        session.require_input_ok();

        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize temporary LHA extraction target: " + path_diagnostic_utf8(target));
        }
        invoke_archive_checkpoint(checkpoint);
        session.require_input_ok();
        require_lha_source_current(source);
        commit_verified_file(temporary, target, overwrite, entry.modified);
        cleanup_file_publish_target(temporary);
    } catch (...) {
        cleanup_file_publish_target(temporary);
        throw;
    }
}

// Purpose: Extract validated LHA entries to disk.
// Inputs: `source` pins the archive and its byte extent, `metadata` contains safe entries, `destination` is the
// extraction root, and `overwrite`/progress fields control publication behavior. Outputs: Writes directories and files
// below `destination`, or throws before leaving untracked temporary files.
void extract_lha_payloads(const PinnedSourceFile& source, const LhaMetadata& metadata,
                          const std::filesystem::path& destination, bool overwrite,
                          const ProgressCallback& progress_callback) {
    ProgressState progress;
    progress.start(OperationKind::Extract, metadata.total_file_bytes, metadata.entries.size());
    const ProgressCheckpoint checkpoint = [&] { publish_progress(progress, progress_callback); };
    LhaReaderSession session(source);
    std::size_t metadata_index = 0;

    for (;;) {
        invoke_archive_checkpoint(checkpoint);
        LHAFileHeader* header = session.next_header();
        if (header == nullptr) {
            break;
        }
        if (metadata_index >= metadata.entries.size()) {
            throw ArchiveError("LHA extraction pass produced more entries than the validation pass");
        }
        const auto& entry = metadata.entries[metadata_index++];
        const auto normalized_path = normalize_archive_path_key(lha_header_path(*header));
        if (normalized_path != entry.path || lha_header_is_directory(*header) != entry.directory ||
            lha_modification_time(*header) != entry.modified ||
            !lha_detail::second_pass_length_matches(entry.directory, header->length, entry.size)) {
            throw ArchiveError("LHA extraction metadata changed between validation and write pass");
        }

        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        if (entry.directory) {
            session.require_input_ok();
            require_lha_source_current(source);
            create_verified_directories(safe_join_archive_path(destination, entry.path));
        } else {
            publish_lha_payload(session, source, entry, destination, overwrite, progress, checkpoint);
        }
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }

    if (metadata_index != metadata.entries.size()) {
        throw ArchiveError("LHA extraction pass ended before all validated entries were processed");
    }
    session.require_input_ok();
    require_lha_source_current(source);
}

}  // namespace

OperationStats verify_lha(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    const auto metadata = validate_lha_contents(source, checkpoint);
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = metadata.entries.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    require_lha_source_current(source);
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    require_lha_source_current(source);
    return stats;
}

// Purpose: Extract an LHA/LZH archive through two identity-bound passes with repeated payload checks.
// Inputs: `archive_path`, `destination`, overwrite policy, and optional progress callback describe the operation.
// Outputs: Returns extraction telemetry or throws before retaining any unverified file.
OperationStats extract_lha(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_lha_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_lha_in_context(const std::filesystem::path& archive_path,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    if (destination.staging && !destination.staging->owns_staging_directory(destination.directory)) {
        throw ArchiveError("LHA restore requires its active extraction staging directory");
    }
    const auto archive_source = pin_source_file(archive_path);
    const auto checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto metadata = validate_lha_contents(archive_source, checkpoint);
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(metadata.entries.size());
        for (const auto& entry : metadata.entries) {
            invoke_archive_checkpoint(checkpoint);
            materialization_paths.push_back({.path = entry.path});
        }
        validate_archive_materialization_paths(materialization_paths);
    }
    auto timestamps = collect_archive_directory_timestamps(metadata.entries, destination, &LhaEntry::path, checkpoint);
    require_lha_source_current(archive_source);
    create_verified_directories(destination.directory);
    extract_lha_payloads(archive_source, metadata, destination.directory, destination.overwrite, progress_callback);
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto finishing =
        make_archive_finishing_checkpoint(observer, metadata.total_file_bytes, metadata.entries.size());
    publish_archive_directory_timestamps(destination, std::move(timestamps), [&] {
        require_lha_source_current(archive_source);
        invoke_archive_checkpoint(finishing);
        require_lha_source_current(archive_source);
    });
    require_lha_source_current(archive_source);

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

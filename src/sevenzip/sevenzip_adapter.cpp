#include "sevenzip/sevenzip_adapter.hpp"

#include "core/stream_position.hpp"
#include "lzma/bounded_sdk_allocator.hpp"

#include "core/checksum.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

extern "C" {
#include "7z.h"
#include "7zBuf.h"
#include "7zTypes.h"
}

namespace flitzzip {
namespace {

constexpr std::size_t kSevenZipInputBufferBytes = 256U * 1024U;
constexpr std::size_t kMaxSevenZipNameUtf16Units = kMaxArchivePathBytes + 1U;
constexpr std::uint32_t kMaxSevenZipEntries = kMaxArchiveEntries;
constexpr std::uint64_t kMaxSevenZipTotalFileBytes = kMaxPipelineMemoryBytes;
constexpr std::uint64_t kMaxSevenZipDecoderAllocationBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;

struct SevenZipEntry {
    UInt32 index = 0;
    std::string path;
    bool directory = false;
    std::uint64_t size = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct SevenZipMetadata {
    std::vector<SevenZipEntry> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t path_metadata_bytes = 0;
};

// Purpose: Convert an SDK result code to a stable FlitzZip diagnostic.
// Inputs: `result` is returned by the LZMA SDK C API.
// Outputs: Returns human-readable text without throwing.
std::string sevenzip_result_message(SRes result) {
    switch (result) {
    case SZ_OK:
        return "7z operation completed";
    case SZ_ERROR_DATA:
        return "7z archive data is malformed";
    case SZ_ERROR_MEM:
        return "7z decoder exceeded memory limits";
    case SZ_ERROR_CRC:
        return "7z payload CRC check failed";
    case SZ_ERROR_UNSUPPORTED:
        return "7z archive uses an unsupported compression, encryption, or metadata feature";
    case SZ_ERROR_PARAM:
        return "7z decoder received invalid parameters";
    case SZ_ERROR_INPUT_EOF:
        return "7z archive is truncated";
    case SZ_ERROR_OUTPUT_EOF:
        return "7z decoder output ended unexpectedly";
    case SZ_ERROR_READ:
        return "7z archive read failed";
    case SZ_ERROR_WRITE:
        return "7z output write failed";
    case SZ_ERROR_PROGRESS:
        return "7z operation was cancelled";
    case SZ_ERROR_THREAD:
        return "7z decoder thread failure";
    case SZ_ERROR_ARCHIVE:
        return "7z archive structure is malformed";
    case SZ_ERROR_NO_ARCHIVE:
        return "file is not a 7z archive";
    default:
        return "7z decoder failed with SDK result " + std::to_string(result);
    }
}

// Purpose: Throw the FlitzZip error that corresponds to an SDK result.
// Inputs: `result` is the SDK status and `context` names the operation.
// Outputs: Throws `ArchiveError` unless `result` is `SZ_OK`.
void throw_on_7z_error(SRes result, const char* context) {
    if (result != SZ_OK) {
        throw ArchiveError(std::string(context) + ": " + sevenzip_result_message(result));
    }
}

// Purpose: Add a 7z file size to an archive total with overflow and resource checks.
// Inputs: `total` is the running byte count and `size` is the next file size.
// Outputs: Returns the updated total or throws before overflow/resource exhaustion.
std::uint64_t checked_add_7z_bytes(std::uint64_t total, std::uint64_t size) {
    if (size > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError("7z uncompressed payload byte count overflows");
    }
    total += size;
    if (total > kMaxSevenZipTotalFileBytes) {
        throw ArchiveError("7z uncompressed payload exceeds FlitzZip resource limit");
    }
    return total;
}

// The Windows product reads the same owned, already-pinned regular file;
// the non-Windows reference lane retains its historical stream behavior.
struct SevenZipFileState {
    PinnedSourceFile source;
#ifdef _WIN32
    std::uint64_t position = 0;
#else
    std::ifstream input;
#endif
    std::uint64_t size;
    std::exception_ptr failure;

    explicit SevenZipFileState(PinnedSourceFile pinned) : source(std::move(pinned)), size(source.size()) {}
};

// The SDK pointer is interconvertible with this standard-layout first member.
// The interface and borrowed observer are local to one synchronous SDK call.
struct SevenZipFileStream {
    ISeekInStream vt{};
    SevenZipFileState* state = nullptr;
    const ProgressCheckpoint* checkpoint = nullptr;
};
static_assert(std::is_standard_layout_v<SevenZipFileStream>);
static_assert(std::is_trivially_copyable_v<CLookToRead2>);

// Purpose: Recover the phase-local C++ stream interface from its SDK vtable.
// Inputs: The vtable is the first member of the current SevenZipFileStream.
// Outputs: The original phase-local interface; the file and cache owners outlive the call.
const SevenZipFileStream& sevenzip_stream_from_vtable(ISeekInStreamPtr stream) {
    return *reinterpret_cast<const SevenZipFileStream*>(stream);
}

// Purpose: Read bytes for the LZMA SDK from a C++ input stream.
// Inputs: `stream` is the SDK stream pointer, `buffer` receives bytes, and `size` is in/out byte count.
// Outputs: Mutates `size` with bytes read and returns an SDK status.
SRes sevenzip_stream_read(ISeekInStreamPtr stream, void* buffer, std::size_t* size) noexcept {
    const auto& context = sevenzip_stream_from_vtable(stream);
    auto& self = *context.state;
    const auto requested = *size;
    if (requested == 0) {
        return SZ_OK;
    }
    if (self.failure) {
        *size = 0U;
        return SZ_ERROR_PROGRESS;
    }
    try {
        if (context.checkpoint != nullptr) {
            invoke_archive_checkpoint(*context.checkpoint);
        }
#ifdef _WIN32
        if (buffer == nullptr || self.position > self.size) {
            *size = 0U;
            return SZ_ERROR_PARAM;
        }
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(requested, self.size - self.position));
        auto* const bytes = static_cast<std::uint8_t*>(buffer);
        constexpr std::size_t window_bytes = 64U * 1024U;
        std::size_t copied = 0U;
        while (copied < count) {
            const auto part = std::min(window_bytes, count - copied);
            if (self.source.exact_read_at(self.position + copied, {bytes + copied, part}) != part) {
                throw SecurityError("7z held source short read");
            }
            copied += part;
        }
        self.position += copied;
        *size = copied;
        return SZ_OK;  // Preserve SDK short-read and EOF semantics for an admitted extent.
#else
        self.input.read(static_cast<char*>(buffer), static_cast<std::streamsize>(requested));
        *size = static_cast<std::size_t>(std::max<std::streamsize>(0, self.input.gcount()));
        if (*size == requested || self.input.eof()) {
            self.input.clear();
            return SZ_OK;
        }
        return SZ_ERROR_READ;
#endif
    } catch (...) {
        self.failure = std::current_exception();
        *size = 0U;
        return SZ_ERROR_PROGRESS;
    }
}

// Purpose: Seek the LZMA SDK input stream.
// Inputs: `stream` is the SDK stream pointer, `position` is in/out offset, and `origin` is the seek origin.
// Outputs: Resolves every signed offset without overflow, updates the absolute position, or returns an SDK error.
SRes sevenzip_stream_seek(ISeekInStreamPtr stream, Int64* position, ESzSeek origin) noexcept {
    const auto& context = sevenzip_stream_from_vtable(stream);
    auto& self = *context.state;
    if (self.failure) {
        return SZ_ERROR_PROGRESS;
    }
    try {
        if (context.checkpoint != nullptr) {
            invoke_archive_checkpoint(*context.checkpoint);
        }
        std::uint64_t base = 0;
        if (origin == SZ_SEEK_CUR) {
#ifdef _WIN32
            base = self.position;
#else
            const auto current = self.input.tellg();
            if (current < 0) {
                return SZ_ERROR_READ;
            }
            base = static_cast<std::uint64_t>(current);
#endif
        } else if (origin == SZ_SEEK_END) {
            base = self.size;
        } else if (origin != SZ_SEEK_SET) {
            return SZ_ERROR_PARAM;
        }
        const auto requested = *position;
        const auto target = checked_stream_seek_position(base, requested, self.size);
        if (!target || *target > static_cast<std::uint64_t>(std::numeric_limits<Int64>::max())) {
            return SZ_ERROR_PARAM;
        }
#ifdef _WIN32
        self.position = *target;
#else
        if (*target > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
            return SZ_ERROR_PARAM;
        }
        self.input.clear();
        self.input.seekg(static_cast<std::streamoff>(*target), std::ios::beg);
        if (!self.input) {
            return SZ_ERROR_READ;
        }
#endif
        *position = static_cast<Int64>(*target);
        return SZ_OK;
    } catch (...) {
        self.failure = std::current_exception();
        return SZ_ERROR_PROGRESS;
    }
}

class SevenZipArchive {
  public:
    // Purpose: Open a 7z archive and parse its database through the LZMA SDK.
    // Inputs: The pinned source moves into this owner; checkpoints borrow the observer synchronously.
    // Outputs: Owns the source and SDK stream/database state or throws on open/parse failure.
    explicit SevenZipArchive(PinnedSourceFile source, const ProgressCheckpoint& checkpoint)
        : file_state_(std::move(source)) {
        try {
#ifdef _WIN32
            require_current_source();
#else
            const auto& archive_path = file_state_.source.path();
            file_state_.input.open(archive_path, std::ios::binary);
            if (!file_state_.input) {
                throw ArchiveError("cannot open 7z archive: " + path_diagnostic_utf8(archive_path));
            }
            file_state_.input.seekg(0, std::ios::end);
            const auto end = file_state_.input.tellg();
            if (end < 0) {
                throw ArchiveError("failed to determine 7z archive size: " + path_diagnostic_utf8(archive_path));
            }
            file_state_.size = static_cast<std::uint64_t>(end);
            file_state_.input.seekg(0, std::ios::beg);
#endif
            LookToRead2_CreateVTable(&look_stream_, False);
            look_stream_.buf = static_cast<Byte*>(ISzAlloc_Alloc(&allocator_, kSevenZipInputBufferBytes));
            if (look_stream_.buf == nullptr) {
                throw ArchiveError("7z decoder input buffer exceeds memory limits");
            }
            look_stream_.bufSize = kSevenZipInputBufferBytes;
            LookToRead2_INIT(&look_stream_);

            initialize_crc32_backend();
            SzArEx_Init(&database_);
            database_initialized_ = true;
            call_sdk(checkpoint, "failed to open 7z archive", [&](ILookInStreamPtr stream) {
                return SzArEx_Open(&database_, stream, &allocator_, &allocator_);
            });
            require_current_source();
        } catch (...) {
            cleanup();
            throw;
        }
    }

    SevenZipArchive(const SevenZipArchive&) = delete;
    SevenZipArchive& operator=(const SevenZipArchive&) = delete;

    // Purpose: Release SDK archive resources.
    // Inputs: None.
    // Outputs: Frees decoder buffers and closes the archive stream.
    ~SevenZipArchive() {
        cleanup();
    }

    [[nodiscard]] std::uint64_t source_size() const noexcept {
        return file_state_.source.size();
    }

    // Recheck the held object and its ordinary pathname without reopening the payload.
    // Native source identity is not claimed for the non-Windows reference stream.
    void require_current_source() const {
        if (file_state_.failure) {
            std::rethrow_exception(file_state_.failure);
        }
#ifdef _WIN32
        file_state_.source.require_held_source_current();
        if (!file_state_.source.refers_to_same_file(file_state_.source.path())) {
            throw SecurityError("7z source path identity changed");
        }
        file_state_.source.require_held_source_current();
#endif
    }

    // Purpose: Release all SDK-owned archive resources without throwing.
    // Inputs: None.
    // Outputs: Leaves the wrapper in an empty state suitable for destruction.
    void cleanup() noexcept {
        if (out_buffer_ != nullptr) {
            ISzAlloc_Free(&allocator_, out_buffer_);
            out_buffer_ = nullptr;
        }
        if (database_initialized_) {
            SzArEx_Free(&database_, &allocator_);
            database_initialized_ = false;
        }
        if (look_stream_.buf != nullptr) {
            ISzAlloc_Free(&allocator_, look_stream_.buf);
            look_stream_.buf = nullptr;
        }
    }

    // Purpose: Return the parsed SDK database.
    // Inputs: None.
    // Outputs: Returns a mutable SDK database reference for metadata and extraction.
    CSzArEx& database() {
        return database_;
    }

    // Purpose: Extract one file into the SDK-owned solid-block cache.
    // Inputs: `index` is the 7z file index.
    // Outputs: Returns the decoded byte window for that file or throws on decoder failure.
    std::span<const std::byte> extract_to_cache(UInt32 index, const ProgressCheckpoint& checkpoint) {
        std::size_t offset = 0;
        std::size_t size = 0;
        call_sdk(checkpoint, "failed to extract 7z member", [&](ILookInStreamPtr stream) {
            return SzArEx_Extract(&database_, stream, index, &block_index_, &out_buffer_, &out_buffer_size_, &offset,
                                  &size, &allocator_, &allocator_);
        });
        if (offset > out_buffer_size_ || size > out_buffer_size_ - offset) {
            throw ArchiveError("7z decoder returned an invalid output window");
        }
        return std::span<const std::byte>(reinterpret_cast<const std::byte*>(out_buffer_ + offset), size);
    }

  private:
    template <class Work> void call_sdk(const ProgressCheckpoint& checkpoint, const char* context, Work&& work) {
        // Keep the native interface and its borrowed checkpoint local to this
        // synchronous SDK call. The persistent look buffer owns the allocated
        // bytes and cursor, but never stores a pointer to the phase interface.
        SevenZipFileStream phase_file{
            .vt = {.Read = sevenzip_stream_read, .Seek = sevenzip_stream_seek},
            .state = &file_state_,
            .checkpoint = &checkpoint,
        };
        CLookToRead2 phase_look = look_stream_;
        phase_look.realStream = &phase_file.vt;
        invoke_archive_checkpoint(checkpoint);
        const auto status = std::forward<Work>(work)(&phase_look.vt);
        // The SDK look stream changes only its cursor/size and writes through
        // the existing owned buffer. Preserve those fields even on an SDK error.
        look_stream_.pos = phase_look.pos;
        look_stream_.size = phase_look.size;
        if (file_state_.failure) {
            std::rethrow_exception(file_state_.failure);
        }
        throw_on_7z_error(status, context);
    }

    BoundedSdkAllocator allocator_{kMaxSevenZipDecoderAllocationBytes};
    SevenZipFileState file_state_;
    CLookToRead2 look_stream_{};
    CSzArEx database_{};
    bool database_initialized_ = false;
    UInt32 block_index_ = 0xFFFFFFFFU;
    Byte* out_buffer_ = nullptr;
    std::size_t out_buffer_size_ = 0;
};

// Purpose: Convert a UTF-16 code point to UTF-8.
// Inputs: `code_point` is a valid Unicode scalar value.
// Outputs: Appends UTF-8 bytes to `output`.
void append_utf8_code_point(std::string& output, std::uint32_t code_point) {
    if (code_point <= 0x7FU) {
        output.push_back(static_cast<char>(code_point));
    } else if (code_point <= 0x7FFU) {
        output.push_back(static_cast<char>(0xC0U | (code_point >> 6U)));
        output.push_back(static_cast<char>(0x80U | (code_point & 0x3FU)));
    } else if (code_point <= 0xFFFFU) {
        output.push_back(static_cast<char>(0xE0U | (code_point >> 12U)));
        output.push_back(static_cast<char>(0x80U | ((code_point >> 6U) & 0x3FU)));
        output.push_back(static_cast<char>(0x80U | (code_point & 0x3FU)));
    } else {
        output.push_back(static_cast<char>(0xF0U | (code_point >> 18U)));
        output.push_back(static_cast<char>(0x80U | ((code_point >> 12U) & 0x3FU)));
        output.push_back(static_cast<char>(0x80U | ((code_point >> 6U) & 0x3FU)));
        output.push_back(static_cast<char>(0x80U | (code_point & 0x3FU)));
    }
    if (output.size() > kMaxArchivePathBytes) {
        throw ArchiveError("7z filename exceeds FlitzZip path length limit");
    }
}

// Purpose: Convert a NUL-terminated SDK UTF-16 filename to UTF-8.
// Inputs: `name` contains UTF-16 code units from 7z metadata.
// Outputs: Returns UTF-8 text or throws on invalid surrogate pairs.
std::string utf16_name_to_utf8(const std::vector<UInt16>& name) {
    std::string output;
    std::size_t i = 0;
    while (i < name.size() && name[i] != 0) {
        std::uint32_t code_point = name[i];
        if (code_point >= 0xD800U && code_point <= 0xDBFFU) {
            if ((i + 1U) >= name.size() || name[i + 1U] < 0xDC00U || name[i + 1U] > 0xDFFFU) {
                throw SecurityError("7z filename contains an invalid UTF-16 surrogate pair");
            }
            code_point = 0x10000U + (((code_point - 0xD800U) << 10U) | (name[i + 1U] - 0xDC00U));
            i += 2U;
        } else if (code_point >= 0xDC00U && code_point <= 0xDFFFU) {
            throw SecurityError("7z filename contains an unpaired UTF-16 low surrogate");
        } else {
            ++i;
        }
        append_utf8_code_point(output, code_point);
    }
    return output;
}

// Purpose: Return a validated UTF-8 path for a 7z entry.
// Inputs: `database` is the parsed SDK archive, `index` identifies an entry, and `metadata_bytes` tracks retained
// conversion allocations.
// Outputs: Returns the raw archive path converted to UTF-8 before FlitzZip normalization.
std::string sevenzip_entry_path(const CSzArEx& database, UInt32 index, std::uint64_t& metadata_bytes) {
    const auto units = SzArEx_GetFileNameUtf16(&database, index, nullptr);
    if (units == 0 || units > kMaxSevenZipNameUtf16Units) {
        throw ArchiveError("7z filename exceeds FlitzZip resource limit");
    }
    metadata_bytes = checked_add_archive_path_metadata_bytes(
        metadata_bytes, static_cast<std::uint64_t>(units) * sizeof(UInt16), "7z filename conversion metadata");
    std::vector<UInt16> name(units);
    const auto written = SzArEx_GetFileNameUtf16(&database, index, name.data());
    if (written == 0 || written > name.size() || name.back() != 0) {
        throw ArchiveError("7z filename metadata is malformed");
    }
    auto utf8 = utf16_name_to_utf8(name);
    metadata_bytes = checked_add_archive_path_metadata_bytes(metadata_bytes, utf8.size(), "7z UTF-8 filename metadata");
    return utf8;
}

// Purpose: Detect 7z attributes that FlitzZip does not safely publish.
// Inputs: `database` is the parsed SDK archive, `index` identifies the entry, and `directory` is the decoded entry
// kind. Outputs: Throws for reparse points, devices, or POSIX special-file modes.
void reject_unsupported_7z_attributes(const CSzArEx& database, UInt32 index, bool directory) {
    if (!SzBitWithVals_Check(&database.Attribs, index)) {
        return;
    }
    const auto attributes = database.Attribs.Vals[index];
    constexpr UInt32 kWindowsFileAttributeDevice = 0x00000040U;
    constexpr UInt32 kWindowsFileAttributeReparsePoint = 0x00000400U;
    constexpr UInt32 unsupported_windows = kWindowsFileAttributeDevice | kWindowsFileAttributeReparsePoint;
    if ((attributes & unsupported_windows) != 0) {
        throw SecurityError("7z entry uses unsupported Windows special-file attributes");
    }
    if ((attributes & 0xF0000000U) != 0) {
        const auto posix_type = attributes & 0xF0000000U;
        const auto expected = directory ? 0x40000000U : 0x80000000U;
        if (posix_type != expected) {
            throw SecurityError("7z entry uses unsupported POSIX special-file attributes");
        }
    }
}

// Purpose: Read a 7z entry's optional modification time.
// Inputs: `database` is the parsed SDK archive and `index` selects an entry in that archive.
// Outputs: Returns the defined, representable UTC time or no value.
std::optional<ArchiveTimestamp> sevenzip_modification_time(const CSzArEx& database, UInt32 index) {
    const auto& times = database.MTime;
    if (!times.Vals || !SzBitWithVals_Check(&times, index)) {
        return std::nullopt;
    }
    const auto& stamp = times.Vals[index];
    return archive_timestamp_from_windows_ticks(static_cast<std::uint64_t>(stamp.High) << 32U | stamp.Low);
}

// Purpose: Build and validate FlitzZip metadata from a parsed 7z database.
// Inputs: `database` is the parsed SDK archive.
// Outputs: Returns all entries and total output size after archive-wide path validation.
SevenZipMetadata scan_7z_metadata(CSzArEx& database, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    if (database.NumFiles > kMaxSevenZipEntries) {
        throw ArchiveError("7z entry count exceeds FlitzZip resource limit");
    }
    SevenZipMetadata metadata;
    metadata.entries.reserve(database.NumFiles);
    std::vector<ArchivePathValidationEntry> validation_entries;
    validation_entries.reserve(database.NumFiles);
    for (UInt32 index = 0; index < database.NumFiles; ++index) {
        invoke_archive_checkpoint(checkpoint);
        const bool directory = SzArEx_IsDir(&database, index) != 0;
        reject_unsupported_7z_attributes(database, index, directory);
        const auto path = sevenzip_entry_path(database, index, metadata.path_metadata_bytes);
        const auto normalized = normalize_archive_path_key(path);
        metadata.path_metadata_bytes = checked_add_archive_path_metadata_bytes(
            metadata.path_metadata_bytes, static_cast<std::uint64_t>(normalized.size()) * 2U,
            "7z retained path metadata");
        const auto size = directory ? 0U : SzArEx_GetFileSize(&database, index);
        if (!directory) {
            metadata.total_file_bytes = checked_add_7z_bytes(metadata.total_file_bytes, size);
        }
        metadata.entries.push_back(SevenZipEntry{
            .index = index,
            .path = normalized,
            .directory = directory,
            .size = static_cast<std::uint64_t>(size),
            .modified = sevenzip_modification_time(database, index),
        });
        validation_entries.push_back(ArchivePathValidationEntry{
            .path = normalized,
            .directory = directory,
            .encoding = ArchivePathEncoding::Utf8,
        });
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    return metadata;
}

// Borrow a decoded member until the next SDK cache operation. Size must match the admitted directory metadata.
std::span<const std::byte> checked_7z_payload(SevenZipArchive& archive, const SevenZipEntry& entry,
                                              const ProgressCheckpoint& checkpoint) {
    const auto payload = archive.extract_to_cache(entry.index, checkpoint);
    if (payload.size() != entry.size) {
        throw ArchiveError("7z decoder output size does not match validated metadata: " + entry.path);
    }
    return payload;
}

// Purpose: Validate every 7z file payload before destination writes start.
// Inputs: `archive` owns the SDK state and `metadata` lists validated entries.
// Outputs: Throws on decode/CRC failure or size mismatch. The same pinned archive
// retains the SDK's single-folder cache for publication.
void validate_7z_payloads(SevenZipArchive& archive, const SevenZipMetadata& metadata,
                          const ProgressCheckpoint& checkpoint) {
    for (const auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        if (entry.directory) {
            continue;
        }
        (void)checked_7z_payload(archive, entry, checkpoint);
    }
}

// Purpose: Write one decoded 7z payload through FlitzZip's atomic publication path.
// Inputs: `destination` is the extraction root, `entry` names the UTF-8 target, `payload` contains decoded bytes, and
// `overwrite` controls replacement. Outputs: Publishes the verified file or throws after cleanup.
void publish_7z_payload(const SevenZipArchive& archive, const std::filesystem::path& destination,
                        const SevenZipEntry& entry, std::span<const std::byte> payload, bool overwrite,
                        ProgressState& progress, const ProgressCallback& progress_callback) {
    archive.require_current_source();
    const auto target = safe_join_archive_path(destination, entry.path, ArchivePathEncoding::Utf8);
    auto temporary = reserve_file_publish_target(target);
    try {
        std::ofstream output(temporary.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create temporary 7z extraction target: " + path_diagnostic_utf8(target));
        }
        std::size_t copied = 0U;
        while (copied < payload.size()) {
            publish_progress(progress, progress_callback);
            const auto count = std::min(detail::kStreamConsumerWindowBytes, payload.size() - copied);
            output.write(reinterpret_cast<const char*>(payload.data() + copied), static_cast<std::streamsize>(count));
            if (!output) {
                throw ArchiveError("failed to write temporary 7z extraction target: " + path_diagnostic_utf8(target));
            }
            copied += count;
            progress.add_bytes(count);
        }
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize temporary 7z extraction target: " + path_diagnostic_utf8(target));
        }
        publish_progress(progress, progress_callback);
        archive.require_current_source();
        commit_verified_file(temporary, target, overwrite, entry.modified);
        cleanup_file_publish_target(temporary);
    } catch (...) {
        cleanup_file_publish_target(temporary);
        throw;
    }
}

// Purpose: Extract validated 7z entries to disk.
// Inputs: `archive` owns SDK state, `metadata` contains validated UTF-8 entries, `destination` is the extraction root,
// and `overwrite`/progress fields control publication behavior. Outputs: Writes directories and files below
// `destination`, or throws before leaving untracked temporary files.
void extract_7z_payloads(SevenZipArchive& archive, const SevenZipMetadata& metadata,
                         const std::filesystem::path& destination, bool overwrite,
                         const ProgressCallback& progress_callback) {
    ProgressState progress;
    progress.start(OperationKind::Extract, metadata.total_file_bytes, metadata.entries.size());
    const ProgressCheckpoint checkpoint = [&] { publish_progress(progress, progress_callback); };
    for (const auto& entry : metadata.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination, entry.path, ArchivePathEncoding::Utf8);
        if (entry.directory) {
            archive.require_current_source();
            create_verified_directories(target);
            progress.finish_entry();
            publish_progress(progress, progress_callback);
            continue;
        }
        const auto payload = checked_7z_payload(archive, entry, checkpoint);
        publish_7z_payload(archive, destination, entry, payload, overwrite, progress, progress_callback);
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
}

}  // namespace

ArchiveInventory inspect_7z(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    auto source = pin_source_file(archive_path);
    SevenZipArchive archive(std::move(source), checkpoint);
    auto metadata = scan_7z_metadata(archive.database(), checkpoint);
    ArchiveInventory inventory{.archive_bytes = archive.source_size(),
                               .declared_output_bytes = metadata.total_file_bytes,
                               .members = {},
                               .flzip = {}};
    inventory.members.reserve(metadata.entries.size());
    for (auto& entry : metadata.entries) {
        invoke_archive_checkpoint(checkpoint);
        inventory.members.push_back({std::move(entry.path), entry.directory, entry.size});
    }
    archive.require_current_source();
    return inventory;
}

OperationStats verify_7z(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    auto source = pin_source_file(archive_path);
    const auto preparing =
        make_archive_phase_checkpoint(borrow_archive_progress_callback(std::cref(progress_callback)),
                                      {.operation = OperationKind::Verify, .current_entry = {}, .note = "Validating"});
    SevenZipArchive archive(std::move(source), preparing);
    const auto metadata = scan_7z_metadata(archive.database(), preparing);

    ProgressState progress;
    progress.start(OperationKind::Verify, metadata.total_file_bytes, metadata.entries.size());
    const ProgressCheckpoint checkpoint = [&] { publish_progress(progress, progress_callback); };
    invoke_archive_checkpoint(checkpoint);
    for (const auto& entry : metadata.entries) {
        progress.set_current(entry.path);
        invoke_archive_checkpoint(checkpoint);
        if (!entry.directory) {
            progress.add_bytes(checked_7z_payload(archive, entry, checkpoint).size());
        }
        progress.finish_entry();
        invoke_archive_checkpoint(checkpoint);
    }
    archive.require_current_source();
    OperationStats stats;
    stats.input_bytes = archive.source_size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

namespace {

enum class PayloadValidation { BeforeWriting, DuringWriting };
enum class StagedCompletion { Context, ExplicitCompatibility };

// Purpose: Extract 7z payloads and modification times using the selected validation policy.
// Inputs: `archive_path` names the source, `output` supplies publication policy, `validation` selects when to
// check decoded bytes, and `progress_callback` observes or cancels the operation. Explicit compatibility staging
// retains its finishing checkpoints before handing directory metadata to the caller's live transaction.
// Outputs: Returns statistics after payload publication and directory metadata handoff.
OperationStats extract_7z_impl(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                               PayloadValidation validation, const ProgressCallback& progress_callback,
                               StagedCompletion completion = StagedCompletion::Context) {
    const auto started = std::chrono::steady_clock::now();
    auto archive_source = pin_source_file(archive_path);
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    SevenZipArchive archive(std::move(archive_source), validation_checkpoint);
    const auto metadata = scan_7z_metadata(archive.database(), validation_checkpoint);
    if (validation == PayloadValidation::BeforeWriting) {
        validate_7z_payloads(archive, metadata, validation_checkpoint);
    }
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(metadata.entries.size());
        for (const auto& entry : metadata.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            materialization_paths.push_back({.path = entry.path, .encoding = ArchivePathEncoding::Utf8});
        }
        validate_archive_materialization_paths(materialization_paths);
    }
    auto timestamps =
        collect_archive_directory_timestamps(metadata.entries, output, &SevenZipEntry::path, validation_checkpoint);
    archive.require_current_source();
    create_verified_directories(output.directory);
    extract_7z_payloads(archive, metadata, output.directory, output.overwrite, progress_callback);
    const auto observer = borrow_archive_progress_callback(std::cref(progress_callback));
    const auto finishing =
        make_archive_finishing_checkpoint(observer, metadata.total_file_bytes, metadata.entries.size());
    const auto finish = [&] {
        archive.require_current_source();
        invoke_archive_checkpoint(finishing);
        archive.require_current_source();
    };
    if (completion == StagedCompletion::ExplicitCompatibility) {
        // Preserve the explicit staged API's cancellable per-directory finishing boundary without writing private
        // directory times. The final transaction applies the dates after merge and honors its overwrite policy.
        for (std::size_t index = 0; index < timestamps.size(); ++index) {
            finish();
        }
    }
    publish_archive_directory_timestamps(output, std::move(timestamps), finish);
    archive.require_current_source();

    OperationStats stats;
    stats.input_bytes = archive.source_size();
    stats.output_bytes = metadata.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(metadata.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace

OperationStats extract_7z(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                          bool overwrite, const ProgressCallback& progress_callback) {
    return extract_7z_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback);
}

OperationStats extract_7z_staged(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 DirectoryPublishTransaction& staging,
                                 const ProgressCallback& progress_callback) {
    if (!staging.owns_staging_directory(destination)) {
        throw ArchiveError("7z staging destination does not match an active publication transaction");
    }
    return extract_7z_impl(archive_path, {.directory = destination, .staging = &staging},
                           PayloadValidation::DuringWriting, progress_callback,
                           StagedCompletion::ExplicitCompatibility);
}

OperationStats extract_7z_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                     const ProgressCallback& progress_callback) {
    if (output.staging && !output.staging->owns_staging_directory(output.directory)) {
        throw ArchiveError("7z staging destination does not match an active publication transaction");
    }
    const auto validation = output.staging ? PayloadValidation::DuringWriting : PayloadValidation::BeforeWriting;
    return extract_7z_impl(archive_path, output, validation, progress_callback);
}

}  // namespace flitzzip

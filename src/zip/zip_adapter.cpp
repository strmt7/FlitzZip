#include "zip/zip_adapter.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_size.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <exception>
#include <fstream>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <ostream>
#include <string_view>
#include <sys/stat.h>
#include <sys/utime.h>
#include <windows.h>

#include "miniz.h"

namespace flitzzip {
namespace {

// Purpose: Encode a native file path for miniz's UTF-8 Windows stdio boundary.
// Inputs: `path` identifies a filesystem object and may exceed the legacy Windows path limit.
// Outputs: Returns an absolute, extended-length UTF-8 path with native separators.
std::string zip_filesystem_path(const std::filesystem::path& path) {
    const auto text = std::filesystem::path(windows_api_path(path)).u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

// Select a version 1 Unicode Path field only when its checksum still matches the stored filename.
std::string_view zip_unicode_path(mz_zip_archive& zip, mz_uint index, std::string_view raw_name) {
    constexpr mz_uint unicode_path_id = 0x7075;
    constexpr mz_uint block_header_bytes = 4;
    constexpr mz_uint version_and_crc_bytes = 5;
    mz_uint remaining = 0;
    const auto* field = flitzzip_mz_zip_reader_central_extra(&zip, index, &remaining);
    std::optional<mz_ulong> name_crc;
    while (remaining >= block_header_bytes) {
        const auto id = MZ_READ_LE16(field);
        const auto size = MZ_READ_LE16(field + 2);
        field += block_header_bytes;
        remaining -= block_header_bytes;
        if (size > remaining) {
            break;
        }
        if (id == unicode_path_id && size > version_and_crc_bytes && field[0] == 1) {
            if (!name_crc) {
                name_crc = mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const mz_uint8*>(raw_name.data()), raw_name.size());
            }
            if (MZ_READ_LE32(field + 1) == *name_crc) {
                return {reinterpret_cast<const char*>(field + version_and_crc_bytes), size - version_and_crc_bytes};
            }
        }
        field += size;
        remaining -= size;
    }
    return {};
}

// Decode an admitted central name using its selected encoding before path validation.
std::string decode_zip_name(std::string_view name, bool utf8) {
    std::wstring decoded(name.size(), L'\0');
    const auto count =
        MultiByteToWideChar(utf8 ? CP_UTF8 : 437U, utf8 ? MB_ERR_INVALID_CHARS : 0U, name.data(),
                            static_cast<int>(name.size()), decoded.data(), static_cast<int>(decoded.size()));
    if (count == 0) {
        throw ArchiveError("cannot decode ZIP filename in its declared encoding");
    }
    decoded.resize(static_cast<std::size_t>(count));
    return path_diagnostic_utf8(std::filesystem::path(decoded));
}

// Purpose: Add ZIP metadata byte counters while enforcing FlitzZip's extracted-output cap.
// Inputs: `lhs` and `rhs` are uncompressed byte counters from ZIP central directory metadata.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound or resource-limit excess.
std::uint64_t checked_add_zip_bytes(std::uint64_t lhs, std::uint64_t rhs) {
    return checked_add_extracted_output_bytes(lhs, rhs, "ZIP uncompressed payload");
}

struct ZipScanResult {
    std::vector<ArchivePathValidationEntry> paths;
    std::uint64_t total_bytes = 0;
};

// Purpose: Read complete ZIP member names without the diagnostic stat structure's 511-byte truncation.
// Inputs: `zip` is an initialized reader and `index` selects an entry.
// Outputs: Returns raw filename bytes or throws before accepting empty, embedded-NUL, or over-budget names.
std::string zip_full_entry_name(mz_zip_archive& zip, mz_uint index) {
    const auto size = mz_zip_reader_get_filename(&zip, index, nullptr, 0);
    if (size <= 1U || size - 1U > kMaxArchivePathBytes) {
        throw ArchiveError("ZIP filename is empty or exceeds FlitzZip resource limits");
    }
    std::string name(size, '\0');
    if (mz_zip_reader_get_filename(&zip, index, name.data(), size) != size) {
        throw ArchiveError("failed to read complete ZIP filename");
    }
    name.pop_back();
    if (name.find('\0') != std::string::npos) {
        throw SecurityError("ZIP filename contains an embedded NUL");
    }
    return name;
}

// Purpose: Apply one metadata admission policy to ZIP extraction, inspection and read-only verification.
// Inputs: `zip` is an initialized reader containing untrusted central-directory entries.
// Outputs: Returns bounded decoded paths and byte totals, or throws before output on unsupported or unsafe metadata.
ZipScanResult scan_zip_entries(mz_zip_archive& zip, const ProgressCheckpoint& checkpoint = {}) {
    const auto file_count = mz_zip_reader_get_num_files(&zip);
    if (file_count > kMaxArchiveEntries) {
        throw ArchiveError("ZIP entry count exceeds FlitzZip resource limit");
    }
    ZipScanResult result;
    std::uint64_t path_bytes = 0;
    result.paths.reserve(file_count);
    for (mz_uint i = 0; i < file_count; ++i) {
        invoke_archive_checkpoint(checkpoint);
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
            throw ArchiveError("failed to read ZIP entry metadata");
        }
        if (!stat.m_is_supported) {
            throw ArchiveError("ZIP entry uses an unsupported method or encryption");
        }
        if (!stat.m_is_directory) {
            result.total_bytes = checked_add_zip_bytes(result.total_bytes, stat.m_uncomp_size);
        }
        constexpr mz_uint16 utf8_flag = 1U << 11U;
        const auto raw_name = zip_full_entry_name(zip, i);
        const bool utf8 = (stat.m_bit_flag & utf8_flag) != 0U;
        const auto unicode_path = utf8 ? std::string_view{} : zip_unicode_path(zip, i, raw_name);
        auto name = unicode_path.empty() ? decode_zip_name(raw_name, utf8) : decode_zip_name(unicode_path, true);
        path_bytes = checked_add_archive_path_metadata_bytes(path_bytes, name.size(), "ZIP decoded filename metadata");
        result.paths.push_back({
            .path = std::move(name),
            .directory = stat.m_is_directory != 0,
            .encoding = ArchivePathEncoding::Utf8,
        });
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(result.paths);
    return result;
}

// Borrow the pinned ZIP reader during inventory validation. After two successive
// local headers share an aligned window, retain one window for small reads there.
// Sparse entries and requests crossing the window use the original callback.
class ZipInspectionReads {
  public:
    explicit ZipInspectionReads(mz_zip_archive& zip) noexcept
        : zip_(zip), original_read_(zip.m_pRead), original_context_(zip.m_pIO_opaque) {
        zip_.m_pRead = read_cached;
        zip_.m_pIO_opaque = this;
    }

    ZipInspectionReads(const ZipInspectionReads&) = delete;
    ZipInspectionReads& operator=(const ZipInspectionReads&) = delete;

    ~ZipInspectionReads() {
        zip_.m_pRead = original_read_;
        zip_.m_pIO_opaque = original_context_;
    }

    void begin_entry(mz_uint64 header_offset) noexcept {
        const auto start = header_offset - header_offset % window_bytes;
        active_ = header_window_ == start;
        header_window_ = start;
        if (active_ && !allocation_attempted_) {
            allocation_attempted_ = true;
            bytes_.reset(new (std::nothrow) unsigned char[window_bytes]);
        }
    }

  private:
    static constexpr std::size_t window_bytes = 4U * 1024U;

    static std::size_t read_cached(void* context, mz_uint64 offset, void* output, std::size_t size) noexcept {
        return static_cast<ZipInspectionReads*>(context)->read(offset, output, size);
    }

    std::size_t read(mz_uint64 offset, void* output, std::size_t size) noexcept {
        if (size == 0) {
            return 0;
        }
        if (!active_ || !bytes_ || offset >= zip_.m_archive_size || offset < *header_window_) {
            return original_read_(original_context_, offset, output, size);
        }
        const auto within = offset - *header_window_;
        if (within >= window_bytes || size > window_bytes - within) {
            return original_read_(original_context_, offset, output, size);
        }
        if (loaded_window_ != header_window_) {
            loaded_window_ = header_window_;
            const auto length =
                static_cast<std::size_t>(std::min<mz_uint64>(window_bytes, zip_.m_archive_size - *header_window_));
            loaded_bytes_ = original_read_(original_context_, *header_window_, bytes_.get(), length);
        }
        if (within > loaded_bytes_ || size > loaded_bytes_ - within) {
            return original_read_(original_context_, offset, output, size);
        }
        std::memcpy(output, bytes_.get() + static_cast<std::size_t>(within), size);
        return size;
    }

    mz_zip_archive& zip_;
    mz_file_read_func original_read_;
    void* original_context_;
    std::unique_ptr<unsigned char[]> bytes_;
    std::optional<mz_uint64> header_window_;
    std::optional<mz_uint64> loaded_window_;
    std::size_t loaded_bytes_ = 0;
    bool active_ = false;
    bool allocation_attempted_ = false;
};

// Read the local-header contract used by ZIP verify and inventory.
mz_zip_archive_file_stat checked_zip_entry_headers(mz_zip_archive& zip, mz_uint i, const std::string& path,
                                                   ZipInspectionReads* inspection_reads = nullptr) {
    mz_zip_archive_file_stat stat{};
    const bool found = mz_zip_reader_file_stat(&zip, i, &stat) != 0;
    if (found && inspection_reads) {
        inspection_reads->begin_entry(stat.m_local_header_ofs);
    }
    if (!found || !mz_zip_validate_file(&zip, i, MZ_ZIP_FLAG_VALIDATE_HEADERS_ONLY)) {
        throw ArchiveError("ZIP entry headers failed verification: " + path);
    }
    return stat;
}

// One synchronous Miniz call borrows these owners. Read boundaries retain the
// pinned source's exact length; progress describes the preceding completed input
// window. Exceptions are latched until the C writer has released its workspaces.
struct ZipCompressionInput {
    std::ifstream& source;
    ProgressState& progress;
    const ProgressCallback& callback;
    std::uint64_t expected_bytes = 0;
    std::uint64_t read_bytes = 0;
    std::exception_ptr failure;
};

std::size_t read_zip_compression(void* opaque, mz_uint64 offset, void* buffer, std::size_t size) noexcept {
    auto& input = *static_cast<ZipCompressionInput*>(opaque);
    if (input.failure) {
        return 0;
    }
    try {
        if (offset != input.read_bytes || offset > input.expected_bytes) {
            throw ArchiveError("ZIP source read offset is inconsistent");
        }
        publish_progress(input.progress, input.callback);
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(
            {size, input.expected_bytes - offset, static_cast<std::uint64_t>(MZ_ZIP_MAX_IO_BUF_SIZE)}));
        if (count == 0U) {
            return 0;
        }
        input.source.read(static_cast<char*>(buffer), static_cast<std::streamsize>(count));
        if (!input.source || input.source.gcount() != static_cast<std::streamsize>(count)) {
            throw ArchiveError("failed to read ZIP source bytes");
        }
        input.read_bytes += count;
        input.progress.add_bytes(count);
        return count;
    } catch (...) {
        input.failure = std::current_exception();
        return 0;
    }
}

// Preserve add_file's stat64 timestamp, flags and I/O partition while exposing
// bounded progress/cancellation. The caller retains the manifest source lock.
// Neither an observer exception nor an incomplete source can publish an entry.
void add_zip_source(mz_zip_archive& zip, const ManifestEntry& entry, int effort, ProgressState& progress,
                    const ProgressCallback& callback) {
    const auto path = windows_api_path(entry.source_path);
    struct __stat64 metadata{};
    if (_wstat64(path.c_str(), &metadata) != 0) {
        throw ArchiveError("cannot read ZIP source metadata: " + entry.archive_path);
    }
    std::ifstream source(std::filesystem::path(path), std::ios::binary);
    if (!source) {
        throw ArchiveError("cannot open ZIP source: " + entry.archive_path);
    }
    const MZ_TIME_T modified_time = metadata.st_mtime;
    ZipCompressionInput input{source, progress, callback, entry.size};
    const auto added = mz_zip_writer_add_read_buf_callback(&zip, entry.archive_path.c_str(), read_zip_compression,
                                                           &input, entry.size, &modified_time, nullptr, 0,
                                                           static_cast<mz_uint>(effort), nullptr, 0, nullptr, 0);
    if (input.failure) {
        std::rethrow_exception(input.failure);
    }
    if (!added || input.read_bytes != entry.size) {
        throw ArchiveError("failed to add ZIP file: " + entry.archive_path);
    }
}

// The optional borrowed sink selects extraction; explicit null selects read-only
// verification. All owners outlive the synchronous C decoder and exception replay.
struct ZipDecodedOutput {
    ProgressState& progress;
    const ProgressCallback& callback;
    std::ostream* sink;
    std::uint64_t expected_bytes = 0;
    std::uint64_t decoded_bytes = 0;
    std::exception_ptr failure;
};

// Purpose: Consume bounded decoded windows and report progress without unwinding through the C library.
// Inputs: Synchronous state and decoded bytes; a non-null sink borrows a live writable output stream.
// Outputs: Returns the accepted size, or latches an exception and returns zero for the C caller to stop cleanly.
std::size_t consume_zip_decoded_output(void* opaque, mz_uint64 offset, const void* bytes, std::size_t size) noexcept {
    auto& output = *static_cast<ZipDecodedOutput*>(opaque);
    if (output.failure) {
        return 0;
    }
    try {
        if (offset != output.decoded_bytes || offset > output.expected_bytes || size > output.expected_bytes - offset) {
            throw ArchiveError("ZIP decoded payload exceeds its declared size");
        }
        if (output.sink != nullptr && size != 0U) {
            if (size > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max())) {
                throw ArchiveError("ZIP decoded window exceeds stream limits");
            }
            output.sink->write(static_cast<const char*>(bytes), static_cast<std::streamsize>(size));
            if (!*output.sink) {
                throw ArchiveError("failed to write decoded ZIP output");
            }
        }
        output.decoded_bytes += size;
        output.progress.add_bytes(size);
        publish_progress(output.progress, output.callback);
        return size;
    } catch (...) {
        output.failure = std::current_exception();
        return 0;
    }
}

// Decode only into a reserved private file. Close and check output before
// restoring the archived timestamp through a wide path, then let the caller
// perform its existing guarded publication. C/observer failures publish nothing.
void write_zip_member(mz_zip_archive& zip, mz_uint index, const mz_zip_archive_file_stat& metadata,
                      const std::filesystem::path& temporary, ProgressState& progress,
                      const ProgressCallback& callback) {
    std::ofstream sink(temporary, std::ios::binary | std::ios::trunc);
    if (!sink) {
        throw ArchiveError("cannot open private ZIP output");
    }
    ZipDecodedOutput output{
        .progress = progress, .callback = callback, .sink = &sink, .expected_bytes = metadata.m_uncomp_size};
    const bool decoded = mz_zip_reader_extract_to_callback(&zip, index, consume_zip_decoded_output, &output, 0) != 0;
    if (output.failure) {
        std::rethrow_exception(output.failure);
    }
    if (!decoded || output.decoded_bytes != metadata.m_uncomp_size) {
        throw ArchiveError("failed to decode ZIP entry payload");
    }
    sink.close();
    if (!sink) {
        throw ArchiveError("failed to close private ZIP output");
    }
    struct __utimbuf64 times{metadata.m_time, metadata.m_time};
    if (_wutime64(temporary.c_str(), &times) != 0) {
        throw ArchiveError("failed to restore ZIP entry timestamp");
    }
}

}  // namespace

// Purpose: Create a standard ZIP archive from one or more source paths.
// Inputs: `sources`, `output_archive`, `compression_level`, and `progress_callback` describe the run;
// `verify_after_write` enables read-back of private output before publication.
// Outputs: Publishes a ZIP and returns telemetry, or preserves the destination on prepublication failure/cancellation.
OperationStats compress_zip(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive, int compression_level,
                            const ProgressCallback& progress_callback, bool verify_after_write) {
    if (compression_level < kMinCompressionLevel || compression_level > kMaxCompressionLevel) {
        throw ArchiveError("ZIP compression level must be between 1 and 9");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(sources, output_archive);
    ProgressState progress;
    progress.start(OperationKind::Compress, manifest.total_file_bytes, manifest.entries.size());

    FilePublishTransaction publication(output_archive);
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_file(&zip, zip_filesystem_path(publication.staging_path()).c_str(), 0)) {
        throw ArchiveError("cannot create ZIP archive: " + path_diagnostic_utf8(output_archive));
    }
    bool finalized = false;
    std::uint64_t output_bytes = 0;
    try {
        for (const auto& entry : manifest.entries) {
            progress.set_current(entry.archive_path);
            publish_progress(progress, progress_callback);
            if (entry.directory) {
                const auto name = entry.archive_path.ends_with('/') ? entry.archive_path : entry.archive_path + "/";
                if (!mz_zip_writer_add_mem(&zip, name.c_str(), nullptr, 0, MZ_NO_COMPRESSION)) {
                    throw ArchiveError("failed to add ZIP directory: " + entry.archive_path);
                }
                progress.finish_entry();
                continue;
            }
            const auto source_lock = lock_manifest_source(entry);
            add_zip_source(zip, entry, compression_level, progress, progress_callback);
            progress.finish_entry();
        }
        if (!mz_zip_writer_finalize_archive(&zip)) {
            throw ArchiveError("failed to finalize ZIP archive");
        }
        finalized = true;
        if (!mz_zip_writer_end(&zip)) {
            throw ArchiveError("failed to close ZIP archive");
        }
        if (verify_after_write) {
            static_cast<void>(verify_zip(publication.staging_path(), progress_callback));
        }
        output_bytes = regular_file_size(publication.staging_path());
        publication.commit(true);
    } catch (...) {
        if (!finalized) {
            mz_zip_writer_end(&zip);
        }
        throw;
    }

    OperationStats stats;
    stats.input_bytes = manifest.total_file_bytes;
    stats.output_bytes = output_bytes;
    stats.entries = manifest.entries.size();
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

ArchiveInventory inspect_zip(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint) {
    const auto source = pin_source_file(archive_path);
    invoke_archive_checkpoint(checkpoint);
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_file(&zip, zip_filesystem_path(source.path()).c_str(),
                                 MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)) {
        throw ArchiveError("cannot open ZIP archive: " + path_diagnostic_utf8(archive_path));
    }
    const std::unique_ptr<mz_zip_archive, decltype(&mz_zip_reader_end)> cleanup(&zip, mz_zip_reader_end);
    auto scan = scan_zip_entries(zip, checkpoint);
    ArchiveInventory inventory{.archive_bytes = source.size(), .declared_output_bytes = scan.total_bytes};
    inventory.members.reserve(scan.paths.size());
    ZipInspectionReads inspection_reads(zip);
    for (mz_uint i = 0; i < scan.paths.size(); ++i) {
        invoke_archive_checkpoint(checkpoint);
        auto& member = scan.paths[i];
        const auto stat = checked_zip_entry_headers(zip, i, member.path, &inspection_reads);
        member.path = normalize_archive_path_key(member.path);
        inventory.members.push_back(
            {std::move(member.path), member.directory, member.directory ? 0U : stat.m_uncomp_size});
    }
    return inventory;
}

// Purpose: Validate ZIP metadata and decoded CRC/size without creating extraction files.
// Inputs: `requested_archive` stays pinned throughout verification; `progress_callback` may cancel at bounded decode
// checkpoints. Outputs: Returns verification telemetry or propagates a format, resource, path, decoder, or callback
// failure.
OperationStats verify_zip(const std::filesystem::path& requested_archive, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    const auto& archive_path = archive_source.path();
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_file(&zip, zip_filesystem_path(archive_path).c_str(),
                                 MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)) {
        throw ArchiveError("cannot open ZIP archive: " + path_diagnostic_utf8(archive_path));
    }
    try {
        const auto scan = scan_zip_entries(zip);
        ProgressState progress;
        progress.start(OperationKind::Verify, scan.total_bytes, scan.paths.size());
        publish_progress(progress, progress_callback);
        for (mz_uint i = 0; i < scan.paths.size(); ++i) {
            const auto& entry = scan.paths[i];
            progress.set_current(entry.path);
            publish_progress(progress, progress_callback);
            const auto stat = checked_zip_entry_headers(zip, i, entry.path);
            ZipDecodedOutput output{.progress = progress,
                                    .callback = progress_callback,
                                    .sink = nullptr,
                                    .expected_bytes = stat.m_uncomp_size};
            const bool decoded =
                mz_zip_reader_extract_to_callback(&zip, i, consume_zip_decoded_output, &output, 0) != 0;
            if (output.failure) {
                std::rethrow_exception(output.failure);
            }
            if (!decoded || output.decoded_bytes != stat.m_uncomp_size ||
                (stat.m_uncomp_size == 0 && stat.m_crc32 != 0)) {
                throw ArchiveError("ZIP entry payload failed verification: " + entry.path);
            }
            progress.finish_entry();
            publish_progress(progress, progress_callback);
        }
        OperationStats stats;
        stats.input_bytes = archive_source.size();
        stats.output_bytes = scan.total_bytes;
        stats.entries = scan.paths.size();
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        mz_zip_reader_end(&zip);
        return stats;
    } catch (...) {
        mz_zip_reader_end(&zip);
        throw;
    }
}

// Purpose: Extract a standard ZIP archive with FlitzZip path safety and verified final-file publication.
// Inputs: `requested_archive` stays pinned through publication; destination, overwrite and progress_callback select
// extraction. Outputs: Restores verified ZIP entries into `destination` and returns operation telemetry, or throws on
// validation failure.
OperationStats extract_zip(const std::filesystem::path& requested_archive, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    const auto& archive_path = archive_source.path();
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_file(&zip, zip_filesystem_path(archive_path).c_str(),
                                 MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)) {
        throw ArchiveError("cannot open ZIP archive: " + path_diagnostic_utf8(archive_path));
    }
    try {
        const auto scan = scan_zip_entries(zip);
        const auto file_count = mz_zip_reader_get_num_files(&zip);

        create_verified_directories(destination);
        ProgressState progress;
        progress.start(OperationKind::Extract, scan.total_bytes, file_count);

        for (mz_uint i = 0; i < file_count; ++i) {
            mz_zip_archive_file_stat stat{};
            if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
                throw ArchiveError("failed to read ZIP entry metadata");
            }
            const auto& name = scan.paths[i].path;
            progress.set_current(name);
            publish_progress(progress, progress_callback);
            const auto target = safe_join_archive_path(destination, name, ArchivePathEncoding::Utf8);
            if (mz_zip_reader_is_file_a_directory(&zip, i)) {
                create_verified_directories(target);
                progress.finish_entry();
                continue;
            }
            if (!overwrite && std::filesystem::exists(target)) {
                throw SecurityError("refusing to overwrite existing ZIP extraction target: " +
                                    path_diagnostic_utf8(target));
            }
            // Miniz extracts to a private same-directory target first; only verified output is published.
            const auto temporary_target = reserve_file_publish_target(target);
            bool temporary_active = true;
            try {
                write_zip_member(zip, i, stat, temporary_target.file, progress, progress_callback);
                commit_verified_file(temporary_target, target, overwrite);
                cleanup_file_publish_target(temporary_target);
                temporary_active = false;
            } catch (...) {
                if (temporary_active) {
                    // Remove only FlitzZip's known temporary payload and its private directory.
                    cleanup_file_publish_target(temporary_target);
                }
                throw;
            }
            progress.finish_entry();
        }
        mz_zip_reader_end(&zip);

        OperationStats stats;
        stats.input_bytes = archive_source.size();
        stats.output_bytes = scan.total_bytes;
        stats.entries = file_count;
        stats.gpu_used = false;
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        return stats;
    } catch (...) {
        mz_zip_reader_end(&zip);
        throw;
    }
}

}  // namespace flitzzip

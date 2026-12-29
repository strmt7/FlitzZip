#include "gzip/gzip_adapter.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/result.hpp"
#include "core/standalone_stream_writer.hpp"
#include "core/stream_archive_path.hpp"
#include "gzip/gzip_stream.hpp"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>

namespace flitzzip {
namespace {

constexpr std::size_t kGzipBufferBytes = 64U * 1024U;

// Purpose: Obtain the representable MTIME value for a standalone Gzip source.
// Inputs: `source` is the borrowed pinned regular file being compressed.
// Outputs: Returns whole Unix seconds or zero when absent, unsupported, or outside the field's range.
std::uint32_t gzip_source_modification_seconds(const PinnedSourceFile& source) {
#ifdef _WIN32
    const auto modified = archive_timestamp_from_windows_ticks(source.windows_modification_ticks());
    if (!modified) {
        return 0;
    }
    const auto utc = *modified;
#else
    std::error_code error;
    const auto modified = std::filesystem::last_write_time(source.path(), error);
    if (error) {
        return 0;
    }
    const auto utc = std::chrono::file_clock::to_sys(modified);
#endif
    const auto seconds = std::chrono::floor<std::chrono::seconds>(utc).time_since_epoch().count();
    return seconds > 0 && seconds <= std::numeric_limits<std::uint32_t>::max() ? static_cast<std::uint32_t>(seconds)
                                                                               : 0U;
}

}  // namespace

// Encode the admitted file with its usual window size and optionally verify the closed stream before replacement.
OperationStats create_gzip_archive(const std::vector<std::filesystem::path>& sources,
                                   const std::filesystem::path& output_archive, const CompressOptions& options,
                                   const ProgressCallback& progress_callback) {
    const auto& source = detail::single_stream_source(sources, "Gzip");
    detail::validate_stream_compression_level(options.compression_level, "Gzip");
    return detail::write_standalone_stream<GzipInputStream, kGzipBufferBytes>(
        source, output_archive, "Gzip", options.verify_after_write, progress_callback,
        [&](const std::filesystem::path& staged, const PinnedSourceFile& pinned) {
            return GzipOutputStream(staged, options.compression_level, gzip_source_modification_seconds(pinned));
        });
}

// Preserve the regular-file creation API and its compression-level contract.
OperationStats compress_gzip_file(const std::filesystem::path& source_file, const std::filesystem::path& output_archive,
                                  int compression_level, const ProgressCallback& progress_callback) {
    return create_gzip_archive({source_file}, output_archive, {.compression_level = compression_level},
                               progress_callback);
}

// Create one stream with the caller's compression level.
OperationStats compress_gzip(const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive, int compression_level,
                             const ProgressCallback& progress_callback) {
    return create_gzip_archive(sources, output_archive, {.compression_level = compression_level}, progress_callback);
}

// Purpose: Extract all Gzip members as one file with verified framing and checksums.
// Inputs: `archive_path`, `destination`, overwrite policy, and synchronous progress callback describe the operation.
// Outputs: Publishes the validated file and returns statistics, or throws without publishing incomplete output.
OperationStats extract_gzip_file(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto entry_name = single_stream_entry_name(archive_path, {{".gz", ""}});
    ProgressState progress;
    progress.start(OperationKind::Extract, 0, 1);
    progress.set_current(entry_name);
    GzipInputStream input(archive_path, make_archive_progress_checkpoint(progress, progress_callback));
    validate_single_stream_materialization_name(entry_name);
    create_verified_directories(destination);
    const auto target = safe_join_archive_path(destination, entry_name, ArchivePathEncoding::Utf8);
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing Gzip extraction target: " + path_diagnostic_utf8(target));
    }

    progress.start(OperationKind::Extract, input.compressed_payload_bytes(), 1);
    progress.set_current(entry_name);
    publish_progress(progress, progress_callback);
    FilePublishTransaction publication(target);
    std::ofstream output(publication.staging_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create Gzip extraction target: " + path_diagnostic_utf8(target));
    }
    std::uint64_t reported_payload_bytes = 0;
    for (;;) {
        std::size_t bytes_read = 0U;
        try {
            bytes_read = input.transfer_to(output, kGzipBufferBytes);
        } catch (const std::ios_base::failure&) {
            if (output) {
                throw;
            }
            throw ArchiveError("failed to write Gzip extraction target: " + path_diagnostic_utf8(target));
        }
        const auto payload_read = input.compressed_payload_read_bytes();
        progress.add_bytes(payload_read - reported_payload_bytes);
        reported_payload_bytes = payload_read;
        publish_progress(progress, progress_callback);
        if (bytes_read == 0U) {
            break;
        }
    }
    input.finish();
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize Gzip extraction target: " + path_diagnostic_utf8(target));
    }
    const auto seconds = input.modification_seconds();
    publication.commit(overwrite, seconds == 0 ? std::nullopt : archive_timestamp_from_posix(seconds, 0));
    progress.finish_entry();
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = input.input_bytes();
    stats.output_bytes = input.output_bytes();
    stats.entries = 1;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

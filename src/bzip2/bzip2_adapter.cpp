#include "bzip2/bzip2_adapter.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/result.hpp"
#include "core/standalone_stream_writer.hpp"
#include "core/stream_archive_path.hpp"
#include "bzip2/bzip2_stream.hpp"

#include <chrono>
#include <cstdint>
#include <fstream>

namespace flitzzip {
namespace {

constexpr std::size_t kBzip2BufferBytes = 64U * 1024U;

}  // namespace

// Encode the admitted file with its usual window size and optionally verify the closed stream before replacement.
OperationStats create_bzip2_archive(const std::vector<std::filesystem::path>& sources,
                                    const std::filesystem::path& output_archive, const CompressOptions& options,
                                    const ProgressCallback& progress_callback) {
    const auto& source = detail::single_stream_source(sources, "Bzip2");
    detail::validate_stream_compression_level(options.compression_level, "Bzip2");
    return detail::write_standalone_stream<Bzip2InputStream, kBzip2BufferBytes>(
        source, output_archive, "Bzip2", options.verify_after_write, progress_callback,
        [&](const std::filesystem::path& staged, const PinnedSourceFile&) {
            return Bzip2OutputStream(staged, options.compression_level);
        });
}

// Preserve the regular-file creation API and its compression-level contract.
OperationStats compress_bzip2_file(const std::filesystem::path& source_file,
                                   const std::filesystem::path& output_archive, int compression_level,
                                   const ProgressCallback& progress_callback) {
    return create_bzip2_archive({source_file}, output_archive, {.compression_level = compression_level},
                                progress_callback);
}

// Create one stream with the caller's compression level.
OperationStats compress_bzip2(const std::vector<std::filesystem::path>& sources,
                              const std::filesystem::path& output_archive, int compression_level,
                              const ProgressCallback& progress_callback) {
    return create_bzip2_archive(sources, output_archive, {.compression_level = compression_level}, progress_callback);
}

// Purpose: Decode a Bzip2 source held immutable through verified file publication.
// Inputs: archive_path is admitted before destination creation; destination, overwrite and progress_callback select
// output. Outputs: Exact decoded telemetry or an error, with partial output cleaned and the source lock released on
// every exit.
OperationStats extract_bzip2_file(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                  bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    ProgressState progress;
    Bzip2InputStream input(archive_path, make_archive_progress_checkpoint(progress, progress_callback));
    const auto archive_size = input.input_bytes();
    const auto entry_name = single_stream_entry_name(archive_path, {{".bz2", ""}});
    validate_single_stream_materialization_name(entry_name);
    create_verified_directories(destination);
    const auto target = safe_join_archive_path(destination, entry_name, ArchivePathEncoding::Utf8);
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing Bzip2 extraction target: " + path_diagnostic_utf8(target));
    }

    progress.start(OperationKind::Extract, archive_size, 1);
    progress.set_current(entry_name);
    publish_progress(progress, progress_callback);

    FilePublishTransaction publication(target);
    std::ofstream output(publication.staging_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create Bzip2 extraction target: " + path_diagnostic_utf8(target));
    }

    for (;;) {
        publish_progress(progress, progress_callback);
        try {
            if (input.transfer_to(output, kBzip2BufferBytes) == 0U) {
                break;
            }
        } catch (const std::ios_base::failure&) {
            if (output) {
                throw;
            }
            throw ArchiveError("failed to write Bzip2 extraction target: " + path_diagnostic_utf8(target));
        }
    }
    input.finish();
    progress.add_bytes(archive_size);
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize Bzip2 extraction target: " + path_diagnostic_utf8(target));
    }
    publish_progress(progress, progress_callback);
    publication.commit(overwrite);
    progress.finish_entry();
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = archive_size;
    stats.output_bytes = input.output_bytes();
    stats.entries = 1;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

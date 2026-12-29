#include "zstd/zstd_adapter.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/result.hpp"
#include "core/standalone_stream_writer.hpp"
#include "core/stream_archive_path.hpp"
#include "zstd/zstd_stream.hpp"

#include <chrono>
#include <cstdint>
#include <fstream>

namespace flitzzip {
namespace {

constexpr std::size_t kZstdCopyBufferBytes = 128U * 1024U;

}  // namespace

// Encode the admitted file with its usual window size and optionally verify the closed stream before replacement.
OperationStats create_zstd_archive(const std::vector<std::filesystem::path>& sources,
                                   const std::filesystem::path& output_archive, const CompressOptions& options,
                                   const ProgressCallback& progress_callback) {
    detail::validate_stream_compression_level(options.compression_level, "Zstandard");
    const auto& source = detail::single_stream_source(sources, "Zstandard");
    return detail::write_standalone_stream<ZstdInputStream, kZstdCopyBufferBytes>(
        source, output_archive, "Zstandard", options.verify_after_write, progress_callback,
        [&](const std::filesystem::path& staged, const PinnedSourceFile& pinned) {
            return ZstdOutputStream(staged, options.compression_level, pinned.size());
        });
}

// Create one stream with the caller's compression level.
OperationStats compress_zstd(const std::vector<std::filesystem::path>& sources,
                             const std::filesystem::path& output_archive, int compression_level,
                             const ProgressCallback& progress_callback) {
    return create_zstd_archive(sources, output_archive, {.compression_level = compression_level}, progress_callback);
}

// Purpose: Extract a single-file `.zst`/`.zstd` stream to a validated destination.
// Inputs: `archive_path` stays pinned through publication; `destination`, `overwrite`, and `progress_callback` select
// output. Outputs: Publishes the decoded file and returns telemetry, or throws on malformed streams or unsafe paths.
OperationStats extract_zstd_file(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    ProgressState progress;
    ZstdInputStream input(archive_path, make_archive_progress_checkpoint(progress, progress_callback));
    const auto archive_size = input.input_bytes();
    const auto entry_name = single_stream_entry_name(archive_path, {{".zstd", ""}, {".zst", ""}});
    validate_single_stream_materialization_name(entry_name);
    create_verified_directories(destination);
    const auto target = safe_join_archive_path(destination, entry_name, ArchivePathEncoding::Utf8);
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing Zstandard extraction target: " +
                            path_diagnostic_utf8(target));
    }

    progress.start(OperationKind::Extract, archive_size, 1);
    progress.set_current(entry_name);
    publish_progress(progress, progress_callback);

    FilePublishTransaction publication(target);
    {
        std::ofstream output(publication.staging_path(), std::ios::binary | std::ios::trunc);
        if (!output) {
            throw ArchiveError("cannot create Zstandard extraction target: " + path_diagnostic_utf8(target));
        }
        OperationPhaseStats phases;
        const auto stream_started = std::chrono::steady_clock::now();
        phases.setup_seconds = std::chrono::duration<double>(stream_started - started).count();
        for (;;) {
            std::size_t bytes_read = 0U;
            publish_progress(progress, progress_callback);
            try {
                bytes_read = input.transfer_to(output, kZstdCopyBufferBytes);
            } catch (const std::ios_base::failure&) {
                if (output) {
                    throw;
                }
                throw ArchiveError("failed to write Zstandard extraction target: " + path_diagnostic_utf8(target));
            }
            if (bytes_read == 0U) {
                break;
            }
        }
        input.finish();
        progress.add_bytes(archive_size);
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize Zstandard extraction target: " + path_diagnostic_utf8(target));
        }
        publish_progress(progress, progress_callback);
        const auto publication_started = std::chrono::steady_clock::now();
        phases.stream_seconds = std::chrono::duration<double>(publication_started - stream_started).count();
        publication.commit(overwrite);
        phases.publication_seconds =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - publication_started).count();
        progress.finish_entry();
        publish_progress(progress, progress_callback);

        OperationStats stats;
        stats.input_bytes = archive_size;
        stats.output_bytes = input.output_bytes();
        stats.entries = 1;
        stats.gpu_used = false;
        stats.phases = phases;
        stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        return stats;
    }
}

}  // namespace flitzzip

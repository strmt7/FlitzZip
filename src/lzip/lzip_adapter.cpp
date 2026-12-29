#include "lzip/lzip_adapter.hpp"

#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/stream_archive_path.hpp"
#include "core/result.hpp"
#include "lzip/lzip_stream.hpp"

#include <algorithm>
#include <cstddef>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>

namespace flitzzip {
namespace {

constexpr std::size_t kLzipAdapterBufferBytes = 64U * 1024U;

// Purpose: Add byte counts while detecting telemetry overflow.
// Inputs: `total` is mutated by adding `bytes`; `context` identifies the counter for diagnostics.
// Outputs: Updates `total`, or throws before unsigned wraparound.
void checked_add_lzip_adapter_bytes(std::uint64_t& total, std::uint64_t bytes, const char* context) {
    if (bytes > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError(std::string(context) + " byte count overflows");
    }
    total += bytes;
}

}  // namespace

// Purpose: Extract a single lzip payload through bounded decoding and verified file publication.
// Inputs: `archive_path` stays pinned through publication; `destination`, overwrite policy and callback select output.
// Outputs: Returns extraction telemetry or throws before retaining a partial or unverified file.
OperationStats extract_lzip_file(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    LzipInputStream input(archive_path);
    const auto entry_name = single_stream_entry_name(archive_path, {{".tlz", ".tar"}, {".lz", ""}});
    validate_single_stream_materialization_name(entry_name);
    create_verified_directories(destination);
    const auto target = safe_join_archive_path(destination, entry_name, ArchivePathEncoding::Utf8);
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing lzip extraction target: " + path_diagnostic_utf8(target));
    }

    ProgressState progress;
    progress.start(OperationKind::Extract, input.input_bytes(), 1);
    progress.set_current(entry_name);
    publish_progress(progress, progress_callback);

    const auto temporary = reserve_file_publish_target(target);
    bool temporary_active = true;
    std::uint64_t output_size = 0;
    try {
        std::ofstream output(temporary.file, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw ArchiveError("cannot create lzip extraction target: " + path_diagnostic_utf8(target));
        }

        for (;;) {
            std::size_t bytes_read = 0U;
            publish_progress(progress, progress_callback);
            try {
                bytes_read = input.transfer_to(output, kLzipAdapterBufferBytes);
            } catch (const std::ios_base::failure&) {
                throw ArchiveError("failed to write lzip extraction target: " + path_diagnostic_utf8(target));
            }
            if (bytes_read == 0U) {
                break;
            }
            checked_add_lzip_adapter_bytes(output_size, static_cast<std::uint64_t>(bytes_read), "lzip output");
        }
        input.finish();
        progress.add_bytes(input.input_bytes());

        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize lzip extraction target: " + path_diagnostic_utf8(target));
        }
        publish_progress(progress, progress_callback);
        commit_verified_file(temporary, target, overwrite);
        cleanup_file_publish_target(temporary);
        temporary_active = false;
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    } catch (...) {
        if (temporary_active) {
            cleanup_file_publish_target(temporary);
        }
        throw;
    }

    OperationStats stats;
    stats.input_bytes = input.input_bytes();
    stats.output_bytes = output_size;
    stats.entries = 1;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

#pragma once

#include "core/archive.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"

#include <chrono>
#include <filesystem>

namespace flitzzip::detail {

// A checked writer supplies its final display path and the lengths captured
// from the source and encoder. The synchronous reader borrows these values.
struct WrittenStream {
    const std::filesystem::path& target;
    std::uint64_t encoded_bytes;
    std::uint64_t decoded_bytes;
};

// Drain bounded decoded windows and finish every frame's integrity checks.
// A private write must also match both expected lengths before reporting its
// completed entry. Closing the reader releases its source pin on return.
template <class Reader>
OperationStats verify_standalone_stream(const std::filesystem::path& archive, const ProgressCallback& observer,
                                        const WrittenStream* written = nullptr) {
    const auto started = std::chrono::steady_clock::now();
    ProgressState progress;
    progress.start(OperationKind::Verify, 0, 1);
    if (observer) {
        const auto& display_path = written ? written->target : archive;
        progress.set_current(path_diagnostic_utf8(display_path.filename()));
    }
    const auto read_checkpoint = make_archive_progress_checkpoint(progress, observer);
    auto input = open_archive_stream<Reader>(archive, read_checkpoint);
    std::uint64_t reported = 0;
    ProgressCheckpoint checkpoint;
    if (observer) {
        checkpoint = [&] {
            const auto decoded = input.output_bytes();
            progress.add_bytes(decoded - reported);
            reported = decoded;
            publish_progress(progress, observer);
        };
    }
    finish_archive_stream(input, checkpoint);
    const auto decoded = input.output_bytes();
    if (written && (input.input_bytes() != written->encoded_bytes || decoded != written->decoded_bytes)) {
        throw ArchiveError("written stream readback size mismatch");
    }
    progress.add_bytes(decoded - reported);
    progress.finish_entry();
    publish_progress(progress, observer);
    OperationStats stats;
    stats.input_bytes = input.input_bytes();
    stats.output_bytes = decoded;
    stats.entries = 1;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip::detail

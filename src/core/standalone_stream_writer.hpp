#pragma once

#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/standalone_stream_verifier.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace flitzzip::detail {

// All three writers accept the product compression levels 1 through 9.
inline void validate_stream_compression_level(int level, const char* format) {
    if (level < kMinCompressionLevel || level > kMaxCompressionLevel) {
        throw ArchiveError(std::string(format) + " compression level must be between 1 and 9");
    }
}

// Standalone streams encode one file without archive entries or directory traversal.
inline const std::filesystem::path& single_stream_source(const std::vector<std::filesystem::path>& sources,
                                                         const char* format) {
    if (sources.size() != 1U) {
        throw ArchiveError(std::string(format) + " compatibility requires exactly one regular-file source");
    }
    return sources.front();
}

// Pin the admitted file and retain its captured size throughout private
// encoding, optional readback and publication. Preserve the format's existing
// diagnostics for a directory or an attempt to replace the input itself.
inline PinnedSourceFile pin_stream_writer_source(const std::filesystem::path& source,
                                                 const std::filesystem::path& target, const char* format) {
    if (!std::filesystem::is_regular_file(source)) {
        throw ArchiveError(std::string(format) +
                           " compression requires one regular file: " + path_diagnostic_utf8(source));
    }
    std::error_code error;
    if (std::filesystem::exists(target) && std::filesystem::equivalent(source, target, error) && !error) {
        throw SecurityError(std::string("refusing to overwrite the ") + format +
                            " source file: " + path_diagnostic_utf8(target));
    }
    return pin_source_file(source);
}

// Transfer the source using the codec's established window size. A progress
// callback runs after each successful write and may interrupt the operation.
template <std::size_t WindowBytes>
void encode_standalone_input(std::ifstream& input, std::ostream& output, const std::filesystem::path& source,
                             const char* format, ProgressState& progress, const ProgressCallback& observer) {
    std::array<char, WindowBytes> buffer{};
    for (;;) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) {
            output.write(buffer.data(), count);
            if (!output) {
                throw ArchiveError(std::string("failed to write ") + format + " stream");
            }
            progress.add_bytes(static_cast<std::uint64_t>(count));
            publish_progress(progress, observer);
        }
        if (input.bad() || (input.fail() && !input.eof())) {
            throw ArchiveError(std::string("failed to read ") + format +
                               " source file: " + path_diagnostic_utf8(source));
        }
        if (input.eof()) {
            return;
        }
    }
}

// Purpose: Encode a pinned source file and publish the completed stream.
// Inputs: `source_file`, `target`, and `format` describe the operation. `verify_after_write` requests readback.
// `observer` may cancel and `open_writer` receives the private output path and pinned source.
// Outputs: Returns stream statistics after publication, or throws with the private output cleaned up.
template <class Reader, std::size_t WindowBytes, class OpenWriter>
OperationStats write_standalone_stream(const std::filesystem::path& source_file, const std::filesystem::path& target,
                                       const char* format, bool verify_after_write, const ProgressCallback& observer,
                                       OpenWriter open_writer) {
    using Clock = std::chrono::steady_clock;
    const auto started = Clock::now();
    const auto source = pin_stream_writer_source(source_file, target, format);
    ProgressState progress;
    progress.start(OperationKind::Compress, source.size(), 1);
    progress.set_current(path_diagnostic_utf8(source_file.filename()));
    publish_progress(progress, observer);

    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError(std::string("cannot open ") + format + " source file: " + path_diagnostic_utf8(source_file));
    }
    FilePublishTransaction publication(target);
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.entries = 1;
    Clock::time_point stream_started;
    {
        auto output = open_writer(publication.staging_path(), source);
        if constexpr (requires { output.compression_workers(); }) {
            stats.workers = output.compression_workers();
            stream_started = Clock::now();
            stats.phases.emplace().setup_seconds = std::chrono::duration<double>(stream_started - started).count();
        }
        encode_standalone_input<WindowBytes>(input, output, source_file, format, progress, observer);
        output.close();
        if (output.input_bytes() != source.size()) {
            throw ArchiveError(std::string(format) + " stream input size changed during compression");
        }
        stats.output_bytes = output.output_bytes();
    }
    if (verify_after_write) {
        const WrittenStream expected{target, stats.output_bytes, source.size()};
        (void)verify_standalone_stream<Reader>(publication.staging_path(), observer, &expected);
    }
    const auto publication_started = Clock::now();
    if (stats.phases) {
        stats.phases->stream_seconds = std::chrono::duration<double>(publication_started - stream_started).count();
    }
    publication.commit(true);
    if (stats.phases) {
        stats.phases->publication_seconds = std::chrono::duration<double>(Clock::now() - publication_started).count();
    }
    progress.finish_entry();
    publish_progress(progress, observer);
    stats.seconds = std::chrono::duration<double>(Clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip::detail

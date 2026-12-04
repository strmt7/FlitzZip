#include "rpm/rpm_adapter.hpp"

#include "bzip2/bzip2_stream.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/pinned_archive_input.hpp"
#include "core/result.hpp"
#include "cpio/cpio_adapter.hpp"
#include "gzip/gzip_stream.hpp"
#include "rpm/rpm_format.hpp"
#include "xz/xz_stream.hpp"
#include "zstd/zstd_stream.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>

namespace flitzzip {
namespace {

constexpr std::size_t kRpmIoBufferBytes = 256U * 1024U;
constexpr std::uint64_t kMaxRpmPayloadBytes = 16ULL * 1024ULL * 1024ULL * 1024ULL;

// Own the phase snapshot while borrowing the caller's original stateful observer
// only for this synchronous extraction. Preparation must not claim published bytes.
ProgressCheckpoint rpm_phase_checkpoint(const ProgressCallback& callback, const char* phase) {
    if (!callback) {
        return {};
    }
    return make_archive_phase_checkpoint([&callback](const ProgressSnapshot& snapshot) { callback(snapshot); },
                                         {.operation = OperationKind::Extract, .note = phase});
}

void require_rpm_payload_budget(std::uint64_t bytes, const char* label) {
    if (bytes > kMaxRpmPayloadBytes) {
        throw ArchiveError(std::string(label) + " exceeds FlitzZip RPM payload limit");
    }
}

// Purpose: Copy one complete stream into an output file.
// Inputs: `input` emits uncompressed CPIO bytes and `output_path` is the temporary CPIO file.
// Outputs: Writes the decoded CPIO stream or throws on read/write failure.
void copy_stream_to_file(std::istream& input, const std::filesystem::path& output_path,
                         const ProgressCheckpoint& checkpoint) {
    std::ofstream output(output_path, std::ios::binary);
    if (!output) {
        throw ArchiveError("failed to create temporary RPM CPIO payload");
    }
    std::array<char, kRpmIoBufferBytes> buffer{};
    std::uint64_t written = 0;
    while (input) {
        invoke_archive_checkpoint(checkpoint);
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) {
            const auto count_bytes = static_cast<std::uint64_t>(count);
            if (count_bytes > kMaxRpmPayloadBytes - written) {
                throw ArchiveError("decoded RPM CPIO payload exceeds FlitzZip RPM payload limit");
            }
            written += count_bytes;
            output.write(buffer.data(), count);
            if (!output) {
                throw ArchiveError("failed to write temporary RPM CPIO payload");
            }
        }
    }
    if (!input.eof()) {
        throw ArchiveError("failed to decode RPM payload");
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize temporary RPM CPIO payload");
    }
}

// The caller pins the package and owns the private decoded file. Complete
// the bounded outer decoder before handing that file to the CPIO reader.
template <class Reader>
void decode_rpm_payload(const std::filesystem::path& package, ArchiveInputRange range,
                        const std::filesystem::path& cpio, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    Reader input(package, borrow_archive_checkpoint(checkpoint), range);
    copy_stream_to_file(input, cpio, checkpoint);
    input.finish();
    invoke_archive_checkpoint(checkpoint);
}

// Stage bounded decoded CPIO from the pinned package before destination files
// are published. The caller owns cleanup if either phase fails or cancels.
void materialize_cpio_payload(const std::filesystem::path& archive_path, const RpmPayloadInfo& payload,
                              const std::filesystem::path& cpio_path, const ProgressCheckpoint& preparing,
                              const ProgressCheckpoint& decoding) {
    invoke_archive_checkpoint(preparing);
    require_rpm_payload_budget(payload.size, "compressed RPM payload");
    const ArchiveInputRange range{.offset = payload.offset, .size = payload.size};
    switch (payload.compression) {
    case RpmPayloadCompression::Gzip:
        return decode_rpm_payload<GzipInputStream>(archive_path, range, cpio_path, decoding);
    case RpmPayloadCompression::Bzip2:
        return decode_rpm_payload<Bzip2InputStream>(archive_path, range, cpio_path, decoding);
    case RpmPayloadCompression::Xz:
        return decode_rpm_payload<XzInputStream>(archive_path, range, cpio_path, decoding);
    case RpmPayloadCompression::Zstd:
        return decode_rpm_payload<ZstdInputStream>(archive_path, range, cpio_path, decoding);
    case RpmPayloadCompression::None:
        break;
    }
    throw ArchiveError("RPM payload requires a supported compression decoder");
}

template <class Reader>
ArchiveInventory inspect_compressed_rpm_cpio(const std::filesystem::path& path, ArchiveInputRange range,
                                             ArchivePathEncoding encoding, const ProgressCheckpoint& checkpoint) {
    Reader input(path, borrow_archive_checkpoint(checkpoint), range);
    auto inventory = inspect_cpio_payload(input, encoding, checkpoint);
    finish_archive_stream(input, checkpoint);
    inventory.compression_stream_validated = true;
    return inventory;
}

ArchiveInventory inspect_rpm_payload(const PinnedSourceFile& source, ArchivePathEncoding encoding,
                                     const ProgressCheckpoint& checkpoint) {
    const auto payload = scan_rpm_payload(source.path(), checkpoint);
    const ArchiveInputRange range{.offset = payload.offset, .size = payload.size};
    ArchiveInventory inventory;
    switch (payload.compression) {
    case RpmPayloadCompression::None:
        inventory = inspect_cpio_payload_tail(source, payload.offset, encoding, checkpoint);
        break;
    case RpmPayloadCompression::Gzip:
        inventory = inspect_compressed_rpm_cpio<GzipInputStream>(source.path(), range, encoding, checkpoint);
        break;
    case RpmPayloadCompression::Bzip2:
        inventory = inspect_compressed_rpm_cpio<Bzip2InputStream>(source.path(), range, encoding, checkpoint);
        break;
    case RpmPayloadCompression::Xz:
        inventory = inspect_compressed_rpm_cpio<XzInputStream>(source.path(), range, encoding, checkpoint);
        break;
    case RpmPayloadCompression::Zstd:
        inventory = inspect_compressed_rpm_cpio<ZstdInputStream>(source.path(), range, encoding, checkpoint);
        break;
    }
    inventory.archive_bytes = source.size();
    return inventory;
}

}  // namespace

ArchiveInventory inspect_rpm(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                             const ProgressCheckpoint& checkpoint) {
    validate_archive_name_encoding(encoding);
    const auto source = pin_source_file(archive_path);
    return inspect_rpm_payload(source, encoding, checkpoint);
}

OperationStats verify_rpm(const std::filesystem::path& archive_path, ArchivePathEncoding encoding,
                          const ProgressCallback& progress_callback) {
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto checkpoint = make_archive_verification_checkpoint(progress_callback);
    const auto inventory = inspect_rpm_payload(source, encoding, checkpoint);
    OperationStats stats;
    stats.input_bytes = inventory.archive_bytes;
    stats.output_bytes = inventory.declared_output_bytes;
    stats.entries = inventory.members.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

// Purpose: Extract RPM using the UTF-8 default for its unmarked CPIO member names.
// Inputs: Archive, output root, overwrite policy, and synchronous progress callback.
// Outputs: Returns payload extraction statistics or propagates a decoding or publication error.
OperationStats extract_rpm(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_rpm(archive_path, destination, overwrite, progress_callback, ArchivePathEncoding::Utf8);
}

// Purpose: Forward explicit filename encoding to the CPIO reader for both payload types.
// Inputs: Archive, output root, overwrite policy, synchronous progress callback, and explicit name encoding.
// Outputs: Returns extraction statistics and cleans temporary payloads, including on failure.
OperationStats extract_rpm(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    return extract_rpm_in_context(archive_path, {.directory = destination, .overwrite = overwrite}, progress_callback,
                                  encoding);
}

OperationStats extract_rpm_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback, ArchivePathEncoding encoding) {
    validate_archive_name_encoding(encoding);
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(archive_path);
    const auto metadata_checkpoint = rpm_phase_checkpoint(progress_callback, "Reading RPM metadata");
    const auto preparing = rpm_phase_checkpoint(progress_callback, "Preparing RPM payload");
    const auto decoding = rpm_phase_checkpoint(progress_callback, "Decoding RPM payload");
    const auto payload = scan_rpm_payload(archive_source.path(), metadata_checkpoint);
    OperationStats stats;
    if (payload.compression == RpmPayloadCompression::None) {
        invoke_archive_checkpoint(preparing);
        require_rpm_payload_budget(payload.size, "RPM CPIO payload");
        stats = extract_cpio_tail_in_context(archive_source, payload.offset, output, progress_callback, encoding);
    } else {
        create_verified_directories(output.directory);
        const FilePublishTransaction temporary(output.directory / ".flitzzip-rpm-payload.cpio");
        materialize_cpio_payload(archive_source.path(), payload, temporary.staging_path(), preparing, decoding);
        stats = extract_cpio_in_context(temporary.staging_path(), output, progress_callback, encoding);
    }
    stats.input_bytes = archive_source.size();
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

#include "arc/arc_adapter.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/path_text.hpp"

#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace flitzzip {
namespace {

// Validation checkpoints are optional synchronous borrows: scans retain no
// callback or caller storage, propagate observer exceptions and publish no files.

constexpr unsigned char kArcHeaderMarker = 0x1AU;
constexpr std::uint8_t kArcMethodEnd = 0U;
constexpr std::uint8_t kArcMethodUnpackedOld = 1U;
constexpr std::uint8_t kArcMethodUnpackedNew = 2U;
constexpr std::size_t kArcNameBytes = 13U;
constexpr std::size_t kArcOldHeaderBytes = 25U;
constexpr std::size_t kArcNewHeaderBytes = 29U;
constexpr std::size_t kArcIoBufferBytes = 64U * 1024U;

struct ArcHeader {
    bool end_marker = false;
    std::uint8_t method = 0;
    std::uint32_t compressed_size = 0;
    std::uint32_t original_size = 0;
    std::uint16_t crc = 0;
    std::string name;
    std::optional<ArchiveTimestamp> modified;
};

struct ArcEntryMetadata {
    std::string path;
    std::uint64_t payload_offset = 0;
    std::uint32_t size = 0;
    std::uint16_t crc = 0;
    std::optional<ArchiveTimestamp> modified;
};

struct ArcScanResult {
    std::vector<ArcEntryMetadata> entries;
    std::uint64_t total_file_bytes = 0;
};

// Purpose: Decode a little-endian 16-bit ARC field.
// Inputs: `bytes` points to at least two bounded metadata bytes.
// Outputs: Returns the decoded unsigned integer.
std::uint16_t read_le16(const unsigned char* bytes) {
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[0]) |
                                      static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[1]) << 8U));
}

// Purpose: Decode a little-endian 32-bit ARC field.
// Inputs: `bytes` points to at least four bounded metadata bytes.
// Outputs: Returns the decoded unsigned integer.
std::uint32_t read_le32(const unsigned char* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U) |
           (static_cast<std::uint32_t>(bytes[2]) << 16U) | (static_cast<std::uint32_t>(bytes[3]) << 24U);
}

// Purpose: Add two ARC byte counters while detecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counters and `message` labels diagnostics.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound.
std::uint64_t checked_add_arc_bytes(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(message);
    }
    return lhs + rhs;
}

// One synchronous ARC pass borrows the caller's already admitted source.
// The Windows cursor commits only after an exact bounded read; each pass
// starts at offset zero, with no secondary pathname stream. Non-Windows
// keeps its original ifstream behavior and diagnostics.
class ArcInput final {
  public:
    explicit ArcInput(const PinnedSourceFile& source)
#ifdef _WIN32
        : source_(source) {
        try {
            source_.require_held_source_current();
        } catch (const SecurityError&) {
            throw ArchiveError("cannot open ARC archive: " + path_diagnostic_utf8(source_.path()));
        }
#else
        : input_(source.path(), std::ios::binary) {
        if (!input_) {
            throw ArchiveError("cannot open ARC archive: " + path_diagnostic_utf8(source.path()));
        }
#endif
    }

    ArcInput(const ArcInput&) = delete;
    ArcInput& operator=(const ArcInput&) = delete;

    void read_exact(char* buffer, std::size_t size, const char* label) {
#ifdef _WIN32
        static_assert(kArcIoBufferBytes <= 65536U);
        if (failed_ || cursor_ > source_.size() || size > kArcIoBufferBytes || size > source_.size() - cursor_) {
            failed_ = true;
            throw ArchiveError(std::string(label) + " is truncated");
        }
        if (size == 0U) {
            return;
        }
        try {
            const auto count = source_.exact_read_at(cursor_, std::span(reinterpret_cast<std::uint8_t*>(buffer), size));
            if (count != size) {
                throw SecurityError("held ARC exact read failed");
            }
        } catch (const SecurityError&) {
            failed_ = true;
            throw ArchiveError(std::string(label) + " is truncated");
        }
        cursor_ += size;
#else
        input_.read(buffer, static_cast<std::streamsize>(size));
        if (input_.gcount() != static_cast<std::streamsize>(size)) {
            throw ArchiveError(std::string(label) + " is truncated");
        }
#endif
    }

    void seek(std::uint64_t offset, const char* label) {
        if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
            throw ArchiveError(std::string(label) + " offset is too large to seek safely");
        }
#ifdef _WIN32
        if (failed_ || offset > source_.size()) {
            failed_ = true;
            throw ArchiveError(std::string("failed to seek ") + label);
        }
        cursor_ = offset;
#else
        input_.clear();
        input_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        if (!input_) {
            throw ArchiveError(std::string("failed to seek ") + label);
        }
#endif
    }

    [[nodiscard]] std::uint64_t position(const char* label) {
#ifdef _WIN32
        if (failed_) {
            throw ArchiveError(std::string("failed to read ARC ") + label + " offset");
        }
        return cursor_;
#else
        const auto pos = input_.tellg();
        if (pos == std::istream::pos_type(-1)) {
            throw ArchiveError(std::string("failed to read ARC ") + label + " offset");
        }
        return static_cast<std::uint64_t>(pos);
#endif
    }

  private:
#ifdef _WIN32
    const PinnedSourceFile& source_;
    std::uint64_t cursor_ = 0;
    bool failed_ = false;
#else
    std::ifstream input_;
#endif
};

// Purpose: Validate that a declared ARC payload range is inside the archive file.
// Inputs: `payload_offset` is the absolute payload start, `payload_size` is the declared compressed size, and
// `archive_size` is the file length. Outputs: Throws when the declared payload range is outside the archive.
void validate_payload_extent(std::uint64_t payload_offset, std::uint64_t payload_size, std::uint64_t archive_size) {
    const auto payload_end = checked_add_arc_bytes(payload_offset, payload_size, "ARC payload extent overflows");
    if (payload_end > archive_size) {
        throw ArchiveError("ARC payload extends past the end of the archive");
    }
}

// Purpose: Compute CRC-16/ARC over untrusted payload bytes.
// Inputs: `bytes` is a bounded payload chunk and `seed` is the prior finalized CRC state.
// Outputs: Returns the finalized CRC-16/ARC value.
std::uint16_t crc16_arc(std::span<const unsigned char> bytes, std::uint16_t seed = 0) {
    auto crc = seed;
    for (const auto byte : bytes) {
        crc = static_cast<std::uint16_t>(crc ^ byte);
        for (int bit = 0; bit < 8; ++bit) {
            const bool carry = (crc & 1U) != 0U;
            crc = static_cast<std::uint16_t>(crc >> 1U);
            if (carry) {
                crc = static_cast<std::uint16_t>(crc ^ 0xA001U);
            }
        }
    }
    return crc;
}

// Purpose: Decode the fixed-width ARC filename field.
// Inputs: `name_bytes` is the 13-byte ARC filename region from untrusted metadata.
// Outputs: Returns a normalized archive path key or throws for missing or unsafe names.
std::string read_arc_name(std::span<const unsigned char, kArcNameBytes> name_bytes) {
    std::size_t length = 0;
    while (length < name_bytes.size() && name_bytes[length] != 0U) {
        ++length;
    }
    if (length == 0U) {
        throw ArchiveError("ARC entry name is empty");
    }
    std::string raw_name(reinterpret_cast<const char*>(name_bytes.data()), length);
    std::ranges::replace(raw_name, '\\', '/');
    return normalize_archive_path_key(raw_name);
}

// Purpose: Parse one ARC file header.
// Inputs: `input` is positioned at an ARC header marker and `archive_size` bounds metadata reads.
// Outputs: Returns decoded header metadata or an end marker; leaves the stream positioned at payload data.
ArcHeader read_arc_header(ArcInput& input, std::uint64_t archive_size) {
    const auto header_start = input.position("header");
    if (header_start == archive_size) {
        throw ArchiveError("ARC archive is missing the end marker");
    }
    if (checked_add_arc_bytes(header_start, 2U, "ARC header prefix overflows") > archive_size) {
        throw ArchiveError("ARC header prefix extends past the end of the archive");
    }

    std::array<unsigned char, 2U> prefix{};
    input.read_exact(reinterpret_cast<char*>(prefix.data()), prefix.size(), "ARC header prefix");
    if (prefix[0] != kArcHeaderMarker) {
        throw ArchiveError("malformed ARC header marker");
    }
    const auto method = prefix[1];
    if (method == kArcMethodEnd) {
        ArcHeader end_header{};
        end_header.end_marker = true;
        return end_header;
    }

    if (method == kArcMethodUnpackedOld) {
        if (checked_add_arc_bytes(header_start, kArcOldHeaderBytes, "ARC old header overflows") > archive_size) {
            throw ArchiveError("ARC old header extends past the end of the archive");
        }
    } else {
        if (checked_add_arc_bytes(header_start, kArcNewHeaderBytes, "ARC header overflows") > archive_size) {
            throw ArchiveError("ARC header extends past the end of the archive");
        }
    }

    std::array<unsigned char, kArcNewHeaderBytes - 2U> rest{};
    const auto rest_size = method == kArcMethodUnpackedOld ? kArcOldHeaderBytes - 2U : kArcNewHeaderBytes - 2U;
    input.read_exact(reinterpret_cast<char*>(rest.data()), rest_size, "ARC entry header");
    const auto compressed_size = read_le32(rest.data() + 13U);
    const auto original_size = method == kArcMethodUnpackedOld ? compressed_size : read_le32(rest.data() + 23U);

    std::array<unsigned char, kArcNameBytes> name_bytes{};
    std::copy_n(rest.begin(), name_bytes.size(), name_bytes.begin());
    return ArcHeader{
        .method = method,
        .compressed_size = compressed_size,
        .original_size = original_size,
        .crc = read_le16(rest.data() + 21U),
        .name = read_arc_name(std::span<const unsigned char, kArcNameBytes>(name_bytes)),
        .modified = archive_timestamp_from_local_dos(read_le16(rest.data() + 17U), read_le16(rest.data() + 19U)),
    };
}

// Purpose: Validate an unpacked ARC payload before destination writes.
// Inputs: `input` is positioned at payload data, `header` supplies size/CRC metadata, `archive_size` bounds reads,
// and `total_file_bytes` is the previously admitted cumulative output.
// Outputs: Leaves `input` after the validated payload, returns the admitted cumulative output, or throws.
std::uint64_t validate_unpacked_payload(ArcInput& input, const ArcHeader& header, std::uint64_t archive_size,
                                        std::uint64_t total_file_bytes, const ProgressCheckpoint& checkpoint) {
    const auto payload_pos = input.position("payload");
    validate_payload_extent(payload_pos, header.compressed_size, archive_size);
    if (header.compressed_size != header.original_size) {
        throw ArchiveError("unpacked ARC entry has mismatched compressed and original sizes");
    }
    const auto next_total =
        checked_add_arc_bytes(total_file_bytes, header.original_size, "ARC extracted byte count overflows");
    if (next_total > kMaxPipelineMemoryBytes) {
        throw ArchiveError("ARC extracted payload exceeds FlitzZip resource limits");
    }

    std::array<unsigned char, kArcIoBufferBytes> buffer{};
    std::uint64_t remaining = header.compressed_size;
    std::uint16_t crc = 0;
    while (remaining > 0U) {
        invoke_archive_checkpoint(checkpoint);
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read_exact(reinterpret_cast<char*>(buffer.data()), chunk, "ARC unpacked payload");
        crc = crc16_arc(std::span<const unsigned char>(buffer.data(), chunk), crc);
        remaining -= chunk;
    }
    if (crc != header.crc) {
        throw ArchiveError("ARC unpacked payload CRC mismatch");
    }
    return next_total;
}

// Purpose: Scan a full SEA ARC archive and validate metadata plus unpacked payload CRCs before extraction.
// Inputs: `source` pins the ARC/ARK file. `checkpoint` may cancel during validation.
// Outputs: Returns trusted extraction metadata; throws on malformed headers, unsafe paths, unsupported methods,
// duplicates, or corrupt stored data.
ArcScanResult scan_arc(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    const auto archive_size = source.size();
    ArcInput input(source);

    ArcScanResult result;
    std::vector<ArchivePathValidationEntry> validation_entries;
    while (true) {
        invoke_archive_checkpoint(checkpoint);
        if (result.entries.size() >= kMaxArchiveEntries) {
            throw ArchiveError("ARC archive contains too many entries");
        }
        const auto header = read_arc_header(input, archive_size);
        if (header.end_marker) {
            break;
        }
        if (header.method != kArcMethodUnpackedOld && header.method != kArcMethodUnpackedNew) {
            throw ArchiveError("compressed ARC methods are not supported by this FlitzZip build");
        }
        const auto payload_pos = input.position("payload");
        result.total_file_bytes =
            validate_unpacked_payload(input, header, archive_size, result.total_file_bytes, checkpoint);
        validation_entries.push_back(ArchivePathValidationEntry{.path = header.name, .directory = false});
        result.entries.push_back(ArcEntryMetadata{
            .path = header.name,
            .payload_offset = payload_pos,
            .size = header.original_size,
            .crc = header.crc,
            .modified = header.modified,
        });
    }

    const auto end_pos = input.position("end marker");
    if (end_pos != archive_size) {
        throw ArchiveError("ARC archive contains trailing data after the end marker");
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    return result;
}

// Purpose: Publish one validated unpacked ARC file payload.
// Inputs: `input` is an archive stream, `entry` is trusted scan metadata, `target` is the destination file, and
// `overwrite` controls replacement. Outputs: Writes and atomically publishes the file, or throws without leaving a
// final partial output. Caller-owned progress/observer remain live and may interrupt between bounded windows
// or before publication; successful payload bytes advance progress exactly once.
void extract_arc_file_payload(ArcInput& input, const ArcEntryMetadata& entry, const std::filesystem::path& target,
                              bool overwrite, ProgressState& progress, const ProgressCallback& progress_callback) {
    input.seek(entry.payload_offset, "ARC payload");
    auto temporary_target = reserve_file_publish_target(target);
    try {
        std::ofstream output(temporary_target.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create temporary extracted file: " + path_diagnostic_utf8(target));
        }
        std::array<unsigned char, kArcIoBufferBytes> buffer{};
        std::uint64_t remaining = entry.size;
        std::uint16_t crc = 0;
        while (remaining > 0U) {
            publish_progress(progress, progress_callback);
            const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
            input.read_exact(reinterpret_cast<char*>(buffer.data()), chunk, "ARC file payload");
            output.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(chunk));
            if (!output) {
                throw ArchiveError("failed to write temporary extracted file: " + path_diagnostic_utf8(target));
            }
            crc = crc16_arc(std::span<const unsigned char>(buffer.data(), chunk), crc);
            remaining -= chunk;
            progress.add_bytes(chunk);
        }
        if (crc != entry.crc) {
            throw ArchiveError("ARC file payload CRC mismatch during publish");
        }
        output.close();
        if (!output) {
            throw ArchiveError("failed to finalize temporary extracted file: " + path_diagnostic_utf8(target));
        }
        publish_progress(progress, progress_callback);
        commit_verified_file(temporary_target, target, overwrite, entry.modified);
        cleanup_file_publish_target(temporary_target);
    } catch (...) {
        cleanup_file_publish_target(temporary_target);
        throw;
    }
}

}  // namespace

OperationStats verify_arc(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto scanned = scan_arc(source, make_archive_verification_checkpoint(progress_callback));
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

// Purpose: Extract a bounded SEA ARC/ARK archive with second-pass CRC validation and verified publication.
// Inputs: `requested_archive` is pinned across both passes; destination, overwrite and progress_callback select output.
// Outputs: Returns extraction telemetry or throws before retaining any unverified file.
OperationStats extract_arc(const std::filesystem::path& requested_archive, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    // Scan is synchronous: borrow the original stateful observer, rather than cloning it.
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto scanned = scan_arc(archive_source, validation_checkpoint);
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(scanned.entries.size());
        for (const auto& entry : scanned.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            materialization_paths.push_back({.path = entry.path});
        }
        validate_archive_materialization_paths(materialization_paths);
    }
    create_verified_directories(destination);

    ArcInput input(archive_source);

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination, entry.path);
        extract_arc_file_payload(input, entry, target, overwrite, progress, progress_callback);
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

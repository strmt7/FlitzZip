#include "arj/arj_adapter.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/path_text.hpp"

#include "core/checksum.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/resource_limit_checks.hpp"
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

constexpr std::array<unsigned char, 2U> kArjHeaderId{0x60U, 0xEAU};
constexpr std::uint16_t kMaxArjBasicHeaderBytes = 2600U;
constexpr std::uint64_t kMaxArjExtendedHeaderBytes = 1024U * 1024U;
constexpr std::size_t kArjBaseHeaderBytes = 30U;
constexpr std::size_t kArjIoBufferBytes = 64U * 1024U;
constexpr std::uint8_t kArjFlagGarbled = 0x01U;
constexpr std::uint8_t kArjFlagVolume = 0x04U;
constexpr std::uint8_t kArjFlagExtendedFilePosition = 0x08U;
constexpr std::uint8_t kArjMethodStored = 0U;
constexpr std::uint8_t kArjFileBinary = 0U;
constexpr std::uint8_t kArjFileText = 1U;
constexpr std::uint8_t kArjFileComment = 2U;
constexpr std::uint8_t kArjFileDirectory = 3U;

struct ArjHeader {
    bool end_marker = false;
    std::uint8_t flags = 0;
    std::uint8_t method = 0;
    std::uint8_t file_type = 0;
    std::uint32_t dos_timestamp = 0;
    std::uint32_t compressed_size = 0;
    std::uint32_t original_size = 0;
    std::uint32_t data_crc = 0;
    std::string name;
};

struct ArjEntryMetadata {
    std::string path;
    std::uint64_t payload_offset = 0;
    std::uint32_t size = 0;
    std::uint32_t crc = 0;
    bool directory = false;
    std::optional<ArchiveTimestamp> modified;
};

struct ArjScanResult {
    std::vector<ArjEntryMetadata> entries;
    std::uint64_t total_file_bytes = 0;
};

// Purpose: Decode a little-endian 16-bit ARJ field.
// Inputs: `bytes` points to at least two bytes of trusted bounded metadata.
// Outputs: Returns the decoded unsigned integer.
std::uint16_t read_le16(const unsigned char* bytes) {
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[0]) |
                                      static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[1]) << 8U));
}

// Purpose: Decode a little-endian 32-bit ARJ field.
// Inputs: `bytes` points to at least four bytes of trusted bounded metadata.
// Outputs: Returns the decoded unsigned integer.
std::uint32_t read_le32(const unsigned char* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U) |
           (static_cast<std::uint32_t>(bytes[2]) << 16U) | (static_cast<std::uint32_t>(bytes[3]) << 24U);
}

// Purpose: Compute the FlitzZip CRC-32 over unsigned ARJ bytes.
// Inputs: `bytes` is a bounded byte span and `seed` is the prior finalized CRC state.
// Outputs: Returns the finalized CRC-32 value used by ARJ metadata and payload checks.
std::uint32_t crc32_unsigned(std::span<const unsigned char> bytes, std::uint32_t seed = 0) {
    return crc32(std::as_bytes(bytes), seed);
}

// Purpose: Add two ARJ byte counters while detecting unsigned wraparound.
// Inputs: `lhs` and `rhs` are byte counters and `message` labels diagnostics.
// Outputs: Returns the sum or throws `ArchiveError` before wraparound.
std::uint64_t checked_add_arj_bytes(std::uint64_t lhs, std::uint64_t rhs, const char* message) {
    if (rhs > std::numeric_limits<std::uint64_t>::max() - lhs) {
        throw ArchiveError(message);
    }
    return lhs + rhs;
}

// One synchronous ARJ pass borrows the caller's already admitted source.
// The Windows cursor commits only after an exact bounded read; each pass
// starts at offset zero, with no secondary pathname stream. Non-Windows
// keeps its original ifstream behavior and diagnostics.
class ArjInput final {
  public:
    explicit ArjInput(const PinnedSourceFile& source)
#ifdef _WIN32
        : source_(source) {
        try {
            source_.require_held_source_current();
        } catch (const SecurityError&) {
            throw ArchiveError("cannot open ARJ archive: " + path_diagnostic_utf8(source_.path()));
        }
#else
        : input_(source.path(), std::ios::binary) {
        if (!input_) {
            throw ArchiveError("cannot open ARJ archive: " + path_diagnostic_utf8(source.path()));
        }
#endif
    }

    ArjInput(const ArjInput&) = delete;
    ArjInput& operator=(const ArjInput&) = delete;

    void read_exact(char* buffer, std::size_t size, const char* label) {
#ifdef _WIN32
        static_assert(kArjIoBufferBytes <= 65536U);
        if (failed_ || cursor_ > source_.size() || size > kArjIoBufferBytes || size > source_.size() - cursor_) {
            failed_ = true;
            throw ArchiveError(std::string(label) + " is truncated");
        }
        if (size == 0U) {
            return;
        }
        try {
            const auto count = source_.exact_read_at(cursor_, std::span(reinterpret_cast<std::uint8_t*>(buffer), size));
            if (count != size) {
                throw SecurityError("held ARJ exact read failed");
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
            throw ArchiveError(std::string("failed to read ARJ ") + label + " offset");
        }
        return cursor_;
#else
        const auto pos = input_.tellg();
        if (pos == std::istream::pos_type(-1)) {
            throw ArchiveError(std::string("failed to read ARJ ") + label + " offset");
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

// Purpose: Validate that a declared ARJ payload range is inside the archive file.
// Inputs: `payload_offset` is the absolute payload start, `payload_size` is the declared compressed size, and
// `archive_size` is the file length. Outputs: Throws when the declared payload range is outside the archive.
void validate_payload_extent(std::uint64_t payload_offset, std::uint64_t payload_size, std::uint64_t archive_size) {
    const auto payload_end = checked_add_arj_bytes(payload_offset, payload_size, "ARJ payload extent overflows");
    if (payload_end > archive_size) {
        throw ArchiveError("ARJ payload extends past the end of the archive");
    }
}

// Purpose: Extract the first NUL-terminated string from an ARJ header suffix.
// Inputs: `header` is the basic header and `offset` is the first filename byte.
// Outputs: Returns the filename and advances `offset` after the NUL terminator; throws on malformed data.
std::string read_header_string(const std::vector<unsigned char>& header, std::size_t& offset) {
    if (offset >= header.size()) {
        throw ArchiveError("ARJ header string is missing");
    }
    const auto begin = offset;
    while (offset < header.size() && header[offset] != 0U) {
        ++offset;
    }
    if (offset >= header.size()) {
        throw ArchiveError("ARJ header string is not NUL terminated");
    }
    std::string value(reinterpret_cast<const char*>(header.data() + begin), offset - begin);
    ++offset;
    return value;
}

// Purpose: Normalize an ARJ member path before archive-wide path validation.
// Inputs: `raw_path` is untrusted ARJ filename metadata and may contain backslashes.
// Outputs: Returns a slash-separated safe relative path key or throws `SecurityError`.
std::string normalize_arj_entry_path(std::string raw_path) {
    std::ranges::replace(raw_path, '\\', '/');
    return normalize_archive_path_key(raw_path);
}

// Purpose: Read and validate all ARJ extended headers following one basic header.
// Inputs: `input` is positioned at the first extended-header size field.
// Outputs: Leaves the stream after the terminating zero-size extended header; throws on malformed CRC or oversized
// metadata.
void skip_arj_extended_headers(ArjInput& input, const ProgressCheckpoint& checkpoint) {
    std::uint64_t total_extended_bytes = 0;
    while (true) {
        invoke_archive_checkpoint(checkpoint);
        std::array<unsigned char, 2U> size_bytes{};
        input.read_exact(reinterpret_cast<char*>(size_bytes.data()), size_bytes.size(), "ARJ extended header size");
        const auto size = read_le16(size_bytes.data());
        if (size == 0U) {
            return;
        }
        total_extended_bytes =
            checked_add_arj_bytes(total_extended_bytes, size, "ARJ extended header byte count overflows");
        if (total_extended_bytes > kMaxArjExtendedHeaderBytes) {
            throw ArchiveError("ARJ extended headers exceed FlitzZip resource limits");
        }
        std::vector<unsigned char> bytes(size);
        input.read_exact(reinterpret_cast<char*>(bytes.data()), bytes.size(), "ARJ extended header");
        std::array<unsigned char, 4U> crc_bytes{};
        input.read_exact(reinterpret_cast<char*>(crc_bytes.data()), crc_bytes.size(), "ARJ extended header CRC");
        if (read_le32(crc_bytes.data()) != crc32_unsigned(bytes)) {
            throw ArchiveError("ARJ extended header CRC mismatch");
        }
    }
}

// Purpose: Parse one ARJ basic header and verify its header CRC.
// Inputs: `input` is positioned at an ARJ header id and `archive_size` bounds metadata reads.
// Outputs: Returns decoded header metadata or an end marker; leaves the stream after extended-header metadata.
ArjHeader read_arj_header(ArjInput& input, std::uint64_t archive_size, const ProgressCheckpoint& checkpoint) {
    const auto header_start = input.position("header");
    if (checked_add_arj_bytes(header_start, 4U, "ARJ header offset overflow") > archive_size) {
        throw ArchiveError("ARJ header extends past the end of the archive");
    }

    std::array<unsigned char, 4U> prefix{};
    input.read_exact(reinterpret_cast<char*>(prefix.data()), prefix.size(), "ARJ header prefix");
    if (!std::equal(kArjHeaderId.begin(), kArjHeaderId.end(), prefix.begin())) {
        throw ArchiveError("malformed ARJ header id");
    }
    const auto header_size = read_le16(prefix.data() + 2U);
    if (header_size == 0U) {
        ArjHeader end_header{};
        end_header.end_marker = true;
        return end_header;
    }
    if (header_size > kMaxArjBasicHeaderBytes) {
        throw ArchiveError("ARJ basic header exceeds format limit");
    }
    const auto header_crc_end = checked_add_arj_bytes(
        checked_add_arj_bytes(header_start, 4U, "ARJ header data start overflows"),
        checked_add_arj_bytes(header_size, 4U, "ARJ header CRC extent overflows"), "ARJ header data extent overflows");
    if (header_crc_end > archive_size) {
        throw ArchiveError("ARJ header extends past the end of the archive");
    }

    std::vector<unsigned char> header(header_size);
    input.read_exact(reinterpret_cast<char*>(header.data()), header.size(), "ARJ basic header");
    std::array<unsigned char, 4U> crc_bytes{};
    input.read_exact(reinterpret_cast<char*>(crc_bytes.data()), crc_bytes.size(), "ARJ basic header CRC");
    if (read_le32(crc_bytes.data()) != crc32_unsigned(header)) {
        throw ArchiveError("ARJ basic header CRC mismatch");
    }
    skip_arj_extended_headers(input, checkpoint);
    if (header.size() < kArjBaseHeaderBytes || header[0] < kArjBaseHeaderBytes || header[0] > header.size()) {
        throw ArchiveError("ARJ basic header is malformed");
    }

    std::size_t string_offset = header[0];
    auto name = read_header_string(header, string_offset);
    (void)read_header_string(header, string_offset);
    return ArjHeader{
        .flags = header[4],
        .method = header[5],
        .file_type = header[6],
        .dos_timestamp = read_le32(header.data() + 8U),
        .compressed_size = read_le32(header.data() + 12U),
        .original_size = read_le32(header.data() + 16U),
        .data_crc = read_le32(header.data() + 20U),
        .name = std::move(name),
    };
}

// Purpose: Validate ARJ flags that would require unsupported security or multipart policy.
// Inputs: `header` is decoded untrusted ARJ metadata.
// Outputs: Returns normally for supported flags; throws on encrypted, split, or extended-position entries.
void reject_unsupported_arj_flags(const ArjHeader& header) {
    if ((header.flags & kArjFlagGarbled) != 0U) {
        throw ArchiveError("encrypted ARJ entries are not supported");
    }
    if ((header.flags & kArjFlagVolume) != 0U) {
        throw ArchiveError("multi-volume ARJ entries are not supported");
    }
    if ((header.flags & kArjFlagExtendedFilePosition) != 0U) {
        throw ArchiveError("split ARJ file-position metadata is not supported");
    }
}

// Purpose: Validate a stored ARJ payload before destination writes.
// Inputs: `input` is positioned at the payload, `header` supplies size/CRC metadata, `archive_size` bounds reads,
// and `total_file_bytes` carries the admitted cumulative output extent.
// Outputs: Admits the cumulative output before reading payload bytes, then checks the stored data CRC.
void validate_stored_payload(ArjInput& input, const ArjHeader& header, std::uint64_t archive_size,
                             std::uint64_t& total_file_bytes, const ProgressCheckpoint& checkpoint) {
    const auto payload_pos = input.position("payload");
    validate_payload_extent(payload_pos, header.compressed_size, archive_size);
    if (header.compressed_size != header.original_size) {
        throw ArchiveError("stored ARJ entry has mismatched compressed and original sizes");
    }
    total_file_bytes =
        checked_add_arj_bytes(total_file_bytes, header.original_size, "ARJ extracted byte count overflows");
    if (total_file_bytes > kMaxPipelineMemoryBytes) {
        throw ArchiveError("ARJ extracted payload exceeds FlitzZip resource limits");
    }

    std::array<unsigned char, kArjIoBufferBytes> buffer{};
    std::uint64_t remaining = header.compressed_size;
    std::uint32_t crc = 0;
    while (remaining > 0U) {
        invoke_archive_checkpoint(checkpoint);
        const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
        input.read_exact(reinterpret_cast<char*>(buffer.data()), chunk, "ARJ stored payload");
        crc = crc32_unsigned(std::span<const unsigned char>(buffer.data(), chunk), crc);
        remaining -= chunk;
    }
    if (crc != header.data_crc) {
        throw ArchiveError("ARJ stored payload CRC mismatch");
    }
}

// Purpose: Convert a decoded ARJ local header into trusted extraction metadata.
// Inputs: `input` is positioned at payload data, `header` is decoded untrusted metadata, `archive_size` bounds payload
// extents, and `validation_entries` receives path-validation records. The two counters bound retained logical paths
// and admitted stored output. Outputs: Returns metadata for a supported file or directory entry, or throws on refusal.
ArjEntryMetadata scan_arj_entry(ArjInput& input, const ArjHeader& header, std::uint64_t archive_size,
                                std::vector<ArchivePathValidationEntry>& validation_entries,
                                std::uint64_t& total_path_bytes, std::uint64_t& total_file_bytes,
                                const ProgressCheckpoint& checkpoint) {
    reject_unsupported_arj_flags(header);
    if (header.file_type != kArjFileBinary && header.file_type != kArjFileText &&
        header.file_type != kArjFileDirectory) {
        throw ArchiveError("unsupported ARJ entry type");
    }
    const auto normalized = normalize_arj_entry_path(header.name);
    const bool directory = header.file_type == kArjFileDirectory;
    total_path_bytes = checked_add_archive_path_metadata_bytes(total_path_bytes, normalized.size(), "ARJ paths");
    validation_entries.push_back(ArchivePathValidationEntry{.path = normalized, .directory = directory});

    const auto payload_pos = input.position("payload");
    if (directory) {
        if (header.compressed_size != 0U || header.original_size != 0U) {
            throw ArchiveError("ARJ directory entry unexpectedly contains payload bytes");
        }
    } else {
        if (header.method != kArjMethodStored) {
            throw ArchiveError("compressed ARJ methods are not supported by this FlitzZip build");
        }
        validate_stored_payload(input, header, archive_size, total_file_bytes, checkpoint);
    }
    return ArjEntryMetadata{
        .path = normalized,
        .payload_offset = payload_pos,
        .size = header.original_size,
        .crc = header.data_crc,
        .directory = directory,
        .modified = archive_timestamp_from_local_dos(static_cast<std::uint16_t>(header.dos_timestamp >> 16U),
                                                     static_cast<std::uint16_t>(header.dos_timestamp)),
    };
}

// Purpose: Scan a full ARJ archive and validate metadata plus stored payload CRCs before extraction.
// Inputs: `source` pins the ARJ file. `checkpoint` may cancel during validation.
// Outputs: Returns trusted extraction metadata; throws on malformed headers, unsafe paths, unsupported methods,
// duplicates, or corrupt stored data.
ArjScanResult scan_arj(const PinnedSourceFile& source, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    const auto archive_size = source.size();
    ArjInput input(source);
    const auto main_header = read_arj_header(input, archive_size, checkpoint);
    if (main_header.end_marker || main_header.file_type != kArjFileComment) {
        throw ArchiveError("ARJ archive is missing the main header");
    }
    if ((main_header.flags & kArjFlagVolume) != 0U) {
        throw ArchiveError("multi-volume ARJ archives are not supported");
    }

    ArjScanResult result;
    std::uint64_t total_path_bytes = 0;
    std::vector<ArchivePathValidationEntry> validation_entries;
    while (true) {
        invoke_archive_checkpoint(checkpoint);
        if (result.entries.size() >= kMaxArchiveEntries) {
            throw ArchiveError("ARJ archive contains too many entries");
        }
        const auto header = read_arj_header(input, archive_size, checkpoint);
        if (header.end_marker) {
            break;
        }
        const auto entry = scan_arj_entry(input, header, archive_size, validation_entries, total_path_bytes,
                                          result.total_file_bytes, checkpoint);
        result.entries.push_back(entry);
    }
    invoke_archive_checkpoint(checkpoint);
    validate_archive_path_set(validation_entries);
    return result;
}

// Purpose: Publish one validated stored ARJ file payload.
// Inputs: `input` is an archive stream, `entry` is trusted scan metadata, `target` is the destination file, and
// `overwrite` controls replacement. Outputs: Writes and atomically publishes the file, or throws without leaving a
// final partial output. Caller-owned progress/observer remain live and may interrupt between bounded windows
// or before publication; successful payload bytes advance progress exactly once.
void extract_arj_file_payload(ArjInput& input, const ArjEntryMetadata& entry, const std::filesystem::path& target,
                              bool overwrite, ProgressState& progress, const ProgressCallback& progress_callback) {
    input.seek(entry.payload_offset, "ARJ payload");
    auto temporary_target = reserve_file_publish_target(target);
    try {
        std::ofstream output(temporary_target.file, std::ios::binary);
        if (!output) {
            throw ArchiveError("failed to create temporary extracted file: " + path_diagnostic_utf8(target));
        }
        std::array<unsigned char, kArjIoBufferBytes> buffer{};
        std::uint64_t remaining = entry.size;
        std::uint32_t crc = 0;
        while (remaining > 0U) {
            publish_progress(progress, progress_callback);
            const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
            input.read_exact(reinterpret_cast<char*>(buffer.data()), chunk, "ARJ file payload");
            output.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(chunk));
            if (!output) {
                throw ArchiveError("failed to write temporary extracted file: " + path_diagnostic_utf8(target));
            }
            crc = crc32_unsigned(std::span<const unsigned char>(buffer.data(), chunk), crc);
            remaining -= chunk;
            progress.add_bytes(chunk);
        }
        if (crc != entry.crc) {
            throw ArchiveError("ARJ file payload CRC mismatch during publish");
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

OperationStats verify_arj(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto source = pin_source_file(archive_path);
    const auto scanned = scan_arj(source, make_archive_verification_checkpoint(progress_callback));
    OperationStats stats;
    stats.input_bytes = source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    publish_archive_verification_complete(progress_callback, stats.output_bytes, stats.entries);
    return stats;
}

// Purpose: Extract supported stored ARJ entries with repeated CRC validation and verified publication.
// Inputs: `requested_archive` is pinned across both passes; destination, overwrite and progress_callback select output.
// Outputs: Returns extraction telemetry or throws before retaining any unverified file.
OperationStats extract_arj(const std::filesystem::path& requested_archive, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_arj_in_context(requested_archive, {.directory = destination, .overwrite = overwrite},
                                  progress_callback);
}

OperationStats extract_arj_in_context(const std::filesystem::path& requested_archive,
                                      const ExtractionDestination& destination,
                                      const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    if (destination.staging && !destination.staging->owns_staging_directory(destination.directory)) {
        throw ArchiveError("ARJ restore requires its active extraction staging directory");
    }
    const auto archive_source = pin_source_file(requested_archive);
    // Scan is synchronous: borrow the original stateful observer, rather than cloning it.
    const auto validation_checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    const auto scanned = scan_arj(archive_source, validation_checkpoint);
    {
        std::vector<ArchiveMaterializationPath> materialization_paths;
        materialization_paths.reserve(scanned.entries.size());
        for (const auto& entry : scanned.entries) {
            invoke_archive_checkpoint(validation_checkpoint);
            materialization_paths.push_back({.path = entry.path});
        }
        validate_archive_materialization_paths(materialization_paths);
    }
    auto timestamps = collect_archive_directory_timestamps(scanned.entries, destination, &ArjEntryMetadata::path,
                                                           validation_checkpoint);
    create_verified_directories(destination.directory);

    ArjInput input(archive_source);

    ProgressState progress;
    progress.start(OperationKind::Extract, scanned.total_file_bytes, scanned.entries.size());
    for (const auto& entry : scanned.entries) {
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination.directory, entry.path);
        if (entry.directory) {
            create_verified_directories(target);
        } else {
            extract_arj_file_payload(input, entry, target, destination.overwrite, progress, progress_callback);
        }
        progress.finish_entry();
        publish_progress(progress, progress_callback);
    }
    publish_archive_directory_timestamps(destination, std::move(timestamps),
                                         make_archive_progress_checkpoint(progress, progress_callback));

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = scanned.total_file_bytes;
    stats.entries = static_cast<std::uint64_t>(scanned.entries.size());
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

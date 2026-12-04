#include "zip/zip_adapter.hpp"

#include "core/archive_member_selection.hpp"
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
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <exception>
#include <fstream>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <sys/utime.h>
#include <vector>
#include <windows.h>

#include "miniz.h"

namespace flitzzip {
namespace {

constexpr int kFirstDosYear = 1980 - 1900;
constexpr int kLastDosYear = 2107 - 1900;

bool zip_dos_year_in_range(const std::tm& calendar) {
    return calendar.tm_year >= kFirstDosYear && calendar.tm_year <= kLastDosYear;
}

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
// Inputs: `zip` is an initialized reader. `checkpoint` may cancel admission.
// Outputs: Returns bounded decoded paths and counts.
ZipScanResult scan_zip_entries(mz_zip_archive& zip, const ProgressCheckpoint& checkpoint) {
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

// Borrow the pinned ZIP reader for local header and payload reads. After two
// successive local headers share an aligned window, retain it for small reads.
// Extraction of a large packed member and reads crossing the window use the original callback.
class ZipReadWindow {
  public:
    explicit ZipReadWindow(mz_zip_archive& zip) noexcept
        : zip_(zip), original_read_(zip.m_pRead), original_context_(zip.m_pIO_opaque) {
        zip_.m_pRead = read_cached;
        zip_.m_pIO_opaque = this;
    }

    ZipReadWindow(const ZipReadWindow&) = delete;
    ZipReadWindow& operator=(const ZipReadWindow&) = delete;

    ~ZipReadWindow() {
        zip_.m_pRead = original_read_;
        zip_.m_pIO_opaque = original_context_;
    }

    // Purpose: Choose which archive reads the current member can reuse.
    // Inputs: `header_offset` and `packed_bytes` describe the local record. `retain_header` enables timestamp fallback.
    // Outputs: Adjusts the read window and optionally remembers the fixed header when Miniz decodes the payload.
    void begin_entry(mz_uint64 header_offset, mz_uint64 packed_bytes = 0U, bool retain_header = false) noexcept {
        entry_header_ = retain_header ? std::optional{header_offset} : std::nullopt;
        retained_header_ = false;
        const auto start = header_offset - header_offset % window_bytes;
        active_ = packed_bytes < window_bytes && header_window_ == start;
        header_window_ = start;
        if (active_ && !allocation_attempted_) {
            allocation_attempted_ = true;
            bytes_.reset(new (std::nothrow) unsigned char[window_bytes]);
        }
    }

    // Purpose: Read the current member's optional local extra fields.
    // Inputs: The current member was started with `retain_header`. The reader is still borrowed.
    // Outputs: Returns a view valid until the next local-extra read, or an empty view when absent or unreadable.
    std::span<const unsigned char> local_extra() {
        const auto limit = std::min(zip_.m_archive_size, zip_.m_central_directory_file_ofs);
        if (!entry_header_ || *entry_header_ > limit || local_header_.size() > limit - *entry_header_) {
            return {};
        }
        if (!retained_header_ &&
            read(*entry_header_, local_header_.data(), local_header_.size()) != local_header_.size()) {
            return {};
        }
        if (MZ_READ_LE32(local_header_.data()) != 0x04034b50) {
            return {};
        }
        const auto extra_length = MZ_READ_LE16(local_header_.data() + 28);
        const auto header_length = local_header_.size() + MZ_READ_LE16(local_header_.data() + 26);
        if (extra_length == 0 || header_length + extra_length > limit - *entry_header_) {
            return {};
        }
        extra_.resize(extra_length);
        if (read(*entry_header_ + header_length, extra_.data(), extra_.size()) != extra_.size()) {
            return {};
        }
        return extra_;
    }

  private:
    static constexpr std::size_t window_bytes = 4U * 1024U;

    static std::size_t read_cached(void* context, mz_uint64 offset, void* output, std::size_t size) noexcept {
        auto& self = *static_cast<ZipReadWindow*>(context);
        const auto count = self.read(offset, output, size);
        if (self.entry_header_ == offset && size == self.local_header_.size() && count == size) {
            std::memcpy(self.local_header_.data(), output, size);
            self.retained_header_ = true;
        }
        return count;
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
    std::optional<mz_uint64> entry_header_;
    std::array<unsigned char, 30> local_header_{};
    std::vector<unsigned char> extra_;
    std::size_t loaded_bytes_ = 0;
    bool active_ = false;
    bool allocation_attempted_ = false;
    bool retained_header_ = false;
};

struct ZipExtraTimes {
    std::optional<ArchiveTimestamp> ntfs;
    std::optional<std::uint32_t> extended;
};

// Purpose: Visit complete, length-prefixed ZIP extra records or NTFS attribute tags.
// Inputs: `fields` holds borrowed little-endian records and `visit` accepts each ID and bounded body.
// Outputs: Calls `visit` in record order, stopping at an incomplete record.
template <typename Visitor> void visit_zip_extra_records(std::span<const unsigned char> fields, Visitor visit) {
    constexpr std::size_t header_bytes = 4;
    while (fields.size() >= header_bytes) {
        const auto id = MZ_READ_LE16(fields.data());
        const auto length = MZ_READ_LE16(fields.data() + 2);
        fields = fields.subspan(header_bytes);
        if (length > fields.size()) {
            return;
        }
        visit(id, fields.first(length));
        fields = fields.subspan(length);
    }
}

std::optional<ArchiveTimestamp> read_zip_ntfs_time(std::span<const unsigned char> body) {
    constexpr std::size_t reserved_bytes = 4;
    constexpr std::size_t time_record_bytes = 24;
    std::optional<ArchiveTimestamp> result;
    if (body.size() >= reserved_bytes) {
        visit_zip_extra_records(body.subspan(reserved_bytes), [&](auto tag, auto data) {
            if (tag != 1 || data.size() != time_record_bytes || result) {
                return;
            }
            const auto ticks = MZ_READ_LE64(data.data());
            result = archive_timestamp_from_windows_ticks(ticks);
        });
    }
    return result;
}

ZipExtraTimes read_zip_extra_times(std::span<const unsigned char> fields) {
    ZipExtraTimes times;
    visit_zip_extra_records(fields, [&](auto id, auto body) {
        constexpr unsigned ntfs_id = 0x000a;
        constexpr unsigned extended_id = 0x5455;
        constexpr std::size_t extended_time_bytes = 5;
        constexpr unsigned modification_flag = 1U;
        if (id == ntfs_id && !times.ntfs) {
            times.ntfs = read_zip_ntfs_time(body);
        } else if (id == extended_id && !times.extended && body.size() >= extended_time_bytes &&
                   (body[0] & modification_flag) != 0) {
            times.extended = MZ_READ_LE32(body.data() + 1);
        }
    });
    return times;
}

ZipExtraTimes zip_central_extra_times(mz_zip_archive& zip, mz_uint index) {
    mz_uint size = 0;
    const auto* fields = flitzzip_mz_zip_reader_central_extra(&zip, index, &size);
    return fields ? read_zip_extra_times({fields, size}) : ZipExtraTimes{};
}

// Purpose: Recover the first available UTC modification time at the highest stored precision.
// Inputs: `central` has the indexed fields, `reader` is positioned at the same member, and `dos` is its local
// calendar value interpreted as Unix seconds by Miniz. For local fallback the reader must retain local headers.
// Outputs: Returns NTFS ticks, Extended Timestamp seconds, or no UTC timestamp. Central fields win within a type.
std::optional<ArchiveTimestamp> resolve_zip_extra_time(const ZipExtraTimes& central, ZipReadWindow& reader,
                                                       MZ_TIME_T dos) {
    if (central.ntfs) {
        return central.ntfs;
    }
    const auto local = read_zip_extra_times(reader.local_extra());
    if (local.ntfs) {
        return local.ntfs;
    }
    const auto extended = central.extended ? central.extended : local.extended;
    if (!extended) {
        return std::nullopt;
    }
    const auto signed_seconds = std::bit_cast<std::int32_t>(*extended);
    const auto unsigned_seconds = static_cast<std::int64_t>(*extended);
    // Some writers use unsigned seconds past 2038. The DOS date must corroborate that interpretation
    // within two days to allow for differing source and restore time zones.
    constexpr auto tolerance = std::chrono::seconds{std::chrono::days{2}}.count();
    const bool unsigned_time =
        signed_seconds < 0 && dos >= unsigned_seconds - tolerance && dos <= unsigned_seconds + tolerance;
    return ArchiveTimestamp{std::chrono::seconds{unsigned_time ? unsigned_seconds : signed_seconds}};
}

std::optional<ArchiveTimestamp> zip_directory_time(mz_zip_archive& zip, mz_uint index,
                                                   const mz_zip_archive_file_stat& stat, ZipReadWindow& reader) {
    const auto central = zip_central_extra_times(zip, index);
    if (!central.ntfs) {
        reader.begin_entry(stat.m_local_header_ofs, 0, true);
    }
    if (const auto utc = resolve_zip_extra_time(central, reader, stat.m_time)) {
        return utc;
    }
    std::tm calendar{};
    // An unset DOS date can be normalized by the CRT to a day before 1980.
    if (localtime_s(&calendar, &stat.m_time) != 0 || !zip_dos_year_in_range(calendar)) {
        return std::nullopt;
    }
    return ArchiveTimestamp{std::chrono::seconds{stat.m_time}};
}

// Read the local-header contract used by ZIP verify and inventory.
mz_zip_archive_file_stat checked_zip_entry_headers(mz_zip_archive& zip, mz_uint i, const std::string& path,
                                                   ZipReadWindow& read_window) {
    mz_zip_archive_file_stat stat{};
    const bool found = mz_zip_reader_file_stat(&zip, i, &stat) != 0;
    if (found) {
        read_window.begin_entry(stat.m_local_header_ofs);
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

// Purpose: Bound a captured source modification time to the ZIP DOS calendar.
// Inputs: `ticks` is the source's native Windows FILETIME value.
// Outputs: Returns a Unix epoch value whose local calendar date fits the ZIP timestamp field.
MZ_TIME_T zip_source_dos_time(std::uint64_t ticks) {
    constexpr std::uint64_t ticks_per_second = 10000000;
    constexpr std::int64_t unix_epoch_offset = 11644473600;
    const MZ_TIME_T modified_time = static_cast<std::int64_t>(ticks / ticks_per_second) - unix_epoch_offset;
    std::tm calendar{};
    const bool converted = localtime_s(&calendar, &modified_time) == 0;
    if (converted && zip_dos_year_in_range(calendar)) {
        return modified_time;
    }

    // Miniz encodes the timestamp in local time, including the two-second resolution.
    const bool before_range = converted ? calendar.tm_year < kFirstDosYear : modified_time < 0;
    std::tm boundary{};
    boundary.tm_year = before_range ? kFirstDosYear : kLastDosYear;
    boundary.tm_mon = before_range ? 0 : 11;
    boundary.tm_mday = before_range ? 1 : 31;
    boundary.tm_hour = before_range ? 0 : 23;
    boundary.tm_min = before_range ? 0 : 59;
    boundary.tm_sec = before_range ? 0 : 58;
    boundary.tm_isdst = -1;
    return std::mktime(&boundary);
}

// Purpose: Capture a ZIP directory time before reserving the archive output.
// Inputs: `path` is the absolute Windows I/O path to an admitted source directory.
// Outputs: Returns its bounded local DOS timestamp when metadata is available.
std::optional<MZ_TIME_T> zip_source_directory_time(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA metadata{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &metadata)) {
        return std::nullopt;
    }
    const auto& time = metadata.ftLastWriteTime;
    return zip_source_dos_time(static_cast<std::uint64_t>(time.dwHighDateTime) << 32U | time.dwLowDateTime);
}

// Purpose: Write a ZIP directory entry with its source modification time when available.
// Inputs: `zip` is an open writer, `entry` is a selected directory, and `modified_time` was sampled before staging.
// Outputs: Adds the directory marker or throws ArchiveError if miniz refuses it.
void add_zip_directory(mz_zip_archive& zip, const ManifestEntry& entry, std::optional<MZ_TIME_T> modified_time) {
    const auto name = entry.archive_path.ends_with('/') ? entry.archive_path : entry.archive_path + "/";
    if (!mz_zip_writer_add_mem_ex_v2(&zip, name.c_str(), nullptr, 0, nullptr, 0, MZ_NO_COMPRESSION, 0, 0,
                                     modified_time ? &*modified_time : nullptr, nullptr, 0, nullptr, 0)) {
        throw ArchiveError("failed to add ZIP directory: " + entry.archive_path);
    }
}

// Purpose: Write a pinned ZIP file with its source modification time and bounded progress.
// Inputs: `zip` is the open writer, `entry` carries the timestamp verified by the caller's source lock, and
// `effort` is the ZIP compression level.
// `progress` tracks the operation and `callback` can cancel during a read.
// Outputs: Adds the complete file or throws on cancellation or incomplete I/O.
void add_zip_source(mz_zip_archive& zip, const ManifestEntry& entry, int effort, ProgressState& progress,
                    const ProgressCallback& callback) {
    const auto path = windows_api_path(entry.source_path);
    const auto modified_time = zip_source_dos_time(static_cast<std::uint64_t>(entry.identity.last_write_time));
    std::ifstream source(std::filesystem::path(path), std::ios::binary);
    if (!source) {
        throw ArchiveError("cannot open ZIP source: " + entry.archive_path);
    }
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

// Purpose: Decode a member into a reserved private file.
// Inputs: `zip` and `index` select the member. `metadata` supplies its declared length. `temporary` is the
// reserved output. `progress` tracks decoded bytes and `callback` can cancel before publication.
// Outputs: Closes a complete decoded file or throws on decoder, output or observer failure.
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
}

// Purpose: Snapshot directory entries whose current times are governed by the destination filesystem.
// Inputs: `output` specifies the destination and publication mode, `paths` holds admitted member paths in
// archive order and `checkpoint` may cancel the preparation. The destination tree is still unmodified.
// Outputs: Marks existing directory entries by index for a direct restore without overwrite.
std::vector<bool> existing_zip_directories(const ExtractionDestination& output,
                                           const std::vector<ArchivePathValidationEntry>& paths,
                                           const ProgressCheckpoint& checkpoint) {
    if (output.overwrite || output.staging || std::ranges::none_of(paths, &ArchivePathValidationEntry::directory) ||
        inspect_path_object(output.directory) == PathObject::Missing) {
        return {};
    }
    std::vector<bool> existing(paths.size());
    for (std::size_t i = 0; i < paths.size(); ++i) {
        if (paths[i].directory) {
            invoke_archive_checkpoint(checkpoint);
            const auto directory = safe_join_archive_path(output.directory, paths[i].path, ArchivePathEncoding::Utf8);
            existing[i] = inspect_path_object(directory) != PathObject::Missing;
        }
    }
    return existing;
}

}  // namespace

OperationStats compress_zip(const std::vector<std::filesystem::path>& sources,
                            const std::filesystem::path& output_archive, int compression_level,
                            const ProgressCallback& progress_callback, bool verify_after_write) {
    if (compression_level < kMinCompressionLevel || compression_level > kMaxCompressionLevel) {
        throw ArchiveError("ZIP compression level must be between 1 and 9");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(sources, output_archive);
    // Reserving a ZIP inside its source tree can change the containing folder's timestamp.
    std::vector<std::optional<MZ_TIME_T>> directory_times;
    directory_times.reserve(manifest.entries.size() - static_cast<std::size_t>(manifest.file_count));
    for (const auto& entry : manifest.entries) {
        if (entry.directory) {
            directory_times.push_back(zip_source_directory_time(windows_api_path(entry.source_path)));
        }
    }
    auto next_directory_time = directory_times.cbegin();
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
                add_zip_directory(zip, entry, *next_directory_time);
                ++next_directory_time;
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
        publish_progress(progress, progress_callback);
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
    ZipReadWindow read_window(zip);
    for (mz_uint i = 0; i < scan.paths.size(); ++i) {
        invoke_archive_checkpoint(checkpoint);
        auto& member = scan.paths[i];
        const auto stat = checked_zip_entry_headers(zip, i, member.path, read_window);
        member.path = normalize_archive_path_key(member.path);
        inventory.members.push_back(
            {std::move(member.path), member.directory, member.directory ? 0U : stat.m_uncomp_size});
    }
    return inventory;
}

OperationStats verify_zip(const std::filesystem::path& requested_archive, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    const auto& archive_path = archive_source.path();
    const auto preparing = make_archive_verification_checkpoint(progress_callback);
    invoke_archive_checkpoint(preparing);
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_file(&zip, zip_filesystem_path(archive_path).c_str(),
                                 MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)) {
        throw ArchiveError("cannot open ZIP archive: " + path_diagnostic_utf8(archive_path));
    }
    const std::unique_ptr<mz_zip_archive, decltype(&mz_zip_reader_end)> cleanup(&zip, mz_zip_reader_end);
    const auto scan = scan_zip_entries(zip, preparing);
    ProgressState progress;
    progress.start(OperationKind::Verify, scan.total_bytes, scan.paths.size());
    publish_progress(progress, progress_callback);
    ZipReadWindow read_window(zip);
    for (mz_uint i = 0; i < scan.paths.size(); ++i) {
        const auto& entry = scan.paths[i];
        progress.set_current(entry.path);
        publish_progress(progress, progress_callback);
        const auto stat = checked_zip_entry_headers(zip, i, entry.path, read_window);
        ZipDecodedOutput output{
            .progress = progress, .callback = progress_callback, .sink = nullptr, .expected_bytes = stat.m_uncomp_size};
        const bool decoded = mz_zip_reader_extract_to_callback(&zip, i, consume_zip_decoded_output, &output, 0) != 0;
        if (output.failure) {
            std::rethrow_exception(output.failure);
        }
        if (!decoded || output.decoded_bytes != stat.m_uncomp_size || (stat.m_uncomp_size == 0 && stat.m_crc32 != 0)) {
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
    return stats;
}

OperationStats extract_zip(const std::filesystem::path& requested_archive, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback) {
    return extract_zip_in_context(requested_archive, {.directory = destination, .overwrite = overwrite},
                                  progress_callback);
}

namespace {

struct ZipRestoreRange {
    mz_uint first = 0;
    mz_uint end = 0;
    std::uint64_t total_bytes = 0;
};

// Purpose: Resolve the entries and progress total for a ZIP restore.
// Inputs: `zip` and `scan` describe the admitted central directory. `member` optionally selects one file.
// Outputs: Returns a contiguous archive-order range or throws if selection or metadata cannot be resolved.
ZipRestoreRange zip_restore_range(mz_zip_archive& zip, const ZipScanResult& scan,
                                  std::optional<std::string_view> member, const ProgressCheckpoint& checkpoint) {
    if (!member) {
        return {.end = mz_zip_reader_get_num_files(&zip), .total_bytes = scan.total_bytes};
    }
    const auto& file = find_archive_file(std::span<const ArchivePathValidationEntry>(scan.paths), *member, checkpoint);
    const auto position = static_cast<mz_uint>(&file - scan.paths.data());
    mz_zip_archive_file_stat stat{};
    if (!mz_zip_reader_file_stat(&zip, position, &stat)) {
        throw ArchiveError("failed to read ZIP entry metadata");
    }
    return {.first = position, .end = position + 1U, .total_bytes = stat.m_uncomp_size};
}

// Purpose: Restore ZIP entries through the same file and directory publication code.
// Inputs: Pinned archive path, publication context, optional exact file selector and observer.
// Outputs: Verifies the selected payloads before publication and returns statistics for the restored entries.
OperationStats extract_zip_impl(const std::filesystem::path& requested_archive, const ExtractionDestination& output,
                                std::optional<std::string_view> member, const ProgressCallback& progress_callback) {
    const auto& destination = output.directory;
    const bool overwrite = output.overwrite;
    auto* const staging = output.staging;
    if (staging && !staging->owns_staging_directory(destination)) {
        throw ArchiveError("ZIP restore requires its active extraction staging directory");
    }
    const auto started = std::chrono::steady_clock::now();
    const auto archive_source = pin_source_file(requested_archive);
    const auto& archive_path = archive_source.path();
    const auto preparing = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    invoke_archive_checkpoint(preparing);
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_file(&zip, zip_filesystem_path(archive_path).c_str(),
                                 MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)) {
        throw ArchiveError("cannot open ZIP archive: " + path_diagnostic_utf8(archive_path));
    }
    const std::unique_ptr<mz_zip_archive, decltype(&mz_zip_reader_end)> cleanup(&zip, mz_zip_reader_end);
    const auto scan = scan_zip_entries(zip, preparing);
    const auto range = zip_restore_range(zip, scan, member, preparing);
    const auto file_count = range.end - range.first;

    const auto existing_directories =
        member ? std::vector<bool>{} : existing_zip_directories(output, scan.paths, preparing);
    std::vector<ArchiveDirectoryTimestamp> directory_timestamps;
    create_verified_directories(destination);
    ProgressState progress;
    progress.start(OperationKind::Extract, range.total_bytes, file_count);

    ZipReadWindow read_window(zip);
    for (auto i = range.first; i < range.end; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
            throw ArchiveError("failed to read ZIP entry metadata");
        }
        const auto& name = scan.paths[i].path;
        progress.set_current(name);
        publish_progress(progress, progress_callback);
        const auto target = safe_join_archive_path(destination, name, ArchivePathEncoding::Utf8);
        if (stat.m_is_directory) {
            if (existing_directories.empty() || !existing_directories[i]) {
                if (const auto time = zip_directory_time(zip, i, stat, read_window)) {
                    directory_timestamps.push_back({name, *time});
                }
            }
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
        const auto central_times = zip_central_extra_times(zip, i);
        read_window.begin_entry(stat.m_local_header_ofs, stat.m_comp_size, !central_times.ntfs);
        write_zip_member(zip, i, stat, temporary_target.file, progress, progress_callback);
        const auto modified = resolve_zip_extra_time(central_times, read_window, stat.m_time);
        if (!modified) {
            struct __utimbuf64 times{stat.m_time, stat.m_time};
            if (_wutime64(temporary_target.file.c_str(), &times) != 0) {
                throw ArchiveError("failed to restore ZIP entry timestamp");
            }
        }
        commit_verified_file(temporary_target, target, overwrite, modified);
        progress.finish_entry();
    }
    publish_archive_directory_timestamps(output, std::move(directory_timestamps),
                                         [&] { publish_progress(progress, progress_callback); });
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = archive_source.size();
    stats.output_bytes = range.total_bytes;
    stats.entries = file_count;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace

OperationStats extract_zip_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback) {
    return extract_zip_impl(archive_path, output, std::nullopt, progress_callback);
}

OperationStats extract_zip_member_in_context(const std::filesystem::path& archive_path,
                                             const ExtractionDestination& output, std::string_view member,
                                             const ProgressCallback& progress_callback) {
    return extract_zip_impl(archive_path, output, member, progress_callback);
}

}  // namespace flitzzip

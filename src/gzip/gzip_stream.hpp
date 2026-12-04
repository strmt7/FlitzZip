#pragma once

#include "core/archive_input_range.hpp"
#include "core/progress.hpp"
#include "core/resource_limits.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <istream>
#include <memory>
#include <optional>
#include <ostream>

namespace flitzzip {

// Purpose: Stream Gzip-compressed bytes to a file while writing a valid single-member wrapper.
// Inputs: Construct with `output_path` and a 1-9 miniz `compression_level`; callers write uncompressed bytes through
// the `std::ostream` interface. Outputs: Writes Gzip header, raw deflate payload, and CRC32/ISIZE trailer; throws on
// I/O or compressor failure. Invalid effort is rejected before opening the destination.
class GzipOutputStream final : public std::ostream {
  public:
    explicit GzipOutputStream(const std::filesystem::path& output_path,
                              int compression_level = kDefaultCompressionLevel);

    // Purpose: Open a Gzip stream whose member can carry a source modification time.
    // Inputs: `output_path` and `compression_level` select encoding. `modification_seconds` is the RFC 1952 field.
    // Outputs: Installs the encoder and writes its header. A zero time marks an undated member.
    GzipOutputStream(const std::filesystem::path& output_path, int compression_level,
                     std::uint32_t modification_seconds);
    ~GzipOutputStream() override;

    GzipOutputStream(const GzipOutputStream&) = delete;
    GzipOutputStream& operator=(const GzipOutputStream&) = delete;

    // Purpose: Finish the deflate stream and append the Gzip trailer.
    // Inputs: None.
    // Outputs: Flushes and closes the file; repeated calls are no-ops after success.
    void close();

    // Purpose: Report uncompressed bytes accepted by the stream.
    // Inputs: None.
    // Outputs: Returns the byte count before modulo truncation for Gzip ISIZE.
    [[nodiscard]] std::uint64_t input_bytes() const;

    // Purpose: Report compressed file bytes written by the stream.
    // Inputs: None.
    // Outputs: Returns header, compressed payload, and trailer bytes written so far.
    [[nodiscard]] std::uint64_t output_bytes() const;

  private:
    class Buffer;
    std::unique_ptr<Buffer> buffer_;
};

// Decode successive Gzip members as one byte stream. The reader pins its source
// and parents until destruction. A supplied checkpoint is owned by the reader
// and may run synchronously before subsequent input windows, including during
// construction for a large header. Its exception propagates unchanged. The
// checkpoint must not access the reader or call back into it.
// An explicit range limits decoding and input counts to those source bytes.
class GzipInputStream final : public std::istream {
  public:
    explicit GzipInputStream(const std::filesystem::path& archive_path, ProgressCheckpoint checkpoint = {},
                             std::optional<ArchiveInputRange> range = std::nullopt);
    ~GzipInputStream() override;

    GzipInputStream(const GzipInputStream&) = delete;
    GzipInputStream& operator=(const GzipInputStream&) = delete;

    // Drain and validate every remaining member header, payload and trailer.
    // A previous decoder error remains terminal. Successful finish clears the
    // stream flags and can be repeated.
    void finish();

    // Write at most one owned decoded window, bounded by maximum_bytes. Zero
    // means EOF (or a zero maximum); short positive results are not EOF. This
    // does not update istream flags/gcount. Failed writes leave the window intact;
    // failed stream state throws ios_base::failure, other exceptions propagate.
    // No concurrent or reentrant source operation is permitted.
    [[nodiscard]] std::size_t transfer_to(std::ostream& output, std::size_t maximum_bytes);

    // Purpose: Report compressed archive bytes consumed by the stream source.
    // Inputs: None.
    // Outputs: Returns the `.gz` file byte size.
    [[nodiscard]] std::uint64_t input_bytes() const;

    // Report cumulative decoded bytes, before each member's ISIZE reduction.
    [[nodiscard]] std::uint64_t output_bytes() const;

    // Purpose: Report the last explicitly dated Gzip member after complete stream validation.
    // Inputs: None. Call after `finish()` succeeds.
    // Outputs: Returns Unix seconds from the last nonzero MTIME field, or zero when absent or unfinished.
    [[nodiscard]] std::uint32_t modification_seconds() const;

    // Report the byte extent from the first payload to the final trailer. This
    // excludes the initial header and final trailer and includes any framing
    // between members. For one member it is the Deflate payload size.
    [[nodiscard]] std::uint64_t compressed_payload_bytes() const;

    // Monotonic fetched-byte count within that extent. Buffered bytes can
    // precede their decoded output or validation.
    [[nodiscard]] std::uint64_t compressed_payload_read_bytes() const;

  private:
    class Buffer;
    std::unique_ptr<Buffer> buffer_;
};

}  // namespace flitzzip

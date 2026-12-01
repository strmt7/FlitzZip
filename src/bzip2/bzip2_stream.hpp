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

// Purpose: Stream Bzip2-compressed bytes to a file with libbzip2-managed framing.
// Inputs: Construct with `output_path` and a 1-9 libbzip2 block-size `compression_level`; callers write uncompressed
// bytes through the `std::ostream` interface. Outputs: Writes a complete `.bz2` stream; throws on I/O or compressor
// failure. Invalid effort is rejected before opening the destination.
class Bzip2OutputStream final : public std::ostream {
  public:
    explicit Bzip2OutputStream(const std::filesystem::path& output_path,
                               int compression_level = kDefaultCompressionLevel);
    ~Bzip2OutputStream() override;

    Bzip2OutputStream(const Bzip2OutputStream&) = delete;
    Bzip2OutputStream& operator=(const Bzip2OutputStream&) = delete;

    // Purpose: Finish the Bzip2 stream and close the destination file.
    // Inputs: None.
    // Outputs: Flushes and closes the file; repeated calls are no-ops after success.
    void close();

    // Purpose: Report uncompressed bytes accepted by the stream.
    // Inputs: None.
    // Outputs: Returns the byte count accepted by libbzip2.
    [[nodiscard]] std::uint64_t input_bytes() const;

    // Purpose: Report compressed file bytes written by the stream.
    // Inputs: None.
    // Outputs: Returns `.bz2` bytes written so far.
    [[nodiscard]] std::uint64_t output_bytes() const;

  private:
    class Buffer;
    std::unique_ptr<Buffer> buffer_;
};

// Decode successive Bzip2 members as one byte stream and validate each member's
// checksum. The source and its parent locks stay pinned until destruction.
// The optional owned checkpoint runs before subsequent compressed windows.
// It may throw to cancel and must not reenter the reader.
// An explicit range limits decoding and input counts to those source bytes.
class Bzip2InputStream final : public std::istream {
  public:
    explicit Bzip2InputStream(const std::filesystem::path& archive_path, ProgressCheckpoint checkpoint = {},
                              std::optional<ArchiveInputRange> range = std::nullopt);
    ~Bzip2InputStream() override;

    Bzip2InputStream(const Bzip2InputStream&) = delete;
    Bzip2InputStream& operator=(const Bzip2InputStream&) = delete;

    // Purpose: Drain unread compressed data so Bzip2 validation is forced.
    // Inputs: None.
    // Outputs: Throws if compressed payload validation fails.
    void finish();

    // Write at most one owned decoded window, bounded by maximum_bytes. Zero
    // means EOF (or a zero maximum); short positive results are not EOF. This
    // does not update istream flags/gcount. Failed writes leave the window intact;
    // failed stream state throws ios_base::failure, other exceptions propagate.
    // No concurrent or reentrant source operation is permitted.
    [[nodiscard]] std::size_t transfer_to(std::ostream& output, std::size_t maximum_bytes);

    // Purpose: Report compressed archive bytes consumed by the stream source.
    // Inputs: None.
    // Outputs: Returns the `.bz2` file byte size.
    [[nodiscard]] std::uint64_t input_bytes() const;

    // Purpose: Report uncompressed bytes emitted by the inflater.
    // Inputs: None.
    // Outputs: Returns bytes produced before EOF.
    [[nodiscard]] std::uint64_t output_bytes() const;

  private:
    class Buffer;
    std::unique_ptr<Buffer> buffer_;
};

}  // namespace flitzzip

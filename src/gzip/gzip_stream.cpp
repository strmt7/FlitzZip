#include "gzip/gzip_stream.hpp"

#include "core/decoded_input_buffer.hpp"
#include "core/path_text.hpp"
#include "core/pinned_archive_input.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <exception>
#include <fstream>
#include <limits>
#include <span>
#include <streambuf>
#include <string>
#include <utility>

#include "miniz.h"

namespace flitzzip {
namespace {

constexpr std::size_t kGzipStreamBufferBytes = 64U * 1024U;
constexpr std::size_t kGzipHeaderBytes = 10U;
constexpr std::size_t kGzipTrailerBytes = 8U;
constexpr std::uint8_t kGzipFlagHeaderCrc = 0x02U;
constexpr std::uint8_t kGzipFlagExtra = 0x04U;
constexpr std::uint8_t kGzipFlagName = 0x08U;
constexpr std::uint8_t kGzipFlagComment = 0x10U;
constexpr std::uint8_t kGzipReservedFlags = 0xE0U;

// Purpose: Add byte counts while detecting unsigned wraparound.
// Inputs: `total` is mutated by adding `bytes`; `context` identifies the counter for diagnostics.
// Outputs: Updates `total`, or throws before wraparound.
void checked_add_stream_bytes(std::uint64_t& total, std::uint64_t bytes, const char* context) {
    if (bytes > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError(std::string(context) + " byte count overflows");
    }
    total += bytes;
}

// Purpose: Write all bytes to a binary output stream while updating a telemetry counter.
// Inputs: `output` is the destination stream, `bytes` points to data, `size` is the byte count, and `written` is
// updated. Outputs: Appends bytes or throws on stream failure.
void write_counted(std::ofstream& output, const unsigned char* bytes, std::size_t size, std::uint64_t& written) {
    if (size == 0U) {
        return;
    }
    output.write(reinterpret_cast<const char*>(bytes), static_cast<std::streamsize>(size));
    if (!output) {
        throw ArchiveError("failed to write Gzip stream");
    }
    checked_add_stream_bytes(written, size, "Gzip output");
}

// Purpose: Validate a product compression level before passing it to miniz.
// Inputs: `compression_level` is the caller-selected 1-9 level.
// Outputs: Returns the validated miniz level or throws `ArchiveError`.
int gzip_compression_level(int compression_level) {
    if (compression_level < kMinCompressionLevel || compression_level > kMaxCompressionLevel) {
        throw ArchiveError("Gzip compression level must be between 1 and 9");
    }
    return compression_level;
}

// Purpose: Encode a Gzip 32-bit header or trailer field.
// Inputs: `value` is the unsigned field value.
// Outputs: Returns four little-endian bytes.
std::array<unsigned char, 4> gzip_le32_bytes(std::uint32_t value) {
    return {
        static_cast<unsigned char>(value & 0xFFU),
        static_cast<unsigned char>((value >> 8U) & 0xFFU),
        static_cast<unsigned char>((value >> 16U) & 0xFFU),
        static_cast<unsigned char>((value >> 24U) & 0xFFU),
    };
}

// Purpose: Write a little-endian 32-bit Gzip trailer field.
// Inputs: `output` is the destination stream, `value` is the field, and `written` is updated.
// Outputs: Appends four bytes or throws on stream failure.
void write_gzip_le32(std::ofstream& output, std::uint32_t value, std::uint64_t& written) {
    const auto bytes = gzip_le32_bytes(value);
    write_counted(output, bytes.data(), bytes.size(), written);
}

// Purpose: Read a little-endian 32-bit Gzip trailer field.
// Inputs: `bytes` points to at least four bytes.
// Outputs: Returns the decoded value.
std::uint32_t read_gzip_le32(const unsigned char* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U) |
           (static_cast<std::uint32_t>(bytes[2]) << 16U) | (static_cast<std::uint32_t>(bytes[3]) << 24U);
}

// Consume one member header without retaining variable-length fields. The CRC
// is incremental so even a long optional name or comment needs one source pass.
class GzipMemberHeader {
  public:
    explicit GzipMemberHeader(PinnedArchiveInputWindow<>& input) : input_(input) {}

    // Purpose: Read and validate one Gzip header and obtain its optional modification time.
    // Inputs: The borrowed input is positioned at the member header.
    // Outputs: Returns the unsigned MTIME field or throws on invalid framing.
    std::uint32_t read() {
        std::array<unsigned char, kGzipHeaderBytes> header{};
        read_field(header, "truncated Gzip member header");
        if (header[0] != 0x1FU || header[1] != 0x8BU || header[2] != 8U) {
            throw ArchiveError("invalid Gzip header");
        }
        const auto flags = header[3];
        if ((flags & kGzipReservedFlags) != 0U) {
            throw ArchiveError("Gzip header uses reserved flags");
        }
        // FTEXT is advisory. Return the original decoded bytes in every case.
        verify_crc_ = (flags & kGzipFlagHeaderCrc) != 0U;
        add_crc(header);
        if ((flags & kGzipFlagExtra) != 0U) {
            auto remaining = read_u16("truncated Gzip header extra field length");
            while (remaining != 0U) {
                const auto bytes = field_bytes("truncated Gzip header extra field");
                const auto count = std::min<std::size_t>(remaining, bytes.size());
                add_crc(bytes.first(count));
                input_.advance(count);
                remaining -= static_cast<std::uint32_t>(count);
            }
        }
        if ((flags & kGzipFlagName) != 0U) {
            skip_string("unterminated Gzip header name");
        }
        if ((flags & kGzipFlagComment) != 0U) {
            skip_string("unterminated Gzip header comment");
        }
        if (verify_crc_) {
            const auto crc = crc_ & 0xFFFFU;
            if (read_u16("truncated Gzip header CRC") != crc) {
                throw ArchiveError("Gzip header CRC mismatch");
            }
        }
        if (input_.remaining() <= kGzipTrailerBytes) {
            throw ArchiveError("Gzip member has no compressed payload");
        }
        return read_gzip_le32(header.data() + 4U);
    }

  private:
    void add_crc(std::span<const unsigned char> bytes) {
        if (verify_crc_) {
            crc_ = static_cast<std::uint32_t>(mz_crc32(crc_, bytes.data(), bytes.size()));
        }
    }

    void read_field(std::span<unsigned char> bytes, const char* short_read) {
        if (input_.remaining() < kGzipTrailerBytes + bytes.size()) {
            throw ArchiveError(short_read);
        }
        input_.read(bytes, short_read);
    }

    std::uint32_t read_u16(const char* short_read) {
        std::array<unsigned char, 2> bytes{};
        read_field(bytes, short_read);
        add_crc(bytes);
        return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U);
    }

    std::span<const unsigned char> field_bytes(const char* short_read) {
        if (input_.remaining() <= kGzipTrailerBytes) {
            throw ArchiveError(short_read);
        }
        const auto bytes = input_.available();
        return bytes.first(
            static_cast<std::size_t>(std::min<std::uint64_t>(bytes.size(), input_.remaining() - kGzipTrailerBytes)));
    }

    void skip_string(const char* short_read) {
        while (true) {
            const auto bytes = field_bytes(short_read);
            const auto terminator = std::find(bytes.begin(), bytes.end(), 0U);
            if (terminator != bytes.end()) {
                const auto count = static_cast<std::size_t>(terminator - bytes.begin()) + 1U;
                add_crc(bytes.first(count));
                input_.advance(count);
                return;
            }
            add_crc(bytes);
            input_.advance(bytes.size());
        }
    }

    PinnedArchiveInputWindow<>& input_;
    std::uint32_t crc_ = MZ_CRC32_INIT;
    bool verify_crc_ = false;
};

}  // namespace

class GzipOutputStream::Buffer final : public std::streambuf {
  public:
    // Purpose: Open a Gzip output file and initialize the raw-deflate encoder.
    // Inputs: `output_path` is the destination, `compression_level` is validated as 1-9, and
    // `modification_seconds` supplies the stored modification time.
    // Outputs: Creates the wrapper header and active compressor or throws on I/O/encoder failure.
    Buffer(const std::filesystem::path& output_path, int compression_level, std::uint32_t modification_seconds)
        : output_(output_path, std::ios::binary | std::ios::trunc) {
        if (!output_) {
            throw ArchiveError("cannot create Gzip stream: " + path_diagnostic_utf8(output_path));
        }
        std::array<unsigned char, kGzipHeaderBytes> header{0x1F, 0x8B, 8U, 0U, 0U, 0U, 0U, 0U, 0U, 255U};
        const auto timestamp = gzip_le32_bytes(modification_seconds);
        std::copy(timestamp.begin(), timestamp.end(), header.begin() + 4);
        write_counted(output_, header.data(), header.size(), output_bytes_);
        if (mz_deflateInit2(&stream_, gzip_compression_level(compression_level), MZ_DEFLATED, -MZ_DEFAULT_WINDOW_BITS,
                            9, MZ_DEFAULT_STRATEGY) != MZ_OK) {
            throw ArchiveError("failed to initialize Gzip compressor");
        }
        stream_active_ = true;
        crc32_ = static_cast<std::uint32_t>(mz_crc32(MZ_CRC32_INIT, nullptr, 0));
    }

    ~Buffer() override {
        try {
            close();
        } catch (...) {
            if (stream_active_) {
                mz_deflateEnd(&stream_);
                stream_active_ = false;
            }
        }
    }

    // Purpose: Finish compression and write the Gzip trailer.
    // Inputs: None.
    // Outputs: Closes compressor and output file; repeated calls are no-ops.
    void close() {
        if (closed_) {
            return;
        }
        int status = MZ_OK;
        do {
            stream_.next_out = output_buffer_.data();
            stream_.avail_out = static_cast<unsigned int>(output_buffer_.size());
            status = mz_deflate(&stream_, MZ_FINISH);
            if (status != MZ_OK && status != MZ_STREAM_END) {
                throw ArchiveError("Gzip compression failed during finalization");
            }
            const auto produced = output_buffer_.size() - stream_.avail_out;
            write_counted(output_, output_buffer_.data(), produced, output_bytes_);
        } while (status != MZ_STREAM_END);
        mz_deflateEnd(&stream_);
        stream_active_ = false;
        write_gzip_le32(output_, crc32_, output_bytes_);
        write_gzip_le32(output_, static_cast<std::uint32_t>(input_bytes_ & 0xFFFFFFFFULL), output_bytes_);
        output_.close();
        if (!output_) {
            throw ArchiveError("failed to finalize Gzip stream");
        }
        closed_ = true;
    }

    // Purpose: Report uncompressed byte count accepted by the compressor.
    // Inputs: None.
    // Outputs: Returns the uncompressed byte count.
    [[nodiscard]] std::uint64_t input_bytes() const {
        return input_bytes_;
    }

    // Purpose: Report compressed byte count written to disk.
    // Inputs: None.
    // Outputs: Returns bytes written, including header and trailer.
    [[nodiscard]] std::uint64_t output_bytes() const {
        return output_bytes_;
    }

  protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) {
            return traits_type::not_eof(ch);
        }
        const auto byte = static_cast<unsigned char>(traits_type::to_char_type(ch));
        compress_bytes(&byte, 1U);
        return ch;
    }

    std::streamsize xsputn(const char* data, std::streamsize count) override {
        if (count <= 0) {
            return 0;
        }
        compress_bytes(reinterpret_cast<const unsigned char*>(data), static_cast<std::size_t>(count));
        return count;
    }

    // Purpose: Publish already encoded bytes to the file stream without ending the Gzip member.
    // Inputs: An active compressor and destination file.
    // Outputs: Flushes the sink or reports failure, including after close.
    int sync() override {
        if (closed_) {
            return -1;
        }
        output_.flush();
        return output_ ? 0 : -1;
    }

  private:
    // Purpose: Deflate borrowed caller bytes synchronously without an input staging copy.
    // Inputs: `data` remains readable until this call returns and `size` is its byte count.
    // Outputs: Writes compressed bytes and updates CRC/ISIZE; clears all borrowed pointers even on failure.
    void compress_bytes(const unsigned char* data, std::size_t size) {
        if (closed_) {
            throw ArchiveError("cannot write to a closed Gzip stream");
        }
        crc32_ = static_cast<std::uint32_t>(mz_crc32(crc32_, data, size));
        checked_add_stream_bytes(input_bytes_, size, "Gzip input");
        struct InputBorrow {
            mz_stream& stream;
            // Purpose: End the input borrow before caller storage can disappear.
            // Inputs: The still-live compressor stream.
            // Outputs: Clears the input pointer/count on normal return or exception unwinding.
            ~InputBorrow() {
                stream.next_in = nullptr;
                stream.avail_in = 0;
            }
        } input_borrow{stream_};
        std::size_t offset = 0;
        while (offset < size) {
            const auto chunk =
                std::min<std::size_t>({size - offset, kGzipStreamBufferBytes, static_cast<std::size_t>(UINT_MAX)});
            stream_.next_in = data + offset;
            stream_.avail_in = static_cast<unsigned int>(chunk);
            while (stream_.avail_in > 0U) {
                stream_.next_out = output_buffer_.data();
                stream_.avail_out = static_cast<unsigned int>(output_buffer_.size());
                const auto status = mz_deflate(&stream_, MZ_NO_FLUSH);
                if (status != MZ_OK) {
                    throw ArchiveError("Gzip compression failed");
                }
                const auto produced = output_buffer_.size() - stream_.avail_out;
                write_counted(output_, output_buffer_.data(), produced, output_bytes_);
            }
            offset += chunk;
        }
    }

    std::ofstream output_;
    mz_stream stream_{};
    bool stream_active_ = false;
    bool closed_ = false;
    std::array<unsigned char, kGzipStreamBufferBytes> output_buffer_{};
    std::uint32_t crc32_ = 0;
    std::uint64_t input_bytes_ = 0;
    std::uint64_t output_bytes_ = 0;
};

class GzipInputStream::Buffer final : public DecodedInputBuffer {
  public:
    Buffer(const std::filesystem::path& archive_path, ProgressCheckpoint checkpoint,
           std::optional<ArchiveInputRange> range)
        : input_(archive_path, "Gzip", std::move(checkpoint), range) {
        modification_seconds_ = GzipMemberHeader(input_).read();
        first_payload_offset_ = input_.position();
        if (mz_inflateInit2(&stream_, -MZ_DEFAULT_WINDOW_BITS) != MZ_OK) {
            throw ArchiveError("failed to initialize Gzip decompressor");
        }
        setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
             reinterpret_cast<char*>(output_buffer_.data()));
    }

    ~Buffer() override {
        mz_inflateEnd(&stream_);
    }

    // Discard any unread output but finish framing and validation for every member.
    void finish() {
        do {
            setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
                 reinterpret_cast<char*>(output_buffer_.data()));
            fill_output();
        } while (!finished_);
    }

    [[nodiscard]] std::uint64_t input_bytes() const {
        return input_.size();
    }

    [[nodiscard]] std::uint64_t compressed_payload_bytes() const {
        return input_.size() - kGzipTrailerBytes - first_payload_offset_;
    }

    [[nodiscard]] std::uint64_t compressed_payload_read_bytes() const {
        return std::min(input_.fetched() - first_payload_offset_, compressed_payload_bytes());
    }

    [[nodiscard]] std::uint64_t output_bytes() const {
        return output_bytes_;
    }

    // Purpose: Expose the selected timestamp once every member has passed its trailer checks.
    // Inputs: The current reader state.
    // Outputs: Returns the last nonzero time in seconds, or zero if unfinished or undated.
    [[nodiscard]] std::uint32_t modification_seconds() const {
        return finished_ ? modification_seconds_ : 0U;
    }

  protected:
    int_type underflow() override {
        if (gptr() < egptr()) {
            return traits_type::to_int_type(*gptr());
        }
        setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
             reinterpret_cast<char*>(output_buffer_.data()));
        fill_output();
        if (gptr() < egptr()) {
            return traits_type::to_int_type(*gptr());
        }
        return traits_type::eof();
    }

  private:
    // Purpose: Fill the get area with newly decompressed bytes or finish validation.
    // Inputs: None.
    // Outputs: Updates `setg` when bytes are produced; throws on malformed Gzip payloads.
    void fill_output() {
        if (failure_) {
            std::rethrow_exception(failure_);
        }
        try {
            decode_output();
        } catch (...) {
            failure_ = std::current_exception();
            setg(nullptr, nullptr, nullptr);
            throw;
        }
    }

    // Publish the current decoded window before advancing past its member. A
    // later read or finish must validate that member's trailer before emitting
    // any bytes from the next member.
    void decode_output() {
        while (!finished_) {
            if (member_ended_) {
                finish_member();
                continue;
            }

            const auto compressed = input_.available();
            stream_.next_in = compressed.data();
            stream_.avail_in = static_cast<unsigned int>(compressed.size());
            stream_.next_out = output_buffer_.data();
            stream_.avail_out = static_cast<unsigned int>(output_buffer_.size());
            const auto status = mz_inflate(&stream_, MZ_NO_FLUSH);
            const auto consumed = compressed.size() - stream_.avail_in;
            input_.advance(consumed);
            stream_.next_in = nullptr;
            stream_.avail_in = 0;
            if (status == MZ_BUF_ERROR && compressed.empty()) {
                throw ArchiveError("Gzip compressed payload ended before the deflate stream completed");
            }
            if (status != MZ_OK && status != MZ_STREAM_END) {
                throw ArchiveError("Gzip decompression failed");
            }
            member_ended_ = status == MZ_STREAM_END;
            const auto produced = output_buffer_.size() - stream_.avail_out;
            if (produced > 0U) {
                crc32_ = static_cast<std::uint32_t>(mz_crc32(crc32_, output_buffer_.data(), produced));
                output_bytes_ = checked_add_extracted_output_bytes(output_bytes_, produced, "Gzip output");
                setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
                     reinterpret_cast<char*>(output_buffer_.data() + produced));
                return;
            }
            if (!member_ended_ && consumed == 0U) {
                throw ArchiveError("Gzip decompressor made no progress");
            }
        }
    }

    // Miniz leaves unread trailer bytes in the input window at raw Deflate
    // completion. Only a valid trailer may precede EOF or another header.
    void finish_member() {
        std::array<unsigned char, kGzipTrailerBytes> trailer{};
        input_.read(trailer, "truncated Gzip member trailer");
        if (crc32_ != read_gzip_le32(trailer.data())) {
            throw ArchiveError("Gzip CRC32 verification failed");
        }
        const auto member_size = static_cast<std::uint32_t>(output_bytes_ - member_start_output_);
        if (member_size != read_gzip_le32(trailer.data() + 4U)) {
            throw ArchiveError("Gzip uncompressed-size verification failed");
        }
        if (input_.remaining() == 0U) {
            mz_inflateEnd(&stream_);
            finished_ = true;
            return;
        }
        if (const auto seconds = GzipMemberHeader(input_).read(); seconds != 0U) {
            modification_seconds_ = seconds;
        }
        if (mz_inflateReset(&stream_) != MZ_OK) {
            throw ArchiveError("failed to reset Gzip decompressor");
        }
        member_start_output_ = output_bytes_;
        crc32_ = MZ_CRC32_INIT;
        member_ended_ = false;
    }

    PinnedArchiveInputWindow<> input_;
    std::exception_ptr failure_;
    std::uint64_t first_payload_offset_ = 0;
    std::uint64_t member_start_output_ = 0;
    std::uint32_t modification_seconds_ = 0;
    mz_stream stream_{};
    bool member_ended_ = false;
    bool finished_ = false;
    std::array<unsigned char, kGzipStreamBufferBytes> output_buffer_{};
    std::uint32_t crc32_ = MZ_CRC32_INIT;
    std::uint64_t output_bytes_ = 0;
};

// Purpose: Construct an output stream that writes a complete Gzip member.
// Inputs: `output_path` is the target file and `compression_level` is the miniz 1-9 setting.
// Outputs: Rejects invalid effort before opening the destination; otherwise installs an owned buffer or throws.
GzipOutputStream::GzipOutputStream(const std::filesystem::path& output_path, int compression_level)
    : GzipOutputStream(output_path, compression_level, 0U) {}

GzipOutputStream::GzipOutputStream(const std::filesystem::path& output_path, int compression_level,
                                   std::uint32_t modification_seconds)
    : std::ostream(nullptr) {
    (void)gzip_compression_level(compression_level);
    buffer_ = std::make_unique<Buffer>(output_path, compression_level, modification_seconds);
    rdbuf(buffer_.get());
}

GzipOutputStream::~GzipOutputStream() {
    try {
        close();
    } catch (...) {
    }
}

// Purpose: Finalize the Gzip output stream and close its file.
// Inputs: None; callers must not mutate the stream concurrently.
// Outputs: Completes framing or throws on failure; repeated successful close calls are harmless.
void GzipOutputStream::close() {
    buffer_->close();
}

// Purpose: Read the Gzip encoder's accepted input byte count.
// Inputs: None; callers must not mutate the stream concurrently.
// Outputs: Returns cumulative uncompressed bytes without advancing the encoder.
std::uint64_t GzipOutputStream::input_bytes() const {
    return buffer_->input_bytes();
}

// Purpose: Read the Gzip encoder's written file byte count.
// Inputs: None; callers must not mutate the stream concurrently.
// Outputs: Returns cumulative compressed bytes including framing, without advancing the encoder.
std::uint64_t GzipOutputStream::output_bytes() const {
    return buffer_->output_bytes();
}

GzipInputStream::GzipInputStream(const std::filesystem::path& archive_path, ProgressCheckpoint checkpoint,
                                 std::optional<ArchiveInputRange> range)
    : std::istream(nullptr), buffer_(std::make_unique<Buffer>(archive_path, std::move(checkpoint), range)) {
    rdbuf(buffer_.get());
    exceptions(std::ios::badbit);
}

GzipInputStream::~GzipInputStream() = default;

void GzipInputStream::finish() {
    buffer_->finish();
    clear();
}

// Consume only a successfully written decoder-owned window; framing and get-area
// lifetime remain governed by the existing input buffer.
std::size_t GzipInputStream::transfer_to(std::ostream& output, std::size_t maximum_bytes) {
    return buffer_->transfer_to(output, maximum_bytes);
}

std::uint64_t GzipInputStream::input_bytes() const {
    return buffer_->input_bytes();
}

// Purpose: Read the Gzip decoder's produced output byte count.
// Inputs: None; callers must not mutate the stream concurrently.
// Outputs: Returns cumulative decoded bytes, not a checksum or validation guarantee.
std::uint64_t GzipInputStream::output_bytes() const {
    return buffer_->output_bytes();
}

std::uint32_t GzipInputStream::modification_seconds() const {
    return buffer_->modification_seconds();
}

std::uint64_t GzipInputStream::compressed_payload_bytes() const {
    return buffer_->compressed_payload_bytes();
}

std::uint64_t GzipInputStream::compressed_payload_read_bytes() const {
    return buffer_->compressed_payload_read_bytes();
}

}  // namespace flitzzip

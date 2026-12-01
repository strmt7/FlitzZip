#include "xz/xz_stream.hpp"
#include "core/decoded_input_buffer.hpp"
#include "core/pinned_archive_input.hpp"

#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <mutex>
#include <streambuf>
#include <string>
#include <utility>

extern "C" {
#include "xz.h"
}

namespace flitzzip {
namespace {

constexpr std::size_t kXzStreamBufferBytes = 64U * 1024U;
constexpr std::uint32_t kXzMaxDictionaryBytes = 64U * 1024U * 1024U;

// Purpose: Initialize XZ Embedded checksum tables once per process.
// Inputs: None.
// Outputs: Prepares CRC32 and CRC64 lookup tables for subsequent decoders.
void initialize_xz_tables() {
    static std::once_flag once;
    std::call_once(once, [] {
        xz_crc32_init();
        xz_crc64_init();
    });
}

// Purpose: Convert an XZ Embedded status code into an actionable diagnostic suffix.
// Inputs: `status` is a return code from `xz_dec_catrun`.
// Outputs: Returns a stable string for exception messages.
const char* xz_status_name(enum xz_ret status) {
    switch (status) {
    case XZ_OK:
        return "ok";
    case XZ_STREAM_END:
        return "stream end";
    case XZ_UNSUPPORTED_CHECK:
        return "unsupported check";
    case XZ_MEM_ERROR:
        return "memory allocation failed";
    case XZ_MEMLIMIT_ERROR:
        return "dictionary exceeds FlitzZip limit";
    case XZ_FORMAT_ERROR:
        return "not an XZ stream";
    case XZ_OPTIONS_ERROR:
        return "unsupported XZ options";
    case XZ_DATA_ERROR:
        return "corrupt data";
    case XZ_BUF_ERROR:
        return "truncated or stalled stream";
    }
    return "unknown status";
}

}  // namespace

class XzInputStream::Buffer final : public DecodedInputBuffer {
  public:
    Buffer(const std::filesystem::path& archive_path, ProgressCheckpoint checkpoint,
           std::optional<ArchiveInputRange> range)
        : input_(archive_path, "XZ", std::move(checkpoint), range) {
        initialize_xz_tables();
        decoder_ = xz_dec_init(XZ_DYNALLOC, kXzMaxDictionaryBytes);
        if (decoder_ == nullptr) {
            throw ArchiveError("failed to initialize XZ decoder");
        }
        setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
             reinterpret_cast<char*>(output_buffer_.data()));
    }

    ~Buffer() override {
        if (decoder_ != nullptr) {
            xz_dec_end(decoder_);
            decoder_ = nullptr;
        }
    }

    // Purpose: Drain all remaining uncompressed bytes and force XZ stream validation.
    // Inputs: None.
    // Outputs: Throws when the XZ stream is incomplete, corrupt, or exceeds limits.
    void finish() {
        do {
            setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
                 reinterpret_cast<char*>(output_buffer_.data()));
            fill_output();
        } while (!finished_);
    }

    // Purpose: Report compressed source byte size.
    // Inputs: None.
    // Outputs: Returns the `.xz` file byte size.
    [[nodiscard]] std::uint64_t input_bytes() const {
        return input_.size();
    }

    // Purpose: Report uncompressed byte count emitted by the decoder.
    // Inputs: None.
    // Outputs: Returns the uncompressed byte count produced so far.
    [[nodiscard]] std::uint64_t output_bytes() const {
        return output_bytes_;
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
    // Outputs: Updates `setg` when bytes are produced; throws on malformed XZ payloads.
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

    // Purpose: Advance the XZ decoder only while no previous error has occurred.
    // Inputs: Buffered untrusted compressed bytes; called exclusively by fill_output.
    // Outputs: Exposes validated output or throws; the caller permanently records every failure.
    void decode_output() {
        while (!finished_) {
            const auto bytes = input_.available();
            xz_buf buffer{.in = bytes.data(),
                          .in_pos = 0,
                          .in_size = bytes.size(),
                          .out = output_buffer_.data(),
                          .out_pos = 0,
                          .out_size = output_buffer_.size()};
            const auto status = xz_dec_catrun(decoder_, &buffer, bytes.empty() ? 1 : 0);
            input_.advance(buffer.in_pos);
            if (status != XZ_OK && status != XZ_STREAM_END) {
                throw ArchiveError(std::string("XZ decompression failed: ") + xz_status_name(status));
            }
            finished_ = status == XZ_STREAM_END;
            if (buffer.out_pos > 0U) {
                output_bytes_ = checked_add_extracted_output_bytes(output_bytes_, buffer.out_pos, "XZ output");
                setg(reinterpret_cast<char*>(output_buffer_.data()), reinterpret_cast<char*>(output_buffer_.data()),
                     reinterpret_cast<char*>(output_buffer_.data() + buffer.out_pos));
                return;
            }
            if (!finished_ && bytes.empty()) {
                throw ArchiveError("XZ stream ended before decoder completion");
            }
        }
    }

    PinnedArchiveInputWindow<kXzStreamBufferBytes> input_;
    std::exception_ptr failure_;
    std::uint64_t output_bytes_ = 0;
    struct xz_dec* decoder_ = nullptr;
    bool finished_ = false;
    std::array<std::uint8_t, kXzStreamBufferBytes> output_buffer_{};
};

XzInputStream::XzInputStream(const std::filesystem::path& archive_path, ProgressCheckpoint checkpoint,
                             std::optional<ArchiveInputRange> range)
    : std::istream(nullptr), buffer_(std::make_unique<Buffer>(archive_path, std::move(checkpoint), range)) {
    rdbuf(buffer_.get());
    exceptions(std::ios::badbit);
}

XzInputStream::~XzInputStream() = default;

void XzInputStream::finish() {
    buffer_->finish();
}

// Consume only a successfully written decoder-owned window; framing and get-area
// lifetime remain governed by the existing input buffer.
std::size_t XzInputStream::transfer_to(std::ostream& output, std::size_t maximum_bytes) {
    return buffer_->transfer_to(output, maximum_bytes);
}

std::uint64_t XzInputStream::input_bytes() const {
    return buffer_->input_bytes();
}

// Purpose: Read the Xz decoder's produced output byte count.
// Inputs: None; callers must not mutate the stream concurrently.
// Outputs: Returns cumulative decoded bytes, not a checksum or validation guarantee.
std::uint64_t XzInputStream::output_bytes() const {
    return buffer_->output_bytes();
}

}  // namespace flitzzip

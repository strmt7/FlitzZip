#include "lzma/lzma_adapter.hpp"
#include "lzma/bounded_sdk_allocator.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/stream_archive_path.hpp"
#include "core/pinned_archive_input.hpp"
#include "core/path_text.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string>

extern "C" {
#include "7zTypes.h"
#include "LzmaDec.h"
}

namespace flitzzip {
namespace {

constexpr std::size_t kLzmaHeaderBytes = LZMA_PROPS_SIZE + 8U;
constexpr std::size_t kLzmaOutputBufferBytes = 64U * 1024U;
constexpr std::uint64_t kUnknownLzmaUncompressedSize = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t kMaxLzmaDictionaryBytes = 512ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kMaxLzmaDecoderAllocationBytes = kMaxLzmaDictionaryBytes + 16ULL * 1024ULL * 1024ULL;

struct LzmaAloneHeader {
    std::array<Byte, LZMA_PROPS_SIZE> properties{};
    std::uint64_t declared_size = kUnknownLzmaUncompressedSize;
};

// Purpose: Add byte counts while detecting telemetry and policy overflow.
// Inputs: `total` is mutated by adding `bytes`; `context` identifies the counter for diagnostics.
// Outputs: Updates `total`, or throws before unsigned wraparound/resource exhaustion.
void checked_add_lzma_output_bytes(std::uint64_t& total, std::uint64_t bytes) {
    if (bytes > std::numeric_limits<std::uint64_t>::max() - total) {
        throw ArchiveError("LZMA output byte count overflows");
    }
    total += bytes;
    if (total > kMaxPipelineMemoryBytes) {
        throw ArchiveError("LZMA decoded output exceeds FlitzZip resource limit");
    }
}

// Purpose: Convert an LZMA SDK result code to a stable FlitzZip diagnostic.
// Inputs: `result` is returned by the LZMA SDK C API.
// Outputs: Returns human-readable text without throwing.
std::string lzma_result_message(SRes result) {
    switch (result) {
    case SZ_OK:
        return "LZMA operation completed";
    case SZ_ERROR_DATA:
        return "LZMA stream data is malformed";
    case SZ_ERROR_MEM:
        return "LZMA decoder exceeded memory limits";
    case SZ_ERROR_CRC:
        return "LZMA integrity check failed";
    case SZ_ERROR_UNSUPPORTED:
        return "LZMA stream uses unsupported properties";
    case SZ_ERROR_PARAM:
        return "LZMA decoder received invalid parameters";
    case SZ_ERROR_INPUT_EOF:
        return "LZMA stream is truncated";
    case SZ_ERROR_OUTPUT_EOF:
        return "LZMA decoder output ended unexpectedly";
    case SZ_ERROR_READ:
        return "LZMA archive read failed";
    case SZ_ERROR_WRITE:
        return "LZMA output write failed";
    case SZ_ERROR_PROGRESS:
        return "LZMA operation was cancelled";
    case SZ_ERROR_FAIL:
        return "LZMA decoder failed";
    case SZ_ERROR_THREAD:
        return "LZMA decoder thread failure";
    case SZ_ERROR_ARCHIVE:
        return "LZMA archive structure is malformed";
    case SZ_ERROR_NO_ARCHIVE:
        return "file is not an LZMA stream";
    default:
        return "LZMA decoder failed with SDK result " + std::to_string(result);
    }
}

// Purpose: Throw the FlitzZip error that corresponds to an SDK result.
// Inputs: `result` is the SDK status and `context` names the operation.
// Outputs: Throws `ArchiveError` unless `result` is `SZ_OK`.
void throw_on_lzma_error(SRes result, const char* context) {
    if (result != SZ_OK) {
        throw ArchiveError(std::string(context) + ": " + lzma_result_message(result));
    }
}

class ScopedLzmaDecoder {
  public:
    // Purpose: Allocate an LZMA decoder for one parsed LZMA-Alone header.
    // Inputs: `properties` are the five LZMA property bytes from the stream header.
    // Outputs: Owns initialized SDK decoder state or throws on unsupported properties/allocation limits.
    explicit ScopedLzmaDecoder(const std::array<Byte, LZMA_PROPS_SIZE>& properties) {
        LzmaDec_Construct(&decoder_);
        throw_on_lzma_error(LzmaDec_Allocate(&decoder_, properties.data(), LZMA_PROPS_SIZE, &allocator_),
                            "LZMA decoder allocation failed");
        allocated_ = true;
        LzmaDec_Init(&decoder_);
    }

    ScopedLzmaDecoder(const ScopedLzmaDecoder&) = delete;
    ScopedLzmaDecoder& operator=(const ScopedLzmaDecoder&) = delete;

    // Purpose: Release SDK decoder allocations.
    // Inputs: None.
    // Outputs: Frees the LZMA probability and dictionary buffers.
    ~ScopedLzmaDecoder() {
        if (allocated_) {
            LzmaDec_Free(&decoder_, &allocator_);
        }
    }

    // Purpose: Return the mutable SDK decoder state.
    // Inputs: None.
    // Outputs: Returns a reference for the SDK's buffered and dictionary decoders.
    CLzmaDec& get() {
        return decoder_;
    }

  private:
    BoundedSdkAllocator allocator_{kMaxLzmaDecoderAllocationBytes};
    CLzmaDec decoder_{};
    bool allocated_ = false;
};

// Purpose: Parse and validate the fixed LZMA-Alone stream header.
// Inputs: `input` is positioned at the start of the archive payload.
// Outputs: Returns admitted decoder properties and the declared uncompressed size.
LzmaAloneHeader read_lzma_alone_header(PinnedArchiveInputWindow<>& input) {
    std::array<Byte, kLzmaHeaderBytes> header{};
    input.read(header, "LZMA stream is too small to contain a complete header");

    LzmaAloneHeader parsed;
    std::copy_n(header.begin(), LZMA_PROPS_SIZE, parsed.properties.begin());
    CLzmaProps properties{};
    throw_on_lzma_error(LzmaProps_Decode(&properties, parsed.properties.data(), LZMA_PROPS_SIZE),
                        "LZMA properties are invalid");
    if (properties.dicSize > kMaxLzmaDictionaryBytes) {
        throw ArchiveError("LZMA dictionary exceeds FlitzZip resource limit");
    }

    std::uint64_t declared = 0;
    for (std::size_t i = 0; i < 8U; ++i) {
        declared |= static_cast<std::uint64_t>(header[LZMA_PROPS_SIZE + i]) << (8U * i);
    }
    parsed.declared_size = declared;
    if (declared != kUnknownLzmaUncompressedSize && declared > kMaxPipelineMemoryBytes) {
        throw ArchiveError("LZMA declared output size exceeds FlitzZip resource limit");
    }
    return parsed;
}

// Count one window in the SDK's circular dictionary. Match DecodeToBuf's refill and finish boundaries
// without copying the bytes into an output buffer that verification would discard.
SRes count_lzma_window(CLzmaDec& decoder, std::span<const Byte> input, SizeT& consumed, SizeT& produced,
                       ELzmaFinishMode finish, ELzmaStatus& status) {
    const auto capacity = produced;
    consumed = produced = 0;
    do {
        if (decoder.dicPos == decoder.dicBufSize) {
            decoder.dicPos = 0;
        }
        const auto start = decoder.dicPos;
        const auto room = std::min(capacity - produced, decoder.dicBufSize - start);
        const auto mode = room == capacity - produced ? finish : LZMA_FINISH_ANY;
        SizeT used = input.size() - consumed;
        const auto result = LzmaDec_DecodeToDic(&decoder, start + room, input.data() + consumed, &used, mode, &status);
        consumed += used;
        const auto decoded = decoder.dicPos - start;
        produced += decoded;
        if (result != SZ_OK || decoded == 0U) {
            return result;
        }
    } while (produced < capacity);
    return SZ_OK;
}

// Decode one payload in bounded windows. An empty output span selects count-only verification. Extraction supplies
// its normal write buffer. A known size admits either SDK ending, while an unknown size requires an end marker.
template <class Consumer>
std::uint64_t decode_lzma_stream(PinnedArchiveInputWindow<>& input, const LzmaAloneHeader& header,
                                 std::span<Byte> output, const ProgressCheckpoint& checkpoint, Consumer consume) {
    ScopedLzmaDecoder decoder(header.properties);
    const std::uint64_t window_size = output.empty() ? kLzmaOutputBufferBytes : output.size();
    const bool size_known = header.declared_size != kUnknownLzmaUncompressedSize;
    std::uint64_t output_size = 0;
    for (;;) {
        invoke_archive_checkpoint(checkpoint);
        const auto available = input.available();
        const auto remaining = size_known ? header.declared_size - output_size : window_size;
        SizeT produced = static_cast<SizeT>(std::min(window_size, remaining));
        SizeT consumed = available.size();
        ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
        const auto finish = size_known && remaining <= window_size ? LZMA_FINISH_END : LZMA_FINISH_ANY;
        const auto result = output.empty()
                                ? count_lzma_window(decoder.get(), available, consumed, produced, finish, status)
                                : LzmaDec_DecodeToBuf(&decoder.get(), output.data(), &produced, available.data(),
                                                      &consumed, finish, &status);
        throw_on_lzma_error(result, "LZMA decode failed");
        input.advance(consumed);
        if (produced > 0U) {
            checked_add_lzma_output_bytes(output_size, produced);
            consume(produced);
        }

        const bool ended_without_marker =
            size_known && output_size == header.declared_size && status == LZMA_STATUS_MAYBE_FINISHED_WITHOUT_MARK;
        if (status == LZMA_STATUS_FINISHED_WITH_MARK || ended_without_marker) {
            if (size_known && output_size != header.declared_size) {
                throw ArchiveError("LZMA end marker appeared before declared output size");
            }
            if (input.remaining() != 0U) {
                throw ArchiveError("LZMA stream contains trailing data after decoder completion");
            }
            return output_size;
        }
        if (produced == 0U && consumed == 0U) {
            throw ArchiveError(input.remaining() == 0U ? "LZMA stream ended before decoder completion"
                                                       : "LZMA decoder made no forward progress");
        }
    }
}

// Close the decoded file before its caller publishes the validated result.
std::uint64_t decode_lzma_to_file(PinnedArchiveInputWindow<>& input, const LzmaAloneHeader& header,
                                  const std::filesystem::path& temporary_file, const std::filesystem::path& target,
                                  const ProgressCheckpoint& checkpoint) {
    std::ofstream output(temporary_file, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create LZMA extraction target: " + path_diagnostic_utf8(target));
    }
    std::array<Byte, kLzmaOutputBufferBytes> buffer{};
    const auto size = decode_lzma_stream(input, header, buffer, checkpoint, [&](SizeT bytes) {
        output.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(bytes));
        if (!output) {
            throw ArchiveError("failed to write LZMA extraction target: " + path_diagnostic_utf8(target));
        }
    });
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize LZMA extraction target: " + path_diagnostic_utf8(target));
    }
    return size;
}

}  // namespace

OperationStats verify_lzma_file(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    PinnedArchiveInputWindow<> input(archive_path, "LZMA", {});
    const auto header = read_lzma_alone_header(input);
    ProgressState progress;
    progress.start(OperationKind::Verify,
                   header.declared_size == kUnknownLzmaUncompressedSize ? 0U : header.declared_size, 1U);
    if (progress_callback) {
        progress.set_current(path_diagnostic_utf8(archive_path.filename()));
    }
    const auto checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    const auto output_size =
        decode_lzma_stream(input, header, {}, checkpoint, [&](SizeT bytes) { progress.add_bytes(bytes); });
    publish_archive_verification_complete(progress_callback, output_size, 1U);
    OperationStats stats;
    stats.input_bytes = input.size();
    stats.output_bytes = output_size;
    stats.entries = 1U;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

// Purpose: Extract one legacy LZMA-Alone stream into a single verified output file.
// Inputs: `archive_path` is pinned as immutable before reading; `destination` is the extraction root, `overwrite`
// controls existing targets, and `progress_callback` receives progress snapshots. Outputs: Returns extraction
// telemetry; throws on malformed streams, unsafe output names, refused overwrite, resource limits, or publish failures.
OperationStats extract_lzma_file(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                                 bool overwrite, const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    PinnedArchiveInputWindow<> input(archive_path, "LZMA", {});
    const auto archive_size = input.size();
    const auto header = read_lzma_alone_header(input);
    const auto entry_name = single_stream_entry_name(archive_path, {{".lzma", ""}});

    validate_single_stream_materialization_name(entry_name);
    create_verified_directories(destination);
    const auto target = safe_join_archive_path(destination, entry_name, ArchivePathEncoding::Utf8);
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing LZMA extraction target: " + path_diagnostic_utf8(target));
    }

    ProgressState progress;
    progress.start(OperationKind::Extract, archive_size, 1);
    progress.set_current(entry_name);
    publish_progress(progress, progress_callback);

    FilePublishTransaction publication(target);
    const auto checkpoint = make_archive_progress_checkpoint(progress, progress_callback);
    const auto output_size = decode_lzma_to_file(input, header, publication.staging_path(), target, checkpoint);
    progress.add_bytes(archive_size);
    publish_progress(progress, progress_callback);
    publication.commit(overwrite);
    progress.finish_entry();
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = archive_size;
    stats.output_bytes = output_size;
    stats.entries = 1;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip

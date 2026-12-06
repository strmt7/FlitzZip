#include "zstd/zstd_prefix_codec.hpp"

#include "core/result.hpp"
#include "zstd/zstd_runtime.hpp"

#include <string>

namespace flitzzip {
namespace {

constexpr int kPrefixWindowLog = 23;

// Purpose: Admit bounded original/frame output extents before allocating codec buffers.
// Inputs: Source/decoded extent and optional borrowed prefix extent. Outputs: Returns normally for admitted sizes.
void admit_prefix_extents(std::size_t bytes, std::size_t prefix_bytes) {
    if (bytes == 0U || bytes > kMaxZstdPrefixBytes || prefix_bytes > kMaxZstdPrefixBytes) {
        throw ArchiveError("native prefix codec extent is outside its limits");
    }
}

// Purpose: Admit the pinned positive Zstd effort range.
// Inputs: Runtime compression level. Outputs: Returns normally for levels 1–22.
void admit_prefix_level(int level) {
    if (level < 1 || level > 22) {
        throw ArchiveError("native prefix codec effort is outside its limits");
    }
}

// Purpose: Translate a pinned runtime status into an archive operation diagnostic.
// Inputs: Runtime status and operation label. Outputs: Returns normally or throws with the actual error name.
void check_prefix_status(std::size_t status, const char* operation) {
    const auto& runtime = zstd_runtime();
    if (runtime.is_error(status)) {
        throw ArchiveError(std::string(operation) + ": " + runtime.error_name(status));
    }
}

// Purpose: Configure one exclusive encoder without inheriting a dictionary or internal worker pool.
// Inputs: Live encoder context and admitted effort. Outputs: Fixed window, size and checksum configuration.
void configure_prefix_encoder(ZstdCompressionContext* context, int level) {
    const auto& runtime = zstd_runtime();
    check_prefix_status(runtime.set_compression_parameter(context, kZstdCompressionLevelParameter, level),
                        "native prefix effort failed");
    check_prefix_status(
        runtime.set_compression_parameter(context, kZstdCompressionWindowLogParameter, kPrefixWindowLog),
        "native prefix window failed");
    check_prefix_status(runtime.set_compression_parameter(context, kZstdContentSizeParameter, 1),
                        "native prefix content size failed");
    check_prefix_status(runtime.set_compression_parameter(context, kZstdContentChecksumParameter, 1),
                        "native prefix checksum failed");
    check_prefix_status(runtime.set_compression_parameter(context, kZstdCompressionWorkersParameter, 0),
                        "native prefix worker policy failed");
}

}  // namespace

std::uint64_t native_prefix_encode_workspace(int level, std::size_t maximum_source_bytes) {
    admit_prefix_level(level);
    admit_prefix_extents(maximum_source_bytes, 0U);
    const auto& runtime = zstd_runtime();
    // A short target may still reference an earlier full-size original.
    const auto context = runtime.estimate_bounded_block_workspace_bytes(level, kMaxZstdPrefixBytes);
    check_prefix_status(context, "native prefix encoder workspace estimate failed");
    const auto bound = runtime.block_compress_bound(maximum_source_bytes);
    check_prefix_status(bound, "native prefix output bound failed");
    // Charge the full prefix window as additional context allowance for the explicit window configuration.
    return static_cast<std::uint64_t>(context) + bound + kMaxZstdPrefixBytes;
}

std::uint64_t native_prefix_decode_workspace(std::size_t maximum_decoded_bytes) {
    admit_prefix_extents(maximum_decoded_bytes, 0U);
    const auto context = zstd_runtime().estimate_one_shot_decode_workspace_bytes();
    check_prefix_status(context, "native prefix decoder workspace estimate failed");
    return static_cast<std::uint64_t>(context) + maximum_decoded_bytes;
}

NativePrefixEncoder::NativePrefixEncoder(int level) {
    admit_prefix_level(level);
    const auto& runtime = zstd_runtime();
    context_ = runtime.create_compression_context();
    if (!context_) {
        throw ArchiveError("native prefix encoder allocation failed");
    }
    try {
        configure_prefix_encoder(context_, level);
    } catch (...) {
        runtime.free_compression_context(context_);
        context_ = nullptr;
        throw;
    }
}

NativePrefixEncoder::~NativePrefixEncoder() {
    if (context_) {
        zstd_runtime().free_compression_context(context_);
    }
}

std::vector<std::byte> NativePrefixEncoder::encode(std::span<const std::byte> source,
                                                   std::span<const std::byte> prefix) {
    admit_prefix_extents(source.size(), prefix.size());
    const auto& runtime = zstd_runtime();
    const auto capacity = runtime.block_compress_bound(source.size());
    check_prefix_status(capacity, "native prefix frame bound failed");
    std::vector<std::byte> frame(capacity);
    check_prefix_status(
        runtime.reference_compression_prefix(context_, prefix.empty() ? nullptr : prefix.data(), prefix.size()),
        "native prefix reference failed");
    const auto stored =
        runtime.compress_configured_block(context_, frame.data(), frame.size(), source.data(), source.size());
    check_prefix_status(stored, "native prefix encode failed");
    frame.resize(stored);
    return frame;
}

NativePrefixDecoder::NativePrefixDecoder() {
    const auto& runtime = zstd_runtime();
    context_ = runtime.create_decompression_stream();
    if (!context_) {
        throw ArchiveError("native prefix decoder allocation failed");
    }
    try {
        check_prefix_status(runtime.set_decompression_parameter(context_, kZstdWindowLogMaxParameter, kPrefixWindowLog),
                            "native prefix decoder window failed");
    } catch (...) {
        runtime.free_decompression_stream(context_);
        context_ = nullptr;
        throw;
    }
}

NativePrefixDecoder::~NativePrefixDecoder() {
    if (context_) {
        zstd_runtime().free_decompression_stream(context_);
    }
}

std::vector<std::byte> NativePrefixDecoder::decode(std::span<const std::byte> frame, std::size_t decoded_bytes,
                                                   std::span<const std::byte> prefix) {
    admit_prefix_extents(decoded_bytes, prefix.size());
    const auto& runtime = zstd_runtime();
    const auto bound = runtime.block_compress_bound(decoded_bytes);
    check_prefix_status(bound, "native prefix decoder frame bound failed");
    if (frame.empty() || frame.size() > bound) {
        throw ArchiveError("native prefix stored extent is outside its limits");
    }
    const auto first = runtime.first_frame_size(frame.data(), frame.size());
    check_prefix_status(first, "native prefix frame extent failed");
    if (first != frame.size() || runtime.frame_content_size(frame.data(), frame.size()) != decoded_bytes) {
        throw ArchiveError("native prefix frame extent differs");
    }
    std::vector<std::byte> output(decoded_bytes);
    check_prefix_status(
        runtime.reference_decompression_prefix(context_, prefix.empty() ? nullptr : prefix.data(), prefix.size()),
        "native prefix decoder reference failed");
    const auto restored =
        runtime.decompress_block_with_context(context_, output.data(), output.size(), frame.data(), frame.size());
    check_prefix_status(restored, "native prefix recovery failed");
    if (restored != output.size()) {
        throw ArchiveError("native prefix decoded extent differs");
    }
    return output;
}

}  // namespace flitzzip

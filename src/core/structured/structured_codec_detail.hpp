#pragma once

#include "numeric_transform.hpp"
#include "numeric_decimal.hpp"
#include "lag16.hpp"
#include "structured_codec.hpp"
#include "structured_record.hpp"
#include "zstd/zstd_runtime.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// Private implementation shared by the codec and its exact native contracts.
// Not the public research command or future native archive API.
namespace flitzzip::structured::structured_detail {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
inline constexpr std::size_t kRecordBytes = kResearchRecordHeaderBytes;
inline constexpr std::size_t kSampleBytes = 32U * 1024U;
inline constexpr std::uint8_t kDecimalRecordKind = 8U;
inline constexpr std::uint8_t kLiteralRecordKind = 9U;
inline constexpr std::uint8_t kPaletteRecordKind = 10U;
inline constexpr std::uint8_t kMarkerRecordKind = 11U;
inline constexpr std::array<std::uint8_t, 3> kWidths{2U, 4U, 8U};
inline constexpr std::array<NumericMode, 6> kModes{NumericMode::Shuffle,       NumericMode::DeltaShuffle,
                                                   NumericMode::XorShuffle,    NumericMode::BitPlane,
                                                   NumericMode::DeltaBitPlane, NumericMode::XorBitPlane};

struct ContextOwner {
    void operator()(ZstdCompressionContext* context) const noexcept {
        zstd_runtime().free_compression_context(context);
    }
};

struct DecoderOwner {
    void operator()(ZstdDecompressionStream* context) const noexcept {
        zstd_runtime().free_decompression_stream(context);
    }
};

// Own one pinned-runtime encoder, one decoder and bounded reusable scratch.
// Each trial starts an independent checksummed frame with the exact input
// length; only storage capacity survives across frames.
class CodecWorkspace {
  public:
    // Purpose: Own a decoder without allocating encoder or full transform scratch.
    // Inputs: Positive admitted maximum block extent.
    // Outputs: Exclusive decoder context; inverse scratch grows only as needed.
    explicit CodecWorkspace(std::size_t block_bytes)
        : decoder_(zstd_runtime().create_decompression_stream()), block_capacity_(block_bytes) {
        if (!decoder_) {
            throw std::runtime_error("numeric research decoder context allocation failed");
        }
    }

    // Purpose: Allocate the bounded encoder, transform and complete-frame trial storage.
    // Inputs: Admitted extent and pinned Zstandard effort.
    // Outputs: Exclusive encoder/decoder owner configured for checksummed independent frames.
    CodecWorkspace(std::size_t block_bytes, int level, const ProgressCheckpoint* checkpoint = nullptr)
        : CodecWorkspace(block_bytes) {
        level_ = level;
        checkpoint_ = checkpoint;
        context_.reset(zstd_runtime().create_compression_context());
        if (!context_) {
            throw std::runtime_error("numeric research encoder context allocation failed");
        }
        transformed_.resize(block_bytes);
        trial_.resize(frame_bound(block_bytes));
        check(zstd_runtime().set_compression_parameter(context_.get(), kZstdCompressionLevelParameter, level));
        check(zstd_runtime().set_compression_parameter(context_.get(), kZstdContentChecksumParameter, 1));
        check(zstd_runtime().set_compression_parameter(context_.get(), kZstdContentSizeParameter, 1));
    }

    // Purpose: Encode one exact independent frame and cooperate at bounded trial boundaries.
    // Inputs: Borrowed source and optional reversible transform; exclusive workspace.
    // Outputs: Borrowed complete checksummed frame until the next encode; callback exceptions propagate.
    View encode(View source, NumericTransform selected = {}) {
        checkpoint();
        const auto frame = encode_frame(source, selected);
        checkpoint();
        return frame;
    }

    // Purpose: Encode one complete checksummed channel-lag frame in the existing reusable scratch.
    // Inputs: Stable admitted source and selected lag. Outputs: Borrowed frame until the next encode.
    View encode_lag16(View source, std::uint8_t lag) {
        if (!context_ || source.size() > block_capacity_) {
            throw std::runtime_error("lag-16 encoder workspace differs");
        }
        checkpoint();
        auto transformed = std::span(transformed_).first(source.size());
        transform_lag16(source, transformed, lag);
        const auto frame = encode_frame(transformed, {});
        checkpoint();
        return frame;
    }

    // Purpose: Decode and invert one complete independent channel-lag frame.
    // Inputs: Borrowed checksummed frame, exact output and recorded lag. Outputs: Reconstructed source bytes.
    void decode_lag16(View frame, std::span<std::byte> output, std::uint8_t lag) {
        auto target = inverse_scratch(output.size());
        decode_frame(frame, target);
        transform_lag16(target, output, lag, true);
    }

    // Purpose: Cooperate between complete candidate operations without changing codec state.
    // Inputs: Optional borrowed synchronous observation/cancellation callback.
    // Outputs: Returns when admitted; propagates the caller's exception.
    void checkpoint() const {
        if (checkpoint_ && *checkpoint_) {
            (*checkpoint_)();
        }
    }

    // Purpose: Evaluate one stronger ordinary frame using the existing trial buffer.
    // Inputs: Borrowed source block and explicit Zstd level 19 or 22; this
    // workspace owns the encoder and retains its original structured effort.
    // Outputs: Borrowed frame until next encode; restores base effort on
    // success and records observed high-effort context bytes. Failure aborts
    // the research operation, as with other codec calls.
    View encode_high_ordinary(View source, int level) {
        if (!context_ || (level != 19 && level != 22)) {
            throw std::invalid_argument("maximum portfolio ordinary effort differs");
        }
        checkpoint();
        const auto& zstd = zstd_runtime();
        check(zstd.set_compression_parameter(context_.get(), kZstdCompressionLevelParameter, level));
        const auto frame = encode_frame(source, {});
        peak_high_workspace_ = std::max(peak_high_workspace_, zstd.compression_workspace_bytes(context_.get()));
        check(zstd.set_compression_parameter(context_.get(), kZstdCompressionLevelParameter, level_));
        // Observers run only with the base effort restored.
        checkpoint();
        return frame;
    }

    // Purpose: Restore one complete checksummed frame and invert its transform.
    // Inputs: Frame is borrowed from a research record; output is its exact
    // admitted decoded extent and selected identifies the recorded transform.
    // Outputs: Writes every restored byte or throws; no prior frame is needed.
    void decode(View frame, std::span<std::byte> output, NumericTransform selected) {
        auto target = selected.mode == NumericMode::Plain ? output : inverse_scratch(output.size());
        decode_frame(frame, target);
        if (selected.mode != NumericMode::Plain) {
            transform_numeric_bytes(target, output, selected, true);
        }
    }

    // Purpose: Restore the smaller bit-verified decimal intermediate and its original bytes.
    // Inputs: A just-created checksummed frame, original word width and exact output span.
    // Outputs: Independent source reconstruction; the intermediate must fit the bounded scratch.
    void decode_decimal(View frame, std::span<std::byte> output, std::uint8_t width) {
        const auto intermediate = zstd_runtime().frame_content_size(frame.data(), frame.size());
        if (intermediate == 0U || intermediate >= output.size() || intermediate > block_capacity_) {
            throw std::runtime_error("decimal research frame extent differs from its record");
        }
        auto target = inverse_scratch(static_cast<std::size_t>(intermediate));
        decode_frame(frame, target);
        decode_decimal_payload(target, width, output);
    }

    // Purpose: Report the largest retained or observed high encoder context.
    // Inputs: None. Outputs: Context bytes, excluding transform/trial buffers.
    [[nodiscard]] std::size_t workspace_bytes() const {
        return context_ ? std::max(peak_high_workspace_, zstd_runtime().compression_workspace_bytes(context_.get()))
                        : 0U;
    }

    // Purpose: Report retained transform and trial buffer capacity.
    // Inputs: None. Outputs: Bytes owned by those buffers only.
    [[nodiscard]] std::size_t scratch_bytes() const noexcept {
        return transformed_.capacity() + trial_.capacity();
    }

  private:
    // Purpose: Encode one complete configured frame without invoking observers mid-policy.
    // Inputs: Borrowed source, optional transform, and live exclusive codec.
    // Outputs: Borrowed frame until next encode; throws on upstream failure.
    View encode_frame(View source, NumericTransform selected) {
        if (!context_ || source.size() > block_capacity_) {
            throw std::runtime_error("numeric research encoder workspace differs");
        }
        auto input = source;
        if (selected.mode != NumericMode::Plain) {
            auto transformed = std::span(transformed_).first(source.size());
            transform_numeric_bytes(source, transformed, selected);
            input = transformed;
        }
        const auto& zstd = zstd_runtime();
        const auto written =
            zstd.compress_configured_block(context_.get(), trial_.data(), trial_.size(), input.data(), input.size());
        check(written);
        if (written == 0U || written > trial_.size()) {
            throw std::runtime_error("numeric research frame did not finish within its bound");
        }
        return View(trial_).first(written);
    }

    // Purpose: Return exact inverse scratch within the admitted extent.
    // Inputs: Required decoded intermediate bytes. Outputs: Exclusive borrowed scratch or throws.
    std::span<std::byte> inverse_scratch(std::size_t bytes) {
        if (bytes > block_capacity_) {
            throw std::runtime_error("numeric research inverse extent exceeds its workspace");
        }
        if (transformed_.size() < bytes) {
            // Exact replacement avoids geometric vector growth above the
            // admitted block capacity when a later inverse is larger.
            if (transformed_.capacity() < bytes) {
                Bytes resized(bytes);
                transformed_.swap(resized);
            } else {
                transformed_.resize(bytes);
            }
        }
        return std::span(transformed_).first(bytes);
    }

    // Purpose: Decode one complete independent Zstandard frame.
    // Inputs: Borrowed frame and exact exclusive output. Outputs: Writes every output byte or throws.
    void decode_frame(View frame, std::span<std::byte> output) {
        const auto& zstd = zstd_runtime();
        if (zstd.first_frame_size(frame.data(), frame.size()) != frame.size() ||
            zstd.frame_content_size(frame.data(), frame.size()) != output.size()) {
            throw std::runtime_error("numeric research frame extent differs from its record");
        }
        const auto written = zstd.decompress_block_with_context(decoder_.get(), output.data(), output.size(),
                                                                frame.data(), frame.size());
        check(written);
        if (written != output.size()) {
            throw std::runtime_error("numeric research decoded length mismatch");
        }
    }

    // Purpose: Convert a codec error status into the original runtime diagnostic.
    // Inputs: Pinned runtime return code. Outputs: Returns on success; throws on error.
    static void check(std::size_t status) {
        if (zstd_runtime().is_error(status)) {
            throw std::runtime_error(zstd_runtime().error_name(status));
        }
    }

    // Purpose: Query complete-frame capacity for an admitted source.
    // Inputs: Source extent. Outputs: Checked upstream compression bound.
    static std::size_t frame_bound(std::size_t source_size) {
        const auto bound = zstd_runtime().block_compress_bound(source_size);
        check(bound);
        return bound;
    }

    int level_ = 0;
    const ProgressCheckpoint* checkpoint_ = nullptr;
    std::size_t peak_high_workspace_ = 0U;
    std::unique_ptr<ZstdCompressionContext, ContextOwner> context_;
    std::unique_ptr<ZstdDecompressionStream, DecoderOwner> decoder_;
    Bytes transformed_;
    Bytes trial_;
    std::size_t block_capacity_;
};

// Purpose: Sample the beginning, middle and end without changing word alignment.
// Inputs: One nonempty bounded source block. Outputs: Up to three borrowed sample windows.
std::vector<View> sample_windows(View source);

// Share aligned windows and actual ordinary sample sizes between numeric and
// palette selectors. Reuse the already-compressed full block for short inputs.
class SampleTrials {
  public:
    // Purpose: Share immutable sample windows and the already measured full baseline.
    // Inputs: Source span and stored ordinary full-frame size. Outputs: Lazy sample owner.
    SampleTrials(View source, std::size_t full_baseline)
        : windows_(sample_windows(source)), full_baseline_(full_baseline) {}

    // Purpose: Borrow the selected aligned windows in their fixed order.
    // Inputs: None. Outputs: Live sample views borrowing the source.
    [[nodiscard]] std::span<const View> windows() const noexcept {
        return windows_;
    }

    // Purpose: Obtain ordinary compressed sample sizes, lazily and exactly once.
    // Inputs: Exclusive codec and actual frame-trial accounting.
    // Outputs: Borrowed cached stored sizes in window order; short complete
    // blocks reuse the existing ordinary full-record decision without a trial.
    std::span<const std::size_t> ordinary(CodecWorkspace& codec, Counters& counters) {
        if (!measured_) {
            if (windows_.size() == 1U) {
                ordinary_[0] = full_baseline_;
            } else {
                for (std::size_t i = 0; i < windows_.size(); ++i) {
                    ordinary_[i] = std::min(windows_[i].size(), codec.encode(windows_[i]).size());
                    ++counters.sample_frames;
                }
            }
            measured_ = true;
        }
        return std::span(ordinary_).first(windows_.size());
    }

  private:
    std::vector<View> windows_;
    std::size_t full_baseline_;
    std::array<std::size_t, 3> ordinary_{};
    bool measured_ = false;
};

// Purpose: Build a complete exact research record from an already selected body.
// Inputs: Original extent, stored body, subtype and width.
// Outputs: Owned serialized descriptor and body.
Bytes make_record_kind(std::size_t source_size, View payload, std::uint8_t kind, std::uint8_t width);

// Purpose: Build a raw or independent numeric frame record.
// Inputs: Original extent, selected body, reversible transform, and raw flag.
// Outputs: Owned FZC1 record with the existing subtype numbering.
Bytes make_record(std::size_t source_size, View payload, NumericTransform selected, bool raw);

// Purpose: Determine whether independently stronger ordinary candidates are admitted.
// Inputs: Explicit research policy, original ordinary payload size and selected record.
// Outputs: True when the high-effort portfolio must compare both high ordinary frames.
bool admit_high_ordinary(Policy policy, std::size_t baseline, View record);

// Purpose: Retain one exact record using the explicit candidate policy.
// Inputs: Nonempty borrowed source, exclusive codec workspace and completed trial counters.
// Outputs: Owned smallest admitted record, preserving the previous tie rules.
Bytes encode_record_impl(View source, Policy policy, CodecWorkspace& codec, Counters& counters);

// Purpose: Restore one complete exact serialized record without its originating encoder.
// Inputs: Borrowed record, exclusive output, and bounded codec workspace.
// Outputs: Exact restored bytes or a record/codec failure.
void restore_record_impl(View record, std::span<std::byte> output, CodecWorkspace& codec);

}  // namespace flitzzip::structured::structured_detail

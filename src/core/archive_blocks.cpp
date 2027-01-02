#include "core/archive_blocks.hpp"
#include "core/checksum.hpp"
#include "core/compound_block.hpp"
#include "core/byte_plane_block.hpp"
#include "core/dictionary_block.hpp"
#include "core/huffman_lookup.hpp"
#include "core/prefix_block.hpp"
#include "core/parallel_ranges.hpp"
#include "core/sparse_pattern_block.hpp"
#include "core/structured/structured_block.hpp"
#include "core/structured/structured_codec.hpp"
#include "core/structured/structured_memory.hpp"
#include "core/lzma2_block.hpp"
#include "core/ppmd_block.hpp"

#include "core/result.hpp"
#include "zstd/zstd_runtime.hpp"

#include "miniz.h"
#include "lz4.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace flitzzip {
namespace {

struct EncodedBlockWork {
    BlockDescriptor descriptor;
    std::vector<std::byte> payload;
};

// Purpose: Validate CPU archive codec options before block work begins.
// Inputs: `options` contains block size, worker count, and CPU codec effort.
// Outputs: Returns normally for bounded settings; throws `ArchiveError` otherwise.
void validate_encode_options(const ArchiveCodecOptions& options) {
    validate_codec_block_size(options.block_size);
    if (options.cpu_lzma2 && (!options.cpu_maximum || !options.cpu_structured)) {
        throw ArchiveError("native LZMA2 requires the complete CPU portfolio");
    }
    if (options.cpu_ppmd && !options.cpu_lzma2) {
        throw ArchiveError("native PPMd requires the complete CPU density portfolio");
    }
    if (options.cpu_structured && options.block_size > structured::kResearchMaxBlockBytes) {
        throw ArchiveError("structured CPU mode requires blocks at most 8192 KiB");
    }
    if (options.compression_level < kMinCompressionLevel || options.compression_level > kMaxCompressionLevel) {
        throw ArchiveError("codec compression level must be between 1 and 9");
    }
}

// Purpose: Validate CPU decode options before materialization begins.
// Inputs: `options` contains the caller-selected block size and worker count.
// Outputs: Returns normally for bounded settings; throws `ArchiveError` otherwise.
void validate_decode_options(const ArchiveCodecOptions& options) {
    validate_codec_block_size(options.block_size);
}

// Purpose: Detect whether a block is a repeated byte value.
// Inputs: `bytes` is the block to inspect and `value` receives the repeated byte when true.
// Outputs: Returns true for empty or uniform blocks; does not allocate.
bool block_is_fill(std::span<const std::byte> bytes, std::uint8_t& value) {
    if (bytes.empty()) {
        value = 0;
        return true;
    }
    value = static_cast<std::uint8_t>(bytes.front());
    return bytes.size() == 1U || std::memcmp(bytes.data(), bytes.data() + 1U, bytes.size() - 1U) == 0;
}

// Purpose: Recognize identical immutable blocks without relying on a hash or sampled equality.
// Inputs: Two nonempty bounded byte extents with unchanged lifetime; a second lookback may probe quarters.
// Outputs: True only after exact equality; bounded probes reject common near-duplicates early.
bool equal_cpu_block_bytes(std::span<const std::byte> left, std::span<const std::byte> right,
                           bool probe_quarters = false) {
    if (left.size() != right.size()) {
        return false;
    }
    constexpr std::size_t probe_bytes = 64U;
    const auto probe = std::min(left.size(), probe_bytes);
    if (std::memcmp(left.data(), right.data(), probe) != 0) {
        return false;
    }
    if (probe == left.size()) {
        return true;
    }
    const auto tail = left.size() - probe;
    if (std::memcmp(left.data() + tail, right.data() + tail, probe) != 0 ||
        std::memcmp(left.data() + tail / 2U, right.data() + tail / 2U, probe) != 0) {
        return false;
    }
    if (probe_quarters && (std::memcmp(left.data() + tail / 4U, right.data() + tail / 4U, probe) != 0 ||
                           std::memcmp(left.data() + tail - tail / 4U, right.data() + tail - tail / 4U, probe) != 0)) {
        return false;
    }
    return std::memcmp(left.data(), right.data(), left.size()) == 0;
}

// Purpose: Search a fixed two-result history within one CPU worker range.
// Inputs: Range beginning, current index, second-probe miss budget and exact-match predicate.
// Outputs: Most recent matching index or no result; never crosses a worker boundary.
// At most two failed second probes are allowed between confirmed exact reuses.
template <typename Matches>
std::optional<std::size_t> find_recent_cpu_block(std::size_t begin, std::size_t current, std::uint32_t& second_misses,
                                                 Matches matches) {
    if (current > begin && matches(current - 1U)) {
        second_misses = 0U;
        return current - 1U;
    }
    if (current - begin > 1U && second_misses < 2U) {
        if (matches(current - 2U)) {
            second_misses = 0U;
            return current - 2U;
        }
        ++second_misses;
    }
    return std::nullopt;
}

// Purpose: Bound the smallest possible complete frame of the ordinary CPU trial codec.
// Inputs: Validated, positive native block size.
// Outputs: Header-only lower bound for Deflate or single-frame Zstandard.
std::size_t minimum_cpu_trial_bytes(std::size_t size) {
    if (size < kMinArchiveBlockBytes) {
        return 8U;  // Six zlib framing bytes and at least two Deflate bytes.
    }
    // RFC 8878 limits decoded blocks to 128 KiB and requires a 3-byte
    // header per block plus at least 6 bytes of frame framing.
    constexpr std::size_t zstd_block_bytes = 128U * 1024U;
    return 6U + 3U * ((size + zstd_block_bytes - 1U) / zstd_block_bytes);
}

struct ShortPatternProbe {
    std::size_t period = 0U;
    bool exact = false;
};

// Purpose: Identify a short sampled motif and determine whether it covers the entire source.
// Inputs: One non-fill block and inclusive, proof-bounded period range.
// Outputs: Eligible sampled period (zero when absent) and exact-match status.
ShortPatternProbe probe_short_pattern(std::span<const std::byte> block, std::size_t minimum_period,
                                      std::size_t maximum_period) {
    const auto sample_size = std::min(block.size(), 2U * maximum_period);
    const auto max_period = std::min(maximum_period, block.size() / 2U);
    for (std::size_t period = minimum_period; period <= max_period; ++period) {
        if (block[period] != block.front() ||
            std::memcmp(block.data(), block.data() + period, sample_size - period) != 0) {
            continue;
        }
        if (sample_size == block.size()) {
            return {period, true};
        }
        // Reject common misleading prefixes at the middle and tail before
        // one full comparison. Never scan the entire block for another period.
        const auto matches_sample = [&](std::size_t offset) {
            return std::memcmp(block.data() + offset, block.data() + offset + period, sample_size - period) == 0;
        };
        const auto tail = block.size() - sample_size;
        if (!matches_sample(tail) || !matches_sample(tail / 2U)) {
            return {period, false};
        }
        return {period, std::memcmp(block.data(), block.data() + period, block.size() - period) == 0};
    }
    return {};
}

// Purpose: Serialize one little-endian field of a native sparse pattern payload.
// Inputs: Destination with room for four bytes and the field value.
// Outputs: Writes exactly four bytes at the supplied position.
void store_sparse_u32(std::span<std::byte> target, std::uint32_t value) {
    for (std::size_t i = 0U; i < sizeof(value); ++i) {
        target[i] = static_cast<std::byte>((value >> (i * 8U)) & 0xFFU);
    }
}

// Purpose: Form a sparse short motif only when it is provably smaller than any complete Zstandard frame.
// Inputs: Validated Zstandard-sized block and a sampled version-one pattern period matching its first motif.
// Outputs: Canonical existing sparse payload, or empty if exact patches exceed the strict size budget.
std::vector<std::byte> try_sparse_short_pattern(std::span<const std::byte> block, std::size_t period) {
    const auto limit = std::min(minimum_cpu_trial_bytes(block.size()), block.size()) - 1U;
    const auto header_bytes = kSparsePatternHeaderBytes + period;
    if (block.size() < kMinArchiveBlockBytes || limit < header_bytes + kSparsePatternPatchBytes) {
        return {};
    }
    std::vector<std::byte> payload;
    payload.reserve(limit);
    payload.resize(kSparsePatternHeaderBytes);
    store_sparse_u32(payload, static_cast<std::uint32_t>(period));
    payload.insert(payload.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(period));
    // A period-aligned stripe lets ordinary bulk equality handle long runs.
    // Only mismatching stripes need byte-by-byte patch discovery.
    std::array<std::byte, 4096U> expected{};
    const auto stripe_bytes = expected.size() - expected.size() % period;
    for (std::size_t i = 0U; i < stripe_bytes; ++i) {
        expected[i] = block[i % period];
    }
    std::uint32_t patches = 0U;
    for (std::size_t offset = 0U; offset < block.size(); offset += stripe_bytes) {
        const auto count = std::min(stripe_bytes, block.size() - offset);
        if (std::memcmp(block.data() + offset, expected.data(), count) == 0) {
            continue;
        }
        for (std::size_t i = 0U; i < count; ++i) {
            if (block[offset + i] == expected[i]) {
                continue;
            }
            if (limit - payload.size() < kSparsePatternPatchBytes) {
                return {};
            }
            const auto position = payload.size();
            payload.resize(position + kSparsePatternPatchBytes);
            store_sparse_u32(std::span(payload).subspan(position), static_cast<std::uint32_t>(offset + i));
            payload.back() = block[offset + i];
            ++patches;
        }
    }
    if (patches == 0U) {
        return {};
    }
    store_sparse_u32(std::span(payload).subspan(sizeof(std::uint32_t)), patches);
    return payload;
}

// Reset a worker-owned compressor to the same zlib policy used by mz_compress2.
// Input and output are nonempty, caller-bounded short-block spans.
// Return zero only when the bounded destination cannot hold the complete stream.
// Every unfinished call must consume input or produce output; invalid extents,
// codec failures and incomplete input at end-of-stream are terminal errors.
std::size_t run_deflate_trial(tdefl_compressor& compressor, std::span<const std::byte> input,
                              std::span<std::byte> output, int effort) {
    const auto flags =
        static_cast<int>(TDEFL_COMPUTE_ADLER32 |
                         tdefl_create_comp_flags_from_zip_params(effort, MZ_DEFAULT_WINDOW_BITS, MZ_DEFAULT_STRATEGY));
    if (tdefl_init(&compressor, nullptr, nullptr, flags) != TDEFL_STATUS_OKAY) {
        throw ArchiveError("Deflate native block initialization failed");
    }
    std::size_t consumed = 0U;
    std::size_t written = 0U;
    for (;;) {
        auto input_bytes = input.size() - consumed;
        auto output_bytes = output.size() - written;
        const auto status = tdefl_compress(&compressor, input.data() + consumed, &input_bytes, output.data() + written,
                                           &output_bytes, TDEFL_FINISH);
        if (input_bytes > input.size() - consumed || output_bytes > output.size() - written) {
            throw ArchiveError("Deflate native block returned invalid extents");
        }
        consumed += input_bytes;
        written += output_bytes;
        if (status == TDEFL_STATUS_DONE) {
            if (consumed != input.size() || written == 0U) {
                throw ArchiveError("Deflate native block finished with incomplete data");
            }
            return written;
        }
        if (status != TDEFL_STATUS_OKAY) {
            throw ArchiveError("Deflate native block compression failed");
        }
        if (written == output.size()) {
            return 0U;
        }
        if (input_bytes == 0U && output_bytes == 0U) {
            throw ArchiveError("Deflate native block compression made no progress");
        }
    }
}

// Purpose: Retain the smallest complete Deflate representation from a nested bounded effort search.
// Inputs: A non-fill short block, maximum effort 1-9, and exclusive worker-owned state/trial storage.
// Outputs: Returns bytes smaller than raw or empty; resets each trial and preserves earlier frames on ties.
std::vector<std::byte> try_deflate_block(std::span<const std::byte> block, int compression_level,
                                         std::unique_ptr<tdefl_compressor>& compressor, std::vector<std::byte>& trial) {
    // A zlib stream needs six framing bytes plus at least two bytes for its Deflate block.
    if (block.size() <= 8U) {
        return {};
    }
    if (!compressor) {
        // tdefl_init establishes every live codec field before use, as it does
        // for miniz's uninitialized malloc storage; avoid zeroing it twice.
        compressor = std::make_unique_for_overwrite<tdefl_compressor>();
    }
    trial.resize(block.size() - 1U);
    std::vector<std::byte> best;
    for (int effort = 1; effort <= compression_level; ++effort) {
        const auto written = run_deflate_trial(*compressor, block, trial, effort);
        if (written == 0U) {
            continue;
        }
        if (best.empty() || written < best.size()) {
            best.assign(trial.begin(), trial.begin() + static_cast<std::ptrdiff_t>(written));
        }
    }
    return best;
}

// Purpose: Retain the smallest complete Zstandard frame across all policies admitted by the requested effort.
// Inputs: A non-fill block, CPU policy (including optional maximum trials/checkpoint), exclusive context and scratch.
// Outputs: Returns the strict winner or empty and reports the actual requested base frame size, even when it loses.
std::vector<std::byte> try_zstd_block(std::span<const std::byte> block, const ArchiveCodecOptions& options,
                                      ZstdCompressionContext* context, std::vector<std::byte>& trial,
                                      std::size_t& base_frame_bytes) {
    const auto& zstd = zstd_runtime();
    const auto bound = zstd.block_compress_bound(block.size());
    if (zstd.is_error(bound) || bound < block.size() ||
        bound > kMaxArchiveBlockBytes + kMaxArchiveBlockBytes / 128U + 128U) {
        throw ArchiveError("Zstandard native block capacity is invalid");
    }
    trial.resize(bound);
    std::vector<std::byte> best;
    const auto consider = [&](int effort) {
        if ((options.cpu_maximum || options.cpu_structured) && options.encode_checkpoint &&
            *options.encode_checkpoint) {
            (*options.encode_checkpoint)();
        }
        const auto written =
            zstd.compress_block_with_context(context, trial.data(), trial.size(), block.data(), block.size(), effort);
        if (zstd.is_error(written)) {
            throw ArchiveError("Zstandard native block compression failed: " + zstd.error_name(written));
        }
        if (written > trial.size()) {
            throw ArchiveError("Zstandard native block encoded length is invalid");
        }
        if (written < block.size() && (best.empty() || written < best.size())) {
            best.assign(trial.begin(), trial.begin() + static_cast<std::ptrdiff_t>(written));
        }
        return written;
    };
    for (int effort = 1; effort <= options.compression_level; ++effort) {
        base_frame_bytes = consider(effort);
    }
    if (options.cpu_maximum) {
        consider(19);
        consider(22);
        if (options.encode_checkpoint && *options.encode_checkpoint) {
            (*options.encode_checkpoint)();
        }
    }
    return best;
}

struct ZstdEncodeContextDeleter {
    void operator()(ZstdCompressionContext* context) const noexcept {
        zstd_runtime().free_compression_context(context);
    }
};

// Exclusive synchronous workspace. Each codec resets its frame for every call;
// only allocation capacity survives across blocks. A range or batch owns it until
// all compression and copies finish, including exceptional cleanup.
struct CpuEncodeWorkspace {
    std::unique_ptr<ZstdCompressionContext, ZstdEncodeContextDeleter> context;
    std::unique_ptr<tdefl_compressor> deflate;
    std::vector<std::byte> trial;
    std::unique_ptr<structured::StructuredCodecWorkspace> structured_codec;
    std::size_t structured_capacity = 0;
};

// Purpose: Retain an independently selected, strictly smaller complete CPU payload.
// Inputs: Current native winner, selected method and optional owned candidate. Outputs: Updated winner or no change.
void retain_cpu_candidate(EncodedBlockWork& work, BlockKind kind, std::optional<std::vector<std::byte>> candidate) {
    if (candidate) {
        work.descriptor.kind = kind;
        work.descriptor.encoded_len = static_cast<std::uint32_t>(candidate->size());
        work.payload = std::move(*candidate);
    }
}

// Purpose: Admit the lag-16 complement only for ordinary or simple numeric incumbent families.
// Inputs: Completed native winner. Outputs: True without inspecting an unrelated codec body.
bool lag16_incumbent_eligible(const EncodedBlockWork& work) noexcept {
    if (work.descriptor.kind == BlockKind::Raw || work.descriptor.kind == BlockKind::CpuZstd) {
        return true;
    }
    return work.descriptor.kind == BlockKind::CpuStructured && !work.payload.empty() &&
           work.payload.front() >= std::byte{2} && work.payload.front() <= std::byte{7};
}

// Purpose: Trial the explicit structured portfolio against the actual preceding native winner.
// Inputs: Stable eligible source, current native winner, admitted options and exclusive worker state.
// Outputs: Replaces the winner only with a strictly smaller complete compact payload.
void consider_structured_block(std::span<const std::byte> block, EncodedBlockWork& work,
                               const ArchiveCodecOptions& options, CpuEncodeWorkspace& workspace,
                               std::size_t base_frame_bytes) {
    if (!workspace.structured_codec || workspace.structured_capacity < block.size()) {
        workspace.structured_codec.reset();
        workspace.structured_codec = std::make_unique<structured::StructuredCodecWorkspace>(
            block.size(), options.compression_level, options.encode_checkpoint);
        workspace.structured_capacity = block.size();
    }
    structured::Counters counters;
    auto candidate = workspace.structured_codec->select_compact_payload_from_native_reference(
        block, options.cpu_maximum ? structured::Policy::PortfolioMarkers : structured::Policy::PortfolioAdaptive,
        work.descriptor.encoded_len, base_frame_bytes, counters);
    retain_cpu_candidate(work, BlockKind::CpuStructured, std::move(candidate));
    if (lag16_incumbent_eligible(work)) {
        retain_cpu_candidate(
            work, BlockKind::CpuStructured,
            workspace.structured_codec->select_native_lag16_payload(block, work.descriptor.encoded_len, counters));
    }
}

// Purpose: Select a native CPU block representation; preserve cheap exact motif paths.
// Inputs: Validated nonempty extent, encode policy, and exclusive worker workspace.
// Outputs: Descriptor plus owned winning payload, or a raw/fill descriptor without owned storage.
EncodedBlockWork encode_cpu_block(std::span<const std::byte> block, const ArchiveCodecOptions& options,
                                  CpuEncodeWorkspace& workspace) {
    const auto len = static_cast<std::uint32_t>(block.size());
    EncodedBlockWork work{.descriptor = {
                              .kind = BlockKind::Raw,
                              .uncompressed_len = len,
                              .encoded_len = len,
                          }};
    std::uint8_t fill = 0;
    if (block_is_fill(block, fill)) {
        work.descriptor.kind = BlockKind::Fill;
        work.descriptor.fill_value = fill;
        work.descriptor.encoded_len = 0;
        return work;
    }
    const auto retain_pattern = [&](ShortPatternProbe pattern) {
        if (pattern.period == 0U) {
            return false;
        }
        if (pattern.exact) {
            work.descriptor.kind = BlockKind::Pattern;
            work.descriptor.encoded_len = static_cast<std::uint32_t>(pattern.period);
            work.payload.assign(block.begin(), block.begin() + static_cast<std::ptrdiff_t>(pattern.period));
            return true;
        }
        if (auto sparse = try_sparse_short_pattern(block, pattern.period); !sparse.empty()) {
            work.descriptor.kind = BlockKind::GpuSparsePattern;
            work.descriptor.encoded_len = static_cast<std::uint32_t>(sparse.size());
            work.payload = std::move(sparse);
            return true;
        }
        return false;
    };
    // Preserve the short-prefix path, including sparse motifs with early
    // patches. Only look for wider motifs after that original candidate fails.
    const auto max_period =
        std::min(static_cast<std::size_t>(kLegacyGpuPatternBytes), minimum_cpu_trial_bytes(block.size()) - 1U);
    if (retain_pattern(probe_short_pattern(block, 2U, 7U)) ||
        retain_pattern(probe_short_pattern(block, 8U, max_period))) {
        return work;
    }
    const bool use_zstd = block.size() >= kMinArchiveBlockBytes;
    if (use_zstd && !workspace.context) {
        workspace.context.reset(zstd_runtime().create_compression_context());
        if (!workspace.context) {
            throw ArchiveError("Zstandard native compression context allocation failed");
        }
    }
    std::size_t base_frame_bytes = 0U;
    auto compressed = use_zstd
                          ? try_zstd_block(block, options, workspace.context.get(), workspace.trial, base_frame_bytes)
                          : try_deflate_block(block, options.compression_level, workspace.deflate, workspace.trial);
    if (!compressed.empty()) {
        work.descriptor.kind = use_zstd ? BlockKind::CpuZstd : BlockKind::Deflate;
        work.descriptor.encoded_len = static_cast<std::uint32_t>(compressed.size());
        work.payload = std::move(compressed);
    }
    if (use_zstd && options.cpu_structured) {
        consider_structured_block(block, work, options, workspace, base_frame_bytes);
        if (options.cpu_lzma2) {
            retain_cpu_candidate(
                work, BlockKind::CpuLzma2,
                select_native_lzma2_payload(block, work.descriptor.encoded_len, options.encode_checkpoint));
        }
        if (options.cpu_ppmd) {
            retain_cpu_candidate(
                work, BlockKind::CpuPpmd,
                select_native_ppmd_payload(block, work.descriptor.encoded_len, options.encode_checkpoint));
        }
    }
    return work;
}

// Purpose: Inflate exactly one complete miniz deflate payload into the caller-owned output span.
// Inputs: `payload`, `encoded_offset`, `encoded_len`, and `output` describe one block.
// Outputs: Consumes exactly `encoded_len` bytes and writes exactly `output.size()` bytes or throws `ArchiveError`.
void inflate_deflate_block(std::span<const std::byte> payload, std::uint64_t encoded_offset, std::uint32_t encoded_len,
                           std::span<std::byte> output) {
    mz_ulong output_len = static_cast<mz_ulong>(output.size());
    mz_ulong input_len = static_cast<mz_ulong>(encoded_len);
    const auto status = uncompress2(
        reinterpret_cast<unsigned char*>(output.data()), &output_len,
        reinterpret_cast<const unsigned char*>(payload.data() + static_cast<std::size_t>(encoded_offset)), &input_len);
    if (status != MZ_OK || output_len != output.size() || input_len != encoded_len) {
        throw ArchiveError("deflate block failed to decompress");
    }
}

struct ZstdDecodeContextDeleter {
    // Purpose: Release a worker's decoder through the same pinned runtime that created it.
    // Inputs: A live decoder context whose worker has finished all synchronous reads.
    // Outputs: Frees its workspace without throwing during successful or exceptional teardown.
    void operator()(ZstdDecompressionStream* context) const noexcept {
        zstd_runtime().free_decompression_stream(context);
    }
};

using ZstdDecodeContext = std::unique_ptr<ZstdDecompressionStream, ZstdDecodeContextDeleter>;

// Purpose: Decode exactly one bounded version-six CPU frame without accepting trailing or size-lying input.
// Inputs: Untrusted payload, exact output span and an exclusive lazily initialized worker decoder.
// Outputs: Restores all bytes or throws `ArchiveError` before output publication.
void materialize_zstd_block_cpu(std::span<const std::byte> encoded, std::span<std::byte> output,
                                ZstdDecodeContext& context) {
    const auto& zstd = zstd_runtime();
    const auto first_frame = zstd.first_frame_size(encoded.data(), encoded.size());
    if (zstd.is_error(first_frame) || first_frame != encoded.size() ||
        zstd.frame_content_size(encoded.data(), encoded.size()) != output.size()) {
        throw ArchiveError("Zstandard native block frame metadata is invalid");
    }
    if (!context) {
        context.reset(zstd.create_decompression_stream());
        if (!context) {
            throw ArchiveError("Zstandard native decompression context allocation failed");
        }
    }
    const auto written =
        zstd.decompress_block_with_context(context.get(), output.data(), output.size(), encoded.data(), encoded.size());
    if (zstd.is_error(written) || written != output.size()) {
        throw ArchiveError("Zstandard native block failed to decompress");
    }
}

// Purpose: Materialize one repeated pattern into an output block.
// Inputs: `pattern` is the compact payload, `output` is the destination, and `max_period` is the versioned bound.
// Outputs: Writes `output.size()` bytes by repeating the compact pattern.
void materialize_pattern_cpu(std::span<const std::byte> pattern, std::span<std::byte> output,
                             std::uint32_t max_period = kMaxGpuPatternBytes) {
    if (pattern.size() < 2 || pattern.size() > max_period || pattern.size() >= output.size()) {
        throw ArchiveError("GPU pattern block metadata is invalid");
    }
    std::copy(pattern.begin(), pattern.end(), output.begin());
    std::size_t filled = pattern.size();
    while (filled < output.size()) {
        const auto count = std::min(filled, output.size() - filled);
        std::copy_n(output.begin(), count, output.begin() + static_cast<std::ptrdiff_t>(filled));
        filled += count;
    }
}

// Purpose: Read one little-endian native segment-table entry.
// Inputs: `payload` is the block payload and `offset` is the table byte offset.
// Outputs: Returns the decoded unsigned offset; throws when the table is truncated.
std::uint32_t read_segment_u32(std::span<const std::byte> payload, std::size_t offset) {
    if (offset > payload.size() || payload.size() - offset < sizeof(std::uint32_t)) {
        throw ArchiveError("native block segment table is truncated");
    }
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < sizeof(std::uint32_t); ++i) {
        value |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(payload[offset + i])) << (i * 8U);
    }
    return value;
}

// Purpose: Read one bit from a byte-aligned GPU prefix segment.
// Inputs: `stream`, `bit_pos`, and `limit_bits` describe one encoded segment.
// Outputs: Returns the bit and advances `bit_pos`; throws when the segment ends early.
std::uint32_t read_prefix_bit(std::span<const std::byte> stream, std::size_t& bit_pos, std::size_t limit_bits) {
    if (bit_pos >= limit_bits) {
        throw ArchiveError("GPU prefix block ended before decoded bytes were complete");
    }
    const auto byte_index = bit_pos / 8U;
    const auto bit_index = bit_pos % 8U;
    ++bit_pos;
    return (static_cast<std::uint8_t>(stream[byte_index]) >> bit_index) & 1U;
}

// Purpose: Read a small little-endian bit field from a GPU prefix segment.
// Inputs: `stream`, `bit_pos`, `limit_bits`, and `width` describe the encoded field.
// Outputs: Returns the decoded field and advances `bit_pos`; throws when the segment is truncated.
std::uint32_t read_prefix_bits(std::span<const std::byte> stream, std::size_t& bit_pos, std::size_t limit_bits,
                               std::uint32_t width) {
    std::uint32_t value = 0;
    for (std::uint32_t bit = 0; bit < width; ++bit) {
        value |= read_prefix_bit(stream, bit_pos, limit_bits) << bit;
    }
    return value;
}

// Purpose: Decode one byte from FlitzZip's static GPU prefix code.
// Inputs: `stream`, `bit_pos`, and `limit_bits` describe one encoded segment.
// Outputs: Returns one decoded byte; throws on malformed group payloads.
std::byte decode_prefix_byte_cpu(std::span<const std::byte> stream, std::size_t& bit_pos, std::size_t limit_bits) {
    if (read_prefix_bit(stream, bit_pos, limit_bits) == 0U) {
        return static_cast<std::byte>(read_prefix_bits(stream, bit_pos, limit_bits, 2));
    }
    if (read_prefix_bit(stream, bit_pos, limit_bits) == 0U) {
        return static_cast<std::byte>(4U + read_prefix_bits(stream, bit_pos, limit_bits, 4));
    }
    if (read_prefix_bit(stream, bit_pos, limit_bits) == 0U) {
        return static_cast<std::byte>(20U + read_prefix_bits(stream, bit_pos, limit_bits, 6));
    }
    const auto value = read_prefix_bits(stream, bit_pos, limit_bits, 8);
    if (value > 171U) {
        throw ArchiveError("GPU prefix block contains an invalid high-byte code");
    }
    return static_cast<std::byte>(84U + value);
}

// Purpose: Decode one byte from FlitzZip's adaptive GPU prefix code.
// Inputs: `codebook`, `stream`, `bit_pos`, and `limit_bits` describe one encoded segment.
// Outputs: Returns one decoded byte; throws on malformed group payloads.
std::byte decode_adaptive_prefix_byte_cpu(std::span<const std::byte> codebook, std::span<const std::byte> stream,
                                          std::size_t& bit_pos, std::size_t limit_bits) {
    if (codebook.size() != kGpuAdaptivePrefixCodebookBytes) {
        throw ArchiveError("GPU adaptive prefix codebook is invalid");
    }
    if (read_prefix_bit(stream, bit_pos, limit_bits) == 0U) {
        return codebook[read_prefix_bits(stream, bit_pos, limit_bits, 2)];
    }
    if (read_prefix_bit(stream, bit_pos, limit_bits) == 0U) {
        return codebook[kGpuAdaptivePrefixSmallSymbols + read_prefix_bits(stream, bit_pos, limit_bits, 4)];
    }
    if (read_prefix_bit(stream, bit_pos, limit_bits) == 0U) {
        return codebook[kGpuAdaptivePrefixSmallSymbols + kGpuAdaptivePrefixMediumSymbols +
                        read_prefix_bits(stream, bit_pos, limit_bits, 6)];
    }
    return static_cast<std::byte>(read_prefix_bits(stream, bit_pos, limit_bits, 8));
}

// Purpose: Decode one static-prefix block in bounded CPU memory.
// Inputs: `payload` is the block payload and `output` is the exact decoded destination.
// Outputs: Writes decoded bytes into `output`; throws on malformed table or bitstream metadata.
void materialize_prefix_cpu(std::span<const std::byte> payload, std::span<std::byte> output) {
    const auto segment_count = (output.size() + kGpuPrefixSegmentBytes - 1U) / kGpuPrefixSegmentBytes;
    const auto table_entries = segment_count + 1U;
    const auto table_bytes = table_entries * sizeof(std::uint32_t);
    if (segment_count == 0 || payload.size() <= table_bytes || payload.size() >= output.size()) {
        throw ArchiveError("GPU prefix block metadata is invalid");
    }
    const auto bitstream = payload.subspan(table_bytes);
    std::uint32_t previous = read_segment_u32(payload, 0);
    if (previous != 0U) {
        throw ArchiveError("GPU prefix block table must start at zero");
    }
    std::size_t decoded_offset = 0;
    for (std::size_t segment = 0; segment < segment_count; ++segment) {
        const auto next = read_segment_u32(payload, (segment + 1U) * sizeof(std::uint32_t));
        if (next < previous || next > bitstream.size()) {
            throw ArchiveError("GPU prefix block table is not monotonic");
        }
        const auto segment_output_len = std::min<std::size_t>(kGpuPrefixSegmentBytes, output.size() - decoded_offset);
        const auto encoded = bitstream.subspan(previous, next - previous);
        std::size_t bit_pos = 0;
        const auto limit_bits = encoded.size() * 8U;
        for (std::size_t i = 0; i < segment_output_len; ++i) {
            output[decoded_offset + i] = decode_prefix_byte_cpu(encoded, bit_pos, limit_bits);
        }
        decoded_offset += segment_output_len;
        previous = next;
    }
    if (previous != bitstream.size()) {
        throw ArchiveError("GPU prefix block payload has trailing bytes");
    }
}

// Purpose: Decode one adaptive-prefix block in bounded CPU memory.
// Inputs: `payload` is the block payload and `output` is the exact decoded destination.
// Outputs: Writes decoded bytes into `output`; throws on malformed codebook, table, or bitstream metadata.
void materialize_adaptive_prefix_cpu(std::span<const std::byte> payload, std::span<std::byte> output) {
    const auto segment_count = (output.size() + kGpuPrefixSegmentBytes - 1U) / kGpuPrefixSegmentBytes;
    const auto table_entries = segment_count + 1U;
    const auto table_bytes = table_entries * sizeof(std::uint32_t);
    const auto header_bytes = kGpuAdaptivePrefixCodebookBytes + table_bytes;
    if (segment_count == 0 || payload.size() <= header_bytes || payload.size() >= output.size()) {
        throw ArchiveError("GPU adaptive prefix block metadata is invalid");
    }
    const auto codebook = payload.first(kGpuAdaptivePrefixCodebookBytes);
    const auto table = payload.subspan(kGpuAdaptivePrefixCodebookBytes, table_bytes);
    const auto bitstream = payload.subspan(header_bytes);
    std::uint32_t previous = read_segment_u32(table, 0);
    if (previous != 0U) {
        throw ArchiveError("GPU adaptive prefix block table must start at zero");
    }
    std::size_t decoded_offset = 0;
    for (std::size_t segment = 0; segment < segment_count; ++segment) {
        const auto next = read_segment_u32(table, (segment + 1U) * sizeof(std::uint32_t));
        if (next < previous || next > bitstream.size()) {
            throw ArchiveError("GPU adaptive prefix block table is not monotonic");
        }
        const auto segment_output_len = std::min<std::size_t>(kGpuPrefixSegmentBytes, output.size() - decoded_offset);
        const auto encoded = bitstream.subspan(previous, next - previous);
        std::size_t bit_pos = 0;
        const auto limit_bits = encoded.size() * 8U;
        for (std::size_t i = 0; i < segment_output_len; ++i) {
            output[decoded_offset + i] = decode_adaptive_prefix_byte_cpu(codebook, encoded, bit_pos, limit_bits);
        }
        decoded_offset += segment_output_len;
        previous = next;
    }
    if (previous != bitstream.size()) {
        throw ArchiveError("GPU adaptive prefix block payload has trailing bytes");
    }
}

// Purpose: Decode a version-eight GPU Huffman block through its bounded 12-bit lookup table.
// Inputs: `payload` contains lookup entries, segment offsets, and bitstream; `output` is exact decoded storage.
// Outputs: Restores every byte or throws on malformed offsets, lookup widths, or truncated codes.
void materialize_huffman_cpu(std::span<const std::byte> payload, std::span<std::byte> output) {
    const auto segment_count = (output.size() + kGpuPrefixSegmentBytes - 1U) / kGpuPrefixSegmentBytes;
    const auto table_bytes = (segment_count + 1U) * sizeof(std::uint32_t);
    const auto header_bytes = kGpuHuffmanLookupBytes + table_bytes;
    if (segment_count == 0U || payload.size() <= header_bytes || payload.size() >= output.size()) {
        throw ArchiveError("GPU Huffman block metadata is invalid");
    }
    if (!huffman_lookup_is_complete(payload.first(kGpuHuffmanLookupBytes))) {
        throw ArchiveError("GPU Huffman lookup is invalid");
    }
    const auto offsets = payload.subspan(kGpuHuffmanLookupBytes, table_bytes);
    const auto bitstream = payload.subspan(header_bytes);
    auto previous = read_segment_u32(offsets, 0U);
    if (previous != 0U) {
        throw ArchiveError("GPU Huffman table must start at zero");
    }
    std::size_t decoded_offset = 0U;
    for (std::size_t segment = 0U; segment < segment_count; ++segment) {
        const auto next = read_segment_u32(offsets, (segment + 1U) * sizeof(std::uint32_t));
        if (next < previous || next > bitstream.size()) {
            throw ArchiveError("GPU Huffman table is not monotonic");
        }
        const auto encoded = bitstream.subspan(previous, next - previous);
        const auto decoded_len = std::min<std::size_t>(kGpuPrefixSegmentBytes, output.size() - decoded_offset);
        const auto limit_bits = encoded.size() * 8U;
        std::size_t bit_pos = 0U;
        for (std::size_t i = 0U; i < decoded_len; ++i) {
            std::uint32_t code = 0U;
            for (std::uint32_t bit = 0U; bit < kGpuHuffmanLookupBits && bit_pos + bit < limit_bits; ++bit) {
                const auto absolute = bit_pos + bit;
                code |= ((static_cast<std::uint8_t>(encoded[absolute >> 3U]) >> (absolute & 7U)) & 1U) << bit;
            }
            const auto entry_offset = code * sizeof(std::uint16_t);
            const auto entry =
                static_cast<std::uint8_t>(payload[entry_offset]) |
                (static_cast<std::uint16_t>(static_cast<std::uint8_t>(payload[entry_offset + 1U])) << 8U);
            const auto width = entry >> 8U;
            if (width == 0U || width > kGpuHuffmanLookupBits || width > limit_bits - bit_pos) {
                throw ArchiveError("GPU Huffman code is invalid or truncated");
            }
            output[decoded_offset + i] = static_cast<std::byte>(entry & 0xFFU);
            bit_pos += width;
        }
        decoded_offset += decoded_len;
        previous = next;
    }
    if (previous != bitstream.size()) {
        throw ArchiveError("GPU Huffman payload has trailing bytes");
    }
}

// Purpose: Decode independent bounded LZ4 segments from a version-four native block.
// Inputs: `payload` starts with cumulative 32-bit segment offsets and `output` is the exact decoded block span.
// Outputs: Writes every decoded byte or throws for invalid tables, segment extents, or LZ4 data.
void materialize_dictionary_cpu(std::span<const std::byte> payload, std::span<std::byte> output) {
    for (const auto& segment : parse_dictionary_segments(payload, static_cast<std::uint32_t>(output.size()))) {
        const auto actual =
            LZ4_decompress_safe(reinterpret_cast<const char*>(payload.data() + segment.encoded_offset),
                                reinterpret_cast<char*>(output.data() + segment.decoded_offset),
                                static_cast<int>(segment.encoded_size), static_cast<int>(segment.decoded_size));
        if (actual != static_cast<int>(segment.decoded_size)) {
            throw ArchiveError("GPU dictionary block failed to decompress");
        }
    }
}

// Purpose: Expand one admitted version-five motif and its sorted corrections in bounded host memory.
// Inputs: `payload` is an untrusted sparse block, `output` is exact, and `max_period` is versioned.
// Outputs: Writes all decoded bytes or throws `ArchiveError` before writing when metadata is invalid.
void materialize_sparse_pattern_cpu(std::span<const std::byte> payload, std::span<std::byte> output,
                                    std::uint32_t max_period) {
    const auto layout = parse_sparse_pattern_block(payload, static_cast<std::uint32_t>(output.size()), max_period);
    materialize_pattern_cpu(layout.motif, output, max_period);
    for (std::size_t index = 0U; index < layout.patch_count; ++index) {
        const auto offset = index * kSparsePatternPatchBytes;
        output[read_sparse_u32(layout.patches, offset)] = layout.patches[offset + sizeof(std::uint32_t)];
    }
}

// Purpose: Validate codec-specific metadata for one plain direct block or closed composition child.
// Inputs: `encoded` is the admitted payload span; `block` has a bounded, nonzero decoded length.
// Outputs: Throws `ArchiveError` for invalid codec metadata; does not modify either buffer.
void validate_plain_payload_block_metadata(std::span<const std::byte> encoded, const BlockDescriptor& block) {
    const auto len = static_cast<std::size_t>(block.uncompressed_len);
    const auto encoded_len = encoded.size();
    if (block.kind == BlockKind::Raw && encoded_len != len) {
        throw ArchiveError("raw block length does not match decoded length");
    }
    if ((block.kind == BlockKind::Deflate || block.kind == BlockKind::CpuZstd) && encoded_len >= len) {
        throw ArchiveError("CPU-compressed block length is invalid");
    }
    if (block.kind == BlockKind::CpuStructured) {
        structured::validate_compact_header(block, encoded);
    } else if (block.kind == BlockKind::CpuLzma2) {
        validate_native_lzma2_header(block, encoded);
    } else if (block.kind == BlockKind::CpuPpmd) {
        validate_native_ppmd_header(block, encoded);
    }
    if (block.kind == BlockKind::Pattern &&
        (encoded_len < 2 || encoded_len > kMaxGpuPatternBytes || encoded_len >= len)) {
        throw ArchiveError("GPU pattern block metadata is invalid");
    }
    if (block.kind == BlockKind::GpuPrefix || block.kind == BlockKind::GpuAdaptivePrefix ||
        block.kind == BlockKind::GpuHuffman) {
        validate_prefix_block_metadata(encoded, block.kind, len);
    }
    if (block.kind == BlockKind::GpuDictionary) {
        scan_dictionary_segments(encoded, block.uncompressed_len);
    }
    if (is_gpu_sparse_pattern_kind(block.kind)) {
        (void)parse_sparse_pattern_block(encoded, static_cast<std::uint32_t>(len),
                                         block.kind == BlockKind::GpuLongSparsePattern ? kMaxGpuLongSparsePatternBytes
                                                                                       : kMaxGpuPatternBytes);
    }
}

// Purpose: Validate only a statically present, closed nonrecursive GPU child.
// Inputs: The borrowed encoded extent and exact child descriptor from an admitted outer frame.
// Outputs: Admits metadata without decoding or allocating a child output buffer.
void validate_known_gpu_stage_metadata(std::span<const std::byte> payload, const BlockDescriptor& stage) {
    if (stage.uncompressed_len == 0U || stage.uncompressed_len > kMaxArchiveBlockBytes) {
        throw ArchiveError("GPU composition stage decoded length is outside resource limits");
    }
    if (stage.kind == BlockKind::Fill) {
        if (stage.encoded_len != 0U) {
            throw ArchiveError("fill block contains encoded payload bytes");
        }
        return;
    }
    if (stage.kind != BlockKind::Raw && !is_gpu_compound_stage(stage.kind)) {
        throw ArchiveError("GPU composition stage is not a closed plain codec");
    }
    if (stage.encoded_offset > payload.size() || stage.encoded_len == 0U ||
        stage.encoded_len > payload.size() - static_cast<std::size_t>(stage.encoded_offset)) {
        throw ArchiveError("encoded block exceeds payload buffer");
    }
    const auto offset = static_cast<std::size_t>(stage.encoded_offset);
    validate_plain_payload_block_metadata(payload.subspan(offset, stage.encoded_len), stage);
}

// Purpose: Validate all metadata available in the complete encoded top-level span before output writes.
// Inputs: One exact encoded block; composition child framing has a closed nonrecursive codec set.
// Outputs: Admits direct metadata and statically present child metadata. A compound's original codec bytes
// are obtained only after its inner body is decoded, so they are not available for this preflight.
void validate_payload_block_metadata(std::span<const std::byte> encoded, const BlockDescriptor& block) {
    if (block.kind == BlockKind::GpuCompound) {
        const auto stages = parse_gpu_compound_block(encoded, block);
        validate_known_gpu_stage_metadata(stages.inner_payload, stages.inner);
    } else if (is_gpu_byte_plane_kind(block.kind)) {
        const auto stages = parse_gpu_byte_plane_stages(encoded, block);
        for (const auto& stage : std::span(stages.blocks).first(stages.count)) {
            validate_known_gpu_stage_metadata(stages.payload, stage);
        }
    } else {
        validate_plain_payload_block_metadata(encoded, block);
    }
}

// Purpose: Compute output offsets and validate block spans before parallel decode.
// Inputs: `blocks`, `payload`, and exact output size describe the caller-provided decode extent.
// Outputs: Returns one output offset per block; throws on invalid bounds or codec metadata.
std::vector<std::size_t> validate_decode_blocks(std::span<const std::byte> payload,
                                                std::span<const BlockDescriptor> blocks, std::size_t output_size) {
    std::vector<std::size_t> offsets(blocks.size());
    std::size_t out_pos = 0;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        offsets[i] = out_pos;
        const auto& block = blocks[i];
        const auto len = static_cast<std::size_t>(block.uncompressed_len);
        // Internal callers must obey the same wire limits as the archive parser and HIP admission.
        if (len == 0U || len > kMaxArchiveBlockBytes) {
            throw ArchiveError("decode block length is outside FlitzZip resource limits");
        }
        if (out_pos > output_size || len > output_size - out_pos) {
            throw ArchiveError("decoded block exceeds output buffer");
        }
        if (block_kind_has_payload(block.kind)) {
            const auto offset = static_cast<std::size_t>(block.encoded_offset);
            const auto encoded_len = static_cast<std::size_t>(block.encoded_len);
            if (encoded_len == 0 || offset > payload.size() || encoded_len > payload.size() - offset) {
                throw ArchiveError("encoded block exceeds payload buffer");
            }
            validate_payload_block_metadata(payload.subspan(offset, encoded_len), block);
        } else if (block.kind == BlockKind::Fill) {
            if (block.encoded_len != 0) {
                throw ArchiveError("fill block contains encoded payload bytes");
            }
        } else {
            throw ArchiveError("unknown block kind");
        }
        out_pos += len;
    }
    if (out_pos != output_size) {
        throw ArchiveError("decoded size does not match expected output size");
    }
    return offsets;
}

// Purpose: Independently restore a byte-plane frame through the portable reader.
// Inputs: Exact bounded frame/output spans with a closed nonrecursive GPU inner kind.
// Outputs: Decodes the transformed stream and reconstructs full records plus the unchanged partial tail.
static void materialize_byte_plane_cpu(std::span<const std::byte> encoded, const BlockDescriptor& block,
                                       std::span<std::byte> output) {
    (void)resolve_host_pipeline_inflight_limit(query_host_memory_snapshot(), output.size());
    std::vector<std::byte> transformed(output.size());
    const ArchiveCodecOptions stage_options{.worker_count = 1};
    const auto stages = parse_gpu_byte_plane_stages(encoded, block);
    const auto width = stages.width;
    decode_chunk_cpu(stages.payload, std::span(stages.blocks).first(stages.count), transformed, stage_options);
    const auto records = output.size() / width;
    for (std::size_t plane = 0U; plane < width; ++plane) {
        for (std::size_t record = 0U; record < records; ++record) {
            output[record * width + plane] = transformed[plane * records + record];
        }
    }
    const auto tail_offset = records * width;
    std::ranges::copy(std::span(transformed).subspan(tail_offset), output.subspan(tail_offset).begin());
}

// Purpose: Identify independent CPU frames where exact encoded equality can avoid a complete decode.
// Inputs: One admitted top-level encoding kind. Outputs: True for the independently framed full-block methods.
bool reusable_cpu_frame_kind(BlockKind kind) noexcept {
    return kind == BlockKind::CpuZstd || kind == BlockKind::CpuStructured || kind == BlockKind::CpuLzma2 ||
           kind == BlockKind::CpuPpmd;
}

// Purpose: Identify two identical, sufficiently compressed native CPU frames.
// Inputs: Previously validated payload and nearby descriptors from the same worker range.
// Outputs: True only when method, decoded extent and all encoded bytes agree.
bool equal_reusable_cpu_frames(std::span<const std::byte> payload, const BlockDescriptor& previous,
                               const BlockDescriptor& current, bool probe_quarters = false) {
    return previous.kind == current.kind && reusable_cpu_frame_kind(current.kind) &&
           previous.uncompressed_len == current.uncompressed_len &&
           current.encoded_len <= current.uncompressed_len / 2U &&
           equal_cpu_block_bytes(
               payload.subspan(static_cast<std::size_t>(previous.encoded_offset), previous.encoded_len),
               payload.subspan(static_cast<std::size_t>(current.encoded_offset), current.encoded_len), probe_quarters);
}

// Purpose: Restore an admitted compact CPU payload with lazily retained inverse state.
// Inputs: Borrowed exact payload/output and exclusive decoder-only owner for the current worker range.
// Outputs: Writes original bytes; propagates codec failure before output publication.
void materialize_structured_block_cpu(std::span<const std::byte> encoded, std::span<std::byte> output,
                                      std::unique_ptr<structured::StructuredCodecWorkspace>& context) {
    if (!context) {
        context = std::make_unique<structured::StructuredCodecWorkspace>(structured::kResearchMaxBlockBytes);
    }
    context->restore_compact_payload(encoded, output);
}

// Exclusive CPU decode state for one worker range. Only the decoder actually
// selected by a recorded kind allocates context or inverse scratch.
struct CpuDecodeWorkspace {
    ZstdDecodeContext zstd;
    std::unique_ptr<structured::StructuredCodecWorkspace> structured_codec;
};

// Purpose: Materialize one admitted CPU-only compressed block with the shared worker state.
// Inputs: Stable payload, admitted descriptor, exact exclusive output and reusable range owner.
// Outputs: All original bytes, or throws before CRC/publication on codec failure.
void materialize_cpu_compressed_block(std::span<const std::byte> payload, const BlockDescriptor& block,
                                      std::span<std::byte> output, CpuDecodeWorkspace& workspace) {
    if (block.kind == BlockKind::Deflate) {
        inflate_deflate_block(payload, block.encoded_offset, block.encoded_len, output);
        return;
    }
    const auto encoded = payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len);
    switch (block.kind) {
    case BlockKind::CpuZstd:
        materialize_zstd_block_cpu(encoded, output, workspace.zstd);
        return;
    case BlockKind::CpuStructured:
        materialize_structured_block_cpu(encoded, output, workspace.structured_codec);
        return;
    case BlockKind::CpuLzma2:
        restore_native_lzma2_payload(encoded, output);
        return;
    case BlockKind::CpuPpmd:
        restore_native_ppmd_payload(encoded, output);
        return;
    default:
        throw ArchiveError("unsupported native CPU compressed block");
    }
}

// Purpose: Copy, fill, inflate, or expand decoded blocks over a validated block table.
// Inputs: `payload`, `blocks`, `offsets`, `output`, and `worker_count` describe bounded decode work.
// Outputs: Writes decoded bytes into `output`.
void materialize_blocks_cpu(std::span<const std::byte> payload, std::span<const BlockDescriptor> blocks,
                            std::span<const std::size_t> offsets, std::span<std::byte> output,
                            std::uint32_t worker_count) {
    run_parallel_ranges(blocks.size(), worker_count, [&](std::size_t begin, std::size_t end) {
        CpuDecodeWorkspace workspace;
        std::uint32_t second_misses = 0U;
        for (std::size_t i = begin; i < end; ++i) {
            const auto& block = blocks[i];
            const auto len = static_cast<std::size_t>(block.uncompressed_len);
            const auto out_pos = offsets[i];
            if (block.kind == BlockKind::Fill) {
                std::ranges::fill(output.subspan(out_pos, len), static_cast<std::byte>(block.fill_value));
            } else if (block.kind == BlockKind::Raw) {
                std::copy_n(payload.data() + static_cast<std::size_t>(block.encoded_offset), len,
                            output.data() + out_pos);
            } else if (is_cpu_compressed_kind(block.kind)) {
                // The validated table and this disjoint worker range ensure
                // a referenced earlier output is complete. Deflate tails
                // retain their existing direct decode path.
                if (reusable_cpu_frame_kind(block.kind)) {
                    if (const auto previous =
                            find_recent_cpu_block(begin, i, second_misses, [&](std::size_t candidate) {
                                return equal_reusable_cpu_frames(payload, blocks[candidate], block, i - candidate > 1U);
                            })) {
                        std::copy_n(output.data() + offsets[*previous], len, output.data() + out_pos);
                        continue;
                    }
                }
                materialize_cpu_compressed_block(payload, block, output.subspan(out_pos, len), workspace);
            } else if (block.kind == BlockKind::Pattern) {
                materialize_pattern_cpu(payload.subspan(static_cast<std::size_t>(block.encoded_offset),
                                                        static_cast<std::size_t>(block.encoded_len)),
                                        output.subspan(out_pos, len));
            } else if (block.kind == BlockKind::GpuPrefix) {
                materialize_prefix_cpu(payload.subspan(static_cast<std::size_t>(block.encoded_offset),
                                                       static_cast<std::size_t>(block.encoded_len)),
                                       output.subspan(out_pos, len));
            } else if (block.kind == BlockKind::GpuAdaptivePrefix) {
                materialize_adaptive_prefix_cpu(payload.subspan(static_cast<std::size_t>(block.encoded_offset),
                                                                static_cast<std::size_t>(block.encoded_len)),
                                                output.subspan(out_pos, len));
            } else if (block.kind == BlockKind::GpuHuffman) {
                materialize_huffman_cpu(payload.subspan(static_cast<std::size_t>(block.encoded_offset),
                                                        static_cast<std::size_t>(block.encoded_len)),
                                        output.subspan(out_pos, len));
            } else if (block.kind == BlockKind::GpuDictionary) {
                materialize_dictionary_cpu(payload.subspan(static_cast<std::size_t>(block.encoded_offset),
                                                           static_cast<std::size_t>(block.encoded_len)),
                                           output.subspan(out_pos, len));
            } else if (is_gpu_byte_plane_kind(block.kind)) {
                materialize_byte_plane_cpu(
                    payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len), block,
                    output.subspan(out_pos, len));
            } else if (block.kind == BlockKind::GpuCompound) {
                const auto stages = parse_gpu_compound_block(
                    payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len), block);
                (void)resolve_host_pipeline_inflight_limit(query_host_memory_snapshot(), block.uncompressed_len);
                std::vector<std::byte> intermediate(stages.inner.uncompressed_len);
                const ArchiveCodecOptions stage_options{.worker_count = 1};
                decode_chunk_cpu(stages.inner_payload, std::span(&stages.inner, 1U), intermediate, stage_options);
                decode_chunk_cpu(intermediate, std::span(&stages.original, 1U), output.subspan(out_pos, len),
                                 stage_options);
            } else if (is_gpu_sparse_pattern_kind(block.kind)) {
                materialize_sparse_pattern_cpu(payload.subspan(static_cast<std::size_t>(block.encoded_offset),
                                                               static_cast<std::size_t>(block.encoded_len)),
                                               output.subspan(out_pos, len),
                                               block.kind == BlockKind::GpuLongSparsePattern
                                                   ? kMaxGpuLongSparsePatternBytes
                                                   : kMaxGpuPatternBytes);
            } else {
                throw ArchiveError("unknown block kind");
            }
        }
    });
}

}  // namespace

// Purpose: Enforce the shared native codec block-size interval at every direct CPU/HIP boundary.
// Inputs: `block_size` is the requested decoded block extent. Outputs: Returns for the inclusive supported range;
// throws `ArchiveError` otherwise.
void validate_codec_block_size(std::uint32_t block_size) {
    if (block_size < kMinArchiveBlockBytes || block_size > kMaxArchiveBlockBytes) {
        throw ArchiveError("codec block size is outside FlitzZip resource limits");
    }
}

// Purpose: Enforce the shared native codec chunk limit without requiring a caller to allocate the rejected extent.
// Inputs: `size` is a proposed span length and `label` identifies it in diagnostics. Outputs: Returns while bounded;
// throws `ArchiveError` above the resource limit.
void validate_codec_span_size(std::size_t size, const char* label) {
    if (size > kMaxArchiveChunkBytes) {
        throw ArchiveError(std::string(label) + " exceeds FlitzZip codec resource limit");
    }
}

void validate_encode_batch(std::size_t input_size, std::span<const std::uint32_t> lengths, std::uint32_t block_size) {
    validate_codec_block_size(block_size);
    validate_codec_span_size(input_size, "codec batch input");
    if (lengths.size() > kMaxEncodeBatchBlocks) {
        throw ArchiveError("encode batch exceeds the block-count limit");
    }
    std::size_t consumed = 0;
    for (const auto length : lengths) {
        if (length == 0 || length > block_size || length > input_size - consumed) {
            throw ArchiveError("encode batch block is outside its input or block-size limit");
        }
        consumed += length;
    }
    if (consumed != input_size) {
        throw ArchiveError("encode batch blocks do not cover the input exactly");
    }
}

// Purpose: Estimate native encode metadata and retained codec storage before pipeline allocation.
// Inputs: A bounded nonempty chunk, codec block size/effort, and the aggregate worker ceiling.
// Outputs: Returns conservative overhead beyond three payload buffers; throws for invalid runtime bounds.
HostPipelineWorkspace cpu_encode_workspace_estimate(std::uint64_t chunk_size, const ArchiveCodecOptions& options,
                                                    std::uint32_t aggregate_workers) {
    validate_encode_options(options);
    if (chunk_size == 0 || chunk_size > kMaxArchiveChunkBytes || aggregate_workers == 0 ||
        aggregate_workers > kMaxArchiveWorkers) {
        throw ArchiveError("CPU workspace estimate is outside FlitzZip resource limits");
    }
    const auto blocks = (chunk_size + options.block_size - 1U) / options.block_size;
    const auto largest_block = static_cast<std::size_t>(std::min<std::uint64_t>(chunk_size, options.block_size));
    std::uint64_t worker_bytes = largest_block > 8U ? sizeof(tdefl_compressor) : 0U;
    if (largest_block >= kMinArchiveBlockBytes) {
        const auto& zstd = zstd_runtime();
        auto context_bytes = zstd.estimate_block_workspace_bytes(options.compression_level);
        if (options.cpu_maximum) {
            for (const int effort : {19, 22}) {
                const auto bound = zstd.estimate_bounded_block_workspace_bytes(effort, largest_block);
                if (zstd.is_error(bound) || bound == 0U) {
                    throw ArchiveError("Zstandard maximum block workspace estimate is invalid");
                }
                context_bytes = std::max(context_bytes, bound);
            }
        }
        const auto trial_bound = zstd.block_compress_bound(largest_block);
        if (zstd.is_error(context_bytes) || context_bytes == 0 || context_bytes > kMaxPipelineMemoryBytes ||
            zstd.is_error(trial_bound) || trial_bound < largest_block ||
            trial_bound > kMaxArchiveBlockBytes + kMaxArchiveBlockBytes / 128U + 128U) {
            throw ArchiveError("Zstandard native workspace estimate is invalid");
        }
        // A final short Deflate block can coexist with the retained Zstandard context and trial.
        worker_bytes += context_bytes + trial_bound - largest_block + kMinArchiveBlockBytes;
        if (options.cpu_structured) {
            worker_bytes += structured::estimate_encode_workspace(largest_block, options.compression_level);
        }
        if (options.cpu_lzma2) {
            // SDK candidates are sequential. The retained incumbent is a
            // single already-admitted payload; the two model owners never coexist.
            auto sdk_worker_bytes = estimate_native_lzma2_encode_workspace(largest_block);
            if (options.cpu_ppmd) {
                sdk_worker_bytes = std::max(sdk_worker_bytes, estimate_native_ppmd_encode_workspace(largest_block));
            }
            worker_bytes += sdk_worker_bytes;
        }
    }
    return HostPipelineWorkspace{
        .per_window_bytes = blocks * (sizeof(EncodedBlockWork) + sizeof(BlockDescriptor)),
        .per_worker_bytes = worker_bytes,
        .aggregate_workers = aggregate_workers,
        .workers_per_window = static_cast<std::uint32_t>(
            std::min<std::uint64_t>({blocks, kMaxCpuEncodeWorkersPerWindow, aggregate_workers})),
    };
}

// Purpose: Use one overflow-safe complete-block grouping policy for decode execution and concurrency admission.
// Inputs: Borrowed blocks, a starting index through size, and a positive decoded-byte window limit.
// Outputs: Returns exact extent and bytes, or throws ArchiveError before invalid metadata can enter a worker.
DecodeBlockWindow resolve_decode_block_window(std::span<const BlockDescriptor> blocks, std::size_t first,
                                              std::uint64_t window_bytes) {
    if (window_bytes == 0 || first > blocks.size()) {
        throw ArchiveError("invalid decode block window bounds");
    }
    DecodeBlockWindow window{.end = first};
    while (window.end < blocks.size()) {
        const auto length = blocks[window.end].uncompressed_len;
        if (length == 0 || length > window_bytes) {
            throw ArchiveError("archive block is outside decode window bounds");
        }
        if (length > window_bytes - window.uncompressed_size) {
            break;
        }
        window.uncompressed_size += length;
        ++window.end;
        if (window.uncompressed_size == window_bytes) {
            break;
        }
    }
    return window;
}

// Purpose: Count the exact windows that the streaming decoder will submit.
// Inputs: Borrowed block metadata and the same positive window byte limit used during execution.
// Outputs: Returns zero for empty entries; throws ArchiveError for invalid block/window bounds.
std::uint64_t count_decode_block_windows(std::span<const BlockDescriptor> blocks, std::uint64_t window_bytes) {
    auto window = resolve_decode_block_window(blocks, 0, window_bytes);
    std::uint64_t count = 0;
    for (std::size_t first = 0; first < blocks.size();) {
        ++count;
        first = window.end;
        window = resolve_decode_block_window(blocks, first, window_bytes);
    }
    return count;
}

// Purpose: Encode a contiguous native CPU block range with bounded worker-owned codec state.
// Inputs: Source bytes, CPU policy, disjoint result slots, and the selected index range.
// Outputs: Fills each slot with a complete descriptor and optional compressed payload, or throws on codec failure.
static void encode_cpu_block_range(std::span<const std::byte> input, const ArchiveCodecOptions& options,
                                   std::span<EncodedBlockWork> block_work, std::size_t begin, std::size_t end) {
    const auto block_size = options.block_size;
    CpuEncodeWorkspace workspace;
    std::uint32_t second_misses = 0U;
    for (std::size_t i = begin; i < end; ++i) {
        const auto pos = i * static_cast<std::size_t>(block_size);
        const auto len = static_cast<std::uint32_t>(std::min<std::size_t>(block_size, input.size() - pos));
        const auto block = input.subspan(pos, len);
        // The source remains immutable until every worker has joined. Reuse
        // expensive trial winners, but leave the cheap fill/pattern paths alone.
        if (const auto previous = find_recent_cpu_block(begin, i, second_misses, [&](std::size_t candidate) {
                const auto kind = block_work[candidate].descriptor.kind;
                const bool previous_used_trials = kind == BlockKind::Raw || is_cpu_compressed_kind(kind);
                return previous_used_trials &&
                       equal_cpu_block_bytes(
                           input.subspan(candidate * static_cast<std::size_t>(block_size), block_size), block,
                           i - candidate > 1U);
            })) {
            block_work[i] = block_work[*previous];
            continue;
        }
        block_work[i] = encode_cpu_block(block, options, workspace);
    }
}

// Purpose: Encode a bounded source using ordinary, owned or retained-snapshot input.
// Inputs: Live input span, optional matching vector owner, CPU options and optional transfer result flag.
// Outputs: Exact descriptors and owned payload; an all-raw owned source may transfer its allocation.
// All workers join before ownership transfer; compressed and ordinary borrowed inputs remain unchanged.
static EncodedChunk encode_chunk_cpu_impl(std::span<const std::byte> input, std::vector<std::byte>* owned_input,
                                          const ArchiveCodecOptions& options, bool* source_transferred = nullptr) {
    validate_encode_options(options);
    validate_codec_span_size(input.size(), "codec input");

    EncodedChunk out;
    if (source_transferred != nullptr) {
        *source_transferred = false;
    }
    const auto block_size = std::max<std::uint32_t>(1U, options.block_size);
    const auto block_count = (input.size() + block_size - 1U) / block_size;
    const auto workers = static_cast<std::uint32_t>(
        std::min<std::size_t>({block_count, options.worker_count, kMaxCpuEncodeWorkersPerWindow}));
    if (owned_input != nullptr) {
        // Complete independent source checksums before codec work and within
        // the same admitted CPU worker ceiling.
        out.source_crc32 = crc32_parallel(input, workers);
        out.source_crc32_available = true;
    }
    std::vector<EncodedBlockWork> block_work(block_count);

    // Bound concurrently retained Zstandard workspaces on smaller hosts.
    run_parallel_ranges(block_count, workers, [&](std::size_t begin, std::size_t end) {
        encode_cpu_block_range(input, options, block_work, begin, end);
    });

    out.blocks.resize(block_count);
    std::uint64_t encoded_offset = 0;
    std::size_t payload_blocks = 0;
    std::size_t payload_index = 0;
    bool all_raw = true;
    for (std::size_t i = 0; i < block_work.size(); ++i) {
        out.blocks[i] = block_work[i].descriptor;
        if (block_kind_has_payload(out.blocks[i].kind)) {
            ++payload_blocks;
            payload_index = i;
            out.blocks[i].encoded_offset = encoded_offset;
            encoded_offset += out.blocks[i].encoded_len;
        }
        if (out.blocks[i].kind != BlockKind::Raw) {
            all_raw = false;
        }
    }
    if (encoded_offset == 0) {
        return out;
    }
    // Joined workers already own each compressed frame. A compact sole payload,
    // even between fill blocks, is the complete dense output. Spare search
    // capacity must instead be released through the existing dense assembly.
    if (payload_blocks == 1U) {
        auto& payload = block_work[payload_index].payload;
        if (!payload.empty() && payload.capacity() == payload.size()) {
            out.payload = std::move(payload);
            return out;
        }
    }
    if (all_raw) {
        if (owned_input != nullptr) {
            if (source_transferred != nullptr) {
                *source_transferred = true;
            }
            out.payload = std::move(*owned_input);
            return out;
        }
        out.payload.resize(input.size());
        run_parallel_ranges(out.blocks.size(), options.worker_count, [&](std::size_t begin, std::size_t end) {
            for (std::size_t i = begin; i < end; ++i) {
                const auto offset = i * static_cast<std::size_t>(block_size);
                const auto len = static_cast<std::size_t>(out.blocks[i].uncompressed_len);
                std::copy_n(input.data() + offset, len, out.payload.data() + offset);
            }
        });
        return out;
    }

    out.payload.resize(static_cast<std::size_t>(encoded_offset));
    run_parallel_ranges(out.blocks.size(), options.worker_count, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            const auto& descriptor = out.blocks[i];
            if (descriptor.kind == BlockKind::Fill) {
                continue;
            }
            // Every non-raw payload is already owned by the block worker.
            // Keep assembly independent of the selected compressed block kind.
            if (descriptor.kind != BlockKind::Raw) {
                std::copy(block_work[i].payload.begin(), block_work[i].payload.end(),
                          out.payload.begin() + static_cast<std::ptrdiff_t>(descriptor.encoded_offset));
                continue;
            }
            const auto source_offset = i * static_cast<std::size_t>(block_size);
            const auto len = static_cast<std::size_t>(descriptor.uncompressed_len);
            std::copy_n(input.data() + source_offset, len,
                        out.payload.data() + static_cast<std::size_t>(descriptor.encoded_offset));
        }
    });
    return out;
}

EncodedChunk encode_chunk_cpu(std::span<const std::byte> input, const ArchiveCodecOptions& options) {
    return encode_chunk_cpu_impl(input, nullptr, options);
}

EncodedChunk encode_owned_chunk_cpu(std::vector<std::byte> input, const ArchiveCodecOptions& options) {
    return encode_chunk_cpu_impl(input, &input, options);
}

// Purpose: Encode a cache-owned source and leave its snapshot available after writing.
// Inputs: Caller-owned input vector and ordinary CPU codec options.
// Outputs: Normal owned payload and source CRC; all-raw input transfers, compressed input stays live.
EncodedSnapshotChunk encode_snapshot_chunk_cpu(std::vector<std::byte>& input, const ArchiveCodecOptions& options) {
    bool source_transferred = false;
    auto encoded = encode_chunk_cpu_impl(input, &input, options, &source_transferred);
    return {.encoded = std::move(encoded), .source_transferred = source_transferred};
}

EncodedBlockBatch encode_owned_block_batch_cpu(std::vector<std::byte> input,
                                               std::span<const std::uint32_t> block_lengths,
                                               const ArchiveCodecOptions& options) {
    validate_encode_options(options);
    validate_encode_batch(input.size(), block_lengths, options.block_size);
    EncodedBlockBatch batch;
    batch.encoded.blocks.reserve(block_lengths.size());
    batch.block_crc32.reserve(block_lengths.size());
    CpuEncodeWorkspace workspace;
    std::size_t source_offset = 0;
    std::size_t encoded_offset = 0;
    for (const auto length : block_lengths) {
        const auto source = std::span<const std::byte>(input).subspan(source_offset, length);
        auto work = encode_cpu_block(source, options, workspace);
        // Capture original bytes before a dense output prefix can overwrite this
        // block. Completed output never extends into the next unread block.
        const auto checksum = crc32(source);
        work.descriptor.encoded_offset = encoded_offset;
        batch.encoded.blocks.push_back(work.descriptor);
        if (work.descriptor.kind == BlockKind::Raw) {
            if (encoded_offset != source_offset) {
                std::memmove(input.data() + encoded_offset, source.data(), length);
            }
        } else if (!work.payload.empty()) {
            std::copy(work.payload.begin(), work.payload.end(), input.data() + encoded_offset);
        }
        encoded_offset += work.descriptor.encoded_len;
        batch.block_crc32.push_back(checksum);
        batch.encoded.source_crc32 = crc32_combine(batch.encoded.source_crc32, checksum, length);
        source_offset += length;
    }
    if (encoded_offset != 0U) {
        input.resize(encoded_offset);
        batch.encoded.payload = std::move(input);
    }
    batch.encoded.source_crc32_available = true;
    return batch;
}

// Purpose: Report whether a decoded FLZIP block table needs CPU-only codec handling.
// Inputs: `blocks` is a validated or soon-to-be-validated block descriptor table.
// Outputs: Returns true when any block uses a CPU-only compression method.
bool block_table_contains_cpu_only(std::span<const BlockDescriptor> blocks) {
    return std::ranges::any_of(blocks, [](const BlockDescriptor& block) { return is_cpu_compressed_kind(block.kind); });
}

// Purpose: Decode only CPU-compressed blocks in a FLZIP chunk into an existing output buffer.
// Inputs: `payload`, `blocks`, `output`, and `options` describe one archive chunk and CPU decode settings.
// Outputs: Mutates `output` for CPU-only compressed blocks; throws on malformed metadata or codec failures.
void decode_cpu_only_blocks_cpu(std::span<const std::byte> payload, std::span<const BlockDescriptor> blocks,
                                std::span<std::byte> output, const ArchiveCodecOptions& options) {
    validate_decode_options(options);
    validate_codec_span_size(payload.size(), "codec payload");
    validate_codec_span_size(output.size(), "codec output");
    if (blocks.size() > kMaxBlocksPerEntry) {
        throw ArchiveError("codec block table exceeds FlitzZip resource limit");
    }
    const auto offsets = validate_decode_blocks(payload, blocks, output.size());
    run_parallel_ranges(blocks.size(), options.worker_count, [&](std::size_t begin, std::size_t end) {
        CpuDecodeWorkspace workspace;
        for (std::size_t i = begin; i < end; ++i) {
            const auto& block = blocks[i];
            if (is_cpu_compressed_kind(block.kind)) {
                materialize_cpu_compressed_block(payload, block, output.subspan(offsets[i], block.uncompressed_len),
                                                 workspace);
            }
        }
    });
}

// Purpose: Decode one FLZIP chunk on the CPU.
// Inputs: `payload`, `blocks`, `output`, and `options` describe the encoded chunk and CPU decode settings.
// Outputs: Fills `output` with decoded bytes; throws on malformed metadata or unsupported block shapes.
void decode_chunk_cpu(std::span<const std::byte> payload, std::span<const BlockDescriptor> blocks,
                      std::span<std::byte> output, const ArchiveCodecOptions& options) {
    validate_decode_options(options);
    validate_codec_span_size(payload.size(), "codec payload");
    validate_codec_span_size(output.size(), "codec output");
    if (blocks.size() > kMaxBlocksPerEntry) {
        throw ArchiveError("codec block table exceeds FlitzZip resource limit");
    }
    const auto offsets = validate_decode_blocks(payload, blocks, output.size());
    materialize_blocks_cpu(payload, blocks, offsets, output, options.worker_count);
}

// Purpose: Identify frames whose logical CRC can be computed without the full-window decoder.
// Inputs: One block descriptor. Outputs: True for ordinary CPU and proof-bounded sparse motif methods.
static bool ordinary_crc_block(const BlockDescriptor& block) {
    return block.kind == BlockKind::Raw || block.kind == BlockKind::Fill || is_cpu_compressed_kind(block.kind) ||
           block.kind == BlockKind::Pattern ||
           (block.kind == BlockKind::GpuSparsePattern &&
            block.encoded_len < minimum_cpu_trial_bytes(block.uncompressed_len));
}

// Purpose: Append a logical part of a motif stream starting at any decoded byte offset.
// Inputs: Prefix CRC, admitted nonempty motif, starting decoded offset and exact byte count.
// Outputs: Appended CRC without materializing a decoded run.
static std::uint32_t append_pattern_range_crc(std::uint32_t crc, std::span<const std::byte> motif, std::uint32_t offset,
                                              std::uint32_t count) {
    const auto phase = offset % motif.size();
    if (phase != 0U) {
        const auto prefix = std::min<std::size_t>(count, motif.size() - phase);
        crc = crc32(motif.subspan(phase, prefix), crc);
        count -= static_cast<std::uint32_t>(prefix);
    }
    return crc32_append_pattern(crc, motif, count);
}

// Purpose: Verify a bounded sparse motif directly in logical byte order.
// Inputs: Existing canonical sparse payload and exact decoded extent.
// Outputs: CRC of the motif with all sorted corrections; the same parser admits every patch.
static std::uint32_t crc_sparse_pattern(std::span<const std::byte> payload, std::uint32_t decoded_size) {
    const auto layout = parse_sparse_pattern_block(payload, decoded_size);
    std::uint32_t cursor = 0U;
    std::uint32_t crc = 0U;
    for (std::size_t i = 0U; i < layout.patch_count; ++i) {
        const auto patch_offset = i * kSparsePatternPatchBytes;
        const auto position = read_sparse_u32(layout.patches, patch_offset);
        crc = append_pattern_range_crc(crc, layout.motif, cursor, position - cursor);
        crc = crc32(layout.patches.subspan(patch_offset + sizeof(std::uint32_t), 1U), crc);
        cursor = position + 1U;
    }
    return append_pattern_range_crc(crc, layout.motif, cursor, decoded_size - cursor);
}

// Purpose: Compute independent ordinary block CRCs within one bounded worker range.
// Inputs: Validated payload/table, disjoint checksum slots and this worker's contiguous indices.
// Outputs: Stores each decoded CRC; reuses one exclusive scratch allocation and lazily selected CPU decoder.
static void crc_ordinary_cpu_range(std::span<const std::byte> payload, std::span<const BlockDescriptor> blocks,
                                   std::span<std::uint32_t> checksums, std::size_t begin, std::size_t end) {
    std::size_t scratch_bytes = 0U;
    for (std::size_t i = begin; i < end; ++i) {
        if (is_cpu_compressed_kind(blocks[i].kind)) {
            scratch_bytes = std::max(scratch_bytes, static_cast<std::size_t>(blocks[i].uncompressed_len));
        }
    }
    std::unique_ptr<std::byte[]> scratch;
    if (scratch_bytes != 0U) {
        scratch = std::make_unique_for_overwrite<std::byte[]>(scratch_bytes);
    }
    CpuDecodeWorkspace workspace;
    std::uint32_t second_misses = 0U;
    for (std::size_t i = begin; i < end; ++i) {
        const auto& block = blocks[i];
        if (block.kind == BlockKind::Fill) {
            checksums[i] = crc32_append_fill(0U, block.fill_value, block.uncompressed_len);
        } else if (block.kind == BlockKind::Raw) {
            checksums[i] = crc32(payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len));
        } else if (block.kind == BlockKind::Pattern) {
            checksums[i] = crc32_append_pattern(
                0U, payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len),
                block.uncompressed_len);
        } else if (block.kind == BlockKind::GpuSparsePattern) {
            checksums[i] =
                crc_sparse_pattern(payload.subspan(static_cast<std::size_t>(block.encoded_offset), block.encoded_len),
                                   block.uncompressed_len);
        } else if (const auto previous = find_recent_cpu_block(begin, i, second_misses, [&](std::size_t candidate) {
                       return equal_reusable_cpu_frames(payload, blocks[candidate], block, i - candidate > 1U);
                   })) {
            checksums[i] = checksums[*previous];
        } else {
            const std::span decoded(scratch.get(), static_cast<std::size_t>(block.uncompressed_len));
            materialize_cpu_compressed_block(payload, block, decoded, workspace);
            checksums[i] = crc32(decoded);
        }
    }
}

// Purpose: Verify supported native CPU frames without materializing a full decoded window.
// Inputs: Bounded payload/table, exact decoded size and shared CPU worker options.
// Outputs: Combined decoded CRC or empty for other methods; invalid CPU frames throw.
std::optional<std::uint32_t> crc_ordinary_cpu_chunk(std::span<const std::byte> payload,
                                                    std::span<const BlockDescriptor> blocks, std::size_t output_size,
                                                    const ArchiveCodecOptions& options) {
    if (!std::ranges::all_of(blocks, ordinary_crc_block)) {
        return std::nullopt;
    }
    validate_decode_options(options);
    validate_codec_span_size(payload.size(), "codec payload");
    validate_codec_span_size(output_size, "codec output");
    if (blocks.size() > kMaxBlocksPerEntry) {
        throw ArchiveError("codec block table exceeds FlitzZip resource limit");
    }
    (void)validate_decode_blocks(payload, blocks, output_size);
    std::vector<std::uint32_t> checksums(blocks.size());
    run_parallel_ranges(blocks.size(), options.worker_count, [&](std::size_t begin, std::size_t end) {
        crc_ordinary_cpu_range(payload, blocks, checksums, begin, end);
    });
    std::uint32_t combined = 0U;
    for (std::size_t i = 0U; i < blocks.size(); ++i) {
        combined = crc32_combine(combined, checksums[i], blocks[i].uncompressed_len);
    }
    return combined;
}

}  // namespace flitzzip

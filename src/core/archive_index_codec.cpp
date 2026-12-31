#include "core/archive_index_codec.hpp"

#include "core/archive_index_lanes.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/checksum.hpp"
#include "core/host_memory_budget.hpp"
#include "core/result.hpp"
#include "zstd/zstd_runtime.hpp"

#include <algorithm>
#include <istream>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace flitzzip {
namespace {

constexpr int kIndexEffort = 9;
constexpr int kIndexWindowLog = 23;
constexpr std::uint32_t kPlainIndex = 0U;
constexpr std::uint32_t kLaneIndex = 1U;
constexpr std::uint32_t kMinimumIndexSavings = 1024U;

struct CompactFrame {
    std::string bytes;
    std::uint32_t decoded_bytes = 0U;
    std::uint32_t representation = kPlainIndex;
};

// Purpose: Check the exact serialized ordinary extent before creating bounded byte owners.
// Inputs: Completed archive metadata. Outputs: Exact compact-eligible index size or no candidate.
std::optional<std::size_t> admitted_index_size(const ArchiveIndex& index) {
    std::size_t size = kArchiveIndexHeaderBytes;
    for (const auto& entry : index.entries) {
        const bool follower = entry.packed && entry.packed->slice_offset != 0U;
        const auto extra = entry.packed ? (follower ? kPackedFollowerMetadataBytes : kPackedLeaderMetadataBytes) : 0U;
        const auto blocks = follower ? 0U : entry.blocks.size();
        const auto fixed = kArchiveEntryFixedBytes + extra;
        if (fixed > kMaxCompactIndexBytes - size || entry.path.size() > kMaxCompactIndexBytes - size - fixed) {
            return std::nullopt;
        }
        size += fixed + entry.path.size();
        if (blocks > (kMaxCompactIndexBytes - size) / kArchiveBlockDescriptorBytes) {
            return std::nullopt;
        }
        size += blocks * kArchiveBlockDescriptorBytes;
    }
    return size >= kMinCompactIndexBytes ? std::optional{size} : std::nullopt;
}

// Purpose: Reuse the ordinary index writer with the compact version's exact decoded header.
// Inputs: Completed index and admitted serialized extent. Outputs: Exact bounded native index bytes.
std::string serialize_index(const ArchiveIndex& index, std::size_t size) {
    std::ostringstream output(std::ios::binary | std::ios::out);
    write_archive_index(output, index, kFlitzZipCompactIndexVersion);
    auto raw = std::move(output).str();
    if (!output || raw.size() != size) {
        throw ArchiveError("compact index serialized extent differs");
    }
    return raw;
}

// Purpose: Compute the ordinary index CRC without copying the encoded byte string.
// Inputs: Complete original index bytes. Outputs: Exact CRC32.
std::uint32_t index_crc(std::string_view bytes) {
    return crc32(std::as_bytes(std::span(bytes)));
}

// Purpose: Raise an archive operation error for a pinned-runtime failure.
// Inputs: Runtime status and context diagnostic. Outputs: Returns normally for successful runtime operations.
void check_zstd(std::size_t status, const char* message) {
    if (zstd_runtime().is_error(status)) {
        throw ArchiveError(message);
    }
}

struct ContextDeleter {
    // Purpose: Release the context through its pinned runtime allocator.
    // Inputs: Acquired context. Outputs: Releases all context-owned bytes without throwing.
    void operator()(ZstdCompressionContext* context) const noexcept {
        zstd_runtime().free_compression_context(context);
    }
};

using IndexContext = std::unique_ptr<ZstdCompressionContext, ContextDeleter>;

// Purpose: Configure one exclusive, dictionary-free index encoder with bounded effort and window.
// Inputs: None. Outputs: Live context reused for independent complete candidate frames.
IndexContext make_index_context() {
    auto& runtime = zstd_runtime();
    IndexContext context(runtime.create_compression_context());
    if (!context) {
        throw ArchiveError("compact index encoder allocation failed");
    }
    check_zstd(runtime.set_compression_parameter(context.get(), kZstdCompressionLevelParameter, kIndexEffort),
               "compact index encoder effort failed");
    check_zstd(runtime.set_compression_parameter(context.get(), kZstdCompressionWindowLogParameter, kIndexWindowLog),
               "compact index encoder window failed");
    check_zstd(runtime.set_compression_parameter(context.get(), kZstdContentChecksumParameter, 1),
               "compact index encoder checksum failed");
    check_zstd(runtime.set_compression_parameter(context.get(), kZstdContentSizeParameter, 1),
               "compact index encoder size failed");
    check_zstd(runtime.set_compression_parameter(context.get(), kZstdCompressionWorkersParameter, 0),
               "compact index encoder worker failed");
    return context;
}

// Purpose: Encode one complete checksummed frame from a bounded index representation.
// Inputs: Exclusive encoder, exact representation bytes and its ID. Outputs: Actual stored frame and decoded extent.
CompactFrame encode_index_frame(IndexContext& context, std::string_view bytes, std::uint32_t representation) {
    auto& runtime = zstd_runtime();
    const auto capacity = runtime.block_compress_bound(bytes.size());
    check_zstd(capacity, "compact index encoder bound failed");
    std::string frame(capacity, '\0');
    const auto size =
        runtime.compress_configured_block(context.get(), frame.data(), frame.size(), bytes.data(), bytes.size());
    check_zstd(size, "compact index encode failed");
    frame.resize(size);
    return {std::move(frame), static_cast<std::uint32_t>(bytes.size()), representation};
}

// Purpose: Select the more involved exact lane inverse only for a meaningful stored-index gain.
// Inputs: Exact raw index and live cancellation checkpoint. Outputs: Smallest admitted complete candidate frame.
CompactFrame choose_index_frame(std::string_view raw, const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    auto context = make_index_context();
    auto plain = encode_index_frame(context, raw, kPlainIndex);
    invoke_archive_checkpoint(checkpoint);
    if (auto lanes = encode_compact_index_lanes(raw, checkpoint)) {
        auto candidate = encode_index_frame(context, *lanes, kLaneIndex);
        invoke_archive_checkpoint(checkpoint);
        const auto plain_bytes = plain.bytes.size() + kCompactIndexEnvelopeBytes;
        const auto candidate_bytes = candidate.bytes.size() + kCompactIndexEnvelopeBytes;
        if (100ULL * candidate_bytes <= 97ULL * plain_bytes) {
            return candidate;
        }
    }
    return plain;
}

// Purpose: Publish one complete compact envelope and actual frame into the private archive stream.
// Inputs: Writable staging stream, exact decoded index bytes and selected representation.
// Outputs: Writes the fixed version-17 envelope and frame or throws on output failure.
void write_compact_frame(std::ostream& output, std::string_view raw, const CompactFrame& frame) {
    write_u32(output, kFlitzZipCompactIndexMagic);
    write_u32(output, kFlitzZipCompactIndexVersion);
    write_u32(output, frame.representation);
    write_u32(output, static_cast<std::uint32_t>(raw.size()));
    write_u32(output, frame.decoded_bytes);
    write_u32(output, index_crc(raw));
    output.write(frame.bytes.data(), static_cast<std::streamsize>(frame.bytes.size()));
    if (!output) {
        throw ArchiveError("failed to write compact archive index");
    }
}

struct CompactHeader {
    std::uint32_t representation = kPlainIndex;
    std::uint32_t raw_bytes = 0U;
    std::uint32_t decoded_bytes = 0U;
    std::uint32_t crc = 0U;
};

// Purpose: Read the fixed envelope and admit the declared raw/frame extents before allocating them.
// Inputs: Exact footer-stored extent and stream positioned at compact magic. Outputs: Admitted header.
CompactHeader read_compact_header(std::istream& input, std::uint64_t stored_bytes) {
    if (stored_bytes <= kCompactIndexEnvelopeBytes || stored_bytes > kMaxCompactIndexBytes ||
        read_u32(input) != kFlitzZipCompactIndexMagic || read_u32(input) != kFlitzZipCompactIndexVersion) {
        throw ArchiveError("compact index envelope differs");
    }
    CompactHeader header{read_u32(input), read_u32(input), read_u32(input), read_u32(input)};
    if (header.representation > kLaneIndex || header.raw_bytes < kMinCompactIndexBytes ||
        header.raw_bytes > kMaxCompactIndexBytes || header.decoded_bytes == 0U ||
        header.decoded_bytes > kMaxCompactIndexBytes || stored_bytes >= header.raw_bytes ||
        (header.representation == kPlainIndex && header.decoded_bytes != header.raw_bytes)) {
        throw ArchiveError("compact index extent differs");
    }
    return header;
}

// Purpose: Decompress one exact, bounded frame without inheriting data from any other native block.
// Inputs: Actual stored frame bytes and declared decoded content size. Outputs: Complete decoded representation.
std::string decode_index_frame(std::string_view frame, std::size_t decoded_bytes) {
    auto& runtime = zstd_runtime();
    const auto first = runtime.first_frame_size(frame.data(), frame.size());
    check_zstd(first, "compact index frame differs");
    if (first != frame.size() || runtime.frame_content_size(frame.data(), frame.size()) != decoded_bytes) {
        throw ArchiveError("compact index frame extent differs");
    }
    std::string decoded(decoded_bytes, '\0');
    const auto size = runtime.decompress_block(decoded.data(), decoded.size(), frame.data(), frame.size());
    check_zstd(size, "compact index decode failed");
    if (size != decoded.size()) {
        throw ArchiveError("compact index decoded extent differs");
    }
    return decoded;
}

}  // namespace

bool try_write_compact_archive_index(std::ostream& output, ArchiveIndex& index, const ProgressCheckpoint& checkpoint) {
    const auto size = admitted_index_size(index);
    if (!size) {
        return false;
    }
    if (compact_archive_index_encode_reserve_bytes() > safe_host_memory_growth_bytes(query_host_memory_snapshot())) {
        return false;
    }
    const auto raw = serialize_index(index, *size);
    const auto frame = choose_index_frame(raw, checkpoint);
    const auto stored = frame.bytes.size() + kCompactIndexEnvelopeBytes;
    if (stored + kMinimumIndexSavings > raw.size() || 100ULL * stored > 90ULL * raw.size()) {
        return false;
    }
    write_compact_frame(output, raw, frame);
    index.version = kFlitzZipCompactIndexVersion;
    index.decoded_index_size = static_cast<std::uint32_t>(raw.size());
    index.compact_index_lanes = frame.representation == kLaneIndex;
    return true;
}

ArchiveIndex read_compact_archive_index(std::istream& input, std::uint64_t stored_bytes,
                                        const ProgressCheckpoint& checkpoint) {
    invoke_archive_checkpoint(checkpoint);
    const auto header = read_compact_header(input, stored_bytes);
    const auto workspace = zstd_runtime().estimate_one_shot_decode_workspace_bytes();
    check_zstd(workspace, "compact index decoder workspace estimate failed");
    const auto reserve = stored_bytes + 2ULL * header.raw_bytes + header.decoded_bytes + workspace;
    if (reserve > safe_host_memory_growth_bytes(query_host_memory_snapshot())) {
        throw ArchiveError("compact index exceeds FlitzZip memory budget");
    }
    auto raw = [&] {
        std::string frame(static_cast<std::size_t>(stored_bytes - kCompactIndexEnvelopeBytes), '\0');
        input.read(frame.data(), static_cast<std::streamsize>(frame.size()));
        if (!input) {
            throw ArchiveError("compact index frame is incomplete");
        }
        auto decoded = decode_index_frame(frame, header.decoded_bytes);
        invoke_archive_checkpoint(checkpoint);
        return header.representation == kLaneIndex ? decode_compact_index_lanes(decoded, header.raw_bytes, checkpoint)
                                                   : std::move(decoded);
    }();
    if (raw.size() != header.raw_bytes || index_crc(raw) != header.crc) {
        throw ArchiveError("compact index CRC differs");
    }
    std::istringstream ordinary(std::move(raw), std::ios::binary | std::ios::in);
    auto index = read_archive_index(ordinary, header.raw_bytes, checkpoint);
    if (index.version != kFlitzZipCompactIndexVersion) {
        throw ArchiveError("compact index decoded version differs");
    }
    index.decoded_index_size = header.raw_bytes;
    index.compact_index_lanes = header.representation == kLaneIndex;
    return index;
}

std::uint64_t compact_archive_index_encode_reserve_bytes() {
    const auto workspace = zstd_runtime().estimate_bounded_block_workspace_bytes(kIndexEffort, kMaxCompactIndexBytes);
    check_zstd(workspace, "compact index workspace estimate failed");
    // Raw serialization, lane owners/assembly, both actual frame candidates and runtime context.
    return 8ULL * kMaxCompactIndexBytes + workspace;
}

}  // namespace flitzzip

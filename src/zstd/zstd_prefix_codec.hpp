#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace flitzzip {

struct ZstdCompressionContext;
struct ZstdDecompressionStream;

constexpr std::size_t kMaxZstdPrefixBytes = 8U * 1024U * 1024U;

// Purpose: Bound the exclusive prefix encoder's context and candidate output.
// Inputs: Native Zstd effort 1–22 and maximum nonempty source extent up to 8 MiB.
// Outputs: Pinned runtime workspace plus complete maximum output, excluding borrowed source/base bytes.
std::uint64_t native_prefix_encode_workspace(int level, std::size_t maximum_source_bytes);

// Purpose: Bound the exclusive prefix decoder's context and complete output.
// Inputs: Maximum decoded extent up to 8 MiB. Outputs: Context/output bound, excluding borrowed frame/base bytes.
std::uint64_t native_prefix_decode_workspace(std::size_t maximum_decoded_bytes);

// Exclusive synchronous owner for complete checksummed ordinary or prefix-referenced frames.
class NativePrefixEncoder final {
  public:
    // Purpose: Configure a pinned dictionary-free Zstd context for independent complete frames.
    // Inputs: Native Zstd effort 1–22. Outputs: Exclusive encoder or ArchiveError.
    explicit NativePrefixEncoder(int level);
    ~NativePrefixEncoder();

    NativePrefixEncoder(const NativePrefixEncoder&) = delete;
    NativePrefixEncoder& operator=(const NativePrefixEncoder&) = delete;

    // Purpose: Encode one exact original source with an optional borrowed earlier original prefix.
    // Inputs: Nonempty source and optional base, each bounded to 8 MiB; stable through the call.
    // Outputs: One complete checksummed frame; an empty base explicitly selects ordinary encoding.
    [[nodiscard]] std::vector<std::byte> encode(std::span<const std::byte> source,
                                                std::span<const std::byte> prefix = {});

  private:
    ZstdCompressionContext* context_ = nullptr;
};

// Exclusive synchronous owner for exact independent frame recovery with a borrowed original prefix.
class NativePrefixDecoder final {
  public:
    // Purpose: Create a pinned bounded decoder context.
    // Inputs: None. Outputs: Exclusive decoder or ArchiveError.
    NativePrefixDecoder();
    ~NativePrefixDecoder();

    NativePrefixDecoder(const NativePrefixDecoder&) = delete;
    NativePrefixDecoder& operator=(const NativePrefixDecoder&) = delete;

    // Purpose: Restore one complete frame against its exact optional earlier original prefix.
    // Inputs: Bounded complete frame, declared nonempty output extent and optional base, both at most 8 MiB.
    // Outputs: Exact decoded bytes; checks complete frame extent and clears inherited prefix on ordinary calls.
    [[nodiscard]] std::vector<std::byte> decode(std::span<const std::byte> frame, std::size_t decoded_bytes,
                                                std::span<const std::byte> prefix = {});

  private:
    ZstdDecompressionStream* context_ = nullptr;
};

}  // namespace flitzzip

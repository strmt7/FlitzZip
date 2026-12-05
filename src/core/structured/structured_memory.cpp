#include "core/structured/structured_memory.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "core/structured/structured_record.hpp"
#include "zstd/zstd_runtime.hpp"

namespace flitzzip::structured {
namespace {

constexpr std::uint64_t kFixedScratchBytes = 8ULL * 1024U * 1024U;
constexpr std::uint64_t kEncodeBytesPerSourceByte = 32U;

// Purpose: Admit a pinned-runtime workspace estimate before using it in host arithmetic.
// Inputs: Runtime context byte estimate. Outputs: Positive bounded bytes or throws ArchiveError.
std::uint64_t checked_context_bytes(std::size_t bytes) {
    if (bytes == 0U || zstd_runtime().is_error(bytes) || bytes > kMaxPipelineMemoryBytes) {
        throw ArchiveError("structured CPU context workspace estimate is invalid");
    }
    return bytes;
}

}  // namespace

std::uint64_t estimate_encode_workspace(std::size_t block_bytes, int level) {
    if (block_bytes < kMinArchiveBlockBytes || block_bytes > kResearchMaxBlockBytes || level < kMinCompressionLevel ||
        level > kMaxCompressionLevel) {
        throw ArchiveError("structured CPU encode workspace is outside its limits");
    }
    // The ordinary context is admitted separately. Structured families run
    // serially; the retained transform, trial, winning body, partition/lanes,
    // lexical codes and temporary vector replacement may coexist.
    return kEncodeBytesPerSourceByte * block_bytes + estimate_decode_fixed_workspace() +
           checked_context_bytes(zstd_runtime().estimate_bounded_block_workspace_bytes(level, block_bytes));
}

std::uint64_t estimate_decode_fixed_workspace() {
    return kFixedScratchBytes + checked_context_bytes(zstd_runtime().estimate_one_shot_decode_workspace_bytes());
}

}  // namespace flitzzip::structured

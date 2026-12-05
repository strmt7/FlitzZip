#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <vector>

namespace flitzzip::research {

inline constexpr std::size_t kResearchFileHeaderBytes = 22U;
inline constexpr std::size_t kResearchRecordHeaderBytes = 10U;
inline constexpr std::size_t kResearchMaxBlockBytes = 8U * 1024U * 1024U;

using ResearchRecordEncoder = std::function<std::vector<std::byte>(std::span<const std::byte>)>;
// Non-raw record decoding borrows the complete active serialized record and
// exclusive output. The actual file reader handles raw records directly.
using ResearchRecordDecoder = std::function<void(std::span<const std::byte>, std::span<std::byte>)>;

struct ScratchArchiveReport {
    std::uint64_t decoded_bytes = 0;
    std::uint64_t archive_bytes = 0;
    std::uint32_t records = 0;
    std::uint32_t crc32 = 0;
};

// Purpose: Materialize the modeled CPU research records in an actual FZC1 file.
// Inputs: Stable regular input, new output path, admitted input extent and
// block geometry, exclusive record encoder and non-raw record decoder.
// Outputs: Atomically publishes only after exact serialized readback against
// the original source; no overwrite, no FLZIP wire or installed artifact.
[[nodiscard]] ScratchArchiveReport write_scratch_archive(const std::filesystem::path& input,
                                                         const std::filesystem::path& output, std::uint64_t max_bytes,
                                                         std::size_t block_bytes, const ResearchRecordEncoder& encode,
                                                         const ResearchRecordDecoder& decode);

// Purpose: Independently read the complete serialized research archive.
// Inputs: Just-created FZC1 archive, admitted original extent and non-raw decoder.
// Outputs: Exact byte/record/CRC accounting; writes no destination file.
[[nodiscard]] ScratchArchiveReport verify_scratch_archive(const std::filesystem::path& archive, std::uint64_t max_bytes,
                                                          const ResearchRecordDecoder& decode);

// Purpose: Restore one research archive to an explicitly chosen new file.
// Inputs: Just-created FZC1 archive, new output path, admitted original extent
// and non-raw decoder. The archived filename is metadata, never a destination path.
// Outputs: Atomically publishes only after complete record/CRC readback; never
// overwrites an existing file. Returns exact byte/record/CRC accounting.
[[nodiscard]] ScratchArchiveReport restore_scratch_archive(const std::filesystem::path& archive,
                                                           const std::filesystem::path& output, std::uint64_t max_bytes,
                                                           const ResearchRecordDecoder& decode);

}  // namespace flitzzip::research

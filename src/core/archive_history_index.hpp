#pragma once

#include "core/archive_block_types.hpp"
#include "core/progress.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <limits>
#include <string>
#include <vector>

namespace flitzzip {

constexpr std::uint32_t kFlitzZipHistoryVersion = 18U;
constexpr std::uint32_t kFlitzZipHistoryMagic = 0x485A5553U;  // SUZH
constexpr std::size_t kHistoryEnvelopeBytes = 20U;
constexpr std::size_t kMaxHistoryRecipeBytes = 8U * 1024U * 1024U;
constexpr std::uint32_t kHistoryNoUnit = std::numeric_limits<std::uint32_t>::max();
constexpr std::uint32_t kHistorySmallSlabBytes = 1024U * 1024U;
constexpr std::uint32_t kHistoryLargeSlabBytes = 4U * 1024U * 1024U;

enum class HistoryUnitKind : std::uint8_t { Literal = 0U, Prefix = 1U };

struct HistorySlab {
    std::uint64_t payload_offset = 0U;
    std::uint32_t crc32 = 0U;
    BlockDescriptor block;
};

struct HistoryUnit {
    std::uint32_t decoded_bytes = 0U;
    std::uint32_t crc32 = 0U;
    HistoryUnitKind kind = HistoryUnitKind::Literal;
    std::uint8_t depth = 0U;
    std::uint32_t owner = kHistoryNoUnit;
    std::uint64_t offset = 0U;
    std::uint32_t stored_bytes = 0U;
};

struct HistoryMember {
    std::string path;
    std::uint32_t unit = kHistoryNoUnit;

    // Purpose: Identify index-only directory records. Inputs: None. Outputs: True for the directory sentinel.
    [[nodiscard]] bool directory() const noexcept {
        return unit == kHistoryNoUnit;
    }
};

struct HistoryIndex {
    std::uint32_t slab_target = kHistoryLargeSlabBytes;
    std::vector<HistorySlab> slabs;
    std::vector<HistoryUnit> units;
    std::vector<HistoryMember> members;
    std::uint64_t index_offset = 0U;
    std::uint64_t index_size = 0U;
};

struct HistoryIndexSummary {
    std::uint64_t original_bytes = 0U;
    std::uint32_t largest_slab_bytes = 0U;
    std::uint32_t largest_unit_bytes = 0U;
    std::uint32_t prefix_units = 0U;
    std::uint32_t depth_two_units = 0U;
    std::uint32_t duplicate_members = 0U;
};

struct AdmittedHistoryIndex {
    HistoryIndex index;
    HistoryIndexSummary summary;
};

// Purpose: Validate one complete history recipe and its exact physical payload coverage.
// Inputs: Materialized metadata, index start and optional cancellation checkpoint.
// Outputs: Original member totals and bounded decode geometry; throws on inconsistent records.
HistoryIndexSummary validate_history_index(const HistoryIndex& index, const ProgressCheckpoint& checkpoint = {});

// Purpose: Compute the complete ordinary history recipe extent without serializing it.
// Inputs: Materialized metadata. Outputs: Exact raw recipe bytes or throws when outside its bounded representation.
std::size_t history_recipe_size(const HistoryIndex& index);

// Purpose: Write one complete history recipe, optionally compressed with the pinned ordinary Zstd frame.
// Inputs: Private output at index start and completed metadata. Outputs: Exact envelope/recipe bytes.
void write_history_index(std::ostream& output, const HistoryIndex& index, const ProgressCheckpoint& checkpoint = {});

// Purpose: Read one exact footer-admitted native history index.
// Inputs: Stream at SUZH, exact index offset/stored extent and cancellation checkpoint.
// Outputs: Fully admitted recipe with original paths and physical payload coverage.
AdmittedHistoryIndex read_history_index(std::istream& input, std::uint64_t index_offset, std::uint64_t index_size,
                                        const ProgressCheckpoint& checkpoint = {});

}  // namespace flitzzip

#pragma once

#include "core/archive_index.hpp"
#include "core/checksum.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitzzip {

inline constexpr std::size_t kMaxReusableArchiveFileBytes = 8U * 1024U * 1024U;
inline constexpr std::size_t kArchiveFileReuseBytes = 24U * 1024U * 1024U;
inline constexpr std::size_t kArchiveFileReuseEntries = 1024U;

// Purpose: Use the same payload-size and memory scope for writer reuse and verification caching.
// Inputs: `bytes` is the declared uncompressed file size.
// Outputs: Returns true when the file is in the CPU reuse size range.
inline bool archive_file_reuse_size(std::uint64_t bytes) {
    return bytes >= kMinArchiveBlockBytes && bytes <= kMaxReusableArchiveFileBytes;
}

class ArchiveFileReuse {
  public:
    // Purpose: Find a previously encoded file with exactly the same contents.
    // Inputs: `bytes` borrows the current source snapshot.
    // Outputs: Returns the earlier archive index position or an empty result.
    [[nodiscard]] std::optional<std::size_t> find(std::span<const std::byte> bytes) const {
        const auto key = sample_key(bytes);
        const auto candidate = std::ranges::find_if(candidates_, [&](const Candidate& entry) {
            return entry.key == key && std::ranges::equal(bytes, entry.bytes);
        });
        if (candidate == candidates_.end()) {
            return std::nullopt;
        }
        return candidate->index;
    }

    // Purpose: Retain a stable snapshot corresponding to a written payload extent.
    // Inputs: `bytes` transfers an admitted snapshot no larger than kMaxReusableArchiveFileBytes.
    // `index` identifies the entry being written.
    // Outputs: Adds the snapshot, evicting older candidates to satisfy the byte and entry limits.
    void remember(std::vector<std::byte> bytes, std::size_t index) {
        const auto capacity = bytes.capacity();
        if (capacity > kMaxReusableArchiveFileBytes) {
            return;
        }
        while (candidates_.size() == kArchiveFileReuseEntries || capacity > kArchiveFileReuseBytes - retained_) {
            retained_ -= candidates_.front().bytes.capacity();
            candidates_.pop_front();
        }
        const auto key = sample_key(bytes);
        candidates_.push_back({std::move(bytes), index, key});
        retained_ += capacity;
    }

  private:
    struct Candidate {
        std::vector<std::byte> bytes;
        std::size_t index = 0;
        std::uint64_t key = 0;
    };

    // Purpose: Reject unlikely matches before comparing full source bytes.
    // Inputs: `bytes` borrows one file snapshot.
    // Outputs: Returns a combined CRC of its first and last samples.
    static std::uint64_t sample_key(std::span<const std::byte> bytes) {
        const auto length = std::min<std::size_t>(bytes.size(), 64U);
        return (static_cast<std::uint64_t>(crc32(bytes.first(length))) << 32U) | crc32(bytes.last(length));
    }

    std::deque<Candidate> candidates_;
    std::size_t retained_ = 0;
};

class VerifiedArchiveFiles {
  public:
    // Purpose: Identify a file with exactly the decode inputs and CRC already verified for a pinned source.
    // Inputs: `entry` belongs to the same admitted index as any cached entries.
    // Outputs: Returns true only for the same nonempty extent, decoded size, complete descriptors and expected CRC.
    [[nodiscard]] bool contains(const ArchiveEntry& entry) const {
        const auto* verified = entries_[slot(entry.payload_offset)];
        return verified && verified->payload_offset == entry.payload_offset &&
               verified->payload_size == entry.payload_size && verified->uncompressed_size == entry.uncompressed_size &&
               verified->crc32 == entry.crc32 && std::ranges::equal(verified->blocks, entry.blocks, same_block);
    }

    // Purpose: Record an entry only after a successful readback and CRC comparison.
    // Inputs: `entry` is borrowed from the admitted index and must outlive the cache.
    // Outputs: Replaces the slot for this physical extent; collisions can cause another decode.
    void remember(const ArchiveEntry& entry) {
        entries_[slot(entry.payload_offset)] = &entry;
    }

  private:
    // Purpose: Spread aligned payload positions across the bounded cache.
    // Inputs: `offset` is an absolute position in the pinned archive.
    // Outputs: Returns a slot number below kArchiveFileReuseEntries.
    static std::size_t slot(std::uint64_t offset) {
        return static_cast<std::size_t>((offset ^ (offset >> 10U) ^ (offset >> 20U) ^ (offset >> 30U)) %
                                        kArchiveFileReuseEntries);
    }

    // Purpose: Compare the full wire inputs to one decode block.
    // Inputs: Two admitted descriptors from the same archive version.
    // Outputs: Returns true when all decode-relevant fields match.
    static bool same_block(const BlockDescriptor& a, const BlockDescriptor& b) {
        return a.kind == b.kind && a.fill_value == b.fill_value && a.uncompressed_len == b.uncompressed_len &&
               a.encoded_offset == b.encoded_offset && a.encoded_len == b.encoded_len;
    }

    std::array<const ArchiveEntry*, kArchiveFileReuseEntries> entries_{};
};

}  // namespace flitzzip

#pragma once

#include "core/archive_index.hpp"
#include "core/checksum.hpp"
#include "core/result.hpp"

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
inline constexpr std::uint64_t kMaxArchiveFileReuseBytes = 3U * kMaxArchiveChunkBytes;
inline constexpr std::uint64_t kArchiveFileReuseMiB = 1024U * 1024U;

struct ArchiveFileReusePolicy {
    std::size_t cache_bytes = kArchiveFileReuseBytes;
    std::size_t max_file_bytes = kMaxReusableArchiveFileBytes;
};

// Purpose: Resolve an explicit cache budget while preserving the default CPU deduplication limits.
// Inputs: Zero selects the existing 24 MiB cache; otherwise an integral MiB budget from 24 to 384.
// Outputs: Exact retained byte and per-file limits, or an ArchiveError for an invalid request.
inline ArchiveFileReusePolicy resolve_archive_file_reuse_policy(std::uint64_t requested_bytes) {
    if (requested_bytes == 0U) {
        return {};
    }
    if (requested_bytes < kArchiveFileReuseBytes || requested_bytes > kMaxArchiveFileReuseBytes ||
        requested_bytes % kArchiveFileReuseMiB != 0U) {
        throw ArchiveError("deduplication cache must be between 24 and 384 MiB");
    }
    return {.cache_bytes = static_cast<std::size_t>(requested_bytes),
            .max_file_bytes = static_cast<std::size_t>(requested_bytes / 3U)};
}

// Purpose: Test whether a file fits the selected bounded content-reuse policy.
// Inputs: Declared uncompressed size and exact maximum eligible file extent.
// Outputs: Returns true for the inclusive eligible byte range.
inline bool archive_file_reuse_size(std::uint64_t bytes, std::uint64_t max_file_bytes) {
    return bytes >= kMinArchiveBlockBytes && bytes <= max_file_bytes;
}

class ArchiveFileReuse {
  public:
    // Purpose: Create an empty bounded candidate cache.
    // Inputs: Requested cache bytes, or zero for the default.
    // Outputs: No snapshot allocation until a candidate is remembered; invalid budget throws.
    explicit ArchiveFileReuse(std::uint64_t requested_bytes = 0U)
        : policy_(resolve_archive_file_reuse_policy(requested_bytes)) {}

    // Purpose: Report whether a file is eligible for retaining one exact source snapshot.
    // Inputs: Declared source byte count. Outputs: True within the current policy.
    [[nodiscard]] bool accepts(std::uint64_t bytes) const {
        return archive_file_reuse_size(bytes, policy_.max_file_bytes);
    }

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
    // Inputs: `bytes` transfers a snapshot admitted by the operation policy.
    // `index` identifies the entry being written.
    // Outputs: Adds the snapshot, evicting older candidates to satisfy the byte and entry limits.
    void remember(std::vector<std::byte> bytes, std::size_t index) {
        const auto capacity = bytes.capacity();
        if (!accepts(bytes.size()) || capacity > policy_.max_file_bytes) {
            return;
        }
        while (candidates_.size() == kArchiveFileReuseEntries || capacity > policy_.cache_bytes - retained_) {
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

    ArchiveFileReusePolicy policy_;
    std::deque<Candidate> candidates_;
    std::size_t retained_ = 0;
};

// Sample checksums are only a shortlist; a candidate must match the full
// source CRC and then compare every decoded byte before its extent is reused.
struct ArchiveStreamSample {
    std::uint64_t size = 0;
    std::array<std::uint32_t, 3> crc{};

    bool operator==(const ArchiveStreamSample&) const = default;
};

class ArchiveStreamReuse {
  public:
    // Purpose: Check whether an earlier large file warrants a full source checksum.
    // Inputs: Current source size and three bounded sample CRCs.
    // Outputs: True if a retained hint matches; this never establishes byte equality.
    [[nodiscard]] bool has_sample(const ArchiveStreamSample& sample) const {
        return std::ranges::any_of(std::span(entries_).first(count_),
                                   [&](const Candidate& entry) { return entry.sample == sample; });
    }

    // Purpose: Select a bounded staged-archive candidate for exact comparison.
    // Inputs: Current sample and independent full source CRC.
    // Outputs: Most recently retained matching entry index or no candidate.
    [[nodiscard]] std::optional<std::size_t> find(const ArchiveStreamSample& sample, std::uint32_t crc) const {
        for (std::size_t i = 0U; i < count_; ++i) {
            const auto slot = (next_ + entries_.size() - 1U - i) % entries_.size();
            const auto& entry = entries_[slot];
            if (entry.sample == sample && entry.crc == crc) {
                return entry.index;
            }
        }
        return std::nullopt;
    }

    // Purpose: Remember a newly completed physical archive extent.
    // Inputs: Its source samples, actual encoded source CRC and index position.
    // Outputs: Replaces the oldest hint at the fixed entry limit; no source bytes are retained.
    void remember(const ArchiveStreamSample& sample, std::uint32_t crc, std::size_t index) {
        entries_[next_] = {.sample = sample, .crc = crc, .index = index};
        next_ = (next_ + 1U) % entries_.size();
        count_ = std::min(count_ + 1U, entries_.size());
    }

  private:
    struct Candidate {
        ArchiveStreamSample sample;
        std::uint32_t crc = 0;
        std::size_t index = 0;
    };
    std::array<Candidate, kArchiveFileReuseEntries> entries_{};
    std::size_t count_ = 0;
    std::size_t next_ = 0;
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

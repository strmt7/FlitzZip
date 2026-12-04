#pragma once

#include "core/checksum.hpp"

#include <algorithm>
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

}  // namespace flitzzip

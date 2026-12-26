#pragma once

#include "wim_legacy_sha1.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <type_traits>

// Original explicit streaming research for WIM's existing legacy SHA-1
// resource consistency field. The established one-shot implementation and
// its 1 GiB limit remain unchanged. No authentication, FIPS-validation,
// signature, production backend or filesystem provider claim.
namespace flitz::research::wim {
inline constexpr std::uint64_t kLegacyStreamMaximum = UINT64_C(68719476736);
inline constexpr std::size_t kLegacyStreamWindow = 65536U;

inline std::uint64_t checked_legacy_stream_bits(std::uint64_t bytes) {
    require(bytes <= kLegacyStreamMaximum && bytes <= UINT64_MAX / 8U, "legacy stream extent");
    return bytes * 8U;
}

namespace legacy_stream_detail {
inline bool disjoint(View bytes, std::span<const std::byte> owner) {
    if (bytes.empty() || owner.empty())
        return true;
    const auto less = std::less<const void*>{};
    return !less(bytes.data(), owner.data() + owner.size()) || !less(owner.data(), bytes.data() + bytes.size());
}
}  // namespace legacy_stream_detail

class LegacySha1Stream {
  public:
    explicit LegacySha1Stream(std::uint64_t expected) : expected_(expected) {
        (void)checked_legacy_stream_bits(expected_);
    }

    LegacySha1Stream(const LegacySha1Stream&) = delete;
    LegacySha1Stream& operator=(const LegacySha1Stream&) = delete;

    [[nodiscard]] std::uint64_t consumed() const noexcept {
        return seen_;
    }

    // The span is valid, immutable through this synchronous call, and cannot
    // name this live object's storage. All caller refusals precede mutation.
    void append(View input) {
        require(invariant() && input.size() <= expected_ - seen_, "legacy stream append extent");
        require(legacy_stream_detail::disjoint(input, std::as_bytes(std::span(this, 1U))),
                "legacy stream owner overlap");

        std::size_t cursor = 0U;
        if (used_ != 0U) {
            const auto take = std::min(tail_.size() - used_, input.size());
            std::copy_n(input.begin(), take, tail_.begin() + static_cast<std::ptrdiff_t>(used_));
            used_ += take;
            cursor += take;
            if (used_ == tail_.size()) {
                legacy_sha1_detail::block(state_, View(tail_));
                used_ = 0U;
            }
        }
        while (input.size() - cursor >= tail_.size()) {
            legacy_sha1_detail::block(state_, input.subspan(cursor, tail_.size()));
            cursor += tail_.size();
        }
        const auto suffix = input.size() - cursor;
        if (suffix != 0U) {
            // A nonempty suffix means the previous partial block, if any,
            // was completed. No older unconsumed bytes can be overwritten.
            require(used_ == 0U && suffix < tail_.size(), "legacy stream internal suffix");
            std::copy_n(input.subspan(cursor).begin(), suffix, tail_.begin());
            used_ = suffix;
        }
        seen_ += static_cast<std::uint64_t>(input.size());
        require(invariant(), "legacy stream internal count");
    }

    // An exact completed digest is repeatable and does not mutate live
    // state. An incomplete digest never leaves a partially finalised object.
    [[nodiscard]] Hash finish() const {
        require(invariant() && seen_ == expected_, "legacy stream incomplete");
        const auto bit_count = checked_legacy_stream_bits(seen_);
        auto state = state_;
        std::array<Byte, 128U> padded{};
        const auto pending = used_;
        if (pending >= tail_.size())
            throw Refusal("legacy stream incomplete");
        std::copy_n(tail_.begin(), pending, padded.begin());
        padded[pending] = 0x80U;
        const auto extent = pending < 56U ? std::size_t{64U} : std::size_t{128U};
        for (unsigned i = 0U; i < 8U; ++i)
            padded[extent - 1U - i] = static_cast<Byte>(bit_count >> (8U * i));
        for (std::size_t offset = 0U; offset < extent; offset += 64U)
            legacy_sha1_detail::block(state, View(padded).subspan(offset, 64U));

        Hash result{};
        for (std::size_t word = 0U; word < state.size(); ++word) {
            const auto x = state[word];
            for (unsigned octet = 0U; octet < 4U; ++octet)
                result[4U * word + octet] = static_cast<Byte>(x >> (24U - 8U * octet));
        }
        return result;
    }

  private:
    [[nodiscard]] bool invariant() const noexcept {
        return seen_ <= expected_ && used_ < tail_.size() && static_cast<std::uint64_t>(used_) == seen_ % tail_.size();
    }

    legacy_sha1_detail::State state_{0x67452301U, 0xefcdab89U, 0x98badcfeU, 0x10325476U, 0xc3d2e1f0U};
    std::array<Byte, 64U> tail_{};
    std::uint64_t expected_{};
    std::uint64_t seen_{};
    std::size_t used_{};
};

// Private, trusted synchronous ReadAt seam. The caller must independently
// admit and pin one source image, ensure its extent/bytes remain stable for
// the whole operation, and keep the scratch and callbacks live and disjoint
// from other mutable state. A reader returns the exact count or throws; no
// retry or fallback is implied. No filesystem opens or provider code here.
// Only this fixed 64 KiB window is addressed, and no dynamic allocation
// follows from the stream extent. This is not a complete RSS estimate.
template <class Reader, class Checkpoint>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void>
[[nodiscard]] Hash legacy_sha1_read_at(std::uint64_t source_extent, std::uint64_t offset, std::uint64_t logical,
                                       std::span<Byte> scratch, Reader&& reader, Checkpoint&& checkpoint) {
    require(scratch.size() == kLegacyStreamWindow, "legacy stream scratch extent");
    require(offset <= source_extent && logical <= source_extent - offset, "legacy stream source extent");
    (void)checked_legacy_stream_bits(logical);
    LegacySha1Stream digest(logical);
    std::uint64_t done = 0U;
    while (done != logical) {
        std::invoke(checkpoint);
        const auto need =
            static_cast<std::size_t>(std::min(logical - done, static_cast<std::uint64_t>(scratch.size())));
        const auto window = scratch.first(need);
        const auto got = std::invoke(reader, offset + done, window);
        require(got == need, "legacy stream read count");
        digest.append(View(window));
        done += static_cast<std::uint64_t>(need);
    }
    std::invoke(checkpoint);
    return digest.finish();
}
}  // namespace flitz::research::wim

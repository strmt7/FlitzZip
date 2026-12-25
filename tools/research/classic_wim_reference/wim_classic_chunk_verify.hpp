#pragma once

#include "wim_legacy_sha1.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

// Original research-only streaming consistency of already admitted classic
// WIM lookup resources. Use the existing immutable-view ingress and the same
// legacy digest block primitive. No compressed decoder, metadata inventory,
// source authenticity, archive restoration, native or production claim.
namespace flitz::research::wim {
namespace stored_lookup_detail {

class LegacyDigest final {
  public:
    explicit LegacyDigest(std::uint64_t limit = kLegacyRawMaximum) : limit_(limit) {
        require(limit <= kLegacyRawMaximum, "legacy stream hard limit");
    }

    LegacyDigest(const LegacyDigest&) = delete;
    LegacyDigest& operator=(const LegacyDigest&) = delete;

    void update(View bytes) {
        require(!sealed_, "legacy stream already sealed");
        require(bytes.size() <= limit_ - total_, "legacy stream extent");
        total_ += static_cast<std::uint64_t>(bytes.size());
        if (bytes.empty()) {
            return;
        }
        if (used_ != 0U) {
            const auto take = (std::min)(bytes.size(), tail_.size() - used_);
            std::copy_n(bytes.begin(), take, tail_.begin() + static_cast<std::ptrdiff_t>(used_));
            used_ += take;
            bytes = bytes.subspan(take);
            if (used_ != tail_.size()) {
                return;
            }
            legacy_sha1_detail::block(state_, View(tail_));
            used_ = 0U;
        }
        while (bytes.size() >= tail_.size()) {
            legacy_sha1_detail::block(state_, bytes.first(tail_.size()));
            bytes = bytes.subspan(tail_.size());
        }
        std::copy(bytes.begin(), bytes.end(), tail_.begin());
        used_ = bytes.size();
    }

    [[nodiscard]] Hash finish() {
        require(!sealed_, "legacy stream already sealed");
        require(used_ == total_ % tail_.size(), "legacy stream tail state");
        const auto bits = checked_legacy_bits(total_);
        std::array<Byte, 128U> pad{};
        std::copy_n(tail_.begin(), used_, pad.begin());
        pad[used_] = 0x80U;
        const auto extent = used_ <= 55U ? std::size_t{64U} : std::size_t{128U};
        for (std::size_t i = 0U; i < 8U; ++i) {
            pad[extent - 1U - i] = static_cast<Byte>(bits >> (8U * i));
        }
        for (std::size_t at = 0U; at < extent; at += 64U) {
            legacy_sha1_detail::block(state_, View(pad).subspan(at, 64U));
        }
        Hash out{};
        for (std::size_t i = 0U; i < state_.size(); ++i) {
            for (unsigned j = 0U; j < 4U; ++j) {
                out[4U * i + j] = static_cast<Byte>(state_[i] >> (24U - 8U * j));
            }
        }
        sealed_ = true;
        return out;
    }

  private:
    legacy_sha1_detail::State state_{0x67452301U, 0xefcdab89U, 0x98badcfeU, 0x10325476U, 0xc3d2e1f0U};
    std::array<Byte, 64U> tail_{};
    std::uint64_t limit_{};
    std::uint64_t total_{};
    std::size_t used_{};
    bool sealed_{};
};

inline constexpr std::size_t kWindow = 32768U;

// These helpers only consume the original immutable view. Every span is
// separately checked even though the same-view chunk_plan already proved it.
inline View same_view_window(View archive, const Chunk& chunk) {
    require(!chunk.compressed, "actual classic compressed chunk held");
    require(chunk.logical != 0U && chunk.logical <= kWindow && chunk.stored.size == chunk.logical,
            "classic stored chunk extent");
    require(chunk.stored.offset <= archive.size() && chunk.stored.size <= archive.size() - chunk.stored.offset,
            "classic stored chunk range");
    return archive.subspan(static_cast<std::size_t>(chunk.stored.offset), static_cast<std::size_t>(chunk.stored.size));
}

}  // namespace stored_lookup_detail

// Explicit smaller independent research verification work budget; not a new
// product/format constraint. Existing ingress limits remain exact.
struct StoredVerifyBudget {
    std::uint64_t logical_bytes{UINT64_C(1073741824)};
    std::uint64_t windows{65536U};
    std::uint64_t resources{65536U};
};

struct StoredVerifyCounts {
    std::uint64_t raw_resources{};
    std::uint64_t stored_chunk_resources{};
    std::uint64_t raw_windows{};
    std::uint64_t stored_chunks{};
    std::uint64_t streamed_logical_bytes{};
    std::uint64_t verified_logical_bytes{};
    std::uint64_t verified_resources{};
    std::uint64_t max_window{};
    friend bool operator==(const StoredVerifyCounts&, const StoredVerifyCounts&) = default;
};

enum class StoredVerifyPhase { begin, window_hashed, resource_verified };

struct StoredVerifyProgress {
    StoredVerifyPhase phase{};
    std::size_t entry_index{};  // Zero-based lookup entry, begin is 0.
    StoredVerifyCounts counts{};
};

struct StoredVerifyObserver {
    using Callback = void (*)(void*, StoredVerifyProgress);
    Callback callback{};
    void* context{};
};

struct StoredVerifyReport {
    Summary summary;
    StoredVerifyCounts counts;
};

namespace stored_lookup_detail {

inline void add_bounded(std::uint64_t& total, std::uint64_t amount, std::uint64_t limit, const char* reason) {
    require(total <= limit && amount <= limit - total, reason);
    total += amount;
}

inline void notify(const StoredVerifyObserver& observer, StoredVerifyPhase phase, std::size_t index,
                   const StoredVerifyCounts& counts) {
    if (observer.callback != nullptr) {
        // The observer receives only a value snapshot, not an input/output
        // span or partially verified data. It may synchronously cancel.
        observer.callback(observer.context, {phase, index, counts});
    }
}

struct Preflight {
    std::uint64_t logical_bytes{};
    std::uint64_t windows{};
    std::uint64_t resources{};
};

inline Preflight preflight(View archive, const Summary& same_view_summary, const Limits& ingress,
                           const StoredVerifyBudget& budget) {
    constexpr StoredVerifyBudget hard{};
    require(budget.logical_bytes <= hard.logical_bytes && budget.windows <= hard.windows &&
                budget.resources <= hard.resources,
            "classic stored verifier hard budget");
    Preflight expected{};
    // Refuse the WHOLE selected slate, including a late compressed resource,
    // before digest processing or observer invocation. No detached caller
    // summary can reach the public verifier.
    for (const auto& entry : same_view_summary.entries) {
        const auto& resource = entry.resource;
        add_bounded(expected.resources, 1U, budget.resources, "classic stored resource budget");
        add_bounded(expected.logical_bytes, resource.logical, budget.logical_bytes, "classic stored logical budget");
        if ((resource.flags & 4U) != 0U) {
            const auto plan =
                chunk_plan(archive, resource, same_view_summary.codec, same_view_summary.logical_chunk, ingress);
            add_bounded(expected.windows, static_cast<std::uint64_t>(plan.size()), budget.windows,
                        "classic stored window budget");
            for (const auto& chunk : plan) {
                (void)same_view_window(archive, chunk);
            }
        } else {
            const auto payload = extent(archive, resource);
            require(payload.size() == resource.logical, "classic raw resource extent");
            const auto windows = 1U + (resource.logical - 1U) / kWindow;
            add_bounded(expected.windows, windows, budget.windows, "classic stored window budget");
        }
    }
    return expected;
}

inline void hash_window(LegacyDigest& digest, View window, bool chunked, StoredVerifyCounts& counts,
                        const StoredVerifyBudget& budget, const StoredVerifyObserver& observer,
                        std::size_t entry_index) {
    require(!window.empty() && window.size() <= kWindow, "classic verifier window extent");
    auto& kind = chunked ? counts.stored_chunks : counts.raw_windows;
    const auto total_windows = counts.stored_chunks + counts.raw_windows;
    require(total_windows < budget.windows, "classic stored window budget");
    require(counts.streamed_logical_bytes <= budget.logical_bytes &&
                window.size() <= budget.logical_bytes - counts.streamed_logical_bytes,
            "classic stored logical budget");
    digest.update(window);
    ++kind;
    counts.streamed_logical_bytes += static_cast<std::uint64_t>(window.size());
    counts.max_window = (std::max)(counts.max_window, static_cast<std::uint64_t>(window.size()));
    notify(observer, StoredVerifyPhase::window_hashed, entry_index, counts);
}

}  // namespace stored_lookup_detail

// Scope: same-view lookup entries, raw resources or classic compressed-resource
// directories whose every chunk is actually stored. The caller owns an
// immutable source for the synchronous operation; no hostile concurrent-write
// claim. Unsupported true compressed chunks are held before any payload digest
// or observer invocation. The lookup/XML directories and header have only the
// prior structural checks, not a digest or authentication claim. The boot
// metadata alias is structurally checked by parse(), its lookup resource is
// digested once, and it is not charged twice. Integrity-bearing archives are
// still held by ingress; signatures, metadata interpretation and publication
// are outside scope. No external decoder and no data sink in this profile.
inline StoredVerifyReport verify_classic_stored_lookup(View archive, const Limits& ingress = {},
                                                       const StoredVerifyBudget& budget = {},
                                                       const StoredVerifyObserver& observer = {}) {
    using namespace stored_lookup_detail;
    require(observer.callback != nullptr || observer.context == nullptr, "classic stored observer context");
    auto summary = parse(archive, ingress);
    const auto expected = preflight(archive, summary, ingress, budget);
    StoredVerifyCounts counts{};
    notify(observer, StoredVerifyPhase::begin, 0U, counts);
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        const auto& entry = summary.entries[i];
        const auto& resource = entry.resource;
        LegacyDigest digest(resource.logical);
        const auto before = counts.streamed_logical_bytes;
        const bool chunked = (resource.flags & 4U) != 0U;
        if (chunked) {
            const auto plan = chunk_plan(archive, resource, summary.codec, summary.logical_chunk, ingress);
            for (const auto& chunk : plan) {
                hash_window(digest, same_view_window(archive, chunk), true, counts, budget, observer, i);
            }
        } else {
            auto payload = extent(archive, resource);
            require(payload.size() == resource.logical, "classic raw resource extent");
            while (!payload.empty()) {
                const auto take = (std::min)(payload.size(), kWindow);
                hash_window(digest, payload.first(take), false, counts, budget, observer, i);
                payload = payload.subspan(take);
            }
        }
        require(counts.streamed_logical_bytes >= before && counts.streamed_logical_bytes - before == resource.logical,
                "classic resource logical terminal");
        require(digest.finish() == entry.hash, "legacy WIM resource digest mismatch");
        // No resource is reported verified until its complete digest matches.
        require(counts.verified_resources < budget.resources && counts.verified_logical_bytes <= budget.logical_bytes &&
                    resource.logical <= budget.logical_bytes - counts.verified_logical_bytes,
                "classic stored verified budget");
        ++counts.verified_resources;
        counts.verified_logical_bytes += resource.logical;
        if (chunked) {
            ++counts.stored_chunk_resources;
        } else {
            ++counts.raw_resources;
        }
        notify(observer, StoredVerifyPhase::resource_verified, i, counts);
    }
    require(counts.verified_resources == expected.resources &&
                counts.raw_resources + counts.stored_chunk_resources == expected.resources &&
                counts.streamed_logical_bytes == expected.logical_bytes &&
                counts.verified_logical_bytes == expected.logical_bytes &&
                counts.raw_windows + counts.stored_chunks == expected.windows,
            "classic stored verifier terminal");
    return {std::move(summary), counts};
}

}  // namespace flitz::research::wim

#pragma once
// Original bounded product-shaped packed price planner, private V1 research.
// Uses the existing native v16 index constants and exact CPU descriptor types.
// No source I/O, codec/body invocation, format change, or default selection.
#include "core/archive_block_version.hpp"
#include "core/archive_index.hpp"
#include "core/sparse_pattern_block.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace flitzzip::packed_cold_plan {
inline constexpr std::size_t max_members = 24U;
inline constexpr std::uint64_t max_group_bytes = 65536U;
inline constexpr std::uint64_t max_source_bytes = kMaxPackedGroupBytes;
inline constexpr std::size_t max_rows = 66U;
inline constexpr std::uint64_t max_index_bytes =
    kArchiveIndexHeaderBytes +
    max_members * (kArchiveEntryFixedBytes + kMaxArchivePathBytes + kArchiveBlockDescriptorBytes);
inline constexpr std::uint64_t max_prefix_bytes = max_members * kMaxEncodedBlockVersionPrefixBytes;
inline constexpr std::uint64_t max_complete_bytes = max_index_bytes + kFlitzZipFooterBytes + max_source_bytes;
inline constexpr std::uint64_t max_one_cold =
    max_index_bytes + kFlitzZipFooterBytes + max_prefix_bytes + max_group_bytes;
inline constexpr std::uint64_t max_total_cold = max_members * max_one_cold;
inline constexpr std::uint64_t max_nodes = 8146016U;
inline constexpr std::uint64_t max_leaves = 3919944U;
static_assert(kArchiveIndexHeaderBytes == 12U && kArchiveEntryFixedBytes == 35U &&
              kArchiveBlockDescriptorBytes == 18U && kPackedLeaderMetadataBytes == 8U &&
              kPackedFollowerMetadataBytes == 4U && kFlitzZipFooterBytes == 24U && kFlitzZipPackedVersion == 16U &&
              kFlitzZipVersion == 3U);
static_assert(max_source_bytes == 1048576U && max_index_bytes == 787716U);

enum class Fault : std::uint8_t {
    member_count,
    role_extent,
    source_extent,
    path_extent,
    row_count,
    row_order,
    row_class,
    descriptor,
    version,
    prefix,
    limits,
    arithmetic,
    cancelled,
    internal
};
inline void require(bool good, Fault why) {
    if (!good) {
        throw why;
    }
}
enum class RowClass : std::uint8_t {
    extent,
    amplification,
    no_cpu_singleton,
    no_group_cpu,
    not_strict_payload,
    below_legacy_margin,
    offered,
    unassessed
};
struct Receipt {
    BlockDescriptor block{};
    // Exact independently validated existing encoded-header version from the
    // producer. No body is borrowed or parsed by this reported-price planner.
    std::uint32_t minimum_version{};
};
struct Member {
    std::uint32_t path_bytes{};
    Receipt singleton{};
};
struct Row {
    std::size_t start{}, count{};
    RowClass state{};
    std::optional<Receipt> observed;
};
struct Limits {
    std::uint64_t nodes = max_nodes;
    std::uint64_t leaves = max_leaves;
};
struct Stop {
    const std::atomic_bool* flag = nullptr;
    // Borrowed synchronous callback; no ownership survives selection.
    const ProgressCheckpoint* progress = nullptr;
};
struct Path {
    std::array<std::uint8_t, max_members> sizes{};
    std::size_t count{};
    bool operator==(const Path&) const = default;
};
struct Cost {
    Path path{};
    std::uint64_t payload{}, index{}, prefixes{}, complete{}, cold{}, cold_max{}, decoded{};
    std::size_t packed_groups{};
    std::uint32_t wire_version{};
    bool operator==(const Cost&) const = default;
};
struct Budget {
    std::uint64_t cold{}, cold_max{}, decoded{};
    bool operator==(const Budget&) const = default;
};
enum class Status : std::uint8_t { assessed, input_unassessed, work_unassessed };
struct Profile {
    Status status = Status::assessed;
    Budget limits{};
    Cost choice{};
    bool selected{};
};
struct Work {
    std::uint64_t nodes{}, leaves{};
    std::size_t rows{}, offers{}, held_rows{};
};
struct Result {
    Cost U{};
    std::array<Profile, 3U> profiles{};
    Work work{};
};

namespace detail {
[[nodiscard]] inline std::uint64_t add(std::uint64_t a, std::uint64_t b) {
    require(b <= std::numeric_limits<std::uint64_t>::max() - a, Fault::arithmetic);
    return a + b;
}
[[nodiscard]] inline std::uint64_t mul(std::uint64_t a, std::uint64_t b) {
    require(a == 0U || b <= std::numeric_limits<std::uint64_t>::max() / a, Fault::arithmetic);
    return a * b;
}
inline void cancelled(const Stop& stop) {
    require(stop.flag == nullptr || !stop.flag->load(std::memory_order_relaxed), Fault::cancelled);
}
inline void observe(const Stop& stop) {
    cancelled(stop);
    if (stop.progress != nullptr && *stop.progress) {
        (*stop.progress)();
    }
    cancelled(stop);
}
// Exact current forced-CPU encoder's one-block kind set. This is a
// prospective narrow writer receipt scope, not a legacy decoder whitelist.
[[nodiscard]] inline bool allowed_kind(BlockKind kind) noexcept {
    switch (kind) {
    case BlockKind::Raw:
    case BlockKind::Fill:
    case BlockKind::Pattern:
    case BlockKind::GpuSparsePattern:
    case BlockKind::Deflate:
    case BlockKind::CpuZstd:
    case BlockKind::CpuStructured:
    case BlockKind::CpuLzma2:
    case BlockKind::CpuPpmd:
        return true;
    default:
        return false;
    }
}
[[nodiscard]] inline std::uint64_t validate_receipt(const Receipt& r, std::uint64_t logical) {
    const auto& b = r.block;
    require(logical >= 1U && logical <= max_group_bytes && b.uncompressed_len == logical && b.encoded_offset == 0U &&
                allowed_kind(b.kind),
            Fault::descriptor);
    if (b.kind == BlockKind::Fill) {
        require(b.encoded_len == 0U, Fault::descriptor);
    } else {
        require(b.fill_value == 0U, Fault::descriptor);
        if (b.kind == BlockKind::Raw) {
            require(b.encoded_len == logical, Fault::descriptor);
        } else {
            require(b.encoded_len > 0U && b.encoded_len < logical, Fault::descriptor);
        }
    }
    // Preserve the actual current CPU producer's cheap short motif and
    // Deflate/Zstd split; no broad new block-family admission.
    if (b.kind == BlockKind::Pattern) {
        require(b.encoded_len >= 2U && b.encoded_len <= kLegacyGpuPatternBytes, Fault::descriptor);
    } else if (b.kind == BlockKind::GpuSparsePattern) {
        require(b.encoded_len >= kSparsePatternHeaderBytes + 2U + kSparsePatternPatchBytes, Fault::descriptor);
    } else if (b.kind == BlockKind::Deflate) {
        require(logical < kMinArchiveBlockBytes, Fault::descriptor);
    } else if (is_cpu_compressed_kind(b.kind)) {
        require(logical >= kMinArchiveBlockBytes, Fault::descriptor);
    }
    // Reuse existing codec outer descriptor checks; no codec body or
    // supplier call. Actual fixed-header bytes remain producer authority.
    try {
        if (b.kind == BlockKind::CpuStructured) {
            structured::validate_compact_descriptor(b);
        } else if (b.kind == BlockKind::CpuLzma2) {
            validate_native_lzma2_descriptor(b);
        } else if (b.kind == BlockKind::CpuPpmd) {
            validate_native_ppmd_descriptor(b);
        }
    } catch (const ArchiveError&) {
        throw Fault::descriptor;
    }
    const auto base = minimum_archive_version_for_block(b);
    if (b.kind == BlockKind::CpuStructured) {
        require(r.minimum_version == base || r.minimum_version == structured::kLag16MinimumVersion, Fault::version);
        if (r.minimum_version == structured::kLag16MinimumVersion) {
            require(b.encoded_len > structured::kLag16PrefixBytes, Fault::prefix);
        }
    } else {
        require(base != 0U && r.minimum_version == base, Fault::version);
    }
    const auto prefix = encoded_block_version_prefix_bytes(b.kind);
    require(prefix <= b.encoded_len && prefix <= kMaxEncodedBlockVersionPrefixBytes, Fault::prefix);
    return prefix;
}

struct Edge {
    bool offered{};
    std::uint64_t logical{}, stored{}, index{}, prefix{};
    std::uint32_t version{};
};
using Grid = std::array<std::array<Edge, 5U>, max_members>;
struct Prepared {
    Grid edge{};
    std::size_t count{}, rows{}, offers{}, held_rows{};
    std::uint64_t logical{}, common_index{};
};
[[nodiscard]] inline std::uint64_t packed_fields(std::size_t k) {
    require(k >= 2U && k <= 4U, Fault::internal);
    return add(kArchiveBlockDescriptorBytes + kPackedLeaderMetadataBytes, mul(k - 1U, kPackedFollowerMetadataBytes));
}
[[nodiscard]] inline std::size_t expected_rows(std::size_t n) {
    require(n >= 1U && n <= max_members, Fault::member_count);
    std::size_t out = 0U;
    for (std::size_t i = 0U; i < n; ++i) {
        for (std::size_t k = 2U; k <= 4U && k <= n - i; ++k) {
            ++out;
        }
    }
    require(out <= max_rows, Fault::internal);
    return out;
}
[[nodiscard]] inline Prepared prepare(std::span<const Member> members, std::span<const Row> rows, const Stop& stop) {
    observe(stop);
    const auto n = members.size();
    require(n >= 1U && n <= max_members, Fault::member_count);
    Prepared p{};
    p.count = n;
    p.common_index = kArchiveIndexHeaderBytes;
    for (std::size_t i = 0U; i < n; ++i) {
        cancelled(stop);
        const auto& m = members[i];
        const auto logical = m.singleton.block.uncompressed_len;
        require(logical >= 1U && logical <= max_group_bytes, Fault::role_extent);
        require(logical <= max_source_bytes - p.logical, Fault::source_extent);
        p.logical += logical;
        require(m.path_bytes > 0U && m.path_bytes <= kMaxArchivePathBytes, Fault::path_extent);
        p.common_index = add(p.common_index, add(kArchiveEntryFixedBytes, m.path_bytes));
        const auto prefix = validate_receipt(m.singleton, logical);
        p.edge[i][1U] = {true,
                         logical,
                         m.singleton.block.encoded_len,
                         kArchiveBlockDescriptorBytes,
                         prefix,
                         m.singleton.minimum_version};
    }
    const auto want = expected_rows(n);
    require(rows.size() == want, Fault::row_count);
    for (std::size_t start = 0U; start < n; ++start) {
        std::uint64_t logical = 0U, smallest = max_group_bytes, independent = 0U;
        bool cpu = false;
        for (std::size_t k = 1U; k <= 4U && k <= n - start; ++k) {
            cancelled(stop);
            const auto idx = start + k - 1U;
            const auto& m = members[idx].singleton.block;
            logical = add(logical, m.uncompressed_len);
            smallest = std::min(smallest, static_cast<std::uint64_t>(m.uncompressed_len));
            independent = add(independent, m.encoded_len);
            cpu = cpu || is_cpu_compressed_kind(m.kind);
            if (k == 1U) {
                continue;
            }
            require(p.rows < want, Fault::row_count);
            const auto& row = rows[p.rows++];
            require(row.start == start && row.count == k, Fault::row_order);
            if (logical > max_group_bytes) {
                require(row.state == RowClass::extent && !row.observed, Fault::row_class);
                continue;
            }
            if (logical > mul(4U, smallest)) {
                require(row.state == RowClass::amplification && !row.observed, Fault::row_class);
                continue;
            }
            if (!cpu) {
                require(row.state == RowClass::no_cpu_singleton && !row.observed, Fault::row_class);
                continue;
            }
            if (row.state == RowClass::unassessed) {
                require(!row.observed, Fault::row_class);
                ++p.held_rows;
                continue;
            }
            require(row.observed.has_value(), Fault::row_class);
            const auto& receipt = *row.observed;
            const auto prefix = validate_receipt(receipt, logical);
            const auto stored = receipt.block.encoded_len;
            RowClass expected = RowClass::offered;
            if (!is_cpu_compressed_kind(receipt.block.kind)) {
                expected = RowClass::no_group_cpu;
            } else if (stored >= independent) {
                expected = RowClass::not_strict_payload;
            } else if (mul(100U, add(stored, packed_fields(k))) >
                       mul(97U, add(independent, mul(k, kArchiveBlockDescriptorBytes)))) {
                expected = RowClass::below_legacy_margin;
            }
            require(row.state == expected, Fault::row_class);
            if (expected == RowClass::offered) {
                ++p.offers;
                p.edge[start][k] = {true, logical, stored, packed_fields(k), prefix, receipt.minimum_version};
            }
        }
    }
    require(p.rows == want && p.offers <= max_rows && p.held_rows <= max_rows && p.common_index <= max_index_bytes,
            Fault::internal);
    observe(stop);
    return p;
}

struct Partial {
    Path path{};
    std::uint64_t payload{}, index{}, prefixes{}, weighted{}, max_stored{}, decoded{};
    std::size_t packed{};
    std::uint32_t version = kFlitzZipVersion;
};
[[nodiscard]] inline Partial append(Partial a, const Edge& edge, std::size_t k) {
    require(edge.offered && a.path.count < max_members && k >= 1U && k <= 4U, Fault::internal);
    a.path.sizes[a.path.count++] = static_cast<std::uint8_t>(k);
    a.payload = add(a.payload, edge.stored);
    a.index = add(a.index, edge.index);
    a.prefixes = add(a.prefixes, edge.prefix);
    a.weighted = add(a.weighted, mul(k, edge.stored));
    a.max_stored = std::max(a.max_stored, edge.stored);
    a.decoded = std::max(a.decoded, edge.logical);
    a.version = std::max(a.version, edge.version);
    if (k > 1U) {
        ++a.packed;
        a.version = std::max(a.version, kFlitzZipPackedVersion);
    }
    return a;
}
[[nodiscard]] inline Cost finish(const Prepared& p, const Partial& a) {
    require(a.path.count >= 1U && a.path.count <= p.count && a.payload <= p.logical && a.prefixes <= max_prefix_bytes &&
                a.decoded >= 1U && a.decoded <= max_group_bytes,
            Fault::internal);
    const auto index = add(p.common_index, a.index);
    const auto metadata = add(index, kFlitzZipFooterBytes);
    const auto admitted = add(metadata, a.prefixes);
    const auto complete = add(metadata, a.payload);
    const auto cold = add(mul(p.count, admitted), a.weighted);
    const auto cold_max = add(admitted, a.max_stored);
    require(index <= max_index_bytes && complete <= max_complete_bytes && cold <= max_total_cold &&
                cold_max <= max_one_cold && a.version <= kFlitzZipPackedVersion,
            Fault::arithmetic);
    return {a.path, a.payload, index, a.prefixes, complete, cold, cold_max, a.decoded, a.packed, a.version};
}
[[nodiscard]] inline Budget budget(const Cost& U, std::size_t n, std::size_t profile) {
    constexpr std::array<std::uint64_t, 3U> num{1U, 5U, 3U}, den{1U, 4U, 2U};
    require(profile < num.size() && n >= 1U && n <= max_members, Fault::internal);
    return {std::min(mul(n, max_one_cold), mul(num[profile], U.cold) / den[profile]),
            std::min(max_one_cold, mul(num[profile], U.cold_max) / den[profile]),
            std::min(max_group_bytes, mul(num[profile], U.decoded) / den[profile])};
}
[[nodiscard]] inline bool fit(const Cost& c, const Budget& b) noexcept {
    return c.cold <= b.cold && c.cold_max <= b.cold_max && c.decoded <= b.decoded;
}
}  // namespace detail

// Pure reported-price selection. Caller supplies complete exact producer
// receipts in stable manifest order. No source body or output is returned.
// All three budgets use the same exact independent U. Any incomplete price
// row or exhausted traversal retains U for every profile, never a partial
// winner. Caller cancellation is terminal, not a successful fallback.
[[nodiscard]] inline Result select(std::span<const Member> members, std::span<const Row> rows, const Limits& caps = {},
                                   const Stop& stop = {}) {
    require(caps.nodes >= 1U && caps.nodes <= max_nodes && caps.leaves >= 1U && caps.leaves <= max_leaves,
            Fault::limits);
    const auto p = detail::prepare(members, rows, stop);
    detail::Partial independent{};
    for (std::size_t i = 0U; i < p.count; ++i) {
        independent = detail::append(independent, p.edge[i][1U], 1U);
    }
    Result result{};
    result.U = detail::finish(p, independent);
    result.work.rows = p.rows;
    result.work.offers = p.offers;
    result.work.held_rows = p.held_rows;
    for (std::size_t i = 0U; i < result.profiles.size(); ++i) {
        auto& profile = result.profiles[i];
        profile.limits = detail::budget(result.U, p.count, i);
        profile.choice = result.U;
        require(detail::fit(result.U, profile.limits), Fault::internal);
    }
    if (p.held_rows != 0U) {
        for (auto& profile : result.profiles) {
            profile.status = Status::input_unassessed;
        }
        detail::observe(stop);
        return result;
    }
    bool exhausted = false;
    const auto walk = [&](auto&& recurse, std::size_t at, const detail::Partial& state) -> void {
        detail::cancelled(stop);
        if (result.work.nodes == caps.nodes) {
            exhausted = true;
            return;
        }
        ++result.work.nodes;
        if ((result.work.nodes & 255U) == 1U) {
            detail::observe(stop);
        }
        if (at == p.count) {
            if (result.work.leaves == caps.leaves) {
                exhausted = true;
                return;
            }
            ++result.work.leaves;
            const auto c = detail::finish(p, state);
            for (auto& profile : result.profiles) {
                // DFS ascending group cardinalities gives lexicographic
                // order, so equal strict candidate prices retain first.
                if (detail::fit(c, profile.limits) && c.complete < profile.choice.complete) {
                    profile.choice = c;
                    profile.selected = true;
                }
            }
            return;
        }
        require(at < p.count, Fault::internal);
        for (std::size_t k = 1U; k <= 4U && k <= p.count - at; ++k) {
            if (p.edge[at][k].offered) {
                const auto next = detail::append(state, p.edge[at][k], k);
                recurse(recurse, at + k, next);
                if (exhausted) {
                    return;
                }
            }
        }
    };
    walk(walk, 0U, detail::Partial{});
    if (exhausted) {
        for (auto& profile : result.profiles) {
            profile.status = Status::work_unassessed;
            profile.choice = result.U;
            profile.selected = false;
        }
    } else {
        require(result.work.leaves > 0U, Fault::internal);
    }
    detail::observe(stop);
    return result;
}
}  // namespace flitzzip::packed_cold_plan

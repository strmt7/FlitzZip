#pragma once

#include "wim_classic_resource_stream.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <type_traits>
#include <vector>

// Original private bounded ReadAt route for the existing strict classic
// WIM structural directory profile. The maintained contiguous parse(View)
// remains unchanged and is the independent compatibility comparator.
// No metadata/payload decoding, extraction, authentication, default, provider
// replacement or wider WIM/ESD profile is implied.
namespace flitz::research::wim {
inline constexpr std::size_t kClassicHeaderBytes = 208U;
inline constexpr std::size_t kClassicLookupRowBytes = 50U;
inline constexpr std::size_t kClassicLookupRowsPerWindow = kLegacyStreamWindow / kClassicLookupRowBytes;
static_assert(kClassicLookupRowsPerWindow == 1310U);

struct ClassicDirectoryScratch {
    std::array<Byte, kClassicHeaderBytes> header{};
    std::array<Byte, kClassicLookupRowsPerWindow * kClassicLookupRowBytes> lookup{};
};

namespace classic_directory_detail {
inline void extent_admission(std::uint64_t source_extent, const Resource& r) {
    require(r.stored.offset >= kClassicHeaderBytes && r.stored.offset <= source_extent &&
                r.stored.size <= source_extent - r.stored.offset,
            "resource extent");
    require(r.stored.size != 0U && r.logical != 0U, "empty resource");
}

inline Summary header_admission(View header, const Limits& limits) {
    require(header.size() == kClassicHeaderBytes, "short header");
    constexpr std::array<Byte, 8U> signature{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    require(std::ranges::equal(header.first(signature.size()), signature), "signature");
    require(get(header, 8U, 4U) == kClassicHeaderBytes && get(header, 12U, 4U) == 0x10d00U, "classic header profile");
    constexpr std::uint64_t allowed_common = 0x04U | 0x80U;
    constexpr std::uint64_t xpress_flag = 0x20000U;
    constexpr std::uint64_t lzx_flag = 0x40000U;
    constexpr auto compression_flags = xpress_flag | lzx_flag;
    const auto flags = get(header, 16U, 4U);
    require((flags & ~(allowed_common | 2U | compression_flags)) == 0U, "unsupported header flags");

    Summary summary{};
    std::ranges::copy(header.subspan(24U, summary.archive_guid.size()), summary.archive_guid.begin());
    require(std::ranges::all_of(header.subspan(148U), [](Byte b) { return b == 0U; }), "reserved header bytes held");
    summary.logical_chunk = static_cast<std::uint32_t>(get(header, 20U, 4U));
    const auto compression = flags & compression_flags;
    if ((flags & 2U) != 0U) {
        require(compression == xpress_flag || compression == lzx_flag, "ambiguous compression");
        require(summary.logical_chunk == kClassicStreamChunk, "unsupported chunk size");
        summary.codec = compression == xpress_flag ? Codec::xpress : Codec::lzx;
    } else {
        require(compression == 0U && summary.logical_chunk == 0U, "raw compression flags");
    }
    require(get(header, 40U, 2U) == 1U && get(header, 42U, 2U) == 1U, "split WIM held");
    summary.image_count = static_cast<std::uint32_t>(get(header, 44U, 4U));
    require(summary.image_count != 0U && summary.image_count <= limits.entries, "image count limit");
    summary.lookup = descriptor(header, 48U);
    summary.xml = descriptor(header, 72U);
    summary.boot = descriptor(header, 96U);
    summary.boot_index = static_cast<std::uint32_t>(get(header, 120U, 4U));
    require(absent(descriptor(header, 124U)), "integrity table held");
    require(summary.lookup.flags == 2U && summary.xml.flags == 2U, "compressed or unknown directory resource held");
    return summary;
}

inline Entry lookup_row(View row) {
    require(row.size() == kClassicLookupRowBytes, "lookup record extent");
    Entry entry{.resource = descriptor(row, 0U),
                .part = static_cast<std::uint16_t>(get(row, 24U, 2U)),
                .refs = static_cast<std::uint32_t>(get(row, 26U, 4U)),
                .hash = {}};
    std::ranges::copy(row.subspan(30U, entry.hash.size()), entry.hash.begin());
    require(entry.part == 1U && entry.refs != 0U, "lookup part or references");
    require(std::ranges::any_of(entry.hash, [](Byte b) { return b != 0U; }), "zero lookup hash");
    return entry;
}

template <class ExactRead, class Checkpoint>
void validate_geometry(std::uint64_t source_extent, const Resource& resource, const Summary& header,
                       ClassicResourceScratch& work, ExactRead& read, Checkpoint& checkpoint, const Limits& limits) {
    require((resource.flags & static_cast<Byte>(~6U)) == 0U, "unsupported resource flags");
    require(resource.logical <= limits.logical_resource, "logical resource limit");
    extent_admission(source_extent, resource);
    if ((resource.flags & 4U) == 0U) {
        require(resource.stored.size == resource.logical, "raw extent mismatch");
        return;
    }
    const auto plan = classic_stream_detail::geometry(resource, header.codec, header.logical_chunk, limits);
    // Inspect is geometry only, as in the maintained contiguous comparator.
    // The later complete resource verifier has its separate second exact
    // table pass and decoded resource digest before a successful receipt.
    classic_stream_detail::offset_pass(resource, plan, work, read, checkpoint, false);
    classic_stream_detail::visit_geometry(resource, plan, work, [](Chunk) {});
}
}  // namespace classic_directory_detail

// Trusted callback contract: exact immutable same-held source and extent,
// synchronous valid ReadAt writes only into its provided span, checkpoint
// may throw and cannot mutate live source/scratch, pin callback independently
// corroborates the same held source identity. The two caller scratch objects
// must be distinct live storage. The resource workspace is reused later by
// the independent complete-resource verifier, not retained here.
// Entry/range/hash counts are bounded by the old hard profile. There is no
// claim about allocator capacity overhead, physical memory or all semantics
// of a maliciously supplied external pointer or callback.
template <class Reader, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] Summary parse_classic_directory_read_at(std::uint64_t source_extent, ClassicDirectoryScratch& work,
                                                      ClassicResourceScratch& geometry_work, Reader&& reader,
                                                      Checkpoint&& checkpoint, PinCheck&& still_pinned,
                                                      Limits limits = {}) {
    using namespace classic_directory_detail;
    check_limits(limits);
    require(source_extent >= kClassicHeaderBytes, "short header");
    const auto less = std::less<const void*>{};
    const auto dir = std::as_bytes(std::span(&work, 1U));
    const auto geo = std::as_bytes(std::span(&geometry_work, 1U));
    require(!less(dir.data(), geo.data() + geo.size()) || !less(geo.data(), dir.data() + dir.size()),
            "classic directory scratch overlap");
    const auto pin = [&]() { require(std::invoke(still_pinned), "classic directory source continuity"); };
    const auto checked_checkpoint = [&]() {
        pin();
        std::invoke(checkpoint);
        pin();
    };
    const auto exact_read = [&](std::uint64_t offset, std::span<Byte> bytes) {
        require(offset <= source_extent && bytes.size() <= source_extent - offset, "classic directory read extent");
        pin();
        const auto count = std::invoke(reader, offset, bytes);
        pin();
        require(count == bytes.size(), "classic directory read count");
    };
    pin();
    checked_checkpoint();
    exact_read(0U, std::span(work.header));
    auto result = header_admission(View(work.header), limits);
    validate_geometry(source_extent, result.lookup, result, geometry_work, exact_read, checked_checkpoint, limits);
    validate_geometry(source_extent, result.xml, result, geometry_work, exact_read, checked_checkpoint, limits);
    require(result.lookup.stored.size % kClassicLookupRowBytes == 0U, "lookup record extent");
    const auto count64 = result.lookup.stored.size / kClassicLookupRowBytes;
    require(count64 >= result.image_count && count64 <= limits.entries, "lookup count limit");
    const auto count = static_cast<std::size_t>(count64);
    result.entries.reserve(count);
    std::vector<Range> ranges;
    ranges.reserve(count + 2U);
    ranges.push_back(result.lookup.stored);
    ranges.push_back(result.xml.stored);
    std::set<Hash> data_hashes;
    require(result.lookup.logical <= limits.logical_total &&
                result.xml.logical <= limits.logical_total - result.lookup.logical,
            "logical total limit");
    std::uint64_t logical_total = result.lookup.logical + result.xml.logical;
    std::uint64_t total_chunks = 0U;
    std::size_t metadata_count = 0U;
    bool boot_found = false;

    for (std::size_t start = 0U; start < count;) {
        const auto rows = std::min(count - start, kClassicLookupRowsPerWindow);
        const auto input = std::span(work.lookup).first(rows * kClassicLookupRowBytes);
        checked_checkpoint();
        exact_read(result.lookup.stored.offset + static_cast<std::uint64_t>(start) * kClassicLookupRowBytes, input);
        for (std::size_t row = 0U; row < rows; ++row) {
            // The separate geometry workspace may be reused while this row
            // window stays live; no callback may alter the lookup window.
            auto entry = lookup_row(View(input).subspan(row * kClassicLookupRowBytes, kClassicLookupRowBytes));
            if ((entry.resource.flags & 4U) != 0U) {
                require(entry.resource.logical != 0U && result.logical_chunk != 0U, "compressed resource geometry");
                const auto planned = UINT64_C(1) + (entry.resource.logical - 1U) / result.logical_chunk;
                require(total_chunks <= limits.total_chunks && planned <= limits.total_chunks - total_chunks,
                        "aggregate chunk count limit");
                total_chunks += planned;
            }
            validate_geometry(source_extent, entry.resource, result, geometry_work, exact_read, checked_checkpoint,
                              limits);
            require(logical_total <= limits.logical_total &&
                        entry.resource.logical <= limits.logical_total - logical_total,
                    "logical total limit");
            logical_total += entry.resource.logical;
            if ((entry.resource.flags & 2U) != 0U) {
                ++metadata_count;
                if (metadata_count == result.boot_index && entry.resource == result.boot)
                    boot_found = true;
            } else {
                require(data_hashes.insert(entry.hash).second, "duplicate data hash");
            }
            ranges.push_back(entry.resource.stored);
            result.entries.push_back(entry);
        }
        start += rows;
    }
    require(metadata_count == result.image_count, "metadata count mismatch");
    if (result.boot_index == 0U)
        require(absent(result.boot), "unexpected boot descriptor");
    else
        require(result.boot_index <= result.image_count && boot_found, "boot descriptor mismatch");
    std::ranges::sort(ranges, {}, &Range::offset);
    for (std::size_t i = 1U; i < ranges.size(); ++i)
        require(ranges[i - 1U].size <= ranges[i].offset - ranges[i - 1U].offset, "overlapping stored ranges");
    checked_checkpoint();
    pin();
    return result;
}
}  // namespace flitz::research::wim

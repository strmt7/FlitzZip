#pragma once

#include "wim/classic/wim_legacy_sha1_stream.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <type_traits>

// Original private integrity-table coverage research. Only the explicit
// synthetic chunk/descriptor/tail hypotheses below are admitted. Microsoft
// WIM 1.1 states the covered physical range and legacy SHA-1 fields; this
// observer does not infer a publisher's exact chunk or partial-tail convention.
// No complete archive validation, lookup/XML content proof, extraction,
// authenticity, stock-provider, runtime rights, or default-route change.
namespace flitz::research::wim {
inline constexpr std::uint64_t kIntegritySourceCap = 33554432U;
inline constexpr std::size_t kIntegrityHeaderBytes = 208U;
inline constexpr std::size_t kIntegrityPrefixBytes = 12U;
inline constexpr std::size_t kIntegrityDigestBytes = 20U;
inline constexpr std::size_t kIntegrityRowsCap = 4U;
inline constexpr std::size_t kIntegrityTableCap = kIntegrityPrefixBytes + kIntegrityRowsCap * kIntegrityDigestBytes;
inline constexpr std::uint64_t kIntegrityLookupRowsCap = 16384U;
static_assert(kIntegrityTableCap == 92U);

enum class SyntheticIntegrityChunk { decimal_10m, binary_10m };
enum class SyntheticIntegrityDescriptor { raw_zero, raw_metadata };
enum class SyntheticIntegrityTail { full_only, actual_tail, zero_pad_tail };
struct SyntheticIntegrityProfile {
    SyntheticIntegrityChunk chunk{};
    SyntheticIntegrityDescriptor descriptor{};
    SyntheticIntegrityTail tail{};
};
struct IntegrityCoverageReceipt {
    std::uint64_t source_extent{};
    std::uint64_t covered_bytes{};
    std::uint64_t lookup_rows{};
    std::uint64_t declared_chunk{};
    std::uint64_t hash_rows{};
    std::uint64_t coverage_reads{};
    std::uint64_t padding_bytes{};
    Byte descriptor_flags{};
    SyntheticIntegrityTail tail{};
    friend bool operator==(const IntegrityCoverageReceipt&, const IntegrityCoverageReceipt&) = default;
};

namespace integrity_coverage_detail {
inline std::uint64_t declared_chunk(SyntheticIntegrityChunk chunk) {
    switch (chunk) {
    case SyntheticIntegrityChunk::decimal_10m:
        return 10000000U;
    case SyntheticIntegrityChunk::binary_10m:
        return 10485760U;
    }
    throw Refusal("integrity synthetic profile");
}
inline Byte declared_flag(SyntheticIntegrityDescriptor flags) {
    switch (flags) {
    case SyntheticIntegrityDescriptor::raw_zero:
        return 0U;
    case SyntheticIntegrityDescriptor::raw_metadata:
        return 2U;
    }
    throw Refusal("integrity synthetic profile");
}
inline void tail_admission(SyntheticIntegrityTail tail) {
    require(tail == SyntheticIntegrityTail::full_only || tail == SyntheticIntegrityTail::actual_tail ||
                tail == SyntheticIntegrityTail::zero_pad_tail,
            "integrity synthetic profile");
}

// This is intentionally a coverage-only header relation, not the existing
// directory Summary or a switch on its integrity-absent guard.
inline std::uint64_t header_images(View header) {
    constexpr std::array<Byte, 8U> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    require(header.size() == kIntegrityHeaderBytes, "integrity header profile");
    require(std::equal(tag.begin(), tag.end(), header.begin()), "integrity signature");
    require(get(header, 8U, 4U) == kIntegrityHeaderBytes && get(header, 12U, 4U) == 0x10d00U,
            "integrity header profile");
    constexpr std::uint64_t common = 0x04U | 0x80U;
    constexpr std::uint64_t xpress = 0x20000U;
    constexpr std::uint64_t lzx = 0x40000U;
    const auto flags = get(header, 16U, 4U);
    require((flags & ~(common | 2U | xpress | lzx)) == 0U, "integrity header flags");
    require(std::all_of(header.begin() + 148, header.end(), [](Byte b) { return b == 0U; }),
            "integrity reserved header");
    const auto compression = flags & (xpress | lzx);
    const auto logical_chunk = get(header, 20U, 4U);
    require((flags & 2U) != 0U ? ((compression == xpress || compression == lzx) && logical_chunk == 32768U)
                               : (compression == 0U && logical_chunk == 0U),
            "integrity compression profile");
    require(get(header, 40U, 2U) == 1U && get(header, 42U, 2U) == 1U, "integrity split profile");
    const auto images = get(header, 44U, 4U);
    require(images != 0U && images <= kIntegrityLookupRowsCap, "integrity image count");
    return images;
}
inline void extent_admission(std::uint64_t extent, const Resource& r) {
    require(r.stored.offset >= kIntegrityHeaderBytes && r.stored.offset <= extent &&
                r.stored.size <= extent - r.stored.offset,
            "integrity resource extent");
    require(r.stored.size != 0U && r.logical != 0U, "integrity empty resource");
}
}  // namespace integrity_coverage_detail

// Trusted synchronous exact ReadAt and continuity/checkpoint callbacks for one
// independently pinned immutable source. ReadAt writes only into its provided
// private span. Pin is corroboration, not a way to discover a file identity.
// Callback lifetime/mutation/physical custody remain the caller's authority.
// No arbitrary read callback, hostile process or storage trust is implied.
template <class Reader, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] IntegrityCoverageReceipt
observe_integrity_coverage(std::uint64_t source_extent, const SyntheticIntegrityProfile& profile, Reader&& reader,
                           Checkpoint&& checkpoint, PinCheck&& still_pinned) {
    using namespace integrity_coverage_detail;
    require(source_extent >= kIntegrityHeaderBytes && source_extent <= kIntegritySourceCap, "integrity source extent");
    const auto chunk = declared_chunk(profile.chunk);
    const auto flags = declared_flag(profile.descriptor);
    tail_admission(profile.tail);
    const auto pin = [&]() { require(std::invoke(still_pinned), "integrity source continuity"); };
    const auto checked_checkpoint = [&]() {
        pin();
        std::invoke(checkpoint);
        pin();
    };
    const auto exact_read = [&](std::uint64_t offset, std::span<Byte> bytes) {
        require(offset <= source_extent && bytes.size() <= source_extent - offset, "integrity read extent");
        checked_checkpoint();
        const auto count = std::invoke(reader, offset, bytes);
        pin();
        require(count == bytes.size(), "integrity read count");
    };

    std::array<Byte, kIntegrityHeaderBytes> header{};
    std::array<Byte, kIntegrityTableCap> table{};
    std::array<Byte, kLegacyStreamWindow> window{};
    exact_read(0U, header);
    const auto images = header_images(View(header));
    const auto lookup = descriptor(View(header), 48U);
    const auto xml = descriptor(View(header), 72U);
    const auto integrity = descriptor(View(header), 124U);
    require(lookup.flags == 2U && xml.flags == 2U, "integrity raw directory flags");
    extent_admission(source_extent, lookup);
    extent_admission(source_extent, xml);
    require(lookup.stored.size == lookup.logical && xml.stored.size == xml.logical, "integrity raw directory extent");
    constexpr std::uint64_t row_bytes = 50U;
    require(lookup.stored.size % row_bytes == 0U, "integrity lookup row extent");
    const auto lookup_rows = lookup.stored.size / row_bytes;
    require(lookup_rows >= images && lookup_rows <= kIntegrityLookupRowsCap, "integrity lookup count");
    // All endpoints below have already been admitted by subtraction.
    const auto lookup_end = lookup.stored.offset + lookup.stored.size;
    const auto xml_end = xml.stored.offset + xml.stored.size;
    require(xml.stored.offset >= lookup_end, "integrity xml placement");
    const auto covered = lookup_end - kIntegrityHeaderBytes;

    require(!absent(integrity) && integrity.flags == flags, "integrity descriptor profile");
    extent_admission(source_extent, integrity);
    require(integrity.stored.size == integrity.logical, "integrity raw table extent");
    const auto integrity_end = integrity.stored.offset + integrity.stored.size;
    require(integrity.stored.offset >= lookup_end &&
                (integrity_end <= xml.stored.offset || xml_end <= integrity.stored.offset),
            "integrity table placement");
    require(integrity.stored.size >= kIntegrityPrefixBytes && integrity.stored.size <= kIntegrityTableCap,
            "integrity table geometry");

    const auto table_extent = static_cast<std::size_t>(integrity.stored.size);
    exact_read(integrity.stored.offset, std::span(table).first(kIntegrityPrefixBytes));
    const auto cb_size = get(View(table), 0U, 4U);
    const auto count = get(View(table), 4U, 4U);
    const auto observed_chunk = get(View(table), 8U, 4U);
    require(cb_size == integrity.stored.size, "integrity table size field");
    require(count != 0U && count <= kIntegrityRowsCap, "integrity table count");
    require(observed_chunk == chunk, "integrity declared chunk");
    require(count <= (kIntegrityTableCap - kIntegrityPrefixBytes) / kIntegrityDigestBytes &&
                cb_size == kIntegrityPrefixBytes + kIntegrityDigestBytes * count,
            "integrity table size field");
    const auto remainder = covered % chunk;
    if (profile.tail == SyntheticIntegrityTail::full_only)
        require(remainder == 0U, "integrity full-only coverage");
    else
        require(remainder != 0U, "integrity partial-tail coverage");
    const auto expected_count = covered / chunk + (remainder != 0U ? 1U : 0U);
    require(count == expected_count, "integrity coverage count");
    // Only now read the exact bounded list. No covered input has been read.
    exact_read(integrity.stored.offset + kIntegrityPrefixBytes,
               std::span(table).subspan(kIntegrityPrefixBytes, table_extent - kIntegrityPrefixBytes));

    IntegrityCoverageReceipt result{source_extent, covered, lookup_rows, chunk, 0U, 0U, 0U, flags, profile.tail};
    std::uint64_t consumed = 0U;
    for (std::uint64_t row = 0U; row < count; ++row) {
        const auto physical = std::min(chunk, covered - consumed);
        require(physical != 0U, "integrity coverage count");
        const auto expected_input = profile.tail == SyntheticIntegrityTail::zero_pad_tail ? chunk : physical;
        LegacySha1Stream digest(expected_input);
        std::uint64_t done = 0U;
        while (done != physical) {
            const auto need =
                static_cast<std::size_t>(std::min(physical - done, static_cast<std::uint64_t>(window.size())));
            const auto span = std::span(window).first(need);
            exact_read(kIntegrityHeaderBytes + consumed + done, span);
            digest.append(View(span));
            done += static_cast<std::uint64_t>(need);
            ++result.coverage_reads;
        }
        // Zero-padding, if explicitly selected, is a synthetic digest model.
        // Never read beyond the covered physical range or claim stock semantics.
        if (expected_input != physical) {
            std::fill(window.begin(), window.end(), Byte{0U});
            std::uint64_t remaining = expected_input - physical;
            result.padding_bytes += remaining;
            while (remaining != 0U) {
                checked_checkpoint();
                const auto n = static_cast<std::size_t>(std::min(remaining, static_cast<std::uint64_t>(window.size())));
                digest.append(View(window).first(n));
                remaining -= static_cast<std::uint64_t>(n);
            }
        }
        const auto calculated = digest.finish();
        const auto expected = View(table).subspan(
            kIntegrityPrefixBytes + static_cast<std::size_t>(row) * kIntegrityDigestBytes, kIntegrityDigestBytes);
        require(std::equal(calculated.begin(), calculated.end(), expected.begin()), "integrity digest mismatch");
        consumed += physical;
        ++result.hash_rows;
    }
    require(consumed == covered && result.hash_rows == count, "integrity coverage count");

    // Header and table are both excluded from the covered SHA-1 range but
    // are repeated exactly in this immutable-session structural relation.
    const auto repeat_header = std::span(window).first(header.size());
    exact_read(0U, repeat_header);
    require(std::equal(header.begin(), header.end(), repeat_header.begin()), "integrity header repeat");
    const auto repeat_table = std::span(window).first(table_extent);
    exact_read(integrity.stored.offset, repeat_table);
    require(std::equal(table.begin(), table.begin() + static_cast<std::ptrdiff_t>(table_extent), repeat_table.begin()),
            "integrity table repeat");
    checked_checkpoint();
    return result;
}
}  // namespace flitz::research::wim

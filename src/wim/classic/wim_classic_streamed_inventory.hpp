#pragma once

#include "wim_classic_directory_stream.hpp"
#include "wim_raw_metadata.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

// Original private classic WIM streamed inventory. The maintained contiguous
// parser/owned decoder, old production path and default remain unchanged.
// Only the selected, completely digest-verified metadata body is temporarily
// materialized; every unique data resource is verified without retaining a
// payload. The original metadata/path/ref walker remains authoritative.
namespace flitz::research::wim {
inline constexpr std::uint64_t kStreamedClassicInputBytes = UINT64_C(33554432);
inline constexpr std::uint64_t kStreamedClassicResourceBytes = UINT64_C(33554432);
inline constexpr std::uint64_t kStreamedClassicOutputBytes = UINT64_C(33554432);
inline constexpr Limits kStreamedClassicIngress{
    .entries = 16384U,
    .chunks = 512U,
    .total_chunks = 32768U,
    .logical_resource = kClassicStreamMetadataMaximum,
    .logical_total = UINT64_C(67108864),
};
inline constexpr RawMetadataLimits kStreamedClassicPaths{
    .records = 16384U,
    .depth = 256U,
    .name_bytes = 254U,
    .path_bytes = 32768U,
    .path_metadata_bytes = UINT64_C(16777216),
    .output_bytes = kStreamedClassicOutputBytes,
};

// Caller may only narrow the independently enforced engineering caps.
struct ClassicStreamedInventoryBudget {
    std::uint64_t metadata_bytes = kClassicStreamMetadataMaximum;
    std::uint64_t resource_logical_bytes = kStreamedClassicResourceBytes;
    std::uint64_t expanded_output_bytes = kStreamedClassicOutputBytes;
};
struct ClassicStreamedInventoryScratch {
    ClassicDirectoryScratch directory{};
    ClassicResourceScratch resource{};
};
struct ClassicStreamedResourceProof {
    Entry lookup_entry{};
    ClassicResourceReceipt observed{};
};
struct ClassicStreamedInventory {
    RawInventory inventory;
    std::vector<ClassicStreamedResourceProof> resources;  // Original lookup order.
    std::uint64_t decoded_resource_bytes{};
    std::size_t unique_data_resources{};
    // Exact admitted source geometry; no caller codec/chunk override.
    std::uint64_t source_extent{};
    Codec codec{Codec::none};
    std::uint32_t logical_chunk{};
    RawMetadataProfileKind profile_kind{RawMetadataProfileKind::ascii_only};
};

// Reader/decoder/checkpoint/pin are the same synchronous trusted source and
// implementation contracts as the independently selected ReadAt helpers.
// The source must already be held immutable by the caller. No callback may
// access or publish private metadata or result, change source or reenter.
// No arbitrary external sink or output path, fallback, authentication, wider
// profile, native API or product activation is provided here.
template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicStreamedInventory
verify_classic_streamed_inventory(std::uint64_t source_extent, ClassicStreamedInventoryScratch& work, Reader&& reader,
                                  Decoder&& decoder, Checkpoint&& checkpoint, PinCheck&& still_pinned,
                                  const ClassicStreamedInventoryBudget& budget = {},
                                  const RawMetadataProfile& profile = {}) {
    require(source_extent != 0U && source_extent <= kStreamedClassicInputBytes &&
                budget.metadata_bytes <= kClassicStreamMetadataMaximum &&
                budget.resource_logical_bytes <= kStreamedClassicResourceBytes &&
                budget.expanded_output_bytes <= kStreamedClassicOutputBytes,
            "classic streamed inventory budget");
    auto paths = kStreamedClassicPaths;
    paths.output_bytes = budget.expanded_output_bytes;
    check_raw_metadata_limits(paths);
    (void)check_raw_metadata_profile(profile);
    const auto pin = [&]() { require(std::invoke(still_pinned), "classic streamed inventory source continuity"); };
    const auto checked_checkpoint = [&]() {
        pin();
        std::invoke(checkpoint);
        pin();
    };
    checked_checkpoint();
    const auto summary = parse_classic_directory_read_at(source_extent, work.directory, work.resource, reader,
                                                         checkpoint, still_pinned, kStreamedClassicIngress);
    require(summary.image_count == 1U && ((summary.codec == Codec::none && summary.logical_chunk == 0U) ||
                                          ((summary.codec == Codec::xpress || summary.codec == Codec::lzx) &&
                                           summary.logical_chunk == kClassicStreamChunk)),
            "classic streamed inventory profile");
    RawInventory inventory;
    inventory.archive_guid = summary.archive_guid;
    std::map<Hash, raw_metadata_detail::Data> data;
    std::optional<std::size_t> metadata_index;
    std::uint64_t resource_charge = 0U;
    // Complete the directory/lookup geometry and all named resource charges
    // before allocating metadata or invoking any decoder.
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        const auto flags = entry.resource.flags;
        require(entry.part == 1U && entry.refs != 0U && entry.resource.logical <= kClassicStreamMetadataMaximum,
                "classic streamed inventory resource extent");
        require(resource_charge <= budget.resource_logical_bytes &&
                    entry.resource.logical <= budget.resource_logical_bytes - resource_charge,
                "classic streamed inventory resource budget");
        resource_charge += entry.resource.logical;
        if (flags == 2U || flags == 6U) {
            require(!metadata_index.has_value() && entry.refs == 1U, "classic streamed inventory metadata entry");
            require(entry.resource.logical <= budget.metadata_bytes, "classic streamed inventory metadata budget");
            metadata_index = i;
            inventory.metadata = entry.resource;
        } else {
            require((flags == 0U || flags == 4U) &&
                        data.emplace(entry.hash, raw_metadata_detail::Data{entry.resource, entry.refs, 0U}).second,
                    "classic streamed inventory data entry");
        }
    }
    require(metadata_index.has_value(), "classic streamed inventory metadata absent");
    ClassicResourceReceipt metadata_receipt{};
    {
        checked_checkpoint();
        const auto& selected = summary.entries[*metadata_index];
        auto metadata = collect_classic_metadata_read_at(
            source_extent, selected.resource, summary.codec, summary.logical_chunk, selected.hash, work.resource,
            reader, decoder, checkpoint, still_pinned, budget.metadata_bytes, kStreamedClassicIngress);
        require(metadata.body.size() == selected.resource.logical && metadata.receipt.digest == selected.hash &&
                    metadata.receipt.logical == selected.resource.logical &&
                    metadata.receipt.stored == selected.resource.stored.size,
                "classic streamed inventory metadata complete");
        metadata_receipt = metadata.receipt;
        checked_checkpoint();
        inventory =
            raw_metadata_detail::walk_inventory(std::move(inventory), std::move(data), metadata.body, paths, profile);
        require(inventory.nodes.size() > 1U && inventory.nodes.front().path.empty() &&
                    inventory.nodes.front().directory && inventory.output_bytes <= budget.expanded_output_bytes,
                "classic streamed inventory result");
        // The metadata allocation is retired here before the data traversal.
    }
    ClassicStreamedInventory result{.inventory = std::move(inventory),
                                    .resources = {},
                                    .decoded_resource_bytes = resource_charge,
                                    .unique_data_resources = 0U,
                                    .source_extent = source_extent,
                                    .codec = summary.codec,
                                    .logical_chunk = summary.logical_chunk,
                                    .profile_kind = profile.kind};
    result.resources.reserve(summary.entries.size());
    // Unlike the existing in-memory candidate, a bad metadata inventory
    // refuses before unnecessary data decoding. Nothing is returned until
    // EVERY unique data digest is also verified in exact lookup order.
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        ClassicResourceReceipt receipt{};
        if (i == *metadata_index) {
            receipt = metadata_receipt;
        } else {
            receipt = verify_classic_resource_read_at(source_extent, entry.resource, summary.codec,
                                                      summary.logical_chunk, entry.hash, work.resource, reader, decoder,
                                                      checkpoint, still_pinned, kStreamedClassicIngress);
            ++result.unique_data_resources;
        }
        require(receipt.digest == entry.hash && receipt.logical == entry.resource.logical &&
                    receipt.stored == entry.resource.stored.size,
                "classic streamed inventory resource complete");
        result.resources.push_back({entry, receipt});
    }
    require(result.resources.size() == summary.entries.size() &&
                result.unique_data_resources + 1U == result.resources.size(),
            "classic streamed inventory receipt closure");
    checked_checkpoint();
    return result;
}
}  // namespace flitz::research::wim

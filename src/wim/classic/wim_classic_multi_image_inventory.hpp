#pragma once

#include "wim_classic_data_bindings.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

// Original separate bounded multi-image inventory. No path is opened, no
// archived security or attribute is applied, and no existing single-image
// binding, product route or default is widened. The only namespace exposed
// here is an ordered private image ordinal, not an XML identity or name.
namespace flitz::research::wim {
inline constexpr std::size_t kClassicStreamedMultiImageMaximum = 64U;

struct ClassicStreamedMultiImageBudget {
    std::size_t images = kClassicStreamedMultiImageMaximum;
    std::size_t lookup_rows = kStreamedClassicIngress.entries;
    std::uint64_t total_chunks = kStreamedClassicIngress.total_chunks;
    std::uint64_t metadata_resource_bytes = kClassicStreamMetadataMaximum;
    std::uint64_t resource_logical_bytes = kStreamedClassicResourceBytes;
    std::uint64_t expanded_output_bytes = kStreamedClassicOutputBytes;
    std::size_t records = kStreamedClassicPaths.records;
    std::uint64_t retained_path_bytes = kStreamedClassicPaths.path_metadata_bytes;
};

struct ClassicStreamedImageProof {
    std::uint32_t ordinal{};
    RawInventory inventory;
};

struct ClassicStreamedMultiImageInventory {
    std::vector<ClassicStreamedImageProof> images;
    std::vector<ClassicStreamedResourceProof> resources;  // Original lookup order.
    std::uint64_t metadata_logical_bytes{};
    std::uint64_t unique_data_logical_bytes{};
    std::uint64_t decoded_resource_bytes{};
    std::uint64_t expanded_output_bytes{};
    std::uint64_t retained_path_charge{};
    std::uint64_t chunks{};
    std::size_t records{};
    std::size_t unique_data_resources{};
    std::size_t data_references{};
    std::uint64_t source_extent{};
    Codec codec{Codec::none};
    std::uint32_t logical_chunk{};
};

static_assert(!std::is_convertible_v<ClassicStreamedMultiImageInventory, ClassicStreamedInventory>);

// Same trusted immutable, synchronous non-reentrant ReadAt/decoder/checkpoint/
// pin and scratch contract as the selected original single-image observer.
// No external result or partial reference map is exposed to a callback. Each
// metadata body is private and retired before the next allocation. Only the
// complete multi-image inventory and all unique data proofs may be returned.
template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicStreamedMultiImageInventory verify_classic_streamed_multi_image_inventory(
    std::uint64_t source_extent, ClassicStreamedInventoryScratch& work, Reader&& reader, Decoder&& decoder,
    Checkpoint&& checkpoint, PinCheck&& still_pinned, const ClassicStreamedMultiImageBudget& budget = {}) {
    require(source_extent != 0U && source_extent <= kStreamedClassicInputBytes && budget.images >= 2U &&
                budget.images <= kClassicStreamedMultiImageMaximum &&
                budget.lookup_rows <= kStreamedClassicIngress.entries &&
                budget.total_chunks <= kStreamedClassicIngress.total_chunks &&
                budget.metadata_resource_bytes <= kClassicStreamMetadataMaximum &&
                budget.resource_logical_bytes <= kStreamedClassicResourceBytes &&
                budget.expanded_output_bytes <= kStreamedClassicOutputBytes &&
                budget.records <= kStreamedClassicPaths.records &&
                budget.retained_path_bytes <= kStreamedClassicPaths.path_metadata_bytes,
            "classic multi-image inventory budget");
    auto ingress = kStreamedClassicIngress;
    ingress.entries = budget.lookup_rows;
    ingress.total_chunks = budget.total_chunks;
    const auto pin = [&]() { require(std::invoke(still_pinned), "classic multi-image source continuity"); };
    const auto checked_checkpoint = [&]() {
        pin();
        std::invoke(checkpoint);
        pin();
    };
    checked_checkpoint();
    const auto summary = parse_classic_directory_read_at(source_extent, work.directory, work.resource, reader,
                                                         checkpoint, still_pinned, ingress);
    const auto image_count = static_cast<std::size_t>(summary.image_count);
    require(image_count >= 2U && image_count <= budget.images && summary.boot_index == 0U && absent(summary.boot) &&
                image_count <= budget.records / 2U &&
                ((summary.codec == Codec::none && summary.logical_chunk == 0U) ||
                 ((summary.codec == Codec::xpress || summary.codec == Codec::lzx) &&
                  summary.logical_chunk == kClassicStreamChunk)),
            "classic multi-image inventory profile");

    // Complete all lookup, declared unique/expanded and chunk charges before
    // allocating any metadata or invoking a decoder. The prefix order is a
    // deliberately narrow private profile, not a normative WIM order claim.
    std::map<Hash, raw_metadata_detail::Data> data;
    std::set<Hash> hashes;
    std::uint64_t resource_charge = 0U, metadata_charge = 0U, unique_charge = 0U, declared_expanded = 0U;
    std::uint64_t planned_chunks = 0U;
    std::size_t declared_refs = 0U;
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        const auto& resource = entry.resource;
        const auto flags = resource.flags;
        require(entry.part == 1U && entry.refs != 0U && resource.logical != 0U &&
                    resource.logical <= kClassicStreamMetadataMaximum,
                "classic multi-image unique resource");
        require(resource_charge <= budget.resource_logical_bytes &&
                    resource.logical <= budget.resource_logical_bytes - resource_charge,
                "classic multi-image resource budget");
        resource_charge += resource.logical;
        if ((flags & 4U) != 0U) {
            require(summary.logical_chunk == kClassicStreamChunk, "classic multi-image chunk geometry");
            const auto planned = 1U + (resource.logical - 1U) / summary.logical_chunk;
            require(planned_chunks <= budget.total_chunks && planned <= budget.total_chunks - planned_chunks,
                    "classic multi-image chunk budget");
            planned_chunks += planned;
        }
        if (i < image_count) {
            require((flags == 2U || flags == 6U) && entry.refs == 1U, "classic multi-image metadata prefix");
            require(resource.logical <= budget.metadata_resource_bytes, "classic multi-image metadata budget");
            metadata_charge += resource.logical;
        } else {
            require(flags == 0U || flags == 4U, "classic multi-image data entry");
            require(declared_refs <= budget.records - image_count &&
                        static_cast<std::size_t>(entry.refs) <= budget.records - image_count - declared_refs,
                    "classic multi-image reference budget");
            declared_refs += static_cast<std::size_t>(entry.refs);
            require(declared_expanded <= budget.expanded_output_bytes &&
                        resource.logical <= (budget.expanded_output_bytes - declared_expanded) / entry.refs,
                    "classic multi-image expanded budget");
            declared_expanded += resource.logical * entry.refs;
            unique_charge += resource.logical;
        }
        // Insert bounded map/set nodes only after the row scalar charges.
        require(hashes.insert(entry.hash).second, "classic multi-image unique resource");
        if (i >= image_count)
            require(data.emplace(entry.hash, raw_metadata_detail::Data{resource, entry.refs, 0U}).second,
                    "classic multi-image data entry");
    }
    require(image_count <= summary.entries.size() && data.size() == summary.entries.size() - image_count &&
                metadata_charge <= resource_charge && unique_charge == resource_charge - metadata_charge,
            "classic multi-image lookup closure");

    ClassicStreamedMultiImageInventory result{};
    result.metadata_logical_bytes = metadata_charge;
    result.unique_data_logical_bytes = unique_charge;
    result.decoded_resource_bytes = resource_charge;
    result.unique_data_resources = data.size();
    result.source_extent = source_extent;
    result.codec = summary.codec;
    result.logical_chunk = summary.logical_chunk;
    result.images.reserve(image_count);
    result.resources.reserve(summary.entries.size());

    // Reuse the exact existing eight-field proof geometry checker. This
    // private local contains geometry only; no single-image result or binding
    // is created or returned from a multi-image observation.
    ClassicStreamedInventory proof_geometry{};
    proof_geometry.source_extent = source_extent;
    proof_geometry.codec = summary.codec;
    proof_geometry.logical_chunk = summary.logical_chunk;
    const auto retain_proof = [&](const Entry& entry, const ClassicResourceReceipt& receipt) {
        const ClassicStreamedResourceProof proof{entry, receipt};
        check_classic_streamed_proof(proof_geometry, proof);
        require(result.chunks <= planned_chunks && receipt.chunks <= planned_chunks - result.chunks,
                "classic multi-image observed chunks");
        result.chunks += receipt.chunks;
        result.resources.push_back(proof);
    };

    for (std::size_t i = 0U; i < image_count; ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        require(result.records <= budget.records && budget.records - result.records >= 2U &&
                    image_count - i <= (budget.records - result.records) / 2U &&
                    result.expanded_output_bytes <= budget.expanded_output_bytes &&
                    result.retained_path_charge <= budget.retained_path_bytes,
                "classic multi-image remaining budget");
        auto paths = kStreamedClassicPaths;
        paths.records = budget.records - result.records - 2U * (image_count - i - 1U);
        paths.output_bytes = budget.expanded_output_bytes - result.expanded_output_bytes;
        paths.path_metadata_bytes = budget.retained_path_bytes - result.retained_path_charge;
        check_raw_metadata_limits(paths);
        RawInventory inventory{};
        inventory.archive_guid = summary.archive_guid;
        inventory.metadata = entry.resource;
        ClassicResourceReceipt metadata_receipt{};
        {
            auto metadata = collect_classic_metadata_read_at(
                source_extent, entry.resource, summary.codec, summary.logical_chunk, entry.hash, work.resource, reader,
                decoder, checkpoint, still_pinned, budget.metadata_resource_bytes, ingress);
            require(metadata.body.size() == entry.resource.logical, "classic multi-image metadata complete");
            metadata_receipt = metadata.receipt;
            // Each image has independent path, sibling and range state. Only
            // the private global seen counts survive to the next image.
            check_classic_streamed_proof(proof_geometry, {entry, metadata_receipt});
            checked_checkpoint();
            inventory = raw_metadata_detail::walk_inventory_counted(std::move(inventory), data, metadata.body, paths,
                                                                    RawMetadataProfile{});
        }
        require(inventory.nodes.size() > 1U && inventory.nodes.size() <= paths.records &&
                    inventory.nodes.front().directory && inventory.nodes.front().path.empty() &&
                    inventory.output_bytes <= paths.output_bytes &&
                    inventory.retained_path_charge <= paths.path_metadata_bytes,
                "classic multi-image inventory result");
        for (const auto& node : inventory.nodes) {
            if (!node.directory) {
                require(!node.empty_without_resource && result.data_references < declared_refs,
                        "classic multi-image observed reference");
                ++result.data_references;
            }
        }
        result.records += inventory.nodes.size();
        result.expanded_output_bytes += inventory.output_bytes;
        result.retained_path_charge += inventory.retained_path_charge;
        retain_proof(entry, metadata_receipt);
        result.images.push_back({static_cast<std::uint32_t>(i + 1U), std::move(inventory)});
        checked_checkpoint();
    }
    // Complete the global reference closure before ANY unique data proof.
    for (const auto& [hash, entry] : data) {
        (void)hash;
        require(entry.seen == entry.refs, "classic multi-image reference closure");
    }
    require(result.images.size() == image_count && result.expanded_output_bytes == declared_expanded &&
                result.data_references == declared_refs && result.records >= image_count &&
                declared_refs <= result.records - image_count,
            "classic multi-image expanded closure");
    for (std::size_t i = image_count; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        const auto receipt = verify_classic_resource_read_at(source_extent, entry.resource, summary.codec,
                                                             summary.logical_chunk, entry.hash, work.resource, reader,
                                                             decoder, checkpoint, still_pinned, ingress);
        retain_proof(entry, receipt);
    }
    require(result.resources.size() == summary.entries.size() && result.chunks == planned_chunks,
            "classic multi-image receipt closure");
    checked_checkpoint();
    return result;
}
}  // namespace flitz::research::wim

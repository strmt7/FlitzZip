#pragma once

#include "wim_classic_streamed_inventory.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <type_traits>
#include <vector>

// Original narrow, private, second resource join for the ASCII-only streamed
// extraction candidate. The producer's fully verified inventory is retained
// inside one source session; no untrusted caller can supply a replacement
// proof or select another codec. Each new capture is fully verified privately.
namespace flitz::research::wim {
struct ClassicStreamedDataBinding {
    std::size_t node_index{};
    std::size_t proof_index{};
};

[[nodiscard]] inline bool classic_streamed_admitted_geometry(const ClassicStreamedInventory& verified) noexcept {
    return verified.profile_kind == RawMetadataProfileKind::ascii_only && verified.source_extent != 0U &&
           verified.source_extent <= kStreamedClassicInputBytes &&
           ((verified.codec == Codec::none && verified.logical_chunk == 0U) ||
            ((verified.codec == Codec::xpress || verified.codec == Codec::lzx) &&
             verified.logical_chunk == kClassicStreamChunk));
}

// Recheck the retained receipt's eight fields against its resource geometry.
// The decoder and digest are not invoked by this index pass.
inline void check_classic_streamed_resource_proof(std::uint64_t source_extent, Codec codec, std::uint32_t logical_chunk,
                                                  const ClassicStreamedResourceProof& proof) {
    const auto& entry = proof.lookup_entry;
    const auto& resource = entry.resource;
    const auto& seen = proof.observed;
    require(entry.part == 1U && entry.refs != 0U && resource.logical != 0U &&
                resource.logical <= kClassicStreamDataMaximum && resource.stored.size != 0U &&
                resource.stored.offset >= 208U && resource.stored.offset <= source_extent &&
                resource.stored.size <= source_extent - resource.stored.offset &&
                std::ranges::any_of(entry.hash, [](Byte value) { return value != 0U; }) && seen.digest == entry.hash &&
                seen.logical == resource.logical && seen.stored == resource.stored.size,
            "classic streamed extraction resource proof extent");
    require(resource.flags == 0U || resource.flags == 2U || resource.flags == 4U || resource.flags == 6U,
            "classic streamed extraction resource proof flags");
    if ((resource.flags & 4U) == 0U) {
        const auto windows = 1U + (resource.logical - 1U) / kLegacyStreamWindow;
        require(resource.logical == resource.stored.size && seen.chunks == 0U && seen.compressed_chunks == 0U &&
                    seen.stored_chunks == 0U && seen.raw_windows == windows && seen.table_windows_per_pass == 0U,
                "classic streamed extraction raw resource receipt");
    } else {
        const auto geometry = classic_stream_detail::geometry(resource, codec, logical_chunk, kStreamedClassicIngress);
        const auto windows = geometry.table_bytes == 0U ? 0U : 1U + (geometry.table_bytes - 1U) / kLegacyStreamWindow;
        require(seen.chunks == geometry.count && seen.compressed_chunks <= seen.chunks &&
                    seen.stored_chunks == seen.chunks - seen.compressed_chunks && seen.raw_windows == 0U &&
                    seen.table_windows_per_pass == windows,
                "classic streamed extraction compressed resource receipt");
    }
}

// The existing extraction/data-binding route retains the same proof checks,
// in the same order, with exactly its previous typed source geometry.
inline void check_classic_streamed_proof(const ClassicStreamedInventory& verified,
                                         const ClassicStreamedResourceProof& proof) {
    check_classic_streamed_resource_proof(verified.source_extent, verified.codec, verified.logical_chunk, proof);
}

// One bounded proof index per regular node, in the original verified path
// order. Directory/root entries have no data capture. The expanded charge is
// independent of unique resource charge and counts every deduplicated ref.
[[nodiscard]] inline std::vector<ClassicStreamedDataBinding>
bind_classic_streamed_data(const ClassicStreamedInventory& verified) {
    require(classic_streamed_admitted_geometry(verified) && !verified.resources.empty() &&
                verified.resources.size() <= kStreamedClassicIngress.entries && verified.inventory.nodes.size() > 1U &&
                verified.inventory.nodes.size() <= kStreamedClassicPaths.records &&
                verified.inventory.nodes.front().directory && verified.inventory.nodes.front().path.empty() &&
                verified.decoded_resource_bytes <= kStreamedClassicResourceBytes &&
                verified.inventory.output_bytes <= kStreamedClassicOutputBytes,
            "classic streamed extraction inventory profile");
    std::map<Hash, std::size_t> by_hash;
    std::vector<std::uint32_t> references(verified.resources.size(), 0U);
    std::size_t metadata = 0U;
    std::uint64_t resource_charge = 0U;
    for (std::size_t i = 0U; i < verified.resources.size(); ++i) {
        const auto& proof = verified.resources[i];
        check_classic_streamed_proof(verified, proof);
        const auto& entry = proof.lookup_entry;
        require(entry.resource.logical <= kStreamedClassicResourceBytes - resource_charge,
                "classic streamed extraction resource charge");
        resource_charge += entry.resource.logical;
        if ((entry.resource.flags & 2U) != 0U) {
            require(metadata == 0U && entry.refs == 1U && entry.resource == verified.inventory.metadata,
                    "classic streamed extraction metadata proof");
            ++metadata;
        } else {
            require(by_hash.emplace(entry.hash, i).second, "classic streamed extraction duplicate data proof");
        }
    }
    require(metadata == 1U && by_hash.size() == verified.unique_data_resources &&
                by_hash.size() + metadata == verified.resources.size() &&
                resource_charge == verified.decoded_resource_bytes,
            "classic streamed extraction lookup closure");
    std::vector<ClassicStreamedDataBinding> result;
    result.reserve(verified.inventory.nodes.size() - 1U);
    std::uint64_t expanded = 0U;
    for (std::size_t node_index = 1U; node_index < verified.inventory.nodes.size(); ++node_index) {
        const auto& node = verified.inventory.nodes[node_index];
        require(!node.path.empty() && !node.empty_without_resource, "classic streamed extraction node profile");
        if (node.directory) {
            require(node.file == Resource{}, "classic streamed extraction directory payload");
            continue;
        }
        const auto found = by_hash.find(node.hash);
        require(found != by_hash.end(), "classic streamed extraction missing data proof");
        const auto index = found->second;
        const auto& entry = verified.resources[index].lookup_entry;
        require(node.file == entry.resource && references[index] < entry.refs &&
                    node.file.logical <= kStreamedClassicOutputBytes - expanded,
                "classic streamed extraction data reference");
        ++references[index];
        expanded += node.file.logical;
        result.push_back({node_index, index});
    }
    for (const auto& [hash, index] : by_hash) {
        require(verified.resources[index].lookup_entry.hash == hash &&
                    references[index] == verified.resources[index].lookup_entry.refs,
                "classic streamed extraction reference closure");
    }
    require(expanded == verified.inventory.output_bytes, "classic streamed extraction expanded output");
    return result;
}

template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicVerifiedData
collect_classic_streamed_bound_data(const ClassicStreamedInventory& verified, const ClassicStreamedDataBinding& binding,
                                    ClassicResourceScratch& work, Reader&& reader, Decoder&& decoder,
                                    Checkpoint&& checkpoint, PinCheck&& still_pinned,
                                    std::uint64_t data_cap = kClassicStreamDataMaximum) {
    require(classic_streamed_admitted_geometry(verified) && binding.node_index != 0U &&
                binding.node_index < verified.inventory.nodes.size() && binding.proof_index < verified.resources.size(),
            "classic streamed extraction binding indexes");
    const auto& node = verified.inventory.nodes[binding.node_index];
    const auto& proof = verified.resources[binding.proof_index];
    check_classic_streamed_proof(verified, proof);
    const auto& entry = proof.lookup_entry;
    require(!node.directory && !node.empty_without_resource && !node.path.empty() &&
                (entry.resource.flags == 0U || entry.resource.flags == 4U) && node.hash == entry.hash &&
                node.file == entry.resource,
            "classic streamed extraction binding identity");
    auto data = collect_classic_data_read_at(verified.source_extent, entry.resource, verified.codec,
                                             verified.logical_chunk, entry.hash, work, reader, decoder, checkpoint,
                                             still_pinned, data_cap, kStreamedClassicIngress);
    require(data.body.size() == node.file.logical && data.receipt == proof.observed,
            "classic streamed extraction second complete receipt");
    return data;
}
}  // namespace flitz::research::wim

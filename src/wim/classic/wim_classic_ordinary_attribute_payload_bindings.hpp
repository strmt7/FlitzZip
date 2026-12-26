#pragma once

// Original private ordinary-attribute payload binding. The complete raw
// attribute word and explicit profile survive the data join. This is not a
// legacy/Unicode binding cast or permission to apply attributes/security.
#include "wim_classic_data_bindings.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <type_traits>
#include <vector>

namespace flitz::research::wim {
enum class ClassicOrdinaryAttributePayloadKind : std::uint8_t { Directory, AbsentEmpty, Resource };

struct ClassicOrdinaryAttributePayloadBinding {
    std::size_t node_index{};
    std::uint32_t attributes{};
    ClassicOrdinaryAttributePayloadKind kind{ClassicOrdinaryAttributePayloadKind::Directory};
    std::optional<std::size_t> proof_index;
};
static_assert(sizeof(ClassicOrdinaryAttributePayloadBinding) <= 64U);

[[nodiscard]] inline bool
classic_ordinary_attribute_payload_geometry(const ClassicStreamedInventory& verified) noexcept {
    return verified.profile_kind == RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes &&
           verified.source_extent != 0U && verified.source_extent <= kStreamedClassicInputBytes &&
           ((verified.codec == Codec::none && verified.logical_chunk == 0U) ||
            ((verified.codec == Codec::xpress || verified.codec == Codec::lzx) &&
             verified.logical_chunk == kClassicStreamChunk)) &&
           !verified.resources.empty() && verified.resources.size() <= kStreamedClassicIngress.entries &&
           verified.inventory.nodes.size() > 1U && verified.inventory.nodes.size() <= kStreamedClassicPaths.records &&
           verified.decoded_resource_bytes <= kStreamedClassicResourceBytes &&
           verified.inventory.output_bytes <= kStreamedClassicOutputBytes &&
           verified.inventory.retained_path_charge <= kStreamedClassicPaths.path_metadata_bytes;
}

// Only the caller-owned, same-session, fully verified inventory is an input
// authority. The explicit expected row index binds this check to that
// exact ordered node; an equal-content sibling is not an alias for it.
// No source I/O, allocation, data decode or user callback occurs here.
[[nodiscard]] inline const RawNode&
require_classic_ordinary_attribute_payload_binding(const ClassicStreamedInventory& verified,
                                                   const ClassicOrdinaryAttributePayloadBinding& binding,
                                                   std::size_t expected_node) {
    using Kind = ClassicOrdinaryAttributePayloadKind;
    require(classic_ordinary_attribute_payload_geometry(verified) && binding.node_index == expected_node &&
                expected_node < verified.inventory.nodes.size(),
            "ordinary attribute payload binding index");
    const auto& node = verified.inventory.nodes[expected_node];
    require(binding.attributes == node.attributes && raw_metadata_detail::ordinary_attributes(node.attributes) &&
                ((node.attributes & UINT32_C(0x10)) != 0U) == node.directory && node.security_id == UINT32_MAX,
            "ordinary attribute payload binding attributes");
    if (expected_node == 0U) {
        require(node.directory && node.path.empty() && node.long_name.empty() && node.short_name.empty() &&
                    node.depth == 0U,
                "ordinary attribute payload root shape");
    } else {
        require(!node.path.empty() && !node.long_name.empty() && node.path.size() <= kStreamedClassicPaths.path_bytes &&
                    node.depth != 0U && node.depth <= kStreamedClassicPaths.depth &&
                    node.depth == static_cast<std::size_t>(std::ranges::count(node.path, '/')) + 1U,
                "ordinary attribute payload node path");
    }
    if (node.directory) {
        require(binding.kind == Kind::Directory && !binding.proof_index.has_value() && !node.empty_without_resource &&
                    node.file == Resource{} && node.hash == Hash{},
                "ordinary attribute payload directory shape");
    } else if (node.empty_without_resource) {
        require(binding.kind == Kind::AbsentEmpty && !binding.proof_index.has_value(),
                "ordinary attribute payload absent binding");
        raw_metadata_detail::require_absent_empty_stream(node, true);
    } else {
        require(binding.kind == Kind::Resource && binding.proof_index.has_value() &&
                    *binding.proof_index < verified.resources.size(),
                "ordinary attribute payload resource binding");
        const auto& proof = verified.resources[*binding.proof_index];
        check_classic_streamed_proof(verified, proof);
        const auto& entry = proof.lookup_entry;
        require((entry.resource.flags == 0U || entry.resource.flags == 4U) && node.hash == entry.hash &&
                    node.file == entry.resource,
                "ordinary attribute payload resource identity");
    }
    return node;
}

// One binding per ordered node, including the root and directories. No
// attribute-blind member list is returned until the resource/reference
// closure and the distinct expanded output charge are completely checked.
[[nodiscard]] inline std::vector<ClassicOrdinaryAttributePayloadBinding>
bind_classic_ordinary_attribute_payload(const ClassicStreamedInventory& verified) {
    using Kind = ClassicOrdinaryAttributePayloadKind;
    require(classic_ordinary_attribute_payload_geometry(verified), "ordinary attribute payload inventory profile");
    std::set<Hash> all_hashes;
    std::map<Hash, std::size_t> by_hash;
    std::vector<std::uint32_t> references(verified.resources.size(), 0U);
    std::size_t metadata = 0U;
    std::uint64_t resource_charge = 0U;
    for (std::size_t i = 0U; i < verified.resources.size(); ++i) {
        const auto& proof = verified.resources[i];
        check_classic_streamed_proof(verified, proof);
        const auto& entry = proof.lookup_entry;
        require(all_hashes.emplace(entry.hash).second, "ordinary attribute payload duplicate proof");
        require(resource_charge <= kStreamedClassicResourceBytes &&
                    entry.resource.logical <= kStreamedClassicResourceBytes - resource_charge,
                "ordinary attribute payload resource charge");
        resource_charge += entry.resource.logical;
        if ((entry.resource.flags & 2U) != 0U) {
            require(metadata == 0U && entry.refs == 1U && entry.resource == verified.inventory.metadata,
                    "ordinary attribute payload metadata proof");
            ++metadata;
        } else {
            require(by_hash.emplace(entry.hash, i).second, "ordinary attribute payload duplicate data proof");
        }
    }
    require(metadata == 1U && by_hash.size() == verified.unique_data_resources &&
                by_hash.size() + metadata == verified.resources.size() &&
                resource_charge == verified.decoded_resource_bytes,
            "ordinary attribute payload lookup closure");

    // Geometry bounds the number of rows before the only binding allocation.
    // The named row bound is <= 1 MiB, not an allocator/RSS measurement.
    std::vector<ClassicOrdinaryAttributePayloadBinding> result;
    result.reserve(verified.inventory.nodes.size());
    std::uint64_t expanded = 0U;
    for (std::size_t i = 0U; i < verified.inventory.nodes.size(); ++i) {
        const auto& node = verified.inventory.nodes[i];
        ClassicOrdinaryAttributePayloadBinding binding{i, node.attributes, Kind::Directory, std::nullopt};
        if (!node.directory) {
            if (node.empty_without_resource) {
                binding.kind = Kind::AbsentEmpty;
            } else {
                const auto found = by_hash.find(node.hash);
                require(found != by_hash.end(), "ordinary attribute payload missing data proof");
                binding.kind = Kind::Resource;
                binding.proof_index = found->second;
            }
        }
        static_cast<void>(require_classic_ordinary_attribute_payload_binding(verified, binding, i));
        if (binding.kind == Kind::Resource) {
            const auto index = *binding.proof_index;
            const auto& entry = verified.resources[index].lookup_entry;
            require(references[index] < entry.refs && expanded <= kStreamedClassicOutputBytes &&
                        node.file.logical <= kStreamedClassicOutputBytes - expanded,
                    "ordinary attribute payload data reference");
            ++references[index];
            expanded += node.file.logical;
        }
        result.push_back(binding);
    }
    for (const auto& [hash, index] : by_hash) {
        require(verified.resources[index].lookup_entry.hash == hash &&
                    references[index] == verified.resources[index].lookup_entry.refs,
                "ordinary attribute payload reference closure");
    }
    require(expanded == verified.inventory.output_bytes, "ordinary attribute payload expanded output");
    return result;
}

template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicVerifiedData collect_classic_ordinary_attribute_bound_data(
    const ClassicStreamedInventory& verified, const ClassicOrdinaryAttributePayloadBinding& binding,
    std::size_t expected_node, ClassicResourceScratch& work, Reader&& reader, Decoder&& decoder,
    Checkpoint&& checkpoint, PinCheck&& still_pinned, std::uint64_t data_cap = kClassicStreamDataMaximum) {
    using Kind = ClassicOrdinaryAttributePayloadKind;
    const auto& node = require_classic_ordinary_attribute_payload_binding(verified, binding, expected_node);
    require(binding.kind == Kind::Resource, "ordinary attribute payload collection kind");
    const auto& proof = verified.resources[*binding.proof_index];
    const auto& entry = proof.lookup_entry;
    auto data = collect_classic_data_read_at(verified.source_extent, entry.resource, verified.codec,
                                             verified.logical_chunk, entry.hash, work, reader, decoder, checkpoint,
                                             still_pinned, data_cap, kStreamedClassicIngress);
    require(data.body.size() == node.file.logical && data.receipt == proof.observed,
            "ordinary attribute payload second complete receipt");
    return data;
}
}  // namespace flitz::research::wim

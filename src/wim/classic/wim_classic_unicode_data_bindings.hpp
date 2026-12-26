#pragma once

// Original private Unicode/absent-empty second resource join. A binding is
// derived only from the same-session, fully verified inventory. The original
// ASCII-only binding and collector remain unchanged.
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
enum class ClassicStreamedUnicodeDataKind : std::uint8_t { Resource, AbsentEmpty };

struct ClassicStreamedUnicodeDataBinding {
    std::size_t node_index{};
    ClassicStreamedUnicodeDataKind kind{ClassicStreamedUnicodeDataKind::AbsentEmpty};
    std::optional<std::size_t> proof_index;
};

[[nodiscard]] inline bool classic_streamed_unicode_geometry(const ClassicStreamedInventory& verified) noexcept {
    return verified.profile_kind == RawMetadataProfileKind::unicode_names_and_empty_files &&
           verified.source_extent != 0U && verified.source_extent <= kStreamedClassicInputBytes &&
           ((verified.codec == Codec::none && verified.logical_chunk == 0U) ||
            ((verified.codec == Codec::xpress || verified.codec == Codec::lzx) &&
             verified.logical_chunk == kClassicStreamChunk));
}

// Exact metadata-only absence: no proof index, no lookup hash, no resource
// extent and no decoder/read operation. The caller still owns the original
// same-held verified archive and must independently maintain its continuity.
inline void require_classic_streamed_unicode_empty_binding(const ClassicStreamedInventory& verified,
                                                           const ClassicStreamedUnicodeDataBinding& binding) {
    require(classic_streamed_unicode_geometry(verified) && binding.node_index != 0U &&
                binding.node_index < verified.inventory.nodes.size() &&
                binding.kind == ClassicStreamedUnicodeDataKind::AbsentEmpty && !binding.proof_index.has_value(),
            "classic streamed Unicode empty binding indexes");
    const auto& node = verified.inventory.nodes[binding.node_index];
    require(!node.path.empty(), "classic streamed Unicode extraction node profile");
    raw_metadata_detail::require_absent_empty_stream(node, true);
}

[[nodiscard]] inline std::vector<ClassicStreamedUnicodeDataBinding>
bind_classic_streamed_unicode_data(const ClassicStreamedInventory& verified) {
    require(classic_streamed_unicode_geometry(verified) && !verified.resources.empty() &&
                verified.resources.size() <= kStreamedClassicIngress.entries && verified.inventory.nodes.size() > 1U &&
                verified.inventory.nodes.size() <= kStreamedClassicPaths.records &&
                verified.inventory.nodes.front().directory && verified.inventory.nodes.front().path.empty() &&
                !verified.inventory.nodes.front().empty_without_resource &&
                verified.inventory.nodes.front().file == Resource{} &&
                verified.inventory.nodes.front().hash == Hash{} &&
                verified.decoded_resource_bytes <= kStreamedClassicResourceBytes &&
                verified.inventory.output_bytes <= kStreamedClassicOutputBytes,
            "classic streamed Unicode extraction inventory profile");
    std::set<Hash> all_hashes;
    std::map<Hash, std::size_t> by_hash;
    std::vector<std::uint32_t> references(verified.resources.size(), 0U);
    std::size_t metadata = 0U;
    std::uint64_t resource_charge = 0U;
    for (std::size_t i = 0U; i < verified.resources.size(); ++i) {
        const auto& proof = verified.resources[i];
        // Reuse the exact original eight-field receipt check, not the
        // original ASCII-only binding or its geometry admission.
        check_classic_streamed_proof(verified, proof);
        const auto& entry = proof.lookup_entry;
        require(all_hashes.emplace(entry.hash).second, "classic streamed Unicode extraction duplicate resource proof");
        require(entry.resource.logical <= kStreamedClassicResourceBytes - resource_charge,
                "classic streamed Unicode extraction resource charge");
        resource_charge += entry.resource.logical;
        if ((entry.resource.flags & 2U) != 0U) {
            require(metadata == 0U && entry.refs == 1U && entry.resource == verified.inventory.metadata,
                    "classic streamed Unicode extraction metadata proof");
            ++metadata;
        } else {
            require(by_hash.emplace(entry.hash, i).second, "classic streamed Unicode extraction duplicate data proof");
        }
    }
    require(metadata == 1U && by_hash.size() == verified.unique_data_resources &&
                by_hash.size() + metadata == verified.resources.size() &&
                resource_charge == verified.decoded_resource_bytes,
            "classic streamed Unicode extraction lookup closure");
    std::vector<ClassicStreamedUnicodeDataBinding> result;
    result.reserve(verified.inventory.nodes.size() - 1U);
    std::uint64_t expanded = 0U;
    for (std::size_t node_index = 1U; node_index < verified.inventory.nodes.size(); ++node_index) {
        const auto& node = verified.inventory.nodes[node_index];
        require(!node.path.empty(), "classic streamed Unicode extraction node profile");
        if (node.directory) {
            require(!node.empty_without_resource && node.file == Resource{} && node.hash == Hash{},
                    "classic streamed Unicode extraction directory payload");
            continue;
        }
        if (node.empty_without_resource) {
            const ClassicStreamedUnicodeDataBinding binding{node_index, ClassicStreamedUnicodeDataKind::AbsentEmpty,
                                                            std::nullopt};
            require_classic_streamed_unicode_empty_binding(verified, binding);
            result.push_back(binding);
            continue;
        }
        const auto found = by_hash.find(node.hash);
        require(found != by_hash.end(), "classic streamed Unicode extraction missing data proof");
        const auto index = found->second;
        const auto& entry = verified.resources[index].lookup_entry;
        require(node.file == entry.resource && references[index] < entry.refs &&
                    node.file.logical <= kStreamedClassicOutputBytes - expanded,
                "classic streamed Unicode extraction data reference");
        ++references[index];
        expanded += node.file.logical;
        result.push_back({node_index, ClassicStreamedUnicodeDataKind::Resource, index});
    }
    for (const auto& [hash, index] : by_hash) {
        require(verified.resources[index].lookup_entry.hash == hash &&
                    references[index] == verified.resources[index].lookup_entry.refs,
                "classic streamed Unicode extraction reference closure");
    }
    require(expanded == verified.inventory.output_bytes, "classic streamed Unicode extraction expanded output");
    return result;
}

template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicVerifiedData collect_classic_streamed_unicode_bound_data(
    const ClassicStreamedInventory& verified, const ClassicStreamedUnicodeDataBinding& binding,
    ClassicResourceScratch& work, Reader&& reader, Decoder&& decoder, Checkpoint&& checkpoint, PinCheck&& still_pinned,
    std::uint64_t data_cap = kClassicStreamDataMaximum) {
    require(classic_streamed_unicode_geometry(verified) && binding.node_index != 0U &&
                binding.node_index < verified.inventory.nodes.size() &&
                binding.kind == ClassicStreamedUnicodeDataKind::Resource && binding.proof_index.has_value() &&
                *binding.proof_index < verified.resources.size(),
            "classic streamed Unicode extraction binding indexes");
    const auto& node = verified.inventory.nodes[binding.node_index];
    const auto& proof = verified.resources[*binding.proof_index];
    check_classic_streamed_proof(verified, proof);
    const auto& entry = proof.lookup_entry;
    require(!node.directory && !node.empty_without_resource && !node.path.empty() &&
                (entry.resource.flags == 0U || entry.resource.flags == 4U) && node.hash == entry.hash &&
                node.file == entry.resource,
            "classic streamed Unicode extraction binding identity");
    auto data = collect_classic_data_read_at(verified.source_extent, entry.resource, verified.codec,
                                             verified.logical_chunk, entry.hash, work, reader, decoder, checkpoint,
                                             still_pinned, data_cap, kStreamedClassicIngress);
    require(data.body.size() == node.file.logical && data.receipt == proof.observed,
            "classic streamed Unicode extraction second complete receipt");
    return data;
}
}  // namespace flitz::research::wim

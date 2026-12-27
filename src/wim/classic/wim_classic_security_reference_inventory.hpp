#pragma once

#include "wim_classic_data_bindings.hpp"
#include "wim_security_dentry_references.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

// Original narrow, distinct verification-only streamed relation for the
// independently observed security table and dentry-reference grammar. No
// RawInventory conversion, restore path, ACL application, authenticity or
// stock-format compatibility inference. The established reader is unchanged.
namespace flitz::research::wim {
static_assert(kSecurityReferenceDataEntries + 1U == kStreamedClassicIngress.entries);
static_assert(kSecurityReferenceResourceBytes == kClassicStreamMetadataMaximum);
static_assert(kSecurityReferenceSourceBytes == kStreamedClassicInputBytes);
static_assert(kSecurityReferenceSourceBytes == kStreamedClassicResourceBytes);
static_assert(kSecurityReferenceExpandedBytes == kStreamedClassicOutputBytes);
static_assert(kSecurityPrefixMetadataBytes == kClassicStreamMetadataMaximum);
static_assert(SecurityDentryReferenceBudget{}.records == kStreamedClassicPaths.records);
static_assert(SecurityDentryReferenceBudget{}.depth == kStreamedClassicPaths.depth);
static_assert(SecurityDentryReferenceBudget{}.name_bytes == kStreamedClassicPaths.name_bytes);
static_assert(SecurityDentryReferenceBudget{}.path_bytes == kStreamedClassicPaths.path_bytes);
static_assert(SecurityDentryReferenceBudget{}.retained_path_bytes == kStreamedClassicPaths.path_metadata_bytes);

struct ClassicStreamedSecurityReferenceReceipt {
    SecurityReferenceDataCensus references{};
    std::uint64_t source_extent{}, decoded_resource_bytes{};
    Codec codec{Codec::none};
    std::uint32_t logical_chunk{};
    std::size_t lookup_proofs{}, data_proofs{};
};
static_assert(!std::is_convertible_v<ClassicStreamedSecurityReferenceReceipt, RawInventory>);
static_assert(!std::is_convertible_v<ClassicStreamedSecurityReferenceReceipt, ClassicStreamedInventory>);

// Same trusted synchronous reader/decoder/checkpoint/pin contract as the
// existing streamed verifier. Reader already holds one immutable source.
// Directory parsing may inspect bounded packed offset-table geometry; no data
// payload stream/digest is attempted until the exact complete metadata body
// and its declared data-reference relation are admitted. No external sink or
// materialized destination names; no caller-supplied receipt or codec.
template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicStreamedSecurityReferenceReceipt verify_classic_streamed_security_references(
    std::uint64_t source_extent, ClassicStreamedInventoryScratch& work, Reader&& reader, Decoder&& decoder,
    Checkpoint&& checkpoint, PinCheck&& still_pinned, const ClassicStreamedInventoryBudget& budget = {}) {
    require(source_extent != 0U && source_extent <= kStreamedClassicInputBytes &&
                budget.metadata_bytes <= kClassicStreamMetadataMaximum &&
                budget.resource_logical_bytes <= kStreamedClassicResourceBytes &&
                budget.expanded_output_bytes <= kStreamedClassicOutputBytes,
            "classic streamed security reference budget");
    const auto pin = [&]() {
        require(std::invoke(still_pinned), "classic streamed security reference source continuity");
    };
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
            "classic streamed security reference profile");
    std::vector<Entry> data;
    std::optional<std::size_t> metadata_index;
    std::uint64_t resource_charge = 0U;
    // The existing directory acquisition independently validates lookup
    // geometry before these complete named resource charges and selection.
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        const auto flags = entry.resource.flags;
        require(entry.part == 1U && entry.refs != 0U && entry.resource.logical <= kClassicStreamMetadataMaximum,
                "classic streamed security reference resource extent");
        require(resource_charge <= budget.resource_logical_bytes &&
                    entry.resource.logical <= budget.resource_logical_bytes - resource_charge,
                "classic streamed security reference resource budget");
        resource_charge += entry.resource.logical;
        if (flags == 2U || flags == 6U) {
            require(!metadata_index.has_value() && entry.refs == 1U,
                    "classic streamed security reference metadata entry");
            require(entry.resource.logical <= budget.metadata_bytes,
                    "classic streamed security reference metadata budget");
            metadata_index = i;
        } else {
            require((flags == 0U || flags == 4U) && data.size() < kSecurityReferenceDataEntries,
                    "classic streamed security reference data entry");
            data.push_back(entry);
        }
    }
    require(metadata_index.has_value(), "classic streamed security reference metadata absent");
    const auto& selected = summary.entries[*metadata_index];
    ClassicResourceReceipt metadata_receipt{};
    SecurityReferenceDataCensus references{};
    {
        checked_checkpoint();
        auto metadata = collect_classic_metadata_read_at(
            source_extent, selected.resource, summary.codec, summary.logical_chunk, selected.hash, work.resource,
            reader, decoder, checkpoint, still_pinned, budget.metadata_bytes, kStreamedClassicIngress);
        require(metadata.body.size() == selected.resource.logical && metadata.receipt.digest == selected.hash &&
                    metadata.receipt.logical == selected.resource.logical &&
                    metadata.receipt.stored == selected.resource.stored.size,
                "classic streamed security reference metadata complete");
        metadata_receipt = metadata.receipt;
        check_classic_streamed_resource_proof(source_extent, summary.codec, summary.logical_chunk,
                                              {selected, metadata_receipt});
        checked_checkpoint();
        SecurityReferenceDataBudget relation;
        relation.unique_logical_bytes = budget.resource_logical_bytes - selected.resource.logical;
        relation.expanded_logical_bytes = budget.expanded_output_bytes;
        references = bind_security_dentry_data_references(metadata.body, data, relation);
        require(references.metadata.metadata_consistency == selected.hash && references.metadata.records > 1U &&
                    references.metadata.files == references.data_references &&
                    references.unique_data_resources == data.size() &&
                    references.unique_logical_bytes == resource_charge - selected.resource.logical &&
                    references.expanded_logical_bytes <= budget.expanded_output_bytes,
                "classic streamed security reference relation closure");
        // Metadata and descriptor bytes retire here, before any data payload
        // traversal. Only the bounded pure aggregate is retained.
    }
    ClassicStreamedSecurityReferenceReceipt result{
        references, source_extent, resource_charge, summary.codec, summary.logical_chunk, 0U, 0U};
    // Verify every unique data resource exactly in admitted lookup order,
    // reusing the existing independent eight-field resource proof geometry.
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
            ++result.data_proofs;
        }
        check_classic_streamed_resource_proof(source_extent, summary.codec, summary.logical_chunk, {entry, receipt});
        ++result.lookup_proofs;
    }
    require(result.lookup_proofs == summary.entries.size() && result.data_proofs == data.size() &&
                result.data_proofs == result.references.unique_data_resources &&
                result.data_proofs + 1U == result.lookup_proofs,
            "classic streamed security reference proof closure");
    checked_checkpoint();
    return result;
}
}  // namespace flitz::research::wim

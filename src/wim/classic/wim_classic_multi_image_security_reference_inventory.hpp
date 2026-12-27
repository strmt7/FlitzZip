#pragma once

#include "wim_classic_multi_image_inventory.hpp"
#include "wim_classic_security_reference_inventory.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <type_traits>
#include <vector>

// Original separate bounded multi-image security-reference verification-only
// aggregate. Each image has its own metadata/descriptor/index/name namespace.
// Only the counted data-resource relation spans images. No RawInventory,
// XML identity, restoration, security application, provider or authenticity.
namespace flitz::research::wim {
struct ClassicStreamedMultiImageSecurityReferenceReceipt {
    std::size_t images{}, records{}, directories{}, files{}, absent{}, present_references{};
    std::size_t descriptor_count{}, used_descriptors{}, unused_descriptors{}, maximum_record_depth{};
    std::size_t unique_data_resources{}, data_references{}, lookup_proofs{}, data_proofs{};
    std::uint64_t security_table_bytes{}, metadata_logical_bytes{}, unique_data_logical_bytes{};
    std::uint64_t decoded_resource_bytes{}, expanded_logical_bytes{}, retained_path_charge{}, chunks{};
    std::uint64_t source_extent{};
    Codec codec{Codec::none};
    std::uint32_t logical_chunk{};
};

static_assert(!std::is_convertible_v<ClassicStreamedMultiImageSecurityReferenceReceipt, RawInventory>);
static_assert(!std::is_convertible_v<ClassicStreamedMultiImageSecurityReferenceReceipt, ClassicStreamedInventory>);
static_assert(
    !std::is_convertible_v<ClassicStreamedMultiImageSecurityReferenceReceipt, ClassicStreamedMultiImageInventory>);
static_assert(
    !std::is_convertible_v<ClassicStreamedMultiImageSecurityReferenceReceipt, ClassicStreamedSecurityReferenceReceipt>);

// Same immutable synchronous non-reentrant ReadAt/decoder/checkpoint/pin and
// scratch contract as both existing streamed verifiers. Directory offset-table
// geometry may be acquired earlier; no unique data payload traversal until
// every metadata namespace and the complete global reference relation closes.
template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicStreamedMultiImageSecurityReferenceReceipt verify_classic_streamed_multi_image_security_references(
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
            "classic multi-image security reference budget");
    auto ingress = kStreamedClassicIngress;
    ingress.entries = budget.lookup_rows;
    ingress.total_chunks = budget.total_chunks;
    const auto pin = [&]() {
        require(std::invoke(still_pinned), "classic multi-image security reference source continuity");
    };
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
                  summary.logical_chunk == kClassicStreamChunk)) &&
                image_count <= summary.entries.size(),
            "classic multi-image security reference profile");

    // Complete all declared lookup charges before allocating any metadata
    // body. Prefix order is a private profile, not a normative WIM claim.
    std::set<Hash> hashes;
    std::vector<Entry> data;
    std::uint64_t resource_charge = 0U, metadata_charge = 0U, unique_charge = 0U, declared_expanded = 0U;
    std::uint64_t planned_chunks = 0U;
    std::size_t declared_refs = 0U;
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        const auto& resource = entry.resource;
        const auto flags = resource.flags;
        require(entry.part == 1U && entry.refs != 0U && !raw_metadata_detail::zero(entry.hash) &&
                    resource.logical != 0U && resource.logical <= kClassicStreamMetadataMaximum,
                "classic multi-image security reference resource extent");
        require(resource_charge <= budget.resource_logical_bytes &&
                    resource.logical <= budget.resource_logical_bytes - resource_charge,
                "classic multi-image security reference resource budget");
        resource_charge += resource.logical;
        if ((flags & 4U) != 0U) {
            require(summary.logical_chunk == kClassicStreamChunk,
                    "classic multi-image security reference chunk geometry");
            const auto planned = 1U + (resource.logical - 1U) / summary.logical_chunk;
            require(planned_chunks <= budget.total_chunks && planned <= budget.total_chunks - planned_chunks,
                    "classic multi-image security reference chunk budget");
            planned_chunks += planned;
        }
        if (i < image_count) {
            require((flags == 2U || flags == 6U) && entry.refs == 1U,
                    "classic multi-image security reference metadata prefix");
            require(resource.logical <= budget.metadata_resource_bytes,
                    "classic multi-image security reference metadata budget");
            metadata_charge += resource.logical;
        } else {
            require((flags == 0U || flags == 4U) && data.size() < kSecurityReferenceDataEntries,
                    "classic multi-image security reference data entry");
            require(declared_refs <= budget.records - image_count &&
                        static_cast<std::size_t>(entry.refs) <= budget.records - image_count - declared_refs,
                    "classic multi-image security reference declared refs");
            declared_refs += static_cast<std::size_t>(entry.refs);
            require(declared_expanded <= budget.expanded_output_bytes &&
                        resource.logical <= (budget.expanded_output_bytes - declared_expanded) / entry.refs,
                    "classic multi-image security reference expanded budget");
            declared_expanded += resource.logical * entry.refs;
            unique_charge += resource.logical;
        }
        require(hashes.insert(entry.hash).second, "classic multi-image security reference duplicate hash");
        if (i >= image_count)
            data.push_back(entry);
    }
    require(hashes.size() == summary.entries.size() && data.size() == summary.entries.size() - image_count &&
                metadata_charge <= resource_charge && unique_charge == resource_charge - metadata_charge,
            "classic multi-image security reference lookup closure");

    SecurityReferenceDataBudget relation;
    relation.unique_resources = data.size();
    relation.unique_logical_bytes = unique_charge;
    relation.expanded_logical_bytes = declared_expanded;
    security_dentry_detail::ResourceCounter counter(data, relation);
    ClassicStreamedMultiImageSecurityReferenceReceipt result{};
    result.source_extent = source_extent;
    result.codec = summary.codec;
    result.logical_chunk = summary.logical_chunk;
    result.decoded_resource_bytes = resource_charge;
    const auto checked_proof = [&](const Entry& entry, const ClassicResourceReceipt& receipt) {
        check_classic_streamed_resource_proof(source_extent, summary.codec, summary.logical_chunk, {entry, receipt});
        require(result.chunks <= planned_chunks && receipt.chunks <= planned_chunks - result.chunks,
                "classic multi-image security reference observed chunks");
        result.chunks += receipt.chunks;
        ++result.lookup_proofs;
    };
    constexpr auto table_cap = kClassicStreamedMultiImageMaximum * kSecurityPrefixEntries;
    for (std::size_t i = 0U; i < image_count; ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        require(result.records <= budget.records && image_count - i <= (budget.records - result.records) / 2U &&
                    result.retained_path_charge <= budget.retained_path_bytes,
                "classic multi-image security reference remaining budget");
        SecurityDentryReferenceBudget paths;
        paths.records = budget.records - result.records - 2U * (image_count - i - 1U);
        paths.retained_path_bytes = budget.retained_path_bytes - result.retained_path_charge;
        {
            auto metadata = collect_classic_metadata_read_at(
                source_extent, entry.resource, summary.codec, summary.logical_chunk, entry.hash, work.resource, reader,
                decoder, checkpoint, still_pinned, budget.metadata_resource_bytes, ingress);
            require(metadata.body.size() == entry.resource.logical,
                    "classic multi-image security reference metadata complete");
            checked_proof(entry, metadata.receipt);
            checked_checkpoint();
            // The walk owns a separate descriptor index, histogram, path,
            // alias and range graph for this image. Only the counted data
            // resource map survives across images.
            const auto local = security_dentry_detail::walk(metadata.body, paths, &counter);
            require(local.metadata_consistency == entry.hash && local.records > 1U && local.records <= paths.records &&
                        local.directories >= 1U && local.directories <= local.records &&
                        local.files == local.records - local.directories && local.absent <= local.records &&
                        local.descriptor_count <= kSecurityPrefixEntries && local.used <= local.descriptor_count &&
                        local.unused == local.descriptor_count - local.used && local.table_bytes >= 8U &&
                        local.table_bytes <= metadata.body.size() && local.maximum_record_depth <= paths.depth &&
                        local.retained_path_charge <= paths.retained_path_bytes,
                    "classic multi-image security reference metadata relation");
            std::size_t accounted = local.absent, used = 0U;
            for (std::size_t j = 0U; j < local.references.size(); ++j) {
                const auto n = local.references[j];
                if (j < local.descriptor_count) {
                    require(n <= local.records - accounted, "classic multi-image security reference local census");
                    accounted += n;
                    if (n != 0U)
                        ++used;
                } else {
                    require(n == 0U, "classic multi-image security reference histogram tail");
                }
            }
            require(accounted == local.records && used == local.used,
                    "classic multi-image security reference local closure");
            require(result.descriptor_count <= table_cap &&
                        local.descriptor_count <= table_cap - result.descriptor_count &&
                        result.security_table_bytes <= metadata_charge &&
                        local.table_bytes <= metadata_charge - result.security_table_bytes &&
                        result.metadata_logical_bytes <= metadata_charge &&
                        entry.resource.logical <= metadata_charge - result.metadata_logical_bytes,
                    "classic multi-image security reference aggregate table bound");
            result.records += local.records;
            result.directories += local.directories;
            result.files += local.files;
            result.absent += local.absent;
            result.present_references += local.records - local.absent;
            result.descriptor_count += local.descriptor_count;
            result.used_descriptors += local.used;
            result.unused_descriptors += local.unused;
            result.security_table_bytes += local.table_bytes;
            result.metadata_logical_bytes += entry.resource.logical;
            result.retained_path_charge += local.retained_path_charge;
            result.maximum_record_depth = std::max(result.maximum_record_depth, local.maximum_record_depth);
            ++result.images;
            // All metadata bytes and local descriptor/path/histogram state
            // retire at this scope boundary before any new body allocation.
        }
        checked_checkpoint();
    }
    // Complete all global data reference counts before even the first unique
    // data payload verification. No per-image or partial receipt is returned.
    require(result.images == image_count && result.lookup_proofs == image_count && result.records >= 2U * image_count &&
                result.records <= budget.records && result.directories >= image_count &&
                result.directories <= result.records && result.files == result.records - result.directories &&
                result.absent <= result.records && result.present_references == result.records - result.absent &&
                result.used_descriptors <= result.descriptor_count &&
                result.unused_descriptors == result.descriptor_count - result.used_descriptors &&
                result.security_table_bytes <= metadata_charge && result.metadata_logical_bytes == metadata_charge &&
                result.retained_path_charge <= budget.retained_path_bytes,
            "classic multi-image security reference aggregate metadata closure");
    const auto global = counter.finish_counts(result.files);
    require(global.unique_data_resources == data.size() && global.data_references == declared_refs &&
                global.data_references == result.files && global.data_references <= result.records - image_count &&
                global.unique_logical_bytes == unique_charge && global.expanded_logical_bytes == declared_expanded,
            "classic multi-image security reference global data closure");
    result.unique_data_resources = global.unique_data_resources;
    result.data_references = global.data_references;
    result.unique_data_logical_bytes = global.unique_logical_bytes;
    result.expanded_logical_bytes = global.expanded_logical_bytes;
    for (std::size_t i = image_count; i < summary.entries.size(); ++i) {
        checked_checkpoint();
        const auto& entry = summary.entries[i];
        const auto receipt = verify_classic_resource_read_at(source_extent, entry.resource, summary.codec,
                                                             summary.logical_chunk, entry.hash, work.resource, reader,
                                                             decoder, checkpoint, still_pinned, ingress);
        checked_proof(entry, receipt);
        ++result.data_proofs;
    }
    require(result.lookup_proofs == summary.entries.size() && result.data_proofs == data.size() &&
                result.data_proofs == result.unique_data_resources &&
                result.data_proofs + result.images == result.lookup_proofs && result.chunks == planned_chunks,
            "classic multi-image security reference proof closure");
    checked_checkpoint();
    return result;
}
}  // namespace flitz::research::wim

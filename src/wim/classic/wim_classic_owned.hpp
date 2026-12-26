#pragma once

#include "wim_raw_owned_decode.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <utility>
#include <vector>

// The original single-image classic input boundary. A selected internal
// decoder supplies only a compressed chunk's bytes; it does not choose the
// extent, resource, path or fallback. Stored data bypasses that decoder.
// Neither a decoder nor a checkpoint can publish the private result.
namespace flitz::research::wim {
inline constexpr std::uint64_t classic_owned_hard_bytes = UINT64_C(67108864);
inline constexpr std::uint64_t classic_owned_resource_bytes = UINT64_C(16777216);
inline constexpr std::uint32_t classic_owned_chunk_bytes = 32768U;

// Decode must synchronously return true only after filling the entire output
// span. The caller supplies the one selected trusted codec implementation;
// a false result is terminal, never an instruction to retry another codec.
// The internal caller must keep archive live and immutable throughout the\n// call; the trusted decoder and checkpoint
// must not mutate it or reenter.\n// Checkpoint has no retained state or access to the private resource storage.
template <typename Decode, typename Checkpoint>
[[nodiscard]] inline RawDecodedImage
decode_classic_image_owned(View archive, std::uint64_t max_owned_bytes, std::uint64_t max_resource_bytes,
                           Decode&& decode, Checkpoint&& checkpoint, const Limits& ingress = {},
                           const RawMetadataLimits& metadata = {}, const RawMetadataProfile& profile = {}) {
    const bool unicode = check_raw_metadata_profile(profile);
    require(archive.size() <= classic_owned_hard_bytes && max_owned_bytes <= classic_owned_hard_bytes &&
                max_resource_bytes <= classic_owned_hard_bytes,
            "classic owned image budget");
    check_raw_metadata_limits(metadata);
    auto bounded = metadata;
    bounded.output_bytes = std::min(bounded.output_bytes, max_owned_bytes);
    checkpoint();
    const auto summary = parse(archive, ingress);
    require(summary.image_count == 1U && ((summary.codec == Codec::none && summary.logical_chunk == 0U) ||
                                          ((summary.codec == Codec::xpress || summary.codec == Codec::lzx) &&
                                           summary.logical_chunk == classic_owned_chunk_bytes)),
            "classic owned image profile");
    RawInventory inventory;
    inventory.archive_guid = summary.archive_guid;
    std::map<Hash, raw_metadata_detail::Data> data;
    std::map<Hash, std::vector<Byte>> decoded;
    std::vector<Byte> metadata_body;
    std::uint64_t resource_charge = 0U;
    bool selected = false;
    // Admit the complete resource slate before the first decoder invocation.
    for (const auto& entry : summary.entries) {
        checkpoint();
        const auto flags = entry.resource.flags;
        require(entry.part == 1U && entry.refs != 0U && entry.resource.logical <= classic_owned_resource_bytes,
                "classic owned resource extent");
        require(resource_charge <= max_resource_bytes && entry.resource.logical <= max_resource_bytes - resource_charge,
                "classic owned resource budget");
        resource_charge += entry.resource.logical;
        if (flags == 2U || flags == 6U) {
            require(!selected && entry.refs == 1U, "classic owned metadata entry");
            selected = true;
            inventory.metadata = entry.resource;
        } else {
            require((flags == 0U || flags == 4U) &&
                        data.emplace(entry.hash, raw_metadata_detail::Data{entry.resource, entry.refs, 0U}).second,
                    "classic owned data entry");
        }
    }
    require(selected, "classic owned metadata absent");
    for (const auto& entry : summary.entries) {
        checkpoint();
        const auto expected = static_cast<std::size_t>(entry.resource.logical);
        const auto flags = entry.resource.flags;
        std::vector<Byte> body(expected);
        if (flags == 0U || flags == 2U) {
            const auto payload = extent(archive, entry.resource);
            require(payload.size() == body.size(), "classic raw resource extent");
            std::copy(payload.begin(), payload.end(), body.begin());
        } else {
            const auto chunks = chunk_plan(archive, entry.resource, summary.codec, summary.logical_chunk, ingress);
            std::size_t written = 0U;
            for (const auto& chunk : chunks) {
                checkpoint();
                require(chunk.logical != 0U && chunk.logical <= classic_owned_chunk_bytes && written <= body.size() &&
                            chunk.logical <= body.size() - written && chunk.stored.offset <= archive.size() &&
                            chunk.stored.size <= archive.size() - chunk.stored.offset,
                        "classic chunk extent");
                const auto payload = archive.subspan(static_cast<std::size_t>(chunk.stored.offset),
                                                     static_cast<std::size_t>(chunk.stored.size));
                auto output = std::span<Byte>(body).subspan(written, chunk.logical);
                if (chunk.compressed) {
                    require(payload.size() < output.size() && summary.codec != Codec::none,
                            "classic compressed chunk extent");
                    require(decode(summary.codec, payload, output), "classic compressed chunk refused");
                } else {
                    require(payload.size() == output.size(), "classic stored chunk extent");
                    std::copy(payload.begin(), payload.end(), output.begin());
                }
                written += output.size();
            }
            require(written == body.size(), "classic resource complete extent");
        }
        // The entire resource, including metadata, must match the lookup
        // hash from the same immutable view. This is format consistency,
        // never cryptographic authentication.
        require(legacy_sha1(body) == entry.hash, "legacy WIM resource digest mismatch");
        if (flags == 2U || flags == 6U)
            metadata_body = std::move(body);
        else
            require(decoded.emplace(entry.hash, std::move(body)).second, "classic owned data duplicate");
    }
    checkpoint();
    inventory =
        raw_metadata_detail::walk_inventory(std::move(inventory), std::move(data), metadata_body, bounded, profile);
    require(inventory.nodes.size() > 1U && inventory.nodes.front().path.empty() && inventory.nodes.front().directory &&
                inventory.output_bytes <= max_owned_bytes,
            "classic owned inventory");
    RawDecodedImage result;
    result.members.reserve(inventory.nodes.size() - 1U);
    for (std::size_t i = 1U; i < inventory.nodes.size(); ++i) {
        checkpoint();
        const auto& node = inventory.nodes[i];
        RawDecodedMember member{
            .path = node.path, .directory = node.directory, .modified_ticks = node.filetimes[2U], .bytes = {}};
        if (!node.directory) {
            if (node.empty_without_resource) {
                raw_metadata_detail::require_absent_empty_stream(node, unicode);
            } else {
                const auto body = decoded.find(node.hash);
                require(body != decoded.end() && body->second.size() == node.file.logical &&
                            result.logical_bytes <= max_owned_bytes &&
                            node.file.logical <= max_owned_bytes - result.logical_bytes,
                        "classic owned member extent");
                member.bytes = body->second;
                result.logical_bytes += member.bytes.size();
            }
        }
        result.members.push_back(std::move(member));
    }
    require(result.logical_bytes == inventory.output_bytes, "classic owned total");
    checkpoint();
    return result;
}
}  // namespace flitz::research::wim

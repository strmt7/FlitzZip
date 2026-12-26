#pragma once

#include "wim_raw_metadata.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Original first-party raw classic WIM payload extraction, with no external
// library or filesystem writes. The existing stricter metadata profile and
// complete same-view resource consistency gate are intentionally preserved.
namespace flitz::research::wim {
struct RawDecodedMember {
    std::string path;
    bool directory{};
    std::uint64_t modified_ticks{};
    std::vector<Byte> bytes;
};
struct RawDecodedImage {
    std::vector<RawDecodedMember> members;
    std::uint64_t logical_bytes{};
};

inline RawDecodedImage decode_raw_image_owned(View archive, std::uint64_t max_owned_bytes, const Limits& ingress = {},
                                              const RawMetadataLimits& metadata = {},
                                              const RawMetadataProfile& profile = {}) {
    const bool unicode = check_raw_metadata_profile(profile);
    constexpr std::uint64_t hard_owned = 64U * 1024U * 1024U;
    require(archive.size() <= hard_owned && max_owned_bytes <= hard_owned, "raw owned image budget");
    check_raw_metadata_limits(metadata);
    auto bounded = metadata;
    bounded.output_bytes = std::min(bounded.output_bytes, max_owned_bytes);
    // This verifies the actual archive and every raw lookup hash, then the
    // complete path/reference geometry. No returned bytes precede admission.
    const auto inventory = raw_inventory(archive, ingress, bounded, profile);
    require(inventory.nodes.size() > 1U && inventory.nodes.front().path.empty() && inventory.nodes.front().directory &&
                inventory.output_bytes <= max_owned_bytes,
            "raw owned image inventory");
    RawDecodedImage result;
    result.members.reserve(inventory.nodes.size() - 1U);
    for (std::size_t i = 1U; i < inventory.nodes.size(); ++i) {
        const auto& node = inventory.nodes[i];
        RawDecodedMember member{
            .path = node.path, .directory = node.directory, .modified_ticks = node.filetimes[2U], .bytes = {}};
        if (!node.directory) {
            if (node.empty_without_resource) {
                raw_metadata_detail::require_absent_empty_stream(node, unicode);
            } else {
                require(node.file.flags == 0U && node.file.stored.size == node.file.logical &&
                            result.logical_bytes <= max_owned_bytes &&
                            node.file.logical <= max_owned_bytes - result.logical_bytes,
                        "raw owned member extent");
                const auto body = extent(archive, node.file);
                require(body.size() == node.file.logical, "raw owned member size");
                // Own exact bytes rather than yielding an alias into the input.
                // No callback or path open occurs here.
                member.bytes.assign(body.begin(), body.end());
                result.logical_bytes += member.bytes.size();
            }
        }
        result.members.push_back(std::move(member));
    }
    require(result.logical_bytes == inventory.output_bytes, "raw owned image total");
    return result;
}
}  // namespace flitz::research::wim

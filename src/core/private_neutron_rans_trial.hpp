#pragma once

#include "core/byte_region.hpp"
#include "core/rans_block.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace flitzzip::private_neutron {

// The caller charges the existing HIP search workspace and every retained
// complete incumbent separately. This strict payload limit includes all bytes
// of the *candidate's* enclosing frame supplied by the caller. Zero means no
// candidate can improve this incumbent. No kind, archive version or writer
// activation is assigned here.
[[nodiscard]] inline std::size_t exclusive_payload_limit(std::size_t source_bytes, std::size_t incumbent_complete_bytes,
                                                         std::size_t candidate_envelope_bytes) {
    if (source_bytes == 0U || source_bytes > kMaxArchiveBlockBytes) {
        throw ArchiveError("private Neutron source extent is invalid");
    }
    if (candidate_envelope_bytes >= incumbent_complete_bytes) {
        return 0U;
    }
    return std::min(source_bytes, incumbent_complete_bytes - candidate_envelope_bytes);
}

struct VerifiedTrial {
    std::size_t complete_bytes;
    std::size_t payload_bytes;
    std::size_t used_model_words;
};

// Accept a complete owned result of the existing device encoder only after
// independent readback to caller-owned scratch. The original, candidate and
// used mutable regions must be live and disjoint. Loss/tie does not touch
// scratch or parse an unselected candidate; a malformed strict improvement
// throws, never silently retries or substitutes a CPU encoder. The caller
// retains candidate ownership and must separately enforce archive framing,
// CRC, version admission and publication. This private gate does not write
// an archive or provide any device-execution evidence.
[[nodiscard]] inline std::optional<VerifiedTrial>
verify_trial(std::span<const std::byte> original, std::span<const std::byte> candidate,
             std::size_t incumbent_complete_bytes, std::size_t candidate_envelope_bytes, std::span<std::byte> decoded,
             std::span<std::uint32_t> model_workspace) {
    const auto limit = exclusive_payload_limit(original.size(), incumbent_complete_bytes, candidate_envelope_bytes);
    if (candidate.size() >= limit) {
        return std::nullopt;
    }
    if (byte_regions_overlap(original, candidate)) {
        throw ArchiveError("private Neutron candidate overlaps its source");
    }
    const GpuRansBlockView view(candidate, static_cast<std::uint32_t>(original.size()));
    const auto words = view.model_workspace_words();
    if (decoded.size() != original.size() || model_workspace.size() < words ||
        byte_regions_overlap(original, decoded) ||
        byte_regions_overlap(original, std::as_bytes(model_workspace.first(words)))) {
        throw ArchiveError("private Neutron readback extent or source ownership is invalid");
    }
    view.decode(decoded, model_workspace);
    if (!std::ranges::equal(original, decoded)) {
        throw ArchiveError("private Neutron decoded bytes differ from the original");
    }
    // Exclusive limit proved this addition is strictly below the incumbent.
    return VerifiedTrial{candidate_envelope_bytes + candidate.size(), candidate.size(), words};
}

}  // namespace flitzzip::private_neutron

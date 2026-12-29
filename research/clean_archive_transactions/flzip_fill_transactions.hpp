#pragma once

// Explicit original bounded transaction facade using the existing ordinary
// v1 Raw/Fill writer and narrow v1/v3 reader. Default Raw APIs, targets and
// historical product formats remain independent. No native implementation,
// overwrite, authentication, durability or commercial packaging claim.
#include "flzip_raw_create.hpp"
#include "flzip_raw_extract.hpp"

#include <atomic>

namespace flitzzip::clean_fill_transactions {
namespace create = flitzzip::clean_raw_v1_create;
namespace extract = flitzzip::clean_raw_v1_extract;
namespace raw = flitzzip::clean_raw_v1_multi;

// Named peak dynamic body allowances for this fixed alternate policy, not
// RSS, stack, allocator overhead, the backend arena or caller archive bytes.
// Both producer working allocations are included during pack; subsequent
// verification keeps only the retained archive and one path-admission body.
inline constexpr std::size_t create_pack_named =
    2U * raw::max_logical + raw::max_member + 2U * raw::max_complete + raw::max_index + raw::footer_bytes;
inline constexpr std::size_t create_verify_named = create::max_named_body_bytes + raw::max_index + raw::footer_bytes;
inline constexpr std::size_t extract_named = raw::max_logical + raw::max_index + raw::footer_bytes;
static_assert(create_pack_named == 4316204U && create_verify_named == 3248840U && extract_named == 1067364U);

// The backend/root/state contracts are exactly those of the original Raw
// lifecycle. The stable live codec stop is disjoint from all caller spans,
// names, descriptors, states and backend arenas. It gates the pure codec
// phase (and preflight before source IO); backend.stop_requested governs
// owner-sensitive cancellation. A backend may observe the same atomic for
// end-to-end cancellation. No codec stop may authorize cleanup or retry
// on an unknown backend owner. No dynamic policy substitution is exposed.
[[nodiscard]] create::Status create_fill(create::Backend&, create::State&, std::span<const create::ExpectedSource>,
                                         const create::Parent& source, const create::Parent& destination,
                                         std::string_view final_leaf, const std::atomic_bool& stop) noexcept;

[[nodiscard]] extract::Status extract_fill(extract::Backend&, extract::State&, raw::View archive,
                                           std::span<const extract::ExpectedMember>, const extract::Parent&,
                                           std::string_view final_leaf, const std::atomic_bool& stop) noexcept;

}  // namespace flitzzip::clean_fill_transactions

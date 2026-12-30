#pragma once

// Original portable source/output handoff records. All values are invented
// or privately borrowed from a qualified owner. No native handle invocation,
// file, process, user path, output publication or product default is supplied.
#include "flzip_user_root_native_adapter_records.hpp"
#include "flzip_raw_create.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace create = flitzzip::clean_raw_v1_create;
inline constexpr std::size_t destination_chain_max = absolute_depth;
inline constexpr std::size_t destination_normal_max = 7U * destination_chain_max + 2U;
inline constexpr std::size_t destination_total_max = destination_normal_max + destination_chain_max;
inline constexpr std::size_t join_file_exclusion_max = max_owners - 1U;
static_assert(destination_chain_max == 16U && destination_total_max == 130U && join_file_exclusion_max == 544U &&
              max_native_owners == 548U);

struct JoinedFileWitness {
    Index index{no_node};
    std::uint64_t raw{};
    create::Identity identity{};
    bool operator==(const JoinedFileWitness&) const = default;
};
struct JoinedDirectoryWitness {
    Index index{no_node};
    std::uint64_t raw{};
    create::Identity identity{}, parent{};
    bool operator==(const JoinedDirectoryWitness&) const = default;
};
struct DestinationChain {
    std::array<Index, destination_chain_max> indices{};
    Index anchor{no_node};
    std::size_t count{};
    bool valid{};
};
struct JoinReceipt {
    bool admitted{};
    std::size_t file_identity_owners{}, raw_only_token_owners{}, destination_owners{}, exclusions{};
    bool operator==(const JoinReceipt&) const = default;
};
struct JoinTokenDigest {
    Outcome outcome{Outcome::known_refused};
    Digest digest{};
    std::size_t blocks{};
};

// Pure, typed private join predicates. The composer supplies its own exact
// retained source rows and repeats them; it does not accept a caller's
// replacement witness roster. These record helpers expose no live owner.
[[nodiscard]] DestinationChain derive_destination_chain(const Plan&, const SourceRoster&) noexcept;
[[nodiscard]] JoinReceipt verify_exact_join(const Plan&, const SourceRoster&, std::span<const JoinedFileWitness> held,
                                            std::span<const JoinedFileWitness> repeated,
                                            std::uint64_t held_process_token,
                                            std::span<const std::uint64_t> repeated_raw_only,
                                            std::span<const JoinedDirectoryWitness> destination) noexcept;
[[nodiscard]] bool join_distinct_output_owner(std::uint64_t raw, const create::Identity&,
                                              std::span<const JoinedFileWitness> source, std::uint64_t process_token,
                                              std::span<const JoinedDirectoryWitness> destination) noexcept;
// Domain-separated exact token digest; no raw handle or allocation padding.
[[nodiscard]] JoinTokenDigest canonical_join_token(const TokenIdentity&) noexcept;

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

#include "flzip_user_root_join_records.hpp"

#include <algorithm>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
bool raw_valid(std::uint64_t raw) noexcept {
    return raw != 0U && raw <= 0x7fffffffffffffffULL;
}
bool id_valid(const create::Identity& id) noexcept {
    return id.volume != 0U && (id.high != 0U || id.low != 0U);
}
bool distinct_sources(std::span<const JoinedFileWitness> rows, std::uint64_t token) noexcept {
    if (rows.empty() || rows.size() > max_source_only_owners || !raw_valid(token))
        return false;
    const auto volume = rows.front().identity.volume;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& row = rows[i];
        if (!raw_valid(row.raw) || row.raw == token || !id_valid(row.identity) || row.identity.volume != volume)
            return false;
        for (std::size_t j = 0U; j < i; ++j) {
            if (row.raw == rows[j].raw || row.identity == rows[j].identity)
                return false;
        }
    }
    return true;
}
}  // namespace

DestinationChain derive_destination_chain(const Plan& plan, const SourceRoster& roster) noexcept {
    if (!plan.ready() || !roster.ready_for(plan) || roster.count() == 0U || roster.count() > max_source_only_owners ||
        roster.count() >= plan.count() || plan.count() > max_owners || plan.destination() >= plan.absolute_count() ||
        roster.contains(plan.destination()))
        return {};
    DestinationChain result{};
    result.indices.fill(no_node);
    auto index = plan.destination();
    while (!roster.contains(index)) {
        if (index >= plan.absolute_count() || result.count == result.indices.size())
            return {};
        const auto node = plan.node(index);
        if (node.path.empty() || node.kind != Kind::directory ||
            (result.count == 0U ? node.access != Access::destination_directory : node.access != Access::ancestor) ||
            node.parent == no_node || node.parent >= index)
            return {};
        result.indices[result.count++] = index;
        index = node.parent;
    }
    if (result.count == 0U || result.count != plan.count() - roster.count())
        return {};
    result.anchor = index;
    if (plan.node(index).kind != Kind::directory && plan.node(index).kind != Kind::drive)
        return {};
    std::reverse(result.indices.begin(), result.indices.begin() + static_cast<std::ptrdiff_t>(result.count));
    result.valid = true;
    return result;
}

bool join_distinct_output_owner(std::uint64_t raw, const create::Identity& id,
                                std::span<const JoinedFileWitness> source, std::uint64_t token,
                                std::span<const JoinedDirectoryWitness> destination) noexcept {
    if (source.empty() || source.size() > max_source_only_owners || destination.size() > destination_chain_max ||
        !raw_valid(token) || !raw_valid(raw) || raw == token || !id_valid(id) ||
        id.volume != source.front().identity.volume)
        return false;
    for (const auto& seen : source) {
        if (seen.raw == raw || seen.identity == id)
            return false;
    }
    for (const auto& seen : destination) {
        if (seen.raw == raw || seen.identity == id)
            return false;
    }
    return true;
}

JoinReceipt verify_exact_join(const Plan& plan, const SourceRoster& roster, std::span<const JoinedFileWitness> held,
                              std::span<const JoinedFileWitness> repeated, std::uint64_t held_token,
                              std::span<const std::uint64_t> repeated_raw_only,
                              std::span<const JoinedDirectoryWitness> destination) noexcept {
    const auto chain = derive_destination_chain(plan, roster);
    if (!chain.valid || held.size() != roster.count() || repeated.size() != held.size() ||
        repeated_raw_only.size() != 1U || repeated_raw_only.front() != held_token ||
        !distinct_sources(held, held_token) || destination.size() != chain.count)
        return {};
    create::Identity anchor{};
    for (std::size_t i = 0U; i < held.size(); ++i) {
        if (held[i].index != roster.index(i) || held[i] != repeated[i])
            return {};
        if (held[i].index == chain.anchor)
            anchor = held[i].identity;
    }
    if (!id_valid(anchor))
        return {};
    auto parent = anchor;
    for (std::size_t i = 0U; i < destination.size(); ++i) {
        const auto& row = destination[i];
        if (row.index != chain.indices[i] || row.parent != parent ||
            !join_distinct_output_owner(row.raw, row.identity, held, held_token, destination.first(i)))
            return {};
        parent = row.identity;
    }
    const auto exclusions = held.size() + destination.size() - 1U;
    if (exclusions > join_file_exclusion_max)
        return {};
    return {true, held.size(), 1U, destination.size(), exclusions};
}

JoinTokenDigest canonical_join_token(const TokenIdentity& token) noexcept {
    const auto n = token.sid.length;
    const auto& bytes = token.sid.bytes;
    if (n < 8U || n > bytes.size() || bytes[0] != Byte{1U})
        return {};
    const auto count = std::to_integer<std::size_t>(bytes[1]);
    if (count > 15U || n != 8U + count * 4U)
        return {};
    for (std::size_t i = n; i < bytes.size(); ++i) {
        if (bytes[i] != Byte{})
            return {};
    }
    constexpr std::size_t cap = 4U + 2U + sid_bytes + 3U * 8U;
    static_assert(cap == 98U);
    std::array<Byte, cap> canonical{};
    canonical[0] = Byte{0x46U};
    canonical[1] = Byte{0x4cU};
    canonical[2] = Byte{0x5aU};
    canonical[3] = Byte{0x4aU};
    canonical[4] = static_cast<Byte>(n & 255U);
    canonical[5] = static_cast<Byte>(n >> 8U);
    std::copy_n(bytes.begin(), n, canonical.begin() + 6);
    auto at = n + 6U;
    for (auto v : {token.token, token.authentication, token.modified}) {
        for (unsigned i = 0U; i < 8U; ++i) {
            canonical[at++] = static_cast<Byte>(v & 255U);
            v >>= 8U;
        }
    }
    StreamHash hash;
    if (at > canonical.size() || !hash.begin(at) || !hash.update(View(canonical).first(at)))
        return {Outcome::unknown, {}, 0U};
    const auto result = hash.finish(true);
    const auto blocks = hash.blocks();
    if (result.outcome != Outcome::known_ok || blocks < 1U || blocks > 2U || !hash.retire())
        return {Outcome::unknown, {}, 0U};
    return {Outcome::known_ok, result.digest, blocks};
}

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

#pragma once
#include "wim_legacy_sha1.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Private narrow raw metadata inventory. No path is opened, normalized into
// a Windows filesystem object, extracted or published. Unsupported valid
// profiles are deliberately held, not a general classic-WIM parity claim.
namespace flitz::research::wim {
struct RawMetadataLimits {
    std::size_t records = 65536U;
    std::size_t depth = 256U;
    std::size_t name_bytes = 254U;  // Counted UTF16 bytes, not Windows characters.
    std::size_t path_bytes = 32768U;
    std::uint64_t path_metadata_bytes = UINT64_C(67108864);
    std::uint64_t output_bytes = UINT64_C(68719476736);
};
inline void check_raw_metadata_limits(const RawMetadataLimits& limits) {
    constexpr RawMetadataLimits hard{};
    require(limits.records <= hard.records && limits.depth <= hard.depth && limits.name_bytes <= hard.name_bytes &&
                limits.path_bytes <= hard.path_bytes && limits.path_metadata_bytes <= hard.path_metadata_bytes &&
                limits.output_bytes <= hard.output_bytes,
            "raw metadata hard limit");
}
struct RawNode {
    std::size_t offset{}, extent{}, depth{};
    std::uint32_t attributes{}, security_id{};
    std::uint64_t child{};
    std::array<std::uint64_t, 3U> filetimes{};
    Hash hash{};
    std::string long_name, short_name, path;
    Resource file{};
    bool directory{};
};
struct RawInventory {
    std::array<Byte, 16U> archive_guid{};
    Resource metadata{};
    std::vector<RawNode> nodes;  // Root is first, not an extractable entry.
    std::uint64_t output_bytes{}, retained_path_charge{};
};

namespace raw_metadata_detail {
inline bool disjoint(const std::map<std::size_t, std::size_t>& ranges, std::size_t lo, std::size_t hi) {
    if (lo >= hi)
        return false;
    const auto next = ranges.lower_bound(lo);
    if (next != ranges.end() && next->first < hi)
        return false;
    if (next != ranges.begin()) {
        auto prior = next;
        --prior;
        if (prior->second > lo)
            return false;
    }
    return true;
}
inline std::string folded(std::string_view input) {
    std::string out(input);
    for (auto& c : out)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    return out;
}
inline bool safe_component(std::string_view input) {
    if (input.empty() || input == "." || input == ".." || input.back() == '.' || input.back() == ' ')
        return false;
    constexpr std::string_view forbidden = "<>:\"/\\|?*";
    for (const auto c : input)
        if (c < ' ' || c > '~' || forbidden.find(c) != std::string_view::npos)
            return false;
    auto stem = input.substr(0U, input.find('.'));
    while (!stem.empty() && (stem.back() == ' ' || stem.back() == '.'))
        stem.remove_suffix(1U);
    const auto key = folded(stem);
    if (key == "CON" || key == "PRN" || key == "AUX" || key == "NUL" || key == "CONIN$" || key == "CONOUT$")
        return false;
    if (key.size() == 4U && (key.starts_with("COM") || key.starts_with("LPT")) && key[3] >= '1' && key[3] <= '9')
        return false;
    return true;
}
inline std::string counted_name(View record, std::size_t offset, std::size_t length) {
    require(length % 2U == 0U && offset <= record.size() && length <= record.size() - offset &&
                record.size() - offset - length >= 2U,
            "raw name extent");
    require(get(record, offset + length, 2U) == 0U, "raw name terminator");
    std::string out;
    out.reserve(length / 2U);
    for (std::size_t i = 0U; i < length; i += 2U) {
        const auto value = get(record, offset + i, 2U);
        require(value >= 32U && value <= 126U, "raw ASCII name profile held");
        out.push_back(static_cast<char>(value));
    }
    return out;
}
inline bool zero(View bytes) {
    return std::all_of(bytes.begin(), bytes.end(), [](Byte b) { return b == 0U; });
}
struct Task {
    std::size_t offset, depth, parent;
    bool root;
};
struct Data {
    Resource resource{};
    std::uint32_t refs{}, seen{};
};
inline RawInventory walk_inventory(RawInventory result, std::map<Hash, Data> data, View metadata,
                                   const RawMetadataLimits& policy) {
    require(metadata.size() >= 8U && get(metadata, 0U, 4U) == 8U && get(metadata, 4U, 4U) == 0U,
            "raw security table held");
    std::map<std::size_t, std::size_t> ranges{{0U, 8U}};
    std::set<std::size_t> scheduled{8U};
    std::deque<Task> pending{{8U, 0U, 0U, true}};
    while (!pending.empty()) {
        const auto task = pending.front();
        pending.pop_front();
        require(task.depth <= policy.depth, "raw metadata depth limit");
        require(task.offset >= 8U && task.offset % 8U == 0U && task.offset <= metadata.size() &&
                    metadata.size() - task.offset >= 8U,
                "raw child offset");
        require(disjoint(ranges, task.offset, task.offset + 8U), "raw list overlap");
        auto cursor = task.offset;
        std::size_t list_records = 0U;
        std::map<std::string, std::size_t> aliases;
        for (;;) {
            require(cursor <= metadata.size() && metadata.size() - cursor >= 8U, "raw list terminator absent");
            const auto length64 = get(metadata, cursor, 8U);
            if (length64 == 0U) {
                cursor += 8U;
                break;
            }
            require(length64 >= 104U && length64 % 8U == 0U && length64 <= metadata.size() - cursor,
                    "raw dentry extent");
            const auto length = static_cast<std::size_t>(length64);
            const auto end = cursor + length;
            require(disjoint(ranges, cursor, end), "raw list overlap");
            require(result.nodes.size() < policy.records, "raw metadata record limit");
            const auto record = metadata.subspan(cursor, length);
            RawNode node;
            node.offset = cursor;
            node.extent = length;
            node.depth = task.depth;
            node.attributes = static_cast<std::uint32_t>(get(record, 8U, 4U));
            node.security_id = static_cast<std::uint32_t>(get(record, 12U, 4U));
            node.child = get(record, 16U, 8U);
            require(node.security_id == UINT32_MAX, "raw security reference held");
            require(zero(record.subspan(24U, 16U)) && zero(record.subspan(84U, 4U)), "raw reserved dentry held");
            for (std::size_t t = 0U; t < 3U; ++t)
                node.filetimes[t] = get(record, 40U + 8U * t, 8U);
            std::copy_n(record.begin() + 64, node.hash.size(), node.hash.begin());
            require(get(record, 88U, 8U) == 0U, "raw hardlink/reparse held");
            require(get(record, 96U, 2U) == 0U, "raw named streams held");
            require(node.attributes == 16U || node.attributes == 32U, "raw attributes held");
            node.directory = node.attributes == 16U;
            const auto short_bytes = static_cast<std::size_t>(get(record, 98U, 2U));
            const auto long_bytes = static_cast<std::size_t>(get(record, 100U, 2U));
            require(short_bytes % 2U == 0U && long_bytes % 2U == 0U && short_bytes <= policy.name_bytes &&
                        long_bytes <= policy.name_bytes,
                    "raw name extent");
            require(long_bytes <= record.size() - 102U && record.size() - 102U - long_bytes >= 2U, "raw name extent");
            const auto after_long = 102U + long_bytes + 2U;
            auto used = after_long;
            if (short_bytes != 0U) {
                require(short_bytes <= record.size() - after_long && record.size() - after_long - short_bytes >= 2U,
                        "raw name extent");
                used += short_bytes + 2U;
            }
            require(record.size() - used < 8U, "raw name extent");
            // Count decoded ASCII names and their temporary folded alias copies
            // before allocating them. Each raw UTF16 byte counts one such byte.
            const auto name_charge = static_cast<std::uint64_t>(long_bytes) + short_bytes;
            require(result.retained_path_charge <= policy.path_metadata_bytes &&
                        name_charge <= policy.path_metadata_bytes - result.retained_path_charge,
                    "raw retained path limit");
            result.retained_path_charge += name_charge;
            node.long_name = counted_name(record, 102U, long_bytes);
            if (short_bytes != 0U)
                node.short_name = counted_name(record, after_long, short_bytes);
            require(zero(record.subspan(used)), "raw dentry padding");
            if (task.root) {
                require(list_records == 0U && node.directory && node.long_name.empty() && node.short_name.empty() &&
                            length == 104U,
                        "raw root entry shape");
            } else {
                require(task.parent < result.nodes.size(), "raw parent identity");
                require(safe_component(node.long_name) && (node.short_name.empty() || safe_component(node.short_name)),
                        "raw unsafe name");
                const auto claim_alias = [&](std::string_view name) {
                    const auto [it, inserted] = aliases.emplace(folded(name), cursor);
                    require(inserted || it->second == cursor, "raw sibling alias");
                };
                claim_alias(node.long_name);
                if (!node.short_name.empty())
                    claim_alias(node.short_name);
                const auto& parent = result.nodes[task.parent].path;
                const auto sep = parent.empty() ? std::size_t{0U} : std::size_t{1U};
                require(parent.size() <= policy.path_bytes && sep <= policy.path_bytes - parent.size() &&
                            node.long_name.size() <= policy.path_bytes - parent.size() - sep,
                        "raw path extent");
                const auto path_size = parent.size() + sep + node.long_name.size();
                const auto charge = 4U * static_cast<std::uint64_t>(path_size);
                require(result.retained_path_charge <= policy.path_metadata_bytes &&
                            charge <= policy.path_metadata_bytes - result.retained_path_charge,
                        "raw retained path limit");
                result.retained_path_charge += charge;
                node.path = parent;
                if (sep != 0U)
                    node.path.push_back('/');
                node.path += node.long_name;
            }
            const auto own = result.nodes.size();
            if (node.directory) {
                require(zero(node.hash) && node.child >= 8U && node.child % 8U == 0U && node.child <= metadata.size() &&
                            metadata.size() - node.child >= 8U,
                        "raw directory geometry");
                const auto child = static_cast<std::size_t>(node.child);
                require(scheduled.insert(child).second, "raw child reuse");
                require(scheduled.size() <= policy.records && task.depth < policy.depth, "raw metadata child limit");
                pending.push_back({child, task.depth + 1U, own, false});
            } else {
                require(node.child == 0U, "raw file child offset");
                const auto it = data.find(node.hash);
                require(it != data.end(), "raw data hash missing");
                auto& referenced = it->second;
                require(referenced.seen < referenced.refs, "raw data reference count");
                ++referenced.seen;
                node.file = referenced.resource;
                require(result.output_bytes <= policy.output_bytes &&
                            node.file.logical <= policy.output_bytes - result.output_bytes,
                        "raw output limit");
                result.output_bytes += node.file.logical;
            }
            result.nodes.push_back(std::move(node));
            ++list_records;
            cursor = end;
        }
        if (task.root)
            require(list_records == 1U, "raw root entry shape");
        require(disjoint(ranges, task.offset, cursor), "raw list overlap");
        ranges.emplace(task.offset, cursor);
    }
    std::size_t covered = 0U;
    for (const auto& [lo, hi] : ranges) {
        require(lo == covered && hi >= lo, "raw metadata closure");
        covered = hi;
    }
    require(covered == metadata.size(), "raw metadata closure");
    require(result.nodes.size() > 1U, "raw inventory empty");
    for (const auto& [hash, entry] : data) {
        (void)hash;
        require(entry.seen == entry.refs, "raw lookup reference closure");
    }
    return result;
}
}  // namespace raw_metadata_detail

inline RawInventory raw_inventory(View archive, const Limits& limits = {}, const RawMetadataLimits& policy = {}) {
    using namespace raw_metadata_detail;
    check_raw_metadata_limits(policy);
    // Actual legacy digest gate internally calls the original R3 parser on
    // this same immutable raw archive. No caller-supplied Summary.
    const auto summary = verify_raw_lookup(archive, limits);
    require(summary.image_count == 1U && summary.codec == Codec::none, "raw metadata archive profile held");
    RawInventory result;
    result.archive_guid = summary.archive_guid;
    std::map<Hash, Data> data;
    bool selected = false;
    for (const auto& entry : summary.entries) {
        if (entry.resource.flags == 2U) {
            require(!selected && entry.refs == 1U, "raw metadata entry profile held");
            selected = true;
            result.metadata = entry.resource;
        } else {
            require(entry.resource.flags == 0U && data.emplace(entry.hash, Data{entry.resource, entry.refs, 0U}).second,
                    "raw data entry profile held");
        }
    }
    require(selected, "raw metadata entry absent");
    const auto metadata = extent(archive, result.metadata);
    return walk_inventory(std::move(result), std::move(data), metadata, policy);
}
}  // namespace flitz::research::wim

#pragma once

#include "wim/classic/wim_raw_metadata.hpp"
#include "wim_security_table_prefix.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>

// Original private security-index census. This is not a full metadata or
// resource inventory, access check, ACL application, or product route.
namespace flitz::research::wim {
struct SecurityDentryReferenceBudget {
    std::size_t records = 16384U;
    std::size_t depth = 256U;
    std::size_t name_bytes = 254U;
    std::size_t path_bytes = 32768U;
    std::uint64_t retained_path_bytes = UINT64_C(16777216);
};

struct SecurityDentryReferenceReceipt {
    std::size_t table_bytes{}, descriptor_count{};
    std::size_t records{}, directories{}, files{}, absent{}, used{}, unused{};
    std::size_t maximum_record_depth{};
    std::uint64_t retained_path_charge{};
    std::array<std::size_t, kSecurityPrefixEntries> references{};
    Hash table_consistency{};
    Hash metadata_consistency{};
};
static_assert(!std::is_convertible_v<SecurityDentryReferenceReceipt, RawInventory>);

namespace security_dentry_detail {
struct Task {
    std::size_t offset{}, depth{}, parent_path_bytes{};
    bool root{};
};
inline void charge(std::uint64_t& used, std::uint64_t amount, std::uint64_t cap) {
    require(used <= cap && amount <= cap - used, "security dentry retained path limit");
    used += amount;
}
}  // namespace security_dentry_detail

// Trusted immutable synchronous metadata bytes only; no caller-supplied prefix
// receipt, data lookup, resource digest proof, or partial result.
[[nodiscard]] inline SecurityDentryReferenceReceipt
observe_security_dentry_references(View metadata, const SecurityDentryReferenceBudget& policy = {}) {
    using namespace security_dentry_detail;
    constexpr SecurityDentryReferenceBudget hard{};
    require(policy.records <= hard.records && policy.depth <= hard.depth && policy.name_bytes <= hard.name_bytes &&
                policy.path_bytes <= hard.path_bytes && policy.retained_path_bytes <= hard.retained_path_bytes,
            "security dentry budget");
    const auto prefix = observe_security_table_prefix(metadata);
    const auto table = prefix.root_offset;
    require(table == prefix.table_bytes && table >= 8U && prefix.entry_count <= kSecurityPrefixEntries,
            "security dentry prefix receipt");
    SecurityDentryReferenceReceipt result{};
    result.table_bytes = table;
    result.descriptor_count = prefix.entry_count;
    result.table_consistency = prefix.legacy_consistency;
    std::map<std::size_t, std::size_t> ranges{{0U, table}};
    std::set<std::size_t> scheduled{table};
    std::deque<Task> pending{{table, 0U, 0U, true}};
    while (!pending.empty()) {
        const auto task = pending.front();
        pending.pop_front();
        require(task.depth <= policy.depth, "security dentry depth limit");
        require(task.offset >= table && task.offset % 8U == 0U && task.offset <= metadata.size() &&
                    metadata.size() - task.offset >= 8U,
                "security dentry child offset");
        require(raw_metadata_detail::disjoint(ranges, task.offset, task.offset + 8U), "security dentry list overlap");
        auto cursor = task.offset;
        std::size_t list_records = 0U;
        std::map<std::string, std::size_t> aliases;
        for (;;) {
            require(cursor <= metadata.size() && metadata.size() - cursor >= 8U,
                    "security dentry list terminator absent");
            const auto length64 = get(metadata, cursor, 8U);
            if (length64 == 0U) {
                cursor += 8U;
                break;
            }
            require(length64 >= 104U && length64 % 8U == 0U && length64 <= metadata.size() - cursor,
                    "security dentry extent");
            const auto length = static_cast<std::size_t>(length64);
            const auto end = cursor + length;
            require(raw_metadata_detail::disjoint(ranges, cursor, end), "security dentry list overlap");
            require(result.records < policy.records, "security dentry record limit");
            const auto record = metadata.subspan(cursor, length);
            const auto attributes = get(record, 8U, 4U);
            const auto security_id = get(record, 12U, 4U);
            const auto child64 = get(record, 16U, 8U);
            if (security_id == UINT32_MAX) {
                ++result.absent;
            } else {
                require(security_id < result.descriptor_count, "security dentry reference index");
                auto& references = result.references[static_cast<std::size_t>(security_id)];
                require(references < policy.records, "security dentry reference bound");
                ++references;
            }
            require(raw_metadata_detail::zero(record.subspan(24U, 16U)) &&
                        raw_metadata_detail::zero(record.subspan(84U, 4U)),
                    "security dentry reserved");
            require(get(record, 88U, 8U) == 0U, "security dentry hardlink/reparse");
            require(get(record, 96U, 2U) == 0U, "security dentry named streams");
            require(attributes == 16U || attributes == 32U, "security dentry attributes");
            const bool directory = attributes == 16U;
            const auto short_bytes = static_cast<std::size_t>(get(record, 98U, 2U));
            const auto long_bytes = static_cast<std::size_t>(get(record, 100U, 2U));
            require(short_bytes % 2U == 0U && long_bytes % 2U == 0U && short_bytes <= policy.name_bytes &&
                        long_bytes <= policy.name_bytes,
                    "security dentry name extent");
            require(long_bytes <= record.size() - 102U && record.size() - 102U - long_bytes >= 2U,
                    "security dentry name extent");
            const auto after_long = 102U + long_bytes + 2U;
            auto used = after_long;
            if (short_bytes != 0U) {
                require(short_bytes <= record.size() - after_long && record.size() - after_long - short_bytes >= 2U,
                        "security dentry name extent");
                used += short_bytes + 2U;
            }
            require(record.size() - used < 8U, "security dentry name extent");
            charge(result.retained_path_charge, static_cast<std::uint64_t>(long_bytes) + short_bytes,
                   policy.retained_path_bytes);
            const auto long_name = raw_metadata_detail::counted_name(record, 102U, long_bytes);
            const auto short_name =
                short_bytes == 0U ? std::string{} : raw_metadata_detail::counted_name(record, after_long, short_bytes);
            require(raw_metadata_detail::zero(record.subspan(used)), "security dentry padding");
            std::size_t path_size = 0U;
            if (task.root) {
                require(list_records == 0U && directory && long_name.empty() && short_name.empty() && length == 104U,
                        "security dentry root shape");
            } else {
                require(raw_metadata_detail::safe_component(long_name) &&
                            (short_name.empty() || raw_metadata_detail::safe_component(short_name)),
                        "security dentry unsafe name");
                const auto claim = [&](std::string_view name) {
                    const auto [it, inserted] = aliases.emplace(raw_metadata_detail::folded(name), cursor);
                    require(inserted || it->second == cursor, "security dentry sibling alias");
                };
                claim(long_name);
                if (!short_name.empty())
                    claim(short_name);
                const auto parent = task.parent_path_bytes;
                const auto sep = parent == 0U ? std::size_t{0U} : std::size_t{1U};
                require(parent <= policy.path_bytes && sep <= policy.path_bytes - parent &&
                            long_name.size() <= policy.path_bytes - parent - sep,
                        "security dentry path extent");
                path_size = parent + sep + long_name.size();
                charge(result.retained_path_charge, 4U * static_cast<std::uint64_t>(path_size),
                       policy.retained_path_bytes);
            }
            if (directory) {
                require(raw_metadata_detail::zero(record.subspan(64U, 20U)) && child64 >= table && child64 % 8U == 0U &&
                            child64 <= metadata.size() && metadata.size() - child64 >= 8U,
                        "security dentry directory geometry");
                const auto child = static_cast<std::size_t>(child64);
                require(scheduled.insert(child).second, "security dentry child reuse");
                require(scheduled.size() <= policy.records && task.depth < policy.depth, "security dentry child limit");
                pending.push_back({child, task.depth + 1U, path_size, false});
                ++result.directories;
            } else {
                require(child64 == 0U, "security dentry file child");
                require(!raw_metadata_detail::zero(record.subspan(64U, 20U)), "security dentry file hash");
                ++result.files;
            }
            ++result.records;
            ++list_records;
            result.maximum_record_depth = std::max(result.maximum_record_depth, task.depth);
            cursor = end;
        }
        if (task.root)
            require(list_records == 1U, "security dentry root shape");
        require(raw_metadata_detail::disjoint(ranges, task.offset, cursor), "security dentry list overlap");
        ranges.emplace(task.offset, cursor);
    }
    std::size_t covered = 0U;
    for (const auto& [lo, hi] : ranges) {
        require(lo == covered && hi >= lo, "security dentry metadata closure");
        covered = hi;
    }
    require(covered == metadata.size(), "security dentry metadata closure");
    require(result.records > 1U && result.directories <= result.records &&
                result.files == result.records - result.directories && result.absent <= result.records,
            "security dentry inventory shape");
    auto accounted = result.absent;
    for (std::size_t i = 0U; i < result.descriptor_count; ++i) {
        const auto references = result.references[i];
        require(references <= result.records - accounted, "security dentry reference closure");
        accounted += references;
        if (references == 0U)
            ++result.unused;
        else
            ++result.used;
    }
    require(accounted == result.records && result.used + result.unused == result.descriptor_count,
            "security dentry reference closure");
    result.metadata_consistency = legacy_sha1(metadata);
    return result;
}
}  // namespace flitz::research::wim

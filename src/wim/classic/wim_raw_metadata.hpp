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
// The existing ASCII-only profile has no provider callback and admits no
// zero-hash file sentinel. The explicit successor accepts well-formed UTF16
// names and an absent unnamed stream, under one trusted internal destination
// name policy. Callbacks are synchronous, deterministic, non-reentrant and
// cannot publish or mutate the input; comparison must be a strict total order
// on case-insensitive alias equivalence classes.
enum class RawMetadataProfileKind : std::uint8_t {
    ascii_only,
    unicode_names_and_empty_files,
    unicode_names_empty_and_ordinary_attributes,
};
using RawUtf8ComponentCheck = bool (*)(std::string_view);
using RawUtf16AliasCompare = int (*)(std::u16string_view, std::u16string_view);
struct RawMetadataProfile {
    RawMetadataProfileKind kind = RawMetadataProfileKind::ascii_only;
    RawUtf8ComponentCheck component = nullptr;
    RawUtf16AliasCompare compare = nullptr;
};
inline bool check_raw_metadata_profile(const RawMetadataProfile& profile) {
    if (profile.kind == RawMetadataProfileKind::ascii_only) {
        require(profile.component == nullptr && profile.compare == nullptr, "raw metadata profile callbacks");
        return false;
    }
    require((profile.kind == RawMetadataProfileKind::unicode_names_and_empty_files ||
             profile.kind == RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes) &&
                profile.component != nullptr && profile.compare != nullptr,
            "raw metadata profile callbacks");
    return true;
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
    bool empty_without_resource{};
};
struct RawInventory {
    std::array<Byte, 16U> archive_guid{};
    Resource metadata{};
    std::vector<RawNode> nodes;  // Root is first, not an extractable entry.
    std::uint64_t output_bytes{}, retained_path_charge{};
};

namespace raw_metadata_detail {
// Narrow metadata-only Windows attribute vocabulary. This does not authorize
// restoring attributes, changing security, or invoking an extraction backend.
[[nodiscard]] constexpr bool ordinary_attributes(std::uint32_t attributes) noexcept {
    constexpr std::uint32_t ordinary = UINT32_C(0x2037);
    return attributes == UINT32_C(0x80) || (attributes != 0U && (attributes & ~ordinary) == 0U);
}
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
struct Utf16Name {
    std::string utf8;
    std::u16string units;
};
inline void append_utf8_scalar(std::string& out, std::uint32_t scalar) {
    const auto emit = [&out](std::uint32_t byte) {
        out.push_back(static_cast<char>(static_cast<unsigned char>(byte)));
    };
    if (scalar <= 0x7fU) {
        emit(scalar);
    } else if (scalar <= 0x7ffU) {
        emit(0xc0U | (scalar >> 6U));
        emit(0x80U | (scalar & 0x3fU));
    } else if (scalar <= 0xffffU) {
        emit(0xe0U | (scalar >> 12U));
        emit(0x80U | ((scalar >> 6U) & 0x3fU));
        emit(0x80U | (scalar & 0x3fU));
    } else {
        emit(0xf0U | (scalar >> 18U));
        emit(0x80U | ((scalar >> 12U) & 0x3fU));
        emit(0x80U | ((scalar >> 6U) & 0x3fU));
        emit(0x80U | (scalar & 0x3fU));
    }
}
inline Utf16Name counted_unicode_name(View record, std::size_t offset, std::size_t length) {
    constexpr RawMetadataLimits hard{};
    require(length % 2U == 0U && length <= hard.name_bytes && offset <= record.size() &&
                length <= record.size() - offset && record.size() - offset - length >= 2U,
            "raw name extent");
    require(get(record, offset + length, 2U) == 0U, "raw name terminator");
    Utf16Name out;
    const auto units = length / 2U;
    out.utf8.reserve(3U * units);
    out.units.reserve(units);
    for (std::size_t i = 0U; i < length; i += 2U) {
        const auto first = static_cast<std::uint32_t>(get(record, offset + i, 2U));
        require(first != 0U, "raw Unicode name NUL");
        out.units.push_back(static_cast<char16_t>(first));
        auto scalar = first;
        if (first >= 0xd800U && first <= 0xdbffU) {
            require(length - i >= 4U, "raw Unicode name surrogate");
            const auto second = static_cast<std::uint32_t>(get(record, offset + i + 2U, 2U));
            require(second >= 0xdc00U && second <= 0xdfffU, "raw Unicode name surrogate");
            out.units.push_back(static_cast<char16_t>(second));
            i += 2U;
            scalar = 0x10000U + ((first - 0xd800U) << 10U) + second - 0xdc00U;
        } else {
            require(first < 0xdc00U || first > 0xdfffU, "raw Unicode name surrogate");
        }
        append_utf8_scalar(out.utf8, scalar);
    }
    return out;
}
inline bool unicode_component(std::string_view name, RawUtf8ComponentCheck check) {
    if (name.empty() || name == "." || name == ".." || name.back() == '.' || name.back() == ' ')
        return false;
    constexpr std::string_view forbidden = "<>:\"/\\|?*";
    for (const char c : name) {
        if (static_cast<unsigned char>(c) < 32U || forbidden.find(c) != std::string_view::npos)
            return false;
    }
    const auto ascii = [](std::string_view value) {
        return std::all_of(value.begin(), value.end(), [](char c) { return static_cast<unsigned char>(c) < 128U; });
    };
    // Preserve the stricter earlier ASCII device-name refusal even when a
    // Unicode extension follows the ASCII stem. The existing destination
    // component policy separately admits the complete name (including any
    // platform-specific reserved spelling).
    if (ascii(name) && !safe_component(name))
        return false;
    auto stem = name.substr(0U, name.find('.'));
    while (!stem.empty() && (stem.back() == ' ' || stem.back() == '.'))
        stem.remove_suffix(1U);
    if (!stem.empty()) {
        // The destination policy also covers non-ASCII Windows device
        // spellings. Check the trimmed stem separately so a space before
        // an extension cannot hide it. This is intentionally conservative.
        if (ascii(stem) ? !safe_component(stem) : !check(stem))
            return false;
    }
    return check(name);
}
struct Utf16AliasLess {
    RawUtf16AliasCompare compare{};
    bool operator()(const std::u16string& left, const std::u16string& right) const {
        require(compare != nullptr, "raw metadata profile callbacks");
        return compare(left, right) < 0;
    }
};
inline bool zero(View bytes) {
    return std::all_of(bytes.begin(), bytes.end(), [](Byte b) { return b == 0U; });
}
inline void require_absent_empty_stream(const RawNode& node, bool unicode) {
    require(unicode && !node.directory && node.empty_without_resource && zero(node.hash) &&
                node.file.stored.offset == 0U && node.file.stored.size == 0U && node.file.logical == 0U &&
                node.file.flags == 0U,
            "raw absent empty stream identity");
}
struct Task {
    std::size_t offset, depth, parent;
    bool root;
};
struct Data {
    Resource resource{};
    std::uint32_t refs{}, seen{};
};
// Internal one-image walk. The map is owned by a private inventory transaction;
// it is never caller-supplied to a public parser or a returned partial receipt.
inline RawInventory walk_inventory_counted(RawInventory result, std::map<Hash, Data>& data, View metadata,
                                           const RawMetadataLimits& policy, const RawMetadataProfile& profile) {
    const bool unicode = check_raw_metadata_profile(profile);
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
        std::map<std::u16string, std::size_t, Utf16AliasLess> unicode_aliases{Utf16AliasLess{profile.compare}};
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
            if (profile.kind == RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes) {
                require(ordinary_attributes(node.attributes), "raw ordinary attributes held");
                node.directory = (node.attributes & UINT32_C(0x10)) != 0U;
            } else {
                require(node.attributes == 16U || node.attributes == 32U, "raw attributes held");
                node.directory = node.attributes == 16U;
            }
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
            // Earlier ASCII charge is unchanged. For explicit Unicode, each
            // counted UTF16 code unit admits at most three UTF8 bytes plus
            // its two-byte temporary ordinal alias key, before allocation.
            // This is a conservative named extent, not an allocator/RSS bound.
            const auto raw_name_bytes = static_cast<std::uint64_t>(long_bytes) + short_bytes;
            const auto name_charge = unicode ? 5U * (raw_name_bytes / 2U) : raw_name_bytes;
            require(result.retained_path_charge <= policy.path_metadata_bytes &&
                        name_charge <= policy.path_metadata_bytes - result.retained_path_charge,
                    "raw retained path limit");
            result.retained_path_charge += name_charge;
            Utf16Name long_unicode, short_unicode;
            if (unicode) {
                long_unicode = counted_unicode_name(record, 102U, long_bytes);
                node.long_name = std::move(long_unicode.utf8);
                if (short_bytes != 0U) {
                    short_unicode = counted_unicode_name(record, after_long, short_bytes);
                    node.short_name = std::move(short_unicode.utf8);
                }
            } else {
                node.long_name = counted_name(record, 102U, long_bytes);
                if (short_bytes != 0U)
                    node.short_name = counted_name(record, after_long, short_bytes);
            }
            require(zero(record.subspan(used)), "raw dentry padding");
            if (task.root) {
                require(list_records == 0U && node.directory && node.long_name.empty() && node.short_name.empty() &&
                            length == 104U,
                        "raw root entry shape");
            } else {
                require(task.parent < result.nodes.size(), "raw parent identity");
                if (unicode) {
                    require(unicode_component(node.long_name, profile.component) &&
                                (node.short_name.empty() || unicode_component(node.short_name, profile.component)),
                            "raw unsafe Unicode name");
                    const auto claim = [&](std::u16string&& name) {
                        const auto [it, inserted] = unicode_aliases.emplace(std::move(name), cursor);
                        require(inserted || it->second == cursor, "raw sibling alias");
                    };
                    claim(std::move(long_unicode.units));
                    if (!node.short_name.empty())
                        claim(std::move(short_unicode.units));
                } else {
                    require(safe_component(node.long_name) &&
                                (node.short_name.empty() || safe_component(node.short_name)),
                            "raw unsafe name");
                    const auto claim_alias = [&](std::string_view name) {
                        const auto [it, inserted] = aliases.emplace(folded(name), cursor);
                        require(inserted || it->second == cursor, "raw sibling alias");
                    };
                    claim_alias(node.long_name);
                    if (!node.short_name.empty())
                        claim_alias(node.short_name);
                }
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
                if (unicode && zero(node.hash)) {
                    // A zero unnamed-stream hash names no resource. The
                    // ingress lookup already refuses zero hashes and zero
                    // resource extents; do not invent a blob or reference.
                    node.empty_without_resource = true;
                    require_absent_empty_stream(node, unicode);
                } else {
                    const auto it = data.find(node.hash);
                    require(it != data.end(), "raw data hash missing");
                    auto& referenced = it->second;
                    require(referenced.seen < referenced.refs, "raw data reference count");
                    ++referenced.seen;
                    node.file = referenced.resource;
                }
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
    return result;
}

// The established single-image wrapper retains its by-value map and immediate
// exact reference closure. No public closure switch or widened profile.
inline RawInventory walk_inventory(RawInventory result, std::map<Hash, Data> data, View metadata,
                                   const RawMetadataLimits& policy, const RawMetadataProfile& profile = {}) {
    result = walk_inventory_counted(std::move(result), data, metadata, policy, profile);
    for (const auto& [hash, entry] : data) {
        (void)hash;
        require(entry.seen == entry.refs, "raw lookup reference closure");
    }
    return result;
}
}  // namespace raw_metadata_detail

inline RawInventory raw_inventory(View archive, const Limits& limits = {}, const RawMetadataLimits& policy = {},
                                  const RawMetadataProfile& profile = {}) {
    using namespace raw_metadata_detail;
    check_raw_metadata_limits(policy);
    (void)check_raw_metadata_profile(profile);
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
    return walk_inventory(std::move(result), std::move(data), metadata, policy, profile);
}
}  // namespace flitz::research::wim

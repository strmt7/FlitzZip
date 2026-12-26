// Original private ordinary-attribute inventory controls: no native paths,
// extraction, security application, provider decoder or production activation.
#include "wim/classic/wim_classic_data_bindings.hpp"
#include "wim/classic/wim_classic_unicode_data_bindings.hpp"
#include "../../../tests/cpp/wim_streamed_unicode_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>

namespace w = flitz::research::wim;
namespace f = flitz::research::wim_streamed_unicode_fixture;
namespace {
void require(bool accepted) {
    if (!accepted)
        throw std::runtime_error("held streamed ordinary attributes control failed");
}
bool component(std::string_view name) {
    // The portable comparator is a directed test, not Windows ordinal data.
    return name != "blocked.txt" && name != "COM\xc2\xb9";
}
char16_t fold(char16_t c) {
    if (c >= u'a' && c <= u'z')
        return static_cast<char16_t>(c - u'a' + u'A');
    return c == u'\u00e9' ? u'\u00c9' : c;
}
int compare(std::u16string_view a, std::u16string_view b) {
    const auto count = std::min(a.size(), b.size());
    for (std::size_t i = 0U; i < count; ++i) {
        const auto x = fold(a[i]), y = fold(b[i]);
        if (x != y)
            return x < y ? -1 : 1;
    }
    return a.size() == b.size() ? 0 : (a.size() < b.size() ? -1 : 1);
}
constexpr w::RawMetadataProfile unicode{w::RawMetadataProfileKind::unicode_names_and_empty_files, component, compare};
constexpr w::RawMetadataProfile ordinary{w::RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes,
                                         component, compare};
static_assert(static_cast<unsigned>(w::RawMetadataProfileKind::ascii_only) == 0U);
static_assert(static_cast<unsigned>(w::RawMetadataProfileKind::unicode_names_and_empty_files) == 1U);
static_assert(static_cast<unsigned>(w::RawMetadataProfileKind::unicode_names_empty_and_ordinary_attributes) == 2U);

struct Counts {
    std::size_t reads{}, decoder{}, checkpoints{}, pins{};
};
bool idle(const Counts& counts) {
    return counts.reads == 0U && counts.decoder == 0U && counts.checkpoints == 0U && counts.pins == 0U;
}
w::ClassicStreamedInventory verify(w::View archive, Counts& counts, const w::RawMetadataProfile& profile) {
    auto work = std::make_unique<w::ClassicStreamedInventoryScratch>();
    return w::verify_classic_streamed_inventory(
        archive.size(), *work,
        [&](std::uint64_t at, std::span<w::Byte> out) {
            require(at <= archive.size() && out.size() <= archive.size() - static_cast<std::size_t>(at) &&
                    !out.empty() && out.size() <= 65536U);
            ++counts.reads;
            std::ranges::copy(archive.subspan(static_cast<std::size_t>(at), out.size()), out.begin());
            return out.size();
        },
        [&](w::Codec, w::View, std::span<w::Byte>) {
            ++counts.decoder;
            return false;
        },
        [&] { ++counts.checkpoints; },
        [&] {
            ++counts.pins;
            return true;
        },
        {}, profile);
}
template <typename Action> void refuses(Action&& action, std::string_view expected, std::size_t& refusals) {
    try {
        action();
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == expected);
        ++refusals;
        return;
    }
    throw std::runtime_error("streamed ordinary attributes refusal absent");
}
void reject(w::View archive, const w::RawMetadataProfile& profile, std::string_view expected, std::size_t& count,
            bool no_reads = false) {
    Counts observed;
    refuses([&] { (void)verify(archive, observed, profile); }, expected, count);
    require(observed.decoder == 0U && (no_reads ? idle(observed) : observed.reads != 0U));
}
bool expected_word(std::uint32_t attr) {
    if (attr == 128U)
        return true;
    constexpr std::array<std::uint32_t, 6U> bits{1U, 2U, 4U, 16U, 32U, 8192U};
    // Independent finite subset enumeration, not the implementation mask.
    for (std::uint32_t subset = 1U; subset < 64U; ++subset) {
        std::uint32_t candidate = 0U;
        for (std::size_t i = 0U; i < bits.size(); ++i)
            if ((subset & (UINT32_C(1) << i)) != 0U)
                candidate += bits[i];
        if (candidate == attr)
            return true;
    }
    return false;
}
f::Bytes patch(const f::Bytes& base, const w::RawInventory& original, std::size_t relative, std::size_t width,
               std::uint64_t value) {
    const auto summary = w::parse(base, w::kStreamedClassicIngress);
    require(base.size() == 1758U && summary.codec == w::Codec::none && summary.entries.size() == 2U &&
            summary.entries[0U].resource == original.metadata && original.metadata.logical == 632U &&
            original.metadata.flags == 2U && original.metadata.stored.size == original.metadata.logical &&
            summary.lookup.stored.size == 100U && summary.entries[0U].refs == 1U && summary.entries[1U].refs == 2U);
    const auto metadata_at = static_cast<std::size_t>(original.metadata.stored.offset);
    const auto metadata_n = static_cast<std::size_t>(original.metadata.logical);
    const auto hash_at = static_cast<std::size_t>(summary.lookup.stored.offset) + 30U;
    require(relative <= metadata_n && width <= metadata_n - relative && hash_at <= base.size() &&
            w::Hash{}.size() <= base.size() - hash_at && metadata_at + metadata_n <= hash_at);
    auto result = base;
    w::raw_writer_detail::put(result, metadata_at + relative, width, value);
    const auto digest = w::legacy_sha1(w::View(result).subspan(metadata_at, metadata_n));
    std::ranges::copy(digest, result.begin() + static_cast<std::ptrdiff_t>(hash_at));
    for (std::size_t i = 0U; i < base.size(); ++i) {
        const auto field = metadata_at + relative;
        const bool changed_field = i >= field && i - field < width;
        const bool changed_digest = i >= hash_at && i - hash_at < digest.size();
        if (!changed_field && !changed_digest)
            require(result[i] == base[i]);
    }
    const auto selected = w::parse(result, w::kStreamedClassicIngress);
    require(selected.entries[0U].resource == summary.entries[0U].resource && selected.entries[0U].hash == digest &&
            selected.entries[1U].hash == summary.entries[1U].hash &&
            selected.entries[1U].resource == summary.entries[1U].resource &&
            selected.entries[1U].refs == summary.entries[1U].refs && selected.lookup == summary.lookup &&
            selected.xml == summary.xml && selected.archive_guid == summary.archive_guid);
    return result;
}
void compare_nodes(const w::RawInventory& original, const w::RawInventory& selected, std::size_t target,
                   std::uint32_t attr) {
    require(original.archive_guid == selected.archive_guid && original.metadata == selected.metadata &&
            original.nodes.size() == 5U && selected.nodes.size() == original.nodes.size() &&
            selected.output_bytes == original.output_bytes && selected.output_bytes == 32U &&
            selected.retained_path_charge == original.retained_path_charge && selected.retained_path_charge == 371U);
    for (std::size_t i = 0U; i < original.nodes.size(); ++i) {
        const auto& a = original.nodes[i];
        const auto& b = selected.nodes[i];
        require(a.offset == b.offset && a.extent == b.extent && a.depth == b.depth &&
                b.attributes == (i == target ? attr : a.attributes) && a.security_id == b.security_id &&
                a.child == b.child && a.filetimes == b.filetimes && a.hash == b.hash && a.long_name == b.long_name &&
                a.short_name == b.short_name && a.path == b.path && a.file == b.file && a.directory == b.directory &&
                a.empty_without_resource == b.empty_without_resource);
    }
}
void compare_receipts(const w::ClassicStreamedInventory& original, const w::ClassicStreamedInventory& selected,
                      const w::Hash& metadata_digest) {
    require(selected.profile_kind == ordinary.kind && original.profile_kind == unicode.kind &&
            selected.source_extent == original.source_extent && selected.codec == original.codec &&
            selected.logical_chunk == original.logical_chunk &&
            selected.decoded_resource_bytes == original.decoded_resource_bytes &&
            selected.unique_data_resources == original.unique_data_resources &&
            selected.resources.size() == original.resources.size() && selected.resources.size() == 2U);
    for (std::size_t i = 0U; i < original.resources.size(); ++i) {
        const auto& a = original.resources[i];
        const auto& b = selected.resources[i];
        auto expected = a.observed;
        const auto digest = i == 0U ? metadata_digest : a.lookup_entry.hash;
        expected.digest = digest;
        require(a.lookup_entry.resource == b.lookup_entry.resource && a.lookup_entry.part == b.lookup_entry.part &&
                a.lookup_entry.refs == b.lookup_entry.refs && b.lookup_entry.hash == digest && b.observed == expected);
    }
}
void positive(const f::Bytes& base, const w::ClassicStreamedInventory& original, std::size_t target, std::uint32_t attr,
              std::size_t& bind_refusals) {
    const auto& selected_node = original.inventory.nodes.at(target);
    const auto archive = patch(base, original.inventory, selected_node.offset + 8U, 4U, attr);
    const auto direct = w::raw_inventory(archive, w::kStreamedClassicIngress, w::kStreamedClassicPaths, ordinary);
    compare_nodes(original.inventory, direct, target, attr);
    Counts counts;
    const auto selected = verify(archive, counts, ordinary);
    require(counts.reads != 0U && counts.decoder == 0U && counts.checkpoints != 0U && counts.pins != 0U);
    compare_nodes(original.inventory, selected.inventory, target, attr);
    compare_receipts(original, selected, w::legacy_sha1(w::extent(archive, selected.inventory.metadata)));
    refuses([&] { (void)w::bind_classic_streamed_data(selected); }, "classic streamed extraction inventory profile",
            bind_refusals);
    refuses([&] { (void)w::bind_classic_streamed_unicode_data(selected); },
            "classic streamed Unicode extraction inventory profile", bind_refusals);
}
void controls() {
    std::size_t accepted = 0U, directory = 0U, low_refused = 0U, high_refused = 0U;
    for (std::uint32_t attr = 0U; attr < UINT32_C(0x4000); ++attr) {
        const bool expected = expected_word(attr);
        require(w::raw_metadata_detail::ordinary_attributes(attr) == expected);
        if (expected) {
            ++accepted;
            if ((attr & 16U) != 0U)
                ++directory;
        } else {
            ++low_refused;
        }
    }
    for (unsigned bit = 14U; bit < 32U; ++bit) {
        const auto high = UINT32_C(1) << bit;
        require(!w::raw_metadata_detail::ordinary_attributes(high));
        require(!w::raw_metadata_detail::ordinary_attributes(high | 32U));
        high_refused += 2U;
    }
    require(!w::raw_metadata_detail::ordinary_attributes(UINT32_MAX));
    ++high_refused;
    require(accepted == 64U && directory == 32U && low_refused == 16320U && high_refused == 37U);
    const auto base = f::make(f::kTiny, w::Codec::none, f::kTiny);
    Counts baseline_counts;
    const auto original = verify(base, baseline_counts, unicode);
    require(baseline_counts.decoder == 0U && original.profile_kind == unicode.kind &&
            w::bind_classic_streamed_unicode_data(original).size() == 3U);
    const auto dir = f::node(original.inventory, f::kDir).offset;
    const auto file = f::node(original.inventory, f::kNested).offset;
    const auto dir_index = static_cast<std::size_t>(
        std::ranges::find_if(original.inventory.nodes, [&](const auto& n) { return n.offset == dir; }) -
        original.inventory.nodes.begin());
    const auto file_index = static_cast<std::size_t>(
        std::ranges::find_if(original.inventory.nodes, [&](const auto& n) { return n.offset == file; }) -
        original.inventory.nodes.begin());
    require(dir_index < original.inventory.nodes.size() && file_index < original.inventory.nodes.size());
    std::size_t whole = 0U, old_accept = 0U, old_refuse = 0U, bind_refuse = 0U, other = 0U;
    for (std::uint32_t attr = 0U; attr < UINT32_C(0x4000); ++attr) {
        if (!expected_word(attr))
            continue;
        const auto index = (attr & 16U) != 0U ? dir_index : file_index;
        positive(base, original, index, attr, bind_refuse);
        ++whole;
        const auto selected = patch(base, original.inventory, original.inventory.nodes[index].offset + 8U, 4U, attr);
        if (attr == 16U || attr == 32U) {
            Counts same;
            const auto prior = verify(selected, same, unicode);
            require(prior.profile_kind == unicode.kind && same.decoder == 0U);
            compare_nodes(original.inventory, prior.inventory, index, attr);
            ++old_accept;
        } else {
            reject(selected, unicode, "raw attributes held", old_refuse);
        }
    }
    positive(base, original, 0U, 18U, bind_refuse);
    ++whole;
    reject(patch(base, original.inventory, original.inventory.nodes.front().offset + 8U, 4U, 18U), unicode,
           "raw attributes held", old_refuse);
    constexpr std::array<std::uint32_t, 15U> invalid{
        0U,      0x81U,    0x100U,   0x200U,   0x400U,    0x800U,    0x1000U,    0x4000U,
        0x8000U, 0x10000U, 0x40000U, 0x80000U, 0x100000U, 0x400000U, UINT32_MAX,
    };
    for (const auto attr : invalid) {
        const auto changed = patch(base, original.inventory, file + 8U, 4U, attr);
        reject(changed, ordinary, "raw ordinary attributes held", other);
        reject(changed, unicode, "raw attributes held", other);
    }
    const auto both = [&](std::size_t relative, std::size_t width, std::uint64_t value, std::string_view reason) {
        const auto changed = patch(base, original.inventory, relative, width, value);
        reject(changed, ordinary, reason, other);
        reject(changed, unicode, reason, other);
    };
    both(dir + 8U, 4U, 32U, "raw file child offset");
    both(file + 8U, 4U, 16U, "raw directory geometry");
    both(original.inventory.nodes.front().offset + 8U, 4U, 32U, "raw root entry shape");
    both(file + 12U, 4U, 0U, "raw security reference held");
    both(file + 24U, 1U, 1U, "raw reserved dentry held");
    both(file + 88U, 8U, 1U, "raw hardlink/reparse held");
    both(file + 96U, 2U, 1U, "raw named streams held");
    both(4U, 4U, 1U, "raw security table held");
    const std::array<w::RawMetadataProfile, 5U> profiles{{
        {w::RawMetadataProfileKind::ascii_only, component, nullptr},
        {unicode.kind, nullptr, compare},
        {ordinary.kind, nullptr, compare},
        {ordinary.kind, component, nullptr},
        {static_cast<w::RawMetadataProfileKind>(255U), component, compare},
    }};
    for (const auto& malformed : profiles)
        reject(base, malformed, "raw metadata profile callbacks", other, true);
    w::RawWriteImage ascii;
    ascii.guid[0U] = 0x61U;
    ascii.name = "Ordinary attributes old ASCII control";
    constexpr auto time = UINT64_C(132537600000000000);
    ascii.root_filetimes = {time, time, time};
    ascii.entries = {{.path = "ASCII.TXT", .directory = false, .filetimes = {time, time, time}, .bytes = f::kTiny}};
    const auto ascii_archive = w::write_raw_image(ascii);
    Counts ascii_counts;
    const auto old_ascii = verify(ascii_archive, ascii_counts, {});
    require(old_ascii.profile_kind == w::RawMetadataProfileKind::ascii_only &&
            old_ascii.inventory.output_bytes == 16U && ascii_counts.decoder == 0U &&
            w::bind_classic_streamed_data(old_ascii).size() == 1U);
    require(whole == 65U && old_accept == 2U && old_refuse == 63U && bind_refuse == 130U && other == 51U);
}
}  // namespace

int main() {
    try {
        controls();
        std::puts("FLITZ_WIM_ORDINARY_ATTRIBUTES PURE PASS words=64 dir=32 file=32 low_refused=16320 high_refused=37 "
                  "whole=65 old_accept=2 old_refuse=63 bind_refuse=130 other_refuse=51 output=NO native=NO");
        return 0;
    } catch (const std::exception&) {
        return 1;
    }
}

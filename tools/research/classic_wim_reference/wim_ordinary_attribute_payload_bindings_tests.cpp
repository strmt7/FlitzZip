// Original private ordinary-attribute payload binding controls. No native
// paths or attribute/ACL application, provider decoder, sink or production routing.
#include "wim/classic/wim_classic_ordinary_attribute_payload_bindings.hpp"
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
using Kind = w::ClassicOrdinaryAttributePayloadKind;
enum class ControlPhase : unsigned { Positive, Inventory, Binding, Collection, Final };
ControlPhase control_phase = ControlPhase::Positive;
std::size_t control_ordinal = 0U;
std::size_t control_row = 5U;
void require(bool accepted) {
    if (!accepted) {
        std::fprintf(stderr, "WIM_ORDINARY_ATTRIBUTE_PAYLOAD_ASSERT_HOLD phase=%u ordinal=%zu row=%zu\n",
                     static_cast<unsigned>(control_phase), control_ordinal, control_row);
        throw std::runtime_error("ordinary attribute payload control failed");
    }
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

void check_sha1(w::View body, std::string_view expected) {
    const auto digest = w::legacy_sha1(body);
    require(expected.size() == digest.size() * 2U);
    for (std::size_t i = 0U; i < digest.size(); ++i) {
        constexpr std::string_view hex = "0123456789abcdef";
        require(expected[2U * i] == hex[digest[i] >> 4U] && expected[2U * i + 1U] == hex[digest[i] & 15U]);
    }
}
struct Case {
    w::Codec codec;
    bool all_empty;
    std::array<std::uint32_t, 5U> attributes;
    std::string_view digest;
};
constexpr std::array<Case, 7U> cases{{
    {w::Codec::none, false, {16U, 16U, 32U, 32U, 32U}, "ce4574aa8767b4031c36be3abcb284f8f399fbd8"},
    {w::Codec::none, false, {18U, 16U, 32U, 32U, 32U}, "9f8cb68f8ff689a530af8a353c6a17bad953006b"},
    {w::Codec::none, false, {16U, 8246U, 32U, 32U, 32U}, "785b47d16f056b24ef92187be6bfd6aba50ca487"},
    {w::Codec::none, false, {16U, 16U, 2U, 33U, 128U}, "a326c87e3eb7c1bc0fcdb1e43b3b03bb5e98f5e5"},
    {w::Codec::none, true, {18U, 16U, 32U, 32U, 32U}, "cd7899fef9a5ee19594ede8603c32a84e80d4393"},
    {w::Codec::lzx, false, {18U, 16U, 32U, 32U, 32U}, "0beb4c05978a4e65617a7510e3cd40d2240ab8ae"},
    {w::Codec::xpress, false, {18U, 16U, 32U, 32U, 32U}, "0dbd86b91dfb8298a4a925a35ce65f8abb4b892d"},
}};
f::Bytes make(const Case& row) {
    auto archive =
        f::make(f::kTiny, row.codec, f::kTiny, row.all_empty ? f::Variant::metadata_only : f::Variant::mixed);
    const auto summary = w::parse(archive, w::kStreamedClassicIngress);
    require(archive.size() == (row.all_empty ? 1690U : 1758U) && summary.entries.size() == (row.all_empty ? 1U : 2U) &&
            summary.codec == row.codec && summary.entries[0U].refs == 1U && summary.entries[0U].resource.flags == 2U &&
            summary.entries[0U].resource.logical == 632U &&
            summary.entries[0U].resource.stored.offset == (row.all_empty ? 208U : 224U) &&
            summary.lookup.stored.offset == (row.all_empty ? 840U : 856U));
    const auto metadata_at = static_cast<std::size_t>(summary.entries[0U].resource.stored.offset);
    const auto digest_at = static_cast<std::size_t>(summary.lookup.stored.offset) + 30U;
    constexpr std::array<std::size_t, 5U> relative{16U, 128U, 240U, 368U, 504U};
    for (std::size_t i = 0U; i < relative.size(); ++i)
        w::raw_writer_detail::put(archive, metadata_at + relative[i], 4U, row.attributes[i]);
    const auto digest = w::legacy_sha1(w::View(archive).subspan(metadata_at, 632U));
    std::ranges::copy(digest, archive.begin() + static_cast<std::ptrdiff_t>(digest_at));
    check_sha1(archive, row.digest);
    return archive;
}

enum class ReadMode { Exact, Corrupt, Short, Unpinned };
w::ClassicVerifiedData collect(w::View archive, const w::ClassicStreamedInventory& verified,
                               const w::ClassicOrdinaryAttributePayloadBinding& binding, std::size_t expected,
                               Counts& counts, ReadMode mode = ReadMode::Exact,
                               std::uint64_t cap = w::kClassicStreamDataMaximum) {
    auto work = std::make_unique<w::ClassicResourceScratch>();
    return w::collect_classic_ordinary_attribute_bound_data(
        verified, binding, expected, *work,
        [&](std::uint64_t at, std::span<w::Byte> out) {
            require(at <= archive.size() && out.size() <= archive.size() - static_cast<std::size_t>(at) &&
                    !out.empty() && out.size() <= 65536U);
            ++counts.reads;
            std::ranges::copy(archive.subspan(static_cast<std::size_t>(at), out.size()), out.begin());
            if (mode == ReadMode::Corrupt)
                out.front() = static_cast<w::Byte>(out.front() ^ 1U);
            return mode == ReadMode::Short ? out.size() - 1U : out.size();
        },
        [&](w::Codec, w::View, std::span<w::Byte>) {
            ++counts.decoder;
            return false;
        },
        [&] { ++counts.checkpoints; },
        [&] {
            ++counts.pins;
            return mode != ReadMode::Unpinned;
        },
        cap);
}

void positive_controls(std::size_t& captures, std::size_t& no_data, std::size_t& old_refusals) {
    constexpr std::array<std::string_view, 5U> paths{"", f::kDir, f::kEmpty, f::kRepeat, f::kNested};
    for (std::size_t case_index = 0U; case_index < cases.size(); ++case_index) {
        control_phase = ControlPhase::Positive;
        control_ordinal = case_index;
        control_row = 5U;
        const auto& row = cases[case_index];
        const auto archive = make(row);
        Counts initial;
        const auto verified = verify(archive, initial, ordinary);
        require(initial.reads != 0U && initial.decoder == 0U && initial.checkpoints != 0U && initial.pins != 0U &&
                verified.inventory.output_bytes == (row.all_empty ? 0U : 32U) &&
                verified.unique_data_resources == (row.all_empty ? 0U : 1U) &&
                verified.decoded_resource_bytes == (row.all_empty ? 632U : 648U));
        const auto bindings = w::bind_classic_ordinary_attribute_payload(verified);
        require(bindings.size() == paths.size());
        for (std::size_t i = 0U; i < bindings.size(); ++i) {
            control_row = i;
            const auto& binding = bindings[i];
            const auto& node = w::require_classic_ordinary_attribute_payload_binding(verified, binding, i);
            const auto kind =
                i < 2U ? Kind::Directory : ((row.all_empty || i == 2U) ? Kind::AbsentEmpty : Kind::Resource);
            require(binding.node_index == i && binding.attributes == row.attributes[i] &&
                    node.attributes == row.attributes[i] && node.path == paths[i] && binding.kind == kind &&
                    binding.proof_index.has_value() == (kind == Kind::Resource) &&
                    node.filetimes[2U] == UINT64_C(132537600000000000));
            Counts selected;
            if (kind == Kind::Resource) {
                require(*binding.proof_index == 1U);
                const auto data = collect(archive, verified, binding, i, selected);
                require(std::ranges::equal(data.body, f::kTiny) && data.receipt == verified.resources[1U].observed &&
                        selected.reads == 1U && selected.decoder == 0U && selected.pins != 0U &&
                        selected.checkpoints != 0U);
                ++captures;
            } else {
                refuses([&] { (void)collect(archive, verified, binding, i, selected); },
                        "ordinary attribute payload collection kind", no_data);
                require(idle(selected));
            }
        }
        control_row = 5U;
        refuses([&] { (void)w::bind_classic_streamed_data(verified); }, "classic streamed extraction inventory profile",
                old_refusals);
        refuses([&] { (void)w::bind_classic_streamed_unicode_data(verified); },
                "classic streamed Unicode extraction inventory profile", old_refusals);
    }
}

void directed_inventory(const w::ClassicStreamedInventory& original, std::size_t& refusals) {
    control_phase = ControlPhase::Inventory;
    control_ordinal = 0U;
    control_row = 5U;
    const auto reject = [&](auto change, std::string_view reason) {
        auto selected = original;
        change(selected);
        refuses([&] { (void)w::bind_classic_ordinary_attribute_payload(selected); }, reason, refusals);
        ++control_ordinal;
    };
    constexpr std::string_view profile = "ordinary attribute payload inventory profile";
    constexpr std::string_view attrs = "ordinary attribute payload binding attributes";
    constexpr std::string_view directory = "ordinary attribute payload directory shape";
    constexpr std::string_view path = "ordinary attribute payload node path";
    constexpr std::string_view closure = "ordinary attribute payload lookup closure";
    constexpr std::string_view extent = "classic streamed extraction resource proof extent";
    constexpr std::string_view raw = "classic streamed extraction raw resource receipt";
    reject([](auto& v) { v.profile_kind = w::RawMetadataProfileKind::ascii_only; }, profile);
    reject([](auto& v) { v.profile_kind = w::RawMetadataProfileKind::unicode_names_and_empty_files; }, profile);
    reject([](auto& v) { v.profile_kind = static_cast<w::RawMetadataProfileKind>(255U); }, profile);
    reject([](auto& v) { v.source_extent = 0U; }, profile);
    reject([](auto& v) { v.source_extent = w::kStreamedClassicInputBytes + 1U; }, profile);
    reject([](auto& v) { v.logical_chunk = 32768U; }, profile);
    reject([](auto& v) { v.resources.clear(); }, profile);
    reject([](auto& v) { v.inventory.nodes.resize(1U); }, profile);
    reject([](auto& v) { v.decoded_resource_bytes = w::kStreamedClassicResourceBytes + 1U; }, profile);
    reject([](auto& v) { v.inventory.output_bytes = w::kStreamedClassicOutputBytes + 1U; }, profile);
    reject([](auto& v) { v.inventory.retained_path_charge = w::kStreamedClassicPaths.path_metadata_bytes + 1U; },
           profile);
    reject([](auto& v) { v.inventory.nodes[0U].attributes = 0U; }, attrs);
    reject([](auto& v) { v.inventory.nodes[0U].attributes = 32U; }, attrs);
    reject([](auto& v) { v.inventory.nodes[0U].path = "root"; }, "ordinary attribute payload root shape");
    reject([](auto& v) { v.inventory.nodes[0U].depth = 1U; }, "ordinary attribute payload root shape");
    reject([](auto& v) { v.inventory.nodes[1U].attributes = 144U; }, attrs);
    reject([](auto& v) { v.inventory.nodes[1U].attributes = 32U; }, attrs);
    reject([](auto& v) { v.inventory.nodes[1U].hash[0U] = 1U; }, directory);
    reject([](auto& v) { v.inventory.nodes[1U].empty_without_resource = true; }, directory);
    reject([](auto& v) { v.inventory.nodes[2U].attributes = 129U; }, attrs);
    reject([](auto& v) { v.inventory.nodes[2U].hash[0U] = 1U; }, "raw absent empty stream identity");
    reject([](auto& v) { v.inventory.nodes[2U].file.logical = 1U; }, "raw absent empty stream identity");
    reject([](auto& v) { v.inventory.nodes[2U].security_id = 0U; }, attrs);
    reject([](auto& v) { v.inventory.nodes[3U].attributes = 16U; }, attrs);
    reject(
        [](auto& v) {
            auto& byte = v.inventory.nodes[3U].hash[0U];
            byte = static_cast<w::Byte>(byte ^ 1U);
        },
        "ordinary attribute payload missing data proof");
    reject([](auto& v) { ++v.inventory.nodes[3U].file.stored.offset; }, "ordinary attribute payload resource identity");
    reject([](auto& v) { v.inventory.nodes[3U].path.clear(); }, path);
    reject([](auto& v) { ++v.inventory.nodes[3U].depth; }, path);
    reject([](auto& v) { v.resources[0U].lookup_entry.refs = 2U; }, "ordinary attribute payload metadata proof");
    reject(
        [](auto& v) {
            v.resources[1U].lookup_entry.hash = v.resources[0U].lookup_entry.hash;
            v.resources[1U].observed.digest = v.resources[0U].lookup_entry.hash;
        },
        "ordinary attribute payload duplicate proof");
    reject([](auto& v) { v.resources.resize(1U); }, closure);
    reject([](auto& v) { v.resources[1U].lookup_entry.refs = 1U; }, "ordinary attribute payload data reference");
    reject([](auto& v) { v.resources[1U].lookup_entry.refs = 3U; }, "ordinary attribute payload reference closure");
    reject([](auto& v) { v.unique_data_resources = 2U; }, closure);
    reject([](auto& v) { --v.decoded_resource_bytes; }, closure);
    reject([](auto& v) { --v.inventory.output_bytes; }, "ordinary attribute payload expanded output");
    reject([](auto& v) { v.resources[1U].observed.raw_windows = 0U; }, raw);
    reject([](auto& v) { v.resources[1U].observed.digest = w::Hash{}; }, extent);
    reject([](auto& v) { ++v.resources[1U].observed.logical; }, extent);
    reject([](auto& v) { ++v.resources[1U].observed.stored; }, extent);
    reject([](auto& v) { v.resources[1U].observed.chunks = 1U; }, raw);
    reject([](auto& v) { v.resources[1U].observed.compressed_chunks = 1U; }, raw);
    reject([](auto& v) { v.resources[1U].observed.stored_chunks = 1U; }, raw);
    reject([](auto& v) { v.resources[1U].observed.table_windows_per_pass = 1U; }, raw);
    reject([](auto& v) { v.resources[1U].lookup_entry.resource.flags = 1U; },
           "classic streamed extraction resource proof flags");
    reject([](auto& v) { v.resources[1U].lookup_entry.part = 2U; }, extent);
    reject(
        [](auto& v) {
            v.resources[1U].lookup_entry.hash = w::Hash{};
            v.resources[1U].observed.digest = w::Hash{};
        },
        extent);
}

void directed_bindings(w::View archive, const w::ClassicStreamedInventory& verified, std::size_t& refusals) {
    control_phase = ControlPhase::Binding;
    control_ordinal = 0U;
    control_row = 5U;
    const auto bindings = w::bind_classic_ordinary_attribute_payload(verified);
    const auto reject = [&](std::size_t index, auto change, std::string_view reason) {
        control_row = index;
        auto binding = bindings[index];
        change(binding);
        Counts observed;
        refuses([&] { (void)collect(archive, verified, binding, index, observed); }, reason, refusals);
        require(idle(observed));
        ++control_ordinal;
    };
    reject(3U, [](auto& b) { b.node_index = 4U; }, "ordinary attribute payload binding index");
    reject(3U, [](auto& b) { b.attributes = 1U; }, "ordinary attribute payload binding attributes");
    reject(3U, [](auto& b) { b.kind = Kind::Directory; }, "ordinary attribute payload resource binding");
    reject(3U, [](auto& b) { b.proof_index = 0U; }, "ordinary attribute payload resource identity");
    reject(3U, [](auto& b) { b.proof_index.reset(); }, "ordinary attribute payload resource binding");
    reject(3U, [](auto& b) { b.proof_index = 2U; }, "ordinary attribute payload resource binding");
    reject(2U, [](auto& b) { b.proof_index = 1U; }, "ordinary attribute payload absent binding");
    reject(1U, [](auto& b) { b.kind = Kind::Resource; }, "ordinary attribute payload directory shape");
    reject(0U, [](auto& b) { b.node_index = 1U; }, "ordinary attribute payload binding index");
    reject(2U, [](auto& b) { b.kind = static_cast<Kind>(255U); }, "ordinary attribute payload absent binding");
}

void directed_collection(w::View archive, const w::ClassicStreamedInventory& verified, std::size_t& refusals) {
    control_phase = ControlPhase::Collection;
    control_ordinal = 0U;
    control_row = 3U;
    const auto binding = w::bind_classic_ordinary_attribute_payload(verified)[3U];
    Counts observed;
    refuses([&] { (void)collect(archive, verified, binding, 3U, observed, ReadMode::Exact, 15U); },
            "classic stream data budget", refusals);
    require(idle(observed));
    for (const auto mode : {ReadMode::Corrupt, ReadMode::Short, ReadMode::Unpinned}) {
        ++control_ordinal;
        Counts selected;
        const auto reason = mode == ReadMode::Corrupt ? "classic stream resource digest mismatch"
                                                      : (mode == ReadMode::Short ? "legacy stream read count"
                                                                                 : "classic stream source continuity");
        refuses([&] { (void)collect(archive, verified, binding, 3U, selected, mode); }, reason, refusals);
        require(selected.decoder == 0U && (mode == ReadMode::Unpinned ? selected.reads == 0U : selected.reads == 1U));
    }
    ++control_ordinal;
    const auto packed = make(cases[5U]);
    Counts prepared;
    auto packed_verified = verify(packed, prepared, ordinary);
    const auto packed_binding = w::bind_classic_ordinary_attribute_payload(packed_verified)[3U];
    auto& receipt = packed_verified.resources[1U].observed;
    require(receipt.chunks == 1U && receipt.stored_chunks == 1U && receipt.compressed_chunks == 0U);
    receipt.stored_chunks = 0U;
    receipt.compressed_chunks = 1U;
    Counts second;
    refuses([&] { (void)collect(packed, packed_verified, packed_binding, 3U, second); },
            "ordinary attribute payload second complete receipt", refusals);
    require(second.reads == 1U && second.decoder == 0U);
}
}  // namespace

int main() {
    std::size_t captures = 0U, no_data = 0U, old_refusals = 0U;
    positive_controls(captures, no_data, old_refusals);
    control_phase = ControlPhase::Final;
    control_ordinal = 0U;
    control_row = 5U;
    const auto archive = make(cases[0U]);
    Counts initial;
    const auto verified = verify(archive, initial, ordinary);
    std::size_t inventory_refusals = 0U, binding_refusals = 0U, collection_refusals = 0U;
    directed_inventory(verified, inventory_refusals);
    directed_bindings(archive, verified, binding_refusals);
    directed_collection(archive, verified, collection_refusals);
    control_phase = ControlPhase::Final;
    control_ordinal = 1U;
    control_row = 5U;
    require(captures == 12U && no_data == 23U && old_refusals == 14U && inventory_refusals == 47U &&
            binding_refusals == 10U && collection_refusals == 5U);
    std::puts("WIM_ORDINARY_ATTRIBUTE_PAYLOAD_BINDING_PASS archives=7 rows=35 raw=4 metadata_only=1 stored=2 "
              "captures=12 no_data=23 old_refused=14 inventory_refused=47 binding_refused=10 "
              "collection_refused=5 outer=NO native=NO output=NO apply=NO");
}

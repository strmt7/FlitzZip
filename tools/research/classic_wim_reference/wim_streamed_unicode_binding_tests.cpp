#include "wim/classic/wim_classic_unicode_data_bindings.hpp"
#include "wim/classic/wim_lzx32_decode.hpp"
#include "../../../tests/cpp/wim_streamed_extraction_fixture.hpp"
#include "../../../tests/cpp/wim_streamed_unicode_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

namespace w = flitz::research::wim;
namespace f = flitz::research::wim_streamed_unicode_fixture;
namespace old = flitz::research::wim_streamed_fixture;
namespace {
void require(bool accepted) {
    if (!accepted)
        throw std::runtime_error("held streamed Unicode binding control failed");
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
struct Counts {
    std::size_t reads{}, decoder{}, checkpoints{}, pins{};
};
struct Cancelled {};
w::ClassicStreamedInventory verify(w::View archive, Counts& counts, const w::RawMetadataProfile& profile = unicode,
                                   const w::ClassicStreamedInventoryBudget& budget = {}, std::size_t cancel = 0U) {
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
        [&](w::Codec codec, w::View input, std::span<w::Byte> out) {
            ++counts.decoder;
            require(codec == w::Codec::lzx);
            const auto result = w::lzx32::decode_window(input, out);
            return static_cast<bool>(result) && result.written == out.size();
        },
        [&] {
            if (++counts.checkpoints == cancel)
                throw Cancelled{};
        },
        [&] {
            ++counts.pins;
            return true;
        },
        budget, profile);
}
template <typename Action> void refuses(Action&& action, std::string_view expected, std::size_t& refusals) {
    try {
        action();
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == expected);
        ++refusals;
        return;
    }
    throw std::runtime_error("streamed Unicode binding refusal absent");
}
using Kind = w::ClassicStreamedUnicodeDataKind;
using Binding = w::ClassicStreamedUnicodeDataBinding;

bool idle(const Counts& counts) {
    return counts.reads == 0U && counts.decoder == 0U && counts.checkpoints == 0U && counts.pins == 0U;
}
w::ClassicVerifiedData capture(w::View archive, const w::ClassicStreamedInventory& inventory, const Binding& binding,
                               Counts& counts) {
    auto work = std::make_unique<w::ClassicResourceScratch>();
    return w::collect_classic_streamed_unicode_bound_data(
        inventory, binding, *work,
        [&](std::uint64_t at, std::span<w::Byte> out) {
            require(at <= archive.size() && out.size() <= archive.size() - static_cast<std::size_t>(at) &&
                    !out.empty() && out.size() <= 65536U);
            ++counts.reads;
            std::ranges::copy(archive.subspan(static_cast<std::size_t>(at), out.size()), out.begin());
            return out.size();
        },
        [&](w::Codec codec, w::View input, std::span<w::Byte> out) {
            ++counts.decoder;
            require(codec == w::Codec::lzx);
            const auto result = w::lzx32::decode_window(input, out);
            return static_cast<bool>(result) && result.written == out.size();
        },
        [&] { ++counts.checkpoints; },
        [&] {
            ++counts.pins;
            return true;
        });
}

void positive(w::View bytes, w::View body, std::size_t data_count, std::size_t empty_count, w::Codec codec,
              std::size_t& captures, std::size_t& absences, std::size_t& refusals) {
    Counts census;
    const auto inventory = verify(bytes, census);
    const auto bindings = w::bind_classic_streamed_unicode_data(inventory);
    require(bindings.size() == data_count + empty_count &&
            inventory.inventory.output_bytes == data_count * body.size());
    std::size_t previous = 0U, data = 0U, empty = 0U;
    for (const auto& binding : bindings) {
        require(binding.node_index > previous && binding.node_index < inventory.inventory.nodes.size());
        previous = binding.node_index;
        const auto& node = inventory.inventory.nodes[binding.node_index];
        require(!node.directory && !node.path.empty());
        Counts calls;
        if (binding.kind == Kind::AbsentEmpty) {
            require(node.empty_without_resource && !binding.proof_index.has_value() && node.hash == w::Hash{} &&
                    node.file == w::Resource{});
            w::require_classic_streamed_unicode_empty_binding(inventory, binding);
            require(idle(calls));
            refuses([&] { (void)capture(bytes, inventory, binding, calls); },
                    "classic streamed Unicode extraction binding indexes", refusals);
            require(idle(calls));
            ++empty;
        } else {
            require(binding.kind == Kind::Resource && binding.proof_index.has_value() && !node.empty_without_resource);
            const auto selected = capture(bytes, inventory, binding, calls);
            require(std::ranges::equal(selected.body, body) &&
                    selected.receipt == inventory.resources[*binding.proof_index].observed &&
                    selected.receipt.digest == w::legacy_sha1(body) && calls.reads != 0U && calls.checkpoints != 0U &&
                    calls.pins != 0U && calls.decoder == (codec == w::Codec::lzx ? 2U : 0U));
            refuses([&] { w::require_classic_streamed_unicode_empty_binding(inventory, binding); },
                    "classic streamed Unicode empty binding indexes", refusals);
            ++data;
        }
    }
    require(data == data_count && empty == empty_count);
    require(inventory.unique_data_resources == (data == 0U ? 0U : 1U) &&
            census.decoder == (codec == w::Codec::lzx ? 2U : 0U));
    refuses([&] { (void)w::bind_classic_streamed_data(inventory); }, "classic streamed extraction inventory profile",
            refusals);
    captures += data;
    absences += empty;
}
}  // namespace

int main() {
    try {
        std::size_t captures = 0U, absences = 0U, refusals = 0U;
        const auto raw = f::make(f::kTiny, w::Codec::none, f::kTiny);
        const auto metadata = f::make(f::kTiny, w::Codec::none, f::kTiny, f::Variant::metadata_only);
        const auto ascii_names = f::make(f::kTiny, w::Codec::none, f::kTiny, f::Variant::ascii_metadata_only);
        const auto old_fixture = old::make_fixture();
        const auto packed_record = old::compressed_record();
        const auto lzx = f::make(old_fixture.plain, w::Codec::lzx, packed_record);
        const auto xpress_bypass = f::make(f::kTiny, w::Codec::xpress, f::kTiny);
        const auto names_only = f::make(f::kTiny, w::Codec::none, f::kTiny, f::Variant::names_only);
        positive(raw, f::kTiny, 2U, 1U, w::Codec::none, captures, absences, refusals);
        positive(metadata, f::kTiny, 0U, 3U, w::Codec::none, captures, absences, refusals);
        positive(ascii_names, f::kTiny, 0U, 3U, w::Codec::none, captures, absences, refusals);
        positive(lzx, old_fixture.plain, 2U, 1U, w::Codec::lzx, captures, absences, refusals);
        positive(xpress_bypass, f::kTiny, 2U, 1U, w::Codec::xpress, captures, absences, refusals);
        positive(names_only, f::kTiny, 3U, 0U, w::Codec::none, captures, absences, refusals);

        Counts old_counts;
        const auto old_inventory = verify(old_fixture.raw, old_counts, {});
        require(old_inventory.profile_kind == w::RawMetadataProfileKind::ascii_only &&
                old_inventory.inventory.output_bytes == 131111U && old_counts.decoder == 0U &&
                w::bind_classic_streamed_data(old_inventory).size() == 3U);
        constexpr auto profile_error = "classic streamed Unicode extraction inventory profile";
        refuses([&] { (void)w::bind_classic_streamed_unicode_data(old_inventory); }, profile_error, refusals);

        Counts census;
        const auto inventory = verify(raw, census);
        const auto bindings = w::bind_classic_streamed_unicode_data(inventory);
        const auto empty_node =
            std::ranges::find_if(bindings, [](const auto& b) { return b.kind == Kind::AbsentEmpty; });
        const auto data_node = std::ranges::find_if(bindings, [](const auto& b) { return b.kind == Kind::Resource; });
        require(empty_node != bindings.end() && data_node != bindings.end() && data_node->proof_index.has_value());
        const auto empty = *empty_node;
        const auto data = *data_node;
        const auto index = *data.proof_index;
        const auto dir = std::ranges::find_if(inventory.inventory.nodes,
                                              [](const auto& n) { return n.directory && !n.path.empty(); });
        require(dir != inventory.inventory.nodes.end());
        const auto dir_index = static_cast<std::size_t>(dir - inventory.inventory.nodes.begin());
        const auto deny_inventory = [&](auto mutate, std::string_view reason) {
            auto bad = inventory;
            mutate(bad);
            refuses([&] { (void)w::bind_classic_streamed_unicode_data(bad); }, reason, refusals);
        };
        deny_inventory([](auto& v) { v.profile_kind = w::RawMetadataProfileKind::ascii_only; }, profile_error);
        deny_inventory([](auto& v) { v.source_extent = 0U; }, profile_error);
        deny_inventory([](auto& v) { v.source_extent = w::kStreamedClassicInputBytes + 1U; }, profile_error);
        deny_inventory([](auto& v) { v.codec = static_cast<w::Codec>(255U); }, profile_error);
        deny_inventory([](auto& v) { v.logical_chunk = 32768U; }, profile_error);
        deny_inventory([](auto& v) { v.resources.clear(); }, profile_error);
        deny_inventory([](auto& v) { v.inventory.nodes.resize(1U); }, profile_error);
        deny_inventory([](auto& v) { v.inventory.nodes.front().directory = false; }, profile_error);
        deny_inventory([](auto& v) { v.inventory.nodes.front().empty_without_resource = true; }, profile_error);
        deny_inventory([](auto& v) { v.inventory.nodes.front().hash[0U] = 1U; }, profile_error);
        deny_inventory([](auto& v) { v.inventory.nodes.front().file.logical = 1U; }, profile_error);
        deny_inventory([](auto& v) { v.decoded_resource_bytes = w::kStreamedClassicResourceBytes + 1U; },
                       profile_error);
        deny_inventory([](auto& v) { v.inventory.output_bytes = w::kStreamedClassicOutputBytes + 1U; }, profile_error);
        deny_inventory([&](auto& v) { v.inventory.nodes[empty.node_index].path.clear(); },
                       "classic streamed Unicode extraction node profile");
        deny_inventory([&](auto& v) { v.inventory.nodes[dir_index].empty_without_resource = true; },
                       "classic streamed Unicode extraction directory payload");
        deny_inventory([&](auto& v) { v.inventory.nodes[empty.node_index].empty_without_resource = false; },
                       "classic streamed Unicode extraction missing data proof");
        deny_inventory([&](auto& v) { v.inventory.nodes[empty.node_index].hash[0U] = 1U; },
                       "raw absent empty stream identity");
        deny_inventory([&](auto& v) { v.inventory.nodes[empty.node_index].file.logical = 1U; },
                       "raw absent empty stream identity");
        deny_inventory([&](auto& v) { v.inventory.nodes[data.node_index].empty_without_resource = true; },
                       "raw absent empty stream identity");
        deny_inventory([](auto& v) { ++v.unique_data_resources; },
                       "classic streamed Unicode extraction lookup closure");
        deny_inventory([](auto& v) { ++v.decoded_resource_bytes; },
                       "classic streamed Unicode extraction lookup closure");
        deny_inventory([](auto& v) { ++v.inventory.output_bytes; },
                       "classic streamed Unicode extraction expanded output");
        deny_inventory([&](auto& v) { --v.resources[index].lookup_entry.refs; },
                       "classic streamed Unicode extraction data reference");
        deny_inventory([&](auto& v) { ++v.resources[index].lookup_entry.refs; },
                       "classic streamed Unicode extraction reference closure");
        deny_inventory([&](auto& v) { v.resources.push_back(v.resources[index]); },
                       "classic streamed Unicode extraction duplicate resource proof");
        deny_inventory([](auto& v) { ++v.inventory.metadata.logical; },
                       "classic streamed Unicode extraction metadata proof");
        deny_inventory([&](auto& v) { v.resources[index].observed.digest[0U] ^= 1U; },
                       "classic streamed extraction resource proof extent");
        deny_inventory([&](auto& v) { ++v.resources[index].observed.raw_windows; },
                       "classic streamed extraction raw resource receipt");

        const auto deny_capture = [&](Binding bad, std::string_view reason) {
            Counts calls;
            refuses([&] { (void)capture(raw, inventory, bad, calls); }, reason, refusals);
            require(idle(calls));
        };
        constexpr auto binding_error = "classic streamed Unicode extraction binding indexes";
        deny_capture({0U, Kind::Resource, index}, binding_error);
        deny_capture({inventory.inventory.nodes.size(), Kind::Resource, index}, binding_error);
        deny_capture({data.node_index, Kind::Resource, std::nullopt}, binding_error);
        deny_capture({data.node_index, Kind::Resource, inventory.resources.size()}, binding_error);
        deny_capture({data.node_index, static_cast<Kind>(255U), index}, binding_error);
        deny_capture({data.node_index, Kind::Resource, 0U}, "classic streamed Unicode extraction binding identity");
        deny_capture({empty.node_index, Kind::Resource, index}, "classic streamed Unicode extraction binding identity");
        deny_capture({dir_index, Kind::Resource, index}, "classic streamed Unicode extraction binding identity");

        const auto deny_empty = [&](Binding bad, std::string_view reason) {
            refuses([&] { w::require_classic_streamed_unicode_empty_binding(inventory, bad); }, reason, refusals);
        };
        constexpr auto empty_error = "classic streamed Unicode empty binding indexes";
        deny_empty({0U, Kind::AbsentEmpty, std::nullopt}, empty_error);
        deny_empty({inventory.inventory.nodes.size(), Kind::AbsentEmpty, std::nullopt}, empty_error);
        deny_empty({empty.node_index, Kind::AbsentEmpty, index}, empty_error);
        deny_empty({empty.node_index, static_cast<Kind>(255U), std::nullopt}, empty_error);
        deny_empty({data.node_index, Kind::AbsentEmpty, std::nullopt}, "raw absent empty stream identity");
        deny_empty({dir_index, Kind::AbsentEmpty, std::nullopt}, "raw absent empty stream identity");

        auto corrupt = raw;
        const auto at = static_cast<std::size_t>(inventory.resources[index].lookup_entry.resource.stored.offset);
        corrupt.at(at) ^= 1U;
        Counts corrupt_calls;
        refuses([&] { (void)capture(corrupt, inventory, data, corrupt_calls); },
                "classic stream resource digest mismatch", refusals);
        require(corrupt_calls.reads != 0U && corrupt_calls.decoder == 0U);

        Counts lzx_counts;
        auto lzx_inventory = verify(lzx, lzx_counts);
        const auto lzx_bindings = w::bind_classic_streamed_unicode_data(lzx_inventory);
        const auto chosen = std::ranges::find_if(lzx_bindings, [](const auto& b) { return b.kind == Kind::Resource; });
        require(chosen != lzx_bindings.end() && chosen->proof_index.has_value());
        auto& receipt = lzx_inventory.resources[*chosen->proof_index].observed;
        require(receipt.compressed_chunks == 2U && receipt.stored_chunks == 1U);
        --receipt.compressed_chunks;
        ++receipt.stored_chunks;
        Counts receipt_calls;
        refuses([&] { (void)capture(lzx, lzx_inventory, *chosen, receipt_calls); },
                "classic streamed Unicode extraction second complete receipt", refusals);
        require(receipt_calls.decoder == 2U && receipt_calls.reads != 0U);

        require(captures == 9U && absences == 9U && refusals == 69U);
        std::printf(
            "FLITZ_WIM_HELD_STREAMED_UNICODE_BINDING positives=7 captures=%zu absences=%zu refusals=%zu "
            "resource_join=YES raw=YES lzx=YES xpress=STORED_ONLY windows_ordinal=NO extraction=NO shipping=NO\n",
            captures, absences, refusals);
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

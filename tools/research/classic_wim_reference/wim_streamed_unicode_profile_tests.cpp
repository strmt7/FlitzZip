#include "wim/classic/wim_classic_data_bindings.hpp"
#include "wim/classic/wim_lzx32_decode.hpp"
#include "../../../tests/cpp/wim_streamed_extraction_fixture.hpp"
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
namespace old = flitz::research::wim_streamed_fixture;
namespace {
void require(bool accepted) {
    if (!accepted)
        throw std::runtime_error("held streamed Unicode control failed");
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
    throw std::runtime_error("streamed Unicode refusal absent");
}
void check_inventory(const w::ClassicStreamedInventory& result, bool empty_only, bool ascii, std::size_t extent,
                     w::Codec codec) {
    const auto& inventory = result.inventory;
    require(result.profile_kind == w::RawMetadataProfileKind::unicode_names_and_empty_files && result.codec == codec &&
            result.logical_chunk == (codec == w::Codec::none ? 0U : 32768U) && inventory.nodes.size() == 5U &&
            inventory.nodes.front().directory && inventory.nodes.front().path.empty() &&
            inventory.output_bytes == (empty_only ? 0U : 2U * extent) &&
            inventory.retained_path_charge == (ascii ? 335U : 371U) && inventory.metadata.logical == 632U &&
            result.resources.size() == (empty_only ? 1U : 2U) &&
            result.unique_data_resources == (empty_only ? 0U : 1U));
    const auto& dir = f::node(inventory, ascii ? "CAFE" : f::kDir);
    const auto& nested = f::node(inventory, ascii ? "CAFE/12345.txt" : f::kNested);
    const auto& absent = f::node(inventory, ascii ? "empty-a.txt" : f::kEmpty);
    const auto& repeat = f::node(inventory, f::kRepeat);
    require(dir.directory && dir.file == w::Resource{} && !nested.directory && !repeat.directory &&
            absent.empty_without_resource && !absent.directory && absent.hash == w::Hash{} &&
            absent.file == w::Resource{});
    if (empty_only) {
        require(nested.empty_without_resource && repeat.empty_without_resource && nested.file == w::Resource{} &&
                repeat.file == w::Resource{} && result.decoded_resource_bytes == inventory.metadata.logical);
    } else {
        require(!nested.empty_without_resource && !repeat.empty_without_resource && nested.file == repeat.file &&
                nested.hash == repeat.hash && nested.file.logical == extent &&
                result.resources[1U].lookup_entry.refs == 2U && result.resources[1U].observed.digest == nested.hash &&
                result.decoded_resource_bytes == inventory.metadata.logical + extent);
    }
}
}  // namespace

int main() {
    try {
        std::size_t positives = 0U, refusals = 0U;
        const auto raw = f::make(f::kTiny, w::Codec::none, f::kTiny);
        const auto metadata = f::make(f::kTiny, w::Codec::none, f::kTiny, f::Variant::metadata_only);
        const auto ascii = f::make(f::kTiny, w::Codec::none, f::kTiny, f::Variant::ascii_metadata_only);
        const auto old_fixture = old::make_fixture();
        const auto packed_record = old::compressed_record();
        const auto lzx = f::make(old_fixture.plain, w::Codec::lzx, packed_record);
        const auto xpress_bypass = f::make(f::kTiny, w::Codec::xpress, f::kTiny);
        require(raw.size() == 1758U &&
                w::legacy_sha1(raw) == w::Hash{0xceU, 0x45U, 0x74U, 0xaaU, 0x87U, 0x67U, 0xb4U, 0x03U, 0x1cU, 0x36U,
                                               0xbeU, 0x3aU, 0xbcU, 0xb2U, 0x84U, 0xf8U, 0xf3U, 0x99U, 0xfbU, 0xd8U});
        require(metadata.size() == 1690U &&
                w::legacy_sha1(metadata) == w::Hash{0x82U, 0xbaU, 0x6aU, 0x13U, 0x93U, 0x69U, 0x0dU,
                                                    0x13U, 0x61U, 0xd7U, 0xa1U, 0x99U, 0xd2U, 0x5eU,
                                                    0xa0U, 0xe5U, 0x8eU, 0x11U, 0xb0U, 0x4bU});
        require(ascii.size() == 1690U &&
                w::legacy_sha1(ascii) == w::Hash{0x0dU, 0xd7U, 0xe1U, 0xa6U, 0xf9U, 0xe1U, 0xe0U, 0x51U, 0x23U, 0x52U,
                                                 0xedU, 0xe6U, 0x66U, 0x9aU, 0x6cU, 0x2aU, 0x8cU, 0x4dU, 0x5dU, 0x65U});
        require(lzx.size() == 1965U &&
                w::legacy_sha1(lzx) == w::Hash{0xa1U, 0x8dU, 0xd5U, 0x65U, 0x7dU, 0x61U, 0xa8U, 0x74U, 0x9fU, 0x34U,
                                               0xd6U, 0x1bU, 0x7bU, 0x9cU, 0xa8U, 0xebU, 0xcfU, 0xa8U, 0x2fU, 0x7cU});
        require(xpress_bypass.size() == 1758U &&
                w::legacy_sha1(xpress_bypass) == w::Hash{0x47U, 0x39U, 0xe9U, 0xfdU, 0xb5U, 0x7fU, 0x27U,
                                                         0xf4U, 0x82U, 0x35U, 0x98U, 0x24U, 0xf3U, 0x2bU,
                                                         0x12U, 0x9dU, 0x4fU, 0x85U, 0xbdU, 0x4eU});
        for (const auto* bytes : {&raw, &metadata, &ascii, &lzx, &xpress_bypass}) {
            const bool empty_only = bytes == &metadata || bytes == &ascii;
            const auto codec =
                bytes == &lzx ? w::Codec::lzx : (bytes == &xpress_bypass ? w::Codec::xpress : w::Codec::none);
            const auto extent = bytes == &lzx ? old_fixture.plain.size() : f::kTiny.size();
            Counts counts;
            const auto result = verify(*bytes, counts);
            check_inventory(result, empty_only, bytes == &ascii, extent, codec);
            require(counts.reads != 0U && counts.checkpoints != 0U && counts.pins != 0U &&
                    counts.decoder == (bytes == &lzx ? 2U : 0U));
            if (bytes == &lzx) {
                const auto& proof = result.resources[1U].observed;
                require(proof.chunks == 3U && proof.compressed_chunks == 2U && proof.stored_chunks == 1U);
            }
            if (bytes == &xpress_bypass) {
                const auto& proof = result.resources[1U].observed;
                require(proof.chunks == 1U && proof.compressed_chunks == 0U && proof.stored_chunks == 1U);
            }
            // The verification-only profile cannot cross the private ASCII
            // extraction binding boundary, including the metadata-only case.
            refuses([&] { (void)w::bind_classic_streamed_data(result); },
                    "classic streamed extraction inventory profile", refusals);
            Counts old_counts;
            refuses([&] { (void)verify(*bytes, old_counts, w::RawMetadataProfile{}); },
                    bytes == &ascii ? "raw data hash missing" : "raw ASCII name profile held", refusals);
            require(old_counts.reads != 0U && old_counts.decoder == 0U);
            ++positives;
        }
        const auto names_only = f::make(f::kTiny, w::Codec::none, f::kTiny, f::Variant::names_only);
        require(names_only.size() == 1758U &&
                w::legacy_sha1(names_only) == w::Hash{0x5eU, 0x15U, 0x94U, 0x69U, 0x05U, 0xb6U, 0x66U,
                                                      0x6cU, 0x90U, 0xbfU, 0xf3U, 0x85U, 0xd2U, 0x4cU,
                                                      0x28U, 0x73U, 0xa0U, 0xf1U, 0x4dU, 0x4dU});
        Counts names_counts;
        const auto names_inventory = verify(names_only, names_counts);
        require(names_inventory.inventory.output_bytes == 48U && names_inventory.unique_data_resources == 1U &&
                names_inventory.resources[1U].lookup_entry.refs == 3U &&
                std::ranges::none_of(names_inventory.inventory.nodes,
                                     [](const auto& row) { return row.empty_without_resource; }));
        refuses([&] { (void)w::bind_classic_streamed_data(names_inventory); },
                "classic streamed extraction inventory profile", refusals);
        ++positives;
        // Existing ASCII success/extraction bindings remain exactly usable.
        Counts old_counts;
        const auto old_inventory = verify(old_fixture.raw, old_counts, {});
        require(old_inventory.profile_kind == w::RawMetadataProfileKind::ascii_only &&
                old_inventory.inventory.output_bytes == 131111U && old_counts.decoder == 0U &&
                w::bind_classic_streamed_data(old_inventory).size() == 3U);
        ++positives;

        using V = f::Variant;
        constexpr std::array invalid{V::foreign_alias, V::nul, V::unpaired, V::blocked, V::reserved_stem, V::bad_refs};
        constexpr std::array<std::string_view, invalid.size()> reasons{
            "raw sibling alias",       "raw Unicode name NUL",    "raw Unicode name surrogate",
            "raw unsafe Unicode name", "raw unsafe Unicode name", "raw lookup reference closure",
        };
        constexpr std::array<w::Hash, invalid.size()> invalid_digests{
            w::Hash{0x04U, 0xe0U, 0xfdU, 0xebU, 0x7aU, 0xb9U, 0xd6U, 0xb8U, 0x71U, 0x1cU,
                    0xdbU, 0x23U, 0xbdU, 0x8fU, 0x0eU, 0x2dU, 0x1eU, 0x7eU, 0xf4U, 0x6aU},
            w::Hash{0x50U, 0xaaU, 0x87U, 0x81U, 0x55U, 0x43U, 0x74U, 0x24U, 0x62U, 0xc1U,
                    0x0fU, 0x09U, 0xdbU, 0xa4U, 0x11U, 0x30U, 0x08U, 0x5fU, 0x03U, 0xe2U},
            w::Hash{0xc9U, 0x11U, 0x2fU, 0xadU, 0x02U, 0xcdU, 0x0eU, 0x74U, 0x80U, 0xabU,
                    0x51U, 0x8cU, 0x8cU, 0x70U, 0xf0U, 0xfbU, 0xc6U, 0xe7U, 0x6dU, 0x6fU},
            w::Hash{0xd2U, 0xc9U, 0x26U, 0xffU, 0xf9U, 0x06U, 0x6aU, 0x87U, 0x69U, 0xa5U,
                    0x75U, 0x0eU, 0x7dU, 0xe3U, 0xeaU, 0xa8U, 0xc0U, 0xb6U, 0xa9U, 0xebU},
            w::Hash{0xa1U, 0xabU, 0xe1U, 0x5fU, 0x63U, 0x39U, 0xc5U, 0xcdU, 0xa2U, 0x3cU,
                    0xaeU, 0x24U, 0xaeU, 0xf4U, 0xdaU, 0xbbU, 0x80U, 0x36U, 0x41U, 0xf1U},
            w::Hash{0x78U, 0x7fU, 0x89U, 0x36U, 0xaeU, 0x35U, 0x3aU, 0xf7U, 0xb5U, 0x64U,
                    0xa0U, 0x64U, 0xc1U, 0xb8U, 0x64U, 0x17U, 0x00U, 0xe7U, 0x96U, 0xedU},
        };
        for (std::size_t i = 0U; i < invalid.size(); ++i) {
            // Complete metadata hashes and LZX geometry remain valid. Every
            // refusal must precede the first real compressed data decode.
            const auto damaged = f::make(old_fixture.plain, w::Codec::lzx, packed_record, invalid[i]);
            require(damaged.size() == 1965U && w::legacy_sha1(damaged) == invalid_digests[i]);
            Counts counts;
            refuses([&] { (void)verify(damaged, counts); }, reasons[i], refusals);
            require(counts.reads != 0U && counts.decoder == 0U);
        }
        const std::array<w::RawMetadataProfile, 3U> forged{
            w::RawMetadataProfile{w::RawMetadataProfileKind::ascii_only, component, compare},
            w::RawMetadataProfile{w::RawMetadataProfileKind::unicode_names_and_empty_files, component, nullptr},
            w::RawMetadataProfile{static_cast<w::RawMetadataProfileKind>(255U), component, compare},
        };
        for (const auto& profile : forged) {
            Counts counts;
            refuses([&] { (void)verify(lzx, counts, profile); }, "raw metadata profile callbacks", refusals);
            require(counts.reads == 0U && counts.decoder == 0U && counts.checkpoints == 0U && counts.pins == 0U);
        }
        Counts limited;
        auto budget = w::ClassicStreamedInventoryBudget{};
        budget.expanded_output_bytes = 31U;
        refuses([&] { (void)verify(raw, limited, unicode, budget); }, "raw output limit", refusals);
        require(limited.decoder == 0U);
        budget = {};
        budget.metadata_bytes = 1U;
        refuses([&] { (void)verify(raw, limited, unicode, budget); }, "classic streamed inventory metadata budget",
                refusals);
        budget = {};
        budget.resource_logical_bytes = 1U;
        refuses([&] { (void)verify(raw, limited, unicode, budget); }, "classic streamed inventory resource budget",
                refusals);

        Counts cancelled;
        bool did_cancel = false;
        try {
            (void)verify(lzx, cancelled, unicode, {}, 5U);
        } catch (const Cancelled&) {
            did_cancel = true;
        }
        require(did_cancel && cancelled.checkpoints == 5U && cancelled.decoder == 0U);
        ++refusals;
        Counts retry;
        check_inventory(verify(lzx, retry), false, false, old_fixture.plain.size(), w::Codec::lzx);
        require(retry.decoder == 2U);
        ++positives;
        require(positives == 8U && refusals == 24U);
        std::printf("FLITZ_WIM_HELD_STREAMED_UNICODE positives=%zu refusals=%zu raw=YES lzx=YES "
                    "xpress=STORED_ONLY windows_ordinal=NO extraction=NO shipping=NO\n",
                    positives, refusals);
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

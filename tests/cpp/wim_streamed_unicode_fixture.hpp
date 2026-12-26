#pragma once

// Original bounded fixture-only assembler. Reuse the existing ASCII writer
// for the exact dentry grammar, replace only counted UTF16 name units and
// absent unnamed-stream identities, then rebuild the complete lookup/XML
// geometry. Existing compressed fixture bytes are copied, not re-encoded.
// No vendor archive, production writer, or externally supplied paths.
#include "wim/classic/wim_classic_streamed_inventory.hpp"
#include "../../tools/research/classic_wim_reference/wim_raw_writer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace flitz::research::wim_streamed_unicode_fixture {
namespace w = flitz::research::wim;
using Bytes = std::vector<w::Byte>;
enum class Variant {
    mixed,
    names_only,
    metadata_only,
    ascii_metadata_only,
    foreign_alias,
    nul,
    unpaired,
    blocked,
    reserved_stem,
    bad_refs,
};

inline void check(bool accepted) {
    if (!accepted)
        throw std::runtime_error("streamed Unicode fixture assembly failed");
}
inline constexpr std::string_view kDir = "caf\xc3\xa9";
inline constexpr std::string_view kNested = "caf\xc3\xa9/\xe6\x97\xa5\xe6\x9c\xac-\xf0\x9f\x9a\x80.txt";
inline constexpr std::string_view kEmpty = "empty-\xc3\xa9.txt";
inline constexpr std::string_view kRepeat = "empty-b.txt";
inline constexpr std::array<w::Byte, 16U> kTiny{
    1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U, 9U, 10U, 11U, 12U, 13U, 14U, 15U, 16U,
};
inline const w::RawNode& node(const w::RawInventory& inventory, std::string_view path) {
    const auto it = std::ranges::find_if(inventory.nodes, [path](const auto& entry) { return entry.path == path; });
    check(it != inventory.nodes.end());
    return *it;
}
inline void name(Bytes& metadata, const w::RawInventory& inventory, std::string_view path, std::u16string_view units) {
    const auto at = node(inventory, path).offset;
    check(w::get(metadata, at + 100U, 2U) == 2U * units.size());
    for (std::size_t i = 0U; i < units.size(); ++i)
        w::raw_writer_detail::put(metadata, at + 102U + 2U * i, 2U, units[i]);
}
inline void absent(Bytes& metadata, const w::RawInventory& inventory, std::string_view path) {
    const auto& row = node(inventory, path);
    check(!row.directory && !row.empty_without_resource && row.file.logical != 0U && row.offset <= metadata.size() &&
          metadata.size() - row.offset >= 84U);
    for (std::size_t i = 0U; i < w::Hash{}.size(); ++i)
        metadata.at(row.offset + 64U + i) = 0U;
}
inline bool metadata_only(Variant variant) {
    return variant == Variant::metadata_only || variant == Variant::ascii_metadata_only;
}
inline Bytes make(w::View body, w::Codec codec, w::View stored, Variant variant = Variant::mixed) {
    using namespace w::raw_writer_detail;
    check(!body.empty() && body.size() <= 65836U && !stored.empty() && stored.size() <= body.size());
    check((codec == w::Codec::none && std::ranges::equal(body, stored)) || codec == w::Codec::xpress ||
          codec == w::Codec::lzx);
    const bool only_metadata = metadata_only(variant);
    check(!only_metadata || codec == w::Codec::none);
    w::RawWriteImage image;
    image.guid[0U] = 0x51U;
    image.name = "Streamed Unicode fixture";
    constexpr auto time = UINT64_C(132537600000000000);
    image.root_filetimes = {time, time, time};
    image.entries = {
        {.path = "CAFE", .directory = true, .filetimes = {time, time, time}, .bytes = {}},
        {.path = "CAFE/12345.txt", .directory = false, .filetimes = {time, time, time}, .bytes = body},
        {.path = "empty-a.txt", .directory = false, .filetimes = {time, time, time}, .bytes = body},
        {.path = "empty-b.txt", .directory = false, .filetimes = {time, time, time}, .bytes = body},
    };
    const auto raw = w::write_raw_image(image);
    const auto inventory = w::raw_inventory(raw);
    const auto summary = w::parse(raw, w::kStreamedClassicIngress);
    check(inventory.nodes.size() == 5U && inventory.output_bytes == 3U * body.size() && summary.entries.size() == 2U &&
          summary.entries[1U].refs == 3U && summary.entries[1U].hash == w::legacy_sha1(body));
    const auto old_metadata = w::extent(raw, inventory.metadata);
    Bytes metadata(old_metadata.begin(), old_metadata.end());
    if (variant != Variant::ascii_metadata_only) {
        name(metadata, inventory, "CAFE", u"caf\u00e9");
        name(metadata, inventory, "CAFE/12345.txt", u"\u65e5\u672c-\U0001f680.txt");
        name(metadata, inventory, "empty-a.txt", u"empty-\u00e9.txt");
    }
    const bool names_only = variant == Variant::names_only;
    if (!names_only)
        absent(metadata, inventory, "empty-a.txt");
    if (only_metadata) {
        absent(metadata, inventory, "CAFE/12345.txt");
        absent(metadata, inventory, "empty-b.txt");
    }
    if (variant == Variant::foreign_alias)
        name(metadata, inventory, "empty-b.txt", u"empty-\u00c9.txt");
    if (variant == Variant::nul)
        put(metadata, node(inventory, "CAFE/12345.txt").offset + 102U, 2U, 0U);
    if (variant == Variant::unpaired)
        put(metadata, node(inventory, "CAFE/12345.txt").offset + 102U, 2U, 0xd800U);
    if (variant == Variant::blocked)
        name(metadata, inventory, "empty-a.txt", u"blocked.txt");
    if (variant == Variant::reserved_stem)
        name(metadata, inventory, "empty-a.txt", u"COM\u00b9 .abcde");

    Bytes out(raw.begin(), raw.begin() + static_cast<std::ptrdiff_t>(w::kClassicHeaderBytes));
    if (codec != w::Codec::none) {
        put(out, 16U, 4U, codec == w::Codec::xpress ? 0x20082U : 0x40082U);
        put(out, 20U, 4U, 32768U);
    }
    w::Resource data{};
    if (!only_metadata) {
        const auto at = append(out, stored, kWire);
        data = {{at, stored.size()}, body.size(), static_cast<std::uint8_t>(codec == w::Codec::none ? 0U : 4U)};
    }
    const auto meta_at = append(out, metadata, kWire);
    const w::Resource meta{{meta_at, metadata.size()}, metadata.size(), 2U};
    const auto lookup_at = out.size();
    lookup_row(out, meta, 1U, w::legacy_sha1(metadata));
    const auto refs = static_cast<std::uint32_t>(names_only || variant == Variant::bad_refs ? 3U : 2U);
    if (!only_metadata)
        lookup_row(out, data, refs, w::legacy_sha1(body));
    const auto lookup_size = out.size() - lookup_at;
    descriptor(out, 48U, {{lookup_at, lookup_size}, lookup_size, 2U});
    const auto xml_at = out.size();
    const auto xml = xml_resource(image.name, 2U, 3U, only_metadata ? 0U : (names_only ? 3U : 2U) * body.size(),
                                  image.root_filetimes, xml_at);
    append(out, xml, kWire);
    descriptor(out, 72U, {{xml_at, xml.size()}, xml.size(), 2U});
    const auto selected = w::parse(out, w::kStreamedClassicIngress);
    check(selected.codec == codec && selected.entries.size() == (only_metadata ? 1U : 2U) &&
          selected.entries.front().hash == w::legacy_sha1(metadata) && selected.entries.front().resource == meta);
    if (!only_metadata)
        check(selected.entries[1U].hash == w::legacy_sha1(body) && selected.entries[1U].resource == data &&
              selected.entries[1U].refs == refs);
    return out;
}
}  // namespace flitz::research::wim_streamed_unicode_fixture

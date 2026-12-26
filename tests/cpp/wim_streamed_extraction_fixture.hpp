#pragma once

// Original authored synthetic WIM fixture shared by streamed extraction
// tests. Exact previously verified raw/packed resource grammar and fixed
// LZX literals, no acquired third-party archive or encoder.
#include "wim/classic/wim_classic_streamed_inventory.hpp"
#include "../../tools/research/classic_wim_reference/wim_raw_writer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace flitz::research::wim_streamed_fixture {
namespace w = flitz::research::wim;
using Bytes = std::vector<w::Byte>;

inline constexpr std::array<w::Byte, 94U> encoded_a{
    0x00U, 0x32U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x22U, 0x02U, 0xf5U, 0x0fU, 0xffU, 0x3fU, 0xe2U, 0xffU,
    0x00U, 0x40U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x41U, 0x44U, 0xffU, 0x1bU, 0xffU, 0xffU, 0x08U, 0xfaU,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x08U, 0x00U, 0x1fU, 0x88U, 0xffU, 0xffU, 0xeeU, 0xffU, 0xffU, 0xbfU,
    0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU,
    0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0x00U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
};
inline constexpr std::array<w::Byte, 94U> encoded_b{
    0x00U, 0x32U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x22U, 0x02U, 0xf5U, 0x0fU, 0xffU, 0xbfU, 0xe0U, 0xffU,
    0x00U, 0x40U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x41U, 0x44U, 0xffU, 0x1bU, 0xffU, 0xffU, 0x08U, 0xfaU,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x08U, 0x00U, 0x1fU, 0x88U, 0xffU, 0xffU, 0xeeU, 0xffU, 0xffU, 0xbfU,
    0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU,
    0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0x00U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
};
inline constexpr std::array<w::Byte, 17U> tail{
    0xe8U, 0x01U, 0x02U, 0x03U, 0x04U, 0x00U, 0x09U, 0x80U, 0xffU,
    0x08U, 0x07U, 0x06U, 0x05U, 0x04U, 0x03U, 0x02U, 0x01U,
};
inline void check(bool value) {
    if (!value)
        throw std::runtime_error("classic streamed inventory control failed");
}
inline void append(Bytes& out, w::View next) {
    out.insert(out.end(), next.begin(), next.end());
}
inline Bytes compressed_record() {
    Bytes out(8U, 0U);
    w::raw_writer_detail::put(out, 0U, 4U, 94U);
    w::raw_writer_detail::put(out, 4U, 4U, 188U);
    append(out, encoded_a);
    append(out, encoded_b);
    append(out, tail);
    check(out.size() == 213U);
    return out;
}
struct Fixture {
    Bytes plain, tiny, raw, packed;
    w::Hash plain_hash{}, tiny_hash{};
};

inline Fixture make_fixture() {
    Fixture f;
    f.plain.assign(32768U, 0x41U);
    f.plain.insert(f.plain.end(), 32768U, 0x42U);
    append(f.plain, tail);
    f.tiny = {0x13U, 0x00U, 0xfeU, 0x71U, 0x02U};
    f.plain_hash = w::legacy_sha1(f.plain);
    f.tiny_hash = w::legacy_sha1(f.tiny);
    check(f.plain.size() == 65553U &&
          f.plain_hash == w::Hash{0xa0U, 0xf6U, 0x1eU, 0x36U, 0x0aU, 0xd4U, 0x53U, 0x29U, 0x71U, 0x81U,
                                  0x74U, 0x9fU, 0xa1U, 0x34U, 0x6dU, 0x53U, 0x94U, 0xaeU, 0x33U, 0x71U} &&
          f.tiny_hash == w::Hash{0xfeU, 0x2aU, 0x7aU, 0x23U, 0x88U, 0x2eU, 0x7aU, 0xd1U, 0x1dU, 0x73U,
                                 0x43U, 0x80U, 0xebU, 0xd6U, 0x0aU, 0x48U, 0xc8U, 0x3dU, 0xb8U, 0xbdU});
    w::RawWriteImage image;
    image.guid[0U] = 0x11U;
    image.name = "Streamed inventory fixture";
    image.root_filetimes = {1U, 2U, 3U};
    image.entries = {
        {.path = "folder", .directory = true, .filetimes = {4U, 5U, 6U}, .bytes = {}},
        {.path = "folder/alpha.bin", .directory = false, .filetimes = {7U, 8U, 9U}, .bytes = f.plain},
        {.path = "folder/repeat.bin", .directory = false, .filetimes = {10U, 11U, 12U}, .bytes = f.plain},
        {.path = "tiny.bin", .directory = false, .filetimes = {13U, 14U, 15U}, .bytes = f.tiny},
    };
    f.raw = w::write_raw_image(image);
    check(f.raw.size() == 67366U &&
          w::legacy_sha1(f.raw) == w::Hash{0xc2U, 0xe7U, 0x77U, 0xdeU, 0x4eU, 0x05U, 0x12U, 0x6fU, 0xb8U, 0x12U,
                                           0x73U, 0x25U, 0x0cU, 0xbbU, 0x55U, 0x3bU, 0x9aU, 0x8cU, 0x49U, 0xd1U});
    const auto old = w::parse(f.raw, w::kStreamedClassicIngress);
    check(old.entries.size() == 3U && old.image_count == 1U && old.codec == w::Codec::none &&
          old.entries.front().resource == w::Resource{{65766U, 632U}, 632U, 2U} &&
          old.entries.front().hash == w::Hash{0x05U, 0x22U, 0xf6U, 0x03U, 0xfcU, 0x03U, 0x6aU, 0xfeU, 0x6aU, 0xefU,
                                              0xb0U, 0x42U, 0xdeU, 0x05U, 0x5dU, 0x35U, 0xb7U, 0x51U, 0xcaU, 0x8aU});
    // Construct a second strictly authored structural classic WIM, using
    // the real original metadata and data hashes. The selected LZX data
    // resource contains two encoded chunks and stored tail; the metadata
    // resource uses a stored bypass with flag6 and one logical chunk.
    // The original XML writer regenerates the same semantic fixture at the
    // new physical prefix; this parser still treats the XML body as opaque.
    f.packed.assign(f.raw.begin(), f.raw.begin() + static_cast<std::ptrdiff_t>(w::kClassicHeaderBytes));
    w::raw_writer_detail::put(f.packed, 16U, 4U, 0x40082U);
    w::raw_writer_detail::put(f.packed, 20U, 4U, 32768U);
    std::vector<w::Entry> rows;
    rows.reserve(old.entries.size());
    const auto packed = compressed_record();
    for (const auto& entry : old.entries) {
        auto row = entry;
        const auto original = w::extent(f.raw, entry.resource);
        row.resource.stored.offset = f.packed.size();
        if (entry.resource.flags == 2U) {
            check(entry.resource.logical != 0U && entry.resource.logical <= 32768U);
            row.resource.flags = 6U;
            append(f.packed, original);
        } else if (entry.hash == f.plain_hash) {
            check(entry.resource.logical == f.plain.size() && entry.refs == 2U);
            row.resource.flags = 4U;
            row.resource.stored.size = packed.size();
            append(f.packed, packed);
        } else {
            check(entry.hash == f.tiny_hash && entry.refs == 1U && entry.resource.flags == 0U);
            append(f.packed, original);
        }
        rows.push_back(row);
    }
    const auto lookup_at = f.packed.size();
    for (const auto& row : rows)
        w::raw_writer_detail::lookup_row(f.packed, row.resource, row.refs, row.hash);
    const auto lookup_size = f.packed.size() - lookup_at;
    w::raw_writer_detail::descriptor(f.packed, 48U, {{lookup_at, lookup_size}, lookup_size, 2U});
    const auto xml_at = f.packed.size();
    const auto xml = w::raw_writer_detail::xml_resource(image.name, 2U, 3U, 131111U, image.root_filetimes, xml_at);
    append(f.packed, xml);
    w::raw_writer_detail::descriptor(f.packed, 72U, {{xml_at, xml.size()}, xml.size(), 2U});
    check(f.packed.size() == 2024U &&
          w::legacy_sha1(f.packed) == w::Hash{0xabU, 0xe2U, 0x19U, 0x49U, 0xe5U, 0xbbU, 0x8dU, 0x5dU, 0x4dU, 0x8aU,
                                              0xffU, 0xedU, 0xfaU, 0xf7U, 0xc8U, 0x2fU, 0xfbU, 0xacU, 0x22U, 0x6aU});
    const auto summary = w::parse(f.packed, w::kStreamedClassicIngress);
    check(summary.codec == w::Codec::lzx && summary.logical_chunk == 32768U &&
          summary.entries.size() == old.entries.size());
    for (std::size_t i = 0U; i < rows.size(); ++i)
        check(summary.entries[i].resource == rows[i].resource && summary.entries[i].hash == rows[i].hash &&
              summary.entries[i].refs == rows[i].refs);
    return f;
}
}  // namespace flitz::research::wim_streamed_fixture

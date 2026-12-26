#pragma once

// Original bounded multi-image fixture shared by portable and Windows native
// test drivers. The fixture creates only the three fixed synthetic archives.
// No production encoder, arbitrary image authoring, XML identity or provider.
#include "../../tools/research/classic_wim_reference/wim_raw_writer.hpp"
#include "wim/classic/wim_classic_multi_image_inventory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace flitz::research::wim_multi_image_fixture {
namespace w = flitz::research::wim;
namespace rw = flitz::research::wim::raw_writer_detail;
using Bytes = std::vector<w::Byte>;
inline constexpr std::array<w::Byte, 16U> guid{49U, 50U, 51U, 52U, 53U, 54U, 55U, 56U,
                                               57U, 58U, 59U, 60U, 61U, 62U, 63U, 64U};
inline constexpr std::array<w::Byte, 16U> shared{32U, 33U, 34U, 35U, 36U, 37U, 38U, 39U,
                                                 40U, 41U, 42U, 43U, 44U, 45U, 46U, 47U};
inline constexpr std::array<w::Byte, 5U> unique1{0x91U, 0x92U, 0x93U, 0x94U, 0x95U};
inline constexpr std::array<w::Byte, 7U> unique2{0xb1U, 0xb2U, 0xb3U, 0xb4U, 0xb5U, 0xb6U, 0xb7U};
inline constexpr std::size_t kLookup = 1092U;
inline constexpr std::size_t kMetadata1 = 236U;
inline constexpr std::size_t kMetadata2 = 724U;
inline constexpr std::size_t kXml = 1342U;
inline constexpr std::size_t kWire = 2784U;
inline constexpr std::array<std::uint64_t, 3U> root1{101U, 102U, 103U};
inline constexpr std::array<std::uint64_t, 3U> root2{201U, 202U, 203U};

inline void check(bool value) {
    if (!value)
        throw std::runtime_error("multi-image original fixture control");
}
[[nodiscard]] inline w::Hash hash_text(std::string_view text) {
    check(text.size() == 40U);
    w::Hash result{};
    const auto nibble = [](char c) -> unsigned {
        check((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
        return c <= '9' ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(c - 'a') + 10U;
    };
    for (std::size_t i = 0U; i < result.size(); ++i)
        result[i] = static_cast<w::Byte>(16U * nibble(text[2U * i]) + nibble(text[2U * i + 1U]));
    return result;
}
struct Originals {
    Bytes first;
    Bytes second;
};
[[nodiscard]] inline Originals originals() {
    // Exactly the previous original single-image writer, unchanged.
    w::RawWriteImage one{guid,
                         "One",
                         root1,
                         {{"u1.bin", false, {131U, 132U, 133U}, w::View(unique1)},
                          {"b.bin", false, {121U, 122U, 123U}, w::View(shared)},
                          {"a.bin", false, {111U, 112U, 113U}, w::View(shared)}}};
    w::RawWriteImage two{guid,
                         "Two",
                         root2,
                         {{"u2.bin", false, {221U, 222U, 223U}, w::View(unique2)},
                          {"a.bin", false, {211U, 212U, 213U}, w::View(shared)}}};
    return {w::write_raw_image(one), w::write_raw_image(two)};
}

[[nodiscard]] inline Bytes fixture(const Originals& single, w::Codec codec) {
    const auto first = w::verify_raw_lookup(single.first);
    const auto second = w::verify_raw_lookup(single.second);
    check(first.image_count == 1U && second.image_count == 1U && first.entries.size() == 3U &&
          second.entries.size() == 3U && first.entries.front().resource.flags == 2U &&
          second.entries.front().resource.flags == 2U);
    const auto meta1 = w::extent(w::View(single.first), first.entries.front().resource);
    const auto meta2 = w::extent(w::View(single.second), second.entries.front().resource);
    check(meta1.size() == 488U && meta2.size() == 368U &&
          w::legacy_sha1(meta1) == hash_text("811e5df4f83244314255059227ca0680f2f75a72") &&
          w::legacy_sha1(meta2) == hash_text("f44e36667a1305e2c54ca28e85a0c750b40c5f2e") &&
          w::legacy_sha1(shared) == hash_text("5c3f75dda77eb61ef6d04b5045bdf661f4fa608c") &&
          w::legacy_sha1(unique1) == hash_text("b38705c73a6303504f2fd501b584f31932b750d4") &&
          w::legacy_sha1(unique2) == hash_text("67d36bb7c1ed593b86446fd7a282feab41205335"));

    // Fixed original two-image outer fixture only. Packed variants deliberately
    // use one stored chunk per existing resource, not a new encoder or provider.
    Bytes archive(208U, 0U);
    constexpr std::array<w::Byte, 8U> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    std::ranges::copy(tag, archive.begin());
    rw::put(archive, 8U, 4U, 208U);
    rw::put(archive, 12U, 4U, 0x10d00U);
    const bool packed = codec != w::Codec::none;
    const auto flag = codec == w::Codec::lzx ? 0x40082U : (codec == w::Codec::xpress ? 0x20082U : 0x80U);
    rw::put(archive, 16U, 4U, flag);
    rw::put(archive, 20U, 4U, packed ? 32768U : 0U);
    std::ranges::copy(guid, archive.begin() + 24);
    rw::put(archive, 40U, 2U, 1U);
    rw::put(archive, 42U, 2U, 1U);
    rw::put(archive, 44U, 4U, 2U);
    const auto add = [&](w::View body, w::Byte kind) {
        const auto at = rw::append(archive, body, rw::kWire);
        return w::Resource{{at, body.size()}, body.size(), static_cast<w::Byte>(kind | (packed ? 4U : 0U))};
    };
    const auto common = add(shared, 0U);
    const auto one = add(unique1, 0U);
    const auto two = add(unique2, 0U);
    const auto first_meta = add(meta1, 2U);
    const auto second_meta = add(meta2, 2U);
    check(common.stored.offset == 208U && one.stored.offset == 224U && two.stored.offset == 229U &&
          first_meta.stored.offset == kMetadata1 && second_meta.stored.offset == kMetadata2 &&
          archive.size() == kLookup);
    rw::lookup_row(archive, first_meta, 1U, w::legacy_sha1(meta1));
    rw::lookup_row(archive, second_meta, 1U, w::legacy_sha1(meta2));
    rw::lookup_row(archive, common, 3U, w::legacy_sha1(shared));
    rw::lookup_row(archive, one, 1U, w::legacy_sha1(unique1));
    rw::lookup_row(archive, two, 1U, w::legacy_sha1(unique2));
    rw::descriptor(archive, 48U, {{kLookup, 250U}, 250U, 2U});
    check(archive.size() == kXml);
    constexpr std::string_view xml =
        "<WIM><IMAGE INDEX=\"1\"><NAME>One</NAME><DIRCOUNT>1</DIRCOUNT><FILECOUNT>3</FILECOUNT>"
        "<TOTALBYTES>37</TOTALBYTES><HARDLINKBYTES>0</HARDLINKBYTES>"
        "<CREATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x00000065</LOWPART></CREATIONTIME>"
        "<LASTMODIFICATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x00000067</LOWPART>"
        "</LASTMODIFICATIONTIME></IMAGE>"
        "<IMAGE INDEX=\"2\"><NAME>Two</NAME><DIRCOUNT>1</DIRCOUNT><FILECOUNT>2</FILECOUNT>"
        "<TOTALBYTES>23</TOTALBYTES><HARDLINKBYTES>0</HARDLINKBYTES>"
        "<CREATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x000000C9</LOWPART></CREATIONTIME>"
        "<LASTMODIFICATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x000000CB</LOWPART>"
        "</LASTMODIFICATIONTIME></IMAGE><TOTALBYTES>1342</TOTALBYTES></WIM>";
    Bytes xml_body{255U, 254U};
    for (const auto c : xml) {
        xml_body.push_back(static_cast<w::Byte>(static_cast<unsigned char>(c)));
        xml_body.push_back(0U);
    }
    check(xml_body.size() == 1442U &&
          w::legacy_sha1(xml_body) == hash_text("f57e40271298730542cb637bab7182409be85bbf"));
    const auto xml_at = rw::append(archive, xml_body, rw::kWire);
    rw::descriptor(archive, 72U, {{xml_at, xml_body.size()}, xml_body.size(), 2U});
    const auto wanted = codec == w::Codec::lzx      ? "64b4ce7f646810309b36d10b0e33d5c9f637c632"
                        : codec == w::Codec::xpress ? "5f26da5d295550d3d7bb42643c6ce081a9a42329"
                                                    : "a536ed9e027a6a0efb93bf349a0f484f96b54848";
    check(archive.size() == kWire && w::legacy_sha1(archive) == hash_text(wanted));
    return archive;
}

inline void repair_second_metadata_hash(Bytes& bytes) {
    const auto body = w::View(bytes).subspan(kMetadata2, 368U);
    const auto digest = w::legacy_sha1(body);
    std::ranges::copy(digest, bytes.begin() + static_cast<std::ptrdiff_t>(kLookup + 50U + 30U));
}
}  // namespace flitz::research::wim_multi_image_fixture

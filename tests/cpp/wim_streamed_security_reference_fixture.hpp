#pragma once

// Original bounded synthetic single-image security-reference fixtures shared
// by portable and any separately qualified native verification-only tests.
// Reuse the exact original literals and writer field helpers. Packed variants
// deliberately use one stored chunk, not a new encoder or stock-image claim.
#include "../../tools/research/classic_wim_reference/wim_raw_writer.hpp"
#include "../../tools/research/classic_wim_reference/wim_security_dentry_reference_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace flitz::research::wim_streamed_security_reference_fixture {
namespace w = flitz::research::wim;
namespace rw = flitz::research::wim::raw_writer_detail;
namespace f = wim_security_reference_fixture;
using Bytes = std::vector<w::Byte>;

inline constexpr std::array<w::Byte, 16U> guid{49U, 50U, 51U, 52U, 53U, 54U, 55U, 56U,
                                               57U, 58U, 59U, 60U, 61U, 62U, 63U, 64U};
inline constexpr std::array<w::Byte, 3U> payload{0x61U, 0x62U, 0x63U};
inline constexpr std::size_t kDataAt = 208U, kMetadataAt = 211U;
inline constexpr std::array<w::Codec, 3U> kCodecs{w::Codec::none, w::Codec::xpress, w::Codec::lzx};

struct WirePin {
    std::size_t metadata_bytes, wire_bytes;
    std::string_view legacy;
};
inline constexpr std::array<WirePin, 18U> kWires{{
    WirePin{360U, 1459U, "03b25d22ef193c594f239792b09e46a5ce5ccb27"},
    WirePin{360U, 1459U, "423ee5ba4479628f62cca0faae7f7091e0d5170a"},
    WirePin{360U, 1459U, "60974244a37c9a1423ca5727da0796b63c139009"},
    WirePin{472U, 1571U, "7e70330f491f3eede0220fbc24990f255d143789"},
    WirePin{472U, 1571U, "7e060c993401f7ee3d18277f81a24701ce0bcda0"},
    WirePin{472U, 1571U, "85addc32545a23d9c8463ba97800bdcdb4b3d9db"},
    WirePin{568U, 1667U, "586ecd9a030fbb49186d5fbd9e4f66c13a3f4d20"},
    WirePin{568U, 1667U, "7943ea6c673686ff2adbf86b9bfcb6b23809853f"},
    WirePin{568U, 1667U, "5b53d10831ba3f95c2c696187a111fe210b40682"},
    WirePin{568U, 1667U, "2c274793d52d8b1491eb61e040eb474489195af2"},
    WirePin{568U, 1667U, "0eaf8ba4b42370421fec3c9bdf4f55405e8a0a1a"},
    WirePin{568U, 1667U, "fe8ee5d21ed3f94ac16016566910cbd9475a9b0a"},
    WirePin{656U, 1755U, "c802a1027ffc7859881813476c9a4be2ed953a7e"},
    WirePin{656U, 1755U, "8ff09526b832426677a53ea0e324719ed9ae893b"},
    WirePin{656U, 1755U, "16f025067a623f66b0bd546eecc269c7da345590"},
    WirePin{8040U, 9141U, "2fb9884df15a3253ac01f6a693cfb16762611413"},
    WirePin{8040U, 9141U, "a1d6e5e8246733940dccd4bdb67d9196d279fb51"},
    WirePin{8040U, 9141U, "3bfc9e58a6685cb39322d99d03d7ef70c34aaf08"},
}};
struct Wire {
    Bytes bytes;
    std::size_t metadata_bytes{}, lookup_at{};
};

inline void check(bool accepted) {
    if (!accepted)
        throw std::runtime_error("security reference original fixture control");
}
[[nodiscard]] inline Bytes unhex(std::string_view text) {
    const auto digit = [](char c) -> unsigned {
        check((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
        return c <= '9' ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(c - 'a') + 10U;
    };
    check(text.size() % 2U == 0U);
    Bytes value(text.size() / 2U);
    for (std::size_t n = 0U; n < value.size(); ++n)
        value[n] = static_cast<w::Byte>((digit(text[2U * n]) << 4U) | digit(text[2U * n + 1U]));
    return value;
}
[[nodiscard]] inline w::Hash hash_text(std::string_view text) {
    const auto decoded = unhex(text);
    w::Hash result{};
    check(decoded.size() == result.size());
    std::ranges::copy(decoded, result.begin());
    return result;
}
[[nodiscard]] inline std::size_t codec_index(w::Codec codec) {
    const auto it = std::ranges::find(kCodecs, codec);
    check(it != kCodecs.end());
    return static_cast<std::size_t>(it - kCodecs.begin());
}

[[nodiscard]] inline Wire fixture(std::size_t role, w::Codec codec) {
    check(role < f::kCases.size());
    const auto& expected = kWires[3U * role + codec_index(codec)];
    const auto metadata = unhex(f::kCases[role].body);
    check(metadata.size() == expected.metadata_bytes && w::legacy_sha1(metadata) == hash_text(f::kCases[role].legacy) &&
          w::legacy_sha1(payload) == hash_text("a9993e364706816aba3e25717850c26c9cd0d89d"));
    Bytes archive(208U, 0U);
    constexpr std::array<w::Byte, 8U> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    std::ranges::copy(tag, archive.begin());
    rw::put(archive, 8U, 4U, 208U);
    rw::put(archive, 12U, 4U, 0x10d00U);
    const bool packed = codec != w::Codec::none;
    const auto flags = codec == w::Codec::lzx ? 0x40082U : (codec == w::Codec::xpress ? 0x20082U : 0x80U);
    rw::put(archive, 16U, 4U, flags);
    rw::put(archive, 20U, 4U, packed ? 32768U : 0U);
    std::ranges::copy(guid, archive.begin() + 24);
    rw::put(archive, 40U, 2U, 1U);
    rw::put(archive, 42U, 2U, 1U);
    rw::put(archive, 44U, 4U, 1U);
    const auto data_at = rw::append(archive, payload, rw::kWire);
    const auto metadata_at = rw::append(archive, metadata, rw::kWire);
    check(data_at == kDataAt && metadata_at == kMetadataAt);
    const auto lookup_at = archive.size();
    rw::lookup_row(archive, {{metadata_at, metadata.size()}, metadata.size(), static_cast<w::Byte>(packed ? 6U : 2U)},
                   1U, w::legacy_sha1(metadata));
    rw::lookup_row(archive, {{data_at, payload.size()}, payload.size(), static_cast<w::Byte>(packed ? 4U : 0U)}, 1U,
                   w::legacy_sha1(payload));
    rw::descriptor(archive, 48U, {{lookup_at, 100U}, 100U, 2U});
    const auto xml_at = archive.size();
    const auto xml = rw::xml_resource("SecurityReferences", 2U, 1U, 3U, {0U, 0U, 0U}, xml_at);
    rw::append(archive, xml, rw::kWire);
    rw::descriptor(archive, 72U, {{xml_at, xml.size()}, xml.size(), 2U});
    check(lookup_at == kMetadataAt + metadata.size() && archive.size() == expected.wire_bytes &&
          w::legacy_sha1(archive) == hash_text(expected.legacy));
    return {std::move(archive), metadata.size(), lookup_at};
}

struct Mutation {
    w::Codec codec;
    std::string_view name;
    std::size_t offset, width;
    std::uint64_t value;
    bool repair_metadata;
    std::string_view predicate;
    bool data_payload_read;
    std::size_t decoder_calls;
    std::string_view legacy;
};
inline constexpr std::array<Mutation, 30U> kMutations{{
    Mutation{w::Codec::none, "metadata digest stale", 211U, 1U, 0U, false, "classic stream resource digest mismatch",
             false, 0U, "57a8b6898664cc3470aa5e4295d8f86624b2c63c"},
    Mutation{w::Codec::none, "descriptor index outside", 343U, 4U, 1U, true, "security dentry reference index", false,
             0U, "51074b2255bdc112b7b966ab02e78058a26bf901"},
    Mutation{w::Codec::none, "prefix count over cap", 215U, 4U, 129U, true, "security prefix count", false, 0U,
             "0704f43bb62e69a3c126321aedbd9fc96b495f30"},
    Mutation{w::Codec::none, "security table alignment", 211U, 4U, 121U, true, "security prefix table alignment", false,
             0U, "c2c42ed990769bf60ae51b066d5d8de8254865a5"},
    Mutation{w::Codec::none, "lookup under-use", 759U, 4U, 2U, false, "security dentry data reference closure", false,
             0U, "5f6bd0a963c8fba9817d6822e1f23470e58f9942"},
    Mutation{w::Codec::none, "lookup part", 757U, 2U, 2U, false, "lookup part or references", false, 0U,
             "157b033fa20c1ec95c1cfe92c4d525beab248965"},
    Mutation{w::Codec::none, "data payload corruption", 208U, 1U, 0U, false, "classic stream resource digest mismatch",
             true, 0U, "8150d52c50b642b4338a2f12129334fdae91f857"},
    Mutation{w::Codec::none, "root reserved", 355U, 1U, 1U, true, "security dentry reserved", false, 0U,
             "a773b0f1aeb1b79414886b8338067f33a820aa04"},
    Mutation{w::Codec::none, "unknown raw data hash (lookup digest first byte)", 763U, 1U, 0U, false,
             "security dentry data hash missing", false, 0U, "ccc99071c83dbc9a28bd52f9f71197fd57d1da9e"},
    Mutation{w::Codec::none, "raw resource extent mismatch", 733U, 1U, 2U, false, "raw extent mismatch", false, 0U,
             "614077843ad173f008dcf140c771fd95f07bae71"},
    Mutation{w::Codec::xpress, "metadata digest stale", 211U, 1U, 0U, false, "classic stream resource digest mismatch",
             false, 0U, "6f1ece5eadf12f6b1cb8519412ef24298c4eba12"},
    Mutation{w::Codec::xpress, "descriptor index outside", 343U, 4U, 1U, true, "security dentry reference index", false,
             0U, "3bd4cf1818b105810938e3e99254f6683806ce39"},
    Mutation{w::Codec::xpress, "prefix count over cap", 215U, 4U, 129U, true, "security prefix count", false, 0U,
             "5d5f24c8fc3e93cf7534abd53ea16d6a83e20f06"},
    Mutation{w::Codec::xpress, "security table alignment", 211U, 4U, 121U, true, "security prefix table alignment",
             false, 0U, "1c430a80d8df1286fab354438884145b6dd56400"},
    Mutation{w::Codec::xpress, "lookup under-use", 759U, 4U, 2U, false, "security dentry data reference closure", false,
             0U, "6ec8c01ff2c309007e14cdc3e39e8be15d1af8ff"},
    Mutation{w::Codec::xpress, "lookup part", 757U, 2U, 2U, false, "lookup part or references", false, 0U,
             "361d6832a4eb690bca8b9223cc4f054ce109cbe3"},
    Mutation{w::Codec::xpress, "data payload corruption", 208U, 1U, 0U, false,
             "classic stream resource digest mismatch", true, 0U, "555219e01b7c2c431f746333d27d996d1d1d3252"},
    Mutation{w::Codec::xpress, "root reserved", 355U, 1U, 1U, true, "security dentry reserved", false, 0U,
             "9552a3d9f7fae3dc48acf7d53c787753e558f0ba"},
    Mutation{w::Codec::xpress, "unknown raw data hash (lookup digest first byte)", 763U, 1U, 0U, false,
             "security dentry data hash missing", false, 0U, "82ab2d87a92918bac3149f168f10925c2b74165b"},
    Mutation{w::Codec::xpress, "raw resource extent mismatch", 733U, 1U, 2U, false, "classic stream decoder refusal",
             true, 1U, "8187ba3df694b3cd09117f980090757534e0ab43"},
    Mutation{w::Codec::lzx, "metadata digest stale", 211U, 1U, 0U, false, "classic stream resource digest mismatch",
             false, 0U, "38f7a49840030b7d4be72b0d49c963793af9b66a"},
    Mutation{w::Codec::lzx, "descriptor index outside", 343U, 4U, 1U, true, "security dentry reference index", false,
             0U, "b1d65400d933ad57222700f3d6c5c167e69b8ce8"},
    Mutation{w::Codec::lzx, "prefix count over cap", 215U, 4U, 129U, true, "security prefix count", false, 0U,
             "a289ae9bfe1ff1a41451d60e5e235cc8c266a935"},
    Mutation{w::Codec::lzx, "security table alignment", 211U, 4U, 121U, true, "security prefix table alignment", false,
             0U, "39d1b06a21e83db9c850aea14fa4b9c43e805d48"},
    Mutation{w::Codec::lzx, "lookup under-use", 759U, 4U, 2U, false, "security dentry data reference closure", false,
             0U, "21dd6e0f0f7c418ec2dace05443f069888ebf653"},
    Mutation{w::Codec::lzx, "lookup part", 757U, 2U, 2U, false, "lookup part or references", false, 0U,
             "0e0f1bf95399011d626ff31d5bee199ac47239ed"},
    Mutation{w::Codec::lzx, "data payload corruption", 208U, 1U, 0U, false, "classic stream resource digest mismatch",
             true, 0U, "c38f0f007d8cd118a73fffd4c896bef4c73179fa"},
    Mutation{w::Codec::lzx, "root reserved", 355U, 1U, 1U, true, "security dentry reserved", false, 0U,
             "6e1504baaf48430351588fa65eee60e79ca0bc07"},
    Mutation{w::Codec::lzx, "unknown raw data hash (lookup digest first byte)", 763U, 1U, 0U, false,
             "security dentry data hash missing", false, 0U, "15a947b7a9bac6eaff101bb6c7aedc0523833ea2"},
    Mutation{w::Codec::lzx, "raw resource extent mismatch", 733U, 1U, 2U, false, "classic stream decoder refusal", true,
             1U, "7172522bf98d788241da00a04940926e3b253357"},
}};
[[nodiscard]] inline Wire mutated(std::size_t index) {
    check(index < kMutations.size());
    const auto& row = kMutations[index];
    auto selected = fixture(1U, row.codec);
    rw::put(selected.bytes, row.offset, row.width, row.value);
    if (row.repair_metadata) {
        const auto digest = w::legacy_sha1(w::View(selected.bytes).subspan(kMetadataAt, selected.metadata_bytes));
        std::ranges::copy(digest, selected.bytes.begin() + static_cast<std::ptrdiff_t>(selected.lookup_at + 30U));
    }
    check(w::legacy_sha1(selected.bytes) == hash_text(row.legacy));
    return selected;
}
}  // namespace flitz::research::wim_streamed_security_reference_fixture

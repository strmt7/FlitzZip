#pragma once

// Original bounded synthetic multi-image security-reference fixtures shared
// by the tested standalone observer and the explicit native verifier.
// The fixed packed cases contain stored chunks only. No vendor or stock image.
#include "wim_streamed_security_reference_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flitz::research::wim_streamed_multi_security_reference_fixture {
namespace w = flitz::research::wim;
namespace sf = flitz::research::wim_streamed_security_reference_fixture;
namespace rw = flitz::research::wim::raw_writer_detail;
using Bytes = std::vector<w::Byte>;
inline void require(bool accepted, std::string_view phase) {
    if (!accepted)
        throw std::runtime_error(std::string("multi-image security-reference control failed: ") + std::string(phase));
}

struct Wire {
    Bytes bytes;
    std::array<std::size_t, 2U> metadata_at{}, metadata_size{};
    std::size_t data_end{}, lookup_at{};
};
struct WirePin {
    std::size_t pair;
    w::Codec codec;
    std::size_t variant, extent, metadata, data_bytes, table, descriptors, used, unused, absent;
    std::size_t records, directories, files, path_charge, unique, refs, proofs;
    std::string_view legacy;
};
// Independently presealed exact fixed wires, including shared payloads,
// distinct payloads and directory-only metadata. Stored chunks only.
inline constexpr std::array<WirePin, 18U> kWires{{
    WirePin{0U, w::Codec::none, 0U, 1497U, 1040U, 3U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "107e5a173c71a43770d87bef782ce36b9047e602"},
    WirePin{0U, w::Codec::xpress, 0U, 1497U, 1040U, 3U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "be880bba72cbde66e4162424a95cf2911cb8e628"},
    WirePin{0U, w::Codec::lzx, 0U, 1497U, 1040U, 3U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "4fda9e1223afb8a39fba2f73e342d1d27d2ce4ad"},
    WirePin{1U, w::Codec::none, 0U, 9065U, 8608U, 3U, 7904U, 130U, 3U, 127U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "add9d4910968c400c2c222be36484122500566cd"},
    WirePin{1U, w::Codec::xpress, 0U, 9065U, 8608U, 3U, 7904U, 130U, 3U, 127U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "0bfa27531f25dedc601cee553d0b3a90cc73b35c"},
    WirePin{1U, w::Codec::lzx, 0U, 9065U, 8608U, 3U, 7904U, 130U, 3U, 127U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "7303b83d83bdb952d06e741f812b4b768335d9fd"},
    WirePin{2U, w::Codec::none, 0U, 1473U, 1016U, 3U, 312U, 2U, 2U, 0U, 4U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "1d34136a526b637fa6db13882687306e9bd9a4ca"},
    WirePin{2U, w::Codec::xpress, 0U, 1473U, 1016U, 3U, 312U, 2U, 2U, 0U, 4U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "77f3590113237cf9085342ea4348774b1fb198a1"},
    WirePin{2U, w::Codec::lzx, 0U, 1473U, 1016U, 3U, 312U, 2U, 2U, 0U, 4U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "acee30ba198586055462aec3ed34e4292ed1bbd7"},
    WirePin{3U, w::Codec::none, 0U, 1497U, 1040U, 3U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "4a883d072c8c8b6abf7d810a1d4a73df6110028a"},
    WirePin{3U, w::Codec::xpress, 0U, 1497U, 1040U, 3U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "fd2c1970fc7a146a6e63daaa70dd60faa09e797a"},
    WirePin{3U, w::Codec::lzx, 0U, 1497U, 1040U, 3U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 1U, 2U, 3U,
            "7f6199a7f61b52739a712d137dae5328aed0f947"},
    WirePin{0U, w::Codec::none, 1U, 1549U, 1040U, 5U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 2U, 2U, 4U,
            "21b19fc1c907db6660b3c81bc93553f8bbe3056b"},
    WirePin{0U, w::Codec::xpress, 1U, 1549U, 1040U, 5U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 2U, 2U, 4U,
            "f2b0341d370813f81536aee5ecdfe0f31acae7e7"},
    WirePin{0U, w::Codec::lzx, 1U, 1549U, 1040U, 5U, 336U, 3U, 3U, 0U, 1U, 6U, 4U, 2U, 24U, 2U, 2U, 4U,
            "8360492bfc89d1d5bc09217fe1ba0f917c66a2c7"},
    WirePin{0U, w::Codec::none, 2U, 1220U, 816U, 0U, 336U, 3U, 3U, 0U, 0U, 4U, 4U, 0U, 12U, 0U, 0U, 2U,
            "fa50071c6021e170424d88e002299c90958822ee"},
    WirePin{0U, w::Codec::xpress, 2U, 1220U, 816U, 0U, 336U, 3U, 3U, 0U, 0U, 4U, 4U, 0U, 12U, 0U, 0U, 2U,
            "f7849baa9f102b6fbb71d7514ff1dc4a92362abd"},
    WirePin{0U, w::Codec::lzx, 2U, 1220U, 816U, 0U, 336U, 3U, 3U, 0U, 0U, 4U, 4U, 0U, 12U, 0U, 0U, 2U,
            "f9c5a247c36397f7815492d46579dcd3969b340b"},
}};
inline constexpr std::array<std::array<std::size_t, 2U>, 4U> kPairs{{{{1U, 2U}}, {{3U, 5U}}, {{0U, 4U}}, {{2U, 1U}}}};

struct MetadataLayout {
    std::size_t root, directory, file, empty;
};
inline MetadataLayout original_layout(w::View body) {
    const auto root = static_cast<std::size_t>(w::get(body, 0U, 4U));
    const auto directory = static_cast<std::size_t>(w::get(body, root + 16U, 8U));
    const auto file = directory + static_cast<std::size_t>(w::get(body, directory, 8U));
    const auto empty = static_cast<std::size_t>(w::get(body, directory + 16U, 8U));
    require(w::get(body, root, 8U) == 104U && w::get(body, directory, 8U) == 112U && w::get(body, file, 8U) == 112U &&
                empty == file + 120U && body.size() == empty + 8U && w::get(body, file + 112U, 8U) == 0U &&
                w::get(body, empty, 8U) == 0U,
            "original fixed metadata geometry");
    return {root, directory, file, empty};
}
inline Wire fixture(std::size_t pair, w::Codec codec, std::size_t variant) {
    require(pair < kPairs.size() && variant <= 3U && (variant == 0U || pair == 0U), "fixture role");
    std::array<Bytes, 2U> metadata{};
    for (std::size_t i = 0U; i < metadata.size(); ++i) {
        const auto& original = sf::f::kCases[kPairs[pair][i]];
        metadata[i] = sf::unhex(original.body);
        require(w::legacy_sha1(metadata[i]) == sf::hash_text(original.legacy), "old metadata exact");
    }
    constexpr std::array<w::Byte, 2U> distinct{'x', 'y'};
    if (variant == 1U) {
        const auto layout = original_layout(metadata[1]);
        const auto digest = w::legacy_sha1(distinct);
        std::ranges::copy(digest, metadata[1].begin() + static_cast<std::ptrdiff_t>(layout.file + 64U));
    } else if (variant == 2U) {
        for (auto& body : metadata) {
            const auto layout = original_layout(body);
            body.erase(body.begin() + static_cast<std::ptrdiff_t>(layout.file),
                       body.begin() + static_cast<std::ptrdiff_t>(layout.file + 112U));
            rw::put(body, layout.directory + 16U, 8U, layout.empty - 112U);
        }
    } else if (variant == 3U) {
        auto& body = metadata[0];
        const auto layout = original_layout(body);
        const Bytes duplicate(body.begin() + static_cast<std::ptrdiff_t>(layout.file),
                              body.begin() + static_cast<std::ptrdiff_t>(layout.file + 112U));
        body.insert(body.begin() + static_cast<std::ptrdiff_t>(layout.file + 112U), duplicate.begin(), duplicate.end());
        rw::put(body, layout.directory + 16U, 8U, layout.empty + 112U);
    }
    Bytes archive(208U, 0U);
    constexpr std::array<w::Byte, 8U> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    std::ranges::copy(tag, archive.begin());
    rw::put(archive, 8U, 4U, 208U);
    rw::put(archive, 12U, 4U, 0x10d00U);
    const bool packed = codec != w::Codec::none;
    const auto flags = codec == w::Codec::lzx ? 0x40082U : (codec == w::Codec::xpress ? 0x20082U : 0x80U);
    rw::put(archive, 16U, 4U, flags);
    rw::put(archive, 20U, 4U, packed ? 32768U : 0U);
    std::ranges::copy(sf::guid, archive.begin() + 24);
    rw::put(archive, 40U, 2U, 1U);
    rw::put(archive, 42U, 2U, 1U);
    rw::put(archive, 44U, 4U, 2U);
    const auto add = [&](w::View body, w::Byte kind) {
        const auto at = rw::append(archive, body, rw::kWire);
        return w::Resource{{at, body.size()}, body.size(), static_cast<w::Byte>(kind | (packed ? 4U : 0U))};
    };
    w::Resource common{}, second{};
    if (variant != 2U)
        common = add(sf::payload, 0U);
    if (variant == 1U)
        second = add(distinct, 0U);
    const auto data_end = archive.size();
    std::array<std::size_t, 2U> metadata_at{}, metadata_size{};
    std::array<w::Resource, 2U> meta{};
    for (std::size_t i = 0U; i < meta.size(); ++i) {
        meta[i] = add(metadata[i], 2U);
        metadata_at[i] = static_cast<std::size_t>(meta[i].stored.offset);
        metadata_size[i] = metadata[i].size();
    }
    const auto lookup_at = archive.size();
    for (std::size_t i = 0U; i < meta.size(); ++i)
        rw::lookup_row(archive, meta[i], 1U, w::legacy_sha1(metadata[i]));
    if (variant != 2U)
        rw::lookup_row(archive, common, variant == 1U ? 1U : variant == 3U ? 3U : 2U, w::legacy_sha1(sf::payload));
    if (variant == 1U)
        rw::lookup_row(archive, second, 1U, w::legacy_sha1(distinct));
    const auto lookup_size = archive.size() - lookup_at;
    rw::descriptor(archive, 48U, {{lookup_at, lookup_size}, lookup_size, 2U});
    // Fixed opaque directory resource, no assertion about XML identity/name.
    constexpr std::string_view xml = "<WIM><IMAGE INDEX=\"1\"/><IMAGE INDEX=\"2\"/></WIM>";
    Bytes xml_body{255U, 254U};
    for (const char c : xml) {
        xml_body.push_back(static_cast<w::Byte>(static_cast<unsigned char>(c)));
        xml_body.push_back(0U);
    }
    const auto xml_at = rw::append(archive, xml_body, rw::kWire);
    rw::descriptor(archive, 72U, {{xml_at, xml_body.size()}, xml_body.size(), 2U});
    require(xml_body.size() == 96U && data_end == metadata_at[0] &&
                metadata_at[0] + metadata_size[0] == metadata_at[1] && metadata_at[1] + metadata_size[1] == lookup_at,
            "fixed archive geometry");
    return {std::move(archive), metadata_at, metadata_size, data_end, lookup_at};
}

struct Edit {
    std::size_t at{}, width{};
    std::uint64_t value{};
    std::string_view bytes{};
};
struct Mutation {
    std::size_t pair;
    w::Codec codec;
    std::size_t variant;
    std::array<Edit, 5U> edits;
    std::size_t repair;
    bool data_read;
    std::string_view predicate, legacy;
};
inline constexpr std::array<Mutation, 24U> kMutations{{
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1377U, 4U, 1U, {}}},
             2U,
             false,
             "security dentry data reference limit",
             "023f422485951690da178f14302832e0dfb568ca"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1377U, 4U, 3U, {}}},
             2U,
             false,
             "security dentry data reference closure",
             "817dfde1bcca91c50a531025e56b4ac1d9860515"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1381U, 1U, 0U, {}}},
             2U,
             false,
             "security dentry data hash missing",
             "c7b2b7daf7a9114fe81ebdc77a59e9e5391d9bf2"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{343U, 4U, 1U, {}}},
             0U,
             false,
             "security dentry reference index",
             "3808b4325188ed60312b49ddf801114821793d0c"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1331U, 20U, 0U, "b983710deb4ca621fe6de45a57ff9dfb89fcc33d"}},
             2U,
             false,
             "classic multi-image security reference duplicate hash",
             "cd498a7cb1fbba1cda06e382fb41c23ef9049ab6"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1381U, 20U, 0U, "b983710deb4ca621fe6de45a57ff9dfb89fcc33d"}},
             2U,
             false,
             "classic multi-image security reference duplicate hash",
             "b2d75f22048625fbb1971001c756248a1f80ce44"},
    Mutation{0U,
             w::Codec::none,
             1U,
             {Edit{1433U, 20U, 0U, "a9993e364706816aba3e25717850c26c9cd0d89d"}},
             2U,
             false,
             "duplicate data hash",
             "b7857e97d830b6f298063c897e683e4d0243ab29"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1277U, 4U, 2U, {}}},
             2U,
             false,
             "classic multi-image security reference metadata prefix",
             "76cfcc4426c46f6bc56f00a70cce8f8c8c1d3366"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1308U, 1U, 0U, {}}, Edit{1358U, 1U, 2U, {}}},
             2U,
             false,
             "classic multi-image security reference metadata prefix",
             "30595003a927538173ee2fcf3c855b884fecef1c"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{44U, 4U, 0U, {}}},
             2U,
             false,
             "image count limit",
             "ee5107ca930fc4d871d203ec371c9c2d73b51621"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{44U, 4U, 1U, {}}},
             2U,
             false,
             "metadata count mismatch",
             "5d325590d456d4fd2f55887f021beb600e59b08b"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{42U, 2U, 2U, {}}},
             2U,
             false,
             "split WIM held",
             "704aa7a131e56049f7a4d49cd57cf01be4537dab"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1375U, 2U, 2U, {}}},
             2U,
             false,
             "lookup part or references",
             "909ca23c332d2a0d8635567da8412166f8595b74"},
    Mutation{0U,
             w::Codec::xpress,
             0U,
             {Edit{20U, 4U, 16384U, {}}},
             2U,
             false,
             "unsupported chunk size",
             "915df81d981d5beb13784959750f545dc0441f9e"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{96U, 7U, 472U, {}}, Edit{103U, 1U, 2U, {}}, Edit{104U, 8U, 211U, {}}, Edit{112U, 8U, 472U, {}},
              Edit{120U, 4U, 1U, {}}},
             2U,
             false,
             "classic multi-image security reference profile",
             "eb387060fb316fff7ba04a1a916fc0891bf29ed3"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{683U, 1U, 0U, {}}},
             2U,
             false,
             "classic stream resource digest mismatch",
             "e73ca5a0598dee740ca578efc339753b98b25efa"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{687U, 4U, 129U, {}}},
             1U,
             false,
             "security prefix count",
             "8b80ff90bd3588d36cf5f058b2229b28aca1f666"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{1187U, 20U, 0U, "0000000000000000000000000000000000000000"}},
             1U,
             false,
             "security dentry file hash",
             "17929aed1b291b95b90671ba9fae6577b42f630b"},
    Mutation{0U,
             w::Codec::none,
             3U,
             {},
             2U,
             false,
             "security dentry sibling alias",
             "6f9ed98dda18b8a69b0a38799dda960a2454638b"},
    Mutation{0U,
             w::Codec::none,
             0U,
             {Edit{208U, 1U, 0U, {}}},
             2U,
             true,
             "classic stream resource digest mismatch",
             "0fe3f6a9fe8ba74a0c83f582cbe29e31b791fb27"},
    Mutation{0U,
             w::Codec::xpress,
             0U,
             {Edit{208U, 1U, 0U, {}}},
             2U,
             true,
             "classic stream resource digest mismatch",
             "8b31273de28b9a07e88013d20bcac1beb9404f4a"},
    Mutation{0U,
             w::Codec::lzx,
             0U,
             {Edit{208U, 1U, 0U, {}}},
             2U,
             true,
             "classic stream resource digest mismatch",
             "fedb7cdd099940f9517de76e657ed272a6f6c488"},
    Mutation{0U,
             w::Codec::xpress,
             0U,
             {Edit{211U, 1U, 0U, {}}},
             2U,
             false,
             "classic stream resource digest mismatch",
             "0830741ede01102be03402985faac6e30322075f"},
    Mutation{0U,
             w::Codec::none,
             1U,
             {Edit{1379U, 4U, 2U, {}}, Edit{1189U, 20U, 0U, "a9993e364706816aba3e25717850c26c9cd0d89d"}},
             1U,
             false,
             "security dentry data reference closure",
             "ec2b1422b28b2a3df9617230e3e32f57ba8dfae1"},
}};
inline Wire mutated(const Mutation& selected) {
    auto wire = fixture(selected.pair, selected.codec, selected.variant);
    for (const auto& edit : selected.edits) {
        if (edit.width == 0U)
            continue;
        if (edit.bytes.empty()) {
            rw::put(wire.bytes, edit.at, edit.width, edit.value);
        } else {
            const auto body = sf::unhex(edit.bytes);
            require(body.size() == edit.width && edit.at <= wire.bytes.size() &&
                        edit.width <= wire.bytes.size() - edit.at,
                    "mutation extent");
            std::ranges::copy(body, wire.bytes.begin() + static_cast<std::ptrdiff_t>(edit.at));
        }
    }
    if (selected.repair < 2U) {
        const auto i = selected.repair;
        const auto digest = w::legacy_sha1(w::View(wire.bytes).subspan(wire.metadata_at[i], wire.metadata_size[i]));
        std::ranges::copy(digest, wire.bytes.begin() + static_cast<std::ptrdiff_t>(wire.lookup_at + 50U * i + 30U));
    }
    require(w::legacy_sha1(wire.bytes) == sf::hash_text(selected.legacy), "mutation whole wire");
    return wire;
}

// Whole-wire strong comparison pins were independently presealed with the
// existing fixed positive and mutation bank; not a WIM authenticity claim.
inline constexpr std::array<std::string_view, 18U> kPositiveSha256{
    "4488aff97068ef545fe2bc9f715009765697f75bec2e55192284f54e53def561",
    "8fde43c47a4f6a637d74b5d89d1779be0df112fe65f391c5b7268c42bb179f3d",
    "fbb2cb697f6dd8c51218ab0a677122a26c7ead731b00b7870b70c5f80cfb2791",
    "d9e3e392900f9709d2bf7dda7c6c58401bcc0ca93372c4a3de17a77effefde8d",
    "85dd08354c72ac5519a96c73ee43424314215de986a0d295e4a722edb5862e58",
    "8ba314042bed89b5b47260dcfc7248afbe6873fc8fd5007681ead749e6b7a641",
    "4532042d7dd4e05069d4378a1c967130f9dd077c5a12948de9d823dda267a34b",
    "4faf50f44c68dc59d380aef17c676ad35143a1c3b47dcd635a113e74b25aaf84",
    "3f2be9bd1313765609da7321f4822cbbf6cbf56969019fcdb4e5160e554630cd",
    "4d5bb5769710700d8fa5a85f535105dbdf92fc409cebc0fa0cdb74694fe1c259",
    "9b60cddd604bfe1f7ab607deea0c9fbd7ff5dfc29fada9d73d5b866106108c85",
    "5e5b5d3ddd15f8528d6651891d2fe1bc35e9f0f6cedf16a24682d99b8f6afba8",
    "d2959e2b93e13b2bcaa45f8c007439edec172f940c21a488e2fd8ff5d35f4a09",
    "3e43bff0898a12e14e21c007668bf84a5a71c2e07056f5a9852a405cd8fc17f8",
    "b1c88e3b8c34f0d2e6d286eabcf441c9f0d44f5b1a51387a11ac19e1ae2b540f",
    "0537f9da98eb54d4e9e122441fda98b5faaaedc293c9ef3611a3f3f41b467cbb",
    "ce004e38b0e77220f58885f9940eb503375301ff2363dc3f95667231dc81e630",
    "3f8776e14c10391ba3d4874b04f35a6563e9edab4ee6fca89cdeec8a95eaf229",
};

inline constexpr std::array<std::string_view, 24U> kMutationSha256{
    "2184f5880b9c3174edb42ebdeb6190e3dacfba94c13b2fc9139634e2bdf6cf47",
    "97e134a2235158981174d1992caad19096d4d75d48a55f81a28929927297bdd1",
    "ff34f073e2c6859771a36c2f0dfc6cb1988e3c373e70372d82ab7231d87829b0",
    "97bcd7ba4acd010e69f72d3926e45b7c184abcf677e10d04860b427aee4c3876",
    "6a6a27e1991976a81e3e46ccf5cac190b0effe61765b8fda7b669f55cf9c203c",
    "f757e79a47107558424fc158d336e77649ee10ad9c0e1050449ba6b5fbd4d7f4",
    "e97de771a1f3f72999f0c5d96815fd0a436998cb34a7dee667cd09506f9ea2b7",
    "78aa661742752df83f6a0e193f25c4af93264f4945429c3a93eaf3812aeff8b7",
    "12dd976e24407cbfcd5853f428b4ae8d6eff60e210923220a22f0a78b0fccd5b",
    "65ef302808f7881270474e6a2313653f7c7c9d29e22b4cb43ee94109f8daf444",
    "db77ac4c54366b84c9eb85b1b7c4b0c14292a4282f496fc507aa95a8b6847b81",
    "78a14acfaf6f6dc8e38a32890c52134e00b7fe4c51abc6bbbae84845659e87f0",
    "8c7f4966572a88cf66395eaacb9ae67bde54328318d54609802f4050db1ec33f",
    "66bb52dafd8de81b9274bea84db9583a924878e5744b15fa03259a8cf491e05c",
    "ba8866c76dcc83742a7e9b77b32f226ca9014d55ba1a66d283f57e85f49e0a57",
    "1a20a4ffeb27aab8f61cfd923359d25166b21656b32d30b2eb5c1cc35dd263ce",
    "7b7c1417d5357a256c7433ea0245a5bb7c2eec77c02a1893d9e27813b7340024",
    "031636b9982128766f52e9636bc73de007de85f262c976d8a03dc5377c478a10",
    "1c51eb3bfa9c5f236ef733bdcb8f0cfeacf58d43d44a93d8653201a035a0a58c",
    "d7fb9d956e7c390871268e44aedd02cfadd713c526d88437a9ae0f6a72852138",
    "93130e8b54f01a34b404e911eb525797ddfbdc0bf996a10b7f8f58a438e3452c",
    "3b7aa05a277f3f825b4e9db3cad493c4fda84adc304880af8ea62b1089c5a9a0",
    "d1f423ac117c8b819f3d64bdcf5260bf60e87fe73e98b121a217e493419f4db7",
    "3e2a959ff57450f18f94450673f6e05a5749f273e1ae14b65fe4582d87ddc5a6",
};

}  // namespace flitz::research::wim_streamed_multi_security_reference_fixture

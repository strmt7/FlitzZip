#pragma once

// Original bounded fixture-only metadata encoder. No production writer,
// general LZX match finder, provider, acquired archive or user input.
#include "wim_streamed_unicode_fixture.hpp"
#include "wim/classic/wim_lzx32_decode.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace flitz::research::wim_valid_compressed_metadata_fixture {
namespace w = flitz::research::wim;
namespace u = flitz::research::wim_streamed_unicode_fixture;
using Bytes = std::vector<w::Byte>;

inline constexpr std::size_t kMetadataBytes = 632U;
inline constexpr std::size_t kFixtureEncodedCapacity = 1024U;
inline constexpr auto kTime = UINT64_C(132537600000000000);
enum class Good { mixed, absent, ascii_absent, ascii_nonempty };
enum class Bad { alias, nul, unpaired, reserved };

inline void need(bool accepted) {
    if (!accepted)
        throw std::runtime_error("valid compressed metadata fixture control failed");
}
inline unsigned nibble(char value) {
    if (value >= '0' && value <= '9')
        return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f')
        return 10U + static_cast<unsigned>(value - 'a');
    throw std::runtime_error("invalid exact fixture hex");
}
inline Bytes fixture_hex(std::string_view text) {
    need(!text.empty() && text.size() % 2U == 0U && text.size() <= 2U * kFixtureEncodedCapacity);
    Bytes out;
    out.reserve(text.size() / 2U);
    for (std::size_t i = 0; i < text.size(); i += 2U)
        out.push_back(static_cast<w::Byte>(16U * nibble(text[i]) + nibble(text[i + 1U])));
    return out;
}
inline w::Hash fixture_hash(std::string_view text) {
    const auto body = fixture_hex(text);
    w::Hash out{};
    need(body.size() == out.size());
    std::ranges::copy(body, out.begin());
    return out;
}
struct ExactEncoded {
    std::string_view metadata_sha1;
    std::string_view encoded_hex;
    std::size_t literals{}, repeats{}, unpadded{}, padding{};
};
struct ExactPair {
    Good role;
    std::size_t raw_bytes{}, packed_bytes{};
    std::uint64_t logical{};
    std::size_t data_refs{}, absent{};
    std::string_view raw_sha1, packed_sha1;
    ExactEncoded encoded;
};
inline constexpr std::array<ExactPair, 4U> kGood{
    {{Good::mixed,
      1758U,
      1618U,
      32U,
      2U,
      1U,
      "ce4574aa8767b4031c36be3abcb284f8f399fbd8",
      "f5b8e71143b529dbd814d2dcc85dbec43b5e503d",
      {"8b2740b1151371b7078e3a295aada00e4d87df15",
       "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
       "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
       "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
       "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
       "3f40fffffcff000020008c0184019801a4030000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
       "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b003200368038803a003c001680748017803a003c003a00"
       "000000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
       "2c0129c4248313522946f6f196d28aecb4efd8e400a980ff000000000000000b803280360038003a803c801600310017"
       "003a003c003ac07f00002000000000000000080000003f00efdff8f7ff03ffff31809f5b6b6f800031009f5b6b6f8000"
       "31009f5b6b6f9600146292c1092914a3fbf84b694576da776c728054c07f00000000000080045939194b40cb760f3720"
       "808b001d001e001dff3f00f0",
       376U, 32U, 3924U, 12U}},
     {Good::absent,
      1690U,
      1508U,
      0U,
      0U,
      3U,
      "82ba6a1393690d1361d7a199d25ea0e58e11b04b",
      "1e7780b230f82ed1256f4ffbcb1a71e134b15545",
      {"311c540b3eec1c6a425c9fae722dbeba7f79a4bb",
       "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
       "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
       "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
       "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
       "3f40fffffcff000020008c0184019801a4030000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
       "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b003200368038803a003c001680748017803a003c003a00"
       "000000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
       "0001ffffffff00f001000660065007d007000740029006d0022007e0074007800f4000f8000000040000000000000001"
       "0000fb07fefd00ffff7ff0ff2b06ed7360ed00102b06ed7360ed00102b06ed7360ed0f10ffffffff00001200e5002c65"
       "2d673d0080d82ede740078007400ff00c0ff",
       328U, 38U, 3594U, 6U}},
     {Good::ascii_absent,
      1690U,
      1508U,
      0U,
      0U,
      3U,
      "0dd7e1a6f9e1e0512352ede6669a6c2a8c4d5d65",
      "bc9b08c84dd0d7a2cdfb4eb8036211e2c78ae3bd",
      {"3d7c6103e763ed1e528b521088c8f17f94d9c9cf",
       "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
       "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
       "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
       "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
       "3f40fffffcff000020000c010401180114010000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
       "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b003200368038803a003c001680308017803a003c003a00"
       "000000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
       "0001ffffffff00f001000660065007d007000740029006d0022007e0074007800f4000f8000000040000000000000001"
       "0000fb07fefd00ffff7ff0ff2b06ed7360ed00102b06ed7360ed00102b06ed7360ed0f10ffffffff0000120031003200"
       "3300340035002e00740078007400ff00c0ff",
       328U, 38U, 3594U, 6U}},
     {Good::ascii_nonempty,
      1758U,
      1638U,
      48U,
      3U,
      0U,
      "9cacded8434bcc9cb788fceff73926c8a0731793",
      "aa9f4cfd683fc0589e05db8e9d39bc1d749a5709",
      {"98308b10b36e6feb175c26b208807a90cc815223",
       "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
       "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
       "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
       "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
       "3f40fffffcff000020000c010401180114010000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
       "00081503f6b9b0f600081503f6b9b0f666094c2122199a904f31b68fb7945764a77dc526074800fc0000000000000158"
       "019401b401c001d000e401b4008401b801d001e000d000000200000000000000000000800300fefd7fff3f80ffff03f8"
       "b915f6f608b00300b915f6f608b00300b915f6f609b02166194c9022319a8f4f94b664b77d5726a748c5fc0700000000"
       "000058009401b401c001d001e401b4008801b800d001e001d001fe0300000100000000000000000000400100fffebf7f"
       "1fc0ffff01fcdc8a7bfb04580100dc8a7bfb04580100dc8a7bfb045810b30ca64891184dc7a74adbb25bbe2b93d3a462"
       "fe03000000000000240062006400660068006a005c00e800f000e800ff0180ff",
       400U, 29U, 4089U, 7U}}}};
inline constexpr std::array<ExactEncoded, 4U> kBad{
    {{"01c45d1d2d52f29e5c48f56287499ec5f4e0ca64",
      "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
      "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
      "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
      "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
      "3f40fffffcff000020008c0184019801a4030000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
      "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b003200368038803a003c001680748017803a003c003a00"
      "000000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
      "2c0129c4248313522946f6f196d28aecb4efd8e400a980ff000000000000000b803280360038003a803c801680640017"
      "003a003c003ac07f00002000000000000000080000003f00efdff8f7ff03ffff31809f5b6b6f800031009f5b6b6f8000"
      "31009f5b6b6f9600146292c1092914a3fbf84b694576da776c728054c07f00000000000080045939194b40cb760f3720"
      "808b001d001e001dff3f00f0",
      376U, 32U, 3924U, 12U},
     {"52f8071bc2888afffea7f4583f4520db220a5061",
      "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
      "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
      "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
      "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
      "3f40fffffcff000020008c0184019801a4030000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
      "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b003200368038803a003c001680748017803a003c003a00"
      "000000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
      "2c0129c4248313522946f6f196d28aecb4efd8e400a980ff000000000000000b803280360038003a803c801600310017"
      "003a003c003ac07f00002000000000000000080000003f00efdff8f7ff03ffff31809f5b6b6f800031009f5b6b6f8000"
      "31009f5b6b6f9600146292c1092914a3fbf84b694576da776c728054c07f00000000000080040000190b40cb760f3720"
      "808b001d001e001dff3f00f0",
      376U, 32U, 3924U, 12U},
     {"abb29e86bbb940e6bdec1cfc88367ea7689b1331",
      "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
      "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
      "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
      "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
      "3f40fffffcff000020008c0184019801a4030000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
      "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b003200368038803a003c001680748017803a003c003a00"
      "000000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
      "2c0129c4248313522946f6f196d28aecb4efd8e400a980ff000000000000000b803280360038003a803c801600310017"
      "003a003c003ac07f00002000000000000000080000003f00efdff8f7ff03ffff31809f5b6b6f800031009f5b6b6f8000"
      "31009f5b6b6f9600146292c1092914a3fbf84b694576da776c728054c07f00000000000080043600190b40cb760f3720"
      "808b001d001e001dff3f00f0",
      376U, 32U, 3924U, 12U},
     {"54700d138b1ebbfcd5e4ea359546acab1462ac68",
      "2720008300002003000033003126638cc6188c31186331c6638cc6188c31186331c6638cc6188c31186331c6c0940000"
      "c80000000c0015cbffffffff30e90000320000000300ff32fffff9ff0008000000000000006800000000000000100000"
      "7fffdfbf80e7ff0ffeff6ec5bd7d02ac00006ec5bd7d02ac00006ec5bd7d02acff01ffffffff00f00000000007000000"
      "00000000010000000f00fbf7fefd01f0ff00c0ff000000000000ad18b7cf80b50040ad18b7cf80b50040ad18b7cf80b5"
      "3f40fffffcff000020008c0184019801a4030000000200000000000080000000fd03fffe807fff3ff8ff1503f6b9b0f6"
      "00081503f6b9b0f600081503f6b9b0f60708ffffffff00800b002100278026805c801080170030003180310032803200"
      "008000004000000000000000100000007f00dfbff0efff07ffff62003eb7d6de000162003eb7d6de000162003eb7d6de"
      "2c0129c4248313522946f6f196d28aecb4efd8e400a980ff000000000000000b803280360038003a803c801600310017"
      "003a003c003ac07f00002000000000000000080000003f00efdff8f7ff03ffff31809f5b6b6f800031009f5b6b6f8000"
      "31009f5b6b6f9600146292c1092914a3fbf84b694576da776c728054c07f00000000000080045939194b40cb760f3720"
      "808b001d001e001dff3f00f0",
      376U, 32U, 3924U, 12U}}};

// Independent fixed word bit assembly. Exact WIM word order, never writes
// below/after the private array. This helper is not a generic LZX encoder.
class FixtureBits {
  public:
    void put(unsigned value, unsigned width) {
        need(width >= 1U && width <= 16U && value < (1U << width) && bits_ <= 8U * body_.size() &&
             width <= 8U * body_.size() - bits_);
        for (unsigned i = width; i != 0U; --i) {
            const auto shift = static_cast<unsigned>(15U - bits_ % 16U);
            const auto byte = 2U * (bits_ / 16U) + (shift >= 8U ? 1U : 0U);
            body_[byte] |= static_cast<w::Byte>(((value >> (i - 1U)) & 1U) << (shift % 8U));
            ++bits_;
        }
    }
    [[nodiscard]] std::size_t count() const noexcept {
        return bits_;
    }
    [[nodiscard]] Bytes finish() const {
        const auto bytes = 2U * ((bits_ + 15U) / 16U);
        need(bits_ != 0U && bytes <= body_.size());
        return Bytes(body_.begin(), body_.begin() + static_cast<std::ptrdiff_t>(bytes));
    }

  private:
    std::array<w::Byte, kFixtureEncodedCapacity> body_{};
    std::size_t bits_{};
};
inline void pretree(FixtureBits& out) {
    for (unsigned symbol = 0U; symbol < 20U; ++symbol) {
        const unsigned length = symbol == 9U || symbol == 19U                                    ? 2U
                                : symbol == 0U || symbol == 8U || symbol == 17U || symbol == 18U ? 3U
                                                                                                 : 0U;
        out.put(length, 4U);
    }
}
inline void pretoken(FixtureBits& out, unsigned symbol) {
    switch (symbol) {
    case 0U:
        out.put(4U, 3U);
        return;
    case 8U:
        out.put(5U, 3U);
        return;
    case 9U:
        out.put(0U, 2U);
        return;
    case 17U:
        out.put(6U, 3U);
        return;
    case 18U:
        out.put(7U, 3U);
        return;
    case 19U:
        out.put(1U, 2U);
        return;
    }
    throw std::runtime_error("unexpected fixed pretree symbol");
}
inline void zero_lengths(FixtureBits& out, unsigned count) {
    need(count <= 249U);
    while (count >= 20U) {
        const auto run = (std::min)(count, 51U);
        pretoken(out, 18U);
        out.put(run - 20U, 5U);
        count -= run;
    }
    if (count >= 4U) {
        pretoken(out, 17U);
        out.put(count - 4U, 4U);
        count = 0U;
    }
    while (count != 0U) {
        pretoken(out, 0U);
        --count;
    }
}
inline Bytes encode_exact_metadata(w::View body, const ExactEncoded& expected) {
    // All callers select one of eight pre-pinned authored metadata bodies.
    // No x86 E8 translation case is admitted into this fixture profile.
    need(body.size() == kMetadataBytes && w::legacy_sha1(body) == fixture_hash(expected.metadata_sha1) &&
         std::ranges::find(body, w::Byte{0xe8U}) == body.end());
    FixtureBits out;
    out.put(1U, 3U);
    out.put(0U, 1U);
    out.put(static_cast<unsigned>(kMetadataBytes), 16U);
    pretree(out);
    for (unsigned run = 0U; run < 51U; ++run) {
        pretoken(out, 19U);
        out.put(1U, 1U);
        pretoken(out, 9U);
    }
    pretoken(out, 8U);
    pretree(out);
    zero_lengths(out, 6U);
    pretoken(out, 8U);
    zero_lengths(out, 233U);
    pretree(out);
    zero_lengths(out, 249U);
    need(out.count() == 608U);
    std::size_t literal = 0U, repeat = 0U;
    for (std::size_t at = 0; at < body.size();) {
        if (at != 0U && body.size() - at >= 8U &&
            std::ranges::all_of(body.subspan(at, 8U), [&](w::Byte value) { return value == body[at - 1U]; })) {
            out.put(511U, 9U);
            at += 8U;
            ++repeat;
        } else {
            const auto value = body[at++];
            out.put(value == 255U ? 510U : value, value == 255U ? 9U : 8U);
            ++literal;
        }
    }
    const auto encoded = out.finish();
    need(literal == expected.literals && repeat == expected.repeats && out.count() == expected.unpadded &&
         encoded.size() * 8U - out.count() == expected.padding && expected.padding < 16U &&
         encoded.size() < body.size() && encoded == fixture_hex(expected.encoded_hex));
    return encoded;
}
inline Bytes make_raw(Good role) {
    switch (role) {
    case Good::mixed:
        return u::make(u::kTiny, w::Codec::none, u::kTiny);
    case Good::absent:
        return u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::metadata_only);
    case Good::ascii_absent:
        return u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::ascii_metadata_only);
    case Good::ascii_nonempty: {
        w::RawWriteImage image;
        image.guid[0U] = 0x51U;
        image.name = "Streamed Unicode fixture";
        image.root_filetimes = {kTime, kTime, kTime};
        image.entries = {
            {.path = "CAFE", .directory = true, .filetimes = {kTime, kTime, kTime}, .bytes = {}},
            {.path = "CAFE/12345.txt", .directory = false, .filetimes = {kTime, kTime, kTime}, .bytes = u::kTiny},
            {.path = "empty-a.txt", .directory = false, .filetimes = {kTime, kTime, kTime}, .bytes = u::kTiny},
            {.path = "empty-b.txt", .directory = false, .filetimes = {kTime, kTime, kTime}, .bytes = u::kTiny},
        };
        return w::write_raw_image(image);
    }
    }
    throw std::runtime_error("unexpected good fixture role");
}
inline Bytes make_bad_raw(Bad role) {
    switch (role) {
    case Bad::alias:
        return u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::foreign_alias);
    case Bad::nul:
        return u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::nul);
    case Bad::unpaired:
        return u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::unpaired);
    case Bad::reserved:
        return u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::reserved_stem);
    }
    throw std::runtime_error("unexpected malformed fixture role");
}
inline w::View metadata(w::View raw) {
    const auto summary = w::parse(raw, w::kStreamedClassicIngress);
    need(summary.codec == w::Codec::none && summary.logical_chunk == 0U &&
         (summary.entries.size() == 1U || summary.entries.size() == 2U) &&
         summary.entries.front().resource.flags == 2U && summary.entries.front().resource.logical == kMetadataBytes &&
         summary.entries.front().refs == 1U);
    return w::extent(raw, summary.entries.front().resource);
}
inline Bytes packed(w::View raw, w::View encoded, std::uint64_t logical, bool wrong_digest = false,
                    bool corrupt_data = false) {
    using namespace w::raw_writer_detail;
    const auto original = w::parse(raw, w::kStreamedClassicIngress);
    const auto decoded_metadata = metadata(raw);
    need(!encoded.empty() && encoded.size() < decoded_metadata.size() && encoded.size() % 2U == 0U && logical <= 48U &&
         original.entries.front().hash == w::legacy_sha1(decoded_metadata) &&
         (!corrupt_data || original.entries.size() == 2U));
    Bytes out(raw.begin(), raw.begin() + static_cast<std::ptrdiff_t>(w::kClassicHeaderBytes));
    put(out, 16U, 4U, 0x40082U);
    put(out, 20U, 4U, 32768U);
    std::optional<w::Entry> data;
    if (original.entries.size() == 2U) {
        data = original.entries[1U];
        const auto body = w::extent(raw, data->resource);
        need(data->resource.flags == 0U && body.size() == u::kTiny.size() && data->resource.logical == body.size() &&
             std::ranges::equal(body, u::kTiny) && data->hash == w::legacy_sha1(body) &&
             (data->refs == 2U || data->refs == 3U));
        data->resource.stored.offset = append(out, body, kWire);
        if (corrupt_data)
            out.at(static_cast<std::size_t>(data->resource.stored.offset)) ^= w::Byte{1U};
    }
    const auto meta_at = append(out, encoded, kWire);
    const w::Resource meta{{meta_at, encoded.size()}, decoded_metadata.size(), 6U};
    auto digest = original.entries.front().hash;
    if (wrong_digest)
        digest.front() ^= w::Byte{1U};
    const auto lookup_at = out.size();
    lookup_row(out, meta, 1U, digest);
    if (data)
        lookup_row(out, data->resource, data->refs, data->hash);
    const auto lookup_size = out.size() - lookup_at;
    descriptor(out, 48U, {{lookup_at, lookup_size}, lookup_size, 2U});
    const auto xml_at = out.size();
    const auto xml = xml_resource("Streamed Unicode fixture", 2U, 3U, logical, {kTime, kTime, kTime}, xml_at);
    append(out, xml, kWire);
    descriptor(out, 72U, {{xml_at, xml.size()}, xml.size(), 2U});
    const auto selected = w::parse(out, w::kStreamedClassicIngress);
    need(selected.codec == w::Codec::lzx && selected.logical_chunk == 32768U &&
         selected.entries.size() == original.entries.size() && selected.entries.front().resource == meta &&
         selected.entries.front().hash == digest && selected.entries.front().refs == 1U);
    if (data)
        need(selected.entries[1U].resource == data->resource && selected.entries[1U].hash == data->hash &&
             selected.entries[1U].refs == data->refs);
    return out;
}
}  // namespace flitz::research::wim_valid_compressed_metadata_fixture

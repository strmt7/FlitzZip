#include "direct_atom_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string_view>

namespace {
namespace atom = flitzzip::research::direct_atom;
void require(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
template <typename Action> void rejected(Action action) {
    bool no = false;
    try {
        action();
    } catch (const std::runtime_error&) {
        no = true;
    }
    require(no, "atom expected refusal");
}
void seal(atom::Bytes& wire) {
    const auto sum = atom::crc(std::span(wire).subspan(atom::kHeader));
    for (unsigned i = 0U; i < 4U; ++i)
        wire[16U + i] = static_cast<std::byte>((sum >> (8U * i)) & 255U);
}

atom::Bytes from_hex(std::string_view text) {
    require(text.size() % 2U == 0U, "odd oracle hex");
    const auto value = [](char c) -> unsigned {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        if (c >= 'a' && c <= 'f')
            return static_cast<unsigned>(c - 'a') + 10U;
        throw std::runtime_error("oracle hex character");
    };
    atom::Bytes out;
    out.reserve(text.size() / 2U);
    for (std::size_t i = 0U; i < text.size(); i += 2U) {
        out.push_back(static_cast<std::byte>(16U * value(text[i]) + value(text[i + 1U])));
    }
    return out;
}
constexpr std::array<std::string_view, 13U> kCompleteWires{
    "465a41544f4d30312404000004000000806d5df7000000000002000008000000f001000000000000ae64893700020000"
    "08000000f001000000000000ae64893700010203000040008000c000000140018001c0010405060708090a0b0c0d0e0f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30313233"
    "3435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f2021222324252627"
    "28292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b"
    "1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30313233"
    "3435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f2021222324252627"
    "28292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b"
    "1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f000040008000c00000014001"
    "8001c0010405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20212223"
    "2425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f1011121314151617"
    "18191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b"
    "0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b"
    "3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20212223"
    "2425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b0c0d0e0f1011121314151617"
    "18191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f0405060708090a0b"
    "0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b"
    "3c3d3e3f",
    "465a41544f4d3031e803000008000000733a4355000000000002000008000000d001000000000000ae64893700020000"
    "08000000d001000000000000ae6489370001020304050607000040008000c000000140018001c00108090a0b0c0d0e0f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f3031323334353637"
    "38393a3b3c3d3e3f08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f2021222324252627"
    "28292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f1011121314151617"
    "18191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f3031323334353637"
    "38393a3b3c3d3e3f000040008000c000000140018001c00108090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f1011121314151617"
    "18191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f3031323334353637"
    "38393a3b3c3d3e3f08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f2021222324252627"
    "28292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f08090a0b0c0d0e0f1011121314151617"
    "18191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
    "465a41544f4d30317003000010000000450ab2150000000000020000080000009001000000000000ae64893700020000"
    "080000009001000000000000ae648937000102030405060708090a0b0c0d0e0f000040008000c000000140018001c001"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "000040008000c000000140018001c001101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f",
    "465a41544f4d30318002000020000000bb4ba2a80000000000020000080000001001000000000000ae64893700020000"
    "080000001001000000000000ae648937000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "000040008000c000000140018001c001202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f000040008000c000000140018001c001"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f202122232425262728292a2b2c2d2e2f"
    "303132333435363738393a3b3c3d3e3f",
    "465a41544f4d3031a000000040000000557f79740000000000020000080000001000000000000000ae64893700020000"
    "080000001000000000000000ae648937000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f000040008000c000000140018001c001"
    "000040008000c000000140018001c001",
    "465a41544f4d30314200000000000000c54b254f000000000100000000000000010000000000000052d016a001000000"
    "000000000100000000000000a62346b30102",
    "465a41544f4d30314001000000000000cf5a2a1c0000000080000000000000008000000000000000173999fd80000000"
    "0000000080000000000000007a4c5bae001f3e5d7c9bbad9f81736557493b2d1f00f2e4d6c8baac9e80726456483a2c1"
    "e0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9c8e70625446382a1c0dffe1d3c5b7a99b8d7f61534537291"
    "b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e504234261"
    "0726456483a2c1e0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9c8e70625446382a1c0dffe1d3c5b7a99b8"
    "d7f61534537291b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988"
    "a7c6e504234261809fbeddfc1b3a597897b6d5f4133251708faecdec0b2a4968",
    "465a41544f4d30313c0100000800000028d44ff20000000080000000010000007a00000000000000173999fd80000000"
    "010000007a000000000000007a4c5bae446382a1c0dffe1d3c00001f3e5d7c9bbad9f81736557493b2d1f00f2e4d6c8b"
    "aac9e80726456483a2c1e0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9c8e706253c5b7a99b8d7f6153453"
    "7291b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e50423"
    "426123000726456483a2c1e0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9c8e706253c5b7a99b8d7f61534"
    "537291b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e504"
    "234261809fbeddfc1b3a597897b6d5f4133251708faecdec0b2a4968",
    "465a41544f4d3031340100001000000099e42ef40000000080000000010000007200000000000000173999fd80000000"
    "0100000072000000000000007a4c5baec8e70625446382a1c0dffe1d3c5b7a993800001f3e5d7c9bbad9f81736557493"
    "b2d1f00f2e4d6c8baac9e80726456483a2c1e0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9b8d7f6153453"
    "7291b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e50423"
    "42611f000726456483a2c1e0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9b8d7f61534537291b0cfee0d2c"
    "4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e504234261809fbeddfc"
    "1b3a597897b6d5f4133251708faecdec0b2a4968",
    "465a41544f4d30312401000020000000b49309690000000080000000010000006200000000000000173999fd80000000"
    "0100000062000000000000007a4c5baed0ef0e2d4c6b8aa9c8e70625446382a1c0dffe1d3c5b7a99b8d7f61534537291"
    "3000001f3e5d7c9bbad9f81736557493b2d1f00f2e4d6c8baac9e80726456483a2c1e0ff1e3d5c7b9ab9d8f716355473"
    "92b1b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e50423"
    "426117000726456483a2c1e0ff1e3d5c7b9ab9d8f71635547392b1b0cfee0d2c4b6a89a8c7e60524436281a0bfdefd1c"
    "3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e504234261809fbeddfc1b3a597897b6d5f4133251708faecdec"
    "0b2a4968",
    "465a41544f4d30310401000040000000ba16b4ba0000000080000000010000004200000000000000173999fd80000000"
    "0100000042000000000000007a4c5baee0ff1e3d5c7b9ab9d8f71635547392b1d0ef0e2d4c6b8aa9c8e70625446382a1"
    "c0dffe1d3c5b7a99b8d7f61534537291b0cfee0d2c4b6a89a8c7e605244362812000001f3e5d7c9bbad9f81736557493"
    "b2d1f00f2e4d6c8baac9e80726456483a2c1a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e50423"
    "426107000726456483a2c1a0bfdefd1c3b5a7998b7d6f51433527190afceed0c2b4a6988a7c6e504234261809fbeddfc"
    "1b3a597897b6d5f4133251708faecdec0b2a4968",
    "465a41544f4d30314000000000000000ddb75f5900000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000",
    "465a41544f4d3031660000000000000081f3cfce0000000000020000000000001300000001000000c0edfc3000020000"
    "000000001300000001000000b5b13bff08000c0000000000000000040000000000800008000c00000001000000000400"
    "000000008000"};
constexpr std::array<std::array<std::size_t, 9U>, 5U> kWireIndex{{{{0U, 1U, 2U, 3U, 4U, 4U, 4U, 4U, 4U}},
                                                                  {{5U, 5U, 5U, 5U, 5U, 5U, 5U, 5U, 5U}},
                                                                  {{6U, 7U, 8U, 9U, 10U, 10U, 10U, 10U, 10U}},
                                                                  {{11U, 11U, 11U, 11U, 11U, 11U, 11U, 11U, 11U}},
                                                                  {{12U, 12U, 12U, 12U, 12U, 12U, 12U, 12U, 12U}}}};
void whole(const atom::Bytes& actual, std::size_t group, unsigned level) {
    require(group < kWireIndex.size() && level >= 1U && level <= 9U, "oracle index");
    require(actual == from_hex(kCompleteWires[kWireIndex[group][level - 1U]]), "atom complete wire bytes differ");
}
void edit_word(atom::Bytes& wire, std::size_t at, std::uint32_t x, unsigned width) {
    require((width == 2U || width == 4U) && at <= wire.size() && width <= wire.size() - at, "edit bounded");
    for (unsigned i = 0U; i < width; ++i)
        wire[at + i] = static_cast<std::byte>((x >> (8U * i)) & 255U);
}
constexpr std::string_view kMaxBothWire =
    "465a41544f4d30318010000040000000beebb842000000000000010000040000000800000000000087d87e7100000100"
    "00040000000800000000000087d87e71000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f000040008000c000000140018001c001"
    "000240028002c002000340038003c003000440048004c004000540058005c005000640068006c006000740078007c007"
    "000840088008c008000940098009c009000a400a800ac00a000b400b800bc00b000c400c800cc00c000d400d800dc00d"
    "000e400e800ec00e000f400f800fc00f001040108010c010001140118011c011001240128012c012001340138013c013"
    "001440148014c014001540158015c015001640168016c016001740178017c017001840188018c018001940198019c019"
    "001a401a801ac01a001b401b801bc01b001c401c801cc01c001d401d801dc01d001e401e801ec01e001f401f801fc01f"
    "002040208020c020002140218021c021002240228022c022002340238023c023002440248024c024002540258025c025"
    "002640268026c026002740278027c027002840288028c028002940298029c029002a402a802ac02a002b402b802bc02b"
    "002c402c802cc02c002d402d802dc02d002e402e802ec02e002f402f802fc02f003040308030c030003140318031c031"
    "003240328032c032003340338033c033003440348034c034003540358035c035003640368036c036003740378037c037"
    "003840388038c038003940398039c039003a403a803ac03a003b403b803bc03b003c403c803cc03c003d403d803dc03d"
    "003e403e803ec03e003f403f803fc03f004040408040c040004140418041c041004240428042c042004340438043c043"
    "004440448044c044004540458045c045004640468046c046004740478047c047004840488048c048004940498049c049"
    "004a404a804ac04a004b404b804bc04b004c404c804cc04c004d404d804dc04d004e404e804ec04e004f404f804fc04f"
    "005040508050c050005140518051c051005240528052c052005340538053c053005440548054c054005540558055c055"
    "005640568056c056005740578057c057005840588058c058005940598059c059005a405a805ac05a005b405b805bc05b"
    "005c405c805cc05c005d405d805dc05d005e405e805ec05e005f405f805fc05f006040608060c060006140618061c061"
    "006240628062c062006340638063c063006440648064c064006540658065c065006640668066c066006740678067c067"
    "006840688068c068006940698069c069006a406a806ac06a006b406b806bc06b006c406c806cc06c006d406d806dc06d"
    "006e406e806ec06e006f406f806fc06f007040708070c070007140718071c071007240728072c072007340738073c073"
    "007440748074c074007540758075c075007640768076c076007740778077c077007840788078c078007940798079c079"
    "007a407a807ac07a007b407b807bc07b007c407c807cc07c007d407d807dc07d007e407e807ec07e007f407f807fc07f"
    "008040808080c080008140818081c081008240828082c082008340838083c083008440848084c084008540858085c085"
    "008640868086c086008740878087c087008840888088c088008940898089c089008a408a808ac08a008b408b808bc08b"
    "008c408c808cc08c008d408d808dc08d008e408e808ec08e008f408f808fc08f009040908090c090009140918091c091"
    "009240928092c092009340938093c093009440948094c094009540958095c095009640968096c096009740978097c097"
    "009840988098c098009940998099c099009a409a809ac09a009b409b809bc09b009c409c809cc09c009d409d809dc09d"
    "009e409e809ec09e009f409f809fc09f00a040a080a0c0a000a140a180a1c0a100a240a280a2c0a200a340a380a3c0a3"
    "00a440a480a4c0a400a540a580a5c0a500a640a680a6c0a600a740a780a7c0a700a840a880a8c0a800a940a980a9c0a9"
    "00aa40aa80aac0aa00ab40ab80abc0ab00ac40ac80acc0ac00ad40ad80adc0ad00ae40ae80aec0ae00af40af80afc0af"
    "00b040b080b0c0b000b140b180b1c0b100b240b280b2c0b200b340b380b3c0b300b440b480b4c0b400b540b580b5c0b5"
    "00b640b680b6c0b600b740b780b7c0b700b840b880b8c0b800b940b980b9c0b900ba40ba80bac0ba00bb40bb80bbc0bb"
    "00bc40bc80bcc0bc00bd40bd80bdc0bd00be40be80bec0be00bf40bf80bfc0bf00c040c080c0c0c000c140c180c1c0c1"
    "00c240c280c2c0c200c340c380c3c0c300c440c480c4c0c400c540c580c5c0c500c640c680c6c0c600c740c780c7c0c7"
    "00c840c880c8c0c800c940c980c9c0c900ca40ca80cac0ca00cb40cb80cbc0cb00cc40cc80ccc0cc00cd40cd80cdc0cd"
    "00ce40ce80cec0ce00cf40cf80cfc0cf00d040d080d0c0d000d140d180d1c0d100d240d280d2c0d200d340d380d3c0d3"
    "00d440d480d4c0d400d540d580d5c0d500d640d680d6c0d600d740d780d7c0d700d840d880d8c0d800d940d980d9c0d9"
    "00da40da80dac0da00db40db80dbc0db00dc40dc80dcc0dc00dd40dd80ddc0dd00de40de80dec0de00df40df80dfc0df"
    "00e040e080e0c0e000e140e180e1c0e100e240e280e2c0e200e340e380e3c0e300e440e480e4c0e400e540e580e5c0e5"
    "00e640e680e6c0e600e740e780e7c0e700e840e880e8c0e800e940e980e9c0e900ea40ea80eac0ea00eb40eb80ebc0eb"
    "00ec40ec80ecc0ec00ed40ed80edc0ed00ee40ee80eec0ee00ef40ef80efc0ef00f040f080f0c0f000f140f180f1c0f1"
    "00f240f280f2c0f200f340f380f3c0f300f440f480f4c0f400f540f580f5c0f500f640f680f6c0f600f740f780f7c0f7"
    "00f840f880f8c0f800f940f980f9c0f900fa40fa80fac0fa00fb40fb80fbc0fb00fc40fc80fcc0fc00fd40fd80fdc0fd"
    "00fe40fe80fec0fe00ff40ff80ffc0ff000040008000c000000140018001c001000240028002c002000340038003c003"
    "000440048004c004000540058005c005000640068006c006000740078007c007000840088008c008000940098009c009"
    "000a400a800ac00a000b400b800bc00b000c400c800cc00c000d400d800dc00d000e400e800ec00e000f400f800fc00f"
    "001040108010c010001140118011c011001240128012c012001340138013c013001440148014c014001540158015c015"
    "001640168016c016001740178017c017001840188018c018001940198019c019001a401a801ac01a001b401b801bc01b"
    "001c401c801cc01c001d401d801dc01d001e401e801ec01e001f401f801fc01f002040208020c020002140218021c021"
    "002240228022c022002340238023c023002440248024c024002540258025c025002640268026c026002740278027c027"
    "002840288028c028002940298029c029002a402a802ac02a002b402b802bc02b002c402c802cc02c002d402d802dc02d"
    "002e402e802ec02e002f402f802fc02f003040308030c030003140318031c031003240328032c032003340338033c033"
    "003440348034c034003540358035c035003640368036c036003740378037c037003840388038c038003940398039c039"
    "003a403a803ac03a003b403b803bc03b003c403c803cc03c003d403d803dc03d003e403e803ec03e003f403f803fc03f"
    "004040408040c040004140418041c041004240428042c042004340438043c043004440448044c044004540458045c045"
    "004640468046c046004740478047c047004840488048c048004940498049c049004a404a804ac04a004b404b804bc04b"
    "004c404c804cc04c004d404d804dc04d004e404e804ec04e004f404f804fc04f005040508050c050005140518051c051"
    "005240528052c052005340538053c053005440548054c054005540558055c055005640568056c056005740578057c057"
    "005840588058c058005940598059c059005a405a805ac05a005b405b805bc05b005c405c805cc05c005d405d805dc05d"
    "005e405e805ec05e005f405f805fc05f006040608060c060006140618061c061006240628062c062006340638063c063"
    "006440648064c064006540658065c065006640668066c066006740678067c067006840688068c068006940698069c069"
    "006a406a806ac06a006b406b806bc06b006c406c806cc06c006d406d806dc06d006e406e806ec06e006f406f806fc06f"
    "007040708070c070007140718071c071007240728072c072007340738073c073007440748074c074007540758075c075"
    "007640768076c076007740778077c077007840788078c078007940798079c079007a407a807ac07a007b407b807bc07b"
    "007c407c807cc07c007d407d807dc07d007e407e807ec07e007f407f807fc07f008040808080c080008140818081c081"
    "008240828082c082008340838083c083008440848084c084008540858085c085008640868086c086008740878087c087"
    "008840888088c088008940898089c089008a408a808ac08a008b408b808bc08b008c408c808cc08c008d408d808dc08d"
    "008e408e808ec08e008f408f808fc08f009040908090c090009140918091c091009240928092c092009340938093c093"
    "009440948094c094009540958095c095009640968096c096009740978097c097009840988098c098009940998099c099"
    "009a409a809ac09a009b409b809bc09b009c409c809cc09c009d409d809dc09d009e409e809ec09e009f409f809fc09f"
    "00a040a080a0c0a000a140a180a1c0a100a240a280a2c0a200a340a380a3c0a300a440a480a4c0a400a540a580a5c0a5"
    "00a640a680a6c0a600a740a780a7c0a700a840a880a8c0a800a940a980a9c0a900aa40aa80aac0aa00ab40ab80abc0ab"
    "00ac40ac80acc0ac00ad40ad80adc0ad00ae40ae80aec0ae00af40af80afc0af00b040b080b0c0b000b140b180b1c0b1"
    "00b240b280b2c0b200b340b380b3c0b300b440b480b4c0b400b540b580b5c0b500b640b680b6c0b600b740b780b7c0b7"
    "00b840b880b8c0b800b940b980b9c0b900ba40ba80bac0ba00bb40bb80bbc0bb00bc40bc80bcc0bc00bd40bd80bdc0bd"
    "00be40be80bec0be00bf40bf80bfc0bf00c040c080c0c0c000c140c180c1c0c100c240c280c2c0c200c340c380c3c0c3"
    "00c440c480c4c0c400c540c580c5c0c500c640c680c6c0c600c740c780c7c0c700c840c880c8c0c800c940c980c9c0c9"
    "00ca40ca80cac0ca00cb40cb80cbc0cb00cc40cc80ccc0cc00cd40cd80cdc0cd00ce40ce80cec0ce00cf40cf80cfc0cf"
    "00d040d080d0c0d000d140d180d1c0d100d240d280d2c0d200d340d380d3c0d300d440d480d4c0d400d540d580d5c0d5"
    "00d640d680d6c0d600d740d780d7c0d700d840d880d8c0d800d940d980d9c0d900da40da80dac0da00db40db80dbc0db"
    "00dc40dc80dcc0dc00dd40dd80ddc0dd00de40de80dec0de00df40df80dfc0df00e040e080e0c0e000e140e180e1c0e1"
    "00e240e280e2c0e200e340e380e3c0e300e440e480e4c0e400e540e580e5c0e500e640e680e6c0e600e740e780e7c0e7"
    "00e840e880e8c0e800e940e980e9c0e900ea40ea80eac0ea00eb40eb80ebc0eb00ec40ec80ecc0ec00ed40ed80edc0ed"
    "00ee40ee80eec0ee00ef40ef80efc0ef00f040f080f0c0f000f140f180f1c0f100f240f280f2c0f200f340f380f3c0f3"
    "00f440f480f4c0f400f540f580f5c0f500f640f680f6c0f600f740f780f7c0f700f840f880f8c0f800f940f980f9c0f9"
    "00fa40fa80fac0fa00fb40fb80fbc0fb00fc40fc80fcc0fc00fd40fd80fdc0fd00fe40fe80fec0fe00ff40ff80ffc0ff";
constexpr std::string_view kLateWire =
    "465a41544f4d30310e02000004000000e161049d000000000000010001000000e500000001000000f8210c54ffff0000"
    "01000000e50000000100000092903f3afffefdfc08000c00000200fe00fc0100ff0100000000000b000000140000001d"
    "000000260000002f00000038000000410000004a000000530000005c000000650000006e000000770000008000000089"
    "00000092000000fe231428fffc8c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6"
    "288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c57"
    "6736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c57673662"
    "fc2314288c5767366208000c00000201fe00fb0100ff0100000000000b000000140000001d000000260000002f000000"
    "38000000410000004a000000530000005c000000650000006e00000077000000800000008900000092000000fe231428"
    "fffc8c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c"
    "576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736"
    "628a5ab6288c576736628a5ab6288c576736628a5ab6288c576736628a5ab6288c57673662b6fbc3278c57673662";
constexpr std::string_view kTouchWire =
    "465a41544f4d3031480000000400000076e821140000000008000000020000000400000000000000521aa1ec00000000"
    "000000000000000000000000000000006162636400000400";

template <typename Action> void rejected_as(Action action, std::string_view reason) {
    bool no = false;
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()) == reason, "atom semantic refusal reason differs");
        no = true;
    }
    require(no, "atom expected semantic refusal");
}
void geometry() {
    atom::Pair repeated{atom::Bytes(atom::kMax), atom::Bytes(atom::kMax)};
    for (auto& member : repeated) {
        for (std::size_t i = 0U; i < member.size(); ++i)
            member[i] = static_cast<std::byte>(i % 64U);
    }
    const auto repeated_wire = atom::encode(repeated, 5U);
    require(repeated_wire == from_hex(kMaxBothWire) && atom::candidate(repeated, {}).size() == 99028U &&
                atom::decode(repeated_wire) == repeated,
            "max repeated whole frame");
    require(atom::get(repeated_wire, 12U, 4U) == 64U, "max repeated atom");
    for (std::size_t i = 0U; i < 64U; ++i)
        require(repeated_wire[atom::kFixed + i] == static_cast<std::byte>(i), "max dictionary byte");
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto row = atom::kHeader + member * atom::kRow;
        require(atom::get(repeated_wire, row, 4U) == 65536U && atom::get(repeated_wire, row + 4U, 4U) == 1024U &&
                    atom::get(repeated_wire, row + 8U, 4U) == 2048U && atom::get(repeated_wire, row + 12U, 4U) == 0U,
                "max raw position row");
        const auto body = std::span(repeated_wire).subspan(atom::kFixed + 64U + 2048U * member, 2048U);
        for (std::size_t i = 0U; i < 1024U; ++i)
            require(atom::get(body, 2U * i, 2U) == 64U * i, "max each direct coordinate");
    }
    const std::array<std::byte, 4U> needle{std::byte{255}, std::byte{254}, std::byte{253}, std::byte{252}};
    atom::Pair late{atom::Bytes(atom::kMax, std::byte{0}), atom::Bytes(atom::kMax - 1U, std::byte{1})};
    for (auto& member : late)
        std::copy(needle.begin(), needle.end(), member.end() - 4);
    const auto late_wire = atom::encode(late, 1U);
    require(late_wire == from_hex(kLateWire) && atom::candidate(late, {}).size() == 730U &&
                atom::decode(late_wire) == late,
            "max late complete frame");
    require(atom::get(late_wire, 12U, 4U) == 4U &&
                std::ranges::equal(std::span(late_wire).subspan(atom::kFixed, 4U), needle),
            "max last atom differs");
    atom::Bytes first_logical;
    for (std::size_t member = 0U; member < 2U; ++member) {
        const auto row = atom::kHeader + member * atom::kRow;
        const auto decoded = 65536U - member;
        const auto logical = decoded - 2U;
        require(atom::get(late_wire, row, 4U) == decoded && atom::get(late_wire, row + 4U, 4U) == 1U &&
                    atom::get(late_wire, row + 8U, 4U) == 229U && atom::get(late_wire, row + 12U, 4U) == 1U,
                "max encoded position row");
        const auto body =
            atom::restore_body(std::span(late_wire).subspan(atom::kFixed + 4U + 229U * member, 229U), logical, 1U);
        require(body.size() == logical && atom::get(body, 0U, 2U) == decoded - 4U &&
                    std::ranges::all_of(std::span(body).subspan(2U),
                                        [&](auto b) { return b == static_cast<std::byte>(member); }),
                "max decoded actual late position/literals");
        if (member == 0U)
            first_logical = body;
    }
    const atom::Pair touching{atom::Bytes{std::byte{'a'}, std::byte{'b'}, std::byte{'c'}, std::byte{'d'},
                                          std::byte{'a'}, std::byte{'b'}, std::byte{'c'}, std::byte{'d'}},
                              {}};
    const auto phrase = std::span(touching[0]).first(4U);
    const auto manual = atom::candidate(touching, phrase);
    const auto baseline = atom::candidate(touching, {});
    require(manual == from_hex(kTouchWire) && manual.size() == baseline.size() && manual != baseline &&
                atom::decode(manual) == touching && atom::encode(touching, 1U) == baseline,
            "touching tie and valid grammar");
    auto bad = manual;
    edit_word(bad, 70U, 3U, 2U);
    seal(bad);
    rejected_as([&] { (void)atom::decode(bad); }, "atom coordinate");
    bad = manual;
    edit_word(bad, 70U, 5U, 2U);
    seal(bad);
    rejected_as([&] { (void)atom::decode(bad); }, "atom coordinate");
    bad = manual;
    edit_word(bad, 68U, 1U, 2U);
    seal(bad);
    rejected_as([&] { (void)atom::decode(bad); }, "atom coordinate");
    // A coherent single-ref body with correct decoded CRC and EOF still
    // violates the independent group-level minimum-reference invariant.
    bad = manual;
    bad.resize(70U);
    edit_word(bad, 8U, 70U, 4U);
    edit_word(bad, 24U, 4U, 4U);
    edit_word(bad, 28U, 1U, 4U);
    edit_word(bad, 32U, 2U, 4U);
    edit_word(bad, 40U, atom::crc(phrase), 4U);
    seal(bad);
    rejected_as([&] { (void)atom::decode(bad); }, "atom complete group");
    // A genuine valid original rANS payload for the same row, but different
    // precision, is refused by the private atom format's fixed profile.
    const auto other = atom::entropy::encode(first_logical, {12U, 0U, 12U}, first_logical.size());
    require(other.has_value(), "alternate actual entropy payload");
    const flitzzip::GpuRansBlockView alternate(*other, static_cast<std::uint32_t>(first_logical.size()));
    require(alternate.precision() == 12U, "alternate original precision");
    std::vector<std::uint32_t> model(alternate.model_workspace_words());
    atom::Bytes actual(first_logical.size());
    alternate.decode(actual, model);
    require(actual == first_logical, "alternate independently decoded row");
    bad = late_wire;
    bad.erase(bad.begin() + 68, bad.begin() + 297);
    bad.insert(bad.begin() + 68, other->begin(), other->end());
    edit_word(bad, 8U, static_cast<std::uint32_t>(bad.size()), 4U);
    edit_word(bad, 32U, static_cast<std::uint32_t>(other->size()), 4U);
    seal(bad);
    rejected_as([&] { (void)atom::decode(bad); }, "atom entropy profile");
}
}  // namespace
int main() {
    try {
        atom::Pair repeated;
        for (auto& member : repeated) {
            for (std::size_t i = 0U; i < 512U; ++i)
                member.push_back(static_cast<std::byte>(i % 64U));
        }
        const atom::Pair tiny{atom::Bytes{std::byte{1}}, atom::Bytes{std::byte{2}}};
        atom::Pair rotated;
        for (std::size_t i = 0U; i < 128U; ++i) {
            const auto v = (i * 31U) % 256U;
            rotated[0].push_back(static_cast<std::byte>(v));
            rotated[1].push_back(static_cast<std::byte>((v + 7U) % 256U));
        }
        const atom::Pair empty;
        const std::array groups{repeated, tiny, rotated, empty};
        struct Expected {
            std::size_t size;
            std::uint32_t atom;
            std::uint32_t checksum;
        };
        constexpr std::array<std::array<Expected, 9U>, 4U> oracle{{{{{1060U, 4U, 1395201351U},
                                                                     {1000U, 8U, 111797904U},
                                                                     {880U, 16U, 1460351178U},
                                                                     {640U, 32U, 4125494397U},
                                                                     {160U, 64U, 830165852U},
                                                                     {160U, 64U, 830165852U},
                                                                     {160U, 64U, 830165852U},
                                                                     {160U, 64U, 830165852U},
                                                                     {160U, 64U, 830165852U}}},
                                                                   {{{66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U},
                                                                     {66U, 0U, 151078750U}}},
                                                                   {{{320U, 0U, 2700951617U},
                                                                     {316U, 8U, 816308535U},
                                                                     {308U, 16U, 2016389529U},
                                                                     {292U, 32U, 4095970735U},
                                                                     {260U, 64U, 2750709993U},
                                                                     {260U, 64U, 2750709993U},
                                                                     {260U, 64U, 2750709993U},
                                                                     {260U, 64U, 2750709993U},
                                                                     {260U, 64U, 2750709993U}}},
                                                                   {{{64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U},
                                                                     {64U, 0U, 426237571U}}}}};
        for (std::size_t group = 0U; group < groups.size(); ++group) {
            auto prior = atom::candidate(groups[group], {}).size();
            for (unsigned level = 1U; level <= 9U; ++level) {
                const auto wire = atom::encode(groups[group], level);
                whole(wire, group, level);
                const auto& expected = oracle[group][level - 1U];
                require(wire.size() == expected.size && atom::crc(wire) == expected.checksum &&
                            atom::get(wire, 12U, 4U) == expected.atom,
                        "atom independent wire oracle");
                require(wire.size() <= prior && atom::decode(wire) == groups[group],
                        "atom complete bytes or nested cost");
                prior = wire.size();
            }
        }
        // Independent entropy fallback beats paying a redundant atom here;
        // it must remain eligible, with the same complete group framing.
        const atom::Pair uniform{atom::Bytes(512U, std::byte{0}), atom::Bytes(512U, std::byte{1})};
        const auto independent = atom::candidate(uniform, {});
        require(atom::get(independent, 12U, 4U) == 0U && atom::get(independent, 36U, 4U) == 1U &&
                    atom::get(independent, 56U, 4U) == 1U && atom::decode(independent) == uniform,
                "atom independent coded baseline");
        for (unsigned level = 1U; level <= 9U; ++level) {
            const auto wire = atom::encode(uniform, level);
            whole(wire, 4U, level);
            require(wire.size() <= independent.size() && atom::decode(wire) == uniform, "atom independent fallback");
        }
        const auto valid = atom::encode(repeated, 9U);
        auto bad = valid;
        bad.back() ^= std::byte{1};
        rejected([&] { (void)atom::decode(bad); });
        bad = valid;
        bad[12U] = std::byte{3};
        rejected([&] { (void)atom::decode(bad); });
        bad = valid;
        bad[36U] = std::byte{2};
        seal(bad);
        rejected([&] { (void)atom::decode(bad); });
        bad = valid;
        bad[28U] = std::byte{255};
        seal(bad);
        rejected([&] { (void)atom::decode(bad); });
        bad = valid;
        bad.pop_back();
        rejected([&] { (void)atom::decode(bad); });
        rejected([&] { (void)atom::encode(repeated, 0U); });
        rejected([&] { (void)atom::encode(repeated, 10U); });
        rejected([&] { (void)atom::encode(atom::Pair{atom::Bytes(65537U), {}}, 1U); });
        geometry();
        std::puts("direct-atom-reference: 36 independent frame oracles, 9 coded baselines, full readback and strict "
                  "malformed refusals OK");
        std::puts("direct-atom-geometry: 45 whole wire byte vectors, both max members, late coordinates, touching tie "
                  "and 5 semantic refusals OK");
        return 0;
    } catch (const std::exception& e) {
        (void)std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}

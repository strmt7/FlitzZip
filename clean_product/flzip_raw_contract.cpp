#include "flzip_raw_core.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {
using flitzzip::clean_raw_v1::Byte;
using flitzzip::clean_raw_v1::Bytes;
using flitzzip::clean_raw_v1::Encoded;
using flitzzip::clean_raw_v1::Output;
using flitzzip::clean_raw_v1::pack;
using flitzzip::clean_raw_v1::restore;
using flitzzip::clean_raw_v1::Status;
using flitzzip::clean_raw_v1::View;

void need(bool exact) {
    if (!exact) {
        std::exit(1);
    }
}

// Independent table-based CRC and append-only field oracle. It does not call
// the production serializer or checksum, and emits all wire bytes itself.
std::uint32_t oracle_crc(View input) {
    std::array<std::uint32_t, 256> table{};
    for (std::size_t i = 0U; i < table.size(); ++i) {
        auto x = static_cast<std::uint32_t>(i);
        for (unsigned j = 0U; j < 8U; ++j) {
            x = (x % 2U) != 0U ? (x / 2U) ^ 0xedb88320U : x / 2U;
        }
        table[i] = x;
    }
    auto sum = std::uint32_t{0xffffffffU};
    for (const auto b : input) {
        const auto slot = (sum ^ std::to_integer<std::uint32_t>(b)) % 256U;
        sum = (sum / 256U) ^ table[slot];
    }
    return ~sum;
}

void number(Bytes& out, std::uint64_t value, unsigned width) {
    for (unsigned i = 0U; i < width; ++i) {
        out.push_back(static_cast<Byte>(value % 256U));
        value /= 256U;
    }
}

void ascii(Bytes& out, std::string_view text) {
    for (const auto ch : text) {
        out.push_back(static_cast<Byte>(static_cast<unsigned char>(ch)));
    }
}

Bytes oracle(View payload) {
    Bytes out(payload.begin(), payload.end());
    const auto n = payload.size();
    ascii(out, "SUZP");
    number(out, 1U, 4U);
    number(out, 1U, 4U);
    number(out, 11U, 2U);
    ascii(out, "fixture.bin");
    number(out, 0U, 1U);
    number(out, n, 8U);
    number(out, 0U, 8U);
    number(out, n, 8U);
    number(out, oracle_crc(payload), 4U);
    number(out, 1U, 4U);
    number(out, 0U, 1U);
    number(out, 0U, 1U);
    number(out, n, 4U);
    number(out, 0U, 8U);
    number(out, n, 4U);
    const auto index_extent = out.size() - n;
    need(index_extent == 76U);
    ascii(out, "SUZF");
    number(out, 1U, 4U);
    number(out, n, 8U);
    number(out, index_extent, 8U);
    return out;
}

void check(View input) {
    const Encoded encoded = pack(input);
    const auto expected = oracle(input);
    need(encoded.status == Status::stored && encoded.bytes == expected);
    need(encoded.bytes.size() == input.size() + 100U);
    Bytes output(input.size(), Byte{0x55});
    need(restore(expected, input.size(), output) == Status::restored);
    need(View(output).size() == input.size());
    for (std::size_t i = 0U; i < output.size(); ++i) {
        need(output[i] == input[i]);
    }
}

struct Mutation {
    std::size_t offset;
    Status expected;
};

std::size_t refusals(View input) {
    const auto good = oracle(input);
    const auto n = input.size();
    constexpr std::array mutations{
        Mutation{0U, Status::framing},  Mutation{4U, Status::version},  Mutation{8U, Status::entry},
        Mutation{12U, Status::path},    Mutation{14U, Status::path},    Mutation{25U, Status::entry},
        Mutation{26U, Status::entry},   Mutation{34U, Status::entry},   Mutation{42U, Status::entry},
        Mutation{50U, Status::crc},     Mutation{54U, Status::entry},   Mutation{58U, Status::block},
        Mutation{59U, Status::block},   Mutation{60U, Status::block},   Mutation{64U, Status::block},
        Mutation{72U, Status::block},   Mutation{76U, Status::framing}, Mutation{80U, Status::version},
        Mutation{84U, Status::framing}, Mutation{92U, Status::framing},
    };
    const Bytes sentinel(n, Byte{0xa5});
    std::size_t count = 0U;
    for (const auto row : mutations) {
        Bytes bad = good;
        bad[n + row.offset] ^= Byte{1};
        Bytes output = sentinel;
        need(restore(bad, n, output) == row.expected && output == sentinel);
        ++count;
    }
    Bytes bad_payload = good;
    bad_payload[0] ^= Byte{1};
    Bytes output = sentinel;
    need(restore(bad_payload, n, output) == Status::crc && output == sentinel);
    ++count;
    need(restore(View(good).first(good.size() - 1U), n, output) == Status::framing && output == sentinel);
    ++count;
    Bytes trailing = good;
    trailing.push_back(Byte{0});
    need(restore(trailing, n, output) == Status::framing && output == sentinel);
    ++count;
    need(restore(good, 0U, output) == Status::extent && output == sentinel);
    ++count;
    need(restore(good, n + 1U, output) == Status::extent && output == sentinel);
    ++count;
    Bytes overlap = good;
    need(restore(overlap, n, Output(overlap).first(n)) == Status::overlap && overlap == good);
    ++count;
    return count;
}
}  // namespace

int main() {
    const Bytes one{Byte{0x7f}};
    const Bytes five{Byte{0x10}, Byte{0x20}, Byte{0x30}, Byte{0x40}, Byte{0x50}};
    Bytes nine;
    ascii(nine, "123456789");
    need(oracle_crc(nine) == 0xcbf43926U);
    Bytes maximum(65536U);
    for (std::size_t i = 0U; i < maximum.size(); ++i) {
        maximum[i] = static_cast<Byte>((i * 17U + i / 13U) % 256U);
    }
    check(one);
    check(five);
    check(nine);
    check(maximum);
    const auto rejected = refusals(five);
    need(rejected == 26U);
    need(pack({}).status == Status::extent);
    Bytes over(65537U);
    need(pack(over).status == Status::extent);
    std::printf("ZIP_CLEAN_RAW_V1 state=PASS synthetic_cases=4 logical=65551 "
                "oracle_exact=4 refused=28 no_legacy_link=1 native=0 store=0\n");
    return 0;
}

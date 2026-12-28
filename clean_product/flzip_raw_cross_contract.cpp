#include "flzip_raw_core.hpp"
#include "flzip_raw_v3_fixture_restore.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>

namespace {
namespace v1 = flitzzip::clean_raw_v1;
namespace v3 = flitzzip::clean_raw_v3_fixture;
using v1::Byte;
using v1::Output;
using v1::Status;
using v1::View;
using Wire = std::array<Byte, v3::complete>;
using Payload = std::array<Byte, v3::logical>;
constexpr Payload expected{Byte{0x10}, Byte{0x20}, Byte{0x30}, Byte{0x40}, Byte{0x50}};
constexpr Payload altered{Byte{0x11}, Byte{0x20}, Byte{0x30}, Byte{0x40}, Byte{0x50}};
constexpr Payload sentinel{Byte{0xa5}, Byte{0xa5}, Byte{0xa5}, Byte{0xa5}, Byte{0xa5}};

// Independent fixed complete wire literals, derived from the documented
// little-endian records and an independent CRC implementation outside this
// candidate. No mature writer or decoder source is linked into this program.
constexpr std::string_view golden_v1 =
    "102030405053555a5001000000010000000b00666978747572652e62696e00050000000000000000000000000000000500000000000000c034"
    "89b90100000000000500000000000000000000000500000053555a460100000005000000000000004c00000000000000";
constexpr std::string_view golden_v3 =
    "102030405053555a5003000000010000000b00666978747572652e62696e00050000000000000000000000000000000500000000000000c034"
    "89b90100000000000500000000000000000000000500000053555a460300000005000000000000004c00000000000000";
constexpr std::string_view golden_altered =
    "112030405053555a5003000000010000000b00666978747572652e62696e00050000000000000000000000000000000500000000000000701d"
    "e9840100000000000500000000000000000000000500000053555a460300000005000000000000004c00000000000000";
static_assert(golden_v1.size() == v3::complete * 2U);
static_assert(golden_v3.size() == v3::complete * 2U);
static_assert(golden_altered.size() == v3::complete * 2U);

int nibble(char c) noexcept {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

bool decode_hex(std::string_view text, Wire& result) noexcept {
    if (text.size() != result.size() * 2U) {
        return false;
    }
    for (std::size_t i = 0U; i < result.size(); ++i) {
        const int hi = nibble(text[i * 2U]);
        const int lo = nibble(text[i * 2U + 1U]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        result[i] = static_cast<Byte>(static_cast<unsigned>(16 * hi + lo));
    }
    return true;
}

// The native outer owner sends only a fixed-size synthetic hex argument.
// No path, output location, process or input file operation is available.
std::string_view bounded_argument(const char* arg, std::size_t cap) noexcept {
    if (arg == nullptr) {
        return {};
    }
    for (std::size_t n = 0U; n <= cap; ++n) {
        if (arg[n] == '\0') {
            return {arg, n};
        }
    }
    return {};
}

bool equal(View a, View b) noexcept {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}

bool positive(const Wire& original, const Payload& plain) noexcept {
    auto output = sentinel;
    const auto same = original;
    return v3::restore(View(original), Output(output)) == Status::restored && output == plain && original == same;
}

struct Mutation {
    std::size_t at;
    Status reason;
};

bool rejected(const Wire& original, Mutation mutation) noexcept {
    auto body = original;
    body[mutation.at] ^= Byte{1};
    const auto same = body;
    auto output = sentinel;
    return v3::restore(View(body), Output(output)) == mutation.reason && output == sentinel && body == same;
}

bool extent_controls(const Wire& original) noexcept {
    auto output = sentinel;
    std::array<Byte, v3::complete + 1U> trailing{};
    std::copy(original.begin(), original.end(), trailing.begin());
    std::array<Byte, v3::logical - 1U> short_output{};
    auto overlap = original;
    return v3::restore(View(original).first(original.size() - 1U), Output(output)) == Status::framing &&
           output == sentinel && v3::restore(View(trailing), Output(output)) == Status::framing && output == sentinel &&
           v3::restore(View(original), Output(short_output)) == Status::extent &&
           short_output == std::array<Byte, v3::logical - 1U>{} &&
           v3::restore(View(overlap), Output(overlap).first(v3::logical)) == Status::overlap && overlap == original;
}

bool version_controls(const Wire& old, const Wire& current) noexcept {
    auto output = sentinel;
    return v1::restore(View(current), output.size(), Output(output)) == Status::version && output == sentinel &&
           v3::restore(View(old), Output(output)) == Status::version && output == sentinel;
}

bool neutral() noexcept {
    Wire old{}, current{}, changed{};
    if (!decode_hex(golden_v1, old) || !decode_hex(golden_v3, current) || !decode_hex(golden_altered, changed)) {
        return false;
    }
    const auto created = v1::pack(View(expected));
    if (created.status != Status::stored || !equal(View(created.bytes), View(old)) || !positive(current, expected) ||
        !positive(changed, altered)) {
        return false;
    }
    constexpr std::array mutations{
        Mutation{0U, Status::crc},      Mutation{5U, Status::framing},  Mutation{9U, Status::version},
        Mutation{10U, Status::version}, Mutation{13U, Status::entry},   Mutation{17U, Status::path},
        Mutation{19U, Status::path},    Mutation{30U, Status::entry},   Mutation{31U, Status::entry},
        Mutation{39U, Status::entry},   Mutation{47U, Status::entry},   Mutation{55U, Status::crc},
        Mutation{59U, Status::entry},   Mutation{63U, Status::block},   Mutation{64U, Status::block},
        Mutation{65U, Status::block},   Mutation{69U, Status::block},   Mutation{77U, Status::block},
        Mutation{81U, Status::framing}, Mutation{85U, Status::version}, Mutation{86U, Status::version},
        Mutation{89U, Status::framing}, Mutation{97U, Status::framing},
    };
    for (const auto mutation : mutations) {
        if (!rejected(current, mutation)) {
            return false;
        }
    }
    Wire unused{};
    std::array<char, v3::complete * 2U> invalid{};
    std::copy(golden_v3.begin(), golden_v3.end(), invalid.begin());
    invalid[0] = 'G';
    return extent_controls(current) && version_controls(old, current) && !decode_hex(golden_v3.substr(1U), unused) &&
           !decode_hex(std::string_view(invalid.data(), invalid.size()), unused) && !decode_hex("", unused);
}

// Fixed synthetic wire only; the outer owner validates the complete typed line
// and exclusively creates its private file. No path or native I/O here.
int emit_v1() noexcept {
    const auto result = v1::pack(View(expected));
    if (result.status != Status::stored || result.bytes.size() != v3::complete) {
        return 78;
    }
    constexpr std::string_view digits = "0123456789abcdef";
    std::array<char, v3::complete * 2U + 1U> wire{};
    for (std::size_t i = 0U; i < result.bytes.size(); ++i) {
        const auto value = std::to_integer<unsigned>(result.bytes[i]);
        wire[i * 2U] = digits[value >> 4U];
        wire[i * 2U + 1U] = digits[value & 15U];
    }
    if (std::string_view(wire.data(), v3::complete * 2U) != golden_v1) {
        return 78;
    }
    if (std::printf("ZIP_CLEAN_RAW_CROSS_V1_EMIT state=PASS logical=5 wire_version=1 method=0 wire=%s\n", wire.data()) <
            0 ||
        std::fflush(stdout) != 0) {
        return 78;
    }
    return 0;
}

int restore_current(std::string_view arg) noexcept {
    Wire body{};
    if (!decode_hex(arg, body)) {
        return 78;
    }
    auto output = sentinel;
    const auto result = v3::restore(View(body), Output(output));
    if (result != Status::restored || output != expected) {
        return 78;
    }
    if (std::printf("ZIP_CLEAN_RAW_CROSS_V3_RESTORE state=PASS logical=5 wire_version=3 method=0\n") < 0 ||
        std::fflush(stdout) != 0) {
        return 78;
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    if (argv == nullptr || argc < 2 || argc > 3) {
        return 78;
    }
    const auto mode = bounded_argument(argv[1], 16U);
    if (argc == 3 && mode == "--restore-v3") {
        return restore_current(bounded_argument(argv[2], v3::complete * 2U));
    }
    if (argc == 2 && mode == "--emit-v1") {
        return emit_v1();
    }
    if (argc == 2 && mode == "--neutral" && neutral()) {
        if (std::printf("ZIP_CLEAN_RAW_CROSS_NEUTRAL state=PASS v1_exact=1 v3_exact=2 "
                        "refused=29 hex_refused=3 legacy_link=0 native=0 store=0\n") < 0 ||
            std::fflush(stdout) != 0) {
            return 78;
        }
        return 0;
    }
    return 78;
}

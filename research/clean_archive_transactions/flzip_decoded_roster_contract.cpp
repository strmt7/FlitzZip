#include "flzip_decoded_roster.hpp"

#include "flzip_raw_fill.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace p = flitzzip::clean_decoded_roster;
namespace raw = flitzzip::clean_raw_v1_multi;
namespace fill = flitzzip::clean_raw_fill;
using raw::Byte;
using raw::View;
using Bytes = std::vector<Byte>;

template <typename T>
concept CanBorrowMember = requires(T&& value) { std::forward<T>(value).member(0U); };
template <typename T>
concept CanBorrowName = requires(T&& value) { std::forward<T>(value).name(); };
static_assert(CanBorrowMember<p::Roster&> && CanBorrowMember<const p::Roster&>);
static_assert(!CanBorrowMember<p::Roster> && !CanBorrowMember<const p::Roster>);
static_assert(CanBorrowName<p::Member&> && CanBorrowName<const p::Member&>);
static_assert(!CanBorrowName<p::Member> && !CanBorrowName<const p::Member>);

std::size_t checks{};

void require(bool ok) {
    ++checks;
    if (!ok) {
        throw std::runtime_error("decoded roster fixed contract");
    }
}
std::uint32_t oracle_crc(View input) {
    std::uint32_t state = 0xffffffffU;
    for (const auto b : input) {
        state ^= std::to_integer<std::uint32_t>(b);
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0xedb88320U : 0U);
        }
    }
    return state ^ 0xffffffffU;
}
void little(Bytes& out, std::uint64_t value, std::size_t width) {
    for (std::size_t i = 0U; i < width; ++i) {
        out.push_back(static_cast<Byte>(value & 255U));
        value >>= 8U;
    }
    require(value == 0U);
}
void ascii(Bytes& out, std::string_view value) {
    for (char c : value) {
        out.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
    }
}

struct Fixture {
    std::string_view path;
    View logical;
    bool use_fill{};
};

// Independently authored append-only ordinary wire fixture from the existing
// format facts. No pack/parser/patch implementation is used by this oracle.
Bytes wire(std::span<const Fixture> entries, std::uint32_t version, bool enable_fill) {
    Bytes payload;
    Bytes index;
    ascii(index, "SUZP");
    little(index, version, 4U);
    little(index, entries.size(), 4U);
    for (const auto& entry : entries) {
        const auto use_fill = enable_fill && entry.use_fill && !entry.logical.empty();
        const auto stored = use_fill ? 0U : entry.logical.size();
        little(index, entry.path.size(), 2U);
        ascii(index, entry.path);
        little(index, 0U, 1U);
        little(index, entry.logical.size(), 8U);
        little(index, payload.size(), 8U);
        little(index, stored, 8U);
        little(index, oracle_crc(entry.logical), 4U);
        little(index, entry.logical.empty() ? 0U : 1U, 4U);
        if (!entry.logical.empty()) {
            little(index, use_fill ? 1U : 0U, 1U);
            little(index, use_fill ? std::to_integer<std::uint64_t>(entry.logical.front()) : 0U, 1U);
            little(index, entry.logical.size(), 4U);
            little(index, 0U, 8U);
            little(index, stored, 4U);
        }
        if (!use_fill && !entry.logical.empty()) {
            payload.insert(payload.end(), entry.logical.begin(), entry.logical.end());
        }
    }
    const auto offset = payload.size();
    payload.insert(payload.end(), index.begin(), index.end());
    ascii(payload, "SUZF");
    little(payload, version, 4U);
    little(payload, offset, 8U);
    little(payload, index.size(), 8U);
    return payload;
}

constexpr std::string_view mixed_v1_hex =
    "010203103353555a5001000000060000000600612f7a65726f0000000000000000000000000000000000000000000000"
    "000000000000000000000a00622f636f6e7374616e7400050000000000000000000000000000000000000000000000a7"
    "c25aa10100000001a7050000000000000000000000000000000500632f72617700030000000000000000000000000000"
    "0003000000000000001d80bc55010000000000030000000000000000000000030000000a00642f636f6e7374616e7400"
    "010100000000000003000000000000000000000000000000cea0bfb70100000001000101000000000000000000000000"
    "00000500652f72617700020000000000000003000000000000000200000000000000b861cbb401000000000002000000"
    "0000000000000000020000000600662f7a65726f00000000000000000005000000000000000000000000000000000000"
    "000000000053555a460100000005000000000000005001000000000000";
constexpr std::string_view mixed_v3_hex =
    "010203103353555a5003000000060000000600612f7a65726f0000000000000000000000000000000000000000000000"
    "000000000000000000000a00622f636f6e7374616e7400050000000000000000000000000000000000000000000000a7"
    "c25aa10100000001a7050000000000000000000000000000000500632f72617700030000000000000000000000000000"
    "0003000000000000001d80bc55010000000000030000000000000000000000030000000a00642f636f6e7374616e7400"
    "010100000000000003000000000000000000000000000000cea0bfb70100000001000101000000000000000000000000"
    "00000500652f72617700020000000000000003000000000000000200000000000000b861cbb401000000000002000000"
    "0000000000000000020000000600662f7a65726f00000000000000000005000000000000000000000000000000000000"
    "000000000053555a460300000005000000000000005001000000000000";
constexpr std::string_view raw_v1_hex =
    "a7a7a7a7a701020300000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000103353555a5001000000060000000600612f7a65726f00"
    "00000000000000000000000000000000000000000000000000000000000000000a00622f636f6e7374616e7400050000"
    "000000000000000000000000000500000000000000a7c25aa10100000000000500000000000000000000000500000005"
    "00632f726177000300000000000000050000000000000003000000000000001d80bc5501000000000003000000000000"
    "0000000000030000000a00642f636f6e7374616e7400010100000000000008000000000000000101000000000000cea0"
    "bfb7010000000000010100000000000000000000010100000500652f7261770002000000000000000901000000000000"
    "0200000000000000b861cbb4010000000000020000000000000000000000020000000600662f7a65726f000000000000"
    "0000000b010000000000000000000000000000000000000000000053555a46010000000b010000000000005001000000"
    "000000";
constexpr std::string_view alias_v1_hex =
    "103353555a50010000000200000005004449522f62000100000000000000000000000000000000000000000000001bdf"
    "05a50100000001010100000000000000000000000000000005006469722f610002000000000000000000000000000000"
    "0200000000000000b861cbb40100000000000200000000000000000000000200000053555a4601000000020000000000"
    "00008000000000000000";
constexpr std::string_view alias_raw_hex =
    "01103353555a50010000000200000005004449522f62000100000000000000000000000000000001000000000000001b"
    "df05a50100000000000100000000000000000000000100000005006469722f6100020000000000000001000000000000"
    "000200000000000000b861cbb40100000000000200000000000000000000000200000053555a46010000000300000000"
    "0000008000000000000000";

unsigned digit(char c) {
    if (c >= '0' && c <= '9') {
        return static_cast<unsigned>(c - '0');
    }
    require(c >= 'a' && c <= 'f');
    return static_cast<unsigned>(c - 'a') + 10U;
}
void same_hex(View body, std::string_view expected) {
    require(expected.size() == body.size() * 2U);
    for (std::size_t i = 0U; i < body.size(); ++i) {
        require(std::to_integer<unsigned>(body[i]) == digit(expected[2U * i]) * 16U + digit(expected[2U * i + 1U]));
    }
}
void empty_roster(const p::Roster& roster) {
    require(roster.count() == 0U && roster.logical_size() == 0U && roster.stored_size() == 0U &&
            roster.index_size() == 0U && roster.complete_size() == 0U && roster.version() == 0U);
    require(roster.member(0U) == nullptr && roster.member(std::numeric_limits<std::size_t>::max()) == nullptr);
    require(!p::matches_expected(roster, {}));
}
void refused(const p::Result& result, p::Status expected) {
    require(result.status == expected);
    empty_roster(result.roster);
}

constexpr std::array<p::Expected, 6U> expected{
    {{"a/zero", 0U}, {"b/constant", 5U}, {"c/raw", 3U}, {"d/constant", 257U}, {"e/raw", 2U}, {"f/zero", 0U}}};
constexpr std::array<std::size_t, 6U> logical_offsets{0U, 0U, 5U, 8U, 265U, 267U};
constexpr std::array<std::size_t, 6U> fill_offsets{0U, 0U, 0U, 3U, 3U, 5U};
constexpr std::array<std::size_t, 6U> fill_sizes{0U, 0U, 3U, 0U, 2U, 0U};
constexpr std::array<std::uint32_t, 6U> crcs{0U, 0xa15ac2a7U, 0x55bc801dU, 0xb7bfa0ceU, 0xb4cb61b8U, 0U};
constexpr std::array<p::Storage, 6U> fill_storage{p::Storage::empty, p::Storage::fill,      p::Storage::raw_bytes,
                                                  p::Storage::fill,  p::Storage::raw_bytes, p::Storage::empty};
void check_mixed(const p::Result& result, std::uint32_t version, bool compressed) {
    require(result.status == p::Status::ok);
    const auto& roster = result.roster;
    require(roster.count() == 6U && roster.logical_size() == 267U && roster.index_size() == 336U &&
            roster.version() == version && roster.stored_size() == (compressed ? 5U : 267U) &&
            roster.complete_size() == (compressed ? 365U : 627U));
    require(roster.member(6U) == nullptr && roster.member(std::numeric_limits<std::size_t>::max()) == nullptr);
    require(p::matches_expected(roster, expected));
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        const auto* member = roster.member(i);
        require(member != nullptr);
        require(member->name() == expected[i].path && member->logical_offset() == logical_offsets[i] &&
                member->logical_size() == expected[i].logical_size && member->crc() == crcs[i]);
        require(member->stored_offset() == (compressed ? fill_offsets[i] : logical_offsets[i]) &&
                member->stored_size() == (compressed ? fill_sizes[i] : expected[i].logical_size));
        const auto storage = compressed                       ? fill_storage[i]
                             : expected[i].logical_size == 0U ? p::Storage::empty
                                                              : p::Storage::raw_bytes;
        require(member->storage() == storage && member->fill_byte() == (compressed && i == 1U ? Byte{0xa7} : Byte{}));
    }
}

void maximum(const std::atomic_bool& stop) {
    std::array<std::array<char, 3U>, 64U> names{};
    std::array<Bytes, 16U> logical;
    std::array<Fixture, 64U> fixtures{};
    std::array<p::Expected, 64U> independent{};
    for (std::size_t i = 0U; i < fixtures.size(); ++i) {
        names[i] = {'n', static_cast<char>(static_cast<unsigned>('0') + static_cast<unsigned>(i / 10U)),
                    static_cast<char>(static_cast<unsigned>('0') + static_cast<unsigned>(i % 10U))};
        const auto name = std::string_view(names[i].data(), names[i].size());
        if (i < logical.size()) {
            logical[i].assign(raw::max_member, static_cast<Byte>(i));
            fixtures[i] = {name, logical[i], true};
            independent[i] = {name, raw::max_member};
        } else {
            fixtures[i] = {name, {}, false};
            independent[i] = {name, 0U};
        }
    }
    const auto archive = wire(fixtures, 1U, true);
    require(archive.size() == 2756U);
    const auto result = p::project_fill(archive, p::Purpose::create_v1, fill::inspect_named, stop);
    require(result.status == p::Status::ok && result.roster.count() == 64U &&
            result.roster.logical_size() == raw::max_logical && result.roster.stored_size() == 0U &&
            result.roster.index_size() == 2732U && result.roster.complete_size() == 2756U &&
            p::matches_expected(result.roster, independent));
    for (std::size_t i = 0U; i < fixtures.size(); ++i) {
        const auto* member = result.roster.member(i);
        require(member != nullptr && member->stored_offset() == 0U && member->stored_size() == 0U);
        const auto filled = i < logical.size();
        require(member->logical_offset() == std::min(i, logical.size()) * raw::max_member &&
                member->logical_size() == (filled ? raw::max_member : 0U) &&
                member->storage() == (filled ? p::Storage::fill : p::Storage::empty) &&
                member->fill_byte() == (filled ? static_cast<Byte>(i) : Byte{}) &&
                member->crc() == (filled ? oracle_crc(logical[i]) : 0U));
    }
    require(result.roster.member(64U) == nullptr);
}
}  // namespace

int main() {
    try {
        const std::atomic_bool live{false};
        const std::atomic_bool stopped{true};
        empty_roster(p::Roster{});
        const std::array<Byte, 5U> constant{Byte{0xa7}, Byte{0xa7}, Byte{0xa7}, Byte{0xa7}, Byte{0xa7}};
        const std::array<Byte, 3U> raw_three{Byte{1}, Byte{2}, Byte{3}};
        const std::array<Byte, 257U> zero{};
        const std::array<Byte, 2U> raw_two{Byte{0x10}, Byte{0x33}};
        const std::array<Fixture, 6U> fixtures{{{"a/zero", {}, false},
                                                {"b/constant", constant, true},
                                                {"c/raw", raw_three, false},
                                                {"d/constant", zero, true},
                                                {"e/raw", raw_two, false},
                                                {"f/zero", {}, false}}};
        const auto mixed = wire(fixtures, 1U, true);
        const auto ordinary_v3 = wire(fixtures, 3U, true);
        const auto raw_v1 = wire(fixtures, 1U, false);
        same_hex(mixed, mixed_v1_hex);
        same_hex(ordinary_v3, mixed_v3_hex);
        same_hex(raw_v1, raw_v1_hex);
        check_mixed(p::project_raw(raw_v1), 1U, false);
        const auto result = p::project_fill(mixed, p::Purpose::create_v1, fill::inspect_named, live);
        check_mixed(result, 1U, true);
        check_mixed(p::project_fill(mixed, p::Purpose::restore_ordinary, fill::inspect_named, live), 1U, true);
        check_mixed(p::project_fill(ordinary_v3, p::Purpose::restore_ordinary, fill::inspect_named, live), 3U, true);
        auto wrong = expected;
        std::swap(wrong[0], wrong[1]);
        require(!p::matches_expected(result.roster, wrong));
        wrong = expected;
        wrong[2].logical_size += 1U;
        require(!p::matches_expected(result.roster, wrong));
        wrong = expected;
        wrong[2].path = "c/Raw";
        require(!p::matches_expected(result.roster, wrong));
        require(!p::matches_expected(result.roster, std::span<const p::Expected>(expected).first(5U)));

        const std::array<Byte, 1U> one{Byte{1}};
        const std::array<Fixture, 2U> alias{{{"DIR/b", one, true}, {"dir/a", raw_two, false}}};
        const auto alias_fill = wire(alias, 1U, true);
        const auto alias_raw = wire(alias, 1U, false);
        same_hex(alias_fill, alias_v1_hex);
        same_hex(alias_raw, alias_raw_hex);
        require(fill::inspect_metadata(alias_fill, fill::inspect_named, live).status == fill::Status::ok);
        require(raw::inspect_metadata(alias_raw).status == raw::Status::ok);
        refused(p::project_fill(alias_fill, p::Purpose::restore_ordinary, fill::inspect_named, live), p::Status::alias);
        refused(p::project_raw(alias_raw), p::Status::alias);

        constexpr std::array<std::pair<std::size_t, Byte>, 22U> mutations{{
            {9U, Byte{2}},   {345U, Byte{2}},  {13U, Byte{0}},  {13U, Byte{65}}, {73U, Byte{1}},  {79U, Byte{1}},
            {87U, Byte{1}},  {99U, Byte{2}},   {103U, Byte{2}}, {105U, Byte{4}}, {109U, Byte{1}}, {117U, Byte{1}},
            {162U, Byte{1}}, {137U, Byte{1}},  {145U, Byte{2}}, {175U, Byte{2}}, {258U, Byte{4}}, {317U, Byte{4}},
            {349U, Byte{6}}, {357U, Byte{81}}, {60U, Byte{46}}, {52U, Byte{1}},
        }};
        for (const auto& [offset, value] : mutations) {
            auto bad = mixed;
            require(offset < bad.size() && bad[offset] != value);
            bad[offset] = value;
            refused(p::project_fill(bad, p::Purpose::restore_ordinary, fill::inspect_named, live), p::Status::wire);
        }
        auto bad = mixed;
        bad.pop_back();
        refused(p::project_fill(bad, p::Purpose::restore_ordinary, fill::inspect_named, live), p::Status::wire);
        bad = mixed;
        bad.push_back(Byte{});
        refused(p::project_fill(bad, p::Purpose::restore_ordinary, fill::inspect_named, live), p::Status::wire);
        refused(p::project_raw(wire(fixtures, 3U, false)), p::Status::wire);
        refused(p::project_fill(ordinary_v3, p::Purpose::create_v1, fill::inspect_named, live), p::Status::version);
        refused(p::project_fill(mixed, static_cast<p::Purpose>(99), fill::inspect_named, live), p::Status::input);
        refused(p::project_fill(mixed, p::Purpose::restore_ordinary, fill::inspect_named - 1U, live),
                p::Status::budget);
        refused(p::project_fill(mixed, p::Purpose::restore_ordinary, fill::inspect_named, stopped), p::Status::stopped);
        const auto stop_bytes = std::as_bytes(std::span<const std::atomic_bool>(&live, 1U));
        refused(p::project_fill(stop_bytes, p::Purpose::restore_ordinary, fill::inspect_named, live),
                p::Status::overlap);

        // A nonempty CRC is not metadata authenticity. Projection accepts
        // structurally valid new CRC; independent full verification rejects.
        auto altered = mixed;
        altered[95U] ^= Byte{1};
        const auto shape = p::project_fill(altered, p::Purpose::restore_ordinary, fill::inspect_named, live);
        require(shape.status == p::Status::ok && shape.roster.member(1U) != nullptr &&
                shape.roster.member(1U)->crc() == (crcs[1] ^ 1U));
        require(fill::verify_all(altered, fill::inspect_named, live) == fill::Status::crc);

        maximum(live);
        std::cout << "decoded-roster positive=5 refused=32 roster_refused=4 metadata_not_auth=1 mixed=365 raw=627"
                  << " maximum=2756 logical=1048576 native=NO repack=NO default=NO checks=" << checks << '\n';
        return 0;
    } catch (const std::exception&) {
        std::cerr << "decoded-roster fixed contract failed at check " << checks << '\n';
        return 1;
    }
}

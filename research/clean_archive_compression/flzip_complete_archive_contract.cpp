#include "flzip_complete_archive.hpp"
#include "owned_v2_sha256.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace api = flitzzip::clean_archive_v1;
namespace raw_api = flitzzip::clean_raw_v1_multi;
namespace sha = ::flitz::research::app_owned_v2::digest;
using api::Byte;
using api::InputMember;
using api::Output;
using api::OutputMember;
using api::Status;
using api::View;
using Bytes = std::vector<Byte>;
using Owned = std::vector<std::pair<std::string, Bytes>>;
constexpr api::Limits limits{api::initial_logical_cap, api::initial_complete, api::maximum_named};
const std::atomic_bool running{false};
const std::atomic_bool cancelled{true};
std::size_t checks = 0U;
void require(bool accepted, std::source_location where = std::source_location::current()) {
    ++checks;
    if (!accepted) {
        std::cerr << "ZIP_CLEAN_COMPLETE_CONTRACT_FAIL line=" << where.line() << " ordinal=" << checks << '\n';
        throw std::runtime_error("clean archive contract");
    }
}
unsigned hex_value(char c) {
    if (c >= '0' && c <= '9')
        return static_cast<unsigned>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<unsigned>(c - 'a') + 10U;
    throw std::runtime_error("invalid inert golden hex");
}
Bytes unhex(std::string_view text) {
    require(text.size() % 2U == 0U);
    Bytes out(text.size() / 2U);
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>(hex_value(text[2U * i]) * 16U + hex_value(text[2U * i + 1U]));
    return out;
}
std::uint32_t crc_oracle(View data) noexcept {
    std::uint32_t state = 0xffffffffU;
    for (const auto b : data) {
        state ^= std::to_integer<std::uint32_t>(b);
        for (unsigned i = 0U; i < 8U; ++i)
            state = (state >> 1U) ^ ((state & 1U) != 0U ? 0xedb88320U : 0U);
    }
    return state ^ 0xffffffffU;
}
void put32(Bytes& data, std::size_t off, std::uint32_t value) {
    require(off <= data.size() && 4U <= data.size() - off);
    for (std::size_t i = 0U; i < 4U; ++i) {
        data[off + i] = static_cast<Byte>(value & 255U);
        value >>= 8U;
    }
}
Bytes periodic(std::size_t n) {
    Bytes out(n);
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>(((i % 19U) * 29U + 37U) & 255U);
    return out;
}
Bytes boundary_pattern() {
    Bytes out(65537U);
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>((i * 17U + (i >> 8U)) & 255U);
    return out;
}
inline constexpr Byte sentinel{0xd5};
Bytes tiny() {
    return {Byte{0x71}, Byte{0xf6}, Byte{0x02}};
}
Bytes short_raw() {
    return {Byte{0x23}, Byte{0x89}, Byte{0x17}, Byte{0xa4}, Byte{0x5b}};
}
inline constexpr std::string_view gold_empty =
    "465a415243563031400001000000000000000100010000000000000000000000000000000000000000000000000000003100"
    "00000000000000000000c2a3cb6b465a41524944583101000000000000000100000000000000000000000000000000000000"
    "00000000000000000000000061465a4152454e4431010000003000000040000000000000003100000000000000a100000000"
    "000000ab3d7e1f2bbf6c13";
inline constexpr std::string_view gold_tiny_raw =
    "465a415243563031400001000000000000000100010000000100000000000000030000000000000003000000000000007700"
    "00000000000000000000aa2f928c71f602465a41524944583101000000010000000700000000000000010000000000000003"
    "0000000000000062fc9a06000000006162632e62696e03000000030000000000000000000000000000000000000062fc9a06"
    "0000000024b47f94c73101bfe9e34500889b4febedfe3b1abf36407ac4850d5c8b413f2c465a4152454e4431010000003000"
    "000043000000000000007700000000000000ea000000000000005bf68fa5597317dc";
inline constexpr std::string_view gold_one_fill =
    "465a415243563031400001000000000000000100010000000100000000000000010000000000000000000000000000007100"
    "00000000000000000000ba3d6dcf465a41524944583101000000010000000100000000000000010000000000000001000000"
    "000000004b36b2b700000000610100000000000000000000000000000001580000000000004b36b2b7000000004b68ab3847"
    "feda7d6c62c1fbcbeebfa35eab7351ed5e78f4ddadea5df64b8015465a4152454e4431010000003000000040000000000000"
    "007100000000000000e10000000000000000dbb1b023eff92b";
inline constexpr std::string_view gold_mixed_fill_raw_empty =
    "465a415243563031400001000000000000000100040000000300000000000000080001000000000008000000000000007801"
    "00000000000000000000c8c3c36b71f602238917a45b465a41524944583104000000030000000b0000000000000000000000"
    "0000000000000000000000000000000000000000612f656d7074792e62696e0a000000000000000100000000000000000001"
    "0000000000e5cf0f4f00000000622f66696c6c2e62696e0a000000010000000100000000000000030000000000000062fc9a"
    "0600000000632f74696e792e62696e0900000002000000010000000000000005000000000000001c1fa9ff000000007a2f72"
    "61772e62696e000001000000000000000000000000000158000000000000e5cf0f4f00000000d2d5af5c0316f5c2b1196353"
    "86239edc87abce035f851c3f6ee127e6c3cbf43503000000030000000000000000000000000000000000000062fc9a060000"
    "000024b47f94c73101bfe9e34500889b4febedfe3b1abf36407ac4850d5c8b413f2c05000000050000000300000000000000"
    "00000000000000001c1fa9ff000000007ec146716d6355f72f2b50fc6a30e5d856cb7e48670fc29070de28ea11f9f08e465a"
    "4152454e4431010000003000000048000000000000007801000000000000f001000000000000fa558a4c7285f2d5";
inline constexpr std::string_view gold_max_empty_64 =
    "465a41524356303140000100000000000000010040000000000000000000000000000000000000000000000000000000d008"
    "000000000000000000003d9c02c8465a41524944583140000000000000000300000000000000000000000000000000000000"
    "0000000000000000000000006630300300000000000000000000000000000000000000000000000000000000000000663031"
    "0300000000000000000000000000000000000000000000000000000000000000663032030000000000000000000000000000"
    "0000000000000000000000000000000000663033030000000000000000000000000000000000000000000000000000000000"
    "0000663034030000000000000000000000000000000000000000000000000000000000000066303503000000000000000000"
    "0000000000000000000000000000000000000000000066303603000000000000000000000000000000000000000000000000"
    "0000000000000066303703000000000000000000000000000000000000000000000000000000000000006630380300000000"
    "0000000000000000000000000000000000000000000000000000006630390300000000000000000000000000000000000000"
    "0000000000000000000000006631300300000000000000000000000000000000000000000000000000000000000000663131"
    "0300000000000000000000000000000000000000000000000000000000000000663132030000000000000000000000000000"
    "0000000000000000000000000000000000663133030000000000000000000000000000000000000000000000000000000000"
    "0000663134030000000000000000000000000000000000000000000000000000000000000066313503000000000000000000"
    "0000000000000000000000000000000000000000000066313603000000000000000000000000000000000000000000000000"
    "0000000000000066313703000000000000000000000000000000000000000000000000000000000000006631380300000000"
    "0000000000000000000000000000000000000000000000000000006631390300000000000000000000000000000000000000"
    "0000000000000000000000006632300300000000000000000000000000000000000000000000000000000000000000663231"
    "0300000000000000000000000000000000000000000000000000000000000000663232030000000000000000000000000000"
    "0000000000000000000000000000000000663233030000000000000000000000000000000000000000000000000000000000"
    "0000663234030000000000000000000000000000000000000000000000000000000000000066323503000000000000000000"
    "0000000000000000000000000000000000000000000066323603000000000000000000000000000000000000000000000000"
    "0000000000000066323703000000000000000000000000000000000000000000000000000000000000006632380300000000"
    "0000000000000000000000000000000000000000000000000000006632390300000000000000000000000000000000000000"
    "0000000000000000000000006633300300000000000000000000000000000000000000000000000000000000000000663331"
    "0300000000000000000000000000000000000000000000000000000000000000663332030000000000000000000000000000"
    "0000000000000000000000000000000000663333030000000000000000000000000000000000000000000000000000000000"
    "0000663334030000000000000000000000000000000000000000000000000000000000000066333503000000000000000000"
    "0000000000000000000000000000000000000000000066333603000000000000000000000000000000000000000000000000"
    "0000000000000066333703000000000000000000000000000000000000000000000000000000000000006633380300000000"
    "0000000000000000000000000000000000000000000000000000006633390300000000000000000000000000000000000000"
    "0000000000000000000000006634300300000000000000000000000000000000000000000000000000000000000000663431"
    "0300000000000000000000000000000000000000000000000000000000000000663432030000000000000000000000000000"
    "0000000000000000000000000000000000663433030000000000000000000000000000000000000000000000000000000000"
    "0000663434030000000000000000000000000000000000000000000000000000000000000066343503000000000000000000"
    "0000000000000000000000000000000000000000000066343603000000000000000000000000000000000000000000000000"
    "0000000000000066343703000000000000000000000000000000000000000000000000000000000000006634380300000000"
    "0000000000000000000000000000000000000000000000000000006634390300000000000000000000000000000000000000"
    "0000000000000000000000006635300300000000000000000000000000000000000000000000000000000000000000663531"
    "0300000000000000000000000000000000000000000000000000000000000000663532030000000000000000000000000000"
    "0000000000000000000000000000000000663533030000000000000000000000000000000000000000000000000000000000"
    "0000663534030000000000000000000000000000000000000000000000000000000000000066353503000000000000000000"
    "0000000000000000000000000000000000000000000066353603000000000000000000000000000000000000000000000000"
    "0000000000000066353703000000000000000000000000000000000000000000000000000000000000006635380300000000"
    "0000000000000000000000000000000000000000000000000000006635390300000000000000000000000000000000000000"
    "0000000000000000000000006636300300000000000000000000000000000000000000000000000000000000000000663631"
    "0300000000000000000000000000000000000000000000000000000000000000663632030000000000000000000000000000"
    "0000000000000000000000000000000000663633465a4152454e443101000000300000004000000000000000d00800000000"
    "00004009000000000000d03b2fbd25ade9b0";
inline constexpr std::string_view gold_boundary_head =
    "465a41524356303140000100000000000000010001000000020000000000000001000100000000000100010000000000bd00"
    "00000000000000000000e5f80b93";
inline constexpr std::string_view gold_boundary_tail =
    "465a41524944583101000000020000000d00000000000000020000000000000001000100000000003a6e978a000000007365"
    "676d656e7465642e62696e0000010000000100000000000000000000000000000000003da6cdfd00000000daeca16e2f91fc"
    "6f666391d99336440830308c8bc54998edc0c32800d4580ff10100000001000000000001000000000000000000000000008d"
    "ef02d2000000006e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d465a4152454e4431010000"
    "00300000004100010000000000bd000000000000002e0101000000000064ffdc4dc48f4dd4";

std::vector<InputMember> inputs(const Owned& data) {
    std::vector<InputMember> in;
    in.reserve(data.size());
    for (const auto& member : data)
        in.push_back({member.first, member.second});
    return in;
}
void full_and_selected(View archive, const Owned& data) {
    const auto meta = api::inspect_metadata(archive, limits);
    require(meta.status == Status::OK && meta.manifest.member_count == data.size());
    require(api::verify_all(archive, limits, running) == Status::OK);
    std::vector<std::size_t> order;
    order.reserve(data.size());
    for (std::size_t i = 0U; i < data.size(); ++i)
        order.push_back(i);
    std::ranges::sort(order, [&data](std::size_t a, std::size_t b) { return data[a].first < data[b].first; });
    std::vector<Bytes> results;
    results.reserve(data.size());
    for (const auto i : order)
        results.emplace_back(data[i].second.size(), sentinel);
    std::vector<OutputMember> roster;
    roster.reserve(data.size());
    for (std::size_t i = 0U; i < order.size(); ++i)
        roster.push_back({data[order[i]].first, data[order[i]].second.size(), results[i]});
    require(api::restore_all(archive, roster, limits, running) == Status::OK);
    for (std::size_t i = 0U; i < order.size(); ++i) {
        const auto& expected = data[order[i]];
        require(results[i] == expected.second && meta.manifest.members[i].name() == expected.first &&
                meta.manifest.members[i].logical == expected.second.size());
        Bytes selected(expected.second.size(), sentinel);
        require(api::restore_member(archive, expected.first, expected.second.size(), selected, limits, running) ==
                    Status::OK &&
                selected == expected.second);
    }
}
api::PackResult pack_checked(const Owned& data) {
    const auto in = inputs(data);
    auto packed = api::pack(in, limits, running);
    require(packed.status == Status::OK && packed.archive.size() == packed.work.selected_complete &&
            packed.work.selected_complete <= packed.work.raw_complete);
    require(packed.work.raw_chunks + packed.work.fill_chunks + packed.work.common_chunks ==
            api::inspect_metadata(packed.archive, limits).manifest.chunk_count);
    full_and_selected(packed.archive, data);
    return packed;
}
void writer_golden(const Owned& data, std::string_view wire_hex) {
    auto got = pack_checked(data);
    const auto expected = unhex(wire_hex);
    require(got.archive == expected);
}
enum class Kind { patch, short_prefix, truncate, trailing };
enum class Fix { none, header, footer, index_footer };
struct Defect {
    Kind kind;
    std::size_t offset;
    std::string_view old_hex, new_hex;
    Fix fix;
    Status reason;
};
inline constexpr std::array<Defect, 36U> defects{{
    {Kind::patch, 0U, "46", "58", Fix::none, Status::HEADER_MAGIC},
    {Kind::patch, 10U, "0100", "0200", Fix::header, Status::HEADER_VERSION},
    {Kind::patch, 60U, "aa", "ab", Fix::none, Status::HEADER_CRC},
    {Kind::patch, 12U, "00000000", "01000000", Fix::header, Status::HEADER_FLAGS},
    {Kind::patch, 28U, "00000000", "01000000", Fix::header, Status::HEADER_FLAGS},
    {Kind::patch, 16U, "00000100", "00800000", Fix::header, Status::HEADER_FLAGS},
    {Kind::patch, 20U, "01000000", "00000000", Fix::header, Status::ADMISSION},
    {Kind::patch, 20U, "01000000", "41000000", Fix::header, Status::ADMISSION},
    {Kind::patch, 24U, "01000000", "40040000", Fix::header, Status::ADMISSION},
    {Kind::patch, 32U, "0300000000000000", "0100000400000000", Fix::header, Status::ADMISSION},
    {Kind::patch, 40U, "0300000000000000", "0400000000000000", Fix::header, Status::ADMISSION},
    {Kind::patch, 48U, "7700000000000000", "d153010000000000", Fix::header, Status::ADMISSION},
    {Kind::patch, 186U, "46", "58", Fix::none, Status::FOOTER_MAGIC},
    {Kind::patch, 194U, "01000000", "02000000", Fix::footer, Status::FOOTER_VERSION},
    {Kind::patch, 230U, "59", "58", Fix::none, Status::FOOTER_CRC},
    {Kind::patch, 202U, "4300000000000000", "4400000000000000", Fix::footer, Status::FRAME_GEOMETRY},
    {Kind::patch, 218U, "ea00000000000000", "eb00000000000000", Fix::footer, Status::FRAME_GEOMETRY},
    {Kind::patch, 226U, "5b", "5a", Fix::footer, Status::INDEX_CRC},
    {Kind::patch, 67U, "46", "58", Fix::index_footer, Status::INDEX_MAGIC},
    {Kind::patch, 75U, "01000000", "02000000", Fix::index_footer, Status::INDEX_COUNTS},
    {Kind::patch, 85U, "0000", "0100", Fix::index_footer, Status::MEMBER_SHAPE},
    {Kind::patch, 87U, "00000000", "01000000", Fix::index_footer, Status::MEMBER_GEOMETRY},
    {Kind::patch, 115U, "61", "2e", Fix::index_footer, Status::PATH},
    {Kind::patch, 99U, "0300000000000000", "0400000000000000", Fix::index_footer, Status::MEMBER_TOTAL},
    {Kind::patch, 122U, "03000000", "00000000", Fix::index_footer, Status::CHUNK_GEOMETRY},
    {Kind::patch, 130U, "0000000000000000", "0100000000000000", Fix::index_footer, Status::CHUNK_GEOMETRY},
    {Kind::patch, 138U, "00", "7f", Fix::index_footer, Status::CHUNK_METHOD},
    {Kind::patch, 139U, "00", "58", Fix::index_footer, Status::CHUNK_METHOD_SHAPE},
    {Kind::patch, 140U, "0000", "0100", Fix::index_footer, Status::CHUNK_RESERVED},
    {Kind::patch, 138U, "00", "02", Fix::index_footer, Status::CHUNK_METHOD_SHAPE},
    {Kind::patch, 146U, "62", "63", Fix::index_footer, Status::BODY_CRC},
    {Kind::patch, 154U, "24", "25", Fix::index_footer, Status::BODY_SHA},
    {Kind::patch, 64U, "71", "70", Fix::none, Status::BODY_CRC},
    {Kind::short_prefix, 0U, "", "", Fix::none, Status::EXTENT},
    {Kind::truncate, 0U, "", "", Fix::none, Status::FOOTER_MAGIC},
    {Kind::trailing, 0U, "", "", Fix::none, Status::FOOTER_MAGIC},
}};
Bytes defect_wire(View good, const Defect& defect) {
    Bytes out(good.begin(), good.end());
    if (defect.kind == Kind::short_prefix) {
        require(out.size() >= 100U);
        out.resize(100U);
        return out;
    }
    if (defect.kind == Kind::truncate) {
        require(!out.empty());
        out.pop_back();
        return out;
    }
    if (defect.kind == Kind::trailing) {
        out.push_back(Byte{0});
        return out;
    }
    const auto before = unhex(defect.old_hex), after = unhex(defect.new_hex);
    require(before.size() == after.size() && defect.offset <= out.size() &&
            before.size() <= out.size() - defect.offset);
    auto field = Output{out}.subspan(defect.offset, after.size());
    require(std::ranges::equal(field, before));
    std::ranges::copy(after, field.begin());
    const auto footer = out.size() - api::footer_bytes;
    switch (defect.fix) {
    case Fix::none:
        break;
    case Fix::header:
        put32(out, 60U, crc_oracle(View{out}.first(60U)));
        break;
    case Fix::footer:
        put32(out, footer + 44U, crc_oracle(View{out}.subspan(footer, 44U)));
        break;
    case Fix::index_footer:
        put32(out, footer + 40U, crc_oracle(View{out}.subspan(67U, footer - 67U)));
        put32(out, footer + 44U, crc_oracle(View{out}.subspan(footer, 44U)));
        break;
    }
    return out;
}
void refuse_tiny(View wire, Status why) {
    Bytes selected(3U, sentinel), full(3U, sentinel);
    const std::array<OutputMember, 1U> roster{{{"abc.bin", 3U, full}}};
    require(api::restore_member(wire, "abc.bin", 3U, selected, limits, running) == why &&
            selected == Bytes(3U, sentinel));
    require(api::restore_all(wire, roster, limits, running) == why && full == Bytes(3U, sentinel));
    require(api::verify_all(wire, limits, running) == why);
}
void test_defects() {
    const auto good = unhex(gold_tiny_raw);
    require(good.size() == 234U);
    for (const auto& defect : defects)
        refuse_tiny(defect_wire(good, defect), defect.reason);
    for (std::size_t i = 0U; i < good.size(); ++i) {
        auto bad = good;
        bad[i] ^= Byte{1};
        Bytes out(3U, sentinel);
        require(api::restore_member(bad, "abc.bin", 3U, out, limits, running) != Status::OK &&
                out == Bytes(3U, sentinel));
    }
}
struct Physical {
    std::size_t raw_upper, selected;
    api::PhysicalStatus expected;
};
inline constexpr std::array<Physical, 8U> physical_tests{{
    {16777215U, 16777215U, api::PhysicalStatus::ADMIT_PHYSICAL},
    {16777216U, 16777216U, api::PhysicalStatus::ADMIT_PHYSICAL},
    {16777216U, 16777215U, api::PhysicalStatus::ADMIT_PHYSICAL},
    {16777216U, 16777217U, api::PhysicalStatus::REFUSE_SELECTED_EXTENT_OR_PRICE},
    {16777217U, 16777216U, api::PhysicalStatus::REFUSE_RAW_UPPER},
    {16777217U, 16777217U, api::PhysicalStatus::REFUSE_RAW_UPPER},
    {16777215U, 16777216U, api::PhysicalStatus::REFUSE_SELECTED_EXTENT_OR_PRICE},
    {16815168U, 16815168U, api::PhysicalStatus::REFUSE_RAW_UPPER},
}};
void test_physical() {
    for (const auto& x : physical_tests)
        require(api::physical_admission(x.raw_upper, x.selected) == x.expected);
    require(api::pack_named(api::max_complete + 1U) > api::maximum_named &&
            api::restore_named(api::max_logical + 1U) > api::maximum_named);
}
void test_shapes_and_legacy() {
    const auto bytes = tiny();
    const std::array<InputMember, 1U> raw_input{{{"abc.bin", bytes}}};
    const auto old = raw_api::pack(raw_input);
    require(old.status == raw_api::Status::ok && raw_api::verify_all(old.archive) == raw_api::Status::ok);
    Bytes old_out(bytes.size(), sentinel);
    require(raw_api::restore_member(old.archive, "abc.bin", bytes.size(), old_out) == raw_api::Status::ok &&
            old_out == bytes);
    require(api::inspect_metadata(old.archive, limits).status != Status::OK);
    const auto candidate = pack_checked({{"abc.bin", bytes}});
    auto copy = candidate.archive;
    require(api::restore_member(copy, "abc.bin", 3U, Output{copy}.first(3U), limits, running) == Status::OVERLAP &&
            copy == candidate.archive);
    Bytes out(3U, sentinel);
    require(api::restore_member(copy, "wrong.bin", 3U, out, limits, running) == Status::ROSTER &&
            out == Bytes(3U, sentinel));
    require(api::restore_member(copy, "abc.bin", 2U, out, limits, running) == Status::ROSTER &&
            out == Bytes(3U, sentinel));
    require(api::restore_member(copy, "abc.bin", 3U, out, limits, cancelled) == Status::STOPPED &&
            out == Bytes(3U, sentinel));
    const auto stopped = api::pack(raw_input, limits, cancelled);
    require(stopped.status == Status::STOPPED && stopped.archive.empty());
    const api::Limits low_named{limits.logical, limits.complete, api::metadata_named};
    const auto budget = api::pack(raw_input, low_named, running);
    require(budget.status == Status::ADMISSION && budget.archive.empty());
    require(api::restore_member(copy, "abc.bin", 3U, out, low_named, running) == Status::ADMISSION &&
            out == Bytes(3U, sentinel));
    const api::Limits low_logical{2U, limits.complete, limits.named};
    require(api::pack(raw_input, low_logical, running).status == Status::ADMISSION &&
            api::inspect_metadata(copy, low_logical).status == Status::ADMISSION);
    require(api::pack({}, limits, running).status == Status::ADMISSION);
    for (auto path : {"../a", "a//b", "con.txt", "a/aux", "a/", "a\\b", ".a", "a ", "a/../b"}) {
        const std::array<InputMember, 1U> wrong{{{path, bytes}}};
        const auto rejected = api::pack(wrong, limits, running);
        require(rejected.status == Status::PATH && rejected.archive.empty());
    }
    for (auto pair : {std::pair{"a", "A"}, std::pair{"x", "X/y"}}) {
        const std::array<InputMember, 2U> wrong{{{pair.first, bytes}, {pair.second, bytes}}};
        require(api::pack(wrong, limits, running).status == Status::PATH);
    }
    std::array<InputMember, 65U> too_many{};
    require(api::pack(too_many, limits, running).status == Status::ADMISSION);
    std::atomic_bool alias_flag{false};
    const auto alias_bytes = std::as_bytes(std::span<const std::atomic_bool, 1U>{&alias_flag, 1U});
    require(api::verify_all(alias_bytes, limits, alias_flag) == Status::OVERLAP);
    require(api::restore_all(alias_bytes, {}, limits, alias_flag) == Status::OVERLAP);
    const auto two = pack_checked({{"a", bytes}, {"b", bytes}});
    Bytes shared(5U, sentinel);
    const std::array<OutputMember, 2U> overlap{
        {{"a", 3U, Output{shared}.first(3U)}, {"b", 3U, Output{shared}.subspan(2U, 3U)}}};
    require(api::restore_all(two.archive, overlap, limits, running) == Status::OVERLAP &&
            shared == Bytes(5U, sentinel));
    Bytes one(3U, sentinel), other(3U, sentinel);
    const std::array<OutputMember, 2U> wrong_order{{{"b", 3U, one}, {"a", 3U, other}}};
    require(api::restore_all(two.archive, wrong_order, limits, running) == Status::ROSTER &&
            one == Bytes(3U, sentinel) && other == Bytes(3U, sentinel));
    require(api::verify_all(copy, limits, cancelled) == Status::STOPPED);
}
std::size_t test_common() {
    const auto periodic_bytes = periodic(8192U);
    const auto got = pack_checked({{"b/periodic.bin", periodic_bytes}, {"a/tiny.bin", tiny()}});
    const auto meta = api::inspect_metadata(got.archive, limits);
    require(meta.status == Status::OK && meta.manifest.chunk_count == 2U &&
            meta.manifest.chunks[0].method == api::Method::raw_bytes &&
            meta.manifest.chunks[1].method == api::Method::common_v1);
    const auto& common_chunk = meta.manifest.chunks[1];
    require(common_chunk.stored >= 65U && common_chunk.stored < common_chunk.logical && got.work.common_chunks == 1U &&
            got.work.raw_chunks == 1U && got.work.common_offers == 2U);
    // Unrelated body corruption must not authenticate unselected members.
    auto altered = got.archive;
    altered[api::header_bytes] ^= Byte{1};
    Bytes selected(periodic_bytes.size(), sentinel), tiny_out(3U, sentinel), full(periodic_bytes.size(), sentinel);
    require(api::restore_member(altered, "b/periodic.bin", periodic_bytes.size(), selected, limits, running) ==
                Status::OK &&
            selected == periodic_bytes);
    const std::array<OutputMember, 2U> roster{
        {{"a/tiny.bin", 3U, tiny_out}, {"b/periodic.bin", periodic_bytes.size(), full}}};
    require(api::restore_all(altered, roster, limits, running) == Status::BODY_CRC && tiny_out == Bytes(3U, sentinel) &&
            full == Bytes(periodic_bytes.size(), sentinel));
    // Independent outer digest is not replaced by inner self-reported metadata.
    auto bad_meta = got.archive;
    const auto index_at = api::header_bytes + meta.manifest.payload;
    const auto footer = bad_meta.size() - api::footer_bytes;
    const auto chunks_at = index_at + api::index_prefix_bytes + 2U * api::member_fixed_bytes +
                           meta.manifest.members[0].path_size + meta.manifest.members[1].path_size;
    const auto outer_sha = chunks_at + api::chunk_record_bytes + 32U;
    bad_meta[outer_sha] ^= Byte{1};
    put32(bad_meta, footer + 40U, crc_oracle(View{bad_meta}.subspan(index_at, footer - index_at)));
    put32(bad_meta, footer + 44U, crc_oracle(View{bad_meta}.subspan(footer, 44U)));
    std::ranges::fill(selected, sentinel);
    require(api::restore_member(bad_meta, "b/periodic.bin", periodic_bytes.size(), selected, limits, running) ==
                Status::INNER_INSPECT_OR_META &&
            selected == Bytes(periodic_bytes.size(), sentinel));
    auto broken = got.archive;
    broken[api::header_bytes + common_chunk.offset + 64U] ^= Byte{1};
    require(api::restore_member(broken, "b/periodic.bin", periodic_bytes.size(), selected, limits, running) ==
                Status::INNER_INSPECT_OR_META &&
            selected == Bytes(periodic_bytes.size(), sentinel));
    // Member CRC independently covers the full restored bytes, not just chunks.
    auto bad_member = got.archive;
    const auto first_member_at = index_at + api::index_prefix_bytes;
    bad_member[first_member_at + 24U] ^= Byte{1};
    put32(bad_member, footer + 40U, crc_oracle(View{bad_member}.subspan(index_at, footer - index_at)));
    put32(bad_member, footer + 44U, crc_oracle(View{bad_member}.subspan(footer, 44U)));
    require(api::restore_member(bad_member, "a/tiny.bin", 3U, tiny_out, limits, running) == Status::MEMBER_CRC &&
            tiny_out == Bytes(3U, sentinel));
    return common_chunk.stored;
}
void test_hashes() {
    const auto abc = unhex("616263");
    const auto d = sha::sha256(abc);
    const auto expected = unhex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    require(d && std::ranges::equal(*d, expected));
    const auto empty = sha::sha256({});
    const auto expected_empty = unhex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    require(empty && std::ranges::equal(*empty, expected_empty));
    const auto crc_bytes = unhex("313233343536373839");
    require(crc_oracle(crc_bytes) == 0xcbf43926U);
}
}  // namespace
int main() {
    try {
        test_hashes();
        test_physical();
        writer_golden({{"a", {}}}, gold_empty);
        writer_golden({{"abc.bin", tiny()}}, gold_tiny_raw);
        writer_golden({{"a", {Byte{'X'}}}}, gold_one_fill);
        writer_golden({{"z/raw.bin", short_raw()},
                       {"a/empty.bin", {}},
                       {"b/fill.bin", Bytes(65536U, Byte{'X'})},
                       {"c/tiny.bin", tiny()}},
                      gold_mixed_fill_raw_empty);
        const auto boundary = boundary_pattern();
        auto forced = unhex(gold_boundary_head);
        forced.insert(forced.end(), boundary.begin(), boundary.end());
        const auto suffix = unhex(gold_boundary_tail);
        forced.insert(forced.end(), suffix.begin(), suffix.end());
        require(forced.size() == 65838U);
        full_and_selected(forced, {{"segmented.bin", boundary}});
        Owned empty_many;
        empty_many.reserve(64U);
        for (std::size_t i = 0U; i < 64U; ++i) {
            std::string name = "f00";
            name[1] = static_cast<char>('0' + i / 10U);
            name[2] = static_cast<char>('0' + i % 10U);
            empty_many.push_back({std::move(name), {}});
        }
        writer_golden(empty_many, gold_max_empty_64);
        test_defects();
        test_shapes_and_legacy();
        const auto common_wire = test_common();
        std::cout
            << "ZIP_CLEAN_COMPLETE_FRAME_R0 PASS goldens=6 defects=36 single_bit=234 physical=8 common_wire="
            << common_wire << " checks=" << checks
            << " legacy_raw=YES cold_full=YES cold_selected=YES physical_archive=NO real=NO native=NO default=NO\n";
        return EXIT_SUCCESS;
    } catch (const std::exception&) {
        return EXIT_FAILURE;
    }
}

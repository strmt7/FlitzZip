#include "flzip_raw_fill.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
namespace f = flitzzip::clean_raw_fill;
namespace raw = f::raw;
using f::Byte;
using f::InputMember;
using f::Output;
using f::OutputMember;
using f::Status;
using f::Storage;
using f::View;
using Bytes = std::vector<Byte>;

const std::atomic_bool live{false};
const std::atomic_bool stopped{true};
std::size_t checks = 0U;
std::size_t positive = 0U;
std::size_t malformed = 0U;
std::size_t plan_refused = 0U;
std::size_t restore_refused = 0U;

void require(bool accepted, std::source_location where = std::source_location::current()) {
    ++checks;
    if (!accepted) {
        std::cerr << "RAW_FILL_CHECK line=" << where.line() << " ordinal=" << checks << '\n';
        throw std::runtime_error("raw-fill contract");
    }
}
constexpr std::array<std::uint32_t, 256U> make_crc_table() noexcept {
    std::array<std::uint32_t, 256U> table{};
    for (std::size_t i = 0U; i < table.size(); ++i) {
        auto value = static_cast<std::uint32_t>(i);
        for (std::size_t bit = 0U; bit < 8U; ++bit) {
            value = (value >> 1U) ^ ((value & 1U) != 0U ? 0xedb88320U : 0U);
        }
        table[i] = value;
    }
    return table;
}
constexpr auto crc_table = make_crc_table();
std::uint32_t oracle_crc(View bytes) noexcept {
    std::uint32_t c = 0xffffffffU;
    for (const auto b : bytes) {
        const auto key = (c ^ std::to_integer<std::uint32_t>(b)) & 255U;
        c = crc_table[key] ^ (c >> 8U);
    }
    return c ^ 0xffffffffU;
}
void little(Bytes& bytes, std::uint64_t value, std::size_t n) {
    for (std::size_t i = 0U; i < n; ++i) {
        bytes.push_back(static_cast<Byte>(value & 255U));
        value >>= 8U;
    }
    require(value == 0U);
}
void ascii(Bytes& bytes, std::string_view text) {
    for (const char c : text) {
        bytes.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
    }
}

struct OracleEntry {
    std::string_view path;
    View logical;
    Storage storage;
};

// Independent append-only oracle from the published ordinary index/footer
// specification. No product parser, patch offsets or raw pack is reused.
Bytes oracle(std::span<const OracleEntry> entries, std::uint32_t version) {
    Bytes payload;
    Bytes index;
    ascii(index, "SUZP");
    little(index, version, 4U);
    little(index, entries.size(), 4U);
    for (const auto& entry : entries) {
        const auto start = payload.size();
        const auto wire_size = entry.storage == Storage::raw_bytes ? entry.logical.size() : 0U;
        little(index, entry.path.size(), 2U);
        ascii(index, entry.path);
        little(index, 0U, 1U);
        little(index, entry.logical.size(), 8U);
        little(index, start, 8U);
        little(index, wire_size, 8U);
        little(index, oracle_crc(entry.logical), 4U);
        little(index, entry.logical.empty() ? 0U : 1U, 4U);
        if (!entry.logical.empty()) {
            require(entry.storage != Storage::empty);
            little(index, entry.storage == Storage::fill ? 1U : 0U, 1U);
            little(index, entry.storage == Storage::fill ? std::to_integer<std::uint64_t>(entry.logical.front()) : 0U,
                   1U);
            little(index, entry.logical.size(), 4U);
            little(index, 0U, 8U);
            little(index, wire_size, 4U);
        }
        if (entry.storage == Storage::raw_bytes) {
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

constexpr std::string_view golden_v1_hex =
    "103353555a500100000003000000010061000000000000000000000000000000000000000000000000000000"
    "00000000000001006200030000000000000000000000000000000000000000000000928e828a0100000001a7"
    "0300000000000000000000000000000001006300020000000000000000000000000000000200000000000000"
    "b861cbb40100000000000200000000000000000000000200000053555a460100000002000000000000009c00"
    "000000000000";
Bytes fixed_golden() {
    Bytes out;
    require(golden_v1_hex.size() == 364U);
    for (std::size_t i = 0U; i < golden_v1_hex.size(); i += 2U) {
        const auto digit = [](char c) {
            if (c >= '0' && c <= '9') {
                return static_cast<unsigned>(c - '0');
            }
            require(c >= 'a' && c <= 'f');
            return static_cast<unsigned>(c - 'a') + 10U;
        };
        out.push_back(static_cast<Byte>(digit(golden_v1_hex[i]) * 16U + digit(golden_v1_hex[i + 1U])));
    }
    return out;
}

struct Fixture {
    const Bytes fill{Byte{0xa7}, Byte{0xa7}, Byte{0xa7}};
    const Bytes raw_bytes{Byte{0x10}, Byte{0x33}};
    const std::array<InputMember, 3U> unordered{InputMember{"c", raw_bytes}, InputMember{"a", {}},
                                                InputMember{"b", fill}};
    const std::array<OracleEntry, 3U> ordered{OracleEntry{"a", {}, Storage::empty},
                                              OracleEntry{"b", fill, Storage::fill},
                                              OracleEntry{"c", raw_bytes, Storage::raw_bytes}};
};
struct Targets {
    Bytes fill = Bytes(3U, Byte{0xd5});
    Bytes raw_bytes = Bytes(2U, Byte{0xd5});
    std::array<OutputMember, 3U> roster{OutputMember{"a", 0U, {}}, OutputMember{"b", fill.size(), fill},
                                        OutputMember{"c", raw_bytes.size(), raw_bytes}};
    bool unchanged() const {
        return fill == Bytes(3U, Byte{0xd5}) && raw_bytes == Bytes(2U, Byte{0xd5});
    }
    bool exact(const Fixture& fixture) const {
        return fill == fixture.fill && raw_bytes == fixture.raw_bytes;
    }
};

void full_refusal(View archive, Status expected, std::size_t budget = f::restore_named,
                  const std::atomic_bool& stop = live) {
    Targets out;
    require(f::restore_all(archive, out.roster, budget, stop) == expected && out.unchanged());
    ++restore_refused;
}
void member_refusal(View archive, std::string_view path, std::size_t n, Status expected,
                    std::size_t budget = f::restore_named, const std::atomic_bool& stop = live) {
    Bytes out(n, Byte{0xd5});
    const auto before = out;
    require(f::restore_member(archive, path, n, out, budget, stop) == expected && out == before);
    ++restore_refused;
}
void plan_refusal(std::span<const InputMember> input, Status expected, std::size_t budget = f::pack_named,
                  const std::atomic_bool& stop = live) {
    const auto result = f::pack(input, budget, stop);
    require(result.status == expected && result.archive.empty());
    ++plan_refused;
}
void malformed_control(View wire, std::size_t at, Byte value, Status expected) {
    Bytes changed(wire.begin(), wire.end());
    require(at < changed.size() && changed[at] != value);
    changed[at] = value;
    const auto result = f::inspect_metadata(changed, f::inspect_named, live);
    require(result.status == expected && result.manifest.count == 0U);
    full_refusal(changed, expected);
    ++malformed;
}

void geometry_controls(View wire) {
    // Independent positions in this tiny oracle: payload 2, index 156,
    // entry starts 14,50,104, descriptor starts 86,140, footer starts 158.
    require(wire.size() == 182U);
    constexpr std::size_t a = 14U, b = 50U, c = 104U, bb = 86U, cc = 140U, footer = 158U;
    malformed_control(wire, footer, Byte{'X'}, Status::framing);
    malformed_control(wire, footer + 4U, Byte{2}, Status::version);
    malformed_control(wire, footer + 4U, Byte{3}, Status::version);
    malformed_control(wire, footer + 8U, Byte{3}, Status::shape);
    malformed_control(wire, footer + 16U, Byte{155}, Status::shape);
    malformed_control(wire, 2U, Byte{'X'}, Status::framing);
    malformed_control(wire, 6U, Byte{3}, Status::version);
    malformed_control(wire, 10U, Byte{0}, Status::shape);
    malformed_control(wire, 10U, Byte{65}, Status::shape);
    malformed_control(wire, a, Byte{255}, Status::shape);
    malformed_control(wire, a + 2U, Byte{'/'}, Status::shape);
    malformed_control(wire, b + 2U, Byte{'a'}, Status::shape);
    malformed_control(wire, a + 2U, Byte{'z'}, Status::shape);
    malformed_control(wire, a + 3U, Byte{1}, Status::shape);
    malformed_control(wire, a + 28U, Byte{1}, Status::shape);
    malformed_control(wire, a + 32U, Byte{1}, Status::shape);
    malformed_control(wire, b + 20U, Byte{1}, Status::shape);
    malformed_control(wire, b + 4U, Byte{0}, Status::shape);
    malformed_control(wire, bb, Byte{2}, Status::shape);
    malformed_control(wire, bb + 2U, Byte{4}, Status::shape);
    malformed_control(wire, bb + 6U, Byte{1}, Status::shape);
    malformed_control(wire, bb + 14U, Byte{1}, Status::shape);
    malformed_control(wire, c + 12U, Byte{1}, Status::shape);
    malformed_control(wire, c + 20U, Byte{1}, Status::shape);
    malformed_control(wire, cc + 1U, Byte{1}, Status::shape);
    malformed_control(wire, cc + 14U, Byte{0}, Status::shape);
    auto truncated = Bytes(wire.begin(), wire.end() - 1);
    require(f::inspect_metadata(truncated, f::inspect_named, live).status != Status::ok);
    ++malformed;
    auto trailing = Bytes(wire.begin(), wire.end());
    trailing.push_back(Byte{0});
    require(f::inspect_metadata(trailing, f::inspect_named, live).status != Status::ok);
    ++malformed;
}

void admission_controls(const Fixture& fixture) {
    plan_refusal({}, Status::input);
    plan_refusal(fixture.unordered, Status::budget, f::pack_named - 1U);
    plan_refusal(fixture.unordered, Status::stopped, f::pack_named, stopped);
    auto invalid = fixture.unordered;
    invalid[0].path = "../escape";
    plan_refusal(invalid, Status::input);
    invalid = fixture.unordered;
    invalid[0].path = "B";
    plan_refusal(invalid, Status::input);
    invalid = fixture.unordered;
    invalid[0].path = "b/child";
    plan_refusal(invalid, Status::input);
    Bytes large(raw::max_member + 1U);
    invalid = fixture.unordered;
    invalid[0].bytes = large;
    plan_refusal(invalid, Status::input);
    std::array<InputMember, raw::max_members + 1U> too_many{};
    plan_refusal(too_many, Status::input);
    std::array<std::array<char, 3U>, 17U> paths{};
    std::array<InputMember, 17U> over{};
    for (std::size_t i = 0U; i < over.size(); ++i) {
        paths[i] = {'f', static_cast<char>('0' + i / 10U), static_cast<char>('0' + i % 10U)};
        over[i] = {{paths[i].data(), paths[i].size()}, View(large).first(raw::max_member)};
    }
    plan_refusal(over, Status::input);
    std::atomic_bool flag{false};
    const auto flag_body = std::as_bytes(std::span<const std::atomic_bool>(&flag, 1U));
    const std::array<InputMember, 1U> body_alias{InputMember{"ordinary", flag_body}};
    plan_refusal(body_alias, Status::overlap, f::pack_named, flag);
    const std::string_view flag_name(reinterpret_cast<const char*>(&flag), sizeof(flag));
    const std::array<InputMember, 1U> name_alias{InputMember{flag_name, {}}};
    plan_refusal(name_alias, Status::overlap, f::pack_named, flag);
    require(!flag.load());
}

void cold_controls(const Fixture& fixture, const Bytes& wire) {
    // Corrupt unselected Raw bytes, then prove a selected Fill still restores.
    auto damaged = wire;
    damaged[0] ^= Byte{1};
    require(f::inspect_metadata(damaged, f::inspect_named, live).status == Status::ok);
    require(f::verify_all(damaged, f::restore_named, live) == Status::crc);
    full_refusal(damaged, Status::crc);
    member_refusal(damaged, "c", 2U, Status::crc);
    Bytes fill_out(3U, Byte{0xd5});
    require(f::restore_member(damaged, "b", fill_out.size(), fill_out, f::restore_named, live) == Status::ok &&
            fill_out == fixture.fill);
    ++positive;
    // Alter only Fill value; metadata still admits it and the decoded CRC refuses.
    damaged = wire;
    damaged[87U] ^= Byte{1};
    require(f::inspect_metadata(damaged, f::inspect_named, live).status == Status::ok);
    full_refusal(damaged, Status::crc);
    member_refusal(damaged, "b", 3U, Status::crc);
    Bytes raw_out(2U, Byte{0xd5});
    require(f::restore_member(damaged, "c", raw_out.size(), raw_out, f::restore_named, live) == Status::ok &&
            raw_out == fixture.raw_bytes);
    ++positive;
    member_refusal(wire, "missing", 3U, Status::roster);
    member_refusal(wire, "b", 2U, Status::roster);
    member_refusal(wire, "b", 3U, Status::budget, f::restore_named - 1U);
    member_refusal(wire, "b", 3U, Status::stopped, f::restore_named, stopped);
    full_refusal(wire, Status::budget, f::restore_named - 1U);
    full_refusal(wire, Status::stopped, f::restore_named, stopped);
    Targets out;
    require(f::restore_all(wire, std::span<const OutputMember>(out.roster).first(2U), f::restore_named, live) ==
                Status::roster &&
            out.unchanged());
    ++restore_refused;
    std::swap(out.roster[1], out.roster[2]);
    require(f::restore_all(wire, out.roster, f::restore_named, live) == Status::roster && out.unchanged());
    ++restore_refused;
    std::swap(out.roster[1], out.roster[2]);
    out.roster[2].expected_size = 3U;
    require(f::restore_all(wire, out.roster, f::restore_named, live) == Status::roster && out.unchanged());
    ++restore_refused;
    out.roster[2].expected_size = 2U;
    out.roster[2].bytes = Output(out.fill).first(2U);
    require(f::restore_all(wire, out.roster, f::restore_named, live) == Status::overlap && out.unchanged());
    ++restore_refused;
    auto alias = wire;
    const auto before = alias;
    require(f::restore_member(alias, "c", 2U, Output(alias).first(2U), f::restore_named, live) == Status::overlap &&
            alias == before);
    ++restore_refused;
    Targets descriptors_out;
    auto descriptors = std::as_writable_bytes(std::span<OutputMember>(descriptors_out.roster));
    descriptors_out.roster[2].bytes = descriptors.first(2U);
    const Bytes descriptors_before(descriptors.begin(), descriptors.end());
    require(f::restore_all(wire, descriptors_out.roster, f::restore_named, live) == Status::overlap &&
            std::equal(descriptors.begin(), descriptors.end(), descriptors_before.begin(), descriptors_before.end()) &&
            descriptors_out.unchanged());
    ++restore_refused;
    Bytes name_out{Byte{'b'}, Byte{0xd5}, Byte{0xd5}};
    const auto name_before = name_out;
    const std::string_view name_alias(reinterpret_cast<const char*>(name_out.data()), 1U);
    require(f::restore_member(wire, name_alias, 3U, name_out, f::restore_named, live) == Status::overlap &&
            name_out == name_before);
    ++restore_refused;
    Targets shared_names;
    shared_names.fill[0] = Byte{'c'};
    shared_names.roster[2].path = {reinterpret_cast<const char*>(shared_names.fill.data()), 1U};
    const auto shared_before = shared_names.fill;
    const auto raw_before = shared_names.raw_bytes;
    require(f::restore_all(wire, shared_names.roster, f::restore_named, live) == Status::overlap &&
            shared_names.fill == shared_before && shared_names.raw_bytes == raw_before);
    ++restore_refused;
    std::atomic_bool flag{false};
    auto flag_bytes = std::as_writable_bytes(std::span<std::atomic_bool>(&flag, 1U));
    require(f::restore_member(wire, "b", flag_bytes.size(), flag_bytes, f::restore_named, flag) == Status::overlap);
    ++restore_refused;
    require(f::inspect_metadata(flag_bytes, f::inspect_named, flag).status == Status::overlap);
    Targets stop_out;
    stop_out.roster[2].bytes = flag_bytes;
    require(f::restore_all(wire, stop_out.roster, f::restore_named, flag) == Status::overlap && stop_out.unchanged());
    ++restore_refused;
    stop_out.roster[2].bytes = stop_out.raw_bytes;
    stop_out.roster[2].path = {reinterpret_cast<const char*>(&flag), sizeof(flag)};
    require(f::restore_all(wire, stop_out.roster, f::restore_named, flag) == Status::overlap && stop_out.unchanged());
    ++restore_refused;
    require(!flag.load());
}

void tiny_and_raw_controls() {
    const std::array<Byte, 1U> zero{Byte{0}};
    const std::array<Byte, 1U> high{Byte{255}};
    const std::array<InputMember, 2U> input{InputMember{"a", zero}, InputMember{"b", high}};
    const std::array<OracleEntry, 2U> expected{OracleEntry{"a", zero, Storage::fill},
                                               OracleEntry{"b", high, Storage::fill}};
    const auto packed = f::pack(input, f::pack_named, live);
    const auto raw_packed = raw::pack(input);
    require(packed.status == Status::ok && raw_packed.status == raw::Status::ok &&
            packed.archive == oracle(expected, 1U) && packed.archive.size() + 2U == raw_packed.archive.size());
    const auto inspected = f::inspect_metadata(packed.archive, f::inspect_named, live);
    require(inspected.status == Status::ok && inspected.manifest.payload == 0U &&
            inspected.manifest.entries[0].fill == Byte{0} && inspected.manifest.entries[1].fill == Byte{255});
    std::array<Byte, 1U> a{Byte{0xd5}}, b{Byte{0xd5}};
    const std::array<OutputMember, 2U> output{OutputMember{"a", 1U, a}, OutputMember{"b", 1U, b}};
    require(f::restore_all(packed.archive, output, f::restore_named, live) == Status::ok && a == zero && b == high);
    ++positive;
    const Bytes irregular{Byte{0x01}, Byte{0x02}, Byte{0x01}};
    const Bytes other{Byte{0xff}, Byte{0x00}};
    const std::array<InputMember, 3U> raw_input{InputMember{"z", irregular}, InputMember{"a", {}},
                                                InputMember{"b", other}};
    const auto all_raw = f::pack(raw_input, f::pack_named, live);
    const auto prior = raw::pack(raw_input);
    require(all_raw.status == Status::ok && prior.status == raw::Status::ok && all_raw.archive == prior.archive &&
            f::verify_all(all_raw.archive, f::restore_named, live) == Status::ok);
    ++positive;
}

void maximum_roster() {
    static_assert(raw::max_logical == 16U * raw::max_member && raw::max_members == 64U);
    Bytes source(raw::max_logical);
    Bytes restored(raw::max_logical, Byte{0xd5});
    std::array<std::array<char, 3U>, raw::max_members> paths{};
    std::array<InputMember, raw::max_members> input{};
    std::array<OutputMember, raw::max_members> outputs{};
    for (std::size_t i = 0U; i < input.size(); ++i) {
        paths[i] = {'f', static_cast<char>('0' + i / 10U), static_cast<char>('0' + i % 10U)};
        const auto name = std::string_view(paths[i].data(), paths[i].size());
        if (i < 16U) {
            const auto body = Output(source).subspan(i * raw::max_member, raw::max_member);
            std::fill(body.begin(), body.end(), static_cast<Byte>((i * 13U + 1U) & 255U));
            input[i] = {name, body};
            outputs[i] = {name, raw::max_member, Output(restored).subspan(i * raw::max_member, raw::max_member)};
        } else {
            input[i] = {name, {}};
            outputs[i] = {name, 0U, {}};
        }
    }
    const auto packed = f::pack(input, f::pack_named, live);
    require(packed.status == Status::ok && packed.archive.size() == 2756U);
    const auto inspected = f::inspect_metadata(packed.archive, f::inspect_named, live);
    require(inspected.status == Status::ok && inspected.manifest.payload == 0U &&
            inspected.manifest.logical == raw::max_logical && inspected.manifest.count == raw::max_members &&
            inspected.manifest.index_bytes == 2732U);
    require(f::restore_all(packed.archive, outputs, f::restore_named, live) == Status::ok && restored == source);
    ++positive;
}

// Preserve the independent golden payload and rebuild only internally consistent
// index extents. Malformed third-record cuts must never modify caller output.
void framing_boundary_controls(View wire) {
    require(wire.size() == 182U);
    const auto index_prefix = [&](std::size_t length, bool trailing = false) {
        require(length >= 120U && length <= 156U);
        Bytes result(wire.begin(), wire.begin() + static_cast<std::ptrdiff_t>(2U + length));
        if (trailing) {
            result.push_back(Byte{0});
        }
        ascii(result, "SUZF");
        little(result, 1U, 4U);
        little(result, 2U, 8U);
        little(result, length + (trailing ? 1U : 0U), 8U);
        return result;
    };
    const auto rejected = [&](View bad, Status expected) {
        require(f::inspect_metadata(bad, f::inspect_named, live).status == expected);
        require(f::verify_all(bad, f::inspect_named, live) == expected);
        Targets target;
        require(f::restore_all(bad, target.roster, f::restore_named, live) == expected && target.unchanged());
    };
    for (std::size_t cut = 120U; cut < 156U; ++cut) {
        rejected(index_prefix(cut), Status::framing);
    }
    auto long_path = index_prefix(120U);
    long_path[104U] = Byte{240};
    long_path[105U] = Byte{0};
    rejected(long_path, Status::shape);
    Bytes non_ascii(wire.begin(), wire.end());
    non_ascii[16U] = Byte{0x80};
    rejected(non_ascii, Status::shape);
    rejected(index_prefix(156U, true), Status::framing);
    require(f::inspect_metadata(wire, f::inspect_named - 1U, live).status == Status::budget);
    require(f::verify_all(wire, f::inspect_named - 1U, live) == Status::budget);
    require(f::inspect_metadata({}, f::inspect_named, live).status == Status::framing);
    require(f::verify_all({}, f::inspect_named, live) == Status::framing);
    Bytes output(3U, Byte{0xd5});
    require(f::restore_member(wire, "b", 2U, output, f::restore_named, live) == Status::roster &&
            output == Bytes(3U, Byte{0xd5}));
    require(f::restore_all(wire, {}, f::restore_named, live) == Status::roster);
    const std::array<OutputMember, raw::max_members + 1U> too_many{};
    require(f::restore_all(wire, too_many, f::restore_named, live) == Status::roster);
}

}  // namespace

int main() {
    try {
        Fixture fixture;
        admission_controls(fixture);
        const auto wire = oracle(fixture.ordered, 1U);
        require(wire == fixed_golden() && oracle_crc(fixture.fill) == 0x8a828e92U &&
                oracle_crc(fixture.raw_bytes) == 0xb4cb61b8U);
        const auto packed = f::pack(fixture.unordered, f::pack_named, live);
        const auto old = raw::pack(fixture.unordered);
        require(packed.status == Status::ok && packed.archive == wire && packed.archive.size() == 182U &&
                old.status == raw::Status::ok && old.archive.size() == 185U);
        const auto inspected = f::inspect_metadata(wire, f::inspect_named, live);
        require(inspected.status == Status::ok && inspected.manifest.version == 1U && inspected.manifest.count == 3U &&
                inspected.manifest.payload == 2U && inspected.manifest.logical == 5U &&
                inspected.manifest.index_bytes == 156U);
        require(inspected.manifest.entries[0].storage == Storage::empty &&
                inspected.manifest.entries[1].storage == Storage::fill &&
                inspected.manifest.entries[1].fill == Byte{0xa7} &&
                inspected.manifest.entries[2].storage == Storage::raw_bytes);
        require(f::verify_all(wire, f::restore_named, live) == Status::ok);
        Targets out;
        require(f::restore_all(wire, out.roster, f::restore_named, live) == Status::ok && out.exact(fixture));
        ++positive;
        const auto v3 = oracle(fixture.ordered, 3U);
        auto v3_golden = fixed_golden();
        v3_golden[6U] = Byte{3};
        v3_golden[162U] = Byte{3};
        require(v3 == v3_golden && f::inspect_metadata(v3, f::inspect_named, live).manifest.version == 3U);
        Targets v3_out;
        require(f::restore_all(v3, v3_out.roster, f::restore_named, live) == Status::ok && v3_out.exact(fixture));
        ++positive;
        Bytes selected(3U, Byte{0xd5});
        require(f::restore_member(v3, "b", selected.size(), selected, f::restore_named, live) == Status::ok &&
                selected == fixture.fill);
        require(f::restore_member(v3, "a", 0U, {}, f::restore_named, live) == Status::ok);
        ++positive;
        auto reversed = fixture.unordered;
        std::reverse(reversed.begin(), reversed.end());
        const auto repeat = f::pack(reversed, f::pack_named, live);
        require(repeat.status == Status::ok && repeat.archive == packed.archive);
        ++positive;
        geometry_controls(wire);
        cold_controls(fixture, wire);
        tiny_and_raw_controls();
        maximum_roster();
        require(positive == 9U && malformed == 28U && plan_refused == 11U && restore_refused == 47U);
        std::cout << "RAW_FILL_V1_V3 positive=" << positive << " malformed=" << malformed
                  << " plan_refused=" << plan_refused << " restore_refused=" << restore_refused << " checks=" << checks
                  << " golden=182 raw=185 maximum=2756 logical_max=1048576"
                  << " named=" << f::pack_named << "/" << f::restore_named << " new_wire=NO default=NO\n";
        const std::size_t baseline_checks = checks;
        framing_boundary_controls(wire);
        if (checks - baseline_checks != 277U) {
            return 1;
        }
        std::cout << "RAW_FILL_FRAMING_BOUNDARY_SUPPLEMENT checks=" << checks - baseline_checks
                  << " field_cuts=36 malformed_names=2 trailing_index=1 outputs_unchanged=YES new_wire=NO\n";
        return 0;
    } catch (const std::exception&) {
        return 1;
    }
}

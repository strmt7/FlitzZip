#include "flzip_compression_plan.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
namespace c = flitzzip::clean_compression;
namespace raw = c::raw;
namespace block = c::common;
using c::Byte;
using c::InputMember;
using c::Output;
using c::OutputMember;
using c::Status;
using c::Storage;
using c::View;
using Bytes = std::vector<Byte>;

const std::atomic_bool running{false};
const std::atomic_bool stopped{true};
std::size_t checks = 0U;
std::size_t positive = 0U;
std::size_t plan_refused = 0U;
std::size_t shape_refused = 0U;
std::size_t restore_refused = 0U;

void require(bool accepted, std::source_location where = std::source_location::current()) {
    ++checks;
    if (!accepted) {
        std::cerr << "CLEAN_COMPRESS_CHECK line=" << where.line() << " ordinal=" << checks << '\n';
        throw std::runtime_error("compression-plan contract");
    }
}
std::string_view name(const c::Entry& entry) {
    return {entry.path.data(), entry.path_size};
}
Bytes pattern(std::size_t n) {
    Bytes out(n);
    for (std::size_t i = 0U; i < out.size(); ++i) {
        out[i] = static_cast<Byte>(((i % 19U) * 29U + 37U) & 255U);
    }
    return out;
}
void refuse_plan(std::span<const InputMember> members, std::size_t budget, const std::atomic_bool& stop,
                 Status expected) {
    const auto result = c::plan(members, budget, stop);
    require(result.status == expected && result.receipt == c::Receipt{} && result.bodies.empty());
    ++plan_refused;
}

struct Fixture {
    Bytes periodic = pattern(8192U);
    Bytes tiny{Byte{0x71}, Byte{0xf6}, Byte{0x02}};
    Bytes short_raw{Byte{0x23}, Byte{0x89}, Byte{0x17}, Byte{0xa4}, Byte{0x5b}};
    std::array<InputMember, 4U> input{
        InputMember{"z/raw.bin", short_raw}, InputMember{"c/tiny.bin", tiny},
        InputMember{"a/empty.bin", {}}, InputMember{"b/periodic.bin", periodic}};
};

struct Outputs {
    Bytes periodic = Bytes(8192U, Byte{0xd5});
    Bytes tiny = Bytes(3U, Byte{0xd5});
    Bytes short_raw = Bytes(5U, Byte{0xd5});
    std::array<OutputMember, 4U> list{OutputMember{"a/empty.bin", 0U, {}},
                                      OutputMember{"b/periodic.bin", periodic.size(), periodic},
                                      OutputMember{"c/tiny.bin", tiny.size(), tiny},
                                      OutputMember{"z/raw.bin", short_raw.size(), short_raw}};
    bool unchanged() const {
        const auto all_marker = [](View bytes) {
            return std::all_of(bytes.begin(), bytes.end(), [](Byte value) { return value == Byte{0xd5}; });
        };
        return all_marker(periodic) && all_marker(tiny) && all_marker(short_raw);
    }
    bool equals(const Fixture& fixture) const {
        return periodic == fixture.periodic && tiny == fixture.tiny && short_raw == fixture.short_raw;
    }
};

void shape_refusal(c::Receipt receipt, View bodies) {
    Outputs out;
    require(c::restore_all(receipt, bodies, out.list, c::restore_named, running) == Status::shape && out.unchanged());
    ++shape_refused;
}

void whole_refusal(const c::Receipt& receipt, View bodies, Status status) {
    Outputs out;
    require(c::restore_all(receipt, bodies, out.list, c::restore_named, running) == status && out.unchanged());
    ++restore_refused;
}

void selected_refusal(const c::Receipt& receipt, View bodies, std::string_view path, std::size_t size, Status status,
                      const std::atomic_bool& stop = running, std::size_t budget = c::restore_named) {
    Bytes out(size, Byte{0xd5});
    const auto before = out;
    require(c::restore_member(receipt, bodies, path, size, out, budget, stop) == status && out == before);
    ++restore_refused;
}

void fixed_shape_controls(const c::Receipt& receipt, View bodies) {
    auto changed = receipt;
    changed.count = 0U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.count = raw::max_members + 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.logical = raw::max_logical + 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.stored += 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.ordinary_framing += 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.raw_complete_price += 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.candidate_price -= 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[0].path_size = raw::max_path + 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[0].path_size = 0U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[0].path.back() = 'x';
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[0].path[0] = '/';
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].offset += 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].stored = changed.entries[1].logical + 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[0].crc = 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[0].storage = Storage::raw_bytes;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].storage = static_cast<Storage>(91);
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].meta.codec = block::Codec::raw;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].meta.codec = static_cast<block::Codec>(91U);
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].meta.logical += 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[1].meta.body = static_cast<std::uint32_t>(block::maximum + 1U);
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[2].meta.logical = 3U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[4].path_size = 1U;
    shape_refusal(changed, bodies);
    changed = receipt;
    changed.entries[2].path[0] = 'Z';  // Order/alias/path grammar are checked by the existing Raw admission.
    shape_refusal(changed, bodies);
    shape_refusal(receipt, bodies.first(bodies.size() - 1U));
}

void fixed_plan_controls(const Fixture& fixture) {
    refuse_plan({}, c::plan_named, running, Status::input);
    refuse_plan(fixture.input, c::plan_named - 1U, running, Status::budget);
    refuse_plan(fixture.input, c::plan_named, stopped, Status::stopped);
    auto invalid = fixture.input;
    invalid[0].path = "../escape";
    refuse_plan(invalid, c::plan_named, running, Status::input);
    invalid = fixture.input;
    invalid[0].path = "C/tiny.bin";
    refuse_plan(invalid, c::plan_named, running, Status::input);
    invalid = fixture.input;
    invalid[0].path = "c";
    refuse_plan(invalid, c::plan_named, running, Status::input);
    Bytes too_large(raw::max_member + 1U);
    invalid = fixture.input;
    invalid[0].bytes = too_large;
    refuse_plan(invalid, c::plan_named, running, Status::input);
    std::array<InputMember, raw::max_members + 1U> too_many{};
    refuse_plan(too_many, c::plan_named, running, Status::input);
    // A logical-total overflow, without a provider call: seventeen individually
    // valid maximum-member views. Only the path and extent admission is tested.
    Bytes large(raw::max_member);
    std::array<std::array<char, 3U>, 17U> paths{};
    std::array<InputMember, 17U> inputs{};
    for (std::size_t i = 0U; i < inputs.size(); ++i) {
        paths[i] = {'f', static_cast<char>('0' + i / 10U), static_cast<char>('0' + i % 10U)};
        inputs[i] = {std::string_view(paths[i].data(), paths[i].size()), large};
    }
    refuse_plan(inputs, c::plan_named, running, Status::input);
    std::atomic_bool live{false};
    const auto flag = std::as_bytes(std::span<const std::atomic_bool>(&live, 1U));
    const std::array<InputMember, 1U> stop_body{InputMember{"ordinary.bin", flag}};
    refuse_plan(stop_body, c::plan_named, live, Status::overlap);
    const std::string_view stop_path(reinterpret_cast<const char*>(&live), sizeof(live));
    const std::array<InputMember, 1U> stop_name{InputMember{stop_path, {}}};
    refuse_plan(stop_name, c::plan_named, live, Status::overlap);
    require(!live.load());
}

void fixed_restore_controls(const Fixture& fixture, const c::Receipt& receipt, const Bytes& bodies) {
    auto corrupt = bodies;
    corrupt[receipt.entries[1].offset + receipt.entries[1].stored - 1U] ^= Byte{1};
    whole_refusal(receipt, corrupt, Status::codec);
    selected_refusal(receipt, corrupt, "b/periodic.bin", fixture.periodic.size(), Status::codec);
    // A selected cold restore does not claim integrity of unselected bodies.
    Bytes selected(fixture.tiny.size(), Byte{0xd5});
    require(c::restore_member(receipt, corrupt, "c/tiny.bin", selected.size(), selected, c::restore_named, running) ==
                Status::ok &&
            selected == fixture.tiny);
    ++positive;
    corrupt = bodies;
    corrupt[receipt.entries[2].offset] ^= Byte{1};
    whole_refusal(receipt, corrupt, Status::crc);
    selected_refusal(receipt, corrupt, "c/tiny.bin", fixture.tiny.size(), Status::crc);
    auto changed = receipt;
    changed.entries[1].meta.digest[0] ^= Byte{1};
    whole_refusal(changed, bodies, Status::codec);
    changed = receipt;
    changed.entries[1].crc ^= 1U;
    whole_refusal(changed, bodies, Status::crc);
    selected_refusal(receipt, bodies, "missing.bin", 3U, Status::roster);
    selected_refusal(receipt, bodies, "c/tiny.bin", 4U, Status::roster);
    selected_refusal(receipt, bodies, "c/tiny.bin", 3U, Status::stopped, stopped);
    selected_refusal(receipt, bodies, "c/tiny.bin", 3U, Status::budget, running, c::restore_named - 1U);
    Outputs out;
    require(c::restore_all(receipt, bodies, out.list, c::restore_named - 1U, running) == Status::budget &&
            out.unchanged());
    ++restore_refused;
    require(c::restore_all(receipt, bodies, out.list, c::restore_named, stopped) == Status::stopped && out.unchanged());
    ++restore_refused;
    require(c::restore_all(receipt, bodies, std::span<const OutputMember>(out.list).first(3U), c::restore_named,
                           running) == Status::roster &&
            out.unchanged());
    ++restore_refused;
    std::swap(out.list[1], out.list[2]);
    require(c::restore_all(receipt, bodies, out.list, c::restore_named, running) == Status::roster && out.unchanged());
    ++restore_refused;
    std::swap(out.list[1], out.list[2]);
    out.list[2].expected_size += 1U;
    require(c::restore_all(receipt, bodies, out.list, c::restore_named, running) == Status::roster && out.unchanged());
    ++restore_refused;
    out.list[2].expected_size -= 1U;
    out.list[2].bytes = Output(out.periodic).first(out.tiny.size());
    require(c::restore_all(receipt, bodies, out.list, c::restore_named, running) == Status::overlap && out.unchanged());
    ++restore_refused;
    auto alias = bodies;
    const auto before = alias;
    const auto alias_output = Output(alias).first(fixture.tiny.size());
    require(c::restore_member(receipt, alias, "c/tiny.bin", fixture.tiny.size(), alias_output,
                              c::restore_named, running) == Status::overlap &&
            alias == before);
    ++restore_refused;
    auto receipt_alias = receipt;
    const auto receipt_output = std::as_writable_bytes(std::span<c::Receipt>(&receipt_alias, 1U)).first(3U);
    require(c::restore_member(receipt_alias, bodies, "c/tiny.bin", 3U, receipt_output, c::restore_named, running) ==
                Status::overlap &&
            receipt_alias == receipt);
    ++restore_refused;
    Outputs descriptors_out;
    auto descriptors = std::as_writable_bytes(std::span<OutputMember>(descriptors_out.list));
    descriptors_out.list[2].bytes = descriptors.first(3U);
    const Bytes descriptors_before(descriptors.begin(), descriptors.end());
    require(c::restore_all(receipt, bodies, descriptors_out.list, c::restore_named, running) == Status::overlap &&
            std::equal(descriptors.begin(), descriptors.end(), descriptors_before.begin(), descriptors_before.end()) &&
            descriptors_out.unchanged());
    ++restore_refused;
    std::atomic_bool live{false};
    const auto flag = std::as_writable_bytes(std::span<std::atomic_bool>(&live, 1U));
    require(c::restore_member(receipt, bodies, "missing.bin", flag.size(), flag, c::restore_named, live) ==
            Status::overlap);
    ++restore_refused;
    Outputs live_out;
    require(c::restore_all(receipt, flag, live_out.list, c::restore_named, live) == Status::overlap &&
            live_out.unchanged());
    ++restore_refused;
    live_out.list[2].bytes = flag;
    require(c::restore_all(receipt, bodies, live_out.list, c::restore_named, live) == Status::overlap &&
            live_out.unchanged());
    ++restore_refused;
    live_out.list[2].bytes = live_out.tiny;
    live_out.list[2].path = {reinterpret_cast<const char*>(&live), sizeof(live)};
    require(c::restore_all(receipt, bodies, live_out.list, c::restore_named, live) == Status::overlap &&
            live_out.unchanged());
    ++restore_refused;
    require(!live.load());
    const std::string_view live_name(reinterpret_cast<const char*>(&live), sizeof(live));
    Bytes live_selected(fixture.tiny.size(), Byte{0xd5});
    const auto live_before = live_selected;
    require(c::restore_member(receipt, flag, "c/tiny.bin", live_selected.size(), live_selected,
                              c::restore_named, live) ==
                Status::overlap &&
            live_selected == live_before);
    ++restore_refused;
    require(c::restore_member(receipt, bodies, live_name, live_selected.size(), live_selected,
                              c::restore_named, live) ==
                Status::overlap &&
            live_selected == live_before);
    ++restore_refused;
    require(!live.load());
    Bytes path_output(fixture.periodic.size(), Byte{0xd5});
    constexpr std::string_view expected = "b/periodic.bin";
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        path_output[i] = static_cast<Byte>(static_cast<unsigned char>(expected[i]));
    }
    const auto path_before = path_output;
    const std::string_view shared_name(reinterpret_cast<const char*>(path_output.data()), expected.size());
    require(c::restore_member(receipt, bodies, shared_name, path_output.size(), path_output,
                              c::restore_named, running) ==
                Status::overlap &&
            path_output == path_before);
    ++restore_refused;
    Outputs shared_paths;
    constexpr std::string_view other = "c/tiny.bin";
    for (std::size_t i = 0U; i < other.size(); ++i) {
        shared_paths.periodic[i] = static_cast<Byte>(static_cast<unsigned char>(other[i]));
    }
    const auto shared_before = shared_paths.periodic;
    const auto tiny_before = shared_paths.tiny;
    const auto raw_before = shared_paths.short_raw;
    shared_paths.list[2].path = {reinterpret_cast<const char*>(shared_paths.periodic.data()), other.size()};
    require(c::restore_all(receipt, bodies, shared_paths.list, c::restore_named, running) == Status::overlap &&
            shared_paths.periodic == shared_before && shared_paths.tiny == tiny_before &&
            shared_paths.short_raw == raw_before);
    ++restore_refused;
}

void maximum_empty_roster() {
    std::array<std::array<char, 3U>, raw::max_members> paths{};
    std::array<InputMember, raw::max_members> input{};
    std::array<OutputMember, raw::max_members> outputs{};
    for (std::size_t i = 0U; i < input.size(); ++i) {
        paths[i] = {'e', static_cast<char>('0' + i / 10U), static_cast<char>('0' + i % 10U)};
        const auto path = std::string_view(paths[i].data(), paths[i].size());
        input[i] = {path, {}};
        outputs[i] = {path, 0U, {}};
    }
    const auto result = c::plan(input, c::plan_named, running);
    require(result.status == Status::ok && result.receipt.count == raw::max_members && result.bodies.empty() &&
            result.receipt.logical == 0U && result.receipt.stored == 0U);
    const auto quote = 12U + 64U * (35U + 3U) + 24U;
    require(result.receipt.raw_complete_price == quote && result.receipt.candidate_price == quote);
    require(c::restore_all(result.receipt, result.bodies, outputs, c::restore_named, running) == Status::ok);
    ++positive;
}

}  // namespace

int main() {
    try {
        require(!c::strict_common(0U, 0U) && !c::strict_common(64U, 64U) && !c::strict_common(100U, 100U) &&
                !c::strict_common(100U, 101U) && !c::strict_common(100U, 63U) && c::strict_common(100U, 99U) &&
                !c::strict_common(raw::max_member + 1U, 99U));
        Fixture fixture;
        fixed_plan_controls(fixture);
        const auto raw_plan = raw::pack(fixture.input);
        require(raw_plan.status == raw::Status::ok);
        const auto raw_shape = raw::inspect_metadata(raw_plan.archive);
        require(raw_shape.status == raw::Status::ok);
        const auto plan = c::plan(fixture.input, c::plan_named, running);
        require(plan.status == Status::ok);
        const auto receipt = plan.receipt;
        const auto cold = plan.bodies;
        require(receipt.count == 4U && receipt.logical == 8200U && receipt.stored == cold.size());
        require(receipt.raw_complete_price == raw_plan.archive.size() &&
                receipt.ordinary_framing == raw_shape.manifest.index_bytes + raw::footer_bytes &&
                receipt.candidate_price == receipt.ordinary_framing + cold.size() &&
                receipt.candidate_price < receipt.raw_complete_price);
        require(name(receipt.entries[0]) == "a/empty.bin" && receipt.entries[0].storage == Storage::empty &&
                name(receipt.entries[1]) == "b/periodic.bin" && receipt.entries[1].storage == Storage::common_v1 &&
                name(receipt.entries[2]) == "c/tiny.bin" && receipt.entries[2].storage == Storage::raw_bytes &&
                name(receipt.entries[3]) == "z/raw.bin" && receipt.entries[3].storage == Storage::raw_bytes);
        for (std::size_t i = 0U; i < receipt.count; ++i) {
            require(receipt.entries[i].crc == raw_shape.manifest.entries[i].crc);
        }
        Bytes independent(fixture.periodic.size() + block::fixed);
        const auto offer = block::encode(fixture.periodic, independent, block::encode_named, running);
        const auto actual = View(cold).subspan(receipt.entries[1].offset, receipt.entries[1].stored);
        require(offer.status == block::Status::ok && offer.meta == receipt.entries[1].meta &&
                offer.written == receipt.entries[1].stored && offer.written < fixture.periodic.size() &&
                std::equal(actual.begin(), actual.end(), independent.begin(), independent.begin() +
                                                                          static_cast<std::ptrdiff_t>(offer.written)));
        require(receipt.stored == offer.written + fixture.tiny.size() + fixture.short_raw.size());
        Outputs out;
        require(c::restore_all(receipt, cold, out.list, c::restore_named, running) == Status::ok &&
                out.equals(fixture));
        ++positive;
        Bytes selected(fixture.periodic.size(), Byte{0xd5});
        require(c::restore_member(receipt, cold, "b/periodic.bin", selected.size(), selected,
                                  c::restore_named, running) ==
                    Status::ok &&
                selected == fixture.periodic);
        ++positive;
        require(c::restore_member(receipt, cold, "a/empty.bin", 0U, {}, c::restore_named, running) == Status::ok);
        ++positive;
        auto reversed = fixture.input;
        std::reverse(reversed.begin(), reversed.end());
        const auto again = c::plan(reversed, c::plan_named, running);
        require(again.status == Status::ok && again.receipt == receipt && again.bodies == cold);
        ++positive;
        fixed_shape_controls(receipt, cold);
        fixed_restore_controls(fixture, receipt, cold);
        maximum_empty_roster();
        require(positive == 6U && plan_refused == 11U && shape_refused == 24U && restore_refused == 27U);
        std::cout << "CLEAN_COMPRESS_PLAN positive=" << positive << " plan_refused=" << plan_refused
                  << " shape_refused=" << shape_refused << " restore_refused=" << restore_refused
                  << " checks=" << checks
                  << " logical=" << receipt.logical << " raw_price=" << receipt.raw_complete_price
                  << " chosen_price=" << receipt.candidate_price << " stored=" << receipt.stored
                  << " plan_named=" << c::plan_named << " restore_named=" << c::restore_named
                  << " wire_id=NONE product_default=NONE\n";
        return 0;
    } catch (const std::exception&) {
        return 1;
    }
}

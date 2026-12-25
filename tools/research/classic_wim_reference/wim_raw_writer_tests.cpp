#include "wim_raw_writer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace flitz::research::wim;

namespace {
constexpr std::uint64_t t0 = UINT64_C(134261000000000000);
constexpr std::array<Byte, 5> a{0U, 1U, 2U, 3U, 255U};
constexpr std::array<Byte, 6> b{'a', 'l', 'p', 'h', 'a', '\n'};

std::array<std::uint64_t, 3> times(std::uint64_t offset) {
    return {t0 + offset, t0 + offset + 1U, t0 + offset + 2U};
}

RawWriteImage image() {
    return {.guid = {1U, 35U, 69U, 103U, 137U, 171U, 205U, 239U, 16U, 32U, 48U, 64U, 80U, 96U, 112U, 128U},
            .name = "Flitz Raw Writer",
            .root_filetimes = times(0U),
            .entries = {{.path = "root.bin", .directory = false, .filetimes = times(50U), .bytes = a},
                        {.path = "nested/b.txt", .directory = false, .filetimes = times(40U), .bytes = b},
                        {.path = "empty", .directory = true, .filetimes = times(10U), .bytes = {}},
                        {.path = "nested/a.bin", .directory = false, .filetimes = times(30U), .bytes = a},
                        {.path = "nested", .directory = true, .filetimes = times(20U), .bytes = {}}}};
}

template <typename Change> void refuses(Change change, const char* expected) {
    auto input = image();
    change(input);
    try {
        (void)write_raw_image(input);
    } catch (const Refusal& error) {
        require(std::string_view(error.what()) == expected, "different raw writer refusal");
        return;
    }
    throw Refusal("raw writer missed directed refusal");
}

void require_bytes(View got, View expected) {
    require(std::ranges::equal(got, expected), "raw writer decoded bytes differ");
}
}  // namespace

int main() {
    try {
        auto input = image();
        const auto archive = write_raw_image(input);
        require(archive.size() == 1901U, "raw writer complete extent");
        std::ranges::reverse(input.entries);
        require(write_raw_image(input) == archive, "raw writer order dependence");
        const auto incoming = parse(archive);
        require(incoming.codec == Codec::none && incoming.logical_chunk == 0U && incoming.image_count == 1U &&
                    incoming.archive_guid == input.guid && incoming.entries.size() == 3U,
                "raw writer ingress");
        require(incoming.entries[0].resource == (Resource{{219U, 744U}, 744U, 2U}) && incoming.entries[0].refs == 1U &&
                    incoming.entries[1].resource == (Resource{{208U, 5U}, 5U, 0U}) && incoming.entries[1].refs == 2U &&
                    incoming.entries[2].resource == (Resource{{213U, 6U}, 6U, 0U}) && incoming.entries[2].refs == 1U &&
                    incoming.lookup == (Resource{{963U, 150U}, 150U, 2U}) &&
                    incoming.xml == (Resource{{1113U, 788U}, 788U, 2U}),
                "raw writer lookup geometry");
        const auto inventory = raw_inventory(archive);
        require(inventory.nodes.size() == 6U && inventory.nodes.front().filetimes == times(0U) &&
                    inventory.output_bytes == 16U,
                "raw writer inventory geometry");
        std::map<std::string, const RawNode*> nodes;
        for (const auto& node : inventory.nodes)
            require(nodes.emplace(node.path, &node).second, "raw writer inventory alias");
        for (const auto& entry : input.entries) {
            const auto& node = *nodes.at(entry.path);
            require(node.directory == entry.directory && node.filetimes == entry.filetimes,
                    "raw writer metadata roundtrip");
        }
        auto mutable_archive = archive;
        const auto decoded = decode_raw_image_owned(mutable_archive, 16U);
        std::ranges::fill(mutable_archive, Byte{0});
        require(decoded.logical_bytes == 16U && decoded.members.size() == 5U, "raw writer owned geometry");
        std::map<std::string, const RawDecodedMember*> members;
        for (const auto& member : decoded.members)
            require(members.emplace(member.path, &member).second, "raw writer owned alias");
        for (const auto& entry : input.entries) {
            const auto& member = *members.at(entry.path);
            require(member.directory == entry.directory && member.modified_ticks == entry.filetimes[2U],
                    "raw writer owned metadata");
            require_bytes(member.bytes, entry.bytes);
        }
        refuses([](auto& v) { v.guid.fill(0U); }, "raw writer image identity");
        refuses([](auto& v) { v.name = "<bad>"; }, "raw writer image identity");
        refuses([](auto& v) { v.entries.clear(); }, "raw writer entry budget");
        refuses([](auto& v) { v.entries.resize(65U); }, "raw writer entry budget");
        refuses([](auto& v) { v.entries[0].path = "/root"; }, "raw writer unsafe component");
        refuses([](auto& v) { v.entries[0].path = "CON.txt"; }, "raw writer unsafe component");
        refuses([](auto& v) { v.entries[0].path = "nested/"; }, "raw writer empty component");
        refuses([](auto& v) { v.entries[0].path = "nested//root"; }, "raw writer unsafe component");
        refuses([](auto& v) { v.entries[1].path = "ROOT.BIN"; }, "raw writer path alias");
        refuses([](auto& v) { v.entries[0].path = "missing/file"; }, "raw writer missing parent directory");
        refuses([](auto& v) { v.entries[1].path = "root.bin/file"; }, "raw writer missing parent directory");
        refuses([](auto& v) { v.entries[2].bytes = a; }, "raw writer entry body profile");
        refuses([](auto& v) { v.entries[0].bytes = {}; }, "raw writer entry body profile");
        refuses([](auto& v) { v.entries[0].path.assign(513U, 'x'); }, "raw writer path extent");
        refuses(
            [](auto& v) {
                v.entries[0].path.clear();
                for (std::size_t i = 0U; i < 32U; ++i)
                    v.entries[0].path += "x/";
                v.entries[0].path += "x";
            },
            "raw writer path depth");
        const std::vector<Byte> too_big(1024U * 1024U + 1U, 7U);
        refuses([&](auto& v) { v.entries[0].bytes = too_big; }, "raw writer entry body profile");
        const std::vector<Byte> large(1024U * 1024U, 8U);
        refuses(
            [&](auto& v) {
                v.entries.clear();
                for (std::size_t i = 0U; i < 17U; ++i)
                    v.entries.push_back(
                        {.path = "file" + std::to_string(i), .directory = false, .filetimes = {}, .bytes = large});
            },
            "raw writer logical budget");
        // The entire archive is the result packet; an independently authored
        // byte slate, not a digest alone or the paired reader, admits it.
        std::cout.write(reinterpret_cast<const char*>(archive.data()), static_cast<std::streamsize>(archive.size()));
        require(std::cout.good(), "raw writer result output");
    } catch (const std::exception& error) {
        std::cerr << "raw writer test HOLD: " << error.what() << '\n';
        return 1;
    }
}

#include "wim_raw_owned_decode.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

using namespace flitz::research::wim;

namespace {
template <typename F> void refuses(F&& call) {
    try {
        call();
    } catch (const Refusal&) {
        return;
    }
    throw std::runtime_error("expected raw owned refusal");
}

std::string text(const std::vector<Byte>& bytes) {
    return std::string(bytes.begin(), bytes.end());
}
}  // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2, "exact prior basic fixture required");
        std::ifstream input(argv[1], std::ios::binary);
        std::vector<Byte> body(1715U);
        input.read(reinterpret_cast<char*>(body.data()), static_cast<std::streamsize>(body.size()));
        require(input.gcount() == static_cast<std::streamsize>(body.size()) && input.good() &&
                    input.peek() == std::char_traits<char>::eof() && input.eof(),
                "exact basic fixture extent");
        constexpr Hash expected{0x73U, 0x36U, 0x8fU, 0x66U, 0x43U, 0x4dU, 0x7eU, 0xadU, 0xb9U, 0x8bU,
                                0x8fU, 0x41U, 0xcaU, 0x0dU, 0x8cU, 0xd9U, 0x6bU, 0x2dU, 0x86U, 0x22U};
        require(legacy_sha1(body) == expected, "basic fixture differs");
        const auto result = decode_raw_image_owned(body, 17U);
        require(result.members.size() == 3U && result.logical_bytes == 17U, "raw decoded image count");
        std::map<std::string, const RawDecodedMember*> members;
        for (const auto& member : result.members)
            require(members.emplace(member.path, &member).second, "raw decoded member duplicate");
        const auto& directory = *members.at("nested");
        const auto& root_file = *members.at("root.txt");
        const auto& nested_file = *members.at("nested/hello.txt");
        require(directory.directory && directory.bytes.empty() &&
                    directory.modified_ticks == UINT64_C(134261113356421924),
                "raw directory differs");
        require(!root_file.directory && text(root_file.bytes) == "wim-root" &&
                    root_file.modified_ticks == UINT64_C(134261113356411929),
                "raw root member differs");
        require(!nested_file.directory && text(nested_file.bytes) == "hello wim" &&
                    nested_file.modified_ticks == UINT64_C(134261113356421924),
                "raw nested member differs");

        refuses([&] { (void)decode_raw_image_owned(body, 16U); });
        refuses([&] { (void)decode_raw_image_owned(body, UINT64_C(67108865)); });
        refuses([&] { (void)decode_raw_image_owned(View(body).first(body.size() - 1U), 17U); });
        auto corrupted = body;
        corrupted[208U] ^= 1U;
        refuses([&] { (void)decode_raw_image_owned(corrupted, 17U); });
        corrupted = body;
        corrupted[226U] ^= 1U;
        refuses([&] { (void)decode_raw_image_owned(corrupted, 17U); });
        RawMetadataLimits lower;
        lower.records = 3U;
        refuses([&] { (void)decode_raw_image_owned(body, 17U, {}, lower); });
        // Returned bytes must remain owned and identical after input changes.
        std::fill(body.begin(), body.end(), Byte{0});
        require(text(root_file.bytes) == "wim-root" && text(nested_file.bytes) == "hello wim",
                "raw owned image aliases input");
        std::cout << "WIM_RAW_OWNED_DECODE files=2 directories=1 bytes=17 refusals=6 "
                     "same_view_verify=YES independent_owned_bytes=YES filesystem=NO native=NO\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "WIM raw owned decode HOLD: " << error.what() << '\n';
        return 1;
    }
}

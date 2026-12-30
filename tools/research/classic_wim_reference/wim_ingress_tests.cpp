#include "wim_ingress.hpp"
#include <array>
#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace w = flitz::research::wim;
using Bytes = std::vector<w::Byte>;
void check(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
void put(Bytes& b, std::size_t at, std::size_t n, std::uint64_t x) {
    check(at <= b.size() && n <= b.size() - at && n <= 8, "test write bound");
    for (std::size_t i = 0; i < n; ++i)
        b[at + i] = static_cast<w::Byte>(x >> (8U * i));
}
template <class F> void reject(F&& f, std::string_view expected, std::size_t& count) {
    try {
        f();
    } catch (const w::Refusal& e) {
        check(std::string_view(e.what()) == expected, "incorrect refusal");
        ++count;
        return;
    }
    throw std::runtime_error("unexpected acceptance");
}
std::string hex(const w::Hash& h) {
    constexpr char alphabet[] = "0123456789abcdef";
    std::string result;
    result.reserve(40);
    for (const auto b : h) {
        result.push_back(alphabet[b >> 4U]);
        result.push_back(alphabet[b & 15U]);
    }
    return result;
}
Bytes read_fixture(const char* p) {
    std::ifstream in(p, std::ios::binary);
    check(in.is_open(), "fixture open");
    Bytes b(1715);
    in.read(reinterpret_cast<char*>(b.data()), static_cast<std::streamsize>(b.size()));
    check(in.gcount() == static_cast<std::streamsize>(b.size()), "fixture extent");
    char tail{};
    in.read(&tail, 1);
    check(in.eof() && in.gcount() == 0, "fixture EOF");
    return b;
}
}  // namespace
int main(int argc, char** argv) {
    check(argc == 2, "exact fixture path required");
    const auto raw = read_fixture(argv[1]);
    const auto s = w::parse(raw);
    check(s.codec == w::Codec::none && s.image_count == 1 && s.entries.size() == 3, "stock header");
    constexpr std::array<w::Byte, 16> guid{0xe7, 0xe3, 0xb3, 0xdc, 0x64, 0x5c, 0x4d, 0x79,
                                           0xdc, 0x55, 0x1d, 0x9b, 0xe5, 0xf5, 0x4f, 0x5b};
    check(s.archive_guid == guid, "stock archive identity metadata");
    check(s.lookup.stored == w::Range{785, 150} && s.xml.stored == w::Range{935, 780}, "stock directory");
    constexpr std::array<std::uint64_t, 3> offset{225, 208, 217}, extent{560, 9, 8};
    constexpr std::array<std::string_view, 3> hashes{"96f9a329a8ee18b8958ace55ff444deec41afbce",
                                                     "63c5ee47dd6e64809a046abbb0ae5ad9ac16e87e",
                                                     "0f92c9f57b40cce68ee3db34569e8234c09a4c1a"};
    for (std::size_t i = 0; i < s.entries.size(); ++i) {
        const auto& e = s.entries[i];
        check(e.resource.stored == w::Range{offset[i], extent[i]} && e.resource.logical == extent[i] && e.part == 1 &&
                  e.refs == 1 && hex(e.hash) == hashes[i] && e.resource.flags == (i == 0 ? 2U : 0U),
              "stock resource record");
    }
    const auto xml = w::extent(raw, s.xml);
    check(xml.size() == 780 && xml[0] == 0xff && xml[1] == 0xfe, "stock XML extent and BOM");
    std::size_t refuses = 0;
    auto mutation = [&](std::size_t at, std::size_t width, std::uint64_t value, std::string_view why) {
        auto b = raw;
        put(b, at, width, value);
        reject([&] { (void)w::parse(b); }, why, refuses);
    };
    reject([&] { (void)w::parse(w::View(raw).first(207)); }, "short header", refuses);
    mutation(0, 1, 0, "signature");
    mutation(8, 4, 207, "classic header profile");
    mutation(12, 4, 0x0e00, "classic header profile");
    mutation(16, 4, 0x88, "unsupported header flags");
    mutation(16, 4, 0x82, "ambiguous compression");
    mutation(20, 4, 32768, "raw compression flags");
    mutation(148, 1, 1, "reserved header bytes held");
    mutation(40, 2, 2, "split WIM held");
    mutation(42, 2, 2, "split WIM held");
    mutation(44, 4, 0, "image count limit");
    mutation(124, 1, 1, "integrity table held");
    mutation(55, 1, 6, "compressed or unknown directory resource held");
    mutation(56, 8, 207, "resource extent");
    mutation(80, 8, 1700, "resource extent");
    {
        auto b = raw;
        put(b, 48, 7, 149);
        put(b, 64, 8, 149);
        reject([&] { (void)w::parse(b); }, "lookup record extent", refuses);
    }
    mutation(835 + 24, 2, 2, "lookup part or references");
    mutation(835 + 26, 4, 0, "lookup part or references");
    mutation(835 + 7, 1, 8, "unsupported resource flags");
    mutation(835 + 16, 8, 10, "raw extent mismatch");
    mutation(835 + 8, 8, 216, "overlapping stored ranges");
    {
        auto b = raw;
        std::fill_n(b.begin() + 865, 20, w::Byte{});
        reject([&] { (void)w::parse(b); }, "zero lookup hash", refuses);
    }
    {
        auto b = raw;
        std::copy_n(b.begin() + 865, 20, b.begin() + 915);
        reject([&] { (void)w::parse(b); }, "duplicate data hash", refuses);
    }
    mutation(785 + 7, 1, 0, "metadata count mismatch");
    mutation(96, 1, 1, "unexpected boot descriptor");
    mutation(120, 4, 1, "boot descriptor mismatch");
    mutation(835 + 7, 1, 4, "compressed resource geometry");
    {
        w::Limits lim;
        lim.entries = 2;
        reject([&] { (void)w::parse(raw, lim); }, "lookup count limit", refuses);
    }
    {
        w::Limits lim;
        lim.logical_total = 1506;
        reject([&] { (void)w::parse(raw, lim); }, "logical total limit", refuses);
    }
    {
        w::Limits lim;
        lim.logical_total = 929;
        reject([&] { (void)w::parse(raw, lim); }, "logical total limit", refuses);
    }
    for (unsigned field = 0; field < 5; ++field) {
        w::Limits lim;
        switch (field) {
        case 0:
            ++lim.entries;
            break;
        case 1:
            ++lim.chunks;
            break;
        case 2:
            ++lim.total_chunks;
            break;
        case 3:
            ++lim.logical_resource;
            break;
        default:
            ++lim.logical_total;
            break;
        }
        reject([&] { (void)w::parse(raw, lim); }, "profile hard limit", refuses);
    }
    // Same physical classic fixture with an authored boot descriptor alias.
    // No decompression or bootability assertion.
    auto boot = raw;
    std::copy_n(boot.begin() + 785, 24, boot.begin() + 96);
    put(boot, 120, 4, 1);
    check(w::parse(boot).boot_index == 1, "modeled exact boot alias");
    // Authored single-chunk descriptor geometry only. The 9 payload bytes
    // are not asserted to be valid compressed data; no decoder is invoked.
    auto zipped = raw;
    put(zipped, 16, 4, 0x40082);
    put(zipped, 20, 4, 32768);
    put(zipped, 835 + 7, 1, 4);
    put(zipped, 835 + 16, 8, 3000);
    const auto z = w::parse(zipped);
    const auto zc = w::chunk_plan(zipped, z.entries[1].resource, z.codec, z.logical_chunk, {});
    check(z.codec == w::Codec::lzx && zc.size() == 1 && zc[0].stored == w::Range{208, 9} && zc[0].logical == 3000 &&
              zc[0].compressed,
          "modeled one chunk");
    {
        w::Limits lim;
        lim.total_chunks = 0;
        reject([&] { (void)w::parse(zipped, lim); }, "aggregate chunk count limit", refuses);
    }
    // Independent authored three-chunk resource: variable compressed, raw,
    // final short raw. No source bytes are decoded or treated as a WIM.
    Bytes shape(208 + 8 + 100 + 32768 + 1, 0);
    put(shape, 208, 4, 100);
    put(shape, 212, 4, 32868);
    w::Resource resource{{208, shape.size() - 208}, 65537, 4};
    const auto chunks = w::chunk_plan(shape, resource, w::Codec::lzx, 32768, {});
    check(chunks.size() == 3 && chunks[0].stored == w::Range{216, 100} && chunks[0].logical == 32768 &&
              chunks[0].compressed,
          "first chunk geometry");
    check(chunks[1].stored == w::Range{316, 32768} && chunks[1].logical == 32768 && !chunks[1].compressed,
          "middle chunk geometry");
    check(chunks[2].stored == w::Range{33084, 1} && chunks[2].logical == 1 && !chunks[2].compressed,
          "last chunk geometry");
    auto malformed_chunk = [&](std::size_t at, std::uint64_t x) {
        auto b = shape;
        put(b, at, 4, x);
        reject([&] { (void)w::chunk_plan(b, resource, w::Codec::lzx, 32768, {}); }, "invalid chunk extent", refuses);
    };
    malformed_chunk(208, 0);
    malformed_chunk(208, 32769);
    malformed_chunk(212, 99);
    malformed_chunk(212, 32869);
    malformed_chunk(212, 32870);
    {
        w::Limits lim;
        lim.chunks = 2;
        reject([&] { (void)w::chunk_plan(shape, resource, w::Codec::lzx, 32768, lim); }, "chunk count limit", refuses);
    }
    {
        w::Limits lim;
        ++lim.chunks;
        reject([&] { (void)w::chunk_plan(shape, resource, w::Codec::lzx, 32768, lim); }, "profile hard limit", refuses);
    }
    auto shorttable = resource;
    shorttable.stored.size = 8;
    reject([&] { (void)w::chunk_plan(shape, shorttable, w::Codec::lzx, 32768, {}); }, "chunk table extent", refuses);
    reject([&] { (void)w::chunk_plan(shape, resource, w::Codec::none, 32768, {}); }, "unsupported compression",
           refuses);
    reject([&] { (void)w::chunk_plan(shape, resource, static_cast<w::Codec>(99), 32768, {}); },
           "unsupported compression", refuses);
    check(refuses == 46, "refusal count");
    std::printf(
        "classic WIM ingress: 3 authentic raw resources, 2 compressed geometry probes, boot alias; %zu refusals\n",
        refuses);
}

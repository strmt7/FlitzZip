#include "wim_legacy_sha1.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace w = flitz::research::wim;
using Bytes = std::vector<w::Byte>;
void require(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
template <typename Action> void rejected(Action action, std::string_view expected, std::size_t& refusals) {
    try {
        action();
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == expected, "legacy SHA1 incorrect refusal");
        ++refusals;
        return;
    }
    throw std::runtime_error("legacy SHA1 expected refusal");
}
Bytes bytes(std::string_view text) {
    Bytes out;
    out.reserve(text.size());
    for (char ch : text)
        out.push_back(static_cast<w::Byte>(static_cast<unsigned char>(ch)));
    return out;
}
w::Hash digest(std::string_view text) {
    require(text.size() == 40U, "legacy oracle extent");
    const auto nibble = [](char ch) -> unsigned {
        if (ch >= '0' && ch <= '9')
            return static_cast<unsigned>(ch - '0');
        if (ch >= 'a' && ch <= 'f')
            return static_cast<unsigned>(ch - 'a') + 10U;
        throw std::runtime_error("legacy oracle hex");
    };
    w::Hash out{};
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<w::Byte>(16U * nibble(text[2U * i]) + nibble(text[2U * i + 1U]));
    return out;
}
void put(Bytes& out, std::size_t at, std::size_t n, std::uint64_t x) {
    require(at <= out.size() && n <= out.size() - at && n <= 8U, "legacy test edit bound");
    for (std::size_t i = 0U; i < n; ++i)
        out[at + i] = static_cast<w::Byte>(x >> (8U * i));
}
Bytes read_fixture(const char* path) {
    std::ifstream in(path, std::ios::binary);
    require(in.is_open(), "legacy fixture open");
    Bytes out(1715U);
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    require(in.gcount() == static_cast<std::streamsize>(out.size()), "legacy fixture extent");
    char tail{};
    in.read(&tail, 1);
    require(in.eof() && !in.bad() && in.gcount() == 0, "legacy fixture EOF");
    return out;
}
struct Boundary {
    std::size_t size;
    std::string_view hash;
};
constexpr std::array<Boundary, 21U> kBoundaries{Boundary{0U, "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
                                                Boundary{1U, "a8abd012eb59b862bf9bc1ea443d2f35a1a2e222"},
                                                Boundary{7U, "c82bdebf9efc08c157b7bdb455cad719549e809a"},
                                                Boundary{55U, "45c25f147d48ed0d41e32fed898923477357ebb5"},
                                                Boundary{56U, "27f49eec7a15824146e800047679b64bddbcdddc"},
                                                Boundary{57U, "413e2fa76ad6dc01e6736be2d4320fb06a10aaa9"},
                                                Boundary{63U, "219616bc3505505e73f92e1e690a907397454459"},
                                                Boundary{64U, "c4d560855f9c091ed5bd4cbc14c45e65f63bfc18"},
                                                Boundary{65U, "78cf85e44aa2cb41b28dce74785d7de0571e9cfd"},
                                                Boundary{119U, "810b3720af02dcda33f9d832505c8cec8536d3b3"},
                                                Boundary{120U, "dc46ae5a0e9eddabc20a6c368db95258bfe948aa"},
                                                Boundary{121U, "de1f0ee7b7540fa884151ad161986199f5a3819b"},
                                                Boundary{127U, "7b797c4cb1ad7ca6360144bc9afba70baa753aa8"},
                                                Boundary{128U, "4ba9e7b6ff0c4b1ddbba69d7610673e0d1a4524d"},
                                                Boundary{129U, "3dc88248fdf7a1c7411b1b68d6a9a8b35de80ca2"},
                                                Boundary{511U, "1d6ff0ed70b3f7aebd27e11e57a515252bb27938"},
                                                Boundary{512U, "caf5b3221723815454e9efe055dc7b97b7aadb18"},
                                                Boundary{513U, "796a56e508d45a100990aa0677ec0276bd88214d"},
                                                Boundary{65535U, "cfcfc9ca85702bbf37d887680092348317033414"},
                                                Boundary{65536U, "1a961b255f387da27e365b9b80bf484e0c89644a"},
                                                Boundary{65537U, "7ad0f3a94878e11a31c42bc1a3dbe9972f657994"}};
}  // namespace

int main(int argc, char** argv) {
    require(argc == 2, "exact basic.wim fixture required");
    std::size_t controls = 0U, refusals = 0U;
    const auto known = [&](w::View source, std::string_view expected) {
        require(w::legacy_sha1(source) == digest(expected), "legacy full digest differs");
        ++controls;
    };
    known({}, "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    const auto abc = bytes("abc");
    known(abc, "a9993e364706816aba3e25717850c26c9cd0d89d");
    const auto standard56 = bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    require(standard56.size() == 56U, "legacy standard case extent");
    known(standard56, "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    const Bytes million(1000000U, w::Byte{'a'});
    known(million, "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    for (const auto& boundary : kBoundaries) {
        Bytes source(boundary.size);
        for (std::size_t i = 0U; i < source.size(); ++i)
            source[i] = static_cast<w::Byte>((i * 29U + 17U) & 255U);
        known(source, boundary.hash);
    }
    const auto raw = read_fixture(argv[1]);
    const auto summary = w::verify_raw_lookup(raw);
    require(summary.entries.size() == 3U && summary.codec == w::Codec::none, "legacy exact raw inventory");
    constexpr std::array<std::uint64_t, 3U> offsets{225U, 208U, 217U}, sizes{560U, 9U, 8U};
    constexpr std::array<std::string_view, 3U> expected{"96f9a329a8ee18b8958ace55ff444deec41afbce",
                                                        "63c5ee47dd6e64809a046abbb0ae5ad9ac16e87e",
                                                        "0f92c9f57b40cce68ee3db34569e8234c09a4c1a"};
    for (std::size_t i = 0U; i < summary.entries.size(); ++i) {
        const auto& entry = summary.entries[i];
        require(entry.resource.stored == w::Range{offsets[i], sizes[i]} && entry.hash == digest(expected[i]),
                "legacy exact raw entry");
        known(w::extent(raw, entry.resource), expected[i]);
    }
    // Real same-view digest mismatches: each of the three resource payloads,
    // and separately a changed recorded lookup hash, while R3 structure fits.
    for (const auto offset : offsets) {
        auto wrong = raw;
        wrong[static_cast<std::size_t>(offset)] ^= w::Byte{1};
        require(w::parse(wrong).entries.size() == 3U, "legacy mutation reached structural gate");
        rejected([&] { (void)w::verify_raw_lookup(wrong); }, "legacy WIM resource digest mismatch", refusals);
    }
    auto recorded = raw;
    recorded[865U] ^= w::Byte{1};
    require(w::parse(recorded).entries.size() == 3U, "legacy changed recorded hash reached structural gate");
    rejected([&] { (void)w::verify_raw_lookup(recorded); }, "legacy WIM resource digest mismatch", refusals);
    // Real R3 positive compressed CHUNK GEOMETRY only; never hash its stored
    // compressed bytes as if they were the uncompressed resource.
    auto compressed = raw;
    put(compressed, 16U, 4U, 0x40082U);
    put(compressed, 20U, 4U, 32768U);
    put(compressed, 842U, 1U, 4U);
    put(compressed, 851U, 8U, 3000U);
    const auto shaped = w::parse(compressed);
    require(shaped.codec == w::Codec::lzx && shaped.entries[1].resource.logical == 3000U,
            "legacy compressed shape admitted upstream");
    rejected([&] { (void)w::verify_raw_lookup(compressed); }, "legacy WIM compressed resource held", refusals);
    require(w::checked_legacy_bits(w::kLegacyRawMaximum) == UINT64_C(8589934592), "legacy scalar cap equality");
    rejected([&] { (void)w::checked_legacy_bits(w::kLegacyRawMaximum + 1U); }, "legacy SHA1 extent", refusals);

    // Hash consistency is not authentication or metadata-reference closure:
    // this changed content+record is internally consistent, but the original
    // metadata still carries its old data hash (future inventory must refuse).
    auto coherent = raw;
    coherent[208U] ^= w::Byte{1};
    const auto changed_hash = digest("10fefde651cb8f5e9111a57a165d979f9f98cab4");
    std::copy(changed_hash.begin(), changed_hash.end(), coherent.begin() + 865);
    const auto old_hash = digest(expected[1]);
    const auto changed_summary = w::verify_raw_lookup(coherent);
    require(coherent != raw && changed_summary.entries[1].hash == changed_hash && changed_hash != old_hash &&
                std::equal(old_hash.begin(), old_hash.end(), coherent.begin() + 697),
            "legacy digest consistency distinct from metadata graph");
    // Old profile has no content digest attached to XML directory bytes.
    auto xml = raw;
    xml[1035U] ^= w::Byte{1};
    require(xml != raw && w::verify_raw_lookup(xml).entries.size() == 3U, "legacy XML explicitly outside digest role");
    // One exact boot alias names an already inventoried metadata record.
    auto boot = raw;
    std::copy_n(boot.begin() + 785, 24U, boot.begin() + 96);
    put(boot, 120U, 4U, 1U);
    require(w::verify_raw_lookup(boot).boot_index == 1U, "legacy boot alias");
    require(controls == 28U && refusals == 6U, "legacy exact control counts");
    std::printf("legacy WIM SHA1: %zu exact digests, 3 same-view raw resources, consistency/metadata distinction, "
                "XML/boot scope, %zu refusals OK\n",
                controls, refusals);
}

// Original private synthetic integrity coverage fixtures only.
// All exact numeric/table vectors were sealed independently before this
// candidate source. No provider data, tool invocation, or product route.
#include "wim_classic_integrity_table_observer.hpp"
#include "wim/classic/wim_classic_directory_stream.hpp"
#include "wim_streamed_ordinary_attributes_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace {
using namespace flitz::research::wim;
namespace previous = flitz::research::wim_streamed_ordinary_attributes_fixture;

struct ControlFailure {};
struct Cancelled {};
std::string_view phase{"startup"};
std::string_view role{"none"};
void need(bool valid) {
    if (!valid)
        throw ControlFailure{};
}
struct Frozen {
    std::string_view id;
    std::uint64_t chunk;
    Byte flags;
    SyntheticIntegrityTail tail;
    std::uint64_t covered, extent, lookup, xml, table, count, reads, padding;
    std::string_view table_hex;
};
constexpr std::array<Frozen, 30U> frozen{
    {{"full-10000000-0-1", 10000000U, 0U, SyntheticIntegrityTail::full_only, 10000000U, 10001042U, 10000108U, 10000208U,
      10001010U, 1U, 153U, 0U, "20000000010000008096980006ce4d56129d8351daa124dda25dec94e9594196"},
     {"full-10000000-0-2", 10000000U, 0U, SyntheticIntegrityTail::full_only, 20000000U, 20001062U, 20000108U, 20000208U,
      20001010U, 2U, 306U, 0U,
      "34000000020000008096980005c2f68224d6e3544e9db1062d90d1fb7de27b33d0fb52626392b88ab5d13ee9764a7594a995ab76"},
     {"full-10000000-0-3", 10000000U, 0U, SyntheticIntegrityTail::full_only, 30000000U, 30001082U, 30000108U, 30000208U,
      30001010U, 3U, 459U, 0U,
      "48000000030000008096980005c2f68224d6e3544e9db1062d90d1fb7de27b338f25c0db564b98697c0cf02156f4faf5a642b924ec6e638f"
      "c9dc005cb5a167c5129f08cb88aeb5ea"},
     {"full-10000000-2-1", 10000000U, 2U, SyntheticIntegrityTail::full_only, 10000000U, 10001042U, 10000108U, 10000208U,
      10001010U, 1U, 153U, 0U, "20000000010000008096980006ce4d56129d8351daa124dda25dec94e9594196"},
     {"full-10000000-2-2", 10000000U, 2U, SyntheticIntegrityTail::full_only, 20000000U, 20001062U, 20000108U, 20000208U,
      20001010U, 2U, 306U, 0U,
      "34000000020000008096980005c2f68224d6e3544e9db1062d90d1fb7de27b33d0fb52626392b88ab5d13ee9764a7594a995ab76"},
     {"full-10000000-2-3", 10000000U, 2U, SyntheticIntegrityTail::full_only, 30000000U, 30001082U, 30000108U, 30000208U,
      30001010U, 3U, 459U, 0U,
      "48000000030000008096980005c2f68224d6e3544e9db1062d90d1fb7de27b338f25c0db564b98697c0cf02156f4faf5a642b924ec6e638f"
      "c9dc005cb5a167c5129f08cb88aeb5ea"},
     {"full-10485760-0-1", 10485760U, 0U, SyntheticIntegrityTail::full_only, 10485760U, 10486802U, 10485868U, 10485968U,
      10486770U, 1U, 160U, 0U, "20000000010000000000a000d663e387121ba3c0cda3efcd26b57dc85709396f"},
     {"full-10485760-0-2", 10485760U, 0U, SyntheticIntegrityTail::full_only, 20971520U, 20972582U, 20971628U, 20971728U,
      20972530U, 2U, 320U, 0U,
      "34000000020000000000a000148947b39c3f28d20f7b328c2292db9de07893bb687b25ed549ba6cf192de258f5e9a391193dd260"},
     {"full-10485760-0-3", 10485760U, 0U, SyntheticIntegrityTail::full_only, 31457280U, 31458362U, 31457388U, 31457488U,
      31458290U, 3U, 480U, 0U,
      "48000000030000000000a000148947b39c3f28d20f7b328c2292db9de07893bbc8f3e4d569b4e316800899bca867abef20c993c572fc41b8"
      "595119edb3d04e63879355f3076fbbf0"},
     {"full-10485760-2-1", 10485760U, 2U, SyntheticIntegrityTail::full_only, 10485760U, 10486802U, 10485868U, 10485968U,
      10486770U, 1U, 160U, 0U, "20000000010000000000a000d663e387121ba3c0cda3efcd26b57dc85709396f"},
     {"full-10485760-2-2", 10485760U, 2U, SyntheticIntegrityTail::full_only, 20971520U, 20972582U, 20971628U, 20971728U,
      20972530U, 2U, 320U, 0U,
      "34000000020000000000a000148947b39c3f28d20f7b328c2292db9de07893bb687b25ed549ba6cf192de258f5e9a391193dd260"},
     {"full-10485760-2-3", 10485760U, 2U, SyntheticIntegrityTail::full_only, 31457280U, 31458362U, 31457388U, 31457488U,
      31458290U, 3U, 480U, 0U,
      "48000000030000000000a000148947b39c3f28d20f7b328c2292db9de07893bbc8f3e4d569b4e316800899bca867abef20c993c572fc41b8"
      "595119edb3d04e63879355f3076fbbf0"},
     {"one-dec-actual", 10000000U, 0U, SyntheticIntegrityTail::actual_tail, 10000001U, 10001063U, 10000109U, 10000209U,
      10001011U, 2U, 154U, 0U,
      "340000000200000080969800bc80d456d8ef3803135011f41da51df382d0ac5919da91f2603889267dfd77786e07a5b8f067d62a"},
     {"one-dec-zero", 10000000U, 0U, SyntheticIntegrityTail::zero_pad_tail, 10000001U, 10001063U, 10000109U, 10000209U,
      10001011U, 2U, 154U, 9999999U,
      "340000000200000080969800bc80d456d8ef3803135011f41da51df382d0ac590e5c061b9ddd26a01663cb30545126c19a22fa1d"},
     {"one-bin-actual", 10485760U, 2U, SyntheticIntegrityTail::actual_tail, 10485761U, 10486823U, 10485869U, 10485969U,
      10486771U, 2U, 161U, 0U,
      "34000000020000000000a0000ccdf48034dec1b1dbeb78926d2166ccfc21637c19da91f2603889267dfd77786e07a5b8f067d62a"},
     {"one-bin-zero", 10485760U, 2U, SyntheticIntegrityTail::zero_pad_tail, 10485761U, 10486823U, 10485869U, 10485969U,
      10486771U, 2U, 161U, 10485759U,
      "34000000020000000000a0000ccdf48034dec1b1dbeb78926d2166ccfc21637cee9e901f7dd1c3a15e4957f8174670a2d42896cf"},
     {"window-minus-actual", 10000000U, 2U, SyntheticIntegrityTail::actual_tail, 65535U, 66577U, 65643U, 65743U, 66545U,
      1U, 1U, 0U, "200000000100000080969800a6122ee3682541d9303f01e13174401135a93e3e"},
     {"window-minus-zero", 10000000U, 2U, SyntheticIntegrityTail::zero_pad_tail, 65535U, 66577U, 65643U, 65743U, 66545U,
      1U, 1U, 9934465U, "2000000001000000809698005553c62c340d7f9aefe5341699922e3ead45fe0a"},
     {"window-exact-actual", 10485760U, 0U, SyntheticIntegrityTail::actual_tail, 65536U, 66578U, 65644U, 65744U, 66546U,
      1U, 1U, 0U, "20000000010000000000a00042726b353f2f677ff7b6aae51a01e93033ae4fd8"},
     {"window-exact-zero", 10485760U, 0U, SyntheticIntegrityTail::zero_pad_tail, 65536U, 66578U, 65644U, 65744U, 66546U,
      1U, 1U, 10420224U, "20000000010000000000a000ed600d693e469f4064965effd8a07f13bc7f3b2e"},
     {"window-plus-actual", 10000000U, 0U, SyntheticIntegrityTail::actual_tail, 65537U, 66579U, 65645U, 65745U, 66547U,
      1U, 2U, 0U, "200000000100000080969800fe3853993f60c17bf2bd544654b763848ffdbb24"},
     {"window-plus-zero", 10000000U, 0U, SyntheticIntegrityTail::zero_pad_tail, 65537U, 66579U, 65645U, 65745U, 66547U,
      1U, 2U, 9934463U, "200000000100000080969800f8af0e734af491d8f030f3fb5ad8a548bb8d739a"},
     {"near-bin-actual", 10485760U, 2U, SyntheticIntegrityTail::actual_tail, 10485759U, 10486801U, 10485867U, 10485967U,
      10486769U, 1U, 160U, 0U, "20000000010000000000a000315707609d8668132550f56a5311f5ad2f2c935f"},
     {"near-bin-zero", 10485760U, 2U, SyntheticIntegrityTail::zero_pad_tail, 10485759U, 10486801U, 10485867U, 10485967U,
      10486769U, 1U, 160U, 1U, "20000000010000000000a000302afdc54e33eb758ea82b2e16a341a96d21a0e9"},
     {"cap-10000000-actual", 10000000U, 0U, SyntheticIntegrityTail::actual_tail, 33553330U, 33554432U, 33553438U,
      33553538U, 33554340U, 4U, 514U, 0U,
      "5c000000040000008096980005c2f68224d6e3544e9db1062d90d1fb7de27b338f25c0db564b98697c0cf02156f4faf5a642b924c7225dd6"
      "c0b882c6a55a469b982be7fd20da131aa2c8d8fdee33d3c4a99c7cdc8eacb986adf293d9"},
     {"cap-10000000-zero", 10000000U, 0U, SyntheticIntegrityTail::zero_pad_tail, 33553330U, 33554432U, 33553438U,
      33553538U, 33554340U, 4U, 514U, 6446670U,
      "5c000000040000008096980005c2f68224d6e3544e9db1062d90d1fb7de27b338f25c0db564b98697c0cf02156f4faf5a642b924c7225dd6"
      "c0b882c6a55a469b982be7fd20da131a341eebdbf15a388e76177bf3f4a9ded45baab1cb"},
     {"cap-10485760-actual", 10485760U, 2U, SyntheticIntegrityTail::actual_tail, 33553330U, 33554432U, 33553438U,
      33553538U, 33554340U, 4U, 512U, 0U,
      "5c000000040000000000a000148947b39c3f28d20f7b328c2292db9de07893bbc8f3e4d569b4e316800899bca867abef20c993c5cf1ba576"
      "3b4d75309cfb2e7f5185ddb6570a4181f8bf45a00e5abf1ab54f0b06bf5e398a36e56772"},
     {"cap-10485760-zero", 10485760U, 2U, SyntheticIntegrityTail::zero_pad_tail, 33553330U, 33554432U, 33553438U,
      33553538U, 33554340U, 4U, 512U, 8389710U,
      "5c000000040000000000a000148947b39c3f28d20f7b328c2292db9de07893bbc8f3e4d569b4e316800899bca867abef20c993c5cf1ba576"
      "3b4d75309cfb2e7f5185ddb6570a4181f16c1f0dcd01862c2c827b8c8b93cc5cf2c42dc6"},
     {"small-actual", 10485760U, 0U, SyntheticIntegrityTail::actual_tail, 748U, 1790U, 856U, 956U, 1758U, 1U, 1U, 0U,
      "20000000010000000000a000247ed7ff3f8bd7e049f6706dd8edd18f10e05c63"},
     {"small-zero", 10485760U, 0U, SyntheticIntegrityTail::zero_pad_tail, 748U, 1790U, 856U, 956U, 1758U, 1U, 1U,
      10485012U, "20000000010000000000a0003261d04c88f58e40e8148c0915e10176577ccbf1"}}};
constexpr std::uint64_t kLookupBytes = 100U;
constexpr std::uint64_t kXmlBytes = 802U;
constexpr std::uint64_t kOldLookup = 856U;
constexpr std::uint64_t kOldXml = 956U;
constexpr std::size_t kSmall = 28U;
constexpr std::size_t kSmallZero = 29U;
constexpr std::size_t kOneDecimal = 12U;
constexpr std::size_t kWindowPlus = 20U;
static_assert(previous::kWire == 1758U);

Byte nibble(char ch) {
    if (ch >= '0' && ch <= '9')
        return static_cast<Byte>(ch - '0');
    need(ch >= 'a' && ch <= 'f');
    return static_cast<Byte>(10 + ch - 'a');
}
std::vector<Byte> decode(std::string_view hex, std::size_t cap) {
    need(hex.size() % 2U == 0U && hex.size() / 2U <= cap);
    std::vector<Byte> out(hex.size() / 2U);
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>((static_cast<unsigned>(nibble(hex[i * 2U])) << 4U) | nibble(hex[i * 2U + 1U]));
    return out;
}
const auto base = decode(previous::kBaseHex, previous::kWire);

void put(std::span<Byte> dst, std::size_t at, std::size_t n, std::uint64_t value) {
    need(n <= 8U && at <= dst.size() && n <= dst.size() - at);
    for (std::size_t i = 0U; i < n; ++i)
        dst[at + i] = static_cast<Byte>(value >> (8U * i));
}
void set_resource(std::span<Byte> h, std::size_t at, std::uint64_t offset, std::uint64_t size, Byte flags) {
    need(size <= UINT64_C(0x00ffffffffffffff));
    put(h, at, 8U, size | (std::uint64_t{flags} << 56U));
    put(h, at + 8U, 8U, offset);
    put(h, at + 16U, 8U, size);
}

struct ReadEvent {
    std::uint64_t offset{};
    std::size_t size{};
};
struct Fixture {
    const Frozen& spec;
    std::uint64_t extent;
    std::array<Byte, kIntegrityHeaderBytes> header{};
    std::vector<Byte> table;
    std::array<ReadEvent, 1024U> trace{};
    std::size_t reads{};
    std::size_t checkpoints{};
    bool pinned{true};
    std::size_t short_read_at{};
    std::size_t lose_pin_read_at{};
    std::size_t lose_pin_checkpoint_at{};
    std::size_t alter_read_at{};
    std::size_t alter_read_index{};
    std::size_t cancel_checkpoint_at{};
    std::optional<std::uint64_t> flip_at;

    explicit Fixture(const Frozen& row)
        : spec(row), extent(row.extent), table(decode(row.table_hex, kIntegrityTableCap)) {
        need(base.size() == previous::kWire && row.lookup + kLookupBytes == row.xml &&
             row.xml + kXmlBytes == row.table && row.table + table.size() == row.extent && row.lookup >= kOldLookup &&
             row.xml - kIntegrityHeaderBytes == row.covered);
        std::copy_n(base.begin(), header.size(), header.begin());
        set_resource(header, 48U, row.lookup, kLookupBytes, 2U);
        set_resource(header, 72U, row.xml, kXmlBytes, 2U);
        set_resource(header, 124U, row.table, table.size(), row.flags);
    }
    void table_extent(std::size_t bytes) {
        // Only this test helper changes a synthetic declaration/extent.
        need(bytes <= kIntegrityTableCap + 1U);
        table.resize(bytes);
        extent = spec.table + bytes;
        set_resource(header, 124U, spec.table, bytes, spec.flags);
    }
    SyntheticIntegrityProfile profile() const {
        return {spec.chunk == 10000000U ? SyntheticIntegrityChunk::decimal_10m : SyntheticIntegrityChunk::binary_10m,
                spec.flags == 0U ? SyntheticIntegrityDescriptor::raw_zero : SyntheticIntegrityDescriptor::raw_metadata,
                spec.tail};
    }
    Byte at(std::uint64_t p) const {
        Byte value{};
        if (p < header.size())
            value = header[static_cast<std::size_t>(p)];
        else if (p < kOldLookup)
            value = base[static_cast<std::size_t>(p)];
        else if (p >= spec.lookup && p - spec.lookup < kLookupBytes)
            value = base[static_cast<std::size_t>(kOldLookup + p - spec.lookup)];
        else if (p >= spec.xml && p - spec.xml < kXmlBytes)
            value = base[static_cast<std::size_t>(kOldXml + p - spec.xml)];
        else if (p >= spec.table && p - spec.table < table.size())
            value = table[static_cast<std::size_t>(p - spec.table)];
        else
            value = static_cast<Byte>(((p % 251U) * 73U + 19U) % 256U);
        return flip_at.has_value() && p == *flip_at ? static_cast<Byte>(value ^ 1U) : value;
    }
    std::size_t read(std::uint64_t off, std::span<Byte> dst) {
        need(reads < trace.size() && !dst.empty() && dst.size() <= kLegacyStreamWindow && off <= extent &&
             dst.size() <= extent - off);
        trace[reads++] = {off, dst.size()};
        for (std::size_t i = 0U; i < dst.size(); ++i)
            dst[i] = at(off + i);
        if (reads == alter_read_at) {
            need(alter_read_index < dst.size());
            dst[alter_read_index] ^= 1U;
        }
        if (reads == lose_pin_read_at)
            pinned = false;
        return reads == short_read_at ? dst.size() - 1U : dst.size();
    }
    void checkpoint() {
        ++checkpoints;
        if (checkpoints == lose_pin_checkpoint_at)
            pinned = false;
        if (checkpoints == cancel_checkpoint_at)
            throw Cancelled{};
    }
    IntegrityCoverageReceipt observe(const SyntheticIntegrityProfile& chosen) {
        return observe_integrity_coverage(
            extent, chosen, [&](std::uint64_t at, std::span<Byte> bytes) { return read(at, bytes); },
            [&]() { checkpoint(); }, [&]() { return pinned; });
    }
    void verify_trace() const {
        std::size_t index = 0U;
        const auto expected = [&](std::uint64_t off, std::size_t size) {
            need(index < reads && trace[index].offset == off && trace[index].size == size);
            ++index;
        };
        expected(0U, kIntegrityHeaderBytes);
        expected(spec.table, kIntegrityPrefixBytes);
        expected(spec.table + kIntegrityPrefixBytes, table.size() - kIntegrityPrefixBytes);
        std::uint64_t at = kIntegrityHeaderBytes;
        std::uint64_t remaining = spec.covered;
        std::uint64_t physical_reads = 0U;
        while (remaining != 0U) {
            auto chunk = std::min(spec.chunk, remaining);
            remaining -= chunk;
            while (chunk != 0U) {
                const auto n = static_cast<std::size_t>(std::min(chunk, std::uint64_t{kLegacyStreamWindow}));
                expected(at, n);
                at += static_cast<std::uint64_t>(n);
                chunk -= static_cast<std::uint64_t>(n);
                ++physical_reads;
            }
        }
        need(at == spec.xml && physical_reads == spec.reads);
        expected(0U, kIntegrityHeaderBytes);
        expected(spec.table, table.size());
        need(index == reads && reads == spec.reads + 5U && pinned);
    }
};
void verify(Fixture& f) {
    const auto& row = f.spec;
    const auto result = f.observe(f.profile());
    const IntegrityCoverageReceipt wanted{row.extent, row.covered, 2U,        row.chunk, row.count,
                                          row.reads,  row.padding, row.flags, row.tail};
    need(result == wanted);
    f.verify_trace();
}

void positive() {
    phase = "positive";
    std::uint64_t covered = 0U, padding = 0U, hashes = 0U, read_count = 0U;
    for (const auto& row : frozen) {
        role = row.id;
        Fixture f(row);
        verify(f);
        covered += row.covered;
        padding += row.padding;
        hashes += row.count;
        read_count += row.reads;
    }
    need(covered == 442380194U && padding == 76096303U && hashes == 58U && read_count == 6768U);
    // These are intentionally excluded from the covered SHA-1 bytes, not
    // authentication or XML/body validity checks. Both are changed before
    // the same-view invocation; header and table still repeat consistently.
    role = "header-guid-before";
    Fixture header(frozen[kSmall]);
    header.header[24U] ^= 1U;
    verify(header);
    role = "xml-content-before";
    Fixture xml(frozen[kSmall]);
    xml.flip_at = xml.spec.xml + 5U;
    verify(xml);
}

std::size_t directed() {
    phase = "directed";
    std::size_t count = 0U;
    const auto reject = [&](std::string_view name, std::string_view label, std::size_t row, std::size_t reads,
                            auto edit) {
        role = name;
        Fixture f(frozen[row]);
        auto p = f.profile();
        edit(f, p);
        bool refused = false;
        try {
            (void)f.observe(p);
        } catch (const Refusal& e) {
            refused = std::string_view(e.what()) == label;
        } catch (const Cancelled&) {
            refused = label == "cancelled";
        }
        need(refused && f.reads == reads);
        ++count;
    };
    const auto small = [&](std::string_view name, std::string_view label, std::size_t reads, auto edit) {
        reject(name, label, kSmall, reads, edit);
    };
    small("source-short", "integrity source extent", 0U, [](Fixture& f, auto&) { f.extent = 207U; });
    small("source-cap", "integrity source extent", 0U, [](Fixture& f, auto&) { f.extent = kIntegritySourceCap + 1U; });
    small("profile-chunk", "integrity synthetic profile", 0U,
          [](Fixture&, auto& p) { p.chunk = static_cast<SyntheticIntegrityChunk>(99); });
    small("profile-flags", "integrity synthetic profile", 0U,
          [](Fixture&, auto& p) { p.descriptor = static_cast<SyntheticIntegrityDescriptor>(99); });
    small("profile-tail", "integrity synthetic profile", 0U,
          [](Fixture&, auto& p) { p.tail = static_cast<SyntheticIntegrityTail>(99); });
    small("signature", "integrity signature", 1U, [](Fixture& f, auto&) { f.header[0U] ^= 1U; });
    small("revision", "integrity header profile", 1U, [](Fixture& f, auto&) { put(f.header, 12U, 4U, 0x10e00U); });
    small("header-flags", "integrity header flags", 1U, [](Fixture& f, auto&) { put(f.header, 16U, 4U, 1U); });
    small("reserved", "integrity reserved header", 1U, [](Fixture& f, auto&) { f.header[148U] = 1U; });
    small("compression-raw", "integrity compression profile", 1U,
          [](Fixture& f, auto&) { put(f.header, 20U, 4U, 32768U); });
    small("split", "integrity split profile", 1U, [](Fixture& f, auto&) { put(f.header, 42U, 2U, 2U); });
    small("image-zero", "integrity image count", 1U, [](Fixture& f, auto&) { put(f.header, 44U, 4U, 0U); });
    small("image-exceeds-lookup", "integrity lookup count", 1U, [](Fixture& f, auto&) { put(f.header, 44U, 4U, 3U); });
    small("lookup-flags", "integrity raw directory flags", 1U, [](Fixture& f, auto&) { f.header[55U] = 6U; });
    small("xml-flags", "integrity raw directory flags", 1U, [](Fixture& f, auto&) { f.header[79U] = 6U; });
    small("lookup-extent-overflow", "integrity resource extent", 1U,
          [](Fixture& f, auto&) { put(f.header, 56U, 8U, UINT64_MAX); });
    small("lookup-before-header", "integrity resource extent", 1U,
          [](Fixture& f, auto&) { put(f.header, 56U, 8U, 207U); });
    small("lookup-empty", "integrity empty resource", 1U,
          [](Fixture& f, auto&) { set_resource(f.header, 48U, f.spec.lookup, 0U, 2U); });
    small("lookup-raw-mismatch", "integrity raw directory extent", 1U,
          [](Fixture& f, auto&) { put(f.header, 64U, 8U, 99U); });
    small("lookup-row-size", "integrity lookup row extent", 1U,
          [](Fixture& f, auto&) { set_resource(f.header, 48U, f.spec.lookup, 99U, 2U); });
    small("xml-before-lookup-end", "integrity xml placement", 1U,
          [](Fixture& f, auto&) { put(f.header, 80U, 8U, f.spec.xml - 1U); });
    small("xml-extent-overflow", "integrity resource extent", 1U,
          [](Fixture& f, auto&) { put(f.header, 80U, 8U, UINT64_MAX); });
    small("table-absent", "integrity descriptor profile", 1U,
          [](Fixture& f, auto&) { std::fill_n(f.header.begin() + 124, 24U, Byte{0U}); });
    small("table-flags", "integrity descriptor profile", 1U, [](Fixture& f, auto&) { f.header[131U] = 4U; });
    small("table-raw-mismatch", "integrity raw table extent", 1U,
          [](Fixture& f, auto&) { put(f.header, 140U, 8U, 33U); });
    small("table-before-lookup-end", "integrity table placement", 1U,
          [](Fixture& f, auto&) { put(f.header, 132U, 8U, f.spec.xml - 1U); });
    small("table-overlap-xml", "integrity table placement", 1U,
          [](Fixture& f, auto&) { put(f.header, 132U, 8U, f.spec.xml + 10U); });
    small("table-too-short", "integrity table geometry", 1U, [](Fixture& f, auto&) { f.table_extent(11U); });
    small("table-too-large", "integrity table geometry", 1U, [](Fixture& f, auto&) { f.table_extent(93U); });
    small("declared-size", "integrity table size field", 2U, [](Fixture& f, auto&) { put(f.table, 0U, 4U, 31U); });
    small("count-zero", "integrity table count", 2U, [](Fixture& f, auto&) { put(f.table, 4U, 4U, 0U); });
    small("count-five", "integrity table count", 2U, [](Fixture& f, auto&) { put(f.table, 4U, 4U, 5U); });
    small("chunk-zero", "integrity declared chunk", 2U, [](Fixture& f, auto&) { put(f.table, 8U, 4U, 0U); });
    small("chunk-other", "integrity declared chunk", 2U, [](Fixture& f, auto&) { put(f.table, 8U, 4U, 10000000U); });
    small("count-slack", "integrity table size field", 2U, [](Fixture& f, auto&) {
        f.table_extent(52U);
        put(f.table, 0U, 4U, 52U);
    });
    reject("count-ceil", "integrity coverage count", kOneDecimal, 2U, [](Fixture& f, auto&) {
        f.table_extent(32U);
        put(f.table, 0U, 4U, 32U);
        put(f.table, 4U, 4U, 1U);
    });
    small("full-on-partial", "integrity full-only coverage", 2U,
          [](Fixture&, auto& p) { p.tail = SyntheticIntegrityTail::full_only; });
    reject("tail-on-full", "integrity partial-tail coverage", 0U, 2U,
           [](Fixture&, auto& p) { p.tail = SyntheticIntegrityTail::actual_tail; });
    small("cross-actual-to-zero", "integrity digest mismatch", 4U,
          [](Fixture&, auto& p) { p.tail = SyntheticIntegrityTail::zero_pad_tail; });
    reject("cross-zero-to-actual", "integrity digest mismatch", kSmallZero, 4U,
           [](Fixture&, auto& p) { p.tail = SyntheticIntegrityTail::actual_tail; });
    small("digest-first", "integrity digest mismatch", 4U, [](Fixture& f, auto&) { f.table[12U] ^= 1U; });
    reject("digest-last", "integrity digest mismatch", kOneDecimal,
           static_cast<std::size_t>(frozen[kOneDecimal].reads + 3U), [](Fixture& f, auto&) { f.table.back() ^= 1U; });
    small("covered-data", "integrity digest mismatch", 4U, [](Fixture& f, auto&) { f.flip_at = 208U; });
    reject("covered-gap", "integrity digest mismatch", kWindowPlus, 5U, [](Fixture& f, auto&) { f.flip_at = 1000U; });
    small("covered-lookup", "integrity digest mismatch", 4U, [](Fixture& f, auto&) { f.flip_at = f.spec.lookup + 5U; });
    constexpr std::array<std::string_view, 6U> short_names{"short-header",   "short-prefix",       "short-list",
                                                           "short-coverage", "short-final-header", "short-final-table"};
    for (std::size_t i = 0U; i < short_names.size(); ++i)
        small(short_names[i], "integrity read count", i + 1U, [i](Fixture& f, auto&) { f.short_read_at = i + 1U; });
    small("pin-before", "integrity source continuity", 0U, [](Fixture& f, auto&) { f.pinned = false; });
    small("pin-after-read", "integrity source continuity", 1U, [](Fixture& f, auto&) { f.lose_pin_read_at = 1U; });
    small("pin-after-checkpoint", "integrity source continuity", 0U,
          [](Fixture& f, auto&) { f.lose_pin_checkpoint_at = 1U; });
    small("header-final-repeat", "integrity header repeat", 5U, [](Fixture& f, auto&) {
        f.alter_read_at = 5U;
        f.alter_read_index = 24U;
    });
    small("table-final-repeat", "integrity table repeat", 6U, [](Fixture& f, auto&) {
        f.alter_read_at = 6U;
        f.alter_read_index = 12U;
    });
    small("cancel-first", "cancelled", 0U, [](Fixture& f, auto&) { f.cancel_checkpoint_at = 1U; });
    small("cancel-coverage", "cancelled", 3U, [](Fixture& f, auto&) { f.cancel_checkpoint_at = 4U; });
    need(count == 58U);
    return count;
}

void previous_guards() {
    phase = "previous-guards";
    role = "contiguous-integrity-held";
    Fixture f(frozen[kSmall]);
    std::vector<Byte> body(static_cast<std::size_t>(f.extent));
    need(f.read(0U, std::span(body)) == body.size());
    bool refused = false;
    try {
        (void)parse(View(body));
    } catch (const Refusal& e) {
        refused = std::string_view(e.what()) == "integrity table held";
    }
    need(refused);
    role = "streamed-integrity-held";
    Fixture streamed(frozen[kSmall]);
    ClassicDirectoryScratch d{};
    ClassicResourceScratch g{};
    refused = false;
    try {
        (void)parse_classic_directory_read_at(
            streamed.extent, d, g, [&](std::uint64_t at, std::span<Byte> out) { return streamed.read(at, out); },
            [&]() { streamed.checkpoint(); }, [&]() { return streamed.pinned; });
    } catch (const Refusal& e) {
        refused = std::string_view(e.what()) == "integrity table held";
    }
    need(refused && streamed.reads == 1U);
}
}  // namespace

int main() {
    try {
        positive();
        const auto count = directed();
        previous_guards();
        need(count == 58U);
        std::cout << "FLITZ_WIM_INTEGRITY_TABLE_SYNTHETIC positives=30 excluded=2 refused=58 old_guard=2 "
                     "raw_covered=442380194 pad=76096303 hash_rows=58 coverage_reads=6768 "
                     "declared_profile=EXPLICIT stock=NO authenticity=NO output=NO\n";
        return std::cout ? 0 : 78;
    } catch (const Refusal& e) {
        std::cerr << "FLITZ_WIM_INTEGRITY_TABLE_SYNTHETIC HOLD phase=" << phase << " row=" << role
                  << " reason=" << e.what() << '\n';
    } catch (...) {
        std::cerr << "FLITZ_WIM_INTEGRITY_TABLE_SYNTHETIC HOLD phase=" << phase << " row=" << role << '\n';
    }
    return 78;
}

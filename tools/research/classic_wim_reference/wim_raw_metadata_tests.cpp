#include "wim_raw_metadata.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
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
        require(std::string_view(error.what()) == expected, "raw metadata incorrect refusal");
        ++refusals;
        return;
    }
    throw std::runtime_error("raw metadata expected refusal");
}
void put(Bytes& out, std::size_t at, std::size_t n, std::uint64_t x) {
    require(at <= out.size() && n <= out.size() - at && n <= 8U, "raw test edit extent");
    for (std::size_t i = 0U; i < n; ++i)
        out[at + i] = static_cast<w::Byte>(x >> (8U * i));
}
Bytes from_hex(std::string_view text) {
    require(text.size() % 2U == 0U, "raw oracle extent");
    const auto nibble = [](char ch) -> unsigned {
        if (ch >= '0' && ch <= '9')
            return static_cast<unsigned>(ch - '0');
        if (ch >= 'a' && ch <= 'f')
            return static_cast<unsigned>(ch - 'a') + 10U;
        throw std::runtime_error("raw oracle hex");
    };
    Bytes out;
    out.reserve(text.size() / 2U);
    for (std::size_t i = 0U; i < text.size(); i += 2U)
        out.push_back(static_cast<w::Byte>(16U * nibble(text[i]) + nibble(text[i + 1U])));
    return out;
}
w::Hash digest(std::string_view text) {
    const auto value = from_hex(text);
    require(value.size() == 20U, "raw oracle hash");
    w::Hash out{};
    std::copy(value.begin(), value.end(), out.begin());
    return out;
}
Bytes read_fixture(const char* path) {
    std::ifstream in(path, std::ios::binary);
    require(in.is_open(), "raw fixture open");
    Bytes out(1715U);
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    require(in.gcount() == static_cast<std::streamsize>(out.size()), "raw fixture extent");
    char tail{};
    in.read(&tail, 1);
    require(in.eof() && !in.bad() && in.gcount() == 0, "raw fixture EOF");
    return out;
}
void append(Bytes& out, w::View value) {
    out.insert(out.end(), value.begin(), value.end());
}
void descriptor(Bytes& out, std::size_t at, std::size_t offset, std::size_t size, w::Byte flags) {
    put(out, at, 7U, size);
    put(out, at + 7U, 1U, flags);
    put(out, at + 8U, 8U, offset);
    put(out, at + 16U, 8U, size);
}
struct DataFixture {
    Bytes data;
    std::uint32_t refs;
};
// Authored small raw classic envelope, using exact old header shape and raw
// SHA1 consistency. No claim Windows produced this synthetic metadata.
Bytes make_archive(const Bytes& original, const Bytes& metadata, const std::vector<DataFixture>& data) {
    Bytes out(original.begin(), original.begin() + 208);
    std::vector<w::Entry> records;
    for (const auto& item : data) {
        records.push_back(
            {{{out.size(), item.data.size()}, item.data.size(), 0U}, 1U, item.refs, w::legacy_sha1(item.data)});
        append(out, item.data);
    }
    const auto metadata_at = out.size();
    append(out, metadata);
    records.insert(records.begin(),
                   w::Entry{{{metadata_at, metadata.size()}, metadata.size(), 2U}, 1U, 1U, w::legacy_sha1(metadata)});
    const auto lookup = out.size();
    out.resize(lookup + 50U * records.size());
    for (std::size_t i = 0U; i < records.size(); ++i) {
        const auto& entry = records[i];
        const auto at = lookup + 50U * i;
        descriptor(out, at, static_cast<std::size_t>(entry.resource.stored.offset),
                   static_cast<std::size_t>(entry.resource.stored.size), entry.resource.flags);
        put(out, at + 24U, 2U, entry.part);
        put(out, at + 26U, 4U, entry.refs);
        std::copy(entry.hash.begin(), entry.hash.end(), out.begin() + static_cast<std::ptrdiff_t>(at + 30U));
    }
    const auto xml = out.size();
    out.push_back(255U);
    out.push_back(254U);
    descriptor(out, 48U, lookup, 50U * records.size(), 2U);
    descriptor(out, 72U, xml, 2U, 2U);
    return out;
}
Bytes entry(std::uint32_t attr, std::uint64_t child, std::string_view name, std::string_view other,
            const w::Hash& hash = {}) {
    const auto long_bytes = 2U * name.size(), short_bytes = 2U * other.size();
    const auto used = 102U + long_bytes + 2U + (other.empty() ? 0U : short_bytes + 2U);
    Bytes out((used + 7U) / 8U * 8U, 0U);
    put(out, 0U, 8U, out.size());
    put(out, 8U, 4U, attr);
    put(out, 12U, 4U, UINT32_MAX);
    put(out, 16U, 8U, child);
    std::copy(hash.begin(), hash.end(), out.begin() + 64);
    put(out, 98U, 2U, short_bytes);
    put(out, 100U, 2U, long_bytes);
    for (std::size_t i = 0U; i < name.size(); ++i)
        put(out, 102U + 2U * i, 2U, static_cast<unsigned char>(name[i]));
    for (std::size_t i = 0U; i < other.size(); ++i)
        put(out, 104U + long_bytes + 2U * i, 2U, static_cast<unsigned char>(other[i]));
    return out;
}
void terminator(Bytes& out) {
    out.insert(out.end(), 8U, w::Byte{0});
}
Bytes root_prefix() {
    Bytes out{8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
    append(out, entry(16U, 120U, "", ""));
    terminator(out);
    return out;
}
Bytes files(const std::vector<Bytes>& entries) {
    auto out = root_prefix();
    for (const auto& item : entries)
        append(out, item);
    terminator(out);
    return out;
}
constexpr std::string_view kDistinctMetadata =
    "0800000000000000680000000000000010000000ffffffff780000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000a00000000000000020000000ffffffff0000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000df58248c414f342c81e056b40bee12d17a08bf61000000000000000000000000000018001800560065007200"
    "79004c006f006e0067002e00740078007400000056004500520059004c004f007e0031002e0054005800540000000000000000000000000000"
    "000000";
}  // namespace

int main(int argc, char** argv) {
    require(argc == 2, "exact basic.wim fixture required");
    const auto original = read_fixture(argv[1]);
    const auto invent = w::raw_inventory(original);
    require(invent.metadata.stored == w::Range{225U, 560U} && invent.nodes.size() == 4U && invent.output_bytes == 17U &&
                invent.retained_path_charge == 212U,
            "raw authentic inventory totals");
    constexpr std::array<std::size_t, 4U> offsets{8U, 120U, 256U, 408U}, lengths{104U, 136U, 144U, 144U};
    constexpr std::array<std::string_view, 4U> paths{"", "nested", "root.txt", "nested/hello.txt"},
        names{"", "nested", "root.txt", "hello.txt"};
    constexpr std::array<std::array<std::uint64_t, 3U>, 4U> times{
        {{UINT64_C(134261113356381944), UINT64_C(134261113356411929), UINT64_C(134261113356411929)},
         {UINT64_C(134261113356381944), UINT64_C(134261113356421924), UINT64_C(134261113356421924)},
         {UINT64_C(134261113356411929), UINT64_C(134261113356411929), UINT64_C(134261113356411929)},
         {UINT64_C(134261113356421924), UINT64_C(134261113356421924), UINT64_C(134261113356421924)}}};
    for (std::size_t i = 0U; i < 4U; ++i) {
        const auto& node = invent.nodes[i];
        require(node.offset == offsets[i] && node.extent == lengths[i] && node.path == paths[i] &&
                    node.long_name == names[i] && node.short_name == names[i] && node.filetimes == times[i] &&
                    node.security_id == UINT32_MAX && node.directory == (i < 2U),
                "raw authentic record identity");
    }
    require(invent.nodes[0].child == 120U && invent.nodes[1].child == 408U &&
                invent.nodes[2].file.stored == w::Range{217U, 8U} && invent.nodes[3].file.stored == w::Range{208U, 9U},
            "raw actual reference join");
    const auto ref = digest("df58248c414f342c81e056b40bee12d17a08bf61");
    const std::vector<DataFixture> one{{Bytes{42U}, 1U}};
    const auto distinct = from_hex(kDistinctMetadata);
    require(distinct.size() == 288U && w::legacy_sha1(distinct) == digest("8ee4d09a24e621d9d198b8f6fc04f1c6cd48e73a"),
            "raw independent distinct-name metadata identity");
    const auto distinct_raw = make_archive(original, distinct, one);
    const auto distinct_inventory = w::raw_inventory(distinct_raw);
    require(distinct_inventory.nodes.size() == 2U && distinct_inventory.nodes[1].long_name == "VeryLong.txt" &&
                distinct_inventory.nodes[1].short_name == "VERYLO~1.TXT" &&
                distinct_inventory.nodes[1].path == "VeryLong.txt",
            "raw distinct long vs short primary");
    const auto first = entry(32U, 0U, "Foo.txt", "FOO~1.TXT", ref),
               second = entry(32U, 0U, "Bar.txt", "BAR~1.TXT", ref);
    const std::vector<DataFixture> two_refs{{Bytes{42U}, 2U}};
    const auto shared = w::raw_inventory(make_archive(original, files({first, second}), two_refs));
    require(shared.nodes.size() == 3U && shared.output_bytes == 2U && shared.nodes[1].file == shared.nodes[2].file &&
                shared.nodes[1].path != shared.nodes[2].path,
            "raw independent names same content ref");
    auto empty_dir = root_prefix();
    auto directory = entry(16U, 8U, "empty", "");
    put(directory, 16U, 8U, 120U + directory.size() + 8U);
    append(empty_dir, directory);
    terminator(empty_dir);
    terminator(empty_dir);
    const auto empty = w::raw_inventory(make_archive(original, empty_dir, {}));
    require(empty.nodes.size() == 2U && empty.nodes[1].directory && empty.output_bytes == 0U,
            "raw empty explicit child list");

    std::size_t refusals = 0U;
    const auto mutate = [&](std::size_t offset, std::size_t width, std::uint64_t value, std::string_view expected) {
        auto wrong = original;
        put(wrong, 225U + offset, width, value);
        const auto hash = w::legacy_sha1(w::View(wrong).subspan(225U, 560U));
        std::copy(hash.begin(), hash.end(), wrong.begin() + 815);
        require(w::verify_raw_lookup(wrong).entries.size() == 3U, "raw malformed metadata reached digest gate");
        rejected([&] { (void)w::raw_inventory(wrong); }, expected, refusals);
    };
    mutate(4U, 4U, 1U, "raw security table held");
    mutate(0U, 4U, 16U, "raw security table held");
    mutate(20U, 4U, 0U, "raw security reference held");
    mutate(32U, 8U, 1U, "raw reserved dentry held");
    mutate(96U, 8U, 1U, "raw hardlink/reparse held");
    mutate(216U, 2U, 1U, "raw named streams held");
    mutate(264U, 4U, 0x400U, "raw attributes held");
    mutate(8U, 8U, 103U, "raw dentry extent");
    mutate(8U, 8U, UINT64_MAX, "raw dentry extent");
    mutate(16U, 4U, 32U, "raw root entry shape");
    mutate(272U, 8U, 120U, "raw file child offset");
    mutate(184U, 1U, 1U, "raw directory geometry");
    mutate(136U, 8U, 409U, "raw directory geometry");
    mutate(136U, 8U, 8U, "raw child reuse");
    mutate(136U, 8U, 128U, "raw list overlap");
    mutate(24U, 8U, 0U, "raw directory geometry");
    mutate(220U, 2U, 11U, "raw name extent");
    mutate(220U, 2U, 256U, "raw name extent");
    mutate(234U, 2U, 1U, "raw name terminator");
    mutate(248U, 2U, 1U, "raw name terminator");
    mutate(250U, 1U, 1U, "raw dentry padding");
    mutate(222U, 2U, 0x03a9U, "raw ASCII name profile held");
    mutate(358U, 2U, static_cast<unsigned char>(':'), "raw unsafe name");
    mutate(320U, 1U, 1U, "raw data hash missing");
    // Authenticated source bodies are not confused with authored metadata controls.
    const std::vector<DataFixture> actual_data{{Bytes(original.begin() + 208, original.begin() + 217), 1U},
                                               {Bytes(original.begin() + 217, original.begin() + 225), 1U}};
    Bytes short_metadata(original.begin() + 225, original.begin() + 777);
    auto wrong = make_archive(original, short_metadata, actual_data);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw list terminator absent", refusals);
    short_metadata = Bytes(original.begin() + 225, original.begin() + 785);
    terminator(short_metadata);
    wrong = make_archive(original, short_metadata, actual_data);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw metadata closure", refusals);
    wrong = make_archive(original, files({first, entry(32U, 0U, "foo.TXT", "BAR~1.TXT", ref)}), two_refs);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw sibling alias", refusals);
    wrong = make_archive(original, files({first, entry(32U, 0U, "Other.txt", "FOO.TXT", ref)}), two_refs);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw sibling alias", refusals);
    for (const auto* name : {"CON.txt", "CONIN$.txt", "COM1 .txt", "bad.", "bad "}) {
        wrong = make_archive(original, files({entry(32U, 0U, name, "", ref)}), one);
        rejected([&] { (void)w::raw_inventory(wrong); }, "raw unsafe name", refusals);
    }
    wrong = original;
    put(wrong, 861U, 4U, 2U);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw lookup reference closure", refusals);
    wrong = make_archive(original, files({first, second}), one);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw data reference count", refusals);
    wrong = make_archive(original, files({first}), {{Bytes{42U}, 1U}, {Bytes{43U}, 1U}});
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw lookup reference closure", refusals);
    wrong = make_archive(original, files({}), {});
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw inventory empty", refusals);
    {
        w::RawMetadataLimits cap;
        cap.output_bytes = 16U;
        rejected([&] { (void)w::raw_inventory(original, {}, cap); }, "raw output limit", refusals);
    }
    {
        w::RawMetadataLimits cap;
        cap.path_bytes = 5U;
        rejected([&] { (void)w::raw_inventory(original, {}, cap); }, "raw path extent", refusals);
    }
    {
        w::RawMetadataLimits cap;
        cap.path_metadata_bytes = 211U;
        rejected([&] { (void)w::raw_inventory(original, {}, cap); }, "raw retained path limit", refusals);
    }
    {
        w::RawMetadataLimits cap;
        cap.records = 3U;
        rejected([&] { (void)w::raw_inventory(original, {}, cap); }, "raw metadata record limit", refusals);
    }
    {
        w::RawMetadataLimits cap;
        cap.depth = 1U;
        rejected([&] { (void)w::raw_inventory(original, {}, cap); }, "raw metadata child limit", refusals);
    }
    {
        w::RawMetadataLimits cap;
        ++cap.name_bytes;
        rejected([&] { (void)w::raw_inventory(original, {}, cap); }, "raw metadata hard limit", refusals);
    }
    wrong = original;
    put(wrong, 16U, 4U, 0x20082U);
    put(wrong, 20U, 4U, 32768U);
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw metadata archive profile held", refusals);
    wrong = original;
    wrong[208U] ^= w::Byte{1};
    const auto changed = digest("10fefde651cb8f5e9111a57a165d979f9f98cab4");
    std::copy(changed.begin(), changed.end(), wrong.begin() + 865);
    require(w::verify_raw_lookup(wrong).entries.size() == 3U, "raw internally consistent changed content");
    rejected([&] { (void)w::raw_inventory(wrong); }, "raw data hash missing", refusals);
    wrong = original;
    wrong[225U] ^= w::Byte{1};
    rejected([&] { (void)w::raw_inventory(wrong); }, "legacy WIM resource digest mismatch", refusals);
    require(refusals == 46U, "raw metadata refusal count");
    std::printf(
        "raw WIM metadata: 3 authentic entries, distinct-name/shared-content/empty-list controls, %zu refusals OK\n",
        refusals);
}

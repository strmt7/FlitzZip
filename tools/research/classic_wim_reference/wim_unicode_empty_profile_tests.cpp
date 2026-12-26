#include "wim/classic/wim_classic_owned.hpp"
#include "wim_raw_writer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Authored private Unicode/empty profile controls. The original ASCII writer
// remains unchanged; bounded mutations keep complete resource geometry and
// recompute the metadata digest. No publisher image or Windows ordinal claim.
namespace w = flitz::research::wim;
using Bytes = std::vector<w::Byte>;

namespace {
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("Unicode metadata control failed");
}
void put(Bytes& bytes, std::size_t at, std::size_t width, std::uint64_t value) {
    require(width <= 8U && at <= bytes.size() && width <= bytes.size() - at);
    for (std::size_t i = 0U; i < width; ++i)
        bytes[at + i] = static_cast<w::Byte>((value >> (8U * i)) & 255U);
}
template <typename Action> void refuses(Action&& action, std::string_view expected, std::size_t& count) {
    try {
        action();
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == expected);
        ++count;
        return;
    }
    throw std::runtime_error("Unicode metadata refusal absent");
}
bool test_component(std::string_view name) {
    // Test-only admission; real Windows delegates to existing path policy.
    return name != "blocked.txt" && name != "COM\xc2\xb9";
}
char16_t test_fold(char16_t c) {
    if (c >= u'a' && c <= u'z')
        return static_cast<char16_t>(c - u'a' + u'A');
    // One directed synthetic non-ASCII equivalence, not a Unicode fold table.
    return c == u'\u00e9' ? u'\u00c9' : c;
}
int test_alias_compare(std::u16string_view a, std::u16string_view b) {
    const auto count = std::min(a.size(), b.size());
    for (std::size_t i = 0U; i < count; ++i) {
        const auto x = test_fold(a[i]), y = test_fold(b[i]);
        if (x != y)
            return x < y ? -1 : 1;
    }
    return a.size() == b.size() ? 0 : (a.size() < b.size() ? -1 : 1);
}
constexpr w::RawMetadataProfile profile{w::RawMetadataProfileKind::unicode_names_and_empty_files, test_component,
                                        test_alias_compare};
constexpr std::array<w::Byte, 16U> body{1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U, 9U, 10U, 11U, 12U, 13U, 14U, 15U, 16U};
struct Fixture {
    Bytes bytes;
    w::RawInventory inventory;
    w::Summary summary;
};
Fixture make_fixture(bool pair) {
    w::RawWriteImage image;
    image.guid[0] = 1U;
    image.name = "Unicode fixture";
    if (pair) {
        image.entries = {{.path = "a", .directory = false, .filetimes = {}, .bytes = body},
                         {.path = "b", .directory = false, .filetimes = {}, .bytes = body}};
    } else {
        image.entries = {{.path = "CAFE", .directory = true, .filetimes = {}, .bytes = {}},
                         {.path = "CAFE/12345.txt", .directory = false, .filetimes = {}, .bytes = body},
                         {.path = "empty-a.txt", .directory = false, .filetimes = {}, .bytes = body}};
    }
    auto bytes = w::write_raw_image(image);
    auto inventory = w::raw_inventory(bytes);
    auto summary = w::parse(bytes);
    require(inventory.output_bytes == 32U && summary.entries.size() == 2U);
    return {std::move(bytes), std::move(inventory), std::move(summary)};
}
const w::RawNode& node(const Fixture& f, std::string_view path) {
    const auto it = std::ranges::find_if(f.inventory.nodes, [path](const auto& n) { return n.path == path; });
    require(it != f.inventory.nodes.end());
    return *it;
}
std::size_t record_at(const Fixture& f, std::string_view path) {
    return static_cast<std::size_t>(f.inventory.metadata.stored.offset) + node(f, path).offset;
}
void name(Fixture& f, std::string_view path, std::u16string_view units) {
    const auto at = record_at(f, path);
    require(w::get(f.bytes, at + 100U, 2U) == 2U * units.size());
    for (std::size_t i = 0U; i < units.size(); ++i)
        put(f.bytes, at + 102U + 2U * i, 2U, units[i]);
}
void short_name(Fixture& f, std::string_view path, char16_t unit) {
    const auto& n = node(f, path);
    const auto at = record_at(f, path);
    require(w::get(f.bytes, at + 100U, 2U) == 2U && n.extent >= 110U);
    require(w::get(f.bytes, at + 98U, 2U) == 0U);
    put(f.bytes, at + 98U, 2U, 2U);
    put(f.bytes, at + 106U, 2U, unit);
    put(f.bytes, at + 108U, 2U, 0U);
}
std::size_t lookup_row(const Fixture& f, bool metadata) {
    const auto i = std::ranges::find_if(f.summary.entries,
                                        [metadata](const auto& row) { return (row.resource.flags == 2U) == metadata; });
    require(i != f.summary.entries.end());
    return static_cast<std::size_t>(f.summary.lookup.stored.offset) +
           50U * static_cast<std::size_t>(i - f.summary.entries.begin());
}
void refresh(Fixture& f) {
    const auto digest = w::legacy_sha1(w::extent(f.bytes, f.inventory.metadata));
    const auto at = lookup_row(f, true) + 30U;
    require(at <= f.bytes.size() && digest.size() <= f.bytes.size() - at);
    std::ranges::copy(digest, f.bytes.begin() + static_cast<std::ptrdiff_t>(at));
}
Bytes utf16_ascii(std::string_view in) {
    Bytes out;
    for (const char c : in) {
        out.push_back(static_cast<w::Byte>(static_cast<unsigned char>(c)));
        out.push_back(0U);
    }
    return out;
}
void empty_file(Fixture& f, bool fix_refs = true) {
    const auto at = record_at(f, "empty-a.txt");
    std::fill_n(f.bytes.begin() + static_cast<std::ptrdiff_t>(at + 64U), w::Hash{}.size(), w::Byte{0U});
    if (fix_refs) {
        const auto row = lookup_row(f, false);
        require(w::get(f.bytes, row + 26U, 4U) == 2U);
        put(f.bytes, row + 26U, 4U, 1U);
    }
    const auto xml = w::extent(f.bytes, f.summary.xml);
    const auto old = utf16_ascii("<TOTALBYTES>32</TOTALBYTES>");
    const auto next = utf16_ascii("<TOTALBYTES>16</TOTALBYTES>");
    require(old.size() == next.size());
    const auto pos = std::search(xml.begin(), xml.end(), old.begin(), old.end());
    require(pos != xml.end());
    require(std::search(pos + static_cast<std::ptrdiff_t>(old.size()), xml.end(), old.begin(), old.end()) == xml.end());
    const auto offset =
        static_cast<std::size_t>(f.summary.xml.stored.offset) + static_cast<std::size_t>(pos - xml.begin());
    std::ranges::copy(next, f.bytes.begin() + static_cast<std::ptrdiff_t>(offset));
}
void unicode_names(Fixture& f) {
    name(f, "CAFE", u"caf\u00e9");
    name(f, "CAFE/12345.txt", u"\u65e5\u672c-\U0001f680.txt");
    name(f, "empty-a.txt", u"empty-\u00e9.txt");
}
const w::RawDecodedMember& member(const w::RawDecodedImage& image, std::string_view path) {
    const auto it = std::ranges::find_if(image.members, [path](const auto& n) { return n.path == path; });
    require(it != image.members.end());
    return *it;
}
}  // namespace

int main() {
    try {
        constexpr std::string_view dir = "caf\xc3\xa9";
        constexpr std::string_view nested = "caf\xc3\xa9/\xe6\x97\xa5\xe6\x9c\xac-\xf0\x9f\x9a\x80.txt";
        constexpr std::string_view empty = "empty-\xc3\xa9.txt";
        std::size_t positives = 0U, refusals = 0U;
        const auto ascii = make_fixture(false);
        require(w::decode_raw_image_owned(ascii.bytes, 32U).logical_bytes == 32U);
        ++positives;

        auto both = ascii;
        unicode_names(both);
        empty_file(both);
        refresh(both);
        const auto inventory = w::raw_inventory(both.bytes, {}, {}, profile);
        require(inventory.nodes.size() == 4U && inventory.output_bytes == 16U &&
                inventory.retained_path_charge == 272U);
        const auto zero = std::ranges::find_if(inventory.nodes, [](const auto& n) { return n.empty_without_resource; });
        require(zero != inventory.nodes.end() && zero->path == empty && !zero->directory && zero->file.logical == 0U &&
                zero->file.stored.size == 0U && zero->file.stored.offset == 0U);
        const auto raw = w::decode_raw_image_owned(both.bytes, 16U, {}, {}, profile);
        std::size_t decoder_calls = 0U, checkpoints = 0U;
        const auto owned = w::decode_classic_image_owned(
            both.bytes, 16U, 1024U * 1024U,
            [&](w::Codec, w::View, std::span<w::Byte>) {
                ++decoder_calls;
                return false;
            },
            [&] { ++checkpoints; }, {}, {}, profile);
        for (const auto* image : {&raw, &owned}) {
            require(image->logical_bytes == 16U && image->members.size() == 3U);
            require(member(*image, dir).directory);
            require(member(*image, empty).bytes.empty() && !member(*image, empty).directory);
            require(std::ranges::equal(member(*image, nested).bytes, body));
        }
        require(decoder_calls == 0U && checkpoints > 0U);
        ++positives;
        refuses([&] { (void)w::raw_inventory(both.bytes); }, "raw ASCII name profile held", refusals);
        auto only_names = ascii;
        unicode_names(only_names);
        refresh(only_names);
        require(w::raw_inventory(only_names.bytes, {}, {}, profile).output_bytes == 32U);
        ++positives;
        auto only_empty = ascii;
        empty_file(only_empty);
        refresh(only_empty);
        require(w::raw_inventory(only_empty.bytes, {}, {}, profile).output_bytes == 16U);
        ++positives;
        refuses([&] { (void)w::raw_inventory(only_empty.bytes); }, "raw data hash missing", refusals);
        for (const auto bad : {0xd800U, 0xdc00U, 0U}) {
            auto wrong = both;
            put(wrong.bytes, record_at(wrong, "CAFE/12345.txt") + 102U, 2U, bad);
            refresh(wrong);
            refuses([&] { (void)w::raw_inventory(wrong.bytes, {}, {}, profile); },
                    bad == 0U ? "raw Unicode name NUL" : "raw Unicode name surrogate", refusals);
        }
        auto aliases = make_fixture(true);
        name(aliases, "a", u"\u00e9");
        short_name(aliases, "a", u'\u00c9');
        refresh(aliases);
        require(w::raw_inventory(aliases.bytes, {}, {}, profile).output_bytes == 32U);
        ++positives;
        auto foreign = make_fixture(true);
        name(foreign, "a", u"\u00e9");
        name(foreign, "b", u"\u00c9");
        refresh(foreign);
        refuses([&] { (void)w::raw_inventory(foreign.bytes, {}, {}, profile); }, "raw sibling alias", refusals);
        foreign = make_fixture(true);
        name(foreign, "a", u"\u00e9");
        short_name(foreign, "a", u'x');
        name(foreign, "b", u"X");
        refresh(foreign);
        refuses([&] { (void)w::raw_inventory(foreign.bytes, {}, {}, profile); }, "raw sibling alias", refusals);
        auto unsafe = make_fixture(true);
        name(unsafe, "a", u"/");
        refresh(unsafe);
        refuses([&] { (void)w::raw_inventory(unsafe.bytes, {}, {}, profile); }, "raw unsafe Unicode name", refusals);
        auto callback_refusal = ascii;
        name(callback_refusal, "empty-a.txt", u"blocked.txt");
        refresh(callback_refusal);
        refuses([&] { (void)w::raw_inventory(callback_refusal.bytes, {}, {}, profile); }, "raw unsafe Unicode name",
                refusals);
        auto reserved_stem = ascii;
        name(reserved_stem, "empty-a.txt", u"COM\u00b9 .abcde");
        refresh(reserved_stem);
        refuses([&] { (void)w::raw_inventory(reserved_stem.bytes, {}, {}, profile); }, "raw unsafe Unicode name",
                refusals);
        auto cap = w::RawMetadataLimits{};
        cap.path_metadata_bytes = 271U;
        refuses([&] { (void)w::raw_inventory(both.bytes, {}, cap, profile); }, "raw retained path limit", refusals);
        refuses([&] { (void)w::decode_raw_image_owned(both.bytes, 15U, {}, {}, profile); }, "raw output limit",
                refusals);
        auto unmatched = ascii;
        empty_file(unmatched, false);
        refresh(unmatched);
        refuses([&] { (void)w::raw_inventory(unmatched.bytes, {}, {}, profile); }, "raw lookup reference closure",
                refusals);
        auto missing = both;
        missing.bytes[record_at(missing, "CAFE/12345.txt") + 64U] ^= 1U;
        refresh(missing);
        refuses([&] { (void)w::raw_inventory(missing.bytes, {}, {}, profile); }, "raw data hash missing", refusals);
        auto zero_lookup = both;
        std::fill_n(zero_lookup.bytes.begin() + static_cast<std::ptrdiff_t>(lookup_row(zero_lookup, false) + 30U),
                    w::Hash{}.size(), w::Byte{0U});
        refuses([&] { (void)w::raw_inventory(zero_lookup.bytes, {}, {}, profile); }, "zero lookup hash", refusals);
        auto wrong_profile = profile;
        wrong_profile.compare = nullptr;
        refuses([&] { (void)w::raw_inventory(both.bytes, {}, {}, wrong_profile); }, "raw metadata profile callbacks",
                refusals);
        require(positives == 5U && refusals == 16U);
        std::printf(
            "FLITZ_WIM_UNICODE_EMPTY_PROFILE positives=%zu refusals=%zu logical=16 alias=TEST_ONLY shipping=NO\n",
            positives, refusals);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}

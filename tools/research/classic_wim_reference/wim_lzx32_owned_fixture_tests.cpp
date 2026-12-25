#include "wim_classic_owned.hpp"
#include "wim_lzx32_decode.hpp"
#include "wim_raw_writer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Original, separately authored, complete synthetic classic WIM resource
// fixture for the internal shared owned reader and actual LZX32 decoder.
// No publisher image, undocumented API, production default or retail claim.
namespace {
namespace wim = flitz::research::wim;
namespace lzx = wim::lzx32;
using Bytes = std::vector<wim::Byte>;

void need(bool valid, const char* message) {
    if (!valid) {
        throw std::runtime_error(message);
    }
}

// This is an encoder for one deliberately simple independent-window fixture,
// not a general LZX writer. The pretree consists of the four fixed symbols
// 0/16/17/18, all length two, in canonical order. It never uses the decoder
// implementation to produce input or expected plaintext.
class FixedBits final {
  public:
    void field(unsigned value, unsigned width) {
        need(width <= 16U && value < (1U << width), "fixture bit geometry");
        for (unsigned left = width; left != 0U; --left) {
            accumulator_ = accumulator_ * 2U + ((value >> (left - 1U)) & 1U);
            if (++occupied_ == 16U) {
                bytes_.push_back(static_cast<wim::Byte>(accumulator_));
                bytes_.push_back(static_cast<wim::Byte>(accumulator_ >> 8U));
                accumulator_ = 0U;
                occupied_ = 0U;
            }
        }
    }

    void zeros(std::size_t count) {
        while (count != 0U) {
            if (count >= 20U) {
                const auto n = (std::min)(count, std::size_t{51U});
                field(3U, 2U);
                field(static_cast<unsigned>(n - 20U), 5U);
                count -= n;
            } else if (count >= 4U) {
                field(2U, 2U);
                field(static_cast<unsigned>(count - 4U), 4U);
                count = 0U;
            } else {
                field(0U, 2U);
                --count;
            }
        }
    }

    void tree(std::size_t count, std::span<const unsigned> active) {
        for (unsigned i = 0U; i < 20U; ++i) {
            field(i == 0U || i == 16U || i == 17U || i == 18U ? 2U : 0U, 4U);
        }
        std::size_t cursor{};
        for (const auto symbol : active) {
            need(cursor <= symbol && symbol < count, "fixture active symbol");
            zeros(symbol - cursor);
            field(1U, 2U);  // 16: previous zero length minus 16 modulo 17.
            cursor = static_cast<std::size_t>(symbol) + 1U;
        }
        zeros(count - cursor);
    }

    [[nodiscard]] Bytes finish() {
        if (occupied_ != 0U) {
            field(0U, 16U - occupied_);
        }
        return std::move(bytes_);
    }

  private:
    Bytes bytes_;
    unsigned accumulator_{};
    unsigned occupied_{};
};

Bytes compressed_repeat(wim::Byte literal) {
    need(literal == 'A' || literal == 'B', "fixture literal");
    FixedBits bits;
    bits.field(1U, 3U);  // Verbatim block.
    bits.field(1U, 1U);  // Exactly one 32768-byte window.
    const std::array<unsigned, 1U> literal_tree{literal};
    const std::array<unsigned, 1U> match_tree{7U};  // Main symbol 263.
    const std::array<unsigned, 2U> length_tree{0U, 248U};
    bits.tree(256U, literal_tree);
    bits.tree(240U, match_tree);
    bits.tree(249U, length_tree);
    bits.field(0U, 1U);  // Literal, canonical code 0.
    for (unsigned i = 0U; i < 127U; ++i) {
        bits.field(1U, 1U);  // Recent slot zero, length class seven.
        bits.field(1U, 1U);  // The maximum length extension (248).
    }
    for (unsigned i = 0U; i < 128U; ++i) {
        bits.field(0U, 1U);
    }
    // Logical extent = 1 + 127 * (9 + 248) + 128 = 32768.
    return bits.finish();
}

void put(Bytes& bytes, std::size_t at, std::size_t width, std::uint64_t value) {
    need(width != 0U && width <= 8U && at <= bytes.size() && width <= bytes.size() - at, "fixture field bounds");
    need(width == 8U || value < (UINT64_C(1) << (8U * width)), "fixture integer width");
    for (std::size_t i = 0U; i < width; ++i) {
        bytes[at + i] = static_cast<wim::Byte>(value >> (8U * i));
    }
}

void desc(Bytes& bytes, std::size_t at, const wim::Resource& resource) {
    put(bytes, at, 7U, resource.stored.size);
    put(bytes, at + 7U, 1U, resource.flags);
    put(bytes, at + 8U, 8U, resource.stored.offset);
    put(bytes, at + 16U, 8U, resource.logical);
}

std::size_t append(Bytes& bytes, wim::View body) {
    constexpr std::size_t cap = 1024U * 1024U;
    need(bytes.size() <= cap && body.size() <= cap - bytes.size(), "fixture archive cap");
    const auto offset = bytes.size();
    bytes.insert(bytes.end(), body.begin(), body.end());
    return offset;
}

Bytes replace_physical_xml_total(wim::View body, std::size_t archive_prefix) {
    need(body.size() >= 2U && body.size() % 2U == 0U && body[0] == 0xffU && body[1] == 0xfeU,
         "fixture original XML encoding");
    std::string ascii;
    for (std::size_t i = 2U; i < body.size(); i += 2U) {
        need(body[i] >= 0x20U && body[i] <= 0x7eU && body[i + 1U] == 0U, "fixture ASCII XML");
        ascii.push_back(static_cast<char>(body[i]));
    }
    constexpr std::string_view begin = "</IMAGE><TOTALBYTES>";
    constexpr std::string_view end = "</TOTALBYTES></WIM>";
    const auto mark = ascii.find(begin);
    need(mark != std::string::npos && ascii.find(begin, mark + 1U) == std::string::npos, "fixture physical XML field");
    const auto start = mark + begin.size();
    const auto finish = ascii.find(end, start);
    need(finish != std::string::npos && finish > start && finish + end.size() == ascii.size() &&
             std::ranges::all_of(std::string_view(ascii).substr(start, finish - start),
                                 [](char c) { return c >= '0' && c <= '9'; }),
         "fixture original physical XML extent");
    ascii.replace(start, finish - start, std::to_string(archive_prefix));
    Bytes out{0xffU, 0xfeU};
    for (const char c : ascii) {
        out.push_back(static_cast<wim::Byte>(c));
        out.push_back(0U);
    }
    return out;
}

constexpr std::uint64_t tick = UINT64_C(134261000000000000);
constexpr std::uint64_t budget = UINT64_C(1048576);
constexpr std::array<wim::Byte, 17U> tail{0xe8U, 9U,  0U,  0U,  0U,  7U,  11U, 13U, 17U,
                                          19U,   23U, 29U, 31U, 37U, 41U, 43U, 255U};
constexpr std::array<wim::Byte, 5U> tiny{'t', 'i', 'n', 'y', '\n'};

struct Fixture {
    Bytes raw;
    Bytes archive;
    Bytes expected;
    std::array<Bytes, 2U> encoded;
    std::vector<wim::Chunk> chunks;
    wim::Resource metadata{};
    wim::Resource selected{};
    std::size_t selected_row{};
    std::size_t metadata_row{};
    std::size_t lookup{};
    std::uint64_t resource_charge{};
};

Fixture create() {
    Fixture f;
    f.expected.assign(lzx::window_bytes, 'A');
    f.expected.insert(f.expected.end(), lzx::window_bytes, 'B');
    f.expected.insert(f.expected.end(), tail.begin(), tail.end());
    f.encoded = {compressed_repeat('A'), compressed_repeat('B')};
    for (const auto& encoded : f.encoded) {
        need(!encoded.empty() && encoded.size() % 2U == 0U && encoded.size() < lzx::window_bytes,
             "fixture actually compressed window");
    }
    const wim::RawWriteImage image{
        .guid = {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U, 9U, 10U, 11U, 12U, 13U, 14U, 15U, 16U},
        .name = "Original LZX32 sibling",
        .root_filetimes = {tick, tick + 1U, tick + 2U},
        .entries =
            {
                {.path = "empty", .directory = true, .filetimes = {tick + 10U, tick + 11U, tick + 12U}, .bytes = {}},
                {.path = "nested", .directory = true, .filetimes = {tick + 20U, tick + 21U, tick + 22U}, .bytes = {}},
                {.path = "nested/repeat.bin",
                 .directory = false,
                 .filetimes = {tick + 30U, tick + 31U, tick + 32U},
                 .bytes = wim::View(f.expected)},
                {.path = "duplicate.bin",
                 .directory = false,
                 .filetimes = {tick + 40U, tick + 41U, tick + 42U},
                 .bytes = wim::View(f.expected)},
                {.path = "tiny.txt",
                 .directory = false,
                 .filetimes = {tick + 50U, tick + 51U, tick + 52U},
                 .bytes = wim::View(tiny)},
            },
    };
    f.raw = wim::write_raw_image(image);
    const auto source = wim::View(f.raw);
    auto slate = wim::parse(source);
    need(slate.codec == wim::Codec::none && slate.image_count == 1U && slate.entries.size() == 3U,
         "fixture original raw geometry");
    auto entries = slate.entries;
    std::vector<std::size_t> order(entries.size());
    std::iota(order.begin(), order.end(), std::size_t{0U});
    std::ranges::sort(order, {}, [&](std::size_t index) { return entries[index].resource.stored.offset; });
    f.archive.assign(source.begin(), source.begin() + 208);
    put(f.archive, 16U, 4U, 0x40082U);
    put(f.archive, 20U, 4U, lzx::window_bytes);

    Bytes packed(8U, 0U);  // Two cumulative 32-bit data offsets for 3 windows.
    put(packed, 0U, 4U, f.encoded[0].size());
    put(packed, 4U, 4U, f.encoded[0].size() + f.encoded[1].size());
    append(packed, f.encoded[0]);
    append(packed, f.encoded[1]);
    append(packed, tail);

    const auto repeated_hash = wim::legacy_sha1(f.expected);
    unsigned selected_count{}, metadata_count{};
    for (const auto ordinal : order) {
        auto& row = entries[ordinal];
        const auto original = wim::extent(source, row.resource);
        need(row.resource.logical == original.size(), "fixture old raw resource");
        const auto selected = row.hash == repeated_hash && row.resource.flags == 0U;
        if (selected) {
            need(row.refs == 2U && std::ranges::equal(original, f.expected), "fixture deduplicated payload");
            ++selected_count;
            row.resource.stored = {append(f.archive, packed), packed.size()};
            row.resource.flags = 4U;
            f.selected = row.resource;
            f.selected_row = ordinal;
        } else {
            row.resource.stored = {append(f.archive, original), original.size()};
        }
        if (row.resource.flags == 2U) {
            ++metadata_count;
            f.metadata = row.resource;
            f.metadata_row = ordinal;
        }
        f.resource_charge += row.resource.logical;
    }
    need(selected_count == 1U && metadata_count == 1U, "fixture resource roster");

    const auto previous_lookup = wim::extent(source, slate.lookup);
    Bytes lookup(previous_lookup.begin(), previous_lookup.end());
    for (std::size_t ordinal = 0U; ordinal < entries.size(); ++ordinal) {
        desc(lookup, 50U * ordinal, entries[ordinal].resource);
    }
    f.lookup = append(f.archive, lookup);
    desc(f.archive, 48U, {{f.lookup, lookup.size()}, lookup.size(), 2U});
    const auto xml_at = f.archive.size();
    const auto xml = replace_physical_xml_total(wim::extent(source, slate.xml), xml_at);
    append(f.archive, xml);
    desc(f.archive, 72U, {{xml_at, xml.size()}, xml.size(), 2U});

    const auto compressed = wim::parse(f.archive);
    need(compressed.codec == wim::Codec::lzx && compressed.logical_chunk == lzx::window_bytes &&
             compressed.image_count == 1U && compressed.entries.size() == 3U &&
             compressed.entries[f.selected_row].hash == repeated_hash && compressed.entries[f.selected_row].refs == 2U,
         "fixture compressed image geometry");
    f.chunks = wim::chunk_plan(f.archive, f.selected, compressed.codec, compressed.logical_chunk, {});
    need(f.chunks.size() == 3U && f.chunks[0].compressed && f.chunks[1].compressed && !f.chunks[2].compressed &&
             f.chunks[0].logical == lzx::window_bytes && f.chunks[1].logical == lzx::window_bytes &&
             f.chunks[2].logical == tail.size() && f.chunks[0].stored.size == f.encoded[0].size() &&
             f.chunks[1].stored.size == f.encoded[1].size() && f.chunks[2].stored.size == tail.size(),
         "fixture selected and stored windows");
    need(f.encoded[0U].size() == 94U && f.encoded[1U].size() == 94U && f.expected.size() == 65553U &&
             f.metadata.logical == 768U && f.resource_charge == 66326U && f.lookup == 1194U &&
             f.archive.size() == 2152U,
         "fixture independent complete byte geometry");
    return f;
}

struct Probe {
    unsigned codec_calls{};
    unsigned checkpoints{};
    unsigned refuse_codec{};
    unsigned cut{};
};

wim::RawDecodedImage decode(const Fixture& f, wim::View archive, Probe& probe, std::uint64_t output = budget,
                            std::uint64_t resources = budget) {
    auto codec = [&](wim::Codec type, wim::View packed, std::span<wim::Byte> result) {
        const auto ordinal = probe.codec_calls++;
        need(type == wim::Codec::lzx && ordinal < f.encoded.size() && packed.size() == f.encoded[ordinal].size() &&
                 result.size() == lzx::window_bytes,
             "fixture exact decoder dispatch");
        if (probe.refuse_codec != 0U && probe.refuse_codec == probe.codec_calls) {
            // Even a trusted callback writing private scratch before refusing
            // cannot publish a successful result.
            std::ranges::fill(result, wim::Byte{0x9dU});
            return false;
        }
        const auto status = lzx::decode_window(packed, result);
        return static_cast<bool>(status) && status.written == result.size();
    };
    auto checkpoint = [&]() {
        ++probe.checkpoints;
        if (probe.cut != 0U && probe.cut == probe.checkpoints) {
            throw wim::Refusal("authored checkpoint cut");
        }
    };
    return wim::decode_classic_image_owned(archive, output, resources, codec, checkpoint);
}

void matches(const Fixture& f, const wim::RawDecodedImage& result) {
    need(result.members.size() == 5U && result.logical_bytes == 2U * f.expected.size() + tiny.size(),
         "fixture complete owned extent");
    std::map<std::string, const wim::RawDecodedMember*> members;
    for (const auto& member : result.members) {
        need(members.emplace(member.path, &member).second, "fixture unique result path");
    }
    const auto file = [&](const char* path, wim::View bytes, std::uint64_t modified) {
        const auto& member = *members.at(path);
        need(!member.directory && member.modified_ticks == modified && std::ranges::equal(member.bytes, bytes),
             "fixture complete owned regular member");
    };
    const auto directory = [&](const char* path, std::uint64_t modified) {
        const auto& member = *members.at(path);
        need(member.directory && member.modified_ticks == modified && member.bytes.empty(),
             "fixture complete owned directory");
    };
    directory("empty", tick + 12U);
    directory("nested", tick + 22U);
    file("nested/repeat.bin", f.expected, tick + 32U);
    file("duplicate.bin", f.expected, tick + 42U);
    file("tiny.txt", tiny, tick + 52U);
}

void refused(const Fixture& f, wim::View candidate, Probe& probe, std::optional<unsigned> expected_calls,
             std::uint64_t output = budget, std::uint64_t resources = budget) {
    std::optional<wim::RawDecodedImage> published;
    bool caught = false;
    try {
        published = decode(f, candidate, probe, output, resources);
    } catch (const wim::Refusal&) {
        caught = true;
    }
    need(caught && !published.has_value(), "fixture refusal produced no image");
    if (expected_calls.has_value()) {
        need(probe.codec_calls == *expected_calls, "fixture refusal decoder count");
    }
}

unsigned exercise(const Fixture& f) {
    Probe positive;
    const auto image = decode(f, f.archive, positive);
    matches(f, image);
    need(positive.codec_calls == 2U && positive.checkpoints > 2U, "fixture exact two compressed decodes");

    // The returned member bytes are owned and unaffected by later caller
    // mutation; duplicate-content paths remain distinct logical owners.
    auto changed = f.archive;
    Probe independent_probe;
    const auto independent = decode(f, changed, independent_probe);
    std::ranges::fill(changed, wim::Byte{0U});
    matches(f, independent);
    need(independent_probe.codec_calls == 2U && independent_probe.checkpoints == positive.checkpoints,
         "fixture second exact decode");

    for (std::size_t i = 0U; i < 2U; ++i) {
        auto bad = f.archive;
        // First little-endian word: reserved block type 0 in its high bits.
        const auto at = static_cast<std::size_t>(f.chunks[i].stored.offset);
        bad[at + 1U] = static_cast<wim::Byte>(bad[at + 1U] & 0x1fU);
        Probe probe;
        refused(f, bad, probe, static_cast<unsigned>(i + 1U));
    }
    {
        auto bad = f.archive;
        const auto at = static_cast<std::size_t>(f.chunks[2U].stored.offset);
        bad[at] = static_cast<wim::Byte>(bad[at] ^ 1U);
        Probe probe;
        refused(f, bad, probe, 2U);
    }
    {
        auto bad = f.archive;
        const auto at = f.lookup + 50U * f.selected_row + 30U;
        bad[at] = static_cast<wim::Byte>(bad[at] ^ 1U);
        Probe probe;
        refused(f, bad, probe, 2U);
    }
    {
        auto bad = f.archive;
        put(bad, static_cast<std::size_t>(f.selected.stored.offset), 4U, 0U);
        Probe probe;
        refused(f, bad, probe, 0U);
    }
    {
        auto bad = f.archive;
        put(bad, static_cast<std::size_t>(f.selected.stored.offset) + 4U, 4U, f.encoded[0U].size());
        Probe probe;
        refused(f, bad, probe, 0U);
    }
    {
        Probe probe;
        refused(f, wim::View(f.archive).first(f.archive.size() - 1U), probe, 0U);
    }
    {
        Probe probe;
        refused(f, f.archive, probe, 0U, budget, f.resource_charge - 1U);
    }
    {
        Probe probe;
        refused(f, f.archive, probe, 2U, 2U * f.expected.size() + tiny.size() - 1U);
    }
    {
        Probe probe{.refuse_codec = 1U};
        refused(f, f.archive, probe, 1U);
    }
    {
        auto bad = f.archive;
        put(bad, f.lookup + 50U * f.selected_row + 26U, 4U, 1U);
        Probe probe;
        refused(f, bad, probe, 2U);
    }
    {
        auto bad = f.archive;
        const auto offset = static_cast<std::size_t>(f.metadata.stored.offset);
        const auto size = static_cast<std::size_t>(f.metadata.stored.size);
        auto metadata = std::span<wim::Byte>(bad).subspan(offset, size);
        constexpr std::array<wim::Byte, 10U> target{'e', 0U, 'm', 0U, 'p', 0U, 't', 0U, 'y', 0U};
        const auto found = std::search(metadata.begin(), metadata.end(), target.begin(), target.end());
        need(found != metadata.end() &&
                 std::search(found + 1, metadata.end(), target.begin(), target.end()) == metadata.end(),
             "fixture unique literal metadata name");
        *found = '/';
        const auto digest = wim::legacy_sha1(metadata);
        std::copy(digest.begin(), digest.end(),
                  bad.begin() + static_cast<std::ptrdiff_t>(f.lookup + 50U * f.metadata_row + 30U));
        Probe probe;
        refused(f, bad, probe, 2U);
    }
    {
        auto bad = f.archive;
        const auto at = static_cast<std::size_t>(f.metadata.stored.offset) + 4U;
        bad[at] = static_cast<wim::Byte>(bad[at] ^ 1U);
        Probe probe;
        refused(f, bad, probe, 0U);
    }

    Probe complete;
    matches(f, decode(f, f.archive, complete));
    need(complete.codec_calls == 2U && complete.checkpoints == 17U && complete.checkpoints == positive.checkpoints,
         "fixture deterministic checkpoint geometry");
    for (unsigned cut = 1U; cut <= complete.checkpoints; ++cut) {
        Probe probe{.cut = cut};
        refused(f, f.archive, probe, std::nullopt);
        need(probe.checkpoints == cut && probe.codec_calls <= 2U, "fixture exact checkpoint stop");
    }
    return complete.checkpoints;
}

}  // namespace

int main() {
    try {
        const auto fixture = create();
        const auto cuts = exercise(fixture);
        std::cout << "FLITZ_WIM_LZX32_OWNED_SYNTHETIC images=1 members=5 files=3 directories=2 compressed_windows=2 "
                     "stored_windows=1 duplicate_refs=2 refusals=13 checkpoint_cuts="
                  << cuts << " archive_bytes=" << fixture.archive.size()
                  << " logical_bytes=" << 2U * fixture.expected.size() + tiny.size() << " publisher=NO production=NO\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FLITZ_WIM_LZX32_OWNED_SYNTHETIC HOLD " << e.what() << '\n';
        return 1;
    }
}

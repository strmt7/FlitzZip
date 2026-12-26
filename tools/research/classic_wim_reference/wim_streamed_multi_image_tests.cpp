// Original independent bounded multi-image WIM inventory controls only.
#include "wim/classic/wim_classic_multi_image_inventory.hpp"
#include "wim_raw_writer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace w = flitz::research::wim;
namespace rw = flitz::research::wim::raw_writer_detail;
namespace {
using Bytes = std::vector<w::Byte>;
constexpr std::array<w::Byte, 16U> guid{49U, 50U, 51U, 52U, 53U, 54U, 55U, 56U, 57U, 58U, 59U, 60U, 61U, 62U, 63U, 64U};
constexpr std::array<w::Byte, 16U> shared{32U, 33U, 34U, 35U, 36U, 37U, 38U, 39U,
                                          40U, 41U, 42U, 43U, 44U, 45U, 46U, 47U};
constexpr std::array<w::Byte, 5U> unique1{0x91U, 0x92U, 0x93U, 0x94U, 0x95U};
constexpr std::array<w::Byte, 7U> unique2{0xb1U, 0xb2U, 0xb3U, 0xb4U, 0xb5U, 0xb6U, 0xb7U};
constexpr std::size_t kLookup = 1092U;
constexpr std::size_t kMetadata1 = 236U;
constexpr std::size_t kMetadata2 = 724U;
constexpr std::size_t kXml = 1342U;
constexpr std::size_t kWire = 2784U;
constexpr std::array<std::uint64_t, 3U> root1{101U, 102U, 103U};
constexpr std::array<std::uint64_t, 3U> root2{201U, 202U, 203U};

void check(bool value) {
    if (!value)
        throw std::runtime_error("multi-image original fixture control");
}
[[nodiscard]] w::Hash hash_text(std::string_view text) {
    check(text.size() == 40U);
    w::Hash result{};
    const auto nibble = [](char c) -> unsigned {
        check((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
        return c <= '9' ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(c - 'a') + 10U;
    };
    for (std::size_t i = 0U; i < result.size(); ++i)
        result[i] = static_cast<w::Byte>(16U * nibble(text[2U * i]) + nibble(text[2U * i + 1U]));
    return result;
}
struct Originals {
    Bytes first;
    Bytes second;
};
[[nodiscard]] Originals originals() {
    // Exactly the previous original single-image writer, unchanged.
    w::RawWriteImage one{guid,
                         "One",
                         root1,
                         {{"u1.bin", false, {131U, 132U, 133U}, w::View(unique1)},
                          {"b.bin", false, {121U, 122U, 123U}, w::View(shared)},
                          {"a.bin", false, {111U, 112U, 113U}, w::View(shared)}}};
    w::RawWriteImage two{guid,
                         "Two",
                         root2,
                         {{"u2.bin", false, {221U, 222U, 223U}, w::View(unique2)},
                          {"a.bin", false, {211U, 212U, 213U}, w::View(shared)}}};
    return {w::write_raw_image(one), w::write_raw_image(two)};
}

[[nodiscard]] Bytes fixture(const Originals& single, w::Codec codec) {
    const auto first = w::verify_raw_lookup(single.first);
    const auto second = w::verify_raw_lookup(single.second);
    check(first.image_count == 1U && second.image_count == 1U && first.entries.size() == 3U &&
          second.entries.size() == 3U && first.entries.front().resource.flags == 2U &&
          second.entries.front().resource.flags == 2U);
    const auto meta1 = w::extent(w::View(single.first), first.entries.front().resource);
    const auto meta2 = w::extent(w::View(single.second), second.entries.front().resource);
    check(meta1.size() == 488U && meta2.size() == 368U &&
          w::legacy_sha1(meta1) == hash_text("811e5df4f83244314255059227ca0680f2f75a72") &&
          w::legacy_sha1(meta2) == hash_text("f44e36667a1305e2c54ca28e85a0c750b40c5f2e") &&
          w::legacy_sha1(shared) == hash_text("5c3f75dda77eb61ef6d04b5045bdf661f4fa608c") &&
          w::legacy_sha1(unique1) == hash_text("b38705c73a6303504f2fd501b584f31932b750d4") &&
          w::legacy_sha1(unique2) == hash_text("67d36bb7c1ed593b86446fd7a282feab41205335"));

    // Fixed original two-image outer fixture only. Packed variants deliberately
    // use one stored chunk per existing resource, not a new encoder or provider.
    Bytes archive(208U, 0U);
    constexpr std::array<w::Byte, 8U> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    std::ranges::copy(tag, archive.begin());
    rw::put(archive, 8U, 4U, 208U);
    rw::put(archive, 12U, 4U, 0x10d00U);
    const bool packed = codec != w::Codec::none;
    const auto flag = codec == w::Codec::lzx ? 0x40082U : (codec == w::Codec::xpress ? 0x20082U : 0x80U);
    rw::put(archive, 16U, 4U, flag);
    rw::put(archive, 20U, 4U, packed ? 32768U : 0U);
    std::ranges::copy(guid, archive.begin() + 24);
    rw::put(archive, 40U, 2U, 1U);
    rw::put(archive, 42U, 2U, 1U);
    rw::put(archive, 44U, 4U, 2U);
    const auto add = [&](w::View body, w::Byte kind) {
        const auto at = rw::append(archive, body, rw::kWire);
        return w::Resource{{at, body.size()}, body.size(), static_cast<w::Byte>(kind | (packed ? 4U : 0U))};
    };
    const auto common = add(shared, 0U);
    const auto one = add(unique1, 0U);
    const auto two = add(unique2, 0U);
    const auto first_meta = add(meta1, 2U);
    const auto second_meta = add(meta2, 2U);
    check(common.stored.offset == 208U && one.stored.offset == 224U && two.stored.offset == 229U &&
          first_meta.stored.offset == kMetadata1 && second_meta.stored.offset == kMetadata2 &&
          archive.size() == kLookup);
    rw::lookup_row(archive, first_meta, 1U, w::legacy_sha1(meta1));
    rw::lookup_row(archive, second_meta, 1U, w::legacy_sha1(meta2));
    rw::lookup_row(archive, common, 3U, w::legacy_sha1(shared));
    rw::lookup_row(archive, one, 1U, w::legacy_sha1(unique1));
    rw::lookup_row(archive, two, 1U, w::legacy_sha1(unique2));
    rw::descriptor(archive, 48U, {{kLookup, 250U}, 250U, 2U});
    check(archive.size() == kXml);
    constexpr std::string_view xml =
        "<WIM><IMAGE INDEX=\"1\"><NAME>One</NAME><DIRCOUNT>1</DIRCOUNT><FILECOUNT>3</FILECOUNT>"
        "<TOTALBYTES>37</TOTALBYTES><HARDLINKBYTES>0</HARDLINKBYTES>"
        "<CREATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x00000065</LOWPART></CREATIONTIME>"
        "<LASTMODIFICATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x00000067</LOWPART>"
        "</LASTMODIFICATIONTIME></IMAGE>"
        "<IMAGE INDEX=\"2\"><NAME>Two</NAME><DIRCOUNT>1</DIRCOUNT><FILECOUNT>2</FILECOUNT>"
        "<TOTALBYTES>23</TOTALBYTES><HARDLINKBYTES>0</HARDLINKBYTES>"
        "<CREATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x000000C9</LOWPART></CREATIONTIME>"
        "<LASTMODIFICATIONTIME><HIGHPART>0x00000000</HIGHPART><LOWPART>0x000000CB</LOWPART>"
        "</LASTMODIFICATIONTIME></IMAGE><TOTALBYTES>1342</TOTALBYTES></WIM>";
    Bytes xml_body{255U, 254U};
    for (const auto c : xml) {
        xml_body.push_back(static_cast<w::Byte>(static_cast<unsigned char>(c)));
        xml_body.push_back(0U);
    }
    check(xml_body.size() == 1442U &&
          w::legacy_sha1(xml_body) == hash_text("f57e40271298730542cb637bab7182409be85bbf"));
    const auto xml_at = rw::append(archive, xml_body, rw::kWire);
    rw::descriptor(archive, 72U, {{xml_at, xml_body.size()}, xml_body.size(), 2U});
    const auto wanted = codec == w::Codec::lzx      ? "64b4ce7f646810309b36d10b0e33d5c9f637c632"
                        : codec == w::Codec::xpress ? "5f26da5d295550d3d7bb42643c6ce081a9a42329"
                                                    : "a536ed9e027a6a0efb93bf349a0f484f96b54848";
    check(archive.size() == kWire && w::legacy_sha1(archive) == hash_text(wanted));
    return archive;
}

struct Counts {
    std::size_t reads{};
    std::size_t data_reads{};
    std::size_t metadata1_reads{};
    std::size_t metadata2_reads{};
    std::size_t decodes{};
    std::size_t checkpoints{};
    bool pinned = true;
    bool lose_pin_at_checkpoint = false;
};
[[nodiscard]] std::size_t read_at(w::View bytes, Counts& counts, std::uint64_t offset, std::span<w::Byte> out) {
    check(offset <= bytes.size() && out.size() <= bytes.size() - offset);
    ++counts.reads;
    if (offset >= 208U && offset < kMetadata1 && !out.empty())
        ++counts.data_reads;
    if (offset == kMetadata1 && out.size() == 488U)
        ++counts.metadata1_reads;
    if (offset == kMetadata2 && out.size() == 368U)
        ++counts.metadata2_reads;
    std::ranges::copy(bytes.subspan(static_cast<std::size_t>(offset), out.size()), out.begin());
    return out.size();
}
[[nodiscard]] w::ClassicStreamedMultiImageInventory observe(w::View bytes, Counts& counts,
                                                            const w::ClassicStreamedMultiImageBudget& budget = {},
                                                            std::uint64_t extent_override = UINT64_MAX) {
    auto scratch = std::make_unique<w::ClassicStreamedInventoryScratch>();
    const auto reader = [&](std::uint64_t offset, std::span<w::Byte> out) {
        return read_at(bytes, counts, offset, out);
    };
    const auto decoder = [&](w::Codec, w::View, std::span<w::Byte>) {
        ++counts.decodes;
        return false;
    };
    const auto checkpoint = [&]() {
        ++counts.checkpoints;
        if (counts.lose_pin_at_checkpoint)
            counts.pinned = false;
    };
    const auto pin = [&]() { return counts.pinned; };
    return w::verify_classic_streamed_multi_image_inventory(
        extent_override == UINT64_MAX ? static_cast<std::uint64_t>(bytes.size()) : extent_override, *scratch, reader,
        decoder, checkpoint, pin, budget);
}
[[nodiscard]] w::ClassicStreamedInventory observe_old(w::View bytes, Counts& counts) {
    auto scratch = std::make_unique<w::ClassicStreamedInventoryScratch>();
    const auto reader = [&](std::uint64_t offset, std::span<w::Byte> out) {
        return read_at(bytes, counts, offset, out);
    };
    const auto decoder = [&](w::Codec, w::View, std::span<w::Byte>) {
        ++counts.decodes;
        return false;
    };
    const auto checkpoint = [&]() { ++counts.checkpoints; };
    const auto pin = [&]() { return counts.pinned; };
    return w::verify_classic_streamed_inventory(bytes.size(), *scratch, reader, decoder, checkpoint, pin);
}

[[nodiscard]] w::ClassicStreamedMultiImageBudget exact_budget(w::Codec codec) {
    return {.images = 2U,
            .lookup_rows = 5U,
            .total_chunks = codec == w::Codec::none ? 0U : 5U,
            .metadata_resource_bytes = 488U,
            .resource_logical_bytes = 884U,
            .expanded_output_bytes = 60U,
            .records = 7U,
            .retained_path_bytes = 162U};
}
void check_node(const w::RawNode& node, std::string_view name, w::View body, const std::array<std::uint64_t, 3U>& times,
                const w::Resource& file) {
    check(!node.directory && !node.empty_without_resource && node.attributes == 32U && node.security_id == UINT32_MAX &&
          node.path == name && node.long_name == name && node.short_name.empty() && node.depth == 1U &&
          node.child == 0U && node.hash == w::legacy_sha1(body) && node.file == file && node.filetimes == times);
}
void check_complete(const w::ClassicStreamedMultiImageInventory& result, const Counts& counts, w::Codec codec) {
    const bool packed = codec != w::Codec::none;
    check(result.images.size() == 2U && result.resources.size() == 5U && result.metadata_logical_bytes == 856U &&
          result.unique_data_logical_bytes == 28U && result.decoded_resource_bytes == 884U &&
          result.expanded_output_bytes == 60U && result.retained_path_charge == 162U && result.records == 7U &&
          result.unique_data_resources == 3U && result.data_references == 5U && result.source_extent == kWire &&
          result.codec == codec && result.logical_chunk == (packed ? 32768U : 0U) &&
          result.chunks == (packed ? 5U : 0U) && counts.data_reads == 3U && counts.metadata1_reads == 1U &&
          counts.metadata2_reads == 1U && counts.decodes == 0U);
    constexpr std::array<std::uint64_t, 5U> offsets{kMetadata1, kMetadata2, 208U, 224U, 229U};
    constexpr std::array<std::uint64_t, 5U> lengths{488U, 368U, 16U, 5U, 7U};
    constexpr std::array<std::uint32_t, 5U> refs{1U, 1U, 3U, 1U, 1U};
    constexpr std::array<std::string_view, 5U> digests{
        "811e5df4f83244314255059227ca0680f2f75a72", "f44e36667a1305e2c54ca28e85a0c750b40c5f2e",
        "5c3f75dda77eb61ef6d04b5045bdf661f4fa608c", "b38705c73a6303504f2fd501b584f31932b750d4",
        "67d36bb7c1ed593b86446fd7a282feab41205335"};
    for (std::size_t i = 0U; i < result.resources.size(); ++i) {
        const auto& proof = result.resources[i];
        const auto& entry = proof.lookup_entry;
        const auto& receipt = proof.observed;
        check(entry.part == 1U && entry.refs == refs[i] &&
              entry.resource == w::Resource{{offsets[i], lengths[i]},
                                            lengths[i],
                                            static_cast<w::Byte>((i < 2U ? 2U : 0U) | (packed ? 4U : 0U))} &&
              entry.hash == hash_text(digests[i]) && receipt.digest == entry.hash && receipt.logical == lengths[i] &&
              receipt.stored == lengths[i] && receipt.chunks == (packed ? 1U : 0U) &&
              receipt.stored_chunks == (packed ? 1U : 0U) && receipt.compressed_chunks == 0U &&
              receipt.raw_windows == (packed ? 0U : 1U) && receipt.table_windows_per_pass == 0U);
    }
    const auto& one = result.images[0];
    const auto& two = result.images[1];
    check(one.ordinal == 1U && two.ordinal == 2U && one.inventory.archive_guid == guid &&
          two.inventory.archive_guid == guid && one.inventory.metadata == result.resources[0].lookup_entry.resource &&
          two.inventory.metadata == result.resources[1].lookup_entry.resource && one.inventory.nodes.size() == 4U &&
          two.inventory.nodes.size() == 3U && one.inventory.output_bytes == 37U && two.inventory.output_bytes == 23U &&
          one.inventory.retained_path_charge == 96U && two.inventory.retained_path_charge == 66U);
    check(one.inventory.nodes[0].directory && one.inventory.nodes[0].path.empty() &&
          one.inventory.nodes[0].attributes == 16U && one.inventory.nodes[0].filetimes == root1 &&
          two.inventory.nodes[0].directory && two.inventory.nodes[0].path.empty() &&
          two.inventory.nodes[0].attributes == 16U && two.inventory.nodes[0].filetimes == root2);
    const auto& common = result.resources[2].lookup_entry.resource;
    check_node(one.inventory.nodes[1], "a.bin", shared, {111U, 112U, 113U}, common);
    check_node(one.inventory.nodes[2], "b.bin", shared, {121U, 122U, 123U}, common);
    check_node(one.inventory.nodes[3], "u1.bin", unique1, {131U, 132U, 133U},
               result.resources[3].lookup_entry.resource);
    check_node(two.inventory.nodes[1], "a.bin", shared, {211U, 212U, 213U}, common);
    check_node(two.inventory.nodes[2], "u2.bin", unique2, {221U, 222U, 223U},
               result.resources[4].lookup_entry.resource);
}

struct RefusalCounts {
    std::size_t total{};
    std::size_t no_data{};
    std::size_t pre_io{};
    std::size_t after_metadata{};
};
void refused(w::View bytes, const w::ClassicStreamedMultiImageBudget& budget, const char* reason, RefusalCounts& tally,
             bool no_data = true, bool pre_io = false, bool pinned = true, bool lose_pin = false,
             std::uint64_t extent_override = UINT64_MAX) {
    Counts counts{};
    counts.pinned = pinned;
    counts.lose_pin_at_checkpoint = lose_pin;
    bool rejected = false;
    try {
        (void)observe(bytes, counts, budget, extent_override);
    } catch (const w::Refusal& error) {
        check(std::string_view(error.what()) == reason);
        rejected = true;
    }
    check(rejected && counts.decodes == 0U);
    if (no_data) {
        check(counts.data_reads == 0U);
        ++tally.no_data;
    } else {
        check(counts.data_reads == 1U && counts.metadata1_reads == 1U && counts.metadata2_reads == 1U);
        ++tally.after_metadata;
    }
    if (pre_io) {
        check(counts.reads == 0U);
        ++tally.pre_io;
    }
    ++tally.total;
}
void repair_second_metadata_hash(Bytes& bytes) {
    const auto body = w::View(bytes).subspan(kMetadata2, 368U);
    const auto digest = w::legacy_sha1(body);
    std::ranges::copy(digest, bytes.begin() + static_cast<std::ptrdiff_t>(kLookup + 50U + 30U));
}
}  // namespace

int main() {
    const auto single = originals();
    const auto raw = fixture(single, w::Codec::none);
    const auto lzx = fixture(single, w::Codec::lzx);
    const auto xpress = fixture(single, w::Codec::xpress);
    std::size_t positives = 0U;
    {
        Counts counts{};
        check_complete(observe(raw, counts), counts, w::Codec::none);
        ++positives;
    }
    for (const auto& pair : {std::pair{w::View(raw), w::Codec::none}, std::pair{w::View(lzx), w::Codec::lzx},
                             std::pair{w::View(xpress), w::Codec::xpress}}) {
        Counts counts{};
        check_complete(observe(pair.first, counts, exact_budget(pair.second)), counts, pair.second);
        ++positives;
    }
    std::size_t old_positive = 0U, old_refused = 0U;
    for (const auto body : {w::View(single.first), w::View(single.second)}) {
        Counts counts{};
        const auto old = observe_old(body, counts);
        const auto raw_old = w::raw_inventory(body);
        check(old.inventory.output_bytes == raw_old.output_bytes &&
              old.inventory.nodes.size() == raw_old.nodes.size() &&
              old.inventory.retained_path_charge == raw_old.retained_path_charge && counts.decodes == 0U);
        ++old_positive;
    }
    try {
        (void)w::raw_inventory(raw);
    } catch (const w::Refusal& error) {
        check(std::string_view(error.what()) == "raw metadata archive profile held");
        ++old_refused;
    }
    {
        Counts counts{};
        try {
            (void)observe_old(raw, counts);
        } catch (const w::Refusal& error) {
            check(std::string_view(error.what()) == "classic streamed inventory profile" && counts.data_reads == 0U);
            ++old_refused;
        }
    }

    RefusalCounts tally{};
    const auto mutate = [&](const auto& change, const char* reason, bool no_data = true) {
        auto body = raw;
        change(body);
        refused(body, {}, reason, tally, no_data);
    };
    mutate([](Bytes& b) { rw::put(b, 44U, 4U, 3U); }, "metadata count mismatch");
    mutate([](Bytes& b) { rw::put(b, 44U, 4U, 65U); }, "lookup count limit");
    mutate([](Bytes& b) { rw::put(b, 44U, 4U, 1U); }, "metadata count mismatch");
    mutate(
        [](Bytes& b) {
            for (std::size_t i = 0U; i < 50U; ++i)
                std::swap(b[kLookup + i], b[kLookup + 100U + i]);
        },
        "classic multi-image metadata prefix");
    mutate([](Bytes& b) { b[kLookup + 50U + 7U] = 0U; }, "metadata count mismatch");
    mutate(
        [](Bytes& b) {
            std::copy_n(b.begin() + static_cast<std::ptrdiff_t>(kLookup + 30U), 20U,
                        b.begin() + static_cast<std::ptrdiff_t>(kLookup + 50U + 30U));
        },
        "classic multi-image unique resource");
    mutate([](Bytes& b) { rw::put(b, kLookup + 50U + 8U, 8U, kMetadata1); }, "overlapping stored ranges");
    mutate([](Bytes& b) { rw::put(b, kLookup + 26U, 4U, 2U); }, "classic multi-image metadata prefix");
    mutate([](Bytes& b) { rw::put(b, kLookup + 100U + 26U, 4U, 2U); }, "raw data reference count");
    mutate([](Bytes& b) { rw::put(b, kLookup + 100U + 26U, 4U, 4U); }, "classic multi-image reference closure");
    mutate([](Bytes& b) { rw::put(b, kLookup + 150U + 26U, 4U, 2U); }, "classic multi-image reference closure");
    mutate([](Bytes& b) { rw::put(b, kLookup + 150U + 26U, 4U, 0U); }, "lookup part or references");
    mutate([](Bytes& b) { b[kLookup + 200U + 30U] ^= 0x80U; }, "raw data hash missing");
    mutate([](Bytes& b) { b[kMetadata2 + 120U + 24U] = 1U; }, "classic stream resource digest mismatch");
    mutate(
        [](Bytes& b) {
            b[kMetadata2 + 120U + 24U] = 1U;
            repair_second_metadata_hash(b);
        },
        "raw reserved dentry held");
    mutate([](Bytes& b) { b[208U] ^= 1U; }, "classic stream resource digest mismatch", false);
    mutate(
        [](Bytes& b) {
            rw::descriptor(b, 96U, {{kMetadata1, 488U}, 488U, 2U});
            rw::put(b, 120U, 4U, 1U);
        },
        "classic multi-image inventory profile");
    mutate([](Bytes& b) { rw::descriptor(b, 96U, {{kMetadata1, 488U}, 488U, 2U}); }, "unexpected boot descriptor");
    mutate([](Bytes& b) { rw::put(b, kLookup + 100U + 16U, 8U, 17U); }, "raw extent mismatch");
    mutate(
        [](Bytes& b) { std::fill_n(b.begin() + static_cast<std::ptrdiff_t>(kLookup + 100U + 30U), 20U, w::Byte{0U}); },
        "zero lookup hash");
    mutate(
        [](Bytes& b) {
            rw::put(b, kMetadata2 + 4U, 4U, 1U);
            repair_second_metadata_hash(b);
        },
        "raw security table held");

    const auto narrow = [&](const auto& change, const char* reason, bool pre_io = false) {
        auto budget = exact_budget(w::Codec::none);
        change(budget);
        refused(raw, budget, reason, tally, true, pre_io);
    };
    narrow([](auto& b) { --b.metadata_resource_bytes; }, "classic multi-image metadata budget");
    narrow([](auto& b) { --b.resource_logical_bytes; }, "classic multi-image resource budget");
    narrow([](auto& b) { --b.expanded_output_bytes; }, "classic multi-image expanded budget");
    narrow([](auto& b) { --b.retained_path_bytes; }, "raw retained path limit");
    narrow([](auto& b) { --b.records; }, "classic multi-image reference budget");
    narrow([](auto& b) { --b.lookup_rows; }, "lookup count limit");
    narrow([](auto& b) { --b.images; }, "classic multi-image inventory budget", true);
    auto packed_budget = exact_budget(w::Codec::lzx);
    --packed_budget.total_chunks;
    refused(lzx, packed_budget, "aggregate chunk count limit", tally);
    const auto excessive = [&](const auto& change) {
        w::ClassicStreamedMultiImageBudget budget{};
        change(budget);
        refused(raw, budget, "classic multi-image inventory budget", tally, true, true);
    };
    excessive([](auto& b) { ++b.images; });
    excessive([](auto& b) { ++b.lookup_rows; });
    excessive([](auto& b) { ++b.total_chunks; });
    excessive([](auto& b) { ++b.metadata_resource_bytes; });
    excessive([](auto& b) { ++b.resource_logical_bytes; });
    excessive([](auto& b) { ++b.expanded_output_bytes; });
    excessive([](auto& b) { ++b.records; });
    excessive([](auto& b) { ++b.retained_path_bytes; });
    refused(raw, {}, "classic multi-image source continuity", tally, true, true, false);
    refused(raw, {}, "classic multi-image source continuity", tally, true, true, true, true);
    refused(single.first, {}, "classic multi-image inventory profile", tally);
    refused(single.second, {}, "classic multi-image inventory profile", tally);
    refused(raw, {}, "classic multi-image inventory budget", tally, true, true, true, false, 0U);
    refused(raw, {}, "classic multi-image inventory budget", tally, true, true, true, false,
            w::kStreamedClassicInputBytes + 1U);
    check(positives == 4U && old_positive == 2U && old_refused == 2U && tally.total == 43U && tally.no_data == 42U &&
          tally.pre_io == 13U && tally.after_metadata == 1U);
    std::printf("FLITZ_WIM_MULTI_IMAGE PURE PASS positive=4 raw=2 stored_packed=2 images=2 records=7 "
                "refs=5 unique=3 metadata=856 logical=884 expanded=60 paths=162 refused=43 "
                "no_data=42 pre_io=13 after_metadata=1 old_positive=2 old_refused=2 decoder=0 native=NO output=NO\n");
}

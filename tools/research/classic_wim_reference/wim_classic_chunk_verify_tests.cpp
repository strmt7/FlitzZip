#include "wim_classic_chunk_verify.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

// Independent authored geometry only plus the pinned existing basic.wim.
// A classic compressed-resource flag with stored chunks does not imply any
// native compression algorithm was executed or admitted.
namespace {
using namespace flitz::research::wim;
using Bytes = std::vector<Byte>;
using stored_lookup_detail::LegacyDigest;

[[noreturn]] void fail(const char* message) {
    throw std::runtime_error(message);
}

void check(bool value, const char* message) {
    if (!value) {
        fail(message);
    }
}

[[nodiscard]] Byte hex_digit(char value) {
    if (value >= '0' && value <= '9') {
        return static_cast<Byte>(value - '0');
    }
    if (value >= 'a' && value <= 'f') {
        return static_cast<Byte>(value - 'a' + 10);
    }
    fail("fixture digest hex digit");
}

[[nodiscard]] Hash digest_from_hex(std::string_view value) {
    check(value.size() == 40U, "fixture digest hex extent");
    Hash hash{};
    for (std::size_t i = 0U; i < hash.size(); ++i) {
        hash[i] = static_cast<Byte>((hex_digit(value[2U * i]) << 4U) | hex_digit(value[2U * i + 1U]));
    }
    return hash;
}

[[nodiscard]] Bytes pattern(std::size_t size, std::size_t seed) {
    check(size <= 131072U && seed < 256U, "fixture pattern bounds");
    Bytes out(size);
    for (std::size_t i = 0U; i < size; ++i) {
        out[i] = static_cast<Byte>((17U * i + 29U * (i / 7U) + seed) % 256U);
    }
    return out;
}

void put(Bytes& bytes, std::size_t at, std::uint64_t value, std::size_t n) {
    check(at <= bytes.size() && n <= bytes.size() - at && n <= 8U, "fixture put bounds");
    for (std::size_t i = 0U; i < n; ++i) {
        bytes[at + i] = static_cast<Byte>(value >> (8U * i));
    }
    check(n == 8U || (value >> (8U * n)) == 0U, "fixture put value");
}

void append_le(Bytes& bytes, std::uint64_t value, std::size_t n) {
    const auto at = bytes.size();
    check(n <= 8U && at <= 1048576U - n, "fixture append bounds");
    bytes.resize(at + n);
    put(bytes, at, value, n);
}

void append(Bytes& bytes, View payload) {
    check(bytes.size() <= 1048576U && payload.size() <= 1048576U - bytes.size(), "fixture append extent");
    bytes.insert(bytes.end(), payload.begin(), payload.end());
}

[[nodiscard]] Resource add_resource(Bytes& archive, View physical, std::uint64_t logical, Byte flags) {
    const auto offset = archive.size();
    append(archive, physical);
    return {{static_cast<std::uint64_t>(offset), static_cast<std::uint64_t>(physical.size())}, logical, flags};
}

void write_descriptor(Bytes& archive, std::size_t at, const Resource& resource) {
    check(resource.stored.size <= UINT64_C(0x00ffffffffffffff), "fixture descriptor stored extent");
    put(archive, at, (static_cast<std::uint64_t>(resource.flags) << 56U) | resource.stored.size, 8U);
    put(archive, at + 8U, resource.stored.offset, 8U);
    put(archive, at + 16U, resource.logical, 8U);
}

void write_entry(Bytes& archive, std::size_t at, const Resource& resource, const Hash& hash) {
    write_descriptor(archive, at, resource);
    put(archive, at + 24U, 1U, 2U);
    put(archive, at + 26U, 1U, 4U);
    check(at + 30U <= archive.size() && hash.size() <= archive.size() - at - 30U, "fixture hash bounds");
    std::copy(hash.begin(), hash.end(), archive.begin() + static_cast<std::ptrdiff_t>(at + 30U));
}

enum class Shape { all_stored, short_metadata, short_first, short_last };

struct Authored {
    Bytes archive;
    Resource metadata;
    Resource raw;
    Resource chunked;
};

[[nodiscard]] Authored authored(Codec codec, Shape shape = Shape::all_stored) {
    check(codec == Codec::xpress || codec == Codec::lzx, "fixture codec profile");
    Bytes archive(208U, 0U);
    constexpr std::array<Byte, 8U> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    std::copy(tag.begin(), tag.end(), archive.begin());
    put(archive, 8U, 208U, 4U);
    put(archive, 12U, 0x10d00U, 4U);
    put(archive, 16U, 2U | (codec == Codec::xpress ? 0x20000U : 0x40000U), 4U);
    put(archive, 20U, 32768U, 4U);
    for (std::size_t i = 0U; i < 16U; ++i) {
        archive[24U + i] = static_cast<Byte>(i + 1U);
    }
    put(archive, 40U, 1U, 2U);
    put(archive, 42U, 1U, 2U);
    put(archive, 44U, 1U, 4U);
    const auto lookup = add_resource(archive, Bytes(150U, 0U), 150U, 2U);
    constexpr std::string_view xml_text = "<WIM><IMAGE INDEX=\"1\"/></WIM>";
    Bytes xml;
    xml.reserve(xml_text.size());
    for (const char ch : xml_text) {
        xml.push_back(static_cast<Byte>(ch));
    }
    const auto xml_resource = add_resource(archive, xml, xml.size(), 2U);

    auto metadata = pattern(71U, 41U);
    if (shape == Shape::short_metadata) {
        metadata.pop_back();
    }
    const auto meta = add_resource(archive, metadata, 71U, 6U);
    const auto raw = pattern(257U, 97U);
    const auto raw_resource = add_resource(archive, raw, 257U, 0U);
    const auto logical = pattern(65549U, 153U);
    Bytes chunks(8U, 0U);
    // Two full logical 32 KiB windows and a 13-byte terminal. In the stored
    // case the physical extents equal logical. The directed short cases
    // deliberately express a true compressed extent; never execute a codec.
    const std::size_t first = shape == Shape::short_first ? 32767U : 32768U;
    const std::size_t last = shape == Shape::short_last ? 12U : 13U;
    put(chunks, 0U, first, 4U);
    put(chunks, 4U, first + 32768U, 4U);
    append(chunks, View(logical).first(first));
    append(chunks, View(logical).subspan(32768U, 32768U));
    append(chunks, View(logical).subspan(65536U, last));
    const auto chunked = add_resource(archive, chunks, logical.size(), 4U);
    write_descriptor(archive, 48U, lookup);
    write_descriptor(archive, 72U, xml_resource);
    write_descriptor(archive, 96U, meta);
    put(archive, 120U, 1U, 4U);  // Verified boot descriptor alias: don't charge twice.
    write_entry(archive, 208U, meta, digest_from_hex("e0523896e9c0744885c91ba4f093a80ac7f4de47"));
    write_entry(archive, 258U, raw_resource, digest_from_hex("a24ab843a6683937c6776f0987cc73f2cbce4b50"));
    write_entry(archive, 308U, chunked, digest_from_hex("860938ada0548e90743a89d02598d718984a446c"));
    return {std::move(archive), meta, raw_resource, chunked};
}

struct Vector {
    std::size_t size;
    std::string_view expected;
};

constexpr std::array<Vector, 16U> kVectors{{
    {0U, "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
    {1U, "067d5096f219c64b53bb1c7d5e3754285b565a47"},
    {55U, "cb64ced9948a61048162f00aed43abe3270daff9"},
    {56U, "bb66d4e644c5b3750fa43d3cdc8ecda0d523b5d5"},
    {63U, "370d5c7a368c70be99986afd3bc122923025af49"},
    {64U, "db4f0e856079bf7ba62bf03ecbcff771fd50f1c1"},
    {65U, "a5e22b47f0ee5cc7fe4497d85c9330093af7c805"},
    {119U, "b977fb9efe8ed4b8226516d2031946b941072a62"},
    {120U, "cee789558c2bd4a500ca46bde303423a0679354b"},
    {127U, "a6284ab0ea844caf6d0299e461aed9f4b2a5a229"},
    {128U, "d252b18c946661195ad0bbe086b2dee7f6bcd83b"},
    {129U, "528148aa373784924afdd8c44e8d316eb6641415"},
    {32767U, "319ee21fe2eb456ca19602a653dd07f67fe7e876"},
    {32768U, "993773b713ce3b3189ffdb0be765d5170d83132c"},
    {32769U, "08c6337e8663d615e2930d6c5493d700a45a988c"},
    {65549U, "9e2a47f0bc733f7d4a74ac463db8ba602ff70423"},
}};

struct Census {
    std::uint32_t schedules{};
    std::uint32_t refusals{};
    std::uint32_t profile_refusals{};
    std::uint32_t budget_equals{};
};

template <typename F> void refuse_exact(F&& operation, std::string_view expected, std::uint32_t& counter) {
    try {
        operation();
    } catch (const Refusal& error) {
        check(expected == error.what(), "fixture refusal identity");
        ++counter;
        return;
    }
    fail("fixture unexpectedly admitted");
}

void digest_controls(Census& census) {
    constexpr std::array<std::size_t, 7U> steps{1U, 63U, 2U, 64U, 65U, 32768U, 7U};
    for (const auto& vector : kVectors) {
        const auto bytes = pattern(vector.size, 11U);
        const auto expected = digest_from_hex(vector.expected);
        check(legacy_sha1(bytes) == expected, "one-shot authentic primitive parity");
        for (unsigned schedule = 0U; schedule < 3U; ++schedule) {
            LegacyDigest digest(static_cast<std::uint64_t>(bytes.size()));
            digest.update({});
            std::size_t at = 0U, step = 0U;
            while (at < bytes.size()) {
                const auto chosen = schedule == 0U ? bytes.size() : schedule == 1U ? 1U : steps[step++ % steps.size()];
                const auto take = (std::min)(chosen, bytes.size() - at);
                digest.update(View(bytes).subspan(at, take));
                at += take;
            }
            digest.update({});
            check(digest.finish() == expected, "fragmented legacy digest golden");
            ++census.schedules;
        }
    }

    refuse_exact([] { (void)LegacyDigest(kLegacyRawMaximum + 1U); }, "legacy stream hard limit", census.refusals);
    constexpr std::array<Byte, 3U> abc{'a', 'b', 'c'};
    LegacyDigest small(3U);
    small.update(View(abc).first(2U));
    refuse_exact([&] { small.update(View(abc).last(2U)); }, "legacy stream extent", census.refusals);
    small.update(View(abc).last(1U));
    check(small.finish() == digest_from_hex("a9993e364706816aba3e25717850c26c9cd0d89d"),
          "legacy refused update atomic");
    refuse_exact([&] { (void)small.finish(); }, "legacy stream already sealed", census.refusals);
    refuse_exact([&] { small.update({}); }, "legacy stream already sealed", census.refusals);
    LegacyDigest empty(0U);
    refuse_exact([&] { empty.update(View(abc).first(1U)); }, "legacy stream extent", census.refusals);
    check(empty.finish() == digest_from_hex(kVectors[0].expected), "legacy empty exact budget");
}

struct Cancelled final {};

struct Trace {
    std::vector<StoredVerifyProgress> rows;
    std::size_t cancel_after{};
};

void observe(void* opaque, StoredVerifyProgress progress) {
    auto& trace = *static_cast<Trace*>(opaque);
    check(trace.rows.size() < 32U, "fixture observer bound");
    trace.rows.push_back(progress);
    if (trace.cancel_after != 0U && trace.rows.size() == trace.cancel_after) {
        throw Cancelled{};
    }
}

[[nodiscard]] StoredVerifyObserver observer(Trace& trace) {
    return {&observe, &trace};
}

void check_trace(const Trace& trace, std::span<const std::uint64_t> sizes, std::span<const std::uint64_t> windows,
                 const StoredVerifyCounts& final) {
    check(!trace.rows.empty() && trace.rows[0].phase == StoredVerifyPhase::begin && trace.rows[0].entry_index == 0U &&
              trace.rows[0].counts == StoredVerifyCounts{},
          "fixture start snapshot");
    std::size_t at = 1U;
    std::uint64_t streamed = 0U, verified = 0U, n_windows = 0U;
    for (std::size_t i = 0U; i < sizes.size(); ++i) {
        for (std::uint64_t j = 0U; j < windows[i]; ++j) {
            check(at < trace.rows.size(), "fixture missing window snapshot");
            const auto& row = trace.rows[at++];
            const auto remaining = sizes[i] - j * 32768U;
            streamed += (std::min)(remaining, UINT64_C(32768));
            ++n_windows;
            check(row.phase == StoredVerifyPhase::window_hashed && row.entry_index == i &&
                      row.counts.streamed_logical_bytes == streamed && row.counts.verified_logical_bytes == verified &&
                      row.counts.verified_resources == i &&
                      row.counts.raw_windows + row.counts.stored_chunks == n_windows,
                  "fixture unverified window snapshot");
        }
        check(at < trace.rows.size(), "fixture missing verified snapshot");
        const auto& row = trace.rows[at++];
        verified += sizes[i];
        check(row.phase == StoredVerifyPhase::resource_verified && row.entry_index == i &&
                  row.counts.streamed_logical_bytes == streamed && row.counts.verified_logical_bytes == verified &&
                  row.counts.verified_resources == i + 1U,
              "fixture verified resource snapshot");
    }
    check(at == trace.rows.size() && trace.rows.back().counts == final, "fixture complete trace");
}

constexpr StoredVerifyCounts kBasicCounts{3U, 0U, 3U, 0U, 577U, 577U, 3U, 560U};
constexpr StoredVerifyCounts kAuthoredCounts{1U, 2U, 1U, 4U, 65877U, 65877U, 3U, 32768U};
constexpr std::array<std::uint64_t, 3U> kBasicSizes{560U, 9U, 8U};
constexpr std::array<std::uint64_t, 3U> kBasicWindows{1U, 1U, 1U};
constexpr std::array<std::uint64_t, 3U> kAuthoredSizes{71U, 257U, 65549U};
constexpr std::array<std::uint64_t, 3U> kAuthoredWindows{1U, 1U, 3U};

[[nodiscard]] Bytes read_basic(const char* filename) {
    std::ifstream in(filename, std::ios::binary);
    check(static_cast<bool>(in), "fixture open exact input");
    Bytes bytes(1715U);
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    check(in.gcount() == static_cast<std::streamsize>(bytes.size()), "fixture input extent");
    char extra{};
    check(!in.get(extra) && in.eof() && !in.bad(), "fixture input terminal");
    return bytes;
}

[[nodiscard]] StoredVerifyReport basic_profile(View bytes) {
    const auto historical = verify_raw_lookup(bytes);
    Trace trace;
    auto report = verify_classic_stored_lookup(bytes, {}, {}, observer(trace));
    check(report.counts == kBasicCounts && report.summary.codec == Codec::none && historical.entries.size() == 3U &&
              report.summary.entries.size() == historical.entries.size(),
          "fixture basic exact raw parity");
    for (std::size_t i = 0U; i < historical.entries.size(); ++i) {
        const auto& a = historical.entries[i];
        const auto& b = report.summary.entries[i];
        check(a.resource == b.resource && a.part == b.part && a.refs == b.refs && a.hash == b.hash,
              "fixture old raw lookup parity");
    }
    check_trace(trace, kBasicSizes, kBasicWindows, kBasicCounts);
    return report;
}

[[nodiscard]] StoredVerifyReport authored_profile(const Authored& input, Codec codec, Census& census) {
    Trace trace;
    auto report = verify_classic_stored_lookup(input.archive, {}, {}, observer(trace));
    check(report.counts == kAuthoredCounts && report.summary.codec == codec && report.summary.image_count == 1U &&
              report.summary.boot_index == 1U && report.summary.boot == input.metadata &&
              report.summary.entries.size() == 3U && report.summary.entries[0].resource == input.metadata &&
              report.summary.entries[1].resource == input.raw && report.summary.entries[2].resource == input.chunked,
          "fixture authored stored profile");
    check_trace(trace, kAuthoredSizes, kAuthoredWindows, kAuthoredCounts);
    const StoredVerifyBudget exact{65877U, 5U, 3U};
    check(verify_classic_stored_lookup(input.archive, {}, exact).counts == report.counts, "fixture exact work budget");
    ++census.budget_equals;
    return report;
}

void preflight_refusal(View bytes, const Limits& limits, const StoredVerifyBudget& budget, std::string_view reason,
                       Census& census) {
    Trace trace;
    refuse_exact([&] { (void)verify_classic_stored_lookup(bytes, limits, budget, observer(trace)); }, reason,
                 census.profile_refusals);
    check(trace.rows.empty(), "fixture refusal before any observer");
}

void corrupt_digest(const Authored& input, const Resource& resource, std::uint64_t streamed, std::uint64_t verified,
                    std::uint64_t resources, std::size_t events, Census& census) {
    auto altered = input.archive;
    const auto last = resource.stored.offset + resource.stored.size - 1U;
    check(last < altered.size(), "fixture corrupt byte bounds");
    altered[static_cast<std::size_t>(last)] ^= 1U;
    Trace trace;
    refuse_exact([&] { (void)verify_classic_stored_lookup(altered, {}, {}, observer(trace)); },
                 "legacy WIM resource digest mismatch", census.profile_refusals);
    check(trace.rows.size() == events && trace.rows.back().phase == StoredVerifyPhase::window_hashed &&
              trace.rows.back().counts.streamed_logical_bytes == streamed &&
              trace.rows.back().counts.verified_logical_bytes == verified &&
              trace.rows.back().counts.verified_resources == resources,
          "fixture failed digest never reports resource verified");
}

void profile_controls(const Authored& input, Codec codec, Census& census) {
    const auto start = census.profile_refusals;
    for (const auto shape : {Shape::short_metadata, Shape::short_first, Shape::short_last}) {
        const auto incomplete = authored(codec, shape);
        preflight_refusal(incomplete.archive, {}, {}, "actual classic compressed chunk held", census);
    }

    corrupt_digest(input, input.metadata, 71U, 0U, 0U, 2U, census);
    corrupt_digest(input, input.raw, 328U, 71U, 1U, 4U, census);
    corrupt_digest(input, input.chunked, 65877U, 328U, 2U, 8U, census);

    const auto at = static_cast<std::size_t>(input.chunked.stored.offset);
    for (unsigned control = 0U; control < 4U; ++control) {
        auto malformed = input.archive;
        if (control == 0U) {
            put(malformed, at, 0U, 4U);
        } else if (control == 1U) {
            put(malformed, at + 4U, 32768U, 4U);
        } else if (control == 2U) {
            put(malformed, at, 32769U, 4U);
        } else {
            put(malformed, at + 4U, 65535U, 4U);
        }
        preflight_refusal(malformed, {}, {}, "invalid chunk extent", census);
    }

    constexpr StoredVerifyBudget hard{};
    preflight_refusal(input.archive, {}, {65876U, 5U, 3U}, "classic stored logical budget", census);
    preflight_refusal(input.archive, {}, {65877U, 4U, 3U}, "classic stored window budget", census);
    preflight_refusal(input.archive, {}, {65877U, 5U, 2U}, "classic stored resource budget", census);
    preflight_refusal(input.archive, {}, {hard.logical_bytes + 1U, hard.windows, hard.resources},
                      "classic stored verifier hard budget", census);
    preflight_refusal(input.archive, {}, {hard.logical_bytes, hard.windows + 1U, hard.resources},
                      "classic stored verifier hard budget", census);
    preflight_refusal(input.archive, {}, {hard.logical_bytes, hard.windows, hard.resources + 1U},
                      "classic stored verifier hard budget", census);
    Trace invalid;
    refuse_exact([&] { (void)verify_classic_stored_lookup(input.archive, {}, {}, {nullptr, &invalid}); },
                 "classic stored observer context", census.profile_refusals);
    check(invalid.rows.empty(), "fixture absent callback");

    for (const auto cutoff : {std::size_t{1U}, std::size_t{2U}}) {
        Trace trace;
        trace.cancel_after = cutoff;
        try {
            (void)verify_classic_stored_lookup(input.archive, {}, {}, observer(trace));
        } catch (const Cancelled&) {
            check(trace.rows.size() == cutoff && trace.rows.back().counts.verified_resources == 0U &&
                      trace.rows.back().counts.streamed_logical_bytes == (cutoff == 1U ? 0U : 71U),
                  "fixture exact cancellation boundary");
            ++census.profile_refusals;
            continue;
        }
        fail("fixture cancellation missing");
    }

    auto truncated = input.archive;
    truncated.pop_back();
    preflight_refusal(truncated, {}, {}, "resource extent", census);
    Limits limits;
    limits.entries = 2U;
    preflight_refusal(input.archive, limits, {}, "lookup count limit", census);
    limits = {};
    limits.chunks = 2U;
    preflight_refusal(input.archive, limits, {}, "chunk count limit", census);
    limits = {};
    limits.total_chunks = 3U;
    preflight_refusal(input.archive, limits, {}, "aggregate chunk count limit", census);
    check(census.profile_refusals - start == 23U, "fixture complete profile refusal census");
    check(input.archive == authored(codec).archive &&
              verify_classic_stored_lookup(input.archive).counts == kAuthoredCounts,
          "fixture unchanged source and fresh verification after refusal");
}

void append_profile(Bytes& packet, std::uint32_t id, View archive, const StoredVerifyReport& report) {
    append_le(packet, id, 4U);
    append_le(packet, report.summary.image_count, 4U);
    append_le(packet, archive.size(), 8U);
    const auto& c = report.counts;
    for (const auto value : {c.raw_resources, c.stored_chunk_resources, c.raw_windows, c.stored_chunks,
                             c.streamed_logical_bytes, c.verified_logical_bytes, c.verified_resources, c.max_window}) {
        append_le(packet, value, 8U);
    }
    append_le(packet, report.summary.entries.size(), 4U);
    for (const auto& entry : report.summary.entries) {
        append_le(packet, entry.resource.flags, 4U);
        append_le(packet, entry.resource.stored.offset, 8U);
        append_le(packet, entry.resource.stored.size, 8U);
        append_le(packet, entry.resource.logical, 8U);
        append(packet, entry.hash);
    }
    append(packet, archive);
}

}  // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 2, "fixture exact basic input argument");
        Census census;
        digest_controls(census);
        const auto basic = read_basic(argv[1]);
        const auto basic_report = basic_profile(basic);
        const auto xpress = authored(Codec::xpress);
        const auto lzx = authored(Codec::lzx);
        const auto xpress_report = authored_profile(xpress, Codec::xpress, census);
        const auto lzx_report = authored_profile(lzx, Codec::lzx, census);
        profile_controls(xpress, Codec::xpress, census);
        profile_controls(lzx, Codec::lzx, census);
        check(census.schedules == 48U && census.refusals == 5U && census.profile_refusals == 46U &&
                  census.budget_equals == 2U,
              "fixture complete control census");

        constexpr std::array<Byte, 8U> magic{'F', 'Z', 'W', 'I', 'M', 'S', 'T', '1'};
        Bytes packet;
        append(packet, magic);
        append_le(packet, 1U, 4U);
        append_le(packet, kVectors.size(), 4U);
        append_le(packet, census.schedules, 4U);
        append_le(packet, census.refusals + census.profile_refusals, 4U);
        append_le(packet, 3U, 4U);
        append_profile(packet, 0U, basic, basic_report);
        append_profile(packet, 1U, xpress.archive, xpress_report);
        append_profile(packet, 2U, lzx.archive, lzx_report);
        check(packet.size() == 134971U, "fixture exact evidence packet extent");
        std::cout.write(reinterpret_cast<const char*>(packet.data()), static_cast<std::streamsize>(packet.size()));
        check(static_cast<bool>(std::cout), "fixture evidence output");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "classic stored WIM lookup fixture HOLD: " << error.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "classic stored WIM lookup fixture HOLD: unexpected error\n";
        return 1;
    }
}

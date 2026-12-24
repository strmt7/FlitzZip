#include "test_util.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

extern "C" {
#include "../../third_party/lhasa/lib/lha_decoder.h"
}

namespace {

struct Source {
    std::size_t calls = 0;
};

std::size_t read_pattern(void* output, std::size_t length, void* context) {
    auto& source = *static_cast<Source*>(context);
    ++source.calls;
    std::fill_n(static_cast<std::uint8_t*>(output), length, std::uint8_t{0x5a});
    return length;
}

using Decoder = std::unique_ptr<LHADecoder, decltype(&lha_decoder_free)>;

Decoder open_raw(Source& source, std::uint64_t length) {
    const auto* type = lha_decoder_for_name("-lh0-");
    REQUIRE_TRUE(type != nullptr);
    Decoder decoder(lha_decoder_new(type, read_pattern, &source, length), lha_decoder_free);
    REQUIRE_TRUE(decoder != nullptr);
    return decoder;
}

struct Progress {
    unsigned int total;
    std::uint64_t next = 0;
    bool valid = true;
};

void observe_progress(unsigned int current, unsigned int total, void* context) {
    auto& progress = *static_cast<Progress*>(context);
    if (total != progress.total || current != progress.next || current > total) {
        progress.valid = false;
    }
    ++progress.next;
}

struct Geometry {
    std::uint64_t length;
    std::uint64_t width;
    unsigned int total;
};

// Independently calculated using unbounded integer ceiling and the stock
// raw decoder's 2048-byte base. No large input allocation or decode.
constexpr std::array<Geometry, 16> kGeometry{{
    {0ULL, 2048ULL, 0U},
    {1ULL, 2048ULL, 1U},
    {2047ULL, 2048ULL, 1U},
    {2048ULL, 2048ULL, 1U},
    {2049ULL, 2048ULL, 2U},
    {268435455ULL, 2048ULL, 131072U},
    {268435456ULL, 2048ULL, 131072U},
    {268435457ULL, 4096ULL, 65537U},
    {536870911ULL, 4096ULL, 131072U},
    {536870912ULL, 4096ULL, 131072U},
    {536870913ULL, 8192ULL, 65537U},
    {281474976710655ULL, 2147483648ULL, 131072U},
    {281474976710656ULL, 2147483648ULL, 131072U},
    {281474976710657ULL, 4294967296ULL, 65537U},
    {9223372036854775808ULL, 70368744177664ULL, 131072U},
    {18446744073709551615ULL, 140737488355328ULL, 131072U},
}};

}  // namespace

TEST_CASE(lha_progress_geometry_full_declared_length_domain) {
    for (const auto& geometry : kGeometry) {
        Source source;
        auto decoder = open_raw(source, geometry.length);
        Progress progress{geometry.total};
        lha_decoder_monitor(decoder.get(), observe_progress, &progress);
        REQUIRE_TRUE(progress.valid);
        REQUIRE_EQ(progress.next, 1ULL);
        REQUIRE_EQ(decoder->block_size, geometry.width);
        REQUIRE_EQ(decoder->total_blocks, geometry.total);

        // Model only the arithmetic at a settled private stream position.
        // The real monitor drives each callback; no huge stream is decoded.
        decoder->stream_pos = geometry.length;
        lha_decoder_monitor(decoder.get(), observe_progress, &progress);
        REQUIRE_TRUE(progress.valid);
        REQUIRE_EQ(progress.next, static_cast<std::uint64_t>(geometry.total) + 1U);
        REQUIRE_EQ(decoder->last_block, geometry.total);
        REQUIRE_EQ(source.calls, 0U);

        lha_decoder_monitor(decoder.get(), observe_progress, &progress);
        REQUIRE_EQ(progress.next, static_cast<std::uint64_t>(geometry.total) + 1U);
    }
}

TEST_CASE(lha_progress_actual_raw_reads_and_resume_reporting) {
    Source source;
    auto decoder = open_raw(source, 4100);
    Progress progress{3};
    std::array<std::uint8_t, 4105> output{};
    output.fill(0xcc);
    lha_decoder_monitor(decoder.get(), observe_progress, &progress);
    REQUIRE_EQ(progress.next, 1ULL);

    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data(), 1), 1U);
    REQUIRE_EQ(progress.next, 2ULL);
    lha_decoder_monitor(decoder.get(), nullptr, nullptr);
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data() + 1, 2048), 2048U);
    REQUIRE_EQ(progress.next, 2ULL);
    lha_decoder_monitor(decoder.get(), observe_progress, &progress);
    REQUIRE_EQ(progress.next, 3ULL);

    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data() + 2049, output.size() - 2049), 2051U);
    REQUIRE_EQ(progress.next, 4ULL);
    REQUIRE_TRUE(progress.valid);
    REQUIRE_EQ(lha_decoder_get_length(decoder.get()), 4100ULL);
    REQUIRE_TRUE(std::all_of(output.begin(), output.begin() + 4100, [](auto byte) { return byte == 0x5a; }));
    REQUIRE_TRUE(std::all_of(output.begin() + 4100, output.end(), [](auto byte) { return byte == 0xcc; }));
    REQUIRE_TRUE(source.calls > 0);
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data() + 4100, 5), 0U);
    REQUIRE_EQ(progress.next, 4ULL);
}

TEST_CASE(lha_read_remaining_length_does_not_wrap) {
    Source source;
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    auto decoder = open_raw(source, maximum);
    // Private boundary setup only; the two returned bytes are real reads.
    decoder->stream_pos = maximum - 2;
    std::array<std::uint8_t, 4> output{0xcc, 0xcc, 0xcc, 0xcc};
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data(), output.size()), 2U);
    REQUIRE_EQ(lha_decoder_get_length(decoder.get()), maximum);
    REQUIRE_EQ(output[0], 0x5a);
    REQUIRE_EQ(output[1], 0x5a);
    REQUIRE_EQ(output[2], 0xcc);
    REQUIRE_EQ(output[3], 0xcc);
    REQUIRE_EQ(lha_decoder_read(decoder.get(), output.data() + 2, 2), 0U);

    auto invalid = open_raw(source, 1);
    invalid->stream_pos = 2;
    const auto calls = source.calls;
    REQUIRE_EQ(lha_decoder_read(invalid.get(), output.data(), output.size()), 0U);
    REQUIRE_EQ(invalid->decoder_failed, 1U);
    REQUIRE_EQ(source.calls, calls);
}

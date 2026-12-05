#include "core/archive.hpp"
#include "core/archive_blocks.hpp"
#include "core/archive_block_version.hpp"
#include "core/checksum.hpp"
#include "core/structured/lag16.hpp"
#include "core/structured/structured_codec.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <array>
#include <fstream>
#include <iterator>

namespace {

using namespace flitzzip_test;

// Purpose: Generate a deterministic five-channel modular 16-bit random-walk stream.
// Inputs: Exact desired extent. Outputs: Original little-endian words with a retained partial-row tail.
std::vector<std::byte> channel_source(std::size_t extent) {
    std::vector<std::byte> source(extent, std::byte{23});
    std::array<std::uint16_t, 5> values{1111U, 13111U, 27111U, 42111U, 55111U};
    std::uint32_t state = 0x61e2ff39U;
    for (std::size_t i = 0; i < extent / 2U; ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        auto& value = values[i % values.size()];
        value = static_cast<std::uint16_t>(value + state % 7U - 3U);
        source[i * 2U] = static_cast<std::byte>(value & 255U);
        source[i * 2U + 1U] = static_cast<std::byte>(value >> 8U);
    }
    return source;
}

// Purpose: Check the independent channel-major byte ordering and all lag/tail extents.
// Inputs: Literal known words and a deterministic arbitrary-byte boundary series.
// Outputs: Exact expected transformed bytes and byte-identical inverse for every tested lag.
TEST_CASE(flzip_cpu_lag16_exact_layout_and_boundaries) {
    constexpr std::array input{std::byte{10},  std::byte{0},   std::byte{232}, std::byte{3}, std::byte{12},
                               std::byte{0},   std::byte{235}, std::byte{3},   std::byte{9}, std::byte{0},
                               std::byte{233}, std::byte{3},   std::byte{23}};
    constexpr std::array expected{std::byte{20}, std::byte{4}, std::byte{5}, std::byte{208}, std::byte{6},
                                  std::byte{3},  std::byte{0}, std::byte{0}, std::byte{0},   std::byte{7},
                                  std::byte{0},  std::byte{0}, std::byte{23}};
    std::array<std::byte, input.size()> transformed{}, restored{};
    flitzzip::structured::transform_lag16(input, transformed, 2U);
    REQUIRE_EQ(transformed, expected);
    flitzzip::structured::transform_lag16(transformed, restored, 2U, true);
    REQUIRE_EQ(restored, input);
    std::uint32_t state = 1729U;
    for (std::uint8_t lag = 2U; lag <= 32U; ++lag) {
        for (const auto extent : {1U, 2U * lag - 1U, 2U * lag, 2U * lag + 1U, 4096U, 65537U}) {
            std::vector<std::byte> bytes(extent), encoded(extent), original(extent);
            for (auto& byte : bytes) {
                state ^= state << 13U;
                state ^= state >> 17U;
                state ^= state << 5U;
                byte = static_cast<std::byte>(state);
            }
            flitzzip::structured::transform_lag16(bytes, encoded, lag);
            flitzzip::structured::transform_lag16(encoded, original, lag, true);
            REQUIRE_EQ(original, bytes);
        }
    }
}

// Purpose: Check actual bounded lag selection and meaningful-incumbent admission.
// Inputs: Interleaved source and a compact preceding size that rejects the sample gate.
// Outputs: Lag five, one complete subtype-12 frame with exact restore, no low-ceiling full trial.
TEST_CASE(flzip_cpu_lag16_exact_candidate_and_gate) {
    const auto source = channel_source(512U * 1024U + 3U);
    REQUIRE_EQ(flitzzip::structured::select_lag16(source), std::optional<std::uint8_t>{5U});
    REQUIRE_TRUE(!flitzzip::structured::select_lag16(std::span(source).first(4095U)));
    flitzzip::structured::StructuredCodecWorkspace codec(source.size(), 5);
    flitzzip::structured::Counters counters;
    const auto candidate = codec.select_native_lag16_payload(source, source.size(), counters);
    REQUIRE_TRUE(candidate.has_value());
    REQUIRE_EQ((*candidate)[0], std::byte{12});
    REQUIRE_EQ((*candidate)[1], std::byte{2});
    REQUIRE_EQ((*candidate)[2], std::byte{5});
    REQUIRE_EQ(counters.sample_frames, 3U);
    REQUIRE_EQ(counters.full_trials, 1U);
    std::vector<std::byte> output(source.size());
    codec.restore_compact_payload(*candidate, output);
    REQUIRE_EQ(output, source);
    flitzzip::structured::Counters rejected;
    REQUIRE_TRUE(!codec.select_native_lag16_payload(source, 1024U, rejected));
    REQUIRE_EQ(rejected.sample_frames, 3U);
    REQUIRE_EQ(rejected.full_trials, 0U);
}

// Purpose: Check the new subtype's independent version floor while preserving the two-byte inspected prefix.
// Inputs: Native kind-14 descriptor and compact subtype/width/lag bytes.
// Outputs: Version fifteen and exact prefix extent; older subtype headers still require twelve.
TEST_CASE(flzip_cpu_lag16_native_subtype_version_floor) {
    const std::array payload{std::byte{12}, std::byte{2}, std::byte{5}, std::byte{0}};
    const flitzzip::BlockDescriptor block{.kind = flitzzip::BlockKind::CpuStructured,
                                          .uncompressed_len = 4096U,
                                          .encoded_len = static_cast<std::uint32_t>(payload.size())};
    REQUIRE_EQ(flitzzip::encoded_block_version_prefix_bytes(block.kind), 2U);
    REQUIRE_EQ(flitzzip::minimum_archive_version_for_encoded_header(block, std::span(payload).first(2U)), 15U);
    REQUIRE_EQ(flitzzip::inspect_encoded_block_version(block, payload).minimum_version, 15U);
}

// Purpose: Confirm actual native structured selection, complete and selected restoration and checksum-only readback.
// Inputs: Original five-channel data with an unaligned tail and a prior ordinary compression lane.
// Outputs: Meaningful smaller native kind-14/subtype-12 payload, version fifteen, exact source bytes.
TEST_CASE(flzip_cpu_lag16_native_archive_roundtrip) {
    constexpr std::uint32_t block_bytes = 1024U * 1024U;
    const auto source = channel_source(512U * 1024U + 3U);
    flitzzip::ArchiveCodecOptions codec{.block_size = block_bytes, .worker_count = 1U, .compression_level = 5};
    const auto ordinary = flitzzip::encode_chunk_cpu(source, codec);
    codec.cpu_structured = true;
    const auto encoded = flitzzip::encode_chunk_cpu(source, codec);
    REQUIRE_EQ(encoded.blocks.size(), 1U);
    REQUIRE_EQ(encoded.blocks.front().kind, flitzzip::BlockKind::CpuStructured);
    REQUIRE_EQ(encoded.payload.front(), std::byte{12});
    REQUIRE_TRUE(encoded.payload.size() < ordinary.payload.size());
    const auto checksum = flitzzip::crc_ordinary_cpu_chunk(encoded.payload, encoded.blocks, source.size(), codec);
    REQUIRE_TRUE(checksum.has_value());
    REQUIRE_EQ(*checksum, flitzzip::crc32(source));
    std::vector<std::byte> output(source.size());
    flitzzip::decode_chunk_cpu(encoded.payload, encoded.blocks, output, codec);
    REQUIRE_EQ(output, source);
    ScopedTestDirectory cleanup{test_temp_dir("flzip-lag16")};
    const auto member = cleanup.path / "channels.bin";
    const std::string content(reinterpret_cast<const char*>(source.data()), source.size());
    {
        std::ofstream file(member, std::ios::binary);
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
        REQUIRE_TRUE(file.good());
    }
    const auto archive = cleanup.path / "archive.flzip";
    const flitzzip::CompressOptions options{.gpu_required = false,
                                            .force_cpu = true,
                                            .chunk_size = block_bytes,
                                            .block_size = block_bytes,
                                            .worker_count = 1U,
                                            .max_inflight_chunks = 1U,
                                            .compression_level = 5,
                                            .compression_mode = flitzzip::NativeCompressionMode::CpuStructured,
                                            .verify_after_write = true};
    (void)flitzzip::compress_flzip({member}, archive, options);
    const auto index = read_test_archive_index(archive);
    REQUIRE_EQ(index.version, 15U);
    REQUIRE_EQ(index.entries.front().blocks.front().kind, flitzzip::BlockKind::CpuStructured);
    const flitzzip::ExtractOptions extraction{.gpu_required = false,
                                              .force_cpu = true,
                                              .chunk_size = block_bytes,
                                              .block_size = block_bytes,
                                              .worker_count = 1U,
                                              .max_inflight_chunks = 1U};
    REQUIRE_EQ(flitzzip::verify_flzip(archive, extraction).entries, 1U);
    for (const bool single : {false, true}) {
        const auto destination = cleanup.path / (single ? "selected" : "full");
        if (single) {
            (void)flitzzip::extract_flzip_member(archive, destination, "channels.bin", extraction);
        } else {
            (void)flitzzip::extract_flzip(archive, destination, extraction);
        }
        std::ifstream restored(destination / "channels.bin", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), {}), content);
    }
}

}  // namespace

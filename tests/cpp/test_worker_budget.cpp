#include "test_util.hpp"

#include "core/archive.hpp"
#include "core/archive_blocks.hpp"
#include "core/result.hpp"

#include <array>
#include <fstream>
#include <limits>

// Purpose: Keep complete CPU block representations identical when balanced range geometry changes context reuse.
// Inputs: Ten mixed blocks plus a short tail; serial encoding and worker counts 1,2,3,4,9 at effort five.
// Outputs: Requires identical payload/descriptors and exact full/selective decode without touching other block kinds.
TEST_CASE(cpu_codec_worker_geometry_preserves_encoded_bytes) {
    constexpr auto block_size = flitzzip::kMinArchiveBlockBytes;
    std::vector<std::byte> input(10U * block_size + 127U);
    std::uint32_t state = 0x92F71461U;
    for (std::size_t i = 0; i < input.size(); ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        const auto family = (i / block_size) % 3U;
        input[i] = family == 0U ? std::byte{'F'} : static_cast<std::byte>(family == 1U ? i % 17U : state & 255U);
    }
    flitzzip::ArchiveCodecOptions options{.block_size = block_size, .worker_count = 1U, .compression_level = 5};
    const auto baseline = flitzzip::encode_chunk_cpu(input, options);
    REQUIRE_TRUE(std::ranges::any_of(baseline.blocks,
                                     [](const auto& block) { return block.kind == flitzzip::BlockKind::CpuZstd; }));
    for (const auto workers : {1U, 2U, 3U, 4U, 9U}) {
        options.worker_count = workers;
        const auto encoded = flitzzip::encode_chunk_cpu(input, options);
        REQUIRE_EQ(encoded.payload, baseline.payload);
        REQUIRE_EQ(encoded.blocks.size(), baseline.blocks.size());
        for (std::size_t i = 0; i < encoded.blocks.size(); ++i) {
            const auto& actual = encoded.blocks[i];
            const auto& expected = baseline.blocks[i];
            REQUIRE_EQ(actual.kind, expected.kind);
            REQUIRE_EQ(actual.fill_value, expected.fill_value);
            REQUIRE_EQ(actual.uncompressed_len, expected.uncompressed_len);
            REQUIRE_EQ(actual.encoded_offset, expected.encoded_offset);
            REQUIRE_EQ(actual.encoded_len, expected.encoded_len);
        }
        std::vector<std::byte> output(input.size());
        flitzzip::decode_chunk_cpu(encoded.payload, encoded.blocks, output, options);
        REQUIRE_EQ(output, input);
        std::ranges::fill(output, std::byte{0xCD});
        flitzzip::decode_cpu_only_blocks_cpu(encoded.payload, encoded.blocks, output, options);
        std::size_t offset = 0;
        for (const auto& block : encoded.blocks) {
            const auto count = static_cast<std::size_t>(block.uncompressed_len);
            const auto actual = std::span(output).subspan(offset, count);
            if (block.kind == flitzzip::BlockKind::CpuZstd || block.kind == flitzzip::BlockKind::Deflate) {
                REQUIRE_TRUE(std::equal(actual.begin(), actual.end(), input.begin() + offset));
            } else {
                REQUIRE_TRUE(std::ranges::all_of(actual, [](std::byte value) { return value == std::byte{0xCD}; }));
            }
            offset += count;
        }
    }
}

// Purpose: Keep concurrency admission identical to real complete-block grouping, including uneven decoded lengths.
// Inputs: Seven six-byte blocks under a ten-byte window, exact fits, empty blocks, and extreme byte bounds.
// Outputs: Requires exact count/extent and rejects zero or oversized lengths without unsigned wraparound.
TEST_CASE(decode_block_window_exact_admission) {
    std::array<flitzzip::BlockDescriptor, 7> blocks{};
    for (auto& block : blocks) {
        block.uncompressed_len = 6U;
    }
    REQUIRE_EQ(flitzzip::count_decode_block_windows(blocks, 10U), 7U);
    REQUIRE_EQ(flitzzip::count_decode_block_windows(blocks, 12U), 4U);
    REQUIRE_EQ(flitzzip::count_decode_block_windows(blocks, 42U), 1U);
    const auto first = flitzzip::resolve_decode_block_window(blocks, 0, 12U);
    REQUIRE_EQ(first.end, 2U);
    REQUIRE_EQ(first.uncompressed_size, 12U);
    REQUIRE_EQ(flitzzip::count_decode_block_windows({}, 1U), 0U);
    bool invalid_index = false;
    try {
        (void)flitzzip::resolve_decode_block_window(blocks, blocks.size() + 1U, 12U);
    } catch (const flitzzip::ArchiveError&) {
        invalid_index = true;
    }
    REQUIRE_TRUE(invalid_index);
    for (auto& block : blocks) {
        block.uncompressed_len = std::numeric_limits<std::uint32_t>::max();
    }
    REQUIRE_EQ(flitzzip::count_decode_block_windows(blocks, std::numeric_limits<std::uint64_t>::max()), 1U);
    for (const auto bad_limit : {0ULL, 1ULL}) {
        bool threw = false;
        try {
            (void)flitzzip::count_decode_block_windows(blocks, bad_limit);
        } catch (const flitzzip::ArchiveError&) {
            threw = true;
        }
        REQUIRE_TRUE(threw);
    }
    blocks.front().uncompressed_len = 0U;
    bool threw = false;
    try {
        (void)flitzzip::count_decode_block_windows(blocks, std::numeric_limits<std::uint64_t>::max());
    } catch (const flitzzip::ArchiveError&) {
        threw = true;
    }
    REQUIRE_TRUE(threw);
}

// Purpose: Exercise one production backend when requested queue depth exceeds its aggregate workers.
// Inputs: use_gpu selects required HIP or CPU; multi-chunk input is read back through a smaller decode window.
// Outputs: Requires depth two and exact bytes in all operations, with HIP telemetry when requested; cleans closed
// files.
void require_pipeline_worker_cap_roundtrip(bool use_gpu) {
    const auto root = test_temp_dir(use_gpu ? "gpu-worker-cap-roundtrip" : "cpu-worker-cap-roundtrip");
    const auto source = root / "input.bin";
    const auto archive = root / "input.flzip";
    std::vector<std::byte> input(3U * 1024U * 1024U + 17U);
    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = static_cast<std::byte>(i % 251U);
    }
    {
        std::ofstream file(source, std::ios::binary);
        file.write(reinterpret_cast<const char*>(input.data()), static_cast<std::streamsize>(input.size()));
        REQUIRE_TRUE(file.good());
    }
    flitzzip::CompressOptions compress;
    compress.force_cpu = !use_gpu;
    compress.gpu_required = use_gpu;
    compress.worker_count = 2U;
    compress.max_inflight_chunks = 8U;
    compress.chunk_size = 1024U * 1024U;
    compress.block_size = flitzzip::kMinArchiveBlockBytes;
    compress.verify_after_write = true;
    const auto created = flitzzip::compress_flzip({source}, archive, compress);
    REQUIRE_EQ(created.inflight_chunks, 2U);
    REQUIRE_EQ(created.gpu_used, use_gpu);
    if (use_gpu) {
        REQUIRE_TRUE(created.gpu_runtime.kernel_launches > 0U);
    }
    flitzzip::ExtractOptions extract;
    extract.force_cpu = !use_gpu;
    extract.gpu_required = use_gpu;
    extract.worker_count = 2U;
    extract.max_inflight_chunks = 8U;
    extract.chunk_size = flitzzip::kMinArchiveBlockBytes;
    extract.block_size = flitzzip::kMinArchiveBlockBytes;
    REQUIRE_EQ(flitzzip::verify_flzip(archive, extract).inflight_chunks, 2U);
    REQUIRE_EQ(flitzzip::extract_flzip(archive, root / "decoded", extract).inflight_chunks, 2U);
    {
        std::ifstream decoded(root / "decoded" / "input.bin", std::ios::binary);
        std::vector<std::byte> output(input.size());
        decoded.read(reinterpret_cast<char*>(output.data()), static_cast<std::streamsize>(output.size()));
        REQUIRE_EQ(decoded.gcount(), static_cast<std::streamsize>(input.size()));
        REQUIRE_EQ(output, input);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Verify worker-capped production queues in CPU-only CI and on available HIP development systems.
// Inputs: Both backend policies; required HIP runs only when the backend and device are available.
// Outputs: Requires byte-exact creation, verification, and extraction without a CPU fallback in the GPU lane.
TEST_CASE(flzip_pipeline_worker_cap_roundtrip) {
    require_pipeline_worker_cap_roundtrip(false);
    if (flitzzip::query_gpu_info().available) {
        require_pipeline_worker_cap_roundtrip(true);
    }
}

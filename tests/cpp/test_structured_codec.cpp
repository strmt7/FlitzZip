#include "core/archive.hpp"
#include "core/archive_blocks.hpp"
#include "core/checksum.hpp"
#include "core/structured/structured_codec.hpp"
#include "core/structured/structured_memory.hpp"
#include "core/result.hpp"
#include "zstd/zstd_runtime.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"
#include "../../tools/research/structured_codec_tests.hpp"

#include <array>
#include <fstream>
#include <memory>
#include <utility>
#include <iterator>

namespace {

using namespace flitzzip_test;

// Purpose: Produce a nonperiodic exact integer series with inexpensive reversible predictors.
// Inputs: One positive byte extent divisible by four. Outputs: Owned little-endian uint32 word bytes.
std::vector<std::byte> numeric_source(std::size_t extent) {
    std::vector<std::byte> result(extent);
    for (std::size_t i = 0; i < extent / 4U; ++i) {
        const auto word = static_cast<std::uint32_t>(i * 101U + (i / 97U) * 19U);
        for (unsigned lane = 0; lane < 4U; ++lane) {
            result[i * 4U + lane] = static_cast<std::byte>((word >> (lane * 8U)) & 255U);
        }
    }
    return result;
}

// Purpose: Compare the pinned native and configured one-shot base frames and the two selector APIs.
// Inputs: Stable source bytes and one valid native base effort.
// Outputs: Exact checksum-only framing difference, equal structured candidate bytes and trial accounting.
void require_native_reference_equivalence(std::span<const std::byte> source, int level) {
    const auto& runtime = flitzzip::zstd_runtime();
    const auto release = [&runtime](flitzzip::ZstdCompressionContext* context) {
        runtime.free_compression_context(context);
    };
    using Context = std::unique_ptr<flitzzip::ZstdCompressionContext, decltype(release)>;
    Context ordinary(runtime.create_compression_context(), release);
    Context configured(runtime.create_compression_context(), release);
    REQUIRE_TRUE(ordinary && configured);
    const auto bound = runtime.block_compress_bound(source.size());
    std::vector<std::byte> previous(bound), checksummed(bound);
    std::size_t base = 0U, winner = source.size();
    for (int effort = 1; effort <= level; ++effort) {
        base = runtime.compress_block_with_context(ordinary.get(), previous.data(), previous.size(), source.data(),
                                                   source.size(), effort);
        REQUIRE_TRUE(!runtime.is_error(base));
        winner = std::min(winner, base);
    }
    for (const auto [parameter, value] : std::array{std::pair{flitzzip::kZstdCompressionLevelParameter, level},
                                                    std::pair{flitzzip::kZstdContentChecksumParameter, 1},
                                                    std::pair{flitzzip::kZstdContentSizeParameter, 1}}) {
        REQUIRE_TRUE(!runtime.is_error(runtime.set_compression_parameter(configured.get(), parameter, value)));
    }
    const auto size = runtime.compress_configured_block(configured.get(), checksummed.data(), checksummed.size(),
                                                        source.data(), source.size());
    REQUIRE_TRUE(!runtime.is_error(size));
    REQUIRE_EQ(size, base + 4U);
    REQUIRE_TRUE(base >= 5U);
    REQUIRE_TRUE(std::ranges::equal(std::span(previous).first(4U), std::span(checksummed).first(4U)));
    REQUIRE_EQ(previous[4] ^ checksummed[4], std::byte{4});
    REQUIRE_TRUE(
        std::ranges::equal(std::span(previous).subspan(5U, base - 5U), std::span(checksummed).subspan(5U, base - 5U)));
    flitzzip::structured::StructuredCodecWorkspace codec(source.size(), level);
    for (const auto policy :
         {flitzzip::structured::Policy::PortfolioAdaptive, flitzzip::structured::Policy::PortfolioMarkers}) {
        flitzzip::structured::Counters direct_counts, native_counts;
        const auto direct = codec.select_compact_payload(source, policy, winner, direct_counts);
        const auto native =
            codec.select_compact_payload_from_native_reference(source, policy, winner, base, native_counts);
        REQUIRE_EQ(native, direct);
        REQUIRE_EQ(native_counts.screened_widths, direct_counts.screened_widths);
        REQUIRE_EQ(native_counts.sample_frames, direct_counts.sample_frames);
        REQUIRE_EQ(native_counts.full_trials, direct_counts.full_trials);
        REQUIRE_EQ(native_counts.high_plain_trials, direct_counts.high_plain_trials);
    }
}

// Purpose: Keep the source-sized checksum-only equivalence an executable pinned-runtime contract.
// Inputs: Numeric and opaque sources at dictionary-size boundaries and base efforts one, five and nine.
// Outputs: Every actual frame/selection pair retains its exact bytes; future runtime changes requalify the assumption.
TEST_CASE(flzip_cpu_structured_native_base_reference_equivalence) {
    for (const auto extent : {4096U, 16385U, 131073U, 1048576U}) {
        const auto numeric = numeric_source(extent);
        std::vector<std::byte> opaque(extent);
        std::uint32_t state = 0xCAFEBABEU;
        for (auto& value : opaque) {
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            value = static_cast<std::byte>(state & 255U);
        }
        for (const auto level : {1, 5, 9}) {
            require_native_reference_equivalence(numeric, level);
            require_native_reference_equivalence(opaque, level);
        }
    }
}

// Purpose: Run the shared exact coordinate and independent codec contracts in ordinary product testing.
// Inputs: Deterministic bounded sources from the existing component suite.
// Outputs: All structured subtype, policy, inverse, cancellation and exact readback assertions pass.
TEST_CASE(flzip_cpu_structured_component_contracts) {
    flitzzip::research::run_structured_codec_selftests();
}

// Purpose: Verify actual product selection, strict size improvement and repeat-block recovery.
// Inputs: Numeric series with a repeated complete block and a short nonstructured tail, both CPU modes.
// Outputs: Kind 14 wins where appropriate, ordinary tails retain their method, and CPU recovery is exact.
TEST_CASE(flzip_cpu_structured_native_block_roundtrip) {
    constexpr std::uint32_t block_bytes = 65536U;
    const auto base = numeric_source(block_bytes);
    auto input = base;
    input.insert(input.end(), base.begin(), base.end());
    input.insert(input.end(), {std::byte{17}, std::byte{0}, std::byte{23}});
    for (const bool maximum : {false, true}) {
        flitzzip::ArchiveCodecOptions options{
            .block_size = block_bytes, .worker_count = 1U, .compression_level = 5, .cpu_maximum = maximum};
        const auto ordinary = flitzzip::encode_chunk_cpu(input, options);
        options.cpu_structured = true;
        const auto encoded = flitzzip::encode_chunk_cpu(input, options);
        REQUIRE_EQ(encoded.blocks.size(), 3U);
        REQUIRE_EQ(encoded.blocks[0].kind, flitzzip::BlockKind::CpuStructured);
        REQUIRE_EQ(encoded.blocks[1].kind, encoded.blocks[0].kind);
        REQUIRE_EQ(encoded.blocks[1].encoded_len, encoded.blocks[0].encoded_len);
        REQUIRE_EQ(encoded.blocks[2].kind, ordinary.blocks[2].kind);
        REQUIRE_TRUE(encoded.blocks[0].encoded_len < ordinary.blocks[0].encoded_len);
        REQUIRE_TRUE(encoded.payload.size() < ordinary.payload.size());
        REQUIRE_TRUE(flitzzip::block_table_contains_cpu_only(encoded.blocks));
        REQUIRE_TRUE(flitzzip::block_kind_has_payload(encoded.blocks[0].kind));
        for (const auto workers : {1U, 2U}) {
            options.worker_count = workers;
            const auto crc = flitzzip::crc_ordinary_cpu_chunk(encoded.payload, encoded.blocks, input.size(), options);
            REQUIRE_TRUE(crc.has_value());
            REQUIRE_EQ(*crc, flitzzip::crc32(input));
            std::vector<std::byte> output(input.size());
            flitzzip::decode_chunk_cpu(encoded.payload, encoded.blocks, output, options);
            REQUIRE_EQ(output, input);
            std::ranges::fill(std::span(output).first(2U * block_bytes), std::byte{0});
            flitzzip::decode_cpu_only_blocks_cpu(encoded.payload, encoded.blocks, output, options);
            REQUIRE_EQ(output, input);
        }
    }
}

// Purpose: Qualify the complete native archive and member selection with actual shared structured payloads.
// Inputs: Two identical files with structured numeric bytes and a verified CPU-only deduplicating writer.
// Outputs: Version twelve, identical reused payload, full and selected byte-exact recovery.
TEST_CASE(flzip_cpu_structured_archive_publication_and_selected_recovery) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-structured")};
    const auto source = cleanup.path / "source";
    std::filesystem::create_directories(source);
    const auto data = numeric_source(65536U);
    const std::string bytes(reinterpret_cast<const char*>(data.data()), data.size());
    for (const auto* name : {"first.bin", "repeat.bin"}) {
        std::ofstream file(source / name, std::ios::binary);
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        REQUIRE_TRUE(file.good());
    }
    const auto archive = cleanup.path / "archive.flzip";
    flitzzip::CompressOptions options{.gpu_required = false,
                                      .force_cpu = true,
                                      .chunk_size = 65536U,
                                      .block_size = 65536U,
                                      .worker_count = 1U,
                                      .max_inflight_chunks = 1U,
                                      .compression_level = 5,
                                      .compression_mode = flitzzip::NativeCompressionMode::CpuStructured,
                                      .verify_after_write = true,
                                      .deduplicate = true};
    const auto stats = flitzzip::compress_flzip({source}, archive, options);
    REQUIRE_TRUE(!stats.gpu_used);
    const auto index = read_test_archive_index(archive);
    REQUIRE_EQ(index.version, 12U);
    REQUIRE_EQ(index.entries.size(), 3U);
    REQUIRE_EQ(index.entries[1].blocks.front().kind, flitzzip::BlockKind::CpuStructured);
    REQUIRE_EQ(index.entries[1].payload_offset, index.entries[2].payload_offset);
    const flitzzip::ExtractOptions extraction{.gpu_required = false,
                                              .force_cpu = true,
                                              .chunk_size = 65536U,
                                              .block_size = 65536U,
                                              .worker_count = 1U,
                                              .max_inflight_chunks = 1U};
    const auto full = cleanup.path / "full";
    REQUIRE_EQ(flitzzip::verify_flzip(archive, extraction).entries, 3U);
    (void)flitzzip::extract_flzip(archive, full, extraction);
    for (const auto* name : {"first.bin", "repeat.bin"}) {
        std::ifstream file(full / "source" / name, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(file), {}), bytes);
    }
    const auto single = cleanup.path / "single";
    (void)flitzzip::extract_flzip_member(archive, single, "source/repeat.bin", extraction);
    REQUIRE_EQ(count_regular_files(single), 1U);
    std::ifstream restored(single / "source" / "repeat.bin", std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), {}), bytes);
}

// Purpose: Preserve the previous archive version on exact motif winners under the explicit structured profile.
// Inputs: Uniform and exact short-period sources, both ordinary and structured options.
// Outputs: Identical native descriptors and payloads without a structured trial or newer required version.
TEST_CASE(flzip_cpu_structured_preserves_cheap_native_winners) {
    constexpr std::uint32_t extent = 65536U;
    std::vector<std::byte> input(extent, std::byte{19});
    for (std::size_t i = 0; i < extent; ++i) {
        input[i] = static_cast<std::byte>(19U + i % 3U);
    }
    flitzzip::ArchiveCodecOptions options{.block_size = extent, .compression_level = 5};
    const auto ordinary = flitzzip::encode_chunk_cpu(input, options);
    options.cpu_structured = true;
    const auto structured = flitzzip::encode_chunk_cpu(input, options);
    REQUIRE_EQ(ordinary.blocks.size(), 1U);
    REQUIRE_EQ(structured.blocks.size(), 1U);
    REQUIRE_EQ(structured.blocks.front().kind, flitzzip::BlockKind::Pattern);
    REQUIRE_EQ(structured.blocks.front().kind, ordinary.blocks.front().kind);
    REQUIRE_EQ(structured.payload, ordinary.payload);
    REQUIRE_EQ(flitzzip::minimum_archive_version_for_kind(structured.blocks.front().kind), 1U);
}

// Purpose: Cancel an actual structured archive before replacing an existing destination.
// Inputs: Numeric source, level-one structured policy and a callback rejecting complete-trial progress.
// Outputs: The prior destination bytes survive; the same request can subsequently create a verified archive.
TEST_CASE(flzip_cpu_structured_cancellation_preserves_destination) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-structured-cancel")};
    const auto source = cleanup.path / "numeric.bin";
    const auto archive = cleanup.path / "archive.flzip";
    constexpr std::uint32_t extent = 65536U;
    const auto data = numeric_source(extent);
    {
        std::ofstream file(source, std::ios::binary);
        file.write(reinterpret_cast<const char*>(data.data()), extent);
        REQUIRE_TRUE(file.good());
    }
    std::ofstream(archive, std::ios::binary) << "prior archive";
    const flitzzip::CompressOptions options{.gpu_required = false,
                                            .force_cpu = true,
                                            .chunk_size = extent,
                                            .block_size = extent,
                                            .worker_count = 1U,
                                            .max_inflight_chunks = 1U,
                                            .compression_level = 1,
                                            .compression_mode = flitzzip::NativeCompressionMode::CpuStructured,
                                            .verify_after_write = true};
    unsigned completed_callbacks = 0U;
    bool cancelled = false;
    try {
        (void)flitzzip::compress_flzip({source}, archive, options, [&](const auto& progress) {
            if (progress.processed_bytes == extent && ++completed_callbacks == 3U) {
                throw flitzzip::ArchiveError("structured test cancellation");
            }
        });
    } catch (const flitzzip::ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "structured test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    {
        std::ifstream saved(archive, std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(saved), {}), "prior archive");
    }
    REQUIRE_TRUE(flitzzip::compress_flzip({source}, archive, options).output_bytes < extent);
    REQUIRE_EQ(read_test_archive_index(archive).version, 12U);
}

// Purpose: Check additional structured worker admission and observed retained codec storage.
// Inputs: Positive native block extents, standard and structured workspace admission, and a real numeric encode.
// Outputs: Structured memory is additive, the observed retained owner fits, and short-only work remains unchanged.
TEST_CASE(flzip_cpu_structured_workspace_additive_admission) {
    for (const auto bytes : {4096U, 65536U, 1048576U, 8388608U}) {
        flitzzip::ArchiveCodecOptions options{.block_size = bytes, .compression_level = 5};
        const auto standard = flitzzip::cpu_encode_workspace_estimate(bytes, options, 1U);
        options.cpu_structured = true;
        const auto structured = flitzzip::cpu_encode_workspace_estimate(bytes, options, 1U);
        const auto extra = flitzzip::structured::estimate_encode_workspace(bytes, 5);
        REQUIRE_EQ(structured.per_worker_bytes, standard.per_worker_bytes + extra);
        REQUIRE_EQ(structured.per_window_bytes, standard.per_window_bytes);
        REQUIRE_EQ(flitzzip::cpu_encode_workspace_estimate(127U, options, 1U).per_worker_bytes,
                   flitzzip::cpu_encode_workspace_estimate(127U, {.block_size = bytes}, 1U).per_worker_bytes);
        if (bytes <= 1048576U) {
            flitzzip::structured::StructuredCodecWorkspace owner(bytes, 5);
            flitzzip::structured::Counters counters;
            const auto data = numeric_source(bytes);
            const auto candidate =
                owner.select_compact_payload(data, flitzzip::structured::Policy::PortfolioAdaptive, bytes, counters);
            REQUIRE_TRUE(candidate.has_value());
            REQUIRE_TRUE(owner.workspace_bytes() + owner.scratch_bytes() + candidate->capacity() < extra);
        }
    }
}

}  // namespace

#include "core/archive.hpp"
#include "core/archive_blocks.hpp"
#include "core/checksum.hpp"
#include "core/ppmd_block.hpp"
#include "core/lzma2_codec.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <utility>
#include <iterator>

namespace {

using namespace flitzzip_test;

// Purpose: Generate a fixed character stream with order-two conditional structure but no exact short motif.
// Inputs: Bounded extent, deterministic unsigned PRNG and transition rule.
// Outputs: Printable original bytes; the corresponding pinned independent SDK frame is known.
std::vector<std::byte> conditional_source(std::size_t extent) {
    std::vector<std::byte> source(extent);
    std::uint32_t state = 0x61e2ff39U;
    unsigned previous = 3U;
    unsigned current = 11U;
    for (auto& byte : source) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        const auto next = (previous * 31U + current * 17U + (state & 3U) * 5U) % 26U;
        byte = static_cast<std::byte>('a' + next);
        previous = current;
        current = next;
    }
    return source;
}

// Purpose: Exercise complete range output, strict ties, sampling and exact source recovery.
// Inputs: Printable conditional fixture and a binary control derived by setting its high bit.
// Outputs: Exact admitted order-prefixed payload, no tie replacement, and no model trial for the control.
TEST_CASE(flzip_cpu_ppmd_exact_payload_and_strict_ties) {
    auto source = conditional_source(512U * 1024U);
    const auto candidate = flitzzip::select_native_ppmd_payload(source, source.size());
    REQUIRE_TRUE(candidate.has_value());
    REQUIRE_EQ(candidate->size(), 145862U);
    REQUIRE_EQ(candidate->front(), std::byte{6});
    REQUIRE_TRUE(!flitzzip::select_native_ppmd_payload(source, candidate->size()).has_value());
    REQUIRE_TRUE(!flitzzip::select_native_ppmd_payload(source, flitzzip::kNativePpmdMinPayloadBytes).has_value());
    std::vector<std::byte> restored(source.size());
    flitzzip::restore_native_ppmd_payload(*candidate, restored);
    REQUIRE_EQ(restored, source);
    for (auto& byte : source) {
        byte |= std::byte{0x80};
    }
    REQUIRE_TRUE(!flitzzip::select_native_ppmd_payload(source, source.size()).has_value());
}

// Purpose: Verify ordered PPMd research retains exact exhaustive selection and strict incumbent ties.
// Inputs: Fixed printable source whose existing native winner is order six, descending exhaustive and high-only trials.
// Outputs: Byte-identical exhaustive payload, no external tie replacement, and exact high-only readback if profitable.
TEST_CASE(flzip_cpu_ppmd_explicit_trial_orders) {
    const auto source = conditional_source(512U * 1024U);
    const auto prior = flitzzip::select_native_ppmd_payload(source, source.size());
    REQUIRE_TRUE(prior.has_value());
    constexpr std::array<unsigned, 4> descending{12U, 10U, 8U, 6U};
    const auto reordered = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), descending);
    REQUIRE_TRUE(reordered.has_value());
    REQUIRE_EQ(*reordered, *prior);
    REQUIRE_TRUE(!flitzzip::select_native_ppmd_payload_with_orders(source, prior->size(), descending).has_value());
    constexpr std::array<unsigned, 1> high{12U};
    const auto subset = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), high);
    if (subset) {
        REQUIRE_TRUE(subset->size() >= prior->size());
        std::vector<std::byte> restored(source.size());
        flitzzip::restore_native_ppmd_payload(*subset, restored);
        REQUIRE_EQ(restored, source);
    }
}

// Purpose: Confirm that a later lower-order trial may replace an equal internal result, but not the external ceiling.
// Inputs: A constant printable block and two admitted single-order trial sequences.
// Outputs: Equal actual candidate extents, lowest-order selection in either execution order, and strict external tie.
TEST_CASE(flzip_cpu_ppmd_order_tie_is_independent_of_execution_order) {
    const std::vector<std::byte> source(flitzzip::kMinArchiveBlockBytes, std::byte{'a'});
    constexpr std::array<unsigned, 1> low{6U};
    constexpr std::array<unsigned, 1> high{12U};
    constexpr std::array<unsigned, 2> ascending{6U, 12U};
    constexpr std::array<unsigned, 2> descending{12U, 6U};
    const auto a = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), low);
    const auto b = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), high);
    REQUIRE_TRUE(a.has_value());
    REQUIRE_TRUE(b.has_value());
    REQUIRE_EQ(a->size(), b->size());
    const auto forward = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), ascending);
    const auto reverse = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), descending);
    REQUIRE_EQ(forward, a);
    REQUIRE_EQ(reverse, a);
    REQUIRE_TRUE(!flitzzip::select_native_ppmd_payload_with_orders(source, a->size(), descending).has_value());
}

// Purpose: Exercise cooperative cancellation at the bounded source chunk boundary.
// Inputs: Fixed printable source and a callback throwing at its second invocation.
// Outputs: Original exception is returned and a subsequent complete candidate restores exactly.
TEST_CASE(flzip_cpu_ppmd_progress_cancellation) {
    const auto source = conditional_source(512U * 1024U);
    unsigned calls = 0U;
    const flitzzip::ProgressCheckpoint checkpoint = [&] {
        if (++calls == 2U) {
            throw flitzzip::ArchiveError("PPMd test cancellation");
        }
    };
    bool cancelled = false;
    try {
        (void)flitzzip::select_native_ppmd_payload(source, source.size(), &checkpoint);
    } catch (const flitzzip::ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "PPMd test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(calls, 2U);
    const auto candidate = flitzzip::select_native_ppmd_payload(source, source.size());
    REQUIRE_TRUE(candidate.has_value());
    std::vector<std::byte> restored(source.size());
    flitzzip::restore_native_ppmd_payload(*candidate, restored);
    REQUIRE_EQ(restored, source);
}

// Purpose: Cover cancellation before input, after the last first-trial window,
// and at the first next trial, followed by new exact frames and failed reads.
// Inputs: The fixed independent order-six fixture and three actual checkpoints.
// Outputs: Original cancellation, exact incumbent bytes after every abort,
// a refused truncated frame, and two separate exact decoder recoveries.
TEST_CASE(flzip_cpu_ppmd_stream_binding_rundown) {
    const auto source = conditional_source(512U * 1024U);
    const auto expected = flitzzip::select_native_ppmd_payload(source, source.size());
    REQUIRE_TRUE(expected.has_value());
    REQUIRE_EQ(expected->size(), 145862U);
    REQUIRE_EQ(expected->front(), std::byte{6});
    constexpr std::array<unsigned, 4> orders{6U, 8U, 10U, 12U};
    for (const auto cut : {1U, 8U, 9U}) {
        unsigned calls = 0U;
        const flitzzip::ProgressCheckpoint stop = [&] {
            if (++calls == cut) {
                throw flitzzip::ArchiveError("PPMd stream binding cancellation");
            }
        };
        bool cancelled = false;
        try {
            (void)flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), orders, &stop);
        } catch (const flitzzip::ArchiveError& error) {
            cancelled = std::string_view(error.what()) == "PPMd stream binding cancellation";
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(calls, cut);
        const auto actual = flitzzip::select_native_ppmd_payload_with_orders(source, source.size(), orders);
        REQUIRE_EQ(actual, expected);
        std::vector<std::byte> output(source.size());
        flitzzip::restore_native_ppmd_payload(*actual, output);
        REQUIRE_EQ(output, source);
    }
    auto truncated = *expected;
    truncated.pop_back();
    std::vector<std::byte> output(source.size());
    std::size_t refused = 0U;
    for (unsigned attempt = 0U; attempt < 2U; ++attempt) {
        try {
            flitzzip::restore_native_ppmd_payload(truncated, output);
        } catch (const flitzzip::ArchiveError&) {
            ++refused;
        }
        flitzzip::restore_native_ppmd_payload(*expected, output);
        REQUIRE_EQ(output, source);
    }
    REQUIRE_EQ(refused, 2U);
}

// Purpose: Preserve deterministic model tiers and sequential transient workspace admission across exact boundaries.
// Inputs: Eligible extents and the same previous portfolio with or without the PPMd candidate.
// Outputs: Source-sized model bound, no extra encode admission for sequential models and unchanged tails.
TEST_CASE(flzip_cpu_ppmd_workspace_admission) {
    constexpr std::uint32_t mib = 1024U * 1024U;
    for (const auto [extent, model] :
         {std::pair{4096U, 4U * mib}, std::pair{mib / 2U, 4U * mib}, std::pair{mib / 2U + 1U, 16U * mib},
          std::pair{2U * mib, 16U * mib}, std::pair{2U * mib + 1U, 64U * mib}, std::pair{8U * mib, 64U * mib}}) {
        REQUIRE_EQ(flitzzip::native_ppmd_model_bytes(extent), model);
        REQUIRE_EQ(flitzzip::estimate_native_ppmd_decode_workspace(extent), model + mib);
        flitzzip::ArchiveCodecOptions options{.block_size = extent,
                                              .compression_level = 9,
                                              .cpu_maximum = true,
                                              .cpu_structured = true,
                                              .cpu_lzma2 = true};
        const auto prior = flitzzip::cpu_encode_workspace_estimate(extent, options, 1U);
        const auto tail = flitzzip::cpu_encode_workspace_estimate(127U, options, 1U);
        options.cpu_ppmd = true;
        const auto current = flitzzip::cpu_encode_workspace_estimate(extent, options, 1U);
        REQUIRE_EQ(flitzzip::estimate_native_ppmd_encode_workspace(extent), model + mib + 2ULL * extent);
        REQUIRE_TRUE(flitzzip::estimate_native_ppmd_encode_workspace(extent) <=
                     flitzzip::estimate_native_lzma2_encode_workspace(extent));
        REQUIRE_EQ(current.per_worker_bytes, prior.per_worker_bytes);
        REQUIRE_EQ(current.per_window_bytes, prior.per_window_bytes);
        REQUIRE_EQ(flitzzip::cpu_encode_workspace_estimate(127U, options, 1U).per_worker_bytes, tail.per_worker_bytes);
    }
}

// Purpose: Verify real density-profile publication, repeated kind-sixteen frames and exact combined CRC.
// Inputs: Two complete identical conditional blocks, then fill and short raw tail, with one/two CPU workers.
// Outputs: Strict prior-size improvement, version fourteen, exact checksum, selected and complete restoration.
TEST_CASE(flzip_cpu_ppmd_native_density_roundtrip) {
    constexpr std::uint32_t block_bytes = 512U * 1024U;
    const auto base = conditional_source(block_bytes);
    auto source = base;
    source.insert(source.end(), base.begin(), base.end());
    source.insert(source.end(), block_bytes, std::byte{'Q'});
    source.insert(source.end(), {std::byte{17}, std::byte{0}, std::byte{23}});
    flitzzip::ArchiveCodecOptions codec{.block_size = block_bytes,
                                        .worker_count = 1U,
                                        .compression_level = 9,
                                        .cpu_maximum = true,
                                        .cpu_structured = true,
                                        .cpu_lzma2 = true};
    const auto prior = flitzzip::encode_chunk_cpu(source, codec);
    codec.cpu_ppmd = true;
    const auto current = flitzzip::encode_chunk_cpu(source, codec);
    REQUIRE_EQ(current.blocks.size(), 4U);
    REQUIRE_EQ(current.blocks[0].kind, flitzzip::BlockKind::CpuPpmd);
    REQUIRE_EQ(current.blocks[1].kind, current.blocks[0].kind);
    REQUIRE_EQ(current.blocks[0].encoded_len, current.blocks[1].encoded_len);
    REQUIRE_EQ(current.blocks[2].kind, flitzzip::BlockKind::Fill);
    REQUIRE_EQ(current.blocks[3].kind, flitzzip::BlockKind::Raw);
    REQUIRE_TRUE(current.payload.size() < prior.payload.size());
    for (const auto workers : {1U, 2U}) {
        codec.worker_count = workers;
        const auto crc = flitzzip::crc_ordinary_cpu_chunk(current.payload, current.blocks, source.size(), codec);
        REQUIRE_TRUE(crc.has_value());
        REQUIRE_EQ(*crc, flitzzip::crc32(source));
        std::vector<std::byte> restored(source.size());
        flitzzip::decode_chunk_cpu(current.payload, current.blocks, restored, codec);
        REQUIRE_EQ(restored, source);
        std::ranges::fill(std::span(restored).first(2U * block_bytes), std::byte{0});
        flitzzip::decode_cpu_only_blocks_cpu(current.payload, current.blocks, restored, codec);
        REQUIRE_EQ(restored, source);
    }
    ScopedTestDirectory cleanup{test_temp_dir("flzip-ppmd-portfolio")};
    const auto input = cleanup.path / "conditional.bin";
    const std::string content(reinterpret_cast<const char*>(source.data()), source.size());
    {
        std::ofstream file(input, std::ios::binary);
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
        REQUIRE_TRUE(file.good());
    }
    const auto archive = cleanup.path / "archive.flzip";
    const flitzzip::CompressOptions options{.gpu_required = false,
                                            .force_cpu = true,
                                            .chunk_size = 4U * block_bytes,
                                            .block_size = block_bytes,
                                            .worker_count = 1U,
                                            .max_inflight_chunks = 1U,
                                            .compression_level = 9,
                                            .compression_mode = flitzzip::NativeCompressionMode::CpuDensity,
                                            .verify_after_write = true};
    (void)flitzzip::compress_flzip({input}, archive, options);
    const auto index = read_test_archive_index(archive);
    REQUIRE_EQ(index.version, 14U);
    REQUIRE_EQ(index.entries.front().blocks.front().kind, flitzzip::BlockKind::CpuPpmd);
    const flitzzip::ExtractOptions extraction{.gpu_required = false,
                                              .force_cpu = true,
                                              .chunk_size = 4U * block_bytes,
                                              .block_size = block_bytes,
                                              .worker_count = 2U,
                                              .max_inflight_chunks = 1U};
    REQUIRE_EQ(flitzzip::verify_flzip(archive, extraction).entries, 1U);
    for (const bool single : {false, true}) {
        const auto destination = cleanup.path / (single ? "selected" : "full");
        if (single) {
            (void)flitzzip::extract_flzip_member(archive, destination, "conditional.bin", extraction);
        } else {
            (void)flitzzip::extract_flzip(archive, destination, extraction);
        }
        std::ifstream restored(destination / "conditional.bin", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), {}), content);
    }
}

}  // namespace

#include "core/archive.hpp"
#include "core/archive_blocks.hpp"
#include "core/checksum.hpp"
#include "core/lzma2_codec.hpp"
#include "core/result.hpp"
#include "test_flzip_helpers.hpp"
#include "test_util.hpp"

#include <array>
#include <fstream>
#include <iterator>
#include <string_view>

namespace {

using namespace flitzzip_test;

// Purpose: Construct an exact nonperiodic prose fixture with a recurring vocabulary.
// Inputs: None; a fixed portable unsigned PRNG sequence.
// Outputs: Original bytes for independently framed ordinary-codec comparison.
std::string prose_fixture() {
    constexpr std::array<std::string_view, 16> words{
        "archive", "independent", "restore", "storage", "portable", "compression", "record", "stream",
        "source",  "byte",        "buffer",  "policy",  "window",   "context",     "memory", "exact"};
    std::string result;
    std::uint32_t state = 0x61e2ff39U;
    for (unsigned row = 0; row < 4096U; ++row) {
        result += "The ";
        for (unsigned word = 0; word < 7U; ++word) {
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            result += words[state % words.size()];
            result += ' ';
        }
        result += "is retained in the ordered archive.\n";
    }
    return result;
}

// Purpose: Exercise real SDK frame selection and exact native decoding without a full archive.
// Inputs: Original prose bytes and the exact winning payload size from the first trial.
// Outputs: Exact source readback, no replacement on an equal previous size, and strict no-expansion.
TEST_CASE(flzip_cpu_lzma2_exact_payload_and_strict_ties) {
    const auto text = prose_fixture();
    const auto source = std::as_bytes(std::span(text));
    const auto candidate = flitzzip::select_native_lzma2_payload(source, source.size());
    REQUIRE_TRUE(candidate.has_value());
    REQUIRE_TRUE(candidate->size() < source.size());
    REQUIRE_TRUE(!flitzzip::select_native_lzma2_payload(source, candidate->size()).has_value());
    REQUIRE_TRUE(!flitzzip::select_native_lzma2_payload(source, 2U).has_value());
    std::vector<std::byte> restored(source.size());
    flitzzip::restore_native_lzma2_payload(*candidate, restored);
    REQUIRE_TRUE(std::ranges::equal(source, restored));
}

// Purpose: Check cooperative cancellation traverses the C SDK boundary without changing the original exception.
// Inputs: Stable prose source and a callback that throws from the first SDK progress boundary.
// Outputs: The original exception is propagated; a subsequent fresh encode restores the source.
TEST_CASE(flzip_cpu_lzma2_progress_cancellation) {
    const auto text = prose_fixture();
    const auto source = std::as_bytes(std::span(text));
    unsigned calls = 0U;
    const flitzzip::ProgressCheckpoint checkpoint = [&] {
        if (++calls == 2U) {
            throw flitzzip::ArchiveError("LZMA2 test cancellation");
        }
    };
    bool cancelled = false;
    try {
        (void)flitzzip::select_native_lzma2_payload(source, source.size(), &checkpoint);
    } catch (const flitzzip::ArchiveError& error) {
        cancelled = std::string_view(error.what()) == "LZMA2 test cancellation";
    }
    REQUIRE_TRUE(cancelled);
    REQUIRE_EQ(calls, 2U);
    const auto candidate = flitzzip::select_native_lzma2_payload(source, source.size());
    REQUIRE_TRUE(candidate.has_value());
    std::vector<std::byte> restored(source.size());
    flitzzip::restore_native_lzma2_payload(*candidate, restored);
    REQUIRE_TRUE(std::ranges::equal(source, restored));
}

// Purpose: Confirm LZMA2 storage is admitted in addition to retained ordinary/structured workspaces.
// Inputs: Valid block extents and the same maximum/structured configuration with and without LZMA2.
// Outputs: Exact additive allowance without altering short-tail admission.
TEST_CASE(flzip_cpu_lzma2_additive_workspace_admission) {
    for (const auto extent : {4096U, 65536U, 1048576U, 8388608U}) {
        flitzzip::ArchiveCodecOptions options{
            .block_size = extent, .compression_level = 9, .cpu_maximum = true, .cpu_structured = true};
        const auto previous = flitzzip::cpu_encode_workspace_estimate(extent, options, 1U);
        const auto previous_tail = flitzzip::cpu_encode_workspace_estimate(127U, options, 1U);
        options.cpu_lzma2 = true;
        const auto portfolio = flitzzip::cpu_encode_workspace_estimate(extent, options, 1U);
        REQUIRE_EQ(portfolio.per_worker_bytes,
                   previous.per_worker_bytes + flitzzip::estimate_native_lzma2_encode_workspace(extent));
        REQUIRE_EQ(portfolio.per_window_bytes, previous.per_window_bytes);
        REQUIRE_EQ(flitzzip::cpu_encode_workspace_estimate(127U, options, 1U).per_worker_bytes,
                   previous_tail.per_worker_bytes);
    }
}

// Purpose: Exercise actual version-thirteen portfolio publication and independent member recovery.
// Inputs: General prose fixture and exact previous native maximum/structured profile.
// Outputs: Smaller native archive, kind fifteen, exact CRC verification and complete/selected restoration.
TEST_CASE(flzip_cpu_lzma2_portfolio_archive_roundtrip) {
    ScopedTestDirectory cleanup{test_temp_dir("flzip-cpu-lzma2")};
    const auto source = cleanup.path / "prose.txt";
    const auto text = prose_fixture();
    {
        std::ofstream file(source, std::ios::binary);
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        REQUIRE_TRUE(file.good());
    }
    constexpr std::uint32_t block_bytes = 512U * 1024U;
    flitzzip::CompressOptions options{.gpu_required = false,
                                      .force_cpu = true,
                                      .chunk_size = block_bytes,
                                      .block_size = block_bytes,
                                      .worker_count = 1U,
                                      .max_inflight_chunks = 1U,
                                      .compression_level = 9,
                                      .compression_mode = flitzzip::NativeCompressionMode::CpuStructuredMaximum,
                                      .verify_after_write = true};
    const auto previous = cleanup.path / "previous.flzip";
    const auto prior = flitzzip::compress_flzip({source}, previous, options);
    options.compression_mode = flitzzip::NativeCompressionMode::CpuPortfolio;
    const auto archive = cleanup.path / "portfolio.flzip";
    const auto current = flitzzip::compress_flzip({source}, archive, options);
    REQUIRE_TRUE(!current.gpu_used);
    REQUIRE_TRUE(current.output_bytes < prior.output_bytes);
    const auto index = read_test_archive_index(archive);
    REQUIRE_EQ(index.version, 13U);
    REQUIRE_EQ(index.entries.front().blocks.front().kind, flitzzip::BlockKind::CpuLzma2);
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
            (void)flitzzip::extract_flzip_member(archive, destination, "prose.txt", extraction);
        } else {
            (void)flitzzip::extract_flzip(archive, destination, extraction);
        }
        std::ifstream restored(destination / "prose.txt", std::ios::binary);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), {}), text);
    }
}

// Purpose: Exercise direct block CRCs and complete restoration of repeated mixed CPU frames.
// Inputs: Two alternating independently compressed 512 KiB blocks, fill and a short raw tail.
// Outputs: Exact combined CRC, complete recovery and CPU-only recovery within disjoint worker ranges.
TEST_CASE(flzip_cpu_lzma2_repeated_mixed_frame_crc) {
    constexpr std::uint32_t block_bytes = 512U * 1024U;
    const auto prose = prose_fixture();
    const std::string first = prose + prose.substr(0U, block_bytes - prose.size());
    REQUIRE_EQ(first.size(), block_bytes);
    std::string pair = first;
    for (std::uint32_t i = 0; i < block_bytes / 4U; ++i) {
        const auto word = i * 101U + (i / 97U) * 19U;
        for (unsigned lane = 0; lane < 4U; ++lane) {
            pair += static_cast<char>(word >> (lane * 8U));
        }
    }
    std::string contents = pair + pair + pair + pair;
    contents.append(block_bytes, 'Q');
    contents.append("\x11\0\x17", 3U);
    const auto input = std::as_bytes(std::span(contents));
    flitzzip::ArchiveCodecOptions options{.block_size = block_bytes,
                                          .worker_count = 1U,
                                          .compression_level = 9,
                                          .cpu_maximum = true,
                                          .cpu_structured = true,
                                          .cpu_lzma2 = true};
    const auto encoded = flitzzip::encode_chunk_cpu(input, options);
    REQUIRE_EQ(encoded.blocks.size(), 10U);
    for (std::size_t i = 0; i < 8U; ++i) {
        const auto& block = encoded.blocks[i];
        const auto& reference = encoded.blocks[i % 2U];
        REQUIRE_EQ(block.kind, i % 2U == 0U ? flitzzip::BlockKind::CpuLzma2 : flitzzip::BlockKind::CpuStructured);
        REQUIRE_EQ(block.encoded_len, reference.encoded_len);
        REQUIRE_TRUE(
            std::ranges::equal(std::span(encoded.payload).subspan(block.encoded_offset, block.encoded_len),
                               std::span(encoded.payload).subspan(reference.encoded_offset, reference.encoded_len)));
    }
    REQUIRE_EQ(encoded.blocks[8].kind, flitzzip::BlockKind::Fill);
    REQUIRE_EQ(encoded.blocks[9].kind, flitzzip::BlockKind::Raw);
    for (const auto workers : {1U, 2U, 4U}) {
        options.worker_count = workers;
        const auto crc = flitzzip::crc_ordinary_cpu_chunk(encoded.payload, encoded.blocks, input.size(), options);
        REQUIRE_TRUE(crc.has_value());
        REQUIRE_EQ(*crc, flitzzip::crc32(input));
        std::vector<std::byte> output(input.size());
        flitzzip::decode_chunk_cpu(encoded.payload, encoded.blocks, output, options);
        REQUIRE_TRUE(std::ranges::equal(output, input));
        std::ranges::fill(std::span(output).first(8U * block_bytes), std::byte{0});
        flitzzip::decode_cpu_only_blocks_cpu(encoded.payload, encoded.blocks, output, options);
        REQUIRE_TRUE(std::ranges::equal(output, input));
    }
}

// Purpose: Combine independent general, numeric, fill and short-tail blocks in one native member.
// Inputs: Bounded recurring prose and an exact integer series, with a duplicate filename.
// Outputs: A version-thirteen archive keeps both CPU methods, reuses the exact file, and restores the selected bytes.
TEST_CASE(flzip_cpu_lzma2_mixed_structured_deduplication) {
    constexpr std::uint32_t block_bytes = 512U * 1024U;
    const auto prose = prose_fixture();
    std::string contents = prose + prose.substr(0U, block_bytes - prose.size());
    REQUIRE_EQ(contents.size(), block_bytes);
    for (std::uint32_t i = 0; i < block_bytes / 4U; ++i) {
        const auto word = i * 101U + (i / 97U) * 19U;
        for (unsigned lane = 0; lane < 4U; ++lane) {
            contents += static_cast<char>(word >> (lane * 8U));
        }
    }
    contents.append(block_bytes, 'Q');
    contents.push_back(char{17});
    contents.push_back(char{0});
    contents.push_back(char{23});
    ScopedTestDirectory cleanup{test_temp_dir("flzip-lzma2-mixed")};
    const auto source = cleanup.path / "files";
    std::filesystem::create_directories(source);
    for (const auto* name : {"first.bin", "repeat.bin"}) {
        std::ofstream file(source / name, std::ios::binary);
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        REQUIRE_TRUE(file.good());
    }
    const auto archive = cleanup.path / "mixed.flzip";
    const flitzzip::CompressOptions options{.gpu_required = false,
                                            .force_cpu = true,
                                            .chunk_size = 4U * block_bytes,
                                            .block_size = block_bytes,
                                            .worker_count = 2U,
                                            .max_inflight_chunks = 1U,
                                            .compression_level = 9,
                                            .compression_mode = flitzzip::NativeCompressionMode::CpuPortfolio,
                                            .verify_after_write = true,
                                            .deduplicate = true};
    (void)flitzzip::compress_flzip({source}, archive, options);
    const auto index = read_test_archive_index(archive);
    REQUIRE_EQ(index.version, 13U);
    REQUIRE_EQ(index.entries.size(), 3U);
    const auto& first = index.entries[1];
    REQUIRE_EQ(first.blocks.size(), 4U);
    REQUIRE_EQ(first.blocks[0].kind, flitzzip::BlockKind::CpuLzma2);
    REQUIRE_EQ(first.blocks[1].kind, flitzzip::BlockKind::CpuStructured);
    REQUIRE_EQ(first.blocks[2].kind, flitzzip::BlockKind::Fill);
    REQUIRE_EQ(first.blocks[3].kind, flitzzip::BlockKind::Raw);
    REQUIRE_EQ(first.payload_offset, index.entries[2].payload_offset);
    const auto destination = cleanup.path / "selected";
    const flitzzip::ExtractOptions extraction{.gpu_required = false,
                                              .force_cpu = true,
                                              .chunk_size = 4U * block_bytes,
                                              .block_size = block_bytes,
                                              .worker_count = 2U,
                                              .max_inflight_chunks = 1U};
    REQUIRE_EQ(flitzzip::verify_flzip(archive, extraction).entries, 3U);
    (void)flitzzip::extract_flzip_member(archive, destination, "files/repeat.bin", extraction);
    REQUIRE_EQ(count_regular_files(destination), 1U);
    std::ifstream restored(destination / "files" / "repeat.bin", std::ios::binary);
    REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(restored), {}), contents);
}

}  // namespace

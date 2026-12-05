#include "test_util.hpp"

#include "core/checksum.hpp"
#include "core/defender_scan.hpp"
#include "core/integrity.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "core/trusted_runtime.hpp"
#include "gpu/gpu_codec.hpp"

#include "7zCrc.h"

#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "miniz.h"

#include <array>
#include <barrier>
#include <cstddef>
#include <fstream>
#include <future>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

namespace {

// Purpose: Provide an independent bitwise IEEE CRC oracle without production or SDK lookup tables.
// Inputs: Readable bytes and a finalized incremental seed; neither is retained or modified.
// Outputs: Returns the finalized polynomial-0xEDB88320 checksum, including unchanged empty seeds.
std::uint32_t bitwise_crc32(std::span<const std::byte> bytes, std::uint32_t seed) {
    auto state = seed ^ 0xFFFFFFFFU;
    for (const auto byte : bytes) {
        state ^= static_cast<std::uint8_t>(byte);
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            state = (state >> 1U) ^ ((0U - (state & 1U)) & 0xEDB88320U);
        }
    }
    return state ^ 0xFFFFFFFFU;
}

}  // namespace

// Purpose: Verify shared checksums and direct SDK callers publish the same tables under concurrent first use.
// Inputs: Eight synchronized workers hashing the standard check string through shared, SDK, and Miniz paths.
// Outputs: Requires exact checksums in a fresh filtered process and idempotent SDK initialization.
TEST_CASE(crc32_parallel_first_use_matches_known_digest) {
    constexpr std::string_view input = "123456789";
    std::barrier ready(8);
    std::array<std::future<std::uint32_t>, 8> workers;
    for (std::size_t index = 0U; index < workers.size(); ++index) {
        workers[index] = std::async(std::launch::async, [&ready, input, index] {
            ready.arrive_and_wait();
            if (index % 3U == 1U) {
                flitzzip::initialize_crc32_backend();
                return static_cast<std::uint32_t>(CrcCalc(input.data(), input.size()));
            }
            if (index % 3U == 2U) {
                return static_cast<std::uint32_t>(
                    mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(input.data()), input.size()));
            }
            return flitzzip::crc32(std::as_bytes(std::span(input.data(), input.size())));
        });
    }
    for (auto& worker : workers) {
        REQUIRE_EQ(worker.get(), 0xCBF43926U);
    }
}

// Purpose: Verify IEEE CRC seeds, unaligned input, table-word boundaries, and partial tails independently.
// Inputs: Deterministic nonperiodic bytes at sixteen alignments, thirty-four lengths, and four finalized seeds.
// Outputs: Requires both shared and Miniz CRCs to equal the bitwise oracle and preserve non-null empty seeds.
TEST_CASE(crc32_seeded_alignment_and_tail_oracle) {
    constexpr std::array<std::size_t, 34> lengths{
        0U,  1U,  2U,  3U,  4U,  7U,  8U,  9U,  11U, 12U,  13U,  15U,  16U,   17U,   23U,   24U,   25U,
        31U, 32U, 33U, 47U, 48U, 49U, 63U, 64U, 65U, 255U, 256U, 257U, 4095U, 4096U, 4097U, 8191U, 8193U,
    };
    constexpr std::array<std::uint32_t, 4> seeds{0U, 1U, 0x12345678U, 0xFFFFFFFFU};
    std::array<std::byte, 8193U + 15U> input{};
    std::uint32_t state = 0x75BA3210U;
    for (auto& byte : input) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<std::byte>(state & 255U);
    }
    for (const auto seed : seeds) {
        REQUIRE_EQ(flitzzip::crc32({}, seed), seed);
        for (std::size_t alignment = 0U; alignment < 16U; ++alignment) {
            for (const auto length : lengths) {
                const auto bytes = std::span(input).subspan(alignment, length);
                const auto expected = bitwise_crc32(bytes, seed);
                REQUIRE_EQ(flitzzip::crc32(bytes, seed), expected);
                REQUIRE_EQ(mz_crc32(seed, reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size()),
                           static_cast<mz_ulong>(expected));
            }
        }
    }
}

// Purpose: Verify arbitrary nonzero CRC seeds retain their meaning across fragmented streaming calls.
// Inputs: A fixed UTF-8 byte sequence, four seeds, and every possible ordered split including empty halves.
// Outputs: Requires shared and Miniz fragmented results to match the independent contiguous oracle.
TEST_CASE(crc32_seeded_fragmentation_matches_independent_oracle) {
    constexpr std::string_view input = "CRC streaming seeds must remain finalized across calls.";
    const auto bytes = std::as_bytes(std::span(input.data(), input.size()));
    for (const auto seed : {0U, 1U, 0x12345678U, 0xFFFFFFFFU}) {
        const auto expected = bitwise_crc32(bytes, seed);
        for (std::size_t split = 0U; split <= bytes.size(); ++split) {
            const auto first = flitzzip::crc32(bytes.first(split), seed);
            REQUIRE_EQ(flitzzip::crc32(bytes.subspan(split), first), expected);
            const auto miniz_first = mz_crc32(seed, reinterpret_cast<const unsigned char*>(bytes.data()), split);
            REQUIRE_EQ(mz_crc32(miniz_first, reinterpret_cast<const unsigned char*>(bytes.data() + split),
                                bytes.size() - split),
                       static_cast<mz_ulong>(expected));
        }
    }
}

// Purpose: Verify the external hook's documented null initialization and platform-width seed semantics.
// Inputs: Null initialization requests, a non-null empty range, and the widest mz_ulong finalized seed.
// Outputs: Requires null to reset to zero and non-null calls to retain only the low 32 seed bits.
TEST_CASE(crc32_miniz_null_initialization_and_seed_width) {
    constexpr unsigned char byte = 0xA5U;
    constexpr auto seed = std::numeric_limits<mz_ulong>::max();
    REQUIRE_EQ(mz_crc32(seed, nullptr, 0U), static_cast<mz_ulong>(MZ_CRC32_INIT));
    REQUIRE_EQ(mz_crc32(seed, nullptr, 1U), static_cast<mz_ulong>(MZ_CRC32_INIT));
    REQUIRE_EQ(mz_crc32(seed, &byte, 0U), static_cast<mz_ulong>(0xFFFFFFFFU));
    const auto expected = bitwise_crc32(std::as_bytes(std::span(&byte, 1U)), 0xFFFFFFFFU);
    REQUIRE_EQ(mz_crc32(seed, &byte, 1U), static_cast<mz_ulong>(expected));
}

// Purpose: Prove bounded parallel checksum composition matches an independent IEEE oracle and serial backend.
// Inputs: Unaligned irregular output, small/empty spans, zero/large worker requests, and real multi-task extents.
// Outputs: Requires exact CRC equality for every admitted split without changing serial or seeded CRC semantics.
TEST_CASE(crc32_parallel_output_matches_oracle_and_worker_bounds) {
    std::vector<std::byte> storage(32U * 1024U * 1024U + 37U);
    for (std::size_t index = 0; index < storage.size(); ++index) {
        storage[index] = static_cast<std::byte>((index * 31U + index / 997U) & 255U);
    }
    const auto bytes = std::span(storage).subspan(3U);
    const auto expected = bitwise_crc32(bytes, 0U);
    for (const auto workers : {0U, 1U, 2U, 3U, 8U, 64U, std::numeric_limits<std::uint32_t>::max()}) {
        REQUIRE_EQ(flitzzip::crc32_parallel(bytes, workers), expected);
    }
    for (const auto size : {0U, 1U, 1024U, 8U * 1024U * 1024U + 1U}) {
        REQUIRE_EQ(flitzzip::crc32_parallel(bytes.first(size), 64U), flitzzip::crc32(bytes.first(size)));
    }
}

// Purpose: Verify cooperative source and decoded HIP CRCs against an independent polynomial oracle.
// Inputs: Unaligned deterministic bytes at lane, segment, chunk-policy, and block tails; HIP absence skips this case.
// Outputs: Requires exact device CRCs and restored bytes without accepting CPU fallback or changing source storage.
TEST_CASE(gpu_crc32_cooperative_source_and_decode_boundaries) {
    if (!flitzzip::query_gpu_info().available) {
        return;
    }
    constexpr std::array<std::size_t, 25> lengths{
        0U,
        1U,
        2U,
        31U,
        32U,
        33U,
        127U,
        128U,
        129U,
        255U,
        256U,
        257U,
        8191U,
        8192U,
        8193U,
        32767U,
        32768U,
        32769U,
        65535U,
        65536U,
        65537U,
        8U * 1024U * 1024U - 1U,
        8U * 1024U * 1024U,
        8U * 1024U * 1024U + 1U,
        16U * 1024U * 1024U + 19U,
    };
    std::vector<std::byte> storage(lengths.back() + 3U);
    std::uint32_t state = 0xA569EB13U;
    for (auto& byte : storage) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<std::byte>(state & 255U);
    }
    for (const auto length : lengths) {
        const auto bytes = std::span(storage).subspan(3U, length);
        const auto expected = bitwise_crc32(bytes, 0U);
        flitzzip::GpuCodecOptions options;
        options.block_size = flitzzip::kMaxArchiveBlockBytes;
        options.compression_level = 1;
        options.telemetry = std::make_shared<flitzzip::GpuTelemetry>();
        const auto encoded = flitzzip::encode_chunk(bytes, options);
        REQUIRE_EQ(encoded.gpu_used, !bytes.empty());
        REQUIRE_TRUE(encoded.source_crc32_available);
        REQUIRE_EQ(encoded.source_crc32, expected);
        const auto checked = flitzzip::crc_decoded_chunk(encoded.payload, encoded.blocks, bytes.size(), options);
        REQUIRE_EQ(checked.gpu_used, !bytes.empty());
        REQUIRE_EQ(checked.crc32, expected);
        std::vector<std::byte> decoded(bytes.size());
        flitzzip::decode_chunk(encoded.payload, encoded.blocks, decoded, options);
        REQUIRE_TRUE(std::ranges::equal(decoded, bytes));
        const auto stats = flitzzip::snapshot_gpu_telemetry(*options.telemetry);
        REQUIRE_TRUE(bytes.empty() || stats.kernel_launches > 0U);
    }
}

// Purpose: Verify device-only CRC composition when simple decoded segments cross unequal block boundaries.
// Inputs: Independently constructed raw/fill/seven-byte-pattern blocks, including a large final segment tail.
// Outputs: Requires the bitwise oracle and corruption sensitivity without materializing through production decode.
TEST_CASE(gpu_crc32_cooperative_simple_decoded_block_boundaries) {
    if (!flitzzip::query_gpu_info().available) {
        return;
    }
    constexpr std::array<std::uint32_t, 9> lengths{
        1U, 31U, 255U, 257U, 8191U, 8193U, 32767U, 32769U, 8U * 1024U * 1024U + 3U,
    };
    constexpr std::array<std::byte, 7> motif{
        std::byte{13}, std::byte{0}, std::byte{254}, std::byte{91}, std::byte{1}, std::byte{137}, std::byte{73},
    };
    std::vector<flitzzip::BlockDescriptor> blocks;
    std::vector<std::byte> payload;
    std::vector<std::byte> decoded;
    for (std::size_t index = 0U; index < lengths.size(); ++index) {
        flitzzip::BlockDescriptor block;
        block.uncompressed_len = lengths[index];
        block.encoded_offset = payload.size();
        block.fill_value = static_cast<std::uint8_t>(index * 29U);
        block.kind = index % 3U == 0U   ? flitzzip::BlockKind::Raw
                     : index % 3U == 1U ? flitzzip::BlockKind::Fill
                                        : flitzzip::BlockKind::Pattern;
        if (block.kind == flitzzip::BlockKind::Pattern) {
            payload.insert(payload.end(), motif.begin(), motif.end());
            block.encoded_len = motif.size();
        }
        for (std::uint32_t pos = 0U; pos < lengths[index]; ++pos) {
            const auto byte = block.kind == flitzzip::BlockKind::Raw
                                  ? static_cast<std::byte>((pos * 73U + index) & 255U)
                              : block.kind == flitzzip::BlockKind::Fill ? static_cast<std::byte>(block.fill_value)
                                                                        : motif[pos % motif.size()];
            decoded.push_back(byte);
            if (block.kind == flitzzip::BlockKind::Raw) {
                payload.push_back(byte);
                ++block.encoded_len;
            }
        }
        blocks.push_back(block);
    }
    flitzzip::GpuCodecOptions options;
    options.block_size = flitzzip::kMaxArchiveBlockBytes;
    const auto expected = bitwise_crc32(decoded, 0U);
    const auto checked = flitzzip::crc_decoded_chunk(payload, blocks, decoded.size(), options);
    REQUIRE_TRUE(checked.gpu_used);
    REQUIRE_EQ(checked.crc32, expected);
    payload[0] ^= std::byte{1};
    const auto corrupted = flitzzip::crc_decoded_chunk(payload, blocks, decoded.size(), options);
    REQUIRE_TRUE(corrupted.gpu_used);
    REQUIRE_TRUE(corrupted.crc32 != expected);
}

// Purpose: Verify disabled integrity mode performs no hashing work.
// Inputs: A temporary sample file and `IntegrityMode::Disabled`.
// Outputs: Throws if hashing is attempted or a digest is emitted.
TEST_CASE(integrity_disabled_is_noop) {
    const auto root = test_temp_dir("integrity-disabled");
    const auto path = root / "sample.bin";
    {
        std::ofstream out(path, std::ios::binary);
        out << "abc";
    }

    const auto result = flitzzip::hash_file(path, flitzzip::IntegrityMode::Disabled);
    REQUIRE_TRUE(!result.attempted);
    REQUIRE_TRUE(result.hex_digest.empty());
}

// Purpose: Verify Windows CNG SHA-256 produces a known digest.
// Inputs: A temporary file containing `abc`.
// Outputs: Throws if the digest differs from the standard SHA-256 test vector.
TEST_CASE(integrity_sha256_matches_known_digest) {
    const auto root = test_temp_dir("integrity-sha256");
    const auto path = root / "sample.bin";
    {
        std::ofstream out(path, std::ios::binary);
        out << "abc";
    }

    const auto result = flitzzip::hash_file(path, flitzzip::IntegrityMode::Sha256);
    REQUIRE_TRUE(result.attempted);
    REQUIRE_EQ(result.algorithm, std::string("SHA-256"));
    REQUIRE_EQ(result.target, std::string("file"));
    REQUIRE_EQ(result.bytes_hashed, 3ULL);
    REQUIRE_EQ(result.files_hashed, 1ULL);
    REQUIRE_EQ(result.directories_hashed, 0ULL);
    constexpr std::array<std::string_view, 8> expected_parts{
        "ba7816bf", "8f01cfea", "414140de", "5dae2223", "b00361a3", "96177a9c", "b410ff61", "f20015ad",
    };
    std::string expected_digest;
    for (const auto part : expected_parts) {
        expected_digest += part;
    }
    REQUIRE_EQ(result.hex_digest, expected_digest);
}

// Purpose: Verify path hashing supports deterministic directory-tree digests.
// Inputs: A temporary directory with nested regular files.
// Outputs: Throws if ordering, counters, byte totals, or content sensitivity are wrong.
TEST_CASE(integrity_hash_path_directory_is_deterministic_and_content_sensitive) {
    const auto root = test_temp_dir("integrity-directory");
    const auto tree = root / "tree";
    const auto nested = tree / "nested";
    std::filesystem::create_directories(nested);
    {
        std::ofstream out(tree / "b.txt", std::ios::binary);
        out << "bravo";
    }
    {
        std::ofstream out(nested / "a.txt", std::ios::binary);
        out << "alpha";
    }

    const auto first = flitzzip::hash_path(tree, flitzzip::IntegrityMode::Sha256);
    const auto second = flitzzip::hash_path(tree, flitzzip::IntegrityMode::Sha256);
    REQUIRE_TRUE(first.attempted);
    REQUIRE_EQ(first.algorithm, std::string("SHA-256"));
    REQUIRE_EQ(first.target, std::string("directory"));
    REQUIRE_EQ(first.bytes_hashed, 10ULL);
    REQUIRE_EQ(first.files_hashed, 2ULL);
    REQUIRE_EQ(first.directories_hashed, 2ULL);
    REQUIRE_EQ(first.hex_digest, std::string("38b07a4b5bc321c43e31fc1392e6f1555a699f5788baa5e5d202b30e9525c5ed"));
    REQUIRE_EQ(first.hex_digest, second.hex_digest);
#ifdef _WIN32
    const auto extended = std::filesystem::path(flitzzip::windows_api_path(tree));
    const auto extended_result = flitzzip::hash_path(extended, flitzzip::IntegrityMode::Sha256);
    REQUIRE_EQ(extended_result.hex_digest, first.hex_digest);
    REQUIRE_EQ(extended_result.bytes_hashed, first.bytes_hashed);
    REQUIRE_EQ(extended_result.files_hashed, first.files_hashed);
    REQUIRE_EQ(extended_result.directories_hashed, first.directories_hashed);
#endif

    {
        std::ofstream out(nested / "a.txt", std::ios::binary | std::ios::trunc);
        out << "alpha!";
    }
    const auto changed = flitzzip::hash_path(tree, flitzzip::IntegrityMode::Sha256);
    REQUIRE_TRUE(first.hex_digest != changed.hex_digest);
    REQUIRE_EQ(changed.bytes_hashed, 11ULL);
}

// Purpose: Ensure a directory digest uses only the bytes read for each file.
// Inputs: One file spanning three read windows, an empty file, and a short file.
// Outputs: Requires the independent tree digest and exact byte and entry totals.
TEST_CASE(integrity_directory_read_buffer_preserves_partial_and_empty_files) {
    const auto tree = test_temp_dir("integrity-read-buffer");
    const std::string large(2U * 1024U * 1024U + 19U, 'A');
    {
        std::ofstream out(tree / "a-large.bin", std::ios::binary);
        out.write(large.data(), static_cast<std::streamsize>(large.size()));
    }
    {
        std::ofstream out(tree / "b-empty.txt", std::ios::binary);
    }
    {
        std::ofstream out(tree / "c-short.txt", std::ios::binary);
        out << "short!";
    }

    const auto result = flitzzip::hash_path(tree, flitzzip::IntegrityMode::Sha256);
    REQUIRE_EQ(result.hex_digest, std::string("54ce352476e3037b786f1e6f5ca9979aeb51fc6357bf6c62e56c5139713683e7"));
    REQUIRE_EQ(result.bytes_hashed, 2097177ULL);
    REQUIRE_EQ(result.files_hashed, 3ULL);
    REQUIRE_EQ(result.directories_hashed, 1ULL);
}

// Purpose: Verify enabled path hashing rejects absent targets.
// Inputs: A deliberately missing temporary path and `IntegrityMode::Sha256`.
// Outputs: Throws if the missing target is not rejected as an archive error.
TEST_CASE(integrity_hash_path_rejects_missing_target) {
    const auto root = test_temp_dir("integrity-missing-target");
    const auto missing = root / "missing";

    bool rejected = false;
    try {
        (void)flitzzip::hash_path(missing, flitzzip::IntegrityMode::Sha256);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify parallel chunk CRCs can be combined into the same value as a single pass.
// Inputs: A deterministic byte vector and several chunk split points.
// Outputs: Throws if `crc32_combine` differs from contiguous CRC-32.
TEST_CASE(crc32_combine_matches_single_pass_crc) {
    std::vector<std::byte> bytes;
    bytes.reserve(257 * 1024);
    for (std::size_t i = 0; i < 257 * 1024; ++i) {
        bytes.push_back(static_cast<std::byte>((i * 131U + 17U) & 0xFFU));
    }

    const auto expected = flitzzip::crc32(std::span<const std::byte>(bytes.data(), bytes.size()));
    const std::array<std::size_t, 6> splits{
        0U, 1U, 4096U, 65536U, bytes.size() - 1U, bytes.size(),
    };
    for (const std::size_t split : splits) {
        const auto first = flitzzip::crc32(std::span<const std::byte>(bytes.data(), split));
        const auto second = flitzzip::crc32(std::span<const std::byte>(bytes.data() + split, bytes.size() - split));
        const auto combined = flitzzip::crc32_combine(first, second, bytes.size() - split);
        REQUIRE_EQ(combined, expected);
    }
}

// Purpose: Compare repeated-motif CRC composition with an independent bytewise polynomial oracle.
// Inputs: Unequal motifs, seeded prefixes, zero/partial/full repetitions and non-power-of-two tails.
// Outputs: Exact CRC for every logical byte sequence without requiring repeated-run allocation in production.
TEST_CASE(crc32_pattern_append_matches_independent_oracle) {
    for (const auto period : {1U, 2U, 3U, 7U, 17U, 64U, 257U, 16384U}) {
        std::vector<std::byte> motif(period);
        for (std::size_t i = 0U; i < motif.size(); ++i) {
            motif[i] = static_cast<std::byte>((i * 37U + 19U) & 255U);
        }
        for (const auto count : {0U, 1U, period - 1U, period, period + 1U, period * 3U + 7U, 65537U}) {
            std::vector<std::byte> decoded(count);
            for (std::size_t i = 0U; i < decoded.size(); ++i) {
                decoded[i] = motif[i % motif.size()];
            }
            for (const auto seed : {0U, 0x12345678U}) {
                const auto expected = bitwise_crc32(decoded, seed);
                REQUIRE_EQ(flitzzip::crc32_append_pattern(seed, motif, count), expected);
                if (period == 1U) {
                    REQUIRE_EQ(flitzzip::crc32_append_fill(seed, static_cast<std::uint8_t>(motif.front()), count),
                               expected);
                }
            }
        }
    }
}

// Purpose: Verify every 64-bit length operator against independently built upstream zlib, including unsigned limits.
// Inputs: Finalized CRCs 0x12345678/0x9ABCDEF0 and zlib 1.3.2 golden results for 2^0 through 2^63 bytes.
// Outputs: Requires exact combination values under concurrent calls, mixed length bits, and preserved empty semantics.
TEST_CASE(crc32_combine_full_length_oracle) {
    // zlib v1.3.2, commit da607da739fa6047df13e66a2af6b8bec7c2a498, crc32_combine64.
    // Unsigned lengths beyond INT64_MAX use consecutive signed-range zero-state advances in the oracle.
    constexpr std::array<std::uint32_t, 64> expected{
        0xC47013A8U, 0xFF52CBFBU, 0x1495863EU, 0x20C70901U, 0xFC8B1A58U, 0xCC60D264U, 0xA147EF04U, 0xE68FBBADU,
        0x37290B0EU, 0x733B82FEU, 0x10F6610DU, 0x52DBA75AU, 0x43C8229EU, 0xF3A01BCBU, 0xA517912AU, 0xC88F5BC1U,
        0x82461466U, 0x4D44EE89U, 0xF82AFF67U, 0x911BB6A5U, 0x88971340U, 0xACE65EBAU, 0x88EF8BC5U, 0xD846B98AU,
        0xAEB797EFU, 0x90382D8BU, 0xAD669877U, 0x32F3B171U, 0xABDD0E0FU, 0x93A6F5CCU, 0x9E31CB6EU, 0x762718B7U,
        0xC47013A8U, 0xFF52CBFBU, 0x1495863EU, 0x20C70901U, 0xFC8B1A58U, 0xCC60D264U, 0xA147EF04U, 0xE68FBBADU,
        0x37290B0EU, 0x733B82FEU, 0x10F6610DU, 0x52DBA75AU, 0x43C8229EU, 0xF3A01BCBU, 0xA517912AU, 0xC88F5BC1U,
        0x82461466U, 0x4D44EE89U, 0xF82AFF67U, 0x911BB6A5U, 0x88971340U, 0xACE65EBAU, 0x88EF8BC5U, 0xD846B98AU,
        0xAEB797EFU, 0x90382D8BU, 0xAD669877U, 0x32F3B171U, 0xABDD0E0FU, 0x93A6F5CCU, 0x9E31CB6EU, 0x762718B7U,
    };
    std::array<std::future<void>, 4> workers;
    for (auto& worker : workers) {
        worker = std::async(std::launch::async, [&expected] {
            for (std::size_t bit = 0U; bit < expected.size(); ++bit) {
                REQUIRE_EQ(flitzzip::crc32_combine(0x12345678U, 0x9ABCDEF0U, std::uint64_t{1} << bit), expected[bit]);
            }
        });
    }
    for (auto& worker : workers) {
        worker.get();
    }
    REQUIRE_EQ(flitzzip::crc32_combine(0x12345678U, 0x9ABCDEF0U, 0x123456789ABCDEFULL), 0x8BB98EB9U);
    REQUIRE_EQ(flitzzip::crc32_combine(0x12345678U, 0x9ABCDEF0U, std::numeric_limits<std::uint64_t>::max()),
               0x88888888U);
    REQUIRE_EQ(flitzzip::crc32_combine(0x12345678U, 0x9ABCDEF0U, 0U), 0x12345678U);
    REQUIRE_EQ(flitzzip::crc32_combine(0U, 0x9ABCDEF0U, std::numeric_limits<std::uint64_t>::max()), 0x9ABCDEF0U);
}

// Purpose: Verify repeated cached CRC combinations against a direct checksum on uneven and short source segments.
// Inputs: Deterministic bytes partitioned at small, CRC-kernel, and partial-tail boundaries.
// Outputs: Requires the same finalized CRC for each chunking scheme and incremental bytewise hashing.
TEST_CASE(crc32_combine_repeated_segment_boundaries) {
    std::vector<std::byte> bytes(128U * 1024U + 123U);
    std::uint32_t seed = 0x76543210U;
    for (auto& byte : bytes) {
        seed ^= seed << 13U;
        seed ^= seed >> 17U;
        seed ^= seed << 5U;
        byte = static_cast<std::byte>(seed & 255U);
    }
    const auto expected = flitzzip::crc32(bytes);
    for (const std::size_t segment_bytes : {1U, 13U, 4096U, 8192U, 32768U, 65536U}) {
        std::uint32_t combined = 0U;
        std::uint32_t incremental = 0U;
        for (std::size_t offset = 0U; offset < bytes.size(); offset += segment_bytes) {
            const auto segment = std::span(bytes).subspan(offset, std::min(segment_bytes, bytes.size() - offset));
            combined = flitzzip::crc32_combine(combined, flitzzip::crc32(segment), segment.size());
            incremental = flitzzip::crc32(segment, incremental);
        }
        REQUIRE_EQ(combined, expected);
        REQUIRE_EQ(combined, incremental);
    }
}

// Purpose: Verify disabled Defender mode is a no-op.
// Inputs: A temporary sample file and `DefenderScanMode::Disabled`.
// Outputs: Throws if a Defender scan is reported as attempted.
TEST_CASE(defender_disabled_is_noop) {
    const auto root = test_temp_dir("defender-disabled");
    const auto path = root / "sample.bin";
    {
        std::ofstream out(path, std::ios::binary);
        out << "abc";
    }

    const auto result = flitzzip::scan_with_windows_defender(path, flitzzip::DefenderScanMode::Disabled);
    REQUIRE_TRUE(!result.attempted);
    REQUIRE_TRUE(!result.clean);
    REQUIRE_TRUE(!result.timed_out);
}

// Purpose: Verify enabled Defender scans validate the selected target before scanner discovery.
// Inputs: A deliberately missing temporary path and `DefenderScanMode::FullPath`.
// Outputs: Throws if the missing target is not rejected as an archive error.
TEST_CASE(defender_enabled_rejects_missing_target) {
    const auto root = test_temp_dir("defender-missing-target");
    const auto missing = root / "missing.bin";

    bool rejected = false;
    try {
        (void)flitzzip::scan_with_windows_defender(missing, flitzzip::DefenderScanMode::FullPath);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify opt-in Defender policy accepts only a positive clean zero-exit result.
// Inputs: Synthetic clean, unavailable, timeout, and detected scan states.
// Outputs: Throws if any ambiguous or failed state passes the fail-closed predicate.
TEST_CASE(defender_policy_is_fail_closed) {
    REQUIRE_TRUE(flitzzip::defender_scan_passed(
        flitzzip::DefenderScanResult{.attempted = true, .clean = true, .timed_out = false, .exit_code = 0}));
    REQUIRE_TRUE(!flitzzip::defender_scan_passed(
        flitzzip::DefenderScanResult{.attempted = false, .clean = false, .timed_out = false, .exit_code = -1}));
    REQUIRE_TRUE(!flitzzip::defender_scan_passed(
        flitzzip::DefenderScanResult{.attempted = true, .clean = false, .timed_out = true, .exit_code = -2}));
    REQUIRE_TRUE(!flitzzip::defender_scan_passed(
        flitzzip::DefenderScanResult{.attempted = true, .clean = false, .timed_out = false, .exit_code = 2}));
    REQUIRE_TRUE(!flitzzip::defender_scan_passed(
        flitzzip::DefenderScanResult{.attempted = true, .clean = true, .timed_out = false, .exit_code = 1}));
}

#if defined(_WIN32)
// Purpose: Verify runtime loading rejects bytes that do not match build-pinned provenance.
// Inputs: The real app-local Zstandard DLL and a deliberately incorrect SHA-256 digest.
// Outputs: Throws if the loader reaches export lookup instead of failing closed at integrity validation.
TEST_CASE(trusted_runtime_rejects_unpinned_digest_before_export_lookup) {
    bool rejected = false;
    try {
        (void)flitzzip::load_trusted_app_local_runtime(L"libzstd.dll", std::string(64U, '0'));
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify app-local runtime selection cannot escape the executable directory.
// Inputs: A path-bearing DLL name and a syntactically valid dummy SHA-256 digest.
// Outputs: Throws if parent traversal is accepted as a runtime filename.
TEST_CASE(trusted_runtime_rejects_path_bearing_module_names) {
    bool rejected = false;
    try {
        (void)flitzzip::load_trusted_app_local_runtime(L"..\\libzstd.dll", std::string(64U, '0'));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}
#endif

// Purpose: Verify snapshot SHA-256 independently at empty, short and multi-update boundaries.
// Inputs: Published empty/abc vectors and 1048577 ASCII a bytes with a Python hashlib reference digest.
// Outputs: Requires exact hexadecimal digests with no filesystem input.
TEST_CASE(integrity_sha256_snapshot_vectors_and_update_boundary) {
    REQUIRE_EQ(flitzzip::sha256_bytes({}), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    const std::array<std::byte, 3> abc{std::byte{'a'}, std::byte{'b'}, std::byte{'c'}};
    REQUIRE_EQ(flitzzip::sha256_bytes(abc), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::vector<std::byte> multiple(1048577U, std::byte{'a'});
    REQUIRE_EQ(flitzzip::sha256_bytes(multiple), "4a3f0c0c213adea174f9a3d4c13177315b588bdb2e9c1012d3d0bf0453ca0f6a");
}

#ifdef _WIN32
// Purpose: Detect path/flag merging through Windows' independent native argument parser.
// Inputs: Drive and UNC roots, extended paths, Unicode, spaces, quotes and trailing backslash runs.
// Outputs: Requires exactly seven unchanged arguments, including the independent non-remediation flag; launches
// nothing.
TEST_CASE(defender_command_preserves_windows_arguments) {
    constexpr std::wstring_view executable = LR"(Q:\Program Files\Windows Defender\MpCmdRun.exe)";
    const std::array<std::wstring_view, 8> targets{
        LR"(Q:\)",         LR"(Q:\folder with spaces\)",   LR"(\\server\share\)",     LR"(\\?\Q:\folder\)",
        LR"(Q:\file.zip)", L"Q:\\Unicode-\u03bb-\u6f22\\", LR"(Q:\a\"quoted"\name\)", LR"(\\server\share\\)"};
    for (const auto target : targets) {
        const auto command = flitzzip::defender_scan_command_line(executable, target);
        int count = 0;
        const std::unique_ptr<LPWSTR, decltype(&LocalFree)> parsed(CommandLineToArgvW(command.c_str(), &count),
                                                                   &LocalFree);
        REQUIRE_TRUE(parsed != nullptr);
        REQUIRE_EQ(count, 7);
        const std::array<std::wstring_view, 7> expected{executable, L"-Scan", L"-ScanType",          L"3",
                                                        L"-File",   target,   L"-DisableRemediation"};
        for (std::size_t index = 0U; index < expected.size(); ++index) {
            REQUIRE_EQ(std::wstring_view(parsed.get()[index]), expected[index]);
        }
    }
}
#endif

// Purpose: Reject truncation and argument expansion beyond the Windows process boundary before scanner launch.
// Inputs: Empty/null-bearing paths, an oversized path, and exact complete command-length boundaries.
// Outputs: Requires rejection of each ambiguous/overlong command and acceptance of the exact maximum length.
TEST_CASE(defender_command_rejects_invalid_and_expanded_paths) {
    const std::wstring executable = L"Q:\\scanner.exe";
    const std::wstring target = L"Q:\\target";
    const std::array<std::wstring, 4> invalid{L"", std::wstring(L"Q:\\target\0different", 19U),
                                              std::wstring(32767U, L'a'), std::wstring(17000U, L'\\')};
    for (const auto& argument : invalid) {
        for (const bool invalid_executable : {false, true}) {
            bool rejected = false;
            try {
                static_cast<void>(flitzzip::defender_scan_command_line(invalid_executable ? argument : executable,
                                                                       invalid_executable ? target : argument));
            } catch (const flitzzip::ArchiveError&) {
                rejected = true;
            }
            REQUIRE_TRUE(rejected);
        }
    }
    const auto overhead = flitzzip::defender_scan_command_line(executable, L"a").size() - 1U;
    const std::wstring largest(32766U - overhead, L'a');
    REQUIRE_EQ(flitzzip::defender_scan_command_line(executable, largest).size(), 32766U);
    bool rejected = false;
    try {
        static_cast<void>(flitzzip::defender_scan_command_line(executable, largest + L"a"));
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

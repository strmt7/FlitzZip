#include "test_util.hpp"

#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/result.hpp"
#include "zstd/zstd_adapter.hpp"
#include "zstd/zstd_stream.hpp"

#include <array>
#include <cstdint>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

// Purpose: Write exact text bytes to a fixture file.
// Inputs: `path` is the destination and `text` is the payload.
// Outputs: Creates or replaces the file.
void write_text_file(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

// Purpose: Read a full file as text bytes for equality checks.
// Inputs: `path` is the file to read.
// Outputs: Returns the complete payload.
std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// Purpose: Count regular files below a directory for no-output assertions.
// Inputs: `root` is the directory tree to inspect.
// Outputs: Returns the number of regular files; missing roots count as zero.
std::uint64_t count_regular_files(const std::filesystem::path& root) {
    if (!std::filesystem::exists(root)) {
        return 0;
    }
    std::uint64_t count = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) {
            ++count;
        }
    }
    return count;
}

// Purpose: Generate deterministic content large enough to span several streaming chunks.
// Inputs: `bytes` is the requested byte count.
// Outputs: Returns reproducible mixed text/binary content.
std::string mixed_payload(std::size_t bytes) {
    std::string payload;
    payload.reserve(bytes);
    for (std::size_t i = 0; i < bytes; ++i) {
        const auto value = static_cast<unsigned char>((i * 31U + (i >> 3U) + 11U) & 0xFFU);
        payload.push_back(static_cast<char>(value));
    }
    return payload;
}

// Purpose: Keep measured adapter phases finite, nonnegative, disjoint, and distinct from absent telemetry.
// Inputs: Statistics from one successfully completed Zstandard operation.
// Outputs: Requires recorded phase intervals whose sum does not exceed the operation's wall interval.
void require_phase_timings(const flitzzip::OperationStats& stats) {
    REQUIRE_TRUE(stats.phases.has_value());
    const auto& phases = *stats.phases;
    for (const auto seconds : {phases.setup_seconds, phases.stream_seconds, phases.publication_seconds}) {
        REQUIRE_TRUE(std::isfinite(seconds) && seconds >= 0.0);
    }
    REQUIRE_TRUE(phases.setup_seconds + phases.stream_seconds + phases.publication_seconds <= stats.seconds);
}

}  // namespace

// The skippable frame occupies more than one compressed window and produces
// no output. Verification must still call the original observer during it.
TEST_CASE(zstd_readback_cancels_while_skipping_metadata) {
    const auto root = test_temp_dir("zstd-readback-skippable");
    const auto archive = root / "fixture.zst";
    constexpr std::array<unsigned char, 8> skip_header{0x50U, 0x2AU, 0x4DU, 0x18U, 13U, 0U, 3U, 0U};
    constexpr std::array<unsigned char, 12> raw_frame{0x28U, 0xB5U, 0x2FU, 0xFDU, 0x20U, 3U,
                                                      25U,   0U,    0U,    'a',   'b',   'c'};
    const std::string metadata(3U * 65536U + 13U, 'm');
    {
        std::ofstream output(archive, std::ios::binary);
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output.write(reinterpret_cast<const char*>(skip_header.data()), skip_header.size());
        output.write(metadata.data(), static_cast<std::streamsize>(metadata.size()));
        output.write(reinterpret_cast<const char*>(raw_frame.data()), raw_frame.size());
    }
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Zstd);
    REQUIRE_TRUE(verify != nullptr);
    struct Observer {
        flitzzip::OperationKind operation;
        unsigned stop_after;
        unsigned calls = 0;
        void operator()(const flitzzip::ProgressSnapshot& status) {
            REQUIRE_EQ(status.operation, operation);
            REQUIRE_EQ(status.processed_bytes, 0U);
            REQUIRE_EQ(status.completed_entries, 0U);
            if (++calls == stop_after) {
                throw std::ios_base::failure("Zstandard observer cancelled");
            }
        }
    };
    for (const auto operation : {flitzzip::OperationKind::Verify, flitzzip::OperationKind::Extract}) {
        const auto verifying = operation == flitzzip::OperationKind::Verify;
        const auto stop_after = verifying ? 2U : 3U;
        const flitzzip::ProgressCallback observer = Observer{.operation = operation, .stop_after = stop_after};
        bool cancelled = false;
        try {
            if (verifying) {
                (void)verify(archive, {}, observer);
            } else {
                (void)flitzzip::extract_zstd_file(archive, root / "cancel", false, observer);
            }
        } catch (const std::ios_base::failure& error) {
            REQUIRE_TRUE(std::string_view(error.what()).starts_with("Zstandard observer cancelled"));
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(observer.target<Observer>()->calls, stop_after);
        REQUIRE_EQ(count_regular_files(root), 1U);
    }
    const auto retry = root / "fixture.zstd";
    std::filesystem::rename(archive, retry);

    flitzzip::ProgressSnapshot complete;
    const auto stats = verify(retry, {}, [&](const auto& status) { complete = status; });
    REQUIRE_EQ(stats.input_bytes, skip_header.size() + metadata.size() + raw_frame.size());
    REQUIRE_EQ(stats.output_bytes, 3U);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_TRUE(!stats.gpu_used);
    REQUIRE_EQ(complete.processed_bytes, 3U);
    REQUIRE_EQ(complete.completed_entries, 1U);
    REQUIRE_EQ(count_regular_files(root), 1U);
    (void)flitzzip::extract_zstd_file(retry, root / "restore", false);
    REQUIRE_EQ(read_text_file(root / "restore" / "fixture"), "abc");
}

// Purpose: Verify native `.zst` compatibility roundtrip over streaming-sized data.
// Inputs: A deterministic regular file compressed and extracted through the Zstandard adapter.
// Outputs: Throws if format detection, extraction, or restored bytes regress.
TEST_CASE(zstd_roundtrip_single_file) {
    const auto root = test_temp_dir("zstd-roundtrip");
    const auto input = root / "payload.bin";
    const auto payload = mixed_payload(320U * 1024U);
    write_text_file(input, payload);

    const auto archive = root / "payload.bin.zst";
    const auto compress_stats = flitzzip::compress_zstd({input}, archive);
    require_phase_timings(compress_stats);
    REQUIRE_EQ(compress_stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_TRUE(compress_stats.output_bytes > 8U);
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Zstd);

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_zstd_file(archive, output, false);
    require_phase_timings(extract_stats);
    REQUIRE_EQ(extract_stats.output_bytes, static_cast<std::uint64_t>(payload.size()));
    REQUIRE_EQ(read_text_file(output / "payload.bin"), payload);
}

// Purpose: Verify every supported compression effort roundtrips through the bounded decoder.
// Inputs: Each supported product effort and a bounded deterministic payload.
// Outputs: Throws if any effort creates a frame rejected by the bounded decoder.
TEST_CASE(zstd_all_compression_levels_roundtrip) {
    const auto root = test_temp_dir("zstd-levels");
    const auto input = root / "payload.bin";
    const auto payload = mixed_payload(4096);
    write_text_file(input, payload);
    for (int level = 1; level <= 9; ++level) {
        const auto archive = root / ("level-" + std::to_string(level) + ".zst");
        (void)flitzzip::compress_zstd({input}, archive, level);
        const auto output = root / ("out-" + std::to_string(level));
        (void)flitzzip::extract_zstd_file(archive, output, false);
        REQUIRE_EQ(read_text_file(output / archive.stem()), payload);
    }
}

// Purpose: Verify empty streams retain complete framing and honest phase telemetry.
// Inputs: An empty regular file created/extracted through the production adapter.
// Outputs: Requires a byte-exact empty result, recorded finite timings, and absent timings on default statistics.
TEST_CASE(zstd_empty_stream_phase_timings) {
    REQUIRE_TRUE(!flitzzip::OperationStats{}.phases.has_value());
    const auto root = test_temp_dir("zstd-empty-phases");
    const auto input = root / "empty";
    write_text_file(input, "");
    const auto archive = root / "empty.zst";
    const auto encoded = flitzzip::compress_zstd({input}, archive);
    require_phase_timings(encoded);
    REQUIRE_EQ(encoded.input_bytes, static_cast<std::uint64_t>(0));
    const auto decoded = flitzzip::extract_zstd_file(archive, root / "out", false);
    require_phase_timings(decoded);
    REQUIRE_EQ(decoded.output_bytes, static_cast<std::uint64_t>(0));
    REQUIRE_EQ(read_text_file(root / "out" / "empty"), "");
}

// Purpose: Prove Maximum recovers long-distance redundancy missed by Balanced.
// Inputs: An 8 MiB stream containing a seeded 4 MiB pseudorandom region repeated exactly twice.
// Outputs: Requires at least 25 percent fewer encoded bytes and a byte-exact bounded-decoder roundtrip.
TEST_CASE(zstd_maximum_compacts_long_distance_repeats) {
    const auto root = test_temp_dir("zstd-long-distance");
    std::string payload(4U * 1024U * 1024U, '\0');
    std::uint32_t state = 0x13579BDFU;
    for (auto& byte : payload) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        byte = static_cast<char>(state & 0xFFU);
    }
    payload += payload;
    const auto input = root / "payload.bin";
    write_text_file(input, payload);
    const auto balanced = flitzzip::compress_zstd({input}, root / "balanced.zst", 5);
    const auto maximum = flitzzip::compress_zstd({input}, root / "maximum.zst", 9);
    REQUIRE_EQ(balanced.input_bytes, static_cast<std::uint64_t>(payload.size()));
    REQUIRE_EQ(maximum.input_bytes, balanced.input_bytes);
    REQUIRE_TRUE(maximum.output_bytes < balanced.output_bytes * 3U / 4U);
    const auto output = root / "out";
    (void)flitzzip::extract_zstd_file(root / "maximum.zst", output, false);
    REQUIRE_EQ(read_text_file(output / "maximum"), payload);
}

// Purpose: Verify stream lifecycle rejects invalid efforts and writes after finalization.
// Inputs: Invalid level values and a directly constructed output stream.
// Outputs: Throws if invalid construction succeeds, repeated close fails, or a closed stream accepts bytes.
TEST_CASE(zstd_stream_validates_effort_and_close_state) {
    const auto root = test_temp_dir("zstd-lifecycle");
    for (const int level : {0, 10}) {
        bool rejected = false;
        try {
            flitzzip::ZstdOutputStream stream(root / "invalid.zst", level);
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
    flitzzip::ZstdOutputStream stream(root / "closed.zst");
    stream << "payload";
    stream.close();
    stream.close();
    stream << "late write";
    REQUIRE_TRUE(!stream.good());
}

// Purpose: Verify `.zstd` extension aliases derive a safe output filename.
// Inputs: A regular file compressed to a `.zstd` path and extracted through auto-detected Zstandard handling.
// Outputs: Throws if alias detection or output filename derivation regresses.
TEST_CASE(zstd_extension_alias_roundtrip) {
    const auto root = test_temp_dir("zstd-extension-alias");
    const auto input = root / "sample.txt";
    write_text_file(input, "zstandard alias payload");
    const auto archive = root / "sample.txt.zstd";
    (void)flitzzip::compress_zstd({input}, archive);

    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Zstd);
    const auto output = root / "out";
    (void)flitzzip::extract_zstd_file(archive, output, false);
    REQUIRE_EQ(read_text_file(output / "sample.txt"), "zstandard alias payload");
}

// Purpose: Verify `.zst` compression enforces single-file source semantics.
// Inputs: Two files passed as one source set.
// Outputs: Throws if the adapter accepts multiple sources.
TEST_CASE(zstd_rejects_multiple_sources) {
    const auto root = test_temp_dir("zstd-multiple");
    const auto first = root / "first.txt";
    const auto second = root / "second.txt";
    write_text_file(first, "first");
    write_text_file(second, "second");

    bool rejected = false;
    try {
        (void)flitzzip::compress_zstd({first, second}, root / "multi.zst");
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify `.zst` extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A valid `.zst` stream and a preexisting destination file.
// Outputs: Throws if extraction overwrites while `overwrite` is false.
TEST_CASE(zstd_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("zstd-overwrite");
    const auto input = root / "sample.txt";
    write_text_file(input, "new payload");
    const auto archive = root / "sample.txt.zst";
    (void)flitzzip::compress_zstd({input}, archive);

    const auto output = root / "out";
    write_text_file(output / "sample.txt", "old payload");

    bool rejected = false;
    try {
        (void)flitzzip::extract_zstd_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "sample.txt"), "old payload");
}

// Purpose: Verify malformed `.zst` streams do not publish output.
// Inputs: A file with the `.zst` extension but invalid Zstandard content.
// Outputs: Throws and leaves the destination without regular files.
TEST_CASE(zstd_rejects_bad_magic_without_output) {
    const auto root = test_temp_dir("zstd-bad-magic");
    const auto archive = root / "bad.zst";
    write_text_file(archive, "not zstandard");

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_zstd_file(archive, output, false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
}

// Purpose: Verify trailing garbage after a complete Zstandard frame is rejected before publication.
// Inputs: A valid `.zst` stream with extra non-frame bytes appended.
// Outputs: Throws and leaves the destination without regular files.
TEST_CASE(zstd_rejects_trailing_garbage_without_output) {
    const auto root = test_temp_dir("zstd-trailing");
    const auto input = root / "sample.txt";
    write_text_file(input, "payload");
    const auto archive = root / "sample.txt.zst";
    (void)flitzzip::compress_zstd({input}, archive);
    {
        std::ofstream output(archive, std::ios::binary | std::ios::app);
        output << "trailing";
    }

    const auto output_dir = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_zstd_file(archive, output_dir, false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output_dir), static_cast<std::uint64_t>(0));
}

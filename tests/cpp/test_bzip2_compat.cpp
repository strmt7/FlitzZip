#include "test_util.hpp"
#include "test_stream_failure.hpp"

#include "bzip2/bzip2_adapter.hpp"
#include "bzip2/bzip2_stream.hpp"
#include "tar/tar_adapter.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/result.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

// Python bz2 level-one streams for the exact bytes "hello" and the empty string.
constexpr std::array<unsigned char, 41> kHelloBzip2Member{
    0x42U, 0x5AU, 0x68U, 0x31U, 0x31U, 0x41U, 0x59U, 0x26U, 0x53U, 0x59U, 0x19U, 0x31U, 0x65U, 0x3DU,
    0x00U, 0x00U, 0x00U, 0x81U, 0x00U, 0x02U, 0x44U, 0xA0U, 0x00U, 0x21U, 0x9AU, 0x68U, 0x33U, 0x4DU,
    0x07U, 0x33U, 0x8BU, 0xB9U, 0x22U, 0x9CU, 0x28U, 0x48U, 0x0CU, 0x98U, 0xB2U, 0x9EU, 0x80U};
constexpr std::array<unsigned char, 14> kEmptyBzip2Member{0x42U, 0x5AU, 0x68U, 0x31U, 0x17U, 0x72U, 0x45U,
                                                          0x38U, 0x50U, 0x90U, 0x00U, 0x00U, 0x00U, 0x00U};

// Purpose: Write exact text bytes to a fixture file.
// Inputs: `path` is the destination and `text` is the payload.
// Outputs: Creates or replaces the file.
void write_text_file(const std::filesystem::path& path, const std::string& text) {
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

// Purpose: Write exact unsigned bytes to a fixture file.
// Inputs: `path` is the destination and `bytes` is the payload.
// Outputs: Creates or replaces the file.
void write_binary_file(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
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
        const auto value = static_cast<unsigned char>((i * 17U + (i >> 5U) + 29U) & 0xFFU);
        payload.push_back(static_cast<char>(value));
    }
    return payload;
}

}  // namespace

// A bad middle checksum must prevent publication even after valid decoded bytes.
TEST_CASE(bzip2_concatenated_members_require_each_checksum) {
    const auto root = test_temp_dir("bzip2-member-checks");
    const auto archive = root / "payload.bz2";
    const auto output = root / "restore";
    std::filesystem::create_directory(output);
    const auto target = output / "payload";
    write_text_file(target, "previous version");
    std::vector<unsigned char> encoded(kHelloBzip2Member.begin(), kHelloBzip2Member.end());
    encoded.insert(encoded.end(), kEmptyBzip2Member.begin(), kEmptyBzip2Member.end());
    encoded.insert(encoded.end(), kHelloBzip2Member.begin(), kHelloBzip2Member.end());
    auto damaged = encoded;
    damaged[kHelloBzip2Member.size() + kEmptyBzip2Member.size() - 3U] ^= 0x80U;
    write_binary_file(archive, damaged);
    bool rejected = false;
    try {
        (void)flitzzip::extract_bzip2_file(archive, output, true);
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_TRUE(std::string_view(error.what()).find("BZ_DATA_ERROR") != std::string_view::npos);
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(target), "previous version");
    REQUIRE_EQ(count_regular_files(output), 1U);

    write_binary_file(archive, encoded);
    const auto stats = flitzzip::extract_bzip2_file(archive, output, true);
    REQUIRE_EQ(stats.input_bytes, encoded.size());
    REQUIRE_EQ(stats.output_bytes, 10U);
    REQUIRE_EQ(stats.entries, 1U);
    REQUIRE_EQ(read_text_file(target), "hellohello");
}

// Empty members span the first compressed window before any decoded data.
TEST_CASE(bzip2_empty_members_keep_readback_and_restore_cancellable) {
    const auto root = test_temp_dir("bzip2-member-checkpoints");
    const auto archive = root / "payload.bz2";
    const auto output = root / "restore";
    std::filesystem::create_directory(output);
    const auto target = output / "payload";
    write_text_file(target, "previous version");
    std::vector<unsigned char> encoded;
    for (unsigned index = 0U; index < 5100U; ++index) {
        encoded.insert(encoded.end(), kEmptyBzip2Member.begin(), kEmptyBzip2Member.end());
    }
    encoded.insert(encoded.end(), kHelloBzip2Member.begin(), kHelloBzip2Member.end());
    write_binary_file(archive, encoded);

    struct Observer {
        flitzzip::OperationKind operation;
        unsigned stop_after;
        unsigned calls = 0;
        void operator()(const flitzzip::ProgressSnapshot& status) {
            REQUIRE_EQ(status.operation, operation);
            REQUIRE_EQ(status.processed_bytes, 0U);
            REQUIRE_EQ(status.completed_entries, 0U);
            if (++calls == stop_after) {
                throw std::ios_base::failure("Bzip2 observer cancelled");
            }
        }
    };
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Bzip2);
    REQUIRE_TRUE(verify != nullptr);
    for (const auto operation : {flitzzip::OperationKind::Verify, flitzzip::OperationKind::Extract}) {
        const auto verifying = operation == flitzzip::OperationKind::Verify;
        const auto stop_after = verifying ? 2U : 3U;
        const flitzzip::ProgressCallback observer = Observer{.operation = operation, .stop_after = stop_after};
        bool cancelled = false;
        try {
            if (verifying) {
                (void)verify(archive, {}, observer);
            } else {
                (void)flitzzip::extract_bzip2_file(archive, output, true, observer);
            }
        } catch (const std::ios_base::failure& error) {
            REQUIRE_TRUE(std::string_view(error.what()).starts_with("Bzip2 observer cancelled"));
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(observer.target<Observer>()->calls, stop_after);
        REQUIRE_EQ(read_text_file(target), "previous version");
        REQUIRE_EQ(count_regular_files(output), 1U);
    }
    REQUIRE_EQ(verify(archive, {}, {}).output_bytes, 5U);
    REQUIRE_EQ(flitzzip::extract_bzip2_file(archive, output, true).output_bytes, 5U);
    REQUIRE_EQ(read_text_file(target), "hello");
}

// Purpose: Verify native `.bz2` compatibility roundtrip over streaming-sized data.
// Inputs: A deterministic regular file compressed and extracted through the Bzip2 adapter.
// Outputs: Throws if format detection, extraction, or restored bytes regress.
TEST_CASE(bzip2_roundtrip_single_file) {
    const auto root = test_temp_dir("bzip2-roundtrip");
    const auto input = root / "payload.bin";
    const auto payload = mixed_payload(256U * 1024U);
    write_text_file(input, payload);

    const auto archive = root / "payload.bin.bz2";
    const auto compress_stats = flitzzip::compress_bzip2_file(input, archive);
    REQUIRE_EQ(compress_stats.entries, static_cast<std::uint64_t>(1));
    REQUIRE_TRUE(compress_stats.output_bytes > 4U);
    REQUIRE_EQ(flitzzip::detect_archive_format(archive), flitzzip::ArchiveFormat::Bzip2);

    const auto output = root / "out";
    const auto extract_stats = flitzzip::extract_bzip2_file(archive, output, false);
    REQUIRE_EQ(extract_stats.output_bytes, static_cast<std::uint64_t>(payload.size()));
    REQUIRE_EQ(read_text_file(output / "payload.bin"), payload);
}

// Purpose: Verify `.bz2` compression enforces single-file source semantics.
// Inputs: Two files passed as one source set.
// Outputs: Throws if the adapter accepts multiple sources.
TEST_CASE(bzip2_rejects_multiple_sources) {
    const auto root = test_temp_dir("bzip2-multiple");
    const auto first = root / "first.txt";
    const auto second = root / "second.txt";
    write_text_file(first, "first");
    write_text_file(second, "second");

    bool rejected = false;
    try {
        (void)flitzzip::compress_bzip2({first, second}, root / "multi.bz2");
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Verify `.bz2` extraction refuses overwriting existing files unless explicitly allowed.
// Inputs: A valid `.bz2` stream and a preexisting destination file.
// Outputs: Throws if extraction overwrites while `overwrite` is false.
TEST_CASE(bzip2_refuses_overwrite_by_default) {
    const auto root = test_temp_dir("bzip2-overwrite");
    const auto input = root / "sample.txt";
    write_text_file(input, "new payload");
    const auto archive = root / "sample.txt.bz2";
    (void)flitzzip::compress_bzip2_file(input, archive);

    const auto output = root / "out";
    std::filesystem::create_directories(output);
    write_text_file(output / "sample.txt", "old payload");

    bool rejected = false;
    try {
        (void)flitzzip::extract_bzip2_file(archive, output, false);
    } catch (const flitzzip::SecurityError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(read_text_file(output / "sample.txt"), "old payload");
}

// Purpose: Verify malformed `.bz2` streams do not publish output.
// Inputs: A file with the `.bz2` extension but invalid Bzip2 magic/content.
// Outputs: Throws and leaves the destination without regular files.
TEST_CASE(bzip2_rejects_bad_magic_without_output) {
    const auto root = test_temp_dir("bzip2-bad-magic");
    const auto archive = root / "bad.bz2";
    write_binary_file(archive, {'B', 'Z', '0', 0x00U});

    const auto output = root / "out";
    bool rejected = false;
    try {
        (void)flitzzip::extract_bzip2_file(archive, output, false);
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
    REQUIRE_EQ(count_regular_files(output), static_cast<std::uint64_t>(0));
}

// Purpose: Reject a resumable Bzip2 failure without publishing empty output or losing an overwrite target.
// Inputs: A valid stream with an inserted invalid block-header byte, plus the unmodified control.
// Outputs: Requires correct control extraction, failure in standalone/TAR paths, and sticky stream failure.
TEST_CASE(bzip2_resumable_error_never_publishes) {
    const auto root = test_temp_dir("bzip2-resumable-error");
    const auto source = root / "payload.txt";
    const auto archive = root / "payload.txt.bz2";
    write_text_file(source, "verified payload");
    (void)flitzzip::compress_bzip2_file(source, archive);
    (void)flitzzip::extract_bzip2_file(archive, root / "control", false);
    REQUIRE_EQ(read_text_file(root / "control" / "payload.txt"), "verified payload");
    auto encoded = read_text_file(archive);
    REQUIRE_TRUE(encoded.size() > 4U);
    encoded.insert(4U, 1U, '\0');
    write_text_file(archive, encoded);
    for (const bool overwrite : {false, true}) {
        const auto output = root / (overwrite ? "existing" : "new");
        if (overwrite) {
            std::filesystem::create_directories(output);
            write_text_file(output / "payload.txt", "preserve me");
        }
        bool rejected = false;
        try {
            (void)flitzzip::extract_bzip2_file(archive, output, overwrite);
        } catch (const flitzzip::Error&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        if (overwrite) {
            REQUIRE_EQ(read_text_file(output / "payload.txt"), "preserve me");
        } else {
            REQUIRE_EQ(count_regular_files(output), 0U);
        }
    }
    bool tar_rejected = false;
    try {
        (void)flitzzip::extract_tar_bzip2(archive, root / "tar", false);
    } catch (const flitzzip::Error&) {
        tar_rejected = true;
    }
    REQUIRE_TRUE(tar_rejected);
    REQUIRE_EQ(count_regular_files(root / "tar"), 0U);
    require_sticky_decoder_failure<flitzzip::Bzip2InputStream>(archive);
}

#include "test_util.hpp"
#include "test_stream_failure.hpp"

#include "bzip2/bzip2_adapter.hpp"
#include "bzip2/bzip2_stream.hpp"
#include "tar/tar_adapter.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/result.hpp"
#include "bzlib.h"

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

// Independent protected stock libbzip2 reference for authored all-symbol and single-run inputs.
// Level 9 is byte-for-byte identical except the BZh9 level byte, as independently observed.
constexpr std::array<unsigned char, 493> kAllSymbolsBzip2Member{
    0x42U, 0x5AU, 0x68U, 0x31U, 0x31U, 0x41U, 0x59U, 0x26U, 0x53U, 0x59U, 0xEDU, 0xE0U, 0x6BU, 0xCCU, 0x00U, 0x00U,
    0x01U, 0x7FU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
    0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
    0xFFU, 0xFFU, 0xFFU, 0xB0U, 0x01U, 0x60U, 0x01U, 0x2FU, 0xFFU, 0xF5U, 0x55U, 0x50U, 0x26U, 0x02U, 0x60U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x02U, 0x4CU, 0x00U, 0x13U,
    0x00U, 0x01U, 0x30U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U, 0x26U,
    0x00U, 0x09U, 0x80U, 0x00U, 0x98U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
    0x01U, 0xFDU, 0x40U, 0x50U, 0x24U, 0x0DU, 0x04U, 0x41U, 0x5FU, 0xF2U, 0x0CU, 0x83U, 0xA1U, 0x08U, 0x4AU, 0x14U,
    0x85U, 0xA1U, 0x8FU, 0xFDU, 0x0DU, 0x43U, 0x90U, 0xF4U, 0x41U, 0x11U, 0x44U, 0x91U, 0x34U, 0x51U, 0x15U, 0x45U,
    0x91U, 0x74U, 0x61U, 0x19U, 0x46U, 0x91U, 0xB4U, 0x71U, 0x1DU, 0x47U, 0x91U, 0xF4U, 0x81U, 0x21U, 0x48U, 0x92U,
    0x34U, 0x91U, 0x25U, 0x49U, 0x92U, 0x74U, 0xA1U, 0x29U, 0x4AU, 0x92U, 0xB4U, 0xB1U, 0x2DU, 0x4BU, 0x92U, 0xF4U,
    0xC1U, 0x31U, 0x4CU, 0x93U, 0x34U, 0xD1U, 0x35U, 0x4DU, 0x93U, 0x74U, 0xE1U, 0x39U, 0x4EU, 0x93U, 0xB4U, 0xF1U,
    0x3DU, 0x4FU, 0x93U, 0xF5U, 0x01U, 0x41U, 0x50U, 0x94U, 0x35U, 0x11U, 0x45U, 0x51U, 0x94U, 0x75U, 0x21U, 0x49U,
    0x52U, 0x94U, 0xB5U, 0x31U, 0x4DU, 0x53U, 0x94U, 0xF5U, 0x41U, 0x51U, 0x54U, 0x95U, 0x35U, 0x51U, 0x55U, 0x55U,
    0x95U, 0x75U, 0x61U, 0x59U, 0x56U, 0x95U, 0xB5U, 0x71U, 0x5DU, 0x57U, 0x95U, 0xF5U, 0x81U, 0x61U, 0x58U, 0x96U,
    0x35U, 0x91U, 0x65U, 0x59U, 0x96U, 0x75U, 0xA1U, 0x69U, 0x5AU, 0x96U, 0xB5U, 0xB1U, 0x6DU, 0x5BU, 0x96U, 0xF5U,
    0xC1U, 0x71U, 0x5CU, 0x97U, 0x35U, 0xD1U, 0x75U, 0x5DU, 0x97U, 0x75U, 0xE1U, 0x79U, 0x5EU, 0x97U, 0xB5U, 0xF1U,
    0x7DU, 0x5FU, 0x97U, 0xF6U, 0x01U, 0x81U, 0x60U, 0x98U, 0x36U, 0x11U, 0x85U, 0x61U, 0x98U, 0x76U, 0x21U, 0x89U,
    0x62U, 0x98U, 0xB6U, 0x31U, 0x8DU, 0x63U, 0x98U, 0xF6U, 0x41U, 0x91U, 0x64U, 0x99U, 0x36U, 0x51U, 0x95U, 0x65U,
    0x99U, 0x76U, 0x61U, 0x99U, 0x66U, 0x99U, 0xB6U, 0x71U, 0x9DU, 0x67U, 0x99U, 0xF6U, 0x81U, 0xA1U, 0x68U, 0x9AU,
    0x36U, 0x91U, 0xA5U, 0x69U, 0x9AU, 0x76U, 0xA1U, 0xA9U, 0x6AU, 0x9AU, 0xB6U, 0xB1U, 0xADU, 0x6BU, 0x9AU, 0xF6U,
    0xC1U, 0xB1U, 0x6CU, 0x9BU, 0x36U, 0xD1U, 0xB5U, 0x6DU, 0x9BU, 0x76U, 0xE1U, 0xB9U, 0x6EU, 0x9BU, 0xB6U, 0xF1U,
    0xBDU, 0x6FU, 0x9BU, 0xF7U, 0x01U, 0xC1U, 0x70U, 0x9CU, 0x37U, 0x11U, 0xC5U, 0x71U, 0x9CU, 0x77U, 0x21U, 0xC9U,
    0x72U, 0x9CU, 0xB7U, 0x31U, 0xCDU, 0x73U, 0x9CU, 0xF7U, 0x41U, 0xD1U, 0x74U, 0x9DU, 0x37U, 0x51U, 0xD5U, 0x75U,
    0x9DU, 0x77U, 0x61U, 0xD9U, 0x76U, 0x9DU, 0xB7U, 0x71U, 0xDDU, 0x77U, 0x9DU, 0xF7U, 0x81U, 0xE1U, 0x78U, 0x9EU,
    0x37U, 0x91U, 0xE5U, 0x79U, 0x9EU, 0x77U, 0xA1U, 0xE9U, 0x7AU, 0x9EU, 0xB7U, 0xB1U, 0xEDU, 0x7BU, 0x9EU, 0xF7U,
    0xC1U, 0xF1U, 0x7CU, 0x9FU, 0x37U, 0xD1U, 0xF5U, 0x7DU, 0x9FU, 0x77U, 0xE1U, 0xF9U, 0x7EU, 0x9FU, 0xB7U, 0xF1U,
    0xFDU, 0x7FU, 0x85U, 0xDCU, 0x91U, 0x4EU, 0x14U, 0x24U, 0x3BU, 0x78U, 0x1AU, 0xF3U, 0x00U};
constexpr std::array<unsigned char, 45> kSingleRunBzip2Member{
    0x42U, 0x5AU, 0x68U, 0x31U, 0x31U, 0x41U, 0x59U, 0x26U, 0x53U, 0x59U, 0x7CU, 0xEEU, 0xCFU, 0x7DU, 0x00U,
    0x00U, 0x04U, 0x42U, 0x00U, 0xA0U, 0x00U, 0x20U, 0x00U, 0x00U, 0x08U, 0x20U, 0x00U, 0x30U, 0xCCU, 0x05U,
    0x53U, 0x6AU, 0x62U, 0x28U, 0x3CU, 0x5DU, 0xC9U, 0x14U, 0xE1U, 0x42U, 0x41U, 0xF3U, 0xBBU, 0x3DU, 0xF4U};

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

// Direct, bounded libbzip2 controls independent of filesystem publication.
std::vector<unsigned char> direct_bzip2_encode(std::string input, int level) {
    REQUIRE_TRUE(input.size() <= 1025U);
    std::array<char, 4096> output{};
    auto extent = static_cast<unsigned int>(output.size());
    REQUIRE_EQ(BZ2_bzBuffToBuffCompress(output.data(), &extent, input.data(), static_cast<unsigned int>(input.size()),
                                        level, 0, 30),
               BZ_OK);
    REQUIRE_TRUE(extent <= output.size());
    std::vector<unsigned char> encoded;
    encoded.reserve(extent);
    for (unsigned int i = 0; i < extent; ++i) {
        encoded.push_back(static_cast<unsigned char>(output[i]));
    }
    return encoded;
}

std::string direct_bzip2_decode(const std::vector<unsigned char>& encoded, int small) {
    REQUIRE_TRUE(!encoded.empty() && encoded.size() <= 4096U);
    std::string source(reinterpret_cast<const char*>(encoded.data()), encoded.size());
    std::array<char, 2048> output{};
    auto extent = static_cast<unsigned int>(output.size());
    REQUIRE_EQ(BZ2_bzBuffToBuffDecompress(output.data(), &extent, source.data(),
                                          static_cast<unsigned int>(source.size()), small, 0),
               BZ_OK);
    REQUIRE_TRUE(extent <= output.size());
    return std::string(output.data(), extent);
}

std::string all_symbols_payload() {
    std::string input;
    input.reserve(768U);
    for (unsigned int pass = 0; pass < 3U; ++pass) {
        for (unsigned int i = 0; i < 256U; ++i) {
            input.push_back(static_cast<char>(i));
        }
    }
    return input;
}

class DirectBzip2Encoder final {
  public:
    DirectBzip2Encoder() {
        REQUIRE_EQ(BZ2_bzCompressInit(&stream_, 1, 0, 30), BZ_OK);
        active_ = true;
    }
    DirectBzip2Encoder(const DirectBzip2Encoder&) = delete;
    DirectBzip2Encoder& operator=(const DirectBzip2Encoder&) = delete;
    ~DirectBzip2Encoder() {
        if (active_) {
            (void)BZ2_bzCompressEnd(&stream_);
        }
    }

    void feed(std::string& input, std::size_t offset, std::size_t count) {
        REQUIRE_TRUE(offset <= input.size() && count <= input.size() - offset && count <= 1025U);
        REQUIRE_EQ(stream_.avail_in, 0U);
        stream_.next_in = input.data() + offset;
        stream_.avail_in = static_cast<unsigned int>(count);
        while (stream_.avail_in != 0U) {
            REQUIRE_EQ(step(BZ_RUN), BZ_RUN_OK);
        }
    }

    void flush() {
        REQUIRE_EQ(stream_.avail_in, 0U);
        unsigned int pending = 0U;
        int status = step(BZ_FLUSH);
        while (status == BZ_FLUSH_OK) {
            ++pending;
            status = step(BZ_FLUSH);
        }
        REQUIRE_EQ(status, BZ_RUN_OK);
        REQUIRE_TRUE(pending > 0U);
    }

    std::vector<unsigned char> finish(std::size_t input_size) {
        REQUIRE_EQ(stream_.avail_in, 0U);
        int status = step(BZ_FINISH);
        while (status == BZ_FINISH_OK) {
            status = step(BZ_FINISH);
        }
        REQUIRE_EQ(status, BZ_STREAM_END);
        REQUIRE_EQ(stream_.total_in_hi32, 0U);
        REQUIRE_EQ(stream_.total_in_lo32, input_size);
        REQUIRE_EQ(stream_.total_out_hi32, 0U);
        REQUIRE_EQ(stream_.total_out_lo32, encoded_.size());
        const int end_status = BZ2_bzCompressEnd(&stream_);
        active_ = false;
        REQUIRE_EQ(end_status, BZ_OK);
        return encoded_;
    }

  private:
    int step(int action) {
        REQUIRE_TRUE(active_ && ++calls_ <= 4096U);
        std::array<char, 7> output{};
        stream_.next_out = output.data();
        stream_.avail_out = static_cast<unsigned int>(output.size());
        const unsigned int before = stream_.avail_in;
        const int rc = BZ2_bzCompress(&stream_, action);
        REQUIRE_TRUE(stream_.avail_in <= before && stream_.avail_out <= output.size());
        const auto produced = output.size() - stream_.avail_out;
        REQUIRE_TRUE(encoded_.size() <= 4096U - produced);
        REQUIRE_TRUE(produced != 0U || stream_.avail_in < before || rc == BZ_RUN_OK || rc == BZ_STREAM_END);
        for (std::size_t i = 0; i < produced; ++i) {
            encoded_.push_back(static_cast<unsigned char>(output[i]));
        }
        return rc;
    }

    bz_stream stream_{};
    bool active_ = false;
    unsigned int calls_ = 0U;
    std::vector<unsigned char> encoded_;
};

}  // namespace

// Exact independent stock bitstreams and two cold decoder modes.
TEST_CASE(bzip2_direct_mtf_reference_streams) {
    const auto hello = direct_bzip2_encode("hello", 1);
    const auto empty = direct_bzip2_encode("", 1);
    REQUIRE_EQ(hello, (std::vector<unsigned char>(kHelloBzip2Member.begin(), kHelloBzip2Member.end())));
    REQUIRE_EQ(empty, (std::vector<unsigned char>(kEmptyBzip2Member.begin(), kEmptyBzip2Member.end())));
    const auto all_symbols = all_symbols_payload();
    const std::string single_run(1025U, 'Q');
    for (const int level : {1, 9}) {
        auto expected_symbols =
            std::vector<unsigned char>(kAllSymbolsBzip2Member.begin(), kAllSymbolsBzip2Member.end());
        auto expected_run = std::vector<unsigned char>(kSingleRunBzip2Member.begin(), kSingleRunBzip2Member.end());
        expected_symbols[3] = static_cast<unsigned char>('0' + level);
        expected_run[3] = static_cast<unsigned char>('0' + level);
        const auto encoded_symbols = direct_bzip2_encode(all_symbols, level);
        const auto encoded_run = direct_bzip2_encode(single_run, level);
        REQUIRE_EQ(encoded_symbols, expected_symbols);
        REQUIRE_EQ(encoded_run, expected_run);
        for (const int small : {0, 1}) {
            REQUIRE_EQ(direct_bzip2_decode(encoded_symbols, small), all_symbols);
            REQUIRE_EQ(direct_bzip2_decode(encoded_run, small), single_run);
            REQUIRE_EQ(direct_bzip2_decode(hello, small), "hello");
            REQUIRE_EQ(direct_bzip2_decode(empty, small), "");
        }
    }
}

// Input boundaries without flush preserve the reference stream; the explicit
// flush retires through tiny output windows, then both decoder modes recover.
TEST_CASE(bzip2_direct_flush_and_split_reference) {
    auto input = all_symbols_payload();
    DirectBzip2Encoder split;
    split.feed(input, 0U, 7U);
    split.feed(input, 7U, 506U);
    split.feed(input, 513U, input.size() - 513U);
    const auto split_encoded = split.finish(input.size());
    REQUIRE_EQ(split_encoded,
               (std::vector<unsigned char>(kAllSymbolsBzip2Member.begin(), kAllSymbolsBzip2Member.end())));

    DirectBzip2Encoder flushed;
    flushed.feed(input, 0U, 7U);
    flushed.flush();
    flushed.feed(input, 7U, 506U);
    flushed.feed(input, 513U, input.size() - 513U);
    const auto flushed_encoded = flushed.finish(input.size());
    REQUIRE_TRUE(flushed_encoded != split_encoded);
    for (const int small : {0, 1}) {
        REQUIRE_EQ(direct_bzip2_decode(split_encoded, small), input);
        REQUIRE_EQ(direct_bzip2_decode(flushed_encoded, small), input);
    }
}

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

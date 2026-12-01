#include "test_util.hpp"
#include "test_source_session.hpp"

#include "core/archive_operations.hpp"
#include "core/result.hpp"
#include "gzip/gzip_stream.hpp"
#include "gzip/gzip_adapter.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// GNU Gzip -n empty member with a two-byte fixed DEFLATE block and zero trailer.
constexpr std::array<unsigned char, 20> kEmptyGzipMember{0x1FU, 0x8BU, 8U, 0U, 0U, 0U, 0U, 0U, 0U, 3U,
                                                         3U,    0U,    0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

// Purpose: Build a checksum oracle independent of the production miniz CRC implementation.
// Inputs: Exact header bytes. Outputs: RFC 1952 CRC32, reduced to its low 16 bits by the fixture builder.
std::uint32_t header_crc(std::span<const unsigned char> bytes) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const auto byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ ((crc & 1U) != 0U ? 0xEDB88320U : 0U);
        }
    }
    return ~crc;
}

// Purpose: Encode a Gzip member independently of its production writer, including every optional header field.
// Inputs: RFC 1952 flags and a bounded extra-field size. Outputs: A stored DEFLATE block containing "hello".
std::vector<unsigned char> gzip_header_fixture(unsigned char flags, std::size_t extra_bytes = 4U) {
    std::vector<unsigned char> bytes{0x1FU, 0x8BU, 8U, flags, 0U, 0U, 0U, 0U, 0U, 255U};
    if ((flags & 4U) != 0U) {
        bytes.push_back(static_cast<unsigned char>(extra_bytes & 255U));
        bytes.push_back(static_cast<unsigned char>(extra_bytes >> 8U));
        bytes.insert(bytes.end(), extra_bytes, 0U);
    }
    if ((flags & 8U) != 0U) {
        constexpr std::array<unsigned char, 15> name{'.', '.', '/', 'o', 'u', 't', 's', 'i',
                                                     'd', 'e', '.', 't', 'x', 't', 0};
        bytes.insert(bytes.end(), name.begin(), name.end());
    }
    if ((flags & 16U) != 0U) {
        constexpr std::array<unsigned char, 9> comment{'m', 'e', 't', 'a', 'd', 'a', 't', 'a', 0};
        bytes.insert(bytes.end(), comment.begin(), comment.end());
    }
    if ((flags & 2U) != 0U) {
        const auto crc = header_crc(bytes);
        bytes.push_back(static_cast<unsigned char>(crc & 255U));
        bytes.push_back(static_cast<unsigned char>((crc >> 8U) & 255U));
    }
    // Stored DEFLATE: BFINAL, LEN=5, NLEN; fixed CRC32("hello")=0x3610A686 and ISIZE=5.
    constexpr std::array<unsigned char, 18> body{1U,  5U,    0U,    250U,  255U,  'h', 'e', 'l', 'l',
                                                 'o', 0x86U, 0xA6U, 0x10U, 0x36U, 5U,  0U,  0U,  0U};
    bytes.insert(bytes.end(), body.begin(), body.end());
    return bytes;
}

// Purpose: Write a bounded hand-authored fixture without involving a production encoder.
// Inputs: Owned temporary path and exact bytes. Outputs: Complete file or an I/O failure.
void write_gzip_header_fixture(const std::filesystem::path& path, std::span<const unsigned char> bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();
}

// Purpose: Require a malformed wrapper to fail instead of silently accepting damaged metadata.
// Inputs: A bounded invalid member and an owned temporary path. Outputs: ArchiveError must occur by finalization.
void require_gzip_header_rejected(const std::filesystem::path& path, std::span<const unsigned char> bytes) {
    write_gzip_header_fixture(path, bytes);
    bool rejected = false;
    try {
        flitzzip::GzipInputStream input(path);
        input.finish();
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

}  // namespace

// Purpose: Preserve valid metadata combinations and bounded reading across the largest extra field.
// Inputs: All 32 defined flag combinations and a 65535-byte extra field, using independent DEFLATE/checksums.
// Outputs: Requires the same exact payload, accounting and repeatable finalization.
TEST_CASE(gzip_header_optional_fields_and_crc_roundtrip) {
    const auto root = test_temp_dir("gzip-header-fields");
    const auto path = root / "fixture.gz";
    for (unsigned char flags = 0U; flags < 32U; ++flags) {
        const auto bytes = gzip_header_fixture(flags, flags == 31U ? 65535U : 4U);
        write_gzip_header_fixture(path, bytes);
        flitzzip::GzipInputStream input(path);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()), "hello");
        input.finish();
        input.finish();
        REQUIRE_EQ(input.input_bytes(), bytes.size());
        REQUIRE_EQ(input.output_bytes(), 5U);
        REQUIRE_EQ(input.compressed_payload_bytes(), 10U);
        REQUIRE_EQ(input.compressed_payload_read_bytes(), 10U);
    }
    std::filesystem::remove_all(root);
}

// Purpose: Detect corruption of every header region covered by FHCRC before accepting the member.
// Inputs: Changed timestamp, extra data, filename, comment and both checksum bytes, with a valid payload CRC.
// Outputs: Every mutation is rejected; a subsequent valid member still decodes correctly.
TEST_CASE(gzip_header_crc_rejects_each_covered_region) {
    const auto root = test_temp_dir("gzip-header-corruption");
    const auto path = root / "fixture.gz";
    const auto valid = gzip_header_fixture(30U);
    for (const auto index : {4U, 12U, 20U, 35U, 40U, 41U}) {
        auto corrupted = valid;
        corrupted[index] ^= 1U;
        require_gzip_header_rejected(path, corrupted);
    }
    write_gzip_header_fixture(path, valid);
    {
        flitzzip::GzipInputStream input(path);
        REQUIRE_EQ(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()), "hello");
    }
    std::filesystem::remove_all(root);
}

// Purpose: Refuse headers that overlap their trailer or rely on unterminated metadata.
// Inputs: Invalid magic/method/reserved flags, excessive extra length, missing terminators and a short checksum.
// Outputs: Every malformed stream throws without allocating from untrusted header lengths.
TEST_CASE(gzip_header_rejects_malformed_bounds_and_flags) {
    const auto root = test_temp_dir("gzip-header-bounds");
    const auto path = root / "fixture.gz";
    const auto valid = gzip_header_fixture(0U);
    for (const auto index : {0U, 1U, 2U, 3U}) {
        auto invalid = valid;
        invalid[index] = 0xE0U;
        require_gzip_header_rejected(path, invalid);
    }
    auto extra = gzip_header_fixture(4U);
    extra[10] = 255U;
    extra[11] = 255U;
    require_gzip_header_rejected(path, extra);
    for (const auto flags : {2U, 4U, 8U, 16U}) {
        auto invalid = valid;
        invalid[3] = static_cast<unsigned char>(flags);
        invalid.resize(19U, 0U);
        invalid[10] = 255U;
        require_gzip_header_rejected(path, invalid);
    }
    for (std::size_t size = 0; size < 18U; ++size) {
        require_gzip_header_rejected(path, std::span(valid).first(size));
    }
    std::filesystem::remove_all(root);
}

// The first trailer straddles the 64 KiB input boundary. The last member's
// optional fields consume another window and have their own header checksum.
TEST_CASE(gzip_concatenated_members_share_a_forward_stream) {
    const auto root = test_temp_dir("gzip-concatenated-members");
    const auto path = root / "combined.gz";
    constexpr std::size_t extra_bytes = 65510U;
    auto encoded = gzip_header_fixture(4U, extra_bytes);
    REQUIRE_EQ(encoded.size() - 8U, 65532U);
    encoded.insert(encoded.end(), kEmptyGzipMember.begin(), kEmptyGzipMember.end());
    const auto last = gzip_header_fixture(31U, 65535U);
    encoded.insert(encoded.end(), last.begin(), last.end());
    write_gzip_header_fixture(path, encoded);

    flitzzip::GzipInputStream input(path);
    std::ostringstream decoded;
    REQUIRE_EQ(input.transfer_to(decoded, 64U), 5U);
    const auto first_read = input.compressed_payload_read_bytes();
    REQUIRE_TRUE(first_read < input.compressed_payload_bytes());
    REQUIRE_EQ(input.transfer_to(decoded, 64U), 5U);
    REQUIRE_EQ(input.transfer_to(decoded, 64U), 0U);
    input.finish();
    input.finish();
    REQUIRE_EQ(decoded.str(), "hellohello");
    REQUIRE_EQ(input.input_bytes(), encoded.size());
    REQUIRE_EQ(input.output_bytes(), 10U);
    const auto compressed_extent = encoded.size() - (12U + extra_bytes) - 8U;
    REQUIRE_EQ(input.compressed_payload_bytes(), compressed_extent);
    REQUIRE_EQ(input.compressed_payload_read_bytes(), compressed_extent);
}

// A valid prefix and suffix do not hide an ordinary integrity error in the middle.
TEST_CASE(gzip_concatenated_members_require_each_integrity_check) {
    const auto root = test_temp_dir("gzip-middle-member-checks");
    const auto path = root / "combined.gz";
    const auto destination = root / "restore";
    std::filesystem::create_directory(destination);
    const auto target = destination / "combined";
    std::ofstream(target, std::ios::binary) << "previous";
    const auto first = gzip_header_fixture(0U);
    const auto middle = gzip_header_fixture(2U);
    const std::array failures{std::pair{std::size_t{10U}, "Gzip header CRC mismatch"},
                              std::pair{middle.size() - 8U, "Gzip CRC32 verification failed"},
                              std::pair{middle.size() - 4U, "Gzip uncompressed-size verification failed"}};
    for (const auto& [offset, expected] : failures) {
        auto encoded = first;
        encoded.insert(encoded.end(), middle.begin(), middle.end());
        encoded.insert(encoded.end(), first.begin(), first.end());
        encoded[first.size() + offset] ^= 1U;
        write_gzip_header_fixture(path, encoded);
        bool rejected = false;
        try {
            (void)flitzzip::extract_gzip_file(path, destination, true);
        } catch (const flitzzip::ArchiveError& error) {
            REQUIRE_EQ(std::string(error.what()), expected);
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(target), "previous");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
    }
    auto encoded = first;
    encoded.insert(encoded.end(), middle.begin(), middle.end());
    encoded.insert(encoded.end(), first.begin(), first.end());
    write_gzip_header_fixture(path, encoded);
    REQUIRE_EQ(flitzzip::extract_gzip_file(path, destination, true).entries, 1U);
    REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(target), "hellohellohello");
}

// Empty Gzip members produce no decoded progress. The original stateful
// callback still gets a checkpoint before the next physical input window.
TEST_CASE(gzip_empty_members_keep_readback_and_restore_cancellable) {
    const auto root = test_temp_dir("gzip-empty-member-checkpoints");
    const auto path = root / "combined.gz";
    const auto destination = root / "restore";
    std::filesystem::create_directory(destination);
    const auto target = destination / "combined";
    std::ofstream(target, std::ios::binary) << "previous";

    std::vector<unsigned char> encoded;
    for (unsigned index = 0U; index < 3500U; ++index) {
        encoded.insert(encoded.end(), kEmptyGzipMember.begin(), kEmptyGzipMember.end());
    }
    const auto payload = gzip_header_fixture(0U);
    encoded.insert(encoded.end(), payload.begin(), payload.end());
    write_gzip_header_fixture(path, encoded);

    struct Observer {
        flitzzip::OperationKind operation;
        unsigned calls = 0U;
        void operator()(const flitzzip::ProgressSnapshot& status) {
            REQUIRE_EQ(status.operation, operation);
            REQUIRE_EQ(status.processed_bytes, 0U);
            REQUIRE_EQ(status.completed_entries, 0U);
            if (++calls == 2U) {
                throw std::ios_base::failure("Gzip observer cancelled");
            }
        }
    };
    const auto verify = flitzzip::archive_verifier_for(flitzzip::ArchiveFormat::Gzip);
    REQUIRE_TRUE(verify != nullptr);
    for (const auto operation : {flitzzip::OperationKind::Verify, flitzzip::OperationKind::Extract}) {
        const flitzzip::ProgressCallback observer = Observer{.operation = operation};
        bool cancelled = false;
        try {
            if (operation == flitzzip::OperationKind::Verify) {
                (void)verify(path, {}, observer);
            } else {
                (void)flitzzip::extract_gzip_file(path, destination, true, observer);
            }
        } catch (const std::ios_base::failure& error) {
            REQUIRE_TRUE(std::string_view(error.what()).starts_with("Gzip observer cancelled"));
            cancelled = true;
        }
        REQUIRE_TRUE(cancelled);
        REQUIRE_EQ(observer.target<Observer>()->calls, 2U);
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(target), "previous");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 1);
    }
    REQUIRE_EQ(verify(path, {}, {}).output_bytes, 5U);
    REQUIRE_EQ(flitzzip::extract_gzip_file(path, destination, true).output_bytes, 5U);
    REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(target), "hello");
}

namespace {

// Purpose: Distinguish the size-trailer grammar refusal from CRC, transport and unrelated exceptions.
// Inputs: One synchronous decoder or public extraction action. Outputs: Exact ArchiveError, never success.
template <typename Operation> void require_gzip_isize_error(Operation&& operation) {
    bool rejected = false;
    try {
        operation();
    } catch (const flitzzip::ArchiveError& error) {
        REQUIRE_EQ(std::string(error.what()), "Gzip uncompressed-size verification failed");
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Purpose: Prove a real size mismatch remains terminal without modifying caller bytes after refusal.
// Inputs: Malformed complete member and whether the caller first consumes its legal five-byte prefix.
// Outputs: Exact prefix/canaries, sticky ordinary read and finish refusal, with decoded accounting bounded at five.
void require_gzip_isize_terminal(const std::filesystem::path& path, bool read_first) {
    flitzzip::GzipInputStream input(path);
    std::array<char, 11> destination{};
    destination.fill('Z');
    if (read_first) {
        input.read(destination.data() + 3, 5);
        REQUIRE_EQ(input.gcount(), 5);
        REQUIRE_EQ(std::string(destination.data() + 3, 5), "hello");
        REQUIRE_EQ(destination, (std::array<char, 11>{'Z', 'Z', 'Z', 'h', 'e', 'l', 'l', 'o', 'Z', 'Z', 'Z'}));
        REQUIRE_EQ(input.output_bytes(), 5U);
        REQUIRE_TRUE(input.good());
    }
    const auto accepted = destination;
    if (read_first) {
        require_gzip_isize_error([&] { input.read(destination.data() + 3, 1); });
        REQUIRE_TRUE(input.bad());
    } else {
        require_gzip_isize_error([&] { input.finish(); });
    }
    REQUIRE_EQ(destination, accepted);
    REQUIRE_EQ(input.output_bytes(), 5U);
    for (int attempt = 0; attempt < 2; ++attempt) {
        input.clear();
        require_gzip_isize_error([&] { input.read(destination.data() + 3, 1); });
        REQUIRE_TRUE(input.bad());
        REQUIRE_EQ(destination, accepted);
        input.clear();
        require_gzip_isize_error([&] { input.finish(); });
        REQUIRE_EQ(destination, accepted);
        REQUIRE_EQ(input.output_bytes(), 5U);
    }
    REQUIRE_EQ(destination.front(), 'Z');
    REQUIRE_EQ(destination.back(), 'Z');
}

// Purpose: Change only the independent complete member's ISIZE field while preserving its DEFLATE and CRC bytes.
// Inputs: Original literal "hello" frame and one wrong modulo-32-bit length.
// Outputs: A complete equally sized wire fixture; no production writer or decoder constructs the oracle.
std::vector<unsigned char> gzip_wrong_isize_fixture(const std::vector<unsigned char>& valid, std::uint32_t size) {
    REQUIRE_EQ(valid.size(), 28U);
    auto damaged = valid;
    for (unsigned byte = 0; byte < 4U; ++byte)
        damaged[damaged.size() - 4U + byte] = static_cast<unsigned char>((size >> (byte * 8U)) & 255U);
    REQUIRE_TRUE(std::equal(valid.begin(), valid.end() - 4, damaged.begin()));
    return damaged;
}

// Purpose: Confirm normal complete decoding after the failed reader has released its native source owners.
// Inputs: Same owned path and independent complete valid frame. Outputs: Exact caller bytes, canaries and counters.
void require_gzip_isize_valid_reuse(const std::filesystem::path& path, const std::vector<unsigned char>& valid) {
    write_gzip_header_fixture(path, valid);
    {
        flitzzip::GzipInputStream input(path);
        std::array<char, 11> destination{};
        destination.fill('Z');
        input.read(destination.data() + 3, 5);
        REQUIRE_EQ(input.gcount(), 5);
        REQUIRE_EQ(std::string(destination.data() + 3, 5), "hello");
        REQUIRE_EQ(destination, (std::array<char, 11>{'Z', 'Z', 'Z', 'h', 'e', 'l', 'l', 'o', 'Z', 'Z', 'Z'}));
        REQUIRE_EQ(destination.front(), 'Z');
        REQUIRE_EQ(destination.back(), 'Z');
        REQUIRE_EQ(input.peek(), std::char_traits<char>::eof());
        input.finish();
        input.finish();
        REQUIRE_EQ(input.input_bytes(), valid.size());
        REQUIRE_EQ(input.output_bytes(), 5U);
    }
    DWORD error = ERROR_SUCCESS;
    REQUIRE_TRUE(flitzzip_test::source_writer_available(path, error));
    REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(path),
               std::string(reinterpret_cast<const char*>(valid.data()), valid.size()));
}

}  // namespace

// Purpose: Reject incorrect modulo-size trailers even when the entire payload and CRC remain valid.
// Inputs: Independent stored-DEFLATE "hello" frame with four wrong ISIZE values and both reader entry routes.
// Outputs: Terminal exact rejection, preserved caller buffers/source bytes, native owner release and valid reuse.
TEST_CASE(gzip_isize_mismatch_is_terminal_and_preserves_caller_buffers) {
    const auto root = test_temp_dir("gzip-isize-terminal");
    const auto path = root / "fixture.gz";
    const auto valid = gzip_header_fixture(0U);
    require_gzip_isize_valid_reuse(path, valid);
    for (const std::uint32_t wrong_size : {0U, 4U, 6U, 0xffffffffU}) {
        const auto damaged = gzip_wrong_isize_fixture(valid, wrong_size);
        for (const bool read_first : {false, true}) {
            write_gzip_header_fixture(path, damaged);
            require_gzip_isize_terminal(path, read_first);
            REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(path),
                       std::string(reinterpret_cast<const char*>(damaged.data()), damaged.size()));
            DWORD error = ERROR_SUCCESS;
            REQUIRE_TRUE(flitzzip_test::source_writer_available(path, error));
            require_gzip_isize_valid_reuse(path, valid);
        }
    }
}

// Purpose: Preserve caller-owned publication targets when a valid payload has an invalid size trailer.
// Inputs: Independently framed complete stream, existing member/sibling bytes and four isolated ISIZE mutations.
// Outputs: No partial publication/debris, exact source bytes and successful same-destination extraction afterward.
TEST_CASE(gzip_isize_mismatch_preserves_publication_target_then_recovers) {
    const auto root = test_temp_dir("gzip-isize-publication");
    const auto path = root / "fixture.gz";
    const auto valid = gzip_header_fixture(0U);
    for (const std::uint32_t wrong_size : {0U, 4U, 6U, 0xffffffffU}) {
        const auto destination = root / std::to_string(wrong_size);
        std::filesystem::create_directory(destination);
        std::ofstream(destination / "fixture", std::ios::binary) << "preserve caller target";
        std::ofstream(destination / "sibling.txt", std::ios::binary) << "unrelated owner";
        const auto damaged = gzip_wrong_isize_fixture(valid, wrong_size);
        write_gzip_header_fixture(path, damaged);
        require_gzip_isize_error([&] { (void)flitzzip::extract_gzip_file(path, destination, true); });
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(destination / "fixture"), "preserve caller target");
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(destination / "sibling.txt"), "unrelated owner");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 2);
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(path),
                   std::string(reinterpret_cast<const char*>(damaged.data()), damaged.size()));
        DWORD error = ERROR_SUCCESS;
        REQUIRE_TRUE(flitzzip_test::source_writer_available(path, error));
        write_gzip_header_fixture(path, valid);
        const auto stats = flitzzip::extract_gzip_file(path, destination, true);
        REQUIRE_EQ(stats.entries, 1U);
        REQUIRE_EQ(stats.output_bytes, 5U);
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(destination / "fixture"), "hello");
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(destination / "sibling.txt"), "unrelated owner");
        REQUIRE_EQ(
            std::distance(std::filesystem::directory_iterator(destination), std::filesystem::directory_iterator{}), 2);
        REQUIRE_TRUE(flitzzip_test::source_writer_available(path, error));
        REQUIRE_EQ(flitzzip_test::source_session_fixture_bytes(path),
                   std::string(reinterpret_cast<const char*>(valid.data()), valid.size()));
    }
}

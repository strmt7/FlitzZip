#include "test_util.hpp"

#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"
#include "core/result.hpp"
#include "core/archive_index.hpp"
#include "core/resource_limits.hpp"

#include <array>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

// Purpose: Write a small binary fixture for archive-format detection tests.
// Inputs: `path` is the fixture location and `bytes` is the exact payload.
// Outputs: Creates or replaces the fixture file; propagates incomplete writes and close failures.
void write_fixture(const std::filesystem::path& path, std::span<const unsigned char> bytes) {
    std::ofstream output(path, std::ios::binary);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();
}

// Purpose: Write a small text fixture for archive-format detection tests.
// Inputs: `path` is the fixture location and `text` is the exact payload.
// Outputs: Creates or replaces the fixture file; propagates incomplete writes and close failures.
void write_text_fixture(const std::filesystem::path& path, const std::string& text) {
    std::ofstream output(path, std::ios::binary);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    output.close();
}

// Purpose: Write a minimal native archive shell for format-detection tests.
// Inputs: `path` is the fixture location, `version` is readable, and `prefix` mimics encoded payload bytes.
// Outputs: Creates a zero-entry FLZIP-shaped file with valid index/footer magic.
void write_minimal_flzip_fixture(const std::filesystem::path& path, std::uint32_t version = flitzzip::kFlitzZipVersion,
                                 std::span<const unsigned char> prefix = {}) {
    std::ofstream output(path, std::ios::binary);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    if (!prefix.empty()) {
        output.write(reinterpret_cast<const char*>(prefix.data()), static_cast<std::streamsize>(prefix.size()));
    }
    const auto index_offset = static_cast<std::uint64_t>(output.tellp());
    flitzzip::write_u32(output, flitzzip::kFlitzZipMagic);
    flitzzip::write_u32(output, version);
    flitzzip::write_u32(output, 0U);
    const auto index_size = static_cast<std::uint64_t>(output.tellp()) - index_offset;
    flitzzip::write_u32(output, flitzzip::kFlitzZipFooterMagic);
    flitzzip::write_u32(output, version);
    flitzzip::write_u64(output, index_offset);
    flitzzip::write_u64(output, index_size);
    output.close();
}

// Purpose: Update a CRC-16/XMODEM register for MacBinary format-detection fixtures.
// Inputs: `crc` is the mutable register and `byte` is the next header byte.
// Outputs: Mutates `crc`.
void update_crc16_xmodem(std::uint16_t& crc, std::uint8_t byte) {
    crc = static_cast<std::uint16_t>(crc ^ (static_cast<std::uint16_t>(byte) << 8U));
    for (std::uint8_t bit = 0; bit < 8U; ++bit) {
        if ((crc & 0x8000U) != 0U) {
            crc = static_cast<std::uint16_t>((crc << 1U) ^ 0x1021U);
        } else {
            crc = static_cast<std::uint16_t>(crc << 1U);
        }
    }
}

// Purpose: Create a minimal MacBinary II header fixture for format-detection tests.
// Inputs: `path` is the fixture location.
// Outputs: Writes one 128-byte MacBinary II header with a valid CRC and zero-length forks.
void write_minimal_macbinary_fixture(const std::filesystem::path& path) {
    std::array<unsigned char, 128> header{};
    constexpr std::string_view name = "payload.txt";
    header[1] = static_cast<unsigned char>(name.size());
    for (std::size_t i = 0; i < name.size(); ++i) {
        header[2U + i] = static_cast<unsigned char>(name[i]);
    }
    header[122] = 0x81U;
    header[123] = 0x81U;
    std::uint16_t crc = 0;
    for (std::size_t i = 0; i < 124U; ++i) {
        update_crc16_xmodem(crc, static_cast<std::uint8_t>(header[i]));
    }
    header[124] = static_cast<unsigned char>((crc >> 8U) & 0xFFU);
    header[125] = static_cast<unsigned char>(crc & 0xFFU);
    write_fixture(path, header);
}

// Purpose: Return a lowercase copy for display-label policy tests.
// Inputs: `text` is ASCII registry metadata.
// Outputs: Returns a lowercase string for case-insensitive substring checks.
std::string lowercase_ascii(std::string_view text) {
    std::string lowered(text);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return lowered;
}

}  // namespace

// Purpose: Keep the renamed native format byte-compatible with an independently specified predecessor archive.
// Inputs: Literal version-one index/footer bytes, tested under both filename extensions.
// Outputs: Fails if detection, parsing, the public token, or default extension changes the compatibility contract.
TEST_CASE(flzip_rename_preserves_existing_archive_bytes) {
    constexpr std::array<unsigned char, 36> legacy_empty_archive{'S', 'U', 'Z', 'P', 1,  0, 0, 0, 0, 0, 0, 0,
                                                                 'S', 'U', 'Z', 'F', 1,  0, 0, 0, 0, 0, 0, 0,
                                                                 0,   0,   0,   0,   12, 0, 0, 0, 0, 0, 0, 0};
    const auto root = test_temp_dir("flzip_rename");
    for (const auto* filename : {"existing.suzip", "renamed.flzip"}) {
        const auto path = root / filename;
        write_fixture(path, legacy_empty_archive);
        REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::FlitzZip);
        std::ifstream input(path, std::ios::binary);
        const auto index = flitzzip::read_archive_index(input);
        REQUIRE_EQ(index.version, 1U);
        REQUIRE_TRUE(index.entries.empty());
    }
    REQUIRE_EQ(flitzzip::parse_archive_format_token("flzip").value(), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("FLZIP").value(), flitzzip::ArchiveFormat::FlitzZip);
    std::filesystem::remove_all(root);
}

// Purpose: Prevent an impossible native footer from overriding a recognizable leading format signature.
// Inputs: Literal version-one native framing after a Gzip marker, then independently mutated footer extents.
// Outputs: Valid native framing wins; every invalid extent or magic falls back to the leading Gzip signature.
TEST_CASE(archive_format_native_footer_extents_do_not_mask_other_signatures) {
    const auto root = test_temp_dir("archive-format-footer-extents");
    const auto path = root / "candidate.data";
    constexpr std::array<unsigned char, 40> valid{0x1F, 0x8B, 0,   0,   'S', 'U', 'Z', 'P', 1, 0, 0, 0, 0, 0,
                                                  0,    0,    'S', 'U', 'Z', 'F', 1,   0,   0, 0, 4, 0, 0, 0,
                                                  0,    0,    0,   0,   12,  0,   0,   0,   0, 0, 0, 0};
    write_fixture(path, valid);
    REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::FlitzZip);
    struct Mutation {
        std::size_t field_offset;
        std::uint64_t value;
    };
    const Mutation mutations[] = {
        {32U, 11U}, {32U, flitzzip::kMaxArchiveIndexBytes + 1U}, {24U, 41U}, {32U, 17U}, {24U, 5U}, {24U, 0U}};
    for (const auto& mutation : mutations) {
        auto bytes = valid;
        for (unsigned shift = 0; shift < 64U; shift += 8U) {
            bytes[mutation.field_offset + shift / 8U] = static_cast<unsigned char>((mutation.value >> shift) & 0xFFU);
        }
        write_fixture(path, bytes);
        REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::Gzip);
    }
    for (const std::size_t offset : {4U, 16U, 20U}) {
        auto bytes = valid;
        bytes[offset] = 0;
        write_fixture(path, bytes);
        REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::Gzip);
    }
    write_fixture(path, valid);
    REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::FlitzZip);
    std::filesystem::remove_all(root);
}

// Purpose: Keep CRLF transfer probes distinct and avoid inferring XXencode from a header with no encoded row.
// Inputs: Plain UUencode and XXencode transfer headers under an unrelated extension, including a header-only source.
// Outputs: The two alphabets retain their format identities; the incomplete header is only a UUencode candidate.
TEST_CASE(archive_format_transfer_probes_handle_crlf_and_header_only_input) {
    const auto root = test_temp_dir("archive-format-transfer-lines");
    const auto path = root / "candidate.data";
    write_text_fixture(path, "begin 644 payload.txt\r\n`\r\nend\r\n");
    REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::Uue);
    write_text_fixture(path, "begin 644 payload.txt\r\n+\r\nend\r\n");
    REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::Xxe);
    write_text_fixture(path, "begin 644 payload.txt\r\n");
    REQUIRE_EQ(flitzzip::detect_archive_format(path), flitzzip::ArchiveFormat::Uue);
    std::filesystem::remove_all(root);
}

// Purpose: Recognize registered extensions without converting a Unicode basename through the ANSI code page.
// Inputs: Every extension row in lowercase and uppercase below a CJK/supplementary-plane filename.
// Outputs: Requires identical extension/display handling for both spellings; generic .bin still needs magic.
TEST_CASE(archive_format_unicode_filename_extensions) {
    for (const auto& row : flitzzip::archive_format_extension_registry()) {
        std::string extension(row.extension);
        for (const bool uppercase : {false, true}) {
            if (uppercase) {
                std::ranges::transform(extension, extension.begin(), [](unsigned char ch) {
                    return static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - ('a' - 'A') : ch);
                });
            }
            const auto name =
                std::u8string(u8"\u65e5\u672c-\U0001f4c1") + std::u8string(extension.begin(), extension.end());
            const std::filesystem::path path(name);
            const auto expected =
                std::string_view(row.extension) == ".bin" ? flitzzip::ArchiveFormat::Unknown : row.format;
            REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(path), expected);
            REQUIRE_EQ(std::string_view(flitzzip::archive_format_extension_info_for_path(row.format, path).extension),
                       std::string_view(row.extension));
        }
    }
}

TEST_CASE(archive_format_detects_real_archive_extensions) {
    const auto root = test_temp_dir("archive-format-extensions");
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.flzip"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.zip"), flitzzip::ArchiveFormat::Zip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.zipx"), flitzzip::ArchiveFormat::Zipx);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.7z"), flitzzip::ArchiveFormat::SevenZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.rar"), flitzzip::ArchiveFormat::Rar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tar"), flitzzip::ArchiveFormat::Tar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tar.gz"), flitzzip::ArchiveFormat::TarGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tgz"), flitzzip::ArchiveFormat::TarGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tar.bz2"), flitzzip::ArchiveFormat::TarBzip2);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tbz"), flitzzip::ArchiveFormat::TarBzip2);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tar.xz"), flitzzip::ArchiveFormat::TarXz);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.txz"), flitzzip::ArchiveFormat::TarXz);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tar.lz"), flitzzip::ArchiveFormat::TarLzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.tlz"), flitzzip::ArchiveFormat::TarLzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.cpio.gz"), flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.cpgz"), flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.lzma"), flitzzip::ArchiveFormat::Lzma);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.lz"), flitzzip::ArchiveFormat::Lzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.Z"), flitzzip::ArchiveFormat::UnixCompress);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.b64"), flitzzip::ArchiveFormat::Base64);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.cab"), flitzzip::ArchiveFormat::Cab);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.iso"), flitzzip::ArchiveFormat::Iso);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.ar"), flitzzip::ArchiveFormat::Ar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.arj"), flitzzip::ArchiveFormat::Arj);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.arc"), flitzzip::ArchiveFormat::Arc);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.ark"), flitzzip::ArchiveFormat::Arc);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.hqx"), flitzzip::ArchiveFormat::Hqx);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.macbin"), flitzzip::ArchiveFormat::MacBinary);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.xxe"), flitzzip::ArchiveFormat::Xxe);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.uue"), flitzzip::ArchiveFormat::Uue);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.uu"), flitzzip::ArchiveFormat::Uue);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.lzh"), flitzzip::ArchiveFormat::Lha);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.wim"), flitzzip::ArchiveFormat::Wim);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.swm"), flitzzip::ArchiveFormat::SplitWim);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.xar"), flitzzip::ArchiveFormat::Xar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "sample.deb"), flitzzip::ArchiveFormat::Deb);
}

TEST_CASE(archive_format_detects_real_archive_magic_bytes) {
    const auto root = test_temp_dir("archive-format-magic");
    write_fixture(root / "zip.bin", std::array<unsigned char, 4>{'P', 'K', 0x03, 0x04});
    write_fixture(root / "zipx.zipx", std::array<unsigned char, 4>{'P', 'K', 0x03, 0x04});
    write_fixture(root / "seven.bin", std::array<unsigned char, 6>{0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C});
    write_fixture(root / "rar.bin", std::array<unsigned char, 7>{'R', 'a', 'r', '!', 0x1A, 0x07, 0x00});
    write_fixture(root / "gz.bin", std::array<unsigned char, 2>{0x1F, 0x8B});
    write_fixture(root / "package.cpgz", std::array<unsigned char, 2>{0x1F, 0x8B});
    write_fixture(root / "unix-compress.bin", std::array<unsigned char, 3>{0x1F, 0x9D, 0x90});
    const auto b64_begin = std::array<unsigned char, 38>{
        'b', 'e', 'g', 'i', 'n', '-', 'b', 'a', 's', 'e',  '6', '4', ' ', '6', '4', '4', ' ', 'p', 'a',
        'y', 'l', 'o', 'a', 'd', '.', 't', 'x', 't', '\n', 'U', '2', 'F', 'm', 'Z', 'Q', '=', '=', '\n'};
    write_fixture(root / "base64.bin", b64_begin);
    write_fixture(root / "bz2.bin", std::array<unsigned char, 3>{'B', 'Z', 'h'});
    write_fixture(root / "xz.bin", std::array<unsigned char, 6>{0xFD, '7', 'z', 'X', 'Z', 0x00});
    write_fixture(root / "lz.bin", std::array<unsigned char, 6>{'L', 'Z', 'I', 'P', 1, 20});
    write_fixture(root / "logs.tar.lz", std::array<unsigned char, 6>{'L', 'Z', 'I', 'P', 1, 20});
    write_fixture(root / "zst.bin", std::array<unsigned char, 4>{0x28, 0xB5, 0x2F, 0xFD});
    write_fixture(root / "cab.bin", std::array<unsigned char, 4>{'M', 'S', 'C', 'F'});
    write_fixture(root / "ar.bin", std::array<unsigned char, 8>{'!', '<', 'a', 'r', 'c', 'h', '>', '\n'});
    write_fixture(root / "arj.bin", std::array<unsigned char, 4>{0x60, 0xEA, 0x00, 0x00});
    write_fixture(root / "arc.arc", std::array<unsigned char, 2>{0x1A, 0x00});
    write_text_fixture(root / "hqx.bin", "(This file must be converted with BinHex 4.0)\n:abc:\n");
    write_minimal_macbinary_fixture(root / "macbinary.bin");
    write_fixture(root / "rpm.bin", std::array<unsigned char, 4>{0xED, 0xAB, 0xEE, 0xDB});
    write_fixture(root / "wim.bin", std::array<unsigned char, 8>{'M', 'S', 'W', 'I', 'M', 0x00, 0x00, 0x00});
    write_fixture(root / "xar.bin", std::array<unsigned char, 4>{'x', 'a', 'r', '!'});
    write_minimal_flzip_fixture(root / "renamed-native.bin");
    write_minimal_flzip_fixture(root / "renamed-native-v4.bin", 4U);
    write_minimal_flzip_fixture(root / "renamed-native-v5.bin", 5U);
    const std::array<unsigned char, 4> zstd_magic{0x28, 0xB5, 0x2F, 0xFD};
    write_minimal_flzip_fixture(root / "native-zstd.flzip", 6U, zstd_magic);
    write_minimal_flzip_fixture(root / "renamed-native-zstd.bin", 6U, zstd_magic);
    write_minimal_flzip_fixture(root / "renamed-native-zstd.zst", 6U, zstd_magic);
    const auto uue_begin = std::array<unsigned char, 24>{'b', 'e', 'g', 'i', 'n', ' ', '6', '4', '4', ' ',  'p', 'a',
                                                         'y', 'l', 'o', 'a', 'd', '.', 't', 'x', 't', '\n', '`', '\n'};
    write_fixture(root / "uue.bin", uue_begin);
    const auto xxe_begin = std::array<unsigned char, 24>{'b', 'e', 'g', 'i', 'n', ' ', '6', '4', '4', ' ',  'p', 'a',
                                                         'y', 'l', 'o', 'a', 'd', '.', 't', 'x', 't', '\n', '+', '\n'};
    write_fixture(root / "xxe.bin", xxe_begin);

    REQUIRE_EQ(flitzzip::detect_archive_format(root / "zip.bin"), flitzzip::ArchiveFormat::Zip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "zipx.zipx"), flitzzip::ArchiveFormat::Zipx);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "seven.bin"), flitzzip::ArchiveFormat::SevenZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "rar.bin"), flitzzip::ArchiveFormat::Rar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "gz.bin"), flitzzip::ArchiveFormat::Gzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "package.cpgz"), flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "unix-compress.bin"), flitzzip::ArchiveFormat::UnixCompress);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "base64.bin"), flitzzip::ArchiveFormat::Base64);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "bz2.bin"), flitzzip::ArchiveFormat::Bzip2);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "xz.bin"), flitzzip::ArchiveFormat::Xz);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "lz.bin"), flitzzip::ArchiveFormat::Lzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "logs.tar.lz"), flitzzip::ArchiveFormat::TarLzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "zst.bin"), flitzzip::ArchiveFormat::Zstd);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "cab.bin"), flitzzip::ArchiveFormat::Cab);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "ar.bin"), flitzzip::ArchiveFormat::Ar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "arj.bin"), flitzzip::ArchiveFormat::Arj);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "arc.arc"), flitzzip::ArchiveFormat::Arc);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "hqx.bin"), flitzzip::ArchiveFormat::Hqx);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "macbinary.bin"), flitzzip::ArchiveFormat::MacBinary);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "rpm.bin"), flitzzip::ArchiveFormat::Rpm);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "wim.bin"), flitzzip::ArchiveFormat::Wim);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "xar.bin"), flitzzip::ArchiveFormat::Xar);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "renamed-native.bin"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "renamed-native-v4.bin"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "renamed-native-v5.bin"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "native-zstd.flzip"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "renamed-native-zstd.bin"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "renamed-native-zstd.zst"), flitzzip::ArchiveFormat::FlitzZip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "xxe.bin"), flitzzip::ArchiveFormat::Xxe);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "uue.bin"), flitzzip::ArchiveFormat::Uue);

    write_fixture(root / "package.deb", std::array<unsigned char, 8>{'!', '<', 'a', 'r', 'c', 'h', '>', '\n'});
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "package.deb"), flitzzip::ArchiveFormat::Deb);
}

TEST_CASE(archive_format_does_not_false_positive_zip_based_containers) {
    const auto root = test_temp_dir("archive-format-excluded-aliases");
    // Guardrail: ZIP-magic document containers are not archive formats in FlitzZip.
    write_fixture(root / "document.docx", std::array<unsigned char, 4>{'P', 'K', 0x03, 0x04});

    REQUIRE_TRUE(!flitzzip::parse_archive_format_token("docx").has_value());
    REQUIRE_TRUE(!flitzzip::parse_archive_format_token("pptx").has_value());
    REQUIRE_TRUE(!flitzzip::parse_archive_format_token("xlsx").has_value());
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "document.docx"), flitzzip::ArchiveFormat::Unknown);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("tar").value(), flitzzip::ArchiveFormat::Tar);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("tgz").value(), flitzzip::ArchiveFormat::TarGzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("tbz").value(), flitzzip::ArchiveFormat::TarBzip2);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("txz").value(), flitzzip::ArchiveFormat::TarXz);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("tlz").value(), flitzzip::ArchiveFormat::TarLzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("tzst").value(), flitzzip::ArchiveFormat::TarZstd);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("cpio.gz").value(), flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("cpgz").value(), flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("gzip").value(), flitzzip::ArchiveFormat::Gzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("bzip2").value(), flitzzip::ArchiveFormat::Bzip2);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("lzma").value(), flitzzip::ArchiveFormat::Lzma);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("lzip").value(), flitzzip::ArchiveFormat::Lzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("lz").value(), flitzzip::ArchiveFormat::Lzip);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("zstd").value(), flitzzip::ArchiveFormat::Zstd);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("zipx").value(), flitzzip::ArchiveFormat::Zipx);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("compress").value(), flitzzip::ArchiveFormat::UnixCompress);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("unix-compress").value(), flitzzip::ArchiveFormat::UnixCompress);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("b64").value(), flitzzip::ArchiveFormat::Base64);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("base64").value(), flitzzip::ArchiveFormat::Base64);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("xxe").value(), flitzzip::ArchiveFormat::Xxe);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("xxencode").value(), flitzzip::ArchiveFormat::Xxe);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("uu").value(), flitzzip::ArchiveFormat::Uue);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("uuencode").value(), flitzzip::ArchiveFormat::Uue);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("arj").value(), flitzzip::ArchiveFormat::Arj);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("arc").value(), flitzzip::ArchiveFormat::Arc);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("ark").value(), flitzzip::ArchiveFormat::Arc);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("hqx").value(), flitzzip::ArchiveFormat::Hqx);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("binhex").value(), flitzzip::ArchiveFormat::Hqx);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("binhex4").value(), flitzzip::ArchiveFormat::Hqx);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("binhex40").value(), flitzzip::ArchiveFormat::Hqx);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("macbinary").value(), flitzzip::ArchiveFormat::MacBinary);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("macbin").value(), flitzzip::ArchiveFormat::MacBinary);
    REQUIRE_EQ(flitzzip::parse_archive_format_token("swm").value(), flitzzip::ArchiveFormat::SplitWim);
}

// Purpose: Keep advertised format tokens unambiguous without confusing recognition with operation support.
// Inputs: The public key-list API with and without automatic detection; independently specified canonical tokens.
// Outputs: Exact delimiter/order contracts, parseable names and explicit unsupported-format capability checks.
TEST_CASE(archive_format_key_list_distinguishes_registered_keys_from_capabilities) {
    constexpr std::string_view expected =
        "flzip, zip, zipx, 7z, rar, tar, tar.gz, tar.bz2, tar.xz, tar.lz, tar.zst, gz, z, b64, bz2, xz, "
        "lzma, lz, zst, cab, iso, cpio, cpio.gz, ar, arj, arc, hqx, macbinary, xxe, uue, lha, wim, swm, xar, deb, rpm";
    const auto explicit_keys = flitzzip::archive_format_key_list(false);
    REQUIRE_EQ(explicit_keys, expected);
    REQUIRE_EQ(flitzzip::archive_format_key_list(true), "auto, " + std::string(expected));
    REQUIRE_TRUE(!flitzzip::parse_archive_format_token(explicit_keys).has_value());
    REQUIRE_EQ(flitzzip::parse_archive_format_token("auto").value(), flitzzip::ArchiveFormat::Auto);
    for (const auto token : {"flzip", "rar", "swm", "cab"}) {
        REQUIRE_TRUE(flitzzip::parse_archive_format_token(token).has_value());
    }
    const auto& rar = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Rar);
    REQUIRE_TRUE(!rar.can_create && !rar.can_extract);
    const auto& cab = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Cab);
    REQUIRE_TRUE(!cab.can_create && cab.can_extract);
    REQUIRE_EQ(flitzzip::archive_format_key_list(false), explicit_keys);
}

TEST_CASE(archive_format_display_names_are_precise_user_facing_format_names) {
    for (const auto& info : flitzzip::archive_format_registry()) {
        const auto display_name = lowercase_ascii(info.display_name);
        REQUIRE_TRUE(display_name.find("compatibility") == std::string::npos);
        REQUIRE_TRUE(display_name.find("single file") == std::string::npos);
        REQUIRE_TRUE(display_name.find("encoded file") == std::string::npos);
        REQUIRE_TRUE(display_name.find("stream") == std::string::npos);
        REQUIRE_TRUE(display_name.find(" file") == std::string::npos);
        REQUIRE_TRUE(display_name.find(" files") == std::string::npos);
        REQUIRE_TRUE(display_name.find(", .") == std::string::npos);
    }
    REQUIRE_EQ(std::string(flitzzip::archive_format_info(flitzzip::ArchiveFormat::FlitzZip).display_name),
               std::string("FlitzZip (.flzip)"));
    REQUIRE_EQ(std::string(flitzzip::archive_format_info(flitzzip::ArchiveFormat::TarGzip).display_name),
               std::string("TAR.GZ (.tar.gz)"));
    REQUIRE_EQ(std::string(flitzzip::archive_format_info(flitzzip::ArchiveFormat::Base64).display_name),
               std::string("Base64 (.b64)"));
    REQUIRE_EQ(std::string(flitzzip::archive_format_info(flitzzip::ArchiveFormat::Uue).display_name),
               std::string("UUencode (.uue)"));
}

// Compare the metadata used by desktop choices with the functions the operation router can actually call.
// Auto is a detection policy. It can select an extractor but has no extractor of its own.
TEST_CASE(archive_format_capabilities_match_executable_routes) {
    using flitzzip::ArchiveFormat;
    for (const auto& format : flitzzip::archive_format_registry()) {
        const auto operations = flitzzip::archive_operation_support(format.format);
        if (format.format == ArchiveFormat::Auto || format.format == ArchiveFormat::Unknown) {
            REQUIRE_TRUE(!operations.create && !operations.extract);
            continue;
        }
        REQUIRE_EQ(format.can_create, operations.create);
        REQUIRE_EQ(format.can_extract, operations.extract);
        REQUIRE_TRUE(!operations.verify_after_write || (operations.create && operations.verify));
    }
    for (const auto& extension : flitzzip::archive_format_extension_registry()) {
        const auto operations = flitzzip::archive_operation_support(extension.format);
        REQUIRE_TRUE(!extension.can_create || operations.create);
        REQUIRE_TRUE(!extension.can_extract || operations.extract);
    }
}

TEST_CASE(archive_format_extension_display_names_are_exact_per_extension) {
    for (const auto& info : flitzzip::archive_format_extension_registry()) {
        REQUIRE_TRUE(std::string_view(info.extension).starts_with("."));
        REQUIRE_TRUE(std::string_view(info.display_name).find(", .") == std::string_view::npos);
    }
    REQUIRE_EQ(std::string(flitzzip::archive_format_extension_info_for_extension(".tgz").display_name),
               std::string("TAR.GZ (.tgz)"));
    REQUIRE_EQ(std::string(flitzzip::archive_format_extension_info_for_extension(".zstd").display_name),
               std::string("Zstandard (.zstd)"));
    REQUIRE_EQ(std::string(flitzzip::archive_format_extension_info_for_extension(".ark").display_name),
               std::string("SEA ARC/ARK (.ark)"));
    REQUIRE_EQ(std::string(flitzzip::archive_format_extension_info_for_extension(".uu").display_name),
               std::string("UUencode (.uu)"));
    REQUIRE_EQ(
        std::string(flitzzip::archive_format_extension_info_for_path(flitzzip::ArchiveFormat::MacBinary, "payload.bin")
                        .display_name),
        std::string("MacBinary (.bin)"));
    REQUIRE_EQ(
        std::string(flitzzip::archive_format_extension_info_for_path(flitzzip::ArchiveFormat::Zstd, "payload.data")
                        .display_name),
        std::string("Zstandard (.zst)"));
}

TEST_CASE(archive_format_extension_only_detection_uses_registry_without_magic_probe) {
    const auto root = test_temp_dir("archive-format-extension-only");
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(root / "logs.tar.gz"), flitzzip::ArchiveFormat::TarGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(root / "logs.tgz"), flitzzip::ArchiveFormat::TarGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(root / "payload.Z"), flitzzip::ArchiveFormat::UnixCompress);
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(root / "sample.docx"), flitzzip::ArchiveFormat::Unknown);
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(root / "folder"), flitzzip::ArchiveFormat::Unknown);
}

TEST_CASE(archive_format_transfer_encodings_are_extract_only) {
    const auto& base64 = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Base64);
    const auto& xxe = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Xxe);
    const auto& uue = flitzzip::archive_format_info(flitzzip::ArchiveFormat::Uue);

    REQUIRE_TRUE(!base64.can_create);
    REQUIRE_TRUE(base64.can_extract);
    REQUIRE_TRUE(!xxe.can_create);
    REQUIRE_TRUE(xxe.can_extract);
    REQUIRE_TRUE(!uue.can_create);
    REQUIRE_TRUE(uue.can_extract);
}

// RFC 8878 skippable frames may precede the first ordinary frame. LZ4 uses the same skippable identifiers.
TEST_CASE(archive_format_recognizes_zstd_after_complete_skippable_frames) {
    using flitzzip::ArchiveFormat;
    const auto root = test_temp_dir("zstd-frame-prefix");
    const auto file = root / "download";
    constexpr std::array<unsigned char, 9> empty_zstd{0x28, 0xB5, 0x2F, 0xFD, 0x20, 0, 1, 0, 0};
    std::vector<unsigned char> skipped;
    for (unsigned char kind = 0x50; kind <= 0x5F; ++kind) {
        skipped.insert(skipped.end(), {kind, 0x2A, 0x4D, 0x18, 4, 0, 0, 0, 0x28, 0xB5, 0x2F, 0xFD});
    }
    constexpr std::string_view text_marker = "\nbegin-base64 644 metadata\n";
    skipped.insert(skipped.end(), {0x50, 0x2A, 0x4D, 0x18, static_cast<unsigned char>(text_marker.size()), 0, 0, 0});
    skipped.insert(skipped.end(), text_marker.begin(), text_marker.end());
    skipped.insert(skipped.end(), {0x5F, 0x2A, 0x4D, 0x18, 0, 0, 0, 0});
    write_fixture(file, skipped);
    REQUIRE_EQ(flitzzip::detect_archive_format(file), ArchiveFormat::Unknown);
    auto lz4 = skipped;
    lz4.insert(lz4.end(), {0x04, 0x22, 0x4D, 0x18});
    write_fixture(file, lz4);
    REQUIRE_EQ(flitzzip::detect_archive_format(file), ArchiveFormat::Unknown);
    skipped.insert(skipped.end(), empty_zstd.begin(), empty_zstd.end());
    write_fixture(file, skipped);
    REQUIRE_EQ(flitzzip::detect_archive_format(file), ArchiveFormat::Zstd);
    write_fixture(root / "backup.tar.zst", skipped);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "backup.tar.zst"), ArchiveFormat::TarZstd);

    write_fixture(file, std::array<unsigned char, 5>{0x54, 0x2A, 0x4D, 0x18, 0xFF});
    REQUIRE_EQ(flitzzip::detect_archive_format(file), ArchiveFormat::Unknown);

    std::vector<unsigned char> large{0x50, 0x2A, 0x4D, 0x18, 0, 0, 1, 0};
    large.resize(8U + 65536U);
    large.insert(large.end(), empty_zstd.begin(), empty_zstd.end());
    write_fixture(file, large);
    REQUIRE_EQ(flitzzip::detect_archive_format(file), ArchiveFormat::Unknown);
    write_fixture(root / "known.zst", large);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "known.zst"), ArchiveFormat::Zstd);
}

TEST_CASE(archive_format_prefers_compound_tar_extensions_over_stream_magic) {
    const auto root = test_temp_dir("archive-format-compound");
    write_fixture(root / "logs.tar.gz", std::array<unsigned char, 2>{0x1F, 0x8B});
    write_fixture(root / "logs.tar.xz", std::array<unsigned char, 6>{0xFD, '7', 'z', 'X', 'Z', 0x00});
    write_fixture(root / "logs.tar.lz", std::array<unsigned char, 6>{'L', 'Z', 'I', 'P', 1, 20});
    write_fixture(root / "logs.cpio.gz", std::array<unsigned char, 2>{0x1F, 0x8B});
    write_fixture(root / "logs.cpgz", std::array<unsigned char, 2>{0x1F, 0x8B});

    REQUIRE_EQ(flitzzip::detect_archive_format(root / "logs.tar.gz"), flitzzip::ArchiveFormat::TarGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "logs.tar.xz"), flitzzip::ArchiveFormat::TarXz);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "logs.tar.lz"), flitzzip::ArchiveFormat::TarLzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "logs.cpio.gz"), flitzzip::ArchiveFormat::CpioGzip);
    REQUIRE_EQ(flitzzip::detect_archive_format(root / "logs.cpgz"), flitzzip::ArchiveFormat::CpioGzip);
}

namespace {

// Purpose: Supply native non-Unicode filenames and an adjacent valid supplementary-plane control.
// Inputs: Host native path representation. Outputs: Exact units; no UTF-8 conversion or filesystem mutation.
std::vector<std::filesystem::path::string_type> native_classifier_prefixes() {
#ifdef _WIN32
    return {std::wstring{L'n', L'-', static_cast<wchar_t>(0xD800)},
            std::wstring{L'n', L'-', static_cast<wchar_t>(0xDC00)},
            std::wstring{L'n', L'-', static_cast<wchar_t>(0xD83D), static_cast<wchar_t>(0xDCC1)}};
#else
    return {std::string("n-\xFF"), std::string("n-\x80"), std::string("n-\xF0\x9F\x93\x81")};
#endif
}

// Purpose: Append only a catalog ASCII suffix while preserving every caller-owned native prefix unit.
// Inputs: Native prefix and ASCII suffix. Outputs: Native path without conversion of its basename.
std::filesystem::path native_classifier_path(const std::filesystem::path::string_type& prefix,
                                             std::string_view suffix) {
    auto native = prefix;
    for (const auto character : suffix) {
        native.push_back(static_cast<std::filesystem::path::value_type>(character));
    }
    return std::filesystem::path(std::move(native));
}

}  // namespace

// Purpose: Classify real native filename units without letting unrelated basename encoding throw on the UI thread.
// Inputs: Lone high/low UTF-16 units on Windows, native byte controls elsewhere, and every registered ASCII suffix.
// Outputs: Exact registry extension/display selection, unchanged native input and preserved generic-bin policy.
TEST_CASE(archive_format_native_filename_units_preserve_ascii_catalog_suffixes) {
    for (const auto& prefix : native_classifier_prefixes()) {
        for (const auto& row : flitzzip::archive_format_extension_registry()) {
            for (const bool uppercase : {false, true}) {
                std::string extension(row.extension);
                if (uppercase) {
                    for (auto& character : extension) {
                        if (character >= 'a' && character <= 'z') {
                            character = static_cast<char>(character - ('a' - 'A'));
                        }
                    }
                }
                const auto path = native_classifier_path(prefix, extension);
                const auto before = path.native();
                const auto expected =
                    std::string_view(row.extension) == ".bin" ? flitzzip::ArchiveFormat::Unknown : row.format;
                REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(path), expected);
                REQUIRE_EQ(
                    std::string_view(flitzzip::archive_format_extension_info_for_path(row.format, path).extension),
                    std::string_view(row.extension));
                REQUIRE_EQ(path.native(), before);
            }
        }
    }
}

// Purpose: Keep independently specified ASCII suffix boundaries and exclusion precedence with native basenames.
// Inputs: Compound/single suffixes, excluded ZIP containers, parent directories, native roots and trailing separators.
// Outputs: Exact existing formats, no aliases, no directory-based match and no whole-basename conversion.
TEST_CASE(archive_format_native_suffix_boundaries_preserve_compound_and_excluded_policy) {
    using flitzzip::ArchiveFormat;
    constexpr std::array cases{
        std::pair{".ZIP", ArchiveFormat::Zip},        std::pair{".ZIPX", ArchiveFormat::Zipx},
        std::pair{".TAR.GZ", ArchiveFormat::TarGzip}, std::pair{".CPIO.GZ", ArchiveFormat::CpioGzip},
        std::pair{".TAR.LZ", ArchiveFormat::TarLzip}, std::pair{".TAR.ZST", ArchiveFormat::TarZstd},
        std::pair{".Z", ArchiveFormat::UnixCompress}, std::pair{".z", ArchiveFormat::UnixCompress},
        std::pair{".DOCX", ArchiveFormat::Unknown},   std::pair{".JAR", ArchiveFormat::Unknown},
        std::pair{".BIN", ArchiveFormat::Unknown},    std::pair{".ZIP.other", ArchiveFormat::Unknown},
        std::pair{".ZIP.", ArchiveFormat::Unknown},   std::pair{"", ArchiveFormat::Unknown}};
    for (const auto& prefix : native_classifier_prefixes()) {
        for (const auto& [suffix, expected] : cases) {
            REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(native_classifier_path(prefix, suffix)), expected);
        }
        const auto parent = native_classifier_path(prefix, ".ZIP");
        REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(parent / "ordinary.txt"), ArchiveFormat::Unknown);
        REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(parent / "leaf.Z"), ArchiveFormat::UnixCompress);
        REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(parent / ""), ArchiveFormat::Unknown);
        const auto interrupted = native_classifier_path(prefix, ".ZI") / "P";
        REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(interrupted), ArchiveFormat::Unknown);
    }
#ifdef _WIN32
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(std::filesystem::path(L"\\\\server.zip")),
               ArchiveFormat::Unknown);
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(std::filesystem::path(L"C:")), ArchiveFormat::Unknown);
    REQUIRE_EQ(flitzzip::detect_archive_format_by_extension(std::filesystem::path(L"C:payload.Z")),
               ArchiveFormat::UnixCompress);
#endif
}

// Purpose: Reject an archive-only maximum policy at every non-native direct create route.
// Inputs: Each registered non-FLZIP format, a forced-CPU maximum policy, and an empty source set.
// Outputs: The policy diagnostic precedes backend dispatch or progress publication.
TEST_CASE(archive_create_rejects_cpu_maximum_for_compatibility_formats) {
    flitzzip::CompressOptions options;
    options.force_cpu = true;
    options.gpu_required = false;
    options.compression_mode = flitzzip::NativeCompressionMode::CpuMaximum;
    for (const auto& info : flitzzip::archive_format_registry()) {
        if (info.format == flitzzip::ArchiveFormat::FlitzZip) {
            continue;
        }
        bool rejected = false;
        unsigned callbacks = 0U;
        try {
            (void)flitzzip::create_archive_as(info.format, {}, {}, options, [&](const auto&) { ++callbacks; });
        } catch (const flitzzip::ArchiveError& error) {
            rejected = std::string_view(error.what()) == "CPU maximum mode is available only for native FLZIP creation";
        }
        REQUIRE_TRUE(rejected);
        REQUIRE_EQ(callbacks, 0U);
    }
}

// Purpose: Preserve public magic, compound and native-footer precedence for files with exact native filename units.
// Inputs: Owned tiny independent magic prefixes and existing native compatibility fixture, with three basename
// controls. Outputs: ZIPX and excluded-container policy, compound precedence and native signature dominance; input
// bytes persist.
TEST_CASE(archive_format_native_filename_units_preserve_magic_and_native_precedence) {
    using flitzzip::ArchiveFormat;
    const auto root = test_temp_dir("native-filename-detection");
    constexpr std::array<unsigned char, 4> zip_magic{'P', 'K', 3U, 4U};
    constexpr std::array<unsigned char, 4> zstd_magic{0x28, 0xB5, 0x2F, 0xFD};
    for (const auto& prefix : native_classifier_prefixes()) {
        const auto zipx = root / native_classifier_path(prefix, ".ZIPX");
        const auto excluded = root / native_classifier_path(prefix, ".DOCX");
        const auto compound = root / native_classifier_path(prefix, ".TAR.GZ");
        const auto native = root / native_classifier_path(prefix, ".ZST");
        for (const auto& path : {zipx, excluded, compound}) {
            write_fixture(path, zip_magic);
        }
        write_minimal_flzip_fixture(native, 6U, zstd_magic);
        REQUIRE_EQ(flitzzip::detect_archive_format(zipx), ArchiveFormat::Zipx);
        REQUIRE_EQ(flitzzip::detect_archive_format(excluded), ArchiveFormat::Unknown);
        REQUIRE_EQ(flitzzip::detect_archive_format(compound), ArchiveFormat::TarGzip);
        REQUIRE_EQ(flitzzip::detect_archive_format(native), ArchiveFormat::FlitzZip);
        for (const auto& path : {zipx, excluded, compound}) {
            std::ifstream input(path, std::ios::binary);
            const std::string actual(std::istreambuf_iterator<char>(input), {});
            REQUIRE_EQ(actual, std::string(reinterpret_cast<const char*>(zip_magic.data()), zip_magic.size()));
        }
        REQUIRE_EQ(std::filesystem::file_size(native), 40U);
    }
}

// A direct creation request must honor the same write-verification capability
// as the CLI and desktop, even when it would replace an existing archive.
TEST_CASE(archive_create_rejects_unavailable_write_verification_before_io) {
    const auto root = test_temp_dir("create-verification-admission");
    const auto source = root / "input.txt";
    const auto output = root / "archive";
    std::ofstream(source, std::ios::binary) << "input";
    for (const bool existing : {false, true}) {
        if (existing) {
            std::ofstream(output, std::ios::binary) << "existing archive";
        }
        unsigned rejected_formats = 0;
        for (const auto& info : flitzzip::archive_format_registry()) {
            if (flitzzip::archive_operation_support(info.format).verify_after_write) {
                continue;
            }
            unsigned callbacks = 0;
            bool rejected = false;
            try {
                (void)flitzzip::create_archive_as(info.format, {source}, output, {.verify_after_write = true},
                                                  [&](const auto&) { ++callbacks; });
            } catch (const flitzzip::ArchiveError& error) {
                rejected = std::string_view(error.what()).find("can_verify_after_write=true") != std::string_view::npos;
            }
            REQUIRE_TRUE(rejected);
            ++rejected_formats;
            REQUIRE_EQ(callbacks, 0U);
            REQUIRE_EQ(std::filesystem::exists(output), existing);
            if (existing) {
                std::ifstream saved(output, std::ios::binary);
                std::string bytes((std::istreambuf_iterator<char>(saved)), {});
                REQUIRE_EQ(bytes, "existing archive");
            }
        }
        REQUIRE_TRUE(rejected_formats > 0U);
    }
    std::filesystem::remove_all(root);
}

#include "scratch_archive.hpp"

#include "core/checksum.hpp"
#include "core/file_publish.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
constexpr std::size_t kMinBlock = 64U * 1024U;
constexpr std::uint64_t kMaxInput = 2048ULL * 1024U * 1024U;
constexpr std::array kMagic{std::byte{'F'}, std::byte{'Z'}, std::byte{'C'}, std::byte{'1'}};

std::uint64_t get_uint(View bytes) {
    std::uint64_t result = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        result |= std::to_integer<std::uint64_t>(bytes[i]) << (8U * i);
    }
    return result;
}

void put_uint(std::span<std::byte> bytes, std::uint64_t value) {
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        bytes[i] = static_cast<std::byte>(value >> (8U * i));
    }
}

void read_exact(std::istream& input, std::span<std::byte> bytes) {
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (input.gcount() != static_cast<std::streamsize>(bytes.size())) {
            throw std::runtime_error("research scratch input extent differs");
        }
    }
}

void write_exact(std::ostream& output, View bytes) {
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!output) {
            throw std::runtime_error("research scratch write failed");
        }
    }
}

void require_eof(std::istream& input) {
    if (input.peek() != std::char_traits<char>::eof() || input.bad()) {
        throw std::runtime_error("research scratch input changed or contains extra bytes");
    }
}

bool valid_block(std::size_t bytes) {
    return bytes >= kMinBlock && bytes <= kResearchMaxBlockBytes && std::has_single_bit(bytes);
}

std::uint64_t file_extent(const std::filesystem::path& path) {
    if (!std::filesystem::is_regular_file(path)) {
        throw std::invalid_argument("research scratch requires a regular local file");
    }
    return std::filesystem::file_size(path);
}

void validate_limit(std::uint64_t max_bytes) {
    if (max_bytes == 0U || max_bytes > kMaxInput) {
        throw std::invalid_argument("research scratch input limit differs");
    }
}

void require_new_output(const std::filesystem::path& output) {
    if (std::filesystem::exists(output)) {
        throw std::invalid_argument("research scratch output already exists");
    }
}

struct Header {
    std::uint64_t decoded;
    std::uint32_t crc;
    std::uint32_t records;
    std::uint16_t name_bytes;
};

std::array<std::byte, kResearchFileHeaderBytes> make_header(Header value) {
    std::array<std::byte, kResearchFileHeaderBytes> header{};
    std::ranges::copy(kMagic, header.begin());
    auto bytes = std::span(header);
    put_uint(bytes.subspan(4U, 8U), value.decoded);
    put_uint(bytes.subspan(12U, 4U), value.crc);
    put_uint(bytes.subspan(16U, 4U), value.records);
    put_uint(bytes.subspan(20U, 2U), value.name_bytes);
    return header;
}

Header read_header(std::istream& stream, std::uint64_t max_bytes, std::uint64_t archive_bytes) {
    std::array<std::byte, kResearchFileHeaderBytes> bytes{};
    read_exact(stream, bytes);
    const auto view = View(bytes);
    if (!std::ranges::equal(view.first(kMagic.size()), kMagic)) {
        throw std::runtime_error("not an FZC1 development research archive");
    }
    const Header header{get_uint(view.subspan(4U, 8U)), static_cast<std::uint32_t>(get_uint(view.subspan(12U, 4U))),
                        static_cast<std::uint32_t>(get_uint(view.subspan(16U, 4U))),
                        static_cast<std::uint16_t>(get_uint(view.subspan(20U, 2U)))};
    if (header.decoded > max_bytes) {
        throw std::runtime_error("research scratch file exceeds admitted original extent");
    }
    const auto maximum_records = (header.decoded + kMinBlock - 1U) / kMinBlock;
    const auto metadata = kResearchFileHeaderBytes + header.name_bytes +
                          static_cast<std::uint64_t>(header.records) * kResearchRecordHeaderBytes;
    if (header.name_bytes == 0U || header.records > maximum_records ||
        (header.decoded == 0U) != (header.records == 0U) || archive_bytes < metadata ||
        archive_bytes > metadata + header.decoded) {
        throw std::runtime_error("research scratch file extent differs");
    }
    Bytes name(header.name_bytes);
    read_exact(stream, name);  // Informational bytes only; never construct an output path from them.
    return header;
}

struct RecordExtent {
    std::size_t decoded;
    std::size_t stored;
};

RecordExtent record_extent(View header) {
    const auto decoded = static_cast<std::size_t>(get_uint(header.subspan(2U, 4U)));
    const auto stored = static_cast<std::size_t>(get_uint(header.subspan(6U, 4U)));
    if (decoded == 0U || decoded > kResearchMaxBlockBytes || stored == 0U || stored > decoded) {
        throw std::runtime_error("research scratch record extent differs");
    }
    return {decoded, stored};
}

void validate_encoded(View record, std::size_t decoded) {
    if (record.size() < kResearchRecordHeaderBytes) {
        throw std::runtime_error("research scratch encoder returned no record header");
    }
    const auto extent = record_extent(record.first(kResearchRecordHeaderBytes));
    if (extent.decoded != decoded || extent.stored != record.size() - kResearchRecordHeaderBytes) {
        throw std::runtime_error("research scratch encoder returned inconsistent record accounting");
    }
}

// Purpose: Read the serialized payload into reusable storage and restore its bytes.
// Inputs: Checked record descriptor/extent, exclusive stream, decoded output and
// retained record buffer. The ordinary raw record needs no duplicate buffer.
// Outputs: Returns complete serialized byte extent and writes exact decoded bytes.
std::size_t read_record_payload(std::istream& stream, View header, RecordExtent extent, Bytes& record,
                                std::span<std::byte> decoded, const ResearchRecordDecoder& decode) {
    if (header[0] == std::byte{0}) {
        if (header[1] != std::byte{0} || extent.stored != extent.decoded) {
            throw std::runtime_error("research scratch raw record geometry differs");
        }
        read_exact(stream, decoded);
    } else {
        const auto size = kResearchRecordHeaderBytes + extent.stored;
        // Never shrink before a subsequent read: every retained byte will
        // be overwritten, and only the active extent reaches the decoder.
        if (record.size() < size) {
            // Exact growth avoids retaining geometric capacity above the
            // largest admitted record while preserving reusable storage.
            if (record.capacity() < size) {
                Bytes resized(size);
                record.swap(resized);
            } else {
                record.resize(size);
            }
        }
        auto active = std::span(record).first(size);
        std::ranges::copy(header, active.begin());
        read_exact(stream, active.subspan(kResearchRecordHeaderBytes));
        decode(active, decoded);
    }
    return kResearchRecordHeaderBytes + extent.stored;
}

struct Readback {
    std::istream* expected = nullptr;
    std::ostream* output = nullptr;
};

void consume_decoded(View bytes, Readback readback, Bytes& expected) {
    if (readback.expected) {
        expected.resize(bytes.size());
        read_exact(*readback.expected, expected);
        if (!std::ranges::equal(bytes, expected)) {
            throw std::runtime_error("research scratch source bytes differ after serialized readback");
        }
    }
    if (readback.output) {
        write_exact(*readback.output, bytes);
    }
}

ScratchArchiveReport read_archive(const std::filesystem::path& archive, std::uint64_t max_bytes,
                                  const ResearchRecordDecoder& decode, Readback readback = {}) {
    validate_limit(max_bytes);
    const auto archive_bytes = file_extent(archive);
    std::ifstream stream(archive, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("cannot open research scratch archive");
    }
    const auto header = read_header(stream, max_bytes, archive_bytes);
    ScratchArchiveReport report{0U, archive_bytes, 0U, 0U};
    Bytes record;
    Bytes decoded;
    Bytes expected;
    std::size_t first_block = 0U;
    std::uint64_t consumed = kResearchFileHeaderBytes + header.name_bytes;
    for (std::uint32_t index = 0; index < header.records; ++index) {
        std::array<std::byte, kResearchRecordHeaderBytes> raw_header{};
        read_exact(stream, raw_header);
        const auto extent = record_extent(raw_header);
        if (index == 0U) {
            first_block = extent.decoded;
        }
        const auto last = index + 1U == header.records;
        if ((!last && (!valid_block(first_block) || extent.decoded != first_block)) || extent.decoded > first_block ||
            extent.decoded > header.decoded - report.decoded_bytes ||
            kResearchRecordHeaderBytes + extent.stored > archive_bytes - consumed) {
            throw std::runtime_error("research scratch block sequence differs");
        }
        if (decoded.size() < extent.decoded) {
            decoded.resize(extent.decoded);
        }
        auto active = std::span(decoded).first(extent.decoded);
        consumed += read_record_payload(stream, raw_header, extent, record, active, decode);
        consume_decoded(active, readback, expected);
        report.crc32 = crc32(active, report.crc32);
        report.decoded_bytes += active.size();
        ++report.records;
    }
    require_eof(stream);
    if (readback.expected) {
        require_eof(*readback.expected);
    }
    if (consumed != archive_bytes || report.decoded_bytes != header.decoded || report.crc32 != header.crc ||
        report.records != header.records) {
        throw std::runtime_error("research scratch decoded extent or CRC differs");
    }
    return report;
}

ScratchArchiveReport encode_file(const std::filesystem::path& input, const std::filesystem::path& staging,
                                 std::uint64_t size, std::size_t block_bytes, const std::u8string& name,
                                 const ResearchRecordEncoder& encode) {
    std::ifstream source(input, std::ios::binary);
    std::ofstream out(staging, std::ios::binary | std::ios::trunc);
    if (!source || !out) {
        throw std::runtime_error("cannot open research scratch source or staging file");
    }
    Header header{size, 0U, 0U, static_cast<std::uint16_t>(name.size())};
    write_exact(out, make_header(header));
    write_exact(out, std::as_bytes(std::span(name)));
    ScratchArchiveReport report{0U, kResearchFileHeaderBytes + name.size(), 0U, 0U};
    Bytes buffer(block_bytes);
    while (report.decoded_bytes < size) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(block_bytes, size - report.decoded_bytes));
        auto bytes = std::span(buffer).first(count);
        read_exact(source, bytes);
        const auto record = encode(bytes);
        validate_encoded(record, count);
        write_exact(out, record);
        report.crc32 = crc32(bytes, report.crc32);
        report.decoded_bytes += count;
        report.archive_bytes += record.size();
        ++report.records;
    }
    require_eof(source);
    header.records = report.records;
    header.crc = report.crc32;
    out.seekp(0);
    write_exact(out, make_header(header));
    out.close();
    if (!out || file_extent(staging) != report.archive_bytes) {
        throw std::runtime_error("research scratch archive write extent differs");
    }
    return report;
}

}  // namespace

// Purpose: Verify direct raw and retained non-raw stream buffer coordinates.
// Inputs: None; fixed record descriptors and in-memory positive payloads.
// Outputs: Three successful extent/readback checks; decoder sees non-raw only.
void test_scratch_record_readback() {
    Bytes record;
    std::array<std::byte, kResearchRecordHeaderBytes> header{};
    put_uint(std::span(header).subspan(2U, 4U), 4U);
    put_uint(std::span(header).subspan(6U, 4U), 4U);
    Bytes output(4U);
    std::size_t calls = 0U;
    const ResearchRecordDecoder decode = [&](View encoded, std::span<std::byte> decoded) {
        ++calls;
        if (encoded.size() != kResearchRecordHeaderBytes + 2U + (calls == 1U ? 1U : 0U) ||
            !std::ranges::equal(encoded.first(kResearchRecordHeaderBytes), header) || decoded.size() != 4U) {
            throw std::runtime_error("research scratch retained record view differs");
        }
        std::ranges::fill(decoded, encoded[kResearchRecordHeaderBytes]);
    };
    std::istringstream raw("abcd");
    if (read_record_payload(raw, header, record_extent(header), record, output, decode) !=
            kResearchRecordHeaderBytes + 4U ||
        calls != 0U || !record.empty() || !std::ranges::equal(output, std::as_bytes(std::span("abcd", 4U)))) {
        throw std::runtime_error("research scratch direct raw readback differs");
    }
    header[0] = std::byte{1};
    put_uint(std::span(header).subspan(6U, 4U), 3U);
    std::istringstream first("xyz");
    const auto first_extent = read_record_payload(first, header, record_extent(header), record, output, decode);
    if (first_extent != kResearchRecordHeaderBytes + 3U ||
        !std::ranges::all_of(output, [](auto b) { return b == std::byte{'x'}; })) {
        throw std::runtime_error("research scratch initial record readback differs");
    }
    const auto retained = record.size();
    put_uint(std::span(header).subspan(6U, 4U), 2U);
    std::istringstream tail("qw");
    const auto tail_extent = read_record_payload(tail, header, record_extent(header), record, output, decode);
    if (tail_extent != kResearchRecordHeaderBytes + 2U || record.size() != retained || calls != 2U ||
        !std::ranges::all_of(output, [](auto b) { return b == std::byte{'q'}; })) {
        throw std::runtime_error("research scratch retained record readback differs");
    }
}

ScratchArchiveReport write_scratch_archive(const std::filesystem::path& input, const std::filesystem::path& output,
                                           std::uint64_t max_bytes, std::size_t block_bytes,
                                           const ResearchRecordEncoder& encode, const ResearchRecordDecoder& decode) {
    validate_limit(max_bytes);
    require_new_output(output);
    const auto size = file_extent(input);
    const auto name = input.filename().u8string();
    if (size > max_bytes || !valid_block(block_bytes) || name.empty() || name.size() > 65535U) {
        throw std::invalid_argument("research scratch source or block extent differs");
    }
    FilePublishTransaction publication(output);
    const auto encoded = encode_file(input, publication.staging_path(), size, block_bytes, name, encode);
    std::ifstream expected(input, std::ios::binary);
    if (!expected) {
        throw std::runtime_error("cannot reopen research scratch source for independent readback");
    }
    const auto verified = read_archive(publication.staging_path(), max_bytes, decode, {&expected, nullptr});
    if (verified.decoded_bytes != encoded.decoded_bytes || verified.archive_bytes != encoded.archive_bytes ||
        verified.records != encoded.records || verified.crc32 != encoded.crc32) {
        throw std::runtime_error("research scratch post-write accounting differs");
    }
    publication.commit(false);
    return verified;
}

ScratchArchiveReport verify_scratch_archive(const std::filesystem::path& archive, std::uint64_t max_bytes,
                                            const ResearchRecordDecoder& decode) {
    return read_archive(archive, max_bytes, decode);
}

ScratchArchiveReport restore_scratch_archive(const std::filesystem::path& archive, const std::filesystem::path& output,
                                             std::uint64_t max_bytes, const ResearchRecordDecoder& decode) {
    validate_limit(max_bytes);
    require_new_output(output);
    FilePublishTransaction publication(output);
    std::ofstream out(publication.staging_path(), std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("cannot open research scratch restore staging file");
    }
    const auto report = read_archive(archive, max_bytes, decode, {nullptr, &out});
    out.close();
    if (!out || file_extent(publication.staging_path()) != report.decoded_bytes) {
        throw std::runtime_error("research scratch restore extent differs");
    }
    publication.commit(false);
    return report;
}

}  // namespace flitzzip::research

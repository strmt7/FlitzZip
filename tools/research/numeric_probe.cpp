#include "core/structured/structured_codec.hpp"
#include "structured_codec_tests.hpp"
#include "scratch_archive.hpp"

#include "core/checksum.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
using Clock = std::chrono::steady_clock;
constexpr std::size_t kMiB = 1024U * 1024U;
constexpr std::size_t kRecordBytes = kResearchRecordHeaderBytes;
constexpr std::size_t kFileHeaderBytes = kResearchFileHeaderBytes;

struct Summary {
    double encode_seconds = 0;
    double restore_seconds = 0;
    std::uint64_t record_bytes = 0;
    std::uint64_t decoded_bytes = 0;
    std::uint32_t original_crc = 0;
    std::uint32_t restored_crc = 0;
    std::size_t records = 0;
    std::size_t peak_encoder_workspace = 0;
    Counters counters;
};

// Purpose: Time one in-memory record and independently restore exact bytes.
// Inputs: Source is preloaded outside the timers; restored is equally sized.
// Outputs: Updates whole-run accounting and prints the actual selected record.
void measure_record(View source, std::span<std::byte> restored, Policy policy, StructuredCodecWorkspace& codec,
                    Summary& summary) {
    summary.original_crc = crc32(source, summary.original_crc);
    const auto begin = Clock::now();
    const auto record = codec.encode_record(source, policy, summary.counters);
    const auto encoded = Clock::now();
    codec.restore_record(record, restored);
    summary.restored_crc = crc32(restored, summary.restored_crc);
    const auto finished = Clock::now();
    if (!std::ranges::equal(source, restored)) {
        throw std::runtime_error("native numeric research readback differs");
    }
    summary.encode_seconds += std::chrono::duration<double>(encoded - begin).count();
    summary.restore_seconds += std::chrono::duration<double>(finished - encoded).count();
    summary.record_bytes += record.size();
    summary.decoded_bytes += source.size();
    ++summary.records;
    summary.peak_encoder_workspace = std::max(summary.peak_encoder_workspace, codec.workspace_bytes());
    std::cout << "record=" << summary.records << ',' << static_cast<unsigned>(record[0]) << ','
              << static_cast<unsigned>(record[1]) << ',' << source.size() << ',' << record.size() - kRecordBytes
              << '\n';
}

// Purpose: Read one explicitly admitted local file, one block at a time.
// Inputs: File is stable during the run, has at most max_bytes, and is not
// modified. Policy/level are independent research settings, not product levels.
// Outputs: Verified records and modeled complete wrapper bytes; zero archive
// writes. Wall-clock I/O is outside the reported encode/restore intervals.
void probe_file(const std::filesystem::path& path, std::uint64_t max_bytes, std::size_t block_bytes, int level,
                Policy policy) {
    if (!std::filesystem::is_regular_file(path)) {
        throw std::invalid_argument("numeric research requires a regular input file");
    }
    const auto size = std::filesystem::file_size(path);
    const auto name_bytes = path.filename().u8string().size();
    if (size > max_bytes || name_bytes > 65535U) {
        throw std::invalid_argument("numeric research input exceeds its admitted limit");
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("cannot open numeric research input");
    }
    StructuredCodecWorkspace codec(block_bytes, level);
    Bytes source(block_bytes);
    Bytes restored(block_bytes);
    Summary summary;
    while (summary.decoded_bytes < size) {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(block_bytes, size - summary.decoded_bytes));
        stream.read(reinterpret_cast<char*>(source.data()), static_cast<std::streamsize>(count));
        if (stream.gcount() != static_cast<std::streamsize>(count)) {
            throw std::runtime_error("numeric research input changed or read failed");
        }
        measure_record(View(source).first(count), std::span(restored).first(count), policy, codec, summary);
    }
    if (stream.peek() != std::char_traits<char>::eof() || stream.bad() ||
        summary.original_crc != summary.restored_crc) {
        throw std::runtime_error("numeric research full-file extent or CRC differs");
    }
    std::cout << std::setprecision(12) << "schema=" << schema_for_policy(policy) << '\n'
              << "decoded_bytes=" << summary.decoded_bytes << '\n'
              << "serialized_record_bytes=" << summary.record_bytes << '\n'
              << "modeled_file_bytes=" << summary.record_bytes + kFileHeaderBytes + name_bytes << '\n'
              << "records=" << summary.records << '\n'
              << "original_crc32=" << summary.original_crc << '\n'
              << "restored_crc32=" << summary.restored_crc << '\n'
              << "encode_seconds=" << summary.encode_seconds << '\n'
              << "restore_crc_seconds=" << summary.restore_seconds << '\n'
              << "peak_observed_encoder_workspace_bytes=" << summary.peak_encoder_workspace << '\n'
              << "screened_widths=" << summary.counters.screened_widths << '\n'
              << "sample_frames=" << summary.counters.sample_frames << '\n'
              << "full_transform_trials=" << summary.counters.full_trials << '\n';
    if (is_maximum_policy(policy)) {
        std::cout << "high_plain_trials=" << summary.counters.high_plain_trials << '\n';
    }
    std::cout << "archive_writes=0\nverified=1\n";
}

unsigned parse_unsigned(std::wstring_view text) {
    if (text.empty() || text.size() > 5U || std::ranges::any_of(text, [](wchar_t c) { return c < L'0' || c > L'9'; })) {
        throw std::invalid_argument("expected a bounded unsigned integer");
    }
    unsigned value = 0;
    for (const auto digit : text) {
        value = value * 10U + static_cast<unsigned>(digit - L'0');
    }
    return value;
}

struct ProbeSettings {
    std::uint64_t max_bytes;
    std::size_t block_bytes;
    int level;
    Policy policy;
};

std::uint64_t parse_max_bytes(std::wstring_view text) {
    const auto max_mib = parse_unsigned(text);
    if (max_mib < 1U || max_mib > 2048U) {
        throw std::invalid_argument("research maximum MiB must be 1-2048");
    }
    return std::uint64_t{max_mib} * kMiB;
}

ProbeSettings parse_probe_settings(wchar_t** args) {
    const auto max_bytes = parse_max_bytes(args[0]);
    const auto block_kib = parse_unsigned(args[1]);
    const auto level = parse_unsigned(args[2]);
    const auto policy = parse_policy(args[3]);
    const auto maximum_level = policy == Policy::Plain ? 22U : 9U;
    if (block_kib < 64U || block_kib > 8192U || (block_kib & (block_kib - 1U)) != 0U || level < 1U ||
        level > maximum_level) {
        throw std::invalid_argument(
            "block KiB power-of-two 64-8192, Zstd level 1-22 plain or 1-9 other research policies required");
    }
    return {max_bytes, block_kib * 1024U, static_cast<int>(level), policy};
}

void print_scratch_report(std::string_view operation, const ScratchArchiveReport& report,
                          const StructuredCodecWorkspace& codec, Clock::time_point start) {
    const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    std::cout << std::setprecision(12) << "schema=flitzzip.scratch-archive.v1\noperation=" << operation
              << "\narchive_bytes=" << report.archive_bytes << "\ndecoded_bytes=" << report.decoded_bytes
              << "\nrecords=" << report.records << "\noriginal_crc32=" << report.crc32
              << "\nelapsed_seconds=" << elapsed << "\ncodec_scratch_bytes=" << codec.scratch_bytes()
              << "\nencoder_workspace_bytes=" << codec.workspace_bytes() << "\nverified=1\n";
}

// Purpose: Materialize exactly the selected research records and read the actual file back.
// Inputs: Explicit source/output paths and admitted native research settings.
// Outputs: Verified FZC1 development file; ordinary product archives remain untouched.
void write_scratch(const std::filesystem::path& input, const std::filesystem::path& output, ProbeSettings settings) {
    const auto start = Clock::now();
    StructuredCodecWorkspace codec(settings.block_bytes, settings.level);
    Counters counters;
    const ResearchRecordEncoder encode = [&](View bytes) {
        return codec.encode_record(bytes, settings.policy, counters);
    };
    const ResearchRecordDecoder decode = [&](View record, std::span<std::byte> target) {
        codec.restore_record(record, target);
    };
    const auto report = write_scratch_archive(input, output, settings.max_bytes, settings.block_bytes, encode, decode);
    print_scratch_report("write", report, codec, start);
}

// Purpose: Verify or restore a just-created research file in a fresh process.
// Inputs: Explicit archive path, original extent cap and optional new output path.
// Outputs: Complete actual file readback; no production format accepted.
void read_scratch(const std::filesystem::path& archive, std::uint64_t max_bytes,
                  const std::optional<std::filesystem::path>& output) {
    const auto start = Clock::now();
    StructuredCodecWorkspace codec(kResearchMaxBlockBytes);
    const ResearchRecordDecoder decode = [&](View record, std::span<std::byte> target) {
        codec.restore_record(record, target);
    };
    const auto report = output ? restore_scratch_archive(archive, *output, max_bytes, decode)
                               : verify_scratch_archive(archive, max_bytes, decode);
    print_scratch_report(output ? "restore" : "verify", report, codec, start);
}

// Purpose: Print the canonical developer-only research command surface.
// Inputs: Caller-selected output stream.
// Outputs: Writes the full usage text; does not create an archive.
void print_usage(std::ostream& output) {
    output << "Usage: flitzzip_numeric_research INPUT MAX_MIB BLOCK_KIB ZSTD_LEVEL " << policy_usage() << '\n'
           << "       flitzzip_numeric_research --self-test\n"
           << "       flitzzip_numeric_research --write-scratch INPUT MAX_MIB BLOCK_KIB LEVEL POLICY OUTPUT\n"
           << "       flitzzip_numeric_research --verify-scratch ARCHIVE MAX_MIB\n"
           << "       flitzzip_numeric_research --restore-scratch ARCHIVE MAX_MIB OUTPUT\n";
}

}  // namespace
}  // namespace flitzzip::research

// Purpose: Run an explicitly selected standalone CPU research lane.
// Inputs: UTF-16 arguments (Windows CRT); positional input, maximum MiB,
// block KiB, Zstd level and policy, --self-test, or explicit scratch-file modes.
// Outputs: Exact roundtrip diagnostics on stdout and zero on success, nonzero
// on invalid or failed work; never writes a FLZIP archive or release artifact.
int wmain(int argc, wchar_t** argv) {
    using namespace flitzzip::research;
    try {
        if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test") {
            run_structured_codec_selftests();
            return 0;
        }
        const auto command = argc > 1 ? std::wstring_view(argv[1]) : std::wstring_view{};
        if (argc == 2 && command == L"--help") {
            print_usage(std::cout);
            return 0;
        }
        if (command == L"--write-scratch" && argc == 8) {
            write_scratch(argv[2], argv[7], parse_probe_settings(argv + 3));
            return 0;
        }
        if (command == L"--verify-scratch" && argc == 4) {
            read_scratch(argv[2], parse_max_bytes(argv[3]), std::nullopt);
            return 0;
        }
        if (command == L"--restore-scratch" && argc == 5) {
            read_scratch(argv[2], parse_max_bytes(argv[3]), std::filesystem::path(argv[4]));
            return 0;
        }
        if (argc != 6 || command == L"--write-scratch" || command == L"--verify-scratch" ||
            command == L"--restore-scratch") {
            print_usage(std::cerr);
            return 2;
        }
        const auto settings = parse_probe_settings(argv + 2);
        probe_file(std::filesystem::path(argv[1]), settings.max_bytes, settings.block_bytes, settings.level,
                   settings.policy);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "numeric research: " << error.what() << '\n';
        return 1;
    }
}

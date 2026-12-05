#include "core/structured/structured_codec.hpp"
#include "core/structured/structured_record.hpp"

#include "core/archive_blocks.hpp"
#include "core/checksum.hpp"
#include "core/resource_limits.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

namespace flitzzip::research {

using namespace flitzzip::structured;
namespace {

using Clock = std::chrono::steady_clock;
constexpr std::uint64_t kMiB = 1024U * 1024U;
constexpr std::uint64_t kSingleFileMetadataBytes = 12U + 24U + 35U;
constexpr std::uint64_t kBlockDescriptorBytes = 18U;

struct ProbeOptions {
    std::filesystem::path input;
    std::uint64_t maximum_bytes;
    ArchiveCodecOptions ordinary;
    Policy policy;
};

struct ProbeReport {
    std::uint64_t decoded = 0U;
    std::uint64_t ordinary = 0U;
    std::uint64_t selected = 0U;
    std::size_t blocks = 0U;
    std::size_t compact_blocks = 0U;
    std::uint32_t source_crc = 0U;
    std::uint32_t restored_crc = 0U;
    std::size_t context_bytes = 0U;
    std::size_t scratch_bytes = 0U;
    double ordinary_seconds = 0.0;
    double compact_seconds = 0.0;
    double restore_seconds = 0.0;
    Counters counters;
};

// Purpose: Parse a strictly bounded positive decimal research argument.
// Inputs: Complete UTF-16 argument, inclusive maximum.
// Outputs: Exact integer or invalid_argument; no partial parses or overflow.
std::uint32_t parse_positive(std::wstring_view text, std::uint32_t maximum) {
    std::uint32_t value = 0U;
    for (const auto character : text) {
        if (character < L'0' || character > L'9') {
            throw std::invalid_argument("native portfolio probe integer differs");
        }
        const auto digit = static_cast<std::uint32_t>(character - L'0');
        if (digit > maximum || value > (maximum - digit) / 10U) {
            throw std::invalid_argument("native portfolio probe integer exceeds its bound");
        }
        value = value * 10U + digit;
    }
    if (value == 0U) {
        throw std::invalid_argument("native portfolio probe integer must be positive");
    }
    return value;
}

// Purpose: Resolve explicit native baseline and structured candidate choices.
// Inputs: Six UTF-16 arguments after the executable name.
// Outputs: Bounded one-worker probe options; no file or codec operation occurs.
ProbeOptions parse_options(wchar_t** args) {
    const auto maximum_mib = parse_positive(args[1], 128U);
    const auto block_kib = parse_positive(args[2], static_cast<std::uint32_t>(kResearchMaxBlockBytes / 1024U));
    const auto level = parse_positive(args[3], static_cast<std::uint32_t>(kMaxCompressionLevel));
    const std::wstring_view mode(args[4]);
    const auto policy = parse_policy(args[5]);
    if (block_kib * 1024U < kMinArchiveBlockBytes || (mode != L"standard" && mode != L"maximum") ||
        (policy != Policy::PortfolioAdaptive && policy != Policy::PortfolioMarkers)) {
        throw std::invalid_argument(
            "native portfolio probe requires 4..8192 KiB, a native mode and explicit portfolio");
    }
    return {std::filesystem::path(args[0]),
            maximum_mib * kMiB,
            {.block_size = block_kib * 1024U,
             .worker_count = 1U,
             .compression_level = static_cast<int>(level),
             .cpu_maximum = mode == L"maximum"},
            policy};
}

// Purpose: Compare complete actual native baseline and compact candidate payloads for one block.
// Inputs: Exact source/output spans, admitted ordinary options, reusable structured owners and report.
// Outputs: Exact restored bytes, strict nonexpansion and complete payload/codec timing accounting.
void probe_block(std::span<const std::byte> source, std::span<std::byte> restored, const ProbeOptions& options,
                 std::optional<StructuredCodecWorkspace>& encoder, std::optional<StructuredCodecWorkspace>& decoder,
                 ProbeReport& report) {
    const auto begin = Clock::now();
    const auto ordinary = encode_chunk_cpu(source, options.ordinary);
    const auto baseline_done = Clock::now();
    if (ordinary.blocks.size() != 1U || ordinary.blocks.front().encoded_len != ordinary.payload.size()) {
        throw std::runtime_error("native portfolio baseline block geometry differs");
    }
    const auto& block = ordinary.blocks.front();
    std::optional<std::vector<std::byte>> compact;
    if (source.size() >= kMinArchiveBlockBytes && (block.kind == BlockKind::Raw || block.kind == BlockKind::CpuZstd)) {
        if (!encoder) {
            encoder.emplace(options.ordinary.block_size, options.ordinary.compression_level);
        }
        compact = encoder->select_compact_payload(source, options.policy, block.encoded_len, report.counters);
    }
    const auto compact_done = Clock::now();
    const auto selected_bytes = compact ? compact->size() : ordinary.payload.size();
    if (compact) {
        if (!decoder) {
            decoder.emplace(options.ordinary.block_size);
        }
        decoder->restore_compact_payload(*compact, restored);
        ++report.compact_blocks;
    } else {
        decode_chunk_cpu(ordinary.payload, ordinary.blocks, restored, options.ordinary);
    }
    const auto restored_done = Clock::now();
    if (!std::ranges::equal(source, restored) || selected_bytes > ordinary.payload.size()) {
        throw std::runtime_error("native portfolio probe exact restoration or size rule differs");
    }
    report.source_crc = crc32(source, report.source_crc);
    report.restored_crc = crc32(restored, report.restored_crc);
    report.decoded += source.size();
    report.ordinary += ordinary.payload.size();
    report.selected += selected_bytes;
    ++report.blocks;
    const auto encoder_context = encoder ? encoder->workspace_bytes() : 0U;
    const auto encoder_scratch = encoder ? encoder->scratch_bytes() : 0U;
    const auto decoder_scratch = decoder ? decoder->scratch_bytes() : 0U;
    report.context_bytes = std::max(report.context_bytes, encoder_context);
    report.scratch_bytes = std::max(report.scratch_bytes, encoder_scratch + decoder_scratch);
    report.ordinary_seconds += std::chrono::duration<double>(baseline_done - begin).count();
    report.compact_seconds += std::chrono::duration<double>(compact_done - baseline_done).count();
    report.restore_seconds += std::chrono::duration<double>(restored_done - compact_done).count();
    std::cout << "record=" << report.blocks << ',' << source.size() << ',' << static_cast<unsigned>(block.kind) << ','
              << ordinary.payload.size() << ',' << (compact ? std::to_integer<unsigned>((*compact)[0]) : 0U) << ','
              << selected_bytes << '\n';
}

// Purpose: Report observed overall process memory, not the codec admission estimate.
// Inputs: None. Outputs: Peak working set and current private bytes, or zero on unsupported/failing counters.
void print_process_memory() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                             sizeof(counters))) {
        std::cout << "peak_process_working_set_bytes=" << counters.PeakWorkingSetSize
                  << "\nobserved_process_private_bytes=" << counters.PrivateUsage << '\n';
        return;
    }
#endif
    std::cout << "peak_process_working_set_bytes=0\nobserved_process_private_bytes=0\n";
}

// Purpose: Read a bounded immutable file once and compare independently recoverable actual payloads.
// Inputs: Admitted source and explicit one-worker policy; no archive destination.
// Outputs: Verified payload sizes, modeled same-descriptor native envelope and observed memory; writes no archive.
void probe_file(const ProbeOptions& options) {
    if (!std::filesystem::is_regular_file(options.input)) {
        throw std::invalid_argument("native portfolio probe requires a regular source");
    }
    const auto bytes = std::filesystem::file_size(options.input);
    const auto name_bytes = options.input.filename().u8string().size();
    if (bytes > options.maximum_bytes || name_bytes > 65535U) {
        throw std::invalid_argument("native portfolio source exceeds its admitted extent");
    }
    std::ifstream input(options.input, std::ios::binary);
    if (!input) {
        throw std::runtime_error("native portfolio source could not be opened");
    }
    const auto block_bytes = options.ordinary.block_size;
    std::optional<StructuredCodecWorkspace> encoder;
    std::optional<StructuredCodecWorkspace> decoder;
    std::vector<std::byte> source(block_bytes), restored(block_bytes);
    ProbeReport report;
    while (report.decoded < bytes) {
        const auto wanted = static_cast<std::size_t>(std::min<std::uint64_t>(block_bytes, bytes - report.decoded));
        input.read(reinterpret_cast<char*>(source.data()), static_cast<std::streamsize>(wanted));
        if (static_cast<std::size_t>(input.gcount()) != wanted) {
            throw std::runtime_error("native portfolio source changed during read");
        }
        probe_block(std::span(source).first(wanted), std::span(restored).first(wanted), options, encoder, decoder,
                    report);
    }
    if (input.peek() != std::ifstream::traits_type::eof() || report.source_crc != report.restored_crc) {
        throw std::runtime_error("native portfolio source extent or restored CRC differs");
    }
    const auto envelope = kSingleFileMetadataBytes + name_bytes + report.blocks * kBlockDescriptorBytes;
    std::cout << std::setprecision(10) << "schema=flitzzip.native-portfolio-probe.v1\ndecoded_bytes=" << report.decoded
              << "\nordinary_payload_bytes=" << report.ordinary << "\nselected_payload_bytes=" << report.selected
              << "\nmodeled_ordinary_archive_bytes=" << report.ordinary + envelope
              << "\nmodeled_selected_archive_bytes=" << report.selected + envelope << "\nblocks=" << report.blocks
              << "\ncompact_blocks=" << report.compact_blocks << "\noriginal_crc32=" << report.source_crc
              << "\nrestored_crc32=" << report.restored_crc << "\nordinary_seconds=" << report.ordinary_seconds
              << "\ncompact_seconds=" << report.compact_seconds << "\nrestore_seconds=" << report.restore_seconds
              << "\nobserved_encoder_context_bytes=" << report.context_bytes
              << "\nobserved_codec_scratch_bytes=" << report.scratch_bytes << "\narchive_writes=0\nverified=1\n";
    print_process_memory();
}

}  // namespace
}  // namespace flitzzip::research

// Purpose: Execute an explicit non-installed native payload comparison.
// Inputs: Windows UTF-16 arguments; source, maximum MiB, block KiB, base effort, ordinary mode and portfolio.
// Outputs: Exact diagnostic receipt or nonzero failure; never creates a FLZIP archive.
int wmain(int argc, wchar_t** argv) {
    using namespace flitzzip::research;
    try {
        if (argc != 7) {
            std::cerr << "Usage: flitzzip_native_portfolio_research INPUT MAX_MIB BLOCK_KIB LEVEL "
                         "standard|maximum portfolio-adaptive|portfolio-markers\n";
            return 2;
        }
        probe_file(parse_options(argv + 1));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}

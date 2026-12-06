#pragma once

#include <algorithm>
#include <array>
#include <ostream>
#include <string_view>

namespace flitzzip::cli {

inline constexpr std::string_view kBlockSizeUsage = "256|512|1024|2048|4096|8192|16384";

namespace detail {

// The full listing and individual topics share the same syntax. Examples are
// printed for archive workflows and never submitted to the execution routes.
struct UsageTopic {
    std::string_view name;
    std::string_view syntax;
    std::string_view example;
    bool uses_block_size = false;
};

inline constexpr auto kUsageTopics = std::to_array<UsageTopic>({
    {"compress",
     "  flitzzip_cli compress --output <archive.flzip> [options] [--] <path>...\n"
     "  flitzzip_cli compress --format flzip --output <archive> [--require-gpu|--force-cpu] [--workers <n>] "
     "[--inflight <n>] [--block-size-kib <KiB>]"
     " [--compression-level <1-9>] "
     "[--neutron-star|--cpu-maximum|--cpu-portfolio|--cpu-density|--cpu-packed|--cpu-history|--cpu-history-fast] "
     "[--compact-index] "
     "[--cpu-structured] "
     "[--verify-after-write] [--deduplicate [--deduplicate-cache-mib <24-384>] [--deduplicate-streaming]] "
     "[--sha256] [--defender-scan] [--] "
     "<path>...\n"
     "  flitzzip_cli compress --format <name> --output <archive> [--compression-level <1-9>] "
     "[--verify-after-write] [--sha256] [--defender-scan] [--] <path>...\n"
     "  Use formats --operations to find can_create=true and check effort and write verification support.\n"
     "  --cpu-maximum requires --force-cpu; also tries Zstandard 19 and 22 on ordinary blocks.\n"
     "  --cpu-structured requires --force-cpu, blocks at most 8192 KiB; tries reversible structured codecs.\n"
     "  Combine both CPU switches for exhaustive structured and high ordinary trials.\n"
     "  --cpu-portfolio requires --force-cpu and includes those choices plus bounded raw LZMA2.\n"
     "  --cpu-density additionally tries text-screened PPMd; readback may be substantially slower.\n"
     "  --cpu-packed tries bounded small-file density groups; requires --force-cpu, excludes --deduplicate.\n"
     "  --cpu-history tries bounded earlier-original references across 2-256 ordered directories; requires "
     "--force-cpu.\n"
     "  --cpu-history-fast uses faster history slabs and standard exact deduplication fallback; requires --force-cpu.\n"
     "  --compact-index tries bounded CPU metadata compression; requires --force-cpu.\n"
     "  --deduplicate reuses identical file data with --format flzip --force-cpu.\n"
     "  --deduplicate-cache-mib expands the admitted cache; one file can use up to one third.\n"
     "  --deduplicate-streaming checks larger exact duplicates against the private archive.\n",
     "flitzzip_cli compress --format zip --output backup.zip --verify-after-write -- folder", true},
    {"extract",
     "  flitzzip_cli extract --output <directory> [options] [--] <archive>\n"
     "  flitzzip_cli extract --format flzip --output <directory> [--require-gpu|--force-cpu] [--workers <n>] "
     "[--inflight <n>] [--member <archive-path>] [--overwrite] [--validate-before-publish] [--sha256] "
     "[--expect-sha256 <64-hex-digits>] [--defender-scan] [--] <archive.flzip>\n"
     "  flitzzip_cli extract --format <name> --output <directory> [--overwrite] [--sha256] "
     "[--expect-sha256 <64-hex-digits>] [--defender-scan] [--validate-before-publish] [--name-encoding "
     "utf8|system] "
     "[--member <archive-path>] [--z-alignment standard|flitzzip-legacy] [--] <archive>\n"
     "  Use formats --operations to find can_extract=true. Omit --format to detect the format automatically.\n"
     "  --member restores one FLZIP, ZIP, or supported ZIPX file by its case-sensitive path from inspect --json.\n",
     "flitzzip_cli extract --output restored -- backup.zip"},
    {"inspect",
     "  flitzzip_cli inspect [--json] [--summary] [--output <directory> [--overwrite]] [--name-encoding utf8|system] "
     "[--expect-sha256 <64-hex-digits>] [--] <archive>\n"
     "  Use formats --operations to find can_inspect=true and inspect_name_encoding=true.\n",
     "flitzzip_cli inspect --json --output restored -- backup.zip"},
    {"verify",
     "  flitzzip_cli verify [--json] [--require-gpu|--force-cpu] [--workers <n>] [--inflight <n>] [--sha256] "
     "[--expect-sha256 <64-hex-digits>] [--defender-scan] [--name-encoding utf8|system] "
     "[--z-alignment standard|flitzzip-legacy] [--] <archive>\n"
     "  Use formats --operations to find can_verify=true. Native FLZIP accepts GPU and worker options.\n"
     "  For supported verifiers, extract_name_encoding=true also identifies member name encoding support.\n",
     "flitzzip_cli verify --json -- backup.zip"},
    {"identify", "  flitzzip_cli identify [--json] [--] <archive>\n", "flitzzip_cli identify --json -- backup.zip"},
    {"formats", "  flitzzip_cli formats [--operations|--json]\n", "flitzzip_cli formats --json"},
    {"dependency-check", "  flitzzip_cli dependency-check\n", {}},
    {"gpu-info", "  flitzzip_cli gpu-info\n", {}},
    {"gpu-diagnostic",
     "  flitzzip_cli gpu-diagnostic [--seconds <1-30>] [--buffer-mib <16-512>] [--inner-iterations <1-4096>]\n",
     {}},
    {"memory-benchmark",
     "  flitzzip_cli memory-benchmark --size-mib <n> --profile "
     "Mixed|Compressible|Incompressible|RepeatedRecord|SparseRecord|LongSparseRecord|SegmentedRecords "
     "[--require-gpu|--force-cpu] [--workers <n>] [--block-size-kib <KiB>]"
     " [--compression-level <1-9>] [--neutron-star] [--inflight <n>] [--decode-inflight <n>] [--plan-only]\n"
     "  flitzzip_cli memory-benchmark --source-file <file> --source-sha256 <lowercase-hex> [--plan-only] "
     "[--require-gpu|--force-cpu] [--workers <n>] [--block-size-kib <KiB>]"
     " [--compression-level <1-9>] [--neutron-star] [--inflight <n>] [--decode-inflight <n>]\n"
     "  flitzzip_cli memory-benchmark --source-stdin --source-bytes <1-4294967295> "
     "--source-sha256 <lowercase-hex> [--neutron-star] [--plan-only] [the same corpus options]\n",
     {},
     true},
    {"benchmark-suite",
     "  flitzzip_cli benchmark-suite [--size-mib <n>] [--profile "
     "Mixed|Compressible|Incompressible|RepeatedRecord|SparseRecord|LongSparseRecord|SegmentedRecords] "
     "[--workers "
     "<n>] [--block-size-kib <KiB>]"
     " [--compression-level <1-9>] [--tune] [--tune-levels]\n",
     {},
     true},
});

// Keep the legal block sizes in one place across three command synopses.
inline void print_block_sizes(std::ostream& output) {
    output << "  Supported block sizes in KiB are " << kBlockSizeUsage << ".\n";
}

}  // namespace detail

// Purpose: Print one command's synopsis and optional example.
// Inputs: `output` is a borrowed stream and `name` is an exact command name.
// Outputs: Returns true on a known topic. An unknown topic returns false and writes nothing.
inline bool print_command_usage(std::ostream& output, std::string_view name) {
    const auto found = std::ranges::find(detail::kUsageTopics, name, &detail::UsageTopic::name);
    if (found == detail::kUsageTopics.end()) {
        return false;
    }
    output << "FlitzZip CLI\nUsage:\n" << found->syntax;
    if (found->uses_block_size) {
        detail::print_block_sizes(output);
    }
    if (!found->example.empty()) {
        output << "\nExample\n  " << found->example << '\n';
    }
    return true;
}

// Purpose: Print the general CLI help without loading settings or initializing a runtime.
// Inputs: `output` is a borrowed stream.
// Outputs: Writes all registered command synopses in display order.
inline void print_usage(std::ostream& output) {
    output << "FlitzZip CLI\nUsage:\n"
           << "  flitzzip_cli --help\n"
           << "  flitzzip_cli --version\n"
           << "  flitzzip_cli help <command>\n";
    for (const auto& topic : detail::kUsageTopics) {
        output << topic.syntax;
    }
    detail::print_block_sizes(output);
    output << "  Use -- before positional paths in compress, extract, inspect, verify, or identify to preserve "
              "option-shaped filenames.\n";
}

}  // namespace flitzzip::cli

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
     " [--compression-level <1-9>] [--neutron-star] "
     "[--verify-after-write] [--sha256] [--defender-scan] <path>...\n"
     "  flitzzip_cli compress --format "
     "zip|tar|tar.gz|tgz|tar.bz2|tbz|tbz2|tar.zst|tzst|gz|gzip|bz2|bzip2|zst|zstd|z|compress|cpio|cpio.gz|"
     "cpgz|ar --output <archive> [--compression-level <1-9>] "
     "[--verify-after-write] [--sha256] [--defender-scan] <path>...\n"
     "  Write verification is available for formats marked can_verify_after_write=true in formats --operations.\n",
     "flitzzip_cli compress --format zip --output backup.zip --verify-after-write -- folder", true},
    {"extract",
     "  flitzzip_cli extract --output <directory> [options] [--] <archive>\n"
     "  flitzzip_cli extract --format flzip --output <directory> [--require-gpu|--force-cpu] [--workers <n>] "
     "[--inflight <n>] [--overwrite] [--validate-before-publish] [--sha256] "
     "[--expect-sha256 <64-hex-digits>] [--defender-scan] <archive.flzip>\n"
     "  flitzzip_cli extract --format "
     "auto|zip|zipx|tar|tar.gz|tgz|tar.bz2|tbz|tbz2|tar.xz|txz|tar.lz|tlz|tar.zst|tzst|gz|gzip|bz2|bzip2|xz|lzma|"
     "lz|lzip|zst|zstd|z|compress|b64|base64|hqx|binhex|xxe|xxencode|uue|uu|macbinary|macbin|cab|iso|cpio|cpio."
     "gz|cpgz|ar|arj|arc|ark|deb|rpm|7z|lha|lzh|wim|swm|xar --output <directory> [--overwrite] [--sha256] "
     "[--expect-sha256 <64-hex-digits>] [--defender-scan] [--validate-before-publish] [--name-encoding "
     "utf8|system] "
     "[--z-alignment standard|flitzzip-legacy] <archive>\n",
     "flitzzip_cli extract --output restored -- backup.zip"},
    {"inspect",
     "  flitzzip_cli inspect [--json] [--summary] [--output <directory> [--overwrite]] [--name-encoding utf8|system] "
     "[--expect-sha256 <64-hex-digits>] [--] <archive>\n",
     "flitzzip_cli inspect --json --output restored -- backup.zip"},
    {"verify",
     "  flitzzip_cli verify [--json] [--require-gpu|--force-cpu] [--workers <n>] [--inflight <n>] [--sha256] "
     "[--expect-sha256 <64-hex-digits>] [--defender-scan] [--name-encoding utf8|system] "
     "[--z-alignment standard|flitzzip-legacy] <archive>\n"
     "  FLZIP accepts GPU and worker options. AR, DEB, CPIO, CPIO.GZ and RPM accept a member name encoding.\n",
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

// Return false on an unknown topic without writing. Known topics print their
// syntax and example without an archive, settings or an initialized runtime.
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

// List normal file operations before diagnostics and the standalone measurement commands.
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

#include "cli/format_output.hpp"
#include "cli/inspection_output.hpp"
#include "cli/usage_output.hpp"
#include "cli/statistics_output.hpp"
#include "cli/verification_output.hpp"
#include "cli/memory_benchmark.hpp"
#include "cli/memory_benchmark_source.hpp"
#include "core/host_memory_budget.hpp"
#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/archive_name_encoding.hpp"
#include "core/archive_operations.hpp"
#include "core/checksum.hpp"
#include "core/defender_scan.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/integrity.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"
#include "gpu/gpu_codec.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#elif defined(__linux__)
#include "cli/argument_text.hpp"
#else
#error "FlitzZip CLI is supported for Windows product and Linux engineering contexts only"
#endif

namespace {

#if defined(_WIN32)
// Purpose: Preserve Windows Unicode arguments before parsing command options.
// Inputs: One UTF-16 argument from the wide-character CRT entry point.
// Outputs: Returns exact UTF-8 text; rejects invalid UTF-16 rather than using code-page replacement characters.
std::string encode_cli_argument(std::wstring_view argument) {
    if (argument.empty()) {
        return {};
    }
    if (argument.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw flitzzip::ArchiveError("command-line argument exceeds conversion limits");
    }
    const auto length = static_cast<int>(argument.size());
    const auto size =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, argument.data(), length, nullptr, 0, nullptr, nullptr);
    if (size == 0) {
        throw flitzzip::ArchiveError("command-line argument contains invalid Unicode");
    }
    std::string encoded(static_cast<std::size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, argument.data(), length, encoded.data(), size, nullptr,
                            nullptr) != size) {
        throw flitzzip::ArchiveError("command-line Unicode conversion failed");
    }
    return encoded;
}
#endif

// Purpose: Convert UTF-8 command arguments to native filesystem paths without the ANSI code page.
// Inputs: An argument value already encoded or validated by the native CLI entry point.
// Outputs: Returns the corresponding native path without changing its spelling or resolving it.
std::filesystem::path cli_path_argument(const std::string& argument) {
    return std::filesystem::path(std::u8string(argument.begin(), argument.end()));
}

void assign_archive_argument(std::filesystem::path& archive, std::span<const std::string> operands,
                             std::string_view command) {
    if (!archive.empty() || operands.size() != 1U || operands.front().empty()) {
        throw flitzzip::ArchiveError(std::string(command) + " accepts exactly one archive");
    }
    archive = cli_path_argument(operands.front());
}

// Purpose: Resolve a CLI format token and optional auto-detection into one concrete archive format.
// Inputs: `format_token` is the user token, `archive_path` is used only for `auto`, and `allow_auto` gates
// auto-detection. Outputs: Returns a concrete format; throws `ArchiveError` for unknown tokens or unsupported
// auto-detection.
flitzzip::ArchiveFormat resolve_cli_archive_format(const std::string& format_token,
                                                   const std::filesystem::path& archive_path, bool allow_auto) {
    const auto parsed = flitzzip::parse_archive_format_token(format_token);
    if (!parsed.has_value()) {
        throw flitzzip::ArchiveError("unknown archive format: " + format_token);
    }
    if (*parsed != flitzzip::ArchiveFormat::Auto) {
        return *parsed;
    }
    if (!allow_auto) {
        throw flitzzip::ArchiveError("archive format auto-detection is only supported for extraction and identify");
    }
    const auto detected = flitzzip::detect_archive_format(archive_path);
    if (detected == flitzzip::ArchiveFormat::Unknown) {
        throw flitzzip::ArchiveError("unable to detect archive format: " +
                                     flitzzip::path_diagnostic_utf8(archive_path));
    }
    return detected;
}

// Purpose: Reject recognized archive formats that FlitzZip can identify but cannot yet process.
// Inputs: `format` is a concrete archive format and `operation` is `create` or `extract`.
// Outputs: Returns normally for implemented formats; throws a clear non-implementation error otherwise.
void reject_unsupported_cli_format(flitzzip::ArchiveFormat format, std::string_view operation) {
    flitzzip::require_store_candidate_archive_format_available(format);
    const auto& info = flitzzip::archive_format_info(format);
    const bool supported = operation == "create" ? info.can_create : info.can_extract;
    if (!supported) {
        throw flitzzip::ArchiveError(std::string("archive format recognized but not yet implemented for ") +
                                     std::string(operation) + ": " + info.key);
    }
}

// Print the stable key/value report for a completed integrity check.
void print_integrity_result(const flitzzip::IntegrityResult& hash, std::string_view key_prefix = "integrity") {
    std::cout << key_prefix << "_algorithm=" << hash.algorithm << "\n";
    std::cout << key_prefix << "_target=" << hash.target << "\n";
    std::cout << key_prefix << "_sha256=" << hash.hex_digest << "\n";
    std::cout << key_prefix << "_bytes=" << hash.bytes_hashed << "\n";
    std::cout << key_prefix << "_files=" << hash.files_hashed << "\n";
    std::cout << key_prefix << "_directories=" << hash.directories_hashed << "\n";
}

void print_expected_sha256_match(const flitzzip::IntegrityResult& hash) {
    print_integrity_result(hash);
    std::cout << "integrity_sha256_match=true\n";
}

// Require a clean Defender result. Text commands receive diagnostics before
// enforcement. A JSON command can leave stdout untouched until completion.
void require_defender_scan(const std::filesystem::path& path, std::ostream* summary = &std::cout) {
    const auto scan = flitzzip::scan_with_windows_defender(path, flitzzip::DefenderScanMode::FullPath);
    if (summary) {
        *summary << "defender_attempted=" << (scan.attempted ? "true" : "false") << "\n";
        *summary << "defender_clean=" << (scan.clean ? "true" : "false") << "\n";
        *summary << "defender_timed_out=" << (scan.timed_out ? "true" : "false") << "\n";
        *summary << "defender_exit_code=" << scan.exit_code << "\n";
    }
    flitzzip::require_clean_defender_scan(scan, path);
}

// Purpose: Print AMD HIP dependency state in a stable machine-readable format.
// Inputs: `info` is the GPU/runtime status returned by the backend.
// Outputs: Writes one key/value block to stdout.
void print_gpu_info(const flitzzip::GpuInfo& info) {
    std::cout << "hip_compiled=" << (info.hip_compiled ? "true" : "false") << "\n";
    std::cout << "hip_runtime_loadable=" << (info.hip_runtime_loadable ? "true" : "false") << "\n";
    std::cout << "hip_kernel_loadable=" << (info.hip_kernel_loadable ? "true" : "false") << "\n";
    std::cout << "hip_runtime_name=" << info.runtime_name << "\n";
    std::cout << "hip_runtime_version=" << flitzzip::hip_runtime_version_text(info.runtime_version) << "\n";
    std::cout << "hip_stream_ordered_allocator_supported="
              << (info.stream_ordered_allocator_supported ? "true" : "false") << "\n";
    std::cout << "available=" << (info.available ? "true" : "false") << "\n";
    std::cout << "device_count=" << info.device_count << "\n";
    std::cout << "selected_device=" << info.selected_device << "\n";
    std::cout << "vram_total_bytes=" << info.vram_total_bytes << "\n";
    std::cout << "vram_free_bytes=" << info.vram_free_bytes << "\n";
    std::cout << "device_name=" << info.device_name << "\n";
    std::cout << "gcn_arch=" << info.gcn_arch << "\n";
    std::cout << "status=" << info.status << "\n";
}

// Purpose: Print HIP-only diagnostic results in a stable machine-readable format.
// Inputs: `result` is the completed diagnostic output.
// Outputs: Writes one key/value block to stdout.
void print_gpu_diagnostic(const flitzzip::GpuDiagnosticResult& result) {
    std::cout << "hip_compiled=" << (result.info.hip_compiled ? "true" : "false") << "\n";
    std::cout << "hip_runtime_loadable=" << (result.info.hip_runtime_loadable ? "true" : "false") << "\n";
    std::cout << "hip_runtime_name=" << result.info.runtime_name << "\n";
    std::cout << "hip_runtime_version=" << flitzzip::hip_runtime_version_text(result.info.runtime_version) << "\n";
    std::cout << "available=" << (result.info.available ? "true" : "false") << "\n";
    std::cout << "device_name=" << result.info.device_name << "\n";
    std::cout << "gcn_arch=" << result.info.gcn_arch << "\n";
    std::cout << "diagnostic_bytes=" << result.bytes << "\n";
    std::cout << "diagnostic_kernel_launches=" << result.kernel_launches << "\n";
    std::cout << "diagnostic_kernel_ms=" << result.kernel_ms << "\n";
    std::cout << "diagnostic_h2d_bytes=" << result.h2d_bytes << "\n";
    std::cout << "diagnostic_d2h_bytes=" << result.d2h_bytes << "\n";
    std::cout << "diagnostic_device_allocation_bytes=" << result.device_allocation_bytes << "\n";
    std::cout << "diagnostic_checksum=" << result.checksum << "\n";
    std::cout << "diagnostic_wall_seconds=" << result.wall_seconds << "\n";
}

// Purpose: Convert AMD HIP dependency status into deterministic installer-friendly process codes.
// Inputs: `info` is the GPU/runtime status returned by the backend.
// Outputs: Returns 0 when a HIP build, runtime, and AMD device are available; otherwise returns a stable nonzero code.
int dependency_exit_code(const flitzzip::GpuInfo& info) {
    if (!info.hip_compiled) {
        return 10;
    }
    if (!info.hip_runtime_loadable) {
        return 11;
    }
    if (!info.available) {
        return info.device_count != 0 ? 13 : 12;
    }
    return 0;
}

// Purpose: Read the value following a named command-line flag.
// Inputs: `args` is the full argument vector, `index` is the current flag index and is advanced, and `name` is the flag
// label for diagnostics. Outputs: Returns the following argument value; throws `ArchiveError` when the value is
// missing.
std::string require_arg(const std::vector<std::string>& args, std::size_t& index, const char* name) {
    if (index + 1 >= args.size()) {
        throw flitzzip::ArchiveError(std::string("missing value for ") + name);
    }
    ++index;
    return args[index];
}

// Consume one expected archive digest while preserving the command-specific duplicate diagnostic.
void read_expected_sha256_option(const std::vector<std::string>& args, std::size_t& index,
                                 std::optional<std::string>& expected) {
    if (expected) {
        throw flitzzip::ArchiveError(args.front() + " accepts only one --expect-sha256 value");
    }
    expected = flitzzip::normalize_expected_sha256(require_arg(args, index, "--expect-sha256"));
}

// Purpose: Parse an unsigned 32-bit tuning argument.
// Inputs: `args` is the full argument vector, `index` is the current flag index and is advanced, and `name` is the flag
// label for diagnostics. Outputs: Returns the parsed integer; throws `ArchiveError` when the value is invalid.
std::uint32_t require_u32_arg(const std::vector<std::string>& args, std::size_t& index, const char* name) {
    const auto text = require_arg(args, index, name);
    std::uint64_t value = 0;
    const auto* begin = text.data();
    const auto* end = begin + text.size();
    const auto parsed = std::from_chars(begin, end, value, 10);
    if (parsed.ec != std::errc{} || parsed.ptr != end || value > std::numeric_limits<std::uint32_t>::max()) {
        throw flitzzip::ArchiveError(std::string("invalid value for ") + name + ": " + text);
    }
    return static_cast<std::uint32_t>(value);
}

// Purpose: Parse a bounded signed integer tuning argument.
// Inputs: `args` is the full argument vector, `index` is the current flag index and is advanced, `name` labels
// diagnostics, and `minimum`/`maximum` define the accepted range. Outputs: Returns the parsed integer; throws
// `ArchiveError` when the value is invalid or out of range.
int require_int_arg(const std::vector<std::string>& args, std::size_t& index, const char* name, int minimum,
                    int maximum) {
    const auto text = require_arg(args, index, name);
    int value = 0;
    const auto* begin = text.data();
    const auto* end = begin + text.size();
    const auto parsed = std::from_chars(begin, end, value, 10);
    if (parsed.ec != std::errc{} || parsed.ptr != end || value < minimum || value > maximum) {
        throw flitzzip::ArchiveError(std::string("invalid value for ") + name + ": " + text);
    }
    return value;
}

// Purpose: Parse a supported FLZIP block size in KiB for compression and benchmarking.
// Inputs: `args` is the full argument vector, `index` is the current flag index and is advanced, and `name` labels
// diagnostics. Outputs: Returns a production-supported block size in bytes; throws `ArchiveError` for unsupported
// values.
std::uint32_t require_block_size_kib_arg(const std::vector<std::string>& args, std::size_t& index, const char* name) {
    const auto kib = require_u32_arg(args, index, name);
    switch (kib) {
    case 256U:
    case 512U:
    case 1024U:
    case 2048U:
    case 4096U:
    case 8192U:
    case 16384U:
        return kib * 1024U;
    default:
        throw flitzzip::ArchiveError("unsupported block size; use 256, 512, 1024, 2048, 4096, 8192, or 16384 KiB");
    }
}

struct CliCompressCommand {
    std::string format = "flzip";
    bool require_gpu = false;
    bool force_cpu = false;
    std::uint32_t workers = 0;
    std::uint32_t inflight = 0;
    std::uint32_t block_size = flitzzip::kDefaultArchiveBlockBytes;
    bool flzip_tuning_requested = false;
    int compression_level = flitzzip::kDefaultCompressionLevel;
    bool compression_level_requested = false;
    bool neutron_star = false;
    bool cpu_maximum = false;
    bool cpu_structured = false;
    bool cpu_portfolio = false;
    bool cpu_density = false;
    bool cpu_packed = false;
    bool cpu_history = false;
    bool cpu_history_fast = false;
    bool compact_index = false;
    bool verify_after_write = false;
    bool deduplicate = false;
    std::uint32_t deduplication_cache_mib = 0;
    bool deduplicate_streaming = false;
    bool sha256 = false;
    bool defender_scan = false;
    std::filesystem::path output;
    std::vector<std::filesystem::path> sources;
};

struct CliExtractCommand {
    std::string format = "auto";
    std::optional<flitzzip::ArchivePathEncoding> name_encoding;
    flitzzip::UnixCompressAlignment z_alignment = flitzzip::UnixCompressAlignment::Automatic;
    bool require_gpu = false;
    bool force_cpu = false;
    std::uint32_t workers = 0;
    std::uint32_t inflight = 0;
    bool flzip_tuning_requested = false;
    bool overwrite = false;
    bool sha256 = false;
    bool defender_scan = false;
    bool validate_before_publish = false;
    std::optional<std::string> member;
    std::optional<std::string> expected_sha256;
    std::filesystem::path output;
    std::filesystem::path archive;
};

struct CliVerifyCommand {
    flitzzip::UnixCompressAlignment z_alignment = flitzzip::UnixCompressAlignment::Automatic;
    std::optional<flitzzip::ArchivePathEncoding> name_encoding;
    bool json = false;
    bool require_gpu = false;
    bool force_cpu = false;
    std::uint32_t workers = 0;
    std::uint32_t inflight = 0;
    bool flzip_tuning_requested = false;
    bool sha256 = false;
    bool defender_scan = false;
    std::optional<std::string> expected_sha256;
    std::filesystem::path archive;
};

// Purpose: Reject FLZIP-only tuning flags for compatibility create backends.
// Inputs: `label` names the compatibility backend and the booleans are parsed command flags.
// Outputs: Returns normally when no FLZIP-only flags were used; throws `ArchiveError` otherwise.
void reject_compat_create_tuning(std::string_view label, bool require_gpu, bool force_cpu,
                                 bool flzip_tuning_requested) {
    if (require_gpu || force_cpu || flzip_tuning_requested) {
        throw flitzzip::ArchiveError(std::string(label) + " compatibility does not support FLZIP GPU, worker, "
                                                          "or block-size flags");
    }
}

// Purpose: Reject a compression-level request for stored or fixed-level create backends.
// Inputs: `label` names the backend and `compression_level_requested` records whether the flag was passed.
// Outputs: Returns normally when no level was requested; throws `ArchiveError` otherwise.
void reject_compat_compression_level(std::string_view label, bool compression_level_requested) {
    if (compression_level_requested) {
        throw flitzzip::ArchiveError(std::string(label) + " compatibility does not support compression-level flags");
    }
}

// Purpose: Reject FLZIP-only tuning flags for compatibility extract backends.
// Inputs: `label` names the compatibility backend and the booleans are parsed command flags.
// Outputs: Returns normally when no FLZIP-only flags were used; throws `ArchiveError` otherwise.
void reject_compat_extract_tuning(std::string_view label, bool require_gpu, bool force_cpu,
                                  bool flzip_tuning_requested) {
    if (require_gpu || force_cpu || flzip_tuning_requested) {
        throw flitzzip::ArchiveError(std::string(label) +
                                     " compatibility does not support FLZIP GPU, worker, or in-flight flags");
    }
}

// Purpose: Normalize the explicit ordered-snapshot profiles before normal CPU finalization.
// Inputs: Parsed creation flags. Outputs: Enables the exact profile-specific incumbent or rejects incompatible choices.
void finalize_history_compress_mode(CliCompressCommand& command) {
    if (!command.cpu_history && !command.cpu_history_fast) {
        return;
    }
    if (command.cpu_history && command.cpu_history_fast) {
        throw flitzzip::ArchiveError("--cpu-history and --cpu-history-fast are separate profiles");
    }
    if (command.cpu_packed || command.cpu_density || command.cpu_portfolio || command.cpu_structured ||
        command.cpu_maximum || command.neutron_star || command.deduplicate || command.require_gpu ||
        !command.force_cpu) {
        throw flitzzip::ArchiveError(
            "CPU history requires --force-cpu and excludes other CPU/GPU modes and --deduplicate");
    }
    command.compact_index = true;
    if (command.cpu_history_fast) {
        command.deduplicate = true;
        command.deduplicate_streaming = true;
    } else {
        command.cpu_packed = true;
    }
}

// Purpose: Admit an explicit packed density request before normal CPU profile finalization.
// Inputs: Parsed creation flags. Outputs: Enables the existing density choices or rejects incompatible combinations.
void finalize_packed_compress_mode(CliCompressCommand& command) {
    if (command.cpu_packed) {
        if (command.cpu_density || command.cpu_portfolio || command.cpu_structured || command.cpu_maximum) {
            throw flitzzip::ArchiveError("--cpu-packed already includes all CPU density choices");
        }
        if (!command.force_cpu || command.require_gpu || command.neutron_star || command.deduplicate) {
            throw flitzzip::ArchiveError("--cpu-packed requires --force-cpu and excludes GPU modes and --deduplicate");
        }
        command.cpu_density = true;
    }
}

// Purpose: Normalize the explicit compression profile and reject incompatible backend flags.
// Inputs: Parsed command with requested CPU/HIP modes and base level.
// Outputs: Updates only implied mode settings or throws before any archive operation.
void finalize_compress_mode(CliCompressCommand& command) {
    finalize_history_compress_mode(command);
    finalize_packed_compress_mode(command);
    if (command.compact_index && (!command.force_cpu || command.require_gpu || command.neutron_star)) {
        throw flitzzip::ArchiveError("--compact-index requires explicit CPU-only FLZIP creation");
    }
    if (command.cpu_density && (command.cpu_portfolio || command.cpu_structured || command.cpu_maximum)) {
        throw flitzzip::ArchiveError(
            "--cpu-density already includes --cpu-portfolio, --cpu-maximum and --cpu-structured");
    }
    if (command.cpu_density && (!command.force_cpu || command.require_gpu || command.neutron_star)) {
        throw flitzzip::ArchiveError(
            "--cpu-density requires --force-cpu and excludes --require-gpu and --neutron-star");
    }
    if (command.cpu_portfolio && (command.cpu_structured || command.cpu_maximum)) {
        throw flitzzip::ArchiveError("--cpu-portfolio already includes --cpu-maximum and --cpu-structured");
    }
    if (command.cpu_portfolio && (!command.force_cpu || command.require_gpu || command.neutron_star)) {
        throw flitzzip::ArchiveError(
            "--cpu-portfolio requires --force-cpu and excludes --require-gpu and --neutron-star");
    }
    if ((command.cpu_maximum || command.cpu_structured) &&
        (!command.force_cpu || command.require_gpu || command.neutron_star)) {
        throw flitzzip::ArchiveError(
            command.cpu_structured
                ? "--cpu-structured requires --force-cpu and excludes --require-gpu and --neutron-star"
                : "--cpu-maximum requires --force-cpu and excludes --require-gpu and --neutron-star");
    }
    if ((command.cpu_maximum || command.cpu_portfolio || command.cpu_density) && !command.compression_level_requested) {
        command.compression_level = flitzzip::kMaxCompressionLevel;
    }
    if (command.neutron_star) {
        if (command.force_cpu ||
            (command.compression_level_requested && command.compression_level != flitzzip::kMaxCompressionLevel)) {
            throw flitzzip::ArchiveError("--neutron-star excludes --force-cpu and requires compression level 9");
        }
        command.require_gpu = true;
        command.compression_level = flitzzip::kMaxCompressionLevel;
    }
}

// Purpose: Parse `compress` command options without running filesystem operations.
// Inputs: `args` is the complete CLI argument vector whose first item is `compress`.
// Outputs: Returns parsed compression command data; throws `ArchiveError` for unknown or invalid flags.
CliCompressCommand parse_compress_command(const std::vector<std::string>& args) {
    CliCompressCommand command;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--") {
            for (std::size_t source_index = i + 1; source_index < args.size(); ++source_index) {
                command.sources.push_back(cli_path_argument(args[source_index]));
            }
            break;
        } else if (args[i] == "--format") {
            command.format = require_arg(args, i, "--format");
        } else if (args[i] == "--output") {
            command.output = cli_path_argument(require_arg(args, i, "--output"));
        } else if (args[i] == "--require-gpu") {
            command.require_gpu = true;
        } else if (args[i] == "--force-cpu") {
            command.force_cpu = true;
        } else if (args[i] == "--workers") {
            command.workers = require_u32_arg(args, i, "--workers");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--inflight") {
            command.inflight = require_u32_arg(args, i, "--inflight");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--block-size-kib") {
            command.block_size = require_block_size_kib_arg(args, i, "--block-size-kib");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--compression-level") {
            command.compression_level = require_int_arg(args, i, "--compression-level", flitzzip::kMinCompressionLevel,
                                                        flitzzip::kMaxCompressionLevel);
            command.compression_level_requested = true;
        } else if (args[i] == "--verify-after-write") {
            command.verify_after_write = true;
        } else if (args[i] == "--deduplicate") {
            command.deduplicate = true;
        } else if (args[i] == "--deduplicate-cache-mib") {
            command.deduplication_cache_mib = require_u32_arg(args, i, "--deduplicate-cache-mib");
            if (command.deduplication_cache_mib == 0U) {
                throw flitzzip::ArchiveError("deduplication cache must be between 24 and 384 MiB");
            }
        } else if (args[i] == "--deduplicate-streaming") {
            command.deduplicate_streaming = true;
        } else if (args[i] == "--neutron-star") {
            command.neutron_star = true;
        } else if (args[i] == "--cpu-maximum") {
            command.cpu_maximum = true;
        } else if (args[i] == "--cpu-structured") {
            command.cpu_structured = true;
        } else if (args[i] == "--cpu-portfolio") {
            command.cpu_portfolio = true;
        } else if (args[i] == "--compact-index") {
            command.compact_index = true;
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--cpu-history-fast") {
            command.cpu_history_fast = true;
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--cpu-history") {
            command.cpu_history = true;
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--cpu-packed") {
            command.cpu_packed = true;
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--cpu-density") {
            command.cpu_density = true;
        } else if (args[i] == "--sha256") {
            command.sha256 = true;
        } else if (args[i] == "--defender-scan") {
            command.defender_scan = true;
        } else if (args[i].starts_with("--")) {
            throw flitzzip::ArchiveError("unknown compress argument: " + args[i]);
        } else {
            command.sources.push_back(cli_path_argument(args[i]));
        }
    }
    if (command.deduplication_cache_mib != 0U && !command.deduplicate) {
        throw flitzzip::ArchiveError("--deduplicate-cache-mib requires --deduplicate");
    }
    if (command.deduplicate_streaming && !command.deduplicate) {
        throw flitzzip::ArchiveError("--deduplicate-streaming requires --deduplicate");
    }
    finalize_compress_mode(command);
    return command;
}

// Purpose: Run the selected create backend after command-line validation.
// Inputs: `archive_format` is concrete and `command` contains parsed compression options, including optional read-back.
// Outputs: Returns operation statistics; throws for unsupported formats or backend errors.
flitzzip::OperationStats compress_by_format(flitzzip::ArchiveFormat archive_format, const CliCompressCommand& command) {
    if ((command.cpu_history || command.cpu_history_fast) && archive_format != flitzzip::ArchiveFormat::FlitzZip) {
        throw flitzzip::ArchiveError("CPU history mode is available only for native FLZIP creation");
    }
    if (command.compact_index && archive_format != flitzzip::ArchiveFormat::FlitzZip) {
        throw flitzzip::ArchiveError("compact index is available only for native FLZIP creation");
    }
    if (command.cpu_packed && archive_format != flitzzip::ArchiveFormat::FlitzZip) {
        throw flitzzip::ArchiveError("CPU packed mode is available only for native FLZIP creation");
    }
    if ((command.cpu_portfolio || command.cpu_density) && archive_format != flitzzip::ArchiveFormat::FlitzZip) {
        throw flitzzip::ArchiveError(command.cpu_density
                                         ? "CPU density mode is available only for native FLZIP creation"
                                         : "CPU portfolio mode is available only for native FLZIP creation");
    }
    if ((command.cpu_maximum || command.cpu_structured) && archive_format != flitzzip::ArchiveFormat::FlitzZip) {
        throw flitzzip::ArchiveError(command.cpu_structured
                                         ? "CPU structured mode is available only for native FLZIP creation"
                                         : "CPU maximum mode is available only for native FLZIP creation");
    }
    if (command.neutron_star && archive_format != flitzzip::ArchiveFormat::FlitzZip) {
        throw flitzzip::ArchiveError("Neutron star mode is available only for native FLZIP creation");
    }
    const auto tuning = flitzzip::archive_tuning_support(archive_format);
    if (!tuning.create_label.empty()) {
        reject_compat_create_tuning(tuning.create_label, command.require_gpu, command.force_cpu,
                                    command.flzip_tuning_requested);
        if (!tuning.accepts_compression_level) {
            reject_compat_compression_level(tuning.create_label, command.compression_level_requested);
        }
    }
    flitzzip::CompressOptions options;
    options.gpu_required = command.require_gpu;
    options.force_cpu = command.force_cpu;
    options.worker_count = command.workers;
    options.max_inflight_chunks = command.inflight;
    options.block_size = command.block_size;
    options.compression_level = command.compression_level;
    if (command.cpu_density) {
        options.compression_mode = flitzzip::NativeCompressionMode::CpuDensity;
    } else if (command.cpu_portfolio) {
        options.compression_mode = flitzzip::NativeCompressionMode::CpuPortfolio;
    } else if (command.cpu_structured) {
        options.compression_mode = command.cpu_maximum ? flitzzip::NativeCompressionMode::CpuStructuredMaximum
                                                       : flitzzip::NativeCompressionMode::CpuStructured;
    } else if (command.cpu_maximum) {
        options.compression_mode = flitzzip::NativeCompressionMode::CpuMaximum;
    } else if (command.neutron_star) {
        options.compression_mode = flitzzip::NativeCompressionMode::NeutronStar;
    }
    options.verify_after_write = command.verify_after_write;
    options.deduplicate = command.deduplicate;
    options.deduplication_cache_bytes = static_cast<std::uint64_t>(command.deduplication_cache_mib) * 1024U * 1024U;
    options.deduplicate_streaming = command.deduplicate_streaming;
    options.history = command.cpu_history || command.cpu_history_fast;
    options.history_profile =
        command.cpu_history_fast ? flitzzip::NativeHistoryProfile::Practical : flitzzip::NativeHistoryProfile::Density;
    options.pack_small_files = command.cpu_packed;
    options.compact_index = command.compact_index;
    return flitzzip::create_archive_as(archive_format, command.sources, command.output, options);
}

// Purpose: Execute the `compress` CLI command.
// Inputs: `args` is the full argument vector beginning with `compress`.
// Outputs: Returns a process exit code, fails closed on an enabled Defender scan, and writes successful operation
// telemetry to stdout.
int run_compress_command(const std::vector<std::string>& args) {
    const auto command = parse_compress_command(args);
    if (command.output.empty() || command.sources.empty()) {
        flitzzip::cli::print_usage(std::cout);
        return 2;
    }
    (void)flitzzip::admit_backend_intent(command.require_gpu, command.force_cpu,
                                         flitzzip::BackendRequestOrigin::CommandLine);
    const auto archive_format = resolve_cli_archive_format(command.format, command.output, false);
    reject_unsupported_cli_format(archive_format, "create");
    const auto stats = compress_by_format(archive_format, command);
    if (command.defender_scan || command.sha256) {
        const auto archive_source = flitzzip::pin_source_file(command.output);
        if (command.defender_scan) {
            require_defender_scan(archive_source.path());
        }
        if (command.sha256) {
            print_integrity_result(flitzzip::hash_file(archive_source.path(), flitzzip::IntegrityMode::Sha256));
        }
    }
    flitzzip::cli::print_operation_stats(std::cout, stats);
    return 0;
}

flitzzip::UnixCompressAlignment parse_unix_compress_alignment(std::string_view choice) {
    if (choice == "standard") {
        return flitzzip::UnixCompressAlignment::Standard;
    }
    if (choice == "flitzzip-legacy") {
        return flitzzip::UnixCompressAlignment::FlitzZipLegacy;
    }
    throw flitzzip::ArchiveError("--z-alignment expects standard or flitzzip-legacy");
}

// Purpose: Parse `extract` command options without running filesystem operations.
// Inputs: `args` is the complete CLI argument vector whose first item is `extract`.
// Outputs: Returns parsed extraction command data; throws `ArchiveError` for unknown or invalid flags.
CliExtractCommand parse_extract_command(const std::vector<std::string>& args) {
    CliExtractCommand command;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--") {
            assign_archive_argument(command.archive, std::span{args}.subspan(i + 1U), "extract");
            break;
        } else if (args[i] == "--format") {
            command.format = require_arg(args, i, "--format");
        } else if (args[i] == "--name-encoding") {
            command.name_encoding = flitzzip::parse_archive_name_encoding(require_arg(args, i, "--name-encoding"));
        } else if (args[i] == "--z-alignment") {
            command.z_alignment = parse_unix_compress_alignment(require_arg(args, i, "--z-alignment"));
        } else if (args[i] == "--member") {
            if (command.member) {
                throw flitzzip::ArchiveError("--member accepts one file per extraction");
            }
            command.member = require_arg(args, i, "--member");
            if (command.member->empty()) {
                throw flitzzip::ArchiveError("--member requires an archive file path");
            }
        } else if (args[i] == "--output") {
            command.output = cli_path_argument(require_arg(args, i, "--output"));
        } else if (args[i] == "--require-gpu") {
            command.require_gpu = true;
        } else if (args[i] == "--force-cpu") {
            command.force_cpu = true;
        } else if (args[i] == "--workers") {
            command.workers = require_u32_arg(args, i, "--workers");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--inflight") {
            command.inflight = require_u32_arg(args, i, "--inflight");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--overwrite") {
            command.overwrite = true;
        } else if (args[i] == "--validate-before-publish") {
            command.validate_before_publish = true;
        } else if (args[i] == "--sha256") {
            command.sha256 = true;
        } else if (args[i] == "--expect-sha256") {
            read_expected_sha256_option(args, i, command.expected_sha256);
        } else if (args[i] == "--defender-scan") {
            command.defender_scan = true;
        } else {
            if (args[i].starts_with("--")) {
                throw flitzzip::ArchiveError("unknown extract argument: " + args[i]);
            }
            assign_archive_argument(command.archive, std::span{args}.subspan(i, 1U), "extract");
        }
    }
    return command;
}

// Purpose: Run the selected extract backend after command-line validation.
// Inputs: Concrete format, parsed native or compatibility options and caller-selected publication path.
// Outputs: Returns operation statistics; throws for invalid tuning or backend failure.
flitzzip::OperationStats extract_by_format(flitzzip::ArchiveFormat archive_format, const CliExtractCommand& command,
                                           const flitzzip::ExtractionDestination& target) {
    const auto tuning = flitzzip::archive_tuning_support(archive_format);
    if (!tuning.extract_label.empty()) {
        reject_compat_extract_tuning(tuning.extract_label, command.require_gpu, command.force_cpu,
                                     command.flzip_tuning_requested);
    }
    return flitzzip::extract_archive_as(archive_format, command.archive, target.directory,
                                        {.native = {.gpu_required = command.require_gpu,
                                                    .force_cpu = command.force_cpu,
                                                    .overwrite = target.overwrite,
                                                    .worker_count = command.workers,
                                                    .max_inflight_chunks = command.inflight},
                                         .name_encoding = command.name_encoding,
                                         .unix_compress_alignment = command.z_alignment,
                                         .staging = target.staging,
                                         .member = command.member});
}

// Purpose: Execute the `extract` CLI command.
// Inputs: `args` is the full argument vector beginning with `extract`.
// Outputs: Extracts once with the shared publication policy, writes telemetry, and returns a process exit code.
int run_extract_command(const std::vector<std::string>& args) {
    auto command = parse_extract_command(args);
    if (command.output.empty() || command.archive.empty()) {
        flitzzip::cli::print_usage(std::cout);
        return 2;
    }
    (void)flitzzip::admit_backend_intent(command.require_gpu, command.force_cpu,
                                         flitzzip::BackendRequestOrigin::CommandLine);
#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
    if (const auto explicit_format = flitzzip::parse_archive_format_token(command.format)) {
        flitzzip::require_store_candidate_archive_path_available(*explicit_format, command.archive);
    }
#endif
    const auto archive_source = flitzzip::pin_source_file(command.archive);
    command.archive = archive_source.path();
#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
    const auto archive_format = resolve_cli_archive_format(command.format, archive_source.path(), true);
    flitzzip::require_store_candidate_archive_path_available(archive_format, archive_source.path());
#endif
    std::optional<flitzzip::IntegrityResult> matched_hash;
    if (command.expected_sha256) {
        matched_hash = flitzzip::require_matching_sha256(archive_source.path(), *command.expected_sha256);
    } else if (command.sha256) {
        print_integrity_result(flitzzip::hash_file(archive_source.path(), flitzzip::IntegrityMode::Sha256));
    }
    if (command.defender_scan) {
        require_defender_scan(archive_source.path());
    }
#if !defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) || !FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
    const auto archive_format = resolve_cli_archive_format(command.format, archive_source.path(), true);
#endif
    reject_unsupported_cli_format(archive_format, "extract");
    if (command.member && !flitzzip::archive_operation_support(archive_format).extract_member) {
        throw flitzzip::ArchiveError("--member requires FLZIP, ZIP, or supported ZIPX");
    }
    if (command.name_encoding && !flitzzip::archive_format_info(archive_format).supports_name_encoding) {
        throw flitzzip::ArchiveError(
            "--name-encoding is supported only for formats with selectable member name encoding");
    }
    if (command.z_alignment != flitzzip::UnixCompressAlignment::Automatic &&
        archive_format != flitzzip::ArchiveFormat::UnixCompress) {
        throw flitzzip::ArchiveError("--z-alignment is supported only for Unix Compress (.Z)");
    }
    flitzzip::OperationStats stats;
    const auto extraction_start = std::chrono::steady_clock::now();
    std::function<void(const std::filesystem::path&)> inspect_output;
    if (command.defender_scan)
        inspect_output = [](const auto& directory) { require_defender_scan(directory); };
    flitzzip::extract_with_publication_context(
        {.destination = command.output,
         .overwrite = command.overwrite,
         .validate_before_publish = command.validate_before_publish,
         .source = &archive_source},
        [&](const flitzzip::ExtractionDestination& target) {
            stats = extract_by_format(archive_format, command, target);
        },
        inspect_output);
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - extraction_start).count();
    if (matched_hash) {
        print_expected_sha256_match(*matched_hash);
    }
    flitzzip::cli::print_operation_stats(std::cout, stats, command.member.has_value());
    if (command.sha256) {
        print_integrity_result(flitzzip::hash_path(command.output, flitzzip::IntegrityMode::Sha256),
                               "output_integrity");
    }
    return 0;
}

// Purpose: Inspect corpus extent without allocating or authenticating its payload.
// Inputs: User-selected regular file; the CLI's 32-bit extent representation applies before memory admission.
// Outputs: Returns checked metadata bytes or throws; this does not verify the source SHA-256.
std::size_t memory_benchmark_corpus_size(const std::filesystem::path& path) {
    if (!std::filesystem::is_regular_file(path)) {
        throw flitzzip::ArchiveError("benchmark source must be a regular file");
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto length = input.tellg();
    if (!input || length <= 0 || length > static_cast<std::streamoff>(flitzzip::cli::kMemoryBenchmarkCorpusMaxBytes)) {
        throw flitzzip::ArchiveError("benchmark corpus must contain 1..4294967295 bytes within current host headroom");
    }
    return static_cast<std::size_t>(length);
}

// Purpose: Preload a bounded corpus snapshot before any measured benchmark phase.
// Inputs: User-selected file and its checked metadata extent; host headroom applies before allocation.
// Outputs: Owns exact bytes or throws on invalid size/read; no payload is written to storage.
std::vector<std::byte> load_memory_benchmark_corpus(const std::filesystem::path& path, std::size_t size) {
    std::ifstream input(path, std::ios::binary);
    return flitzzip::cli::load_memory_benchmark_stream(input, size);
}

struct MemoryBenchmarkSourceArguments {
    std::optional<std::filesystem::path> file;
    bool stdin_requested = false;
    std::optional<std::uint32_t> bytes;
};

// Purpose: Parse exact RAM-source declarations independently of codec and generated-workload options.
// Inputs: Full argument vector, current cursor and command-local source/options state.
// Outputs: Consumes a recognized source option; rejects duplicate declarations; leaves other options untouched.
bool parse_memory_benchmark_source_argument(const std::vector<std::string>& args, std::size_t& i,
                                            MemoryBenchmarkSourceArguments& source,
                                            flitzzip::cli::MemoryBenchmarkOptions& options) {
    if (args[i] == "--source-file") {
        if (source.file) {
            throw flitzzip::ArchiveError("duplicate --source-file");
        }
        const auto value = require_arg(args, i, "--source-file");
        source.file = std::filesystem::path(std::u8string(value.begin(), value.end()));
    } else if (args[i] == "--source-stdin") {
        if (source.stdin_requested) {
            throw flitzzip::ArchiveError("duplicate --source-stdin");
        }
        source.stdin_requested = true;
    } else if (args[i] == "--source-bytes") {
        if (source.bytes) {
            throw flitzzip::ArchiveError("duplicate --source-bytes");
        }
        source.bytes = require_u32_arg(args, i, "--source-bytes");
    } else if (args[i] == "--source-sha256") {
        options.expected_source_sha256 = require_arg(args, i, "--source-sha256");
    } else {
        return false;
    }
    return true;
}

// Purpose: Execute `memory-benchmark` after parsing generated or exact corpus options.
// Inputs: `args` is the full argument vector beginning with `memory-benchmark`.
// Outputs: Returns measured telemetry or a generated allocation-free plan; throws on invalid identity/admission.
int run_memory_benchmark_command(const std::vector<std::string>& args) {
    flitzzip::cli::MemoryBenchmarkOptions options;
    bool plan_only = false;
    bool level_requested = false;
    bool generated_geometry = false;
    MemoryBenchmarkSourceArguments source_arguments;
    // Parsing: source declarations are separate from generated geometry and codec policy.
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (parse_memory_benchmark_source_argument(args, i, source_arguments, options)) {
            continue;
        } else if (args[i] == "--size-mib") {
            generated_geometry = true;
            options.size_mib = require_u32_arg(args, i, "--size-mib");
        } else if (args[i] == "--profile") {
            generated_geometry = true;
            options.profile = require_arg(args, i, "--profile");
        } else if (args[i] == "--require-gpu") {
            options.require_gpu = true;
        } else if (args[i] == "--force-cpu") {
            options.force_cpu = true;
        } else if (args[i] == "--workers") {
            options.workers = require_u32_arg(args, i, "--workers");
        } else if (args[i] == "--inflight") {
            options.inflight_chunks = require_u32_arg(args, i, "--inflight");
        } else if (args[i] == "--decode-inflight") {
            options.decode_inflight_chunks = require_u32_arg(args, i, "--decode-inflight");
        } else if (args[i] == "--plan-only") {
            plan_only = true;
        } else if (args[i] == "--block-size-kib") {
            options.block_size = require_block_size_kib_arg(args, i, "--block-size-kib");
        } else if (args[i] == "--compression-level") {
            options.compression_level = require_int_arg(args, i, "--compression-level", flitzzip::kMinCompressionLevel,
                                                        flitzzip::kMaxCompressionLevel);
            level_requested = true;
        } else if (args[i] == "--neutron-star") {
            options.compression_mode = flitzzip::NativeCompressionMode::NeutronStar;
        } else {
            throw flitzzip::ArchiveError("unknown memory-benchmark argument: " + args[i]);
        }
    }
    if (options.compression_mode == flitzzip::NativeCompressionMode::NeutronStar) {
        if (options.force_cpu || (level_requested && options.compression_level != flitzzip::kMaxCompressionLevel)) {
            throw flitzzip::ArchiveError("--neutron-star excludes --force-cpu and requires compression level 9");
        }
        options.require_gpu = true;
        options.compression_level = flitzzip::kMaxCompressionLevel;
    }
    // Ownership: the snapshot outlives every codec and bytewise-readback worker.
    std::vector<std::byte> source;
    if (source_arguments.stdin_requested) {
        if (source_arguments.file || generated_geometry || !source_arguments.bytes ||
            options.expected_source_sha256.empty()) {
            throw flitzzip::ArchiveError(
                "--source-stdin requires --source-bytes and --source-sha256; excludes file/generated input");
        }
        if (*source_arguments.bytes == 0U) {
            throw flitzzip::ArchiveError(
                "benchmark corpus must contain 1..4294967295 bytes within current host headroom");
        }
        options.corpus_bytes = *source_arguments.bytes;
        options.profile = "Corpus";
        if (!plan_only) {
            (void)flitzzip::cli::plan_memory_benchmark(options);
#if defined(_WIN32)
            // Binary mode preserves CRLF, NUL and Ctrl-Z in this dedicated CLI process.
            if (_setmode(_fileno(stdin), _O_BINARY) == -1) {
                throw flitzzip::ArchiveError("could not select binary benchmark stdin");
            }
#endif
            // The Linux engineering target uses the native byte-preserving standard input stream.
            source = flitzzip::cli::load_memory_benchmark_stream(std::cin, *source_arguments.bytes);
            options.source = source;
        }
    } else if (source_arguments.bytes) {
        throw flitzzip::ArchiveError("--source-bytes requires --source-stdin");
    }
    if (source_arguments.file) {
        if (generated_geometry || options.expected_source_sha256.empty()) {
            throw flitzzip::ArchiveError(
                "--source-file requires --source-sha256 and excludes --size-mib and --profile");
        }
        (void)flitzzip::admit_backend_intent(options.require_gpu, options.force_cpu,
                                             flitzzip::BackendRequestOrigin::CommandLine);
        options.corpus_bytes = memory_benchmark_corpus_size(*source_arguments.file);
        options.profile = "Corpus";
        if (!plan_only) {
            (void)flitzzip::cli::plan_memory_benchmark(options);
            source =
                load_memory_benchmark_corpus(*source_arguments.file, static_cast<std::size_t>(options.corpus_bytes));
            options.source = source;
        }
        options.profile = "Corpus";
    }
    if (plan_only) {
        flitzzip::cli::print_memory_benchmark_plan(flitzzip::cli::plan_memory_benchmark(options));
    } else {
        flitzzip::cli::print_memory_benchmark_stats(flitzzip::cli::run_memory_benchmark(options));
    }
    return 0;
}

// Purpose: Execute `benchmark-suite` after parsing bounded options.
// Inputs: `args` is the full argument vector beginning with `benchmark-suite`.
// Outputs: Returns zero and prints benchmark-suite telemetry.
int run_benchmark_suite_command(const std::vector<std::string>& args) {
    flitzzip::cli::BenchmarkSuiteOptions options;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--size-mib") {
            options.size_mib = require_u32_arg(args, i, "--size-mib");
        } else if (args[i] == "--profile") {
            options.profile = require_arg(args, i, "--profile");
        } else if (args[i] == "--workers") {
            options.workers = require_u32_arg(args, i, "--workers");
        } else if (args[i] == "--block-size-kib") {
            options.block_size = require_block_size_kib_arg(args, i, "--block-size-kib");
        } else if (args[i] == "--compression-level") {
            options.compression_level = require_int_arg(args, i, "--compression-level", flitzzip::kMinCompressionLevel,
                                                        flitzzip::kMaxCompressionLevel);
        } else if (args[i] == "--tune") {
            options.tune = true;
        } else if (args[i] == "--tune-levels") {
            options.tune = true;
            options.tune_levels = true;
        } else {
            throw flitzzip::ArchiveError("unknown benchmark-suite argument: " + args[i]);
        }
    }
    flitzzip::cli::run_benchmark_suite(options);
    return 0;
}

// Purpose: Parse `verify` command options without running filesystem operations.
// Inputs: `args` is the complete CLI argument vector whose first item is `verify`.
// Outputs: Returns parsed verification command data; throws `ArchiveError` for unknown or invalid flags.
CliVerifyCommand parse_verify_command(const std::vector<std::string>& args) {
    CliVerifyCommand command;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--") {
            assign_archive_argument(command.archive, std::span{args}.subspan(i + 1U), "verify");
            break;
        } else if (args[i] == "--json") {
            command.json = true;
        } else if (args[i] == "--require-gpu") {
            command.require_gpu = true;
        } else if (args[i] == "--force-cpu") {
            command.force_cpu = true;
        } else if (args[i] == "--workers") {
            command.workers = require_u32_arg(args, i, "--workers");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--inflight") {
            command.inflight = require_u32_arg(args, i, "--inflight");
            command.flzip_tuning_requested = true;
        } else if (args[i] == "--sha256") {
            command.sha256 = true;
        } else if (args[i] == "--expect-sha256") {
            read_expected_sha256_option(args, i, command.expected_sha256);
        } else if (args[i] == "--defender-scan") {
            command.defender_scan = true;
        } else if (args[i] == "--z-alignment") {
            if (command.z_alignment != flitzzip::UnixCompressAlignment::Automatic) {
                throw flitzzip::ArchiveError("verify accepts only one --z-alignment");
            }
            command.z_alignment = parse_unix_compress_alignment(require_arg(args, i, "--z-alignment"));
        } else if (args[i] == "--name-encoding") {
            if (command.name_encoding) {
                throw flitzzip::ArchiveError("verify accepts only one --name-encoding");
            }
            command.name_encoding = flitzzip::parse_archive_name_encoding(require_arg(args, i, "--name-encoding"));
        } else if (args[i].starts_with("--")) {
            throw flitzzip::ArchiveError("unknown verify argument: " + args[i]);
        } else {
            assign_archive_argument(command.archive, std::span{args}.subspan(i, 1U), "verify");
        }
    }
    return command;
}

// Purpose: Execute read-only verification through the selected format's verifier.
// Inputs: `args` is the full argument vector beginning with `verify`; GPU/worker flags apply only to FLZIP.
// Outputs: Reports completion only after all requested checks succeed on one pinned source; errors fail the command.
int run_verify_command(const std::vector<std::string>& args) {
    const auto command = parse_verify_command(args);
    if (command.archive.empty()) {
        if (command.json) {
            throw flitzzip::ArchiveError("verify --json accepts exactly one archive");
        }
        flitzzip::cli::print_usage(std::cout);
        return 2;
    }
    (void)flitzzip::admit_backend_intent(command.require_gpu, command.force_cpu,
                                         flitzzip::BackendRequestOrigin::CommandLine);
    const auto archive_source = flitzzip::pin_source_file(command.archive);
    const auto& archive = archive_source.path();
    const auto format = flitzzip::detect_archive_format(archive);
    flitzzip::require_store_candidate_archive_path_available(format, archive);
    const auto verify = flitzzip::archive_verifier_for(format);
    if (!verify) {
        throw flitzzip::ArchiveError(
            "read-only verify is currently supported only for formats marked can_verify=true in formats --operations");
    }
    if (command.z_alignment != flitzzip::UnixCompressAlignment::Automatic &&
        format != flitzzip::ArchiveFormat::UnixCompress) {
        throw flitzzip::ArchiveError("--z-alignment is supported only for Unix Compress (.Z)");
    }
    if (command.name_encoding && !flitzzip::archive_format_info(format).supports_name_encoding) {
        throw flitzzip::ArchiveError("--name-encoding is not supported for verification of this archive format");
    }
    if (format != flitzzip::ArchiveFormat::FlitzZip) {
        const auto label = format == flitzzip::ArchiveFormat::Zip || format == flitzzip::ArchiveFormat::Zipx
                               ? std::string_view("ZIP")
                               : flitzzip::archive_tuning_support(format).extract_label;
        reject_compat_extract_tuning(label, command.require_gpu, command.force_cpu, command.flzip_tuning_requested);
    }

    std::optional<flitzzip::IntegrityResult> source_hash;
    if (command.expected_sha256) {
        source_hash = flitzzip::require_matching_sha256(archive, *command.expected_sha256);
    }

    const flitzzip::ArchiveVerificationOptions options{.native = {.gpu_required = command.require_gpu,
                                                                  .force_cpu = command.force_cpu,
                                                                  .worker_count = command.workers,
                                                                  .max_inflight_chunks = command.inflight},
                                                       .name_encoding = command.name_encoding,
                                                       .unix_compress_alignment = command.z_alignment};
    const auto stats = verify(archive, options, {});
    if (command.sha256 && !source_hash) {
        source_hash = flitzzip::hash_file(archive, flitzzip::IntegrityMode::Sha256);
    }
    if (!command.json && source_hash) {
        if (command.expected_sha256) {
            print_expected_sha256_match(*source_hash);
        } else {
            print_integrity_result(*source_hash);
        }
    }
    if (command.defender_scan) {
        require_defender_scan(archive, command.json ? nullptr : &std::cout);
    }
    if (command.json) {
        flitzzip::cli::print_verification_json(std::cout,
                                               {.format = format,
                                                .stats = stats,
                                                .source_hash = std::move(source_hash),
                                                .expected_digest_checked = command.expected_sha256.has_value(),
                                                .defender_scan_completed = command.defender_scan});
        if (!std::cout.flush()) {
            throw flitzzip::ArchiveError("failed to write archive verification report");
        }
    } else {
        flitzzip::cli::print_operation_stats(std::cout, stats);
    }
    return 0;
}

struct CliInspectCommand {
    std::filesystem::path archive;
    flitzzip::ArchiveInspectionOptions options;
    bool json = false;
    bool summary_only = false;
};

CliInspectCommand parse_inspect_command(const std::vector<std::string>& args) {
    CliInspectCommand command;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--") {
            assign_archive_argument(command.archive, std::span{args}.subspan(i + 1U), "inspect");
            break;
        } else if (args[i] == "--json") {
            command.json = true;
        } else if (args[i] == "--summary") {
            command.summary_only = true;
        } else if (args[i] == "--output") {
            if (command.options.destination) {
                throw flitzzip::ArchiveError("inspect accepts only one --output destination");
            }
            command.options.destination = cli_path_argument(require_arg(args, i, "--output"));
            if (command.options.destination->empty()) {
                throw flitzzip::ArchiveError("inspect requires a nonempty destination path");
            }
        } else if (args[i] == "--overwrite") {
            command.options.overwrite = true;
        } else if (args[i] == "--expect-sha256") {
            read_expected_sha256_option(args, i, command.options.expected_sha256);
        } else if (args[i] == "--name-encoding") {
            if (command.options.name_encoding) {
                throw flitzzip::ArchiveError("inspect accepts only one --name-encoding");
            }
            command.options.name_encoding =
                flitzzip::parse_archive_name_encoding(require_arg(args, i, "--name-encoding"));
        } else {
            if (args[i].starts_with("--")) {
                throw flitzzip::ArchiveError("unknown inspect argument: " + args[i]);
            }
            assign_archive_argument(command.archive, std::span{args}.subspan(i, 1U), "inspect");
        }
    }
    if (command.archive.empty()) {
        throw flitzzip::ArchiveError("inspect accepts exactly one archive");
    }
    return command;
}

// Read the entire admitted inventory and requested destination snapshot before reporting any rows.
int run_inspect_command(const std::vector<std::string>& args) {
    if (args.size() == 1U) {
        flitzzip::cli::print_usage(std::cout);
        return 2;
    }
    const auto command = parse_inspect_command(args);
    const auto inspection = flitzzip::inspect_archive(command.archive, command.options);
    if (command.json) {
        flitzzip::cli::print_inspection_json(std::cout, inspection, command.summary_only);
    } else {
        flitzzip::cli::print_inspection_text(std::cout, inspection, command.summary_only);
    }
    if (!std::cout.flush()) {
        throw flitzzip::ArchiveError("failed to write archive inventory");
    }
    return inspection.destination && inspection.destination->has_conflicts() ? 1 : 0;
}

// Identify one path using the same detector for text and structured output.
// A literal separator allows filenames such as --json. Invalid command shapes use exit code 2.
int run_identify_command(const std::vector<std::string>& args) {
    const bool json = args.size() > 1U && args[1] == "--json";
    std::size_t operand = json ? 2U : 1U;
    const bool literal = operand < args.size() && args[operand] == "--";
    if (literal) {
        ++operand;
    }
    if (args.size() != operand + 1U || (!literal && args[operand] == "--json")) {
        flitzzip::cli::print_usage(std::cout);
        return 2;
    }
    const auto format = resolve_cli_archive_format("auto", cli_path_argument(args[operand]), true);
    flitzzip::cli::print_identified_format(std::cout, flitzzip::archive_format_info(format), json);
    return 0;
}

// Purpose: Execute non-archive informational CLI commands.
// Inputs: `args` is the full argument vector beginning with an informational command.
// Outputs: Returns the command exit code or `std::nullopt` when `args[0]` is not informational.
std::optional<int> run_info_command(const std::vector<std::string>& args) {
    if (args[0] == "help" || (args.size() == 2 && args[1] == "--help")) {
        if (args.size() == 2 && flitzzip::cli::print_command_usage(std::cout, args[0] == "help" ? args[1] : args[0])) {
            return 0;
        }
        flitzzip::cli::print_usage(std::cout);
        return args.size() == 1 ? 0 : 2;
    }
    if (args[0] == "--help" || args[0] == "--version") {
        if (args.size() != 1) {
            flitzzip::cli::print_usage(std::cout);
            return 2;
        }
        if (args[0] == "--help") {
            flitzzip::cli::print_usage(std::cout);
        } else {
            std::cout << "FlitzZip " << FLITZZIP_VERSION << "\n";
        }
        return 0;
    }
    if (args[0] == "gpu-info") {
        if (args.size() != 1) {
            flitzzip::cli::print_usage(std::cout);
            return 2;
        }
        const auto info = flitzzip::query_gpu_info();
        print_gpu_info(info);
        return info.available ? 0 : 1;
    }
    if (args[0] == "dependency-check") {
        if (args.size() != 1) {
            flitzzip::cli::print_usage(std::cout);
            return 2;
        }
        const auto info = flitzzip::query_gpu_info();
        print_gpu_info(info);
        const int code = dependency_exit_code(info);
        std::cout << "dependency_status="
                  << (code == 0    ? "ready"
                      : code == 10 ? "cpu_only_build"
                      : code == 11 ? "missing_hip_runtime"
                      : code == 12 ? "missing_amd_gpu"
                                   : "hip_initialization_or_kernel_failure")
                  << "\n";
        return code;
    }
    if (args[0] == "formats") {
        using flitzzip::cli::FormatRegistryOutput;
        auto style = FormatRegistryOutput::Text;
        if (args.size() == 2 && args[1] == "--operations") {
            style = FormatRegistryOutput::Operations;
        } else if (args.size() == 2 && args[1] == "--json") {
            style = FormatRegistryOutput::Json;
        } else if (args.size() != 1) {
            flitzzip::cli::print_usage(std::cout);
            return 2;
        }
        flitzzip::cli::print_format_registry(std::cout, style);
        return 0;
    }
    if (args[0] == "identify") {
        return run_identify_command(args);
    }
    return std::nullopt;
}

// Purpose: Execute the GPU diagnostic CLI command.
// Inputs: `args` is the full argument vector beginning with `gpu-diagnostic`.
// Outputs: Returns zero and prints diagnostic telemetry.
int run_gpu_diagnostic_command(const std::vector<std::string>& args) {
    flitzzip::GpuDiagnosticOptions options;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--seconds") {
            const auto seconds = require_int_arg(args, i, "--seconds", 1, 30);
            options.seconds = static_cast<double>(seconds);
        } else if (args[i] == "--buffer-mib") {
            options.buffer_mib = require_u32_arg(args, i, "--buffer-mib");
        } else if (args[i] == "--inner-iterations") {
            options.inner_iterations = require_u32_arg(args, i, "--inner-iterations");
        } else {
            throw flitzzip::ArchiveError("unknown gpu-diagnostic argument: " + args[i]);
        }
    }
    print_gpu_diagnostic(flitzzip::run_gpu_diagnostic(options));
    return 0;
}

// Purpose: Route one parsed command vector to its implementation.
// Inputs: `args` is non-empty and excludes the executable path.
// Outputs: Returns the process exit code for the command.
int run_cli_command(const std::vector<std::string>& args) {
    if (const auto info_code = run_info_command(args); info_code.has_value()) {
        return *info_code;
    }
    if (args[0] == "gpu-diagnostic") {
        return run_gpu_diagnostic_command(args);
    }
    if (args[0] == "memory-benchmark") {
        return run_memory_benchmark_command(args);
    }
    if (args[0] == "benchmark-suite") {
        return run_benchmark_suite_command(args);
    }
    if (args[0] == "compress") {
        return run_compress_command(args);
    }
    if (args[0] == "extract") {
        return run_extract_command(args);
    }
    if (args[0] == "verify") {
        return run_verify_command(args);
    }
    if (args[0] == "inspect") {
        return run_inspect_command(args);
    }
    flitzzip::cli::print_usage(std::cout);
    return 2;
}

}  // namespace

#if defined(_WIN32)
// Purpose: Execute the FlitzZip command-line interface.
// Inputs: `argc`/`argv` are process command-line arguments supplied as UTF-16 by the Windows CRT.
// Outputs: Returns 0 on success, 1 on operation failure, and 2 on invalid usage.
int wmain(int argc, wchar_t** argv) {
    try {
        std::vector<std::string> args;
        for (int index = 1; index < argc; ++index) {
            args.push_back(encode_cli_argument(argv[index]));
        }
        if (args.empty()) {
            flitzzip::cli::print_usage(std::cout);
            return 2;
        }
        return run_cli_command(args);
    } catch (const std::exception& error) {
        std::cerr << "error: " << flitzzip::render_terminal_exception_diagnostic(error.what()) << "\n";
        return 1;
    }
}
#elif defined(__linux__)

// Purpose: Expose the common CLI command implementation to the Linux engineering target.
// Inputs: Native narrow process arguments must already be strict UTF-8, not locale-dependent text.
// Outputs: Preserves argument bytes; returns 0 on success, 1 on operation failure, and 2 on invalid usage.
// This development boundary does not change Windows-only product or distribution qualification.
int main(int argc, char** argv) {
    try {
        std::vector<std::string> args;
        for (int index = 1; index < argc; ++index) {
            args.push_back(flitzzip::cli::encode_utf8_cli_argument(argv[index]));
        }
        if (args.empty()) {
            flitzzip::cli::print_usage(std::cout);
            return 2;
        }
        return run_cli_command(args);
    } catch (const std::exception& error) {
        std::cerr << "error: " << flitzzip::render_terminal_exception_diagnostic(error.what()) << "\n";
        return 1;
    }
}
#endif

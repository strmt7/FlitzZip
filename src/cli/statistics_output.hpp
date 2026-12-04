#pragma once

#include "core/archive.hpp"
#include "gpu/gpu_codec.hpp"

#include <cstdint>
#include <ostream>

namespace flitzzip::cli {

// Purpose: Convert completed work to throughput in MiB per second.
// Inputs: `bytes` is the processed count and `seconds` is the elapsed interval.
// Outputs: Returns MiB per second for positive elapsed time, otherwise zero.
inline double mib_per_second(std::uint64_t bytes, double seconds) {
    return seconds > 0.0 ? (static_cast<double>(bytes) / (1024.0 * 1024.0)) / seconds : 0.0;
}

// Purpose: Compute the output-to-input byte ratio.
// Inputs: `input_bytes` is the denominator and `output_bytes` is the measured output size.
// Outputs: Returns the ratio or zero for an empty input.
inline double compression_ratio(std::uint64_t input_bytes, std::uint64_t output_bytes) {
    return input_bytes == 0 ? 0.0 : static_cast<double>(output_bytes) / static_cast<double>(input_bytes);
}

// Purpose: Keep the common GPU counter names, order and source fields identical in every CLI record.
// Inputs: Borrowed output stream, completed counters and actual GPU-use flag. Outputs: Leading-space fields only;
// no newline or timing claim is added, and the caller's stream error/exception policy remains in force.
inline void write_gpu_runtime_stats(std::ostream& output, const GpuRuntimeStats& stats, bool used) {
    const auto timing_status = gpu_timing_status_name(stats.timing_status);
    output << " gpu_used=" << (used ? "true" : "false") << " gpu_encode_chunks=" << stats.encode_chunks
           << " gpu_decode_chunks=" << stats.decode_chunks << " gpu_kernel_launches=" << stats.kernel_launches
           << " gpu_kernel_ms=" << stats.kernel_ms << " gpu_h2d_bytes=" << stats.h2d_bytes
           << " gpu_d2h_bytes=" << stats.d2h_bytes << " gpu_device_allocation_bytes=" << stats.device_allocation_bytes
           << " gpu_host_pinned_allocation_bytes=" << stats.host_pinned_allocation_bytes
           << " gpu_host_pinned_output_bytes=" << stats.host_pinned_output_bytes
           << " gpu_pattern_blocks=" << stats.pattern_blocks << " gpu_prefix_blocks=" << stats.prefix_blocks
           << " gpu_dictionary_blocks=" << stats.dictionary_blocks
           << " gpu_sparse_pattern_blocks=" << stats.sparse_pattern_blocks << " gpu_timing_status=" << timing_status;
}

// Purpose: Render a completed archive operation's statistics.
// Inputs: `output` is a borrowed stream and `stats` contains the adapter's completed counters and timings.
// `member_only` marks a restore whose input byte count describes the full source archive.
// Outputs: Writes one newline-terminated record with phase values only when supplied. Stream failures follow the
// caller's exception policy.
inline void print_operation_stats(std::ostream& output, const OperationStats& stats, bool member_only = false) {
    output << "entries=" << stats.entries << " input_bytes=" << stats.input_bytes
           << " output_bytes=" << stats.output_bytes << " workers=" << stats.workers
           << " inflight_chunks=" << stats.inflight_chunks;
    write_gpu_runtime_stats(output, stats.gpu_runtime, stats.gpu_used);
    output << " seconds=" << stats.seconds;
    if (member_only) {
        output << " scope=member";
    } else {
        output << " throughput_mib_s=" << mib_per_second(stats.input_bytes, stats.seconds)
               << " compression_ratio=" << compression_ratio(stats.input_bytes, stats.output_bytes);
    }
    if (stats.phases) {
        output << " setup_seconds=" << stats.phases->setup_seconds << " stream_seconds=" << stats.phases->stream_seconds
               << " publication_seconds=" << stats.phases->publication_seconds;
    }
    output << '\n';
}

}  // namespace flitzzip::cli

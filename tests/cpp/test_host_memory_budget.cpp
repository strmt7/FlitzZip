#include "test_util.hpp"

#include "core/host_memory_budget.hpp"
#include "core/archive_blocks.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "zstd/zstd_runtime.hpp"

#include <array>
#include <limits>
#include <memory>
#include <string_view>

namespace {

constexpr std::uint64_t kGiB = 1024ULL * 1024ULL * 1024ULL;

// Purpose: Construct an exact target-growth fixture without changing the real host's memory usage.
// Inputs: growth is no greater than the fixture's 80 GiB usage target.
// Outputs: Returns a valid 100 GiB physical-memory snapshot with exactly growth bytes below the target.
flitzzip::HostMemorySnapshot memory_with_growth(std::uint64_t growth) {
    REQUIRE_TRUE(growth <= 80U * kGiB);
    return {.total_bytes = 100U * kGiB, .available_bytes = 20U * kGiB + growth};
}

// Purpose: Exercise admission failures without permitting unrelated exception classes to pass.
// Inputs: memory, chunk_size, and reserve are synthetic admission arguments.
// Outputs: Returns true only when the shared policy throws ArchiveError.
bool admission_rejected(flitzzip::HostMemorySnapshot memory, std::uint64_t chunk_size, std::uint64_t reserve = 0,
                        flitzzip::HostPipelineWorkspace workspace = {}) {
    try {
        (void)flitzzip::resolve_host_pipeline_inflight_limit(memory, chunk_size, reserve, workspace);
    } catch (const flitzzip::ArchiveError&) {
        return true;
    }
    return false;
}

}  // namespace

// Admission errors must retain the exact decision inputs, including large
// workspace values, without overflowing while constructing diagnostics.
TEST_CASE(host_memory_admission_reports_the_rejected_decision) {
    struct Fixture {
        flitzzip::HostMemorySnapshot memory;
        std::uint64_t chunk;
        std::uint64_t reserve;
        flitzzip::HostPipelineWorkspace workspace;
        std::array<std::string_view, 6> expected;
    };
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    const std::array fixtures{
        Fixture{{1000U, 250U},
                64U,
                11U,
                {7U, 17U, 4U, 2U},
                {"available_bytes=250", "total_bytes=1000", "budget_bytes=39", "window_bytes=199",
                 "per_worker_bytes=17", "window_workers=2"}},
        Fixture{{maximum, maximum},
                1U,
                maximum,
                {0U, maximum, 1U, 1U},
                {"available_bytes=18446744073709551615", "total_bytes=18446744073709551615", "budget_bytes=0",
                 "window_bytes=3", "per_worker_bytes=18446744073709551615", "window_workers=1"}},
    };
    for (const auto& fixture : fixtures) {
        bool rejected = false;
        try {
            (void)flitzzip::resolve_host_pipeline_inflight_limit(fixture.memory, fixture.chunk, fixture.reserve,
                                                                 fixture.workspace);
        } catch (const flitzzip::ArchiveError& error) {
            rejected = true;
            const std::string_view text(error.what());
            REQUIRE_TRUE(text.starts_with("insufficient physical memory for one archive window"));
            for (const auto expected : fixture.expected) {
                const auto position = text.find(expected);
                REQUIRE_TRUE(position != text.npos);
                const auto end = position + expected.size();
                REQUIRE_TRUE(end < text.size() && (text[end] == ',' || text[end] == ')'));
            }
        }
        REQUIRE_TRUE(rejected);
    }
}

// Purpose: Validate exact target boundaries, odd totals, invalid counters, and unsigned overflow limits.
// Inputs: Synthetic physical-memory snapshots, independent of this workstation's RAM size.
// Outputs: Requires exact growth and rejection of unavailable or contradictory memory counters.
TEST_CASE(host_memory_growth_boundaries) {
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({1000U, 1000U}), 800U);
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({1000U, 201U}), 1U);
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({1000U, 200U}), 0U);
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({1000U, 199U}), 0U);
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({103U, 103U}), 82U);
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({1U, 1U}), 0U);
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    REQUIRE_EQ(flitzzip::safe_host_memory_growth_bytes({maximum, maximum}), 14757395258967641292ULL);
    REQUIRE_TRUE(admission_rejected({0U, 0U}, 4096U));
    REQUIRE_TRUE(admission_rejected({1000U, 1001U}, 4096U));
}

// Purpose: Prevent forced minimum-depth admission below the three-buffer working-set estimate.
// Inputs: All representative native chunk sizes and growth just below, at, and above each window boundary.
// Outputs: Requires refusal below one window and exact capped integer depths above it, with no host allocations.
TEST_CASE(host_memory_pipeline_window_boundaries) {
    constexpr std::array<std::uint64_t, 7> chunks{
        4096U,
        64U * 1024U,
        256U * 1024U,
        8U * 1024U * 1024U,
        16U * 1024U * 1024U,
        64U * 1024U * 1024U,
        flitzzip::kMaxArchiveChunkBytes,
    };
    for (const auto chunk : chunks) {
        const auto window = 3U * chunk;
        REQUIRE_TRUE(admission_rejected(memory_with_growth(0U), chunk));
        REQUIRE_TRUE(admission_rejected(memory_with_growth(window - 1U), chunk));
        REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(window), chunk), 1U);
        REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(2U * window - 1U), chunk), 1U);
        REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(2U * window), chunk), 2U);
        REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(65U * window), chunk), 64U);
    }
}

// Purpose: Keep RAM benchmark reserve additive rather than discounting a native processing buffer.
// Inputs: The default native chunk and exact reserve/window boundaries, including an oversized reserve.
// Outputs: Requires the same window estimate as production, with refusal when only two buffers fit.
TEST_CASE(host_memory_pipeline_reserve_parity) {
    constexpr auto chunk = flitzzip::kMaxArchiveChunkBytes;
    constexpr auto reserve = kGiB;
    REQUIRE_TRUE(admission_rejected(memory_with_growth(reserve), chunk, reserve));
    REQUIRE_TRUE(admission_rejected(memory_with_growth(reserve + 2U * chunk), chunk, reserve));
    REQUIRE_TRUE(admission_rejected(memory_with_growth(reserve + 3U * chunk - 1U), chunk, reserve));
    REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(reserve + 3U * chunk), chunk, reserve),
               1U);
    const auto memory = memory_with_growth(reserve + 6U * chunk);
    REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory, chunk, reserve), 2U);
    REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(6U * chunk), chunk), 2U);
    REQUIRE_TRUE(admission_rejected(memory, chunk, std::numeric_limits<std::uint64_t>::max()));
}

// Purpose: Verify the buffer admission inequality across small and large host configurations.
// Inputs: Eight host sizes, varying physical usage, all representative chunk sizes, and optional reserves.
// Outputs: Every admitted depth must fit the independent growth bound and never exceed the public queue ceiling.
TEST_CASE(host_memory_pipeline_configuration_matrix) {
    constexpr std::array<std::uint64_t, 8> totals{2U, 4U, 8U, 16U, 32U, 64U, 128U, 1024U};
    constexpr std::array<std::uint64_t, 5> chunks{4096U, 256U * 1024U, 8U * 1024U * 1024U, 16U * 1024U * 1024U,
                                                  flitzzip::kMaxArchiveChunkBytes};
    constexpr std::array<std::uint64_t, 2> reserves{0U, kGiB};
    for (const auto gib : totals) {
        const auto total = gib * kGiB;
        for (std::uint64_t used_percent = 0; used_percent <= 100U; ++used_percent) {
            const auto used = (total / 100U) * used_percent;
            const flitzzip::HostMemorySnapshot memory{total, total - used};
            // Independent reference: these fixture totals permit multiplication before division.
            const auto target = (total * 4U) / 5U;
            const auto growth = used >= target ? 0U : target - used;
            for (const auto chunk : chunks) {
                for (const auto reserve : reserves) {
                    if (growth < reserve || growth - reserve < 3U * chunk) {
                        REQUIRE_TRUE(admission_rejected(memory, chunk, reserve));
                        continue;
                    }
                    const auto depth = flitzzip::resolve_host_pipeline_inflight_limit(memory, chunk, reserve);
                    REQUIRE_TRUE(depth >= 1U && depth <= flitzzip::kMaxInflightArchiveChunks);
                    REQUIRE_TRUE(reserve + depth * 3U * chunk <= growth);
                    const auto expected =
                        std::min<std::uint64_t>((growth - reserve) / (3U * chunk), flitzzip::kMaxInflightArchiveChunks);
                    REQUIRE_EQ(depth, expected);
                }
            }
        }
    }
}

// Purpose: Reject invalid windows and preserve full-width depth arithmetic before narrowing.
// Inputs: Zero/oversized windows and a maximum unsigned physical-memory snapshot.
// Outputs: Requires ArchiveError for invalid windows and capped depth for huge valid counters.
TEST_CASE(host_memory_pipeline_invalid_and_extreme_windows) {
    const auto memory = memory_with_growth(10U * kGiB);
    REQUIRE_TRUE(admission_rejected(memory, 0U));
    REQUIRE_TRUE(admission_rejected(memory, flitzzip::kMaxArchiveChunkBytes + 1U));
    REQUIRE_TRUE(admission_rejected(memory, std::numeric_limits<std::uint64_t>::max()));
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit({maximum, maximum}, 1U),
               flitzzip::kMaxInflightArchiveChunks);
}

// Purpose: Check the actual Windows counter path without assuming an idle host or minimum free RAM.
// Inputs: One current physical-memory snapshot from the supported production platform.
// Outputs: Requires a valid snapshot; does not require that a processing window is currently admissible.
TEST_CASE(host_memory_snapshot_windows_query) {
    const auto memory = flitzzip::query_host_memory_snapshot();
    REQUIRE_TRUE(memory.total_bytes > 0U);
    REQUIRE_TRUE(memory.available_bytes <= memory.total_bytes);
    REQUIRE_TRUE(flitzzip::safe_host_memory_growth_bytes(memory) <= memory.available_bytes);
}

// Purpose: Require metadata and aggregate codec contexts at exact admission boundaries.
// Inputs: Synthetic per-worker/window costs, including saturation at eight aggregate workers.
// Outputs: Requires rejection one byte below each boundary and the greatest fitting queue depth.
TEST_CASE(host_memory_pipeline_workspace_boundaries) {
    constexpr std::uint64_t chunk = 4096U;
    constexpr std::uint64_t reserve = 123U;
    const flitzzip::HostPipelineWorkspace workspace{77U, 1024U, 8U, 4U};
    for (std::uint32_t depth = 1; depth <= 64U; ++depth) {
        const auto contexts = std::min<std::uint64_t>(8U, depth * 4U);
        const auto exact = reserve + depth * (3U * chunk + 77U) + contexts * 1024U;
        REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(exact), chunk, reserve, workspace),
                   depth);
        if (depth == 1U) {
            REQUIRE_TRUE(admission_rejected(memory_with_growth(exact - 1U), chunk, reserve, workspace));
        } else {
            REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(exact - 1U), chunk, reserve,
                                                                      workspace),
                       depth - 1U);
        }
    }
    REQUIRE_EQ(flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(3U * chunk), chunk), 1U);
    REQUIRE_TRUE(admission_rejected(memory_with_growth(3U * chunk), chunk, 0U, workspace));
}

// Purpose: Bound aggregate workspace over every worker/queue geometry without allocating codec memory.
// Inputs: Worker ceilings 1..64, per-window fan-out 1..4, and exact growth for depths 1..64.
// Outputs: Requires maximal admitted depth and an independent total-storage inequality in every geometry.
TEST_CASE(host_memory_pipeline_workspace_geometry) {
    constexpr std::uint64_t chunk = 256U * 1024U;
    for (std::uint32_t workers = 1; workers <= 64U; ++workers) {
        for (std::uint32_t fanout = 1; fanout <= 4U; ++fanout) {
            const flitzzip::HostPipelineWorkspace workspace{4096U, 13U * 1024U * 1024U, workers, fanout};
            for (std::uint32_t depth = 1; depth <= 64U; ++depth) {
                const auto contexts = std::min<std::uint64_t>(workers, static_cast<std::uint64_t>(depth) * fanout);
                const auto growth = depth * (3U * chunk + 4096U) + contexts * workspace.per_worker_bytes;
                const auto admitted =
                    flitzzip::resolve_host_pipeline_inflight_limit(memory_with_growth(growth), chunk, 0U, workspace);
                REQUIRE_EQ(admitted, depth);
                REQUIRE_TRUE(admitted * (3U * chunk + workspace.per_window_bytes) +
                                 std::min<std::uint64_t>(workers, static_cast<std::uint64_t>(admitted) * fanout) *
                                     workspace.per_worker_bytes <=
                             growth);
            }
        }
    }
}

// Purpose: Reject malformed workspace geometry and full-width allocation arithmetic before overflow.
// Inputs: Contradictory/oversized ceilings and maximum unsigned workspace sizes.
// Outputs: Requires ArchiveError rather than a wrapped or forced nonzero queue depth.
TEST_CASE(host_memory_pipeline_workspace_invalid) {
    const auto memory = memory_with_growth(10U * kGiB);
    constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
    for (const auto workspace : std::array<flitzzip::HostPipelineWorkspace, 6>{{{0U, 1U, 0U, 0U},
                                                                                {0U, 0U, 1U, 0U},
                                                                                {0U, 0U, 0U, 1U},
                                                                                {0U, 1U, 65U, 4U},
                                                                                {0U, 1U, 64U, 65U},
                                                                                {maximum, 0U, 0U, 0U}}}) {
        REQUIRE_TRUE(admission_rejected(memory, 4096U, 0U, workspace));
    }
    REQUIRE_TRUE(admission_rejected(memory, 4096U, 0U, {0U, maximum, 64U, 4U}));
}

// Purpose: Check production CPU estimates against real retained contexts across nested effort changes.
// Inputs: Non-fill 4 KiB, 256 KiB, and 1 MiB blocks through all nine native effort levels.
// Outputs: Requires the pinned context bound to cover actual runtime storage and exact decoded bytes.
TEST_CASE(host_memory_cpu_workspace_runtime_bound) {
    const auto& runtime = flitzzip::zstd_runtime();
    const auto release = [&runtime](flitzzip::ZstdCompressionContext* context) {
        runtime.free_compression_context(context);
    };
    for (const std::uint32_t bytes : {4096U, 256U * 1024U, 1024U * 1024U}) {
        std::unique_ptr<flitzzip::ZstdCompressionContext, decltype(release)> context(
            runtime.create_compression_context(), release);
        REQUIRE_TRUE(context != nullptr);
        std::vector<std::byte> source(bytes);
        for (std::size_t index = 0; index < source.size(); ++index) {
            source[index] = static_cast<std::byte>((index * 73U + index / 257U) & 255U);
        }
        std::vector<std::byte> encoded(runtime.block_compress_bound(bytes));
        std::vector<std::byte> decoded(bytes);
        for (int level = 1; level <= 9; ++level) {
            const auto written = runtime.compress_block_with_context(context.get(), encoded.data(), encoded.size(),
                                                                     source.data(), source.size(), level);
            REQUIRE_TRUE(!runtime.is_error(written));
            REQUIRE_TRUE(written <= encoded.size());
            const auto bound = runtime.estimate_block_workspace_bytes(level);
            REQUIRE_TRUE(!runtime.is_error(bound));
            REQUIRE_TRUE(runtime.compression_workspace_bytes(context.get()) <= bound);
            const auto restored = runtime.decompress_block(decoded.data(), decoded.size(), encoded.data(), written);
            REQUIRE_EQ(restored, bytes);
            REQUIRE_TRUE(decoded == source);
            const auto workspace =
                flitzzip::cpu_encode_workspace_estimate(bytes, {.block_size = bytes, .compression_level = level}, 64U);
            REQUIRE_TRUE(workspace.per_worker_bytes > bound);
            REQUIRE_TRUE(workspace.per_window_bytes >= 2U * sizeof(flitzzip::BlockDescriptor));
            REQUIRE_EQ(workspace.workers_per_window, 1U);
        }
    }
}

// Purpose: Admit high-ratio worker state before CPU maximum archive allocation.
// Inputs: A full and a short native block plus actual retained level-19/22 contexts.
// Outputs: Conservative maximum worker storage covers both pinned high-effort frames; short path remains unchanged.
TEST_CASE(host_memory_cpu_maximum_workspace_covers_high_frames) {
    const auto& runtime = flitzzip::zstd_runtime();
    const auto release = [&runtime](flitzzip::ZstdCompressionContext* context) {
        runtime.free_compression_context(context);
    };
    std::unique_ptr<flitzzip::ZstdCompressionContext, decltype(release)> context(runtime.create_compression_context(),
                                                                                 release);
    REQUIRE_TRUE(context != nullptr);
    // Tier and logarithm boundaries, followed by a smaller frame in the same
    // retained context. Cover both active and previously allocated workspace.
    constexpr auto max_block = flitzzip::kMaxArchiveBlockBytes;
    constexpr std::array<std::uint32_t, 11> extents{4096U,   16384U,   16385U,   131072U,   131073U, 262144U,
                                                    262145U, 1048577U, 8388608U, max_block, 4096U};
    const auto ceiling =
        flitzzip::cpu_encode_workspace_estimate(max_block, {.block_size = max_block, .cpu_maximum = true}, 1U);
    std::uint32_t largest_extent = 0U;
    for (const auto bytes : extents) {
        const auto maximum =
            flitzzip::cpu_encode_workspace_estimate(bytes, {.block_size = bytes, .cpu_maximum = true}, 1U);
        const auto standard = flitzzip::cpu_encode_workspace_estimate(bytes, {.block_size = bytes}, 1U);
        for (const int level : {19, 22}) {
            const auto estimate = runtime.estimate_bounded_block_workspace_bytes(level, bytes);
            REQUIRE_TRUE(!runtime.is_error(estimate));
            REQUIRE_TRUE(maximum.per_worker_bytes >= estimate);
        }
        REQUIRE_TRUE(maximum.per_worker_bytes < runtime.estimate_block_workspace_bytes(22));
        REQUIRE_TRUE(maximum.per_worker_bytes >= standard.per_worker_bytes);
        REQUIRE_EQ(maximum.per_window_bytes, standard.per_window_bytes);
        std::vector<std::byte> source(bytes), encoded(runtime.block_compress_bound(bytes)), restored(bytes);
        for (std::size_t i = 0U; i < bytes; ++i) {
            source[i] = static_cast<std::byte>((i * 73U + i / 257U) & 255U);
        }
        for (const int level : {19, 22}) {
            const auto written = runtime.compress_block_with_context(context.get(), encoded.data(), encoded.size(),
                                                                     source.data(), source.size(), level);
            REQUIRE_TRUE(!runtime.is_error(written));
            REQUIRE_TRUE(ceiling.per_worker_bytes >= runtime.compression_workspace_bytes(context.get()));
            if (bytes >= largest_extent) {
                REQUIRE_TRUE(maximum.per_worker_bytes >= runtime.compression_workspace_bytes(context.get()));
            }
            const auto recovered = runtime.decompress_block(restored.data(), restored.size(), encoded.data(), written);
            REQUIRE_EQ(recovered, bytes);
            REQUIRE_EQ(restored, source);
        }
        largest_extent = std::max(largest_extent, bytes);
    }
    REQUIRE_EQ(flitzzip::cpu_encode_workspace_estimate(511U, {.cpu_maximum = true}, 1U).per_worker_bytes,
               flitzzip::cpu_encode_workspace_estimate(511U, {}, 1U).per_worker_bytes);
}

// Purpose: Compare configured one-shot frames to independent pledged streaming frames.
// Inputs: Separate reusable contexts, five effort levels, checksummed content-size frames and varied extents.
// Outputs: Exact frame bytes and restored sources, with the configured retained peak covered by one-shot admission.
TEST_CASE(host_memory_zstd_configured_one_shot_preserves_stream_frames) {
    const auto& runtime = flitzzip::zstd_runtime();
    const auto release = [&runtime](flitzzip::ZstdCompressionContext* context) {
        runtime.free_compression_context(context);
    };
    using Context = std::unique_ptr<flitzzip::ZstdCompressionContext, decltype(release)>;
    Context streaming(runtime.create_compression_context(), release);
    Context one_shot(runtime.create_compression_context(), release);
    REQUIRE_TRUE(streaming != nullptr && one_shot != nullptr);
    for (auto* context : {streaming.get(), one_shot.get()}) {
        REQUIRE_TRUE(
            !runtime.is_error(runtime.set_compression_parameter(context, flitzzip::kZstdContentChecksumParameter, 1)));
        REQUIRE_TRUE(
            !runtime.is_error(runtime.set_compression_parameter(context, flitzzip::kZstdContentSizeParameter, 1)));
    }
    constexpr std::array<std::size_t, 8> extents{0U, 1U, 31U, 4096U, 16385U, 262145U, 1048576U, 4097U};
    std::size_t streaming_peak = 0U;
    std::size_t one_shot_peak = 0U;
    std::size_t bound = 0U;
    for (const int level : {1, 5, 9, 19, 22}) {
        bound = std::max(bound, runtime.estimate_bounded_block_workspace_bytes(level, 1048576U));
        REQUIRE_TRUE(!runtime.is_error(bound));
        for (auto* context : {streaming.get(), one_shot.get()}) {
            REQUIRE_TRUE(!runtime.is_error(
                runtime.set_compression_parameter(context, flitzzip::kZstdCompressionLevelParameter, level)));
        }
        for (const auto bytes : extents) {
            std::vector<std::byte> source(bytes), restored(bytes);
            std::uint32_t state = 0x8A31C4D7U;
            for (std::size_t i = 0; i < bytes; ++i) {
                state = state * 1664525U + 1013904223U;
                source[i] = static_cast<std::byte>((i % 19U == 0U) ? (state >> 28U) : ((i / 97U) & 255U));
            }
            std::vector<std::byte> expected(runtime.block_compress_bound(bytes)), actual(expected.size());
            REQUIRE_TRUE(!runtime.is_error(runtime.set_compression_source_size(streaming.get(), bytes)));
            flitzzip::ZstdInputBuffer in{source.data(), source.size(), 0U};
            flitzzip::ZstdOutputBuffer out{expected.data(), expected.size(), 0U};
            REQUIRE_EQ(runtime.compress_stream(streaming.get(), &out, &in, flitzzip::ZstdEndDirective::End), 0U);
            REQUIRE_EQ(in.pos, bytes);
            const auto written = runtime.compress_configured_block(one_shot.get(), actual.data(), actual.size(),
                                                                   source.data(), source.size());
            REQUIRE_TRUE(!runtime.is_error(written));
            REQUIRE_EQ(written, out.pos);
            REQUIRE_TRUE(std::ranges::equal(std::span(actual).first(written), std::span(expected).first(out.pos)));
            REQUIRE_EQ(runtime.frame_content_size(actual.data(), written), bytes);
            REQUIRE_EQ(runtime.decompress_block(restored.data(), restored.size(), actual.data(), written), bytes);
            REQUIRE_EQ(restored, source);
            streaming_peak = std::max(streaming_peak, runtime.compression_workspace_bytes(streaming.get()));
            one_shot_peak = std::max(one_shot_peak, runtime.compression_workspace_bytes(one_shot.get()));
            REQUIRE_TRUE(one_shot_peak <= bound);
        }
    }
    REQUIRE_TRUE(one_shot_peak <= streaming_peak);
}

// Purpose: Account for tiny Deflate-only windows and bounded maximum-size block metadata.
// Inputs: Tiny windows, a maximum native window, and invalid estimator resource options.
// Outputs: Requires zero codec overhead only below the framing threshold and bounded per-window fan-out.
TEST_CASE(host_memory_cpu_workspace_small_and_invalid_windows) {
    const auto tiny = flitzzip::cpu_encode_workspace_estimate(8U, {}, 64U);
    REQUIRE_EQ(tiny.per_worker_bytes, 0U);
    REQUIRE_TRUE(tiny.per_window_bytes > 0U);
    const auto short_block = flitzzip::cpu_encode_workspace_estimate(9U, {}, 64U);
    REQUIRE_TRUE(short_block.per_worker_bytes > 0U);
    const auto full = flitzzip::cpu_encode_workspace_estimate(flitzzip::kMaxArchiveChunkBytes,
                                                              {.block_size = flitzzip::kMinArchiveBlockBytes}, 64U);
    REQUIRE_EQ(full.workers_per_window, flitzzip::kMaxCpuEncodeWorkersPerWindow);
    REQUIRE_TRUE(full.per_window_bytes >= 32768U * 2U * sizeof(flitzzip::BlockDescriptor));
    for (const auto chunk : {0ULL, flitzzip::kMaxArchiveChunkBytes + 1U}) {
        bool rejected = false;
        try {
            (void)flitzzip::cpu_encode_workspace_estimate(chunk, {}, 64U);
        } catch (const flitzzip::ArchiveError&) {
            rejected = true;
        }
        REQUIRE_TRUE(rejected);
    }
}

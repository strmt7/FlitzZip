#include "test_util.hpp"

#include "core/parallel_ranges.hpp"
#include "core/worker_budget.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Purpose: Verify balanced scheduling without allocating storage proportional to the logical item count.
// Inputs: count is a logical extent through SIZE_MAX; workers is a bounded requested task count.
// Outputs: Requires complete, disjoint, nonempty ranges with sizes differing by at most one.
void require_balanced_ranges(std::size_t count, std::uint32_t workers) {
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    std::mutex mutex;
    flitzzip::run_parallel_ranges(count, workers, [&](std::size_t begin, std::size_t end) {
        std::lock_guard lock(mutex);
        ranges.emplace_back(begin, end);
    });
    std::sort(ranges.begin(), ranges.end());
    const auto expected = std::min<std::size_t>(count, std::max(1U, workers));
    REQUIRE_EQ(ranges.size(), expected);
    std::size_t covered = 0;
    for (const auto& [begin, end] : ranges) {
        REQUIRE_EQ(begin, covered);
        REQUIRE_TRUE(end > begin && end <= count);
        REQUIRE_TRUE(end - begin >= count / expected);
        REQUIRE_TRUE(end - begin - count / expected <= 1U);
        covered = end;
    }
    REQUIRE_EQ(covered, count);
}

// Purpose: Keep production and RAM validation on one overflow-safe aggregate worker allocation policy.
// Inputs: Empty work, uneven queue depths, short entries, and extreme unsigned counts.
// Outputs: Requires exact floor allocation and the same worker-capped queue limit.
TEST_CASE(shared_codec_worker_budget_boundaries) {
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(32U, 32U, 80U), 1U);
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(32U, 4U, 80U), 8U);
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(32U, 4U, 1U), 32U);
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(32U, 0U, 0U), 32U);
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(64U, 17U, 80U), 3U);
    REQUIRE_EQ(flitzzip::resolve_worker_inflight_limit(32U, 64U, 80U), 32U);
    REQUIRE_EQ(flitzzip::resolve_worker_inflight_limit(0U, 0U, 0U), 1U);
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(std::numeric_limits<std::uint32_t>::max(), 1U, 1U),
               std::numeric_limits<std::uint32_t>::max());
    REQUIRE_EQ(flitzzip::resolve_codec_worker_count(std::numeric_limits<std::uint32_t>::max(),
                                                    std::numeric_limits<std::uint32_t>::max(),
                                                    std::numeric_limits<std::uint64_t>::max()),
               1U);
}

// Purpose: Prevent aggregate oversubscription independently of hardware, memory pressure, or scheduler timing.
// Inputs: All workers/inflight in [0,64] and available window counts in [0,80].
// Outputs: Requires positive shares, bounded queue admission, and aggregate workers within the normalized limit.
TEST_CASE(shared_codec_worker_budget_aggregate_matrix) {
    for (std::uint32_t workers = 0; workers <= 64U; ++workers) {
        for (std::uint32_t inflight = 0; inflight <= 64U; ++inflight) {
            for (std::uint64_t windows = 0; windows <= 80U; ++windows) {
                const auto active = flitzzip::resolve_worker_inflight_limit(workers, inflight, windows);
                const auto share = flitzzip::resolve_codec_worker_count(workers, inflight, windows);
                REQUIRE_TRUE(active >= 1U && share >= 1U);
                REQUIRE_TRUE(active <= std::max(1U, workers));
                REQUIRE_TRUE(active <= std::max(1U, inflight));
                REQUIRE_TRUE(active <= std::max<std::uint64_t>(1U, windows));
                REQUIRE_TRUE(static_cast<std::uint64_t>(active) * share <= std::max(1U, workers));
            }
        }
    }
}

// Purpose: Cover uneven, empty, short, and maximum-size logical range partitions using the production dispatcher.
// Inputs: Counts [0,17], workers [0,9], and SIZE_MAX without iterating or allocating that many items.
// Outputs: Requires one visit per item by partition geometry and no empty worker calls or unsigned overflow.
TEST_CASE(parallel_ranges_balanced_extents) {
    for (std::size_t count = 0; count <= 17U; ++count) {
        for (std::uint32_t workers = 0; workers <= 9U; ++workers) {
            require_balanced_ranges(count, workers);
        }
    }
    require_balanced_ranges(std::numeric_limits<std::size_t>::max(), 3U);
    require_balanced_ranges(std::numeric_limits<std::size_t>::max(), 4U);
}

// Purpose: Preserve borrowed callable/storage lifetime when either an async range or the caller range throws.
// Inputs: Four independent ranges; either the first asynchronous range or the calling-thread range fails.
// Outputs: Requires the original exception and completion of every other range before unwinding reaches the caller.
TEST_CASE(parallel_ranges_join_before_exception_escape) {
    for (const auto failing_begin : {0U, 6U}) {
        std::atomic<std::uint32_t> completed{0};
        bool threw = false;
        try {
            flitzzip::run_parallel_ranges(8U, 4U, [&](std::size_t begin, std::size_t) {
                if (begin == failing_begin) {
                    throw std::runtime_error("range failure");
                }
                ++completed;
            });
        } catch (const std::runtime_error& error) {
            threw = std::string(error.what()) == "range failure";
        }
        REQUIRE_TRUE(threw);
        REQUIRE_EQ(completed.load(), 3U);
    }
}

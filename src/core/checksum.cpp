#include "core/checksum.hpp"
#include "core/crc32_operators.hpp"
#include "core/resource_limits.hpp"

#include <algorithm>
#include <future>
#include <stdexcept>
#include <vector>

#include <limits>

#include "7zCrc.h"

namespace flitzzip {
namespace {

// Purpose: Reuse CRC zero-byte operators for every bit of the supported 64-bit concatenated length.
// Inputs: None; the fixed ZIP polynomial determines all operators and initialization is thread-safe.
// Outputs: Returns an immutable 8 KiB table; no per-call allocation or mutable length cache is used.
const auto& crc_byte_operators() {
    static const auto operators = crc_detail::make_byte_operators<std::numeric_limits<std::uint64_t>::digits>();
    return operators;
}

}  // namespace

// Purpose: Initialize the vendored IEEE CRC backend exactly once for checksums and 7-Zip SDK readers.
// Inputs: None; concurrent callers wait for complete table generation before any SDK CRC operation.
// Outputs: Publishes immutable SDK tables and capability selection without allocating or throwing.
void initialize_crc32_backend() noexcept {
    static const bool initialized = [] {
        CrcGenerateTable();
        return true;
    }();
    (void)initialized;
}

// Purpose: Compute or continue the ZIP-compatible CRC-32 of a borrowed byte range.
// Inputs: bytes remains readable for this call; seed is a finalized prior CRC, or zero for a new range.
// Outputs: Returns a finalized CRC without retaining input, allocating per call, or changing bytes.
std::uint32_t crc32(std::span<const std::byte> bytes, std::uint32_t seed) noexcept {
    if (bytes.empty()) {
        return seed;
    }
    initialize_crc32_backend();
    return CrcUpdate(seed ^ CRC_INIT_VAL, bytes.data(), bytes.size()) ^ CRC_INIT_VAL;
}

// Purpose: Combine finalized ZIP CRCs using precomputed zero-byte operators rather than rebuilding matrices.
// Inputs: Ordered CRC values and the full 64-bit byte length of the second range; zero length preserves first_crc.
// Outputs: Returns the concatenated CRC without allocation, throwing, or changing either caller value.
std::uint32_t crc32_combine(std::uint32_t first_crc, std::uint32_t second_crc, std::uint64_t second_len) {
    if (second_len == 0) {
        return first_crc;
    }
    if (first_crc == 0U) {
        return second_crc;
    }
    const auto& operators = crc_byte_operators();
    auto crc = first_crc;
    for (std::size_t index = 0U; second_len != 0U; ++index) {
        if ((second_len & 1U) != 0U) {
            crc = crc_detail::matrix_times(operators.powers[index], crc);
        }
        second_len >>= 1U;
    }
    return crc ^ second_crc;
}

// Purpose: Append repetitions of an independently hashed byte sequence.
// Inputs: Prefix CRC, sequence CRC and positive byte length, and repetition count.
// Outputs: Combined CRC without materializing repetitions; all products are caller-bounded.
static std::uint32_t append_repeated_crc(std::uint32_t crc, std::uint32_t repeated, std::uint64_t length,
                                         std::uint64_t repetitions) {
    while (repetitions != 0U) {
        if ((repetitions & 1U) != 0U) {
            crc = crc32_combine(crc, repeated, length);
        }
        repetitions >>= 1U;
        if (repetitions != 0U) {
            repeated = crc32_combine(repeated, repeated, length);
            length *= 2U;
        }
    }
    return crc;
}

// Purpose: Extend a CRC by a run of identical bytes without allocating or iterating over the decoded run.
// Inputs: `crc` is the prefix CRC, `value` is the repeated byte, and `count` is the decoded block length.
// Outputs: Returns the CRC of the prefix followed by the run, using CRCs of successive powers of two.
std::uint32_t crc32_append_fill(std::uint32_t crc, std::uint8_t value, std::uint32_t count) {
    return append_repeated_crc(crc, crc32(std::as_bytes(std::span(&value, 1))), 1U, count);
}

// Purpose: Extend a CRC by exactly count bytes from repeated copies of a motif.
// Inputs: Finalized prefix CRC, nonempty motif when count is positive, and bounded decoded byte count.
// Outputs: CRC of the logical repeated bytes, including a final partial motif, without allocating a run.
std::uint32_t crc32_append_pattern(std::uint32_t crc, std::span<const std::byte> motif, std::uint32_t count) {
    if (count == 0U) {
        return crc;
    }
    if (motif.empty()) {
        throw std::invalid_argument("CRC motif is empty");
    }
    if (count <= motif.size()) {
        return crc32(motif.first(count), crc);
    }
    crc = append_repeated_crc(crc, crc32(motif), motif.size(), count / motif.size());
    return crc32(motif.first(count % motif.size()), crc);
}

// Purpose: Hash independent large ranges and combine their finalized CRCs in byte order.
// Inputs: bytes is stable borrowed output; workers bounds CPU tasks, with at least 8 MiB per admitted task.
// Outputs: Returns the exact serial IEEE CRC; all asynchronous readers finish before borrowed storage can be released.
std::uint32_t crc32_parallel(std::span<const std::byte> bytes, std::uint32_t workers) {
    constexpr std::size_t minimum_task_bytes = 8U * 1024U * 1024U;
    const auto count = std::min<std::size_t>({workers, kMaxArchiveWorkers, bytes.size() / minimum_task_bytes});
    if (count <= 1U) {
        return crc32(bytes);
    }
    const auto stride = bytes.size() / count;
    std::vector<std::future<std::uint32_t>> pending;
    pending.reserve(count - 1U);
    for (std::size_t index = 1U; index < count; ++index) {
        const auto offset = stride * index;
        const auto extent = index + 1U == count ? bytes.size() - offset : stride;
        pending.push_back(
            std::async(std::launch::async, [part = bytes.subspan(offset, extent)] { return crc32(part); }));
    }
    auto checksum = crc32(bytes.first(stride));
    for (std::size_t index = 1U; index < count; ++index) {
        const auto extent = index + 1U == count ? bytes.size() - stride * index : stride;
        checksum = crc32_combine(checksum, pending[index - 1U].get(), extent);
    }
    return checksum;
}

}  // namespace flitzzip

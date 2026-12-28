#pragma once

#include "core/archive.hpp"
#include "core/archive_index.hpp"
#include "core/file_manifest.hpp"

#include <cstddef>
#include <iosfwd>
#include <span>

namespace flitzzip {

inline constexpr std::size_t kArchiveEncodeBatchFiles = 64;
inline constexpr std::uint64_t kArchiveEncodeBatchBytes = 8U * 1024U * 1024U;
inline constexpr std::size_t kMaxPackedGroupEntries = 2U * kMaxPackedGroupFiles;

// Purpose: Select a bounded consecutive prefix of independently encodable small regular files.
// Inputs: entries are the remaining manifest; options supplies validated chunk/block bounds and backend policy.
// Outputs: Returns zero unless at least two files fit both byte/count bounds; forced CPU retains its existing path.
std::size_t archive_encode_batch_count(std::span<const ManifestEntry> entries, const CompressOptions& options);

// Purpose: Read locked small sources and append their independently encoded payloads to a staging archive.
// Inputs: entries must be a complete eligible batch; options controls the codec; output/index receive bytes/metadata;
// stats, block_count, progress, callback, and telemetry retain operation-level accounting.
// Outputs: Appends one independent entry per source, retaining source locks through writes; throws on any failure.
void compress_manifest_batch(std::span<const ManifestEntry> entries, const CompressOptions& options,
                             std::ostream& output, ArchiveIndex& index, OperationStats& stats,
                             std::uint64_t& block_count, ProgressState& progress, const ProgressCallback& callback,
                             const std::shared_ptr<GpuTelemetry>& telemetry);

// Purpose: Select one bounded packed-density manifest range, including index-only entries.
// Inputs: Remaining manifest and validated create options. Outputs: Eligible prefix count or zero for normal encoding.
std::size_t archive_packed_group_count(std::span<const ManifestEntry> entries, const CompressOptions& options);

// Purpose: Compare complete independent density winners with one bounded common CPU payload.
// Inputs: Eligible manifest range, exclusive staging stream/index, operation counters and cancellation state.
// Outputs: Appends exact independent entries or a smaller versioned group, retaining source locks through writes.
void compress_manifest_packed_group(std::span<const ManifestEntry> entries, const CompressOptions& options,
                                    std::ostream& output, ArchiveIndex& index, std::uint64_t& block_count,
                                    ProgressState& progress, const ProgressCallback& callback,
                                    const std::shared_ptr<GpuTelemetry>& telemetry);

// Named retained candidate and index allowance; normal codec workspace is admitted separately.
std::uint64_t archive_packed_cold_encode_reserve() noexcept;

// Admit the complete explicit V1 scope before any staging publication is reserved.
void validate_archive_packed_cold_manifest(std::span<const ManifestEntry> entries, const CompressOptions& options);

// Write the selected V1 cover through the existing ordinary and packed writer paths.
// The supplied archive index and stream must be empty. Actual codec owners remain private;
// all losing owners are retired before writes. The final caller checks the closed archive extent.
NativePackedColdStats compress_manifest_packed_cold(std::span<const ManifestEntry> entries,
                                                    const CompressOptions& options, std::ostream& output,
                                                    ArchiveIndex& index, std::uint64_t& block_count,
                                                    ProgressState& progress, const ProgressCallback& callback,
                                                    const std::shared_ptr<GpuTelemetry>& telemetry);

}  // namespace flitzzip

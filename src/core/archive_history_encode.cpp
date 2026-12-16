#include "core/archive_history_encode.hpp"

#include "core/archive_blocks.hpp"
#include "core/archive_history_index.hpp"
#include "core/archive_index.hpp"
#include "core/archive_stream_progress.hpp"
#include "core/checksum.hpp"
#include "core/file_publish.hpp"
#include "core/host_memory_budget.hpp"
#include "core/integrity.hpp"
#include "core/ppmd_codec.hpp"
#include "core/result.hpp"
#include "zstd/zstd_prefix_codec.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <optional>
#include <span>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace flitzzip {
namespace {

constexpr std::uint64_t kMaximumHistorySourceBytes = 2ULL * 1024U * 1024U * 1024U;
constexpr std::uint64_t kMinimumHistoryReferenceSavings = 4096U;
constexpr std::size_t kMaximumSnapshotRoots = 256U;

// Purpose: Identify an explicit directory root rather than a nested manifest entry.
// Inputs: Manifest entry. Outputs: True only for a root directory with a single original archive component.
bool is_root(const ManifestEntry& entry) {
    return entry.directory && !entry.archive_path.empty() &&
           entry.archive_path.find('/') == entry.archive_path.size() - 1U;
}

struct OrderedFile {
    std::size_t manifest_index = 0U;
    std::uint32_t epoch = 0U;
    std::string_view relative;
};

// Purpose: Order original regular files chronologically without changing original member-table order.
// Inputs: Manifest and already resolved root names. Outputs: Stable chronological, relative-path-major file list.
std::vector<OrderedFile> chronological_files(const Manifest& manifest, const std::vector<std::string>& roots) {
    std::unordered_map<std::string_view, std::uint32_t> epochs;
    for (std::uint32_t i = 0U; i < roots.size(); ++i) {
        epochs.emplace(roots[i], i);
    }
    std::vector<OrderedFile> files;
    files.reserve(static_cast<std::size_t>(manifest.file_count));
    for (std::size_t i = 0U; i < manifest.entries.size(); ++i) {
        const auto& entry = manifest.entries[i];
        if (entry.directory) {
            continue;
        }
        const std::string_view path(entry.archive_path);
        const auto split = path.find('/');
        const auto epoch = epochs.find(path.substr(0, split));
        if (split == std::string_view::npos || epoch == epochs.end()) {
            throw ArchiveError("history file does not belong to an ordered snapshot root");
        }
        files.push_back({i, epoch->second, path.substr(split + 1U)});
    }
    std::ranges::sort(files, [](const OrderedFile& a, const OrderedFile& b) {
        return std::tie(a.epoch, a.relative) < std::tie(b.epoch, b.relative);
    });
    return files;
}

// Purpose: Configure the existing CPU block portfolio for one complete literal slab.
// Inputs: Borrowed cancellation checkpoint and explicit policy. Outputs: CPU-only single-worker slab codec.
GpuCodecOptions slab_codec(const ProgressCheckpoint& checkpoint, const HistoryCandidatePolicy& policy) {
    GpuCodecOptions options;
    options.require_gpu = false;
    options.force_cpu = true;
    options.block_size = static_cast<std::uint32_t>(kMaxZstdPrefixBytes);
    options.worker_count = 1U;
    options.compression_level = policy.slab_effort;
    options.compression_mode = policy.slab_mode;
    options.encode_checkpoint = borrow_archive_checkpoint(checkpoint);
    return options;
}

// Purpose: Borrow a fixed explicit PPMd trial subset for history research.
// Inputs: Non-default research policy. Outputs: Admitted order sequence or ArchiveError.
std::span<const unsigned> history_ppmd_orders(HistoryPpmdTrials policy) {
    static constexpr std::array<unsigned, 4> ascending{6U, 8U, 10U, 12U};
    static constexpr std::array<unsigned, 4> descending{12U, 10U, 8U, 6U};
    static constexpr std::array<unsigned, 1> high{12U};
    static constexpr std::array<unsigned, 2> high_pair{10U, 12U};
    switch (policy) {
    case HistoryPpmdTrials::AllAscending:
        return ascending;
    case HistoryPpmdTrials::AllDescending:
        return descending;
    case HistoryPpmdTrials::Order12:
        return high;
    case HistoryPpmdTrials::Orders10And12:
        return high_pair;
    case HistoryPpmdTrials::CodecDefault:
        break;
    }
    throw ArchiveError("unknown explicit history PPMd policy");
}

// Purpose: Ensure the bounded source spool, candidate, recipe and sequential codec estimates fit.
// Inputs: Admitted manifest, target literal slab size, private candidate pathname and explicit codec policy.
// Outputs: Eligibility for optional work.
bool history_eligible(const Manifest& manifest, std::uint32_t target, const std::filesystem::path& candidate,
                      const HistoryCandidatePolicy& policy) {
    if (manifest.total_file_bytes > kMaximumHistorySourceBytes ||
        manifest.path_metadata_bytes + 24ULL + 56ULL * manifest.entries.size() > kMaxHistoryRecipeBytes) {
        return false;
    }
    std::size_t largest = 0U;
    for (const auto& entry : manifest.entries) {
        if (!entry.directory) {
            if (entry.size > kMaxZstdPrefixBytes) {
                return false;
            }
            largest = std::max(largest, static_cast<std::size_t>(entry.size));
        }
    }
    if (largest == 0U) {
        return false;
    }
    std::error_code error;
    const auto disk = std::filesystem::space(candidate.parent_path(), error);
    if (error || disk.available < 3ULL * manifest.total_file_bytes + kMaxHistoryRecipeBytes + 1024U * 1024U) {
        return false;
    }
    const auto memory = safe_host_memory_growth_bytes(query_host_memory_snapshot());
    const auto metadata = 4ULL * (manifest.path_metadata_bytes + 128ULL * manifest.entries.size());
    const auto prefix = native_prefix_encode_workspace(policy.prefix_effort, largest) + 3ULL * largest;
    const auto slab = std::max<std::uint64_t>(target, largest);
    const auto codec = slab_codec({}, policy);
    const auto workspace = cpu_encode_workspace_estimate(slab, cpu_archive_codec_options(codec), 1U);
    const auto explicit_ppmd =
        policy.ppmd_trials == HistoryPpmdTrials::CodecDefault ? 0U : slab + estimate_native_ppmd_encode_workspace(slab);
    const auto slab_memory = 3ULL * slab + workspace.per_window_bytes + workspace.per_worker_bytes + explicit_ppmd;
    return metadata + std::max(prefix, slab_memory) <= memory;
}

// Purpose: Own an operation-private, seekable spool of exact original units and admitted prefix frames.
// Inputs: Private candidate path whose publication is independently owned. Outputs: A bounded temporary file cleaned on
// destruction.
class HistorySpool final {
  public:
    // Purpose: Reserve and open one private read/write spool.
    // Inputs: Private candidate path. Outputs: Empty exclusive spool or an I/O error.
    explicit HistorySpool(const std::filesystem::path& candidate)
        : publication_(candidate),
          stream_(publication_.staging_path(), std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc) {
        if (!stream_) {
            throw ArchiveError("cannot open private history spool");
        }
    }

    // Purpose: Append one complete original unit or prefix frame.
    // Inputs: Stable bytes. Outputs: Exact spool-relative starting offset.
    std::uint64_t append(std::span<const std::byte> bytes) {
        const auto offset = size_;
        if (!bytes.empty()) {
            stream_.seekp(static_cast<std::streamoff>(size_), std::ios::beg);
            stream_.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (!stream_) {
                throw ArchiveError("cannot write private history spool");
            }
            size_ += bytes.size();
        }
        return offset;
    }

    // Purpose: Read one admitted extent into caller-owned storage.
    // Inputs: Previously appended offset and exact output span. Outputs: Fills the complete span or throws.
    void read(std::uint64_t offset, std::span<std::byte> bytes) {
        if (bytes.empty()) {
            return;
        }
        stream_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        stream_.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!stream_) {
            throw ArchiveError("cannot read private history spool");
        }
    }

    // Purpose: Retrieve a complete earlier original or prefix frame.
    // Inputs: Previously appended offset and extent. Outputs: Owned exact bytes.
    std::vector<std::byte> load(std::uint64_t offset, std::size_t size) {
        std::vector<std::byte> bytes(size);
        read(offset, bytes);
        return bytes;
    }

  private:
    FilePublishTransaction publication_;
    std::fstream stream_;
    std::uint64_t size_ = 0U;
};

struct PlannedOriginal {
    std::uint64_t raw_offset = 0U;
    std::uint64_t frame_offset = 0U;
    std::string_view relative;
    std::uint32_t epoch = 0U;
};

struct HistoryPlan {
    HistoryIndex index;
    std::vector<PlannedOriginal> originals;
    std::uint64_t estimated_reference_savings = 0U;
};

// Purpose: Read an original regular file under its admitted source lock.
// Inputs: Manifest file whose size is at most 8 MiB. Outputs: Complete exact file bytes.
std::vector<std::byte> read_original(const ManifestEntry& entry) {
    const auto lock = lock_manifest_source(entry);
    std::ifstream source(entry.source_path, std::ios::binary);
    if (!source) {
        throw ArchiveError("cannot open history source: " + entry.archive_path);
    }
    std::vector<std::byte> bytes(static_cast<std::size_t>(entry.size));
    if (!bytes.empty()) {
        source.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!source) {
            throw ArchiveError("history source ended before its admitted extent");
        }
    }
    return bytes;
}

// Purpose: Plan exact aliases, then actual checksummed prefix frames against one earlier same-path original.
// Inputs: Private spool and borrowed stable source metadata. Outputs: Bounded unit graph and exact spooled originals.
class HistoryPlanner final {
  public:
    // Purpose: Construct an empty history planner for one literal target.
    // Inputs: Stable spool, target size and prefix effort. Outputs: Empty unit and alias tables.
    HistoryPlanner(HistorySpool& spool, std::uint32_t target, int prefix_effort)
        : spool_(spool), prefix_effort_(prefix_effort) {
        plan_.index.slab_target = target;
    }

    // Purpose: Record every original path and its exact chronological unit.
    // Inputs: Manifest, chronological file order and optional checkpoint. Outputs: Completed plan; no codec context
    // escapes.
    HistoryPlan build(const Manifest& manifest, const std::vector<OrderedFile>& files,
                      const ProgressCheckpoint& checkpoint) {
        for (const auto& entry : manifest.entries) {
            plan_.index.members.push_back({entry.archive_path, kHistoryNoUnit});
        }
        plan_.index.units.reserve(files.size());
        plan_.originals.reserve(files.size());
        for (const auto& file : files) {
            invoke_archive_checkpoint(checkpoint);
            const auto data = read_original(manifest.entries[file.manifest_index]);
            plan_.index.members[file.manifest_index].unit = add(file, data);
        }
        return std::move(plan_);
    }

  private:
    // Purpose: Find a previous exact content unit using SHA-256 only as a shortlist, not equality.
    // Inputs: Exact current bytes and digest. Outputs: Earlier unit ordinal only after byte comparison.
    std::optional<std::uint32_t> exact(std::span<const std::byte> data, const std::string& digest) {
        const auto it = seen_.find(digest);
        if (it != seen_.end()) {
            for (const auto id : it->second) {
                const auto& unit = plan_.index.units[id];
                if (unit.decoded_bytes == data.size() &&
                    std::ranges::equal(spool_.load(plan_.originals[id].raw_offset, data.size()), data)) {
                    return id;
                }
            }
        }
        return std::nullopt;
    }

    // Purpose: Evaluate one eligible earlier same-path original by actual complete stored-frame gain.
    // Inputs: Current original file, its bytes, and initially literal unit. Outputs: Optional exact prefix frame.
    std::vector<std::byte> try_prefix(const OrderedFile& file, std::span<const std::byte> data, HistoryUnit& unit) {
        const auto it = latest_.find(file.relative);
        if (it == latest_.end() || data.empty()) {
            return {};
        }
        const auto base_id = it->second;
        const auto& base = plan_.index.units[base_id];
        const auto extent = static_cast<std::size_t>(base.decoded_bytes);
        if (plan_.originals[base_id].epoch >= file.epoch || base.depth >= 2U || extent == 0U ||
            extent > 2U * data.size() || data.size() > 2U * extent) {
            return {};
        }
        if (!encoder_) {
            encoder_.emplace(prefix_effort_);
        }
        const auto ordinary_size = std::min(data.size(), encoder_->encode(data).size());
        const auto original = spool_.load(plan_.originals[base_id].raw_offset, extent);
        auto frame = encoder_->encode(data, original);
        if (100ULL * frame.size() > 97ULL * ordinary_size) {
            return {};
        }
        unit.kind = HistoryUnitKind::Prefix;
        unit.owner = base_id;
        unit.depth = static_cast<std::uint8_t>(base.depth + 1U);
        unit.stored_bytes = static_cast<std::uint32_t>(frame.size());
        plan_.estimated_reference_savings += ordinary_size - frame.size();
        return frame;
    }

    // Purpose: Append one new original or reuse an exact earlier unit, preserving deterministic earlier-base order.
    // Inputs: Chronological file identity and complete bytes. Outputs: Original unit ordinal.
    std::uint32_t add(const OrderedFile& file, std::span<const std::byte> data) {
        auto digest = sha256_bytes(data);
        if (const auto prior = exact(data, digest)) {
            plan_.estimated_reference_savings += data.size();
            return *prior;
        }
        const auto id = static_cast<std::uint32_t>(plan_.index.units.size());
        HistoryUnit unit;
        unit.decoded_bytes = static_cast<std::uint32_t>(data.size());
        unit.crc32 = crc32(data);
        auto frame = try_prefix(file, data, unit);
        const auto raw_offset = spool_.append(data);
        const auto frame_offset = spool_.append(frame);
        plan_.index.units.push_back(unit);
        plan_.originals.push_back({raw_offset, frame_offset, file.relative, file.epoch});
        seen_[std::move(digest)].push_back(id);
        if (unit.depth < 2U) {
            latest_[file.relative] = id;
        }
        return id;
    }

    HistorySpool& spool_;
    int prefix_effort_;
    HistoryPlan plan_;
    std::optional<NativePrefixEncoder> encoder_;
    std::unordered_map<std::string, std::vector<std::uint32_t>> seen_;
    std::unordered_map<std::string_view, std::uint32_t> latest_;
};

// Purpose: Write bounded payload bytes at the current physical archive cursor.
// Inputs: Private output stream and stable payload. Outputs: Complete write or ArchiveError.
void write_payload(std::ostream& output, std::span<const std::byte> bytes) {
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!output) {
            throw ArchiveError("cannot write private history payload");
        }
    }
}

// Purpose: Emit one literal slab and assign its original slices to that physical owner.
// Inputs: Plan, exact encoded descriptor/payload and literal IDs. Outputs: One complete slab and updated physical
// cursor.
void emit_slab(HistoryPlan& plan, std::ostream& output, std::uint64_t& cursor, const BlockDescriptor& block,
               std::uint32_t checksum, std::span<const std::byte> payload, std::span<const std::uint32_t> ids) {
    const auto owner = static_cast<std::uint32_t>(plan.index.slabs.size());
    for (const auto id : ids) {
        plan.index.units[id].owner = owner;
    }
    plan.index.slabs.push_back({cursor, checksum, block});
    write_payload(output, payload);
    cursor += payload.size();
}

// Purpose: Encode one literal slab using ordinary policy or an explicitly measured PPMd subset.
// Inputs: Owned bytes, existing CPU-only codec options and explicit trial selection.
// Outputs: Complete ordinary or strictly smaller PPMd payload, with the CRC of the original slab.
EncodedChunk encode_history_slab(std::vector<std::byte> bytes, const GpuCodecOptions& options,
                                 HistoryPpmdTrials policy) {
    if (policy == HistoryPpmdTrials::CodecDefault) {
        return encode_owned_chunk(std::move(bytes), options);
    }
    auto baseline = cpu_archive_codec_options(options);
    baseline.cpu_ppmd = false;
    auto encoded = encode_chunk_cpu(bytes, baseline);
    if (encoded.blocks.size() != 1U || encoded.gpu_used) {
        throw ArchiveError("history explicit PPMd slab codec geometry differs");
    }
    // This probe borrows its input for further trials. Only the owned route above already supplies a source CRC.
    encoded.source_crc32 = crc32(bytes);
    encoded.source_crc32_available = true;
    auto& block = encoded.blocks.front();
    if (bytes.size() < kMinArchiveBlockBytes || block.kind == BlockKind::Fill || block.kind == BlockKind::Pattern ||
        block.kind == BlockKind::GpuSparsePattern) {
        return encoded;
    }
    auto candidate = select_native_ppmd_payload_with_orders(bytes, block.encoded_len, history_ppmd_orders(policy),
                                                            baseline.encode_checkpoint);
    if (candidate) {
        block.kind = BlockKind::CpuPpmd;
        block.fill_value = 0U;
        block.encoded_len = static_cast<std::uint32_t>(candidate->size());
        encoded.payload = std::move(*candidate);
    }
    return encoded;
}

// Purpose: Encode a complete group using the requested existing CPU methods without storing unprofitable shared raw
// slabs. Inputs: Literal bytes, original slice IDs and bounded CPU policy. Outputs: One compressed slab or individual
// raw slabs.
void encode_slab(HistoryPlan& plan, std::ostream& output, std::uint64_t& cursor, std::vector<std::byte> bytes,
                 std::span<const std::uint32_t> ids, const GpuCodecOptions& options, HistoryPpmdTrials ppmd_trials) {
    const auto encoded = encode_history_slab(std::move(bytes), options, ppmd_trials);
    if (encoded.blocks.size() != 1U || encoded.gpu_used) {
        throw ArchiveError("history literal slab codec geometry differs");
    }
    const auto& block = encoded.blocks.front();
    if (ids.size() > 1U && block.kind == BlockKind::Raw) {
        for (const auto id : ids) {
            auto& unit = plan.index.units[id];
            const auto payload =
                std::span(encoded.payload).subspan(static_cast<std::size_t>(unit.offset), unit.decoded_bytes);
            unit.offset = 0U;
            const BlockDescriptor raw{BlockKind::Raw, 0U, unit.decoded_bytes, 0U, unit.decoded_bytes};
            emit_slab(plan, output, cursor, raw, unit.crc32, payload, std::span(&id, 1));
        }
    } else {
        if (!encoded.source_crc32_available) {
            throw ArchiveError("history literal slab source checksum is unavailable");
        }
        emit_slab(plan, output, cursor, block, encoded.source_crc32, encoded.payload, ids);
    }
}

// Purpose: Determine literal slab order from first original relative paths and chronological roots.
// Inputs: Completed unique unit plan. Outputs: Nonempty literal ordinals in stable cross-revision path order.
std::vector<std::uint32_t> literal_order(const HistoryPlan& plan) {
    std::vector<std::uint32_t> ids;
    for (std::uint32_t i = 0U; i < plan.index.units.size(); ++i) {
        const auto& unit = plan.index.units[i];
        if (unit.kind == HistoryUnitKind::Literal && unit.decoded_bytes != 0U) {
            ids.push_back(i);
        }
    }
    std::ranges::sort(ids, [&](std::uint32_t a, std::uint32_t b) {
        const auto& lhs = plan.originals[a];
        const auto& rhs = plan.originals[b];
        return std::tie(lhs.relative, lhs.epoch) < std::tie(rhs.relative, rhs.epoch);
    });
    return ids;
}

// Purpose: Form complete literal slabs with original-boundary packing, including single larger originals.
// Inputs: Plan, private spool/output, observer and explicit slab policy. Outputs: All slabs written and cursor
// advanced.
void write_literal_slabs(HistoryPlan& plan, HistorySpool& spool, std::ostream& output, std::uint64_t& cursor,
                         const ProgressCheckpoint& checkpoint, const HistoryCandidatePolicy& policy) {
    const auto ids = literal_order(plan);
    const auto options = slab_codec(checkpoint, policy);
    std::vector<std::byte> bytes;
    std::vector<std::uint32_t> group;
    const auto flush = [&] {
        if (!group.empty()) {
            invoke_archive_checkpoint(checkpoint);
            encode_slab(plan, output, cursor, std::move(bytes), group, options, policy.ppmd_trials);
            bytes.clear();
            group.clear();
        }
    };
    for (const auto id : ids) {
        invoke_archive_checkpoint(checkpoint);
        auto& unit = plan.index.units[id];
        if (!group.empty() && bytes.size() + unit.decoded_bytes > plan.index.slab_target) {
            flush();
        }
        unit.offset = bytes.size();
        bytes.resize(bytes.size() + unit.decoded_bytes);
        spool.read(plan.originals[id].raw_offset, std::span(bytes).subspan(static_cast<std::size_t>(unit.offset)));
        group.push_back(id);
    }
    flush();
}

// Purpose: Materialize complete prefix frames after all literal slab payloads.
// Inputs: Plan, private spool/output and physical cursor. Outputs: Exact absolute prefix offsets.
void write_prefix_units(HistoryPlan& plan, HistorySpool& spool, std::ostream& output, std::uint64_t& cursor,
                        const ProgressCheckpoint& checkpoint) {
    for (std::size_t i = 0U; i < plan.index.units.size(); ++i) {
        invoke_archive_checkpoint(checkpoint);
        auto& unit = plan.index.units[i];
        if (unit.kind == HistoryUnitKind::Prefix) {
            unit.offset = cursor;
            const auto frame = spool.load(plan.originals[i].frame_offset, unit.stored_bytes);
            write_payload(output, frame);
            cursor += frame.size();
        }
    }
}

// Purpose: Write all physical payloads, one direct recipe and the exact native footer.
// Inputs: Completed plan, private spool, candidate path, observer and policy. Outputs: Fully closed candidate archive.
void write_candidate(HistoryPlan& plan, HistorySpool& spool, const std::filesystem::path& candidate,
                     const ProgressCheckpoint& checkpoint, const HistoryCandidatePolicy& policy) {
    std::ofstream output(candidate, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot open private history candidate");
    }
    std::uint64_t cursor = 0U;
    write_literal_slabs(plan, spool, output, cursor, checkpoint, policy);
    write_prefix_units(plan, spool, output, cursor, checkpoint);
    plan.index.index_offset = cursor;
    write_history_index(output, plan.index, checkpoint);
    const auto end = output.tellp();
    if (end < std::streampos(0)) {
        throw ArchiveError("cannot position history candidate footer");
    }
    write_u32(output, kFlitzZipFooterMagic);
    write_u32(output, kFlitzZipHistoryVersion);
    write_u64(output, cursor);
    write_u64(output, static_cast<std::uint64_t>(end) - cursor);
    output.close();
    if (!output) {
        throw ArchiveError("cannot finish private history candidate");
    }
}

}  // namespace

std::vector<std::string> resolve_history_roots(const std::vector<std::filesystem::path>& sources,
                                               const Manifest& manifest) {
    if (sources.size() < 2U || sources.size() > kMaximumSnapshotRoots) {
        throw ArchiveError("CPU history requires 2 to 256 chronological snapshot directories");
    }
    std::vector<std::string> roots;
    for (const auto& source : sources) {
        const auto it = std::ranges::find_if(manifest.entries, [&](const ManifestEntry& entry) {
            if (!is_root(entry)) {
                return false;
            }
            std::error_code error;
            return std::filesystem::equivalent(entry.source_path, source, error) && !error;
        });
        if (it == manifest.entries.end()) {
            throw ArchiveError("CPU history sources must be snapshot directories");
        }
        const auto name = it->archive_path.substr(0U, it->archive_path.size() - 1U);
        if (std::ranges::find(roots, name) != roots.end()) {
            throw ArchiveError("CPU history snapshot root names must be distinct");
        }
        roots.push_back(name);
    }
    return roots;
}

bool try_write_history_candidate(const Manifest& manifest, const std::vector<std::string>& roots,
                                 const CompressOptions& options, const std::filesystem::path& candidate,
                                 const ProgressCheckpoint& checkpoint, const HistoryCandidatePolicy& policy) {
    validate_native_compression_policy(policy.slab_mode, policy.slab_effort, false, true);
    if (policy.ppmd_trials != HistoryPpmdTrials::CodecDefault) {
        static_cast<void>(history_ppmd_orders(policy.ppmd_trials));
    }
    const auto target = options.block_size <= kHistorySmallSlabBytes ? kHistorySmallSlabBytes : kHistoryLargeSlabBytes;
    if (!history_eligible(manifest, target, candidate, policy)) {
        return false;
    }
    const auto files = chronological_files(manifest, roots);
    HistorySpool spool(candidate);
    auto plan = HistoryPlanner(spool, target, policy.prefix_effort).build(manifest, files, checkpoint);
    if (plan.estimated_reference_savings < kMinimumHistoryReferenceSavings) {
        return false;
    }
    write_candidate(plan, spool, candidate, checkpoint, policy);
    return true;
}

}  // namespace flitzzip

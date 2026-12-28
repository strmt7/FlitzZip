#include "core/archive_history_decode.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/checksum.hpp"
#include "core/decoded_chunk.hpp"
#include "core/file_publish.hpp"
#include "core/host_memory_budget.hpp"
#include "core/lzma2_block.hpp"
#include "core/path_safety.hpp"
#include "core/path_text.hpp"
#include "core/ppmd_block.hpp"
#include "core/result.hpp"
#include "core/structured/structured_memory.hpp"
#include "zstd/zstd_prefix_codec.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace flitzzip {
namespace {

using UnitConsumer = std::function<void(std::uint32_t, std::span<const std::byte>)>;
using OrdinalLists = std::vector<std::vector<std::uint32_t>>;

// Purpose: Read exactly one admitted physical payload.
// Inputs: Pinned stream, physical offset and stored byte count. Outputs: Complete payload bytes.
std::vector<std::byte> read_payload(std::istream& input, std::uint64_t offset, std::uint32_t size) {
    std::vector<std::byte> bytes(size);
    if (!bytes.empty()) {
        input.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!input) {
            throw ArchiveError("history payload is incomplete");
        }
    }
    return bytes;
}

// Purpose: Estimate a single existing CPU block inverse and its input/output owners.
// Inputs: Admitted slab descriptor. Outputs: Conservative sequential decode workspace bytes.
std::uint64_t slab_decode_workspace(const BlockDescriptor& block) {
    const auto extent = static_cast<std::uint64_t>(block.uncompressed_len);
    auto workspace = extent * 3U;
    if (block.kind == BlockKind::CpuStructured) {
        workspace += structured::kDecodeBytesPerSourceByte * extent + structured::estimate_decode_fixed_workspace();
    } else if (block.kind == BlockKind::CpuLzma2) {
        workspace += kNativeLzma2DecodeWorkspaceBytes;
    } else if (block.kind == BlockKind::CpuPpmd) {
        workspace += estimate_native_ppmd_decode_workspace(block.uncompressed_len);
    }
    return workspace;
}

// Purpose: Account for one slab inverse, retained prefix outputs and traversal tables.
// Inputs: Admitted recipe and optional selected unit. Outputs: Throws if the actual decode route cannot fit.
void admit_decode_memory(const AdmittedHistoryIndex& admitted, const HistoryMember* selected) {
    const auto& index = admitted.index;
    const auto& summary = admitted.summary;
    std::uint64_t slab_workspace = 0U;
    std::uint32_t prefix_extent = 0U;
    std::uint64_t traversal = 0U;
    if (selected) {
        auto id = selected->unit;
        while (index.units[id].kind == HistoryUnitKind::Prefix) {
            prefix_extent = std::max(prefix_extent, index.units[id].decoded_bytes);
            id = index.units[id].owner;
        }
        const auto& literal = index.units[id];
        if (literal.decoded_bytes != 0U) {
            slab_workspace = slab_decode_workspace(index.slabs[literal.owner].block);
        }
    } else {
        for (const auto& slab : index.slabs) {
            slab_workspace = std::max(slab_workspace, slab_decode_workspace(slab.block));
        }
        prefix_extent = summary.prefix_units == 0U ? 0U : summary.largest_unit_bytes;
        traversal = (2U * index.units.size() + index.slabs.size()) * sizeof(std::vector<std::uint32_t>) +
                    (index.members.size() + index.units.size()) * 2U * sizeof(std::uint32_t);
    }
    const auto prefix_workspace =
        prefix_extent == 0U ? 0U : native_prefix_decode_workspace(prefix_extent) + 3ULL * prefix_extent;
    if (slab_workspace + prefix_workspace + traversal > safe_host_memory_growth_bytes(query_host_memory_snapshot())) {
        throw ArchiveError("history decode exceeds FlitzZip memory budget");
    }
}

// Purpose: Decode and verify originals, retaining one literal slab and at most two dependent frames.
// Inputs: Borrowed stream, admitted recipe and checkpoint. Outputs: Verified byte views for synchronous consumers.
class HistoryDecoder final {
  public:
    // Purpose: Bind one operation-local decoder without allocating codec storage.
    // Inputs: Stream, admitted index and checkpoint remain alive through traversal.
    // Outputs: Decoder with an empty slab cache and no active prefix context.
    HistoryDecoder(std::istream& input, const HistoryIndex& index, const ProgressCheckpoint& checkpoint)
        : input_(input), index_(index), checkpoint_(checkpoint) {}

    // Purpose: Visit one original and only its necessary earlier references.
    // Inputs: Admitted unit ordinal and synchronous consumer. Outputs: Calls consumer once with verified original
    // bytes.
    void selected(std::uint32_t id, const UnitConsumer& consumer) {
        invoke_archive_checkpoint(checkpoint_);
        const auto& unit = index_.units[id];
        if (unit.kind == HistoryUnitKind::Literal) {
            consumer(id, literal(unit));
            return;
        }
        selected(unit.owner, [&](std::uint32_t, std::span<const std::byte> original) {
            const auto decoded = prefix(unit, original);
            consumer(id, decoded);
        });
    }

    // Purpose: Traverse complete literal slabs once and reuse each verified original for all dependent units.
    // Inputs: Synchronous consumer. Outputs: Calls consumer once for every unit, in bounded physical traversal order.
    void all(const UnitConsumer& consumer) {
        OrdinalLists literals(index_.slabs.size());
        OrdinalLists children(index_.units.size());
        for (std::uint32_t id = 0U; id < index_.units.size(); ++id) {
            invoke_archive_checkpoint(checkpoint_);
            const auto& unit = index_.units[id];
            if (unit.kind == HistoryUnitKind::Prefix) {
                children[unit.owner].push_back(id);
            } else if (unit.decoded_bytes == 0U) {
                consumer(id, {});
            } else {
                literals[unit.owner].push_back(id);
            }
        }
        for (auto& ids : literals) {
            std::ranges::sort(ids, {}, [&](std::uint32_t id) { return index_.units[id].offset; });
            for (const auto id : ids) {
                visit_tree(id, literal(index_.units[id]), children, consumer);
            }
        }
    }

  private:
    // Purpose: Borrow a complete CRC-verified slice from the current decoded slab.
    // Inputs: Admitted literal unit. Outputs: View valid until the next different slab is requested.
    std::span<const std::byte> literal(const HistoryUnit& unit) {
        if (unit.decoded_bytes == 0U) {
            return {};
        }
        invoke_archive_checkpoint(checkpoint_);
        if (slab_id_ != unit.owner) {
            const auto& slab = index_.slabs[unit.owner];
            slab_ = {};
            const auto payload = read_payload(input_, slab.payload_offset, slab.block.encoded_len);
            GpuCodecOptions options;
            options.require_gpu = false;
            options.force_cpu = true;
            options.worker_count = 1U;
            slab_ = decode_owned_chunk(payload, std::span(&slab.block, 1), slab.block.uncompressed_len, options);
            if (slab_.crc32 != slab.crc32) {
                throw ArchiveError("history slab CRC differs");
            }
            slab_id_ = unit.owner;
        }
        const auto bytes = slab_.bytes().subspan(static_cast<std::size_t>(unit.offset), unit.decoded_bytes);
        verify_unit(unit, bytes);
        return bytes;
    }

    // Purpose: Restore an exact dependent unit against its already verified original base.
    // Inputs: Admitted prefix unit and stable borrowed base. Outputs: Complete CRC-verified original.
    std::vector<std::byte> prefix(const HistoryUnit& unit, std::span<const std::byte> base) {
        invoke_archive_checkpoint(checkpoint_);
        if (!decoder_) {
            decoder_.emplace();
        }
        const auto frame = read_payload(input_, unit.offset, unit.stored_bytes);
        auto decoded = decoder_->decode(frame, unit.decoded_bytes, base);
        verify_unit(unit, decoded);
        return decoded;
    }

    // Purpose: Compare an exact reconstructed unit with its original metadata.
    // Inputs: Unit and decoded bytes. Outputs: Returns normally only on matching extent and CRC.
    static void verify_unit(const HistoryUnit& unit, std::span<const std::byte> bytes) {
        if (bytes.size() != unit.decoded_bytes || crc32(bytes) != unit.crc32) {
            throw ArchiveError("history unit CRC differs");
        }
    }

    // Purpose: Deliver a verified original and then its dependent subtree, retaining borrowed parent bytes.
    // Inputs: Unit, stable original, child lists and synchronous consumer. Outputs: Visits depth at most two.
    void visit_tree(std::uint32_t id, std::span<const std::byte> bytes, const OrdinalLists& children,
                    const UnitConsumer& consumer) {
        invoke_archive_checkpoint(checkpoint_);
        consumer(id, bytes);
        for (const auto child : children[id]) {
            const auto decoded = prefix(index_.units[child], bytes);
            visit_tree(child, decoded, children, consumer);
        }
    }

    std::istream& input_;
    const HistoryIndex& index_;
    const ProgressCheckpoint& checkpoint_;
    std::optional<NativePrefixDecoder> decoder_;
    DecodedChunk slab_;
    std::uint32_t slab_id_ = kHistoryNoUnit;
};

// Purpose: Resolve a selected exact file using its normalized, case-sensitive inventory key.
// Inputs: Admitted members, selector and checkpoint. Outputs: Borrowed regular member or ArchiveError.
const HistoryMember& find_member(const HistoryIndex& index, std::string_view selector,
                                 const ProgressCheckpoint& checkpoint) {
    const auto key = normalize_archive_path_key(std::string(selector));
    const auto it = std::ranges::find_if(index.members, [&](const HistoryMember& member) {
        invoke_archive_checkpoint(checkpoint);
        return normalize_archive_path_key(member.path) == key;
    });
    if (it == index.members.end()) {
        throw ArchiveError("archive member not found: " + key);
    }
    if (it->directory()) {
        throw ArchiveError("archive member is a directory: " + key);
    }
    return *it;
}

// Purpose: Publish one previously CRC-verified original to its exact destination.
// Inputs: Member, stable bytes and output context. Outputs: Complete restored file or exception.
void publish_member(const HistoryMember& member, std::span<const std::byte> bytes,
                    const ExtractionDestination& destination) {
    ExtractionFileTransaction publication(destination, member.path);
    std::ofstream output(publication.output_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create temporary history extraction file");
    }
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    output.close();
    if (!output) {
        throw ArchiveError("failed to close temporary history extraction file");
    }
    publication.commit();
}

// Purpose: Restore a file when requested and report original logical member progress.
// Inputs: Verified original member, optional destination, and operation state. Outputs: One completed logical member.
void finish_member(const HistoryMember& member, std::span<const std::byte> bytes,
                   const ExtractionDestination* destination, ProgressState& progress,
                   const ProgressCallback& observer) {
    progress.set_current(member.path);
    publish_progress(progress, observer);
    if (destination) {
        if (member.directory()) {
            create_verified_directories(
                safe_join_archive_path(destination->directory, member.path, ArchivePathEncoding::Utf8));
        } else {
            publish_member(member, bytes, *destination);
        }
    }
    progress.add_bytes(bytes.size());
    progress.finish_entry();
    publish_progress(progress, observer);
}

// Purpose: Materialize or verify every original in a physical traversal without decoding duplicates twice.
// Inputs: Admitted original members, decoder and completion consumer. Outputs: Every directory and member processed
// once.
void read_all(const HistoryIndex& index, HistoryDecoder& decoder,
              const std::function<void(const HistoryMember&, std::span<const std::byte>)>& complete) {
    OrdinalLists members(index.units.size());
    for (std::uint32_t i = 0U; i < index.members.size(); ++i) {
        const auto& member = index.members[i];
        if (member.directory()) {
            complete(member, {});
        } else {
            members[member.unit].push_back(i);
        }
    }
    decoder.all([&](std::uint32_t id, std::span<const std::byte> bytes) {
        for (const auto ordinal : members[id]) {
            complete(index.members[ordinal], bytes);
        }
    });
}

}  // namespace

ArchiveInventory inspect_history(AdmittedHistoryIndex admitted, std::uint64_t archive_bytes,
                                 const ProgressCheckpoint& checkpoint) {
    auto& index = admitted.index;
    ArchiveInventory inventory;
    inventory.archive_bytes = archive_bytes;
    inventory.declared_output_bytes = admitted.summary.original_bytes;
    auto& wire = inventory.flzip.emplace();
    wire.wire_version = kFlitzZipHistoryVersion;
    wire.history = FlzipHistoryInfo{
        .units = static_cast<std::uint32_t>(index.units.size()),
        .slabs = static_cast<std::uint32_t>(index.slabs.size()),
        .prefix_units = admitted.summary.prefix_units,
        .depth_two_units = admitted.summary.depth_two_units,
        .duplicate_members = admitted.summary.duplicate_members,
    };
    std::array<std::uint32_t, 256> methods{};
    for (const auto& slab : index.slabs) {
        ++methods[static_cast<std::uint8_t>(slab.block.kind)];
    }
    for (std::size_t id = 0U; id < methods.size(); ++id) {
        if (methods[id] != 0U) {
            wire.block_methods.push_back({static_cast<std::uint8_t>(id), methods[id]});
        }
    }
    inventory.members.reserve(index.members.size());
    for (auto& member : index.members) {
        invoke_archive_checkpoint(checkpoint);
        const auto bytes = member.directory() ? 0U : index.units[member.unit].decoded_bytes;
        inventory.members.push_back({normalize_archive_path_key(member.path), member.directory(), bytes});
    }
    return inventory;
}

OperationStats read_history(std::istream& input, const AdmittedHistoryIndex& admitted, std::uint64_t archive_bytes,
                            const ExtractOptions& options, const ExtractionDestination* destination,
                            std::optional<std::string_view> member, const ProgressCallback& observer) {
    if (options.gpu_required) {
        throw ArchiveError("history archives require a CPU decoder");
    }
    const auto preparation = destination ? make_borrowed_archive_validation_checkpoint(std::cref(observer))
                                         : make_archive_verification_checkpoint(observer);
    const auto& index = admitted.index;
    const auto* selected = member ? &find_member(index, *member, preparation) : nullptr;
    if (destination) {
        std::vector<ArchiveMaterializationPath> paths;
        if (selected) {
            paths.push_back({.path = selected->path, .encoding = ArchivePathEncoding::Utf8});
        } else {
            paths.reserve(index.members.size());
            for (const auto& entry : index.members) {
                invoke_archive_checkpoint(preparation);
                paths.push_back({.path = entry.path, .encoding = ArchivePathEncoding::Utf8});
            }
        }
        validate_archive_materialization_paths(paths);
    }
    admit_decode_memory(admitted, selected);
    const auto bytes = selected ? index.units[selected->unit].decoded_bytes : admitted.summary.original_bytes;
    const auto entries = selected ? 1U : index.members.size();
    ProgressState progress;
    progress.start(destination ? OperationKind::Extract : OperationKind::Verify, bytes, entries);
    publish_progress(progress, observer);
    const auto checkpoint = make_archive_progress_checkpoint(progress, observer);
    HistoryDecoder decoder(input, index, checkpoint);
    if (destination) {
        create_verified_directories(destination->directory);
    }
    const auto complete = [&](const HistoryMember& entry, std::span<const std::byte> original) {
        finish_member(entry, original, destination, progress, observer);
    };
    if (selected) {
        decoder.selected(selected->unit,
                         [&](std::uint32_t, std::span<const std::byte> original) { complete(*selected, original); });
    } else {
        read_all(index, decoder, complete);
    }
    OperationStats stats;
    stats.input_bytes = archive_bytes;
    stats.output_bytes = bytes;
    stats.entries = entries;
    stats.workers = 1U;
    stats.inflight_chunks = 1U;
    return stats;
}

}  // namespace flitzzip

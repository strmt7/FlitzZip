#pragma once

#include "cli/json_output.hpp"
#include "core/archive_inspection.hpp"
#include "core/result.hpp"

#include <ostream>
#include <string_view>

namespace flitzzip::cli {
namespace detail {

inline std::string_view destination_status_text(DestinationStatus status) {
    switch (status) {
    case DestinationStatus::Available:
        return "available";
    case DestinationStatus::ExistingDirectory:
        return "existing-directory";
    case DestinationStatus::ExistingFile:
        return "existing-file";
    case DestinationStatus::ConflictingType:
        return "conflicting-type";
    case DestinationStatus::BlockedParent:
        return "blocked-parent";
    case DestinationStatus::ReparsePoint:
        return "reparse-point";
    case DestinationStatus::ReplaceExistingFile:
        return "replace-existing-file";
    case DestinationStatus::SourceArchive:
        return "source-archive";
    }
    throw ArchiveError("unknown destination status");
}

inline std::string_view payload_status_text(const ArchiveInventory& inventory) {
    return inventory.checked_member_payloads == 0 ? "unchecked" : "member-checks";
}

inline void write_json_destination(std::ostream& output, const std::optional<ArchiveDestinationPlan>& plan) {
    if (!plan) {
        output << "null";
        return;
    }
    output << R"({"root_status":)";
    write_json_string(output, destination_status_text(plan->root));
    output << R"(,"blocked_members":)";
    write_json_count(output, plan->blocked_members);
    output << R"(,"has_conflicts":)" << (plan->has_conflicts() ? "true" : "false");
    if (plan->replacement_members) {
        output << R"(,"replacement_members":)";
        write_json_count(output, *plan->replacement_members);
    }
    output.put('}');
}

// Purpose: Append FLZIP wire-version and method fields to an inspection object.
// Inputs: `output` is inside an open JSON object. `info` describes the admitted native index.
// Outputs: Writes the declared version and the supplied physical method counts in their existing order.
inline void write_json_flzip_wire_info(std::ostream& output, const FlzipWireInfo& info) {
    output << R"(,"wire_version":)";
    write_json_count(output, info.wire_version);
    output << R"(,"block_methods":[)";
    for (std::size_t i = 0; i < info.block_methods.size(); ++i) {
        if (i != 0U) {
            output.put(',');
        }
        const auto& method = info.block_methods[i];
        output << R"({"id":)";
        write_json_count(output, method.id);
        output << R"(,"blocks":)";
        write_json_count(output, method.blocks);
        output.put('}');
    }
    output.put(']');
    if (info.decoded_index_bytes != 0U) {
        output << R"(,"decoded_index_bytes":)";
        write_json_count(output, info.decoded_index_bytes);
        output << R"(,"stored_index_bytes":)";
        write_json_count(output, info.stored_index_bytes);
        output << R"(,"index_representation":)";
        write_json_string(output, info.compact_index_lanes ? "lanes" : "plain");
    }
    if (info.history) {
        output << R"(,"history_units":)";
        write_json_count(output, info.history->units);
        output << R"(,"history_slabs":)";
        write_json_count(output, info.history->slabs);
        output << R"(,"history_prefix_units":)";
        write_json_count(output, info.history->prefix_units);
        output << R"(,"history_depth_two_units":)";
        write_json_count(output, info.history->depth_two_units);
        output << R"(,"history_duplicate_members":)";
        write_json_count(output, info.history->duplicate_members);
    }
    if (info.packed_members != 0U) {
        output << R"(,"packed_members":)";
        write_json_count(output, info.packed_members);
        output << R"(,"packed_groups":)";
        write_json_count(output, info.packed_groups);
    }
}

// Purpose: Render one admitted inventory member and its optional destination state.
// Inputs: `output` is a borrowed stream. `member` is the item at `index` in the inventory paired with `plan`.
// Outputs: Writes one JSON object. The destination status is null if there is no plan.
inline void write_json_member(std::ostream& output, const ArchiveMemberInfo& member,
                              const std::optional<ArchiveDestinationPlan>& plan, std::size_t index) {
    output << R"({"kind":)" << (member.directory ? R"("directory")" : R"("file")") << R"(,"path":)";
    write_json_string(output, member.path);
    output << R"(,"size":)";
    write_json_count(output, member.size);
    output << R"(,"destination_status":)";
    if (plan) {
        write_json_string(output, destination_status_text(plan->members[index]));
    } else {
        output << "null";
    }
    output << '}';
}

}  // namespace detail

// Purpose: Render a text inventory and optional destination summary.
// Inputs: `output` is a borrowed stream, `inspection` is admitted, and `summary_only` controls the member rows.
// Outputs: Writes a summary line and optional tab-delimited rows in inventory order.
inline void print_inspection_text(std::ostream& output, const ArchiveInspection& inspection,
                                  bool summary_only = false) {
    const auto& [format, inventory, plan, source_sha256] = inspection;
    output << "format=" << archive_format_info(format).key
           << " metadata=validated payload=" << detail::payload_status_text(inventory)
           << " entries=" << inventory.members.size() << " archive_bytes=" << inventory.archive_bytes
           << " declared_output_bytes=" << inventory.declared_output_bytes;
    if (inventory.checked_member_payloads != 0) {
        output << " checked_member_payloads=" << inventory.checked_member_payloads;
    }
    if (inventory.compression_stream_validated) {
        output << " compression_stream=validated";
    }
    if (source_sha256) {
        output << " source_sha256=" << *source_sha256;
    }
    if (plan) {
        output << " destination_root=" << detail::destination_status_text(plan->root)
               << " blocked_members=" << plan->blocked_members;
        if (plan->replacement_members) {
            output << " replacement_members=" << *plan->replacement_members;
        }
    }
    output << '\n';
    if (summary_only) {
        return;
    }
    for (std::size_t i = 0; i < inventory.members.size(); ++i) {
        const auto& member = inventory.members[i];
        output << (member.directory ? "directory" : "file") << '\t' << member.size << '\t' << member.path;
        if (plan) {
            output << '\t' << detail::destination_status_text(plan->members[i]);
        }
        output << '\n';
    }
}

// Purpose: Render an admitted inspection as one UTF-8 JSON document.
// Inputs: `output` is a borrowed stream, `inspection` carries the complete inventory, and `summary_only` controls
// whether to omit the member array.
// Outputs: Writes schema version 1 and retains the complete totals in either view. The caller owns stream flushing.
inline void print_inspection_json(std::ostream& output, const ArchiveInspection& inspection,
                                  bool summary_only = false) {
    const auto& [format, inventory, plan, source_sha256] = inspection;
    output << R"({"schema_version":1,"format":)";
    detail::write_json_string(output, archive_format_info(format).key);
    if (inventory.flzip) {
        detail::write_json_flzip_wire_info(output, *inventory.flzip);
    }
    output << R"(,"metadata":"validated","payload":)";
    detail::write_json_string(output, detail::payload_status_text(inventory));
    output << R"(,"entries":)";
    detail::write_json_count(output, inventory.members.size());
    output << R"(,"archive_bytes":)";
    detail::write_json_count(output, inventory.archive_bytes);
    output << R"(,"declared_output_bytes":)";
    detail::write_json_count(output, inventory.declared_output_bytes);
    output << R"(,"checked_member_payloads":)";
    detail::write_json_count(output, inventory.checked_member_payloads);
    output << R"(,"compression_stream_validated":)" << (inventory.compression_stream_validated ? "true" : "false")
           << R"(,"source_sha256":)";
    if (source_sha256) {
        detail::write_json_string(output, *source_sha256);
    } else {
        output << "null";
    }
    output << R"(,"destination":)";
    detail::write_json_destination(output, plan);
    if (summary_only) {
        output << R"(,"members_omitted":true})" << '\n';
        return;
    }
    output << R"(,"members":[)";
    for (std::size_t i = 0; i < inventory.members.size(); ++i) {
        if (i != 0) {
            output.put(',');
        }
        detail::write_json_member(output, inventory.members[i], plan, i);
    }
    output << "]}\n";
}

}  // namespace flitzzip::cli

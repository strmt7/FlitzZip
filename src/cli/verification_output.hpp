#pragma once

#include "cli/json_output.hpp"
#include "core/archive.hpp"
#include "core/archive_format.hpp"
#include "core/integrity.hpp"

#include <optional>
#include <ostream>

namespace flitzzip::cli {

// Completed readback and optional checks on one pinned source. A matched
// digest implies a source hash, and a completed Defender scan was clean.
struct ArchiveVerificationReport {
    ArchiveFormat format;
    OperationStats stats;
    std::optional<IntegrityResult> source_hash;
    bool expected_digest_checked = false;
    bool defender_scan_completed = false;
};

// Purpose: Report completed readback and optional source checks in JSON.
// Inputs: `output` is a borrowed stream and `report` describes one source after all requested checks succeed.
// Outputs: Writes a newline-terminated schema version 1 object. Unrequested checks retain their null values.
inline void print_verification_json(std::ostream& output, const ArchiveVerificationReport& report) {
    output << R"({"schema_version":1,"format":)";
    detail::write_json_string(output, archive_format_info(report.format).key);
    output << R"(,"readback":"complete","entries":)";
    detail::write_json_count(output, report.stats.entries);
    output << R"(,"archive_bytes":)";
    detail::write_json_count(output, report.stats.input_bytes);
    output << R"(,"decoded_bytes":)";
    detail::write_json_count(output, report.stats.output_bytes);
    output << R"(,"gpu_used":)" << (report.stats.gpu_used ? "true" : "false") << R"(,"source_sha256":)";
    if (report.source_hash) {
        detail::write_json_string(output, report.source_hash->hex_digest);
    } else {
        output << "null";
    }
    output << R"(,"source_sha256_match":)" << (report.expected_digest_checked ? "true" : "null")
           << R"(,"defender_scan":)" << (report.defender_scan_completed ? R"("clean")" : "null") << "}\n";
}

}  // namespace flitzzip::cli

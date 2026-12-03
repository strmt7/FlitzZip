#pragma once

#include "cli/json_output.hpp"
#include "core/archive_format.hpp"
#include "core/archive_operations.hpp"

#include <ostream>
#include <string_view>

namespace flitzzip::cli {

enum class FormatRegistryOutput { Text, Operations, Json };

namespace detail {

inline void write_format_flag(std::ostream& output, std::string_view name, bool enabled, bool json) {
    if (json) {
        output.put(',');
        write_json_string(output, name);
        output.put(':');
    } else {
        output << ' ' << name << '=';
    }
    output << (enabled ? "true" : "false");
}

inline void write_format_extensions(std::ostream& output, std::string_view extensions) {
    output.put('[');
    for (bool first = true; !extensions.empty(); first = false) {
        if (!first) {
            output.put(',');
        }
        const auto delimiter = extensions.find(',');
        write_json_string(output, extensions.substr(0, delimiter));
        if (delimiter == std::string_view::npos) {
            break;
        }
        extensions.remove_prefix(delimiter + 1U);
    }
    output.put(']');
}

inline void write_format_operations(std::ostream& output, const ArchiveFormatInfo& info,
                                    const ArchiveOperationSupport& operations, bool json) {
    const auto tuning = archive_tuning_support(info.format);
    write_format_flag(output, "can_inspect", operations.inspect, json);
    write_format_flag(output, "can_verify", operations.verify, json);
    write_format_flag(output, "can_verify_after_write", operations.verify_after_write, json);
    write_format_flag(output, "accepts_compression_level", tuning.accepts_compression_level, json);
    write_format_flag(output, "extract_name_encoding", operations.extract && info.supports_name_encoding, json);
    write_format_flag(output, "inspect_name_encoding", operations.inspect && info.supports_name_encoding, json);
}

// Keep the build flags shared by both text commands and their JSON views.
inline void write_format_flags(std::ostream& output, const ArchiveFormatInfo& info,
                               const ArchiveOperationSupport& operations, bool json) {
    write_format_flag(output, "can_create", operations.create, json);
    write_format_flag(output, "can_extract", operations.extract, json);
    write_format_flag(output, "gpu_native", info.gpu_native, json);
    write_format_flag(output, "bundled_native", info.bundled_native, json);
}

// Purpose: Share the registry row fields with identification output.
// Inputs: `output` is inside an open JSON object. `info` and `operations` describe the same format.
// Outputs: Writes the format metadata and capability fields. The caller supplies the surrounding object.
inline void write_format_json_fields(std::ostream& output, const ArchiveFormatInfo& info,
                                     const ArchiveOperationSupport& operations) {
    output << R"("format":)";
    write_json_string(output, info.key);
    output << R"(,"display":)";
    write_json_string(output, info.display_name);
    output << R"(,"extensions":)";
    write_format_extensions(output, info.extensions);
    write_format_flags(output, info, operations, true);
    write_format_operations(output, info, operations, true);
}

}  // namespace detail

// Purpose: Report the built-in format catalog without opening files or probing devices.
// Inputs: `output` is a borrowed stream and `style` selects text, extended text, or JSON.
// Outputs: Writes one row per concrete format. JSON wraps the rows in a schema-versioned document.
inline void print_format_registry(std::ostream& output, FormatRegistryOutput style) {
    const bool json = style == FormatRegistryOutput::Json;
    if (json) {
        output << R"({"schema_version":1,"formats":[)";
    }
    bool first = true;
    for (const auto& info : archive_format_registry()) {
        if (info.format == ArchiveFormat::Unknown || info.format == ArchiveFormat::Auto) {
            continue;
        }
        const auto operations = archive_operation_support(info.format);
        if (json) {
            if (!first) {
                output.put(',');
            }
            output.put('{');
            detail::write_format_json_fields(output, info, operations);
            output.put('}');
            first = false;
        } else {
            output << "format=" << info.key << " display=\"" << info.display_name << "\" extensions=\""
                   << info.extensions << '"';
            detail::write_format_flags(output, info, operations, false);
            if (style == FormatRegistryOutput::Operations) {
                detail::write_format_operations(output, info, operations, false);
            }
            output.put('\n');
        }
    }
    if (json) {
        output << "]}\n";
    }
}

// Purpose: Report the format selected by identification.
// Inputs: `output` is a borrowed stream, `info` is the format metadata, and `json` selects the output shape.
// Outputs: Writes one newline-terminated text record or schema-versioned JSON object.
inline void print_identified_format(std::ostream& output, const ArchiveFormatInfo& info, bool json) {
    const auto operations = archive_operation_support(info.format);
    if (json) {
        output << R"({"schema_version":1,)";
        detail::write_format_json_fields(output, info, operations);
        output << "}\n";
    } else {
        output << "format=" << info.key << " display=\"" << info.display_name << '"';
        detail::write_format_flags(output, info, operations, false);
        output.put('\n');
    }
}

}  // namespace flitzzip::cli

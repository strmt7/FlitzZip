#include "flzip_user_root_native_adapter_records.hpp"

#include <algorithm>
#include <bit>
#include <limits>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
constexpr std::uint32_t attr_mask = 0x21b3U;
constexpr std::uint32_t volume_mask = 0x0004008eU;
constexpr std::uint32_t directory_bit = 0x10U;
constexpr std::uint64_t invalid_raw = std::numeric_limits<std::uint64_t>::max();
constexpr auto signed_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

[[nodiscard]] constexpr std::uint32_t byte_at(View b, std::size_t p) noexcept {
    return std::to_integer<std::uint32_t>(b[p]);
}
[[nodiscard]] constexpr std::uint32_t le16(View b, std::size_t p) noexcept {
    return byte_at(b, p) | (byte_at(b, p + 1U) << 8U);
}
[[nodiscard]] constexpr std::uint32_t le32(View b, std::size_t p) noexcept {
    return le16(b, p) | (le16(b, p + 2U) << 16U);
}
[[nodiscard]] constexpr std::uint64_t le64(View b, std::size_t p) noexcept {
    return static_cast<std::uint64_t>(le32(b, p)) | (static_cast<std::uint64_t>(le32(b, p + 4U)) << 32U);
}
[[nodiscard]] constexpr bool contains(View b, std::size_t p, std::size_t n) noexcept {
    return p <= b.size() && n <= b.size() - p;
}
[[nodiscard]] constexpr bool same_utf16(View b, std::size_t p, std::u16string_view text) noexcept {
    if (text.size() > (b.size() - std::min(p, b.size())) / 2U || !contains(b, p, text.size() * 2U))
        return false;
    for (std::size_t i = 0; i < text.size(); ++i)
        if (le16(b, p + i * 2U) != static_cast<std::uint32_t>(text[i]))
            return false;
    return true;
}
[[nodiscard]] constexpr bool good_raw(std::uint64_t raw) noexcept {
    return raw != 0U && raw <= signed_max;
}
[[nodiscard]] constexpr bool valid_id(const Identity& id) noexcept {
    return id.volume != 0U && (id.low != 0U || id.high != 0U);
}
[[nodiscard]] constexpr bool directory(Kind k) noexcept {
    return k == Kind::drive || k == Kind::directory;
}
[[nodiscard]] constexpr bool destination(Access a) noexcept {
    return a == Access::destination_directory || a == Access::source_and_destination;
}
[[nodiscard]] bool valid_device(std::u16string_view name) noexcept {
    constexpr std::u16string_view prefix = u"\\Device\\HarddiskVolume";
    if (!name.starts_with(prefix) || name.size() <= prefix.size() || name.size() > device_units)
        return false;
    const auto suffix = name.substr(prefix.size());
    if (suffix.front() < u'1' || suffix.front() > u'9' || suffix.size() > 10U)
        return false;
    for (const auto c : suffix)
        if (c < u'0' || c > u'9')
            return false;
    return true;
}
template <std::size_t N>
[[nodiscard]] bool append_ascii(std::array<char16_t, N>& text, std::size_t& size, std::string_view input,
                                bool slash) noexcept {
    if (size >= N || input.size() > N - 1U - size)
        return false;
    for (const auto c : input) {
        const auto n = static_cast<unsigned char>(c);
        if (n < 32U || n > 126U)
            return false;
        text[size++] = static_cast<char16_t>(slash && c == '/' ? '\\' : n);
    }
    return true;
}
template <std::size_t N>
[[nodiscard]] bool append_wide(std::array<char16_t, N>& text, std::size_t& size, std::u16string_view input) noexcept {
    if (size >= N || input.size() > N - 1U - size)
        return false;
    for (const auto c : input)
        text[size++] = c;
    return true;
}
[[nodiscard]] bool absolute_shape(std::string_view s) noexcept {
    return s.size() >= 3U && s[0] >= 'A' && s[0] <= 'Z' && s[1] == ':' && s[2] == '\\';
}
[[nodiscard]] bool exact_parent(const Plan& plan, Index i, std::string_view& leaf) noexcept {
    const auto node = plan.node(i);
    if (node.parent == no_node)
        return i == 0U && node.kind == Kind::drive && node.path.size() == 3U && absolute_shape(node.path);
    if (node.parent >= i)
        return false;
    const auto parent = plan.node(node.parent);
    if (!directory(parent.kind))
        return false;
    const bool absolute = i < plan.absolute_count();
    const auto separator = absolute ? '\\' : '/';
    const auto last = node.path.find_last_of(separator);
    if (absolute) {
        if (!absolute_shape(node.path) || last == std::string_view::npos || last < 2U)
            return false;
        const auto expected = node.path.substr(0U, last == 2U ? 3U : last);
        if (parent.path != expected)
            return false;
    } else if (last == std::string_view::npos) {
        if (node.parent != plan.source())
            return false;
    } else if (parent.path != node.path.substr(0U, last)) {
        return false;
    }
    leaf = last == std::string_view::npos ? node.path : node.path.substr(last + 1U);
    return !leaf.empty() && leaf.size() <= raw::max_segment && leaf.find_first_of("\\/") == std::string_view::npos;
}
[[nodiscard]] bool fill_request(OpenRequest& req, std::u16string_view name, std::uint64_t root_raw,
                                std::uint32_t desired) noexcept {
    if (name.empty() || name.size() > raw::max_segment || !append_wide(req.object, req.object_size, name))
        return false;
    req.root_raw = root_raw;
    req.desired_access = desired;
    req.share = 1U;
    req.disposition = 1U;
    req.options = 0x00200020U;
    req.allocation_null = true;
    req.security_null = true;
    req.qos_null = true;
    req.ea_null = true;
    req.unicode_bytes = static_cast<std::uint16_t>(req.object_size * 2U);
    req.unicode_maximum = static_cast<std::uint16_t>(req.unicode_bytes + 2U);
    return true;
}
[[nodiscard]] Outcome refuse() noexcept {
    return Outcome::known_refused;
}

[[nodiscard]] bool overlaps(const void* a, std::size_t an, const void* b, std::size_t bn) noexcept {
    if (an == 0U || bn == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a);
    const auto y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < an : x - y < bn;
}
}  // namespace

DeviceResult decode_device_mapping(View allocation, std::uint32_t count, std::uint32_t drive_type) noexcept {
    if (drive_type != 3U || allocation.size() != dos_mapping_bytes || count < 3U || count > allocation.size() / 2U)
        return {refuse(), {}};
    const auto length = static_cast<std::size_t>(count) - 2U;
    if (length > device_units || le16(allocation, length * 2U) != 0U || le16(allocation, (length + 1U) * 2U) != 0U)
        return {refuse(), {}};
    DeviceMapping value{};
    for (std::size_t i = 0; i < length; ++i) {
        const auto c = le16(allocation, i * 2U);
        if (c == 0U)
            return {refuse(), {}};
        value.text[i] = static_cast<char16_t>(c);
    }
    value.length = length;
    if (!valid_device(value.name()))
        return {refuse(), {}};
    return {Outcome::known_ok, value};
}

NameResult make_names(const Plan& plan, Index i, const DeviceMapping& mapping) noexcept {
    if (!plan.ready() || i >= plan.count() || !valid_device(mapping.name()))
        return {refuse(), {}};
    const auto node = plan.node(i);
    std::string_view leaf;
    if (!exact_parent(plan, i, leaf))
        return {refuse(), {}};
    NamePlan names{};
    if (i < plan.absolute_count()) {
        if (!absolute_shape(node.path) ||
            !append_ascii(names.relative, names.relative_size, node.path.substr(2U), false))
            return {refuse(), {}};
    } else {
        const auto source = plan.node(plan.source()).path;
        if (!absolute_shape(source) || !append_ascii(names.relative, names.relative_size, source.substr(2U), false) ||
            !append_ascii(names.relative, names.relative_size, "\\", false) ||
            !append_ascii(names.relative, names.relative_size, node.path, true))
            return {refuse(), {}};
    }
    if (names.relative_size == 0U || names.relative_size > volume_name_units ||
        !append_wide(names.normalized, names.normalized_size, mapping.name()) ||
        !append_wide(names.normalized, names.normalized_size, names.relative_name()))
        return {refuse(), {}};
    if (node.kind == Kind::drive) {
        if (!append_ascii(names.object, names.object_size, "\\??\\", false) ||
            !append_ascii(names.object, names.object_size, node.path, false))
            return {refuse(), {}};
    } else if (!append_ascii(names.object, names.object_size, leaf, false)) {
        return {refuse(), {}};
    }
    return {Outcome::known_ok, names};
}

NameResult make_archive_names(const ArchivePathPlan& plan, Index i, const DeviceMapping& mapping) noexcept {
    if (!plan.ready() || i >= plan.count() || !valid_device(mapping.name()))
        return {refuse(), {}};
    const auto node = plan.node(i);
    NamePlan names{};
    if (i == plan.archive()) {
        const auto source = plan.node(plan.source()).path;
        if (!absolute_shape(source) || node.parent != plan.source() ||
            !append_ascii(names.relative, names.relative_size, source.substr(2U), false) ||
            !append_ascii(names.relative, names.relative_size, "\\", false) ||
            !append_ascii(names.relative, names.relative_size, node.path, false) ||
            !append_ascii(names.object, names.object_size, node.path, false))
            return {refuse(), {}};
    } else {
        if (!absolute_shape(node.path) ||
            !append_ascii(names.relative, names.relative_size, node.path.substr(2U), false))
            return {refuse(), {}};
        if (i == 0U) {
            if (node.kind != Kind::drive || node.path.size() != 3U || node.parent != no_node ||
                !append_ascii(names.object, names.object_size, "\\??\\", false) ||
                !append_ascii(names.object, names.object_size, node.path, false))
                return {refuse(), {}};
        } else {
            const auto last = node.path.find_last_of('\\');
            if (node.parent != i - 1U || last == std::string_view::npos || last < 2U ||
                plan.node(node.parent).path != node.path.substr(0U, last == 2U ? 3U : last) ||
                !append_ascii(names.object, names.object_size, node.path.substr(last + 1U), false))
                return {refuse(), {}};
        }
    }
    if (names.relative_size == 0U || names.relative_size > volume_name_units ||
        !append_wide(names.normalized, names.normalized_size, mapping.name()) ||
        !append_wide(names.normalized, names.normalized_size, names.relative_name()))
        return {refuse(), {}};
    return {Outcome::known_ok, names};
}

RequestResult make_archive_request(const ArchivePathPlan& plan, Index i, std::uint64_t parent_raw,
                                   const DeviceMapping& mapping) noexcept {
    if (!plan.ready() || i >= plan.count() || (i == 0U ? parent_raw != 0U : !good_raw(parent_raw)))
        return {refuse(), {}};
    const auto names = make_archive_names(plan, i, mapping);
    if (names.outcome != Outcome::known_ok)
        return {names.outcome, {}};
    const auto node = plan.node(i);
    OpenRequest req{};
    if (!fill_request(req, names.names.object_name(), parent_raw, directory(node.kind) ? 0x001000a1U : 0x00100081U))
        return {refuse(), {}};
    return {Outcome::known_ok, req};
}

RequestResult make_node_request(const Plan& plan, Index i, std::uint64_t parent_raw,
                                const DeviceMapping& mapping) noexcept {
    if (!plan.ready() || i >= plan.count())
        return {refuse(), {}};
    const auto node = plan.node(i);
    if ((node.kind == Kind::drive && parent_raw != 0U) || (node.kind != Kind::drive && !good_raw(parent_raw)))
        return {refuse(), {}};
    const auto names = make_names(plan, i, mapping);
    if (names.outcome != Outcome::known_ok)
        return {names.outcome, {}};
    std::uint32_t desired = directory(node.kind) ? 0x001000a1U : 0x00100081U;
    if (destination(node.access))
        desired |= 0x00020000U;
    OpenRequest req{};
    if (!fill_request(req, names.names.object_name(), parent_raw, desired))
        return {refuse(), {}};
    return {Outcome::known_ok, req};
}

RequestResult make_probe_request(const Plan& plan, Probe role, std::uint64_t destination_raw) noexcept {
    if (!plan.ready() || !good_raw(destination_raw) || (role != Probe::final && role != Probe::staging))
        return {refuse(), {}};
    const auto leaf = role == Probe::final ? plan.final_leaf() : plan.staging_leaf();
    if (leaf.empty() || leaf.size() > raw::max_segment || leaf.find_first_of("\\/") != std::string_view::npos)
        return {refuse(), {}};
    std::array<char16_t, object_name_units> text{};
    std::size_t count = 0U;
    OpenRequest req{};
    if (!append_ascii(text, count, leaf, false) ||
        !fill_request(req, std::u16string_view(text.data(), count), destination_raw, 0x00100080U))
        return {refuse(), {}};
    return {Outcome::known_ok, req};
}

records::OpenShape recognize_native_open(records::OpenReceipt receipt) noexcept {
    const auto shape = records::recognize_open(receipt);
    if (shape == records::OpenShape::held && !good_raw(receipt.raw))
        return records::OpenShape::unknown;
    return shape;
}

Outcome recognize_query(BoolResult result, QueryKind kind) noexcept {
    if (kind != QueryKind::ordinary && kind != QueryKind::directory_stream && kind != QueryKind::regular_stream)
        return Outcome::unknown;
    if (result.value == 1)
        return Outcome::known_ok;
    if (result.value != 0)
        return Outcome::unknown;
    if (result.error == 38U && kind == QueryKind::directory_stream)
        return Outcome::known_ok;
    if (result.error == 38U && kind == QueryKind::regular_stream)
        return refuse();
    switch (result.error) {
    case 5U:
    case 50U:
    case 87U:
    case 122U:
    case 234U:
        return refuse();
    default:
        return Outcome::unknown;
    }
}

Outcome recognize_file_type(std::uint32_t type) noexcept {
    return type == 1U ? Outcome::known_ok : type == 2U || type == 3U ? refuse() : Outcome::unknown;
}

namespace {
[[nodiscard]] Observation decode_mark_impl(const MarkInput& in, const NodeWire& w, bool archive_metadata) noexcept {
    if ((in.kind != Kind::drive && in.kind != Kind::directory && in.kind != Kind::regular) ||
        (in.kind == Kind::drive && in.access != Access::ancestor) ||
        (in.kind == Kind::regular && in.access != Access::source_file) ||
        (in.kind == Kind::directory && in.access != Access::ancestor && in.access != Access::source_directory &&
         in.access != Access::destination_directory && in.access != Access::source_and_destination) ||
        !in.source_hold || in.relative_name.empty() || in.relative_name.size() > volume_name_units ||
        in.normalized_name.empty() || in.normalized_name.size() >= final_name_units ||
        (in.kind == Kind::drive ? in.parent != Identity{} : !valid_id(in.parent)) ||
        (destination(in.access) && !directory(in.kind)))
        return {refuse(), {}};
    const auto ft = recognize_file_type(w.file_type);
    if (ft != Outcome::known_ok)
        return {ft, {}};
    for (const auto* field : {&w.id, &w.attr, &w.basic, &w.standard, &w.filename, &w.fs_name}) {
        const auto result = recognize_query(field->result, QueryKind::ordinary);
        if (result != Outcome::known_ok)
            return {result, {}};
    }
    if (w.id.bytes.size() != 24U || w.attr.bytes.size() != 8U || w.basic.bytes.size() != 40U ||
        w.standard.bytes.size() != 24U || w.filename.bytes.size() != file_name_bytes ||
        w.fs_name.bytes.size() != volume_fs_bytes)
        return {refuse(), {}};

    Mark out{};
    out.kind = in.kind;
    out.parent = in.parent;
    out.identity = {le64(w.id.bytes, 0U), le64(w.id.bytes, 8U), le64(w.id.bytes, 16U)};
    if (!valid_id(out.identity) || (in.volume != 0U && out.identity.volume != in.volume) ||
        (in.kind != Kind::drive && (out.identity.volume != in.parent.volume || out.identity == in.parent)))
        return {refuse(), {}};
    const auto attrs = le32(w.attr.bytes, 0U);
    if (le32(w.attr.bytes, 4U) != 0U || (attrs & ~attr_mask) != 0U ||
        ((attrs & directory_bit) != 0U) != directory(in.kind) || le32(w.basic.bytes, 32U) != attrs)
        return {refuse(), {}};
    const auto created = le64(w.basic.bytes, 0U);
    const auto written = le64(w.basic.bytes, 16U);
    const auto changed = le64(w.basic.bytes, 24U);
    if (created > signed_max || written > signed_max || changed > signed_max)
        return {refuse(), {}};
    if (le64(w.standard.bytes, 0U) > signed_max)
        return {refuse(), {}};
    const auto extent = le64(w.standard.bytes, 8U);
    const auto links = le32(w.standard.bytes, 16U);
    const auto pending = byte_at(w.standard.bytes, 20U);
    const auto dir = byte_at(w.standard.bytes, 21U);
    if (extent > signed_max || links == 0U || pending != 0U || dir > 1U || (dir == 1U) != directory(in.kind) ||
        (directory(in.kind) ? extent != 0U : (!archive_metadata && extent > raw::max_member) || links != 1U))
        return {refuse(), {}};
    const auto name_length = static_cast<std::size_t>(le32(w.filename.bytes, 0U));
    if (name_length != in.relative_name.size() * 2U || !same_utf16(w.filename.bytes, 4U, in.relative_name) ||
        w.normalized_name.size() != final_name_units * 2U || w.normalized_count == 0U ||
        w.normalized_count >= final_name_units || w.normalized_count != in.normalized_name.size() ||
        !same_utf16(w.normalized_name, 0U, in.normalized_name) ||
        le16(w.normalized_name, static_cast<std::size_t>(w.normalized_count) * 2U) != 0U)
        return {refuse(), {}};
    if (!same_utf16(w.fs_name.bytes, 0U, u"NTFS") || le16(w.fs_name.bytes, 8U) != 0U ||
        w.max_component < raw::max_segment || (w.volume_flags & volume_mask) != volume_mask)
        return {refuse(), {}};

    const auto stream_kind = directory(in.kind) ? QueryKind::directory_stream : QueryKind::regular_stream;
    const auto stream_result = recognize_query(w.stream.result, stream_kind);
    if (stream_result != Outcome::known_ok)
        return {stream_result, {}};
    out.streams = archive_metadata ? records::observe_archive_stream_metadata(
                                         w.stream.result.value == 1, w.stream.result.error, extent, w.stream.bytes)
                                   : records::recognize_stream(in.kind, w.stream.result.value == 1,
                                                               w.stream.result.error, extent, w.stream.bytes);
    const auto expected_stream = directory(in.kind) ? StreamShape::closed_none : StreamShape::closed_unnamed;
    if (out.streams != expected_stream)
        return {refuse(), {}};
    if (directory(in.kind)) {
        const auto case_result = recognize_query(w.case_sensitive.result, QueryKind::ordinary);
        if (case_result != Outcome::known_ok)
            return {case_result, {}};
        if (w.case_sensitive.bytes.size() != 4U || le32(w.case_sensitive.bytes, 0U) != 0U)
            return {refuse(), {}};
        out.case_insensitive = true;
    } else if (!w.case_sensitive.bytes.empty()) {
        return {refuse(), {}};
    }
    if (destination(in.access)) {
        const auto acl_result = recognize_query(w.acl.result, QueryKind::ordinary);
        if (acl_result != Outcome::known_ok)
            return {acl_result, {}};
        if (w.acl_extent != w.acl.bytes.size() || w.acl_extent > records::descriptor_max_bytes ||
            records::recognize_destination_acl(w.acl.bytes, in.current_sid) != records::AclShape::static_private)
            return {refuse(), {}};
        out.private_destination_acl = true;
    } else if (w.acl_extent != 0U || !w.acl.bytes.empty()) {
        return {refuse(), {}};
    }

    out.created = static_cast<std::int64_t>(created);
    out.written = static_cast<std::int64_t>(written);
    out.changed = static_cast<std::int64_t>(changed);
    out.attributes = attrs;
    out.links = links;
    out.extent = extent;
    out.stream_extent = extent;
    out.local_ntfs = true;
    out.exact_name = true;
    out.ordinary = true;
    out.no_reparse = true;
    out.deny_write_delete = true;
    return {Outcome::known_ok, out};
}

}  // namespace

Observation decode_mark(const MarkInput& in, const NodeWire& w) noexcept {
    return decode_mark_impl(in, w, false);
}

ArchiveMarkObservation decode_archive_mark(const MarkInput& in, const NodeWire& w) noexcept {
    if (in.kind != Kind::regular || in.access != Access::source_file)
        return {refuse(), {}, false};
    const auto value = decode_mark_impl(in, w, true);
    if (value.outcome != Outcome::known_ok)
        return {value.outcome, {}, false};
    if (value.mark.extent > raw::max_complete)
        return {refuse(), {}, true};
    return {Outcome::known_ok, value.mark, false};
}

TokenResult decode_token(View user, std::uint64_t base_address, std::uint32_t returned_length, View statistics,
                         std::uint32_t statistics_length) noexcept {
    if (user.size() != token_user_bytes || returned_length < 16U || returned_length > user.size() ||
        statistics.size() != token_stats_bytes || statistics_length != token_stats_bytes || base_address == 0U ||
        (base_address & 3U) != 0U || user.size() > invalid_raw - base_address)
        return {refuse(), {}};
    const auto address = le64(user, 0U);
    if (address < base_address || address - base_address < 16U || address - base_address > returned_length ||
        (address & 3U) != 0U)
        return {refuse(), {}};
    const auto offset = static_cast<std::size_t>(address - base_address);
    const auto returned = user.first(static_cast<std::size_t>(returned_length));
    if (!contains(returned, offset, 8U) || byte_at(returned, offset) != 1U)
        return {refuse(), {}};
    const auto count = static_cast<std::size_t>(byte_at(returned, offset + 1U));
    if (count > 15U)
        return {refuse(), {}};
    const auto sid_extent = 8U + count * 4U;
    if (sid_extent > sid_bytes || !contains(returned, offset, sid_extent) || offset + sid_extent != returned.size() ||
        le32(statistics, 24U) != 1U)
        return {refuse(), {}};
    TokenIdentity out{};
    out.sid.length = sid_extent;
    for (std::size_t i = 0; i < sid_extent; ++i)
        out.sid.bytes[i] = returned[offset + i];
    out.token = le64(statistics, 0U);
    out.authentication = le64(statistics, 8U);
    out.modified = le64(statistics, 48U);
    return {Outcome::known_ok, out};
}

ThreadTokenShape recognize_thread_token(BoolResult result, std::uint64_t raw) noexcept {
    if (result.value == 0 && result.error == 1008U && raw == 0U)
        return ThreadTokenShape::absent;
    if (result.value == 1 && good_raw(raw))
        return ThreadTokenShape::held_refuse;
    return ThreadTokenShape::unknown;
}
Outcome recognize_process_token(BoolResult result, std::uint64_t raw) noexcept {
    return result.value == 1 && good_raw(raw) ? Outcome::known_ok : Outcome::unknown;
}
Outcome recognize_close(BoolResult result) noexcept {
    return result.value == 1 ? Outcome::known_ok : Outcome::unknown;
}
Outcome admit_read(std::uint64_t expected, std::uint64_t actual, std::size_t request) noexcept {
    return expected <= raw::max_member && expected == actual && request > 0U && request <= scratch_bytes
               ? Outcome::known_ok
               : refuse();
}
namespace {
[[nodiscard]] Read recognize_admitted_read(const ReadInput& input) noexcept {
    if (input.result.value == 0) {
        if (input.count == 0U && (input.result.error == 5U || input.result.error == 38U))
            return {refuse(), 0U};
        return {Outcome::unknown, 0U};
    }
    if (input.result.value != 1 || input.count > input.request ||
        input.actual_after != input.expected_cursor + input.count)
        return {Outcome::unknown, 0U};
    if (input.count != (input.eof ? 0U : input.request))
        return {refuse(), 0U};
    return {Outcome::known_ok, input.count};
}

}  // namespace

Read recognize_read(const ReadInput& input) noexcept {
    if (admit_read(input.expected_cursor, input.actual_before, input.request) != Outcome::known_ok)
        return {refuse(), 0U};
    return recognize_admitted_read(input);
}

Outcome admit_archive_read(std::uint64_t expected, std::uint64_t actual, std::size_t request, bool eof) noexcept {
    return expected <= raw::max_complete && expected == actual && request > 0U && request <= scratch_bytes &&
                   (eof ? request == 1U : request <= raw::max_complete - expected)
               ? Outcome::known_ok
               : refuse();
}

Read recognize_archive_read(const ReadInput& input) noexcept {
    if (admit_archive_read(input.expected_cursor, input.actual_before, input.request, input.eof) != Outcome::known_ok)
        return {refuse(), 0U};
    return recognize_admitted_read(input);
}

// Original streaming implementation of the public SHA-256 recurrence,
// FIPS 180-4. This is a fixed integrity witness, not authentication.
void StreamHash::block(std::span<const Byte, 64U> bytes) noexcept {
    constexpr std::array<std::uint32_t, 64U> k{
        0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
        0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
        0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
        0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
        0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
        0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
        0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
        0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};
    std::array<std::uint32_t, 64U> schedule{};
    for (std::size_t i = 0U; i < 16U; ++i) {
        const auto at = i * 4U;
        schedule[i] = (byte_at(bytes, at) << 24U) | (byte_at(bytes, at + 1U) << 16U) | (byte_at(bytes, at + 2U) << 8U) |
                      byte_at(bytes, at + 3U);
    }
    for (std::size_t i = 16U; i < schedule.size(); ++i) {
        const auto a = schedule[i - 15U];
        const auto b = schedule[i - 2U];
        const auto small0 = std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3U);
        const auto small1 = std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10U);
        schedule[i] = schedule[i - 16U] + small0 + schedule[i - 7U] + small1;
    }
    auto a = words_[0], b = words_[1], c = words_[2], d = words_[3];
    auto e = words_[4], f = words_[5], g = words_[6], h = words_[7];
    for (std::size_t i = 0; i < schedule.size(); ++i) {
        const auto big1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const auto choose = (e & f) ^ (~e & g);
        const auto t1 = h + big1 + choose + k[i] + schedule[i];
        const auto big0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const auto majority = (a & b) ^ (a & c) ^ (b & c);
        const auto t2 = big0 + majority;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    words_[0] += a;
    words_[1] += b;
    words_[2] += c;
    words_[3] += d;
    words_[4] += e;
    words_[5] += f;
    words_[6] += g;
    words_[7] += h;
    ++blocks_;
}

bool StreamHash::begin(std::size_t extent) noexcept {
    return extent <= raw::max_member && start(extent);
}
bool StreamHash::begin_complete_archive(std::size_t extent) noexcept {
    return extent <= raw::max_complete && start(extent);
}
bool StreamHash::start(std::size_t extent) noexcept {
    if (life_ != HashLife::empty && life_ != HashLife::retired)
        return false;
    words_ = {0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU, 0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U};
    pending_.fill(Byte{});
    expected_ = extent;
    count_ = 0U;
    used_ = 0U;
    blocks_ = 0U;
    life_ = HashLife::active;
    return true;
}
bool StreamHash::update(View bytes) noexcept {
    if (life_ != HashLife::active || bytes.empty() || bytes.size() > scratch_bytes || count_ > expected_ ||
        bytes.size() > expected_ - count_ || overlaps(bytes.data(), bytes.size(), this, sizeof(*this)))
        return false;
    for (const Byte b : bytes) {
        pending_[used_++] = b;
        if (used_ == pending_.size()) {
            block(std::span<const Byte, 64U>(pending_));
            used_ = 0U;
        }
    }
    count_ += bytes.size();
    return true;
}
HashValue StreamHash::finish(bool known_eof) noexcept {
    if (life_ != HashLife::active || !known_eof || count_ != expected_)
        return {refuse(), {}};
    const auto occupied = used_;
    pending_[used_++] = Byte{0x80};
    for (std::size_t i = used_; i < pending_.size(); ++i)
        pending_[i] = Byte{};
    if (occupied > 55U) {
        block(std::span<const Byte, 64U>(pending_));
        pending_.fill(Byte{});
    }
    const auto bits = static_cast<std::uint64_t>(count_) * 8U;
    for (std::size_t i = 0U; i < 8U; ++i)
        pending_[63U - i] = static_cast<Byte>((bits >> static_cast<unsigned>(i * 8U)) & 255U);
    block(std::span<const Byte, 64U>(pending_));
    Digest digest{};
    for (std::size_t i = 0U; i < words_.size(); ++i)
        for (std::size_t j = 0U; j < 4U; ++j)
            digest[i * 4U + j] = static_cast<Byte>((words_[i] >> static_cast<unsigned>(24U - j * 8U)) & 255U);
    life_ = HashLife::finished;
    return {Outcome::known_ok, digest};
}
bool StreamHash::retire() noexcept {
    if (life_ != HashLife::active && life_ != HashLife::finished)
        return false;
    words_.fill(0U);
    pending_.fill(Byte{});
    expected_ = 0U;
    count_ = 0U;
    used_ = 0U;
    blocks_ = 0U;
    life_ = HashLife::retired;
    return true;
}

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

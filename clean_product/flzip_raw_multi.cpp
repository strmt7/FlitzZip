#include "flzip_raw_multi.hpp"

#include <algorithm>
#include <functional>
#include <new>
#include <stdexcept>
#include <utility>

namespace flitzzip::clean_raw_v1_multi {
namespace {
constexpr std::size_t minimum_complete = 72U;
static_assert(max_index == 18764U && max_complete == 1067364U);

constexpr bool alnum(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
constexpr char fold(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
bool folded_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i) {
        if (fold(a[i]) != fold(b[i]))
            return false;
    }
    return true;
}
bool reserved(std::string_view segment) noexcept {
    const auto base = segment.substr(0U, segment.find('.'));
    if (folded_equal(base, "con") || folded_equal(base, "prn") || folded_equal(base, "aux") ||
        folded_equal(base, "nul"))
        return true;
    return base.size() == 4U && base[3] >= '1' && base[3] <= '9' &&
           (folded_equal(base.substr(0U, 3U), "com") || folded_equal(base.substr(0U, 3U), "lpt"));
}
bool safe_path(std::string_view path) noexcept {
    if (path.empty() || path.size() > max_path)
        return false;
    std::size_t at = 0U, segments = 0U;
    while (at < path.size()) {
        const auto slash = path.find('/', at);
        const auto end = slash == std::string_view::npos ? path.size() : slash;
        const auto part = path.substr(at, end - at);
        if (++segments > max_segments || part.empty() || part.size() > max_segment || !alnum(part.front()) ||
            part.back() == '.' || reserved(part))
            return false;
        for (const char c : part) {
            if (!alnum(c) && c != '_' && c != '-' && c != '.')
                return false;
        }
        if (end == path.size())
            return true;
        at = end + 1U;
        if (at == path.size())
            return false;
    }
    return false;
}
bool conflicts(std::string_view a, std::string_view b) noexcept {
    const auto common = std::min(a.size(), b.size());
    for (std::size_t i = 0U; i < common; ++i) {
        if (fold(a[i]) != fold(b[i]))
            return false;
    }
    if (a.size() == b.size())
        return true;
    return a.size() < b.size() ? b[common] == '/' : a[common] == '/';
}
std::uint32_t crc32(View input) noexcept {
    std::uint32_t x = 0xffffffffU;
    for (const auto b : input) {
        x ^= std::to_integer<std::uint32_t>(b);
        for (unsigned i = 0U; i < 8U; ++i) {
            const bool low = (x & 1U) != 0U;
            x >>= 1U;
            if (low)
                x ^= 0xedb88320U;
        }
    }
    return x ^ 0xffffffffU;
}

struct Reader {
    View bytes;
    std::size_t pos{};
    bool take(std::size_t n, View& result) noexcept {
        if (pos > bytes.size() || n > bytes.size() - pos)
            return false;
        result = bytes.subspan(pos, n);
        pos += n;
        return true;
    }
    bool integer(std::size_t width, std::uint64_t& value) noexcept {
        View field;
        if (width > 8U || !take(width, field))
            return false;
        value = 0U;
        for (std::size_t i = 0U; i < width; ++i) {
            value |= std::to_integer<std::uint64_t>(field[i]) << (8U * i);
        }
        return true;
    }
    bool magic(std::string_view expected) noexcept {
        View field;
        if (!take(expected.size(), field))
            return false;
        for (std::size_t i = 0U; i < field.size(); ++i) {
            if (std::to_integer<unsigned char>(field[i]) != static_cast<unsigned char>(expected[i]))
                return false;
        }
        return true;
    }
};
struct Writer {
    Output bytes;
    std::size_t pos{};
    bool integer(std::size_t width, std::uint64_t value) noexcept {
        if (width > 8U || pos > bytes.size() || width > bytes.size() - pos)
            return false;
        for (std::size_t i = 0U; i < width; ++i) {
            bytes[pos + i] = static_cast<Byte>(value & 255U);
            value >>= 8U;
        }
        pos += width;
        return value == 0U;
    }
    bool text(std::string_view s) noexcept {
        if (pos > bytes.size() || s.size() > bytes.size() - pos)
            return false;
        for (const char c : s)
            bytes[pos++] = static_cast<Byte>(static_cast<unsigned char>(c));
        return true;
    }
};
struct Shape {
    std::array<std::size_t, max_members> order{};
    std::size_t logical{};
    std::size_t index{12U};
};
Status input_shape(std::span<const InputMember> input, Shape& shape) noexcept {
    if (input.empty() || input.size() > max_members)
        return Status::count;
    for (std::size_t i = 0U; i < input.size(); ++i) {
        const auto& member = input[i];
        if (!safe_path(member.path))
            return Status::path;
        if (member.bytes.size() > max_member || member.bytes.size() > max_logical - shape.logical)
            return Status::extent;
        shape.logical += member.bytes.size();
        const auto record = 35U + member.path.size() + (member.bytes.empty() ? 0U : 18U);
        if (record > max_index - shape.index)
            return Status::extent;
        shape.index += record;
        for (std::size_t j = 0U; j < i; ++j) {
            if (conflicts(input[j].path, member.path))
                return Status::conflict;
        }
        std::size_t at = i;
        while (at != 0U && member.path < input[shape.order[at - 1U]].path) {
            shape.order[at] = shape.order[at - 1U];
            --at;
        }
        shape.order[at] = i;
    }
    return Status::ok;
}
bool write_entry(Writer& index, std::string_view path, std::size_t offset, View payload) noexcept {
    const auto n = payload.size();
    if (!index.integer(2U, path.size()) || !index.text(path) || !index.integer(1U, 0U) || !index.integer(8U, n) ||
        !index.integer(8U, offset) || !index.integer(8U, n) || !index.integer(4U, crc32(payload)) ||
        !index.integer(4U, n == 0U ? 0U : 1U))
        return false;
    if (n == 0U)
        return true;
    return index.integer(1U, 0U) && index.integer(1U, 0U) && index.integer(4U, n) && index.integer(8U, 0U) &&
           index.integer(4U, n);
}
Status read_record(Reader& index, Record& record, std::size_t logical, std::size_t& cursor) noexcept {
    std::uint64_t name_size{};
    if (!index.integer(2U, name_size) || name_size == 0U || name_size > max_path)
        return Status::path;
    View path;
    if (!index.take(static_cast<std::size_t>(name_size), path))
        return Status::framing;
    record.path_size = path.size();
    for (std::size_t i = 0U; i < path.size(); ++i) {
        const auto c = std::to_integer<unsigned char>(path[i]);
        if (c > 127U)
            return Status::path;
        record.path[i] = static_cast<char>(c);
    }
    if (!safe_path(record.name()))
        return Status::path;
    std::uint64_t flag{}, decoded{}, offset{}, stored{}, checksum{}, blocks{};
    if (!index.integer(1U, flag) || !index.integer(8U, decoded) || !index.integer(8U, offset) ||
        !index.integer(8U, stored) || !index.integer(4U, checksum) || !index.integer(4U, blocks))
        return Status::framing;
    if (flag != 0U)
        return Status::entry;
    if (decoded > max_member || stored != decoded || offset != cursor || cursor > logical || decoded > logical - cursor)
        return Status::extent;
    if (blocks != (decoded == 0U ? 0U : 1U))
        return Status::block;
    if (decoded != 0U) {
        std::uint64_t kind{}, fill{}, n{}, relative{}, encoded{};
        if (!index.integer(1U, kind) || !index.integer(1U, fill) || !index.integer(4U, n) ||
            !index.integer(8U, relative) || !index.integer(4U, encoded))
            return Status::framing;
        if (kind != 0U || fill != 0U || n != decoded || relative != 0U || encoded != decoded)
            return Status::block;
    }
    record.offset = cursor;
    record.size = static_cast<std::size_t>(decoded);
    record.crc = static_cast<std::uint32_t>(checksum);
    cursor += record.size;
    return Status::ok;
}
bool overlap(View a, View b) noexcept {
    if (a.empty() || b.empty())
        return false;
    const std::less<const Byte*> less{};
    return less(a.data(), b.data() + b.size()) && less(b.data(), a.data() + a.size());
}
bool correct_crc(View archive, const Record& entry) noexcept {
    return crc32(archive.subspan(entry.offset, entry.size)) == entry.crc;
}
}  // namespace

PackResult pack(std::span<const InputMember> input) noexcept {
    Shape shape;
    if (const auto status = input_shape(input, shape); status != Status::ok)
        return {status, {}};
    if (shape.logical > max_logical || shape.index > max_index)
        return {Status::extent, {}};
    const auto complete = shape.logical + shape.index + footer_bytes;
    try {
        std::vector<Byte> archive(complete);
        if (archive.capacity() > max_complete)
            return {Status::allocation, {}};
        Output all(archive);
        Writer index{all.subspan(shape.logical, shape.index)};
        if (!index.text("SUZP") || !index.integer(4U, 1U) || !index.integer(4U, input.size()))
            return {Status::framing, {}};
        std::size_t cursor = 0U;
        for (std::size_t i = 0U; i < input.size(); ++i) {
            const auto& member = input[shape.order[i]];
            const auto payload = all.subspan(cursor, member.bytes.size());
            if (!payload.empty())
                std::copy(member.bytes.begin(), member.bytes.end(), payload.begin());
            if (!write_entry(index, member.path, cursor, View(payload)))
                return {Status::framing, {}};
            cursor += member.bytes.size();
        }
        Writer footer{all.last(footer_bytes)};
        if (cursor != shape.logical || index.pos != shape.index || !footer.text("SUZF") || !footer.integer(4U, 1U) ||
            !footer.integer(8U, shape.logical) || !footer.integer(8U, shape.index) || footer.pos != footer_bytes)
            return {Status::framing, {}};
        return {Status::ok, std::move(archive)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation, {}};
    } catch (const std::length_error&) {
        return {Status::allocation, {}};
    }
}

MetadataResult inspect_metadata(View archive) noexcept {
    if (archive.size() < minimum_complete || archive.size() > max_complete)
        return {Status::framing, {}};
    Reader footer{archive.last(footer_bytes)};
    std::uint64_t version{}, offset{}, extent{};
    if (!footer.magic("SUZF") || !footer.integer(4U, version) || !footer.integer(8U, offset) ||
        !footer.integer(8U, extent) || footer.pos != footer_bytes)
        return {Status::framing, {}};
    if (version != 1U)
        return {Status::version, {}};
    const auto before_footer = archive.size() - footer_bytes;
    if (offset > max_logical || offset > before_footer || extent < 12U || extent > max_index ||
        extent != before_footer - offset)
        return {Status::extent, {}};
    Manifest manifest;
    manifest.logical = static_cast<std::size_t>(offset);
    manifest.index_bytes = static_cast<std::size_t>(extent);
    Reader index{archive.subspan(manifest.logical, manifest.index_bytes)};
    std::uint64_t index_version{}, count{};
    if (!index.magic("SUZP") || !index.integer(4U, index_version) || !index.integer(4U, count))
        return {Status::framing, {}};
    if (index_version != 1U)
        return {Status::version, {}};
    if (count == 0U || count > max_members || count > (index.bytes.size() - index.pos) / 36U)
        return {Status::count, {}};
    manifest.count = static_cast<std::size_t>(count);
    std::size_t cursor = 0U;
    for (std::size_t i = 0U; i < manifest.count; ++i) {
        auto& current = manifest.entries[i];
        if (const auto status = read_record(index, current, manifest.logical, cursor); status != Status::ok)
            return {status, {}};
        if (i != 0U && !(manifest.entries[i - 1U].name() < current.name()))
            return {Status::order, {}};
        for (std::size_t j = 0U; j < i; ++j) {
            if (conflicts(manifest.entries[j].name(), current.name()))
                return {Status::conflict, {}};
        }
    }
    if (index.pos != manifest.index_bytes || cursor != manifest.logical)
        return {Status::framing, {}};
    return {Status::ok, manifest};
}

Status verify_all(View archive) noexcept {
    const auto result = inspect_metadata(archive);
    if (result.status != Status::ok)
        return result.status;
    for (std::size_t i = 0U; i < result.manifest.count; ++i) {
        if (!correct_crc(archive, result.manifest.entries[i]))
            return Status::crc;
    }
    return Status::ok;
}

Status restore_member(View archive, std::string_view expected_path, std::size_t expected_size, Output output) noexcept {
    const auto result = inspect_metadata(archive);
    if (result.status != Status::ok)
        return result.status;
    if (expected_size != output.size() || expected_size > max_member)
        return Status::extent;
    for (std::size_t i = 0U; i < result.manifest.count; ++i) {
        const auto& entry = result.manifest.entries[i];
        if (entry.name() != expected_path)
            continue;
        if (entry.size != expected_size)
            return Status::extent;
        if (overlap(archive, View(output)))
            return Status::overlap;
        if (!correct_crc(archive, entry))
            return Status::crc;
        const auto source = archive.subspan(entry.offset, entry.size);
        if (!source.empty())
            std::copy(source.begin(), source.end(), output.begin());
        return Status::ok;
    }
    return Status::roster;
}

Status restore_all(View archive, std::span<const OutputMember> outputs) noexcept {
    const auto result = inspect_metadata(archive);
    if (result.status != Status::ok)
        return result.status;
    if (outputs.size() != result.manifest.count)
        return Status::roster;
    std::array<View, max_members> source{};
    std::array<Output, max_members> target{};
    for (std::size_t i = 0U; i < outputs.size(); ++i) {
        const auto& entry = result.manifest.entries[i];
        const auto& out = outputs[i];
        if (out.path != entry.name())
            return Status::roster;
        if (out.expected_size != entry.size || out.bytes.size() != entry.size)
            return Status::extent;
        if (overlap(archive, View(out.bytes)))
            return Status::overlap;
        for (std::size_t j = 0U; j < i; ++j) {
            if (overlap(View(target[j]), View(out.bytes)))
                return Status::overlap;
        }
        if (!correct_crc(archive, entry))
            return Status::crc;
        source[i] = archive.subspan(entry.offset, entry.size);
        target[i] = out.bytes;
    }
    // Only completed bounded byte transfers remain. Do not read caller
    // names or output metadata after the first write.
    for (std::size_t i = 0U; i < result.manifest.count; ++i) {
        if (!source[i].empty())
            std::copy(source[i].begin(), source[i].end(), target[i].begin());
    }
    return Status::ok;
}
}  // namespace flitzzip::clean_raw_v1_multi

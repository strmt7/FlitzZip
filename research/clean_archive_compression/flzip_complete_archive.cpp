#include "flzip_complete_archive.hpp"
#include "owned_v2_sha256.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

namespace flitzzip::clean_archive_v1 {
namespace {
namespace sha = ::flitz::research::app_owned_v2::digest;
using Cancel = const std::atomic_bool&;
struct Fault {
    Status status;
};
void need(bool good, Status why) {
    if (!good)
        throw Fault{why};
}
void check_stop(Cancel stop) {
    need(!stop.load(std::memory_order_seq_cst), Status::STOPPED);
}
bool valid_limits(Limits x) noexcept {
    return x.logical <= max_logical && x.complete >= min_complete && x.complete <= max_complete &&
           x.named >= metadata_named && x.named <= maximum_named;
}
std::size_t chunk_count(std::size_t n) noexcept {
    return n / chunk_bytes + (n % chunk_bytes != 0U ? 1U : 0U);
}
View chars(std::string_view text) noexcept {
    return std::as_bytes(std::span<const char>{text.data(), text.size()});
}
View stop_view(Cancel stop) noexcept {
    return std::as_bytes(std::span<const std::atomic_bool, 1U>{std::addressof(stop), 1U});
}
bool overlap(View a, View b) noexcept {
    if (a.empty() || b.empty())
        return false;
    const std::less<const Byte*> less{};
    return less(a.data(), b.data() + b.size()) && less(b.data(), a.data() + a.size());
}
constexpr auto crc_table() noexcept {
    std::array<std::uint32_t, 256U> out{};
    for (std::size_t i = 0U; i < out.size(); ++i) {
        std::uint32_t x = static_cast<std::uint32_t>(i);
        for (unsigned j = 0U; j < 8U; ++j)
            x = (x >> 1U) ^ ((x & 1U) != 0U ? 0xedb88320U : 0U);
        out[i] = x;
    }
    return out;
}
inline constexpr auto crc_values = crc_table();
struct Crc {
    std::uint32_t state{0xffffffffU};
    void add(View data) noexcept {
        for (auto v : data) {
            const auto key = static_cast<std::size_t>((state ^ std::to_integer<std::uint32_t>(v)) & 255U);
            state = (state >> 8U) ^ crc_values[key];
        }
    }
    [[nodiscard]] std::uint32_t value() const noexcept {
        return state ^ 0xffffffffU;
    }
};
std::uint32_t crc32(View data) noexcept {
    Crc c;
    c.add(data);
    return c.value();
}
Digest digest(View data) {
    const auto value = sha::sha256(data);
    need(value.has_value(), Status::BODY_SHA);
    return *value;
}
struct Reader {
    View bytes;
    std::size_t pos{};
    View take(std::size_t n, Status why) {
        need(pos <= bytes.size() && n <= bytes.size() - pos, why);
        const auto result = bytes.subspan(pos, n);
        pos += n;
        return result;
    }
    std::uint64_t get(std::size_t n, Status why) {
        need(n >= 1U && n <= 8U, Status::INTERNAL);
        const auto data = take(n, why);
        std::uint64_t value = 0U;
        for (std::size_t j = 0U; j < n; ++j)
            value |= static_cast<std::uint64_t>(std::to_integer<unsigned char>(data[j])) << (8U * j);
        return value;
    }
    void magic(std::string_view expected, Status why) {
        need(std::ranges::equal(take(expected.size(), why), chars(expected)), why);
    }
};
std::uint64_t at(View bytes, std::size_t pos, std::size_t n, Status why) {
    Reader r{bytes, pos};
    return r.get(n, why);
}
struct Writer {
    Output bytes;
    std::size_t pos{};
    Output take(std::size_t n) {
        need(pos <= bytes.size() && n <= bytes.size() - pos, Status::INTERNAL);
        const auto result = bytes.subspan(pos, n);
        pos += n;
        return result;
    }
    void put(std::size_t n, std::uint64_t value) {
        need(n >= 1U && n <= 8U, Status::INTERNAL);
        auto out = take(n);
        for (auto& v : out) {
            v = static_cast<Byte>(value & 255U);
            value >>= 8U;
        }
        need(value == 0U, Status::INTERNAL);
    }
    void bytes_from(View data) {
        auto out = take(data.size());
        std::ranges::copy(data, out.begin());
    }
    void text(std::string_view data) {
        bytes_from(chars(data));
    }
};
void verify_paths(const Manifest& manifest) {
    std::array<InputMember, max_members> empty{};
    for (std::size_t i = 0U; i < manifest.member_count; ++i)
        empty[i] = {manifest.members[i].name(), {}};
    const auto admitted = raw::pack(std::span<const InputMember>{empty}.first(manifest.member_count));
    need(admitted.status != raw::Status::allocation, Status::ALLOCATION);
    need(admitted.status == raw::Status::ok, Status::PATH);
    const auto checked = raw::inspect_metadata(admitted.archive);
    need(checked.status == raw::Status::ok && checked.manifest.count == manifest.member_count, Status::PATH);
    for (std::size_t i = 0U; i < manifest.member_count; ++i)
        need(checked.manifest.entries[i].name() == manifest.members[i].name(), Status::PATH);
}
Manifest parse(View archive, Limits limits) {
    need(valid_limits(limits), Status::ADMISSION);
    need(archive.size() >= min_complete && archive.size() <= limits.complete, Status::EXTENT);
    const auto head = archive.first(header_bytes);
    Reader h{head};
    h.magic("FZARCV01", Status::HEADER_MAGIC);
    need(h.get(2U, Status::HEADER_VERSION) == header_bytes && h.get(2U, Status::HEADER_VERSION) == 1U,
         Status::HEADER_VERSION);
    need(at(head, 60U, 4U, Status::HEADER_CRC) == crc32(head.first(60U)), Status::HEADER_CRC);
    const auto flags = h.get(4U, Status::HEADER_FLAGS), block = h.get(4U, Status::HEADER_FLAGS);
    const auto members = h.get(4U, Status::ADMISSION), chunks = h.get(4U, Status::ADMISSION),
               reserved0 = h.get(4U, Status::HEADER_FLAGS);
    const auto logical = h.get(8U, Status::ADMISSION), payload = h.get(8U, Status::ADMISSION),
               index = h.get(8U, Status::ADMISSION), reserved1 = h.get(4U, Status::HEADER_FLAGS);
    need(flags == 0U && block == chunk_bytes && reserved0 == 0U && reserved1 == 0U && h.pos == 60U,
         Status::HEADER_FLAGS);
    need(members > 0U && members <= max_members && chunks <= max_chunks && logical <= limits.logical &&
             payload <= logical && index >= index_prefix_bytes + member_fixed_bytes + 1U && index <= max_index,
         Status::ADMISSION);
    const auto foot = archive.last(footer_bytes);
    Reader f{foot};
    f.magic("FZAREND1", Status::FOOTER_MAGIC);
    need(f.get(4U, Status::FOOTER_VERSION) == 1U && f.get(4U, Status::FOOTER_VERSION) == footer_bytes,
         Status::FOOTER_VERSION);
    need(at(foot, 44U, 4U, Status::FOOTER_CRC) == crc32(foot.first(44U)), Status::FOOTER_CRC);
    const auto index_at = f.get(8U, Status::FRAME_GEOMETRY), footer_index = f.get(8U, Status::FRAME_GEOMETRY),
               complete = f.get(8U, Status::FRAME_GEOMETRY), index_crc = f.get(4U, Status::INDEX_CRC);
    need(f.pos == 44U && index_at == header_bytes + payload && index == footer_index && complete == archive.size() &&
             index_at <= archive.size() - footer_bytes && index == archive.size() - footer_bytes - index_at,
         Status::FRAME_GEOMETRY);
    const auto table = archive.subspan(static_cast<std::size_t>(index_at), static_cast<std::size_t>(index));
    need(crc32(table) == index_crc, Status::INDEX_CRC);
    Reader r{table};
    r.magic("FZARIDX1", Status::INDEX_MAGIC);
    need(r.get(4U, Status::INDEX_COUNTS) == members && r.get(4U, Status::INDEX_COUNTS) == chunks, Status::INDEX_COUNTS);
    Manifest out{};
    out.member_count = static_cast<std::size_t>(members);
    out.chunk_count = static_cast<std::size_t>(chunks);
    out.logical = static_cast<std::size_t>(logical);
    out.payload = static_cast<std::size_t>(payload);
    out.index_bytes = static_cast<std::size_t>(index);
    out.complete = archive.size();
    std::size_t member_cursor = 0U, logical_cursor = 0U;
    for (std::size_t i = 0U; i < out.member_count; ++i) {
        auto& m = out.members[i];
        const auto pn = r.get(2U, Status::MEMBER_SHAPE), mf = r.get(2U, Status::MEMBER_SHAPE),
                   first = r.get(4U, Status::MEMBER_GEOMETRY), nc = r.get(4U, Status::MEMBER_GEOMETRY),
                   mr = r.get(4U, Status::MEMBER_SHAPE), n = r.get(8U, Status::MEMBER_GEOMETRY),
                   member_crc = r.get(4U, Status::MEMBER_SHAPE), mr2 = r.get(4U, Status::MEMBER_SHAPE);
        need(pn > 0U && pn <= max_path && mf == 0U && mr == 0U && mr2 == 0U, Status::MEMBER_SHAPE);
        need(n <= limits.logical && nc <= max_chunks && first == member_cursor &&
                 nc == chunk_count(static_cast<std::size_t>(n)) && member_cursor <= out.chunk_count &&
                 nc <= out.chunk_count - member_cursor && (n != 0U || member_crc == 0U),
             Status::MEMBER_GEOMETRY);
        m.path_size = static_cast<std::size_t>(pn);
        m.first_chunk = static_cast<std::size_t>(first);
        m.chunk_count = static_cast<std::size_t>(nc);
        m.logical = static_cast<std::size_t>(n);
        m.crc = static_cast<std::uint32_t>(member_crc);
        const auto path = r.take(m.path_size, Status::MEMBER_SHAPE);
        for (std::size_t j = 0U; j < path.size(); ++j) {
            const auto v = std::to_integer<unsigned char>(path[j]);
            need(v < 128U, Status::PATH);
            m.path[j] = static_cast<char>(v);
        }
        need(logical_cursor <= out.logical && m.logical <= out.logical - logical_cursor, Status::MEMBER_TOTAL);
        logical_cursor += m.logical;
        member_cursor += m.chunk_count;
    }
    verify_paths(out);
    need(logical_cursor == out.logical && member_cursor == out.chunk_count, Status::MEMBER_TOTAL);
    need(r.pos <= r.bytes.size() && r.bytes.size() - r.pos == out.chunk_count * chunk_record_bytes,
         Status::CHUNK_GEOMETRY);
    std::size_t payload_cursor = 0U;
    for (std::size_t i = 0U; i < out.member_count; ++i) {
        const auto& m = out.members[i];
        std::size_t remaining = m.logical;
        for (std::size_t j = 0U; j < m.chunk_count; ++j) {
            auto& ch = out.chunks[m.first_chunk + j];
            const auto n = r.get(4U, Status::CHUNK_GEOMETRY), sn = r.get(4U, Status::CHUNK_GEOMETRY),
                       off = r.get(8U, Status::CHUNK_GEOMETRY), method = r.get(1U, Status::CHUNK_METHOD),
                       fill = r.get(1U, Status::CHUNK_METHOD_SHAPE), rs = r.get(2U, Status::CHUNK_RESERVED),
                       inner = r.get(4U, Status::CHUNK_METHOD_SHAPE), cc = r.get(4U, Status::CHUNK_GEOMETRY),
                       rs2 = r.get(4U, Status::CHUNK_RESERVED);
            const auto digest_bytes = r.take(32U, Status::CHUNK_GEOMETRY);
            need(n > 0U && n == std::min(remaining, chunk_bytes) && off == payload_cursor && sn <= chunk_bytes,
                 Status::CHUNK_GEOMETRY);
            need(rs == 0U && rs2 == 0U, Status::CHUNK_RESERVED);
            need(method <= static_cast<std::uint64_t>(Method::common_v1), Status::CHUNK_METHOD);
            ch.logical = static_cast<std::size_t>(n);
            ch.stored = static_cast<std::size_t>(sn);
            ch.offset = static_cast<std::size_t>(off);
            ch.method = static_cast<Method>(method);
            ch.fill = static_cast<std::uint8_t>(fill);
            ch.inner_codec = static_cast<std::uint32_t>(inner);
            ch.crc = static_cast<std::uint32_t>(cc);
            std::ranges::copy(digest_bytes, ch.digest.begin());
            switch (ch.method) {
            case Method::raw_bytes:
                need(ch.stored == ch.logical && ch.fill == 0U && ch.inner_codec == 0U, Status::CHUNK_METHOD_SHAPE);
                break;
            case Method::fill:
                need(ch.stored == 0U && ch.inner_codec == 0U, Status::CHUNK_METHOD_SHAPE);
                break;
            case Method::common_v1:
                need(ch.fill == 0U && ch.inner_codec >= 1U && ch.inner_codec <= 5U && ch.stored >= common::fixed + 1U &&
                         ch.stored < ch.logical,
                     Status::CHUNK_METHOD_SHAPE);
                break;
            }
            need(payload_cursor <= out.payload && ch.stored <= out.payload - payload_cursor, Status::PAYLOAD_GEOMETRY);
            remaining -= ch.logical;
            payload_cursor += ch.stored;
        }
        need(remaining == 0U, Status::CHUNK_GEOMETRY);
    }
    need(r.pos == r.bytes.size() && payload_cursor == out.payload, Status::PAYLOAD_GEOMETRY);
    return out;
}
void check_common(common::Status status) {
    if (status == common::Status::cancelled)
        throw Fault{Status::STOPPED};
    need(status == common::Status::ok, Status::INNER_INSPECT_OR_META);
}
common::Meta expected_meta(const Chunk& ch) noexcept {
    return {static_cast<std::uint32_t>(ch.logical), static_cast<std::uint32_t>(ch.stored - common::fixed),
            static_cast<common::Codec>(ch.inner_codec), ch.digest};
}
void decode_member(View archive, const Manifest& index, const Member& member, Output out, Cancel stop) {
    need(out.size() == member.logical, Status::INTERNAL);
    std::size_t cursor = 0U;
    Crc full_crc;
    for (std::size_t j = 0U; j < member.chunk_count; ++j) {
        check_stop(stop);
        const auto& ch = index.chunks[member.first_chunk + j];
        auto dest = out.subspan(cursor, ch.logical);
        const auto stored = archive.subspan(header_bytes + ch.offset, ch.stored);
        switch (ch.method) {
        case Method::raw_bytes:
            std::ranges::copy(stored, dest.begin());
            break;
        case Method::fill:
            std::ranges::fill(dest, static_cast<Byte>(ch.fill));
            break;
        case Method::common_v1: {
            const auto expected = expected_meta(ch);
            const auto got = common::inspect(stored);
            check_common(got.status);
            need(got.meta == expected, Status::INNER_INSPECT_OR_META);
            check_common(common::decode(stored, expected, 0U, dest, common::decode_named, stop));
            break;
        }
        }
        need(crc32(dest) == ch.crc, Status::BODY_CRC);
        need(digest(dest) == ch.digest, Status::BODY_SHA);
        full_crc.add(dest);
        cursor += ch.logical;
        check_stop(stop);
    }
    need(cursor == member.logical, Status::INTERNAL);
    need(full_crc.value() == member.crc, Status::MEMBER_CRC);
}
void write_header(Output out, const Manifest& manifest) {
    Writer w{out};
    w.text("FZARCV01");
    w.put(2U, header_bytes);
    w.put(2U, 1U);
    w.put(4U, 0U);
    w.put(4U, chunk_bytes);
    w.put(4U, manifest.member_count);
    w.put(4U, manifest.chunk_count);
    w.put(4U, 0U);
    w.put(8U, manifest.logical);
    w.put(8U, manifest.payload);
    w.put(8U, manifest.index_bytes);
    w.put(4U, 0U);
    need(w.pos == 60U, Status::INTERNAL);
    w.put(4U, crc32(out.first(60U)));
    need(w.pos == out.size(), Status::INTERNAL);
}
void write_index(Output out, const Manifest& manifest) {
    Writer w{out};
    w.text("FZARIDX1");
    w.put(4U, manifest.member_count);
    w.put(4U, manifest.chunk_count);
    for (std::size_t i = 0U; i < manifest.member_count; ++i) {
        const auto& m = manifest.members[i];
        w.put(2U, m.path_size);
        w.put(2U, 0U);
        w.put(4U, m.first_chunk);
        w.put(4U, m.chunk_count);
        w.put(4U, 0U);
        w.put(8U, m.logical);
        w.put(4U, m.crc);
        w.put(4U, 0U);
        w.text(m.name());
    }
    for (std::size_t i = 0U; i < manifest.chunk_count; ++i) {
        const auto& ch = manifest.chunks[i];
        w.put(4U, ch.logical);
        w.put(4U, ch.stored);
        w.put(8U, ch.offset);
        w.put(1U, static_cast<std::uint8_t>(ch.method));
        w.put(1U, ch.fill);
        w.put(2U, 0U);
        w.put(4U, ch.inner_codec);
        w.put(4U, ch.crc);
        w.put(4U, 0U);
        w.bytes_from(ch.digest);
    }
    need(w.pos == out.size(), Status::INTERNAL);
}
void write_footer(Output out, const Manifest& manifest, View index) {
    Writer w{out};
    w.text("FZAREND1");
    w.put(4U, 1U);
    w.put(4U, footer_bytes);
    w.put(8U, header_bytes + manifest.payload);
    w.put(8U, manifest.index_bytes);
    w.put(8U, manifest.complete);
    w.put(4U, crc32(index));
    need(w.pos == 44U, Status::INTERNAL);
    w.put(4U, crc32(out.first(44U)));
    need(w.pos == out.size(), Status::INTERNAL);
}
PackResult pack_impl(std::span<const InputMember> input, Limits limits, Cancel stop) {
    need(valid_limits(limits) && !input.empty() && input.size() <= max_members, Status::ADMISSION);
    check_stop(stop);
    const auto sv = stop_view(stop);
    need(!overlap(std::as_bytes(input), sv), Status::OVERLAP);
    std::array<InputMember, max_members> empty{};
    std::size_t logical = 0U, chunks = 0U, member_extent = 0U;
    for (std::size_t i = 0U; i < input.size(); ++i) {
        const auto& m = input[i];
        need(!overlap(chars(m.path), sv) && !overlap(m.bytes, sv), Status::OVERLAP);
        need(!m.path.empty() && m.path.size() <= max_path, Status::PATH);
        need(logical <= limits.logical && m.bytes.size() <= limits.logical - logical, Status::ADMISSION);
        logical += m.bytes.size();
        chunks += chunk_count(m.bytes.size());
        member_extent += member_fixed_bytes + m.path.size();
        empty[i] = {m.path, {}};
    }
    need(chunks <= max_chunks, Status::ADMISSION);
    const auto index_extent = index_prefix_bytes + member_extent + chunks * chunk_record_bytes;
    need(index_extent <= max_index, Status::ADMISSION);
    const auto raw_upper = header_bytes + logical + index_extent + footer_bytes;
    need(raw_upper <= limits.complete && pack_named(raw_upper) <= limits.named, Status::ADMISSION);
    const auto admitted = raw::pack(std::span<const InputMember>{empty}.first(input.size()));
    need(admitted.status != raw::Status::allocation, Status::ALLOCATION);
    need(admitted.status == raw::Status::ok, Status::PATH);
    const auto ordered = raw::inspect_metadata(admitted.archive);
    need(ordered.status == raw::Status::ok && ordered.manifest.count == input.size(), Status::PATH);
    Manifest manifest{};
    manifest.member_count = input.size();
    manifest.logical = logical;
    manifest.chunk_count = chunks;
    manifest.index_bytes = index_extent;
    std::vector<Byte> wire(raw_upper);
    std::size_t payload_cursor = 0U, chunk_cursor = 0U;
    Work work{};
    work.raw_complete = raw_upper;
    work.logical = logical;
    for (std::size_t i = 0U; i < manifest.member_count; ++i) {
        check_stop(stop);
        auto& m = manifest.members[i];
        const auto name = ordered.manifest.entries[i].name();
        const auto found = std::ranges::find_if(input, [name](const InputMember& v) { return v.path == name; });
        need(found != input.end(), Status::INTERNAL);
        m.path_size = name.size();
        std::ranges::copy(name, m.path.begin());
        m.logical = found->bytes.size();
        m.first_chunk = chunk_cursor;
        m.chunk_count = chunk_count(m.logical);
        Crc member_crc;
        for (std::size_t off = 0U; off < m.logical;) {
            check_stop(stop);
            const auto n = std::min(chunk_bytes, m.logical - off);
            const auto source = found->bytes.subspan(off, n);
            need(chunk_cursor < chunks && chunk_cursor < max_chunks, Status::INTERNAL);
            auto& ch = manifest.chunks[chunk_cursor++];
            need(chunk_cursor <= chunks && payload_cursor <= logical && n <= logical - payload_cursor,
                 Status::INTERNAL);
            ch.logical = n;
            ch.offset = payload_cursor;
            ch.crc = crc32(source);
            ch.digest = digest(source);
            member_crc.add(source);
            if (std::ranges::all_of(source, [value = source.front()](Byte v) { return v == value; })) {
                ch.method = Method::fill;
                ch.fill = std::to_integer<std::uint8_t>(source.front());
                ch.stored = 0U;
                ++work.fill_chunks;
            } else {
                std::vector<Byte> candidate(common::fixed + n);
                ++work.common_offers;
                const auto offer = common::encode(source, candidate, common::encode_named, stop);
                check_common(offer.status);
                need(offer.written >= common::fixed + 1U && offer.written <= candidate.size() &&
                         offer.meta.logical == n && offer.meta.digest == ch.digest,
                     Status::INNER_INSPECT_OR_META);
                const auto offer_view = View{candidate}.first(offer.written);
                const auto inspected = common::inspect(offer_view);
                check_common(inspected.status);
                need(inspected.meta == offer.meta, Status::INNER_INSPECT_OR_META);
                if (offer.written < n) {
                    const auto inner = static_cast<std::uint32_t>(offer.meta.codec);
                    need(inner >= 1U && inner <= 5U && offer.meta.body == offer.written - common::fixed,
                         Status::INNER_INSPECT_OR_META);
                    std::vector<Byte> check(n);
                    check_common(common::decode(offer_view, offer.meta, 0U, check, common::decode_named, stop));
                    need(std::ranges::equal(check, source), Status::INNER_INSPECT_OR_META);
                    ch.method = Method::common_v1;
                    ch.inner_codec = inner;
                    ch.stored = offer.written;
                    auto dest = Output{wire}.subspan(header_bytes + payload_cursor, ch.stored);
                    std::ranges::copy(offer_view, dest.begin());
                    ++work.common_chunks;
                } else {
                    ch.method = Method::raw_bytes;
                    ch.stored = n;
                    auto dest = Output{wire}.subspan(header_bytes + payload_cursor, n);
                    std::ranges::copy(source, dest.begin());
                    ++work.raw_chunks;
                }
            }
            need(payload_cursor <= logical && ch.stored <= logical - payload_cursor && ch.stored <= n,
                 Status::INTERNAL);
            payload_cursor += ch.stored;
            off += n;
            check_stop(stop);
        }
        m.crc = member_crc.value();
    }
    need(chunk_cursor == chunks, Status::INTERNAL);
    manifest.payload = payload_cursor;
    manifest.complete = header_bytes + payload_cursor + index_extent + footer_bytes;
    need(manifest.complete <= raw_upper && manifest.complete <= limits.complete, Status::INTERNAL);
    wire.resize(manifest.complete);
    auto all = Output{wire};
    auto table = all.subspan(header_bytes + manifest.payload, manifest.index_bytes);
    write_header(all.first(header_bytes), manifest);
    write_index(table, manifest);
    write_footer(all.last(footer_bytes), manifest, table);
    const auto verified = parse(wire, limits);
    need(verified.complete == manifest.complete && verified.payload == manifest.payload &&
             verified.logical == logical && verified.chunk_count == chunks &&
             verified.member_count == manifest.member_count,
         Status::INTERNAL);
    work.selected_complete = manifest.complete;
    work.payload = manifest.payload;
    check_stop(stop);
    return {Status::OK, std::move(wire), work};
}
void destination_alias(View archive, View descriptors, std::span<const OutputMember> outputs, Cancel stop) {
    const auto sv = stop_view(stop);
    need(!overlap(archive, sv) && !overlap(descriptors, sv), Status::OVERLAP);
    for (std::size_t i = 0U; i < outputs.size(); ++i) {
        const auto body = View{outputs[i].bytes};
        need(!overlap(chars(outputs[i].path), sv) && !overlap(body, archive) && !overlap(body, descriptors) &&
                 !overlap(body, sv),
             Status::OVERLAP);
        for (std::size_t j = 0U; j < outputs.size(); ++j) {
            need(!overlap(body, chars(outputs[j].path)), Status::OVERLAP);
            if (j != i)
                need(!overlap(body, outputs[j].bytes), Status::OVERLAP);
        }
    }
}
}  // namespace

PackResult pack(std::span<const InputMember> input, Limits limits, Cancel stop) noexcept {
    try {
        return pack_impl(input, limits, stop);
    } catch (const Fault& f) {
        return {f.status, {}, {}};
    } catch (const std::bad_alloc&) {
        return {Status::ALLOCATION, {}, {}};
    } catch (const std::length_error&) {
        return {Status::ALLOCATION, {}, {}};
    } catch (...) {
        return {Status::INTERNAL, {}, {}};
    }
}
MetadataResult inspect_metadata(View archive, Limits limits) noexcept {
    try {
        return {Status::OK, parse(archive, limits)};
    } catch (const Fault& f) {
        return {f.status, {}};
    } catch (const std::bad_alloc&) {
        return {Status::ALLOCATION, {}};
    } catch (const std::length_error&) {
        return {Status::ALLOCATION, {}};
    } catch (...) {
        return {Status::INTERNAL, {}};
    }
}
Status verify_all(View archive, Limits limits, Cancel stop) noexcept {
    try {
        check_stop(stop);
        need(!overlap(archive, stop_view(stop)), Status::OVERLAP);
        const auto manifest = parse(archive, limits);
        need(restore_named(manifest.logical) <= limits.named, Status::ADMISSION);
        for (std::size_t i = 0U; i < manifest.member_count; ++i) {
            const auto& m = manifest.members[i];
            std::vector<Byte> staged(m.logical);
            decode_member(archive, manifest, m, staged, stop);
        }
        check_stop(stop);
        return Status::OK;
    } catch (const Fault& f) {
        return f.status;
    } catch (const std::bad_alloc&) {
        return Status::ALLOCATION;
    } catch (const std::length_error&) {
        return Status::ALLOCATION;
    } catch (...) {
        return Status::INTERNAL;
    }
}
Status restore_member(View archive, std::string_view expected_path, std::size_t expected_size, Output output,
                      Limits limits, Cancel stop) noexcept {
    try {
        check_stop(stop);
        const auto sv = stop_view(stop);
        need(!overlap(archive, sv) && !overlap(chars(expected_path), sv) && !overlap(output, sv) &&
                 !overlap(output, archive) && !overlap(output, chars(expected_path)),
             Status::OVERLAP);
        const auto manifest = parse(archive, limits);
        const auto members = std::span<const Member>{manifest.members}.first(manifest.member_count);
        const auto found =
            std::ranges::find_if(members, [expected_path](const Member& m) { return m.name() == expected_path; });
        need(found != members.end() && found->logical == expected_size && output.size() == expected_size,
             Status::ROSTER);
        need(restore_named(found->logical) <= limits.named, Status::ADMISSION);
        std::vector<Byte> staged(found->logical);
        decode_member(archive, manifest, *found, staged, stop);
        check_stop(stop);
        std::ranges::copy(staged, output.begin());
        return Status::OK;
    } catch (const Fault& f) {
        return f.status;
    } catch (const std::bad_alloc&) {
        return Status::ALLOCATION;
    } catch (const std::length_error&) {
        return Status::ALLOCATION;
    } catch (...) {
        return Status::INTERNAL;
    }
}
Status restore_all(View archive, std::span<const OutputMember> outputs, Limits limits, Cancel stop) noexcept {
    try {
        check_stop(stop);
        const auto sv = stop_view(stop);
        need(!overlap(archive, sv) && !overlap(std::as_bytes(outputs), sv), Status::OVERLAP);
        const auto manifest = parse(archive, limits);
        need(outputs.size() == manifest.member_count, Status::ROSTER);
        destination_alias(archive, std::as_bytes(outputs), outputs, stop);
        for (std::size_t i = 0U; i < outputs.size(); ++i) {
            const auto& m = manifest.members[i];
            need(outputs[i].path == m.name() && outputs[i].expected_size == m.logical &&
                     outputs[i].bytes.size() == m.logical,
                 Status::ROSTER);
        }
        need(restore_named(manifest.logical) <= limits.named, Status::ADMISSION);
        std::vector<Byte> staged(manifest.logical);
        std::size_t cursor = 0U;
        for (std::size_t i = 0U; i < manifest.member_count; ++i) {
            const auto& m = manifest.members[i];
            decode_member(archive, manifest, m, Output{staged}.subspan(cursor, m.logical), stop);
            cursor += m.logical;
        }
        need(cursor == manifest.logical, Status::INTERNAL);
        check_stop(stop);
        cursor = 0U;
        for (const auto& dest : outputs) {
            std::ranges::copy(View{staged}.subspan(cursor, dest.expected_size), dest.bytes.begin());
            cursor += dest.expected_size;
        }
        return Status::OK;
    } catch (const Fault& f) {
        return f.status;
    } catch (const std::bad_alloc&) {
        return Status::ALLOCATION;
    } catch (const std::length_error&) {
        return Status::ALLOCATION;
    } catch (...) {
        return Status::INTERNAL;
    }
}
}  // namespace flitzzip::clean_archive_v1

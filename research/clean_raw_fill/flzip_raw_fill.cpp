#include "flzip_raw_fill.hpp"

#include <algorithm>
#include <functional>
#include <new>
#include <stdexcept>
#include <utility>

namespace flitzzip::clean_raw_fill {
namespace {

constexpr std::size_t minimum_complete = 72U;
constexpr std::size_t entry_fixed = 35U;
constexpr std::size_t descriptor_bytes = 18U;
constexpr std::uint64_t raw_method = 0U;
constexpr std::uint64_t fill_method = 1U;
constexpr std::uint32_t version_one = 1U;
constexpr std::uint32_t version_three = 3U;

bool stopped(const std::atomic_bool& stop) noexcept {
    return stop.load(std::memory_order_seq_cst);
}
View stop_bytes(const std::atomic_bool& stop) noexcept {
    return std::as_bytes(std::span<const std::atomic_bool>(&stop, 1U));
}
View text_bytes(std::string_view text) noexcept {
    return std::as_bytes(std::span<const char>(text.data(), text.size()));
}
bool overlaps(View a, View b) noexcept {
    if (a.empty() || b.empty()) {
        return false;
    }
    const std::less<const Byte*> less{};
    return less(a.data(), b.data() + b.size()) && less(b.data(), a.data() + a.size());
}

struct Cursor {
    View source;
    std::size_t position{};
    bool reserve(std::size_t bytes, View& result) noexcept {
        if (position > source.size() || bytes > source.size() - position) {
            return false;
        }
        result = source.subspan(position, bytes);
        position += bytes;
        return true;
    }
    bool integer(std::size_t width, std::uint64_t& value) noexcept {
        View field;
        if (width > 8U || !reserve(width, field)) {
            return false;
        }
        value = 0U;
        for (std::size_t i = 0U; i < field.size(); ++i) {
            value |= std::to_integer<std::uint64_t>(field[i]) << (8U * i);
        }
        return true;
    }
    bool magic(std::string_view text) noexcept {
        View field;
        if (!reserve(text.size(), field)) {
            return false;
        }
        for (std::size_t i = 0U; i < text.size(); ++i) {
            if (field[i] != static_cast<Byte>(static_cast<unsigned char>(text[i]))) {
                return false;
            }
        }
        return true;
    }
};

bool put_integer(Output target, std::size_t at, std::size_t width, std::uint64_t value) noexcept {
    if (width > 8U || at > target.size() || width > target.size() - at) {
        return false;
    }
    for (std::size_t i = 0U; i < width; ++i) {
        target[at + i] = static_cast<Byte>(value & 255U);
        value >>= 8U;
    }
    return value == 0U;
}

Status read_entry(Cursor& index, Entry& entry, std::size_t payload, std::size_t& stored_cursor,
                  std::size_t& logical_cursor) noexcept {
    std::uint64_t path_length{};
    View path;
    if (!index.integer(2U, path_length) || path_length == 0U || path_length > raw::max_path ||
        !index.reserve(static_cast<std::size_t>(path_length), path)) {
        return Status::shape;
    }
    entry.path_size = path.size();
    for (std::size_t i = 0U; i < path.size(); ++i) {
        const auto value = std::to_integer<unsigned char>(path[i]);
        if (value > 127U) {
            return Status::shape;
        }
        entry.path[i] = static_cast<char>(value);
    }
    std::uint64_t flag{}, decoded{}, absolute{}, stored{}, checksum{}, blocks{};
    if (!index.integer(1U, flag) || !index.integer(8U, decoded) || !index.integer(8U, absolute) ||
        !index.integer(8U, stored) || !index.integer(4U, checksum) || !index.integer(4U, blocks)) {
        return Status::framing;
    }
    if (flag != 0U || decoded > raw::max_member || decoded > raw::max_logical - logical_cursor ||
        absolute != stored_cursor || stored_cursor > payload || stored > payload - stored_cursor ||
        stored > decoded || blocks != (decoded == 0U ? 0U : 1U)) {
        return Status::shape;
    }
    entry.offset = stored_cursor;
    entry.logical = static_cast<std::size_t>(decoded);
    entry.stored = static_cast<std::size_t>(stored);
    entry.crc = static_cast<std::uint32_t>(checksum);
    if (decoded == 0U) {
        if (stored != 0U || checksum != 0U) {
            return Status::shape;
        }
    } else {
        std::uint64_t method{}, fill{}, n{}, relative{}, encoded{};
        if (!index.integer(1U, method) || !index.integer(1U, fill) || !index.integer(4U, n) ||
            !index.integer(8U, relative) || !index.integer(4U, encoded)) {
            return Status::framing;
        }
        if (n != decoded || relative != 0U || encoded != stored) {
            return Status::shape;
        }
        if (method == raw_method && fill == 0U && encoded == decoded) {
            entry.storage = Storage::raw_bytes;
        } else if (method == fill_method && encoded == 0U && stored == 0U) {
            entry.storage = Storage::fill;
            entry.fill = static_cast<Byte>(fill);
        } else {
            return Status::shape;
        }
    }
    logical_cursor += entry.logical;
    stored_cursor += entry.stored;
    return Status::ok;
}

Status admit_names(const Manifest& manifest) noexcept {
    std::array<InputMember, raw::max_members> empty{};
    for (std::size_t i = 0U; i < manifest.count; ++i) {
        empty[i] = {manifest.entries[i].name(), {}};
    }
    auto admission = raw::pack(std::span<const InputMember>(empty).first(manifest.count));
    if (admission.status != raw::Status::ok) {
        return admission.status == raw::Status::allocation ? Status::allocation : Status::shape;
    }
    if (admission.archive.capacity() > inspect_named) {
        return Status::allocation;
    }
    const auto checked = raw::inspect_metadata(admission.archive);
    if (checked.status != raw::Status::ok || checked.manifest.count != manifest.count) {
        return Status::shape;
    }
    for (std::size_t i = 0U; i < manifest.count; ++i) {
        if (checked.manifest.entries[i].name() != manifest.entries[i].name()) {
            return Status::shape;
        }
    }
    return Status::ok;
}

std::uint32_t crc_step(std::uint32_t state, Byte byte) noexcept {
    state ^= std::to_integer<std::uint32_t>(byte);
    for (unsigned bit = 0U; bit < 8U; ++bit) {
        const auto polynomial = (state & 1U) != 0U ? 0xedb88320U : 0U;
        state = (state >> 1U) ^ polynomial;
    }
    return state;
}
Status check_crc(View archive, const Entry& entry, const std::atomic_bool& stop) noexcept {
    const auto payload = archive.subspan(entry.offset, entry.stored);
    auto state = std::uint32_t{0xffffffffU};
    for (std::size_t i = 0U; i < entry.logical; ++i) {
        if ((i & 4095U) == 0U && stopped(stop)) {
            return Status::stopped;
        }
        const auto byte = entry.storage == Storage::fill ? entry.fill : payload[i];
        state = crc_step(state, byte);
    }
    if (stopped(stop)) {
        return Status::stopped;
    }
    return (state ^ 0xffffffffU) == entry.crc ? Status::ok : Status::crc;
}

struct Material {
    Storage storage{Storage::empty};
    Byte fill{};
    View source{};
    Output destination{};
};
void copy_material(const Material& material) noexcept {
    if (material.storage == Storage::fill) {
        std::fill(material.destination.begin(), material.destination.end(), material.fill);
    } else if (material.storage == Storage::raw_bytes) {
        std::copy(material.source.begin(), material.source.end(), material.destination.begin());
    }
}

}  // namespace

Metadata inspect_metadata(View archive, std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (named_budget < inspect_named) {
        return {Status::budget, {}};
    }
    if (overlaps(archive, stop_bytes(stop))) {
        return {Status::overlap, {}};
    }
    if (stopped(stop)) {
        return {Status::stopped, {}};
    }
    if (archive.size() < minimum_complete || archive.size() > raw::max_complete) {
        return {Status::framing, {}};
    }
    Cursor footer{archive.last(raw::footer_bytes)};
    std::uint64_t version{}, offset{}, index_bytes{};
    if (!footer.magic("SUZF") || !footer.integer(4U, version) || !footer.integer(8U, offset) ||
        !footer.integer(8U, index_bytes) || footer.position != raw::footer_bytes) {
        return {Status::framing, {}};
    }
    if (version != version_one && version != version_three) {
        return {Status::version, {}};
    }
    const auto before_footer = archive.size() - raw::footer_bytes;
    if (offset > raw::max_logical || offset > before_footer || index_bytes < 12U ||
        index_bytes > raw::max_index || index_bytes != before_footer - offset) {
        return {Status::shape, {}};
    }
    Manifest manifest{};
    manifest.payload = static_cast<std::size_t>(offset);
    manifest.index_bytes = static_cast<std::size_t>(index_bytes);
    manifest.version = static_cast<std::uint32_t>(version);
    Cursor index{archive.subspan(manifest.payload, manifest.index_bytes)};
    std::uint64_t index_version{}, count{};
    if (!index.magic("SUZP") || !index.integer(4U, index_version) || !index.integer(4U, count)) {
        return {Status::framing, {}};
    }
    if (index_version != version) {
        return {Status::version, {}};
    }
    if (count == 0U || count > raw::max_members || count > (index.source.size() - index.position) / 36U) {
        return {Status::shape, {}};
    }
    manifest.count = static_cast<std::size_t>(count);
    std::size_t stored_cursor = 0U;
    std::size_t logical_cursor = 0U;
    for (std::size_t i = 0U; i < manifest.count; ++i) {
        if (stopped(stop)) {
            return {Status::stopped, {}};
        }
        if (const auto status = read_entry(index, manifest.entries[i], manifest.payload, stored_cursor, logical_cursor);
            status != Status::ok) {
            return {status, {}};
        }
    }
    if (stored_cursor != manifest.payload || index.position != manifest.index_bytes) {
        return {Status::framing, {}};
    }
    manifest.logical = logical_cursor;
    if (const auto status = admit_names(manifest); status != Status::ok) {
        return {status, {}};
    }
    if (stopped(stop)) {
        return {Status::stopped, {}};
    }
    return {Status::ok, manifest};
}

Status verify_all(View archive, std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    const auto inspected = inspect_metadata(archive, named_budget, stop);
    if (inspected.status != Status::ok) {
        return inspected.status;
    }
    for (std::size_t i = 0U; i < inspected.manifest.count; ++i) {
        if (const auto status = check_crc(archive, inspected.manifest.entries[i], stop); status != Status::ok) {
            return status;
        }
    }
    return stopped(stop) ? Status::stopped : Status::ok;
}

Encoded pack(std::span<const InputMember> input, std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (named_budget < pack_named) {
        return {Status::budget, {}};
    }
    if (input.empty() || input.size() > raw::max_members) {
        return {Status::input, {}};
    }
    const auto flag = stop_bytes(stop);
    if (overlaps(std::as_bytes(input), flag)) {
        return {Status::overlap, {}};
    }
    for (const auto& member : input) {
        if (overlaps(text_bytes(member.path), flag) || overlaps(member.bytes, flag)) {
            return {Status::overlap, {}};
        }
    }
    if (stopped(stop)) {
        return {Status::stopped, {}};
    }
    auto baseline = raw::pack(input);
    if (baseline.status != raw::Status::ok) {
        return {baseline.status == raw::Status::allocation ? Status::allocation : Status::input, {}};
    }
    const auto inspected = raw::inspect_metadata(baseline.archive);
    if (inspected.status != raw::Status::ok || raw::verify_all(baseline.archive) != raw::Status::ok) {
        return {Status::crc, {}};
    }
    const auto& original = inspected.manifest;
    std::array<bool, raw::max_members> fill{};
    std::size_t payload_size = 0U;
    for (std::size_t i = 0U; i < original.count; ++i) {
        const auto& entry = original.entries[i];
        const auto source = View(baseline.archive).subspan(entry.offset, entry.size);
        if (stopped(stop)) {
            return {Status::stopped, {}};
        }
        if (!source.empty()) {
            fill[i] = std::all_of(source.begin(), source.end(), [&](Byte b) { return b == source.front(); });
        }
        if (!fill[i]) {
            if (entry.size > raw::max_logical - payload_size) {
                return {Status::shape, {}};
            }
            payload_size += entry.size;
        }
    }
    if (stopped(stop)) {
        return {Status::stopped, {}};
    }
    if (payload_size == original.logical) {
        return {Status::ok, std::move(baseline.archive)};
    }
    try {
        const auto framing = original.index_bytes + raw::footer_bytes;
        std::vector<Byte> archive(payload_size + framing);
        if (archive.capacity() > raw::max_complete || baseline.archive.size() != original.logical + framing) {
            return {Status::allocation, {}};
        }
        const auto old_framing = View(baseline.archive).subspan(original.logical, framing);
        std::copy(old_framing.begin(), old_framing.end(),
                  archive.begin() + static_cast<std::ptrdiff_t>(payload_size));
        auto index = Output(archive).subspan(payload_size, original.index_bytes);
        auto footer = Output(archive).last(raw::footer_bytes);
        // Patch only the ordinary published v1 payload/descriptor fields in an
        // independently admitted original Raw archive. Paths, flags, CRC and
        // all other bytes retain their exact existing original producer form.
        std::size_t index_cursor = 12U;
        std::size_t stored_cursor = 0U;
        for (std::size_t i = 0U; i < original.count; ++i) {
            const auto& entry = original.entries[i];
            const auto source = View(baseline.archive).subspan(entry.offset, entry.size);
            const auto stored = fill[i] ? 0U : entry.size;
            const auto record_size = entry_fixed + entry.path_size + (entry.size == 0U ? 0U : descriptor_bytes);
            if (stopped(stop)) {
                return {Status::stopped, {}};
            }
            if (index_cursor > index.size() || record_size > index.size() - index_cursor ||
                stored_cursor > payload_size || stored > payload_size - stored_cursor) {
                return {Status::shape, {}};
            }
            const auto absolute_at = index_cursor + 2U + entry.path_size + 1U + 8U;
            const auto stored_at = absolute_at + 8U;
            if (!put_integer(index, absolute_at, 8U, stored_cursor) || !put_integer(index, stored_at, 8U, stored)) {
                return {Status::shape, {}};
            }
            if (fill[i]) {
                const auto block = index_cursor + entry_fixed + entry.path_size;
                if (!put_integer(index, block, 1U, fill_method) ||
                    !put_integer(index, block + 1U, 1U, std::to_integer<std::uint64_t>(source.front())) ||
                    !put_integer(index, block + 14U, 4U, 0U)) {
                    return {Status::shape, {}};
                }
            } else if (!source.empty()) {
                std::copy(source.begin(), source.end(), archive.begin() + static_cast<std::ptrdiff_t>(stored_cursor));
            }
            stored_cursor += stored;
            index_cursor += record_size;
        }
        if (stored_cursor != payload_size || index_cursor != index.size() ||
            !put_integer(footer, 8U, 8U, payload_size)) {
            return {Status::shape, {}};
        }
        const auto result = inspect_metadata(archive, inspect_named, stop);
        if (result.status != Status::ok) {
            return {result.status, {}};
        }
        if (result.manifest.version != version_one || result.manifest.count != original.count ||
            result.manifest.logical != original.logical || result.manifest.payload != payload_size ||
            result.manifest.index_bytes != original.index_bytes) {
            return {Status::shape, {}};
        }
        for (std::size_t i = 0U; i < original.count; ++i) {
            const auto& prior = original.entries[i];
            const auto& entry = result.manifest.entries[i];
            const auto source = View(baseline.archive).subspan(prior.offset, prior.size);
            if (entry.name() != prior.name() || entry.logical != prior.size || entry.crc != prior.crc) {
                return {Status::shape, {}};
            }
            if (fill[i]) {
                if (entry.storage != Storage::fill || entry.stored != 0U ||
                    !std::all_of(source.begin(), source.end(), [&](Byte b) { return b == entry.fill; })) {
                    return {Status::shape, {}};
                }
            } else {
                const auto bytes = View(archive).subspan(entry.offset, entry.stored);
                if (entry.storage != (source.empty() ? Storage::empty : Storage::raw_bytes) ||
                    !std::equal(source.begin(), source.end(), bytes.begin(), bytes.end())) {
                    return {Status::shape, {}};
                }
            }
            if (const auto status = check_crc(archive, entry, stop); status != Status::ok) {
                return {status, {}};
            }
        }
        if (stopped(stop) || archive.size() >= baseline.archive.size()) {
            return {stopped(stop) ? Status::stopped : Status::shape, {}};
        }
        return {Status::ok, std::move(archive)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation, {}};
    } catch (const std::length_error&) {
        return {Status::allocation, {}};
    }
}

Status restore_member(View archive, std::string_view expected_path, std::size_t expected_size, Output output,
                      std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (named_budget < restore_named) {
        return Status::budget;
    }
    const auto flag = stop_bytes(stop);
    if (overlaps(archive, output) || overlaps(archive, flag) || overlaps(output, flag) ||
        overlaps(text_bytes(expected_path), flag) || overlaps(output, text_bytes(expected_path))) {
        return Status::overlap;
    }
    if (expected_size != output.size() || expected_size > raw::max_member) {
        return Status::roster;
    }
    const auto inspected = inspect_metadata(archive, named_budget, stop);
    if (inspected.status != Status::ok) {
        return inspected.status;
    }
    for (std::size_t i = 0U; i < inspected.manifest.count; ++i) {
        const auto& entry = inspected.manifest.entries[i];
        if (entry.name() != expected_path) {
            continue;
        }
        if (entry.logical != expected_size) {
            return Status::roster;
        }
        if (const auto status = check_crc(archive, entry, stop); status != Status::ok) {
            return status;
        }
        const Material material{entry.storage, entry.fill, archive.subspan(entry.offset, entry.stored), output};
        if (stopped(stop)) {
            return Status::stopped;
        }
        copy_material(material);
        return Status::ok;
    }
    return Status::roster;
}

Status restore_all(View archive, std::span<const OutputMember> outputs, std::size_t named_budget,
                   const std::atomic_bool& stop) noexcept {
    if (named_budget < restore_named) {
        return Status::budget;
    }
    if (outputs.empty() || outputs.size() > raw::max_members) {
        return Status::roster;
    }
    const auto flag = stop_bytes(stop);
    const auto descriptors = std::as_bytes(outputs);
    if (overlaps(archive, flag) || overlaps(descriptors, flag)) {
        return Status::overlap;
    }
    for (const auto& output : outputs) {
        if (overlaps(text_bytes(output.path), flag) || overlaps(output.bytes, flag)) {
            return Status::overlap;
        }
    }
    const auto inspected = inspect_metadata(archive, named_budget, stop);
    if (inspected.status != Status::ok) {
        return inspected.status;
    }
    if (outputs.size() != inspected.manifest.count) {
        return Status::roster;
    }
    std::array<Material, raw::max_members> material{};
    for (std::size_t i = 0U; i < outputs.size(); ++i) {
        const auto& entry = inspected.manifest.entries[i];
        const auto& output = outputs[i];
        if (output.path != entry.name() || output.expected_size != entry.logical ||
            output.bytes.size() != entry.logical) {
            return Status::roster;
        }
        if (overlaps(archive, output.bytes) || overlaps(descriptors, output.bytes)) {
            return Status::overlap;
        }
        for (std::size_t j = 0U; j < outputs.size(); ++j) {
            if (overlaps(text_bytes(outputs[j].path), output.bytes) ||
                (j < i && overlaps(material[j].destination, output.bytes))) {
                return Status::overlap;
            }
        }
        if (const auto status = check_crc(archive, entry, stop); status != Status::ok) {
            return status;
        }
        material[i] = {entry.storage, entry.fill, archive.subspan(entry.offset, entry.stored), output.bytes};
    }
    if (stopped(stop)) {
        return Status::stopped;
    }
    // Only admitted, nonthrowing byte operations remain; no caller metadata
    // or mutable stop object is read after the first output write.
    for (std::size_t i = 0U; i < inspected.manifest.count; ++i) {
        copy_material(material[i]);
    }
    return Status::ok;
}

}  // namespace flitzzip::clean_raw_fill

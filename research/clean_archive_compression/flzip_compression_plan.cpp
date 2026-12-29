#include "flzip_compression_plan.hpp"

#include <algorithm>
#include <functional>
#include <new>
#include <stdexcept>
#include <utility>

namespace flitzzip::clean_compression {
namespace {

bool stopped(const std::atomic_bool& stop) noexcept {
    return stop.load(std::memory_order_seq_cst);
}
bool overlap(View a, View b) noexcept {
    if (a.empty() || b.empty()) {
        return false;
    }
    const std::less<const Byte*> less{};
    return less(a.data(), b.data() + b.size()) && less(b.data(), a.data() + a.size());
}
View receipt_bytes(const Receipt& receipt) noexcept {
    return std::as_bytes(std::span<const Receipt>(&receipt, 1U));
}
View stop_bytes(const std::atomic_bool& stop) noexcept {
    return std::as_bytes(std::span<const std::atomic_bool>(&stop, 1U));
}
View text_bytes(std::string_view text) noexcept {
    return std::as_bytes(std::span<const char>(text.data(), text.size()));
}
std::string_view name(const Entry& entry) noexcept {
    if (entry.path_size > entry.path.size()) {
        return {};
    }
    return {entry.path.data(), entry.path_size};
}
std::uint32_t crc32(View input) noexcept {
    std::uint32_t state = 0xffffffffU;
    for (const auto b : input) {
        state ^= std::to_integer<std::uint32_t>(b);
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            const auto polynomial = (state & 1U) != 0U ? 0xedb88320U : 0U;
            state = (state >> 1U) ^ polynomial;
        }
    }
    return state ^ 0xffffffffU;
}
Status raw_failure(raw::Status status) noexcept {
    return status == raw::Status::allocation ? Status::allocation : Status::input;
}
Status codec_failure(common::Status status) noexcept {
    return status == common::Status::cancelled ? Status::stopped : Status::codec;
}

// Reuse the exact existing original Raw path grammar, ordering and conflict
// checks with a closed empty-body roster. No codec or user I/O occurs here.
Status validate_shape(const Receipt& receipt, View bodies) noexcept {
    if (receipt.count == 0U || receipt.count > raw::max_members || receipt.logical > raw::max_logical ||
        receipt.stored > receipt.logical || bodies.size() != receipt.stored) {
        return Status::shape;
    }
    if (overlap(receipt_bytes(receipt), bodies)) {
        return Status::overlap;
    }
    std::array<InputMember, raw::max_members> empty{};
    std::size_t logical = 0U;
    std::size_t stored = 0U;
    std::size_t index = 12U;
    for (std::size_t i = 0U; i < receipt.count; ++i) {
        const auto& entry = receipt.entries[i];
        if (entry.path_size == 0U || entry.path_size > raw::max_path || entry.logical > raw::max_member ||
            entry.logical > raw::max_logical - logical || entry.offset != stored || stored > bodies.size() ||
            entry.stored > bodies.size() - stored || entry.stored > entry.logical) {
            return Status::shape;
        }
        if (!std::all_of(entry.path.begin() + static_cast<std::ptrdiff_t>(entry.path_size), entry.path.end(),
                         [](char value) { return value == 0; })) {
            return Status::shape;
        }
        switch (entry.storage) {
        case Storage::empty:
            if (entry.logical != 0U || entry.stored != 0U || entry.crc != 0U || entry.meta != common::Meta{}) {
                return Status::shape;
            }
            break;
        case Storage::raw_bytes:
            if (entry.logical == 0U || entry.logical != entry.stored || entry.meta != common::Meta{}) {
                return Status::shape;
            }
            break;
        case Storage::common_v1:
            if (!strict_common(entry.logical, entry.stored) || entry.meta.logical != entry.logical ||
                entry.meta.body > common::maximum || entry.meta.body + common::fixed != entry.stored ||
                entry.meta.codec == common::Codec::raw ||
                static_cast<std::uint32_t>(entry.meta.codec) > static_cast<std::uint32_t>(common::Codec::jr_tail)) {
                return Status::shape;
            }
            break;
        default:
            return Status::shape;
        }
        const auto index_entry = 35U + entry.path_size + (entry.logical == 0U ? 0U : 18U);
        if (index_entry > raw::max_index - index) {
            return Status::shape;
        }
        index += index_entry;
        logical += entry.logical;
        stored += entry.stored;
        empty[i] = {name(entry), {}};
    }
    for (std::size_t i = receipt.count; i < raw::max_members; ++i) {
        if (receipt.entries[i] != Entry{}) {
            return Status::shape;
        }
    }
    const auto framing = index + raw::footer_bytes;
    if (logical != receipt.logical || stored != receipt.stored || framing != receipt.ordinary_framing ||
        framing + logical != receipt.raw_complete_price || framing + stored != receipt.candidate_price ||
        receipt.raw_complete_price > raw::max_complete || receipt.candidate_price > receipt.raw_complete_price) {
        return Status::shape;
    }
    const auto admitted = raw::pack(std::span<const InputMember>(empty).first(receipt.count));
    if (admitted.status != raw::Status::ok) {
        return admitted.status == raw::Status::allocation ? Status::allocation : Status::shape;
    }
    const auto roster = raw::inspect_metadata(admitted.archive);
    if (roster.status != raw::Status::ok || roster.manifest.count != receipt.count) {
        return Status::shape;
    }
    for (std::size_t i = 0U; i < receipt.count; ++i) {
        if (roster.manifest.entries[i].name() != name(receipt.entries[i])) {
            return Status::shape;
        }
    }
    return Status::ok;
}

Status decode_entry(const Entry& entry, View bodies, Output decoded, const std::atomic_bool& stop) noexcept {
    if (stopped(stop)) {
        return Status::stopped;
    }
    if (decoded.size() != entry.logical) {
        return Status::shape;
    }
    const auto stored = bodies.subspan(entry.offset, entry.stored);
    if (entry.storage == Storage::common_v1) {
        const auto inspected = common::inspect(stored);
        if (inspected.status != common::Status::ok || inspected.meta != entry.meta) {
            return Status::codec;
        }
        const auto status = common::decode(stored, entry.meta, 0U, decoded, common::decode_named, stop);
        if (status != common::Status::ok) {
            return codec_failure(status);
        }
    } else if (entry.storage == Storage::raw_bytes) {
        std::copy(stored.begin(), stored.end(), decoded.begin());
    }
    // Empty entries are validated with the same independent CRC recurrence.
    return crc32(decoded) == entry.crc ? Status::ok : Status::crc;
}

}  // namespace

Planned plan(std::span<const InputMember> input, std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (named_budget < plan_named) {
        return {Status::budget, {}, {}};
    }
    if (input.empty() || input.size() > raw::max_members) {
        return {Status::input, {}, {}};
    }
    const auto flag = stop_bytes(stop);
    if (overlap(std::as_bytes(input), flag)) {
        return {Status::overlap, {}, {}};
    }
    for (const auto& member : input) {
        if (overlap(text_bytes(member.path), flag) || overlap(member.bytes, flag)) {
            return {Status::overlap, {}, {}};
        }
    }
    if (stopped(stop)) {
        return {Status::stopped, {}, {}};
    }
    try {
        const auto baseline = raw::pack(input);
        if (baseline.status != raw::Status::ok) {
            return {raw_failure(baseline.status), {}, {}};
        }
        const auto checked = raw::inspect_metadata(baseline.archive);
        if (checked.status != raw::Status::ok || raw::verify_all(baseline.archive) != raw::Status::ok) {
            return {Status::crc, {}, {}};
        }
        const auto& manifest = checked.manifest;
        Receipt receipt{};
        receipt.count = manifest.count;
        receipt.logical = manifest.logical;
        receipt.ordinary_framing = manifest.index_bytes + raw::footer_bytes;
        receipt.raw_complete_price = baseline.archive.size();
        if (receipt.raw_complete_price != receipt.logical + receipt.ordinary_framing) {
            return {Status::shape, {}, {}};
        }
        std::vector<Byte> bodies(receipt.logical);
        std::vector<Byte> frame(common::maximum_wire);
        std::vector<Byte> decoded(raw::max_member);
        if (bodies.capacity() > raw::max_logical || frame.capacity() > common::maximum_wire ||
            decoded.capacity() > raw::max_member) {
            return {Status::allocation, {}, {}};
        }
        std::size_t cursor = 0U;
        for (std::size_t i = 0U; i < manifest.count; ++i) {
            if (stopped(stop)) {
                return {Status::stopped, {}, {}};
            }
            const auto& record = manifest.entries[i];
            auto& entry = receipt.entries[i];
            entry.path = record.path;
            entry.path_size = record.path_size;
            entry.logical = record.size;
            entry.offset = cursor;
            entry.crc = record.crc;
            if (record.size == 0U) {
                continue;
            }
            const auto original = View(baseline.archive).subspan(record.offset, record.size);
            if (crc32(original) != entry.crc) {
                return {Status::crc, {}, {}};
            }
            const auto capacity = Output(frame).first(record.size + common::fixed);
            const auto offer = common::encode(original, capacity, common::encode_named, stop);
            if (offer.status != common::Status::ok) {
                return {codec_failure(offer.status), {}, {}};
            }
            if (offer.written < common::fixed || offer.written > capacity.size() || offer.meta.logical != record.size) {
                return {Status::codec, {}, {}};
            }
            const auto candidate = View(capacity).first(offer.written);
            const auto inspection = common::inspect(candidate);
            if (inspection.status != common::Status::ok || inspection.meta != offer.meta) {
                return {Status::codec, {}, {}};
            }
            auto chosen = original;
            entry.storage = Storage::raw_bytes;
            if (strict_common(record.size, candidate.size())) {
                if (offer.meta.codec == common::Codec::raw) {
                    return {Status::codec, {}, {}};
                }
                const auto check = Output(decoded).first(record.size);
                const auto status = common::decode(candidate, offer.meta, 0U, check, common::decode_named, stop);
                if (status != common::Status::ok) {
                    return {codec_failure(status), {}, {}};
                }
                if (!std::equal(check.begin(), check.end(), original.begin(), original.end()) ||
                    crc32(check) != entry.crc) {
                    return {Status::crc, {}, {}};
                }
                entry.storage = Storage::common_v1;
                entry.meta = offer.meta;
                chosen = candidate;
            }
            if (cursor > bodies.size() || chosen.size() > bodies.size() - cursor) {
                return {Status::shape, {}, {}};
            }
            entry.stored = chosen.size();
            std::copy(chosen.begin(), chosen.end(), bodies.begin() + static_cast<std::ptrdiff_t>(cursor));
            cursor += chosen.size();
        }
        bodies.resize(cursor);
        receipt.stored = cursor;
        receipt.candidate_price = receipt.ordinary_framing + cursor;
        // Already admitted path/order above; repeat the shared full shape here.
        // Release input-independent transient buffers before this extra roster
        // validation so its empty-index allocation is outside the named peak.
        std::vector<Byte>().swap(frame);
        std::vector<Byte>().swap(decoded);
        if (const auto shape = validate_shape(receipt, bodies); shape != Status::ok) {
            return {shape, {}, {}};
        }
        if (stopped(stop)) {
            return {Status::stopped, {}, {}};
        }
        return {Status::ok, receipt, std::move(bodies)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation, {}, {}};
    } catch (const std::length_error&) {
        return {Status::allocation, {}, {}};
    }
}

Status restore_member(const Receipt& receipt, View bodies, std::string_view expected_path, std::size_t expected_size,
                      Output output, std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (named_budget < restore_named) {
        return Status::budget;
    }
    const auto flag = stop_bytes(stop);
    if (overlap(receipt_bytes(receipt), flag) || overlap(bodies, flag) || overlap(text_bytes(expected_path), flag) ||
        overlap(output, flag) || overlap(output, text_bytes(expected_path))) {
        return Status::overlap;
    }
    if (stopped(stop)) {
        return Status::stopped;
    }
    if (const auto shape = validate_shape(receipt, bodies); shape != Status::ok) {
        return shape;
    }
    if (expected_size != output.size() || expected_size > raw::max_member) {
        return Status::roster;
    }
    if (overlap(bodies, output) || overlap(receipt_bytes(receipt), output)) {
        return Status::overlap;
    }
    for (std::size_t i = 0U; i < receipt.count; ++i) {
        const auto& entry = receipt.entries[i];
        if (name(entry) != expected_path) {
            continue;
        }
        if (entry.logical != expected_size) {
            return Status::roster;
        }
        try {
            std::vector<Byte> private_body(entry.logical);
            if (private_body.capacity() > raw::max_member) {
                return Status::allocation;
            }
            if (const auto status = decode_entry(entry, bodies, private_body, stop); status != Status::ok) {
                return status;
            }
            if (stopped(stop)) {
                return Status::stopped;
            }
            if (!private_body.empty()) {
                std::copy(private_body.begin(), private_body.end(), output.begin());
            }
            return Status::ok;
        } catch (const std::bad_alloc&) {
            return Status::allocation;
        } catch (const std::length_error&) {
            return Status::allocation;
        }
    }
    return Status::roster;
}

Status restore_all(const Receipt& receipt, View bodies, std::span<const OutputMember> outputs,
                   std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (named_budget < restore_named) {
        return Status::budget;
    }
    if (outputs.empty() || outputs.size() > raw::max_members) {
        return Status::roster;
    }
    const auto flag = stop_bytes(stop);
    const auto descriptors = std::as_bytes(outputs);
    if (overlap(receipt_bytes(receipt), flag) || overlap(bodies, flag) || overlap(descriptors, flag)) {
        return Status::overlap;
    }
    if (stopped(stop)) {
        return Status::stopped;
    }
    if (const auto shape = validate_shape(receipt, bodies); shape != Status::ok) {
        return shape;
    }
    if (outputs.size() != receipt.count) {
        return Status::roster;
    }
    for (const auto& output : outputs) {
        if (overlap(text_bytes(output.path), flag) || overlap(output.bytes, flag)) {
            return Status::overlap;
        }
    }
    std::array<Output, raw::max_members> targets{};
    for (std::size_t i = 0U; i < receipt.count; ++i) {
        const auto& entry = receipt.entries[i];
        const auto& output = outputs[i];
        if (output.path != name(entry) || output.expected_size != entry.logical ||
            output.bytes.size() != entry.logical) {
            return Status::roster;
        }
        if (overlap(bodies, output.bytes) || overlap(receipt_bytes(receipt), output.bytes) ||
            overlap(descriptors, output.bytes)) {
            return Status::overlap;
        }
        for (std::size_t j = 0U; j < receipt.count; ++j) {
            if (overlap(text_bytes(outputs[j].path), output.bytes)) {
                return Status::overlap;
            }
            if (j < i && overlap(targets[j], output.bytes)) {
                return Status::overlap;
            }
        }
        targets[i] = output.bytes;
    }
    try {
        std::vector<Byte> private_body(receipt.logical);
        if (private_body.capacity() > raw::max_logical) {
            return Status::allocation;
        }
        std::size_t cursor = 0U;
        for (std::size_t i = 0U; i < receipt.count; ++i) {
            const auto& entry = receipt.entries[i];
            const auto decoded = Output(private_body).subspan(cursor, entry.logical);
            if (const auto status = decode_entry(entry, bodies, decoded, stop); status != Status::ok) {
                return status;
            }
            cursor += entry.logical;
        }
        if (cursor != receipt.logical || stopped(stop)) {
            return stopped(stop) ? Status::stopped : Status::shape;
        }
        cursor = 0U;
        for (std::size_t i = 0U; i < receipt.count; ++i) {
            const auto target = targets[i];
            if (!target.empty()) {
                const auto source = View(private_body).subspan(cursor, target.size());
                std::copy(source.begin(), source.end(), target.begin());
            }
            cursor += target.size();
        }
        return Status::ok;
    } catch (const std::bad_alloc&) {
        return Status::allocation;
    } catch (const std::length_error&) {
        return Status::allocation;
    }
}

}  // namespace flitzzip::clean_compression

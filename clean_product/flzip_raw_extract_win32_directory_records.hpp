#pragma once

// Original bounded directory batch geometry. No Windows headers or I/O.
// A native caller supplies independently qualified SDK offsetof facts.
// A successful batch is not evidence that enumeration has ended.
#include "flzip_raw_extract_native_tree.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_raw_v1_extract::native_tree::directory_records {
inline constexpr std::size_t buffer_cap = 65536U;
inline constexpr std::size_t row_cap = max_children + 2U;
inline constexpr std::size_t batch_cap = row_cap + 1U;
struct Layout {
    std::size_t prefix{};
    std::size_t next{};
    std::size_t attributes{};
    std::size_t name_bytes{};
    std::size_t reparse_tag{};
    std::size_t file_id{};
    std::size_t alignment{};
    std::uint32_t directory_bit{};
    std::uint32_t allowed_attributes{};
};
struct BatchState {
    Listing listing{};
    std::size_t total_rows{};
    bool dot{};
    bool dotdot{};
};
[[nodiscard]] inline constexpr bool valid_layout(const Layout& l) noexcept {
    struct Field {
        std::size_t offset;
        std::size_t width;
    };
    constexpr std::size_t field_cap = 256U;
    if (l.prefix == 0U || l.prefix > field_cap || l.alignment != 8U || l.directory_bit == 0U ||
        (l.directory_bit & (l.directory_bit - 1U)) != 0U || (l.allowed_attributes & l.directory_bit) == 0U)
        return false;
    const std::array<Field, 5U> fields{
        {{l.next, 4U}, {l.attributes, 4U}, {l.name_bytes, 4U}, {l.reparse_tag, 4U}, {l.file_id, 16U}}};
    for (std::size_t i = 0U; i < fields.size(); ++i) {
        const auto& a = fields[i];
        if (a.offset > l.prefix || a.width > l.prefix - a.offset)
            return false;
        for (std::size_t j = 0U; j < i; ++j) {
            const auto& b = fields[j];
            if (a.offset < b.offset + b.width && b.offset < a.offset + a.width)
                return false;
        }
    }
    return true;
}
[[nodiscard]] inline std::uint32_t u32(raw::View v, std::size_t at) noexcept {
    std::uint32_t result = 0U;
    for (unsigned i = 0U; i < 4U; ++i)
        result |= std::to_integer<std::uint32_t>(v[at + i]) << (8U * i);
    return result;
}
[[nodiscard]] inline std::uint64_t u64(raw::View v, std::size_t at) noexcept {
    std::uint64_t result = 0U;
    for (unsigned i = 0U; i < 8U; ++i)
        result |= std::to_integer<std::uint64_t>(v[at + i]) << (8U * i);
    return result;
}
[[nodiscard]] inline bool item_ok(const Item& e, std::uint64_t volume) noexcept {
    return valid_name(e.name) && valid_identity(e.identity) && e.identity.volume == volume &&
           (e.kind == Kind::file || e.kind == Kind::directory) && e.ordinary && e.no_reparse;
}
[[nodiscard]] inline bool distinct_item(const Listing& list, const Item& e) noexcept {
    if (list.count > list.items.size())
        return false;
    for (std::size_t i = 0U; i < list.count; ++i)
        if (list.items[i].identity == e.identity || folded_equal(list.items[i].name.view(), e.name.view()))
            return false;
    return true;
}
[[nodiscard]] inline bool state_ok(const BatchState& s, std::uint64_t volume) noexcept {
    if (volume == 0U || s.listing.count > max_children || s.total_rows > row_cap ||
        s.total_rows != s.listing.count + (s.dot ? 1U : 0U) + (s.dotdot ? 1U : 0U))
        return false;
    for (std::size_t i = 0U; i < s.listing.count; ++i) {
        const auto& e = s.listing.items[i];
        if (!item_ok(e, volume))
            return false;
        for (std::size_t j = 0U; j < i; ++j)
            if (s.listing.items[j].identity == e.identity ||
                folded_equal(s.listing.items[j].name.view(), e.name.view()))
                return false;
    }
    return true;
}
[[nodiscard]] inline bool add_name(raw::View encoded, Kind kind, const Identity& id, BatchState& s) noexcept {
    if (encoded.empty() || (encoded.size() % 2U) != 0U || encoded.size() > raw::max_segment * 2U)
        return false;
    std::array<char, raw::max_segment> ascii{};
    const auto chars = encoded.size() / 2U;
    for (std::size_t i = 0U; i < chars; ++i) {
        const auto lo = std::to_integer<unsigned>(encoded[i * 2U]);
        if (lo == 0U || lo > 0x7fU || encoded[i * 2U + 1U] != raw::Byte{})
            return false;
        ascii[i] = static_cast<char>(lo);
    }
    const std::string_view text{ascii.data(), chars};
    if (text == "." || text == "..") {
        if (kind != Kind::directory)
            return false;
        bool& seen = text == "." ? s.dot : s.dotdot;
        if (seen)
            return false;
        seen = true;
        return true;  // never an owned or opened child
    }
    Name name{};
    if (!make_name(text, name) || !valid_identity(id) || s.listing.count == max_children)
        return false;
    const Item item{name, id, kind, true, true};
    if (!distinct_item(s.listing, item))
        return false;
    s.listing.items[s.listing.count++] = item;
    return true;
}
// Bounds are the supplied allocation, not an OS-returned byte extent. No
// mutation to the accumulated state on a refused batch. Exact final offset
// zero terminates only this batch; the provider separately observes EOF.
[[nodiscard]] inline bool parse_batch(raw::View buffer, const Layout& l, std::uint64_t volume,
                                      BatchState& state) noexcept {
    if (!valid_layout(l) || !state_ok(state, volume) || buffer.size() < l.prefix || buffer.size() > buffer_cap)
        return false;
    BatchState next = state;
    std::size_t at = 0U;
    while (true) {
        if (next.total_rows == row_cap || at > buffer.size() || l.prefix > buffer.size() - at)
            return false;
        const auto row = buffer.subspan(at);
        const auto name_size = static_cast<std::size_t>(u32(row, l.name_bytes));
        const auto attrs = u32(row, l.attributes);
        if (name_size > row.size() - l.prefix || (attrs & ~l.allowed_attributes) != 0U || u32(row, l.reparse_tag) != 0U)
            return false;
        const auto kind = (attrs & l.directory_bit) != 0U ? Kind::directory : Kind::file;
        const Identity id{volume, u64(row, l.file_id + 8U), u64(row, l.file_id)};
        if (!add_name(row.subspan(l.prefix, name_size), kind, id, next))
            return false;
        ++next.total_rows;
        const auto offset = static_cast<std::size_t>(u32(row, l.next));
        if (offset == 0U) {
            if (!state_ok(next, volume))
                return false;
            state = next;
            return true;
        }
        if (offset < l.prefix + name_size || (offset % l.alignment) != 0U || offset > row.size() ||
            l.prefix > row.size() - offset)
            return false;
        at += offset;
    }
}
}  // namespace flitzzip::clean_raw_v1_extract::native_tree::directory_records

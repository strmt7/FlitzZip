#pragma once

// Original bounded Windows record interpretation. No OS API, path or native
// owner. The concrete provider must separately prove same-held return status,
// exact SDK ABI and independently admitted private roots.
#include "flzip_raw_create_native_shape.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace flitzzip::clean_raw_v1_create::native_shape::win32_records {
inline constexpr std::size_t directory_bytes = 65536U;
inline constexpr std::size_t stream_bytes = 1024U;
inline constexpr std::size_t row_cap = 1024U;
inline constexpr std::size_t batch_cap = 16U;
inline constexpr std::size_t directory_prefix = 88U;
inline constexpr std::size_t stream_prefix = 24U;
inline constexpr std::uint32_t directory_bit = 0x10U;
inline constexpr std::uint32_t ordinary_attributes = 0x21b3U;
inline constexpr std::size_t probe_cap = source_slot_cap + 16U;
inline constexpr std::size_t directory_query_cap = probe_cap * (batch_cap + 1U);
inline constexpr std::size_t directory_requested_cap = directory_query_cap * directory_bytes;
inline constexpr std::size_t parsed_rows_cap = probe_cap * row_cap;
inline constexpr std::size_t primitive_cap = transport_cap * 48U;
static_assert(probe_cap == 528U && directory_query_cap == 8976U && directory_requested_cap == 588251136U);
static_assert(parsed_rows_cap == 540672U && primitive_cap == 393216U);
static_assert(max_named_body_bytes + body_cap + directory_bytes + stream_bytes == 4368072U);

[[nodiscard]] inline constexpr char fold(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
[[nodiscard]] inline constexpr bool alnum(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
[[nodiscard]] inline constexpr bool folded_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i)
        if (fold(a[i]) != fold(b[i]))
            return false;
    return true;
}
[[nodiscard]] inline constexpr bool leaf_ok(std::string_view leaf) noexcept {
    if (leaf.empty() || leaf.size() > raw::max_segment || !alnum(leaf.front()) || leaf.back() == '.')
        return false;
    for (const char c : leaf)
        if (!alnum(c) && c != '_' && c != '-' && c != '.')
            return false;
    const auto base = leaf.substr(0U, leaf.find('.'));
    if (folded_equal(base, "con") || folded_equal(base, "prn") || folded_equal(base, "aux") ||
        folded_equal(base, "nul"))
        return false;
    if (base.size() == 4U && base[3] >= '1' && base[3] <= '9' &&
        (folded_equal(base.substr(0U, 3U), "com") || folded_equal(base.substr(0U, 3U), "lpt")))
        return false;
    return true;
}
namespace detail {
[[nodiscard]] inline std::uint64_t unsigned_le(raw::View v, std::size_t at, std::size_t width) noexcept {
    // Internal callers prove exact presence; direct misuse has no out-of-range read.
    if (width > 8U || at > v.size() || width > v.size() - at)
        return 0U;
    std::uint64_t n = 0U;
    for (std::size_t i = 0U; i < width; ++i)
        n |= std::to_integer<std::uint64_t>(v[at + i]) << (8U * i);
    return n;
}
[[nodiscard]] inline bool valid_id(const Identity& id) noexcept {
    return id.volume != 0U && (id.high != 0U || id.low != 0U);
}
[[nodiscard]] inline bool valid_kind(Kind k) noexcept {
    return k == Kind::directory || k == Kind::regular;
}
}  // namespace detail

enum class Life { unused, scanning, accepted, refused };
class Census {
  public:
    Census() = default;
    Census(const Census&) = delete;
    Census& operator=(const Census&) = delete;
    [[nodiscard]] Life life() const noexcept {
        return life_;
    }
    [[nodiscard]] std::size_t rows() const noexcept {
        return rows_;
    }
    [[nodiscard]] std::size_t batches() const noexcept {
        return batches_;
    }
    [[nodiscard]] bool start(std::string_view leaf, std::uint64_t volume, bool present, Identity id,
                             Kind kind) noexcept {
        if (life_ != Life::unused || !leaf_ok(leaf) || volume == 0U || !detail::valid_kind(kind) ||
            (present ? (!detail::valid_id(id) || id.volume != volume) : id != Identity{}))
            return refuse();
        if (!name_.assign(leaf))
            return refuse();
        present_ = present;
        id_ = id;
        kind_ = kind;
        volume_ = volume;
        life_ = Life::scanning;
        return true;
    }
    // A successful batch is not end-of-enumeration evidence. Bytes are the
    // bounded supplied zeroed allocation, not an OS-returned used byte count.
    [[nodiscard]] bool batch(raw::View bytes) noexcept {
        if (life_ != Life::scanning || batches_ == batch_cap || bytes.size() < directory_prefix ||
            bytes.size() > directory_bytes)
            return refuse();
        std::size_t at = 0U;
        for (;;) {
            if (rows_ == row_cap || at > bytes.size() || directory_prefix > bytes.size() - at)
                return refuse();
            const auto v = bytes.subspan(at);
            const auto len = static_cast<std::size_t>(detail::unsigned_le(v, 60U, 4U));
            const auto attr = static_cast<std::uint32_t>(detail::unsigned_le(v, 56U, 4U));
            if (len == 0U || (len % 2U) != 0U || len > raw::max_segment * 2U || len > v.size() - directory_prefix ||
                (attr & ~ordinary_attributes) != 0U || detail::unsigned_le(v, 68U, 4U) != 0U)
                return refuse();
            const auto k = (attr & directory_bit) != 0U ? Kind::directory : Kind::regular;
            const Identity id{volume_, detail::unsigned_le(v, 80U, 8U), detail::unsigned_le(v, 72U, 8U)};
            if (!detail::valid_id(id))
                return refuse();
            std::array<char, raw::max_segment> ascii{};
            const auto chars = len / 2U;
            for (std::size_t i = 0U; i < chars; ++i) {
                const auto c = detail::unsigned_le(v, directory_prefix + 2U * i, 2U);
                if (c == 0U || c > 0x7fU)
                    return refuse();
                ascii[i] = static_cast<char>(c);
            }
            const std::string_view name(ascii.data(), chars);
            if (name == "." || name == "..") {
                if (k != Kind::directory)
                    return refuse();
                auto& seen = name == "." ? dot_ : dotdot_;
                if (seen)
                    return refuse();
                seen = true;
            } else {
                if (!leaf_ok(name))
                    return refuse();
                if (folded_equal(name, name_.view()))
                    ++folded_;
                if (present_ && id == id_)
                    ++identified_;
                if (name == name_.view()) {
                    ++exact_;
                    exact_kind_identity_ = exact_kind_identity_ && id == id_ && k == kind_;
                }
            }
            ++rows_;
            const auto next = static_cast<std::size_t>(detail::unsigned_le(v, 0U, 4U));
            if (next == 0U) {
                ++batches_;
                return true;
            }
            if (next < directory_prefix + len || next % 8U != 0U || next > v.size() ||
                directory_prefix > v.size() - next)
                return refuse();
            at += next;
        }
    }
    // The independently observed exact ERROR_NO_MORE_FILES terminal is the
    // sole finish authority. No equality/alias/identity guess from absence.
    [[nodiscard]] bool finish(bool exact_terminal) noexcept {
        if (life_ != Life::scanning || !exact_terminal ||
            (present_ ? (exact_ != 1U || folded_ != 1U || identified_ != 1U || !exact_kind_identity_)
                      : (exact_ != 0U || folded_ != 0U || identified_ != 0U)))
            return refuse();
        life_ = Life::accepted;
        return true;
    }

  private:
    Life life_{Life::unused};
    Text<raw::max_segment> name_{};
    Identity id_{};
    Kind kind_{Kind::directory};
    std::uint64_t volume_{};
    std::size_t rows_{}, batches_{}, exact_{}, folded_{}, identified_{};
    bool present_{}, dot_{}, dotdot_{}, exact_kind_identity_{true};
    [[nodiscard]] bool refuse() noexcept {
        life_ = Life::refused;
        return false;
    }
};

enum class StreamReceipt { buffer, no_streams, unknown };
[[nodiscard]] inline bool stream_ok(Kind kind, std::size_t extent, StreamReceipt receipt, raw::View bytes) noexcept {
    if (kind == Kind::directory)
        return extent == 0U && receipt == StreamReceipt::no_streams && bytes.empty();
    constexpr std::string_view default_name = "::$DATA";
    constexpr auto name_bytes = default_name.size() * 2U;
    if (kind != Kind::regular || receipt != StreamReceipt::buffer || extent > raw::max_complete ||
        bytes.size() < stream_prefix + name_bytes || bytes.size() > stream_bytes ||
        detail::unsigned_le(bytes, 0U, 4U) != 0U || detail::unsigned_le(bytes, 4U, 4U) != name_bytes ||
        detail::unsigned_le(bytes, 8U, 8U) != extent ||
        detail::unsigned_le(bytes, 16U, 8U) > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        return false;
    for (std::size_t i = 0U; i < default_name.size(); ++i)
        if (detail::unsigned_le(bytes, stream_prefix + i * 2U, 2U) != static_cast<unsigned char>(default_name[i]))
            return false;
    return true;
}
}  // namespace flitzzip::clean_raw_v1_create::native_shape::win32_records

#include "flzip_raw_core.hpp"

#include <algorithm>
#include <functional>
#include <new>
#include <string_view>
#include <utility>

namespace flitzzip::clean_raw_v1 {
namespace {
constexpr std::string_view member_name = "fixture.bin";
constexpr std::uint64_t wire_version = 1U;
constexpr std::size_t index_bytes = 76U;
constexpr std::size_t footer_bytes = 24U;
static_assert(member_name.size() == 11U);
static_assert(index_bytes + footer_bytes == framing_bytes);

std::uint32_t crc32(View input) noexcept {
    std::uint32_t value = 0xffffffffU;
    for (const Byte byte : input) {
        value ^= std::to_integer<std::uint32_t>(byte);
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            const std::uint32_t low = value & 1U;
            value = (value >> 1U) ^ (0xedb88320U & (0U - low));
        }
    }
    return value ^ 0xffffffffU;
}

void put_le(Output dst, std::size_t& pos, std::uint64_t value, unsigned width) noexcept {
    for (unsigned i = 0U; i < width; ++i) {
        dst[pos++] = static_cast<Byte>(value & 0xffU);
        value >>= 8U;
    }
}

void put_text(Output dst, std::size_t& pos, std::string_view text) noexcept {
    for (const char ch : text) {
        dst[pos++] = static_cast<Byte>(static_cast<unsigned char>(ch));
    }
}

std::uint64_t get_le(View src, std::size_t pos, unsigned width) noexcept {
    std::uint64_t value = 0U;
    for (unsigned i = 0U; i < width; ++i) {
        value |= std::to_integer<std::uint64_t>(src[pos + i]) << (8U * i);
    }
    return value;
}

bool text_at(View src, std::size_t pos, std::string_view text) noexcept {
    for (const char ch : text) {
        if (src[pos++] != static_cast<Byte>(static_cast<unsigned char>(ch))) {
            return false;
        }
    }
    return true;
}

bool overlaps(View input, Output output) noexcept {
    const std::less<const Byte*> less{};
    return less(input.data(), output.data() + output.size()) && less(output.data(), input.data() + input.size());
}
}  // namespace

Encoded pack(View input) noexcept {
    const std::size_t n = input.size();
    if (n == 0U || n > max_logical) {
        return {Status::extent, {}};
    }
    try {
        Bytes bytes(n + framing_bytes);
        std::copy(input.begin(), input.end(), bytes.begin());
        const auto output = Output(bytes);
        std::size_t pos = n;
        put_text(output, pos, "SUZP");
        put_le(output, pos, wire_version, 4U);
        put_le(output, pos, 1U, 4U);
        put_le(output, pos, member_name.size(), 2U);
        put_text(output, pos, member_name);
        put_le(output, pos, 0U, 1U);  // Ordinary regular file.
        put_le(output, pos, n, 8U);
        put_le(output, pos, 0U, 8U);  // Absolute payload offset.
        put_le(output, pos, n, 8U);
        put_le(output, pos, crc32(input), 4U);
        put_le(output, pos, 1U, 4U);
        put_le(output, pos, 0U, 1U);  // Raw method.
        put_le(output, pos, 0U, 1U);  // Closed Raw fill field.
        put_le(output, pos, n, 4U);
        put_le(output, pos, 0U, 8U);  // Relative encoded offset.
        put_le(output, pos, n, 4U);
        put_text(output, pos, "SUZF");
        put_le(output, pos, wire_version, 4U);
        put_le(output, pos, n, 8U);
        put_le(output, pos, index_bytes, 8U);
        if (pos != bytes.size()) {
            return {Status::framing, {}};
        }
        return {Status::stored, std::move(bytes)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation, {}};
    } catch (...) {
        return {Status::allocation, {}};
    }
}

Status restore(View archive, std::size_t expected_logical, Output output) noexcept {
    const auto n = expected_logical;
    if (n == 0U || n > max_logical || output.size() != n) {
        return Status::extent;
    }
    // The independently supplied bounded extent makes every following fixed
    // read in range before any field is trusted.
    if (archive.size() != n + framing_bytes) {
        return Status::framing;
    }
    if (overlaps(archive, output)) {
        return Status::overlap;
    }
    const auto idx = n;
    const auto footer = idx + index_bytes;
    if (!text_at(archive, idx, "SUZP") || !text_at(archive, footer, "SUZF")) {
        return Status::framing;
    }
    if (get_le(archive, idx + 4U, 4U) != wire_version || get_le(archive, footer + 4U, 4U) != wire_version) {
        return Status::version;
    }
    if (get_le(archive, footer + 8U, 8U) != n || get_le(archive, footer + 16U, 8U) != index_bytes) {
        return Status::framing;
    }
    if (get_le(archive, idx + 8U, 4U) != 1U) {
        return Status::entry;
    }
    if (get_le(archive, idx + 12U, 2U) != member_name.size() || !text_at(archive, idx + 14U, member_name)) {
        return Status::path;
    }
    const auto entry = idx + 25U;
    const auto block = entry + 33U;
    if (get_le(archive, entry, 1U) != 0U || get_le(archive, entry + 1U, 8U) != n ||
        get_le(archive, entry + 9U, 8U) != 0U || get_le(archive, entry + 17U, 8U) != n ||
        get_le(archive, entry + 29U, 4U) != 1U) {
        return Status::entry;
    }
    if (get_le(archive, block, 1U) != 0U || get_le(archive, block + 1U, 1U) != 0U ||
        get_le(archive, block + 2U, 4U) != n || get_le(archive, block + 6U, 8U) != 0U ||
        get_le(archive, block + 14U, 4U) != n) {
        return Status::block;
    }
    const auto payload = archive.first(n);
    if (get_le(archive, entry + 25U, 4U) != crc32(payload)) {
        return Status::crc;
    }
    // Sole output write, only after complete closed structural and CRC checks.
    std::copy(payload.begin(), payload.end(), output.begin());
    return Status::restored;
}
}  // namespace flitzzip::clean_raw_v1

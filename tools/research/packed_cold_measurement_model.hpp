#pragma once

// Original development-only packed-cold V1 measurement model. The fixed
// synthetic identities were frozen independently before any candidate metric.
// This is an inert price parser for generated ordinary/packed index geometry,
// not a general archive reader, codec, trust decision or product default.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip::research::packed_cold_measure {
using Byte = std::byte;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
inline constexpr std::size_t cohort_count = 8U;
inline constexpr std::size_t arm_count = 5U;
inline constexpr std::size_t repeats = 5U;
inline constexpr std::size_t max_members = 24U;
inline constexpr std::size_t max_role = 65536U;
inline constexpr std::size_t max_logical = 1048576U;
inline constexpr std::size_t archive_overhead = 4096U;
inline constexpr std::size_t total_roles = 86U;
inline constexpr std::uint64_t total_logical = 1167360U;
inline constexpr std::uint64_t named_output_bound = 107212800U;

enum class Fault : std::uint8_t {
    fixture = 1U,
    extent,
    framing,
    version,
    path,
    entry,
    block,
    group,
    crc,
    price,
    budget,
    identity,
    deadline,
    directory,
    file,
    close,
    product,
    repeat,
    result
};
struct Hold {
    Fault why;
};
inline void require(bool exact, Fault why) {
    if (!exact) {
        throw Hold{why};
    }
}

enum class Kind : std::uint8_t { related, opaque, periodic };
struct Spec {
    std::string_view name;
    std::size_t extent;
    std::uint32_t seed;
    Kind kind;
    std::size_t period;
    std::uint32_t crc;
};
inline constexpr std::array<Spec, total_roles> specs{{
    Spec{"a.txt", 16384U, 0x000006c1U, Kind::related, 0U, 0x04961ad8U},
    Spec{"b.txt", 16384U, 0x000006c1U, Kind::related, 0U, 0x04961ad8U},
    Spec{"c.bin", 32768U, 0x88374bdaU, Kind::opaque, 0U, 0xb2729b25U},
    Spec{"r00.txt", 12288U, 0x000006c1U, Kind::related, 0U, 0x6e4cf2d5U},
    Spec{"r01.txt", 12288U, 0x000006c1U, Kind::related, 0U, 0x6e4cf2d5U},
    Spec{"r02.txt", 12288U, 0xd91f04a5U, Kind::related, 0U, 0x8141708eU},
    Spec{"r03.txt", 12288U, 0xd91f04a5U, Kind::related, 0U, 0x8141708eU},
    Spec{"r04.bin", 32768U, 0x88374bdaU, Kind::opaque, 0U, 0xb2729b25U},
    Spec{"r00.txt", 12288U, 0x000006c1U, Kind::related, 0U, 0x6e4cf2d5U},
    Spec{"r01.bin", 12288U, 0x13b67391U, Kind::opaque, 0U, 0xcffc1f95U},
    Spec{"r02.txt", 12288U, 0x000006c1U, Kind::related, 0U, 0x6e4cf2d5U},
    Spec{"r03.bin", 12288U, 0x24d891a3U, Kind::opaque, 0U, 0xe3aff047U},
    Spec{"r04.txt", 12288U, 0xd91f04a5U, Kind::related, 0U, 0x8141708eU},
    Spec{"r05.bin", 12288U, 0x36f2b495U, Kind::opaque, 0U, 0x910b8202U},
    Spec{"r06.txt", 12288U, 0xd91f04a5U, Kind::related, 0U, 0x8141708eU},
    Spec{"r07.bin", 32768U, 0x88374bdaU, Kind::opaque, 0U, 0xb2729b25U},
    Spec{"r00.bin", 16384U, 0x61234a01U, Kind::opaque, 0U, 0x0f0497dfU},
    Spec{"r01.bin", 16384U, 0x62244b02U, Kind::opaque, 0U, 0x5d0a727aU},
    Spec{"r02.bin", 16384U, 0x63254c03U, Kind::opaque, 0U, 0x0e437562U},
    Spec{"r03.bin", 16384U, 0x64264d04U, Kind::opaque, 0U, 0xdef9f4edU},
    Spec{"r04.bin", 16384U, 0x65274e05U, Kind::opaque, 0U, 0x84ca54baU},
    Spec{"r05.bin", 16384U, 0x66284f06U, Kind::opaque, 0U, 0xaca30854U},
    Spec{"r06.bin", 16384U, 0x67295007U, Kind::opaque, 0U, 0x8b7d2971U},
    Spec{"r07.bin", 16384U, 0x682a5108U, Kind::opaque, 0U, 0x63beb755U},
    Spec{"r08.bin", 16384U, 0x692b5209U, Kind::opaque, 0U, 0x398d1702U},
    Spec{"r09.bin", 16384U, 0x6a2c530aU, Kind::opaque, 0U, 0x6b83f2a7U},
    Spec{"r10.bin", 16384U, 0x6b2d540bU, Kind::opaque, 0U, 0x38caf5bfU},
    Spec{"r11.bin", 16384U, 0x6c2e550cU, Kind::opaque, 0U, 0xe8707430U},
    Spec{"r00.bin", 4096U, 0x71a60001U, Kind::periodic, 1U, 0x68cf1f8aU},
    Spec{"r01.bin", 4096U, 0x72a60194U, Kind::periodic, 2U, 0xba820b21U},
    Spec{"r02.bin", 4096U, 0x73a60327U, Kind::periodic, 3U, 0x2466d801U},
    Spec{"r03.bin", 4096U, 0x74a604baU, Kind::periodic, 4U, 0x65fb881aU},
    Spec{"r04.bin", 4096U, 0x75a6064dU, Kind::periodic, 5U, 0x966fcdebU},
    Spec{"r05.bin", 4096U, 0x76a607e0U, Kind::periodic, 7U, 0x027c70d3U},
    Spec{"r06.bin", 4096U, 0x77a60973U, Kind::periodic, 8U, 0x1571d00aU},
    Spec{"r07.bin", 4096U, 0x78a60b06U, Kind::periodic, 11U, 0x8ed81fb9U},
    Spec{"r08.bin", 4096U, 0x79a60c99U, Kind::periodic, 13U, 0x71719e9bU},
    Spec{"r09.bin", 4096U, 0x7aa60e2cU, Kind::periodic, 16U, 0xa71aa5d6U},
    Spec{"r10.bin", 4096U, 0x7ba60fbfU, Kind::periodic, 17U, 0x9e78f6dfU},
    Spec{"r11.bin", 4096U, 0x7ca61152U, Kind::periodic, 23U, 0xaa415a3cU},
    Spec{"r12.bin", 4096U, 0x7da612e5U, Kind::periodic, 31U, 0x90360307U},
    Spec{"r13.bin", 4096U, 0x7ea61478U, Kind::periodic, 32U, 0xea4f82c4U},
    Spec{"r14.bin", 4096U, 0x7fa6160bU, Kind::periodic, 1U, 0xa9e1012aU},
    Spec{"r15.bin", 4096U, 0x80a6179eU, Kind::periodic, 2U, 0x7bac1581U},
    Spec{"r16.bin", 4096U, 0x81a61931U, Kind::periodic, 3U, 0xd185aeacU},
    Spec{"r17.bin", 4096U, 0x82a61ac4U, Kind::periodic, 4U, 0xff6608c7U},
    Spec{"r18.bin", 4096U, 0x83a61c57U, Kind::periodic, 5U, 0x3a36fb6cU},
    Spec{"r19.bin", 4096U, 0x84a61deaU, Kind::periodic, 7U, 0x589ef461U},
    Spec{"r20.bin", 4096U, 0x85a61f7dU, Kind::periodic, 8U, 0xe4d02046U},
    Spec{"r21.bin", 4096U, 0x86a62110U, Kind::periodic, 11U, 0xf5db3175U},
    Spec{"r22.bin", 4096U, 0x87a622a3U, Kind::periodic, 13U, 0x14cfd76bU},
    Spec{"r23.bin", 4096U, 0x88a62436U, Kind::periodic, 16U, 0x93f14b06U},
    Spec{"r00.txt", 4096U, 0x4c6f29b1U, Kind::related, 0U, 0x6b9da68cU},
    Spec{"r01.txt", 8192U, 0x4c6f29b1U, Kind::related, 0U, 0x8bd72519U},
    Spec{"r02.txt", 16384U, 0x4c6f29b1U, Kind::related, 0U, 0xcb50a96eU},
    Spec{"r03.txt", 32768U, 0x4c6f29b1U, Kind::related, 0U, 0x8f8a0165U},
    Spec{"r04.bin", 65536U, 0xb27d65f1U, Kind::opaque, 0U, 0x572a7859U},
    Spec{"r00.txt", 16384U, 0x13d5a281U, Kind::related, 0U, 0x51098effU},
    Spec{"r01.txt", 16384U, 0x13d5a281U, Kind::related, 0U, 0x51098effU},
    Spec{"r02.txt", 16384U, 0x13d5a281U, Kind::related, 0U, 0x51098effU},
    Spec{"r03.txt", 16384U, 0x13d5a281U, Kind::related, 0U, 0x51098effU},
    Spec{"r04.bin", 16384U, 0x875a9105U, Kind::opaque, 0U, 0xe9f9a199U},
    Spec{"r05.bin", 16384U, 0x875a9106U, Kind::opaque, 0U, 0x37dd8133U},
    Spec{"r06.txt", 16384U, 0x2476bc93U, Kind::related, 0U, 0x0fda9b62U},
    Spec{"r07.txt", 16384U, 0x2476bc93U, Kind::related, 0U, 0x0fda9b62U},
    Spec{"r08.txt", 16384U, 0x2476bc93U, Kind::related, 0U, 0x0fda9b62U},
    Spec{"r09.txt", 16384U, 0x2476bc93U, Kind::related, 0U, 0x0fda9b62U},
    Spec{"r10.bin", 16384U, 0x875b9105U, Kind::opaque, 0U, 0xe62f5937U},
    Spec{"r11.bin", 16384U, 0x875b9106U, Kind::opaque, 0U, 0x380b799dU},
    Spec{"r12.txt", 16384U, 0x35e8d7a5U, Kind::related, 0U, 0xc52a86d3U},
    Spec{"r13.txt", 16384U, 0x35e8d7a5U, Kind::related, 0U, 0xc52a86d3U},
    Spec{"r14.txt", 16384U, 0x35e8d7a5U, Kind::related, 0U, 0xc52a86d3U},
    Spec{"r15.txt", 16384U, 0x35e8d7a5U, Kind::related, 0U, 0xc52a86d3U},
    Spec{"r16.bin", 16384U, 0x875c9105U, Kind::opaque, 0U, 0xf78b4121U},
    Spec{"r17.bin", 16384U, 0x875c9106U, Kind::opaque, 0U, 0x29af618bU},
    Spec{"r18.txt", 16384U, 0x46f9c2b7U, Kind::related, 0U, 0x4cb69a36U},
    Spec{"r19.txt", 16384U, 0x46f9c2b7U, Kind::related, 0U, 0x4cb69a36U},
    Spec{"r20.txt", 16384U, 0x46f9c2b7U, Kind::related, 0U, 0x4cb69a36U},
    Spec{"r21.txt", 16384U, 0x46f9c2b7U, Kind::related, 0U, 0x4cb69a36U},
    Spec{"r22.bin", 16384U, 0x875d9105U, Kind::opaque, 0U, 0xf85db98fU},
    Spec{"r23.bin", 16384U, 0x875d9106U, Kind::opaque, 0U, 0x26799925U},
    Spec{"r00.txt", 4096U, 0x5c31a741U, Kind::related, 0U, 0x1c1108e7U},
    Spec{"r01.txt", 7168U, 0x5c31a741U, Kind::related, 0U, 0xc2de089bU},
    Spec{"r02.txt", 13312U, 0x5c31a741U, Kind::related, 0U, 0x49b66addU},
    Spec{"r03.bin", 29696U, 0xe2b9d517U, Kind::opaque, 0U, 0xb1a1711aU},
    Spec{"r04.txt", 31744U, 0xa9ef3c65U, Kind::related, 0U, 0x7b6c9fdaU},
}};
inline constexpr std::array<std::size_t, cohort_count + 1U> cohort_edges{0U, 3U, 8U, 16U, 28U, 52U, 57U, 81U, 86U};
inline constexpr std::array<std::uint64_t, cohort_count> cohort_logical{65536U, 81920U,  118784U, 196608U,
                                                                        98304U, 126976U, 393216U, 86016U};

inline std::span<const Spec> cohort(std::size_t ordinal) {
    require(ordinal < cohort_count, Fault::fixture);
    return std::span<const Spec>(specs).subspan(cohort_edges[ordinal],
                                                cohort_edges[ordinal + 1U] - cohort_edges[ordinal]);
}

inline std::uint32_t next_word(std::uint32_t& state) noexcept {
    state ^= state << 13U;
    state ^= state >> 17U;
    state ^= state << 5U;
    return state;
}
inline std::uint32_t crc32(View input) noexcept {
    std::uint32_t value = 0xffffffffU;
    for (const auto b : input) {
        value ^= std::to_integer<std::uint32_t>(b);
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            value = (value >> 1U) ^ ((value & 1U) != 0U ? 0xedb88320U : 0U);
        }
    }
    return value ^ 0xffffffffU;
}
inline Bytes related_bytes(const Spec& spec) {
    std::uint32_t state = spec.seed;
    std::string text;
    text.reserve(65536U);
    for (unsigned i = 0U; i < 1200U; ++i) {
        const auto word = next_word(state);
        text += "const record_";
        text += std::to_string(i);
        text += " = ";
        text += std::to_string(word);
        text += ";\n";
    }
    require(text.size() >= spec.extent && text.size() <= 65536U, Fault::fixture);
    Bytes out;
    out.reserve(spec.extent);
    for (std::size_t i = 0U; i < spec.extent; ++i) {
        out.push_back(static_cast<Byte>(static_cast<unsigned char>(text[i])));
    }
    return out;
}
inline Bytes arbitrary_bytes(const Spec& spec) {
    std::uint32_t state = spec.seed;
    Bytes out(spec.extent);
    if (spec.kind == Kind::opaque) {
        require(spec.period == 0U, Fault::fixture);
        for (auto& b : out) {
            b = static_cast<Byte>(next_word(state) & 255U);
        }
    } else {
        require(spec.kind == Kind::periodic && spec.period >= 1U && spec.period <= 32U, Fault::fixture);
        std::array<Byte, 32U> pattern{};
        for (std::size_t i = 0U; i < spec.period; ++i) {
            pattern[i] = static_cast<Byte>(next_word(state) & 255U);
        }
        for (std::size_t i = 0U; i < out.size(); ++i) {
            out[i] = pattern[i % spec.period];
        }
    }
    return out;
}
inline Bytes generate(const Spec& spec) {
    require(spec.extent >= 4096U && spec.extent <= max_role && spec.seed != 0U &&
                (spec.kind != Kind::related || spec.period == 0U),
            Fault::fixture);
    auto result = spec.kind == Kind::related ? related_bytes(spec) : arbitrary_bytes(spec);
    require(result.size() == spec.extent && crc32(result) == spec.crc, Fault::fixture);
    return result;
}
inline std::uint64_t fixture_geometry(std::span<const Spec> rows) {
    require(!rows.empty() && rows.size() <= max_members, Fault::fixture);
    std::uint64_t total = 0U;
    std::string_view previous;
    for (const auto& row : rows) {
        require(!row.name.empty() && row.name.size() <= 16U && row.name > previous && row.extent >= 4096U &&
                    row.extent <= max_role,
                Fault::fixture);
        for (const char ch : row.name) {
            const bool safe = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '.';
            require(safe, Fault::fixture);
        }
        require(row.name.front() != '.' && row.name.back() != '.', Fault::fixture);
        previous = row.name;
        total += row.extent;
    }
    require(total <= max_logical, Fault::fixture);
    return total;
}

struct Price {
    std::uint64_t payload = 0U;
    std::uint64_t index = 0U;
    std::uint64_t prefixes = 0U;
    std::uint64_t complete = 0U;
    std::uint64_t cold = 0U;
    std::uint64_t cold_max = 0U;
    std::uint64_t decoded = 0U;
    std::size_t groups = 0U;
    std::uint32_t version = 0U;
    bool operator==(const Price&) const = default;
};

class Cursor {
  public:
    explicit Cursor(View bytes) noexcept : bytes_(bytes) {}
    [[nodiscard]] View take(std::size_t n) {
        require(pos_ <= bytes_.size() && n <= bytes_.size() - pos_, Fault::framing);
        const auto chosen = bytes_.subspan(pos_, n);
        pos_ += n;
        return chosen;
    }
    [[nodiscard]] std::uint64_t number(unsigned width) {
        require(width >= 1U && width <= 8U, Fault::framing);
        auto part = take(width);
        std::uint64_t value = 0U;
        for (std::size_t i = 0U; i < part.size(); ++i) {
            value |= std::to_integer<std::uint64_t>(part[i]) << (8U * i);
        }
        return value;
    }
    void text(std::string_view expected, Fault why) {
        auto part = take(expected.size());
        for (std::size_t i = 0U; i < part.size(); ++i) {
            require(part[i] == static_cast<Byte>(static_cast<unsigned char>(expected[i])), why);
        }
    }
    [[nodiscard]] bool done() const noexcept {
        return pos_ == bytes_.size();
    }

  private:
    View bytes_;
    std::size_t pos_ = 0U;
};

struct Entry {
    std::uint64_t flag;
    std::uint64_t logical;
    std::uint64_t offset;
    std::uint64_t stored;
    std::uint64_t count;
};
inline Entry read_entry(Cursor& cursor, const Spec& row, const Price& price) {
    require(cursor.number(2U) == row.name.size(), Fault::path);
    cursor.text(row.name, Fault::path);
    Entry entry{cursor.number(1U), cursor.number(8U), cursor.number(8U), cursor.number(8U), 0U};
    require((entry.flag == 0U || entry.flag == 2U) && entry.logical == row.extent && entry.offset <= price.payload &&
                entry.stored <= price.payload - entry.offset,
            Fault::entry);
    require(cursor.number(4U) == row.crc, Fault::crc);
    entry.count = cursor.number(4U);
    return entry;
}
struct Descriptor {
    std::uint64_t method;
    std::uint64_t decoded;
    std::uint64_t stored;
};
inline Descriptor read_descriptor(Cursor& cursor, const Entry& entry, std::uint64_t logical) {
    const auto method = cursor.number(1U);
    const auto fill = cursor.number(1U);
    const auto decoded = cursor.number(4U);
    const auto offset = cursor.number(8U);
    const auto stored = cursor.number(4U);
    require(method <= 16U && decoded >= entry.logical && decoded <= logical && offset == 0U && stored == entry.stored,
            Fault::block);
    if (method == 1U) {
        require(stored == 0U, Fault::block);
    } else {
        require(stored > 0U && (method != 0U || stored == decoded), Fault::block);
        // A non-Fill descriptor has no price contribution from the fill slot.
        (void)fill;
    }
    return {method, decoded, stored};
}
inline std::uint64_t prefix_price(std::uint64_t method) {
    // Exact existing fixed version-admission prefix extents: structured2,
    // LZMA2/PPMd1, compound8, byte-plane4, byte-plane-context52.
    switch (method) {
    case 11U:
        return 8U;
    case 12U:
        return 4U;
    case 13U:
        return 52U;
    case 14U:
        return 2U;
    case 15U:
    case 16U:
        return 1U;
    default:
        return 0U;
    }
}
inline bool group_method(std::uint64_t method) noexcept {
    return method == 2U || method == 8U || method == 14U || method == 15U || method == 16U;
}
struct Group {
    bool active = false;
    std::uint64_t offset = 0U;
    std::uint64_t stored = 0U;
    std::uint64_t decoded = 0U;
    std::uint64_t consumed = 0U;
    std::size_t members = 0U;
};
inline void close_group(Group& group) {
    if (group.active) {
        require(group.members >= 2U && group.consumed == group.decoded, Fault::group);
        group = {};
    }
}
struct Totals {
    std::uint64_t cursor = 0U;
    std::uint64_t all_stored = 0U;
    std::uint64_t max_stored = 0U;
};
inline void charge(Price& price, Totals& totals, std::uint64_t stored, std::uint64_t decoded) {
    totals.all_stored += stored;
    totals.max_stored = std::max(totals.max_stored, stored);
    price.decoded = std::max(price.decoded, decoded);
}
inline void read_follower(Cursor& cursor, const Entry& entry, Group& group, Price& price, Totals& totals) {
    require(price.version == 16U && group.active && entry.count == 0U && entry.offset == group.offset &&
                entry.stored == group.stored && group.consumed < group.decoded &&
                entry.logical <= group.decoded - group.consumed,
            Fault::group);
    require(cursor.number(4U) == group.consumed, Fault::group);
    group.consumed += entry.logical;
    ++group.members;
    charge(price, totals, group.stored, group.decoded);
}
inline void read_owner(Cursor& cursor, const Entry& entry, Group& group, Price& price, Totals& totals,
                       std::uint64_t logical) {
    close_group(group);
    require(entry.count == 1U && entry.offset == totals.cursor, Fault::entry);
    if (entry.flag == 2U) {
        require(price.version == 16U && cursor.number(4U) == 0U, Fault::group);
        (void)cursor.number(4U);  // Full-group CRC is validated by normal native restores.
    }
    const auto block = read_descriptor(cursor, entry, logical);
    if (entry.flag == 2U) {
        require(block.decoded > entry.logical && group_method(block.method), Fault::group);
        group = {true, entry.offset, entry.stored, block.decoded, entry.logical, 1U};
        ++price.groups;
    } else {
        require(block.decoded == entry.logical, Fault::block);
    }
    const auto prefix = prefix_price(block.method);
    require(prefix <= block.stored, Fault::price);
    price.prefixes += prefix;
    totals.cursor += entry.stored;
    charge(price, totals, entry.stored, block.decoded);
}
inline Price price_archive(View archive, std::span<const Spec> rows) {
    const auto logical = fixture_geometry(rows);
    require(archive.size() >= 24U && archive.size() <= logical + archive_overhead, Fault::extent);
    Cursor footer(archive.last(24U));
    footer.text("SUZF", Fault::framing);
    const auto version = footer.number(4U);
    require(version >= 1U && version <= 16U, Fault::version);
    Price price{};
    price.version = static_cast<std::uint32_t>(version);
    price.complete = archive.size();
    price.payload = footer.number(8U);
    price.index = footer.number(8U);
    require(footer.done() && price.payload <= price.complete - 24U &&
                price.index == price.complete - 24U - price.payload && price.index >= 12U &&
                price.index <= archive_overhead - 24U,
            Fault::framing);
    Cursor cursor(archive.subspan(static_cast<std::size_t>(price.payload), static_cast<std::size_t>(price.index)));
    cursor.text("SUZP", Fault::framing);
    require(cursor.number(4U) == version, Fault::version);
    require(cursor.number(4U) == rows.size(), Fault::entry);
    Group group{};
    Totals totals{};
    for (const auto& row : rows) {
        const auto entry = read_entry(cursor, row, price);
        if (entry.flag == 2U && entry.count == 0U) {
            read_follower(cursor, entry, group, price, totals);
        } else {
            read_owner(cursor, entry, group, price, totals, logical);
        }
    }
    close_group(group);
    require(cursor.done() && totals.cursor == price.payload, Fault::framing);
    const auto admitted = price.index + 24U + price.prefixes;
    price.cold = rows.size() * admitted + totals.all_stored;
    price.cold_max = admitted + totals.max_stored;
    return price;
}

inline void require_profile_price(const Price& independent, const Price& selected, std::size_t arm, bool assessed,
                                  bool exact_independent_bytes) {
    require(arm >= 2U && arm < arm_count && independent.groups == 0U, Fault::budget);
    constexpr std::array<std::uint64_t, 3U> numerators{1U, 5U, 3U};
    constexpr std::array<std::uint64_t, 3U> denominators{1U, 4U, 2U};
    const auto p = arm - 2U;
    if (!assessed || selected.groups == 0U) {
        require(selected == independent && exact_independent_bytes, Fault::budget);
        return;
    }
    require(selected.version == 16U && selected.complete < independent.complete &&
                selected.cold <= numerators[p] * independent.cold / denominators[p] &&
                selected.cold_max <= numerators[p] * independent.cold_max / denominators[p] &&
                selected.decoded <= numerators[p] * independent.decoded / denominators[p] &&
                selected.decoded <= max_role,
            Fault::budget);
}
}  // namespace flitzzip::research::packed_cold_measure

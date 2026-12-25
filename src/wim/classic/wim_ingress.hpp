#pragma once
// Original bounded classic-WIM resource directory ingress.
// Specification: Microsoft Windows Imaging File Format 1.1 (Vista),
// https://www.microsoft.com/en-us/download/details.aspx?id=13096.
// This is a private structural preflight, not a complete WIM reader,
// decoder, cryptographic trust check, or release dependency decision.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <span>
#include <stdexcept>
#include <vector>

namespace flitz::research::wim {
using Byte = std::uint8_t;
using View = std::span<const Byte>;
using Hash = std::array<Byte, 20>;
class Refusal final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};
inline void require(bool ok, const char* reason) {
    if (!ok) throw Refusal(reason);
}
inline std::uint64_t get(View bytes, std::size_t offset, std::size_t n) {
    require(n <= 8 && offset <= bytes.size() && n <= bytes.size() - offset,
            "field bounds");
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < n; ++i)
        value |= std::uint64_t{bytes[offset + i]} << (8U * i);
    return value;
}
struct Range {
    std::uint64_t offset{};
    std::uint64_t size{};
    friend bool operator==(const Range&, const Range&) = default;
};
struct Resource {
    Range stored{};
    std::uint64_t logical{};
    Byte flags{};
    friend bool operator==(const Resource&, const Resource&) = default;
};
struct Entry {
    Resource resource{};
    std::uint16_t part{};
    std::uint32_t refs{};
    Hash hash{};
};
enum class Codec { none, xpress, lzx };
struct Limits {
    std::size_t entries{65536};
    std::size_t chunks{32768};
    std::uint64_t total_chunks{1048576};
    std::uint64_t logical_resource{UINT64_C(1073741824)};
    std::uint64_t logical_total{UINT64_C(1099511627776)};
};
inline void check_limits(const Limits& limits) {
    constexpr Limits hard{};
    require(limits.entries <= hard.entries && limits.chunks <= hard.chunks &&
            limits.total_chunks <= hard.total_chunks &&
            limits.logical_resource <= hard.logical_resource &&
            limits.logical_total <= hard.logical_total,
            "profile hard limit");
}
struct Summary {
    Codec codec{Codec::none};
    std::array<Byte,16> archive_guid{}; // Identity metadata, not trusted authentication.
    std::uint32_t logical_chunk{};
    std::uint32_t image_count{};
    Resource lookup{}, xml{}, boot{};
    std::uint32_t boot_index{};
    std::vector<Entry> entries;
};
inline Resource descriptor(View bytes, std::size_t at) {
    require(at <= bytes.size() && bytes.size() - at >= 24, "descriptor bounds");
    const auto packed = get(bytes, at, 8);
    return {{get(bytes, at + 8, 8), packed & UINT64_C(0x00ffffffffffffff)},
            get(bytes, at + 16, 8), static_cast<Byte>(packed >> 56)};
}
inline bool absent(const Resource& resource) {
    return resource == Resource{};
}
inline View extent(View bytes, const Resource& resource) {
    require(resource.stored.offset >= 208 && resource.stored.offset <= bytes.size()
            && resource.stored.size <= bytes.size() - resource.stored.offset,
            "resource extent");
    require(resource.stored.size != 0 && resource.logical != 0,
            "empty resource");
    return bytes.subspan(static_cast<std::size_t>(resource.stored.offset),
                         static_cast<std::size_t>(resource.stored.size));
}
struct Chunk {
    Range stored{};
    std::uint32_t logical{};
    bool compressed{};
};
inline std::vector<Chunk> chunk_plan(View bytes, const Resource& resource,
                                     Codec codec, std::uint32_t chunk_size,
                                     const Limits& limits) {
    check_limits(limits);
    const auto payload = extent(bytes, resource);
    require(resource.logical <= limits.logical_resource, "logical resource limit");
    require((resource.flags & static_cast<Byte>(~6U)) == 0 &&
            (resource.flags & 4U) != 0, "chunk plan for raw/unsupported resource");
    require((codec == Codec::xpress || codec == Codec::lzx) && chunk_size == 32768,
            "unsupported compression");
    // Classic 32-bit chunk directory only. Larger offset tables need their
    // own compatibility qualification. Bound count before allocation.
    require(resource.logical <= UINT32_MAX, "large chunk directory held");
    const auto count = UINT64_C(1) + (resource.logical - 1) / chunk_size;
    require(count <= limits.chunks, "chunk count limit");
    const auto table_bytes = (count - 1) * 4U;
    require(table_bytes < payload.size(), "chunk table extent");
    const auto data_size = static_cast<std::uint64_t>(payload.size()) - table_bytes;
    std::vector<Chunk> chunks;
    chunks.reserve(static_cast<std::size_t>(count));
    std::uint64_t prior = 0, remaining = resource.logical;
    for (std::uint64_t i = 0; i < count; ++i) {
        const auto next = i + 1 == count
            ? data_size
            : get(payload, static_cast<std::size_t>(i * 4U), 4);
        const auto logical = (std::min)(remaining, std::uint64_t{chunk_size});
        require(next > prior && next <= data_size && next - prior <= logical,
                "invalid chunk extent");
        // extent() bounds table + next within the original physical view.
        chunks.push_back({{resource.stored.offset + table_bytes + prior,
                           next - prior}, static_cast<std::uint32_t>(logical),
                          next - prior < logical});
        prior = next;
        remaining -= logical;
    }
    require(prior == data_size && remaining == 0, "chunk terminal");
    return chunks;
}
inline void validate_resource(View bytes, const Resource& resource,
                              Codec codec, std::uint32_t chunk_size,
                              const Limits& limits) {
    check_limits(limits);
    require((resource.flags & static_cast<Byte>(~6U)) == 0, "unsupported resource flags");
    require(resource.logical <= limits.logical_resource, "logical resource limit");
    (void)extent(bytes, resource);
    if ((resource.flags & 4U) != 0)
        (void)chunk_plan(bytes, resource, codec, chunk_size, limits);
    else require(resource.stored.size == resource.logical, "raw extent mismatch");
}
inline Summary parse(View bytes, const Limits& limits = {}) {
    constexpr std::array<Byte, 8> tag{'M','S','W','I','M',0,0,0};
    check_limits(limits);
    require(bytes.size() >= 208, "short header");
    require(std::equal(tag.begin(), tag.end(), bytes.begin()), "signature");
    require(get(bytes,8,4) == 208 && get(bytes,12,4) == 0x10d00, "classic header profile");
    const auto flags = get(bytes,16,4);
    constexpr std::uint64_t common = 0x04U | 0x80U;
    constexpr std::uint64_t codec_mask = 0x20000U | 0x40000U;
    require((flags & ~(common | 2U | codec_mask)) == 0, "unsupported header flags");
    Summary result;
    std::copy_n(bytes.begin()+24,result.archive_guid.size(),result.archive_guid.begin());
    // Strict initial classic profile holds any nonzero reserved tail; do
    // not infer unknown revision semantics from the fixed header length.
    require(std::all_of(bytes.begin()+148,bytes.begin()+208,[](Byte b){return b==0;}),
            "reserved header bytes held");
    result.logical_chunk = static_cast<std::uint32_t>(get(bytes,20,4));
    if ((flags & 2U) != 0) {
        require((flags & codec_mask) == 0x20000U ||
                (flags & codec_mask) == 0x40000U, "ambiguous compression");
        require(result.logical_chunk == 32768, "unsupported chunk size");
        result.codec = (flags & codec_mask) == 0x20000U ? Codec::xpress : Codec::lzx;
    } else {
        require((flags & codec_mask) == 0 && result.logical_chunk == 0,
                "raw compression flags");
    }
    require(get(bytes,40,2) == 1 && get(bytes,42,2) == 1, "split WIM held");
    result.image_count = static_cast<std::uint32_t>(get(bytes,44,4));
    require(result.image_count != 0 && result.image_count <= limits.entries,
            "image count limit");
    result.lookup = descriptor(bytes,48);
    result.xml = descriptor(bytes,72);
    result.boot = descriptor(bytes,96);
    result.boot_index = static_cast<std::uint32_t>(get(bytes,120,4));
    const auto integrity = descriptor(bytes,124);
    // Initial profile preserves integrity-bearing files for a future admitted
    // verifier rather than silently ignoring their integrity table.
    require(absent(integrity), "integrity table held");
    require(result.lookup.flags == 2 && result.xml.flags == 2,
            "compressed or unknown directory resource held");
    validate_resource(bytes,result.lookup,result.codec,result.logical_chunk,limits);
    validate_resource(bytes,result.xml,result.codec,result.logical_chunk,limits);
    const auto lookup = extent(bytes,result.lookup);
    require(lookup.size() % 50 == 0, "lookup record extent");
    const auto count = lookup.size() / 50;
    require(count >= result.image_count && count <= limits.entries, "lookup count limit");
    result.entries.reserve(count);
    std::vector<Range> ranges{result.lookup.stored,result.xml.stored};
    ranges.reserve(count + 2);
    std::set<Hash> unique_data;
    std::size_t metadata_count = 0;
    require(result.lookup.logical <= limits.logical_total &&
            result.xml.logical <= limits.logical_total-result.lookup.logical,
            "logical total limit");
    // All unique physical directory/lookup entry resources are charged,
    // with the boot metadata descriptor only an explicitly verified alias.
    std::uint64_t logical_total = result.lookup.logical + result.xml.logical;
    std::uint64_t total_chunks = 0;
    bool boot_found = false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto at = i * 50;
        Entry entry;
        entry.resource = descriptor(lookup,at);
        entry.part = static_cast<std::uint16_t>(get(lookup,at+24,2));
        entry.refs = static_cast<std::uint32_t>(get(lookup,at+26,4));
        std::copy_n(lookup.begin()+static_cast<std::ptrdiff_t>(at+30),
                    entry.hash.size(),entry.hash.begin());
        require(entry.part == 1 && entry.refs != 0, "lookup part or references");
        require(std::any_of(entry.hash.begin(),entry.hash.end(),[](Byte b){return b!=0;}),
                "zero lookup hash");
        if ((entry.resource.flags & 4U) != 0) {
            require(entry.resource.logical != 0 && result.logical_chunk != 0,
                    "compressed resource geometry");
            const auto planned = UINT64_C(1) + (entry.resource.logical - 1) / result.logical_chunk;
            require(total_chunks <= limits.total_chunks &&
                    planned <= limits.total_chunks-total_chunks,
                    "aggregate chunk count limit");
            total_chunks += planned;
        }
        validate_resource(bytes,entry.resource,result.codec,result.logical_chunk,limits);
        require(logical_total <= limits.logical_total &&
                entry.resource.logical <= limits.logical_total-logical_total,
                "logical total limit");
        logical_total += entry.resource.logical;
        if ((entry.resource.flags & 2U) != 0) {
            ++metadata_count;
            if (metadata_count == result.boot_index && entry.resource == result.boot)
                boot_found = true;
        } else {
            require(unique_data.insert(entry.hash).second, "duplicate data hash");
        }
        ranges.push_back(entry.resource.stored);
        result.entries.push_back(entry);
    }
    require(metadata_count == result.image_count, "metadata count mismatch");
    if (result.boot_index == 0) require(absent(result.boot),"unexpected boot descriptor");
    else require(result.boot_index <= result.image_count && boot_found,
                 "boot descriptor mismatch");
    std::sort(ranges.begin(),ranges.end(),[](Range a,Range b){return a.offset < b.offset;});
    for (std::size_t i=1;i<ranges.size();++i) {
        const auto prev=ranges[i-1];
        // Every stored range passed extent(), so this sum is bounded by bytes.size().
        require(prev.offset + prev.size <= ranges[i].offset, "overlapping stored ranges");
    }
    return result;
}
} // namespace flitz::research::wim

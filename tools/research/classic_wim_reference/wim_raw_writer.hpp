#pragma once

#include "wim_raw_owned_decode.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <limits>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Original private classic raw WIM writer for one explicitly bounded ASCII
// image. No filesystem, provider API, compression, product-format selection,
// reparse/ADS/ACL/hardlink or multi-image claim. Existing WIM reader is unchanged.
namespace flitz::research::wim {
struct RawWriteEntry {
    std::string path;  // Relative slash-separated ASCII components.
    bool directory{};
    std::array<std::uint64_t, 3> filetimes{};
    View bytes;  // Immutable nonempty regular file body, empty for directory.
};
struct RawWriteImage {
    std::array<Byte, 16> guid{};
    std::string name;
    std::array<std::uint64_t, 3> root_filetimes{};
    std::vector<RawWriteEntry> entries;
};

namespace raw_writer_detail {
using Bytes = std::vector<Byte>;
inline constexpr std::size_t kEntries = 64U;
inline constexpr std::size_t kPath = 512U;
inline constexpr std::size_t kDepth = 32U;
inline constexpr std::uint64_t kFile = 1024U * 1024U;
inline constexpr std::uint64_t kLogical = 16U * 1024U * 1024U;
inline constexpr std::size_t kWire = 16U * 1024U * 1024U + 256U * 1024U;
inline constexpr std::size_t kMetadata = 128U * 1024U;

inline void put(Bytes& out, std::size_t at, std::size_t width, std::uint64_t value) {
    require(width <= 8U && at <= out.size() && width <= out.size() - at, "raw writer field extent");
    require(width == 8U || value < (UINT64_C(1) << (8U * width)), "raw writer field value");
    for (std::size_t i = 0U; i < width; ++i) {
        out[at + i] = static_cast<Byte>(value >> (8U * i));
    }
}
inline void grow(Bytes& out, std::size_t count, std::size_t limit) {
    require(out.size() <= limit && count <= limit - out.size(), "raw writer byte budget");
    out.resize(out.size() + count, 0U);
}
inline std::size_t append(Bytes& out, View body, std::size_t limit) {
    const auto at = out.size();
    require(at <= limit && body.size() <= limit - at, "raw writer byte budget");
    out.insert(out.end(), body.begin(), body.end());
    return at;
}
inline void descriptor(Bytes& out, std::size_t at, Resource resource) {
    put(out, at, 7U, resource.stored.size);
    put(out, at + 7U, 1U, resource.flags);
    put(out, at + 8U, 8U, resource.stored.offset);
    put(out, at + 16U, 8U, resource.logical);
}
inline std::string key(std::string_view path) {
    require(!path.empty() && path.size() <= kPath, "raw writer path extent");
    std::size_t start = 0U, depth = 0U;
    while (start < path.size()) {
        const auto sep = path.find('/', start);
        const auto last = sep == std::string_view::npos ? path.size() : sep;
        const auto part = path.substr(start, last - start);
        require(part.size() <= 127U && raw_metadata_detail::safe_component(part), "raw writer unsafe component");
        require(++depth <= kDepth, "raw writer path depth");
        if (last == path.size()) {
            break;
        }
        start = last + 1U;
        require(start < path.size(), "raw writer empty component");
    }
    return raw_metadata_detail::folded(path);
}
inline bool valid_image_name(std::string_view value) {
    return !value.empty() && value.size() <= 64U && std::ranges::all_of(value, [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' ||
               c == '-';
    });
}
struct Node {
    std::string path;
    std::string name;
    bool directory{};
    std::array<std::uint64_t, 3> times{};
    View bytes;
    Hash hash{};
    std::size_t record{};
    std::vector<std::size_t> children;
};
struct Data {
    View bytes;
    Hash digest{};
    Resource resource{};
    std::uint32_t refs{};
};

inline std::size_t emit_dentry(Bytes& metadata, const Node& node) {
    const auto name_bytes = 2U * node.name.size();
    const auto used = 104U + name_bytes;
    const auto length = (used + 7U) & ~std::size_t{7U};
    const auto at = metadata.size();
    grow(metadata, length, kMetadata);
    put(metadata, at, 8U, length);
    put(metadata, at + 8U, 4U, node.directory ? 16U : 32U);
    put(metadata, at + 12U, 4U, UINT32_MAX);
    for (std::size_t i = 0U; i < node.times.size(); ++i) {
        put(metadata, at + 40U + 8U * i, 8U, node.times[i]);
    }
    std::copy(node.hash.begin(), node.hash.end(), metadata.begin() + static_cast<std::ptrdiff_t>(at + 64U));
    put(metadata, at + 100U, 2U, name_bytes);
    for (std::size_t i = 0U; i < node.name.size(); ++i) {
        put(metadata, at + 102U + 2U * i, 2U, static_cast<unsigned char>(node.name[i]));
    }
    return at;
}
inline std::string hex32(std::uint32_t value) {
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string result = "0x00000000";
    for (unsigned int i = 0U; i < 8U; ++i) {
        result[9U - i] = digits[(value >> (4U * i)) & 15U];
    }
    return result;
}
inline std::string xml_time(std::string_view element, std::uint64_t value) {
    std::string out = "<" + std::string(element) + "><HIGHPART>" + hex32(static_cast<std::uint32_t>(value >> 32U));
    out += "</HIGHPART><LOWPART>" + hex32(static_cast<std::uint32_t>(value)) + "</LOWPART></";
    return out + std::string(element) + ">";
}
inline Bytes xml_resource(std::string_view name, std::size_t directories, std::size_t files, std::uint64_t logical,
                          std::array<std::uint64_t, 3> root, std::size_t prefix) {
    std::string ascii = "<WIM><IMAGE INDEX=\"1\"><NAME>" + std::string(name) + "</NAME><DIRCOUNT>" +
                        std::to_string(directories) + "</DIRCOUNT><FILECOUNT>" + std::to_string(files) +
                        "</FILECOUNT><TOTALBYTES>" + std::to_string(logical) +
                        "</TOTALBYTES><HARDLINKBYTES>0</HARDLINKBYTES>";
    ascii += xml_time("CREATIONTIME", root[0]) + xml_time("LASTMODIFICATIONTIME", root[2]) + "</IMAGE><TOTALBYTES>" +
             std::to_string(prefix) + "</TOTALBYTES></WIM>";
    Bytes out{255U, 254U};
    for (const char c : ascii) {
        out.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
        out.push_back(0U);
    }
    require(out.size() <= 4096U, "raw writer XML budget");
    return out;
}
inline void lookup_row(Bytes& out, Resource resource, std::uint32_t refs, const Hash& hash) {
    require(refs != 0U && !raw_metadata_detail::zero(hash), "raw writer lookup identity");
    const auto at = out.size();
    grow(out, 50U, kWire);
    descriptor(out, at, resource);
    put(out, at + 24U, 2U, 1U);
    put(out, at + 26U, 4U, refs);
    std::copy(hash.begin(), hash.end(), out.begin() + static_cast<std::ptrdiff_t>(at + 30U));
}
}  // namespace raw_writer_detail

[[nodiscard]] inline std::vector<Byte> write_raw_image(const RawWriteImage& image) {
    using namespace raw_writer_detail;
    require(!image.entries.empty() && image.entries.size() <= kEntries, "raw writer entry budget");
    require(!raw_metadata_detail::zero(image.guid) && valid_image_name(image.name), "raw writer image identity");
    // All source views remain immutable and caller-owned through this function.
    // Sort explicit relative paths to obtain deterministic parent-before-child
    // order independently of caller row order.
    std::vector<const RawWriteEntry*> ordered;
    ordered.reserve(image.entries.size());
    std::set<std::string> aliases;
    for (const auto& entry : image.entries) {
        require(aliases.insert(key(entry.path)).second, "raw writer path alias");
        require(entry.directory ? entry.bytes.empty() : (!entry.bytes.empty() && entry.bytes.size() <= kFile),
                "raw writer entry body profile");
        ordered.push_back(&entry);
    }
    std::ranges::sort(ordered, {}, [](const RawWriteEntry* entry) -> const std::string& { return entry->path; });
    std::vector<Node> nodes;
    nodes.reserve(ordered.size() + 1U);
    nodes.push_back(Node{.path = "",
                         .name = "",
                         .directory = true,
                         .times = image.root_filetimes,
                         .bytes = {},
                         .hash = {},
                         .record = 0U,
                         .children = {}});
    std::map<std::string, std::size_t> paths{{"", 0U}};
    std::uint64_t logical = 0U;
    std::size_t directories = 1U, files = 0U;
    std::map<Hash, std::size_t> hashes;
    std::vector<Data> data;
    for (const auto* entry : ordered) {
        const auto at = entry->path.rfind('/');
        const auto parent = at == std::string::npos ? std::string{} : entry->path.substr(0U, at);
        const auto name = at == std::string::npos ? entry->path : entry->path.substr(at + 1U);
        const auto where = paths.find(parent);
        require(where != paths.end() && nodes[where->second].directory, "raw writer missing parent directory");
        // Parent equality is exact; folded path aliases were refused in the complete preflight.
        const auto own = nodes.size();
        require(paths.emplace(entry->path, own).second, "raw writer duplicate path");
        nodes[where->second].children.push_back(own);
        Node node{.path = entry->path,
                  .name = name,
                  .directory = entry->directory,
                  .times = entry->filetimes,
                  .bytes = entry->bytes,
                  .hash = {},
                  .record = 0U,
                  .children = {}};
        if (node.directory) {
            ++directories;
        } else {
            ++files;
            require(logical <= kLogical && node.bytes.size() <= kLogical - logical, "raw writer logical budget");
            logical += node.bytes.size();
            node.hash = legacy_sha1(node.bytes);
            require(!raw_metadata_detail::zero(node.hash), "raw writer zero digest");
            const auto prior = hashes.find(node.hash);
            if (prior != hashes.end()) {
                auto& item = data[prior->second];
                require(std::ranges::equal(item.bytes, node.bytes), "raw writer digest collision");
                ++item.refs;
            } else {
                hashes.emplace(node.hash, data.size());
                data.push_back(Data{.bytes = node.bytes, .digest = node.hash, .resource = {}, .refs = 1U});
            }
        }
        nodes.push_back(std::move(node));
    }
    Bytes metadata(8U, 0U);
    put(metadata, 0U, 4U, 8U);
    nodes.front().record = emit_dentry(metadata, nodes.front());
    grow(metadata, 8U, kMetadata);
    for (auto& node : nodes) {
        if (!node.directory) {
            continue;
        }
        put(metadata, node.record + 16U, 8U, metadata.size());
        for (const auto child : node.children) {
            nodes[child].record = emit_dentry(metadata, nodes[child]);
        }
        grow(metadata, 8U, kMetadata);
    }
    Bytes archive(208U, 0U);
    constexpr std::array<Byte, 8> tag{'M', 'S', 'W', 'I', 'M', 0U, 0U, 0U};
    std::copy(tag.begin(), tag.end(), archive.begin());
    put(archive, 8U, 4U, 208U);
    put(archive, 12U, 4U, 0x10d00U);
    put(archive, 16U, 4U, 0x80U);
    std::copy(image.guid.begin(), image.guid.end(), archive.begin() + 24);
    put(archive, 40U, 2U, 1U);
    put(archive, 42U, 2U, 1U);
    put(archive, 44U, 4U, 1U);
    for (auto& item : data) {
        const auto at = append(archive, item.bytes, kWire);
        item.resource = Resource{{at, item.bytes.size()}, item.bytes.size(), 0U};
    }
    const auto metadata_at = append(archive, metadata, kWire);
    const auto metadata_resource = Resource{{metadata_at, metadata.size()}, metadata.size(), 2U};
    const auto lookup_at = archive.size();
    lookup_row(archive, metadata_resource, 1U, legacy_sha1(metadata));
    for (const auto& item : data) {
        lookup_row(archive, item.resource, item.refs, item.digest);
    }
    const auto lookup_bytes = archive.size() - lookup_at;
    descriptor(archive, 48U, Resource{{lookup_at, lookup_bytes}, lookup_bytes, 2U});
    const auto xml_at = archive.size();
    const auto xml = xml_resource(image.name, directories, files, logical, image.root_filetimes, xml_at);
    append(archive, xml, kWire);
    descriptor(archive, 72U, Resource{{xml_at, xml.size()}, xml.size(), 2U});
    // Independent readback remains the caller's acceptance gate; this function
    // only returns complete owned bytes and does not publish on the filesystem.
    return archive;
}

}  // namespace flitz::research::wim

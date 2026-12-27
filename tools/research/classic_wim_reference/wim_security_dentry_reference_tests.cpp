// Original independent bounded WIM security-index census controls.
#include "wim_security_dentry_references.hpp"
#include "wim_security_dentry_reference_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace w = flitz::research::wim;
namespace {
using Bytes = std::vector<w::Byte>;

void require(bool accepted) {
    if (!accepted)
        throw std::runtime_error("security dentry fixture");
}

unsigned nibble(char value) {
    if (value >= '0' && value <= '9')
        return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f')
        return static_cast<unsigned>(value - 'a') + 10U;
    throw std::runtime_error("security dentry hex");
}

Bytes unhex(std::string_view text) {
    require(text.size() % 2U == 0U && text.size() / 2U <= w::kSecurityPrefixMetadataBytes);
    Bytes value(text.size() / 2U);
    for (std::size_t i = 0U; i < value.size(); ++i)
        value[i] = static_cast<w::Byte>((nibble(text[i * 2U]) << 4U) | nibble(text[i * 2U + 1U]));
    return value;
}

void put(Bytes& body, std::size_t at, std::size_t width, std::uint64_t value) {
    require(width > 0U && width <= 8U && at <= body.size() && width <= body.size() - at);
    for (std::size_t i = 0U; i < width; ++i)
        body[at + i] = static_cast<w::Byte>(value >> (i * 8U));
}

bool digest_matches(w::View body, std::string_view legacy) {
    const auto expected = unhex(legacy);
    const auto actual = w::legacy_sha1(body);
    return std::ranges::equal(expected, actual);
}

using wim_security_reference_fixture::Case;
using wim_security_reference_fixture::kCases;

struct Mutation {
    std::size_t role, offset;
    std::string_view replacement, legacy, predicate;
};
constexpr std::array<Mutation, 23U> kMutations{{
    {0U, 20U, "00000000", "1fa2ce6519f5ccde33a4c8c3e7712b013b5c83f4", "security dentry reference index"},
    {1U, 132U, "01000000", "e8dba2869ba57ef507b0ef9d8a77de6ccd70c449", "security dentry reference index"},
    {2U, 340U, "02000000", "03dad50e4854574c0f5184410a18b950160a3981", "security dentry reference index"},
    {2U, 452U, "feffffff", "83ade58a368fd0f0ef2125e796d10239fd9fa56c", "security dentry reference index"},
    {5U, 7924U, "80000000", "1a5245498af90f0bdcf3c30eaf456aaa26d54cbe", "security dentry reference index"},
    {5U, 7700U, "feffffff", "be2a6d3d3f9c934f2f4f93d567b72d19d017ea9a", "security dentry reference index"},
    {2U, 232U, "d000000000000000", "a6da56ee1f9c32ed1e13aa79e262cee648df7201", "security dentry directory geometry"},
    {2U, 232U, "0000000000000000", "64fc092eabb4064547fc080c42ea1c67237a88af", "security dentry directory geometry"},
    {2U, 232U, "4901000000000000", "703de2df8e9292274e1821aab6138ca15b3cba45", "security dentry directory geometry"},
    {2U, 232U, "d800000000000000", "081a0725a8818bc6dd0e88ee6b5914b2039044c7", "security dentry child reuse"},
    {2U, 456U, "3002000000000000", "b59524a5e808c6c4967d1aeac64de8058cf0a8a5", "security dentry file child"},
    {2U, 344U, "4801000000000000", "74088b35264c2e3fa87d04364b8b3ce221957dc1", "security dentry child reuse"},
    {2U, 344U, "5001000000000000", "8bfcf9b8d418c9b1df498f5221dc008cd868a2c4", "security dentry list overlap"},
    {2U, 224U, "20000000", "3ae2bc0d55411d1654ecc8c4377f1ff702243469", "security dentry root shape"},
    {2U, 504U, "0000000000000000000000000000000000000000", "581e6c3b8566ca1aa3d3a4108b79af1e5a0ae402",
     "security dentry file hash"},
    {2U, 536U, "0100", "51d92a30d55ab5b2b13c4f6e2e48a2421190a69a", "security dentry named streams"},
    {2U, 528U, "0100000000000000", "fd3cb05bf306712074cf42bb7eef6f9bd679e7df", "security dentry hardlink/reparse"},
    {2U, 464U, "01", "bd4be6ec9401e94d836e9a0d0a3168c3dea93889", "security dentry reserved"},
    {2U, 448U, "21000000", "54b763b4c1cf39d2bbcf774c480c481eb2c31746", "security dentry attributes"},
    {2U, 542U, "44", "09fda212eb5b981652c821af1d4d0bfd48cb0fdb", "security dentry sibling alias"},
    {2U, 542U, "3a", "71eaf5a21ecff5583c4b08c641d344c2f60b55a6", "security dentry unsafe name"},
    {2U, 551U, "01", "a92cec12de734f51bc369ac8b2b8b62b827dffaa", "security dentry padding"},
    {2U, 544U, "01", "4bd6897c786687b8940388f600ad4a782cb62ce2", "raw name terminator"},
}};

void refuses(w::View body, std::string_view predicate, std::size_t& count,
             const w::SecurityDentryReferenceBudget& policy = {}) {
    try {
        static_cast<void>(w::observe_security_dentry_references(body, policy));
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == predicate);
        ++count;
        return;
    }
    throw std::runtime_error("security dentry expected refusal");
}

void old_refuses(w::View body, std::string_view predicate, std::size_t& count) {
    try {
        static_cast<void>(w::raw_metadata_detail::walk_inventory({}, {}, body, {}));
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == predicate);
        ++count;
        return;
    }
    throw std::runtime_error("old raw security gate");
}

void observe_case(const Case& fixture, const Bytes& body) {
    require(digest_matches(body, fixture.legacy) && body.size() == fixture.table + 352U);
    const auto observed = w::observe_security_dentry_references(body);
    require(observed.table_bytes == fixture.table && observed.descriptor_count == fixture.count &&
            observed.records == 3U && observed.directories == 2U && observed.files == 1U &&
            observed.maximum_record_depth == 1U && observed.retained_path_charge == 12U &&
            observed.absent == fixture.absent && observed.used == fixture.used && observed.unused == fixture.unused &&
            observed.metadata_consistency == w::legacy_sha1(body) &&
            observed.table_consistency == w::legacy_sha1(w::View(body).first(fixture.table)));
    std::array<std::size_t, w::kSecurityPrefixEntries> expected{};
    for (const auto index : fixture.indices)
        if (index != UINT32_MAX)
            ++expected[index];
    require(observed.references == expected);
}

Bytes record(std::string_view name, bool directory, std::uint64_t child) {
    const auto length = (104U + 2U * name.size() + 7U) & ~std::size_t{7U};
    Bytes value(length);
    put(value, 0U, 8U, length);
    put(value, 8U, 4U, directory ? 16U : 32U);
    put(value, 12U, 4U, 0U);
    put(value, 16U, 8U, child);
    if (!directory) {
        const auto hash = unhex("a9993e364706816aba3e25717850c26c9cd0d89d");
        std::ranges::copy(hash, value.begin() + 64);
    }
    put(value, 100U, 2U, 2U * name.size());
    for (std::size_t i = 0U; i < name.size(); ++i)
        put(value, 102U + 2U * i, 2U, static_cast<unsigned char>(name[i]));
    return value;
}

Bytes boundary(std::size_t records) {
    require(records == 16384U || records == 16385U);
    const auto one = unhex(kCases[1U].body);
    Bytes result(one.begin(), one.begin() + 120);
    const auto root = record("", true, 232U);
    result.insert(result.end(), root.begin(), root.end());
    result.resize(result.size() + 8U, 0U);
    for (std::size_t i = 0U; i + 1U < records; ++i) {
        auto digits = std::to_string(i);
        require(digits.size() <= 5U);
        const auto name = "f" + std::string(5U - digits.size(), '0') + digits;
        const auto file = record(name, false, 0U);
        require(file.size() == 120U);
        result.insert(result.end(), file.begin(), file.end());
    }
    result.resize(result.size() + 8U, 0U);
    return result;
}
}  // namespace

int main() {
    std::array<Bytes, kCases.size()> bodies{};
    std::size_t old_refusals = 0U;
    for (std::size_t i = 0U; i < kCases.size(); ++i) {
        bodies[i] = unhex(kCases[i].body);
        observe_case(kCases[i], bodies[i]);
        if (i != 0U)
            old_refuses(bodies[i], "raw security table held", old_refusals);
    }
    {
        const auto data_hash = w::legacy_sha1(unhex("616263"));
        std::map<w::Hash, w::raw_metadata_detail::Data> data;
        data.emplace(data_hash, w::raw_metadata_detail::Data{w::Resource{{0U, 3U}, 3U, 0U}, 1U, 0U});
        const auto old = w::raw_metadata_detail::walk_inventory({}, std::move(data), bodies[0U], {});
        require(old.nodes.size() == 3U && old.output_bytes == 3U);
        auto changed = bodies[0U];
        put(changed, 20U, 4U, 0U);
        old_refuses(changed, "raw security reference held", old_refusals);
    }
    std::size_t refusals = 0U;
    for (const auto& mutation : kMutations) {
        auto body = bodies[mutation.role];
        const auto replacement = unhex(mutation.replacement);
        require(mutation.offset <= body.size() && replacement.size() <= body.size() - mutation.offset);
        std::ranges::copy(replacement, body.begin() + static_cast<std::ptrdiff_t>(mutation.offset));
        require(digest_matches(body, mutation.legacy));
        refuses(body, mutation.predicate, refusals);
    }
    {
        auto body = bodies[2U];
        body.resize(body.size() + 8U, 0U);
        require(digest_matches(body, "f6afcaf751ef38ca00d283c3e9ec901d1099f869"));
        refuses(body, "security dentry metadata closure", refusals);
        body = bodies[2U];
        body.resize(body.size() - 8U);
        require(digest_matches(body, "125d8ebf349ec200c397667c28fd877b0ba9b670"));
        refuses(body, "security dentry directory geometry", refusals);
    }
    std::size_t budget_refusals = 0U;
    refuses(bodies[2U], "security dentry child limit", budget_refusals, {.records = 2U});
    refuses(bodies[2U], "security dentry child limit", budget_refusals, {.depth = 0U});
    refuses(bodies[2U], "security dentry name extent", budget_refusals, {.name_bytes = 0U});
    refuses(bodies[2U], "security dentry path extent", budget_refusals, {.path_bytes = 0U});
    refuses(bodies[2U], "security dentry retained path limit", budget_refusals, {.retained_path_bytes = 11U});
    refuses(bodies[2U], "security dentry budget", budget_refusals, {.records = 16385U});
    {
        const auto body = boundary(16384U);
        require(body.size() == 1966200U && digest_matches(body, "e3f51fa440795854153c06733d63768d00ebd6b0"));
        const auto result = w::observe_security_dentry_references(body);
        require(result.records == 16384U && result.directories == 1U && result.files == 16383U &&
                result.references[0U] == 16384U && result.used == 1U && result.unused == 0U && result.absent == 0U &&
                result.maximum_record_depth == 1U && result.retained_path_charge == 589788U);
    }
    std::size_t boundary_refusals = 0U;
    {
        const auto body = boundary(16385U);
        require(body.size() == 1966320U && digest_matches(body, "ef2246be338857b09a46bff478180f170bdbc0f2"));
        refuses(body, "security dentry record limit", boundary_refusals);
    }
    require(refusals == 25U && budget_refusals == 6U && boundary_refusals == 1U && old_refusals == 6U);
    std::puts("WIM_SECURITY_DENTRY_REFERENCES_R1=PASS neutral=6 max_records=16384 max_table_entries=128 "
              "directed_refusals=25 budget_refusals=6 boundary_refusals=1 old_positive=1 old_refusals=6 "
              "metadata_only=YES data_proof=NO acl_apply=NO output=NO");
    return 0;
}

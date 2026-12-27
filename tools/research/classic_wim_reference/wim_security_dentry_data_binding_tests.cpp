#include "wim_security_dentry_reference_fixture.hpp"
#include "wim_security_dentry_references.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace w = flitz::research::wim;
namespace f = wim_security_reference_fixture;
namespace {
using Bytes = std::vector<w::Byte>;

void require(bool accepted, std::string_view phase) {
    if (!accepted)
        throw std::runtime_error(std::string("security dentry data relation control failed: ") + std::string(phase));
}

Bytes unhex(std::string_view text) {
    const auto digit = [](char c) -> unsigned {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        if (c >= 'a' && c <= 'f')
            return static_cast<unsigned>(c - 'a') + 10U;
        throw std::runtime_error("security dentry fixture hex");
    };
    require(text.size() % 2U == 0U, "hex extent");
    Bytes out(text.size() / 2U);
    for (std::size_t n = 0U; n < out.size(); ++n)
        out[n] = static_cast<w::Byte>((digit(text[2U * n]) << 4U) | digit(text[2U * n + 1U]));
    return out;
}

void put(Bytes& body, std::size_t offset, std::size_t width, std::uint64_t value) {
    require(width <= 8U && offset <= body.size() && width <= body.size() - offset, "field extent");
    for (std::size_t n = 0U; n < width; ++n)
        body[offset + n] = static_cast<w::Byte>(value >> (8U * n));
}

w::Hash digest(std::string_view hex) {
    const auto raw = unhex(hex);
    w::Hash hash{};
    require(raw.size() == hash.size(), "hash extent");
    std::ranges::copy(raw, hash.begin());
    return hash;
}

w::Entry data_entry(w::Hash hash, std::uint32_t refs = 1U) {
    return {w::Resource{{208U, 3U}, 3U, 0U}, 1U, refs, hash};
}

Bytes record(std::string_view name, bool directory, std::uint64_t child, const w::Hash& hash = {}) {
    const auto extent = (104U + 2U * name.size() + 7U) & ~std::size_t{7U};
    Bytes value(extent);
    put(value, 0U, 8U, extent);
    put(value, 8U, 4U, directory ? 16U : 32U);
    put(value, 12U, 4U, 0U);
    put(value, 16U, 8U, child);
    if (!directory)
        std::ranges::copy(hash, value.begin() + 64);
    put(value, 100U, 2U, 2U * name.size());
    for (std::size_t n = 0U; n < name.size(); ++n)
        put(value, 102U + 2U * n, 2U, static_cast<unsigned char>(name[n]));
    return value;
}

void append(Bytes& body, const Bytes& part) {
    body.insert(body.end(), part.begin(), part.end());
}

Bytes file_list(std::size_t count, const w::Hash& first, const w::Hash& last) {
    require(count >= 1U && count <= 16384U, "list count");
    const auto original = unhex(f::kCases[1U].body);
    Bytes value(original.begin(), original.begin() + 120);
    append(value, record("", true, 232U));
    value.resize(value.size() + 8U, 0U);
    for (std::size_t n = 0U; n < count; ++n) {
        const auto digits = std::to_string(n);
        const auto name = "f" + std::string(5U - digits.size(), '0') + digits;
        append(value, record(name, false, 0U, n + 1U == count ? last : first));
    }
    value.resize(value.size() + 8U, 0U);
    require(value.size() == 240U + count * 120U, "list extent");
    return value;
}

Bytes directory_only() {
    const auto original = unhex(f::kCases[1U].body);
    Bytes value(original.begin(), original.begin() + 120);
    append(value, record("", true, 232U));
    value.resize(value.size() + 8U, 0U);
    append(value, record("d", true, 352U));
    value.resize(value.size() + 16U, 0U);
    require(value.size() == 360U, "directory-only extent");
    return value;
}

void require_bound(w::View body, std::span<const w::Entry> entries, std::size_t records, std::size_t files,
                   std::uint64_t unique, std::uint64_t expanded, const w::SecurityReferenceDataBudget& policy = {}) {
    const auto observed = w::bind_security_dentry_data_references(body, entries, policy);
    const auto structural = w::observe_security_dentry_references(body, policy.dentry);
    require(observed.metadata.table_bytes == structural.table_bytes &&
                observed.metadata.descriptor_count == structural.descriptor_count &&
                observed.metadata.records == structural.records &&
                observed.metadata.directories == structural.directories &&
                observed.metadata.files == structural.files && observed.metadata.absent == structural.absent &&
                observed.metadata.used == structural.used && observed.metadata.unused == structural.unused &&
                observed.metadata.maximum_record_depth == structural.maximum_record_depth &&
                observed.metadata.retained_path_charge == structural.retained_path_charge &&
                observed.metadata.references == structural.references &&
                observed.metadata.table_consistency == structural.table_consistency &&
                observed.metadata.metadata_consistency == structural.metadata_consistency &&
                observed.metadata.records == records && observed.metadata.files == files &&
                observed.metadata.directories == records - files && observed.unique_data_resources == entries.size() &&
                observed.data_references == files && observed.unique_logical_bytes == unique &&
                observed.expanded_logical_bytes == expanded,
            "bound receipt");
}

void refuses(w::View body, std::span<const w::Entry> entries, std::string_view predicate, std::size_t& count,
             const w::SecurityReferenceDataBudget& policy = {}) {
    try {
        static_cast<void>(w::bind_security_dentry_data_references(body, entries, policy));
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == predicate, predicate);
        ++count;
        return;
    }
    throw std::runtime_error(std::string("security dentry data relation not refused: ") + std::string(predicate));
}
}  // namespace

int main() {
    const auto abc = digest("a9993e364706816aba3e25717850c26c9cd0d89d");
    const auto xyz = digest("66b27417d37e024c46526c2f6d358a754fc552f3");
    const auto row = data_entry(abc);
    auto distinct = data_entry(xyz);
    distinct.resource.stored.offset = 224U;
    require(w::legacy_sha1(unhex("616263")) == abc && w::legacy_sha1(unhex("78797a")) == xyz, "neutral data hashes");
    const std::array one{row};
    std::array<Bytes, f::kCases.size()> prior{};
    for (std::size_t i = 0U; i < prior.size(); ++i) {
        prior[i] = unhex(f::kCases[i].body);
        require(w::legacy_sha1(prior[i]) == digest(f::kCases[i].legacy), "prior literal");
        require_bound(prior[i], one, 3U, 1U, 3U, 3U);
    }
    auto packed = row;
    packed.resource.flags = 4U;
    packed.resource.stored.size = 2U;
    require_bound(prior[1U], std::array{packed}, 3U, 1U, 3U, 3U);
    const auto shared = file_list(2U, abc, abc);
    require(w::legacy_sha1(shared) == digest("7eebfc1412a55c741415051508519aa9bb77f2df"), "shared neutral body");
    require_bound(shared, std::array{data_entry(abc, 2U)}, 3U, 2U, 3U, 6U);
    const auto two = file_list(2U, abc, xyz);
    require(w::legacy_sha1(two) == digest("f32acdf0e9f42df83477b3d8b2f7ba42a6b7e515"), "two neutral body");
    require_bound(two, std::array{row, distinct}, 3U, 2U, 6U, 6U);
    const auto maximum = file_list(16383U, abc, abc);
    require(w::legacy_sha1(maximum) == digest("e3f51fa440795854153c06733d63768d00ebd6b0"), "maximum neutral body");
    require_bound(maximum, std::array{data_entry(abc, 16383U)}, 16384U, 16383U, 3U, 49149U);
    const auto directories = directory_only();
    require(w::legacy_sha1(directories) == digest("fc770c827c82af12c8456f774106953376592a39"),
            "directories neutral body");
    require_bound(directories, {}, 2U, 0U, 0U, 0U);
    w::SecurityReferenceDataBudget exact;
    exact.unique_resources = 1U;
    exact.unique_logical_bytes = 3U;
    exact.expanded_logical_bytes = 3U;
    require_bound(prior[1U], one, 3U, 1U, 3U, 3U, exact);

    std::size_t bad_data = 0U;
    refuses(prior[1U], {}, "security dentry data hash missing", bad_data);
    refuses(prior[1U], std::array{distinct}, "security dentry data hash missing", bad_data);
    refuses(prior[1U], std::array{data_entry(abc, 2U)}, "security dentry data reference closure", bad_data);
    refuses(prior[1U], std::array{data_entry(abc, 0U)}, "security dentry data entry", bad_data);
    auto invalid = row;
    invalid.part = 2U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    for (auto flag : {2U, 6U, 8U}) {
        invalid = row;
        invalid.resource.flags = static_cast<w::Byte>(flag);
        refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    }
    invalid = row;
    invalid.hash = {};
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    invalid = row;
    invalid.resource.logical = 0U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    invalid = row;
    invalid.resource.stored.size = 0U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    invalid = row;
    invalid.resource.logical = w::kSecurityReferenceResourceBytes + 1U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    invalid = row;
    invalid.resource.stored.offset = 207U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    invalid = row;
    invalid.resource.stored.offset = w::kSecurityReferenceSourceBytes - 2U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    invalid = row;
    invalid.resource.stored.size = 2U;
    refuses(prior[1U], std::array{invalid}, "security dentry data entry", bad_data);
    refuses(prior[1U], std::array{row, row}, "security dentry duplicate data hash", bad_data);
    refuses(prior[1U], std::array{row, distinct}, "security dentry data reference closure", bad_data);
    refuses(shared, one, "security dentry data reference limit", bad_data);
    refuses(shared, std::array{data_entry(abc, 3U)}, "security dentry data reference closure", bad_data);
    refuses(two, one, "security dentry data hash missing", bad_data);
    refuses(directories, one, "security dentry data reference closure", bad_data);

    std::size_t bad_budget = 0U;
    const std::vector<w::Entry> excess(w::kSecurityReferenceDataEntries + 1U, row);
    refuses(prior[1U], excess, "security dentry data lookup limit", bad_budget);
    auto narrowed = exact;
    narrowed.unique_resources = 0U;
    refuses(prior[1U], one, "security dentry data lookup limit", bad_budget, narrowed);
    narrowed = exact;
    narrowed.unique_logical_bytes = 2U;
    refuses(prior[1U], one, "security dentry unique logical limit", bad_budget, narrowed);
    narrowed = exact;
    narrowed.expanded_logical_bytes = 2U;
    refuses(prior[1U], one, "security dentry expanded logical limit", bad_budget, narrowed);
    narrowed = {};
    narrowed.expanded_logical_bytes = 5U;
    refuses(shared, std::array{data_entry(abc, 2U)}, "security dentry expanded logical limit", bad_budget, narrowed);
    narrowed = {};
    narrowed.expanded_logical_bytes = w::kSecurityReferenceExpandedBytes + 1U;
    refuses(prior[1U], one, "security dentry data budget", bad_budget, narrowed);
    narrowed = {};
    narrowed.unique_logical_bytes = w::kSecurityReferenceSourceBytes + 1U;
    refuses(prior[1U], one, "security dentry data budget", bad_budget, narrowed);
    narrowed = {};
    narrowed.unique_resources = w::kSecurityReferenceDataEntries + 1U;
    refuses(prior[1U], one, "security dentry data budget", bad_budget, narrowed);
    narrowed = {};
    narrowed.dentry.records = 16385U;
    refuses(prior[1U], one, "security dentry budget", bad_budget, narrowed);
    const auto excess_records = file_list(16384U, abc, abc);
    require(w::legacy_sha1(excess_records) == digest("ef2246be338857b09a46bff478180f170bdbc0f2"),
            "excess_records neutral body");
    refuses(excess_records, std::array{data_entry(abc, 16384U)}, "security dentry record limit", bad_budget);

    std::size_t bad_structure = 0U;
    auto malformed = prior[1U];
    put(malformed, f::kCases[1U].table + 12U, 4U, f::kCases[1U].count);
    refuses(malformed, one, "security dentry reference index", bad_structure);
    malformed = prior[1U];
    put(malformed, 4U, 4U, 129U);
    refuses(malformed, one, "security prefix count", bad_structure);
    malformed = shared;
    std::fill_n(malformed.begin() + 232 + 64, 20U, w::Byte{});
    refuses(malformed, std::array{data_entry(abc, 2U)}, "security dentry file hash", bad_structure);
    malformed = shared;
    put(malformed, 232U + 24U, 1U, 1U);
    refuses(malformed, std::array{data_entry(abc, 2U)}, "security dentry reserved", bad_structure);

    require(bad_data == 21U && bad_budget == 10U && bad_structure == 4U, "control counts");
    std::puts("WIM_SECURITY_DENTRY_DATA_BINDING_R1=PASS prior=6 extra=6 data_refused=21 budget_refused=10 "
              "structure_refused=4 max_records=16384 max_references=16383 max_expanded=49149 "
              "same_metadata=YES payload_body=NO output=NO acl=NO native=NO");
}

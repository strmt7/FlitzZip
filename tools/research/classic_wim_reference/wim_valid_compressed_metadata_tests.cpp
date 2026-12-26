// Original private valid compressed metadata comparator. No candidate output,
// filesystem, native provider, production encoder, default or legacy change.
#include "../../../tests/cpp/wim_valid_compressed_metadata_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>

namespace w = flitz::research::wim;
namespace f = flitz::research::wim_valid_compressed_metadata_fixture;
namespace u = flitz::research::wim_streamed_unicode_fixture;

namespace {
bool component(std::string_view name) {
    // Exact previously used portable directed comparison, not Windows ordinal data.
    return name != "blocked.txt" && name != "COM\xc2\xb9";
}
char16_t fold(char16_t c) {
    if (c >= u'a' && c <= u'z')
        return static_cast<char16_t>(c - u'a' + u'A');
    return c == u'\u00e9' ? u'\u00c9' : c;
}
int compare(std::u16string_view a, std::u16string_view b) {
    const auto count = (std::min)(a.size(), b.size());
    for (std::size_t i = 0U; i < count; ++i) {
        const auto x = fold(a[i]), y = fold(b[i]);
        if (x != y)
            return x < y ? -1 : 1;
    }
    return a.size() == b.size() ? 0 : (a.size() < b.size() ? -1 : 1);
}
constexpr w::RawMetadataProfile unicode{w::RawMetadataProfileKind::unicode_names_and_empty_files, component, compare};
constexpr w::RawMetadataProfile ascii{};
struct Counts {
    std::size_t reads{}, decoder{}, decoded{}, checkpoints{}, pins{};
};
struct Totals {
    std::size_t positives{}, direct_decodes{}, inventory_decodes{}, refusals{}, decoder_refusals{},
        verified_before_refusal{};
};

w::ClassicStreamedInventory verify(w::View archive, w::View expected_metadata, const w::RawMetadataProfile& profile,
                                   Counts& counts) {
    auto work = std::make_unique<w::ClassicStreamedInventoryScratch>();
    return w::verify_classic_streamed_inventory(
        archive.size(), *work,
        [&](std::uint64_t at, std::span<w::Byte> out) {
            f::need(at <= archive.size() && out.size() <= archive.size() - static_cast<std::size_t>(at) &&
                    !out.empty() && out.size() <= 65536U);
            ++counts.reads;
            std::ranges::copy(archive.subspan(static_cast<std::size_t>(at), out.size()), out.begin());
            return out.size();
        },
        [&](w::Codec codec, w::View input, std::span<w::Byte> out) {
            ++counts.decoder;
            f::need(codec == w::Codec::lzx && out.size() == f::kMetadataBytes &&
                    expected_metadata.size() == out.size() && input.size() < out.size());
            // The test observes the decoder's private-window refusal without
            // granting it a caller output. No partially decoded destination.
            std::ranges::fill(out, w::Byte{0xa5U});
            const auto result = w::lzx32::decode_window(input, out);
            if (!result) {
                f::need(result.written == 0U && std::ranges::all_of(out, [](auto b) { return b == 0xa5U; }));
                return false;
            }
            f::need(result.written == out.size() && std::ranges::equal(out, expected_metadata));
            ++counts.decoded;
            return true;
        },
        [&] { ++counts.checkpoints; },
        [&] {
            ++counts.pins;
            return true;
        },
        {}, profile);
}
void equal_node(const w::RawNode& a, const w::RawNode& b) {
    f::need(a.offset == b.offset && a.extent == b.extent && a.depth == b.depth && a.attributes == b.attributes &&
            a.security_id == b.security_id && a.child == b.child && a.filetimes == b.filetimes && a.hash == b.hash &&
            a.long_name == b.long_name && a.short_name == b.short_name && a.path == b.path && a.file == b.file &&
            a.directory == b.directory && a.empty_without_resource == b.empty_without_resource);
}
void compare_inventory(const w::ClassicStreamedInventory& raw, const w::ClassicStreamedInventory& packed,
                       const f::ExactPair& expected, std::size_t encoded_bytes) {
    const auto unique = expected.data_refs == 0U ? 0U : 1U;
    f::need(raw.source_extent == expected.raw_bytes && packed.source_extent == expected.packed_bytes &&
            raw.codec == w::Codec::none && raw.logical_chunk == 0U && packed.codec == w::Codec::lzx &&
            packed.logical_chunk == 32768U && raw.profile_kind == packed.profile_kind &&
            raw.inventory.archive_guid == packed.inventory.archive_guid && raw.inventory.nodes.size() == 5U &&
            raw.inventory.nodes.size() == packed.inventory.nodes.size() &&
            raw.inventory.output_bytes == expected.logical && packed.inventory.output_bytes == expected.logical &&
            raw.inventory.retained_path_charge == packed.inventory.retained_path_charge &&
            raw.inventory.metadata.logical == f::kMetadataBytes &&
            packed.inventory.metadata.logical == f::kMetadataBytes && raw.inventory.metadata.flags == 2U &&
            packed.inventory.metadata.flags == 6U && raw.inventory.metadata.stored.size == f::kMetadataBytes &&
            packed.inventory.metadata.stored.size == encoded_bytes &&
            packed.inventory.metadata.stored.size < packed.inventory.metadata.logical &&
            raw.unique_data_resources == unique && packed.unique_data_resources == unique &&
            raw.decoded_resource_bytes == f::kMetadataBytes + unique * u::kTiny.size() &&
            packed.decoded_resource_bytes == raw.decoded_resource_bytes && raw.resources.size() == unique + 1U &&
            packed.resources.size() == raw.resources.size());
    std::size_t refs = 0U, absent = 0U;
    for (std::size_t i = 0U; i < raw.inventory.nodes.size(); ++i) {
        const auto& a = raw.inventory.nodes[i];
        const auto& b = packed.inventory.nodes[i];
        equal_node(a, b);
        if (!a.directory) {
            if (a.empty_without_resource) {
                f::need(a.hash == w::Hash{} && a.file == w::Resource{});
                ++absent;
            } else {
                f::need(a.file.logical == u::kTiny.size());
                ++refs;
            }
        }
    }
    f::need(refs == expected.data_refs && absent == expected.absent);
    const auto& a = raw.resources.front();
    const auto& b = packed.resources.front();
    f::need(a.lookup_entry.hash == b.lookup_entry.hash &&
            a.lookup_entry.hash == f::fixture_hash(expected.encoded.metadata_sha1) && a.lookup_entry.refs == 1U &&
            b.lookup_entry.refs == 1U && a.lookup_entry.resource == raw.inventory.metadata &&
            b.lookup_entry.resource == packed.inventory.metadata && a.observed.digest == b.observed.digest &&
            a.observed.logical == b.observed.logical && a.observed.logical == f::kMetadataBytes &&
            a.observed.stored == f::kMetadataBytes && a.observed.raw_windows == 1U && a.observed.chunks == 0U &&
            a.observed.compressed_chunks == 0U && a.observed.stored_chunks == 0U &&
            a.observed.table_windows_per_pass == 0U && b.observed.stored == encoded_bytes &&
            b.observed.raw_windows == 0U && b.observed.chunks == 1U && b.observed.compressed_chunks == 1U &&
            b.observed.stored_chunks == 0U && b.observed.table_windows_per_pass == 0U);
    if (unique != 0U) {
        const auto& x = raw.resources[1U];
        const auto& y = packed.resources[1U];
        f::need(x.lookup_entry.hash == y.lookup_entry.hash && x.lookup_entry.resource == y.lookup_entry.resource &&
                x.lookup_entry.refs == y.lookup_entry.refs && x.lookup_entry.refs == expected.data_refs &&
                x.observed == y.observed && x.observed.digest == w::legacy_sha1(u::kTiny) &&
                x.observed.raw_windows == 1U && x.observed.compressed_chunks == 0U);
    }
}
void refuses(w::View archive, w::View metadata, const w::RawMetadataProfile& profile, std::string_view diagnostic,
             bool decoder_succeeds, Totals& total) {
    Counts census;
    try {
        (void)verify(archive, metadata, profile, census);
    } catch (const w::Refusal& error) {
        f::need(std::string_view(error.what()) == diagnostic && census.decoder == 1U &&
                census.decoded == (decoder_succeeds ? 1U : 0U) && census.reads != 0U && census.checkpoints != 0U &&
                census.pins != 0U);
        ++total.refusals;
        if (decoder_succeeds)
            ++total.verified_before_refusal;
        else
            ++total.decoder_refusals;
        return;
    }
    throw std::runtime_error("valid compressed metadata refusal absent");
}
void positive(const f::ExactPair& expected, Totals& total) {
    const auto raw = f::make_raw(expected.role);
    f::need(raw.size() == expected.raw_bytes && w::legacy_sha1(raw) == f::fixture_hash(expected.raw_sha1));
    const auto metadata = f::metadata(raw);
    const auto encoded = f::encode_exact_metadata(metadata, expected.encoded);
    std::array<w::Byte, f::kMetadataBytes> direct;
    direct.fill(0xa5U);
    const auto decoder = w::lzx32::decode_window(encoded, direct);
    f::need(static_cast<bool>(decoder) && decoder.written == direct.size() && std::ranges::equal(direct, metadata));
    ++total.direct_decodes;
    const auto packed = f::packed(raw, encoded, expected.logical);
    f::need(packed.size() == expected.packed_bytes && w::legacy_sha1(packed) == f::fixture_hash(expected.packed_sha1));
    const auto& profile = expected.role == f::Good::ascii_nonempty ? ascii : unicode;
    Counts raw_counts, packed_counts;
    const auto ordinary = verify(raw, metadata, profile, raw_counts);
    const auto compressed = verify(packed, metadata, profile, packed_counts);
    f::need(ordinary.profile_kind == profile.kind && compressed.profile_kind == profile.kind &&
            raw_counts.decoder == 0U && raw_counts.decoded == 0U && packed_counts.decoder == 1U &&
            packed_counts.decoded == 1U && raw_counts.reads != 0U && packed_counts.reads != 0U &&
            raw_counts.checkpoints != 0U && packed_counts.checkpoints != 0U && raw_counts.pins != 0U &&
            packed_counts.pins != 0U);
    compare_inventory(ordinary, compressed, expected, encoded.size());
    ++total.positives;
    ++total.inventory_decodes;

    // Rebuild every physical resource descriptor, lookup and XML extent.
    // These are actual compressed resource refusals, not malformed archive
    // geometry that could fail before the private decoder executes.
    auto malformed = encoded;
    f::need(expected.encoded.padding != 0U);
    malformed.at(malformed.size() - 2U) ^= w::Byte{1U};
    refuses(f::packed(raw, malformed, expected.logical), metadata, profile, "classic stream decoder refusal", false,
            total);
    malformed = encoded;
    malformed.insert(malformed.end(), {0U, 0U});
    refuses(f::packed(raw, malformed, expected.logical), metadata, profile, "classic stream decoder refusal", false,
            total);
    malformed = encoded;
    malformed.resize(malformed.size() - 2U);
    refuses(f::packed(raw, malformed, expected.logical), metadata, profile, "classic stream decoder refusal", false,
            total);
    refuses(f::packed(raw, encoded, expected.logical, true), metadata, profile,
            "classic stream resource digest mismatch", true, total);

    if (expected.role == f::Good::mixed) {
        refuses(f::packed(raw, encoded, expected.logical, false, true), metadata, profile,
                "classic stream resource digest mismatch", true, total);
        refuses(packed, metadata, ascii, "raw ASCII name profile held", true, total);
    } else if (expected.role == f::Good::ascii_absent) {
        refuses(packed, metadata, ascii, "raw data hash missing", true, total);
    }
}
}  // namespace

int main() {
    try {
        Totals total;
        for (const auto& good : f::kGood)
            positive(good, total);
        constexpr std::array bad_roles{f::Bad::alias, f::Bad::nul, f::Bad::unpaired, f::Bad::reserved};
        constexpr std::array<std::string_view, 4U> expected{"raw sibling alias", "raw Unicode name NUL",
                                                            "raw Unicode name surrogate", "raw unsafe Unicode name"};
        for (std::size_t i = 0U; i < bad_roles.size(); ++i) {
            const auto raw = f::make_bad_raw(bad_roles[i]);
            const auto metadata = f::metadata(raw);
            const auto compressed = f::encode_exact_metadata(metadata, f::kBad[i]);
            // Recompute the complete correct metadata digest. Only the
            // decoded namespace defect should cause this refusal.
            refuses(f::packed(raw, compressed, 32U), metadata, unicode, expected[i], true, total);
        }
        const auto bad_refs = u::make(u::kTiny, w::Codec::none, u::kTiny, u::Variant::bad_refs);
        const auto metadata = f::metadata(bad_refs);
        const auto compressed = f::encode_exact_metadata(metadata, f::kGood.front().encoded);
        refuses(f::packed(bad_refs, compressed, 32U), metadata, unicode, "raw lookup reference closure", true, total);
        f::need(total.positives == 4U && total.direct_decodes == 4U && total.inventory_decodes == 4U &&
                total.refusals == 24U && total.decoder_refusals == 12U && total.verified_before_refusal == 12U);
        std::puts("FLITZ_WIM_VALID_COMPRESSED_METADATA state=PASS pairs=4 direct_lzx=4 inventory_lzx=4 refusals=24 "
                  "decoder_refusals=12 decoded_before_refusal=12 metadata_bytes=632 raw_data_decoder=0 native=NO "
                  "shipping=NO");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

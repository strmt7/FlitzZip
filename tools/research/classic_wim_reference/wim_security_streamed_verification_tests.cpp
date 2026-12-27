#include "../../../tests/cpp/wim_streamed_multi_image_fixture.hpp"
#include "../../../tests/cpp/wim_streamed_security_reference_fixture.hpp"
#include "wim/classic/wim_classic_security_reference_inventory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace w = flitz::research::wim;
namespace sf = flitz::research::wim_streamed_security_reference_fixture;
namespace mf = flitz::research::wim_multi_image_fixture;
namespace {
void require(bool accepted, std::string_view phase) {
    if (!accepted)
        throw std::runtime_error(std::string("streamed security reference control failed: ") + std::string(phase));
}

struct Counts {
    std::size_t reads{}, data{}, metadata{}, decoder{}, checkpoints{}, pins{};
};
enum class Fault { none, pin_first, pin_after_data, cancel_first, cancel_after_data, short_data };
bool idle(const Counts& counts) {
    return counts.reads == 0U && counts.data == 0U && counts.metadata == 0U && counts.decoder == 0U &&
           counts.checkpoints == 0U && counts.pins == 0U;
}
template <typename Action>
auto with_io(w::View archive, std::size_t metadata_at, std::size_t metadata_size, std::size_t data_end, Counts& counts,
             Fault fault, Action&& action) {
    auto work = std::make_unique<w::ClassicStreamedInventoryScratch>();
    const auto reader = [&](std::uint64_t at, std::span<w::Byte> out) -> std::size_t {
        require(at <= archive.size() && out.size() <= archive.size() - static_cast<std::size_t>(at) && !out.empty() &&
                    out.size() <= 65536U,
                "read extent");
        ++counts.reads;
        const bool data = at >= sf::kDataAt && at < data_end;
        if (data)
            ++counts.data;
        if (at >= metadata_at && at - metadata_at < metadata_size)
            ++counts.metadata;
        std::ranges::copy(archive.subspan(static_cast<std::size_t>(at), out.size()), out.begin());
        return fault == Fault::short_data && data ? out.size() - 1U : out.size();
    };
    const auto decoder = [&](w::Codec, w::View, std::span<w::Byte>) {
        ++counts.decoder;
        return false;
    };
    const auto checkpoint = [&] {
        ++counts.checkpoints;
        if (fault == Fault::cancel_first || (fault == Fault::cancel_after_data && counts.data != 0U))
            throw std::runtime_error("controlled security reference cancellation");
    };
    const auto pin = [&] {
        ++counts.pins;
        return fault != Fault::pin_first && !(fault == Fault::pin_after_data && counts.data != 0U);
    };
    return action(*work, reader, decoder, checkpoint, pin);
}

w::ClassicStreamedSecurityReferenceReceipt verify(const sf::Wire& wire, Counts& counts, Fault fault = Fault::none,
                                                  const w::ClassicStreamedInventoryBudget& budget = {},
                                                  std::optional<std::uint64_t> extent = std::nullopt) {
    return with_io(wire.bytes, sf::kMetadataAt, wire.metadata_bytes, sf::kMetadataAt, counts, fault,
                   [&](auto& work, const auto& reader, const auto& decoder, const auto& checkpoint, const auto& pin) {
                       return w::verify_classic_streamed_security_references(extent.value_or(wire.bytes.size()), work,
                                                                             reader, decoder, checkpoint, pin, budget);
                   });
}
w::ClassicStreamedInventory old_verify(const sf::Wire& wire, Counts& counts) {
    return with_io(wire.bytes, sf::kMetadataAt, wire.metadata_bytes, sf::kMetadataAt, counts, Fault::none,
                   [&](auto& work, const auto& reader, const auto& decoder, const auto& checkpoint, const auto& pin) {
                       return w::verify_classic_streamed_inventory(wire.bytes.size(), work, reader, decoder, checkpoint,
                                                                   pin);
                   });
}
template <typename Action> void refuses(Action&& action, std::string_view predicate, std::size_t& count) {
    try {
        static_cast<void>(action());
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == predicate, predicate);
        ++count;
        return;
    }
    throw std::runtime_error(std::string("streamed security reference not refused: ") + std::string(predicate));
}

void positive(const sf::Wire& selected, const w::ClassicStreamedSecurityReferenceReceipt& observed, std::size_t role,
              w::Codec codec, const Counts& counts) {
    const auto& expected = sf::f::kCases[role];
    const auto& metadata = observed.references.metadata;
    std::array<std::size_t, w::kSecurityPrefixEntries> histogram{};
    for (const auto i : expected.indices)
        if (i != UINT32_MAX)
            ++histogram[i];
    require(metadata.table_bytes == expected.table && metadata.descriptor_count == expected.count &&
                metadata.records == 3U && metadata.directories == 2U && metadata.files == 1U &&
                metadata.absent == expected.absent && metadata.used == expected.used &&
                metadata.unused == expected.unused && metadata.references == histogram &&
                metadata.maximum_record_depth == 1U && metadata.retained_path_charge == 12U &&
                metadata.metadata_consistency == sf::hash_text(expected.legacy) &&
                metadata.table_consistency ==
                    w::legacy_sha1(w::View(selected.bytes).subspan(sf::kMetadataAt, expected.table)) &&
                observed.references.unique_data_resources == 1U && observed.references.data_references == 1U &&
                observed.references.unique_logical_bytes == 3U && observed.references.expanded_logical_bytes == 3U &&
                observed.source_extent == selected.bytes.size() &&
                observed.decoded_resource_bytes == selected.metadata_bytes + 3U && observed.codec == codec &&
                observed.logical_chunk == (codec == w::Codec::none ? 0U : w::kClassicStreamChunk) &&
                observed.lookup_proofs == 2U && observed.data_proofs == 1U && counts.data == 1U &&
                counts.metadata == 1U && counts.decoder == 0U && counts.checkpoints != 0U && counts.pins != 0U,
            "positive exact receipt");
}

void proof_controls(std::size_t& refused, std::size_t& paired) {
    const auto digest = w::legacy_sha1(sf::payload);
    const w::ClassicStreamedResourceProof raw{{{{208U, 3U}, 3U, 0U}, 1U, 1U, digest},
                                              {digest, 3U, 3U, 0U, 0U, 0U, 1U, 0U}};
    auto packed = raw;
    packed.lookup_entry.resource.flags = 4U;
    packed.observed.chunks = 1U;
    packed.observed.stored_chunks = 1U;
    packed.observed.raw_windows = 0U;
    const auto both = [](const w::ClassicStreamedResourceProof& proof, w::Codec codec, std::uint32_t chunk) {
        // This is a fixed synthetic geometry-only exercise of the unchanged
        // old wrapper, not an actual inventory, source or resource receipt.
        w::ClassicStreamedInventory old;
        old.source_extent = 1571U;
        old.codec = codec;
        old.logical_chunk = chunk;
        w::check_classic_streamed_proof(old, proof);
        w::check_classic_streamed_resource_proof(old.source_extent, codec, chunk, proof);
    };
    both(raw, w::Codec::none, 0U);
    both(packed, w::Codec::xpress, w::kClassicStreamChunk);
    const auto check_refused = [&](const w::ClassicStreamedResourceProof& proof, w::Codec codec, std::uint32_t chunk,
                                   std::string_view predicate) {
        w::ClassicStreamedInventory old;
        old.source_extent = 1571U;
        old.codec = codec;
        old.logical_chunk = chunk;
        refuses([&] { w::check_classic_streamed_proof(old, proof); }, predicate, paired);
        refuses([&] { w::check_classic_streamed_resource_proof(old.source_extent, codec, chunk, proof); }, predicate,
                paired);
        ++refused;
    };
    for (std::size_t n = 0U; n < 8U; ++n) {
        auto changed = raw;
        switch (n) {
        case 0U:
            changed.observed.digest[0] = static_cast<w::Byte>(changed.observed.digest[0] ^ 1U);
            break;
        case 1U:
            changed.observed.logical = 4U;
            break;
        case 2U:
            changed.observed.stored = 4U;
            break;
        case 3U:
            changed.observed.chunks = 1U;
            break;
        case 4U:
            changed.observed.compressed_chunks = 1U;
            break;
        case 5U:
            changed.observed.stored_chunks = 1U;
            break;
        case 6U:
            changed.observed.raw_windows = 2U;
            break;
        case 7U:
            changed.observed.table_windows_per_pass = 1U;
            break;
        default:
            throw std::runtime_error("proof control ordinal");
        }
        check_refused(changed, w::Codec::none, 0U,
                      n < 3U ? "classic streamed extraction resource proof extent"
                             : "classic streamed extraction raw resource receipt");
    }
    for (std::size_t n = 0U; n < 5U; ++n) {
        auto changed = packed;
        switch (n) {
        case 0U:
            changed.observed.chunks = 2U;
            break;
        case 1U:
            changed.observed.compressed_chunks = 2U;
            break;
        case 2U:
            changed.observed.stored_chunks = 0U;
            break;
        case 3U:
            changed.observed.raw_windows = 1U;
            break;
        case 4U:
            changed.observed.table_windows_per_pass = 1U;
            break;
        default:
            throw std::runtime_error("proof control ordinal");
        }
        check_refused(changed, w::Codec::xpress, w::kClassicStreamChunk,
                      "classic streamed extraction compressed resource receipt");
    }
}
}  // namespace

int main() {
    std::size_t accepted = 0U, old_positive = 0U, old_refused = 0U;
    for (std::size_t role = 0U; role < sf::f::kCases.size(); ++role) {
        for (const auto codec : sf::kCodecs) {
            const auto selected = sf::fixture(role, codec);
            Counts observed;
            const auto receipt = verify(selected, observed);
            positive(selected, receipt, role, codec, observed);
            ++accepted;
            Counts previous;
            if (role == 0U) {
                const auto old = old_verify(selected, previous);
                require(old.inventory.nodes.size() == 3U && old.inventory.output_bytes == 3U &&
                            old.resources.size() == 2U && old.unique_data_resources == 1U && previous.data == 1U &&
                            previous.decoder == 0U,
                        "old empty-prefix positive");
                ++old_positive;
            } else {
                refuses([&] { return old_verify(selected, previous); }, "raw security table held", old_refused);
                require(previous.data == 0U && previous.decoder == 0U && previous.metadata == 1U,
                        "old nonempty-prefix refusal before data");
            }
        }
    }

    std::size_t mutations = 0U, no_data = 0U, data_read = 0U, decoder_refused = 0U;
    for (std::size_t n = 0U; n < sf::kMutations.size(); ++n) {
        const auto& row = sf::kMutations[n];
        const auto selected = sf::mutated(n);
        Counts observed;
        refuses([&] { return verify(selected, observed); }, row.predicate, mutations);
        require((observed.data != 0U) == row.data_payload_read && observed.decoder == row.decoder_calls, row.name);
        if (row.data_payload_read)
            ++data_read;
        else
            ++no_data;
        decoder_refused += observed.decoder;
    }

    const auto base = sf::fixture(1U, w::Codec::none);
    std::size_t budgets = 0U;
    Counts observed;
    refuses([&] { return verify(base, observed, Fault::none, {}, 0U); }, "classic streamed security reference budget",
            budgets);
    require(idle(observed), "zero extent pre-I/O");
    observed = {};
    refuses([&] { return verify(base, observed, Fault::none, {}, w::kStreamedClassicInputBytes + 1U); },
            "classic streamed security reference budget", budgets);
    require(idle(observed), "over extent pre-I/O");
    for (std::size_t n = 0U; n < 3U; ++n) {
        w::ClassicStreamedInventoryBudget above;
        if (n == 0U)
            above.metadata_bytes = w::kClassicStreamMetadataMaximum + 1U;
        else if (n == 1U)
            above.resource_logical_bytes = w::kStreamedClassicResourceBytes + 1U;
        else
            above.expanded_output_bytes = w::kStreamedClassicOutputBytes + 1U;
        observed = {};
        refuses([&] { return verify(base, observed, Fault::none, above); },
                "classic streamed security reference budget", budgets);
        require(idle(observed), "above budget pre-I/O");
    }
    w::ClassicStreamedInventoryBudget narrowed;
    narrowed.metadata_bytes = base.metadata_bytes - 1U;
    observed = {};
    refuses([&] { return verify(base, observed, Fault::none, narrowed); },
            "classic streamed security reference metadata budget", budgets);
    require(observed.metadata == 0U && observed.data == 0U, "metadata cap before payload");
    narrowed = {};
    narrowed.resource_logical_bytes = base.metadata_bytes + 2U;
    observed = {};
    refuses([&] { return verify(base, observed, Fault::none, narrowed); },
            "classic streamed security reference resource budget", budgets);
    require(observed.metadata == 0U && observed.data == 0U, "whole charge before payload");
    narrowed = {};
    narrowed.expanded_output_bytes = 2U;
    observed = {};
    refuses([&] { return verify(base, observed, Fault::none, narrowed); }, "security dentry expanded logical limit",
            budgets);
    require(observed.metadata == 1U && observed.data == 0U, "expanded charge before payload");
    narrowed.metadata_bytes = base.metadata_bytes;
    narrowed.resource_logical_bytes = base.metadata_bytes + 3U;
    narrowed.expanded_output_bytes = 3U;
    observed = {};
    positive(base, verify(base, observed, Fault::none, narrowed), 1U, w::Codec::none, observed);

    std::size_t continuity = 0U, short_read = 0U, cancelled = 0U, multi_refused = 0U;
    observed = {};
    refuses([&] { return verify(base, observed, Fault::pin_first); },
            "classic streamed security reference source continuity", continuity);
    require(observed.pins == 1U && observed.reads == 0U && observed.checkpoints == 0U, "first pin");
    observed = {};
    refuses([&] { return verify(base, observed, Fault::pin_after_data); }, "classic stream source continuity",
            continuity);
    require(observed.data == 1U, "post-data pin");
    observed = {};
    refuses([&] { return verify(base, observed, Fault::short_data); }, "legacy stream read count", short_read);
    require(observed.data == 1U, "short data read");
    for (const auto fault : {Fault::cancel_first, Fault::cancel_after_data}) {
        observed = {};
        try {
            static_cast<void>(verify(base, observed, fault));
            throw std::runtime_error("cancellation did not refuse");
        } catch (const std::runtime_error& error) {
            require(std::string_view(error.what()) == "controlled security reference cancellation", "cancellation");
            require((observed.data != 0U) == (fault == Fault::cancel_after_data), "cancelled data phase");
            ++cancelled;
        }
    }
    const auto multi = mf::fixture(mf::originals(), w::Codec::none);
    observed = {};
    refuses(
        [&] {
            return with_io(
                multi, mf::kMetadata1, mf::kMetadata2 - mf::kMetadata1, mf::kMetadata1, observed, Fault::none,
                [&](auto& work, const auto& reader, const auto& decoder, const auto& checkpoint, const auto& pin) {
                    return w::verify_classic_streamed_security_references(multi.size(), work, reader, decoder,
                                                                          checkpoint, pin);
                });
        },
        "classic streamed security reference profile", multi_refused);
    require(observed.data == 0U && observed.metadata == 0U && observed.decoder == 0U, "multi before bodies");

    std::size_t proof_refused = 0U, paired = 0U;
    proof_controls(proof_refused, paired);
    require(accepted == 18U && old_positive == 3U && old_refused == 15U && mutations == 30U && no_data == 25U &&
                data_read == 5U && decoder_refused == 2U && budgets == 8U && continuity == 2U && short_read == 1U &&
                cancelled == 2U && multi_refused == 1U && proof_refused == 13U && paired == 26U,
            "final counts");
    std::puts("WIM_SECURITY_STREAMED_REFERENCE_R1=PASS positive=18 old_positive=3 old_refused=15 "
              "mutation=30 no_data_payload=25 data_read=5 decoder_refused=2 budget=8 exact_budget=1 "
              "continuity=2 short_read=1 cancelled=2 multi_refused=1 proof_refused=13 paired=26 "
              "stored_chunk_only=YES output=NO acl=NO native=NO");
}

#include "../../../tests/cpp/wim_streamed_multi_security_reference_fixture.hpp"
#include "wim/classic/wim_classic_multi_image_security_reference_inventory.hpp"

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
#include <utility>
#include <vector>

namespace w = flitz::research::wim;
namespace sf = flitz::research::wim_streamed_security_reference_fixture;
namespace mf = flitz::research::wim_streamed_multi_security_reference_fixture;
namespace {
using mf::fixture;
using mf::kMutations;
using mf::kWires;
using mf::mutated;
using mf::require;
using mf::Wire;
using mf::WirePin;

struct Counts {
    std::size_t reads{}, data{}, decoder{}, checkpoints{}, pins{};
    std::array<std::size_t, 2U> metadata{};
};
struct Cancelled {};
enum class Fault {
    none,
    pin_initial,
    pin_first_metadata,
    pin_second_metadata,
    pin_after_data,
    cancel_initial,
    cancel_first_metadata,
    cancel_second_metadata,
    cancel_after_data,
    short_data
};

template <typename Action>
auto with_io(w::View archive, const std::array<std::size_t, 2U>& metadata_at,
             const std::array<std::size_t, 2U>& metadata_size, std::size_t data_end, Counts& counts, Fault fault,
             bool require_both, Action&& action) {
    auto work = std::make_unique<w::ClassicStreamedInventoryScratch>();
    const auto reader = [&](std::uint64_t at, std::span<w::Byte> out) -> std::size_t {
        require(at <= archive.size() && out.size() <= archive.size() - static_cast<std::size_t>(at) && !out.empty() &&
                    out.size() <= 65536U,
                "read extent");
        ++counts.reads;
        const bool data = at >= 208U && at < data_end;
        if (data) {
            require(!require_both || (counts.metadata[0] != 0U && counts.metadata[1] != 0U),
                    "no data before both metadata bodies");
            ++counts.data;
        }
        for (std::size_t i = 0U; i < metadata_at.size(); ++i)
            if (at >= metadata_at[i] && at - metadata_at[i] < metadata_size[i])
                ++counts.metadata[i];
        std::ranges::copy(archive.subspan(static_cast<std::size_t>(at), out.size()), out.begin());
        return fault == Fault::short_data && data ? out.size() - 1U : out.size();
    };
    const auto decoder = [&](w::Codec, w::View, std::span<w::Byte>) {
        ++counts.decoder;
        return false;
    };
    const auto checkpoint = [&]() {
        ++counts.checkpoints;
        if (fault == Fault::cancel_initial || (fault == Fault::cancel_first_metadata && counts.metadata[0] != 0U) ||
            (fault == Fault::cancel_second_metadata && counts.metadata[1] != 0U) ||
            (fault == Fault::cancel_after_data && counts.data != 0U))
            throw Cancelled{};
    };
    const auto pin = [&]() {
        ++counts.pins;
        return fault != Fault::pin_initial && !(fault == Fault::pin_first_metadata && counts.metadata[0] != 0U) &&
               !(fault == Fault::pin_second_metadata && counts.metadata[1] != 0U) &&
               !(fault == Fault::pin_after_data && counts.data != 0U);
    };
    return action(*work, reader, decoder, checkpoint, pin);
}

w::ClassicStreamedMultiImageSecurityReferenceReceipt verify(const Wire& wire, Counts& counts, Fault fault = Fault::none,
                                                            const w::ClassicStreamedMultiImageBudget& budget = {},
                                                            std::optional<std::uint64_t> extent = std::nullopt) {
    return with_io(wire.bytes, wire.metadata_at, wire.metadata_size, wire.data_end, counts, fault, true,
                   [&](auto& work, const auto& reader, const auto& decoder, const auto& checkpoint, const auto& pin) {
                       return w::verify_classic_streamed_multi_image_security_references(
                           extent.value_or(wire.bytes.size()), work, reader, decoder, checkpoint, pin, budget);
                   });
}
template <typename Action> void refuses(Action&& action, std::string_view predicate, std::size_t& count) {
    try {
        static_cast<void>(action());
    } catch (const w::Refusal& error) {
        require(std::string_view(error.what()) == predicate, std::string(predicate) + " actual=" + error.what());
        ++count;
        return;
    }
    throw std::runtime_error(std::string("multi-image security-reference not refused: ") + std::string(predicate));
}
bool idle(const Counts& c) {
    return c.reads == 0U && c.data == 0U && c.decoder == 0U && c.checkpoints == 0U && c.pins == 0U &&
           c.metadata[0] == 0U && c.metadata[1] == 0U;
}
void positive(const Wire& wire, const WirePin& expected, const w::ClassicStreamedMultiImageSecurityReferenceReceipt& r,
              const Counts& c) {
    require(wire.bytes.size() == expected.extent && w::legacy_sha1(wire.bytes) == sf::hash_text(expected.legacy) &&
                wire.metadata_size[0] + wire.metadata_size[1] == expected.metadata &&
                wire.data_end - 208U == expected.data_bytes,
            "positive exact wire");
    const auto expanded = expected.variant == 0U ? 6U : expected.variant == 1U ? 5U : 0U;
    require(r.images == 2U && r.records == expected.records && r.directories == expected.directories &&
                r.files == expected.files && r.absent == expected.absent &&
                r.present_references == expected.records - expected.absent &&
                r.descriptor_count == expected.descriptors && r.used_descriptors == expected.used &&
                r.unused_descriptors == expected.unused && r.maximum_record_depth == 1U &&
                r.unique_data_resources == expected.unique && r.data_references == expected.refs &&
                r.lookup_proofs == expected.proofs && r.data_proofs == expected.unique &&
                r.security_table_bytes == expected.table && r.metadata_logical_bytes == expected.metadata &&
                r.unique_data_logical_bytes == expected.data_bytes &&
                r.decoded_resource_bytes == expected.metadata + expected.data_bytes &&
                r.expanded_logical_bytes == expanded && r.retained_path_charge == expected.path_charge &&
                r.chunks == (expected.codec == w::Codec::none ? 0U : expected.proofs) &&
                r.source_extent == wire.bytes.size() && r.codec == expected.codec &&
                r.logical_chunk == (expected.codec == w::Codec::none ? 0U : w::kClassicStreamChunk) &&
                c.data == expected.unique && c.metadata == std::array<std::size_t, 2U>{1U, 1U} && c.decoder == 0U &&
                c.checkpoints != 0U && c.pins != 0U,
            "positive exact receipt");
}

void budget_controls(const Wire& raw, const Wire& packed, std::size_t& cap_refused, std::size_t& no_io) {
    const auto check = [&](const Wire& target, const w::ClassicStreamedMultiImageBudget& b, std::string_view reason,
                           bool expect_idle, std::optional<std::uint64_t> extent = std::nullopt) {
        Counts counts{};
        refuses([&] { return verify(target, counts, Fault::none, b, extent); }, reason, cap_refused);
        require(counts.data == 0U && counts.decoder == 0U, "budget before data");
        if (expect_idle) {
            require(idle(counts), "budget before I/O");
            ++no_io;
        }
    };
    constexpr std::string_view hard = "classic multi-image security reference budget";
    w::ClassicStreamedMultiImageBudget b{};
    check(raw, b, hard, true, 0U);
    check(raw, b, hard, true, w::kStreamedClassicInputBytes + 1U);
    b.images = 1U;
    check(raw, b, hard, true);
    b = {};
    b.images = w::kClassicStreamedMultiImageMaximum + 1U;
    check(raw, b, hard, true);
    b = {};
    b.lookup_rows = w::kStreamedClassicIngress.entries + 1U;
    check(raw, b, hard, true);
    b = {};
    b.total_chunks = w::kStreamedClassicIngress.total_chunks + 1U;
    check(raw, b, hard, true);
    b = {};
    b.metadata_resource_bytes = w::kClassicStreamMetadataMaximum + 1U;
    check(raw, b, hard, true);
    b = {};
    b.resource_logical_bytes = w::kStreamedClassicResourceBytes + 1U;
    check(raw, b, hard, true);
    b = {};
    b.expanded_output_bytes = w::kStreamedClassicOutputBytes + 1U;
    check(raw, b, hard, true);
    b = {};
    b.records = w::kStreamedClassicPaths.records + 1U;
    check(raw, b, hard, true);
    b = {};
    b.retained_path_bytes = w::kStreamedClassicPaths.path_metadata_bytes + 1U;
    check(raw, b, hard, true);
    b = {};
    b.records = 5U;
    check(raw, b, "security dentry child limit", false);
    b = {};
    b.retained_path_bytes = 23U;
    check(raw, b, "security dentry retained path limit", false);
    b = {};
    b.expanded_output_bytes = 5U;
    check(raw, b, "classic multi-image security reference expanded budget", false);
    b = {};
    b.metadata_resource_bytes = 567U;
    check(raw, b, "classic multi-image security reference metadata budget", false);
    b = {};
    b.resource_logical_bytes = 1042U;
    check(raw, b, "classic multi-image security reference resource budget", false);
    b = {};
    b.lookup_rows = 2U;
    check(raw, b, "lookup count limit", false);
    b = {};
    b.total_chunks = 2U;
    check(packed, b, "aggregate chunk count limit", false);
}

void fault_controls(const Wire& raw, std::size_t& continuity, std::size_t& cancelled, std::size_t& short_read) {
    for (const auto fault :
         {Fault::pin_initial, Fault::pin_first_metadata, Fault::pin_second_metadata, Fault::pin_after_data}) {
        Counts c{};
        const auto reason = fault == Fault::pin_initial ? "classic multi-image security reference source continuity"
                                                        : "classic stream source continuity";
        refuses([&] { return verify(raw, c, fault); }, reason, continuity);
        require(c.data == (fault == Fault::pin_after_data ? 1U : 0U) && c.decoder == 0U, "continuity read boundary");
        if (fault == Fault::pin_initial)
            require(c.reads == 0U, "initial pin before I/O");
        if (fault == Fault::pin_first_metadata)
            require(c.metadata[0] == 1U && c.metadata[1] == 0U, "first metadata pin boundary");
        if (fault == Fault::pin_second_metadata)
            require(c.metadata == std::array<std::size_t, 2U>{1U, 1U}, "second metadata pin boundary");
    }
    for (const auto fault : {Fault::cancel_initial, Fault::cancel_first_metadata, Fault::cancel_second_metadata,
                             Fault::cancel_after_data}) {
        Counts c{};
        bool returned = false;
        try {
            static_cast<void>(verify(raw, c, fault));
            returned = true;
        } catch (const Cancelled&) {
            ++cancelled;
        }
        require(!returned && c.data == (fault == Fault::cancel_after_data ? 1U : 0U) && c.decoder == 0U,
                "cancellation read boundary");
        if (fault == Fault::cancel_initial)
            require(c.reads == 0U, "initial cancel before I/O");
        if (fault == Fault::cancel_first_metadata)
            require(c.metadata[0] == 1U && c.metadata[1] == 0U, "first metadata cancel boundary");
        if (fault == Fault::cancel_second_metadata)
            require(c.metadata == std::array<std::size_t, 2U>{1U, 1U}, "second metadata cancel boundary");
    }
    Counts c{};
    refuses([&] { return verify(raw, c, Fault::short_data); }, "legacy stream read count", short_read);
    require(c.data == 1U && c.decoder == 0U, "short data read boundary");
}

void old_single_controls(std::size_t& old_positive, std::size_t& old_refused, std::size_t& new_refused) {
    for (const auto codec : sf::kCodecs) {
        const auto single = sf::fixture(1U, codec);
        const std::array<std::size_t, 2U> meta_at{sf::kMetadataAt, 0U}, meta_size{single.metadata_bytes, 0U};
        Counts c{};
        const auto old =
            with_io(single.bytes, meta_at, meta_size, sf::kMetadataAt, c, Fault::none, false,
                    [&](auto& work, const auto& reader, const auto& decoder, const auto& checkpoint, const auto& pin) {
                        return w::verify_classic_streamed_security_references(single.bytes.size(), work, reader,
                                                                              decoder, checkpoint, pin);
                    });
        require(old.references.metadata.records == 3U && old.references.metadata.files == 1U &&
                    old.references.data_references == 1U && old.data_proofs == 1U && c.data == 1U && c.decoder == 0U,
                "existing single positive");
        ++old_positive;
        Wire converted{single.bytes, meta_at, meta_size, sf::kMetadataAt, single.lookup_at};
        c = {};
        refuses([&] { return verify(converted, c); }, "classic multi-image security reference profile", new_refused);
        require(c.data == 0U && c.metadata[0] == 0U, "new single refusal before body");
        const auto multi = fixture(0U, codec, 0U);
        c = {};
        refuses(
            [&] {
                return with_io(
                    multi.bytes, multi.metadata_at, multi.metadata_size, multi.data_end, c, Fault::none, true,
                    [&](auto& work, const auto& reader, const auto& decoder, const auto& checkpoint, const auto& pin) {
                        return w::verify_classic_streamed_security_references(multi.bytes.size(), work, reader, decoder,
                                                                              checkpoint, pin);
                    });
            },
            "classic streamed security reference profile", old_refused);
        require(c.data == 0U && c.metadata[0] == 0U && c.metadata[1] == 0U, "old multi refusal before body");
    }
}
}  // namespace

int main() {
    std::size_t passed = 0U, exact_caps = 0U, mutated_refused = 0U, no_data = 0U, data_refused = 0U;
    std::size_t caps = 0U, no_io = 0U, continuity = 0U, cancelled = 0U, short_read = 0U;
    std::size_t old_positive = 0U, old_refused = 0U, new_refused = 0U;
    for (const auto& row : kWires) {
        const auto wire = fixture(row.pair, row.codec, row.variant);
        Counts c{};
        const auto receipt = verify(wire, c);
        positive(wire, row, receipt, c);
        ++passed;
        if (row.pair == 0U && row.variant == 0U) {
            w::ClassicStreamedMultiImageBudget budget{};
            budget.images = 2U;
            budget.lookup_rows = 3U;
            budget.total_chunks = row.codec == w::Codec::none ? 0U : 3U;
            budget.metadata_resource_bytes = 568U;
            budget.resource_logical_bytes = 1043U;
            budget.expanded_output_bytes = 6U;
            budget.records = 6U;
            budget.retained_path_bytes = 24U;
            c = {};
            positive(wire, row, verify(wire, c, Fault::none, budget), c);
            ++exact_caps;
        }
    }
    for (const auto& row : kMutations) {
        const auto wire = mutated(row);
        Counts c{};
        refuses([&] { return verify(wire, c); }, row.predicate, mutated_refused);
        require(c.decoder == 0U && c.data == (row.data_read ? 1U : 0U), "directed data boundary");
        if (row.data_read)
            ++data_refused;
        else
            ++no_data;
    }
    const auto raw = fixture(0U, w::Codec::none, 0U);
    const auto packed = fixture(0U, w::Codec::xpress, 0U);
    budget_controls(raw, packed, caps, no_io);
    fault_controls(raw, continuity, cancelled, short_read);
    old_single_controls(old_positive, old_refused, new_refused);
    require(passed == 18U && exact_caps == 3U && mutated_refused == 24U && no_data == 21U && data_refused == 3U &&
                caps == 18U && no_io == 11U && continuity == 4U && cancelled == 4U && short_read == 1U &&
                old_positive == 3U && old_refused == 3U && new_refused == 3U,
            "complete control bank");
    std::puts("WIM_MULTI_IMAGE_SECURITY_REFERENCES_R1 PASS fixed=18 exact_caps=3 shared=12 distinct=3 directory_only=3 "
              "mutations=24 no_data=21 data=3 budgets=18 no_io=11 continuity=4 cancelled=4 short=1 "
              "old_single=3 old_multi_refused=3 new_single_refused=3 no_output=1 no_acl=1");
}

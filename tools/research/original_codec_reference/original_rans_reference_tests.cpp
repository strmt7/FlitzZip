// Standalone private research fixture: genuine stock CPU reader and original
// exact scalar reference, no device, public archive or timing.
#include "original_rans_reference.hpp"
#include "core/rans_block.hpp"
#include "core/result.hpp"
#include "rans_fixtures.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
namespace ref = flitzzip::research::rans_reference;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename F> void refuse_input(F action) {
    bool rejected = false;
    try {
        action();
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "expected reference input rejection");
}
template <typename F> void refuse_wire(F action) {
    bool rejected = false;
    try {
        action();
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    require(rejected, "expected stock reader refusal");
}

template <std::size_t N> ref::Bytes bytes(const std::array<unsigned, N>& input) {
    ref::Bytes result;
    result.reserve(input.size());
    for (const auto value : input) {
        require(value <= 255U, "invalid oracle octet");
        result.push_back(static_cast<std::byte>(value));
    }
    return result;
}

void cold(const ref::Bytes& payload, const ref::Bytes& source, ref::Options options) {
    // All buffers independent. Only the complete private payload and its
    // declared output length enter the actual unmodified stock decoder.
    const flitzzip::GpuRansBlockView view(payload, static_cast<std::uint32_t>(source.size()));
    require(view.precision() == options.precision && view.context_bits() == options.context_bits &&
                view.segment_shift() == options.segment_shift,
            "stock decoded option mismatch");
    const auto segment_bytes = std::size_t{1U} << options.segment_shift;
    require(view.segment_count() == 1U + (source.size() - 1U) / segment_bytes, "stock segment count");
    std::vector<std::uint32_t> models(view.model_workspace_words() + 2U, 0xC0FFEEU);
    ref::Bytes output(source.size() + 2U, std::byte{0x5A});
    view.decode(std::span(output).subspan(1U, source.size()),
                std::span(models).subspan(1U, view.model_workspace_words()));
    require(models.front() == 0xC0FFEEU && models.back() == 0xC0FFEEU && output.front() == std::byte{0x5A} &&
                output.back() == std::byte{0x5A},
            "stock guard differs");
    require(std::ranges::equal(std::span(output).subspan(1U, source.size()), source), "stock full bytes differ");
}

void exact(const ref::Bytes& source, ref::Options options, std::span<const std::byte> expected) {
    const auto actual = ref::encode(source, options, source.size());
    require(actual.has_value(), "reference unexpectedly lost");
    require(std::ranges::equal(*actual, expected), "reference entire wire differs");
    cold(*actual, source, options);
}

void existing_fixed() {
    using namespace flitzzip_test;
    ref::Bytes binary(128U);
    ref::Bytes segmented(513U);
    for (std::size_t i = 0U; i < segmented.size(); ++i) {
        segmented[i] = static_cast<std::byte>((i % 2U) * 255U);
        if (i < binary.size()) {
            binary[i] = segmented[i];
        }
    }
    exact(ref::Bytes(32U), {16U, 0U, 8U}, kRansZero16);
    exact(binary, {8U, 0U, 8U}, kRansBinary8);
    exact(segmented, {12U, 8U, 8U}, kRansSegmented12);
    exact(ref::Bytes(513U, std::byte{255}), {8U, 8U, 8U}, kRansSingleton8);
}

void normalizer() {
    ref::Row counts{};
    require(ref::normalize(counts, 8U) == counts, "empty model");
    counts[7U] = 65536U;
    auto expected = ref::Row{};
    expected[7U] = 65536U;
    require(ref::normalize(counts, 16U) == expected, "full width singleton");
    counts = {};
    counts[17U] = counts[4U] = counts[250U] = 1U;
    expected = {};
    expected[4U] = 86U;
    expected[17U] = expected[250U] = 85U;
    require(ref::normalize(counts, 8U) == expected, "symbol remainder tie");
    counts = {};
    counts[17U] = counts[4U] = 1U;
    counts[250U] = 1000U;
    expected = {};
    expected[4U] = expected[17U] = 1U;
    expected[250U] = 254U;
    require(ref::normalize(counts, 8U) == expected, "subunit floor");
    counts.fill(256U);
    expected.fill(256U);
    require(ref::normalize(counts, 16U) == expected, "dense maximum inventory");
    counts[7U] += 1U;
    refuse_input([&] { (void)ref::normalize(counts, 16U); });
    refuse_input([&] { (void)ref::normalize(expected, 17U); });
}

void options_and_boundaries() {
    const ref::Bytes source(513U, std::byte{255});
    unsigned cells = 0U;
    for (unsigned p = 8U; p <= 16U; ++p) {
        for (unsigned b = 0U; b <= 8U; ++b) {
            for (unsigned s = 8U; s <= 12U; ++s) {
                const auto expected = flitzzip_test::rans_singleton_payload(513U, p, b, s, 255U);
                exact(source, {p, b, s}, expected);
                ++cells;
            }
        }
    }
    require(cells == 405U, "option coverage");
    const ref::Options o{16U, 8U, 12U};
    require(!ref::encode(ref::Bytes(1U, std::byte{255}), o, 1U), "tiny raw fallback");
    for (const auto n : {255U, 256U, 257U, 4095U, 4096U, 4097U, 65536U}) {
        const ref::Bytes input(n, std::byte{255});
        exact(input, o, flitzzip_test::rans_singleton_payload(n, 16U, 8U, 12U, 255U));
    }
    refuse_input([&] { (void)ref::encode({}, o, 0U); });
    refuse_input([&] { (void)ref::encode(ref::Bytes(65537U), o, 65537U); });
    refuse_input([&] { (void)ref::encode(source, {7U, 0U, 8U}, source.size()); });
    refuse_input([&] { (void)ref::encode(source, {8U, 9U, 8U}, source.size()); });
    refuse_input([&] { (void)ref::encode(source, {8U, 0U, 13U}, source.size()); });
    refuse_input([&] { (void)ref::encode(source, o, source.size() + 1U); });
    require(!ref::encode(source, o, 0U), "zero budget raw fallback");
    const std::array invalid{ref::Options{8U, 0U, 8U}, ref::Options{17U, 0U, 8U}};
    refuse_input([&] { (void)ref::encode_best(source, invalid, source.size()); });
    const std::vector<ref::Options> oversized(406U, o);
    refuse_input([&] { (void)ref::encode_best(source, oversized, source.size()); });
    require(!ref::encode_best(source, {}, source.size()), "empty candidate search");
}

void non_singletons_and_budget() {
    const ref::SearchResult empty;
    require(empty.payload.empty() && empty.ordinal == 0U, "default search result");
    // Independently authored deterministic input and full expected frames from
    // the separate direct-count/quotient/serialization scalar math oracle.
    ref::Bytes source(513U);
    for (std::size_t i = 0U; i < source.size(); ++i) {
        source[i] = static_cast<std::byte>(i % 17U == 0U ? ((i / 17U) % 3U == 0U ? 250U : 7U) : 97U);
    }
    constexpr std::array<unsigned, 77U> first{
        8U,   2U,   8U,   2U,   0U,   1U,   97U,  245U, 0U,   250U, 11U,  0U,   1U,   2U,  7U,   11U,
        0U,   97U,  240U, 0U,   250U, 5U,   0U,   3U,   0U,   97U,  0U,   0U,   0U,   0U,  16U,  0U,
        0U,   0U,   31U,  0U,   0U,   0U,   35U,  0U,   0U,   0U,   249U, 82U,  145U, 7U,  185U, 4U,
        174U, 59U,  152U, 59U,  162U, 188U, 183U, 139U, 154U, 204U, 118U, 87U,  251U, 86U, 4U,   174U,
        59U,  152U, 59U,  162U, 188U, 183U, 139U, 154U, 204U, 53U,  191U, 133U, 0U};
    constexpr std::array<unsigned, 72U> second{
        16U,  8U,   9U,  3U,  0U,   1U,   97U,  0U,  128U, 250U, 0U,   128U, 7U,  0U,  97U,  97U, 2U,  7U,
        171U, 10U,  97U, 0U,  240U, 250U, 85U,  5U,  250U, 0U,   97U,  0U,   0U,  0U,  0U,   27U, 0U,  0U,
        0U,   31U,  0U,  0U,  0U,   214U, 135U, 77U, 43U,  98U,  160U, 219U, 29U, 85U, 210U, 93U, 90U, 129U,
        126U, 249U, 85U, 11U, 80U,  237U, 186U, 18U, 9U,   151U, 223U, 204U, 30U, 91U, 0U,   0U,  0U,  1U};
    const auto first_body = bytes(first);
    const auto second_body = bytes(second);
    const ref::Options a{8U, 2U, 8U};
    const ref::Options b{16U, 8U, 9U};
    exact(source, a, first_body);
    exact(source, b, second_body);
    for (const auto& [option, body] : std::array{std::pair{a, &first_body}, std::pair{b, &second_body}}) {
        require(!ref::encode(source, option, body->size() - 1U), "short exclusive budget");
        require(!ref::encode(source, option, body->size()), "equal exclusive budget");
        const auto admitted = ref::encode(source, option, body->size() + 1U);
        require(admitted && *admitted == *body, "one greater budget");
    }
    const std::array candidates{a, b, a, b};
    const auto winner = ref::encode_best(source, candidates, source.size());
    require(winner && winner->ordinal == 1U && winner->payload == second_body, "stable smaller search");
    require(!ref::encode_best(source, candidates, second_body.size()), "search strict tie");
    const ref::Bytes singleton(513U, std::byte{255});
    const std::array equal{ref::Options{16U, 0U, 8U}, ref::Options{8U, 0U, 8U}};
    const auto prior = ref::encode(singleton, equal[0], singleton.size());
    const auto equal_body = ref::encode(singleton, equal[1], singleton.size());
    require(prior && equal_body && prior->size() == equal_body->size() && *prior != *equal_body, "real tie fixture");
    const auto tied = ref::encode_best(singleton, equal, singleton.size());
    require(tied && tied->ordinal == 0U && tied->payload == *prior, "earlier distinct equal size");

    // Uniform marginal octets do not improve under this explicit b=0 model.
    // No claim of global incompressibility across other models/codecs.
    ref::Bytes uniform(65536U);
    for (std::size_t i = 0U; i < uniform.size(); ++i) {
        uniform[i] = static_cast<std::byte>(i % 256U);
    }
    require(!ref::encode(uniform, {8U, 0U, 12U}, uniform.size()), "uniform b0 raw fallback");

    auto trailing = first_body;
    trailing.push_back(std::byte{0});
    refuse_wire([&] { (void)flitzzip::GpuRansBlockView(trailing, static_cast<std::uint32_t>(source.size())); });
    auto truncated = first_body;
    truncated.pop_back();
    refuse_wire([&] { (void)flitzzip::GpuRansBlockView(truncated, static_cast<std::uint32_t>(source.size())); });
}

}  // namespace

int main() {
    try {
        existing_fixed();
        normalizer();
        options_and_boundaries();
        non_singletons_and_budget();
        std::puts("original-rans-reference: four stock and two independent complete wires, 405 options, 8 source "
                  "bounds, strict budgets and ties OK");
        return 0;
    } catch (const std::exception& error) {
        (void)std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

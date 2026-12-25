#include "test_util.hpp"
#include "rans_fixtures.hpp"

#include "core/private_neutron_rans_encoder.hpp"
#include "core/private_neutron_rans_trial.hpp"
#include "core/rans_block.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace {

// A rejection must be an archive error, not a bounds exception, allocation
// failure or unrelated test failure. Each caller supplies its actual boundary.
template <typename Action> void require_rans_rejection(Action action) {
    bool rejected = false;
    try {
        action();
    } catch (const flitzzip::ArchiveError&) {
        rejected = true;
    }
    REQUIRE_TRUE(rejected);
}

// Little-endian fixture emission is independent of the production parser.
void append_rans_word(std::vector<std::byte>& bytes, std::uint32_t word) {
    for (unsigned int i = 0U; i < 4U; ++i) {
        bytes.push_back(static_cast<std::byte>((word >> (8U * i)) & 255U));
    }
}

// Legal but unused rows stress admission without changing a one-symbol stream.
// Dense rows have literal unit frequencies, not production-normalized values.
std::vector<std::byte> rans_unused_row_fixture(bool all_contexts) {
    const auto decoded = all_contexts ? 65536U : 1024U;
    const auto segments = decoded / 4096U + (decoded % 4096U != 0U ? 1U : 0U);
    std::vector<std::byte> bytes{std::byte{8}, std::byte{8}, std::byte{12},
                                 static_cast<std::byte>(all_contexts ? 255U : 1U)};
    if (all_contexts) {
        for (unsigned int context = 0U; context < 256U; ++context) {
            bytes.insert(bytes.end(), {static_cast<std::byte>(context), std::byte{0}, std::byte{0}});
        }
    } else {
        bytes.insert(bytes.end(), {std::byte{0}, std::byte{0}, std::byte{0}, std::byte{7}, std::byte{255}});
        for (unsigned int symbol = 0U; symbol < 256U; ++symbol) {
            bytes.insert(bytes.end(), {static_cast<std::byte>(symbol), std::byte{1}, std::byte{0}});
        }
    }
    for (unsigned int i = 0U; i <= segments; ++i) {
        append_rans_word(bytes, i * 4U);
    }
    for (unsigned int i = 0U; i < segments; ++i) {
        append_rans_word(bytes, 1U << 23U);
    }
    return bytes;
}

}  // namespace

TEST_CASE(gpu_rans_reader_shared_singleton_fixture_matches_independent_wire) {
    REQUIRE_TRUE(
        std::ranges::equal(flitzzip_test::rans_singleton_payload(32U, 16U, 0U, 8U), flitzzip_test::kRansZero16));
    REQUIRE_TRUE(std::ranges::equal(flitzzip_test::rans_singleton_payload(513U, 8U, 8U, 8U, 255U),
                                    flitzzip_test::kRansSingleton8));
}

TEST_CASE(gpu_rans_reader_independent_payloads_and_segment_resets) {
    struct Fixture {
        std::span<const std::byte> payload;
        std::uint32_t decoded;
        std::uint8_t precision;
        std::uint8_t contexts;
        unsigned int pattern;
    };
    const std::array cases{Fixture{flitzzip_test::kRansZero16, 32U, 16U, 0U, 0U},
                           Fixture{flitzzip_test::kRansBinary8, 128U, 8U, 0U, 1U},
                           Fixture{flitzzip_test::kRansSegmented12, 513U, 12U, 8U, 1U},
                           Fixture{flitzzip_test::kRansSingleton8, 513U, 8U, 8U, 2U}};
    for (const auto& fixture : cases) {
        const flitzzip::GpuRansBlockView view(fixture.payload, fixture.decoded);
        REQUIRE_EQ(view.decoded_size(), fixture.decoded);
        REQUIRE_EQ(view.precision(), fixture.precision);
        REQUIRE_EQ(view.context_bits(), fixture.contexts);
        REQUIRE_EQ(view.segment_shift(), 8U);
        REQUIRE_EQ(view.segment_count(), (fixture.decoded + 255U) / 256U);
        std::vector<std::uint32_t> workspace(view.model_workspace_words() + 2U, 23U);
        std::vector<std::byte> output(fixture.decoded + 2U, std::byte{90});
        view.decode(std::span(output).subspan(1U, fixture.decoded),
                    std::span(workspace).subspan(1U, view.model_workspace_words()));
        REQUIRE_EQ(workspace.front(), 23U);
        REQUIRE_EQ(workspace.back(), 23U);
        REQUIRE_EQ(output.front(), std::byte{90});
        REQUIRE_EQ(output.back(), std::byte{90});
        for (std::size_t i = 0U; i < fixture.decoded; ++i) {
            const auto expected = fixture.pattern == 2U || (fixture.pattern == 1U && i % 2U != 0U) ? 255U : 0U;
            REQUIRE_EQ(output[i + 1U], static_cast<std::byte>(expected));
        }
        require_rans_rejection([&] { (void)view.stream(view.segment_count()); });
    }
}

TEST_CASE(gpu_rans_reader_full_width_singleton_and_complete_sparse_cdf) {
    const flitzzip::GpuRansBlockView singleton(flitzzip_test::kRansZero16, 32U);
    std::vector<std::uint32_t> words(singleton.model_workspace_words());
    singleton.prepare_models(words);
    REQUIRE_EQ(words.size(), 258U);
    REQUIRE_EQ(words[0], 1U);
    REQUIRE_EQ(words[1], 0U);
    for (std::size_t i = 2U; i < words.size(); ++i) {
        REQUIRE_EQ(words[i], 65536U);
    }
    const auto payload = rans_unused_row_fixture(false);
    const flitzzip::GpuRansBlockView view(payload, 1024U);
    words.resize(view.model_workspace_words());
    view.prepare_models(words);
    REQUIRE_EQ(words.size(), 256U + 2U * 257U);
    REQUIRE_EQ(words[1], 0U);
    REQUIRE_EQ(words[7], 256U + 257U);
    for (std::size_t symbol = 0; symbol <= 256U; ++symbol) {
        REQUIRE_EQ(words[words[7] + symbol], symbol);
    }
    std::vector<std::byte> output(1024U, std::byte{90});
    view.decode(output, words);
    REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{0}; }));
}

// For a singleton, frequency == 2^precision and start == slot == 0:
// the specified state remains L for every byte. Construct that wire invariant
// directly across every option, without calling a production encoder or model.
TEST_CASE(gpu_rans_reader_all_options_preserve_exact_singleton_state) {
    for (unsigned int precision = 8U; precision <= 16U; ++precision) {
        for (unsigned int context_bits = 0U; context_bits <= 8U; ++context_bits) {
            for (unsigned int shift = 8U; shift <= 12U; ++shift) {
                constexpr std::uint32_t decoded = 513U;
                const auto payload =
                    flitzzip_test::rans_singleton_payload(decoded, precision, context_bits, shift, 255U);
                const flitzzip::GpuRansBlockView view(payload, decoded);
                std::vector<std::uint32_t> workspace(view.model_workspace_words());
                std::vector<std::byte> output(decoded, std::byte{90});
                view.decode(output, workspace);
                REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{255}; }));
            }
        }
    }
}

TEST_CASE(gpu_rans_reader_maximum_context_inventory_has_bounded_caller_scratch) {
    const auto payload = rans_unused_row_fixture(true);
    const flitzzip::GpuRansBlockView view(payload, 65536U);
    REQUIRE_EQ(view.model_workspace_words(), 66048U);
    REQUIRE_EQ(view.segment_count(), 16U);
    std::vector<std::uint32_t> workspace(view.model_workspace_words());
    std::vector<std::byte> output(65536U, std::byte{90});
    view.decode(output, workspace);
    REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{0}; }));
    for (std::size_t context = 0; context < 256U; ++context) {
        REQUIRE_EQ(workspace[context], 256U + context * 257U);
    }
}

TEST_CASE(gpu_rans_reader_non_singleton_maximum_u16_frequency_is_full_width) {
    std::vector<std::byte> payload{std::byte{16},  std::byte{8},   std::byte{12},  std::byte{1}, std::byte{0},
                                   std::byte{0},   std::byte{0},   std::byte{7},   std::byte{1}, std::byte{0},
                                   std::byte{255}, std::byte{255}, std::byte{255}, std::byte{1}, std::byte{0}};
    append_rans_word(payload, 0U);
    append_rans_word(payload, 4U);
    append_rans_word(payload, 1U << 23U);
    const flitzzip::GpuRansBlockView view(payload, 32U);
    std::vector<std::uint32_t> workspace(view.model_workspace_words());
    view.prepare_models(workspace);
    const auto row = workspace[7];
    REQUIRE_EQ(workspace[row], 0U);
    for (std::size_t symbol = 1U; symbol < 256U; ++symbol) {
        REQUIRE_EQ(workspace[row + symbol], 65535U);
    }
    REQUIRE_EQ(workspace[row + 256U], 65536U);
    std::vector<std::byte> output(32U, std::byte{90});
    view.decode(output, workspace);
    REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{0}; }));
}

TEST_CASE(gpu_rans_reader_rejects_every_truncated_prefix_and_invalid_extent) {
    for (const auto payload : {std::span<const std::byte>(flitzzip_test::kRansZero16),
                               std::span<const std::byte>(flitzzip_test::kRansBinary8)}) {
        const auto decoded = payload.size() == flitzzip_test::kRansZero16.size() ? 32U : 128U;
        for (std::size_t size = 0; size < payload.size(); ++size) {
            require_rans_rejection([&] { (void)flitzzip::GpuRansBlockView(payload.first(size), decoded); });
        }
        for (const auto size : {0U, static_cast<std::uint32_t>(payload.size()), flitzzip::kMaxArchiveBlockBytes + 1U,
                                std::numeric_limits<std::uint32_t>::max()}) {
            require_rans_rejection([&] { (void)flitzzip::GpuRansBlockView(payload, size); });
        }
    }
}

TEST_CASE(gpu_rans_reader_rejects_noncanonical_models_and_offsets) {
    const auto reject_change = [](std::size_t offset, unsigned int value) {
        std::vector<std::byte> bytes(flitzzip_test::kRansBinary8.begin(), flitzzip_test::kRansBinary8.end());
        bytes.at(offset) = static_cast<std::byte>(value);
        require_rans_rejection([&] { (void)flitzzip::GpuRansBlockView(bytes, 128U); });
    };
    for (const auto precision : {7U, 17U, 255U}) {
        reject_change(0U, precision);
    }
    reject_change(1U, 9U);
    reject_change(2U, 7U);
    reject_change(2U, 13U);
    reject_change(3U, 1U);
    reject_change(4U, 1U);
    reject_change(9U, 0U);
    reject_change(6U, 255U);
    reject_change(7U, 0U);
    reject_change(7U, 127U);
    reject_change(7U, 129U);
    reject_change(12U, 1U);
    reject_change(16U, 3U);
    reject_change(16U, 255U);
    std::vector<std::byte> missing_initial(flitzzip_test::kRansBinary8.begin(), flitzzip_test::kRansBinary8.end());
    missing_initial[1] = std::byte{1};
    missing_initial[4] = std::byte{1};
    require_rans_rejection([&] { (void)flitzzip::GpuRansBlockView(missing_initial, 128U); });
    auto bytes = rans_unused_row_fixture(false);
    bytes[7] = std::byte{0};
    require_rans_rejection([&] { (void)flitzzip::GpuRansBlockView(bytes, 1024U); });
    bytes.assign(flitzzip_test::kRansZero16.begin(), flitzzip_test::kRansZero16.end());
    bytes.push_back(std::byte{0});
    require_rans_rejection([&] { (void)flitzzip::GpuRansBlockView(bytes, 32U); });
}

TEST_CASE(gpu_rans_reader_rejects_coded_state_and_missing_context_without_fallback) {
    std::vector<std::vector<std::byte>> corrupt;
    for (const auto state : {0U, (1U << 23U) - 1U, 1U << 31U, (1U << 23U) + 1U}) {
        std::vector<std::byte> bytes(flitzzip_test::kRansZero16.begin(), flitzzip_test::kRansZero16.end());
        bytes.resize(15U);
        append_rans_word(bytes, state);
        corrupt.push_back(std::move(bytes));
    }
    auto trailing = corrupt.front();
    trailing.resize(15U);
    trailing[11] = std::byte{5};
    append_rans_word(trailing, 1U << 23U);
    trailing.push_back(std::byte{0});
    corrupt.push_back(std::move(trailing));
    for (const auto& payload : corrupt) {
        const flitzzip::GpuRansBlockView view(payload, 32U);
        std::vector<std::uint32_t> workspace(view.model_workspace_words());
        std::vector<std::byte> output(32U);
        require_rans_rejection([&] { view.decode(output, workspace); });
        const flitzzip::GpuRansBlockView good(flitzzip_test::kRansZero16, 32U);
        good.decode(output, workspace);
        REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{0}; }));
    }
    std::vector<std::byte> missing(flitzzip_test::kRansBinary8.begin(), flitzzip_test::kRansBinary8.end());
    missing[1] = std::byte{8};
    const flitzzip::GpuRansBlockView view(missing, 128U);
    std::vector<std::uint32_t> workspace(view.model_workspace_words());
    std::vector<std::byte> output(128U);
    require_rans_rejection([&] { view.decode(output, workspace); });
}

TEST_CASE(gpu_rans_reader_rejects_truncated_renormalization_with_valid_framing) {
    std::vector<std::byte> bytes(flitzzip_test::kRansBinary8.begin(), flitzzip_test::kRansBinary8.end());
    bytes.pop_back();
    bytes[16] = std::byte{19};
    const flitzzip::GpuRansBlockView view(bytes, 128U);
    std::vector<std::uint32_t> workspace(view.model_workspace_words());
    std::vector<std::byte> output(128U);
    require_rans_rejection([&] { view.decode(output, workspace); });
}

TEST_CASE(gpu_rans_reader_admits_capacity_before_mutation_and_preserves_guards) {
    const flitzzip::GpuRansBlockView view(flitzzip_test::kRansZero16, 32U);
    std::vector<std::uint32_t> workspace(view.model_workspace_words() + 1U, 23U);
    std::vector<std::byte> output(32U, std::byte{90});
    require_rans_rejection([&] { view.decode(output, std::span(workspace).first(view.model_workspace_words() - 1U)); });
    require_rans_rejection([&] { view.decode(std::span(output).first(31U), workspace); });
    REQUIRE_TRUE(std::ranges::all_of(workspace, [](auto word) { return word == 23U; }));
    REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{90}; }));
    view.decode(output, workspace);
    REQUIRE_EQ(workspace.back(), 23U);
    REQUIRE_TRUE(std::ranges::all_of(output, [](auto byte) { return byte == std::byte{0}; }));
}

TEST_CASE(gpu_rans_reader_rejects_live_aliases_but_allows_unused_scratch_reuse) {
    std::vector<std::byte> source(32U, std::byte{90});
    std::ranges::copy(flitzzip_test::kRansZero16, source.begin());
    const flitzzip::GpuRansBlockView source_view{std::span(source).first(19U), 32U};
    std::vector<std::uint32_t> workspace(source_view.model_workspace_words(), 23U);
    const auto before = source;
    require_rans_rejection([&] { source_view.decode(source, workspace); });
    REQUIRE_EQ(source, before);
    const flitzzip::GpuRansBlockView view(flitzzip_test::kRansZero16, 32U);
    std::vector<std::uint32_t> combined(view.model_workspace_words() + 9U, 23U);
    auto bytes = std::as_writable_bytes(std::span(combined));
    const auto original = combined;
    require_rans_rejection([&] { view.decode(bytes.first(32U), combined); });
    REQUIRE_EQ(combined, original);
    std::ranges::copy(flitzzip_test::kRansZero16, bytes.begin());
    const flitzzip::GpuRansBlockView overlapped(bytes.first(19U), 32U);
    const auto payload_before = combined;
    require_rans_rejection([&] { overlapped.prepare_models(combined); });
    REQUIRE_EQ(combined, payload_before);
    view.decode(bytes.subspan(view.model_workspace_words() * 4U, 32U), combined);
    REQUIRE_EQ(combined.back(), 23U);
    REQUIRE_TRUE(std::ranges::all_of(bytes.subspan(view.model_workspace_words() * 4U, 32U),
                                     [](auto byte) { return byte == std::byte{0}; }));
}

TEST_CASE(private_neutron_complete_frame_limit_keeps_incumbent_on_tie) {
    using flitzzip::private_neutron::exclusive_payload_limit;
    using flitzzip::private_neutron::verify_trial;
    REQUIRE_EQ(exclusive_payload_limit(32U, 23U, 4U), 19U);
    REQUIRE_EQ(exclusive_payload_limit(32U, 24U, 4U), 20U);
    REQUIRE_EQ(exclusive_payload_limit(32U, 4U, 4U), 0U);
    REQUIRE_EQ(exclusive_payload_limit(32U, 3U, 4U), 0U);
    REQUIRE_EQ(exclusive_payload_limit(32U, 90U, 4U), 32U);
    REQUIRE_EQ(exclusive_payload_limit(flitzzip::kMaxArchiveBlockBytes, 90U, 4U), 86U);
    require_rans_rejection([&] { (void)exclusive_payload_limit(0U, 90U, 4U); });
    require_rans_rejection([&] {
        (void)exclusive_payload_limit(static_cast<std::size_t>(flitzzip::kMaxArchiveBlockBytes) + 1U, 90U, 4U);
    });

    const std::array<std::byte, 32> original{};
    std::array<std::byte, 32> output;
    output.fill(std::byte{90});
    std::array<std::uint32_t, 258> models;
    models.fill(23U);
    const auto before = output;
    const auto model_before = models;
    REQUIRE_TRUE(!verify_trial(original, flitzzip_test::kRansZero16, 23U, 4U, output, models));
    REQUIRE_TRUE(!verify_trial(original, flitzzip_test::kRansZero16, 22U, 4U, output, models));
    REQUIRE_TRUE(!verify_trial(original, {}, 4U, 4U, {}, {}));
    REQUIRE_EQ(output, before);
    REQUIRE_EQ(models, model_before);
}

TEST_CASE(private_neutron_strict_complete_improvement_requires_exact_cold_readback) {
    using flitzzip::private_neutron::verify_trial;
    const std::array<std::byte, 32> original{};
    std::array<std::byte, 34> guarded;
    guarded.fill(std::byte{90});
    std::array<std::uint32_t, 260> models;
    models.fill(23U);
    const auto decoded = std::span(guarded).subspan(1U, 32U);
    const auto scratch = std::span(models).subspan(1U);
    const auto result = verify_trial(original, flitzzip_test::kRansZero16, 24U, 4U, decoded, scratch);
    REQUIRE_TRUE(result.has_value());
    REQUIRE_EQ(result->complete_bytes, 23U);
    REQUIRE_EQ(result->payload_bytes, 19U);
    REQUIRE_EQ(result->used_model_words, 258U);
    REQUIRE_TRUE(std::ranges::equal(original, decoded));
    REQUIRE_EQ(guarded.front(), std::byte{90});
    REQUIRE_EQ(guarded.back(), std::byte{90});
    REQUIRE_EQ(models.front(), 23U);
    REQUIRE_EQ(models.back(), 23U);
    const auto maximum = std::numeric_limits<std::size_t>::max();
    const auto near_limit =
        verify_trial(original, flitzzip_test::kRansZero16, maximum, maximum - 20U, decoded, scratch);
    REQUIRE_TRUE(near_limit.has_value());
    REQUIRE_EQ(near_limit->complete_bytes, maximum - 1U);

    std::array<std::byte, 513> segmented_source{};
    for (std::size_t i = 1U; i < segmented_source.size(); i += 2U) {
        segmented_source[i] = std::byte{255};
    }
    std::array<std::byte, 513> segmented_output{};
    std::array<std::uint32_t, 770> segmented_workspace{};
    const auto segmented =
        verify_trial(segmented_source, flitzzip_test::kRansSegmented12, 52U, 6U, segmented_output, segmented_workspace);
    REQUIRE_TRUE(segmented.has_value());
    REQUIRE_EQ(segmented->complete_bytes, 51U);
    REQUIRE_EQ(segmented->used_model_words, 770U);
    REQUIRE_EQ(segmented_output, segmented_source);
}

TEST_CASE(private_neutron_winning_candidate_damage_or_source_mismatch_fails_closed) {
    using flitzzip::private_neutron::verify_trial;
    std::array<std::byte, 32> original{};
    std::array<std::byte, 32> output{};
    std::array<std::uint32_t, 258> models{};
    auto damaged = flitzzip_test::kRansZero16;
    damaged[17] = std::byte{0};
    require_rans_rejection([&] { (void)verify_trial(original, damaged, 24U, 4U, output, models); });
    require_rans_rejection([&] { (void)verify_trial(original, {}, 24U, 4U, output, models); });
    original[31] = std::byte{1};
    require_rans_rejection([&] { (void)verify_trial(original, flitzzip_test::kRansZero16, 24U, 4U, output, models); });
    REQUIRE_EQ(original.back(), std::byte{1});
}

TEST_CASE(private_neutron_used_scratch_cannot_modify_original_candidate_or_guards) {
    using flitzzip::private_neutron::verify_trial;
    std::array<std::byte, 32> original{};
    std::array<std::byte, 32> decoded;
    decoded.fill(std::byte{90});
    std::array<std::uint32_t, 258> models;
    models.fill(23U);
    const auto before_original = original;
    const auto before_decoded = decoded;
    const auto before_models = models;
    require_rans_rejection(
        [&] { (void)verify_trial(original, flitzzip_test::kRansZero16, 24U, 4U, original, models); });
    require_rans_rejection([&] {
        (void)verify_trial(original, flitzzip_test::kRansZero16, 24U, 4U, decoded, std::span(models).first(257U));
    });
    require_rans_rejection([&] {
        (void)verify_trial(original, flitzzip_test::kRansZero16, 24U, 4U, std::span(decoded).first(31U), models);
    });
    auto model_bytes = std::as_writable_bytes(std::span(models));
    require_rans_rejection(
        [&] { (void)verify_trial(model_bytes.first(32U), flitzzip_test::kRansZero16, 24U, 4U, decoded, models); });
    REQUIRE_EQ(original, before_original);
    REQUIRE_EQ(decoded, before_decoded);
    REQUIRE_EQ(models, before_models);

    std::ranges::copy(flitzzip_test::kRansZero16, original.begin());
    const auto aliased = original;
    require_rans_rejection(
        [&] { (void)verify_trial(original, std::span(original).first(19U), 24U, 4U, decoded, models); });
    REQUIRE_EQ(original, aliased);
    REQUIRE_EQ(decoded, before_decoded);
    REQUIRE_EQ(models, before_models);
}

TEST_CASE(private_neutron_cpu_rans_encoder_matches_independent_existing_wire) {
    using namespace flitzzip::private_neutron;
    struct Fixture {
        std::span<const std::byte> payload;
        std::uint32_t decoded;
        CpuRansCandidate candidate;
        unsigned pattern;
    };
    const std::array cases{
        Fixture{flitzzip_test::kRansZero16, 32U, {16U, 0U, 8U}, 0U},
        Fixture{flitzzip_test::kRansBinary8, 128U, {8U, 0U, 8U}, 1U},
        Fixture{flitzzip_test::kRansSegmented12, 513U, {12U, 8U, 8U}, 1U},
        Fixture{flitzzip_test::kRansSingleton8, 513U, {8U, 8U, 8U}, 2U},
    };
    for (const auto& fixture : cases) {
        std::vector<std::byte> source(fixture.decoded);
        for (std::size_t i = 0U; i < source.size(); ++i) {
            if (fixture.pattern == 2U || (fixture.pattern == 1U && i % 2U != 0U)) {
                source[i] = std::byte{255};
            }
        }
        const auto plan = cpu_rans_workspace_requirements(source.size());
        REQUIRE_EQ(plan.retained_frame_bytes, 2U * source.size());
        REQUIRE_EQ(plan.readback_bytes, source.size() + kCpuRansMaxModelWords * sizeof(std::uint32_t));
        CpuRansEncoder encoder(source, plan.logical_host_bytes);
        auto body = encoder.encode(fixture.candidate, source.size());
        REQUIRE_TRUE(body.has_value());
        REQUIRE_TRUE(std::ranges::equal(*body, fixture.payload));
        REQUIRE_TRUE(!encoder.encode(fixture.candidate, fixture.payload.size()));
        REQUIRE_TRUE(std::ranges::equal(*body, fixture.payload));
        std::vector<std::byte> decoded(source.size());
        std::vector<std::uint32_t> models(kCpuRansMaxModelWords);
        const auto verified = verify_trial(source, *body, fixture.payload.size() + 1U, 0U, decoded, models);
        REQUIRE_TRUE(verified.has_value());
        REQUIRE_EQ(decoded, source);
    }
}

TEST_CASE(private_neutron_cpu_rans_complete_frame_ties_and_cold_readback) {
    using namespace flitzzip::private_neutron;
    const std::array<std::byte, 32U> source{};
    CpuRansEncoder encoder(source, cpu_rans_workspace_requirements(source.size()).logical_host_bytes);
    const std::array candidates{CpuRansCandidate{16U, 0U, 8U}, CpuRansCandidate{8U, 0U, 8U},
                                CpuRansCandidate{16U, 0U, 8U}};
    std::array<std::byte, 34U> output;
    output.fill(std::byte{90});
    std::vector<std::uint32_t> models(kCpuRansMaxModelWords + 2U, 23U);
    const auto decoded = std::span(output).subspan(1U, source.size());
    const auto workspace = std::span(models).subspan(1U, kCpuRansMaxModelWords);
    const auto before = output;
    const auto model_before = models;
    REQUIRE_TRUE(!encoder.encode_best_verified(candidates, 23U, 4U, decoded, workspace));
    REQUIRE_TRUE(!encoder.encode_best_verified(candidates, 4U, 4U, {}, {}));
    REQUIRE_TRUE(!encoder.encode_best_verified({}, 24U, 4U, {}, {}));
    REQUIRE_EQ(output, before);
    REQUIRE_EQ(models, model_before);
    const auto result = encoder.encode_best_verified(candidates, 24U, 4U, decoded, workspace);
    REQUIRE_TRUE(result.has_value());
    REQUIRE_EQ(result->candidate_index, 0U);
    REQUIRE_EQ(result->verification.complete_bytes, 23U);
    REQUIRE_EQ(result->verification.payload_bytes, 19U);
    REQUIRE_EQ(result->verification.used_model_words, 258U);
    REQUIRE_TRUE(std::ranges::equal(result->payload, flitzzip_test::kRansZero16));
    REQUIRE_TRUE(std::ranges::equal(decoded, source));
    REQUIRE_EQ(output.front(), std::byte{90});
    REQUIRE_EQ(output.back(), std::byte{90});
    REQUIRE_EQ(models.front(), 23U);
    REQUIRE_TRUE(std::ranges::all_of(std::span(models).subspan(259U), [](auto value) { return value == 23U; }));
    const auto alternate = encoder.encode_best(std::span(candidates).subspan(1U), source.size());
    REQUIRE_TRUE(alternate.has_value());
    REQUIRE_EQ(alternate->candidate_index, 0U);
    REQUIRE_EQ(alternate->payload.size(), result->payload.size());
    REQUIRE_TRUE(alternate->payload != result->payload);
}

TEST_CASE(private_neutron_cpu_rans_admission_precedes_callbacks_and_scratch_writes) {
    using namespace flitzzip::private_neutron;
    std::array<std::byte, 32U> source{};
    const auto plan = cpu_rans_workspace_requirements(source.size());
    const CpuRansCandidate valid{16U, 0U, 8U};
    const std::array slate{valid};
    std::array<std::byte, 32U> decoded;
    decoded.fill(std::byte{90});
    std::vector<std::uint32_t> models(kCpuRansMaxModelWords, 23U);
    const auto before_source = source;
    const auto before_decoded = decoded;
    const auto before_models = models;
    CpuRansEncoder encoder(source, plan.logical_host_bytes);
    unsigned calls = 0U;
    const auto checkpoint = [&] { ++calls; };
    require_rans_rejection([&] { (void)cpu_rans_workspace_requirements(0U); });
    require_rans_rejection(
        [&] { (void)cpu_rans_workspace_requirements(static_cast<std::size_t>(flitzzip::kMaxArchiveBlockBytes) + 1U); });
    require_rans_rejection([&] {
        CpuRansEncoder denied(source, plan.logical_host_bytes - 1U);
        (void)denied;
    });
    require_rans_rejection([&] { (void)encoder.encode(valid, source.size() + 1U, checkpoint); });
    for (const auto invalid :
         {CpuRansCandidate{7U, 0U, 8U}, CpuRansCandidate{17U, 0U, 8U}, CpuRansCandidate{8U, 9U, 8U},
          CpuRansCandidate{8U, 0U, 7U}, CpuRansCandidate{8U, 0U, 13U}}) {
        const std::array invalid_slate{valid, invalid};
        require_rans_rejection([&] { (void)encoder.encode_best(invalid_slate, source.size(), checkpoint); });
    }
    const std::vector<CpuRansCandidate> excessive(kCpuRansMaxCandidates + 1U, valid);
    require_rans_rejection([&] { (void)encoder.encode_best(excessive, source.size(), checkpoint); });
    require_rans_rejection(
        [&] { (void)encoder.encode_best_verified(slate, 24U, 4U, std::span(decoded).first(31U), models, checkpoint); });
    require_rans_rejection([&] {
        (void)encoder.encode_best_verified(slate, 24U, 4U, decoded, std::span(models).first(258U), checkpoint);
    });
    require_rans_rejection([&] { (void)encoder.encode_best_verified(slate, 24U, 4U, source, models, checkpoint); });
    const auto model_bytes = std::as_writable_bytes(std::span(models));
    require_rans_rejection([&] {
        (void)encoder.encode_best_verified(slate, 24U, 4U, model_bytes.first(source.size()), models, checkpoint);
    });
    const auto owned_bytes = std::as_writable_bytes(std::span(&encoder, 1U));
    require_rans_rejection([&] {
        (void)encoder.encode_best_verified(slate, 24U, 4U, owned_bytes.first(source.size()), models, checkpoint);
    });
    CpuRansEncoder aliased(model_bytes.first(source.size()), plan.logical_host_bytes);
    require_rans_rejection([&] { (void)aliased.encode_best_verified(slate, 24U, 4U, decoded, models, checkpoint); });
    REQUIRE_EQ(calls, 0U);
    REQUIRE_EQ(source, before_source);
    REQUIRE_EQ(decoded, before_decoded);
    REQUIRE_EQ(models, before_models);

    // Caller callbacks may change the original slate but never the admitted
    // immutable copy. Invalidating both original entries before encoding must
    // preserve the first complete-frame winner and all required cold bytes.
    std::array mutable_slate{valid, CpuRansCandidate{8U, 0U, 8U}};
    unsigned mutation_calls = 0U;
    const auto mutate = [&] {
        ++mutation_calls;
        mutable_slate[0] = {7U, 9U, 8U};
        mutable_slate[1] = {17U, 0U, 13U};
    };
    const auto frozen = encoder.encode_best(mutable_slate, source.size(), mutate);
    REQUIRE_TRUE(frozen.has_value());
    REQUIRE_EQ(frozen->candidate_index, 0U);
    REQUIRE_TRUE(std::ranges::equal(frozen->payload, flitzzip_test::kRansZero16));
    REQUIRE_TRUE(mutation_calls > 0U);
    mutable_slate = {valid, CpuRansCandidate{8U, 0U, 8U}};
    mutation_calls = 0U;
    const auto frozen_verified = encoder.encode_best_verified(mutable_slate, 24U, 4U, decoded, models, mutate);
    REQUIRE_TRUE(frozen_verified.has_value());
    REQUIRE_EQ(frozen_verified->candidate_index, 0U);
    REQUIRE_TRUE(std::ranges::equal(frozen_verified->payload, flitzzip_test::kRansZero16));
    REQUIRE_EQ(decoded, source);
    REQUIRE_TRUE(mutation_calls > 0U);

    unsigned canceled = 0U;
    require_rans_rejection([&] {
        (void)encoder.encode(valid, source.size(), [&] {
            if (++canceled == 2U) {
                throw flitzzip::ArchiveError("fixture cancellation");
            }
        });
    });
    REQUIRE_EQ(canceled, 2U);
    require_rans_rejection(
        [&] { (void)encoder.encode(valid, source.size(), [&] { (void)encoder.encode(valid, source.size()); }); });
    const auto recovered = encoder.encode(valid, source.size());
    REQUIRE_TRUE(recovered.has_value());
    REQUIRE_TRUE(std::ranges::equal(*recovered, flitzzip_test::kRansZero16));
}

TEST_CASE(private_neutron_cpu_rans_all_legal_singleton_profiles_and_maximum_extent) {
    using namespace flitzzip::private_neutron;
    const std::vector<std::byte> singleton(513U, std::byte{255});
    CpuRansEncoder encoder(singleton, cpu_rans_workspace_requirements(singleton.size()).logical_host_bytes);
    std::size_t count = 0U;
    for (std::uint32_t precision = 8U; precision <= 16U; ++precision) {
        for (std::uint32_t bits = 0U; bits <= 8U; ++bits) {
            for (std::uint32_t shift = 8U; shift <= 12U; ++shift) {
                const auto actual = encoder.encode({precision, bits, shift}, singleton.size());
                const auto expected = flitzzip_test::rans_singleton_payload(513U, precision, bits, shift, 255U);
                REQUIRE_TRUE(actual.has_value());
                REQUIRE_EQ(*actual, expected);
                ++count;
            }
        }
    }
    REQUIRE_EQ(count, kCpuRansMaxCandidates);
    const auto maximum = flitzzip::kMaxArchiveBlockBytes;
    const std::vector<std::byte> source(maximum);
    const auto plan = cpu_rans_workspace_requirements(source.size());
    REQUIRE_EQ(plan.offset_bytes, (65536U + 1U) * sizeof(std::uint32_t));
    REQUIRE_EQ(plan.retained_frame_bytes, 2U * source.size());
    CpuRansEncoder large(source, plan.logical_host_bytes);
    const auto expected = flitzzip_test::rans_singleton_payload(maximum, 16U, 0U, 12U);
    REQUIRE_EQ(expected.size(), 32779U);
    REQUIRE_TRUE(!large.encode({16U, 0U, 12U}, expected.size()));
    const auto actual = large.encode({16U, 0U, 12U}, expected.size() + 1U);
    REQUIRE_TRUE(actual.has_value());
    REQUIRE_EQ(*actual, expected);
    std::vector<std::byte> decoded(source.size(), std::byte{90});
    std::vector<std::uint32_t> models(kCpuRansMaxModelWords, 23U);
    const auto verified = verify_trial(source, *actual, expected.size() + 1U, 0U, decoded, models);
    REQUIRE_TRUE(verified.has_value());
    REQUIRE_EQ(verified->used_model_words, 258U);
    REQUIRE_EQ(decoded, source);
}

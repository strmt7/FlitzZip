#include "test_util.hpp"

#include "Ppmd7.h"
#include "lzma/bounded_sdk_allocator.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace {

class GuardOutput final : public IByteOut {
  public:
    GuardOutput() noexcept : IByteOut{write} {}

    void reset() noexcept {
        bytes.fill(0);
        size = 0;
        overflow = false;
    }

    std::array<Byte, 1024> bytes{};
    std::size_t size = 0;
    bool overflow = false;

  private:
    static void write(IByteOutPtr stream, Byte value) noexcept {
        auto& self = *const_cast<GuardOutput*>(static_cast<const GuardOutput*>(stream));
        if (self.size == self.bytes.size()) {
            self.overflow = true;
        } else {
            self.bytes[self.size++] = value;
        }
    }
};

class GuardFixture final {
  public:
    GuardFixture() {
        Ppmd7_Construct(&model);
        REQUIRE_TRUE(Ppmd7_Alloc(&model, 65536U, &allocator));
        reset();
    }
    GuardFixture(const GuardFixture&) = delete;
    GuardFixture& operator=(const GuardFixture&) = delete;
    ~GuardFixture() {
        model.rc.enc.Stream = nullptr;
        Ppmd7_Free(&model, &allocator);
    }

    void reset() noexcept {
        Ppmd7_Init(&model, 6U);
        output.reset();
        model.rc.enc = CPpmd7z_RangeEnc{};
        model.rc.enc.Stream = &output;
        Ppmd7z_Init_RangeEnc(&model);
    }

    void encode(std::span<const Byte> input) noexcept {
        if (!input.empty()) {
            Ppmd7z_EncodeSymbols(&model, input.data(), input.data() + input.size());
        }
    }

    void check_refusal(Byte symbol) {
        const auto written = output.size;
        encode(std::span<const Byte>(&symbol, 1));
        REQUIRE_EQ(model.rc.enc.Range, 0U);
        REQUIRE_EQ(output.size, written);
        Ppmd7z_Flush_RangeEnc(&model);
        encode(std::span<const Byte>(&symbol, 1));
        REQUIRE_EQ(model.rc.enc.Range, 0U);
        REQUIRE_EQ(output.size, written);
        REQUIRE_TRUE(!output.overflow);
    }

    flitzzip::BoundedSdkAllocator allocator{131072U};
    CPpmd7 model{};
    GuardOutput output;
};

constexpr std::array<Byte, 16> kControl{'a', 'b', 'a', 'b', 'c', 'a', 'b', 'c', 'a', 'a', 'b', 'b', 'c', 'a', 'b', 'c'};

std::array<Byte, 1024> valid_frame(GuardFixture& fixture, std::size_t& extent) {
    fixture.reset();
    fixture.encode(kControl);
    REQUIRE_TRUE(fixture.model.rc.enc.Range != 0U);
    Ppmd7z_Flush_RangeEnc(&fixture.model);
    REQUIRE_TRUE(!fixture.output.overflow);
    REQUIRE_TRUE(fixture.output.size >= 5U);
    extent = fixture.output.size;
    return fixture.output.bytes;
}

void check_reset(GuardFixture& fixture, const std::array<Byte, 1024>& expected, std::size_t extent) {
    std::size_t actual_extent = 0;
    const auto actual = valid_frame(fixture, actual_extent);
    REQUIRE_EQ(actual_extent, extent);
    REQUIRE_EQ(actual, expected);
}

enum class InvalidInterval {
    ZeroTotal,
    TooSmallTotal,
    ZeroFrequency,
    ZeroPriorRange,
    SmallPriorRange,
    LowOverflow,
    ZeroStats,
    TooManyStats
};

}  // namespace

TEST_CASE(ppmd_range_guard_invalid_interval_sticky_and_reset) {
    GuardFixture fixture;
    std::size_t extent = 0;
    const auto expected = valid_frame(fixture, extent);
    constexpr std::array cases{InvalidInterval::ZeroTotal,       InvalidInterval::TooSmallTotal,
                               InvalidInterval::ZeroFrequency,   InvalidInterval::ZeroPriorRange,
                               InvalidInterval::SmallPriorRange, InvalidInterval::LowOverflow,
                               InvalidInterval::ZeroStats,       InvalidInterval::TooManyStats};
    for (const auto invalid : cases) {
        fixture.reset();
        auto& model = fixture.model;
        auto* context = model.MinContext;
        REQUIRE_EQ(context->NumStats, 256U);
        auto* states = Ppmd7_GetStats(&model, context);
        Byte symbol = states[0].Symbol;
        switch (invalid) {
        case InvalidInterval::ZeroTotal:
            context->Union2.SummFreq = 0;
            break;
        case InvalidInterval::TooSmallTotal:
            context->Union2.SummFreq = 1;
            symbol = states[255].Symbol;
            break;
        case InvalidInterval::ZeroFrequency:
            states[0].Freq = 0;
            break;
        case InvalidInterval::ZeroPriorRange:
            model.rc.enc.Range = 0;
            break;
        case InvalidInterval::SmallPriorRange:
            model.rc.enc.Range = 1;
            break;
        case InvalidInterval::LowOverflow:
            model.rc.enc.Low = std::numeric_limits<UInt64>::max();
            symbol = states[1].Symbol;
            break;
        case InvalidInterval::ZeroStats:
            context->NumStats = 0;
            break;
        case InvalidInterval::TooManyStats:
            context->NumStats = 257;
            break;
        }
        // Each directed invalid field is installed in a real, otherwise
        // allocated current encoder model. No old vulnerable encoder is run.
        fixture.check_refusal(symbol);
        check_reset(fixture, expected, extent);
    }
}

TEST_CASE(ppmd_range_guard_invalid_binary_probability_sticky_and_reset) {
    GuardFixture fixture;
    std::size_t extent = 0;
    const auto expected = valid_frame(fixture, extent);
    for (const UInt16 poison : {UInt16{0}, static_cast<UInt16>(PPMD_BIN_SCALE)}) {
        fixture.reset();
        // Reach a genuine one-state context by ordinary valid encoding,
        // never by fabricating the context or its internal pointers.
        const Byte symbol = 'a';
        for (unsigned step = 0; step < 128 && fixture.model.MinContext->NumStats != 1; ++step) {
            fixture.encode(std::span<const Byte>(&symbol, 1));
            REQUIRE_TRUE(fixture.model.rc.enc.Range != 0U);
        }
        REQUIRE_EQ(fixture.model.MinContext->NumStats, 1U);
        auto* model = &fixture.model;
        auto* probability = Ppmd7_GetBinSumm(model);
        REQUIRE_TRUE(*probability > 0 && *probability < PPMD_BIN_SCALE);
        *probability = poison;
        const Byte selected = Ppmd7Context_OneState(fixture.model.MinContext)->Symbol;
        fixture.check_refusal(selected);
        check_reset(fixture, expected, extent);
    }
}

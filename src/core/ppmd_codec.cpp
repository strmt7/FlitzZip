#include "core/ppmd_codec.hpp"
#include "core/ppmd_block.hpp"
#include "lzma/bounded_sdk_allocator.hpp"

#include "Ppmd7.h"

#include <algorithm>
#include <array>

namespace flitzzip {
namespace {

constexpr std::uint64_t kModelFixedBytes = 1024U * 1024U;
constexpr std::size_t kPpmdCheckpointBytes = 65536U;
constexpr std::array<unsigned, 4> kPpmdOrders{6U, 8U, 10U, 12U};

// Purpose: Charge the exact model memory tier and fixed callback/owner state.
// Inputs: Admitted decoded byte count. Outputs: Hard allocator and fixed workspace bound.
std::uint64_t model_workspace(std::size_t extent) {
    return native_ppmd_model_bytes(extent) + kModelFixedBytes;
}

class PpmdRangeOutput final : public IByteOut {
  public:
    PpmdRangeOutput() : IByteOut{write} {}
    void reset(std::span<std::byte> destination) noexcept {
        destination_ = destination;
        size_ = 0U;
        overflow_ = false;
    }
    [[nodiscard]] auto size() const noexcept {
        return size_;
    }
    [[nodiscard]] bool overflow() const noexcept {
        return overflow_;
    }

  private:
    // Purpose: Emit one bounded range byte without allocating or throwing across the C interface.
    // Inputs: SDK stream and emitted byte. Outputs: Appends to the borrowed span or latches overflow.
    static void write(IByteOutPtr stream, Byte value) noexcept {
        auto& self = *const_cast<PpmdRangeOutput*>(static_cast<const PpmdRangeOutput*>(stream));
        if (self.size_ == self.destination_.size()) {
            self.overflow_ = true;
        } else {
            self.destination_[self.size_++] = static_cast<std::byte>(value);
        }
    }

    std::span<std::byte> destination_;
    std::size_t size_ = 0U;
    bool overflow_ = false;
};

class PpmdRangeInput final : public IByteIn {
  public:
    PpmdRangeInput() : IByteIn{read} {}
    void reset(std::span<const std::byte> source) noexcept {
        source_ = source;
        position_ = 0U;
        exhausted_ = false;
    }
    [[nodiscard]] bool exhausted() const noexcept {
        return exhausted_;
    }
    [[nodiscard]] bool finished() const noexcept {
        return !exhausted_ && position_ == source_.size();
    }

  private:
    // Purpose: Supply a byte from an exact borrowed range stream.
    // Inputs: SDK stream. Outputs: Next byte or a latched exhausted result, without crossing the C ABI.
    static Byte read(IByteInPtr stream) noexcept {
        auto& self = *const_cast<PpmdRangeInput*>(static_cast<const PpmdRangeInput*>(stream));
        if (self.position_ == self.source_.size()) {
            self.exhausted_ = true;
            return 0U;
        }
        return std::to_integer<Byte>(self.source_[self.position_++]);
    }

    std::span<const std::byte> source_;
    std::size_t position_ = 0U;
    bool exhausted_ = false;
};

// Each native range operation borrows bytes only while this binding exists.
// The callback object itself belongs to the nonmovable model owner; clearing
// both the SDK stream pointer and the borrowed span also covers overflow and
// checkpoint unwinding. No short-lived stack callback is stored in the model.
template <typename Range, typename Adapter> class PpmdStreamBinding {
  public:
    template <typename Span>
    PpmdStreamBinding(Range& range, Adapter& adapter, Span bytes) noexcept : range_(range), adapter_(adapter) {
        adapter_.reset(bytes);
        range_.Stream = &adapter_;
    }
    PpmdStreamBinding(const PpmdStreamBinding&) = delete;
    PpmdStreamBinding& operator=(const PpmdStreamBinding&) = delete;
    ~PpmdStreamBinding() {
        range_.Stream = nullptr;
        adapter_.reset({});
    }
    [[nodiscard]] Adapter& stream() noexcept {
        return adapter_;
    }

  private:
    Range& range_;
    Adapter& adapter_;
};

class PpmdModel {
  public:
    // Purpose: Own one SDK model, its callback objects and its bounded
    // allocator for sequential independent trials without repeated allocation.
    // Inputs: Exact admitted decoded extent. Outputs: Fully allocated model or throws.
    explicit PpmdModel(std::size_t extent) : allocator_(model_workspace(extent)) {
        Ppmd7_Construct(&model_);
        if (!Ppmd7_Alloc(&model_, native_ppmd_model_bytes(extent), &allocator_)) {
            throw ArchiveError("native PPMd model allocation failed");
        }
    }
    PpmdModel(const PpmdModel&) = delete;
    PpmdModel& operator=(const PpmdModel&) = delete;
    ~PpmdModel() {
        Ppmd7_Free(&model_, &allocator_);
    }

    [[nodiscard]] CPpmd7& get() noexcept {
        return model_;
    }

    [[nodiscard]] auto bind_output(std::span<std::byte> destination) noexcept {
        model_.rc.enc = CPpmd7z_RangeEnc{};
        return PpmdStreamBinding(model_.rc.enc, output_, destination);
    }
    [[nodiscard]] auto bind_input(std::span<const std::byte> source) noexcept {
        model_.rc.dec = CPpmd7_RangeDec{};
        return PpmdStreamBinding(model_.rc.dec, input_, source);
    }

  private:
    BoundedSdkAllocator allocator_;
    CPpmd7 model_;
    PpmdRangeOutput output_;
    PpmdRangeInput input_;
};

// Purpose: Limit context-model trials to a fixed, distributed byte-level text score.
// Inputs: Stable admitted source. Outputs: True when at least 85% of eight 1 KiB samples are printable/whitespace.
bool ppmd_trial_eligible(std::span<const std::byte> source) noexcept {
    constexpr std::size_t sample_bytes = 1024U;
    constexpr std::size_t windows = 8U;
    std::size_t printable = 0U;
    for (std::size_t i = 0; i < windows; ++i) {
        const auto start = (source.size() - sample_bytes) * i / (windows - 1U);
        for (const auto byte : source.subspan(start, sample_bytes)) {
            const auto value = std::to_integer<unsigned>(byte);
            printable += (value >= 32U && value <= 126U) || value == 9U || value == 10U || value == 13U;
        }
    }
    return printable * 100U >= 85U * sample_bytes * windows;
}

// Purpose: Encode one complete PPMd range frame within the actual incumbent size ceiling.
// Inputs: Reusable model, source, order, exclusive raw-frame span and borrowed checkpoint.
// Outputs: Exact raw byte count or empty on overflow; only complete flushed frames can win.
std::optional<std::size_t> encode_ppmd_trial(PpmdModel& owner, std::span<const std::byte> source, unsigned order,
                                             std::span<std::byte> destination, const ProgressCheckpoint* checkpoint) {
    auto& model = owner.get();
    Ppmd7_Init(&model, order);
    auto binding = owner.bind_output(destination);
    const auto& output = binding.stream();
    Ppmd7z_Init_RangeEnc(&model);
    const auto* bytes = reinterpret_cast<const Byte*>(source.data());
    for (std::size_t offset = 0; offset < source.size();) {
        if (checkpoint && *checkpoint) {
            (*checkpoint)();
        }
        const auto count = std::min(kPpmdCheckpointBytes, source.size() - offset);
        Ppmd7z_EncodeSymbols(&model, bytes + offset, bytes + offset + count);
        // A zero range is the checked SDK encoder's sticky invalid-interval state.
        if (output.overflow() || model.rc.enc.Range == 0U) {
            return std::nullopt;
        }
        offset += count;
    }
    Ppmd7z_Flush_RangeEnc(&model);
    return output.overflow() || model.rc.enc.Range == 0U ? std::nullopt : std::optional{output.size()};
}

}  // namespace

std::uint64_t estimate_native_ppmd_encode_workspace(std::size_t block_bytes) {
    return model_workspace(block_bytes) + 2ULL * block_bytes;
}

std::uint64_t estimate_native_ppmd_decode_workspace(std::size_t block_bytes) {
    return model_workspace(block_bytes);
}

namespace {

// Purpose: Select a complete PPMd candidate with strict incumbent gain and order-stable internal ties.
// Inputs: Stable source, external ceiling, admitted trial sequence and checkpoint.
// Outputs: Smallest complete payload with lowest-order tie selection, independent of trial execution order.
std::optional<std::vector<std::byte>> select_ppmd_trials(std::span<const std::byte> source,
                                                         std::size_t previous_stored_bytes,
                                                         std::span<const unsigned> orders,
                                                         const ProgressCheckpoint* checkpoint) {
    (void)native_ppmd_model_bytes(source.size());
    if (previous_stored_bytes > source.size()) {
        throw ArchiveError("native PPMd candidate ceiling exceeds source");
    }
    if (previous_stored_bytes <= kNativePpmdMinPayloadBytes || !ppmd_trial_eligible(source)) {
        return std::nullopt;
    }
    PpmdModel owner(source.size());
    std::vector<std::byte> trial(previous_stored_bytes - 1U);
    std::optional<std::vector<std::byte>> best;
    auto ceiling = previous_stored_bytes;
    unsigned best_order = 0U;
    for (const auto order : orders) {
        const bool prefer_equal = best.has_value() && order < best_order;
        if (ceiling <= kNativePpmdMinPayloadBytes && !prefer_equal) {
            continue;
        }
        const auto raw_limit = ceiling - (prefer_equal ? 1U : 2U);
        const auto raw = encode_ppmd_trial(owner, source, order, std::span(trial).subspan(1U, raw_limit), checkpoint);
        if (raw) {
            trial.front() = static_cast<std::byte>(order);
            ceiling = *raw + 1U;
            best_order = order;
            best.emplace(trial.begin(), trial.begin() + static_cast<std::ptrdiff_t>(ceiling));
        }
    }
    return best;
}

}  // namespace

std::optional<std::vector<std::byte>> select_native_ppmd_payload(std::span<const std::byte> source,
                                                                 std::size_t previous_stored_bytes,
                                                                 const ProgressCheckpoint* checkpoint) {
    return select_ppmd_trials(source, previous_stored_bytes, kPpmdOrders, checkpoint);
}

std::optional<std::vector<std::byte>> select_native_ppmd_payload_with_orders(std::span<const std::byte> source,
                                                                             std::size_t previous_stored_bytes,
                                                                             std::span<const unsigned> orders,
                                                                             const ProgressCheckpoint* checkpoint) {
    if (orders.empty() || orders.size() > kPpmdOrders.size()) {
        throw ArchiveError("native PPMd trial count differs");
    }
    for (std::size_t i = 0U; i < orders.size(); ++i) {
        if (!native_ppmd_order_valid(orders[i]) ||
            std::ranges::find(orders.first(i), orders[i]) != orders.first(i).end()) {
            throw ArchiveError("native PPMd trial order differs");
        }
    }
    return select_ppmd_trials(source, previous_stored_bytes, orders, checkpoint);
}

void restore_native_ppmd_payload(std::span<const std::byte> payload, std::span<std::byte> output) {
    if (output.size() > kNativePpmdMaxBlockBytes || payload.size() > output.size()) {
        throw ArchiveError("native PPMd payload extent is outside its limits");
    }
    const auto block = BlockDescriptor{.kind = BlockKind::CpuPpmd,
                                       .uncompressed_len = static_cast<std::uint32_t>(output.size()),
                                       .encoded_len = static_cast<std::uint32_t>(payload.size())};
    validate_native_ppmd_header(block, payload);
    PpmdModel owner(output.size());
    auto& model = owner.get();
    Ppmd7_Init(&model, std::to_integer<unsigned>(payload.front()));
    auto binding = owner.bind_input(payload.subspan(kNativePpmdPrefixBytes));
    const auto& input = binding.stream();
    if (!Ppmd7z_RangeDec_Init(&model.rc.dec) || input.exhausted()) {
        throw ArchiveError("native PPMd range initialization failed");
    }
    for (auto& byte : output) {
        const auto symbol = Ppmd7z_DecodeSymbol(&model);
        if (input.exhausted() || symbol < 0 || symbol > 255) {
            throw ArchiveError("native PPMd frame failed to restore");
        }
        byte = static_cast<std::byte>(symbol);
    }
    if (!input.finished() || !Ppmd7z_RangeDec_IsFinishedOK(&model.rc.dec)) {
        throw ArchiveError("native PPMd frame extent differs");
    }
}

}  // namespace flitzzip

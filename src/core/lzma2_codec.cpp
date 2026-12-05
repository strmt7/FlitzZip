#include "core/lzma2_codec.hpp"
#include "core/lzma2_block.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "lzma/bounded_sdk_allocator.hpp"

#include "LzFind.h"
#include "Lzma2Dec.h"
#include "Lzma2Enc.h"

#include <algorithm>
#include <array>
#include <bit>
#include <exception>
#include <memory>
#include <mutex>
#include <string>

namespace flitzzip {
namespace {

constexpr std::uint64_t kMiB = 1024U * 1024U;
constexpr std::uint64_t kSdkFixedBytes = 8U * kMiB;

struct EncoderEffort {
    int level;
    int fast_bytes = 0;
    unsigned cycles = 0;
};

constexpr std::array kEfforts{EncoderEffort{6}, EncoderEffort{9}, EncoderEffort{9, 273, 512}};

// Purpose: Charge SDK dictionary, match-finder tables and fixed encoder state.
// Inputs: Admitted dictionary. Outputs: Hard allocator ceiling (including bounded direct-input state).
std::uint64_t sdk_encoder_limit(std::size_t dictionary) {
    return 24ULL * dictionary + kSdkFixedBytes;
}

// Purpose: Invoke a borrowed synchronous progress checkpoint when one was supplied.
// Inputs: Optional callback. Outputs: Returns or propagates caller cancellation.
void invoke_checkpoint(const ProgressCheckpoint* checkpoint) {
    if (checkpoint && *checkpoint) {
        (*checkpoint)();
    }
}

// Captures cancellation at the C ABI without allowing exceptions to cross SDK frames.
class Lzma2Progress final : public ICompressProgress {
  public:
    explicit Lzma2Progress(const ProgressCheckpoint* checkpoint)
        : ICompressProgress{observe}, checkpoint_(checkpoint) {}
    void rethrow_if_cancelled() const {
        if (failure_) {
            std::rethrow_exception(failure_);
        }
    }

  private:
    // Purpose: Forward an SDK progress boundary to the owning C++ checkpoint.
    // Inputs: SDK callback owner and progress counters. Outputs: SDK success or progress error.
    static SRes observe(ICompressProgressPtr observer, UInt64, UInt64) noexcept {
        auto& self = *const_cast<Lzma2Progress*>(static_cast<const Lzma2Progress*>(observer));
        try {
            invoke_checkpoint(self.checkpoint_);
            return SZ_OK;
        } catch (...) {
            self.failure_ = std::current_exception();
            return SZ_ERROR_PROGRESS;
        }
    }
    const ProgressCheckpoint* checkpoint_;
    std::exception_ptr failure_;
};

struct EncoderDeleter {
    void operator()(CLzma2Enc* encoder) const noexcept {
        Lzma2Enc_Destroy(encoder);
    }
};

// Purpose: Apply one exact single-threaded SDK effort with source-sized dictionary reduction.
// Inputs: Live exclusive encoder, admitted source/dictionary and configured effort.
// Outputs: Resets frame policy and returns the serialized one-byte dictionary property.
std::byte configure_encoder(CLzma2EncHandle encoder, std::size_t source_bytes, std::size_t dictionary,
                            EncoderEffort effort) {
    CLzma2EncProps props{};
    Lzma2EncProps_Init(&props);
    props.lzmaProps.level = effort.level;
    props.lzmaProps.dictSize = static_cast<UInt32>(dictionary);
    props.lzmaProps.reduceSize = source_bytes;
    props.lzmaProps.numThreads = 1;
    if (effort.fast_bytes != 0) {
        props.lzmaProps.fb = effort.fast_bytes;
        props.lzmaProps.mc = effort.cycles;
    }
    props.numTotalThreads = 1;
    props.numBlockThreads_Max = 1;
    props.blockSize = LZMA2_ENC_PROPS_BLOCK_SIZE_SOLID;
    if (Lzma2Enc_SetProps(encoder, &props) != SZ_OK) {
        throw ArchiveError("native LZMA2 encoder properties differ");
    }
    Lzma2Enc_SetDataSize(encoder, source_bytes);
    const auto property = static_cast<std::byte>(Lzma2Enc_WriteProperties(encoder));
    validate_native_lzma2_property(property, source_bytes);
    return property;
}

// Purpose: Encode one complete raw frame into a source-sized trial buffer.
// Inputs: Exclusive configured encoder, stable source, exact effort/dictionary and reusable trial.
// Outputs: Complete property-prefixed stored length; cancellation or SDK errors propagate.
std::size_t encode_trial(CLzma2EncHandle encoder, std::span<const std::byte> source, std::size_t dictionary,
                         EncoderEffort effort, std::span<std::byte> trial, const ProgressCheckpoint* checkpoint) {
    invoke_checkpoint(checkpoint);
    trial[0] = configure_encoder(encoder, source.size(), dictionary, effort);
    auto stored = trial.size() - 1U;
    Lzma2Progress progress(checkpoint);
    const auto result = Lzma2Enc_Encode2(encoder, nullptr, reinterpret_cast<Byte*>(trial.data() + 1U), &stored, nullptr,
                                         reinterpret_cast<const Byte*>(source.data()), source.size(),
                                         checkpoint && *checkpoint ? &progress : nullptr);
    progress.rethrow_if_cancelled();
    if (result != SZ_OK || stored == 0U || stored >= trial.size()) {
        throw ArchiveError("native LZMA2 frame compression failed: " + std::to_string(result));
    }
    invoke_checkpoint(checkpoint);
    return stored + 1U;
}

}  // namespace

std::uint64_t estimate_native_lzma2_encode_workspace(std::size_t block_bytes) {
    return sdk_encoder_limit(native_lzma2_dictionary_bytes(block_bytes)) + 3ULL * block_bytes + kMiB;
}

std::optional<std::vector<std::byte>> select_native_lzma2_payload(std::span<const std::byte> source,
                                                                  std::size_t previous_stored_bytes,
                                                                  const ProgressCheckpoint* checkpoint) {
    const auto dictionary = native_lzma2_dictionary_bytes(source.size());
    if (previous_stored_bytes > source.size()) {
        throw ArchiveError("native LZMA2 candidate ceiling exceeds source");
    }
    if (previous_stored_bytes <= 2U) {
        return std::nullopt;
    }
    static std::once_flag prepared;
    std::call_once(prepared, LzFindPrepare);
    BoundedSdkAllocator allocator(sdk_encoder_limit(dictionary));
    std::unique_ptr<CLzma2Enc, EncoderDeleter> encoder(Lzma2Enc_Create(&allocator, &allocator));
    if (!encoder) {
        throw ArchiveError("native LZMA2 encoder allocation failed");
    }
    // Preserve the SDK's full-frame capacity across all trials; a small
    // destination can change its compressed-versus-copy subblock decision.
    std::vector<std::byte> trial(source.size() + source.size() / 1024U + 65U);
    std::optional<std::vector<std::byte>> best;
    auto ceiling = previous_stored_bytes;
    for (const auto effort : kEfforts) {
        const auto written = encode_trial(encoder.get(), source, dictionary, effort, trial, checkpoint);
        if (written < ceiling) {
            best.emplace(trial.begin(), trial.begin() + static_cast<std::ptrdiff_t>(written));
            ceiling = written;
        }
    }
    return best;
}

void restore_native_lzma2_payload(std::span<const std::byte> payload, std::span<std::byte> output) {
    if (payload.size() <= 2U || payload.size() >= output.size()) {
        throw ArchiveError("native LZMA2 payload geometry differs");
    }
    validate_native_lzma2_property(payload.front(), output.size());
    BoundedSdkAllocator allocator(4U * kMiB);
    SizeT decoded = output.size(), consumed = payload.size() - 1U;
    ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
    const auto result = Lzma2Decode(reinterpret_cast<Byte*>(output.data()), &decoded,
                                    reinterpret_cast<const Byte*>(payload.data() + 1U), &consumed,
                                    std::to_integer<Byte>(payload.front()), LZMA_FINISH_END, &status, &allocator);
    if (result != SZ_OK || status != LZMA_STATUS_FINISHED_WITH_MARK || decoded != output.size() ||
        consumed != payload.size() - 1U || allocator.current_bytes() != 0U) {
        throw ArchiveError("native LZMA2 frame readback differs");
    }
}

}  // namespace flitzzip

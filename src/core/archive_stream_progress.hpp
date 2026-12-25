#pragma once

#include "core/stream_byte_consumer.hpp"

#include <filesystem>
#include <functional>
#include <stdexcept>
#include <utility>

namespace flitzzip {

// Purpose: Poll an optional synchronous checkpoint.
// Inputs: `checkpoint` is borrowed for this call and may be empty.
// Outputs: Invokes a present checkpoint once and propagates its original exception.
inline void invoke_archive_checkpoint(const ProgressCheckpoint& checkpoint) {
    if (checkpoint) {
        checkpoint();
    }
}

// Purpose: Forward each invocation to the original checkpoint.
// Inputs: `checkpoint` must remain alive through all invocations of the returned value and its copies.
// Outputs: Returns an empty checkpoint or a forwarding callback that retains the original target's state.
inline ProgressCheckpoint borrow_archive_checkpoint(const ProgressCheckpoint& checkpoint) {
    if (!checkpoint) {
        return {};
    }
    return [&checkpoint] { checkpoint(); };
}

// Purpose: Turn a live progress snapshot into a synchronous checkpoint.
// Inputs: `progress` and `observer` must outlive the returned callback and its copies.
// Outputs: Returns a checkpoint that publishes the current snapshot, or an empty callback if `observer` is empty.
inline ProgressCheckpoint make_archive_progress_checkpoint(ProgressState& progress, const ProgressCallback& observer) {
    if (!observer) {
        return {};
    }
    return [&progress, &observer] { publish_progress(progress, observer); };
}

// Purpose: Open a codec reader and supply physical-input checkpoints where its constructor accepts them.
// Inputs: `path` names the input. The reader may call `checkpoint` during construction and borrow it until destruction.
// Outputs: Returns the constructed reader. Constructor and observer exceptions propagate.
template <class Reader>
Reader open_archive_stream(const std::filesystem::path& path, const ProgressCheckpoint& checkpoint) {
    if constexpr (requires { Reader(path, ProgressCheckpoint{}); }) {
        return Reader(path, borrow_archive_checkpoint(checkpoint));
    }
    return Reader(path);
}

// Purpose: Report a fixed phase without tying it to a live progress counter.
// Inputs: `callback` is copied by value and `snapshot` transfers an independent fixed status.
// Outputs: Returns an empty checkpoint or a callback that delivers the same status on each invocation.
inline ProgressCheckpoint make_archive_phase_checkpoint(const ProgressCallback& callback, ProgressSnapshot snapshot) {
    if (!callback) {
        return {};
    }
    return [callback, snapshot = std::move(snapshot)] { callback(snapshot); };
}

// Purpose: Report indeterminate archive extraction validation.
// Inputs: `callback` is optional and copied by value.
// Outputs: Returns an empty checkpoint or one that emits the extraction validation phase.
inline ProgressCheckpoint make_archive_validation_checkpoint(const ProgressCallback& callback) {
    return make_archive_phase_checkpoint(
        callback, {.operation = OperationKind::Extract, .current_entry = {}, .note = "Validating"});
}

// Purpose: Preserve the original observer's state when a phase or adapter copies its callback.
// Inputs: `callback` is a reference to an observer that outlives the returned callback and its copies.
// Outputs: Returns an empty callback or forwards every snapshot to that same observer.
inline ProgressCallback borrow_archive_progress_callback(std::reference_wrapper<const ProgressCallback> callback) {
    if (!callback.get()) {
        return {};
    }
    return [callback](const ProgressSnapshot& snapshot) { callback.get()(snapshot); };
}

// Purpose: Report extraction validation through the original observer across synchronous phases.
// Inputs: `callback` refers to an observer that outlives every invocation of the checkpoint.
// Outputs: Returns a validation checkpoint or an empty callback if the observer is empty.
inline ProgressCheckpoint
make_borrowed_archive_validation_checkpoint(std::reference_wrapper<const ProgressCallback> callback) {
    return make_archive_validation_checkpoint(borrow_archive_progress_callback(callback));
}

// Purpose: Report indeterminate validation when a verifier is scanning input.
// Inputs: `observer` is optional and must outlive every invocation of the checkpoint.
// Outputs: Returns a verification preparation checkpoint or an empty callback if the observer is empty.
inline ProgressCheckpoint make_archive_verification_checkpoint(const ProgressCallback& observer) {
    return make_archive_phase_checkpoint(
        borrow_archive_progress_callback(std::cref(observer)),
        {.operation = OperationKind::Verify, .current_entry = {}, .note = "Validating"});
}

// Purpose: Deliver completed verification counts after the format's checks finish.
// Inputs: `observer` is optional. `bytes` and `entries` count the work the verifier checked.
// Outputs: Invokes a present observer once with totals equal to the completed counts. Exceptions propagate.
inline void publish_archive_verification_complete(const ProgressCallback& observer, std::uint64_t bytes,
                                                  std::uint64_t entries) {
    if (observer) {
        observer({.operation = OperationKind::Verify,
                  .total_bytes = bytes,
                  .processed_bytes = bytes,
                  .total_entries = entries,
                  .completed_entries = entries,
                  .current_entry = {},
                  .note = {}});
    }
}

// Purpose: Report completed extraction counts while the caller finishes publication.
// Inputs: `callback` is optional and copied by value. `bytes` and `entries` describe completed extraction work.
// Outputs: Returns an empty checkpoint or a callback that reports the fixed finishing phase.
inline ProgressCheckpoint make_archive_finishing_checkpoint(const ProgressCallback& callback, std::uint64_t bytes,
                                                            std::uint64_t entries) {
    return make_archive_phase_checkpoint(callback, {.operation = OperationKind::Extract,
                                                    .total_bytes = bytes,
                                                    .processed_bytes = bytes,
                                                    .total_entries = entries,
                                                    .completed_entries = entries,
                                                    .current_entry = {},
                                                    .note = "Finishing"});
}

// Purpose: Finish decoding and validate the reader's end of stream.
// Inputs: `input` owns its storage. A present `checkpoint` requires the reader to expose `DecodedInputBuffer`.
// Outputs: With a checkpoint, drains bounded decoded windows after checking for cancellation. Then calls `finish`.
// Decoder, termination, and checkpoint failures propagate. An unsupported window interface throws `std::logic_error`.
template <class Reader> void finish_archive_stream(Reader& input, const ProgressCheckpoint& checkpoint) {
    if (checkpoint) {
        auto* decoded = dynamic_cast<DecodedInputBuffer*>(input.rdbuf());
        if (decoded == nullptr) {
            throw std::logic_error("checkpointed archive decoder has no owned window interface");
        }
        for (;;) {
            checkpoint();
            if (decoded->consume(detail::kStreamConsumerWindowBytes, [](std::span<const char>) {}) == 0U) {
                break;
            }
        }
    }
    input.finish();
}

}  // namespace flitzzip

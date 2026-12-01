#pragma once

#include "core/stream_byte_consumer.hpp"

#include <filesystem>
#include <functional>
#include <stdexcept>
#include <utility>

namespace flitzzip {

// Optional synchronous checkpoints retain the observer's original exception.
inline void invoke_archive_checkpoint(const ProgressCheckpoint& checkpoint) {
    if (checkpoint) {
        checkpoint();
    }
}

// Borrow a synchronous checkpoint without copying the observer's state.
inline ProgressCheckpoint borrow_archive_checkpoint(const ProgressCheckpoint& checkpoint) {
    if (!checkpoint) {
        return {};
    }
    return [&checkpoint] { checkpoint(); };
}

// Borrow the operation's live state and its original synchronous observer.
inline ProgressCheckpoint make_archive_progress_checkpoint(ProgressState& progress, const ProgressCallback& observer) {
    if (!observer) {
        return {};
    }
    return [&progress, &observer] { publish_progress(progress, observer); };
}

// Forward physical-input checkpoints only to readers that accept them. A
// nonempty checkpoint must outlive the reader, including its constructor.
template <class Reader>
Reader open_archive_stream(const std::filesystem::path& path, const ProgressCheckpoint& checkpoint) {
    if constexpr (requires { Reader(path, ProgressCheckpoint{}); }) {
        return Reader(path, borrow_archive_checkpoint(checkpoint));
    }
    return Reader(path);
}

// Own the observer and immutable phase status until the synchronous phase ends.
inline ProgressCheckpoint make_archive_phase_checkpoint(const ProgressCallback& callback, ProgressSnapshot snapshot) {
    if (!callback) {
        return {};
    }
    return [callback, snapshot = std::move(snapshot)] { callback(snapshot); };
}

inline ProgressCheckpoint make_archive_validation_checkpoint(const ProgressCallback& callback) {
    return make_archive_phase_checkpoint(callback, {.operation = OperationKind::Extract, .note = "Validating"});
}

// Borrow the exact stateful observer across synchronous phases. Copies of the
// forwarding lambda continue invoking the original target, which must outlive them.
inline ProgressCallback borrow_archive_progress_callback(std::reference_wrapper<const ProgressCallback> callback) {
    if (!callback.get()) {
        return {};
    }
    return [callback](const ProgressSnapshot& snapshot) { callback.get()(snapshot); };
}

inline ProgressCheckpoint
make_borrowed_archive_validation_checkpoint(std::reference_wrapper<const ProgressCallback> callback) {
    return make_archive_validation_checkpoint(borrow_archive_progress_callback(callback));
}

// Report an indeterminate validation phase until a scanning verifier finishes.
inline ProgressCheckpoint make_archive_verification_checkpoint(const ProgressCallback& observer) {
    return make_archive_phase_checkpoint(borrow_archive_progress_callback(std::cref(observer)),
                                         {.operation = OperationKind::Verify, .note = "Validating"});
}

inline void publish_archive_verification_complete(const ProgressCallback& observer, std::uint64_t bytes,
                                                  std::uint64_t entries) {
    if (observer) {
        observer({.operation = OperationKind::Verify,
                  .total_bytes = bytes,
                  .processed_bytes = bytes,
                  .total_entries = entries,
                  .completed_entries = entries});
    }
}

inline ProgressCheckpoint make_archive_finishing_checkpoint(const ProgressCallback& callback, std::uint64_t bytes,
                                                            std::uint64_t entries) {
    return make_archive_phase_checkpoint(callback, {.operation = OperationKind::Extract,
                                                    .total_bytes = bytes,
                                                    .processed_bytes = bytes,
                                                    .total_entries = entries,
                                                    .completed_entries = entries,
                                                    .note = "Finishing"});
}

// Observed archive decoders expose owned windows. Drain at bounded checkpoints
// before the unchanged finish validation, never silently omitting cancellation
// or final checksum/termination checks. Reader owns all storage through this call.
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

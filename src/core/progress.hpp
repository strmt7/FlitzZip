#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>

namespace flitzzip {

enum class OperationKind {
    Idle,
    Compress,
    Extract,
    Verify,
};

struct ProgressSnapshot {
    OperationKind operation = OperationKind::Idle;
    std::uint64_t total_bytes = 0;
    std::uint64_t processed_bytes = 0;
    std::uint64_t total_entries = 0;
    std::uint64_t completed_entries = 0;
    double throughput_bytes_per_second = 0.0;
    bool cancel_requested = false;
    std::string current_entry;
    std::string note;
};

class ProgressState {
  public:
    // Purpose: Reset the synchronized state and clock for a new operation.
    // Inputs: `operation` identifies the workflow, `total_bytes` is the expected byte count, and `total_entries` is the
    // expected entry count. A producer can supply zero for an unknown total under its operation contract.
    // Outputs: Clears prior counters, labels, and cancellation. Existing snapshots remain independent values.
    void start(OperationKind operation, std::uint64_t total_bytes, std::uint64_t total_entries);

    // Purpose: Set the displayed archive entry.
    // Inputs: `entry` is a display label transferred by value.
    // Outputs: Updates subsequent snapshots and retains no reference to caller storage.
    void set_current(std::string entry);

    // Purpose: Count bytes completed by the current operation.
    // Inputs: `bytes` is an increment. The cumulative count must fit in `std::uint64_t`.
    // Outputs: Updates processed bytes without clamping to the expected total.
    void add_bytes(std::uint64_t bytes);

    // Purpose: Mark one archive entry complete.
    // Inputs: No arguments. The cumulative count must fit in `std::uint64_t`.
    // Outputs: Increments completed entries and leaves the expected total unchanged.
    void finish_entry();

    // Purpose: Set the operation note shown to observers.
    // Inputs: `note` is display text transferred by value.
    // Outputs: Updates subsequent snapshots and retains no reference to caller storage.
    void set_note(std::string note);

    // Purpose: Request cooperative cancellation from a producer or the UI.
    // Inputs: None.
    // Outputs: Sets the flag until the next `start`. Workers observe cancellation at their checkpoints.
    void request_cancel();

    // Purpose: Read the synchronized cancellation flag.
    // Inputs: None.
    // Outputs: Returns the flag as a value. Concurrent producer and UI calls are supported.
    [[nodiscard]] bool cancelled() const;

    // Purpose: Read one consistent view of operation progress.
    // Inputs: None.
    // Outputs: Returns owned strings, counters, the cancellation flag, and elapsed-time average bytes per second.
    [[nodiscard]] ProgressSnapshot snapshot() const;

  private:
    mutable std::mutex mutex_;
    OperationKind operation_ = OperationKind::Idle;
    std::uint64_t total_bytes_ = 0;
    std::uint64_t processed_bytes_ = 0;
    std::uint64_t total_entries_ = 0;
    std::uint64_t completed_entries_ = 0;
    bool cancel_requested_ = false;
    std::string current_entry_;
    std::string note_;
    std::chrono::steady_clock::time_point started_at_ = std::chrono::steady_clock::now();
};

using ProgressCallback = std::function<void(const ProgressSnapshot&)>;
using ProgressCheckpoint = std::function<void()>;

// Purpose: Serialize observer invocations across an operation's reporting threads.
// Inputs: `callback` is optional and copied by value. Supply a borrowed forwarding callback to preserve its target.
// Outputs: Returns an empty callback or a wrapper whose copies share a lock. Observer exceptions propagate.
ProgressCallback serialize_progress_callback(const ProgressCallback& callback);

// Purpose: Check operation cancellation between bounded codec launches without flooding progress observers.
// Inputs: `progress` outlives all returned copies. The checkpoint stores a copy of optional `callback`.
// Outputs: Returns a checkpoint whose copies share a reporting clock with a 50 ms interval between report starts.
// A cancellation flag throws `ArchiveError`. An observer exception sets the flag and propagates unchanged.
ProgressCheckpoint make_cancellation_checkpoint(ProgressState& progress, const ProgressCallback& callback);

// Purpose: Deliver a progress snapshot when a callback is present.
// Inputs: `progress` is the state to snapshot. `callback` is optional and borrows the snapshot for the invocation.
// Outputs: Invokes a present callback once on the current thread after releasing the state lock. Exceptions propagate.
void publish_progress(const ProgressState& progress, const ProgressCallback& callback);

}  // namespace flitzzip

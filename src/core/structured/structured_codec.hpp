#pragma once

#include "core/progress.hpp"
#include "core/structured/structured_record.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip::structured {

// Explicit reversible codec policies; native creation exposes two bounded portfolios.
enum class Policy {
    Plain,
    Sampled,
    Oracle,
    Decimal,
    Hybrid,
    Text,
    TextNumeric,
    TextMixed,
    Palette,
    HybridPalette,
    Portfolio,
    Markers,
    PortfolioMarkers,
    PortfolioAdaptive,
    PortfolioMaximum,
    PortfolioMaximumAdaptive
};

// Actual completed per-record candidate work, accumulated by the caller.
struct Counters {
    std::size_t screened_widths = 0;
    std::size_t sample_frames = 0;
    std::size_t full_trials = 0;
    std::size_t high_plain_trials = 0;
};

// Purpose: Resolve an explicit ASCII policy name supplied by the Windows CLI.
// Inputs: Borrowed UTF-16 spelling; no aliases or implicit default.
// Outputs: Exact policy, or throws for an unknown spelling.
[[nodiscard]] Policy parse_policy(std::wstring_view text);

// Purpose: Return the canonical complete diagnostic policy list.
// Inputs: None.
// Outputs: Owned pipe-separated ASCII names in declaration order.
[[nodiscard]] std::string policy_usage();

// Purpose: Identify the exact diagnostic summary schema.
// Inputs: One defined research policy.
// Outputs: Static schema name retained for existing receipt readers.
[[nodiscard]] std::string_view schema_for_policy(Policy policy);

// Purpose: Identify policies with explicit high ordinary trial accounting.
// Inputs: One defined research policy.
// Outputs: True only for the exact and adaptive maximum portfolios.
[[nodiscard]] bool is_maximum_policy(Policy policy) noexcept;

// Exclusive, noncopyable structured codec workspace. All records remain
// independently decodable; only reusable memory and codec contexts persist.
class StructuredCodecWorkspace {
  public:
    // Purpose: Create a decoder-only or encoder/decoder workspace.
    // Inputs: Positive admitted block extent, at most 8 MiB; optional base
    // effort 1–9 (plain reference additionally admits 10–22).
    // Outputs: Owned exclusive context(s); decoder-only allocates no encoder.
    // A borrowed encode checkpoint must outlive the synchronous workspace use and must not reenter it.
    explicit StructuredCodecWorkspace(std::size_t block_bytes);
    StructuredCodecWorkspace(std::size_t block_bytes, int level, const ProgressCheckpoint* checkpoint = nullptr);
    ~StructuredCodecWorkspace();
    StructuredCodecWorkspace(const StructuredCodecWorkspace&) = delete;
    StructuredCodecWorkspace& operator=(const StructuredCodecWorkspace&) = delete;

    // Purpose: Retain the exact selected complete FZC1 research record.
    // Inputs: Nonempty stable source, explicit policy and caller's accumulated counters.
    // Outputs: Owned descriptor/payload bytes, no expansion beyond raw payload;
    // updates completed sample, transform and high ordinary counts; throws on failure.
    [[nodiscard]] std::vector<std::byte> encode_record(std::span<const std::byte> source, Policy policy,
                                                       Counters& counters);

    // Purpose: Select a compact structured subtype/width/body, excluding raw and ordinary frames.
    // Inputs: Nonempty source, explicit policy, strict previous stored-size ceiling and completed trial counters.
    // Outputs: Owned two-byte subtype/width prefix plus body only when strictly smaller than the ceiling.
    // The caller owns the enclosing archive method, decoded length and stored length.
    [[nodiscard]] std::optional<std::vector<std::byte>> select_compact_payload(std::span<const std::byte> source,
                                                                               Policy policy,
                                                                               std::size_t previous_stored_bytes,
                                                                               Counters& counters);

    // Purpose: Select the same native compact portfolio without recompressing or copying the ordinary baseline.
    // Inputs: Stable source, native adaptive/exhaustive policy, actual previous stored-size ceiling and
    // actual unchecksummed native base-level Zstandard frame size, including losing base frames.
    // Outputs: Strictly smaller owned compact payload or no replacement; preserves the existing logical selection.
    // The pinned one-shot checksum size equivalence is covered by a direct native contract.
    [[nodiscard]] std::optional<std::vector<std::byte>>
    select_compact_payload_from_native_reference(std::span<const std::byte> source, Policy policy,
                                                 std::size_t previous_stored_bytes,
                                                 std::size_t ordinary_base_frame_bytes, Counters& counters);

    // Purpose: Evaluate one native-only channel-lag candidate against the actual preceding winner.
    // Inputs: Stable admitted source, complete incumbent payload size and accumulated counters.
    // Outputs: A meaningful smaller native subtype-12 payload or no replacement; no FZC1 policy change.
    [[nodiscard]] std::optional<std::vector<std::byte>> select_native_lag16_payload(std::span<const std::byte> source,
                                                                                    std::size_t previous_stored_bytes,
                                                                                    Counters& counters);

    // Purpose: Restore one compact structured subtype/width/body without constructing an FZC1 record.
    // Inputs: Borrowed strictly smaller structured payload and its exact exclusive decoded output.
    // Outputs: Exact source bytes or throws on unsupported subtype, geometry or codec failure.
    void restore_compact_payload(std::span<const std::byte> payload, std::span<std::byte> output);

    // Purpose: Restore one complete independently serialized research record.
    // Inputs: Borrowed record and exclusive exactly sized output; no aliasing.
    // Outputs: Writes exact original bytes or throws; no encoder is needed.
    void restore_record(std::span<const std::byte> record, std::span<std::byte> output);

    // Purpose: Report retained codec workspace observations and scratch capacity.
    // Inputs: None; this exclusive workspace remains live.
    // Outputs: Bytes, not total working set; decoder-only encoder context is zero.
    [[nodiscard]] std::size_t workspace_bytes() const;
    [[nodiscard]] std::size_t scratch_bytes() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace flitzzip::structured

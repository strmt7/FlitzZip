#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip::research {

// Explicit non-installed structured research choices, not product levels.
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

// Exclusive, noncopyable research codec workspace. All records remain
// independently decodable; only reusable memory and codec contexts persist.
class StructuredCodecWorkspace {
  public:
    // Purpose: Create a decoder-only or encoder/decoder workspace.
    // Inputs: Positive admitted block extent, at most 8 MiB; optional base
    // effort 1–9 (plain reference additionally admits 10–22).
    // Outputs: Owned exclusive context(s); decoder-only allocates no encoder.
    explicit StructuredCodecWorkspace(std::size_t block_bytes);
    StructuredCodecWorkspace(std::size_t block_bytes, int level);
    ~StructuredCodecWorkspace();
    StructuredCodecWorkspace(const StructuredCodecWorkspace&) = delete;
    StructuredCodecWorkspace& operator=(const StructuredCodecWorkspace&) = delete;

    // Purpose: Retain the exact selected complete FZC1 research record.
    // Inputs: Nonempty stable source, explicit policy and caller's accumulated counters.
    // Outputs: Owned descriptor/payload bytes, no expansion beyond raw payload;
    // updates completed sample, transform and high ordinary counts; throws on failure.
    [[nodiscard]] std::vector<std::byte> encode_record(std::span<const std::byte> source, Policy policy,
                                                       Counters& counters);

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

}  // namespace flitzzip::research

#pragma once

// Original bounded portable output-stage adapter. No Windows/native call,
// file, user path, driver, product release, or entitlement is implemented.
// Existing snapshot destination read authority is NOT output authority.
#include "flzip_user_root_native_adapter_records.hpp"
#include "flzip_raw_create.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace create = flitzzip::clean_raw_v1_create;
inline constexpr std::size_t output_min_complete = 72U;
inline constexpr std::size_t output_call_cap = 4U * max_complete_archive_hash_chunks + 64U;
inline constexpr std::size_t output_hash_cap = 4U * max_complete_archive_hash_blocks;
inline constexpr std::uint64_t output_parent_lease = 0x30001ULL;
inline constexpr std::uint64_t output_stage_token = 0x40001ULL;
static_assert(output_call_cap == 1108U && output_hash_cap == 66712U);

enum class Leaf { staging, final };
struct ParentStable {
    create::Identity identity{}, parent{};
    std::int64_t created{};
    std::uint32_t attributes{};
    Digest token{}, security{};
    bool exact_name{}, ordinary{}, local_ntfs{}, no_reparse{}, case_insensitive{}, closed_streams{};
    bool operator==(const ParentStable&) const = default;
};
struct ParentMark {
    ParentStable stable{};
    std::int64_t written{}, changed{};  // observed, not frozen across own namespace writes
};
struct ParentObservation {
    Outcome outcome{Outcome::unknown};
    ParentMark mark{};
};
struct ForeignWitness {
    std::uint64_t raw{};
    create::Identity identity{};
};

// Independently acquired, retained writable destination authority, supplied
// by an outer qualified adapter. No claim follows from these fields alone.
// A high-level read-only Session destination cannot supply this lease.
struct OutputAuthority {
    create::Parent logical{};
    std::uint64_t raw{};
    std::string_view exact_path;
    ParentStable expected{};
    std::span<const ForeignWitness> excluded;  // independently held source/other owners
    // The full stable derived-object representation is supplied externally;
    // this interface can prove only complete containment of its base subobject.
    std::span<const Byte> call_storage;
    bool writable_lease{}, atomic_no_replace{}, qualified_private{};
};
struct StageMark {
    create::Identity identity{}, parent{};
    std::uint64_t extent{}, stream_extent{};
    std::int64_t created{}, written{}, changed{};
    std::uint32_t attributes{}, links{};
    Leaf leaf{Leaf::staging};
    bool exact_name{}, ordinary{}, local_ntfs{}, no_reparse{}, closed_unnamed{}, private_stage_acl{}, delete_pending{};
    bool operator==(const StageMark&) const = default;
};
struct StageObservation {
    Outcome outcome{Outcome::unknown};
    StageMark mark{};
};
enum class ProbeShape { absent, held_conflict, unknown };
struct ProbeReply {
    ProbeShape shape{ProbeShape::unknown};
    std::uint64_t raw{};
    create::Identity identity{};
    bool exact_parent_leaf{};
};
struct NewStage {
    Outcome outcome{Outcome::unknown};
    std::uint64_t raw{};
    create::Identity identity{};
};
struct OutputIo {
    Outcome outcome{Outcome::unknown};
    std::uint64_t before{}, after{};
    std::size_t count{};
    bool eof{};
};
struct OutputPosition {
    Outcome outcome{Outcome::unknown};
    std::uint64_t cursor{};
};

class OutputCalls {
  public:
    virtual ~OutputCalls() = default;
    // Each callback is one bounded neutral semantic observation/operation.
    // Real native bridge must independently prove exact same-held identity,
    // relative names, actual access/atomic semantics and synchronous return.
    // No retained caller pointers; unknown native activity may reference only
    // externally retained owned scratch/handles, never caller archive views.
    [[nodiscard]] virtual ParentObservation parent(std::uint64_t raw, std::string_view exact) noexcept = 0;
    [[nodiscard]] virtual ProbeReply probe(std::uint64_t parent, Leaf, std::string_view exact) noexcept = 0;
    [[nodiscard]] virtual Outcome close_probe(std::uint64_t raw) noexcept = 0;
    [[nodiscard]] virtual NewStage create_new(std::uint64_t parent, std::string_view exact) noexcept = 0;
    [[nodiscard]] virtual StageObservation stage(std::uint64_t raw, Leaf, std::string_view exact) noexcept = 0;
    [[nodiscard]] virtual OutputIo write(std::uint64_t raw, std::uint64_t offset, View owned) noexcept = 0;
    [[nodiscard]] virtual Outcome flush(std::uint64_t raw) noexcept = 0;
    [[nodiscard]] virtual OutputPosition seek_zero(std::uint64_t raw) noexcept = 0;
    [[nodiscard]] virtual OutputIo read(std::uint64_t raw, std::uint64_t offset, Output owned) noexcept = 0;
    [[nodiscard]] virtual Outcome rename_no_replace(std::uint64_t parent, std::uint64_t raw,
                                                    std::string_view exact_final) noexcept = 0;
    [[nodiscard]] virtual Outcome mark_delete(std::uint64_t raw) noexcept = 0;
    [[nodiscard]] virtual Outcome close_stage(std::uint64_t raw) noexcept = 0;
};

enum class OutputPhase {
    unused,
    admitted,
    staging,
    written,
    flushed,
    verified,
    prepared,
    rollback,
    published,
    published_verified,
    marked_delete,
    closed_published,
    closed_deleted,
    absent,
    known_refused,
    abort_incomplete,
    input,
    unknown
};
enum class OutputHold { none, before_publication, publication, published_integrity, published_close };
struct OutputReceipt {
    OutputPhase phase{OutputPhase::unused};
    OutputHold hold{OutputHold::none};
    std::size_t semantic_calls{}, hash_blocks{}, written{}, cold_passes{};
    bool stage_reserved{}, stage_retained{}, probe_reserved{}, probe_retained{}, stage_closed{};
    bool published_known{}, sticky_unknown{}, stage_close_pending{}, probe_close_pending{}, delete_entered{};
    bool operator==(const OutputReceipt&) const = default;
};

// Standalone destination method-shaped adapter, not a second archive
// transaction controller. Plan, authority, calls and external owner roster
// live disjoint and stable through RETURN and terminal quarantine, including
// known abort-incomplete with a still-held owner. The
// destructor performs no acquisition/retirement/cleanup. Out-of-contract
// overlapping caller storage is rejected without mutation/callback; its
// owner must stop and retain the whole bridge. No native output now.
class CreateHandoff;
class OutputStageBridge final {
    friend class CreateHandoff;
    struct JoinedTag {};

  public:
    OutputStageBridge(const Plan& plan, const OutputAuthority& authority, OutputCalls& calls) noexcept
        : plan_(plan), authority_(authority), calls_(calls) {}
    // Only the private composer can name JoinedTag. The separate raw-only
    // process token has no FileID; existing standalone mode stays empty.
    OutputStageBridge(const Plan& plan, const OutputAuthority& authority, OutputCalls& calls, JoinedTag,
                      std::span<const std::uint64_t> raw_only) noexcept
        : plan_(plan), authority_(authority), calls_(calls), raw_only_(raw_only) {}
    OutputStageBridge(const OutputStageBridge&) = delete;
    OutputStageBridge& operator=(const OutputStageBridge&) = delete;
    OutputStageBridge(OutputStageBridge&&) = delete;
    OutputStageBridge& operator=(OutputStageBridge&&) = delete;
    ~OutputStageBridge() = default;

    [[nodiscard]] create::Parent admit() noexcept;
    [[nodiscard]] OutputReceipt receipt() const noexcept;
    [[nodiscard]] create::Outcome begin_staging(const create::Parent&, std::string_view, create::Owner&) noexcept;
    [[nodiscard]] create::WriteReceipt write_once(const create::Owner&, View) noexcept;
    [[nodiscard]] create::Outcome flush(const create::Owner&) noexcept;
    [[nodiscard]] create::Outcome verify_staging(const create::Owner&, View) noexcept;
    [[nodiscard]] create::Outcome prepublish(const create::Parent&, const create::Owner&, std::string_view,
                                             View) noexcept;
    [[nodiscard]] create::PublishReceipt publish_no_replace(const create::Parent&, const create::Owner&,
                                                            std::string_view) noexcept;
    [[nodiscard]] create::Outcome verify_published(const create::Parent&, const create::Owner&, std::string_view,
                                                   View) noexcept;
    [[nodiscard]] create::Outcome erase_staging(const create::Parent&, const create::Owner&) noexcept;
    [[nodiscard]] create::Outcome close_staging(const create::Owner&) noexcept;
    [[nodiscard]] create::Outcome verify_absent(const create::Parent&, const create::Owner&) noexcept;

  private:
    enum class Probe { absent, conflict, unknown };
    enum class Cold { match, mismatch, unknown };
    const Plan& plan_;
    const OutputAuthority& authority_;
    OutputCalls& calls_;
    std::span<const std::uint64_t> raw_only_{};
    OutputPhase phase_{OutputPhase::unused};
    OutputHold hold_{OutputHold::none};
    create::Owner logical_{};
    std::uint64_t stage_raw_{}, probe_raw_{};
    bool stage_reserved_{}, probe_reserved_{}, stage_closed_{}, published_known_{}, rename_entered_{};
    bool mark_ready_{}, hash_ready_{}, closing_published_{};
    bool stage_close_pending_{}, probe_close_pending_{}, delete_entered_{};
    std::size_t semantic_{}, blocks_{}, written_{}, cold_passes_{};
    StageMark mark_{};
    Digest expected_{};
    StreamHash hash_{};
    std::array<Byte, scratch_bytes> scratch_{};

    [[nodiscard]] bool aliases(const void*, std::size_t) const noexcept;
    [[nodiscard]] bool terminal() const noexcept;
    [[nodiscard]] bool authority_valid() const noexcept;
    [[nodiscard]] bool raw_valid(std::uint64_t, const create::Identity&) const noexcept;
    [[nodiscard]] bool parent_arg(const create::Parent&) const noexcept;
    [[nodiscard]] bool owner_arg(const create::Owner&) const noexcept;
    [[nodiscard]] bool final_arg(std::string_view) const noexcept;
    [[nodiscard]] std::string_view name(Leaf) const noexcept;
    [[nodiscard]] bool issue() noexcept;
    [[nodiscard]] create::Outcome poison(OutputHold = OutputHold::none) noexcept;
    [[nodiscard]] create::Outcome rollback() noexcept;
    [[nodiscard]] bool parent_gate() noexcept;
    [[nodiscard]] bool stage_gate(Leaf, std::size_t, bool rebase = false) noexcept;
    [[nodiscard]] Probe probe(Leaf) noexcept;
    [[nodiscard]] bool retire_hash() noexcept;
    [[nodiscard]] Cold cold(Leaf, View, bool stage_absence) noexcept;
};
static_assert(sizeof(OutputStageBridge) <= 4096U + 256U + scratch_bytes);

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

#pragma once

// Original bounded clean v1 archive-create transaction controller. Backend
// owns the serialized source/destination arena. No native implementation,
// overwrite, legacy linkage, authentication, or physical durability claim.
#include "flzip_raw_multi.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace flitzzip::clean_raw_v1_create {
namespace raw = flitzzip::clean_raw_v1_multi;
inline constexpr std::size_t max_backend_calls = 4U * raw::max_members + 9U;
inline constexpr std::size_t max_stop_polls = 4U * raw::max_members + 6U;
inline constexpr std::size_t max_named_body_bytes = 2U * raw::max_logical + raw::max_member + raw::max_complete;
static_assert(max_backend_calls == 265U && max_stop_polls == 262U && max_named_body_bytes == 3230052U);

enum class Outcome { known_ok, known_refused, unknown };
enum class Life { empty, held, closed, deleted, unknown };
enum class Phase {
    preflight,
    open_source,
    read_source,
    verify_source,
    close_source,
    pack_verify,
    begin_staging,
    write_staging,
    flush_staging,
    verify_staging,
    prepublish,
    publish,
    verify_published,
    close_published,
    erase_staging,
    close_staging,
    verify_absent
};
enum class Status {
    unused,
    running,
    count,
    path,
    conflict,
    extent,
    parent,
    identity,
    allocation,
    wire,
    stopped_no_io,
    known_abort,
    abort_incomplete,
    unknown,
    publication_unknown,
    published_integrity_unknown,
    published_close_unknown,
    committed
};

struct Identity {
    std::uint64_t volume{};
    std::uint64_t high{};
    std::uint64_t low{};
    bool operator==(const Identity&) const = default;
};
struct Parent {
    Identity identity{};
    std::uint64_t lease{};
    bool ordinary_directory{};
    bool no_reparse{};
    bool private_staging{};
};
struct ExpectedSource {
    std::string_view path;
    std::size_t extent{};
    Identity identity{};
};
struct SourceRecord {
    std::array<char, raw::max_path> path{};
    std::size_t path_size{};
    std::size_t extent{};
    std::size_t offset{};
    Identity identity{};
    [[nodiscard]] std::string_view name() const noexcept {
        return {path.data(), path_size};
    }
};
struct Owner {
    Identity identity{};
    std::uint64_t token{};
    bool operator==(const Owner&) const = default;
};
struct Slot {
    Owner owner{};
    Life life{Life::empty};
};
struct ReadReceipt {
    Outcome outcome{Outcome::unknown};
    std::size_t count{};
    bool eof{};
};
struct WriteReceipt {
    Outcome outcome{Outcome::unknown};
    std::size_t count{};
};
struct PublishReceipt {
    Outcome outcome{Outcome::unknown};
    bool final_matches{};
    bool staging_absent{};
    bool staging_unchanged{};
};

// All virtual calls are synchronous, serialized and noexcept. No retained
// caller views. Before any actual backend acquisition, the slot is retained by
// State; known_refused open/begin must leave its Owner untouched. A known
// prepublication failure retains the independently identified current owners,
// permitting identity-bound rollback. A known source read/verify result is
// based on the exact held file, including unchanged identity and exact EOF.
// The trusted backend must not close, retry or implicitly destroy any owner
// after an unknown outcome. Close refusal is terminal unknown to this caller.
// Staging must be exclusive-new, ordinary, non-reparse and owned under the
// exact borrowed destination. Final absence is observation, never publish
// authority: publish_no_replace must provide an atomic no-replace operation.
// Any actual native implementation must independently prove these contracts.
class Backend {
  public:
    virtual ~Backend() = default;
    [[nodiscard]] virtual bool stop_requested() noexcept = 0;
    [[nodiscard]] virtual Outcome open_source(const Parent&, const SourceRecord&, Owner&) noexcept = 0;
    [[nodiscard]] virtual ReadReceipt read_source(const Owner&, raw::Output) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_source(const Owner&, raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome close_source(const Owner&) noexcept = 0;
    [[nodiscard]] virtual Outcome begin_staging(const Parent&, std::string_view, Owner&) noexcept = 0;
    [[nodiscard]] virtual WriteReceipt write_once(const Owner&, raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome flush(const Owner&) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_staging(const Owner&, raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome prepublish(const Parent&, const Owner&, std::string_view, raw::View) noexcept = 0;
    [[nodiscard]] virtual PublishReceipt publish_no_replace(const Parent&, const Owner&, std::string_view) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_published(const Parent&, const Owner&, std::string_view,
                                                   raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome close_staging(const Owner&) noexcept = 0;
    // Erase only the still-held staging identity, never an old/final/foreign
    // pathname. A successful erase is followed by exact held retirement and
    // absence verification. Any refusal/uncertainty forbids later retries.
    [[nodiscard]] virtual Outcome erase_staging(const Parent&, const Owner&) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_absent(const Parent&, const Owner&) noexcept = 0;
};

class Controller;
class State {
  public:
    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    State(State&&) = delete;
    State& operator=(State&&) = delete;
    [[nodiscard]] Status status() const noexcept {
        return status_;
    }
    [[nodiscard]] Phase failure_phase() const noexcept {
        return phase_;
    }
    [[nodiscard]] bool published() const noexcept {
        return published_;
    }
    [[nodiscard]] std::size_t calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t polls() const noexcept {
        return polls_;
    }
    [[nodiscard]] std::size_t archive_extent() const noexcept {
        return archive_.size();
    }
    [[nodiscard]] std::size_t logical_extent() const noexcept {
        return logical_;
    }
    [[nodiscard]] std::size_t verified_members() const noexcept {
        return verified_members_;
    }
    [[nodiscard]] bool full_verified() const noexcept {
        return full_verified_;
    }
    [[nodiscard]] std::span<const SourceRecord> records() const noexcept {
        return {records_.data(), count_};
    }
    [[nodiscard]] std::span<const Slot> source_slots() const noexcept {
        return {source_slots_.data(), count_};
    }
    [[nodiscard]] const Slot& staging_slot() const noexcept {
        return staging_;
    }

  private:
    friend class Controller;
    Status status_{Status::unused};
    Phase phase_{Phase::preflight};
    bool published_{};
    bool full_verified_{};
    std::size_t calls_{};
    std::size_t polls_{};
    std::size_t count_{};
    std::size_t logical_{};
    std::size_t verified_members_{};
    Parent source_parent_{};
    Parent destination_parent_{};
    std::array<char, raw::max_segment> final_leaf_{};
    std::size_t final_size_{};
    std::array<SourceRecord, raw::max_members> records_{};
    std::array<Slot, raw::max_members> source_slots_{};
    Slot staging_{};
    std::vector<raw::Byte> source_{};
    std::vector<raw::Byte> whole_{};
    std::vector<raw::Byte> member_{};
    std::vector<raw::Byte> archive_{};
};

// The exact supplied manifest is the only input roster. A non-fresh State
// returns its terminal status without a call. Keep State and Backend retained
// after unknown. Borrowed roots and all caller spans stay valid for this call.
[[nodiscard]] Status create(Backend&, State&, std::span<const ExpectedSource>, const Parent& source,
                            const Parent& destination, std::string_view final_leaf) noexcept;
}  // namespace flitzzip::clean_raw_v1_create

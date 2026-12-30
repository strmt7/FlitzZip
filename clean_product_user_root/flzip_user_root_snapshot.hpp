#pragma once

// Original bounded user-selected root/roster admission and read-only snapshot
// contract. Neutral only: no OS, ACL authority, native handles, write, archive
// publication, default dispatch, or existing fixed-fixture proof.
#include "flzip_raw_multi.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_user_root_snapshot {
namespace raw = clean_raw_v1_multi;
using raw::Byte;
using raw::Output;
using raw::View;
using Token = std::uint64_t;
using Digest = std::array<Byte, 32U>;
using Index = std::uint16_t;

inline constexpr Index no_node = 0xffffU;
inline constexpr std::size_t absolute_depth = 16U;
inline constexpr std::size_t absolute_nodes = 1U + 2U * absolute_depth;
inline constexpr std::size_t relative_directories = raw::max_members * (raw::max_segments - 1U);
inline constexpr std::size_t max_owners = absolute_nodes + relative_directories + raw::max_members;
inline constexpr std::size_t name_payload_bound = absolute_nodes * raw::max_path * sizeof(char16_t) +
                                                  (relative_directories + raw::max_members) * raw::max_path +
                                                  2U * raw::max_segment;
inline constexpr std::size_t scratch_bytes = 4096U;
inline constexpr std::size_t snapshot_byte_payload = scratch_bytes + raw::max_members * sizeof(Digest) + sizeof(Digest);
inline constexpr std::size_t max_chunks_one_pass =
    (raw::max_logical + raw::max_members * (scratch_bytes - 1U)) / scratch_bytes;
inline constexpr std::size_t max_read_calls = 2U * (max_chunks_one_pass + raw::max_members);
inline constexpr std::size_t max_normal_calls =
    2U * max_owners + 2U * raw::max_members * 7U + 4U * max_chunks_one_pass + max_owners + 1U;
inline constexpr std::size_t max_stop_polls = max_normal_calls + 1U;
inline constexpr std::size_t max_callbacks = max_normal_calls + max_owners + 1U;
static_assert(raw::max_members == 64U && raw::max_member == 65536U && raw::max_logical == 1048576U &&
              raw::max_path == 240U && raw::max_segment == 63U && raw::max_segments == 8U);
static_assert(absolute_nodes == 33U && relative_directories == 448U && max_owners == 545U &&
              name_payload_bound == 138846U && snapshot_byte_payload == 6176U);
static_assert(max_chunks_one_pass == 319U && max_read_calls == 766U && max_normal_calls == 3808U &&
              max_stop_polls == 3809U && max_callbacks == 4354U);

enum class PlanStatus {
    ok,
    absolute,
    volume,
    root_alias,
    nested_root,
    count,
    leaf,
    relative,
    destination_alias,
    relative_alias,
    file_directory,
    duplicate,
    cap,
    overlap,
    stopped,
    used
};
enum class Kind { drive, directory, regular };
enum class Access { ancestor, source_directory, destination_directory, source_and_destination, source_file };
struct Request {
    std::string_view source, destination, final_leaf, staging_leaf;
    std::span<const std::string_view> files;
};
struct NodeView {
    std::string_view path;
    Index parent{no_node};
    std::uint8_t depth{};
    Kind kind{Kind::drive};
    Access access{Access::ancestor};
};

class Plan final {
  public:
    Plan() = default;
    Plan(const Plan&) = delete;
    Plan& operator=(const Plan&) = delete;
    Plan(Plan&&) = delete;
    Plan& operator=(Plan&&) = delete;
    [[nodiscard]] bool ready() const noexcept {
        return ready_;
    }
    [[nodiscard]] std::size_t count() const noexcept {
        return ready_ ? count_ : 0U;
    }
    [[nodiscard]] std::size_t absolute_count() const noexcept {
        return ready_ ? absolute_ : 0U;
    }
    [[nodiscard]] std::size_t directory_count() const noexcept {
        return ready_ ? directories_ : 0U;
    }
    [[nodiscard]] std::size_t file_count() const noexcept {
        return ready_ ? files_ : 0U;
    }
    [[nodiscard]] Index source() const noexcept {
        return ready_ ? source_ : no_node;
    }
    [[nodiscard]] Index destination() const noexcept {
        return ready_ ? destination_ : no_node;
    }
    [[nodiscard]] Index file(std::size_t i) const noexcept {
        return ready_ && i < files_ ? file_order_[i] : no_node;
    }
    [[nodiscard]] NodeView node(std::size_t i) const& noexcept {
        if (!ready_ || i >= count_)
            return {};
        const auto& n = nodes_[i];
        return {{n.path.data(), n.size}, n.parent, n.depth, n.kind, n.access};
    }
    NodeView node(std::size_t) const&& = delete;
    [[nodiscard]] std::string_view final_leaf() const& noexcept {
        return ready_ ? std::string_view(final_.data(), final_size_) : std::string_view{};
    }
    std::string_view final_leaf() const&& = delete;
    [[nodiscard]] std::string_view staging_leaf() const& noexcept {
        return ready_ ? std::string_view(stage_.data(), stage_size_) : std::string_view{};
    }
    std::string_view staging_leaf() const&& = delete;

  private:
    friend PlanStatus make_plan(const Request&, Plan&, const std::atomic_bool&) noexcept;
    struct Node {
        std::array<char, raw::max_path> path{};
        std::uint16_t size{};
        Index parent{no_node};
        std::uint8_t depth{};
        Kind kind{Kind::drive};
        Access access{Access::ancestor};
    };
    static_assert(sizeof(Node) <= 256U);
    std::array<Node, max_owners> nodes_{};
    std::array<Index, raw::max_members> file_order_{};
    std::array<char, raw::max_segment> final_{}, stage_{};
    std::size_t count_{}, absolute_{}, directories_{}, files_{}, final_size_{}, stage_size_{};
    Index source_{no_node}, destination_{no_node};
    bool ready_{};
};

// Borrowed request object, descriptor span, paths and live stop remain stable
// until return. No admitted input may overlap Plan or stop storage. No partial
// plan on refusal. One final stop boundary precedes the bounded private copy.
[[nodiscard]] PlanStatus make_plan(const Request&, Plan&, const std::atomic_bool&) noexcept;

// Explicit read-only archive path; no destination or staging names exist.
inline constexpr std::size_t max_archive_path_owners = 2U + absolute_depth;
static_assert(max_archive_path_owners == 18U);
class ArchivePathPlan final {
  public:
    ArchivePathPlan() = default;
    ArchivePathPlan(const ArchivePathPlan&) = delete;
    ArchivePathPlan& operator=(const ArchivePathPlan&) = delete;
    ArchivePathPlan(ArchivePathPlan&&) = delete;
    ArchivePathPlan& operator=(ArchivePathPlan&&) = delete;
    [[nodiscard]] bool ready() const noexcept {
        return ready_;
    }
    [[nodiscard]] std::size_t count() const noexcept {
        return ready_ ? directories_ + 2U : 0U;
    }
    [[nodiscard]] Index source() const noexcept {
        return ready_ ? static_cast<Index>(directories_) : no_node;
    }
    [[nodiscard]] Index archive() const noexcept {
        return ready_ ? static_cast<Index>(directories_ + 1U) : no_node;
    }
    [[nodiscard]] NodeView node(std::size_t i) const& noexcept {
        if (!ready_ || i >= count())
            return {};
        if (i == 0U)
            return {{root_.data(), 3U}, no_node, 0U, Kind::drive, Access::ancestor};
        if (i == archive())
            return {
                {leaf_.data(), leaf_size_}, source(), static_cast<std::uint8_t>(i), Kind::regular, Access::source_file};
        return {{root_.data(), ends_[i - 1U]},
                static_cast<Index>(i - 1U),
                static_cast<std::uint8_t>(i),
                Kind::directory,
                i == source() ? Access::source_directory : Access::ancestor};
    }
    NodeView node(std::size_t) const&& = delete;

  private:
    friend PlanStatus make_archive_path_plan(std::string_view, std::string_view, ArchivePathPlan&,
                                             const std::atomic_bool&) noexcept;
    std::array<char, raw::max_path> root_{};
    std::array<char, raw::max_segment> leaf_{};
    std::array<std::uint16_t, absolute_depth> ends_{};
    std::size_t directories_{}, leaf_size_{};
    bool ready_{};
};
static_assert(sizeof(ArchivePathPlan) <= 384U);
// Same closed lexical root/leaf rules as the existing Plan. Borrowed input
// storage must remain stable through return; no path or OS authority implied.
[[nodiscard]] PlanStatus make_archive_path_plan(std::string_view root, std::string_view leaf, ArchivePathPlan&,
                                                const std::atomic_bool&) noexcept;

// Explicit separate source-only selection. Original Plan names and indices
// remain the sole authority; no destination-exclusive node is acquired.
inline constexpr std::size_t max_source_only_owners = 1U + absolute_depth + relative_directories + raw::max_members;
inline constexpr std::size_t max_source_only_normal_calls =
    3U * max_source_only_owners + 14U * raw::max_members + 4U * max_chunks_one_pass;
inline constexpr std::size_t max_source_only_stop_polls = max_source_only_normal_calls + 1U;
inline constexpr std::size_t max_source_only_callbacks = max_source_only_normal_calls + max_source_only_owners + 1U;
static_assert(max_source_only_owners == 529U && max_source_only_normal_calls == 3759U &&
              max_source_only_stop_polls == 3760U && max_source_only_callbacks == 4289U);
enum class SourceRosterStatus { unused, ok, input, overlap, used };
class SourceRoster final {
  public:
    SourceRoster() = default;
    SourceRoster(const SourceRoster&) = delete;
    SourceRoster& operator=(const SourceRoster&) = delete;
    SourceRoster(SourceRoster&&) = delete;
    SourceRoster& operator=(SourceRoster&&) = delete;
    [[nodiscard]] SourceRosterStatus status() const noexcept {
        return status_;
    }
    [[nodiscard]] bool ready_for(const Plan& plan) const noexcept {
        return status_ == SourceRosterStatus::ok && plan_ == &plan && plan.ready();
    }
    [[nodiscard]] std::size_t count() const noexcept {
        return status_ == SourceRosterStatus::ok ? count_ : 0U;
    }
    [[nodiscard]] bool contains(Index i) const noexcept {
        return status_ == SourceRosterStatus::ok && i < selected_.size() && selected_[i];
    }
    [[nodiscard]] Index index(std::size_t ordinal) const noexcept {
        return status_ == SourceRosterStatus::ok && ordinal < count_ ? indices_[ordinal] : no_node;
    }

  private:
    friend SourceRosterStatus derive_source_roster(const Plan&, SourceRoster&) noexcept;
    const Plan* plan_{};
    std::array<bool, max_owners> selected_{};
    std::array<Index, max_source_only_owners> indices_{};
    std::size_t count_{};
    SourceRosterStatus status_{SourceRosterStatus::unused};
};
static_assert(sizeof(SourceRoster) <= 2048U);
// Stable exact Plan and disjoint roster representations; no IO or path copy.
// Same-root Plan is valid for the original full route but not this profile.
// A valid disjoint input refusal is terminal; overlap does not mutate.
[[nodiscard]] SourceRosterStatus derive_source_roster(const Plan&, SourceRoster&) noexcept;

struct Identity {
    std::uint64_t volume{}, low{}, high{};
    bool operator==(const Identity&) const = default;
};
enum class StreamShape { closed_none, closed_unnamed, unproved };
struct Mark {
    Identity identity{}, parent{};
    Kind kind{Kind::drive};
    std::uint64_t extent{}, stream_extent{};
    std::int64_t created{}, written{}, changed{};
    std::uint32_t attributes{}, links{};
    StreamShape streams{StreamShape::unproved};
    bool local_ntfs{}, exact_name{}, ordinary{}, no_reparse{}, deny_write_delete{};
    bool delete_pending{}, case_insensitive{}, private_destination_acl{};
    bool operator==(const Mark&) const = default;
};
enum class Outcome { known_ok, known_refused, unknown };
struct Open {
    Outcome outcome{Outcome::unknown};
    Token owner{};
};
struct Observation {
    Outcome outcome{Outcome::unknown};
    Mark mark{};
};
struct Read {
    Outcome outcome{Outcome::unknown};
    std::size_t count{};
};
struct HashValue {
    Outcome outcome{Outcome::unknown};
    Digest digest{};
};
enum class Advisory { known_absent, known_conflict, unknown };

class Backend {
  public:
    virtual ~Backend() = default;
    // Typed read-only observations, never a native guarantee. Returned owner
    // remains live until exact known close. Live node/hash owner tokens are
    // disjoint in this neutral token namespace. A real adapter separately proves
    // the same-held parent/name/metadata/complete stream/share contracts.
    [[nodiscard]] virtual Open open_node(Index, NodeView, Token parent) noexcept = 0;
    [[nodiscard]] virtual Observation mark_node(Index, Token) noexcept = 0;
    [[nodiscard]] virtual Outcome seek_zero(Index, Token, unsigned pass) noexcept = 0;
    [[nodiscard]] virtual Open hash_begin(Index, unsigned pass) noexcept = 0;
    [[nodiscard]] virtual Read read(Index, Token, unsigned pass, std::size_t offset, Output output) noexcept = 0;
    [[nodiscard]] virtual Outcome hash_update(Token hash_owner, View bytes) noexcept = 0;
    [[nodiscard]] virtual HashValue hash_finish(Token hash_owner) noexcept = 0;
    [[nodiscard]] virtual Outcome hash_retire(Token hash_owner) noexcept = 0;
    [[nodiscard]] virtual Advisory destination_absence(Token destination, std::string_view final_leaf,
                                                       std::string_view staging_leaf) noexcept = 0;
    [[nodiscard]] virtual Outcome close_node(Index, Token) noexcept = 0;
};

enum class Life { empty, reserved, held, unknown, closed };
struct Slot {
    Token owner{};
    Life life{Life::empty};
    Mark admitted{};
};
enum class Status {
    unused,
    running,
    ready,
    retired,
    input,
    overlap,
    used,
    stopped,
    known_refused,
    unknown,
    metadata,
    volume,
    identity,
    stream,
    link,
    extent,
    namespace_shape,
    integrity,
    destination_conflict
};
class SnapshotController;
class State final {
  public:
    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    State(State&&) = delete;
    State& operator=(State&&) = delete;
    // No implicit raw-owner retirement, including at destruction.
    [[nodiscard]] Status status() const noexcept {
        return status_;
    }
    [[nodiscard]] std::size_t calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t polls() const noexcept {
        return polls_;
    }
    [[nodiscard]] std::size_t logical_extent() const noexcept {
        return status_ == Status::ready ? logical_ : 0U;
    }
    [[nodiscard]] std::span<const Slot> slots() const& noexcept {
        return {slots_.data(), count_};
    }
    std::span<const Slot> slots() const&& = delete;
    [[nodiscard]] Life hash_life() const noexcept {
        return hash_life_;
    }
    [[nodiscard]] std::span<const Digest> digests() const& noexcept {
        return status_ == Status::ready ? std::span<const Digest>(digests_).first(files_) : std::span<const Digest>{};
    }
    std::span<const Digest> digests() const&& = delete;

  private:
    friend class SnapshotController;
    Status status_{Status::unused};
    std::size_t calls_{}, polls_{}, count_{}, files_{}, logical_{};
    const Plan* plan_{};
    const SourceRoster* source_roster_{};
    Backend* backend_{};
    std::array<Slot, max_owners> slots_{};
    std::array<Byte, scratch_bytes> scratch_{};
    std::array<Digest, raw::max_members> digests_{};
    Token hash_{};
    Life hash_life_{Life::empty};
};

// Neutral protocol only. The Plan, backend object/arena and atomic must live
// through explicit retirement or terminal unknown; caller supplies stable,
// nonoverlapping representations. No automatic release on unknown, no
// writer, package, native privilege or file-system snapshot claim.
[[nodiscard]] Status observe(const Plan&, Backend&, State&, const std::atomic_bool&) noexcept;
// Separate explicit source-only protocol; original slots retain their indices.
// Omitted slots remain empty and there is no destination absence callback.
[[nodiscard]] Status observe_source_only(const Plan&, const SourceRoster&, Backend&, State&,
                                         const std::atomic_bool&) noexcept;
[[nodiscard]] Status retire(Backend&, State&) noexcept;

}  // namespace flitzzip::clean_user_root_snapshot

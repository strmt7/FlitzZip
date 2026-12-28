#pragma once

// Original bounded development extraction controller. The backend is a trusted
// serialized owner of a preallocated arena, not a filesystem implementation.
// No wire, native, legacy, default, authentication or durability claim.
#include "flzip_raw_multi.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_raw_v1_extract {
namespace raw = flitzzip::clean_raw_v1_multi;
inline constexpr std::size_t max_nodes = 1U + raw::max_members * raw::max_segments;
inline constexpr std::size_t max_directories = 1U + raw::max_members * (raw::max_segments - 1U);
inline constexpr std::size_t no_parent = max_nodes;
inline constexpr std::size_t no_member = raw::max_members;
inline constexpr std::size_t max_backend_calls = 2246U;
static_assert(max_nodes == 513U && max_directories == 449U);

enum class Kind { none, root, directory, file };
enum class Outcome { known_ok, known_refused, unknown };
enum class Life { empty, held, closed, deleted, unknown };
enum class Phase {
    preflight,
    begin,
    create,
    write,
    flush,
    verify_file,
    verify_tree,
    close_descendant,
    prepublish,
    publish,
    close_root,
    reacquire,
    erase,
    verify_absent
};
enum class Status {
    unused,
    running,
    wire,
    expected_roster,
    path_alias,
    target,
    parent,
    resource,
    stopped_no_io,
    known_refused,
    known_abort,
    abort_incomplete,
    unknown,
    publication_unknown,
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
struct ExpectedMember {
    std::string_view path;
    std::size_t extent{};
};
struct Node {
    std::array<char, raw::max_segment> leaf{};
    std::size_t leaf_size{};
    std::size_t parent{no_parent};
    std::size_t member{no_member};
    std::size_t offset{};
    std::size_t extent{};
    Kind kind{Kind::none};
    [[nodiscard]] std::string_view name() const noexcept {
        return {leaf.data(), leaf_size};
    }
};
struct Plan {
    std::array<Node, max_nodes> nodes{};
    std::size_t count{};
    std::size_t directories{};
    std::size_t files{};
    std::size_t logical{};
};
struct Owner {
    Identity identity{};
    std::uint64_t token{};
    std::size_t parent{};
    unsigned generation{};
    Kind kind{Kind::none};
    bool operator==(const Owner&) const = default;
};
struct Slot {
    Owner original{};
    Owner active{};
    Life life{Life::empty};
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

// All virtual calls are synchronous and noexcept. Unknown means any side
// effect or ownership is uncertain; the fixed backend arena and State must
// remain retained, not destructed, retried or implicitly closed. A global
// unknown status supersedes previous per-slot ownership observations. Known refusal
// of begin/create leaves the output Owner untouched. A known refusal from a
// write/flush/verification or prepublication operation must retain the exact
// prior owned tree and permit identity-bound rollback; foreign or unproved
// state is unknown, not refusal. Backend methods never retain caller spans.
class Backend {
  public:
    virtual ~Backend() = default;
    [[nodiscard]] virtual bool stop_requested() noexcept = 0;
    [[nodiscard]] virtual Outcome begin(const Parent&, std::string_view final_leaf, Owner& slot) noexcept = 0;
    [[nodiscard]] virtual Outcome create(const Owner& parent, const Node&, Owner& slot) noexcept = 0;
    [[nodiscard]] virtual WriteReceipt write_once(const Owner&, raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome flush(const Owner&) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_file(const Owner&, raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_tree(const Plan&, std::span<const Slot>) noexcept = 0;
    [[nodiscard]] virtual Outcome close_descendant(const Owner&) noexcept = 0;
    [[nodiscard]] virtual Outcome prepublish(const Parent&, const Owner&, std::string_view final_leaf, const Plan&,
                                             std::span<const Slot>) noexcept = 0;
    [[nodiscard]] virtual PublishReceipt publish(const Parent&, const Owner&, std::string_view final_leaf) noexcept = 0;
    [[nodiscard]] virtual Outcome close_root(const Owner&) noexcept = 0;
    [[nodiscard]] virtual Outcome reacquire(const Owner& parent, const Node&, const Owner& original,
                                            Owner& slot) noexcept = 0;
    [[nodiscard]] virtual Outcome erase_owned(const Parent&, const Owner* parent, const Node&,
                                              const Owner& owned) noexcept = 0;
    [[nodiscard]] virtual Outcome verify_absent(const Parent&, const Owner& original_root) noexcept = 0;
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
    [[nodiscard]] std::size_t created() const noexcept {
        return created_;
    }
    [[nodiscard]] const Plan& plan() const noexcept {
        return plan_;
    }
    [[nodiscard]] std::span<const Slot> slots() const noexcept {
        return {slots_.data(), plan_.count};
    }

  private:
    friend class Controller;
    Status status_{Status::unused};
    Phase phase_{Phase::preflight};
    bool published_{};
    std::size_t calls_{};
    std::size_t created_{};
    Plan plan_{};
    std::array<Slot, max_nodes> slots_{};
};

// Returns the retained state's terminal status. A non-fresh State is never
// reused and makes no backend call. All views and the trusted borrowed parent
// remain stable for the synchronous call. The actual native implementation and
// qualification of this owner protocol are separate.
[[nodiscard]] Status extract(Backend&, State&, raw::View archive, std::span<const ExpectedMember>, const Parent&,
                             std::string_view final_leaf) noexcept;
}  // namespace flitzzip::clean_raw_v1_extract

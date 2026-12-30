#pragma once

// Original bounded clean CLI argument and transaction routing only.
// No OS bridge, Store entitlement implementation, user file access, output
// creation, package, legacy dispatch or default executable is supplied here.
#include "flzip_user_root_snapshot.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace flitzzip::clean_cli {
namespace raw = clean_raw_v1_multi;
namespace snapshot = clean_user_root_snapshot;

inline constexpr std::size_t max_argc = 136U;
inline constexpr std::size_t max_argument_units = 240U;
inline constexpr std::size_t max_list_output = 18432U;
inline constexpr std::size_t minimum_archive = 72U;
inline constexpr std::size_t lexical_placeholders = 66U;
static_assert(raw::max_members + 2U == lexical_placeholders && raw::max_path == max_argument_units &&
              raw::max_complete == 1067364U && max_argc == 8U + 2U * raw::max_members);

enum class Command { none, help, list, verify, extract, create, create_basic };
enum class ParseStatus { ok, usage, path, count, path_alias, root_alias, stopped, input, used };
struct Text {
    std::array<char, max_argument_units> bytes{};
    std::size_t length{};
    [[nodiscard]] std::string_view view() const& noexcept {
        return {bytes.data(), length <= bytes.size() ? length : 0U};
    }
    std::string_view view() const&& = delete;
};
class CommandPlan final {
  public:
    CommandPlan() = default;
    CommandPlan(const CommandPlan&) = delete;
    CommandPlan& operator=(const CommandPlan&) = delete;
    CommandPlan(CommandPlan&&) = delete;
    CommandPlan& operator=(CommandPlan&&) = delete;
    [[nodiscard]] bool ready() const noexcept {
        return command_ != Command::none;
    }
    [[nodiscard]] Command command() const noexcept {
        return command_;
    }
    [[nodiscard]] std::string_view source_root() const& noexcept {
        return source_.view();
    }
    [[nodiscard]] std::string_view destination_root() const& noexcept {
        return destination_.view();
    }
    [[nodiscard]] std::string_view archive_leaf() const& noexcept {
        return archive_.view();
    }
    [[nodiscard]] std::string_view destination_leaf() const& noexcept {
        return final_.view();
    }
    [[nodiscard]] std::size_t member_count() const noexcept {
        return count_;
    }
    [[nodiscard]] std::string_view member(std::size_t i) const& noexcept {
        return i < count_ ? members_[i].view() : std::string_view{};
    }
    std::string_view source_root() const&& = delete;
    std::string_view destination_root() const&& = delete;
    std::string_view archive_leaf() const&& = delete;
    std::string_view destination_leaf() const&& = delete;
    std::string_view member(std::size_t) const&& = delete;

  private:
    friend ParseStatus parse(std::span<const std::u16string_view>, CommandPlan&, const std::atomic_bool&) noexcept;
    Command command_{Command::none};
    Text source_{}, destination_{}, archive_{}, final_{};
    std::array<Text, raw::max_members> members_{};
    std::size_t count_{};
};
// The stable borrowed span deliberately excludes argv[0]. A real CRT bridge
// must establish bounded argument extents before constructing these views.
// No real stage name or output authority is produced by pure validation.
[[nodiscard]] ParseStatus parse(std::span<const std::u16string_view>, CommandPlan&, const std::atomic_bool&) noexcept;

enum class Entitlement { admitted, refused, unavailable };
enum class Publication { not_published, published, unassessed };
enum class TransactionTerminal {
    committed,
    known_abort,
    stopped,
    resource_refused,
    prerequisite_hold,
    integrity_refused,
    owner_unknown,
    publication_unknown,
    published_close_unknown
};
struct TransactionReceipt {
    TransactionTerminal result{TransactionTerminal::owner_unknown};
    Publication publication{Publication::unassessed};
    bool all_known_retired{};
    // Only the distinct, independently witnessed create borrowed-source
    // byte/digest mismatch can be represented as this integrity refusal.
    bool independent_source_mismatch{};
};
enum class ArchiveRefusal { ordinary, resource };
struct ArchiveReceipt {
    snapshot::Outcome result{snapshot::Outcome::unknown};
    snapshot::Token owner{};
    std::uint64_t extent{};
    // A validated oversized metadata-only input is separately refused only
    // after all its held native owners are known retired. No token, extent,
    // archive allocation or read authority escapes that refusal.
    ArchiveRefusal refusal{ArchiveRefusal::ordinary};
};
class Backend {
  public:
    virtual ~Backend() = default;
    // All callbacks are synchronous. No caller-provided pointer, span,
    // name view, CommandPlan, manifest or stop reference may be retained or
    // accessed after ANY callback return, including unknown. Unknown owner
    // or publication does not mean outstanding work may use caller memory.
    // A real native adapter must independently prove completion and
    // retirement of every borrow/pin before returning, or quarantine work
    // only in its separately owned retained memory/owner arena without
    // escaping a caller borrow. The State and Backend themselves remain
    // retained through terminal unknown; no implicit close or retry.
    // The production official Store entitlement route is separately
    // qualified, only for this prototype advanced new-work creation route.
    // Existing ordinary creation and all free recovery remain ungated.
    // Never call this from help/list/verify/extract or explicit basic create.
    [[nodiscard]] virtual Entitlement entitlement() noexcept = 0;
    [[nodiscard]] virtual ArchiveReceipt open_archive(std::string_view root, std::string_view leaf) noexcept = 0;
    [[nodiscard]] virtual snapshot::Outcome archive_check(snapshot::Token, std::uint64_t extent) noexcept = 0;
    [[nodiscard]] virtual snapshot::Outcome archive_seek(snapshot::Token, unsigned pass) noexcept = 0;
    [[nodiscard]] virtual snapshot::Read archive_read(snapshot::Token, unsigned pass, std::size_t offset,
                                                      raw::Output buffer) noexcept = 0;
    [[nodiscard]] virtual snapshot::Outcome archive_close(snapshot::Token) noexcept = 0;
    // No stage name is supplied by the CLI parser. These separately
    // qualified adapters must prove complete ownership, no replacement,
    // cold verification and exact retirement. The fake contract is not
    // production file/Store/output authority.
    // The basic typed command is always the free original Raw creation
    // route. A future real adapter must distinguish it from the explicit
    // prototype advanced command; it must not consult entitlement for
    // basic work or infer output authority from the command alone.
    [[nodiscard]] virtual TransactionReceipt create(const CommandPlan&, const std::atomic_bool&) noexcept = 0;
    [[nodiscard]] virtual TransactionReceipt extract(const CommandPlan&, raw::View, const raw::Manifest&,
                                                     const std::atomic_bool&) noexcept = 0;
};

enum class Reason {
    unused,
    help,
    metadata_only,
    verified,
    committed,
    usage,
    path,
    count,
    path_alias,
    root_alias,
    entitlement_unavailable,
    unsupported_version,
    wire_refused,
    integrity,
    known_abort,
    stopped,
    resource_refused,
    prerequisite_hold,
    unknown,
    publication_unknown,
    published_close_unknown,
    input
};
struct Result {
    unsigned code{78U};
    Reason reason{Reason::unused};
    Publication publication{Publication::not_published};
    std::size_t members{}, logical{};
};
[[nodiscard]] Result parse_refusal(ParseStatus) noexcept;
class Controller;
class State final {
  public:
    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    State(State&&) = delete;
    State& operator=(State&&) = delete;
    // Caller retains this State and Backend through terminal unknown.
    // Destruction does not perform native close or retry; the callback
    // contract forbids any outstanding borrow of this storage.
    ~State() = default;
    [[nodiscard]] Result result() const noexcept {
        return result_;
    }
    [[nodiscard]] snapshot::Life archive_life() const noexcept {
        return life_;
    }
    [[nodiscard]] std::size_t retained_bytes() const noexcept {
        return arena_.size();
    }
    [[nodiscard]] std::span<const raw::Record> listing() const& noexcept {
        return result_.reason == Reason::metadata_only
                   ? std::span<const raw::Record>(manifest_.entries).first(manifest_.count)
                   : std::span<const raw::Record>{};
    }
    std::span<const raw::Record> listing() const&& = delete;

  private:
    friend class Controller;
    friend Result dispatch(const CommandPlan&, Backend&, raw::View, State&, const std::atomic_bool&) noexcept;
    Result result_{};
    bool started_{};
    snapshot::Life life_{snapshot::Life::empty};
    snapshot::Token owner_{};
    std::vector<raw::Byte> arena_{};
    raw::Manifest manifest_{};
    std::array<raw::Byte, snapshot::scratch_bytes> scratch_{};
};
// Complete concrete backend allocation is an externally stable caller
// contract. Explicit no-overlap preflight before any callback. Portable only.
[[nodiscard]] Result dispatch(const CommandPlan&, Backend&, raw::View backend_storage, State&,
                              const std::atomic_bool&) noexcept;

}  // namespace flitzzip::clean_cli

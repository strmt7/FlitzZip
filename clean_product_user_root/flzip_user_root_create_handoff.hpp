#pragma once

// Original portable composition over the already reviewed source-only
// Session, one maintained Raw create controller and OutputStageBridge.
// No Windows ABI, user file, loader, output path or release action here.
#include "flzip_user_root_join_records.hpp"
#include "flzip_user_root_source_borrow.hpp"
#include "flzip_user_root_output_stage.hpp"

#include <array>
#include <optional>

namespace flitzzip::clean_user_root_snapshot::native_adapter {

struct DestinationAuthorityObservation {
    Outcome outcome{Outcome::unknown};
    DeviceMapping mapping{};
    TokenIdentity token{};
};
struct DestinationOpen {
    Outcome outcome{Outcome::unknown};
    std::uint64_t raw{};
};
struct DestinationObservation {
    Outcome outcome{Outcome::unknown};
    Mark mark{};
    Digest security{};
    bool writable_lease{}, atomic_no_replace{}, private_fixed_fixture{};
    bool operator==(const DestinationObservation&) const = default;
};

// Trusted private native-shaped adapter for omitted destination-exclusive
// directories only. No namespace mutation. All callbacks are synchronous;
// no retained caller pointers. The concrete adapter must independently
// observe actual rights and hold every unknown raw/owned scratch. Any
// transient token acquisition must reject alias to every supplied raw owner
// before close. Never acquire the already-held shared ancestor again.
class DestinationCalls {
  public:
    virtual ~DestinationCalls() = default;
    [[nodiscard]] virtual DestinationAuthorityObservation
    authority(std::uint64_t process_token, std::span<const JoinedFileWitness> held_source,
              std::span<const std::uint64_t> held_destination) noexcept = 0;
    [[nodiscard]] virtual Observation parent(Index, std::uint64_t raw, std::string_view exact) noexcept = 0;
    [[nodiscard]] virtual DestinationOpen open(Index, std::uint64_t parent_raw, std::string_view relative_leaf,
                                               bool writable) noexcept = 0;
    [[nodiscard]] virtual DestinationObservation mark(Index, std::uint64_t raw, std::string_view exact,
                                                      bool writable) noexcept = 0;
    [[nodiscard]] virtual Outcome close(std::uint64_t raw) noexcept = 0;
};

enum class HandoffCode {
    unused,
    running,
    input,
    stopped,
    known_refused,
    source_integrity,
    known_abort,
    abort_incomplete,
    unknown,
    publication_unknown,
    published_integrity_unknown,
    published_close_unknown,
    cleanup_unknown,
    committed
};
enum class DestinationCode { unused, active, ready, stopped, known_refused, unknown, retired };
struct HandoffReceipt {
    HandoffCode result{HandoffCode::unused};
    create::Status controller{create::Status::unused};
    DestinationCode destination{DestinationCode::unused};
    SessionReceipt source{};
    BorrowReceipt borrow{};
    OutputReceipt output{};
    JoinReceipt join{};
    std::size_t destination_calls{}, destination_live{}, destination_unknown{}, destination_closed{};
    std::size_t create_calls{}, create_polls{}, archive_extent{}, verified_members{};
    bool source_finished{}, source_retired{}, destination_retired{}, published_known{}, sticky_unknown{};
};

// All referenced owners and their full externally qualified call-object
// representations must be stable, distinct, serialized and retained
// through terminal uncertainty. Caller supplies a ready source-only
// Session only after lexical/operation admission. No raw owner is exposed
// in a public receipt. Out-of-contract overlap is non-mutating refusal;
// caller must stop/retain. A single composed Raw controller owns the body.
class CreateHandoff final : private create::Backend {
  public:
    CreateHandoff(Session& source, DestinationCalls& destination, View destination_storage, OutputCalls& output,
                  View output_storage) noexcept
        : source_(source), destination_calls_(destination), destination_storage_(destination_storage),
          output_calls_(output), output_storage_(output_storage), borrow_(source) {}
    CreateHandoff(const CreateHandoff&) = delete;
    CreateHandoff& operator=(const CreateHandoff&) = delete;
    CreateHandoff(CreateHandoff&&) = delete;
    CreateHandoff& operator=(CreateHandoff&&) = delete;
    ~CreateHandoff() override = default;
    [[nodiscard]] HandoffReceipt run() noexcept;
    [[nodiscard]] HandoffReceipt receipt() const noexcept;

  private:
    enum class DirectoryLife { empty, reserved, held, retired, unknown };
    struct DirectorySlot {
        DirectoryLife life{DirectoryLife::empty};
        DestinationObservation observed{};
    };
    Session& source_;
    DestinationCalls& destination_calls_;
    View destination_storage_;
    OutputCalls& output_calls_;
    View output_storage_;
    SourceBorrowBridge borrow_;
    create::State state_{};
    OutputAuthority output_authority_{};
    std::optional<OutputStageBridge> output_{};
    DestinationChain chain_{};
    std::array<JoinedFileWitness, max_source_only_owners> captured_{}, repeated_{};
    std::array<JoinedDirectoryWitness, destination_chain_max> destination_rows_{};
    std::array<DirectorySlot, destination_chain_max> destination_slots_{};
    std::array<std::uint64_t, destination_chain_max> destination_raws_{};
    std::array<std::uint64_t, 1U> raw_only_{};
    std::array<ForeignWitness, join_file_exclusion_max> excluded_{};
    std::size_t source_count_{}, destination_used_{}, destination_calls_count_{}, destination_closed_{};
    JoinReceipt join_{};
    HandoffCode result_{HandoffCode::unused};
    DestinationCode destination_result_{DestinationCode::unused};
    bool borrow_started_{}, source_finished_{}, source_retired_{}, destination_retired_{}, sticky_{}, active_{};

    [[nodiscard]] bool overlaps_input() const noexcept;
    [[nodiscard]] bool preflight() noexcept;
    [[nodiscard]] bool capture(std::span<JoinedFileWitness>) const noexcept;
    [[nodiscard]] bool destination_issue(bool cleanup = false) noexcept;
    [[nodiscard]] bool destination_authority() noexcept;
    [[nodiscard]] bool destination_parent(Index, const Mark&, std::uint64_t) noexcept;
    [[nodiscard]] bool destination_mark_valid(const DestinationObservation&, bool,
                                              const create::Identity&) const noexcept;
    [[nodiscard]] bool acquire_destination() noexcept;
    [[nodiscard]] bool retire_destination() noexcept;
    [[nodiscard]] bool join_repeat() noexcept;
    [[nodiscard]] bool finish_source() noexcept;
    [[nodiscard]] bool prepare_output_authority() noexcept;
    [[nodiscard]] HandoffReceipt poison(HandoffCode = HandoffCode::unknown) noexcept;
    [[nodiscard]] HandoffReceipt known_terminal(HandoffCode) noexcept;
    [[nodiscard]] HandoffReceipt resolve_controller(create::Status) noexcept;
    [[nodiscard]] bool output_ready() const noexcept;

    [[nodiscard]] bool stop_requested() noexcept override;
    [[nodiscard]] create::Outcome open_source(const create::Parent&, const create::SourceRecord&,
                                              create::Owner&) noexcept override;
    [[nodiscard]] create::ReadReceipt read_source(const create::Owner&, raw::Output) noexcept override;
    [[nodiscard]] create::Outcome verify_source(const create::Owner&, raw::View) noexcept override;
    [[nodiscard]] create::Outcome close_source(const create::Owner&) noexcept override;
    [[nodiscard]] create::Outcome begin_staging(const create::Parent&, std::string_view,
                                                create::Owner&) noexcept override;
    [[nodiscard]] create::WriteReceipt write_once(const create::Owner&, raw::View) noexcept override;
    [[nodiscard]] create::Outcome flush(const create::Owner&) noexcept override;
    [[nodiscard]] create::Outcome verify_staging(const create::Owner&, raw::View) noexcept override;
    [[nodiscard]] create::Outcome prepublish(const create::Parent&, const create::Owner&, std::string_view,
                                             raw::View) noexcept override;
    [[nodiscard]] create::PublishReceipt publish_no_replace(const create::Parent&, const create::Owner&,
                                                            std::string_view) noexcept override;
    [[nodiscard]] create::Outcome verify_published(const create::Parent&, const create::Owner&, std::string_view,
                                                   raw::View) noexcept override;
    [[nodiscard]] create::Outcome close_staging(const create::Owner&) noexcept override;
    [[nodiscard]] create::Outcome erase_staging(const create::Parent&, const create::Owner&) noexcept override;
    [[nodiscard]] create::Outcome verify_absent(const create::Parent&, const create::Owner&) noexcept override;
};
static_assert(sizeof(CreateHandoff) <= 131072U);

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

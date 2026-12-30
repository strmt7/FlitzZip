#pragma once

// Original bounded portable adapter over explicit native-shaped operations.
// No Windows SDK, native function, loader, process, file, token, user path
// or output access occurs in this source. Real bridge qualification is separate.
#include "flzip_user_root_native_adapter_records.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_user_root_snapshot::native_adapter {

// Separate prototype admitted source-borrow operation budget. Existing
// observe/retire mode keeps its exact original semantic cap.
inline constexpr std::size_t max_borrow_semantic_operations =
    raw::max_members * 5U * ((absolute_depth + 1U + raw::max_segments) * 16U + 6U) + 2U * raw::max_members +
    6U * (max_chunks_one_pass + raw::max_members) + 12U;
static_assert(max_borrow_semantic_operations == 132358U);

enum class FileInfo { identity, attributes, basic, standard, name, streams, case_sensitive };
struct HandleResult {
    BoolResult result{};
    std::uint64_t raw{};
};
struct CountResult {
    std::uint32_t count{}, error{};
};
struct VolumeResult {
    BoolResult result{};
    std::uint32_t component{}, flags{}, serial{};
};
struct ExtentResult {
    BoolResult result{};
    std::uint32_t extent{};
};
struct UserResult {
    BoolResult result{};
    std::uint32_t extent{};
    std::uint64_t base{};
};
struct PositionResult {
    BoolResult result{};
    std::int64_t cursor{};
};

class NativeCalls {
  public:
    virtual ~NativeCalls() = default;
    // Exactly one native-shaped semantic operation per callback. The real
    // bridge must supply immediate captured error/return/owner and complete
    // initialized bounded allocations, not fabricated successful values.
    [[nodiscard]] virtual std::uint64_t current_thread() noexcept = 0;
    [[nodiscard]] virtual HandleResult thread_token(std::uint64_t pseudo, std::uint32_t access,
                                                    bool open_as_self) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t current_process() noexcept = 0;
    [[nodiscard]] virtual HandleResult process_token(std::uint64_t pseudo, std::uint32_t access) noexcept = 0;
    [[nodiscard]] virtual UserResult token_user(std::uint64_t raw, Output allocation) noexcept = 0;
    [[nodiscard]] virtual ExtentResult token_statistics(std::uint64_t raw, Output allocation) noexcept = 0;
    [[nodiscard]] virtual CountResult dos_device(char drive, Output allocation) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t drive_type(char drive) noexcept = 0;
    [[nodiscard]] virtual records::OpenReceipt open(const OpenRequest&) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t file_type(std::uint64_t raw) noexcept = 0;
    [[nodiscard]] virtual BoolResult file_info(std::uint64_t raw, FileInfo, Output allocation) noexcept = 0;
    [[nodiscard]] virtual CountResult final_name(std::uint64_t raw, std::uint32_t flags,
                                                 Output allocation) noexcept = 0;
    [[nodiscard]] virtual VolumeResult volume(std::uint64_t raw, Output fs_name) noexcept = 0;
    [[nodiscard]] virtual ExtentResult owner_dacl(std::uint64_t raw, std::uint32_t security_information,
                                                  Output allocation) noexcept = 0;
    [[nodiscard]] virtual PositionResult position(std::uint64_t raw, std::int64_t distance,
                                                  std::uint32_t method) noexcept = 0;
    [[nodiscard]] virtual ExtentResult read_file(std::uint64_t raw, Output allocation) noexcept = 0;
    [[nodiscard]] virtual BoolResult close(std::uint64_t raw) noexcept = 0;
};

enum class GateReason { none, known_gate_refused, stopped, unknown };
enum class SessionCode {
    unused,
    running,
    ready,
    retired,
    input,
    stopped,
    known_gate_refused,
    unknown,
    metadata,
    integrity,
    destination_conflict,
    busy_borrow,
    busy_join
};
struct SessionReceipt {
    SessionCode result{SessionCode::unused};
    Status neutral{Status::unused};
    GateReason gate{GateReason::none};
    std::size_t semantic_calls{}, hash_blocks{}, live_raw{}, unknown_raw{};
    bool exact_conflict{}, sticky_unknown{};
};
// Exact aggregate source-only witness counts. No raw owner or FileID
// is returned to the caller, including at a terminal unknown.
struct SourceRetentionReceipt {
    std::size_t file_identity_owners{}, raw_only_token_owners{};
    bool complete{};
};
class Session;
class SourceBorrowBridge;
class CreateHandoff;

class PortableBackend final : public Backend {
  public:
    PortableBackend(const PortableBackend&) = delete;
    PortableBackend& operator=(const PortableBackend&) = delete;
    PortableBackend(PortableBackend&&) = delete;
    PortableBackend& operator=(PortableBackend&&) = delete;
    // The destructor performs no raw-handle operation. An unknown session
    // remains a bounded quarantine, not permission to retry or retire.
    ~PortableBackend() override = default;

  private:
    friend class Session;
    friend class SourceBorrowBridge;
    friend class CreateHandoff;
    PortableBackend(const Plan& plan, NativeCalls& calls, const std::atomic_bool& stop,
                    const SourceRoster* roster = nullptr) noexcept
        : plan_(plan), calls_(calls), stop_(stop), source_roster_(roster) {}
    struct RawSlot {
        std::uint64_t raw{};
        Life life{Life::empty};
    };
    struct NodeSlot {
        RawSlot owner{};
        Mark mark{};
        unsigned completed_passes{};
        bool admitted{};
    };
    static_assert(sizeof(NodeSlot) <= native_slot_cap);
    struct Scratch {
        std::array<Byte, dos_mapping_bytes> mapping{};
        std::array<Byte, 24U> id{}, standard{};
        std::array<Byte, 8U> attr{};
        std::array<Byte, 40U> basic{};
        std::array<Byte, file_name_bytes> filename{}, finalname{};
        std::array<Byte, records::stream_buffer_bytes> stream{};
        std::array<Byte, 4U> sensitive{};
        std::array<Byte, volume_fs_bytes> fs{};
        std::array<Byte, records::descriptor_max_bytes> acl{};
        std::array<Byte, token_user_bytes> user{};
        std::array<Byte, token_stats_bytes> stats{};
    };
    static_assert(sizeof(Scratch) + sizeof(NamePlan) + sizeof(NameResult) <= scratch_cap);
    const Plan& plan_;
    NativeCalls& calls_;
    const std::atomic_bool& stop_;
    const SourceRoster* source_roster_{};
    // Joined destination owners are distinct live raw-only exclusions for transient source acquisitions.
    // Empty in every original standalone mode; the private composer retains this exact span until known close.
    std::span<const std::uint64_t> joined_external_raws_{};
    std::array<NodeSlot, max_owners> nodes_{};
    RawSlot process_{}, thread_{}, probe_{};
    Scratch scratch_{};
    DeviceMapping mapping_{};
    TokenIdentity token_{};
    StreamHash hash_{};
    const Byte* pending_data_{};
    std::size_t pending_size_{}, semantic_calls_{}, hash_blocks_{}, cursor_{}, opened_{};
    Index active_file_{no_node};
    unsigned active_pass_{};
    Token hash_token_{};
    bool token_ready_{}, mapping_ready_{}, hash_eof_{}, sticky_{}, exact_conflict_{};
    bool borrow_active_{}, borrow_used_{};
    std::size_t borrow_semantic_calls_{};
    GateReason gate_{GateReason::none};

    [[nodiscard]] std::size_t planned_count() const noexcept;
    [[nodiscard]] Index planned_index(std::size_t ordinal) const noexcept;
    [[nodiscard]] bool planned_node(Index) const noexcept;
    [[nodiscard]] Outcome issue(bool cleanup = false) noexcept;
    [[nodiscard]] Outcome poison() noexcept;
    [[nodiscard]] Outcome refuse_gate() noexcept;
    [[nodiscard]] Outcome note_gate(Outcome) noexcept;
    [[nodiscard]] bool duplicate_raw(const RawSlot&) const noexcept;
    [[nodiscard]] bool held(const RawSlot&) const noexcept;
    [[nodiscard]] Outcome close_raw(RawSlot&) noexcept;
    [[nodiscard]] Outcome token_thread_gate() noexcept;
    [[nodiscard]] TokenResult token_record() noexcept;
    [[nodiscard]] Outcome initialize() noexcept;
    [[nodiscard]] Outcome repeat_token() noexcept;
    [[nodiscard]] Outcome repeat_map(bool initial = false) noexcept;
    [[nodiscard]] Outcome finish_gate() noexcept;
    [[nodiscard]] Outcome close_primary() noexcept;
    [[nodiscard]] bool all_known_retired() const noexcept;
    [[nodiscard]] Observation collect_mark(Index) noexcept;
    [[nodiscard]] Outcome parent_gate(Index) noexcept;
    [[nodiscard]] Outcome current_gate(Index) noexcept;
    [[nodiscard]] Outcome open_owner(RawSlot&, const OpenRequest&, bool& absent) noexcept;
    [[nodiscard]] bool node_owner(Index, Token) const noexcept;
    [[nodiscard]] Outcome query(std::uint64_t raw, FileInfo, Output, BoolResult&,
                                QueryKind = QueryKind::ordinary) noexcept;
    [[nodiscard]] bool pending_alias(Output) const noexcept;
    [[nodiscard]] Advisory gate_advisory(Outcome) noexcept;

    [[nodiscard]] Open open_node(Index, NodeView, Token parent) noexcept override;
    [[nodiscard]] Observation mark_node(Index, Token) noexcept override;
    [[nodiscard]] Outcome seek_zero(Index, Token, unsigned pass) noexcept override;
    [[nodiscard]] Open hash_begin(Index, unsigned pass) noexcept override;
    [[nodiscard]] Read read(Index, Token, unsigned pass, std::size_t offset, Output) noexcept override;
    [[nodiscard]] Outcome hash_update(Token hash_owner, View bytes) noexcept override;
    [[nodiscard]] HashValue hash_finish(Token hash_owner) noexcept override;
    [[nodiscard]] Outcome hash_retire(Token hash_owner) noexcept override;
    [[nodiscard]] Advisory destination_absence(Token destination, std::string_view final_leaf,
                                               std::string_view staging_leaf) noexcept override;
    [[nodiscard]] Outcome close_node(Index, Token) noexcept override;
};
static_assert(sizeof(PortableBackend) <= backend_storage_cap);

// One explicit session. Plan, stop, complete concrete call object's supplied
// representation and this Session remain live and stable/nonoverlapping
// through explicit retirement or terminal unknown. The call object is a
// trusted bridge contract; its allocation span is not independently
// established by a subtype's claimed size. No backend/raw handle is exposed.
class Session final {
  public:
    Session(const Plan&, NativeCalls&, View call_storage, const std::atomic_bool&) noexcept;
    // Explicit separate source-only mode; the exact stable roster remains
    // disjoint and alive with Plan/calls/stop through known close or unknown.
    Session(const Plan&, const SourceRoster&, NativeCalls&, View call_storage, const std::atomic_bool&) noexcept;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Session(Session&&) = delete;
    Session& operator=(Session&&) = delete;
    ~Session() = default;
    [[nodiscard]] SessionReceipt observe() noexcept;
    [[nodiscard]] SessionReceipt retire() noexcept;
    [[nodiscard]] SessionReceipt receipt() const noexcept;
    [[nodiscard]] SourceRetentionReceipt source_retention() const noexcept;
    [[nodiscard]] std::span<const Digest> digests() const& noexcept {
        return result_ == SessionCode::ready ? state_.digests() : std::span<const Digest>{};
    }
    std::span<const Digest> digests() const&& = delete;
    [[nodiscard]] std::size_t logical_extent() const noexcept {
        return result_ == SessionCode::ready ? state_.logical_extent() : 0U;
    }

  private:
    friend class SourceBorrowBridge;
    friend class CreateHandoff;
    // Typed private source-only witness access. No duplicate retained paths
    // or fabricated FileID for the process token. Future output composition
    // must independently bind these exact held rows; no output join here.
    struct SourceFileWitness {
        Index index{no_node};
        std::uint64_t raw{};
        Identity identity{};
    };
    struct ProcessTokenWitness {
        std::uint64_t raw{};
    };
    [[nodiscard]] SourceFileWitness source_file_witness(std::size_t ordinal) const noexcept;
    [[nodiscard]] ProcessTokenWitness source_token_witness() const noexcept;
    [[nodiscard]] bool source_witnesses_valid() const noexcept;
    [[nodiscard]] bool overlaps_input() const noexcept;
    [[nodiscard]] bool admitted() const noexcept;
    [[nodiscard]] SessionReceipt resolve_abort() noexcept;
    [[nodiscard]] SessionReceipt terminal(SessionCode) noexcept;
    const Plan& plan_;
    const SourceRoster* source_roster_{};
    NativeCalls& calls_;
    View call_storage_;
    const std::atomic_bool& stop_;
    PortableBackend backend_;
    State state_{};
    SessionCode result_{SessionCode::unused};
    const SourceBorrowBridge* joined_borrow_{};
    bool joined_active_{};
};

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

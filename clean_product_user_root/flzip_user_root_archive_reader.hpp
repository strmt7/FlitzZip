#pragma once

// Original single-use, read-only archive Backend over the exact synchronous
// native call contract. The Windows application supplies Win32ArchiveCalls;
// synthetic test injection is never a production fallback.
#include "flzip_clean_cli.hpp"
#include "flzip_user_root_native_adapter_backend.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace cli = flitzzip::clean_cli;
inline constexpr std::size_t max_archive_normal_calls = 4096U;
inline constexpr std::size_t max_archive_raw_owners = max_archive_path_owners + 2U;
inline constexpr std::size_t max_archive_cleanup_calls = max_archive_raw_owners;
static_assert(max_archive_raw_owners == 20U && max_archive_normal_calls == 4096U);
enum class ArchivePhase {
    unused,
    opening,
    check1,
    seek1,
    read1,
    after1,
    check2,
    seek2,
    read2,
    after2,
    complete,
    retired,
    unknown
};
struct ArchiveReaderObservation {
    ArchivePhase phase{ArchivePhase::unused};
    std::size_t normal_calls{}, cleanup_calls{}, live_raw{}, uncertain_raw{};
    bool sticky_unknown{}, resource_refused{};
};
class ArchiveReader final : public cli::Backend {
  public:
    // The full concrete NativeCalls representation and stop must be stable,
    // independently owned and disjoint for this nonmoving single-use reader.
    // Caller-supplied representations that overlap are outside the contract;
    // refusal in that case is nonmutating and the caller must stop/retain the
    // implicated owner, never retry. Ordinary disjoint input remains single-use.
    ArchiveReader(NativeCalls& calls, View calls_storage, const std::atomic_bool& stop) noexcept
        : calls_(calls), calls_storage_(calls_storage), stop_(stop) {}
    ArchiveReader(const ArchiveReader&) = delete;
    ArchiveReader& operator=(const ArchiveReader&) = delete;
    ArchiveReader(ArchiveReader&&) = delete;
    ArchiveReader& operator=(ArchiveReader&&) = delete;
    ~ArchiveReader() override = default;  // no implicit native close or retry
    [[nodiscard]] ArchiveReaderObservation observation() const noexcept;
    [[nodiscard]] cli::Entitlement entitlement() noexcept override;
    [[nodiscard]] cli::ArchiveReceipt open_archive(std::string_view root, std::string_view leaf) noexcept override;
    [[nodiscard]] Outcome archive_check(Token owner, std::uint64_t extent) noexcept override;
    [[nodiscard]] Outcome archive_seek(Token owner, unsigned pass) noexcept override;
    [[nodiscard]] Read archive_read(Token owner, unsigned pass, std::size_t offset, Output out) noexcept override;
    [[nodiscard]] Outcome archive_close(Token owner) noexcept override;
    [[nodiscard]] cli::TransactionReceipt create(const cli::CommandPlan&, const std::atomic_bool&) noexcept override;
    [[nodiscard]] cli::TransactionReceipt extract(const cli::CommandPlan&, View, const raw::Manifest&,
                                                  const std::atomic_bool&) noexcept override;

  private:
    struct RawSlot {
        std::uint64_t raw{};
        Life life{Life::empty};
    };
    struct NodeSlot {
        RawSlot owner{};
        Mark mark{};
        bool admitted{};
    };
    struct WireScratch {
        std::array<Byte, 24U> id{}, standard{};
        std::array<Byte, 8U> attr{};
        std::array<Byte, 40U> basic{};
        std::array<Byte, file_name_bytes> filename{}, finalname{}, stream{};
        std::array<Byte, 4U> sensitive{};
        std::array<Byte, volume_fs_bytes> fs{};
        std::uint32_t file_type{}, final_count{}, volume_serial{}, volume_component{}, volume_flags{};
        bool operator==(const WireScratch&) const = default;
    };
    struct Guard {
        ArchiveReader& reader;
        bool entered{};
        explicit Guard(ArchiveReader&) noexcept;
        ~Guard();
        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;
    };
    NativeCalls& calls_;
    View calls_storage_;
    const std::atomic_bool& stop_;
    ArchivePathPlan plan_{};
    std::array<NodeSlot, max_archive_path_owners> nodes_{};
    RawSlot process_{}, thread_{};
    std::array<Byte, token_user_bytes> user_{};
    std::array<Byte, token_stats_bytes> statistics_{};
    std::array<Byte, dos_mapping_bytes> mapping_bytes_{};
    std::array<Byte, scratch_bytes> read_{};
    WireScratch wire_{}, resource_wire_{};
    DeviceMapping mapping_{};
    TokenIdentity token_{};
    ArchivePhase phase_{ArchivePhase::unused};
    std::size_t normal_{}, cleanup_{}, cursor_{};
    bool busy_{}, sticky_{}, token_ready_{}, mapping_ready_{}, resource_refused_{};
    static constexpr Token archive_token = 1U;
    [[nodiscard]] bool authority_valid() const noexcept;
    [[nodiscard]] bool input_alias(const void*, std::size_t) const noexcept;
    [[nodiscard]] bool held(const RawSlot&) const noexcept;
    [[nodiscard]] bool duplicate_raw(const RawSlot&) const noexcept;
    [[nodiscard]] bool duplicate_identity(Index, const Identity&) const noexcept;
    [[nodiscard]] Outcome poison() noexcept;
    [[nodiscard]] Outcome issue() noexcept;
    [[nodiscard]] Outcome retire_raw(RawSlot&) noexcept;
    [[nodiscard]] Outcome retire_all() noexcept;
    [[nodiscard]] Outcome thread_gate() noexcept;
    [[nodiscard]] TokenResult token_record() noexcept;
    [[nodiscard]] Outcome repeat_token() noexcept;
    [[nodiscard]] Outcome repeat_map(bool initial = false) noexcept;
    [[nodiscard]] Outcome initialize() noexcept;
    [[nodiscard]] Outcome acquire(Index) noexcept;
    [[nodiscard]] Outcome query(std::uint64_t, FileInfo, Output, RecordView&, QueryKind = QueryKind::ordinary) noexcept;
    [[nodiscard]] ArchiveMarkObservation collect(Index, const Identity* expected = nullptr) noexcept;
    [[nodiscard]] Outcome current(Index) noexcept;
    [[nodiscard]] Outcome parent_gate(Index) noexcept;
    [[nodiscard]] Outcome full_gate() noexcept;
    [[nodiscard]] Outcome resource_gate(Index) noexcept;
    [[nodiscard]] cli::ArchiveReceipt refuse_open(Outcome, bool resource = false) noexcept;
    [[nodiscard]] bool archive_held(Token) const noexcept;
};
static_assert(sizeof(ArchiveReader) <= 32768U);
}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

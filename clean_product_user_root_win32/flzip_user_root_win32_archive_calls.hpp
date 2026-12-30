#pragma once

// Original direct Windows read-only archive call bridge. No fallback,
// provider, write, destination or user-data action occurs merely by inclusion.
#include "flzip_user_root_native_adapter_backend.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
class Win32ArchiveCalls final : public NativeCalls {
  public:
    Win32ArchiveCalls() = default;
    Win32ArchiveCalls(const Win32ArchiveCalls&) = delete;
    Win32ArchiveCalls& operator=(const Win32ArchiveCalls&) = delete;
    Win32ArchiveCalls(Win32ArchiveCalls&&) = delete;
    Win32ArchiveCalls& operator=(Win32ArchiveCalls&&) = delete;
    // Raw owners are exclusively held by the ArchiveReader. There is no
    // implicit native close in this transport destructor. Its owned scratch
    // stays in the process arena across every terminal unknown.
    ~Win32ArchiveCalls() override = default;
    [[nodiscard]] std::uint64_t current_thread() noexcept override;
    [[nodiscard]] HandleResult thread_token(std::uint64_t pseudo, std::uint32_t access,
                                            bool open_as_self) noexcept override;
    [[nodiscard]] std::uint64_t current_process() noexcept override;
    [[nodiscard]] HandleResult process_token(std::uint64_t pseudo, std::uint32_t access) noexcept override;
    [[nodiscard]] UserResult token_user(std::uint64_t raw, Output allocation) noexcept override;
    [[nodiscard]] ExtentResult token_statistics(std::uint64_t raw, Output allocation) noexcept override;
    [[nodiscard]] CountResult dos_device(char drive, Output allocation) noexcept override;
    [[nodiscard]] std::uint32_t drive_type(char drive) noexcept override;
    [[nodiscard]] records::OpenReceipt open(const OpenRequest&) noexcept override;
    [[nodiscard]] std::uint32_t file_type(std::uint64_t raw) noexcept override;
    [[nodiscard]] BoolResult file_info(std::uint64_t raw, FileInfo, Output allocation) noexcept override;
    [[nodiscard]] CountResult final_name(std::uint64_t raw, std::uint32_t flags, Output allocation) noexcept override;
    [[nodiscard]] VolumeResult volume(std::uint64_t raw, Output fs_name) noexcept override;
    // The read-only profile cannot acquire destination ACL authority.
    // The unsupported operation returns no admitted receipt and calls no OS API.
    [[nodiscard]] ExtentResult owner_dacl(std::uint64_t raw, std::uint32_t security_information,
                                          Output allocation) noexcept override;
    [[nodiscard]] PositionResult position(std::uint64_t raw, std::int64_t distance,
                                          std::uint32_t method) noexcept override;
    [[nodiscard]] ExtentResult read_file(std::uint64_t raw, Output allocation) noexcept override;
    [[nodiscard]] BoolResult close(std::uint64_t raw) noexcept override;

  private:
    // No OS address refers to a caller span. A returned TOKEN_USER pointer
    // is a numeric witness into this independently owned aligned allocation;
    // the neutral parser checks its offset in the copied bytes, never follows it.
    // User and statistics storage are distinct and remain live through decode.
    alignas(std::max_align_t) std::array<Byte, token_user_bytes> user_{};
    alignas(std::max_align_t) std::array<Byte, token_stats_bytes> statistics_{};
    alignas(std::max_align_t) std::array<Byte, file_name_bytes> information_{};
    alignas(std::max_align_t) std::array<Byte, scratch_bytes> read_{};
    // Retain every possible NtCreateFile output, IOSB and object/name record
    // in the process arena across unknown completion. No stack-local output
    // address may outlive that call's guarded owner observation.
    alignas(std::max_align_t) std::array<Byte, 256U> open_storage_{};
    unsigned long read_count_{};  // exact Windows DWORD asserted in the implementation
    std::array<wchar_t, dos_mapping_bytes / 2U> dos_{};
    std::array<wchar_t, final_name_units> final_{};
    std::array<wchar_t, volume_fs_bytes / 2U> fs_{};
};
static_assert(sizeof(Win32ArchiveCalls) <= 8192U);
}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

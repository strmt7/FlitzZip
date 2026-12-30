// Original read-only Windows transport implementation. Explicit SDK imports;
// no dynamic API lookup, write, delete, rename, provider or installation.
#if !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC) || defined(_M_IX86)
#error FLITZ_CLEAN_ARCHIVE_WINDOWS_AMD64_ONLY
#endif
#if defined(WIN32_LEAN_AND_MEAN) || defined(NOMINMAX) || defined(WIN32_NO_STATUS)
#error FLITZ_CLEAN_ARCHIVE_WINDOWS_HEADER_PROFILE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define WIN32_NO_STATUS
#include <sdkddkver.h>
#include <Windows.h>
#undef WIN32_NO_STATUS
#include <winternl.h>
#include <ntstatus.h>
#include <fileapi.h>
#include <handleapi.h>
#include <processthreadsapi.h>
#include <securitybaseapi.h>

#include "flzip_user_root_win32_archive_calls.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>

// Same explicit public documented ABI as the existing independent extract
// transport; installed SDK and actual compiler/link/loader remain separate gates.
extern "C" __declspec(dllimport) NTSTATUS NTAPI NtCreateFile(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
                                                             PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
static_assert(sizeof(void*) == 8U && sizeof(std::uintptr_t) == 8U && sizeof(wchar_t) == 2U && sizeof(BOOL) == 4U &&
              sizeof(NTSTATUS) == 4U && sizeof(DWORD) == 4U && sizeof(ULONG_PTR) == 8U);
static_assert(sizeof(FILE_ID_INFO) == 24U && sizeof(FILE_ATTRIBUTE_TAG_INFO) == 8U && sizeof(FILE_BASIC_INFO) == 40U &&
              sizeof(FILE_STANDARD_INFO) == 24U && sizeof(FILE_CASE_SENSITIVE_INFO) == 4U &&
              sizeof(TOKEN_STATISTICS) == token_stats_bytes && sizeof(IO_STATUS_BLOCK) == 16U);
static_assert(std::is_same_v<DWORD, unsigned long>);
struct OpenScratch {
    std::array<wchar_t, object_name_units> name{};
    UNICODE_STRING unicode{};
    OBJECT_ATTRIBUTES attrs{};
    IO_STATUS_BLOCK receipt{};
    HANDLE returned{};
};
static_assert(sizeof(OpenScratch) <= 256U && alignof(OpenScratch) <= alignof(std::max_align_t) &&
              std::is_trivially_destructible_v<OpenScratch>);
constexpr auto raw_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
constexpr auto pseudo_process = std::numeric_limits<std::uint64_t>::max();
constexpr auto pseudo_thread = pseudo_process - 1U;
[[nodiscard]] bool ordinary(std::uint64_t h) noexcept {
    return h != 0U && h <= raw_max;
}
[[nodiscard]] bool drive_letter(char c) noexcept {
    return c >= 'A' && c <= 'Z';
}
[[nodiscard]] HANDLE native_handle(std::uint64_t h) noexcept {
    return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(h));
}
[[nodiscard]] std::uint64_t opaque(HANDLE h) noexcept {
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(h));
}
[[nodiscard]] BoolResult captured(BOOL value) noexcept {
    // On failure capture immediately, before any successor/other OS call.
    const auto error = value == FALSE ? GetLastError() : 0U;
    return {static_cast<std::int32_t>(value), static_cast<std::uint32_t>(error)};
}
[[nodiscard]] bool exact_buffer(Output out, std::size_t n) noexcept {
    return out.size() == n && out.data() != nullptr;
}
void copy_record(Output out, const void* owner, std::size_t n) noexcept {
    // Every call site has checked exact output geometry and known success.
    std::memcpy(out.data(), owner, n);
}
struct InfoShape {
    FILE_INFO_BY_HANDLE_CLASS cls{};
    std::size_t bytes{};
};
[[nodiscard]] InfoShape info_shape(FileInfo info) noexcept {
    switch (info) {
    case FileInfo::identity:
        return {FileIdInfo, 24U};
    case FileInfo::attributes:
        return {FileAttributeTagInfo, 8U};
    case FileInfo::basic:
        return {FileBasicInfo, 40U};
    case FileInfo::standard:
        return {FileStandardInfo, 24U};
    case FileInfo::name:
        return {FileNameInfo, file_name_bytes};
    case FileInfo::streams:
        return {FileStreamInfo, records::stream_buffer_bytes};
    case FileInfo::case_sensitive:
        return {FileCaseSensitiveInfo, 4U};
    }
    return {};
}
[[nodiscard]] bool read_request(const OpenRequest& req) noexcept {
    const auto name = req.name();
    if (name.empty() || name.size() > raw::max_segment || req.object_size != name.size() ||
        req.object[name.size()] != u'\0' || req.unicode_bytes != name.size() * 2U ||
        req.unicode_maximum != req.unicode_bytes + 2U || req.share != 1U || req.disposition != 1U ||
        req.options != 0x00200020U || req.object_attributes != 0U || req.file_attributes != 0U ||
        !req.allocation_null || !req.security_null || !req.qos_null || !req.ea_null || req.ea_length != 0U ||
        (req.desired_access != 0x001000a1U && req.desired_access != 0x00100081U))
        return false;
    if (req.root_raw == 0U)
        return name.size() == 7U && name.substr(0U, 4U) == u"\\??\\" && name[4U] >= u'A' && name[4U] <= u'Z' &&
               name[5U] == u':' && name[6U] == u'\\' && req.desired_access == 0x001000a1U;
    if (!ordinary(req.root_raw))
        return false;
    // The exact immutable ArchivePathPlan independently proves the full
    // closed lexical grammar. This transport also refuses separators, device
    // punctuation and embedded terminators before an OS call.
    for (const auto c : name)
        if (c < u' ' || c > u'~' || c == u'\\' || c == u'/' || c == u':' || c == u'?' || c == u'*')
            return false;
    return name != u"." && name != u"..";
}
}  // namespace

std::uint64_t Win32ArchiveCalls::current_thread() noexcept {
    return opaque(GetCurrentThread());
}
std::uint64_t Win32ArchiveCalls::current_process() noexcept {
    return opaque(GetCurrentProcess());
}
HandleResult Win32ArchiveCalls::thread_token(std::uint64_t pseudo, std::uint32_t access, bool open_as_self) noexcept {
    if (pseudo != pseudo_thread || access != TOKEN_QUERY || !open_as_self)
        return {};
    HANDLE h = nullptr;
    const auto result = captured(OpenThreadToken(native_handle(pseudo), access, TRUE, &h));
    return {result, opaque(h)};
}
HandleResult Win32ArchiveCalls::process_token(std::uint64_t pseudo, std::uint32_t access) noexcept {
    if (pseudo != pseudo_process || access != TOKEN_QUERY)
        return {};
    HANDLE h = nullptr;
    const auto result = captured(OpenProcessToken(native_handle(pseudo), access, &h));
    return {result, opaque(h)};
}
UserResult Win32ArchiveCalls::token_user(std::uint64_t raw, Output out) noexcept {
    if (!ordinary(raw) || !exact_buffer(out, user_.size()))
        return {};
    user_.fill(Byte{});
    DWORD extent = 0U;
    const auto result = captured(
        GetTokenInformation(native_handle(raw), TokenUser, user_.data(), static_cast<DWORD>(user_.size()), &extent));
    if (result.value == 1 && extent <= user_.size())
        copy_record(out, user_.data(), user_.size());
    return {result, extent, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(user_.data()))};
}
ExtentResult Win32ArchiveCalls::token_statistics(std::uint64_t raw, Output out) noexcept {
    if (!ordinary(raw) || !exact_buffer(out, statistics_.size()))
        return {};
    statistics_.fill(Byte{});
    DWORD extent = 0U;
    const auto result = captured(GetTokenInformation(native_handle(raw), TokenStatistics, statistics_.data(),
                                                     static_cast<DWORD>(statistics_.size()), &extent));
    if (result.value == 1 && extent <= statistics_.size())
        copy_record(out, statistics_.data(), statistics_.size());
    return {result, extent};
}
CountResult Win32ArchiveCalls::dos_device(char drive, Output out) noexcept {
    if (!drive_letter(drive) || !exact_buffer(out, dos_mapping_bytes))
        return {};
    dos_.fill(L'\0');
    const std::array<wchar_t, 3U> name{static_cast<wchar_t>(drive), L':', L'\0'};
    const auto count = QueryDosDeviceW(name.data(), dos_.data(), static_cast<DWORD>(dos_.size()));
    const auto error = count == 0U ? GetLastError() : 0U;
    if (count != 0U && count <= dos_.size())
        copy_record(out, dos_.data(), dos_mapping_bytes);
    return {count, error};
}
std::uint32_t Win32ArchiveCalls::drive_type(char drive) noexcept {
    if (!drive_letter(drive))
        return 0U;
    const std::array<wchar_t, 4U> root{static_cast<wchar_t>(drive), L':', L'\\', L'\0'};
    return GetDriveTypeW(root.data());
}
records::OpenReceipt Win32ArchiveCalls::open(const OpenRequest& req) noexcept {
    if (!read_request(req))
        return {};
    // The outer single-use archive owner may call again only after an exact
    // known synchronous open observation. This trivially destructible private
    // storage is never reconstructed after an unknown owner/return.
    auto& owned = *::new (static_cast<void*>(open_storage_.data())) OpenScratch{};
    for (std::size_t i = 0U; i < req.object_size; ++i)
        owned.name[i] = static_cast<wchar_t>(req.object[i]);
    owned.unicode.Length = req.unicode_bytes;
    owned.unicode.MaximumLength = req.unicode_maximum;
    owned.unicode.Buffer = owned.name.data();
    owned.attrs.Length = static_cast<ULONG>(sizeof(owned.attrs));
    owned.attrs.RootDirectory = req.root_raw == 0U ? nullptr : native_handle(req.root_raw);
    owned.attrs.ObjectName = &owned.unicode;
    owned.attrs.Attributes = req.object_attributes;
    owned.receipt.Status = static_cast<NTSTATUS>(-1);
    owned.receipt.Information = std::numeric_limits<ULONG_PTR>::max();
    const auto status = NtCreateFile(&owned.returned, req.desired_access, &owned.attrs, &owned.receipt, nullptr,
                                     req.file_attributes, req.share, req.disposition, req.options, nullptr, 0U);
    // A pending anomaly cannot authorize observation of asynchronous output.
    // Retain every owned output slot; the sentinels mean unobserved, not
    // actual raw/completion/information values. The outer owner stops UNKNOWN.
    if (status == STATUS_PENDING)
        return {static_cast<std::uint32_t>(status), std::numeric_limits<std::uint32_t>::max(),
                std::numeric_limits<std::uint64_t>::max(), std::numeric_limits<std::uint64_t>::max()};
    // Immediately capture primitive status, completion, information and raw
    // owner into the externally reserved slot. No synthetic missing-file success.
    return {static_cast<std::uint32_t>(status), static_cast<std::uint32_t>(owned.receipt.Status),
            static_cast<std::uint64_t>(owned.receipt.Information), opaque(owned.returned)};
}
std::uint32_t Win32ArchiveCalls::file_type(std::uint64_t raw) noexcept {
    if (!ordinary(raw))
        return 0U;
    SetLastError(0U);
    const auto result = GetFileType(native_handle(raw));
    if (result == FILE_TYPE_UNKNOWN)
        static_cast<void>(GetLastError());  // raw unknown is never accepted, regardless of error
    return result;
}
BoolResult Win32ArchiveCalls::file_info(std::uint64_t raw, FileInfo info, Output out) noexcept {
    const auto shape = info_shape(info);
    if (!ordinary(raw) || shape.bytes == 0U || shape.bytes > information_.size() || !exact_buffer(out, shape.bytes))
        return {};
    information_.fill(Byte{});
    const auto result = captured(GetFileInformationByHandleEx(native_handle(raw), shape.cls, information_.data(),
                                                              static_cast<DWORD>(shape.bytes)));
    if (result.value == 1)
        copy_record(out, information_.data(), shape.bytes);
    return result;
}
CountResult Win32ArchiveCalls::final_name(std::uint64_t raw, std::uint32_t flags, Output out) noexcept {
    if (!ordinary(raw) || flags != VOLUME_NAME_NT || !exact_buffer(out, final_name_units * 2U))
        return {};
    final_.fill(L'\0');
    const auto count =
        GetFinalPathNameByHandleW(native_handle(raw), final_.data(), static_cast<DWORD>(final_.size()), flags);
    const auto error = count == 0U ? GetLastError() : 0U;
    if (count != 0U && count < final_.size())
        copy_record(out, final_.data(), final_name_units * 2U);
    return {count, error};
}
VolumeResult Win32ArchiveCalls::volume(std::uint64_t raw, Output out) noexcept {
    if (!ordinary(raw) || !exact_buffer(out, volume_fs_bytes))
        return {};
    fs_.fill(L'\0');
    DWORD serial = 0U, component = 0U, flags = 0U;
    const auto result = captured(GetVolumeInformationByHandleW(native_handle(raw), nullptr, 0U, &serial, &component,
                                                               &flags, fs_.data(), static_cast<DWORD>(fs_.size())));
    if (result.value == 1)
        copy_record(out, fs_.data(), volume_fs_bytes);
    return {result, component, flags, serial};
}
ExtentResult Win32ArchiveCalls::owner_dacl(std::uint64_t, std::uint32_t, Output) noexcept {
    return {};
}
PositionResult Win32ArchiveCalls::position(std::uint64_t raw, std::int64_t distance, std::uint32_t method) noexcept {
    if (!ordinary(raw) || distance != 0 || (method != FILE_BEGIN && method != FILE_CURRENT))
        return {};
    LARGE_INTEGER request{}, actual{};
    request.QuadPart = distance;
    const auto result = captured(SetFilePointerEx(native_handle(raw), request, &actual, method));
    return {result, actual.QuadPart};
}
ExtentResult Win32ArchiveCalls::read_file(std::uint64_t raw, Output out) noexcept {
    if (!ordinary(raw) || out.empty() || out.size() > read_.size() || out.data() == nullptr)
        return {};
    read_.fill(Byte{});
    read_count_ = 0U;
    // Only owned data and count scratch reach the synchronous native call.
    // Both are retained if its receipt is contradictory/unknown; the outer
    // owner does not reuse either slot or permit a next native callback.
    const auto result =
        captured(ReadFile(native_handle(raw), read_.data(), static_cast<DWORD>(out.size()), &read_count_, nullptr));
    // A pending anomaly on this synchronous/null-overlapped profile leaves
    // both owned data and count unobserved. No borrowed copy or successor.
    if (result.value == 0 && result.error == ERROR_IO_PENDING)
        return {result, std::numeric_limits<std::uint32_t>::max()};
    if (result.value == 1 && read_count_ <= out.size())
        copy_record(out, read_.data(), out.size());
    return {result, static_cast<std::uint32_t>(read_count_)};
}
BoolResult Win32ArchiveCalls::close(std::uint64_t raw) noexcept {
    if (!ordinary(raw))
        return {};
    return captured(CloseHandle(native_handle(raw)));
}
}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

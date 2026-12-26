// Original standalone fixed-stock Cabinet signature-status witness.
// Source only until separately admitted compiler, SDK, import and native
// gates. No generic path, signer metadata, fallback, Cabinet call or product.
#ifndef _WIN32
#error This private witness requires the exact admitted Windows x64 stock ABI.
#endif
#if !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64EC)
#error This private witness requires the exact admitted Windows x64 stock ABI.
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#if _WIN32_WINNT != 0x0A00
#error This private witness has one explicit Windows 10-or-later SDK source floor.
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include <softpub.h>
#include <wincrypt.h>
#include <wintrust.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace {
using Byte = unsigned char;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
using Digest = std::array<Byte, 32U>;
constexpr std::size_t kRoleCap = 2U * 1024U * 1024U;
constexpr DWORD kFlags = WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT | WTD_CACHE_ONLY_URL_RETRIEVAL | WTD_DISABLE_MD2_MD4;
static_assert(sizeof(void*) == 8U && sizeof(LONG) == 4U && sizeof(DWORD) == 4U && sizeof(ULONG) == 4U);
static_assert(sizeof(WINTRUST_FILE_INFO) == 32U && sizeof(WINTRUST_DATA) == 88U &&
              sizeof(WINTRUST_SIGNATURE_SETTINGS) == 32U);
static_assert(WTD_UI_NONE == 2U && WTD_CHOICE_FILE == 1U && WTD_REVOKE_WHOLECHAIN == 1U &&
              WTD_STATEACTION_VERIFY == 1U && WTD_STATEACTION_CLOSE == 2U && WSS_VERIFY_SPECIFIC == 1U &&
              WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT == 128U && WTD_CACHE_ONLY_URL_RETRIEVAL == 4096U &&
              WTD_DISABLE_MD2_MD4 == 8192U && kFlags == 12416U);
constexpr GUID kAction = WINTRUST_ACTION_GENERIC_VERIFY_V2;
static_assert(kAction.Data1 == 0x00aac56bU && kAction.Data2 == 0xcd44U && kAction.Data3 == 0x11d0U &&
              kAction.Data4[0U] == 0x8cU && kAction.Data4[1U] == 0xc2U && kAction.Data4[2U] == 0x00U &&
              kAction.Data4[3U] == 0xc0U && kAction.Data4[4U] == 0x4fU && kAction.Data4[5U] == 0xc2U &&
              kAction.Data4[6U] == 0x95U && kAction.Data4[7U] == 0xeeU);

enum class Predicate : unsigned int {
    Arguments = 1U,
    Neutral = 2U,
    Host = 3U,
    Directory = 4U,
    File = 5U,
    Identity = 6U,
    Extent = 7U,
    Read = 8U,
    Digest = 9U,
    Pe = 10U,
    Module = 11U,
    Address = 12U,
    VerifyStatus = 13U,
    VerifyState = 14U,
    VerifyIndex = 15U,
    VerifyInputs = 16U,
    CloseState = 17U,
    CloseModule = 18U,
    CloseHandle = 19U,
    Unexpected = 20U,
};
struct Refusal {
    Predicate why;
};
void require(bool accepted, Predicate why) {
    if (!accepted)
        throw Refusal{why};
}
[[noreturn]] void unknown_retirement(Predicate why, LONG status = 0) noexcept {
    std::fprintf(stderr, "FLITZ_WINTRUST_CABINET HOLD predicate=%u status=%ld retirement=UNKNOWN successor=NO\n",
                 static_cast<unsigned int>(why), status);
    std::fflush(stderr);
    std::fflush(stdout);
    std::_Exit(78);
}

constexpr std::array<const wchar_t*, 3U> kParents{L"C:\\", L"C:\\Windows", L"C:\\Windows\\System32"};
struct Role {
    const wchar_t* name;
    const wchar_t* path;
    std::size_t extent;
    std::string_view sha256;
};
constexpr std::array<Role, 5U> kRoles{{
    {L"Cabinet.dll", L"C:\\Windows\\System32\\Cabinet.dll", 195072U,
     "796d5ee7c215f4bca2b6f934c93dbda7f1612954ed58664e9e246e0fb2ee3ace"},
    {L"wintrust.dll", L"C:\\Windows\\System32\\wintrust.dll", 540976U,
     "c85240bf5c37fcb068b94ce0d2d21c2521a35535b276c57834c3f1be2dec0341"},
    {L"crypt32.dll", L"C:\\Windows\\System32\\crypt32.dll", 1578872U,
     "c336a216e1e009b6da9df39bc257e37957fa3dcd060820636c164ef929af0a1d"},
    {L"kernel32.dll", L"C:\\Windows\\System32\\kernel32.dll", 857856U,
     "ea6ea7ae7fc4c8231e8703a20c669381ef0573122d28cda85fed8ba9d739313b"},
    {L"bcrypt.dll", L"C:\\Windows\\System32\\bcrypt.dll", 195144U,
     "869addb035dca86e5b83c6a014c87627546eac27f114eeb7eb9111d805115e0a"},
}};
constexpr std::size_t kCabinet = 0U, kWinTrust = 1U, kCrypt32 = 2U, kKernel32 = 3U, kBcrypt = 4U;
static_assert(kRoles[kCabinet].extent + kRoles[kWinTrust].extent + kRoles[kCrypt32].extent + kRoles[kKernel32].extent +
                  kRoles[kBcrypt].extent ==
              3367920U);

constexpr int nibble(char c) noexcept {
    return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1);
}
bool equal_digest(const Digest& digest, std::string_view hex) noexcept {
    if (hex.size() != digest.size() * 2U)
        return false;
    for (std::size_t i = 0U; i < digest.size(); ++i) {
        const auto hi = nibble(hex[2U * i]), lo = nibble(hex[2U * i + 1U]);
        if (hi < 0 || lo < 0 || digest[i] != static_cast<Byte>(hi * 16 + lo))
            return false;
    }
    return true;
}
Digest sha256(View input) {
    require(input.size() <= kRoleCap && input.size() <= std::numeric_limits<ULONG>::max(), Predicate::Extent);
    Bytes copy(input.size());
    if (!input.empty())
        std::ranges::copy(input, copy.begin());
    Byte dummy = 0x5aU;
    Digest digest{};
    const auto status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0U, copy.empty() ? &dummy : copy.data(),
                                   static_cast<ULONG>(copy.size()), digest.data(), static_cast<ULONG>(digest.size()));
    require(status == 0 && dummy == 0x5aU && std::ranges::equal(copy, input), Predicate::Digest);
    return digest;
}
void sha_known_answers() {
    constexpr std::array<Byte, 3U> abc{'a', 'b', 'c'};
    require(equal_digest(sha256(abc), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") &&
                equal_digest(sha256(View{}), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
            Predicate::Digest);
}

struct Export {
    std::uint32_t rva{}, image_extent{};
};
bool same_export(const Export& a, const Export& b) noexcept {
    return a.rva == b.rva && a.image_extent == b.image_extent;
}
void pe_extent(View bytes, std::size_t offset, std::size_t extent) {
    require(offset <= bytes.size() && extent <= bytes.size() - offset, Predicate::Pe);
}
std::uint32_t pe_u(View bytes, std::size_t offset, std::size_t extent) {
    require(extent == 2U || extent == 4U, Predicate::Pe);
    pe_extent(bytes, offset, extent);
    std::uint32_t value = 0U;
    for (std::size_t i = 0U; i < extent; ++i)
        value |= static_cast<std::uint32_t>(bytes[offset + i]) << static_cast<unsigned int>(8U * i);
    return value;
}
struct Section {
    std::uint32_t va{}, virtual_extent{}, raw_offset{}, raw_extent{}, flags{};
};
struct Pe {
    View bytes;
    std::array<Section, 96U> sections{};
    std::size_t count{};
    std::uint32_t image_extent{};
    std::size_t at(std::uint32_t rva, std::uint32_t count_bytes, bool executable = false) const {
        require(count_bytes != 0U && rva < image_extent && count_bytes <= image_extent - rva, Predicate::Pe);
        std::size_t offset = 0U, matches = 0U;
        for (std::size_t i = 0U; i < count; ++i) {
            const auto& section = sections[i];
            if (rva < section.va)
                continue;
            const auto delta = rva - section.va;
            if (delta >= section.virtual_extent || count_bytes > section.virtual_extent - delta ||
                delta >= section.raw_extent || count_bytes > section.raw_extent - delta)
                continue;
            require(!executable || (section.flags & IMAGE_SCN_MEM_EXECUTE) != 0U, Predicate::Pe);
            offset = static_cast<std::size_t>(section.raw_offset) + delta;
            pe_extent(bytes, offset, count_bytes);
            ++matches;
        }
        require(matches == 1U, Predicate::Pe);
        return offset;
    }
    bool target_name(std::uint32_t rva) const {
        constexpr std::string_view name = "WinVerifyTrust";
        bool exact = true;
        for (std::uint32_t i = 0U; i < 256U; ++i) {
            require(i <= std::numeric_limits<std::uint32_t>::max() - rva, Predicate::Pe);
            const auto ch = bytes[at(rva + i, 1U)];
            if (ch == 0U) {
                (void)at(rva, i + 1U);
                return exact && i == name.size();
            }
            require(ch >= 0x21U && ch <= 0x7eU, Predicate::Pe);
            if (i >= name.size() || ch != static_cast<Byte>(name[i]))
                exact = false;
        }
        throw Refusal{Predicate::Pe};
    }
};
Export direct_export(View bytes) {
    require(bytes.size() >= 512U && bytes.size() <= kRoleCap && pe_u(bytes, 0U, 2U) == 0x5a4dU, Predicate::Pe);
    const auto nt = static_cast<std::size_t>(pe_u(bytes, 0x3cU, 4U));
    require(nt >= 64U, Predicate::Pe);
    pe_extent(bytes, nt, 24U);
    require(pe_u(bytes, nt, 4U) == 0x4550U && pe_u(bytes, nt + 4U, 2U) == IMAGE_FILE_MACHINE_AMD64 &&
                (pe_u(bytes, nt + 22U, 2U) & IMAGE_FILE_DLL) != 0U,
            Predicate::Pe);
    Pe pe{bytes};
    pe.count = pe_u(bytes, nt + 6U, 2U);
    const auto optional_extent = static_cast<std::size_t>(pe_u(bytes, nt + 20U, 2U));
    require(pe.count > 0U && pe.count <= pe.sections.size() && optional_extent >= 120U, Predicate::Pe);
    const auto optional = nt + 24U;
    pe_extent(bytes, optional, optional_extent);
    require(pe_u(bytes, optional, 2U) == 0x20bU, Predicate::Pe);
    pe.image_extent = pe_u(bytes, optional + 56U, 4U);
    const auto headers = pe_u(bytes, optional + 60U, 4U);
    const auto dirs = pe_u(bytes, optional + 108U, 4U);
    require(pe.image_extent != 0U && headers != 0U && headers <= bytes.size() && dirs >= 1U && dirs <= 16U &&
                static_cast<std::size_t>(dirs) <= (optional_extent - 112U) / 8U,
            Predicate::Pe);
    const auto section_start = optional + optional_extent;
    pe_extent(bytes, section_start, 40U * pe.count);
    require(section_start + 40U * pe.count <= headers, Predicate::Pe);
    for (std::size_t i = 0U; i < pe.count; ++i) {
        const auto pos = section_start + 40U * i;
        auto& current = pe.sections[i];
        current = {pe_u(bytes, pos + 12U, 4U), pe_u(bytes, pos + 8U, 4U), pe_u(bytes, pos + 20U, 4U),
                   pe_u(bytes, pos + 16U, 4U), pe_u(bytes, pos + 36U, 4U)};
        require(current.va >= headers && current.va < pe.image_extent &&
                    current.virtual_extent <= pe.image_extent - current.va,
                Predicate::Pe);
        if (current.raw_extent != 0U) {
            require(current.raw_offset >= headers, Predicate::Pe);
            pe_extent(bytes, current.raw_offset, current.raw_extent);
        }
        for (std::size_t prior = 0U; prior < i; ++prior) {
            const auto& other = pe.sections[prior];
            const auto end = static_cast<std::uint64_t>(current.va) + current.virtual_extent;
            const auto other_end = static_cast<std::uint64_t>(other.va) + other.virtual_extent;
            require(current.virtual_extent == 0U || other.virtual_extent == 0U || end <= other.va ||
                        other_end <= current.va,
                    Predicate::Pe);
            const auto raw_end = static_cast<std::uint64_t>(current.raw_offset) + current.raw_extent;
            const auto other_raw_end = static_cast<std::uint64_t>(other.raw_offset) + other.raw_extent;
            require(current.raw_extent == 0U || other.raw_extent == 0U || raw_end <= other.raw_offset ||
                        other_raw_end <= current.raw_offset,
                    Predicate::Pe);
        }
    }
    const auto export_rva = pe_u(bytes, optional + 112U, 4U);
    const auto export_extent = pe_u(bytes, optional + 116U, 4U);
    require(export_rva != 0U && export_extent >= 40U, Predicate::Pe);
    const auto row = pe.at(export_rva, export_extent);
    const auto base = pe_u(bytes, row + 16U, 4U);
    const auto functions = pe_u(bytes, row + 20U, 4U);
    const auto names = pe_u(bytes, row + 24U, 4U);
    require(functions > 0U && functions <= 65536U && names > 0U && names <= 65536U, Predicate::Pe);
    const auto eat = pe.at(pe_u(bytes, row + 28U, 4U), 4U * functions);
    const auto table = pe.at(pe_u(bytes, row + 32U, 4U), 4U * names);
    const auto ordinals = pe.at(pe_u(bytes, row + 36U, 4U), 2U * names);
    std::uint32_t selected = 0U, matches = 0U;
    for (std::uint32_t i = 0U; i < names; ++i) {
        const auto index = pe_u(bytes, ordinals + 2U * i, 2U);
        require(index < functions, Predicate::Pe);
        if (!pe.target_name(pe_u(bytes, table + 4U * i, 4U)))
            continue;
        require(index <= std::numeric_limits<std::uint32_t>::max() - base && base + index == 148U, Predicate::Pe);
        selected = pe_u(bytes, eat + 4U * index, 4U);
        ++matches;
    }
    require(matches == 1U && selected != 0U && (selected < export_rva || selected - export_rva >= export_extent),
            Predicate::Pe);
    (void)pe.at(selected, 1U, true);
    return {selected, pe.image_extent};
}

bool ordinal_equal(std::wstring_view a, std::wstring_view b) noexcept {
    if (a.size() > 32767U || b.size() > 32767U)
        return false;
    return CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), TRUE) ==
           CSTR_EQUAL;
}
bool fixed_host() {
    USHORT process{}, native{};
    std::array<wchar_t, 260U> system{};
    const auto extent = GetSystemDirectoryW(system.data(), static_cast<UINT>(system.size()));
    return IsWow64Process2(GetCurrentProcess(), &process, &native) != FALSE && process == IMAGE_FILE_MACHINE_UNKNOWN &&
           native == IMAGE_FILE_MACHINE_AMD64 && extent > 0U && extent < system.size() &&
           ordinal_equal(std::wstring_view(system.data(), extent), kParents.back()) &&
           GetDriveTypeW(kParents.front()) == DRIVE_FIXED;
}
struct Stamp {
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
};
bool same_id(const Stamp& a, const Stamp& b) noexcept {
    return a.id.VolumeSerialNumber == b.id.VolumeSerialNumber &&
           std::ranges::equal(a.id.FileId.Identifier, b.id.FileId.Identifier);
}
bool same_stamp(const Stamp& a, const Stamp& b) noexcept {
    return same_id(a, b) && a.basic.CreationTime.QuadPart == b.basic.CreationTime.QuadPart &&
           a.basic.LastWriteTime.QuadPart == b.basic.LastWriteTime.QuadPart &&
           a.basic.ChangeTime.QuadPart == b.basic.ChangeTime.QuadPart &&
           a.basic.FileAttributes == b.basic.FileAttributes &&
           a.standard.EndOfFile.QuadPart == b.standard.EndOfFile.QuadPart &&
           a.standard.NumberOfLinks == b.standard.NumberOfLinks && a.standard.Directory == b.standard.Directory &&
           a.standard.DeletePending == b.standard.DeletePending;
}
Stamp stamp(HANDLE handle, bool directory, std::size_t extent) {
    Stamp result;
    constexpr DWORD denied = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_OFFLINE |
                             FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS |
                             FILE_ATTRIBUTE_VIRTUAL;
    require(handle != INVALID_HANDLE_VALUE && GetFileType(handle) == FILE_TYPE_DISK &&
                GetFileInformationByHandleEx(handle, FileIdInfo, &result.id, static_cast<DWORD>(sizeof(result.id))) !=
                    FALSE &&
                GetFileInformationByHandleEx(handle, FileBasicInfo, &result.basic,
                                             static_cast<DWORD>(sizeof(result.basic))) != FALSE &&
                GetFileInformationByHandleEx(handle, FileStandardInfo, &result.standard,
                                             static_cast<DWORD>(sizeof(result.standard))) != FALSE,
            Predicate::Identity);
    require(result.id.VolumeSerialNumber != 0U &&
                std::ranges::any_of(result.id.FileId.Identifier, [](Byte value) { return value != 0U; }) &&
                (result.basic.FileAttributes & denied) == 0U &&
                ((result.basic.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) == directory &&
                (result.standard.Directory != FALSE) == directory && result.standard.DeletePending == FALSE &&
                result.standard.NumberOfLinks != 0U,
            Predicate::Identity);
    if (!directory) {
        LARGE_INTEGER size{};
        require(extent > 0U && extent <= kRoleCap && result.standard.EndOfFile.QuadPart >= 0 &&
                    static_cast<std::uint64_t>(result.standard.EndOfFile.QuadPart) == extent &&
                    GetFileSizeEx(handle, &size) != FALSE && size.QuadPart == result.standard.EndOfFile.QuadPart,
                Predicate::Extent);
    }
    return result;
}
void close_handle(HANDLE& handle) noexcept {
    if (handle == INVALID_HANDLE_VALUE)
        return;
    if (CloseHandle(handle) == FALSE)
        unknown_retirement(Predicate::CloseHandle);
    handle = INVALID_HANDLE_VALUE;
}
HANDLE open_fixed(const wchar_t* path, bool directory, bool body) {
    const DWORD access = body ? GENERIC_READ : FILE_READ_ATTRIBUTES;
    const DWORD flags = FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0U);
    const auto handle = CreateFileW(path, access, FILE_SHARE_READ, nullptr, OPEN_EXISTING, flags, nullptr);
    require(handle != INVALID_HANDLE_VALUE, directory ? Predicate::Directory : Predicate::File);
    return handle;
}
bool canonical_held_path(HANDLE handle, const wchar_t* expected) noexcept {
    std::array<wchar_t, 512U> name{};
    const auto n = GetFinalPathNameByHandleW(handle, name.data(), static_cast<DWORD>(name.size()),
                                             FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    return n >= 4U && n < name.size() && std::wstring_view(name.data(), 4U) == L"\\\\?\\" &&
           ordinal_equal(std::wstring_view(name.data() + 4U, n - 4U), expected);
}
struct Held {
    const wchar_t* path{};
    bool directory{};
    std::size_t extent{};
    HANDLE handle{INVALID_HANDLE_VALUE};
    Stamp admitted{};
};
void admit(Held& held, const wchar_t* path, bool directory, std::size_t extent) {
    held.path = path;
    held.directory = directory;
    held.extent = extent;
    held.handle = open_fixed(path, directory, !directory);
    require(canonical_held_path(held.handle, path), Predicate::Identity);
    held.admitted = stamp(held.handle, directory, extent);
}
void repeat(const Held& held) {
    require(canonical_held_path(held.handle, held.path) &&
                same_stamp(held.admitted, stamp(held.handle, held.directory, held.extent)),
            Predicate::Identity);
    // This is a fixed same-name metadata re-observation, never a body reopen.
    HANDLE other = open_fixed(held.path, held.directory, false);
    bool accepted = false;
    try {
        accepted = canonical_held_path(other, held.path) &&
                   same_stamp(held.admitted, stamp(other, held.directory, held.extent));
    } catch (...) {
        close_handle(other);
        throw;
    }
    close_handle(other);
    require(accepted, Predicate::Identity);
}
Bytes read_held(const Held& held) {
    require(!held.directory && held.extent > 0U && held.extent <= kRoleCap, Predicate::Extent);
    repeat(held);
    LARGE_INTEGER start{};
    LARGE_INTEGER actual{};
    require(SetFilePointerEx(held.handle, start, &actual, FILE_BEGIN) != FALSE && actual.QuadPart == 0,
            Predicate::Read);
    Bytes bytes(held.extent);
    std::size_t offset = 0U;
    while (offset < bytes.size()) {
        const auto count = static_cast<DWORD>(std::min<std::size_t>(65536U, bytes.size() - offset));
        DWORD seen = 0U;
        require(ReadFile(held.handle, bytes.data() + offset, count, &seen, nullptr) != FALSE && seen == count,
                Predicate::Read);
        offset += count;
    }
    Byte probe = 0xa5U;
    DWORD seen = 1U;
    require(ReadFile(held.handle, &probe, 1U, &seen, nullptr) != FALSE && seen == 0U && probe == 0xa5U,
            Predicate::Read);
    repeat(held);
    return bytes;
}
struct Session {
    std::array<Held, kParents.size()> parents{};
    std::array<Held, kRoles.size()> files{};
    HMODULE module{};
    void hold() {
        require(fixed_host(), Predicate::Host);
        for (std::size_t i = 0U; i < parents.size(); ++i)
            admit(parents[i], kParents[i], true, 0U);
        for (std::size_t i = 0U; i < files.size(); ++i)
            admit(files[i], kRoles[i].path, false, kRoles[i].extent);
        continuity();
    }
    void continuity() const {
        require(fixed_host(), Predicate::Host);
        std::array<const Held*, kParents.size() + kRoles.size()> all{};
        for (std::size_t i = 0U; i < parents.size(); ++i)
            all[i] = &parents[i];
        for (std::size_t i = 0U; i < files.size(); ++i)
            all[parents.size() + i] = &files[i];
        for (std::size_t i = 0U; i < all.size(); ++i) {
            repeat(*all[i]);
            require(all[i]->admitted.id.VolumeSerialNumber == parents.front().admitted.id.VolumeSerialNumber,
                    Predicate::Identity);
            for (std::size_t prior = 0U; prior < i; ++prior)
                require(!same_id(all[i]->admitted, all[prior]->admitted), Predicate::Identity);
        }
    }
    Export hashes() const {
        continuity();
        Export result{};
        for (std::size_t i = 0U; i < files.size(); ++i) {
            const auto bytes = read_held(files[i]);
            require(bytes.size() == kRoles[i].extent && equal_digest(sha256(bytes), kRoles[i].sha256),
                    Predicate::Digest);
            if (i == kWinTrust)
                result = direct_export(bytes);
        }
        continuity();
        return result;
    }
    void close() noexcept {
        if (module != nullptr) {
            if (FreeLibrary(module) == FALSE)
                unknown_retirement(Predicate::CloseModule);
            module = nullptr;
        }
        for (std::size_t i = files.size(); i > 0U; --i)
            close_handle(files[i - 1U].handle);
        for (std::size_t i = parents.size(); i > 0U; --i)
            close_handle(parents[i - 1U].handle);
    }
};
void module_observation(HMODULE module, const Held& held) {
    require(module != nullptr, Predicate::Module);
    std::array<wchar_t, 512U> name{};
    const auto n = GetModuleFileNameW(module, name.data(), static_cast<DWORD>(name.size()));
    require(n > 0U && n < name.size() && ordinal_equal(std::wstring_view(name.data(), n), held.path),
            Predicate::Module);
    repeat(held);
}
bool optional_module(const Session& session, std::size_t index) {
    const auto module = GetModuleHandleW(kRoles[index].name);
    if (module == nullptr) {
        require(GetLastError() == ERROR_MOD_NOT_FOUND, Predicate::Module);
        return false;
    }
    module_observation(module, session.files[index]);
    return true;
}
void support_modules(const Session& session) {
    require(optional_module(session, kKernel32) && optional_module(session, kBcrypt), Predicate::Module);
    (void)optional_module(session, kCrypt32);
    (void)optional_module(session, kCabinet);
}
bool executable_protection(DWORD protection) noexcept {
    // No guard, write-combine or other modifier accepted for this fixed entry.
    return protection == PAGE_EXECUTE || protection == PAGE_EXECUTE_READ;
}
bool direct_address_matches(std::uintptr_t base, std::uintptr_t observed, const Export& pe) noexcept {
    return base != 0U && pe.rva != 0U && pe.rva < pe.image_extent &&
           pe.rva <= std::numeric_limits<std::uintptr_t>::max() - base && observed == base + pe.rva;
}
bool region_identity(std::uintptr_t base, std::uintptr_t observed, const MEMORY_BASIC_INFORMATION& memory) noexcept {
    const auto region = reinterpret_cast<std::uintptr_t>(memory.BaseAddress);
    return reinterpret_cast<std::uintptr_t>(memory.AllocationBase) == base && memory.State == MEM_COMMIT &&
           memory.Type == MEM_IMAGE && executable_protection(memory.Protect) && observed >= region &&
           observed - region < memory.RegionSize;
}
bool address_identity(HMODULE module, FARPROC address, const Export& pe) noexcept {
    if (module == nullptr || address == nullptr)
        return false;
    const auto base = reinterpret_cast<std::uintptr_t>(module);
    const auto observed = std::bit_cast<std::uintptr_t>(address);
    if (!direct_address_matches(base, observed, pe))
        return false;
    MEMORY_BASIC_INFORMATION memory{};
    return VirtualQuery(reinterpret_cast<const void*>(observed), &memory, sizeof(memory)) == sizeof(memory) &&
           region_identity(base, observed, memory);
}

void put(Bytes& bytes, std::size_t offset, std::size_t extent, std::uint32_t value) {
    pe_extent(bytes, offset, extent);
    require(extent == 2U || extent == 4U, Predicate::Neutral);
    for (std::size_t i = 0U; i < extent; ++i)
        bytes[offset + i] = static_cast<Byte>(value >> static_cast<unsigned int>(8U * i));
}
Bytes neutral_pe_fixture() {
    Bytes bytes(2048U, 0U);
    constexpr std::size_t nt = 0x80U, optional = nt + 24U, section = optional + 240U, dir = 0x200U;
    put(bytes, 0U, 2U, 0x5a4dU);
    put(bytes, 0x3cU, 4U, static_cast<std::uint32_t>(nt));
    put(bytes, nt, 4U, 0x4550U);
    put(bytes, nt + 4U, 2U, IMAGE_FILE_MACHINE_AMD64);
    put(bytes, nt + 6U, 2U, 1U);
    put(bytes, nt + 20U, 2U, 240U);
    put(bytes, nt + 22U, 2U, IMAGE_FILE_DLL);
    put(bytes, optional, 2U, 0x20bU);
    put(bytes, optional + 56U, 4U, 0x2000U);
    put(bytes, optional + 60U, 4U, 0x200U);
    put(bytes, optional + 108U, 4U, 16U);
    put(bytes, optional + 112U, 4U, 0x1000U);
    put(bytes, optional + 116U, 4U, 0x100U);
    put(bytes, section + 8U, 4U, 0x600U);
    put(bytes, section + 12U, 4U, 0x1000U);
    put(bytes, section + 16U, 4U, 0x600U);
    put(bytes, section + 20U, 4U, 0x200U);
    put(bytes, section + 36U, 4U, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ);
    put(bytes, dir + 16U, 4U, 148U);
    put(bytes, dir + 20U, 4U, 1U);
    put(bytes, dir + 24U, 4U, 1U);
    put(bytes, dir + 28U, 4U, 0x1040U);
    put(bytes, dir + 32U, 4U, 0x1044U);
    put(bytes, dir + 36U, 4U, 0x104cU);
    put(bytes, 0x240U, 4U, 0x1200U);
    put(bytes, 0x244U, 4U, 0x1050U);
    put(bytes, 0x24cU, 2U, 0U);
    constexpr std::string_view name = "WinVerifyTrust";
    for (std::size_t i = 0U; i < name.size(); ++i)
        bytes[0x250U + i] = static_cast<Byte>(name[i]);
    return bytes;
}
unsigned int first_verify_predicate(LONG status, bool opaque_state_present, bool verified_index_zero,
                                    bool inputs_same) noexcept {
    if (status != 0)
        return static_cast<unsigned int>(Predicate::VerifyStatus);
    if (!opaque_state_present)
        return static_cast<unsigned int>(Predicate::VerifyState);
    if (!verified_index_zero)
        return static_cast<unsigned int>(Predicate::VerifyIndex);
    if (!inputs_same)
        return static_cast<unsigned int>(Predicate::VerifyInputs);
    return 0U;
}
constexpr bool known_close_success(LONG status) noexcept {
    return status == 0;
}

void neutral_controls() {
    require(reinterpret_cast<std::uintptr_t>(BCRYPT_SHA256_ALG_HANDLE) == 0x41U, Predicate::Neutral);
    const auto fixture = neutral_pe_fixture();
    require(same_export(direct_export(fixture), {0x1200U, 0x2000U}), Predicate::Neutral);
    constexpr std::size_t nt = 0x80U, optional = nt + 24U, section = optional + 240U, dir = 0x200U;
    struct Edit {
        std::size_t at{}, extent{};
        std::uint32_t value{};
    };
    constexpr std::array<Edit, 10U> invalid{{
        {nt + 4U, 2U, IMAGE_FILE_MACHINE_I386},
        {optional, 2U, 0x10bU},
        {0x240U, 4U, 0x1050U},
        {0x240U, 4U, 0x1600U},
        {section + 16U, 4U, 0x100U},
        {0x244U, 4U, 0x1051U},
        {dir + 16U, 4U, 149U},
        {section + 36U, 4U, IMAGE_SCN_MEM_READ},
        {dir + 28U, 4U, UINT32_MAX},
        {0x24cU, 2U, 1U},
    }};
    const auto reject = [](const Bytes& bytes) {
        try {
            (void)direct_export(bytes);
        } catch (const Refusal& error) {
            require(error.why == Predicate::Pe, Predicate::Neutral);
            return;
        }
        throw Refusal{Predicate::Neutral};
    };
    for (const auto& edit : invalid) {
        auto wrong = fixture;
        put(wrong, edit.at, edit.extent, edit.value);
        reject(wrong);
    }
    auto duplicate = fixture;
    put(duplicate, dir + 24U, 4U, 2U);
    put(duplicate, 0x248U, 4U, 0x1050U);
    put(duplicate, 0x24eU, 2U, 0U);
    reject(duplicate);
    constexpr std::uintptr_t base = 0x100000U, entry = base + 0x1200U;
    const auto exact = direct_export(fixture);
    require(direct_address_matches(base, entry, exact) && !direct_address_matches(base, entry + 1U, exact) &&
                !direct_address_matches(base + 1U, entry, exact) &&
                !direct_address_matches(base, base, {0U, 0x2000U}) &&
                !direct_address_matches(base, entry, {0x1200U, 0x1200U}) &&
                !direct_address_matches(std::numeric_limits<std::uintptr_t>::max(), 0U, exact) &&
                !direct_address_matches(0U, 0x1200U, exact),
            Predicate::Neutral);
    MEMORY_BASIC_INFORMATION mapped{};
    mapped.AllocationBase = reinterpret_cast<void*>(base);
    mapped.BaseAddress = reinterpret_cast<void*>(base + 0x1000U);
    mapped.RegionSize = 0x600U;
    mapped.State = MEM_COMMIT;
    mapped.Type = MEM_IMAGE;
    mapped.Protect = PAGE_EXECUTE_READ;
    require(region_identity(base, entry, mapped) && !region_identity(base + 1U, entry, mapped) &&
                !region_identity(base, base + 0xfffU, mapped) && !region_identity(base, base + 0x1600U, mapped),
            Predicate::Neutral);
    mapped.Protect = PAGE_READONLY;
    require(!region_identity(base, entry, mapped), Predicate::Neutral);
    mapped.Protect = PAGE_EXECUTE_READ | PAGE_GUARD;
    require(!region_identity(base, entry, mapped), Predicate::Neutral);
    mapped.Protect = PAGE_EXECUTE_READ;
    mapped.Type = MEM_PRIVATE;
    require(!region_identity(base, entry, mapped), Predicate::Neutral);
    mapped.Type = MEM_IMAGE;
    mapped.State = MEM_RESERVE;
    require(!region_identity(base, entry, mapped), Predicate::Neutral);
    require(first_verify_predicate(0, true, true, true) == 0U &&
                first_verify_predicate(1, false, false, false) == static_cast<unsigned int>(Predicate::VerifyStatus) &&
                first_verify_predicate(-1, true, true, true) == static_cast<unsigned int>(Predicate::VerifyStatus) &&
                first_verify_predicate(0, false, false, false) == static_cast<unsigned int>(Predicate::VerifyState) &&
                first_verify_predicate(0, true, false, false) == static_cast<unsigned int>(Predicate::VerifyIndex) &&
                first_verify_predicate(0, true, true, false) == static_cast<unsigned int>(Predicate::VerifyInputs) &&
                known_close_success(0) && !known_close_success(1) && !known_close_success(-1),
            Predicate::Neutral);
    for (const auto& role : kRoles) {
        require(role.extent > 0U && role.extent <= kRoleCap && role.sha256.size() == 64U &&
                    std::ranges::all_of(role.sha256, [](char c) { return nibble(c) >= 0; }),
                Predicate::Neutral);
    }
}
bool same_guid(const GUID& a, const GUID& b) noexcept {
    return a.Data1 == b.Data1 && a.Data2 == b.Data2 && a.Data3 == b.Data3 && std::ranges::equal(a.Data4, b.Data4);
}
bool fixed_verify_inputs(const Session& session, const GUID& action, const WINTRUST_FILE_INFO& file,
                         const WINTRUST_SIGNATURE_SETTINGS& settings, const WINTRUST_DATA& data) noexcept {
    return same_guid(action, kAction) && file.cbStruct == sizeof(file) && file.pcwszFilePath == kRoles[kCabinet].path &&
           file.hFile == session.files[kCabinet].handle && file.pgKnownSubject == nullptr &&
           settings.cbStruct == sizeof(settings) && settings.dwIndex == 0U && settings.dwFlags == WSS_VERIFY_SPECIFIC &&
           settings.pCryptoPolicy == nullptr && data.cbStruct == sizeof(data) && data.pPolicyCallbackData == nullptr &&
           data.pSIPClientData == nullptr && data.dwUIChoice == WTD_UI_NONE &&
           data.fdwRevocationChecks == WTD_REVOKE_WHOLECHAIN && data.dwUnionChoice == WTD_CHOICE_FILE &&
           data.pFile == &file && data.dwStateAction == WTD_STATEACTION_VERIFY && data.dwProvFlags == kFlags &&
           data.dwUIContext == 0U && data.pwszURLReference == nullptr && data.pSignatureSettings == &settings;
}
struct Observation {
    LONG verify_status = std::numeric_limits<LONG>::min();
    LONG close_status = std::numeric_limits<LONG>::min();
    unsigned int first{};
    bool verify_called{}, close_called{}, state_present{}, index_zero{}, roles_repeat{}, retired{};
    void fail(Predicate why) noexcept {
        if (first == 0U)
            first = static_cast<unsigned int>(why);
    }
};
void observe(Session& session, Observation& result) {
    session.hold();
    support_modules(session);
    require(GetModuleHandleW(kRoles[kWinTrust].name) == nullptr && GetLastError() == ERROR_MOD_NOT_FOUND,
            Predicate::Module);
    sha_known_answers();
    const auto pe = session.hashes();
    session.module = LoadLibraryExW(kRoles[kWinTrust].path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    require(session.module != nullptr, Predicate::Module);
    module_observation(session.module, session.files[kWinTrust]);
    support_modules(session);
    const auto address = GetProcAddress(session.module, "WinVerifyTrust");
    require(address_identity(session.module, address, pe), Predicate::Address);
    const auto function = std::bit_cast<decltype(&WinVerifyTrust)>(address);
    session.continuity();
    // Give the same held target a known initial file position. This witness
    // never reopens its body by path; provider internal operations remain unassessed.
    LARGE_INTEGER zero{}, observed{};
    require(SetFilePointerEx(session.files[kCabinet].handle, zero, &observed, FILE_BEGIN) != FALSE &&
                observed.QuadPart == 0,
            Predicate::Read);
    GUID action = kAction;
    WINTRUST_FILE_INFO file{};
    file.cbStruct = static_cast<DWORD>(sizeof(file));
    file.pcwszFilePath = kRoles[kCabinet].path;
    file.hFile = session.files[kCabinet].handle;
    WINTRUST_SIGNATURE_SETTINGS settings{};
    settings.cbStruct = static_cast<DWORD>(sizeof(settings));
    settings.dwIndex = 0U;
    settings.dwFlags = WSS_VERIFY_SPECIFIC;
    settings.dwVerifiedSigIndex = std::numeric_limits<DWORD>::max();
    WINTRUST_DATA data{};
    data.cbStruct = static_cast<DWORD>(sizeof(data));
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_WHOLECHAIN;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &file;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = kFlags;
    data.pSignatureSettings = &settings;
    const auto hwnd = reinterpret_cast<HWND>(INVALID_HANDLE_VALUE);
    require(fixed_verify_inputs(session, action, file, settings, data) && data.hWVTStateData == nullptr &&
                settings.dwVerifiedSigIndex == std::numeric_limits<DWORD>::max(),
            Predicate::VerifyInputs);

    // From here no ordinary exit can bypass the sole mandatory CLOSE for
    // this known synchronous VERIFY return. Unknown native execution is
    // terminal in the enclosing direct-process custody, never retried.
    result.verify_called = true;
    result.verify_status = function(hwnd, &action, &data);
    result.state_present = data.hWVTStateData != nullptr;
    result.index_zero = settings.dwVerifiedSigIndex == 0U;
    result.first = first_verify_predicate(result.verify_status, result.state_present, result.index_zero,
                                          fixed_verify_inputs(session, action, file, settings, data));
    try {
        session.continuity();
        module_observation(session.module, session.files[kWinTrust]);
        support_modules(session);
        require(address_identity(session.module, address, pe), Predicate::Address);
    } catch (const Refusal& error) {
        result.fail(error.why);
    } catch (...) {
        result.fail(Predicate::Unexpected);
    }
    // Preserve the exact opaque state / action and owner buffers; change
    // only the documented state action. One call even for a refusal or
    // null state. No provider-state dereference or alternate signature.
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    result.close_called = true;
    result.close_status = function(hwnd, &action, &data);
    if (!known_close_success(result.close_status)) {
        std::fprintf(stderr,
                     "FLITZ_WINTRUST_CABINET HOLD first=%u verify_status=%ld state_present=%u "
                     "verified_index_zero=%u close_called=1\n",
                     result.first, result.verify_status, static_cast<unsigned int>(result.state_present),
                     static_cast<unsigned int>(result.index_zero));
        unknown_retirement(Predicate::CloseState, result.close_status);
    }
    // Known synchronous CLOSE. No assertion that the provider set state
    // to null, and no retry even when the previous VERIFY refused.
    try {
        session.continuity();
        module_observation(session.module, session.files[kWinTrust]);
        support_modules(session);
        require(address_identity(session.module, address, pe) && same_export(session.hashes(), pe), Predicate::Address);
        result.roles_repeat = true;
    } catch (const Refusal& error) {
        result.fail(error.why);
    } catch (...) {
        result.fail(Predicate::Unexpected);
    }
}
}  // namespace

int main(int argc, char**) {
    Session session;
    Observation result;
    try {
        require(argc == 1, Predicate::Arguments);
        neutral_controls();
        observe(session, result);
    } catch (const Refusal& error) {
        result.fail(error.why);
    } catch (...) {
        result.fail(Predicate::Unexpected);
    }
    // Defensive terminal condition if unexpected C++ transfer escaped
    // between an initiated verify and the mandatory known close return.
    if (result.verify_called && (!result.close_called || !known_close_success(result.close_status)))
        unknown_retirement(Predicate::CloseState, result.close_status);
    session.close();
    result.retired = true;
    const bool success = result.first == 0U && result.verify_called && result.close_called &&
                         result.verify_status == 0 && result.close_status == 0 && result.state_present &&
                         result.index_zero && result.roles_repeat && result.retired;
    std::printf("FLITZ_WINTRUST_CABINET %s predicate=%u verify_called=%u verify_status=%ld "
                "state_present=%u verified_index_zero=%u close_called=%u close_status=%ld roles_repeat=%u retired=%u "
                "fixed_flags=12416 signer=NO cabinet_api=NO complete_loader=UNASSESSED network_trace=UNASSESSED "
                "rights=UNASSESSED shipping=NO\n",
                success ? "OBSERVED_CACHE_ONLY_CABINET_STATUS_ONLY" : "HOLD", result.first,
                static_cast<unsigned int>(result.verify_called), result.verify_status,
                static_cast<unsigned int>(result.state_present), static_cast<unsigned int>(result.index_zero),
                static_cast<unsigned int>(result.close_called), result.close_status,
                static_cast<unsigned int>(result.roles_repeat), static_cast<unsigned int>(result.retired));
    return success ? 0 : 78;
}

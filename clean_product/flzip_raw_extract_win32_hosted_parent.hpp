#pragma once

// Developer-only admission of one externally prepared isolated NTFS fixture.
// This is not a general filesystem open API or a retail extraction route.
// The independently authenticated hosted outer actor must bind each exact
// path and full identity, prepare the private ACL, and validate every
// ancestor as ordinary and non-reparse before constructing this request.
#include "flzip_raw_extract_win32_transport.hpp"

#include <aclapi.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>

namespace flitzzip::clean_raw_v1_extract::native_tree::win32::fixture {
inline constexpr std::size_t path_cap = 240U;
inline constexpr std::size_t sd_cap = 4096U;
inline constexpr std::size_t token_cap = 4096U;
inline constexpr std::size_t admission_primitive_cap = 320U;
inline constexpr std::string_view stage_leaf = "stage-fixed";
inline constexpr std::string_view final_leaf = "restored";
inline constexpr std::array<std::string_view, 6U> case_leaves{"flitz-extract-case-01", "flitz-extract-case-02",
                                                              "flitz-extract-case-03", "flitz-extract-case-04",
                                                              "flitz-extract-case-05", "flitz-extract-case-06"};

struct Request {
    std::string_view path;
    Identity expected;
    Identity sentinel;
    unsigned ordinal{};
    bool independently_bound{};
    bool ordinary_ancestor_chain{};
};
struct Path {
    std::array<wchar_t, path_cap + 5U> native{};
    std::array<wchar_t, path_cap + 5U> canonical{};
    std::array<wchar_t, 4U> drive{};
    std::size_t chars{};
};

// No UNC, device paths, alternate streams, relative/traversal, DOS reserved
// names, trailing dot, non-ASCII, or ambiguous separators. This lexical
// check is additional to the external actor and held object evidence.
[[nodiscard]] inline bool host_part(std::string_view s) noexcept {
    if (s.empty() || s.size() > raw::max_segment || s.back() == '.')
        return false;
    if (ascii_alnum(s.front())) {
        Name name{};
        return make_name(s, name);
    }
    // A hosted runner's already qualified outer scratch ancestor may be
    // named _temp. No leading dots, spaces, device names or alternate paths.
    if (s.front() != '_' && s.front() != '-')
        return false;
    for (char c : s)
        if (!ascii_alnum(c) && c != '_' && c != '-' && c != '.')
            return false;
    return true;
}
[[nodiscard]] inline bool path_for_case(const Request& r, Path& out) noexcept {
    const auto s = r.path;
    if (!r.independently_bound || !r.ordinary_ancestor_chain || !valid_identity(r.expected) || r.ordinal == 0U ||
        r.ordinal > case_leaves.size() || s.size() < 4U || s.size() > path_cap || s[0] < 'A' || s[0] > 'Z' ||
        s[1] != ':' || s[2] != '\\')
        return false;
    const bool sentinel_required = r.ordinal == 4U || r.ordinal == 5U;
    if (sentinel_required
            ? (!valid_identity(r.sentinel) || r.sentinel.volume != r.expected.volume || r.sentinel == r.expected)
            : r.sentinel != Identity{})
        return false;
    std::size_t start = 3U, parts = 0U;
    while (start < s.size()) {
        const auto slash = s.find('\\', start);
        const auto end = slash == std::string_view::npos ? s.size() : slash;
        const auto part = s.substr(start, end - start);
        if (!host_part(part) || ++parts > 12U)
            return false;
        if (end == s.size()) {
            if (parts < 2U || part != case_leaves[r.ordinal - 1U])
                return false;
            break;
        }
        start = end + 1U;
        if (start == s.size())
            return false;
    }
    out = {};
    out.native[0] = L'\\';
    out.native[1] = L'?';
    out.native[2] = L'?';
    out.native[3] = L'\\';
    out.canonical[0] = L'\\';
    out.canonical[1] = L'\\';
    out.canonical[2] = L'?';
    out.canonical[3] = L'\\';
    for (std::size_t i = 0U; i < s.size(); ++i) {
        const auto c = static_cast<wchar_t>(static_cast<unsigned char>(s[i]));
        out.native[i + 4U] = c;
        out.canonical[i + 4U] = c;
    }
    out.drive = {static_cast<wchar_t>(s[0]), L':', L'\\', L'\0'};
    out.chars = s.size() + 4U;
    return true;
}

[[nodiscard]] inline bool contains(const void* base, std::size_t size, const void* p, std::size_t extent) noexcept {
    if (base == nullptr || p == nullptr)
        return false;
    const auto b = reinterpret_cast<std::uintptr_t>(base);
    const auto v = reinterpret_cast<std::uintptr_t>(p);
    return v >= b && v - b <= size && extent <= size - static_cast<std::size_t>(v - b);
}

[[nodiscard]] inline std::size_t bounded_sid(const void* base, std::size_t size, PSID sid) noexcept {
    constexpr auto prefix = offsetof(SID, SubAuthority);
    if (!contains(base, size, sid, prefix) || reinterpret_cast<std::uintptr_t>(sid) % alignof(DWORD) != 0U)
        return 0U;
    const auto* h = static_cast<const std::byte*>(sid);
    const auto revision = std::to_integer<unsigned>(h[0]);
    const auto count = std::to_integer<unsigned>(h[1]);
    if (revision != SID_REVISION || count > SID_MAX_SUB_AUTHORITIES)
        return 0U;
    const auto bytes = prefix + static_cast<std::size_t>(count) * sizeof(DWORD);
    return contains(base, size, sid, bytes) ? bytes : 0U;
}

class ParentOwner {
  public:
    ParentOwner() = default;
    ParentOwner(const ParentOwner&) = delete;
    ParentOwner& operator=(const ParentOwner&) = delete;
    // No OS cleanup in a destructor. Unknown direct ownership is sticky.
    [[nodiscard]] bool poisoned() const noexcept {
        return poisoned_;
    }
    [[nodiscard]] bool admitted() const noexcept {
        return admitted_ && !poisoned_;
    }
    [[nodiscard]] std::size_t calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t known_closes() const noexcept {
        return closes_;
    }
    [[nodiscard]] Handle borrowed() const noexcept {
        return opaque_handle(parent_);
    }
    [[nodiscard]] const Identity& identity() const noexcept {
        return identity_;
    }
    [[nodiscard]] bool all_retired() const noexcept {
        return attempted_ && !admitted_ && !poisoned_ && parent_ == nullptr && sentinel_handle_ == nullptr &&
               token_ == nullptr && unexpected_thread_token_ == nullptr && descriptor_ == nullptr;
    }

    [[nodiscard]] bool acquire(const Request& request) noexcept {
        if (attempted_ || !path_for_case(request, path_))
            return hold();
        attempted_ = true;
        identity_ = request.expected;
        sentinel_ = request.sentinel;
        ordinal_ = request.ordinal;
        if (!charge() || GetDriveTypeW(path_.drive.data()) != DRIVE_FIXED ||
            !open(parent_, nullptr, path_.native.data(), path_.chars,
                  FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY | FILE_READ_ATTRIBUTES |
                      READ_CONTROL | SYNCHRONIZE) ||
            !directory_exact() || !name_exact() || !local_ntfs() || !owner_acl_exact() || !directory_exact() ||
            !name_exact() || !local_ntfs())
            return hold();
        admitted_ = true;
        return true;
    }

    [[nodiscard]] bool listing(Listing& out) noexcept {
        if (!admitted())
            return hold();
        directory_records::BatchState state{};
        for (std::size_t batch = 0U; batch < max_directory_batches; ++batch) {
            directory_.fill(std::byte{});
            const auto cls = batch == 0U ? FileIdExtdDirectoryRestartInfo : FileIdExtdDirectoryInfo;
            if (!charge())
                return hold();
            if (GetFileInformationByHandleEx(parent_, cls, directory_.data(), static_cast<DWORD>(directory_.size())) ==
                FALSE) {
                if (!charge() || GetLastError() != ERROR_NO_MORE_FILES || !directory_exact())
                    return hold();
                out = state.listing;
                return true;
            }
            if (!directory_records::parse_batch(directory_, native_layout, identity_.volume, state))
                return hold();
        }
        return hold();
    }

    [[nodiscard]] bool sentinel_exact() noexcept {
        if (!admitted() || (ordinal_ != 4U && ordinal_ != 5U) || sentinel_handle_ != nullptr ||
            !valid_identity(sentinel_))
            return hold();
        const auto leaf = ordinal_ == 4U ? final_leaf : stage_leaf;
        std::array<wchar_t, raw::max_segment + 1U> wide{};
        for (std::size_t i = 0U; i < leaf.size(); ++i)
            wide[i] = static_cast<wchar_t>(static_cast<unsigned char>(leaf[i]));
        if (!open(sentinel_handle_, parent_, wide.data(), leaf.size(), GENERIC_READ | SYNCHRONIZE) ||
            !sentinel_metadata())
            return hold();
        for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
            LARGE_INTEGER zero{}, actual{};
            std::array<std::byte, 2U> data{};
            std::byte tail{};
            DWORD observed = 0U, trailing = 0U;
            if (!charge() || SetFilePointerEx(sentinel_handle_, zero, &actual, FILE_BEGIN) == FALSE ||
                actual.QuadPart != 0 || !charge() ||
                ReadFile(sentinel_handle_, data.data(), static_cast<DWORD>(data.size()), &observed, nullptr) == FALSE ||
                observed != data.size() || data[0] != std::byte{0x5a} || data[1] != std::byte{0xa5} || !charge() ||
                ReadFile(sentinel_handle_, &tail, 1U, &trailing, nullptr) == FALSE || trailing != 0U ||
                !sentinel_metadata())
                return hold();
        }
        return close_known(sentinel_handle_);
    }

    [[nodiscard]] bool retire() noexcept {
        if (!admitted() || sentinel_handle_ != nullptr || token_ != nullptr || unexpected_thread_token_ != nullptr ||
            descriptor_ != nullptr || !directory_exact() || !name_exact() || !local_ntfs() || !owner_acl_exact() ||
            !directory_exact())
            return hold();
        if (!close_known(parent_))
            return hold();
        admitted_ = false;
        return true;
    }

  private:
    Path path_{};
    Identity identity_{};
    Identity sentinel_{};
    unsigned ordinal_{};
    HANDLE parent_{};
    HANDLE sentinel_handle_{};
    HANDLE token_{};
    HANDLE unexpected_thread_token_{};
    PSECURITY_DESCRIPTOR descriptor_{};
    alignas(TOKEN_USER) std::array<std::byte, token_cap> token_bytes_{};
    alignas(DWORD) std::array<std::byte, SECURITY_MAX_SID_SIZE> system_sid_{};
    alignas(FILE_ID_EXTD_DIR_INFO) std::array<std::byte, directory_buffer_bytes> directory_{};
    std::size_t calls_{};
    std::size_t closes_{};
    bool attempted_{};
    bool admitted_{};
    bool poisoned_{};

    [[nodiscard]] bool hold() noexcept {
        poisoned_ = true;
        return false;
    }
    [[nodiscard]] bool charge(std::size_t count = 1U) noexcept {
        if (poisoned_ || count == 0U || count > admission_primitive_cap - calls_)
            return hold();
        calls_ += count;
        return true;
    }
    [[nodiscard]] std::size_t checked_sid(const void* base, std::size_t extent, PSID sid) noexcept {
        const auto size = bounded_sid(base, extent, sid);
        if (size == 0U || !charge(2U) || IsValidSid(sid) == FALSE || GetLengthSid(sid) != size)
            return 0U;
        return size;
    }
    [[nodiscard]] bool equal_sid(PSID a, PSID b) noexcept {
        return charge() && EqualSid(a, b) != FALSE;
    }
    [[nodiscard]] bool open(HANDLE& h, HANDLE parent, wchar_t* name, std::size_t chars, ACCESS_MASK access) noexcept {
        if (h != nullptr || chars == 0U || chars > path_cap + 4U || !charge())
            return hold();
        static_assert((path_cap + 5U) * sizeof(wchar_t) <= std::numeric_limits<USHORT>::max());
        UNICODE_STRING leaf{};
        leaf.Length = static_cast<USHORT>(chars * sizeof(wchar_t));
        leaf.MaximumLength = static_cast<USHORT>(leaf.Length + sizeof(wchar_t));
        leaf.Buffer = name;
        OBJECT_ATTRIBUTES attrs{};
        attrs.Length = static_cast<ULONG>(sizeof(attrs));
        attrs.RootDirectory = parent;
        attrs.ObjectName = &leaf;
        attrs.Attributes = OBJ_CASE_INSENSITIVE;
        IO_STATUS_BLOCK receipt{};
        // Raw owning slot is the direct API output before status validation.
        const auto status = NtCreateFile(&h, access, &attrs, &receipt, nullptr, 0U, FILE_SHARE_READ, FILE_OPEN,
                                         FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT, nullptr, 0U);
        return (status == 0 && receipt.Status == 0 && receipt.Information == FILE_OPENED &&
                handle_value(opaque_handle(h)) && (parent == nullptr || parent != h)) ||
               hold();
    }
    template <class T> [[nodiscard]] bool query(HANDLE h, FILE_INFO_BY_HANDLE_CLASS cls, T& out) noexcept {
        static_assert(sizeof(T) <= std::numeric_limits<DWORD>::max());
        return charge() && GetFileInformationByHandleEx(h, cls, &out, static_cast<DWORD>(sizeof(T))) != FALSE;
    }
    [[nodiscard]] bool metadata(HANDLE h, Identity expected, Kind kind, std::uint64_t size) noexcept {
        FILE_ID_INFO id{};
        FILE_STANDARD_INFO normal{};
        FILE_ATTRIBUTE_TAG_INFO attrs{};
        if (!handle_value(opaque_handle(h)) || !charge() || GetFileType(h) != FILE_TYPE_DISK ||
            !query(h, FileIdInfo, id) || !query(h, FileStandardInfo, normal) || !query(h, FileAttributeTagInfo, attrs))
            return false;
        return file_id(static_cast<std::uint64_t>(id.VolumeSerialNumber), id.FileId) == expected &&
               ordinary_attributes(attrs.FileAttributes, attrs.ReparseTag) &&
               attribute_kind(attrs.FileAttributes) == kind &&
               (normal.Directory != FALSE) == (kind == Kind::directory) && normal.DeletePending == FALSE &&
               normal.EndOfFile.QuadPart >= 0 &&
               (kind == Kind::directory ||
                (normal.NumberOfLinks == 1U && static_cast<std::uint64_t>(normal.EndOfFile.QuadPart) == size));
    }
    [[nodiscard]] bool directory_exact() noexcept {
        return metadata(parent_, identity_, Kind::directory, 0U);
    }
    [[nodiscard]] bool sentinel_metadata() noexcept {
        return metadata(sentinel_handle_, sentinel_, Kind::file, 2U);
    }
    [[nodiscard]] bool name_exact() noexcept {
        std::array<wchar_t, path_cap + 5U> actual{};
        if (!charge())
            return false;
        const auto n = GetFinalPathNameByHandleW(parent_, actual.data(), static_cast<DWORD>(actual.size()),
                                                 FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        return n == path_.chars && n < actual.size() && actual[n] == L'\0' &&
               std::equal(actual.begin(), actual.begin() + static_cast<std::ptrdiff_t>(n), path_.canonical.begin());
    }
    [[nodiscard]] bool local_ntfs() noexcept {
        std::array<wchar_t, 16U> fs{};
        DWORD component = 0U, flags = 0U;
        return charge() &&
               GetVolumeInformationByHandleW(parent_, nullptr, 0U, nullptr, &component, &flags, fs.data(),
                                             static_cast<DWORD>(fs.size())) != FALSE &&
               fs[0] == L'N' && fs[1] == L'T' && fs[2] == L'F' && fs[3] == L'S' && fs[4] == L'\0' &&
               component >= raw::max_segment && (flags & FILE_PERSISTENT_ACLS) != 0U;
    }
    [[nodiscard]] bool close_known(HANDLE& h) noexcept {
        if (!handle_value(opaque_handle(h)) || !charge() || CloseHandle(h) == FALSE)
            return hold();
        h = nullptr;
        ++closes_;
        return true;
    }
    [[nodiscard]] bool process_user(PSID& user, DWORD& extent) noexcept {
        if (token_ != nullptr || unexpected_thread_token_ != nullptr || !charge(2U))
            return hold();
        if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &unexpected_thread_token_) != FALSE ||
            unexpected_thread_token_ != nullptr || !charge() || GetLastError() != ERROR_NO_TOKEN || !charge(2U) ||
            OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token_) == FALSE ||
            !handle_value(opaque_handle(token_)) || token_ == parent_ || !charge())
            return hold();
        token_bytes_.fill(std::byte{});
        if (GetTokenInformation(token_, TokenUser, token_bytes_.data(), static_cast<DWORD>(token_bytes_.size()),
                                &extent) == FALSE ||
            extent < sizeof(TOKEN_USER) || extent > token_bytes_.size())
            return hold();
        TOKEN_USER tu{};
        std::memcpy(&tu, token_bytes_.data(), sizeof(tu));
        user = tu.User.Sid;
        return checked_sid(token_bytes_.data(), extent, user) != 0U || hold();
    }
    [[nodiscard]] bool exact_ace(ACL* acl, DWORD index, PSID user, PSID system, unsigned& seen) noexcept {
        void* raw_ace = nullptr;
        if (!charge() || GetAce(acl, index, &raw_ace) == FALSE ||
            !contains(acl, acl->AclSize, raw_ace, offsetof(ACCESS_ALLOWED_ACE, SidStart)) ||
            reinterpret_cast<std::uintptr_t>(raw_ace) % alignof(DWORD) != 0U)
            return false;
        const auto* ace = static_cast<const ACCESS_ALLOWED_ACE*>(raw_ace);
        const auto extent = static_cast<std::size_t>(ace->Header.AceSize);
        constexpr auto prefix = offsetof(ACCESS_ALLOWED_ACE, SidStart);
        if (ace->Header.AceType != ACCESS_ALLOWED_ACE_TYPE ||
            ace->Header.AceFlags != (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE) || ace->Mask != FILE_ALL_ACCESS ||
            extent <= prefix || !contains(acl, acl->AclSize, ace, extent))
            return false;
        auto sid = reinterpret_cast<PSID>(static_cast<std::byte*>(raw_ace) + prefix);
        const auto sid_bytes = checked_sid(ace, extent, sid);
        if (sid_bytes == 0U || sid_bytes != extent - prefix)
            return false;
        const unsigned bit = equal_sid(sid, user) ? 1U : equal_sid(sid, system) ? 2U : 0U;
        if (bit == 0U || (seen & bit) != 0U)
            return false;
        seen |= bit;
        return true;
    }
    [[nodiscard]] bool descriptor_exact(PSID owner, ACL* acl, PSID user, PSID system) noexcept {
        if (descriptor_ == nullptr || owner == nullptr || acl == nullptr || !charge())
            return false;
        const auto length = GetSecurityDescriptorLength(descriptor_);
        if (length < sizeof(SECURITY_DESCRIPTOR_RELATIVE) || length > sd_cap || !charge() ||
            IsValidSecurityDescriptor(descriptor_) == FALSE || !charge())
            return false;
        SECURITY_DESCRIPTOR_CONTROL control{};
        DWORD revision = 0U;
        if (GetSecurityDescriptorControl(descriptor_, &control, &revision) == FALSE ||
            revision != SECURITY_DESCRIPTOR_REVISION ||
            (control & (SE_SELF_RELATIVE | SE_DACL_PRESENT | SE_DACL_PROTECTED)) !=
                (SE_SELF_RELATIVE | SE_DACL_PRESENT | SE_DACL_PROTECTED) ||
            (control & (SE_DACL_DEFAULTED | SE_OWNER_DEFAULTED)) != 0U ||
            checked_sid(descriptor_, length, owner) == 0U || !equal_sid(owner, user) ||
            !contains(descriptor_, length, acl, sizeof(ACL)) || acl->AclRevision != ACL_REVISION ||
            acl->AclSize < sizeof(ACL) || !contains(descriptor_, length, acl, acl->AclSize) || acl->AceCount != 2U ||
            !charge() || IsValidAcl(acl) == FALSE)
            return false;
        PSID same_owner = nullptr;
        PACL same_acl = nullptr;
        BOOL owner_default = TRUE, present = FALSE, dacl_default = TRUE;
        if (!charge() || GetSecurityDescriptorOwner(descriptor_, &same_owner, &owner_default) == FALSE ||
            same_owner != owner || owner_default != FALSE || !charge() ||
            GetSecurityDescriptorDacl(descriptor_, &present, &same_acl, &dacl_default) == FALSE || present == FALSE ||
            same_acl != acl || dacl_default != FALSE)
            return false;
        unsigned seen = 0U;
        return exact_ace(acl, 0U, user, system, seen) && exact_ace(acl, 1U, user, system, seen) && seen == 3U;
    }
    [[nodiscard]] bool owner_acl_exact() noexcept {
        PSID user = nullptr, owner = nullptr;
        PACL acl = nullptr;
        DWORD extent = 0U;
        DWORD system_extent = static_cast<DWORD>(system_sid_.size());
        system_sid_.fill(std::byte{});
        if (descriptor_ != nullptr || !process_user(user, extent) || !charge() ||
            CreateWellKnownSid(WinLocalSystemSid, nullptr, system_sid_.data(), &system_extent) == FALSE ||
            system_extent > system_sid_.size() ||
            checked_sid(system_sid_.data(), system_extent, system_sid_.data()) != system_extent ||
            system_extent == 0U || equal_sid(user, system_sid_.data()) || !charge())
            return hold();
        if (GetSecurityInfo(parent_, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner,
                            nullptr, &acl, nullptr, &descriptor_) != ERROR_SUCCESS ||
            !descriptor_exact(owner, acl, user, system_sid_.data()) || !charge())
            return hold();
        // Allocation owner retires before token. Unknown retains its slot.
        const auto free_result = LocalFree(descriptor_);
        if (free_result != nullptr)
            return hold();
        descriptor_ = nullptr;
        ++closes_;
        return close_known(token_);
    }
};
}  // namespace flitzzip::clean_raw_v1_extract::native_tree::win32::fixture

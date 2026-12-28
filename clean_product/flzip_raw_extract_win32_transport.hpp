#pragma once

// Original developer-only Windows transport for the bounded own-tree backend.
// Explicit SDK imports, no dynamic API hiding, no parent path acquisition,
// arbitrary filesystem surface, Store/WACK qualification or default route.
#ifndef _WIN32
#error This source is a Windows-only native transport.
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winternl.h>

// Public documented Win32 ABI, expressed using SDK types. The current
// Microsoft winternl metadata header supplies the constants/structures but
// not this function declaration. Link ntdll.lib explicitly; no dynamic hide.
extern "C" __declspec(dllimport) NTSTATUS NTAPI NtCreateFile(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
                                                             PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);

#include "flzip_raw_extract_native_tree.hpp"
#include "flzip_raw_extract_win32_directory_records.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>

namespace flitzzip::clean_raw_v1_extract::native_tree::win32 {
inline constexpr std::size_t max_primitive_calls = 65536U;
inline constexpr std::size_t directory_buffer_bytes = directory_records::buffer_cap;
inline constexpr std::size_t max_directory_batches = directory_records::batch_cap;
inline constexpr DWORD ordinary_allowed_attributes =
    FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_READONLY |
    FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED | FILE_ATTRIBUTE_TEMPORARY;
inline constexpr directory_records::Layout native_layout{offsetof(FILE_ID_EXTD_DIR_INFO, FileName),
                                                         offsetof(FILE_ID_EXTD_DIR_INFO, NextEntryOffset),
                                                         offsetof(FILE_ID_EXTD_DIR_INFO, FileAttributes),
                                                         offsetof(FILE_ID_EXTD_DIR_INFO, FileNameLength),
                                                         offsetof(FILE_ID_EXTD_DIR_INFO, ReparsePointTag),
                                                         offsetof(FILE_ID_EXTD_DIR_INFO, FileId),
                                                         8U,
                                                         static_cast<std::uint32_t>(FILE_ATTRIBUTE_DIRECTORY),
                                                         static_cast<std::uint32_t>(ordinary_allowed_attributes)};
static_assert(directory_records::valid_layout(native_layout));
static_assert(native_layout.prefix == 88U && native_layout.next == 0U && native_layout.attributes == 56U &&
              native_layout.name_bytes == 60U && native_layout.reparse_tag == 68U && native_layout.file_id == 72U);
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(wchar_t) == 2U && sizeof(Handle) == sizeof(HANDLE));
static_assert(sizeof(FILE_ID_128) == 16U);
static_assert(FILE_DIRECTORY_FILE == 0x00000001U && FILE_SYNCHRONOUS_IO_NONALERT == 0x00000020U &&
              FILE_NON_DIRECTORY_FILE == 0x00000040U && FILE_OPEN_REPARSE_POINT == 0x00200000U);
static_assert(FILE_OPEN == 1U && FILE_CREATE == 2U && FILE_OPENED == 1U && FILE_CREATED == 2U &&
              OBJ_CASE_INSENSITIVE == 0x40U);
static_assert(raw::max_segment * sizeof(wchar_t) + sizeof(wchar_t) <= std::numeric_limits<USHORT>::max());
static_assert(raw::max_member <= std::numeric_limits<DWORD>::max());
static_assert(directory_buffer_bytes <= std::numeric_limits<DWORD>::max());

// This is caller-supplied admission evidence, not proof created by a boolean.
// An independent native owner must already have obtained the exact private
// local NTFS directory handle using a preceding NtCreateFile, qualified the
// ordinary ancestor chain and ACL, and retained that borrowed owner with
// the exact independently admitted list/traverse/add-child/read-attribute/
// synchronize directory rights and no share-write/delete. This transport
// repeats held identity/type/volume; it cannot establish origin or
// ancestry from an opaque HANDLE. No public path input or acquisition here.
struct ParentEvidence {
    Handle handle{};
    Identity identity{};
    bool acquired_by_ntcreatefile{};
    bool local_ntfs{};
    bool private_acl{};
    bool no_reparse_chain{};
};

[[nodiscard]] inline HANDLE native_handle(Handle h) noexcept {
    return reinterpret_cast<HANDLE>(h);
}
[[nodiscard]] inline Handle opaque_handle(HANDLE h) noexcept {
    return reinterpret_cast<Handle>(h);
}
[[nodiscard]] inline bool handle_value(Handle h) noexcept {
    return h != 0U && native_handle(h) != INVALID_HANDLE_VALUE;
}
[[nodiscard]] inline Identity file_id(std::uint64_t volume, const FILE_ID_128& id) noexcept {
    Identity result{volume, 0U, 0U};
    for (unsigned i = 0U; i < 8U; ++i) {
        result.low |= static_cast<std::uint64_t>(id.Identifier[i]) << (8U * i);
        result.high |= static_cast<std::uint64_t>(id.Identifier[i + 8U]) << (8U * i);
    }
    return result;
}
[[nodiscard]] inline bool ordinary_attributes(DWORD a, DWORD tag) noexcept {
    // First native qualification is deliberately narrower than general NTFS:
    // no reparse, offline, device, encrypted/compressed or unknown attributes.
    return tag == 0U && (a & ~ordinary_allowed_attributes) == 0U;
}
[[nodiscard]] inline constexpr Kind attribute_kind(DWORD a) noexcept {
    return (a & FILE_ATTRIBUTE_DIRECTORY) != 0U ? Kind::directory : Kind::file;
}

// Each raw object received from NtCreateFile is retained twice: a fixed
// provider record and the caller's preallocated owner slot, before status
// validation. An unknown stops this transport; no destructor closes or
// retries. Only the exact external owning transaction may use this object.
class Win32Transport final : public Transport {
  public:
    Win32Transport(const Binding& binding, const ParentEvidence& proof, const Name& final,
                   const std::atomic_bool* stop = nullptr) noexcept
        : borrowed_(binding.borrowed), parent_(binding.parent.identity), stage_(binding.stage), final_(final),
          stop_(stop) {
        admitted_ = handle_value(borrowed_) && valid_identity(parent_) && binding.parent.ordinary_directory &&
                    binding.parent.no_reparse && binding.parent.private_staging && binding.parent.lease != 0U &&
                    proof.handle == borrowed_ && proof.identity == parent_ && proof.acquired_by_ntcreatefile &&
                    proof.local_ntfs && proof.private_acl && proof.no_reparse_chain && valid_name(stage_) &&
                    valid_name(final_) && !folded_equal(stage_.view(), final_.view());
    }
    Win32Transport(const Win32Transport&) = delete;
    Win32Transport& operator=(const Win32Transport&) = delete;
    [[nodiscard]] bool poisoned() const noexcept {
        return poisoned_;
    }
    [[nodiscard]] std::size_t primitive_calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t retained_records() const noexcept {
        std::size_t count = 0U;
        for (const auto& r : records_)
            count += r.reserved ? 1U : 0U;
        return count;
    }
    [[nodiscard]] bool stop_requested() noexcept override {
        return !admitted_ || poisoned_ || (stop_ != nullptr && stop_->load(std::memory_order_relaxed));
    }

    [[nodiscard]] Io info(Handle h, Meta& out) noexcept override {
        const auto k = known_kind(h);
        if (k == Kind::none || (!parent_seen_ && h != borrowed_) || !charge())
            return hold();
        if (GetFileType(native_handle(h)) != FILE_TYPE_DISK)
            return hold();
        FILE_ID_INFO id{};
        FILE_STANDARD_INFO standard{};
        FILE_ATTRIBUTE_TAG_INFO attributes{};
        if (!query(h, FileIdInfo, id) || !query(h, FileStandardInfo, standard) ||
            !query(h, FileAttributeTagInfo, attributes))
            return hold();
        if (!ordinary_attributes(attributes.FileAttributes, attributes.ReparseTag) ||
            attribute_kind(attributes.FileAttributes) != k || (standard.Directory != FALSE) != (k == Kind::directory) ||
            standard.EndOfFile.QuadPart < 0 || standard.DeletePending != FALSE)
            return hold();
        const auto got = file_id(static_cast<std::uint64_t>(id.VolumeSerialNumber), id.FileId);
        if (!valid_identity(got) || got.volume != parent_.volume || (h == borrowed_ && got != parent_) ||
            (k == Kind::file && standard.NumberOfLinks != 1U))
            return hold();
        if (h == borrowed_ && !parent_seen_) {
            if (!check_parent_ntfs(h))
                return hold();
            parent_seen_ = true;
        }
        out = {got,
               k,
               static_cast<std::uint64_t>(standard.EndOfFile.QuadPart),
               static_cast<std::uint32_t>(standard.NumberOfLinks),
               true,
               true,
               false};
        return Io::ok;
    }

    [[nodiscard]] Io list(Handle h, Listing& out) noexcept override {
        if (!parent_seen_ || known_kind(h) != Kind::directory)
            return hold();
        directory_records::BatchState state{};
        for (std::size_t batch = 0U; batch < max_directory_batches; ++batch) {
            directory_.fill(std::byte{});
            const auto cls = batch == 0U ? FileIdExtdDirectoryRestartInfo : FileIdExtdDirectoryInfo;
            if (!charge())
                return hold();
            const BOOL ok = GetFileInformationByHandleEx(native_handle(h), cls, directory_.data(),
                                                         static_cast<DWORD>(directory_.size()));
            if (ok == FALSE) {
                if (!charge())
                    return hold();
                const DWORD error = GetLastError();
                // This exact terminal is a prospective actual NTFS fixture
                // predicate; other statuses are unknown, not a fallback.
                if (error != ERROR_NO_MORE_FILES)
                    return hold();
                out = state.listing;
                return Io::ok;
            }
            if (!directory_records::parse_batch(directory_, native_layout, parent_.volume, state))
                return hold();
        }
        return hold();
    }

    [[nodiscard]] Io create(Handle parent, const Name& name, Kind kind, Handle& out) noexcept override {
        if (!parent_seen_ || published_native_ || (kind != Kind::directory && kind != Kind::file) ||
            known_kind(parent) != Kind::directory || !valid_name(name) ||
            (parent == borrowed_ && (root_attempted_ || kind != Kind::directory || name != stage_)))
            return hold();
        if (parent == borrowed_)
            root_attempted_ = true;
        return open_relative(parent, name, kind, true, true, out);
    }

    [[nodiscard]] Io reopen(Handle parent, const Name& name, Kind kind, bool erase, Handle& out) noexcept override {
        // After actual rename success, read-only recheck is allowed solely
        // through the still-held owned tree; creation/deletion stays fenced.
        if (!parent_seen_ || (published_native_ && erase) || parent == borrowed_ ||
            (kind != Kind::directory && kind != Kind::file) || known_kind(parent) != Kind::directory ||
            !valid_name(name))
            return hold();
        return open_relative(parent, name, kind, false, erase, out);
    }

    [[nodiscard]] Io write(Handle h, raw::View data, std::size_t& written) noexcept override {
        const auto index = record_index(h);
        if (index == no_index || !records_[index].new_file || data.empty() || data.size() > raw::max_member ||
            !position_zero(h) || !charge())
            return hold();
        DWORD native_count = 0U;
        if (WriteFile(native_handle(h), data.data(), static_cast<DWORD>(data.size()), &native_count, nullptr) ==
                FALSE ||
            native_count > data.size())
            return hold();
        written = static_cast<std::size_t>(native_count);
        return Io::ok;
    }
    [[nodiscard]] Io flush(Handle h) noexcept override {
        const auto i = record_index(h);
        return i != no_index && records_[i].new_file && charge() && FlushFileBuffers(native_handle(h)) != FALSE
                   ? Io::ok
                   : hold();
    }
    [[nodiscard]] Io read_zero(Handle h, raw::Output out, std::size_t& read, bool& eof) noexcept override {
        const auto i = record_index(h);
        if (i == no_index || !records_[i].readable_file || out.size() > raw::max_member || !position_zero(h))
            return hold();
        DWORD n = 0U;
        if (!out.empty() &&
            (!charge() ||
             ReadFile(native_handle(h), out.data(), static_cast<DWORD>(out.size()), &n, nullptr) == FALSE ||
             n != out.size()))
            return hold();
        std::byte probe{};
        DWORD tail = 0U;
        if (!charge() || ReadFile(native_handle(h), &probe, 1U, &tail, nullptr) == FALSE || tail != 0U)
            return hold();
        read = static_cast<std::size_t>(n);
        eof = true;
        return Io::ok;
    }

    [[nodiscard]] Io rename(Handle h, Handle parent, const Name& name) noexcept override {
        const auto i = record_index(h);
        if (i == no_index || records_[i].kind != Kind::directory || records_[i].parent != borrowed_ ||
            !records_[i].delete_access || parent != borrowed_ || name != final_ || !valid_name(name) ||
            rename_attempted_ || retained_records() != 1U || !charge())
            return hold();
        rename_attempted_ = true;
        constexpr auto prefix = offsetof(FILE_RENAME_INFO, FileName);
        constexpr auto cap = prefix + (raw::max_segment + 1U) * sizeof(wchar_t);
        alignas(FILE_RENAME_INFO) std::array<std::byte, cap> buffer{};
        const auto wide = wide_name(name);
        FILE_RENAME_INFO info{};
        info.ReplaceIfExists = FALSE;
        info.RootDirectory = native_handle(parent);
        info.FileNameLength = static_cast<DWORD>(name.length * sizeof(wchar_t));
        std::memcpy(buffer.data(), &info, prefix);
        const auto name_bytes = static_cast<std::size_t>(info.FileNameLength) + sizeof(wchar_t);
        std::memcpy(buffer.data() + prefix, wide.data(), name_bytes);
        const auto bytes = static_cast<DWORD>(prefix + name_bytes);
        if (SetFileInformationByHandle(native_handle(h), FileRenameInfo, buffer.data(), bytes) != FALSE) {
            published_native_ = true;
            return Io::ok;
        }
        if (!charge())
            return hold();
        const auto error = GetLastError();
        // Candidate no-effect collision only. The higher owner must verify
        // exact staging identity/tree and the unrelated final; no assumption.
        return error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS ? Io::no_effect : hold();
    }

    [[nodiscard]] Io mark_delete(Handle h) noexcept override {
        const auto i = record_index(h);
        if (published_native_ || i == no_index || !records_[i].delete_access || !charge())
            return hold();
        FILE_DISPOSITION_INFO info{};
        info.DeleteFile = TRUE;
        return SetFileInformationByHandle(native_handle(h), FileDispositionInfo, &info,
                                          static_cast<DWORD>(sizeof(info))) != FALSE
                   ? Io::ok
                   : hold();
    }

    [[nodiscard]] Io close(Handle& h) noexcept override {
        const auto i = record_index(h);
        if (i == no_index || !charge())
            return hold();
        // CloseHandle is the documented successor to NtClose in user mode.
        // FALSE retains the exact unknown handle value and no retry.
        if (CloseHandle(native_handle(h)) == FALSE)
            return hold();
        records_[i] = {};
        h = 0U;
        return Io::ok;
    }

  private:
    struct Record {
        Handle handle{};
        Handle parent{};
        Kind kind{Kind::none};
        bool reserved{};
        bool delete_access{};
        bool new_file{};
        bool readable_file{};
    };
    Handle borrowed_{};
    Identity parent_{};
    Name stage_{};
    Name final_{};
    const std::atomic_bool* stop_{};
    std::array<Record, max_nodes> records_{};
    alignas(FILE_ID_EXTD_DIR_INFO) std::array<std::byte, directory_buffer_bytes> directory_{};
    std::size_t calls_{};
    bool admitted_{};
    bool parent_seen_{};
    bool poisoned_{};
    bool root_attempted_{};
    bool rename_attempted_{};
    bool published_native_{};

    [[nodiscard]] Io hold() noexcept {
        poisoned_ = true;
        return Io::unknown;
    }
    [[nodiscard]] bool charge() noexcept {
        if (!admitted_ || poisoned_ || calls_ == max_primitive_calls) {
            poisoned_ = true;
            return false;
        }
        ++calls_;
        return true;
    }
    [[nodiscard]] std::size_t record_index(Handle h) const noexcept {
        if (poisoned_ || !handle_value(h) || h == borrowed_)
            return no_index;
        for (std::size_t i = 0U; i < records_.size(); ++i)
            if (records_[i].reserved && records_[i].handle == h)
                return i;
        return no_index;
    }
    [[nodiscard]] Kind known_kind(Handle h) const noexcept {
        if (!admitted_ || poisoned_ || !handle_value(h))
            return Kind::none;
        if (h == borrowed_)
            return Kind::directory;
        const auto i = record_index(h);
        return i == no_index ? Kind::none : records_[i].kind;
    }
    [[nodiscard]] std::size_t reserve() noexcept {
        for (std::size_t i = 0U; i < records_.size(); ++i) {
            if (!records_[i].reserved) {
                records_[i].reserved = true;
                return i;
            }
        }
        return no_index;
    }
    template <class T> [[nodiscard]] bool query(Handle h, FILE_INFO_BY_HANDLE_CLASS cls, T& out) noexcept {
        static_assert(sizeof(T) <= std::numeric_limits<DWORD>::max());
        return charge() &&
               GetFileInformationByHandleEx(native_handle(h), cls, &out, static_cast<DWORD>(sizeof(T))) != FALSE;
    }
    [[nodiscard]] bool check_parent_ntfs(Handle h) noexcept {
        std::array<wchar_t, 16U> fs{};
        DWORD serial = 0U, max_component = 0U, flags = 0U;
        if (!charge() || GetVolumeInformationByHandleW(native_handle(h), nullptr, 0U, &serial, &max_component, &flags,
                                                       fs.data(), static_cast<DWORD>(fs.size())) == FALSE)
            return false;
        // The 32-bit volume serial is not equated to FILE_ID_INFO's 64-bit
        // volume identity. The independent parent proof establishes locality.
        return fs[0] == L'N' && fs[1] == L'T' && fs[2] == L'F' && fs[3] == L'S' && fs[4] == L'\0' &&
               max_component >= raw::max_segment;
    }
    [[nodiscard]] bool position_zero(Handle h) noexcept {
        LARGE_INTEGER zero{}, actual{};
        return charge() && SetFilePointerEx(native_handle(h), zero, &actual, FILE_BEGIN) != FALSE &&
               actual.QuadPart == 0;
    }
    [[nodiscard]] static std::array<wchar_t, raw::max_segment + 1U> wide_name(const Name& n) noexcept {
        std::array<wchar_t, raw::max_segment + 1U> out{};
        for (std::size_t i = 0U; i < n.length; ++i)
            out[i] = static_cast<wchar_t>(static_cast<unsigned char>(n.bytes[i]));
        return out;
    }
    [[nodiscard]] static ACCESS_MASK access(Kind kind, bool create_new, bool erase) noexcept {
        if (kind == Kind::directory) {
            ACCESS_MASK value = FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | SYNCHRONIZE;
            if (create_new)
                value |= FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY;
            if (erase)
                value |= DELETE;
            return value;
        }
        if (create_new)
            return GENERIC_READ | GENERIC_WRITE | DELETE | SYNCHRONIZE;
        return erase ? FILE_READ_ATTRIBUTES | SYNCHRONIZE | DELETE : GENERIC_READ | SYNCHRONIZE;
    }
    [[nodiscard]] bool unique_raw(Handle h, std::size_t skip) const noexcept {
        if (!handle_value(h) || h == borrowed_)
            return false;
        for (std::size_t i = 0U; i < records_.size(); ++i)
            if (i != skip && records_[i].reserved && records_[i].handle == h)
                return false;
        return true;
    }
    [[nodiscard]] Io open_relative(Handle parent, const Name& name, Kind kind, bool create_new, bool erase,
                                   Handle& out) noexcept {
        if (out != 0U || !valid_name(name) || !admitted_ || poisoned_)
            return hold();
        const auto slot = reserve();
        if (slot == no_index)
            return hold();
        auto& record = records_[slot];
        record.parent = parent;
        record.kind = kind;
        record.delete_access = erase;
        record.new_file = create_new && kind == Kind::file;
        record.readable_file = kind == Kind::file && (create_new || !erase);
        auto wide = wide_name(name);
        UNICODE_STRING leaf{};
        leaf.Length = static_cast<USHORT>(name.length * sizeof(wchar_t));
        leaf.MaximumLength = static_cast<USHORT>(leaf.Length + sizeof(wchar_t));
        leaf.Buffer = wide.data();
        OBJECT_ATTRIBUTES attrs{};
        attrs.Length = static_cast<ULONG>(sizeof(attrs));
        attrs.RootDirectory = native_handle(parent);
        attrs.ObjectName = &leaf;
        attrs.Attributes = OBJ_CASE_INSENSITIVE;
        IO_STATUS_BLOCK receipt{};
        HANDLE returned = nullptr;
        const ULONG options = FILE_SYNCHRONOUS_IO_NONALERT |
                              (create_new ? (kind == Kind::directory ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE)
                                          : FILE_OPEN_REPARSE_POINT);
        if (!charge())
            return hold();
        const auto status = NtCreateFile(&returned, access(kind, create_new, erase), &attrs, &receipt, nullptr,
                                         create_new ? FILE_ATTRIBUTE_NORMAL : 0U, FILE_SHARE_READ,
                                         create_new ? FILE_CREATE : FILE_OPEN, options, nullptr, 0U);
        // No allocation, branching or validation before both raw owners record
        // the acquisition result. No undocumented directory/reparse flag pair.
        record.handle = opaque_handle(returned);
        out = record.handle;
        if (status != 0 || receipt.Status != 0 || receipt.Information != (create_new ? FILE_CREATED : FILE_OPENED) ||
            !unique_raw(out, slot))
            return hold();
        return Io::ok;
    }
};
}  // namespace flitzzip::clean_raw_v1_extract::native_tree::win32

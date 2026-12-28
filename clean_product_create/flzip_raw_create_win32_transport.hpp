#pragma once

// Original developer-only Windows transport for the isolated clean raw
// archive-create transaction. Exact documented imports; no path-root
// acquisition, dynamic import, driver, product default or Store/WACK claim.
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

// User-mode documented signature and SDK types. The separately qualified
// SDK/import graph must supply ntdll.lib; no dynamic API hiding.
extern "C" __declspec(dllimport) NTSTATUS NTAPI NtCreateFile(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
                                                             PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);

#include "flzip_raw_create_win32_owner_policy.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>

namespace flitzzip::clean_raw_v1_create::native_shape::win32 {
namespace records = win32_records;
namespace policy = win32_policy;
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Handle) == sizeof(HANDLE) && sizeof(std::uintptr_t) == sizeof(HANDLE));
static_assert(sizeof(wchar_t) == 2U && sizeof(NTSTATUS) == 4U && sizeof(FILE_ID_128) == 16U);
static_assert(offsetof(FILE_ID_EXTD_DIR_INFO, FileName) == records::directory_prefix &&
              offsetof(FILE_ID_EXTD_DIR_INFO, NextEntryOffset) == 0U &&
              offsetof(FILE_ID_EXTD_DIR_INFO, FileAttributes) == 56U &&
              offsetof(FILE_ID_EXTD_DIR_INFO, FileNameLength) == 60U &&
              offsetof(FILE_ID_EXTD_DIR_INFO, ReparsePointTag) == 68U &&
              offsetof(FILE_ID_EXTD_DIR_INFO, FileId) == 72U);
static_assert(offsetof(FILE_STREAM_INFO, StreamName) == records::stream_prefix &&
              offsetof(FILE_STREAM_INFO, NextEntryOffset) == 0U && offsetof(FILE_STREAM_INFO, StreamNameLength) == 4U &&
              offsetof(FILE_STREAM_INFO, StreamSize) == 8U && offsetof(FILE_STREAM_INFO, StreamAllocationSize) == 16U);
static_assert(static_cast<std::uint32_t>(FILE_ATTRIBUTE_DIRECTORY) == records::directory_bit);
static_assert(static_cast<std::uint32_t>(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_NORMAL |
                                         FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN |
                                         FILE_ATTRIBUTE_NOT_CONTENT_INDEXED | FILE_ATTRIBUTE_TEMPORARY) ==
              records::ordinary_attributes);
static_assert(FILE_OPEN == 1U && FILE_CREATE == 2U && FILE_OPENED == policy::info_opened &&
              FILE_CREATED == policy::info_created && FILE_SYNCHRONOUS_IO_NONALERT == 0x20U &&
              FILE_NON_DIRECTORY_FILE == 0x40U && FILE_OPEN_REPARSE_POINT == 0x00200000U &&
              OBJ_CASE_INSENSITIVE == 0x40U);
static_assert(raw::max_segment * sizeof(wchar_t) + sizeof(wchar_t) <= std::numeric_limits<USHORT>::max());
static_assert(raw::max_complete <= std::numeric_limits<DWORD>::max() &&
              records::directory_bytes <= std::numeric_limits<DWORD>::max() &&
              records::stream_bytes <= std::numeric_limits<DWORD>::max());
static_assert(ERROR_FILE_EXISTS == policy::error_file_exists && ERROR_ALREADY_EXISTS == policy::error_already_exists);

// This is independently supplied admission evidence, not proof created by a
// boolean. A separate native owner must already hold exact ordinary local
// NTFS root handles obtained by a preceding NtCreateFile, with the appropriate
// list/traverse/read attributes/synchronize and destination add-file rights,
// exact physical ancestor chains, private ACL and no other writer/mapped
// writer/reparse/namespace ambiguity for this private fixed fixture.
// No universal same-token exclusion is established by this transport.
struct RootProof {
    Handle borrowed{};
    Identity id{};
    bool acquired_by_ntcreatefile{};
    bool exact_physical_chain{};
    bool local_ntfs{};
    bool private_acl{};
    bool no_share_write_delete{};
    bool list_traverse_attributes_synchronize{};
    bool add_file{};
};
struct Admission {
    RootProof source{};
    RootProof destination{};
    bool serialized_owner{};
    bool independent_no_external_writer{};
    bool private_fixed_fixture{};
};
enum class HoldReason {
    none,
    admission,
    sequence,
    primitive_cap,
    parent,
    open_receipt,
    metadata,
    stream,
    directory,
    seek,
    read,
    write,
    flush,
    rename,
    erase,
    close
};
struct Diagnostic {
    HoldReason reason{HoldReason::none};
    bool native_open_receipt{};
    policy::OpenReceipt open{};
    bool native_error{};
    std::uint32_t error{};
};

[[nodiscard]] inline HANDLE native_handle(Handle h) noexcept {
    return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(h));
}
[[nodiscard]] inline Handle opaque_handle(HANDLE h) noexcept {
    return static_cast<Handle>(reinterpret_cast<std::uintptr_t>(h));
}
[[nodiscard]] inline Identity file_id(std::uint64_t volume, const FILE_ID_128& bytes) noexcept {
    Identity id{volume, 0U, 0U};
    for (unsigned i = 0U; i < 8U; ++i) {
        id.low |= static_cast<std::uint64_t>(bytes.Identifier[i]) << (8U * i);
        id.high |= static_cast<std::uint64_t>(bytes.Identifier[i + 8U]) << (8U * i);
    }
    return id;
}
[[nodiscard]] inline bool valid_identity(const Identity& id) noexcept {
    return id.volume != 0U && (id.low != 0U || id.high != 0U);
}
[[nodiscard]] inline bool exact_proof(const RootProof& p, const Parent& expected, bool destination) noexcept {
    return policy::raw_valid(p.borrowed) && p.borrowed == expected.lease && p.id == expected.identity &&
           valid_identity(p.id) && expected.ordinary_directory && expected.no_reparse && p.acquired_by_ntcreatefile &&
           p.exact_physical_chain && p.local_ntfs && p.private_acl && p.no_share_write_delete &&
           p.list_traverse_attributes_synchronize && (!destination || (p.add_file && expected.private_staging));
}

// Heap-own this object, the admitted Plan, native-shaped Backend and State
// before native effects. No destructor retires a raw owner or retries an
// uncertain operation. The separate outer owner retains all of them after
// unknown. No allocation, path-root acquisition or arbitrary caller handle.
class Win32Transport final : public Transport {
  public:
    Win32Transport(const Plan& plan, const Admission& a, const std::atomic_bool* stop = nullptr) noexcept
        : plan_(plan), policy_(plan), stop_(stop) {
        admitted_ = policy_.admitted() && exact_proof(a.source, plan.source(), false) &&
                    exact_proof(a.destination, plan.destination(), true) && a.serialized_owner &&
                    a.independent_no_external_writer && a.private_fixed_fixture;
        if (!admitted_)
            diagnostic_.reason = HoldReason::admission;
    }
    Win32Transport(const Win32Transport&) = delete;
    Win32Transport& operator=(const Win32Transport&) = delete;
    [[nodiscard]] bool poisoned() const noexcept {
        return poisoned_ || policy_.poisoned();
    }
    [[nodiscard]] bool published() const noexcept {
        return policy_.published();
    }
    [[nodiscard]] std::size_t primitive_calls() const noexcept {
        return policy_.primitive_calls();
    }
    [[nodiscard]] std::size_t probe_calls() const noexcept {
        return policy_.probes();
    }
    [[nodiscard]] const policy::Record* retained_slot(std::size_t i) const noexcept {
        return policy_.slot(i);
    }
    [[nodiscard]] const policy::Record& retained_probe() const noexcept {
        return policy_.probe_slot();
    }
    [[nodiscard]] Diagnostic diagnostic() const noexcept {
        return diagnostic_;
    }

    [[nodiscard]] bool stop_requested() noexcept override {
        return !admitted_ || poisoned() || policy_.mark_close_pending() ||
               (stop_ != nullptr && stop_->load(std::memory_order_relaxed));
    }
    [[nodiscard]] Observed observe(Handle h) noexcept override {
        if (!active())
            return {};
        if (policy_.mark_close_pending())
            return observed_hold(HoldReason::sequence);
        Evidence e{};
        if (borrowed(h)) {
            if (!directory_owner(h, e))
                return {};
            return {Outcome::known_ok, e};
        }
        const auto* r = held_record(h);
        if (r == nullptr)
            return observed_hold(HoldReason::sequence);
        if (!record_evidence(*r, e))
            return {};
        return {Outcome::known_ok, e};
    }
    [[nodiscard]] Named probe(Handle parent, std::string_view leaf) noexcept override {
        if (!active() || !policy_.reserve_probe(parent, leaf))
            return named_hold(HoldReason::sequence);
        Evidence before{};
        if (!directory_owner(parent, before))
            return {};
        Handle raw{};
        const auto result = relative_open(parent, leaf, FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, false, true, raw);
        if (result != Outcome::known_ok)
            return named_hold(HoldReason::open_receipt);
        const bool present = raw != 0U;
        Evidence e{};
        if (present && !native_evidence(raw, e))
            return {};
        records::Census census;
        if (!census.start(leaf, before.id.volume, present, e.id, present ? e.kind : Kind::directory) ||
            !scan_directory(parent, census))
            return named_hold(HoldReason::directory);
        Evidence after{};
        if (!directory_owner(parent, after) || after != before)
            return named_hold(HoldReason::parent);
        if (!policy_.seal_probe(e, true, true))
            return named_hold(HoldReason::sequence);
        if (present) {
            if (!policy_.begin_probe_close() || !charge())
                return named_hold(HoldReason::close);
            const BOOL closed = CloseHandle(native_handle(raw));
            if (!policy_.finish_probe_close(closed != FALSE))
                return named_hold(HoldReason::close);
        }
        const auto out = policy_.finish_probe();
        if (out.outcome != Outcome::known_ok)
            return named_hold(HoldReason::sequence);
        return out;
    }
    [[nodiscard]] Outcome open(Handle parent, std::string_view leaf, Kind kind, Handle& out) noexcept override {
        if (!active() || out != 0U || !policy_.reserve_source(parent, leaf, kind))
            return hold(HoldReason::sequence);
        Evidence p{};
        if (!directory_owner(parent, p))
            return Outcome::unknown;
        const ACCESS_MASK access = kind == Kind::directory
                                       ? FILE_LIST_DIRECTORY | FILE_TRAVERSE | FILE_READ_ATTRIBUTES | SYNCHRONIZE
                                       : GENERIC_READ | SYNCHRONIZE;
        const auto result = relative_open(parent, leaf, access, FILE_SHARE_READ, false, false, out);
        if (result != Outcome::known_ok)
            return result;
        Evidence e{};
        if (!native_evidence(out, e) || !policy_.admit_acquisition(e))
            return hold(HoldReason::metadata);
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome create_new(Handle parent, std::string_view leaf, Handle& out) noexcept override {
        if (!active() || out != 0U || !policy_.reserve_stage(parent, leaf))
            return hold(HoldReason::sequence);
        Evidence p{};
        if (!directory_owner(parent, p))
            return Outcome::unknown;
        const auto result = relative_open(parent, leaf, GENERIC_READ | GENERIC_WRITE | DELETE | SYNCHRONIZE,
                                          FILE_SHARE_READ, true, false, out);
        if (result != Outcome::known_ok)
            return result;
        Evidence e{};
        if (!native_evidence(out, e) || !policy_.admit_acquisition(e))
            return hold(HoldReason::metadata);
        return Outcome::known_ok;
    }
    [[nodiscard]] Count read_at(Handle h, std::size_t offset, raw::Output output) noexcept override {
        const auto* r = held_record(h);
        if (!active() || r == nullptr || !policy_.begin_read(h, offset, output.size()))
            return count_hold(HoldReason::sequence);
        Evidence e{};
        if (!record_evidence(*r, e) || !position(h, offset) || !charge())
            return {};
        DWORD n = 0U;
        const BOOL ok = ReadFile(native_handle(h), output.data(), static_cast<DWORD>(output.size()), &n, nullptr);
        const auto result = policy_.finish_read(ok != FALSE, static_cast<std::size_t>(n));
        if (result.outcome != Outcome::known_ok)
            return count_hold(HoldReason::read);
        return result;
    }
    [[nodiscard]] Count write_once(Handle h, raw::View input) noexcept override {
        const auto* r = held_record(h);
        if (!active() || r == nullptr || !policy_.begin_write(h, input.size()))
            return count_hold(HoldReason::sequence);
        Evidence e{};
        if (!record_evidence(*r, e) || !position(h, 0U) || !charge())
            return {};
        DWORD n = 0U;
        const BOOL ok = WriteFile(native_handle(h), input.data(), static_cast<DWORD>(input.size()), &n, nullptr);
        const auto result = policy_.finish_write(ok != FALSE, static_cast<std::size_t>(n));
        if (result.outcome != Outcome::known_ok)
            return count_hold(HoldReason::write);
        return result;
    }
    [[nodiscard]] Outcome flush(Handle h) noexcept override {
        const auto* r = held_record(h);
        if (!active() || r == nullptr || !policy_.begin_flush(h))
            return hold(HoldReason::sequence);
        Evidence e{};
        if (!record_evidence(*r, e) || !charge())
            return Outcome::unknown;
        const BOOL ok = FlushFileBuffers(native_handle(h));
        if (!policy_.finish_flush(ok != FALSE))
            return hold(HoldReason::flush);
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome rename_no_replace(Handle parent, Handle h, std::string_view from,
                                            std::string_view to) noexcept override {
        const auto* r = held_record(h);
        if (!active() || r == nullptr || !policy_.begin_rename(parent, h, from, to))
            return hold(HoldReason::sequence);
        Evidence p{}, e{};
        if (!directory_owner(parent, p) || !record_evidence(*r, e))
            return Outcome::unknown;
        constexpr auto prefix = offsetof(FILE_RENAME_INFO, FileName);
        constexpr auto cap = prefix + (raw::max_segment + 1U) * sizeof(wchar_t);
        alignas(FILE_RENAME_INFO) std::array<std::byte, cap> bytes{};
        const auto wide = wide_leaf(to);
        FILE_RENAME_INFO info{};
        info.ReplaceIfExists = FALSE;
        info.RootDirectory = native_handle(parent);
        info.FileNameLength = static_cast<DWORD>(to.size() * sizeof(wchar_t));
        std::memcpy(bytes.data(), &info, prefix);
        const auto name_bytes = static_cast<std::size_t>(info.FileNameLength) + sizeof(wchar_t);
        std::memcpy(bytes.data() + prefix, wide.data(), name_bytes);
        if (!charge())
            return Outcome::unknown;
        const BOOL ok = SetFileInformationByHandle(native_handle(h), FileRenameInfo, bytes.data(),
                                                   static_cast<DWORD>(prefix + name_bytes));
        // TRUE must become irreversible before any other native call.
        if (ok != FALSE) {
            const auto outcome = policy_.finish_rename(true, 0U);
            return outcome == Outcome::known_ok ? outcome : hold(HoldReason::rename);
        }
        if (!charge())
            return Outcome::unknown;
        const auto error = static_cast<std::uint32_t>(GetLastError());
        const auto outcome = policy_.finish_rename(false, error);
        if (outcome == Outcome::unknown) {
            retain_error(HoldReason::rename, error);
            return hold(HoldReason::rename);
        }
        return outcome;
    }
    [[nodiscard]] Outcome erase(Handle parent, Handle h, std::string_view leaf) noexcept override {
        const auto* r = held_record(h);
        if (!active() || r == nullptr || !policy_.begin_erase(parent, h, leaf))
            return hold(HoldReason::sequence);
        Evidence p{}, e{};
        if (!directory_owner(parent, p) || !record_evidence(*r, e) || !charge())
            return Outcome::unknown;
        FILE_DISPOSITION_INFO info{};
        info.DeleteFile = TRUE;
        const BOOL ok =
            SetFileInformationByHandle(native_handle(h), FileDispositionInfo, &info, static_cast<DWORD>(sizeof(info)));
        // A TRUE mark receipt immediately prohibits every native primitive
        // except the exact retained stage's one close.
        if (!policy_.finish_erase(ok != FALSE))
            return hold(HoldReason::erase);
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome close(Handle h) noexcept override {
        const auto* r = held_record(h);
        if (!active() || r == nullptr)
            return hold(HoldReason::sequence);
        const bool marked = policy_.mark_close_pending();
        if (marked) {
            if (r->role != policy::Role::stage)
                return hold(HoldReason::sequence);
        } else {
            Evidence e{};
            if (!record_evidence(*r, e))
                return Outcome::unknown;
        }
        // Marked stage consumes the exact premark identity/name evidence;
        // no native query or use is permitted before its one CloseHandle.
        // The Policy records retirement in the exact slot before CloseHandle.
        if (!policy_.begin_close(h) || !charge())
            return hold(HoldReason::close);
        const BOOL ok = CloseHandle(native_handle(h));
        if (!policy_.finish_close(ok != FALSE))
            return hold(HoldReason::close);
        return Outcome::known_ok;
    }

  private:
    const Plan& plan_;
    policy::Policy policy_;
    const std::atomic_bool* stop_{};
    alignas(FILE_ID_EXTD_DIR_INFO) std::array<raw::Byte, records::directory_bytes> directory_{};
    alignas(FILE_STREAM_INFO) std::array<raw::Byte, records::stream_bytes> stream_{};
    Diagnostic diagnostic_{};
    bool admitted_{}, poisoned_{}, source_ntfs_{}, destination_ntfs_{};

    [[nodiscard]] bool active() const noexcept {
        return admitted_ && !poisoned();
    }
    [[nodiscard]] Outcome hold(HoldReason r) noexcept {
        if (diagnostic_.reason == HoldReason::none)
            diagnostic_.reason = r;
        poisoned_ = true;
        return Outcome::unknown;
    }
    [[nodiscard]] Observed observed_hold(HoldReason r) noexcept {
        static_cast<void>(hold(r));
        return {};
    }
    [[nodiscard]] Named named_hold(HoldReason r) noexcept {
        static_cast<void>(hold(r));
        return {};
    }
    [[nodiscard]] Count count_hold(HoldReason r) noexcept {
        static_cast<void>(hold(r));
        return {};
    }
    [[nodiscard]] bool refuse(HoldReason r) noexcept {
        static_cast<void>(hold(r));
        return false;
    }
    [[nodiscard]] bool charge() noexcept {
        if (!active() || !policy_.charge())
            return refuse(HoldReason::primitive_cap);
        return true;
    }
    void retain_error(HoldReason r, std::uint32_t error) noexcept {
        if (diagnostic_.reason == HoldReason::none) {
            diagnostic_.reason = r;
            diagnostic_.native_error = true;
            diagnostic_.error = error;
        }
    }
    [[nodiscard]] bool borrowed(Handle h) const noexcept {
        return h == plan_.source().lease || h == plan_.destination().lease;
    }
    [[nodiscard]] const policy::Record* held_record(Handle h) const noexcept {
        if (!active() || !policy::raw_valid(h) || borrowed(h))
            return nullptr;
        for (std::size_t i = 0U; i < policy_.used_slots(); ++i) {
            const auto* r = policy_.slot(i);
            if (r != nullptr && r->life == policy::SlotState::held && r->raw == h)
                return r;
        }
        return nullptr;
    }
    [[nodiscard]] bool check_ntfs(Handle h) noexcept {
        std::array<wchar_t, 16U> fs{};
        DWORD serial = 0U, max_component = 0U, flags = 0U;
        if (!charge() || GetVolumeInformationByHandleW(native_handle(h), nullptr, 0U, &serial, &max_component, &flags,
                                                       fs.data(), static_cast<DWORD>(fs.size())) == FALSE)
            return refuse(HoldReason::parent);
        // No equation between this serial32 and FILE_ID_INFO volume64.
        return (fs[0] == L'N' && fs[1] == L'T' && fs[2] == L'F' && fs[3] == L'S' && fs[4] == L'\0' &&
                max_component >= raw::max_segment) ||
               refuse(HoldReason::parent);
    }
    template <class T> [[nodiscard]] bool query(Handle h, FILE_INFO_BY_HANDLE_CLASS cls, T& out) noexcept {
        static_assert(sizeof(T) <= std::numeric_limits<DWORD>::max());
        return (charge() &&
                GetFileInformationByHandleEx(native_handle(h), cls, &out, static_cast<DWORD>(sizeof(T))) != FALSE) ||
               refuse(HoldReason::metadata);
    }
    [[nodiscard]] bool stream_shape(Handle h, Kind kind, std::size_t extent) noexcept {
        stream_.fill(raw::Byte{});
        if (!charge())
            return false;
        const BOOL ok = GetFileInformationByHandleEx(native_handle(h), FileStreamInfo, stream_.data(),
                                                     static_cast<DWORD>(stream_.size()));
        if (ok != FALSE)
            return records::stream_ok(kind, extent, records::StreamReceipt::buffer, stream_) ||
                   refuse(HoldReason::stream);
        if (!charge())
            return false;
        const auto error = static_cast<std::uint32_t>(GetLastError());
        if (error == ERROR_HANDLE_EOF && records::stream_ok(kind, extent, records::StreamReceipt::no_streams, {}))
            return true;
        retain_error(HoldReason::stream, error);
        return refuse(HoldReason::stream);
    }
    [[nodiscard]] bool native_evidence(Handle h, Evidence& out) noexcept {
        if (!active() || policy_.mark_close_pending() || !policy::raw_valid(h) || !charge() ||
            GetFileType(native_handle(h)) != FILE_TYPE_DISK)
            return refuse(HoldReason::metadata);
        FILE_ID_INFO id{};
        FILE_STANDARD_INFO normal{};
        FILE_ATTRIBUTE_TAG_INFO attr{};
        if (!query(h, FileIdInfo, id) || !query(h, FileStandardInfo, normal) || !query(h, FileAttributeTagInfo, attr))
            return false;
        const auto ident = file_id(static_cast<std::uint64_t>(id.VolumeSerialNumber), id.FileId);
        const Kind kind = (attr.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U ? Kind::directory : Kind::regular;
        if (!valid_identity(ident) || ident.volume != plan_.source().identity.volume ||
            (attr.FileAttributes & ~records::ordinary_attributes) != 0U || attr.ReparseTag != 0U ||
            (normal.Directory != FALSE) != (kind == Kind::directory) || normal.EndOfFile.QuadPart < 0 ||
            normal.DeletePending != FALSE || normal.NumberOfLinks == 0U ||
            (kind == Kind::regular &&
             (normal.NumberOfLinks != 1U || static_cast<std::uint64_t>(normal.EndOfFile.QuadPart) > raw::max_complete)))
            return refuse(HoldReason::metadata);
        const auto extent = kind == Kind::directory ? 0U : static_cast<std::size_t>(normal.EndOfFile.QuadPart);
        if (!stream_shape(h, kind, extent))
            return false;
        out = {ident, kind, extent, static_cast<std::uint32_t>(normal.NumberOfLinks), true, true, true};
        return true;
    }
    [[nodiscard]] bool record_evidence(const policy::Record& r, Evidence& e) noexcept {
        const auto kind = r.role == policy::Role::source_directory ? Kind::directory : Kind::regular;
        return (native_evidence(r.raw, e) && e.id == r.id && e.kind == kind && e.extent == r.extent) ||
               refuse(HoldReason::metadata);
    }
    [[nodiscard]] bool directory_owner(Handle h, Evidence& e) noexcept {
        if (borrowed(h)) {
            const auto& root = h == plan_.source().lease ? plan_.source() : plan_.destination();
            if (!native_evidence(h, e) || e.id != root.identity || e.kind != Kind::directory)
                return refuse(HoldReason::parent);
            auto& checked = h == plan_.source().lease ? source_ntfs_ : destination_ntfs_;
            if (!checked) {
                if (!check_ntfs(h))
                    return false;
                checked = true;
                if (plan_.source().lease == plan_.destination().lease) {
                    source_ntfs_ = true;
                    destination_ntfs_ = true;
                }
            }
            return true;
        }
        const auto* r = held_record(h);
        return (r != nullptr && r->role == policy::Role::source_directory && record_evidence(*r, e)) ||
               refuse(HoldReason::parent);
    }
    [[nodiscard]] bool scan_directory(Handle parent, records::Census& census) noexcept {
        for (std::size_t i = 0U; i <= records::batch_cap; ++i) {
            directory_.fill(raw::Byte{});
            const auto cls = i == 0U ? FileIdExtdDirectoryRestartInfo : FileIdExtdDirectoryInfo;
            if (!charge())
                return false;
            const BOOL ok = GetFileInformationByHandleEx(native_handle(parent), cls, directory_.data(),
                                                         static_cast<DWORD>(directory_.size()));
            if (ok != FALSE) {
                if (!census.batch(directory_))
                    return refuse(HoldReason::directory);
                continue;
            }
            if (!charge())
                return false;
            const auto error = static_cast<std::uint32_t>(GetLastError());
            if (error == ERROR_NO_MORE_FILES && census.finish(true))
                return true;
            retain_error(HoldReason::directory, error);
            return refuse(HoldReason::directory);
        }
        return refuse(HoldReason::directory);
    }
    [[nodiscard]] bool position(Handle h, std::size_t offset) noexcept {
        if (offset > raw::max_complete)
            return refuse(HoldReason::seek);
        LARGE_INTEGER distance{}, actual{};
        distance.QuadPart = static_cast<LONGLONG>(offset);
        return (charge() && SetFilePointerEx(native_handle(h), distance, &actual, FILE_BEGIN) != FALSE &&
                actual.QuadPart == distance.QuadPart) ||
               refuse(HoldReason::seek);
    }
    [[nodiscard]] static std::array<wchar_t, raw::max_segment + 1U> wide_leaf(std::string_view leaf) noexcept {
        std::array<wchar_t, raw::max_segment + 1U> out{};
        if (!records::leaf_ok(leaf))
            return out;
        for (std::size_t i = 0U; i < leaf.size(); ++i)
            out[i] = static_cast<wchar_t>(static_cast<unsigned char>(leaf[i]));
        return out;
    }
    [[nodiscard]] Outcome relative_open(Handle parent, std::string_view leaf, ACCESS_MASK access, ULONG share,
                                        bool create, bool transient, Handle& out) noexcept {
        if (out != 0U || !records::leaf_ok(leaf) || !charge())
            return hold(HoldReason::sequence);
        auto wide = wide_leaf(leaf);
        UNICODE_STRING name{};
        name.Length = static_cast<USHORT>(leaf.size() * sizeof(wchar_t));
        name.MaximumLength = static_cast<USHORT>(name.Length + sizeof(wchar_t));
        name.Buffer = wide.data();
        OBJECT_ATTRIBUTES attrs{};
        attrs.Length = static_cast<ULONG>(sizeof(attrs));
        attrs.RootDirectory = native_handle(parent);
        attrs.ObjectName = &name;
        attrs.Attributes = OBJ_CASE_INSENSITIVE;
        IO_STATUS_BLOCK receipt{};
        receipt.Status = static_cast<NTSTATUS>(-1);
        receipt.Information = std::numeric_limits<ULONG_PTR>::max();
        HANDLE returned = nullptr;
        const ULONG options =
            FILE_SYNCHRONOUS_IO_NONALERT | (create ? FILE_NON_DIRECTORY_FILE : FILE_OPEN_REPARSE_POINT);
        const auto status =
            NtCreateFile(&returned, access, &attrs, &receipt, nullptr, create ? FILE_ATTRIBUTE_NORMAL : 0U, share,
                         create ? FILE_CREATE : FILE_OPEN, options, nullptr, 0U);
        // Capture the raw return into caller and preallocated policy custody
        // before any status validation, further query, close or successor.
        out = opaque_handle(returned);
        const policy::OpenReceipt r{static_cast<std::uint32_t>(status), static_cast<std::uint32_t>(receipt.Status),
                                    static_cast<std::uint64_t>(receipt.Information)};
        const auto outcome = transient ? policy_.capture_probe(out, r) : policy_.capture_acquisition(out, r);
        if (outcome == Outcome::unknown) {
            if (diagnostic_.reason == HoldReason::none) {
                diagnostic_.reason = HoldReason::open_receipt;
                diagnostic_.native_open_receipt = true;
                diagnostic_.open = r;
            }
            return hold(HoldReason::open_receipt);
        }
        return outcome;
    }
};
}  // namespace flitzzip::clean_raw_v1_create::native_shape::win32

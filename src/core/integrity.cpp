#include "core/integrity.hpp"

#include "core/path_text.hpp"
#include "core/resource_limits.hpp"
#include "core/result.hpp"
#include "core/sha256_provider.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <span>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

namespace flitzzip {

#ifdef _WIN32
// Purpose: Open the fixed native SHA-256 algorithm; inputs: null handle; outputs: owned CNG reference or failure.
bool integrity_detail::CngSha256Provider::open_algorithm(void*& algorithm) const noexcept {
    return BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0;
}

// Purpose: Read native object storage requirements; inputs: algorithm; outputs: byte count and CNG success status.
bool integrity_detail::CngSha256Provider::object_length(void* algorithm, std::uint32_t& bytes) const noexcept {
    ULONG count = 0;
    ULONG written = 0;
    const auto status = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&count),
                                          sizeof(count), &written, 0);
    bytes = count;
    return status == 0;
}

// Purpose: Create a native hash; inputs: live algorithm and bounded retained storage; outputs: real CNG reference.
bool integrity_detail::CngSha256Provider::create_hash(void* algorithm, void*& hash,
                                                      std::span<std::byte> object) const noexcept {
    return BCryptCreateHash(algorithm, &hash, reinterpret_cast<PUCHAR>(object.data()),
                            static_cast<ULONG>(object.size()), nullptr, 0, 0) == 0;
}

// Purpose: Forward a bounded immutable chunk; inputs: live hash and borrowed bytes; outputs: native update result.
bool integrity_detail::CngSha256Provider::update_hash(void* hash, std::span<const std::byte> bytes) const noexcept {
    return BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<std::byte*>(bytes.data())),
                          static_cast<ULONG>(bytes.size()), 0) == 0;
}

// Purpose: Read the native SHA-256 digest; inputs: hash and exact output extent; outputs: 32 bytes or failure.
bool integrity_detail::CngSha256Provider::finish_hash(void* hash, std::span<std::byte, 32> digest) const noexcept {
    return BCryptFinishHash(hash, reinterpret_cast<PUCHAR>(digest.data()), static_cast<ULONG>(digest.size()), 0) == 0;
}

// Purpose: Release native hash ownership; inputs: live hash; outputs: actual destruction status without throwing.
bool integrity_detail::CngSha256Provider::destroy_hash(void* hash) const noexcept {
    return BCryptDestroyHash(hash) == 0;
}

// Purpose: Release native algorithm ownership; inputs: live provider without hashes; outputs: native close status.
bool integrity_detail::CngSha256Provider::close_algorithm(void* algorithm) const noexcept {
    return BCryptCloseAlgorithmProvider(algorithm, 0) == 0;
}
#endif

namespace {

constexpr std::size_t kIntegrityBufferBytes = 1024U * 1024U;
constexpr auto kIntegrityTimeLimit = std::chrono::minutes(30);

#ifdef _WIN32

class Sha256Hasher {
  public:
    // Purpose: Open one Windows CNG SHA-256 hash context.
    // Inputs: None; the native provider is owned by this context.
    // Outputs: Owns the provider, hash handle, and object buffer until destruction.
    Sha256Hasher() : provider_(native_provider_) {
        initialize();
    }

    // Purpose: Open one context through an explicit dependency boundary.
    // Inputs: Provider outlives this hasher and returns real successful acquisitions.
    // Outputs: Owns all native resources or releases partial construction before propagating failure.
    explicit Sha256Hasher(const integrity_detail::CngSha256Provider& provider) : provider_(provider) {
        initialize();
    }

    Sha256Hasher(const Sha256Hasher&) = delete;
    Sha256Hasher& operator=(const Sha256Hasher&) = delete;

    // Purpose: Release CNG hash resources.
    // Inputs: None.
    // Outputs: Closes handles if they were opened.
    ~Sha256Hasher() {
        close_handles();
    }

    // Purpose: Close any opened CNG handles.
    // Inputs: None.
    // Outputs: Releases hash and provider handles exactly once.
    void close_handles() noexcept {
        if (hash_ != nullptr) {
            static_cast<void>(provider_.destroy_hash(hash_));
            hash_ = nullptr;
        }
        if (algorithm_ != nullptr) {
            static_cast<void>(provider_.close_algorithm(algorithm_));
            algorithm_ = nullptr;
        }
    }

    // Purpose: Add raw bytes to the SHA-256 stream.
    // Inputs: `bytes` is the next contiguous payload range.
    // Outputs: Mutates the CNG hash state or throws when CNG rejects the update.
    void update(std::span<const std::byte> bytes) {
        if (bytes.empty()) {
            return;
        }
        if (!provider_.update_hash(hash_, bytes)) {
            throw ArchiveError("Windows SHA-256 update failed");
        }
    }

    // Purpose: Finalize the SHA-256 stream as lowercase hexadecimal text.
    // Inputs: None.
    // Outputs: Returns the 64-character digest or throws when CNG finalization fails.
    [[nodiscard]] std::string finish_hex() {
        std::array<std::byte, 32> digest{};
        if (!provider_.finish_hash(hash_, digest)) {
            throw ArchiveError("Windows SHA-256 finalize failed");
        }
        std::ostringstream hex;
        hex << std::hex << std::setfill('0');
        for (const auto byte : digest) {
            hex << std::setw(2) << static_cast<unsigned int>(byte);
        }
        return hex.str();
    }

  private:
    // Purpose: Acquire algorithm, storage and hash in ownership order.
    // Inputs: The retained provider; initially empty native owners. Outputs: Complete context or cleaned failure.
    void initialize() {
        try {
            if (!provider_.open_algorithm(algorithm_)) {
                throw ArchiveError("cannot open Windows SHA-256 provider");
            }
            std::uint32_t object_len = 0;
            if (!provider_.object_length(algorithm_, object_len)) {
                throw ArchiveError("cannot query Windows SHA-256 object length");
            }
            object_.resize(object_len);
            if (!provider_.create_hash(algorithm_, hash_, std::as_writable_bytes(std::span(object_)))) {
                throw ArchiveError("cannot create Windows SHA-256 hash");
            }
        } catch (...) {
            close_handles();
            throw;
        }
    }

    integrity_detail::CngSha256Provider native_provider_;
    const integrity_detail::CngSha256Provider& provider_;
    BCRYPT_ALG_HANDLE algorithm_ = nullptr;
    BCRYPT_HASH_HANDLE hash_ = nullptr;
    std::vector<UCHAR> object_;
};

// Purpose: Hash a complete snapshot using provider-sized bounded chunks.
// Inputs: Live hasher and immutable borrowed bytes. Outputs: Exact SHA-256 text or the original provider failure.
std::string hash_snapshot(Sha256Hasher& hasher, std::span<const std::byte> bytes) {
    for (std::size_t offset = 0; offset < bytes.size();) {
        const auto count = std::min(kIntegrityBufferBytes, bytes.size() - offset);
        hasher.update(bytes.subspan(offset, count));
        offset += count;
    }
    return hasher.finish_hex();
}

// Purpose: Feed UTF-8 metadata text into a SHA-256 stream.
// Inputs: `hasher` is the mutable hash context and `text` is already UTF-8 compatible metadata.
// Outputs: Mutates the hash state.
void update_text(Sha256Hasher& hasher, std::string_view text) {
    hasher.update(std::as_bytes(std::span<const char>(text.data(), text.size())));
}

class IntegrityHandle {
  public:
    explicit IntegrityHandle(HANDLE handle = INVALID_HANDLE_VALUE) noexcept : handle_(handle) {}
    IntegrityHandle(const IntegrityHandle&) = delete;
    IntegrityHandle& operator=(const IntegrityHandle&) = delete;

    // Purpose: Transfer an opened no-follow integrity object without closing it.
    // Inputs: `other` relinquishes handle ownership.
    // Outputs: This object owns the handle and `other` becomes invalid.
    IntegrityHandle(IntegrityHandle&& other) noexcept : handle_(other.handle_) {
        other.handle_ = INVALID_HANDLE_VALUE;
    }

    // Purpose: Replace this handle with another move-owned integrity object.
    // Inputs: `other` relinquishes handle ownership.
    // Outputs: Closes any previous handle and leaves `other` invalid.
    IntegrityHandle& operator=(IntegrityHandle&& other) noexcept {
        if (this != &other) {
            close();
            handle_ = other.handle_;
            other.handle_ = INVALID_HANDLE_VALUE;
        }
        return *this;
    }

    // Purpose: Close one no-follow file or directory handle.
    // Inputs: Uses the currently owned handle.
    // Outputs: Releases the OS object exactly once without throwing.
    ~IntegrityHandle() {
        close();
    }

    // Purpose: Expose the exact opened object to metadata and read APIs.
    // Inputs: None.
    // Outputs: Returns a borrowed valid handle.
    [[nodiscard]] HANDLE get() const noexcept {
        return handle_;
    }

  private:
    // Purpose: Close the owned object if valid.
    // Inputs: Uses `handle_`.
    // Outputs: Invalidates this owner without throwing.
    void close() noexcept {
        if (handle_ != INVALID_HANDLE_VALUE && handle_ != nullptr) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
    }

    HANDLE handle_ = INVALID_HANDLE_VALUE;
};

struct IntegrityObjectState {
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
    DWORD attributes = 0;
};

struct IntegrityObject {
    IntegrityHandle handle;
    IntegrityObjectState state;
};

// Purpose: Snapshot identity, size, timestamps, and type from one already-opened filesystem object.
// Inputs: `handle` was opened without following a reparse point.
// Outputs: Returns exact handle-bound metadata or throws for reparses, unsupported types, or API failure.
IntegrityObjectState query_integrity_object_state(HANDLE handle) {
    IntegrityObjectState state;
    FILE_ATTRIBUTE_TAG_INFO tag{};
    if (GetFileInformationByHandleEx(handle, FileIdInfo, &state.id, sizeof(state.id)) == 0 ||
        GetFileInformationByHandleEx(handle, FileBasicInfo, &state.basic, sizeof(state.basic)) == 0 ||
        GetFileInformationByHandleEx(handle, FileStandardInfo, &state.standard, sizeof(state.standard)) == 0 ||
        GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &tag, sizeof(tag)) == 0) {
        throw ArchiveError("cannot inspect integrity target through its open handle");
    }
    state.attributes = tag.FileAttributes;
    if ((state.attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U || state.standard.DeletePending != FALSE ||
        state.standard.EndOfFile.QuadPart < 0) {
        throw SecurityError("SHA-256 integrity hashing rejects reparse or deleting objects");
    }
    return state;
}

// Purpose: Open and lock one exact file or directory without following reparses or permitting mutation/delete sharing.
// Inputs: `path` is an absolute or caller-selected existing filesystem path.
// Outputs: Returns an owned handle and initial identity snapshot, or throws without traversing an unsafe object.
IntegrityObject open_integrity_object(const std::filesystem::path& path) {
    const auto handle =
        CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        throw ArchiveError("cannot open and lock integrity target: " + path_diagnostic_utf8(path));
    }
    IntegrityHandle owner(handle);
    return IntegrityObject{.handle = std::move(owner), .state = query_integrity_object_state(handle)};
}

// Purpose: Compare two snapshots from the same open integrity handle.
// Inputs: `before` and `after` bracket enumeration or payload hashing.
// Outputs: Returns true only when identity, size, write time, and attributes remained unchanged.
bool integrity_state_matches(const IntegrityObjectState& before, const IntegrityObjectState& after) {
    return before.id.VolumeSerialNumber == after.id.VolumeSerialNumber &&
           std::memcmp(before.id.FileId.Identifier, after.id.FileId.Identifier, sizeof(before.id.FileId.Identifier)) ==
               0 &&
           before.standard.EndOfFile.QuadPart == after.standard.EndOfFile.QuadPart &&
           before.basic.LastWriteTime.QuadPart == after.basic.LastWriteTime.QuadPart &&
           before.attributes == after.attributes;
}

#endif

#ifdef _WIN32

struct IntegrityBudget {
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    std::uint64_t entries = 0;
    std::uint64_t path_bytes = 0;
    std::uint64_t content_bytes = 0;

    // Purpose: Charge one discovered tree entry and its retained path metadata.
    // Inputs: `path_size` is the UTF-8 relative key length.
    // Outputs: Updates cumulative counters or throws at entry, path, or elapsed-time limits.
    void charge_entry(std::size_t path_size) {
        if (++entries > kMaxArchiveEntries || path_size > kMaxArchivePathBytes ||
            path_bytes > kMaxArchivePathMetadataBytes - path_size) {
            throw ArchiveError("SHA-256 tree metadata exceeds FlitzZip resource limits");
        }
        path_bytes += path_size;
        check_time();
    }

    // Purpose: Charge file bytes before feeding them to the integrity hash.
    // Inputs: `bytes` is the next successful handle-bound read length.
    // Outputs: Updates cumulative content work or throws above the global output budget.
    void charge_content(std::uint64_t bytes) {
        if (bytes > kMaxExtractedOutputBytes || content_bytes > kMaxExtractedOutputBytes - bytes) {
            throw ArchiveError("SHA-256 content work exceeds FlitzZip resource limits");
        }
        content_bytes += bytes;
        check_time();
    }

    // Purpose: Enforce the cumulative wall-time bound for one hash operation.
    // Inputs: Uses the construction timestamp.
    // Outputs: Throws when hashing exceeds the fixed product time limit.
    void check_time() const {
        if (std::chrono::steady_clock::now() - started > kIntegrityTimeLimit) {
            throw ArchiveError("SHA-256 hashing exceeded the FlitzZip time limit");
        }
    }
};

// Purpose: Convert a path under a directory root to a stable lexical UTF-8 slash-separated key.
// Inputs: `root` is the ordinary lexical root and `path` is an extended I/O path for a descendant.
// Outputs: Returns a deterministic relative path without filesystem resolution or throws for escape/size violations.
std::string relative_integrity_key(const std::filesystem::path& root, const std::filesystem::path& path) {
    const auto relative = windows_regular_path(path).lexically_relative(root);
    if (relative.empty() || relative.is_absolute()) {
        throw ArchiveError("cannot compute relative integrity path: " + path_diagnostic_utf8(path));
    }
    for (const auto& component : relative) {
        if (component == L"..") {
            throw SecurityError("integrity path escaped the selected directory");
        }
    }
    const auto utf8 = relative.generic_u8string();
    return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

// Purpose: Stream one exact locked regular file handle into a SHA-256 context.
// Inputs: `hasher` receives bytes, `object` owns the locked file, and `result` and `budget` receive counters.
// `buffer` is mutable scratch storage reused across files. The optional `checkpoint` runs before each read.
// Outputs: Hashes only bytes returned by each read. Throws on cancellation, file changes, failures, or work limits.
void hash_regular_file_contents(Sha256Hasher& hasher, IntegrityObject& object, IntegrityResult& result,
                                IntegrityBudget& budget, std::vector<std::byte>& buffer,
                                const ProgressCheckpoint& checkpoint = {}) {
    if ((object.state.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) {
        throw ArchiveError("hash target is not a regular file");
    }
    buffer.resize(kIntegrityBufferBytes);
    std::uint64_t read_total = 0;
    while (true) {
        if (checkpoint) {
            checkpoint();
        }
        DWORD count = 0;
        if (ReadFile(object.handle.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr) == 0) {
            throw ArchiveError("cannot read complete hash target through its locked handle");
        }
        if (count == 0U) {
            break;
        }
        budget.charge_content(count);
        hasher.update(std::span<const std::byte>(buffer.data(), count));
        read_total += count;
    }
    const auto after = query_integrity_object_state(object.handle.get());
    if (!integrity_state_matches(object.state, after) ||
        read_total != static_cast<std::uint64_t>(object.state.standard.EndOfFile.QuadPart)) {
        throw SecurityError("hash target changed while its integrity digest was computed");
    }
    result.bytes_hashed += read_total;
}

// Purpose: Add one unambiguous tree metadata record to the directory hash.
// Inputs: `hasher`, `record_type`, `relative_path`, and optional `size` describe one directory-tree entry.
// Outputs: Mutates the hash state without reading file payload bytes.
void update_tree_record(Sha256Hasher& hasher, std::string_view record_type, std::string_view relative_path,
                        std::uint64_t size = 0) {
    update_text(hasher, record_type);
    update_text(hasher, std::string_view{"\0", 1});
    update_text(hasher, relative_path);
    update_text(hasher, std::string_view{"\0", 1});
    update_text(hasher, std::to_string(size));
    update_text(hasher, std::string_view{"\0", 1});
}

struct IntegrityChild {
    std::filesystem::path path;
    std::string relative_path;
};

// Purpose: Enumerate and sort direct children while the exact directory remains locked against replacement.
// Inputs: `root` is the lexical base for keys, `directory` is an extended I/O path, and `budget` records work.
// Outputs: Returns deterministic child records or throws on enumeration, fanout, metadata, or time limits.
std::vector<IntegrityChild> enumerate_integrity_children(const std::filesystem::path& root,
                                                         const std::filesystem::path& directory,
                                                         IntegrityBudget& budget) {
    std::error_code error;
    std::vector<IntegrityChild> children;
    for (std::filesystem::directory_iterator iterator(directory, error), end; !error && iterator != end;
         iterator.increment(error)) {
        if (children.size() >= kMaxArchiveEntries) {
            throw ArchiveError("SHA-256 directory fanout exceeds FlitzZip resource limits");
        }
        auto relative = relative_integrity_key(root, iterator->path());
        budget.charge_entry(relative.size());
        children.push_back(IntegrityChild{.path = iterator->path(), .relative_path = std::move(relative)});
    }
    if (error) {
        throw ArchiveError("cannot enumerate complete integrity directory: " + error.message());
    }
    std::ranges::sort(children,
                      [](const auto& left, const auto& right) { return left.relative_path < right.relative_path; });
    return children;
}

struct IntegrityDirectoryFrame {
    std::filesystem::path path;
    IntegrityObject object;
    std::vector<IntegrityChild> children;
    std::size_t next_child = 0;
    std::uint32_t depth = 0;
};

// Purpose: Iteratively hash a directory tree while retaining one immutable no-follow handle per active depth.
// Inputs: `hasher`, normalized `root`, root `object`, `result`, and `budget` describe one bounded operation.
// Outputs: Mutates the tree digest/counters and rejects reparses, races, unsupported objects, or excess work.
void hash_directory_tree(Sha256Hasher& hasher, const std::filesystem::path& root, IntegrityObject root_object,
                         IntegrityResult& result, IntegrityBudget& budget) {
    std::vector<std::byte> buffer;
    std::vector<IntegrityDirectoryFrame> frames;
    const auto lexical_root = windows_regular_path(root);
    auto root_children = enumerate_integrity_children(lexical_root, root, budget);
    frames.push_back(IntegrityDirectoryFrame{
        .path = root,
        .object = std::move(root_object),
        .children = std::move(root_children),
        .next_child = 0,
        .depth = 0,
    });
    while (!frames.empty()) {
        auto& frame = frames.back();
        if (frame.next_child >= frame.children.size()) {
            const auto after = query_integrity_object_state(frame.object.handle.get());
            if (!integrity_state_matches(frame.object.state, after)) {
                throw SecurityError("integrity directory changed while it was enumerated");
            }
            frames.pop_back();
            continue;
        }
        const auto child = frame.children[frame.next_child++];
        auto object = open_integrity_object(child.path);
        const bool directory = (object.state.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U;
        if (directory) {
            const auto depth = frame.depth + 1U;
            if (depth > kMaxArchivePathComponents) {
                throw ArchiveError("SHA-256 directory depth exceeds FlitzZip resource limits");
            }
            update_tree_record(hasher, "D", child.relative_path);
            ++result.directories_hashed;
            auto children = enumerate_integrity_children(lexical_root, child.path, budget);
            frames.push_back(IntegrityDirectoryFrame{
                .path = child.path,
                .object = std::move(object),
                .children = std::move(children),
                .next_child = 0,
                .depth = depth,
            });
        } else {
            const auto size = static_cast<std::uint64_t>(object.state.standard.EndOfFile.QuadPart);
            update_tree_record(hasher, "F", child.relative_path, size);
            hash_regular_file_contents(hasher, object, result, budget, buffer);
            ++result.files_hashed;
        }
    }
}

// Purpose: Hash one regular file with standard SHA-256 semantics.
// Inputs: `object` is an open, locked regular file. The optional `checkpoint` runs before each read.
// Outputs: Returns the digest and counters. Throws on cancellation or when the target cannot be read completely.
IntegrityResult hash_regular_file(IntegrityObject object, const ProgressCheckpoint& checkpoint = {}) {
    Sha256Hasher hasher;
    IntegrityBudget budget;
    IntegrityResult result{.attempted = true, .algorithm = "SHA-256", .target = "file"};
    std::vector<std::byte> buffer;
    hash_regular_file_contents(hasher, object, result, budget, buffer, checkpoint);
    result.files_hashed = 1;
    result.hex_digest = hasher.finish_hex();
    return result;
}

// Purpose: Hash one directory tree with FlitzZip's deterministic SHA-256 tree contract.
// Inputs: `path` is an existing directory.
// Outputs: Returns digest and counters; throws when any entry is unsafe, unreadable, or unsupported.
IntegrityResult hash_directory(const std::filesystem::path& path, IntegrityObject object) {
    Sha256Hasher hasher;
    IntegrityBudget budget;
    IntegrityResult result{.attempted = true, .algorithm = "SHA-256", .target = "directory"};
    update_text(hasher, "FLITZZIP-DIRECTORY-SHA256");
    update_text(hasher, std::string_view{"\0v1\0", 4});
    result.directories_hashed = 1;
    hash_directory_tree(hasher, path, std::move(object), result, budget);
    result.hex_digest = hasher.finish_hex();
    return result;
}

#endif

}  // namespace

// Purpose: Compute SHA-256 over the exact borrowed snapshot with bounded provider updates.
// Inputs: Immutable bytes, including empty input; no filesystem access occurs.
// Outputs: Returns lowercase hexadecimal or throws ArchiveError; all CNG resources are released.
std::string sha256_bytes(std::span<const std::byte> bytes) {
#ifndef _WIN32
    static_cast<void>(bytes);
    throw ArchiveError("SHA-256 integrity hashing is currently implemented through Windows CNG");
#else
    Sha256Hasher hasher;
    return hash_snapshot(hasher, bytes);
#endif
}

#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
namespace {
// A malformed acquisition or unconfirmed destroy may leave provider-owned
// state live. Stop subsequent admissions in this separate candidate helper;
// do not retry an uncertain release, close the predefined algorithm handle,
// or infer that the old generic hasher adopted the same lifetime policy.
std::atomic<bool> checked_sha256_retirement_unknown{false};
void require_checked_sha256_available() {
    if (checked_sha256_retirement_unknown.load(std::memory_order_acquire))
        throw ArchiveError("checked SHA-256 provider retirement is unknown");
}
}  // namespace

CheckedSha256Stream::CheckedSha256Stream(std::uint64_t expected)
    : CheckedSha256Stream(expected, ExtentKind::Nonempty) {}

CheckedSha256Stream::CheckedSha256Stream(std::uint64_t expected, ExtentKind kind) : expected_(expected) {
    if ((kind == ExtentKind::Nonempty && (expected_ == 0U || expected_ > kCheckedSha256Maximum)) ||
        (kind == ExtentKind::EmptyOnly && expected_ != 0U))
        throw ArchiveError("checked SHA-256 extent exceeds the candidate profile");
    require_checked_sha256_available();
    // Windows 10+ fixed SHA-256 algorithm pseudo-handle, no owned algorithm
    // provider. Null object buffer and zero extent request OS-owned storage.
    BCRYPT_HASH_HANDLE acquired = nullptr;
    const auto status = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &acquired, nullptr, 0U, nullptr, 0U, 0U);
    if (status != 0 || acquired == nullptr) {
        if (acquired != nullptr || status == 0)
            checked_sha256_retirement_unknown.store(true, std::memory_order_release);
        throw ArchiveError("checked SHA-256 acquisition refused");
    }
    hash_ = acquired;
}
CheckedSha256Stream::~CheckedSha256Stream() noexcept {
    if (hash_ != nullptr)
        static_cast<void>(retire());
}
bool CheckedSha256Stream::retire() noexcept {
    if (hash_ == nullptr)
        return false;
    const auto handle = std::exchange(hash_, nullptr);
    if (BCryptDestroyHash(handle) != 0) {
        checked_sha256_retirement_unknown.store(true, std::memory_order_release);
        return false;
    }
    return true;
}
[[noreturn]] void CheckedSha256Stream::fail(const char* reason) {
    if (hash_ != nullptr)
        static_cast<void>(retire());
    throw ArchiveError(reason);
}
void CheckedSha256Stream::append(std::span<const std::byte> bytes) {
    require_checked_sha256_available();
    if (hash_ == nullptr || bytes.empty() || bytes.size() > kCheckedSha256Window || seen_ > expected_ ||
        bytes.size() > expected_ - seen_)
        fail("checked SHA-256 window or extent refused");
    if (BCryptHashData(hash_, reinterpret_cast<PUCHAR>(const_cast<std::byte*>(bytes.data())),
                       static_cast<ULONG>(bytes.size()), 0U) != 0)
        fail("checked SHA-256 update refused");
    seen_ += bytes.size();
}
CheckedSha256Digest CheckedSha256Stream::finish() {
    require_checked_sha256_available();
    if (hash_ == nullptr || seen_ != expected_)
        fail("checked SHA-256 incomplete input");
    CheckedSha256Digest digest{};
    if (BCryptFinishHash(hash_, reinterpret_cast<PUCHAR>(digest.data()), static_cast<ULONG>(digest.size()), 0U) != 0)
        fail("checked SHA-256 finish refused");
    if (!retire())
        throw ArchiveError("checked SHA-256 destruction unconfirmed");
    require_checked_sha256_available();
    return digest;
}
CheckedSha256Digest checked_sha256_bytes(std::span<const std::byte> bytes) {
    CheckedSha256Stream hash(bytes.size());
    for (std::size_t offset = 0U; offset < bytes.size();) {
        const auto count = std::min(kCheckedSha256Window, bytes.size() - offset);
        hash.append(bytes.subspan(offset, count));
        offset += count;
    }
    return hash.finish();
}

CheckedSha256Digest checked_empty_sha256() {
    constexpr CheckedSha256Digest expected{
        std::byte{0xe3U}, std::byte{0xb0U}, std::byte{0xc4U}, std::byte{0x42U}, std::byte{0x98U}, std::byte{0xfcU},
        std::byte{0x1cU}, std::byte{0x14U}, std::byte{0x9aU}, std::byte{0xfbU}, std::byte{0xf4U}, std::byte{0xc8U},
        std::byte{0x99U}, std::byte{0x6fU}, std::byte{0xb9U}, std::byte{0x24U}, std::byte{0x27U}, std::byte{0xaeU},
        std::byte{0x41U}, std::byte{0xe4U}, std::byte{0x64U}, std::byte{0x9bU}, std::byte{0x93U}, std::byte{0x4cU},
        std::byte{0xa4U}, std::byte{0x95U}, std::byte{0x99U}, std::byte{0x1bU}, std::byte{0x78U}, std::byte{0x52U},
        std::byte{0xb8U}, std::byte{0x55U}};
    // The only zero-extent construction is internal and never appends data.
    CheckedSha256Stream hash(0U, CheckedSha256Stream::ExtentKind::EmptyOnly);
    const auto digest = hash.finish();
    if (digest != expected)
        throw ArchiveError("checked empty SHA-256 digest mismatch");
    return digest;
}
#endif

#ifdef _WIN32
// Purpose: Exercise the canonical owning hash implementation through one explicit platform boundary.
// Inputs: Immutable snapshot and provider valid through completion. Outputs: Normal digest or cleaned failure.
std::string integrity_detail::sha256_bytes_with_provider(std::span<const std::byte> bytes,
                                                         const CngSha256Provider& provider) {
    Sha256Hasher hasher(provider);
    return hash_snapshot(hasher, bytes);
}
#endif

// Purpose: Optionally compute the standard SHA-256 digest for one regular file.
// Inputs: `path` is an existing regular file and `mode` selects disabled or SHA-256 hashing.
// Outputs: Returns digest and counters, or throws `ArchiveError` when the enabled target cannot be hashed.
IntegrityResult hash_file(const std::filesystem::path& path, IntegrityMode mode, const ProgressCheckpoint& checkpoint) {
    if (mode == IntegrityMode::Disabled) {
        return {};
    }
#ifndef _WIN32
    static_cast<void>(path);
    static_cast<void>(checkpoint);
    throw ArchiveError("SHA-256 integrity hashing is currently implemented through Windows CNG");
#else
    auto object = open_integrity_object(path);
    if ((object.state.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) {
        throw ArchiveError("hash target is not a regular file: " + path_diagnostic_utf8(path));
    }
    return hash_regular_file(std::move(object), checkpoint);
#endif
}

std::string normalize_expected_sha256(std::string digest) {
    constexpr std::string_view hexadecimal = "0123456789abcdefABCDEF";
    if (digest.size() != 64U || digest.find_first_not_of(hexadecimal) != std::string::npos) {
        throw ArchiveError("--expect-sha256 requires exactly 64 hexadecimal digits");
    }
    for (auto& digit : digest) {
        if (digit >= 'A' && digit <= 'F') {
            digit = static_cast<char>(digit + ('a' - 'A'));
        }
    }
    return digest;
}

IntegrityResult require_matching_sha256(const std::filesystem::path& path, std::string_view expected,
                                        const ProgressCheckpoint& checkpoint) {
    auto digest = hash_file(path, IntegrityMode::Sha256, checkpoint);
    if (digest.hex_digest != expected) {
        throw ArchiveError("archive SHA-256 does not match the expected digest");
    }
    return digest;
}

// Purpose: Optionally compute a standard file hash or deterministic directory-tree hash.
// Inputs: `path` is an existing regular file or directory and `mode` selects disabled or SHA-256 hashing.
// Outputs: Returns digest and file/tree counters, or throws `ArchiveError` for missing or unsupported targets.
IntegrityResult hash_path(const std::filesystem::path& path, IntegrityMode mode) {
    if (mode == IntegrityMode::Disabled) {
        return {};
    }
#ifndef _WIN32
    static_cast<void>(path);
    throw ArchiveError("SHA-256 integrity hashing is currently implemented through Windows CNG");
#else
    std::filesystem::path absolute;
    try {
        absolute = windows_api_path(path);
    } catch (const std::filesystem::filesystem_error& error) {
        throw ArchiveError("cannot resolve hash target: " + error.code().message());
    } catch (const std::invalid_argument& error) {
        throw ArchiveError("cannot resolve hash target: " + std::string(error.what()));
    }
    auto object = open_integrity_object(absolute);
    if ((object.state.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) {
        return hash_directory(absolute, std::move(object));
    }
    return hash_regular_file(std::move(object));
#endif
}

}  // namespace flitzzip

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace flitzzip {

struct SourceFileIdentity {
    std::uint64_t volume_serial = 0;
    std::array<std::uint8_t, 16> file_id{};
    std::uint64_t size = 0;
    std::int64_t last_write_time = 0;
    bool available = false;
};

struct ManifestEntry {
    std::filesystem::path source_path{};
    std::string archive_path{};
    bool directory = false;
    std::uint64_t size = 0;
    SourceFileIdentity identity{};
};

struct Manifest {
    std::vector<ManifestEntry> entries;
    std::uint64_t total_file_bytes = 0;
    std::uint64_t file_count = 0;
    std::uint64_t path_metadata_bytes = 0;
};

class ManifestSourceLockState;

class ManifestSourceLock {
  public:
    ManifestSourceLock() = default;
    explicit ManifestSourceLock(std::shared_ptr<ManifestSourceLockState> state) : state_(std::move(state)) {}

  private:
    friend class PinnedSourceFile;

    std::shared_ptr<ManifestSourceLockState> state_;
};

class PinnedSourceFile {
  public:
    PinnedSourceFile(const PinnedSourceFile&) = delete;
    PinnedSourceFile& operator=(const PinnedSourceFile&) = delete;
    PinnedSourceFile(PinnedSourceFile&&) noexcept = default;
    PinnedSourceFile& operator=(PinnedSourceFile&&) noexcept = default;

    // Purpose: Return the normalized path whose object and parent chain remain pinned.
    // Inputs: None.
    // Outputs: Returns a stable path reference without transferring the underlying lock.
    [[nodiscard]] const std::filesystem::path& path() const noexcept {
        return path_;
    }

    // Purpose: Return the file size captured from the pinned object handle.
    // Inputs: None.
    // Outputs: Returns the exact byte length verified when the source lock was acquired.
    [[nodiscard]] std::uint64_t size() const noexcept {
        return size_;
    }

    // Purpose: Retrieve the Windows modification time verified by this source session.
    // Inputs: None.
    // Outputs: Returns the captured FILETIME ticks, or zero when no Windows source identity is available.
    [[nodiscard]] std::uint64_t windows_modification_ticks() const noexcept;

    // Compare an observed regular target with this live source session. A missing target compares false.
    // On Windows, the final component is opened without following a reparse point. Other probe failures throw.
    [[nodiscard]] bool refers_to_same_file(const std::filesystem::path& target) const;

    // Windows-only exact reads on the already-held final ordinary source handle.
    // The caller must serialize this session (the native file position is shared).
    // Only private caller scratch is admissible; a failing read may dirty it.
    // No pathname payload reopen, fallback, partial count or asynchronous I/O.
    void require_held_source_current() const;
    [[nodiscard]] std::size_t exact_read_at(std::uint64_t offset, std::span<std::uint8_t> scratch) const;
#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    // Separate candidate-only empty EOF witness on the same held file.
    // Requires a positive-byte synchronous read with observed zero bytes.
    void require_held_empty_eof() const;
#endif

  private:
    friend PinnedSourceFile pin_source_file(const std::filesystem::path& path);

    // Purpose: Bind a normalized path and size to an already-acquired source lock.
    // Inputs: `path`, `size`, and `lock` describe the same verified regular-file object.
    // Outputs: Constructs an RAII source session that releases the lock on destruction.
    PinnedSourceFile(std::filesystem::path path, std::uint64_t size, ManifestSourceLock lock)
        : path_(std::move(path)), size_(size), lock_(std::move(lock)) {}

    std::filesystem::path path_;
    std::uint64_t size_ = 0;
    ManifestSourceLock lock_;
};

// Purpose: Convert filesystem sources into deterministic archive entries.
// Inputs: `sources` are user-selected files or directories; symlinks and unsupported file types are rejected.
// On Windows, a named folder can end in a path separator or a terminal dot component.
// Outputs: Returns sorted manifest metadata with normalized archive names; throws `ArchiveError` or `SecurityError` for
// invalid sources.
Manifest build_manifest(const std::vector<std::filesystem::path>& sources);

// Purpose: Build a directory-capable writer's manifest before it reserves its staging file.
// Inputs: `sources` follow the same path rules as build_manifest. `output_archive` names the intended destination.
// Outputs: Returns sorted metadata with the previous output and its hard-link aliases omitted from recursive traversal.
// An explicit selection of that output or an alias throws. Other files with the same basename remain eligible.
Manifest build_creation_manifest(const std::vector<std::filesystem::path>& sources,
                                 const std::filesystem::path& output_archive);

// Purpose: Pin and verify a regular source file before a format writer reopens its pathname.
// Inputs: `entry` is a non-directory manifest entry with captured object identity.
// Outputs: Returns an RAII lock that prevents source/parent replacement and mutation until destroyed, or throws.
ManifestSourceLock lock_manifest_source(const ManifestEntry& entry);

// Purpose: Pin and verify one regular source file for a complete multi-stage operation.
// Inputs: `path` identifies an existing non-reparse regular file.
// Outputs: Returns its normalized path, exact size, and an RAII lock that prevents mutation or replacement.
PinnedSourceFile pin_source_file(const std::filesystem::path& path);

}  // namespace flitzzip

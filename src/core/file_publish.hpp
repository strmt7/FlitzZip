#pragma once

#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
#include "core/integrity.hpp"
#endif

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <ratio>
#include <string>
#include <vector>

namespace flitzzip {

class FilePublishReservationState;
class PinnedSourceFile;
struct Manifest;

struct ReservedFilePublishTarget {
    std::filesystem::path directory;
    std::filesystem::path file;
    std::shared_ptr<FilePublishReservationState> state;
};

// Purpose: Create a directory chain for archive output.
// Inputs: `directory` is the absolute or relative directory path to create and validate.
// Outputs: Creates missing directories or throws on failure. On Windows the chain is checked for reparse points.
void create_verified_directories(const std::filesystem::path& directory);

using ArchiveTimestamp = std::chrono::sys_time<std::chrono::duration<std::int64_t, std::ratio<1, 10'000'000>>>;

// Purpose: Convert an archived Windows file time to a UTC modification time.
// Inputs: `ticks` measures 100 ns units since 1601.
// Outputs: Returns the representable instant. Zero and values outside the Windows time range have no time.
std::optional<ArchiveTimestamp> archive_timestamp_from_windows_ticks(std::uint64_t ticks) noexcept;

// Purpose: Convert a normalized POSIX seconds and nanoseconds pair to an archived Windows modification time.
// Inputs: `seconds` measures Unix time and `nanoseconds` is the nonnegative fraction of that second.
// Outputs: Returns a time at 100 ns precision or no value for an unrepresentable or invalid pair.
std::optional<ArchiveTimestamp> archive_timestamp_from_posix(std::int64_t seconds, std::int32_t nanoseconds) noexcept;

// Purpose: Interpret an archived DOS date and time in the reader's local timezone.
// Inputs: `date` and `time` are the packed 16-bit DOS fields, with two-second time resolution.
// Outputs: Returns the corresponding UTC time or no value for an unspecified or invalid calendar value.
std::optional<ArchiveTimestamp> archive_timestamp_from_local_dos(std::uint16_t date, std::uint16_t time);

// Purpose: Capture source modification times before an archive writer reserves its output path.
// Inputs: `manifest` owns the admitted source entries, and `checkpoint` may cancel before a metadata read.
// Outputs: Returns one optional UTC time per manifest entry in the same order. Throws on metadata read failure.
std::vector<std::optional<ArchiveTimestamp>>
collect_archive_source_timestamps(const Manifest& manifest, const std::function<void()>& checkpoint = {});

struct ArchiveDirectoryTimestamp {
    std::string relative_path;
    ArchiveTimestamp modified;
};

// Purpose: Preserve the destination's metadata policy for existing explicit directory entries.
// Inputs: `root` is the final restore root, `timestamps` owns admitted UTF-8 paths, and `checkpoint` may cancel.
// Outputs: Removes existing targets before direct restoration or a staged merge without overwrite.
void skip_existing_archive_directory_timestamps(const std::filesystem::path& root,
                                                std::vector<ArchiveDirectoryTimestamp>& timestamps,
                                                const std::function<void()>& checkpoint = {});

// Purpose: Restore selected directory times after publishing their descendants.
// Inputs: `root` is the final restore root, `timestamps` contains admitted names and UTC times in 100 ns units,
// and `checkpoint` may cancel writes. Callers must select only directories eligible for metadata restoration.
// Outputs: Orders `timestamps` deepest first and writes each directory's modification time or throws.
void restore_archive_directory_timestamps(const std::filesystem::path& root,
                                          std::vector<ArchiveDirectoryTimestamp>& timestamps,
                                          const std::function<void()>& checkpoint = {});

// Purpose: Reserve a private temporary file target beside a final output file.
// Inputs: `target` is the final file path that will later receive verified bytes.
// Outputs: Returns native I/O paths and a shared reservation. Windows paths use extended-length form. The last owner
// cleans abandoned staging. A failed reservation throws.
ReservedFilePublishTarget reserve_file_publish_target(const std::filesystem::path& target);

// Purpose: Release a private publication reservation after success or failure.
// Inputs: `temporary` carries the original reservation state and its matching paths.
// Outputs: Releases reservation locks and attempts private-tree cleanup. An inactive reservation is a no-op.
void cleanup_file_publish_target(const ReservedFilePublishTarget& temporary);

// Purpose: Publish a fully verified temporary file into its final path.
// Inputs: `temporary` holds the verified payload and reservation. `target` must resolve to its reserved final path.
// `overwrite` controls replacement. Optional `modified` sets the payload's time in 100 ns units before publication.
// Outputs: Publishes the payload atomically or throws. The reservation retains responsibility for staging cleanup.
void commit_verified_file(const ReservedFilePublishTarget& temporary, const std::filesystem::path& target,
                          bool overwrite, std::optional<ArchiveTimestamp> modified = {});

class FilePublishTransaction {
  public:
    // Purpose: Reserve a private staging file and pin the final target parent for one write transaction.
    // Inputs: `target` is the final output file path.
    // Outputs: Constructs an active transaction or throws before caller writes begin.
    explicit FilePublishTransaction(const std::filesystem::path& target);
    FilePublishTransaction(const FilePublishTransaction&) = delete;
    FilePublishTransaction& operator=(const FilePublishTransaction&) = delete;

    // Purpose: Release a file publication transaction.
    // Inputs: Its current reservation state.
    // Outputs: Attempts cleanup of any uncommitted staging.
    ~FilePublishTransaction();

    // Purpose: Return the private path to which the caller must write complete verified bytes.
    // Inputs: None.
    // Outputs: Returns a stable path valid until commit or destruction.
    const std::filesystem::path& staging_path() const noexcept;

    // Purpose: Atomically publish the staged file to its state-bound final target.
    // Inputs: `overwrite` controls whether an existing final file may be replaced.
    // Outputs: Publishes once and cleans staging. A failed commit leaves staging under the transaction's ownership.
    void commit(bool overwrite);

    // Purpose: Publish a verified staged file with its archived modification time.
    // Inputs: `overwrite` controls replacement. `modified` supplies the time when available.
    // Outputs: Publishes once and cleans staging or retains ownership on failure.
    void commit(bool overwrite, std::optional<ArchiveTimestamp> modified);
#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    // Separate bounded checked publication; verifies and renames the same
    // private ordinary payload handle. Existing commit callers are unchanged.
    void commit_checked_sha256(bool overwrite, std::optional<ArchiveTimestamp> modified, std::uint64_t expected_bytes,
                               const CheckedSha256Digest& expected_digest);
    // Explicit zero-only candidate publication. No caller extent override.
    void commit_checked_empty_sha256(bool overwrite, std::optional<ArchiveTimestamp> modified,
                                     const CheckedSha256Digest& expected_digest);
#endif

  private:
#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
    enum class CheckedExtentKind { Nonempty, EmptyOnly };
    void commit_checked_payload(bool overwrite, std::optional<ArchiveTimestamp> modified, std::uint64_t expected_bytes,
                                const CheckedSha256Digest& expected_digest, CheckedExtentKind kind);
#endif
    std::filesystem::path target_;
    ReservedFilePublishTarget temporary_;
    bool committed_ = false;
};

// Private decoded archive payload storage. This never publishes a final file.
class ArchivePayloadScratch {
  public:
    // Reserve beside the destination if it exists, otherwise in its nearest
    // existing ordinary ancestor. Missing output directories are not created.
    explicit ArchivePayloadScratch(const std::filesystem::path& destination);
    ArchivePayloadScratch(const ArchivePayloadScratch&) = delete;
    ArchivePayloadScratch& operator=(const ArchivePayloadScratch&) = delete;
    ~ArchivePayloadScratch();

    const std::filesystem::path& staging_path() const noexcept;

  private:
    ReservedFilePublishTarget reservation_;
};

class DirectoryPublishTransaction {
  public:
    // Purpose: Reserve a private extraction quarantine in the nearest existing verified directory.
    // Inputs: `destination` is the final directory into which clean files will be merged.
    // Outputs: Constructs a protected staging tree without creating missing final directories, or throws.
    explicit DirectoryPublishTransaction(const std::filesystem::path& destination);
    DirectoryPublishTransaction(const DirectoryPublishTransaction&) = delete;
    DirectoryPublishTransaction& operator=(const DirectoryPublishTransaction&) = delete;

    // Purpose: Release a directory publication transaction.
    // Inputs: Its current reservation state.
    // Outputs: Attempts cleanup of any unpublished private directory.
    ~DirectoryPublishTransaction();

    // Purpose: Return the private directory that archive adapters may populate.
    // Inputs: None.
    // Outputs: Returns a stable protected native I/O path valid until publish or destruction. Child paths must use
    // native separators; archive members must still go through `safe_join_archive_path` before I/O.
    [[nodiscard]] const std::filesystem::path& staging_directory() const noexcept;

    // Purpose: Check that the supplied path is the active staging directory.
    // Inputs: `directory` uses the spelling returned by `staging_directory`.
    // Outputs: Returns true on an exact path comparison before publication. Performs no filesystem I/O.
    [[nodiscard]] bool owns_staging_directory(const std::filesystem::path& directory) const noexcept;

    // Purpose: Transfer explicit directory times from the archive adapter to final publication.
    // Inputs: `directory` must be the active private root. `timestamps` supplies admitted UTF-8 paths and UTC times.
    // Outputs: Stores the metadata for `publish` or rejects a mismatched private root.
    void set_directory_timestamps(const std::filesystem::path& directory,
                                  std::vector<ArchiveDirectoryTimestamp> timestamps);

    // Purpose: Merge every verified staged directory and file into the final destination.
    // Inputs: `overwrite` controls replacement. Optional `checkpoint` may cancel work. Optional borrowed `source`
    // identifies the pinned archive that the merge must preserve.
    // Outputs: After complete quarantine validation, admits the final root and checks physical conflicts before
    // merging. Publishes atomically per file, removes staging and restores registered directory times. Failure after
    // final-root admission can leave created directories or earlier completely published members in place.
    void publish(bool overwrite, const std::function<void()>& checkpoint = {},
                 const PinnedSourceFile* source = nullptr);

  private:
    std::filesystem::path destination_;
    ReservedFilePublishTarget quarantine_;
    std::vector<ArchiveDirectoryTimestamp> directory_timestamps_;
    bool published_ = false;
};

struct ExtractionPublicationOptions {
    std::filesystem::path destination;
    bool overwrite = false;
    bool validate_before_publish = false;
    const PinnedSourceFile* source = nullptr;
};

struct ExtractionDestination {
    const std::filesystem::path& directory;
    bool overwrite = false;
    DirectoryPublishTransaction* staging = nullptr;
};

// Purpose: Validate an adapter's borrowed private-root context before materializing any entries.
// Inputs: Active output context. Outputs: Accepts direct output or its matching active private root; otherwise throws.
void validate_extraction_destination(const ExtractionDestination& output);

// One file's verified output within either direct or operation-owned staged extraction.
class ExtractionFileTransaction {
  public:
    // Purpose: Prepare the admitted member's output path.
    // Inputs: Borrowed extraction context and admitted UTF-8 member name.
    // Outputs: Reserves a direct file transaction or prepares a path within the private operation tree.
    ExtractionFileTransaction(const ExtractionDestination& output, const std::string& member);
    ExtractionFileTransaction(const ExtractionFileTransaction&) = delete;
    ExtractionFileTransaction& operator=(const ExtractionFileTransaction&) = delete;

    // Purpose: Return the path to populate and close before completing a member.
    // Inputs: None. Outputs: Stable native output path for the lifetime of this transaction.
    [[nodiscard]] const std::filesystem::path& output_path() const noexcept;

    // Purpose: Complete one fully verified and closed member.
    // Inputs: None. Outputs: Publishes direct output, or leaves completed bytes in the outer private tree.
    void commit();

  private:
    std::filesystem::path target_;
    bool overwrite_;
    std::optional<FilePublishTransaction> publication_;
};

// Purpose: Collect archived directory dates before publishing children or merging staged output.
// Inputs: `entries` supplies admitted entries with a directory flag and optional modification time. `path` returns
// an entry's UTF-8 name. `output` supplies overwrite policy and `checkpoint` may cancel collection.
// Outputs: Returns eligible directory dates for direct restoration or the final staged merge.
template <typename Entry, typename PathProjection>
std::vector<ArchiveDirectoryTimestamp>
collect_archive_directory_timestamps(const std::vector<Entry>& entries, const ExtractionDestination& output,
                                     PathProjection path, const std::function<void()>& checkpoint) {
    std::vector<ArchiveDirectoryTimestamp> timestamps;
    for (const auto& entry : entries) {
        if (entry.directory && entry.modified) {
            if (checkpoint) {
                checkpoint();
            }
            timestamps.push_back({std::string{std::invoke(path, entry)}, *entry.modified});
        }
    }
    if (!output.staging && !output.overwrite) {
        skip_existing_archive_directory_timestamps(output.directory, timestamps, checkpoint);
    }
    return timestamps;
}

// Purpose: Publish explicit directory modification times once final child files are complete.
// Inputs: `output` is the active extraction context, `timestamps` owns the eligible dates, and `checkpoint` may cancel.
// Outputs: Restores times in direct mode or transfers them to the transaction for the final staged merge.
void publish_archive_directory_timestamps(const ExtractionDestination& output,
                                          std::vector<ArchiveDirectoryTimestamp> timestamps,
                                          const std::function<void()>& checkpoint = {});

// Purpose: Run an extraction adapter with direct or private staged publication.
// Inputs: `options` supplies the final root, overwrite policy, staging request, and optional source session. Required
// `extract` borrows its directory and any transaction during the synchronous call. Optional `inspect` runs on complete
// staged output and implies staging. Optional `checkpoint` may cancel before extraction, inspection, or merging.
// Outputs: Runs the adapter once. In staged mode, publishes only after extraction and inspection succeed. Failures
// propagate with reservation-owned private cleanup. Direct extraction and a started merge can leave earlier files.
void extract_with_publication_context(const ExtractionPublicationOptions& options,
                                      const std::function<void(const ExtractionDestination&)>& extract,
                                      const std::function<void(const std::filesystem::path&)>& inspect = {},
                                      const std::function<void()>& checkpoint = {});

// Purpose: Adapt a path-and-overwrite callback to `extract_with_publication_context`.
// Inputs: `options`, `inspect`, and `checkpoint` follow the context overload. Required `extract` borrows its path and
// receives the effective overwrite policy for its call.
// Outputs: Preserves the same staging, publication, and failure behavior as the context overload.
void extract_with_publication(const ExtractionPublicationOptions& options,
                              const std::function<void(const std::filesystem::path&, bool)>& extract,
                              const std::function<void(const std::filesystem::path&)>& inspect = {},
                              const std::function<void()>& checkpoint = {});

}  // namespace flitzzip

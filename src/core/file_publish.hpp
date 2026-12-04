#pragma once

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

  private:
    std::filesystem::path target_;
    ReservedFilePublishTarget temporary_;
    bool committed_ = false;
};

class DirectoryPublishTransaction {
  public:
    // Purpose: Reserve a private extraction quarantine beneath a verified destination root.
    // Inputs: `destination` is the final directory into which clean files will be merged.
    // Outputs: Constructs an active transaction with a protected staging tree or throws before extraction starts.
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
    // Outputs: Checks known conflicts before merging, publishes files atomically per file, removes staging and
    // restores registered directory times. Failure after merging starts can leave earlier members in place.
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

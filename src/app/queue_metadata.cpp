#include "app/queue_metadata.hpp"

#include <windows.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace flitzzip::app {

// Purpose: Query metadata without opening archive content; inputs: local queued path; outputs: type and optional size.
QueueFileMetadata read_queue_file_metadata(const std::filesystem::path& path) {
    std::error_code ec;
    const auto status = std::filesystem::status(path, ec);
    if (status.type() == std::filesystem::file_type::not_found) {
        return {QueueFileKind::Missing, {}};
    }
    if (ec) {
        return {QueueFileKind::Unavailable, {}};
    }
    if (std::filesystem::is_directory(status)) {
        return {QueueFileKind::Directory, {}};
    }
    if (!std::filesystem::is_regular_file(status)) {
        return {QueueFileKind::Unavailable, {}};
    }
    const auto bytes = std::filesystem::file_size(path, ec);
    return {QueueFileKind::File, ec ? std::nullopt : std::optional<std::uintmax_t>(bytes)};
}

QueueFileMetadata read_queue_archive_metadata(const std::filesystem::path& path) {
    auto metadata = read_queue_file_metadata(path);
    if (metadata.kind == QueueFileKind::File &&
        archive_format_info(detect_archive_format_by_extension(path)).can_extract) {
        metadata.archive_format = detect_archive_format(path);
    }
    return metadata;
}

// Purpose: Store callbacks and borrowed admission boundaries without starting optional work.
// Inputs: Reader, Notify and launcher/resource outliving this cache, its worker and queued storage.
// Outputs: Lazy cache; actual native work and queue allocations remain owned through final teardown.
QueueMetadataCache::QueueMetadataCache(Reader reader, Notify notify, const JobThreadLauncher& launcher,
                                       std::pmr::memory_resource& pending_resource)
    : launcher_(launcher), reader_(std::move(reader)), notify_(std::move(notify)), pending_(&pending_resource) {
    if (!reader_) {
        throw std::invalid_argument("Queue metadata requires a reader");
    }
}

// Purpose: Release owned work; inputs: none; outputs: no callback can outlive the cache.
QueueMetadataCache::~QueueMetadataCache() {
    stop();
}

// Purpose: Retain only current row lifetimes; inputs: bounded queue paths; outputs: drops removed and pending work.
void QueueMetadataCache::synchronize(std::span<const std::filesystem::path> paths) {
    if (paths.size() > kMaxQueueItems) {
        throw std::length_error("Queue metadata capacity exceeded");
    }
    std::lock_guard lock(mutex_);
    if (stopped_) {
        return;
    }
    decltype(entries_) next;
    next.reserve(paths.size());
    for (const auto& path : paths) {
        if (const auto old = entries_.find(path); old != entries_.end()) {
            next.emplace(path, old->second);
        } else if (!next.contains(path)) {
            auto entry = std::make_shared<Entry>();
            entry->path = path;
            next.emplace(path, std::move(entry));
        }
    }
    entries_.swap(next);
    std::erase_if(pending_, [this](const auto& entry) { return !entries_.contains(entry->path); });
}

// Purpose: Return cached metadata and schedule expired reads without filesystem I/O on the caller.
// Inputs: Current path and monotonic time. Outputs: Failed admission reports Unavailable for this row lifetime,
// clears stale values and publishes no phantom work; an acquired idle worker remains owned for other rows.
QueueFileMetadata QueueMetadataCache::get(const std::filesystem::path& path, Clock::time_point now) {
    std::lock_guard lock(mutex_);
    const auto found = entries_.find(path);
    if (stopped_ || found == entries_.end()) {
        return {};
    }
    auto& entry = found->second;
    if (entry->admission_failed) {
        return entry->value;
    }
    constexpr auto refresh_interval = std::chrono::seconds(2);
    if (!entry->pending &&
        (entry->value.kind == QueueFileKind::Pending || now - entry->completed >= refresh_interval)) {
        try {
            if (!worker_.joinable()) {
                worker_ = launcher_.launch([this] { run(); });
            }
            pending_.push_back(entry);
        } catch (...) {
            // Native launch and strong queue insertion precede pending publication. A refusal makes this
            // row explicitly unavailable; other rows and any acquired idle worker remain owned.
            entry->value.kind = QueueFileKind::Unavailable;
            entry->value.bytes.reset();
            entry->value.archive_format.reset();
            entry->admission_failed = true;
            return entry->value;
        }
        entry->pending = true;
        ready_.notify_one();
    }
    return entry->value;
}

// Purpose: Cancel pending reads and join the sole worker; inputs: owner thread; outputs: prevents later callbacks.
void QueueMetadataCache::stop() {
    {
        std::lock_guard lock(mutex_);
        stopped_ = true;
        pending_.clear();
    }
    ready_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

// Purpose: Resolve display metadata off-thread; inputs: pending entries; outputs: current lifetime results and repaint.
void QueueMetadataCache::run() {
    (void)SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
    for (;;) {
        std::shared_ptr<Entry> entry;
        {
            std::unique_lock lock(mutex_);
            ready_.wait(lock, [this] { return stopped_ || !pending_.empty(); });
            if (stopped_) {
                break;
            }
            entry = std::move(pending_.front());
            pending_.pop_front();
        }
        QueueFileMetadata value{QueueFileKind::Unavailable, {}};
        try {
            value = reader_(entry->path);
        } catch (...) {
            // A failed display read must not terminate the application or authorize a job.
        }
        bool kind_changed = false;
        {
            std::lock_guard lock(mutex_);
            const auto current = entries_.find(entry->path);
            if (stopped_ || current == entries_.end() || current->second != entry) {
                continue;
            }
            kind_changed = entry->value.kind != value.kind;
            value.file_observed = entry->value.file_observed || value.kind == QueueFileKind::File;
            entry->value = value;
            entry->completed = Clock::now();
            entry->pending = false;
        }
        if (notify_) {
            notify_(entry->path, kind_changed);
        }
    }
    (void)SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
}

// Keep querying later candidates so their first read or recovery can complete while an earlier row is blocked.
// Each job independently opens and validates the files after admission.
QueueArchiveSelection inspect_queue_archives(std::span<const std::filesystem::path> paths,
                                             const std::vector<bool>& enabled, QueueMetadataCache& cache,
                                             std::vector<std::filesystem::path>* archives) {
    QueueArchiveSelection selection;
    if (archives) {
        archives->clear();
    }
    for (std::size_t index = 0; index < paths.size(); ++index) {
        if (index < enabled.size() && !enabled[index]) {
            continue;
        }
        const auto& path = paths[index];
        const auto extension_format = detect_archive_format_by_extension(path);
        if (!archive_format_info(extension_format).can_extract) {
            continue;
        }
        const auto metadata = cache.get(path);
        const auto kind = metadata.kind;
        if (selection.blocked()) {
            continue;
        }
        if (kind == QueueFileKind::Missing || kind == QueueFileKind::Unavailable) {
            selection = {kind == QueueFileKind::Missing ? QueueArchiveReadiness::Missing
                                                        : QueueArchiveReadiness::Unavailable,
                         index};
        } else if (kind == QueueFileKind::Directory && metadata.file_observed) {
            selection = {QueueArchiveReadiness::ReplacedByDirectory, index};
        } else if (kind == QueueFileKind::Pending) {
            selection.readiness = QueueArchiveReadiness::Pending;
        } else if (kind == QueueFileKind::File && selection.readiness != QueueArchiveReadiness::Pending) {
            const auto format = metadata.archive_format.value_or(extension_format);
            if (selection.readiness != QueueArchiveReadiness::Ready) {
                selection.common_format = format;
            } else if (selection.common_format != format) {
                selection.common_format = ArchiveFormat::Unknown;
            }
            selection.readiness = QueueArchiveReadiness::Ready;
            selection.name_encoding_available =
                selection.name_encoding_available || archive_format_info(format).supports_name_encoding;
            if (archives) {
                archives->push_back(path);
            }
        }
    }
    if (selection.readiness != QueueArchiveReadiness::Ready) {
        selection.common_format = ArchiveFormat::Unknown;
        if (archives) {
            archives->clear();
        }
    }
    return selection;
}

}  // namespace flitzzip::app

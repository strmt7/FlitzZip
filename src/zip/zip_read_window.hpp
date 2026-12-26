#pragma once

#include "core/file_manifest.hpp"
#include "core/path_text.hpp"
#include "core/result.hpp"

#include "miniz.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace flitzzip::zip_detail {

// One nonmovable owner contains the pinned source, Miniz reader and callback state.
// After two successive local headers share an aligned window, retain it for
// small reads. Large packed members and cross-window reads use the same held source.
class ZipReadWindow {
  public:
    // Miniz borrows this owner for its entire reader lifetime, never a pathname or phase-local object.
    explicit ZipReadWindow(PinnedSourceFile source) : source_(std::move(source)) {
        require_current_source();
        zip_.m_pRead = read_held_source;
        zip_.m_pIO_opaque = this;
        if (!mz_zip_reader_init(&zip_, source_.size(), MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY)) {
            rethrow_read_failure();
            throw ArchiveError("cannot open ZIP archive: " + path_diagnostic_utf8(source_.path()));
        }
        try {
            require_current_source();
        } catch (...) {
            mz_zip_reader_end(&zip_);
            throw;
        }
    }

    ZipReadWindow(const ZipReadWindow&) = delete;
    ZipReadWindow& operator=(const ZipReadWindow&) = delete;

    ~ZipReadWindow() {
        if (callbacks_active_) {
            zip_.m_pRead = original_read_;
            zip_.m_pIO_opaque = original_context_;
        }
        mz_zip_reader_end(&zip_);
    }

    [[nodiscard]] mz_zip_archive& archive() noexcept {
        return zip_;
    }

    [[nodiscard]] std::uint64_t source_size() const noexcept {
        return source_.size();
    }

    // Recheck the held object and its ordinary pathname without reopening the payload.
    // Called at admission and after observer/publication boundaries.
    void require_current_source() const {
        rethrow_read_failure();
        source_.require_held_source_current();
        if (!source_.refers_to_same_file(source_.path())) {
            throw SecurityError("ZIP source path identity changed");
        }
        source_.require_held_source_current();
    }

    void rethrow_read_failure() const {
        if (read_failure_) {
            std::rethrow_exception(read_failure_);
        }
    }

    // Install the window only after the same central-directory admission.
    // The SDK callback's owner now has precisely the reader's lifetime.
    void activate() noexcept {
        if (callbacks_active_) {
            return;
        }
        original_read_ = zip_.m_pRead;
        original_context_ = zip_.m_pIO_opaque;
        zip_.m_pRead = read_cached;
        zip_.m_pIO_opaque = this;
        callbacks_active_ = true;
    }

    // Purpose: Choose which archive reads the current member can reuse.
    // Inputs: `header_offset` and `packed_bytes` describe the local record. `retain_header` enables timestamp fallback.
    // Outputs: Adjusts the read window and optionally remembers the fixed header when Miniz decodes the payload.
    void begin_entry(mz_uint64 header_offset, mz_uint64 packed_bytes = 0U, bool retain_header = false) noexcept {
        entry_header_ = retain_header ? std::optional{header_offset} : std::nullopt;
        retained_header_ = false;
        const auto start = header_offset - header_offset % window_bytes;
        active_ = packed_bytes < window_bytes && header_window_ == start;
        header_window_ = start;
        if (active_ && !allocation_attempted_) {
            allocation_attempted_ = true;
            bytes_.reset(new (std::nothrow) unsigned char[window_bytes]);
        }
    }

    // Purpose: Read the current member's optional local extra fields.
    // Inputs: The current member was started with `retain_header`. The reader is still borrowed.
    // Outputs: Returns a view valid until the next local-extra read, or an empty view when absent or unreadable.
    std::span<const unsigned char> local_extra() {
        const auto limit = std::min(zip_.m_archive_size, zip_.m_central_directory_file_ofs);
        if (!callbacks_active_ || !entry_header_ || *entry_header_ > limit ||
            local_header_.size() > limit - *entry_header_) {
            return {};
        }
        if (!retained_header_ &&
            read(*entry_header_, local_header_.data(), local_header_.size()) != local_header_.size()) {
            return {};
        }
        if (MZ_READ_LE32(local_header_.data()) != 0x04034b50) {
            return {};
        }
        const auto extra_length = MZ_READ_LE16(local_header_.data() + 28);
        const auto header_length = local_header_.size() + MZ_READ_LE16(local_header_.data() + 26);
        if (extra_length == 0 || header_length + extra_length > limit - *entry_header_) {
            return {};
        }
        extra_.resize(extra_length);
        if (read(*entry_header_ + header_length, extra_.data(), extra_.size()) != extra_.size()) {
            return {};
        }
        return extra_;
    }

  private:
    static constexpr std::size_t window_bytes = 4U * 1024U;
    static constexpr std::size_t held_read_bytes = 64U * 1024U;

    // Preserve the original read callback's EOF/short-read contract without a pathname payload reopen.
    // The destination is Miniz-owned scratch. Failure is sticky; no partial success is returned after an error.
    static std::size_t read_held_source(void* context, mz_uint64 offset, void* output, std::size_t size) noexcept {
        auto& self = *static_cast<ZipReadWindow*>(context);
        if (self.read_failure_ || size == 0U || output == nullptr) {
            return 0U;
        }
        auto* const bytes = static_cast<std::uint8_t*>(output);
        std::size_t copied = 0U;
        try {
            // Miniz first searches the physical file for the EOCD. It may then establish a nonzero archive start
            // and reduce its logical extent before reading the central directory (including prefixed archives).
            const auto start = mz_zip_get_archive_file_start_offset(&self.zip_);
            const auto logical = mz_zip_get_archive_size(&self.zip_);
            const auto physical = self.source_.size();
            if (start > physical || logical != physical - start) {
                throw SecurityError("ZIP held archive extent mismatch");
            }
            if (offset >= logical) {
                return 0U;
            }
            const auto requested = static_cast<std::size_t>(std::min<std::uint64_t>(logical - offset, size));
            const auto physical_offset = start + offset;
            while (copied < requested) {
                const auto count = std::min(held_read_bytes, requested - copied);
                if (self.source_.exact_read_at(physical_offset + copied, {bytes + copied, count}) != count) {
                    throw SecurityError("ZIP held source short read");
                }
                copied += count;
            }
        } catch (...) {
            self.read_failure_ = std::current_exception();
            return 0U;
        }
        return copied;
    }

    static std::size_t read_cached(void* context, mz_uint64 offset, void* output, std::size_t size) noexcept {
        auto& self = *static_cast<ZipReadWindow*>(context);
        const auto count = self.read(offset, output, size);
        if (self.entry_header_ == offset && size == self.local_header_.size() && count == size) {
            std::memcpy(self.local_header_.data(), output, size);
            self.retained_header_ = true;
        }
        return count;
    }

    std::size_t read(mz_uint64 offset, void* output, std::size_t size) noexcept {
        if (read_failure_ || size == 0U || output == nullptr || original_read_ == nullptr) {
            return 0U;
        }
        if (!active_ || !bytes_ || offset >= zip_.m_archive_size || offset < *header_window_) {
            return original_read_(original_context_, offset, output, size);
        }
        const auto within = offset - *header_window_;
        if (within >= window_bytes || size > window_bytes - within) {
            return original_read_(original_context_, offset, output, size);
        }
        if (loaded_window_ != header_window_) {
            loaded_window_ = header_window_;
            const auto length =
                static_cast<std::size_t>(std::min<mz_uint64>(window_bytes, zip_.m_archive_size - *header_window_));
            loaded_bytes_ = original_read_(original_context_, *header_window_, bytes_.get(), length);
        }
        if (within > loaded_bytes_ || size > loaded_bytes_ - within) {
            return original_read_(original_context_, offset, output, size);
        }
        std::memcpy(output, bytes_.get() + static_cast<std::size_t>(within), size);
        return size;
    }

    PinnedSourceFile source_;
    mz_zip_archive zip_{};
    std::exception_ptr read_failure_;
    mz_file_read_func original_read_ = nullptr;
    void* original_context_ = nullptr;
    bool callbacks_active_ = false;
    std::unique_ptr<unsigned char[]> bytes_;
    std::optional<mz_uint64> header_window_;
    std::optional<mz_uint64> loaded_window_;
    std::optional<mz_uint64> entry_header_;
    std::array<unsigned char, 30> local_header_{};
    std::vector<unsigned char> extra_;
    std::size_t loaded_bytes_ = 0;
    bool active_ = false;
    bool allocation_attempted_ = false;
    bool retained_header_ = false;
};

}  // namespace flitzzip::zip_detail

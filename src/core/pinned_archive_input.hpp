#pragma once

#include "core/archive_input_range.hpp"
#include "core/file_manifest.hpp"
#include "core/path_text.hpp"
#include "core/progress.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace flitzzip {

// Own a pinned regular file and a bounded forward window shared by framing
// and decoding. The captured file extent, rather than iostream EOF, determines when
// a missing next byte is legal. The checkpoint may interrupt between windows.
template <std::size_t WindowBytes = 64U * 1024U> class PinnedArchiveInputWindow {
  public:
    PinnedArchiveInputWindow(const std::filesystem::path& path, std::string_view format, ProgressCheckpoint checkpoint,
                             std::optional<ArchiveInputRange> range = std::nullopt)
        : source_(pin_source_file(path)), file_(source_.path(), std::ios::binary), format_(format),
          checkpoint_(std::move(checkpoint)), extent_(range.value_or(ArchiveInputRange{0U, source_.size()})) {
        if (!file_) {
            throw ArchiveError("cannot open " + format_ + " stream: " + path_diagnostic_utf8(path));
        }
        if (extent_.offset > source_.size() || extent_.size > source_.size() - extent_.offset) {
            throw ArchiveError(format_ + " input range exceeds the pinned file");
        }
        if (extent_.offset != 0U) {
            if (extent_.offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) {
                throw ArchiveError(format_ + " input offset exceeds host stream limits");
            }
            file_.seekg(static_cast<std::streamoff>(extent_.offset), std::ios::beg);
            if (!file_) {
                throw ArchiveError("cannot seek to " + format_ + " input range");
            }
        }
    }

    [[nodiscard]] std::uint64_t size() const {
        return extent_.size;
    }
    [[nodiscard]] std::uint64_t fetched() const {
        return fetched_;
    }
    [[nodiscard]] std::uint64_t position() const {
        return fetched_ - (window_size_ - offset_);
    }
    [[nodiscard]] std::uint64_t remaining() const {
        return size() - position();
    }

    // The span is borrowed until the next refill. Its mutable type accommodates
    // legacy codec APIs. Treat the bytes as read-only and advance within the span.
    std::span<unsigned char> available() {
        if (offset_ == window_size_ && fetched_ < size()) {
            if (fetched_ != 0U && checkpoint_) {
                checkpoint_();
            }
            const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(window_.size(), size() - fetched_));
            file_.read(reinterpret_cast<char*>(window_.data()), static_cast<std::streamsize>(count));
            if (!file_ || static_cast<std::size_t>(file_.gcount()) != count) {
                throw ArchiveError(format_ + " compressed payload is truncated");
            }
            fetched_ += count;
            offset_ = 0;
            window_size_ = count;
        }
        return std::span(window_).subspan(offset_, window_size_ - offset_);
    }

    // Admit consumption only within the current borrowed window, even when a
    // decoder reports an out-of-contract cursor. A refusal changes no state.
    void advance(std::size_t count) {
        if (offset_ > window_size_ || count > window_size_ - offset_) {
            throw ArchiveError(format_ + " compressed input consumption exceeds the current window");
        }
        offset_ += count;
    }

    void read(std::span<unsigned char> bytes, const char* short_read) {
        if (bytes.size() > remaining()) {
            throw ArchiveError(short_read);
        }
        while (!bytes.empty()) {
            const auto input = available();
            const auto count = std::min(bytes.size(), input.size());
            std::copy_n(input.begin(), count, bytes.begin());
            advance(count);
            bytes = bytes.subspan(count);
        }
    }

  private:
    PinnedSourceFile source_;
    std::ifstream file_;
    std::string format_;
    ProgressCheckpoint checkpoint_;
    ArchiveInputRange extent_;
    static_assert(WindowBytes > 0);
    std::array<unsigned char, WindowBytes> window_{};
    std::uint64_t fetched_ = 0;
    std::size_t offset_ = 0;
    std::size_t window_size_ = 0;
};

}  // namespace flitzzip

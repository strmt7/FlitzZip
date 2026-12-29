#include "flzip_decoded_roster.hpp"

#include "flzip_raw_fill.hpp"

#include <algorithm>

namespace flitzzip::clean_decoded_roster {
namespace fill = clean_raw_fill;
namespace {
constexpr char fold_ascii(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}
bool fold_equal(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return fold_ascii(x) == fold_ascii(y); });
}

// Two different spellings of a common folded directory component cannot
// share an output tree. Exact prefix or duplicate names are also unsafe.
bool aliases_branch(std::string_view a, std::string_view b) noexcept {
    for (std::size_t depth = 0U; depth < raw::max_segments; ++depth) {
        const auto ai = a.find('/');
        const auto bi = b.find('/');
        const auto x = a.substr(0U, ai);
        const auto y = b.substr(0U, bi);
        if (!fold_equal(x, y)) {
            return false;
        }
        if (x != y || ai == std::string_view::npos || bi == std::string_view::npos) {
            return true;
        }
        a.remove_prefix(ai + 1U);
        b.remove_prefix(bi + 1U);
    }
    return true;
}
Status raw_failure(raw::Status status) noexcept {
    return status == raw::Status::allocation ? Status::allocation : Status::wire;
}
Status fill_failure(fill::Status status) noexcept {
    switch (status) {
    case fill::Status::budget:
        return Status::budget;
    case fill::Status::stopped:
        return Status::stopped;
    case fill::Status::overlap:
        return Status::overlap;
    case fill::Status::allocation:
        return Status::allocation;
    default:
        return Status::wire;
    }
}
Result refusal(Status status) noexcept {
    return {status, {}};
}
}  // namespace

// Only this implementation defines the builder. No public API here accepts
// an externally constructed builder or writable member for materialization.
class Builder {
  public:
    Status append(std::string_view path, std::size_t logical, std::size_t stored_offset, std::size_t stored,
                  std::uint32_t crc, Storage storage, Byte fill_byte) noexcept {
        if (roster_.count_ >= roster_.members_.size() || path.empty() || path.size() > raw::max_path ||
            logical > raw::max_member || logical > raw::max_logical - roster_.logical_ ||
            stored > logical || stored_offset != roster_.stored_ || stored > raw::max_logical - roster_.stored_) {
            return Status::shape;
        }
        switch (storage) {
        case Storage::empty:
            if (logical != 0U || stored != 0U || crc != 0U || fill_byte != Byte{}) {
                return Status::shape;
            }
            break;
        case Storage::raw_bytes:
            if (logical == 0U || stored != logical || fill_byte != Byte{}) {
                return Status::shape;
            }
            break;
        case Storage::fill:
            if (logical == 0U || stored != 0U) {
                return Status::shape;
            }
            break;
        default:
            return Status::shape;
        }
        const auto index_entry = 35U + path.size() + (logical == 0U ? 0U : 18U);
        if (index_entry > raw::max_index - index_) {
            return Status::shape;
        }
        for (std::size_t i = 0U; i < roster_.count_; ++i) {
            const auto prior = roster_.members_[i].name();
            if (aliases_branch(prior, path)) {
                return Status::alias;
            }
        }
        if (roster_.count_ != 0U && !(roster_.members_[roster_.count_ - 1U].name() < path)) {
            return Status::shape;
        }
        auto& next = roster_.members_[roster_.count_];
        std::copy(path.begin(), path.end(), next.path_.begin());
        next.path_size_ = path.size();
        next.logical_offset_ = roster_.logical_;
        next.logical_size_ = logical;
        next.stored_offset_ = stored_offset;
        next.stored_size_ = stored;
        next.crc_ = crc;
        next.storage_ = storage;
        next.fill_ = fill_byte;
        ++roster_.count_;
        roster_.logical_ += logical;
        roster_.stored_ += stored;
        index_ += index_entry;
        return Status::ok;
    }

    Result finish(std::size_t count, std::size_t logical, std::size_t payload, std::size_t index,
                  std::size_t complete, std::uint32_t version) noexcept {
        if (count == 0U || count != roster_.count_ || logical != roster_.logical_ || payload != roster_.stored_ ||
            index != index_ || complete > raw::max_complete ||
            complete != roster_.stored_ + index_ + raw::footer_bytes ||
            (version != 1U && version != 3U)) {
            return refusal(Status::shape);
        }
        roster_.index_ = index_;
        roster_.complete_ = complete;
        roster_.version_ = version;
        return {Status::ok, roster_};
    }

  private:
    Roster roster_{};
    std::size_t index_{12U};
};

Result project_raw(View archive) noexcept {
    const auto parsed = raw::inspect_metadata(archive);
    if (parsed.status != raw::Status::ok) {
        return refusal(raw_failure(parsed.status));
    }
    const auto& meta = parsed.manifest;
    if (meta.count == 0U || meta.count > meta.entries.size()) {
        return refusal(Status::shape);
    }
    Builder builder;
    for (std::size_t i = 0U; i < meta.count; ++i) {
        const auto& item = meta.entries[i];
        if (item.path_size == 0U || item.path_size > item.path.size()) {
            return refusal(Status::shape);
        }
        const auto status = builder.append(item.name(), item.size, item.offset, item.size, item.crc,
                                           item.size == 0U ? Storage::empty : Storage::raw_bytes, Byte{});
        if (status != Status::ok) {
            return refusal(status);
        }
    }
    return builder.finish(meta.count, meta.logical, meta.logical, meta.index_bytes, archive.size(), 1U);
}

Result project_fill(View archive, Purpose purpose, std::size_t named_budget, const std::atomic_bool& stop) noexcept {
    if (purpose != Purpose::create_v1 && purpose != Purpose::restore_ordinary) {
        return refusal(Status::input);
    }
    const auto parsed = fill::inspect_metadata(archive, named_budget, stop);
    if (parsed.status != fill::Status::ok) {
        return refusal(fill_failure(parsed.status));
    }
    const auto& meta = parsed.manifest;
    if (purpose == Purpose::create_v1 && meta.version != 1U) {
        return refusal(Status::version);
    }
    if (meta.count == 0U || meta.count > meta.entries.size()) {
        return refusal(Status::shape);
    }
    Builder builder;
    for (std::size_t i = 0U; i < meta.count; ++i) {
        if (stop.load(std::memory_order_seq_cst)) {
            return refusal(Status::stopped);
        }
        const auto& item = meta.entries[i];
        Storage storage{};
        switch (item.storage) {
        case fill::Storage::empty:
            storage = Storage::empty;
            break;
        case fill::Storage::raw_bytes:
            storage = Storage::raw_bytes;
            break;
        case fill::Storage::fill:
            storage = Storage::fill;
            break;
        default:
            return refusal(Status::shape);
        }
        if (item.path_size == 0U || item.path_size > item.path.size()) {
            return refusal(Status::shape);
        }
        const auto status = builder.append(item.name(), item.logical, item.offset, item.stored, item.crc,
                                           storage, item.fill);
        if (status != Status::ok) {
            return refusal(status);
        }
    }
    const auto result = builder.finish(meta.count, meta.logical, meta.payload, meta.index_bytes, archive.size(),
                                       meta.version);
    return stop.load(std::memory_order_seq_cst) ? refusal(Status::stopped) : result;
}

bool matches_expected(const Roster& roster, std::span<const Expected> expected) noexcept {
    if (roster.count() == 0U || expected.size() != roster.count()) {
        return false;
    }
    for (std::size_t i = 0U; i < expected.size(); ++i) {
        const auto* member = roster.member(i);
        if (member == nullptr || member->name() != expected[i].path ||
            member->logical_size() != expected[i].logical_size) {
            return false;
        }
    }
    return true;
}

}  // namespace flitzzip::clean_decoded_roster

#pragma once

// Original private transaction-roster projection for the existing bounded
// ordinary Raw and Raw/Fill metadata facades. No body restore, wire changes,
// filesystem, legacy dispatch or authenticity claim.
#include "flzip_raw_multi.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_decoded_roster {
namespace raw = clean_raw_v1_multi;
using raw::Byte;
using raw::View;

enum class Storage { empty, raw_bytes, fill };  // No wire ordinal by cast.
enum class Purpose { create_v1, restore_ordinary };
enum class Status { ok, input, wire, version, shape, alias, budget, stopped, overlap, allocation };

class Builder;
class Member {
  public:
    // The returned view borrows this stable lvalue member; do not retain
    // it after the member or its owning roster is replaced or destroyed.
    [[nodiscard]] std::string_view name() const& noexcept {
        return path_size_ <= path_.size() ? std::string_view(path_.data(), path_size_) : std::string_view{};
    }
    std::string_view name() const&& = delete;
    [[nodiscard]] std::size_t logical_offset() const noexcept {
        return logical_offset_;
    }
    [[nodiscard]] std::size_t logical_size() const noexcept {
        return logical_size_;
    }
    [[nodiscard]] std::size_t stored_offset() const noexcept {
        return stored_offset_;
    }
    [[nodiscard]] std::size_t stored_size() const noexcept {
        return stored_size_;
    }
    [[nodiscard]] std::uint32_t crc() const noexcept {
        return crc_;
    }
    [[nodiscard]] Storage storage() const noexcept {
        return storage_;
    }
    [[nodiscard]] Byte fill_byte() const noexcept {
        return fill_;
    }

  private:
    friend class Builder;
    std::array<char, raw::max_path> path_{};
    std::size_t path_size_{};
    std::size_t logical_offset_{};
    std::size_t logical_size_{};
    std::size_t stored_offset_{};
    std::size_t stored_size_{};
    std::uint32_t crc_{};
    Storage storage_{Storage::empty};
    Byte fill_{};
};

class Roster {
  public:
    Roster() = default;
    // The returned pointer borrows this stable lvalue roster; do not retain
    // it after the roster is replaced or destroyed.
    [[nodiscard]] const Member* member(std::size_t ordinal) const& noexcept {
        return ordinal < count_ && ordinal < members_.size() ? &members_[ordinal] : nullptr;
    }
    const Member* member(std::size_t) const&& = delete;
    [[nodiscard]] std::size_t count() const noexcept {
        return count_;
    }
    [[nodiscard]] std::size_t logical_size() const noexcept {
        return logical_;
    }
    [[nodiscard]] std::size_t stored_size() const noexcept {
        return stored_;
    }
    [[nodiscard]] std::size_t index_size() const noexcept {
        return index_;
    }
    [[nodiscard]] std::size_t complete_size() const noexcept {
        return complete_;
    }
    [[nodiscard]] std::uint32_t version() const noexcept {
        return version_;
    }

  private:
    friend class Builder;
    std::array<Member, raw::max_members> members_{};
    std::size_t count_{};
    std::size_t logical_{};
    std::size_t stored_{};
    std::size_t index_{};
    std::size_t complete_{};
    std::uint32_t version_{};
};

struct Result {
    Status status{Status::shape};
    Roster roster{};
};

struct Expected {
    std::string_view path;
    std::size_t logical_size{};
};

// Both successful projections are metadata shape only. The create purpose
// gates v1 framing, not producer choice or publication authority. The caller supplies
// a stable valid archive; the Fill stop representation cannot alias it.
// Every refusal returns a default empty roster, including cancellation.
// Component aliases are refused only in this transaction projection, not
// by modifying either existing logical parser or historical wire behavior.
[[nodiscard]] Result project_raw(View archive) noexcept;
[[nodiscard]] Result project_fill(View archive, Purpose purpose, std::size_t named_budget,
                                  const std::atomic_bool& stop) noexcept;

// An exact independent ordered output roster, not a reconstruction from the
// projection. No output storage or backend action occurs in this helper.
[[nodiscard]] bool matches_expected(const Roster& roster, std::span<const Expected> expected) noexcept;

}  // namespace flitzzip::clean_decoded_roster

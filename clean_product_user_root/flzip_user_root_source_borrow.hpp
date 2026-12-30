#pragma once

// Original bounded source-only bridge over a ready native-shaped Session.
// No actual OS bridge, raw handle exposure, destination or output authority.
#include "flzip_user_root_native_adapter_backend.hpp"
#include "flzip_raw_create.hpp"

#include <array>
#include <cstddef>
#include <span>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace create = flitzzip::clean_raw_v1_create;

inline constexpr std::size_t borrow_chain_nodes = absolute_depth + 1U + raw::max_segments;
inline constexpr std::size_t borrow_hash_blocks = 2U * max_hash_blocks_one_pass;
inline constexpr std::size_t borrow_callbacks = 4U * raw::max_members;
static_assert(borrow_chain_nodes == 25U && borrow_hash_blocks == 32912U && borrow_callbacks == 256U);

enum class BorrowCode { unused, active, complete, input, stopped, known_refused, integrity, unknown };
struct BorrowReceipt {
    BorrowCode result{BorrowCode::unused};
    std::size_t semantic_calls{}, hash_blocks{}, logical_open{}, read_complete{}, verify_complete{}, logical_close{};
    bool independent_source_mismatch{}, sticky_unknown{};
};

// Source-only R0. Session, Plan, NativeCalls and this object are stable,
// disjoint and retained through terminal unknown. The real NativeCalls
// bridge must complete/retire every native borrow before returning; unknown
// raw work may use only separately retained owned scratch, never caller
// output or expected spans. Logical source close never closes a raw owner.
// A callback with overlapping/out-of-contract caller storage has no
// admitted successor: refuse unknown without writing potentially aliased
// representation, retain the active Session, and require the caller to stop.
// This bridge does not supply destination parent or staging/publication authority.
class SourceBorrowBridge final {
  public:
    explicit SourceBorrowBridge(Session& session) noexcept : session_(session) {}
    SourceBorrowBridge(const SourceBorrowBridge&) = delete;
    SourceBorrowBridge& operator=(const SourceBorrowBridge&) = delete;
    SourceBorrowBridge(SourceBorrowBridge&&) = delete;
    SourceBorrowBridge& operator=(SourceBorrowBridge&&) = delete;
    ~SourceBorrowBridge() = default;
    [[nodiscard]] BorrowReceipt begin() noexcept;
    [[nodiscard]] BorrowReceipt receipt() const noexcept;
    [[nodiscard]] create::Parent source_parent() const noexcept {
        return result_ == BorrowCode::active ? parent_ : create::Parent{};
    }
    [[nodiscard]] std::span<const create::ExpectedSource> roster() const& noexcept {
        return result_ == BorrowCode::active ? std::span<const create::ExpectedSource>(roster_).first(count_)
                                             : std::span<const create::ExpectedSource>{};
    }
    std::span<const create::ExpectedSource> roster() const&& = delete;

    [[nodiscard]] create::Outcome open_source(const create::Parent&, const create::SourceRecord&,
                                              create::Owner&) noexcept;
    [[nodiscard]] create::ReadReceipt read_source(const create::Owner&, raw::Output) noexcept;
    [[nodiscard]] create::Outcome verify_source(const create::Owner&, raw::View) noexcept;
    [[nodiscard]] create::Outcome close_source(const create::Owner&) noexcept;
    // Explicit source-only terminal. No raw retirement while logical
    // leases remain. Future output composition must hold the Session
    // across its separate known/unknown output terminal.
    [[nodiscard]] BorrowReceipt finish() noexcept;

  private:
    enum class LogicalLife { empty, held, closed };
    Session& session_;
    std::array<create::ExpectedSource, raw::max_members> roster_{};
    std::array<std::size_t, raw::max_members> offsets_{};
    std::array<LogicalLife, raw::max_members> lives_{};
    std::array<Byte, scratch_bytes> scratch_{};
    StreamHash hash_{};
    create::Parent parent_{};
    std::size_t count_{}, opened_{}, read_{}, verified_{}, closed_{}, hash_blocks_{};
    BorrowCode result_{BorrowCode::unused};
    bool owns_budget_{}, finished_{};

    [[nodiscard]] bool aliases(const void*, std::size_t) const noexcept;
    [[nodiscard]] bool preflight() noexcept;
    [[nodiscard]] create::Outcome poison() noexcept;
    [[nodiscard]] create::Outcome fail(Outcome) noexcept;
    [[nodiscard]] create::Outcome pass_failure(Outcome) noexcept;
    [[nodiscard]] bool retire_hash() noexcept;
    [[nodiscard]] Outcome chain_gate(std::size_t) noexcept;
    [[nodiscard]] create::Owner expected_owner(std::size_t) const noexcept;
    [[nodiscard]] std::size_t find_owner(const create::Owner&) const noexcept;
    [[nodiscard]] create::Outcome pass(std::size_t, raw::Output, raw::View, bool) noexcept;
};
static_assert(sizeof(SourceBorrowBridge) <= 16384U);

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

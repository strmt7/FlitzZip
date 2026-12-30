#include "flzip_user_root_source_borrow.hpp"

#include <algorithm>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
constexpr std::uint64_t parent_token_base = 0x10000U;
constexpr std::uint64_t owner_token_base = 0x20000U;
constexpr std::uint32_t seek_begin = 0U;
constexpr std::uint32_t seek_current = 1U;
[[nodiscard]] create::Identity to_create(const Identity& id) noexcept {
    return {id.volume, id.high, id.low};
}
[[nodiscard]] bool overlap(const void* a, std::size_t an, const void* b, std::size_t bn) noexcept {
    if (an == 0U || bn == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < an : x - y < bn;
}
[[nodiscard]] bool same_parent(const create::Parent& a, const create::Parent& b) noexcept {
    return a.identity == b.identity && a.lease == b.lease && a.ordinary_directory == b.ordinary_directory &&
           a.no_reparse == b.no_reparse && a.private_staging == b.private_staging;
}
}  // namespace

bool SourceBorrowBridge::aliases(const void* p, std::size_t n) const noexcept {
    if (n == 0U)
        return false;
    return p == nullptr || overlap(p, n, this, sizeof(*this)) || overlap(p, n, &session_, sizeof(session_)) ||
           overlap(p, n, &session_.plan_, sizeof(session_.plan_)) ||
           overlap(p, n, &session_.stop_, sizeof(session_.stop_)) ||
           (session_.source_roster_ != nullptr && overlap(p, n, session_.source_roster_, sizeof(SourceRoster))) ||
           overlap(p, n, session_.call_storage_.data(), session_.call_storage_.size()) ||
           overlap(p, n, session_.backend_.joined_external_raws_.data(),
                   session_.backend_.joined_external_raws_.size_bytes());
}
BorrowReceipt SourceBorrowBridge::receipt() const noexcept {
    return {result_,
            owns_budget_ ? session_.backend_.borrow_semantic_calls_ : 0U,
            hash_blocks_ + hash_.blocks(),
            opened_,
            read_,
            verified_,
            closed_,
            result_ == BorrowCode::integrity,
            result_ == BorrowCode::unknown};
}
bool SourceBorrowBridge::preflight() noexcept {
    auto& b = session_.backend_;
    const auto& p = session_.plan_;
    if (session_.result_ != SessionCode::ready || session_.state_.status() != Status::ready ||
        (session_.joined_active_ && session_.joined_borrow_ != this) || b.sticky_ || b.borrow_active_ ||
        b.borrow_used_ || b.hash_token_ != 0U || b.active_file_ != no_node || !session_.admitted() || !p.ready() ||
        p.file_count() == 0U || p.file_count() > raw::max_members || p.source() >= p.count() ||
        b.opened_ != b.planned_count() || (session_.source_roster_ != nullptr && !session_.source_witnesses_valid()))
        return false;
    const auto slots = session_.state_.slots();
    if (slots.size() != p.count() || session_.digests().size() != p.file_count())
        return false;
    for (std::size_t i = 0U; i < slots.size(); ++i) {
        if (!b.planned_node(static_cast<Index>(i)))
            continue;  // validated exact omitted empties above
        if (!b.node_owner(static_cast<Index>(i), static_cast<Token>(i) + 1U) || !b.nodes_[i].admitted ||
            slots[i].life != Life::held || slots[i].owner != static_cast<Token>(i) + 1U ||
            slots[i].admitted != b.nodes_[i].mark)
            return false;
    }
    const auto& source = slots[p.source()].admitted;
    if (source.kind != Kind::directory || !source.ordinary || !source.no_reparse || source.identity.volume == 0U ||
        (source.identity.high == 0U && source.identity.low == 0U))
        return false;
    std::size_t logical = 0U;
    for (std::size_t i = 0U; i < p.file_count(); ++i) {
        const auto n = p.file(i);
        if (n >= p.count())
            return false;
        const auto node = p.node(n);
        const auto& mark = slots[n].admitted;
        if (node.kind != Kind::regular || mark.kind != Kind::regular || b.nodes_[n].completed_passes != 2U ||
            node.path.empty() || node.path.size() > raw::max_path || mark.extent > raw::max_member ||
            mark.extent > raw::max_logical - logical || mark.identity.volume != source.identity.volume ||
            (mark.identity.high == 0U && mark.identity.low == 0U) || mark.identity == source.identity ||
            (i != 0U && roster_[i - 1U].path >= node.path))
            return false;
        for (std::size_t j = 0U; j < i; ++j)
            if (roster_[j].identity == to_create(mark.identity))
                return false;
        offsets_[i] = logical;
        roster_[i] = {node.path, static_cast<std::size_t>(mark.extent), to_create(mark.identity)};
        logical += static_cast<std::size_t>(mark.extent);
    }
    if (logical != session_.logical_extent())
        return false;
    count_ = p.file_count();
    parent_ = {to_create(source.identity), parent_token_base + static_cast<std::uint64_t>(p.source()), true, true,
               false};
    return true;
}
create::Outcome SourceBorrowBridge::poison() noexcept {
    static_cast<void>(session_.backend_.poison());
    result_ = BorrowCode::unknown;
    session_.result_ = SessionCode::unknown;
    return create::Outcome::unknown;
}
create::Outcome SourceBorrowBridge::fail(Outcome status) noexcept {
    if (status == Outcome::known_ok)
        return create::Outcome::known_ok;
    if (status == Outcome::unknown || session_.backend_.sticky_)
        return poison();
    result_ = session_.backend_.gate_ == GateReason::stopped ? BorrowCode::stopped : BorrowCode::known_refused;
    return create::Outcome::known_refused;
}
bool SourceBorrowBridge::retire_hash() noexcept {
    if (hash_.life() == HashLife::empty || hash_.life() == HashLife::retired)
        return true;
    const auto used = hash_.blocks();
    if (hash_blocks_ > borrow_hash_blocks || used > borrow_hash_blocks - hash_blocks_ || !hash_.retire())
        return false;
    hash_blocks_ += used;
    return true;
}
create::Outcome SourceBorrowBridge::pass_failure(Outcome status) noexcept {
    if (status == Outcome::unknown || session_.backend_.sticky_)
        return poison();
    if (!retire_hash())
        return poison();
    return fail(status);
}
BorrowReceipt SourceBorrowBridge::begin() noexcept {
    if (result_ != BorrowCode::unused)
        return receipt();
    // Out-of-contract representation overlap is non-mutating; the caller
    // must stop with no callbacks or inferred retirement.
    if (overlap(this, sizeof(*this), &session_, sizeof(session_)) ||
        overlap(this, sizeof(*this), &session_.plan_, sizeof(session_.plan_)) ||
        overlap(this, sizeof(*this), &session_.stop_, sizeof(session_.stop_)) ||
        (session_.source_roster_ != nullptr &&
         overlap(this, sizeof(*this), session_.source_roster_, sizeof(SourceRoster))) ||
        overlap(this, sizeof(*this), session_.call_storage_.data(), session_.call_storage_.size()) ||
        overlap(this, sizeof(*this), session_.backend_.joined_external_raws_.data(),
                session_.backend_.joined_external_raws_.size_bytes()))
        return {BorrowCode::input};
    if (!preflight()) {
        result_ = BorrowCode::input;
        return receipt();
    }
    auto& b = session_.backend_;
    b.borrow_used_ = true;
    if (session_.stop_.load(std::memory_order_relaxed)) {
        result_ = BorrowCode::stopped;
        finished_ = true;
        return receipt();
    }
    b.borrow_active_ = true;
    owns_budget_ = true;
    result_ = BorrowCode::active;
    if (const auto v = b.finish_gate(); v != Outcome::known_ok)
        static_cast<void>(fail(v));
    return receipt();
}
Outcome SourceBorrowBridge::chain_gate(std::size_t ordinal) noexcept {
    auto& b = session_.backend_;
    const auto& p = session_.plan_;
    if (ordinal >= count_ || b.sticky_ || !b.borrow_active_)
        return b.poison();
    if (const auto v = b.repeat_map(); v != Outcome::known_ok)
        return v;
    if (const auto v = b.repeat_token(); v != Outcome::known_ok)
        return v;
    std::array<Index, borrow_chain_nodes> chain{};
    std::size_t length = 0U;
    auto n = p.file(ordinal);
    while (n != no_node) {
        if (!b.planned_node(n) || length == chain.size())
            return b.poison();
        chain[length++] = n;
        const auto parent = p.node(n).parent;
        if (parent != no_node && parent >= n)
            return b.poison();
        n = parent;
    }
    if (length == 0U || chain[length - 1U] != 0U)
        return b.poison();
    for (std::size_t i = length; i > 0U; --i)
        if (const auto v = b.current_gate(chain[i - 1U]); v != Outcome::known_ok)
            return v;
    return Outcome::known_ok;
}
create::Owner SourceBorrowBridge::expected_owner(std::size_t i) const noexcept {
    return {roster_[i].identity, owner_token_base + static_cast<std::uint64_t>(i)};
}
std::size_t SourceBorrowBridge::find_owner(const create::Owner& owner) const noexcept {
    if (owner.token < owner_token_base || owner.token - owner_token_base >= count_)
        return count_;
    const auto i = static_cast<std::size_t>(owner.token - owner_token_base);
    return owner == expected_owner(i) && lives_[i] == LogicalLife::held ? i : count_;
}
create::Outcome SourceBorrowBridge::open_source(const create::Parent& parent, const create::SourceRecord& record,
                                                create::Owner& owner) noexcept {
    if (result_ == BorrowCode::unknown)
        return create::Outcome::unknown;
    if (finished_ || !owns_budget_ || result_ != BorrowCode::active)
        return create::Outcome::known_refused;
    if (aliases(&owner, sizeof(owner)) || overlap(&owner, sizeof(owner), &parent, sizeof(parent)) ||
        overlap(&owner, sizeof(owner), &record, sizeof(record)))
        return create::Outcome::unknown;
    if (opened_ >= count_ || read_ != 0U || verified_ != 0U || closed_ != 0U || owner != create::Owner{} ||
        !same_parent(parent, parent_) || record.path_size == 0U || record.path_size > raw::max_path ||
        record.name() != roster_[opened_].path || record.extent != roster_[opened_].extent ||
        record.offset != offsets_[opened_] || record.identity != roster_[opened_].identity ||
        lives_[opened_] != LogicalLife::empty)
        return poison();
    if (const auto v = chain_gate(opened_); v != Outcome::known_ok)
        return fail(v);
    owner = expected_owner(opened_);
    lives_[opened_] = LogicalLife::held;
    ++opened_;
    return create::Outcome::known_ok;
}
create::Outcome SourceBorrowBridge::pass(std::size_t i, raw::Output output, raw::View expected, bool verify) noexcept {
    auto& b = session_.backend_;
    const auto node = session_.plan_.file(i);
    auto& slot = b.nodes_[node].owner;
    const auto extent = roster_[i].extent;
    if (const auto v = chain_gate(i); v != Outcome::known_ok)
        return fail(v);
    if (!hash_.begin(extent))
        return poison();
    if (const auto v = b.issue(); v != Outcome::known_ok)
        return pass_failure(v);
    const auto seek = b.calls_.position(slot.raw, 0, seek_begin);
    if (seek.result.value != 1 || seek.cursor < 0) {
        slot.life = Life::unknown;
        return poison();
    }
    if (seek.cursor != 0)
        return pass_failure(Outcome::known_refused);
    bool different = false;
    for (std::size_t offset = 0U;;) {
        const bool eof = offset == extent;
        const auto request = eof ? 1U : std::min(scratch_.size(), extent - offset);
        auto chunk = Output(scratch_).first(request);
        std::fill(chunk.begin(), chunk.end(), Byte{});
        if (const auto v = b.issue(); v != Outcome::known_ok)
            return pass_failure(v);
        const auto before = b.calls_.position(slot.raw, 0, seek_current);
        if (before.result.value != 1 || before.cursor < 0) {
            slot.life = Life::unknown;
            return poison();
        }
        const auto pos = static_cast<std::uint64_t>(before.cursor);
        if (const auto v = admit_read(offset, pos, request); v != Outcome::known_ok)
            return pass_failure(v);
        if (const auto v = b.issue(); v != Outcome::known_ok)
            return pass_failure(v);
        const auto actual = b.calls_.read_file(slot.raw, chunk);
        if (actual.result.value != 1) {
            const auto v = recognize_read({offset, pos, 0U, request, actual.extent, actual.result, eof});
            if (v.outcome == Outcome::unknown) {
                slot.life = Life::unknown;
                return poison();
            }
            return pass_failure(v.outcome);
        }
        if (actual.extent > request) {
            slot.life = Life::unknown;
            return poison();
        }
        if (const auto v = b.issue(); v != Outcome::known_ok)
            return pass_failure(v);
        const auto after = b.calls_.position(slot.raw, 0, seek_current);
        if (after.result.value != 1 || after.cursor < 0) {
            slot.life = Life::unknown;
            return poison();
        }
        const auto v = recognize_read(
            {offset, pos, static_cast<std::uint64_t>(after.cursor), request, actual.extent, actual.result, eof});
        if (v.outcome == Outcome::unknown) {
            slot.life = Life::unknown;
            return poison();
        }
        if (v.outcome != Outcome::known_ok)
            return pass_failure(v.outcome);
        if (eof)
            break;
        if (!hash_.update(chunk) || hash_blocks_ > borrow_hash_blocks ||
            hash_.blocks() > borrow_hash_blocks - hash_blocks_)
            return poison();
        if (verify) {
            const auto wanted = expected.subspan(offset, request);
            if (!std::equal(chunk.begin(), chunk.end(), wanted.begin()))
                different = true;
        } else {
            auto out = output.subspan(offset, request);
            std::copy(chunk.begin(), chunk.end(), out.begin());
        }
        offset += request;
    }
    const auto hash = hash_.finish(true);
    if (hash.outcome != Outcome::known_ok || hash_blocks_ > borrow_hash_blocks ||
        hash_.blocks() > borrow_hash_blocks - hash_blocks_)
        return poison();
    if (hash.digest != session_.state_.digests()[i])
        different = true;
    // Full mark/chain and token/map must be known before exposing an
    // independent byte/digest mismatch. A later unknown always dominates.
    if (const auto v = chain_gate(i); v != Outcome::known_ok)
        return pass_failure(v);
    if (!retire_hash())
        return poison();
    if (different) {
        result_ = BorrowCode::integrity;
        return create::Outcome::known_refused;
    }
    return create::Outcome::known_ok;
}
create::ReadReceipt SourceBorrowBridge::read_source(const create::Owner& owner, raw::Output output) noexcept {
    if (result_ == BorrowCode::unknown)
        return {create::Outcome::unknown, 0U, false};
    if (finished_ || !owns_budget_ || result_ != BorrowCode::active)
        return {create::Outcome::known_refused, 0U, false};
    if (aliases(output.data(), output.size()) || overlap(output.data(), output.size(), &owner, sizeof(owner)))
        return {create::Outcome::unknown, 0U, false};
    const auto i = find_owner(owner);
    if (opened_ != count_ || verified_ != 0U || closed_ != 0U || i >= count_ || i != read_ ||
        output.size() != roster_[i].extent)
        return {poison(), 0U, false};
    const auto v = pass(i, output, {}, false);
    if (v != create::Outcome::known_ok)
        return {v, 0U, false};
    ++read_;
    return {v, output.size(), true};
}
create::Outcome SourceBorrowBridge::verify_source(const create::Owner& owner, raw::View expected) noexcept {
    if (result_ == BorrowCode::unknown)
        return create::Outcome::unknown;
    if (finished_ || !owns_budget_ || result_ != BorrowCode::active)
        return create::Outcome::known_refused;
    if (aliases(expected.data(), expected.size()) || overlap(expected.data(), expected.size(), &owner, sizeof(owner)))
        return create::Outcome::unknown;
    const auto i = find_owner(owner);
    if (opened_ != count_ || read_ != count_ || closed_ != 0U || i >= count_ || i != verified_ ||
        expected.size() != roster_[i].extent)
        return poison();
    const auto v = pass(i, {}, expected, true);
    if (v == create::Outcome::known_ok)
        ++verified_;
    return v;
}
create::Outcome SourceBorrowBridge::close_source(const create::Owner& owner) noexcept {
    if (result_ == BorrowCode::unknown)
        return create::Outcome::unknown;
    if (finished_ || !owns_budget_)
        return create::Outcome::known_refused;
    const auto i = find_owner(owner);
    if (opened_ <= closed_ || i >= count_ || i != opened_ - closed_ - 1U)
        return poison();
    lives_[i] = LogicalLife::closed;
    ++closed_;
    return create::Outcome::known_ok;
}
BorrowReceipt SourceBorrowBridge::finish() noexcept {
    if (finished_ || result_ == BorrowCode::unknown || !owns_budget_)
        return receipt();
    auto& b = session_.backend_;
    if (closed_ != opened_ || !b.borrow_active_ || b.sticky_ ||
        (hash_.life() != HashLife::empty && hash_.life() != HashLife::retired)) {
        static_cast<void>(poison());
        return receipt();
    }
    if (result_ == BorrowCode::active) {
        if (session_.stop_.load(std::memory_order_relaxed))
            result_ = BorrowCode::stopped;
        else if (opened_ != count_ || read_ != count_ || verified_ != count_)
            result_ = BorrowCode::known_refused;
        else if (const auto v = b.finish_gate(); v != Outcome::known_ok)
            static_cast<void>(fail(v));
        else
            result_ = BorrowCode::complete;
    }
    if (result_ == BorrowCode::unknown)
        return receipt();
    b.borrow_active_ = false;
    finished_ = true;
    return receipt();
}

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

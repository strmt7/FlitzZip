#include "flzip_user_root_create_handoff.hpp"

#include <algorithm>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
using C = create::Outcome;
using CS = create::Status;
create::Identity to_create(const Identity& id) noexcept {
    return {id.volume, id.high, id.low};
}
bool overlap(const void* a, std::size_t n, const void* b, std::size_t m) noexcept {
    if (n == 0U || m == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < n : x - y < m;
}
bool contains(View outer, const void* object, std::size_t n) noexcept {
    if (outer.empty() || outer.data() == nullptr || object == nullptr || n == 0U)
        return false;
    const auto a = reinterpret_cast<std::uintptr_t>(outer.data()), b = reinterpret_cast<std::uintptr_t>(object);
    return b >= a && b - a <= outer.size() && n <= outer.size() - static_cast<std::size_t>(b - a);
}
bool valid_raw(std::uint64_t raw) noexcept {
    return raw != 0U && raw <= 0x7fffffffffffffffULL;
}
bool nonzero(const Digest& digest) noexcept {
    return std::any_of(digest.begin(), digest.end(), [](Byte x) { return x != Byte{}; });
}
bool known_borrow_terminal(BorrowCode code) noexcept {
    return code == BorrowCode::complete || code == BorrowCode::stopped || code == BorrowCode::known_refused ||
           code == BorrowCode::integrity;
}
}  // namespace

HandoffReceipt CreateHandoff::receipt() const noexcept {
    std::size_t live = 0U, unknown = 0U;
    for (const auto& slot : destination_slots_) {
        if (slot.life == DirectoryLife::held)
            ++live;
        if (slot.life == DirectoryLife::reserved || slot.life == DirectoryLife::unknown)
            ++unknown;
    }
    const auto out = output_ ? output_->receipt() : OutputReceipt{};
    return {result_,
            state_.status(),
            destination_result_,
            source_.receipt(),
            borrow_.receipt(),
            out,
            join_,
            destination_calls_count_,
            live,
            unknown,
            destination_closed_,
            state_.calls(),
            state_.polls(),
            state_.archive_extent(),
            state_.verified_members(),
            source_finished_,
            source_retired_,
            destination_retired_,
            out.published_known,
            sticky_};
}

bool CreateHandoff::overlaps_input() const noexcept {
    if (overlap(this, sizeof(*this), &source_, sizeof(source_)))
        return true;
    struct Region {
        const void* p;
        std::size_t n;
    };
    const auto* roster = source_.source_roster_;
    const std::array<Region, 8U> regions{{{this, sizeof(*this)},
                                          {&source_, sizeof(source_)},
                                          {&source_.plan_, sizeof(source_.plan_)},
                                          {&source_.stop_, sizeof(source_.stop_)},
                                          {roster, roster == nullptr ? 0U : sizeof(SourceRoster)},
                                          {source_.call_storage_.data(), source_.call_storage_.size()},
                                          {destination_storage_.data(), destination_storage_.size()},
                                          {output_storage_.data(), output_storage_.size()}}};
    for (std::size_t i = 0U; i < regions.size(); ++i)
        for (std::size_t j = 0U; j < i; ++j)
            if (overlap(regions[i].p, regions[i].n, regions[j].p, regions[j].n))
                return true;
    return false;
}
bool CreateHandoff::capture(std::span<JoinedFileWitness> rows) const noexcept {
    if (!source_.source_witnesses_valid() || source_.source_roster_ == nullptr ||
        rows.size() != source_.source_roster_->count())
        return false;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto w = source_.source_file_witness(i);
        rows[i] = {w.index, w.raw, to_create(w.identity)};
    }
    return true;
}
bool CreateHandoff::preflight() noexcept {
    if (!contains(destination_storage_, &destination_calls_, sizeof(DestinationCalls)) ||
        !contains(output_storage_, &output_calls_, sizeof(OutputCalls)) || source_.result_ != SessionCode::ready ||
        source_.source_roster_ == nullptr || source_.joined_active_ || source_.joined_borrow_ != nullptr ||
        !source_.backend_.joined_external_raws_.empty() || source_.backend_.borrow_active_ ||
        source_.backend_.borrow_used_ || !source_.admitted() || !source_.source_witnesses_valid())
        return false;
    chain_ = derive_destination_chain(source_.plan_, *source_.source_roster_);
    if (!chain_.valid)
        return false;
    source_count_ = source_.source_roster_->count();
    raw_only_[0] = source_.source_token_witness().raw;
    if (!valid_raw(raw_only_[0]) || !capture(std::span(captured_).first(source_count_)))
        return false;
    return canonical_join_token(source_.backend_.token_).outcome == Outcome::known_ok;
}

bool CreateHandoff::destination_issue(bool cleanup) noexcept {
    const auto cap = cleanup ? destination_total_max : destination_normal_max;
    if (sticky_ || destination_calls_count_ >= cap) {
        destination_result_ = DestinationCode::unknown;
        sticky_ = true;
        return false;
    }
    ++destination_calls_count_;
    return true;
}
bool CreateHandoff::destination_authority() noexcept {
    if (!destination_issue())
        return false;
    const auto found = destination_calls_.authority(raw_only_[0], std::span(captured_).first(source_count_),
                                                    std::span(destination_raws_).first(destination_used_));
    if (found.outcome == Outcome::known_refused ||
        (found.outcome == Outcome::known_ok &&
         (found.mapping.name() != source_.backend_.mapping_.name() || found.token != source_.backend_.token_))) {
        destination_result_ = DestinationCode::known_refused;
        return false;
    }
    if (found.outcome != Outcome::known_ok) {
        destination_result_ = DestinationCode::unknown;
        sticky_ = true;
        return false;
    }
    return true;
}
bool CreateHandoff::destination_parent(Index index, const Mark& expected, std::uint64_t raw) noexcept {
    if (!destination_issue())
        return false;
    const auto seen = destination_calls_.parent(index, raw, source_.plan_.node(index).path);
    if (seen.outcome != Outcome::known_ok || seen.mark != expected) {
        destination_result_ = DestinationCode::unknown;
        sticky_ = true;
        return false;
    }
    return true;
}
bool CreateHandoff::destination_mark_valid(const DestinationObservation& seen, bool writable,
                                           const create::Identity& parent) const noexcept {
    const auto& m = seen.mark;
    if (seen.outcome != Outcome::known_ok || m.kind != Kind::directory || !m.exact_name || !m.local_ntfs ||
        !m.ordinary || !m.no_reparse || !m.deny_write_delete || m.delete_pending || !m.case_insensitive ||
        m.extent != 0U || m.stream_extent != 0U || m.streams != StreamShape::closed_none || m.links == 0U ||
        m.created < 0 || m.written < 0 || m.changed < 0 || (m.attributes & ~0x21b3U) != 0U ||
        (m.attributes & 0x10U) == 0U || to_create(m.parent) != parent)
        return false;
    if (writable)
        return m.private_destination_acl && nonzero(seen.security) && seen.writable_lease && seen.atomic_no_replace &&
               seen.private_fixed_fixture;
    return !seen.writable_lease && !seen.atomic_no_replace && !seen.private_fixed_fixture;
}
bool CreateHandoff::acquire_destination() noexcept {
    destination_result_ = DestinationCode::active;
    if (source_.stop_.load(std::memory_order_relaxed)) {
        destination_result_ = DestinationCode::stopped;
        return false;
    }
    if (!destination_authority())
        return false;
    auto parent_index = chain_.anchor;
    auto parent_raw = source_.backend_.nodes_[parent_index].owner.raw;
    auto parent_mark = source_.backend_.nodes_[parent_index].mark;
    for (std::size_t i = 0U; i < chain_.count; ++i) {
        if (source_.stop_.load(std::memory_order_relaxed)) {
            destination_result_ = DestinationCode::stopped;
            return false;
        }
        const auto index = chain_.indices[i];
        const auto node = source_.plan_.node(index);
        const auto slash = node.path.find_last_of('\\');
        if (node.parent != parent_index || slash == std::string_view::npos || slash + 1U >= node.path.size()) {
            destination_result_ = DestinationCode::unknown;
            sticky_ = true;
            return false;
        }
        const auto leaf = node.path.substr(slash + 1U);
        const bool writable = i + 1U == chain_.count;
        if (!destination_authority() || !destination_parent(parent_index, parent_mark, parent_raw) ||
            !destination_issue())
            return false;
        auto& slot = destination_slots_[i];
        auto& row = destination_rows_[i];
        slot.life = DirectoryLife::reserved;
        const auto opened = destination_calls_.open(index, parent_raw, leaf, writable);
        row.index = index;
        row.raw = opened.raw;
        row.parent = to_create(parent_mark.identity);
        destination_raws_[i] = opened.raw;
        if (opened.outcome == Outcome::known_refused && opened.raw == 0U) {
            slot = {};
            row = {};
            destination_result_ = DestinationCode::known_refused;
            return false;
        }
        destination_used_ = i + 1U;
        bool raw_distinct = valid_raw(opened.raw) && opened.raw != raw_only_[0];
        for (const auto& held : std::span(captured_).first(source_count_))
            raw_distinct = raw_distinct && held.raw != opened.raw;
        for (std::size_t j = 0U; j < i; ++j)
            raw_distinct = raw_distinct && destination_raws_[j] != opened.raw;
        if (opened.outcome != Outcome::known_ok || !raw_distinct || !destination_issue()) {
            slot.life = DirectoryLife::unknown;
            destination_result_ = DestinationCode::unknown;
            sticky_ = true;
            return false;
        }
        const auto seen = destination_calls_.mark(index, opened.raw, node.path, writable);
        row.identity = to_create(seen.mark.identity);
        if (!destination_mark_valid(seen, writable, row.parent) ||
            !join_distinct_output_owner(row.raw, row.identity, std::span(captured_).first(source_count_), raw_only_[0],
                                        std::span(destination_rows_).first(i))) {
            slot.life = DirectoryLife::unknown;
            destination_result_ = DestinationCode::unknown;
            sticky_ = true;
            return false;
        }
        slot.observed = seen;
        slot.life = DirectoryLife::held;
        if (!destination_parent(parent_index, parent_mark, parent_raw) || !destination_authority())
            return false;
        parent_index = index;
        parent_raw = opened.raw;
        parent_mark = seen.mark;
    }
    for (std::size_t i = 0U; i < chain_.count; ++i) {
        if (!destination_issue())
            return false;
        const auto& row = destination_rows_[i];
        const auto seen =
            destination_calls_.mark(row.index, row.raw, source_.plan_.node(row.index).path, i + 1U == chain_.count);
        if (seen != destination_slots_[i].observed) {
            destination_slots_[i].life = DirectoryLife::unknown;
            destination_result_ = DestinationCode::unknown;
            sticky_ = true;
            return false;
        }
    }
    if (!destination_authority())
        return false;
    if (source_.stop_.load(std::memory_order_relaxed)) {
        destination_result_ = DestinationCode::stopped;
        return false;
    }
    destination_result_ = DestinationCode::ready;
    return true;
}
bool CreateHandoff::retire_destination() noexcept {
    if (sticky_)
        return false;
    for (std::size_t i = destination_used_; i > 0U; --i) {
        auto& slot = destination_slots_[i - 1U];
        auto& row = destination_rows_[i - 1U];
        if (slot.life != DirectoryLife::held || !valid_raw(row.raw) || !destination_issue(true)) {
            slot.life = DirectoryLife::unknown;
            destination_result_ = DestinationCode::unknown;
            sticky_ = true;
            return false;
        }
        slot.life = DirectoryLife::unknown;  // hold exact owner before sole close
        if (destination_calls_.close(row.raw) != Outcome::known_ok) {
            destination_result_ = DestinationCode::unknown;
            sticky_ = true;
            return false;
        }
        slot.life = DirectoryLife::retired;
        row.raw = 0U;
        destination_raws_[i - 1U] = 0U;
        ++destination_closed_;
    }
    destination_retired_ = true;
    if (destination_result_ == DestinationCode::ready)
        destination_result_ = DestinationCode::retired;
    return true;
}
bool CreateHandoff::join_repeat() noexcept {
    if (destination_result_ != DestinationCode::ready || !capture(std::span(repeated_).first(source_count_)))
        return false;
    const std::array<std::uint64_t, 1U> current_token{source_.source_token_witness().raw};
    join_ = verify_exact_join(source_.plan_, *source_.source_roster_, std::span(captured_).first(source_count_),
                              std::span(repeated_).first(source_count_), raw_only_[0], current_token,
                              std::span(destination_rows_).first(destination_used_));
    return join_.admitted;
}
bool CreateHandoff::finish_source() noexcept {
    if (!borrow_started_)
        return true;
    if (source_finished_)
        return known_borrow_terminal(borrow_.receipt().result);
    const auto finished = borrow_.finish();
    if (!known_borrow_terminal(finished.result) || source_.backend_.sticky_)
        return false;
    source_finished_ = true;
    return true;
}
bool CreateHandoff::prepare_output_authority() noexcept {
    if (!join_repeat())
        return false;
    std::size_t count = 0U;
    for (const auto& row : std::span(captured_).first(source_count_))
        excluded_[count++] = {row.raw, row.identity};
    for (std::size_t i = 0U; i + 1U < destination_used_; ++i)
        excluded_[count++] = {destination_rows_[i].raw, destination_rows_[i].identity};
    if (count != join_.exclusions || count > excluded_.size())
        return false;
    const auto& last = destination_rows_[destination_used_ - 1U];
    const auto& mark = destination_slots_[destination_used_ - 1U].observed;
    const auto digest = canonical_join_token(source_.backend_.token_);
    if (digest.outcome != Outcome::known_ok)
        return false;
    output_authority_.logical = {last.identity, output_parent_lease, true, true, true};
    output_authority_.raw = last.raw;
    output_authority_.exact_path = source_.plan_.node(last.index).path;
    const auto& m = mark.mark;
    output_authority_.expected = {last.identity, last.parent,        m.created,
                                  m.attributes,  digest.digest,      mark.security,
                                  m.exact_name,  m.ordinary,         m.local_ntfs,
                                  m.no_reparse,  m.case_insensitive, m.streams == StreamShape::closed_none};
    output_authority_.excluded = std::span(excluded_).first(count);
    output_authority_.call_storage = output_storage_;
    output_authority_.writable_lease = mark.writable_lease;
    output_authority_.atomic_no_replace = mark.atomic_no_replace;
    output_authority_.qualified_private = mark.private_fixed_fixture;
    return true;
}
HandoffReceipt CreateHandoff::poison(HandoffCode code) noexcept {
    sticky_ = true;
    active_ = false;
    result_ = code;
    static_cast<void>(source_.backend_.poison());
    source_.result_ = SessionCode::unknown;
    return receipt();
}
HandoffReceipt CreateHandoff::known_terminal(HandoffCode code) noexcept {
    active_ = false;
    if (sticky_ || (borrow_started_ && !finish_source()))
        return poison();
    if (!retire_destination())
        return poison(HandoffCode::cleanup_unknown);
    source_.backend_.joined_external_raws_ = {};
    source_.joined_borrow_ = nullptr;
    source_.joined_active_ = false;
    const auto retired = source_.retire();
    if (retired.result != SessionCode::retired)
        return poison(HandoffCode::cleanup_unknown);
    source_retired_ = true;
    result_ = code;
    return receipt();
}
HandoffReceipt CreateHandoff::resolve_controller(CS status) noexcept {
    if (status == CS::publication_unknown)
        return poison(HandoffCode::publication_unknown);
    if (status == CS::published_integrity_unknown)
        return poison(HandoffCode::published_integrity_unknown);
    if (status == CS::published_close_unknown)
        return poison(HandoffCode::published_close_unknown);
    if (status == CS::unknown || sticky_)
        return poison();
    if (status == CS::abort_incomplete) {
        active_ = false;
        result_ = HandoffCode::abort_incomplete;  // retain known owner graph; no successor
        return receipt();
    }
    const auto out = output_ ? output_->receipt() : OutputReceipt{};
    if (status == CS::committed) {
        if (!source_finished_ || borrow_.receipt().result != BorrowCode::complete || !state_.published() ||
            !out.published_known || out.phase != OutputPhase::closed_published || !out.stage_closed ||
            out.probe_retained || out.stage_retained)
            return poison();
        return known_terminal(HandoffCode::committed);
    }
    if (status == CS::running || status == CS::unused || state_.published() || out.published_known ||
        out.stage_retained || out.probe_retained || out.sticky_unknown ||
        (output_ && out.phase != OutputPhase::known_refused && out.phase != OutputPhase::absent))
        return poison();
    // The controller can stop before staging without entering begin_staging.
    // Finish the known logical borrow before projecting its typed terminal cause.
    if (borrow_started_ && !finish_source())
        return poison();
    const auto b = borrow_.receipt().result;
    return known_terminal(b == BorrowCode::integrity                                ? HandoffCode::source_integrity
                          : status == CS::stopped_no_io || b == BorrowCode::stopped ? HandoffCode::stopped
                                                                                    : HandoffCode::known_abort);
}

HandoffReceipt CreateHandoff::run() noexcept {
    if (result_ != HandoffCode::unused)
        return receipt();
    if (overlaps_input())
        return {HandoffCode::input};
    if (!preflight()) {
        result_ = HandoffCode::input;
        return receipt();
    }
    result_ = HandoffCode::running;
    source_.joined_active_ = true;
    source_.joined_borrow_ = &borrow_;
    active_ = true;
    if (!acquire_destination()) {
        if (sticky_)
            return poison();
        return known_terminal(destination_result_ == DestinationCode::stopped ? HandoffCode::stopped
                                                                              : HandoffCode::known_refused);
    }
    if (!prepare_output_authority())
        return poison();
    source_.backend_.joined_external_raws_ = std::span(destination_raws_).first(destination_used_);
    borrow_started_ = true;
    const auto begin = borrow_.begin();
    if (begin.result != BorrowCode::active) {
        if (!known_borrow_terminal(begin.result))
            return poison();
        return known_terminal(begin.result == BorrowCode::stopped     ? HandoffCode::stopped
                              : begin.result == BorrowCode::integrity ? HandoffCode::source_integrity
                                                                      : HandoffCode::known_refused);
    }
    const auto status = create::create(*this, state_, borrow_.roster(), borrow_.source_parent(),
                                       output_authority_.logical, source_.plan_.final_leaf());
    return resolve_controller(status);
}

bool CreateHandoff::stop_requested() noexcept {
    return !active_ || sticky_ || source_.stop_.load(std::memory_order_relaxed);
}
C CreateHandoff::open_source(const create::Parent& parent, const create::SourceRecord& expected,
                             create::Owner& owner) noexcept {
    return active_ && !source_finished_ ? borrow_.open_source(parent, expected, owner) : C::unknown;
}
create::ReadReceipt CreateHandoff::read_source(const create::Owner& owner, raw::Output bytes) noexcept {
    return active_ && !source_finished_ ? borrow_.read_source(owner, bytes) : create::ReadReceipt{};
}
C CreateHandoff::verify_source(const create::Owner& owner, raw::View bytes) noexcept {
    return active_ && !source_finished_ ? borrow_.verify_source(owner, bytes) : C::unknown;
}
C CreateHandoff::close_source(const create::Owner& owner) noexcept {
    return active_ && !source_finished_ ? borrow_.close_source(owner) : C::unknown;
}
C CreateHandoff::begin_staging(const create::Parent& parent, std::string_view leaf, create::Owner& owner) noexcept {
    if (!active_ || sticky_ || output_ || !finish_source())
        return C::unknown;
    if (borrow_.receipt().result != BorrowCode::complete)
        return C::known_refused;
    if (!join_repeat())
        return C::unknown;
    output_.emplace(source_.plan_, output_authority_, output_calls_, OutputStageBridge::JoinedTag{}, raw_only_);
    const auto admitted = output_->admit();
    if (admitted.lease != output_parent_lease || admitted.identity != output_authority_.logical.identity)
        return C::unknown;
    return output_->begin_staging(parent, leaf, owner);
}
bool CreateHandoff::output_ready() const noexcept {
    return active_ && !sticky_ && source_finished_ && output_.has_value();
}
create::WriteReceipt CreateHandoff::write_once(const create::Owner& owner, raw::View bytes) noexcept {
    return output_ready() ? output_->write_once(owner, bytes) : create::WriteReceipt{};
}
C CreateHandoff::flush(const create::Owner& owner) noexcept {
    return output_ready() ? output_->flush(owner) : C::unknown;
}
C CreateHandoff::verify_staging(const create::Owner& owner, raw::View bytes) noexcept {
    return output_ready() ? output_->verify_staging(owner, bytes) : C::unknown;
}
C CreateHandoff::prepublish(const create::Parent& parent, const create::Owner& owner, std::string_view leaf,
                            raw::View bytes) noexcept {
    return output_ready() ? output_->prepublish(parent, owner, leaf, bytes) : C::unknown;
}
create::PublishReceipt CreateHandoff::publish_no_replace(const create::Parent& parent, const create::Owner& owner,
                                                         std::string_view leaf) noexcept {
    return output_ready() ? output_->publish_no_replace(parent, owner, leaf) : create::PublishReceipt{};
}
C CreateHandoff::verify_published(const create::Parent& parent, const create::Owner& owner, std::string_view leaf,
                                  raw::View bytes) noexcept {
    return output_ready() ? output_->verify_published(parent, owner, leaf, bytes) : C::unknown;
}
C CreateHandoff::close_staging(const create::Owner& owner) noexcept {
    return output_ready() ? output_->close_staging(owner) : C::unknown;
}
C CreateHandoff::erase_staging(const create::Parent& parent, const create::Owner& owner) noexcept {
    return output_ready() ? output_->erase_staging(parent, owner) : C::unknown;
}
C CreateHandoff::verify_absent(const create::Parent& parent, const create::Owner& owner) noexcept {
    return output_ready() ? output_->verify_absent(parent, owner) : C::unknown;
}

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

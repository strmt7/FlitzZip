#pragma once

// Original portable ownership/receipt policy for the prospective Win32
// archive-create transport. Does not perform or authorize an OS operation.
// The concrete provider must reserve before each direct call, retain every
// returned owner before interpreting any receipt, and independently observe
// native identities, names and authority. The outer Backend still verifies
// all actual source/archive bytes and owns the transaction outcome.
#include "flzip_raw_create_win32_records.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace flitzzip::clean_raw_v1_create::native_shape::win32_policy {
namespace records = win32_records;
inline constexpr Handle invalid_raw = std::numeric_limits<Handle>::max();
inline constexpr std::uint32_t status_missing = 0xc0000034U;
inline constexpr std::uint32_t status_collision = 0xc0000035U;
inline constexpr std::uint32_t status_sentinel = std::numeric_limits<std::uint32_t>::max();
inline constexpr std::uint64_t info_sentinel = std::numeric_limits<std::uint64_t>::max();
inline constexpr std::uint64_t info_opened = 1U;
inline constexpr std::uint64_t info_created = 2U;
inline constexpr std::uint32_t error_file_exists = 80U;
inline constexpr std::uint32_t error_already_exists = 183U;
enum class Acquisition { opened, created, absent, collision, unknown };
struct OpenReceipt {
    std::uint32_t status{status_sentinel};
    std::uint32_t completion{status_sentinel};
    std::uint64_t information{info_sentinel};
};
[[nodiscard]] inline constexpr bool raw_valid(Handle h) noexcept {
    return h != 0U && h != invalid_raw;
}
[[nodiscard]] inline Acquisition classify_open(Handle raw, const OpenReceipt& r, bool create) noexcept {
    const auto expected = create ? info_created : info_opened;
    if (raw_valid(raw) && r.status == 0U && r.completion == 0U && r.information == expected)
        return create ? Acquisition::created : Acquisition::opened;
    const bool failure_receipt = (r.completion == status_sentinel && r.information == info_sentinel) ||
                                 (r.completion == r.status && r.information == 0U);
    if (raw == 0U && failure_receipt) {
        if (!create && r.status == status_missing)
            return Acquisition::absent;
        if (create && r.status == status_collision)
            return Acquisition::collision;
    }
    return Acquisition::unknown;
}
[[nodiscard]] inline Outcome classify_rename(bool ok, std::uint32_t error) noexcept {
    if (ok)
        return error == 0U ? Outcome::known_ok : Outcome::unknown;
    return error == error_file_exists || error == error_already_exists ? Outcome::known_refused : Outcome::unknown;
}
[[nodiscard]] inline Count classify_count(bool ok, std::size_t requested, std::size_t got) noexcept {
    return ok && got <= requested ? Count{Outcome::known_ok, got} : Count{};
}

enum class Role { none, source_directory, source_file, stage, probe };
enum class SlotState { unused, reserved, returned, held, retiring, retired };
struct Record {
    Handle raw{};
    Handle parent{};
    Identity id{};
    Text<raw::max_segment> name{};
    Role role{Role::none};
    SlotState life{SlotState::unused};
    std::size_t extent{};
    std::size_t cursor{};
    std::size_t passes{};
    bool read_failed{};
};

class Policy {
  public:
    explicit Policy(const Plan& plan) noexcept : plan_(plan), next_parent_(plan.source().lease) {
        admitted_ = plan.status() == PlanStatus::ready && raw_valid(plan.source().lease) &&
                    raw_valid(plan.destination().lease) &&
                    plan.source().identity.volume == plan.destination().identity.volume &&
                    ((plan.source().lease == plan.destination().lease) ==
                     (plan.source().identity == plan.destination().identity));
    }
    Policy(const Policy&) = delete;
    Policy& operator=(const Policy&) = delete;
    [[nodiscard]] bool poisoned() const noexcept {
        return poisoned_;
    }
    [[nodiscard]] bool published() const noexcept {
        return published_;
    }
    [[nodiscard]] bool mark_close_pending() const noexcept {
        return delete_marked_ && stage_ != none && stage_ < used_ && slots_[stage_].life != SlotState::retired;
    }
    [[nodiscard]] bool admitted() const noexcept {
        return admitted_;
    }
    [[nodiscard]] std::size_t primitive_calls() const noexcept {
        return charges_;
    }
    [[nodiscard]] std::size_t probes() const noexcept {
        return probes_;
    }
    [[nodiscard]] std::size_t used_slots() const noexcept {
        return used_;
    }
    [[nodiscard]] const Record* slot(std::size_t i) const noexcept {
        return i < used_ ? &slots_[i] : nullptr;
    }
    [[nodiscard]] const Record& probe_slot() const noexcept {
        return probe_;
    }
    [[nodiscard]] bool charge() noexcept {
        if (!live() || charges_ == records::primitive_cap)
            return poison();
        if (mark_close_pending()) {
            // Exactly one charged primitive is admitted after the known mark:
            // the retained staging handle's already-reserved CloseHandle.
            if (action_ != Action::close || action_slot_ != stage_ || slots_[stage_].life != SlotState::retiring ||
                mark_close_charged_)
                return poison();
            mark_close_charged_ = true;
        }
        ++charges_;
        return true;
    }
    [[nodiscard]] bool reserve_source(Handle parent, std::string_view leaf, Kind kind) noexcept {
        if (!idle() || opening_stopped_ || source_named_ != none || next_file_ >= plan_.file_count() ||
            parent != next_parent_ || !records::leaf_ok(leaf))
            return poison();
        const auto* file = plan_.file(next_file_);
        if (file == nullptr)
            return poison();
        const auto path = file->path.view();
        if (next_at_ >= path.size())
            return poison();
        auto end = path.find('/', next_at_);
        const bool last = end == std::string_view::npos;
        if (last)
            end = path.size();
        if (leaf != path.substr(next_at_, end - next_at_) || kind != (last ? Kind::regular : Kind::directory))
            return poison();
        const auto* prefix = last ? nullptr : plan_.prefix(path.substr(0U, end));
        if (!last && prefix == nullptr)
            return poison();
        if (!reserve(parent, leaf, last ? Role::source_file : Role::source_directory,
                     last ? file->identity : prefix->identity, last ? file->extent : 0U))
            return false;
        next_end_ = end;
        next_last_ = last;
        return true;
    }
    [[nodiscard]] bool reserve_stage(Handle parent, std::string_view leaf) noexcept {
        if (!idle() || !sources_complete() || parent != plan_.destination().lease || leaf != plan_.staging() ||
            !initial_stage_absent_ || !initial_final_absent_ || stage_attempted_ || !records::leaf_ok(leaf))
            return poison();
        stage_attempted_ = true;
        return reserve(parent, leaf, Role::stage, {}, 0U);
    }
    // Must be invoked immediately with the raw return, before any metadata
    // calls. A raw alias remains in this reserved record on unknown.
    [[nodiscard]] Outcome capture_acquisition(Handle raw, const OpenReceipt& receipt) noexcept {
        if (!live() || pending_ == none || pending_ >= used_)
            return hold();
        auto& s = slots_[pending_];
        if (s.life != SlotState::reserved)
            return hold();
        s.raw = raw;
        s.life = SlotState::returned;
        const bool stage = s.role == Role::stage;
        const auto r = classify_open(raw, receipt, stage);
        if ((!stage && r == Acquisition::absent) || (stage && r == Acquisition::collision)) {
            s.life = SlotState::retired;
            pending_ = none;
            if (!stage)
                opening_stopped_ = true;
            return Outcome::known_refused;
        }
        if (r != (stage ? Acquisition::created : Acquisition::opened) || !unique_raw(raw, &s))
            return hold();
        return Outcome::known_ok;
    }
    [[nodiscard]] bool admit_acquisition(const Evidence& e) noexcept {
        if (!live() || pending_ == none || pending_ >= used_)
            return poison();
        auto& s = slots_[pending_];
        if (s.life != SlotState::returned || !raw_valid(s.raw) || !unique_raw(s.raw, &s))
            return poison();
        const auto kind = s.role == Role::source_directory ? Kind::directory : Kind::regular;
        if (!evidence_ok(e, kind) || e.extent != s.extent)
            return poison();
        if (s.role == Role::stage) {
            if (!plan_.distinct_staging(e.id))
                return poison();
            s.id = e.id;
            stage_ = pending_;
            stage_match_ = false;
            final_absent_ = false;
        } else {
            if (e.id != s.id)
                return poison();
            source_named_ = pending_;
            ++live_sources_;
        }
        s.life = SlotState::held;
        pending_ = none;
        return true;
    }

    [[nodiscard]] bool reserve_probe(Handle parent, std::string_view leaf) noexcept {
        if (!idle() || probes_ == records::probe_cap || !records::leaf_ok(leaf))
            return poison();
        probe_source_ = source_named_ != none;
        if (probe_source_) {
            const auto& s = slots_[source_named_];
            if (parent != s.parent || leaf != s.name.view() || s.life != SlotState::held)
                return poison();
        } else if (!sources_complete() || parent != plan_.destination().lease ||
                   (leaf != plan_.staging() && leaf != plan_.final_name())) {
            return poison();
        }
        if (!probe_source_ && stage_ != none && slots_[stage_].life == SlotState::retired &&
            (published_ || !delete_marked_ || leaf != plan_.staging() || final_absence_checked_))
            return poison();
        if (!probe_source_ && stage_ == none) {
            if (stage_attempted_ || (leaf == plan_.staging() ? initial_stage_seen_ : initial_final_seen_))
                return poison();
        }
        // Once a present probe is retained, no other call may acquire a
        // successor until its receipt, census, repeat and close all join.
        ++probes_;
        probe_ = {};
        probe_.parent = parent;
        probe_.role = Role::probe;
        probe_.life = SlotState::reserved;
        probe_active_ = true;
        probe_present_ = false;
        probe_ready_ = false;
        probe_evidence_ = {};
        if (!probe_.name.assign(leaf))
            return poison();
        return true;
    }
    [[nodiscard]] Outcome capture_probe(Handle raw, const OpenReceipt& receipt) noexcept {
        if (!live() || !probe_active_ || probe_.life != SlotState::reserved)
            return hold();
        probe_.raw = raw;
        probe_.life = SlotState::returned;
        const auto r = classify_open(raw, receipt, false);
        if (r == Acquisition::absent)
            return Outcome::known_ok;  // exact zero raw only
        if (r != Acquisition::opened || !unique_raw(raw, &probe_))
            return hold();
        probe_present_ = true;
        return Outcome::known_ok;
    }
    [[nodiscard]] bool seal_probe(const Evidence& e, bool exact_census, bool parent_repeat) noexcept {
        if (!live() || !probe_active_ || probe_.life != SlotState::returned || probe_ready_ || !exact_census ||
            !parent_repeat)
            return poison();
        if (probe_present_) {
            if (!raw_valid(probe_.raw) || !evidence_ok(e, e.kind))
                return poison();
            if (probe_source_) {
                const auto& s = slots_[source_named_];
                const auto k = s.role == Role::source_directory ? Kind::directory : Kind::regular;
                if (e.id != s.id || e.kind != k || e.extent != s.extent)
                    return poison();
            }
            probe_evidence_ = e;
            probe_.id = e.id;
            probe_.life = SlotState::held;
        } else if (e != Evidence{} || probe_.raw != 0U || probe_source_) {
            return poison();
        }
        probe_ready_ = true;
        return true;
    }
    [[nodiscard]] bool begin_probe_close() noexcept {
        if (!live() || !probe_active_ || !probe_ready_ || !probe_present_ || probe_.life != SlotState::held)
            return poison();
        probe_.life = SlotState::retiring;
        return true;
    }
    [[nodiscard]] bool finish_probe_close(bool known_closed) noexcept {
        if (!live() || !probe_active_ || probe_.life != SlotState::retiring || !known_closed)
            return poison();
        probe_.life = SlotState::retired;
        return true;
    }
    [[nodiscard]] Named finish_probe() noexcept {
        if (!live() || !probe_active_ || !probe_ready_ ||
            probe_.life != (probe_present_ ? SlotState::retired : SlotState::returned)) {
            static_cast<void>(poison());
            return {};
        }
        const Named out{Outcome::known_ok, probe_present_, probe_evidence_};
        const auto leaf = probe_.name.view();
        if (probe_source_) {
            auto& s = slots_[source_named_];
            if (next_last_) {
                ++next_file_;
                next_at_ = 0U;
                next_parent_ = plan_.source().lease;
            } else {
                next_at_ = next_end_ + 1U;
                next_parent_ = s.raw;
            }
            source_named_ = none;
        } else if (stage_ == none) {
            if (leaf == plan_.staging()) {
                initial_stage_seen_ = true;
                initial_stage_absent_ = !out.present;
            } else {
                initial_final_seen_ = true;
                initial_final_absent_ = !out.present;
            }
        } else {
            const auto& s = slots_[stage_];
            const bool match = out.present && out.evidence.id == s.id && out.evidence.kind == Kind::regular &&
                               out.evidence.extent == s.extent;
            if (leaf == plan_.staging()) {
                stage_match_ = match;
                stage_absent_ = !out.present;
                last_probe_stage_match_ = match;
                if (!published_ && s.passes == 1U)
                    prepublish_stage_ = match;
                if (s.life == SlotState::retired) {
                    final_absence_checked_ = true;
                    terminal_ = true;
                }
            } else {
                final_match_ = match;
                final_absent_ = !out.present;
                last_probe_stage_match_ = false;
                if (!published_ && s.passes == 1U)
                    prepublish_final_ = !out.present;
            }
        }
        probe_active_ = false;
        probe_ready_ = false;
        probe_.life = SlotState::retired;  // known absent has no raw owner
        return out;
    }

    [[nodiscard]] bool begin_read(Handle h, std::size_t offset, std::size_t amount) noexcept {
        if (!idle() || source_named_ != none)
            return poison();
        const auto i = find_held(h);
        if (i == none)
            return poison();
        auto& s = slots_[i];
        const bool source = s.role == Role::source_file;
        const bool stage = s.role == Role::stage;
        if ((!source && !stage) || s.read_failed || offset != s.cursor || s.cursor > s.extent ||
            (source && (next_file_ != plan_.file_count() || s.passes == 2U || opening_stopped_)) ||
            (stage && (!whole_written_ || !flushed_ || s.passes == 3U || delete_marked_)) ||
            amount != (s.cursor == s.extent ? 1U : std::min(chunk_bytes, s.extent - s.cursor)))
            return poison();
        last_probe_stage_match_ = false;
        action_ = Action::read;
        action_slot_ = i;
        requested_ = amount;
        return true;
    }
    [[nodiscard]] Count finish_read(bool ok, std::size_t got) noexcept {
        if (!live() || action_ != Action::read || action_slot_ >= used_)
            return {hold(), 0U};
        auto& s = slots_[action_slot_];
        const auto r = classify_count(ok, requested_, got);
        if (r.outcome != Outcome::known_ok)
            return {hold(), 0U};
        const bool eof = s.cursor == s.extent;
        if ((eof && got != 0U) || (!eof && got != requested_)) {
            s.read_failed = true;
        } else if (eof) {
            ++s.passes;
            s.cursor = 0U;
        } else {
            s.cursor += got;
        }
        clear_action();
        return r;
    }
    [[nodiscard]] bool begin_write(Handle h, std::size_t amount) noexcept {
        if (!idle() || !stage_handle(h) || !stage_match_ || write_attempted_ || amount == 0U ||
            amount > raw::max_complete)
            return poison();
        write_attempted_ = true;
        action_ = Action::write;
        action_slot_ = stage_;
        requested_ = amount;
        return true;
    }
    [[nodiscard]] Count finish_write(bool ok, std::size_t got) noexcept {
        if (!live() || action_ != Action::write || action_slot_ != stage_)
            return {hold(), 0U};
        const auto r = classify_count(ok, requested_, got);
        if (r.outcome != Outcome::known_ok)
            return {hold(), 0U};
        auto& s = slots_[stage_];
        s.extent = got;
        whole_written_ = got == requested_;
        stage_match_ = false;  // old named extent must not authorize later work
        last_probe_stage_match_ = false;
        prepublish_stage_ = false;
        prepublish_final_ = false;
        clear_action();
        return r;
    }
    [[nodiscard]] bool begin_flush(Handle h) noexcept {
        if (!idle() || !stage_handle(h) || !whole_written_ || flush_attempted_)
            return poison();
        flush_attempted_ = true;
        last_probe_stage_match_ = false;
        action_ = Action::flush;
        action_slot_ = stage_;
        return true;
    }
    [[nodiscard]] bool finish_flush(bool ok) noexcept {
        if (!live() || action_ != Action::flush || action_slot_ != stage_ || !ok)
            return poison();
        flushed_ = true;
        clear_action();
        return true;
    }
    [[nodiscard]] bool begin_rename(Handle parent, Handle h, std::string_view from, std::string_view to) noexcept {
        if (!idle() || !stage_handle(h) || parent != plan_.destination().lease || from != plan_.staging() ||
            to != plan_.final_name() || !whole_written_ || !flushed_ || slots_[stage_].passes != 2U ||
            slots_[stage_].read_failed || !stage_match_ || !final_absent_ || !prepublish_stage_ || !prepublish_final_ ||
            rename_attempted_ || delete_marked_)
            return poison();
        rename_attempted_ = true;
        action_ = Action::rename;
        action_slot_ = stage_;
        return true;
    }
    [[nodiscard]] Outcome finish_rename(bool ok, std::uint32_t error) noexcept {
        if (!live() || action_ != Action::rename || action_slot_ != stage_)
            return hold();
        // TRUE is irreversible before any contradictory follow-up result.
        if (ok)
            published_ = true;
        const auto r = classify_rename(ok, error);
        if (r == Outcome::unknown)
            return hold();
        stage_match_ = false;
        stage_absent_ = false;
        final_match_ = false;
        final_absent_ = false;
        last_probe_stage_match_ = false;
        clear_action();
        return r;
    }
    [[nodiscard]] bool begin_erase(Handle parent, Handle h, std::string_view leaf) noexcept {
        if (!idle() || !stage_handle(h) || parent != plan_.destination().lease || leaf != plan_.staging() ||
            published_ || erase_attempted_ || !last_probe_stage_match_)
            return poison();
        erase_attempted_ = true;
        action_ = Action::erase;
        action_slot_ = stage_;
        return true;
    }
    [[nodiscard]] bool finish_erase(bool ok) noexcept {
        if (!live() || action_ != Action::erase || action_slot_ != stage_ || !ok)
            return poison();
        delete_marked_ = true;
        clear_action();
        return true;
    }
    [[nodiscard]] bool begin_close(Handle h) noexcept {
        if (!live() || pending_ != none || probe_active_ || action_ != Action::none || source_named_ != none)
            return poison();
        const auto i = find_held(h);
        if (i == none)
            return poison();
        auto& s = slots_[i];
        if (s.role == Role::stage) {
            if (i != stage_ || (published_ ? (!final_match_ || !stage_absent_ || s.passes != 3U || s.read_failed)
                                           : (!delete_marked_ || !mark_close_pending())))
                return poison();
        } else {
            if (mark_close_pending() || i != last_source_held() || live_sources_ == 0U)
                return poison();
            if (s.role == Role::source_file && (s.passes != 2U || s.read_failed))
                sources_verified_ = false;
            opening_stopped_ = true;  // no new owner after retirement begins
        }
        s.life = SlotState::retiring;  // before native close
        action_ = Action::close;
        action_slot_ = i;
        return true;
    }
    [[nodiscard]] bool finish_close(bool ok) noexcept {
        if (!live() || action_ != Action::close || action_slot_ >= used_ || !ok ||
            slots_[action_slot_].life != SlotState::retiring || (mark_close_pending() && !mark_close_charged_))
            return poison();
        auto& s = slots_[action_slot_];
        s.life = SlotState::retired;
        if (s.role != Role::stage)
            --live_sources_;
        else if (published_)
            terminal_ = true;
        clear_action();
        return true;
    }

  private:
    enum class Action { none, read, write, flush, rename, erase, close };
    static constexpr std::size_t none = std::numeric_limits<std::size_t>::max();
    const Plan& plan_;
    std::array<Record, owner_slot_cap> slots_{};
    Record probe_{};
    Evidence probe_evidence_{};
    std::size_t used_{}, charges_{}, probes_{}, live_sources_{}, next_file_{}, next_at_{}, next_end_{};
    std::size_t pending_{none}, source_named_{none}, stage_{none}, action_slot_{none}, requested_{};
    Handle next_parent_{};
    Action action_{Action::none};
    bool admitted_{}, poisoned_{}, next_last_{}, opening_stopped_{}, sources_verified_{true};
    bool probe_active_{}, probe_source_{}, probe_present_{}, probe_ready_{};
    bool initial_stage_seen_{}, initial_final_seen_{}, initial_stage_absent_{}, initial_final_absent_{};
    bool stage_attempted_{}, stage_match_{}, stage_absent_{}, final_match_{}, final_absent_{};
    bool last_probe_stage_match_{}, write_attempted_{}, whole_written_{}, flush_attempted_{}, flushed_{};
    bool rename_attempted_{}, published_{}, erase_attempted_{}, delete_marked_{}, mark_close_charged_{};
    bool prepublish_stage_{}, prepublish_final_{}, final_absence_checked_{}, terminal_{};

    [[nodiscard]] bool live() const noexcept {
        return admitted_ && !poisoned_ && !terminal_;
    }
    [[nodiscard]] bool idle() const noexcept {
        return live() && !mark_close_pending() && pending_ == none && !probe_active_ && action_ == Action::none;
    }
    [[nodiscard]] bool poison() noexcept {
        poisoned_ = true;
        return false;
    }
    [[nodiscard]] Outcome hold() noexcept {
        static_cast<void>(poison());
        return Outcome::unknown;
    }
    [[nodiscard]] bool sources_complete() const noexcept {
        return next_file_ == plan_.file_count() && source_named_ == none && live_sources_ == 0U && sources_verified_;
    }
    [[nodiscard]] bool evidence_ok(const Evidence& e, Kind k) const noexcept {
        return (k == Kind::regular || k == Kind::directory) && e.kind == k && e.ordinary && e.no_reparse &&
               e.unnamed_stream && e.id.volume == plan_.source().identity.volume &&
               (e.id.low != 0U || e.id.high != 0U) && e.links != 0U &&
               (k == Kind::regular ? (e.links == 1U && e.extent <= raw::max_complete) : e.extent == 0U);
    }
    [[nodiscard]] bool reserve(Handle parent, std::string_view leaf, Role role, Identity id,
                               std::size_t extent) noexcept {
        if (used_ == slots_.size())
            return poison();
        auto& s = slots_[used_];
        s.parent = parent;
        s.id = id;
        s.role = role;
        s.extent = extent;
        s.life = SlotState::reserved;
        pending_ = used_;
        ++used_;
        return s.name.assign(leaf) || poison();
    }
    [[nodiscard]] bool unique_raw(Handle h, const Record* self) const noexcept {
        if (!raw_valid(h) || h == plan_.source().lease || h == plan_.destination().lease)
            return false;
        for (std::size_t i = 0U; i < used_; ++i) {
            const auto& s = slots_[i];
            if (&s != self && s.life != SlotState::retired && s.raw == h)
                return false;
        }
        return &probe_ == self || !probe_active_ || probe_.raw != h;
    }
    [[nodiscard]] std::size_t find_held(Handle h) const noexcept {
        if (!live() || !raw_valid(h))
            return none;
        for (std::size_t i = 0U; i < used_; ++i)
            if (slots_[i].life == SlotState::held && slots_[i].raw == h)
                return i;
        return none;
    }
    [[nodiscard]] std::size_t last_source_held() const noexcept {
        for (std::size_t i = used_; i != 0U; --i)
            if (slots_[i - 1U].life == SlotState::held && slots_[i - 1U].role != Role::stage)
                return i - 1U;
        return none;
    }
    [[nodiscard]] bool stage_handle(Handle h) const noexcept {
        return stage_ != none && find_held(h) == stage_;
    }
    void clear_action() noexcept {
        action_ = Action::none;
        action_slot_ = none;
        requested_ = 0U;
    }
};
}  // namespace flitzzip::clean_raw_v1_create::native_shape::win32_policy

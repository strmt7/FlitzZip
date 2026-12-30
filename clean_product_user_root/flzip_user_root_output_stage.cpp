#include "flzip_user_root_output_stage.hpp"

#include <algorithm>
#include <cstdint>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
using C = create::Outcome;
bool valid_id(const create::Identity& id) noexcept {
    return id.volume != 0U && (id.high != 0U || id.low != 0U);
}
bool valid_raw(std::uint64_t raw) noexcept {
    return raw != 0U && raw <= 0x7fffffffffffffffULL;
}
bool overlap(const void* a, std::size_t an, const void* b, std::size_t bn) noexcept {
    if (an == 0U || bn == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < an : x - y < bn;
}
bool contains(const void* outer, std::size_t outer_size, const void* inner, std::size_t inner_size) noexcept {
    if (outer == nullptr || inner == nullptr || outer_size == 0U || inner_size == 0U)
        return false;
    const auto start = reinterpret_cast<std::uintptr_t>(outer), base = reinterpret_cast<std::uintptr_t>(inner);
    if (base < start)
        return false;
    const auto delta = base - start;
    return delta <= outer_size && inner_size <= outer_size - static_cast<std::size_t>(delta);
}
bool parent_equal(const create::Parent& a, const create::Parent& b) noexcept {
    return a.identity == b.identity && a.lease == b.lease && a.ordinary_directory == b.ordinary_directory &&
           a.no_reparse == b.no_reparse && a.private_staging == b.private_staging;
}
bool stage_stable(const StageMark& a, const StageMark& b) noexcept {
    return a.identity == b.identity && a.parent == b.parent && a.created == b.created && a.attributes == b.attributes &&
           a.links == b.links && a.exact_name == b.exact_name && a.ordinary == b.ordinary &&
           a.local_ntfs == b.local_ntfs && a.no_reparse == b.no_reparse && a.closed_unnamed == b.closed_unnamed &&
           a.private_stage_acl == b.private_stage_acl && a.delete_pending == b.delete_pending;
}
bool nonzero_digest(const Digest& digest) noexcept {
    return std::any_of(digest.begin(), digest.end(), [](Byte x) { return x != Byte{}; });
}
}  // namespace

bool OutputStageBridge::aliases(const void* p, std::size_t n) const noexcept {
    if (n == 0U)
        return false;
    return p == nullptr || overlap(p, n, this, sizeof(*this)) || overlap(p, n, &plan_, sizeof(plan_)) ||
           overlap(p, n, &authority_, sizeof(authority_)) || overlap(p, n, &calls_, sizeof(calls_)) ||
           overlap(p, n, authority_.call_storage.data(), authority_.call_storage.size()) ||
           overlap(p, n, authority_.excluded.data(), authority_.excluded.size_bytes()) ||
           overlap(p, n, raw_only_.data(), raw_only_.size_bytes()) ||
           overlap(p, n, authority_.exact_path.data(), authority_.exact_path.size());
}
bool OutputStageBridge::terminal() const noexcept {
    return phase_ == OutputPhase::unknown || phase_ == OutputPhase::known_refused ||
           phase_ == OutputPhase::abort_incomplete || phase_ == OutputPhase::input || phase_ == OutputPhase::absent ||
           phase_ == OutputPhase::closed_published;
}
bool OutputStageBridge::authority_valid() const noexcept {
    const auto& a = authority_;
    const auto& m = a.expected;
    if (!plan_.ready() || plan_.destination() >= plan_.count() || plan_.file_count() == 0U ||
        plan_.file_count() > raw::max_members || !valid_raw(a.raw) || !valid_id(m.identity) || !valid_id(m.parent) ||
        m.identity == m.parent || m.identity.volume != m.parent.volume || !a.writable_lease || !a.atomic_no_replace ||
        !a.qualified_private || !a.logical.ordinary_directory || !a.logical.no_reparse || !a.logical.private_staging ||
        a.logical.lease != output_parent_lease || a.logical.identity != m.identity || !m.exact_name || !m.ordinary ||
        !m.local_ntfs || !m.no_reparse || !m.case_insensitive || !m.closed_streams || m.created < 0 ||
        (m.attributes & ~0x21b3U) != 0U || (m.attributes & 0x10U) == 0U || !nonzero_digest(m.token) ||
        !nonzero_digest(m.security) || a.excluded.size() < plan_.file_count() + 1U ||
        a.excluded.size() > max_native_owners ||
        !contains(a.call_storage.data(), a.call_storage.size(), &calls_, sizeof(calls_)))
        return false;
    const auto node = plan_.node(plan_.destination());
    if (node.kind != Kind::directory || node.path.empty() || node.path != a.exact_path || plan_.final_leaf().empty() ||
        plan_.staging_leaf().empty() || plan_.final_leaf() == plan_.staging_leaf())
        return false;
    if (!raw_only_.empty() && (raw_only_.size() != 1U || !valid_raw(raw_only_.front()) || raw_only_.front() == a.raw))
        return false;
    for (std::size_t i = 0U; i < a.excluded.size(); ++i) {
        const auto& x = a.excluded[i];
        if (!valid_raw(x.raw) || !valid_id(x.identity) || x.raw == a.raw || x.identity == m.identity ||
            std::find(raw_only_.begin(), raw_only_.end(), x.raw) != raw_only_.end())
            return false;
        for (std::size_t j = 0U; j < i; ++j)
            if (a.excluded[j].raw == x.raw || a.excluded[j].identity == x.identity)
                return false;
    }
    return true;
}
bool OutputStageBridge::raw_valid(std::uint64_t raw_owner, const create::Identity& id) const noexcept {
    if (!valid_raw(raw_owner) || !valid_id(id) || raw_owner == authority_.raw || id == authority_.expected.identity ||
        id.volume != authority_.expected.identity.volume ||
        std::find(raw_only_.begin(), raw_only_.end(), raw_owner) != raw_only_.end())
        return false;
    return std::none_of(authority_.excluded.begin(), authority_.excluded.end(),
                        [&](const ForeignWitness& x) { return x.raw == raw_owner || x.identity == id; });
}
bool OutputStageBridge::parent_arg(const create::Parent& p) const noexcept {
    return parent_equal(p, authority_.logical);
}
bool OutputStageBridge::owner_arg(const create::Owner& o) const noexcept {
    return o == logical_ && o.token == output_stage_token && valid_id(o.identity);
}
bool OutputStageBridge::final_arg(std::string_view leaf) const noexcept {
    return leaf == plan_.final_leaf();
}
std::string_view OutputStageBridge::name(Leaf leaf) const noexcept {
    return leaf == Leaf::staging ? plan_.staging_leaf() : plan_.final_leaf();
}
C OutputStageBridge::poison(OutputHold requested) noexcept {
    if (phase_ == OutputPhase::unknown)
        return C::unknown;
    if (requested == OutputHold::none) {
        requested = closing_published_ ? OutputHold::published_close
                    : published_known_ ? OutputHold::published_integrity
                    : rename_entered_  ? OutputHold::publication
                                       : OutputHold::before_publication;
    }
    hold_ = requested;
    phase_ = OutputPhase::unknown;
    return C::unknown;
}
C OutputStageBridge::rollback() noexcept {
    phase_ = OutputPhase::rollback;
    return C::known_refused;
}
bool OutputStageBridge::issue() noexcept {
    if (terminal() || semantic_ >= output_call_cap) {
        if (!terminal())
            (void)poison();
        return false;
    }
    ++semantic_;
    return true;
}
bool OutputStageBridge::parent_gate() noexcept {
    if (!issue())
        return false;
    const auto observed = calls_.parent(authority_.raw, authority_.exact_path);
    // Own staging creation/rename/delete may change the parent's write/change
    // times, so only stable same-held identity and admitted namespace evidence
    // are equality predicates. Both mutable fields remain typed observations.
    if (observed.outcome != Outcome::known_ok || observed.mark.stable != authority_.expected ||
        observed.mark.written < 0 || observed.mark.changed < 0) {
        (void)poison();
        return false;
    }
    return true;
}
bool OutputStageBridge::stage_gate(Leaf leaf, std::size_t extent, bool rebase) noexcept {
    if (!valid_raw(stage_raw_) || stage_reserved_ || stage_closed_ || !issue()) {
        (void)poison();
        return false;
    }
    const auto found = calls_.stage(stage_raw_, leaf, name(leaf));
    const auto& m = found.mark;
    if (found.outcome != Outcome::known_ok || m.identity != logical_.identity ||
        m.parent != authority_.expected.identity || m.extent != extent || m.stream_extent != extent || m.leaf != leaf ||
        m.links != 1U || !m.exact_name || !m.ordinary || !m.local_ntfs || !m.no_reparse || !m.closed_unnamed ||
        !m.private_stage_acl || m.delete_pending || m.created < 0 || m.written < 0 || m.changed < 0 ||
        (m.attributes & ~0x21b3U) != 0U || (m.attributes & 0x11U) != 0U ||
        (mark_ready_ && (!stage_stable(m, mark_) || (!rebase && m != mark_)))) {
        (void)poison();
        return false;
    }
    mark_ = m;
    mark_ready_ = true;
    return true;
}
OutputStageBridge::Probe OutputStageBridge::probe(Leaf leaf) noexcept {
    if (probe_reserved_ || probe_close_pending_ || probe_raw_ != 0U || !issue()) {
        (void)poison();
        return Probe::unknown;
    }
    probe_reserved_ = true;
    const auto seen = calls_.probe(authority_.raw, leaf, name(leaf));
    probe_raw_ = seen.raw;
    if (seen.shape == ProbeShape::absent && probe_raw_ == 0U && seen.identity == create::Identity{} &&
        seen.exact_parent_leaf) {
        probe_reserved_ = false;
        return Probe::absent;
    }
    if (seen.shape != ProbeShape::held_conflict || !seen.exact_parent_leaf || !raw_valid(probe_raw_, seen.identity) ||
        probe_raw_ == stage_raw_ || seen.identity == logical_.identity) {
        (void)poison();
        return Probe::unknown;
    }
    // A provably acquired foreign probe is read-only. Retire only that owner,
    // never erase or mutate it; refusal/unknown retains it and stops.
    probe_reserved_ = false;
    probe_close_pending_ = true;
    if (!issue() || calls_.close_probe(probe_raw_) != Outcome::known_ok) {
        (void)poison();
        return Probe::unknown;
    }
    probe_raw_ = 0U;
    probe_close_pending_ = false;
    return Probe::conflict;
}
bool OutputStageBridge::retire_hash() noexcept {
    if (blocks_ > output_hash_cap || hash_.blocks() > output_hash_cap - blocks_) {
        (void)poison();
        return false;
    }
    const auto retired_blocks = hash_.blocks();
    if (!hash_.retire()) {
        (void)poison();
        return false;
    }
    blocks_ += retired_blocks;
    return true;
}

create::Parent OutputStageBridge::admit() noexcept {
    if (phase_ != OutputPhase::unused)
        return {};
    // Representation preflight: touching an overlapping owner can be unsafe;
    // no mutation or callback and caller must stop/retain on this refusal.
    if (overlap(this, sizeof(*this), &plan_, sizeof(plan_)) ||
        overlap(this, sizeof(*this), &authority_, sizeof(authority_)) ||
        overlap(this, sizeof(*this), authority_.call_storage.data(), authority_.call_storage.size()) ||
        overlap(&plan_, sizeof(plan_), &authority_, sizeof(authority_)) ||
        overlap(&plan_, sizeof(plan_), authority_.call_storage.data(), authority_.call_storage.size()) ||
        overlap(&authority_, sizeof(authority_), authority_.call_storage.data(), authority_.call_storage.size()) ||
        overlap(this, sizeof(*this), authority_.excluded.data(), authority_.excluded.size_bytes()) ||
        overlap(&plan_, sizeof(plan_), authority_.excluded.data(), authority_.excluded.size_bytes()) ||
        overlap(&authority_, sizeof(authority_), authority_.excluded.data(), authority_.excluded.size_bytes()) ||
        overlap(authority_.excluded.data(), authority_.excluded.size_bytes(), authority_.call_storage.data(),
                authority_.call_storage.size()) ||
        overlap(this, sizeof(*this), raw_only_.data(), raw_only_.size_bytes()) ||
        overlap(&plan_, sizeof(plan_), raw_only_.data(), raw_only_.size_bytes()) ||
        overlap(&authority_, sizeof(authority_), raw_only_.data(), raw_only_.size_bytes()) ||
        overlap(authority_.call_storage.data(), authority_.call_storage.size(), raw_only_.data(),
                raw_only_.size_bytes()) ||
        overlap(authority_.excluded.data(), authority_.excluded.size_bytes(), raw_only_.data(), raw_only_.size_bytes()))
        return {};
    if (!authority_valid()) {
        phase_ = OutputPhase::input;
        return {};
    }
    if (!parent_gate())
        return {};
    phase_ = OutputPhase::admitted;
    return authority_.logical;
}
OutputReceipt OutputStageBridge::receipt() const noexcept {
    return {phase_,
            hold_,
            semantic_,
            blocks_ + hash_.blocks(),
            written_,
            cold_passes_,
            stage_reserved_,
            stage_raw_ != 0U,
            probe_reserved_,
            probe_raw_ != 0U,
            stage_closed_,
            published_known_,
            phase_ == OutputPhase::unknown,
            stage_close_pending_,
            probe_close_pending_,
            delete_entered_};
}

C OutputStageBridge::begin_staging(const create::Parent& parent, std::string_view final,
                                   create::Owner& output) noexcept {
    if (aliases(&output, sizeof(output)))
        return C::unknown;
    if (terminal())
        return C::unknown;
    if (phase_ != OutputPhase::admitted || !parent_arg(parent) || !final_arg(final) || output != create::Owner{})
        return poison();
    if (!parent_gate())
        return C::unknown;
    const auto final_probe = probe(Leaf::final);
    if (final_probe == Probe::unknown)
        return C::unknown;
    if (final_probe == Probe::conflict) {
        if (!parent_gate())
            return C::unknown;
        phase_ = OutputPhase::known_refused;
        return C::known_refused;
    }
    const auto stage_probe = probe(Leaf::staging);
    if (stage_probe == Probe::unknown)
        return C::unknown;
    if (stage_probe == Probe::conflict) {
        if (!parent_gate())
            return C::unknown;
        phase_ = OutputPhase::known_refused;
        return C::known_refused;
    }
    if (!issue())
        return C::unknown;
    stage_reserved_ = true;
    const auto fresh = calls_.create_new(authority_.raw, name(Leaf::staging));
    stage_raw_ = fresh.raw;
    if (fresh.outcome == Outcome::known_refused && stage_raw_ == 0U && fresh.identity == create::Identity{}) {
        stage_reserved_ = false;
        if (!parent_gate())
            return C::unknown;
        phase_ = OutputPhase::known_refused;
        return C::known_refused;
    }
    if (fresh.outcome != Outcome::known_ok || !raw_valid(stage_raw_, fresh.identity))
        return poison();
    logical_ = {fresh.identity, output_stage_token};
    stage_reserved_ = false;
    if (!stage_gate(Leaf::staging, 0U) || !parent_gate())
        return C::unknown;
    output = logical_;
    phase_ = OutputPhase::staging;
    return C::known_ok;
}

create::WriteReceipt OutputStageBridge::write_once(const create::Owner& owner, View archive) noexcept {
    if (aliases(archive.data(), archive.size()))
        return {C::unknown, 0U};
    if (terminal())
        return {C::unknown, written_};
    if (phase_ != OutputPhase::staging || !owner_arg(owner))
        return {poison(), written_};
    if (archive.size() < output_min_complete || archive.size() > raw::max_complete)
        return {rollback(), 0U};
    if (!parent_gate() || !stage_gate(Leaf::staging, 0U))
        return {C::unknown, written_};
    if (!hash_.begin_complete_archive(archive.size()))
        return {poison(), written_};
    while (written_ < archive.size()) {
        const auto n = std::min(scratch_.size(), archive.size() - written_);
        auto owned = std::span<Byte>(scratch_).first(n);
        std::copy_n(archive.data() + written_, n, owned.data());
        // Hash the independent captured caller bytes before any write callback.
        if (!hash_.update(View(owned)))
            return {poison(), written_};
        if (!issue())
            return {C::unknown, written_};
        const auto result = calls_.write(stage_raw_, written_, View(owned));
        if ((result.outcome != Outcome::known_ok && result.outcome != Outcome::known_refused) ||
            result.before != written_ || result.count > n || result.eof || result.after != written_ + result.count ||
            (result.outcome == Outcome::known_refused && result.count == n))
            return {poison(), written_};
        written_ += result.count;
        if (result.count != n) {
            if (!retire_hash() || !stage_gate(Leaf::staging, written_, true) || !parent_gate())
                return {C::unknown, written_};
            return {rollback(), written_};  // exact short write, no continuation
        }
        if (!std::equal(owned.begin(), owned.end(), archive.data() + written_ - n))
            return {poison(), written_};
    }
    // Known finite input/count completion, NOT an assertion of native EOF.
    const auto hash_result = hash_.finish(true);
    if (hash_result.outcome != Outcome::known_ok)
        return {poison(), written_};
    expected_ = hash_result.digest;
    hash_ready_ = true;
    if (!retire_hash() || !stage_gate(Leaf::staging, written_, true) || !parent_gate())
        return {C::unknown, written_};
    phase_ = OutputPhase::written;
    return {C::known_ok, written_};
}

C OutputStageBridge::flush(const create::Owner& owner) noexcept {
    if (terminal())
        return C::unknown;
    if (phase_ != OutputPhase::written || !owner_arg(owner))
        return poison();
    if (!parent_gate() || !stage_gate(Leaf::staging, written_) || !issue())
        return C::unknown;
    const auto result = calls_.flush(stage_raw_);
    if (result != Outcome::known_ok && result != Outcome::known_refused)
        return poison();
    if (!stage_gate(Leaf::staging, written_, true) || !parent_gate())
        return C::unknown;
    if (result == Outcome::known_refused)
        return rollback();
    phase_ = OutputPhase::flushed;
    return C::known_ok;
}

OutputStageBridge::Cold OutputStageBridge::cold(Leaf leaf, View archive, bool stage_absence) noexcept {
    if (!hash_ready_ || archive.size() != written_ || !parent_gate() || !stage_gate(leaf, written_)) {
        if (!terminal())
            (void)poison();
        return Cold::unknown;
    }
    if (stage_absence && probe(Leaf::staging) != Probe::absent) {
        (void)poison();
        return Cold::unknown;
    }
    if (!issue())
        return Cold::unknown;
    const auto pos = calls_.seek_zero(stage_raw_);
    if (pos.outcome != Outcome::known_ok || pos.cursor != 0U || !hash_.begin_complete_archive(written_)) {
        (void)poison();
        return Cold::unknown;
    }
    std::size_t cursor = 0U;
    bool matched = true;
    while (cursor < written_) {
        const auto n = std::min(scratch_.size(), written_ - cursor);
        auto owned = std::span<Byte>(scratch_).first(n);
        std::fill(owned.begin(), owned.end(), Byte{});
        if (!issue())
            return Cold::unknown;
        const auto read = calls_.read(stage_raw_, cursor, owned);
        if (read.outcome != Outcome::known_ok || read.before != cursor || read.count != n || read.after != cursor + n ||
            read.eof) {
            (void)poison();
            return Cold::unknown;
        }
        if (!std::equal(owned.begin(), owned.end(), archive.data() + cursor))
            matched = false;
        if (!hash_.update(View(owned))) {
            (void)poison();
            return Cold::unknown;
        }
        cursor += n;
    }
    if (!issue())
        return Cold::unknown;
    auto eof_buf = std::span<Byte>(scratch_).first(1U);
    eof_buf[0] = Byte{};
    const auto eof = calls_.read(stage_raw_, cursor, eof_buf);
    if (eof.outcome != Outcome::known_ok || eof.before != cursor || eof.after != cursor || eof.count != 0U ||
        !eof.eof) {
        (void)poison();
        return Cold::unknown;
    }
    const auto digest = hash_.finish(true);
    if (digest.outcome != Outcome::known_ok) {
        (void)poison();
        return Cold::unknown;
    }
    matched = matched && digest.digest == expected_;
    if (!retire_hash() || !stage_gate(leaf, written_))
        return Cold::unknown;
    if (stage_absence && probe(Leaf::staging) != Probe::absent) {
        (void)poison();
        return Cold::unknown;
    }
    ++cold_passes_;
    return matched ? Cold::match : Cold::mismatch;
}

C OutputStageBridge::verify_staging(const create::Owner& owner, View archive) noexcept {
    if (aliases(archive.data(), archive.size()))
        return C::unknown;
    if (terminal())
        return C::unknown;
    if (phase_ != OutputPhase::flushed || !owner_arg(owner))
        return poison();
    if (archive.size() != written_)
        return rollback();
    const auto result = cold(Leaf::staging, archive, false);
    if (result == Cold::unknown || !parent_gate())
        return C::unknown;
    if (result == Cold::mismatch)
        return rollback();
    phase_ = OutputPhase::verified;
    return C::known_ok;
}
C OutputStageBridge::prepublish(const create::Parent& parent, const create::Owner& owner, std::string_view final,
                                View archive) noexcept {
    if (aliases(archive.data(), archive.size()))
        return C::unknown;
    if (terminal())
        return C::unknown;
    if (phase_ != OutputPhase::verified || !parent_arg(parent) || !owner_arg(owner) || !final_arg(final))
        return poison();
    if (archive.size() != written_)
        return rollback();
    const auto result = cold(Leaf::staging, archive, false);
    if (result == Cold::unknown)
        return C::unknown;
    if (result == Cold::mismatch) {
        if (!parent_gate())
            return C::unknown;
        return rollback();
    }
    const auto found = probe(Leaf::final);
    if (found == Probe::unknown || !parent_gate())
        return C::unknown;
    if (found == Probe::conflict)
        return rollback();
    phase_ = OutputPhase::prepared;
    return C::known_ok;
}
create::PublishReceipt OutputStageBridge::publish_no_replace(const create::Parent& parent, const create::Owner& owner,
                                                             std::string_view final) noexcept {
    if (terminal())
        return {};
    if (phase_ != OutputPhase::prepared || !parent_arg(parent) || !owner_arg(owner) || !final_arg(final)) {
        (void)poison();
        return {};
    }
    if (!parent_gate() || !stage_gate(Leaf::staging, written_))
        return {};
    const auto before = probe(Leaf::final);
    if (before == Probe::unknown)
        return {};
    if (before == Probe::conflict) {
        if (!stage_gate(Leaf::staging, written_) || !parent_gate())
            return {};
        (void)rollback();
        return {C::known_refused, false, false, true};
    }
    if (!issue())
        return {};
    rename_entered_ = true;
    const auto renamed = calls_.rename_no_replace(authority_.raw, stage_raw_, name(Leaf::final));
    if (renamed == Outcome::known_refused) {
        if (!stage_gate(Leaf::staging, written_))
            return {};
        const auto after = probe(Leaf::final);
        if (after == Probe::unknown || !parent_gate())
            return {};
        rename_entered_ = false;  // only now exact no replacement/unchanged stage known
        (void)rollback();
        return {C::known_refused, false, false, true};
    }
    if (renamed != Outcome::known_ok) {
        (void)poison();
        return {};
    }
    if (!stage_gate(Leaf::final, written_, true))
        return {};
    if (probe(Leaf::staging) != Probe::absent) {
        (void)poison();
        return {};
    }
    if (!parent_gate())
        return {};
    published_known_ = true;
    phase_ = OutputPhase::published;
    return {C::known_ok, true, true, false};
}
C OutputStageBridge::verify_published(const create::Parent& parent, const create::Owner& owner, std::string_view final,
                                      View archive) noexcept {
    if (aliases(archive.data(), archive.size()))
        return C::unknown;
    if (terminal())
        return C::unknown;
    if (phase_ != OutputPhase::published || !parent_arg(parent) || !owner_arg(owner) || !final_arg(final))
        return poison();
    const auto result = cold(Leaf::final, archive, true);
    if (result == Cold::unknown || !parent_gate())
        return C::unknown;
    if (result != Cold::match)
        return poison();
    phase_ = OutputPhase::published_verified;
    return C::known_ok;
}

C OutputStageBridge::erase_staging(const create::Parent& parent, const create::Owner& owner) noexcept {
    if (terminal())
        return C::unknown;
    const bool prepublication = phase_ == OutputPhase::staging || phase_ == OutputPhase::written ||
                                phase_ == OutputPhase::flushed || phase_ == OutputPhase::verified ||
                                phase_ == OutputPhase::prepared || phase_ == OutputPhase::rollback;
    if (!prepublication || rename_entered_ || published_known_ || !parent_arg(parent) || !owner_arg(owner))
        return poison();
    if (!parent_gate() || !stage_gate(Leaf::staging, written_) || !issue())
        return C::unknown;
    delete_entered_ = true;
    const auto erased = calls_.mark_delete(stage_raw_);
    if (erased == Outcome::known_refused) {
        phase_ = OutputPhase::abort_incomplete;
        return C::known_refused;
    }
    if (erased != Outcome::known_ok)
        return poison();
    // Disposition known; no more stage metadata, read or write. Only close.
    phase_ = OutputPhase::marked_delete;
    return C::known_ok;
}
C OutputStageBridge::close_staging(const create::Owner& owner) noexcept {
    if (terminal())
        return C::unknown;
    closing_published_ = phase_ == OutputPhase::published_verified;
    const bool deleting = phase_ == OutputPhase::marked_delete;
    if ((!closing_published_ && !deleting) || !owner_arg(owner) || !valid_raw(stage_raw_) || stage_closed_)
        return poison();
    if (!parent_gate())
        return C::unknown;
    if (closing_published_ && !stage_gate(Leaf::final, written_))
        return C::unknown;
    stage_close_pending_ = true;
    if (!issue() || calls_.close_stage(stage_raw_) != Outcome::known_ok)
        return poison();
    stage_raw_ = 0U;
    stage_closed_ = true;
    stage_close_pending_ = false;
    if (!parent_gate())
        return C::unknown;
    phase_ = closing_published_ ? OutputPhase::closed_published : OutputPhase::closed_deleted;
    return C::known_ok;
}
C OutputStageBridge::verify_absent(const create::Parent& parent, const create::Owner& owner) noexcept {
    if (terminal())
        return C::unknown;
    if (phase_ != OutputPhase::closed_deleted || !stage_closed_ || stage_raw_ != 0U || !parent_arg(parent) ||
        !owner_arg(owner))
        return poison();
    if (!parent_gate())
        return C::unknown;
    const auto absent = probe(Leaf::staging);
    if (absent == Probe::unknown || !parent_gate())
        return C::unknown;
    if (absent == Probe::conflict) {
        phase_ = OutputPhase::abort_incomplete;
        return C::known_refused;
    }
    phase_ = OutputPhase::absent;
    return C::known_ok;
}

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

#include "flzip_user_root_native_adapter_backend.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
constexpr auto pseudo_process = std::numeric_limits<std::uint64_t>::max();
constexpr auto pseudo_thread = pseudo_process - 1U;
constexpr std::uint32_t token_query = 0x0008U;
constexpr std::uint32_t owner_and_dacl = 0x0005U;
constexpr std::uint32_t normalized_nt = 0x0002U;
constexpr std::uint32_t file_begin = 0U;
constexpr std::uint32_t file_current = 1U;
constexpr std::size_t no_more_hash_blocks = 2U * max_hash_blocks_one_pass;
[[nodiscard]] constexpr Token logical(Index i) noexcept {
    return static_cast<Token>(i) + 1U;
}
[[nodiscard]] constexpr bool is_dir(Kind k) noexcept {
    return k == Kind::drive || k == Kind::directory;
}
[[nodiscard]] constexpr bool wants_acl(Access a) noexcept {
    return a == Access::destination_directory || a == Access::source_and_destination;
}
[[nodiscard]] bool overlap(const void* a, std::size_t an, const void* b, std::size_t bn) noexcept {
    if (an == 0U || bn == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < an : x - y < bn;
}
[[nodiscard]] bool encloses(View enclosing, const void* p, std::size_t n) noexcept {
    if (enclosing.empty() || enclosing.data() == nullptr || p == nullptr || n == 0U)
        return false;
    const auto x = reinterpret_cast<std::uintptr_t>(enclosing.data()), y = reinterpret_cast<std::uintptr_t>(p);
    return x <= y && y - x <= enclosing.size() && n <= enclosing.size() - static_cast<std::size_t>(y - x);
}
[[nodiscard]] bool same_node(const NodeView& a, const NodeView& b) noexcept {
    return a.path == b.path && a.parent == b.parent && a.depth == b.depth && a.kind == b.kind && a.access == b.access;
}
}  // namespace

Outcome PortableBackend::poison() noexcept {
    sticky_ = true;
    // Once an exact held probe has been retired and conflict established,
    // the neutral successor is known reverse retirement only. A later
    // unknown retirement dominates the outer result, but is not an
    // unknown admission gate and must not overwrite the retained gate.
    if (gate_ == GateReason::none && !exact_conflict_)
        gate_ = GateReason::unknown;
    return Outcome::unknown;
}
Outcome PortableBackend::refuse_gate() noexcept {
    if (sticky_)
        return Outcome::unknown;
    if (gate_ == GateReason::none)
        gate_ = GateReason::known_gate_refused;
    return Outcome::known_refused;
}
Outcome PortableBackend::note_gate(Outcome v) noexcept {
    if (v == Outcome::known_ok)
        return v;
    return v == Outcome::known_refused ? refuse_gate() : poison();
}
std::size_t PortableBackend::planned_count() const noexcept {
    return source_roster_ == nullptr ? plan_.count() : source_roster_->count();
}
Index PortableBackend::planned_index(std::size_t ordinal) const noexcept {
    if (ordinal >= planned_count())
        return no_node;
    return source_roster_ == nullptr ? static_cast<Index>(ordinal) : source_roster_->index(ordinal);
}
bool PortableBackend::planned_node(Index i) const noexcept {
    return i < plan_.count() && (source_roster_ == nullptr || source_roster_->contains(i));
}
Outcome PortableBackend::issue(bool cleanup) noexcept {
    if (sticky_)
        return Outcome::unknown;
    auto& charged = borrow_active_ ? borrow_semantic_calls_ : semantic_calls_;
    const auto cap = borrow_active_ ? max_borrow_semantic_operations : max_semantic_operations;
    if (charged >= cap)
        return poison();
    if (!cleanup && stop_.load(std::memory_order_relaxed)) {
        if (gate_ == GateReason::none)
            gate_ = GateReason::stopped;
        return Outcome::known_refused;
    }
    ++charged;
    return Outcome::known_ok;
}
bool PortableBackend::held(const RawSlot& s) const noexcept {
    return s.life == Life::held && s.raw > 0U &&
           s.raw <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
}
bool PortableBackend::duplicate_raw(const RawSlot& owner) const noexcept {
    const auto same = [&](const RawSlot& s) noexcept {
        return &s != &owner && s.life != Life::empty && s.life != Life::closed && s.raw == owner.raw;
    };
    if (same(process_) || same(thread_) || same(probe_))
        return true;
    if (owner.raw != 0U &&
        std::find(joined_external_raws_.begin(), joined_external_raws_.end(), owner.raw) != joined_external_raws_.end())
        return true;
    for (const auto& n : nodes_)
        if (same(n.owner))
            return true;
    return false;
}
Outcome PortableBackend::close_raw(RawSlot& s) noexcept {
    if (!held(s) || sticky_)
        return poison();
    if (issue(true) != Outcome::known_ok) {
        s.life = Life::unknown;
        return poison();
    }
    const auto receipt = calls_.close(s.raw);
    if (recognize_close(receipt) != Outcome::known_ok) {
        s.life = Life::unknown;
        return poison();
    }
    s.life = Life::closed;
    s.raw = 0U;
    return Outcome::known_ok;
}
Outcome PortableBackend::token_thread_gate() noexcept {
    if (sticky_ || (thread_.life != Life::empty && thread_.life != Life::closed))
        return poison();
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    const auto pseudo = calls_.current_thread();
    if (pseudo != pseudo_thread)
        return poison();
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    thread_ = {0U, Life::reserved};
    const auto receipt = calls_.thread_token(pseudo, token_query, true);
    thread_.raw = receipt.raw;
    const auto v = recognize_thread_token(receipt.result, receipt.raw);
    if (v == ThreadTokenShape::absent) {
        thread_ = {};
        return Outcome::known_ok;
    }
    if (v != ThreadTokenShape::held_refuse || duplicate_raw(thread_)) {
        thread_.life = Life::unknown;
        return poison();
    }
    thread_.life = Life::held;
    // A known returned thread-token owner is retired exactly once. Its
    // presence still refuses this nonimpersonating source profile.
    if (close_raw(thread_) != Outcome::known_ok)
        return Outcome::unknown;
    return refuse_gate();
}
TokenResult PortableBackend::token_record() noexcept {
    if (!held(process_) || sticky_)
        return {poison(), {}};
    scratch_.user.fill(Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, {}};
    const auto user = calls_.token_user(process_.raw, scratch_.user);
    const auto ur = recognize_query(user.result, QueryKind::ordinary);
    if (ur != Outcome::known_ok) {
        if (ur == Outcome::unknown)
            process_.life = Life::unknown;
        return {note_gate(ur), {}};
    }
    // Refuse the bounded return extent before asking for the next record.
    if (user.extent < 16U || user.extent > scratch_.user.size() || user.base == 0U || (user.base & 3U) != 0U ||
        scratch_.user.size() > pseudo_process - user.base)
        return {refuse_gate(), {}};
    scratch_.stats.fill(Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, {}};
    const auto stats = calls_.token_statistics(process_.raw, scratch_.stats);
    const auto sr = recognize_query(stats.result, QueryKind::ordinary);
    if (sr != Outcome::known_ok) {
        if (sr == Outcome::unknown)
            process_.life = Life::unknown;
        return {note_gate(sr), {}};
    }
    const auto value = decode_token(scratch_.user, user.base, user.extent, scratch_.stats, stats.extent);
    if (value.outcome != Outcome::known_ok)
        return {note_gate(value.outcome), {}};
    return value;
}
Outcome PortableBackend::repeat_token() noexcept {
    if (!token_ready_ || !held(process_) || sticky_)
        return poison();
    if (const auto v = token_thread_gate(); v != Outcome::known_ok)
        return v;
    const auto value = token_record();
    if (value.outcome != Outcome::known_ok)
        return value.outcome;
    return value.identity == token_ ? Outcome::known_ok : refuse_gate();
}
Outcome PortableBackend::repeat_map(bool initial) noexcept {
    if (sticky_ || !plan_.ready() || initial == mapping_ready_)
        return poison();
    const auto root = plan_.node(0U);
    if (root.path.size() != 3U || root.path[0] < 'A' || root.path[0] > 'Z')
        return refuse_gate();
    scratch_.mapping.fill(Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    const auto mapping = calls_.dos_device(root.path[0], scratch_.mapping);
    // No OS owner is acquired by a mapping observation. A missing or
    // over-capacity result is a known admission refusal, not a raw owner.
    if (mapping.count == 0U) {
        switch (mapping.error) {
        case 2U:
        case 3U:
        case 5U:
        case 50U:
        case 87U:
        case 122U:
        case 234U:
            return refuse_gate();
        default:
            return poison();
        }
    }
    if (mapping.count < 3U || mapping.count > scratch_.mapping.size() / 2U)
        return refuse_gate();
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    const auto type = calls_.drive_type(root.path[0]);
    const auto value = decode_device_mapping(scratch_.mapping, mapping.count, type);
    if (value.outcome != Outcome::known_ok)
        return note_gate(value.outcome);
    if (initial) {
        mapping_ = value.value;
        mapping_ready_ = true;
        return Outcome::known_ok;
    }
    return value.value.name() == mapping_.name() ? Outcome::known_ok : refuse_gate();
}
Outcome PortableBackend::initialize() noexcept {
    if (sticky_ || token_ready_ || process_.life != Life::empty || mapping_ready_)
        return poison();
    if (const auto gate = token_thread_gate(); gate != Outcome::known_ok)
        return gate;
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    const auto pseudo = calls_.current_process();
    if (pseudo != pseudo_process)
        return poison();
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    process_ = {0U, Life::reserved};
    const auto receipt = calls_.process_token(pseudo, token_query);
    process_.raw = receipt.raw;
    if (recognize_process_token(receipt.result, receipt.raw) != Outcome::known_ok || duplicate_raw(process_)) {
        process_.life = Life::unknown;
        return poison();
    }
    process_.life = Life::held;
    const auto token = token_record();
    if (token.outcome != Outcome::known_ok)
        return token.outcome;
    token_ = token.identity;
    token_ready_ = true;
    return repeat_map(true);
}
Outcome PortableBackend::finish_gate() noexcept {
    if (sticky_ || !token_ready_ || !mapping_ready_ || hash_token_ != 0U || opened_ != planned_count())
        return poison();
    if (const auto v = repeat_map(); v != Outcome::known_ok)
        return v;
    if (const auto v = repeat_token(); v != Outcome::known_ok)
        return v;
    // A final side-effect-free cooperative stop witness before any externally
    // exposed ready. The old controller's ready is still private.
    if (stop_.load(std::memory_order_relaxed)) {
        if (gate_ == GateReason::none)
            gate_ = GateReason::stopped;
        return Outcome::known_refused;
    }
    return Outcome::known_ok;
}
bool PortableBackend::all_known_retired() const noexcept {
    const auto retired = [](const RawSlot& s) noexcept {
        return (s.life == Life::empty || s.life == Life::closed) && s.raw == 0U;
    };
    if (!retired(process_) || !retired(thread_) || !retired(probe_) || hash_token_ != 0U ||
        (hash_.life() != HashLife::empty && hash_.life() != HashLife::retired))
        return false;
    for (const auto& n : nodes_)
        if (!retired(n.owner))
            return false;
    return true;
}
Outcome PortableBackend::close_primary() noexcept {
    if (sticky_ || hash_token_ != 0U || held(probe_) || held(thread_))
        return poison();
    for (const auto& n : nodes_)
        if (n.owner.life != Life::empty && n.owner.life != Life::closed)
            return poison();
    if (process_.life == Life::empty || process_.life == Life::closed) {
        if (process_.raw != 0U)
            return poison();
    } else if (close_raw(process_) != Outcome::known_ok)
        return Outcome::unknown;
    token_ready_ = false;
    return all_known_retired() ? Outcome::known_ok : poison();
}

Outcome PortableBackend::query(std::uint64_t raw, FileInfo kind, Output data, BoolResult& result,
                               QueryKind shape) noexcept {
    std::fill(data.begin(), data.end(), Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    result = calls_.file_info(raw, kind, data);
    const auto v = recognize_query(result, shape);
    if (v == Outcome::unknown)
        return poison();
    return v;
}
Observation PortableBackend::collect_mark(Index i) noexcept {
    if (sticky_ || !planned_node(i) || !held(nodes_[i].owner) || !mapping_ready_ || !token_ready_)
        return {poison(), {}};
    const auto node = plan_.node(i);
    const auto names = make_names(plan_, i, mapping_);
    if (names.outcome != Outcome::known_ok)
        return {note_gate(names.outcome), {}};
    if (node.parent != no_node && (!held(nodes_[node.parent].owner) || !nodes_[node.parent].admitted))
        return {poison(), {}};
    if (node.kind == Kind::drive)
        if (const auto v = repeat_map(); v != Outcome::known_ok)
            return {v, {}};
    const auto raw = nodes_[i].owner.raw;
    NodeWire w{};
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, {}};
    w.file_type = calls_.file_type(raw);
    if (const auto v = recognize_file_type(w.file_type); v != Outcome::known_ok)
        return {note_gate(v), {}};
    const auto fetch = [&](FileInfo info, Output data, RecordView& r, QueryKind kind = QueryKind::ordinary) noexcept {
        const auto v = query(raw, info, data, r.result, kind);
        if (v == Outcome::known_ok)
            r.bytes = data;
        return v;
    };
    for (const auto& field :
         std::array{std::pair{FileInfo::identity, &w.id}, std::pair{FileInfo::attributes, &w.attr},
                    std::pair{FileInfo::basic, &w.basic}, std::pair{FileInfo::standard, &w.standard},
                    std::pair{FileInfo::name, &w.filename}}) {
        Output data{};
        switch (field.first) {
        case FileInfo::identity:
            data = scratch_.id;
            break;
        case FileInfo::attributes:
            data = scratch_.attr;
            break;
        case FileInfo::basic:
            data = scratch_.basic;
            break;
        case FileInfo::standard:
            data = scratch_.standard;
            break;
        case FileInfo::name:
            data = scratch_.filename;
            break;
        default:
            return {poison(), {}};
        }
        if (const auto v = fetch(field.first, data, *field.second); v != Outcome::known_ok)
            return {note_gate(v), {}};
    }
    scratch_.finalname.fill(Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, {}};
    const auto final = calls_.final_name(raw, normalized_nt, scratch_.finalname);
    if (final.count == 0U)
        return {note_gate(recognize_query({0, final.error}, QueryKind::ordinary)), {}};
    if (final.count >= final_name_units)
        return {refuse_gate(), {}};
    w.normalized_count = final.count;
    w.normalized_name = scratch_.finalname;
    if (const auto v = fetch(FileInfo::streams, scratch_.stream, w.stream,
                             is_dir(node.kind) ? QueryKind::directory_stream : QueryKind::regular_stream);
        v != Outcome::known_ok)
        return {note_gate(v), {}};
    if (is_dir(node.kind))
        if (const auto v = fetch(FileInfo::case_sensitive, scratch_.sensitive, w.case_sensitive);
            v != Outcome::known_ok)
            return {note_gate(v), {}};
    scratch_.fs.fill(Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, {}};
    const auto fs = calls_.volume(raw, scratch_.fs);
    if (const auto v = recognize_query(fs.result, QueryKind::ordinary); v != Outcome::known_ok)
        return {note_gate(v), {}};
    w.fs_name = {fs.result, scratch_.fs};
    w.max_component = fs.component;
    w.volume_flags = fs.flags;
    w.volume_serial32 = fs.serial;
    if (wants_acl(node.access)) {
        if (const auto v = repeat_token(); v != Outcome::known_ok)
            return {v, {}};
        scratch_.acl.fill(Byte{});
        if (const auto normal = issue(); normal != Outcome::known_ok)
            return {normal, {}};
        const auto a = calls_.owner_dacl(raw, owner_and_dacl, scratch_.acl);
        if (const auto v = recognize_query(a.result, QueryKind::ordinary); v != Outcome::known_ok)
            return {note_gate(v), {}};
        if (a.extent == 0U || a.extent > scratch_.acl.size())
            return {refuse_gate(), {}};
        w.acl = {a.result, View(scratch_.acl).first(a.extent)};
        w.acl_extent = a.extent;
    }
    const auto parent = node.parent == no_node ? Identity{} : nodes_[node.parent].mark.identity;
    const auto volume = i == 0U ? 0U : nodes_[0U].mark.identity.volume;
    const MarkInput input{node.kind, node.access, names.names.relative_name(), names.names.normalized_name(),
                          parent,    volume,      token_.sid.view(),           true};
    const auto value = decode_mark(input, w);
    if (value.outcome != Outcome::known_ok)
        return {note_gate(value.outcome), {}};
    if (node.kind == Kind::drive)
        if (const auto v = repeat_map(); v != Outcome::known_ok)
            return {v, {}};
    return value;
}
Outcome PortableBackend::current_gate(Index i) noexcept {
    if (!planned_node(i) || !held(nodes_[i].owner) || !nodes_[i].admitted)
        return poison();
    const auto mark = collect_mark(i);
    if (mark.outcome != Outcome::known_ok) {
        if (mark.outcome == Outcome::unknown)
            nodes_[i].owner.life = Life::unknown;
        return note_gate(mark.outcome);
    }
    return mark.mark == nodes_[i].mark ? Outcome::known_ok : refuse_gate();
}
Outcome PortableBackend::parent_gate(Index i) noexcept {
    if (!planned_node(i))
        return poison();
    const auto parent = plan_.node(i).parent;
    return parent == no_node ? Outcome::known_ok : current_gate(parent);
}
Outcome PortableBackend::open_owner(RawSlot& s, const OpenRequest& req, bool& absent) noexcept {
    absent = false;
    if (sticky_ || (s.life != Life::empty && s.life != Life::closed))
        return poison();
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    s = {0U, Life::reserved};
    const auto receipt = calls_.open(req);
    s.raw = receipt.raw;
    const auto result = recognize_native_open(receipt);
    if (result == records::OpenShape::known_absent) {
        s = {};
        absent = true;
        return Outcome::known_ok;
    }
    if (result != records::OpenShape::held || duplicate_raw(s)) {
        s.life = Life::unknown;
        return poison();
    }
    s.life = Life::held;
    return Outcome::known_ok;
}
bool PortableBackend::node_owner(Index i, Token owner) const noexcept {
    return planned_node(i) && owner == logical(i) && held(nodes_[i].owner);
}
Open PortableBackend::open_node(Index i, NodeView node, Token parent) noexcept {
    if (sticky_ || !token_ready_ || !mapping_ready_ || !planned_node(i) || i != planned_index(opened_) ||
        !same_node(node, plan_.node(i)))
        return {poison(), 0U};
    const auto expected = node.parent == no_node ? 0U : logical(node.parent);
    if (parent != expected)
        return {poison(), 0U};
    if (node.parent != no_node && (!held(nodes_[node.parent].owner) || !nodes_[node.parent].admitted))
        return {poison(), 0U};
    const auto root_raw = node.parent == no_node ? 0U : nodes_[node.parent].owner.raw;
    auto& owner = nodes_[i].owner;
    const auto request = make_node_request(plan_, i, root_raw, mapping_);
    if (request.outcome != Outcome::known_ok)
        return {note_gate(request.outcome), 0U};
    const auto pre = node.kind == Kind::drive ? repeat_map() : parent_gate(i);
    if (pre != Outcome::known_ok)
        return {note_gate(pre), 0U};
    bool absent = false;
    const auto opened = open_owner(owner, request.request, absent);
    if (opened != Outcome::known_ok)
        return {note_gate(opened), opened == Outcome::unknown ? logical(i) : 0U};
    const auto post = node.kind == Kind::drive ? repeat_map() : parent_gate(i);
    if (post == Outcome::unknown)
        return {poison(), absent ? 0U : logical(i)};
    if (absent)
        return {note_gate(post == Outcome::known_ok ? Outcome::known_refused : post), 0U};
    if (post != Outcome::known_ok) {
        const auto reason = note_gate(post);
        if (close_raw(owner) != Outcome::known_ok)
            return {Outcome::unknown, logical(i)};
        return {reason, 0U};
    }
    ++opened_;
    return {Outcome::known_ok, logical(i)};
}
Observation PortableBackend::mark_node(Index i, Token owner) noexcept {
    if (sticky_ || !node_owner(i, owner))
        return {poison(), {}};
    if (const auto pre = parent_gate(i); pre != Outcome::known_ok)
        return {note_gate(pre), {}};
    const auto current = collect_mark(i);
    if (current.outcome != Outcome::known_ok) {
        if (current.outcome == Outcome::unknown)
            nodes_[i].owner.life = Life::unknown;
        return {note_gate(current.outcome), {}};
    }
    if (const auto post = parent_gate(i); post != Outcome::known_ok)
        return {note_gate(post), {}};
    auto& slot = nodes_[i];
    if (!slot.admitted) {
        for (std::size_t ordinal = 0U; ordinal < opened_; ++ordinal) {
            const auto j = planned_index(ordinal);
            if (j == no_node)
                return {poison(), {}};
            if (j != i && nodes_[j].admitted && current.mark.identity == nodes_[j].mark.identity)
                return {refuse_gate(), {}};
        }
        slot.mark = current.mark;
        slot.admitted = true;
    }
    // A changed repeated mark remains an observed value, not a cached
    // replacement; the unchanged neutral controller rejects it as metadata.
    return current;
}

Outcome PortableBackend::seek_zero(Index i, Token owner, unsigned pass) noexcept {
    if (sticky_ || !node_owner(i, owner) || !nodes_[i].admitted || plan_.node(i).kind != Kind::regular ||
        active_file_ != no_node || hash_token_ != 0U || pass < 1U || pass > 2U ||
        nodes_[i].completed_passes + 1U != pass)
        return poison();
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return normal;
    const auto result = calls_.position(nodes_[i].owner.raw, 0, file_begin);
    if (result.result.value != 1 || result.cursor < 0) {
        nodes_[i].owner.life = Life::unknown;
        return poison();
    }
    if (result.cursor != 0)
        return Outcome::known_refused;
    active_file_ = i;
    active_pass_ = pass;
    cursor_ = 0U;
    hash_eof_ = false;
    return Outcome::known_ok;
}
Open PortableBackend::hash_begin(Index i, unsigned pass) noexcept {
    if (sticky_ || i != active_file_ || pass != active_pass_ || hash_token_ != 0U || !node_owner(i, logical(i)) ||
        pending_data_ != nullptr || pending_size_ != 0U || cursor_ != 0U)
        return {poison(), 0U};
    if (stop_.load(std::memory_order_relaxed)) {
        if (gate_ == GateReason::none)
            gate_ = GateReason::stopped;
        return {Outcome::known_refused, 0U};
    }
    // Logical hash owner is reserved before the first state mutation and
    // disjoint from all index+1 node owners; no raw OS owner is implied.
    hash_token_ = static_cast<Token>(max_owners) + 1U + 2U * static_cast<Token>(i) + static_cast<Token>(pass - 1U);
    if (!hash_.begin(static_cast<std::size_t>(nodes_[i].mark.extent)))
        return {poison(), hash_token_};
    return {Outcome::known_ok, hash_token_};
}
bool PortableBackend::pending_alias(Output output) const noexcept {
    return output.empty() || output.data() == nullptr || output.size() > scratch_bytes ||
           overlap(output.data(), output.size(), this, sizeof(*this)) ||
           overlap(output.data(), output.size(), &plan_, sizeof(plan_)) ||
           overlap(output.data(), output.size(), &stop_, sizeof(stop_));
}
Read PortableBackend::read(Index i, Token owner, unsigned pass, std::size_t offset, Output data) noexcept {
    if (sticky_ || !node_owner(i, owner) || i != active_file_ || pass != active_pass_ || hash_token_ == 0U ||
        hash_.life() != HashLife::active || pending_alias(data) || pending_data_ != nullptr || pending_size_ != 0U ||
        offset != cursor_ || hash_eof_)
        return {poison(), 0U};
    const auto extent = static_cast<std::size_t>(nodes_[i].mark.extent);
    if (offset > extent || data.size() != (offset == extent ? 1U : std::min(scratch_bytes, extent - offset)))
        return {poison(), 0U};
    const auto raw = nodes_[i].owner.raw;
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, 0U};
    const auto pre = calls_.position(raw, 0, file_current);
    if (pre.result.value != 1 || pre.cursor < 0) {
        nodes_[i].owner.life = Life::unknown;
        return {poison(), 0U};
    }
    const auto before = static_cast<std::uint64_t>(pre.cursor);
    if (const auto v = admit_read(offset, before, data.size()); v != Outcome::known_ok)
        return {v, 0U};
    std::fill(data.begin(), data.end(), Byte{});
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, 0U};
    const auto actual = calls_.read_file(raw, data);
    if (actual.result.value != 1) {
        const auto failed =
            recognize_read({offset, before, 0U, data.size(), actual.extent, actual.result, offset == extent});
        if (failed.outcome == Outcome::unknown) {
            nodes_[i].owner.life = Life::unknown;
            return {poison(), 0U};
        }
        // No post-position retry on a failed native read. In particular
        // FALSE + ERROR_HANDLE_EOF is never a successful synchronous EOF.
        return failed;
    }
    if (actual.extent > data.size()) {
        nodes_[i].owner.life = Life::unknown;
        return {poison(), 0U};
    }
    if (const auto normal = issue(); normal != Outcome::known_ok)
        return {normal, 0U};
    const auto post = calls_.position(raw, 0, file_current);
    if (post.result.value != 1 || post.cursor < 0) {
        nodes_[i].owner.life = Life::unknown;
        return {poison(), 0U};
    }
    const auto value = recognize_read({offset, before, static_cast<std::uint64_t>(post.cursor), data.size(),
                                       actual.extent, actual.result, offset == extent});
    if (value.outcome == Outcome::unknown) {
        nodes_[i].owner.life = Life::unknown;
        return {poison(), 0U};
    }
    if (value.outcome != Outcome::known_ok)
        return value;
    if (offset == extent)
        hash_eof_ = true;
    else {
        cursor_ += value.count;
        pending_data_ = data.data();
        pending_size_ = value.count;
    }
    return value;
}
Outcome PortableBackend::hash_update(Token owner, View data) noexcept {
    if (sticky_ || owner == 0U || owner != hash_token_ || active_file_ == no_node || hash_eof_ ||
        pending_data_ == nullptr || pending_size_ == 0U || data.data() != pending_data_ || data.size() != pending_size_)
        return poison();
    if (stop_.load(std::memory_order_relaxed)) {
        if (gate_ == GateReason::none)
            gate_ = GateReason::stopped;
        return Outcome::known_refused;
    }
    if (!hash_.update(data) || hash_blocks_ > no_more_hash_blocks ||
        hash_.blocks() > no_more_hash_blocks - hash_blocks_)
        return poison();
    pending_data_ = nullptr;
    pending_size_ = 0U;
    return Outcome::known_ok;
}
HashValue PortableBackend::hash_finish(Token owner) noexcept {
    if (sticky_ || owner == 0U || owner != hash_token_ || active_file_ == no_node || pending_data_ != nullptr ||
        pending_size_ != 0U || !hash_eof_ || cursor_ != nodes_[active_file_].mark.extent)
        return {poison(), {}};
    if (stop_.load(std::memory_order_relaxed)) {
        if (gate_ == GateReason::none)
            gate_ = GateReason::stopped;
        return {Outcome::known_refused, {}};
    }
    const auto value = hash_.finish(true);
    if (value.outcome != Outcome::known_ok || hash_blocks_ > no_more_hash_blocks ||
        hash_.blocks() > no_more_hash_blocks - hash_blocks_)
        return {poison(), {}};
    return value;
}
Outcome PortableBackend::hash_retire(Token owner) noexcept {
    if (sticky_ || owner == 0U || owner != hash_token_ || active_file_ == no_node ||
        hash_blocks_ > no_more_hash_blocks || hash_.blocks() > no_more_hash_blocks - hash_blocks_)
        return poison();
    const auto finished = hash_.life() == HashLife::finished;
    const auto used = hash_.blocks();
    if (!hash_.retire())
        return poison();
    hash_blocks_ += used;
    if (finished)
        ++nodes_[active_file_].completed_passes;
    // The logical hash and pending byte view are consumed. No file owner
    // is retired here, including on known abort before complete hashing.
    hash_token_ = 0U;
    active_file_ = no_node;
    active_pass_ = 0U;
    cursor_ = 0U;
    pending_data_ = nullptr;
    pending_size_ = 0U;
    hash_eof_ = false;
    return Outcome::known_ok;
}
Advisory PortableBackend::gate_advisory(Outcome v) noexcept {
    if (note_gate(v) == Outcome::unknown)
        return Advisory::unknown;
    if (v != Outcome::known_refused || (gate_ != GateReason::known_gate_refused && gate_ != GateReason::stopped)) {
        static_cast<void>(poison());
        return Advisory::unknown;
    }
    // Private transport only: the unchanged neutral controller takes its
    // known-conflict *abort and reverse cleanup* branch. The separately
    // retained gate reason forbids an exposed actual conflict assertion.
    return Advisory::known_conflict;
}
Advisory PortableBackend::destination_absence(Token owner, std::string_view final_leaf,
                                              std::string_view staging_leaf) noexcept {
    if (source_roster_ != nullptr)
        return gate_advisory(poison());
    const auto d = plan_.destination();
    if (sticky_ || !node_owner(d, owner) || !nodes_[d].admitted || opened_ != plan_.count() ||
        final_leaf != plan_.final_leaf() || staging_leaf != plan_.staging_leaf() || hash_token_ != 0U ||
        active_file_ != no_node || pending_data_ != nullptr || exact_conflict_) {
        static_cast<void>(poison());
        return Advisory::unknown;
    }
    for (std::size_t i = 0U; i < plan_.file_count(); ++i)
        if (nodes_[plan_.file(i)].completed_passes != 2U) {
            static_cast<void>(poison());
            return Advisory::unknown;
        }
    for (const auto role : {Probe::final, Probe::staging}) {
        const auto req = make_probe_request(plan_, role, nodes_[d].owner.raw);
        if (req.outcome != Outcome::known_ok)
            return gate_advisory(req.outcome);
        if (const auto pre = current_gate(d); pre != Outcome::known_ok)
            return gate_advisory(pre);
        bool absent = false;
        if (const auto v = open_owner(probe_, req.request, absent); v != Outcome::known_ok)
            return gate_advisory(v);
        const auto post = current_gate(d);
        if (post == Outcome::unknown)
            return gate_advisory(post);
        if (post != Outcome::known_ok) {
            static_cast<void>(note_gate(post));
            if (!absent && close_raw(probe_) != Outcome::known_ok)
                return Advisory::unknown;
            return gate_advisory(post);
        }
        if (!absent) {
            if (close_raw(probe_) != Outcome::known_ok)
                return Advisory::unknown;
            exact_conflict_ = true;
            return Advisory::known_conflict;
        }
    }
    return Advisory::known_absent;
}
Outcome PortableBackend::close_node(Index i, Token owner) noexcept {
    if (sticky_ || !node_owner(i, owner) || hash_token_ != 0U || held(probe_) || held(thread_))
        return poison();
    for (std::size_t j = static_cast<std::size_t>(i) + 1U; j < nodes_.size(); ++j)
        if (nodes_[j].owner.life != Life::empty && nodes_[j].owner.life != Life::closed)
            return poison();
    const auto closed = close_raw(nodes_[i].owner);
    if (closed == Outcome::known_ok && active_file_ == i) {
        active_file_ = no_node;
        active_pass_ = 0U;
        cursor_ = 0U;
        pending_data_ = nullptr;
        pending_size_ = 0U;
        hash_eof_ = false;
    }
    return closed;
}

Session::Session(const Plan& plan, NativeCalls& calls, View call_storage, const std::atomic_bool& stop) noexcept
    : plan_(plan), calls_(calls), call_storage_(call_storage), stop_(stop), backend_(plan, calls, stop) {}
Session::Session(const Plan& plan, const SourceRoster& roster, NativeCalls& calls, View call_storage,
                 const std::atomic_bool& stop) noexcept
    : plan_(plan), source_roster_(&roster), calls_(calls), call_storage_(call_storage), stop_(stop),
      backend_(plan, calls, stop, &roster) {}
bool Session::overlaps_input() const noexcept {
    return overlap(this, sizeof(*this), &plan_, sizeof(plan_)) || overlap(this, sizeof(*this), &stop_, sizeof(stop_)) ||
           overlap(this, sizeof(*this), call_storage_.data(), call_storage_.size()) ||
           overlap(&plan_, sizeof(plan_), &stop_, sizeof(stop_)) ||
           overlap(&plan_, sizeof(plan_), call_storage_.data(), call_storage_.size()) ||
           overlap(&stop_, sizeof(stop_), call_storage_.data(), call_storage_.size()) ||
           (source_roster_ != nullptr &&
            (overlap(source_roster_, sizeof(SourceRoster), this, sizeof(*this)) ||
             overlap(source_roster_, sizeof(SourceRoster), &plan_, sizeof(plan_)) ||
             overlap(source_roster_, sizeof(SourceRoster), &stop_, sizeof(stop_)) ||
             overlap(source_roster_, sizeof(SourceRoster), call_storage_.data(), call_storage_.size())));
}
bool Session::admitted() const noexcept {
    return !call_storage_.empty() && encloses(call_storage_, &calls_, sizeof(NativeCalls)) && plan_.ready() &&
           (source_roster_ == nullptr || source_roster_->ready_for(plan_));
}
Session::SourceFileWitness Session::source_file_witness(std::size_t ordinal) const noexcept {
    if (source_roster_ == nullptr || ordinal >= source_roster_->count())
        return {};
    const auto i = source_roster_->index(ordinal);
    if (i >= plan_.count())
        return {};
    return {i, backend_.nodes_[i].owner.raw, backend_.nodes_[i].mark.identity};
}
Session::ProcessTokenWitness Session::source_token_witness() const noexcept {
    return {backend_.process_.raw};
}
bool Session::source_witnesses_valid() const noexcept {
    const auto& b = backend_;
    const auto slots = state_.slots();
    const auto inactive = [](const PortableBackend::RawSlot& owner) noexcept {
        return (owner.life == Life::empty || owner.life == Life::closed) && owner.raw == 0U;
    };
    if (source_roster_ == nullptr || !source_roster_->ready_for(plan_) || b.sticky_ ||
        state_.status() != Status::ready || b.opened_ != source_roster_->count() || slots.size() != plan_.count() ||
        state_.digests().size() != plan_.file_count() || !b.held(b.process_) || !b.token_ready_ || !b.mapping_ready_ ||
        !inactive(b.thread_) || !inactive(b.probe_) || b.hash_token_ != 0U || b.active_file_ != no_node ||
        b.pending_data_ != nullptr || b.pending_size_ != 0U || b.borrow_active_ ||
        (b.hash_.life() != HashLife::empty && b.hash_.life() != HashLife::retired))
        return false;
    const auto token = source_token_witness();
    const auto volume = source_file_witness(0U).identity.volume;
    if (volume == 0U || token.raw == 0U)
        return false;
    for (std::size_t i = 0U; i < b.nodes_.size(); ++i) {
        const auto& n = b.nodes_[i];
        if (!source_roster_->contains(static_cast<Index>(i))) {
            if (n.owner.life != Life::empty || n.owner.raw != 0U || n.admitted || n.mark != Mark{} ||
                n.completed_passes != 0U)
                return false;
            if (i < slots.size() &&
                (slots[i].life != Life::empty || slots[i].owner != 0U || slots[i].admitted != Mark{}))
                return false;
        }
    }
    for (std::size_t ordinal = 0U; ordinal < source_roster_->count(); ++ordinal) {
        const auto w = source_file_witness(ordinal);
        if (w.index >= slots.size() || w.raw == token.raw || w.identity.volume != volume ||
            (w.identity.low == 0U && w.identity.high == 0U) || !b.node_owner(w.index, logical(w.index)) ||
            !b.nodes_[w.index].admitted || slots[w.index].life != Life::held ||
            slots[w.index].owner != logical(w.index) || slots[w.index].admitted != b.nodes_[w.index].mark ||
            b.nodes_[w.index].completed_passes != (plan_.node(w.index).kind == Kind::regular ? 2U : 0U))
            return false;
        for (std::size_t prior = 0U; prior < ordinal; ++prior) {
            const auto other = source_file_witness(prior);
            if (other.raw == w.raw || other.identity == w.identity)
                return false;
        }
    }
    return true;
}
SourceRetentionReceipt Session::source_retention() const noexcept {
    if (result_ != SessionCode::ready || !source_witnesses_valid())
        return {};
    return {source_roster_->count(), 1U, true};
}
SessionReceipt Session::receipt() const noexcept {
    std::size_t live = 0U, unknown = 0U;
    const auto count = [&](const PortableBackend::RawSlot& owner) noexcept {
        if (owner.life == Life::held)
            ++live;
        else if (owner.life == Life::unknown || owner.life == Life::reserved)
            ++unknown;
    };
    count(backend_.process_);
    count(backend_.thread_);
    count(backend_.probe_);
    for (const auto& n : backend_.nodes_)
        count(n.owner);
    // Counts describe retained receipt/owner slots, not a fresh native
    // validity check. Unknown remains dominant and no raw value is exposed.
    const auto blocks = backend_.hash_blocks_ + backend_.hash_.blocks();
    return {result_,         state_.status(),
            backend_.gate_,  backend_.semantic_calls_,
            blocks,          live,
            unknown,         result_ == SessionCode::destination_conflict && backend_.exact_conflict_,
            backend_.sticky_};
}
SessionReceipt Session::terminal(SessionCode code) noexcept {
    result_ = code;
    return receipt();
}
SessionReceipt Session::resolve_abort() noexcept {
    const auto neutral = state_.status();
    if (backend_.sticky_ || neutral == Status::unknown || neutral == Status::running || neutral == Status::ready) {
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
    // Only the unchanged neutral controller's exact known-reverse abort or
    // an explicit confirmed retirement permits primary-token retirement.
    if (backend_.close_primary() != Outcome::known_ok || !backend_.all_known_retired()) {
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
    if (backend_.gate_ == GateReason::stopped || neutral == Status::stopped)
        return terminal(SessionCode::stopped);
    if (backend_.gate_ == GateReason::known_gate_refused)
        return terminal(SessionCode::known_gate_refused);
    if (backend_.gate_ == GateReason::unknown)
        return terminal(SessionCode::unknown);
    if (neutral == Status::destination_conflict) {
        if (backend_.exact_conflict_)
            return terminal(SessionCode::destination_conflict);
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
    switch (neutral) {
    case Status::unused:
    case Status::input:
    case Status::overlap:
    case Status::used:
        return terminal(SessionCode::input);
    case Status::integrity:
        return terminal(SessionCode::integrity);
    case Status::retired:
        return terminal(SessionCode::retired);
    case Status::known_refused:
        return terminal(SessionCode::known_gate_refused);
    case Status::metadata:
    case Status::volume:
    case Status::identity:
    case Status::stream:
    case Status::link:
    case Status::extent:
    case Status::namespace_shape:
        return terminal(SessionCode::metadata);
    default:
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
}
SessionReceipt Session::observe() noexcept {
    if (result_ != SessionCode::unused)
        return receipt();
    // An overlapping representation violates the stable/disjoint caller
    // contract; refuse without writing any potentially overlapping owner.
    // A valid disjoint but inadmissible input consumes this Session once.
    if (overlaps_input())
        return {SessionCode::input};
    if (!admitted())
        return terminal(SessionCode::input);
    result_ = SessionCode::running;
    const auto initial = backend_.initialize();
    if (initial != Outcome::known_ok)
        return resolve_abort();
    const auto neutral = source_roster_ == nullptr
                             ? ::flitzzip::clean_user_root_snapshot::observe(plan_, backend_, state_, stop_)
                             : ::flitzzip::clean_user_root_snapshot::observe_source_only(plan_, *source_roster_,
                                                                                         backend_, state_, stop_);
    if (neutral != Status::ready)
        return resolve_abort();
    const auto final = backend_.finish_gate();
    if (final == Outcome::unknown)
        return resolve_abort();
    if (final != Outcome::known_ok) {
        const auto retired = ::flitzzip::clean_user_root_snapshot::retire(backend_, state_);
        if (retired != Status::retired) {
            static_cast<void>(backend_.poison());
            return terminal(SessionCode::unknown);
        }
        return resolve_abort();
    }
    if (source_roster_ != nullptr && !source_witnesses_valid()) {
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
    return terminal(SessionCode::ready);
}
SessionReceipt Session::retire() noexcept {
    if (result_ != SessionCode::ready)
        return receipt();
    if (joined_active_) {
        auto busy = receipt();
        busy.result = SessionCode::busy_join;
        return busy;
    }
    if (backend_.borrow_active_) {
        if (backend_.sticky_)
            return terminal(SessionCode::unknown);
        auto busy = receipt();
        busy.result = SessionCode::busy_borrow;
        return busy;
    }
    result_ = SessionCode::running;
    if (::flitzzip::clean_user_root_snapshot::retire(backend_, state_) != Status::retired) {
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
    if (backend_.close_primary() != Outcome::known_ok || !backend_.all_known_retired()) {
        static_cast<void>(backend_.poison());
        return terminal(SessionCode::unknown);
    }
    return terminal(SessionCode::retired);
}
}  // namespace flitzzip::clean_user_root_snapshot::native_adapter

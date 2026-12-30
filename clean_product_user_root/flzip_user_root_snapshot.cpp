#include "flzip_user_root_snapshot.hpp"

#include <algorithm>
#include <initializer_list>

namespace flitzzip::clean_user_root_snapshot {
namespace {
constexpr bool alnum(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
constexpr char fold(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
bool fold_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i)
        if (fold(a[i]) != fold(b[i]))
            return false;
    return true;
}
bool dos_device(std::string_view part, bool absolute) noexcept {
    auto base = part.substr(0U, part.find('.'));
    if (absolute)
        while (!base.empty() && base.back() == ' ')
            base.remove_suffix(1U);
    for (const auto name : {"CON", "PRN", "AUX", "NUL"})
        if (fold_equal(base, name))
            return true;
    return base.size() == 4U && base[3] >= '1' && base[3] <= '9' &&
           (fold_equal(base.substr(0U, 3U), "COM") || fold_equal(base.substr(0U, 3U), "LPT"));
}
bool segment(std::string_view part, bool absolute) noexcept {
    if (part.empty() || part.size() > raw::max_segment || !alnum(part.front()) || part.back() == '.' ||
        (absolute && part.back() == ' ') || dos_device(part, absolute))
        return false;
    for (const auto c : part) {
        const auto plain = alnum(c) || c == '.' || c == '_' || c == '-';
        if (!plain && !(absolute && (c == ' ' || c == '(' || c == ')')))
            return false;
    }
    return true;
}
struct Components {
    std::array<std::string_view, absolute_depth> parts{};
    std::array<std::size_t, absolute_depth> ends{};
    std::size_t count{};
};
bool split_path(std::string_view whole, bool absolute, Components& result) noexcept {
    const auto limit = absolute ? absolute_depth : raw::max_segments;
    const auto separator = absolute ? '\\' : '/';
    if (whole.empty() || whole.size() > raw::max_path)
        return false;
    std::size_t at = 0U;
    if (absolute) {
        if (whole.size() < 4U || whole[0] < 'A' || whole[0] > 'Z' || whole[1] != ':' || whole[2] != '\\')
            return false;
        at = 3U;
    }
    while (at < whole.size()) {
        const auto next = whole.find(separator, at);
        const auto end = next == std::string_view::npos ? whole.size() : next;
        const auto part = whole.substr(at, end - at);
        if (result.count == limit || !segment(part, absolute))
            return false;
        result.parts[result.count] = part;
        result.ends[result.count++] = end;
        if (end == whole.size())
            return true;
        at = end + 1U;
        if (at == whole.size())
            return false;
    }
    return false;
}
bool overlaps(const void* a, std::size_t n, const void* b, std::size_t m) noexcept {
    if (n == 0U || m == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a);
    const auto y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < n : x - y < m;
}
bool touching(const void* data, std::size_t bytes, const Plan& plan, const std::atomic_bool& stop) noexcept {
    return overlaps(data, bytes, &plan, sizeof(plan)) || overlaps(data, bytes, &stop, sizeof(stop));
}
struct Proposed {
    std::string_view path, parent;
    Kind kind{Kind::drive};
    Access access{Access::ancestor};
    std::size_t depth{};
    Index parent_index{no_node};
};
bool before(const Proposed& a, const Proposed& b) noexcept {
    return a.depth < b.depth || (a.depth == b.depth && a.path < b.path);
}
void sort_nodes(std::span<Proposed> nodes) noexcept {
    for (std::size_t i = 1U; i < nodes.size(); ++i) {
        const auto next = nodes[i];
        auto j = i;
        while (j != 0U && before(next, nodes[j - 1U])) {
            nodes[j] = nodes[j - 1U];
            --j;
        }
        nodes[j] = next;
    }
}
Index find_node(std::span<const Proposed> nodes, std::string_view path) noexcept {
    for (std::size_t i = 0U; i < nodes.size(); ++i)
        if (nodes[i].path == path)
            return static_cast<Index>(i);
    return no_node;
}
bool valid_id(const Identity& id) noexcept {
    return id.volume != 0U && (id.low != 0U || id.high != 0U);
}
constexpr bool is_dir(Kind k) noexcept {
    return k == Kind::drive || k == Kind::directory;
}
}  // namespace

PlanStatus make_plan(const Request& req, Plan& result, const std::atomic_bool& stop) noexcept {
    if (overlaps(&result, sizeof(result), &stop, sizeof(stop)) || touching(&req, sizeof(req), result, stop))
        return PlanStatus::overlap;
    if (result.ready_)
        return PlanStatus::used;
    // Counts precede descriptor-span arithmetic and dereference. The caller
    // provides valid stable spans; no pointer provenance is inferred here.
    if (req.files.empty() || req.files.size() > raw::max_members)
        return PlanStatus::count;
    if (touching(req.files.data(), req.files.size_bytes(), result, stop))
        return PlanStatus::overlap;
    for (const auto s : {req.source, req.destination, req.final_leaf, req.staging_leaf})
        if (touching(s.data(), s.size(), result, stop))
            return PlanStatus::overlap;
    for (const auto path : req.files)
        if (touching(path.data(), path.size(), result, stop))
            return PlanStatus::overlap;

    Components source{}, destination{};
    if (!split_path(req.source, true, source) || !split_path(req.destination, true, destination))
        return PlanStatus::absolute;
    if (req.source[0] != req.destination[0])
        return PlanStatus::volume;
    const auto common = std::min(source.count, destination.count);
    std::size_t share = 0U;
    while (share < common && fold_equal(source.parts[share], destination.parts[share])) {
        if (source.parts[share] != destination.parts[share])
            return PlanStatus::root_alias;
        ++share;
    }
    if (share == common && source.count != destination.count)
        return PlanStatus::nested_root;
    if (!segment(req.final_leaf, false) || !segment(req.staging_leaf, false) ||
        fold_equal(req.final_leaf, req.staging_leaf))
        return PlanStatus::leaf;

    std::array<Proposed, max_owners> proposed{};
    std::size_t absolute = 1U;
    const auto drive = req.source.substr(0U, 3U);
    proposed[0U] = {drive, {}, Kind::drive, Access::ancestor, 0U, no_node};
    for (const auto is_source : {true, false}) {
        const auto& parts = is_source ? source : destination;
        const auto path = is_source ? req.source : req.destination;
        auto parent_path = drive;
        for (std::size_t i = 0U; i < parts.count; ++i) {
            const auto prefix = path.substr(0U, parts.ends[i]);
            const auto known = find_node(std::span<const Proposed>(proposed).first(absolute), prefix);
            if (known == no_node) {
                if (absolute == absolute_nodes)
                    return PlanStatus::cap;
                proposed[absolute++] = {prefix, parent_path, Kind::directory, Access::ancestor, i + 1U, no_node};
            }
            parent_path = prefix;
        }
    }
    sort_nodes(std::span<Proposed>(proposed).first(absolute));
    const auto absolute_view = std::span<const Proposed>(proposed).first(absolute);
    const auto source_idx = find_node(absolute_view, req.source);
    const auto dest_idx = find_node(absolute_view, req.destination);
    if (source_idx == no_node || dest_idx == no_node)
        return PlanStatus::cap;
    for (std::size_t i = 1U; i < absolute; ++i) {
        auto& n = proposed[i];
        n.parent_index = find_node(absolute_view.first(i), n.parent);
        if (n.parent_index == no_node)
            return PlanStatus::cap;
    }
    proposed[source_idx].access = source_idx == dest_idx ? Access::source_and_destination : Access::source_directory;
    if (source_idx != dest_idx)
        proposed[dest_idx].access = Access::destination_directory;

    std::size_t count = absolute, directories = 0U;
    for (const auto path : req.files) {
        Components parts{};
        if (!split_path(path, false, parts))
            return PlanStatus::relative;
        if (source_idx == dest_idx &&
            (fold_equal(parts.parts[0U], req.final_leaf) || fold_equal(parts.parts[0U], req.staging_leaf)))
            return PlanStatus::destination_alias;
        std::string_view parent_path{};
        for (std::size_t i = 0U; i < parts.count; ++i) {
            const auto prefix = path.substr(0U, parts.ends[i]);
            const auto kind = i + 1U == parts.count ? Kind::regular : Kind::directory;
            bool found = false;
            for (std::size_t j = absolute; j < count; ++j) {
                const auto& old = proposed[j];
                if (!fold_equal(old.path, prefix))
                    continue;
                if (old.path != prefix)
                    return PlanStatus::relative_alias;
                if (old.kind != kind)
                    return PlanStatus::file_directory;
                if (kind == Kind::regular)
                    return PlanStatus::duplicate;
                found = true;
                break;
            }
            if (!found) {
                if (count == max_owners || (kind == Kind::directory && directories == relative_directories))
                    return PlanStatus::cap;
                proposed[count++] = {prefix, parent_path,
                                     kind,   kind == Kind::regular ? Access::source_file : Access::source_directory,
                                     i + 1U, no_node};
                if (kind == Kind::directory)
                    ++directories;
            }
            parent_path = prefix;
        }
    }
    sort_nodes(std::span<Proposed>(proposed).subspan(absolute, count - absolute));
    std::array<Index, raw::max_members> file_order{};
    std::size_t files = 0U;
    for (std::size_t i = absolute; i < count; ++i) {
        auto& n = proposed[i];
        n.parent_index = source_idx;
        if (!n.parent.empty()) {
            const auto parent =
                find_node(std::span<const Proposed>(proposed).subspan(absolute, i - absolute), n.parent);
            if (parent == no_node)
                return PlanStatus::cap;
            n.parent_index = static_cast<Index>(absolute + parent);
        }
        if (n.kind != Kind::regular)
            continue;
        if (files == raw::max_members)
            return PlanStatus::cap;
        auto at = files;
        while (at != 0U && n.path < proposed[file_order[at - 1U]].path) {
            file_order[at] = file_order[at - 1U];
            --at;
        }
        file_order[at] = static_cast<Index>(i);
        ++files;
    }
    if (files != req.files.size() || absolute + directories + files != count)
        return PlanStatus::cap;
    if (stop.load(std::memory_order_relaxed))
        return PlanStatus::stopped;

    // Everything that can refuse precedes this fixed copy. The Plan retains
    // one path per node; all parent/member/root references are indices.
    for (std::size_t i = 0U; i < count; ++i) {
        auto& out = result.nodes_[i];
        const auto& in = proposed[i];
        std::copy(in.path.begin(), in.path.end(), out.path.begin());
        out.size = static_cast<std::uint16_t>(in.path.size());
        out.parent = in.parent_index;
        out.kind = in.kind;
        out.access = in.access;
        out.depth = static_cast<std::uint8_t>(in.depth);
    }
    std::copy(req.final_leaf.begin(), req.final_leaf.end(), result.final_.begin());
    std::copy(req.staging_leaf.begin(), req.staging_leaf.end(), result.stage_.begin());
    result.final_size_ = req.final_leaf.size();
    result.stage_size_ = req.staging_leaf.size();
    result.count_ = count;
    result.absolute_ = absolute;
    result.directories_ = directories;
    result.files_ = files;
    result.file_order_ = file_order;
    result.source_ = source_idx;
    result.destination_ = dest_idx;
    result.ready_ = true;
    return PlanStatus::ok;
}

PlanStatus make_archive_path_plan(std::string_view root, std::string_view leaf, ArchivePathPlan& out,
                                  const std::atomic_bool& stop) noexcept {
    if (overlaps(&out, sizeof(out), &stop, sizeof(stop)) || overlaps(root.data(), root.size(), &out, sizeof(out)) ||
        overlaps(leaf.data(), leaf.size(), &out, sizeof(out)) ||
        overlaps(root.data(), root.size(), &stop, sizeof(stop)) ||
        overlaps(leaf.data(), leaf.size(), &stop, sizeof(stop)))
        return PlanStatus::overlap;
    if (out.ready_)
        return PlanStatus::used;
    Components parts{};
    if (!split_path(root, true, parts))
        return PlanStatus::absolute;
    if (!segment(leaf, false))
        return PlanStatus::leaf;
    if (stop.load(std::memory_order_relaxed))
        return PlanStatus::stopped;
    std::copy(root.begin(), root.end(), out.root_.begin());
    std::copy(leaf.begin(), leaf.end(), out.leaf_.begin());
    for (std::size_t i = 0U; i < parts.count; ++i)
        out.ends_[i] = static_cast<std::uint16_t>(parts.ends[i]);
    out.directories_ = parts.count;
    out.leaf_size_ = leaf.size();
    out.ready_ = true;
    return PlanStatus::ok;
}

SourceRosterStatus derive_source_roster(const Plan& p, SourceRoster& out) noexcept {
    if (overlaps(&p, sizeof(p), &out, sizeof(out)))
        return SourceRosterStatus::overlap;
    if (out.status_ != SourceRosterStatus::unused)
        return SourceRosterStatus::used;
    const auto refuse = [&]() noexcept {
        out.status_ = SourceRosterStatus::input;
        return SourceRosterStatus::input;
    };
    if (!p.ready() || p.count() == 0U || p.count() > max_owners || p.absolute_count() == 0U ||
        p.absolute_count() > absolute_nodes || p.file_count() == 0U || p.file_count() > raw::max_members ||
        p.source() >= p.absolute_count() || p.destination() >= p.absolute_count() || p.source() == p.destination() ||
        p.node(p.source()).kind != Kind::directory || p.node(p.source()).access != Access::source_directory ||
        p.node(p.destination()).kind != Kind::directory ||
        p.node(p.destination()).access != Access::destination_directory)
        return refuse();
    std::array<bool, max_owners> selected{};
    const auto add_chain = [&](Index leaf) noexcept {
        bool source_seen = false;
        for (std::size_t depth = 0U; depth < absolute_depth + 1U + raw::max_segments; ++depth) {
            if (leaf >= p.count() || leaf == p.destination())
                return false;
            const auto v = p.node(leaf);
            if (v.path.empty() || v.access == Access::destination_directory ||
                v.access == Access::source_and_destination)
                return false;
            source_seen = source_seen || leaf == p.source();
            selected[leaf] = true;
            if (leaf == 0U)
                return source_seen && v.kind == Kind::drive && v.parent == no_node;
            if (v.parent == no_node || v.parent >= leaf)
                return false;
            leaf = v.parent;
        }
        return false;
    };
    if (!add_chain(p.source()))
        return refuse();
    for (std::size_t i = 0U; i < p.file_count(); ++i) {
        const auto f = p.file(i);
        if (f >= p.count() || f < p.absolute_count() || p.node(f).kind != Kind::regular ||
            p.node(f).access != Access::source_file || selected[f] || !add_chain(f))
            return refuse();
    }
    std::array<Index, max_source_only_owners> indices{};
    std::size_t count = 0U, files = 0U;
    for (std::size_t i = 0U; i < p.count(); ++i) {
        const auto v = p.node(i);
        if (!selected[i]) {
            if (i >= p.absolute_count() || v.kind != Kind::directory ||
                (v.access != Access::ancestor && v.access != Access::destination_directory))
                return refuse();
            continue;
        }
        if (count == indices.size() || (i != 0U && (v.parent >= i || !selected[v.parent])))
            return refuse();
        indices[count++] = static_cast<Index>(i);
        if (v.kind == Kind::regular)
            ++files;
    }
    if (count == 0U || count >= p.count() || files != p.file_count() || selected[p.destination()])
        return refuse();
    out.plan_ = &p;
    out.selected_ = selected;
    out.indices_ = indices;
    out.count_ = count;
    out.status_ = SourceRosterStatus::ok;
    return out.status_;
}

class SnapshotController {
  public:
    SnapshotController(const Plan& plan, Backend& b, State& s, const std::atomic_bool& stop,
                       const SourceRoster* roster = nullptr) noexcept
        : p_(plan), b_(b), s_(s), stop_(&stop), roster_(roster) {}
    SnapshotController(Backend& b, State& s) noexcept
        : p_(*s.plan_), b_(b), s_(s), stop_(nullptr), roster_(s.source_roster_) {}

    Status run() noexcept {
        s_.status_ = Status::running;
        s_.count_ = p_.count();
        s_.files_ = p_.file_count();
        s_.plan_ = &p_;
        s_.source_roster_ = roster_;
        s_.backend_ = &b_;
        for (std::size_t i = 0U; i < s_.count_; ++i)
            if (selected(static_cast<Index>(i)) && !acquire(static_cast<Index>(i)))
                return abort();
        for (std::size_t i = 0U; i < s_.files_; ++i)
            for (unsigned pass = 1U; pass <= 2U; ++pass)
                if (!snapshot(i, pass))
                    return abort();
        for (std::size_t i = 0U; i < s_.count_; ++i)
            if (selected(static_cast<Index>(i)) && !check(static_cast<Index>(i), false))
                return abort();
        if (roster_ == nullptr) {
            if (!start(true))
                return abort();
            const auto result =
                b_.destination_absence(s_.slots_[p_.destination()].owner, p_.final_leaf(), p_.staging_leaf());
            if (result == Advisory::known_conflict)
                fail(Status::destination_conflict);
            else if (result != Advisory::known_absent)
                fail(Status::unknown);
        }
        if (s_.status_ != Status::running || !poll())
            return abort();
        return finish(Status::ready);
    }
    Status release() noexcept {
        if (s_.backend_ != &b_)
            return Status::input;
        if (s_.status_ != Status::ready || s_.hash_life_ == Life::held)
            return s_.status_;
        s_.status_ = Status::running;
        return close_all() ? finish(Status::retired) : s_.status_;
    }

  private:
    const Plan& p_;
    Backend& b_;
    State& s_;
    const std::atomic_bool* stop_;
    const SourceRoster* roster_{};

    [[nodiscard]] bool selected(Index i) const noexcept {
        return roster_ == nullptr || roster_->contains(i);
    }
    Status finish(Status status) noexcept {
        s_.status_ = status;
        return status;
    }
    bool fail(Status status) noexcept {
        finish(status);
        return false;
    }
    bool poll() noexcept {
        if (s_.status_ != Status::running || stop_ == nullptr ||
            s_.polls_ == (roster_ == nullptr ? max_stop_polls : max_source_only_stop_polls))
            return fail(Status::unknown);
        ++s_.polls_;
        return !stop_->load(std::memory_order_relaxed) || fail(Status::stopped);
    }
    bool start(bool ordinary) noexcept {
        if (ordinary) {
            if (s_.calls_ >= (roster_ == nullptr ? max_normal_calls : max_source_only_normal_calls))
                return fail(Status::unknown);
            if (!poll())
                return false;
        } else if (s_.status_ != Status::running ||
                   s_.calls_ >= (roster_ == nullptr ? max_callbacks : max_source_only_callbacks)) {
            return fail(Status::unknown);
        }
        ++s_.calls_;
        return true;
    }
    bool known(Outcome o, Status refused) noexcept {
        if (o == Outcome::known_ok)
            return true;
        return fail(o == Outcome::known_refused ? refused : Status::unknown);
    }
    bool acquire(Index i) noexcept {
        auto& slot = s_.slots_[i];
        const auto node = p_.node(i);
        if (!start(true))
            return false;
        slot.life = Life::reserved;
        const auto parent = node.parent == no_node ? Token{} : s_.slots_[node.parent].owner;
        const auto receipt = b_.open_node(i, node, parent);
        // Bind raw returned identity immediately, before any validation.
        slot.owner = receipt.owner;
        if (receipt.outcome == Outcome::known_refused && slot.owner == 0U) {
            slot.life = Life::empty;
            return fail(Status::known_refused);
        }
        if (receipt.outcome != Outcome::known_ok || slot.owner == 0U) {
            slot.life = Life::unknown;
            return fail(Status::unknown);
        }
        for (std::size_t j = 0U; j < i; ++j)
            if (s_.slots_[j].owner == slot.owner) {
                slot.life = Life::unknown;
                return fail(Status::unknown);
            }
        slot.life = Life::held;
        return check(i, true);
    }
    bool check(Index i, bool first) noexcept {
        auto& slot = s_.slots_[i];
        if (slot.life != Life::held || !start(true))
            return false;
        const auto result = b_.mark_node(i, slot.owner);
        if (!known(result.outcome, Status::metadata))
            return false;
        const auto& found = result.mark;
        if (!first)
            return found == slot.admitted || fail(Status::metadata);
        const auto node = p_.node(i);
        constexpr std::uint32_t ordinary_attributes = 0x21b3U;
        if (!found.ordinary || !found.no_reparse || !found.exact_name || !found.deny_write_delete ||
            found.delete_pending || found.kind != node.kind || (found.attributes & ~ordinary_attributes) != 0U ||
            ((found.attributes & 0x10U) != 0U) != is_dir(node.kind))
            return fail(Status::metadata);
        if (!found.local_ntfs || (i != 0U && found.identity.volume != s_.slots_[0U].admitted.identity.volume))
            return fail(Status::volume);
        if (!valid_id(found.identity) ||
            found.parent != (node.parent == no_node ? Identity{} : s_.slots_[node.parent].admitted.identity))
            return fail(Status::identity);
        for (std::size_t j = 0U; j < i; ++j)
            if (found.identity == s_.slots_[j].admitted.identity)
                return fail(Status::identity);
        if (is_dir(node.kind)) {
            if (!found.case_insensitive)
                return fail(Status::namespace_shape);
            if (found.streams != StreamShape::closed_none || found.stream_extent != 0U)
                return fail(Status::stream);
            if (found.links == 0U)
                return fail(Status::link);
            if (found.extent != 0U)
                return fail(Status::extent);
            if (i == p_.destination() && !found.private_destination_acl)
                return fail(Status::metadata);
        } else {
            if (found.streams != StreamShape::closed_unnamed || found.stream_extent != found.extent)
                return fail(Status::stream);
            if (found.links != 1U)
                return fail(Status::link);
            if (found.extent > raw::max_member || found.extent > raw::max_logical - s_.logical_)
                return fail(Status::extent);
            s_.logical_ += static_cast<std::size_t>(found.extent);
        }
        slot.admitted = found;
        return true;
    }
    bool begin_hash(Index i, unsigned pass) noexcept {
        if (s_.hash_life_ == Life::held || s_.hash_life_ == Life::unknown)
            return fail(Status::unknown);
        if (!start(true))
            return false;
        s_.hash_life_ = Life::reserved;
        const auto receipt = b_.hash_begin(i, pass);
        s_.hash_ = receipt.owner;
        if (receipt.outcome == Outcome::known_refused && s_.hash_ == 0U) {
            s_.hash_life_ = Life::empty;
            return fail(Status::integrity);
        }
        if (receipt.outcome != Outcome::known_ok || s_.hash_ == 0U) {
            s_.hash_life_ = Life::unknown;
            return fail(Status::unknown);
        }
        for (const auto& slot : s_.slots_)
            if (slot.life == Life::held && slot.owner == s_.hash_) {
                s_.hash_life_ = Life::unknown;
                return fail(Status::unknown);
            }
        s_.hash_life_ = Life::held;
        return true;
    }
    bool read_exact(Index i, unsigned pass, std::size_t at, std::size_t n, bool eof) noexcept {
        if (!start(true))
            return false;
        const auto target = Output(s_.scratch_).first(n);
        const auto r = b_.read(i, s_.slots_[i].owner, pass, at, target);
        if (r.count > n || (r.outcome != Outcome::known_ok && r.count != 0U))
            return fail(Status::unknown);
        if (!known(r.outcome, Status::integrity))
            return false;
        if (r.count != (eof ? 0U : n))
            return fail(Status::integrity);
        if (eof)
            return true;
        if (!start(true))
            return false;
        const auto update = b_.hash_update(s_.hash_, View(target));
        if (update == Outcome::unknown)
            s_.hash_life_ = Life::unknown;
        return known(update, Status::integrity);
    }
    bool retire_hash(bool ordinary) noexcept {
        if (s_.hash_life_ != Life::held || !start(ordinary))
            return false;
        const auto result = b_.hash_retire(s_.hash_);
        if (result != Outcome::known_ok) {
            s_.hash_life_ = Life::unknown;
            return fail(Status::unknown);
        }
        s_.hash_life_ = Life::closed;
        s_.hash_ = 0U;
        return true;
    }
    bool snapshot(std::size_t f, unsigned pass) noexcept {
        const auto i = p_.file(f);
        const auto& slot = s_.slots_[i];
        if (!check(i, false) || !start(true) || !known(b_.seek_zero(i, slot.owner, pass), Status::integrity) ||
            !begin_hash(i, pass))
            return false;
        const auto extent = static_cast<std::size_t>(slot.admitted.extent);
        for (std::size_t at = 0U; at < extent;) {
            const auto n = std::min(scratch_bytes, extent - at);
            if (!read_exact(i, pass, at, n, false))
                return false;
            at += n;
        }
        if (!read_exact(i, pass, extent, 1U, true) || !start(true))
            return false;
        const auto receipt = b_.hash_finish(s_.hash_);
        if (receipt.outcome == Outcome::unknown)
            s_.hash_life_ = Life::unknown;
        if (!known(receipt.outcome, Status::integrity))
            return false;
        if (pass == 2U && receipt.digest != s_.digests_[f])
            return fail(Status::integrity);
        if (!retire_hash(true) || !check(i, false))
            return false;
        if (pass == 1U)
            s_.digests_[f] = receipt.digest;
        return true;
    }
    bool close_all() noexcept {
        for (std::size_t i = s_.count_; i > 0U; --i) {
            auto& slot = s_.slots_[i - 1U];
            if (slot.life == Life::empty || slot.life == Life::closed)
                continue;
            if (slot.life != Life::held || !start(false))
                return fail(Status::unknown);
            const auto r = b_.close_node(static_cast<Index>(i - 1U), slot.owner);
            if (r != Outcome::known_ok) {
                slot.life = Life::unknown;
                return fail(Status::unknown);
            }
            slot.life = Life::closed;
            slot.owner = 0U;
        }
        return true;
    }
    Status abort() noexcept {
        const auto origin = s_.status_;
        // Uncertain operation or owner is terminal: no cleanup successor.
        if (origin == Status::unknown)
            return origin;
        if (origin == Status::running)
            return finish(Status::unknown);
        s_.status_ = Status::running;
        if (s_.hash_life_ == Life::held && !retire_hash(false))
            return s_.status_;
        return close_all() ? finish(origin) : s_.status_;
    }
};

Status observe(const Plan& p, Backend& b, State& s, const std::atomic_bool& stop) noexcept {
    if (overlaps(&p, sizeof(p), &s, sizeof(s)) || overlaps(&p, sizeof(p), &stop, sizeof(stop)) ||
        overlaps(&s, sizeof(s), &stop, sizeof(stop)) || overlaps(&b, sizeof(b), &s, sizeof(s)) ||
        overlaps(&b, sizeof(b), &stop, sizeof(stop)) || overlaps(&b, sizeof(b), &p, sizeof(p)))
        return Status::overlap;
    if (!p.ready())
        return Status::input;
    if (s.status() != Status::unused)
        return Status::used;
    return SnapshotController(p, b, s, stop).run();
}

Status observe_source_only(const Plan& p, const SourceRoster& roster, Backend& b, State& s,
                           const std::atomic_bool& stop) noexcept {
    if (overlaps(&p, sizeof(p), &s, sizeof(s)) || overlaps(&p, sizeof(p), &stop, sizeof(stop)) ||
        overlaps(&s, sizeof(s), &stop, sizeof(stop)) || overlaps(&b, sizeof(b), &s, sizeof(s)) ||
        overlaps(&b, sizeof(b), &stop, sizeof(stop)) || overlaps(&b, sizeof(b), &p, sizeof(p)) ||
        overlaps(&roster, sizeof(roster), &p, sizeof(p)) || overlaps(&roster, sizeof(roster), &s, sizeof(s)) ||
        overlaps(&roster, sizeof(roster), &b, sizeof(b)) || overlaps(&roster, sizeof(roster), &stop, sizeof(stop)))
        return Status::overlap;
    if (!roster.ready_for(p))
        return Status::input;
    if (s.status() != Status::unused)
        return Status::used;
    return SnapshotController(p, b, s, stop, &roster).run();
}

Status retire(Backend& b, State& s) noexcept {
    if (s.status() != Status::ready)
        return s.status();
    return SnapshotController(b, s).release();
}

}  // namespace flitzzip::clean_user_root_snapshot

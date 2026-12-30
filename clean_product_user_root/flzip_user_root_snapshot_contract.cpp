#include "flzip_user_root_snapshot.hpp"
#include "flzip_user_root_snapshot_lexical_fixture.hpp"
#include "flzip_user_root_snapshot_plan_fixture.hpp"
#include "flzip_user_root_snapshot_positive_fixture.hpp"
#include "flzip_user_root_snapshot_trace_fixture.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

namespace root = flitzzip::clean_user_root_snapshot;
namespace fix = root::fixture;

namespace {
std::size_t checks{};
std::string_view context{"startup"};

void require(bool ok, const char* expression, int line) {
    ++checks;
    if (!ok) {
        std::cerr << "user-root neutral contract " << context << ':' << line << ' ' << expression << '\n';
        std::exit(1);
    }
}
#define REQUIRE(condition) require(static_cast<bool>(condition), #condition, __LINE__)

template <class T>
concept TemporaryNode = requires(T&& x) { std::move(x).node(0U); };
template <class T>
concept TemporaryLeaf = requires(T&& x) { std::move(x).final_leaf(); };
template <class T>
concept TemporarySlots = requires(T&& x) { std::move(x).slots(); };
template <class T>
concept TemporaryDigests = requires(T&& x) { std::move(x).digests(); };
static_assert(!TemporaryNode<root::Plan> && !TemporaryLeaf<root::Plan>);
static_assert(!TemporarySlots<root::State> && !TemporaryDigests<root::State>);
static_assert(!std::is_copy_constructible_v<root::Plan> && !std::is_move_constructible_v<root::Plan>);
static_assert(!std::is_copy_constructible_v<root::State> && !std::is_move_constructible_v<root::State>);

const fix::Lexical& lexical(std::string_view id) {
    const auto it =
        std::find_if(fix::lexical.begin(), fix::lexical.end(), [id](const auto& entry) { return entry.id == id; });
    REQUIRE(it != fix::lexical.end());
    return *it;
}
root::Request request(const fix::Lexical& x) {
    return {x.source, x.destination, x.final_leaf, x.staging_leaf, x.files};
}
const fix::ReferencePlan& reference(std::string_view id) {
    const auto it =
        std::find_if(fix::plans.begin(), fix::plans.end(), [id](const auto& entry) { return entry.id == id; });
    REQUIRE(it != fix::plans.end());
    return *it;
}
void compare_plan(const fix::Lexical& x, const root::Plan& p) {
    const auto& want = reference(x.id);
    REQUIRE(p.ready());
    REQUIRE(p.absolute_count() == x.absolute);
    REQUIRE(p.directory_count() == x.directories);
    REQUIRE(p.file_count() == x.members);
    REQUIRE(p.count() == x.owners);
    REQUIRE(p.count() == want.nodes.size());
    REQUIRE(want.canonical_sha256.size() == 64U);
    REQUIRE(p.source() == want.source);
    REQUIRE(p.destination() == want.destination);
    REQUIRE(p.final_leaf() == x.final_leaf);
    REQUIRE(p.staging_leaf() == x.staging_leaf);
    for (std::size_t i = 0U; i < p.count(); ++i) {
        const auto n = p.node(i);
        const auto& e = want.nodes[i];
        REQUIRE(n.path == e.path);
        REQUIRE(n.parent == e.parent);
        REQUIRE(n.depth == e.depth);
        REQUIRE(n.kind == e.kind);
        REQUIRE(n.access == e.access);
        REQUIRE(n.parent == root::no_node || n.parent < i);
    }
    REQUIRE(p.file_count() == want.order.size());
    for (std::size_t i = 0U; i < p.file_count(); ++i)
        REQUIRE(p.file(i) == want.order[i]);
    REQUIRE(p.file(p.file_count()) == root::no_node);
    REQUIRE(p.node(p.count()).path.empty());
}
void require_unpublished(const root::Plan& p) {
    REQUIRE(!p.ready() && p.count() == 0U && p.absolute_count() == 0U);
    REQUIRE(p.directory_count() == 0U && p.file_count() == 0U);
    REQUIRE(p.source() == root::no_node && p.destination() == root::no_node);
    REQUIRE(p.file(0U) == root::no_node && p.node(0U).path.empty());
    REQUIRE(p.final_leaf().empty() && p.staging_leaf().empty());
}
unsigned hex_nibble(char c) {
    REQUIRE((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    return static_cast<unsigned>(c <= '9' ? c - '0' : c - 'a' + 10);
}
root::Digest decode_digest(std::string_view value) {
    root::Digest result{};
    REQUIRE(value.size() == 2U * result.size());
    for (std::size_t i = 0U; i < result.size(); ++i)
        result[i] = static_cast<root::Byte>(hex_nibble(value[2U * i]) * 16U + hex_nibble(value[2U * i + 1U]));
    return result;
}
root::Byte invented(std::size_t file, std::size_t offset) {
    return static_cast<root::Byte>((file * 11U + offset * 37U + 17U) & 255U);
}
root::Token node_token(root::Index i) {
    return 1000U + i;
}
root::Token hash_token(root::Index i, unsigned pass) {
    return 10000U + 2U * i + pass;
}
root::Identity node_id(root::Index i) {
    return {7U, static_cast<std::uint64_t>(i) + 1U, 0U};
}
std::string ordinal(root::Index i) {
    return std::to_string(i);
}
std::string key(root::Index i, unsigned pass) {
    return ordinal(i) + ':' + std::to_string(pass);
}
std::string chunk_key(root::Index i, unsigned pass, std::size_t at, std::size_t bytes) {
    return key(i, pass) + ':' + std::to_string(at) + ':' + std::to_string(bytes);
}
enum class Mode { normal, node_refused_with_owner, hash_alias, hash_refused_with_owner, impossible_read, acl };

class Fake final : public root::Backend {
  public:
    Fake(const root::Plan& p, const fix::Positive& expected, std::atomic_bool& stop, const fix::Trace* trace = nullptr,
         Mode mode = Mode::normal)
        : p_(p), expected_(expected), stop_(stop), trace_(trace), mode_(mode) {
        REQUIRE(p.file_count() == expected.members.size());
        for (std::size_t f = 0U; f < p.file_count(); ++f) {
            REQUIRE(p.node(p.file(f)).path == expected.members[f].path);
            file_indices_[p.file(f)] = f;
            extents_[p.file(f)] = expected.members[f].extent;
        }
        if (trace_ != nullptr && trace_->stop_before) {
            stop_after_ = 0U;
            for (const auto event : trace_->events) {
                if (event.starts_with("close:") || event.starts_with("hash_abort_retire:"))
                    break;
                ++stop_after_;
            }
            if (stop_after_ == 0U) {
                stop_.store(true);
                aborting_ = true;
            }
        }
    }

    root::Open open_node(root::Index i, root::NodeView node, root::Token parent) noexcept override {
        REQUIRE(i < p_.count() && i == opens_++);
        REQUIRE(!live_[i]);
        const auto original = p_.node(i);
        REQUIRE(node.path == original.path && node.parent == original.parent && node.kind == original.kind);
        REQUIRE(node.access == original.access && node.depth == original.depth);
        REQUIRE(parent == (node.parent == root::no_node ? 0U : node_token(node.parent)));
        REQUIRE(node.parent == root::no_node || live_[node.parent]);
        const auto event = "open:" + ordinal(i);
        record(event);
        if (mode_ == Mode::node_refused_with_owner && i == 3U) {
            live_[i] = true;
            return {root::Outcome::known_refused, node_token(i)};
        }
        if (fault(event)) {
            if (trace_->id == "open3_unknown") {
                live_[i] = true;
                return {root::Outcome::unknown, node_token(i)};
            }
            if (trace_->id == "open3_valid_alias") {
                live_[i] = true;
                return {root::Outcome::known_ok, node_token(1U)};
            }
            aborting_ = true;
            return {root::Outcome::known_refused, 0U};
        }
        live_[i] = true;
        return {root::Outcome::known_ok, node_token(i)};
    }

    root::Observation mark_node(root::Index i, root::Token owner) noexcept override {
        require_owner(i, owner);
        const auto node = p_.node(i);
        const auto visits = marks_[i]++;
        std::string event = "mark:" + ordinal(i);
        if (visits == 0U)
            event += ":admit";
        else if (node.kind == root::Kind::regular && visits <= 4U)
            event += ':' + std::to_string((visits + 1U) / 2U) + (visits % 2U == 1U ? ":pre" : ":post");
        else
            event += ":final";
        record(event);
        const bool dir = node.kind != root::Kind::regular;
        root::Mark mark{};
        mark.identity = node_id(i);
        mark.parent = node.parent == root::no_node ? root::Identity{} : node_id(node.parent);
        mark.kind = node.kind;
        mark.extent = extents_[i];
        mark.stream_extent = extents_[i];
        mark.created = 19;
        mark.written = 53;
        mark.changed = 101;
        mark.attributes = dir ? 0x10U : 0x80U;
        mark.links = 1U;
        mark.streams = dir ? root::StreamShape::closed_none : root::StreamShape::closed_unnamed;
        mark.local_ntfs = true;
        mark.exact_name = true;
        mark.ordinary = true;
        mark.no_reparse = true;
        mark.deny_write_delete = true;
        mark.case_insensitive = dir;
        mark.private_destination_acl = i == p_.destination();
        if (mode_ == Mode::acl && i == p_.destination() && visits == 0U) {
            mark.private_destination_acl = false;
            aborting_ = true;
        }
        if (fault(event)) {
            aborting_ = true;
            const auto id = trace_->id;
            if (id == "mark3_reparse" || id == "known_abort_close_unknown_after3")
                mark.no_reparse = false;
            else if (id == "mark4_volume")
                mark.identity.volume = 8U;
            else if (id == "mark4_duplicate_id")
                mark.identity = node_id(1U);
            else if (id == "mark5_stream")
                mark.streams = root::StreamShape::unproved;
            else if (id == "mark5_hardlink")
                mark.links = 2U;
            else if (id == "mark5_extent") {
                mark.extent = root::raw::max_member + 1U;
                mark.stream_extent = mark.extent;
            } else if (id == "mark7_case_sensitive")
                mark.case_insensitive = false;
            else if (id == "mark9_post_change" || id == "final_mark_change")
                ++mark.changed;
            else
                REQUIRE(false);
        }
        return {root::Outcome::known_ok, mark};
    }

    root::Outcome seek_zero(root::Index i, root::Token owner, unsigned pass) noexcept override {
        require_owner(i, owner);
        REQUIRE(p_.node(i).kind == root::Kind::regular && !hash_active_);
        REQUIRE(pass == 1U || pass == 2U);
        REQUIRE(marks_[i] == (pass == 1U ? 2U : 4U));
        active_ = i;
        active_pass_ = pass;
        offset_ = 0U;
        pending_ = 0U;
        hashed_ = 0U;
        eof_ = false;
        record("seek:" + key(i, pass));
        return root::Outcome::known_ok;
    }

    root::Open hash_begin(root::Index i, unsigned pass) noexcept override {
        REQUIRE(!hash_active_ && i == active_ && pass == active_pass_);
        const auto event = "hash_begin:" + key(i, pass);
        record(event);
        hash_active_ = true;
        if (mode_ == Mode::hash_alias)
            return {root::Outcome::known_ok, node_token(i)};
        if (mode_ == Mode::hash_refused_with_owner)
            return {root::Outcome::known_refused, hash_token(i, pass)};
        return {fault(event) ? root::Outcome::unknown : root::Outcome::known_ok, hash_token(i, pass)};
    }

    root::Read read(root::Index i, root::Token owner, unsigned pass, std::size_t at,
                    root::Output output) noexcept override {
        require_owner(i, owner);
        REQUIRE(hash_active_ && i == active_ && pass == active_pass_);
        REQUIRE(at == offset_ && pending_ == 0U && !eof_);
        REQUIRE(at <= extents_[i]);
        const auto n = std::min(root::scratch_bytes, extents_[i] - at);
        REQUIRE(output.size() == (n == 0U ? 1U : n));
        const auto event = n == 0U ? "eof:" + key(i, pass) : "read:" + chunk_key(i, pass, at, n);
        record(event);
        ++read_calls_;
        if (mode_ == Mode::impossible_read)
            return {root::Outcome::known_ok, output.size() + 1U};
        if (fault(event)) {
            if (trace_->id == "read9_unknown")
                return {root::Outcome::unknown, 0U};
            aborting_ = true;
            if (trace_->id == "eof9_extra") {
                REQUIRE(n == 0U);
                output[0U] = root::Byte{0x19};
                return {root::Outcome::known_ok, 1U};
            }
            REQUIRE(n != 0U);
            return {root::Outcome::known_ok, n - 1U};
        }
        if (n == 0U)
            eof_ = true;
        else {
            const auto f = file_indices_[i];
            for (std::size_t j = 0U; j < n; ++j)
                output[j] = invented(f, at + j);
            pending_ = n;
            offset_ += n;
        }
        return {root::Outcome::known_ok, n};
    }

    root::Outcome hash_update(root::Token owner, root::View bytes) noexcept override {
        require_hash(owner);
        REQUIRE(pending_ != 0U && bytes.size() == pending_ && hashed_ + pending_ == offset_);
        const auto event = "hash_update:" + chunk_key(active_, active_pass_, hashed_, bytes.size());
        record(event);
        const auto f = file_indices_[active_];
        for (std::size_t j = 0U; j < bytes.size(); ++j)
            REQUIRE(bytes[j] == invented(f, hashed_ + j));
        if (fault(event))
            return root::Outcome::unknown;
        hashed_ += bytes.size();
        pending_ = 0U;
        return root::Outcome::known_ok;
    }

    root::HashValue hash_finish(root::Token owner) noexcept override {
        require_hash(owner);
        REQUIRE(pending_ == 0U && eof_ && hashed_ == extents_[active_]);
        const auto event = "hash_finish:" + key(active_, active_pass_);
        record(event);
        const auto f = file_indices_[active_];
        auto digest = decode_digest(expected_.members[f].sha256);
        if (fault(event)) {
            if (trace_->id == "hash_finish_unknown")
                return {root::Outcome::unknown, {}};
            REQUIRE(trace_->id == "hash_second_mismatch" && active_pass_ == 2U);
            digest[0U] ^= root::Byte{1U};
            aborting_ = true;
        }
        return {root::Outcome::known_ok, digest};
    }

    root::Outcome hash_retire(root::Token owner) noexcept override {
        require_hash(owner);
        const auto event = std::string(aborting_ ? "hash_abort_retire:" : "hash_retire:") + key(active_, active_pass_);
        record(event);
        if (fault(event) || (aborting_ && trace_ != nullptr && trace_->close_fault == -2))
            return root::Outcome::unknown;
        hash_active_ = false;
        return root::Outcome::known_ok;
    }

    root::Advisory destination_absence(root::Token destination, std::string_view final_leaf,
                                       std::string_view staging_leaf) noexcept override {
        require_owner(p_.destination(), destination);
        REQUIRE(final_leaf == p_.final_leaf() && staging_leaf == p_.staging_leaf() && !hash_active_);
        constexpr std::string_view event = "destination_advisory_absence";
        record(event);
        if (fault(event)) {
            if (trace_->id == "destination_unknown")
                return root::Advisory::unknown;
            aborting_ = true;
            return root::Advisory::known_conflict;
        }
        return root::Advisory::known_absent;
    }

    root::Outcome close_node(root::Index i, root::Token owner) noexcept override {
        require_owner(i, owner);
        REQUIRE(!hash_active_);
        for (std::size_t j = static_cast<std::size_t>(i) + 1U; j < p_.count(); ++j)
            REQUIRE(!live_[j]);
        record("close:" + ordinal(i));
        if (trace_ != nullptr && trace_->close_fault == static_cast<int>(i))
            return root::Outcome::unknown;
        live_[i] = false;
        return root::Outcome::known_ok;
    }

    [[nodiscard]] std::size_t calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t reads() const noexcept {
        return read_calls_;
    }
    void explicit_retirement() noexcept {
        REQUIRE(trace_ == nullptr || calls_ == trace_->events.size());
        trace_ = nullptr;
    }

  private:
    const root::Plan& p_;
    const fix::Positive& expected_;
    std::atomic_bool& stop_;
    const fix::Trace* trace_{};
    Mode mode_{Mode::normal};
    std::array<bool, root::max_owners> live_{};
    std::array<unsigned, root::max_owners> marks_{};
    std::array<std::size_t, root::max_owners> file_indices_{}, extents_{};
    std::size_t calls_{}, opens_{}, read_calls_{}, offset_{}, pending_{}, hashed_{}, stop_after_{};
    root::Index active_{root::no_node};
    unsigned active_pass_{};
    bool hash_active_{}, eof_{}, aborting_{};

    void require_owner(root::Index i, root::Token owner) const noexcept {
        REQUIRE(i < p_.count() && live_[i] && owner == node_token(i));
    }
    void require_hash(root::Token owner) const noexcept {
        REQUIRE(hash_active_ && owner == hash_token(active_, active_pass_));
    }
    void record(std::string_view event) {
        if (trace_ != nullptr) {
            REQUIRE(calls_ < trace_->events.size());
            REQUIRE(trace_->events[calls_] == event);
        }
        ++calls_;
        if (trace_ != nullptr && trace_->stop_before && calls_ == stop_after_) {
            stop_.store(true);
            aborting_ = true;
        }
    }
    [[nodiscard]] bool fault(std::string_view event) const noexcept {
        return trace_ != nullptr && !trace_->stop_before && event == trace_->trigger;
    }
};

void compare_snapshot(const root::Plan& p, const fix::Positive& expected, const root::State& s, const Fake& backend) {
    REQUIRE(s.status() == root::Status::ready);
    REQUIRE(s.logical_extent() == expected.logical);
    REQUIRE(s.digests().size() == expected.members.size());
    REQUIRE(backend.reads() == expected.read_calls);
    std::size_t chunks{};
    for (std::size_t f = 0U; f < expected.members.size(); ++f) {
        REQUIRE(s.digests()[f] == decode_digest(expected.members[f].sha256));
        chunks += expected.members[f].chunks;
    }
    const auto calls = 3U * p.count() + 14U * p.file_count() + 4U * chunks + 1U;
    REQUIRE(s.calls() == calls && backend.calls() == calls && s.polls() == calls + 1U);
    REQUIRE(s.calls() <= root::max_normal_calls && s.polls() <= root::max_stop_polls);
    REQUIRE(s.hash_life() == root::Life::closed);
    REQUIRE(s.slots().size() == p.count());
    for (std::size_t i = 0U; i < p.count(); ++i) {
        REQUIRE(s.slots()[i].life == root::Life::held);
        REQUIRE(s.slots()[i].owner == node_token(static_cast<root::Index>(i)));
    }
}

void retire_ready(const root::Plan& p, const fix::Positive& positive, root::State& s, Fake& backend,
                  std::atomic_bool& stop) {
    const auto calls = s.calls(), polls = s.polls();
    // Different adapters and repeated observation cannot retire or replace a ready owner.
    Fake different(p, positive, stop);
    REQUIRE(root::retire(different, s) == root::Status::input);
    REQUIRE(different.calls() == 0U && s.status() == root::Status::ready && s.calls() == calls);
    REQUIRE(root::observe(p, backend, s, stop) == root::Status::used && s.calls() == calls);
    backend.explicit_retirement();
    stop.store(true);
    REQUIRE(root::retire(backend, s) == root::Status::retired);
    REQUIRE(s.calls() == calls + p.count() && backend.calls() == s.calls() && s.polls() == polls);
    REQUIRE(s.calls() <= root::max_callbacks);
    REQUIRE(s.digests().empty() && s.logical_extent() == 0U);
    for (const auto& slot : s.slots())
        REQUIRE(slot.life == root::Life::closed && slot.owner == 0U);
    REQUIRE(root::retire(backend, s) == root::Status::retired && s.calls() == calls + p.count());
}

void lexical_contract() {
    std::size_t positive{}, refused{};
    for (const auto& x : fix::lexical) {
        context = x.id;
        root::Plan p;
        std::atomic_bool stop{false};
        REQUIRE(root::make_plan(request(x), p, stop) == x.want);
        if (x.want == root::PlanStatus::ok) {
            ++positive;
            compare_plan(x, p);
            REQUIRE(root::make_plan(request(x), p, stop) == root::PlanStatus::used);
            compare_plan(x, p);
        } else {
            ++refused;
            require_unpublished(p);
        }
    }
    REQUIRE(positive == 8U && refused == 47U);
}

void positive_contract() {
    for (const auto& expected : fix::snapshots) {
        context = expected.id;
        const auto& x = lexical(expected.lexical_id);
        root::Plan p;
        std::atomic_bool stop{false};
        REQUIRE(root::make_plan(request(x), p, stop) == root::PlanStatus::ok);
        compare_plan(x, p);
        root::State state;
        Fake backend(p, expected, stop);
        REQUIRE(root::observe(p, backend, state, stop) == root::Status::ready);
        compare_snapshot(p, expected, state, backend);
        if (expected.id == "max_chunk_bound") {
            REQUIRE(state.calls() == root::max_normal_calls);
            REQUIRE(state.polls() == root::max_stop_polls);
            REQUIRE(backend.reads() == root::max_read_calls);
        }
        retire_ready(p, expected, state, backend, stop);
    }
}

void trace_contract() {
    const auto& expected = fix::snapshots[0U];
    const auto& x = lexical(expected.lexical_id);
    for (const auto& t : fix::traces) {
        context = t.id;
        root::Plan p;
        std::atomic_bool stop{false};
        REQUIRE(root::make_plan(request(x), p, stop) == root::PlanStatus::ok);
        root::State state;
        Fake backend(p, expected, stop, &t);
        REQUIRE(root::observe(p, backend, state, stop) == t.terminal);
        REQUIRE(state.status() == t.terminal && state.calls() == t.calls);
        REQUIRE(backend.calls() == t.calls && t.events.size() == t.calls);
        std::size_t polls{};
        for (const auto& event : t.events)
            if (!event.starts_with("close:") && !event.starts_with("hash_abort_retire:"))
                ++polls;
        if (t.stop_before || t.terminal == root::Status::ready)
            ++polls;
        REQUIRE(state.polls() == polls);
        std::size_t retained{};
        for (std::size_t i = 0U; i < state.slots().size(); ++i) {
            const auto& slot = state.slots()[i];
            if (slot.life == root::Life::held || slot.life == root::Life::unknown) {
                REQUIRE(retained < t.retained.size());
                REQUIRE(t.retained[retained].index == i && t.retained[retained].life == slot.life);
                REQUIRE(slot.owner != 0U);
                ++retained;
            } else {
                REQUIRE(slot.life == root::Life::empty || slot.life == root::Life::closed);
                REQUIRE(slot.owner == 0U);
            }
        }
        REQUIRE(retained == t.retained.size());
        const auto hash_retained = state.hash_life() == root::Life::held || state.hash_life() == root::Life::unknown;
        REQUIRE(hash_retained == !t.hash_retained.empty());
        if (t.terminal == root::Status::ready) {
            compare_snapshot(p, expected, state, backend);
            retire_ready(p, expected, state, backend, stop);
        } else {
            REQUIRE(state.digests().empty() && state.logical_extent() == 0U);
            REQUIRE(root::retire(backend, state) == t.terminal && state.calls() == t.calls);
            REQUIRE(root::observe(p, backend, state, stop) == root::Status::used && state.calls() == t.calls);
        }
    }
}

void boundary_contract() {
    context = "alias-and-authority";
    const auto& expected = fix::snapshots[0U];
    const auto& x = lexical(expected.lexical_id);
    std::atomic_bool stop{false};
    root::Plan p;
    auto r = request(x);
    r.source = {reinterpret_cast<const char*>(&p), 1U};
    REQUIRE(root::make_plan(r, p, stop) == root::PlanStatus::overlap);
    require_unpublished(p);
    auto aliased = x.files;
    aliased[0U] = {reinterpret_cast<const char*>(&stop), 1U};
    r = request(x);
    r.files = aliased;
    REQUIRE(root::make_plan(r, p, stop) == root::PlanStatus::overlap);
    require_unpublished(p);
    stop.store(true);
    REQUIRE(root::make_plan(request(x), p, stop) == root::PlanStatus::stopped);
    require_unpublished(p);
    stop.store(false);
    const fix::Positive empty{"empty-neutral", "", {}, 0U, 0U};
    Fake unused(p, empty, stop);
    root::State unready;
    REQUIRE(root::observe(p, unused, unready, stop) == root::Status::input && unused.calls() == 0U);
    REQUIRE(unready.status() == root::Status::unused);
    REQUIRE(root::make_plan(request(x), p, stop) == root::PlanStatus::ok);
    for (const auto mode : {Mode::node_refused_with_owner, Mode::hash_alias, Mode::hash_refused_with_owner,
                            Mode::impossible_read, Mode::acl}) {
        root::State s;
        Fake backend(p, expected, stop, nullptr, mode);
        const auto want = mode == Mode::acl ? root::Status::metadata : root::Status::unknown;
        REQUIRE(root::observe(p, backend, s, stop) == want && s.status() == want);
        REQUIRE(s.digests().empty() && s.logical_extent() == 0U);
        if (mode == Mode::node_refused_with_owner) {
            REQUIRE(s.calls() == 7U && s.slots()[3U].life == root::Life::unknown);
        } else if (mode == Mode::hash_alias || mode == Mode::hash_refused_with_owner) {
            REQUIRE(s.calls() == 23U && s.hash_life() == root::Life::unknown);
        } else if (mode == Mode::impossible_read) {
            REQUIRE(s.calls() == 24U && s.hash_life() == root::Life::held);
        } else {
            for (const auto& slot : s.slots())
                REQUIRE(slot.life == root::Life::empty || slot.life == root::Life::closed);
        }
        const auto calls = s.calls();
        REQUIRE(root::retire(backend, s) == want && s.calls() == calls);
    }
}
}  // namespace

int main() {
    lexical_contract();
    positive_contract();
    trace_contract();
    boundary_contract();
    std::cout << "clean_user_root_neutral lexical_positive=8 lexical_refused=47 snapshots=9 traces=28 "
                 "boundary=9 max_owners=545 max_calls=3808 max_reads=766 max_poll=3809 checks="
              << checks << " native=0 writes=0\n";
    return 0;
}

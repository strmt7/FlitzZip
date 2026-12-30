#pragma once

// Private original extraction lifecycle shared by the default Raw wrapper
// and separately compiled explicit Raw/Fill wrapper. Decoded offsets are
// logical, never inferred from compressed payload position.
#include "flzip_raw_extract.hpp"

#include <algorithm>
#include <type_traits>
#include <vector>

namespace flitzzip::clean_raw_v1_extract {
namespace detail {
struct RawCodec;
struct FillCodec;
inline constexpr bool alnum(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
inline constexpr char fold(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
inline bool fold_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i)
        if (fold(a[i]) != fold(b[i]))
            return false;
    return true;
}
inline bool valid_segment(std::string_view name) noexcept {
    if (name.empty() || name.size() > raw::max_segment || !alnum(name.front()) || name.back() == '.')
        return false;
    for (char c : name)
        if (!alnum(c) && c != '_' && c != '-' && c != '.')
            return false;
    const auto base = name.substr(0U, name.find('.'));
    if (fold_equal(base, "con") || fold_equal(base, "prn") || fold_equal(base, "aux") || fold_equal(base, "nul"))
        return false;
    return !(base.size() == 4U && base[3] >= '1' && base[3] <= '9' &&
             (fold_equal(base.substr(0U, 3U), "com") || fold_equal(base.substr(0U, 3U), "lpt")));
}
inline bool identity_ok(const Identity& id) noexcept {
    return id.volume != 0U && (id.high != 0U || id.low != 0U);
}
inline bool valid_parent(const Parent& p) noexcept {
    return identity_ok(p.identity) && p.lease != 0U && p.ordinary_directory && p.no_reparse && p.private_staging;
}
struct LogicalMember {
    std::string_view path;
    std::size_t offset{};
    std::size_t size{};
};
inline std::size_t child(Plan& plan, std::size_t parent, std::string_view leaf, Kind kind, std::size_t member,
                         const LogicalMember& record) noexcept {
    if (!valid_segment(leaf))
        return no_parent;
    for (std::size_t i = 1U; i < plan.count; ++i) {
        const auto& n = plan.nodes[i];
        if (n.parent != parent || !fold_equal(n.name(), leaf))
            continue;
        // A folded directory match is not authority for another spelling.
        if (kind == Kind::directory && n.kind == Kind::directory && n.name() == leaf)
            return i;
        return no_parent;
    }
    if (plan.count == max_nodes || (kind == Kind::directory && plan.directories == max_directories))
        return no_parent;
    const auto i = plan.count++;
    auto& n = plan.nodes[i];
    n.kind = kind;
    n.parent = parent;
    n.leaf_size = leaf.size();
    std::copy(leaf.begin(), leaf.end(), n.leaf.begin());
    if (kind == Kind::file) {
        n.member = member;
        n.offset = record.offset;
        n.extent = record.size;
        ++plan.files;
    } else {
        ++plan.directories;
    }
    return i;
}
template <class Codec, class Parsed> bool build_plan(Plan& plan, const Codec& codec, const Parsed& parsed) noexcept {
    plan.nodes[0].kind = Kind::root;
    plan.count = 1U;
    plan.directories = 1U;
    plan.logical = codec.logical(parsed);
    const auto count = codec.count(parsed);
    if (count == 0U || count > raw::max_members || plan.logical > raw::max_logical)
        return false;
    std::size_t cursor = 0U;
    for (std::size_t m = 0U; m < count; ++m) {
        const auto record = codec.member(parsed, m);
        if (record.offset != cursor || record.size > raw::max_member || record.size > plan.logical - cursor)
            return false;
        cursor += record.size;
        const auto path = record.path;
        std::size_t parent = 0U;
        std::size_t at = 0U;
        for (std::size_t depth = 1U; depth <= raw::max_segments; ++depth) {
            const auto slash = path.find('/', at);
            const bool final = slash == std::string_view::npos;
            const auto end = final ? path.size() : slash;
            parent = child(plan, parent, path.substr(at, end - at), final ? Kind::file : Kind::directory, m, record);
            if (parent == no_parent)
                return false;
            if (final)
                break;
            if (depth == raw::max_segments)
                return false;
            at = end + 1U;
        }
    }
    return cursor == plan.logical && plan.files == count && plan.count == plan.files + plan.directories;
}
}  // namespace detail

class Controller {
  public:
    Controller(Backend& backend, State& state, const Parent& parent, std::string_view final_leaf) noexcept
        : backend_(backend), state_(state), parent_(parent), final_(final_leaf) {}

    template <class Codec>
    Status run(const Codec& codec, raw::View archive, std::span<const ExpectedMember> expected) noexcept {
        static_assert(std::is_same_v<Codec, detail::RawCodec> || std::is_same_v<Codec, detail::FillCodec>);
        if (state_.status_ != Status::unused)
            return state_.status_;
        state_.status_ = Status::running;
        if (!detail::valid_segment(final_))
            return set(Status::target, Phase::preflight);
        if (!detail::valid_parent(parent_))
            return set(Status::parent, Phase::preflight);
        const auto parsed = codec.inspect(archive);
        const auto shape = codec.status(parsed);
        if (shape != Status::running)
            return set(shape, Phase::preflight);
        if (!codec.roster_equal(parsed, expected))
            return set(Status::expected_roster, Phase::preflight);
        if (!detail::build_plan(state_.plan_, codec, parsed))
            return set(Status::path_alias, Phase::preflight);
        if (!decode(archive, codec, parsed))
            return state_.status_;
        if (codec.stopped() || backend_.stop_requested())
            return set(Status::stopped_no_io, Phase::begin);
        if (!create_root())
            return state_.status_;
        if (!create_tree() || !seal())
            return state_.status_;
        return publish();
    }

  private:
    Backend& backend_;
    State& state_;
    const Parent& parent_;
    std::string_view final_;
    std::vector<raw::Byte> body_;

    Status set(Status status, Phase phase) noexcept {
        state_.status_ = status;
        state_.phase_ = phase;
        return status;
    }
    template <class Codec, class Parsed>
    bool decode(raw::View archive, const Codec& codec, const Parsed& parsed) noexcept {
        try {
            body_.resize(codec.logical(parsed));
        } catch (...) {
            set(Status::resource, Phase::preflight);
            return false;
        }
        if (body_.capacity() > raw::max_logical) {
            set(Status::resource, Phase::preflight);
            return false;
        }
        std::array<raw::OutputMember, raw::max_members> outputs{};
        const auto count = codec.count(parsed);
        if (count > outputs.size()) {
            set(Status::wire, Phase::preflight);
            return false;
        }
        for (std::size_t i = 0U; i < count; ++i) {
            const auto r = codec.member(parsed, i);
            if (r.offset > body_.size() || r.size > body_.size() - r.offset) {
                set(Status::wire, Phase::preflight);
                return false;
            }
            outputs[i] = {r.path, r.size, raw::Output(body_).subspan(r.offset, r.size)};
        }
        const auto restored = codec.restore_all(archive, {outputs.data(), count});
        if (restored != Status::running) {
            set(restored, Phase::preflight);
            return false;
        }
        return true;
    }
    bool count(Phase phase) noexcept {
        if (state_.calls_ == max_backend_calls) {
            set(Status::unknown, phase);
            return false;
        }
        ++state_.calls_;
        return true;
    }
    bool before(Phase phase) noexcept {
        if (backend_.stop_requested()) {
            abort(phase);
            return false;
        }
        return count(phase);
    }
    bool owner_valid(std::size_t index, const Owner& owner, bool reopened) const noexcept {
        const auto& node = state_.plan_.nodes[index];
        if (!detail::identity_ok(owner.identity) || owner.identity.volume != parent_.identity.volume ||
            owner.identity == parent_.identity || owner.token == 0U || owner.token == parent_.lease ||
            owner.kind != node.kind || owner.parent != node.parent || owner.generation != (reopened ? 2U : 1U))
            return false;
        const auto& slot = state_.slots_[index];
        if (reopened && owner.identity != slot.original.identity)
            return false;
        for (std::size_t j = 0U; j < state_.created_; ++j) {
            const auto& prev = state_.slots_[j];
            if (j != index && owner.identity == prev.original.identity)
                return false;
            if (owner.token == prev.original.token || (j != index && owner.token == prev.active.token))
                return false;
        }
        return true;
    }
    bool accept_created(std::size_t index, Outcome result, Phase phase) noexcept {
        auto& slot = state_.slots_[index];
        if (result == Outcome::known_ok && owner_valid(index, slot.active, false)) {
            slot.original = slot.active;
            slot.life = Life::held;
            ++state_.created_;
            return true;
        }
        if (result == Outcome::known_refused && slot.active == Owner{}) {
            if (index == 0U)
                set(Status::known_refused, phase);
            else
                abort(phase);
            return false;
        }
        slot.life = Life::unknown;
        set(Status::unknown, phase);
        return false;
    }
    bool create_root() noexcept {
        if (!count(Phase::begin))
            return false;
        auto& root = state_.slots_[0];
        return accept_created(0U, backend_.begin(parent_, final_, root.active), Phase::begin);
    }
    bool outcome(Outcome value, Phase phase) noexcept {
        if (value == Outcome::known_ok)
            return true;
        if (value == Outcome::known_refused)
            abort(phase);
        else
            set(Status::unknown, phase);
        return false;
    }
    bool fill_file(std::size_t index) noexcept {
        const auto& node = state_.plan_.nodes[index];
        const auto& owner = state_.slots_[index].active;
        const auto data = raw::View(body_).subspan(node.offset, node.extent);
        if (!data.empty()) {
            if (!before(Phase::write))
                return false;
            const auto receipt = backend_.write_once(owner, data);
            if (receipt.count > data.size() ||
                (receipt.outcome != Outcome::known_ok && receipt.outcome != Outcome::known_refused)) {
                set(Status::unknown, Phase::write);
                return false;
            }
            if (receipt.outcome != Outcome::known_ok || receipt.count != data.size()) {
                abort(Phase::write);
                return false;
            }
        }
        if (!before(Phase::flush) || !outcome(backend_.flush(owner), Phase::flush))
            return false;
        return before(Phase::verify_file) && outcome(backend_.verify_file(owner, data), Phase::verify_file);
    }
    bool create_tree() noexcept {
        for (std::size_t i = 1U; i < state_.plan_.count; ++i) {
            const auto& node = state_.plan_.nodes[i];
            if (!before(Phase::create))
                return false;
            auto& slot = state_.slots_[i];
            const auto& owner = state_.slots_[node.parent].active;
            if (!accept_created(i, backend_.create(owner, node, slot.active), Phase::create))
                return false;
            if (node.kind == Kind::file && !fill_file(i))
                return false;
        }
        return before(Phase::verify_tree) &&
               outcome(backend_.verify_tree(state_.plan_, state_.slots()), Phase::verify_tree);
    }
    bool seal() noexcept {
        for (std::size_t i = state_.created_; i > 1U; --i) {
            auto& slot = state_.slots_[i - 1U];
            if (!before(Phase::close_descendant))
                return false;
            if (backend_.close_descendant(slot.active) != Outcome::known_ok) {
                slot.life = Life::unknown;
                set(Status::unknown, Phase::close_descendant);
                return false;
            }
            slot.active = {};
            slot.life = Life::closed;
        }
        return before(Phase::prepublish) &&
               outcome(backend_.prepublish(parent_, state_.slots_[0].active, final_, state_.plan_, state_.slots()),
                       Phase::prepublish);
    }
    Status publish() noexcept {
        if (!before(Phase::publish))
            return state_.status_;
        auto& root = state_.slots_[0];
        const auto receipt = backend_.publish(parent_, root.active, final_);
        if (receipt.outcome == Outcome::known_refused && receipt.staging_unchanged && !receipt.final_matches &&
            !receipt.staging_absent) {
            abort(Phase::publish);
            return state_.status_;
        }
        if (receipt.outcome != Outcome::known_ok || !receipt.final_matches || !receipt.staging_absent ||
            receipt.staging_unchanged) {
            root.life = Life::unknown;
            return set(Status::publication_unknown, Phase::publish);
        }
        state_.published_ = true;
        if (!count(Phase::close_root) || backend_.close_root(root.active) != Outcome::known_ok) {
            root.life = Life::unknown;
            return set(Status::published_close_unknown, Phase::close_root);
        }
        root.active = {};
        root.life = Life::closed;
        return set(Status::committed, Phase::close_root);
    }
    bool reacquire_closed(std::size_t i) noexcept {
        auto& slot = state_.slots_[i];
        if (slot.life == Life::held)
            return true;
        const auto& node = state_.plan_.nodes[i];
        if (slot.life != Life::closed || !count(Phase::reacquire))
            return false;
        const auto result = backend_.reacquire(state_.slots_[node.parent].active, node, slot.original, slot.active);
        if (result == Outcome::known_ok && owner_valid(i, slot.active, true)) {
            slot.life = Life::held;
            return true;
        }
        if (result == Outcome::known_refused && slot.active == Owner{})
            set(Status::abort_incomplete, Phase::reacquire);
        else {
            slot.life = Life::unknown;
            set(Status::unknown, Phase::reacquire);
        }
        return false;
    }
    bool erase_one(std::size_t i) noexcept {
        auto& slot = state_.slots_[i];
        const auto& node = state_.plan_.nodes[i];
        if (slot.life != Life::held || !count(Phase::erase))
            return false;
        const auto* parent = i == 0U ? nullptr : &state_.slots_[node.parent].active;
        const auto result = backend_.erase_owned(parent_, parent, node, slot.active);
        if (result == Outcome::known_ok) {
            slot.life = Life::deleted;
            slot.active = {};
            return true;
        }
        if (result == Outcome::known_refused)
            set(Status::abort_incomplete, Phase::erase);
        else {
            slot.life = Life::unknown;
            set(Status::unknown, Phase::erase);
        }
        return false;
    }
    void abort(Phase original) noexcept {
        if (state_.created_ == 0U) {
            set(Status::stopped_no_io, original);
            return;
        }
        // Reacquire only original closed descendants, parent-first, prior to
        // removing any owned nodes. No reopened generation can be retried.
        for (std::size_t i = 1U; i < state_.created_; ++i)
            if (!reacquire_closed(i))
                return;
        for (std::size_t i = state_.created_; i > 0U; --i)
            if (!erase_one(i - 1U))
                return;
        if (!count(Phase::verify_absent))
            return;
        const auto status = backend_.verify_absent(parent_, state_.slots_[0].original);
        if (status == Outcome::known_ok)
            set(Status::known_abort, original);
        else
            set(status == Outcome::known_refused ? Status::abort_incomplete : Status::unknown, Phase::verify_absent);
    }
};

}  // namespace flitzzip::clean_raw_v1_extract

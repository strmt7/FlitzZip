#pragma once

// Original bounded Windows-shaped ownership adapter. The transport is a closed,
// synchronous primitive boundary; this header performs no operating-system call.
// A native transport, API/ABI and hosted fixture are separately qualified.
#include "flzip_raw_extract.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_raw_v1_extract::native_tree {
using Handle = std::uintptr_t;
inline constexpr std::size_t max_children = raw::max_members;
inline constexpr std::size_t max_transport_calls = 32768U;
inline constexpr std::size_t no_index = max_nodes;
static_assert(max_children == 64U && max_nodes == 513U);

enum class Io { ok, no_effect, unknown };

struct Name {
    std::array<char, raw::max_segment> bytes{};
    std::size_t length{};
    [[nodiscard]] std::string_view view() const noexcept {
        return length <= bytes.size() ? std::string_view{bytes.data(), length} : std::string_view{};
    }
    bool operator==(const Name&) const = default;
};
struct Item {
    Name name{};
    Identity identity{};
    Kind kind{Kind::none};
    bool ordinary{};
    bool no_reparse{};
    bool operator==(const Item&) const = default;
};
struct Listing {
    std::array<Item, max_children> items{};
    std::size_t count{};
};
struct Meta {
    Identity identity{};
    Kind kind{Kind::none};
    std::uint64_t extent{};
    std::uint32_t links{};
    bool disk{};
    bool no_reparse{};
    bool delete_pending{};
};

// Only ok transfers a successful primitive result. The transport must write
// every acquired raw handle into its caller-owned slot before returning,
// including any contradictory/unknown acquisition. Known close clears the
// handle; unknown close retains it. No method retains a span or retries.
// no_effect is meaningful only where the adapter corroborates that predicate.
class Transport {
  public:
    virtual ~Transport() = default;
    [[nodiscard]] virtual bool stop_requested() noexcept = 0;
    [[nodiscard]] virtual Io info(Handle, Meta&) noexcept = 0;
    [[nodiscard]] virtual Io list(Handle, Listing&) noexcept = 0;
    [[nodiscard]] virtual Io create(Handle parent, const Name&, Kind, Handle& out) noexcept = 0;
    [[nodiscard]] virtual Io reopen(Handle parent, const Name&, Kind, bool delete_access, Handle& out) noexcept = 0;
    [[nodiscard]] virtual Io write(Handle, raw::View, std::size_t& written) noexcept = 0;
    [[nodiscard]] virtual Io flush(Handle) noexcept = 0;
    [[nodiscard]] virtual Io read_zero(Handle, raw::Output, std::size_t& read, bool& eof) noexcept = 0;
    [[nodiscard]] virtual Io rename(Handle, Handle parent, const Name&) noexcept = 0;
    [[nodiscard]] virtual Io mark_delete(Handle) noexcept = 0;
    [[nodiscard]] virtual Io close(Handle&) noexcept = 0;
};

struct Binding {
    Parent parent{};
    Handle borrowed{};
    Name stage{};
    Listing initial{};  // at most one independently predeclared ordinary child
};

[[nodiscard]] inline constexpr bool ascii_alnum(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
[[nodiscard]] inline constexpr char ascii_fold(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
[[nodiscard]] inline bool folded_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i)
        if (ascii_fold(a[i]) != ascii_fold(b[i]))
            return false;
    return true;
}
[[nodiscard]] inline bool make_name(std::string_view s, Name& out) noexcept {
    if (s.empty() || s.size() > raw::max_segment || !ascii_alnum(s.front()) || s.back() == '.')
        return false;
    for (char c : s)
        if (!ascii_alnum(c) && c != '_' && c != '-' && c != '.')
            return false;
    const auto base = s.substr(0U, s.find('.'));
    if (folded_equal(base, "con") || folded_equal(base, "prn") || folded_equal(base, "aux") ||
        folded_equal(base, "nul") ||
        (base.size() == 4U && base[3] >= '1' && base[3] <= '9' &&
         (folded_equal(base.substr(0U, 3U), "com") || folded_equal(base.substr(0U, 3U), "lpt"))))
        return false;
    out = {};
    out.length = s.size();
    std::copy(s.begin(), s.end(), out.bytes.begin());
    return true;
}
[[nodiscard]] inline bool valid_name(const Name& n) noexcept {
    Name exact{};
    return make_name(n.view(), exact) && exact == n;
}
[[nodiscard]] inline bool valid_identity(const Identity& i) noexcept {
    return i.volume != 0U && (i.high != 0U || i.low != 0U);
}
[[nodiscard]] inline constexpr Kind disk_kind(Kind k) noexcept {
    return k == Kind::root ? Kind::directory : k;
}
[[nodiscard]] inline bool same_node(const Node& a, const Node& b) noexcept {
    return a.leaf == b.leaf && a.leaf_size == b.leaf_size && a.parent == b.parent && a.member == b.member &&
           a.offset == b.offset && a.extent == b.extent && a.kind == b.kind;
}

// A backend is one retained transaction arena. No destructor issues I/O,
// especially after an unknown. The caller must retain the backend, transport
// and State together; destruction or process exit is not a known-close receipt.
class OwnedBackend final : public Backend {
  public:
    OwnedBackend(Transport& io, const Binding& binding) noexcept : io_(io), binding_(binding) {}
    OwnedBackend(const OwnedBackend&) = delete;
    OwnedBackend& operator=(const OwnedBackend&) = delete;
    [[nodiscard]] bool poisoned() const noexcept {
        return poisoned_;
    }
    [[nodiscard]] bool published() const noexcept {
        return published_;
    }
    [[nodiscard]] bool rename_succeeded() const noexcept {
        return rename_succeeded_;
    }
    [[nodiscard]] std::size_t transport_calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t retained_handles() const noexcept {
        std::size_t n = 0U;
        for (const auto& s : slots_)
            n += s.handle != 0U ? 1U : 0U;
        for (Handle h : temporary_)
            n += h != 0U ? 1U : 0U;
        return n;
    }
    [[nodiscard]] bool stop_requested() noexcept override {
        return poisoned_ || terminal_ || io_.stop_requested();
    }

    [[nodiscard]] Outcome begin(const Parent& p, std::string_view final_leaf, Owner& out) noexcept override {
        if (poisoned_ || terminal_ || count_ != 0U || out != Owner{} || !same_parent(p) ||
            !valid_name(binding_.stage) || !make_name(final_leaf, final_) ||
            folded_equal(binding_.stage.view(), final_.view()) || binding_.initial.count > 1U ||
            !valid_listing(binding_.initial) || !parent_meta() || !parent_exact(binding_.initial))
            return unknown();
        for (std::size_t i = 0U; i < binding_.initial.count; ++i) {
            const auto leaf = binding_.initial.items[i].name.view();
            if (folded_equal(leaf, final_.view()) || folded_equal(leaf, binding_.stage.view())) {
                terminal_ = true;
                return Outcome::known_refused;
            }
        }
        Node root{};
        root.kind = Kind::root;
        return new_slot(binding_.borrowed, binding_.stage, root, out);
    }

    [[nodiscard]] Outcome create(const Owner& parent, const Node& node, Owner& out) noexcept override {
        const auto i = active_index(parent);
        Name name{};
        if (i == no_index || count_ >= max_nodes || tree_verified_ || out != Owner{} || node.parent != i ||
            (node.kind != Kind::file && node.kind != Kind::directory) || node.leaf_size > node.leaf.size() ||
            !make_name(node.name(), name) || disk_kind(parent.kind) != Kind::directory ||
            !meta_matches(slots_[i].handle, parent, false, 0U))
            return unknown();
        if ((node.kind == Kind::file &&
             (node.member >= raw::max_members || node.extent > raw::max_member || node.offset > raw::max_logical ||
              node.extent > raw::max_logical - node.offset)) ||
            (node.kind == Kind::directory && (node.member != no_member || node.offset != 0U || node.extent != 0U)) ||
            name.bytes != node.leaf)
            return unknown();
        for (std::size_t j = 1U; j < count_; ++j)
            if (slots_[j].node.parent == i && folded_equal(slots_[j].node.name(), node.name()))
                return unknown();
        return new_slot(slots_[i].handle, name, node, out);
    }

    [[nodiscard]] WriteReceipt write_once(const Owner& owner, raw::View data) noexcept override {
        const auto i = active_index(owner);
        if (!file_ready(i) || data.empty() || data.size() != slots_[i].node.extent || slots_[i].wrote ||
            slots_[i].flushed || !meta_matches(slots_[i].handle, owner, true, 0U))
            return {unknown(), 0U};
        std::size_t written = 0U;
        if (!charge() || io_.write(slots_[i].handle, data, written) != Io::ok || written > data.size() ||
            !meta_matches(slots_[i].handle, owner, true, written))
            return {unknown(), 0U};
        if (written != data.size())
            return {Outcome::known_refused, written};
        slots_[i].wrote = true;
        return {Outcome::known_ok, written};
    }

    [[nodiscard]] Outcome flush(const Owner& owner) noexcept override {
        const auto i = active_index(owner);
        if (!file_ready(i) || slots_[i].flushed || (slots_[i].node.extent != 0U && !slots_[i].wrote) ||
            !meta_matches(slots_[i].handle, owner, true, slots_[i].node.extent) || !charge() ||
            io_.flush(slots_[i].handle) != Io::ok ||
            !meta_matches(slots_[i].handle, owner, true, slots_[i].node.extent))
            return unknown();
        slots_[i].flushed = true;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome verify_file(const Owner& owner, raw::View expected) noexcept override {
        const auto i = active_index(owner);
        if (!file_ready(i) || !slots_[i].flushed || slots_[i].verified || expected.size() != slots_[i].node.extent ||
            !read_matches(slots_[i].handle, owner, expected) || !retain_expected(i, expected))
            return unknown();
        slots_[i].verified = true;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome verify_tree(const Plan& plan, std::span<const Slot> by_controller) noexcept override {
        if (tree_verified_ || !plan_matches(plan, by_controller, false) || !all_held_tree())
            return unknown();
        tree_verified_ = true;
        next_close_ = count_;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome close_descendant(const Owner& owner) noexcept override {
        const auto i = active_index(owner);
        if (!tree_verified_ || i == no_index || i == 0U || next_close_ != i + 1U ||
            !meta_matches(slots_[i].handle, owner, owner.kind == Kind::file, slots_[i].node.extent) ||
            !close_known(slots_[i].handle))
            return unknown();
        slots_[i].active = {};
        slots_[i].life = Life::closed;
        --next_close_;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome prepublish(const Parent& p, const Owner& root, std::string_view final_leaf, const Plan& plan,
                                     std::span<const Slot> by_controller) noexcept override {
        if (!same_parent(p) || active_index(root) != 0U || final_leaf != final_.view() || !tree_verified_ ||
            prepublish_ || next_close_ != 1U || !plan_matches(plan, by_controller, true) || !parent_stage_exact() ||
            !read_recheck())
            return unknown();
        prepublish_ = true;
        return Outcome::known_ok;
    }

    [[nodiscard]] PublishReceipt publish(const Parent& p, const Owner& root,
                                         std::string_view final_leaf) noexcept override {
        if (!same_parent(p) || active_index(root) != 0U || final_leaf != final_.view() || !prepublish_ ||
            rename_attempted_ || !parent_stage_exact() || !meta_matches(slots_[0].handle, root, false, 0U) || !charge())
            return {unknown(), false, false, false};
        rename_attempted_ = true;
        const auto result = io_.rename(slots_[0].handle, binding_.borrowed, final_);
        if (result == Io::no_effect) {
            if (!capture_foreign_final() || !read_recheck() || !parent_collision_exact())
                return {unknown(), false, false, false};
            return {Outcome::known_refused, false, false, true};
        }
        if (result != Io::ok)
            return {unknown(), false, false, false};
        // Actual rename success is irrevocable, even if a later readback
        // does not establish a complete published receipt.
        rename_succeeded_ = true;
        if (!meta_matches(slots_[0].handle, root, false, 0U) || !parent_final_exact() || !read_recheck() ||
            !meta_matches(slots_[0].handle, root, false, 0U) || !parent_final_exact())
            return {unknown(), false, false, false};
        published_ = true;
        return {Outcome::known_ok, true, true, false};
    }

    [[nodiscard]] Outcome close_root(const Owner& owner) noexcept override {
        if (!published_ || active_index(owner) != 0U || !meta_matches(slots_[0].handle, owner, false, 0U) ||
            !close_known(slots_[0].handle))
            return unknown();
        slots_[0].active = {};
        slots_[0].life = Life::closed;
        terminal_ = true;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome reacquire(const Owner& parent, const Node& node, const Owner& original,
                                    Owner& out) noexcept override {
        const auto p = active_index(parent);
        const auto i = original_index(original);
        Name name{};
        if (rename_succeeded_ || p == no_index || i == no_index || i == 0U || slots_[i].life != Life::closed ||
            slots_[i].handle != 0U || out != Owner{} || node.parent != p || !same_node(node, slots_[i].node) ||
            !make_name(node.name(), name) || !meta_matches(slots_[p].handle, parent, false, 0U) || !charge())
            return unknown();
        if (io_.reopen(slots_[p].handle, name, disk_kind(node.kind), true, slots_[i].handle) != Io::ok ||
            !unique_handle(slots_[i].handle, i) ||
            !meta_matches(slots_[i].handle, original, node.kind == Kind::file, node.extent))
            return unknown();
        out = original;
        out.token = new_token();
        out.generation = 2U;
        slots_[i].active = out;
        slots_[i].life = Life::held;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome erase_owned(const Parent& p, const Owner* parent, const Node& node,
                                      const Owner& owner) noexcept override {
        const auto i = active_index(owner);
        if (rename_succeeded_ || !same_parent(p) || i == no_index || !same_node(node, slots_[i].node))
            return unknown();
        if (erase_next_ == no_index)
            erase_next_ = count_;
        if (erase_next_ != i + 1U || !erase_parent(i, parent) || !meta_matches(slots_[i].handle, owner, false, 0U))
            return unknown();
        if (disk_kind(owner.kind) == Kind::directory && (!children_empty(i) || !directory_exact(slots_[i].handle, i)))
            return unknown();
        if (!charge() || io_.mark_delete(slots_[i].handle) != Io::ok || !close_known(slots_[i].handle))
            return unknown();
        slots_[i].active = {};
        slots_[i].life = Life::deleted;
        --erase_next_;
        const bool absent = i == 0U ? parent_rollback_exact()
                                    : directory_exact(slots_[slots_[i].node.parent].handle, slots_[i].node.parent);
        return absent ? Outcome::known_ok : unknown();
    }

    [[nodiscard]] Outcome verify_absent(const Parent& p, const Owner& original_root) noexcept override {
        if (rename_succeeded_ || !same_parent(p) || count_ == 0U || erase_next_ != 0U ||
            slots_[0].original != original_root || retained_handles() != 0U || !parent_rollback_exact())
            return unknown();
        terminal_ = true;
        return Outcome::known_ok;
    }

  private:
    struct NativeSlot {
        Node node{};
        Owner original{};
        Owner active{};
        Handle handle{};
        Life life{Life::empty};
        bool wrote{};
        bool flushed{};
        bool verified{};
    };
    Transport& io_;
    Binding binding_;
    std::array<NativeSlot, max_nodes> slots_{};
    std::array<Handle, max_nodes> temporary_{};
    std::array<raw::Byte, raw::max_member> read_buffer_{};
    std::array<raw::Byte, raw::max_logical> expected_body_{};
    std::size_t expected_total_{};
    Name final_{};
    Item foreign_{};
    std::size_t count_{};
    std::size_t calls_{};
    std::size_t next_close_{};
    std::size_t erase_next_{no_index};
    std::uint64_t token_{};
    bool foreign_present_{};
    bool tree_verified_{};
    bool prepublish_{};
    bool rename_attempted_{};
    bool rename_succeeded_{};
    bool published_{};
    bool poisoned_{};
    bool terminal_{};

    [[nodiscard]] Outcome unknown() noexcept {
        poisoned_ = true;
        return Outcome::unknown;
    }
    [[nodiscard]] bool charge() noexcept {
        if (poisoned_ || terminal_ || calls_ == max_transport_calls) {
            poisoned_ = true;
            return false;
        }
        ++calls_;
        return true;
    }
    [[nodiscard]] std::uint64_t new_token() noexcept {
        ++token_;
        if (token_ == binding_.parent.lease)
            ++token_;
        return token_;  // at most 2*513 + one skipped lease
    }
    [[nodiscard]] bool same_parent(const Parent& p) const noexcept {
        const auto& b = binding_.parent;
        return !poisoned_ && !terminal_ && binding_.borrowed != 0U && valid_identity(p.identity) &&
               p.identity == b.identity && p.lease != 0U && p.lease == b.lease && p.ordinary_directory &&
               b.ordinary_directory && p.no_reparse && b.no_reparse && p.private_staging && b.private_staging;
    }
    [[nodiscard]] bool meta_valid(const Meta& m, Kind k) const noexcept {
        return valid_identity(m.identity) && m.identity.volume == binding_.parent.identity.volume &&
               m.kind == disk_kind(k) && m.disk && m.no_reparse && !m.delete_pending &&
               (m.kind != Kind::file || m.links == 1U);
    }
    [[nodiscard]] bool info(Handle h, Kind k, Meta& out) noexcept {
        return h != 0U && charge() && io_.info(h, out) == Io::ok && meta_valid(out, k);
    }
    [[nodiscard]] bool meta_matches(Handle h, const Owner& o, bool extent, std::size_t bytes) noexcept {
        Meta m{};
        return info(h, o.kind, m) && m.identity == o.identity &&
               (!extent || m.extent == static_cast<std::uint64_t>(bytes));
    }
    [[nodiscard]] bool parent_meta() noexcept {
        Meta m{};
        return info(binding_.borrowed, Kind::directory, m) && m.identity == binding_.parent.identity;
    }
    [[nodiscard]] bool valid_listing(const Listing& list) const noexcept {
        if (list.count > max_children)
            return false;
        for (std::size_t i = 0U; i < list.count; ++i) {
            const auto& e = list.items[i];
            if (!valid_name(e.name) || !valid_identity(e.identity) ||
                e.identity.volume != binding_.parent.identity.volume ||
                (e.kind != Kind::file && e.kind != Kind::directory) || !e.ordinary || !e.no_reparse ||
                e.identity == binding_.parent.identity)
                return false;
            for (std::size_t j = 0U; j < i; ++j)
                if (e.identity == list.items[j].identity || folded_equal(e.name.view(), list.items[j].name.view()))
                    return false;
        }
        return true;
    }
    [[nodiscard]] bool list_read(Handle h, Listing& out) noexcept {
        return h != 0U && charge() && io_.list(h, out) == Io::ok && valid_listing(out);
    }
    [[nodiscard]] static bool listed(const Listing& l, const Item& e) noexcept {
        return std::find(l.items.begin(), l.items.begin() + static_cast<std::ptrdiff_t>(l.count), e) !=
               l.items.begin() + static_cast<std::ptrdiff_t>(l.count);
    }
    [[nodiscard]] static bool same_listing(const Listing& a, const Listing& b) noexcept {
        if (a.count != b.count)
            return false;
        for (std::size_t i = 0U; i < a.count; ++i)
            if (!listed(b, a.items[i]))
                return false;
        return true;
    }
    [[nodiscard]] static bool append(Listing& l, const Item& e) noexcept {
        if (l.count == max_children)
            return false;
        l.items[l.count++] = e;
        return true;
    }
    [[nodiscard]] bool parent_exact(const Listing& expected) noexcept {
        Listing observed{};
        return list_read(binding_.borrowed, observed) && valid_listing(expected) && same_listing(observed, expected);
    }
    [[nodiscard]] Item root_item(const Name& name) const noexcept {
        return {name, slots_[0].original.identity, Kind::directory, true, true};
    }
    [[nodiscard]] bool parent_stage_exact() noexcept {
        auto expected = binding_.initial;
        return parent_meta() && append(expected, root_item(binding_.stage)) && parent_exact(expected);
    }
    [[nodiscard]] bool parent_final_exact() noexcept {
        auto expected = binding_.initial;
        return parent_meta() && append(expected, root_item(final_)) && parent_exact(expected);
    }
    [[nodiscard]] bool parent_rollback_exact() noexcept {
        auto expected = binding_.initial;
        return parent_meta() && (!foreign_present_ || append(expected, foreign_)) && parent_exact(expected);
    }
    [[nodiscard]] bool parent_collision_exact() noexcept {
        auto expected = binding_.initial;
        return foreign_present_ && parent_meta() && append(expected, root_item(binding_.stage)) &&
               append(expected, foreign_) && parent_exact(expected);
    }
    [[nodiscard]] bool capture_foreign_final() noexcept {
        auto expected = binding_.initial;
        Listing actual{};
        if (!parent_meta() || !append(expected, root_item(binding_.stage)) || !list_read(binding_.borrowed, actual) ||
            actual.count != expected.count + 1U)
            return false;
        for (std::size_t i = 0U; i < expected.count; ++i)
            if (!listed(actual, expected.items[i]))
                return false;
        for (std::size_t i = 0U; i < actual.count; ++i) {
            const auto& e = actual.items[i];
            if (!listed(expected, e)) {
                if (e.name != final_ || !unique_identity(e.identity))
                    return false;
                foreign_ = e;
                foreign_present_ = true;
                return true;
            }
        }
        return false;
    }
    [[nodiscard]] std::size_t active_index(const Owner& o) const noexcept {
        if (poisoned_ || terminal_ || o.token == 0U)
            return no_index;
        for (std::size_t i = 0U; i < count_; ++i)
            if (slots_[i].life == Life::held && slots_[i].handle != 0U && slots_[i].active == o)
                return i;
        return no_index;
    }
    [[nodiscard]] std::size_t original_index(const Owner& o) const noexcept {
        for (std::size_t i = 0U; i < count_; ++i)
            if (slots_[i].original == o)
                return i;
        return no_index;
    }
    [[nodiscard]] bool unique_handle(Handle h, std::size_t skip) const noexcept {
        if (h == 0U || h == binding_.borrowed)
            return false;
        for (std::size_t i = 0U; i < max_nodes; ++i)
            if ((i != skip && slots_[i].handle == h) || temporary_[i] == h)
                return false;
        return true;
    }
    [[nodiscard]] bool unique_temporary(Handle h, std::size_t skip) const noexcept {
        if (h == 0U || h == binding_.borrowed)
            return false;
        for (std::size_t i = 0U; i < max_nodes; ++i)
            if (slots_[i].handle == h || (i != skip && temporary_[i] == h))
                return false;
        return true;
    }
    [[nodiscard]] bool unique_identity(const Identity& id) const noexcept {
        if (id == binding_.parent.identity)
            return false;
        for (std::size_t i = 0U; i < count_; ++i)
            if (slots_[i].original.identity == id)
                return false;
        for (std::size_t i = 0U; i < binding_.initial.count; ++i)
            if (binding_.initial.items[i].identity == id)
                return false;
        return true;
    }
    [[nodiscard]] Outcome new_slot(Handle p, const Name& name, const Node& n, Owner& out) noexcept {
        auto& s = slots_[count_];  // preallocated before acquisition
        s.node = n;
        Meta m{};
        if (!charge() || io_.create(p, name, disk_kind(n.kind), s.handle) != Io::ok ||
            !unique_handle(s.handle, count_) || !info(s.handle, n.kind, m) || !unique_identity(m.identity) ||
            (n.kind == Kind::file && m.extent != 0U))
            return unknown();
        out = {m.identity, new_token(), n.parent, 1U, n.kind};
        s.original = out;
        s.active = out;
        s.life = Life::held;
        ++count_;
        return Outcome::known_ok;
    }
    [[nodiscard]] bool file_ready(std::size_t i) const noexcept {
        return i != no_index && slots_[i].node.kind == Kind::file && !tree_verified_ && !rename_succeeded_;
    }
    [[nodiscard]] bool read_matches(Handle h, const Owner& owner, raw::View expected) noexcept {
        if (expected.size() > read_buffer_.size() || !meta_matches(h, owner, true, expected.size()))
            return false;
        for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
            std::size_t read = 0U;
            bool eof = false;
            auto body = raw::Output(read_buffer_).first(expected.size());
            if (!charge() || io_.read_zero(h, body, read, eof) != Io::ok || read != expected.size() || !eof ||
                !std::equal(expected.begin(), expected.end(), body.begin()) ||
                !meta_matches(h, owner, true, expected.size()))
                return false;
        }
        return true;
    }
    [[nodiscard]] bool retain_expected(std::size_t i, raw::View expected) noexcept {
        const auto& node = slots_[i].node;
        if (node.offset > expected_body_.size() || expected.size() > expected_body_.size() - node.offset ||
            expected.size() > expected_body_.size() - expected_total_)
            return false;
        const auto end = node.offset + expected.size();
        if (!expected.empty()) {
            for (std::size_t j = 0U; j < count_; ++j) {
                const auto& other = slots_[j];
                if (other.verified && other.node.extent != 0U && node.offset < other.node.offset + other.node.extent &&
                    other.node.offset < end)
                    return false;
            }
        }
        std::copy(expected.begin(), expected.end(), expected_body_.begin() + static_cast<std::ptrdiff_t>(node.offset));
        expected_total_ += expected.size();
        return true;
    }
    [[nodiscard]] bool children_empty(std::size_t i) const noexcept {
        for (std::size_t j = 1U; j < count_; ++j)
            if (slots_[j].node.parent == i && slots_[j].life != Life::deleted)
                return false;
        return true;
    }
    [[nodiscard]] bool directory_exact(Handle h, std::size_t i) noexcept {
        Listing expected{};
        Listing got{};
        for (std::size_t j = 1U; j < count_; ++j) {
            const auto& s = slots_[j];
            if (s.node.parent != i || s.life == Life::deleted)
                continue;
            Name name{};
            if (!make_name(s.node.name(), name) ||
                !append(expected, {name, s.original.identity, disk_kind(s.node.kind), true, true}))
                return false;
        }
        return list_read(h, got) && valid_listing(expected) && same_listing(got, expected);
    }
    [[nodiscard]] bool plan_matches(const Plan& p, std::span<const Slot> c, bool closed) const noexcept {
        if (poisoned_ || terminal_ || p.count != count_ || c.size() != count_ || count_ == 0U)
            return false;
        std::size_t files = 0U, directories = 0U, logical = 0U;
        for (std::size_t i = 0U; i < count_; ++i) {
            const auto& s = slots_[i];
            const auto expected_life = closed && i != 0U ? Life::closed : Life::held;
            if (!same_node(p.nodes[i], s.node) || c[i].original != s.original || c[i].active != s.active ||
                c[i].life != expected_life || s.life != expected_life)
                return false;
            if (s.node.kind == Kind::file) {
                if (!s.verified || s.node.extent > raw::max_logical - logical || s.node.offset > p.logical ||
                    s.node.extent > p.logical - s.node.offset)
                    return false;
                ++files;
                logical += s.node.extent;
            } else {
                ++directories;
            }
        }
        return files == p.files && directories == p.directories && logical == p.logical && expected_total_ == logical;
    }
    [[nodiscard]] bool all_held_tree() noexcept {
        if (!parent_stage_exact())
            return false;
        for (std::size_t i = 0U; i < count_; ++i) {
            const auto& s = slots_[i];
            if (!meta_matches(s.handle, s.original, s.node.kind == Kind::file, s.node.extent) ||
                (disk_kind(s.node.kind) == Kind::directory && !directory_exact(s.handle, i)))
                return false;
        }
        return true;
    }
    [[nodiscard]] bool close_known(Handle& h) noexcept {
        if (h == 0U || !charge())
            return false;
        const auto prior = h;
        if (io_.close(h) == Io::ok && h == 0U)
            return true;
        h = prior;  // retained unknown receipt, never retry or use this value
        return false;
    }
    [[nodiscard]] bool read_recheck() noexcept {
        if (!meta_matches(slots_[0].handle, slots_[0].original, false, 0U))
            return false;
        for (std::size_t i = 1U; i < count_; ++i) {
            const auto& s = slots_[i];
            const auto parent = s.node.parent == 0U ? slots_[0].handle : temporary_[s.node.parent];
            Name name{};
            if (s.life != Life::closed || temporary_[i] != 0U || parent == 0U || !make_name(s.node.name(), name) ||
                !charge() || io_.reopen(parent, name, disk_kind(s.node.kind), false, temporary_[i]) != Io::ok ||
                !unique_temporary(temporary_[i], i))
                return false;
            if (s.node.kind == Kind::file) {
                if (!s.verified || s.node.offset > expected_body_.size() ||
                    s.node.extent > expected_body_.size() - s.node.offset ||
                    !read_matches(temporary_[i], s.original,
                                  raw::View(expected_body_).subspan(s.node.offset, s.node.extent)))
                    return false;
            } else if (!meta_matches(temporary_[i], s.original, false, 0U)) {
                return false;
            }
        }
        for (std::size_t i = 0U; i < count_; ++i) {
            const auto h = i == 0U ? slots_[0].handle : temporary_[i];
            if (disk_kind(slots_[i].node.kind) == Kind::directory && !directory_exact(h, i))
                return false;
        }
        for (std::size_t i = count_; i > 1U; --i)
            if (!close_known(temporary_[i - 1U]))
                return false;
        return true;
    }
    [[nodiscard]] bool erase_parent(std::size_t i, const Owner* p) noexcept {
        if (i == 0U)
            return p == nullptr && parent_meta();
        const auto parent = slots_[i].node.parent;
        return p != nullptr && active_index(*p) == parent && meta_matches(slots_[parent].handle, *p, false, 0U);
    }
};
}  // namespace flitzzip::clean_raw_v1_extract::native_tree

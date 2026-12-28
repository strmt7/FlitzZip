#include "flzip_raw_extract_native_tree.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace x = flitzzip::clean_raw_v1_extract;
namespace raw = x::raw;
namespace n = x::native_tree;
using Bytes = std::vector<raw::Byte>;
constexpr std::size_t missing = x::max_nodes + 3U;
constexpr std::size_t max_handles = 4096U;
constexpr std::string_view stage_name = "stage-fixed";
constexpr std::string_view final_name = "restored";
constexpr auto status_commit = x::Status::committed;

void check(bool value) {
    if (!value)
        throw std::runtime_error("native-shaped ownership contract");
}
n::Name name(std::string_view text) {
    n::Name out{};
    check(n::make_name(text, out));
    return out;
}
Bytes bytes(std::initializer_list<unsigned> in) {
    Bytes out;
    for (unsigned v : in) {
        check(v <= 255U);
        out.push_back(static_cast<raw::Byte>(v));
    }
    return out;
}
enum class Mode {
    ordinary,
    initial_final,
    initial_stage,
    unknown_root_info,
    rename_collision,
    bad_after_publish,
    unknown_root_close,
    short_write,
    duplicate_identity,
    bad_recheck,
    before_body_mutation,
    after_body_mutation,
    pre_eof,
    post_eof
};

// Independent finite object table and separate monotonic handle table.
// This is an inert test transport, not a Windows or OS implementation.
class Fake final : public n::Transport {
  private:
    struct Object {
        n::Name leaf{};
        x::Identity id{};
        std::size_t parent{missing};
        x::Kind kind{x::Kind::none};
        Bytes body;
        bool alive{};
        bool pending{};
        bool reparse{};
    };
    struct HandleRecord {
        std::size_t object{missing};
        bool live{};
        bool recheck{};
    };
    std::array<Object, x::max_nodes + 3U> objects_{};
    std::array<HandleRecord, max_handles> handles_{};
    std::size_t extent_{1U};
    std::size_t issued_{1U};
    std::size_t stage_{missing};
    std::size_t initial_{missing};
    std::size_t foreign_{missing};
    Mode mode_;
    bool renamed_{};
    bool injected_{};

    [[nodiscard]] static x::Identity identity(std::size_t i) noexcept {
        return {0x1234U, 0x5678U, static_cast<std::uint64_t>(i + 1U)};
    }
    [[nodiscard]] std::size_t object(n::Handle h) const noexcept {
        if (h == 0U || h > issued_)
            return missing;
        const auto i = static_cast<std::size_t>(h - 1U);
        return handles_[i].live && handles_[i].object < extent_ && objects_[handles_[i].object].alive
                   ? handles_[i].object
                   : missing;
    }
    [[nodiscard]] std::size_t child(std::size_t p, std::string_view leaf, bool fold = false) const noexcept {
        for (std::size_t i = 1U; i < extent_; ++i)
            if (objects_[i].alive && objects_[i].parent == p &&
                (fold ? n::folded_equal(objects_[i].leaf.view(), leaf) : objects_[i].leaf.view() == leaf))
                return i;
        return missing;
    }
    [[nodiscard]] std::size_t new_object(std::size_t p, const n::Name& leaf, x::Kind k) noexcept {
        if (extent_ == objects_.size() || p >= extent_ || !objects_[p].alive ||
            objects_[p].kind != x::Kind::directory || child(p, leaf.view(), true) != missing)
            return missing;
        const auto i = extent_++;
        auto& o = objects_[i];
        o.leaf = leaf;
        o.id = identity(i);
        o.parent = p;
        o.kind = k;
        o.alive = true;
        return i;
    }
    [[nodiscard]] n::Handle open_handle(std::size_t i, bool recheck = false) noexcept {
        if (issued_ == handles_.size() || i >= extent_ || !objects_[i].alive)
            return 0U;
        handles_[issued_] = {i, true, recheck};
        ++issued_;
        return static_cast<n::Handle>(issued_);
    }
    [[nodiscard]] bool has_children(std::size_t i) const noexcept {
        for (std::size_t j = 1U; j < extent_; ++j)
            if (objects_[j].alive && objects_[j].parent == i)
                return true;
        return false;
    }
    [[nodiscard]] bool under(std::size_t child_index, std::size_t parent_index) const noexcept {
        for (std::size_t steps = 0U; child_index != missing && steps <= extent_; ++steps) {
            if (child_index == parent_index)
                return true;
            child_index = objects_[child_index].parent;
        }
        return false;
    }
    [[nodiscard]] bool open_below(std::size_t i) const noexcept {
        for (const auto& h : handles_)
            if (h.live && h.object != i && under(h.object, i))
                return true;
        return false;
    }
    [[nodiscard]] bool other_handle(std::size_t i, n::Handle h) const noexcept {
        for (std::size_t k = 0U; k < issued_; ++k)
            if (handles_[k].live && handles_[k].object == i && static_cast<n::Handle>(k + 1U) != h)
                return true;
        return false;
    }
    [[nodiscard]] n::Item item(std::size_t i) const noexcept {
        const auto& o = objects_[i];
        return {o.leaf, o.id, o.kind, true, !o.reparse};
    }

  public:
    std::size_t calls{};
    std::size_t creates{};
    std::size_t reopens{};
    std::size_t writes{};
    std::size_t reads{};
    std::size_t renames{};
    std::size_t deletes{};
    std::size_t known_closes{};

    explicit Fake(Mode mode) : mode_(mode) {
        objects_[0].id = identity(0U);
        objects_[0].kind = x::Kind::directory;
        objects_[0].alive = true;
        handles_[0] = {0U, true, false};
        if (mode == Mode::initial_final || mode == Mode::initial_stage) {
            initial_ = new_object(0U, name(mode == Mode::initial_final ? final_name : stage_name), x::Kind::file);
            check(initial_ != missing);
            objects_[initial_].body = bytes({0x5aU, 0xa5U});
        }
    }
    [[nodiscard]] n::Binding binding() const {
        n::Binding b{};
        b.parent = {objects_[0].id, 1U, true, true, true};
        b.borrowed = 1U;
        b.stage = name(stage_name);
        if (initial_ != missing) {
            b.initial.items[0] = item(initial_);
            b.initial.count = 1U;
        }
        return b;
    }
    [[nodiscard]] bool stage_present() const noexcept {
        return child(0U, stage_name) != missing;
    }
    [[nodiscard]] bool final_present() const noexcept {
        return child(0U, final_name) != missing;
    }
    [[nodiscard]] bool renamed() const noexcept {
        return renamed_;
    }
    [[nodiscard]] std::size_t active_handles() const noexcept {
        std::size_t count = 0U;
        for (const auto& h : handles_)
            count += h.live ? 1U : 0U;
        return count;
    }
    [[nodiscard]] bool initial_intact() const {
        return initial_ != missing && objects_[initial_].alive && !objects_[initial_].pending &&
               objects_[initial_].id == identity(initial_) && objects_[initial_].body == bytes({0x5aU, 0xa5U});
    }
    [[nodiscard]] bool foreign_intact() const {
        return foreign_ != missing && objects_[foreign_].alive && !objects_[foreign_].pending &&
               objects_[foreign_].id == identity(foreign_) && objects_[foreign_].leaf.view() == final_name &&
               objects_[foreign_].body == bytes({0xf0U, 0x0dU});
    }
    [[nodiscard]] std::size_t live_owned() const noexcept {
        std::size_t count = 0U;
        if (stage_ == missing)
            return count;
        for (std::size_t i = 1U; i < extent_; ++i)
            count += objects_[i].alive && under(i, stage_) ? 1U : 0U;
        return count;
    }
    [[nodiscard]] bool exact_final_member(std::string_view path, raw::View expected) const noexcept {
        auto i = child(0U, final_name);
        if (i != stage_ || i == missing || !objects_[i].alive)
            return false;
        while (!path.empty()) {
            const auto slash = path.find('/');
            const auto leaf = path.substr(0U, slash);
            i = child(i, leaf);
            if (i == missing)
                return false;
            if (slash == std::string_view::npos)
                return objects_[i].kind == x::Kind::file && !objects_[i].reparse &&
                       objects_[i].body.size() == expected.size() &&
                       std::equal(expected.begin(), expected.end(), objects_[i].body.begin());
            if (objects_[i].kind != x::Kind::directory || objects_[i].reparse)
                return false;
            path.remove_prefix(slash + 1U);
        }
        return false;
    }
    [[nodiscard]] bool stop_requested() noexcept override {
        return false;
    }
    [[nodiscard]] n::Io info(n::Handle h, n::Meta& m) noexcept override {
        ++calls;
        const auto i = object(h);
        if (i == missing || (mode_ == Mode::unknown_root_info && i == stage_))
            return n::Io::unknown;
        const auto& o = objects_[i];
        m = {o.id, o.kind, static_cast<std::uint64_t>(o.body.size()), 1U, true, !o.reparse, o.pending};
        if (mode_ == Mode::bad_after_publish && renamed_ && i == stage_)
            ++m.identity.low;
        return n::Io::ok;
    }
    [[nodiscard]] n::Io list(n::Handle h, n::Listing& l) noexcept override {
        ++calls;
        const auto p = object(h);
        if (p == missing || objects_[p].kind != x::Kind::directory)
            return n::Io::unknown;
        l = {};
        for (std::size_t i = 1U; i < extent_; ++i) {
            if (!objects_[i].alive || objects_[i].parent != p)
                continue;
            if (l.count == l.items.size())
                return n::Io::unknown;
            l.items[l.count++] = item(i);
        }
        return n::Io::ok;
    }
    [[nodiscard]] n::Io create(n::Handle p, const n::Name& leaf, x::Kind k, n::Handle& out) noexcept override {
        ++calls;
        ++creates;
        const auto i = new_object(object(p), leaf, k);
        if (i == missing || out != 0U)
            return n::Io::unknown;
        if (p == 1U)
            stage_ = i;
        if (mode_ == Mode::duplicate_identity && creates == 2U)
            objects_[i].id = objects_[stage_].id;
        out = open_handle(i);
        return out != 0U ? n::Io::ok : n::Io::unknown;
    }
    [[nodiscard]] n::Io reopen(n::Handle p, const n::Name& leaf, x::Kind k, bool erase,
                               n::Handle& out) noexcept override {
        ++calls;
        ++reopens;
        const auto parent = object(p);
        if (parent == missing || out != 0U)
            return n::Io::unknown;
        const auto i = child(parent, leaf.view());
        if (i == missing || objects_[i].kind != k)
            return n::Io::unknown;
        out = open_handle(i, !erase);
        if (mode_ == Mode::bad_recheck && !erase && !injected_) {
            objects_[i].reparse = true;
            injected_ = true;
        }
        if (mode_ == Mode::before_body_mutation && !erase && !renamed_ && !injected_ &&
            objects_[i].kind == x::Kind::file && !objects_[i].body.empty()) {
            objects_[i].body[0] ^= raw::Byte{1U};
            injected_ = true;
        }
        return out != 0U ? n::Io::ok : n::Io::unknown;
    }
    [[nodiscard]] n::Io write(n::Handle h, raw::View data, std::size_t& count) noexcept override {
        ++calls;
        ++writes;
        const auto i = object(h);
        if (i == missing || objects_[i].kind != x::Kind::file || data.empty())
            return n::Io::unknown;
        count = mode_ == Mode::short_write && writes == 1U ? data.size() - 1U : data.size();
        try {
            objects_[i].body.assign(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(count));
        } catch (...) {
            return n::Io::unknown;
        }
        return n::Io::ok;
    }
    [[nodiscard]] n::Io flush(n::Handle h) noexcept override {
        ++calls;
        return object(h) != missing ? n::Io::ok : n::Io::unknown;
    }
    [[nodiscard]] n::Io read_zero(n::Handle h, raw::Output out, std::size_t& count, bool& eof) noexcept override {
        ++calls;
        ++reads;
        const auto i = object(h);
        if (i == missing || objects_[i].kind != x::Kind::file || objects_[i].body.size() != out.size())
            return n::Io::unknown;
        std::copy(objects_[i].body.begin(), objects_[i].body.end(), out.begin());
        count = out.size();
        eof = true;
        const auto& record = handles_[static_cast<std::size_t>(h - 1U)];
        if (record.recheck && !injected_ &&
            ((mode_ == Mode::pre_eof && !renamed_) || (mode_ == Mode::post_eof && renamed_))) {
            eof = false;
            injected_ = true;
        }
        return n::Io::ok;
    }
    [[nodiscard]] n::Io rename(n::Handle h, n::Handle p, const n::Name& leaf) noexcept override {
        ++calls;
        ++renames;
        const auto i = object(h);
        if (i != stage_ || i == missing || object(p) != 0U || open_below(i) || leaf.view() != final_name || renamed_)
            return n::Io::unknown;
        if (mode_ == Mode::rename_collision) {
            foreign_ = new_object(0U, leaf, x::Kind::file);
            if (foreign_ == missing)
                return n::Io::unknown;
            try {
                objects_[foreign_].body = bytes({0xf0U, 0x0dU});
            } catch (...) {
                return n::Io::unknown;
            }
            return n::Io::no_effect;
        }
        if (child(0U, leaf.view(), true) != missing)
            return n::Io::unknown;
        objects_[i].leaf = leaf;
        renamed_ = true;
        if (mode_ == Mode::after_body_mutation) {
            for (std::size_t j = 1U; j < extent_; ++j) {
                if (objects_[j].alive && objects_[j].kind == x::Kind::file && under(j, i) &&
                    !objects_[j].body.empty()) {
                    objects_[j].body[0] ^= raw::Byte{1U};
                    injected_ = true;
                    break;
                }
            }
        }
        return n::Io::ok;
    }
    [[nodiscard]] n::Io mark_delete(n::Handle h) noexcept override {
        ++calls;
        ++deletes;
        const auto i = object(h);
        if (i == missing || i == 0U || has_children(i) || other_handle(i, h) || objects_[i].pending || i == initial_ ||
            i == foreign_ || renamed_)
            return n::Io::unknown;
        objects_[i].pending = true;
        return n::Io::ok;
    }
    [[nodiscard]] n::Io close(n::Handle& h) noexcept override {
        ++calls;
        const auto i = object(h);
        if (i == missing || h == 1U || (mode_ == Mode::unknown_root_close && renamed_ && i == stage_))
            return n::Io::unknown;
        if (objects_[i].pending) {
            if (other_handle(i, h) || has_children(i))
                return n::Io::unknown;
            objects_[i].alive = false;
        }
        handles_[static_cast<std::size_t>(h - 1U)].live = false;
        h = 0U;
        ++known_closes;
        return n::Io::ok;
    }
};

struct Source {
    std::string path;
    Bytes data;
};
using Sources = std::vector<Source>;
Sources singleton() {
    return {{"fixture.bin", bytes({0x10U, 0x20U, 0x30U, 0x40U, 0x50U})}};
}
Sources nested() {
    return {{"a/x.bin", bytes({1U, 2U, 3U})}, {"a/y.bin", {}}, {"z.bin", bytes({4U, 5U, 6U, 7U})}};
}
Sources maximum() {
    Sources out;
    for (unsigned i = 0U; i < 64U; ++i) {
        std::string path = "a";
        path += static_cast<char>('0' + i / 10U);
        path += static_cast<char>('0' + i % 10U);
        path += "/b/c/d/e/f/g/h.bin";
        out.push_back({std::move(path), bytes({i})});
    }
    return out;
}

struct Prepared {
    Bytes archive;
    std::vector<x::ExpectedMember> expected;
};
Prepared prepare(const Sources& sources) {
    std::vector<raw::InputMember> in;
    Prepared result;
    for (const auto& s : sources) {
        in.push_back({s.path, s.data});
        result.expected.push_back({s.path, s.data.size()});
    }
    const auto packed = raw::pack(in);
    check(packed.status == raw::Status::ok && raw::verify_all(packed.archive) == raw::Status::ok);
    result.archive = packed.archive;
    return result;
}
struct Report {
    std::size_t calls{};
    std::size_t controller{};
};
Report exercise(Mode mode, const Sources& sources, x::Status expected, std::size_t nodes) {
    const auto p = prepare(sources);
    auto fake = std::make_unique<Fake>(mode);
    const auto binding = fake->binding();
    auto backend = std::make_unique<n::OwnedBackend>(*fake, binding);
    auto state = std::make_unique<x::State>();
    check(x::extract(*backend, *state, p.archive, p.expected, binding.parent, final_name) == expected &&
          state->status() == expected && backend->transport_calls() == fake->calls &&
          backend->transport_calls() < n::max_transport_calls && state->calls() <= x::max_backend_calls &&
          backend->rename_succeeded() == fake->renamed());
    const auto calls = fake->calls;
    check(x::extract(*backend, *state, p.archive, p.expected, binding.parent, final_name) == expected &&
          fake->calls == calls);
    if (expected == status_commit) {
        check(state->published() && backend->published() && !backend->poisoned() && fake->renamed() &&
              fake->final_present() && !fake->stage_present() && backend->retained_handles() == 0U &&
              fake->active_handles() == 1U && state->created() == nodes && fake->live_owned() == nodes &&
              fake->renames == 1U && fake->deletes == 0U && fake->reads == sources.size() * 6U &&
              fake->reopens == (nodes - 1U) * 2U);
        for (const auto& s : sources)
            check(fake->exact_final_member(s.path, s.data));
    } else if (expected == x::Status::known_refused) {
        check(!backend->poisoned() && !state->published() && fake->initial_intact() && fake->creates == 0U &&
              fake->writes == 0U && fake->renames == 0U && fake->deletes == 0U && backend->retained_handles() == 0U &&
              fake->active_handles() == 1U);
    } else if (expected == x::Status::known_abort) {
        check(!state->published() && !backend->published() && !backend->poisoned() && !fake->stage_present() &&
              fake->live_owned() == 0U && backend->retained_handles() == 0U && fake->active_handles() == 1U &&
              fake->deletes == nodes && state->created() == nodes);
        if (mode == Mode::rename_collision)
            check(fake->renames == 1U && fake->foreign_intact() && fake->final_present() && fake->reopens == 3U &&
                  fake->reads == 6U);
        else
            check(fake->renames == 0U && !fake->final_present() && fake->writes == 1U);
    } else {
        check(backend->poisoned() && fake->deletes == 0U && backend->retained_handles() > 0U &&
              fake->active_handles() == backend->retained_handles() + 1U);
        if (mode == Mode::unknown_root_info)
            check(state->created() == 0U && fake->creates == 1U && fake->known_closes == 0U && fake->renames == 0U);
        else if (mode == Mode::duplicate_identity)
            check(state->created() == 1U && fake->creates == 2U && fake->known_closes == 0U && fake->renames == 0U);
        else if (mode == Mode::bad_recheck || mode == Mode::before_body_mutation || mode == Mode::pre_eof)
            check(state->created() == nodes && fake->reopens == 1U && fake->known_closes == 1U && fake->renames == 0U &&
                  fake->stage_present() && fake->reads == (mode == Mode::bad_recheck ? 2U : 3U));
        else {
            check(fake->renames == 1U && fake->renamed() && !fake->stage_present() && fake->final_present() &&
                  state->published() == (mode == Mode::unknown_root_close) &&
                  backend->published() == (mode == Mode::unknown_root_close));
            if (mode == Mode::after_body_mutation || mode == Mode::post_eof)
                check(fake->reads == 5U && fake->reopens == 2U && fake->known_closes == 2U &&
                      backend->retained_handles() == 2U);
            else if (mode == Mode::bad_after_publish)
                check(fake->reads == 4U && fake->reopens == 1U && backend->retained_handles() == 1U);
            else
                check(fake->reads == 6U && fake->reopens == 2U && backend->retained_handles() == 1U);
        }
    }
    return {calls, state->calls()};
}
}  // namespace

int main() {
    try {
        const auto one = singleton();
        const auto two = nested();
        (void)exercise(Mode::ordinary, one, status_commit, 2U);
        (void)exercise(Mode::ordinary, two, status_commit, 5U);
        (void)exercise(Mode::initial_final, one, x::Status::known_refused, 0U);
        (void)exercise(Mode::initial_stage, one, x::Status::known_refused, 0U);
        (void)exercise(Mode::unknown_root_info, one, x::Status::unknown, 0U);
        (void)exercise(Mode::rename_collision, one, x::Status::known_abort, 2U);
        (void)exercise(Mode::bad_after_publish, one, x::Status::publication_unknown, 2U);
        (void)exercise(Mode::unknown_root_close, one, x::Status::published_close_unknown, 2U);
        (void)exercise(Mode::short_write, one, x::Status::known_abort, 2U);
        (void)exercise(Mode::duplicate_identity, one, x::Status::unknown, 1U);
        (void)exercise(Mode::bad_recheck, one, x::Status::unknown, 2U);
        (void)exercise(Mode::before_body_mutation, one, x::Status::unknown, 2U);
        (void)exercise(Mode::after_body_mutation, one, x::Status::publication_unknown, 2U);
        (void)exercise(Mode::pre_eof, one, x::Status::unknown, 2U);
        (void)exercise(Mode::post_eof, one, x::Status::publication_unknown, 2U);
        const auto max = exercise(Mode::ordinary, maximum(), status_commit, 513U);
        check(max.controller == 1221U && max.calls == 8730U);
        std::cout << "ZIP_CLEAN_RAW_NATIVE_SHAPED_BACKEND PASS cases=16 committed=3 refused=2 abort=2 unknown=5 "
                     "publication_unknown=3 published_close_unknown=1 max_nodes=513 max_controller=1221 "
                     "max_transport=8730 exact_body_arena=1048576 rename_scope=1 direct_native=0\n";
    } catch (...) {
        std::cerr << "ZIP_CLEAN_RAW_NATIVE_SHAPED_BACKEND HOLD\n";
        return 78;
    }
    return 0;
}

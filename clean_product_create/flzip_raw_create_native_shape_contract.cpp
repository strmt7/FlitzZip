#include "flzip_raw_create_native_shape.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace c = flitzzip::clean_raw_v1_create;
namespace n = c::native_shape;
namespace raw = c::raw;
using c::Outcome;
using c::Status;
using n::Kind;

void require(bool ok, const char* reason) {
    if (!ok) {
        std::cerr << reason << '\n';
        std::exit(1);
    }
}
enum class Op { observe, probe, open, create, read, write, flush, rename, erase, close };
enum class Fault {
    none,
    unknown,
    refused,
    alias,
    bad_identity,
    reparse,
    hardlink,
    wrong_name,
    short_read,
    overcount,
    wrong_eof,
    changed_bytes,
    partial_write,
    foreign_rename,
    contradictory_rename,
    changed_published
};
struct Trace {
    Op op{};
    std::size_t node{};
    std::size_t offset{};
    std::size_t amount{};
};
struct Node {
    std::size_t parent{};
    std::string name;
    c::Identity id{};
    Kind kind{Kind::directory};
    std::vector<raw::Byte> body;
    bool live{};
};
struct RawOwner {
    n::Handle token{};
    std::size_t node{};
    bool live{};
};
struct Spec {
    std::string name;
    std::vector<raw::Byte> bytes;
};
using Specs = std::vector<Spec>;

Specs make_specs(std::vector<std::pair<std::string, std::size_t>> input) {
    Specs out;
    out.reserve(input.size());
    for (std::size_t i = 0U; i < input.size(); ++i) {
        Spec s{std::move(input[i].first), std::vector<raw::Byte>(input[i].second)};
        for (std::size_t j = 0U; j < s.bytes.size(); ++j)
            s.bytes[j] = static_cast<raw::Byte>((i * 43U + j * 29U + (j >> 5U)) & 255U);
        out.push_back(std::move(s));
    }
    return out;
}
Specs singleton() {
    return {{"fixture.bin", {raw::Byte{0}, raw::Byte{1}, raw::Byte{2}, raw::Byte{3}, raw::Byte{255}}}};
}
Specs pair_specs() {
    return make_specs({{"shared/b.bin", 13U}, {"shared/a.bin", 7U}});
}
Specs maximum_specs() {
    std::vector<std::pair<std::string, std::size_t>> input;
    input.reserve(raw::max_members);
    for (std::size_t i = 0U; i < raw::max_members; ++i) {
        std::string path;
        for (std::size_t j = 0U; j < 7U; ++j) {
            path += "d" + std::to_string(i) + "x" + std::to_string(j) + "/";
        }
        path += "file.bin";
        input.emplace_back(std::move(path), 16384U);
    }
    return make_specs(std::move(input));
}

class Fake final : public n::Transport {
  public:
    static constexpr std::string_view temp = "Stage.tmp";
    static constexpr std::string_view final_name = "Archive.flzip";
    Fake(const Specs& specs, bool same_root = false, bool diff_volume = false) {
        nodes_.reserve(n::prefix_cap + raw::max_members + 4U);
        prefix_names_.reserve(n::prefix_cap);
        dir_ids_.reserve(n::prefix_cap);
        file_ids_.reserve(raw::max_members);
        files_.reserve(raw::max_members);
        dirs_.reserve(n::prefix_cap);
        nodes_.push_back({0U, "", {11U, 0U, 1U}, Kind::directory, {}, true});
        nodes_.push_back({1U, "", {diff_volume ? 22U : 11U, 0U, 2U}, Kind::directory, {}, !same_root});
        destination_ = same_root ? 0U : 1U;
        owners_[0] = {1U, 0U, true};
        if (!same_root)
            owners_[1] = {2U, 1U, true};
        source_ = {nodes_[0].id, 1U, true, true, same_root};
        dest_ = {nodes_[destination_].id, same_root ? 1U : 2U, true, true, true};
        for (const auto& spec : specs) {
            std::size_t parent = 0U;
            std::size_t at = 0U;
            const auto view = std::string_view(spec.name);
            for (auto slash = view.find('/', at); slash != std::string_view::npos; slash = view.find('/', at)) {
                const auto leaf = view.substr(at, slash - at);
                auto found = find_child(parent, leaf);
                if (found == none) {
                    const auto id = next_id(11U);
                    found = nodes_.size();
                    nodes_.push_back({parent, std::string(leaf), id, Kind::directory, {}, true});
                    prefix_names_.emplace_back(view.substr(0U, slash));
                    dir_ids_.push_back(id);
                }
                parent = found;
                at = slash + 1U;
            }
            const auto id = next_id(11U);
            nodes_.push_back({parent, std::string(view.substr(at)), id, Kind::regular, spec.bytes, true});
            file_ids_.push_back(id);
        }
        for (std::size_t i = 0U; i < specs.size(); ++i)
            files_.push_back({specs[i].name, specs[i].bytes.size(), file_ids_[i]});
        for (std::size_t i = 0U; i < prefix_names_.size(); ++i)
            dirs_.push_back({prefix_names_[i], dir_ids_[i]});
        source_nodes_end_ = nodes_.size();
        stage_node_ = nodes_.size();
        nodes_.push_back({destination_, std::string(temp), next_id(dest_.identity.volume), Kind::regular, {}, false});
        nodes_.back().name.reserve(raw::max_segment);
        nodes_.back().body.reserve(raw::max_complete);
        foreign_node_ = nodes_.size();
        nodes_.push_back({destination_,
                          std::string(final_name),
                          next_id(dest_.identity.volume),
                          Kind::regular,
                          {raw::Byte{77}, raw::Byte{88}},
                          false});
        foreign_name_.assign(final_name);
    }
    [[nodiscard]] const c::Parent& source() const noexcept {
        return source_;
    }
    [[nodiscard]] const c::Parent& destination() const noexcept {
        return dest_;
    }
    [[nodiscard]] const std::vector<c::ExpectedSource>& files() const noexcept {
        return files_;
    }
    [[nodiscard]] const std::vector<n::ExpectedPrefix>& dirs() const noexcept {
        return dirs_;
    }
    [[nodiscard]] std::size_t calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t polls() const noexcept {
        return polls_;
    }
    [[nodiscard]] std::size_t after_unknown() const noexcept {
        return after_unknown_;
    }
    [[nodiscard]] bool marked() const noexcept {
        return delete_marked_;
    }
    [[nodiscard]] std::size_t postmark_other() const noexcept {
        return postmark_other_;
    }
    [[nodiscard]] std::span<const Trace> trace() const noexcept {
        return std::span(trace_).first(calls_);
    }
    [[nodiscard]] std::size_t stage_index() const noexcept {
        return stage_node_;
    }
    [[nodiscard]] bool final_ours() const noexcept {
        return nodes_[stage_node_].live && nodes_[stage_node_].name == final_name;
    }
    [[nodiscard]] bool staging_live() const noexcept {
        return nodes_[stage_node_].live && nodes_[stage_node_].name == temp;
    }
    [[nodiscard]] bool foreign_live() const noexcept {
        return nodes_[foreign_node_].live;
    }
    [[nodiscard]] bool foreign_unchanged() const noexcept {
        return !foreign_live() ||
               (nodes_[foreign_node_].id.volume == dest_.identity.volume && nodes_[foreign_node_].body.size() == 2U &&
                nodes_[foreign_node_].body[0] == raw::Byte{77} && nodes_[foreign_node_].body[1] == raw::Byte{88} &&
                nodes_[foreign_node_].name == foreign_name_);
    }
    [[nodiscard]] raw::View saved() const noexcept {
        return nodes_[stage_node_].body;
    }
    [[nodiscard]] std::size_t live_owners() const noexcept {
        std::size_t k = 0U;
        for (std::size_t i = 2U; i < owners_.size(); ++i)
            if (owners_[i].live)
                ++k;
        return k;
    }
    [[nodiscard]] bool source_unchanged(const Specs& specs) const noexcept {
        std::size_t i = 0U;
        for (std::size_t k = 2U; k < source_nodes_end_; ++k)
            if (nodes_[k].kind == Kind::regular) {
                if (i >= specs.size() || nodes_[k].body != specs[i].bytes || !nodes_[k].live)
                    return false;
                ++i;
            }
        return i == specs.size();
    }
    void fault(std::size_t at, Fault f) noexcept {
        cut_ = at;
        fault_ = f;
    }
    void second_fault(std::size_t at, Fault f) noexcept {
        second_cut_ = at;
        second_fault_ = f;
    }
    void stop_at(std::size_t at) noexcept {
        stop_ = at;
    }
    void mutate_after_close() noexcept {
        mutate_after_close_ = true;
    }
    void existing_final() noexcept {
        nodes_[foreign_node_].live = true;
    }
    void existing_staging() noexcept {
        nodes_[foreign_node_].name.assign(temp);
        foreign_name_.assign(temp);
        nodes_[foreign_node_].live = true;
    }
    [[nodiscard]] bool stop_requested() noexcept override {
        if (delete_marked_) {
            ++postmark_other_;
            return true;
        }
        ++polls_;
        return stop_ != 0U && polls_ == stop_;
    }
    [[nodiscard]] n::Observed observe(n::Handle h) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::observe, i);
        if (f == Fault::unknown)
            return {};
        if (f == Fault::refused || i == none)
            return {Outcome::known_refused, {}};
        auto e = metadata(i);
        if (f == Fault::bad_identity)
            ++e.id.low;
        if (f == Fault::reparse)
            e.no_reparse = false;
        if (f == Fault::hardlink)
            e.links = 2U;
        return {Outcome::known_ok, e};
    }
    [[nodiscard]] n::Named probe(n::Handle h, std::string_view leaf) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::probe, i);
        if (f == Fault::unknown)
            return {};
        if (f == Fault::refused || i == none)
            return {Outcome::known_refused, false, {}};
        const auto target = f == Fault::wrong_name ? none : find_child(i, leaf);
        if (target == none)
            return {Outcome::known_ok, false, {}};
        return {Outcome::known_ok, true, metadata(target)};
    }
    [[nodiscard]] Outcome open(n::Handle h, std::string_view leaf, Kind kind, n::Handle& out) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::open, i);
        if (f == Fault::unknown)
            return Outcome::unknown;
        if (f == Fault::refused || i == none || out != 0U)
            return Outcome::known_refused;
        if (f == Fault::alias) {
            out = h;
            return Outcome::known_ok;
        }
        const auto child = find_child(i, leaf);
        if (child == none || nodes_[child].kind != kind)
            return Outcome::known_refused;
        return acquire(child, out);
    }
    [[nodiscard]] Outcome create_new(n::Handle h, std::string_view leaf, n::Handle& out) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::create, i);
        if (f == Fault::unknown)
            return Outcome::unknown;
        if (f == Fault::refused || i != destination_ || leaf != temp || out != 0U || find_child(i, leaf) != none)
            return Outcome::known_refused;
        if (f == Fault::alias) {
            out = h;
            return Outcome::known_ok;
        }
        auto& node = nodes_[stage_node_];
        if (node.live || !node.body.empty())
            return Outcome::known_refused;
        node.live = true;
        return acquire(stage_node_, out);
    }
    [[nodiscard]] n::Count read_at(n::Handle h, std::size_t at, raw::Output out) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::read, i, at, out.size());
        if (f == Fault::unknown)
            return {};
        if (f == Fault::refused || i == none || nodes_[i].kind != Kind::regular)
            return {Outcome::known_refused, 0U};
        auto& body = nodes_[i].body;
        if (f == Fault::overcount)
            return {Outcome::known_ok, out.size() + 1U};
        if (f == Fault::wrong_eof && at == body.size() && !out.empty()) {
            out[0] = raw::Byte{9};
            return {Outcome::known_ok, 1U};
        }
        if (at > body.size())
            return {Outcome::known_refused, 0U};
        if (f == Fault::changed_bytes && !body.empty())
            body[0] ^= raw::Byte{1};
        auto amount = std::min(out.size(), body.size() - at);
        if (f == Fault::short_read && amount != 0U)
            --amount;
        std::copy_n(body.begin() + static_cast<std::ptrdiff_t>(at), amount, out.begin());
        return {Outcome::known_ok, amount};
    }
    [[nodiscard]] n::Count write_once(n::Handle h, raw::View bytes) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::write, i, 0U, bytes.size());
        if (f == Fault::unknown)
            return {};
        if (f == Fault::refused || i != stage_node_ || !nodes_[i].body.empty())
            return {Outcome::known_refused, 0U};
        const auto amount = f == Fault::partial_write ? bytes.size() - 1U : bytes.size();
        nodes_[i].body.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(amount));
        return {f == Fault::partial_write ? Outcome::known_refused : Outcome::known_ok, amount};
    }
    [[nodiscard]] Outcome flush(n::Handle h) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::flush, i);
        if (f == Fault::unknown)
            return Outcome::unknown;
        return f == Fault::refused || i != stage_node_ ? Outcome::known_refused : Outcome::known_ok;
    }
    [[nodiscard]] Outcome rename_no_replace(n::Handle parent, n::Handle h, std::string_view from,
                                            std::string_view to) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::rename, i);
        if (f == Fault::unknown)
            return Outcome::unknown;
        if (f == Fault::foreign_rename)
            nodes_[foreign_node_].live = true;
        if (f == Fault::refused || lookup(parent) != destination_ || i != stage_node_ || from != temp ||
            to != final_name || !nodes_[i].live || nodes_[i].name != from || find_child(destination_, to) != none)
            return Outcome::known_refused;
        nodes_[i].name.assign(to);
        if (f == Fault::changed_published && !nodes_[i].body.empty())
            nodes_[i].body[0] ^= raw::Byte{1};
        return f == Fault::contradictory_rename ? Outcome::known_refused : Outcome::known_ok;
    }
    [[nodiscard]] Outcome erase(n::Handle parent, n::Handle h, std::string_view leaf) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::erase, i);
        if (f == Fault::unknown)
            return Outcome::unknown;
        if (f == Fault::refused || lookup(parent) != destination_ || i != stage_node_ || leaf != temp ||
            !nodes_[i].live || nodes_[i].name != leaf)
            return Outcome::known_refused;
        delete_marked_ = true;
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome close(n::Handle h) noexcept override {
        const auto i = lookup(h);
        const auto f = tick(Op::close, i);
        if (f == Fault::unknown)
            return Outcome::unknown;
        if (f == Fault::refused || i == none || h == source_.lease || h == dest_.lease)
            return Outcome::known_refused;
        for (auto& owner : owners_)
            if (owner.live && owner.token == h) {
                owner.live = false;
                if (delete_marked_ && i == stage_node_) {
                    nodes_[i].live = false;
                    delete_marked_ = false;
                }
                if (mutate_after_close_ && i < source_nodes_end_ && nodes_[i].kind == Kind::regular &&
                    !nodes_[i].body.empty()) {
                    nodes_[i].body[0] ^= raw::Byte{1};
                    mutate_after_close_ = false;
                }
                return Outcome::known_ok;
            }
        return Outcome::known_refused;
    }

  private:
    static constexpr std::size_t none = static_cast<std::size_t>(-1);
    std::vector<Node> nodes_;
    std::vector<std::string> prefix_names_;
    std::vector<c::Identity> dir_ids_, file_ids_;
    std::vector<c::ExpectedSource> files_;
    std::vector<n::ExpectedPrefix> dirs_;
    std::array<RawOwner, n::owner_slot_cap + 2U> owners_{};
    std::array<Trace, n::transport_cap> trace_{};
    c::Parent source_{}, dest_{};
    std::size_t destination_{}, source_nodes_end_{}, stage_node_{}, foreign_node_{};
    std::string foreign_name_;
    std::uint64_t next_id_{10U}, next_handle_{1000U};
    std::size_t calls_{}, polls_{}, after_unknown_{}, cut_{}, second_cut_{}, stop_{};
    Fault fault_{Fault::none}, second_fault_{Fault::none};
    bool unknown_seen_{}, mutate_after_close_{}, delete_marked_{};
    std::size_t postmark_other_{};
    [[nodiscard]] c::Identity next_id(std::uint64_t v) noexcept {
        return {v, 0U, next_id_++};
    }
    [[nodiscard]] std::size_t find_child(std::size_t p, std::string_view leaf) const noexcept {
        for (std::size_t i = 2U; i < nodes_.size(); ++i)
            if (nodes_[i].parent == p && nodes_[i].name == leaf && nodes_[i].live)
                return i;
        return none;
    }
    [[nodiscard]] std::size_t lookup(n::Handle h) const noexcept {
        for (const auto& owner : owners_)
            if (owner.live && owner.token == h)
                return owner.node;
        return none;
    }
    [[nodiscard]] n::Evidence metadata(std::size_t i) const noexcept {
        const auto& node = nodes_[i];
        return {node.id, node.kind, node.body.size(), 1U, true, true, true};
    }
    [[nodiscard]] Fault tick(Op op, std::size_t i, std::size_t at = 0U, std::size_t amount = 0U) noexcept {
        if (unknown_seen_)
            ++after_unknown_;
        if (calls_ >= trace_.size()) {
            unknown_seen_ = true;
            return Fault::unknown;
        }
        trace_[calls_++] = {op, i, at, amount};
        if (delete_marked_ && (op != Op::close || i != stage_node_)) {
            ++postmark_other_;
            unknown_seen_ = true;
            return Fault::unknown;
        }
        const auto f = calls_ == cut_ ? fault_ : (calls_ == second_cut_ ? second_fault_ : Fault::none);
        if (f == Fault::unknown)
            unknown_seen_ = true;
        return f;
    }
    [[nodiscard]] Outcome acquire(std::size_t i, n::Handle& out) noexcept {
        for (std::size_t k = 2U; k < owners_.size(); ++k)
            if (!owners_[k].live) {
                owners_[k] = {next_handle_++, i, true};
                out = owners_[k].token;
                return Outcome::known_ok;
            }
        return Outcome::unknown;
    }
};

struct Run {
    std::unique_ptr<n::Plan> plan;
    std::unique_ptr<n::Backend> backend;
    std::unique_ptr<c::State> state;
    Status result{};
};
Run invoke(Fake& f) {
    Run r;
    r.plan = std::make_unique<n::Plan>();
    require(r.plan->admit(f.files(), f.dirs(), f.source(), f.destination(), Fake::temp, Fake::final_name),
            "plan ready");
    r.backend = std::make_unique<n::Backend>(f, *r.plan);
    r.state = std::make_unique<c::State>();
    r.result = c::create(*r.backend, *r.state, f.files(), f.source(), f.destination(), Fake::final_name);
    require(r.backend->calls() == f.calls(), "exact transport count");
    require(f.calls() <= n::transport_cap, "transport cap");
    const auto calls = f.calls(), polls = f.polls();
    require(c::create(*r.backend, *r.state, f.files(), f.source(), f.destination(), Fake::final_name) == r.result,
            "terminal reuse status");
    require(f.calls() == calls && f.polls() == polls, "terminal reuse inert");
    return r;
}
void success(Fake& f, const Run& r, const Specs& specs) {
    require(r.result == Status::committed && r.state->published() && r.backend->published() && !r.backend->unknown(),
            "committed exact");
    require(r.state->full_verified() && r.state->verified_members() == specs.size() && f.final_ours() &&
                !f.staging_live() && !f.foreign_live(),
            "published exact");
    require(f.live_owners() == 0U && r.backend->held_slots() == 0U, "known all owner closes");
    std::vector<raw::InputMember> in;
    for (const auto& s : specs)
        in.push_back({s.name, s.bytes});
    const auto expected = raw::pack(in);
    require(expected.status == raw::Status::ok &&
                std::equal(expected.archive.begin(), expected.archive.end(), f.saved().begin(), f.saved().end()),
            "complete exact original wire");
    for (const auto& s : specs) {
        std::vector<raw::Byte> out(s.bytes.size());
        require(raw::restore_member(f.saved(), s.name, s.bytes.size(), out) == raw::Status::ok && out == s.bytes,
                "member exact");
    }
}
std::size_t first_op(std::span<const Trace> trace, Op op, std::size_t occurrence = 1U,
                     std::size_t node = static_cast<std::size_t>(-1)) {
    for (std::size_t i = 0U; i < trace.size(); ++i)
        if (trace[i].op == op && (node == static_cast<std::size_t>(-1) || trace[i].node == node) && --occurrence == 0U)
            return i + 1U;
    require(false, "fixed trace operation found");
    return 0U;
}
void exact_golden(raw::View bytes) {
    constexpr std::array<unsigned char, 105U> golden{
        {0x00, 0x01, 0x02, 0x03, 0xff, 0x53, 0x55, 0x5a, 0x50, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0b,
         0x00, 0x66, 0x69, 0x78, 0x74, 0x75, 0x72, 0x65, 0x2e, 0x62, 0x69, 0x6e, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x58, 0xf8, 0x35, 0x7b, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x53, 0x55, 0x5a, 0x46, 0x01, 0x00, 0x00, 0x00, 0x05,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};
    require(bytes.size() == golden.size(), "golden size");
    for (std::size_t i = 0U; i < golden.size(); ++i)
        require(std::to_integer<unsigned char>(bytes[i]) == golden[i], "golden byte");
}
struct Counts {
    std::size_t max_ok{}, max_rollback{}, unknown{}, refused{}, stop{}, rollback{}, admission{}, directed{};
};
void positives(Counts& counts) {
    const std::array<Specs, 8U> all{singleton(),
                                    pair_specs(),
                                    make_specs({{"empty.bin", 0U}, {"data.bin", 24U}}),
                                    make_specs({{"alpha.bin", 31U}}),
                                    make_specs({{"volume.bin", 33U}}),
                                    maximum_specs(),
                                    make_specs({{"A/a.bin", 7U}, {"B/b.bin", 8U}, {"a2.bin", 9U}}),
                                    make_specs({{"retired.bin", 17U}})};
    for (std::size_t i = 0U; i < all.size(); ++i) {
        auto f = std::make_unique<Fake>(all[i], i == 3U, i == 4U);
        if (i == 7U)
            f->mutate_after_close();
        const auto r = invoke(*f);
        success(*f, r, all[i]);
        if (i == 0U)
            exact_golden(f->saved());
        if (i == 5U) {
            require(r.plan->file_count() == 64U && r.plan->prefix_count() == 448U &&
                        r.state->logical_extent() == 1048576U,
                    "maximum plan");
            counts.max_ok = f->calls();
        }
        require(f->source_unchanged(all[i]) == (i != 7U), "source snapshot scope");
    }
}
void admission(Counts& counts) {
    const auto specs = pair_specs();
    Fake f(specs);
    const auto valid_files = f.files();
    const auto valid_dirs = f.dirs();
    auto refused = [&](std::vector<c::ExpectedSource> files, std::vector<n::ExpectedPrefix> dirs, c::Parent source,
                       c::Parent dest, std::string_view stage = Fake::temp, std::string_view final = Fake::final_name) {
        n::Plan p;
        require(!p.admit(files, dirs, source, dest, stage, final) && p.status() == n::PlanStatus::refused,
                "admission refused");
        require(p.file(0U) == nullptr && p.file(static_cast<std::size_t>(-1)) == nullptr &&
                    p.prefix("shared") == nullptr,
                "refused plan access");
        require(!p.admit(valid_files, valid_dirs, f.source(), f.destination(), Fake::temp, Fake::final_name),
                "refused plan inert");
        require(f.calls() == 0U, "admission native zero");
        ++counts.admission;
    };
    refused({}, valid_dirs, f.source(), f.destination());
    auto too_many = valid_files;
    too_many.resize(65U, valid_files[0]);
    refused(too_many, valid_dirs, f.source(), f.destination());
    for (std::size_t i = 0U; i < 5U; ++i) {
        auto a = f.source(), b = f.destination();
        if (i == 0U)
            a.no_reparse = false;
        if (i == 1U)
            a.identity = {};
        if (i == 2U)
            b.private_staging = false;
        if (i == 3U)
            b.lease = a.lease;
        if (i == 4U)
            b.identity = a.identity;
        refused(valid_files, valid_dirs, a, b);
    }
    refused(valid_files, {}, f.source(), f.destination());
    auto extra = valid_dirs;
    extra.push_back({"foreign", {11U, 0U, 99U}});
    refused(valid_files, extra, f.source(), f.destination());
    auto dir = valid_dirs;
    dir[0].identity = f.source().identity;
    refused(valid_files, dir, f.source(), f.destination());
    dir = valid_dirs;
    dir[0].identity = valid_files[0].identity;
    refused(valid_files, dir, f.source(), f.destination());
    dir = valid_dirs;
    dir[0].identity.volume = 99U;
    refused(valid_files, dir, f.source(), f.destination());
    auto files = valid_files;
    files[0].identity = files[1].identity;
    refused(files, valid_dirs, f.source(), f.destination());
    files = valid_files;
    files[0].identity.volume = 99U;
    refused(files, valid_dirs, f.source(), f.destination());
    files = valid_files;
    files[0].extent = 65537U;
    refused(files, valid_dirs, f.source(), f.destination());
    for (auto bad : {"../a", "/a", "d//a", "d/a.", "NUL/a", "d/a:stream", "Shared/b.bin"}) {
        files = valid_files;
        files[0].path = bad;
        refused(files, valid_dirs, f.source(), f.destination());
    }
    refused(valid_files, valid_dirs, f.source(), f.destination(), "A", "a");
    refused(valid_files, valid_dirs, f.source(), f.destination(), "../stage", Fake::final_name);
    auto same = f.source();
    same.private_staging = true;
    refused(valid_files, valid_dirs, same, same, "SHARED", Fake::final_name);
    auto roots = f.source();
    roots.lease = n::detail::logical_token(0U);
    refused(valid_files, valid_dirs, roots, f.destination());
    const auto multi = make_specs({{"a/x", 1U}, {"b/y", 1U}});
    Fake fm(multi);
    auto dd = fm.dirs();
    dd[1].identity = dd[0].identity;
    refused(fm.files(), dd, fm.source(), fm.destination());
    dd = fm.dirs();
    dd[1].path = dd[0].path;
    refused(fm.files(), dd, fm.source(), fm.destination());
    // Aggregate extent cap independent of file cap.
    auto large = maximum_specs();
    Fake fl(large);
    auto ll = fl.files();
    for (auto& a : ll)
        a.extent = 65536U;
    refused(ll, fl.dirs(), fl.source(), fl.destination());
}
void direct_marked(Counts& counts) {
    for (const bool misuse : {false, true}) {
        const auto specs = singleton();
        auto f = std::make_unique<Fake>(specs);
        auto p = std::make_unique<n::Plan>();
        require(p->admit(f->files(), f->dirs(), f->source(), f->destination(), Fake::temp, Fake::final_name),
                "direct marked plan");
        auto b = std::make_unique<n::Backend>(*f, *p);
        const auto* file = p->file(0U);
        require(file != nullptr, "direct marked source");
        c::SourceRecord record{};
        const auto path = file->path.view();
        std::copy(path.begin(), path.end(), record.path.begin());
        record.path_size = path.size();
        record.extent = file->extent;
        record.offset = file->offset;
        record.identity = file->identity;
        c::Owner source_owner{};
        require(b->open_source(f->source(), record, source_owner) == Outcome::known_ok, "direct marked open");
        std::vector<raw::Byte> body(file->extent);
        const auto read = b->read_source(source_owner, raw::Output(body));
        require(read.outcome == Outcome::known_ok && read.eof && read.count == body.size() &&
                    b->verify_source(source_owner, raw::View(body)) == Outcome::known_ok &&
                    b->close_source(source_owner) == Outcome::known_ok,
                "direct marked source verified");
        c::Owner stage_owner{};
        require(b->begin_staging(f->destination(), Fake::final_name, stage_owner) == Outcome::known_ok &&
                    b->erase_staging(f->destination(), stage_owner) == Outcome::known_ok && f->marked() &&
                    f->staging_live(),
                "direct mark known, not yet closed");
        const auto calls = f->calls();
        const auto polls = f->polls();
        require(b->stop_requested() && f->polls() == polls && f->calls() == calls && f->postmark_other() == 0U,
                "marked stop never reaches transport");
        const std::array<raw::Byte, 1U> invalid{{raw::Byte{1}}};
        require(b->write_once(stage_owner, invalid).outcome == Outcome::known_refused &&
                    b->flush(stage_owner) == Outcome::known_refused &&
                    b->verify_staging(stage_owner, invalid) == Outcome::known_refused &&
                    b->prepublish(f->destination(), stage_owner, Fake::final_name, invalid) == Outcome::known_refused &&
                    f->calls() == calls && f->postmark_other() == 0U,
                "marked staging operations blocked");
        if (misuse) {
            require(b->publish_no_replace(f->destination(), stage_owner, Fake::final_name).outcome ==
                            Outcome::unknown &&
                        b->unknown() && b->close_staging(stage_owner) == Outcome::unknown && f->calls() == calls &&
                        f->marked() && f->staging_live() && f->live_owners() == 1U,
                    "invalid marked publication unknown, no implicit close");
        } else {
            require(b->close_staging(stage_owner) == Outcome::known_ok && f->calls() == calls + 1U &&
                        f->trace()[calls].op == Op::close && !f->marked() && !f->staging_live() &&
                        b->verify_absent(f->destination(), stage_owner) == Outcome::known_ok &&
                        f->postmark_other() == 0U && f->live_owners() == 0U,
                    "mark immediately close then parent absence");
        }
        ++counts.directed;
    }
}
void faults(Counts& counts) {
    const auto specs = pair_specs();
    auto baseline = std::make_unique<Fake>(specs);
    const auto good = invoke(*baseline);
    success(*baseline, good, specs);
    const auto trace = baseline->trace();
    for (std::size_t cut = 1U; cut <= trace.size(); ++cut) {
        auto f = std::make_unique<Fake>(specs);
        f->fault(cut, Fault::unknown);
        const auto r = invoke(*f);
        require(r.result != Status::committed && r.backend->unknown() && f->calls() == cut &&
                    f->after_unknown() == 0U && f->source_unchanged(specs) && f->foreign_unchanged(),
                "unknown sticky cut");
        ++counts.unknown;
        auto k = std::make_unique<Fake>(specs);
        k->fault(cut, Fault::refused);
        const auto q = invoke(*k);
        require(q.result != Status::committed && k->source_unchanged(specs) && k->foreign_unchanged(),
                "known refusal cut");
        if (!q.backend->unknown() && q.result == Status::known_abort)
            require(k->live_owners() == 0U && !k->staging_live() && !k->final_ours(), "known reverse no publication");
        ++counts.refused;
    }
    for (std::size_t cut = 1U; cut <= baseline->polls(); ++cut) {
        auto f = std::make_unique<Fake>(specs);
        f->stop_at(cut);
        const auto r = invoke(*f);
        require((r.result == Status::known_abort || r.result == Status::stopped_no_io) && !r.backend->unknown() &&
                    f->live_owners() == 0U && !f->final_ours() && !f->staging_live() && f->source_unchanged(specs),
                "known stop");
        ++counts.stop;
    }
    const auto first_open = first_op(trace, Op::open);
    const auto second_open = first_op(trace, Op::open, 2U);
    const auto first_child_observe = first_open + 1U;
    const auto first_name_probe = first_open + 2U;
    const auto first_read = first_op(trace, Op::read);
    const auto first_eof = first_op(trace, Op::read, 2U);
    const auto first_reverify = first_op(trace, Op::read, 5U);
    const auto create = first_op(trace, Op::create);
    const auto write = first_op(trace, Op::write);
    const auto rename = first_op(trace, Op::rename);
    const auto close = first_op(trace, Op::close);
    const auto final_close = first_op(trace, Op::close, 5U);
    const std::array<std::pair<std::size_t, Fault>, 8U> malformed{{{first_open, Fault::alias},
                                                                   {first_child_observe, Fault::bad_identity},
                                                                   {first_child_observe, Fault::reparse},
                                                                   {first_name_probe, Fault::wrong_name},
                                                                   {first_read, Fault::overcount},
                                                                   {create, Fault::alias},
                                                                   {create + 1U, Fault::bad_identity},
                                                                   {rename, Fault::contradictory_rename}}};
    for (const auto& [cut, fault] : malformed) {
        auto f = std::make_unique<Fake>(specs);
        f->fault(cut, fault);
        const auto r = invoke(*f);
        require(r.result != Status::committed && r.backend->unknown() && f->source_unchanged(specs) &&
                    f->foreign_unchanged(),
                "malformed ownership sticky");
        if (fault == Fault::contradictory_rename)
            require(r.result == Status::publication_unknown && f->final_ours(), "contradictory never rollback");
        ++counts.directed;
    }
    const std::array<std::pair<std::size_t, Fault>, 5U> known{{{second_open, Fault::refused},
                                                               {first_read, Fault::short_read},
                                                               {first_eof, Fault::wrong_eof},
                                                               {first_reverify, Fault::changed_bytes},
                                                               {write, Fault::partial_write}}};
    for (const auto& [cut, fault] : known) {
        auto f = std::make_unique<Fake>(specs);
        f->fault(cut, fault);
        const auto r = invoke(*f);
        require(r.result == Status::known_abort && !r.backend->unknown() && f->live_owners() == 0U &&
                    !f->final_ours() && !f->staging_live() && f->foreign_unchanged(),
                "directed known abort");
        ++counts.directed;
    }
    {
        auto f = std::make_unique<Fake>(specs);
        f->fault(rename, Fault::foreign_rename);
        const auto r = invoke(*f);
        require(r.result == Status::known_abort && !r.backend->unknown() && f->live_owners() == 0U &&
                    !f->final_ours() && !f->staging_live() && f->foreign_live() && f->foreign_unchanged(),
                "foreign final preserved");
        const auto rollback_trace = f->trace();
        const auto erase = first_op(rollback_trace, Op::erase);
        const auto retire = first_op(rollback_trace, Op::close, 5U);
        require(retire == erase + 1U && !f->marked() && f->postmark_other() == 0U,
                "known mark immediately followed by one close");
        for (std::size_t cut = erase - 3U; cut <= rollback_trace.size(); ++cut) {
            for (auto fault : {Fault::refused, Fault::unknown}) {
                auto k = std::make_unique<Fake>(specs);
                k->fault(rename, Fault::foreign_rename);
                k->second_fault(cut, fault);
                const auto q = invoke(*k);
                require(q.result != Status::committed && !k->final_ours() && k->foreign_live() &&
                            k->foreign_unchanged() && k->after_unknown() == 0U && k->postmark_other() == 0U,
                        "rollback cut");
                if (cut == retire)
                    require(q.backend->unknown() && k->marked() && k->staging_live() && k->live_owners() == 1U,
                            "uncertain marked close retains owner without another operation");
                ++counts.rollback;
            }
        }
        ++counts.directed;
    }
    for (const auto which : {0, 1}) {
        auto f = std::make_unique<Fake>(specs);
        if (which == 0)
            f->existing_final();
        else
            f->existing_staging();
        const auto r = invoke(*f);
        require(r.result == Status::known_abort && f->foreign_live() && f->foreign_unchanged() && !f->final_ours() &&
                    f->live_owners() == 0U,
                "preexisting name untouched");
        ++counts.directed;
    }
    {
        auto f = std::make_unique<Fake>(specs);
        f->fault(rename, Fault::changed_published);
        const auto r = invoke(*f);
        require(r.result == Status::published_integrity_unknown && r.state->published() && r.backend->published() &&
                    f->final_ours() && f->live_owners() == 1U,
                "postrename same-size unknown");
        ++counts.directed;
    }
    {
        const auto published_eof = first_op(trace, Op::read, 6U, baseline->stage_index());
        auto f = std::make_unique<Fake>(specs);
        f->fault(published_eof, Fault::wrong_eof);
        const auto r = invoke(*f);
        require(r.result == Status::published_integrity_unknown && r.state->published() && f->final_ours() &&
                    f->live_owners() == 1U,
                "postrename EOF unknown");
        ++counts.directed;
    }
    {
        auto f = std::make_unique<Fake>(specs);
        f->fault(final_close, Fault::unknown);
        const auto r = invoke(*f);
        require(r.result == Status::published_close_unknown && r.state->published() && f->final_ours() &&
                    f->live_owners() == 1U && f->after_unknown() == 0U,
                "published close unknown");
        ++counts.directed;
    }
    {
        auto f = std::make_unique<Fake>(specs);
        f->fault(close, Fault::unknown);
        const auto r = invoke(*f);
        require(r.result == Status::unknown && !f->final_ours() && f->live_owners() != 0U && f->after_unknown() == 0U,
                "source close unknown retains");
        ++counts.directed;
    }
    {
        // First child is a directory; hardlink is invalid only for the regular leaf.
        auto f = std::make_unique<Fake>(specs);
        f->fault(second_open + 1U, Fault::hardlink);
        const auto r = invoke(*f);
        require(r.result == Status::unknown && r.backend->unknown(), "source hardlink refused");
        ++counts.directed;
    }
    {
        auto f = std::make_unique<Fake>(specs);
        auto p = std::make_unique<n::Plan>();
        require(p->file(0U) == nullptr && p->file(static_cast<std::size_t>(-1)) == nullptr &&
                    p->prefix("shared") == nullptr,
                "unused plan access");
        require(p->admit(f->files(), f->dirs(), f->source(), f->destination(), Fake::temp, Fake::final_name),
                "direct plan");
        require(p->file(0U) != nullptr && p->file(p->file_count()) == nullptr &&
                    p->file(static_cast<std::size_t>(-1)) == nullptr && p->prefix("shared") != nullptr,
                "ready plan ordinal bounds");
        n::Text<1U> invalid_text;
        require(invalid_text.assign("x") && invalid_text.view() == "x", "valid text extent");
        invalid_text.size = 2U;
        require(invalid_text.view().empty(), "bad text extent");
        ++counts.directed;
        auto b = std::make_unique<n::Backend>(*f, *p);
        c::Owner o{};
        c::SourceRecord wrong{};
        require(b->open_source(f->source(), wrong, o) == Outcome::known_refused && f->calls() == 0U && o == c::Owner{},
                "record mismatch zero");
        ++counts.directed;
    }
    for (const bool publication : {false, true}) {
        auto f = std::make_unique<Fake>(specs);
        auto p = std::make_unique<n::Plan>();
        require(p->admit(f->files(), f->dirs(), f->source(), f->destination(), Fake::temp, Fake::final_name),
                "direct unknown plan");
        auto b = std::make_unique<n::Backend>(*f, *p);
        const c::Owner wrong{{11U, 0U, 98U}, 99U};
        if (publication) {
            require(b->publish_no_replace(f->destination(), wrong, Fake::final_name).outcome == Outcome::unknown,
                    "invalid direct publication unknown");
        } else {
            require(b->close_source(wrong) == Outcome::unknown, "invalid direct close unknown");
        }
        require(b->unknown() && b->stop_requested() && f->calls() == 0U && f->polls() == 0U, "direct unknown sticky");
        const auto* file = p->file(0U);
        require(file != nullptr, "direct next source");
        c::SourceRecord valid{};
        const auto path = file->path.view();
        std::copy(path.begin(), path.end(), valid.path.begin());
        valid.path_size = path.size();
        valid.extent = file->extent;
        valid.offset = file->offset;
        valid.identity = file->identity;
        c::Owner owner{};
        require(b->open_source(f->source(), valid, owner) == Outcome::unknown && owner == c::Owner{} &&
                    f->calls() == 0U,
                "no successor after direct unknown");
        ++counts.directed;
    }
    const auto max = maximum_specs();
    auto maxgood = std::make_unique<Fake>(max);
    const auto m = invoke(*maxgood);
    success(*maxgood, m, max);
    const auto maxrename = first_op(maxgood->trace(), Op::rename);
    auto maxfail = std::make_unique<Fake>(max);
    maxfail->fault(maxrename, Fault::foreign_rename);
    const auto q = invoke(*maxfail);
    require(q.result == Status::known_abort && !q.backend->unknown() && maxfail->live_owners() == 0U &&
                maxfail->foreign_live() && maxfail->foreign_unchanged() && !maxfail->staging_live() &&
                maxfail->source_unchanged(max),
            "maximum known rollback");
    require(maxfail->postmark_other() == 0U && !maxfail->marked(), "maximum mark close only");
    counts.max_rollback = maxfail->calls();
}
}  // namespace
int main() {
    Counts c{};
    positives(c);
    admission(c);
    faults(c);
    direct_marked(c);
    std::cout << "ZIP_CLEAN_CREATE_NATIVE_SHAPE PASS positive=8 admission=" << c.admission
              << " unknownCuts=" << c.unknown << " refusedCuts=" << c.refused << " stopCuts=" << c.stop
              << " rollbackCuts=" << c.rollback << " directed=" << c.directed << " maxSuccess=" << c.max_ok
              << " maxRollback=" << c.max_rollback
              << " markCloseOnly=2 slots=513 prefixes=448 namedBody=4301512 native=0 legacy=0\n";
}

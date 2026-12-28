#include "flzip_raw_extract.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <map>
#include <memory>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

namespace x = flitzzip::clean_raw_v1_extract;
namespace raw = flitzzip::clean_raw_v1_multi;
namespace {
using Bytes = std::vector<raw::Byte>;
std::size_t suite{}, ordinal{}, mode{};
void require(bool ok, const std::source_location loc = std::source_location::current()) {
    if (!ok) {
        std::cerr << "EXTRACT_CONTRACT_HOLD suite=" << suite << " ordinal=" << ordinal << " mode=" << mode
                  << " line=" << loc.line() << '\n';
        std::exit(78);
    }
}
enum class Op {
    begin,
    directory,
    file,
    write,
    flush,
    verify_file,
    verify_tree,
    close_descendant,
    prepublish,
    publish,
    close_root,
    reacquire,
    erase,
    absent
};
struct Trace {
    Op op{};
    std::size_t slot{};
    bool operator==(const Trace&) const = default;
};
struct Failure {
    std::size_t ordinal{};
    x::Outcome outcome{x::Outcome::unknown};
};
enum class Distortion {
    none,
    root_token_zero,
    same_parent_identity,
    child_duplicate_identity,
    child_duplicate_token,
    child_wrong_volume,
    child_wrong_parent,
    child_wrong_kind,
    child_wrong_generation,
    refused_created,
    write_overcount,
    write_unknown_enum,
    short_known,
    wrong_final,
    missing_staging_absence,
    contradicted_refusal,
    reopened_identity,
    unknown_published,
    unknown_created
};
struct MockNode {
    x::Node node{};
    x::Owner original{};
    x::Owner active{};
    bool exists{};
    bool flushed{};
    bool verified{};
    std::size_t written{};
};
constexpr x::Parent parent{{7U, 0U, 1U}, 99U, true, true, true};
constexpr std::string_view final_leaf = "restored";
bool parent_equal(const x::Parent& p) noexcept {
    return p.identity == parent.identity && p.lease == parent.lease && p.ordinary_directory && p.no_reparse &&
           p.private_staging;
}
bool node_equal(const x::Node& a, const x::Node& b) noexcept {
    return a.name() == b.name() && a.parent == b.parent && a.member == b.member && a.kind == b.kind &&
           a.offset == b.offset && a.extent == b.extent;
}

class Fake final : public x::Backend {
  public:
    explicit Fake(Failure a = {}, Failure b = {}, std::size_t stop_at = 0U, Distortion distortion = Distortion::none)
        : first(a), second(b), storage(raw::max_logical), stop_at_(stop_at), distortion_(distortion) {}

    Failure first, second;
    std::array<MockNode, x::max_nodes> nodes{};
    std::array<Trace, x::max_backend_calls> trace{};
    std::size_t calls{};
    std::size_t count{};
    bool fault{};
    bool staging{};
    bool published{};
    Bytes storage;

    bool stop_requested() noexcept override {
        return stop_at_ != 0U && calls + 1U == stop_at_;
    }
    x::Outcome begin(const x::Parent& p, std::string_view leaf, x::Owner& slot) noexcept override {
        if (!parent_equal(p) || leaf != final_leaf || staging || published || count != 0U || slot != x::Owner{})
            return bad();
        const auto result = record(Op::begin, 0U);
        if (result != x::Outcome::known_ok)
            return result;
        x::Node root{};
        root.kind = x::Kind::root;
        staging = true;
        create_slot(root, slot);
        if (distortion_ == Distortion::root_token_zero)
            slot.token = 0U;
        else if (distortion_ == Distortion::same_parent_identity)
            slot.identity = parent.identity;
        else if (distortion_ == Distortion::unknown_created)
            return x::Outcome::unknown;
        return result;
    }
    x::Outcome create(const x::Owner& held_parent, const x::Node& node, x::Owner& slot) noexcept override {
        const auto i = find(held_parent);
        if (!staging || published || i != node.parent || i >= count || slot != x::Owner{} || count == x::max_nodes ||
            (node.kind != x::Kind::directory && node.kind != x::Kind::file))
            return bad();
        const auto result = record(node.kind == x::Kind::file ? Op::file : Op::directory, count);
        if (result != x::Outcome::known_ok)
            return result;
        create_slot(node, slot);
        if (count == 2U) {
            switch (distortion_) {
            case Distortion::child_duplicate_identity:
                slot.identity = nodes[0].original.identity;
                break;
            case Distortion::child_duplicate_token:
                slot.token = nodes[0].original.token;
                break;
            case Distortion::child_wrong_volume:
                ++slot.identity.volume;
                break;
            case Distortion::child_wrong_parent:
                ++slot.parent;
                break;
            case Distortion::child_wrong_kind:
                slot.kind = x::Kind::root;
                break;
            case Distortion::child_wrong_generation:
                ++slot.generation;
                break;
            case Distortion::refused_created:
                return x::Outcome::known_refused;
            default:
                break;
            }
        }
        return result;
    }
    x::WriteReceipt write_once(const x::Owner& owner, raw::View data) noexcept override {
        const auto i = find(owner);
        if (!file_ok(i) || data.empty() || data.size() != nodes[i].node.extent || nodes[i].written != 0U)
            return {bad(), 0U};
        const auto result = record(Op::write, i);
        if (result != x::Outcome::known_ok)
            return {result, 0U};
        if (distortion_ == Distortion::write_overcount)
            return {result, data.size() + 1U};
        if (distortion_ == Distortion::write_unknown_enum)
            return {static_cast<x::Outcome>(19), 0U};
        auto n = data.size();
        if (distortion_ == Distortion::short_known)
            --n;
        auto& dst = nodes[i];
        std::copy(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(n),
                  storage.begin() + static_cast<std::ptrdiff_t>(dst.node.offset));
        dst.written = n;
        return {result, n};
    }
    x::Outcome flush(const x::Owner& owner) noexcept override {
        const auto i = find(owner);
        if (!file_ok(i) || nodes[i].written != nodes[i].node.extent || nodes[i].flushed)
            return bad();
        const auto result = record(Op::flush, i);
        if (result == x::Outcome::known_ok)
            nodes[i].flushed = true;
        return result;
    }
    x::Outcome verify_file(const x::Owner& owner, raw::View data) noexcept override {
        const auto i = find(owner);
        if (!file_ok(i) || !nodes[i].flushed || nodes[i].verified || data.size() != nodes[i].node.extent ||
            !std::equal(data.begin(), data.end(), storage.begin() + static_cast<std::ptrdiff_t>(nodes[i].node.offset)))
            return bad();
        const auto result = record(Op::verify_file, i);
        if (result == x::Outcome::known_ok)
            nodes[i].verified = true;
        return result;
    }
    x::Outcome verify_tree(const x::Plan& plan, std::span<const x::Slot> slots) noexcept override {
        if (!tree_ok(plan, slots, false))
            return bad();
        return record(Op::verify_tree, 0U);
    }
    x::Outcome close_descendant(const x::Owner& owner) noexcept override {
        const auto i = find(owner);
        if (i == 0U || i >= count || !staging || published)
            return bad();
        for (std::size_t j = i + 1U; j < count; ++j)
            if (nodes[j].active != x::Owner{})
                return bad();
        const auto result = record(Op::close_descendant, i);
        if (result == x::Outcome::known_ok)
            nodes[i].active = {};
        return result;
    }
    x::Outcome prepublish(const x::Parent& p, const x::Owner& root, std::string_view leaf, const x::Plan& plan,
                          std::span<const x::Slot> slots) noexcept override {
        if (!parent_equal(p) || find(root) != 0U || leaf != final_leaf || !tree_ok(plan, slots, true))
            return bad();
        return record(Op::prepublish, 0U);
    }
    x::PublishReceipt publish(const x::Parent& p, const x::Owner& root, std::string_view leaf) noexcept override {
        if (!parent_equal(p) || find(root) != 0U || leaf != final_leaf || !staging || published)
            return {bad(), false, false, false};
        for (std::size_t i = 1U; i < count; ++i)
            if (nodes[i].active != x::Owner{})
                return {bad(), false, false, false};
        const auto result = record(Op::publish, 0U);
        if (result == x::Outcome::known_refused)
            return {result, false, false, true};
        if (result != x::Outcome::known_ok)
            return {result, false, false, false};
        if (distortion_ == Distortion::contradicted_refusal)
            return {x::Outcome::known_refused, true, false, true};
        staging = false;
        published = true;
        if (distortion_ == Distortion::wrong_final)
            return {result, false, true, false};
        if (distortion_ == Distortion::missing_staging_absence)
            return {result, true, false, false};
        if (distortion_ == Distortion::unknown_published)
            return {x::Outcome::unknown, true, true, false};
        return {result, true, true, false};
    }
    x::Outcome close_root(const x::Owner& root) noexcept override {
        if (find(root) != 0U || !published || staging)
            return bad();
        const auto result = record(Op::close_root, 0U);
        if (result == x::Outcome::known_ok)
            nodes[0].active = {};
        return result;
    }
    x::Outcome reacquire(const x::Owner& held_parent, const x::Node& node, const x::Owner& original,
                         x::Owner& slot) noexcept override {
        const auto i = original_index(original);
        if (!staging || published || i == 0U || i >= count || find(held_parent) != node.parent || !nodes[i].exists ||
            nodes[i].active != x::Owner{} || !node_equal(node, nodes[i].node) || slot != x::Owner{})
            return bad();
        const auto result = record(Op::reacquire, i);
        if (result != x::Outcome::known_ok)
            return result;
        slot = original;
        slot.token = 2000U + static_cast<std::uint64_t>(i);
        slot.generation = 2U;
        nodes[i].active = slot;
        if (distortion_ == Distortion::reopened_identity)
            ++slot.identity.low;
        return result;
    }
    x::Outcome erase_owned(const x::Parent& p, const x::Owner* held_parent, const x::Node& node,
                           const x::Owner& owner) noexcept override {
        const auto i = find(owner);
        if (!parent_equal(p) || !staging || published || i >= count || !nodes[i].exists ||
            !node_equal(node, nodes[i].node) ||
            (i == 0U ? held_parent != nullptr : held_parent == nullptr || find(*held_parent) != node.parent))
            return bad();
        for (std::size_t j = i + 1U; j < count; ++j)
            if (nodes[j].exists)
                return bad();
        const auto result = record(Op::erase, i);
        if (result == x::Outcome::known_ok) {
            nodes[i].exists = false;
            nodes[i].active = {};
            if (i == 0U)
                staging = false;
        }
        return result;
    }
    x::Outcome verify_absent(const x::Parent& p, const x::Owner& root) noexcept override {
        if (!parent_equal(p) || staging || published || count == 0U || root != nodes[0].original)
            return bad();
        for (std::size_t i = 0U; i < count; ++i)
            if (nodes[i].exists || nodes[i].active != x::Owner{})
                return bad();
        return record(Op::absent, 0U);
    }

  private:
    std::size_t stop_at_{};
    Distortion distortion_{Distortion::none};
    x::Outcome bad() noexcept {
        fault = true;
        return x::Outcome::unknown;
    }
    x::Outcome record(Op op, std::size_t slot) noexcept {
        if (calls == trace.size())
            return bad();
        trace[calls++] = {op, slot};
        if (calls == first.ordinal)
            return first.outcome;
        if (calls == second.ordinal)
            return second.outcome;
        return x::Outcome::known_ok;
    }
    void create_slot(const x::Node& node, x::Owner& slot) noexcept {
        const auto i = count++;
        slot = {{parent.identity.volume, 0U, 2U + static_cast<std::uint64_t>(i)},
                1000U + static_cast<std::uint64_t>(i),
                node.parent,
                1U,
                node.kind};
        nodes[i] = {node, slot, slot, true, false, false, 0U};
    }
    std::size_t find(const x::Owner& owner) const noexcept {
        if (owner == x::Owner{})
            return x::max_nodes;
        for (std::size_t i = 0U; i < count; ++i)
            if (nodes[i].exists && nodes[i].active == owner)
                return i;
        return x::max_nodes;
    }
    std::size_t original_index(const x::Owner& original) const noexcept {
        for (std::size_t i = 0U; i < count; ++i)
            if (nodes[i].original == original)
                return i;
        return x::max_nodes;
    }
    bool file_ok(std::size_t i) const noexcept {
        return staging && !published && i < count && nodes[i].node.kind == x::Kind::file &&
               nodes[i].node.offset <= storage.size() && nodes[i].node.extent <= storage.size() - nodes[i].node.offset;
    }
    bool tree_ok(const x::Plan& plan, std::span<const x::Slot> slots, bool sealed) const noexcept {
        if (!staging || published || plan.count != count || slots.size() != count)
            return false;
        for (std::size_t i = 0U; i < count; ++i) {
            const auto& n = nodes[i];
            const bool closed = sealed && i != 0U;
            if (!n.exists || !node_equal(n.node, plan.nodes[i]) || n.original != slots[i].original ||
                slots[i].life != (closed ? x::Life::closed : x::Life::held) || n.active != slots[i].active ||
                (n.node.kind == x::Kind::file && !n.verified))
                return false;
        }
        return true;
    }
};

struct Source {
    std::string path;
    Bytes bytes;
};
using Sources = std::vector<Source>;
Bytes values(std::initializer_list<unsigned> in) {
    Bytes out;
    for (auto v : in)
        out.push_back(static_cast<raw::Byte>(v));
    return out;
}
std::string two_digits(std::size_t i) {
    std::string s = std::to_string(i);
    if (s.size() == 1U)
        s.insert(s.begin(), '0');
    return s;
}
Sources fixture(std::size_t id) {
    switch (id) {
    case 1U:
        return {{"fixture.bin", values({16U, 32U, 48U, 64U, 80U})}};
    case 2U:
        return {{"z.bin", values({0U, 255U})}, {"a.txt", values({1U, 2U, 3U})}};
    case 3U:
        return {{"root.txt", values({65U, 66U})}, {"dir/b.bin", values({0U})}, {"dir/A.bin", values({254U, 255U})}};
    case 4U:
        return {{"empty.bin", {}}, {"data.bin", values({0U, 1U, 2U, 3U})}};
    case 5U:
        return {{"zl.bin", {}}, {"al.bin", {}}, {"md.bin", {}}};
    case 6U:
        return {{"a/b/c/d/e/f/g/h.bin", values({255U})}};
    case 7U: {
        Sources s;
        for (std::size_t i = 0U; i < 64U; ++i)
            s.push_back({"r" + two_digits(i) + "/a/b/c/d/e/f/p.bin", values({static_cast<unsigned>(i)})});
        return s;
    }
    case 8U: {
        Sources s;
        for (std::size_t m = 0U; m < 16U; ++m) {
            Bytes b(65536U);
            for (std::size_t i = 0U; i < b.size(); ++i)
                b[i] = static_cast<raw::Byte>((i + m * 13U) & 255U);
            s.push_back({"p" + two_digits(m) + ".bin", std::move(b)});
        }
        return s;
    }
    case 9U:
        return {{std::string(63U, 'a') + "/" + std::string(63U, 'b') + "/" + std::string(63U, 'c') + "/" +
                     std::string(48U, 'd'),
                 values({171U})}};
    case 10U:
        return {{"Dir/A.bin", values({17U})}, {"Dir/b.bin", values({34U})}};
    default:
        std::exit(78);
    }
}
std::vector<const Source*> sorted(const Sources& sources) {
    std::vector<const Source*> s;
    for (const auto& member : sources)
        s.push_back(&member);
    std::sort(s.begin(), s.end(), [](const Source* a, const Source* b) { return a->path < b->path; });
    return s;
}
void append_number(Bytes& b, std::uint64_t v, std::size_t n) {
    for (std::size_t i = 0U; i < n; ++i)
        b.push_back(static_cast<raw::Byte>((v >> (8U * i)) & 255U));
}
void append_string(Bytes& b, std::string_view s) {
    for (char c : s)
        b.push_back(static_cast<raw::Byte>(static_cast<unsigned char>(c)));
}
std::uint32_t reference_crc(raw::View a) {
    std::array<std::uint32_t, 256U> t{};
    for (std::size_t i = 0U; i < t.size(); ++i) {
        auto z = static_cast<std::uint32_t>(i);
        for (unsigned j = 0U; j < 8U; ++j)
            z = (z >> 1U) ^ ((z & 1U) != 0U ? 0xedb88320U : 0U);
        t[i] = z;
    }
    std::uint32_t z = 0xffffffffU;
    for (auto c : a)
        z = (z >> 8U) ^ t[(z ^ std::to_integer<std::uint32_t>(c)) & 255U];
    return z ^ 0xffffffffU;
}
Bytes independent_wire(const Sources& sources) {
    const auto order = sorted(sources);
    Bytes payload, index;
    append_string(index, "SUZP");
    append_number(index, 1U, 4U);
    append_number(index, order.size(), 4U);
    for (const auto* m : order) {
        append_number(index, m->path.size(), 2U);
        append_string(index, m->path);
        append_number(index, 0U, 1U);
        append_number(index, m->bytes.size(), 8U);
        append_number(index, payload.size(), 8U);
        append_number(index, m->bytes.size(), 8U);
        append_number(index, reference_crc(m->bytes), 4U);
        append_number(index, m->bytes.empty() ? 0U : 1U, 4U);
        if (!m->bytes.empty()) {
            append_number(index, 0U, 2U);
            append_number(index, m->bytes.size(), 4U);
            append_number(index, 0U, 8U);
            append_number(index, m->bytes.size(), 4U);
        }
        payload.insert(payload.end(), m->bytes.begin(), m->bytes.end());
    }
    const auto logical = payload.size();
    payload.insert(payload.end(), index.begin(), index.end());
    append_string(payload, "SUZF");
    append_number(payload, 1U, 4U);
    append_number(payload, logical, 8U);
    append_number(payload, index.size(), 8U);
    return payload;
}
struct Oracle {
    std::vector<x::Node> nodes;
    std::vector<Trace> trace;
    std::size_t logical{};
};
Oracle independent_plan(const Sources& sources) {
    Oracle o;
    x::Node root{};
    root.kind = x::Kind::root;
    o.nodes.push_back(root);
    o.trace.push_back({Op::begin, 0U});
    std::map<std::string, std::size_t> full{{"", 0U}};
    const auto order = sorted(sources);
    for (std::size_t m = 0U; m < order.size(); ++m) {
        const auto& path = order[m]->path;
        std::size_t at = 0U, parent_index = 0U;
        for (;;) {
            auto end = path.find('/', at);
            const bool final = end == std::string::npos;
            if (final)
                end = path.size();
            const auto key = path.substr(0U, end);
            const auto leaf = path.substr(at, end - at);
            auto it = full.find(key);
            if (it == full.end()) {
                const auto i = o.nodes.size();
                x::Node n{};
                n.kind = final ? x::Kind::file : x::Kind::directory;
                n.parent = parent_index;
                n.leaf_size = leaf.size();
                std::copy(leaf.begin(), leaf.end(), n.leaf.begin());
                if (final) {
                    n.member = m;
                    n.offset = o.logical;
                    n.extent = order[m]->bytes.size();
                }
                o.nodes.push_back(n);
                it = full.emplace(key, i).first;
                o.trace.push_back({final ? Op::file : Op::directory, i});
                if (final) {
                    if (!order[m]->bytes.empty())
                        o.trace.push_back({Op::write, i});
                    o.trace.push_back({Op::flush, i});
                    o.trace.push_back({Op::verify_file, i});
                }
            }
            parent_index = it->second;
            if (final)
                break;
            at = end + 1U;
        }
        o.logical += order[m]->bytes.size();
    }
    o.trace.push_back({Op::verify_tree, 0U});
    for (std::size_t i = o.nodes.size(); i > 1U; --i)
        o.trace.push_back({Op::close_descendant, i - 1U});
    o.trace.push_back({Op::prepublish, 0U});
    o.trace.push_back({Op::publish, 0U});
    o.trace.push_back({Op::close_root, 0U});
    return o;
}
struct Prepared {
    Bytes archive;
    std::vector<x::ExpectedMember> expected;
};
Prepared prepare(const Sources& sources) {
    std::vector<raw::InputMember> input;
    for (const auto& s : sources)
        input.push_back({s.path, s.bytes});
    auto a = raw::pack(input);
    require(a.status == raw::Status::ok);
    require(a.archive == independent_wire(sources));
    Prepared p{std::move(a.archive), {}};
    for (const auto* s : sorted(sources))
        p.expected.push_back({s->path, s->bytes.size()});
    return p;
}
void trace_prefix(const Fake& f, const Oracle& o, std::size_t count) {
    require(f.calls >= count && count <= o.trace.size());
    require(std::equal(o.trace.begin(), o.trace.begin() + static_cast<std::ptrdiff_t>(count), f.trace.begin()));
}
void assert_terminal(const x::State& s, const Fake& f, x::Status status, std::size_t calls) {
    require(!f.fault && s.status() == status && s.calls() == calls && f.calls == calls);
}
void assert_abort(const x::State& s, const Fake& f) {
    require(!s.published() && !f.published && !f.staging);
    for (std::size_t i = 0U; i < s.created(); ++i)
        require(s.slots()[i].life == x::Life::deleted && !f.nodes[i].exists && f.nodes[i].active == x::Owner{});
}
void positives() {
    constexpr std::array<std::array<std::size_t, 5U>, 10U> k{{{{5U, 105U, 2U, 1U, 10U}},
                                                              {{5U, 157U, 3U, 1U, 15U}},
                                                              {{5U, 226U, 5U, 2U, 22U}},
                                                              {{4U, 145U, 3U, 1U, 14U}},
                                                              {{0U, 159U, 4U, 1U, 17U}},
                                                              {{1U, 109U, 9U, 8U, 24U}},
                                                              {{64U, 4836U, 513U, 449U, 1221U}},
                                                              {{1048576U, 1049572U, 17U, 1U, 85U}},
                                                              {{1U, 330U, 5U, 4U, 16U}},
                                                              {{2U, 162U, 4U, 2U, 17U}}}};
    suite = 1U;
    for (std::size_t id = 1U; id <= k.size(); ++id) {
        ordinal = id;
        mode = 0U;
        const auto sources = fixture(id);
        const auto p = prepare(sources);
        const auto oracle = independent_plan(sources);
        auto f = std::make_unique<Fake>();
        auto s = std::make_unique<x::State>();
        require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == x::Status::committed);
        const auto& v = k[id - 1U];
        assert_terminal(*s, *f, x::Status::committed, v[4]);
        require(s->published() && f->published && !f->staging && p.archive.size() == v[1] &&
                s->plan().logical == v[0] && s->plan().count == v[2] && s->plan().directories == v[3] &&
                s->plan().files == sources.size() && oracle.nodes.size() == v[2] && oracle.logical == v[0]);
        for (std::size_t i = 0U; i < oracle.nodes.size(); ++i)
            require(node_equal(oracle.nodes[i], s->plan().nodes[i]) && s->slots()[i].life == x::Life::closed &&
                    f->nodes[i].active == x::Owner{} && f->nodes[i].exists);
        trace_prefix(*f, oracle, v[4]);
        std::size_t off = 0U;
        for (const auto* m : sorted(sources)) {
            require(
                std::equal(m->bytes.begin(), m->bytes.end(), f->storage.begin() + static_cast<std::ptrdiff_t>(off)));
            off += m->bytes.size();
        }
        require(off == v[0]);
        require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == x::Status::committed);
        require(f->calls == v[4]);
    }
}
struct Before {
    std::size_t created{}, closed{};
};
Before earlier(const Oracle& o, std::size_t cut) {
    Before b;
    for (std::size_t i = 0U; i < cut; ++i) {
        const auto op = o.trace[i].op;
        if (op == Op::begin || op == Op::directory || op == Op::file)
            ++b.created;
        if (op == Op::close_descendant)
            ++b.closed;
    }
    return b;
}
void verify_rollback_trace(const Fake& f, const Oracle& o, std::size_t prefix, Before b) {
    std::size_t at = prefix;
    for (std::size_t i = 0U; i < b.closed; ++i)
        require(f.trace[at++] == Trace{Op::reacquire, b.created - b.closed + i});
    for (std::size_t i = b.created; i > 0U; --i)
        require(f.trace[at++] == Trace{Op::erase, i - 1U});
    require(f.trace[at++] == Trace{Op::absent, 0U} && at == f.calls);
    trace_prefix(f, o, prefix);
}
void cuts() {
    suite = 2U;
    const auto sources = fixture(3U);
    const auto p = prepare(sources);
    const auto oracle = independent_plan(sources);
    require(oracle.trace.size() == 22U);
    for (std::size_t cut = 1U; cut <= 22U; ++cut) {
        ordinal = cut;
        const auto b = earlier(oracle, cut - 1U);
        const auto op = oracle.trace[cut - 1U].op;
        {
            mode = 1U;
            auto f = std::make_unique<Fake>(Failure{cut, x::Outcome::unknown});
            auto s = std::make_unique<x::State>();
            const auto status = op == Op::publish      ? x::Status::publication_unknown
                                : op == Op::close_root ? x::Status::published_close_unknown
                                                       : x::Status::unknown;
            require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == status);
            assert_terminal(*s, *f, status, cut);
            trace_prefix(*f, oracle, cut);
            require(s->published() == (op == Op::close_root));
            require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == status && f->calls == cut);
        }
        {
            mode = 2U;
            auto f = std::make_unique<Fake>(Failure{cut, x::Outcome::known_refused});
            auto s = std::make_unique<x::State>();
            const auto status = op == Op::close_descendant ? x::Status::unknown
                                : op == Op::close_root     ? x::Status::published_close_unknown
                                : b.created == 0U          ? x::Status::known_refused
                                                           : x::Status::known_abort;
            require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == status);
            const auto extra = status == x::Status::known_abort ? b.closed + b.created + 1U : 0U;
            assert_terminal(*s, *f, status, cut + extra);
            if (status == x::Status::known_abort) {
                assert_abort(*s, *f);
                verify_rollback_trace(*f, oracle, cut, b);
            } else
                trace_prefix(*f, oracle, cut);
        }
        if (cut <= 21U) {
            mode = 3U;
            auto f = std::make_unique<Fake>(Failure{}, Failure{}, cut);
            auto s = std::make_unique<x::State>();
            const auto status = b.created == 0U ? x::Status::stopped_no_io : x::Status::known_abort;
            require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == status);
            const auto extra = b.created == 0U ? 0U : b.closed + b.created + 1U;
            assert_terminal(*s, *f, status, cut - 1U + extra);
            if (b.created != 0U) {
                assert_abort(*s, *f);
                verify_rollback_trace(*f, oracle, cut - 1U, b);
            }
        }
    }
    for (std::size_t i = 1U; i <= 10U; ++i)
        for (const auto failure : {x::Outcome::known_refused, x::Outcome::unknown}) {
            ordinal = i;
            mode = failure == x::Outcome::known_refused ? 4U : 5U;
            auto f = std::make_unique<Fake>(Failure{21U, x::Outcome::known_refused}, Failure{21U + i, failure});
            auto s = std::make_unique<x::State>();
            const auto status = failure == x::Outcome::known_refused ? x::Status::abort_incomplete : x::Status::unknown;
            require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == status);
            assert_terminal(*s, *f, status, 21U + i);
            trace_prefix(*f, oracle, 21U);
            require(!s->published() && !f->published);
        }
}
void max_rollback() {
    suite = 5U;
    ordinal = 7U;
    mode = 1U;
    const auto sources = fixture(7U);
    const auto p = prepare(sources);
    const auto oracle = independent_plan(sources);
    require(oracle.nodes.size() == 513U && oracle.trace.size() == 1221U &&
            oracle.trace[1219U] == Trace{Op::publish, 0U});
    auto f = std::make_unique<Fake>(Failure{1220U, x::Outcome::known_refused});
    auto state = std::make_unique<x::State>();
    require(x::extract(*f, *state, p.archive, p.expected, parent, final_leaf) == x::Status::known_abort);
    assert_terminal(*state, *f, x::Status::known_abort, 2246U);
    const auto before = earlier(oracle, 1219U);
    require(before.created == 513U && before.closed == 512U && state->created() == 513U);
    verify_rollback_trace(*f, oracle, 1220U, before);
    assert_abort(*state, *f);
    require(x::extract(*f, *state, p.archive, p.expected, parent, final_leaf) == x::Status::known_abort &&
            f->calls == 2246U);
}
void preflight() {
    suite = 3U;
    ordinal = 0U;
    mode = 0U;
    const auto source = fixture(3U);
    const auto p = prepare(source);
    auto check = [&](raw::View a, std::span<const x::ExpectedMember> roster, const x::Parent& par,
                     std::string_view leaf, x::Status status) {
        ++ordinal;
        auto f = std::make_unique<Fake>();
        auto s = std::make_unique<x::State>();
        require(x::extract(*f, *s, a, roster, par, leaf) == status);
        assert_terminal(*s, *f, status, 0U);
        require(!f->staging && !f->published && s->created() == 0U);
    };
    for (const auto leaf : {"", ".", "..", "a/b", "a\\b", "a:b", "CON", "com1.txt", "abc.", "_abc", "a b", "a\xc2\xb5"})
        check(p.archive, p.expected, parent, leaf, x::Status::target);
    std::array<x::Parent, 6U> parents{parent, parent, parent, parent, parent, parent};
    parents[0].identity.volume = 0U;
    parents[1].identity.low = 0U;
    parents[2].lease = 0U;
    parents[3].ordinary_directory = false;
    parents[4].no_reparse = false;
    parents[5].private_staging = false;
    for (const auto& par : parents)
        check(p.archive, p.expected, par, final_leaf, x::Status::parent);
    auto wrong = p.expected;
    wrong.pop_back();
    check(p.archive, wrong, parent, final_leaf, x::Status::expected_roster);
    wrong = p.expected;
    std::swap(wrong[0], wrong[1]);
    check(p.archive, wrong, parent, final_leaf, x::Status::expected_roster);
    wrong = p.expected;
    wrong[0].path = "other.bin";
    check(p.archive, wrong, parent, final_leaf, x::Status::expected_roster);
    wrong = p.expected;
    ++wrong[0].extent;
    check(p.archive, wrong, parent, final_leaf, x::Status::expected_roster);
    auto bad = p.archive;
    bad[0] ^= raw::Byte{1U};
    check(bad, p.expected, parent, final_leaf, x::Status::wire);
    bad = p.archive;
    bad.pop_back();
    check(bad, p.expected, parent, final_leaf, x::Status::wire);
    bad = p.archive;
    bad[bad.size() - 24U] ^= raw::Byte{1U};
    check(bad, p.expected, parent, final_leaf, x::Status::wire);
    const Sources alias1{{"dir/a.bin", values({1U})}, {"Dir/b.bin", values({2U})}};
    const Sources alias2{{"root/Dir/a.bin", values({1U})}, {"root/dir/b.bin", values({2U})}};
    for (const auto* inputs : {&alias1, &alias2}) {
        const auto a = prepare(*inputs);
        check(a.archive, a.expected, parent, final_leaf, x::Status::path_alias);
    }
}
void malformed() {
    suite = 4U;
    ordinal = 0U;
    mode = 0U;
    const auto source = fixture(3U);
    const auto p = prepare(source);
    struct Row {
        Distortion distortion;
        std::size_t calls;
        x::Status status;
    };
    constexpr std::array<Row, 16U> rows{{{Distortion::root_token_zero, 1U, x::Status::unknown},
                                         {Distortion::same_parent_identity, 1U, x::Status::unknown},
                                         {Distortion::child_duplicate_identity, 2U, x::Status::unknown},
                                         {Distortion::child_duplicate_token, 2U, x::Status::unknown},
                                         {Distortion::child_wrong_volume, 2U, x::Status::unknown},
                                         {Distortion::child_wrong_parent, 2U, x::Status::unknown},
                                         {Distortion::child_wrong_kind, 2U, x::Status::unknown},
                                         {Distortion::child_wrong_generation, 2U, x::Status::unknown},
                                         {Distortion::refused_created, 2U, x::Status::unknown},
                                         {Distortion::write_overcount, 4U, x::Status::unknown},
                                         {Distortion::write_unknown_enum, 4U, x::Status::unknown},
                                         {Distortion::short_known, 8U, x::Status::known_abort},
                                         {Distortion::wrong_final, 21U, x::Status::publication_unknown},
                                         {Distortion::missing_staging_absence, 21U, x::Status::publication_unknown},
                                         {Distortion::contradicted_refusal, 21U, x::Status::publication_unknown},
                                         {Distortion::unknown_created, 1U, x::Status::unknown}}};
    for (const auto& row : rows) {
        ++ordinal;
        auto f = std::make_unique<Fake>(Failure{}, Failure{}, 0U, row.distortion);
        auto s = std::make_unique<x::State>();
        require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == row.status);
        assert_terminal(*s, *f, row.status, row.calls);
        if (row.status == x::Status::known_abort)
            assert_abort(*s, *f);
        require(!s->published());
    }
    {
        ++ordinal;
        auto f = std::make_unique<Fake>(Failure{21U, x::Outcome::known_refused}, Failure{}, 0U,
                                        Distortion::reopened_identity);
        auto s = std::make_unique<x::State>();
        require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == x::Status::unknown);
        assert_terminal(*s, *f, x::Status::unknown, 22U);
    }
    {
        ++ordinal;
        auto f = std::make_unique<Fake>(Failure{}, Failure{}, 0U, Distortion::unknown_published);
        auto s = std::make_unique<x::State>();
        require(x::extract(*f, *s, p.archive, p.expected, parent, final_leaf) == x::Status::publication_unknown);
        assert_terminal(*s, *f, x::Status::publication_unknown, 21U);
        require(f->published && !s->published());
    }
}
}  // namespace

int main() {
    positives();
    cuts();
    max_rollback();
    preflight();
    malformed();
    std::cout << "ZIP_CLEAN_RAW_V1_EXTRACT state=PASS positive=10 max_nodes=513 max_calls=2246 "
                 "unknown=22 known_refused=22 stop=21 rollback_cuts=20 max_rollback=1 preflight=27 malformed=18 "
                 "backend_memory=1 os=0 legacy=0 native=0 store=0\n";
}

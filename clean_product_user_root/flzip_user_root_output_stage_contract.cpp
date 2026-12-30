#include "flzip_user_root_output_stage.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace n = snap::native_adapter;
namespace create = flitzzip::clean_raw_v1_create;
namespace {
using snap::Byte;
using snap::Outcome;
using snap::Output;
using snap::View;
using C = create::Outcome;
using n::Leaf;
using n::OutputHold;
using n::OutputPhase;
constexpr std::uint64_t parent_raw = 1001U, stage_raw = 1002U, probe_raw = 1003U;
constexpr create::Identity parent_id{77U, 2U, 10U}, ancestor_id{77U, 2U, 11U};
constexpr create::Identity stage_id{77U, 2U, 12U}, foreign_id{77U, 2U, 13U};
constexpr std::string_view root_name = "Q:\\Output";
constexpr std::string_view final_name = "final.flzip";
constexpr std::string_view stage_name = "stage.tmp";
constexpr std::array<std::string_view, 2U> members{"a", "docs/note.txt"};
constexpr std::array<n::ForeignWitness, 3U> excluded{
    {{2001U, {77U, 3U, 20U}}, {2002U, {77U, 3U, 21U}}, {2003U, {77U, 3U, 22U}}}};
constexpr std::array<std::string_view, 52U> small_trace{{
    "admit.P",          "begin.P.pre",       "begin.F",          "begin.G",        "begin.N",
    "begin.S",          "begin.P.post",      "write.P.pre",      "write.S.pre",    "write.W0",
    "write.S.post",     "write.P.post",      "flush.P.pre",      "flush.S.pre",    "flush.L",
    "flush.S.post",     "flush.P.post",      "verify.P.pre",     "verify.S.pre",   "verify.Z",
    "verify.R0",        "verify.E",          "verify.S.post",    "verify.P.post",  "prepublish.P.pre",
    "prepublish.S.pre", "prepublish.Z",      "prepublish.R0",    "prepublish.E",   "prepublish.S.post",
    "prepublish.F",     "prepublish.P.post", "publish.P.pre",    "publish.S.pre",  "publish.F.pre",
    "publish.M",        "publish.T",         "publish.G",        "publish.P.post", "published.P.pre",
    "published.T.pre",  "published.G.pre",   "published.Z",      "published.R0",   "published.E",
    "published.T.post", "published.G.post",  "published.P.post", "close.P.pre",    "close.T",
    "close.C",          "close.P.post",
}};
std::size_t checks = 0U;
std::string_view case_name;
void require(bool ok, const char* detail) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "output stage fixture %.*s: %s\n", static_cast<int>(case_name.size()), case_name.data(),
                     detail);
        std::exit(1);
    }
}
Byte pattern(std::size_t i) noexcept {
    return static_cast<Byte>((37U * i + 19U * (i >> 8U) + 0x53U) & 255U);
}

enum class Fault {
    none,
    unknown,
    conflict,
    refused,
    short_write,
    mismatch,
    atomic_foreign,
    alias_raw,
    alias_id,
    absent_raw,
    held_zero,
    unknown_raw,
    invalid_extent,
    bad_mark_id,
    bad_mark_links,
    bad_mark_ads,
    bad_mark_reparse,
    bad_mark_name,
    bad_mark_acl,
    bad_mark_parent,
    bad_mark_attrs,
    bad_mark_time,
    over_count,
    bad_cursor,
    short_read,
    false_eof,
    extra_eof,
    no_progress,
    success_foreign_stage,
    refusal_renamed,
    refusal_same_id,
    create_refused_owner
};
struct Inject {
    std::string_view at;
    Fault fault{Fault::none};
};
struct Trace {
    std::array<char, 64U> body{};
    std::size_t size{};
    std::string_view view() const noexcept {
        return {body.data(), size};
    }
};
struct Fake final : n::OutputCalls {
    explicit Fake(Inject first_fault = {}, Inject second_fault = {}) noexcept
        : first(first_fault), second(second_fault) {}
    Inject first, second;
    n::ParentStable fixed{};
    std::array<Byte, snap::raw::max_complete> bytes{};
    std::array<Trace, n::output_call_cap> trace{};
    std::string_view group;
    std::size_t events{}, bad{}, p_count{}, s_count{}, t_count{}, f_count{}, g_count{}, w_count{}, r_count{};
    std::size_t extent{}, cursor{};
    std::int64_t parent_tick{20}, stage_tick{30};
    bool stage_live{}, probe_live{}, deleted{}, at_final{}, foreign_final{}, foreign_stage{}, closed_stage{};
    bool marked{}, readback_mutated{}, last_probe_final{};
    std::size_t rename_calls{}, erase_calls{}, stage_closes{}, probe_closes{};
    void set_group(std::string_view value) noexcept {
        group = value;
        p_count = s_count = t_count = f_count = g_count = w_count = r_count = 0U;
    }
    void setup() noexcept {
        fixed.identity = parent_id;
        fixed.parent = ancestor_id;
        fixed.created = 10;
        fixed.attributes = 0x10U;
        fixed.token[0] = Byte{1};
        fixed.security[0] = Byte{2};
        fixed.exact_name = fixed.ordinary = fixed.local_ntfs = fixed.no_reparse = fixed.case_insensitive =
            fixed.closed_streams = true;
    }
    Fault record(std::string_view code, std::string_view suffix = {}) noexcept {
        if (events == trace.size() || group.empty()) {
            ++bad;
            return Fault::unknown;
        }
        auto& next = trace[events++];
        const auto count =
            std::snprintf(next.body.data(), next.body.size(), "%.*s.%.*s%.*s", static_cast<int>(group.size()),
                          group.data(), static_cast<int>(code.size()), code.data(), static_cast<int>(suffix.size()),
                          suffix.data() == nullptr ? "" : suffix.data());
        if (count < 0 || static_cast<std::size_t>(count) >= next.body.size()) {
            ++bad;
            return Fault::unknown;
        }
        next.size = static_cast<std::size_t>(count);
        if (next.view() == first.at)
            return first.fault;
        if (next.view() == second.at)
            return second.fault;
        return Fault::none;
    }
    Fault indexed(const char* role, std::size_t index) noexcept {
        std::array<char, 20U> tag{};
        const int count = std::snprintf(tag.data(), tag.size(), "%s%zu", role, index);
        if (count < 0 || static_cast<std::size_t>(count) >= tag.size()) {
            ++bad;
            return Fault::unknown;
        }
        return record({tag.data(), static_cast<std::size_t>(count)});
    }
    bool check(bool ok) noexcept {
        if (!ok)
            ++bad;
        return ok;
    }
    static Outcome outcome(Fault f) noexcept {
        return f == Fault::unknown   ? Outcome::unknown
               : f == Fault::refused ? Outcome::known_refused
                                     : Outcome::known_ok;
    }

    n::ParentObservation parent(std::uint64_t raw, std::string_view exact) noexcept override {
        const auto count = p_count++;
        const auto f = record("P", group == "admit" ? "" : count == 0U ? ".pre" : ".post");
        if (!check(raw == parent_raw && exact == root_name) || f == Fault::unknown)
            return {};
        auto observed = fixed;
        if (f == Fault::bad_mark_parent)
            observed.parent = foreign_id;
        return {outcome(f), {observed, parent_tick, parent_tick + 1}};
    }
    n::ProbeReply probe(std::uint64_t raw, Leaf leaf, std::string_view exact) noexcept override {
        const bool final = leaf == Leaf::final;
        last_probe_final = final;
        const auto count = final ? f_count++ : g_count++;
        auto suffix = group == "publish" && final      ? (count == 0U ? ".pre" : ".post")
                      : group == "published" && !final ? (count == 0U ? ".pre" : ".post")
                                                       : "";
        const auto f = record(final ? "F" : "G", suffix);
        if (!check(raw == parent_raw && exact == (final ? final_name : stage_name) && !probe_live))
            return {};
        if (f == Fault::unknown)
            return {};
        if (f == Fault::unknown_raw) {
            probe_live = true;
            return {n::ProbeShape::unknown, probe_raw, {}, false};
        }
        if (f == Fault::absent_raw) {
            probe_live = true;
            return {n::ProbeShape::absent, probe_raw, {}, true};
        }
        if (f == Fault::held_zero)
            return {n::ProbeShape::held_conflict, 0U, foreign_id, true};
        if (f == Fault::alias_raw)
            return {n::ProbeShape::held_conflict, parent_raw, foreign_id, true};
        if (f == Fault::alias_id)
            return {n::ProbeShape::held_conflict, probe_raw, excluded[0].identity, true};
        if (f == Fault::refusal_same_id)
            return {n::ProbeShape::held_conflict, probe_raw, stage_id, true};
        if (f == Fault::conflict || (final ? foreign_final : foreign_stage)) {
            probe_live = true;
            return {n::ProbeShape::held_conflict, probe_raw, foreign_id, true};
        }
        return {n::ProbeShape::absent, 0U, {}, true};
    }
    Outcome close_probe(std::uint64_t raw) noexcept override {
        const auto f =
            record("H", group == "publish" ? (last_probe_final ? (f_count == 1U ? ".pre" : ".post") : ".stage") : "");
        if (!check(raw == probe_raw && probe_live))
            return Outcome::unknown;
        if (f != Fault::none)
            return outcome(f);
        probe_live = false;
        ++probe_closes;
        return Outcome::known_ok;
    }
    n::NewStage create_new(std::uint64_t raw, std::string_view exact) noexcept override {
        const auto f = record("N");
        if (!check(raw == parent_raw && exact == stage_name && !stage_live))
            return {};
        if (f == Fault::refused)
            return {Outcome::known_refused, 0U, {}};
        stage_live = true;
        ++parent_tick;
        if (f == Fault::unknown)
            return {Outcome::unknown, stage_raw, {}};
        if (f == Fault::create_refused_owner)
            return {Outcome::known_refused, stage_raw, stage_id};
        if (f == Fault::alias_raw)
            return {Outcome::known_ok, parent_raw, stage_id};
        if (f == Fault::alias_id)
            return {Outcome::known_ok, stage_raw, excluded[0].identity};
        return {Outcome::known_ok, stage_raw, stage_id};
    }
    n::StageObservation stage(std::uint64_t raw, Leaf leaf, std::string_view exact) noexcept override {
        const bool final = leaf == Leaf::final;
        const auto count = final ? t_count++ : s_count++;
        const auto suffix = group == "begin" || group == "erase" || group == "close" || (group == "publish" && final)
                                ? ""
                            : count == 0U ? ".pre"
                                          : ".post";
        const auto f = record(final ? "T" : "S", suffix);
        if (!check(raw == stage_raw && stage_live && !marked && exact == (final ? final_name : stage_name)))
            return {};
        if (f == Fault::unknown)
            return {};
        n::StageMark m;
        m.identity = stage_id;
        m.parent = parent_id;
        m.extent = m.stream_extent = extent;
        m.created = 25;
        m.written = stage_tick;
        m.changed = stage_tick + 1;
        m.attributes = 0x20U;
        m.links = 1U;
        m.leaf = at_final ? Leaf::final : Leaf::staging;
        m.exact_name = m.ordinary = m.local_ntfs = m.no_reparse = m.closed_unnamed = m.private_stage_acl = true;
        if (f == Fault::invalid_extent)
            ++m.extent;
        if (f == Fault::bad_mark_id)
            m.identity = foreign_id;
        if (f == Fault::bad_mark_links)
            m.links = 2U;
        if (f == Fault::bad_mark_ads)
            m.closed_unnamed = false;
        if (f == Fault::bad_mark_reparse)
            m.no_reparse = false;
        if (f == Fault::bad_mark_name)
            m.exact_name = false;
        if (f == Fault::bad_mark_acl)
            m.private_stage_acl = false;
        if (f == Fault::bad_mark_parent)
            m.parent = ancestor_id;
        if (f == Fault::bad_mark_attrs)
            m.attributes = 0x400U;
        if (f == Fault::bad_mark_time)
            m.changed = -1;
        return {outcome(f), m};
    }
    n::OutputIo write(std::uint64_t raw, std::uint64_t offset, View data) noexcept override {
        const auto f = indexed("W", w_count++);
        if (!check(raw == stage_raw && stage_live && !at_final && !marked && offset == extent &&
                   data.size() <= bytes.size() - extent))
            return {};
        if (f == Fault::unknown)
            return {};
        if (f == Fault::over_count)
            return {Outcome::known_ok, offset, offset + data.size() + 1U, data.size() + 1U, false};
        if (f == Fault::bad_cursor)
            return {Outcome::known_ok, offset + 1U, offset + data.size(), data.size(), false};
        const auto amount = f == Fault::short_write ? data.size() / 2U : data.size();
        std::copy_n(data.data(), amount, bytes.data() + extent);
        extent += amount;
        cursor = extent;
        ++stage_tick;
        return {outcome(f), offset, extent, amount, false};
    }
    Outcome flush(std::uint64_t raw) noexcept override {
        const auto f = record("L");
        if (!check(raw == stage_raw && stage_live && !at_final && !marked))
            return Outcome::unknown;
        if (f == Fault::none)
            ++stage_tick;
        return outcome(f);
    }
    n::OutputPosition seek_zero(std::uint64_t raw) noexcept override {
        const auto f = record("Z");
        if (!check(raw == stage_raw && stage_live && !marked))
            return {};
        if (f == Fault::unknown)
            return {};
        cursor = 0U;
        return {outcome(f), f == Fault::bad_cursor ? 1U : 0U};
    }
    n::OutputIo read(std::uint64_t raw, std::uint64_t offset, Output data) noexcept override {
        const bool eof = cursor == extent;
        const auto f = eof ? record("E") : indexed("R", r_count++);
        if (!check(raw == stage_raw && stage_live && !marked && cursor == offset && cursor <= extent &&
                   (eof ? data.size() == 1U : data.size() <= extent - cursor)))
            return {};
        if (f == Fault::unknown)
            return {};
        if (eof) {
            if (f == Fault::extra_eof) {
                data[0] = Byte{1};
                return {Outcome::known_ok, offset, offset + 1U, 1U, false};
            }
            return {outcome(f), offset, offset, 0U, f != Fault::false_eof};
        }
        if (f == Fault::bad_cursor)
            return {Outcome::known_ok, offset + 1U, offset + data.size(), data.size(), false};
        if (f == Fault::over_count)
            return {Outcome::known_ok, offset, offset + data.size() + 1U, data.size() + 1U, false};
        if (f == Fault::mismatch) {
            bytes[cursor] ^= Byte{1};
            readback_mutated = true;
        }
        const auto amount = f == Fault::short_read ? data.size() - 1U : f == Fault::no_progress ? 0U : data.size();
        std::copy_n(bytes.data() + cursor, amount, data.data());
        cursor += amount;
        return {outcome(f), offset, cursor, amount, f == Fault::false_eof};
    }
    Outcome rename_no_replace(std::uint64_t parent_handle, std::uint64_t raw,
                              std::string_view exact) noexcept override {
        const auto f = record("M");
        if (!check(parent_handle == parent_raw && raw == stage_raw && stage_live && !at_final && !marked &&
                   exact == final_name))
            return Outcome::unknown;
        ++rename_calls;
        if (f == Fault::unknown)
            return Outcome::unknown;
        if (f == Fault::refused)
            return Outcome::known_refused;
        if (f == Fault::atomic_foreign) {
            foreign_final = true;
            return Outcome::known_refused;
        }
        if (f == Fault::refusal_renamed) {
            at_final = true;
            ++stage_tick;
            ++parent_tick;
            return Outcome::known_refused;
        }
        at_final = true;
        ++stage_tick;
        ++parent_tick;
        if (f == Fault::success_foreign_stage)
            foreign_stage = true;
        return Outcome::known_ok;
    }
    Outcome mark_delete(std::uint64_t raw) noexcept override {
        const auto f = record("D");
        if (!check(raw == stage_raw && stage_live && !at_final && !marked))
            return Outcome::unknown;
        ++erase_calls;
        if (f == Fault::none) {
            marked = true;
            deleted = true;
            ++parent_tick;
        }
        return outcome(f);
    }
    Outcome close_stage(std::uint64_t raw) noexcept override {
        const auto f = record("C");
        if (!check(raw == stage_raw && stage_live && (at_final || marked)))
            return Outcome::unknown;
        if (f != Fault::none)
            return outcome(f);
        stage_live = false;
        closed_stage = true;
        ++stage_closes;
        return Outcome::known_ok;
    }
};

enum class Result {
    committed,
    begin_refused,
    known_abort,
    abort_incomplete,
    input,
    unknown,
    publication_unknown,
    published_integrity_unknown,
    published_close_unknown
};
struct OutcomeTrace {
    Result result{Result::unknown};
    n::OutputReceipt receipt;
};
Result unknown_code(const n::OutputReceipt& r) noexcept {
    switch (r.hold) {
    case OutputHold::publication:
        return Result::publication_unknown;
    case OutputHold::published_integrity:
        return Result::published_integrity_unknown;
    case OutputHold::published_close:
        return Result::published_close_unknown;
    default:
        return Result::unknown;
    }
}
Result rollback(n::OutputStageBridge& bridge, Fake& fake, const create::Parent& parent,
                const create::Owner& owner) noexcept {
    fake.set_group("erase");
    const auto erased = bridge.erase_staging(parent, owner);
    if (erased == C::known_refused)
        return Result::abort_incomplete;
    if (erased != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("close-delete");
    if (bridge.close_staging(owner) != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("absent");
    const auto absent = bridge.verify_absent(parent, owner);
    if (absent == C::known_ok)
        return Result::known_abort;
    if (absent == C::known_refused)
        return Result::abort_incomplete;
    return unknown_code(bridge.receipt());
}
Result drive(n::OutputStageBridge& bridge, Fake& fake, View archive) noexcept {
    fake.set_group("admit");
    const auto parent = bridge.admit();
    if (parent.lease == 0U)
        return bridge.receipt().phase == OutputPhase::input ? Result::input : unknown_code(bridge.receipt());
    create::Owner owner{};
    fake.set_group("begin");
    const auto created = bridge.begin_staging(parent, final_name, owner);
    if (created == C::known_refused)
        return Result::begin_refused;
    if (created != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("write");
    const auto wrote = bridge.write_once(owner, archive);
    if (wrote.outcome == C::known_refused)
        return rollback(bridge, fake, parent, owner);
    if (wrote.outcome != C::known_ok || wrote.count != archive.size())
        return unknown_code(bridge.receipt());
    fake.set_group("flush");
    const auto flushed = bridge.flush(owner);
    if (flushed == C::known_refused)
        return rollback(bridge, fake, parent, owner);
    if (flushed != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("verify");
    const auto verified = bridge.verify_staging(owner, archive);
    if (verified == C::known_refused)
        return rollback(bridge, fake, parent, owner);
    if (verified != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("prepublish");
    const auto prepared = bridge.prepublish(parent, owner, final_name, archive);
    if (prepared == C::known_refused)
        return rollback(bridge, fake, parent, owner);
    if (prepared != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("publish");
    const auto published = bridge.publish_no_replace(parent, owner, final_name);
    if (published.outcome == C::known_refused && !published.final_matches && !published.staging_absent &&
        published.staging_unchanged)
        return rollback(bridge, fake, parent, owner);
    if (published.outcome != C::known_ok || !published.final_matches || !published.staging_absent ||
        published.staging_unchanged)
        return unknown_code(bridge.receipt());
    fake.set_group("published");
    if (bridge.verify_published(parent, owner, final_name, archive) != C::known_ok)
        return unknown_code(bridge.receipt());
    fake.set_group("close");
    if (bridge.close_staging(owner) != C::known_ok)
        return unknown_code(bridge.receipt());
    return Result::committed;
}
struct Run {
    std::unique_ptr<Fake> fake;
    std::unique_ptr<snap::Plan> plan;
    std::atomic_bool stop{false};
    n::OutputAuthority authority;
    std::unique_ptr<n::OutputStageBridge> bridge;
    std::vector<Byte> archive;
    explicit Run(std::size_t extent, Inject first = {}, Inject second = {})
        : fake(std::make_unique<Fake>(first, second)), plan(std::make_unique<snap::Plan>()), archive(extent) {
        require(snap::make_plan({"Q:\\Input", root_name, final_name, stage_name, members}, *plan, stop) ==
                    snap::PlanStatus::ok,
                "original invented Plan");
        fake->setup();
        authority.logical = {parent_id, n::output_parent_lease, true, true, true};
        authority.raw = parent_raw;
        authority.exact_path = root_name;
        authority.expected = fake->fixed;
        authority.excluded = excluded;
        authority.call_storage = std::as_bytes(std::span<const Fake>(fake.get(), 1U));
        authority.writable_lease = authority.atomic_no_replace = authority.qualified_private = true;
        for (std::size_t i = 0U; i < archive.size(); ++i)
            archive[i] = pattern(i);
        bridge = std::make_unique<n::OutputStageBridge>(*plan, authority, *fake);
    }
    Result execute() noexcept {
        return drive(*bridge, *fake, archive);
    }
    void terminal_repeat() {
        const auto prior = bridge->receipt();
        const auto calls = fake->events;
        create::Owner empty{};
        require(bridge->admit().lease == 0U &&
                    bridge->begin_staging(authority.logical, final_name, empty) != C::known_ok &&
                    bridge->erase_staging(authority.logical, {stage_id, n::output_stage_token}) != C::known_ok &&
                    bridge->close_staging({stage_id, n::output_stage_token}) != C::known_ok &&
                    bridge->verify_absent(authority.logical, {stage_id, n::output_stage_token}) != C::known_ok &&
                    fake->events == calls && bridge->receipt() == prior && fake->bad == 0U,
                "terminal no successor");
    }
};
void trace_equal(const Fake& fake, std::span<const std::string_view> expected) {
    require(fake.events == expected.size(), "trace extent");
    for (std::size_t i = 0U; i < expected.size(); ++i)
        require(fake.trace[i].view() == expected[i], "trace token");
}
std::vector<std::string_view> prefix(std::string_view at) {
    std::vector<std::string_view> out;
    for (const auto op : small_trace) {
        out.push_back(op);
        if (op == at)
            return out;
    }
    require(false, "frozen op absent");
    return {};
}
constexpr std::array<std::string_view, 9U> rollback_trace{"erase.P.pre",        "erase.S",        "erase.D",
                                                          "close-delete.P.pre", "close-delete.C", "close-delete.P.post",
                                                          "absent.P.pre",       "absent.G",       "absent.P.post"};
void append_rollback(std::vector<std::string_view>& t) {
    t.insert(t.end(), rollback_trace.begin(), rollback_trace.end());
}

void append_csv(std::vector<std::string_view>& out, std::string_view list) {
    while (!list.empty()) {
        const auto i = list.find(',');
        out.push_back(list.substr(0U, i));
        if (i == std::string_view::npos)
            break;
        list.remove_prefix(i + 1U);
    }
}
void success(std::size_t extent) {
    case_name = "bounded successful publication";
    Run run(extent);
    require(run.execute() == Result::committed, "committed fake");
    const auto r = run.bridge->receipt();
    const auto chunks = (extent + snap::scratch_bytes - 1U) / snap::scratch_bytes;
    const auto blocks = (extent + 9U + 63U) / 64U;
    require(r.phase == OutputPhase::closed_published && r.hold == OutputHold::none && !r.sticky_unknown &&
                r.published_known && r.stage_closed && !r.stage_retained && !r.stage_reserved && !r.probe_reserved &&
                !r.probe_retained && !r.stage_close_pending && !r.probe_close_pending && !r.delete_entered,
            "known final lifecycle");
    require(r.semantic_calls == 4U * chunks + 48U && r.hash_blocks == 4U * blocks && r.cold_passes == 3U &&
                r.written == extent && r.semantic_calls <= n::output_call_cap,
            "complete price and count");
    require(run.fake->rename_calls == 1U && run.fake->erase_calls == 0U && run.fake->stage_closes == 1U &&
                run.fake->bad == 0U && run.fake->at_final && !run.fake->stage_live && run.fake->extent == extent &&
                std::equal(run.archive.begin(), run.archive.end(), run.fake->bytes.begin()),
            "complete exact final body");
    std::vector<std::string> expanded;
    for (const auto op : small_trace) {
        if (op.ends_with(".W0") || op.ends_with(".R0")) {
            for (std::size_t i = 0U; i < chunks; ++i)
                expanded.push_back(std::string(op.substr(0U, op.size() - 1U)) + std::to_string(i));
        } else
            expanded.emplace_back(op);
    }
    require(expanded.size() == run.fake->events, "expanded frozen trace length");
    for (std::size_t i = 0U; i < expanded.size(); ++i)
        require(run.fake->trace[i].view() == expanded[i], "expanded frozen trace");
    run.terminal_repeat();
}
struct UnknownExpected {
    Result result;
    std::string_view stage;
    bool probe_reserved, published;
};
constexpr std::array<UnknownExpected, 52U> unknown_expected{{
    {Result::unknown, "empty", false, false},
    {Result::unknown, "empty", false, false},
    {Result::unknown, "empty", true, false},
    {Result::unknown, "empty", true, false},
    {Result::unknown, "reserved_unknown", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", true, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", false, false},
    {Result::unknown, "retained", true, false},
    {Result::publication_unknown, "retained", false, false},
    {Result::publication_unknown, "retained", false, false},
    {Result::publication_unknown, "retained", true, false},
    {Result::publication_unknown, "retained", false, false},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_integrity_unknown, "retained", true, true},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_integrity_unknown, "retained", true, true},
    {Result::published_integrity_unknown, "retained", false, true},
    {Result::published_close_unknown, "retained", false, true},
    {Result::published_close_unknown, "retained", false, true},
    {Result::published_close_unknown, "close_unknown", false, true},
    {Result::published_close_unknown, "known_closed", false, true},
}};
void unknown_controls() {
    for (std::size_t i = 0U; i < small_trace.size(); ++i) {
        case_name = small_trace[i];
        Run run(72U, {small_trace[i], Fault::unknown});
        const auto actual = run.execute();
        const auto r = run.bridge->receipt();
        const auto& want = unknown_expected[i];
        require(actual == want.result && r.sticky_unknown && r.phase == OutputPhase::unknown &&
                    r.semantic_calls == i + 1U && r.probe_reserved == want.probe_reserved &&
                    r.published_known == want.published,
                "typed individual unknown terminal");
        if (want.stage == "empty")
            require(!r.stage_retained && !r.stage_reserved && !r.stage_closed, "not acquired");
        else if (want.stage == "reserved_unknown")
            require(r.stage_reserved && r.stage_retained && !r.stage_closed, "reserved open");
        else if (want.stage == "close_unknown")
            require(r.stage_retained && r.stage_close_pending && !r.stage_closed, "unknown close");
        else if (want.stage == "known_closed")
            require(!r.stage_retained && r.stage_closed && !r.stage_close_pending, "known closed");
        else
            require(want.stage == "retained" && r.stage_retained && !r.stage_closed, "held quarantine");
        require(run.fake->erase_calls == 0U && run.fake->bad == 0U, "no erase after unknown");
        trace_equal(*run.fake, std::span<const std::string_view>(small_trace).first(i + 1U));
        run.terminal_repeat();
    }
}
struct KnownCase {
    std::string_view label, at;
    Fault fault;
    Result result;
    std::string_view tail;
};
constexpr std::array<KnownCase, 12U> known_cases{{
    {"final-conflict-before-create", "begin.F", Fault::conflict, Result::begin_refused, "begin.H,begin.P.post"},
    {"stage-conflict-before-create", "begin.G", Fault::conflict, Result::begin_refused, "begin.H,begin.P.post"},
    {"new-exclusive-known-refusal", "begin.N", Fault::refused, Result::begin_refused, "begin.P.post"},
    {"write-known-short", "write.W0", Fault::short_write, Result::known_abort,
     "write.S.post,write.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,"
     "absent.P.pre,absent.G,absent.P.post"},
    {"flush-known-refused", "flush.L", Fault::refused, Result::known_abort,
     "flush.S.post,flush.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,"
     "absent.P.pre,absent.G,absent.P.post"},
    {"cold-data-mismatch", "verify.R0", Fault::mismatch, Result::known_abort,
     "verify.E,verify.S.post,verify.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete."
     "P.post,absent.P.pre,absent.G,absent.P.post"},
    {"prepublish-data-mismatch", "prepublish.R0", Fault::mismatch, Result::known_abort,
     "prepublish.E,prepublish.S.post,prepublish.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,"
     "close-delete.P.post,absent.P.pre,absent.G,absent.P.post"},
    {"prepublish-known-final-conflict", "prepublish.F", Fault::conflict, Result::known_abort,
     "prepublish.H,prepublish.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,"
     "absent.P.pre,absent.G,absent.P.post"},
    {"publish-known-preprobe-conflict", "publish.F.pre", Fault::conflict, Result::known_abort,
     "publish.H.pre,publish.S.post,publish.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-"
     "delete.P.post,absent.P.pre,absent.G,absent.P.post"},
    {"atomic-known-refused-final-absent", "publish.M", Fault::refused, Result::known_abort,
     "publish.S.post,publish.F.post,publish.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-"
     "delete.P.post,absent.P.pre,absent.G,absent.P.post"},
    {"atomic-known-refused-final-foreign", "publish.M", Fault::atomic_foreign, Result::known_abort,
     "publish.S.post,publish.F.post,publish.H.post,publish.P.post,erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-"
     "delete.C,close-delete.P.post,absent.P.pre,absent.G,absent.P.post"},
    {"postpublish-byte-mismatch", "published.R0", Fault::mismatch, Result::published_integrity_unknown,
     "published.E,published.T.post,published.G.post,published.P.post"},
}};
void known_controls() {
    for (const auto& item : known_cases) {
        case_name = item.label;
        Run run(72U, {item.at, item.fault});
        require(run.execute() == item.result, "typed known/refusal result");
        auto expected = prefix(item.at);
        append_csv(expected, item.tail);
        trace_equal(*run.fake, expected);
        const auto r = run.bridge->receipt();
        if (item.result == Result::known_abort)
            require(r.phase == OutputPhase::absent && r.stage_closed && !r.stage_retained && !r.published_known &&
                        !r.sticky_unknown && run.fake->erase_calls == 1U && run.fake->stage_closes == 1U,
                    "exact known rollback");
        else if (item.result == Result::begin_refused)
            require(r.phase == OutputPhase::known_refused && !r.stage_retained && !r.stage_reserved &&
                        !r.stage_closed && !r.sticky_unknown && run.fake->erase_calls == 0U &&
                        run.fake->stage_closes == 0U,
                    "no acquired stage");
        else
            require(r.phase == OutputPhase::unknown && r.published_known && r.stage_retained &&
                        r.hold == OutputHold::published_integrity && run.fake->erase_calls == 0U &&
                        run.fake->stage_closes == 0U,
                    "published mismatch retained");
        run.terminal_repeat();
    }
}
struct CleanupCase {
    std::string_view at;
    Fault fault;
    Result result;
    std::string_view tail;
};
constexpr std::array<CleanupCase, 10U> cleanup_cases{{
    {"erase.D", Fault::refused, Result::abort_incomplete, "erase.P.pre,erase.S,erase.D"},
    {"erase.D", Fault::unknown, Result::unknown, "erase.P.pre,erase.S,erase.D"},
    {"close-delete.P.pre", Fault::unknown, Result::unknown, "erase.P.pre,erase.S,erase.D,close-delete.P.pre"},
    {"close-delete.C", Fault::refused, Result::unknown,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C"},
    {"close-delete.C", Fault::unknown, Result::unknown,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C"},
    {"close-delete.P.post", Fault::unknown, Result::unknown,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post"},
    {"absent.P.pre", Fault::unknown, Result::unknown,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,absent.P.pre"},
    {"absent.G", Fault::unknown, Result::unknown,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,absent.P.pre,absent.G"},
    {"absent.P.post", Fault::unknown, Result::unknown,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,absent.P.pre,absent.G,absent.P."
     "post"},
    {"absent.G", Fault::conflict, Result::abort_incomplete,
     "erase.P.pre,erase.S,erase.D,close-delete.P.pre,close-delete.C,close-delete.P.post,absent.P.pre,absent.G,absent.H,"
     "absent.P.post"},
}};
void cleanup_controls() {
    for (const auto& item : cleanup_cases) {
        case_name = item.at;
        Run run(72U, {"write.W0", Fault::short_write}, {item.at, item.fault});
        require(run.execute() == item.result, "cleanup typed terminal");
        auto expected = prefix("write.W0");
        expected.push_back("write.S.post");
        expected.push_back("write.P.post");
        append_csv(expected, item.tail);
        trace_equal(*run.fake, expected);
        const auto r = run.bridge->receipt();
        require(!r.published_known && run.fake->rename_calls == 0U && run.fake->erase_calls <= 1U &&
                    run.fake->stage_closes <= 1U && run.fake->bad == 0U,
                "one erase/close, no publication");
        run.terminal_repeat();
    }
}
struct ShortCause {
    std::string_view at;
    Fault fault;
};
constexpr std::array<ShortCause, 23U> directed_unknown{
    {{"begin.F", Fault::unknown_raw},      {"begin.F", Fault::absent_raw},     {"begin.F", Fault::held_zero},
     {"begin.F", Fault::alias_raw},        {"begin.F", Fault::alias_id},       {"begin.N", Fault::create_refused_owner},
     {"begin.N", Fault::alias_raw},        {"begin.N", Fault::alias_id},       {"begin.S", Fault::invalid_extent},
     {"begin.S", Fault::bad_mark_id},      {"begin.S", Fault::bad_mark_links}, {"begin.S", Fault::bad_mark_ads},
     {"begin.S", Fault::bad_mark_reparse}, {"begin.S", Fault::bad_mark_name},  {"begin.S", Fault::bad_mark_acl},
     {"begin.S", Fault::bad_mark_parent},  {"begin.S", Fault::bad_mark_attrs}, {"begin.S", Fault::bad_mark_time},
     {"write.W0", Fault::over_count},      {"write.W0", Fault::bad_cursor},    {"verify.R0", Fault::short_read},
     {"verify.R0", Fault::no_progress},    {"verify.E", Fault::extra_eof}}};
void directed_controls() {
    for (const auto& item : directed_unknown) {
        case_name = item.at;
        Run run(72U, {item.at, item.fault});
        require(run.execute() == Result::unknown, "malformed known/raw refused unknown");
        auto expected = prefix(item.at);
        trace_equal(*run.fake, expected);
        require(run.bridge->receipt().sticky_unknown && run.fake->erase_calls == 0U && run.fake->rename_calls == 0U,
                "no unintended close/erase/rename");
        run.terminal_repeat();
    }
    for (const auto& item : std::array<ShortCause, 3U>{
             {{"verify.Z", Fault::bad_cursor}, {"verify.R0", Fault::false_eof}, {"verify.E", Fault::false_eof}}}) {
        case_name = item.at;
        Run run(72U, {item.at, item.fault});
        require(run.execute() == Result::unknown, "strict seek/eof");
        auto expected = prefix(item.at);
        trace_equal(*run.fake, expected);
        run.terminal_repeat();
    }
    {
        case_name = "known foreign probe close uncertainty";
        Run run(72U, {"begin.F", Fault::conflict}, {"begin.H", Fault::unknown});
        require(run.execute() == Result::unknown, "probe close unknown");
        auto expected = prefix("begin.F");
        expected.push_back("begin.H");
        trace_equal(*run.fake, expected);
        require(run.bridge->receipt().probe_retained && run.bridge->receipt().probe_close_pending &&
                    !run.bridge->receipt().stage_retained,
                "only probe retained");
        run.terminal_repeat();
    }
    {
        case_name = "refused rename cannot prove unchanged staging";
        Run run(72U, {"publish.M", Fault::refusal_renamed});
        require(run.execute() == Result::publication_unknown, "contradictory rename refusal");
        auto expected = prefix("publish.M");
        expected.push_back("publish.S.post");
        trace_equal(*run.fake, expected);
        require(run.bridge->receipt().stage_retained && run.fake->erase_calls == 0U, "never erase");
        run.terminal_repeat();
    }
    {
        case_name = "refused rename final same identity";
        Run run(72U, {"publish.M", Fault::refused}, {"publish.F.post", Fault::refusal_same_id});
        require(run.execute() == Result::publication_unknown, "refused rename final exact owner ambiguity");
        auto expected = prefix("publish.M");
        expected.push_back("publish.S.post");
        expected.push_back("publish.F.post");
        trace_equal(*run.fake, expected);
        require(run.bridge->receipt().probe_reserved && run.bridge->receipt().probe_retained &&
                    run.bridge->receipt().stage_retained && run.fake->erase_calls == 0U,
                "hold both");
        run.terminal_repeat();
    }
    {
        case_name = "known rename with new foreign staging occupancy";
        Run run(72U, {"publish.M", Fault::success_foreign_stage});
        require(run.execute() == Result::publication_unknown, "staging absence not proved");
        auto expected = prefix("publish.G");
        expected.push_back("publish.H.stage");
        trace_equal(*run.fake, expected);
        require(run.fake->probe_closes == 1U && run.fake->erase_calls == 0U && run.bridge->receipt().stage_retained,
                "known foreign close only");
        run.terminal_repeat();
    }
    {
        case_name = "known rename wrong held final mark";
        Run run(72U, {"publish.T", Fault::bad_mark_id});
        require(run.execute() == Result::publication_unknown, "wrong held final");
        auto expected = prefix("publish.T");
        trace_equal(*run.fake, expected);
        run.terminal_repeat();
    }
    {
        case_name = "published close refusal";
        Run run(72U, {"close.C", Fault::refused});
        require(run.execute() == Result::published_close_unknown, "known close not established");
        auto expected = prefix("close.C");
        trace_equal(*run.fake, expected);
        require(run.bridge->receipt().stage_close_pending && run.bridge->receipt().stage_retained &&
                    run.fake->erase_calls == 0U,
                "published owner retained");
        run.terminal_repeat();
    }
    for (const auto extent : std::array<std::size_t, 2U>{71U, snap::raw::max_complete + 1U}) {
        case_name = "extent refusal before write";
        Run run(extent);
        require(run.execute() == Result::known_abort, "bounded archive extent admission");
        auto expected = prefix("begin.P.post");
        append_rollback(expected);
        trace_equal(*run.fake, expected);
        require(run.bridge->receipt().written == 0U && run.bridge->receipt().hash_blocks == 0U,
                "no archive write or hash");
        run.terminal_repeat();
    }
    {
        case_name = "separate authority required";
        Run run(72U);
        run.authority.writable_lease = false;
        require(run.execute() == Result::input && run.fake->events == 0U, "no read-only parent promotion");
        run.terminal_repeat();
    }
    static_assert(sizeof(n::OutputCalls) > 1U);
    for (const bool prefix_part : std::array<bool, 2U>{true, false}) {
        case_name = prefix_part ? "partial base call storage prefix" : "partial base call storage suffix";
        Run run(72U);
        const auto& call_base = static_cast<const n::OutputCalls&>(*run.fake);
        const auto base = std::as_bytes(std::span<const n::OutputCalls>(&call_base, 1U));
        run.authority.call_storage = prefix_part ? base.first(base.size() - 1U) : base.last(base.size() - 1U);
        require(run.execute() == Result::input && run.fake->events == 0U &&
                    run.bridge->receipt() == n::OutputReceipt{OutputPhase::input},
                "entire base call storage must be contained");
        run.terminal_repeat();
    }
    {
        case_name = "wrong actual parent stable mark";
        Run run(72U, {"admit.P", Fault::bad_mark_parent});
        require(run.execute() == Result::unknown && run.fake->events == 1U, "same held parent required");
        run.terminal_repeat();
    }
    {
        case_name = "alias caller borrowed view";
        Run run(72U);
        run.fake->set_group("admit");
        const auto parent = run.bridge->admit();
        create::Owner owner{};
        run.fake->set_group("begin");
        require(run.bridge->begin_staging(parent, final_name, owner) == C::known_ok, "known stage before alias");
        const auto before = run.bridge->receipt();
        const auto calls = run.fake->events;
        const auto aliased = std::as_bytes(std::span<const n::OutputStageBridge>(run.bridge.get(), 1U));
        run.fake->set_group("write");
        require(run.bridge->write_once(owner, aliased.first(72U)).outcome == C::unknown &&
                    run.bridge->receipt() == before && run.fake->events == calls,
                "nonmutating out-of-contract refusal caller retains bridge");
        // No successor on out-of-contract alias by explicit caller contract.
    }
}
}  // namespace
int main() {
    for (const auto extent : std::array<std::size_t, 5U>{72U, 4095U, 4096U, 4097U, snap::raw::max_complete})
        success(extent);
    unknown_controls();
    known_controls();
    cleanup_controls();
    directed_controls();
    std::printf("ZIP_OUTPUT_STAGE_BRIDGE_R0 positive=5 unknown=52 known=12 cleanup=10 directed=39 checks=%zu "
                "native=NOT_RUN user=NOT_READ output=NOT_RUN\n",
                checks);
    return 0;
}

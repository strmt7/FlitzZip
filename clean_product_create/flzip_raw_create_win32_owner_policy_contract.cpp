// Independent synthetic raw owner/receipt fixture. No Windows/native calls.
#include "flzip_raw_create_win32_owner_policy.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <span>
#include <string_view>

namespace {
namespace c = flitzzip::clean_raw_v1_create;
namespace n = c::native_shape;
namespace p = n::win32_policy;
using c::Identity;
using c::Outcome;
using n::Evidence;
using n::Handle;
using n::Kind;
constexpr Identity root_source{7U, 1U, 1U};
constexpr Identity root_dest{7U, 2U, 2U};
constexpr Identity source_id{7U, 3U, 3U};
constexpr Identity stage_id{7U, 4U, 4U};
constexpr Identity foreign_id{7U, 5U, 5U};
constexpr c::Parent source{root_source, 10U, true, true, false};
constexpr c::Parent destination{root_dest, 20U, true, true, true};
constexpr Handle source_raw = 100U;
constexpr Handle stage_raw = 200U;
constexpr Handle probe_raw = 5000U;
constexpr p::OpenReceipt opened{0U, 0U, p::info_opened};
constexpr p::OpenReceipt created{0U, 0U, p::info_created};
constexpr p::OpenReceipt missing{p::status_missing, p::status_missing, 0U};
constexpr p::OpenReceipt collision{p::status_collision, p::status_collision, 0U};
constexpr std::string_view stage_name = "stage.tmp";
constexpr std::string_view final_name = "final.flzip";

std::size_t checks{};
bool good{true};
void expect(bool v, const char* label) {
    ++checks;
    if (!v) {
        good = false;
        std::cerr << "policy control failed: " << label << '\n';
    }
}
Evidence regular(Identity id, std::size_t size) {
    return {id, Kind::regular, size, 1U, true, true, true};
}
Evidence directory(Identity id) {
    return {id, Kind::directory, 0U, 1U, true, true, true};
}
struct Case {
    std::unique_ptr<n::Plan> plan;
    std::unique_ptr<p::Policy> policy;
    bool started{};
    Case() : plan(std::make_unique<n::Plan>()) {
        const std::array<c::ExpectedSource, 1U> roster{{{"A.bin", 4U, source_id}}};
        started = plan->admit(roster, {}, source, destination, stage_name, final_name);
        policy = std::make_unique<p::Policy>(*plan);
    }
    p::Policy& get() const {
        return *policy;
    }
};
bool present_probe(p::Policy& x, Handle parent, std::string_view name, const Evidence& e, Handle raw = probe_raw) {
    if (!x.reserve_probe(parent, name) || x.capture_probe(raw, opened) != Outcome::known_ok ||
        !x.seal_probe(e, true, true) || !x.begin_probe_close() || !x.finish_probe_close(true))
        return false;
    const auto got = x.finish_probe();
    return got.outcome == Outcome::known_ok && got.present && got.evidence == e;
}
bool absent_probe(p::Policy& x, Handle parent, std::string_view name) {
    if (!x.reserve_probe(parent, name) || x.capture_probe(0U, missing) != Outcome::known_ok ||
        !x.seal_probe({}, true, true))
        return false;
    const auto got = x.finish_probe();
    return got.outcome == Outcome::known_ok && !got.present && got.evidence == Evidence{};
}
bool open_source(Case& a) {
    auto& x = a.get();
    return a.started && x.admitted() && x.reserve_source(source.lease, "A.bin", Kind::regular) &&
           x.capture_acquisition(source_raw, opened) == Outcome::known_ok &&
           x.admit_acquisition(regular(source_id, 4U)) &&
           present_probe(x, source.lease, "A.bin", regular(source_id, 4U));
}
bool read_once(p::Policy& x, Handle h, std::size_t extent) {
    for (std::size_t at = 0U; at < extent;) {
        const auto amount = std::min(n::chunk_bytes, extent - at);
        if (!x.begin_read(h, at, amount))
            return false;
        const auto got = x.finish_read(true, amount);
        if (got.outcome != Outcome::known_ok || got.bytes != amount)
            return false;
        at += amount;
    }
    if (!x.begin_read(h, extent, 1U))
        return false;
    const auto got = x.finish_read(true, 0U);
    return got.outcome == Outcome::known_ok && got.bytes == 0U;
}
bool close_sources(Case& a) {
    auto& x = a.get();
    return open_source(a) && read_once(x, source_raw, 4U) && read_once(x, source_raw, 4U) &&
           x.begin_close(source_raw) && x.finish_close(true);
}
bool ready_stage(Case& a) {
    auto& x = a.get();
    return close_sources(a) && absent_probe(x, destination.lease, final_name) &&
           absent_probe(x, destination.lease, stage_name) && x.reserve_stage(destination.lease, stage_name) &&
           x.capture_acquisition(stage_raw, created) == Outcome::known_ok &&
           x.admit_acquisition(regular(stage_id, 0U)) &&
           present_probe(x, destination.lease, stage_name, regular(stage_id, 0U));
}
bool whole_stage(Case& a, std::size_t bytes = 105U) {
    auto& x = a.get();
    if (!ready_stage(a) || !x.begin_write(stage_raw, bytes))
        return false;
    const auto wr = x.finish_write(true, bytes);
    return wr.outcome == Outcome::known_ok && wr.bytes == bytes && x.begin_flush(stage_raw) && x.finish_flush(true) &&
           read_once(x, stage_raw, bytes);
}
bool ready_rename(Case& a, std::size_t bytes = 105U) {
    auto& x = a.get();
    return whole_stage(a, bytes) && present_probe(x, destination.lease, stage_name, regular(stage_id, bytes)) &&
           absent_probe(x, destination.lease, final_name) && read_once(x, stage_raw, bytes) &&
           x.begin_rename(destination.lease, stage_raw, stage_name, final_name);
}
bool rollback(Case& a, std::size_t bytes) {
    auto& x = a.get();
    return present_probe(x, destination.lease, stage_name, regular(stage_id, bytes)) &&
           x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) && x.mark_close_pending() &&
           x.begin_close(stage_raw) && x.charge() && x.finish_close(true) &&
           absent_probe(x, destination.lease, stage_name);
}

void receipt_policy() {
    using A = p::Acquisition;
    expect(p::classify_open(100U, opened, false) == A::opened && p::classify_open(200U, created, true) == A::created,
           "Q1 exact success");
    expect(p::classify_open(0U, missing, false) == A::absent && p::classify_open(0U, collision, true) == A::collision,
           "Q1 exact no effect");
    expect(p::classify_open(0U, {p::status_missing, p::status_sentinel, p::info_sentinel}, false) == A::absent,
           "Q1 untouched failure receipt");
    expect(p::classify_open(123U, missing, false) == A::unknown && p::classify_open(0U, opened, false) == A::unknown &&
               p::classify_open(p::invalid_raw, created, true) == A::unknown,
           "Q1 raw contradictions");
    expect(p::classify_open(123U, created, false) == A::unknown && p::classify_open(123U, opened, true) == A::unknown &&
               p::classify_open(0U, {p::status_missing, 0U, 1U}, false) == A::unknown,
           "Q1 wrong receipt");
    expect(p::classify_open(0U, collision, false) == A::unknown && p::classify_open(0U, missing, true) == A::unknown &&
               p::classify_open(0U, {0xc0000022U, 0xc0000022U, 0U}, false) == A::unknown,
           "Q1 other failure");
    expect(p::classify_rename(true, 0U) == Outcome::known_ok &&
               p::classify_rename(false, 80U) == Outcome::known_refused &&
               p::classify_rename(false, 183U) == Outcome::known_refused,
           "Q8 rename outcomes");
    expect(p::classify_rename(false, 5U) == Outcome::unknown && p::classify_rename(true, 80U) == Outcome::unknown,
           "Q8 arbitrary rename rejection");
    expect(p::classify_count(true, 4U, 0U).outcome == Outcome::known_ok &&
               p::classify_count(true, 4U, 3U).bytes == 3U &&
               p::classify_count(false, 4U, 0U).outcome == Outcome::unknown &&
               p::classify_count(true, 4U, 5U).outcome == Outcome::unknown,
           "Q6/Q7 counts");
}
void source_paths() {
    const std::array<std::string_view, 7U> names{
        {"A", "A/B", "A/B/C", "A/B/C/D", "A/B/C/D/E", "A/B/C/D/E/F", "A/B/C/D/E/F/G"}};
    const std::array<std::string_view, 8U> leaves{{"A", "B", "C", "D", "E", "F", "G", "H.bin"}};
    std::array<n::ExpectedPrefix, 7U> prefixes{};
    for (std::size_t i = 0U; i < prefixes.size(); ++i)
        prefixes[i] = {names[i], {7U, 9U, 100U + i}};
    const std::array<c::ExpectedSource, 1U> files{{{"A/B/C/D/E/F/G/H.bin", 0U, source_id}}};
    auto plan = std::make_unique<n::Plan>();
    const bool ready = plan->admit(files, prefixes, source, destination, stage_name, final_name);
    auto x = std::make_unique<p::Policy>(*plan);
    Handle parent = source.lease;
    bool exact = ready && x->admitted();
    for (std::size_t i = 0U; i < leaves.size() && exact; ++i) {
        const bool last = i + 1U == leaves.size();
        const auto kind = last ? Kind::regular : Kind::directory;
        const auto evidence = last ? regular(source_id, 0U) : directory(prefixes[i].identity);
        const auto h = 1000U + i;
        exact = x->reserve_source(parent, leaves[i], kind) && x->capture_acquisition(h, opened) == Outcome::known_ok &&
                x->admit_acquisition(evidence) && present_probe(*x, parent, leaves[i], evidence);
        parent = h;
    }
    expect(exact && x->used_slots() == 8U && x->probes() == 8U, "Q0 exact 8-component source");
    expect(exact && read_once(*x, parent, 0U) && read_once(*x, parent, 0U), "Q7 zero source EOF two passes");
    bool closed = exact;
    for (std::size_t i = leaves.size(); i != 0U && closed; --i)
        closed = x->begin_close(1000U + i - 1U) && x->finish_close(true);
    expect(closed && x->slot(7U)->life == p::SlotState::retired && x->slot(8U) == nullptr,
           "Q0 reverse exact owner slots");
    {
        Case a;
        auto& y = a.get();
        expect(!y.reserve_source(destination.lease, "A.bin", Kind::regular) && y.poisoned() && !y.charge(),
               "Q0 foreign parent");
    }
    {
        Case a;
        auto& y = a.get();
        expect(!y.reserve_source(source.lease, "a.bin", Kind::regular) && y.poisoned(), "Q0 case alias leaf");
    }
    {
        Case a;
        auto& y = a.get();
        expect(!y.reserve_source(source.lease, "A.bin", Kind::directory) && y.poisoned(), "Q0 wrong kind");
    }
    {
        Case a;
        auto& y = a.get();
        expect(y.reserve_source(source.lease, "A.bin", Kind::regular) &&
                   y.capture_acquisition(0U, missing) == Outcome::known_refused && !y.poisoned() &&
                   y.slot(0U)->life == p::SlotState::retired,
               "Q1 source absent no owner");
        expect(!y.reserve_source(source.lease, "A.bin", Kind::regular) && y.poisoned(), "Q1 no retry");
    }
    {
        Case a;
        auto& y = a.get();
        expect(y.reserve_source(source.lease, "A.bin", Kind::regular) &&
                   y.capture_acquisition(source.lease, opened) == Outcome::unknown && y.slot(0U)->raw == source.lease &&
                   y.slot(0U)->life == p::SlotState::returned && !y.begin_close(source.lease),
               "Q2 raw parent alias retained");
    }
    {
        Case a;
        auto& y = a.get();
        expect(y.reserve_source(source.lease, "A.bin", Kind::regular) &&
                   y.capture_acquisition(source_raw, opened) == Outcome::known_ok &&
                   !y.admit_acquisition(regular(foreign_id, 4U)) && y.slot(0U)->raw == source_raw && y.poisoned(),
               "Q0 wrong source identity");
    }
}
void probes_and_close() {
    {
        Case a;
        auto& x = a.get();
        expect(x.reserve_source(source.lease, "A.bin", Kind::regular) &&
                   x.capture_acquisition(source_raw, opened) == Outcome::known_ok &&
                   x.admit_acquisition(regular(source_id, 4U)) && x.reserve_probe(source.lease, "A.bin") &&
                   x.capture_probe(source_raw, opened) == Outcome::unknown && x.probe_slot().raw == source_raw &&
                   x.slot(0U)->raw == source_raw && !x.begin_probe_close(),
               "Q2 transient alias retained");
    }
    {
        Case a;
        auto& x = a.get();
        expect(open_source(a) && x.probe_slot().life == p::SlotState::retired, "Q3 known probe retirement");
    }
    {
        Case a;
        auto& x = a.get();
        expect(x.reserve_source(source.lease, "A.bin", Kind::regular) &&
                   x.capture_acquisition(source_raw, opened) == Outcome::known_ok &&
                   x.admit_acquisition(regular(source_id, 4U)) && x.reserve_probe(source.lease, "A.bin") &&
                   x.capture_probe(probe_raw, opened) == Outcome::known_ok &&
                   x.seal_probe(regular(source_id, 4U), true, true) && x.finish_probe().outcome == Outcome::unknown &&
                   x.probe_slot().raw == probe_raw,
               "Q3 no result before close");
    }
    {
        Case a;
        auto& x = a.get();
        expect(x.reserve_source(source.lease, "A.bin", Kind::regular) &&
                   x.capture_acquisition(source_raw, opened) == Outcome::known_ok &&
                   x.admit_acquisition(regular(source_id, 4U)) && x.reserve_probe(source.lease, "A.bin") &&
                   x.capture_probe(probe_raw, opened) == Outcome::known_ok &&
                   x.seal_probe(regular(source_id, 4U), true, true) && x.begin_probe_close() &&
                   !x.finish_probe_close(false) && x.probe_slot().life == p::SlotState::retiring &&
                   !x.begin_close(source_raw) && !x.charge(),
               "Q4 unknown probe close");
    }
    {
        Case a;
        auto& x = a.get();
        expect(open_source(a) && x.begin_close(source_raw) && !x.finish_close(false) &&
                   x.slot(0U)->life == p::SlotState::retiring && x.slot(0U)->raw == source_raw && !x.charge(),
               "Q4 unknown source close");
    }
    {
        Case a;
        auto& x = a.get();
        expect(close_sources(a) && x.reserve_probe(destination.lease, final_name) &&
                   x.capture_probe(0U, missing) == Outcome::known_ok && !x.seal_probe({}, false, true) && x.poisoned(),
               "Q3 no incomplete census");
    }
    {
        Case a;
        auto& x = a.get();
        expect(close_sources(a) && x.reserve_probe(destination.lease, final_name) &&
                   x.capture_probe(0U, missing) == Outcome::known_ok && !x.seal_probe({}, true, false) && x.poisoned(),
               "Q3 no missing parent repeat");
    }
}
void read_write_flush() {
    {
        Case a;
        auto& x = a.get();
        expect(close_sources(a) && absent_probe(x, destination.lease, final_name) &&
                   absent_probe(x, destination.lease, stage_name) && x.reserve_stage(destination.lease, stage_name) &&
                   x.capture_acquisition(0U, collision) == Outcome::known_refused && !x.poisoned() &&
                   x.slot(1U)->life == p::SlotState::retired,
               "Q5 known new collision");
    }
    {
        Case a;
        auto& x = a.get();
        expect(close_sources(a) && present_probe(x, destination.lease, final_name, regular(foreign_id, 1U)) &&
                   absent_probe(x, destination.lease, stage_name) && !x.reserve_stage(destination.lease, stage_name) &&
                   x.poisoned(),
               "Q5 foreign final blocks staging");
    }
    {
        Case a;
        auto& x = a.get();
        expect(close_sources(a) && absent_probe(x, destination.lease, final_name) &&
                   absent_probe(x, destination.lease, stage_name) && !x.reserve_stage(source.lease, stage_name),
               "Q5 foreign destination parent");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && x.begin_write(stage_raw, 105U) && x.finish_write(true, 7U).bytes == 7U &&
                   rollback(a, 7U) && !x.published(),
               "Q6 partial known rollback");
        expect(!x.charge() && x.poisoned(), "Q12 postrollback successor refused");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && x.begin_write(stage_raw, 105U) &&
                   x.finish_write(false, 0U).outcome == Outcome::unknown && !x.begin_close(stage_raw),
               "Q6 failed write unknown");
    }
    {
        Case a;
        auto& x = a.get();
        expect(open_source(a) && x.begin_read(source_raw, 0U, 4U) &&
                   x.finish_read(false, 0U).outcome == Outcome::unknown && !x.begin_close(source_raw),
               "Q7 failed read unknown");
    }
    {
        Case a;
        auto& x = a.get();
        expect(open_source(a) && x.begin_read(source_raw, 0U, 4U) &&
                   x.finish_read(true, 5U).outcome == Outcome::unknown && !x.begin_close(source_raw),
               "Q7 read overcount unknown");
    }
    {
        Case a;
        auto& x = a.get();
        expect(open_source(a) && x.begin_read(source_raw, 0U, 4U) &&
                   x.finish_read(true, 3U).outcome == Outcome::known_ok && x.begin_close(source_raw) &&
                   x.finish_close(true) && !x.reserve_probe(destination.lease, final_name),
               "Q7 short read prevents stage");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && x.begin_write(stage_raw, 105U) &&
                   x.finish_write(true, 105U).outcome == Outcome::known_ok && x.begin_flush(stage_raw) &&
                   !x.finish_flush(false) && !x.begin_close(stage_raw),
               "Q8 failed flush unknown");
    }
}
void rename_and_erase() {
    {
        Case a;
        auto& x = a.get();
        bool v = ready_rename(a) && x.finish_rename(true, 0U) == Outcome::known_ok && x.published() &&
                 present_probe(x, destination.lease, final_name, regular(stage_id, 105U)) &&
                 absent_probe(x, destination.lease, stage_name) &&
                 present_probe(x, destination.lease, final_name, regular(stage_id, 105U)) &&
                 absent_probe(x, destination.lease, stage_name) && read_once(x, stage_raw, 105U) &&
                 x.begin_close(stage_raw) && x.finish_close(true);
        expect(v && x.published() && !x.poisoned(), "Q8 successful irreversible publish");
        expect(!x.begin_erase(destination.lease, stage_raw, stage_name) && x.published() && x.poisoned(),
               "Q9 no erase published");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_rename(a) && x.finish_rename(true, 80U) == Outcome::unknown && x.published() &&
                   !x.begin_erase(destination.lease, stage_raw, stage_name),
               "Q9 contradictory successful rename");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_rename(a) && x.finish_rename(false, 5U) == Outcome::unknown && !x.published() && x.poisoned() &&
                   !x.begin_erase(destination.lease, stage_raw, stage_name),
               "Q9 ambiguous rename no rollback");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_rename(a) && x.finish_rename(true, 0U) == Outcome::known_ok &&
                   present_probe(x, destination.lease, final_name, regular(foreign_id, 105U)) &&
                   absent_probe(x, destination.lease, stage_name) && read_once(x, stage_raw, 105U) &&
                   !x.begin_close(stage_raw) && x.published() && x.poisoned(),
               "Q9 wrong postpublish identity");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_rename(a) && x.finish_rename(false, 183U) == Outcome::known_refused && !x.published() &&
                   present_probe(x, destination.lease, stage_name, regular(stage_id, 105U)) &&
                   present_probe(x, destination.lease, final_name, regular(foreign_id, 12U)) &&
                   read_once(x, stage_raw, 105U) && rollback(a, 105U) && !x.published(),
               "Q11 collision rollback own stage only");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && rollback(a, 0U) && x.primitive_calls() == 1U && !x.mark_close_pending() &&
                   !x.poisoned(),
               "Q10 mark close only and fresh absence");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && present_probe(x, destination.lease, stage_name, regular(stage_id, 0U)) &&
                   x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) &&
                   x.mark_close_pending() && !x.charge() && x.poisoned() && x.slot(1U)->raw == stage_raw &&
                   x.slot(1U)->life == p::SlotState::held,
               "Q10 postmark primitive without close forbidden");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && present_probe(x, destination.lease, stage_name, regular(stage_id, 0U)) &&
                   x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) &&
                   !x.reserve_probe(destination.lease, stage_name) && x.poisoned() && x.mark_close_pending(),
               "Q10 no name probe before close");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && present_probe(x, destination.lease, stage_name, regular(stage_id, 0U)) &&
                   x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) &&
                   !x.begin_close(destination.lease) && x.poisoned() && x.mark_close_pending(),
               "Q10 wrong marked close owner");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && present_probe(x, destination.lease, stage_name, regular(stage_id, 0U)) &&
                   x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) &&
                   x.begin_close(stage_raw) && x.charge() && !x.finish_close(false) && x.mark_close_pending() &&
                   x.slot(1U)->raw == stage_raw && x.slot(1U)->life == p::SlotState::retiring && !x.charge() &&
                   !x.reserve_probe(destination.lease, stage_name),
               "Q10 uncertain close retained");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && present_probe(x, destination.lease, stage_name, regular(stage_id, 0U)) &&
                   x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) &&
                   x.begin_close(stage_raw) && !x.finish_close(true) && x.poisoned() && x.mark_close_pending(),
               "Q10 no close receipt without one charged primitive");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && present_probe(x, destination.lease, stage_name, regular(stage_id, 0U)) &&
                   x.begin_erase(destination.lease, stage_raw, stage_name) && x.finish_erase(true) &&
                   x.begin_close(stage_raw) && x.charge() && !x.charge() && x.poisoned() && x.mark_close_pending(),
               "Q10 no second postmark primitive");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && !x.begin_erase(destination.lease, stage_raw, final_name) && x.poisoned(),
               "Q11 never erase final leaf");
    }
    {
        Case a;
        auto& x = a.get();
        expect(ready_stage(a) && !x.begin_close(destination.lease) && x.poisoned(), "Q12 borrowed owner cannot close");
    }
    {
        Case a;
        auto& x = a.get();
        expect(whole_stage(a) && read_once(x, stage_raw, 105U) &&
                   !x.begin_rename(destination.lease, stage_raw, stage_name, final_name),
               "Q8 missing prepublish names");
    }
}
void caps() {
    {
        Case a;
        auto& x = a.get();
        bool ok = x.admitted();
        for (std::size_t i = 0U; i < n::win32_records::primitive_cap && ok; ++i)
            ok = x.charge();
        expect(ok && x.primitive_calls() == n::win32_records::primitive_cap && !x.charge() && x.poisoned(),
               "Q13 primitive cap plus one");
    }
    {
        Case a;
        auto& x = a.get();
        bool ok = ready_stage(a) && x.probes() == 4U;
        while (ok && x.probes() < n::win32_records::probe_cap)
            ok = present_probe(x, destination.lease, stage_name, regular(stage_id, 0U));
        expect(ok && x.probes() == n::win32_records::probe_cap && !x.reserve_probe(destination.lease, stage_name) &&
                   x.poisoned(),
               "Q13 probe cap plus one");
    }
}
}  // namespace

int main() {
    receipt_policy();
    source_paths();
    probes_and_close();
    read_write_flush();
    rename_and_erase();
    caps();
    if (!good)
        return 1;
    std::cout << "create_win32_policy=PASS checks=" << checks
              << " families=14 persistent=513 transient=1 primitive=" << n::win32_records::primitive_cap
              << " probe=" << n::win32_records::probe_cap << " markCloseOnly=7 native=0 owner_data=0\n";
    return 0;
}

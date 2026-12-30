#include "flzip_user_root_native_adapter_backend.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <span>
#include <string_view>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace n = snap::native_adapter;
namespace rec = snap::win32_records;
namespace {
using n::GateReason;
using n::SessionCode;
using snap::Byte;
using snap::Digest;
using snap::Output;
using snap::Status;
using snap::View;
std::size_t checks{};
std::string_view current_case{};
void require(bool v, std::string_view why) noexcept {
    ++checks;
    if (v)
        return;
    std::fprintf(stderr, "native session fixture %.*s: %.*s\n", static_cast<int>(current_case.size()),
                 current_case.data(), static_cast<int>(why.size()), why.data());
    std::exit(1);
}
unsigned digit(char c) noexcept {
    if (c >= '0' && c <= '9')
        return static_cast<unsigned>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<unsigned>(c - 'a' + 10);
    require(false, "hex digit");
    return 0U;
}
void copy_hex(Output out, std::string_view hex) noexcept {
    require(hex.size() % 2U == 0U && hex.size() / 2U <= out.size(), "raw extent");
    require(std::all_of(out.begin(), out.end(), [](Byte b) { return b == Byte{}; }), "initialized allocation");
    for (std::size_t i = 0U; i < hex.size() / 2U; ++i)
        out[i] = static_cast<Byte>(digit(hex[2U * i]) * 16U + digit(hex[2U * i + 1U]));
}
struct RawSeed {
    std::string_view id, attr, basic, standard, filename, finalname, stream, caseinfo, fs, acl;
    std::uint32_t count{}, component{}, flags{}, serial{}, acl_extent{}, stream_error{};
    std::int32_t stream_bool{};
    std::size_t logical{};
};
enum class Fault {
    none,
    parent_pre,
    parent_post,
    parent_post_close,
    parent_post_unknown,
    duplicate_raw,
    duplicate_id,
    missing,
    share_unknown,
    mark_refuse,
    mark_invalid,
    digest_changed,
    seek_unknown,
    final_mark_changed,
    first_conflict,
    second_conflict,
    probe_close_unknown,
    probe_unknown,
    final_map_refuse,
    thread_present,
    thread_close_unknown,
    primary_close_unknown,
    stop_initial,
    gate_pre,
    gate_post_absent,
    gate_post_held,
    stop_probe,
    post_probe_unknown,
    gate_node_close_unknown,
    gate_token_close_unknown,
    conflict_node_close_unknown,
    post_refuse_probe_close_unknown,
    final_token_refuse,
    final_stop,
    final_map_unknown,
    final_refused_node_close_unknown
};
struct Scenario {
    std::string_view name;
    Fault fault{};
    SessionCode result{};
    Status neutral{};
    GateReason gate{};
    std::size_t nodes{}, probes{}, probe_close{}, thread_close{}, primary_close{};
    std::array<int, 6U> close_order{};
    std::size_t close_count{};
    bool unknown{}, observe_ready{};
};
struct LateScenario {
    Scenario scenario;
    std::array<std::string_view, 24U> events{};
    std::size_t event_count{};
};

constexpr std::array<RawSeed, 6U> raw_rows{{
    {"887766554433221100010000000000000002", "10", "e803000000000000d007000000000000b80b000000000000a00f00000000000010",
     "00000000000000000000000000000000010000000001", "020000005c",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c", "", "",
     "4e005400460053", "", 25U, 255U, 262286U, 2712847316U, 0U, 38U, 0, 0U},
    {"887766554433221101010000000000000102", "10", "e903000000000000d107000000000000b90b000000000000a10f00000000000010",
     "00000000000000000000000000000000010000000001", "0c0000005c0049006e007000750074",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074",
     "", "", "4e005400460053", "", 30U, 255U, 262286U, 2712847316U, 0U, 38U, 0, 0U},
    {"887766554433221102010000000000000202", "10", "ea03000000000000d207000000000000ba0b000000000000a20f00000000000010",
     "00000000000000000000000000000000010000000001", "0e0000005c004f00750074007000750074",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "4f00750074007000750074",
     "", "", "4e005400460053",
     "0100048014000000000000000000000030000000010500000000000515000000010000000200000003000000e90300000200"
     "2c0001000000000024009f011200010500000000000515000000010000000200000003000000e903",
     31U, 255U, 262286U, 2712847316U, 92U, 38U, 0, 0U},
    {"887766554433221103010000000000000302", "20", "eb03000000000000d307000000000000bb0b000000000000a30f00000000000020",
     "0010000000000000030000000000000001", "100000005c0049006e007000750074005c0061",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074005c0061",
     "000000000e000000030000000000000000100000000000003a003a00240044004100540041", "", "4e005400460053", "", 32U, 255U,
     262286U, 2712847316U, 0U, 0U, 1, 3U},
    {"887766554433221104010000000000000402", "10", "ec03000000000000d407000000000000bc0b000000000000a40f00000000000010",
     "00000000000000000000000000000000010000000001", "160000005c0049006e007000750074005c0064006f00630073",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074005c0064006f00630073",
     "", "", "4e005400460053", "", 35U, 255U, 262286U, 2712847316U, 0U, 38U, 0, 0U},
    {"887766554433221105010000000000000502", "20", "ed03000000000000d507000000000000bd0b000000000000a50f00000000000020",
     "0010000000000000011000000000000001",
     "280000005c0049006e007000750074005c0064006f00630073005c006e006f00740065002e007400780074",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074005c0064006f00630073005c006e006f00740065002e007400780074",
     "000000000e000000011000000000000000100000000000003a003a00240044004100540041", "", "4e005400460053", "", 44U, 255U,
     262286U, 2712847316U, 0U, 0U, 1, 4097U},
}};
constexpr std::string_view token_user_hex =
    "10000000100000000000000000000000010500000000000515000000010000000200000003000000e903";
constexpr std::string_view token_stats_hex =
    "0001000000000000000200000000000000000000000000000100000000000000800000004000000005000000000000000003";
constexpr std::string_view device_42_hex =
    "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032";
constexpr std::string_view device_43_hex =
    "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340033";
constexpr std::array<std::string_view, 2U> expected_hashes{{
    "b5d4045c3f466fa91fe2cc6abe79232a1a57cdf104f7a26e716e0a1e2789df78",
    "6dea11fd585c26a1d50de04c9fc6c9b3f6918df71bcd53eda777069cd5512243",
}};
constexpr std::array<Scenario, 23U> original_scenarios{{
    {"positive", Fault::none, SessionCode::retired, Status::retired, GateReason::none, 6U, 2U, 0U, 0U, 1U,
     std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, true},
    {"parent-pre-refusal", Fault::parent_pre, SessionCode::known_gate_refused, Status::known_refused,
     GateReason::known_gate_refused, 1U, 0U, 0U, 0U, 1U, std::array<int, 6U>{0}, 1U, false, false},
    {"parent-post-refusal-child-close-known", Fault::parent_post, SessionCode::known_gate_refused,
     Status::known_refused, GateReason::known_gate_refused, 2U, 0U, 0U, 0U, 1U, std::array<int, 6U>{1, 0}, 2U, false,
     false},
    {"parent-post-refusal-child-close-unknown", Fault::parent_post_close, SessionCode::unknown, Status::unknown,
     GateReason::known_gate_refused, 2U, 0U, 0U, 0U, 0U, std::array<int, 6U>{1}, 1U, true, false},
    {"parent-post-unknown", Fault::parent_post_unknown, SessionCode::unknown, Status::unknown, GateReason::unknown, 2U,
     0U, 0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"duplicate-raw", Fault::duplicate_raw, SessionCode::unknown, Status::unknown, GateReason::unknown, 2U, 0U, 0U, 0U,
     0U, std::array<int, 6U>{}, 0U, true, false},
    {"duplicate-file-id", Fault::duplicate_id, SessionCode::known_gate_refused, Status::metadata,
     GateReason::known_gate_refused, 2U, 0U, 0U, 0U, 1U, std::array<int, 6U>{1, 0}, 2U, false, false},
    {"source-missing-exact", Fault::missing, SessionCode::known_gate_refused, Status::known_refused,
     GateReason::known_gate_refused, 2U, 0U, 0U, 0U, 1U, std::array<int, 6U>{0}, 1U, false, false},
    {"sharing-violation-unknown", Fault::share_unknown, SessionCode::unknown, Status::unknown, GateReason::unknown, 2U,
     0U, 0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"metadata-known-refusal", Fault::mark_refuse, SessionCode::known_gate_refused, Status::metadata,
     GateReason::known_gate_refused, 4U, 0U, 0U, 0U, 1U, std::array<int, 6U>{3, 2, 1, 0}, 4U, false, false},
    {"metadata-owner-invalid", Fault::mark_invalid, SessionCode::unknown, Status::unknown, GateReason::unknown, 4U, 0U,
     0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"digest-different-pass", Fault::digest_changed, SessionCode::integrity, Status::integrity, GateReason::none, 6U,
     0U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
    {"seek-or-read-unknown", Fault::seek_unknown, SessionCode::unknown, Status::unknown, GateReason::unknown, 6U, 0U,
     0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"metadata-final-change", Fault::final_mark_changed, SessionCode::metadata, Status::metadata, GateReason::none, 6U,
     0U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
    {"destination-first-conflict", Fault::first_conflict, SessionCode::destination_conflict,
     Status::destination_conflict, GateReason::none, 6U, 1U, 1U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U,
     false, false},
    {"destination-second-conflict", Fault::second_conflict, SessionCode::destination_conflict,
     Status::destination_conflict, GateReason::none, 6U, 2U, 1U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U,
     false, false},
    {"destination-probe-close-unknown", Fault::probe_close_unknown, SessionCode::unknown, Status::unknown,
     GateReason::unknown, 6U, 1U, 1U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"destination-first-unknown", Fault::probe_unknown, SessionCode::unknown, Status::unknown, GateReason::unknown, 6U,
     1U, 0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"destination-map-changes", Fault::final_map_refuse, SessionCode::known_gate_refused, Status::retired,
     GateReason::known_gate_refused, 6U, 2U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
    {"thread-token-known-present", Fault::thread_present, SessionCode::known_gate_refused, Status::unused,
     GateReason::known_gate_refused, 0U, 0U, 0U, 1U, 0U, std::array<int, 6U>{}, 0U, false, false},
    {"thread-token-close-unknown", Fault::thread_close_unknown, SessionCode::unknown, Status::unused,
     GateReason::unknown, 0U, 0U, 0U, 1U, 0U, std::array<int, 6U>{}, 0U, true, false},
    {"token-final-close-unknown", Fault::primary_close_unknown, SessionCode::unknown, Status::retired,
     GateReason::unknown, 6U, 2U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, true, true},
    {"cooperative-stop-before-next-op", Fault::stop_initial, SessionCode::stopped, Status::stopped, GateReason::none,
     0U, 0U, 0U, 0U, 1U, std::array<int, 6U>{}, 0U, false, false},
}};
constexpr std::array<LateScenario, 17U> late_scenarios{{
    {{"final-absent-both", Fault::none, SessionCode::retired, Status::retired, GateReason::none, 6U, 2U, 0U, 0U, 1U,
      std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, true},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-absent", "post1", "map-final",
                                       "token-final", "close5-known", "close4-known", "close3-known", "close2-known",
                                       "close1-known", "close0-known", "token-known"},
     15U},
    {{"exact-held-first-conflict", Fault::first_conflict, SessionCode::destination_conflict,
      Status::destination_conflict, GateReason::none, 6U, 1U, 1U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U,
      false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-held", "post0", "probe-close-known", "close5-known",
                                       "close4-known", "close3-known", "close2-known", "close1-known", "close0-known",
                                       "token-known"},
     11U},
    {{"exact-held-second-conflict", Fault::second_conflict, SessionCode::destination_conflict,
      Status::destination_conflict, GateReason::none, 6U, 2U, 1U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U,
      false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-held", "post1",
                                       "probe-close-known", "close5-known", "close4-known", "close3-known",
                                       "close2-known", "close1-known", "close0-known", "token-known"},
     14U},
    {{"known-gate-refuse-before-first", Fault::gate_pre, SessionCode::known_gate_refused, Status::destination_conflict,
      GateReason::known_gate_refused, 6U, 0U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0-refused", "close5-known", "close4-known", "close3-known", "close2-known",
                                       "close1-known", "close0-known", "token-known"},
     8U},
    {{"known-gate-refuse-after-first-absent", Fault::gate_post_absent, SessionCode::known_gate_refused,
      Status::destination_conflict, GateReason::known_gate_refused, 6U, 1U, 0U, 0U, 1U,
      std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0-refused", "close5-known", "close4-known",
                                       "close3-known", "close2-known", "close1-known", "close0-known", "token-known"},
     10U},
    {{"known-gate-refuse-after-first-held", Fault::gate_post_held, SessionCode::known_gate_refused,
      Status::destination_conflict, GateReason::known_gate_refused, 6U, 1U, 1U, 0U, 1U,
      std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-held", "post0-refused", "probe-close-known", "close5-known",
                                       "close4-known", "close3-known", "close2-known", "close1-known", "close0-known",
                                       "token-known"},
     11U},
    {{"stop-before-probe", Fault::stop_probe, SessionCode::stopped, Status::destination_conflict, GateReason::stopped,
      6U, 0U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0", "stop-before-open0", "close5-known", "close4-known", "close3-known",
                                       "close2-known", "close1-known", "close0-known", "token-known"},
     9U},
    {{"unknown-after-held-probe", Fault::post_probe_unknown, SessionCode::unknown, Status::unknown, GateReason::unknown,
      6U, 1U, 0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
     std::array<std::string_view, 24U>{"pre0", "open0-held", "post0-unknown"},
     3U},
    {{"known-gate-refused-node-close-unknown", Fault::gate_node_close_unknown, SessionCode::unknown, Status::unknown,
      GateReason::known_gate_refused, 6U, 0U, 0U, 0U, 0U, std::array<int, 6U>{5, 4}, 2U, true, false},
     std::array<std::string_view, 24U>{"pre0-refused", "close5-known", "close4-unknown"},
     3U},
    {{"known-gate-refused-token-close-unknown", Fault::gate_token_close_unknown, SessionCode::unknown,
      Status::destination_conflict, GateReason::known_gate_refused, 6U, 0U, 0U, 0U, 1U,
      std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, true, false},
     std::array<std::string_view, 24U>{"pre0-refused", "close5-known", "close4-known", "close3-known", "close2-known",
                                       "close1-known", "close0-known", "token-unknown"},
     8U},
    {{"actual-conflict-node-close-unknown", Fault::conflict_node_close_unknown, SessionCode::unknown, Status::unknown,
      GateReason::none, 6U, 1U, 1U, 0U, 0U, std::array<int, 6U>{5}, 1U, true, false},
     std::array<std::string_view, 24U>{"pre0", "open0-held", "post0", "probe-close-known", "close5-unknown"},
     5U},
    {{"known-post-refusal-probe-close-unknown", Fault::post_refuse_probe_close_unknown, SessionCode::unknown,
      Status::unknown, GateReason::known_gate_refused, 6U, 1U, 1U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
     std::array<std::string_view, 24U>{"pre0", "open0-held", "post0-refused", "probe-close-unknown"},
     4U},
    {{"final-map-mismatch", Fault::final_map_refuse, SessionCode::known_gate_refused, Status::retired,
      GateReason::known_gate_refused, 6U, 2U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-absent", "post1",
                                       "map-final-refused", "close5-known", "close4-known", "close3-known",
                                       "close2-known", "close1-known", "close0-known", "token-known"},
     14U},
    {{"final-token-mismatch", Fault::final_token_refuse, SessionCode::known_gate_refused, Status::retired,
      GateReason::known_gate_refused, 6U, 2U, 0U, 0U, 1U, std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-absent", "post1", "map-final",
                                       "token-final-refused", "close5-known", "close4-known", "close3-known",
                                       "close2-known", "close1-known", "close0-known", "token-known"},
     15U},
    {{"final-stop", Fault::final_stop, SessionCode::stopped, Status::retired, GateReason::stopped, 6U, 2U, 0U, 0U, 1U,
      std::array<int, 6U>{5, 4, 3, 2, 1, 0}, 6U, false, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-absent", "post1", "map-final",
                                       "token-final", "stop-final", "close5-known", "close4-known", "close3-known",
                                       "close2-known", "close1-known", "close0-known", "token-known"},
     16U},
    {{"final-map-unknown", Fault::final_map_unknown, SessionCode::unknown, Status::ready, GateReason::unknown, 6U, 2U,
      0U, 0U, 0U, std::array<int, 6U>{}, 0U, true, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-absent", "post1",
                                       "map-final-unknown"},
     7U},
    {{"final-refused-retire-unknown", Fault::final_refused_node_close_unknown, SessionCode::unknown, Status::unknown,
      GateReason::known_gate_refused, 6U, 2U, 0U, 0U, 0U, std::array<int, 6U>{5}, 1U, true, false},
     std::array<std::string_view, 24U>{"pre0", "open0-absent", "post0", "pre1", "open1-absent", "post1",
                                       "map-final-refused", "close5-unknown"},
     8U},
}};

constexpr std::array<std::u16string_view, 6U> object_names{u"\\??\\Q:\\", u"Input", u"Output",
                                                           u"a",          u"docs",  u"note.txt"};
constexpr std::array<std::uint64_t, 6U> parent_raw{0U, 101U, 101U, 102U, 102U, 105U};
constexpr std::array<std::uint32_t, 6U> desired_access{0x1000a1U, 0x1000a1U, 0x1200a1U,
                                                       0x100081U, 0x1000a1U, 0x100081U};
constexpr std::array<std::string_view, 6U> close_known{"close0-known", "close1-known", "close2-known",
                                                       "close3-known", "close4-known", "close5-known"};
constexpr std::array<std::string_view, 6U> close_unknown{"close0-unknown", "close1-unknown", "close2-unknown",
                                                         "close3-unknown", "close4-unknown", "close5-unknown"};

class Fake final : public n::NativeCalls {
  public:
    Fake(Fault f, std::atomic_bool& stop) noexcept : fault(f), stop_(stop) {}
    Fault fault;
    std::size_t calls{}, node_opens{}, probe_opens{}, probe_closes{}, thread_closes{}, primary_closes{}, close_count{};
    std::array<int, 6U> close_order{};
    std::array<std::string_view, 24U> events{};
    std::size_t event_count{};
    bool process_live{}, thread_live{}, probe_live{}, final_mapping{};
    std::array<bool, 6U> live{};
    std::array<std::size_t, 6U> marks{}, seeks{}, cursor{};
    std::atomic_bool& stop_;

    void event(std::string_view s) noexcept {
        require(event_count < events.size(), "late trace cap");
        events[event_count++] = s;
    }
    void op() noexcept {
        ++calls;
    }
    [[nodiscard]] std::size_t node(std::uint64_t raw) const noexcept {
        require(raw >= 101U && raw <= 106U && live[static_cast<std::size_t>(raw - 101U)], "known fake raw node");
        return static_cast<std::size_t>(raw - 101U);
    }
    [[nodiscard]] bool initial_thread_present() const noexcept {
        return fault == Fault::thread_present || fault == Fault::thread_close_unknown;
    }
    [[nodiscard]] bool first_probe_held() const noexcept {
        return fault == Fault::first_conflict || fault == Fault::probe_close_unknown ||
               fault == Fault::gate_post_held || fault == Fault::post_probe_unknown ||
               fault == Fault::conflict_node_close_unknown || fault == Fault::post_refuse_probe_close_unknown;
    }
    [[nodiscard]] bool post_refusal() const noexcept {
        return fault == Fault::gate_post_absent || fault == Fault::gate_post_held ||
               fault == Fault::post_refuse_probe_close_unknown;
    }
    [[nodiscard]] bool pre_refusal() const noexcept {
        return fault == Fault::gate_pre || fault == Fault::gate_node_close_unknown ||
               fault == Fault::gate_token_close_unknown;
    }
    [[nodiscard]] bool final_mapping_refusal() const noexcept {
        return fault == Fault::final_map_refuse || fault == Fault::final_refused_node_close_unknown;
    }
    [[nodiscard]] std::uint64_t current_thread() noexcept override {
        op();
        return std::numeric_limits<std::uint64_t>::max() - 1U;
    }
    [[nodiscard]] n::HandleResult thread_token(std::uint64_t pseudo, std::uint32_t access,
                                               bool self) noexcept override {
        op();
        require(pseudo == std::numeric_limits<std::uint64_t>::max() - 1U && access == 8U && self && !thread_live,
                "thread token request");
        if (initial_thread_present()) {
            thread_live = true;
            return {{1, 0U}, 778U};
        }
        return {{0, 1008U}, 0U};
    }
    [[nodiscard]] std::uint64_t current_process() noexcept override {
        op();
        return std::numeric_limits<std::uint64_t>::max();
    }
    [[nodiscard]] n::HandleResult process_token(std::uint64_t pseudo, std::uint32_t access) noexcept override {
        op();
        require(pseudo == std::numeric_limits<std::uint64_t>::max() && access == 8U && !process_live,
                "process token request");
        process_live = true;
        return {{1, 0U}, 777U};
    }
    [[nodiscard]] n::UserResult token_user(std::uint64_t raw, Output out) noexcept override {
        op();
        require(raw == 777U && process_live && out.size() == 512U, "token user request");
        copy_hex(out, token_user_hex);
        return {{1, 0U}, 44U, 68719476736ULL};
    }
    [[nodiscard]] n::ExtentResult token_statistics(std::uint64_t raw, Output out) noexcept override {
        op();
        require(raw == 777U && process_live && out.size() == 56U, "token stats request");
        copy_hex(out, token_stats_hex);
        if (final_mapping) {
            if (fault == Fault::final_token_refuse) {
                out[48U] = Byte{1U};
                event("token-final-refused");
            } else {
                event("token-final");
                if (fault == Fault::final_stop) {
                    stop_.store(true, std::memory_order_relaxed);
                    event("stop-final");
                }
            }
        }
        return {{1, 0U}, 56U};
    }
    [[nodiscard]] n::CountResult dos_device(char drive, Output out) noexcept override {
        op();
        require(drive == 'Q' && out.size() == 128U, "single mapped drive");
        if (probe_opens == 2U && marks[2U] == 6U) {
            require(!final_mapping, "one final mapping");
            final_mapping = true;
            if (fault == Fault::final_map_unknown) {
                event("map-final-unknown");
                return {0U, 6U};
            }
            if (final_mapping_refusal()) {
                copy_hex(out, device_43_hex);
                event("map-final-refused");
                return {26U, 0U};
            }
            event("map-final");
        }
        copy_hex(out, device_42_hex);
        return {26U, 0U};
    }
    [[nodiscard]] std::uint32_t drive_type(char drive) noexcept override {
        op();
        require(drive == 'Q', "fixed drive");
        if (fault == Fault::stop_initial && node_opens == 0U)
            stop_.store(true, std::memory_order_relaxed);
        return 3U;
    }
    [[nodiscard]] rec::OpenReceipt open(const n::OpenRequest& q) noexcept override {
        op();
        require(q.share == 1U && q.disposition == 1U && q.options == 0x00200020U && q.object_attributes == 0U &&
                    q.file_attributes == 0U && q.allocation_null && q.security_null && q.qos_null && q.ea_null &&
                    q.ea_length == 0U && q.unicode_bytes == q.name().size() * 2U &&
                    q.unicode_maximum == q.unicode_bytes + 2U && q.object_size < q.object.size() &&
                    q.object[q.object_size] == u'\0',
                "closed FILE_OPEN shape");
        if (q.desired_access == 0x100080U) {
            const auto ordinal = probe_opens++;
            require(ordinal < 2U && q.root_raw == 103U && live[2U] &&
                        q.name() == (ordinal == 0U ? u"final.flzip" : u"stage.tmp") && !probe_live,
                    "exact absence request");
            if (fault == Fault::probe_unknown && ordinal == 0U) {
                event("open0-unknown");
                return {0xc0000043U, 0xffffffffU, std::numeric_limits<std::uint64_t>::max(), 0U};
            }
            if ((ordinal == 0U && first_probe_held()) || (ordinal == 1U && fault == Fault::second_conflict)) {
                probe_live = true;
                event(ordinal == 0U ? "open0-held" : "open1-held");
                return {0U, 0U, 1U, 401U};
            }
            event(ordinal == 0U ? "open0-absent" : "open1-absent");
            return {0xc0000034U, 0xc0000034U, 0U, 0U};
        }
        const auto i = node_opens++;
        require(i < object_names.size() && q.name() == object_names[i] && q.root_raw == parent_raw[i] &&
                    q.desired_access == desired_access[i] && !live[i],
                "exact node request order");
        if (i > 0U)
            require(live[static_cast<std::size_t>(q.root_raw - 101U)], "parent held in fake");
        if (i == 1U && fault == Fault::duplicate_raw)
            return {0U, 0U, 1U, 101U};
        if (i == 1U && fault == Fault::missing)
            return {0xc0000034U, 0xc0000034U, 0U, 0U};
        if (i == 1U && fault == Fault::share_unknown)
            return {0xc0000043U, 0xffffffffU, std::numeric_limits<std::uint64_t>::max(), 0U};
        live[i] = true;
        return {0U, 0U, 1U, 101U + i};
    }
    [[nodiscard]] std::uint32_t file_type(std::uint64_t raw) noexcept override {
        op();
        const auto i = node(raw);
        const auto mark = ++marks[i];
        if (i == 0U && mark == 2U && fault == Fault::parent_pre)
            return 3U;
        if (i == 0U && mark == 3U && (fault == Fault::parent_post || fault == Fault::parent_post_close))
            return 3U;
        if (i == 0U && mark == 3U && fault == Fault::parent_post_unknown)
            return 0U;
        if (i == 3U && fault == Fault::mark_refuse)
            return 3U;
        if (i == 2U && mark >= 3U) {
            require(mark <= 6U, "closed destination mark ordinal");
            if (mark == 3U && pre_refusal()) {
                event("pre0-refused");
                return 3U;
            }
            if (mark == 4U && post_refusal()) {
                event("post0-refused");
                return 3U;
            }
            if (mark == 4U && fault == Fault::post_probe_unknown) {
                event("post0-unknown");
                return 0U;
            }
            constexpr std::array<std::string_view, 4U> normal{"pre0", "post0", "pre1", "post1"};
            event(normal[mark - 3U]);
        }
        return 1U;
    }
    [[nodiscard]] n::BoolResult file_info(std::uint64_t raw, n::FileInfo info, Output out) noexcept override {
        op();
        const auto i = node(raw);
        const auto& s = raw_rows[i];
        switch (info) {
        case n::FileInfo::identity:
            require(out.size() == 24U, "FileID extent");
            if (i == 3U && fault == Fault::mark_invalid)
                return {0, 6U};
            copy_hex(out, i == 1U && fault == Fault::duplicate_id ? raw_rows[0U].id : s.id);
            break;
        case n::FileInfo::attributes:
            require(out.size() == 8U, "attribute extent");
            copy_hex(out, s.attr);
            break;
        case n::FileInfo::basic:
            require(out.size() == 40U, "basic extent");
            copy_hex(out, s.basic);
            if (i == 3U && marks[i] == 6U && fault == Fault::final_mark_changed)
                out[16U] = Byte{0xbbU} ^ Byte { 1U };
            break;
        case n::FileInfo::standard:
            require(out.size() == 24U, "standard extent");
            copy_hex(out, s.standard);
            break;
        case n::FileInfo::name:
            require(out.size() == 1024U, "relative name extent");
            copy_hex(out, s.filename);
            break;
        case n::FileInfo::streams:
            require(out.size() == 1024U, "stream extent");
            copy_hex(out, s.stream);
            return {s.stream_bool, s.stream_error};
        case n::FileInfo::case_sensitive:
            require(out.size() == 4U && i != 3U && i != 5U, "directory case extent");
            copy_hex(out, s.caseinfo);
            break;
        }
        return {1, 0U};
    }
    [[nodiscard]] n::CountResult final_name(std::uint64_t raw, std::uint32_t flags, Output out) noexcept override {
        op();
        const auto i = node(raw);
        require(flags == 2U && out.size() == 1024U, "fixed normalized NT name");
        const auto& s = raw_rows[i];
        copy_hex(out, s.finalname);
        return {s.count, 0U};
    }
    [[nodiscard]] n::VolumeResult volume(std::uint64_t raw, Output out) noexcept override {
        op();
        const auto i = node(raw);
        const auto& s = raw_rows[i];
        require(out.size() == 32U, "fixed fs name");
        copy_hex(out, s.fs);
        return {{1, 0U}, s.component, s.flags, s.serial};
    }
    [[nodiscard]] n::ExtentResult owner_dacl(std::uint64_t raw, std::uint32_t security, Output out) noexcept override {
        op();
        const auto i = node(raw);
        const auto& s = raw_rows[i];
        require(i == 2U && security == 5U && out.size() == 65536U, "exact destination ACL allocation");
        copy_hex(out, s.acl);
        if (marks[2U] == 3U && fault == Fault::stop_probe) {
            stop_.store(true, std::memory_order_relaxed);
            event("stop-before-open0");
        }
        return {{1, 0U}, s.acl_extent};
    }
    [[nodiscard]] n::PositionResult position(std::uint64_t raw, std::int64_t distance,
                                             std::uint32_t method) noexcept override {
        op();
        const auto i = node(raw);
        require((i == 3U || i == 5U) && distance == 0 && (method == 0U || method == 1U),
                "same-held synchronous cursor");
        if (method == 0U) {
            require(++seeks[i] <= 2U, "two pass seek");
            if (i == 3U && fault == Fault::seek_unknown)
                return {{0, 6U}, -1};
            cursor[i] = 0U;
        }
        return {{1, 0U}, static_cast<std::int64_t>(cursor[i])};
    }
    [[nodiscard]] n::ExtentResult read_file(std::uint64_t raw, Output out) noexcept override {
        op();
        const auto i = node(raw);
        require((i == 3U || i == 5U) && seeks[i] > 0U && seeks[i] <= 2U && cursor[i] <= raw_rows[i].logical,
                "same-held read");
        const auto remaining = raw_rows[i].logical - cursor[i];
        require(out.size() == (remaining == 0U ? 1U : std::min(snap::scratch_bytes, remaining)) &&
                    std::all_of(out.begin(), out.end(), [](Byte b) { return b == Byte{}; }),
                "exact read buffer");
        const auto count = std::min(out.size(), remaining);
        for (std::size_t j = 0U; j < count; ++j) {
            const auto at = cursor[i] + j;
            out[j] = static_cast<Byte>(i == 3U ? 0x41U + at : (at * 73U + 19U) % 256U);
            if (i == 3U && seeks[i] == 2U && at == 0U && fault == Fault::digest_changed)
                out[j] = Byte{0x58U};
        }
        cursor[i] += count;
        return {{1, 0U}, static_cast<std::uint32_t>(count)};
    }
    [[nodiscard]] n::BoolResult close(std::uint64_t raw) noexcept override {
        op();
        if (raw == 777U) {
            require(process_live && !thread_live && !probe_live &&
                        std::none_of(live.begin(), live.end(), [](bool b) { return b; }),
                    "primary closes after known nodes");
            ++primary_closes;
            if (fault == Fault::primary_close_unknown || fault == Fault::gate_token_close_unknown) {
                event("token-unknown");
                return {0, 6U};
            }
            process_live = false;
            event("token-known");
            return {1, 0U};
        }
        if (raw == 778U) {
            require(thread_live && !process_live && node_opens == 0U, "thread token first");
            ++thread_closes;
            if (fault == Fault::thread_close_unknown)
                return {0, 6U};
            thread_live = false;
            return {1, 0U};
        }
        if (raw == 401U) {
            require(probe_live, "known transient probe");
            ++probe_closes;
            if (fault == Fault::probe_close_unknown || fault == Fault::post_refuse_probe_close_unknown) {
                event("probe-close-unknown");
                return {0, 6U};
            }
            probe_live = false;
            event("probe-close-known");
            return {1, 0U};
        }
        const auto i = node(raw);
        require(!probe_live && close_count < close_order.size(), "reverse close known slot");
        for (std::size_t j = i + 1U; j < live.size(); ++j)
            require(!live[j], "reverse close order");
        close_order[close_count++] = static_cast<int>(i);
        if ((i == 1U && fault == Fault::parent_post_close) || (i == 4U && fault == Fault::gate_node_close_unknown) ||
            (i == 5U &&
             (fault == Fault::conflict_node_close_unknown || fault == Fault::final_refused_node_close_unknown))) {
            event(close_unknown[i]);
            return {0, 6U};
        }
        live[i] = false;
        event(close_known[i]);
        return {1, 0U};
    }
};

void execute(const Scenario& c, std::span<const std::string_view> expected_events = {}) {
    current_case = c.name;
    std::atomic_bool stop{false};
    const std::array<std::string_view, 2U> roster{"a", "docs/note.txt"};
    snap::Plan plan;
    require(snap::make_plan({"Q:\\Input", "Q:\\Output", "final.flzip", "stage.tmp", roster}, plan, stop) ==
                snap::PlanStatus::ok,
            "exact fixture plan");
    Fake fake(c.fault, stop);
    n::Session session(plan, fake, std::as_bytes(std::span<const Fake>(&fake, 1U)), stop);
    require(session.receipt().result == SessionCode::unused && session.digests().empty(), "no initial publication");
    auto result = session.observe();
    if (c.observe_ready) {
        require(result.result == SessionCode::ready && result.neutral == Status::ready &&
                    result.gate == GateReason::none && !result.sticky_unknown && result.live_raw == 7U &&
                    result.unknown_raw == 0U && result.hash_blocks == 132U && fake.probe_opens == 2U &&
                    fake.primary_closes == 0U && fake.close_count == 0U && session.logical_extent() == 4100U &&
                    session.digests().size() == 2U,
                "externally ready only after final gate");
        for (std::size_t i = 0U; i < 2U; ++i) {
            Digest expected{};
            copy_hex(expected, expected_hashes[i]);
            require(session.digests()[i] == expected, "source digest exact");
        }
        result = session.retire();
    }
    // Failure-only finite typed diagnostic for the invented fixture. The
    // exact original assertion below remains unchanged. No raw owner,
    // address, user path, SID, token contents or archive bytes are emitted.
    if (result.result != c.result || result.neutral != c.neutral || result.gate != c.gate ||
        result.sticky_unknown != c.unknown) {
        std::fprintf(stderr,
                     "ZIP_USER_ROOT_SESSION_DIAG result=%u/%u neutral=%u/%u gate=%u/%u sticky=%u/%u "
                     "semantic=%zu/%zu live=%zu unknown=%zu conflict=%u/%u "
                     "opens=%zu/%zu probes=%zu/%zu probeClose=%zu/%zu threadClose=%zu/%zu "
                     "primaryClose=%zu/%zu nodeClose=%zu/%zu\n",
                     static_cast<unsigned>(result.result), static_cast<unsigned>(c.result),
                     static_cast<unsigned>(result.neutral), static_cast<unsigned>(c.neutral),
                     static_cast<unsigned>(result.gate), static_cast<unsigned>(c.gate),
                     static_cast<unsigned>(result.sticky_unknown), static_cast<unsigned>(c.unknown),
                     result.semantic_calls, fake.calls, result.live_raw, result.unknown_raw,
                     static_cast<unsigned>(result.exact_conflict),
                     static_cast<unsigned>(c.result == SessionCode::destination_conflict), fake.node_opens, c.nodes,
                     fake.probe_opens, c.probes, fake.probe_closes, c.probe_close, fake.thread_closes, c.thread_close,
                     fake.primary_closes, c.primary_close, fake.close_count, c.close_count);
    }
    require(result.result == c.result && result.neutral == c.neutral && result.gate == c.gate &&
                result.sticky_unknown == c.unknown,
            c.name);
    require(result.exact_conflict == (c.result == SessionCode::destination_conflict), "no false conflict");
    require(result.semantic_calls == fake.calls && result.semantic_calls <= n::max_semantic_operations &&
                result.hash_blocks <= 2U * n::max_hash_blocks_one_pass &&
                result.live_raw + result.unknown_raw <= n::max_native_owners,
            "bounded exact callback count");
    require(fake.node_opens == c.nodes && fake.probe_opens == c.probes && fake.probe_closes == c.probe_close &&
                fake.thread_closes == c.thread_close && fake.primary_closes == c.primary_close &&
                fake.close_count == c.close_count &&
                std::equal(fake.close_order.begin(),
                           fake.close_order.begin() + static_cast<std::ptrdiff_t>(fake.close_count),
                           c.close_order.begin()),
            "exact owner call/retirement projection");
    if (!c.unknown)
        require(result.live_raw == 0U && result.unknown_raw == 0U && !fake.process_live && !fake.thread_live &&
                    !fake.probe_live && std::none_of(fake.live.begin(), fake.live.end(), [](bool v) { return v; }),
                "known all retire");
    require(session.digests().empty() && session.logical_extent() == 0U, "no terminal publication");
    if (!expected_events.empty())
        require(fake.event_count == expected_events.size() &&
                    std::equal(expected_events.begin(), expected_events.end(), fake.events.begin()),
                "late event order exact");
    const auto frozen = fake.calls;
    require(session.observe().result == result.result && session.retire().result == result.result &&
                fake.calls == frozen,
            "no terminal successor");
}
}  // namespace

int main() {
    for (const auto& c : original_scenarios)
        execute(c);
    for (const auto& c : late_scenarios)
        execute(c.scenario, std::span<const std::string_view>(c.events).first(c.event_count));
    // The full concrete call-object allocation is a trusted caller range.
    // The outer gate refuses an empty span before any callback.
    {
        current_case = "outer range";
        std::atomic_bool stop{false};
        const std::array<std::string_view, 2U> roster{"a", "docs/note.txt"};
        snap::Plan plan;
        require(snap::make_plan({"Q:\\Input", "Q:\\Output", "final.flzip", "stage.tmp", roster}, plan, stop) ==
                    snap::PlanStatus::ok,
                "range plan");
        Fake fake(Fault::none, stop);
        n::Session session(plan, fake, {}, stop);
        for (unsigned i = 0U; i < 2U; ++i)
            require(session.observe().result == SessionCode::input && session.retire().result == SessionCode::input &&
                        session.receipt().result == SessionCode::input && fake.calls == 0U && session.digests().empty(),
                    "disjoint terminal input: empty call allocation");
    }
    {
        current_case = "not-ready disjoint plan";
        std::atomic_bool stop{false};
        snap::Plan plan;
        Fake fake(Fault::none, stop);
        n::Session session(plan, fake, std::as_bytes(std::span<const Fake>(&fake, 1U)), stop);
        for (unsigned i = 0U; i < 2U; ++i)
            require(session.observe().result == SessionCode::input && session.retire().result == SessionCode::input &&
                        session.receipt().result == SessionCode::input && fake.calls == 0U && session.digests().empty(),
                    "disjoint terminal input: not-ready plan");
    }
    {
        current_case = "overlapping own representation";
        std::atomic_bool stop{false};
        const std::array<std::string_view, 2U> roster{"a", "docs/note.txt"};
        snap::Plan plan;
        require(snap::make_plan({"Q:\\Input", "Q:\\Output", "final.flzip", "stage.tmp", roster}, plan, stop) ==
                    snap::PlanStatus::ok,
                "overlap fixture plan");
        Fake fake(Fault::none, stop);
        alignas(n::Session) std::array<Byte, sizeof(n::Session)> own{};
        auto* const session = std::construct_at(reinterpret_cast<n::Session*>(own.data()), plan, fake, View(own), stop);
        for (unsigned i = 0U; i < 2U; ++i)
            require(
                session->observe().result == SessionCode::input && session->retire().result == SessionCode::unused &&
                    session->receipt().result == SessionCode::unused && fake.calls == 0U && session->digests().empty(),
                "overlap input: no representation mutation or callback");
        std::destroy_at(session);
    }
    std::printf("ZIP_USER_ROOT_NATIVE_ADAPTER_SESSION_R0 original=%zu late=%zu checks=%zu native=NOT_RUN user=NOT_READ "
                "output=NOT_RUN\n",
                original_scenarios.size(), late_scenarios.size(), checks);
    return 0;
}

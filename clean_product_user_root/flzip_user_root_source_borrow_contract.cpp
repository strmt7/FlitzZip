#include "flzip_user_root_source_borrow.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace n = snap::native_adapter;
namespace raw = snap::raw;
namespace create = flitzzip::clean_raw_v1_create;
namespace rec = snap::win32_records;
namespace {
using n::BorrowCode;
using n::SessionCode;
using snap::Byte;
using snap::Digest;
using snap::Output;
std::size_t checks{};
std::string_view current_case{};
void require(bool v, std::string_view why) noexcept {
    ++checks;
    if (v)
        return;
    std::fprintf(stderr, "source borrow fixture %.*s: %.*s\n", static_cast<int>(current_case.size()),
                 current_case.data(), static_cast<int>(why.size()), why.data());
    std::exit(1);
}
unsigned digit(char c) noexcept {
    if (c >= '0' && c <= '9')
        return static_cast<unsigned>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<unsigned>(c - 'a' + 10);
    require(false, "hex");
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
constexpr std::array<std::u16string_view, 6U> object_names{u"\\??\\Q:\\", u"Input", u"Output",
                                                           u"a",          u"docs",  u"note.txt"};
constexpr std::array<std::uint64_t, 6U> parent_raw{0U, 101U, 101U, 102U, 102U, 105U};
constexpr std::array<std::uint32_t, 6U> desired_access{0x1000a1U, 0x1000a1U, 0x1200a1U,
                                                       0x100081U, 0x1000a1U, 0x100081U};

enum class Fault {
    none,
    empty_first,
    not_ready,
    attach_stop,
    wrong_record,
    map_open,
    stop_read,
    wrong_close,
    seek_unknown,
    read_refuse,
    read_unknown,
    overcount,
    post_unknown,
    short_read,
    nonzero_eof,
    digest_first,
    post_mark,
    caller_changed,
    digest_verify,
    map_finish,
    stop_finish
};
struct Case {
    std::string_view name;
    Fault fault;
    std::size_t semantic, opens, reads, verified, closes, blocks;
    BorrowCode result;
    bool retire, integrity, unknown;
};
constexpr std::array<Case, 21U> cases{{
    {"positive-same-held-four-pass", Fault::none, 486U, 2U, 2U, 2U, 2U, 132U, BorrowCode::complete, true, false, false},
    {"empty-first-member", Fault::empty_first, 480U, 2U, 2U, 2U, 2U, 132U, BorrowCode::complete, true, false, false},
    {"session-not-ready", Fault::not_ready, 0U, 0U, 0U, 0U, 0U, 0U, BorrowCode::input, false, false, false},
    {"stop-before-attach", Fault::attach_stop, 0U, 0U, 0U, 0U, 0U, 0U, BorrowCode::stopped, true, false, false},
    {"wrong-exact-record", Fault::wrong_record, 6U, 0U, 0U, 0U, 0U, 0U, BorrowCode::unknown, false, false, true},
    {"known-map-refusal-open0", Fault::map_open, 8U, 0U, 0U, 0U, 0U, 0U, BorrowCode::known_refused, true, false, false},
    {"stop-after-logical-opens", Fault::stop_read, 94U, 2U, 0U, 0U, 2U, 0U, BorrowCode::stopped, true, false, false},
    {"wrong-close-order", Fault::wrong_close, 94U, 2U, 0U, 0U, 0U, 0U, BorrowCode::unknown, false, false, true},
    {"seek-native-unknown", Fault::seek_unknown, 134U, 2U, 0U, 0U, 0U, 0U, BorrowCode::unknown, false, false, true},
    {"read-known-refusal", Fault::read_refuse, 136U, 2U, 0U, 0U, 2U, 0U, BorrowCode::known_refused, true, false, false},
    {"read-native-unknown", Fault::read_unknown, 136U, 2U, 0U, 0U, 0U, 0U, BorrowCode::unknown, false, false, true},
    {"read-count-over-request", Fault::overcount, 136U, 2U, 0U, 0U, 0U, 0U, BorrowCode::unknown, false, false, true},
    {"post-position-unknown", Fault::post_unknown, 137U, 2U, 0U, 0U, 0U, 0U, BorrowCode::unknown, false, false, true},
    {"short-success-count", Fault::short_read, 137U, 2U, 0U, 0U, 2U, 0U, BorrowCode::known_refused, true, false, false},
    {"nonzero-eof", Fault::nonzero_eof, 140U, 2U, 0U, 0U, 2U, 0U, BorrowCode::known_refused, true, false, false},
    {"first-pass-changed-digest", Fault::digest_first, 179U, 2U, 0U, 0U, 2U, 1U, BorrowCode::integrity, true, true,
     false},
    {"post-mark-refusal-dominates-mismatch", Fault::post_mark, 179U, 2U, 0U, 0U, 2U, 1U, BorrowCode::known_refused,
     true, false, false},
    {"caller-byte-comparison-changed", Fault::caller_changed, 372U, 2U, 2U, 0U, 2U, 67U, BorrowCode::integrity, true,
     true, false},
    {"verify-native-digest-changed", Fault::digest_verify, 372U, 2U, 2U, 0U, 2U, 67U, BorrowCode::integrity, true, true,
     false},
    {"final-map-refusal", Fault::map_finish, 482U, 2U, 2U, 2U, 2U, 132U, BorrowCode::known_refused, true, false, false},
    {"stop-before-finish", Fault::stop_finish, 480U, 2U, 2U, 2U, 2U, 132U, BorrowCode::stopped, true, false, false},
}};
class Fake final : public n::NativeCalls {
  public:
    explicit Fake(Fault f) noexcept : fault(f) {}
    Fault fault;
    bool borrowing{}, process_live{}, source_only{};
    std::size_t calls{}, borrow_calls{}, node_opens{}, probe_opens{}, raw_closes{};
    std::array<bool, 6U> live{};
    std::array<std::size_t, 6U> seeks{}, cursor{};
    void op() noexcept {
        ++calls;
        if (borrowing)
            ++borrow_calls;
    }
    [[nodiscard]] std::size_t node(std::uint64_t raw) const noexcept {
        require(raw >= 101U && raw <= 106U && live[static_cast<std::size_t>(raw - 101U)], "held raw fake node");
        return static_cast<std::size_t>(raw - 101U);
    }
    [[nodiscard]] std::size_t extent(std::size_t i) const noexcept {
        return fault == Fault::empty_first && i == 3U ? 0U : raw_rows[i].logical;
    }
    [[nodiscard]] std::uint64_t current_thread() noexcept override {
        op();
        return std::numeric_limits<std::uint64_t>::max() - 1U;
    }
    [[nodiscard]] n::HandleResult thread_token(std::uint64_t pseudo, std::uint32_t access,
                                               bool self) noexcept override {
        op();
        require(pseudo == std::numeric_limits<std::uint64_t>::max() - 1U && access == 8U && self,
                "no thread impersonation");
        return {{0, 1008U}, 0U};
    }
    [[nodiscard]] std::uint64_t current_process() noexcept override {
        op();
        return std::numeric_limits<std::uint64_t>::max();
    }
    [[nodiscard]] n::HandleResult process_token(std::uint64_t pseudo, std::uint32_t access) noexcept override {
        op();
        require(!borrowing && pseudo == std::numeric_limits<std::uint64_t>::max() && access == 8U && !process_live,
                "once process token");
        process_live = true;
        return {{1, 0U}, 777U};
    }
    [[nodiscard]] n::UserResult token_user(std::uint64_t raw, Output out) noexcept override {
        op();
        require(raw == 777U && process_live && out.size() == 512U, "token user");
        copy_hex(out, token_user_hex);
        return {{1, 0U}, 44U, 68719476736ULL};
    }
    [[nodiscard]] n::ExtentResult token_statistics(std::uint64_t raw, Output out) noexcept override {
        op();
        require(raw == 777U && process_live && out.size() == 56U, "token stats");
        copy_hex(out, token_stats_hex);
        return {{1, 0U}, 56U};
    }
    [[nodiscard]] n::CountResult dos_device(char drive, Output out) noexcept override {
        op();
        require(drive == 'Q' && out.size() == 128U, "mapped drive");
        const auto changed = borrowing && ((fault == Fault::map_open && borrow_calls == 7U) ||
                                           (fault == Fault::map_finish && borrow_calls == 481U));
        copy_hex(out, changed ? device_43_hex : device_42_hex);
        return {26U, 0U};
    }
    [[nodiscard]] std::uint32_t drive_type(char drive) noexcept override {
        op();
        require(drive == 'Q', "fixed drive");
        return 3U;
    }
    [[nodiscard]] rec::OpenReceipt open(const n::OpenRequest& q) noexcept override {
        op();
        require(!borrowing && q.share == 1U && q.disposition == 1U && q.options == 0x00200020U &&
                    q.object_attributes == 0U && q.file_attributes == 0U && q.allocation_null && q.security_null &&
                    q.qos_null && q.ea_null && q.ea_length == 0U && q.unicode_bytes == q.name().size() * 2U &&
                    q.unicode_maximum == q.unicode_bytes + 2U && q.object_size < q.object.size() &&
                    q.object[q.object_size] == u'\0',
                "prior exact read-only open shape");
        if (q.desired_access == 0x100080U) {
            if (source_only)
                require(false, "source-only must never request destination absence");
            const auto i = probe_opens++;
            require(i < 2U && q.root_raw == 103U && live[2U] && q.name() == (i == 0U ? u"final.flzip" : u"stage.tmp"),
                    "prior exact absence observation");
            return {0xc0000034U, 0xc0000034U, 0U, 0U};
        }
        const auto ordinal = node_opens++;
        const auto i = source_only && ordinal >= 2U ? ordinal + 1U : ordinal;
        require(i < object_names.size() && q.name() == object_names[i] && q.root_raw == parent_raw[i] &&
                    q.desired_access == desired_access[i] && !live[i],
                "prior exact node order");
        live[i] = true;
        return {0U, 0U, 1U, 101U + i};
    }
    [[nodiscard]] std::uint32_t file_type(std::uint64_t raw) noexcept override {
        op();
        static_cast<void>(node(raw));
        return 1U;
    }
    [[nodiscard]] n::BoolResult file_info(std::uint64_t raw, n::FileInfo info, Output out) noexcept override {
        op();
        const auto i = node(raw);
        const auto& s = raw_rows[i];
        switch (info) {
        case n::FileInfo::identity:
            require(out.size() == 24U, "FileID extent");
            copy_hex(out, s.id);
            break;
        case n::FileInfo::attributes:
            require(out.size() == 8U, "attribute extent");
            copy_hex(out, s.attr);
            break;
        case n::FileInfo::basic:
            require(out.size() == 40U, "basic extent");
            copy_hex(out, s.basic);
            if (borrowing && fault == Fault::post_mark && borrow_calls == 174U && i == 3U)
                out[16U] ^= Byte{1U};
            break;
        case n::FileInfo::standard:
            require(out.size() == 24U, "standard extent");
            copy_hex(out, s.standard);
            if (fault == Fault::empty_first && i == 3U)
                std::fill_n(out.begin() + 8, 8U, Byte{});
            break;
        case n::FileInfo::name:
            require(out.size() == 1024U, "name extent");
            copy_hex(out, s.filename);
            break;
        case n::FileInfo::streams:
            require(out.size() == 1024U, "stream extent");
            copy_hex(out, s.stream);
            if (fault == Fault::empty_first && i == 3U)
                std::fill_n(out.begin() + 8, 8U, Byte{});
            return {s.stream_bool, s.stream_error};
        case n::FileInfo::case_sensitive:
            require(out.size() == 4U && i != 3U && i != 5U, "directory case");
            copy_hex(out, s.caseinfo);
            break;
        }
        return {1, 0U};
    }
    [[nodiscard]] n::CountResult final_name(std::uint64_t raw, std::uint32_t flags, Output out) noexcept override {
        op();
        const auto i = node(raw);
        require(flags == 2U && out.size() == 1024U, "normalized name");
        copy_hex(out, raw_rows[i].finalname);
        return {raw_rows[i].count, 0U};
    }
    [[nodiscard]] n::VolumeResult volume(std::uint64_t raw, Output out) noexcept override {
        op();
        const auto i = node(raw);
        const auto& s = raw_rows[i];
        require(out.size() == 32U, "fs extent");
        copy_hex(out, s.fs);
        return {{1, 0U}, s.component, s.flags, s.serial};
    }
    [[nodiscard]] n::ExtentResult owner_dacl(std::uint64_t raw, std::uint32_t security, Output out) noexcept override {
        op();
        const auto i = node(raw);
        require(!borrowing && i == 2U && security == 5U && out.size() == 65536U, "prior destination ACL only");
        copy_hex(out, raw_rows[i].acl);
        return {{1, 0U}, raw_rows[i].acl_extent};
    }
    [[nodiscard]] n::PositionResult position(std::uint64_t raw, std::int64_t distance,
                                             std::uint32_t method) noexcept override {
        op();
        const auto i = node(raw);
        require((i == 3U || i == 5U) && distance == 0 && (method == 0U || method == 1U), "same held position");
        if (borrowing && ((fault == Fault::seek_unknown && borrow_calls == 134U) ||
                          (fault == Fault::post_unknown && borrow_calls == 137U)))
            return {{0, 6U}, -1};
        if (method == 0U) {
            require(++seeks[i] <= (borrowing ? 4U : 2U), "exact fresh seeks");
            cursor[i] = 0U;
        }
        return {{1, 0U}, static_cast<std::int64_t>(cursor[i])};
    }
    [[nodiscard]] n::ExtentResult read_file(std::uint64_t raw, Output out) noexcept override {
        op();
        const auto i = node(raw);
        require((i == 3U || i == 5U) && seeks[i] > 0U && seeks[i] <= (borrowing ? 4U : 2U) && cursor[i] <= extent(i),
                "same-held read request");
        const auto remaining = extent(i) - cursor[i];
        require(out.size() == (remaining == 0U ? 1U : std::min(snap::scratch_bytes, remaining)) &&
                    std::all_of(out.begin(), out.end(), [](Byte b) { return b == Byte{}; }),
                "exact initialized private scratch");
        if (borrowing && borrow_calls == 136U) {
            if (fault == Fault::read_refuse)
                return {{0, 5U}, 0U};
            if (fault == Fault::read_unknown)
                return {{0, 6U}, 0U};
            if (fault == Fault::overcount)
                return {{1, 0U}, static_cast<std::uint32_t>(out.size() + 1U)};
        }
        auto count = std::min(out.size(), remaining);
        if (borrowing && borrow_calls == 136U && fault == Fault::short_read)
            --count;
        if (borrowing && borrow_calls == 139U && fault == Fault::nonzero_eof)
            count = 1U;
        for (std::size_t j = 0U; j < count; ++j) {
            const auto at = cursor[i] + j;
            out[j] = static_cast<Byte>(i == 3U ? 0x41U + at : (at * 73U + 19U) % 256U);
            if (borrowing && j == 0U &&
                ((borrow_calls == 136U && (fault == Fault::digest_first || fault == Fault::post_mark)) ||
                 (borrow_calls == 329U && fault == Fault::digest_verify)))
                out[j] = Byte{0x58U};
        }
        cursor[i] += count;
        return {{1, 0U}, static_cast<std::uint32_t>(count)};
    }
    [[nodiscard]] n::BoolResult close(std::uint64_t raw) noexcept override {
        op();
        require(!borrowing, "logical close is never a native close");
        ++raw_closes;
        if (raw == 777U) {
            require(process_live && std::none_of(live.begin(), live.end(), [](bool x) { return x; }),
                    "primary after nodes");
            process_live = false;
            return {1, 0U};
        }
        const auto i = node(raw);
        for (std::size_t j = i + 1U; j < live.size(); ++j)
            require(!live[j], "exact raw reverse close");
        live[i] = false;
        return {1, 0U};
    }
};

void execute(const Case& c, bool source_only = false) {
    current_case = c.name;
    snap::Plan plan;
    std::atomic_bool stop{false};
    const std::array<std::string_view, 2U> names{"a", "docs/note.txt"};
    require(snap::make_plan({"Q:\\Input", "Q:\\Output", "final.flzip", "stage.tmp", names}, plan, stop) ==
                snap::PlanStatus::ok,
            "original exact invented roster");
    Fake fake(c.fault);
    fake.source_only = source_only;
    snap::SourceRoster selection;
    std::optional<n::Session> holder;
    if (source_only) {
        require(snap::derive_source_roster(plan, selection) == snap::SourceRosterStatus::ok &&
                    selection.count() == 5U && !selection.contains(2U),
                "exact source-only roster");
        holder.emplace(plan, selection, fake, std::as_bytes(std::span<const Fake>(&fake, 1U)), stop);
    } else
        holder.emplace(plan, fake, std::as_bytes(std::span<const Fake>(&fake, 1U)), stop);
    auto& session = *holder;
    if (c.fault != Fault::not_ready) {
        const auto ready = session.observe();
        require(ready.result == SessionCode::ready && ready.live_raw == (source_only ? 6U : 7U) &&
                    ready.hash_blocks == 132U &&
                    session.logical_extent() == (c.fault == Fault::empty_first ? 4097U : 4100U),
                "prior exact same-held ready");
        for (std::size_t i = 0U; i < 2U; ++i) {
            Digest wanted{};
            const auto hex = (i == 0U && c.fault == Fault::empty_first)
                                 ? std::string_view("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")
                                 : expected_hashes[i];
            copy_hex(wanted, hex);
            require(session.digests()[i] == wanted, "prior digest exact");
        }
    }
    if (source_only) {
        const auto retained = session.source_retention();
        require(retained.complete && retained.file_identity_owners == 5U && retained.raw_only_token_owners == 1U &&
                    fake.node_opens == 5U && fake.probe_opens == 0U && !fake.live[2U] && fake.raw_closes == 0U,
                "private complete source witnesses, raw-only token count");
    }
    const auto prior_calls = fake.calls;
    if (c.fault == Fault::attach_stop)
        stop.store(true, std::memory_order_relaxed);
    fake.borrowing = true;
    n::SourceBorrowBridge bridge(session);
    auto observed = bridge.begin();
    if (source_only)
        require(!session.source_retention().complete, "no ready witness receipt during logical borrow");
    std::array<create::Owner, 2U> owners{};
    std::array<Byte, 3U> first{};
    std::array<Byte, 4097U> second{};
    std::array<raw::Output, 2U> bodies{raw::Output(first).first(c.fault == Fault::empty_first ? 0U : 3U),
                                       raw::Output(second)};
    if (observed.result == BorrowCode::active) {
        const auto parent = bridge.source_parent();
        const auto roster = bridge.roster();
        require(roster.size() == 2U && parent.lease == 0x10001U && parent.identity.volume == 0x1122334455667788ULL &&
                    parent.identity.high == 0x0201U && parent.identity.low == 0x0101U && parent.ordinary_directory &&
                    parent.no_reparse && !parent.private_staging,
                "source only parent");
        require(roster[0U].path == "a" && roster[1U].path == "docs/note.txt" &&
                    roster[0U].extent == bodies[0U].size() && roster[1U].extent == bodies[1U].size() &&
                    roster[0U].identity == create::Identity{0x1122334455667788ULL, 0x0203U, 0x0103U} &&
                    roster[1U].identity == create::Identity{0x1122334455667788ULL, 0x0205U, 0x0105U},
                "exact source roster");
        std::size_t offset = 0U;
        for (std::size_t i = 0U; i < roster.size(); ++i) {
            create::SourceRecord record{};
            std::copy(roster[i].path.begin(), roster[i].path.end(), record.path.begin());
            record.path_size = roster[i].path.size();
            record.extent = roster[i].extent;
            record.offset = offset;
            record.identity = roster[i].identity;
            if (c.fault == Fault::wrong_record && i == 0U)
                record.path[0U] = 'x';
            const auto r = bridge.open_source(parent, record, owners[i]);
            if (r != create::Outcome::known_ok)
                break;
            require(owners[i].token == 0x20000U + i && owners[i].identity == roster[i].identity,
                    "exact logical owner only");
            offset += roster[i].extent;
        }
        if (bridge.receipt().result == BorrowCode::active) {
            const auto previous = fake.calls;
            require(session.retire().result == SessionCode::busy_borrow && fake.calls == previous,
                    "no raw retire during logical lease");
            if (c.fault == Fault::wrong_close)
                static_cast<void>(bridge.close_source(owners[0U]));
            if (c.fault == Fault::stop_read)
                stop.store(true, std::memory_order_relaxed);
            if (bridge.receipt().result == BorrowCode::active)
                for (std::size_t i = 0U; i < owners.size(); ++i) {
                    const auto read = bridge.read_source(owners[i], bodies[i]);
                    if (read.outcome != create::Outcome::known_ok)
                        break;
                    require(read.count == bodies[i].size() && read.eof, "exact source bytes known EOF");
                    if (i == 0U && !bodies[i].empty())
                        require(first == std::array<Byte, 3U>{Byte{0x41U}, Byte{0x42U}, Byte{0x43U}},
                                "first held bytes");
                    if (i == 1U)
                        for (std::size_t j = 0U; j < second.size(); ++j)
                            require(second[j] == static_cast<Byte>((j * 73U + 19U) % 256U), "second held bytes");
                }
            if (bridge.receipt().result == BorrowCode::active) {
                if (c.fault == Fault::caller_changed)
                    first[0U] ^= Byte{1U};
                for (std::size_t i = 0U; i < owners.size(); ++i)
                    if (bridge.verify_source(owners[i], bodies[i]) != create::Outcome::known_ok)
                        break;
            }
        }
        if (bridge.receipt().result != BorrowCode::unknown) {
            const auto live = bridge.receipt().logical_open;
            for (std::size_t i = live; i > 0U; --i)
                require(bridge.close_source(owners[i - 1U]) == create::Outcome::known_ok,
                        "known reverse logical close");
            if (c.fault == Fault::stop_finish)
                stop.store(true, std::memory_order_relaxed);
        }
    }
    observed = bridge.finish();
    if (observed.result != c.result || observed.semantic_calls != c.semantic || observed.hash_blocks != c.blocks ||
        observed.logical_open != c.opens || observed.read_complete != c.reads ||
        observed.verify_complete != c.verified || observed.logical_close != c.closes ||
        observed.independent_source_mismatch != c.integrity || observed.sticky_unknown != c.unknown)
        std::fprintf(stderr,
                     "BORROW_DIAG code=%u/%u semantic=%zu/%zu hash=%zu/%zu open=%zu/%zu read=%zu/%zu verify=%zu/%zu "
                     "close=%zu/%zu integrity=%u/%u sticky=%u/%u\n",
                     static_cast<unsigned>(observed.result), static_cast<unsigned>(c.result), observed.semantic_calls,
                     c.semantic, observed.hash_blocks, c.blocks, observed.logical_open, c.opens, observed.read_complete,
                     c.reads, observed.verify_complete, c.verified, observed.logical_close, c.closes,
                     static_cast<unsigned>(observed.independent_source_mismatch), static_cast<unsigned>(c.integrity),
                     static_cast<unsigned>(observed.sticky_unknown), static_cast<unsigned>(c.unknown));
    require(observed.result == c.result && observed.semantic_calls == c.semantic && observed.hash_blocks == c.blocks &&
                observed.logical_open == c.opens && observed.read_complete == c.reads &&
                observed.verify_complete == c.verified && observed.logical_close == c.closes &&
                observed.independent_source_mismatch == c.integrity && observed.sticky_unknown == c.unknown &&
                fake.borrow_calls == c.semantic && fake.calls == prior_calls + c.semantic && fake.raw_closes == 0U,
            "exact external source-only geometry and lifecycle");
    if (source_only) {
        const auto retained = session.source_retention();
        require(retained.complete == (c.result == BorrowCode::complete) &&
                    retained.file_identity_owners == (c.result == BorrowCode::complete ? 5U : 0U) &&
                    retained.raw_only_token_owners == (c.result == BorrowCode::complete ? 1U : 0U) &&
                    fake.probe_opens == 0U && !fake.live[2U] && fake.raw_closes == 0U,
                "source finish retains raw or sticky unknown");
    }
    const auto frozen = fake.calls;
    require(bridge.begin().result == c.result && bridge.finish().result == c.result && bridge.roster().empty() &&
                fake.calls == frozen,
            "terminal bridge no successor");
    fake.borrowing = false;
    const auto retired = session.retire();
    if (c.retire)
        require(retired.result == SessionCode::retired && retired.live_raw == 0U && retired.unknown_raw == 0U &&
                    fake.raw_closes == (source_only ? 6U : 7U) && fake.calls == frozen + (source_only ? 6U : 7U),
                "separate exact raw retirement");
    else if (c.unknown)
        require(retired.result == SessionCode::unknown && retired.sticky_unknown && fake.calls == frozen &&
                    fake.raw_closes == 0U && retired.live_raw + retired.unknown_raw == (source_only ? 6U : 7U),
                "unknown raw owners retained");
    else
        require(retired.result == SessionCode::unused && fake.calls == frozen, "no original Session acquisition");
}
}  // namespace
int main() {
    for (const auto& row : cases)
        execute(row);
    std::printf("ZIP_USER_ROOT_SOURCE_BORROW_R0 cases=%zu positive=2 logical=ONLY cap=%zu hashCap=%zu checks=%zu "
                "native=NOT_RUN output=NOT_RUN\n",
                cases.size(), n::max_borrow_semantic_operations, n::borrow_hash_blocks, checks);
    const auto prior = checks;
    execute(cases[0], true);
    execute(cases[1], true);
    execute(cases[10], true);
    std::printf("ZIP_SOURCE_ONLY_RETAINED_BORROW_R0 cases=3 positive=2 unknown=1 destinationCallbacks=0 fileOwners=5 "
                "rawOnlyToken=1 checks=%zu native=NOT_RUN output=NOT_RUN\n",
                checks - prior);
}

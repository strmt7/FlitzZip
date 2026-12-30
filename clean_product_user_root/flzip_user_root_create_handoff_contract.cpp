#include "flzip_user_root_create_handoff.hpp"
#include "flzip_user_root_join_fixture.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace n = snap::native_adapter;
namespace f = snap::join_fixture;
namespace create = flitzzip::clean_raw_v1_create;
namespace rec = snap::win32_records;
namespace {
using n::HandoffCode;
using snap::Byte;
using snap::Outcome;
using snap::Output;
using snap::View;
std::size_t checks{};
std::string_view active_name{};
void require(bool ok, const char* message) noexcept {
    ++checks;
    if (ok)
        return;
    std::fprintf(stderr, "joined handoff fixture %.*s: %s\n", static_cast<int>(active_name.size()), active_name.data(),
                 message);
    std::exit(1);
}
unsigned digit(char c) noexcept {
    if (c >= '0' && c <= '9')
        return static_cast<unsigned>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<unsigned>(c - 'a') + 10U;
    require(false, "hex digit");
    return 0U;
}
void hex(Output target, std::string_view text) noexcept {
    require(text.size() % 2U == 0U && text.size() / 2U <= target.size(), "hex extent");
    for (std::size_t k = 0U; k < text.size() / 2U; ++k)
        target[k] = static_cast<Byte>(digit(text[2U * k]) * 16U + digit(text[2U * k + 1U]));
}
void put(Output target, std::size_t at, std::size_t width, std::uint64_t value) noexcept {
    require(at <= target.size() && width <= target.size() - at && width <= 8U, "fixed record range");
    for (std::size_t j = 0U; j < width; ++j) {
        target[at + j] = static_cast<Byte>(value & 255U);
        value >>= 8U;
    }
    require(value == 0U, "integer record width");
}
bool zero(View b) noexcept {
    return std::all_of(b.begin(), b.end(), [](Byte a) { return a == Byte{}; });
}
std::u16string widen(std::string_view s, bool slash = false) {
    std::u16string result;
    result.reserve(s.size());
    for (const char c : s) {
        require(static_cast<unsigned char>(c) < 128U, "fixture ASCII");
        result.push_back(static_cast<char16_t>(slash && c == '/' ? '\\' : c));
    }
    return result;
}
void wide(Output out, std::size_t at, std::u16string_view name) noexcept {
    require(at <= out.size() && name.size() <= (out.size() - at) / 2U, "UTF16 allocation range");
    for (std::size_t i = 0U; i < name.size(); ++i)
        put(out, at + 2U * i, 2U, static_cast<std::uint16_t>(name[i]));
}
snap::Identity to_snap(const create::Identity& id) noexcept {
    return {id.volume, id.low, id.high};
}
constexpr std::string_view sid_hex = "010500000000000515000000010000000200000003000000e9030000";
// Independently spell the fixed synthetic token wire; the handoff does not call
// canonical_join_token to obtain its own expected parent witness.
snap::Digest fixture_token_digest() noexcept {
    constexpr std::array<Byte, 6U> prefix{Byte{0x46U}, Byte{0x4cU}, Byte{0x5aU}, Byte{0x4aU}, Byte{28U}, Byte{}};
    constexpr std::array<Byte, 28U> fixture_sid{
        Byte{1U}, Byte{5U}, Byte{},   Byte{}, Byte{},      Byte{},   Byte{},   Byte{5U}, Byte{21U}, Byte{},
        Byte{},   Byte{},   Byte{1U}, Byte{}, Byte{},      Byte{},   Byte{2U}, Byte{},   Byte{},    Byte{},
        Byte{3U}, Byte{},   Byte{},   Byte{}, Byte{0xe9U}, Byte{3U}, Byte{},   Byte{}};
    std::array<Byte, 58U> wire{};
    std::copy(prefix.begin(), prefix.end(), wire.begin());
    std::copy(fixture_sid.begin(), fixture_sid.end(), wire.begin() + 6U);
    // Three little-endian eight-byte fixture LUIDs: 256, 512 and 768.
    wire[35U] = Byte{1U};
    wire[43U] = Byte{2U};
    wire[51U] = Byte{3U};
    n::StreamHash hash;
    if (!hash.begin(wire.size()) || !hash.update(wire)) {
        require(false, "fixed fixture token hash input");
        return {};
    }
    const auto result = hash.finish(true);
    require(result.outcome == Outcome::known_ok && hash.blocks() == 2U && hash.retire(), "fixed fixture token hash");
    return result.digest;
}
constexpr std::u16string_view device_name = u"\\Device\\HarddiskVolume42";
constexpr std::uint64_t token_base = 68719476736ULL;
constexpr std::uint64_t transient_raw = 30001U;

enum class Fault {
    none,
    dest_refused,
    dest_unknown,
    dest_source_raw,
    dest_source_id,
    dest_token,
    dest_intermediate_raw,
    dest_intermediate_id,
    dest_parent,
    dest_close_preborrow,
    transient_leaf,
    transient_ancestor,
    transient_distinct,
    read_unknown,
    integrity,
    finish_stopped,
    finish_token,
    stop_before_stage,
    output_admit_unknown,
    stage_ancestor_raw,
    stage_ancestor_id,
    probe_ancestor_raw,
    probe_ancestor_id,
    stage_token,
    stage_source_raw,
    stage_source_id,
    stage_parent_raw,
    stage_parent_id,
    probe_token,
    probe_source_raw,
    probe_source_id,
    conflict,
    short_write,
    write_unknown,
    rename_refusal,
    rename_unknown,
    verify_unknown,
    close_unknown,
    dest_close_committed,
    source_close_committed,
    abort_incomplete,
    stop_after_publish,
    alias_representation,
    invalid_plan
};
struct Names {
    std::u16string relative, normalized, object;
};
struct FixtureState {
    const f::Case& c;
    const snap::Plan& plan;
    std::atomic_bool& stop;
    Fault fault;
    std::array<Names, snap::max_owners> names{};
    std::array<bool, snap::max_owners> source_live{};
    std::array<std::size_t, snap::max_owners> source_seeks{}, source_eof{}, source_cursor{};
    std::array<bool, n::destination_chain_max> dest_live{};
    std::vector<Byte> expected_wire, stage_wire;
    n::TokenIdentity token{};
    n::DeviceMapping mapping{};
    snap::Digest token_hash{}, security{};
    std::size_t all_calls{}, source_calls{}, dest_calls{}, output_calls{};
    std::size_t source_opened{}, source_closed{}, dest_opened{}, dest_closed{}, thread_closed{}, token_closed{};
    std::size_t post_complete_tokens{}, stage_created{}, probe_closed{}, stage_closed{}, rename_calls{}, erase_calls{};
    std::size_t extent{}, cursor{}, cold_begins{};
    std::int64_t parent_tick{20000}, stage_tick{30000};
    bool source_ready{}, process_live{}, thread_live{}, stage_live{}, probe_live{}, marked{}, at_final{}, halted{};
    bool fault_fired{};
    explicit FixtureState(const f::Case& fixture, const snap::Plan& p, std::atomic_bool& stop_flag, Fault mode)
        : c(fixture), plan(p), stop(stop_flag), fault(mode), expected_wire(c.complete), stage_wire(c.complete) {
        require(plan.ready() && c.logical + c.index_hex.size() / 2U + c.footer_hex.size() / 2U == c.complete,
                "complete wire geometry");
        for (std::size_t i = 0U; i < c.members.size(); ++i) {
            const auto& m = c.members[i];
            require(m.offset <= c.logical && m.extent <= c.logical - m.offset, "member geometry");
            for (std::size_t j = 0U; j < m.extent; ++j)
                expected_wire[m.offset + j] = f::payload(i, j);
        }
        hex(Output(expected_wire).subspan(c.logical), c.index_hex);
        hex(Output(expected_wire).last(c.footer_hex.size() / 2U), c.footer_hex);
        token.sid.length = 28U;
        hex(token.sid.bytes, sid_hex);
        token.token = 256U;
        token.authentication = 512U;
        token.modified = 768U;
        token_hash = fixture_token_digest();
        security[0] = Byte{2U};
        mapping.length = device_name.size();
        std::copy(device_name.begin(), device_name.end(), mapping.text.begin());
        for (std::size_t i = 0U; i < plan.count(); ++i) {
            const auto node = plan.node(i);
            auto& out = names[i];
            if (i < plan.absolute_count())
                out.relative = widen(node.path.substr(2U));
            else {
                out.relative = widen(plan.node(plan.source()).path.substr(2U));
                out.relative.push_back(u'\\');
                out.relative += widen(node.path, true);
            }
            out.normalized = std::u16string(device_name) + out.relative;
            if (node.kind == snap::Kind::drive)
                out.object = u"\\??\\" + widen(node.path);
            else {
                const auto slash = node.path.find_last_of("\\/");
                out.object = widen(node.path.substr(slash == std::string_view::npos ? 0U : slash + 1U));
            }
        }
    }
    void op(std::size_t& lane) noexcept {
        require(!halted, "no callback after unknown or retained terminal");
        ++all_calls;
        ++lane;
    }
    void fire(bool hold = false) noexcept {
        require(!fault_fired, "one directed fault");
        fault_fired = true;
        halted = hold;
    }
    [[nodiscard]] std::size_t member(snap::Index i) const noexcept {
        for (std::size_t j = 0U; j < c.members.size(); ++j)
            if (c.members[j].index == i)
                return j;
        require(false, "selected regular member");
        return 0U;
    }
    [[nodiscard]] std::size_t bytes(snap::Index i) const noexcept {
        return plan.node(i).kind == snap::Kind::regular ? c.members[member(i)].extent : 0U;
    }
    [[nodiscard]] bool all_four() const noexcept {
        return std::all_of(c.members.begin(), c.members.end(), [&](const f::Member& m) {
            return source_seeks[m.index] == 4U && source_eof[m.index] == 4U;
        });
    }
    [[nodiscard]] bool all_source_held() const noexcept {
        return process_live &&
               std::all_of(c.selected.begin(), c.selected.end(), [&](snap::Index i) { return source_live[i]; });
    }
    [[nodiscard]] bool all_destination_held() const noexcept {
        return dest_opened == c.dest.size() &&
               std::all_of(dest_live.begin(), dest_live.begin() + static_cast<std::ptrdiff_t>(c.dest.size()),
                           [](bool b) { return b; });
    }
    [[nodiscard]] bool no_destination_live() const noexcept {
        return std::none_of(dest_live.begin(), dest_live.end(), [](bool b) { return b; });
    }
    [[nodiscard]] snap::Index source_node(std::uint64_t raw) const noexcept {
        require(raw >= 10000U && raw - 10000U < plan.count(), "source raw range");
        const auto i = static_cast<snap::Index>(raw - 10000U);
        require(source_live[i], "source raw held");
        return i;
    }
    [[nodiscard]] snap::Mark source_mark(snap::Index i) const noexcept {
        const auto node = plan.node(i);
        snap::Mark m{};
        m.identity = to_snap(f::source_identity(i));
        if (node.parent != snap::no_node)
            m.parent = to_snap(f::source_identity(node.parent));
        m.kind = node.kind;
        m.extent = m.stream_extent = bytes(i);
        m.created = 1000 + static_cast<std::int64_t>(i);
        m.written = 3000 + static_cast<std::int64_t>(i);
        m.changed = 4000 + static_cast<std::int64_t>(i);
        m.attributes = node.kind == snap::Kind::regular ? 0x20U : 0x10U;
        m.links = 1U;
        m.streams =
            node.kind == snap::Kind::regular ? snap::StreamShape::closed_unnamed : snap::StreamShape::closed_none;
        m.local_ntfs = m.exact_name = m.ordinary = m.no_reparse = m.deny_write_delete = true;
        m.case_insensitive = node.kind != snap::Kind::regular;
        return m;
    }
    [[nodiscard]] n::DestinationObservation destination_mark(std::size_t i) const noexcept {
        const auto& row = c.dest[i];
        snap::Mark m{};
        m.identity = to_snap(row.identity);
        m.parent = to_snap(row.parent_identity);
        m.kind = snap::Kind::directory;
        m.created = 5000 + static_cast<std::int64_t>(i);
        m.written = 6000 + static_cast<std::int64_t>(i);
        m.changed = 7000 + static_cast<std::int64_t>(i);
        m.attributes = 0x10U;
        m.links = 1U;
        m.streams = snap::StreamShape::closed_none;
        m.local_ntfs = m.exact_name = m.ordinary = m.no_reparse = m.deny_write_delete = m.case_insensitive = true;
        const bool writable = i + 1U == c.dest.size();
        m.private_destination_acl = writable;
        return {Outcome::known_ok, m, writable ? security : snap::Digest{}, writable, writable, writable};
    }
    [[nodiscard]] n::ParentStable output_parent() const noexcept {
        const auto i = c.dest.size() - 1U;
        const auto& row = c.dest[i];
        const auto m = destination_mark(i).mark;
        return {row.identity, row.parent_identity,
                m.created,    m.attributes,
                token_hash,   security,
                true,         true,
                true,         true,
                true,         true};
    }
    [[nodiscard]] bool expected_source_output_ready() const noexcept {
        return source_ready && all_source_held() && all_destination_held() && all_four() &&
               post_complete_tokens >= 2U && !thread_live;
    }
    void expect_parent(std::uint64_t raw, std::string_view exact) const noexcept {
        require(raw == c.dest.back().raw && exact == c.destination && all_destination_held() && all_source_held(),
                "independent held destination leaf");
    }
};

class SourceCalls final : public n::NativeCalls {
  public:
    explicit SourceCalls(FixtureState& s) noexcept : s_(s) {}
    [[nodiscard]] std::uint64_t current_thread() noexcept override {
        s_.op(s_.source_calls);
        return std::numeric_limits<std::uint64_t>::max() - 1U;
    }
    [[nodiscard]] n::HandleResult thread_token(std::uint64_t pseudo, std::uint32_t access,
                                               bool self) noexcept override {
        s_.op(s_.source_calls);
        require(pseudo == std::numeric_limits<std::uint64_t>::max() - 1U && access == 8U && self,
                "native-shaped thread query");
        if (s_.source_ready && s_.all_destination_held() && !s_.fault_fired) {
            if (s_.fault == Fault::transient_leaf || s_.fault == Fault::transient_ancestor) {
                const auto raw = s_.fault == Fault::transient_leaf ? s_.c.dest.back().raw : s_.c.dest.front().raw;
                s_.fire(true);
                return {{1, 0U}, raw};
            }
            if (s_.fault == Fault::transient_distinct) {
                s_.thread_live = true;
                s_.fire();
                return {{1, 0U}, transient_raw};
            }
        }
        return {{0, 1008U}, 0U};
    }
    [[nodiscard]] std::uint64_t current_process() noexcept override {
        s_.op(s_.source_calls);
        require(!s_.source_ready, "process token acquired once");
        return std::numeric_limits<std::uint64_t>::max();
    }
    [[nodiscard]] n::HandleResult process_token(std::uint64_t pseudo, std::uint32_t access) noexcept override {
        s_.op(s_.source_calls);
        require(!s_.process_live && !s_.source_ready && pseudo == std::numeric_limits<std::uint64_t>::max() &&
                    access == 8U,
                "exact retained process token");
        s_.process_live = true;
        return {{1, 0U}, f::process_token};
    }
    [[nodiscard]] n::UserResult token_user(std::uint64_t raw, Output out) noexcept override {
        s_.op(s_.source_calls);
        require(raw == f::process_token && s_.process_live && out.size() == 512U && zero(out), "initialized TokenUser");
        put(out, 0U, 8U, token_base + 16U);
        hex(out.subspan(16U), sid_hex);
        return {{1, 0U}, 44U, token_base};
    }
    [[nodiscard]] n::ExtentResult token_statistics(std::uint64_t raw, Output out) noexcept override {
        s_.op(s_.source_calls);
        require(raw == f::process_token && s_.process_live && out.size() == 56U && zero(out),
                "initialized TokenStatistics");
        if (s_.source_ready && s_.all_four())
            ++s_.post_complete_tokens;
        std::uint64_t token = 256U;
        if (!s_.fault_fired && s_.post_complete_tokens == 2U) {
            if (s_.fault == Fault::finish_token) {
                s_.fire();
                token = 257U;
            }
            if (s_.fault == Fault::finish_stopped) {
                s_.fire();
                s_.stop.store(true, std::memory_order_relaxed);
            }
        }
        put(out, 0U, 8U, token);
        put(out, 8U, 8U, 512U);
        put(out, 24U, 4U, 1U);
        put(out, 48U, 8U, 768U);
        return {{1, 0U}, 56U};
    }
    [[nodiscard]] n::CountResult dos_device(char drive, Output out) noexcept override {
        s_.op(s_.source_calls);
        require(drive == 'Q' && out.size() == 128U && zero(out), "initialized drive mapping");
        wide(out, 0U, device_name);
        return {static_cast<std::uint32_t>(device_name.size() + 2U), 0U};
    }
    [[nodiscard]] std::uint32_t drive_type(char drive) noexcept override {
        s_.op(s_.source_calls);
        require(drive == 'Q', "fixed source drive");
        return 3U;
    }
    [[nodiscard]] rec::OpenReceipt open(const n::OpenRequest& request) noexcept override {
        s_.op(s_.source_calls);
        require(!s_.source_ready && s_.source_opened < s_.c.selected.size(), "only original selected source open");
        const auto i = s_.c.selected[s_.source_opened];
        const auto node = s_.plan.node(i);
        const auto parent = node.parent == snap::no_node ? 0U : f::source_raw(node.parent);
        require(request.root_raw == parent && request.name() == s_.names[i].object && request.share == 1U &&
                    request.disposition == 1U && request.options == 0x00200020U && request.object_attributes == 0U &&
                    request.file_attributes == 0U && request.allocation_null && request.security_null &&
                    request.qos_null && request.ea_null && request.ea_length == 0U &&
                    request.unicode_bytes == request.name().size() * 2U &&
                    request.unicode_maximum == request.unicode_bytes + 2U &&
                    request.object_size < request.object.size() && request.object[request.object_size] == u'\0' &&
                    request.desired_access == (node.kind == snap::Kind::regular ? 0x100081U : 0x1000a1U) &&
                    !s_.source_live[i] && (node.parent == snap::no_node || s_.source_live[node.parent]),
                "exact relative hold and access");
        s_.source_live[i] = true;
        ++s_.source_opened;
        return {0U, 0U, 1U, f::source_raw(i)};
    }
    [[nodiscard]] std::uint32_t file_type(std::uint64_t raw) noexcept override {
        s_.op(s_.source_calls);
        static_cast<void>(s_.source_node(raw));
        return 1U;
    }
    [[nodiscard]] n::BoolResult file_info(std::uint64_t raw, n::FileInfo info, Output out) noexcept override {
        s_.op(s_.source_calls);
        const auto i = s_.source_node(raw);
        const auto mark = s_.source_mark(i);
        require(zero(out), "initialized file-info");
        switch (info) {
        case n::FileInfo::identity:
            require(out.size() == 24U, "FileID extent");
            put(out, 0U, 8U, mark.identity.volume);
            put(out, 8U, 8U, mark.identity.low);
            put(out, 16U, 8U, mark.identity.high);
            break;
        case n::FileInfo::attributes:
            require(out.size() == 8U, "attributes extent");
            put(out, 0U, 4U, mark.attributes);
            break;
        case n::FileInfo::basic:
            require(out.size() == 40U, "basic extent");
            put(out, 0U, 8U, static_cast<std::uint64_t>(mark.created));
            put(out, 16U, 8U, static_cast<std::uint64_t>(mark.written));
            put(out, 24U, 8U, static_cast<std::uint64_t>(mark.changed));
            put(out, 32U, 4U, mark.attributes);
            break;
        case n::FileInfo::standard:
            require(out.size() == 24U, "standard extent");
            put(out, 0U, 8U, mark.extent);
            put(out, 8U, 8U, mark.extent);
            put(out, 16U, 4U, 1U);
            put(out, 21U, 1U, mark.kind == snap::Kind::regular ? 0U : 1U);
            break;
        case n::FileInfo::name:
            require(out.size() == 1024U, "name extent");
            put(out, 0U, 4U, s_.names[i].relative.size() * 2U);
            wide(out, 4U, s_.names[i].relative);
            break;
        case n::FileInfo::streams:
            require(out.size() == 1024U, "stream extent");
            if (mark.kind != snap::Kind::regular)
                return {0, 38U};
            put(out, 4U, 4U, 14U);
            put(out, 8U, 8U, mark.extent);
            put(out, 16U, 8U, mark.extent);
            wide(out, 24U, u"::$DATA");
            break;
        case n::FileInfo::case_sensitive:
            require(out.size() == 4U && mark.kind != snap::Kind::regular, "case-sensitive directory record");
            break;
        }
        return {1, 0U};
    }
    [[nodiscard]] n::CountResult final_name(std::uint64_t raw, std::uint32_t flags, Output out) noexcept override {
        s_.op(s_.source_calls);
        const auto i = s_.source_node(raw);
        require(flags == 2U && out.size() == 1024U && zero(out), "same held normalized name");
        wide(out, 0U, s_.names[i].normalized);
        return {static_cast<std::uint32_t>(s_.names[i].normalized.size()), 0U};
    }
    [[nodiscard]] n::VolumeResult volume(std::uint64_t raw, Output out) noexcept override {
        s_.op(s_.source_calls);
        const auto i = s_.source_node(raw);
        require(out.size() == 32U && zero(out), "volume extent");
        wide(out, 0U, u"NTFS");
        if (!s_.fault_fired && s_.fault == Fault::stop_before_stage && s_.source_ready && s_.all_four() &&
            s_.post_complete_tokens == 1U && i == s_.c.members.back().index) {
            s_.fire();
            s_.stop.store(true, std::memory_order_relaxed);
        }
        return {{1, 0U}, 255U, 0x4008eU, 2712847316U};
    }
    [[nodiscard]] n::ExtentResult owner_dacl(std::uint64_t, std::uint32_t, Output) noexcept override {
        s_.op(s_.source_calls);
        require(false, "source-only must never acquire destination ACL");
        return {};
    }
    [[nodiscard]] n::PositionResult position(std::uint64_t raw, std::int64_t distance,
                                             std::uint32_t method) noexcept override {
        s_.op(s_.source_calls);
        const auto i = s_.source_node(raw);
        require(s_.plan.node(i).kind == snap::Kind::regular && distance == 0 && (method == 0U || method == 1U),
                "same held position");
        if (method == 0U) {
            ++s_.source_seeks[i];
            require(s_.source_seeks[i] <= (s_.source_ready ? 4U : 2U), "fresh bounded seeks");
            if (s_.source_ready)
                require(s_.all_destination_held(), "destination chain retained before source borrow");
            s_.source_cursor[i] = 0U;
        }
        return {{1, 0U}, static_cast<std::int64_t>(s_.source_cursor[i])};
    }
    [[nodiscard]] n::ExtentResult read_file(std::uint64_t raw, Output out) noexcept override {
        s_.op(s_.source_calls);
        const auto i = s_.source_node(raw);
        const auto member = s_.member(i);
        const auto extent = s_.bytes(i), at = s_.source_cursor[i];
        require(at <= extent && s_.source_seeks[i] > 0U && zero(out), "same held read scratch");
        const auto left = extent - at;
        require(out.size() == (left == 0U ? 1U : std::min(snap::scratch_bytes, left)), "exact bounded read");
        if (!s_.fault_fired && s_.source_ready && s_.fault == Fault::read_unknown && s_.source_seeks[i] == 3U) {
            s_.fire(true);
            return {{0, 6U}, 0U};
        }
        const auto count = std::min(left, out.size());
        for (std::size_t k = 0U; k < count; ++k)
            out[k] = f::payload(member, at + k);
        if (!s_.fault_fired && s_.source_ready && s_.fault == Fault::integrity && s_.source_seeks[i] == 4U &&
            count != 0U) {
            s_.fire();
            out[0] ^= Byte{1U};
        }
        if (left == 0U)
            ++s_.source_eof[i];
        s_.source_cursor[i] += count;
        return {{1, 0U}, static_cast<std::uint32_t>(count)};
    }
    [[nodiscard]] n::BoolResult close(std::uint64_t raw) noexcept override {
        s_.op(s_.source_calls);
        if (raw == transient_raw) {
            require(s_.thread_live && s_.all_destination_held() && s_.thread_closed == 0U,
                    "distinct transient close only");
            s_.thread_live = false;
            ++s_.thread_closed;
            return {1, 0U};
        }
        require(s_.source_ready && s_.no_destination_live() && !s_.stage_live && !s_.probe_live,
                "outer destination retirement precedes source");
        if (raw == f::process_token) {
            require(s_.process_live && s_.source_closed == s_.c.selected.size() && s_.token_closed == 0U,
                    "primary token last");
            s_.process_live = false;
            ++s_.token_closed;
            return {1, 0U};
        }
        const auto i = s_.source_node(raw);
        require(s_.source_closed < s_.c.selected.size() &&
                    i == s_.c.selected[s_.c.selected.size() - 1U - s_.source_closed],
                "exact source reverse close");
        if (!s_.fault_fired && s_.fault == Fault::source_close_committed) {
            require(s_.at_final && s_.stage_closed == 1U, "postcommit source uncertainty");
            s_.fire(true);
            return {0, 6U};
        }
        s_.source_live[i] = false;
        ++s_.source_closed;
        return {1, 0U};
    }

  private:
    FixtureState& s_;
};

class DestinationFake final : public n::DestinationCalls {
  public:
    explicit DestinationFake(FixtureState& s) noexcept : s_(s) {}
    [[nodiscard]] n::DestinationAuthorityObservation
    authority(std::uint64_t token, std::span<const n::JoinedFileWitness> held,
              std::span<const std::uint64_t> destination) noexcept override {
        s_.op(s_.dest_calls);
        require(s_.source_ready && s_.all_source_held() && token == f::process_token &&
                    held.size() == s_.c.selected.size() && destination.size() == s_.dest_opened,
                "exact privately held source and destination raw sets");
        for (std::size_t i = 0U; i < held.size(); ++i) {
            const auto idx = s_.c.selected[i];
            require(held[i] == n::JoinedFileWitness{idx, f::source_raw(idx), f::source_identity(idx)},
                    "full exact source exclusion roster");
        }
        for (std::size_t i = 0U; i < destination.size(); ++i)
            require(s_.dest_live[i] && destination[i] == s_.c.dest[i].raw, "all currently held destination raw values");
        return {Outcome::known_ok, s_.mapping, s_.token};
    }
    [[nodiscard]] snap::Observation parent(snap::Index i, std::uint64_t raw, std::string_view exact) noexcept override {
        s_.op(s_.dest_calls);
        snap::Mark m{};
        if (i == s_.c.anchor) {
            require(raw == f::source_raw(i) && s_.source_live[i] && exact == s_.plan.node(i).path,
                    "borrow shared ancestor, never reopen");
            m = s_.source_mark(i);
        } else {
            const auto it =
                std::find_if(s_.c.dest.begin(), s_.c.dest.end(), [&](const f::Destination& x) { return x.index == i; });
            require(it != s_.c.dest.end(), "parent is in exact destination chain");
            const auto pos = static_cast<std::size_t>(it - s_.c.dest.begin());
            require(s_.dest_live[pos] && raw == it->raw && exact == it->path, "same held destination parent");
            m = s_.destination_mark(pos).mark;
        }
        if (!s_.fault_fired && s_.fault == Fault::dest_parent) {
            s_.fire(true);
            ++m.identity.low;
        }
        return {Outcome::known_ok, m};
    }
    [[nodiscard]] n::DestinationOpen open(snap::Index i, std::uint64_t parent_raw, std::string_view leaf,
                                          bool writable) noexcept override {
        s_.op(s_.dest_calls);
        const auto pos = s_.dest_opened;
        require(pos < s_.c.dest.size() && !s_.dest_live[pos], "new omitted owner slot");
        const auto& row = s_.c.dest[pos];
        const auto slash = row.path.find_last_of('\\');
        require(i == row.index && slash != std::string_view::npos && leaf == row.path.substr(slash + 1U) &&
                    parent_raw == (pos == 0U ? f::source_raw(s_.c.anchor) : s_.c.dest[pos - 1U].raw) &&
                    writable == (pos + 1U == s_.c.dest.size()),
                "exact relative destination-only chain");
        if (!s_.fault_fired) {
            if ((s_.fault == Fault::dest_refused && (s_.c.dest.size() == 1U || pos == 1U)) ||
                (s_.fault == Fault::dest_close_preborrow && pos == 1U)) {
                if (s_.fault == Fault::dest_refused)
                    s_.fire();
                return {Outcome::known_refused, 0U};
            }
            if (s_.fault == Fault::dest_unknown) {
                s_.fire(true);
                return {Outcome::unknown, row.raw};
            }
            if (s_.fault == Fault::dest_source_raw) {
                s_.fire(true);
                return {Outcome::known_ok, f::source_raw(s_.c.selected[2U])};
            }
            if (s_.fault == Fault::dest_token) {
                s_.fire(true);
                return {Outcome::known_ok, f::process_token};
            }
            if (s_.fault == Fault::dest_intermediate_raw && pos == 1U) {
                s_.fire(true);
                return {Outcome::known_ok, s_.c.dest.front().raw};
            }
        }
        s_.dest_live[pos] = true;
        ++s_.dest_opened;
        return {Outcome::known_ok, row.raw};
    }
    [[nodiscard]] n::DestinationObservation mark(snap::Index i, std::uint64_t raw, std::string_view exact,
                                                 bool writable) noexcept override {
        s_.op(s_.dest_calls);
        const auto it =
            std::find_if(s_.c.dest.begin(), s_.c.dest.end(), [&](const f::Destination& x) { return x.index == i; });
        require(it != s_.c.dest.end(), "mark exact destination index");
        const auto pos = static_cast<std::size_t>(it - s_.c.dest.begin());
        require(s_.dest_live[pos] && raw == it->raw && exact == it->path && writable == (pos + 1U == s_.c.dest.size()),
                "retained destination mark");
        auto result = s_.destination_mark(pos);
        if (!s_.fault_fired && s_.fault == Fault::dest_source_id) {
            s_.fire(true);
            result.mark.identity = to_snap(f::source_identity(s_.c.selected[2U]));
        } else if (!s_.fault_fired && s_.fault == Fault::dest_intermediate_id && pos == 1U) {
            s_.fire(true);
            result.mark.identity = to_snap(s_.c.dest[0].identity);
        }
        return result;
    }
    [[nodiscard]] Outcome close(std::uint64_t raw) noexcept override {
        s_.op(s_.dest_calls);
        require(!s_.stage_live && !s_.probe_live && s_.all_source_held() && s_.dest_closed < s_.dest_opened,
                "destination reverse retirement only after outer output known closed");
        const auto pos = s_.dest_opened - 1U - s_.dest_closed;
        require(s_.dest_live[pos] && raw == s_.c.dest[pos].raw, "exact destination reverse close");
        if (!s_.fault_fired && (s_.fault == Fault::dest_close_preborrow || s_.fault == Fault::dest_close_committed)) {
            require((s_.fault == Fault::dest_close_committed) == s_.at_final, "exact cleanup fault phase");
            s_.fire(true);
            return Outcome::unknown;
        }
        s_.dest_live[pos] = false;
        ++s_.dest_closed;
        return Outcome::known_ok;
    }

  private:
    FixtureState& s_;
};

class OutputFake final : public n::OutputCalls {
  public:
    explicit OutputFake(FixtureState& s) noexcept : s_(s) {}
    [[nodiscard]] n::ParentObservation parent(std::uint64_t raw, std::string_view exact) noexcept override {
        s_.op(s_.output_calls);
        s_.expect_parent(raw, exact);
        require(s_.expected_source_output_ready(),
                "source borrow complete and fresh final token before first output callback");
        if (!s_.fault_fired && s_.fault == Fault::output_admit_unknown) {
            s_.fire(true);
            return {};
        }
        return {Outcome::known_ok, {s_.output_parent(), s_.parent_tick, s_.parent_tick + 1}};
    }
    [[nodiscard]] n::ProbeReply probe(std::uint64_t parent, n::Leaf leaf, std::string_view exact) noexcept override {
        s_.op(s_.output_calls);
        require(parent == s_.c.dest.back().raw && !s_.probe_live &&
                    exact == (leaf == n::Leaf::final ? f::final_leaf : f::staging_leaf),
                "relative no-replace probe names");
        if (!s_.fault_fired && leaf == n::Leaf::final) {
            std::uint64_t raw = s_.c.probe_raw;
            auto identity = s_.c.probe_id;
            bool injected = true, unknown = true;
            switch (s_.fault) {
            case Fault::probe_ancestor_raw:
                raw = s_.c.dest.front().raw;
                break;
            case Fault::probe_ancestor_id:
                identity = s_.c.dest.front().identity;
                break;
            case Fault::probe_token:
                raw = f::process_token;
                break;
            case Fault::probe_source_raw:
                raw = f::source_raw(s_.c.selected[2U]);
                break;
            case Fault::probe_source_id:
                identity = f::source_identity(s_.c.selected[2U]);
                break;
            case Fault::conflict:
                unknown = false;
                break;
            default:
                injected = false;
                break;
            }
            if (injected) {
                s_.probe_live = true;
                s_.fire(unknown);
                return {n::ProbeShape::held_conflict, raw, identity, true};
            }
        }
        // Every ordinary probe is the independently observed absent leaf; a
        // final member already published is never re-probed as absence.
        if (leaf == n::Leaf::final)
            require(!s_.at_final, "no final probe after known publish");
        if (leaf == n::Leaf::staging)
            require(!s_.stage_live || s_.at_final, "no staging absence assertion while at staging");
        return {n::ProbeShape::absent, 0U, {}, true};
    }
    [[nodiscard]] Outcome close_probe(std::uint64_t raw) noexcept override {
        s_.op(s_.output_calls);
        require(s_.probe_live && raw == s_.c.probe_raw && s_.fault == Fault::conflict,
                "only exact distinct conflict gets probe close");
        s_.probe_live = false;
        ++s_.probe_closed;
        return Outcome::known_ok;
    }
    [[nodiscard]] n::NewStage create_new(std::uint64_t parent, std::string_view exact) noexcept override {
        s_.op(s_.output_calls);
        require(parent == s_.c.dest.back().raw && exact == f::staging_leaf && !s_.stage_live && !s_.probe_live &&
                    s_.stage_created == 0U && s_.expected_source_output_ready(),
                "single independent exclusive staging birth");
        s_.stage_live = true;
        ++s_.stage_created;
        ++s_.parent_tick;
        auto raw = s_.c.stage_raw;
        auto identity = s_.c.stage_id;
        if (!s_.fault_fired) {
            bool injected = true;
            switch (s_.fault) {
            case Fault::stage_ancestor_raw:
                raw = s_.c.dest.front().raw;
                break;
            case Fault::stage_ancestor_id:
                identity = s_.c.dest.front().identity;
                break;
            case Fault::stage_token:
                raw = f::process_token;
                break;
            case Fault::stage_source_raw:
                raw = f::source_raw(s_.c.selected[2U]);
                break;
            case Fault::stage_source_id:
                identity = f::source_identity(s_.c.selected[2U]);
                break;
            case Fault::stage_parent_raw:
                raw = s_.c.dest.back().raw;
                break;
            case Fault::stage_parent_id:
                identity = s_.c.dest.back().identity;
                break;
            default:
                injected = false;
                break;
            }
            if (injected)
                s_.fire(true);
        }
        return {Outcome::known_ok, raw, identity};
    }
    [[nodiscard]] n::StageObservation stage(std::uint64_t raw, n::Leaf leaf, std::string_view exact) noexcept override {
        s_.op(s_.output_calls);
        require(s_.stage_live && !s_.marked && raw == s_.c.stage_raw &&
                    exact == (leaf == n::Leaf::final ? f::final_leaf : f::staging_leaf) &&
                    s_.at_final == (leaf == n::Leaf::final),
                "same held stage or final identity");
        n::StageMark mark{};
        mark.identity = s_.c.stage_id;
        mark.parent = s_.c.dest.back().identity;
        mark.extent = mark.stream_extent = s_.extent;
        mark.created = 25000;
        mark.written = s_.stage_tick;
        mark.changed = s_.stage_tick + 1;
        mark.attributes = 0x20U;
        mark.links = 1U;
        mark.leaf = leaf;
        mark.exact_name = mark.ordinary = mark.local_ntfs = mark.no_reparse = mark.closed_unnamed =
            mark.private_stage_acl = true;
        return {Outcome::known_ok, mark};
    }
    [[nodiscard]] n::OutputIo write(std::uint64_t raw, std::uint64_t offset, View data) noexcept override {
        s_.op(s_.output_calls);
        require(
            s_.stage_live && raw == s_.c.stage_raw && !s_.at_final && !s_.marked && offset == s_.extent &&
                s_.extent <= s_.stage_wire.size() && data.size() <= s_.stage_wire.size() - s_.extent &&
                std::equal(data.begin(), data.end(), s_.expected_wire.begin() + static_cast<std::ptrdiff_t>(s_.extent)),
            "archive bytes equal independent frozen complete Raw wire");
        if (!s_.fault_fired && s_.fault == Fault::write_unknown) {
            s_.fire(true);
            return {};
        }
        auto count = data.size();
        if (!s_.fault_fired && (s_.fault == Fault::short_write || s_.fault == Fault::abort_incomplete)) {
            if (s_.fault == Fault::short_write)
                s_.fire();
            count /= 2U;
        }
        std::copy_n(data.begin(), count, s_.stage_wire.begin() + static_cast<std::ptrdiff_t>(s_.extent));
        s_.extent += count;
        s_.cursor = s_.extent;
        ++s_.stage_tick;
        return {Outcome::known_ok, offset, s_.extent, count, false};
    }
    [[nodiscard]] Outcome flush(std::uint64_t raw) noexcept override {
        s_.op(s_.output_calls);
        require(s_.stage_live && raw == s_.c.stage_raw && !s_.at_final && !s_.marked, "exact flush held stage");
        ++s_.stage_tick;
        return Outcome::known_ok;
    }
    [[nodiscard]] n::OutputPosition seek_zero(std::uint64_t raw) noexcept override {
        s_.op(s_.output_calls);
        require(s_.stage_live && raw == s_.c.stage_raw && !s_.marked, "fresh same-held cold read");
        s_.cursor = 0U;
        ++s_.cold_begins;
        return {Outcome::known_ok, 0U};
    }
    [[nodiscard]] n::OutputIo read(std::uint64_t raw, std::uint64_t offset, Output data) noexcept override {
        s_.op(s_.output_calls);
        require(s_.stage_live && raw == s_.c.stage_raw && !s_.marked && offset == s_.cursor && s_.cursor <= s_.extent &&
                    data.size() == (s_.cursor == s_.extent ? 1U : std::min(snap::scratch_bytes, s_.extent - s_.cursor)),
                "exact cold read extent");
        if (!s_.fault_fired && s_.fault == Fault::verify_unknown && s_.at_final) {
            s_.fire(true);
            return {};
        }
        if (s_.cursor == s_.extent)
            return {Outcome::known_ok, offset, offset, 0U, true};
        std::copy_n(s_.stage_wire.begin() + static_cast<std::ptrdiff_t>(s_.cursor), data.size(), data.begin());
        s_.cursor += data.size();
        return {Outcome::known_ok, offset, s_.cursor, data.size(), false};
    }
    [[nodiscard]] Outcome rename_no_replace(std::uint64_t parent, std::uint64_t raw,
                                            std::string_view exact) noexcept override {
        s_.op(s_.output_calls);
        require(parent == s_.c.dest.back().raw && raw == s_.c.stage_raw && s_.stage_live && !s_.at_final &&
                    !s_.marked && exact == f::final_leaf && s_.rename_calls == 0U && s_.extent == s_.c.complete &&
                    s_.stage_wire == s_.expected_wire && s_.cold_begins == 2U,
                "single exact no-replace publication after two complete cold reads");
        ++s_.rename_calls;
        if (!s_.fault_fired && s_.fault == Fault::rename_unknown) {
            s_.fire(true);
            return Outcome::unknown;
        }
        if (!s_.fault_fired && s_.fault == Fault::rename_refusal) {
            s_.fire();
            return Outcome::known_refused;
        }
        s_.at_final = true;
        ++s_.stage_tick;
        ++s_.parent_tick;
        if (!s_.fault_fired && s_.fault == Fault::stop_after_publish) {
            s_.fire();
            s_.stop.store(true, std::memory_order_relaxed);
        }
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome mark_delete(std::uint64_t raw) noexcept override {
        s_.op(s_.output_calls);
        require(raw == s_.c.stage_raw && s_.stage_live && !s_.at_final && !s_.marked && s_.erase_calls == 0U,
                "rollback only exact held unpublished stage");
        ++s_.erase_calls;
        if (!s_.fault_fired && s_.fault == Fault::abort_incomplete) {
            s_.fire(true);
            return Outcome::known_refused;
        }
        s_.marked = true;
        ++s_.parent_tick;
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome close_stage(std::uint64_t raw) noexcept override {
        s_.op(s_.output_calls);
        require(raw == s_.c.stage_raw && s_.stage_live && (s_.at_final || s_.marked) && s_.stage_closed == 0U,
                "one known close after publish or disposition");
        if (!s_.fault_fired && s_.fault == Fault::close_unknown && s_.at_final) {
            s_.fire(true);
            return Outcome::unknown;
        }
        s_.stage_live = false;
        ++s_.stage_closed;
        return Outcome::known_ok;
    }

  private:
    FixtureState& s_;
};

bool same_session(const n::SessionReceipt& a, const n::SessionReceipt& b) noexcept {
    return a.result == b.result && a.neutral == b.neutral && a.gate == b.gate && a.semantic_calls == b.semantic_calls &&
           a.hash_blocks == b.hash_blocks && a.live_raw == b.live_raw && a.unknown_raw == b.unknown_raw &&
           a.exact_conflict == b.exact_conflict && a.sticky_unknown == b.sticky_unknown;
}
bool same_borrow(const n::BorrowReceipt& a, const n::BorrowReceipt& b) noexcept {
    return a.result == b.result && a.semantic_calls == b.semantic_calls && a.hash_blocks == b.hash_blocks &&
           a.logical_open == b.logical_open && a.read_complete == b.read_complete &&
           a.verify_complete == b.verify_complete && a.logical_close == b.logical_close &&
           a.independent_source_mismatch == b.independent_source_mismatch && a.sticky_unknown == b.sticky_unknown;
}
bool same(const n::HandoffReceipt& a, const n::HandoffReceipt& b) noexcept {
    return a.result == b.result && a.controller == b.controller && a.destination == b.destination &&
           same_session(a.source, b.source) && same_borrow(a.borrow, b.borrow) && a.output == b.output &&
           a.join == b.join && a.destination_calls == b.destination_calls && a.destination_live == b.destination_live &&
           a.destination_unknown == b.destination_unknown && a.destination_closed == b.destination_closed &&
           a.create_calls == b.create_calls && a.create_polls == b.create_polls &&
           a.archive_extent == b.archive_extent && a.verified_members == b.verified_members &&
           a.source_finished == b.source_finished && a.source_retired == b.source_retired &&
           a.destination_retired == b.destination_retired && a.published_known == b.published_known &&
           a.sticky_unknown == b.sticky_unknown;
}
template <class T> View storage(const T& t) noexcept {
    return {reinterpret_cast<const Byte*>(&t), sizeof(t)};
}
struct Expectation {
    std::string_view name;
    Fault fault;
    std::size_t fixture;
    HandoffCode result;
    create::Status controller;
    bool sticky, publication, retire_destination, retire_source, output, stage_held, probe_held;
    std::size_t erase, stage_close, probe_close;
};
using CS = create::Status;
constexpr std::array<Expectation, 43U> adverse{{
    {"dest-known-refuse-before-borrow", Fault::dest_refused, 1U, HandoffCode::known_refused, CS::unused, false, false,
     true, true, false, false, false, 0U, 0U, 0U},
    {"dest-unknown-malformed", Fault::dest_unknown, 0U, HandoffCode::unknown, CS::unused, true, false, false, false,
     false, false, false, 0U, 0U, 0U},
    {"dest-open-source-raw-alias", Fault::dest_source_raw, 0U, HandoffCode::unknown, CS::unused, true, false, false,
     false, false, false, false, 0U, 0U, 0U},
    {"dest-open-source-fileid-alias", Fault::dest_source_id, 0U, HandoffCode::unknown, CS::unused, true, false, false,
     false, false, false, false, 0U, 0U, 0U},
    {"dest-open-token-alias", Fault::dest_token, 0U, HandoffCode::unknown, CS::unused, true, false, false, false, false,
     false, false, 0U, 0U, 0U},
    {"dest-intermediate-raw-alias", Fault::dest_intermediate_raw, 1U, HandoffCode::unknown, CS::unused, true, false,
     false, false, false, false, false, 0U, 0U, 0U},
    {"dest-intermediate-fileid-alias", Fault::dest_intermediate_id, 1U, HandoffCode::unknown, CS::unused, true, false,
     false, false, false, false, false, 0U, 0U, 0U},
    {"dest-parent-mismatch", Fault::dest_parent, 0U, HandoffCode::unknown, CS::unused, true, false, false, false, false,
     false, false, 0U, 0U, 0U},
    {"dest-close-unknown-preborrow", Fault::dest_close_preborrow, 1U, HandoffCode::cleanup_unknown, CS::unused, true,
     false, false, false, false, false, false, 0U, 0U, 0U},
    {"source-transient-thread-token-alias-dest-leaf", Fault::transient_leaf, 0U, HandoffCode::unknown, CS::unused, true,
     false, false, false, false, false, false, 0U, 0U, 0U},
    {"source-transient-thread-token-alias-dest-ancestor", Fault::transient_ancestor, 1U, HandoffCode::unknown,
     CS::unused, true, false, false, false, false, false, false, 0U, 0U, 0U},
    {"source-transient-distinct-known-thread-token", Fault::transient_distinct, 0U, HandoffCode::known_refused,
     CS::unused, false, false, true, true, false, false, false, 0U, 0U, 0U},
    {"source-read-unknown", Fault::read_unknown, 0U, HandoffCode::unknown, CS::unknown, true, false, false, false,
     false, false, false, 0U, 0U, 0U},
    {"source-verify-known-integrity", Fault::integrity, 0U, HandoffCode::source_integrity, CS::known_abort, false,
     false, true, true, false, false, false, 0U, 0U, 0U},
    {"source-finish-stopped", Fault::finish_stopped, 0U, HandoffCode::stopped, CS::known_abort, false, false, true,
     true, false, false, false, 0U, 0U, 0U},
    {"source-finish-token-refusal", Fault::finish_token, 0U, HandoffCode::known_abort, CS::known_abort, false, false,
     true, true, false, false, false, 0U, 0U, 0U},
    {"stop-before-controller-stage", Fault::stop_before_stage, 0U, HandoffCode::stopped, CS::known_abort, false, false,
     true, true, false, false, false, 0U, 0U, 0U},
    {"output-admit-unknown", Fault::output_admit_unknown, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, false, false, 0U, 0U, 0U},
    {"stage-raw-alias-dest-ancestor", Fault::stage_ancestor_raw, 1U, HandoffCode::unknown, CS::unknown, true, false,
     false, false, true, true, false, 0U, 0U, 0U},
    {"stage-fileid-alias-dest-ancestor", Fault::stage_ancestor_id, 1U, HandoffCode::unknown, CS::unknown, true, false,
     false, false, true, true, false, 0U, 0U, 0U},
    {"probe-raw-alias-dest-ancestor", Fault::probe_ancestor_raw, 1U, HandoffCode::unknown, CS::unknown, true, false,
     false, false, true, false, true, 0U, 0U, 0U},
    {"probe-fileid-alias-dest-ancestor", Fault::probe_ancestor_id, 1U, HandoffCode::unknown, CS::unknown, true, false,
     false, false, true, false, true, 0U, 0U, 0U},
    {"stage-raw-alias-process-token", Fault::stage_token, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, true, false, 0U, 0U, 0U},
    {"stage-raw-alias-source", Fault::stage_source_raw, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, true, false, 0U, 0U, 0U},
    {"stage-fileid-alias-source", Fault::stage_source_id, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, true, false, 0U, 0U, 0U},
    {"stage-raw-alias-parent", Fault::stage_parent_raw, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, true, false, 0U, 0U, 0U},
    {"stage-fileid-alias-parent", Fault::stage_parent_id, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, true, false, 0U, 0U, 0U},
    {"probe-raw-alias-process-token", Fault::probe_token, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, false, true, 0U, 0U, 0U},
    {"probe-raw-alias-source", Fault::probe_source_raw, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, false, true, 0U, 0U, 0U},
    {"probe-fileid-alias-source", Fault::probe_source_id, 0U, HandoffCode::unknown, CS::unknown, true, false, false,
     false, true, false, true, 0U, 0U, 0U},
    {"known-distinct-probe-conflict", Fault::conflict, 0U, HandoffCode::known_abort, CS::known_abort, false, false,
     true, true, true, false, false, 0U, 0U, 1U},
    {"write-short-known", Fault::short_write, 0U, HandoffCode::known_abort, CS::known_abort, false, false, true, true,
     true, false, false, 1U, 1U, 0U},
    {"write-unknown", Fault::write_unknown, 0U, HandoffCode::unknown, CS::unknown, true, false, false, false, true,
     true, false, 0U, 0U, 0U},
    {"rename-refused-known", Fault::rename_refusal, 0U, HandoffCode::known_abort, CS::known_abort, false, false, true,
     true, true, false, false, 1U, 1U, 0U},
    {"rename-unknown", Fault::rename_unknown, 0U, HandoffCode::publication_unknown, CS::publication_unknown, true,
     false, false, false, true, true, false, 0U, 0U, 0U},
    {"published-verify-unknown", Fault::verify_unknown, 0U, HandoffCode::published_integrity_unknown,
     CS::published_integrity_unknown, true, true, false, false, true, true, false, 0U, 0U, 0U},
    {"published-close-unknown", Fault::close_unknown, 0U, HandoffCode::published_close_unknown,
     CS::published_close_unknown, true, true, false, false, true, true, false, 0U, 0U, 0U},
    {"committed-dest-close-unknown", Fault::dest_close_committed, 1U, HandoffCode::cleanup_unknown, CS::committed, true,
     true, false, false, true, false, false, 0U, 1U, 0U},
    {"committed-source-close-unknown", Fault::source_close_committed, 1U, HandoffCode::cleanup_unknown, CS::committed,
     true, true, true, false, true, false, false, 0U, 1U, 0U},
    {"abort-incomplete-known-stage-held", Fault::abort_incomplete, 0U, HandoffCode::abort_incomplete,
     CS::abort_incomplete, false, false, false, false, true, true, false, 1U, 0U, 0U},
    {"stop-after-known-publish", Fault::stop_after_publish, 0U, HandoffCode::committed, CS::committed, false, true,
     true, true, true, false, false, 0U, 1U, 0U},
    {"out-of-contract-alias", Fault::alias_representation, 0U, HandoffCode::input, CS::unused, false, false, false,
     false, false, false, false, 0U, 0U, 0U},
    {"disjoint-invalid-plan", Fault::invalid_plan, 0U, HandoffCode::input, CS::unused, false, false, false, false,
     false, false, false, 0U, 0U, 0U},
}};
struct Run {
    const f::Case& c;
    std::atomic_bool stop{false};
    std::unique_ptr<snap::Plan> plan = std::make_unique<snap::Plan>();
    std::unique_ptr<snap::SourceRoster> roster = std::make_unique<snap::SourceRoster>();
    std::unique_ptr<FixtureState> fixture;
    std::unique_ptr<SourceCalls> source;
    std::unique_ptr<DestinationFake> destination;
    std::unique_ptr<OutputFake> output;
    std::unique_ptr<n::Session> session;
    std::unique_ptr<n::CreateHandoff> handoff;
    explicit Run(const f::Case& c_, Fault fault) : c(c_) {
        require(snap::make_plan({c.source, c.destination, f::final_leaf, f::staging_leaf, c.files}, *plan, stop) ==
                        snap::PlanStatus::ok &&
                    plan->count() == c.total_nodes && plan->file_count() == c.members.size(),
                "exact prior plan");
        require(snap::derive_source_roster(*plan, *roster) == snap::SourceRosterStatus::ok &&
                    roster->count() == c.selected.size(),
                "exact source-only roster");
        fixture = std::make_unique<FixtureState>(c, *plan, stop, fault);
        source = std::make_unique<SourceCalls>(*fixture);
        destination = std::make_unique<DestinationFake>(*fixture);
        output = std::make_unique<OutputFake>(*fixture);
        session = std::make_unique<n::Session>(*plan, *roster, *source, storage(*source), stop);
        if (fault != Fault::invalid_plan) {
            const auto observed = session->observe();
            require(observed.result == n::SessionCode::ready && !observed.sticky_unknown &&
                        observed.live_raw == c.selected.size() + 1U && observed.unknown_raw == 0U &&
                        fixture->source_opened == c.selected.size() && fixture->all_source_held() &&
                        fixture->dest_calls == 0U && fixture->output_calls == 0U,
                    "actual portable retained source ready");
            const auto retained = session->source_retention();
            require(retained.complete && retained.file_identity_owners == c.selected.size() &&
                        retained.raw_only_token_owners == 1U && session->logical_extent() == c.logical,
                    "exact aggregate witness");
            for (std::size_t i = 0U; i < c.members.size(); ++i) {
                snap::Digest want{};
                hex(want, c.members[i].digest);
                require(session->digests()[i] == want && fixture->source_seeks[c.members[i].index] == 2U &&
                            fixture->source_eof[c.members[i].index] == 2U,
                        "two prior same-held digest passes");
            }
            fixture->source_ready = true;
        }
        const auto dest_storage = fault == Fault::alias_representation ? storage(*output) : storage(*destination);
        handoff = std::make_unique<n::CreateHandoff>(*session, *destination, dest_storage, *output, storage(*output));
    }
    void repeat(const n::HandoffReceipt& result) noexcept {
        const auto before = fixture->all_calls;
        require(same(handoff->run(), result) && fixture->all_calls == before,
                "no successor after terminal, exact typed repeat");
    }
};
void completed(const n::HandoffReceipt& got, Run& run) {
    auto& fstate = *run.fixture;
    const auto& c = run.c;
    require(got.result == HandoffCode::committed && got.controller == CS::committed &&
                got.destination == n::DestinationCode::retired && got.source.result == n::SessionCode::retired &&
                !got.sticky_unknown && got.source_finished && got.source_retired && got.destination_retired &&
                got.published_known && got.source.live_raw == 0U && got.source.unknown_raw == 0U &&
                got.destination_live == 0U && got.destination_unknown == 0U && got.destination_closed == c.dest.size(),
            "complete known publication and reverse retirement");
    require(got.borrow.result == n::BorrowCode::complete && got.borrow.logical_open == c.members.size() &&
                got.borrow.read_complete == c.members.size() && got.borrow.verify_complete == c.members.size() &&
                got.borrow.logical_close == c.members.size() && !got.borrow.independent_source_mismatch &&
                !got.borrow.sticky_unknown &&
                got.join == n::JoinReceipt{true, c.selected.size(), 1U, c.dest.size(), c.total_nodes - 1U},
            "source finish and full join before output");
    require(got.create_calls == c.create_calls && got.create_polls == c.create_polls &&
                got.archive_extent == c.complete && got.verified_members == c.members.size() &&
                got.destination_calls == c.destination_calls + c.dest.size() &&
                got.destination_calls == fstate.dest_calls && got.output.semantic_calls == c.output_calls &&
                got.output.hash_blocks == c.output_hash_blocks && got.output.semantic_calls == fstate.output_calls &&
                got.output.cold_passes == 3U && got.output.phase == n::OutputPhase::closed_published &&
                got.output.stage_closed && !got.output.stage_retained && !got.output.probe_retained &&
                !got.output.sticky_unknown,
            "exact controller/destination/output counts");
    require(fstate.stage_wire == fstate.expected_wire && fstate.extent == c.complete && fstate.at_final &&
                fstate.stage_closed == 1U && fstate.cold_begins == 3U && fstate.rename_calls == 1U &&
                fstate.erase_calls == 0U && fstate.all_four() && fstate.source_closed == c.selected.size() &&
                fstate.token_closed == 1U && fstate.dest_closed == c.dest.size() && !fstate.process_live &&
                fstate.no_destination_live(),
            "exact complete frozen wire, cold passes and known close order");
    n::StreamHash hash;
    require(hash.begin_complete_archive(c.complete), "bounded frozen archive hash");
    for (std::size_t offset = 0U; offset < c.complete;) {
        const auto count = std::min(snap::scratch_bytes, c.complete - offset);
        require(hash.update(View(fstate.stage_wire).subspan(offset, count)), "same complete invented wire chunk");
        offset += count;
    }
    snap::Digest want{};
    hex(want, c.wire_digest);
    const auto digest = hash.finish(true);
    require(digest.outcome == Outcome::known_ok && digest.digest == want && hash.blocks() == c.sha_blocks &&
                hash.retire(),
            "independent prior complete archive SHA");
    run.repeat(got);
}
void positives() {
    for (const auto& c : f::cases) {
        active_name = c.id;
        Run run(c, Fault::none);
        completed(run.handoff->run(), run);
    }
}
void negatives() {
    for (const auto& expect : adverse) {
        active_name = expect.name;
        Run run(f::cases[expect.fixture], expect.fault);
        auto& fs = *run.fixture;
        const auto before = fs.all_calls;
        const auto got = run.handoff->run();
        if (expect.result == HandoffCode::input) {
            require(got.result == HandoffCode::input && fs.all_calls == before && fs.dest_calls == 0U &&
                        fs.output_calls == 0U,
                    "invalid or overlapping representation has zero new callbacks");
            run.repeat(got);
            continue;
        }
        require(got.result == expect.result && got.controller == expect.controller && fs.fault_fired,
                "exact directed terminal result");
        require(got.sticky_unknown == expect.sticky && got.published_known == expect.publication &&
                    got.destination_retired == expect.retire_destination &&
                    got.source_retired == expect.retire_source && (fs.output_calls != 0U) == expect.output &&
                    fs.stage_live == expect.stage_held && fs.probe_live == expect.probe_held &&
                    got.output.stage_retained == expect.stage_held && got.output.probe_retained == expect.probe_held,
                "typed custody and publication facts");
        require(fs.erase_calls == expect.erase && fs.stage_closed == expect.stage_close &&
                    fs.probe_closed == expect.probe_close,
                "no extra erase, close or successor");
        require(got.destination_calls == fs.dest_calls && got.output.semantic_calls == fs.output_calls,
                "all actual neutral destination/output callbacks accounted");
        if (expect.retire_source) {
            require(got.source.result == n::SessionCode::retired && fs.source_closed == run.c.selected.size() &&
                        fs.token_closed == 1U && !fs.process_live && fs.no_destination_live(),
                    "known complete reverse close after known abort");
        } else {
            require(fs.source_closed == 0U && fs.token_closed == 0U && fs.process_live,
                    "source unknown or retained owner is not closed");
        }
        if (expect.retire_destination)
            require(fs.no_destination_live(), "known destination close complete");
        if (expect.fault == Fault::transient_distinct)
            require(fs.thread_closed == 1U && !fs.thread_live, "distinct one transient close");
        else
            require(fs.thread_closed == 0U, "no accidental alias close");
        if (expect.fault == Fault::integrity)
            require(got.borrow.result == n::BorrowCode::integrity && got.borrow.independent_source_mismatch &&
                        got.source_finished && fs.output_calls == 0U,
                    "independently witnessed source integrity");
        if (expect.fault == Fault::finish_stopped || expect.fault == Fault::stop_before_stage)
            require(got.borrow.result == n::BorrowCode::stopped && got.source_finished && fs.output_calls == 0U,
                    "stop before first output in distinct controller/finish phases");
        if (expect.fault == Fault::finish_token)
            require(got.borrow.result == n::BorrowCode::known_refused && got.source_finished && fs.output_calls == 0U,
                    "fresh final token refusal cannot become output authority");
        if (expect.fault == Fault::abort_incomplete) {
            require(got.output.phase == n::OutputPhase::abort_incomplete && !got.sticky_unknown &&
                        run.session->retire().result == n::SessionCode::busy_join,
                    "known retained owner prevents separate source retirement");
        }
        if (expect.sticky)
            require(fs.halted && got.source.sticky_unknown, "unknown dominates and no successor");
        run.repeat(got);
    }
}
}  // namespace
int main() {
    positives();
    negatives();
    std::printf(
        "ZIP_SOURCE_OUTPUT_HANDOFF_R0 PASS positive=6 directed=43 checks=%zu native=NO user=NO actual_output=NO\n",
        checks);
    return 0;
}

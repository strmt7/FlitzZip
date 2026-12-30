// Original read-only archive-profile controls. No native calls or user files.
#include "flzip_clean_cli.hpp"
#include "flzip_user_root_native_adapter_records.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string>
#include <string_view>

namespace {
namespace snap = flitzzip::clean_user_root_snapshot;
namespace native = snap::native_adapter;
namespace records = snap::win32_records;
namespace cli = flitzzip::clean_cli;
namespace raw = snap::raw;
using snap::Byte;
using snap::Kind;
using snap::Outcome;
using snap::PlanStatus;
std::size_t checks{};
void require(bool ok, const char* label) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "read-only archive profile failed: %s\n", label);
        std::exit(1);
    }
}
void put(raw::Output out, std::size_t at, std::size_t n, std::uint64_t value) {
    // The independently fixed wire layout below uses only 2/4/8 byte slots.
    for (std::size_t i = 0U; i < n; ++i)
        out[at + i] = static_cast<Byte>(static_cast<unsigned char>((value >> (8U * i)) & 255U));
}
void wide(raw::Output out, std::size_t at, std::u16string_view name) {
    for (const auto unit : name) {
        put(out, at, 2U, static_cast<std::uint16_t>(unit));
        at += 2U;
    }
}
std::u16string widen(std::string_view text) {
    std::u16string out;
    for (const auto c : text)
        out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
    return out;
}
constexpr std::u16string_view device = u"\\Device\\HarddiskVolume42";
native::DeviceMapping mapping() {
    native::DeviceMapping value{};
    std::copy(device.begin(), device.end(), value.text.begin());
    value.length = device.size();
    return value;
}
void path_case(std::string_view root, std::string_view leaf, std::size_t wanted) {
    snap::ArchivePathPlan plan;
    std::atomic_bool stop{false};
    require(snap::make_archive_path_plan(root, leaf, plan, stop) == PlanStatus::ok && plan.ready() &&
                plan.count() == wanted && plan.source() == wanted - 2U && plan.archive() == wanted - 1U,
            "path admission geometry");
    std::size_t end = 3U;
    for (std::size_t i = 0U; i < wanted; ++i) {
        std::string_view name;
        std::string_view object;
        std::u16string relative;
        const auto drive = i == 0U;
        const auto file = i + 1U == wanted;
        if (drive) {
            name = root.substr(0U, 3U);
            relative = u"\\";
        } else if (file) {
            name = leaf;
            object = leaf;
            relative = widen(root.substr(2U));
            relative.push_back(u'\\');
            relative += widen(leaf);
        } else {
            const auto start = end == 3U ? 3U : end + 1U;
            end = root.find('\\', start);
            if (end == std::string_view::npos)
                end = root.size();
            name = root.substr(0U, end);
            object = root.substr(start, end - start);
            relative = widen(name.substr(2U));
        }
        const auto n = plan.node(i);
        require(n.path == name && n.depth == i && n.parent == (drive ? snap::no_node : i - 1U) &&
                    n.kind == (drive  ? Kind::drive
                               : file ? Kind::regular
                                      : Kind::directory) &&
                    n.access == (file               ? snap::Access::source_file
                                 : i + 2U == wanted ? snap::Access::source_directory
                                                    : snap::Access::ancestor),
                "path exact node");
        const auto names = native::make_archive_names(plan, static_cast<snap::Index>(i), mapping());
        const auto expected_object = drive ? std::u16string(u"\\??\\") + widen(name) : widen(object);
        require(names.outcome == Outcome::known_ok && names.names.relative_name() == relative &&
                    names.names.normalized_name() == std::u16string(device) + relative &&
                    names.names.object_name() == expected_object,
                "exact archive relative/object/normalized name");
        const auto parent = drive ? 0U : 100U + i;
        const auto req = native::make_archive_request(plan, static_cast<snap::Index>(i), parent, mapping());
        require(req.outcome == Outcome::known_ok && req.request.root_raw == parent &&
                    req.request.name() == expected_object &&
                    req.request.desired_access == (file ? 0x00100081U : 0x001000a1U) && req.request.share == 1U &&
                    req.request.disposition == 1U && req.request.options == 0x00200020U &&
                    req.request.object_attributes == 0U && req.request.file_attributes == 0U &&
                    req.request.unicode_bytes == expected_object.size() * 2U &&
                    req.request.unicode_maximum == expected_object.size() * 2U + 2U && req.request.allocation_null &&
                    req.request.security_null && req.request.qos_null && req.request.ea_null &&
                    req.request.ea_length == 0U,
                "read-only request shape");
    }
    require(snap::make_archive_path_plan(root, leaf, plan, stop) == PlanStatus::used && plan.count() == wanted,
            "no second plan mutation");
}
void path_controls() {
    path_case("Q:\\Input", "archive.flzip", 3U);
    path_case("Q:\\A (B)", "x", 3U);
    std::string root = "Q:\\";
    for (std::size_t i = 0U; i < 15U; ++i) {
        root += std::string(14U, 'a');
        root.push_back('\\');
    }
    root += std::string(12U, 'b');
    const std::string leaf(63U, 'c');
    require(root.size() == 240U && leaf.size() == 63U, "maximum lexical geometry");
    path_case(root, leaf, 18U);
    struct Case {
        std::string_view root, leaf;
        PlanStatus expected;
    };
    const std::string long_leaf(64U, 'z');
    const std::array<Case, 12U> cases{{
        {"Q:\\", "a", PlanStatus::absolute},
        {"q:\\Input", "a", PlanStatus::absolute},
        {"Q:\\Input\\", "a", PlanStatus::absolute},
        {"Q:\\A\\..\\B", "a", PlanStatus::absolute},
        {"\\\\server\\share", "a", PlanStatus::absolute},
        {"Q:\\CON", "a", PlanStatus::absolute},
        {"Q:\\Input", "nested/a", PlanStatus::leaf},
        {"Q:\\Input", "archive:stream", PlanStatus::leaf},
        {"Q:\\Input", ".bad", PlanStatus::leaf},
        {"Q:\\Input", "COM1.txt", PlanStatus::leaf},
        {"Q:\\Input", "a.", PlanStatus::leaf},
        {"Q:\\Input", long_leaf, PlanStatus::leaf},
    }};
    std::atomic_bool stop{false};
    for (const auto& c : cases) {
        snap::ArchivePathPlan plan;
        require(snap::make_archive_path_plan(c.root, c.leaf, plan, stop) == c.expected && !plan.ready() &&
                    plan.count() == 0U && plan.source() == snap::no_node && plan.archive() == snap::no_node,
                "closed lexical refusal");
    }
    snap::ArchivePathPlan plan;
    stop.store(true, std::memory_order_relaxed);
    require(snap::make_archive_path_plan("Q:\\Input", "a", plan, stop) == PlanStatus::stopped && !plan.ready(),
            "stopped before copy");
    stop.store(false, std::memory_order_relaxed);
    const std::string_view alias(reinterpret_cast<const char*>(&plan), 1U);
    require(snap::make_archive_path_plan(alias, "a", plan, stop) == PlanStatus::overlap && !plan.ready(),
            "overlap before touching plan");
    require(snap::make_archive_path_plan("Q:\\Input", "a", plan, stop) == PlanStatus::ok, "request controls admission");
    const native::DeviceMapping invalid{};
    require(native::make_archive_names(plan, 1U, invalid).outcome == Outcome::known_refused &&
                native::make_archive_request(plan, 0U, 1U, mapping()).outcome == Outcome::known_refused &&
                native::make_archive_request(plan, 1U, 0U, mapping()).outcome == Outcome::known_refused &&
                native::make_archive_request(plan, 1U, std::numeric_limits<std::uint64_t>::max(), mapping()).outcome ==
                    Outcome::known_refused,
            "no invalid root or raw owner request");
}
constexpr std::uint64_t volume = 0x1122334455667788ULL;
constexpr auto signed_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
constexpr std::u16string_view relative = u"\\Input\\archive.flzip";
constexpr std::u16string_view normalized = u"\\Device\\HarddiskVolume42\\Input\\archive.flzip";
struct MarkWire {
    std::array<Byte, 24U> id{}, standard{};
    std::array<Byte, 8U> attr{};
    std::array<Byte, 40U> basic{};
    std::array<Byte, 1024U> filename{}, finalname{}, stream{};
    std::array<Byte, 32U> fs{};
    native::BoolResult standard_result{1, 0U};
    std::uint32_t volume_flags{262286U};
    explicit MarkWire(std::uint64_t extent) {
        put(id, 0U, 8U, volume);
        put(id, 8U, 8U, 0x123U);
        put(id, 16U, 8U, 0x456U);
        put(attr, 0U, 4U, 32U);
        put(basic, 0U, 8U, 1000U);
        put(basic, 16U, 8U, 3000U);
        put(basic, 24U, 8U, 4000U);
        put(basic, 32U, 4U, 32U);
        put(standard, 0U, 8U, extent);
        put(standard, 8U, 8U, extent);
        put(standard, 16U, 4U, 1U);
        put(filename, 0U, 4U, relative.size() * 2U);
        wide(filename, 4U, relative);
        wide(finalname, 0U, normalized);
        put(stream, 4U, 4U, 14U);
        put(stream, 8U, 8U, extent);
        put(stream, 16U, 8U, extent);
        wide(stream, 24U, u"::$DATA");
        wide(fs, 0U, u"NTFS");
    }
    [[nodiscard]] native::NodeWire wire() const noexcept {
        native::NodeWire w{};
        w.file_type = 1U;
        w.id = {{1, 0U}, id};
        w.attr = {{1, 0U}, attr};
        w.basic = {{1, 0U}, basic};
        w.standard = {standard_result, standard};
        w.filename = {{1, 0U}, filename};
        w.stream = {{1, 0U}, stream};
        w.fs_name = {{1, 0U}, fs};
        w.normalized_name = finalname;
        w.normalized_count = static_cast<std::uint32_t>(normalized.size());
        w.max_component = 255U;
        w.volume_flags = volume_flags;
        w.volume_serial32 = 2712847316U;
        return w;
    }
};
constexpr native::MarkInput mark_input{
    Kind::regular, snap::Access::source_file, relative, normalized, {volume, 0x122U, 0x455U}, volume, {}, true};
void mark_controls() {
    constexpr std::array<std::uint64_t, 10U> extents{0U,       71U,      72U,      65536U,     65537U,
                                                     1067363U, 1067364U, 1067365U, signed_max, signed_max + 1U};
    for (const auto extent : extents) {
        const MarkWire input(extent);
        const auto old = native::decode_mark(mark_input, input.wire());
        const auto value = native::decode_archive_mark(mark_input, input.wire());
        require(old.outcome == (extent <= raw::max_member ? Outcome::known_ok : Outcome::known_refused),
                "old member extent cap");
        require(value.outcome == (extent <= raw::max_complete ? Outcome::known_ok : Outcome::known_refused) &&
                    value.resource_refused == (extent > raw::max_complete && extent <= signed_max),
                "archive resource shape");
        if (value.outcome == Outcome::known_ok) {
            require(value.mark.extent == extent && value.mark.stream_extent == extent && value.mark.links == 1U &&
                        value.mark.identity == snap::Identity{volume, 0x123U, 0x456U} &&
                        value.mark.parent == mark_input.parent &&
                        value.mark.streams == snap::StreamShape::closed_unnamed && value.mark.deny_write_delete &&
                        (extent > raw::max_member || value.mark == old.mark),
                    "exact admitted archive mark");
        } else {
            require(value.mark == snap::Mark{}, "no mark escapes refused extent");
        }
    }
    for (std::size_t fault = 0U; fault < 8U; ++fault) {
        MarkWire input(raw::max_complete + 1U);
        switch (fault) {
        case 0U:
            put(input.stream, 0U, 4U, 40U);
            break;
        case 1U:
            put(input.stream, 24U, 2U, 'x');
            break;
        case 2U:
            put(input.stream, 8U, 8U, raw::max_complete);
            break;
        case 3U:
            put(input.standard, 16U, 4U, 2U);
            break;
        case 4U:
            put(input.attr, 4U, 4U, 0xA000000CU);
            break;
        case 5U:
            input.volume_flags = 0U;
            break;
        case 6U:
            put(input.finalname, 0U, 2U, 'x');
            break;
        case 7U:
            input.standard_result = {0, 999U};
            break;
        default:
            std::exit(1);
        }
        const auto value = native::decode_archive_mark(mark_input, input.wire());
        require(value.outcome == (fault == 7U ? Outcome::unknown : Outcome::known_refused) && !value.resource_refused &&
                    value.mark == snap::Mark{},
                "invalid metadata cannot become resource refusal");
    }
}
void read_controls() {
    struct Case {
        native::ReadInput input;
        Outcome result;
    };
    constexpr std::array<Case, 11U> cases{{
        {{65536U, 65536U, 65536U, 1U, 0U, {1, 0U}, true}, Outcome::known_ok},
        {{65537U, 65537U, 65537U, 1U, 0U, {1, 0U}, true}, Outcome::known_ok},
        {{1067364U, 1067364U, 1067364U, 1U, 0U, {1, 0U}, true}, Outcome::known_ok},
        {{1067363U, 1067363U, 1067364U, 1U, 1U, {1, 0U}, false}, Outcome::known_ok},
        {{1067364U, 1067364U, 1067365U, 1U, 1U, {1, 0U}, false}, Outcome::known_refused},
        {{1067365U, 1067365U, 1067365U, 1U, 0U, {1, 0U}, true}, Outcome::known_refused},
        {{0U, 0U, 4097U, 4097U, 4097U, {1, 0U}, false}, Outcome::known_refused},
        {{1U, 2U, 2U, 1U, 0U, {1, 0U}, true}, Outcome::known_refused},
        {{0U, 0U, 2U, 1U, 2U, {1, 0U}, false}, Outcome::unknown},
        {{0U, 0U, 3U, 1U, 1U, {1, 0U}, false}, Outcome::unknown},
        {{72U, 72U, 72U, 1U, 0U, {0, 38U}, true}, Outcome::known_refused},
    }};
    for (const auto& c : cases) {
        const auto result = native::recognize_archive_read(c.input);
        require(result.outcome == c.result && result.count == (c.result == Outcome::known_ok ? c.input.count : 0U),
                "archive cursor/EOF receipt");
    }
    require(native::recognize_read(cases[0U].input).outcome == Outcome::known_ok &&
                native::recognize_read(cases[1U].input).outcome == Outcome::known_refused,
            "old member cursor cap unchanged");
}
// Deliberately test-only synthetic refusal receipts; no actual product fallback.
class RefusalBackend final : public cli::Backend {
  public:
    explicit RefusalBackend(cli::ArchiveReceipt receipt) : receipt_(receipt) {}
    std::size_t opens{}, unexpected{};
    cli::Entitlement entitlement() noexcept override {
        ++unexpected;
        return cli::Entitlement::unavailable;
    }
    cli::ArchiveReceipt open_archive(std::string_view root, std::string_view leaf) noexcept override {
        if (root != "Q:\\Input" || leaf != "archive.flzip")
            ++unexpected;
        ++opens;
        return receipt_;
    }
    Outcome archive_check(snap::Token, std::uint64_t) noexcept override {
        ++unexpected;
        return Outcome::unknown;
    }
    Outcome archive_seek(snap::Token, unsigned) noexcept override {
        ++unexpected;
        return Outcome::unknown;
    }
    snap::Read archive_read(snap::Token, unsigned, std::size_t, raw::Output) noexcept override {
        ++unexpected;
        return {};
    }
    Outcome archive_close(snap::Token) noexcept override {
        ++unexpected;
        return Outcome::unknown;
    }
    cli::TransactionReceipt create(const cli::CommandPlan&, const std::atomic_bool&) noexcept override {
        ++unexpected;
        return {};
    }
    cli::TransactionReceipt extract(const cli::CommandPlan&, raw::View, const raw::Manifest&,
                                    const std::atomic_bool&) noexcept override {
        ++unexpected;
        return {};
    }

  private:
    cli::ArchiveReceipt receipt_;
};
void receipt_controls() {
    using AR = cli::ArchiveRefusal;
    struct Case {
        cli::ArchiveReceipt receipt;
        unsigned code;
        cli::Reason why;
    };
    constexpr std::array<Case, 8U> cases{{
        {{Outcome::known_refused, 0U, 0U, AR::ordinary}, 5U, cli::Reason::known_abort},
        {{Outcome::known_refused, 0U, 0U, AR::resource}, 8U, cli::Reason::resource_refused},
        {{Outcome::known_ok, 7U, 65536U, AR::resource}, 79U, cli::Reason::unknown},
        {{Outcome::known_refused, 7U, 0U, AR::resource}, 79U, cli::Reason::unknown},
        {{Outcome::known_refused, 0U, 65536U, AR::resource}, 79U, cli::Reason::unknown},
        {{Outcome::unknown, 7U, 0U, AR::resource}, 79U, cli::Reason::unknown},
        {{Outcome::known_refused, 0U, 0U, static_cast<AR>(99)}, 79U, cli::Reason::unknown},
        {{Outcome::unknown, 7U, 0U, AR::ordinary}, 79U, cli::Reason::unknown},
    }};
    constexpr std::array<std::u16string_view, 5U> args{u"verify", u"--archive-root", u"Q:\\Input", u"--archive-leaf",
                                                       u"archive.flzip"};
    for (const auto& c : cases) {
        cli::CommandPlan plan;
        cli::State state;
        std::atomic_bool stop{false};
        RefusalBackend b(c.receipt);
        require(cli::parse(args, plan, stop) == cli::ParseStatus::ok, "free verify grammar");
        const auto storage = std::as_bytes(std::span{&b, 1U});
        const auto result = cli::dispatch(plan, b, storage, state, stop);
        require(result.code == c.code && result.reason == c.why &&
                    result.publication == cli::Publication::not_published && b.opens == 1U && b.unexpected == 0U &&
                    state.retained_bytes() == 0U &&
                    state.archive_life() == (c.code == 79U ? snap::Life::unknown : snap::Life::empty),
                "resource classification before allocation and any successor");
        const auto repeated = cli::dispatch(plan, b, storage, state, stop);
        require(repeated.code == result.code && repeated.reason == result.reason && b.opens == 1U && b.unexpected == 0U,
                "no retry or entitlement callback");
    }
}
}  // namespace
int main() {
    path_controls();
    mark_controls();
    read_controls();
    receipt_controls();
    std::printf("ZIP_CLEAN_ARCHIVE_PROFILE_R0 PASS path=15 mark=10+8 read=11 receipt=8 checks=%zu native=NO user=NO "
                "output=NO\n",
                checks);
    return 0;
}

#include "flzip_user_root_native_adapter_records.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace native = snap::native_adapter;
namespace records = snap::win32_records;
namespace {
using snap::Access;
using snap::Byte;
using snap::Digest;
using snap::Identity;
using snap::Index;
using snap::Kind;
using snap::Mark;
using snap::Outcome;
using snap::Output;
using snap::Plan;
using snap::View;

std::size_t checks{};
void require(bool v, std::string_view label) {
    ++checks;
    if (!v) {
        std::fprintf(stderr, "native record contract failed: %.*s\n", static_cast<int>(label.size()), label.data());
        std::exit(1);
    }
}
unsigned digit(char c) {
    require((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'), "fixture hex");
    return static_cast<unsigned>(c <= '9' ? c - '0' : c - 'a' + 10);
}
void seed(Output out, std::string_view hex) {
    require(hex.size() % 2U == 0U && hex.size() / 2U <= out.size(), "fixture seed");
    std::fill(out.begin(), out.end(), Byte{});
    for (std::size_t i = 0U; i < hex.size() / 2U; ++i)
        out[i] = static_cast<Byte>(digit(hex[2U * i]) * 16U + digit(hex[2U * i + 1U]));
}
struct Patch {
    std::string_view field;
    std::size_t offset{};
    std::string_view before{}, after{};
    std::uint64_t old_scalar{}, new_scalar{};
};
void patch_bytes(Output out, const Patch& p) {
    require(p.before.size() == p.after.size() && p.before.size() % 2U == 0U && p.offset <= out.size() &&
                p.before.size() / 2U <= out.size() - p.offset,
            "patch extent");
    for (std::size_t i = 0U; i < p.before.size() / 2U; ++i) {
        require(out[p.offset + i] == static_cast<Byte>(digit(p.before[i * 2U]) * 16U + digit(p.before[i * 2U + 1U])),
                "patch old");
        out[p.offset + i] = static_cast<Byte>(digit(p.after[i * 2U]) * 16U + digit(p.after[i * 2U + 1U]));
    }
}
template <class T> void scalar(T& field, const Patch& p) {
    require(static_cast<std::uint64_t>(field) == p.old_scalar, "patch old scalar");
    field = static_cast<T>(p.new_scalar);
}
struct WireData {
    std::array<Byte, 24U> id{}, standard{};
    std::array<Byte, 8U> attr{};
    std::array<Byte, 40U> basic{};
    std::array<Byte, 1024U> filename{}, finalname{}, stream{};
    std::array<Byte, 4U> sensitive{};
    std::array<Byte, 32U> fs{};
    std::array<Byte, 92U> acl{};
    std::uint32_t file_type{}, final_count{}, max_component{}, volume_flags{}, volume_serial{}, acl_extent{};
    std::uint32_t stream_error{};
    std::int32_t stream_bool{}, volume_bool{}, acl_bool{};
    bool directory{}, has_acl{};
    [[nodiscard]] native::NodeWire wire() const noexcept {
        native::NodeWire w{};
        w.file_type = file_type;
        w.id = {{1, 0U}, id};
        w.attr = {{1, 0U}, attr};
        w.basic = {{1, 0U}, basic};
        w.standard = {{1, 0U}, standard};
        w.filename = {{1, 0U}, filename};
        w.stream = {{stream_bool, stream_error}, stream};
        w.case_sensitive = {{1, 0U}, directory ? View(sensitive) : View{}};
        w.fs_name = {{volume_bool, 0U}, fs};
        w.acl = {{acl_bool, 0U}, has_acl ? View(acl) : View{}};
        w.normalized_name = finalname;
        w.normalized_count = final_count;
        w.max_component = max_component;
        w.volume_flags = volume_flags;
        w.volume_serial32 = volume_serial;
        w.acl_extent = acl_extent;
        return w;
    }
    void change(const Patch& p) {
        if (p.field == "id")
            patch_bytes(id, p);
        else if (p.field == "attrTag")
            patch_bytes(attr, p);
        else if (p.field == "basic")
            patch_bytes(basic, p);
        else if (p.field == "standard")
            patch_bytes(standard, p);
        else if (p.field == "fileName")
            patch_bytes(filename, p);
        else if (p.field == "finalNtName")
            patch_bytes(finalname, p);
        else if (p.field == "stream")
            patch_bytes(stream, p);
        else if (p.field == "caseSensitive")
            patch_bytes(sensitive, p);
        else if (p.field == "volumeFsName")
            patch_bytes(fs, p);
        else if (p.field == "acl")
            patch_bytes(acl, p);
        else if (p.field == "fileType")
            scalar(file_type, p);
        else if (p.field == "finalCount")
            scalar(final_count, p);
        else if (p.field == "maxComponent")
            scalar(max_component, p);
        else if (p.field == "volumeFlags")
            scalar(volume_flags, p);
        else if (p.field == "volumeSerial32")
            scalar(volume_serial, p);
        else if (p.field == "aclExtent")
            scalar(acl_extent, p);
        else if (p.field == "streamError")
            scalar(stream_error, p);
        else if (p.field == "streamBool")
            scalar(stream_bool, p);
        else
            require(false, "unknown fixture patch");
    }
};
struct Base {
    std::string_view id, attr, basic, standard, filename, finalname, stream, sensitive, fs, acl;
    std::uint32_t ft, count, component, flags, serial, acl_length, stream_error;
    std::int32_t stream_bool, volume_bool, acl_bool;
    bool directory, has_acl;
    std::u16string_view relative, normalized;
    Mark expected;
    [[nodiscard]] WireData materialize() const {
        WireData d{};
        seed(d.id, id);
        seed(d.attr, attr);
        seed(d.basic, basic);
        seed(d.standard, standard);
        seed(d.filename, filename);
        seed(d.finalname, finalname);
        seed(d.stream, stream);
        seed(d.sensitive, sensitive);
        seed(d.fs, fs);
        seed(d.acl, acl);
        d.file_type = ft;
        d.final_count = count;
        d.max_component = component;
        d.volume_flags = flags;
        d.volume_serial = serial;
        d.acl_extent = acl_length;
        d.stream_error = stream_error;
        d.stream_bool = stream_bool;
        d.volume_bool = volume_bool;
        d.acl_bool = acl_bool;
        d.directory = directory;
        d.has_acl = has_acl;
        return d;
    }
};
struct MarkCase {
    std::string_view name;
    std::size_t base{};
    Outcome expected{};
    std::array<Patch, 2U> patches{};
    std::size_t patch_count{};
};
struct MappingCase {
    std::string_view name, hex;
    std::uint32_t count{}, drive{};
    Outcome expected{};
};
struct OpenCase {
    std::string_view name;
    records::OpenReceipt receipt;
    records::OpenShape expected;
};
struct RequestCase {
    std::string_view role;
    Index index{};
    std::uint64_t parent{};
    std::u16string_view name;
    std::uint32_t desired{}, share{}, disposition{}, options{}, attributes{}, file_attributes{};
    std::uint16_t length{}, max_length{};
    bool allocation{}, security{}, qos{}, ea{};
    std::uint32_t ea_length{};
};
struct TokenData {
    std::array<Byte, 512U> user{};
    std::array<Byte, 56U> stats{};
    std::uint64_t base{}, process_raw{}, thread_raw{};
    std::uint32_t returned{}, stats_length{}, thread_error{};
    std::int32_t process_bool{}, thread_bool{};
    void change(const Patch& p) {
        if (p.field == "user")
            patch_bytes(user, p);
        else if (p.field == "stats")
            patch_bytes(stats, p);
        else if (p.field == "returnedLength")
            scalar(returned, p);
        else if (p.field == "statsLength")
            scalar(stats_length, p);
        else if (p.field == "threadError")
            scalar(thread_error, p);
        else if (p.field == "threadBool")
            scalar(thread_bool, p);
        else if (p.field == "threadRaw")
            scalar(thread_raw, p);
        else if (p.field == "processRaw")
            scalar(process_raw, p);
        else
            require(false, "unknown token fixture patch");
    }
};
struct TokenCase {
    std::string_view name;
    Outcome expected{};
    std::array<Patch, 2U> patches{};
    std::size_t patch_count{};
};
struct QueryCase {
    std::string_view name;
    native::BoolResult value;
    native::QueryKind kind;
    Outcome expected;
};
struct ReadCase {
    std::string_view name;
    native::ReadInput value;
    Outcome expected;
    bool refused_before{};
};
struct HashCase {
    std::size_t extent, blocks;
    std::string_view digest;
};
struct OwnerCase {
    std::string_view name;
    std::uint64_t raw;
    Outcome request, process;
    native::ThreadTokenShape thread;
};
struct TokenSupplement {
    std::string_view name, hex;
    std::uint64_t base;
    std::uint32_t length;
    Outcome expected;
};

constexpr std::array<Base, 6U> bases{{
    {"887766554433221100010000000000000002",
     "10",
     "e803000000000000d007000000000000b80b000000000000a00f00000000000010",
     "00000000000000000000000000000000010000000001",
     "020000005c",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c",
     "",
     "",
     "4e005400460053",
     "",
     1U,
     25U,
     255U,
     262286U,
     2712847316U,
     0U,
     38U,
     0,
     1,
     0,
     true,
     false,
     u"\\",
     u"\\Device\\HarddiskVolume42\\",
     Mark{Identity{1234605616436508552ULL, 256ULL, 512ULL}, Identity{}, Kind::drive, 0ULL, 0ULL, 1000, 3000, 4000, 16U,
          1U, snap::StreamShape::closed_none, true, true, true, true, true, false, true, false}},
    {"887766554433221101010000000000000102",
     "10",
     "e903000000000000d107000000000000b90b000000000000a10f00000000000010",
     "00000000000000000000000000000000010000000001",
     "0c0000005c0049006e007000750074",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074",
     "",
     "",
     "4e005400460053",
     "",
     1U,
     30U,
     255U,
     262286U,
     2712847316U,
     0U,
     38U,
     0,
     1,
     0,
     true,
     false,
     u"\\Input",
     u"\\Device\\HarddiskVolume42\\Input",
     Mark{Identity{1234605616436508552ULL, 257ULL, 513ULL}, Identity{1234605616436508552ULL, 256ULL, 512ULL},
          Kind::directory, 0ULL, 0ULL, 1001, 3001, 4001, 16U, 1U, snap::StreamShape::closed_none, true, true, true,
          true, true, false, true, false}},
    {"887766554433221102010000000000000202",
     "10",
     "ea03000000000000d207000000000000ba0b000000000000a20f00000000000010",
     "00000000000000000000000000000000010000000001",
     "0e0000005c004f00750074007000750074",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "4f00750074007000750074",
     "",
     "",
     "4e005400460053",
     "0100048014000000000000000000000030000000010500000000000515000000010000000200000003000000e90300000200"
     "2c0001000000000024009f011200010500000000000515000000010000000200000003000000e903",
     1U,
     31U,
     255U,
     262286U,
     2712847316U,
     92U,
     38U,
     0,
     1,
     1,
     true,
     true,
     u"\\Output",
     u"\\Device\\HarddiskVolume42\\Output",
     Mark{Identity{1234605616436508552ULL, 258ULL, 514ULL}, Identity{1234605616436508552ULL, 256ULL, 512ULL},
          Kind::directory, 0ULL, 0ULL, 1002, 3002, 4002, 16U, 1U, snap::StreamShape::closed_none, true, true, true,
          true, true, false, true, true}},
    {"887766554433221103010000000000000302",
     "20",
     "eb03000000000000d307000000000000bb0b000000000000a30f00000000000020",
     "0010000000000000030000000000000001",
     "100000005c0049006e007000750074005c0061",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074005c0061",
     "000000000e000000030000000000000000100000000000003a003a00240044004100540041",
     "",
     "4e005400460053",
     "",
     1U,
     32U,
     255U,
     262286U,
     2712847316U,
     0U,
     0U,
     1,
     1,
     0,
     false,
     false,
     u"\\Input\\a",
     u"\\Device\\HarddiskVolume42\\Input\\a",
     Mark{Identity{1234605616436508552ULL, 259ULL, 515ULL}, Identity{1234605616436508552ULL, 257ULL, 513ULL},
          Kind::regular, 3ULL, 3ULL, 1003, 3003, 4003, 32U, 1U, snap::StreamShape::closed_unnamed, true, true, true,
          true, true, false, false, false}},
    {"887766554433221104010000000000000402",
     "10",
     "ec03000000000000d407000000000000bc0b000000000000a40f00000000000010",
     "00000000000000000000000000000000010000000001",
     "160000005c0049006e007000750074005c0064006f00630073",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074005c0064006f00630073",
     "",
     "",
     "4e005400460053",
     "",
     1U,
     35U,
     255U,
     262286U,
     2712847316U,
     0U,
     38U,
     0,
     1,
     0,
     true,
     false,
     u"\\Input\\docs",
     u"\\Device\\HarddiskVolume42\\Input\\docs",
     Mark{Identity{1234605616436508552ULL, 260ULL, 516ULL}, Identity{1234605616436508552ULL, 257ULL, 513ULL},
          Kind::directory, 0ULL, 0ULL, 1004, 3004, 4004, 16U, 1U, snap::StreamShape::closed_none, true, true, true,
          true, true, false, true, false}},
    {"887766554433221105010000000000000502",
     "20",
     "ed03000000000000d507000000000000bd0b000000000000a50f00000000000020",
     "0010000000000000011000000000000001",
     "280000005c0049006e007000750074005c0064006f00630073005c006e006f00740065002e007400780074",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "49006e007000750074005c0064006f00630073005c006e006f00740065002e007400780074",
     "000000000e000000011000000000000000100000000000003a003a00240044004100540041",
     "",
     "4e005400460053",
     "",
     1U,
     44U,
     255U,
     262286U,
     2712847316U,
     0U,
     0U,
     1,
     1,
     0,
     false,
     false,
     u"\\Input\\docs\\note.txt",
     u"\\Device\\HarddiskVolume42\\Input\\docs\\note.txt",
     Mark{Identity{1234605616436508552ULL, 261ULL, 517ULL}, Identity{1234605616436508552ULL, 260ULL, 516ULL},
          Kind::regular, 4097ULL, 4097ULL, 1005, 3005, 4005, 32U, 1U, snap::StreamShape::closed_unnamed, true, true,
          true, true, true, false, false, false}},
}};
constexpr std::array<MappingCase, 13U> mapping_cases{{
    {"single-fixed-device",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032", 26U, 3U,
     Outcome::known_ok},
    {"max-ten-digit-device",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500310032003300"
     "34003500360037003800390030",
     34U, 3U, Outcome::known_ok},
    {"wrong-drive-type",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032", 26U, 4U,
     Outcome::known_refused},
    {"zero-return", "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032",
     0U, 3U, Outcome::known_refused},
    {"too-large-count",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032", 65U, 3U,
     Outcome::known_refused},
    {"missing-double-NUL",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032", 25U, 3U,
     Outcome::known_refused},
    {"two-current-prior-mappings",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032000000"
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340033",
     51U, 3U, Outcome::known_refused},
    {"SUBST-alias", "5c003f003f005c0043003a005c0046006f006c006400650072", 15U, 3U, Outcome::known_refused},
    {"UNC-redirector", "5c004400650076006900630065005c004d00750070005c00730068006100720065", 19U, 3U,
     Outcome::known_refused},
    {"no-digit", "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d0065", 24U, 3U,
     Outcome::known_refused},
    {"leading-zero", "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500300031",
     26U, 3U, Outcome::known_refused},
    {"trailing-child",
     "5c004400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032005c00"
     "46006f006c006400650072",
     33U, 3U, Outcome::known_refused},
    {"device-case-alias",
     "5c006400650076006900630065005c0048006100720064006400690073006b0056006f006c0075006d006500340032", 26U, 3U,
     Outcome::known_refused},
}};
constexpr std::array<OpenCase, 12U> open_cases{{
    {"exact-held", records::OpenReceipt{0U, 0U, 1ULL, 401ULL}, records::OpenShape::held},
    {"exact-null-absent-sentinel", records::OpenReceipt{3221225524U, 4294967295U, 18446744073709551615ULL, 0ULL},
     records::OpenShape::known_absent},
    {"exact-null-absent-completed", records::OpenReceipt{3221225524U, 3221225524U, 0ULL, 0ULL},
     records::OpenShape::known_absent},
    {"sharing-violation-not-generalized", records::OpenReceipt{3221225539U, 4294967295U, 18446744073709551615ULL, 0ULL},
     records::OpenShape::unknown},
    {"access-denied-not-generalized", records::OpenReceipt{3221225506U, 4294967295U, 18446744073709551615ULL, 0ULL},
     records::OpenShape::unknown},
    {"pending", records::OpenReceipt{259U, 4294967295U, 18446744073709551615ULL, 0ULL}, records::OpenShape::unknown},
    {"success-null", records::OpenReceipt{0U, 0U, 1ULL, 0ULL}, records::OpenShape::unknown},
    {"success-invalid", records::OpenReceipt{0U, 0U, 1ULL, 18446744073709551615ULL}, records::OpenShape::unknown},
    {"success-wrong-information", records::OpenReceipt{0U, 0U, 2ULL, 401ULL}, records::OpenShape::unknown},
    {"success-completion-fail", records::OpenReceipt{0U, 3221225506U, 1ULL, 401ULL}, records::OpenShape::unknown},
    {"absent-nonnull", records::OpenReceipt{3221225524U, 3221225524U, 0ULL, 401ULL}, records::OpenShape::unknown},
    {"warning", records::OpenReceipt{1073741824U, 0U, 1ULL, 401ULL}, records::OpenShape::unknown},
}};
constexpr std::array<OpenCase, 7U> open_supplement{{
    {"zero", records::OpenReceipt{0U, 0U, 1ULL, 0ULL}, records::OpenShape::unknown},
    {"positive-min", records::OpenReceipt{0U, 0U, 1ULL, 1ULL}, records::OpenShape::held},
    {"positive-max", records::OpenReceipt{0U, 0U, 1ULL, 9223372036854775807ULL}, records::OpenShape::held},
    {"first-high-bit", records::OpenReceipt{0U, 0U, 1ULL, 9223372036854775808ULL}, records::OpenShape::unknown},
    {"pseudo-thread", records::OpenReceipt{0U, 0U, 1ULL, 18446744073709551614ULL}, records::OpenShape::unknown},
    {"pseudo-token", records::OpenReceipt{0U, 0U, 1ULL, 18446744073709551612ULL}, records::OpenShape::unknown},
    {"invalid", records::OpenReceipt{0U, 0U, 1ULL, 18446744073709551615ULL}, records::OpenShape::unknown},
}};
constexpr std::array<RequestCase, 9U> requests{{
    {"drive", 0U, 0ULL, u"\\??\\Q:\\", 1048737U, 1U, 1U, 2097184U, 0U, 0U, 14U, 16U, true, true, true, true, 0U},
    {"source", 1U, 101ULL, u"Input", 1048737U, 1U, 1U, 2097184U, 0U, 0U, 10U, 12U, true, true, true, true, 0U},
    {"destination", 2U, 101ULL, u"Output", 1179809U, 1U, 1U, 2097184U, 0U, 0U, 12U, 14U, true, true, true, true, 0U},
    {"file", 3U, 102ULL, u"a", 1048705U, 1U, 1U, 2097184U, 0U, 0U, 2U, 4U, true, true, true, true, 0U},
    {"source_directory", 4U, 102ULL, u"docs", 1048737U, 1U, 1U, 2097184U, 0U, 0U, 8U, 10U, true, true, true, true, 0U},
    {"file", 5U, 105ULL, u"note.txt", 1048705U, 1U, 1U, 2097184U, 0U, 0U, 16U, 18U, true, true, true, true, 0U},
    {"shared_source_destination", 1U, 101ULL, u"Both", 1179809U, 1U, 1U, 2097184U, 0U, 0U, 8U, 10U, true, true, true,
     true, 0U},
    {"absence_final", 65535U, 103ULL, u"final.flzip", 1048704U, 1U, 1U, 2097184U, 0U, 0U, 22U, 24U, true, true, true,
     true, 0U},
    {"absence_stage", 65535U, 103ULL, u"stage.tmp", 1048704U, 1U, 1U, 2097184U, 0U, 0U, 18U, 20U, true, true, true,
     true, 0U},
}};
constexpr std::array<MarkCase, 58U> mark_cases{{
    {"native-record-positive-0", 0U, Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"native-record-positive-1", 1U, Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"native-record-positive-2", 2U, Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"native-record-positive-3", 3U, Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"native-record-positive-4", 4U, Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"native-record-positive-5", 5U, Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"last-access-only-does-not-change-mark", 3U, Outcome::known_ok,
     std::array<Patch, 2U>{Patch{"basic", 8U, "d307000000000000", "dd3d0f0000000000"}}, 1U},
    {"stale-last-error-on-stream-success-ignored", 3U, Outcome::known_ok,
     std::array<Patch, 2U>{Patch{"streamError", 0U, {}, {}, 0ULL, 5ULL}}, 1U},
    {"file-type-pipe", 3U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"fileType", 0U, {}, {}, 1ULL, 3ULL}},
     1U},
    {"file-type-unknown", 3U, Outcome::unknown, std::array<Patch, 2U>{Patch{"fileType", 0U, {}, {}, 1ULL, 0ULL}}, 1U},
    {"id-volume-zero", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"id", 0U, "8877665544332211", "0000000000000000"}}, 1U},
    {"id-zero-128", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"id", 8U, "03010000000000000302000000000000", "00000000000000000000000000000000"}},
     1U},
    {"id-other-volume", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"id", 0U, "8877665544332211", "8977665544332211"}}, 1U},
    {"id-alias-held-parent", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"id", 8U, "03010000000000000302000000000000", "01010000000000000102000000000000"}},
     1U},
    {"attr-basic-mismatch", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"attrTag", 0U, "20000000", "80000000"}}, 1U},
    {"attr-reparse-bit", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"attrTag", 0U, "20000000", "20040000"}, Patch{"basic", 32U, "20000000", "20040000"}},
     2U},
    {"tag-nonzero-without-reparse", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"attrTag", 4U, "00000000", "0c0000a0"}}, 1U},
    {"attr-unadmitted-encrypted", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"attrTag", 0U, "20000000", "20400000"}, Patch{"basic", 32U, "20000000", "20400000"}},
     2U},
    {"creation-negative", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"basic", 0U, "eb03000000000000", "ffffffffffffffff"}}, 1U},
    {"lastwrite-negative", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"basic", 16U, "bb0b000000000000", "ffffffffffffffff"}}, 1U},
    {"change-negative", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"basic", 24U, "a30f000000000000", "ffffffffffffffff"}}, 1U},
    {"allocation-negative", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 0U, "0010000000000000", "ffffffffffffffff"}}, 1U},
    {"extent-negative", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 8U, "0300000000000000", "ffffffffffffffff"}}, 1U},
    {"extent-member-plus1", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 8U, "0300000000000000", "0100010000000000"}}, 1U},
    {"hardlink-file-two", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 16U, "01000000", "02000000"}}, 1U},
    {"link-zero-directory", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 16U, "01000000", "00000000"}}, 1U},
    {"delete-pending", 3U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"standard", 20U, "00", "01"}}, 1U},
    {"delete-bool-noncanonical", 3U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"standard", 20U, "00", "02"}},
     1U},
    {"directory-bool-noncanonical", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 21U, "01", "02"}}, 1U},
    {"directory-kind-mismatch", 3U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"standard", 21U, "00", "01"}},
     1U},
    {"directory-extent-nonzero", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"standard", 8U, "0000000000000000", "0100000000000000"}}, 1U},
    {"file-name-length-odd", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"fileName", 0U, "10000000", "07000000"}}, 1U},
    {"file-name-length-zero", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"fileName", 0U, "10000000", "00000000"}}, 1U},
    {"file-name-length-too-large", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"fileName", 0U, "10000000", "fe030000"}}, 1U},
    {"file-name-case-alias", 3U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"fileName", 18U, "6100", "4100"}},
     1U},
    {"file-name-parent-mismatch", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"fileName", 6U, "4900", "5800"}}, 1U},
    {"file-name-interior-NUL", 3U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"fileName", 6U, "4900", "0000"}},
     1U},
    {"normalized-device-mismatch", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"finalNtName", 46U, "3200", "3300"}}, 1U},
    {"normalized-suffix-case-mismatch", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"finalNtName", 62U, "6100", "4100"}}, 1U},
    {"normalized-count-zero", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"finalCount", 0U, {}, {}, 32ULL, 0ULL}}, 1U},
    {"normalized-return-required-cap", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"finalCount", 0U, {}, {}, 32ULL, 512ULL}}, 1U},
    {"normalized-missing-terminator", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"finalNtName", 64U, "0000", "5800"}}, 1U},
    {"stream-second-record", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"stream", 0U, "00000000", "28000000"}}, 1U},
    {"stream-logical-mismatch", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"stream", 8U, "0300000000000000", "0200000000000000"}}, 1U},
    {"stream-directory-bad-error", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"streamError", 0U, {}, {}, 38ULL, 5ULL}}, 1U},
    {"stream-directory-success", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"streamBool", 0U, {}, {}, 0ULL, 1ULL}}, 1U},
    {"case-directory-sensitive", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"caseSensitive", 0U, "00000000", "01000000"}}, 1U},
    {"case-directory-unknown-flag", 4U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"caseSensitive", 0U, "00000000", "02000000"}}, 1U},
    {"volume-non-NTFS", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"volumeFsName", 0U, "4e00540046005300", "5200650046005300"}}, 1U},
    {"volume-serial32-distinct-not-file-id", 3U, Outcome::known_ok,
     std::array<Patch, 2U>{Patch{"volumeSerial32", 0U, {}, {}, 2712847316ULL, 305419896ULL}}, 1U},
    {"volume-missing-named-streams", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"volumeFlags", 0U, {}, {}, 262286ULL, 142ULL}}, 1U},
    {"volume-component-cap-small", 3U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"maxComponent", 0U, {}, {}, 255ULL, 62ULL}}, 1U},
    {"acl-owner-SID-other", 2U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"acl", 44U, "e9030000", "0f270000"}}, 1U},
    {"acl-other-write-ACE", 2U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"acl", 88U, "e9030000", "0f270000"}}, 1U},
    {"acl-return-length-truncated", 2U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"aclExtent", 0U, {}, {}, 92ULL, 91ULL}}, 1U},
    {"acl-return-length-over-cap", 2U, Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"aclExtent", 0U, {}, {}, 92ULL, 65537ULL}}, 1U},
    {"acl-unknown-control-bit", 2U, Outcome::known_refused, std::array<Patch, 2U>{Patch{"acl", 2U, "0480", "4480"}},
     1U},
    {"acl-known-protected", 2U, Outcome::known_ok, std::array<Patch, 2U>{Patch{"acl", 2U, "0480", "0490"}}, 1U},
}};
constexpr std::array<TokenCase, 19U> token_cases{{
    {"exact-primary-no-impersonation", Outcome::known_ok, std::array<Patch, 2U>{}, 0U},
    {"thread-token-present-known-close", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"threadBool", 0U, {}, {}, 0ULL, 1ULL}, Patch{"threadRaw", 0U, {}, {}, 0ULL, 778ULL}},
     2U},
    {"thread-token-failed-nonnull", Outcome::unknown,
     std::array<Patch, 2U>{Patch{"threadRaw", 0U, {}, {}, 0ULL, 778ULL}}, 1U},
    {"thread-token-anonymous", Outcome::unknown,
     std::array<Patch, 2U>{Patch{"threadError", 0U, {}, {}, 1008ULL, 1347ULL}}, 1U},
    {"process-token-null", Outcome::unknown, std::array<Patch, 2U>{Patch{"processRaw", 0U, {}, {}, 777ULL, 0ULL}}, 1U},
    {"process-token-invalid", Outcome::unknown,
     std::array<Patch, 2U>{Patch{"processRaw", 0U, {}, {}, 777ULL, 18446744073709551615ULL}}, 1U},
    {"user-length-small", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"returnedLength", 0U, {}, {}, 44ULL, 15ULL}}, 1U},
    {"user-length-over", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"returnedLength", 0U, {}, {}, 44ULL, 513ULL}}, 1U},
    {"sid-pointer-before-base", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"user", 0U, "1000000010000000", "fcffffff0f000000"}}, 1U},
    {"sid-pointer-header", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"user", 0U, "1000000010000000", "0800000010000000"}}, 1U},
    {"sid-pointer-misaligned", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"user", 0U, "1000000010000000", "1100000010000000"}}, 1U},
    {"sid-pointer-over-end", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"user", 0U, "1000000010000000", "fe01000010000000"}}, 1U},
    {"sid-subauth-count-outside", Outcome::known_refused, std::array<Patch, 2U>{Patch{"user", 17U, "05", "10"}}, 1U},
    {"sid-revision-wrong", Outcome::known_refused, std::array<Patch, 2U>{Patch{"user", 16U, "01", "02"}}, 1U},
    {"sid-return-length-truncated", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"returnedLength", 0U, {}, {}, 44ULL, 43ULL}}, 1U},
    {"stats-length-wrong", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"statsLength", 0U, {}, {}, 56ULL, 55ULL}}, 1U},
    {"stats-impersonation-not-primary", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"stats", 24U, "01000000", "02000000"}}, 1U},
    {"stats-modified-id-recheck", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"stats", 48U, "0003000000000000", "0103000000000000"}}, 1U},
    {"stats-auth-id-recheck", Outcome::known_refused,
     std::array<Patch, 2U>{Patch{"stats", 8U, "0002000000000000", "0102000000000000"}}, 1U},
}};
constexpr std::array<QueryCase, 12U> queries{{
    {"bool-success-stale-error", native::BoolResult{1, 6U}, native::QueryKind::ordinary, Outcome::known_ok},
    {"bool-success-noncanonical", native::BoolResult{2, 0U}, native::QueryKind::ordinary, Outcome::unknown},
    {"bool-false-access", native::BoolResult{0, 5U}, native::QueryKind::ordinary, Outcome::known_refused},
    {"bool-false-unsupported", native::BoolResult{0, 50U}, native::QueryKind::ordinary, Outcome::known_refused},
    {"bool-false-invalid-parameter", native::BoolResult{0, 87U}, native::QueryKind::ordinary, Outcome::known_refused},
    {"bool-false-cap", native::BoolResult{0, 122U}, native::QueryKind::ordinary, Outcome::known_refused},
    {"bool-false-more-data", native::BoolResult{0, 234U}, native::QueryKind::ordinary, Outcome::known_refused},
    {"bool-false-invalid-handle", native::BoolResult{0, 6U}, native::QueryKind::ordinary, Outcome::unknown},
    {"bool-false-unset", native::BoolResult{0, 4294967295U}, native::QueryKind::ordinary, Outcome::unknown},
    {"bool-false-zero", native::BoolResult{0, 0U}, native::QueryKind::ordinary, Outcome::unknown},
    {"bool-directory-stream-eof", native::BoolResult{0, 38U}, native::QueryKind::directory_stream, Outcome::known_ok},
    {"bool-file-stream-eof", native::BoolResult{0, 38U}, native::QueryKind::regular_stream, Outcome::known_refused},
}};
constexpr std::array<ReadCase, 12U> reads{{
    {"exact-three", native::ReadInput{0ULL, 0ULL, 3ULL, 3U, 3U, native::BoolResult{1, 0U}, false}, Outcome::known_ok,
     false},
    {"exact-eof", native::ReadInput{3ULL, 3ULL, 3ULL, 1U, 0U, native::BoolResult{1, 0U}, true}, Outcome::known_ok,
     false},
    {"empty-eof", native::ReadInput{0ULL, 0ULL, 0ULL, 1U, 0U, native::BoolResult{1, 0U}, true}, Outcome::known_ok,
     false},
    {"known-short", native::ReadInput{0ULL, 0ULL, 2ULL, 3U, 2U, native::BoolResult{1, 0U}, false},
     Outcome::known_refused, false},
    {"extra-byte-at-eof", native::ReadInput{3ULL, 3ULL, 4ULL, 1U, 1U, native::BoolResult{1, 0U}, true},
     Outcome::known_refused, false},
    {"cursor-pre-mismatch", native::ReadInput{0ULL, 1ULL, 4ULL, 3U, 3U, native::BoolResult{1, 0U}, false},
     Outcome::known_refused, true},
    {"cursor-post-mismatch", native::ReadInput{0ULL, 0ULL, 2ULL, 3U, 3U, native::BoolResult{1, 0U}, false},
     Outcome::unknown, false},
    {"count-greater-than-request", native::ReadInput{0ULL, 0ULL, 4ULL, 3U, 4U, native::BoolResult{1, 0U}, false},
     Outcome::unknown, false},
    {"sync-false-eof-not-accepted", native::ReadInput{3ULL, 3ULL, 0ULL, 1U, 0U, native::BoolResult{0, 38U}, true},
     Outcome::known_refused, false},
    {"false-access-empty", native::ReadInput{0ULL, 0ULL, 0ULL, 3U, 0U, native::BoolResult{0, 5U}, false},
     Outcome::known_refused, false},
    {"false-nonzero-count", native::ReadInput{0ULL, 0ULL, 0ULL, 3U, 1U, native::BoolResult{0, 5U}, false},
     Outcome::unknown, false},
    {"false-invalid-handle", native::ReadInput{0ULL, 0ULL, 0ULL, 3U, 0U, native::BoolResult{0, 6U}, false},
     Outcome::unknown, false},
}};
constexpr std::array<HashCase, 12U> hash_cases{{
    {0U, 1U, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {1U, 1U, "ab897fbdedfa502b2d839b6a56100887dccdc507555c282e59589e06300a62e2"},
    {3U, 1U, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
    {55U, 1U, "0c43a30970ee9525a6603d5656803c325bded148fa65bbd363df54cb3ac3dee5"},
    {56U, 2U, "f4dcdc09c846d1b3621701516b300055c1e7875e216ba019dd4423f5a420f2d0"},
    {63U, 2U, "ba3bb62c4369fe74e7b94392d0f04ed284a7b5d7295bfa48fabdb25c01d85ab7"},
    {64U, 2U, "cb6862268ca7c02e7b6af558f0e3d236ce9ec7ff41cc746b2848c04c582da94e"},
    {65U, 2U, "b68af55df9ce8ee60870e45d10e36b2e8363c9896f6e62478dcb6f593a4d7133"},
    {4095U, 65U, "66f39c4765119a21f5af5de45c21baa547434fbe4c4b355cad80ce76f7e7d3cb"},
    {4096U, 65U, "f965b526538d757ca2d6114af6517c57cbcb3650b71d8cfb92046a04ef2f566b"},
    {4097U, 65U, "6dea11fd585c26a1d50de04c9fc6c9b3f6918df71bcd53eda777069cd5512243"},
    {65536U, 1025U, "0bca3b5b2577c1341e7c61a10d9b664333ab04ed8976c8b594a75353dc2fb0ef"},
}};
constexpr std::array<OwnerCase, 4U> owner_supplement{{
    {"ordinary", 101ULL, Outcome::known_ok, Outcome::known_ok, native::ThreadTokenShape::held_refuse},
    {"signed-negative", 9223372036854775808ULL, Outcome::known_refused, Outcome::unknown,
     native::ThreadTokenShape::unknown},
    {"pseudo-thread", 18446744073709551614ULL, Outcome::known_refused, Outcome::unknown,
     native::ThreadTokenShape::unknown},
    {"pseudo-token", 18446744073709551612ULL, Outcome::known_refused, Outcome::unknown,
     native::ThreadTokenShape::unknown},
}};
constexpr std::array<TokenSupplement, 3U> token_supplement{{
    {"aligned-original", "10000000100000000000000000000000010500000000000515000000010000000200000003000000e903",
     68719476736ULL, 44U, Outcome::known_ok},
    {"aligned-offset20", "1400000010000000000000000000000000000000010500000000000515000000010000000200000003000000e903",
     68719476736ULL, 48U, Outcome::known_ok},
    {"misaligned-base-offset17",
     "1000000010000000000000000000000000010500000000000515000000010000000200000003000000e903", 68719476735ULL, 45U,
     Outcome::known_refused},
}};
constexpr std::string_view sid_hex = "010500000000000515000000010000000200000003000000e903";
constexpr std::string_view token_user_hex =
    "10000000100000000000000000000000010500000000000515000000010000000200000003000000e903";
constexpr std::string_view token_stats_hex =
    "0001000000000000000200000000000000000000000000000100000000000000800000004000000005000000000000000003";
constexpr std::uint64_t token_base = 68719476736ULL;
constexpr std::uint64_t token_process_raw = 777ULL;
constexpr std::uint64_t token_thread_raw = 0ULL;
constexpr std::uint32_t token_length = 44U;
constexpr std::uint32_t token_stats_length = 56U;
constexpr std::uint32_t token_thread_error = 1008U;
constexpr std::int32_t token_process_bool = 1;
constexpr std::int32_t token_thread_bool = 0;

void request_equal(const native::RequestResult& actual, const RequestCase& r) {
    const auto& q = actual.request;
    require(actual.outcome == Outcome::known_ok && q.root_raw == r.parent && q.name() == r.name &&
                q.desired_access == r.desired && q.share == r.share && q.disposition == r.disposition &&
                q.options == r.options && q.object_attributes == r.attributes &&
                q.file_attributes == r.file_attributes && q.unicode_bytes == r.length &&
                q.unicode_maximum == r.max_length && q.allocation_null == r.allocation &&
                q.security_null == r.security && q.qos_null == r.qos && q.ea_null == r.ea &&
                q.ea_length == r.ea_length && q.object[q.object_size] == u'\0',
            r.role);
}
Outcome token_observe(const TokenData& t, const native::TokenIdentity& expected) {
    const auto thread = native::recognize_thread_token({t.thread_bool, t.thread_error}, t.thread_raw);
    if (thread == native::ThreadTokenShape::unknown)
        return Outcome::unknown;
    if (thread == native::ThreadTokenShape::held_refuse) {
        require(native::recognize_close({1, 6U}) == Outcome::known_ok, "fake known thread retire");
        return Outcome::known_refused;
    }
    const auto opened = native::recognize_process_token({t.process_bool, 0U}, t.process_raw);
    if (opened != Outcome::known_ok)
        return opened;
    const auto token = native::decode_token(t.user, t.base, t.returned, t.stats, t.stats_length);
    if (token.outcome != Outcome::known_ok)
        return token.outcome;
    return token.identity == expected ? Outcome::known_ok : Outcome::known_refused;
}
}  // namespace

int main() {
    const std::atomic_bool stop{false};
    const std::array<std::string_view, 2U> roster{"a", "docs/note.txt"};
    Plan plan;
    require(snap::make_plan({"Q:\\Input", "Q:\\Output", "final.flzip", "stage.tmp", roster}, plan, stop) ==
                snap::PlanStatus::ok,
            "fixture plan");
    require(plan.count() == 6U && plan.absolute_count() == 3U && plan.file_count() == 2U && plan.source() == 1U &&
                plan.destination() == 2U && plan.file(0U) == 3U && plan.file(1U) == 5U,
            "plan geometry");
    Plan shared;
    require(snap::make_plan({"Q:\\Both", "Q:\\Both", "final.flzip", "stage.tmp", roster}, shared, stop) ==
                snap::PlanStatus::ok,
            "shared fixture plan");

    native::DeviceMapping mapping{};
    for (std::size_t i = 0U; i < mapping_cases.size(); ++i) {
        const auto& c = mapping_cases[i];
        std::array<Byte, 128U> allocation{};
        seed(allocation, c.hex);
        const auto v = native::decode_device_mapping(allocation, c.count, c.drive);
        require(v.outcome == c.expected, c.name);
        if (i == 0U) {
            require(v.value.name() == u"\\Device\\HarddiskVolume42", "exact primary mapping");
            mapping = v.value;
        } else if (i == 1U) {
            require(v.value.name() == u"\\Device\\HarddiskVolume1234567890", "exact max mapping");
        }
    }
    for (const auto& r : requests) {
        if (r.role == "absence_final" || r.role == "absence_stage")
            request_equal(
                native::make_probe_request(
                    plan, r.role == "absence_final" ? native::Probe::final : native::Probe::staging, r.parent),
                r);
        else if (r.role == "shared_source_destination")
            request_equal(native::make_node_request(shared, r.index, r.parent, mapping), r);
        else
            request_equal(native::make_node_request(plan, r.index, r.parent, mapping), r);
    }
    for (const auto& c : open_cases)
        require(native::recognize_native_open(c.receipt) == c.expected &&
                    records::recognize_open(c.receipt) == c.expected,
                c.name);
    for (const auto& c : open_supplement)
        require(native::recognize_native_open(c.receipt) == c.expected, c.name);
    for (const auto& c : owner_supplement) {
        require(native::make_node_request(plan, 1U, c.raw, mapping).outcome == c.request, c.name);
        require(native::make_probe_request(plan, native::Probe::final, c.raw).outcome == c.request, c.name);
        require(native::recognize_process_token({1, 0U}, c.raw) == c.process, c.name);
        require(native::recognize_thread_token({1, 0U}, c.raw) == c.thread, c.name);
    }
    std::array<Byte, 28U> sid{};
    seed(sid, sid_hex);

    for (const auto& c : mark_cases) {
        const auto& b = bases[c.base];
        auto raw = b.materialize();
        for (std::size_t i = 0U; i < c.patch_count; ++i)
            raw.change(c.patches[i]);
        const auto i = static_cast<Index>(c.base);
        const auto node = plan.node(i);
        const auto names = native::make_names(plan, i, mapping);
        require(names.outcome == Outcome::known_ok && names.names.relative_name() == b.relative &&
                    names.names.normalized_name() == b.normalized,
                c.name);
        const native::MarkInput in{node.kind,
                                   node.access,
                                   names.names.relative_name(),
                                   names.names.normalized_name(),
                                   b.expected.parent,
                                   b.expected.identity.volume,
                                   sid,
                                   true};
        const auto result = native::decode_mark(in, raw.wire());
        require(result.outcome == c.expected, c.name);
        if (c.expected == Outcome::known_ok)
            require(result.mark == b.expected, c.name);
        else
            require(result.mark == Mark{}, c.name);
    }
    // Closed pure API preconditions; the real parent/metadata join remains a
    // separate sticky-owner backend obligation and not a mark-only assertion.
    {
        const auto b = bases[2U].materialize();
        const auto names = native::make_names(plan, 2U, mapping);
        const auto parent = bases[2U].expected.parent;
        const auto volume = bases[2U].expected.identity.volume;
        const native::MarkInput in{Kind::directory,
                                   Access::destination_directory,
                                   names.names.relative_name(),
                                   names.names.normalized_name(),
                                   parent,
                                   volume,
                                   sid,
                                   true};
        auto wrong = in;
        wrong.access = static_cast<Access>(99);
        require(native::decode_mark(wrong, b.wire()).outcome == Outcome::known_refused, "unknown access");
        wrong = in;
        wrong.source_hold = false;
        require(native::decode_mark(wrong, b.wire()).outcome == Outcome::known_refused, "no source hold");
        wrong = in;
        wrong.parent = {};
        require(native::decode_mark(wrong, b.wire()).outcome == Outcome::known_refused, "no parent");
        wrong = in;
        wrong.current_sid = {};
        require(native::decode_mark(wrong, b.wire()).outcome == Outcome::known_refused, "no SID");
    }

    TokenData original{};
    seed(original.user, token_user_hex);
    seed(original.stats, token_stats_hex);
    original.base = token_base;
    original.returned = token_length;
    original.stats_length = token_stats_length;
    original.thread_bool = token_thread_bool;
    original.thread_error = token_thread_error;
    original.thread_raw = token_thread_raw;
    original.process_bool = token_process_bool;
    original.process_raw = token_process_raw;
    const auto token =
        native::decode_token(original.user, original.base, original.returned, original.stats, original.stats_length);
    require(token.outcome == Outcome::known_ok && token.identity.token == 0x100U &&
                token.identity.authentication == 0x200U && token.identity.modified == 0x300U &&
                token.identity.sid.view().size() == sid.size() &&
                std::equal(sid.begin(), sid.end(), token.identity.sid.view().begin()),
            "baseline token");
    for (const auto& c : token_cases) {
        auto t = original;
        for (std::size_t i = 0U; i < c.patch_count; ++i)
            t.change(c.patches[i]);
        require(token_observe(t, token.identity) == c.expected, c.name);
    }
    for (const auto& c : token_supplement) {
        auto t = original;
        seed(t.user, c.hex);
        t.base = c.base;
        t.returned = c.length;
        const auto v = native::decode_token(t.user, t.base, t.returned, t.stats, t.stats_length);
        require(v.outcome == c.expected, c.name);
        if (c.expected == Outcome::known_ok)
            require(v.identity == token.identity, c.name);
    }

    for (const auto& c : queries)
        require(native::recognize_query(c.value, c.kind) == c.expected, c.name);
    require(native::recognize_close({1, 0U}) == Outcome::known_ok, "close exact");
    require(native::recognize_close({0, 6U}) == Outcome::unknown, "close false");
    require(native::recognize_close({2, 0U}) == Outcome::unknown, "close noncanonical");
    for (const auto& c : reads) {
        const auto pre = native::admit_read(c.value.expected_cursor, c.value.actual_before, c.value.request);
        require(pre == (c.refused_before ? Outcome::known_refused : Outcome::known_ok), c.name);
        const auto result = native::recognize_read(c.value);
        require(result.outcome == c.expected && result.count == (c.expected == Outcome::known_ok ? c.value.count : 0U),
                c.name);
    }

    native::StreamHash hash;
    std::array<Byte, snap::scratch_bytes> scratch{};
    for (const auto& c : hash_cases) {
        Digest expected{};
        seed(expected, c.digest);
        for (const auto chunk : std::array<std::size_t, 4U>{1U, 7U, 64U, 4096U}) {
            require(hash.begin(c.extent), "hash begin");
            std::size_t offset = 0U;
            while (offset < c.extent) {
                const auto n = std::min(chunk, c.extent - offset);
                for (std::size_t i = 0U; i < n; ++i)
                    scratch[i] =
                        static_cast<Byte>(c.extent == 3U ? 0x61U + offset + i : ((offset + i) * 73U + 19U) % 256U);
                require(hash.update(View(scratch).first(n)), "hash update");
                offset += n;
            }
            const auto v = hash.finish(true);
            require(v.outcome == Outcome::known_ok && v.digest == expected && hash.extent() == c.extent &&
                        hash.blocks() == c.blocks && hash.life() == native::HashLife::finished,
                    "hash finish exact");
            require(hash.retire() && hash.life() == native::HashLife::retired, "hash retire exact");
        }
    }
    require(!hash.begin(snap::raw::max_member + 1U) && hash.life() == native::HashLife::retired, "hash cap");
    require(hash.begin(1U) && !hash.begin(1U), "hash active");
    require(!hash.update({}) && hash.finish(true).outcome == Outcome::known_refused, "short no finish");
    const auto self = std::as_bytes(std::span<const native::StreamHash>(&hash, 1U));
    require(!hash.update(self.first(1U)), "hash representation overlap");
    require(!hash.update(View(scratch).first(2U)) && hash.extent() == 0U, "hash overextent");
    require(hash.update(View(scratch).first(1U)) && !hash.update(View(scratch).first(1U)), "hash exact extent");
    require(hash.finish(false).outcome == Outcome::known_refused && hash.finish(true).outcome == Outcome::known_ok,
            "hash explicit EOF");
    require(hash.finish(true).outcome == Outcome::known_refused && hash.retire() && !hash.retire(), "one retire");

    std::printf(
        "ZIP_USER_ROOT_NATIVE_ADAPTER_RECORDS_R0 mapping=%zu requests=%zu open=%zu mark=%zu token=%zu query=%zu "
        "read=%zu hash=%zu/%u supplement=%zu/%zu/%zu checks=%zu native=NOT_RUN user=NOT_READ output=NOT_RUN\n",
        mapping_cases.size(), requests.size(), open_cases.size(), mark_cases.size(), token_cases.size(), queries.size(),
        reads.size(), hash_cases.size(), 4U, open_supplement.size(), owner_supplement.size(), token_supplement.size(),
        checks);
    return 0;
}

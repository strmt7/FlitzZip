#include "flzip_clean_cli.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace cli = flitzzip::clean_cli;
namespace raw = flitzzip::clean_raw_v1_multi;
namespace snap = flitzzip::clean_user_root_snapshot;
namespace {
using cli::Command;
using cli::Entitlement;
using cli::ParseStatus;
using cli::Publication;
using cli::Reason;
using cli::TransactionReceipt;
using cli::TransactionTerminal;
using raw::Byte;
using raw::Output;
using raw::View;
using snap::Outcome;
using snap::Token;
std::size_t checks{};
std::string_view current_case{};
void require(bool v, std::string_view why) noexcept {
    ++checks;
    if (v)
        return;
    std::fprintf(stderr, "clean CLI fixture %.*s: %.*s\n", static_cast<int>(current_case.size()), current_case.data(),
                 static_cast<int>(why.size()), why.data());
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
std::vector<Byte> hex(std::string_view text) {
    require(text.size() % 2U == 0U, "wire hex length");
    std::vector<Byte> v(text.size() / 2U);
    for (std::size_t i = 0U; i < v.size(); ++i)
        v[i] = static_cast<Byte>(digit(text[i * 2U]) * 16U + digit(text[i * 2U + 1U]));
    return v;
}
bool same_ascii(std::string_view a, std::u16string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i)
        if (static_cast<unsigned char>(a[i]) != static_cast<unsigned>(b[i]))
            return false;
    return true;
}
constexpr TransactionReceipt committed{TransactionTerminal::committed, Publication::published, true, false};
constexpr TransactionReceipt aborted{TransactionTerminal::known_abort, Publication::not_published, true, false};
constexpr TransactionReceipt integrity{TransactionTerminal::integrity_refused, Publication::not_published, true, true};
constexpr TransactionReceipt unknown{TransactionTerminal::owner_unknown, Publication::not_published, false, false};
constexpr TransactionReceipt publication_unknown{TransactionTerminal::publication_unknown, Publication::unassessed,
                                                 false, false};
constexpr TransactionReceipt published_unknown{TransactionTerminal::published_close_unknown, Publication::published,
                                               false, false};
enum class Fault { none, archive_unknown, cap, close_unknown, second_read_change };
struct ArgCase {
    std::string_view name;
    std::span<const std::u16string_view> arguments;
    ParseStatus parse{};
    Entitlement entitlement{};
    unsigned code{};
    Reason reason{};
};
struct MaxRow {
    std::string_view name;
    std::uint32_t crc;
};
struct WireCase {
    std::string_view name, wire;
    std::size_t extent, members, logical;
};
struct Mutation {
    std::string_view name;
    std::size_t base, offset;
    std::string_view before, after;
    bool append{};
    Reason list, verify, extract;
};
struct Lifecycle {
    std::string_view name;
    Command command{};
    Entitlement entitlement{};
    TransactionReceipt tx{};
    Fault fault{};
    std::size_t wire{};
    bool corrupt{};
    unsigned code{};
    Reason reason{};
    Publication publication{};
    std::size_t entitlement_calls{}, create_calls{}, archive_open{}, archive_close{}, extract_calls{};
};

constexpr std::array<std::u16string_view, 1U> arg_0{{
    u"--help",
}};
constexpr std::array<std::u16string_view, 5U> arg_1{{
    u"list",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_2{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 10U> arg_3{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"Q:\\Output",
    u"--destination-leaf",
    u"new-tree",
    u"--all",
}};
constexpr std::array<std::u16string_view, 9U> arg_4{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 9U> arg_5{{
    u"create",
    u"--source-root",
    u"Q:\\Both",
    u"--destination-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 11U> arg_6{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"docs/note.txt",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 9U> arg_7{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 9U> arg_8{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 5U> arg_9{{
    u"list",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 10U> arg_10{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"Q:\\Output",
    u"--destination-leaf",
    u"new-tree",
    u"--all",
}};
constexpr std::array<std::u16string_view, 0U> arg_11{{}};
constexpr std::array<std::u16string_view, 2U> arg_12{{
    u"--help",
    u"list",
}};
constexpr std::array<std::u16string_view, 5U> arg_13{{
    u"Verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_14{{
    u"open",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 6U> arg_15{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--all",
}};
constexpr std::array<std::u16string_view, 5U> arg_16{{
    u"verify",
    u"--archive-leaf",
    u"existing.flzip",
    u"--archive-root",
    u"Q:\\Vault",
}};
constexpr std::array<std::u16string_view, 5U> arg_17{{
    u"verify",
    u"--Archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 3U> arg_18{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
}};
constexpr std::array<std::u16string_view, 7U> arg_19{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--archive-leaf",
    u"other.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_20{{
    u"verify",
    u"--archive-root",
    u"\\\\server\\share",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_21{{
    u"verify",
    u"--archive-root",
    u"\\\\?\\Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_22{{
    u"verify",
    u"--archive-root",
    u"q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_23{{
    u"verify",
    u"--archive-root",
    u"Q:\\CON .txt",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_24{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault\\..\\In",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_25{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vau\u03b1lt",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_26{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"sub/a.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_27{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"a:alt",
}};
constexpr std::array<std::u16string_view, 5U> arg_28{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"NUL.flzip",
}};
constexpr std::array<std::u16string_view, 5U> arg_29{{
    u"verify",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"a ",
}};
constexpr std::array<std::u16string_view, 5U> arg_30{{
    u"verify",
    u"--archive-root",
    u"Q:\\Program Files (x86)\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
}};
constexpr std::array<std::u16string_view, 9U> arg_31{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"Q:\\Output",
    u"--destination-leaf",
    u"new-tree",
}};
constexpr std::array<std::u16string_view, 10U> arg_32{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"Q:\\Output",
    u"--destination-leaf",
    u"CON",
    u"--all",
}};
constexpr std::array<std::u16string_view, 10U> arg_33{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"q:\\Vault",
    u"--destination-leaf",
    u"existing.flzip",
    u"--all",
}};
constexpr std::array<std::u16string_view, 7U> arg_34{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
}};
constexpr std::array<std::u16string_view, 9U> arg_35{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"CON.txt",
}};
constexpr std::array<std::u16string_view, 9U> arg_36{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"*.txt",
}};
constexpr std::array<std::u16string_view, 9U> arg_37{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a&b",
}};
constexpr std::array<std::u16string_view, 9U> arg_38{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"@list.txt",
}};
constexpr std::array<std::u16string_view, 9U> arg_39{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"docs/../a",
}};
constexpr std::array<std::u16string_view, 9U> arg_40{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"docs\\a",
}};
constexpr std::array<std::u16string_view, 11U> arg_41{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
    u"--member",
    u"A",
}};
constexpr std::array<std::u16string_view, 11U> arg_42{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 11U> arg_43{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"docs",
    u"--member",
    u"docs/a",
}};
constexpr std::array<std::u16string_view, 9U> arg_44{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Input\\Nested",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 9U> arg_45{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"R:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 11U> arg_46{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--stage-leaf",
    u"mine.tmp",
    u"--member",
    u"a",
}};
constexpr std::array<std::u16string_view, 9U> arg_47{{
    u"create",
    u"--source-root",
    u"Q:\\Both",
    u"--destination-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"new.flzip",
}};
constexpr std::array<std::u16string_view, 135U> arg_48{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"x00aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x01aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x02aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x03aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x04aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x05aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x06aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x07aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x08aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x09aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x10aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x11aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x12aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x13aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x14aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x15aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x16aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x17aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x18aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x19aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x20aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x21aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x22aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x23aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x24aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x25aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x26aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x27aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x28aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x29aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x30aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x31aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x32aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x33aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x34aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x35aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x36aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x37aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x38aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x39aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x40aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x41aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x42aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x43aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x44aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x45aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x46aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x47aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x48aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x49aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x50aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x51aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x52aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x53aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x54aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x55aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x56aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x57aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x58aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x59aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x60aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x61aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x62aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x63aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
}};
constexpr std::array<std::u16string_view, 137U> arg_49{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"x00aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x01aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x02aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x03aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x04aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x05aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x06aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x07aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x08aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x09aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x10aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x11aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x12aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x13aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x14aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x15aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x16aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x17aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x18aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x19aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x20aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x21aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x22aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x23aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x24aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x25aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x26aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x27aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x28aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x29aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x30aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x31aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x32aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x33aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x34aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x35aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x36aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x37aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x38aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x39aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x40aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x41aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x42aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x43aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x44aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x45aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x46aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x47aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x48aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x49aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x50aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x51aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x52aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x53aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x54aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x55aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x56aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x57aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x58aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x59aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x60aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x61aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x62aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"x63aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddd",
    u"--member",
    u"extra",
}};
constexpr std::array<std::u16string_view, 9U> arg_50{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"x00aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
    u"bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
    u"dddddddddddddddddddddddddddddddddddddddde",
}};
constexpr std::array<std::u16string_view, 11U> arg_51{{
    u"create",
    u"--source-root",
    u"Q:\\Input",
    u"--destination-root",
    u"Q:\\Output",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"Docs/a",
    u"--member",
    u"docs/b",
}};
constexpr std::array<std::u16string_view, 9U> arg_52{{
    u"create",
    u"--source-root",
    u"Q:\\Both",
    u"--destination-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"new.flzip/a",
}};
constexpr std::array<std::u16string_view, 9U> arg_53{{
    u"create",
    u"--source-root",
    u"Q:\\Both",
    u"--destination-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"new.flzip",
    u"--member",
    u"NEW.FLZIP/a",
}};
constexpr std::array<std::u16string_view, 10U> arg_54{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"Q:\\Vault",
    u"--destination-leaf",
    u"existing.flzip",
    u"--all",
}};
constexpr std::array<std::u16string_view, 10U> arg_55{{
    u"extract",
    u"--archive-root",
    u"Q:\\Vault",
    u"--archive-leaf",
    u"existing.flzip",
    u"--destination-root",
    u"Q:\\Vault",
    u"--destination-leaf",
    u"EXISTING.FLZIP",
    u"--all",
}};
constexpr std::array<std::u16string_view, 135U> arg_56{{
    u"create",
    u"--source-root",
    u"Q:\\Both",
    u"--destination-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"flitz-lexical-64",
    u"--member",
    u"flitz-lexical-00/a",
    u"--member",
    u"FLITZ-LEXICAL-01/a",
    u"--member",
    u"flitz-lexical-02/a",
    u"--member",
    u"FLITZ-LEXICAL-03/a",
    u"--member",
    u"flitz-lexical-04/a",
    u"--member",
    u"FLITZ-LEXICAL-05/a",
    u"--member",
    u"flitz-lexical-06/a",
    u"--member",
    u"FLITZ-LEXICAL-07/a",
    u"--member",
    u"flitz-lexical-08/a",
    u"--member",
    u"FLITZ-LEXICAL-09/a",
    u"--member",
    u"flitz-lexical-10/a",
    u"--member",
    u"FLITZ-LEXICAL-11/a",
    u"--member",
    u"flitz-lexical-12/a",
    u"--member",
    u"FLITZ-LEXICAL-13/a",
    u"--member",
    u"flitz-lexical-14/a",
    u"--member",
    u"FLITZ-LEXICAL-15/a",
    u"--member",
    u"flitz-lexical-16/a",
    u"--member",
    u"FLITZ-LEXICAL-17/a",
    u"--member",
    u"flitz-lexical-18/a",
    u"--member",
    u"FLITZ-LEXICAL-19/a",
    u"--member",
    u"flitz-lexical-20/a",
    u"--member",
    u"FLITZ-LEXICAL-21/a",
    u"--member",
    u"flitz-lexical-22/a",
    u"--member",
    u"FLITZ-LEXICAL-23/a",
    u"--member",
    u"flitz-lexical-24/a",
    u"--member",
    u"FLITZ-LEXICAL-25/a",
    u"--member",
    u"flitz-lexical-26/a",
    u"--member",
    u"FLITZ-LEXICAL-27/a",
    u"--member",
    u"flitz-lexical-28/a",
    u"--member",
    u"FLITZ-LEXICAL-29/a",
    u"--member",
    u"flitz-lexical-30/a",
    u"--member",
    u"FLITZ-LEXICAL-31/a",
    u"--member",
    u"flitz-lexical-32/a",
    u"--member",
    u"FLITZ-LEXICAL-33/a",
    u"--member",
    u"flitz-lexical-34/a",
    u"--member",
    u"FLITZ-LEXICAL-35/a",
    u"--member",
    u"flitz-lexical-36/a",
    u"--member",
    u"FLITZ-LEXICAL-37/a",
    u"--member",
    u"flitz-lexical-38/a",
    u"--member",
    u"FLITZ-LEXICAL-39/a",
    u"--member",
    u"flitz-lexical-40/a",
    u"--member",
    u"FLITZ-LEXICAL-41/a",
    u"--member",
    u"flitz-lexical-42/a",
    u"--member",
    u"FLITZ-LEXICAL-43/a",
    u"--member",
    u"flitz-lexical-44/a",
    u"--member",
    u"FLITZ-LEXICAL-45/a",
    u"--member",
    u"flitz-lexical-46/a",
    u"--member",
    u"FLITZ-LEXICAL-47/a",
    u"--member",
    u"flitz-lexical-48/a",
    u"--member",
    u"FLITZ-LEXICAL-49/a",
    u"--member",
    u"flitz-lexical-50/a",
    u"--member",
    u"FLITZ-LEXICAL-51/a",
    u"--member",
    u"flitz-lexical-52/a",
    u"--member",
    u"FLITZ-LEXICAL-53/a",
    u"--member",
    u"flitz-lexical-54/a",
    u"--member",
    u"FLITZ-LEXICAL-55/a",
    u"--member",
    u"flitz-lexical-56/a",
    u"--member",
    u"FLITZ-LEXICAL-57/a",
    u"--member",
    u"flitz-lexical-58/a",
    u"--member",
    u"FLITZ-LEXICAL-59/a",
    u"--member",
    u"flitz-lexical-60/a",
    u"--member",
    u"FLITZ-LEXICAL-61/a",
    u"--member",
    u"flitz-lexical-62/a",
    u"--member",
    u"FLITZ-LEXICAL-63/a",
}};
constexpr std::array<std::u16string_view, 5U> arg_57{{
    u"list",
    u"--archive-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"FLITZ-LEXICAL-00",
}};
constexpr std::array<std::u16string_view, 5U> arg_58{{
    u"verify",
    u"--archive-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"flitz-lexical-00",
}};
constexpr std::array<std::u16string_view, 10U> arg_59{{
    u"extract",
    u"--archive-root",
    u"Q:\\Both",
    u"--archive-leaf",
    u"FLITZ-LEXICAL-00",
    u"--destination-root",
    u"Q:\\Both",
    u"--destination-leaf",
    u"flitz-lexical-01",
    u"--all",
}};
constexpr std::array<ArgCase, 60U> arguments{{
    {"help", arg_0, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::help},
    {"list", arg_1, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::metadata_only},
    {"verify", arg_2, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::verified},
    {"extract-all", arg_3, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::committed},
    {"create-one", arg_4, ParseStatus::ok, Entitlement::admitted, 0U, Reason::committed},
    {"create-same-root", arg_5, ParseStatus::ok, Entitlement::admitted, 0U, Reason::committed},
    {"create-two-unsorted", arg_6, ParseStatus::ok, Entitlement::admitted, 0U, Reason::committed},
    {"create-inactive-license", arg_7, ParseStatus::ok, Entitlement::refused, 7U, Reason::entitlement_unavailable},
    {"create-unknown-license", arg_8, ParseStatus::ok, Entitlement::unavailable, 7U, Reason::entitlement_unavailable},
    {"list-expired-does-not-query", arg_9, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::metadata_only},
    {"extract-offline-does-not-query", arg_10, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::committed},
    {"missing-command", arg_11, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"help-extra", arg_12, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"command-case", arg_13, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"unknown-command", arg_14, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"verify-extra", arg_15, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"wrong-option-order", arg_16, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"option-case", arg_17, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"missing-option", arg_18, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"duplicate-option", arg_19, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"invalid-unc", arg_20, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"device-prefix", arg_21, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"lower-drive", arg_22, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"reserved-absolute", arg_23, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"absolute-parent-dotdot", arg_24, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"absolute-unicode", arg_25, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"archive-leaf-slash", arg_26, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"archive-leaf-ADS", arg_27, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"archive-leaf-reserved", arg_28, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"archive-leaf-whitespace", arg_29, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"archive-root-space-valid", arg_30, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::verified},
    {"extract-no-all", arg_31, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"extract-final-leaf-reserved", arg_32, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"extract-final-root-archive-alias", arg_33, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-no-members", arg_34, ParseStatus::count, Entitlement::unavailable, 2U, Reason::count},
    {"create-relative-leaf-reserved", arg_35, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-member-wildcard", arg_36, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-member-command-meta", arg_37, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-member-at-response", arg_38, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-member-parent", arg_39, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-member-backslash", arg_40, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-case-alias", arg_41, ParseStatus::path_alias, Entitlement::unavailable, 2U, Reason::path_alias},
    {"create-duplicate", arg_42, ParseStatus::path_alias, Entitlement::unavailable, 2U, Reason::path_alias},
    {"create-file-dir-alias", arg_43, ParseStatus::path_alias, Entitlement::unavailable, 2U, Reason::path_alias},
    {"create-src-dest-nested", arg_44, ParseStatus::root_alias, Entitlement::unavailable, 2U, Reason::root_alias},
    {"create-two-volumes", arg_45, ParseStatus::root_alias, Entitlement::unavailable, 2U, Reason::root_alias},
    {"create-stage-option-forbidden", arg_46, ParseStatus::usage, Entitlement::unavailable, 2U, Reason::usage},
    {"create-destination-member-conflict", arg_47, ParseStatus::path_alias, Entitlement::unavailable, 2U,
     Reason::path_alias},
    {"create-exact-max-roster", arg_48, ParseStatus::ok, Entitlement::admitted, 0U, Reason::committed},
    {"create-max-roster-plus1", arg_49, ParseStatus::count, Entitlement::unavailable, 2U, Reason::count},
    {"create-member-path-plus1", arg_50, ParseStatus::path, Entitlement::unavailable, 2U, Reason::path},
    {"create-shared-ancestor-case-alias", arg_51, ParseStatus::path_alias, Entitlement::unavailable, 2U,
     Reason::path_alias},
    {"create-output-first-component-descendant", arg_52, ParseStatus::path_alias, Entitlement::unavailable, 2U,
     Reason::path_alias},
    {"create-output-first-component-folded-descendant", arg_53, ParseStatus::path_alias, Entitlement::unavailable, 2U,
     Reason::path_alias},
    {"extract-output-exact-input-leaf", arg_54, ParseStatus::path_alias, Entitlement::unavailable, 2U,
     Reason::path_alias},
    {"extract-output-folded-input-leaf", arg_55, ParseStatus::path_alias, Entitlement::unavailable, 2U,
     Reason::path_alias},
    {"max-collision-create", arg_56, ParseStatus::ok, Entitlement::refused, 7U, Reason::entitlement_unavailable},
    {"list-placeholder-input", arg_57, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::metadata_only},
    {"verify-placeholder-input", arg_58, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::verified},
    {"extract-placeholder-input-final", arg_59, ParseStatus::ok, Entitlement::unavailable, 0U, Reason::committed},
}};
constexpr std::array<MaxRow, 64U> max_rows{{
    {"x00aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3093561182U},
    {"x01aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1943956215U},
    {"x02aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     811285331U},
    {"x03aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1483368962U},
    {"x04aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1228708596U},
    {"x05aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     593017287U},
    {"x06aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3819991863U},
    {"x07aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     4012353859U},
    {"x08aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1139893080U},
    {"x09aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3966916564U},
    {"x10aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3126260805U},
    {"x11aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3643899453U},
    {"x12aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2045434631U},
    {"x13aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1964379294U},
    {"x14aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     696454184U},
    {"x15aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2755623933U},
    {"x16aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2978092105U},
    {"x17aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3782887180U},
    {"x18aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1994981576U},
    {"x19aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3893447393U},
    {"x20aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1477052371U},
    {"x21aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     210102640U},
    {"x22aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1558809915U},
    {"x23aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     852152693U},
    {"x24aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     4106929119U},
    {"x25aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3443655839U},
    {"x26aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2032524328U},
    {"x27aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2883909849U},
    {"x28aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1693252733U},
    {"x29aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3445452765U},
    {"x30aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3140325996U},
    {"x31aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3383884148U},
    {"x32aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3840600294U},
    {"x33aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     4166911675U},
    {"x34aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3334003814U},
    {"x35aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3766249227U},
    {"x36aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2677993917U},
    {"x37aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     475166818U},
    {"x38aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3255643973U},
    {"x39aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2073093446U},
    {"x40aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2032946543U},
    {"x41aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     354409009U},
    {"x42aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1315593335U},
    {"x43aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2367579542U},
    {"x44aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2874651122U},
    {"x45aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2341214607U},
    {"x46aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     335600801U},
    {"x47aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     173017845U},
    {"x48aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     1457688505U},
    {"x49aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     255049538U},
    {"x50aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2953689017U},
    {"x51aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     246195280U},
    {"x52aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2087903884U},
    {"x53aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     299574882U},
    {"x54aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3632386957U},
    {"x55aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     4207099221U},
    {"x56aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2556876901U},
    {"x57aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2311614287U},
    {"x58aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3194038570U},
    {"x59aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3112078484U},
    {"x60aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     135710505U},
    {"x61aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3150938513U},
    {"x62aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     3690292450U},
    {"x63aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbb/ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc/dddddddd"
     "dddddddddddddddddddddddddddddddddddddddd",
     2701672635U},
}};
constexpr std::array<WireCase, 4U> wires{{
    {"empty-one",
     "53555a5001000000010000000100610000000000000000000000000000000000000000000000000000000000000000005355"
     "5a460100000000000000000000003000000000000000",
     72U, 1U, 0U},
    {"one-three",
     "41424353555a50010000000100000001006100030000000000000000000000000000000300000000000000480383a3010000"
     "0000000300000000000000000000000300000053555a460100000003000000000000004200000000000000",
     93U, 1U, 3U},
    {"mixed",
     "68656c6c6f112253555a50010000000300000001006100000000000000000000000000000000000000000000000000000000"
     "00000000000d00646f63732f6e6f74652e7478740005000000000000000000000000000000050000000000000086a6103601"
     "00000000000500000000000000000000000500000001007a000200000000000000050000000000000002000000000000000b"
     "7060c70100000000000200000000000000000000000200000053555a46010000000700000000000000a800000000000000",
     199U, 3U, 7U},
    {"maximum-64-240-1MiB", "", 1067364U, 64U, 1048576U},
}};
constexpr std::array<Mutation, 7U> mutations{{
    {"one-payload-corrupt", 1U, 0U, "41", "58", false, Reason::metadata_only, Reason::integrity, Reason::integrity},
    {"empty-crc-nonzero", 0U, 40U, "00000000", "01000000", false, Reason::metadata_only, Reason::integrity,
     Reason::integrity},
    {"nonraw-block-tag-not-admitted", 1U, 51U, "00", "02", false, Reason::wire_refused, Reason::wire_refused,
     Reason::wire_refused},
    {"footer-version-not1", 1U, 73U, "01000000", "02000000", false, Reason::unsupported_version,
     Reason::unsupported_version, Reason::unsupported_version},
    {"footer-bad-magic", 1U, 69U, "53", "58", false, Reason::wire_refused, Reason::wire_refused, Reason::wire_refused},
    {"trailing-byte", 1U, 0U, "", "00", true, Reason::wire_refused, Reason::wire_refused, Reason::wire_refused},
    {"complete-over-cap", 3U, 0U, "", "00", true, Reason::resource_refused, Reason::resource_refused,
     Reason::resource_refused},
}};
constexpr std::array<Lifecycle, 18U> lifecycles{{
    {"help", Command::help, Entitlement::unavailable, committed, Fault::none, 1U, false, 0U, Reason::help,
     Publication::not_published, 0U, 0U, 0U, 0U, 0U},
    {"unknown-grammar", Command::none, Entitlement::unavailable, committed, Fault::none, 1U, false, 2U, Reason::usage,
     Publication::not_published, 0U, 0U, 0U, 0U, 0U},
    {"create-entitlement-denied", Command::create, Entitlement::refused, committed, Fault::none, 1U, false, 7U,
     Reason::entitlement_unavailable, Publication::not_published, 1U, 0U, 0U, 0U, 0U},
    {"create-entitlement-unknown", Command::create, Entitlement::unavailable, committed, Fault::none, 1U, false, 7U,
     Reason::entitlement_unavailable, Publication::not_published, 1U, 0U, 0U, 0U, 0U},
    {"free-list", Command::list, Entitlement::unavailable, committed, Fault::none, 1U, false, 0U, Reason::metadata_only,
     Publication::not_published, 0U, 0U, 1U, 1U, 0U},
    {"free-verify", Command::verify, Entitlement::unavailable, committed, Fault::none, 1U, false, 0U, Reason::verified,
     Publication::not_published, 0U, 0U, 1U, 1U, 0U},
    {"free-corrupt-verify", Command::verify, Entitlement::unavailable, committed, Fault::none, 1U, true, 4U,
     Reason::integrity, Publication::not_published, 0U, 0U, 1U, 1U, 0U},
    {"free-extract-corrupt", Command::extract, Entitlement::unavailable, committed, Fault::none, 1U, true, 4U,
     Reason::integrity, Publication::not_published, 0U, 0U, 1U, 1U, 0U},
    {"free-extract", Command::extract, Entitlement::unavailable, committed, Fault::none, 1U, false, 0U,
     Reason::committed, Publication::published, 0U, 0U, 1U, 1U, 1U},
    {"free-extract-published-input-close-unknown", Command::extract, Entitlement::unavailable, committed,
     Fault::close_unknown, 1U, false, 79U, Reason::published_close_unknown, Publication::published, 0U, 0U, 1U, 1U, 1U},
    {"create-borrow-positive", Command::create, Entitlement::admitted, committed, Fault::none, 1U, false, 0U,
     Reason::committed, Publication::published, 1U, 1U, 0U, 0U, 0U},
    {"create-borrow-digest-mismatch", Command::create, Entitlement::admitted, integrity, Fault::none, 1U, false, 4U,
     Reason::integrity, Publication::not_published, 1U, 1U, 0U, 0U, 0U},
    {"create-borrow-owner-unknown", Command::create, Entitlement::admitted, unknown, Fault::none, 1U, false, 79U,
     Reason::unknown, Publication::not_published, 1U, 1U, 0U, 0U, 0U},
    {"create-stage-collision", Command::create, Entitlement::admitted, aborted, Fault::none, 1U, false, 5U,
     Reason::known_abort, Publication::not_published, 1U, 1U, 0U, 0U, 0U},
    {"create-output-publication-unknown", Command::create, Entitlement::admitted, publication_unknown, Fault::none, 1U,
     false, 79U, Reason::publication_unknown, Publication::unassessed, 1U, 1U, 0U, 0U, 0U},
    {"create-published-source-close-unknown", Command::create, Entitlement::admitted, published_unknown, Fault::none,
     1U, false, 79U, Reason::published_close_unknown, Publication::published, 1U, 1U, 0U, 0U, 0U},
    {"archive-owner-unknown", Command::verify, Entitlement::unavailable, committed, Fault::archive_unknown, 1U, false,
     79U, Reason::unknown, Publication::not_published, 0U, 0U, 1U, 0U, 0U},
    {"archive-allocation-cap", Command::verify, Entitlement::unavailable, committed, Fault::cap, 1U, false, 8U,
     Reason::resource_refused, Publication::not_published, 0U, 0U, 1U, 1U, 0U},
}};

std::vector<Byte> max_wire() {
    std::vector<Byte> v(raw::max_complete);
    for (std::size_t j = 0U; j < max_rows.size(); ++j)
        for (std::size_t i = 0U; i < 16384U; ++i)
            v[j * 16384U + i] = static_cast<Byte>((i * 73U + j * 19U) % 256U);
    std::size_t pos = raw::max_logical;
    const auto put = [&](std::uint64_t value, std::size_t width) {
        require(width <= 8U && pos <= v.size() && width <= v.size() - pos, "max oracle write");
        for (std::size_t i = 0U; i < width; ++i)
            v[pos++] = static_cast<Byte>((value >> (8U * i)) & 255U);
    };
    const auto text = [&](std::string_view s) {
        for (const auto c : s)
            put(static_cast<unsigned char>(c), 1U);
    };
    text("SUZP");
    put(1U, 4U);
    put(64U, 4U);
    for (std::size_t j = 0U; j < max_rows.size(); ++j) {
        const auto& row = max_rows[j];
        require(row.name.size() == 240U, "max path");
        put(row.name.size(), 2U);
        text(row.name);
        put(0U, 1U);
        put(16384U, 8U);
        put(j * 16384U, 8U);
        put(16384U, 8U);
        put(row.crc, 4U);
        put(1U, 4U);
        put(0U, 1U);
        put(0U, 1U);
        put(16384U, 4U);
        put(0U, 8U);
        put(16384U, 4U);
    }
    require(pos == raw::max_logical + raw::max_index, "max index exact");
    text("SUZF");
    put(1U, 4U);
    put(raw::max_logical, 8U);
    put(raw::max_index, 8U);
    require(pos == v.size(), "max whole exact");
    return v;
}
std::vector<Byte> wire(std::size_t i) {
    require(i < wires.size(), "wire index");
    auto v = wires[i].wire.empty() ? max_wire() : hex(wires[i].wire);
    require(v.size() == wires[i].extent, "complete wire extent");
    return v;
}
std::vector<Byte> mutation(const Mutation& m) {
    auto v = wire(m.base);
    const auto before = hex(m.before), after = hex(m.after);
    if (m.append) {
        require(before.empty(), "append no old bytes");
        v.insert(v.end(), after.begin(), after.end());
    } else {
        require(before.size() == after.size() && m.offset <= v.size() && before.size() <= v.size() - m.offset &&
                    std::equal(before.begin(), before.end(), v.begin() + static_cast<std::ptrdiff_t>(m.offset)),
                "frozen old mutation bytes");
        std::copy(after.begin(), after.end(), v.begin() + static_cast<std::ptrdiff_t>(m.offset));
    }
    return v;
}
class Fake final : public cli::Backend {
  public:
    Fake(const cli::CommandPlan& p, View bytes, Entitlement ent = Entitlement::admitted,
         TransactionReceipt tx = committed, Fault fail = Fault::none) noexcept
        : plan(p), input(bytes), license(ent), transaction(tx), fault(fail) {}
    const cli::CommandPlan& plan;
    View input;
    Entitlement license;
    TransactionReceipt transaction;
    Fault fault;
    std::size_t entitlement_calls{}, creates{}, opens{}, closes{}, extracts{}, checks_raw{}, seeks{}, reads{}, cursor{};
    std::size_t borrow_acquired{}, borrow_retired{}, borrow_active{}, borrow_peak{};
    bool held{};
    // Only the constructor's stable external plan/input are retained. The
    // actual callback spans/references stay inside a synchronous scope,
    // including a returned unknown owner/publication result.
    struct Borrow {
        Fake& fake;
        explicit Borrow(Fake& f) noexcept : fake(f) {
            require(fake.borrow_active == 0U, "no overlapping callback borrow");
            ++fake.borrow_acquired;
            ++fake.borrow_active;
            fake.borrow_peak = std::max(fake.borrow_peak, fake.borrow_active);
        }
        Borrow(const Borrow&) = delete;
        Borrow& operator=(const Borrow&) = delete;
        ~Borrow() {
            require(fake.borrow_active == 1U, "one synchronous callback borrow retirement");
            --fake.borrow_active;
            ++fake.borrow_retired;
        }
    };
    [[nodiscard]] std::size_t calls() const noexcept {
        return entitlement_calls + creates + opens + closes + extracts + checks_raw + seeks + reads;
    }
    [[nodiscard]] Entitlement entitlement() noexcept override {
        require(plan.command() == Command::create && entitlement_calls == 0U && calls() == 0U,
                "create-only entitlement first");
        ++entitlement_calls;
        return license;
    }
    [[nodiscard]] cli::ArchiveReceipt open_archive(std::string_view root, std::string_view leaf) noexcept override {
        const Borrow borrow(*this);
        require(plan.command() != Command::create && plan.command() != Command::create_basic &&
                    plan.command() != Command::help && calls() == 0U && root == plan.source_root() &&
                    leaf == plan.archive_leaf(),
                "exact free archive admission");
        ++opens;
        if (fault == Fault::archive_unknown)
            return {Outcome::unknown, 77U, 0U};
        held = true;
        return {Outcome::known_ok, 77U, fault == Fault::cap ? raw::max_complete + 1U : input.size()};
    }
    [[nodiscard]] Outcome archive_check(Token owner, std::uint64_t extent) noexcept override {
        require(held && owner == 77U && extent == input.size() && checks_raw < 4U, "same held archive mark");
        ++checks_raw;
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome archive_seek(Token owner, unsigned pass) noexcept override {
        require(held && owner == 77U && pass == seeks + 1U && pass <= 2U, "two same-held passes");
        ++seeks;
        cursor = 0U;
        return Outcome::known_ok;
    }
    [[nodiscard]] snap::Read archive_read(Token owner, unsigned pass, std::size_t offset,
                                          Output data) noexcept override {
        const Borrow borrow(*this);
        require(held && owner == 77U && pass == seeks && offset == cursor && offset <= input.size(),
                "same held cursor");
        const auto remaining = input.size() - offset;
        require(data.size() == (remaining == 0U ? 1U : std::min(snap::scratch_bytes, remaining)),
                "bounded exact archive read request");
        const auto count = std::min(data.size(), remaining);
        if (count > 0U)
            std::copy_n(input.begin() + static_cast<std::ptrdiff_t>(offset), count, data.begin());
        if (fault == Fault::second_read_change && pass == 2U && offset == 0U && count > 0U)
            data[0U] ^= Byte{1U};
        cursor += count;
        ++reads;
        return {Outcome::known_ok, count};
    }
    [[nodiscard]] Outcome archive_close(Token owner) noexcept override {
        require(held && owner == 77U && closes == 0U, "one archive owner close");
        ++closes;
        if (fault == Fault::close_unknown)
            return Outcome::unknown;
        held = false;
        return Outcome::known_ok;
    }
    [[nodiscard]] TransactionReceipt create(const cli::CommandPlan& p, const std::atomic_bool& stop) noexcept override {
        const Borrow borrow(*this);
        const bool advanced =
            p.command() == Command::create && entitlement_calls == 1U && license == Entitlement::admitted;
        const bool basic = p.command() == Command::create_basic && entitlement_calls == 0U;
        require(&p == &plan && (advanced || basic) && p.member_count() > 0U && opens == 0U && creates == 0U &&
                    !stop.load(std::memory_order_relaxed),
                "admitted advanced or ungated basic creation transaction");
        ++creates;
        return transaction;
    }
    [[nodiscard]] TransactionReceipt extract(const cli::CommandPlan& p, View verified, const raw::Manifest& manifest,
                                             const std::atomic_bool& stop) noexcept override {
        const Borrow borrow(*this);
        require(&p == &plan && p.command() == Command::extract && entitlement_calls == 0U && held && checks_raw == 4U &&
                    seeks == 2U && extracts == 0U && !stop.load() && verified.size() == input.size() &&
                    std::equal(verified.begin(), verified.end(), input.begin()),
                "verify before exact destination transaction");
        const auto metadata = raw::inspect_metadata(input);
        require(metadata.status == raw::Status::ok && raw::verify_all(verified) == raw::Status::ok &&
                    manifest.count == metadata.manifest.count && manifest.logical == metadata.manifest.logical &&
                    manifest.index_bytes == metadata.manifest.index_bytes,
                "exact full verified manifest");
        for (std::size_t i = 0U; i < manifest.count; ++i) {
            const auto& r = manifest.entries[i];
            const auto& m = metadata.manifest.entries[i];
            require(r.name() == m.name() && r.size == m.size && r.offset == m.offset && r.crc == m.crc,
                    "exact roster row");
        }
        ++extracts;
        return transaction;
    }
};
constexpr std::array<std::u16string_view, 5U> list_args{u"list", u"--archive-root", u"Q:\\Vault", u"--archive-leaf",
                                                        u"existing.flzip"};
constexpr std::array<std::u16string_view, 5U> verify_args{u"verify", u"--archive-root", u"Q:\\Vault", u"--archive-leaf",
                                                          u"existing.flzip"};
constexpr std::array<std::u16string_view, 10U> extract_args{
    u"extract",    u"--archive-root",     u"Q:\\Vault", u"--archive-leaf", u"existing.flzip", u"--destination-root",
    u"Q:\\Output", u"--destination-leaf", u"new-tree",  u"--all"};
constexpr std::array<std::u16string_view, 9U> create_args{
    u"create",    u"--source-root", u"Q:\\Input", u"--destination-root", u"Q:\\Output", u"--archive-leaf",
    u"new.flzip", u"--member",      u"a"};
constexpr std::array<std::u16string_view, 1U> help_args{u"--help"};
std::span<const std::u16string_view> for_command(Command c) {
    switch (c) {
    case Command::help:
        return help_args;
    case Command::list:
        return list_args;
    case Command::verify:
        return verify_args;
    case Command::extract:
        return extract_args;
    case Command::create:
        return create_args;
    default:
        return {};
    }
}
cli::Result run(const cli::CommandPlan& plan, Fake& fake, cli::State& state, const std::atomic_bool& stop) {
    const auto r = cli::dispatch(plan, fake, std::as_bytes(std::span<const Fake>(&fake, 1U)), state, stop);
    const auto frozen = fake.calls();
    const auto repeat = cli::dispatch(plan, fake, std::as_bytes(std::span<const Fake>(&fake, 1U)), state, stop);
    require(repeat.code == r.code && repeat.reason == r.reason && repeat.publication == r.publication &&
                repeat.members == r.members && repeat.logical == r.logical && fake.calls() == frozen,
            "single-use no successor");
    require(fake.borrow_active == 0U && fake.borrow_peak <= 1U && fake.borrow_acquired == fake.borrow_retired &&
                fake.borrow_acquired == fake.opens + fake.reads + fake.extracts + fake.creates,
            "synchronous callback borrows all retired including unknown");
    return r;
}
void grammar() {
    const auto ordinary = wire(1U);
    for (const auto& c : arguments) {
        current_case = c.name;
        std::atomic_bool stop{false};
        cli::CommandPlan plan;
        const auto admitted = cli::parse(c.arguments, plan, stop);
        require(admitted == c.parse, "frozen grammar result");
        Fake fake(plan, ordinary, c.entitlement);
        require(fake.calls() == 0U, "no backend before lexical admission");
        if (admitted != ParseStatus::ok) {
            const auto r = cli::parse_refusal(admitted);
            require(!plan.ready() && r.code == c.code && r.reason == c.reason, "closed pure refusal");
            continue;
        }
        require(plan.ready(), "admitted immutable command");
        if (plan.command() == Command::create) {
            require(plan.member_count() == (c.arguments.size() - 7U) / 2U &&
                        same_ascii(plan.source_root(), c.arguments[2U]) &&
                        same_ascii(plan.destination_root(), c.arguments[4U]) &&
                        same_ascii(plan.archive_leaf(), c.arguments[6U]),
                    "exact actual user fields, no placeholder");
            for (std::size_t i = 0U; i < plan.member_count(); ++i)
                require(same_ascii(plan.member(i), c.arguments[8U + 2U * i]), "exact original roster");
        } else if (plan.command() != Command::help) {
            require(same_ascii(plan.source_root(), c.arguments[2U]) && same_ascii(plan.archive_leaf(), c.arguments[4U]),
                    "exact original archive root and leaf");
        }
        cli::State state;
        const auto r = run(plan, fake, state, stop);
        require(r.code == c.code && r.reason == c.reason, "exact grammar route result");
        if (plan.command() == Command::create)
            require(fake.entitlement_calls == 1U &&
                        fake.creates == (c.entitlement == Entitlement::admitted ? 1U : 0U) && fake.opens == 0U,
                    "no backend creation before entitlement");
        else
            require(fake.entitlement_calls == 0U && fake.creates == 0U, "free restore no entitlement");
    }
}
void wire_route(View input, Command c, Reason why) {
    cli::CommandPlan plan;
    std::atomic_bool stop{false};
    require(cli::parse(for_command(c), plan, stop) == ParseStatus::ok, "wire route grammar");
    Fake fake(plan, input);
    cli::State state;
    const auto r = run(plan, fake, state, stop);
    require(r.reason == why && fake.entitlement_calls == 0U && fake.opens == 1U && fake.closes == 1U && !fake.held &&
                state.retained_bytes() == 0U,
            "free exact wire route and known close");
    const auto expected_extract = c == Command::extract && why == Reason::committed;
    require(fake.extracts == (expected_extract ? 1U : 0U) &&
                r.publication == (expected_extract ? Publication::published : Publication::not_published),
            "no extract on incomplete or integrity refused input");
    if (input.size() > raw::max_complete)
        require(fake.reads == 0U && fake.seeks == 0U && fake.checks_raw == 0U, "one over-cap refused before reads");
    else
        require(fake.reads == 2U * ((input.size() + snap::scratch_bytes - 1U) / snap::scratch_bytes + 1U) &&
                    fake.seeks == 2U && fake.checks_raw == 4U,
                "exact two full passes and EOF");
    if (why == Reason::metadata_only) {
        const auto metadata = raw::inspect_metadata(input);
        require(metadata.status == raw::Status::ok && state.listing().size() == metadata.manifest.count &&
                    r.members == metadata.manifest.count && r.logical == metadata.manifest.logical,
                "metadata only roster");
        for (std::size_t i = 0U; i < state.listing().size(); ++i) {
            const auto& row = state.listing()[i];
            const auto& expected = metadata.manifest.entries[i];
            require(row.name() == expected.name() && row.size == expected.size && row.offset == expected.offset &&
                        row.crc == expected.crc,
                    "bounded relative listing only");
        }
    } else
        require(state.listing().empty(), "no list output in other routes");
}
void lifecycle() {
    for (const auto& c : lifecycles) {
        current_case = c.name;
        cli::CommandPlan plan;
        std::atomic_bool stop{false};
        const auto parse = cli::parse(for_command(c.command), plan, stop);
        if (c.command == Command::none) {
            require(parse == ParseStatus::usage && !plan.ready(), "pure usage");
            continue;
        }
        require(parse == ParseStatus::ok, "lifecycle pure admission");
        const auto input = c.corrupt ? mutation(mutations[0U]) : wire(c.wire);
        Fake fake(plan, input, c.entitlement, c.tx, c.fault);
        cli::State state;
        const auto r = run(plan, fake, state, stop);
        require(r.code == c.code && r.reason == c.reason && r.publication == c.publication, "typed outer terminal");
        require(fake.entitlement_calls == c.entitlement_calls && fake.creates == c.create_calls &&
                    fake.opens == c.archive_open && fake.closes == c.archive_close && fake.extracts == c.extract_calls,
                "exact outer owner/entitlement/output callback projection");
        if (r.code == 79U && fake.opens > 0U)
            require(fake.closes <= 1U, "unknown no successor owner action");
    }
}
void basic_contracts() {
    // All exact prior create argument rows are reused byte-for-byte except
    // the explicit command token. Close casing aliases separately.
    struct BasicCase {
        std::size_t prior;
        std::u16string_view command;
        ParseStatus parse;
        unsigned code;
        Reason reason;
    };
    constexpr std::array<BasicCase, 28U> cases{{
        {4U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {5U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {6U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {7U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {8U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {34U, u"create-basic", ParseStatus::count, 2U, Reason::count},
        {35U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {36U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {37U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {38U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {39U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {40U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {41U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {42U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {43U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {44U, u"create-basic", ParseStatus::root_alias, 2U, Reason::root_alias},
        {45U, u"create-basic", ParseStatus::root_alias, 2U, Reason::root_alias},
        {46U, u"create-basic", ParseStatus::usage, 2U, Reason::usage},
        {47U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {48U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {49U, u"create-basic", ParseStatus::count, 2U, Reason::count},
        {50U, u"create-basic", ParseStatus::path, 2U, Reason::path},
        {51U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {52U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {53U, u"create-basic", ParseStatus::path_alias, 2U, Reason::path_alias},
        {56U, u"create-basic", ParseStatus::ok, 0U, Reason::committed},
        {4U, u"Create-basic", ParseStatus::usage, 2U, Reason::usage},
        {4U, u"create-Basic", ParseStatus::usage, 2U, Reason::usage},
    }};
    constexpr std::array<Entitlement, 3U> licenses{Entitlement::admitted, Entitlement::refused,
                                                   Entitlement::unavailable};
    const auto ordinary = wire(1U);
    std::size_t grammar_runs = 0U, positive = 0U, refused = 0U, terminal_runs = 0U, stop_runs = 0U;
    for (const auto& row : cases) {
        current_case = arguments[row.prior].name;
        const auto old = arguments[row.prior].arguments;
        std::vector<std::u16string_view> args(old.begin(), old.end());
        args[0U] = row.command;
        for (const auto license : licenses) {
            cli::CommandPlan plan;
            std::atomic_bool stop{false};
            const auto parsed = cli::parse(args, plan, stop);
            ++grammar_runs;
            require(parsed == row.parse, "basic uses exact prior lexical gate");
            Fake fake(plan, ordinary, license);
            require(fake.calls() == 0U, "no backend before basic lexical gate");
            if (parsed != ParseStatus::ok) {
                const auto r = cli::parse_refusal(parsed);
                require(!plan.ready() && r.code == row.code && r.reason == row.reason && fake.calls() == 0U,
                        "basic pure refusal");
                ++refused;
                continue;
            }
            require(plan.command() == Command::create_basic && plan.ready() &&
                        plan.member_count() == (args.size() - 7U) / 2U && same_ascii(plan.source_root(), args[2U]) &&
                        same_ascii(plan.destination_root(), args[4U]) && same_ascii(plan.archive_leaf(), args[6U]),
                    "basic typed exact user fields");
            for (std::size_t i = 0U; i < plan.member_count(); ++i)
                require(same_ascii(plan.member(i), args[8U + 2U * i]), "basic exact member");
            cli::State state;
            const auto r = run(plan, fake, state, stop);
            require(r.code == row.code && r.reason == row.reason && r.publication == Publication::published &&
                        fake.entitlement_calls == 0U && fake.creates == 1U && fake.calls() == 1U &&
                        fake.borrow_acquired == 1U && state.archive_life() == snap::Life::empty &&
                        state.retained_bytes() == 0U,
                    "basic no provider, one exact transaction");
            ++positive;
        }
    }
    struct BasicTerminal {
        std::string_view name;
        TransactionReceipt tx;
        unsigned code;
        Reason reason;
        Publication pub;
    };
    constexpr std::array<BasicTerminal, 11U> terms{{
        {"committed",
         {TransactionTerminal::committed, Publication::published, true, false},
         0U,
         Reason::committed,
         Publication::published},
        {"known-abort",
         {TransactionTerminal::known_abort, Publication::not_published, true, false},
         5U,
         Reason::known_abort,
         Publication::not_published},
        {"stopped",
         {TransactionTerminal::stopped, Publication::not_published, true, false},
         6U,
         Reason::stopped,
         Publication::not_published},
        {"resource",
         {TransactionTerminal::resource_refused, Publication::not_published, true, false},
         8U,
         Reason::resource_refused,
         Publication::not_published},
        {"prerequisite",
         {TransactionTerminal::prerequisite_hold, Publication::not_published, true, false},
         78U,
         Reason::prerequisite_hold,
         Publication::not_published},
        {"integrity",
         {TransactionTerminal::integrity_refused, Publication::not_published, true, true},
         4U,
         Reason::integrity,
         Publication::not_published},
        {"owner-unknown",
         {TransactionTerminal::owner_unknown, Publication::not_published, false, false},
         79U,
         Reason::unknown,
         Publication::not_published},
        {"publication-unknown",
         {TransactionTerminal::publication_unknown, Publication::unassessed, false, false},
         79U,
         Reason::publication_unknown,
         Publication::unassessed},
        {"published-close-unknown",
         {TransactionTerminal::published_close_unknown, Publication::published, false, false},
         79U,
         Reason::published_close_unknown,
         Publication::published},
        {"contradictory-committed-retirement",
         {TransactionTerminal::committed, Publication::published, false, false},
         79U,
         Reason::unknown,
         Publication::unassessed},
        {"unwitnessed-integrity",
         {TransactionTerminal::integrity_refused, Publication::not_published, true, false},
         79U,
         Reason::unknown,
         Publication::unassessed},
    }};
    auto args = create_args;
    args[0U] = u"create-basic";
    for (const auto& row : terms)
        for (const auto license : licenses) {
            current_case = row.name;
            cli::CommandPlan plan;
            std::atomic_bool stop{false};
            require(cli::parse(args, plan, stop) == ParseStatus::ok, "basic terminal lexical");
            Fake fake(plan, ordinary, license, row.tx);
            cli::State state;
            const auto r = run(plan, fake, state, stop);
            ++terminal_runs;
            require(r.code == row.code && r.reason == row.reason && r.publication == row.pub &&
                        fake.entitlement_calls == 0U && fake.creates == 1U && fake.calls() == 1U &&
                        fake.borrow_active == 0U && fake.borrow_acquired == 1U && fake.borrow_retired == 1U &&
                        state.archive_life() == snap::Life::empty && state.retained_bytes() == 0U,
                    "typed basic terminal without provider or successor");
        }
    for (const auto license : licenses) {
        current_case = "basic stopped after parse";
        cli::CommandPlan plan;
        std::atomic_bool stop{false};
        require(cli::parse(args, plan, stop) == ParseStatus::ok, "basic stop lexical");
        stop.store(true, std::memory_order_relaxed);
        Fake fake(plan, ordinary, license);
        cli::State state;
        const auto r = run(plan, fake, state, stop);
        ++stop_runs;
        require(r.code == 6U && r.reason == Reason::stopped && r.publication == Publication::not_published &&
                    fake.calls() == 0U && state.archive_life() == snap::Life::empty,
                "basic stopped before any backend");
    }
    require(grammar_runs == 84U && positive == 21U && refused == 63U && terminal_runs == 33U && stop_runs == 3U,
            "exact basic fixture totals");
}
}  // namespace

int main() {
    grammar();
    for (std::size_t i = 0U; i < wires.size(); ++i) {
        current_case = wires[i].name;
        const auto v = wire(i);
        wire_route(v, Command::list, Reason::metadata_only);
        wire_route(v, Command::verify, Reason::verified);
        wire_route(v, Command::extract, Reason::committed);
    }
    for (const auto& m : mutations) {
        current_case = m.name;
        const auto v = mutation(m);
        wire_route(v, Command::list, m.list);
        wire_route(v, Command::verify, m.verify);
        wire_route(v, Command::extract, m.extract);
    }
    lifecycle();
    // Three distinct extraction terminal unknowns plus the already frozen
    // committed-then-archive-close-unknown case. No archive close successor
    // after a direct transaction unknown; every borrowed span is retired.
    {
        struct Control {
            std::string_view name;
            TransactionReceipt tx;
            Fault fault;
            Reason why;
            Publication pub;
            std::size_t close;
            snap::Life life;
        };
        constexpr std::array<Control, 4U> controls{
            {{"extract-direct-owner-unknown", unknown, Fault::none, Reason::unknown, Publication::not_published, 0U,
              snap::Life::held},
             {"extract-direct-publication-unknown", publication_unknown, Fault::none, Reason::publication_unknown,
              Publication::unassessed, 0U, snap::Life::held},
             {"extract-direct-published-close-unknown", published_unknown, Fault::none, Reason::published_close_unknown,
              Publication::published, 0U, snap::Life::held},
             {"prior-extract-committed-archive-close-unknown-stronger-control", committed, Fault::close_unknown,
              Reason::published_close_unknown, Publication::published, 1U, snap::Life::unknown}}};
        const auto input = wire(1U);
        for (const auto& c : controls) {
            current_case = c.name;
            cli::CommandPlan plan;
            std::atomic_bool stop{false};
            require(cli::parse(extract_args, plan, stop) == ParseStatus::ok, "unknown extraction admission");
            Fake fake(plan, input, Entitlement::unavailable, c.tx, c.fault);
            cli::State state;
            const auto r = run(plan, fake, state, stop);
            require(r.code == 79U && r.reason == c.why && r.publication == c.pub && fake.entitlement_calls == 0U &&
                        fake.opens == 1U && fake.checks_raw == 4U && fake.seeks == 2U && fake.reads == 4U &&
                        fake.extracts == 1U && fake.closes == c.close && fake.held && state.retained_bytes() == 93U &&
                        state.archive_life() == c.life && fake.borrow_active == 0U && fake.borrow_acquired == 6U &&
                        fake.borrow_retired == 6U && state.listing().empty(),
                    "exact unknown owner retained, no live borrow or close successor");
        }
    }
    // Distinct independently observed changed second-pass bytes, no output.
    {
        current_case = "second read equality";
        cli::CommandPlan plan;
        std::atomic_bool stop{false};
        require(cli::parse(extract_args, plan, stop) == ParseStatus::ok, "two read control");
        const auto input = wire(1U);
        Fake fake(plan, input, Entitlement::unavailable, committed, Fault::second_read_change);
        cli::State state;
        const auto r = run(plan, fake, state, stop);
        require(r.reason == Reason::integrity && fake.extracts == 0U && fake.closes == 1U &&
                    fake.entitlement_calls == 0U,
                "second read mismatch witnessed before output");
    }
    const auto prior_checks = checks;
    require(prior_checks == 41066U, "exact prior checks");
    basic_contracts();
    std::printf(
        "ZIP_CLEAN_CLI_BASIC_R0 grammar=%zu wires=%zu mutations=%zu lifecycle=%zu borrowUnknown=4 priorChecks=%zu "
        "basicGrammar=84/21/63 basicTerminals=33 basicStop=3 checks=%zu native=NOT_RUN user=NOT_READ output=NOT_RUN\n",
        arguments.size(), wires.size(), mutations.size(), lifecycles.size(), prior_checks, checks);
    return 0;
}

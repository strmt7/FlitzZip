// Independent authored byte fixtures; no Windows headers, OS or native owner.
#include "flzip_raw_create_win32_records.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace n = flitzzip::clean_raw_v1_create::native_shape;
namespace w = n::win32_records;
namespace c = flitzzip::clean_raw_v1_create;
namespace raw = n::raw;
using Bytes = std::vector<raw::Byte>;
struct Row {
    std::string name;
    c::Identity id{7U, 9U, 11U};
    std::uint32_t attr{0x80U};
    std::uint32_t tag{};
};
std::size_t checks{};
bool good{true};
void expect(bool v, const char* label) {
    ++checks;
    if (!v) {
        std::cerr << "records control failed: " << label << '\n';
        good = false;
    }
}
void le(Bytes& b, std::size_t at, std::size_t nbytes, std::uint64_t x) {
    for (std::size_t i = 0U; i < nbytes; ++i)
        b[at + i] = static_cast<raw::Byte>((x >> (i * 8U)) & 255U);
}
Bytes batch(const std::vector<Row>& rows) {
    Bytes b;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& r = rows[i];
        const auto base = b.size();
        const auto need = 88U + r.name.size() * 2U;
        const auto nbytes = (need + 7U) & ~std::size_t{7U};
        b.resize(base + nbytes, raw::Byte{});
        le(b, base, 4U, i + 1U < rows.size() ? nbytes : 0U);
        le(b, base + 56U, 4U, r.attr);
        le(b, base + 60U, 4U, r.name.size() * 2U);
        le(b, base + 68U, 4U, r.tag);
        le(b, base + 72U, 8U, r.id.low);
        le(b, base + 80U, 8U, r.id.high);
        for (std::size_t j = 0U; j < r.name.size(); ++j)
            le(b, base + 88U + j * 2U, 2U, static_cast<unsigned char>(r.name[j]));
    }
    return b;
}
Bytes stream(std::string_view name, std::uint64_t extent, std::uint64_t allocated) {
    Bytes b(24U + name.size() * 2U, raw::Byte{});
    le(b, 4U, 4U, name.size() * 2U);
    le(b, 8U, 8U, extent);
    le(b, 16U, 8U, allocated);
    for (std::size_t j = 0U; j < name.size(); ++j)
        le(b, 24U + j * 2U, 2U, static_cast<unsigned char>(name[j]));
    return b;
}
constexpr c::Identity target{7U, 9U, 11U};
constexpr c::Identity other{7U, 17U, 18U};
bool prior_leaf(std::string_view name) {
    const std::array<raw::InputMember, 1U> role{{{name, {}}}};
    return name.find('/') == std::string_view::npos && raw::pack(role).status == raw::Status::ok;
}
void paths() {
    for (unsigned i = 0U; i < 128U; ++i) {
        const std::array<char, 1U> s{{static_cast<char>(i)}};
        const std::string_view v(s.data(), 1U);
        expect(w::leaf_ok(v) == prior_leaf(v), "128 ASCII leaf parity");
    }
    const std::array<std::string, 32U> names{{"",
                                              ".",
                                              "..",
                                              "a",
                                              "Z",
                                              "0",
                                              "a.b",
                                              "a..b",
                                              "a.",
                                              "_a",
                                              "-a",
                                              ".a",
                                              "a_",
                                              "a-",
                                              "a b",
                                              "a/b",
                                              "a\\b",
                                              "a:b",
                                              "a\tb",
                                              "a~1",
                                              "CON",
                                              "con.txt",
                                              "PrN",
                                              "AUX",
                                              "nul.aa",
                                              "COM1",
                                              "com0",
                                              "LPT9.x",
                                              "LPT10",
                                              std::string(63U, 'A'),
                                              std::string(64U, 'B'),
                                              std::string("a\0b", 3U)}};
    for (const auto& v : names)
        expect(w::leaf_ok(v) == prior_leaf(v), "32 named leaf parity");
}
bool scan(std::vector<Bytes> batches, bool present = true, bool terminal = true) {
    w::Census owner;
    if (!owner.start("A.bin", 7U, present, present ? target : c::Identity{}, n::Kind::regular))
        return false;
    for (const auto& b : batches)
        if (!owner.batch(b))
            return false;
    return owner.finish(terminal);
}
void directory() {
    const Row a{"A.bin", target};
    const Row b{"B.bin", other};
    const auto one = batch({a});
    expect(scan({one}), "D0 exact");
    expect(scan({batch({Row{".", other, 0x10U}, Row{"..", other, 0x10U}}), one}), "D1 pseudo/split");
    expect(scan({batch({b, a})}), "D2 unrelated");
    expect(scan({}, false) && scan({batch({b})}, false), "D3 absent");
    expect(!scan({batch({Row{"A.bin", other}})}), "D4 wrong identity");
    expect(!scan({batch({Row{"a.bin", target}})}), "D5 case-only");
    expect(!scan({batch({a, Row{"B.bin", target}})}), "D6 identity alias");
    expect(!scan({one, one}), "D7 duplicate across batches");
    expect(!scan({one}, true, false), "D8 terminal required");
    std::vector<Bytes> maximum;
    for (std::size_t k = 0U; k < 16U; ++k) {
        std::vector<Row> rows;
        for (std::size_t j = 0U; j < 64U; ++j) {
            const auto i = k * 64U + j;
            rows.push_back(i == 0U ? a : Row{"R" + std::to_string(i), {7U, 21U, 100U + i}});
        }
        maximum.push_back(batch(rows));
    }
    expect(scan(maximum), "D9 max rows");
    auto over = maximum;
    over.back() = batch(std::vector<Row>(65U, b));
    expect(!scan(over), "D10 max rows+1");
    std::vector<Bytes> many{one};
    for (std::size_t i = 1U; i < 16U; ++i)
        many.push_back(batch({Row{"R" + std::to_string(i), {7U, 21U, 100U + i}}}));
    expect(scan(many), "D11 max batches/terminal");
    many.push_back(batch({b}));
    expect(!scan(many), "D12 max batches+1");
    auto bad = one;
    bad.resize(87U);
    expect(!scan({bad}), "M0 truncated prefix");
    const auto linked = batch({a, b});
    bad = linked;
    le(bad, 0U, 4U, 88U);
    expect(!scan({bad}), "M1 next before name end");
    bad = linked;
    le(bad, 0U, 4U, 99U);
    expect(!scan({bad}), "M2 next unaligned");
    bad = linked;
    le(bad, 0U, 4U, bad.size() + 8U);
    expect(!scan({bad}), "M3 next outside");
    bad = linked;
    le(bad, 0U, 4U, bad.size() - 8U);
    expect(!scan({bad}), "M4 next truncated");
    bad = one;
    le(bad, 60U, 4U, 0U);
    expect(!scan({bad}), "M5 zero name");
    bad = one;
    le(bad, 60U, 4U, 9U);
    expect(!scan({bad}), "M6 odd name");
    bad = batch({Row{std::string(64U, 'a'), target}});
    expect(!scan({bad}), "M7 over cap name");
    bad = one;
    le(bad, 88U, 2U, 0U);
    expect(!scan({bad}), "M8 embedded NUL");
    bad = one;
    le(bad, 88U, 2U, 0x100U);
    expect(!scan({bad}), "M9 high UTF16");
    expect(!scan({batch({Row{"CON.x", target}})}), "M10 reserved");
    expect(!scan({batch({Row{"A.bin", target, 0x80U, 1U}})}), "M11 tag");
    expect(!scan({batch({Row{"A.bin", target, 0x400U}})}), "M12 attrs");
    expect(!scan({batch({Row{"A.bin", {7U, 0U, 0U}}})}), "M13 zero file ID");
    expect(!scan({batch({Row{".", other, 0x80U}, a})}), "M14 malformed pseudo");
    w::Census held;
    expect(held.start("A.bin", 7U, true, target, n::Kind::regular) && !held.batch({}) && !held.batch(one) &&
               !held.finish(true) && held.life() == w::Life::refused,
           "sticky refused");
    w::Census complete;
    expect(complete.start("A.bin", 7U, true, target, n::Kind::regular) && complete.batch(one) &&
               complete.finish(true) && complete.rows() == 1U && complete.batches() == 1U &&
               !complete.start("A.bin", 7U, true, target, n::Kind::regular),
           "not rebindable");
    expect(!scan({batch({Row{"a.bin", target}})}, false), "absence case-fold refusal");
    expect(!scan({batch({Row{"A.bin", target, 0x10U}})}), "kind mismatch");
}
void streams() {
    using R = w::StreamReceipt;
    const auto regular = n::Kind::regular;
    const auto dir = n::Kind::directory;
    const auto empty = stream("::$DATA", 0U, 0U);
    const auto full = stream("::$DATA", 65536U, 65536U);
    expect(w::stream_ok(regular, 0U, R::buffer, empty), "S0 default empty");
    expect(w::stream_ok(regular, 65536U, R::buffer, full), "S1 default max member");
    expect(w::stream_ok(dir, 0U, R::no_streams, {}), "S2 directory no streams");
    auto bad = empty;
    le(bad, 0U, 4U, 40U);
    const auto named = stream(":foreign:$DATA", 0U, 0U);
    bad.resize(40U, raw::Byte{});
    bad.insert(bad.end(), named.begin(), named.end());
    expect(!w::stream_ok(regular, 0U, R::buffer, bad), "S3 additional named");
    expect(!w::stream_ok(regular, 0U, R::buffer, named), "S4 named only");
    expect(!w::stream_ok(regular, 0U, R::buffer, stream("", 0U, 0U)), "S5 zero stream name");
    bad = empty;
    le(bad, 4U, 4U, 13U);
    expect(!w::stream_ok(regular, 0U, R::buffer, bad), "S6 odd length");
    bad = empty;
    le(bad, 4U, 4U, 1026U);
    expect(!w::stream_ok(regular, 0U, R::buffer, bad), "S6 over length");
    expect(!w::stream_ok(regular, 1U, R::buffer, empty), "S7 wrong extent");
    expect(!w::stream_ok(regular, 0U, R::buffer, stream("::$DATA", 0U, std::numeric_limits<std::uint64_t>::max())),
           "S8 negative allocation");
    bad = empty;
    le(bad, 0U, 4U, 8U);
    expect(!w::stream_ok(regular, 0U, R::buffer, bad), "S9 nonzero next");
    expect(!w::stream_ok(dir, 0U, R::buffer, empty), "S10 directory data row");
    expect(!w::stream_ok(regular, 0U, R::no_streams, {}), "S11 file missing default");
    bad = empty;
    bad.pop_back();
    expect(!w::stream_ok(regular, 0U, R::buffer, bad), "S12 truncated");
    expect(!w::stream_ok(regular, 0U, R::unknown, empty), "unknown receipt");
}
}  // namespace

int main() {
    paths();
    directory();
    streams();
    if (!good)
        return 1;
    std::cout << "create_win32_records=PASS checks=" << checks
              << " path=160 directory=13 malformed=15 stream=13 row_cap=" << w::row_cap << " batches=" << w::batch_cap
              << " probe_cap=" << w::probe_cap << " directory_query_cap=" << w::directory_query_cap
              << " native=0 owner_data=0\n";
    return 0;
}

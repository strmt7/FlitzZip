#include "flzip_raw_multi.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace x = flitzzip::clean_raw_v1_multi;
using x::Byte;
using x::Status;
using Bytes = std::vector<Byte>;
constexpr Byte sentinel{0xa5U};
struct Member {
    std::string name;
    Bytes data;
};
using Fixture = std::vector<Member>;

Bytes hex(std::string_view text) {
    auto digit = [](char c) -> unsigned {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        return static_cast<unsigned>(c - 'a') + 10U;
    };
    Bytes out;
    out.reserve(text.size() / 2U);
    for (std::size_t i = 0U; i < text.size(); i += 2U) {
        out.push_back(static_cast<Byte>(digit(text[i]) * 16U + digit(text[i + 1U])));
    }
    return out;
}
Bytes random_bytes(std::size_t count, std::uint32_t state) {
    Bytes out;
    out.reserve(count);
    for (std::size_t i = 0U; i < count; ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        out.push_back(static_cast<Byte>(state & 255U));
    }
    return out;
}
std::string decimal2(std::size_t n) {
    return {static_cast<char>('0' + static_cast<char>(n / 10U)), static_cast<char>('0' + static_cast<char>(n % 10U))};
}
std::vector<Fixture> fixtures() {
    std::vector<Fixture> f;
    f.push_back({{"fixture.bin", hex("1020304050")}});
    f.push_back({{"z.bin", hex("00ff")}, {"a.txt", hex("010203")}});
    f.push_back({{"root.txt", hex("4142")}, {"dir/b.bin", hex("00")}, {"dir/A.bin", hex("feff")}});
    f.push_back({{"empty.bin", {}}, {"data.bin", hex("00010203")}});
    f.push_back({{"zl.bin", {}}, {"al.bin", {}}, {"md.bin", {}}});
    Bytes cycle(512U);
    for (std::size_t i = 0U; i < cycle.size(); ++i)
        cycle[i] = static_cast<Byte>(i & 255U);
    f.push_back({{"a/allbytes.bin", std::move(cycle)}, {"n/zero.bin", Bytes(257U, Byte{0})}});
    f.push_back({{"large.bin", random_bytes(65536U, 0x12345678U)}, {"tiny.bin", hex("ff")}});
    Fixture many;
    many.reserve(64U);
    for (std::size_t i = 0U; i < 64U; ++i) {
        const auto j = 63U - i;
        const auto d = decimal2(j);
        many.push_back(
            {"group" + d + "/f" + d + ".bin", random_bytes(16384U, 0x9e3779b9U ^ static_cast<std::uint32_t>(j + 1U))});
    }
    f.push_back(std::move(many));
    const auto long_path =
        std::string(60U, 'a') + "/" + std::string(60U, 'b') + "/" + std::string(60U, 'c') + "/" + std::string(57U, 'd');
    f.push_back({{long_path, hex("7f")}});
    f.push_back({{"a/b/c/d/e/f/g/h.bin", hex("01")}, {std::string(63U, 'x'), hex("02")}});
    f.push_back({{"rep/03.bin", Bytes(1024U, Byte{85})},
                 {"rep/01.bin", Bytes(1024U, Byte{85})},
                 {"rep/02.bin", Bytes(1024U, Byte{85})}});
    f.push_back({{"com10.txt", hex("00")},
                 {"con2.txt", hex("01")},
                 {"LPT0.bin", hex("02")},
                 {"a.b", hex("03")},
                 {"Mixed_Case-1.bin", hex("04")}});
    return f;
}
std::vector<x::InputMember> inputs(const Fixture& f) {
    std::vector<x::InputMember> out;
    out.reserve(f.size());
    for (const auto& member : f)
        out.push_back({member.name, x::View(member.data)});
    return out;
}
std::vector<const Member*> sorted(const Fixture& f) {
    std::vector<const Member*> r;
    r.reserve(f.size());
    for (const auto& m : f)
        r.push_back(&m);
    std::sort(r.begin(), r.end(), [](const Member* a, const Member* b) { return a->name < b->name; });
    return r;
}

// Independent append-only oracle and table CRC; candidate uses a fixed
// output cursor, independent bitwise CRC, and bounded insertion order.
constexpr auto table() {
    std::array<std::uint32_t, 256U> t{};
    for (std::size_t i = 0U; i < t.size(); ++i) {
        auto q = static_cast<std::uint32_t>(i);
        for (unsigned j = 0U; j < 8U; ++j)
            q = (q & 1U) != 0U ? (q >> 1U) ^ 0xedb88320U : q >> 1U;
        t[i] = q;
    }
    return t;
}
constexpr auto crc_table = table();
std::uint32_t crc(x::View v) {
    std::uint32_t q = 0xffffffffU;
    for (const auto b : v)
        q = (q >> 8U) ^ crc_table[(q ^ std::to_integer<std::uint32_t>(b)) & 255U];
    return q ^ 0xffffffffU;
}
void append(Bytes& b, std::uint64_t value, unsigned width) {
    for (unsigned i = 0U; i < width; ++i)
        b.push_back(static_cast<Byte>((value >> (i * 8U)) & 255U));
}
void append_text(Bytes& b, std::string_view value) {
    for (const char c : value)
        b.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
}
Bytes oracle(const Fixture& f, bool ordered = true) {
    std::vector<const Member*> order;
    if (ordered)
        order = sorted(f);
    else
        for (const auto& m : f)
            order.push_back(&m);
    Bytes payload, index;
    append_text(index, "SUZP");
    append(index, 1U, 4U);
    append(index, order.size(), 4U);
    for (const auto* m : order) {
        const auto size = m->data.size(), offset = payload.size();
        payload.insert(payload.end(), m->data.begin(), m->data.end());
        append(index, m->name.size(), 2U);
        append_text(index, m->name);
        append(index, 0U, 1U);
        append(index, size, 8U);
        append(index, offset, 8U);
        append(index, size, 8U);
        append(index, crc(m->data), 4U);
        append(index, size == 0U ? 0U : 1U, 4U);
        if (size != 0U) {
            append(index, 0U, 2U);
            append(index, size, 4U);
            append(index, 0U, 8U);
            append(index, size, 4U);
        }
    }
    const auto off = payload.size(), extent = index.size();
    payload.insert(payload.end(), index.begin(), index.end());
    append_text(payload, "SUZF");
    append(payload, 1U, 4U);
    append(payload, off, 8U);
    append(payload, extent, 8U);
    return payload;
}
struct Geometry {
    std::size_t members, logical, index, complete;
};
constexpr std::array<Geometry, 12U> expected{{
    {1U, 5U, 76U, 105U},
    {2U, 5U, 128U, 157U},
    {3U, 5U, 197U, 226U},
    {2U, 4U, 117U, 145U},
    {3U, 0U, 135U, 159U},
    {2U, 769U, 142U, 935U},
    {2U, 65537U, 135U, 65696U},
    {64U, 1048576U, 4364U, 1052964U},
    {1U, 1U, 305U, 330U},
    {2U, 2U, 200U, 226U},
    {3U, 3072U, 201U, 3297U},
    {5U, 5U, 321U, 350U},
}};
bool known_cases(const std::vector<Fixture>& f, std::size_t& selected) {
    if (f.size() != expected.size())
        return false;
    for (std::size_t i = 0U; i < f.size(); ++i) {
        auto views = inputs(f[i]);
        const auto order = sorted(f[i]);
        const auto result = x::pack(views);
        const auto reference = oracle(f[i]);
        const auto& g = expected[i];
        if (result.status != Status::ok || result.archive != reference || reference.size() != g.complete ||
            result.archive.capacity() > x::max_complete)
            return false;
        std::reverse(views.begin(), views.end());
        const auto again = x::pack(views);
        if (again.status != Status::ok || again.archive != result.archive)
            return false;
        const auto meta = x::inspect_metadata(result.archive);
        if (meta.status != Status::ok || meta.manifest.count != g.members || meta.manifest.logical != g.logical ||
            meta.manifest.index_bytes != g.index || x::verify_all(result.archive) != Status::ok)
            return false;
        std::vector<Bytes> results;
        results.reserve(order.size());
        for (const auto* m : order)
            results.emplace_back(m->data.size(), sentinel);
        std::vector<x::OutputMember> roster;
        roster.reserve(order.size());
        std::size_t off = 0U;
        for (std::size_t j = 0U; j < order.size(); ++j) {
            const auto* m = order[j];
            const auto& entry = meta.manifest.entries[j];
            if (entry.name() != m->name || entry.size != m->data.size() || entry.offset != off ||
                entry.crc != crc(m->data))
                return false;
            off += m->data.size();
            roster.push_back({m->name, m->data.size(), x::Output(results[j])});
            Bytes one(m->data.size(), sentinel);
            if (x::restore_member(result.archive, m->name, one.size(), one) != Status::ok || one != m->data)
                return false;
            ++selected;
        }
        if (off != g.logical || x::restore_all(result.archive, roster) != Status::ok)
            return false;
        for (std::size_t j = 0U; j < order.size(); ++j)
            if (results[j] != order[j]->data)
                return false;
    }
    constexpr std::string_view fixed =
        "102030405053555a5001000000010000000b00666978747572652e62696e00050000000000000000000000000000000500000000000000"
        "c03489b90100000000000500000000000000000000000500000053555a460100000005000000000000004c00000000000000";
    return oracle(f[0]) == hex(fixed);
}
bool pack_refused(const Fixture& f) {
    const auto r = x::pack(inputs(f));
    return r.status != Status::ok && r.archive.empty();
}
bool encoder_controls(std::size_t& refused) {
    const auto test = [&](const Fixture& f) {
        if (!pack_refused(f))
            return false;
        ++refused;
        return true;
    };
    if (!test({}))
        return false;
    Fixture too_many;
    for (std::size_t i = 0U; i < 65U; ++i)
        too_many.push_back({"f" + decimal2(i), {}});
    if (!test(too_many) || !test({{"large", Bytes(x::max_member + 1U)}}))
        return false;
    Fixture too_large;
    for (std::size_t i = 0U; i < 17U; ++i)
        too_large.push_back({"f" + decimal2(i), Bytes(x::max_member)});
    if (!test(too_large))
        return false;
    const auto longname =
        std::string(60U, 'a') + "/" + std::string(60U, 'b') + "/" + std::string(60U, 'c') + "/" + std::string(58U, 'd');
    const std::array<std::string, 23U> bad{{"",
                                            longname,
                                            std::string(64U, 'a'),
                                            "a/b/c/d/e/f/g/h/i",
                                            "/a",
                                            "a/",
                                            "a//b",
                                            ".",
                                            "..",
                                            "a.",
                                            ".a",
                                            "a b",
                                            "a:b",
                                            "a\\b",
                                            std::string("a\0b", 3U),
                                            std::string("a\nb", 3U),
                                            std::string("a") + static_cast<char>(0xff),
                                            "CON.txt",
                                            "pRn",
                                            "aux.bin",
                                            "NuL",
                                            "COM1.log",
                                            "LPT9"}};
    for (const auto& name : bad)
        if (!test({{name, {}}}))
            return false;
    return test({{"a", {}}, {"a", {}}}) && test({{"a", {}}, {"A", {}}}) && test({{"a", {}}, {"a/b", {}}}) &&
           test({{"a/b", {}}, {"a", {}}});
}
void set_field(Bytes& b, std::size_t offset, std::uint64_t value, unsigned width) {
    for (unsigned i = 0U; i < width; ++i)
        b.at(offset + i) = static_cast<Byte>((value >> (i * 8U)) & 255U);
}
bool decoder_controls(const std::vector<Fixture>& f, std::size_t& refused) {
    const auto original = oracle(f[0]);
    const Bytes unchanged(5U, sentinel);
    const auto test = [&](const Bytes& b) {
        auto out = unchanged;
        const auto meta = x::inspect_metadata(b);
        if (meta.status == Status::ok || meta.manifest.count != 0U || x::verify_all(b) == Status::ok ||
            x::restore_member(b, "fixture.bin", out.size(), out) == Status::ok || out != unchanged)
            return false;
        ++refused;
        return true;
    };
    auto b = original;
    b.pop_back();
    if (!test(b))
        return false;
    b = original;
    b.push_back(Byte{0});
    if (!test(b))
        return false;
    struct Mutation {
        std::size_t offset;
        std::uint64_t value;
        unsigned width;
    };
    constexpr std::array<Mutation, 20U> fields{{
        {5U, 0U, 1U},
        {81U, 0U, 1U},
        {9U, 2U, 4U},
        {85U, 2U, 4U},
        {89U, 6U, 8U},
        {97U, 75U, 8U},
        {89U, ~std::uint64_t{0U}, 8U},
        {13U, 0U, 4U},
        {13U, 65U, 4U},
        {17U, 0U, 2U},
        {17U, 241U, 2U},
        {17U, 240U, 2U},
        {19U, 58U, 1U},
        {30U, 1U, 1U},
        {30U, 2U, 1U},
        {31U, 65537U, 8U},
        {47U, 6U, 8U},
        {39U, 1U, 8U},
        {59U, 0U, 4U},
        {63U, 1U, 1U},
    }};
    for (const auto m : fields) {
        b = original;
        set_field(b, m.offset, m.value, m.width);
        if (!test(b))
            return false;
    }
    if (!test(oracle(f[1], false)) || !test(oracle(Fixture{{"A.bin", {}}, {"a.bin", {}}})) ||
        !test(oracle(Fixture{{"a", {}}, {"a/b", {}}})))
        return false;
    b = oracle(f[1]);
    set_field(b, 91U, 0U, 8U);
    if (!test(b))
        return false;
    b = oracle(Fixture{{"empty.bin", {}}});
    set_field(b, 52U, 1U, 4U);
    if (!test(b))
        return false;
    constexpr std::array<Mutation, 4U> blockfields{{{64U, 1U, 1U}, {65U, 6U, 4U}, {69U, 1U, 8U}, {77U, 4U, 4U}}};
    for (const auto m : blockfields) {
        b = original;
        set_field(b, m.offset, m.value, m.width);
        if (!test(b))
            return false;
    }
    b = original;
    b.insert(b.begin() + 81, Byte{0});
    set_field(b, 98U, 77U, 8U);
    if (!test(b))
        return false;
    b = original;
    b.insert(b.begin() + 5, Byte{0});
    set_field(b, 90U, 6U, 8U);
    return test(b);
}
bool restore_controls(const std::vector<Fixture>& f, std::size_t& refused) {
    auto a = oracle(f[0]), two = oracle(f[1]);
    const Bytes unchanged(5U, sentinel);
    auto out = unchanged;
    const auto one = [&](std::string_view path, std::size_t extent, x::Output view) {
        if (x::restore_member(a, path, extent, view) == Status::ok || out != unchanged)
            return false;
        ++refused;
        return true;
    };
    if (!one("missing", 5U, out) || !one("Fixture.bin", 5U, out) || !one("fixture.bin", 6U, out) ||
        !one("fixture.bin", 5U, x::Output(out).first(4U)))
        return false;
    const auto before = a;
    if (x::restore_member(a, "fixture.bin", 5U, x::Output(a).first(5U)) == Status::ok || a != before)
        return false;
    ++refused;
    Bytes left(3U, sentinel), right(2U, sentinel);
    const auto left0 = left, right0 = right;
    std::array<x::OutputMember, 2U> good{{{"a.txt", 3U, left}, {"z.bin", 2U, right}}};
    const auto all = [&](std::span<const x::OutputMember> roster) {
        if (x::restore_all(two, roster) == Status::ok || left != left0 || right != right0)
            return false;
        ++refused;
        return true;
    };
    if (!all(std::span<const x::OutputMember>(good).first(1U)))
        return false;
    auto wrong = good;
    std::swap(wrong[0], wrong[1]);
    if (!all(wrong))
        return false;
    wrong = good;
    wrong[1].path = "a.txt";
    if (!all(wrong))
        return false;
    Bytes shared(5U, sentinel);
    const auto shared0 = shared;
    wrong = good;
    wrong[0].bytes = x::Output(shared).first(3U);
    wrong[1].bytes = x::Output(shared).subspan(2U, 2U);
    if (!all(wrong) || shared != shared0)
        return false;
    // Full restoration is transactional even if a later member is invalid.
    // Check the error category, both caller buffers, and the archive itself.
    const auto typed_all = [&](x::View archive, std::span<const x::OutputMember> roster, Status expected_status) {
        const Bytes archive_before(archive.begin(), archive.end());
        if (x::restore_all(archive, roster) != expected_status || left != left0 || right != right0 ||
            !std::equal(archive.begin(), archive.end(), archive_before.begin(), archive_before.end()))
            return false;
        ++refused;
        return true;
    };
    wrong = good;
    wrong[1].expected_size = 3U;
    if (!typed_all(two, wrong, Status::extent))
        return false;
    wrong = good;
    wrong[1].bytes = x::Output(right).first(1U);
    if (!typed_all(two, wrong, Status::extent))
        return false;
    wrong = good;
    wrong[1].bytes = x::Output(two).subspan(1U, 2U);
    if (!typed_all(two, wrong, Status::overlap))
        return false;
    auto bad_footer = two;
    set_field(bad_footer, bad_footer.size() - 20U, 2U, 4U);
    if (!typed_all(bad_footer, good, Status::version))
        return false;
    auto late_crc = two;
    late_crc[3U] ^= Byte{1};
    if (!typed_all(late_crc, good, Status::crc))
        return false;
    Bytes selected_first(3U, sentinel);
    if (x::restore_member(late_crc, "a.txt", selected_first.size(), selected_first) != Status::ok ||
        !std::equal(selected_first.begin(), selected_first.end(), two.begin(), two.begin() + 3) || left != left0 ||
        right != right0)
        return false;
    a[0] ^= Byte{1};
    if (!one("fixture.bin", 5U, out))
        return false;
    // Unrelated CRC failure must leave every full output untouched, yet
    // selected-member restoration has the explicitly narrower scope.
    two[0] ^= Byte{1};
    if (x::verify_all(two) != Status::crc || !all(good) || x::restore_member(two, "z.bin", 2U, right) != Status::ok ||
        right != hex("00ff"))
        return false;
    auto empty = oracle(f[3]);
    Bytes empty_out(1U, sentinel);
    const auto empty0 = empty_out;
    if (x::restore_member(empty, "empty.bin", 0U, empty_out) == Status::ok || empty_out != empty0)
        return false;
    ++refused;
    // Valid altered content and corrected CRC are consistency, not auth.
    set_field(a, 55U, crc(x::View(a).first(5U)), 4U);
    return x::verify_all(a) == Status::ok && x::restore_member(a, "fixture.bin", 5U, out) == Status::ok &&
           out[0] == a[0] && out[0] != Byte{0x10U};
}
// Truncate one exact record while rebuilding the envelope to its new extent.
// Typed metadata rejection and both restoration APIs must preserve caller bytes.
bool framing_boundary_controls(const std::vector<Fixture>& f) {
    const auto original = oracle(f[0]);
    if (original.size() != 105U)
        return false;
    std::size_t refused = 0U;
    const auto index_prefix = [&](std::size_t length, bool trailing = false) {
        Bytes result(original.begin(), original.begin() + static_cast<std::ptrdiff_t>(5U + length));
        if (trailing)
            result.push_back(Byte{0});
        append_text(result, "SUZF");
        append(result, 1U, 4U);
        append(result, 5U, 8U);
        append(result, length + (trailing ? 1U : 0U), 8U);
        return result;
    };
    const auto reject = [&](x::View archive, Status expected_status) {
        const Bytes archive_before(archive.begin(), archive.end());
        Bytes selected(5U, sentinel), full(5U, sentinel);
        const Bytes unchanged(5U, sentinel);
        const std::array<x::OutputMember, 1U> roster{{{"fixture.bin", 5U, full}}};
        const auto meta = x::inspect_metadata(archive);
        if (meta.status != expected_status || meta.manifest.count != 0U || x::verify_all(archive) != expected_status ||
            x::restore_member(archive, "fixture.bin", selected.size(), selected) != expected_status ||
            x::restore_all(archive, roster) != expected_status || selected != unchanged || full != unchanged ||
            !std::equal(archive.begin(), archive.end(), archive_before.begin(), archive_before.end()))
            return false;
        ++refused;
        return true;
    };
    for (std::size_t cut = 48U; cut < 76U; ++cut)
        if (!reject(index_prefix(cut), Status::framing))
            return false;
    auto long_name = index_prefix(48U);
    set_field(long_name, 17U, 240U, 2U);
    auto non_ascii = original;
    non_ascii[19U] = Byte{0x80};
    if (!reject(long_name, Status::framing) || !reject(non_ascii, Status::path) ||
        !reject(index_prefix(76U, true), Status::framing) || !reject({}, Status::framing))
        return false;
    Bytes wrong_extent(4U, sentinel);
    if (x::restore_member(original, "fixture.bin", wrong_extent.size(), wrong_extent) != Status::extent ||
        wrong_extent != Bytes(4U, sentinel))
        return false;
    ++refused;
    return refused == 33U;
}

}  // namespace

int main() {
    const auto f = fixtures();
    std::size_t selected = 0U, encoder = 0U, decoder = 0U, restore = 0U;
    if (!known_cases(f, selected) || !encoder_controls(encoder) || !decoder_controls(f, decoder) ||
        !restore_controls(f, restore) || selected != 90U || encoder != 31U || decoder != 33U || restore != 17U)
        return 78;
    if (std::printf("ZIP_CLEAN_RAW_V1_MULTI state=PASS cases=12 roles=90 full=12 selected=90 "
                    "encoder_refused=31 decoder_refused=33 restore_refused=17 empty=4 max_roles=64 "
                    "max_logical=1048576 old_singleton=1 unrelated_crc_scope=1 valid_altered=1 legacy_link=0 native=0 "
                    "store=0\n") < 0 ||
        std::fflush(stdout) != 0)
        return 78;
    if (!framing_boundary_controls(f) ||
        std::printf("ZIP_RAW_MULTI_FRAMING_BOUNDARY_SUPPLEMENT cuts=28 typed_refused=33 "
                    "outputs_unchanged=YES new_wire=NO default=NO\n") < 0 ||
        std::fflush(stdout) != 0)
        return 78;
    return 0;
}

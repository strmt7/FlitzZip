#include "flzip_raw_extract_win32_directory_records.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace n = flitzzip::clean_raw_v1_extract::native_tree;
namespace d = n::directory_records;
namespace raw = flitzzip::clean_raw_v1_extract::raw;
using Bytes = std::vector<raw::Byte>;
constexpr std::uint64_t volume = 0x7777U;
constexpr std::uint32_t attr_dir = 0x10U;
constexpr std::uint32_t attr_file = 0x20U;
constexpr d::Layout synthetic{
    88U, 0U, 56U, 60U, 68U, 72U, 8U, attr_dir, 0x1U | 0x2U | 0x10U | 0x20U | 0x80U | 0x100U | 0x2000U};
void verify(bool passed) {
    if (!passed)
        throw std::runtime_error("directory record contract");
}
void put32(Bytes& b, std::size_t at, std::uint32_t v) {
    verify(at <= b.size() && 4U <= b.size() - at);
    for (unsigned i = 0U; i < 4U; ++i)
        b[at + i] = static_cast<raw::Byte>((v >> (8U * i)) & 0xffU);
}
void put64(Bytes& b, std::size_t at, std::uint64_t v) {
    verify(at <= b.size() && 8U <= b.size() - at);
    for (unsigned i = 0U; i < 8U; ++i)
        b[at + i] = static_cast<raw::Byte>((v >> (8U * i)) & 0xffU);
}
struct Row {
    std::string leaf;
    std::uint64_t id;
    bool directory{};
};
Bytes emit(const std::vector<Row>& rows) {
    Bytes out;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& r = rows[i];
        const auto start = out.size();
        const auto extent = synthetic.prefix + r.leaf.size() * 2U;
        const auto padded = (extent + 7U) / 8U * 8U;
        out.resize(start + (i + 1U == rows.size() ? extent : padded));
        put32(out, start, i + 1U == rows.size() ? 0U : static_cast<std::uint32_t>(padded));
        put32(out, start + synthetic.attributes, r.directory ? attr_dir : attr_file);
        put32(out, start + synthetic.name_bytes, static_cast<std::uint32_t>(r.leaf.size() * 2U));
        put64(out, start + synthetic.file_id, r.id);
        put64(out, start + synthetic.file_id + 8U, 0x1234U);
        for (std::size_t j = 0U; j < r.leaf.size(); ++j)
            out[start + synthetic.prefix + 2U * j] = static_cast<raw::Byte>(static_cast<unsigned char>(r.leaf[j]));
    }
    return out;
}
bool state_equal(const d::BatchState& a, const d::BatchState& b) {
    return a.total_rows == b.total_rows && a.dot == b.dot && a.dotdot == b.dotdot &&
           a.listing.count == b.listing.count && a.listing.items == b.listing.items;
}
void exact(const n::Item& i, std::string_view leaf, std::uint64_t id, bool dir) {
    verify(i.name.view() == leaf && i.identity.volume == volume && i.identity.low == id && i.identity.high == 0x1234U &&
           i.kind ==
               (dir ? flitzzip::clean_raw_v1_extract::Kind::directory : flitzzip::clean_raw_v1_extract::Kind::file) &&
           i.ordinary && i.no_reparse);
}
void expect_refused(const Bytes& b, const d::Layout& layout, std::uint64_t vol, d::BatchState& state) {
    const auto prior = state;
    verify(!d::parse_batch(b, layout, vol, state) && state_equal(state, prior));
}
void positives() {
    d::BatchState state{};
    auto data = emit({{"a.bin", 1U, false}});
    verify(d::parse_batch(data, synthetic, volume, state) && state.total_rows == 1U && state.listing.count == 1U &&
           !state.dot && !state.dotdot);
    exact(state.listing.items[0], "a.bin", 1U, false);
    state = {};
    data = emit({{"ab.bin", 2U, false}, {"dir", 3U, true}});
    verify(d::parse_batch(data, synthetic, volume, state) && state.total_rows == 2U);
    exact(state.listing.items[0], "ab.bin", 2U, false);
    exact(state.listing.items[1], "dir", 3U, true);
    state = {};
    verify(d::parse_batch(emit({{".", 0U, true}, {"a", 4U, false}}), synthetic, volume, state));
    verify(d::parse_batch(emit({{"..", 0U, true}, {"b", 5U, true}}), synthetic, volume, state) &&
           state.total_rows == 4U && state.listing.count == 2U && state.dot && state.dotdot);
    exact(state.listing.items[0], "a", 4U, false);
    exact(state.listing.items[1], "b", 5U, true);
    state = {};
    std::vector<Row> maximum{{".", 0U, true}, {"..", 0U, true}};
    for (unsigned i = 0U; i < 64U; ++i) {
        std::string leaf = "a";
        leaf += static_cast<char>('0' + i / 10U);
        leaf += static_cast<char>('0' + i % 10U);
        maximum.push_back({std::move(leaf), static_cast<std::uint64_t>(i + 1U), false});
    }
    const auto a = emit(std::vector<Row>(maximum.begin(), maximum.begin() + 33));
    const auto b = emit(std::vector<Row>(maximum.begin() + 33, maximum.end()));
    verify(d::parse_batch(a, synthetic, volume, state) && d::parse_batch(b, synthetic, volume, state) &&
           state.total_rows == 66U && state.listing.count == 64U && state.dot && state.dotdot);
    for (std::size_t i = 0U; i < 64U; ++i)
        exact(state.listing.items[i], maximum[i + 2U].leaf, static_cast<std::uint64_t>(i + 1U), false);
    state = {};
    data = emit({{"x", 7U, false}});
    verify(data.size() == synthetic.prefix + 2U && d::parse_batch(data, synthetic, volume, state) &&
           state.total_rows == 1U);
    exact(state.listing.items[0], "x", 7U, false);
}
void refusals() {
    d::BatchState state{};
    const auto good = emit({{"a.bin", 1U, false}});
    verify(d::parse_batch(good, synthetic, volume, state));
    const auto other = emit({{"new.bin", 2U, false}});
    auto layout = synthetic;
    layout.attributes = layout.next;
    expect_refused(other, layout, volume, state);
    layout = synthetic;
    layout.alignment = 4U;
    expect_refused(other, layout, volume, state);
    layout = synthetic;
    layout.prefix = 257U;
    expect_refused(other, layout, volume, state);
    expect_refused(other, synthetic, 0U, state);
    auto bad = other;
    bad.resize(synthetic.prefix - 1U);
    expect_refused(bad, synthetic, volume, state);
    for (std::uint32_t length : {0U, 1U}) {
        bad = other;
        put32(bad, synthetic.name_bytes, length);
        expect_refused(bad, synthetic, volume, state);
    }
    expect_refused(emit({{std::string(64U, 'a'), 2U, false}}), synthetic, volume, state);
    bad = other;
    bad[synthetic.prefix + 1U] = raw::Byte{1U};
    expect_refused(bad, synthetic, volume, state);
    bad = other;
    bad[synthetic.prefix] = raw::Byte{};
    expect_refused(bad, synthetic, volume, state);
    expect_refused(emit({{"con", 2U, false}}), synthetic, volume, state);
    bad = other;
    put32(bad, synthetic.reparse_tag, 1U);
    expect_refused(bad, synthetic, volume, state);
    bad = other;
    put32(bad, synthetic.attributes, 0x400U);
    expect_refused(bad, synthetic, volume, state);
    for (std::uint32_t offset : {8U, 105U, 65536U}) {
        bad = emit({{"new.bin", 2U, false}, {"next.bin", 3U, false}});
        put32(bad, synthetic.next, offset);
        expect_refused(bad, synthetic, volume, state);
    }
    expect_refused(emit({{"A.BIN", 2U, false}}), synthetic, volume, state);
    expect_refused(emit({{"id1.bin", 2U, false}, {"id2.bin", 2U, false}}), synthetic, volume, state);
    verify(d::parse_batch(emit({{".", 0U, true}}), synthetic, volume, state));
    expect_refused(emit({{".", 0U, true}}), synthetic, volume, state);
    state = {};
    std::vector<Row> maximum;
    for (unsigned i = 0U; i < 64U; ++i) {
        std::string leaf = "a";
        leaf += static_cast<char>('0' + i / 10U);
        leaf += static_cast<char>('0' + i % 10U);
        maximum.push_back({std::move(leaf), static_cast<std::uint64_t>(i + 1U), false});
    }
    verify(d::parse_batch(emit(maximum), synthetic, volume, state));
    expect_refused(emit({{"extra", 99U, false}}), synthetic, volume, state);
    ++state.total_rows;
    expect_refused(other, synthetic, volume, state);
}
}  // namespace
int main() {
    try {
        positives();
        refusals();
        std::cout << "ZIP_CLEAN_RAW_WIN32_DIRECTORY_RECORDS PASS positive=5 refused=21 max_rows=66 "
                     "complete_enumeration=0 native=0\n";
    } catch (...) {
        std::cerr << "ZIP_CLEAN_RAW_WIN32_DIRECTORY_RECORDS HOLD\n";
        return 78;
    }
    return 0;
}

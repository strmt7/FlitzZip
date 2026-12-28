#include "packed_cold_measurement_model.hpp"

// Independent synthetic geometry controls. The paired placeholder is only
// an inert prices/records example, not a decodable structured codec frame.
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <span>
#include <string_view>

namespace {
namespace model = flitzzip::research::packed_cold_measure;
using model::Byte;
using model::Bytes;
using model::Fault;
using model::Hold;
using model::Price;
using model::require;
using model::Spec;
using model::View;

void number(Bytes& out, std::uint64_t v, unsigned width) {
    for (unsigned i = 0U; i < width; ++i) {
        out.push_back(static_cast<Byte>(v % 256U));
        v /= 256U;
    }
}
void ascii(Bytes& out, std::string_view text) {
    for (const char ch : text) {
        out.push_back(static_cast<Byte>(static_cast<unsigned char>(ch)));
    }
}
void entry(Bytes& out, const Spec& row, std::uint64_t flag, std::uint64_t offset, std::uint64_t stored,
           std::uint64_t count) {
    number(out, row.name.size(), 2U);
    ascii(out, row.name);
    number(out, flag, 1U);
    number(out, row.extent, 8U);
    number(out, offset, 8U);
    number(out, stored, 8U);
    number(out, row.crc, 4U);
    number(out, count, 4U);
}
void block(Bytes& out, std::uint64_t method, std::uint64_t fill, std::uint64_t logical, std::uint64_t stored) {
    number(out, method, 1U);
    number(out, fill, 1U);
    number(out, logical, 4U);
    number(out, 0U, 8U);
    number(out, stored, 4U);
}
void finish(Bytes& payload, Bytes& index, std::uint32_t version) {
    const auto offset = payload.size();
    payload.insert(payload.end(), index.begin(), index.end());
    ascii(payload, "SUZF");
    number(payload, version, 4U);
    number(payload, offset, 8U);
    number(payload, index.size(), 8U);
}
Bytes ordinary(std::span<const Spec> rows, bool first_fill) {
    Bytes payload;
    Bytes index;
    ascii(index, "SUZP");
    number(index, 1U, 4U);
    number(index, rows.size(), 4U);
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const auto body = model::generate(row);
        if (i == 0U && first_fill) {
            require(row.period == 1U, Fault::fixture);
            entry(index, row, 0U, payload.size(), 0U, 1U);
            block(index, 1U, std::to_integer<std::uint64_t>(body[0]), row.extent, 0U);
        } else {
            entry(index, row, 0U, payload.size(), body.size(), 1U);
            block(index, 0U, 0U, row.extent, body.size());
            payload.insert(payload.end(), body.begin(), body.end());
        }
    }
    finish(payload, index, 1U);
    return payload;
}
Bytes paired(std::span<const Spec> rows) {
    require(rows.size() == 3U, Fault::fixture);
    constexpr std::size_t stored_group = 2048U;
    Bytes payload(stored_group, Byte{0x42});
    const auto anchor = model::generate(rows[2]);
    payload.insert(payload.end(), anchor.begin(), anchor.end());
    Bytes index;
    ascii(index, "SUZP");
    number(index, 16U, 4U);
    number(index, rows.size(), 4U);
    entry(index, rows[0], 2U, 0U, stored_group, 1U);
    number(index, 0U, 4U);
    number(index, 0x12345678U, 4U);
    block(index, 14U, 0U, rows[0].extent + rows[1].extent, stored_group);
    entry(index, rows[1], 2U, 0U, stored_group, 0U);
    number(index, rows[0].extent, 4U);
    entry(index, rows[2], 0U, stored_group, anchor.size(), 1U);
    block(index, 0U, 0U, rows[2].extent, anchor.size());
    finish(payload, index, 16U);
    return payload;
}
template <class F> void refuses(F&& fn, Fault expected) {
    bool exact = false;
    try {
        fn();
    } catch (const Hold& e) {
        exact = e.why == expected;
    }
    require(exact, Fault::result);
}
struct Mutation {
    std::size_t at;
    Fault why;
};
std::size_t index_refusals(const Bytes& good, std::span<const Spec> rows) {
    constexpr std::size_t index = 34816U;
    constexpr Mutation mutations[]{
        {0U, Fault::framing},   {4U, Fault::version},   {8U, Fault::entry},     {12U, Fault::path},
        {14U, Fault::path},     {19U, Fault::entry},    {20U, Fault::entry},    {28U, Fault::entry},
        {36U, Fault::block},    {44U, Fault::crc},      {48U, Fault::group},    {52U, Fault::group},
        {62U, Fault::group},    {66U, Fault::block},    {74U, Fault::block},    {78U, Fault::path},
        {94U, Fault::group},    {102U, Fault::group},   {110U, Fault::crc},     {114U, Fault::group},
        {118U, Fault::group},   {138U, Fault::entry},   {164U, Fault::block},   {176U, Fault::block},
        {180U, Fault::framing}, {184U, Fault::version}, {188U, Fault::framing}, {196U, Fault::framing},
    };
    for (const auto& m : mutations) {
        auto bad = good;
        bad[index + m.at] ^= Byte{1};
        refuses([&] { (void)model::price_archive(bad, rows); }, m.why);
    }
    auto bad_method = good;
    bad_method[index + 60U] = Byte{1};
    refuses([&] { (void)model::price_archive(bad_method, rows); }, Fault::block);
    auto trailing = good;
    trailing.push_back(Byte{0});
    refuses([&] { (void)model::price_archive(trailing, rows); }, Fault::framing);
    refuses([&] { (void)model::price_archive(View(good).first(23U), rows); }, Fault::extent);
    // Group CRC is a normal-restore predicate, not a price parser predicate.
    auto altered_group_crc = good;
    altered_group_crc[index + 56U] ^= Byte{1};
    require(model::price_archive(altered_group_crc, rows) == model::price_archive(good, rows), Fault::result);
    return std::size(mutations) + 3U;
}
std::size_t profile_controls(const Price& u, const Price& p) {
    for (std::size_t arm = 2U; arm < 5U; ++arm) {
        model::require_profile_price(u, p, arm, true, false);
        model::require_profile_price(u, u, arm, true, true);
        model::require_profile_price(u, u, arm, false, true);
    }
    refuses([&] { model::require_profile_price(u, p, 2U, false, false); }, Fault::budget);
    refuses([&] { model::require_profile_price(u, u, 2U, true, false); }, Fault::budget);
    auto over = p;
    over.cold = u.cold + 1U;
    refuses([&] { model::require_profile_price(u, over, 2U, true, false); }, Fault::budget);
    over = p;
    over.decoded = model::max_role + 1U;
    refuses([&] { model::require_profile_price(u, over, 4U, true, false); }, Fault::budget);
    return 4U;
}
}  // namespace

int main() {
    try {
        std::size_t roles = 0U;
        std::uint64_t logical = 0U;
        for (std::size_t i = 0U; i < model::cohort_count; ++i) {
            const auto rows = model::cohort(i);
            const auto extent = model::fixture_geometry(rows);
            require(extent == model::cohort_logical[i], Fault::fixture);
            logical += extent;
            roles += rows.size();
            for (const auto& row : rows) {
                require(model::generate(row).size() == row.extent, Fault::fixture);
            }
        }
        require(roles == model::total_roles && logical == model::total_logical, Fault::fixture);
        const auto rows = model::cohort(0U);
        const auto raw = ordinary(rows, false);
        const auto group = paired(rows);
        const auto u = model::price_archive(raw, rows);
        const auto p = model::price_archive(group, rows);
        require(u == Price{65536U, 186U, 0U, 65746U, 66166U, 32978U, 32768U, 0U, 1U}, Fault::result);
        require(p == Price{34816U, 180U, 2U, 35020U, 37482U, 32974U, 32768U, 1U, 16U}, Fault::result);
        const auto fill_rows = model::cohort(4U);
        const auto fill = model::price_archive(ordinary(fill_rows, true), fill_rows);
        require(fill.payload == 23U * 4096U && fill.index == 12U + 24U * 60U &&
                    fill.complete == fill.payload + fill.index + 24U &&
                    fill.cold == fill.payload + 24U * (fill.index + 24U) && fill.decoded == 4096U && fill.groups == 0U,
                Fault::result);
        const auto refused = index_refusals(group, rows) + profile_controls(u, p);
        require(refused == 35U, Fault::result);
        std::cout << "ZIP_PACKED_COLD_MEASURE_MODEL state=PASS cohorts=8 roles=86 logical=1167360 "
                     "price_shapes=3 profile_controls=9 refused=35 group_crc_scope=1 product=0\n";
        return 0;
    } catch (const Hold& e) {
        std::cout << "ZIP_PACKED_COLD_MEASURE_MODEL state=HOLD reason=" << static_cast<unsigned>(e.why) << '\n';
        return 78;
    } catch (...) {
        std::cout << "ZIP_PACKED_COLD_MEASURE_MODEL state=HOLD reason=0\n";
        return 78;
    }
}

#pragma once
// Test-only mathematical oracle. Does not include the primary encoder or
// decoder and does not use any legacy rANS implementation. Sorted quota
// elimination and direct symbol scans differ from the selected mechanisms.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzzip::research::rans_inverse_oracle {
using Byte = std::byte;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
struct Options {
    unsigned precision{}, context{}, shift{};
};
struct Symbol {
    std::uint32_t value{}, frequency{};
};
using Model = std::vector<Symbol>;
using Models = std::vector<Model>;
inline constexpr std::uint64_t lower = UINT64_C(8388608);
inline constexpr std::uint64_t upper = UINT64_C(2147483648);
inline void check(bool valid) {
    if (!valid)
        throw std::runtime_error("independent rANS oracle");
}
inline std::uint32_t value(Byte byte) {
    return std::to_integer<std::uint32_t>(byte);
}
inline void check_options(Options o) {
    check(o.precision >= 8U && o.precision <= 16U && o.context <= 8U && o.shift >= 8U && o.shift <= 12U);
}
inline void put(Bytes& out, std::uint64_t v, unsigned bytes) {
    check(bytes >= 1U && bytes <= 4U && v < (UINT64_C(1) << (8U * bytes)));
    for (unsigned i = 0U; i < bytes; ++i) {
        out.push_back(static_cast<Byte>(v % 256U));
        v /= 256U;
    }
}
inline std::uint64_t take(View wire, std::size_t& cursor, unsigned bytes) {
    check(bytes >= 1U && bytes <= 4U && cursor <= wire.size() && bytes <= wire.size() - cursor);
    std::uint64_t result = 0U, weight = 1U;
    for (unsigned i = 0U; i < bytes; ++i) {
        result += weight * value(wire[cursor++]);
        weight *= 256U;
    }
    return result;
}
inline Model normalized(const std::array<std::uint32_t, 256U>& counts, std::uint32_t target) {
    struct Quota {
        std::uint32_t symbol, count, frequency;
        std::uint64_t residue;
    };
    std::vector<Quota> population;
    std::uint64_t remaining_count = 0U;
    for (std::size_t i = 0U; i < counts.size(); ++i) {
        if (counts[i] != 0U) {
            population.push_back({static_cast<std::uint32_t>(i), counts[i], 0U, 0U});
            remaining_count += counts[i];
        }
    }
    if (population.empty())
        return {};
    check(remaining_count <= 65536U);
    std::sort(population.begin(), population.end(), [](const Quota& a, const Quota& b) {
        return a.count != b.count ? a.count < b.count : a.symbol < b.symbol;
    });
    // Independent one-smallest-at-a-time subunit quota fixation.
    // Fixing a subunit quota can only decrease the remaining mass/count ratio.
    std::size_t first = 0U;
    auto mass = target;
    while (first < population.size() && std::uint64_t{population[first].count} * mass < remaining_count) {
        auto& q = population[first++];
        check(remaining_count > q.count && mass > 1U);
        q.frequency = 1U;
        remaining_count -= q.count;
        --mass;
    }
    check(first < population.size() && remaining_count > 0U);
    std::uint32_t allocated = 0U;
    std::vector<std::size_t> order;
    for (std::size_t i = first; i < population.size(); ++i) {
        auto& q = population[i];
        const auto numerator = std::uint64_t{q.count} * mass;
        const auto floor = numerator / remaining_count;
        check(floor > 0U && floor <= mass - allocated);
        q.frequency = static_cast<std::uint32_t>(floor);
        q.residue = numerator % remaining_count;
        allocated += q.frequency;
        order.push_back(i);
    }
    check(mass >= allocated && mass - allocated < order.size());
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        const auto& x = population[a];
        const auto& y = population[b];
        return x.residue != y.residue ? x.residue > y.residue : x.symbol < y.symbol;
    });
    for (std::size_t i = 0U; i < mass - allocated; ++i)
        ++population[order[i]].frequency;
    std::sort(population.begin(), population.end(), [](const Quota& a, const Quota& b) { return a.symbol < b.symbol; });
    Model result;
    std::uint32_t total = 0U;
    for (const auto& q : population) {
        check(q.frequency > 0U && q.frequency <= target - total);
        result.push_back({q.symbol, q.frequency});
        total += q.frequency;
    }
    check(total == target);
    return result;
}
inline Models models_for(View raw, Options o) {
    check_options(o);
    check(!raw.empty() && raw.size() <= 65536U);
    const auto context_count = std::size_t{1U} << o.context;
    const auto segment_bytes = std::size_t{1U} << o.shift;
    std::vector<std::array<std::uint32_t, 256U>> counts(context_count);
    for (std::size_t start = 0U; start < raw.size(); start += segment_bytes) {
        const auto end = (std::min)(start + segment_bytes, raw.size());
        std::uint32_t previous = 0U;
        for (auto i = start; i < end; ++i) {
            const auto context = static_cast<std::size_t>(previous >> (8U - o.context));
            previous = value(raw[i]);
            check(context < counts.size() && previous < 256U);
            ++counts[context][previous];
        }
    }
    Models result;
    for (const auto& row : counts)
        result.push_back(normalized(row, std::uint32_t{1U} << o.precision));
    return result;
}
inline void validate_rows(const Models& models, Options o) {
    const auto scale = std::uint32_t{1U} << o.precision;
    check(models.size() == (std::size_t{1U} << o.context));
    for (const auto& row : models) {
        if (row.empty())
            continue;
        check(row.size() <= 256U);
        std::uint32_t mass = 0U, prior = 0U;
        for (std::size_t i = 0U; i < row.size(); ++i) {
            const auto x = row[i];
            check(x.value < 256U && (i == 0U || x.value > prior) && x.frequency > 0U && x.frequency <= scale - mass);
            if (row.size() > 1U)
                check(x.frequency <= 65535U);
            mass += x.frequency;
            prior = x.value;
        }
        check(mass == scale);
    }
}
// Mathematical forward construction can also intentionally use a fixed valid
// but non-normalized model for the strict canonical-boundary control.
inline Bytes encode_with(View raw, Options o, const Models& models) {
    check_options(o);
    check(!raw.empty() && raw.size() <= 65536U);
    validate_rows(models, o);
    const auto scale = UINT64_C(1) << o.precision;
    const auto block = std::size_t{1U} << o.shift;
    Bytes streams;
    std::vector<std::size_t> boundaries{0U};
    for (std::size_t start = 0U; start < raw.size(); start += block) {
        const auto end = (std::min)(start + block, raw.size());
        std::uint64_t state = lower;
        Bytes spilled;
        for (auto i = end; i > start;) {
            --i;
            const auto previous = i == start ? 0U : value(raw[i - 1U]);
            const auto context = static_cast<std::size_t>(previous >> (8U - o.context));
            const auto symbol = value(raw[i]);
            std::uint64_t prefix = 0U, f = 0U;
            for (const auto item : models[context]) {
                if (item.value == symbol) {
                    f = item.frequency;
                    break;
                }
                prefix += item.frequency;
            }
            check(f > 0U);
            const auto threshold = (upper / scale) * f;
            unsigned removed = 0U;
            while (state >= threshold) {
                check(removed < 2U);
                spilled.push_back(static_cast<Byte>(state % 256U));
                state /= 256U;
                ++removed;
            }
            state = (state / f) * scale + (state % f) + prefix;
            check(state >= lower && state < upper);
        }
        put(streams, state, 4U);
        for (auto it = spilled.rbegin(); it != spilled.rend(); ++it)
            streams.push_back(*it);
        boundaries.push_back(streams.size());
    }
    Bytes wire;
    const auto present = static_cast<std::size_t>(
        std::count_if(models.begin(), models.end(), [](const Model& r) { return !r.empty(); }));
    check(present >= 1U && present <= models.size());
    put(wire, o.precision, 1U);
    put(wire, o.context, 1U);
    put(wire, o.shift, 1U);
    put(wire, present - 1U, 1U);
    for (std::size_t row = 0U; row < models.size(); ++row) {
        const auto& m = models[row];
        if (m.empty())
            continue;
        put(wire, row, 1U);
        put(wire, m.size() - 1U, 1U);
        for (auto item : m) {
            put(wire, item.value, 1U);
            if (m.size() > 1U)
                put(wire, item.frequency, 2U);
        }
    }
    for (auto offset : boundaries)
        put(wire, offset, 4U);
    wire.insert(wire.end(), streams.begin(), streams.end());
    return wire;
}
inline std::optional<Bytes> encode(View raw, Options o) {
    auto packet = encode_with(raw, o, models_for(raw, o));
    if (packet.size() >= raw.size())
        return std::nullopt;
    return packet;
}
// Independent direct symbol-scan inverse and parser; no cumulative lookup.
inline Bytes slow_decode(View wire, std::size_t logical) {
    check(logical > 0U && logical <= 65536U && wire.size() >= 19U && wire.size() < logical);
    std::size_t cursor = 0U;
    Options o{static_cast<unsigned>(take(wire, cursor, 1U)), static_cast<unsigned>(take(wire, cursor, 1U)),
              static_cast<unsigned>(take(wire, cursor, 1U))};
    check_options(o);
    const auto scale = std::uint32_t{1U} << o.precision;
    const auto block = std::size_t{1U} << o.shift;
    const auto blocks = 1U + (logical - 1U) / block;
    Models models(std::size_t{1U} << o.context);
    const auto count = static_cast<std::size_t>(take(wire, cursor, 1U)) + 1U;
    check(count <= models.size());
    std::size_t previous_row = 0U;
    for (std::size_t i = 0U; i < count; ++i) {
        const auto r = static_cast<std::size_t>(take(wire, cursor, 1U));
        check(r < models.size() && (i == 0U || r > previous_row));
        previous_row = r;
        const auto alphabet = static_cast<std::size_t>(take(wire, cursor, 1U)) + 1U;
        for (std::size_t k = 0U; k < alphabet; ++k) {
            const auto sym = static_cast<std::uint32_t>(take(wire, cursor, 1U));
            const auto freq = alphabet == 1U ? scale : static_cast<std::uint32_t>(take(wire, cursor, 2U));
            models[r].push_back({sym, freq});
        }
    }
    validate_rows(models, o);
    std::vector<std::size_t> offsets;
    for (std::size_t i = 0U; i <= blocks; ++i)
        offsets.push_back(static_cast<std::size_t>(take(wire, cursor, 4U)));
    const auto start = cursor;
    check(offsets.front() == 0U && offsets.back() == wire.size() - start);
    Bytes decoded;
    decoded.reserve(logical);
    std::vector<std::array<bool, 256U>> seen(models.size());
    for (std::size_t k = 0U; k < blocks; ++k) {
        const auto amount = (std::min)(block, logical - decoded.size());
        check(offsets[k] <= offsets[k + 1U] && offsets[k + 1U] <= wire.size() - start);
        const auto extent = offsets[k + 1U] - offsets[k];
        check(extent >= 4U && extent <= 4U + 2U * amount);
        const auto body = wire.subspan(start + offsets[k], extent);
        std::size_t pos = 0U;
        auto state = take(body, pos, 4U);
        check(state >= lower && state < upper);
        std::uint32_t previous = 0U;
        for (std::size_t i = 0U; i < amount; ++i) {
            const auto ctx = static_cast<std::size_t>(previous >> (8U - o.context));
            const auto slot = state % scale;
            std::uint64_t prefix = 0U, f = 0U;
            std::uint32_t symbol = 0U;
            for (const auto item : models[ctx]) {
                if (slot < prefix + item.frequency) {
                    symbol = item.value;
                    f = item.frequency;
                    break;
                }
                prefix += item.frequency;
            }
            check(f > 0U && slot >= prefix);
            state = f * (state / scale) + slot - prefix;
            unsigned moved = 0U;
            while (state < lower) {
                check(moved < 2U && pos < body.size());
                state = 256U * state + value(body[pos++]);
                ++moved;
            }
            check(state < upper);
            previous = symbol;
            seen[ctx][symbol] = true;
            decoded.push_back(static_cast<Byte>(symbol));
        }
        check(pos == body.size() && state == lower);
    }
    check(decoded.size() == logical);
    for (std::size_t r = 0U; r < models.size(); ++r)
        for (auto item : models[r])
            check(seen[r][item.value]);
    return decoded;
}
}  // namespace flitzzip::research::rans_inverse_oracle

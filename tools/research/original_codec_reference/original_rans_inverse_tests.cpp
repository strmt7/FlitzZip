// Original synthetic complete-frame inverse and independent oracle witness.
// No inherited decoder, archive/default path, metric corpus or native device.
#include "original_rans_reference.hpp"
#include "original_rans_decode.hpp"
#include "original_rans_inverse_oracle.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace {
namespace enc = flitzzip::research::rans_reference;
namespace dec = flitzzip::research::rans_decode_reference;
namespace oracle = flitzzip::research::rans_inverse_oracle;
using Byte = std::byte;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
using Fault = dec::Fault;
std::size_t checks = 0U, refused = 0U;
void check(bool good) {
    ++checks;
    if (!good) {
        (void)std::fprintf(stderr, "ZIP_ORIGINAL_RANS_INVERSE_HOLD check=%zu\n", checks);
        std::abort();
    }
}
constexpr std::array<std::size_t, 12U> lengths{256U,  4097U,  1024U,  1025U,  4096U, 4097U,
                                               4101U, 65536U, 65536U, 65536U, 1U,    4096U};
constexpr std::array<enc::Options, 12U> options{{{8U, 0U, 8U},
                                                 {16U, 8U, 12U},
                                                 {12U, 0U, 8U},
                                                 {8U, 8U, 8U},
                                                 {8U, 4U, 10U},
                                                 {16U, 0U, 12U},
                                                 {12U, 2U, 12U},
                                                 {16U, 8U, 12U},
                                                 {8U, 0U, 8U},
                                                 {8U, 0U, 12U},
                                                 {8U, 0U, 8U},
                                                 {12U, 0U, 10U}}};
constexpr std::array<std::uint64_t, 12U> identities{
    UINT64_C(0x53ffd663b1675b25), UINT64_C(0xd3262bd030a35b6e), UINT64_C(0x4d9c3ea89a593b25),
    UINT64_C(0x16b6cfe746548fdf), UINT64_C(0xdb25569b346b6325), UINT64_C(0xc4a9de448808c4a7),
    UINT64_C(0x5438f9223ab698dd), UINT64_C(0x1c9a7324d5942325), UINT64_C(0xf531a8bbe1e82325),
    UINT64_C(0x1ec0db407f352325), UINT64_C(0xaf63cc4c8601d15c), UINT64_C(0x36154054a08bc650)};
std::uint64_t identity(View raw) {
    std::uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (const auto b : raw) {
        h ^= std::to_integer<std::uint64_t>(b);
        h *= UINT64_C(0x100000001b3);
    }
    return h;
}
Bytes fixture(std::size_t row) {
    check(row < lengths.size());
    Bytes raw(lengths[row]);
    constexpr std::array<unsigned, 7U> tail{0U, 1U, 1U, 3U, 7U, 0U, 2U};
    std::uint32_t state = UINT32_C(0x5a17c9e3);
    for (std::size_t i = 0U; i < raw.size(); ++i) {
        unsigned value = 0U;
        switch (row) {
        case 0U:
            value = 42U;
            break;
        case 1U:
            value = 255U;
            break;
        case 2U:
        case 8U:
            value = static_cast<unsigned>(i % 2U);
            break;
        case 3U:
        case 7U:
            value = i % 2U == 0U ? 0U : 255U;
            break;
        case 4U:
            value = static_cast<unsigned>((i % 8U) * 16U);
            break;
        case 5U:
            value = i % 31U == 0U ? 1U + static_cast<unsigned>((i / 31U) % 7U) : 0U;
            break;
        case 6U:
            value = tail[i % tail.size()];
            break;
        case 9U:
            value = static_cast<unsigned>(i % 256U);
            break;
        case 10U:
            value = 17U;
            break;
        case 11U:
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            value = state & 255U;
            break;
        default:
            check(false);
        }
        raw[i] = static_cast<Byte>(value);
    }
    check(identity(raw) == identities[row]);
    return raw;
}
oracle::Options oracle_options(enc::Options o) {
    return {o.precision, o.context_bits, o.segment_shift};
}
void word(Bytes& wire, std::size_t position, std::uint32_t value, unsigned width = 4U) {
    check(width >= 1U && width <= 4U && position <= wire.size() && width <= wire.size() - position);
    for (unsigned i = 0U; i < width; ++i)
        wire[position + i] = static_cast<Byte>((value >> (8U * i)) & 255U);
}
std::uint32_t word_at(View wire, std::size_t position) {
    check(position <= wire.size() && wire.size() - position >= 4U);
    std::uint32_t value = 0U;
    for (unsigned i = 0U; i < 4U; ++i)
        value |= std::to_integer<std::uint32_t>(wire[position + i]) << (8U * i);
    return value;
}
Bytes bytes(std::initializer_list<unsigned> list) {
    Bytes out;
    for (const auto x : list) {
        check(x <= 255U);
        out.push_back(static_cast<Byte>(x));
    }
    return out;
}
void refuse(View wire, std::size_t n, Fault why, std::size_t budget = dec::named_bytes) {
    try {
        (void)dec::decode(wire, n, budget);
    } catch (const dec::Refusal& r) {
        check(r.why() == why);
        ++refused;
        return;
    }
    check(false);
}
void mutate(const Bytes& original, std::size_t n, std::size_t position, std::uint32_t replacement, unsigned width,
            Fault why) {
    auto copy = original;
    word(copy, position, replacement, width);
    refuse(copy, n, why);
}
struct Census {
    std::size_t models{}, symbols{}, segments{};
};
Census census(View raw, enc::Options o) {
    std::array<std::array<bool, 256U>, 256U> used{};
    const auto step = std::size_t{1U} << o.segment_shift;
    Census result{};
    for (std::size_t start = 0U; start < raw.size(); start += step) {
        const auto end = (std::min)(start + step, raw.size());
        unsigned previous = 0U;
        for (auto i = start; i < end; ++i) {
            const auto context = previous >> (8U - o.context_bits);
            previous = std::to_integer<unsigned>(raw[i]);
            used[context][previous] = true;
        }
        ++result.segments;
    }
    for (const auto& row : used) {
        const auto count = static_cast<std::size_t>(std::count(row.begin(), row.end(), true));
        result.symbols += count;
        result.models += static_cast<std::size_t>(count > 0U);
    }
    return result;
}
void roundtrip(View raw, enc::Options o, const Bytes& wire) {
    const auto chosen = dec::decode(wire, raw.size(), dec::named_bytes);
    const auto independent = oracle::slow_decode(wire, raw.size());
    const auto expected = census(raw, o);
    check(std::ranges::equal(chosen.logical, raw) && std::ranges::equal(independent, raw));
    check(chosen.options == dec::Options{o.precision, o.context_bits, o.segment_shift} &&
          chosen.work.models == expected.models && chosen.work.modeled_symbols == expected.symbols &&
          chosen.work.observed_symbols == expected.symbols && chosen.work.segments == expected.segments &&
          chosen.work.symbols == raw.size() && chosen.work.renorm_bytes <= 2U * raw.size());
    check(wire.size() >= 4U * expected.segments + chosen.work.renorm_bytes);
}
void normalization_controls() {
    // Independent one-at-a-time quotas and original wave quotas must agree,
    // including the exact symbol-order remainder tie and a second fixation.
    const auto compare = [](const enc::Row& raw, unsigned precision, const enc::Row& expected) {
        const auto actual = enc::normalize(raw, precision);
        const auto independent = oracle::normalized(raw, std::uint32_t{1U} << precision);
        enc::Row rebuilt{};
        for (const auto item : independent) {
            check(item.value < 256U && rebuilt[item.value] == 0U);
            rebuilt[item.value] = item.frequency;
        }
        check(actual == expected && rebuilt == expected);
    };
    enc::Row counts{}, expected{};
    counts[2] = 1U;
    counts[7] = 1U;
    counts[9] = 1U;
    expected[2] = 86U;
    expected[7] = 85U;
    expected[9] = 85U;
    compare(counts, 8U, expected);
    counts = {};
    expected = {};
    counts[0] = 1U;
    counts[1] = 4U;
    counts[2] = 5U;
    counts[3] = 1014U;
    expected[0] = 1U;
    expected[1] = 1U;
    expected[2] = 1U;
    expected[3] = 253U;
    compare(counts, 8U, expected);
    counts = {};
    expected = {};
    counts[255] = 65536U;
    expected[255] = 65536U;
    compare(counts, 16U, expected);
    counts.fill(1U);
    counts[0] = 65000U;
    expected.fill(1U);
    compare(counts, 8U, expected);
}
void directed(const std::array<std::optional<Bytes>, 12U>& frames) {
    check(frames[0] && frames[1] && frames[2]);
    const auto& one = *frames[0];
    const auto& two = *frames[1];
    const auto& binary = *frames[2];
    const auto hand = bytes({8U, 0U, 8U, 0U, 0U, 0U, 42U, 0U, 0U, 0U, 0U, 4U, 0U, 0U, 0U, 0U, 0U, 128U, 0U});
    check(one == hand && two.size() == 30U && binary.size() > 32U && word_at(binary, 28U) == binary.size() - 32U);
    refuse(one, 256U, Fault::budget, dec::named_bytes - 1U);
    refuse(one, 0U, Fault::extent);
    refuse(one, 65537U, Fault::extent);
    refuse(View(one).first(18U), 256U, Fault::extent);
    refuse(one, 19U, Fault::extent);
    mutate(one, 256U, 0U, 7U, 1U, Fault::header_options);
    mutate(one, 256U, 0U, 17U, 1U, Fault::header_options);
    mutate(one, 256U, 1U, 9U, 1U, Fault::header_options);
    mutate(one, 256U, 2U, 7U, 1U, Fault::header_options);
    mutate(one, 256U, 2U, 13U, 1U, Fault::header_options);
    mutate(one, 256U, 3U, 1U, 1U, Fault::model_inventory);
    mutate(one, 256U, 4U, 1U, 1U, Fault::row_order);
    mutate(two, 4097U, 7U, 0U, 1U, Fault::row_order);
    {
        auto reverse = two;
        word(reverse, 4U, 255U, 1U);
        word(reverse, 7U, 0U, 1U);
        refuse(reverse, 4097U, Fault::row_order);
    }
    mutate(binary, 1024U, 9U, 0U, 1U, Fault::symbol_order);
    {
        auto reverse = binary;
        word(reverse, 6U, 1U, 1U);
        word(reverse, 9U, 0U, 1U);
        refuse(reverse, 1024U, Fault::symbol_order);
    }
    mutate(binary, 1024U, 7U, 0U, 2U, Fault::frequency);
    mutate(binary, 1024U, 10U, 2047U, 2U, Fault::mass);
    mutate(binary, 1024U, 10U, 2049U, 2U, Fault::mass);
    {
        auto cut = bytes({8U, 8U, 8U, 5U});
        for (unsigned i = 0U; i < 5U; ++i) {
            cut.push_back(static_cast<Byte>(i));
            cut.push_back(Byte{0U});
            cut.push_back(Byte{0U});
        }
        refuse(cut, 256U, Fault::model_extent);
    }
    refuse(one, 4097U, Fault::offset_extent);
    mutate(one, 256U, 7U, 1U, 4U, Fault::offset_geometry);
    mutate(one, 256U, 11U, 3U, 4U, Fault::offset_geometry);
    mutate(two, 4097U, 14U, 3U, 4U, Fault::offset_geometry);
    mutate(two, 4097U, 14U, 9U, 4U, Fault::offset_geometry);
    {
        auto long_tail = two;
        long_tail.insert(long_tail.end(), 3U, Byte{0U});
        word(long_tail, 18U, 11U);
        refuse(long_tail, 4097U, Fault::offset_geometry);
    }
    mutate(one, 256U, 15U, dec::state_lower - 1U, 4U, Fault::initial_state);
    mutate(one, 256U, 15U, UINT32_C(2147483648), 4U, Fault::initial_state);
    {
        auto missing = one;
        word(missing, 1U, 1U, 1U);
        word(missing, 6U, 255U, 1U);
        refuse(missing, 256U, Fault::context);
    }
    {
        auto short_stream = binary;
        short_stream.pop_back();
        word(short_stream, 28U, word_at(binary, 28U) - 1U);
        refuse(short_stream, 1024U, Fault::stream);
    }
    mutate(one, 256U, 15U, dec::state_lower + 1U, 4U, Fault::terminal);
    {
        auto extra = one;
        extra.push_back(Byte{0U});
        word(extra, 11U, 5U);
        refuse(extra, 256U, Fault::terminal);
    }
    const auto unused_row =
        bytes({8U, 1U, 8U, 1U, 0U, 0U, 0U, 1U, 0U, 128U, 0U, 0U, 0U, 0U, 4U, 0U, 0U, 0U, 0U, 0U, 128U, 0U});
    refuse(unused_row, 256U, Fault::inventory);
    const Bytes zeros(256U, Byte{0U});
    const auto unused_symbol = oracle::encode_with(zeros, {8U, 0U, 8U}, oracle::Models{{{0U, 128U}, {1U, 128U}}});
    refuse(unused_symbol, 256U, Fault::inventory);
    Bytes alternate(256U);
    for (std::size_t i = 0U; i < alternate.size(); ++i)
        alternate[i] = static_cast<Byte>(i % 2U);
    const auto noncanonical = oracle::encode_with(alternate, {8U, 0U, 8U}, oracle::Models{{{0U, 64U}, {1U, 192U}}});
    roundtrip(alternate, {8U, 0U, 8U}, noncanonical);
    const auto canonical = enc::encode(alternate, {8U, 0U, 8U}, alternate.size());
    check(canonical && *canonical != noncanonical);
    // A changed but valid singleton is *not* corruption detection or authority.
    auto changed = one;
    changed[6] = Byte{43U};
    const Bytes different(256U, Byte{43U});
    roundtrip(different, options[0], changed);
    const auto changed_canonical = enc::encode(different, options[0], different.size());
    check(changed_canonical && *changed_canonical == changed && changed != one);
}
}  // namespace
int main() {
    std::array<Bytes, 12U> inputs;
    std::array<std::optional<Bytes>, 12U> frames;
    std::size_t offered = 0U, logical = 0U;
    for (std::size_t i = 0U; i < inputs.size(); ++i) {
        inputs[i] = fixture(i);
        logical += inputs[i].size();
    }
    check(logical == 219401U);
    for (std::size_t i = 0U; i < inputs.size(); ++i) {
        const auto& raw = inputs[i];
        const auto o = options[i];
        check(identity(raw) == identities[i]);
        frames[i] = enc::encode(raw, o, raw.size());
        const auto independent = oracle::encode(raw, oracle_options(o));
        check(frames[i] == independent);
        if (frames[i]) {
            roundtrip(raw, o, *frames[i]);
            ++offered;
        }
        check(identity(raw) == identities[i] && raw == fixture(i));
    }
    normalization_controls();
    directed(frames);
    check(offered > 0U && offered < inputs.size() && refused == 34U);
    for (std::size_t i = 0U; i < inputs.size(); ++i)
        check(identity(inputs[i]) == identities[i]);
    (void)std::printf("ZIP_ORIGINAL_RANS_INVERSE_OK fixtures=12 logical_identity=%zu offered=%zu nooffer=%zu "
                      "typed_refusals=%zu checks=%zu normalization_cases=4 noncanonical_structural=1 valid_altered=1 "
                      "oracle_complete=YES source_identity_repeat=YES legacy_decoder=NO "
                      "metric=NO archive_default=NO native=NO authority=NO\n",
                      logical, offered, inputs.size() - offered, refused, checks);
}

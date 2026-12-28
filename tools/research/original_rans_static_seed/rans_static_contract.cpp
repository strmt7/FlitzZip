// Original separate static API synthetic contract, same fixed twelve
// authored identities as the qualified structural inverse. No legacy path.
#include "rans_static_api.hpp"
#include "../original_codec_reference/original_rans_reference.hpp"
#include "../original_codec_reference/original_rans_inverse_oracle.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

namespace {
namespace api = flitzzip::research::rans_static;
namespace writer = flitzzip::research::rans_reference;
namespace oracle = flitzzip::research::rans_inverse_oracle;
using api::Byte;
using api::Bytes;
using api::Kind;
using api::Options;
using api::Output;
using api::Policy;
using api::Status;
using api::View;
constexpr Byte sentinel{0xa5U};
std::size_t checks = 0U, refused = 0U, restores = 0U;
void check(bool good) {
    ++checks;
    if (!good) {
        (void)std::fprintf(stderr, "ZIP_ORIGINAL_RANS_STATIC_HOLD check=%zu\n", checks);
        std::abort();
    }
}
constexpr std::array<std::size_t, 12U> lengths{256U,  4097U,  1024U,  1025U,  4096U, 4097U,
                                               4101U, 65536U, 65536U, 65536U, 1U,    4096U};
constexpr std::array<api::Options, 12U> options{{{8U, 0U, 8U},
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

writer::Options writer_options(Options o) {
    return {o.precision, o.context_bits, o.segment_shift};
}
oracle::Options oracle_options(Options o) {
    return {o.precision, o.context_bits, o.segment_shift};
}
void refused_result(const api::Encoded& result, Status expected) {
    check(result.status == expected && result.kind == Kind::none && result.logical == 0U &&
          result.options == Options{} && result.payload.empty());
    ++refused;
}
void restore_refusal(Kind kind, View body, Options o, std::size_t n, std::size_t output_size, Status expected) {
    Bytes out(output_size + 2U, sentinel);
    check(api::restore(kind, body, o, n, Output(out).subspan(1U, output_size)) == expected &&
          std::ranges::all_of(out, [](Byte b) { return b == sentinel; }));
    ++refused;
}
void restore_exact(Kind kind, View body, Options o, View wanted) {
    Bytes out(wanted.size() + 2U, sentinel);
    check(api::restore(kind, body, o, wanted.size(), Output(out).subspan(1U, wanted.size())) == Status::restored &&
          out.front() == sentinel && out.back() == sentinel &&
          std::ranges::equal(View(out).subspan(1U, wanted.size()), wanted));
    ++restores;
}
void directed() {
    const auto source = fixture(0U);
    const auto o = options[0];
    const auto encoded = api::encode(source, o, source.size(), Policy::raw_on_nooffer);
    check(encoded.status == Status::stored_rans && encoded.kind == Kind::rans && encoded.payload.size() == 19U);
    const auto& body = encoded.payload;
    const auto limited = api::encode(source, o, body.size(), Policy::rans_only);
    check(limited.status == Status::stored_rans && limited.payload == body);
    refused_result(api::encode(source, o, body.size() - 1U, Policy::rans_only), Status::no_offer);
    refused_result(api::encode(source, o, body.size() - 1U, Policy::raw_on_nooffer), Status::payload_quota);
    refused_result(api::encode({}, o, 1U, Policy::raw_on_nooffer), Status::extent);
    const Bytes oversize(api::max_logical + 1U, Byte{0U});
    refused_result(api::encode(oversize, o, 1U, Policy::raw_on_nooffer), Status::extent);
    refused_result(api::encode(source, {7U, 0U, 8U}, source.size(), Policy::raw_on_nooffer), Status::options);
    refused_result(api::encode(source, o, source.size(), static_cast<Policy>(255U)), Status::options);
    refused_result(api::encode(source, o, 0U, Policy::raw_on_nooffer), Status::payload_quota);
    refused_result(api::encode(source, o, api::max_logical + 1U, Policy::raw_on_nooffer), Status::payload_quota);
    restore_refusal(Kind::rans, body, o, 0U, 0U, Status::extent);
    restore_refusal(Kind::rans, body, o, api::max_logical + 1U, 1U, Status::extent);
    restore_refusal(Kind::rans, body, o, source.size(), source.size() - 1U, Status::extent);
    restore_refusal(Kind::none, body, o, source.size(), source.size(), Status::options);
    restore_refusal(Kind::rans, body, {16U, 0U, 8U}, source.size(), source.size(), Status::options);
    restore_refusal(Kind::rans, body, {8U, 9U, 8U}, source.size(), source.size(), Status::options);
    restore_refusal(Kind::raw, body, o, source.size(), source.size(), Status::extent);
    restore_refusal(Kind::raw, source, o, source.size(), source.size(), Status::noncanonical);
    restore_refusal(Kind::rans, source, o, source.size(), source.size(), Status::malformed);
    restore_refusal(Kind::rans, View(body).first(18U), o, source.size(), source.size(), Status::malformed);
    restore_refusal(Kind::rans, {}, o, source.size(), source.size(), Status::extent);
    auto malformed = body;
    malformed[15] = Byte{1U};
    restore_refusal(Kind::rans, malformed, o, source.size(), source.size(), Status::malformed);
    auto aliased = source;
    const auto unchanged = aliased;
    check(api::restore(Kind::raw, aliased, o, aliased.size(), aliased) == Status::overlap && aliased == unchanged);
    ++refused;
    Bytes alternate(256U);
    for (std::size_t i = 0U; i < alternate.size(); ++i)
        alternate[i] = static_cast<Byte>(i % 2U);
    const auto noncanonical = oracle::encode_with(alternate, {8U, 0U, 8U}, oracle::Models{{{0U, 64U}, {1U, 192U}}});
    restore_refusal(Kind::rans, noncanonical, o, alternate.size(), alternate.size(), Status::noncanonical);
    auto altered = body;
    altered[6] = Byte{43U};
    const Bytes different(256U, Byte{43U});
    restore_exact(Kind::rans, altered, o, different);
    check(different != source && identity(source) == identities[0]);
}
}  // namespace
int main() {
    std::array<Bytes, 12U> inputs;
    std::size_t logical = 0U, offered = 0U, raw = 0U, nooffer = 0U;
    for (std::size_t i = 0U; i < inputs.size(); ++i) {
        inputs[i] = fixture(i);
        logical += inputs[i].size();
    }
    check(logical == 219401U);
    for (std::size_t i = 0U; i < inputs.size(); ++i) {
        const auto& source = inputs[i];
        const auto o = options[i];
        const auto original = writer::encode(source, writer_options(o), source.size());
        const auto independent = oracle::encode(source, oracle_options(o));
        check(original == independent);
        const auto chosen = api::encode(source, o, source.size(), Policy::raw_on_nooffer);
        const auto strict = api::encode(source, o, source.size(), Policy::rans_only);
        check(chosen.logical == source.size() && chosen.options == o);
        if (original) {
            check(chosen.status == Status::stored_rans && chosen.kind == Kind::rans && chosen.payload == *original &&
                  strict.status == Status::stored_rans && strict.kind == Kind::rans && strict.options == o &&
                  strict.logical == source.size() && strict.payload == chosen.payload);
            ++offered;
            restore_exact(strict.kind, strict.payload, o, source);
        } else {
            check(chosen.status == Status::stored_raw && chosen.kind == Kind::raw && chosen.payload == source);
            ++raw;
            refused_result(strict, Status::no_offer);
            ++nooffer;
        }
        restore_exact(chosen.kind, chosen.payload, o, source);
        check(source == fixture(i));
    }
    directed();
    check(offered == 9U && raw == 3U && nooffer == 3U && restores == 22U && refused == 25U);
    for (std::size_t i = 0U; i < inputs.size(); ++i)
        check(identity(inputs[i]) == identities[i]);
    (void)std::printf("ZIP_ORIGINAL_RANS_STATIC_OK fixtures=12 logical_identity=%zu rans=%zu raw=%zu nooffer=%zu "
                      "restores=%zu typed_refusals=%zu checks=%zu canonical=YES valid_altered=1 "
                      "static_api=YES legacy=NO metric=NO archive_default=NO native=NO authority=NO\n",
                      logical, offered, raw, nooffer, restores, refused, checks);
}

// Original directed portable common block codec controls.
// Fixed invented fresh inputs and separate previously qualified wire KATs.
#include "block_codec_v1.hpp"
#include "block_codec_v1_wire.hpp"
#include "block_codec_v1_test_fixtures.hpp"
#include "cr_joint_literal_frame.hpp"
#include "cr_joint_tail_frame.hpp"
#include "cr_joint_residual_frame.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <source_location>
#include <string_view>
#include <utility>
#include <vector>

bool block_codec_public_consumer();
namespace {
namespace v = flitz::codec::v1;
namespace d = flitz::codec::v1::detail;
namespace td = flitz::codec::v1::test_data;
namespace sp = flitz::research::selected_phrase_dependencies::phrase;
namespace jl = flitz::research::cr_joint_literal_frame;
namespace jt = flitz::research::cr_joint_tail_frame;
namespace jr = flitz::research::cr_joint_residual_frame;
using v::Byte;
using v::Codec;
using v::Meta;
using v::Mutable;
using v::Status;
using v::View;
using v::Work;
using Bytes = std::vector<Byte>;
std::size_t checks = 0U, fixture = 0U, refused = 0U, full_reads = 0U, slice_reads = 0U;
void check(bool good, const std::source_location where = std::source_location::current()) {
    ++checks;
    if (!good) {
        std::cerr << "BLOCK_CODEC_CHECK fixture=" << fixture << " line=" << where.line() << " ordinal=" << checks
                  << '\n';
        std::abort();
    }
}
[[nodiscard]] bool equal(View a, View b) {
    return std::ranges::equal(a, b);
}
[[nodiscard]] bool filled(View b, Byte value) {
    return std::ranges::all_of(b, [&](Byte item) { return item == value; });
}
void refuse_encode(v::EncodeResult result, Status why, View output, View before) {
    check(result.status == why && result.meta == Meta{} && result.written == 0U && result.work == Work{} &&
          equal(output, before));
    ++refused;
}
void refuse_decode(View wire, Meta meta, std::size_t offset, std::size_t n, Status why, std::size_t budget,
                   const std::atomic_bool& stop) {
    Bytes out(n, Byte{0x5aU});
    check(v::decode(wire, meta, offset, out, budget, stop) == why && filled(out, Byte{0x5aU}));
    ++refused;
}
void full_and_slices(View packet, View source, Codec codec) {
    const auto parsed = v::inspect(packet);
    check(parsed.status == Status::ok && parsed.meta.codec == codec && parsed.meta.logical == source.size() &&
          parsed.meta.body == packet.size() - v::fixed && parsed.meta.digest == td::hash(source));
    const std::atomic_bool stop{false};
    Bytes out(source.size(), Byte{0xa5U});
    check(v::decode(packet, parsed.meta, 0U, out, v::decode_named, stop) == Status::ok && equal(out, source));
    ++full_reads;
    const auto split = source.size() == 1U ? 1U : source.size() / 2U;
    Bytes first(split, Byte{0x31U});
    check(v::decode(packet, parsed.meta, 0U, first, v::decode_named, stop) == Status::ok &&
          equal(first, source.first(split)));
    ++slice_reads;
    if (split != source.size()) {
        Bytes second(source.size() - split, Byte{0x42U});
        check(v::decode(packet, parsed.meta, split, second, v::decode_named, stop) == Status::ok &&
              equal(second, source.subspan(split)));
        ++slice_reads;
    }
}
void verify_work(const v::EncodeResult& answer, std::size_t n) {
    const auto& w = answer.work;
    constexpr std::array<std::uint32_t, 6U> mins{0U, 92U, 92U, 76U, 92U, 76U};
    const auto offered = [&](unsigned i) { return (w.offered_mask & (1U << i)) != 0U; };
    check(w.complete_price[0] == n + v::fixed && (w.attempted_mask & 1U) == 0U && (w.offered_mask & 1U) != 0U &&
          (w.offered_mask & ~63U) == 0U);
    std::uint32_t expected_attempt = 0U;
    if (n <= 92U)
        check(w.plan == v::PlanState::small && w.phrases == 0U && w.graph_candidates == 0U &&
              w.graph_comparisons == 0U && w.graph_verified == 0U);
    else if (w.phrases == 0U)
        check(w.plan == v::PlanState::no_phrases);
    else {
        check(w.plan == v::PlanState::ready && w.phrases < 16384U);
        expected_attempt = 2U | 4U;
        if (offered(2U))
            expected_attempt |= 8U | 16U;
        if (offered(3U))
            expected_attempt |= 32U;
    }
    check(w.attempted_mask == expected_attempt && (w.offered_mask & ~1U & ~expected_attempt) == 0U);
    std::array<std::pair<std::uint32_t, std::uint32_t>, 6U> ranked{};
    for (std::uint32_t i = 0U; i < ranked.size(); ++i) {
        const auto p = w.complete_price[i];
        if (i != 0U && offered(i)) {
            check(p >= v::fixed + mins[i] && p < w.complete_price[0]);
            if (i >= 3U)
                check(p < w.complete_price[i == 5U ? 3U : 2U]);
        } else if (i != 0U)
            check(p == 0U);
        ranked[i] = {p == 0U ? 0xffffffffU : p, i};
    }
    std::ranges::sort(ranked);
    check(static_cast<std::uint32_t>(answer.meta.codec) == ranked[0].second && answer.written == ranked[0].first &&
          answer.written <= n + v::fixed && w.graph_candidates <= static_cast<std::uint64_t>(n) * 256U &&
          w.graph_comparisons <= static_cast<std::uint64_t>(n) * 12288U && w.graph_verified <= 2147450880ULL &&
          w.direct_rank_queries <= w.phrases && w.linked_rank_steps <= 8U * w.phrases);
}
struct Totals {
    std::size_t logical{}, raw{}, selected{}, offers{}, attempts{}, raw_selected{}, compressed{};
    std::array<std::size_t, 6U> chosen{};
};
void fresh_case(std::size_t ordinal, Totals& totals) {
    fixture = ordinal + 1U;
    const auto& spec = td::fresh_specs[ordinal];
    const auto source = td::fresh(ordinal);
    check(source.size() == spec.size && td::hash_hex(source) == spec.source_sha);
    const auto raw = td::envelope(source, 0U, source);
    check(td::hash_hex(raw) == spec.raw_wire_sha && raw.size() == source.size() + v::fixed);
    const std::atomic_bool stop{false};
    Bytes a(raw.size(), Byte{0xa5U}), b(raw.size(), Byte{0x5aU});
    const auto one = v::encode(source, a, v::encode_named, stop);
    check(one.status == Status::ok && one.written >= v::fixed + 1U && one.written <= a.size());
    const auto two = v::encode(source, b, v::encode_named, stop);
    check(two.status == Status::ok && one.meta == two.meta && one.work == two.work && one.written == two.written);
    const auto wire = View{a}.first(one.written);
    check(equal(wire, View{b}.first(two.written)) && filled(View{a}.subspan(one.written), Byte{0xa5U}) &&
          filled(View{b}.subspan(two.written), Byte{0x5aU}));
    verify_work(one, source.size());
    const auto independent = td::envelope(source, static_cast<std::uint32_t>(one.meta.codec), wire.subspan(v::fixed));
    check(equal(wire, independent) && v::inspect(wire).meta == one.meta && td::hash_hex(source) == spec.source_sha);
    if (one.meta.codec == Codec::raw) {
        check(equal(wire, raw));
        ++totals.raw_selected;
    } else {
        check(one.written < raw.size());
        ++totals.compressed;
    }
    full_and_slices(wire, source, one.meta.codec);
    totals.logical += source.size();
    totals.raw += raw.size();
    totals.selected += one.written;
    ++totals.chosen[static_cast<std::uint32_t>(one.meta.codec)];
    for (unsigned i = 1U; i <= 5U; ++i) {
        totals.offers += (one.work.offered_mask & (1U << i)) != 0U ? 1U : 0U;
        totals.attempts += (one.work.attempted_mask & (1U << i)) != 0U ? 1U : 0U;
    }
    std::cout << "BLOCK_CODEC_FRESH ordinal=" << ordinal << " logical=" << source.size() << " written=" << one.written
              << " mode=" << static_cast<std::uint32_t>(one.meta.codec) << " attempts=" << one.work.attempted_mask
              << " offers=" << one.work.offered_mask << " phrases=" << one.work.phrases
              << " graph=" << one.work.graph_candidates << '/' << one.work.graph_comparisons << '/'
              << one.work.graph_verified << " rank=" << one.work.direct_rank_queries << '/'
              << one.work.linked_rank_steps << " prices=";
    for (auto p : one.work.complete_price)
        std::cout << p << ',';
    std::cout << " sha=" << td::hash_hex(wire) << '\n';
}
[[nodiscard]] sp::Plan prior_plan(const td::PriorInput& in) {
    sp::Plan p{};
    p.phrases.reserve(in.phrases.size());
    for (const auto& x : in.phrases)
        p.phrases.push_back({x.start, x.distance, x.length});
    p.raw_lane_price = in.price;
    const auto q = sp::pack_raw_lanes(in.source, p, {sp::kLaneRawMaximum + sizeof(sp::Lanes), in.source.size()});
    check(q[0] == in.control && q[1] == in.distance && q[2] == in.length && q[3] == in.literal);
    return p;
}
void prior_record(View source, Codec codec, View body, std::size_t expected_body, std::string_view sha) {
    check(body.size() == expected_body && td::hash_hex(body) == sha);
    const auto packet = td::envelope(source, static_cast<std::uint32_t>(codec), body);
    full_and_slices(packet, source, codec);
    auto corrupt = packet;
    corrupt.back() ^= Byte{1U};
    td::fix_both_crc(corrupt);
    const auto parsed = v::inspect(corrupt);
    check(parsed.status == Status::ok);
    refuse_decode(corrupt, parsed.meta, 0U, 1U, Status::codec_failed, v::decode_named, std::atomic_bool{false});
    std::cout << "BLOCK_CODEC_PRIOR mode=" << static_cast<std::uint32_t>(codec) << " logical=" << source.size()
              << " body=" << body.size() << " wire_sha=" << td::hash_hex(packet) << '\n';
}
void prior_js() {
    fixture = 20U;
    const Bytes source(65536U, Byte{'A'});
    const auto body = td::prior_js_body();
    check(td::hash_hex(source) == "156c38442089c1323d3e3ba549a6ac24341c47e8b6367bec4740c9b8c865826e");
    check(td::hash_hex(td::envelope(source, 1U, body)) ==
          "eb4328f532f2870b25d5ec138b9f89b8509891590d63fa658444e24c2df66d7d");
    prior_record(source, Codec::js, body, 103U, "2ffdb56b19a4bd98844ef23a02bbfdc0368064ce9cae30abfa5cae4c2a2f4648");
}
void prior_tail() {
    fixture = 21U;
    const auto in = td::prior_input(0U);
    const auto p = prior_plan(in);
    check(p.raw_lane_price == 1371U);
    const auto n = in.source.size();
    const auto a = jl::encode_phrase(in.source, p, n, {jl::named, n, n, n});
    check(a.has_value());
    prior_record(in.source, Codec::jl, a->body, 228U,
                 "055549798f086daadc693dbf78a86e3b33de557dcebd20a5c73b57f295a11d65");
    const auto b = jt::transcode(in.source, p, a->body, a->body.size() + v::fixed, {jt::named, n, n, n});
    check(b.has_value());
    prior_record(in.source, Codec::jt, b->body, 207U,
                 "cbc5fc61c146b705ef9b83ed897bc82214eb140e47405a3a7feccd3ce0aa5dd3");
    const auto c = jr::encode_phrase(in.source, p, b->body, b->body.size() + v::fixed, {jr::named, n, n, n});
    check(c.has_value() && c->work.variant == jr::Variant::tail);
    prior_record(in.source, Codec::jr_tail, c->body, 194U,
                 "6c6723d95cbcb21b9d50170e51f0e6e9ea37833296fad6c10547ede4b0a4e576");
}
void prior_literal() {
    fixture = 22U;
    const auto in = td::prior_input(1U);
    const auto p = prior_plan(in);
    check(p.raw_lane_price == 6687U);
    const auto n = in.source.size();
    const auto a = jl::encode_phrase(in.source, p, n, {jl::named, n, n, n});
    check(a.has_value());
    prior_record(in.source, Codec::jl, a->body, 564U,
                 "4c97252e9f2eec9f13911529ba7834b64830a8915f125fa8888bfc2f8e171e3b");
    const auto b = jr::encode_phrase(in.source, p, a->body, a->body.size() + v::fixed, {jr::named, n, n, n});
    check(b.has_value() && b->work.variant == jr::Variant::literal);
    prior_record(in.source, Codec::jr_literal, b->body, 562U,
                 "7b0b22047da5b7bcdabb4b498688fcb6757d95a0b1684985c6db3579b339ca98");
}
struct OuterControl {
    std::string_view id;
    std::size_t size;
    Status status;
    std::string_view sha;
};
constexpr std::array<OuterControl, 35U> outer_controls{
    {{"TRUNC_FIXED", 64U, Status::extent, "0f543688c2120b4c3c66869494b001ae2f8aa260c86ace3be505a21f88453e8f"},
     {"OVER_MAX", 65601U, Status::extent, "0da6e2fa3b117ce601e3f8bf96a2f2bf6a9f9677a34727eecb145b9cffa04024"},
     {"MAGIC", 4161U, Status::magic, "69dcc1540325cf023c887c4f378b10f295ee615daca82fcfa4f4eb5f1bf9130f"},
     {"HEADER_CRC", 4161U, Status::header_crc, "b0f0534e475d69c5b241027b0f66285ac128e0b0445d48486d7ada50deabd073"},
     {"ZERO_LOGICAL", 4161U, Status::identity, "0f9e96550bda9ac69edc7e747a8982bc86ccc5af645e8bfbc36052761edf62ae"},
     {"OVER_LOGICAL", 4161U, Status::identity, "7e4f58d016466fe8020e30358b0167130246f620832156e4e015976cb2189dca"},
     {"RESERVED", 4161U, Status::identity, "3685016cbdbb52496a00ed88535961ffee4755408b63ef2c12a2eaee923c9ec1"},
     {"UNKNOWN_MODE", 4161U, Status::codec, "88c1b0847aa8b9cdc7d7c261daadc29d84e33f4a67d010866713e2a4d8373593"},
     {"MODE_MAX", 4161U, Status::codec, "6965f179422a7626d336b902030f794389d15e5d51b0a4a1da7c826a045d9162"},
     {"LENGTH_MISMATCH", 4161U, Status::body_extent,
      "b49fdb744405ddfd29d6a3c11d7772e6aec88cf8e82f90c9fbd0191b370b42da"},
     {"RAW_LOGICAL_MISMATCH", 4161U, Status::body_extent,
      "cd3a40c3e0afc15aa1d556205c805824f0cc20137858630b401965f3d7628e70"},
     {"RAW_BODY_EXTRA", 4162U, Status::body_extent, "5b63ee09fae7b4d32dc0d5fc019c67b014a8cd0f66f63eaa4d2e1f7c6c44f4fe"},
     {"RAW_BODY_SHORT", 4160U, Status::body_extent, "12e1bd5f2c9a1b0687af2862037b77959140fdea13e7ed8781635daf79afc773"},
     {"BODY_CRC", 4161U, Status::body_crc, "0cbec10b164d5576f46f0ebe1155b50cf4d5a98932008f8e7082b23a292fc6d5"},
     {"COMP_EQUAL_RAW", 4161U, Status::body_extent, "4d478aed66631232d5de0043758e229b94c54d8e2a2a6303a88a633378a176f1"},
     {"INNER_MIN_1", 156U, Status::ok, "13fd66dc1e4cf9c2eea44afbfc47a42646a8276b8b0ef1bd795633e0a83a3cdf"},
     {"INNER_SHORT_1", 155U, Status::body_extent, "82c2551a6e90be3929ea84e92ce3e26321d94ed434ac4388e8f2e6b21d978c94"},
     {"INNER_CROSS_1", 156U, Status::body_magic, "deac383ef192509f730bf4ba86f0617791a4cc1a7cff6dd37cabaad6b37481da"},
     {"INNER_N_1", 156U, Status::identity, "9677e15b66108bc8c8a99a3992190f7dc007d2f76798d9f4131e7972630b626b"},
     {"INNER_MIN_2", 156U, Status::ok, "bb8831857dd2ee5ae1bb2e58f0be12cbb11de9513924d05b6aaa96c15eec157c"},
     {"INNER_SHORT_2", 155U, Status::body_extent, "c56f2464b5a6b4f272f4006944587a14d845bd87d047181a82afa9cfeb7a7f64"},
     {"INNER_CROSS_2", 156U, Status::body_magic, "412bd30758eb8f4eede756ea961858a6617889e0ab6a08b8a35a5c8bcf84a363"},
     {"INNER_N_2", 156U, Status::identity, "cf288803e221a3bcb7c083912fa494fa856632fac40f950f77c7b4b5e6320f4e"},
     {"INNER_MIN_3", 140U, Status::ok, "be1222d5bc220deb15b7e6effae553992c1c53724085f3c5c24cb6c986b50b3d"},
     {"INNER_SHORT_3", 139U, Status::body_extent, "de9055f619d2c11ffd6a5a9ff61557a603bd2661fb6a2e76faf4a6db86a2ca87"},
     {"INNER_CROSS_3", 140U, Status::body_magic, "c4eeaaf4dd319ddfab48af6cf424803ca2c1979e15544d8683be9b61014b59b0"},
     {"INNER_N_3", 140U, Status::identity, "c720d825a74e4d2f16b517df435dd0eca6dd762bd0d986048d54567eda9fd3fc"},
     {"INNER_MIN_4", 156U, Status::ok, "8085336295a3c17904db59a0979091029c2477c0b933ac9f7cf3cff814bf1918"},
     {"INNER_SHORT_4", 155U, Status::body_extent, "7a579a3cb6aec27c9e01e4448f56501ec96952bb32024a81ac467f3bbb25cc5e"},
     {"INNER_CROSS_4", 156U, Status::body_magic, "9fea01126d58b8f8d1ff8514b24ba0bd8fb386ba4c34383424cf2289b809eed1"},
     {"INNER_N_4", 156U, Status::identity, "a1afb5351197f8d4f7bd2724dad6d0cacf76464fdcaf947d54842982d7e0f4fe"},
     {"INNER_MIN_5", 140U, Status::ok, "55f2d147688a4cc8ab3a1b1d0dd72526f02b17ae214f5d4e03b9a30c6dd8de47"},
     {"INNER_SHORT_5", 139U, Status::body_extent, "dc595ba065c38fdc16ecb9c55c495e310607091673e02e74c9357ddefed7ad03"},
     {"INNER_CROSS_5", 140U, Status::body_magic, "653d4e7defe687514b4e1682c871ae657a15747383d9d6f72a4213d165a325b8"},
     {"INNER_N_5", 140U, Status::identity, "0f32bdd957a10d9b7fad8f37ac0df43a307bd863df95dde9963f8ee61ee901f9"}}};
void outer_check(Bytes q, std::size_t& ordinal) {
    check(ordinal < outer_controls.size());
    const auto& wanted = outer_controls[ordinal++];
    check(q.size() == wanted.size && td::hash_hex(q) == wanted.sha);
    const auto actual = v::inspect(q);
    check(actual.status == wanted.status);
    const std::atomic_bool stop{false};
    if (wanted.status == Status::ok) {
        // Shape-only fake inner header: strictly no actual codec acceptance.
        refuse_decode(q, actual.meta, 0U, 1U, Status::codec_failed, v::decode_named, stop);
    } else {
        check(actual.meta == Meta{});
        refuse_decode(q, {}, 0U, 1U, wanted.status, v::decode_named, stop);
    }
}
void outer_fixed_controls(std::size_t& ordinal) {
    const auto source = td::fresh(4U);
    const auto base = td::envelope(source, 0U, source);
    auto q = base;
    q.resize(64U);
    outer_check(q, ordinal);
    outer_check(Bytes(65601U), ordinal);
    q = base;
    q[0] ^= Byte{1U};
    td::fix_header_crc(q);
    outer_check(q, ordinal);
    q = base;
    q[60] ^= Byte{1U};
    outer_check(q, ordinal);
    const std::array<std::pair<std::size_t, std::uint32_t>, 7U> words{
        {{8U, 0U}, {8U, 65537U}, {20U, 1U}, {16U, 6U}, {16U, 0xffffffffU}, {12U, 4096U}, {8U, 4098U}}};
    for (const auto& [at, value] : words) {
        q = base;
        td::little(q, at, value);
        td::fix_header_crc(q);
        outer_check(q, ordinal);
    }
    q = base;
    q.push_back(Byte{0U});
    outer_check(q, ordinal);
    q = base;
    q.pop_back();
    outer_check(q, ordinal);
    q = base;
    q[64] ^= Byte{1U};
    outer_check(q, ordinal);
    q = base;
    td::little(q, 16U, 1U);
    td::fix_header_crc(q);
    outer_check(q, ordinal);
}
void outer_inner_controls(std::size_t& ordinal) {
    constexpr std::array<std::string_view, 6U> tags{"", "FZCRJS01", "FZCRJL01", "FZCRJT01", "FZCRJR11", "FZCRJR21"};
    constexpr std::array<std::size_t, 6U> mins{0U, 92U, 92U, 76U, 92U, 76U};
    const Bytes source(256U, Byte{0x73U});
    auto fake = [&](std::uint32_t mode, std::size_t extent, std::string_view tag, std::uint32_t n) {
        Bytes b(extent);
        for (std::size_t i = 0U; i < tag.size(); ++i)
            b[i] = static_cast<Byte>(static_cast<unsigned char>(tag[i]));
        td::little(b, 8U, n);
        outer_check(td::envelope(source, mode, b), ordinal);
    };
    for (std::uint32_t i = 1U; i <= 5U; ++i) {
        fake(i, mins[i], tags[i], 256U);
        fake(i, mins[i] - 1U, tags[i], 256U);
        fake(i, mins[i], tags[i == 5U ? 1U : i + 1U], 256U);
        fake(i, mins[i], tags[i], 255U);
    }
}
void outer_tests() {
    fixture = 30U;
    std::size_t ordinal = 0U;
    outer_fixed_controls(ordinal);
    outer_inner_controls(ordinal);
    check(ordinal == outer_controls.size());
}
using PriceStatus = d::PriceStatus;
[[nodiscard]] d::Selection independent_selection(const std::array<std::uint32_t, 5U>& states,
                                                 const std::array<std::uint32_t, 6U>& prices) {
    constexpr std::array<std::uint32_t, 6U> mins{0U, 92U, 92U, 76U, 92U, 76U};
    const std::array<bool, 5U> allowed{true, true, states[1] == 2U, states[1] == 2U, states[2] == 2U};
    const std::array<std::size_t, 6U> parent{0U, 0U, 0U, 2U, 2U, 3U};
    std::array<PriceStatus, 5U> reason{};
    for (std::size_t i = 0U; i < states.size(); ++i) {
        const auto mode = i + 1U;
        const auto s = states[i], p = prices[mode];
        if (s > 2U || (s != 0U) != allowed[i])
            reason[i] = PriceStatus::dependency;
        else if (s != 2U && p != 0U)
            reason[i] = PriceStatus::price;
        else if (s == 2U && (p < 64U + mins[mode] || p >= prices[0]))
            reason[i] = PriceStatus::price;
        else if (s == 2U && mode >= 3U && p >= prices[parent[mode]])
            reason[i] = PriceStatus::strict;
    }
    for (auto e : reason)
        if (e != PriceStatus::ok)
            return {e};
    std::array<std::pair<std::uint32_t, std::uint32_t>, 6U> ordered{};
    for (std::uint32_t i = 0U; i < ordered.size(); ++i)
        ordered[i] = {prices[i] == 0U ? 0xffffffffU : prices[i], i};
    std::ranges::sort(ordered);
    return {PriceStatus::ok, static_cast<Codec>(ordered[0].second)};
}
void dag_exhaustive() {
    fixture = 40U;
    std::array<std::size_t, 6U> chosen{};
    std::size_t passed = 0U, failed = 0U, dependencies = 0U, strict = 0U;
    for (std::uint32_t k = 0U; k < 3125U; ++k) {
        auto z = k;
        std::array<std::uint32_t, 5U> states{};
        std::array<std::uint32_t, 6U> prices{};
        prices[0] = 264U;
        for (std::size_t i = 0U; i < states.size(); ++i) {
            const auto q = z % 5U;
            z /= 5U;
            states[i] = q < 2U ? q : 2U;
            prices[i + 1U] = q < 2U ? 0U : 164U + q;
        }
        const auto a = d::select_ready(200U, states, prices), b = independent_selection(states, prices);
        check(a.status == b.status && a.codec == b.codec);
        if (a.status == PriceStatus::ok) {
            ++passed;
            ++chosen[static_cast<std::uint32_t>(a.codec)];
        } else {
            ++failed;
            dependencies += a.status == PriceStatus::dependency ? 1U : 0U;
            strict += a.status == PriceStatus::strict ? 1U : 0U;
        }
    }
    check(passed == 72U && failed == 3053U && dependencies == 2169U && strict == 884U &&
          chosen == std::array<std::size_t, 6U>{1U, 26U, 6U, 19U, 14U, 6U});
}
void dag_controls() {
    struct Case {
        std::array<std::uint32_t, 5U> states;
        std::array<std::uint32_t, 6U> prices;
        PriceStatus status;
        Codec codec;
    };
    constexpr std::array<Case, 7U> cases{
        {{{2U, 1U, 0U, 0U, 0U}, {264U, 264U, 0U, 0U, 0U, 0U}, PriceStatus::price, Codec::raw},
         {{1U, 2U, 2U, 1U, 1U}, {264U, 0U, 178U, 178U, 0U, 0U}, PriceStatus::strict, Codec::raw},
         {{1U, 2U, 1U, 2U, 0U}, {264U, 0U, 178U, 0U, 178U, 0U}, PriceStatus::strict, Codec::raw},
         {{1U, 2U, 2U, 1U, 2U}, {264U, 0U, 178U, 177U, 0U, 177U}, PriceStatus::strict, Codec::raw},
         {{2U, 2U, 2U, 2U, 2U}, {264U, 166U, 178U, 166U, 167U, 165U}, PriceStatus::ok, Codec::jr_tail},
         {{2U, 2U, 2U, 2U, 2U}, {264U, 165U, 178U, 167U, 165U, 165U}, PriceStatus::ok, Codec::js},
         {{1U, 2U, 2U, 2U, 1U}, {264U, 0U, 178U, 166U, 166U, 0U}, PriceStatus::ok, Codec::jt}}};
    for (const auto& c : cases) {
        const auto a = d::select_ready(200U, c.states, c.prices), b = independent_selection(c.states, c.prices);
        check(a.status == c.status && b.status == c.status && a.codec == c.codec && b.codec == c.codec);
    }
    check(d::select_ready(92U, cases[0].states, cases[0].prices).status == PriceStatus::geometry);
    Work w{};
    w.complete_price[0] = 65U;
    w.offered_mask = 1U;
    w.plan = v::PlanState::small;
    check(d::select(1U, w).status == PriceStatus::ok);
    w.complete_price[1] = 64U;
    check(d::select(1U, w).status == PriceStatus::price);
    w.complete_price[1] = 0U;
    w.attempted_mask = 1U;
    check(d::select(1U, w).status == PriceStatus::geometry);
    w.attempted_mask = 0U;
    w.complete_price[0] = 264U;
    w.plan = v::PlanState::no_phrases;
    check(d::select(200U, w).status == PriceStatus::ok);
    w.plan = v::PlanState::ready;
    w.phrases = 1U;
    check(d::select(200U, w).status == PriceStatus::dependency);
    w.attempted_mask = 2U | 4U;
    w.offered_mask = 1U | 2U;
    w.complete_price[1] = 164U;
    check(d::select(200U, w).status == PriceStatus::ok && d::select(200U, w).codec == Codec::js);
    w.offered_mask |= 8U;
    check(d::select(200U, w).status == PriceStatus::dependency);
}
void finite_gate_controls() {
    fixture = 41U;
    for (auto required : {v::encode_named, v::decode_named}) {
        check(!d::budget(required - 1U, required));
        check(d::budget(required, required));
        check(d::budget(required + 1U, required));
        check(d::budget(v::maximum_named, required));
        check(!d::budget(v::maximum_named + 1U, required));
    }
    check(d::slice(1U, 0U, 1U) && !d::slice(1U, 1U, 1U) && d::slice(65536U, 0U, 65536U) &&
          d::slice(65536U, 65535U, 1U) && !d::slice(65536U, 65535U, 2U) && !d::slice(65536U, 0U, 0U) &&
          !d::slice(65536U, static_cast<std::size_t>(-1), 1U) && !d::slice(65537U, 0U, 1U));
    const d::Header header{};
    const Bytes source{Byte{1U}, Byte{2U}, Byte{3U}};
    Bytes dest(67U, Byte{0xf6U});
    check(d::publish(header, source, dest, []() noexcept { return true; }) == Status::cancelled &&
          filled(dest, Byte{0xf6U}));
    ++refused;
    check(d::publish(header, source, Mutable{dest}.first(66U), []() noexcept { return false; }) == Status::extent &&
          filled(dest, Byte{0xf6U}));
    ++refused;
    check(d::publish(header, source, dest, []() noexcept { return false; }) == Status::ok &&
          equal(View{dest}.first(64U), header) && equal(View{dest}.subspan(64U), source));
    Bytes out(2U, Byte{0x71U});
    check(d::publish_slice(source, 1U, out, []() noexcept { return true; }) == Status::cancelled &&
          filled(out, Byte{0x71U}));
    ++refused;
    check(d::publish_slice(source, 2U, out, []() noexcept { return false; }) == Status::extent &&
          filled(out, Byte{0x71U}));
    ++refused;
    check(d::publish_slice(source, 1U, out, []() noexcept { return false; }) == Status::ok &&
          equal(out, View{source}.subspan(1U)));
}
void encode_failures() {
    fixture = 50U;
    const auto source = td::fresh(4U);
    std::atomic_bool stop{false};
    const std::atomic_bool stopped{true};
    Bytes out(source.size() + v::fixed, Byte{0x37U});
    const auto before = out;
    refuse_encode(v::encode({}, out, v::encode_named, stop), Status::extent, out, before);
    const Bytes too_large(65537U);
    refuse_encode(v::encode(too_large, out, v::encode_named, stop), Status::extent, out, before);
    refuse_encode(v::encode(source, Mutable{out}.first(out.size() - 1U), v::encode_named, stop), Status::extent, out,
                  before);
    Bytes over(out.size() + 1U, Byte{0x37U});
    const auto over_before = over;
    refuse_encode(v::encode(source, over, v::encode_named, stop), Status::extent, over, over_before);
    refuse_encode(v::encode(source, out, v::encode_named - 1U, stop), Status::budget, out, before);
    refuse_encode(v::encode(source, out, v::maximum_named + 1U, stop), Status::budget, out, before);
    refuse_encode(v::encode(source, out, v::encode_named, stopped), Status::cancelled, out, before);
    Bytes alias_storage(source.size() + v::fixed, Byte{0x72U});
    std::ranges::copy(source, alias_storage.begin());
    const auto alias_before = alias_storage;
    refuse_encode(v::encode(View{alias_storage}.first(source.size()), alias_storage, v::encode_named, stop),
                  Status::alias, alias_storage, alias_before);
    const auto stop_bytes = std::as_bytes(std::span<const std::atomic_bool, 1U>{std::addressof(stop), 1U});
    refuse_encode(v::encode(stop_bytes, out, v::encode_named, stop), Status::alias, out, before);
    auto stop_output = std::as_writable_bytes(std::span<std::atomic_bool, 1U>{std::addressof(stop), 1U});
    const auto failure = v::encode(source, stop_output, v::encode_named, stop);
    check(failure.status == Status::alias && failure.meta == Meta{} && failure.work == Work{} &&
          failure.written == 0U && !stop.load(std::memory_order_seq_cst));
    ++refused;
    Bytes adjacent(66U, Byte{0x31U});
    adjacent[0] = Byte{0xd7U};
    const auto a = v::encode(View{adjacent}.first(1U), Mutable{adjacent}.subspan(1U), v::maximum_named, stop);
    check(a.status == Status::ok && a.written == 65U && adjacent[0] == Byte{0xd7U} &&
          equal(View{adjacent}.subspan(1U), td::envelope(View{adjacent}.first(1U), 0U, View{adjacent}.first(1U))));
}
void decode_failures() {
    fixture = 51U;
    const auto source = td::fresh(4U);
    const auto packet = td::envelope(source, 0U, source);
    const auto parsed = v::inspect(packet);
    check(parsed.status == Status::ok);
    std::atomic_bool stop{false};
    const std::atomic_bool stopped{true};
    refuse_decode(packet, parsed.meta, 0U, 1U, Status::budget, v::decode_named - 1U, stop);
    refuse_decode(packet, parsed.meta, 0U, 1U, Status::budget, v::maximum_named + 1U, stop);
    refuse_decode(packet, parsed.meta, 0U, 0U, Status::extent, v::decode_named, stop);
    refuse_decode(packet, parsed.meta, source.size(), 1U, Status::extent, v::decode_named, stop);
    refuse_decode(packet, parsed.meta, source.size() - 1U, 2U, Status::extent, v::decode_named, stop);
    refuse_decode(packet, parsed.meta, 0U, 1U, Status::cancelled, v::decode_named, stopped);
    auto wrong = parsed.meta;
    wrong.logical += 1U;
    refuse_decode(packet, wrong, 0U, 1U, Status::identity, v::decode_named, stop);
    wrong = parsed.meta;
    wrong.body -= 1U;
    refuse_decode(packet, wrong, 0U, 1U, Status::identity, v::decode_named, stop);
    wrong = parsed.meta;
    wrong.codec = Codec::js;
    refuse_decode(packet, wrong, 0U, 1U, Status::identity, v::decode_named, stop);
    wrong = parsed.meta;
    wrong.digest[0] ^= Byte{1U};
    refuse_decode(packet, wrong, 0U, 1U, Status::source_digest, v::decode_named, stop);
    auto alias_packet = packet;
    check(v::decode(alias_packet, parsed.meta, 0U, Mutable{alias_packet}.subspan(64U, 1U), v::decode_named, stop) ==
              Status::alias &&
          alias_packet == packet);
    ++refused;
    const auto stop_bytes = std::as_bytes(std::span<const std::atomic_bool, 1U>{std::addressof(stop), 1U});
    refuse_decode(stop_bytes, {}, 0U, 1U, Status::alias, v::decode_named, stop);
    auto stop_output = std::as_writable_bytes(std::span<std::atomic_bool, 1U>{std::addressof(stop), 1U});
    check(v::decode(packet, parsed.meta, 0U, stop_output, v::decode_named, stop) == Status::alias &&
          !stop.load(std::memory_order_seq_cst));
    ++refused;
    auto stale_digest = packet;
    stale_digest[64] ^= Byte{1U};
    td::fix_both_crc(stale_digest);
    check(v::inspect(stale_digest).status == Status::ok);
    refuse_decode(stale_digest, parsed.meta, 0U, 1U, Status::source_digest, v::decode_named, stop);
    auto altered = source;
    altered[3] ^= Byte{29U};
    const auto changed = td::envelope(altered, 0U, altered);
    check(td::hash_hex(altered) == "40bf2c9937f9a8ca436c1de425b6b74d493f36dd45c951f036a08578998726f1" &&
          td::hash_hex(changed) == "d1c0feb3f03ded6d28e6250aeb34c1c02038c8af010b3a50178f5016c306bc09");
    refuse_decode(changed, parsed.meta, 0U, 1U, Status::source_digest, v::decode_named, stop);
    full_and_slices(changed, altered, Codec::raw);
}
}  // namespace
int main() {
    try {
        fixture = 0U;
        check(block_codec_public_consumer());
        Totals totals{};
        for (std::size_t i = 0U; i < td::fresh_specs.size(); ++i)
            fresh_case(i, totals);
        check(totals.logical == 283327U && totals.raw == 284095U && totals.selected <= totals.raw &&
              totals.raw_selected + totals.compressed == td::fresh_specs.size() && totals.raw_selected > 0U &&
              totals.compressed > 0U);
        prior_js();
        prior_tail();
        prior_literal();
        outer_tests();
        dag_exhaustive();
        dag_controls();
        finite_gate_controls();
        encode_failures();
        decode_failures();
        check(full_reads == 19U && slice_reads == 37U);
        std::cout << "BLOCK_CODEC_V1_DIRECTED_PASS fresh=12 logical=" << totals.logical << " raw=" << totals.raw
                  << " selected=" << totals.selected << " raw_selected=" << totals.raw_selected
                  << " compressed=" << totals.compressed << " attempts=" << totals.attempts
                  << " offers=" << totals.offers << " prior=6 full=" << full_reads << " slices=" << slice_reads
                  << " refusals=" << refused << " checks=" << checks << " named_encode=" << v::encode_named
                  << " named_decode=" << v::decode_named << " modes=";
        for (auto n : totals.chosen)
            std::cout << n << ',';
        std::cout << " repeat=YES cold=YES\n";
        return 0;
    } catch (...) {
        std::cerr << "BLOCK_CODEC_FIXTURE_EXCEPTION fixture=" << fixture << " checks=" << checks << '\n';
        return 78;
    }
}

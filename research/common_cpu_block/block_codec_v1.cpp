// Original scalar composition of the independently authored clean carriers.
// No OS, owner allocation model, external application donor or default dispatch.
#include "block_codec_v1_wire.hpp"
#include "block_codec_v1_fast_nomatch.hpp"
#include "cr_joint_schedule_frame.hpp"
#include "cr_joint_schedule_frame_oracle.hpp"
#include "cr_joint_literal_frame.hpp"
#include "cr_joint_literal_frame_oracle.hpp"
#include "cr_joint_tail_frame.hpp"
#include "cr_joint_tail_frame_oracle.hpp"
#include "cr_joint_residual_frame.hpp"
#include "cr_joint_residual_frame_oracle.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace flitz::codec::v1 {
namespace {
namespace j = flitz::research::cr_joint_schedule_frame;
namespace jo = flitz::research::cr_joint_schedule_frame_oracle;
namespace l = flitz::research::cr_joint_literal_frame;
namespace lo = flitz::research::cr_joint_literal_frame_oracle;
namespace t = flitz::research::cr_joint_tail_frame;
namespace to = flitz::research::cr_joint_tail_frame::oracle;
namespace r = flitz::research::cr_joint_residual_frame;
namespace ro = flitz::research::cr_joint_residual_frame::oracle;
namespace profile = flitz::research::selected_phrase_dependencies;
namespace sp = profile::phrase;
namespace cr = flitz::research::context_rank;
namespace co = flitz::research::context_rank_oracle;
using Bytes = std::vector<Byte>;
using Cancel = const std::atomic_bool&;
inline constexpr std::size_t graph_named = sp::graph_named_max;
inline constexpr std::size_t plan_allowance = 8U * 1024U * 1024U;
inline constexpr std::size_t carrier_named = r::named;
static_assert(profile::clean && profile::ordinary == sp::ordinary_effort);
static_assert(graph_named == 2097152U && sp::plan_named_max == 1847664U && j::named == 3220999U &&
              l::named == 5528056U && t::named == 6701922U && carrier_named == 9803580U &&
              sp::verify_max == 2147450880ULL);
static_assert(encode_named == graph_named + plan_allowance + carrier_named + 12U * maximum + maximum &&
              decode_named == carrier_named + 4U * maximum + maximum && encode_named < maximum_named &&
              decode_named < maximum_named && sp::kLaneRawMaximum < 2U * maximum);
struct Refusal {
    Status status;
};
inline void need(bool good, Status reason = Status::codec_failed) {
    if (!good)
        throw Refusal{reason};
}
inline void stop(Cancel cancel) {
    need(!detail::cancelled(cancel), Status::cancelled);
}
[[nodiscard]] sp::Plan make_plan(View input, Work& work, Cancel cancel) {
    stop(cancel);
    const auto n = input.size();
    constexpr auto effort = profile::ordinary;
    const auto max_candidates = static_cast<std::uint64_t>(n) * effort.max_candidates;
    const auto max_comparisons = static_cast<std::uint64_t>(n) * effort.max_byte_comparisons;
    const auto graph = sp::discover(input, effort, {graph_named, max_candidates, max_comparisons});
    need(graph.rows.size() == n && graph.rows.capacity() == n && graph.work.named_bytes <= graph_named &&
         graph.work.candidates <= max_candidates && graph.work.comparisons <= max_comparisons);
    work.graph_candidates = graph.work.candidates;
    work.graph_comparisons = graph.work.comparisons;
    stop(cancel);
    auto plan = sp::minimum_raw_lane_plan(input, graph.rows, {sp::plan_named_max, sp::verify_max});
    need(plan.phrases.size() <= plan.phrases.capacity() && plan.phrases.capacity() <= n / sp::kMinMatch &&
         plan.phrases.size() < 16384U && plan.named_bytes <= sp::plan_named_max &&
         plan.graph_verified_bytes <= sp::verify_max);
    work.graph_verified = plan.graph_verified_bytes;
    work.phrases = static_cast<std::uint32_t>(plan.phrases.size());
    work.plan = plan.phrases.empty() ? PlanState::no_phrases : PlanState::ready;
    stop(cancel);
    return plan;
}
struct Ranks {
    Bytes distance;
    std::size_t direct{}, linked{};
};
[[nodiscard]] Ranks rank_proof(View source, const sp::Plan& plan, Work& work, Cancel cancel) {
    stop(cancel);
    const auto c = plan.phrases.size();
    auto lanes = sp::pack_raw_lanes(source, plan, {sp::kLaneRawMaximum + sizeof(sp::Lanes), source.size()});
    for (const auto& lane : lanes)
        need(lane.capacity() == lane.size());
    const auto first = cr::encode(source, {lanes[0], lanes[1], lanes[2], lanes[3]}, c, {cr::kNamed, source.size()});
    stop(cancel);
    const auto second = co::encode(source, {lanes[0], lanes[1], lanes[2], lanes[3]}, c, {cr::kNamed, source.size()});
    need(first.tags.size() == c && second.tags.size() == c && first.tags.capacity() <= c &&
         second.tags.capacity() <= c && first.tail.capacity() <= (15U * c + 7U) / 8U &&
         second.tail.capacity() <= (15U * c + 7U) / 8U && first.tags == second.tags && first.tail == second.tail &&
         first.work == second.work && lanes[1].size() == 2U * c);
    Ranks result{std::move(lanes[1])};
    for (auto v : first.tags) {
        const auto rank = std::to_integer<unsigned>(v);
        if (rank >= 4U && rank < 12U) {
            ++result.direct;
            result.linked += rank - 3U;
        }
    }
    need(result.direct <= c && result.linked <= 8U * c);
    work.direct_rank_queries = static_cast<std::uint32_t>(result.direct);
    work.linked_rank_steps = static_cast<std::uint32_t>(result.linked);
    stop(cancel);
    return result;
}
template <class Restored, class CarrierWork>
inline void verify_cold(const Restored& actual, View source, const Ranks& expected, const CarrierWork& carrier_work,
                        std::size_t probes) {
    need(actual.bytes.size() == source.size() && actual.bytes.capacity() <= source.size() &&
         actual.distance_plane.size() == expected.distance.size() &&
         actual.distance_plane.capacity() <= expected.distance.size() && std::ranges::equal(actual.bytes, source) &&
         actual.distance_plane == expected.distance && actual.work == carrier_work &&
         actual.rank_resolution_probes == probes);
}
template <class Candidate, class Primary, class Independent, class Before>
void verify_offer(std::optional<Candidate>& first, std::optional<Candidate>& second, View source, const Ranks& proof,
                  Cancel cancel, Primary primary, Independent independent, Before before) {
    stop(cancel);
    need(first.has_value() == second.has_value());
    if (!first)
        return;
    need(second && !first->body.empty() && first->body.size() < source.size() &&
         first->body.capacity() == first->body.size() && second->body.capacity() == second->body.size() &&
         first->body == second->body && first->work == second->work && first->rank_resolution_probes == proof.direct &&
         second->rank_resolution_probes == proof.linked);
    before(*first, *second);
    second.reset();
    {
        const auto restored = primary(first->body);
        verify_cold(restored, source, proof, first->work, proof.direct);
    }
    stop(cancel);
    {
        const auto restored = independent(first->body);
        verify_cold(restored, source, proof, first->work, proof.linked);
    }
    stop(cancel);
}
struct NoPredecessorCheck {
    template <class Candidate> void operator()(const Candidate&, const Candidate&) const noexcept {}
};
[[nodiscard]] std::optional<j::Candidate> try_js(View input, const sp::Plan& plan, const Ranks& ranks, Cancel cancel) {
    const auto n = input.size();
    const j::Admission limits{j::named, n, n, n};
    stop(cancel);
    auto first = j::encode_phrase(input, plan, n, limits, &cancel);
    stop(cancel);
    auto second = jo::phrase(input, plan, n, limits, &cancel);
    verify_offer(
        first, second, input, ranks, cancel, [&](View body) { return j::decode(body, j::named, n, &cancel); },
        [&](View body) { return jo::decode(body, jo::named, n, &cancel); }, NoPredecessorCheck{});
    return first;
}
[[nodiscard]] std::optional<l::Candidate> try_jl(View input, const sp::Plan& plan, const Ranks& ranks, Cancel cancel) {
    const auto n = input.size();
    const l::Admission limits{l::named, n, n, n};
    stop(cancel);
    auto first = l::encode_phrase(input, plan, n, limits, &cancel);
    stop(cancel);
    auto second = lo::phrase(input, plan, n, limits, &cancel);
    verify_offer(
        first, second, input, ranks, cancel, [&](View body) { return l::decode(body, l::named, n, &cancel); },
        [&](View body) { return lo::decode(body, lo::named, n, &cancel); }, NoPredecessorCheck{});
    return first;
}
[[nodiscard]] std::optional<t::Candidate> try_jt(View input, const sp::Plan& plan, const Ranks& ranks,
                                                 const l::Candidate& old, Cancel cancel) {
    const auto n = input.size(), old_complete = old.body.size() + fixed;
    const t::Admission limits{t::named, n, n, n};
    stop(cancel);
    auto first = t::transcode(input, plan, old.body, old_complete, limits, &cancel);
    stop(cancel);
    auto second = to::transcode(input, plan, old.body, old_complete, limits, &cancel);
    const auto price = [&](const t::Candidate& a, const t::Candidate& b) {
        const auto g = old.work.prior_rows.byte_stored;
        need(a.prior_complete == old_complete && b.prior_complete == old_complete && a.body.size() < old.body.size() &&
             g <= n && a.work.old_tag <= g && a.work.old_tail == g - a.work.old_tag && a.work.joint_stored < g &&
             old.body.size() - a.body.size() == 16U + (g - a.work.joint_stored));
    };
    verify_offer(
        first, second, input, ranks, cancel, [&](View body) { return t::decode(body, t::named, n, &cancel); },
        [&](View body) { return to::decode(body, to::named, n, &cancel); }, price);
    return first;
}
template <class Old>
[[nodiscard]] std::optional<r::Candidate> try_jr(View input, const sp::Plan& plan, const Ranks& ranks, const Old& old,
                                                 r::Variant kind, Cancel cancel) {
    const auto n = input.size(), old_complete = old.body.size() + fixed;
    const r::Admission limits{r::named, n, n, n};
    stop(cancel);
    auto first = r::encode_phrase(input, plan, old.body, old_complete, limits, &cancel);
    stop(cancel);
    auto second = ro::phrase(input, plan, old.body, old_complete, limits, &cancel);
    const auto price = [&](const r::Candidate& a, const r::Candidate&) {
        need(a.work.variant == kind && a.work.old_complete == old_complete &&
             a.work.new_complete == a.body.size() + fixed && a.work.old_row <= old.body.size() &&
             a.work.new_row <= a.body.size() && a.work.old_row > a.work.new_row && a.body.size() < old.body.size() &&
             old.body.size() - a.body.size() == a.work.old_row - a.work.new_row &&
             std::holds_alternative<decltype(old.work)>(a.work.prior) &&
             std::get<decltype(old.work)>(a.work.prior) == old.work);
    };
    verify_offer(
        first, second, input, ranks, cancel, [&](View body) { return r::decode(kind, body, r::named, n, &cancel); },
        [&](View body) { return ro::decode(kind, body, r::named, n, &cancel); }, price);
    return first;
}
struct Offers {
    std::optional<j::Candidate> js;
    std::optional<l::Candidate> jl;
    std::optional<t::Candidate> jt;
    std::optional<r::Candidate> jr_literal, jr_tail;
};
static_assert(sizeof(Offers) + sizeof(Ranks) + sizeof(sp::Plan) + sizeof(Work) + sizeof(Meta) + sizeof(detail::Header) <
              maximum);
template <class Candidate>
void mark_offer(const std::optional<Candidate>& offer, Work& work, Codec codec, std::size_t n) {
    const auto mode = detail::ordinal(codec);
    need(mode >= 1U && mode <= 5U && n <= maximum);
    work.attempted_mask |= detail::bit(mode);
    if (!offer)
        return;
    need(offer->body.capacity() == offer->body.size() && offer->body.size() < n);
    const auto b = static_cast<std::uint32_t>(offer->body.size());
    const Meta meta{static_cast<std::uint32_t>(n), b, codec, {}};
    need(detail::body_shape(meta, offer->body) == Status::ok);
    work.offered_mask |= detail::bit(mode);
    work.complete_price[mode] = b + static_cast<std::uint32_t>(fixed);
}
[[nodiscard]] Offers all_offers(View input, const sp::Plan& plan, const Ranks& ranks, Work& work, Cancel cancel) {
    Offers offers{};
    offers.js = try_js(input, plan, ranks, cancel);
    mark_offer(offers.js, work, Codec::js, input.size());
    offers.jl = try_jl(input, plan, ranks, cancel);
    mark_offer(offers.jl, work, Codec::jl, input.size());
    if (offers.jl) {
        // JL immutable while both descendant trials run; no JS ceiling tightening.
        offers.jr_literal = try_jr(input, plan, ranks, *offers.jl, r::Variant::literal, cancel);
        mark_offer(offers.jr_literal, work, Codec::jr_literal, input.size());
        offers.jt = try_jt(input, plan, ranks, *offers.jl, cancel);
        mark_offer(offers.jt, work, Codec::jt, input.size());
        if (offers.jt) {
            offers.jr_tail = try_jr(input, plan, ranks, *offers.jt, r::Variant::tail, cancel);
            mark_offer(offers.jr_tail, work, Codec::jr_tail, input.size());
        }
    }
    stop(cancel);
    return offers;
}
template <class Candidate> [[nodiscard]] Bytes take(std::optional<Candidate>& offer) {
    need(offer.has_value());
    return std::move(offer->body);
}
[[nodiscard]] Bytes take_selected(Offers& offers, Codec selected) {
    switch (selected) {
    case Codec::raw:
        return {};
    case Codec::js:
        return take(offers.js);
    case Codec::jl:
        return take(offers.jl);
    case Codec::jt:
        return take(offers.jt);
    case Codec::jr_literal:
        return take(offers.jr_literal);
    case Codec::jr_tail:
        return take(offers.jr_tail);
    }
    throw Refusal{Status::codec};
}
struct Chosen {
    Bytes body;
    Codec codec{};
};
[[nodiscard]] Chosen choose(View input, Work& work, Cancel cancel) {
    const auto n = static_cast<std::uint32_t>(input.size());
    work.offered_mask = 1U;
    work.complete_price[0] = n + static_cast<std::uint32_t>(fixed);
    if (n <= 92U) {
        work.plan = PlanState::small;
        need(detail::select(n, work).status == detail::PriceStatus::ok);
        return {};
    }
    const auto plan = make_plan(input, work, cancel);
    if (plan.phrases.empty()) {
        need(detail::select(n, work).status == detail::PriceStatus::ok);
        return {};
    }
    const auto ranks = rank_proof(input, plan, work, cancel);
    auto offers = all_offers(input, plan, ranks, work, cancel);
    const auto selected = detail::select(n, work);
    need(selected.status == detail::PriceStatus::ok);
    auto body = take_selected(offers, selected.codec);
    // All loser and predecessor owners retire at return; no body copy.
    return {std::move(body), selected.codec};
}
[[nodiscard]] EncodeResult encode_impl(View input, Mutable capacity, std::size_t named_budget, Cancel cancel) {
    if (detail::alias(input, capacity, cancel))
        return {Status::alias};
    if (input.empty() || input.size() > maximum || capacity.size() != fixed + input.size())
        return {Status::extent};
    if (!detail::budget(named_budget, encode_named))
        return {Status::budget};
    stop(cancel);
    const auto digest = detail::sha::sha256(input);
    need(digest.has_value(), Status::source_digest);
    Work work{};
    const auto selected = choose(input, work, cancel);
    const auto body = selected.codec == Codec::raw ? input : View{selected.body};
    const auto n = static_cast<std::uint32_t>(input.size()), b = static_cast<std::uint32_t>(body.size());
    const Meta meta{n, b, selected.codec, *digest};
    need(detail::body_shape(meta, body) == Status::ok &&
         work.complete_price[detail::ordinal(selected.codec)] == fixed + body.size() &&
         (selected.codec == Codec::raw ? selected.body.empty() : selected.body.capacity() == body.size()));
    need(detail::sha::sha256(input) == digest, Status::source_digest);
    const auto h = detail::header(meta, body);
    const EncodeResult finished{Status::ok, meta, fixed + body.size(), work};
    const auto status = detail::publish(h, body, capacity, [&]() noexcept { return detail::cancelled(cancel); });
    return status == Status::ok ? finished : EncodeResult{status};
}
template <class Primary, class Independent>
[[nodiscard]] Bytes cold_pair(View body, std::size_t n, Cancel cancel, Primary primary, Independent independent) {
    stop(cancel);
    need(body.size() >= 16U);
    const auto c = detail::word(body, 12U);
    need(c >= 1U && c < 16384U && 4U * c < n);
    const auto distance = 2U * c;
    auto first = primary(body);
    need(first.bytes.size() == n && first.bytes.capacity() <= n && first.distance_plane.size() == distance &&
             first.distance_plane.capacity() <= distance,
         Status::decoded_bytes);
    stop(cancel);
    {
        const auto second = independent(body);
        need(second.bytes.size() == n && second.bytes.capacity() <= n && second.distance_plane.size() == distance &&
                 second.distance_plane.capacity() <= distance && first.bytes == second.bytes &&
                 first.distance_plane == second.distance_plane && first.work == second.work,
             Status::decoded_bytes);
    }
    stop(cancel);
    return std::move(first.bytes);
}
[[nodiscard]] Bytes decode_body(Codec codec, View body, std::size_t n, Cancel cancel) {
    switch (codec) {
    case Codec::js:
        return cold_pair(
            body, n, cancel, [&](View b) { return j::decode(b, j::named, n, &cancel); },
            [&](View b) { return jo::decode(b, jo::named, n, &cancel); });
    case Codec::jl:
        return cold_pair(
            body, n, cancel, [&](View b) { return l::decode(b, l::named, n, &cancel); },
            [&](View b) { return lo::decode(b, lo::named, n, &cancel); });
    case Codec::jt:
        return cold_pair(
            body, n, cancel, [&](View b) { return t::decode(b, t::named, n, &cancel); },
            [&](View b) { return to::decode(b, to::named, n, &cancel); });
    case Codec::jr_literal:
    case Codec::jr_tail: {
        const auto variant = codec == Codec::jr_literal ? r::Variant::literal : r::Variant::tail;
        return cold_pair(
            body, n, cancel, [&](View b) { return r::decode(variant, b, r::named, n, &cancel); },
            [&](View b) { return ro::decode(variant, b, r::named, n, &cancel); });
    }
    case Codec::raw:
        break;
    }
    throw Refusal{Status::codec};
}
[[nodiscard]] Status decode_impl(View packet, Meta expected, std::size_t offset, Mutable output,
                                 std::size_t named_budget, Cancel cancel) {
    if (detail::alias(packet, output, cancel))
        return Status::alias;
    if (!detail::budget(named_budget, decode_named))
        return Status::budget;
    const auto parsed = detail::inspect_wire(packet);
    if (parsed.status != Status::ok)
        return parsed.status;
    if (parsed.meta != expected)
        return parsed.meta.digest != expected.digest ? Status::source_digest : Status::identity;
    if (!detail::slice(expected.logical, offset, output.size()))
        return Status::extent;
    stop(cancel);
    const auto body = packet.subspan(fixed);
    const auto restored =
        expected.codec == Codec::raw ? Bytes{} : decode_body(expected.codec, body, expected.logical, cancel);
    const auto source = expected.codec == Codec::raw ? body : View{restored};
    need(source.size() == expected.logical, Status::decoded_bytes);
    const auto actual = detail::sha::sha256(source);
    need(actual && *actual == expected.digest, Status::source_digest);
    return detail::publish_slice(source, offset, output, [&]() noexcept { return detail::cancelled(cancel); });
}
// Separate no-match proof path. All existing encode/decode definitions remain exact.
static_assert(sizeof(Offers) + sizeof(Ranks) + sizeof(sp::Plan) + sizeof(Work) + sizeof(Meta) + sizeof(detail::Header) +
                  sizeof(FastNoMatchResult) + sizeof(std::optional<sp::Plan>) + sizeof(std::optional<sp::Graph>) +
                  sizeof(std::vector<std::uint32_t>) <
              maximum);
[[nodiscard]] std::optional<sp::Plan> make_plan_nomatch_fast(View input, Work& work, bool& no_match, Cancel cancel) {
    stop(cancel);
    const auto n = input.size();
    constexpr auto effort = profile::ordinary;
    const auto named = n * (sizeof(sp::detail::Key) + sizeof(std::uint32_t) + sizeof(sp::Match)) + sizeof(sp::Graph) +
                       sizeof(std::vector<sp::detail::Key>) + sizeof(std::vector<std::uint32_t>);
    const auto max_candidates = static_cast<std::uint64_t>(n) * effort.max_candidates;
    const auto max_comparisons = static_cast<std::uint64_t>(n) * effort.max_byte_comparisons;
    need(sp::detail::extent(n) && effort == sp::ordinary_effort && named <= graph_named);
    std::optional<sp::Graph> retained;
    {
        // Exactly the one old complete equality-key sorting operation. Never
        // sort a second time on a matched block, never allocate near rows.
        const auto chain = sp::detail::previous(input);
        need(chain.size() == n && chain.capacity() == n);
        if (std::ranges::all_of(chain, [](std::uint32_t x) { return x == sp::detail::unavailable; })) {
            need(work.graph_candidates == 0U && work.graph_comparisons == 0U && work.graph_verified == 0U &&
                 work.phrases == 0U);
            work.plan = PlanState::no_phrases;
            no_match = true;
            stop(cancel);
            // Old graph would be all zero; its exact verified Plan has no
            // phrase. Do not allocate an artificial empty Graph or DP here.
            return std::nullopt;
        }
        // Matched path uses exactly the old row/charge implementation and the
        // same named bound, with sole retained chain and Graph lifetimes.
        retained.emplace(sp::Graph{std::vector<sp::Match>(n), {0U, 0U, named}});
        auto& graph = *retained;
        need(graph.rows.size() == n && graph.rows.capacity() == n);
        for (std::size_t i = 0U; i < n; ++i) {
            graph.rows[i] = sp::detail::row(input, chain, i);
            graph.work.candidates += graph.rows[i].candidates_examined;
            graph.work.comparisons += graph.rows[i].bytes_compared;
        }
        need(graph.work.candidates <= max_candidates && graph.work.comparisons <= max_comparisons);
    }  // Retire previous chain exactly before the old Plan recurrence.
    need(retained.has_value() && retained->work.named_bytes <= graph_named);
    work.graph_candidates = retained->work.candidates;
    work.graph_comparisons = retained->work.comparisons;
    stop(cancel);
    auto plan = sp::minimum_raw_lane_plan(input, retained->rows, {sp::plan_named_max, sp::verify_max});
    need(plan.phrases.size() <= plan.phrases.capacity() && plan.phrases.capacity() <= n / sp::kMinMatch &&
         plan.phrases.size() < 16384U && plan.named_bytes <= sp::plan_named_max &&
         plan.graph_verified_bytes <= sp::verify_max);
    work.graph_verified = plan.graph_verified_bytes;
    work.phrases = static_cast<std::uint32_t>(plan.phrases.size());
    work.plan = plan.phrases.empty() ? PlanState::no_phrases : PlanState::ready;
    stop(cancel);
    return std::optional<sp::Plan>{std::move(plan)};
}
[[nodiscard]] Chosen choose_nomatch_fast(View input, Work& work, bool& no_match, Cancel cancel) {
    const auto n = static_cast<std::uint32_t>(input.size());
    work.offered_mask = 1U;
    work.complete_price[0] = n + static_cast<std::uint32_t>(fixed);
    if (n <= 92U) {
        work.plan = PlanState::small;
        need(detail::select(n, work).status == detail::PriceStatus::ok);
        return {};
    }
    const auto plan = make_plan_nomatch_fast(input, work, no_match, cancel);
    if (!plan || plan->phrases.empty()) {
        need(detail::select(n, work).status == detail::PriceStatus::ok);
        return {};
    }
    const auto ranks = rank_proof(input, *plan, work, cancel);
    auto offers = all_offers(input, *plan, ranks, work, cancel);
    const auto selected = detail::select(n, work);
    need(selected.status == detail::PriceStatus::ok);
    return {take_selected(offers, selected.codec), selected.codec};
}
[[nodiscard]] FastNoMatchResult encode_nomatch_fast_impl(View input, Mutable capacity, std::size_t named_budget,
                                                         Cancel cancel) {
    if (detail::alias(input, capacity, cancel))
        return {{Status::alias}, false};
    if (input.empty() || input.size() > maximum || capacity.size() != fixed + input.size())
        return {{Status::extent}, false};
    if (!detail::budget(named_budget, encode_named))
        return {{Status::budget}, false};
    stop(cancel);
    const auto digest = detail::sha::sha256(input);
    need(digest.has_value(), Status::source_digest);
    Work work{};
    bool proof = false;
    const auto selected = choose_nomatch_fast(input, work, proof, cancel);
    const auto body = selected.codec == Codec::raw ? input : View{selected.body};
    const auto n = static_cast<std::uint32_t>(input.size()), b = static_cast<std::uint32_t>(body.size());
    const Meta meta{n, b, selected.codec, *digest};
    need(detail::body_shape(meta, body) == Status::ok &&
         work.complete_price[detail::ordinal(selected.codec)] == fixed + body.size() &&
         (selected.codec == Codec::raw ? selected.body.empty() : selected.body.capacity() == body.size()));
    need(!proof || (selected.codec == Codec::raw && work.plan == PlanState::no_phrases && work.graph_candidates == 0U &&
                    work.graph_comparisons == 0U && work.graph_verified == 0U));
    need(detail::sha::sha256(input) == digest, Status::source_digest);
    const auto header = detail::header(meta, body);
    const FastNoMatchResult finished{{Status::ok, meta, fixed + body.size(), work}, proof};
    const auto status = detail::publish(header, body, capacity, [&]() noexcept { return detail::cancelled(cancel); });
    return status == Status::ok ? finished : FastNoMatchResult{{status}, false};
}
}  // namespace
Inspection inspect(View packet) noexcept {
    return detail::inspect_wire(packet);
}
EncodeResult encode(View input, Mutable capacity, std::size_t named_budget, const std::atomic_bool& cancel) noexcept {
    try {
        return encode_impl(input, capacity, named_budget, cancel);
    } catch (const Refusal& e) {
        return {e.status};
    } catch (const std::bad_alloc&) {
        return {Status::budget};
    } catch (...) {
        // Donor typed refusal, including translated allocation HOLD, cannot
        // become nooffer or raw fallback.
        return {detail::cancelled(cancel) ? Status::cancelled : Status::codec_failed};
    }
}
Status decode(View packet, Meta expected, std::size_t offset, Mutable output, std::size_t named_budget,
              const std::atomic_bool& cancel) noexcept {
    try {
        return decode_impl(packet, expected, offset, output, named_budget, cancel);
    } catch (const Refusal& e) {
        return e.status;
    } catch (const std::bad_alloc&) {
        return Status::budget;
    } catch (...) {
        return detail::cancelled(cancel) ? Status::cancelled : Status::codec_failed;
    }
}
FastNoMatchResult encode_nomatch_fast(View input, Mutable capacity, std::size_t named_budget, Cancel cancel) noexcept {
    try {
        return encode_nomatch_fast_impl(input, capacity, named_budget, cancel);
    } catch (const Refusal& e) {
        return {{e.status}, false};
    } catch (const std::bad_alloc&) {
        return {{Status::budget}, false};
    } catch (...) {
        // An admitted donor refusal is HOLD, never a speculative raw fallback.
        return {{detail::cancelled(cancel) ? Status::cancelled : Status::codec_failed}, false};
    }
}
}  // namespace flitz::codec::v1

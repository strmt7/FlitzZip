#include "flzip_user_root_join_fixture.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace n = snap::native_adapter;
namespace f = snap::join_fixture;
namespace create = flitzzip::clean_raw_v1_create;
namespace {
std::size_t checks{};
std::string_view label{};
void require(bool ok, const char* what) noexcept {
    ++checks;
    if (ok)
        return;
    std::fprintf(stderr, "join record fixture %.*s: %s\n", static_cast<int>(label.size()), label.data(), what);
    std::exit(1);
}
unsigned digit(char c) noexcept {
    if (c >= '0' && c <= '9')
        return static_cast<unsigned>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<unsigned>(c - 'a') + 10U;
    require(false, "hex digit");
    return 0U;
}
void unhex(std::span<snap::Byte> out, std::string_view hex) noexcept {
    require(hex.size() == out.size() * 2U, "exact hex extent");
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<snap::Byte>(digit(hex[2U * i]) * 16U + digit(hex[2U * i + 1U]));
}
struct PlanSet {
    const std::atomic_bool stop{false};
    snap::Plan plan;
    snap::SourceRoster roster;
    explicit PlanSet(const f::Case& c) {
        require(snap::make_plan({c.source, c.destination, f::final_leaf, f::staging_leaf, c.files}, plan, stop) ==
                        snap::PlanStatus::ok &&
                    plan.count() == c.total_nodes && plan.file_count() == c.members.size(),
                "plan");
        require(snap::derive_source_roster(plan, roster) == snap::SourceRosterStatus::ok && roster.ready_for(plan) &&
                    roster.count() == c.selected.size(),
                "source roster");
    }
};
std::vector<n::JoinedFileWitness> source(const f::Case& c) {
    std::vector<n::JoinedFileWitness> rows;
    for (auto index : c.selected)
        rows.push_back({index, f::source_raw(index), f::source_identity(index)});
    return rows;
}
std::vector<n::JoinedDirectoryWitness> destination(const f::Case& c) {
    std::vector<n::JoinedDirectoryWitness> rows;
    for (const auto& a : c.dest)
        rows.push_back({a.index, a.raw, a.identity, a.parent_identity});
    return rows;
}
void positive() {
    constexpr std::array<std::uint64_t, 1U> raw_only{f::process_token};
    for (const auto& c : f::cases) {
        label = c.id;
        PlanSet state(c);
        const auto chain = n::derive_destination_chain(state.plan, state.roster);
        require(chain.valid && chain.anchor == c.anchor && chain.count == c.dest.size(), "exact omitted chain");
        for (std::size_t i = 0U; i < c.selected.size(); ++i)
            require(state.roster.index(i) == c.selected[i], "original source indices");
        for (std::size_t i = 0U; i < c.dest.size(); ++i)
            require(chain.indices[i] == c.dest[i].index && !state.roster.contains(c.dest[i].index) &&
                        state.plan.node(c.dest[i].index).path == c.dest[i].path &&
                        state.plan.node(c.dest[i].index).parent == c.dest[i].parent,
                    "exact omitted directory");
        auto held = source(c);
        const auto repeat = held;
        auto dest = destination(c);
        const auto joined =
            n::verify_exact_join(state.plan, state.roster, held, repeat, f::process_token, raw_only, dest);
        require(joined == n::JoinReceipt{true, c.selected.size(), 1U, c.dest.size(), c.total_nodes - 1U},
                "exact join receipt");
        require(n::join_distinct_output_owner(c.stage_raw, c.stage_id, held, f::process_token, dest), "stage distinct");
        require(n::join_distinct_output_owner(c.probe_raw, c.probe_id, held, f::process_token, dest), "probe distinct");
        require(joined.exclusions <= 544U && c.total_nodes + 3U <= 548U, "bounded custody geometry");
    }
    label = "same-root prior valid";
    const std::atomic_bool stop{false};
    snap::Plan plan;
    snap::SourceRoster roster;
    constexpr std::array<std::string_view, 1U> files{"a"};
    require(snap::make_plan({"Q:\\Input", "Q:\\Input", f::final_leaf, f::staging_leaf, files}, plan, stop) ==
                    snap::PlanStatus::ok &&
                plan.count() == 3U,
            "old same-root plan");
    require(snap::derive_source_roster(plan, roster) == snap::SourceRosterStatus::input &&
                !n::derive_destination_chain(plan, roster).valid,
            "join profile refusal");
}
enum class Mutation {
    base,
    omitted,
    duplicate_raw,
    duplicate_id,
    extra,
    order,
    wrong_id,
    wrong_raw,
    token_omitted,
    token_in_file,
    token_extra,
    dest_source_raw,
    dest_token,
    dest_id,
    dest_volume,
    dest_parent
};
constexpr std::array<Mutation, 16U> matrix{
    Mutation::base,          Mutation::omitted,       Mutation::duplicate_raw, Mutation::duplicate_id,
    Mutation::extra,         Mutation::order,         Mutation::wrong_id,      Mutation::wrong_raw,
    Mutation::token_omitted, Mutation::token_in_file, Mutation::token_extra,   Mutation::dest_source_raw,
    Mutation::dest_token,    Mutation::dest_id,       Mutation::dest_volume,   Mutation::dest_parent};
void prior_join_refusals() {
    label = "prior join witness matrix";
    const auto& c = f::cases[0];
    PlanSet state(c);
    for (const auto mutation : matrix) {
        auto held = source(c), repeated = source(c);
        auto dest = destination(c);
        std::vector<std::uint64_t> token{f::process_token};
        switch (mutation) {
        case Mutation::base:
            break;
        case Mutation::omitted:
            repeated.erase(repeated.begin() + 2);
            break;
        case Mutation::duplicate_raw:
            held[3].raw = held[2].raw;
            repeated = held;
            break;
        case Mutation::duplicate_id:
            held[3].identity = held[2].identity;
            repeated = held;
            break;
        case Mutation::extra:
            repeated.push_back({2U, 15002U, {77U, 15002U, 25002U}});
            break;
        case Mutation::order:
            std::swap(repeated[1], repeated[2]);
            break;
        case Mutation::wrong_id:
            ++repeated[2].identity.low;
            break;
        case Mutation::wrong_raw:
            repeated[2].raw += 1000U;
            break;
        case Mutation::token_omitted:
            token.clear();
            break;
        case Mutation::token_in_file:
            held[2].raw = f::process_token;
            repeated = held;
            break;
        case Mutation::token_extra:
            token.push_back(9002U);
            break;
        case Mutation::dest_source_raw:
            dest[0].raw = held[2].raw;
            break;
        case Mutation::dest_token:
            dest[0].raw = f::process_token;
            break;
        case Mutation::dest_id:
            dest[0].identity = held[2].identity;
            break;
        case Mutation::dest_volume:
            dest[0].identity.volume = 78U;
            break;
        case Mutation::dest_parent:
            ++dest[0].parent.low;
            break;
        }
        const auto got = n::verify_exact_join(state.plan, state.roster, held, repeated, f::process_token, token, dest);
        const auto expect = mutation == Mutation::base ? n::JoinReceipt{true, 5U, 1U, 1U, 5U} : n::JoinReceipt{};
        require(got == expect, "exact admission or zero receipt");
    }
    const auto held = source(c);
    const auto dest = destination(c);
    struct OwnerCase {
        std::uint64_t raw;
        create::Identity identity;
        bool distinct;
    };
    const std::array<OwnerCase, 9U> outputs{{
        {f::process_token, c.stage_id, false},
        {held[2].raw, c.stage_id, false},
        {c.stage_raw, held[2].identity, false},
        {dest[0].raw, c.stage_id, false},
        {c.stage_raw, dest[0].identity, false},
        {f::process_token, c.probe_id, false},
        {held[2].raw, c.probe_id, false},
        {c.probe_raw, held[2].identity, false},
        {c.probe_raw, c.probe_id, true},
    }};
    for (const auto& row : outputs)
        require(n::join_distinct_output_owner(row.raw, row.identity, held, f::process_token, dest) == row.distinct,
                "distinct stage or probe admission");
}
struct TokenCase {
    std::string_view id, sid_hex;
    std::size_t length;
    std::uint64_t token, authentication, modified;
    bool admitted;
    std::string_view digest;
    std::size_t blocks;
};
constexpr std::array<TokenCase, 15U> token_cases{
    {{"base",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 768ULL, true, "356565f6e19a45ce4557823b5c7fb73313d8e73ea6b32479bd5e3db465e88617", 2U},
     {"sid-one-byte",
      "010500000000000515000000010000000200000003000000e903000100000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 768ULL, true, "4fec730a71210d363bf9c9c8cfa980210c35b1869b15632bfe55cd2d07179ecc", 2U},
     {"token-luid",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 257ULL, 512ULL, 768ULL, true, "30082b17d2c02c828b4a5387c8660fb3f21ebd2e0fce7b7ec9871cf66f9ab177", 2U},
     {"authentication-luid",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 513ULL, 768ULL, true, "5f0fb6254ba2c197ac5a898de15c65f5e17a20fc760db7edac6b5872cae1eb07", 2U},
     {"modified-luid",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 769ULL, true, "874ba67624baca09a237b503d630bf7aee0a09ba7794192bed7dea130768ab6a", 2U},
     {"min-sid",
      "0100000000000005000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      8U, 256ULL, 512ULL, 768ULL, true, "4823deeac713716743831aaadd6e9c12a878ce5a8ad32a9b6c78ac9fee90712a", 1U},
     {"max-sid",
      "010f0000000000050100000002000000030000000400000005000000060000000700000008000000090000000a0000000b0000000c000000"
      "0d0000000e0000000f000000",
      68U, 256ULL, 512ULL, 768ULL, true, "164c0e53b7f9284ded18711ea075496455f329d27fea98c16dbf9073530a3f3b", 2U},
     {"length-minus-one",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      27U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"length-plus-one",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      29U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"zero-length",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      0U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"nonzero-padding",
      "010500000000000515000000010000000200000003000000e903000001000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"wrong-revision",
      "020500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"wrong-count",
      "010400000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"count16",
      "011000000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      28U, 256ULL, 512ULL, 768ULL, false, "", 0U},
     {"over-cap-length",
      "010500000000000515000000010000000200000003000000e903000000000000000000000000000000000000000000000000000000000000"
      "000000000000000000000000",
      69U, 256ULL, 512ULL, 768ULL, false, "", 0U}}};
void token_controls() {
    for (const auto& row : token_cases) {
        label = row.id;
        n::TokenIdentity token{};
        unhex(token.sid.bytes, row.sid_hex);
        token.sid.length = row.length;
        token.token = row.token;
        token.authentication = row.authentication;
        token.modified = row.modified;
        const auto got = n::canonical_join_token(token);
        if (!row.admitted) {
            require(got.outcome == snap::Outcome::known_refused && got.digest == snap::Digest{} && got.blocks == 0U,
                    "malformed private token refusal");
        } else {
            snap::Digest expected{};
            unhex(expected, row.digest);
            require(got.outcome == snap::Outcome::known_ok && got.digest == expected && got.blocks == row.blocks,
                    "exact canonical token digest");
        }
    }
}
}  // namespace
int main() {
    positive();
    prior_join_refusals();
    token_controls();
    std::printf("ZIP_SOURCE_OUTPUT_JOIN_RECORDS_R0 PASS positive=6 sameRootRefusal=1 witness=16 stageProbe=9 token=15 "
                "checks=%zu\n",
                checks);
    return 0;
}

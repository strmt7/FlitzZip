#include "direct_context_range_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace joined = flitzzip::research::direct_context_range;
namespace atom = flitzzip::research::direct_atom;
namespace range = flitzzip::research::direct_base_range;
namespace context = flitzzip::research::direct_context;
namespace gap = flitzzip::research::direct_atom_gap;
namespace entropy = flitzzip::research::rans_reference;
using Bytes = joined::Bytes;
using Pair = joined::Pair;
void require(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
Bytes text(std::string_view value) {
    Bytes out;
    out.reserve(value.size());
    for (char c : value)
        out.push_back(static_cast<std::byte>(static_cast<unsigned char>(c)));
    return out;
}
template <typename Mapper> Bytes generated(std::size_t n, std::uint32_t seed, Mapper mapper) {
    Bytes out;
    out.reserve(n);
    auto state = seed;
    for (std::size_t i = 0U; i < n; ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        out.push_back(static_cast<std::byte>(mapper(state, i)));
    }
    return out;
}
Bytes conditional(std::size_t n, std::uint32_t seed) {
    return generated(n, seed,
                     [](std::uint32_t x, std::size_t i) { return static_cast<unsigned>((i % 4U) << 6U) | (x & 15U); });
}
struct Case {
    std::string_view name;
    Pair pair;
    joined::Work work;
};
std::vector<Case> fixtures() {
    const auto base = conditional(2048U, 0x71bf27caU);
    Bytes shifted(base.begin(), base.begin() + 901);
    atom::append(shifted, text("aNEW-BLOCK-abcXYZ!"));
    atom::append(shifted, std::span(base).subspan(901U));
    const auto fragmented = conditional(1536U, 0xc025bda1U);
    Bytes target;
    for (std::size_t i = 0U; i < fragmented.size(); i += 32U) {
        atom::append(target, std::span(fragmented).subspan(i, 24U));
        for (unsigned j = 0U; j < 8U; ++j)
            target.push_back(static_cast<std::byte>(240U + j % 4U));
    }
    return {{"empty", Pair{}, {0U, 0U, 0U, 10U, 1U, 0U, 9U}},
            {"one-empty", Pair{Bytes{}, conditional(256U, 0x879c7712U)}, {0U, 0U, 30U, 10U, 1U, 0U, 9U}},
            {"tiny-direct", Pair{text("abcdefgh"), text("abcdefgh")}, {2U, 2U, 120U, 10U, 3U, 18U, 9U}},
            {"opaque-no-match",
             Pair{generated(256U, 0x11ac3934U, [](std::uint32_t x, std::size_t) { return x & 127U; }),
                  generated(256U, 0x80e702acU, [](std::uint32_t x, std::size_t) { return 128U + (x & 127U); })},
             {2U, 0U, 60U, 10U, 1U, 0U, 9U}},
            {"inserted-context", Pair{base, shifted}, {2U, 2U, 120U, 10U, 3U, 18U, 9U}},
            {"inserted-context-reverse", Pair{shifted, base}, {2U, 2U, 120U, 10U, 3U, 18U, 9U}},
            {"fragmented-context", Pair{fragmented, target}, {2U, 2U, 120U, 10U, 3U, 18U, 9U}}};
}
void field(Bytes& receipt, std::size_t value) {
    require(value <= UINT32_MAX, "receipt integer extent");
    atom::put(receipt, static_cast<std::uint32_t>(value), 4U);
}
void wire_record(Bytes& receipt, const Bytes& wire) {
    field(receipt, wire.size());
    atom::append(receipt, wire);
}
void work_record(Bytes& receipt, const joined::Work& work) {
    for (const auto item : std::array{work.plans, work.orientations, work.profile_calls, work.context_frames,
                                      work.old_range_frames, work.new_range_frames, work.gap_calls})
        field(receipt, item);
}
bool magic(const Bytes& wire, std::string_view expected) {
    if (wire.size() < expected.size())
        return false;
    return std::equal(expected.begin(), expected.end(), wire.begin(), [](char a, std::byte b) {
        return static_cast<unsigned char>(a) == std::to_integer<unsigned char>(b);
    });
}
void replace_u32(Bytes& wire, std::size_t offset, std::uint32_t value, unsigned width = 4U) {
    require(offset <= wire.size() && width <= wire.size() - offset && (width == 2U || width == 4U),
            "fixture edit extent");
    for (unsigned i = 0U; i < width; ++i)
        wire[offset + i] = static_cast<std::byte>((value >> (8U * i)) & 255U);
}
void seal(Bytes& wire) {
    replace_u32(wire, 8U, static_cast<std::uint32_t>(wire.size()));
    replace_u32(wire, 16U, range::frame_crc(wire));
}
template <typename Action> void rejected(Action action, std::string_view reason, std::size_t& count) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()) == reason, "context range incorrect refusal");
        ++count;
        return;
    }
    throw std::runtime_error("context range refusal absent");
}
template <typename Mutator>
void invalid_frame(const Bytes& original, Mutator mutate, std::string_view reason, std::size_t& count,
                   bool recalc = true) {
    auto wire = original;
    mutate(wire);
    if (recalc)
        seal(wire);
    rejected([&] { (void)joined::decode(wire); }, reason, count);
}
void verify_frontier(std::span<const std::byte> logical, const joined::detail::Frontier& prefix) {
    for (std::size_t i = 0U; i < prefix.size(); ++i)
        require(prefix[i] == joined::detail::single_row(logical, context::kCutoffs[i]), "row prefix bytes or profile");
}
void exercise(const Case& item, std::size_t ordinal, Bytes& receipt) {
    const auto& pair = item.pair;
    joined::Work work{};
    const auto selected = joined::encode_all(pair, &work);
    require(work == item.work, "frontier actual work");
    require(selected == joined::encode_all(pair), "ordinary frontier equality");
    const std::array<joined::detail::Frontier, 2U> raw{joined::detail::frontier(pair[0], nullptr),
                                                       joined::detail::frontier(pair[1], nullptr)};
    verify_frontier(pair[0], raw[0]);
    verify_frontier(pair[1], raw[1]);
    std::array<std::optional<joined::detail::RawPlan>, 2U> plans;
    std::array<joined::detail::Frontier, 2U> target;
    auto fixed = joined::detail::range_wire(pair, 0U, 0U, 0U, raw[0][0], raw[1][0], true);
    require(fixed == range::candidate(pair, 0U), "old independent exact frame");
    for (unsigned owner = 1U; owner <= 2U; ++owner) {
        const auto i = static_cast<std::size_t>(owner - 1U);
        plans[i] = joined::detail::make_plan(pair, owner, nullptr);
        if (!plans[i]) {
            require(range::candidate(pair, owner).empty(), "absent old direct");
            continue;
        }
        target[i] = joined::detail::frontier(plans[i]->body, nullptr);
        verify_frontier(plans[i]->body, target[i]);
        auto previous = joined::detail::orientation_wire(pair, owner, *plans[i], raw[i][0], target[i][0], true);
        require(previous == range::candidate(pair, owner), "old direct exact first profile");
        if (previous.size() < fixed.size())
            fixed = std::move(previous);
    }
    require(fixed == range::encode(pair), "complete old fixed winner");
    auto independent = context::encode(pair, 0U);
    require(independent == selected[0] && joined::decode_chosen(selected[0]) == pair, "old level zero");
    field(receipt, ordinal);
    field(receipt, pair[0].size());
    field(receipt, pair[1].size());
    work_record(receipt, work);
    field(receipt, 0U);
    wire_record(receipt, selected[0]);
    wire_record(receipt, {});
    wire_record(receipt, {});
    for (std::size_t level = 1U; level < selected.size(); ++level) {
        const auto cut = level - 1U;
        auto normal = context::encode(pair, static_cast<unsigned>(level));
        require(normal == joined::detail::context_wire(pair, raw[0][cut], raw[1][cut]), "old context exact prefix");
        auto old = range::choose(pair, static_cast<unsigned>(level));
        if (normal.size() < independent.size())
            independent = std::move(normal);
        if (old.size() < independent.size())
            independent = std::move(old);
        std::array<Bytes, 2U> direct{};
        for (unsigned owner = 1U; owner <= 2U; ++owner) {
            const auto i = static_cast<std::size_t>(owner - 1U);
            direct[i] = joined::candidate(pair, owner, static_cast<unsigned>(level));
            if (!plans[i]) {
                require(direct[i].empty(), "absent new direct");
                continue;
            }
            const auto batched =
                joined::detail::orientation_wire(pair, owner, *plans[i], raw[i][cut], target[i][cut], false);
            require(batched == direct[i] && joined::decode(direct[i]) == pair,
                    "new exact direct cutoff and cold decode");
            if (direct[i].size() < independent.size())
                independent = direct[i];
        }
        require(selected[level] == independent && joined::decode_chosen(selected[level]) == pair,
                "complete nested incumbent exact bytes");
        require(selected[level].size() <= selected[level - 1U].size(), "whole frame monotonic");
        if (selected[level].size() == selected[level - 1U].size())
            require(selected[level] == selected[level - 1U], "complete prior effort tie");
        if (item.name == "tiny-direct" && level == 1U)
            require(magic(selected[level], "FZRANGE1") && selected[level].size() == direct[0].size() &&
                        selected[level] != direct[0],
                    "distinct old marker tie retained");
        if ((item.name == "inserted-context" || item.name == "inserted-context-reverse" ||
             item.name == "fragmented-context") &&
            level == 3U) {
            require(magic(selected[level], "FZRANGE2") && selected[level].size() < fixed.size(),
                    "genuine new full frame strict improvement");
            const auto owner = atom::get(selected[level], 12U, 4U);
            require(owner == (item.name == "inserted-context-reverse" ? 2U : 1U), "both oriented winners");
            if (item.name == "fragmented-context")
                require(atom::get(selected[level], 36U, 4U) == 1U && atom::get(selected[level], 56U, 4U) == 1U,
                        "both real coded rows");
        }
        field(receipt, level);
        wire_record(receipt, selected[level]);
        wire_record(receipt, direct[0]);
        wire_record(receipt, direct[1]);
    }
}
}  // namespace

int main() {
    try {
        auto receipt = text("FZCRFR01");
        const auto cases = fixtures();
        field(receipt, cases.size());
        field(receipt, 10U);
        for (std::size_t i = 0U; i < cases.size(); ++i)
            exercise(cases[i], i, receipt);
        const Pair full{Bytes(atom::kMax, std::byte{'M'}), Bytes(atom::kMax, std::byte{'M'})};
        const auto maximum = joined::candidate(full, 1U, 1U);
        require(joined::decode(maximum) == full && atom::get(maximum, 20U, 4U) == 6U &&
                    atom::get(maximum, 48U, 4U) == 1U && atom::get(maximum, 56U, 4U) == 0U,
                "maximum one literal-free direct body");
        const auto maximum_at = atom::kFixed + atom::get(maximum, 32U, 4U);
        require(atom::get(maximum, maximum_at + 4U, 2U) == 65535U, "widened complete length");
        const Pair tiny{text("abcdefgh"), text("abcdefgh")},
            sixteen{text("abcdefghijklmnop"), text("abcdefghijklmnop")};
        const auto small = joined::candidate(tiny, 1U, 1U), longer = joined::candidate(sixteen, 1U, 1U);
        require(atom::get(small, 32U, 4U) == 8U && atom::get(small, 52U, 4U) == 6U &&
                    atom::get(longer, 32U, 4U) == 16U && atom::get(longer, 52U, 4U) == 6U,
                "malformed raw control geometry");
        std::size_t negatives = 0U;
        auto excessive = tiny;
        excessive[0].resize(atom::kMax + 1U);
        rejected([&] { (void)joined::encode_all(excessive); }, "range context pair extent", negatives);
        rejected([&] { (void)joined::candidate(tiny, 0U, 1U); }, "range context owner input", negatives);
        rejected([&] { (void)joined::candidate(tiny, 3U, 1U); }, "range context owner input", negatives);
        rejected([&] { (void)joined::candidate(tiny, 1U, 0U); }, "range context effort", negatives);
        rejected([&] { (void)joined::candidate(tiny, 1U, 10U); }, "range context effort", negatives);
        rejected([&] { (void)joined::detail::frontier(excessive[0], nullptr); }, "range context body maximum",
                 negatives);
        rejected([&] { (void)joined::decode_chosen(text("UNKNOWN!")); }, "range context marker", negatives);
        rejected([&] { (void)joined::decode_chosen(text("FZ")); }, "range context marker", negatives);
        invalid_frame(small, [](Bytes& f) { f.back() ^= std::byte{1}; }, "range context frame", negatives, false);
        invalid_frame(
            small,
            [](Bytes& f) {
                replace_u32(f, 8U, 77U);
                replace_u32(f, 16U, range::frame_crc(f));
            },
            "range context frame", negatives, false);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 12U, 0U); }, "range context frame owner", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 12U, 3U); }, "range context frame owner", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 20U, 0U); }, "range context frame owner", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 20U, 9U); }, "range context row shape", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 28U, 1U); }, "range context row shape", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 48U, 0U); }, "range context row shape", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 48U, 2U); }, "range context row shape", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 20U, 5U); }, "range context row shape", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 56U, 2U); }, "range context row extent", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 36U, 1U); }, "range context row extent", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 52U, 5U); }, "range context row extent", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 44U, 0U); }, "range context row shape", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 72U, 1U, 2U); }, "range context coordinate", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 74U, 1U, 2U); }, "range context coordinate", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 76U, 6U, 2U); }, "range context coordinate", negatives);
        invalid_frame(
            longer, [](Bytes& f) { replace_u32(f, 84U, 14U, 2U); }, "range context literal coverage", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 40U, 0U); }, "range context base checksum", negatives);
        invalid_frame(small, [](Bytes& f) { replace_u32(f, 60U, 0U); }, "range context target checksum", negatives);
        invalid_frame(small, [](Bytes& f) { f.push_back(std::byte{0}); }, "range context complete extent", negatives);
        invalid_frame(small, [](Bytes& f) { f.pop_back(); }, "range context row shape", negatives);
        auto old = context::encode(tiny, 0U);
        old.back() ^= std::byte{1};
        rejected([&] { (void)joined::decode_chosen(old); }, "context frame", negatives);
        // A genuine valid stock rANS precision outside the admitted context
        // panel, not just malformed entropy bytes, must remain held.
        const Pair alternate{Bytes(128U, std::byte{'A'}), Bytes(128U, std::byte{'A'})};
        auto alternate_wire = joined::candidate(alternate, 1U, 1U);
        auto alternate_body = entropy::encode(alternate[0], entropy::Options{9U, 0U, 12U}, alternate[0].size());
        require(alternate_body.has_value(), "actual alternate encoded row");
        const flitzzip::GpuRansBlockView view(*alternate_body, 128U);
        Bytes restored(128U);
        std::vector<std::uint32_t> workspace(view.model_workspace_words());
        view.decode(restored, workspace);
        require(restored == alternate[0] && view.precision() == 9U, "actual alternate stock readback");
        const auto old_size = atom::get(alternate_wire, 32U, 4U);
        Bytes alternate_insert(alternate_wire.begin(),
                               alternate_wire.begin() + static_cast<std::ptrdiff_t>(atom::kFixed));
        atom::append(alternate_insert, *alternate_body);
        atom::append(alternate_insert, std::span(alternate_wire).subspan(atom::kFixed + old_size));
        replace_u32(alternate_insert, 32U, static_cast<std::uint32_t>(alternate_body->size()));
        seal(alternate_insert);
        rejected([&] { (void)joined::decode(alternate_insert); }, "context profile held", negatives);
        require(negatives == 32U, "directed refusal count");
        field(receipt, negatives);
        wire_record(receipt, maximum);
        require(std::fwrite(receipt.data(), 1U, receipt.size(), stdout) == receipt.size(), "full binary receipt");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "context range: %s\n", error.what());
        return 1;
    }
}

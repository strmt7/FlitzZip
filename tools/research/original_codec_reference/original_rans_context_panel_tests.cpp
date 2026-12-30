#include "original_rans_reference.hpp"
#include "core/rans_block.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Standalone private test-only panel. Binary stdout is a retained evidence
// receipt, not a shipping archive format. Linux managed-cloud role only;
// no Windows text-mode/output/GPU assertion or performance timing.
namespace {
namespace entropy = flitzzip::research::rans_reference;
using Bytes = entropy::Bytes;

constexpr std::array<entropy::Options, 30U> kProfiles{
    entropy::Options{8U, 0U, 12U},  entropy::Options{8U, 0U, 10U},  entropy::Options{8U, 2U, 12U},
    entropy::Options{8U, 2U, 10U},  entropy::Options{8U, 4U, 12U},  entropy::Options{8U, 4U, 10U},
    entropy::Options{8U, 6U, 12U},  entropy::Options{8U, 6U, 10U},  entropy::Options{8U, 8U, 12U},
    entropy::Options{8U, 8U, 10U},  entropy::Options{10U, 0U, 12U}, entropy::Options{10U, 0U, 10U},
    entropy::Options{10U, 2U, 12U}, entropy::Options{10U, 2U, 10U}, entropy::Options{10U, 4U, 12U},
    entropy::Options{10U, 4U, 10U}, entropy::Options{10U, 6U, 12U}, entropy::Options{10U, 6U, 10U},
    entropy::Options{10U, 8U, 12U}, entropy::Options{10U, 8U, 10U}, entropy::Options{12U, 0U, 12U},
    entropy::Options{12U, 0U, 10U}, entropy::Options{12U, 2U, 12U}, entropy::Options{12U, 2U, 10U},
    entropy::Options{12U, 4U, 12U}, entropy::Options{12U, 4U, 10U}, entropy::Options{12U, 6U, 12U},
    entropy::Options{12U, 6U, 10U}, entropy::Options{12U, 8U, 12U}, entropy::Options{12U, 8U, 10U}};
constexpr std::array<std::size_t, 9U> kCutoffs{1U, 2U, 4U, 6U, 10U, 14U, 20U, 25U, 30U};
constexpr std::array<std::size_t, 9U> kSourceSizes{44694U, 24096U, 12077U, 32768U, 32768U, 32768U, 32768U, 32768U, 2U};
constexpr std::array<std::array<std::size_t, 30U>, 9U> kStored{
    {{26492U, 26739U, 24418U, 24696U, 20282U, 20581U, 14229U, 14511U, 10362U, 10642U,
      26475U, 26721U, 24368U, 24634U, 20280U, 20578U, 14223U, 14508U, 10356U, 10643U,
      26475U, 26718U, 24364U, 24629U, 20280U, 20578U, 14223U, 14508U, 10355U, 10643U},
     {14178U, 14312U, 11906U, 12111U, 9073U, 9242U, 5952U, 6116U, 4044U, 4211U,
      14170U, 14305U, 11889U, 12062U, 9073U, 9243U, 5951U, 6117U, 4044U, 4212U,
      14170U, 14305U, 11886U, 12049U, 9073U, 9240U, 5951U, 6117U, 4044U, 4213U},
     {6468U, 6535U, 5403U, 5489U, 4600U, 4682U, 3806U, 3887U, 3820U, 3900U, 6468U, 6534U, 5403U, 5481U, 4598U,
      4682U, 3806U, 3887U, 3820U, 3901U, 6468U, 6534U, 5403U, 5477U, 4598U, 4683U, 3806U, 3888U, 3820U, 3901U},
     {75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,
      267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U, 75U,  267U},
     {24842U, 25034U, 24842U, 25034U, 16667U, 16851U, 8491U, 8683U, 269U, 461U,
      24842U, 25034U, 24842U, 25034U, 16659U, 16851U, 8491U, 8683U, 269U, 461U,
      24842U, 25034U, 24842U, 25034U, 16659U, 16851U, 8491U, 8683U, 269U, 461U},
     {0U, 0U, 25435U, 25619U, 17259U, 17451U, 9163U, 9355U, 845U, 1037U,
      0U, 0U, 25427U, 25619U, 17259U, 17451U, 9163U, 9355U, 845U, 1037U,
      0U, 0U, 25427U, 25619U, 17259U, 17451U, 9163U, 9355U, 845U, 1037U},
     {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
      0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
     {0U, 0U, 25435U, 25619U, 17259U, 17451U, 9163U, 9355U, 845U, 1037U,
      0U, 0U, 25427U, 25619U, 17259U, 17451U, 9163U, 9355U, 845U, 1037U,
      0U, 0U, 25427U, 25619U, 17259U, 17451U, 9163U, 9355U, 845U, 1037U},
     {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
      0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U}}};
constexpr std::array<std::array<std::size_t, 30U>, 9U> kWords{
    {{258U,  258U,  518U,  518U,   1558U,  1558U, 4690U, 4690U, 10022U, 10022U, 258U,  258U,  518U,  518U,   1558U,
      1558U, 4690U, 4690U, 10022U, 10022U, 258U,  258U,  518U,  518U,   1558U,  1558U, 4690U, 4690U, 10022U, 10022U},
     {258U,  258U,  518U,  518U,  1558U, 1558U, 4690U, 4690U, 8994U, 8994U, 258U,  258U,  518U,  518U,  1558U,
      1558U, 4690U, 4690U, 8994U, 8994U, 258U,  258U,  518U,  518U,  1558U, 1558U, 4690U, 4690U, 8994U, 8994U},
     {258U,  258U,  518U,  518U,  1558U, 1558U, 3662U, 3662U, 6167U, 6167U, 258U,  258U,  518U,  518U,  1558U,
      1558U, 3662U, 3662U, 6167U, 6167U, 258U,  258U,  518U,  518U,  1558U, 1558U, 3662U, 3662U, 6167U, 6167U},
     {258U, 258U, 261U, 261U, 273U, 273U, 321U, 321U, 513U, 513U, 258U, 258U, 261U, 261U, 273U,
      273U, 321U, 321U, 513U, 513U, 258U, 258U, 261U, 261U, 273U, 273U, 321U, 321U, 513U, 513U},
     {258U,  258U,  261U,  261U,   1044U,  1044U, 4176U, 4176U, 16704U, 16704U, 258U,  258U,  261U,  261U,   1044U,
      1044U, 4176U, 4176U, 16704U, 16704U, 258U,  258U,  261U,  261U,   1044U,  1044U, 4176U, 4176U, 16704U, 16704U},
     {0U, 0U, 1032U, 1032U, 4128U, 4128U, 16512U, 16512U, 66048U, 66048U,
      0U, 0U, 1032U, 1032U, 4128U, 4128U, 16512U, 16512U, 66048U, 66048U,
      0U, 0U, 1032U, 1032U, 4128U, 4128U, 16512U, 16512U, 66048U, 66048U},
     {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
      0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
     {0U, 0U, 1032U, 1032U, 4128U, 4128U, 16512U, 16512U, 66048U, 66048U,
      0U, 0U, 1032U, 1032U, 4128U, 4128U, 16512U, 16512U, 66048U, 66048U,
      0U, 0U, 1032U, 1032U, 4128U, 4128U, 16512U, 16512U, 66048U, 66048U},
     {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
      0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U}}};
constexpr std::array<std::array<std::uint32_t, 9U>, 9U> kWinners{
    {{0U, 0U, 2U, 4U, 8U, 8U, 18U, 18U, 28U},
     {0U, 0U, 2U, 4U, 8U, 8U, 8U, 8U, 8U},
     {0U, 0U, 2U, 4U, 6U, 6U, 6U, 6U, 6U},
     {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
     {0U, 0U, 0U, 4U, 8U, 8U, 8U, 8U, 8U},
     {UINT32_MAX, UINT32_MAX, 2U, 4U, 8U, 8U, 8U, 8U, 8U},
     {UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX},
     {UINT32_MAX, UINT32_MAX, 2U, 4U, 8U, 8U, 8U, 8U, 8U},
     {UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX}}};
constexpr std::array<std::array<std::size_t, 9U>, 9U> kWinnerSizes{
    {{26492U, 26492U, 24418U, 20282U, 10362U, 10362U, 10356U, 10356U, 10355U},
     {14178U, 14178U, 11906U, 9073U, 4044U, 4044U, 4044U, 4044U, 4044U},
     {6468U, 6468U, 5403U, 4600U, 3806U, 3806U, 3806U, 3806U, 3806U},
     {75U, 75U, 75U, 75U, 75U, 75U, 75U, 75U, 75U},
     {24842U, 24842U, 24842U, 16667U, 269U, 269U, 269U, 269U, 269U},
     {32768U, 32768U, 25435U, 17259U, 845U, 845U, 845U, 845U, 845U},
     {32768U, 32768U, 32768U, 32768U, 32768U, 32768U, 32768U, 32768U, 32768U},
     {32768U, 32768U, 25435U, 17259U, 845U, 845U, 845U, 845U, 845U},
     {2U, 2U, 2U, 2U, 2U, 2U, 2U, 2U, 2U}}};
constexpr std::size_t kReceiptBytes = 2342139U;
constexpr std::size_t kWorkspaceMaximum = 66048U;

void require(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
template <typename Action> void rejected(Action action, std::string_view expected, std::uint32_t& count) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()) == expected, "panel incorrect refusal");
        ++count;
        return;
    }
    throw std::runtime_error("panel expected refusal");
}
void bytes(Bytes& out, std::string_view text) {
    for (char ch : text)
        out.push_back(static_cast<std::byte>(static_cast<unsigned char>(ch)));
}
void u32(Bytes& out, std::uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i)
        out.push_back(static_cast<std::byte>((value >> (8U * i)) & 255U));
}

std::array<Bytes, 9U> sources() {
    std::array<Bytes, 9U> result;
    for (unsigned i = 0U; i < 512U; ++i) {
        const auto code = std::string("bool slot_") + std::to_string(i % 31U) + "(unsigned index){ if(index<" +
                          std::to_string(i % 127U) + ") return table_" + std::to_string(i % 11U) +
                          "[index] == " + std::to_string(i % 17U) + "; return false; }\n";
        bytes(result[0], code);
        const auto day = 1U + i % 24U;
        const auto day_text = (day < 10U ? std::string("0") : std::string{}) + std::to_string(day);
        const auto log = std::string("2026-12-") + day_text + " INFO worker=" + std::to_string(i % 16U) +
                         " epoch=" + std::to_string(i / 16U) + " result=" + (i % 7U == 0U ? "retry" : "ready") + "\n";
        bytes(result[1], log);
        const auto csv = std::to_string(i) + "," + std::to_string((i * 37U) % 997U) + ",\"item_" +
                         std::to_string(i % 31U) + "\"," + std::to_string((i * 13U) % 101U) + "," +
                         (i % 3U == 0U ? "yes" : "no") + "\n";
        bytes(result[2], csv);
    }
    result[3].resize(32768U, std::byte{0});
    std::uint32_t random_state = 0x9e3779b9U;
    for (std::size_t i = 0U; i < 32768U; ++i) {
        result[4].push_back(static_cast<std::byte>(i % 64U));
        result[5].push_back(static_cast<std::byte>(i % 256U));
        random_state ^= random_state << 13U;
        random_state ^= random_state >> 17U;
        random_state ^= random_state << 5U;
        result[6].push_back(static_cast<std::byte>(random_state & 255U));
        const auto paired = (i / 2U) % 128U + (i % 2U == 0U ? 0U : 128U);
        result[7].push_back(static_cast<std::byte>(paired));
    }
    result[8] = {std::byte{1}, std::byte{2}};
    return result;
}
}  // namespace

int main() {
    const auto inputs = sources();
    Bytes receipt;
    receipt.reserve(kReceiptBytes);
    bytes(receipt, "FZCTXP01");
    u32(receipt, 9U);
    u32(receipt, 30U);
    u32(receipt, 9U);
    std::uint32_t eligible = 0U, ineligible = 0U, refusals = 0U;
    for (std::size_t group = 0U; group < inputs.size(); ++group) {
        const auto& original = inputs[group];
        require(original.size() == kSourceSizes[group] && original.size() <= entropy::kMaxSource,
                "panel source extent");
        u32(receipt, static_cast<std::uint32_t>(group));
        u32(receipt, static_cast<std::uint32_t>(original.size()));
        receipt.insert(receipt.end(), original.begin(), original.end());
        std::array<std::optional<Bytes>, 30U> cells;
        for (std::size_t ordinal = 0U; ordinal < kProfiles.size(); ++ordinal) {
            const auto options = kProfiles[ordinal];
            cells[ordinal] = entropy::encode(original, options, original.size());
            u32(receipt, static_cast<std::uint32_t>(ordinal));
            if (!cells[ordinal]) {
                require(kStored[group][ordinal] == 0U && kWords[group][ordinal] == 0U,
                        "panel missing eligible payload");
                ++ineligible;
                u32(receipt, 0U);
                u32(receipt, 0U);
                continue;
            }
            const auto& payload = *cells[ordinal];
            require(kStored[group][ordinal] != 0U && payload.size() == kStored[group][ordinal] &&
                        payload.size() < original.size() && payload.size() >= 4U,
                    "panel complete coded size");
            const flitzzip::GpuRansBlockView view(payload, static_cast<std::uint32_t>(original.size()));
            require(static_cast<unsigned>(view.precision()) == options.precision &&
                        static_cast<unsigned>(view.context_bits()) == options.context_bits &&
                        static_cast<unsigned>(view.segment_shift()) == options.segment_shift,
                    "panel exact options");
            const auto expected_words = (std::size_t{1U} << options.context_bits) +
                                        (static_cast<std::size_t>(std::to_integer<unsigned>(payload[3])) + 1U) * 257U;
            const auto workspace_words = view.model_workspace_words();
            require(workspace_words == expected_words && workspace_words == kWords[group][ordinal] &&
                        workspace_words <= kWorkspaceMaximum,
                    "panel workspace extent");
            std::vector<std::uint32_t> workspace(workspace_words);
            Bytes restored(original.size(), std::byte{0x5a});
            view.decode(restored, workspace);
            require(restored == original, "panel complete stock readback");
            if (group == 0U && ordinal == 8U) {
                require(workspace_words > 0U && payload.size() + 1U < original.size(), "panel negative control shape");
                std::vector<std::uint32_t> short_workspace(workspace_words - 1U);
                Bytes untouched(original.size(), std::byte{0x5a});
                rejected([&] { view.decode(untouched, short_workspace); }, "GPU rANS model workspace is too small",
                         refusals);
                require(
                    std::all_of(untouched.begin(), untouched.end(), [](std::byte b) { return b == std::byte{0x5a}; }),
                    "panel short workspace changed output");
                auto extra = payload;
                extra.push_back(std::byte{0});
                rejected(
                    [&] {
                        const flitzzip::GpuRansBlockView bad(extra, static_cast<std::uint32_t>(original.size()));
                        (void)bad;
                    },
                    "GPU rANS streams do not cover the payload", refusals);
            }
            ++eligible;
            u32(receipt, static_cast<std::uint32_t>(payload.size()));
            u32(receipt, static_cast<std::uint32_t>(workspace_words));
            receipt.insert(receipt.end(), payload.begin(), payload.end());
        }
        // Exercise the actual ordered strict-budget search anew for every
        // nested effort. Compare whole chosen bytes to the individually
        // admitted/stock-decoded candidate, not merely the winner's size.
        for (std::size_t tier = 0U; tier < kCutoffs.size(); ++tier) {
            const auto cutoff = kCutoffs[tier];
            const auto selected = entropy::encode_best(original, std::span(kProfiles).first(cutoff), original.size());
            const auto expected = kWinners[group][tier];
            u32(receipt, static_cast<std::uint32_t>(cutoff));
            if (expected == UINT32_MAX) {
                require(!selected && kWinnerSizes[group][tier] == original.size(), "panel raw fallback");
                u32(receipt, UINT32_MAX);
                u32(receipt, static_cast<std::uint32_t>(original.size()));
            } else {
                require(selected.has_value() && expected < cutoff && selected->ordinal == expected &&
                            cells[expected].has_value() && selected->payload == *cells[expected] &&
                            selected->payload.size() == kWinnerSizes[group][tier],
                        "panel nested exact winner");
                u32(receipt, expected);
                u32(receipt, static_cast<std::uint32_t>(selected->payload.size()));
            }
        }
    }
    require(eligible == 198U && ineligible == 72U && refusals == 2U, "panel complete counts");
    bytes(receipt, "FZCTDONE");
    u32(receipt, eligible);
    u32(receipt, ineligible);
    u32(receipt, refusals);
    require(receipt.size() == kReceiptBytes, "panel exact receipt extent");
    // All reads and controls are complete; the actual full wire bytes are
    // retained in the binary receipt for independent host-side SHA comparison.
    require(std::fwrite(receipt.data(), 1U, receipt.size(), stdout) == receipt.size() && std::fflush(stdout) == 0,
            "panel receipt output");
}

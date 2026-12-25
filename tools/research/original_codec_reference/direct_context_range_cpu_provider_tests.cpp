// Private original row-provider qualification. No production writer or
// archive method assignment, device activation, or timing.
#include "direct_context_range_cpu_provider.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace joined = flitzzip::research::direct_context_range;
namespace entropy = flitzzip::research::rans_reference;
namespace cpu = flitzzip::private_neutron;
using Bytes = joined::Bytes;
using Pair = joined::Pair;
constexpr std::size_t kRowBudget = 4U * 1024U * 1024U;

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

Bytes generated(std::size_t n, std::uint32_t seed, bool structured) {
    Bytes out(n);
    auto state = seed;
    for (std::size_t i = 0; i < n; ++i) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        const auto value = structured ? static_cast<std::uint32_t>((i % 4U) << 6U) | (state & 15U) : state & 255U;
        out[i] = static_cast<std::byte>(value);
    }
    return out;
}

struct Counts {
    std::size_t rows{}, profiles{}, selected{}, absent{}, wire{};
};
struct AuditSession {
    std::span<const std::byte> source;
    joined::CpuRowSession verified;
    Counts& counts;
    AuditSession(std::span<const std::byte> row, Counts& evidence)
        : source(row), verified(row, kRowBudget), counts(evidence) {
        ++counts.rows;
    }
    [[nodiscard]] std::optional<Bytes> operator()(entropy::Options options, std::size_t cap) {
        auto actual = verified(options, cap);
        const auto scalar = entropy::encode(source, options, cap);
        require(actual == scalar, "row candidate exact scalar parity");
        ++counts.profiles;
        if (actual)
            ++counts.selected;
        else
            ++counts.absent;
        return actual;
    }
};
struct AuditProvider {
    Counts& counts;
    [[nodiscard]] AuditSession operator()(std::span<const std::byte> source) const {
        return AuditSession(source, counts);
    }
};

void check(const Pair& pair, Counts& total) {
    Counts local{};
    joined::Work old_work{}, new_work{};
    const auto expected = joined::encode_all(pair, &old_work);
    const auto actual = joined::encode_all_with_provider(pair, AuditProvider{local}, &new_work);
    require(expected == actual && old_work == new_work, "complete historical frame and work parity");
    require(local.profiles == new_work.profile_calls && local.profiles == local.rows * 30U &&
                local.selected + local.absent == local.profiles,
            "every fixed row role observed");
    for (std::size_t level = 0; level < actual.size(); ++level) {
        require(joined::decode_chosen(actual[level]) == pair, "complete frame cold restore");
        if (level != 0U)
            require(actual[level].size() <= actual[level - 1U].size(), "strict earlier level monotonicity");
        local.wire += actual[level].size();
    }
    total.rows += local.rows;
    total.profiles += local.profiles;
    total.selected += local.selected;
    total.absent += local.absent;
    total.wire += local.wire;
}

template <class Action> void refused(Action action, std::string_view expected) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()) == expected, "typed CPU row refusal");
        return;
    }
    throw std::runtime_error("missing CPU row refusal");
}
}  // namespace

int main() {
    try {
        Counts counts{};
        const Pair empty{};
        check(empty, counts);
        require(joined::encode_all_cpu(empty, 0U) == joined::encode_all(empty), "empty uses no CPU row admission");
        const Pair tiny{Bytes{std::byte{1}}, Bytes{std::byte{2}}};
        check(tiny, counts);
        require(joined::encode_all_cpu(tiny, kRowBudget) == joined::encode_all(tiny), "ordinary CPU entry parity");
        Pair repeated{Bytes(4096U, std::byte{65}), Bytes(4096U, std::byte{65})};
        repeated[1][2000] = std::byte{66};
        check(repeated, counts);
        Pair shifted{generated(4096U, 0x71bf27caU, true), {}};
        shifted[1] = shifted[0];
        shifted[1].insert(shifted[1].begin() + 901, 19U, std::byte{42});
        check(shifted, counts);
        const Pair noise{generated(1024U, 0xc025bda1U, false), generated(1024U, 0x2c7d91e3U, false)};
        check(noise, counts);
        Pair maximum{Bytes(65536U, std::byte{31}), Bytes(65536U, std::byte{31})};
        maximum[1][32768] = std::byte{32};
        check(maximum, counts);
        const auto plan = cpu::cpu_rans_workspace_requirements(repeated[0].size());
        const auto boundary = plan.logical_host_bytes + plan.readback_bytes + sizeof(joined::CpuRowSession);
        refused([&] { (void)joined::CpuRowProvider{boundary - 1U}(repeated[0]); },
                "range CPU row workspace is not admitted");
        refused([&] { (void)joined::CpuRowProvider{kRowBudget}(std::span<const std::byte>{}); },
                "range CPU row extent");
        auto accepted = joined::CpuRowProvider{boundary}(repeated[0]);
        const entropy::Options option{8U, 0U, 12U};
        require(accepted(option, repeated[0].size()) == entropy::encode(repeated[0], option, repeated[0].size()),
                "exact named row budget boundary");
        require(counts.rows != 0U && counts.selected != 0U && counts.absent != 0U &&
                    counts.profiles == counts.rows * 30U,
                "complete row controls");
        std::cout << "FLITZ_PRIVATE_CONTEXT_RANGE_CPU rows=" << counts.rows << " profiles=" << counts.profiles
                  << " selected=" << counts.selected << " absent=" << counts.absent << " wire=" << counts.wire
                  << " frames=60 refusals=2 exact=YES writer=NO native_gpu=NO\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "private context range CPU: " << error.what() << '\n';
        return 1;
    }
}

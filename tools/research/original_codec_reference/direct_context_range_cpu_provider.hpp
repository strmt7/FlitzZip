#pragma once

#include "direct_context_range_reference.hpp"
#include "core/private_neutron_rans_encoder.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

// Original private qualification only. Reuses the exact historical FZRANGE2
// frame and scalar decoder; no production kind, version, writer, or device
// activation is assigned. One synchronous CPU session per nonempty row.
// This budget covers named CPU row workspace and readback; existing
// range planning, retained frontiers/frames, allocator and host overhead
// are charged separately. It is not a process memory bound.
namespace flitzzip::research::direct_context_range {
namespace cpu = flitzzip::private_neutron;

class CpuRowSession {
  public:
    CpuRowSession(std::span<const std::byte> source, std::size_t row_budget)
        : plan_(admit(source, row_budget)), encoder_(source, plan_.logical_host_bytes), decoded_(source.size()),
          model_(cpu::kCpuRansMaxModelWords) {}

    CpuRowSession(const CpuRowSession&) = delete;
    CpuRowSession& operator=(const CpuRowSession&) = delete;
    CpuRowSession(CpuRowSession&&) = delete;
    CpuRowSession& operator=(CpuRowSession&&) = delete;

    [[nodiscard]] std::optional<Bytes> operator()(entropy::Options options, std::size_t exclusive_limit) {
        const std::array<cpu::CpuRansCandidate, 1U> candidates{
            cpu::CpuRansCandidate{options.precision, options.context_bits, options.segment_shift}};
        auto selected = encoder_.encode_best_verified(candidates, exclusive_limit, 0U, decoded_, model_);
        if (!selected)
            return std::nullopt;
        if (selected->candidate_index != 0U || selected->payload.empty() ||
            selected->payload.size() >= exclusive_limit ||
            selected->verification.complete_bytes != selected->payload.size() ||
            selected->verification.payload_bytes != selected->payload.size() ||
            selected->verification.used_model_words > model_.size())
            atom::refuse("range CPU verified row result");
        return std::move(selected->payload);
    }

  private:
    [[nodiscard]] static cpu::CpuRansWorkspaceRequirements admit(std::span<const std::byte> source,
                                                                 std::size_t row_budget) {
        if (source.empty() || source.size() > atom::kMax)
            atom::refuse("range CPU row extent");
        const auto plan = cpu::cpu_rans_workspace_requirements(source.size());
        // Count the complete wrapper as conservative named extra storage.
        // The encoder's plan already includes the encoder itself.
        if (plan.logical_host_bytes > row_budget || plan.readback_bytes > row_budget - plan.logical_host_bytes ||
            sizeof(CpuRowSession) > row_budget - plan.logical_host_bytes - plan.readback_bytes)
            atom::refuse("range CPU row workspace is not admitted");
        return plan;
    }

    const cpu::CpuRansWorkspaceRequirements plan_;
    cpu::CpuRansEncoder encoder_;
    Bytes decoded_;
    std::vector<std::uint32_t> model_;
};

struct CpuRowProvider {
    std::size_t row_budget;
    [[nodiscard]] CpuRowSession operator()(std::span<const std::byte> source) const {
        return CpuRowSession(source, row_budget);
    }
};

[[nodiscard]] inline Frames encode_all_cpu(const Pair& pair, std::size_t row_budget, Work* observed = nullptr) {
    return encode_all_with_provider(pair, CpuRowProvider{row_budget}, observed);
}

}  // namespace flitzzip::research::direct_context_range

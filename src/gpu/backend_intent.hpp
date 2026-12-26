#pragma once

#include "core/result.hpp"

#include <cstdint>

namespace flitzzip {

// A closed, in-process request state. Values encode the two independent
// caller flags; they are not stored in an archive or sent to a device.
enum class BackendIntent : std::uint8_t {
    Automatic = 0,
    CpuForced = 1,
    HipRequired = 2,
    Contradictory = 3,
};

enum class BackendRequestOrigin : std::uint8_t {
    NativeApi,
    CommandLine,
};

enum class BackendRouteAction : std::uint8_t {
    Cpu,
    Hip,
    ProbeHipDevice,
    RefuseCpuOnlyBlocks,
    RefuseHipNotBuilt,
    InvalidIntent,
};

// Purpose: Convert the independent request flags to exactly one state.
// Inputs: The caller's requirements only; no hardware observation.
// Outputs: A complete four-state classification with no I/O or allocation.
[[nodiscard]] inline constexpr BackendIntent classify_backend_intent(bool hip_required, bool cpu_forced) noexcept {
    const unsigned int code = (hip_required ? 2U : 0U) + (cpu_forced ? 1U : 0U);
    return static_cast<BackendIntent>(code);
}

// Purpose: Project an already classified request into the only allowed next action.
// Inputs: The closed intent, whether payload blocks require CPU, and whether HIP was compiled.
// Outputs: A pure route decision. Only automatic compatible HIP may request a device probe.
[[nodiscard]] inline constexpr BackendRouteAction classify_backend_route(BackendIntent intent, bool cpu_only_blocks,
                                                                         bool hip_compiled) noexcept {
    switch (intent) {
    case BackendIntent::CpuForced:
        return BackendRouteAction::Cpu;
    case BackendIntent::HipRequired:
        if (cpu_only_blocks) {
            return BackendRouteAction::RefuseCpuOnlyBlocks;
        }
        return hip_compiled ? BackendRouteAction::Hip : BackendRouteAction::RefuseHipNotBuilt;
    case BackendIntent::Automatic:
        return cpu_only_blocks || !hip_compiled ? BackendRouteAction::Cpu : BackendRouteAction::ProbeHipDevice;
    case BackendIntent::Contradictory:
        return BackendRouteAction::InvalidIntent;
    }
    return BackendRouteAction::InvalidIntent;
}

// Purpose: Admit a satisfiable request at every entry point before work.
// Inputs: Caller flags and the origin of the established diagnostic contract.
// Outputs: The admitted state; a conflict or unknown origin raises GpuError.
// This boundary never probes hardware, opens paths or selects a fallback.
[[nodiscard]] inline BackendIntent admit_backend_intent(bool hip_required, bool cpu_forced,
                                                        BackendRequestOrigin origin = BackendRequestOrigin::NativeApi) {
    if (origin != BackendRequestOrigin::NativeApi && origin != BackendRequestOrigin::CommandLine) {
        throw GpuError("unknown backend request origin");
    }
    const auto intent = classify_backend_intent(hip_required, cpu_forced);
    if (intent != BackendIntent::Contradictory) {
        return intent;
    }
    const char* const diagnostic = origin == BackendRequestOrigin::CommandLine
                                       ? "--require-gpu and --force-cpu are mutually exclusive"
                                       : "cannot require AMD HIP while forcing the CPU codec";
    throw GpuError(diagnostic);
}

}  // namespace flitzzip

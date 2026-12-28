// Original, explicitly selected research primitive dependency profile.
// The absent profile retains the historical external reference route exactly.
// Do not mix translation units using different selected profiles in one
// linked target. The clean V3 implementation is a separate private target.
#pragma once

#if defined(FLITZ_RAM_CLEAN_PHRASE_PROFILE)
#if FLITZ_RAM_CLEAN_PHRASE_PROFILE != 1
#error "Only explicit clean phrase profile value 1 is admitted."
#endif
#include "../../private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp"
#include "../../private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp"
namespace flitz::research::selected_phrase_dependencies {
namespace phrase = flitz::research::owned_phrase;
namespace wire = flitz::research::owned_wire;
inline constexpr auto ordinary = phrase::ordinary_effort;
inline constexpr bool clean = true;
}  // namespace flitz::research::selected_phrase_dependencies
#else
#include "self_phrase_lanes_reference.hpp"
namespace flitz::research::selected_phrase_dependencies {
namespace phrase = flitzzip::research::self_phrase;
namespace wire = flitzzip::research::direct_atom;
inline constexpr auto ordinary = phrase::kEfforts[8U];
inline constexpr bool clean = false;
}  // namespace flitz::research::selected_phrase_dependencies
#endif

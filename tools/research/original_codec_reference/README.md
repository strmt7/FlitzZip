# Original codec reference experiments

Research-only standalone references, not a released FlitzZip method. Existing native archive formats, structured/maximum/portfolio/density modes, archive readers, HIP backend and development comparators remain unchanged.

This directory retains distinct original scalar rANS encoding, complete direct atom absolute/gap frames, context-only profile selection and arbitrary immutable-base exact direct ranges. The candidate grammars are separate research markers; none is adopted by the native archive serializer. All comparisons charge complete candidate frames, preserve strict raw/older-frame fallback where declared, and restore every selected byte using the bounded decoder. The original rANS payload is checked with the existing stock reader, not a substitute decoder. Full entropy-optimal parsing, general corpus superiority, Windows behavior, GPU output parity, timing and physical memory residency are not claimed.

The exact headers and standalone test translation units were independently exercised in strict portable C++20 and separate address/undefined-behavior sanitizer runs (leak detection excluded), alongside the exact existing `src/core/rans_block.cpp`. Build each test translation unit as its own executable against that source with include paths for `src`, `tests/cpp` (where needed) and this directory; use an owned out-of-tree output directory. In particular:

- `original_rans_reference_tests.cpp`: stock and independently authored complete wire vectors, options, size/bounds/tie checks.
- `direct_atom_reference_tests.cpp`: initial and extended complete absolute-frame oracles, maximal geometry and strict malformed controls.
- `direct_atom_gap_reference_tests.cpp`: old absolute and new mixed complete wire controls, full-cost ties and maximal geometry.
- `original_rans_context_panel_tests.cpp`: binary receipt of nine authored sources, 270 profile cells and 81 ordered prefix winners.
- `direct_base_range_reference_tests.cpp`: binary receipt of twelve complete directional/fallback frames, bounded discovery and optimal fixed raw-token price controls, malformed frames.
- `context_natural_driver.cpp`: the standalone POSIX-owned file-custody diagnostic harness, which has an independent `--selftest` synthetic mode; its researcher-selected external cohort, run manifests and outputs are not included. Other inputs require separate rights and provenance review. This harness is not a Windows product build target.

These experiments use no new supplier codec, model or external training-data dependency. Published test/source identity does not establish product or release qualification. First-published owner-owned original expression is scoped only by the separate notice in [LICENSING.md](../../../LICENSING.md). No existing product dependency, application license, independent grant, method ID, CMake target or release policy changes here.

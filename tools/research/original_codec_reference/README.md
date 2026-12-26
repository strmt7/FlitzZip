# Original codec reference experiments

Research-only standalone references, not a released FlitzZip method. Existing native archive formats, structured/maximum/portfolio/density modes, archive readers, HIP backend and development comparators remain unchanged.

This directory retains distinct original scalar rANS encoding, complete direct atom absolute/gap frames, context-only profile selection, arbitrary immutable-base exact direct ranges, a joined context-coded range frontier, and separate immutable shared phrase-pool experiments. The joined frontier retains the exact earlier complete-frame winner on ties and admits new candidates only when the full stored frame is strictly smaller. The candidate grammars are separate research markers; none is adopted by the native archive serializer. All comparisons charge complete candidate frames, preserve strict raw/older-frame fallback where declared, and restore every selected byte using the bounded decoder. The original rANS payload is checked with the existing stock reader, not a substitute decoder. Full entropy-optimal parsing, general corpus superiority, Windows behavior, GPU output parity, timing and physical memory residency are not claimed.

The exact headers and standalone test translation units were independently exercised in strict portable C++20 and separate address/undefined-behavior sanitizer runs (leak detection excluded), alongside the exact existing `src/core/rans_block.cpp`. Build each test translation unit as its own executable against that source with include paths for `src`, `tests/cpp` (where needed) and this directory; use an owned out-of-tree output directory. In particular:

- `original_rans_reference_tests.cpp`: stock and independently authored complete wire vectors, options, size/bounds/tie checks.
- `direct_atom_reference_tests.cpp`: initial and extended complete absolute-frame oracles, maximal geometry and strict malformed controls.
- `direct_atom_gap_reference_tests.cpp`: old absolute and new mixed complete wire controls, full-cost ties and maximal geometry.
- `original_rans_context_panel_tests.cpp`: binary receipt of nine authored sources, 270 profile cells and 81 ordered prefix winners.
- `direct_base_range_reference_tests.cpp`: binary receipt of twelve complete directional/fallback frames, bounded discovery and optimal fixed raw-token price controls, malformed frames.
- `direct_context_range_reference_tests.cpp`: binary receipt of seven authored pairs at ten cutoff levels, both admitted directions, 143 complete frames including one maximum-size source case, exact earlier-frame ties, bounded work counters and 32 refusal controls. No natural-cohort result is asserted for this joined reference.
- `direct_context_range_cpu_provider_tests.cpp`: six authored pairs with 16 nonempty raw/transformed row sessions and 480 fixed-profile trials at the identical strict incumbent cap; 13 retained CPU row improvements and 467 absences match the historical scalar bytes exactly. Both portable profiles produced 60 identical complete historical/CPU frames (55,398 total frame bytes), exact cold restoration and two directed CPU row-admission refusals. The existing scalar default, private FZRANGE2 wire/reader and earlier ties remain unchanged; the named per-row budget is not a process memory bound. No native writer, device or natural-corpus claim.
- `self_phrase_lanes_tests.cpp` and `self_phrase_lanes_neutral.py`: original private same-window prior-match and four-lane entropy qualification. The strict and sanitized portable profiles produced identical authored receipts for 8,190 binary windows, ten fixed effort graphs, six extent/distance boundaries, four complete private frames (83, 83, 85 and 173 bytes; 424 body bytes total), four retained entropy lanes, two strict incumbent/tie controls and 35 refusals. The independent neutral enumerator verified each tiny match graph, exact minimum admitted raw-lane price, canonical lane bytes and cold frame restoration (164,098 logical bytes across tiny windows and complete frames). Its `pure` or `packet <absolute owned receipt>` modes use only authored data for these controls. The private `FZSPH001` marker is not a shipping method ID; the named work limits are not whole-process resource bounds. No historical-corpus ratio, timing, production writer/default, native GPU or release claim.
- `flat_immutable_phrase_pool_tests.cpp`: ten authored subjects, seven complete selected raw phrase frames, three held subjects, 8,001 bounded tiny brute-force cases, 42 refusal controls and complete-frame tie/larger controls. The pool is immutable and shared across the two members.
- `flat_phrase_gap_context_tests.cpp`: twelve authored subjects at ten cutoff levels, 492 semantic role references to 56 unique complete frames, two independent complete-frame tie/larger controls, 8,001 tiny cases for each of two raw parser costs and 46 refusal controls. The gap/context grammar retains the exact earlier context/raw-phrase/level winner unless a complete candidate is strictly smaller. These authored synthetic results establish no natural-corpus superiority.
- `context_natural_driver.cpp`: the standalone POSIX-owned file-custody diagnostic harness, which has an independent `--selftest` synthetic mode; its researcher-selected external cohort, run manifests and outputs are not included. Other inputs require separate rights and provenance review. This harness is not a Windows product build target.
- `lexical_substitution_reference.hpp`, `lexical_substitution_reference_tests.cpp` and `lexical_natural_driver.cpp`: original bounded immutable per-window lexical substitution, using the existing scalar rANS/context reference and bounded reader. The private `FZLEX001` frame carries its own dictionary and both integrity checks. The strict and ASan/UBSan portable profiles matched six authored cases, 24 transforms, 16 complete selected-frame comparisons and 13 refusals; leak detection was not assessed. A separate optimized portable run measured the same fixed 42 owner-associated historical source windows (1,992,809 logical bytes): identical-framing original entropy baseline 983,850 bytes, selected lexical candidate 818,865 bytes, saving 164,985 bytes (16.77%), 42 wins, zero ties/losses. Both frames were decoded byte-for-byte in the same pinned driver. These are cohort-specific complete-frame sizes, not a held-out, speed, GPU, native archive or product superiority claim. The natural driver admits at most 64 KiB from stdin; other inputs require independent rights and provenance review. Source windows, private result frames and run manifests are not distributed. The reference does not add a native method ID or change a product default.

- `blocksort_reference.hpp` and `blocksort_reference_tests.cpp`: original bounded implementation
  of the known sentinel-based cyclic block-sort and reversible recency transform. Earlier fresh
  strict and ASan/UBSan tests checked 9,840 exhaustive ternary rows against an independent cyclic
  ordering oracle, three 65,536-byte maximum rows and eight directed refusals. No novel-primitive
  or compression-ratio claim is made for this reference alone.
- `lexical_split_reference.hpp` and its test retain the exact older lexical incumbent and
  separately encode bounded dictionary and token rows with fixed restart alternatives. In an
  earlier strict and sanitized exploratory run, 16 authored rows took 18,129 complete raw-baseline bytes,
  an older complete lexical incumbent of 6,173 bytes, and a selected 5,359 bytes (nine wins,
  seven ties); all 240 complete offered frames were cold-restored. Separately, twelve frozen
  4 KiB natural windows had 31,569 complete incumbent bytes and twelve ties: this experiment
  did not improve that natural cohort.
- `blocksort_group.hpp`, `rank_remap_group.hpp` and their separate tests retain the previous
  original lexical and phrase references. The earlier exact exploratory twelve-window natural
  comparison (49,152 logical bytes, one complete group) measured 30,992 bytes for the strongest
  earlier shared lexical/phrase incumbent, 17,455 for R2 block-sort, and 16,773 for R3 rank
  remap, with every offered representation cold-restored. The R3 result saves 14,219 bytes
  (45.88%) against that earlier original incumbent, not against established codecs. The same
  windows in one complete stream measured 15,232 bytes for XZ 9e with a 1 MiB dictionary and
  15,495 for Zstandard 19; both are smaller than R3 here. Entire-group and separately decodable
  rows do not have equivalent random access. These are exploratory cohort-specific comparisons,
  not a held-out, novelty, speed, memory, GPU, archive-method, retail or default claim.

The standalone research-only CMake project is not included by the product build. Configure it
with `cmake -S tools/research/original_codec_reference -B <owned-output-directory>`, build and
use CTest in that owned build tree. Its four default tests need no natural source files. The
group and rank-remap test executables separately admit the exact literal `--fixed-cohort`
argument only for the historical experiment: the caller must first admit the twelve exact
private 4 KiB source identities and rights in an owned working directory containing
`input/role-01.bin` through `input/role-12.bin`. Neither those private bodies nor generated
frames are distributed. The final eleven formatted source roles were independently checked for
lexical identity, anchored comments, fixed directives and byte-identical formatting idempotence.
A separate fresh strict and ASan/UBSan direct regression completed 34 commands: ten fresh
translation units, 72 ordered project dependencies, eight links, eight default synthetic runs,
four explicit fixed-cohort runs and four invalid-argument refusals. All expected outputs matched
byte-for-byte across the two profiles. The separate standalone CMake/CTest execution remains
unassessed here; no local CMake tool was available in that direct regression.

These experiments use no new supplier codec, model or external training-data dependency. Published test/source identity does not establish product or release qualification. First-published owner-owned original expression is scoped only by the separate notice in [LICENSING.md](../../../LICENSING.md). No existing product dependency, application license, independent grant, method ID, CMake target or release policy changes here.

## Two-buffer LF inverse CPU reference

`lf_list_rank.hpp` and `lf_list_rank_tests.cpp` provide a separate original CPU
reference for the existing sentinel block-sort inverse. The reference constructs
the checked LF permutation, cuts its primary edge, doubles successor distances
using two disjoint node buffers, and requires complete reachability, unique
output positions, and exact primary termination before accepting a scatter.

The independently formatted, unchanged-token source passed a fresh direct
GCC C++23 strict-warning and ASan/UBSan regression: six successful compile,
link, and run commands across the two profiles, with identical typed results.
Each profile accepted 9,840 original tiny cases and 363 arbitrary-input cases,
refused 1,643 malformed cases, and exercised three maximum cases of 65,537 rows
in 16 rounds. The maximum named pair of node buffers occupies 1,048,592 bytes;
the corresponding node updates are 1,048,592. These figures are bounded model
counts, not measurements of total scratch memory, device execution, speed,
compression ratio, or product performance. LeakSanitizer was outside this run.

This reference is not included in the existing standalone project's four
CMake/CTest default targets or its pinned workflow; no product archive method,
GPU backend, format, default dispatch, installation, or release changes are
introduced. The existing serial inverse and historical experiments are retained.

## GPU-shaped LF inverse CPU model (research only)

`tile_rank_order.hpp` retains the earlier original deterministic 16-bin stable
rank-sort reference. `lf_gpu_shape.hpp` and `lf_gpu_shape_tests.cpp` add a separate
bounded staged CPU implementation of the LF inverse: stable tile rank and
histogram, exclusive bin prefixes and checked bases, exact original LF
permutation, two immutable pointer-jump buffers with per-row sticky status,
independently revalidated original LF distance recurrence, and a stable five-pass
rank sort before disjoint ownership and gather. Both tile widths (128 and 256)
produce identical accepted bytes to the existing CPU reference; malformed
input and staged state are refused rather than publishing partial output.

The exactly formatted sources and current published scalar/block-sort donors
passed a fresh GCC C++23 strict-warning and ASan/UBSan direct regression: six
successful compile, link and run commands, with all five source roles in each
project dependency list and identical typed output. Each profile checked 19,686
original cases, 726 arbitrary accepted and 3,286 arbitrary refused cases, 12
boundary cases, 32 geometry, 26 grid, 34 jump-fault and 26 ownership controls
across both widths. Maximum 65,537 rows and 16 jump rounds give 1,048,592 row
updates. The maximum named LF model buffers are 4,205,628 and 3,678,268 bytes
for widths 128 and 256 respectively, excluding the separate sorter workspace,
host transfer buffers and physical allocation. LeakSanitizer was outside this
regression. These are bounded CPU proof/model counts, not GPU execution, device
memory, timing, compression-ratio or product-performance measurements.

This standalone research source is not part of the existing four CMake/CTest
default targets or pinned workflow. No product format, archive method, default
dispatch, installation, release or third-party dependency is changed. The prior
scalar LF reference remains independently available.

## LF GPU dispatch ledger and shader source (research only)

`lf_gpu_dispatch_ledger.hpp` and its separate controls model exact prospective LF allocation identities, role extents, stage/view bindings and monotonic dispatch generations. The model requires a current successful event record after the named launch/readback sequence, exact completion authority, independent data/status and ownership facts, and a distinct five-pass sorter join. Unknown completion or a semantic refusal is terminal; no subsequent dispatch is admitted. No native event, resource, GPU allocation, API, compiler or provider is invoked by this portable model.

The selected exactly formatted ledger and its test passed a fresh GCC C++23 strict-warning and ASan/UBSan direct regression: six successful compile, link and execution commands, exact two source roles in each dependency list, and identical typed output. Each profile checked fourteen valid geometry cases, eleven invalid geometry cases, eighteen proposal refusals, eight unknown-retirement refusals, five known semantic-proof refusals and sixteen sorter refusals, across eight stages and twenty-one roles. LeakSanitizer was outside this run. These are prospective host-authority model controls, not native completion or hardware memory results.

`lf_gpu_shape_shader.hlsl` is separate original source only for sixteen fixed width/stage profiles (128/256 lanes, eight stages). Its bounded row/tile/bin arithmetic, convergent stage-one barriers, exact structured-view dimensions and recurrence/ownership/gather guards belong to the same numerical design, with separate immutable ping-pong roles. These source-level profiles have not been compiled, reflected, validated or run on any device. The prospective twenty-one named LF-only role extents total at most 5,254,208 or 4,726,848 bytes for widths 128 or256 respectively, excluding the separate sorter, control buffer, host transfers/canaries and physical allocations. A future host must independently verify every role, extent, status, stage transition, record and full readback before publishing even private outputs. No GPU runtime, timing, compression ratio or product performance claim is made.

This separate research source is not included in the existing standalone project's four default CMake/CTest targets or pinned workflow. No product format, archive method, default dispatch, installation, release or third-party dependency is changed. The earlier CPU references and qualified scope remain independently available.

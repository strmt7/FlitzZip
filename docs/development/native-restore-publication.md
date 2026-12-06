# Native restore publication performance

## Scope and measured bottleneck

Native version-18 history keeps exact original paths and recovery bounds,
but full restoration of many small files has substantial per-file
publication overhead on the current Win64/Wine development host. It is
not sufficient to optimize codec throughput alone. The explicit
`--validate-before-publish` workflow writes into a private operation
tree, inspects the completed output when requested, checks destination
conflicts, and publishes verified files. Its ordinary per-file direct
counterpart remains the default. Neither mode promises rollback once
final merging starts.

The first baseline used seven frozen cohorts from the published
history and packed/compact studies. All 98 actual complete direct,
staged and selected restores recovered every expected file and
preserved the unrelated file in occupied destinations. The baseline
fresh-root medians were 5.913/16.704 s direct/staged for the 2,474-file
authored history and 9.728/29.225 s for the 4,096-file tiny control.
Archive SHA-256 values match the earlier creation receipts.

## Stage 1: own output at the correct transaction boundary

Native full and selected registry routes now borrow the same
`ExtractionDestination` used by other adapters. Its optional active
directory transaction identifies the exact private root. A member
output transaction retains normal per-file publication for direct
extraction, or writes directly into that existing unpublished tree.
The native streaming reader still verifies the complete member CRC
and closes the output; history verifies each reconstructed original.
Directory creation and exact member names retain their existing
contract. An interrupted private extraction discards the unpublished
operation tree. This does not alter the final merge, overwrite policy,
archive wire bytes, compression profiles, or requested decode backend.

The actual matched study alternated both executables, both restore
modes, and missing versus occupied roots. Each full lane has three
samples; the first sample also restores a selected original. Every
one of the 196 outcomes recovered exact expected SHA-256 values.
CLI wall time includes process dispatch, decode, publication and
final merge; it is not a kernel or archive-only decode time.

| Cohort / files | Direct, missing root old → new | Staged, missing root old → new | Staged, occupied root old → new |
| --- | ---: | ---: | ---: |
| Authored history / 2,474 | 5.277 → 5.907 s | 17.241 → 15.387 s | 16.698 → 14.708 s |
| Zstd history / 568 | 1.312 → 1.487 s | 4.171 → 4.094 s | 4.307 → 3.771 s |
| LZ4 history / 228 | 0.621 → 0.656 s | 1.866 → 1.523 s | 1.629 → 1.613 s |
| Opaque / 36 | 0.180 → 0.187 s | 0.339 → 0.292 s | 0.353 → 0.301 s |
| Authored folder / 847 | 3.031 → 3.035 s | 7.066 → 6.106 s | 7.053 → 6.203 s |
| Tiny opaque / 4,096 | 10.269 → 9.731 s | 29.021 → 25.383 s | 28.649 → 27.028 s |
| LZ4 folder / 71 | 0.382 → 0.384 s | 0.702 → 0.728 s | 0.687 → 0.623 s |

The 14 direct full-restore wall and internal timing ranges overlap. Thirteen of 14 staged
medians improve; six staged comparisons have non-overlapping favorable
ranges. The small LZ4-folder missing-root staged loss is retained and
its ranges overlap. The unfavorable direct medians on some histories
are also retained. The earlier baseline medians for the authored and
Zstd histories (5.913 and 1.482 s) are close to the new matched medians,
which illustrates the host's observed variation. An additional 30
alternating direct restores (five pairs per cohort) recovered exact
bytes with overlapping ranges. Old → new medians were 5.729 → 5.732 s
for authored history, 1.469 → 1.469 s for Zstd history, and
9.627 → 9.710 s for the tiny opaque tree. These development results do
not qualify physical Windows performance.

The eight existing density history archives and nine earlier packed/
compact folders also reproduce their complete archive hashes and
recover full and two selected originals through staged extraction.
All 70 standard and 120 structured practical profile control runs
retain their exact archive hashes; all 21 and 24 timing ranges overlap.
The 26 focused tests, independent current and prior wire fixtures and
staged selected-member fixtures pass. Optional CPU research on/off
produces identical CLI bytes.
[Complete development receipt](../benchmarks/cpu-native-staged-restore-dec06.json).

### Hosted Windows long-path correction

The packaged Windows restore check for the first staged checkpoint
(`1ade113`, run `47616578536`) reached a matched-digest native
overwrite restore whose private member pathname exceeded the ordinary
Win32 path limit. The filesystem canonicalization result had lost the
extended-length spelling that the former per-file reservation supplied.
The staged output transaction now restores the native absolute spelling
before existence checks, directory creation and stream opening. The
direct path and final merge remain unchanged.

The focused regression exercises both ordinary native and two-hop
history full/selected private output at extended-length member paths,
checks the native spelling and reads back exact bytes. Wine's separate
very-long-root canonicalization and final directory relativization
limits prevent it from qualifying that full long-path merge; the
existing hosted package matched-digest test remains the end-to-end
Windows gate. The corrective commit `c5ddcd0` passed that actual
package step and the full hosted CPU workflow `47618856953`,
including portable/installed restoration, GUI and non-installed
research. All 27 focused tests, independent prior/current native
wire fixtures, three matched-digest normal final restores and 21
staged frozen-cohort outcomes pass locally with exact archive/readback
hashes. [Correction receipt](../benchmarks/cpu-native-staged-long-path-dec06.json).
Retain the earlier performance receipt as development evidence, not
successful hosted qualification of its original build.

## Stage 2: remove redundant final merge work

The Windows final merge formerly moved an already complete private file
into another private per-file reservation, then opened, flushed and
moved it again to the final path. It now normalizes the final path,
pins both parent chains with the existing directory-chain owner,
prepares and opens the original private file, flushes it and moves it
directly into place. The ordinary direct file transaction shares the
flush helper but retains its original reservation. The non-Windows
bounded-copy route, preflight, overwrite, timestamp and cancellation
contracts are unchanged.

The corrected stage-1 executable is the comparator, not the earlier
long-path-failing build. The new 196 actual matched native workloads
all recover exact bytes, including selected originals. Each full
comparison has three alternating samples; the wall time includes
final publication.

| Cohort / files | Direct, missing old → new | Direct, occupied old → new | Staged, missing old → new | Staged, occupied old → new |
| --- | ---: | ---: | ---: | ---: |
| Authored history / 2,474 | 5.999 → 6.193 s | 5.902 → 5.847 s | 15.082 → 13.002 s | 15.262 → 12.373 s |
| Zstd history / 568 | 1.447 → 1.537 s | 1.589 → 1.477 s | 3.948 → 3.247 s | 3.825 → 3.124 s |
| LZ4 history / 228 | 0.686 → 0.659 s | 0.620 → 0.610 s | 1.553 → 1.458 s | 1.694 → 1.461 s |
| Opaque / 36 | 0.183 → 0.185 s | 0.211 → 0.184 s | 0.301 → 0.320 s | 0.366 → 0.286 s |
| Authored folder / 847 | 2.982 → 2.859 s | 2.868 → 2.774 s | 6.052 → 5.685 s | 5.972 → 5.690 s |
| Tiny opaque / 4,096 | 9.431 → 9.795 s | 9.366 → 9.553 s | 26.843 → 22.356 s | 25.102 → 22.463 s |
| LZ4 folder / 71 | 0.405 → 0.375 s | 0.359 → 0.418 s | 0.648 → 0.600 s | 0.623 → 0.613 s |

Thirteen of 14 staged medians improve, five with disjoint favorable
ranges. Thirteen of 14 direct ranges overlap and the Zstd occupied
comparison has a disjoint favorable range. The small opaque staged
missing-root loss and LZ4 folder occupied direct loss both have
overlapping ranges. These are development observations, not physical
Windows storage qualification.

The 56 actual compatibility restores independently check every file,
archived modification times (within two seconds), empty directories
and preservation of unrelated occupied-root files. All are exact.
Each staged lane has three alternating samples per executable.

| Cohort / format | Staged, missing old → new | Staged, occupied old → new |
| --- | ---: | ---: |
| Authored folder / ZIP | 5.875 → 5.584 s | 6.007 → 5.568 s |
| Authored folder / TAR.ZST | 6.261 → 5.446 s | 6.097 → 5.760 s |
| Authored folder / 7z | 6.813 → 5.881 s | 6.320 → 5.820 s |
| Tiny opaque / TAR.ZST | 30.192 → 26.391 s | 29.278 → 25.720 s |

All eight staged compatibility medians improve, seven with disjoint
favorable ranges. All eight direct compatibility samples are exact;
one per executable and cohort is insufficient for a timing claim.
The ordinary-attribute and exact timestamp test passes. A
separate exploratory read-only fixture produced the same prior and
new Wine diagnostic, before publication; it is not evidence for a
new regression or successful Windows read-only qualification. Retain
physical Windows attribute/storage revalidation.

Fifty additional alternating direct restores (five pairs per cohort)
all match exact output and have overlapping wall ranges. The old → new
medians are 5.927 → 5.688 s for authored history, 1.453 → 1.518 s
for Zstd history, 0.811 → 0.722 s for LZ4 history,
9.287 → 9.415 s for the tiny tree and 0.386 → 0.362 s for occupied
LZ4 folder. There is no confirmed material direct regression.

All eight existing density history archives and all nine packed/compact
folders reproduce their previous complete SHA-256 and recover full and
two selected originals through staged extraction and independent
readback. The 70 ordinary and 120 structured practical controls retain
their previous complete hashes. All 21 ordinary timing ranges overlap;
23 of 24 practical ranges overlap, with the one disjoint wall-time
comparison favorable (air-quality level nine, 0.586 → 0.536 s).
All 36 focused tests (27 native, two publication and seven compatibility
timestamp cases), independent prior/current wire and staged selected
member fixtures pass. The optional CPU research switch produces
identical CLI bytes and the probe is outside installation.
[Complete development receipt](../benchmarks/cpu-direct-quarantine-merge-dec06.json).

The initial hosted MSVC build of this checkpoint (`6171d79`, workflow
`47625099698`) rejected the test fixture's C++20 file-clock conversion
API. The fixture now uses its existing private file's recorded clock
value minus 48 hours, as in other Windows timestamp tests. It still
requires exact preserved time after publication; no production source
or archive behavior changes. The corrected timestamp, cancellation and
extended native private-member tests pass locally. Corrective commit
`74e77de` passes the full manually dispatched hosted CPU package
[workflow 47625873725](https://github.com/strmt7/FlitzZip/actions/runs/47625873725),
including the actual portable/installed restoration and GUI/research
checks. Lint and component contracts also pass. Physical Windows
storage and performance qualification remain separate.

## Follow-up: measure residual final merge cost

A bounded parent-pair session could reuse the existing directory
pins for adjacent members with exactly the same source and target
parents. The final inventory is sorted by relative path. Limit this
to one pair, release before a different pair or cleanup, and leave
per-file output checks, writable preparation, flush and rename
unchanged. Only adopt it if matched complete native and compatibility
workflows have a broad positive result without direct regressions.

A later new-root whole-directory publication could remove substantially
more per-file work, but it is a distinct contract: staging would need
to be beside an absent destination, then published once only after all
verification. The current owned directory reservation and existing-root
merge must not be weakened. Treat this as a separate design and require
physical Windows storage qualification before relying on its claims.
No GPU work or release is part of these checkpoints.

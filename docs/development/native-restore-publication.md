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

The existing Windows final merge moves an already complete private
file into another private per-file reservation, then opens, flushes and
moves it again to the final path. The next independent checkpoint should:

1. Keep the existing inventory, conflict preflight, directory creation,
   overwrite policy, source identity and final per-file publication.
2. Reuse the existing final and source parent ownership, ordinary file
   validation, writable-attribute normalization, flush and verified
   move. Avoid the intermediate private per-file reservation/move when
   the source is already within the owned operation tree.
3. Leave the non-Windows bounded-copy route and ordinary direct file
   transaction unchanged. Keep final timestamp behavior.
4. Repeat the same seven matched native restore cohorts. Add real ZIP,
   TAR.ZST and 7z staged full restores, explicit empty directories,
   archived modification times, occupied-root replacement and preserved
   unrelated files. Use normal public restore paths and exact bytes.
5. Require bounded cancellation, exact complete outputs and no material
   practical regression on direct or compatibility controls before
   publishing the checkpoint. Record every timing result, including losses.

A later new-root whole-directory publication could remove substantially
more per-file work, but it is a distinct contract: staging would need
to be beside an absent destination, then published once only after all
verification. The current owned directory reservation and existing-root
merge must not be weakened. Treat this as a separate design and require
physical Windows storage qualification before relying on its claims.
No GPU work or release is part of these checkpoints.

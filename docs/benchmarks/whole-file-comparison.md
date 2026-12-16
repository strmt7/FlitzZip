# Proposed single-file comparison

This test plan supplements the
[comparative methodology](../comparative-benchmark-methodology.md) and
[benchmark permissions](../benchmark-permissions.md). It reports no results.
A small-file test cannot establish sustained throughput.

## 1. Size and recovery

Register exact commands, order, input revisions and stop conditions first.
Pin one Windows host, FlitzZip release build, tool versions and executable
hashes. Record OS, hardware, driver, runtime and effective settings. Keep
default threading and power settings. Monitor load, temperature and memory
headroom. Require an independent timeout.

Before compression, verify both proposed inputs, UnicodeData.txt and Natural
Earth land GeoJSON, at their registered revisions. Select the file with the
lexicographically smaller raw SHA-256 digest. Use that unchanged file as
`source.bin` throughout.

| Group | Proposed comparison | Settings |
| --- | --- | --- |
| C | FlitzZip Standard, FLZIP | 1–9 with `--force-cpu` |
| G | FlitzZip Standard, FLZIP | 1–9 with `--require-gpu` |
| N | FlitzZip Neutron Star, FLZIP | 9 with `--require-gpu` |
| Z | Zstandard, ZST | 1, 3, 9, 19, 22 |
| L | 7-Zip, 7z with LZMA2 | 1, 5, 9 |
| B | bsc, CPU block sorting | Coder modes 0, 1, 2 |

Start with C5, G5, Z3, L5, B1 and N9, in order. Complete all 30 settings
without timing. For each, create a new file and separately restore **that
exact output** with its producer. For FlitzZip, set `--compression-level`
on creation, keep the same backend for extraction and omit
`--verify-after-write`. For N9, add `--neutron-star` only on creation.

Check actual routing. Forced CPU must report no GPU work. HIP must report
GPU use, launches and positive chunk counts only in the requested direction.
Independently verify device selection and completion.

Count the complete file, including framing, metadata and checksums. Require
exactly one restored file matching the original in length, every byte and
SHA-256. Report expansion and plateaus. This tests byte recovery, not
equivalent metadata preservation.

Advance only after 30 valid pairs. A larger file is a valid result. Stop on
errors, unsafe conditions, cancellation, missing evidence or incomplete
shutdown. Retain failed and pending rows without retries.

## 2. Small-file latency

Either input fits one default FlitzZip block. Rehearse without timing, then
calibrate in forward and reverse order using C/G levels 1, 5 and 9 and all
N/Z/L/B settings. Time create and restore separately from immediately before
process launch to observed exit. Include startup, transfers and I/O. Check
output afterward. Caches may be warm.

In `tools/bench.ps1`, the `-Mode Filesystem` smoke mode reports MiB/s
of **input**. `CompressMiBs` counts original bytes; `VerifyMiBs` and
`ExtractMiBs` count complete archive bytes. A smaller archive can therefore
produce a lower reported extraction rate for the same recovery time.
Compare restored bytes per second using the original length and the
external restore clock above, not internal smoke-test times or averages
of the reported rates. One MiB is 1,048,576 bytes.

Use only the two timed calibration passes. For each setting take the larger
complete file size and the median create time. For each metric, find the
minimum in each of C, G, Z, L and B. The largest group minimum sets its
ceiling. N9 competes without setting either limit.

- Within the byte ceiling, select the fastest setting per group and compare
  median create time.
- Within the time ceiling, select the smallest setting per group and compare
  maximum bytes.

Break selection ties by the other metric, then median restore time, then
fixed setting ID. Freeze selections. For each distinct lineup rehearse
without timing, then complete all six balanced rounds. A comparison
ceiling is not a timeout. Never stop or add rounds because of a miss.
The safety and failure stops above still apply.

Both settings must meet the ceiling in calibration and again in validation.
Across the six timed rounds, one oversized file fails the byte cut; the
time cut tests the median, not the slowest run. Average the middle two
times without rounding. A miss leaves that pair unscored at that cut.
Report restore times, ranges and ties. A shared ceiling is not equality.
Call CPU and HIP sizes equal in validation only if one complete length
holds for both in every round. Matching maxima alone are not enough.

## 3. Held-out throughput

Register a separate study with disjoint development and test files. Include
text, numeric records, mixed binaries and already-compressed data across
block and chunk boundaries. Choose settings on development files only.

Repeat exact recovery checks. Report original bytes per second separately
by workload, setting and direction. Require at least five samples for each
combination, each at least one second and totaling at least ten seconds.
Never pad or duplicate files to qualify. Short runs show latency only.

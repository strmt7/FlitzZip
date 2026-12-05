# Exact frequent-word palette and dense residual research

The [structure-aware comparison](literal-column-research.md) identified a
specific remaining weakness: OpenZL 0.3.0 beats the earlier hybrid numeric
candidate on GLOBE middle and both real ERSST grids. Three attempted
[spatial, bit-width and exponent alternatives](cpu-candidate-research.md#rejected-second-axis-prediction-oracle)
did not justify a wider search. This separate CPU research candidate
addresses repeated exact word patterns before predicting nearby dense
values. It is neither product FLZIP nor an installed codec.

## Independent representation and bounded admission

Dictionary and run-length encodings are established techniques (see
[Parquet encodings](https://parquet.apache.org/docs/file-format/data-pages/encodings/)).
Here the palette is inferred from an untyped byte block, and its tokens
separate repeated bit patterns from the dense original-order residual
sequence. Repeated fills or sentinel words no longer interrupt prediction
of the other values. Every palette entry is an exact original word,
including any particular IEEE sign, zero, NaN or other bit pattern.
No numerical conversion and no third-party algorithm implementation is used.

- Consider little-endian widths 2/4/8 over up to three aligned 32 KiB
  samples. Rank exact words by frequency (ties by value), and consider
  the top 1/4/16 distinct values, omitting duplicates. Require at least
  20% coverage in aggregate. A candidate sample that cannot reach 20%
  coverage uses its raw byte length in the score.
- Encode one token per complete word: zero denotes a dense literal,
  one through sixteen denote the corresponding original palette word.
  Compare actual raw-token and compact global token-bit-plane frames;
  choose the smaller. Preserve the remaining words in original order.
- Compare actual delta-bit-plane and XOR-bit-plane dense frames on the
  samples. Count the palette words, 11-byte stream header, complete
  checksummed token/dense frames and unchanged partial-word tail. At
  least 10% aggregate savings and majority sample wins are required.
  Select at most one full palette candidate; full coverage must still
  reach 20% and the complete payload must save at least 3% against the
  ordinary raw/Zstd baseline.
- The explicit combined policy retains the smaller *actual* complete
  record of the earlier hybrid and selected palette lanes, not a guess
  based on their names or numeric effort. At most two full transform
  trials per block. Keep `hybrid` and `palette` independently selectable;
  there is no production default change.

## Actual scratch feasibility and adverse controls

The schema-informed `FZPV` oracle knows only the physical word width and
may count all full-block values, try each palette size, and compare dense
ordinary/shuffle/delta-bit-plane/XOR-bit-plane frames. It creates 20
complete scratch archives across the ten pinned real numeric arrays:
264 actual candidate frame inversions and 264 generated exact checks.
The sampled `FZPS` follow-up receives no width or value hints, uses the
bounded selector described above, and creates 30 actual archives across
all 15 earlier numeric and ordinary controls at levels 1/5. It evaluates
480 aggregated sample-plan scores and makes eight full palette trials.
All complete archives independently restore every byte.

The earlier [exact numeric input manifest](../benchmarks/corpora/cpu-research-dec05.json)
pins the same literal terrain and derived measurement arrays used by the
native probes and by the official Zstd 1.6.0, 7-Zip 26.06 and OpenZL
v0.3.0 peer comparisons. No new input or peer binary is acquired here.

| Source | Best existing hybrid modeled bytes | Best oracle FZPV | Best sampled FZPS | Best OpenZL actual |
| --- | ---: | ---: | ---: | ---: |
| GLOBE middle | 852,874 | 771,570 | 771,570 | 807,420 |
| GLOBE late | 4,460,444 | 5,717,989 | 6,586,152 | 4,853,217 |
| Household first F64 | 1,231,389 | 2,583,548 | 3,119,887 | 1,866,875 |
| Household last F64 | 1,259,722 | 2,626,485 | 3,130,345 | 1,938,394 |
| Household first voltage | 339,575 | 564,788 | 564,788 | 329,628 |
| Household last voltage | 317,966 | 534,363 | 534,363 | 317,212 |
| ERSST 2001 | 325,585 | 295,194 | 295,259 | 297,467 |
| ERSST 2024 | 332,767 | 295,249 | 297,341 | 301,544 |
| Air-quality first F64 | 290,653 | 658,846 | 710,589 | 411,547 |
| Air-quality last F64 | 291,656 | 662,031 | 713,650 | 429,780 |

The sampled plans select width two, palette size one on both GLOBE
middle blocks and width four, palette size four on both ERSST grids.
All choose delta bit planes for the dense sequence. Those three results
beat even the stronger typed OpenZL peer without type hints. The
GLOBE late, household/air binary arrays and five ordinary or opaque
controls remain at their ordinary *palette-lane* frames; the combined
policy must retain the earlier numeric/decimal wins. Do not compare a
palette-only policy to the hybrid's existing favorable results as if
one replaced the other.

## Native optional implementation and independent readback

The existing `FLITZZIP_BUILD_CPU_RESEARCH=ON` target adds `palette` and
`hybrid-palette` (diagnostic schema `v5`, kind ten). The exact native
payload contains the one-byte palette count, token-plane flag and
residual kind, two four-byte frame extents, exact palette words,
checksummed token frame, optional checksummed dense frame and original
word tail. No dense frame is written when every word belongs to the
palette. All payload bytes, the ten-byte outer descriptor, modeled file
wrapper and filename are charged. The executable evaluates no external
schema in the positional diagnostic and writes no archive there. Separate
[actual FZC1 research modes](scratch-archive-research.md) materialize these records.

The sample frequency vector is bounded by the 96 KiB admitted sample
extent. Only the sixteen most frequent runs are retained. A narrow
16-bit histogram avoids sorting that bounded domain; wide sample values
are sorted contiguously. The codec shares the token frames between the
two dense predictor trials for each sample. At most 111 actual sample
frame calls (including ordinary samples) and one full palette trial
per block; the combined policy adds at most the original hybrid's 33
sample frames and one full trial. The selected full palette token and
dense workspaces are independently bounded by source words and the
8 MiB block. Peak process-memory qualification is still required.

### Native size and speed evidence

The exact Win64 LLVM Release baseline completes 1,056 verified
in-memory record runs on all 24 pinned numeric, literal and ordinary
control inputs. Rotate `hybrid`, `palette`, and `hybrid-palette` at
levels 1/5, five timed trials after warmup; also preserve every earlier
plain, text, fixed/mixed lexical and hybrid record descriptor. The
combined policy matches the per-block minimum of *both* independently
measured native lanes in every case. The three new native wins are:

| Input | Previous native hybrid | Best native combined (1/5) | Best Zstd | Best tuned 7z | Best OpenZL |
| --- | ---: | ---: | ---: | ---: | ---: |
| GLOBE middle | 852,874 | 773,133 | 1,156,742 | 865,465 | 807,420 |
| ERSST 2001 | 325,585 | 291,272 | 401,758 | 332,209 | 297,467 |
| ERSST 2024 | 332,767 | 294,754 | 407,133 | 338,109 | 301,544 |

The new candidate is 9–11% smaller than the earlier hybrid on these
three sources, 27–33% smaller than the best tested Zstd frames, and
2–4% smaller than the independently tuned OpenZL profiles. Combined
with the earlier decimal and terrain results, the optional native
families now beat the measured OpenZL profile sizes on eight of the
ten real binary-array inputs. Both voltage arrays remain adverse;
ordinary text and opaque controls also preclude an overall superiority
claim. These are modeled complete native record sizes with actual
checksummed payloads, not installed-app archives or elapsed-time wins.

The baseline token-plane conversion and word reassembly were too
expensive. The optimized version gathers eight selected token bits per
64-bit group, uses a 2 KiB exact expansion table for restore, specializes
one-value partitioning and fixed-width word copies, and replaces the
16-bit sample sort with the exact bounded histogram. Additional
independent tests check all 256 possible first packed token bytes.
A separate 1,632 old/new readbacks on the same 24 cases preserve every
record descriptor, source CRC, policy choice and modeled size. The
optimized `--self-test` reports 5,557 numeric, 68 decimal, 25 numeric
codec, 33 literal, seven literal codec, 281 palette transform-coordinate
and three palette codec checks.

| Input, level | Baseline/optimized combined create (ms) | Baseline/optimized restore + CRC (ms) |
| --- | ---: | ---: |
| GLOBE middle, 1 | 68.80 / 66.43 | 55.17 / 29.99 |
| GLOBE middle, 5 | 138.43 / 128.92 | 55.11 / 29.13 |
| ERSST 2001, 1 | 15.06 / 14.85 | 2.80 / 1.88 |
| ERSST 2001, 5 | 32.93 / 31.00 | 2.52 / 1.36 |
| ERSST 2024, 1 | 15.25 / 14.83 | 2.56 / 1.59 |
| ERSST 2024, 5 | 37.87 / 35.60 | 2.50 / 1.45 |

All six combined restore ranges improve disjointly. The word/token
optimizations do not change the serialized layout. The initial
combined level-five first-voltage control (which uses the prior decimal
record, not the new palette) has worse disjoint creation and restore
ranges. Repeat that case and its hybrid control, both GLOBE winning
levels, ERSST 2024 level five, and the two later controls (air last F64
and middle household text, where a local selector check overlapped
part of the initial timing series). Another 168 exact readbacks use
11 timed pairs after warmup. The adverse first-voltage creation medians
are now 33.215/31.182 ms (overlapping ranges 27.195–50.548 and
26.667–51.219); restore medians 2.409/2.300 ms also overlap.
Both GLOBE repeats retain disjoint restore improvement (55.249/32.124
and 54.571/30.097 ms), and ERSST 2024 level five repeats at
2.546/1.557 ms with disjoint ranges. All other repeated control ranges
overlap. This is a research optimization with retained adverse samples,
not a general claim of zero performance regression.

The explicit combined policy still does extra work on inputs where the
palette is not useful, and its optimized restoration is slower than the
previous hybrid on the three winning sources. Native RAM-only and full
process-memory qualification on the strong Windows CPU, followed by
explicit policy and wire decisions, remain necessary. No GPU or default
product code changes. The baseline/optimized executable hashes are
`382d703ec108e455657582877ad63fa9e036d90b8eb55468fdd75913eb210c55`
and `f9f5a3a7bbc8af873fb45cc5b9d7dbe5b7a9eb5cc9513f213ea9042fb4bf50ce`,
using the same pinned Zstd runtime under Wine. All 2,856 process
readbacks, scratch records and scripts are retained locally.

## Reproduce the native research matrix

The new standard-library-only measurement driver consolidates the
previous one-off local rotation scripts. Build the optional target
using the [native research build instructions](cpu-candidate-research.md#native-development-probe).
Place exact pinned input files under one local directory; the driver
checks the input manifest, original SHA-256, byte extent and independent
source CRC before measurement, checks source identity again afterward,
and checks the executable, adjacent `libzstd.dll` and manifest hashes
at both ends. Missing or different input bytes are not a benchmark
substitute. It never acquires data or changes the product build.

```powershell
python tools/research/measure_candidates.py `
    --probe out/research-cpu/Release/flitzzip_numeric_research.exe `
    --manifest docs/benchmarks/corpora/cpu-research-dec05.json `
    --input-root out/research-inputs --output out/research-measurement.json `
    --policy hybrid --policy palette --policy hybrid-palette --level 1 --level 5
```

For literal input research, use `literal-research-dec05.json` with
`--policy plain --policy text --policy text-numeric --policy text-mixed`.
For the exact unified portfolio comparison, add
`--policy hybrid-palette --policy text-mixed --policy portfolio`
as described in [the portfolio guide](portfolio-candidate-research.md).
Use repeatable `--case NAME` to select only deliberately named inputs.
The default geometry is 8 MiB, five measured rotations per lane after
one warmup, with one process executing at a time. Explicitly choose
`--block-kib 64` through `8192` (powers of two) for geometry sweeps.
Run high-effort ordinary controls separately (`--policy plain --level 19
--level 22`); increase the per-invocation `--timeout-seconds` for
long-running inputs only, with the input and total extent limits intact.
The driver requires a new output path and never replaces an existing
receipt. The no-write default can optionally be followed by
[actual FZC1 materialization](scratch-archive-research.md#reproduce-actual-archives-and-independent-decoding).
It checks exact per-record and complete modeled size accounting,
source CRCs, policy trial bounds, repeat determinism, text size monotonicity
and combined minima when those lanes are measured. It retains raw trials,
warmup flags, internal encode/restore-CRC and whole-process wall time,
plus measured median and range. It does not measure process memory or
claim strong-PC performance on its own.

Four local receipt/rotation contracts pass; an actual local Win64
cross-build smoke through Wine exercises seven policies on two pinned
sources (28 verified invocations, 14 summaries). The separate optional
native MSVC package step runs the same Python contracts and direct
native driver smoke with seven policies on a tiny owned fixture. No
release package or existing installed application is modified.

## Exact wide-word sample rejection

The palette selector previously widened every 32-bit sample word to
64 bits and sorted all wide-word samples to recover the top sixteen
exact frequencies. The follow-up retains the actual 32/64-bit word
type and counts each word in one of 1,024 bounded hash buckets during
the same input pass. This is not an approximate top-word selector.
An exact word's frequency is never greater than its bucket count,
regardless of collisions. If sixteen times the largest bucket count
is below one fifth of the sampled word count, no admitted palette
can meet the existing 20% coverage gate. Only in that proven case
does the selector skip sorting. Otherwise the same exact sort, count,
tie-breaking and subsequent compressed-frame selection apply.

This avoids sorting the unique wide-word controls and halves the
32-bit sample vector extent (at most 96 KiB instead of 192 KiB), with
a separate 4 KiB bucket array. The 64-bit sample vector extent is
unchanged. These are logical allocations, not full process memory.
Four native tests distinguish unique 32/64-bit samples from the
exactly 20% coverage boundary; equality must not be pruned.

The Win64 Release research executable
`4f8e0d23a2db1c93149420eadc56b749350536bfff44afcd4df7c025a8e26432`
regenerates all 384 published-policy actual archive SHA-256 values,
including all portfolio files, plus the 48 heterogeneous archives
and six boundary cases. Native verify, fresh restore and independent
reader comparisons remain exact. Another 192 positional observations
compare the actual descriptors, sample-frame, screened-width and
full-trial counters, all identical before and after.

The 576-file paired verified-create and restore comparison covers
all 24 pinned inputs, both hybrid-palette and portfolio policies,
six rotated pairs (five timed). Median per-input internal create
changes are -1.0% for hybrid-palette and -1.8% for portfolio;
whole-process changes are -1.9% and +0.8%. The seven ordinary
hybrid-palette controls have a median internal create change of
-6.4%; the seven literal controls initially show +7.9%. An additional
168-file 12-pair repeat on the literal controls gives -1.6% internal
and -0.1% wall create changes. No measured adverse timing range is
disjoint in either series. Restore code is unchanged; some restore
medians are worse, including portfolio whole-process +3.5% and
the literal-control repeat +8.7%. These overlapping ranges do not
justify a restore claim. Keep the exact algorithmic work and sample
storage reduction, not a universal speed assertion. The installed
product and default build remain unchanged.

## Compact packed-token readback

The later [actual-file recovery refinement](scratch-archive-research.md#compact-actual-file-recovery-and-retained-decoder-storage)
counts dense words directly in packed token planes and restores
small token groups without an expanded full-block token vector.
All earlier exact archive hashes remain unchanged. The memory
reduction is deterministic; the paired timings and adverse controls
are recorded separately in the actual-file evidence.

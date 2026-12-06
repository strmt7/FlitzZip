# Exact decimal-origin and interleaved numeric research

This follow-up to the [first CPU numeric study](cpu-candidate-research.md)
addresses its strongest adverse controls: real household measurement
arrays that ordinary byte/bit planes could not compress better than tuned
Zstd or 7z. This is still a non-installed development-only probe. Neither
`.flzip` nor the default product compression policy has changed.

## Research and representation

The [ALP SIGMOD 2024 paper](https://ir.cwi.nl/pub/33334) and the
[September 2026 Apache Parquet ALP description](https://parquet.apache.org/blog/2026/09/22/alp-adaptive-lossless-floating-point-encoding-in-apache-parquet/)
identify decimal-origin IEEE floating-point data as a useful compression
class. [Parquet encodings](https://parquet.apache.org/docs/file-format/data-pages/encodings/)
also describe established byte-stream splitting. These are existing ideas,
not a claim that FlitzZip invented decimal-to-integer coding. Our independent
research implementation combines a bounded bitwise admission screen,
channel-lag discovery, exact byte recovery and ordinary-frame fallback for
untyped archive blocks. It does not copy an ALP implementation or use
Parquet's wire, and it does not require a database schema.

For independently recoverable 8 MiB research blocks, test binary32 and
binary64 words. For each possible decimal scale 10^0 through 10^6:

1. Admit a finite value only if rounding the scaled number gives an integer
   of magnitude at most 2^52 **and** converting it back at the original IEEE
   precision yields identical source bits. The source bytes, not closeness,
   decide acceptance. A nonmatching value is never quantized.
2. Choose the smallest scale with at least 95% exact bitwise matches across
   up to three aligned 32 KiB sample windows and on a majority of those
   windows. The native implementation first rejects impossible widths by
   positive IEEE magnitude bounds: positive zero or a finite nonzero value
   of magnitude between half of 10^-6 and 2^52. This necessary condition
   cannot exclude any word accepted by the admitted scale mapping.
3. Compare lags 1 through 16 using at most 4,096 integer codes per probe.
   Exceptions have a zero code. The Python study ranks the mean log of the
   unsigned zigzag residual magnitude; the native version uses integer
   residual bit widths. Prefer the smallest lag within 95% of the strongest
   gain, requiring majority improvement and at least half a bit per word
   in aggregate. Evaluate lag one and the detected lag as actual sampled
   frames (at most four plans across both widths).
4. Pack exact integer codes at the smallest signed width 1, 2, 4 or 8 bytes.
   Apply modular delta/zigzag independently within each channel and arrange
   its byte planes. Preserve incomplete final rows as literal packed words
   and incomplete original IEEE words as unchanged bytes. Store a bitmap
   and original words for every exception, including negative zero, NaN
   payloads, infinities, subnormals and unmatched high-precision values.
5. Compare actual checksummed Zstd sample frames with ordinary samples.
   Require a 10% aggregate improvement and majority wins, and try only
   one full transform. The native intermediate must be strictly smaller
   than the original block, including every exception and header byte;
   a complete candidate must save at least 3% or ordinary raw/Zstd wins.

The floating operations are restricted to the default IEEE round-to-nearest
mode. The prototype checks that mode, bounds conversion before any cast,
classifies nonfinite source bits without interpreting their payloads, and
verifies every recovered source byte and an independent original CRC. It
uses x64 baseline SSE2 rounded integer conversion in the optimized native
build, with ordinary `nearbyint` in the portable path. Before a product
wire decision, define a canonical, reproducible decimal-to-IEEE conversion
for all supported readers; do not rely on the calling process's implicit
rounding environment or on lossy/fast-math compiler options.

## Exact sources and independent holdout

The original [numeric input manifest](../benchmarks/corpora/cpu-research-dec05.json)
contains the pinned UCI household binary derivations, GLOBE, ERSST,
ordinary text, project, compressed and opaque controls. The six new
winning comparisons are on the **same original derived array bytes** as
all peers, not a comparison of a converted CSV size to the original CSV.

A new independent measurement domain uses Song Chen (2017), *Beijing
Multi-Site Air Quality*, UCI Machine Learning Repository,
[DOI 10.24432/C5RK5G](https://doi.org/10.24432/C5RK5G), under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), accessed
December 5, 2026. The [official dataset](https://archive.ics.uci.edu/dataset/501/beijing+multi+site+air+quality+data)
contains hourly pollutant and weather measurements from 12 monitoring
sites. We selected the lexicographically first and last station CSV
members, Aotizhongxin and Wanshouxigong, before comparing sizes.

Each member contains 35,064 chronological rows. For every row, serialize
these eleven fields in order as little-endian IEEE binary64: `PM2.5`,
`PM10`, `SO2`, `NO2`, `CO`, `O3`, `TEMP`, `PRES`, `DEWP`, `RAIN`, `WSPM`.
Use the original row's numeric string conversion and turn `NA` into the
canonical quiet NaN; do not discard rows. Each derived input is exactly
3,085,632 bytes. Date, station and categorical fields are not part of
this derived array; this is not a claim to restore the original CSV.
The outer publisher ZIP SHA-256 is
`b04da438b2f331ac0ffd45aebdfec0d20d2367feb5f6948c4b1f7ce1191e33c4`.
The exact inner ZIP, two source member and derived file identities are
tracked in the manifest, with attribution. No input payload is shipped.

## Actual serialized scratch results

The independent Python scratch format `FZIT` has a 22-byte file header,
UTF-8 filename, 15-byte block descriptor (kind, source width, lag,
original/intermediate/stored extents), actual payloads and original CRC.
The decimal payload charges six header bytes (scale, integer width,
exception count), integer planes, exception bitmap and raw exception
words and the tail. Every selected complete archive is decoded separately
and compared to the exact source; every tested full candidate is also
independently inverted. The research matrix creates 80 scratch archives
on the existing 13 inputs (ordinary, sampled, and eligible known-width
channel/decimal oracle comparisons), plus 12 scratch archives on the two
new independent site arrays. Their 26 actual product/peer archives are
also verified and extracted against the exact input SHA-256.

The original dictionary and high-effort controls are retained. The same
official Zstd 1.6.0 suite uses levels 1/5/9/19/22 with default and long27
windows, one thread and checksums. 7-Zip 26.06 uses ultra LZMA2 and the
explicit width-informed delta filter when applicable. No numeric effort
is assumed equivalent across applications. The new air-quality inputs
also use the exact `ecd3b7c` product source, forced CPU, effort five,
one worker and verified publication.

| Input | Actual FLZIP effort 5 | Best official Zstd 1/5/9/19/22 | Best 7z ultra / Delta | Python sampled decimal level 1 | Python sampled decimal level 5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Household first F64 | 2,725,144 | 2,046,949 | 1,687,602 | 1,231,356 | 1,240,546 |
| Household last F64 | 2,780,642 | 2,036,520 | 1,690,707 | 1,259,555 | 1,263,879 |
| Household first voltage F32 | 564,841 | 509,299 | 419,862 | 341,554 | 339,578 |
| Household last voltage F32 | 534,416 | 475,078 | 397,930 | 318,788 | 317,974 |
| Air-quality first F64 | 710,642 | 509,405 | 406,762 | 296,455 | 290,642 |
| Air-quality last F64 | 713,703 | 511,504 | 408,138 | 297,580 | 291,654 |

The automatic prototype finds scale 3/lag 7 on all interleaved household
binary64 blocks, scale 2/lag 1 on voltage binary32, and scale 1/lag 11 on
both previously unseen air-quality site arrays. Its complete archive
sizes are 33–43% below the strongest Zstd frames and 19–29% below the
strongest 7z archive on these six decimal-origin arrays. The standalone
Zstd peer does not charge a filename/header wrapper, so its size comparison
is conservative. These results do not establish superiority on arbitrary
floating-point data or on original text files.

Channel-only shuffle/delta/XOR at known widths and candidate lags did
not improve either household F64 input at these efforts: the exact decimal
mapping, not channel permutation alone, accounts for the new advantage.
The independent ERSST reconstructed binary32 inputs do not pass the decimal
sample threshold; their earlier equal-length numeric representation remains
better than the new decimal oracle. GLOBE integer arrays, project TAR,
literal household text, opaque, IEEE and compressed controls all retain
ordinary frames in the sampled decimal study (the separate earlier terrain
and grid transforms are still useful). No production wire or default change
follows from these diagnostics.

## Native development implementation

The existing `FLITZZIP_BUILD_CPU_RESEARCH=ON` target now supports `decimal`
and `hybrid` in addition to `plain`, `sampled` and `oracle`. The ordinary
product still does not build or install the research executable. The
native probe's `decimal` intermediate uses a seven-byte header (scale,
packed width, lag, exception count); actual original/intermediate extents
come from the ten-byte record descriptor and the checksummed Zstd frame
content size. Intermediate size must be strictly smaller than the decoded
block. The separate `hybrid` policy compares both transform families on
one shared sample baseline, evaluates at most 33 sample frames and only
one full candidate per block. The native probe serializes records in
memory and independently consumes them; `modeled_file_bytes` charges
all record bytes plus the modeled 22-byte file wrapper and filename. It
writes no archives in the positional diagnostic. The separate [actual FZC1
research modes](scratch-archive-research.md) and Python scratch format are distinct.

The new code has independent exact known payload bytes, signed zeros,
multiple raw NaN/infinity/subnormal words, partial words and channel rows,
lag screens, compactness refusal and pinned-runtime record readbacks.
No third-party product dependency, wire kind or release content is added.
The canonical product build explicitly sets the research option OFF, so
an old CMake cache cannot accidentally enable it. Reconfiguring the
cross build with this option OFF removes the target; its install graph
also excludes the target when enabled. The rebuilt ordinary CLI remains
byte-identical to the previous default-only relink
(`40fee0c17d69897c0f1dcf4d3a6c65b6d5d2d5d42c596c7ebc42905c1652fb72`),
which differs from the `ecd3b7c` baseline only in the two PE linker
timestamps already documented in the first research record.

### Native exactness and creation cost

The scalar and baseline-SSE2 Win64 LLVM Release probes use the same pinned
Zstd 1.5.7 runtime and the same RAM-backed sources under Wine. All 540
three-lane rotations (five timed trials after warmup) and 60 previous/new
sampled-policy equivalence runs recover every byte and match independent
source CRCs. The optimized conversion retains identical selected record
mode, width, original/stored extent and modeled size to the scalar version
at both tested levels on all 15 inputs. In a separate Linux-host transform-
only dual-build diagnostic, the exact scalar and SSE2 sources produce the
same plans on all 24 source blocks. All 18 admitted compact intermediate
pairs, totaling 47,966,648 bytes, agree byte for byte and reconstruct the
original source. This is stronger than a size-only result.

| Input | Scalar / SSE2 level-one create (ms) | Scalar / SSE2 level-five create (ms) |
| --- | ---: | ---: |
| Household first F64 | 297.81 / 87.69 | 414.75 / 200.13 |
| Household last F64 | 299.28 / 87.60 | 395.94 / 188.33 |
| Household first voltage F32 | 48.10 / 9.83 | 63.15 / 22.75 |
| Household last voltage F32 | 45.31 / 10.70 | 62.84 / 24.62 |
| Air-quality first F64 | 54.75 / 16.76 | 85.22 / 42.53 |
| Air-quality last F64 | 58.17 / 18.77 | 80.28 / 40.03 |

All six inputs at both levels have disjoint scalar/SSE2 creation ranges.
No ordinary source or existing sampled-policy representation changes.
The ordinary same-level codec is still faster in the winning decimal
classes; the benefit is a much better achieved ratio at modest effort.

The separate 72-run high-effort rotation uses the same pinned runtime,
independent 8 MiB records and source bytes, with three timed trials after
warmup. Independent official Zstd 1.6.0 size receipts remain separate.

| Input | Native decimal 1 modeled bytes | Best official Zstd bytes | Same-runtime plain 22 modeled bytes | Create decimal 1 / plain 19 / plain 22 (ms) | Restore+CRC decimal 1 / plain 19 / plain 22 (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Household first F64 | 1,231,389 | 2,046,949 | 2,096,758 | 81.92 / 7,751.28 / 7,986.90 | 22.49 / 23.83 / 25.15 |
| Household last F64 | 1,259,722 | 2,036,520 | 2,099,604 | 89.80 / 7,206.11 / 7,378.24 | 23.02 / 22.19 / 22.80 |
| Household first voltage | 341,543 | 509,299 | 509,317 | 21.33 / 429.10 / 362.51 | 2.57 / 2.69 / 3.34 |
| Household last voltage | 318,785 | 475,078 | 475,025 | 11.69 / 379.11 / 391.97 | 2.45 / 2.56 / 2.53 |
| Air-quality first F64 | 296,447 | 509,405 | 509,462 | 16.91 / 1,157.24 / 1,146.14 | 3.80 / 3.70 / 3.59 |
| Air-quality last F64 | 297,582 | 511,504 | 511,620 | 17.94 / 1,394.20 / 1,534.12 | 4.88 / 3.65 / 3.96 |

The high-effort ordinary level-22 creation ranges are disjoint and
roughly 17–97 times the native decimal level-one intervals on these six
specific arrays. The exact representation is also smaller, but there
is no universal restoration benefit; the last air-quality restore is
slower in this series. Source reads, original CRC and byte-comparison
work are outside the timers. These are not installed application timings,
not claims about native-machine throughput or process peak memory.

### Combined one-full-trial selector

The final shared-selector implementation runs 720 four-lane rotations on
all 15 inputs, two levels, six repetitions including warmup. All records
recover exact bytes and CRC. The refactored separate `sampled`, `decimal`
and `plain` lanes retain the corresponding prior selected descriptors
and sizes. The combined `hybrid` lane matches the **per-block minimum**
of those three independently measured representations in all 30
input/effort comparisons, while still attempting no more than one full
candidate per block. It uses no type hint. This observed minimum is not
an algorithmic guarantee for untested data: sampled ranking can miss a
better full candidate. The full ordinary fallback always remains.

| Input | Hybrid modeled bytes level 1 | Hybrid modeled bytes level 5 | Level-one plain / hybrid creation ms |
| --- | ---: | ---: | ---: |
| GLOBE middle | 852,874 | 882,704 | 17.04 / 30.00 |
| GLOBE late | 4,469,878 | 4,460,444 | 56.94 / 105.89 |
| Household first F64 | 1,231,389 | 1,240,540 | 44.09 / 82.44 |
| Household last F64 | 1,259,722 | 1,265,738 | 45.03 / 90.12 |
| Household first voltage | 341,543 | 339,575 | 4.50 / 10.74 |
| Household last voltage | 318,785 | 317,966 | 5.09 / 11.96 |
| ERSST 2001 | 331,654 | 325,585 | 1.73 / 7.01 |
| ERSST 2024 | 335,788 | 332,767 | 1.78 / 6.74 |
| Air-quality first F64 | 296,447 | 290,653 | 10.28 / 19.42 |
| Air-quality last F64 | 297,582 | 291,656 | 10.58 / 20.61 |
| Project TAR | 253,564 | 213,821 | 3.62 / 3.86 |
| Opaque control | 16,777,276 | 16,777,276 | 11.31 / 12.26 |
| IEEE edge/tail | 200 | 195 | 0.25 / 0.25 |
| Literal household text | 3,172,602 | 3,342,040 | 55.14 / 57.24 |
| Already compressed | 213,920 | 213,920 | 0.18 / 0.56 |

The five ordinary controls retain their plain record representation but
still pay admission overhead. In particular the small compressed control
has disjoint adverse level-one ranges; the opaque level-five medians are
16.51 versus 20.83 ms with narrowly overlapping ranges. These are
reasons to keep the experiment explicit and separate from the default
archive policy. The native hybrid result is a practical architectural
candidate across grid and decimal measurement domains, not a universal
compressor or release claim.

The exact final hybrid executable SHA-256 is
`3fa22cb019e412daaec1bf3a233cc719e0c35fd399d10e173ef41e569f10362f`.
It passes 5,546 numeric forward/inverse coordinate checks, 68 decimal
exactness checks and 25 actual pinned-runtime serialized record checks.
The initial scalar and optimized separate-policy binaries have SHA-256
`df3d2c31161ebb0e24026817eaa0a33ea511759264193ef2e904cbd29e9c6764`
and `4bad39b2b6b19e05e1936e602b284938d4cf2ab7db235360624ef89be4b61dfb`,
respectively. Raw exact-source/input manifests, command rotations, dual-build
code and output remain under `competitive-cpu/dec05-decimal-research`.
Local changed-scope clang-format, CMake, Markdown, YAML, PowerShell grammar,
refactor and workflow-selection checks pass. The build-receipt contract
passes 45 tests with two platform skips. The broader native argument and
MSI invocation contracts cannot complete on this Linux host (native
`CommandLineToArgvW`/Windows Installer are unavailable); their unchanged
Windows consumers remain in hosted validation. No test is weakened or
claimed to pass on the wrong platform.

## Remaining implementation gates

1. Native MSVC correctness is selected in the hosted CPU package workflow
   as a **separate build** after product package validation. It must not
   install the research target or change the qualified build receipt.
   Repeat on the maintainer's exact strong-PC Release toolchain.
2. Measure sustained, native RAM-only full application and isolated codec
   create/restore/verification, with actual process peak memory, on the
   pinned sources and additional independently licensed numeric and
   ordinary holdouts. Evaluate source and transformed buffer lifetimes,
   interleaved and unique/mixed blocks, and actual worker budgets.
3. Decide whether a new explicit structured-numeric policy is justified.
   Before any versioned reader/writer, specify canonical integer/IEEE
   rounding, packed-width ranges, extent admission, bitmap/exception
   ordering and partial-tail semantics. Maintain independent exact-byte
   fixture readback across implementations; keep every prior FLZIP and
   GPU stage contract unchanged.
4. Integrate only a separately versioned CPU representation with explicit
   user selection and ordinary fallback. Qualify format routing, full and
   selected recovery, checksum publication, worker/memory admission and
   complete native CPU package lifecycle. No GPU work, product wire change
   or release is performed by this research checkpoint.

### Rejected extra bit-plane layout for compact integer codes

A later isolated `FZDB` oracle repacks the exact admitted decimal integer
channel bytes as bit planes (complete groups of eight rows and unchanged
row/word tails), retaining the same scale, integer width and original
exceptions. Compare byte and bit planes at the established source scales
and lags, charge all real frame and metadata bytes, and independently
invert both. The 80 generated repacking checks, 72 actual candidate
frame inversions and 12 complete scratch archives agree with their
original bytes on the six real decimal-origin arrays.

The bit-plane layout wins only the two voltage sources: 333,110 and
314,803 complete bytes versus the earlier fixed-layout best scratch
339,578 and 317,974. The first remains larger than OpenZL's 329,628 bytes;
the second narrowly beats its 317,212 bytes. Neither interleaved household
nor either air-quality array improves. A 1–2% specialized gain does not
justify adding another default search and slower restore representation.
Retain the exact control results instead of incorporating this extra
layout into the native hybrid or production wire.

## Native decimal inverse refinement

After the earlier native subtype-8 integration, separately measure
the inverse of exact real native payloads before changing its
implementation. The input is ten distinct intermediates extracted
from 18 complete native archive configurations: six household f64
blocks, two interleaved air-quality f64 blocks and two household
voltage f32 blocks. Every source, archive, original block and
intermediate is hash-pinned; no data payload is published.

The first diagnostic replaces the dynamic integer-width and float
precision loop with compile-time dispatch at the block boundary,
hoists the byte-plane addresses out of the row loop and retains the
same signed modular word reconstruction and IEEE binary64 division.
The second skips empty exception-map bytes and restores set bits in
ascending word order with compile-time word-copy width. Partial
bitmap bytes, incomplete channel rows, trailing source bytes,
negative zero and raw exceptional words retain their exact meaning.
There is no reciprocal multiplication, approximate conversion,
new allocator, input policy, dependency or wire change.

Three independent before/after in-process measurements use nine
alternating pairs, preallocated output, explicit original-byte
comparison on each call and the same optimized scalar build
configuration. The direct combined comparison covers the ten
actual intermediates, 30 exact generated packed-width/lag cases
and 36 additional valid exception-density cases from zero to
60%. These are development-host inverse measurements, not
end-to-end throughput or physical Windows qualification.

| Diagnostic | Cases | Median inverse-time reduction | Disjoint favorable ranges |
| --- | ---: | ---: | ---: |
| Typed inverse against prior scalar (actual) | 10 | 41.92% | 7 |
| Sparse bitmap against typed inverse (actual) | 10 | 22.36% | 3 |
| Combined against prior scalar (actual) | 10 | 55.36% | 9 |
| Combined, generated width/lag | 30 | 46.24% | 24 |
| Combined, generated exception density | 36 | 48.39% | 30 |

All direct combined per-case medians improve (actual
47.27–57.43%). The intermediate bitmap-only experiment retains
four small overlapping adverse no-exception medians; the final
direct comparison includes those cases rather than multiplying
two diagnostic gains. The normal component contract adds 108
valid exact checks for all compact packed-width/float combinations,
sparse and dense maps, final-byte and full-byte bitmap geometry,
modular wrap, row boundaries and source tails.

### Actual native readback

The final Windows x64 executable preserves all 18 tested prior
native archive hashes with 36 verified creations, then completes
180 alternating verify/full-restore observations (five pairs per
source and effort). The 12 configurations containing decimal
records improve median internal verification by 12.61% and
internal restoration by 5.53% across case medians. Five
verification comparisons and one restore comparison have
disjoint favorable internal ranges. Median wall improvements
are 2.79% and 2.32%. The six non-decimal control configurations
have overlapping old/new ranges for all operations, including
an adverse 16.33% internal restore median; no favorable
qualifier is inferred solely from overlapping measurements.

A complete six-member native archive of the actual decimal
sources (45,743,904 original bytes) retains its exact archive
hash over ten alternating application runs. Every full and
selected-member restore is exact. Internal full restore falls
from 0.19098 to 0.11138 seconds at the median (41.68%), with
disjoint observed ranges. Median full restore wall falls
26.70%; internal verify and selected recovery fall 18.31%
and 26.86%, respectively, with overlapping observed ranges.
The verified-create wall difference is only 1.44%.

The [compact development receipt](../benchmarks/cpu-native-decimal-inverse-dec05.json)
retains the complete archive identities and measured arrays.
The measurements are local RAM-backed development observations,
including native application overhead, not sustained physical
machine qualification. No input format or default profile changes.

The separate 70 standard-profile verified-create, verify and
restore controls retain every prior archive hash; all 42
wall/internal ranges overlap (median changes −0.59% and
−0.26%). All 120 practical-profile creation observations
also retain exact hashes, with overlapping ranges in all
24 comparisons. Preserve their median wall/internal changes
of +2.05% and +0.24% and adverse individual medians up to
+10.88% and +10.08% rather than claiming an unobserved
improvement on ordinary inputs.

The final native replay consolidates 348 earlier receipts into
329 unique source/profile/effort configurations, including
ordinary, structured, waveform, mixed controls, portfolio and
density. Every verified creation has the exact preceding whole
archive hash; every full product restore has the original
source hash. Disabling the optional CPU research targets leaves
the rebuilt product executable byte-identical.

All 681 previously materialized FZC1 research archives also
retain their exact whole-archive hashes. The native structured
component and lag/channel contracts pass with the new inverse.
The independent standard-library wire and selected-member
fixtures also pass for all measured legacy and current
versions through version 15.

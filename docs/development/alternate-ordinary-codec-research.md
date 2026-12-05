# Exact heterogeneous portfolio and ordinary-codec research

## Recent independent evidence

Reviewed 2026-12-05 through the pinned local Crawl4AI HTML
reader:

- [OpenZL Compression Transformer, September 24, 2026](https://openzl.org/blog/2026-09-24-compression-transformer/).
  Its model evaluates candidate codec/parameter choices per numeric
  stream and recursively builds a bounded graph. It reports 34.9%
  better aggregate compression ratio than Zstd 19 on its 868
  numeric families, while losing 95 individual families. The
  v0.3.0 CLI enables its numeric graph at level seven and above.
  These are upstream-reported workloads, not FlitzZip results.
- [Lossless Compression Performance for PETRA III Datasets](https://arxiv.org/abs/2608.00168),
  August 2026 abstract: the authors study more than 212 TiB of
  heterogeneous scientific data. They report Zstd and LZ4 on
  the throughput side of the Pareto front, ZPAQ on the ratio side,
  and file-category-specific codec strategies beating uniform
  policies. This is motivating evidence, not a measured local
  data or speed comparison.
- [Official LZMA SDK](https://www.7-zip.org/sdk.html), version
  26.06 dated November 6, 2026. The repository already pins its
  original public-domain source archive for an extract-only
  decoder subset. See [provenance](../third-party.md#lzma-sdk-2606).
  No new runtime dependency or encoder import is made here.

The earlier verified OpenZL v0.3.0 peer commands already sweep
strict explicit numeric profiles at levels seven and nine as
well as lower levels, so the comparison includes the stronger
numeric graph rather than only its serial/generic LZ backend.
The final exact FZC1 maximum-adaptive files are smaller than the
best of those prior verified typed/serial/CSV lanes on 14 of 19
matching sources. On the ten numeric sources, eight win
(2.1–35.0% smaller), while the two voltage arrays lose 3.0%
and 0.2%. Some compressed and opaque controls tie to within
tens of bytes; the tiny IEEE-tail wrapper loses. Separate
[generic LZ peer results](portfolio-candidate-research.md)
remain part of the evidence. These are non-installed research
files, not a claim to beat every OpenZL graph.

FlitzZip's differentiation is an exact, deterministic,
resource-bounded portfolio operating on original bytes without
required numeric type hints, training or a learned model. Its
existing native index, selected-file recovery and exact file
reuse remain product constraints. Compare the full selected
payload, never just a transform's modeled entropy, and retain
the earlier representation on ties. Do not copy upstream
graph/model code or assume its corpus transfers to archives.

## Raw LZMA2 feasibility

The actual native CPU maximum closes the prior general-data
Zstd size gap but still loses every tested general archive
against 7z ultra. The earlier structured maximum-adaptive
portfolio has broad actual gains on numeric, literal table
and irregular JSON records but does not improve those
general controls. A separate bounded raw LZMA2 candidate is
therefore worth investigating as an alternative ordinary
representation, not a replacement for structured selection.

The first local feasibility sweep encodes and restores **90
actual raw frames** using Python's standard-library `lzma`
binding. It uses independent complete source extents up to
8 MiB, a dictionary bounded by the next power of two of the
source extent (minimum 4 KiB, maximum 8 MiB), and presets 6,
9 and 9-extreme. All 30 inputs restore byte for byte.
The comparison adds the one-byte LZMA2 property and the same
modeled FZC1 metadata allowance to the actual raw payload.
It does not materialize a new FZC1 or FLZIP wire method and
does not qualify the pinned native SDK encoder.

| Cohort | Smaller / total versus exact FZC1 maximum | Median size change | Range |
| --- | ---: | ---: | ---: |
| Independent general source, prose, workbook, database | 21 / 21 | -3.78% | -25.82% to -0.80% |
| Structured JSON, numeric and table controls | 0 / 9 | +40.26% | +0.79% to +85.14% |

| Source | Exact FZC1 maximum | Raw LZMA2 plus modeled metadata | Size change |
| --- | ---: | ---: | ---: |
| Chinook SQLite | 323,549 | 240,018 | -25.8% |
| Kennedy XLS | 64,861 | 49,104 | -24.3% |
| OMB 2017 table 12.3 XLS | 68,978 | 51,346 | -25.6% |
| SQLite amalgamation excerpt | 1,590,175 | 1,562,676 | -1.7% |
| World192 text | 503,903 | 484,835 | -3.8% |
| Battery JSON | 16,692 | 29,848 | +78.8% |
| San Francisco JSON | 15,844 | 29,334 | +85.1% |
| Air-quality CSV | 317,629 | 529,200 | +66.6% |

The modeled LZMA2 wrapper is smaller than the actual single-
threaded non-solid 7z ultra files on 15 of the 21 general
sources, with a 0.13% median saving and a range of 1.35%
larger to 2.82% smaller. The different metadata means this is
not an actual archive victory. Preset six wins seventeen of
the thirty cases and extreme wins thirteen; the ordinary
nine preset does not improve those winners. The actual
Python compression times are retained but are not comparable
to the Win64 native archive timings.

The result supports an exact optional per-record ordinary
alternative: it improves all measured general-data sizes
but must never displace the much smaller structured winners.
The current `--cpu-maximum` product mode deliberately uses
only the existing reader-compatible wire and remains intact.

## Pinned SDK and native portfolio checkpoint

The SDK 26.06 feasibility used the exact pinned archive and its original
four encoder translation units, single-threaded, with the independent
original SDK decoder. The isolated Win64 experiment
`5416afe3fe894ca87c73367e7c16f1c1d85ba193dc9be964f9470e98ab74962b`
materialized 90 property-prefixed raw frames on the same 30 sources.
All restored exactly through the SDK and Python's independent raw
LZMA2 reader. The best effort is ordinary SDK level six in five cases,
level nine in seven, and level nine with 273 fast bytes / 512 match
cycles in eighteen. Against the best prior actual native result, the
modeled complete native candidate saves 0.76–26.68% on all 21 general
inputs, median 3.78%, and loses on all nine structured controls.
Maximum observed live SDK encoder allocation is 84,374,216 bytes,
decoder allocation 28,560 bytes, and whole-process peak working set
108,281,856 bytes under Wine. Observed maximum input progress gap
is 1,002,620 bytes, not a real-time cancellation bound.

The product now exposes `--force-cpu --cpu-portfolio`, a separate
maximum-effort option incorporating the existing high ordinary and
exhaustive structured profile plus those three LZMA2 candidates.
The build verifies the existing archive identity and all selected
original encoder/header member hashes, extracting them into the
build directory. The existing bounded SDK allocator and existing
production decoder are reused; the additional native method has
version 13 and no separate runtime dependency.
[Exact layout, cancellation and worker allowance](../native-lzma2-block.md)

The first actual integrated Win64 executable
`5f0182c39ed1c08a4403a02bd0e960442b3bd234e6705422d42a6a734affeffd`
created, independently decoded, verified and restored all 30 original
sources. The same combined maximum/structured mode reproduced the
prior product archive SHA-256 on all 30. In all 21 newly smaller
archives, the selected property and raw frame are byte-for-byte
identical to the isolated SDK winner; the nine structured archives
retain the exact preceding archive hashes and remain readable by the
version-twelve-capable reader. An older reader rejects the new version.
The implicit level-nine portfolio also reproduces explicit level nine.

| Exact source | Prior native combined | Actual native portfolio | Saving |
| --- | ---: | ---: | ---: |
| Chinook SQLite | 323,602 | 237,256 | 26.7% |
| Kennedy XLS | 64,914 | 50,499 | 22.2% |
| OMB FY2017 table 12.3 | 69,031 | 50,891 | 26.3% |
| SQLite amalgamation excerpt | 1,590,228 | 1,561,040 | 1.8% |
| World192 text | 503,956 | 484,912 | 3.8% |
| Battery JSON | 16,816 | 16,816 | 0% |
| Air-quality CSV | 305,767 | 305,767 | 0% |

Across the 21 independent general inputs the actual portfolio saves
217,321 bytes, or 4.73% aggregate, median 3.78% among individual
files. The exact source-matched strongest earlier standalone Zstd 1.6.0
19/22 cohort (official binary SHA-256
`9bcb7c177aeac2cac5855683281af2dad59485bb45a43bea1e7716684ae2b408`)
loses on all 21 (0.75–26.65%, median 3.76%). The
complete archives are also smaller than all 21 prior non-solid,
single-threaded 7-Zip ultra archives, by only 0.015–0.782%,
median 0.154%. This last difference is small and includes format
metadata; do not interpret it as a large LZMA coding advantage or
a universal commercial-archive superiority claim.

This is explicitly a maximum-effort profile. In the single-pass
actual native study, verified creation wall time is median 1.60
times the preceding combined mode on the 21 winning files and
1.92 times on the nine exact ties. Both profiles run at explicit
base effort nine on one worker. This is not a matched repeated
physical throughput qualification. The simpler native modes remain
available with their prior exact output policy; native base-frame reuse subsequently removes a redundant
full-frame call and raw/ordinary allocation without sacrificing
the measured size or compatibility. [Native reference reuse](structured-profile-promotion.md#reuse-the-measured-native-base-frame)

### Final native replay and compatibility guard

The final Win64 executable
`ec6b125413dc4644c87ef813807877eb16e11d786d103e9b8bd4a25e57ecd6a4`
reproduces all 30 actual portfolio archive hashes, including exact
independent readback, and all 174 preceding ordinary/structured
archive hashes on the earlier 87 configurations. With research
disabled, the installed target graph excludes both optional
executables and produces the identical product binary. The final
research build `5cc7dcbc2f7b738e12a80c241855a3a0c5c3edad8530c78e0a8e77c73b3daf30`
reproduces all 681 earlier FZC1 archive hashes.

Five native LZMA2 cases cover exact payload/ties, C-ABI cancellation,
additive workspace admission, full/selected publication and a mixed
LZMA2/structured/fill/raw archive with exact deduplicated files.
All six structured profile cases, the standard-library complete
native interoperability fixtures and four independent version
matrix/header checks also pass. The preceding hosted CPU package
run (47570629673, 1,575 cases) failed one stale fixed kind inventory
that still treated ID 14 as unknown. The matrix now includes
both CPU extension IDs and independent exact prefix checks;
the same failing case passes locally. Native hosted requalification
remains required on the new commit.

A paired default-profile control study (70 actual archives,
seven sources, five alternating old/new pairs) reproduces every
archive and restored hash. All 42 timing ranges overlap. Median
of per-source creation/verify/restore wall changes is +2.69% /
+2.14% / -0.49%; internal changes are +3.98% / +3.55% /
-2.81%. The opaque-control medians were substantially adverse
in that first run. A second 12-pair confirmation uses the same
immutable archive and source for each executable. Its six timing
ranges also overlap; creation/verify/restore wall deltas are
-6.64% / +1.67% / +9.69%, and internal deltas -8.22% /
+2.87% / +15.88%. The larger original deviations do not hold,
but retain the remaining restore deviation for physical-machine
comparison. No broad default performance claim is made.

The subsequent
[direct readback checkpoint](competitive-performance.md#direct-structured-and-lzma2-cpu-readback)
extends the checksum-only and bounded exact-frame reuse routes to
the native LZMA2 and structured methods. These decoder changes
preserve the encoder selection and all recorded wire bytes.

## Complete fixed Canterbury holdout

The [University of Canterbury](https://corpus.canterbury.ac.nz/descriptions/)
supplies this original eleven-file corpus for lossless compression
evaluation (Arnold and Bell, DCC 1997). The RAM-only publisher ZIP
SHA-256 is
`c44b686dfc137e74aba4db0540e5d6568cb09e270ba8f8411d2f9df24f39a1a6`.
Use all eleven fixed, original lengths and bytes, including the
six not used in the preceding selected Canterbury comparison.
Treat the binary members as inert bytes; never execute or redistribute
constituents. This is a small historical corpus, not a mixed modern
workload or a truly unseen test of every candidate.

The actual final native executable
`0b06419a7fef75255c5ca96c7d45a5be8cb826fe247eec64ef3ac9c62695de9b`
creates practical levels 1/5/9 and portfolio level 9 with one
worker and 8 MiB blocks. Official Zstd 1.6.0 creates levels 1/5/9/19/22
and 19/22 with `--long=27`; official 7-Zip 26.06 creates non-solid
LZMA2 ultra and PPMd orders 8/12 with 64 MiB model memory, all at one
worker. With all 14 lanes and 11 inputs, **154 complete archives**
verify and restore exact source SHA-256; every native archive also
passes the separate Python reader. This is a one-run size experiment,
not an effort-matched, storage or timing claim.
[All lane sizes and exact identities](../benchmarks/data/cpu-native-peer-dec05.json).

| Original member | Native portfolio | Best Zstd | 7z LZMA2 ultra | Best 7z PPMd |
| --- | ---: | ---: | ---: | ---: |
| alice29.txt | 48,557 | 49,215 | 48,588 | 38,890 |
| asyoulik.txt | 44,629 | 45,141 | 44,666 | 36,340 |
| cp.html | 7,701 | 7,717 | 7,726 | 6,687 |
| fields.c | 3,060 | 3,019 | 3,085 | 2,704 |
| grammar.lsp | 1,322 | 1,215 | 1,365 | 1,237 |
| kennedy.xls | 50,499 | 64,818 | 50,528 | 134,346 |
| lcet10.txt | 119,475 | 121,340 | 119,592 | 96,254 |
| plrabn12.txt | 165,625 | 167,442 | 165,653 | 133,119 |
| ptt5 | 39,922 | 43,541 | 42,211 | 48,577 |
| sum | 9,488 | 11,105 | 9,509 | 11,434 |
| xargs.1 | 1,820 | 1,728 | 1,878 | 1,612 |

The complete native portfolio totals 492,098 bytes versus the
source-matched best Zstd 516,281 (4.68% smaller); eight of eleven
individual archives win. Keep the three small-file losses.
All eleven native archives are smaller than 7z LZMA2 ultra, but
small container differences contribute to those gains. The best
of the two PPMd lanes is smaller on eight of eleven and loses
substantially on the other three. The four long prose members
are 18.6–19.9% smaller in the PPMd peer. This supports an
additional bounded probabilistic candidate for the explicit CPU
portfolio, not replacing LZMA2 or the practical profile.

Before considering a native method, evaluate actual raw 7z
PPMd7 range frames from the already pinned SDK against the
prior complete portfolio. Sweep a bounded model-memory/order
set, prove exact consumed input and restored length, and compare
all previous structured/binary controls as well as the full
Canterbury set. The tiny-file metadata cost and the added
creation/decode work remain explicit acceptance criteria.

## Native candidate implementation and remaining acceptance gates

1. Extract the exact pinned SDK 26.06 archive in an isolated
   research workspace, verify the tracked SHA-256 and original
   public-domain notice, and identify the minimum single-threaded
   LZMA2 encoder/link dependencies from the official source.
   Keep the existing production decoder subset unchanged.
2. Create a non-installed encoder experiment using the SDK's
   actual property byte and complete raw frame. Compare at least
   the existing bounded dictionaries and sensible effort
   configurations against the Python feasibility and current
   native CPU maximum. Verify exact end-of-frame, input and
   decoded lengths through the existing SDK decoder and a
   separate reader. Record actual bytes, not only modeled size.
3. Bound each worker's actual allocation through the SDK
   allocator and admit it before work. Keep one explicit
   worker per codec context, cooperate at available operation
   boundaries, and measure native Windows peak working set
   and creation/full/selected recovery time. Do not make the
   ordinary default pay this extra effort.
4. Integrate only if the exact native candidate retains broad
   general-data gains with acceptable high-profile resource
   and recovery cost. Use the strict complete-payload minimum
   against ordinary and structured alternatives, preserving
   the earlier representation on ties. Do not silently change
   the existing backward-compatible CPU maximum flag.
5. A new native portfolio method and version require the
   separate [structured promotion gates](structured-profile-promotion.md):
   compact subtype/body contract, conservative allocation
   bounds, independent readers, existing-file and selected
   recovery, full standard regressions and actual peer
   comparisons. Strong-PC performance, GPU qualification
   and release authorization remain separate.

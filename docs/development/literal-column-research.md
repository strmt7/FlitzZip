# Literal column compression and a structure-aware peer

The previous [numeric](cpu-candidate-research.md) and
[decimal-origin](decimal-candidate-research.md) comparisons use exact binary
arrays. They do not restore the original text from which some arrays were
derived. This study instead consumes the literal recovered text bytes,
including every field, separator, date, header, missing value and line
ending. None of the research representations is an installed product format.

## Stronger competing technology

Meta's [OpenZL launch](https://engineering.fb.com/2025/10/06/developer-tools/openzl-open-source-format-aware-compression-framework/)
and the [2026 graph-compression paper](https://arxiv.org/abs/2605.09928)
describe composing data-specific codecs, rather than asking a universal
LZ codec to discover a structured representation. The [official OpenZL
v0.3.0 release](https://github.com/meta/openzl/releases/tag/v0.3.0), published
September 29, 2026, was the latest release when checked December 5. Its
[usage documentation](https://openzl.org/getting-started/quick-start/)
includes profile-based operation. The executable identifies itself as a
demo CLI and warns that there is no implied version stability. Use only
this exact local diagnostic, not a compatibility or product dependency.

The official Win64 executable hash agrees with the 18,200,064-byte release
asset receipt: `ed535417d2266661244a69d6eed9b7ec7f5800b982d1885db8f02006cb24ebcf`.
The exact tagged BSD-3-Clause notice was reviewed and retained locally.
The 68 actual OpenZL archives use `serial` and, where meaningful, the
built-in `le-i16`, `le-u32`, `le-u64` or `csv` profiles, levels 6 and 9,
strict mode, and the default profile chunk geometry. Each complete archive
was independently decompressed and SHA-256 checked. The typed integer
profiles receive the original physical word width (IEEE arrays are opaque
unsigned bits); the CSV profile receives the actual delimiter. FlitzZip's
research selector does not receive these hints. No numerical level or
elapsed time is assumed comparable across codecs.

| Original binary array | Best native hybrid modeled bytes (1/5) | Best OpenZL actual bytes (6/9, generic/typed) |
| --- | ---: | ---: |
| GLOBE middle I16 | 852,874 | 807,420 |
| GLOBE late I16 | 4,460,444 | 4,853,217 |
| Household first F64 | 1,231,389 | 1,866,875 |
| Household last F64 | 1,259,722 | 1,938,394 |
| Household first voltage F32 | 339,575 | 329,628 |
| Household last voltage F32 | 317,966 | 317,212 |
| ERSST 2001 F32 | 325,585 | 297,467 |
| ERSST 2024 F32 | 332,767 | 301,544 |
| Air-quality first F64 | 290,653 | 411,547 |
| Air-quality last F64 | 291,656 | 429,780 |

OpenZL is a materially stronger benchmark than ordinary Zstd in several
rows. It beats the earlier grid candidate on GLOBE middle and both ERSST
grids, and also wins both voltage arrays. The two interleaved decimal
household arrays, two air-quality arrays and GLOBE late instead favor our
independent candidates: roughly 8–35% fewer bytes. The opaque, compressed,
project TAR and artificial IEEE edge controls are also compared; OpenZL
wins their size comparison (by only 30–34 bytes on opaque/compressed files).
These losses remain explicit; a specialized filter win is not an overall
product ranking. No peer algorithm or implementation has been copied.

## Literal row representation

Column storage and column encodings are established techniques; see
[Apache Parquet concepts](https://parquet.apache.org/docs/concepts/) and
[OpenZL's exact integer parsing description](https://openzl.org/api/c/codecs/parse-int/).
Our independent experiment requires neither a dataset schema nor conversion
to a different logical file representation. It separately decides whether
literal partitioning and lexical integer coding are worth using.

- Probe up to three 64 KiB windows, excluding their first and last partial
  rows. Require at least 32 complete sample rows per window. Infer one of
  semicolon, comma, tab or pipe and a stable 2–32-field count, with at least
  90% agreement in aggregate and on a majority of windows.
- In an independently recoverable block of at most 8 MiB, require at least
  90% regular rows, at most 500,000 rows and 3,000,000 field positions. Split
  literally at LF and the inferred separator. Store irregular rows as a
  literal exception stream and a row bitmap. Do not interpret quote syntax;
  joining the same field boundaries recovers even quoted separators exactly.
  CR, NUL, empty fields, empty final rows and all other bytes are preserved.
- Independently compare each newline-separated column's ordinary frame to
  an optional exact lexical integer representation. A canonical ASCII
  fixed-decimal scale 0–6 must fit at least 95% of up to 4,096 sampled values
  and all but at most 5% of full values. Parse digits using bounded integer
  arithmetic (magnitude at most 2^52); never convert to binary floating point.
  Preserve leading zeros, plus signs, negative zero, exponent notation,
  whitespace, other scales and missing strings as raw exceptions.
- Pack signed integer codes at width 1/2/4/8, use modular delta/zigzag and
  byte planes, retain exception order and original spellings. Only use a
  smaller actual frame. Choose the entire column candidate only if all
  descriptors, bitmaps, exception bytes and independent frames save at
  least 3% against the raw/ordinary block baseline.

## Five actual literal inputs and peer archives

All three chronological household excerpts use the existing [exact source
and window contract](../benchmarks/corpora/household-power-source.json):
Georges Hebrail and Alice Berard (2006), *Individual Household Electric
Power Consumption*, UCI Machine Learning Repository,
[DOI 10.24432/C58K54](https://doi.org/10.24432/C58K54), CC BY 4.0. The
complete original air-quality CSV members from Song Chen (2017),
[DOI 10.24432/C5RK5G](https://doi.org/10.24432/C5RK5G), CC BY 4.0, are the
lexicographically first and last monitoring stations, selected before the
binary-array test. The exact literal member and source archive digests are
already pinned in the [numeric manifest](../benchmarks/corpora/cpu-research-dec05.json).
The household first/middle/last extents and hashes are the `household-unique`
entries in that manifest in order. No source payload is distributed.

The Python diagnostic `FZTC` includes a 22-byte file wrapper, filename,
nine-byte block descriptor, row and field metadata, all bitmaps, exceptions,
column descriptors and real checksummed Zstd 1.5.7 frames. Independent
serialized readback compares the complete bytes as well as its original
CRC. The matrix creates 48 scratch archives, 68 actual OpenZL archives,
50 official Zstd 1.6.0 frames (levels 1/5/9/19/22, default and long27,
one thread, checksummed) and five ordinary 7-Zip 26.06 ultra LZMA2 archives
(one thread, non-solid, 32 MiB dictionary). All 171 complete files pass
exact independent readback. This is a size-only diagnostic, not equal-work
application timing. The native binary-array peer comparisons above use the
same exact source bytes as the earlier modeled native probe records.

| Literal source | Original bytes | Best Zstd | Best 7z | Best OpenZL | Column-only FZTC | Lexical FZTC |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Household first | 20,971,465 | 2,121,765 | 1,863,415 | 1,579,480 | 1,849,335 | 1,222,406 |
| Household middle | 20,971,454 | 2,071,895 | 1,846,626 | 1,549,291 | 1,830,242 | 1,221,927 |
| Household last | 20,971,499 | 2,133,717 | 1,907,241 | 1,576,211 | 1,896,698 | 1,518,569 |
| Air-quality first CSV | 2,835,916 | 608,153 | 527,721 | 439,591 | 464,130 | 374,850 |
| Air-quality last CSV | 2,871,076 | 607,794 | 530,048 | 439,679 | 461,835 | 372,545 |

The complete lexical scratch archives are 29–42% smaller than the best
Zstd frames, 20–34% smaller than the best 7z and 4–23% smaller than the
best OpenZL archive on these specific original text bytes. Ordinary
column splitting alone does not reliably beat a structure-aware peer.
The lexical representation is the additional differentiator. Project TAR,
opaque binary and already-compressed controls retain exactly the ordinary
scratch record sizes under both sampled text policies. Do not extrapolate
these two domains to arbitrary text, malformed or variable-layout CSV,
XML, JSON, any other tabular format, or application timing.

## Native optional research implementation

Build the existing [non-installed CPU research target](cpu-candidate-research.md#native-development-probe)
with `FLITZZIP_BUILD_CPU_RESEARCH=ON`. Two explicit policies, `text` and
`text-numeric`, evaluate ordinary columns and columns plus exactly coded
lexical integers respectively:

```powershell
out\research-cpu\Release\flitzzip_numeric_research.exe input.csv 128 8192 5 text-numeric
```

The maximum input is 128 MiB in this example, with 8 MiB independently
recoverable blocks and codec level five. The native in-memory research
record (kind nine, width zero) contains a ten-byte outer descriptor and a
layout header of ten bytes (separator, field count, row and regular-row
counts). Each of the bitmap, exception and column streams has a 13-byte
kind/literal/intermediate/stored extent descriptor and a complete
checksummed frame, or zero extents for an absent/empty stream. A lexical
intermediate must be strictly smaller than its original literal stream.
All serialized bytes count toward the 3% payload admission threshold.
A descriptor-only lower bound also avoids full layout partition work if
the metadata alone could not beat the baseline. `modeled_file_bytes`
charges the same 22-byte wrapper and filename as the numeric probe; no
archives are written by the positional probe. The separate [actual FZC1
research modes](scratch-archive-research.md) are not a product format. This representation is distinct from the
actual Python scratch format. Neither is a shipping FLZIP block kind.

The native candidate measures the shape first, reserves actual column
extents and builds a partition without holding a vector of per-field
borrowed spans. Per-column lexical integers and exceptions are processed
serially, with bounded code and plane storage. To reject opaque input
cheaply, skip the text layout screen only when *every* sample has more
than 1% non-line ASCII control bytes (LF, CR and TAB exempt; high bytes
are unchanged). This does not infer an encoding or introduce a product
heuristic. Independent self-tests cover all separators, LF/CRLF,
trailing and empty rows, binary NUL values, irregular rows, exact forward
bitmap/column coordinates, fixed lexical integer widths, modular wrap,
negative zero, noncanonical spellings and real codec readbacks.

## Independent transportation holdout and ordinary documents

Select both original CSV files from Hadi Fanaee-T (2013), *Bike Sharing*,
UCI Machine Learning Repository, [DOI 10.24432/C5W894](https://doi.org/10.24432/C5W894),
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The
[official dataset](https://archive.ics.uci.edu/dataset/275/bike+sharing+dataset)
and license were checked December 5. The 279,992-byte publisher ZIP
and all members pass CRC readback. Its hour/day CSVs contain 17,380 and
732 lines including headers, and both were chosen before comparing sizes.
Three ordinary repository document blobs from `1778111a` were chosen
separately, without changing their line endings or content. Exact source,
archive/member identities and original text pins are in the new
[literal input manifest](../benchmarks/corpora/literal-research-dec05.json).

Repeat the same actual scratch/official peer geometry on these five
additional files. All 99 archives (30 scratch, 14 OpenZL, 50 Zstd, five
7z) independently restore to the original bytes.

| Original input | Best Zstd | Best 7z | Best OpenZL | Best ordinary FZTC | Best column-only FZTC | Best lexical FZTC |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Bike hour CSV | 193,879 | 171,771 | 149,245 | 274,232 | 147,858 | 124,817 |
| Bike day CSV | 17,878 | 16,631 | 15,142 | 20,856 | 15,970 | 14,134 |
| Repository README | 3,137 | 3,259 | 3,496 | 3,233 | 3,233 | 3,233 |
| Repository plan | 32,989 | 32,250 | 35,543 | 36,107 | 36,107 | 36,107 |
| Repository numeric manifest | 4,003 | 4,112 | 4,373 | 4,291 | 4,291 | 4,291 |

The independent transportation domain confirms a 21–36% advantage
against best measured Zstd and 7–16% against best measured OpenZL.
All three ordinary text documents fall back to byte-identical ordinary
scratch records; the best high-effort Zstd frames are smaller. This
control is important: being text does not itself justify a column
transform. No dataset or comparator is distributed. The exact local
records also retain every archive digest, command and readback result.

### Exact native comparisons and restore refinement

The Win64 LLVM Release probe uses the same pinned Zstd 1.5.7 runtime
and RAM-backed sources under Wine. The baseline native matrix comprises
804 exact record readbacks on all 19 original cases: six rotations per
policy/level at levels 1/5, prior hybrid record checks and the five
original literal inputs at ordinary levels 9/19/22. Each six-run series
includes one warmup. The optimized native candidate uses a fixed-extent
row writer, stack-buffer integer formatting and the cheap control-byte
screen. A further 1,308 old/new readbacks cover all 24 cases (including
both new transportation files and all three document controls), with
five timed pairs following warmup for each text policy/level. Alternate
lane order and require every earlier ordinary, hybrid and text record
descriptor, modeled size and original/restored CRC to match. Every
source hash is checked before and after its series. Non-selected blocks
retain ordinary record sizes; the earlier hybrid representation is unchanged.

| Literal input | Native best text-numeric modeled bytes (1/5) | Earlier/new level-five internal create (ms) | Earlier/new level-five restore + CRC (ms) |
| --- | ---: | ---: | ---: |
| Household first | 1,222,679 | 451.73 / 435.43 | 138.84 / 100.14 |
| Household middle | 1,222,200 | 429.94 / 398.57 | 130.64 / 98.65 |
| Household last | 1,518,842 | 399.39 / 407.65 | 120.65 / 107.53 |
| Air-quality first | 375,000 | 79.74 / 90.12 | 19.55 / 18.73 |
| Air-quality last | 372,695 | 81.26 / 84.51 | 20.78 / 18.09 |
| Bike hour | 124,959 | 34.48 / 33.72 | 8.33 / 7.70 |
| Bike day | 14,268 | 2.53 / 2.81 | 0.41 / 0.40 |

On both first/middle household inputs at both levels, all optimized
lexical restore timings are faster than the earlier entire range.
For household first at level five, old restore ranges from 133.62 to
154.80 ms and new from 96.65 to 104.70 ms. The last household level-one
restore also improves with disjoint ranges. The level-one opaque and
compressed controls retain their prior raw records; the compressed
control avoids the former sample scan (text-numeric median 0.659 to
0.226 ms). Across the 96 paired text-policy/level cases none has a
strictly worse disjoint creation or restore range, but medians are mixed
and outliers remain (for example, a 53.23 ms bike-hour level-five restore
in the new lane). This is an isolated research optimization, not a
claim that all operations became faster.

Ordinary level one still creates and restores much faster than the text
candidate. For the five original literal inputs, the native ordinary
level-22 internal create medians are 32.52/34.84/34.87/4.57/4.39 seconds
respectively, while the optimized text-numeric level one takes
0.267/0.294/0.249/0.052/0.056 seconds in the subsequent paired series.
Even that lower-level lexical candidate is smaller than the strongest
measured ordinary frame. This ~78–140-fold compute-cost contrast with
ordinary level 22 is specific to those five sources and the internal
codec timings, not equivalent levels or overall elapsed backup time.
The lexical restore remains substantially slower than ordinary Zstd plus
CRC on these inputs. A high-ratio explicit archival policy is the intended
research use; not a universal fast default. The only memory counter here
is the encoder workspace; full process memory and strong native-Windows
throughput are still required before product promotion.

Cross-build baseline executable SHA-256:
`3f78b2bd9ddf1c2d6605a27691f6154bb111827a0a424b2c409320309cce3c9d`.
Optimized executable SHA-256:
`47347e060008ba03a5201fc82671f919b6a386768c185890c40b0b34bb4d09f6`.
The optimized `--self-test` reports 5,557 numeric coordinate/roundtrip,
68 decimal, 25 numeric codec, 30 literal coordinate/roundtrip and five
literal codec checks. The optional target remains excluded from product
build and install. Native MSVC and strong-machine results remain
separate. All local scripts, exact peer logs, frame and probe descriptors
and source receipts are retained with the research evidence; no datasets,
archives or executables are added to Git.

## Mixed decimal scales without changing spelling

The fixed-scale policy declines columns whose canonical numbers use
several fractional lengths (or stores the uncommon lengths as raw
exceptions). A follow-up preserves the original fractional length as
its own stream, sharing the numeric scale of the exactly normalized
integer codes. For instance, `1`, `1.0`, `1.00` and `1.000` share the
same common integer but recover distinct literal strings. This is
integer normalization of the *intermediate*, not normalization of the
original file.

The sample histogram first determines whether there are at least two
admitted canonical scales. Select the smallest common scale covering at
least 95% of sampled values. Multiply each matching mantissa by the
corresponding power of ten, after checking that its magnitude remains
at most 2^52. Store a single original-scale byte per regular value after
the packed common-integer planes. Values that cannot be normalized
exactly, or require a rarer larger scale, remain raw exceptions; the
full 95% admission threshold still applies. During inverse, the common
integer must divide exactly by its recorded power of ten, and its
original fractional length determines the output spelling. No float or
locale-dependent conversion is involved.

The separate `FZTV` scratch feasibility experiment uses the same exact
13 original text and ordinary control sources and both levels 1/5,
comparing an additional mixed-scale column frame only when the sample
admits it. All 26 complete archives independently recover every byte.
The four newly improved sources are:

| Literal input | Earlier best fixed lexical FZTC | Best mixed lexical FZTV | Best Zstd | Best OpenZL |
| --- | ---: | ---: | ---: | ---: |
| Air-quality first | 374,850 | 317,479 | 608,153 | 439,591 |
| Air-quality last | 372,545 | 318,082 | 607,794 | 439,679 |
| Bike hour | 124,817 | 115,601 | 193,879 | 149,245 |
| Bike day | 14,134 | 13,676 | 17,878 | 15,142 |

The new representation improves the strongest fixed-scale result by
3–15% on these four inputs; on the two station files the full archives
are about 48% below best tested Zstd and 28% below OpenZL. The three
household sources and all six ordinary controls stay at their previous
sizes. This is a useful, independent adjustment for variable fractional
lengths, not evidence for adopting a wider transform search by default.

The native probe adds an explicit `text-mixed` policy, retaining the
previous `text-numeric` fixed-scale policy exactly. Its stream kind two
adds the scale byte stream to the existing compact lexical intermediate;
kind one retains the original fixed representation. The shared sample
implementation visits at most two compact candidates, one intermediate
at a time, using one bounded histogram. Comparing the complete actual
frame lengths is still mandatory; fixed and ordinary column frames
remain available, and the outer 3% admission threshold is unchanged.

### Verified native mixed-scale refinement

The separate `text-mixed` diagnostic uses schema `v4`; plain, sampled,
fixed-decimal and previous text policies retain their recorded schema and
record choices. The first native mixed-scale comparison creates and
independently reads 990 in-memory records across all 24 inputs, levels
1/5, and the previous/new fixed policies and new mixed policy. A shared
sample follow-up compares another 1,404 old/new cases including the
previous plain, text, hybrid and fixed records. All byte readbacks,
record descriptors for unchanged policies, modeled sizes and independent
CRCs match. On the four additional ratio gains:

| Literal input | Previous native fixed bytes (best 1/5) | Native mixed bytes (best 1/5) | Unshared/shared mixed level-five create (ms) | Unshared/shared restore + CRC (ms) |
| --- | ---: | ---: | ---: | ---: |
| Air-quality first | 375,000 | 317,629 | 98.46 / 95.10 | 21.43 / 21.59 |
| Air-quality last | 372,695 | 318,232 | 96.35 / 91.16 | 21.33 / 23.05 |
| Bike hour | 124,959 | 115,743 | 42.19 / 36.53 | 8.03 / 6.98 |
| Bike day | 14,268 | 13,810 | 3.02 / 2.79 | 0.42 / 0.38 |

The 96 initial paired fixed/mixed timing cases include one adverse
disjoint range on ordinary household F64 level-one restore (22.059 to
24.167 ms median) even though the encoded record uses the same ordinary
path. An additional 120 readbacks with 11 timed pairs after warmup
retest that case, its plain control and three mixed-policy real text
cases. All ranges overlap in this repeat; the affected ordinary restore
medians are 23.855/24.554 ms, ranges 21.367–28.029/21.718–30.723 ms;
plain restore medians are 22.840/22.449 ms. Shared sampling reduces the
median mixed creation cost in the repeated middle household, first air
CSV and bike-hour cases (285.831/266.487, 62.873/58.339 and
42.201/38.909 ms respectively), with overlapping ranges. All content
checks pass. The new policy can still do more work than fixed-only
selection, and restores remain slower than ordinary raw/Zstd. Preserve
both explicit policies and their independent choices; do not infer a
universal speed improvement from timing samples.

The Win64 Release cross-build hashes are
`99e9ab928c48d8a94e4bdb369eed1c9c391e9222ec077f1976011a487257d388`
(unshared) and
`154399bb9d6a8dc8be7b4f0afe98aa26a094b7e8852b0530016a42a78c9ac702`
(shared), with the same pinned Zstd runtime. The final self-test adds
independent mixed integer/scale coordinates, normalization-range and
rare-scale exceptions, and shared candidate equivalence: 5,557 numeric,
68 decimal, 25 numeric codec, 33 literal and seven literal codec checks.
All 2,514 additional process readbacks are local research evidence,
not product or strong-machine qualification.

An independent host dual-build comparison also checks the unshared and
shared transform intermediates themselves, not only the resulting frame
lengths: 37 source blocks examined, 150 literal column streams and 105
accepted compact intermediates totaling 20,292,171 bytes. Every layout,
bitmap, exception stream, column byte and corresponding accepted
intermediate is identical; each current inverse recovers its original
literal column. The full scripts and exact receipts remain local.

## Subsequent row and lexical recovery refinement

The [compact actual-file recovery study](scratch-archive-research.md#compact-actual-file-recovery-and-retained-decoder-storage)
uses one delimiter split per row pass, fixed-width signed loads and
exact repeated-value formatting reuse. Earlier ordinary, fixed
and mixed lexical archives retain their complete byte identities.
The measured tradeoffs do not justify claiming a general restore
advantage over Zstd; the actual-file allocation reduction and
comparison controls remain explicit.

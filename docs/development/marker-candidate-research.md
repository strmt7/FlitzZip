# Exact digit-marker skeleton research

The existing [unified portfolio](portfolio-candidate-research.md) finds
numeric arrays and stable-delimiter tables without a caller-supplied
schema. It does not reliably admit irregular nested JSON or a single
long JSON line. A new non-installed research candidate preserves exact
digit spellings and surrounding byte context without requiring JSON
parsing, reserialization, field names, a delimiter grid, or a training
corpus. It does not alter the installed FLZIP format or default policy.

## Independent sources and rejected alternatives

The earlier real table and binary controls remain in the matrix.
Additional original JSON inputs were acquired from official public
agency APIs using documented query limits on December 5, 2026:

- [USGS Earthquake Catalog API](https://earthquake.usgs.gov/fdsnws/event/1/)
  with USGS contributor, two disjoint historical windows, magnitude
  at least 1.5 and deterministic ascending time. The original GeoJSON
  responses contain 4,919 and 4,385 features. The agency's
  [copyright policy](https://www.usgs.gov/information-policies-and-instructions/copyrights-and-credits)
  identifies USGS-authored data as public domain unless otherwise marked.
- [NOAA CO-OPS observation API](https://api.tidesandcurrents.noaa.gov/api/prod/)
  with verified water-level observations, metric units, MLLW datum and
  GMT for two independently chosen stations/months. The original
  single-line JSON responses contain 7,200 and 7,440 observations.
  The [NOAA disclaimer](https://tidesandcurrents.noaa.gov/disclaimers.html)
  identifies government-server information as public domain unless
  otherwise annotated.

The official API and rights pages were read using the repository's
Crawl4AI tool. The [exact input manifest](../benchmarks/corpora/json-research-dec05.json)
records original acquired source bytes, SHA-256, source URL, and
observation counts. Historical APIs can revise their responses; a
different future response is a different input, not a substitute for
the pinned bytes. No acquired data is redistributed or presented as
modified official information.

The recent [LogLite PVLDB paper](https://arxiv.org/html/2507.10337v1)
motivates exploiting repeated text and JSON structure without prior
schemas. Its length-window/XOR-preserve method is not this mechanism.
An independent feasibility experiment grouped exact line lengths and
tried raw, byte-plane and XOR-plane representations; it helped one
previous household control but neither irregular earthquake JSON.
Another experiment separated maximal digit runs into gap-length,
digit-width, literal and grouped numeric frames. It reduced both
GeoJSON ordinary level-five files by 14%, but remained larger than
the strongest measured Zstd files and all seven earlier literal-table
winners. Neither representation warrants native adoption as tested.

Instead use absent original byte values as explicit digit-width
markers in one literal skeleton. This eliminates the separate
gap-length and width streams and preserves the exact local structure
around every number. The earlier row/column and palette policies
remain independent; do not replace their demonstrated wins.

## Bounded exact representation

For each admitted source block (maximum 8 MiB):

1. Use the beginning, middle and end text-byte probes. A block with
   excessive non-line control bytes in every sample is not a candidate.
   Find the first eighteen byte values absent from the complete
   original block; if fewer exist, keep the ordinary representation.
2. Each maximal ASCII digit run of length 1–18 is replaced by its
   distinct absent-byte marker. Maximal longer runs remain literal.
   All other bytes—including sign, decimal point, quoting, whitespace,
   escaped strings, UTF-8, CR/LF and NUL when present—remain exact.
   Store the unsigned numeric code in 1, 2, 4 or 8 bytes according
   to the recorded original digit count. Reconstruction pads to the
   exact count, including leading zeros. No floating arithmetic.
3. Construct the literal skeleton and original-order compact codes
   once. Require at least 32 and at most 2,000,000 admitted runs.
   Each intermediate is no larger than the original block.
4. Derive an exact numerical lane from the marker width and a
   10-bit bucket of the standard IEEE CRC-32 of up to twelve original
   literal gap bytes or preceding skeleton bytes. The CRC is only a
   deterministic grouping function, not an integrity claim. Collisions
   merely place codes in the same ordered lane, still exactly reversible.
   For the gap geometry group by exact digit count; for the prefix
   geometry group by physical code width. The latter includes earlier
   markers and punctuation, preserving context across nearby fields.
5. Evaluate three numeric frame candidates with one shared skeleton
   frame: gap/delta-byte planes, gap/delta-bit planes, prefix/delta-bit
   planes. The two gap predictors share the same grouped codes and
   lane geometry. The 18,432 gap and 4,096 prefix lane counts are
   bounded; empty lanes need no transform. The existing modular
   predictor/coordinate transforms are reused. Internal width-one
   code transforms have a separate API and do not admit new
   width-one outer numeric records.
6. The actual smallest numeric frame plus the skeleton frame and
   complete header must save at least 3% of ordinary stored payload.
   The extended portfolio further limits the budget to a strict gain
   over the earlier best record. This is an exact bound, not a
   format/filename heuristic. A nonwinning candidate leaves the
   preceding ordinary or structured record untouched.

The three plans are a small fixed subset of ten context geometries
and four numeric modes investigated in the local exact feasibility
study. Gap context with exact digit widths is useful for the
heterogeneous earthquake fields. Prefix context with physical widths
and bit planes is useful for the repeated timestamp/observation
fields, where a single-gap separator would lose the preceding
field identity. We do not ship the complex research search, nor
require the user to identify which of those schemas is present.

The research kind is **11**, outer width zero. The actual FZC1
wrapper and earlier kinds 0–10 are unchanged. Kind 11 has a
39-byte little-endian payload header:

| Field | Bytes |
| --- | ---: |
| Plan ID (0 gap delta byte, 1 gap delta bit, 2 prefix delta bit) | 1 |
| Digit marker count | 4 |
| Decoded skeleton bytes | 4 |
| Decoded grouped numeric bytes | 4 |
| Stored skeleton frame bytes | 4 |
| Stored grouped numeric frame bytes | 4 |
| Ordered map of eighteen absent literal bytes, widths 1–18 | 18 |

Two independent checksummed Zstd frames follow. The decoder derives
the lane counts from the skeleton; it does not require an external
schema or encoder state. It inverses each lane and writes literal
fragments and exactly padded digits into the caller-owned output.
The header and source CRC remain part of the complete actual-file
reader. The bounded per-worker working set still requires native
measurement before integration; the new intermediates are not hidden
inside the existing codec-scratch counter.

## Explicit development policies and reproduction

`markers` (diagnostic v7) independently compares the marker payload
to ordinary. `portfolio-markers` (v8) retains the smaller of the
existing portfolio and marker-only record, deterministically choosing
the earlier portfolio on equal sizes. The marker record can require
one shared literal frame and at most three numeric frames; it is one
completed full record trial, not one Zstd call. The extended
portfolio retains the 141 ordinary/numeric sample-call bound and
at most four completed record trials. Existing policies and v1–v6
diagnostic schemas remain available.

```powershell
$Probe = 'out/research-cpu/Release/flitzzip_numeric_research.exe'
& $Probe --write-scratch input.json 128 8192 5 portfolio-markers experiment.fzc1
& $Probe --verify-scratch experiment.fzc1 128
& $Probe --restore-scratch experiment.fzc1 128 recovered.json
```

Build the optional non-installed `FLITZZIP_BUILD_CPU_RESEARCH=ON`
target first. Use the [standard-library measurement driver](palette-candidate-research.md#reproduce-the-native-research-matrix)
with the exact JSON manifest and `--policy plain --policy portfolio
--policy markers --policy portfolio-markers --level 1 --level 5
--level 9`. The driver additionally checks the exact per-record
minimum. Add a new `--materialize-root` for actual archives, and
use the [independent reader](scratch-archive-research.md#reproduce-actual-archives-and-independent-decoding)
for a separate exact source-byte comparison. Neither relies on
the encoder's input type or in-memory transform output.

## Native actual JSON evidence

The Win64 LLVM Release research executable has SHA-256
`545044864b63068795379e58ef8854aca2fc7f08aa6469a765492bd503aca926`.
Its native self-test checks 1,548 independent internal byte-code
coordinates and roundtrips, four exact marker record cases, and
all prior numeric, decimal, column and palette tests. The optional
independent Python reader derives marker groups and reconstructs
source bytes rather than invoking native code.

All four original JSON sources, three levels and four policies
produce 48 complete actual files, each written, separately verified
and restored, and independently compared to the original. The old
level-one and level-five ordinary and portfolio archive SHA-256
match their earlier actual files. All marker-only and extended
portfolio archives select kind 11 on these inputs. The eight
level-five/nine marker sizes and plan IDs match the exact
independent prototype frame sizes after accounting for its
three-byte larger experimental header.

| Original JSON | Source bytes | Old portfolio 5 | Marker 1 | Marker 5 | Marker 9 | Strongest measured Zstd 1.6.0 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| USGS 2023 window | 3,507,119 | 397,287 | 337,356 | 293,828 | 270,611 | 299,249 |
| USGS 2024 window | 3,142,040 | 361,997 | 308,921 | 268,208 | 247,347 | 272,124 |
| NOAA Battery | 538,514 | 55,655 | 17,255 | 16,692 | 16,757 | 31,758 |
| NOAA San Francisco | 556,733 | 53,894 | 15,844 | 15,914 | 15,888 | 31,751 |

The best actual marker files are 9–10% smaller than the strongest
measured Zstd on the earthquake responses and 47–50% smaller on
the two independent observation responses. These are complete
actual archive sizes, not normalized JSON or a comparison against
uncompressed source. The earlier plain portfolio missed every one
of these sources. Do not extrapolate to arbitrary JSON or text;
the independent ordinary and literal controls and complete
verified-operation timings remain necessary.

## Earlier archive nonregression and mixed actual files

Across all 24 earlier real and control inputs at levels 1/5, the
ten-policy matrix produces **480 actual files**. Every one of the
384 earlier explicit policy archive SHA-256 values is identical.
All 96 additional files pass fresh native verify/restore and the
independent reader. Marker-only chooses 14 kind-11 records; the
extended portfolio retains the earlier winner except for two
additional household level-one blocks. Complete sizes change from
1,264,166 to 1,257,787 and 1,604,397 to 1,584,055 bytes on those
two files. Every combined record's descriptor and payload digest
matches the exact smaller independently encoded family, including
the ordinary and opaque controls. Six extent and filename boundary
cases also pass.

The [four-kind generated manifest](../benchmarks/corpora/marker-mixed-dec05.json)
concatenates exact 1 MiB terrain, station CSV and opaque excerpts
plus one complete NOAA source. The first three extents are aligned
at 1 MiB; the NOAA response is the partial final record. The two
orders and two different NOAA sources are integration controls,
not independent natural hybrid containers. An initial household
excerpt instead selected a marker record there too; the station
CSV is deliberately chosen to exercise all four kinds, not to
estimate a favorable corpus-wide ratio.

| Generated input / geometry / level | Plain | Portfolio | Markers | Extended portfolio |
| --- | ---: | ---: | ---: | ---: |
| Mixed 0 / 1 MiB / 1 | 1,418,902 | 1,242,214 | 1,292,335 | 1,206,661 |
| Mixed 0 / 1 MiB / 5 | 1,424,193 | 1,244,503 | 1,276,602 | 1,205,540 |
| Mixed 0 / 64 KiB / 1 | 1,423,152 | 1,267,158 | 1,314,436 | 1,233,763 |
| Mixed 0 / 64 KiB / 5 | 1,431,798 | 1,262,693 | 1,299,997 | 1,226,094 |
| Mixed 1 / 1 MiB / 1 | 1,418,241 | 1,241,553 | 1,290,918 | 1,205,244 |
| Mixed 1 / 1 MiB / 5 | 1,422,426 | 1,242,736 | 1,275,818 | 1,204,756 |
| Mixed 1 / 64 KiB / 1 | 1,422,038 | 1,266,044 | 1,313,848 | 1,233,175 |
| Mixed 1 / 64 KiB / 5 | 1,429,416 | 1,260,311 | 1,299,133 | 1,225,230 |

All 32 actual mixed files pass both readers. At 1 MiB, the extended
portfolio selects terrain palette kind 10, literal CSV kind 9,
raw kind 0 and JSON marker kind 11, exactly preserving each
independent winner without external type hints. The 64 KiB
files also retain the exact per-record minimum. The complete
size reduction over the previous portfolio is about 3%; most
stored bytes belong to the deliberately incompressible component.

## Actual verified creation and restore against peers

The complete workflow comparison uses the exact four original JSON
sources and native best marker levels 9, 9, 5 and 1 respectively.
It compares the extended portfolio, marker-only at that level,
extended level one where different, official Zstd 1.6.0 level one
and strongest measured 19/22 default/long27, the best previously
measured OpenZL v0.3.0 generic LZ/serial lane, and actual 7-Zip 26.06
LZMA2 ultra (`-mx=9 -mmt=1 -md=32m -ms=off`).
The 7-Zip executable SHA-256 is
`dd3757f31c97e33776f2590317d4fb12f2da075db3dbb1e3f94d0f2a01d84ffa`;
the Zstd and OpenZL identities are those in the
[previous portfolio comparison](portfolio-candidate-research.md#actual-general-purpose-peer-comparison).

Four rotating trials (one warmup, three measured) produce
108 exact actual files. Each FZC1 verified-create timer includes
staged decode and bytewise original comparison; peer timers include
actual compression plus a separate restore and source SHA-256 check.
Fresh restore is timed separately, followed by exact SHA verification.
The extra independent FZC1 byte-reader runs outside the timer.
The RAM-backed Wine, process startup and publication differences
remain, as in the earlier actual-file comparison.

| Original JSON | FZC1 best | Zstd 1 | Stronger Zstd | Best OpenZL | 7z ultra |
| --- | ---: | ---: | ---: | ---: | ---: |
| USGS 2023 | 270,611 | 411,556 | 299,249 | 404,149 | 301,982 |
| USGS 2024 | 247,347 | 376,356 | 272,124 | 368,871 | 276,334 |
| NOAA Battery | 16,692 | 52,757 | 31,758 | 50,644 | 30,292 |
| NOAA San Francisco | 15,844 | 52,096 | 31,751 | 49,432 | 30,086 |

| Input and stronger Zstd setting | Verified-create medians FZC1 / Zstd 1 / high / OpenZL / 7z (ms) | Restore medians, same lane order (ms) |
| --- | ---: | ---: |
| USGS 2023, 22 default | 184.59 / 58.90 / 1,758.96 / 146.84 / 1,179.99 | 62.17 / 21.94 / 29.23 / 39.66 / 136.92 |
| USGS 2024, 22 long27 | 180.02 / 52.55 / 1,741.68 / 148.25 / 1,019.43 | 55.64 / 22.34 / 26.75 / 49.93 / 125.96 |
| NOAA Battery, 19 default | 83.35 / 45.96 / 207.84 / 91.58 / 413.14 | 43.71 / 22.81 / 19.30 / 33.67 / 112.83 |
| NOAA San Francisco, 19 default | 76.02 / 42.70 / 242.74 / 106.92 / 362.39 | 46.15 / 18.77 / 16.56 / 30.74 / 122.16 |

FZC1 verified creation is 2.49–9.68 times faster than the
stronger Zstd and 4.77–6.39 times faster than 7z ultra, with
disjoint ranges across all four. Its complete files are also
33–68% smaller than the best tested generic OpenZL lane and
10–47% smaller than 7z ultra. All four 7z restore medians are
slower than FZC1. However Zstd level-one creation and both Zstd
restore lanes still win on all four. OpenZL's restore medians
also win; its verified-create medians win both earthquake
inputs but not the two NOAA inputs. The exact current
level-one extended files are 337,356 / 308,921 / 17,255 /
15,844 bytes; verified-create medians 125.51 / 113.94 /
68.55 / 76.02 ms. Changing effort is a measured tradeoff,
not a universal performance result.

The measurement driver passes all seven standard-library tests,
and the actual Win64 smoke on pinned grid, bicycle and NOAA inputs
checks 60 no-write diagnostics and 30 complete materialized
archives. The hosted native MSVC workflow adds a separate
single-line numerical JSON fixture alongside the earlier table.

## Cost of the exact extended portfolio on earlier families

A 432-file three-way verified-create/restore comparison repeats the
24 earlier inputs at their best earlier portfolio levels. It uses
the exact prior palette-pruned executable, the same portfolio on
the marker executable, and the new extended portfolio. Each lane
retains its previously measured archive SHA-256 and exact
source restore; six rotations give five measured samples.

| Scope | Same prior portfolio create, internal / wall | Extended vs same portfolio create, internal / wall |
| --- | ---: | ---: |
| All 24 | -0.8% / -1.0% | +3.6% / +2.8% |
| Ten binary arrays | -0.8% / +0.4% | -1.5% / -0.8% |
| Seven literal tables | -1.4% / -2.7% | +24.2% / +22.9% |
| Seven ordinary controls | +5.8% / -2.2% | +1.3% / approximately 0% |

No same-policy prior-to-new comparison has a disjoint adverse
range. Five literal-table extended create ranges are disjoint
adverse; the old winning records at these best levels are already
smaller, so evaluating an additional marker candidate is usually
unnecessary work. This is a real cost, not a benchmarking
exception to hide. No old policy is replaced, and the extended
portfolio is an explicit exact-size reference only. Restore
medians largely overlap; the new decoder still needs profiling.

## Practical adaptive admission and inverse work

The exact extended reference and all prior policy bytes are retained.

The new explicit `portfolio-adaptive` diagnostic v9 retains an
already selected structured record (kind 2–10) and invokes the
marker family only after a raw or ordinary record (kind 0/1).
This is a deterministic admission decision, not a changed
serializer or a statistical claim about all inputs. It cannot
expand the original portfolio. Unlike v8, it may miss an additional
marker win after a structured record. Both reference policies
remain available. The measurement driver checks the admitted
record descriptors against the measured independent families,
including exact ties, at the same 141-sample/four-trial bounds.

The inverse and encoder also cache one 16-bit lane index per
admitted digit run. Grouping no longer rescans the skeleton and
recomputes context CRCs; recovery uses the same lane order while
copying literal fragments. The typed little-endian loads and
200-byte decimal-pair table retain exact padded digit spelling,
including width-one codes. The new lane allocation is bounded
by 4,000,000 bytes, not included in the codec-scratch counter.
The four original JSON inputs require 187,210–301,212 lane
bytes each. Direct coordinate tests independently check the
skeleton, original code stream and all three inverse plans.

The new Win64 LLVM Release executable SHA-256 is
`1a586796abcc157061de3623a4ee20955cd2363d25d9a311e290e48ebe0de637`.
The actual regression matrix covers 528 earlier-corpus files,
60 original JSON files and 40 generated mixed files. All
480, 48 and 32 corresponding earlier archive hashes remain
identical. Every newly admitted archive is verified, restored
and compared independently to the source bytes. On the 48
earlier-corpus cases, adaptive produces exactly the original
portfolio archive; it deliberately foregoes the two household
level-one incremental gains of 6,379 and 20,342 bytes from v8.
On all twelve JSON and all eight mixed cases, v9 produces the
exact same archive as v8. Six extent/name cases, eight
standard-library tests, 66 no-write diagnostics and 33 actual
materialized driver archives also pass.

A separate exact-v8 comparison of the previous and new executable
covers eight actual inputs (four original JSON, two household
level-one winners, two four-kind mixtures), six pairs each with
five timed observations per lane. Across their case medians,
verified creation changes by +0.3% internal/+0.5% wall, verify
by -7.6%/-6.2%, and restore by -5.7%/-2.3%. No operation has
disjoint adverse or favorable ranges. These are modest measured
changes under Wine, not a native throughput guarantee.

A new 432-file actual three-way comparison on the same 24
earlier cases uses the old marker executable's portfolio, the
new full v8 reference and new v9. All archive and source digests
match their corresponding matrix. Negative changes mean less
verified creation time.

| Scope | Adaptive vs original portfolio, internal / wall | Adaptive vs new extended, internal / wall |
| --- | ---: | ---: |
| All 24 | +1.9% / +1.4% | -4.8% / -2.7% |
| Ten binary arrays | +0.4% / +0.7% | -3.4% / -2.7% |
| Seven literal tables | +1.9% / +1.2% | -24.5% / -23.5% |
| Seven ordinary controls | +6.9% / +2.5% | +7.2% / +2.2% |

Adaptive creation has no disjoint adverse range against the
original portfolio. Six table cases have disjoint favorable
internal ranges versus v8; the previous redundant table work
is avoided. Ordinary-control differences overlap and must not
be called faster. Restore still needs additional optimization:
median changes against the original portfolio are +5.6%
internal/+2.4% wall, with one initially disjoint adverse
sea-surface-temperature range. A separate 108-file repeat
uses eleven timed observations per lane on both temperature
inputs and one table. The initially adverse 2024 internal
restore ranges now overlap (11.9–21.7 vs 13.8–20.7 ms),
as do wall ranges (25.4–49.5 vs 32.9–53.7 ms). No repeated
operation has a disjoint adverse range against the original
portfolio. The practical reference is still explicit
and not an installed default.

The wider integration and exact hardware handoff are described in
[structured CPU profile promotion](structured-profile-promotion.md).

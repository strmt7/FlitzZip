# Actual non-installed FZC1 research archives

The preceding [numeric](cpu-candidate-research.md), [decimal](decimal-candidate-research.md),
[literal](literal-column-research.md) and [palette](palette-candidate-research.md)
probes construct complete in-memory encoded records and account for a
complete file wrapper. This development-only extension makes that
accounting a real file, with independent serialized readback and a
separate restore command. It is not a FLZIP version, installed feature,
release candidate format or promise of reader compatibility. The normal
positional probe still writes no archives and retains the earlier
`v1`–`v5` diagnostic schemas. The later explicit [unified portfolio](portfolio-candidate-research.md)
uses schema `v6` with the same actual-file record kinds.
The [digit-marker research](marker-candidate-research.md) adds
explicit v7/v8/v9 policies with kind 11, still only in the development
reader/writer. The [maximum-ratio research](maximum-ratio-research.md)
adds explicit v10/v11 with two independent high ordinary references
and a separate conservative high-admission policy,
without changing record kinds or the installed format.

## Commands and exact format

Build the existing non-installed `flitzzip_numeric_research` target with
`FLITZZIP_BUILD_CPU_RESEARCH=ON`. These explicit commands write only to
the new caller-selected paths; existing files are not replaced.

```powershell
$Probe = 'out/research-cpu/Release/flitzzip_numeric_research.exe'
& $Probe --write-scratch input.csv 128 8192 5 text-mixed experiment.fzc1
& $Probe --verify-scratch experiment.fzc1 128
& $Probe --restore-scratch experiment.fzc1 128 recovered.csv
```

The source is limited to the supplied maximum MiB (1–2048); block size
is a power of two, 64–8192 KiB. The existing explicit policy and level
limits apply. `--write-scratch` encodes into a private publication
transaction, reopens the actual staged file and independently restores
and compares each byte against the original source, before atomically
publishing without overwrite. The separate verify and restore commands
consume the actual file from a fresh process. Restore stages its output
and publishes only after complete length/CRC readback. The archived name
is informational bytes, never an output path. No directory tree,
timestamps, external dictionary, parallelism or GPU stages are involved.
The report includes complete archive bytes, original bytes, block count,
original CRC, elapsed operation time, owned codec scratch buffer capacity,
encoder workspace bytes and a verification flag. These are not full
process-memory counters. It does not
change the prior positional probe's in-memory timing boundary.

The development wrapper uses little-endian fields, exactly the former
modeled byte accounting:

| File field | Bytes |
| --- | ---: |
| ASCII `FZC1` | 4 |
| Original byte extent | 8 |
| Original CRC-32 | 4 |
| Record count | 4 |
| UTF-8 filename byte extent | 2 |
| Informational UTF-8 filename | declared extent |

Each record has a ten-byte descriptor: one kind byte, one physical word
width byte (zero for ordinary/literal), four original extent bytes and
four stored payload extent bytes. Selected stored extent is at most the
original extent. Nonfinal blocks use the same power-of-two geometry;
the last may be partial. An empty source has no records and CRC zero.
The actual file must end after the declared records. Each record is
independently recoverable; its transform representation is described in
the earlier development guides:

| Kind | Representation |
| ---: | --- |
| 0 | Original raw bytes |
| 1 | Complete checksummed Zstd frame |
| 2–7 | Equal-extent shuffle, modular delta-shuffle, XOR-shuffle, bit planes, delta bit planes, XOR bit planes; one checksummed frame |
| 8 | Compact bit-exact decimal integer channel planes, seven-byte decimal header, bitmap and original exception words, one checksummed frame |
| 9 | Literal row/column header and independent ordinary/fixed/mixed lexical streams |
| 10 | Exact frequent-word palette, token frame, optional dense frame and original partial-word tail |
| 11 | Exact absent-byte digit-marker skeleton and grouped modular numeric planes, two independent frames |

This header and these kinds are explicitly reserved to the research
executable. Do not use them in the current product reader/writer or
promise stable interoperability for development files. The core
publication transaction is reused without changing its product code.

## Actual serialized and independent readback evidence

On the same Win64 LLVM Release cross-build, pinned Zstd 1.5.7 runtime
and RAM-backed Wine environment, materialize all 24 pinned inputs at
levels 1/5 across seven explicit policies: plain, hybrid, palette,
hybrid-palette, text, text-numeric and text-mixed. All **336 complete
actual files** have exactly the previously measured per-block descriptors
and modeled size, independently parsed from the actual file wrapper.
Every staged writer readback, separate native verify and separate native
restore succeeds; the restored file SHA-256 is the pinned input SHA-256.
The total archive bytes are 591,457,019, decoded output bytes
2,373,339,262 (2,964,796,281 logical bytes combined). Only one owned
archive/output pair exists at a time. The original source SHA is checked
before and after each rotation. Repeated full regenerations create the
same 336 files with **identical archive SHA-256**; the independent Python
reader using its own NumPy coordinate transforms and Zstandard binding
compares every actual decoded byte directly against the original sources,
including with the tracked reader implementation and the final
decode-only workspace.
This reader does not invoke the native codec or native transform code.

The complete native research files, not merely modeled payloads, therefore
have these representative sizes on the exact previously compared inputs:

| Input | Actual FZC1 best family/level | Actual best Zstd 1.6.0 | Difference in complete bytes |
| --- | ---: | ---: | ---: |
| GLOBE middle I16 | 773,133 | 1,156,742 | 33% smaller |
| ERSST 2001 F32 | 291,272 | 401,758 | 27% smaller |
| Household first F64 | 1,231,389 | 2,046,949 | 40% smaller |
| Air-quality first F64 | 290,653 | 509,405 | 43% smaller |
| Household first literal | 1,222,679 | 2,121,765 | 42% smaller |
| Air-quality first CSV | 317,629 | 608,153 | 48% smaller |
| Bike hour CSV | 115,743 | 193,879 | 40% smaller |

The exact licensed source manifests and reviewed Zstd/7z/OpenZL peer
commands and stronger/adverse controls remain linked from the earlier
research guides. The selected explicit policies are workload-specific;
this is not an automatic production policy, an equal-work comparison or
a universal improvement on arbitrary files. Ordinary documents, opaque
and already-compressed sources retain their earlier record choices.

Six additional actual boundary files cover empty and single-byte input,
an exact 64 KiB block, 64 KiB plus one byte, a non-ASCII informational
filename and 8 MiB plus one byte. Separate native restores are exact,
occupied output attempts do not change the existing archive or restore,
and the ordinary Zstd control is declined as a non-FZC1 file. No
production archive reader or archive kind is changed.

## Separate decoder-only workspace

The first fresh-process reader reused the encoder-oriented workspace
constructor and therefore reserved a full 16,809,984 bytes of transform
and trial buffers for every 8 MiB-geometry verify or restore, even on a
raw or ordinary frame. The follow-up creates only the decoder context;
ordinary frames decode directly, and transform scratch grows to the
largest actual inverse extent without geometric capacity growth. The
positional and writer encoder still use their earlier exclusive buffers.
The exact complete-file matrix repeats on the new executable: all 336
actual archives, original descriptors and digests match the prior
files, and all native and independent Python readbacks pass.

Every fresh verify and restore reports **zero encoder workspace**.
Of the 336 actual files, 290 need no codec inverse scratch at all;
all others retain at most 8,388,608 bytes. Representative retained
codec scratch capacities (not complete process memory):

| Selected file | Decoder-only codec scratch bytes |
| --- | ---: |
| GLOBE middle, combined 1 | 1,887,790 |
| Household first F64, combined 1 | 4,536,279 |
| ERSST 2001, combined 1 | 442,308 |
| Household first literal, mixed 5 | 0 |
| Opaque, plain 1 | 0 |

Literal partitions, decoded/output buffers, product publication and
Zstd decoder context memory are not included in this counter. Full
working-set qualification remains a strong-PC measurement. The native
self-test checks fresh ordinary, transformed and repeated ordinary
readback with no compression context or unnecessary inverse storage.

A paired fresh-process verify/restore study uses one exact complete
archive per each of the same 24 cases, chosen from the previous
independent family/level measurements. The actual archive SHA-256 is
identical across old/new readers. Six pairs (five timed after warmup)
for both verify and restore yield 576 exact operation readbacks; each
restore SHA-256 equals the original. The optimized internal operation
median improves in 46 of the 48 case/operation pairs and the whole
process wall median in 41 of 48. Seven whole-process and two internal
medians are worse; no adverse range is disjoint. The retained ranges,
including the slower medians, remain in local evidence.

| Input and operation | Earlier/decoder-only elapsed (ms) | Earlier/decoder-only wall (ms) |
| --- | ---: | ---: |
| GLOBE middle verify | 63.00 / 52.49 | 89.01 / 75.69 |
| GLOBE middle restore | 79.05 / 58.23 | 102.73 / 88.86 |
| Household first F64 restore | 58.62 / 47.55 | 83.12 / 69.53 |
| Literal household first restore | 148.07 / 136.51 | 170.17 / 156.47 |
| Opaque restore | 54.77 / 36.57 | 76.04 / 60.49 |
| Bike day verify | 20.62 / 14.13 | 41.41 / 36.55 |

This is a reduction in unnecessary decode workspace and often startup
cost, not a general application speed or full-process memory result.
The exact three cross-build executable identities are the first actual
writer `cfde0b6c7cb30d088a8c119fda3ffdc022e51ed438700a02163d4d4196c6afef`,
the preflight-refined prior reader
`8b0b7069a3284060761439201278147e10d06db16f44b3f67b85a681a50ed1fd`,
and final decoder-only reader/writer
`30b374ffe2a2d2dea75c57e3fcf4452b7eefc4697baa72190f53c735853c0a53`.

## Direct and compact literal row recovery

The previous literal record reader reconstructed each lexical column into
its original text, then split those strings again to assemble a second
full decoded block and copy it to the caller. The follow-up writes into
the existing exact decoded output span. Ordinary decoded streams are
moved or borrowed, rather than copied to new strings. Fixed and mixed
lexical streams retain only inverse packed integer codes, scale bytes and
literal exceptions; one reusable 32-byte field buffer preserves canonical
spelling as each row is assembled. The all-ordinary path uses the same
direct delimiter cursor as before, without per-token lexical dispatch.
The row, token, stream-byte, exception and original output extents still
have to agree. No encoder or serialized record bytes change.

Three incremental cross-builds (direct output, compact cursor, and
compact with the ordinary-only fast path) each regenerated all 336
actual files with the same archive SHA-256, including independent Python
readback, native verify, separate native restore and six boundary cases.
The final executable identity is
`6da50e9901aa84950b28e3210142c0e3498445158e059ead54a21349cc520b8c`;
the native transform self-test exercises 36 literal exact checks,
including empty fields and mixed raw/fixed/mixed/exceptional rows.
A test-only refactor subsequently separates geometry checks from lexical
checks; the rebuilt executable
`651a946314edf1dfdf3281e2e0a40678f9330a42d13afb4261a21fcdcd980e3b`
passes all 36 checks, 70 representative complete archives and the six
boundary cases with identical archive digests.

Actual stream metadata across the seven real table sources (13 literal
records at the best tested level per policy) measures the following
logical retained stream data. This is neither allocator capacity nor
whole-process residency; it excludes the unchanged row bitmap, decoder
context, caller output and temporary transform input. The maximum final
lexical intermediate is 554,096 bytes; only one such inverse input is
transiently duplicated during initialization.

| Policy | Reconstructed column/row bytes before | Compact retained bytes after | Change |
| --- | ---: | ---: | ---: |
| Ordinary columns | 69,835,565 | 69,835,565 | No extent change, no extra string copy |
| Fixed lexical | 69,835,565 | 56,336,854 | 13,498,711 fewer |
| Mixed lexical | 69,835,565 | 55,719,536 | 14,116,029 fewer |

An additional full decoded block allocation and copy (up to 8 MiB) is
avoided in every literal record. One 8 MiB household record retains
2,033,087 fewer logical stream bytes even before that output-block
saving. The whole-block scratch counter remains separate.

The final 24-case paired study checks 576 operations against the prior
decoder-only executable; exact files are shared, with six rotated pairs
(five timed after warmup). The median of per-case verify/restore internal
time changes on the 14 literal operations is -17.9%; whole-process time
changes by -12.7%. For the 34 numeric, ordinary and opaque control
operations the corresponding medians are +1.2% and +1.0%; no adverse
range is disjoint. An additional 756-operation three-way rotation
compares the published decoder, the intermediate direct-output decoder
and final reader across seven sources, all three literal policies and
both operations. Each restore matches the exact original SHA-256.

| Policy | Final vs published internal median change | Final vs published wall median change | Internal medians improved |
| --- | ---: | ---: | ---: |
| Ordinary columns | -3.2% | -3.3% | 9 of 14 |
| Fixed lexical | -15.1% | -7.2% | 13 of 14 |
| Mixed lexical | -18.4% | -13.9% | 13 of 14 |

The ordinary-only fast path addresses the first compact-cursor trial's
adverse transport-file observations. No final published-baseline
comparison has a disjoint adverse range; not all medians improve.
The final mixed route beats the direct-only internal median in 12 of 14
operations. One ordinary air-quality verify showed a disjoint wall
regression against the intermediate direct-only build (not the published
baseline). A separate 12-rotation repeat (11 timed) shows overlapping
ranges and wall medians 58.44 ms direct versus 57.97 ms final.
The earlier and final complete timings, including unfavorable
medians, are retained locally. This is a RAM-backed Wine diagnostic,
not a promise of native Windows speed, a universal Zstd restore win,
or a change to the installed application.

## Reproduce actual archives and independent decoding

The standard-library [measurement driver](palette-candidate-research.md#reproduce-the-native-research-matrix)
retains its no-write default. Add `--materialize-root` naming an existing
local directory and, if needed, `--max-materialized-mib` (default 4096).
After the timed positional measurements it writes, verifies and restores
one actual FZC1 file per case/level/policy, independently parses wrapper
and record extents and checks restored SHA-256 against the manifest.
Actual sizes must agree with the earlier deterministic diagnostic
records. The preflight logical output bound includes raw extents,
metadata and restored bytes; it is not a filesystem write-amplification
or process-memory measurement. Owned temporary files are removed, and
the new JSON receipt records actual archive/restore hashes and each
operation's time and retained codec workspace counters. The user may instead retain an individual native
archive from the explicit manual commands above.

For an additional independent reader, run the optional local script:

```powershell
python tools/research/independent_scratch_reader.py `
    --archive experiment.fzc1 --source input.csv --max-mib 128
```

It compares only to an explicitly supplied original source and writes
no restored output. This optional development diagnostic was exercised
with NumPy 2.3.5 and python-zstandard 0.25.0 (Zstd 1.5.7). Review
[NumPy's exact tagged license](https://github.com/numpy/numpy/blob/v2.3.5/LICENSE.txt)
and [python-zstandard's release metadata and notices](https://pypi.org/project/zstandard/0.25.0/)
before provisioning a separate research Python environment. The locally
installed distributions include their original notices; no package or
bundled libraries are redistributed. Neither dependency is required by
the product, native research executable, standard-library measurement
driver or hosted CPU package. There is no new runtime dependency.

Five standard-library driver contracts pass locally; an actual Win64
cross-build driver smoke verifies 28 diagnostic invocations and 14
materialized archives on the two pinned grid/transport files. The
separate optional native MSVC workflow exercises direct native
materialization on its owned fixture after the package evidence is
retained. No release output is modified.

## Actual verified creation and whole-process restore against Zstd

The separate paired application-like diagnostic uses eight representative
pinned inputs selected before timing: the terrain, sea-temperature,
decimal, original household/air/transport tables, project TAR and opaque
control. Each FZC1 lane uses its best previously measured explicit
family/level 1/5; the peer is the exact official Zstd 1.6.0 level-one
checksummed single-thread frame and the stronger previously measured
19/22 default/long27 frame (no numeric effort equivalence is assumed).
The output sizes match the previously recorded actual files. Four
rotations per lane include one warmup, three measured runs, with
rotating lane order, one owned RAM-backed file set and persistent Wine
server. Source and restored SHA-256 and every actual archive digest are
retained. An earlier full 96-file series and the final decoder-only repeat both
pass exact readback; the table reports the final executable. Both raw
series remain local.

Timing boundaries: FZC1 verified create is the whole `--write-scratch`
process, including codec work, actual staged-file decode and bytewise
source comparison, and atomic publication. Zstd verified create includes
its actual compression process, a separate actual decompression process
and independent restored SHA-256 inside the timer. FZC1's additional
Python byte readback is outside that timer. Each restore is a further
fresh-output process with independent restored SHA-256 checked outside
the timer. FZC1 stages and atomically publishes its restore; Zstd
writes directly. This is not a loader-neutral isolated codec benchmark.

| Input, stronger Zstd setting | FZC1 / Zstd 1 / stronger verified create median (ms) | FZC1 / Zstd 1 / stronger restore median (ms) |
| --- | ---: | ---: |
| GLOBE middle, 22 long27 | 192.75 / 94.37 / 2,617.33 | 84.88 / 36.83 / 40.80 |
| Household first F64, 22 long27 | 193.01 / 144.31 / 10,693.68 | 86.92 / 44.69 / 60.33 |
| ERSST 2001, 19 default | 74.02 / 41.10 / 173.09 | 44.11 / 22.88 / 23.99 |
| Household first literal, 19 long27 | 614.27 / 176.69 / 17,820.73 | 180.77 / 49.36 / 60.92 |
| Air-quality first CSV, 22 default | 176.21 / 67.38 / 4,450.70 | 66.27 / 27.44 / 30.28 |
| Bike hour, 22 default | 116.94 / 49.87 / 488.84 | 59.13 / 22.15 / 26.93 |
| Project TAR, 22 long27 | 59.47 / 51.20 / 447.98 | 37.68 / 21.56 / 21.25 |
| Opaque control, 19 long27 | 133.12 / 91.86 / 5,573.35 | 69.92 / 39.81 / 36.68 |

On the six winning real structured inputs, actual FZC1 verified
creation is 2.3–55 times faster than the stronger peer, despite the
27–48% smaller complete files. All of those high-effort creation
ranges are disjoint. For example, household first F64 archives are
1,231,389 versus 2,046,949 bytes; verified create ranges are
179.58–250.08 versus 10,193.19–10,988.49 ms. The lower-effort Zstd
lane, however, creates faster on **all eight inputs**, and both peer
restore medians win on all eight. Project TAR favors the stronger Zstd
size; the opaque size difference is negligible. Speed against one
high-effort lane is not an overall application advantage. These are
real research-file workflows on the disclosed Wine environment, not
installed product performance or a high-end native-Windows result.
Repeat equivalent boundaries with RAM-only and physical storage and
process-memory evidence on the maintainer's CPU before considering a
shipping high-ratio policy. Existing default release behavior is intact.

## Compact actual-file recovery and retained decoder storage

The actual FZC1 reader can restore kind-zero raw payloads directly
into its caller-owned decoded block. It still accounts for the exact
record extent, original bytes and complete source CRC; the raw
decoder callback is no longer necessary for that file path. A wholly
raw archive no longer needs a duplicate record-payload allocation
(up to 8 MiB). A mixed archive retains only the largest previously
encountered non-raw record and passes its active extent to the decoder.
Later smaller records do not shrink and re-zero that retained storage.
This is a buffer-lifetime change, not a new serialization or a change
to publication/readback semantics.

The palette reader now keeps a packed token frame in its original
bit-plane layout. It counts zero tokens by combining the planes,
then restores groups of up to eight tokens directly into the output.
This removes the expanded token array, saving one byte per original
complete word (up to 4 MiB with width two). The token-count comparison
retains the previous admitted token values and ignores unused final
group bits as before. The direct tests compare 128 exact packed/raw
population coordinates (all 16 palette sizes and eight tail extents).

Literal row encoding splits each candidate row once per pass into
borrowed field views, instead of counting delimiters then splitting.
It preserves the exact width, empty final fields, irregular rows
and original exception representation. Lexical recovery uses typed
little-endian signed loads, constant exact zero spellings and a
one-value nonzero formatting cache. No lexical normalization or
change to the fixed/mixed decimal stream occurs.

The measured Win64 LLVM Release research executable SHA-256 is
`927c0afe5b93d8fa33c40deb6d076b0b11e7ee2ee49ed1815c83425a14722f68`.
The 528 earlier-corpus, 60 original JSON and 40 generated mixed
actual files all reproduce their prior complete archive SHA-256
and independently restored source bytes. Six extent/name cases
still pass. The 456-file paired comparison covers all 24 earlier
practical-policy cases, six additional ordinary/fixed lexical
table policies, four JSON inputs and four heterogeneous mixed
geometries. Six pairs give five measured observations per lane;
all complete archive digests and independently restored source
digests match. Relative changes below are medians across case
medians, with negative values indicating less time.

| Scope (cases) | Verified create, internal / wall | Verify, internal / wall | Restore, internal / wall |
| --- | ---: | ---: | ---: |
| All (38) | -1.2% / -1.4% | -0.6% / +1.3% | -0.3% / +0.7% |
| Binary arrays (10) | -7.1% / -4.5% | -4.5% / -3.4% | -0.9% / -4.0% |
| Literal tables (13) | -2.1% / +1.8% | +1.4% / +6.8% | -2.8% / +3.0% |
| Ordinary controls (7) | +8.1% / +0.2% | +0.3% / +2.3% | -0.1% / -1.7% |
| Original JSON (4) | +3.3% / +1.9% | +4.3% / +4.8% | +11.4% / +6.8% |
| Mixed geometries (4) | -0.8% / +5.5% | -4.7% / -12.0% | +3.2% / -3.6% |
| Palette-selected subset (3) | -0.6% / -2.4% | -8.0% / -4.0% | -0.3% / -4.8% |

No initial verified-create or verify range is disjoint adverse.
One small bicycle-day restore internal range is disjoint adverse.
A 300-file repeat on 15 cases (all seven ordinary controls, all
four JSON, two palette arrays and two tables) has nine timed
observations per lane and no disjoint adverse range. Bicycle-day
internal restore ranges overlap at 14.83–20.53 and 14.33–22.97
ms. Overall repeat changes are -0.8%/-2.8% create, -0.2%/+2.2%
verify and +2.8%/+2.0% restore (internal/wall). These changes target
explicit allocation/lifetime reductions; the modest and sometimes
adverse timing medians are not claims of broad native-machine
speed improvements. Full native working-set measurement and
product-profile qualification remain necessary.

The final source adds three direct in-memory record-reader contract
checks: raw bypass with no payload allocation or decoder invocation,
first non-raw active extent, and smaller subsequent extent with
retained storage. The resulting executable SHA-256 is
`dd0be2ba4591df2957311d61fb9b1b7331c8bbc11db8854da256e5ffe9b4b586`.
It passes the entire native self-test and repeats 132 exact actual
archives on six representative sources across all eleven policies
and two levels, six extent/name cases, 66 no-write diagnostics and
33 driver-materialized archives. The timed executable above differs
only by the subsequent direct contract test and interface comments.

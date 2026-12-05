# CPU compression architecture experiments

These are development experiments, not a change to `.flzip`, its shipped
codec policy or a release announcement. The comparison baseline is product
source [`ecd3b7c`](https://github.com/strmt7/FlitzZip/commit/ecd3b7c005ea1aec57207c04cc31d281e0703f47),
which passed the December 5 Windows CPU package rehearsal. The official
Zstandard 1.6.0 Win64 CLI was the independent peer; the scratch prototypes
used Zstandard 1.5.7. All source bytes, including the unique controls, were
independently recovered. Do not extrapolate these data to GPU, native
high-end CPU, physical storage or every archive workload.

## Partial and shifted snapshot references

The research basis is [FastCDC (USENIX ATC 2016)](https://www.usenix.org/conference/atc16/technical-sessions/presentation/xia),
[VectorCDC (USENIX FAST 2025)](https://www.usenix.org/conference/fast25/presentation/udayashankar)
and the [2024 comparative CDC preprint](https://arxiv.org/abs/2409.06066).
These establish existing content-defined grouping techniques and motivate
measuring boundary distributions and processing cost. They are not evidence
of an original FlitzZip invention. The [Zstd 1.6 CLI manual](https://github.com/meta/zstd/blob/v1.6.0/programs/zstd.1.md)
also admits long-window and base-dictionary patch comparison; use those
controls rather than comparing only the default window.

### Experimental representation and accounting

The Python scratch writer created a separate `FZRP` stream with a 12-byte
header, one 13-byte descriptor per unique record (kind, decoded/stored
lengths and optional base ordinal), payloads, then each named file's 18-byte
recipe header, UTF-8 name and four-byte ordered record references. Every
literal could be raw or an independent checksummed Zstd level-five frame.
The 256 KiB, 1 MiB and 8 MiB target matrix included four policies:

- independent literals;
- fixed-size exact references;
- content-defined exact references from a generated 64-bit shift recurrence,
  with minimum target/4, maximum target times four and target-minus-one
  boundary mask;
- fixed-size references with a separate aligned delta candidate. Only an
  earlier literal of the same length at the same ordinal is allowed as a
  base. A majority of three 64-byte samples must agree before computing a
  full XOR residual. Choose a smaller actual checksummed XOR frame or bounded
  replacement runs (four-byte offset, two-byte length, literal new bytes),
  otherwise the ordinary literal. No delta-on-delta chains.

All exact candidates use length and SHA-256 as a lookup, then compare every
source byte before reuse. Sources are immutable read-only mappings, not
retained duplicate buffers. The experiment admitted at most 512 MiB of
source, 100,000 unique records and one 640 MiB scratch archive at a time.
It created and independently decoded all 72 complete representations and
checked final-member recovery separately, including original source CRC and
byte equality. Full and selected numbers below count logical payload bytes
read by the scratch reader without a decoded-record cache; index bytes are
charged separately. They are not device I/O traces or speed measurements.

The three opaque cases use reproducible 32 MiB seeded files (seeds 706821,
706822 and 706823). The near case changes one byte at 3 MiB + 731 and 4 KiB
at 19 MiB + 123 in the middle file, with the final file identical to the
first. The shifted case inserts 4 KiB at 11 MiB + 123 in the middle file
using Python Random seed 9. Opaque source generation uses 4 MiB `randbytes`
chunks; the aligned edit XORs its first byte with one, then each byte of
the 4 KiB region with 1 + (offset within the edit modulo 251).
The household cases use the [pinned UCI excerpts](../benchmarks/corpora.md):
for shifted data remove the first 5,000 complete rows of the first excerpt,
append the first 5,000 literal middle-excerpt rows, then include an exact
first-excerpt copy. Unique data uses the three unmodified excerpts. The
source-history case uses actual `git archive --format=tar` at `91d4f29`,
`e535bec` and `ecd3b7c` for `src/core`, `src/cli`, `src/zstd`, `docs/cli.md`
and `IMPLEMENTATION_PLAN.md`. All comparisons use the same three named
files and exact byte manifests.

The peer was a deterministic USTAR with checksummed Zstd frames, one thread,
efforts 1 and 5, default and `--long=27`. A separate bundle stores the first
file's standard frame plus the smaller ordinary or `--patch-from` frame for
each later file and a named recovery recipe. It is independently unbundled
and decoded using the actually recovered base. Count both complete USTAR
bundle bytes and raw frame payload sum; the latter omits recipe and padding.
The two FLZIP lanes use forced CPU, one worker, effort five and verified
publication, with default and streaming exact deduplication.

| Input (source bytes) | FLZIP default | FLZIP streaming | Best ordinary/tuned Zstd USTAR | Best patch payload / complete bundle | Best prototype (mode, target) |
| --- | ---: | ---: | ---: | ---: | --- |
| Opaque near (100,663,296) | 100,663,668 | 67,109,236 | 33,567,045 | 33,566,517 / 33,576,960 | 33,555,196 (delta, 8 MiB) |
| Opaque shifted (100,667,392) | 100,667,782 | 67,113,350 | 33,567,043 | 33,566,524 / 33,576,960 | 33,737,925 (CDC, 256 KiB) |
| Opaque unique (100,663,296) | 100,663,668 | 100,663,668 | 100,667,164 | 100,665,640 / 100,679,680 | 100,663,581 (fixed, 8 MiB) |
| Household shifted (62,905,385) | 9,501,848 | 6,329,326 | 3,239,940 | 3,219,635 / 3,225,600 | 3,502,370 (CDC, 256 KiB) |
| Household unique (62,914,418) | 9,544,088 | 9,544,088 | 9,550,707 | 9,548,074 / 9,553,920 | 9,894,344 (fixed, 256 KiB) |
| Source history (3,092,480) | 624,940 | 624,940 | 223,952 | 230,687 / 235,520 | 624,874 (fixed, 8 MiB) |

| Input | Best prototype metadata bytes | Final member payload reads | Full payload reads |
| --- | ---: | ---: | ---: |
| Opaque near | 207 | 33,554,432 | 100,663,853 |
| Opaque shifted | 2,669 | 33,554,432 | 100,667,392 |
| Opaque unique | 285 | 33,554,432 | 100,663,296 |
| Household shifted | 920 | 3,317,221 | 9,937,000 |
| Household unique | 4,161 | 3,349,774 | 9,890,183 |
| Source history | 132 | 213,770 | 624,742 |

The best prototype results select a lane **after** measuring the matrix;
that is an oracle, not an automatic policy. On aligned opaque changes the
delta representation nearly halves native streaming size but beats the
best tuned peer by only 0.035%. Shifted opaque input, real shifted text
and especially the project-history control favor tuned Zstd. The fixed
and CDC codecs also lose to native FLZIP on unique household text. The
small source-history example illustrates that coarse chunks miss many real
fine-grained references even when a larger Zstd window can reuse them.
Do not add this scratch format to the shipping product. A future study
should compare an independently bounded base-window dictionary or finer
references, include cold recovery of the changed member, and demonstrate
an advantage over tuned/patch peers on new real holdouts before a versioned
format design is justified. The [exact input manifests](../benchmarks/corpora/cpu-research-dec05.json)
are tracked. The full local scripts and measurements are retained under `competitive-cpu/dec05-subfile-reference-research`.

## Numeric prediction and byte/bit planes

For the later exact decimal-origin and interleaved-record candidate, see
[the separate follow-up](decimal-candidate-research.md). The earlier
negative household results here are deliberately retained.

The [ASPLOS 2025 lossless scientific floating-point study](https://userweb.cs.txstate.edu/~burtscher/papers/asplos25.pdf),
[typed data transformation preprint (2025)](https://arxiv.org/abs/2506.18062),
and [VLDB 2025 cross-metric evaluation](https://www.vldb.org/pvldb/vol18/p4396-hishida.pdf)
show that typed transforms and prediction can improve compression but trade
space against processing cost, and that no single algorithm dominates every
data class. We implemented independent unsigned modular prediction and
permutation code, not a port of those implementations. Neither a GPU result
nor a typed-column benchmark establishes an archive-application win.

### Real inputs and controls

The experiment uses two unrelated measurement domains plus terrain, with
source permission, original hashes and explicit derived-data boundaries.

- **GLOBE:** NOAA, *Global Land One-kilometer Base Elevation (GLOBE) v.1*,
  1999, [DOI 10.7289/V52R3PMS](https://doi.org/10.7289/V52R3PMS), accessed
  December 5, 2026. The freely distributable C10G tile is a 10800 by 4800
  little-endian signed 16-bit raster. We use two literal disjoint 768-row
  windows starting at zero-based rows 1600 and 3200; no elevation values
  were converted. The source ZIP SHA-256 is
  `cefce8580f0fcc1aff61fc569de9b1b4d761277afef7f2943af9c2dd80ef2d95`.
  [Original download](https://www.ngdc.noaa.gov/mgg/topo/data/elev/c10g.zip) ·
  [Binary geometry](https://www.ngdc.noaa.gov/mgg/topo/report/s11/s11D.html)
- **Household:** Hebrail and Berard's UCI measurements under CC BY 4.0,
  same first/last pinned text excerpts. Derived binary inputs contain all
  seven measurement columns interleaved as IEEE binary64 per row, or just
  the voltage column as IEEE binary32. Missing fields become a fixed NaN.
  This is a defined binary derivation, not compression of the original CSV;
  independent comparisons all use the identical derived bytes. The literal
  first excerpt also remains an unchanged text control.
- **ERSST:** Huang, Thorne, Banzon, Boyer, Chepurin, Lawrimore, Menne, Smith,
  Vose and Zhang (2017), *NOAA Extended Reconstructed Sea Surface Temperature
  (ERSST), Version 5*, [DOI 10.7289/V5T72FNM](https://doi.org/10.7289/V5T72FNM),
  accessed December 5, 2026; Jan–Dec 2001 and Jan–Dec 2024 `sst` grids.
  The [accompanying Journal of Climate paper](https://doi.org/10.1175/JCLI-D-16-0836.1)
  documents the data. For each year read the `NC_FLOAT` variable from the
  12 [original monthly netCDF files](https://www.ncei.noaa.gov/pub/data/cmb/ersst/v5/netcdf/)
  in dimension order, concatenate and serialize as little-endian IEEE
  binary32. Preserve missing-value bit patterns. This is a derived array,
  not the original netCDF container or a climate-analysis result.
- **Controls:** an actual project TAR at `ecd3b7c`, an ordinary checksummed
  compressed frame from that TAR, 16 MiB of independent seeded opaque bytes,
  and a small repeated IEEE edge-pattern fixture including negative zero,
  infinities, different NaNs, subnormals and an unaligned three-byte tail.
  The latter is correctness evidence, not a representative size claim.

The data were used as inert bytes; no corpus is shipped. See the
[permission decisions](../benchmark-permissions.md). [Exact input and acquisition hashes](../benchmarks/corpora/cpu-research-dec05.json)
are tracked. Derivation code and raw local results are retained under `competitive-cpu/dec05-numeric-transform-research`.

### Serialized feasibility matrix

The Python prototype created a complete binary `FZNT` scratch stream with
22-byte header, UTF-8 filename, original CRC and independently recoverable
8 MiB chunks with ten-byte descriptors. It tests widths two, four and eight
without relying on filename or user-declared type. Candidate permutations
are byte-plane or bit-plane grouping of original words, modular delta with
zigzag, or XOR against the preceding word. Prediction starts at zero for
each extent; the unsigned arithmetic preserves arbitrary IEEE bit patterns.
Partial tails remain literal. All candidates use actual checksummed Zstd
frames and choose raw when compression expands. A separate exhaustive
oracle tests all 18 candidates and verifies their inverse byte equality.

The adaptive lane uses at most three aligned 32 KiB probes, chooses a
candidate only if its actual sampled frames save at least 10% overall and
win a majority of probes, then evaluates **one** complete candidate. It
keeps the ordinary frame unless the full payload saves at least 3%.
Every actual scratch archive is read back independently. Single-process
Python timings are diagnostic and are not native throughput estimates.
The 78 scratch archives, 13 native archives, 78 ordinary/tuned peer
frames and a separate 52-frame level-19/22 comparison all recover exact
bytes. The table compares actual complete file bytes; peer standalone
frames omit the filename/index wrapper, favoring the peer.

| Input | FLZIP effort 5 | Python adaptive level 1 | Python adaptive level 5 | Best official Zstd 1/5/9/19/22 |
| --- | ---: | ---: | ---: | ---: |
| GLOBE middle | 1,274,498 | 852,874 | 882,704 | 1,156,742 |
| GLOBE late | 6,586,209 | 4,434,374 | 4,455,955 | 5,756,300 |
| Household first F64 | 2,725,144 | 3,119,887 | 3,125,665 | 2,046,949 |
| Household last F64 | 2,780,642 | 3,130,345 | 3,139,147 | 2,036,520 |
| Household first voltage F32 | 564,841 | 827,295 | 564,788 | 509,299 |
| Household last voltage F32 | 534,416 | 779,063 | 534,363 | 475,078 |
| ERSST 2001 F32 | 402,581 | 331,654 | 325,585 | 401,758 |
| ERSST 2024 F32 | 409,327 | 335,788 | 332,767 | 407,133 |
| Project TAR | 213,874 | 253,564 | 213,821 | 180,589 |
| Opaque control | 16,777,341 | 16,777,276 | 16,777,276 | 16,777,613 |
| IEEE edge/tail | 248 | 200 | 195 | 141 |
| Literal household text | 3,172,663 | 3,172,602 | 3,342,040 | 2,121,765 |
| Already compressed | 213,977 | 213,920 | 213,920 | 213,885 |

The official peer matrix uses default windows and `--long=27` at each
level, with `--ultra` for level 22. Each archived frame is checksummed,
tested and restored, and its source SHA-256 is compared. The peer's best
size is selected after the matrix, not inferred from the level number.

There is a meaningful size advantage on actual terrain and reconstructed
sea-temperature grids with no data loss. The household binary derivations
and project controls do not justify a general-purpose transform. Native
FLZIP effort five retains its existing multi-effort envelope; one fixed
Zstd level in this prototype is not equivalent to the product effort.
The separate native prototype below tests a cheaper entropy gate and
bounded candidate selection. Even an opt-in future writer needs native
hardware timing and a versioned reader before deployment.

### Native development probe

`flitzzip_numeric_research` is an optional, non-installed C++20 target. It
uses the product's existing identity-pinned Zstd runtime and CRC, without
new runtime dependencies or changes to the production block kinds, CLI,
archive readers or default compression. The positional probe writes no archives or source
changes. The probe reads an admitted regular file one block at a time and
serializes an actual ten-byte descriptor plus raw or checksummed frame in
memory. A separate record consumer restores it, checks every source byte
and compares independent whole-file CRCs. `modeled_file_bytes` additionally
charges a 22-byte header and UTF-8 filename; it is **not** an emitted archive
or new interoperable format.

The byte-plane mapping treats words as unsigned, uses exact reversible
subtraction/zigzag or XOR, and applies a portable 8x8 bit transpose for
bit planes. Native bit planes cover complete groups of eight words,
with least-significant-bit-first ordering and unchanged final partial
word groups; this is deliberately distinct from the Python scratch wire.
The sample gate measures conditional byte-lane information; it does not
claim to identify a floating-point type or guarantee a speedup. At least
0.12 bits/byte must occur in a majority of up to three probes. Choose the
smallest width that captures at least 90% of the strongest eligible
score, evaluate only that width's six sampled transforms and apply the
10%/majority selection and 3% full-payload fallback. This caps the cost at
21 sample frames and one full transform per block; an ordinary payload
below 256 bytes needs no candidate trial. The sampled lane never retains
a larger record. The oracle lane is size research only. No parallel workers or
GPU calls are used in the probe.

Enable only in a development configuration. An ordinary CPU package does
not enable or install it. For an existing native build directory:

```powershell
cmake -S . -B out/research-cpu -DFLITZZIP_ENABLE_HIP=OFF -DFLITZZIP_BUILD_GUI=OFF -DFLITZZIP_BUILD_CPU_RESEARCH=ON
cmake --build out/research-cpu --config Release --target flitzzip_numeric_research
ctest --test-dir out/research-cpu -C Release -R flitzzip_numeric_research_contracts --output-on-failure
```

Use the generated Release executable with the input file path, explicitly
admitted maximum MiB, power-of-two block KiB (64–8192), fixed Zstd level
(1–9 for `sampled`/`oracle`, 1–22 for the ordinary `plain` control) and
policy. Higher plain levels are deliberately expensive CPU research, not
product effort levels. For example:

```powershell
out\research-cpu\Release\flitzzip_numeric_research.exe input.bin 128 8192 1 sampled
```

The later `decimal` and `hybrid` policies are documented in the
[follow-up](decimal-candidate-research.md#native-development-implementation).
The output includes record count, actual serialized record bytes, modeled
file bytes, original/restored CRC, internal encode and restore-plus-CRC
times, observed encoder workspace bytes and exact trial counts. Input
reads, source CRC and exact byte comparison are outside the two timers.
Observed workspace is the encoder's post-record snapshot, not process peak
or reader memory. Use independent repeated runs and a RAM-only sustained
native study before making throughput or RAM claims.

### Native selector and control measurements

The initial all-width screen and the final single-width selector were
built from exact C++ source with the same Win64 LLVM Release toolchain,
pinned runtime and RAM-backed input paths under Wine. In 338 initial
probe runs and 468 three-lane rotating runs, all original/restored CRCs
match independently calculated source CRCs, and every byte is compared.
The final one-width selector retains identical selected mode, width,
decoded/stored extent and modeled complete bytes to the all-width
implementation across all 26 case/effort combinations, including losses.
The earlier bit-plane scratch writer uses a different bit ordering, so its
GLOBE late sizes are not claimed as the exact native representation.

Each row below is the median of five timed samples after a discarded
warmup in the final rotating series. The timers exclude input reads,
original CRC computation and exact byte comparison; restoration includes
original-output CRC. These are independent-block diagnostic intervals,
not native Windows application speed. Sample frame counts are per file;
ordinary and sampled sizes are reported above for the actual scratch
format, with the native differences disclosed below.

| Input | Level-one create plain / all-width / one-width (ms) | Level-five create plain / all-width / one-width (ms) | Sample frames all-width / one-width |
| --- | ---: | ---: | ---: |
| GLOBE middle | 16.21 / 29.79 / 27.68 | 37.61 / 85.91 / 75.41 | 114 / 42 |
| GLOBE late | 52.68 / 109.68 / 101.81 | 178.30 / 333.01 / 301.22 | 114 / 42 |
| Household first F64 | 42.82 / 62.75 / 51.65 | 136.65 / 196.95 / 143.61 | 171 / 63 |
| Household last F64 | 44.26 / 59.22 / 52.38 | 123.57 / 198.29 / 158.08 | 171 / 63 |
| Household first voltage | 4.82 / 8.95 / 6.63 | 18.53 / 30.62 / 19.59 | 57 / 21 |
| Household last voltage | 5.16 / 9.92 / 7.45 | 16.11 / 26.29 / 19.13 | 57 / 21 |
| ERSST 2001 | 1.79 / 9.53 / 5.71 | 7.95 / 33.56 / 19.76 | 57 / 21 |
| ERSST 2024 | 1.82 / 9.07 / 6.11 | 8.36 / 30.00 / 19.60 | 57 / 21 |
| Project TAR | 3.63 / 3.72 / 3.68 | 9.71 / 10.44 / 10.78 | 0 / 0 |
| Opaque control | 10.95 / 12.56 / 10.65 | 15.82 / 17.77 / 21.13 | 0 / 0 |
| IEEE edge/tail | 0.21 / 0.62 / 0.21 | 1.06 / 1.64 / 1.13 | 3 / 0 |
| Literal household text | 49.75 / 55.19 / 55.96 | 160.58 / 179.07 / 158.53 | 0 / 0 |
| Already compressed | 0.26 / 0.57 / 0.63 | 0.80 / 1.17 / 1.15 | 0 / 0 |

The final selector reduces trial cost without changing the selected
representation on this matrix. It is **not** free: ordinary controls
still pay histogram admission, and household binary input pays unsuccessful
sample trials. The adverse small already-compressed level-one median is
0.26 to 0.63 ms with disjoint ranges. The adverse opaque level-five medians
have overlapping ranges. Retain these controls; the selector must not
become a default merely because it improves a narrow input class. At the
same codec effort, terrain restore-plus-CRC is slower (level one middle
12.14 to 16.45 ms and late 21.71 to 39.31 ms, disjoint ranges).

### Against high-effort Zstd on grid data

A separate 48-run rotation compares the final native probe's level-one
sampled representation to ordinary levels 19 and 22 using the **same
pinned Zstd runtime, same 8 MiB independent records and same source bytes**.
There are three timed samples after one warmup. This tests the actual
compression work needed for a useful ratio, not a comparison of the
product effort number to an unrelated peer level. The independently built
official Zstd 1.6.0 peer uses one complete standalone frame; its best
complete bytes are shown separately. No comparative process-wall-time
claim is made against the independent CLI.

| Input | Sampled level-one modeled bytes | Best official Zstd frame bytes | Ordinary same-runtime level-22 modeled bytes | Create sampled 1 / plain 19 / plain 22 (ms) | Restore+CRC sampled 1 / plain 19 / plain 22 (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| GLOBE middle | 852,874 | 1,156,742 | 1,169,409 | 29.79 / 1,209.01 / 1,849.58 | 17.53 / 13.16 / 15.51 |
| GLOBE late | 4,469,878 | 5,756,300 | 5,845,328 | 102.26 / 8,448.46 / 9,072.51 | 39.94 / 35.62 / 32.44 |
| ERSST 2001 | 331,654 | 401,758 | 401,263 | 6.68 / 96.79 / 164.10 | 1.01 / 0.99 / 0.91 |
| ERSST 2024 | 335,788 | 407,133 | 406,860 | 6.47 / 111.93 / 142.92 | 0.93 / 0.99 / 0.99 |

The sampled level-one representation is 17–26% smaller than the best
independent peer on these four arrays. Levels 19/22 have disjoint, much
slower creation ranges in the same-runtime probe; level 22 takes roughly
22–89 times the sampled creation interval on this narrowly defined
workload. This does not establish that the shipped application is faster,
that the same advantage applies to general files, or that restoration is
always faster. The observed encoder-context snapshots on the large
arrays were 1,369,625 bytes for level one and 144,179,863 for level 22;
they exclude the source, transform, record, decoder and process overhead.
The held-out household and literal text results still favor ordinary
high-effort Zstd on size. No product wire or policy is promoted yet.

The final target's independent forward coordinate oracle and inverse tests
pass 5,546 checks, including each bit position, incomplete records and
exceptional IEEE bit patterns. The actual pinned-runtime self-test
passes 22 serialized frame/raw/bounded-fallback readbacks. The final
selector executable SHA-256 is
`8a6bb36ed2762a9cae4ce20d0233711636476d4fcedafc075a45db2224ee16bb`;
the runtime SHA-256 is
`e0daae6fe29bd52779c4c9195f3e1f6b31bd4c9afb4029b34698f71109f1087e`.
Linux host transform-only checks and cross Win64 Release checks are
not native MSVC package qualification. Raw rotations and original
scripts remain in the local evidence directory identified above.

Next, use the maintainer's native Release build, repeated RAM-only
geometry and full process-memory comparison; test a further independent
licensed numeric domain and unique/mixed controls. Only an explicit,
separate versioned CPU transform can advance after these gates. Existing
FLZIP versions, CPU fallback and GPU stage semantics remain untouched.

### Independent 7-Zip high-effort size control

An independently reviewed official [7-Zip 26.06](https://www.7-zip.org/7z.html)
Win64 Extra executable creates ordinary LZMA2 archives at `-mx=9`, one
thread, non-solid and a 32 MiB dictionary. Each of the eight real numeric
arrays also uses an explicitly schema-informed `Delta:2`, `Delta:4` or
`Delta:8` filter followed by `LZMA2:d32m` at the same effort. The prototype's
selector receives no schema/type hint. The first attempt to combine the
global dictionary switch with the explicit filter returned an invalid
parameter; the corrected chain sets its dictionary on LZMA2 only, and the
archive method listing confirms the requested filter. All 21 successful
complete archives pass `t` and independently extracted SHA-256 readback.
These are size-only diagnostics, not equal-work timing comparisons.

| Input | Ordinary 7z ultra | Explicit Delta + LZMA2 ultra | Best native sampled modeled bytes (levels 1/5) |
| --- | ---: | ---: | ---: |
| GLOBE middle | 974,561 | 865,465 | 852,874 |
| GLOBE late | 5,171,681 | 4,624,515 | 4,460,444 |
| Household first F64 | 1,687,602 | 2,790,845 | 3,119,887 |
| Household last F64 | 1,690,707 | 2,837,010 | 3,130,345 |
| Household first voltage F32 | 419,862 | 438,191 | 564,788 |
| Household last voltage F32 | 397,930 | 422,712 | 534,363 |
| ERSST 2001 F32 | 346,833 | 332,209 | 325,585 |
| ERSST 2024 F32 | 351,352 | 338,109 | 332,767 |
| Project TAR | 178,476 | — | 213,821 |
| Opaque control | 16,778,404 | — | 16,777,276 |
| IEEE edge/tail | 383 | — | 195 |
| Literal household text | 1,863,415 | — | 3,172,602 |
| Already compressed | 214,036 | — | 213,920 |

The selected numeric grid representations slightly improve on the tuned
7z peer (about 1–4% on these four inputs). The household, literal text and
project controls strongly favor ordinary 7z. This reinforces the narrow
structured-numeric opportunity and the need for an explicit policy, not a
universal ratio claim. The full peer commands/listings and exact byte
receipts are retained with the numeric evidence.

### Default build isolation

With the research option enabled, the generated install script has no
research target. Reconfigure the same exact CPU build with the option
OFF: the target no longer exists, the install script still excludes it,
and the ordinary CLI rebuild relinks without recompiling its source.
The prior CLI SHA-256 is
`036c667a5fc49bcd1d5df6866ba535ce3f327aa9ac5f618de28b2697245edc03`;
the relinked CLI is
`40fee0c17d69897c0f1dcf4d3a6c65b6d5d2d5d42c596c7ebc42905c1652fb72`.
An exact byte comparison of the equal-length executables finds only four
changed bytes, belonging to the two PE linker timestamps (COFF header
and debug directory); every other byte agrees. The optional research
build does not change the default product code or release contents.

### Cache-local large bit planes

The same complete-plane byte layout permits a cache-local implementation:
form 64 groups of eight words in a small stack tile and copy each plane
contiguously into its final position, or reverse those reads for restore.
The predictor's state continues across tiles. The initial unconditional
candidate adversely affected some small inputs (up to 29% slower in the
host transform-only diagnostic), so retain the original direct path below
4 MiB. This threshold is a research setting, not a product default.

In the Win64 LLVM Release dual-implementation diagnostic, 1,080 paired
checks over widths 2/4/8, all three bit modes and multiple extents produced
identical forward bytes and exact inverses. At 4 MiB, the median
new/old forward-time ratios across each width were 0.47/0.25/0.21;
inverse ratios were 0.38/0.39/0.42. At 8 MiB they were 0.46/0.29/0.24
and 0.38/0.40/0.41. All tested large transform-only ranges improved;
small blocks retained direct access, with minor timing variation. Eleven
additional self-test checks compare independent forward coordinates at
and around the dispatch boundary, including final partial tiles and words
(5,557 numeric, 68 decimal and 25 codec checks in total).

The separate 360-process hybrid probe comparison on all 15 pinned inputs
preserved *every* record descriptor, modeled archive size and original
CRC. Five timed pairs per case/level follow a warmup pair, with alternating
lane order. For the GLOBE late source, median internal restore including
CRC changed from 43.41 to 28.06 ms at level one (old range 39.51–46.57,
new 27.03–32.53) and from 51.13 to 35.79 ms at level five (old range
46.75–55.45, new 33.15–44.55). Creation ranges overlap. GLOBE middle and
all other full-probe results are mixed or overlapping; for example, the
opaque level-one restore and compressed level-one creation medians were
slightly worse, despite not using the tiled path. These are not general
application-speed claims. No default encoder, wire representation or
GPU code is changed. Before choosing a production implementation, repeat
both the small/large geometry sweep and mixed application comparison on
the native strong CPU.

Exact earlier hybrid executable SHA-256:
`3fa22cb019e412daaec1bf3a233cc719e0c35fd399d10e173ef41e569f10362f`.
Tiled executable SHA-256:
`0674321e904594ffeb5afd356173596a168bb36b60bd792afb3d979a4cba1d0e`.
Both use the same pinned Zstd 1.5.7 runtime under Wine. Complete paired
transform and probe recordings and scripts are retained with local CPU
research evidence; native MSVC and strong-machine timing remain distinct.

### Rejected second-axis prediction oracle

The [W3C PNG Third Edition filtering description](https://www.w3.org/TR/png-3/#9Filtering)
provides an established example of exploiting left/above/upper-left
neighbors in a reversible raster. An independent, research-only
dual-difference/XOR experiment applied an adjacent predictor followed
by a lagged predictor on the exact four earlier grid inputs, including
schema-informed row lags 10,800 (GLOBE) and 180 (ERSST) and lag one
as a control. Arithmetic is word-modular, and an inverse accumulates
first the lagged and then the adjacent residuals. Byte and bit planes
form independent checksummed frames. The scratch `FZSP` format charges
the lag, predictor, extents, all frames and its file wrapper. Three
hundred generated exact cases, 96 full candidate frame inversions and
eight serialized archive readbacks all agree with the original bytes.

| Input | Best existing native modeled bytes (1/5) | Best dual-axis scratch bytes (1/5) | Best OpenZL |
| --- | ---: | ---: | ---: |
| GLOBE middle | 852,874 | 863,270 | 807,420 |
| GLOBE late | 4,460,444 | 4,597,884 | 4,853,217 |
| ERSST 2001 | 325,585 | 326,768 | 297,467 |
| ERSST 2024 | 332,767 | 331,372 | 301,544 |

Despite providing the exact row geometry to the experimental oracle,
only the fourth input slightly improves on the previous representation
(0.42%), and OpenZL still wins there. Reject the extra predictor search;
no automatic geometry detector or product implementation follows. This
protects the broader speed/ratio tradeoff from a narrow marginal win.
The original spatial correlation idea remains testable in other domains,
but not at the cost of publishing a new wire for these results.

### Rejected adaptive residual bit-width packing

[Parquet's documented integer encodings](https://parquet.apache.org/docs/file-format/data-pages/encodings/)
provide an established example of delta packing using smaller bit widths
for groups. The independent `FZBP` feasibility oracle uses width-modular
adjacent delta/zigzag or XOR, groups of 64/128/256 complete words, and an
explicit bit-width byte per group. It tries both a stable width-bucket
ordering and global bit planes that omit groups not needing that plane.
Unused tails remain literal. The actual outer descriptor, headers,
bit-width bytes, checksummed frame and filename are counted. The oracle
is given the actual physical word width and may try all 12 plans, not
an implementable automatic default. All 216 generated roundtrips,
192 full frame trials and 12 complete scratch archives preserve the
original bytes.

| Input | Best existing native hybrid (1/5) | Best FZBP (1/5) |
| --- | ---: | ---: |
| GLOBE middle | 852,874 | 849,602 |
| GLOBE late | 4,460,444 | 4,388,348 |
| Household first voltage | 339,575 | 564,789 |
| Household last voltage | 317,966 | 534,364 |
| ERSST 2001 | 325,585 | 366,619 |
| ERSST 2024 | 332,767 | 371,200 |

The largest improvement is 1.6% on a terrain source where the earlier
candidate already beats OpenZL. The middle terrain gain is 0.38% and
OpenZL still wins; both voltage and both sea-temperature inputs are
worse. Do not add per-group bit-width metadata or extra default search
for these small, adverse-heavy results. No unconditional native variant
or production wire follows.

### Rejected exponent-conditioned grouping oracle

[Typed Data Transformation (2025 preprint)](https://arxiv.org/abs/2506.18062)
and [Adaptive Per-File Lossless Compression of Floating-Point Data (2024)](https://ieeexplore.ieee.org/document/10596378)
reinforce the value of comparing reversible typed transforms rather than
assuming a single fixed algorithm. Independently test exact IEEE word
partitioning: split sign/exponent (9 or 12 bits) from fraction (23 or 52
bits), without any floating arithmetic. Keep the original sign/exponent
sequence and optionally stable-group fractions by that sequence; compare
original-order planes, grouped raw planes, grouped modular delta/zigzag
and grouped XOR. For restore, use the recorded sign/exponent stream to
invert the original order. The scratch `FZEX` format charges both actual
checksummed frames, layout descriptors, wrapper, plane padding and tails.
All 96 generated checks, 96 actual candidate frame inversions and 16
complete archives recover exactly the original bytes on eight real
binary32/64 arrays. The oracle gets the actual physical word width.

| Input | Best native hybrid (1/5) | Best FZEX (1/5) | Best OpenZL |
| --- | ---: | ---: | ---: |
| Household first F64 | 1,231,389 | 3,119,887 | 1,866,875 |
| Household last F64 | 1,259,722 | 3,130,345 | 1,938,394 |
| Household first voltage | 339,575 | 564,788 | 329,628 |
| Household last voltage | 317,966 | 534,363 | 317,212 |
| ERSST 2001 | 325,585 | 309,764 | 297,467 |
| ERSST 2024 | 332,767 | 313,262 | 301,544 |
| Air-quality first F64 | 290,653 | 491,652 | 411,547 |
| Air-quality last F64 | 291,656 | 490,305 | 429,780 |

The two sea-temperature grids improve by 4.9–5.9% against the earlier
native candidate, but not against the stronger OpenZL peer. The six
other arrays favor the existing native candidates (especially the exact
decimal intermediate). The schema-informed stable sort and additional
frames are not justified by this narrow gain. Retain the measured
results and the strong-peer losses, not an unconditional extra transform.

## Rejected broad byte-matrix inverse shortcut

A portable byte-matrix transpose trial replaces the per-lane
word assembly in the numerical bit-plane inverse. The width-two
variant spreads four packed bytes into alternating 16-bit word
positions; widths four/eight exchange matching row/column index
bits in an eight-row unsigned-word matrix. The complete plane
coordinates, prediction state and tail bytes remain unchanged.
An initial encoder variant was slower on large wide words in
the same-process GCC diagnostic. A later candidate retains every
existing encoder and the one-byte internal path, changing only
the width-two/four/eight inverse assembly.

The Win64 LLVM Release research candidate digest is
`069561fb0dd3f69ef31f7e4ba3a8ad6bb85f2476d8f5c3e49a2fe9422706246d`.
It passes the native coordinate tests, 528 earlier-corpus, 60
JSON and 40 mixed actual files with identical prior archive
hashes and exact independent source restoration, and six
extent/name cases. Correctness is not the deciding issue.

The same 38-case, 456-file paired actual-operation comparison
retains all archive and restored-source digests. Five timed
pairs per case follow one discarded warmup. Across case
medians, verified creation changes by -1.3% internal/-1.6% wall,
verify by -0.2%/approximately 0%, and restore by +1.0%/+0.2%.
Binary-array internal verify is -4.1%, but restore is +2.6%;
palette-selected internal restore is -3.3% with overlapping
ranges. One household-voltage create wall range is disjoint
adverse (+6.3%); one bicycle-hour restore wall range is
disjoint favorable (-19.7%). No broad actual recovery win
emerges.

To distinguish underlying transform work, a separate Win64
LLVM executable
`99a27f13d299c92cdb8d47e280dc990b6b366e5cc8897e31d26475d912cd96f1`
links both exact source variants in separate namespaces. The
preloaded-buffer comparison checks every output byte, uses
all three bit-plane modes, four widths and 32 KiB, 1 MiB,
4 MiB and 8 MiB extents, with six timed repetitions after
one warmup. All 1,344 timed/warmup coordinates pass.

| Word width | Median inverse change | Important range observations |
| --- | ---: | --- |
| One (unchanged internal path) | -0.6% | All ranges overlap. |
| Two | -4.8% | Three disjoint favorable, no disjoint adverse. |
| Four | -2.9% | Three disjoint adverse, one favorable. |
| Eight | -27.4% | Large 4/8 MiB modes 25.7–30.2% lower with disjoint ranges; every 1 MiB mode is 8.0–13.4% slower with disjoint ranges. |

The Linux standalone diagnostic was more favorable for the
wide inverse, which does not override the actual Windows-target
results. Retain the previous portable inverse. A future
large-width-eight tiled specialization has a credible
transform-loop opportunity, but must first demonstrate a
useful actual-file gain across independent wide-array inputs,
without extending the adverse smaller or width-four paths.
The temporary source, exact coordinates and all timings
remain local evidence; no candidate source is adopted.

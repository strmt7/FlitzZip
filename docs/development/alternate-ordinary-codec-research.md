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
[All lane sizes and exact identities](../benchmarks/cpu-native-peer-dec05.json).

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

## Native context-model portfolio checkpoint

The complete Canterbury results justified a complementary probabilistic
model, not an indiscriminate replacement of the earlier LZMA2 or structured
winners. The existing pinned SDK 26.06 source archive includes
`C/Ppmd7Enc.c` (public-domain PPMdH with the 7z range coder), the existing
production PPMd decoder and the exact original `DOC/7zFormat.txt`.
The [official SDK source](https://www.7-zip.org/sdk.html) confirms that
the raw 7z PPMd stream uses a known decoded extent and no end marker.
The new native contract records only the order; memory follows the
enclosing decoded extent. It does not copy an external archive format
or ship a sample tool.

### Actual bounded raw-frame feasibility

The isolated original SDK executable
`0f3b3dac2f04c82b89b4a9690fa2e4cda05f69e6cf7d6aa5d243decef04a9e49`
evaluates **432 complete raw frames** on 36 distinct original-source
extents: the earlier 30-source native portfolio plus the six additional
complete Canterbury members. Orders 6/8/10/12 and model memory tiers
4/16/64 MiB form twelve explicit configurations. Every frame consumes
its exact range input, restores source bytes through the pinned decoder
and passes a separately assembled valid single-file 7z wrapper with
system libarchive 3.7.4. This independent library is a local diagnostic
only (BSD-2-Clause, original system package notices, binary SHA-256
`9b8d5d966c7544aeaef792c4a3568ee9ae58f807b9d71922754d024a59ff37b9`);
no new installed dependency. The isolated complete sizes add the exact
single-file native metadata and a two-byte order/memory property.
The best PPMd candidate wins on eleven of the prior thirty (11.63%
aggregate improvement with earlier winners retained) and eight of the
eleven Canterbury cases (15.52% aggregate). Some binary candidates
expand substantially relative to the prior winner.

The bounded product hypothesis therefore fixes one model tier from
decoded extent (4 MiB through 512 KiB, 16 MiB through 2 MiB, 64 MiB
through 8 MiB), only four model orders and a distributed eight-window
85% printable-byte screen. It skips unsupported short tails. The capped
isolated executable
`a521dabdaea85b4c4d00ca6f8859d2378ac68a4b9ba7685a48c53e213245b210`
evaluates all 36 original sources with their actual preceding payload
ceilings. Eighteen skip without a model allocation (including the
3,721-byte grammar member). The admitted inputs execute 72 trials;
21 stop before processing the complete source after exceeding the
incumbent size. All fourteen winning frames exactly match the
uncapped chosen-order raw frame hashes, with the memory tier implicit
and only a one-byte order property. Every winner independently restores
the original source. No timing claim compares the isolated Linux
diagnostic to the Windows application.

### Actual native product and complete peer sizes

The product uses the same pinned encoder and existing production model
decoder, a source-bounded model owner and strict incumbent-size
selection. The only new native method is kind 16, requiring version 14.
The ordinary, maximum-only and practical structured profiles neither
run this trial nor require the new wire version. The density extension retains earlier payloads if the new candidate loses.

The uncommitted integration candidate CLI
`f165af81af7d8b561a56be9d8a5323e70d86360cd7654565bb2879ec342be56b`
creates all 36 actual native archives with PPMd temporarily included
in the complete CPU portfolio. All fourteen new payload hashes
and complete sizes match the independently capped SDK prediction.
All 22 other complete archive hashes match the previous version.
Every archive passes product verification and exact full restoration
and the separate independent reader. The prior version-thirteen
reader verifies every unchanged archive and rejects each version-14
winner. The standard-library interop fixture independently checks the
pinned conditional-source payload and complete outer wire; actual
full/selected recovery is covered by the CPU tests.

| Source | Prior native portfolio bytes | Current native portfolio bytes |
| --- | ---: | ---: |
| Alice prose | 48,557 | 38,861 |
| As You Like It | 44,629 | 36,294 |
| Bible prose | 885,576 | 716,426 |
| Technical prose | 119,475 | 96,523 |
| Paradise Lost | 165,625 | 132,501 |
| SQLite shell C | 252,314 | 218,710 |
| SQLite amalgamation excerpt | 1,561,040 | 1,345,773 |
| SQLite header | 143,579 | 115,027 |
| World192 text | 484,912 | 379,171 |
| 2023a GeoJSON | 270,670 | 218,585 |
| 2024b GeoJSON | 247,406 | 199,923 |
| Canterbury HTML | 7,701 | 6,662 |
| Canterbury C | 3,060 | 2,664 |
| Canterbury manual | 1,820 | 1,585 |

The fourteen actual winners save **727,659 bytes**, with a median
19.15% reduction and a maximum 21.81%, while all 22 other files retain
the exact prior complete archives. The earlier thirty-source cohort
improves from 6,261,280 to 5,535,291 bytes (11.59%). The full fixed
Canterbury cohort improves from 492,098 to 416,321 bytes (15.40%).
On the same eleven original inputs, this is **19.36% smaller than the
source-matched best tested Zstd aggregate** (516,281 bytes), with ten
individual wins. It is also 0.66% smaller than the sum of the
source-matched best of all tested 7z and Zstd lanes (419,069 bytes),
with nine individual wins. Keep the small grammar loss and the
269-byte disadvantage against the best tested PPMd peer on technical
prose; do not claim universal superiority or transfer these results
to unrelated corpora. This is an explicit high-effort native
portfolio rather than an effort-matched comparison.

The standard and maximum-only/structured regression replays reproduce
all 174 earlier complete native archive hashes. The integration-candidate separate
research executable
`83376949de54dd7d3ab525761ee7b2e8fde13bb0a693c0ddeda6f7c0b0cb0d9c`
reproduces all 681 earlier FZC1 hashes. All four new PPMd, six LZMA2,
seven structured and five selected independent version-matrix cases
pass. Standard-library interop passes legacy through version fourteen;
the default-off build exposes no optional research target and produces
the identical integration-candidate executable.

Ordinary profile controls create, verify and restore 70 exact old/new
archives (seven inputs, five alternating pairs), all 42 per-case timing
ranges overlap. The median of per-case wall median changes for creation,
verify and restore is -1.78%, +1.36%, -1.58%; internal changes are
-5.28%, +0.02%, +2.08%. The opaque-control internal restore median
first appears adverse (+40.02%, wall +2.20%). A separate twelve-pair
opaque-only recheck again has all six ranges overlapping; its wall
changes are -4.07%, -0.84%, -5.49% and internal changes -6.21%,
-3.17%, +0.55%. Retain the original noisy observation and the
confirmation rather than claim a default speed improvement.

### Measured density/restore tradeoff and profile decision

The fixed matched high-effort series compares the previous native
portfolio executable to that uncommitted integration candidate,
three alternating pairs for each of eleven original inputs. All 66
actual archives have their expected exact old/new hashes, verify
and restore the complete source. The inputs include six PPMd winners,
two printable controls where the candidate loses, and three binary
controls. Whole-process medians in milliseconds:

| Source | Verified create prior / candidate | Verify prior / candidate | Restore prior / candidate |
| --- | ---: | ---: | ---: |
| Alice prose | 348.3 / 386.2 | 127.2 / 119.4 | 108.2 / 106.9 |
| Bible prose | 10,506.5 / 13,017.4 | 140.2 / 946.7 | 148.7 / 923.4 |
| SQLite C excerpt | 21,223.2 / 25,510.2 | 173.9 / 1,306.8 | 172.4 / 1,142.1 |
| World192 text | 4,820.0 / 5,939.0 | 131.4 / 399.9 | 133.2 / 366.3 |
| 2023a GeoJSON | 6,837.4 / 7,227.5 | 130.2 / 235.3 | 131.8 / 225.8 |
| Canterbury C | 136.5 / 126.3 | 96.6 / 95.3 | 102.5 / 104.7 |
| Air-quality CSV | 13,629.9 / 14,705.3 | 139.5 / 137.7 | 134.5 / 140.5 |
| Battery JSON | 976.6 / 969.4 | 119.8 / 118.9 | 126.7 / 123.6 |
| Chinook SQLite | 1,327.7 / 1,348.7 | 111.8 / 123.7 | 122.9 / 114.1 |
| Kennedy workbook | 2,495.9 / 2,599.9 | 101.0 / 115.5 | 107.4 / 119.7 |
| ERSST float32 | 918.4 / 862.1 | 109.5 / 106.2 | 123.9 / 118.5 |

For Bible, SQLite C and World192, both create and readback ranges
are disjoint and adverse. The latter two larger prose/source
controls recover in 2.75–6.62 times the prior wall median; Bible
is 6.21 times. Internal medians are substantially more adverse.
The GeoJSON verification/restore ranges are also disjoint and
adverse; the printable CSV has a disjoint verified-creation
slowdown despite unchanged size. Retain the adverse small-input
internal and workbook verification controls too.

**Decision:** the size savings justify an explicit
`--cpu-density` profile, not a change to the existing
`--cpu-portfolio` behavior. Ordinary, practical and previous
maximum/portfolio choices stay available with their earlier
wire and readback tradeoff. A user selects PPMd only when density
matters more than fast restoration. Do not mistake these
development-host times for physical Windows qualification.
The final profile routing and exact archive replay below confirm
this separation.

### Final separate-profile qualification

The final executable
`db69418a2f7524dcaaf73061264ee6ac54fc84df0cb0294183074597a94e7f46`
creates both profiles for every one of the 36 exact sources.
The preceding `--cpu-portfolio` recreates all 36 original
complete archive hashes (including the fourteen prospective
PPMd winners), while `--cpu-density` recreates all 36 integration-
candidate archive hashes. Thus the 14 measured size gains are
available without changing the previously selected profile.
Every density file verifies, restores through the product and
the independent reader, and passes the earlier-reader version
or unchanged-wire contract. The real CLI interop fixture also
checks default density level nine, unchanged earlier portfolio
wire, and incompatible CPU-profile/backend/format requests.

The final admission shares only the maximum of the two
sequential transient SDK owners. Their retained incumbent
is one of the already admitted payload buffers, and each
model is destroyed before the next starts. For the three
PPMd model tiers the original LZMA2 encode bound dominates
(24 times the covering dictionary plus fixed and trial
allowance). Exact tier boundaries retain the prior encode
worker admission. Decode retains the structured allowance
and the larger transient SDK model rather than summing
mutually exclusive allocations.

The four PPMd, six original LZMA2, seven structured and
five version-matrix cases pass on the final binary. All 174
previous ordinary/structured complete archive hashes match.
The final research executable
`c216b2e0f355166951db84b57c17ab745035acce43f68be6884e70bf5220f538`
reproduces all 681 earlier FZC1 hashes. The default-off build
excludes the optional research target and matches the final
CLI bytes. No GPU or physical Windows qualification is claimed.

The final ordinary profile separately creates, verifies and
restores seventy exact old/new archives. Forty-one of 42
per-case timing ranges overlap; the World192 internal create
median is +6.08% with separated ranges (wall +8.19%, overlapping).
The final median of per-case wall changes is -0.02%, +2.45%,
+0.77% for creation, verify and restore; internal changes
are +4.33%, +2.08%, -0.03%. The targeted twelve-pair
World192 recheck has all six ranges overlapping, with wall
changes +6.44%, -0.22%, +1.39% and internal +3.11%, -0.49%,
-0.27%. Preserve both the original and remaining overlapping
adverse observations; no general default speed gain is claimed.

A separate final four-source, three-repetition routing study
rotates the prior CPU portfolio, final CPU portfolio and final
density profile. All 36 actual archives have their expected
hashes, verify and restore exactly. Whole-process medians
in milliseconds (prior portfolio / final portfolio / density):

| Source | Verified create | Verify | Restore |
| --- | ---: | ---: | ---: |
| Alice prose | 323.0 / 352.1 / 465.0 | 105.2 / 111.8 / 121.1 | 120.2 / 107.2 / 120.3 |
| World192 text | 5,194.3 / 5,517.0 / 6,521.9 | 126.4 / 122.2 / 420.8 | 133.9 / 134.6 / 396.7 |
| Battery JSON | 1,003.8 / 1,032.4 / 999.3 | 116.5 / 130.0 / 131.0 | 126.3 / 125.3 / 126.2 |
| Chinook SQLite | 1,287.0 / 1,366.3 / 1,418.4 | 116.3 / 135.8 / 125.2 | 118.1 / 121.4 / 117.9 |

Among the four unchanged-profile controls, four of 24 timing
ranges are separated adversely and one favorably. The final
World192 density readback remains much slower than its final
portfolio readback, confirming the need for explicitly separate
choices. Exact wire preservation alone is not a guarantee of
identical host timing.

A further forty-run recheck of those four unchanged-profile
cases uses five genuinely alternating old/new pairs per source.
All archive hashes and restored source bytes remain exact,
and all 24 observed timing ranges overlap. Median of per-case
wall changes is -3.25%, +0.15%, +7.44%; internal changes are
-2.87%, +2.23%, -0.20% for verified creation, verify and restore.
Retain the adverse Battery restore (+11.22% wall, +16.42%
internal) and Chinook restore (+18.30% wall, +2.46% internal)
medians with overlapping ranges. An intermediate fixed-order
diagnostic (not a properly alternating comparison) is retained
in local evidence rather than used to support this conclusion.
The observed earlier separated ranges do not persist in the
alternating recheck; do not claim universal performance parity.

[Compact exact size and timing receipts](../benchmarks/cpu-native-density-dec05.json).

[Wire, memory and independent readback contract](../native-ppmd-block.md).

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

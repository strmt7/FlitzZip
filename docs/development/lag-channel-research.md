# Independent CPU lag and channel-plane research

## Motivation and explicit limits

The [November 16, 2026 GPX preprint revision](https://arxiv.org/abs/2610.02236v5)
reports that interleaved 16-bit waveforms can defeat ordinary unit-lag
differencing and byte shuffling. Its GPU-specific conditional byte-bank
coder and CUDA lag screen are not adopted or qualified here. This is
a separate reversible CPU hypothesis using the already supported
compression framing and exact native selection. The existing decimal
transform already supports up to 16 interleaved columns, but the general
numeric byte- and bit-plane predictors use unit lag.

The [2026 AIT Data Compression Challenge](https://arxiv.org/abs/2606.17712)
and [published leaderboard](https://aitdcc.github.io/) reinforce the need
for bounded memory, hidden or independent test data and a Pareto view
of size and both encode/decode cost. No upstream model, algorithm code,
GPU path or leaderboard result is copied into FlitzZip.

## Fixed natural-byte cohort

The [BIDMC PPG and Respiration Dataset 1.0.0](https://doi.org/10.13026/C2208R)
(Pimentel, Johnson, Charlton and Clifton, 2018) provides 53 original
public waveform files with publisher SHA-256 receipts. The
[dataset and original research citation](https://physionet.org/content/bidmc/1.0.0/),
[ODC-BY 1.0 license](https://physionet.org/content/bidmc/view-license/1.0.0/)
and [PhysioNet repository citation](https://doi.org/10.1038/s44360-026-00096-z)
were read directly. See the
[restricted local benchmark scope](../benchmark-permissions.md#corpora-and-published-material).
Acquire only the public waveform `.dat` files and the checksum manifest;
no clinical or subject metadata. All source and intermediate payloads
remain in bounded RAM as inert bytes. Do not interpret signals,
reidentify participants or publish payloads.

Use all 53 files, preserving original bytes and names; fix files
01–08 as an exploratory set and 09–53 as the remaining evaluation set.
Record both sets and every adverse result, with no claim that a public
corpus is a truly hidden test. Compare against the earlier independent
numeric, general and opaque controls to avoid a waveform-only claim.
All 53 original files are now acquired in RAM and independently
authenticated against the official checksum manifest (SHA-256
`e28756681318a18d9c682a68cdff65efcaccb3ece40cfccd380540b77a3fdd6d`).
The original total is 34,200,570 bytes; actual member extents are
600,010, 720,012 or 840,014 bytes. The public file-list display is rounded;
the exact publisher digest and actual extent, not a rounded length,
determine each admitted file. No other dataset constituent is acquired.

## Candidate contract and staged acceptance

1. Layout whole little-endian words of width two, four or eight into
   complete rows of a lag of 1–32 words. Keep a partial row and trailing
   bytes exactly unchanged. Predict each channel independently using
   modular unsigned subtraction plus zigzag, or bitwise XOR. Interleave
   no external type metadata: transpose the residual words to channel
   order and then to byte planes. The inverse reconstructs every word
   exactly without floating-point interpretation. Test all widths,
   modes, lag boundaries and partial rows before any compression trial.
2. Evaluate actual checksummed Zstd frames at the same effort and
   compare against existing unit-lag and native structured candidates.
   Include the candidate's complete explicit lag and subtype overhead.
   Use the exploratory set to compare a broad lag/mode sweep with
   a cheap, distributed residual-width screen. An initial screen
   uses five deterministic 512-word windows, requires a mean gain of
   at least 0.5 residual bits over unit lag and improvement greater
   than 0.25 bits in a majority of windows. Favor the shortest lag
   within 95% of the strongest measured screen gain. Freeze the
   screen before the remaining 45-file evaluation and keep all results.
3. Check exact independent inverse and full compressed-frame restoration
   for every admitted trial. On the fixed remaining sources, compare
   the complete selected native previous winner including metadata,
   not only sample entropy or transformed payload. Compare one-worker
   verified creation, checksum-only verification and full recovery on
   the ordinary controls as well as the new waveform cases.
4. Only advance if broad exact payload improvement survives the
   independent controls, bounded admission and practical time cost.
   Preserve earlier winners on ties; do not alter default mode, require
   a trained model or expand a previous payload. A new subtype needs
   explicit version-aware native readback, independent decoder,
   source-sized memory admission and exact previous-wire replay.
   Physical Windows CPU/GPU qualification remains deferred.

This study is intentionally separate from physiology or GPU research;
it evaluates lossless compression of original bytes only.

## Isolated exact candidate and frozen gate

The independent NumPy/python-zstandard 0.25.0 diagnostic
(Zstandard 1.5.7) restores 1,536 full actual checksummed frames
on the first eight files: widths 2/4/8, modular delta/XOR, lags
1–32, effort five. Every best frame is width two with modular
delta, and the fixed residual screen selects the exact best lag
(5, 6 or 7) in all eight. Freeze that one width/mode and the
original five-window screen before evaluating the remaining 45.
The separate 252 reversible boundary cases preserve every partial
row and tail. These are candidate frame sizes, not published
native archives.

The subsequent current native and official Zstd 1.6.0 baseline
creates, verifies and restores 318 actual archives (53 original
files, native practical level five and portfolio level nine,
Zstd levels 1/5/19/22). All native archives pass the separate
reader. On the remaining 45 original files the frozen single
candidate plus its three-byte native prefix and original metadata
beats the actual native practical baseline on all 45
(median 37.70%, aggregate 38.25% smaller), the prior level-nine
portfolio on 43 (including the two adverse remaining outcomes),
and the strongest source-matched tested Zstd on all 45
(9.07–42.37% smaller, 28.50% median, 28.57% aggregate).
This is a modeled complete native candidate, not a claim that
the product writer already selected it.

The complete earlier 49-source heterogeneous control (62 actual
native blocks, practical level five) exposes a real cost risk:
the raw width screen admits 30 blocks and only one full candidate
beats its actual incumbent. The new policy therefore first
retains specialized structured winners, then evaluates bounded
actual candidate sample frames against the incumbent ratio.
Calibrate this additional gate on the first eight and the prior
controls only, before inspecting sample outcomes on the remaining
45 files. An initial stricter aggregate threshold misses the
heterogeneous Kennedy workbook despite two promising windows.
The final rule uses three aligned samples, majority at 95% and
aggregate at 115% of the actual incumbent ratio, plus an exact
minimum 3% full payload gain. All eight exploratory files still
win. Of the previous 30 screen-admitted control blocks, only
two reach a full trial; the Kennedy workbook retains its 39.26%
candidate payload gain and the other small XLS candidate loses.
No existing control payload expands.

Freeze this additional gate and evaluate the remaining 45:
44 are admitted and retain meaningful modeled native gains.
One file (bidmc38.dat) is skipped; do not tune again to
recover it. The source-matched modeled aggregate is still
28.01% smaller than the strongest Zstd tested across those
45 files, with 44 individual wins. This does not establish
universal general-data or audio compression superiority.

The separately compiled portable C++ transform and screen
(`ba74645bf8d8b4f913684cdab0fad2583b58eedd11103fabb2a25699314cb071`)
match the independent implementation in all 217 boundary
cases and all 115 actual block screen decisions. All 83
screen-admitted actual transforms and inverses are byte-exact.
The waveform diagnostic median of per-case screen, forward and
inverse medians is respectively 0.090, 0.207 and 0.242 ms
with preloaded data. This is a local CPU transform diagnostic,
not a complete application, physical Windows or GPU result.

The native implementation uses subtype 12 of kind 14 and
requires version 15 only when that subtype wins. It leaves the
prior FZC1 policies unchanged and shares the existing exclusive
structured scratch and Zstandard frame owner. Product archive sizes, old reader version behavior and
all previous wire/performance controls are the next checkpoint.

## Actual native compact subtype checkpoint

The Windows x64 development executable
`4ed12faa493c6bca1f577679a72d98eda7be8c80e81d037ff7519bb887d0055e`
creates all 53 complete native practical level-five archives with
one CPU worker and verified creation. Every complete source
restores through the product and independent standard-library
channel/byte-plane inverse. All 52 selected subtype-12 payloads,
their complete archive sizes and the one skipped archive match
the frozen independent model exactly. The previous version-14
reader refuses each newer required version and verifies the
unchanged archive.

| Cohort | Prior native practical bytes | Current actual native bytes | Best tested standalone Zstd bytes | Individual Zstd wins |
| --- | ---: | ---: | ---: | ---: |
| First eight exploratory | 3,934,968 | 2,333,737 | 3,284,841 | 8 / 8 |
| Remaining 45 evaluation | 20,920,048 | 13,021,539 | 18,086,775 | 44 / 45 |

The remaining 45 complete actual archives are 28.01% smaller
than the strongest source-matched tested Zstd aggregate, with
a 28.50% median reduction. The unchanged skipped case is
retained. This is a real native profile result on original
waveform file bytes, not a simulated compressed entropy score
or a claim about medical records generally.

The complete 49-source earlier actual practical-level-five
control is also recreated. Only Kennedy XLS selects the new
subtype, shrinking from 111,021 to 67,474 complete bytes
(39.22%); all other 48 archive hashes remain exact. Every
control independently restores the source. The new reader
keeps prior shape, CRC and selected-member recovery, and
the FZC1 research policy does not emit the new native subtype.

## Prior archive and default-path replay

The 87 preceding ordinary/structured configuration pairs are
recreated: all 87 ordinary hashes and 86 of the 87 structured
hashes remain exact. The sole structured change is the smaller
Kennedy workbook. All 36 preceding portfolio and density
configuration pairs (72 complete archives) retain their exact
prior bytes and independent readback. All 681 previously
materialized FZC1 research archive hashes also remain exact.

A separate five-pair alternating standard-profile check covers
seven real or deterministic controls (70 complete verified
creates, verifies and full restores). All previous complete
hashes and decoded bytes remain exact. Across 21 wall-clock and
21 internal operation comparisons, every observed old/new
range overlaps. The respective median of case/operation
median changes is −0.51% and −1.54%; this is a useful
regression control, not a universal speed claim. The rebuilt
product with optional research disabled and enabled is
byte-identical. The tested and comments-only rebuilt product
and research executables differ exclusively in the PE COFF and
debug-directory linker timestamps.

## Matched practical peer comparison

The [complete development receipt](../benchmarks/cpu-native-lag16-dec05.json)
retains every source/archive identity and all 168 timing observations:
seven fixed waveform files (including the skipped level-five
case) and the Kennedy workbook, three rotated repetitions of
seven actual application lanes. All use one configured worker
on the local Windows x64/Wine development runner, with native
verified creation versus standalone Zstd 1.6.0 create plus
test. Each native archive independently restores, and every
peer and native full restore matches the source.

| Source | Native level 1 bytes | Native level 5 bytes | Best tested Zstd bytes | Native 1 verified create (s) | Best Zstd verified create (s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| bidmc01.dat | 289,558 | 264,711 | 349,080 | 0.134 | 0.207 |
| bidmc09.dat | 314,433 | 277,819 | 389,703 | 0.179 | 0.254 |
| bidmc10.dat | 303,756 | 291,597 | 479,536 | 0.123 | 0.157 |
| bidmc17.dat | 272,988 | 252,175 | 316,013 | 0.116 | 0.157 |
| bidmc27.dat | 246,227 | 237,091 | 406,695 | 0.137 | 0.156 |
| bidmc38.dat | 311,274 | 388,195 | 327,907 | 0.131 | 0.153 |
| bidmc53.dat | 365,610 | 334,702 | 464,518 | 0.128 | 0.135 |
| kennedy.xls | 74,723 | 67,474 | 64,818 | 0.130 | 0.789 |

The stronger source-specific Zstd size is selected across
levels 1, 5, 19 and 22, not across different source files.
All seven measured waveform level-one archives are 5.07–39.46%
smaller and have 5.03–35.26% shorter median verified-create
wall time; five have disjoint favorable measured create
ranges. These gains do not extend to every lane: lower-effort
Zstd creates much faster and every native full restore wall
median is slower. Level five loses on the unchanged bidmc38
case, and the workbook remains larger than Zstd level 22
at either practical level despite substantially shorter
creation. The independent sample admission can be
nonmonotonic across configured levels; retain both outcomes
rather than tuning the rule to the skipped evaluation case.
The results include process startup and are not physical
Windows throughput qualification.

The 120 alternating practical-profile control runs cover
12 source/effort configurations with five pairs each. Eleven
retain their exact previous bytes; Kennedy level nine also
improves using the new subtype. All 24 wall/internal timing
range comparisons overlap. The median changes are −0.82%
and −0.66%, respectively; the individual medians include
a 6.55% wall and 14.59% internal adverse observation.
This does not establish a regression-free timing result on
every future input, but the bounded selection controls
ordinary measured overhead without sacrificing old payloads.

### Complete multi-file workflow

A subsequent actual one-worker comparison creates one complete
archive of all 53 original waveform files (34,200,570 source
bytes) rather than adding isolated per-file observations.
Every full restore has the exact source tree; selected recovery
of the winning bidmc27 and skipped level-five bidmc38 members
also returns the exact file. Three rotated repetitions per
lane retain identical archives and identical source-file bytes.
For standalone Zstd, the measured workflow includes deterministic
USTAR packing, Zstd creation and test; full or selected restore
includes decoding the TAR and extracting the requested files.
The eligible 7-Zip 26.06 comparator uses one worker and solid
ultra 7z. Native creation includes its normal verified write.

| Complete lane | Archive bytes | Verified create (s) | Full restore (s) | Selected 27 (s) | Selected 38 (s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Prior native level 5 | 24,853,719 | 2.205 | 0.346 | 0.119 | 0.111 |
| Current native level 1 | 16,895,632 | 0.819 | 0.354 | 0.117 | 0.120 |
| Current native level 5 | 15,353,979 | 2.567 | 0.368 | 0.153 | 0.112 |
| TAR + Zstd level 1 | 31,451,678 | 0.206 | 0.086 | 0.067 | 0.070 |
| TAR + Zstd level 5 | 24,998,635 | 0.509 | 0.096 | 0.076 | 0.073 |
| TAR + Zstd level 19 | 21,343,522 | 14.732 | 0.131 | 0.101 | 0.098 |
| TAR + Zstd level 22 | 21,323,684 | 14.624 | 0.146 | 0.136 | 0.132 |
| Solid 7z ultra | 18,644,814 | 17.898 | 0.764 | 0.408 | 0.749 |

Median elapsed time includes startup and the respective workflows.
Level five is 28.00% smaller than the smallest tested TAR +
Zstd archive and 17.65% smaller than solid 7z. Level one
is 20.77% smaller than that Zstd archive and 9.38% smaller
than solid 7z. Its median verified creation is 94.40%
shorter than the smallest Zstd lane, with disjoint observed
ranges. Both current native lanes create faster than the
strongest size lanes; the low-effort Zstd rows remain
substantially faster, and Zstd full restore remains faster.
Native selected retrieval avoids decoding other member
payloads, but process startup means it is not universally
faster than a small TAR decode. Native both full and selected
recoveries are markedly faster than solid 7z in this workload.
The compact receipt includes every raw measurement, archive
identity and the TAR identity. This fixed public-data result
does not generalize to arbitrary audio, enterprise backups,
or physical storage/GPU throughput.

The hosted CPU package validation for the integrated lag checkpoint
([run 47584435460](https://github.com/strmt7/FlitzZip/actions/runs/47584435460)),
component contracts and lint completed successfully. This
includes native MSVC CPU research and the CPU package restore
workflow, not physical device throughput or GPU qualification.

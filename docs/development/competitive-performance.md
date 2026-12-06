# CPU recovery and compression comparisons

The current target is shorter time to recover a requested file, followed
by faster verified backup and restore, and smaller archives at comparable
creation time. Record complete archive bytes alongside time and recovered
bytes. Keep CPU release qualification and benchmark evidence tied to their
respective executables. [Comparative methodology](../comparative-benchmark-methodology.md)

## Current CPU competitive position

Separate explicit native profiles preserve the ordinary defaults:

- The structured profile has substantive advantages on original numeric,
  table and JSON inputs without requiring source-specific type hints.
  On the fixed 53-member public waveform folder the native level-five
  archive is 28.0% smaller than the strongest tested TAR+Zstd and
  17.7% smaller than solid 7z. Native level one also substantially
  improves verified-create time against the strongest size Zstd lane;
  low-effort Zstd creation and full restores remain faster.
  [Exact lag/channel evidence](lag-channel-research.md)
- The density profile improves general text: the complete Canterbury
  aggregate is 19.36% smaller than strongest tested Zstd. The context
  model incurs substantially more creation and restore work.
  [Native ordinary-codec evidence](alternate-ordinary-codec-research.md)
- The packed-density profile further reduces complete related small-file
  source-tree archives by 29.07–55.17% versus independent native density
  and 2.46–10.49% versus strongest tested TAR+Zstd on four real trees.
  The complete 847-member authored tree is 1,713,358 bytes, with a
  241,797-byte logical p95 selected extent including its index/footer.
  Actual local creation and restore remain slower than the solid peers;
  retain the generated JSON, opaque and narrow Libarchive 7z losses.
  [Complete packed-member evidence](grouped-member-research.md)
- The separate compact-index option reduces metadata without changing
  any stored payload bytes. With packed density it beats the strongest
  measured complete Zstd (including long-window) and solid 7z sizes
  on all nine frozen actual folder cohorts. The real source-tree
  advantages versus Zstd are 4.09–14.16%; generated JSON saves
  11.66% and the tiny opaque tree 3.14%. The larger opaque 7z
  advantage is only 229 bytes; retain that narrow result.
  [Exact compact-index evidence](compact-index-research.md)

These are actual complete archives and exact original readback, not a
universal speed or ratio claim. The results are development-host evidence;
physical Windows CPU and GPU qualification remain separate gates.

## Next codec architecture candidates

The December 5 independent partial-reference comparison nearly halves
native streaming size for aligned changes, but tuned Zstd ties it and
wins on shifted real data and source history. Do not change the existing
wire for that result. Reversible numeric delta/byte and bit planes show
substantial size gains on actual terrain and sea-temperature grids,
including against high-effort Zstd. The follow-up bit-verified decimal
mapping and inferred channel lags address the old household-array losses
and independently measured air-quality arrays, while ordinary/unique
controls remain on their baseline. These bounded, non-installed native
probes are not shipping compression or native-machine throughput claims.
[Grid research](cpu-candidate-research.md) · [Decimal research and promotion gate](decimal-candidate-research.md)

The next literal-column experiment operates on the original text, not
converted arrays. Its actual complete scratch archives save 29–42% against
best tested Zstd and 4–23% against strict typed OpenZL on five real inputs.
The stronger OpenZL peer also defeats several earlier numeric candidates;
retain those controls. [Literal and structure-aware peer evidence](literal-column-research.md)

The subsequent frequent-word palette and dense-residual candidate closes
three of the stronger structured-peer grid losses while its explicit
combined policy retains earlier numeric and decimal winners. It remains
non-installed research. [Palette evidence](palette-candidate-research.md) The actual
non-installed FZC1 writer/recovery comparison closes the earlier modeled
size gap: exact complete files and paired verified creation outperform
high-effort Zstd on six real structured inputs, while ordinary level one
and restore remain faster in Zstd. The compact row reader narrows the
literal restore gap without changing any encoded bytes or the default
product. [Actual research workflows](scratch-archive-research.md)
The subsequent `portfolio` research policy combines the numeric/palette
and literal lanes block by block, without user-supplied type hints and
without changing previous archive bytes.
[Exact portfolio](portfolio-candidate-research.md)
The separate digit-marker skeleton retains exact original bytes of
irregular and single-line JSON. The initial native actual evidence
beats tuned Zstd on two earthquake and two ocean observation inputs,
including 47–50% smaller complete archives on the latter.
[JSON research](marker-candidate-research.md)

The independent [general-text representation trials](text-candidate-research.md)
reject broad lexical, byte-context and line-dictionary adoption on real
prose/source controls. A narrow binary context win does not persist on the
independent workbook/database holdouts; all 21 native broader-corpus
comparisons still favor the stronger Zstd size lane.

## Native CPU maximum

The explicit native `--force-cpu --cpu-maximum` creation profile
now supplies an actual, no-wire-change high ordinary baseline.
Across 49 independently restored files, 45 are smaller than
standard level nine and four tie; 10.1% fewer total archive bytes
and up to 39.2% individual savings. All 75 standard-policy
old/new complete archives remain byte-identical. The higher
creation work is deliberate: no default speed improvement or
equal-cost peer advantage follows. On the 21 general inputs,
the new complete native sizes approximately match strongest
tested standalone Zstd, while actual 7z ultra remains smaller.
The non-installed structured portfolio still saves over 5% on
22 of the same files, with median 36.9% among those.
[Full actual CPU maximum evidence and limitations](cpu-maximum-profile.md)

## Exact FLZIP recovery

`extract --member` uses the indexed member payload extent and CRC. An
ordinary member has an independent payload; a packed version-16 member
shares one bounded group of at most 1 MiB and verifies its complete group
CRC before slicing and verifying the original member. A successful
restore admits the entire index and verifies the requested file even
when it appears last. Solid 7z may have to decode earlier data in the same
compression block. ZIP and non-solid 7z also support independent recovery.
[FlitzZip CLI](../cli.md#restore-one-file-from-a-native-archive) · [7z format](https://www.7-zip.org/7z.html)

### First comparison

The Win64 LLVM Debug CLI at `ce7cd80` and the unmodified Windows x64 7-Zip
26.06 Extra executable ran under the same Wine prefix on RAM-backed paths.
The fixture contained 48 files and 56,427,966 bytes. Forty-four files contained
10,000 generated structured log records each. Four files contained 1 MiB
of seeded random bytes. The rotation used three targets, seven timed samples
after a discarded warmup, a fresh destination every time and SHA-256
comparison after timing. The load average during the rotation ranged from
0.87 to 1.00. FlitzZip used forced CPU, default compression level and
`--verify-after-write`. 7-Zip used level 5 and one coding thread for each
archive, with `-ms=on` and `-ms=off` for the two 7z archives, and passed
`7za t` for each output. Extraction used literal filenames and direct
publication. The FLZIP full restore also matched the complete manifest.
[Source](https://github.com/strmt7/FlitzZip/commit/ce7cd807eeb1125479333ea41a33185185c75ca9) · [7-Zip release](https://github.com/ip7z/7zip/releases/tag/26.06)

| Archive and restore mode | Complete archive bytes | First file median | Middle file median | Last file median |
| --- | ---: | ---: | ---: | ---: |
| FLZIP, one file | 13,446,291 | 0.265 s | 0.267 s | 0.265 s |
| FLZIP, entire archive | 13,446,291 | 3.272 s | 3.222 s | 3.172 s |
| 7z solid, one file | 11,760,215 | 0.114 s | 0.315 s | 0.465 s |
| 7z non-solid, one file | 11,507,739 | 0.114 s | 0.114 s | 0.114 s |
| ZIP, one file | 12,231,827 | 0.114 s | 0.114 s | 0.114 s |

| Restore mode | First file archive reads | Middle file archive reads | Last file archive reads |
| --- | ---: | ---: | ---: |
| FLZIP, one file | 4,201,174 B | 4,201,174 B | 219,985 B |
| FLZIP, entire archive | 172,906,095 B | 172,906,095 B | 172,906,095 B |
| 7z solid, one file | 1,050,362 B | 6,293,242 B | 11,761,239 B |
| 7z non-solid, one file | 167,831 B | 168,974 B | 168,824 B |
| ZIP, one file | 319,518 B | 319,542 B | 319,408 B |

The broadest immediate benefit is recovery from an existing FLZIP archive
in about a twelfth of the full restore time on this fixture. On the last
file, FLZIP read 98% fewer archive bytes than solid 7z and took 43% less wall
time. Both independently compressed peer formats won the timing across
all three positions and every peer archive was smaller. The read totals were
recorded in separate traces, include repeated buffered reads, and count
successful process reads attributed to the archive path. The full FLZIP
restore's repeated reads and the gap between its first and last selected
read totals exposed over-read from its 4 MiB stream buffer. The original
process timer used a polling wait, making fine differences near the shortest
samples inconclusive. Use a blocking process wait with an external timeout
for subsequent comparisons. Treat these numbers as diagnostic until a
Windows Release build is measured on representative hardware.

The tested CLI digest was
`af9419efb63306aff9dc3cef8fb2d7e959bab3536fedfdd289b770dc8f1e3929`.
The source manifest digest was
`a4c0158131c7f8b3440880a01e6f5f70de89b52a8fe91b7e0a7dbf9a189516a8`.
The manifest is a sorted, compact JSON map from archive path to file SHA-256.

On the held-out FLZIP source and documentation tree, 568 files occupied
11,045,585 bytes before compression. One selected file took 0.315–0.365 s
versus 30.751–31.127 s for the complete FLZIP restore in the same Debug setup.
7-Zip's solid archive was smaller and recovered all three targets faster.
For the latest target, FLZIP read 224,140 archive bytes versus 1,569,884
from solid 7z. This control separates smaller reads from faster application
recovery. The source was the `src`, `docs` and `tests/cpp` trees at
`c1bef06`, excluding the locally edited RANS test.

### Optimized native member recovery

The Win64 LLVM Release CLI at `3d3370c` repeated both workloads with
7-Zip 26.06. Both applications used one coding worker, seven alternating
samples, an external timeout and an independent file hash after each
restore. On the 48-file log fixture, selective FLZIP took 0.116, 0.112
and 0.109 s for the first, middle and last files. Solid 7z took 0.098,
0.283 and 0.472 s. FLZIP took 77% less time for the last file and read
219,862 archive bytes versus 11,761,236. The ZIP and non-solid 7z
medians ranged from 0.095 to 0.100 s. Complete FLZIP and solid 7z
sizes were 13,446,291 and 11,760,212 bytes.

On the 568-file held-out source tree, FLZIP's last-file recovery took
0.105 s, solid 7z took 0.150 s, and ZIP took 0.087 s. FLZIP read 74,168
bytes from its archive and restored the exact file. The full FLZIP
restore took 1.226 s and matched the complete manifest.

## Same-archive ZIP and ZIP64 comparison

Exact member recovery now uses the ZIP adapter's original decode, CRC,
timestamp and publication code. The comparison used identical Python-written
Deflate archives for both executables. Each timed request restored only the
named file into a fresh root. An independent SHA-256 comparison confirmed
the requested bytes. The Win64 Debug FlitzZip and Windows x64 7-Zip 26.06
ran under Wine on RAM-backed paths with seven alternating samples after
warmup.

| ZIP input | Archive bytes | FlitzZip time | 7-Zip time | FlitzZip read bytes | 7-Zip read bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 512 generated records | 342,069 | 0.130 s | 0.088 s | 345,779 | 428,748 |
| 300 files from the FlitzZip source tree | 837,401 | 0.111 s | 0.086 s | 79,673 | 164,304 |
| 65,537 ZIP64 members | 10,289,086 | 0.589 s | 0.155 s | 4,702,628 | 4,785,499 |

FlitzZip read fewer archive bytes in all three controls. 7-Zip completed
the operation sooner in all three. The ZIP64 gap warrants investigation of
central-directory path handling and process overhead. Native Windows
Release timing remains a separate comparison. The public matrix covers
exact, case-mismatched and directory paths for FLZIP, ZIP and ZIPX through
staged publication. [ZIP and ZIPX CLI](../cli.md#work-with-compatibility-formats)

### Large-directory path admission

The path validator borrows the original diagnostic names, retains indexes
already in ordinal order, and searches for descendants only in the contiguous
range sharing a file's ordinal prefix. The Windows comparison still uses
the system uppercase table. Existing tests confirmed Unicode case aliases
and every ordering of a file parent, punctuation sibling and child.
[Windows ordinal comparison](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringordinal)

| ZIP64 central directory order | Prior FlitzZip | Updated FlitzZip | 7-Zip |
| --- | ---: | ---: | ---: |
| Ascending | 0.624 s | 0.465 s | 0.153 s |
| Reversed | 0.592 s | 0.488 s | 0.158 s |
| Shuffled | 0.789 s | 0.629 s | 0.157 s |

These are seven-sample medians from the same Win64 Debug and Wine setup.
All runs recovered the same 262,144-byte file, and both FlitzZip builds read
4,702,628 archive bytes in each order. The 300- and 512-file controls changed
by at most 3 ms. Skipping unnecessary path work lowered ZIP64 wall time
by 18–26%, with further latency to recover against the peer.

The next pass checks path components as views and widens validated ASCII
names directly into Windows ordinal keys. Non-ASCII names retain the
existing decoding path. A separate paired run reduced the three ZIP64
medians from 0.486, 0.495 and 0.636 s to 0.416, 0.429 and 0.560 s,
respectively. Archive read counts and every restored digest matched.
Reserved Windows names, Unicode case aliases, normalization and
punctuation-sibling cases passed their focused native checks.

### Optimized CLI comparison

The Win64 LLVM Release CLI at `3d3370c` and the previous Release CLI at
`9993dbb` ran under Wine against the same ZIP64 fixtures and 7-Zip 26.06.
The optimized CLI recovered every requested file with the same SHA-256
and archive read counts as the previous build.

| ZIP64 order | Previous FlitzZip Release | Current FlitzZip Release | 7-Zip |
| --- | ---: | ---: | ---: |
| Ascending | 0.195 s | 0.132 s | 0.151 s |
| Reversed | 0.222 s | 0.142 s | 0.163 s |
| Shuffled | 0.260 s | 0.186 s | 0.155 s |

FlitzZip completed the ascending and reversed ZIP64 cases in about 13%
less time than 7-Zip. 7-Zip stayed ahead on the shuffled control and the
two smaller ZIPs. On the 300-file source case, the current CLI read
79,673 archive bytes and 7-Zip read 164,304. Median recovery times were
0.096 s and 0.085 s, respectively. These measurements include startup and
use seven alternating samples, a fresh output directory and a blocking
wait with an external timeout. [Source](https://github.com/strmt7/FlitzZip/commit/3d3370c8c43b8511f7c3e8ea8c8137fbe123529f)

## CPU pipeline

The Win64 Debug build at `7334956` used smaller buffers and ran forced-CPU
work inline when the file fit in one window or the pipeline admitted one
window. Compare with `ce7cd80` on 193 generated files totaling 1,196,931
bytes. Three quarters of the nonempty files held structured text and one
quarter held seeded random bytes. Both executables used four workers,
default effort and block size, and the same RAM-backed Wine setup. Seven
samples per operation alternated executable order after a shared warmup.
Timing used a blocking process wait with an external timeout. Restore
outputs matched the same SHA-256 manifest. The complete archive was exactly
316,639 bytes in both builds, with digest
`1b8f78d16b8af7084fcee9f4b67fd7b6a4600f6d545cec6186cc169a243baa44`.

| Operation | Before median | After median | Before archive reads | After archive reads |
| --- | ---: | ---: | ---: | ---: |
| Create with readback | 10.613 s | 0.694 s | — | — |
| Verify | 0.332 s | 0.170 s | 13,057,720 B | 11,318,823 B |
| Restore all files | 10.738 s | 0.594 s | 30,366,619 B | 11,318,823 B |
| Restore one file | 0.230 s | 0.122 s | 153,143 B | 24,381 B |

The verified backup was 15.3 times as fast and the full restore was 18.1
times as fast in this environment. Full restore read 63% fewer archive
bytes. A separate trace observed one process thread creation in the new
build versus 193 in the old full restore. Wine thread startup and Debug
buffer initialization contribute to the elapsed difference. Retest on
native Windows Release before attributing these speedups to the shipped
application. The load average ranged from 1.17 to 1.54.
[CPU pipeline change](https://github.com/strmt7/FlitzZip/commit/7334956f5d4b240d50737b3fd2d6c73a2a0506eb)

A 32 MiB single-file control alternated 1 MiB repeated and distinct random
regions. Median verified backup moved from 2.237 s to 2.012 s, verification
from 0.910 s to 0.878 s, and full restore from 0.579 s to 0.514 s. Both
readers made 17 archive reads totaling 20,973,884 bytes during restore.
The byte-for-byte archive and restored file also matched in this control.

### Adjacent payload reads

The FLZIP payload reader now keeps the logical stream position and avoids a
seek when the next admitted window begins there. An empty payload window
leaves the stream position alone. Header reads, nonadjacent extents and
selective recovery still seek when needed.

On the same 193-file archive, full verification and restore each went from
435 archive reads and 11,318,823 bytes to 23 reads and 336,924 bytes. The
compressed archive contained 316,639 bytes. Median full restore moved from
0.585 s to 0.535 s and verification was approximately 0.166 s in both
builds. Single-member reads were unchanged at 24,381 bytes. Verified backup
moved from 0.658 s to 0.689 s in this sample. The measured benefit here is
the 97% reduction in archive read bytes. Repeat on cold Windows storage to
measure the effect on first-read latency.

On the 32 MiB single-file control, archive reads stayed at 17 calls and
20,973,884 bytes. Median full restore moved from 0.477 s to 0.488 s and
verification from 0.819 s to 0.825 s. The optimization targets repeated
buffered reads of adjacent members.

### Direct verification of Raw and Fill data

Forced-CPU readback can compute the decoded CRC for windows containing
only Raw and Fill blocks directly. It feeds Raw bytes into the CRC in
archive order and combines the CRC of each Fill run using successive
powers of two. Other methods use the standard decode path.

The Win64 Debug control verified three independently written version-one
archives under Wine. Python's zlib module supplied the expected decoded
CRC. Both executables returned the same complete verification report for
each archive. Each pair used seven alternating samples after warmup.

| Fixture | Logical bytes | Complete archive bytes | Before median | After median |
| --- | ---: | ---: | ---: | ---: |
| Six Raw blocks | 50,331,648 | 50,331,838 | 1.379 s | 0.766 s |
| Sixty-four Fill blocks | 536,870,912 | 1,234 | 2.266 s | 0.109 s |
| Interleaved Raw and Fill blocks | 100,663,296 | 50,331,946 | 2.122 s | 0.752 s |

### Automatic CPU execution

CPU-only builds use the CPU scheduling and readback optimizations with
automatic backend selection. On the 193-file control, both Win64 Debug
binaries ran under Wine without passing `--force-cpu`. Seven alternating
samples after warmup confirmed identical archive bytes and restored file
hashes. The comparison used `3d3370c` as the baseline.

| Operation | Baseline median | Automatic CPU median |
| --- | ---: | ---: |
| Verified backup | 0.721 s | 0.647 s |
| Verify | 0.278 s | 0.179 s |
| Restore all files | 0.715 s | 0.593 s |
| Restore one file | 0.118 s | 0.133 s |

A separate full-restore trace recorded 193 `clone` calls in the baseline
and one with automatic CPU scheduling. Native Windows wall-clock timing
remains a separate measurement.

A broader Win64 Release correctness comparison used `3d3370c` in automatic
mode and `a15a91e` in both automatic and forced CPU modes. Each variant used
one worker and verified the archive before publication. The six controls
contained 323 files and 50 directories across tiny and empty files, a
project tree, repeated and edited snapshots, a zero-filled disk image, and
previously compressed and incompressible data. Each control produced
byte-identical archives in all three modes. Each restore matched the complete directory
inventory and every source SHA-256. These runs checked parity without timing.

## Shared extent feasibility

An independent version-one fixture represented six snapshots with a common
1 MiB file and two different 1 MiB files. Eight inline payloads occupied
8,389,238 bytes. Three payloads with the same eight index entries occupied
3,146,358 bytes, a 62.5% reduction. The earlier Win64 CPU reader and
`ce7cd80` both verified and restored all eight files. The selective reader
also restored the last reference directly. SHA-256 of the shared-extent
fixture was
`696aa1dfb73a781aa6c35d12f492254046636aa059098628977b412cfe99b92f`.
This was a handwritten wire fixture. A production writer needs candidate
memory or handle limits, exact content comparison, regression coverage and
measured compression and restore costs on both duplicate and disjoint inputs.

### Deduplicating writer

`compress --force-cpu --deduplicate --verify-after-write` implements exact
file reuse with a rolling cache of up to 1,024 candidates and 24 MiB. A
sampled CRC pair filters candidates. The writer compares every byte before
reusing an extent. An unchanged extent stays independently readable by
every indexed path. Borg already documents content-defined chunking for
similar files with insertions and deletions. The FLZIP writer uses whole
files and the existing archive format. [CLI option](../cli.md#store-repeated-files-once) · [Borg chunking](https://borgbackup.readthedocs.io/en/stable/internals/data-structures.html#chunks)

| Corpus | Ordinary FLZIP | Deduplicated FLZIP | ZIP | Solid 7z | Non-solid 7z |
| --- | ---: | ---: | ---: | ---: | ---: |
| Eight 1 MiB files, six with identical bytes | 8,389,624 B | 3,146,744 B | 8,390,932 B | 3,148,344 B | 8,389,439 B |
| Eight distinct 1 MiB files | 8,389,624 B | 8,389,624 B | 8,390,932 B | 8,389,445 B | 8,389,453 B |
| 267 files from three source snapshots | 638,267 B | 367,315 B | 640,152 B | 134,364 B | 591,267 B |

The Win64 CPU writer and 7-Zip 26.06 produced these complete archive sizes
in the RAM-backed Wine setup. Each FLZIP creation completed readback, and
7-Zip tested each of its archives. All five outputs restored every path and
matched the independent file manifest in each corpus. The older Win64 reader
also verified and restored each deduplicated archive. A staged selective
restore recovered one exact path in each new archive. The distinct input
produced byte-identical FLZIP files with reuse enabled and disabled.

Separate Release controls crossed the cache limits with 25 distinct 1 MiB
files and 1,025 distinct 4 KiB files. An independent index reader confirmed
that each oldest duplicate received a new offset and each recent duplicate
reused its original offset. All 27 and 1,027 restored files matched their
source SHA-256 values.

The repeated binary case cut complete size by 62.5% versus ordinary FLZIP
and ZIP, with a size close to solid 7z and independent file access. For the
three source snapshots, deduplicated FLZIP was 42.6% smaller than ZIP and
37.9% smaller than non-solid 7z. Solid 7z required 63.4% fewer bytes than the
deduplicated FLZIP on that corpus. The source fixture used the
`src/core`, `src/cli` and `src/zip` trees from `c1bef06`, `ce7cd80` and
`7334956`. Its sorted path-and-SHA-256 manifest digest was
`c36e0a22bb9dec4391b6a70aa8dbeb0eb4c3e218d43c60b9a111f63beb1d3b32`.

### Verified backup and complete restore

The Win64 LLVM Release CLI at `3d3370c` ran under Wine against 7-Zip
26.06 using the same inputs and one coding worker. FLZIP creation used
`--verify-after-write`. The 7-Zip sequence created a private archive at
level 5, tested it, flushed it and renamed it within the same filesystem.
Direct restore used a fresh root for each sample. Every restored file
matched the independent source manifest. The comparison used seven
alternating samples after warmup and timed application startup.

| Workload and format | Verified backup | Complete restore | Archive size |
| --- | ---: | ---: | ---: |
| Repeated snapshots, deduplicated FLZIP | 0.147 s | 0.133 s | 3,146,758 B |
| Repeated snapshots, solid 7z | 1.999 s | 0.107 s | 3,148,282 B |
| Repeated snapshots, non-solid 7z | 1.056 s | 0.107 s | 8,389,400 B |
| Repeated snapshots, ZIP | 0.398 s | 0.099 s | 8,390,960 B |
| Large zero-filled regions, FLZIP | 0.183 s | 0.143 s | 8,389,043 B |
| Large zero-filled regions, solid 7z | 3.562 s | 0.202 s | 8,395,228 B |
| Large zero-filled regions, ZIP | 1.028 s | 0.177 s | 8,435,531 B |
| 300 source files, ordinary FLZIP | 0.759 s | 0.725 s | 839,824 B |
| 300 source files, solid 7z | 1.036 s | 0.228 s | 470,732 B |
| 300 source files, ZIP | 0.564 s | 0.228 s | 832,560 B |

Deduplicated FLZIP completed verified creation about 13.6 times as fast as
solid 7z on six snapshots sharing the same 1 MiB file and two additional
1 MiB files. The archive sizes were within 0.05% and FLZIP retained direct
access to each file. On a 40 MiB disk-image fixture with 32 MiB of
zero-filled regions and a separate metadata log, FLZIP completed verified
creation 19.5 times as fast as solid 7z and full restore 29% sooner, with
similar complete sizes. Solid 7z saved the most space on the source
tree. ZIP won verified creation on that tree, and the peer formats
restored the directory faster. These results describe RAM-backed Windows
binaries under Wine.

After automatic CPU scheduling landed, the `a15a91e` Win64 Release CLI
repeated all three comparisons. Restore used automatic CPU selection.
Verified creation still explicitly selected CPU for archive deduplication.
Every complete archive size matched the earlier run, and all restored
file hashes matched. The test binary had SHA-256
`ad36b7ae3f778721ebe29f266a915f1d448c5dd3b63aaef45734138c15790e6a`.

| Workload and format | Verified backup | Complete restore | Archive size |
| --- | ---: | ---: | ---: |
| Repeated snapshots, deduplicated FLZIP | 0.150 s | 0.125 s | 3,146,758 B |
| Repeated snapshots, solid 7z | 1.722 s | 0.107 s | 3,148,282 B |
| Repeated snapshots, ZIP | 0.400 s | 0.101 s | 8,390,960 B |
| Disk image, FLZIP | 0.186 s | 0.143 s | 8,389,043 B |
| Disk image, solid 7z | 3.277 s | 0.186 s | 8,395,228 B |
| Disk image, ZIP | 0.979 s | 0.179 s | 8,435,531 B |
| Project source, FLZIP | 0.731 s | 0.731 s | 839,824 B |
| Project source, solid 7z | 1.122 s | 0.231 s | 470,732 B |
| Project source, ZIP | 0.559 s | 0.229 s | 832,560 B |
| Edited snapshots, deduplicated FLZIP | 0.157 s | 0.125 s | 6,292,324 B |
| Edited snapshots, solid 7z | 1.210 s | 0.103 s | 1,075,102 B |
| Edited snapshots, ZIP | 0.337 s | 0.097 s | 6,293,472 B |

Each edited snapshot replaced a different 4 KiB section of a common
1 MiB image. Ordinary and deduplicated FLZIP produced byte-identical
archives. Solid 7z used 83% fewer bytes than FLZIP and restored faster.
This control establishes a size target for any future related-file scheme.

### Restore into an occupied directory

Each sample used the same `a15a91e` Release CLI, one worker and the
839,824-byte FLZIP project archive. The fresh destination for each sample
contained 23 conflicting paths and an unrelated sentinel. Both publication
policies preserved the sentinel and matched the original source hashes at
every restored path. The exact-member requests preserved all 22 other
conflicts. Both policies refused the occupied member before replacement
when asked to restore it without `--overwrite`.

| Recovery scope | Direct | Staged |
| --- | ---: | ---: |
| All 300 files | 0.774 s | 1.984 s |
| `data/src/core/archive.cpp` | 0.119 s | 0.124 s |

The seven-sample medians include startup and compare FlitzZip's two
publication policies under Wine. Staged full restore commits individual
files to the staging directory and then publishes them to the destination.
Windows renames the staged payloads at the second step. Measure per-file
flush and destination admission costs on native Windows before redesigning
the merge. [Staged publication contract](../cli.md#rehearse-a-zip-recovery-before-replacing-files)

### Related-file storage feasibility

A local prototype stored raw byte segments once and gave each file its
own ordered list of segment references. The serialized layout charged
each extent's offset, length and CRC, plus each file's name, size, CRC and
32-bit reference list. It used byte equality when reusing a segment.
Each of the 24 recovered files matched its independent SHA-256. The
second fixture added one to six bytes at the edit to shift later offsets.

| Fixture | Segments | Complete bytes | Index bytes |
| --- | --- | ---: | ---: |
| Same-length edits | Fixed 4 KiB | 1,083,766 | 10,614 |
| Same-length edits | Content-defined 2–32 KiB | 1,176,784 | 5,102 |
| Insertions | Fixed 4 KiB | 4,348,835 | 23,438 |
| Insertions | Content-defined 2–32 KiB | 1,176,805 | 5,102 |

Fixed boundaries came within 0.81% of solid 7z on the aligned edits. On
the insertion fixture, shipping FLZIP used 6,292,345 bytes and solid 7z
used 1,075,174. The content-defined prototype used 81% fewer bytes than
shipping FLZIP and 9.5% more than solid 7z.
The next experiment needs to include native writer and decoder costs,
buffering, index validation and arbitrary held-out files. The prototype
format is separate from the shipping FLZIP format.

### Reproduce the workload inputs

Run the following Python 3.11+ code from an empty scratch directory. It
creates one `data` tree per workload and prints a SHA-256 digest of each
sorted JSON file manifest. The same layout is used for both applications.
The disk-image fixture uses ordinary file bytes, including zero-filled
regions.

```python
from hashlib import file_digest, sha256
import json
import os
from pathlib import Path
from random import Random

mib = 1024 * 1024
snapshots = Path("snapshots/data")
random = Random(137204)
stable = random.randbytes(mib)
for index in range(6):
    folder = snapshots / f"snapshot-{index:02}"
    folder.mkdir(parents=True)
    (folder / "stable.bin").write_bytes(stable)
    if index in (0, 5):
        (folder / "changed.bin").write_bytes(random.randbytes(mib))

disk = Path("disk/data")
disk.mkdir(parents=True)
with (disk / "disk-image.bin").open("wb") as stream:
    stream.write(bytes(16 * mib))
    stream.write(Random(137204).randbytes(8 * mib))
    stream.write(bytes(16 * mib))
(disk / "metadata.log").write_bytes(b"disks,capacity,offset,allocation state\n" * 25000)

edited = Path("edited/data")
random = Random(137204)
base = random.randbytes(mib)
for index in range(6):
    folder = edited / f"snapshot-{index:02}"
    folder.mkdir(parents=True)
    offset = (index + 1) * 128 * 1024
    updated = base[:offset] + random.randbytes(4096) + base[offset + 4096:]
    (folder / "edited.bin").write_bytes(updated)

logs = Path("logs/data")
logs.mkdir(parents=True)
random = Random(826009)
events = ("start", "complete", "retry", "timeout", "submit", "read", "write")
for index in range(48):
    path = logs / f"run-{index:03}.log"
    if index % 12 == 7:
        path.write_bytes(random.randbytes(mib))
        continue
    with path.open("wb") as stream:
        for record in range(10000):
            event = events[random.randrange(7)]
            line = (f"2026-03-08T{record % 24:02d}:{record % 60:02d}:00Z service=archive "
                    f"node={random.randrange(200):03d} run={index:03d} record={record:05d} "
                    f"status={event} elapsed_us={random.randrange(200000):06d} "
                    f"request={random.getrandbits(44):011x}\n")
            stream.write(line.encode("ascii"))

for data in (snapshots, disk, edited, logs):
    manifest = {}
    for path in sorted(data.rglob("*"), reverse=True):
        if data != logs:
            os.utime(path, (1676400000, 1676400000))
        if path.is_file():
            with path.open("rb") as stream:
                manifest[path.relative_to(data.parent).as_posix()] = file_digest(stream, "sha256").hexdigest()
    if data != logs:
        os.utime(data, (1676400000, 1676400000))
    encoded = json.dumps(manifest, sort_keys=True, separators=(",", ":")).encode()
    print(data.parent, len(manifest), sha256(encoded).hexdigest())
```

| Workload | Files | Logical bytes | File manifest SHA-256 |
| --- | ---: | ---: | --- |
| Repeated snapshots | 8 | 8,388,608 | `183e0ed5859f73d75cd4e16964bcef0893de12105894a2e4f596bbe72dd10ed2` |
| Disk image and metadata | 2 | 42,918,040 | `66681b7fd4b9a8d81d6b10407ee5e2e6c782c4e411f4af3b04436965b45392b4` |
| Edited snapshots | 6 | 6,291,456 | `a85ee68a5910976001d62a1485601853332054e1b18207d5590a3ddad7abb675` |
| Record logs | 48 | 56,427,966 | `a4c0158131c7f8b3440880a01e6f5f70de89b52a8fe91b7e0a7dbf9a189516a8` |
| Project source | 300 | 3,107,825 | `ae70c4999e83c9a6de52c97b46b925f7c65e1876fb9d52ef547c78fcf9d8d33f` |

For the insertion variant, replace `random.randbytes(4096)` in the edited
snapshot loop with `random.randbytes(4096 + index + 1)`. It produces six
files totaling 6,291,477 bytes with file manifest digest
`94319dd2ba8b6f00c2252e42afb89c60f162c668a1c754f788a3e352e3abaab7`.

For the project control, materialize the unmodified Git blobs under `src`
at `c1bef06` into a fourth `data` directory. Set file and directory
modification times to `1676400000` seconds since the Unix epoch, as for
the disk image. Hash restored paths relative to their output root. Compare
with the complete input manifest for full restore or the one requested
path for member restore.

### Repeat on native Windows

From each fixture's parent directory, put the tools and output roots
outside `data`. Set `$flitz` and `$seven` to the absolute executable paths.
Use the Windows x64 7-Zip Extra 26.06 executable
with SHA-256 `dd3757f31c97e33776f2590317d4fb12f2da075db3dbb1e3f94d0f2a01d84ffa`.
The Win64 LLVM Release FlitzZip binary used here had SHA-256
`c565e2a4796a3c7207d8ae2f875c560ddb2d9be6d2e2118a179372f8227f064a`.
Record the actual binary identities for subsequent runs.

```powershell
& $flitz compress --force-cpu --workers 1 --verify-after-write --output capture.flzip -- data
& $flitz compress --force-cpu --workers 1 --verify-after-write --deduplicate --output dedup.flzip -- data
& $seven a -t7z -mx=5 -mmt=1 -ms=on candidate.7z data
if ($LASTEXITCODE -ne 0) { throw "7-Zip creation failed" }
& $seven t -mmt=1 candidate.7z
if ($LASTEXITCODE -ne 0) { throw "7-Zip verification failed" }
$candidate = [IO.File]::Open((Join-Path $PWD candidate.7z), 'Open', 'ReadWrite', 'None')
try { $candidate.Flush($true) } finally { $candidate.Dispose() }
Move-Item candidate.7z capture.7z -ErrorAction Stop
& $flitz extract --force-cpu --workers 1 --output full -- capture.flzip
& $flitz extract --force-cpu --workers 1 --member data/run-047.log --output picked -- capture.flzip
& $seven x -spd -y -mmt=1 -opicked7 capture.7z data/run-047.log
```

For the peer verified-backup sample, include creation of a fresh candidate,
testing, flushing the candidate to storage and renaming it to `capture.7z`
within the same filesystem in the timed interval. For the other peer modes
use `-ms=off` or `-tzip` without `-ms`. Use `x` without the member argument
for full restore. The log fixture uses `data/run-000.log`,
`data/run-024.log` and `data/run-047.log` for the three exact selections.
Record one warmup, seven shuffled passes and every sample's complete
archive size and recovered-byte check. Time startup and wait for each
process to exit. Perform independent file hashing after each timed restore.
Record cold-storage and warm-cache runs separately with OS, CPU and
storage details. For an uncached recovery comparison on a dedicated test
machine, use one recovery as the first archive access after each reboot.
Rotate tool order between reboot groups, verify bytes after timing and
retain the elapsed sample for each group. Capture process and archive-path
I/O separately from elapsed runs. [Comparative methodology](../comparative-benchmark-methodology.md)

### Readback of shared extents

Forced-CPU verification now reuses a completed check when the pinned source,
payload offset and length, decoded size, every block descriptor and expected
CRC match. The cache holds up to 1,024 borrowed index entries and activates
only when metadata lists a payload before the previous payload's end.
An independent fixture changed the CRC on the later reference and verified
that the reader reports the error against that path.

The Win64 Debug comparison verified the same archive with both readers.
Twelve 4 MiB files shared three physical payloads. The 12,583,816-byte
archive reported 50,331,648 verified bytes and the same 13 entries in both
builds. Seven alternating samples after warmup gave median wall times of
1.383 s and 0.433 s. Archive reads fell from 50,333,550 to 12,584,814 bytes,
a 75% reduction. The distinct-file control reported the same results and
50,333,550 read bytes in both builds, with medians of 1.412 s and 1.361 s.
These are RAM-backed Wine diagnostics. Repeat the comparison with Windows
Release and measure verified creation as well as standalone verification.

## Implementation and evidence order

1. **Bound native CPU overhead.** Size per-file stream buffers to the file
   extent. Give whole-archive readers a bounded 64 KiB buffer and exact-member
   recovery a 4 KiB buffer. On forced CPU, process a single file window inline
   when no read and codec work can overlap. Use identical input, worker
   count, block size, effort and output policy before and after the change.
   Record complete wire parity, explicit serial and overlapped recovery,
   archive read bytes, thread creation and end-to-end backup, verification and
   restore time for small-file and large-file controls.
2. **Reduce metadata cost on large directories.** Use the same ZIP64
   archive and inspect the cost of order checks, normalized paths and
   file/descendant comparisons. Keep the existing Windows ordinal
   comparison policy. Recheck sorted, reversed and shuffled valid
   directories, Unicode names and punctuation siblings. Repeat the
   same-archive timing with both the FlitzZip baseline and 7-Zip.
3. **Measure complete verified backups.** Time
   `compress --verify-after-write` and the peer's create followed by test,
   capturing their explicit output and overwrite policies. Include application
   startup, source admission and archive publication. For restoration use both
   a fresh root and a staged merge into an occupied root. Match outputs
   against the same path and SHA-256 manifest.
4. **Measure the cache and related-file size tradeoff.** Vary independent
   snapshot size, distance between duplicates and the fraction of unchanged
   files. Record memory, elapsed verified creation and recovery of a late file.
   Include small documents and one-byte changes. Evaluate trained Zstandard
   dictionaries separately on held-out related files and count dictionary
   and framing overhead. Compare fixed-size and content-defined segments
   on fixed-offset edits and on insertions that shift the remaining bytes.
   Charge segment-index bytes and all source and reference reads, and
   verify that an exact recovery touches only the selected file's segments.
   Check an older reader before introducing any representation outside the
   current wire contract.
5. **Confirm measured wins on Windows.** Retain commands, exact source and
   executable identities, signed-off corpus sources, full sizes and each
   timing sample. Repeat on fast storage and with a deliberately cold read
   path. Check early and late selection, small and large files, warm and cold
   reads, and an independent decode oracle. Compare at several settings on
   the same time and memory budgets. Add reviewed peer tools through the
   benchmark permission catalog, using the same inputs and publication
   guarantees. Publish the workloads where each result holds and keep
   losses alongside wins.
   [Dictionary research](../benchmark-research.md#indexed-archive-prototype) · [Fixture permissions](../benchmark-permissions.md)
6. **Measure disk-image recovery on allocated storage.** Record allocation
   and actual output writes for both the zero-filled image and a mostly
   nonzero control. If they dominate restore time, try preserving block-aligned
   zero ranges during private-file creation. Check leading and trailing zero
   ranges, exact logical length, decoded CRC, volumes without sparse-file
   support, cancellation and staged replacement. Compare final file hashes,
   allocated bytes, elapsed time and peak working set. Keep the existing
   materialization path for nonzero blocks and unsupported destinations.

## December 5 CPU application and storage diagnostics

The exact CPU-only Windows Release CLI from `6965e2c905d2b0e9da18159cb0103b92531c0b55`
was compared with official 7-Zip 26.06 and Zstandard CLI 1.6.0 using
Hyperfine 2.0.0. This supplements the native FLZIP verified-backup and
late-member results above with ordinary interoperable formats, including
unfavorable cases. The product remains linked to its existing Zstd 1.5.7
runtime. The newer standalone CLI is a separate comparator.

The environment was Linux/Wine on an AMD EPYC 9V74 cloud VM with five
visible logical CPUs, a four-CPU cgroup quota and RAM-backed tmpfs for
all archives and recovered files. Tests were sequential, with one warmup
and five measured repetitions per command. Each creation went to an
absent archive and each restoration to a fresh output directory. The
measurements include CLI startup and ordinary product staging, but exclude
the separate independent byte check. No verified-write switch, encryption,
GPU, physical disk, cold-cache claim or background load control was used.
All series are below the repository's one-second minimum per sample and
ten-second minimum total for sustained headline timing.

The ZIP input contained 305 files totaling 7,722,546 bytes: the complete
302-file tracked `src` tree at the source commit, 2 MiB generated with
Python `random.Random(1729).randbytes`, 65,536 copies of
`flitzzip example data line 0123456789\n`, and a ZIP_DEFLATED archive of
`src/cli/usage_output.hpp`. The Zstd input was a GNU-format TAR of the same
files in sorted path order (7,956,480 bytes). TAR metadata is part of that
exact byte stream. The recorded TAR SHA-256 was
`1eeb9fa4e7d31726755dc117451f94000eec3547cbf1ab0c2058a58422ccef96`.
The input manifest and TAR hash record SHA-256 was
`31dd0ab9ac82fdc6e1504d299ae5889086978f643ebd3b19e06e988075fc94ee`.

| Format and tool | Complete archive bytes | Create median (ms) | Restore median (ms) |
| --- | ---: | ---: | ---: |
| ZIP, FlitzZip | 2,961,496 | 777.73 | 795.54 |
| ZIP, 7-Zip | 2,946,934 | 624.57 | 226.04 |
| Zstd, FlitzZip | 2,699,184 | 150.62 | 152.42 |
| Zstd, standalone 1.6.0 | 2,699,188 | 42.13 | 23.42 |

Raw measured wall times in milliseconds, in execution order:

| Format and tool | Create | Restore |
| --- | --- | --- |
| ZIP, FlitzZip | 777.73, 771.15, 734.69, 793.40, 831.05 | 795.54, 834.08, 842.93, 753.46, 793.00 |
| ZIP, 7-Zip | 595.36, 632.21, 708.06, 624.57, 596.80 | 226.04, 213.56, 235.96, 229.17, 218.16 |
| Zstd, FlitzZip | 154.10, 150.62, 138.46, 164.89, 140.84 | 213.89, 143.20, 155.43, 132.73, 152.42 |
| Zstd, standalone | 42.85, 42.13, 41.24, 56.47, 39.28 | 28.59, 22.88, 26.18, 18.47, 23.42 |

Use the same working directory and fresh destinations when reproducing:

```text
flitzzip_cli compress --format zip --compression-level 5 --output flitz-zip.zip -- tree
7za a -tzip -mx=5 -mmt=1 peer-zip.zip tree
flitzzip_cli extract --output restored -- flitz-zip.zip
7za x -mmt=1 -y -orestored peer-zip.zip
flitzzip_cli compress --format zst --compression-level 5 --output flitz-zst.zst -- mixed.tar
zstd -5 --single-thread --check -q mixed.tar -o peer-zst.zst
flitzzip_cli extract --output restored -- flitz-zst.zst
zstd -d -q peer-zst.zst -o restored/mixed.tar
```

The product's Zstd effort 5 maps to codec level 5; the input is below the
16 MiB automatic parallel-stream threshold. ZIP effort 5 and 7-Zip's
`-mx=5` are application presets, not a guarantee of identical deflate
parameters. Standalone Zstd supplies its own output filename; product
standalone-stream recovery derives the name from the archive basename.
Verify the recovered bytes under their respective names. The independent
creation checks read all ZIP members with Python and ran 7-Zip's test,
or tested and decoded Zstd with the standalone CLI; restoration matched
the full expected inventory and SHA-256. All 56 checks (including the
preflight and warmup) passed. FlitzZip also verified and restored both
peer-created archives independently.

The result supports compatibility and comparable Zstd size, but identifies
standard-format latency as a real improvement target. On this workload the
7-Zip archive was about 0.49% smaller, and both peers were faster in both
directions. The four-byte Zstd difference is not a meaningful ratio
advantage. Do not reduce transactional restore or source-publication
guarantees to chase these short, Wine-sensitive differences. On native
Windows measure phases separately (source enumeration, codec, temporary
output, validation, metadata, publication), compare same library revisions,
and retain many-file, few-large-file, already-compressed and occupied-root
controls before changing shared code.

### Phase attribution and larger-stream control

A second paired series retained existing product phase telemetry and used
alternating tool order, one warmup and five measured repetitions. It
used a task-owned persistent Wine server, temporary-file diagnostic capture
and an external 120-second timeout per invocation to avoid Python's
subprocess-wait polling artifacts. Its additional input was the exact
mixed TAR above followed by seeded random bytes to 64 MiB
(`random.Random(8191)`, 1 MiB generation chunks). Its SHA-256 was
`9d66450391c6b5208012825e29ba83db96cc40637d3fb97fb705dc926d6b432f`.
At this larger size, the product admits automatic Zstd stream workers
and the peer uses `-T1` instead of `--single-thread`. This mostly
incompressible control is intended to expose scaling, not represent
a natural corpus.

| Input and operation | FlitzZip process median (ms) | Product internal median (ms) | Setup (ms) | Stream (ms) | Publication (ms) | Zstd CLI process median (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Mixed TAR create | 145.10 | 42.93 | 12.05 | 30.51 | 0.88 | 43.13 |
| Mixed TAR restore | 117.30 | 19.79 | 11.77 | 6.84 | 0.76 | 22.24 |
| 64 MiB create | 201.57 | 98.66 | 14.08 | 83.30 | 0.96 | 102.73 |
| 64 MiB restore | 149.64 | 49.99 | 11.94 | 35.95 | 0.96 | 67.07 |

Phase medians are calculated separately and need not sum to the median
internal operation time. The 64 MiB archive was 61,852,999 bytes from
FlitzZip and 61,853,000 from Zstd. All 48 operations, including warmups,
passed independent peer-decoded creation or restored-file SHA-256
checks. Full samples and phase logs are retained locally, including the
initial interrupted cold-Wine run and the polling-based preliminary run
that was superseded to correct timing methodology.

Publication consumed less than one millisecond at the median in each
case, while the product's internal operation took substantially less than
the entire process. The latter difference contains all work outside
the adapter and the Wine/process wrapper; these measurements cannot
assign that cost to one function or predict native Windows startup.
At 64 MiB the internal product create time is close to the whole
standalone-peer create time, and the full product process still loses.
The next diagnostic should separate native CLI startup, dependency
loading, source admission and operation telemetry on Windows. Do not
remove transactional publication or redesign the codec based on this
cached synthetic control.

### Independent storage checks

Microsoft [DiskSpd 2.3](https://github.com/microsoft/diskspd/releases/tag/v2.3)
ran a buffered synchronous sequential read on a generated 64 MiB file
on tmpfs, via Wine, with one thread and one outstanding request:
`diskspd -b1M -d2 -W0 -C0 -o1 -t1 -w0 -L -n storage.bin`.
It returned 7,869.28 MiB/s, 0.126 ms mean latency, 0.113 ms median
and 0.318 ms p99; zero write operations. This reads the small resident
file repeatedly. It is not an NVMe, DirectStorage or hardware result.

Native Linux [fio 3.43](https://github.com/axboe/fio/releases/tag/fio-3.43)
was built from the upstream source with `./configure --disable-native`
and `make -j1 fio`. Its read-only, buffered sync engine used one job,
queue depth one, one 64 MiB pass per run, and five repetitions. The
1 MiB sequential-read rates were 2,666.7, 3,764.7, 4,000.0, 5,333.3 and
5,818.2 MiB/s (median 4,000). The 4 KiB random-read rates were 3,368.4,
2,666.7, 2,666.7, 3,368.4 and 3,555.6 MiB/s (median 862,316 IOPS).
Every job reported exact byte count and zero errors. The test file's
SHA-256 remained unchanged. Commands:

```sh
fio --name=seqread --filename=storage.bin --readonly --ioengine=sync --iodepth=1 --numjobs=1 --size=64m --bs=1m --rw=read --direct=0 --allow_file_create=0 --output-format=json
fio --name=randread --filename=storage.bin --readonly --ioengine=sync --iodepth=1 --numjobs=1 --size=64m --bs=4k --rw=randread --randseed=555 --direct=0 --allow_file_create=0 --output-format=json
```

These very short cached reads have different duration, OS and instrumentation
from DiskSpd. Do not rank the two utilities or infer the storage bottleneck
of a real Windows deployment from them. On the maintainer's PC, select
an owned disposable file on the intended NTFS volume, reserve sufficient
space, distinguish buffered and unbuffered runs, test sequential and random
read at matched block sizes/queue depths, and sample idle and loaded cases.
Use sustained durations and repeat, record firmware, OS, file system,
volume free space and both latency percentiles and throughput. Compare
complete archive creation and recovery on the same storage configuration.
Follow [fio I/O depth and buffering documentation](https://fio.readthedocs.io/en/latest/fio_doc.html)
and Microsoft's [DiskSpd documentation](https://github.com/microsoft/diskspd/wiki).
No raw devices or physical-volume writes were used in this round.

### Evidence custody

The exact independently built product executable SHA-256 was
`98f98a3666b7db6be0f06dae331ab04e4cda9bd07cfbaaae7dfd579610955bac`,
with `libzstd.dll` `e0daae6fe29bd52779c4c9195f3e1f6b31bd4c9afb4029b34698f71109f1087e`
and `libwim-15.dll` `ba853ee1e3fc5f5798581f02e8e066ba07a0a2375f0bf444fe981431fd508495`.
Official comparator binaries and the exact locally built fio binary are
individually pinned in [the permission catalog](../../tools/benchmark_permissions.json).
The fio source tarball SHA-256 was
`1310e32b6786a82219501ad383daeab43672f1e9c44a699168e39173e15cb39f`.
The raw Hyperfine exports, independent check log, commands, manifest and
storage results remain in the local evidence directory
`competitive-cpu/dec05-application-storage`, not the shipping repository.
The new Hyperfine v2 importer binds command identity and repetition count
to each raw zero-exit measurement in seconds, ignoring rounded summaries.
It leaves the existing pinned GPU benchmark workflow unchanged.

## Native CPU short-pattern crossover

The CPU encoder now recognizes exact motifs of two through seven bytes.
The smallest possible zlib and Zstandard frames are larger than those
payloads, so the shortcut does not discard an earlier effort winner.
The existing version-one pattern encoding and descriptor size are unchanged.
Bounded prefix, midpoint and tail checks precede one full comparison.
Failed comparisons fall back to the original complete codec search.

The Win64 CPU Release comparison used the previous executable SHA-256
98f98a3666b7db6be0f06dae331ab04e4cda9bd07cfbaaae7dfd579610955bac
and candidate SHA-256
ad2a4f79d6d3b4f9e5d08ca22627e4c925a109e403b75bc18d0a3468901b0641.
Both used the same Zstd 1.5.7 DLL. The peer was standalone Zstd 1.6.0.
All runs used the same cloud Wine 10.0 environment above, RAM-backed
files, one CPU worker, native 8 MiB blocks, product effort 5 and peer
`-5 --single-thread --check`. These are different complete archive
formats with different metadata contracts.

| Input | Previous FLZIP bytes | Current FLZIP bytes | Zstd bytes | Previous/current/peer create median (ms) |
| --- | ---: | ---: | ---: | --- |
| 8 MiB, period 2 | 879 | 102 | 786 | 129.9 / 114.2 / 18.9 |
| 32 MiB + 1, period 3 | 3,292 | 184 | 3,122 | 173.3 / 142.0 / 33.5 |
| 8 MiB + 13, period 7 | 915 | 138 | 807 | 132.4 / 120.9 / 20.4 |
| 8 MiB, period 17 | 895 | 895 | 801 | 140.0 / 143.7 / 22.4 |
| 8 MiB, uniform | 97 | 97 | 279 | 120.1 / 113.4 / 20.1 |
| 8 MiB, changed last byte | 885 | 885 | 791 | 126.8 / 130.2 / 18.5 |
| 8 MiB, changed middle byte | 888 | 888 | 793 | 132.0 / 132.0 / 20.3 |
| 8 MiB, changed quarter byte | 889 | 889 | 793 | 135.5 / 137.3 / 20.7 |
| 4096×4096 flat-color 24-bit BMP | 4,944 | 1,048 | 4,717 | 191.5 / 165.8 / 41.2 |
| 8 MiB, seeded random | 8,388,707 | 8,388,707 | 8,388,814 | 131.5 / 130.1 / 24.4 |
| Mixed source/opaque TAR above | 2,699,146 | 2,699,146 | 2,699,188 | 190.9 / 192.4 / 44.7 |

The BMP is a generated valid uncompressed file (54-byte headers, no
row padding, 50,331,648 pixel bytes), not a representative photo or
natural image dataset. The first block contains the headers; later
blocks have an exact color motif. The changed-byte controls have the
same period-three source with one different byte at the named position.
Random uses seed 401. Candidate archives were 77.8–94.1% smaller than
standalone Zstd on the short periods and flat-color BMP. Seven controls
had byte-identical complete FLZIP archives to the baseline. Standalone
Zstd remained faster end to end and won size on the long-period and
changed-byte controls.

Each command had one warmup and five measured samples with reversed
tool order on alternating iterations. All 198 archive readbacks passed;
the previous FLZIP executable verified and restored every new FLZIP
archive. Every control's old/new SHA-256 matched. Control wall-time
ranges overlap; no sustained headline timing is qualified. The initial
prefix-only experiment had a noisy near-pattern slowdown and was
superseded by the midpoint/tail guard. Its results remain in local evidence.

The production memory-only benchmark consumed the same exact inputs
via `--source-file` and `--source-sha256` with one warmup and five
alternating measured runs per build. All 108 records reported
`memory_only=true`, `disk_write_bytes=0`, `gpu_used=false` and exact
validated byte counts. Median codec-encode worker times in milliseconds:

| Input | Previous | Current |
| --- | ---: | ---: |
| Period 2 | 11.94 | 3.06 |
| Period 3 | 35.71 | 11.67 |
| Flat-color BMP | 47.61 | 26.46 |
| Uniform | 5.00 | 2.86 |
| Changed last byte | 11.89 | 11.38 |
| Changed middle byte | 11.61 | 11.51 |
| Changed quarter byte | 12.14 | 11.92 |
| Random | 16.62 | 18.01 |
| Mixed TAR | 78.66 | 75.59 |

The first four codec-time ranges do not overlap; the five remaining
controls overlap. The random control's higher candidate median is
retained. This supports a bounded pattern/fill improvement, not a
general Zstd throughput win. On native Windows repeat with larger
empirical workloads and measure whole-application time, memory and exact
recovery before changing ordinary codec effort selection. No format
version, GPU project setting or compressor DLL changed.
Raw records, commands, source hashes and first-revision measurements are
retained in local evidence directory competitive-cpu/dec05-native-short-pattern.

### Rejected scratch allocation trial

A follow-up removed automatic initialization of the worker-owned codec
trial buffer while retaining exact writable extents and the original
codec search. The generated Release executable was compared with the
committed short-pattern build across eight inputs, at block size 8 MiB
and effort 5 and block size 256 KiB and effort 1. Both builds used one
CPU worker. The test matrix included a 64 MiB mostly opaque control,
mixed TAR, random bytes, near-periodic and long-period controls, a BMP,
exact patterns and fill. All 32 complete archive readbacks matched and
each of the 16 old/new archive SHA-256 pairs was identical. All 192
memory-only benchmark records retained exact source validation and zero
workload disk writes.

The candidate improved the 8 MiB quarter-byte and period-17 codec-worker
medians (11.96 to 9.62 ms and 11.62 to 9.45 ms), with nonoverlapping
sample ranges. Other comparisons overlapped. In particular, random
(16.94 to 19.02 ms) and 64 MiB opaque control (192.82 to 214.97 ms)
medians increased. These are short cloud diagnostics; the later samples
also overlapped a small research-tool invocation. Retain the original
initialized vector workspace rather than adopting a workload-specific
gain. The independent all-effort regression test for alternating
short/full codec extents, CRCs and exact frame winners remains useful
on the unchanged production path.

The broader Windows-target cloud correctness comparison used identical
Wine fixtures and test selection on both sides. Of 1,219 baseline and
1,220 short-pattern candidate cases, exactly the same 21 cases failed,
including Windows-only resource/path/sharing behavior; the added test
passed. This is a matched non-regression diagnostic, not a replacement
for the actual hosted Windows CPU package rehearsal.

The current upstream [Zstandard 1.6.0 release](https://github.com/meta/zstd/releases/tag/v1.6.0)
promotes frame-header and advanced dictionary APIs to stable interfaces.
Its listed performance improvements include AArch64 and RISC-V paths.
Do not extrapolate those changes to Windows x64 or silently replace the
pinned product DLL. For a later dictionary/grouped-archive experiment,
compare independent complete archive sizes, index overhead, bounded
dictionary lifetime and exact selective readback with both runtime
versions before making a dependency or format decision.

## Native CPU sparse-pattern crossover

The short-pattern shortcut now also admits a sparse representation when
its entire payload is provably smaller than any complete Zstandard frame
for the same block. [RFC 8878 section 3.1.1.2.4](https://www.rfc-editor.org/rfc/rfc8878#section-3.1.1.2.4)
bounds decoded blocks at 128 KiB; each block has a three-byte header
and each frame at least six framing bytes. For N decoded bytes, the
header-only lower bound is 6 + 3 × ceil(N / 131072). A native sparse
payload costs 8 + p + 5q bytes for motif length p and q exact patches.
The shortcut requires strict savings against both N and that lower
bound. It counts every differing byte in order using a period-aligned
4 KiB comparison stripe and stops when the next patch cannot fit.
For an 8 MiB period-three input the strict limit permits 37 patches;
38 must fall back to the original codec search. No heuristic size
estimate, loss, GPU execution, new block method or version is involved.

A separate Release candidate (SHA-256
2a3fb4c4f5893c11c4f76ea1969330c065efa7e4ca901781dd33cea1f6901709)
was compared with the previous short-pattern executable and standalone
Zstd 1.6.0, on the same Wine/RAM/one-worker/8 MiB block/effort-five
configuration. One warmup and five measured runs per tool, with
alternating order, produced 252 byte-exact archive readbacks. The
previous executable verified and restored every new archive.

| Input | Previous FLZIP bytes | Sparse FLZIP bytes | Zstd bytes | Previous/current/peer create median (ms) |
| --- | ---: | ---: | ---: | --- |
| Last byte changed | 885 | 120 | 791 | 158.6 / 124.5 / 20.5 |
| Middle byte changed | 888 | 122 | 793 | 134.1 / 126.8 / 21.6 |
| Quarter byte changed | 889 | 123 | 793 | 128.8 / 133.0 / 20.0 |
| 37 scattered changes | 911 | 299 | 815 | 139.9 / 127.7 / 20.8 |
| 38 scattered changes | 897 | 897 | 801 | 134.7 / 135.1 / 19.9 |
| 1,000 scattered changes | 899 | 899 | 801 | 139.1 / 141.3 / 23.2 |
| 8 MiB zeros, one change | 388 | 119 | 288 | 149.3 / 121.8 / 21.5 |
| Deceptive prefix, opaque remainder | 8,388,717 | 8,388,717 | 8,388,814 | 141.5 / 151.5 / 28.3 |
| Edited flat-color BMP | 5,060 | 1,190 | 4,787 | 207.2 / 157.7 / 44.2 |
| Random | 8,388,707 | 8,388,707 | 8,388,814 | 139.3 / 144.0 / 24.6 |
| Mixed TAR | 2,699,146 | 2,699,146 | 2,699,188 | 233.2 / 197.4 / 45.5 |
| Exact period three | 184 | 184 | 3,122 | 140.6 / 138.8 / 32.2 |
| Fill | 97 | 97 | 279 | 129.6 / 120.1 / 20.6 |
| Original flat-color BMP | 1,048 | 1,048 | 4,717 | 199.0 / 171.8 / 40.7 |

Modified period-three controls are 8 MiB with changes spaced from offset
64; the opaque prefix control has fourteen repeating bytes followed by
seeded random bytes. The edited BMP adds four single-byte changes in
each of five full pixel blocks of the valid flat-color image. It is a
synthetic graphic, not a natural photo. Six inputs improved in complete
archive size; all eight controls remained byte-identical to the
previous build. Control wall-time ranges overlap. The standalone peer
still wins end-to-end time in this short diagnostic.

The production memory-only benchmark covered 13 of these inputs, with
156 exact-source records, CPU-only execution and zero workload disk
writes. Median codec-encode worker times (ms):

| Input | Previous | Sparse |
| --- | ---: | ---: |
| Last change | 12.16 | 3.04 |
| Middle change | 12.69 | 3.05 |
| Quarter change | 12.44 | 3.33 |
| 37 changes | 12.41 | 3.23 |
| 38 changes | 12.64 | 12.79 |
| 1,000 changes | 12.18 | 12.63 |
| Zeros, one change | 16.77 | 3.10 |
| Deceptive prefix | 16.92 | 20.04 |
| Edited BMP | 51.28 | 26.99 |
| Random | 17.30 | 16.98 |
| Mixed TAR | 79.38 | 80.06 |
| Exact period three | 12.48 | 12.14 |
| Fill | 3.09 | 3.00 |

Five sparse-input ranges did not overlap; the quarter-change and
all control ranges overlap. Two additional 64 MiB holdouts repeated
a deceptive prefix in every 8 MiB opaque block, or clustered 40
changes near each period-three block's end. Twenty-four RAM records
preserved identical archive sizes. Codec medians were 116.05/107.06 ms
and 68.51/69.68 ms respectively; both ranges overlap. Retain the
deceptive-prefix loss and these limits before native Windows timing.

The package's independent Python wire reader now decodes both existing
pattern types instead of assuming that CPU creation emits only four
kinds. The fixed version-six fixture contains methods 0, 1, 2, 3, 7,
and 8, preserving explicit Deflate and Zstandard controls. Actual
Windows Python 3.14.8 under Wine passed all six methods and the
legacy/composition and staged-member readbacks. This addresses the
earlier hosted package-check method expectation. Source, command and
raw records are retained locally in
competitive-cpu/dec05-native-sparse-pattern. No GPU qualification or
publication was performed.

## Wider exact and sparse record motifs

The same header-size proof admits wider motifs without trial compression
when the block is large enough. At 8 MiB the conservative header-only
floor of 198 bytes admits periods through 197; at 16 MiB the
version-one 256-byte maximum is reached. The original 2–7 byte probe
runs first so widening the sample cannot discard a previously accepted
sparse motif with early patches. All other candidates still use the
original codec search. No extended pattern version is required.

A third exact Win64 Release comparison (candidate SHA-256
ebf6c8f6efa5b0c70f76bf44a7aaeef5cb3bf629bc9026846aa5ed16da4273ba)
used the committed sparse candidate above and standalone Zstd 1.6.0.
The same Wine and RAM-only setup, one CPU worker, effort 5, one
warmup and five measured runs per lane covered nineteen inputs.
The 256/257-period controls used 16 MiB blocks; all others used 8 MiB.
All 342 real archive readbacks passed, with the previous executable
independently restoring each candidate. Nine complete archives
became smaller, and ten controls were byte-identical.

| Input | Previous FLZIP bytes | Current FLZIP bytes | Zstd bytes |
| --- | ---: | ---: | ---: |
| 8 MiB, period 8 | 890 | 113 | 792 |
| 8 MiB, period 17 | 900 | 123 | 801 |
| 8 MiB, period 64 | 949 | 170 | 850 |
| 8 MiB, period 128 | 1,014 | 235 | 914 |
| 8 MiB, period 197 | 1,083 | 304 | 983 |
| 8 MiB, period 198 (fallback) | 1,084 | 1,084 | 1,677 |
| 16 MiB, period 256 | 1,911 | 363 | 1,815 |
| 16 MiB, period 257 (fallback) | 1,912 | 1,912 | 1,816 |
| 8 MiB, period 17 + 32 changes | 1,061 | 291 | 963 |
| 8 MiB, period 64 + 16 changes | 1,036 | 258 | 937 |
| 8 MiB, fixed-width CSV records | 927 | 170 | 828 |

The byte-record inputs repeat the sequence of values 0 through p−1
modulo 256. Sparse longer records change one byte per selected position
after offset 4096. The CSV is an original generated set of repeating
64-byte timestamp/device/measurement records, padded with spaces and a
line ending. This is a structured synthetic workload, not a natural
log corpus. The prior last-byte, 37/38-change, deceptive-prefix,
random, mixed TAR, exact period-three and edited-BMP controls also
retained byte-identical old/new archives. All end-to-end timing ranges
overlap between product builds; standalone Zstd remains faster here.

The production memory benchmark had 216 exact-source records with
zero workload disk writes. Selected median codec-encode worker times:

| Input | Previous (ms) | Current (ms) |
| --- | ---: | ---: |
| Period 8 | 12.09 | 2.91 |
| Period 17 | 12.23 | 2.93 |
| Period 64 | 12.64 | 3.09 |
| Period 197 | 12.10 | 2.95 |
| Period 198 fallback | 13.25 | 13.25 |
| Period 256 | 28.10 | 6.00 |
| Period 257 fallback | 22.12 | 24.55 |
| Period 17 with changes | 12.19 | 4.15 |
| Period 64 with changes | 12.99 | 3.14 |
| Fixed-width CSV | 11.90 | 2.93 |

The eight improved memory-measured motif ranges do not overlap;
all retained controls overlap, including the higher period-257 and
deceptive-prefix medians. No native sustained timing claim is made.
The independent package fixture retains a deliberately longer
36-byte Zstandard control at its 512 KiB block size and admits all
six CPU-written methods. Actual Windows Python under Wine again
passed the version 1/6/9/10/11 and staged-member checks. Raw evidence
is retained locally in competitive-cpu/dec05-native-wide-pattern.

## Exact adjacent-block trial reuse

For immutable CPU chunk ranges, a previously completed Raw, Deflate or
Zstandard result is reusable when the next source block has identical
length and every byte matches. Bounded prefix/midpoint/tail comparisons
reject common near-duplicates before a full equality check. No hash
is accepted as equality, no work is shared between workers, and no
payload extent is shared on disk. Cheap fill, exact pattern and sparse
pattern results continue through their existing paths. In-place
variable-length batch compaction is unchanged.

The exact CPU Release candidate (SHA-256
931ba8d21506ca3ecc039c5ed4ed2fa5154c3f9fb916fd972f700c87340dcc85)
was compared to the committed wider-motif executable. Eight 64 MiB
inputs used one CPU worker and 8 MiB blocks at effort 5. They consist
of eight copies of one seeded opaque block, eight copies of the mixed
TAR padded to a block with the opaque data, uniform and period-four
controls, three near-duplicate layouts with one changing byte per
block (tail, middle and quarter), and entirely independent opaque
blocks. All 16 actual archives verified and restored with the prior
reader; all eight complete old/new archive SHA-256 pairs matched.

The production memory benchmark validated every original byte in 96
CPU records, with one warmup and five measured alternating runs per
build and zero workload disk writes. Median codec-encode worker time:

| 64 MiB input | Previous (ms) | Current (ms) |
| --- | ---: | ---: |
| Repeated opaque | 111.02 | 37.40 |
| Repeated mixed | 649.73 | 131.99 |
| Repeated fill | 25.59 | 23.27 |
| Repeated period four | 23.80 | 23.10 |
| Near-duplicate tail | 101.35 | 100.00 |
| Near-duplicate middle | 108.18 | 101.95 |
| Near-duplicate quarter | 105.64 | 105.29 |
| Unique opaque | 114.28 | 106.97 |

The two ordinary repeated-block improvements have nonoverlapping
ranges. All six control ranges overlap. The first trial reused all
block kinds and had a slower nonoverlapping period-four result; that
candidate was superseded rather than compromising the cheap paths.

A separate five-workload application comparison with standalone Zstd 1.6.0
validated 90 real archives. The product's complete bytes remained identical.

| 64 MiB input | FLZIP bytes | Zstd bytes | Previous/current/peer create median (ms) |
| --- | ---: | ---: | --- |
| Repeated opaque | 67,109,098 | 67,110,414 | 265.2 / 209.0 / 73.5 |
| Repeated mixed | 25,049,841 | 25,051,609 | 831.6 / 293.4 / 260.2 |
| Near-duplicate tail | 67,109,098 | 67,110,414 | 374.0 / 349.9 / 88.6 |
| Unique opaque | 67,109,096 | 67,110,414 | 275.0 / 330.6 / 86.8 |
| Repeated fill | 232 | 2,071 | 166.4 / 160.5 / 48.8 |

The repeated mixed workload's end-to-end median is much closer to
standalone Zstd than before. The peer still wins all these short
whole-process samples. Retain the higher unique-opaque candidate median;
its observed range overlaps the baseline, as do the other controls.
This is a computation-reuse improvement, not a new ratio or shared-block
format claim.

Hyperfine 2.0.0 also timed only `--version` on both executables with
one warmup and ten samples under the same persistent Wine server.
Median launch times were 94.72 ms for FlitzZip and 11.90 ms for Zstd.
The product linker import list contains 19 DLL entries, including
its C runtime and Windows archive/application interfaces, compared
with two for the standalone peer. This supports separating process
startup from codec work, but does not assign the difference to any
one library or predict native Windows performance. Raw samples,
commands, exact inputs and the first rejected candidate remain
locally in competitive-cpu/dec05-native-block-reuse.

Before considering any optional adapter-loading refactor, measure
native Windows process lifetime, CPU initialization and module loads
with [Windows Performance Recorder](https://learn.microsoft.com/en-us/windows-hardware/test/wpt/windows-performance-recorder)
and Windows Performance Analyzer on the intended Release assembly.
Compare a version-only command, warm and cold small Zstd operations,
the repeated mixed case and independent opaque inputs. Separate
loader, source admission, codec and publication costs; preserve all
dependency, source and transactional publication guarantees. Do not
change loader policy based on Wine-specific startup numbers.

### Rejected in-place batch reuse extension

The adjacent-block trial also considered the automatic CPU fallback's
variable-length small-file batch: an earlier Raw result retains exact
source bytes in the compacted output, whereas a compressed/fill result
does not. The prototype reused only an adjacent Raw result after full
equality. No forced-CPU batch policy, format or GPU code was changed.

An isolated in-memory probe compared 120 matched 8 MiB batches with
256 KiB or 1 MiB members, including duplicate, unique, near-duplicate,
mixed and compressible controls. All decoded bytes, payload sizes and
CRCs agreed. The 1 MiB duplicate case improved from 22.73 to 15.87 ms
and mixed cases from 20.68 to 16.80 ms and 20.77 to 18.42 ms, with
nonoverlapping observed ranges. All other probe ranges overlapped.

Actual automatic-CPU archive creation, verification and previous-reader
recovery covered 60 observations of 128-file trees with 256 KiB members
and mixed lengths, plus 36 observations of 64-file holdouts with
1 MiB members. Every complete old/new archive SHA-256 pair agreed.
Actual process timing ranges overlapped in all eight cases. In
particular the 128-file duplicate median was 375.7/380.6 ms,
unique 397.7/447.3 ms and mixed 426.6/359.7 ms. The larger duplicate
median was 386.0/362.3 ms, unique 395.8/416.6 ms and mixed
325.4/308.6 ms. These results do not establish a reliable application
gain and retain the unique-file losses.

Do not adopt this extension before native hardware measurements;
retain the existing in-place batch implementation and the new
independent test covering compacted raw, compressed, fill, near-duplicate
and unequal-length blocks at all efforts. Full raw samples and the
discarded prototype remain in the adjacent-block evidence directory.

### Empirical household-power holdout

On December 5 the [UCI dataset and CC BY 4.0 terms](https://archive.ics.uci.edu/dataset/235/individual+household+electric+power+consumption)
were rechecked. Credit Georges Hebrail and Alice Berard (2006),
*Individual Household Electric Power Consumption*, UCI Machine Learning
Repository, [DOI 10.24432/C58K54](https://doi.org/10.24432/C58K54),
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
The existing acquisition tool authenticated the complete official ZIP,
member CRC and SHA-256 before selecting the three disjoint literal-row
excerpts. Their total is 62,914,418 bytes. The selection, attribution and
exact pins are in [the corpus contract](../benchmarks/corpora.md).
No data payload is published.

Each excerpt was compressed at efforts 1 and 5 by the old native CPU
Release cross-build (`6965e2c`), the current production CPU cross-build
(`4eaf856`) and the official standalone Zstd 1.6.0 at levels 1 and 5.
The native CLI used forced CPU, one worker and its default block size;
the peer used one coding thread and a frame checksum. One warmup and
three alternating-order measured creates per lane used RAM-backed
paths and a persistent Wine server. All 72 readbacks passed source
SHA-256, including old-reader native verify/extraction. Every matched
old/new complete FLZIP archive was byte-identical.

| Excerpt | Effort | FLZIP bytes | Zstd bytes | Old/current/peer create median (ms) |
| --- | ---: | ---: | ---: | --- |
| First | 1 | 3,172,663 | 3,174,054 | 197.2 / 189.8 / 76.1 |
| First | 5 | 3,172,663 | 3,345,285 | 541.2 / 535.8 / 179.3 |
| Middle | 1 | 3,142,473 | 3,143,798 | 197.0 / 229.5 / 76.7 |
| Middle | 5 | 3,142,473 | 3,324,039 | 527.2 / 497.4 / 154.5 |
| Last | 1 | 3,229,057 | 3,230,222 | 203.5 / 200.4 / 83.3 |
| Last | 5 | 3,229,057 | 3,400,935 | 522.9 / 539.8 / 160.0 |

All six old/new timing ranges overlap; the higher middle-effort-one
and last-effort-five candidate medians are retained. The native effort
policy protects output size by retaining the smaller earlier complete
frame, while the peer's level 5 creates a larger frame than level 1 on
all three excerpts. Against the better peer level 1, native sizes are
only 0.036–0.044% smaller. Standalone Zstd wins overall elapsed time
in every row. This demonstrates the value and time cost of monotone
effort selection, not a broad compression-ratio win. Do not increase
effort merely to make an archive smaller on this workload: effort 1
already produced the same native bytes as effort 5.

The initial diagnostic wrapper using temporary-file capture and an
external timeout aborted twice before the first completed row.
The same native command succeeded directly; a fresh complete matrix
using direct subprocess timing and bounded pipe capture succeeded.
The aborted trials are retained separately, not treated as timing
samples. This is not evidence of a native Windows application failure.
The exact binary hashes, acquisition metadata, failed wrapper logs
and all raw measured/warmup records are retained locally under
competitive-cpu/dec05-household-power. Repeat on native Windows before
changing the codec trial policy. Never generalize from one time series.

### Exact adjacent CPU frame restoration

A separate CPU-only restoration candidate reuses the completed decoded
extent of the immediately previous block in the same worker range.
[RFC 8878, section 3.1](https://www.rfc-editor.org/rfc/rfc8878.html#section-3.1)
defines independent Zstandard frames. FlitzZip admits every block's
metadata before materializing its range. Equal native CPU Zstd kinds,
decoded lengths and complete encoded byte sequences therefore reproduce
the same output; the earlier frame has already passed the existing
frame-size, content-size and decode checks. Sampled equality is never
sufficient. Limit the comparison to frames at most half their decoded
extent, and retain the existing decode path for other methods,
mismatches and worker-range boundaries. The wire format, source CRC
and verified file publication do not change.

Win64 Release cross-builds at `91d4f29` and the candidate were compared
under persistent Wine. The standalone decoder probe first compressed
each input with product effort 5 and the default 8 MiB block size,
then used the same preallocated output in both lanes. It timed only
the production CPU decode, with full byte comparison after every
warmup and measurement. Three alternating process pairs, one warmup
and seven measured decodes per process, covered 576 readbacks.
The fixture based on the first 8 MiB of the pinned UCI household-power
excerpt deliberately repeats that same block eight times; the near
control changes one quarter-position byte in each later block.
The unique numeric control concatenates the three unmodified excerpts
without repetition or padding. These transformed controls are separate
from the earlier empirical study and retain its attribution.

| Input | CPU workers | Previous decode ms | Candidate decode ms |
| --- | ---: | ---: | ---: |
| Repeated mixed | 1 | 27.42 | 8.75 |
| Repeated mixed | 4 | 12.01 | 8.44 |
| Repeated numeric | 1 | 62.24 | 12.00 |
| Repeated numeric | 4 | 25.33 | 14.42 |
| Near numeric | 1 | 62.00 | 62.25 |
| Near numeric | 4 | 24.74 | 24.68 |
| Unique numeric | 1 | 60.43 | 59.02 |
| Unique numeric | 4 | 25.51 | 23.90 |
| Repeated opaque | 1 | 4.20 | 4.26 |
| Unique opaque | 1 | 4.27 | 4.52 |
| Repeated fill | 1 | 2.38 | 2.33 |
| Repeated four-byte motif | 1 | 4.09 | 4.31 |

The one-worker repeated mixed and both repeated numeric ranges do not
overlap; the four-worker mixed improvement and all control ranges
overlap. The larger control medians are retained above.

Actual application extraction covered 105 complete archive readbacks
from seven inputs at one worker, including official standalone
Zstd 1.6.0. Both native writer builds produced identical complete
archive SHA-256 for each input. Both readers restored the same native
archive into fresh directories; the peer restored its own level-five,
single-threaded, checksummed Zstd archive. Each create/verify setup
preceded timing, and all timed readbacks matched the original file SHA.
Values below are medians of four measured restores after one warmup.

| Input | Previous/current/peer extraction ms |
| --- | --- |
| Repeated mixed | 251.6 / 190.1 / 60.2 |
| Repeated numeric | 254.0 / 199.9 / 109.5 |
| Near numeric | 232.5 / 250.7 / 105.2 |
| Unique numeric | 220.2 / 243.3 / 100.3 |
| Repeated opaque | 191.9 / 202.0 / 43.4 |
| Unique opaque | 184.5 / 222.1 / 40.0 |
| Repeated four-byte motif | 165.6 / 165.3 / 41.6 |

Repeat the potentially adverse controls rather than discard the first
measurement. A separate eight-sample alternating application series
with one warmup per lane and six inputs passed another 108 full
readbacks. Previous/current medians were 203.7/221.9 ms for unique
opaque, 198.2/205.7 for repeated opaque, 210.5/192.6 for repeated mixed,
268.3/260.2 for near numeric, 256.1/255.2 for unique numeric and
237.8/186.0 for repeated numeric. All second-series ranges overlap;
no deterministic control regression was demonstrated. The first
repeated mixed ranges do not overlap. Standalone Zstd remains faster
end to end in every peer row. These RAM-backed cloud diagnostics do
not establish native Windows hardware timing. The improvement is
reuse of completed decode work, not a ratio or wire-format change.
Raw samples, source hashes, build/fixture commands and probe source
are retained in competitive-cpu/dec05-native-decode-reuse.

### Transfer ownership of contiguous raw CPU restore windows

The CPU extraction pipeline now transfers its already-read heap payload
into the completed decoded result when every block is raw, nonempty,
bounded, contiguous and exactly covers the decoded extent. The entire
entry has already passed the usual metadata admission. The new check
also requires equal encoded/decoded sizes and exact window-relative
offsets. Mixed, fill, pattern and compressed windows use the unchanged
decoder. Backend selection, CRC calculation, ordered consumption,
temporary-file publication and cancellation remain unchanged. The
payload remains value-initialized before the exact read, isolating
the copy-removal effect. A raw window avoids a second allocation of
its full decoded size; this is an ownership property, not a measured
process working-set reduction. Required-HIP dispatch is not changed.

The application comparison used the previous `c833bbc` CPU reader,
the candidate and (for two opaque inputs) official Zstd 1.6.0.
All 126 real file readbacks passed. Each old/new native writer
produced identical complete archive bytes. The independently parsed
native index confirms all three opaque inputs consist entirely of raw
blocks, while the mixed case alternates raw and native Zstd blocks.
The 192 MiB multi-window fixture concatenates three existing seeded
64 MiB opaque fixtures without changing bytes; it spans two default
128 MiB decode windows. The remaining controls retain their original
source identities. Timing used RAM-backed paths and one worker, with
one warmup and six alternating measured extracts per lane.

| Input | Previous/current whole process ms | Previous/current internal ms |
| --- | --- | --- |
| Unique opaque, 64 MiB | 198.3 / 166.2 | 87.7 / 63.6 |
| Repeated opaque, 64 MiB | 199.1 / 177.3 | 92.7 / 67.9 |
| Multi-window raw, 192 MiB | 378.2 / 309.9 | 260.4 / 200.7 |
| Mixed raw/Zstd, 64 MiB | 247.7 / 231.2 | 129.2 / 121.6 |
| Unique numeric | 258.3 / 238.7 | 142.4 / 132.3 |
| Repeated mixed | 186.2 / 198.9 | 88.5 / 100.0 |
| Repeated fill | 165.4 / 170.8 | 59.6 / 60.3 |
| Repeated four-byte motif | 161.5 / 170.6 | 60.6 / 62.2 |

The unique opaque internal ranges do not overlap; all other internal
and whole-process ranges overlap. The higher repeated mixed/fill/motif
medians remain in the record. Peer whole-process medians were 42.4 ms
for unique opaque and 70.5 ms for multi-window raw, still faster than
either product lane. The peer outputs were 67,110,414 and 201,331,214
bytes versus 67,109,096 and 201,327,114 native bytes respectively.

A separate 126-readback series alternated eight measured restores
after one warmup, using the same native archives in both lanes.
It also covered two workers/in-flight windows for 192 MiB and a
64-file unique-opaque tree. All source manifests and archive hashes
matched; no physical-storage throughput was inferred.

| Input/workers | Previous/current whole process ms | Previous/current internal ms |
| --- | --- | --- |
| Unique opaque / 1 | 221.0 / 188.0 | 100.8 / 65.2 |
| Multi-window raw / 1 | 392.2 / 295.0 | 270.1 / 189.6 |
| Multi-window raw / 2 | 308.8 / 272.5 | 190.1 / 153.5 |
| Mixed raw/Zstd / 1 | 262.5 / 276.9 | 139.4 / 160.7 |
| Repeated mixed / 1 | 198.1 / 200.6 | 89.1 / 93.2 |
| Unique numeric / 1 | 253.0 / 251.2 | 147.3 / 139.3 |
| 64-file opaque tree / 1 | 346.4 / 348.4 | 249.1 / 238.8 |

The two-worker multi-window internal ranges do not overlap. Other
ranges overlap, including the mixed-window loss, which reverses the
first series' mixed improvement. Keep the raw transfer because it
eliminates materialization for whole admitted windows and reproduces
the internal raw improvement across both series. Do not generalize
the small-file or mixed effects, and repeat on physical Windows
before making broad application-speed claims. The focused native
archive test covers raw windows, mixed/fill fallback, an empty file,
short tail, exact member selection, and both inline and queued
schedules. Raw evidence and reproduction scripts remain locally in
competitive-cpu/dec05-native-raw-window.

### Verify ordinary CPU blocks without a full decoded window

CPU verification of ordinary Raw, Fill, Deflate and Zstd blocks now
uses one maximum-block scratch allocation per worker range. Each
admitted compressed frame is decoded into that scratch and hashed
immediately. Raw bytes are hashed in place and fill runs retain the
existing logarithmic CRC calculation. An exact adjacent Zstd frame
match can reuse its already verified CRC without copying or decoding
output. All block span/metadata checks and complete frame checks
remain in effect; the independent CRCs are combined in decoded byte
order. Other methods retain the existing full decoder. No extraction
publication or archive format changes. Aggregate scratch stays below
the full decoded extent, since each range's largest compressed block
is no larger than its own decoded bytes.

The later [structured and LZMA2 readback checkpoint](#direct-structured-and-lzma2-cpu-readback)
extends this route to methods 14 and 15.

The `07e8ebe` baseline and candidate verified real native archives
from the same eight workloads used above; five included standalone
Zstd 1.6.0 checksummed frames. The initial series covered 203 verify
operations with one warmup and six measured alternating samples per
lane. All 21 setup creates had independent SHA-256 readback, and each
old/new complete native archive was byte-identical. The peer is
included at one worker only. The following are internal verify
and whole-process median milliseconds, not storage timings.

| Input / workers | Previous/current internal ms | Previous/current/peer whole process ms |
| --- | --- | --- |
| Repeated mixed / 1 | 71.9 / 35.1 | 171.9 / 142.4 / 58.2 |
| Repeated mixed / 4 | 74.2 / 38.9 | 180.7 / 140.5 / n/a |
| Repeated numeric / 1 | 71.5 / 32.0 | 173.4 / 136.1 / 101.4 |
| Repeated numeric / 4 | 69.3 / 39.9 | 175.6 / 147.1 / n/a |
| Near numeric / 1 | 155.7 / 102.1 | 267.5 / 211.3 / 105.5 |
| Unique numeric / 1 | 117.0 / 96.8 | 228.8 / 209.2 / 98.7 |
| Unique numeric / 4 | 89.3 / 55.4 | 201.7 / 166.1 / n/a |
| Mixed raw/Zstd / 1 | 107.4 / 83.8 | 210.8 / 187.9 / 72.4 |
| Mixed raw/Zstd / 4 | 81.4 / 51.0 | 186.6 / 160.6 / n/a |
| Unique opaque / 1 | 47.3 / 51.0 | 146.6 / 163.0 / n/a |
| Repeated fill / 1 | 2.1 / 2.3 | 104.3 / 106.3 / n/a |
| Repeated four-byte motif / 1 | 44.0 / 48.1 | 162.3 / 159.5 / n/a |

All nine compressed internal timing ranges do not overlap; the
raw/fill/pattern control ranges overlap. Keep their higher medians.
Standalone Zstd still wins whole-process verification.

A separate 112-operation confirmation used 56 verified creates
(with complete old/new SHA parity and prior-reader exact recovery
after each) and 56 verify calls on raw/fill/pattern and near-numeric
controls. Previous/current internal verified-create medians were
210.2/179.3 ms on repeated mixed, 269.0/244.6 on repeated numeric,
1224.9/1235.8 on unique numeric and 797.5/786.2 on mixed raw/Zstd.
The repeated numeric internal ranges do not overlap; the other
create ranges overlap. The raw/fill/pattern/near verification
medians were 52.3/51.7, 2.2/2.1, 44.3/48.7 and 153.1/106.5 ms.
Their ranges overlap; retain the second higher pattern median.
All source and complete archive checks passed.

#### Same-process independent Zstd library comparison

The official Win64 Zstd 1.6.0 package supplies an unmodified peer
DLL with SHA-256
`b6b5dde0f586616b7962ea53e47473e90f22ec800c991b23357593e9410059e0`.
Its license and package hash were verified alongside the previously
reviewed standalone CLI. The separate library diagnostic permission
does not replace or link this DLL into the product. The probe loaded
the peer under a separate filename and verified version 10600; the
FlitzZip core still uses the pinned product 1.5.7 DLL.

Both complete archives were produced by the actual CLI at effort/level
5, one worker/thread. The peer uses `--check`. The diagnostic
preloads source, native archive and peer frame, and parses the native
index before timing. The native helper verifies the admitted payload
and descriptors against the entry CRC. The peer uses its own streaming
decoder with the recommended output buffer, verifies the frame
checksum, checks complete input consumption and exact decoded extent.
Every process first independently compares both decoded byte streams
with the original; those comparisons are outside timing. Both timed
lanes allocate their own decoder and scratch and verify their
respective integrity checksum. IEEE CRC-32 and Zstd's frame checksum
are different format mechanisms. No timed file I/O, index reading,
process startup or output publication is represented here.

Three independent processes per workload, one warmup and nine
alternating measured verifications per lane, produced 300 successful
verification records. All source and archive SHA-256 values are
retained with the exact library identities and command vectors.

| Input | FLZIP verify ms | Zstd 1.6.0 verify ms |
| --- | ---: | ---: |
| Repeated mixed | 9.69 | 35.32 |
| Repeated numeric | 13.63 | 77.86 |
| Near numeric | 85.20 | 79.46 |
| Unique numeric | 80.45 | 72.51 |
| Mixed raw/Zstd | 54.09 | 45.01 |

The first two independent in-memory verification ranges do not
overlap (3.65x and 5.71x faster native median); the other three ranges
overlap and their peer medians are lower. This is a meaningful
repeated-data verification capability, not universal superior
compression or equal application speed. Repeat on physical Windows
and apply the same limits to any published comparison. Full raw
application/peer observations, source/complete archive identities
and both small diagnostic probe sources remain locally under
competitive-cpu/dec05-native-crc-window.

### Direct CRC composition for exact and sparse CPU motifs

The ordinary CPU verifier now computes an exact motif's logical CRC
by combining repeated sequence checksums and the final partial
motif. Sparse patterns use the same CRC composition for runs between
their sorted corrections, preserving each original motif phase and
hashing every replacement byte in its logical position. The sparse
shortcut is admitted only for the ordinary version-five sparse kind
when its encoded length is strictly below the same conservative
frame-size floor used by the CPU writer. At the maximum 16 MiB block
extent this bounds the payload below 390 bytes. Larger sparse,
long-sparse and other legacy methods continue through the unchanged
complete decoder. Both paths use the existing full metadata parser.
An independent bitwise IEEE CRC oracle exercises unequal motif sizes,
prefix seeds, partial repetitions and tails. A hand-formed valid
8 MiB sparse block also exercises adjacent and final-byte corrections.
The wire encoding and extraction path are unchanged.

The previous `fe3c123` and candidate CPU applications verified native
archives of eleven inputs, including six peer Zstd 1.6.0 comparisons
with checksummed frames. One warmup and six alternating measured
verifies per lane covered 196 operations. All 28 setup creates
were independently recovered byte for byte; old/new complete native
archives matched exactly. The following are internal verification
and whole-process median milliseconds under persistent Wine.

| Input | Previous/current internal ms | Previous/current/peer whole process ms |
| --- | --- | --- |
| Period three | 26.88 / 2.19 | 133.5 / 102.9 / 46.1 |
| Fixed-record CSV | 7.28 / 2.17 | 110.3 / 109.8 / 16.9 |
| 37 sparse corrections | 8.17 / 2.53 | 121.0 / 108.3 / 17.4 |
| Flat-color BMP | 51.28 / 22.91 | 155.1 / 129.1 / 58.3 |
| Edited-color BMP | 49.39 / 22.32 | 162.4 / 126.0 / 29.6 |
| Repeated four-byte motif | 45.10 / 2.24 | 152.6 / 107.6 / 27.2 |
| Over-budget 38 corrections | 18.67 / 18.77 | 128.5 / 130.1 / n/a |
| Repeated fill | 2.09 / 2.72 | 102.2 / 111.6 / n/a |
| Unique opaque | 48.26 / 47.39 | 156.5 / 155.4 / n/a |
| Repeated mixed | 33.08 / 32.69 | 137.5 / 138.4 / n/a |
| Unique numeric | 103.67 / 98.32 | 208.3 / 209.1 / n/a |

All six motif internal ranges do not overlap; all five control
ranges overlap. Retain the higher fill and over-budget medians.
A separate 98-operation confirmation included an independently
inspected four-block, 32 MiB mixed Pattern/Zstd/Sparse/Raw fixture
(methods 3/8/7/0) and seven exact setup readbacks. Internal verify
medians previous/current were 49.02/32.34 ms at one worker and
59.92/42.41 at four. The one-worker ranges do not overlap.
The other control medians were 2.21/2.41 ms for fill, 44.49/43.16
for opaque, 96.87/92.88 for unique numeric, 32.55/33.11 for repeated
mixed and 16.87/17.14 for over-budget sparse; ranges overlap.
Every recorded operation passed. Standalone Zstd still wins the
whole-process comparisons, which include unequal process startup.

The same process-local, independently checked peer DLL protocol
described above was repeated on the six motif inputs. Eighteen
processes each performed exact initial byte comparisons and 20
checksummed verifications (360 records). Both formats used their
actual complete archive bytes at product effort/peer level 5.
Native index loading and both input reads were outside timing.

| Input | Native/Zstd archive bytes | Native/Zstd verify ms |
| --- | --- | --- |
| Period three | 184 / 3,122 | 0.0210 / 27.0127 |
| Fixed-record CSV | 170 / 828 | 0.0022 / 1.7266 |
| 37 sparse corrections | 299 / 815 | 0.0684 / 1.9534 |
| Flat-color BMP | 1,048 / 4,717 | 9.9109 / 40.0727 |
| Edited-color BMP | 1,190 / 4,787 | 10.2177 / 14.1649 |
| Repeated four-byte motif | 267 / 6,251 | 0.0097 / 9.9826 |

Five verification ranges do not overlap; the edited BMP ranges
overlap. The very short motif timings are diagnostic absolute
measurements, not stable universal speed multipliers. This is a
format-specific integrity-check advantage: FlitzZip's exact motif
and sparse correction representations permit verification without
reconstructing all logical bytes. It is not a claim that native
hardware extraction or ordinary compressor throughput is faster.
Raw data, both probe sources, complete binary/archive identities
and all control observations remain locally in
competitive-cpu/dec05-native-pattern-crc.

### Explicit larger exact-file deduplication cache

The existing opt-in CPU FLZIP writer keeps its 24 MiB retained cache,
8 MiB per-file limit and 1,024 candidates by default. The new
`--deduplicate-cache-mib` accepts integral 24–384 MiB values, only
with `--deduplicate` and forced CPU native creation. The per-file
limit is one third of the retained budget and still requires one
complete input chunk. The host planner includes the retained budget
plus one maximum-size source snapshot in its existing admission
calculation. Verification's pointer-only shared-extent cache can
recognize the larger valid writer extents without retaining decoded
bytes. The wire version and exact source-byte comparison do not
change. Older readers can restore the shared extents.

The 256 MiB snapshot fixture consists of four 64 MiB files: a seeded
opaque original, a copy with one quarter-position byte changed, and
an exact repeat of each. The four-file unique control uses different
previously generated opaque files of the same length. The prior
`b1214b2` and current default deduplication writers and current
192 MiB-cache writer ran one warmup and three alternating measured
verified creates per lane. All 24 actual archives were recovered
by the prior reader and four selected recoveries passed. Old and
current default archive SHA-256 are identical in every row. The
unique control also has identical complete bytes with the expanded
cache; the repeat/near tree shares exactly two 64 MiB payloads.

| Input | Previous/current default/expanded bytes | Previous/current default/expanded verified create ms |
| --- | --- | --- |
| Repeat/near snapshots | 268,436,355 / 268,436,355 / 134,218,627 | 913 / 900 / 622 |
| Unique snapshots | 268,436,376 / 268,436,376 / 268,436,376 | 817 / 784 / 890 |

The larger cache halves this repeated backup and lowers its verified
create time. The unique control's larger-cache median is higher and
its range overlaps the old default. This is an explicit memory/time
tradeoff, not a new default for ordinary data. The default policy
has not changed. Four real CLI invalid/missing-flag cases rejected
before archive creation; the native unit suite also exercises
cache limits, eviction, a 9 MiB exact/near set and both full and
selected recovery.

A maximum-bound holdout used two identical 128 MiB opaque files,
one complete default input chunk each. With an explicit 384 MiB
retained budget, the native archive was 134,218,482 bytes versus
268,436,210 with the default. Both were fully restored by the prior
reader; current verification and selected recovery also passed.
This is a size and correctness observation, not a speed trial.

Four independent peer archives of the same four-file repeat/near
tree were created and recovered byte for byte. The deterministic
USTAR stream retained every source name and byte for Zstd; the
7-Zip runs archived the tree directly with a solid LZMA2 archive.
Each peer used level 5 and one coding thread. The long-window and
dictionary variants are explicitly stronger tuned comparisons, not
the defaults. This is a complete-size comparison across different
container formats; peer single create samples are retained locally,
not used as matched application-speed claims.

| Archive policy | Complete bytes |
| --- | ---: |
| FLZIP default deduplication | 268,436,355 |
| FLZIP 192 MiB exact reuse | 134,218,627 |
| Zstd 1.6.0 default, checksummed USTAR | 268,444,193 |
| Zstd 1.6.0 `--long=27`, checksummed USTAR | 67,133,106 |
| 7-Zip 26.06 level-five solid | 268,452,314 |
| 7-Zip 26.06 level-five solid, `-md=128m` | 67,142,847 |

The explicit native cache beats both default-size peer archives
on exact repeats without changing the wire format. Both enlarged
peer dictionaries find similarities between the near files and
beat exact native reuse in this fixture. FlitzZip does not claim
delta compression or cross-file similarity references. An eventual
new partial-reference or delta format requires its own versioned
reader, full old-reader/migration strategy and native performance
qualification; do not introduce a speculative wire change into this
CPU release checkpoint. Full raw commands, exact source manifests,
binary/archive identities and successful peer/readback observations
remain locally in competitive-cpu/dec05-large-dedup-cache.

### Retain the exact-file snapshot through CPU encoding

An eligible CPU deduplication miss previously copied the entire source
vector into the owned encoder to keep the original snapshot available
for the cache. The retained-snapshot entry point uses the same CPU
block worker and dense payload assembly with the caller's original
vector. Only an all-raw result moves that allocation into the ordinary
owned payload; after synchronous publication of the chunk, the cache
reclaims it. Other results leave the original source available.
The encoded bytes, descriptors, independently computed source CRC,
cache eligibility and retention limits remain unchanged. Contradictory
forced-CPU/required-HIP options still fail before writing. No GPU
codec or ordinary non-deduplicating writer is changed.

The first prototype borrowed a separate raw span through the archive
writer, with 60 complete readbacks, 56 confirmation readbacks and
288 isolated records. Although the prototype removed the same
copy, it introduced a second general writer payload representation.
The simpler allocation-transfer version replaces it and repeats
the measurements; only that version is shipped.

The final transfer comparison used the prior published writer,
one worker, native effort five and verified creation, alternating
order with one warmup and four recorded pairs per fixture. Every
one of the 60 archives was independently restored by the prior
reader with a complete SHA-256 tree comparison. All corresponding
complete old/new archive hashes agree.

| Tree | Prior median (s) | Transfer median (s) |
| --- | ---: | ---: |
| 256 MiB opaque repeat/near, 192 MiB cache | 0.835 | 0.693 |
| 256 MiB opaque unique, 192 MiB cache | 1.648 | 1.238 |
| Compressed repeat, 192 MiB cache | 1.966 | 1.967 |
| Compressed unique, 192 MiB cache | 3.168 | 3.179 |
| Small opaque duplicates, default cache | 0.280 | 0.282 |
| Small opaque unique, default cache | 0.598 | 0.581 |

All six wall-time and internal timing ranges overlap. Large opaque
results are favorable but the unique control contains high-variance
prior samples; the slightly higher compressed and small-duplicate
medians are retained. The data does not establish a universal
application speed improvement.

A separate same-process comparison retains the input snapshot before
timing each operation, excludes the fixture read, and compares the
old by-value call against the new retained-vector call. It checks
the complete payload, original source CRC, unchanged retained input
or transferred pointer identity, and independently decoded bytes
for every result. Three processes per fixture produced 288 records;
the first pair in each process is excluded from the medians.

| Input | Prior (ms) | Transfer (ms) |
| --- | ---: | ---: |
| Unique opaque | 129.78 | 107.74 |
| Repeated opaque | 59.17 | 37.18 |
| Repeated mixed | 140.69 | 117.15 |
| Repeated fill | 43.48 | 21.53 |
| Repeated four-byte record | 44.93 | 22.40 |
| Repeated numeric | 206.05 | 181.69 |
| Near numeric | 1269.84 | 1210.04 |
| Unique numeric | 1158.62 | 1105.28 |

All eight medians favor the transfer, with non-overlapping ranges
for repeated opaque, mixed, fill and four-byte record inputs.
The overlap on the other inputs and the application controls remains
visible in the raw observations. Removing the input allocation
and copy is an ownership property, not a measured process peak
memory claim. The existing conservative memory admission is retained.
Raw probes, complete archive identities, manifests, commands and the
discarded prototype are retained locally in
competitive-cpu/dec05-retained-snapshot-encode.

### Rejected uninitialized payload read allocation

A narrow allocation experiment removed value initialization from
the owned payload window before an exact archive stream read.
All bytes are overwritten or a short read throws before ownership
can escape. The candidate passed 105 focused tests, plus all 224
actual application operations (112 verifications and 112 independent
complete restores). The paired operations use the same prior-created
archive, with six recorded pairs after one warmup.

However, avoiding the initial zeroing did not establish a broad
benefit. The 192 MiB two-worker/two-window raw control is a clear
regression; both 64 MiB unique opaque and the ordinary mixed and
numeric controls also have higher internal medians.

| Input and operation | Prior internal (ms) | Candidate internal (ms) |
| --- | ---: | ---: |
| Unique opaque verify | 46.0 | 56.6 |
| Unique opaque restore | 68.2 | 80.5 |
| 192 MiB queued raw verify | 98.7 | 218.4 |
| 192 MiB queued raw restore | 191.3 | 421.9 |
| Mixed Raw/Zstd verify | 98.0 | 99.6 |
| Unique numeric verify, four workers | 57.6 | 59.8 |
| Repeated mixed restore | 114.0 | 105.4 |
| Small opaque file-tree restore | 253.8 | 296.3 |

The queued verification ranges do not overlap
(93.2–104.9 ms versus 210.6–237.5 ms). The other listed conditions
have overlapping ranges. The initial allocation can affect page
residency and read behavior; these Wine/RAM measurements do not
establish the underlying native mechanism. Do not claim that
removing a redundant-looking initialization is inherently faster.
The existing value initialization is retained. Exact commands,
archive identities, manifests, samples and the temporary patch
remain locally in competitive-cpu/dec05-payload-read-trial.

### Parallel independent source checksums within the admitted CPU budget

The owned CPU encoder previously checksummed its complete input
serially before running the bounded parallel codec workers. It now
uses the existing independent IEEE CRC range routine, capped by
the exact codec worker ceiling (requested workers, block count,
and the four-worker CPU encode bound). The CRC routine admits
at least 8 MiB per task, joins every checksum task before codec work,
and combines finalized CRCs in byte order. Small inputs and one
worker still use the serial checksum. The source CRC remains
independent of codec decisions, including exact adjacent trial
reuse and the retained-source cache. There is no simultaneous
checksum/codec worker oversubscription or wire change.

The initial application comparison used one or four workers,
one in-flight window, effort five, alternating order and four
recorded pairs after one warmup. All 190 creates and independent
prior-reader restores passed complete SHA-256 comparisons; every
paired complete archive hash matched. The four-worker medians:

| Input | Prior internal (ms) | Candidate internal (ms) |
| --- | ---: | ---: |
| Unique opaque | 145.3 | 131.5 |
| Repeated opaque | 116.1 | 107.5 |
| Repeated mixed | 219.7 | 220.8 |
| Repeated numeric | 308.6 | 285.0 |
| Near numeric | 525.9 | 451.4 |
| Unique numeric | 419.6 | 407.9 |
| Mixed Raw/Zstd | 312.8 | 271.0 |
| Repeated fill | 67.7 | 48.3 |
| Repeated four-byte record | 60.4 | 49.2 |

Only the fill and four-byte-record internal ranges are disjoint.
The other conditions overlap; retain the adverse repeated-mixed
median, opaque wall-time overlap and the one-worker control
variation. The final version additionally caps the checksum lanes
by the actual block count, and adds a 32 MiB-plus-tail test with
exact, near and fill blocks. Both owned and retained-snapshot
encodes must match the independent serial source CRC and restore
every byte at one, two and four workers.

The final production RAM-only benchmark used exact preloaded
SHA-256-identified inputs, one or four workers and one in-flight
window. All 160 runs validate every decoded byte and report
identical complete archive sizes. This table reports the four-worker
codec encode phase, including source checksum but excluding corpus
loading, from four recorded pairs after one warmup.

| Input | Prior (ms) | Final (ms) |
| --- | ---: | ---: |
| Unique opaque | 77.5 | 65.5 |
| Repeated opaque | 55.7 | 41.2 |
| Repeated mixed | 152.4 | 153.7 |
| Repeated fill | 25.6 | 14.6 |
| Repeated four-byte record | 27.4 | 15.8 |
| Repeated numeric | 243.3 | 238.8 |
| Near numeric | 441.8 | 403.2 |
| Unique numeric | 381.4 | 384.4 |

The opaque-repeat, fill and record ranges are disjoint; all other
ranges, including every one-worker control, overlap. Retain the
higher repeated-mixed and unique-numeric medians. These are
bounded cloud diagnostics, not sustained native-machine throughput
claims. The final focused suite passed 106 tests. Exact application
commands, archive identities, source manifests, full phase samples
and test/build logs remain locally in
competitive-cpu/dec05-parallel-source-crc.

### Streaming exact-file reuse beyond the snapshot cache

The native archive index already represents an entire earlier physical
extent under another independently recoverable name. The new explicit
`--deduplicate-streaming` option extends that existing representation
beyond the RAM snapshot eligibility, including files exceeding one
input chunk. It introduces no new block method or archive version.

The operation admits a fixed 1,024-entry catalog of file sizes, three
64-byte sample CRCs, source CRCs and earlier index positions. A normal
sample miss goes straight to encoding; a matching sample triggers an
independent complete source CRC. Even a full CRC match is only a hint.
The writer flushes its private output, reads the candidate's already
written extent and compares every decoded block against the current
source. Only complete byte equality shares the earlier payload.
A nonmatch rewinds the input and encodes normally. The source lock is
held during the comparison, not retained in the catalog after creation.
The extra comparison holds at most one admitted native block in each
of the encoded, decoded and source buffers, within the existing
three-buffer pipeline envelope; the fixed catalog is separately
included in memory admission. Speculative reads check cancellation
without counting bytes twice. No original source data is retained in
the streaming catalog.

The verification cache also recognizes larger identical shared
extents without retaining their source bytes. It keeps the existing
maximum descriptor comparison count (32,768), and still requires
matching complete descriptors, extent and expected CRC. Ordinary
archives with no possible shared extent do not use that cache.

This is deliberately not a new delta, content-defined chunking or
cross-archive backup repository. The upstream
[Zstd 1.6.0 command reference](https://github.com/meta/zstd/blob/v1.6.0/programs/zstd.1.md)
describes configurable long-distance windows and their memory
tradeoff; the
[Borg documentation](https://borgbackup.readthedocs.io/en/stable/)
and [restic backup guide](https://restic.readthedocs.io/en/stable/040_backup.html)
describe different repository-based deduplication designs. Exact
whole-file matching is not a unique invention. FlitzZip's practical
distinction here is bounded, independently recoverable named
extents in one self-contained, backward-compatible archive.

The candidate and its prior published writer were compared on a
144 MiB-per-file opaque repeat/near tree (432 MiB total), an
independent 288 MiB unique tree, two 256 MiB compressed trees and
small default-cache controls. The near file changes one byte outside
all three samples, so the full checksum shortlist must distinguish
it from the exact copy. All 72 actual verified creates were restored
with the prior published reader and independently compared by
complete SHA-256 manifests. A separate 144 MiB selected restore
passed with that reader as well. One warmup and three recorded
rounds alternate creation order.

| Tree | Default bytes | Streaming bytes | Default median (s) | Streaming median (s) |
| --- | ---: | ---: | ---: | ---: |
| 432 MiB opaque repeat/near | 452,986,077 | 301,991,133 | 1.457 | 1.388 |
| 288 MiB opaque unique | 301,990,741 | 301,990,741 | 1.329 | 1.039 |
| Compressed repeat | 42,973,969 | 21,487,454 | 3.278 | 2.129 |
| Compressed unique | 45,338,383 | 45,338,383 | 3.103 | 3.036 |
| Small opaque duplicates | 1,053,981 | 1,053,981 | 0.300 | 0.332 |
| Small opaque unique | 67,114,074 | 67,114,074 | 0.558 | 0.560 |

The prior/current default-mode complete hashes match on every
fixture. All streaming control hashes also match. Only the
compressed-repeat timing ranges are disjoint; the raw repeat/near
size reduction is proven while its elapsed-time ranges overlap.
Keep the higher small-duplicate and unique control medians in the
record; the explicit option may require more source and archive
reads for near data. Native SSD/HDD timing and power/memory
qualification are not inferred from the Wine/RAM observations.
The focused suite passed 108 tests, including catalog eviction,
mixed multi-chunk exact/near sources and full/selected readback.
The packaged CPU matrix adds a real Windows 9 MiB repeat/near
fixture beyond the default cache and explicit option refusals.

The current official peer tools independently restored the same
144 MiB repeat/near tree. Zstd 1.6.0 uses a deterministic named USTAR
stream, level five, one coding thread and a frame checksum. 7-Zip
26.06 uses a solid LZMA2 archive, level five and one coding thread.
The tuned windows are explicit comparison lanes, not defaults.

| Archive policy | Complete bytes |
| --- | ---: |
| FLZIP default exact cache | 452,986,077 |
| FLZIP streaming exact reuse | 301,991,133 |
| Zstd 1.6.0 default | 452,997,282 |
| Zstd 1.6.0 `--long=27` | 452,997,282 |
| Zstd 1.6.0 `--long=28` | 151,031,827 |
| 7-Zip 26.06 level-five solid | 453,013,105 |
| 7-Zip 26.06 level-five solid, `-md=128m` | 453,013,105 |

Streaming reuse saves one complete 144 MiB native extent, about
33% versus the default peers and the 128 MiB-window peers.
The larger 256 MiB Zstd window matches both near and exact data
and produces a substantially smaller archive than exact native
reuse. All peer readbacks, including the larger decoder-window
admission, matched. These are whole-container size comparisons,
not matched speed claims; the peer single-run times and complete
TAR/archive hashes are retained in raw evidence.

A separate distant-repeat holdout replaces the middle 144 MiB
near file with independently generated opaque bytes. The repeated
file begins 288 MiB after its original, rather than having an
adjacent near match. Eight more native verified creates and
prior-reader complete restores pass. The two added peer
archives also recover the exact named input manifest.

| Archive policy | Complete bytes |
| --- | ---: |
| FLZIP default exact cache | 452,986,090 |
| FLZIP streaming exact reuse | 301,991,146 |
| Zstd 1.6.0 `--long=28` | 452,997,282 |
| Zstd 1.6.0 `--long=29` | 302,014,575 |

The streaming native median is 1.361 s versus its default
1.573 s, with overlapping ranges. It saves about 33% over
the 256 MiB peer window and is essentially equal in complete
size to a 512 MiB peer window. The native proof has no
distance-dependent source-content cache; the fixed hint table and
bounded block comparison are structural resource properties,
not measured process peak-memory or physical I/O claims.
This holdout illustrates why exact whole-file reuse and solid
long-distance compression are complementary. Near and partial
references need a separate versioned representation; they are
not implemented by this option.

Full source manifests, binary/complete archive identities, native
and peer commands, timing records and readback/build/test logs
remain locally in competitive-cpu/dec05-streaming-dedup.

#### Selective recovery on the distant holdout

The 301,991,146-byte native archive and 302,014,575-byte Zstd
512 MiB-window USTAR archive represent the same complete 432 MiB
tree. Both were prepared before timing. Each lane restores either
the last 144 MiB member or the entire tree. The native CLI
independently verifies and publishes each selected file from
its indexed extent. The peer uses the official Windows Zstd
decoder into a Python buffered USTAR iterator, writing only the
requested members and draining the frame to successful checksum
completion. Both destinations undergo exact SHA-256 tree comparison
outside the timers. This measures two real recovery workflows;
the Python/Wine pipe and direct native staged writes are different,
so the results are not an isolated Zstd codec or equal-durability
comparison.

| Recovery | Native median (s) | Zstd/USTAR median (s) |
| --- | ---: | ---: |
| Selected last member | 0.302 | 1.783 |
| Full tree | 0.636 | 2.193 |

All 28 readbacks pass, with six recorded pairs after one warmup.
Selected ranges are 0.273–0.601 s and 1.666–2.029 s; full ranges
are 0.558–0.856 s and 2.074–2.893 s. The indexed native format
can read only the selected physical extent whereas the solid
Zstd stream traverses its preceding input. Repeat on native
Windows with a matched TAR implementation and physical disks
before publishing general product-speed claims.

The complete current cross-build's 83 selected C++ test objects
were rebuilt from the exact published product sources. A separate
correctness-only run reported 1,236 tests with 21 failures; the
same 21 test names failed in the 1,225-test matched Wine/SDK
baseline, with no added or removed failure names. This is not a
passing native Windows release gate. The actual hosted CPU package
validation is required independently. Complete logs, failure-name
comparison and selected-recovery commands are retained locally
with the streaming reuse evidence.

### Parallel CPU restore and contiguous raw checksums

Owned CPU output previously used a serial CRC after its materialization
workers had joined. Restoration can now use the existing bounded
independent checksum routine within the admitted worker and actual
block count. It still hashes the actual completed bytes, joins all
checksum tasks before returning ownership, and retains the original
serial path for one worker or one block. The raw payload-transfer
path uses the same rule. Contiguous all-raw verification also uses
the independent range routine; the mixed Raw/Fill and motif
verification paths are unchanged. The established GPU host
checksum policy remains exactly as before. No wire change.

The first and final candidate series use the same prior-created
archives, alternating lane order. All 428 application operations
(214 verifications and 214 independent complete restores) pass.
The initial study records six pairs after warmup; the final
confirmation records four. Representative internal medians:

| Input and workers | Prior (ms) | Candidate (ms) |
| --- | ---: | ---: |
| Unique opaque verify, four | 55.3 | 45.8 |
| Unique opaque restore, four | 80.8 | 70.1 |
| Repeated opaque restore, four | 123.3 | 77.0 |
| Mixed Raw/Zstd restore, four | 98.7 | 82.9 |
| Unique numeric restore, four | 94.3 | 90.6 |
| Unique opaque restore, one | 81.9 | 107.4 |
| 192 MiB queued raw restore, two | 157.2 | 159.8 |
| Confirmation unique opaque restore, four | 75.5 | 63.0 |
| Confirmation repeated fill restore, four | 55.9 | 42.1 |
| Confirmation unique opaque restore, one | 88.2 | 91.5 |

The initial four-worker unique raw verify/restore and confirmed
four-worker raw/fill restores have non-overlapping ranges.
Other application ranges overlap, including the initial higher
one-worker raw and queued medians. No control is discarded.

Across the first and final RAM-only series, 320 exact preloaded
source runs validate every decoded byte. The final four-worker
extract phase shows these medians:

| Input | Prior (ms) | Final (ms) |
| --- | ---: | ---: |
| Unique opaque | 34.2 | 22.1 |
| Repeated opaque | 32.1 | 21.1 |
| Repeated mixed | 39.3 | 24.3 |
| Repeated fill | 30.5 | 20.1 |
| Repeated four-byte record | 38.9 | 18.9 |
| Repeated numeric | 42.7 | 39.3 |
| Near numeric | 48.8 | 42.1 |
| Unique numeric | 56.8 | 54.9 |

Five four-worker ranges are disjoint. The initial one-worker
fill RAM range was adverse; it overlaps in the final version.
The final one-worker unique opaque RAM result is adverse
(45.3 versus 53.9 ms, disjoint), and repeated opaque has an
adverse median with overlapping ranges. These whole-process
observations remain in the evidence.

To isolate those controls, a separate same-process probe uses
the exact same preloaded encoded blocks and ordinary CPU
dispatch. It compares a reproduction of the prior heap-owned
materialize/serial-CRC path against the final production owned
decoder, including output allocation, and compares the actual
decoded bytes and serial source CRC after every timed sample.
Three processes per input/worker geometry produce 672 checks;
the first pair per process is omitted.

| Input | One worker prior/final (ms) | Four workers prior/final (ms) |
| --- | ---: | ---: |
| Unique opaque | 41.97 / 42.10 | 29.70 / 18.35 |
| Repeated opaque | 41.65 / 41.55 | 32.14 / 20.61 |
| Repeated mixed | 45.54 / 46.64 | 41.30 / 28.65 |
| Repeated fill | 38.26 / 38.01 | 30.96 / 19.20 |
| Repeated record | 38.22 / 38.08 | 30.12 / 19.08 |
| Repeated numeric | 49.30 / 49.47 | 44.54 / 34.66 |
| Near numeric | 105.02 / 104.37 | 54.56 / 42.90 |
| Unique numeric | 98.56 / 98.50 | 56.23 / 49.69 |

All same-process timing ranges overlap (including every one-worker
control); all four-worker medians improve. The isolated one-worker
raw results do not reproduce the RAM-process loss. The focused
108-test suite passes, and the preceding streaming feature's
[native Windows package run](https://github.com/strmt7/FlitzZip/actions/runs/47517110673)
passed. These are diagnostics, not sustained native-machine
claims. Full paired samples, build/test logs, independent manifests
and the direct probe are retained locally in
competitive-cpu/dec05-parallel-restore-crc.

### Recycle completed source allocations without extending compressed lifetimes

A sequential forced-CPU multi-window source can reuse the
ordinary owned encoder's all-raw payload allocation after the
synchronous archive write, for the next source read. The first
allocation retains the previous value initialization; subsequent
reads overwrite already admitted storage. Compressed results
release their original source before writing just as before.
Only the explicit CPU, one-in-flight, multi-window route retains
an allocation; queued and single-window operations are unchanged.
The streaming exact-file checksum and comparison passes likewise
reuse one bounded source buffer within each pass. No bytes are
borrowed beyond their owner, and the existing memory reserve
still covers the maximum source window.

The first prototype retained all source allocations through
encoding and writing. All 150 verified creations and independent
prior-reader restores matched complete hashes, and the streaming
raw snapshot internal median improved 0.752 to 0.685 s with
disjoint ranges. However, the large mixed median rose from
1.046 to 1.233 s (overlapping ranges), and retaining a compressed
source through publication was unnecessarily complex. Replace
that broader prototype with the simpler all-raw ownership
recovery through the existing ordinary encoder.

The final comparison repeats all 15 fixture/schedule conditions
with one warmup and four recorded pairs. All 150 verified
creations and prior-reader SHA-256 tree restores pass, and every
complete old/new archive hash matches. Representative internal
medians (seconds):

| Input and schedule | Prior | Final |
| --- | ---: | ---: |
| 192 MiB raw, one worker/one window | 0.565 | 0.527 |
| 192 MiB raw, four workers/one window | 0.402 | 0.388 |
| 192 MiB raw, two workers/two windows | 0.430 | 0.440 |
| Large mixed, one worker/one window | 1.088 | 1.116 |
| Large mixed, two workers/two windows | 1.138 | 1.112 |
| Large numeric, one worker/one window | 3.129 | 3.220 |
| Large numeric, four workers/one window | 1.287 | 1.296 |
| Large exact motifs | 0.173 | 0.170 |
| Streaming opaque repeat/near tree | 0.825 | 0.769 |
| Streaming compressed repeat tree | 2.124 | 1.994 |
| Streaming compressed unique tree | 2.915 | 3.034 |
| Small in-memory duplicate tree | 0.177 | 0.189 |

The final compressed-repeat ranges are disjoint; all other
final ranges overlap. The raw-window allocation reuse and
streaming buffer retention have favorable medians without
changing any complete bytes. Retain the higher numeric,
compressed-unique, queued raw and small duplicate medians,
rather than infer an across-the-board gain. The strengthened
inline/queued unit test requires Raw, Fill and Zstd windows
plus the short tail to produce identical complete archives
and recovered bytes. All 108 focused tests pass.
Full paired samples, source/archive identities, test/build logs
and the discarded broader prototype remain locally in
competitive-cpu/dec05-source-recycle.

### Empirical streaming snapshot holdout

The existing reviewed UCI household-power excerpts were rehashed
against the acquisition manifest (three literal complete-row
excerpts, 62,914,418 bytes). Credit Georges Hebrail and Alice
Berard (2006), *Individual Household Electric Power Consumption*,
UCI Machine Learning Repository,
[DOI 10.24432/C58K54](https://doi.org/10.24432/C58K54),
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
The repeated tree copies the first excerpt under two separate
names, with the unmodified middle excerpt between them. The
unique tree instead uses the unmodified last excerpt. These
are named snapshot copies, not representative independent
datasets or newly licensed payloads. No source data is published.

All 48 verified native creations (default 24 MiB cache, streaming
and explicit 64 MiB cache, efforts one/five) were independently
restored by the prior reader and fully SHA-256 compared. The
eight Zstd 1.6.0 USTAR peers at levels one/five, default and
`--long=27`, also recovered the complete named manifests. Native
streaming and enlarged RAM-cache archive hashes match at every
effort and source tree; all three native unique-policy hashes agree.

| Tree / policy | Effort one bytes | Effort five bytes |
| --- | ---: | ---: |
| Repeat FLZIP default | 9,487,814 | 9,487,814 |
| Repeat FLZIP streaming / RAM64 | 6,315,292 | 6,315,292 |
| Repeat Zstd default | 9,488,236 | 10,016,317 |
| Repeat Zstd long27 | 6,363,758 | 6,682,882 |
| Unique FLZIP, all policies | 9,544,209 | 9,544,209 |
| Unique Zstd default | 9,546,272 | 10,071,272 |
| Unique Zstd long27 | 9,614,179 | 10,086,910 |

On the repeated text tree native exact reuse saves about 33%
against the default archive and is about 0.76% smaller than
the best tested tuned peer. The unique native advantage against
the best peer is only about 0.022%; it is not a broad ratio win.

| Tree / effort | Default verified (s) | Streaming verified (s) | RAM64 verified (s) |
| --- | ---: | ---: | ---: |
| Repeat one | 0.446 | 0.405 | 0.366 |
| Repeat five | 1.395 | 1.088 | 1.035 |
| Unique one | 0.482 | 0.455 | 0.481 |
| Unique five | 1.445 | 1.568 | 1.479 |

One warmup and three recorded native rounds alternate lanes.
Repeat effort-five streaming and RAM64 ranges are disjoint
from default; streaming at effort one overlaps default; the
RAM64 range is lower. Unique controls overlap, including the
higher streaming effort-five median. RAM64 retains eligible
full snapshots and is faster in this example; streaming trades
additional reads for bounded block storage. The peer raw create
samples are lower than verified native times and are not an
equal workflow timing comparison. Native effort one already
produces the same archive size as effort five. The prior
empirical result is not overturned by the duplicate-tree result.
Raw commands, complete manifests, attribution, current pinned
binary identities and all 56 readbacks remain locally in
competitive-cpu/dec05-household-streaming.

### Bounded two-back exact CPU block reuse

The existing adjacent reuse policy can now consider one additional
completed block in the same CPU worker range. Encoding requires
complete immutable source equality and the same ordinary expensive
trial eligibility. Zstd restoration and verification require the
same decoded length, sufficiently compressed complete frame and
exact equality of every encoded byte. A second-lookback candidate
also probes the quarter regions before the full comparison.
No sampled match is sufficient. Workers never borrow an unfinished
or other worker's result, and source CRCs remain independently
computed from actual source bytes.

The initial prototype searched the second candidate throughout
each range. The final design permits at most two failed second
probes between confirmed exact reuses, so unique and near data
cannot accumulate repeated extra full comparisons. An exact
adjacent or two-back match resets the small miss budget. The
adjacent path, fill and pattern methods and wire bytes remain
unchanged. The strengthened independent frame tests include
alternating/near inputs, equal-size distinct encoded frames,
intervening stored blocks, worker boundaries and partial tails.

The first and bounded-final application series each produce
160 complete old/new archives, verify them and independently
restore the same baseline archive. All 960 operations pass,
and all corresponding complete archive hashes match. The
final one-worker internal medians:

| Input | Prior create (ms) | Final create (ms) | Prior verify (ms) | Final verify (ms) |
| --- | ---: | ---: | ---: | ---: |
| Alternating opaque | 183.5 | 193.2 | 54.1 | 51.8 |
| Alternating mixed | 1017.1 | 310.2 | 91.9 | 42.5 |
| Alternating numeric | 1235.0 | 377.2 | 99.5 | 45.7 |
| Mixed Raw/Zstd blocks | 711.6 | 293.9 | 89.7 | 54.1 |
| Three-cycle opaque | 177.6 | 160.8 | 53.8 | 57.0 |
| Alternating near | 179.4 | 156.6 | 55.0 | 62.6 |
| Unique opaque | 172.0 | 166.4 | 54.5 | 54.7 |
| Near numeric | 1252.7 | 1253.2 | 105.1 | 102.8 |
| Unique numeric | 1162.7 | 1204.8 | 96.1 | 102.7 |
| UCI household excerpt | 370.8 | 398.3 | 43.4 | 51.1 |

The final alternating mixed/numeric and mixed-kind create and
verify ranges are disjoint. All other final application ranges,
including every recovery and four-worker control, overlap.
Preserve the adverse opaque-create, near-verify, unique-numeric
and empirical medians. Final numeric restoration improves
170.0 to 106.0 ms internally with overlapping ranges.

Both RAM-only series validate every decoded byte in 280
preloaded-source records. The final one-worker encode medians
are 111.7 to 54.2 ms on alternating opaque, 933.9 to 274.0 on
alternating mixed and 1231.4 to 330.8 on alternating numeric
(disjoint ranges). The latter's final extract median improves
117.0 to 67.2 ms, also disjoint. Both RAM-process series show
an adverse four-worker alternating-opaque extraction range
(initial 22.1 to 27.8 ms; final 22.0 to 27.0). No two-back
candidate can arise in that two-block worker range.

To investigate this control, the exact prior and final CPU
core sources were built into two separate local diagnostic
DLLs with identical compiler settings and the same wrapper.
One process loads both, times decode plus actual output CRC
into the same preallocated output buffer and compares every
restored byte outside the timer. This is not a simulated
decoder or a changed product DLL. All 486 checks pass:

| Input / workers | Prior (ms) | Final (ms) |
| --- | ---: | ---: |
| Alternating opaque, four | 16.54 | 16.61 |
| Unique opaque, four | 15.49 | 15.52 |
| Repeated opaque, four | 15.28 | 14.77 |
| Alternating mixed, one | 69.84 | 37.55 |
| Alternating numeric, one | 86.68 | 42.94 |
| Alternating mixed, four | 30.56 | 31.42 |
| Near numeric, one | 86.48 | 87.57 |
| Unique numeric, one | 81.03 | 80.85 |
| Repeated mixed, one | 30.13 | 29.87 |

The one-worker alternating mixed ranges are disjoint; all
other direct ranges overlap, and the exact raw control does
not reproduce the adverse RAM-process result. Retain both
observations. The final 108-test focused suite passes.

The final core was also compared against the independently
reviewed unmodified official Zstd 1.6.0 DLL, using actual
native archives and checksummed default and 32 MiB-window
standalone frames of the same sources. Each process validates
exact source bytes before alternating timed complete checksum
verification; 600 records pass. These are same-process
preloaded verification times, not create/extract application
speed or equivalent representation size.

| Input / peer policy | Native bytes | Peer bytes | Native verify (ms) | Peer verify (ms) |
| --- | ---: | ---: | ---: | ---: |
| Alternating opaque, default | 67,109,101 | 67,110,414 | 19.83 | 11.08 |
| Alternating opaque, long25 | 67,109,101 | 16,782,990 | 19.51 | 20.96 |
| Alternating mixed, default | 17,896,660 | 18,131,981 | 20.25 | 56.72 |
| Alternating mixed, long25 | 17,896,660 | 4,539,027 | 19.59 | 31.56 |
| Alternating numeric, default | 10,348,502 | 10,881,786 | 25.04 | 78.81 |
| Alternating numeric, long25 | 10,348,502 | 2,729,218 | 24.24 | 38.44 |
| Near numeric, default | 10,743,506 | 11,218,981 | 87.09 | 81.09 |
| Unique numeric, default | 9,544,776 | 10,071,441 | 82.52 | 74.18 |
| Repeated mixed, default | 25,049,841 | 25,051,609 | 10.31 | 34.98 |
| UCI excerpt, default | 3,172,663 | 3,345,285 | 28.86 | 24.62 |

The tuned mixed/numeric and repeated-mixed native verification
ranges are disjoint; the default opaque peer range is lower.
Other ranges overlap. Tuned peers match long-distance partial
data and produce much smaller alternating archives; native
exact-frame reuse avoids repeated CPU work without changing
existing wire representations. No universal compression-ratio
or throughput claim follows. Full native/peer commands, source
and archive identities, prior/current diagnostic DLL build logs
and exact timing records remain locally in
competitive-cpu/dec05-recent-block-reuse.

### Direct structured and LZMA2 CPU readback

Native methods 14 and 15 now share the existing direct CPU CRC route
with Deflate and Zstd. Each worker lazily owns its selected decoder and
one largest compressed-block scratch allocation. The sum of those scratch
extents stays within the decoded window, and structured/LZMA2 decoder
admission remains unchanged. Raw, Fill and exact motif paths remain
unchanged. CRC composition follows descriptor order, with the same
complete decoded-file CRC.

Full CPU restoration and the direct CRC route also share the existing
bounded two-result frame reuse policy across the three independent
CPU codecs (Zstd, structured and LZMA2): require matching method,
decoded length, encoded length at most half the decoded extent and
complete encoded-byte equality, not just sampled agreement. The
second-probe limit and range boundaries stay unchanged. Full recovery
copies a completed decoded extent; checksum-only work reuses the
completed block CRC. No new wire kind, runtime dependency or encoder
policy is required.

The five fixed actual-archive cases use the earlier exact source receipts:
four repetitions of the first 8 MiB of the NOAA globe integer extent;
eight repetitions of the first 1 MiB of the SQLite amalgamation excerpt;
four alternating 512 KiB prefixes of those sources followed by one
512 KiB fill and a three-byte raw tail; and complete World192 prose and
UCI air-quality CSV extents as nonrepeated controls. These constructed
repetition cases are deliberately targeted, not estimates of natural
duplicate frequency. All three predeclared block-kind distributions
match actual recorded frames (14-only, 15-only, and four each of 14/15
plus Fill and Raw respectively). The prior and final writers produce
identical complete archives; independent readers and every actual
restore check original SHA-256. Five alternating pairs measure the
same immutable archive at one CPU worker; an additional two-worker
verify and restore confirms exact recovery in every case.

| Source | Verify internal ms, prior / current | Verify wall ms | Restore internal ms | Restore wall ms |
| --- | ---: | ---: | ---: | ---: |
| Globe repeated | 65.9 / 24.4 | 161.0 / 124.4 | 112.6 / 120.0 | 214.7 / 208.7 |
| SQLite repeated | 87.0 / 13.3 | 186.4 / 122.7 | 94.7 / 31.5 | 199.0 / 132.6 |
| Mixed repeated | 35.2 / 15.9 | 133.6 / 116.6 | 42.6 / 28.3 | 140.7 / 126.6 |
| World192 prose | 22.9 / 23.0 | 120.3 / 117.5 | 27.5 / 28.3 | 121.6 / 126.0 |
| Air-quality CSV | 25.0 / 26.5 | 120.2 / 131.0 | 31.1 / 30.6 | 133.0 / 138.6 |

All three repeated verification internal ranges are disjoint in
the favorable direction (55–85% lower medians); the Globe and SQLite
verify wall ranges and mixed restore internal ranges are also disjoint
and favorable. The other fourteen ranges overlap. Retain the adverse
Globe restoration internal median (+6.6%), World192 restoration
(+2.9% internal, +3.6% wall), and the CSV verification (+6.2% internal,
+9.0% wall) and restore wall (+4.2%) controls. No broad unique-input
or physical-Windows speed guarantee follows from these development
measurements.

A separate 70-run ordinary profile control (seven inputs, five
alternating pairs per input) creates each archive with verification,
verifies it separately and restores it with exact source hashing.
All old/new archive hashes match, and all 42 per-case timing ranges
overlap. Median of per-case wall median changes for verified creation,
verify and restore is -2.37%, -3.56%, -2.69% respectively; the internal
changes are -0.11%, -3.92%, -4.00%. Retain the small adverse opaque
restore internal (+5.27%), battery create internal (+17.92%),
and motif verify internal (+17.19%) medians despite overlapping ranges.
This is a compatibility and observed-performance control, not a
claim that ordinary CPU operation became faster.

Final CLI SHA-256
`0b06419a7fef75255c5ca96c7d45a5be8cb826fe247eec64ef3ac9c62695de9b`
reproduces all 174 earlier ordinary/structured and 30 portfolio
archive hashes; the latter also pass independent source readback.
All seven structured, six LZMA2 and five selected ordinary CPU
cases pass, including mixed repeated frames with one, two and four
workers. Standard-library native interoperability passes through
version thirteen. The separate research executable
`1d729901c6c488953451d01c98f361a4b26969f61df2d702906ba636ad05ae4a`
reproduces all 681 earlier exact FZC1 hashes. The default-off
build exposes no optional research target and produces the identical
CLI binary.

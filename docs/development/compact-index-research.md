# Bounded CPU compact-index research

The native packed-density profile reduces actual related source-tree payload
bytes while preserving per-member paths and exact original restoration.
The remaining native index is deliberately explicit: UTF-8 paths, original
lengths, physical payload extents, member CRCs and block descriptors.
For many small files, its repeated fields are a measurable part of the
complete archive, even when the payload itself cannot compress further.

This study is separate from the native payload codecs. It does not change
ordinary creation, GPU routing, the installed wire format or the supported
CPU profiles. A future optional index representation must retain the exact
original index meaning, bounded memory, existing full and selected member
recovery and all preceding archive versions.

## Primary design evidence

The official [Linux SquashFS format and implementation documentation](https://docs.kernel.org/filesystems/squashfs.html)
describes compressed inode and directory metadata blocks, raw fallback when
the compressed bytes do not improve, and addresses that preserve access to
metadata contained within a decoded block. The official
[7-Zip format description](https://github.com/ip7z/7zip/blob/main/DOC/7zFormat.txt)
defines packed header streams and an encoded-header representation.
The pinned [Zstandard 1.6.0 CLI reference](https://github.com/meta/zstd/blob/v1.6.0/programs/zstd.1.md)
describes long-distance matching and the relevant effort/window settings;
the official [Zstandard API](https://github.com/meta/zstd/blob/v1.6.0/lib/zstd.h)
defines complete-frame encoding/decoding and explicit parameters.
The repository Crawl4AI tool retrieved these primary documents for the
December 6 development research. These examples motivate measuring metadata
compression with actual complete archives and bounding the decoded index;
their layouts and source code are not adopted.

## Frozen complete archive comparison

Retain the six earlier packed-member cohorts and their exact original
fingerprints: authored holdout and full authored tree, Libarchive and Zstd
holdouts, generated JSON, and independent opaque files. Add the complete
same-suffix LZ4 1.10.0 source tree from the pinned archive, the full
Libarchive 3.8.11 same-suffix tree (related to its holdout), and an independent
synthetic nested 4,096-member opaque tree. The last consists of unmodified
deterministically generated 32–160-byte members; it is a metadata-pressure
control, not real user data.

For each source tree, create actual standard level-five and packed density
level-nine native archives, with one CPU worker, fixed original paths,
8 MiB block admission and verified write. Confirm every previously measured
archive identity for overlapping cohorts. The complete native payload bytes,
index offset and footer are acquired from actual archive files.

The independent FZIX scratch representation retains every payload byte.
It replaces only the original index with a 24-byte envelope and one actual
checksummed Zstandard frame, with effort 1, 3, 9 or 19 and an 8 MiB window.
The complete scratch footer references the actual stored envelope and frame
extent. All four index frames are independently decoded by pinned Zstandard
1.5.7, distinct from the 1.6.0 producer. Recover the exact original index,
verify its CRC, reconstruct the entire original archive byte for byte, and
use the actual native reader for full and two selected original restores.
All 72 complete scratch images pass every exact check.

The source-matched earlier ordinary TAR+Zstd and solid 7z observations remain
valid for the six shared cohorts. In addition, 42 actual complete new peer
workflows include one-worker Zstd long-window 27 at levels 5, 19 and 22 for
all nine cohorts, and ordinary Zstd 1, 5, 19 and 22 plus solid 7z ultra for
the three new cohorts. Charge TAR creation and metadata; all peer full and
selected restores match the exact original source paths and bytes. The
new long-window observations supersede the earlier ordinary size baseline
where smaller.

## Complete plain-frame results

| Cohort | Original packed | Original index | Level-3 scratch | Level-9 scratch | Strongest Zstd | Solid 7z |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Authored holdout | 317,823 | 18,635 | 305,100 | 304,707 | 354,959 | 346,628 |
| Complete authored | 1,713,358 | 68,081 | 1,664,474 | 1,662,982 | 1,806,789 | 1,777,618 |
| Libarchive holdout | 148,011 | 16,497 | 136,230 | 135,804 | 151,689 | 147,272 |
| Zstd holdout | 73,264 | 6,729 | 68,574 | 68,425 | 77,373 | 73,930 |
| Generated JSON | 72,235 | 20,271 | 56,079 | 55,759 | 63,122 | 62,585 |
| Opaque | 1,568,414 | 24,440 | 1,549,633 | 1,549,256 | 1,549,811 | 1,546,310 |
| Tiny opaque tree | 754,317 | 362,629 | 451,431 | 443,138 | 424,064 | 412,328 |
| LZ4 full source | 185,348 | 5,348 | 181,781 | 181,671 | 207,132 | 202,155 |
| Libarchive full source | 953,880 | 68,671 | 902,140 | 900,803 | 938,604 | 914,437 |

At fixed index effort nine the complete scratch archives win size against
strongest measured Zstd in eight of nine cohorts and against solid 7z in
seven of nine. Real source-tree savings versus Zstd are 4.03–14.16%, and
the former generated-JSON loss becomes an 11.66% win. The opaque Zstd
advantage is only 555 bytes; 7z remains smaller. The tiny opaque control
improves by 41.25% versus the original native archive but still loses
both peers; do not describe it as a competitive win. Entire payload bytes
are unchanged in every case.

Across all eighteen source/profile indexes the aggregate stored index
extents are 265,285, 258,296, 232,636 and 240,398 bytes for efforts
1, 3, 9 and 19 respectively, including the complete envelope. Diagnostic
aggregate index encode times are 9.03, 8.06, 43.85 and 303.85 ms in that
order; maximum individual observed index encode times are 2.06, 1.62,
16.56 and 100.80 ms. Effort nine is smaller than the higher effort in
aggregate and avoids its substantial cost. These are isolated local
scratch index times, not installed-product or physical-machine throughput.

## Exact metadata-lane follow-up

The plain-frame result still loses the tiny opaque tree, where one
large index dominates complete storage. Evaluate one general reversible
layout on all eighteen original native indexes rather than tune that
single control:

1. Preserve the original index header and serialized entry count.
   Represent each exact path by its byte-prefix length relative to
   the previous path, exact suffix length and suffix bytes.
2. Separate entry flags, original lengths, physical offsets relative
   to the prior maximal stored payload extent, signed stored-minus-
   original length, exact CRCs, original serialized descriptor counts
   and packed-entry fields into bounded lanes. Packed followers keep
   their original zero descriptor count and slice offset.
3. Separate exact descriptor kind/fill, signed decoded length relative
   to the remaining original member extent, and relative stored
   offset/length residuals. Store canonical variable-width unsigned
   values and reversible signed deltas. No original data or path
   normalization is performed.
4. Include the original header, twelve explicit lane lengths, actual
   transformed bytes, one checksummed Zstd frame and the complete
   28-byte outer envelope with raw/transformed extents and original
   index CRC. Decode with the independent pinned reader, reconstruct
   every original index byte and the complete original native archive.
   Every one of the 72 additional actual scratch images is exact.
   Each of the eighteen reconstructed original native archives also
   passes actual full and selected restoration.

At effort nine the lane layout wins complete size on 15 of 18
source/profile indexes. Requiring a further 3% reduction in the
complete stored index extent (including the envelope) selects it
on twelve. Retaining the simple frame on the others avoids adding
inverse work for tiny or absent gains. The aggregate chosen index
extent is 139,024 bytes versus 232,636 for plain level nine alone:
40.24% fewer stored index bytes. The three/three combination is
142,629 bytes with lower diagnostic creation time; the nine/nineteen
combination is 135,492 bytes with higher diagnostic creation time.
A fixed nine/nine comparison balances simplicity, additional size
and bounded local effort without a workload-specific parameter.

| Cohort | Chosen level-nine scratch | Representation | Strongest Zstd | Solid 7z |
| --- | ---: | --- | ---: | ---: |
| Authored holdout | 304,707 | Plain | 354,959 | 346,628 |
| Complete authored | 1,662,982 | Plain | 1,806,789 | 1,777,618 |
| Libarchive holdout | 135,804 | Plain | 151,689 | 147,272 |
| Zstd holdout | 68,425 | Plain | 77,373 | 73,930 |
| Generated JSON | 55,759 | Plain | 63,122 | 62,585 |
| Opaque | 1,546,085 | Lanes | 1,549,811 | 1,546,310 |
| Tiny opaque tree | 410,766 | Lanes | 424,064 | 412,328 |
| LZ4 full source | 181,671 | Plain | 207,132 | 202,155 |
| Libarchive full source | 900,174 | Lanes | 938,604 | 914,437 |

The selected scratch images now beat complete strongest measured Zstd
and solid 7z size on **all nine** frozen cohorts, including the two
opaque controls. The tiny opaque advantage is 3.14% versus Zstd and
0.38% versus 7z; the larger opaque advantage over 7z is only 225 bytes.
Retain these narrow margins instead of generalizing to arbitrary
incompressible data. Real source trees retain substantive size gains.
The scratch format uses a distinct producer library from the pinned
product runtime, so actual native product results must establish the
new representation's size and recovery independently.

## Promotion plan and acceptance criteria

Advance a separate explicit CPU-only compact-index option, composable
with ordinary, structured, portfolio, density, packed and exact
deduplication choices. No existing default or GPU backend changes.

- Define a compact-index-only native version with a fixed, bounded
  envelope, one actual configured checksummed Zstd frame and two
  defined representations: exact raw index bytes or exact lane
  preprocessing. The decoded ordinary index declares the same
  version as its outer footer. All existing entry and block
  semantics, including version-16 packed groups, remain unchanged.
- Reuse the ordinary index writer/parser and the pinned product Zstd
  runtime. Only consider index extents of at least 4 KiB and at most
  8 MiB; charge the complete envelope and candidate memory. Retain
  the entire previous native wire and version if neither actual
  candidate saves a meaningful complete stored extent. Require at
  least another 3% stored-index improvement to select the more
  involved lane inverse over the simple frame.
- Give lane geometry and integer residuals one canonical exact
  representation. Bound any transformed extent, reconstruct the
  complete original index and CRC before ordinary index admission,
  and preserve cancellation checkpoints. Keep the existing streaming
  ordinary parser/fallback for larger indexes. No new dependencies.
- Extend native structural detection, complete and selected recovery,
  version inspection and independent fixtures. Prove exact
  payload-byte identity against previous full native archives,
  deterministic creation, directory and empty-file semantics,
  packed and exact-reuse composition, cancellation, and exact
  unselected fallback on small/oversized indexes.
- Repeat all nine actual native cohorts through the pinned runtime
  and independent decoder, compare strongest long-window peers,
  and retain any product-versus-scratch size differences or speed
  losses. Compare prior ordinary/structured folder and single-file
  profiles, all earlier exact native and research receipts, and
  optional research OFF/ON identity. Hosted CPU/component checks
  do not replace deferred physical Windows qualification.

## Actual native compact-index checkpoint

The installed-format implementation introduces the separate
`--compact-index` CPU option and native version 17 only on a selected
compact representation. It uses the existing pinned product Zstd
runtime, one configured frame and the same decoded ordinary index
parser. The native envelope is 24 bytes for either representation.
No payload codec, underlying compression mode or GPU source changes.

All eighteen actual standard/packed native archives reproduce their
original full archive digest after independent decoding of the new
index and substitution of the earlier index/footer version. Thus every
original member payload byte and metadata field is unchanged. Every
actual native archive independently restores the complete original
tree, passes native full and two selected recovery operations, and is
rejected by the earlier reader. Both independent literal plain and lane
version-17 fixtures also pass. Small, oversized and cancelled candidates
preserve the previous stream; the ordinary single-member archive is
byte-identical. Actual packed and exact deduplication compositions pass
full/selected and repeatability tests.

| Cohort | Prior packed | Actual packed + compact | Stored index | Layout | Logical p95 selected extent |
| --- | ---: | ---: | ---: | --- | ---: |
| Authored holdout | 317,823 | 304,707 | 5,519 | Plain | 182,091 |
| Complete authored | 1,713,358 | 1,662,982 | 17,705 | Plain | 191,421 |
| Libarchive holdout | 148,011 | 135,804 | 4,290 | Plain | 112,735 |
| Zstd holdout | 73,264 | 68,425 | 1,890 | Plain | 68,425 |
| Generated JSON | 72,235 | 55,759 | 3,795 | Plain | 47,638 |
| Opaque | 1,568,414 | 1,546,081 | 2,107 | Lanes | 11,447 |
| Tiny opaque tree | 754,317 | 410,762 | 19,074 | Lanes | 19,252 |
| LZ4 full source | 185,348 | 181,671 | 1,671 | Plain | 158,280 |
| Libarchive full source | 953,880 | 900,170 | 14,961 | Lanes | 154,215 |

All nine **actual** packed-plus-compact archives beat the strongest
measured complete Zstd and solid 7z sizes in the earlier table.
The real source-tree advantages versus Zstd are 4.09–14.16%;
generated JSON saves 11.66%, and the tiny opaque tree saves 3.14%.
The larger opaque archive saves only 3,730 bytes versus best Zstd
and 229 bytes versus 7z; the tiny opaque 7z advantage is 1,566 bytes.
These narrow wins are not universal incompressible-data claims.

The logical p95 extents include the complete stored compact index
and footer plus the relevant member/group payload. No unrelated
payload is needed for a selected member. For the 4,096-file tiny
control, the full actual archive is 410,762 bytes while the p95
selected extent is 19,252 bytes. These are exact stored logical
extents, not physical I/O latency measurements.

### Actual paired creation and recovery tradeoff

All 108 alternating same-executable outcomes (nine cohorts, two
existing payload profiles, three pairs each) reproduce the exact
previous or compact archive hashes and restore the complete and two
selected original members. Across all eighteen profile/cohort pairs,
17 of 18 verified-create wall and internal time ranges overlap; the
remaining disjoint ranges favor the compact option. All full-restore
wall and internal ranges overlap. The extra index decoding still
has a measurable optional verification cost:

| Cohort / profile | Prior median internal verify (ms) | Compact median internal verify (ms) |
| --- | ---: | ---: |
| Generated JSON / standard | 4.209 | 14.119 |
| Opaque / standard | 3.562 | 20.912 |
| Opaque / packed | 3.333 | 16.669 |
| Tiny opaque / standard | 7.623 | 28.129 |
| Tiny opaque / packed | 8.400 | 19.286 |

These five adverse internal ranges are disjoint; their marked
percent changes start from very short prior native operations.
The LZ4 packed verify wall range also moves from a 207.265 ms
median to 279.358 ms. Retain these costs, including the runtime
and bounded index inverse work, rather than claim universal faster
verification from fewer stored bytes.

For the full authored packed tree, the verified-create wall medians
are 38.707 s before and 37.756 s with the compact option; full
restore medians are 2.770 s and 2.711 s. For the tiny opaque packed
tree, the corresponding create medians are 8.597 s and 8.312 s,
and full restore medians 9.664 s and 9.107 s. Their ranges overlap.
These are RAM-backed local Wine observations, not physical
storage qualification or proof of speed equivalence. Keep the
index option explicit and ordinary defaults unchanged.

### Exact prior-profile and repeatability gate

The final native implementation recreates all 329 distinct previously
measured native configurations (348 preceding receipts) and all 681
research FZC1 configurations with exact whole-archive hashes and
original restoration. All 72 same-profile ordinary/structured folder
observations, six previous density folders and six previous packed
folders also match their complete prior hashes and exact full recovery.

The initial ordinary folder comparison has two disjoint adverse
opaque-standard create ranges (+5.18% wall and +5.95% internal).
The separate 42-outcome alternating recheck includes that lane and both
full authored ordinary/structured controls; all eighteen recheck ranges
overlap. The 70 standard single-file outcomes have all 42 ranges
overlapping; the 120 practical outcomes have 23 of 24 overlapping,
with the remaining disjoint range favorable. Retain all initial
observations, adverse medians and recheck ranges. No ordinary policy
change or universal timing equivalence is inferred.

The independent version-aware native fixtures include both compact
representations and staged selected recovery, with preceding versions
unchanged. Six focused compact tests, existing packed and structured
tests and prior index contracts pass. The final rebuilt and tested CLI
and research binaries differ only in their PE COFF/debug timestamps;
optional research OFF and ON CLI builds have exactly identical bytes.

The [actual native compact-index development receipt](../benchmarks/cpu-native-compact-index-dec06.json)
binds these exact identities, all eighteen actual archives, 108 matched
optional-index outcomes, peer sizes, the prior-profile regression ranges,
42 rechecks and exact replay counts.

### Lower numeric effort without changing these archives

All eighteen actual level-one and level-five packed-plus-compact
archives on the same nine source fingerprints produce the exact
previous level-nine archive hashes. Independent full original
readback and native full/two selected restores pass for every
lower-effort result. This is an observed property of these frozen
folders, not an assumption that all numeric efforts are equivalent.

A further 54 alternating one-worker verified-create outcomes
compare level one and nine (three pairs per cohort). Every complete
native archive hash remains identical:

| Cohort | Level 1 median (s) | Level 9 median (s) | Wall reduction | Observed ranges |
| --- | ---: | ---: | ---: | --- |
| Authored holdout | 5.514 | 5.800 | 4.93% | Overlap |
| Complete authored | 35.791 | 39.454 | 9.28% | Disjoint |
| Libarchive holdout | 3.482 | 3.774 | 7.72% | Disjoint |
| Zstd holdout | 1.189 | 1.344 | 11.48% | Disjoint |
| Generated JSON | 1.806 | 1.812 | 0.34% | Overlap |
| Opaque | 1.115 | 1.182 | 5.67% | Overlap |
| Tiny opaque | 8.075 | 8.135 | 0.74% | Overlap |
| LZ4 full source | 4.000 | 4.305 | 7.08% | Disjoint |
| Libarchive full source | 23.059 | 25.380 | 9.15% | Disjoint |

Both wall and internal medians improve on all nine; five real
source-tree ranges are disjoint in both metrics. The local
high-effort packed workflow still does not establish faster
creation than ordinary Zstd. Users may explicitly select lower
numeric effort, but retain level nine as the density default:
other original files may select different codec candidates.
[Complete effort receipt](../benchmarks/cpu-native-packed-effort-dec06.json).

### Physical-machine qualification handoff

After the reference Windows machine becomes available:

1. Build the exact committed source with the pinned MSVC toolchain and
   package runtime DLLs. Record the executable/runtime identities and
   repeat both independent version-17 fixtures and the exact prior
   archive replay before measuring speed.
2. Repeat the source-matched nine folder comparisons from the same
   original fingerprints, including ordinary and packed creation with
   and without the compact option, one worker and the supported host
   worker settings. Record complete archive bytes, verified creation,
   independent verification, full recovery and two fixed selected
   recoveries; retain every timing observation and correctness check.
3. Exercise metadata extents near 4 KiB and 8 MiB, larger indexes that
   retain the ordinary streaming representation, nested tiny files,
   exact deduplication and mixed packed/independent groups. Record
   observed peak process memory separately from the admission estimate,
   and retain memory-budget fallback and cancellation results.
4. Use fixed local storage and documented cache state. Compare actual
   selected read latency with the logical p95 extents; do not equate
   logical byte savings with a measured storage speedup. Recheck the
   optional raw/opaque verification costs and the ordinary profile
   timing controls before considering any default change.

This option needs no GPU qualification to establish its CPU metadata
behavior. The separate physical GPU and overall release gates remain
unchanged.

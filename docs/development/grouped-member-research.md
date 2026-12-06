# Bounded related-member recovery research

## Why revisit grouping

The [previous indexed CPU layout experiment](../benchmark-research.md#shared-zstandard-dictionaries-for-selective-small-file-recovery)
demonstrated a density/read-amplification tradeoff, but selective
compressed-prefix recovery checked member CRCs without necessarily
finishing the containing frame. This follow-up checks the entire
compressed frame even for a selected member and adds repeated reads
through the same reader.

The [November 17, 2026 distributed-filesystem preprint](https://arxiv.org/abs/2611.22847)
reports storage gains from bounded similarity-aware layout changes
before an existing Zstd backend. Its detector choices, 64 MB
windows, 128 KB records, workload and published results are not
adopted as FlitzZip behavior. The
[September 2026 random-access granularity preprint](https://arxiv.org/abs/2609.16731),
[pinned Zstd seekable guidance](https://github.com/meta/zstd/blob/v1.6.0/contrib/seekable_format/README.md)
and [Linux SquashFS fragment documentation](https://kernel.org/doc/html/next/filesystems/squashfs.html)
likewise describe different storage/codec systems. Packing related
small members is not itself novel. The independent question is
whether exact archive-size and read-cost admission justifies
a bounded grouping policy for this product. No external code,
GPU experiment or biological dataset is adopted.

## Frozen independent policy

The original pinned Zstd 1.6.0 library produces checksummed
frames and the independent 1.5.7 library decodes them. All
nine lab layouts materialize complete archives with 24-byte
member rows, 20-byte units, UTF-8 paths and member CRC32.
The six cohorts include the earlier five exact source splits
and the complete current authored source tree pinned at
`9a1b6145ec1edd4b298ab8b620638ca39d90c4f4`: 847 files,
11,699,594 bytes across the same admitted source suffixes.
This last cohort is a regression workload, not a hidden test.

The additional adaptive experiments trial independent
checksummed/raw winners, then group at most eight members
of at most 32 KiB each in a 32-member ordered window, up
to 64 KiB decoded extent. The path policy preserves order;
the similarity policy uses a 1,024-bit presence sketch of
four distributed 128-byte windows, hashing four-byte
shingles. Groups are retained only when complete payload
plus unit metadata saves at least 3% and a compressed
group's stored extent is at most the smaller of 32 KiB
and 4 KiB plus twice each individual winner's stored
extent. Rejected groups split deterministically; raw units
permit direct slices. No selection can expand the complete
independent lab representation.

Freeze the implementation after the explicitly exploratory
authored subset and generated JSON. Its SHA-256 is
`5bf165ede5ae54a3a7fe73f7615ede22a9328524d6e85caf62bb6dd4ad28f8e2`.
Evaluate without retuning on the previous Libarchive and
Zstandard source splits, opaque control and complete current
authored tree. Five rotated creation/full-readback repetitions
per cohort/layout yield 270 complete exact images. Each
selected compressed unit completes its frame checksum and
every selected member matches the original byte sequence and
CRC. Source and archive identities, all measured samples,
decoded extents and requested index/dictionary/payload bytes
remain in the local research receipt.

## Complete layout results

| Cohort | Independent bytes | Fixed 16 KiB | Fixed 32 KiB | Fixed 256 KiB | Adaptive path | Adaptive similarity |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Authored holdout (209) | 532,755 | 510,311 | 494,515 | 431,075 | 507,876 | 511,069 |
| Generated JSON (300) | 150,545 | 89,874 | 89,355 | 83,418 | 91,133 | 91,351 |
| Libarchive holdout (187) | 370,631 | 305,778 | 261,209 | 194,495 | 261,469 | 267,125 |
| Zstd holdout (63) | 115,952 | 104,222 | 99,228 | 88,456 | 103,938 | 104,910 |
| Opaque (300) | 1,562,874 | 1,559,434 | 1,557,934 | 1,556,994 | 1,562,874 | 1,562,874 |
| Complete authored (847) | 3,086,905 | 3,009,369 | 2,933,335 | 2,518,240 | 2,976,837 | 2,976,956 |

| Cohort | Independent p95 cold bytes | Fixed 32 KiB p95 | Adaptive path p95 | Independent median create + verify (ms) | Fixed 32 KiB (ms) | Adaptive path (ms) | Adaptive similarity (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Authored holdout | 6,906 | 10,535 | 8,371 | 29.46 | 21.11 | 72.98 | 78.44 |
| Generated JSON | 965 | 5,531 | 2,749 | 11.83 | 4.31 | 12.59 | 20.85 |
| Libarchive holdout | 4,332 | 8,648 | 7,406 | 16.87 | 10.77 | 29.87 | 36.94 |
| Zstd holdout | 5,618 | 9,419 | 7,709 | 6.01 | 4.08 | 13.09 | 15.96 |
| Opaque | 9,549 | 9,549 | 9,549 | 10.31 | 5.29 | 20.60 | 29.33 |
| Complete authored | 11,444 | 11,444 | 11,567 | 145.54 | 130.43 | 262.82 | 302.87 |

The frozen similarity policy is larger than adaptive path on
all six cohorts (ties on opaque) and slower on all six. Path
admission reduces cold stored reads versus fixed 32 KiB on
several small-file cohorts, but its creation cost is adverse.
Neither adaptive policy warrants a product change. The
simpler fixed 32 KiB layout is smaller and faster to build
and verify than independent frames on these six cohorts,
but often reads more for selected recovery. In the full
authored case, 32 KiB reduces complete size only 4.97%.

The solid layout on the full authored tree has a 2,363,599-byte
complete image and 2,317,564-byte p95 cold reads; a persistent
sequence of 32 independently requested members takes a median
324.3 ms, versus 1.64 ms for independent units. This is the
full-frame checksum cost, not an algorithmic estimate or
physical storage benchmark. The separate pre-trained dictionary
lane also charges the entire embedded dictionary and all
creation/readback times; one-time training is reported
independently (61–303 ms on these runs).

## Actual current application baseline

The two authored cohorts also have complete actual application
comparisons with FlitzZip, TAR + Zstd 1.6.0 and solid 7-Zip
26.06. Each of nine lanes runs three times with one configured
worker. Native verified creation is compared with peer create
plus test; TAR packing/unpacking is included for the Zstd
workflow. Every corresponding archive hash, full source tree
and both fixed selected members is exact. This is a distinct
local development environment: Windows executables under Wine,
RAM-backed data and Python TAR file operations on the host.
Native physical-Windows throughput is not qualified.

| Lane | 209-file bytes | 209-file verified create / full restore (s) | 847-file bytes | 847-file verified create / full restore (s) |
| --- | ---: | ---: | ---: | ---: |
| Native standard 5 | 535,936 | 0.553 / 0.577 | 3,093,685 | 1.927 / 1.908 |
| Native structured 1 | 582,165 | 0.592 / 0.569 | 3,429,411 | 2.333 / 1.823 |
| Native structured 5 | 535,661 | 0.661 / 0.532 | 3,092,445 | 2.894 / 1.949 |
| Native density 9 | 454,264 | 2.818 / 0.690 | 2,470,967 | 19.271 / 2.592 |
| TAR + Zstd 1 | 492,343 | 0.069 / 0.041 | 2,899,911 | 0.189 / 0.128 |
| TAR + Zstd 5 | 413,256 | 0.071 / 0.044 | 2,351,919 | 0.243 / 0.139 |
| TAR + Zstd 19 | 355,489 | 0.703 / 0.045 | 1,810,228 | 5.751 / 0.123 |
| TAR + Zstd 22 | 355,056 | 0.741 / 0.044 | 1,807,304 | 7.105 / 0.130 |
| Solid 7z ultra | 346,628 | 0.855 / 0.208 | 1,777,618 | 6.607 / 0.507 |

The native density profile retains a real advantage over its
own earlier per-member profile, but still loses to both
strongest solid peers on these source trees. All low-effort
Zstd creation and complete restore wall comparisons favor
the peers. The native selected read avoids unrelated payloads,
but the small workload and application startup leave no
universal selected-wall-time win. These adverse complete-tree
outcomes prevent extrapolation from the earlier per-file or
waveform results.

## Higher-density grouped native feasibility

The next isolated comparison puts the existing actual native
structured or density archive for a group into a complete
FZGP lab image. This is not a product wire: each group
payload is a full native subarchive, with raw fallback,
and the outer member table stores exact paths, per-file
CRCs and slice geometry. Each 48-byte member row physically
includes 24 reserved bytes; each unit is 20 bytes. The
reader parses every complete materialized outer image,
restores each actual product subarchive, independently
checks the inner wire and original group bytes, then checks
every member slice and CRC. Selected-read costs include
the complete outer index and one whole compressed group
(or only the raw slice). No simulated frame sizes or
unaccounted payload metadata are used.

| Cohort and profile | 64 KiB complete bytes | 256 KiB | 1 MiB | 1 MiB p95 selected stored bytes |
| --- | ---: | ---: | ---: | ---: |
| 209 authored, structured | 479,606 | 436,745 | 426,466 | 260,060 |
| 209 authored, density | 377,333 | 337,408 | 316,189 | 193,475 |
| 847 authored, structured | 2,869,824 | 2,543,170 | 2,472,768 | 308,861 |
| 847 authored, density | 2,174,740 | 1,890,731 | 1,713,620 | 240,981 |

The 1 MiB density group uses real PPMd winners for all
14 groups in these two cohorts. Complete lab images are
30.40% and 30.65% smaller than the current actual native
per-member density archives, respectively. They beat the
strongest tested TAR+Zstd sizes by 10.95% and 5.18%, and
solid 7z by 8.78% and 3.60%. The 256 KiB density image
beats both peers on the 209-file subset but loses on the
full 847-file tree. The selected-read p95 includes the
whole outer index; maximum decoded extent is 1 MiB
except independently stored large members. These are
complete scratch images using actual product codecs,
not an installed archive profile or a product latency
claim. Per-group process launches make the diagnostic
creation timings unsuitable for predicting integrated
performance.

### Independent complete-cohort evaluation

The unchanged group and application lanes are repeated on
both earlier upstream source splits, the generated JSON
and opaque controls. Across all six cohorts there are 162
actual application outcomes and 36 complete exact FZGP
images, in addition to the 270 earlier lab layout images.

| Cohort | Actual native density | Best TAR+Zstd | Solid 7z | Density group 1 MiB | p95 selected stored bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Authored holdout | 454,264 | 355,056 | 346,628 | 316,189 | 193,475 |
| Complete authored | 2,470,967 | 1,807,304 | 1,777,618 | 1,713,620 | 240,981 |
| Libarchive holdout | 330,168 | 151,746 | 147,272 | 148,059 | 124,892 |
| Zstd holdout | 103,294 | 77,443 | 73,930 | 71,573 | 71,573 |
| Generated JSON | 154,238 | 63,141 | 62,585 | 71,284 | 71,284 |
| Opaque | 1,568,414 | 1,550,825 | 1,546,310 | 1,564,110 | 29,476 |

All four actual source-tree cohorts improve 30.40–55.16%
over their existing native density archives and 2.43–10.95%
over their strongest tested Zstd lane. Three beat solid 7z,
while Libarchive is 0.53% larger. Generated JSON remains
12.90% larger than best Zstd, and the opaque scratch falls
back to raw groups with no codec win. For source trees
small enough to fit one group, selected recovery reads that
entire group. The large actual authored tree has p95 selected
stored reads of 240,981 bytes including its full outer index,
versus the 1,807,304-byte solid TAR+Zstd stream. This is a
logical read-cost comparison, not measured device traffic.

The [compact receipt](../benchmarks/cpu-grouped-member-dec06.json)
preserves every cohort/codec identity, complete archive
size and hash, measured creation/restore arrays and the
selected trace summaries. The full original trace receipts
and diagnostic sources remain local, without redistributing
the source or compressed data.

## Production implementation plan

The independent exact source-tree gains justify a separate
explicit CPU packed-density route with ordinary fallback.
Do not alter standard, structured, maximum,
portfolio or density defaults, nor adopt the rejected
similarity screen. A packed route would provide a distinct
density/selective-read tradeoff, not universal superiority.

1. Define one bounded native group payload with inner CPU
   compressed kind, complete decoded extent, payload and
   original-group CRC. Each member retains its original path,
   decoded size and CRC plus an explicit slice offset into
   that group. The shared payload extent is identical
   for every reference. Prefer a version-16 packed-entry
   flag in the native index, with an explicit slice offset,
   whole-group CRC and exactly one existing CPU compressed
   block descriptor in the leader. Compact followers retain
   only their four-byte slice offset and inherit the active
   leader's descriptor/CRC after index parsing. This retains the existing block-kind and GPU codec
   structures, and avoids overloading physical payload
   offsets. No recursive group links or external
   dictionaries. A new required version is emitted only
   for actually selected packed groups.
2. Plan a bounded small-file manifest range (including
   index-only directories), pin and read the original
   files, compute their exact CRCs and retain the ordinary
   per-member high-density candidates. Trial a complete
   group under the admitted CPU workspace. Charge the
   shared payload, full-group CRC and every extra member
   field against those actual completed independent
   payloads; choose the group only for a meaningful exact
   reduction. Retain the old representation on ties or
   unprofitable groups. Single files and large or otherwise
   ineligible members keep the existing path. Bound source
   bytes, file count, candidate payload lifetime and memory
   admission explicitly.
3. Route the reader through one bounded shared decoded-unit
   owner per operation. Verify the whole group CRC before
   publishing a selected slice and its independent member
   CRC. Full sequential restoration and verification reuse
   the same decoded group rather than decoding it once per
   member. Exact original file metadata, cancellation,
   verified private publication, ordinary fallback and
   CPU-only routing remain unchanged. The full group
   geometry and extra per-member fields are accounted for
   in the existing index, progress and memory contracts.
4. Use a separate explicit CLI profile and document the
   bounded group/read-amplification tradeoff, creation
   expense, incompatibility with earlier readers when a
   new version is selected, and any initially unsupported
   combinations (such as cross-file deduplication if not
   independently qualified). Do not silently broaden an
   existing profile or claim that a scratch timing is a
   product speed measurement.
5. Require exact independent native reader/writer fixtures,
   full and selected restoration, old-version readback,
   exact prior archive replay, one/many-worker memory
   admission and bounded group fallback. Compare actual
   complete native group archives on every frozen cohort,
   not merely packed payload sizes. Retain every size or
   speed loss and measure low-effort/default controls.
   Hosted CPU package and component checks are separate
   from the deferred physical Windows CPU/GPU qualification.

## Actual native packed-density checkpoint

The product implementation uses an explicit `--cpu-packed`
route, with the existing CPU density codec policy and
version-16 packed entry metadata. All prior profile flags,
codec kinds and GPU backend structures are unchanged.
The writer retains actual complete independent winners,
including their exact descriptor costs, and only selects
a shared CPU compressed group for at least 3% savings in
the differing complete stored bytes. All-raw and cheap
motif controls retain their independent representations.

A prepublication refinement stores the full descriptor and
group CRC once in the leader; each follower stores only
its four-byte slice offset. Across all six actual cohorts,
the compact layout retains every group/member selection and
reduces the earlier prototype by exactly 22 bytes per
follower. No previously released version is changed.

| Cohort | Previous native density | Actual packed native | Best TAR+Zstd | Solid 7z | Groups / members |
| --- | ---: | ---: | ---: | ---: | ---: |
| Authored holdout | 454,264 | 317,823 | 355,056 | 346,628 | 2 / 209 |
| Complete authored | 2,470,967 | 1,713,358 | 1,807,304 | 1,777,618 | 12 / 847 |
| Libarchive holdout | 330,168 | 148,011 | 151,746 | 147,272 | 2 / 187 |
| Zstd holdout | 103,294 | 73,264 | 77,443 | 73,930 | 1 / 63 |
| Generated JSON | 154,238 | 72,235 | 63,141 | 62,585 | 2 / 300 |
| Opaque | 1,568,414 | 1,568,414 | 1,550,825 | 1,546,310 | 0 / 0 |

All six complete native archives independently restore from
actual wire bytes; every product full restore and both fixed
selected members match the original tree. Earlier readers
reject the five version-16 archives, while the opaque archive
keeps its exact prior whole-archive hash and remains readable.
All four real source-tree archives beat the strongest tested
Zstd complete size by 2.46–10.49%, with 29.07–55.17% savings
over the previous native density profile. The Libarchive
archive remains 0.50% larger than solid 7z; the generated
JSON and opaque peer losses remain explicit. This is a
density/selective-read result, not a guarantee of faster
creation or recovery.

The independently measured logical p95 selected stored
extents, including the complete index/footer, are 195,207,
241,797, 124,942 and 73,264 bytes for the four source-tree
archives, respectively. On the complete authored tree the
maximum decoded group is 1,048,067 bytes, compared with
11,699,594 total original bytes. A single-group small
archive still needs the entire group, so not every selected
restore has a read-amplification advantage.

The packed group reader checks its complete original group
CRC before slicing, then checks each member's own CRC before
normal file publication. Full verification/restoration keeps
one operation-owned decoded group, avoiding repeated decode
for its consecutive members. The separate logical read cost
does not include physical storage latency or application
startup. Actual timings are compared separately.

### Rejected reused-workspace creation variant

An isolated implementation reused the existing independent
CPU block-batch workspace instead of creating each original
member's density candidate in its own codec invocation.
All 36 alternating actual verified-create outcomes (three
pairs per cohort) produce the same complete compact native
hashes, with independent exact restoration. However, the
change is not a broad practical improvement: the authored
tree medians fall by only 1.26% and 1.53% in wall time,
while the opaque control increases 7.38% in wall and 5.88%
in internal time, with disjoint measured ranges. The sampled
process high-water RSS observations increase 0.26–2.52%
across all six cohorts. These are local Wine process
observations, not physical memory qualification.

Retain the previous independent-candidate owner rather than
promote an optimization that sacrifices the ordinary control
for small, narrower gains. Both implementations remain
exactly reversible; the batch trial does not change the
chosen product wire or introduce a new dependency.

### Actual repeated peer workflows

The same six complete source fingerprints were used in 90
rotated one-worker verified-create, independent verify and
full/selected restore outcomes (three repetitions for each of
five lanes). Every complete archive hash matches its earlier
exact receipt; each full and both selected restores match the
same original paths and bytes. The strongest size Zstd lane is
level 22 except for the opaque control (level 5). TAR packing
and Zstd verification are included in the verified-create peer
wall time.

| Cohort | Previous density create / restore (s) | Packed create / restore (s) | Best size Zstd create / restore (s) | Solid 7z create / restore (s) |
| --- | ---: | ---: | ---: | ---: |
| Authored holdout | 2.962 / 0.740 | 5.946 / 0.746 | 0.716 / 0.052 | 0.797 / 0.227 |
| Complete authored | 19.270 / 2.975 | 38.692 / 2.817 | 7.056 / 0.129 | 6.282 / 0.488 |
| Libarchive holdout | 2.068 / 0.665 | 3.789 / 0.651 | 0.580 / 0.035 | 0.663 / 0.181 |
| Zstd holdout | 0.749 / 0.277 | 1.258 / 0.281 | 0.204 / 0.025 | 0.283 / 0.142 |
| Generated JSON | 0.805 / 0.730 | 1.958 / 0.821 | 0.631 / 0.044 | 0.429 / 0.194 |
| Opaque | 1.243 / 0.705 | 1.150 / 0.735 | 0.065 / 0.046 | 0.590 / 0.220 |

The packed profile is explicitly a higher-density choice:
neither creation nor full recovery outperforms the solid
peers on these cohorts. The two selected restores also
remain slower in actual observed wall time, despite the
bounded logical byte extents. Retain all low-effort Zstd
results, the additional creation cost versus independent
density, and the opaque size fallback. No physical Windows
storage or CPU speed claim follows from these local Wine
measurements.

### Exact prior-profile and repeatability gate

The final compact implementation recreates all 329 distinct
previously measured native configurations (348 earlier receipts),
including ordinary, practical structured, maximum, portfolio
and density choices, with the same complete archive hashes and
exact original restoration. All 681 research FZC1 configurations
also retain their exact bytes. The independently built literal
native version-16 fixture, prior-version fixtures and staged
selected recovery pass. Optional research OFF and ON builds
produce identical CLI binaries; the tested and rebuilt CLI and
research binaries differ only in PE COFF/debug timestamps.

All 72 same-profile folder observations and six earlier
density archives match their previous complete hashes and
restore exactly. The initial folder measurements contain five
disjoint adverse time ranges on three standard-profile lanes:
authored holdout restore wall (+2.71%), full authored create
wall/internal (+7.36%/+5.33%) and verify internal (+22.76%),
and generated JSON verify wall (+9.00%). A separate 56-outcome
alternating recheck covers every such lane plus the full
structured folder control. All 24 recheck ranges overlap,
including the five initially adverse measurements. The
70 standard single-file and 120 practical creation outcomes
also have overlapping ranges across all 42 and 24 respective
metrics. Retain adverse medians and original observations;
range overlap is not a proof of no performance difference.
Do not retune ordinary paths based on these noisy local
samples. Repeat on the physical reference machine.

The [complete native packed development receipt](../benchmarks/cpu-native-packed-dec06.json)
binds source identities, actual native/peer archive hashes,
per-repetition timings, logical extent and independent readback
evidence, rejected workspace trial, regression ranges and
exact replay counts. This is not a physical Windows or GPU
qualification receipt.

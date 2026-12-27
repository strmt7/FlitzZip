# FlitzZip Implementation Plan

## Current Milestone

Prepare the existing FlitzZip 0.8.0 source for Windows 11 x64. The historical
portable ZIP/MSI and HIP-enabled beta rehearsals below remain engineering
evidence; they are not the current distribution route. The current target is a
zero-upfront-fee Microsoft Store MSIX freeware application with paid features
through the official Store mechanism. No package installation, publication,
version change or paid prerequisite is authorized by this plan.

The explicit `FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE` profile remains off by
default. Stage A qualifies the Windows x64 CPU/GUI source graph without wimlib;
WIM, ESD and SWM are explicitly unavailable in that profile pending a separately
qualified original implementation. Stage B is the private payload and import
closure lane; it is not yet a qualified retail package. Preserve the existing
archive formats, historical engineering route and verified restore contracts.
The maintainer owns real AMD device validation and the decision to publish.
[Current Store route](docs/development/release-implementation-plan.md#4a-current-direct-msix-route) ·
[Coverage acceptance](docs/code-coverage.md#release-acceptance)

Read [agent instructions](AGENTS.md) before execution. Keep one current ignored
continuation note with source identities, evidence paths and the next action.
Completed chronological reports belong in local artifacts and Git history.

## Current Assessment

### CPU competitive diagnostics and hardware handoff

The current practical CPU advantages are workload-specific, not a
claim of general superiority over Zstd:

| Surface | Observed result |
| --- | --- |
| Exact and sparse motifs | Period-three archive: 184 versus 3,122 Zstd bytes; direct native verification 0.021 versus 27.013 ms. |
| Large exact snapshots | 432 MiB tree: 301,991,133 versus 452,997,282 default Zstd bytes; a larger peer window wins near-data ratio. |
| Distant repeated snapshots | Native saves 33% versus Zstd's 256 MiB window and is essentially equal to its 512 MiB-window archive. |
| Real repeated text | 6,315,292 native bytes versus 6,363,758 best tested tuned Zstd; unique text size is effectively equal. |
| Indexed selected recovery | 144 MiB member: 0.302 versus 1.783 s in the disclosed Zstd/USTAR workflow. |
| Alternating compressed blocks | Native internal create about 3.3 times faster than its prior writer; direct verification beats the tuned peer on the alternating mixed/numeric cases, but the tuned peer uses fewer bytes. |
| Native CPU maximum | 45 of 49 actual archives smaller than level nine, four exact size ties; 10.1% aggregate reduction, 39.2% largest saving. Creation costs materially more; 75 standard archive pairs remain byte-identical. |
| Ordinary unique inputs | No universal size or speed win; standalone Zstd remains faster in several comparisons. |

The native hosted Windows CPU package qualification passed through
[`0d99a550`](https://github.com/strmt7/FlitzZip/actions/runs/47552349431),
including the independent non-installed MSVC structured research
build and exact readback contracts. Its component and
[lint](https://github.com/strmt7/FlitzZip/actions/runs/47552349345)
contracts also passed. The subsequent general-corpus documentation
checkpoint `55e6f55c` passes its lint and component contracts.
The exact adaptive maximum research checkpoint `cf0d091c`
passes native Windows CPU package
[validation](https://github.com/strmt7/FlitzZip/actions/runs/47557999619),
[lint](https://github.com/strmt7/FlitzZip/actions/runs/47557999646)
and [component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47557999628).
The product CPU maximum checkpoint `86e6a9cc` also passes
native Windows CPU package
[validation](https://github.com/strmt7/FlitzZip/actions/runs/47561303851),
[lint](https://github.com/strmt7/FlitzZip/actions/runs/47561303884)
and [component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47561303876),
with direct cloud Win64 old-reader comparisons against `ecd3b7c`.
The subsequent separated structured engine checkpoint `0cf87c4`
also passes native CPU package
[validation](https://github.com/strmt7/FlitzZip/actions/runs/47563321342),
[lint](https://github.com/strmt7/FlitzZip/actions/runs/47563321501)
and [component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47563321287).
The configured runtime extension has exact 75 normal and six
maximum native archive comparisons; its hosted package is the
next source checkpoint.
The earlier Python formatter failure was corrected and subsequent
hosted lint runs passed.
The matched cloud correctness suite has no new failure names.
The final hardware-dependent CPU performance, physical storage,
GPU and maintainer release decisions remain separate from correctness.
Use the detailed evidence below for the actual matching boundaries,
control ranges and losing peer lanes.

The native `--force-cpu --cpu-maximum` profile independently compares
ordinary Zstd levels 19 and 22 with the existing requested base
portfolio. It keeps the previous native wire, matches the previous
reader on all 49 maximum archives, and preserves 75 exact standard
archive pairs. Source-tier-aware workspace admission reduces the
8 MiB high-profile worker estimate from about 740 MB to 136 MB
without changing the host threshold. The new general archive sizes
are close to strong Zstd; all 21 tested general 7z ultra archives
remain smaller. [Actual CPU maximum profile](docs/development/cpu-maximum-profile.md)

The reusable structured research owner now separates command handling,
policy metadata, record selection and readback, private context/sample
ownership and independent native tests. Both extraction rounds retain
all 681 actual prior archive hashes; the default product binary is
unchanged. Configured one-shot frames then retain all 681 exact
archive hashes and reduce observed encoder context memory in all 53
maximum-adaptive cases. Clean paired actual-file and decoder-only
repeats have no confirmed broad timing regression. The compact subtype/body and
cooperative checkpoint contracts now pass, with a reusable
codec target independent of scratch CLI and tests. An actual
native payload probe validates the previous archive envelope
on all 87 configurations and selects smaller compact bodies
on 41 of 75 standard and nine of twelve maximum cases.
The product integration now exposes the explicit
`--force-cpu --cpu-structured` option (and combination with
`--cpu-maximum`), with version 12 only for winning structured
blocks. All 87 actual archive sizes match the earlier compact
payload model, and all 87 restore byte-for-byte through the
product and an independent CPU reader. On the 75 standard
configurations 41 are smaller, saving 27,257,593 aggregate
bytes (28.5%); 34 retain exactly the previous archive bytes.
Nine of twelve high-effort comparisons improve, median 43.7%
among those nine, while the other three archive hashes remain
unchanged. All nine high-effort structured winners have the
same complete size using the practical level-nine profile.
The existing standard and CPU maximum-only profiles remain
compatible. [Exact format and admission](docs/native-structured-block.md)
[Native structured evidence](docs/development/structured-profile-promotion.md#native-product-integration-checkpoint)
The complementary pinned ordinary LZMA2 implementation now
adds the explicit `--cpu-portfolio` mode (version 13 when
selected). All 21 independent general archives are smaller
than the prior combined mode and strongest tested Zstd 1.6.0 19/22;
nine structured controls retain exact earlier bytes. All 30
actual archives restore through the product and independent
Python decoder. [Native portfolio research](docs/development/alternate-ordinary-codec-research.md#pinned-sdk-and-native-portfolio-checkpoint)
The native structured selector now reuses the exact measured
base frame size and omits its redundant full-frame call and
unused ordinary/raw record allocation. All 120 matched
practical creates retain exact archive bytes; per-case
median verified creation improves 17.3% internally and
11.4% wall (11/12 workloads improve). Default controls
show no confirmed broad regression.
[Native reference reuse](docs/development/structured-profile-promotion.md#reuse-the-measured-native-base-frame)
Direct CPU CRC verification and exact nearby-frame recovery
now cover both new methods. All five actual archive cases
restore exactly; three constructed repeat cases reduce median
internal verify time 55–85%, with disjoint ranges. Record the
unique and recovery adverse controls rather than claim a general
speedup. [Direct readback checkpoint](docs/development/competitive-performance.md#direct-structured-and-lzma2-cpu-readback)
The complete Canterbury cohort now verifies all 154 real archives:
eight of eleven native portfolio archives beat strongest tested
Zstd, totaling 4.68% smaller; all eleven beat 7z LZMA2 ultra.
The eight PPMd peer wins justify bounded raw-frame feasibility
research rather than a blanket codec replacement.
[Fixed Canterbury comparison](docs/development/alternate-ordinary-codec-research.md#complete-fixed-canterbury-holdout)
The practical peer matrix now covers 216 exact real archives.
All seven structured sources are 9.6–49.9% smaller and 16.4–86.7%
lower in verified-create median wall time than their strongest
measured Zstd lane. Preserve four ordinary size losses, every
low-effort speed loss and slower complete native recovery.
[Practical peer evidence](docs/development/structured-profile-promotion.md#actual-native-practical-profile-peer-comparison)
The bounded PPMd context-model candidate now extends the
separate explicit `--cpu-density` profile with kind 16/version 14,
preserving the earlier CPU portfolio because long-text readback
is substantially slower with this coder. All 432 raw feasibility
frames and 36 actual native archives restore exactly; 14 win with
19.15% median reduction, and the other 22 complete hashes are identical.
The full Canterbury native density profile is now 19.36% smaller than the
best tested Zstd aggregate (10/11 wins) and 0.66% smaller than the
source-matched best tested peer aggregate (9/11 wins).
[Context-model checkpoint](docs/development/alternate-ordinary-codec-research.md#native-context-model-portfolio-checkpoint)
The independent lag/channel CPU research now has a real
native kind-14/subtype-12 extension (version 15 on selection).
All 53 public waveform originals restore exactly and match
the frozen candidate prediction; 44/45 evaluation archives
win against the strongest tested Zstd, 28.01% smaller in
aggregate. Earlier 49 practical controls retain 48 exact
archives and one 39.22% workbook improvement.
[Frozen lag and actual native evidence](docs/development/lag-channel-research.md)
The 168 matched practical peer observations include seven
waveforms whose level-one native archives beat the strongest
tested Zstd size by 5.07–39.46% and median verified-create
wall time by 5.03–35.26%. Preserve the workbook size loss,
level-five skipped loss, low-effort Zstd speed wins and all
full recovery speed losses. All 681 earlier FZC1 and 72 prior
portfolio/density archives retain exact bytes, and the 70
standard profile regression runs have overlapping time
ranges. The complete 53-member workflow (24 exact outcomes)
now produces 15,353,979 native level-five bytes versus
21,323,684 for the strongest TAR+Zstd and 18,644,814 for
solid ultra 7z. Native level one is 20.77% smaller and
94.40% lower in median verified-create wall than the smallest
tested Zstd archive. Retain the substantially faster low-effort
Zstd creation and full recovery outcomes.
The subtype-eight decimal inverse now uses typed integer
planes and sparse bitmap traversal, preserving wire bytes
and exact IEEE reconstruction. All 76 direct paired inverse
cases improve; the ten actual intermediates improve median
inverse time 55.36%. The six-file actual native folder
restores 41.68% faster internally at the median, with
disjoint observed ranges and all archive bytes unchanged.
[Decimal inverse evidence](docs/development/decimal-candidate-research.md#native-decimal-inverse-refinement)
The bounded related-member study now covers six complete
cohorts, 270 exact indexed lab images, 162 actual application
outcomes and 36 complete FZGP scratch images using current
native codecs. Reject the expensive similarity and adaptive
path layouts. The simpler 1 MiB density-group scratch wins
against strongest tested Zstd on all four real source trees
(2.43–10.95% smaller), with 30.40–55.16% savings over the
current native density archives and bounded selected readback.
The actual explicit `--cpu-packed` product now uses existing
CPU codecs, exact independent member fallback, verified
whole-group recovery, a bounded decoded cache and version 16
only on real selection. Compact leader/follower metadata
saves 22 bytes per follower versus the initial native layout.
All six complete native archives restore independently and
through full and selected product operations. The four real
source trees beat strongest tested Zstd by 2.46–10.49% and
previous native density by 29.07–55.17%; the complete
847-member tree is 1,713,358 bytes with a logical p95
selected extent of 241,797 bytes. Retain the generated JSON,
opaque and narrow Libarchive 7z losses. Opaque fallback
preserves the prior density archive exactly. Reject the
reused-workspace candidate: despite exact archive hashes,
it regresses opaque verified-create performance for small
source-only gains. No prior profile changes by default.
The 90 repeated peer workflows confirm the size gains but
retain slower creation, full and selected recovery wall time.
All 329 prior native configurations, 681 research archives,
six ordinary density folders and 72 ordinary folder outcomes
remain exact. Recheck all initially disjoint adverse folder
ranges (56 additional exact outcomes); every recheck range,
all 70 standard controls and all 120 practical controls
overlap. Physical timing remains unqualified.
[Detailed implementation and evidence](docs/development/grouped-member-research.md)
The independent native index-only study now covers nine
complete real/synthetic folder cohorts, 72 exact plain-frame
and 72 exact metadata-lane scratch images, plus 42 actual
long-window and new ordinary peer workflows. Fixed effort-nine
plain index compression wins complete size on eight of nine
against strongest Zstd. A bounded exact lane representation,
selected only for another 3% stored-index reduction, makes
the nine packed scratch archives smaller than all measured
Zstd and solid 7z peers, including both opaque controls
(narrow margins retained). It saves another 40.24% of
aggregate stored index bytes versus plain frames. The actual explicit
`--compact-index` CPU option now uses version 17 only when
selected, a bounded 4 KiB–8 MiB index, one configured
pinned-runtime frame, exact ordinary index recovery and
optional lane inverse. All eighteen actual native archives
independently reconstruct their complete previous wire and
restore exact full/selected originals. All nine actual
packed-plus-compact archives beat the strongest measured
complete Zstd and solid 7z sizes. The real source-tree
advantages versus Zstd are 4.09–14.16%, generated JSON
11.66%, and tiny opaque 3.14%. The 108 matched optional
index outcomes retain exact hashes and all full-restore
ranges overlap; preserve the optional raw/opaque internal
verification cost (roughly 10–20 ms). All 329 existing
native and 681 research replays, 72 ordinary folders and
six existing density plus six packed folders remain exact.
The 42 additional folder rechecks resolve all disjoint
adverse ordinary ranges; standard70/practical120 have no
disjoint adverse ranges. Retain narrow 7z margins and
deferred physical performance qualification. All eighteen
lower-effort1/5 archives reproduce the exact effort-nine
hashes on the nine frozen folders; 54 matched verified-create
outcomes show lower level-one medians on all nine, five
disjoint real-source ranges (7.08–11.48% wall reduction).
Keep the density default nine and recommend explicit lower
effort only with workload-specific verification.
[Complete index research and promotion plan](docs/development/compact-index-research.md)
The original-member history research now covers four
frozen histories, 32 exact independent prefix images and
compact recipes, 56 actual latest-native/long-window/solid
peer workflows, and 44 actual packed-base hybrid images.
Reject standalone per-file prefix framing (51.65–62.73%
larger than strongest Zstd on real histories) and incomplete
one-hop variants. The fixed bounded two-hop path-major
literal-slab representation at 4 MiB beats strongest
measured Zstd by 4.74–12.67% and solid 7z by 2.38–10.68%
on all three real source histories. The 1 MiB variant
beats Zstd on all three with smaller selected extents.
Retain opaque wrapper losses and the larger slab's
selected decoded/read amplification. Advance a separately
explicit native history-density layout, bounded source
spool, direct literal slabs and exact earlier-unit references,
with exact ordinary fallback and actual pinned-runtime
product/recovery gates. The reusable pinned CPU prefix
foundation is now implemented: 298 actual original pairs,
596 actual ordinary/prefix frames, all independently exact
and byte-identical to the distinct 1.6.0 research encoder.
Nine actual prior folder hashes and 70/120 earlier profile
controls remain exact with overlapping ranges. Continue
with the direct version-18 unit/slab recipe and public CPU
inspection, verification, full and selected recovery. Both
independent raw/compressed recipes recover exactly; 17 focused
tests, nine prior folder hashes and 70 standard controls pass.
The public explicit `--cpu-history` source-spool writer now compares
actual complete candidates against packed-plus-compact fallback.
All 56 source-matched direct-root native/peer workflows, four complete
Zstd patch-reference peers and six independent version-18 archives
restore exactly. At 4 MiB on the
three real histories, native is 5.03–13.13% smaller than strongest
measured Zstd and 2.69–11.15% smaller than solid 7z; 1 MiB reduces
selected work with retained narrow 7z loss. Both opaque archives
retain exact ordinary fallback bytes. Density creation and full
restore are slower. The exact monotone incumbent-size cutoff now
retains all eight prior history images in 37 actual runs, with
25.63–50.26% less 4 MiB verified creation time in matched real
history measurements. The optional complete native candidate probe
now compares 48 policy trials: 36 exact formed candidates, 12 opaque
no-reference fallbacks, and all six density archive hashes unchanged.
Prefix effort 9 with standard slab effort 9 cuts candidate-only
creation 84.09–89.04% and stays 9.37–10.45% smaller than measured
long-window Zstd 5, but remains larger than strongest-size Zstd.
The separate `--cpu-history-fast` complete product workflow now has
48 actual matched level-5/level-1 runs with exact practical candidates
and ordinary fallback. At 4 MiB, the three real practical archives are
49.83–61.33% smaller than their own standard streaming-dedup+compact
incumbents and verified creation is 90.22–94.04% lower than earlier
density cutoff, 23.67–54.77% lower than strongest-size Zstd, at the
retained 14.03–19.65% size tradeoff. All eight effort-1/5 hashes exact;
default effort 5 remains. Eight density archives, nine earlier folders
and 70/120 ordinary controls remain byte-exact, with all 21/24 timing
ranges overlapping. Native staged restoration now writes into its
existing operation-owned private tree rather than reserving a second
per-file staging target. All 98 actual baseline and 196 matched
restores are exact; 13 of 14 staged medians improve and all 14 direct
full-restore ranges overlap. Thirty additional direct controls have
exact output and overlapping ranges, with nearly equal largest-history
medians. Eight density archives, nine earlier folders and 70/120
ordinary controls remain byte-exact; all 21/24 control timing ranges
overlap. Retain adverse samples and separately
measure final merge work with native and compatibility formats.
[Restore publication checkpoint and next steps](docs/development/native-restore-publication.md).
The first hosted package restore exposed lost extended-length path
spelling for a staged native member. The narrow correction preserves
the admitted Windows I/O path, with actual long private-member
readback and the existing hosted full-merge gate. Corrective commit
`c5ddcd0` passed the full hosted CPU package workflow; resume further
publication changes independently.
The final quarantine merge now flushes and moves each completed private
file directly on Windows, with ordinary direct and non-Windows
publication unchanged. All 196 matched native and 56 compatibility
workflows recover exact bytes; 13/14 native and 8/8 compatibility
staged medians improve with the previously qualified long-path
correction retained. [Final merge evidence](docs/development/native-restore-publication.md#stage-2-remove-redundant-final-merge-work).
The first hosted build rejected the new timestamp test's file-clock
conversion; test-only correction `74e77de` uses the existing relative
fixture pattern and passes the full hosted CPU package
[workflow](https://github.com/strmt7/FlitzZip/actions/runs/47625873725),
including actual portable/installed restoration.
Then evaluate bounded literal-layout and earlier-alias/renamed-base
candidate policies using complete exact version-18 images, with
existing default/practical/density bytes unchanged until measured
promotion. [Recent primary research](docs/benchmark-research.md#bounded-layout-and-historical-base-selection).
The additional Zpaqfranz 66.1 peer now has 20 exact complete workflows.
Native practical is 17.61–19.00% smaller than its default on real
histories, but native density remains 7.18–17.98% larger than the peer's
method 5. Earlier native full/selected
density recovery has a large timing advantage over method 5, with
physical and matched timing deferred. Retain both size/speed losses.
The 64 actual hybrid policy workflows are now exact (48 formed,
16 opaque no candidate; 12 prior baseline hashes exact). Fixed
prefix9/density1/5/9 complete hashes match on all six lanes but
timing is mixed, so no numeric hybrid promotion. Next compare
standard slab + explicit PPMd trial subsets and exact exhaustive
order. All 64 actual PPMd policy workflows are now exact; the 4 MiB
single-order candidates are 2.22–12.76% smaller than strongest tested
Zstd with 77–84% lower candidate creation time than density, retaining
a 0.42–2.95% density size tradeoff. The two-order policy exactly
matches exhaustive output on all six real lanes. The additional
24 numeric policy trials preserve all six single-order archive hashes
at slab effort one; five timing observations improve, one is adverse.
Choose prefix9/standard1/order12 for the complete explicit product
comparison, not a default change. All 8 density, 9 folder and 70/120
ordinary controls remain exact, with 21/24 timing ranges overlapping. Then evaluate alternate placement, earlier-base,
block-sorting and larger segmented-history research.
[Stronger peer and policy plan](docs/development/versioned-member-research.md#stronger-versioned-archive-peer).
The unadjusted official Zstd 1.6 `--max` workspace estimate is
16.005 GiB, beyond current available memory; defer that tier.
No existing default or GPU changes.
[History research and staged native implementation plan](docs/development/versioned-member-research.md)
Keep defaults unchanged and defer physical CPU/GPU
qualification until the reference machine is available.
[Reusable engine checkpoint](docs/development/structured-profile-promotion.md#reusable-engine-checkpoint)

The optional non-installed research now materializes exact structured
archives: six actual numeric/table sources are 27–48% smaller than
stronger tested Zstd, four original JSON sources are 9–50% smaller,
and verified creation beats those high-effort lanes. Low-effort
Zstd and full restore still expose adverse performance. These are
development-only FZC1 files, not installed FLZIP results. The
[structured-profile promotion plan](docs/development/structured-profile-promotion.md)
defines the native-machine, memory, version, integration and
compatibility gates before any product adoption.

The native CPU writer now recognizes exact short patterns in the existing
wire encoding. In a controlled comparison, the 32 MiB period-three input
shrank from 3,292 to 184 archive bytes (standalone Zstd: 3,122) and a valid
flat-color BMP shrank from 4,944 to 1,048 bytes (Zstd: 4,717). Seven
non-pattern controls retained byte-identical complete old/new archives.
The production RAM-only benchmark measured lower codec work on exact
patterns and uniform blocks; control timing ranges overlap. All 198
application readbacks and 108 memory-only records passed. Standalone Zstd
still wins whole-process time in these short cloud measurements.
[Pattern crossover evidence](docs/development/competitive-performance.md#native-cpu-short-pattern-crossover)
A separate trial-buffer allocation experiment did not establish a broad
benefit across random and opaque controls; the existing production
workspace is retained. Its independent unequal-block oracle test remains.
[Trial evidence](docs/development/competitive-performance.md#rejected-scratch-allocation-trial)

The next CPU shortcut selects existing sparse motifs only when their
complete payload beats a mathematical Zstandard frame-size floor.
The 8 MiB 37-change control fell from 911 to 299 bytes (Zstd: 815)
and the edited flat-color BMP from 5,060 to 1,190 (Zstd: 4,787).
Eight controls remained byte-identical; 252 application readbacks
and 180 RAM records including two 64 MiB holdouts passed.
The independent package reader now covers both Pattern and Sparse
pattern alongside Raw, Fill, Deflate and Zstd.
[Sparse crossover evidence](docs/development/competitive-performance.md#native-cpu-sparse-pattern-crossover)

The wider-motif proof extends the native pattern path up to the
existing 256-byte limit without changing the wire format or the
previous short-prefix behavior. An 8 MiB fixed-record CSV now uses
170 archive bytes versus 828 from standalone Zstd; a 16 MiB
period-256 control uses 363 versus 1,815 bytes. Nine complete
archive cases improved and ten controls remained byte-identical.
All 342 archive readbacks and 216 memory-only records passed.
[Wider motif evidence](docs/development/competitive-performance.md#wider-exact-and-sparse-record-motifs)

Exact adjacent CPU block reuse now eliminates duplicate expensive trial
compression without changing complete archive bytes. On 64 MiB controls,
opaque repeated-block codec time fell from 111 to 37 ms, mixed repeated
blocks from 650 to 132 ms, and the latter application median from 832 to
293 ms (standalone Zstd: 260 ms). All eight baseline archive pairs are
byte-identical; all six control timing ranges overlap. Ten Hyperfine
version-only launches expose the separate Wine startup gap (95 vs
12 ms). Repeat on native Windows with WPR before proposing loader changes.
[Adjacent-block evidence](docs/development/competitive-performance.md#exact-adjacent-block-trial-reuse)
The related in-place batch prototype improved isolated codec work but
not the complete archive workflow across both real file-tree series.
Retain the original batch path and its added independent regression test.
[Batch trial evidence](docs/development/competitive-performance.md#rejected-in-place-batch-reuse-extension)

The current standalone comparator provisioner now supplies official
Zstd 1.6.0 and Windows x64 Hyperfine 2.0.0 separately from the existing
compatibility and Neutron tools. Both online and offline provisioning
were exercised, including exact-cache refusal controls. Actual Windows
Hyperfine under Wine confirmed the startup gap (90.51 vs 12.22 ms in
five raw version-only samples). The product runtime is unchanged.
[Current comparator procedure](docs/comparative-benchmark-methodology.md#replacement-input-manifest)
The existing complete-size comparison now exposes opt-in exact/sparse
64-byte motifs, repeated/near 8 MiB opaque blocks, all nine mapped Zstd
efforts and the current standalone peer without changing its defaults.
A 32 MiB single-effort matrix fits the unchanged 512 MiB conservative
write limit; the 64 MiB paired case does not. The matrix admission and
readback counts are independently exercised without writing fixtures.
[Size-only reproduction](docs/comparative-benchmark-methodology.md#replacement-input-manifest)

The December 5 comparison used current 7-Zip 26.06, standalone Zstd 1.6.0,
Hyperfine 2.0.0, DiskSpd 2.3 and fio 3.43. All 56 measured/preflight
application readback checks matched. The 305-file ZIP and its single TAR
input favor the peer tools on elapsed time; Zstd sizes are effectively
equal. These short RAM-backed Wine measurements are diagnostic only.
DiskSpd and fio successfully measured buffered RAM reads, not physical
storage. The benchmark importer now checks exact Hyperfine 2 command
identity, successful samples and units without altering the pinned GPU
workflow. A paired 64 MiB control and the product phase telemetry identify
whole-process overhead as a separate native Windows investigation; all 48
additional operations passed independent byte checks.

Before beta publication, run sustained native Windows compatibility and
FLZIP comparisons on the intended hardware, splitting codec and publication
costs, preserving exact recovery and including both winning and losing
workloads. First establish native storage read baselines with owned files,
then compare occupancy, few-large-file and many-small-file profiles with
the same storage and CPU configuration. Do not replace a stable archive
path based on short cloud samples; GPU and final hardware qualification
remain with the maintainer.
[Detailed results and reproduction](docs/development/competitive-performance.md#december-5-cpu-application-and-storage-diagnostics)

An additional empirical holdout used the pinned, permission-reviewed
three UCI household-power excerpts (62,914,418 bytes). All 72 source
readbacks and matched old/new complete archives passed. All six old/new
timing ranges overlap; the two higher candidate medians remain in the
record. Native efforts 1 and 5 give identical sizes here, while peer
level 5 gives larger outputs than peer level 1. The native size benefit
against best tested peer level 1 is only 0.036–0.044%, and the peer
wins application elapsed time. Preserve the monotone native effort
policy, but plan native performance work around the full observed
speed/size frontier rather than the same nominal effort alone.
[Empirical holdout](docs/development/competitive-performance.md#empirical-household-power-holdout)

Exact adjacent CPU Zstd frame restoration now reuses already completed
output only after matching the complete frame and decoded length, inside
one validated worker range. The one-worker repeated mixed decode median
fell from 27.42 to 8.75 ms, repeated numeric from 62.24 to 12.00 ms,
and four-worker repeated numeric from 25.33 to 14.42 ms. All 576
isolated decoder readbacks and 213 actual archive restores passed.
Old and new writers produce identical archives. All control timing
ranges overlap; retain the higher opaque and near-data application
medians and their follow-up results. Peer Zstd remains faster in short
whole-process comparisons.
[Decode reuse evidence](docs/development/competitive-performance.md#exact-adjacent-cpu-frame-restoration)

Contiguous raw CPU restore windows now transfer the already admitted
payload allocation into the completed decoded result instead of
allocating a second full output buffer and copying it. CRC, ordered
consumption and staged publication remain intact. Across two
application series (252 readbacks), 64 MiB unique opaque internal
restore fell from 87.7 to 63.6 ms and 100.8 to 65.2 ms; the 192 MiB
two-worker internal restore fell from 190.1 to 153.5 ms. Control
ranges overlap; retain the mixed-window adverse median and the
near-neutral 64-file result. Standalone Zstd remains faster end to
end in the two peer measurements.
[Raw window evidence](docs/development/competitive-performance.md#transfer-ownership-of-contiguous-raw-cpu-restore-windows)

Ordinary native CPU verification now decodes into worker-local scratch
and combines independent CRCs without allocating a full decoded window.
The nine compressed application internal timing ranges do not overlap:
unique numeric improves 117.0 to 96.8 ms at one worker and 89.3 to
55.4 at four; repeated numeric improves 71.5 to 32.0 ms. The two
application series cover 315 successful verification/verified-create
operations plus independent complete readbacks; control ranges overlap.
In a separate 300-record same-process verification diagnostic against
the official Zstd 1.6.0 DLL, repeated mixed is 9.69 versus 35.32 ms
and repeated numeric 13.63 versus 77.86 ms. Unique, near and mixed-kind
peer medians remain lower; do not generalize the repetition wins.
[CPU CRC evidence](docs/development/competitive-performance.md#verify-ordinary-cpu-blocks-without-a-full-decoded-window)

Direct exact/sparse motif CRC composition further removes unnecessary
materialization from CPU verification. Across 294 application operations,
the 64 MiB four-byte motif verifies internally in 2.24 ms instead of
45.10; the 32 MiB period-three case in 2.19 instead of 26.88.
The independent same-process Zstd DLL protocol recorded 360 checks,
including 0.021 ms native versus 27.013 ms peer on period three and
9.91 versus 40.07 ms on the valid flat BMP. The ordinary/mixed/over-budget
controls and their follow-up ranges overlap; retain the fill loss
and edited BMP overlap. These are format-specific checksum capabilities,
not whole-process or general-purpose compression superiority.
[Motif CRC evidence](docs/development/competitive-performance.md#direct-crc-composition-for-exact-and-sparse-cpu-motifs)

CPU FLZIP now supports an explicit 24–384 MiB exact-file reuse
cache while keeping the default 24 MiB / 8 MiB-per-file policy.
At 192 MiB a four-file 256 MiB repeated/near snapshot set shrank
from 268,436,355 to 134,218,627 bytes and verified create from
0.913 to 0.622 s. All 24 complete prior-reader restores and four
selected restores passed; all default and unique control archive
hashes agree. The larger-cache unique median is higher and the
option remains explicit. The 384 MiB bound restores 128 MiB
duplicates exactly. Default Zstd and 7-Zip archives are about
268 MB, but both tuned long-window peers are about 67 MB on this
near-data case. Preserve the wire format and defer any new
cross-file delta representation to a separate design/qualification
decision.
[Large deduplication evidence](docs/development/competitive-performance.md#explicit-larger-exact-file-deduplication-cache)

The exact-file cache now retains its source snapshot through CPU
encoding instead of copying it first. All-raw results transfer
the original allocation through the ordinary writer and reclaim it
after the write. Across 60 verified creations and prior-reader
restores, complete archive hashes match; the large opaque snapshot
median is 0.835 to 0.693 s. All six application timing ranges overlap.
The 288-record isolated comparison shows lower medians on all eight
inputs, including 59.17 to 37.18 ms on repeated opaque data and
129.78 to 107.74 ms on unique opaque data. The default non-deduplicating
writer and existing host admission limits are unchanged.
[Snapshot ownership evidence](docs/development/competitive-performance.md#retain-the-exact-file-snapshot-through-cpu-encoding)

Retain value initialization on archive payload reads. The exact-read
allocation trial passed 224 verify/restore operations but the
192 MiB queued opaque verification median rose from 98.7 to
218.4 ms with disjoint timing ranges. There is no demonstrated
general advantage, so no production change is carried forward.
[Read-allocation trial](docs/development/competitive-performance.md#rejected-uninitialized-payload-read-allocation)

Owned CPU encoding now calculates independent source CRCs within the
same admitted worker limit as its codec phase, joining all checksum
tasks before encoding. The final RAM-only comparison has 160 complete
byte validations and the application series has 190 prior-reader
restores with identical old/new archive hashes. Four-worker isolated
medians improve from 55.7 to 41.2 ms on repeated opaque, 25.6 to
14.6 ms on fill and 27.4 to 15.8 ms on four-byte records; the remaining
timing ranges overlap. The one-worker and small-input checksum paths
remain serial.
[Source checksum evidence](docs/development/competitive-performance.md#parallel-independent-source-checksums-within-the-admitted-cpu-budget)

Explicit streaming exact-file deduplication now extends reuse beyond
the in-memory cache and one-chunk limit without a new wire version.
It admits a fixed 1,024-entry hint table, uses sampled and full source
CRCs only to shortlist, and proves equality against the earlier private
archive extent one decoded block at a time. The ordinary path is unchanged.
All 72 matched verified creations and prior-reader full restores pass,
plus selected recovery of a 144 MiB shared entry. A 432 MiB repeat/near
tree shrank from 452,986,077 to 301,991,133 bytes; the compressed
repeat tree fell from 42,973,969 to 21,487,454 bytes and the verified
create median from 3.278 to 2.129 s. All default and unique control
archive hashes agree. The
[native Windows CPU package run](https://github.com/strmt7/FlitzZip/actions/runs/47517110673)
for `52f18d4` passed, including streaming smoke; physical-storage
measurements remain required before release.
An unrelated-middle holdout confirms the same 144 MiB saving
against Zstd's larger 256 MiB window; its 512 MiB-window archive
is effectively equal in size. A 256 MiB-window peer beats native
exact reuse on near data. Both winning and losing tuned lanes
are retained, not generalized to all workloads.
On the distant holdout the exact same selected 144 MiB file
restored in 0.302 s from FLZIP versus 1.783 s through a Zstd
512 MiB-window USTAR streaming pipeline; all 28 selected/full
readbacks matched and the timing ranges were disjoint. This
is a practical archive workflow comparison, not a pure codec
speed claim. A complete rebuild of the 83 available cloud
C++ objects ran 1,236 correctness tests with the same 21
Wine/SDK failure names as the 1,225-test baseline.
[Streaming reuse evidence](docs/development/competitive-performance.md#streaming-exact-file-reuse-beyond-the-snapshot-cache)

CPU restoration and contiguous raw verification now reuse the
bounded independent parallel CRC routine after materialization.
All 428 application verify/restore operations, 320 RAM-only
validations and 672 isolated owned-decode checks pass. Four-worker
raw restore improves from 80.8 to 70.1 ms, confirmed at 75.5 to
63.0 ms; the final RAM-only repeated mixed median improves from
39.3 to 24.3 ms. Single-worker application ranges and all isolated
controls overlap, while an adverse one-worker opaque RAM-process
range remains recorded. The exact serial branch and existing
GPU checksum policy are retained.
[Restore checksum evidence](docs/development/competitive-performance.md#parallel-cpu-restore-and-contiguous-raw-checksums)

Sequential forced-CPU encoding now recycles a completed all-raw
payload allocation for the next source window, and streaming
deduplication reuses its source buffer across each comparison pass.
Compressed-source lifetimes, non-inline and one-window paths remain
unchanged. Both 150-create series passed independent prior-reader
restores and matching complete archive hashes. Final 192 MiB raw
internal creation medians improve from 0.565 to 0.527 s at one
worker and 0.402 to 0.388 at four; the compressed streaming-repeat
median improves from 2.124 to 1.994 s with disjoint ranges.
All other final ranges overlap, including the adverse numeric and
compressed-unique medians.
[Source allocation evidence](docs/development/competitive-performance.md#recycle-completed-source-allocations-without-extending-compressed-lifetimes)

An independently pinned real-data snapshot holdout uses the three
licensed UCI household-power excerpts. Streaming reuse and an
admitted 64 MiB memory cache produce the same 6,315,292-byte
repeated-file archive (default: 9,487,814; best tested Zstd
long-window: 6,363,758). All 48 native and eight peer readbacks
match; unique archives are byte-identical across native policies.
The RAM cache is faster for this eligible repeat, while streaming
does not retain full source snapshots. Peer raw creation is faster
than verified native creation and effort one already yields the
same native size as effort five.
[Real snapshot evidence](docs/development/competitive-performance.md#empirical-streaming-snapshot-holdout)

Bounded two-back CPU block reuse extends exact adjacent encoding,
restoration and checksum shortcuts to alternating blocks. The second
probe is disabled after two misses until a confirmed exact reuse.
Across both application series, all 320 creates, 320 verifies and
320 independent restores pass, with identical complete archive hashes.
Final one-worker alternating mixed/numeric internal creation improves
from 1,017.1/1,235.0 to 310.2/377.2 ms. Raw/Zstd mixed-window
creation improves 711.6 to 293.9 ms. The two-series RAM results and
486 exact prior/current same-process decoder checks retain all
controls, including an adverse process-memory raw result not
reproduced by the exact dual-build probe. The official Zstd DLL
comparison confirms faster native verification of the alternating
mixed and numeric tuned-window frames, while their peer archives
remain smaller.
[Recent-block evidence](docs/development/competitive-performance.md#bounded-two-back-exact-cpu-block-reuse)

#### Next native-machine competitive decisions

1. Produce the ordinary CPU Release assembly and retain the exact build
   receipt, executable hashes, peer versions, CPU/RAM configuration and
   native block size. Do not use the cloud Win64 cross-build for claims.
2. Record WPR traces for version-only invocation, small standard Zst,
   opaque input, repeated mixed blocks and a representative large-file
   create/extract. Compare cold and warmed runs; partition initialization,
   source processing, codec work and verified publication. Change module
   loading only if native evidence identifies a material cost and the
   full portable/installed/repair lifecycle remains intact.
3. Record complete bytes on bounded native FLZIP versus Zstd cases
   (structured motifs, sparse changes, exact repeats, near repeats and
   opaque controls). Compare independent licensed real inputs as well
   as synthetic ones. Use the RAM-only memory benchmark for sustained
   encoding and decoding speed across efforts, worker counts and block
   sizes. Keep codec throughput distinct from application wall time.
4. Compare complete ZIP and solid/non-solid 7z archives on mixed file
   trees and selective restores. Retain input manifests, hashes, exact
   command switches and observed variability. Separate complete-size,
   selected-member and full-recovery results; no universal ratio claim.
   Use the [admitted streaming-deduplication comparison](docs/comparative-benchmark-methodology.md#large-streaming-exact-reuse-comparison)
   to repeat both near and unrelated-middle snapshot cases; inspect its
   cumulative write plan before choosing large physical-storage runs.
5. Accept a performance patch only after real readbacks and control
   results support it. Do not trade unique/mixed input performance,
   divergent archive bytes or metadata correctness for narrow wins.
   Retain rejected variants as evidence, not default code. Complete the
   maintainer-owned AMD/GPU, native high-end timing and release gates
   before publishing.

#### Next versioned competitive architecture, after the baseline

The remaining large ratio gap is partial/near repetition, not exact
whole-file reuse. Do not convert the current release wire into an
experimental reference format merely to win one synthetic fixture.

1. Freeze the existing reader/writer baseline, the best tuned Zstd
   windows and named source manifests. Include exact, near, shifted
   and unrelated snapshots, ordinary unique files and independently
   licensed real backup/structured data holdouts.
2. Prototype a size-only subfile-reference catalog outside the
   production wire: compare fixed-block and content-defined grouping,
   exact match proof, full metadata/reference costs and selected
   recovery read amplification. Measure a bounded partial-delta
   alternative separately. Reject hash-only equality and unbounded
   source retention. **December 5 result:** 72 complete scratch
   archives, 48 native/peer archives and independent readbacks establish
   the size/selected-read tradeoff. The aligned delta nearly halves native
   streaming size but ties tuned Zstd; shifted text and real project
   history favor the tuned or patch peer. Keep this rejected wire outside
   the product. Future partial reuse needs finer references or a bounded
   base dictionary and a separate changed-member recovery holdout.
3. In a separate CPU prototype, evaluate reversible numeric
   byte-plane/shuffle and delta candidates against the best ordinary
   Zstd frames. Count complete headers and transformations, preserve
   exact original bytes and independent source CRC, and retain the
   ordinary frame when a candidate is not smaller. Do not repurpose
   existing GPU-named stage IDs to carry a new CPU codec contract.
   **December 5 result:** the isolated reversible numeric experiment
   improves actual terrain and sea-temperature grid sizes against
   high-effort peers; it provides no general win on household binary
   measurements or project data. A non-installed C++20 development
   target now implements checked reversible byte/bit planes, modular
   delta and XOR, bounded sample selection and exact record readback.
   Existing FLZIP format, production CLI and default compression are
   unchanged. [Experiment and commands](docs/development/cpu-candidate-research.md)
   A further bit-verified decimal-origin and inferred interleaved-lag
   experiment addresses the earlier household losses and adds two
   independent licensed air-quality site holdouts. Compact integer planes,
   original exception words, exact bit reconstruction and bounded
   shared sample selection are implemented only in the non-installed
   probe. All ordinary/unique controls remain explicit. Do not deploy a
   decimal wire without canonical cross-reader IEEE reconstruction and
   native machine evidence. [Follow-up](docs/development/decimal-candidate-research.md)
   A literal-column follow-up preserves every original CSV byte rather than
   comparing derived arrays to literal text. Actual complete scratch archives
   beat best tested Zstd by 29–42% on the three household excerpts and two
   independent station CSVs, also beating the reviewed OpenZL v0.3.0 typed
   CSV profile by 4–23%. Both independently chosen transportation CSVs
   also win (21–36% versus Zstd, 7–16% versus OpenZL). A mixed-scale
   lexical follow-up adds 3–15% size savings on the two station and two
   transportation files while retaining all earlier fixed-policy sizes.
   OpenZL defeats the
   native candidate on five of ten
   real binary arrays, including both ERSST grids. A bounded frequent-word
   palette research policy now addresses three of those grid losses while
   preserving the earlier hybrid candidates through actual per-block
   selection. [Palette research](docs/development/palette-candidate-research.md)
   The separate actual FZC1 development writer/reader materializes the
   modeled records; 336 native actual files and a second byte-identical
   independent reader series pass. Actual verified creation on six real
   structured sources is 2.3–55 times faster than high-effort Zstd while
   producing 27–48% smaller complete archives. Ordinary level one and
   restore still favor Zstd; this is not shipping performance.
   The direct/compact literal row decoder retains exact archive hashes,
   removes a redundant full decoded block and reduces mixed lexical
   retained stream data and restore/verify time. Ordinary controls and
   the separate strong-PC qualification remain mandatory.
   [Actual research archives](docs/development/scratch-archive-research.md)
   The explicit unified portfolio now selects the exact smaller
   numeric/palette or literal record per block, using one ordinary
   baseline and shared sample frames. Benchmark automatic dispatch
   on heterogeneous sources and ordinary fallback before considering
   a faster admission gate or an explicit installed policy.
   [Unified portfolio](docs/development/portfolio-candidate-research.md)
   Its actual peer repeat also compares OpenZL v0.3.0 generic LZ,
   with structured complete sizes 29–61% smaller than level 7.
   Exact wide-word sample pruning avoids sorting only when a
   conservative frequency bound proves the palette cannot qualify.
   All earlier family and portfolio archives remain byte-identical.
   [Sample bound and measurements](docs/development/palette-candidate-research.md#exact-wide-word-sample-rejection)
   A bounded digit-marker skeleton extends the exact portfolio to
   irregular and single-line original JSON, retaining every digit
   spelling and literal byte. The independent original USGS/NOAA
   holdouts give actual complete files 9–10% and 47–50% smaller
   than tuned Zstd. Keep the original portfolio as a separate
   reference. Explicit adaptive admission retains all original
   portfolio winners and all measured JSON/mixed extended wins;
   it deliberately gives up two extra household level-one gains.
   Its table verified creation is 24.5% lower internally than
   exact extended admission across seven cases. Qualify inverse
   working set, admission and full/selected recovery before adoption.
   [Digit-marker research](docs/development/marker-candidate-research.md)
   The broader 21-file source/prose/workbook/database holdout
   still favors stronger Zstd in complete actual sizes. Three
   independent exact text/context trials and binary holdouts
   do not justify new default codecs. Benchmark a separately
   labeled maximum-ratio ordinary fallback without increasing
   practical-profile effort. The explicit v10 reference compares
   the exact extended portfolio with same-geometry ordinary
   levels 19 and 22, retaining the smallest per-block payload.
   Its separate v11 high-admission experiment skips high frames
   only after a structured record saves at least 30% against
   base ordinary. Across 53 measured configurations it retains
   every exact maximum archive hash and eliminates 234 of 368
   high-frame trials; future independent cases can still differ.
   [Maximum-ratio research](docs/development/maximum-ratio-research.md)
   The native CPU maximum route now supplies an actual high ordinary
   baseline without a format change. Compare future structured
   candidates against both native maximum and tuned standalone peers;
   22 structured scratch files still save over 5% against native
   maximum (median 36.9% among those). Separate the reusable codec
   owner from the research CLI, freeze its exact input/output contract,
   account for all temporary allocations and retain the now-confirmed native
   versioned integration evidence. Compare the actual profile against ordinary
   high effort and selected structured peers before product release.
   [CPU maximum](docs/development/cpu-maximum-profile.md)
   [General text and binary trials](docs/development/text-candidate-research.md)
   The next raw LZMA2 feasibility tests all 21 independent general
   sources and nine structured controls with exact restoration.
   Its modeled wrapper is smaller than the strongest FZC1 ordinary
   reference on all 21 general inputs (median 3.8%, max 25.8%),
   but loses every structured control. The pinned native SDK encoder now provides a separately admitted
   ordinary alternative in the explicit complete CPU portfolio, with no
   new runtime dependency and no change to the existing CPU maximum wire.
   Actual archives beat the strongest tested Zstd on 21/21 general
   inputs (median 3.76%) and keep the nine structured winners exact.
   [Alternate ordinary codec research](docs/development/alternate-ordinary-codec-research.md)
   Keep the remaining losses and
   ordinary text/binary controls, not just wins. [Literal and peer evidence](docs/development/literal-column-research.md)
4. Advance a prototype only if it establishes a substantial complete
   archive advantage on independent real holdouts, not just a
   single repeated synthetic sequence. Record memory, creation,
   verification, full and selected recovery costs against both
   default and explicitly tuned peers. Keep the default path unchanged.
5. Retain the separate explicit versioned reader/writer only after that
   evidence: bounded extent/reference table, deterministic publication,
   exact decoded lengths and CRCs, independent reader and fixture
   interoperability, old-reader compatibility decision and migration
   story. Qualify CPU on native hardware before considering GPU
   integration; the maintainer decides when a new format or beta ships.

**Numeric candidate promotion sequence (not release work yet):**

1. Build the optional native research target on the strong PC. Use the
   tracked [exact input manifests](docs/benchmarks/corpora/cpu-research-dec05.json)
   and fresh licensed independent binary holdouts; compare actual complete
   file bytes against Zstd default and tuned levels 1, 5, 9, 19 and 22.
   Keep derived arrays separate from literal input files and explicitly
   preserve the earlier equal-length household losses, new decimal-origin
   comparisons and adverse ordinary controls.
2. Measure sustained RAM-only native create and restore-plus-CRC,
   workspace and full process memory with independent record verification.
   Use the standard-library driver with optional actual FZC1 materialization
   for verified file sizes and whole-operation timing, keeping these
   development files separate from installed FLZIP compatibility.
   Sweep 64 KiB through 8 MiB block sizes and ordinary application worker
   budgets; compare the eventual sample policy and plain baseline at the
   same achieved ratio, not only the same numeric level. Keep high-effort
   peer frames and exact static/archive byte manifests. Profile the sample
   gate, byte-plane and bit-transpose kernels before optimizing them.
3. Decide whether an explicit structured-numeric creation policy can
   justify a new version. It must retain ordinary native blocks when
   no gain is measured and have an independently bounded per-worker
   scratch estimate. Existing default archives and all older reader
   behavior remain unchanged. No file-extension or type guess is enough
   to activate the default path.
4. If approved, specify a separate CPU transform block, exact width and
   prediction metadata, original and transformed extents, reversible tail
   convention and checksum semantics. For decimal-origin records, define
   exact integer ranges, scale/lag, exception bitmap/order, and canonical
   round-to-nearest IEEE conversion across independently built readers. Keep the existing GPU stage IDs and versions
   unchanged. Define old-reader refusal/upgrade behavior before writing
   the new wire. Implement a serial CPU reader/writer with complete
   independent byte readbacks before worker integration; do not add
   recursive transform chains or an implicit external dictionary.
5. Integrate the explicit policy into native batch creation, extraction,
   verify and exact-member recovery with ordinary-format interoperability
   kept separate. Qualify original and transformed payloads, mixed
   raw/fill/Zstd stages, worker ownership and cancellation, selective
   and occupied-destination recovery, compatibility fixtures and package
   lifecycle. Retain exact release-candidate CPU tests and controls before
   any default decision. GPU development/qualification and strong-machine
   timings remain the maintainer's gates; no release is authorized here.

**Literal column candidate promotion sequence (development only):**

1. Reproduce the five literal input comparisons and the independent
   transportation-table holdout, ordinary documents and unique/mixed
   controls with the exact optional native research target. Preserve the
   original text bytes, not a normalized CSV parse. Compare OpenZL generic
   and schema-hinted profiles and ordinary/tuned Zstd and 7-Zip; report all
   adverse results. No product build or install dependency is added.
2. Measure admitted and rejected layout/lexical selection cost, peak
   working set, per-worker scratch, verified creation, full restore and
   selected-file restore. Sweep block sizes 64 KiB through 8 MiB, row
   length, encoding, separator, field count, irregular headers, quoted
   separators, CRLF/LF, variable fractional scales and missing fields.
   Ensure the existing default policy remains byte-identical and don't
   trade widespread speed for a narrow ratio improvement.
3. Investigate inferred spatial prediction separately on real numeric
   grid holdouts (and retain the structured-peer losses). The first
   schema-informed dual-axis oracle was rejected: a single 0.42% gain
   does not warrant a separate predictor. Adaptive residual bit-width
   packing and exponent-conditioned grouping also fail to deliver a
   broadly useful win against the structured peer. Diagnose
   exact field-level gains before increasing text search complexity.
   Prefer compact integer/exception streams to expensive multi-pass
   or arbitrary grammar parsing; no claim of general CSV semantics.
4. Only after native strong-machine data, decide whether an explicit CPU
   policy can justify a versioned record. Specify separator/layout/row
   count, independent stream extents and exact lexical spelling rules;
   bounded original/intermediate/stored sizes, bitmap order, bytewise
   CRC and old-reader refusal. Build an independent reader and fixture
   matrix; retain ordinary blocks and no new default. Integrate verified
   publication, cancellation, selective recovery and package qualification
   in that order. Existing GPU stages and archive readers are unchanged.

### CPU release rehearsal

The December 5 research-only checkpoint `c53e7fefca802368a6dc9cf16303ff03bb9b4709`
passed the [exact hosted Windows CPU package validation](https://github.com/strmt7/FlitzZip/actions/runs/47528320258),
including correctness, validation ZIP/MSI, independent readback,
portable/installed restoration, repair/uninstall, portable GUI decisions
and package digests. Its component, lint and benchmark-graph runs also
passed. The normal build excludes the research target. The follow-up
adds an independent native-MSVC research-contract build after package
validation; this build does not mutate the qualified package tree or
install any research executable.

The December 5 exact product source `ecd3b7c005ea1aec57207c04cc31d281e0703f47`
passed the [hosted Windows CPU package validation](https://github.com/strmt7/FlitzZip/actions/runs/47522945887):
build receipt and CPU correctness, validation ZIP and MSI creation,
independent FLZIP readback, portable and installed restore, repair,
uninstall, portable GUI restore decisions and retained package digests.
Its component and lint contracts passed. The final cross-build's
1,236-test correctness-only suite retains the same 21 Wine/SDK
failure names as the matched 1,225-test baseline; all 108 focused tests
passed. The benchmark-tool graph workflow and 187-test local comparison
suite (13 environment skips) passed independently. This qualifies the
current CPU product source, not sustained physical-machine performance
or the deferred GPU/security work. The subsequent handoff-only plan
change leaves product source and wire bytes unchanged. No release was
tagged or published.

A complete native Windows CPU package run for the sparse-pattern
commit passed 1,549 native correctness cases, all eight CTest suites,
portable, installed and repaired FLZIP checks covering six CPU wire
methods, MSI repair/uninstall and the portable GUI rehearsal. It resolves
the earlier package fixture's obsolete four-method expectation.
[Exact hosted run](https://github.com/strmt7/FlitzZip/actions/runs/47502320700)
The wider-motif candidate also completed its native Windows CPU package
rehearsal successfully.
[Wider-motif hosted run](https://github.com/strmt7/FlitzZip/actions/runs/47503158060)
The last production CPU change (exact adjacent-block reuse) also passed
the full native Windows package rehearsal; the later batch test and
standalone comparator changes do not alter product runtime.
[Adjacent-block hosted run](https://github.com/strmt7/FlitzZip/actions/runs/47504104701)
The subsequent test-only batch checkpoint passed its own complete native
Windows package rehearsal, and the bounded size-matrix reporting
contracts passed on hosted Windows.
[Batch-regression hosted run](https://github.com/strmt7/FlitzZip/actions/runs/47505188250) ·
[Reporting contracts](https://github.com/strmt7/FlitzZip/actions/runs/47506308746)

CPU package routing now agrees between the hosted workflow and the local
verification planner across all 1,238 tracked paths. The planner previously
missed eight already-routed native archive, deduplication, exact-member,
path-handling and test files. The selector test checks every tracked path
admitted by the hosted filter and retains the existing excluded controls.
121 tracked paths select CPU package validation. The full local selector
self-test, refactor audit and lint passed.

Release validation now runs independent native recovery checks through the
portable, installed and repaired executables. The checks cover versions one,
six, nine, ten and eleven. For versions one, six and eleven, they recover an
exact member into an occupied destination after refusing both an overwrite
without permission and an incorrect expected archive digest. The approved
retry preserves the original archive and an unrelated destination file.
[Release validation](docs/release.md#validation) · [CPU distribution rehearsal](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)

The `e06ac6e` Windows CPU package passed 1,545 native cases, all eight CTest
suites, all 36 format routes and the five-version FLZIP rehearsal through
all three executable copies. Its MSI install, repair and uninstall and both
portable desktop restore demonstrations passed. The receipt covers 138
payload files and preserves the three independent wire-check logs. Its
evidence ZIP has SHA-256
`3e03255a53b57b1f02537af848399867e64148f656821dc715f168e9b6bcbf73`.
[Windows CPU package run](https://github.com/strmt7/FlitzZip/actions/runs/47408617596/job/145305801975) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47408617596/artifacts/15880758535)

The exact `7c21057` Windows installer protocol run passed fresh install,
direct and sequential upgrades, downgrade refusal, rollback after a failed
upgrade, same-version replacement, repair and uninstall. It exercised five
authored fixture packages. The installer evidence ZIP has SHA-256
`b10c5940523687cceb0f87eba38392b1164e92ae77d4e62ab8081963742dd4b9`.
[Installer run](https://github.com/strmt7/FlitzZip/actions/runs/47407620322/job/145302285260) · [Installer evidence](https://github.com/strmt7/FlitzZip/actions/runs/47407620322/artifacts/15881255571)

The `e18b3a0` corresponding-source ZIP matched all 1,238 tracked files
after Git's line-ending materialization, including the pinned wimlib source
archive. Its SHA-256 is
`9e0e790fb3e316409a3d4a306264bdfd2d0a5aa10b877712631d91f7097fa36d`.
Isolated CMake staging copied the exact 0.8.0 notes and the two recovery
guides. It checked the ordinary installed manual links and section anchors.
Release metadata resolved tag `0.8.0` and found no matching remote tag at
the time of the check. [Corresponding-source contract](docs/release.md#validation) · [Curated beta notes](docs/releases/0.8.0.md) · [Git archive commit identity](https://git-scm.com/docs/git-archive)

The WiX acknowledgement repository variable still needs verification on
the release account. GitHub returned HTTP 403, `Resource not accessible by
integration`, to the repository variable read. The candidate workflow
checks `WIX_OSMF_EULA_ID=wix7` when MSI creation is requested and validates
the curated notes during metadata resolution, before downloading ROCm.
The preflight passed with valid MSI inputs and with portable-only inputs.
It refused a missing WiX acknowledgement, missing notes and a mismatched
version heading. The Windows workflow contracts and lint also passed.
[Hosted release inputs](docs/release.md#repository-inputs) · [Workflow contracts](https://github.com/strmt7/FlitzZip/actions/runs/47410169763/job/145311236769)

### Archive behavior and performance

Native `extract --member` now restores one exact path from an existing FLZIP
archive. The Win64 Debug CLI recovered a nested Unicode filename in direct and
staged modes, verified the requested digest, preserved an occupied file on
default overwrite refusal and recovered it on explicit retry. The native test
also restored a healthy member from an archive whose unrelated payload failed
full verification. The Windows package matrix exercises the new command.
[Selective restore contract](docs/cli.md#restore-one-file-from-a-native-archive)

Forced-CPU FLZIP now runs one-window files and pipelines with one admitted
window in the calling thread. The Win64 Debug control produced identical
archives across serial and overlapped settings and verified and restored both.
Smaller read and per-file buffers address measured I/O amplification. The
comparison record includes the solid 7z result, faster peer formats, and a
shared-extent wire feasibility test. [CPU performance work](docs/development/competitive-performance.md)

On the 193-file Win64 Debug control under Wine, the CPU pipeline change
reduced verified backup from 10.613 s to 0.694 s and full restore from
10.738 s to 0.594 s, with identical archive and recovered bytes. The
32 MiB single-file control showed smaller gains. Native Windows Release
measurements are pending. [Paired pipeline measurements](docs/development/competitive-performance.md#cpu-pipeline)

The optional CPU FLZIP writer now reuses exact duplicate payloads under
independently restorable paths. The verified Win64 output was 62.5% smaller
on the repeated binary fixture and 42.5% smaller across three source
snapshots than ordinary FLZIP. Distinct files produced identical archive
bytes with reuse enabled and disabled. All three archives also passed full
recovery with the earlier reader. [Sizes and peer controls](docs/development/competitive-performance.md#deduplicating-writer)

Forced-CPU readback now avoids decoding the same admitted extent twice while
checks are cached for the pinned source. Verification of a 48 MiB logical
backup with three shared extents took 0.433 s instead of 1.383 s under Wine
and read 75% fewer bytes. Both readers reported the same verified file
counts and byte totals. [Shared-extent verification](docs/development/competitive-performance.md#readback-of-shared-extents)

Adjacent FLZIP windows now retain the input position between reads. The
193-file control read 97% fewer archive bytes in both verify and restore.
Direct CPU CRC calculation reduced verification of 512 MiB of logical Fill
data from 2.266 s to 0.109 s under Wine. The two readers matched independent
decoded CRCs for Raw, Fill and interleaved controls.
[I/O and direct readback measurements](docs/development/competitive-performance.md#adjacent-payload-reads)

ZIP and supported ZIPX now share exact-member recovery with FLZIP. The
Win64 test preserved the selected file's archived timestamp and recovered
its exact bytes when an unrelated stored member failed verification. On
three identical shared ZIP archives, FlitzZip read fewer archive bytes
while 7-Zip finished sooner in Debug. In Release, FlitzZip recovered the
selected path about 13% sooner from the ascending and reversed ZIP64
directories. The shuffled ZIP64 directory remains a performance target.
[Same-archive results](docs/development/competitive-performance.md#optimized-cli-comparison)

The exact `a15a91e` Windows CPU package passed 1,545 native tests, all eight
CTest suites and all 36 format routes. It exercised FLZIP, ZIP and ZIPX
member recovery, deduplicated archives, installer repair and uninstall,
and the FLZIP and CAB desktop restore decisions from the portable package.
[Windows package run](https://github.com/strmt7/FlitzZip/actions/runs/47396456187/job/145263160290) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47396456187/artifacts/15876401966)

In a separate `a15a91e` Windows 2025 Release run, all archive tests passed.
The job reported one failure in 1,555 cases. A native Settings Apply
click reached the one-second message-dispatch limit before the job started
compression. The same test passed on the Windows 2022 Release package
build and on the Windows 2025 Release retry at that commit. The retry
passed all nine CTest suites and all 36 format routes. The cause of the
first timeout remains open. [First Windows Release run](https://github.com/strmt7/FlitzZip/actions/runs/47396456224/job/145263214507) · [Failure log](https://github.com/strmt7/FlitzZip/actions/runs/47396456224/artifacts/15876342128) · [Windows Release retry](https://github.com/strmt7/FlitzZip/actions/runs/47396456224/job/145281578478)

The exact Windows Debug CPU run passed all nine CTest suites and recorded
23,794 of 26,330 measured lines. All 10 measured lines changed for the
automatic CPU path ran. Across the CPU archive work since `c1bef06`, the
report exercised 331 of 344 measured changed lines. The subsequent
repository-policy step failed separately. [Windows Debug run](https://github.com/strmt7/FlitzZip/actions/runs/47396456224/job/145263213821) · [Coverage evidence](https://github.com/strmt7/FlitzZip/actions/runs/47396456224/artifacts/15878106497)

The optimized Win64 CLI completed verified backup on the repeated-snapshot
and zero-filled disk-image fixtures in 0.147 s and 0.183 s under Wine.
Solid 7z took 1.999 s and 3.562 s at similar archive sizes. The source-tree
control favored solid 7z for size and ZIP for verified creation time.
[Optimized peer results](docs/development/competitive-performance.md#verified-backup-and-complete-restore) · [Reproducible inputs](docs/development/competitive-performance.md#reproduce-the-workload-inputs)

The latest CPU Release build restored one file from a 300-member project
archive into an occupied destination in 0.124 s with staged publication.
Full staged recovery took 1.984 s. The exact-member operation preserved
the 22 other occupied paths and the separate sentinel. Full staging cost
more than direct recovery on this control, so profile final publication
on native Windows. [Occupied-destination measurements](docs/development/competitive-performance.md#restore-into-an-occupied-directory)

CPU-only packages now use the same inline processing and direct readback
path with automatic backend selection. On the 193-file Win64 Debug control
under Wine, the automatic path cut verification from 0.278 s to 0.179 s
and complete recovery from 0.715 s to 0.593 s with identical output hashes.
[Default CPU measurements](docs/development/competitive-performance.md#automatic-cpu-execution)

The exact-file cache has a measured boundary. With one different 4 KiB
edit in each snapshot, FLZIP stored 6,292,324 bytes and solid 7z stored
1,075,102. A serialized raw-segment prototype with per-file references
stored 1,083,766 bytes on the same input. A content-defined prototype
kept the reduction after insertions shifted the remaining bytes. Measure
the native time, memory and cold-recovery costs on held-out data before
changing the archive format. [Related-file experiment](docs/development/competitive-performance.md#related-file-storage-feasibility)

The exact `09c4019` Windows CPU package passed 1,539 native cases, all eight CTest suites and all 36 format routes. The matrix checked WIM preview, digest-qualified WIM, ARC and ARJ verification, and refusal while a writer held each source. The portable, installed and repaired executables verified the pinned WIM. The package checked 137 payload files, both recovery manuals, installation, repair and uninstall, and retained 18 desktop captures from FLZIP and CAB recovery. The evidence ZIP has SHA-256 `87fd94b37d47b8d5a32bbf0b416e7bb6142b4c23f8116d0f2d889ed45a335d5a`. [Windows package job](https://github.com/strmt7/FlitzZip/actions/runs/47362883167/job/145144822569) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47362883167/artifacts/15856454175)

The separate `09c4019` Windows 2025 Release build passed nine CTest suites and all 36 format routes. The packaged CAB capture showed the occupied file in preview and the same target in the overwrite prompt with Cancel focused. [Windows Release job](https://github.com/strmt7/FlitzZip/actions/runs/47362882962/job/145144823599) · [Desktop captures](https://github.com/strmt7/FlitzZip/actions/runs/47362883167/artifacts/15856454175)

The exact Windows Debug tests and coverage passed. The report exercised 23,567 of 26,091 measured first-party CPU lines, all 32 measured ARC and ARJ changes since `31fef04`, and 93 of 95 measured changed lines since `e892b5d`. The two uncovered lines were the direct WIM API guards for the split suffix. A separate Win64 probe exercised both against an uppercase `.SWM` file and verified the same bytes under `.WIM`. The later repository-policy step failed separately. The coverage evidence ZIP has SHA-256 `033b48856a63a8c667b97629f6ff8d16d4d645523da5ded55abd65ea9bef0ebb`. [Windows Debug job](https://github.com/strmt7/FlitzZip/actions/runs/47362882962/job/145144822919) · [Coverage evidence](https://github.com/strmt7/FlitzZip/actions/runs/47362882962/artifacts/15857597219) · [Earlier WIM coverage](https://github.com/strmt7/FlitzZip/actions/runs/47357744403/artifacts/15855559047)

| `09c4019` CPU package item | SHA-256 |
| --- | --- |
| Portable ZIP | `482e5a0b152f8f3de6ea4b007d6b12ea7e0ee5ed44c14fcab779d53f561849b5` |
| Per-machine MSI | `df6aab51ad85c79054e47be32935b5144fdece81054a823efa911f092890eb41` |
| GUI | `ca4b37aea7b4e15c5417573ec43b1f31e22ba34df149b2d098a9ef89611bfdeb` |
| CLI | `1b19d6efcd8a4d5c35c2a64a32442fdf4a48e6656e205292adb52a25988a6b66` |
| CLI guide | `b30beeb192a0917fdb2fd9790999f06a400d11df7b0b8088b4588274cf16276e` |
| Desktop recovery guide | `25e34de8a521f5e9c2ff10e9b90517107555519566c1f05996356bca3634c3e9` |

SEA ARC/ARK and single-volume ARJ now offer read-only verification for the same unpacked or stored entries that restore supports. All 24 focused Win64 tests passed under Wine. The public CLI matched ARC 5.21q and 7-Zip 26.06 on valid and corrupted fixtures and restored exact output through both publication policies. [Legacy verification procedure](docs/development/archive-qualification.md#stored-arc-ark-and-arj-verification)

A follow-up checked complete, missing and truncated terminators and ordinary text appended after a complete terminator. FlitzZip refused archives with a missing or truncated terminator in both formats. It also refused the appended text in ARC. For ARJ, FlitzZip and 7-Zip 26.06 returned success for the stored member with text after the terminator. Supplying the expected SHA-256 checks the entire source, including those trailing bytes. [CLI verification contract](docs/cli.md#verify-an-archive-before-restoring-it)

The installed format guide lists create, inspect, verify and extract support explicitly. All 144 capability values across 36 rows match the Win64 catalog. The table uses 66 fewer tokens in both `o200k_base` and `cl100k_base`. [Current product matrix](docs/archive-format-support.md#current-product-matrix)

The corresponding-source ZIP for `09c4019` passed the release source check and matched all 1,235 tracked files after Git's checkout filters. Its SHA-256 is `e2a369e1491ec3dabc3945bf4b979e66b5f0b7e2905bba4c99913d02e72863d1`. The installed document audit checked 399 local links across 91 manuals. The 19 remaining source-only references are in the specialist documentation. [Corresponding-source requirements](docs/release.md#acceptance-criteria)

The exact `09c4019` installer rehearsal passed all 13 transactions across five authored fixtures. It checked skipped upgrades, refused downgrades, failed-upgrade rollback, repair and uninstall. The original evidence has SHA-256 `7a1562c72f0e03e0d89245e822ab947eaf81d6060cd4fe53f94961172a46758d`. [Installer rehearsal](https://github.com/strmt7/FlitzZip/actions/runs/47362990439/job/145145218162) · [Installer evidence](https://github.com/strmt7/FlitzZip/actions/runs/47362990439/artifacts/15854822841)

Standalone WIM verification now checks image metadata, the optional integrity table and resource hashes without extracting files. Independently produced uncompressed, XPRESS, LZX and solid LZMS archives passed public Win64 verification under Wine and matched every restored file in both publication modes. Reusing the open WIM removed one full archive read during direct restore on the uncompressed control. [WIM reproduction and qualification](docs/development/archive-qualification.md#standalone-wim-verification-and-restore)

The exact `31fef04` CPU package passed 1,539 native cases, all eight CTest suites and all 36 format routes. The matrix exercised WIM preview, digest-qualified verification and source-lock refusal. The portable, installed and repaired executables also verified a pinned WIM. The package checked 137 payload files, both recovery manuals, both desktop recovery cases and 18 captures. The separate Windows 2025 Release build passed its tests and format matrix. The package evidence ZIP has SHA-256 `c625bfad05fd45dc2c0de754b4a3bb51886083d9b0de7c62faa6e5e8abac385c`. [Windows package job](https://github.com/strmt7/FlitzZip/actions/runs/47357744180/job/145126700386) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47357744180/artifacts/15854215896) · [Windows Release job](https://github.com/strmt7/FlitzZip/actions/runs/47357744403/job/145126764703)

The corresponding-source ZIP for `31fef04` passed the release source check and matched all 1,235 tracked files after Git's checkout filters. Its SHA-256 is `87a19032be513b57c015e04c51898d6ed8b0a194dc55a58d708de82ea343da6b`. [Corresponding-source requirements](docs/release.md#acceptance-criteria)

Standalone WIM preview now shares the restore adapter's validated image paths, including numbered prefixes for multi-image archives. The Win64 CLI matched 21 inventory paths across three independently captured uncompressed, XPRESS and LZMS WIMs. Both publication modes restored each file byte for byte, and preview reported the existing-file conflicts and replacements. On the 4,196,262-byte uncompressed WIM, summary preview read 38,961 bytes from the archive under Wine. The trace measures archive reads for that fixture. [WIM listing reference](https://wimlib.net/man1/wimdir.html) · [CLI preview](docs/cli.md#check-readiness-and-inspect-archives)

The exact `24334e4` preview package passed all 36 Windows format routes, including WIM preview and source-lock refusal. It also checked the portable, installed and repaired consumers, 137 payload files, both recovery manuals, and 18 desktop captures from the FLZIP and CAB recovery cases. The original qualification artifact has SHA-256 `220374b35f204c76e3a5669aaf5ee64fc1de4d2bd41cfe7a4842267d7a165bb3`. [Windows package job](https://github.com/strmt7/FlitzZip/actions/runs/47354587149/job/145115622326) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47354587149/artifacts/15853455690)

### Earlier CPU qualification

The previous checkpoint retains the exact package digests, Windows Debug coverage, installer transactions and independent fixtures for ZIP64, LHA/LZH, CAB, directory timestamps and extended Windows paths. [Detailed December 4 qualification](https://github.com/strmt7/FlitzZip/blob/e892b5dd2e92986ed5af5f0c515832d3a8abf2a9/IMPLEMENTATION_PLAN.md#current-assessment)

- `6fd89be` qualified small-member data descriptors in ZIP64 archives. Public ZIP creation verified and published the 65,536-file fixture. Python and 7-Zip checked every payload. [ZIP verification](docs/cli.md#verify-an-archive-before-restoring-it) · [Backup rehearsal](docs/cli.md#rehearse-a-zip-recovery-before-replacing-files)
- `5833d38` qualified LHA/LZH read-only CRC and size verification. The format matrix also refused a source open for writing. The installed guide at `506cbb8` provides repeatable fixtures for the physical Windows 11 preview and Stop checks. [LHA qualification](docs/development/archive-qualification.md#lha-read-only-verification) · [Windows 11 fixtures](docs/development/release-implementation-plan.md#check-scrolling-and-stop-during-destination-review)
- `815c0e4` qualified CAB preview, verification and one-pass staged restore. The `146b4f7` native Windows replay restored the independent CAB fixture through Unicode paths longer than 400 UTF-16 units. [CAB qualification](docs/development/archive-qualification.md#cab-restore-preview)
- `be65cf3` qualified UTC ZIP metadata and both publication modes. The separate ZIPX controls matched all four file and all four directory times on native extended Windows paths. [UTC ZIP metadata](docs/development/archive-qualification.md#utc-zip-metadata-follow-up)

- `eb8d1ec` qualified ZIP directory modification times through direct and staged Windows restores. The CPU package passed 1,517 native cases and all 36 routes. [Qualification record](https://github.com/strmt7/FlitzZip/blob/5c12b5a95245725ef31f1f6a0efec26bbc2bcaf0/IMPLEMENTATION_PLAN.md#current-assessment)

- `52c37e8` qualified folder names for Windows sources ending in a separator or dot. Its package passed 1,514 native cases and 36 format routes, and Debug exercised all 10 measured changed lines. [Previous assessment](https://github.com/strmt7/FlitzZip/blob/e630d611a1b1ba07e1dcc64bdf9c93f98d57959f/IMPLEMENTATION_PLAN.md#current-assessment)

- `fd93c97` qualified extended destination hashing, buffer reuse, and drive-root source handling. The qualification records 1,513 native cases, 36 format routes, 17 of 21 measured changed lines, and separate evidence for the oversized-path diagnostic. [Previous assessment](https://github.com/strmt7/FlitzZip/blob/bfc88619986f79872d2f518c2d1f52f9af9a72c8/IMPLEMENTATION_PLAN.md#current-assessment)

- `7810577` qualified source archive digests during creation, verification and extraction. The record includes all package digests, the four changed CLI lines exercised in Windows Debug and the independent archive read controls. [Previous candidate record](https://github.com/strmt7/FlitzZip/blob/18463fb68edbd4eeadb694fc543cdba8735df1b9/IMPLEMENTATION_PLAN.md#current-assessment)

- `d8f845b` qualified both recovery guides through MSI repair. The earlier assessment retains the native WIM final-copy cancellation results, prior package digests and Windows coverage. [Previous candidate record](https://github.com/strmt7/FlitzZip/blob/fad36d83e86fb423c1e62086683fb81e73f0fdef/IMPLEMENTATION_PLAN.md#current-assessment)

- `256389f` qualified the standardized CPU adapter contracts and per-command archive help. The earlier record retains the installed CLI guide digest, all package artifacts, the full source catalog and a 1,511-case native run. [Previous candidate record](https://github.com/strmt7/FlitzZip/blob/7f775d31476cdec9e474a311613b60cc66211dfa/IMPLEMENTATION_PLAN.md#current-assessment)

- `5a50763` qualified the package workflow's CLI and WIM routing and the exact installed guide. The detailed prior record retains the WIM and ZIP benchmark controls, 38 of 43 measured WIM and CLI changed lines, installer transactions and archive digests. [Previous candidate record](https://github.com/strmt7/FlitzZip/blob/384b8e87cb9e7306c95341affa4fbc7ac7205030/IMPLEMENTATION_PLAN.md#current-assessment)

- `d4c768d` qualified private staged 7z publication, 38 of 38 measured changed lines and both native cancellation and desktop routing cases. The exact record retains the 1,509 native cases, package identities, coverage, desktop evidence and 13 installer transactions. [Staged 7z qualification](https://github.com/strmt7/FlitzZip/blob/11bfba473e37d8b9fb6000bed337597f017a9a0a/IMPLEMENTATION_PLAN.md#current-assessment)

- `cbb5709` qualified dense ZIP extraction, early metadata cancellation and completion reporting. Exact MSVC tests, coverage, read controls, installer transactions and archive digests are retained in the previous record. [ZIP restore qualification](https://github.com/strmt7/FlitzZip/blob/dc65d07644e49993799679182c266dfec8b0bcf6/IMPLEMENTATION_PLAN.md#current-assessment)
- `dff2654` extended the ZIP window to read-only verification. All 33 measured changed lines ran in Windows Debug. The matching record retains the MSVC process counters, six ZIP controls, exact package hashes, and installer transactions. [ZIP verification qualification](https://github.com/strmt7/FlitzZip/blob/c58d1eafcbe7c368ac84e50c8e06455efec0935a/IMPLEMENTATION_PLAN.md#current-assessment)
- `5437291` qualified the initial ZIP inspection window. MSVC process reads fell from 2,054 to 59 on the reversed fixture. The matching record retains all five artifact digests, exact coverage and the 13 MSI transactions. [ZIP inspection qualification](https://github.com/strmt7/FlitzZip/blob/5055f899c5d732caaa46a688ea9a1048803a9e38/IMPLEMENTATION_PLAN.md#current-assessment)
- `d5a126e` recovered Unicode Path names from ZIP and ZIPX records. Independent Commons Compress fixtures preserved exact Unicode names and restored bytes. `06f6284` isolated installer-only concurrency, and both workflow modes passed while their jobs overlapped. [ZIP and workflow qualification](https://github.com/strmt7/FlitzZip/blob/296f78e8077c172e883349aced6e1f8ca2024b5b/IMPLEMENTATION_PLAN.md#current-assessment)
- `1743c05` qualified the clearer desktop overwrite preview, both supported scaling checks under Wine, the packaged Windows journey and the full MSI transaction suite. [Desktop preview qualification and exact package digests](https://github.com/strmt7/FlitzZip/blob/cfea1e36b7bf01c5e46dcd011753aa775c5192eb/IMPLEMENTATION_PLAN.md#current-assessment)
- `440cec4` added Deflate 7z from an independent libarchive fixture. `04bb4fc` reused verified solid 7z folders. Three one-folder LZMA2, Deflate and PPMd fixtures returned about 49% fewer bytes from archive reads. The three-folder Deflate control returned the same count. Four public staged restores matched the original bytes and all 30 native 7z tests passed. [7z and Windows coverage record](https://github.com/strmt7/FlitzZip/blob/9996ba254f71da1347beb1064d3df60332ba563d/IMPLEMENTATION_PLAN.md#current-assessment)
- `034e4b0` restored exact filenames and bytes from independent GNU, PAX, USTAR and TAR.GZ archives. Its Windows fixture exercised a path beyond 260 UTF-16 units. The earlier assessment records the package digests, independent readers, source catalog and 71 distinct research sources. [TAR qualification and digests](https://github.com/strmt7/FlitzZip/blob/9996ba254f71da1347beb1064d3df60332ba563d/IMPLEMENTATION_PLAN.md#tar-qualification-at-034e4b0)
- `dfaaf01` unified archive inspection for Preview and overwrite review. The previous qualification records the removed duplicate source opens, changed-line coverage, full encoding chooser checks and remaining desktop fallback paths. [Restore and encoding qualification](https://github.com/strmt7/FlitzZip/blob/9996ba254f71da1347beb1064d3df60332ba563d/IMPLEMENTATION_PLAN.md#current-assessment) · [Desktop implementation and verification](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)

### Release tooling and recovery instructions

- `d8f845b` puts the blocked-target and Unicode acceptance checks in the installed desktop guide. Windows CPU package validation records both recovery guide digests and removes and restores both guides during MSI repair. The missing and stale desktop guide controls passed the previous package check and failed the revised check. [Package routing and desktop guide](https://github.com/strmt7/FlitzZip/commit/d8f845b706c53ad859ef161a251b5c6fb2226751) · [Installer rehearsal](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)
- The curated 0.8.0 notes cover the verified archive and CLI changes. Isolated CMake staging copied the exact notes and both recovery guides. The notes retain the release workflow's version heading and use absolute documentation links for the release page. [Curated release notes](docs/releases/0.8.0.md)
- `78033a4` moved archive routing, inspection, progress and publication contracts to their declarations. `256389f` standardized 89 declarations across 25 compatibility-adapter headers and verified descriptions for 331 named arguments. Noncomment source lines matched the prior implementation across both batches. Compile, lint and header audits passed. [Archive operation contracts](https://github.com/strmt7/FlitzZip/commit/78033a4070bf4a46338bd89328f477bc5c2c1da7) · [Adapter contracts](https://github.com/strmt7/FlitzZip/commit/256389fe2338ca49c5f283233557dc9b0001ecac) · [Function documentation](docs/agent-operating-guide.md#required-function-documentation)
- `5612acd` directs each archive help topic to the live capability catalog and retains literal-path syntax. The Win64 CLI returned matching text through both help entry points and checked 36 formats. All documented creation and extraction rows agreed with that catalog. The installation, extraction and troubleshooting guides now give the procedure, failure checks and a recovery rehearsal at their respective entry points. [CLI and guides](https://github.com/strmt7/FlitzZip/commit/5612acd249ea6c2a3e747e0e4914df0f9f6165b4) · [CLI recovery rehearsal](docs/cli.md#rehearse-a-zip-recovery-before-replacing-files) · [Desktop extraction](docs/using-flitzzip.md#extract-an-archive)
- `5a50763` routes CLI archive commands and reports, their installed guide, WIM, shared dispatch and publication, and package producer changes through the Windows CPU replay. The local selector and the workflow use the same path scope. The guide identity check accepted the matching ZIP and rejected missing and stale copies. The exact PowerShell example restored the known ZIP and stopped before extraction when the destination was occupied or the expected digest differed. [Installed CLI guide](docs/cli.md#rehearse-a-zip-recovery-before-replacing-files) · [Hosted component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47136650456) · [Linters](https://github.com/strmt7/FlitzZip/actions/runs/47136650246)
- `c834f17` resolves Markdown section ranges during the heading scan. The result matched the previous implementation on 55 authored documents and 2,500 generated heading layouts. The unit test covers level jumps and exact section endings. On a synthetic 80,002-heading document, median outline time was 6.998 seconds before the change and 0.177 seconds after it, with identical returned ranges. Use exact section reads and bounded output for normal navigation. [Context contracts](https://github.com/strmt7/FlitzZip/actions/runs/47135143908) · [Context workflow](docs/development-context.md#bounded-reads-and-context-lifetime) · [CPython list slicing](https://github.com/python/cpython/blob/v3.14.2/Objects/listobject.c)

## Release Blockers

1. **Windows 11 desktop acceptance.** The package exercises real Windows shell and accessibility interfaces. A person using Narrator and two physical displays at different scales must still complete the interactive procedure and record what the user actually hears and sees.
2. **Hardware and performance acceptance.** The maintainer owns AMD/HIP correctness, failure recovery and device coverage. Run the representative high-end CPU and storage comparisons on native Windows before making corresponding release-performance claims. Record the source, binaries, backend, and workload for each result.
3. **Commercial rights and specialist checks.** Confirm current candidate-source title, exact third-party notices, eligible zero-fee tool and runtime rights, and final repository and specialist checks. Record these against the actual candidate revision. The historical WiX acknowledgement belongs only to the MSI engineering rehearsal and is not a Store requirement.
4. **Exact Store candidate.** Qualify the explicit original-only profile, the actual private payload and PE import closure, then the direct MSIX package and independent readback under the current no-fee policy. Installation, real-device and final Store acceptance remain separate gates. Retain the prior HIP-enabled ZIP/MSI rehearsal and checksummed source-offering evidence as historical, not a substitute for this package. The maintainer alone makes the publication decision. [Current Store route](docs/development/release-implementation-plan.md#4a-current-direct-msix-route) · [Coverage acceptance](docs/code-coverage.md#release-acceptance)

## Execution Order

Select the affected commands with the [verification planner](docs/targeted-verification.md).
Keep the original comparison range when repairing a failure. Record the original
regression, passing public consumer, source identity and executable digests.
Rebuild the distribution when an installed manual changes. The
[coverage policy](docs/code-coverage.md#release-acceptance) defines how to
record missing scopes.

## Product priorities from the repository review

Prioritize an accurate restore decision, a repeatable verified backup and CPU
recovery from the distributed product. The [delivery plan](docs/development/release-implementation-plan.md)
orders the work and gives each step a fixture, an owner and an observable result.
The [archive workflow roadmap](docs/development/archive-workflow-roadmap.md)
owns format-specific design and the desktop inventory contract.

A two-member ZIP rehearsal at `1743c05` found one occupied target. `inspect --summary --json` identified the conflict with exit code 1 and preserved the destination. `extract --validate-before-publish` also returned 1 and preserved it. Direct `extract` returned 1 after publishing the earlier new member. Both extraction modes restored the expected bytes after explicit overwrite approval. Keep the inspection, staged refusal and approved restore in the public CLI qualification. [Inspection and destination checks](docs/cli.md#check-readiness-and-inspect-archives) · [Staged extraction option](docs/cli.md#commands-and-options)

### Reproduce the CPU recovery workflow

1. Use the packaged CLI and record its SHA-256 and source revision. Run `formats --json` and confirm `can_inspect`, `can_verify` and `can_verify_after_write` for the chosen format. Exercise FLZIP, ZIP, TAR and TAR.GZ for repeated backup. Exercise independently created multi-folder 7z and mixed-size WIM archives for restore. For WIM, compare the preview's numbered paths and declared byte counts with the files restored from each image. [Machine-readable capabilities](docs/cli.md#check-readiness-and-inspect-archives)
2. Record a manifest of relative paths, directories and file digests before compression. Include an empty directory and a nested file with the same basename as the intended archive. Create the archive inside the source tree with `--verify-after-write`. Create a hard link to that archive and repeat the backup. Confirm that the second inventory contains every intended member exactly once and that the old hard link still has the first archive's digest. Pass a hard link to the current archive as the explicit input and confirm that the command refuses it and preserves the archive's digest. [Repeated-backup contract](docs/cli.md#rehearse-a-zip-recovery-before-replacing-files)
3. Use a digest from the producer or another recorded source. Run `verify --json --expect-sha256 <digest> <archive>` for formats that offer readback. Require `readback` to be `complete` and `source_sha256_match` to be `true`. Record whether the operation used the CPU, and use `--force-cpu` for native FLZIP. Use the same digest with `inspect --json --summary --output <destination>` for formats that offer inspection. [Verification fields](docs/cli.md#commands-and-options)
4. Put a regular file at one target, capture its digest and check that summary inspection returns exit code 1 and counts one blocked member. Add `--overwrite` to inspection and confirm it plans one replacement. Check that staged extraction with the wrong digest preserves the occupied directory tree and leaves a separate missing destination absent. Retry with the correct digest and no overwrite option. The staged merge must refuse the conflict and preserve the occupied bytes. Retry with explicit overwrite, compare the whole manifest, and recheck the archive's digest. [Staged publication contract](docs/compatibility-stream-contracts.md#native-library-extraction-cancellation)
5. Add a cancellation control before publication. For a multi-folder 7z, interrupt in the later folder and check the previous bytes, timestamp and private cleanup before retry. For WIM, include a file larger than two 256 KiB copy windows, an empty file, a small binary file and nested Unicode names. Run both publication policies and the existing extended-path case on native Windows. Use a fresh destination for each comparison. [Native extraction cases](tests/cpp/test_wim_compat.cpp)
6. Keep the public result, independent reader comparison, source and binary identities together. If a reader has no capability for an operation, record the available checks and compare restored bytes against the original manifest. Rerun the affected native cases and the package matrix after a source change. [Package qualification steps](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands)

7. On a disposable Windows volume that the test owns, copy the same ZIP to its root and a nested directory. Record the source SHA-256 independently. Run `verify --json --expect-sha256`, `inspect --json --expect-sha256` and `extract --validate-before-publish --sha256 --expect-sha256` with that digest for both ordinary and extended input paths. Compare the archive digest, admitted members and output tree against the nested control. Compress a Unicode-named root file and a named folder with nested files. Use an independent ZIP reader to verify relative names and exact bytes from both input spellings. Repeat the folder compression with a terminal separator and a terminal dot component. Compare the complete ZIP against the ordinary-path control. Remove the owned fixtures after the check. [Verification and extraction options](docs/cli.md#commands-and-options)

The Win64 LLVM build under Wine passed this repeated backup and digest-qualified recovery flow for FLZIP, ZIP, TAR and TAR.GZ. It restored 12 manifest files and their empty directory entries. Python's ZIP and TAR readers confirmed the three compatibility archives independently. The independent wimlib producer also captured uncompressed, XPRESS, LZX and solid LZMS WIMs. Both public restore modes matched the manifest for all four archives. [CPU package qualification](https://github.com/strmt7/FlitzZip/actions/runs/47132358826)

## Next Coherent Round

Prepare the exact private Store candidate before any physical Narrator session, and defer installation until the separate eligibility and owner gates clear. The historical portable ZIP/MSI and internal CPU Actions artifacts retain the qualification receipts, logs and screenshots. Use that evidence as the automated comparison for the renamed TAR, encoding choices, same-path ZIP replacement, disappeared checked input and overwrite decision. Keep the three-folder 7z control and solid archive read traces with the native cancellation results. [Current Store route](docs/development/release-implementation-plan.md#4a-current-direct-msix-route) · [Detailed acceptance procedure](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)

1. **Complete the Windows 11 desktop session.** Use the record in the installed manual to capture the package identity, Narrator speech, focus, path and hash results at both display scales. Use the independent many-member ZIP to check scrolling, stop a destination review and confirm a fresh Start prompts for the same collision. As a separate source-change check, move a second checked archive offline and put a folder at its path. Record how Narrator identifies both transitions, then restore the file or uncheck its row. [Interactive procedure](docs/development/release-implementation-plan.md#interactive-windows-11-procedure) · [Many-member fixture](docs/development/release-implementation-plan.md#check-scrolling-and-stop-during-destination-review) · [Acceptance record](docs/development/release-implementation-plan.md#record-desktop-acceptance)

2. **Triage remaining evidence by changed behavior.** Reproduce the original comparison range with `python -B -m tools.coverage_delta` and its `--details` option. Map each affected outcome to a direct test, independent consumer or the outstanding desktop session. Preserve the uncovered path and line when a check remains open. If code changes, rerun the original journey and compare the replacement package and source identities. [Coverage procedure](docs/code-coverage.md#review-a-candidate-range)
3. **Repeat the package checks for changed distribution inputs.** Preserve expected SHA-256 values outside the build tree. Apply the same restore, user-data and preference invariants to the actual Store payload and supported lifecycle when separately authorized. Preserve the previous portable and MSI restoration, repair, shortcut launch, upgrade rollback and uninstall controls for the historical engineering route; those receipts qualify only their recorded source and distribution. [Historical distribution procedure](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution) · [Current Store route](docs/development/release-implementation-plan.md#4a-current-direct-msix-route)
4. **Return separately owned work to its maintainers.** The AMD owner supplies device correctness, failure recovery and coverage on real hardware. The assigned policy owner confirms final-SHA checks, specialist admission and the source-only references in the specialist manuals. The release maintainer uses the candidate record to decide when to publish. [Release criteria](docs/release.md#acceptance-criteria)

## Q01 And U01 — Candidate Review And User Experience

Review changed archive, desktop, runtime and installation workflows. [Criteria](docs/development/work-package-criteria.md#q01-and-u01--candidate-review-and-user-experience)

## C01 — Complete-Size Effort Contracts

Independent readers recovered all 360 earlier compatibility outputs across five fixtures, eight writers and efforts 1–9. A repeated 401,408-byte input grew by seven bytes for ZIP and Gzip at effort 4.

Python independently restored another 54 ZIP and Gzip outputs in an earlier trial across three deterministic inputs and all nine efforts. A 431,112-byte JSON Lines file occupied 26,447 bytes in ZIP at effort 7 and 26,466 at effort 9. Gzip grew from 26,333 to 26,352. Framing stayed at 132 bytes for ZIP and 18 for Gzip across the nine efforts. The 19-byte difference was in the DEFLATE payload. Obtaining the lower candidate by re-encoding would process all 431,112 input bytes a second time for each format. Further optimization should demonstrate reusable work or a worthwhile size and time tradeoff on representative backups. [Pinned miniz encoder](https://github.com/richgel999/miniz/blob/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_tdef.c) · [Effort criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts) · [Compression settings](docs/using-flitzzip.md#choose-compression-settings)

A follow-up independently restored 176 ZIP and Gzip outputs. Across the nine main fixtures, a 64 KiB prefix chose the larger complete archive in 8 of 18 format comparisons. Three 64 KiB samples reduced that to 2 of 18. Two 496,648-byte inputs began with the same 64 KiB but needed opposite choices. Their ZIP outputs favored effort 7 by 19 bytes for the JSON Lines tail and effort 9 by 103 bytes for the C++ tail. Gzip produced the same differences. Four of 11 inputs also had different decoded DEFLATE block boundaries at efforts 7 and 9. The next prototype needs a common-boundary test and complete-frame accounting before it can reuse lower-effort work. [DEFLATE blocks and dictionaries](https://www.rfc-editor.org/rfc/rfc1951.html) · [Prototype acceptance](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts)

A Win64 miniz prototype also split both effort streams at synchronized boundaries. An independent decoder restored all 99 streams, and each unforced control matched the CLI's payload size. At 64 KiB boundaries, choosing between two efforts across the same boundaries saved at most two bytes over the better single effort. The boundary change itself produced larger gains on some inputs and added up to 151 bytes on others. The two-effort prototype processed the full input twice. [Pinned encoder](https://github.com/richgel999/miniz/blob/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_tdef.c) · [Deflate tuning](https://zlib.net/manual.html#Advanced)

### DEFLATE prototype

1. Reproduce the equal-prefix pair and the four unequal block layouts. Capture the decoded span and actual bit length of every emitted block before changing the parser.
2. Measure single-effort boundary policies before comparing lower- and higher-effort candidates from a common boundary with the same preceding dictionary. Account for header bits, Huffman tables, stored-block alignment, payload and final wrapper bytes. Keep any reused token state within the existing memory budget. [DEFLATE block format](https://www.rfc-editor.org/rfc/rfc1951.html#section-3.2)
3. Check independent ZIP and Gzip readback, complete sizes for efforts 1–9 and cancellation before replacing an archive. Compare mixed, already compressed and repeated data. Record the additional input work alongside complete size and time on a representative corpus before adopting a new policy. [Effort criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts)

### CPU DEFLATE alternatives

An isolated comparison used miniz 3.1.2, zlib-ng 2.3.3 and libdeflate 1.27 on an AMD EPYC 9V74. It used C++, Markdown, JSON Lines, executable, mixed and random inputs at 16 KiB, 256 KiB and 1 MiB. Python with zlib 1.3.2 decoded all 234 complete Gzip frames on each build. The Linux GCC and Win64 LLVM frames matched byte for byte. The FlitzZip Win64 CLI also produced the same Deflate bytes and Gzip trailers in all 72 corresponding miniz controls. [Pinned miniz](third_party/miniz/README.FLITZZIP.md) · [zlib-ng 2.3.3](https://github.com/zlib-ng/zlib-ng/releases/tag/2.3.3) · [libdeflate 1.27](https://github.com/ebiggers/libdeflate/releases/tag/v1.27)

For each baseline input and effort, the trial selected the fastest measured alternative with an equal or smaller complete frame. Seven shuffled rounds timed the encoder, including allocation and initialization. An independent decoder validated the complete frame for every build, fixture and setting. The table counts a clear improvement when the alternative's slowest round beat the baseline's fastest round. Linux used process CPU time. Win64 used elapsed time under Wine because its process CPU counter was coarse. Time ratios divide baseline time by alternative time.

| Alternative | Equal or smaller frames | Clear Linux CPU improvement | Clear Win64 elapsed improvement | Median Win64 time ratio for those improvements |
| --- | ---: | ---: | ---: | ---: |
| zlib-ng | 63 of 72 | 58 of 72 | 46 of 72 | 1.43× |
| libdeflate, levels 1–9 | 72 of 72 | 72 of 72 | 70 of 72 | 2.49× |

The Win64 heap measurements exclude input and output buffers. Miniz requested 319,352 bytes, zlib-ng requested 432,192 bytes, and libdeflate requested 202,759 to 864,903 bytes at tested levels up to 9. Libdeflate level 12 requested 9,012,807 bytes. An independently chosen setting for each fixture measures the available tradeoff. An integration decision needs a fixed policy and a fresh Windows Release workload. [Libdeflate buffer contract](https://github.com/ebiggers/libdeflate/tree/v1.27#api) · [Measurement criteria](docs/performance-block-size-validation.md)

The fixed mapping from miniz efforts 1, 3, 6 and 9 to libdeflate levels 1, 6, 9 and 9 was chosen before testing Canterbury's 11 original files and 11 independently Gzip-compressed copies. All 154 frames matched across builds and decoded exactly. The mapping matched or reduced size in 85 of 88 comparisons. It also improved Linux CPU time in 83 and Win64 elapsed time in 64 by the same nonoverlap rule. The three size losses included 3,831 extra bytes for `kennedy.xls` at effort 1. Preserve that case in the next comparison and choose new held-out workloads before changing the mapping. [Canterbury corpus](https://corpus.canterbury.ac.nz/descriptions/)

An isolated prototype fed raw Deflate entries to the existing miniz ZIP writer for files up to 1 MiB. It stored entries when compressed size met or exceeded source size and used the normal stream for a 1 MiB plus one-byte file. A 27-entry fixture exercised empty and Unicode-named members, DOS modification times and both sides of the size limit. Across 16 classic and forced ZIP64 archives, Python and 7-Zip verified the files, and both FlitzZip restore modes matched every expected file digest. With the fixed mapping, each bounded ZIP was 36,529 to 70,945 bytes smaller than its streaming control. [Miniz ZIP writer API](third_party/miniz/miniz_zip.h)

The follow-up ran the full `compress --verify-after-write` command with the same fixed mapping at efforts 1, 3, 6 and 9. Two Win64 LLVM builds under Wine used optimized ZIP and miniz objects with the same surrounding build. The sources were the repository manuals at `24334e4`, 384 generated record files, and a mixed tree with `kennedy.xls`, a WIM, bytes from an existing ZIP, and members immediately below, at and above 1 MiB. The 12 comparisons retained five shuffled samples per encoder after one warm-up pair. Python checked every file and ZIP modification time in all 144 outputs. 7-Zip checked the 24 warm-up archives. [Libdeflate 1.27](https://github.com/ebiggers/libdeflate/releases/tag/v1.27) · [Benchmark method](docs/comparative-benchmark-methodology.md)

The bounded encoder produced smaller complete archives in 11 of 12 comparisons. It reduced the manuals at effort 1 from 577,450 to 519,271 bytes and increased the mixed archive at effort 1 from 8,657,119 to 8,661,378 bytes. Median elapsed time improved in 11 comparisons and median process CPU time in all 12. Four elapsed comparisons and four process CPU comparisons passed the earlier nonoverlap rule. Median peak process residency under Wine increased by 332 to 2,756 KiB, depending on the case. The largest elapsed reduction was the mixed tree at effort 9, from 600 to 469 ms. The manuals at effort 1 took 279 to 294 ms. These are local results for the tested workloads.

The bounded writer preserved an existing archive when its observer cancelled during source reads or the private verification pass. Both failures released staging and the next attempt verified 786,449 bytes. Python and 7-Zip confirmed the retry archive. Keep the current miniz writer for 0.8.0. For a later backend decision, repeat the complete trials on native Windows Release across all nine efforts and larger held-out trees. Retain the mixed effort-1 size regression and the small-file timings when evaluating a policy. Qualify peak Windows working set as well as end-to-end I/O before proposing a runtime dependency change.

An isolated miniz comparison moved its streaming input and compressor allocations from each file to the lifetime of the ZIP writer. The same 144-command run produced byte-identical complete archives at all 12 settings. Median elapsed time improved in three comparisons and median process CPU time in four. Every apparent gain overlapped with the original samples. Retain the current allocation lifetime for the release candidate. [Pinned miniz changes](third_party/miniz/README.FLITZZIP.md)

1. Compare a bounded whole-buffer encoder for small ZIP entries with the current streaming writer. Reuse the pinned source read, compute CRC over those bytes, and account for the decoded input, encoded buffer and codec allocations before attempting the alternative. Keep the stream path available for entries outside the budget. Measure Gzip separately and include its complete member framing.
2. Select an effort mapping before running the comparison corpus. Include empty members, mixed many-file ZIPs, already compressed inputs, and archives with entries at and across the memory limit. Record archive size, end-to-end wall and CPU time, and peak working set. Keep Markdown, executable and JSON Lines groups out of the input set used to tune the mapping.
3. Decode every candidate archive with independent ZIP and Gzip readers. Check exact member bytes, directory names, modification times, cancellation before publication, and the original archive after a cancelled replacement. Include ZIP64 and archives produced by the current writer in the interoperability run. Wire the `--verify-after-write` control through the same private-output path. [CLI backup rehearsal](docs/cli.md#rehearse-a-zip-recovery-before-replacing-files) · [Format matrix](docs/targeted-verification.md#format-matrix-evidence)

## C02 — CPU Codec And Streaming Efficiency

Check CPU method selection, codec work and streaming archive operations. [Criteria](docs/development/work-package-criteria.md#c02--cpu-codec-and-streaming-efficiency)

### Selective recovery

1. Use the existing FLZIP file index for selected-file recovery. Retain whole
   index admission, validate the selected payload header and CRC, and publish
   through the existing file transaction. Test exact and legacy path spellings,
   Unicode, independent payload bytes, unrelated corruption and staged refusal.
2. Measure the same requested files near the beginning, middle and end of
   solid and independently compressed archives. Record elapsed time, bytes
   read from the archive and complete archive size. Use a fresh output and
   compare recovered SHA-256 values with the original input after timing.
3. Use a shared ZIP archive to isolate reader cost from compression layout.
   Route exact selection through the existing ZIP reader, retaining local
   header, CRC, size and timestamp handling for the selected file. Include
   directory-heavy, incompressible and multi-window controls.
4. Compare verified backup and restore on identical manifest inputs, including
   the time and space consumed by verification and staging. Compare whole
   archive size at similar creation time before changing native codec policy.
   Retain unfavorable cases and repeat successful results on native Windows.
[Comparison results and implementation steps](docs/development/competitive-performance.md)

`5437291` reduces ZIP inspection reads with one 4 KiB aligned window in the existing pinned file reader. The window activates when two successive local headers share it. The adapter delegates requests outside the window to the original callback and restores that callback before closing. A 64 KiB trial over-read the shuffled and paired controls. The 4 KiB implementation kept read call and byte counts unchanged on shuffled, sparse and paired controls. Win64 traces under Wine recorded 25,016 to 810 reads for 25,000 ascending headers, 2,064 to 62 for reversed directory order, and 70,018 to 2,242 for the ZIP64 control. All six inventory summaries matched the previous CLI. [ZIP format rules](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT) · [Earlier read-window prototypes](https://github.com/strmt7/FlitzZip/blob/296f78e8077c172e883349aced6e1f8ca2024b5b/IMPLEMENTATION_PLAN.md#c02--cpu-codec-and-streaming-efficiency)

The native test checks directory order, a header crossing a window, cancellation, rename and immediate reopen. A full shuffled inventory of 12,001 members matched both the previous CLI and the independent producer, including a 4,520-byte pathname. An independent compressed archive restored 6,291,550 bytes and 15 paths through both direct and staged extraction. The desktop preview model exercised the 250,000-visible-row limit and retained the complete destination counts in the following archive.

The window now covers ZIP verification at `dff2654`. The Miniz reader still validates local headers and decoded CRC and size. The window restores the original callback before the archive closes, including on an exception from the progress observer. Six public verification comparisons returned identical JSON under Wine. Read counts changed from 24,017 to 724 on ascending ZIP, 6,160 to 108 on reverse-order ZIP and 140,019 to 4,126 on ZIP64. The shuffled fixture went from 24,589 to 24,418. Sparse and paired controls were identical. An independent Deflate ZIP matched the expected SHA-256 and restored 6,291,550 bytes across 15 paths in direct and staged extraction. Read counters describe the fixture and process I/O. [Pinned Miniz validation](https://raw.githubusercontent.com/richgel999/miniz/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_zip.c) · [Windows I/O counters](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-io_counters)

Bandizip documents decoded CRC checks and a command-line archive test. PeaZip documents checksum and hash tools, and the 7-Zip decoder provides an archive test. Use FlitzZip's `verify --json --expect-sha256` to record decoded ZIP validation and an independently supplied archive digest in one result. Pair it with `inspect --summary --json` against the proposed destination and a staged restore to confirm the same filenames and bytes through the backup and recovery workflow. [Bandizip integrity test](https://en.bandisoft.com/bandizip/help/archive-test/) · [PeaZip checksum features](https://peazip.github.io/) · [7-Zip test command](https://github.com/ip7z/7zip/blob/main/C/Util/7z/7zMain.c) · [FlitzZip CLI options](docs/cli.md#commands-and-options)

Extraction now uses the local read window at `cbb5709`. Entries with at least 4 KiB of packed data use the original reader to avoid prefetching their headers. The unrestricted trial increased paired-layout reads from 209 to 273. The final CLI read the same 209 calls and 4,508,723 bytes as the baseline. Sparse reads also matched. Archive read counts changed from 401 to 35 on ascending, 784 to 31 on reversed, 1,039 to 939 on shuffled, and 116 to 55 on Deflate controls. Direct and staged restores produced the expected paths, bytes and timestamps on all six fixtures under Wine.

The current ZIP observer can cancel in metadata admission before extraction creates its destination. ZIP creation publishes a completion snapshot after closing private output. A callback can cancel then while preserving the previous archive. Extraction publishes final completed-entry counts. Direct and staged tests interrupt decoding of the fourth member while the read window is active. The direct restore preserves the occupied fourth member. Before the staged merge, cancellation preserves the existing destination files and removes the private output tree. Both routes can rename and retry the same source.

1. Reproduce the verification control on Windows with `flitzzip_tests.exe '=zip_inspection_and_verification_across_read_windows'`. Record the two process-counter rows, directory order, exact counts, cancellation during a decoded entry and immediate reopen. Repeat `verify --json --expect-sha256` on an independent Deflate archive with a large member crossing the window.
2. Reproduce the extraction control. Compare archive-only calls and bytes on both direct and staged extraction, with dense, reverse, sparse, shuffled and compressed controls. Compare restored paths, bytes and timestamps. Interrupt after three members in a dense fixture and preserve the occupied fourth member. Verify that the source can be renamed, the private output is removed and the retry restores all members.
3. Exercise ZIP progress through the preparation and publication boundaries. A preparation callback during membership scanning must be able to cancel before creating a destination. A completion callback after closing a private written ZIP can cancel while preserving the previous archive. Final extraction progress counts files already published to the adapter's destination. Compare an empty member, a directory and an ordinary file with exact retry.

The 7z adapter uses the active private publication transaction at `d4c768d`. After metadata admission, it checks each member's length and available CRC during extraction into the private directory. The transaction starts the final merge after every member validates. Direct restore validates every regular member before writing destination files. Use the exact live staging directory when routing the transaction through the format registry. [Extraction contract](docs/compatibility-stream-contracts.md#native-library-extraction-cancellation)

An independent two-folder archive verified cancellation in the second folder, previous bytes and timestamp, private cleanup and exact retry. Additional native cases checked the active-stage boundary and the desktop route with a Unicode 7z archive. On the 192-folder Deflate control, staged archive reads fell from 780 to 396 and bytes fell from 6,342,343 to 3,196,615. Direct and solid controls matched. In Win64 Debug under Wine, the separate 48 MiB, 16-folder control recorded median elapsed times of 0.490 and 0.367 seconds. Reproduce the comparison using an independent manifest, test both publication policies and record read counters separately from time. [Pinned SDK folder cache](https://github.com/ip7z/7zip/blob/26.06/C/7zArcIn.c)

`54f159d` preserves the extended Windows staging prefix when joining a normalized member relative path. It allocates one shared 256 KiB copy window on the first nonempty file and uses the existing reservation lifetime for cleanup. Independent wimlib capture and byte comparisons passed on 514 files through direct and staged extraction. Eight focused tests passed, including mixed file sizes, Unicode names, cancellation and distinct image directories. The local Wine long-path test failed in filesystem canonicalization. A direct 345-character Win32 path probe then reproduced error 234 from GetFinalPathNameByHandleW with both 270- and 32,768-character buffers. The native MSVC package at `b167f07` passed both WIM cases. [Windows long paths](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation) · [WIM stream contracts](docs/compatibility-stream-contracts.md#native-library-extraction-cancellation)

The 514-file WIM comparison used the same path correction in both Win64 Debug executables under Wine. Across five alternating samples per executable, the median process CPU time after discarding the first sample went from 3.154 to 1.364 seconds for direct restore and from 3.870 to 2.248 seconds for staged restore. Both restored 2,112,117 bytes and the empty directory. Repeat the comparison with MSVC Release and a representative capture before using the result as a Windows performance claim. Record method, file-size distribution, cache state, publication mode and a byte-exact manifest. [wimlib capture controls](https://wimlib.net/man1/wimcapture.html)

`b167f07` uses one argument contract for extract, verify and inspect. The original CLI accepted an empty argument before a valid archive in extraction and verification. The rebuilt CLI rejected all 12 invalid controls, preserved the missing extraction destinations, and processed a dash-prefixed archive after `--` in all three commands. The packaged format matrix passed its exact-one-archive cases through the Windows argument encoder. It checked the diagnostics and the absence of invalid extraction destinations. [CLI argument contract](docs/cli.md)

The LZMA dictionary-output trial passed 18 focused Windows-target tests and restored three independent XZ Utils fixtures exactly. The Debug control showed lower process CPU time on two 32 MiB inputs. Repeating with optimized SDK and adapter objects gave mixed CPU results and small elapsed differences. Defer adoption until a representative Windows Release comparison establishes a useful benefit. Include known-size endings, end markers, dictionary wrap and publication cancellation in that comparison. [Pinned dictionary interface](https://github.com/ip7z/7zip/blob/26.06/C/LzmaDec.h) · [XZ Utils controls](https://tukaani.org/xz/man/xz.1.html)

Gzip verification traces from the repaired Win64 LLVM CLI counted archive read bytes on two synthetic, concatenated-member controls. Both independently decoded to 8 MiB. Adding `--sha256` or a matching `--expect-sha256` read one additional compressed-file length, 8,391,204 bytes for the dense control and 24,568 for repeated records. Across three observations per case, both digest options had the same byte counts. An expected-digest mismatch stopped before decoding. Keep that ordering when evaluating future I/O changes. These counters measure the named process reads under Wine. [CLI verification contract](docs/cli.md#commands-and-options)

The directory digest buffer comparison used a Win64 LLVM `-O2` integrity object under Wine and the same RAM-backed fixture on both sides. For 8,192 Unicode-named files and 65 directories, five retained alternating runs had median wall time go from 5.69 to 3.26 seconds and process CPU time from 3.09 to 0.95 seconds. Both versions matched the independent directory digest and counters. Mixed sizes, an empty tree and a standalone multi-window file also matched.

A separate 1,024-file staged ZIP restore through Win64 Debug CLI builds under Wine took median 19.11 and 6.13 seconds with output hashing. The controls with only the expected source digest took median 5.63 and 6.33 seconds. All 16 restores preserved every file and empty directory. Treat this as a synthetic local comparison. Before using a throughput claim, repeat with Windows Release, representative file counts and storage, and the same source hash and publication settings. [Digest implementation](https://github.com/strmt7/FlitzZip/commit/713c8ac40aa426e48f4932c5c6ccf419c8f5e86b) · [Benchmark method](docs/comparative-benchmark-methodology.md)

### Directory manifest collection and ZIP timestamps

Manifest collection and verified ZIP creation now reuse admitted source metadata. A 1,024-file control produced byte-identical ZIPs with 129 explicit directories. Source metadata syscalls fell from 15,360 to 13,312 in the Win64/Wine trace. Wall-clock samples overlapped. Reproduce the result with identical source paths, dates and verification settings before comparing throughput. [Manifest and ZIP qualification](docs/development/archive-qualification.md#directory-manifest-collection-and-zip-timestamps)

#### Restoring archived directory times

Explicit directory times are applied after child files and respect overwrite policy in both publication modes. The Windows matrix checks files and directories at paths of at least 320 UTF-16 units. [ZIP directory restore trials](docs/development/archive-qualification.md#restoring-archived-directory-times)

#### UTC ZIP metadata follow-up

ZIP and ZIPX prefer the representable NTFS modification timestamp, then Extended Timestamp UTC seconds and then the DOS field. The independent matrix compares local and central metadata, time zones, readback and packaged Windows output. [UTC ZIP evidence](docs/development/archive-qualification.md#utc-zip-metadata-follow-up)

### TAR, 7z, WIM, CPIO, RPM and AR modification-time preservation

Preserve each format's representable dates through the shared publication contract. TAR and CPIO writers also capture source dates before output reservation. Windows CPU packages at `70b9e34` and `29f7354` passed the 36 format routes. The qualification records detail the writer controls, package digests, measured coverage and remaining checks. [TAR and container qualification](docs/development/archive-qualification.md#tar-7z-wim-cpio-rpm-and-ar-modification-time-preservation)

### Additional compatibility restore dates

`2322680` adds dates to ISO, CAB, XAR, Gzip, LHA, stored ARC and stored ARJ. The independent comparisons cover UTC dates, local DOS dates, precision, file bytes, and both publication modes. `57561f8` repairs the fractional LHA expectation in the MSVC test clock conversion. [Compatibility trials and hosted evidence](docs/development/archive-qualification.md#additional-compatibility-restore-dates)

### CAB restore preview

`57561f8` uses the existing CAB metadata reader for CLI and desktop preview. It reports names and declared sizes with read-only destination decisions. The new package procedure also exercises a separate CAB producer with the portable, installed and repaired CLI. [CAB preview qualification](docs/development/archive-qualification.md#cab-restore-preview)

1. Make a stored cabinet, an MSZIP cabinet and an LZX cabinet with an independent producer. Include a nested path, an empty file and files in different folders. Record the cabinet digest and the expected restored member digests outside the output tree. [Published Makecab fixture recipe](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/test/test_read_format_cab.c)
2. Run `inspect --json --output <owned-folder> --expect-sha256 <digest> -- <cabinet>`. Require the exact names, declared sizes, and available or existing-file decisions. Preserve the output folder and any occupied bytes. Then run `verify --json --expect-sha256 <digest> -- <cabinet>`. Require `readback=complete`, matching digest and exact entry and decoded-byte totals. [CLI contract](docs/cli.md#check-readiness-and-inspect-archives)
3. Use a cabinet with a bad checksum and its own correct digest to confirm that decoding can fail even when the file identity matches. Check rollback with a previously occupied destination. Cancel a valid restore after the first complete member reaches private staging. Compare the original destination and require staging cleanup. Retry from the valid cabinet, confirm explicit overwrite and compare every restored file. The focused case is `cab_staged_restore_preserves_destination_on_decoder_failure_and_cancellation`. [Native contract](tests/cpp/test_cab_compat.cpp)
4. Repeat CAB preview and verified restoration through the portable, installed and repaired CLI. Use the desktop's **Ask before overwriting** policy to check **New** and **File exists**, then cancel and retry one occupied-file replacement. Compare the target hash and a separate sentinel. Finish with the physical Windows 11 procedure on the actual candidate. [Package qualification](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution) · [Desktop acceptance](docs/development/release-implementation-plan.md#interactive-windows-11-procedure)

A Win64/Wine probe verified a published LZX cabinet at a Unicode input path of 412 UTF-16 units. Both publication modes restored its four files to a short destination. A separate Wine probe opened the deep output directories and reproduced error 234 during the `GetFinalPathNameByHandleW` buffer-size query. The short ASCII and Unicode controls returned the required sizes. Use the CAB format matrix to repeat the native Windows deep-path result. [Windows path syntax](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation) · [Win32 final-path query](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfinalpathnamebyhandlew)

A separate 4,096-member Win64/Wine control compared stored and MSZIP cabinets containing small nested files and empty members. The candidate read 311,452 bytes during preview on each cabinet, down from about 16.8 MB in the preceding CLI. It verified all 4,096 members and their declared bytes. 7-Zip list read 295,936 and 272,785 bytes, respectively. These counts describe the two valid fixtures and their named archive I/O. [7-Zip comparison build](https://github.com/ip7z/7zip/releases/tag/26.06)

With one logical CPU and RAM-backed fixtures under Wine, the median complete CLI preview took 217.6 → 207.3 ms for stored and 211.0 → 195.6 ms for MSZIP. The 128-member staged restore took 848.8 → 846.8 ms and 868.3 → 851.2 ms. Each cell used 12 measured process launches after warmup. The restore check compared every file after each run. Compare native Windows elapsed time and storage reads on the same fixtures before making an end-to-end throughput claim.

### Shared Zstandard dictionaries for selective small-file recovery

The CPU prototype compared independent frames, shared dictionaries, small groups and solid layout across five corpora. An 8 KiB dictionary reduced stored bytes on authored source and generated records. Independent frames usually read less for a cold single-file request. Opaque inputs favored raw storage. The next comparison needs equivalent create-and-verify budgets, repeated requests and the native index contract. [Dictionary experiments](docs/benchmark-research.md#shared-zstandard-dictionaries-for-selective-small-file-recovery)

#### Indexed archive prototype

The indexed prototype independently verified 315 complete layouts and 3,213 member names and payloads through the Win64 app-local Zstandard runtime. The research record includes complete image sizes, cold read costs and the adoption steps. [Indexed results](docs/benchmark-research.md#indexed-archive-prototype)

### DirectStorage 1.4 and Zstandard request sizes

Microsoft ships DirectStorage 1.4 with CPU and GPU Zstandard decoding and recommends requests of up to 256 KiB. CPU tests show what those boundaries cost archive writers and what selective recovery can gain. In the 1 MiB midpoint trials, selected-file reads fell about 45% at the 95th percentile on project source and 25% on a held-out tree, including both indexes. The images grew about 2.6% and 0.03%, respectively. The pinned Windows CLI recovered all six dictionary-free window-boundary fixtures, a seekable 35-frame Zstandard stream and an independent eight-block XZ stream. Use the full evidence and decision criteria for further CPU work and maintainer-led device qualification. [DirectStorage and Zstandard research](docs/benchmark-research.md#directstorage-14-and-zstandard-request-sizes) · [XZ block and index format](https://tukaani.org/xz/xz-file-format.txt)

The 0.8.0 candidate uses Zstandard 1.5.7. Stock 1.6.0 and the pinned sources produced the same sizes across 108 settings and recovered exact bytes in every measured pair. Median decoder times varied by setting. Complete application performance and the app-local runtime contracts are the adoption checks. [Win64 runtime results and adoption steps](docs/benchmark-research.md#win64-cpu-runtime-comparison)

In the repeated one-shot workspace sweep, stock 1.6.0 used eight more encoder context bytes in every setting. The decoder context remained 95,984 bytes. The level-9 estimated encoder budget rose from 13,100,056 to 13,100,064 bytes. The application benchmark must also account for decoded-frame cache, input, output and worker buffers.

## Approved Entropy Extension

The pending native entropy extension has separate correctness and adoption criteria. [Criteria](docs/development/work-package-criteria.md#approved-entropy-extension)

### N01 — Integrated Correctness Before Adoption

Require integrated correctness before adopting the proposed format extension. [Criteria](docs/development/work-package-criteria.md#n01--integrated-correctness-before-adoption)

### N02 — Representative Effectiveness And Research

Evaluate representative workloads before making size or speed claims. [Criteria](docs/development/work-package-criteria.md#n02--representative-effectiveness-and-research)

## B00, B01, B02 And B03 — Build And Observation Contracts

Qualify build behavior, observation modes and executable identity. [Criteria](docs/development/work-package-criteria.md#b00-b01-b02-and-b03--build-and-observation-contracts)

## D01, R01 And T01 — Dependencies, Analysis And Portable Tools

Maintain dependency, analysis and developer-tool contracts. [Criteria](docs/development/work-package-criteria.md#d01-r01-and-t01--dependencies-analysis-and-portable-tools)

## Batch Decisions And Resumption

Keep a change when a relevant consumer demonstrates the repair or improvement.
Record the outcome of a disproved hypothesis or the prerequisite for blocked work.
Resume it when source, behavior or external evidence changes. Keep N01/N02 and
remaining C01/C02 optimization research open under their own criteria. Use the
candidate's actual receipts and the release criteria for the publication decision.

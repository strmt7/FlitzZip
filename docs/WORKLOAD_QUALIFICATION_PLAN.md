# Flitz suite workload qualification plan

Reconciled 2026-12-30. Applies to FlitzZip, FlitzFS and FlitzRAM as a shared
engineering acceptance policy, alongside each repository's existing product and
release plans. It does not replace prior verified results or discard the
existing format readers, recovery routes, implementation history, or supported
features. This plan is prospective wherever a test is not explicitly identified
as measured. No package installation, release, version increment, Store
submission, paid service, driver signing, or security-policy change follows
from this plan.

## 1. Non-negotiable release constraints

- Windows 11, Microsoft Store freeware, with optional paid features through
  the official commerce mechanism. Any new paid-work gate must leave existing
  data access, recovery, cancellation and free baseline operations available.
- Zero upfront, recurring, independent distribution, licensing, driver,
  signing, or component royalty fees. For non-game apps using Microsoft
  commerce, the standard 15% Store fee and additional documented Store
  transaction deductions are accepted only from actual sales proceeds,
  not as separate charges. The [Microsoft market adjustment table](https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/msix/market-selection)
  lists, for example, a 2.24 percentage-point Commerce Expansion Adjustment
  for Greek gift-card transactions. This is not a universal fee cap; recheck
  the applicable terms before release. An otherwise technically good paid
  route is rejected. No Store submission approval is implied.
- Preserve backwards recovery, deterministic wire compatibility, input data,
  existing commercial grants and third-party notices. Do not equate public
  source with unrestricted commercial rights or an open scanner count with
  release clearance. Rights and history remediation are independently tracked.
- Local-drive semantics are required for FlitzFS and the appropriate
  RAM-backed volume semantics for FlitzRAM. A network-share, placeholder, or
  isolated data-container demonstration is not proof of the required behavior.
  No WinFSP reliance, unsupported custom driver, paid signing or weakening of
  Windows security. Confirm current supported inbox routes and their limits
  separately from product data-plane correctness.
- Keep Smart App Control enabled for final qualification. Do not change host
  policy, install a driver, format or target a real disk, or touch user data.
  All write, power-loss, fault and recovery trials target deliberately created,
  owned and capacity-bounded disposable test objects.

## 2. Benchmark selection and evidence hierarchy

Prefer current, independently maintained benchmarks used by reviewers and
industry. Versions, licenses, dataset rights and publisher hashes are pinned
at acquisition, not inferred from a similarly named project. Tools are
development-only unless distribution separately qualifies. Datasets are not
bundled into a product or copied into a repository without explicit rights.

| Priority | Candidate | Meaning and limit |
| --- | --- | --- |
| P0 | AITDCC 2026 public/held-out methodology, exact publisher corpora; current DBLP snapshot | Diverse byte-lossless evidence, complete output size, time and memory, external holdout. Adapted trials are not official challenge scores. |
| P0 | LZBench 2.5 methodology; current Zstd, Brotli, LZ4, XZ and Gzip references | Compare identical rights-confirmed inputs, thread/capacity/time budgets and complete independent recovery. Preserve the existing Silesia exclusion from new runs/headline publication because member rights are not jointly cleared; its older numeric results remain historical evidence. |
| P0 | Microsoft DiskSpd 2.3 Windows storage workflows | Sequential and random reads/writes; latency distribution and IOPS at controlled queue depths. Use only a verified-owned test file on a test volume; no physical disk target. |
| P1 | Current fio documented mixed-block, compressible and deduplicated-buffer controls | Adapt workload geometry to the same storage semantics; preserve GPL tool separation and never redistribute as part of Flitz. |
| P1 | MLPerf Storage 3.0 workload shapes | AI training, checkpoint, vector search and KV-cache patterns; local bounded adaptations are not official submissions or scores. |
| P1 | Google Benchmark repetition/interleaving methodology | Controlled repetitions for microbenchmarks; distinguish speed, size, CPU consumption and peak memory. |
| P1 | ClickBench / JSONBench | Contemporary columnar and semi-structured data shapes. Use only rights-confirmed acquisition. No database benchmark ranking from byte-only trials. |
| P2 | SPECstorage Solution 2020 and SPC-1 v3 specifications | Workload-design references, e.g. software build, image/genomics data and enterprise mixed I/O; no paid suite or official mark/score. |

Primary sources consulted 2026-12-30:
[AITDCC paper](https://arxiv.org/html/2606.17712v1);
[DBLP snapshot](https://doi.org/10.4230/dblp.xml.2026-05-01);
[LZBench](https://github.com/inikep/lzbench);
[Zstd](https://github.com/meta/zstd);
[DiskSpd](https://github.com/microsoft/diskspd);
[fio](https://github.com/axboe/fio/blob/master/HOWTO.rst);
[MLPerf Storage](https://mlcommons.org/benchmarks/storage/);
[Google Benchmark](https://github.com/google/benchmark/blob/main/docs/user_guide.md);
[ClickBench](https://github.com/ClickHouse/ClickBench);
[SPECstorage](https://spec.org/storage2020/);
[SPC specifications](https://www.storageperformance.org/specifications).
Check each current license and complete dependency closure before executable
acquisition; use official release and exact version provenance.

## 3. Cross-product workloads and scale

Preserve existing independently rights-reviewed numeric cohorts (including UCI household-power, bike-sharing and Beijing air-quality excerpts), their exact recorded attribution and permissions, alongside the 2026 DBLP and T2T reference workload lanes. Do not fetch a mixed corpus merely because its runner is open source.

Freeze the input tree or trace before running a candidate. Include empty files,
small metadata-heavy trees, text/source/log/JSON/XML, structured tabular and
database-like files, executables and already compressed images/audio/video,
sparse and incompressible data, exact and near duplicates, mixed entropy,
large sequential objects, random and skewed hot/cold accesses. Do not tune only
for a public training cohort: use disjoint chronological or external holdouts,
sealed before selecting a candidate, and report losses as well as wins.

| Tier | File and data scale | I/O / memory characteristics |
| --- | --- | --- |
| T0 | Empty; 1 byte; 4 KiB; block boundary ±1 | Frame validation, EOF, no-op, partial read, reject malformed |
| T1 | Hundreds to thousands of files; 1–64 MiB | Small-file metadata, directory creation, tiny reads and mixed sizes |
| T2 | 10,000–100,000 files; 64 MiB–2 GiB | Concurrent readers/writers, rename, delete, restart and random hotset |
| T3 | 1 million files or workload-equivalent trace; 2–32 GiB | Budget-gated only; pressure, tail latency, long-run stability |
| T4 | Beyond RAM, large sparse logical extents and multi-session | Explicit provisioning/pressure limits; pause or refuse rather than exhaust |

For storage workloads start with 4 KiB/16 KiB/64 KiB/256 KiB/1 MiB requests,
sequential and random, 100/0, 70/30, 50/50 and 0/100 read/write, queue depths
1/4/16/32, 1/2/4 workers; then derive a bounded fractional subset from host
capacity. Include fsync/flush semantics, flush burst, hot and cold repetitions,
backpressure, error injection and cancellation. Scale only one parameter at a
time between adjacent tiers. Large tests only after admission evidence and
correctness of lower tiers; no synthetic virtual address capacity is presented
as resident RAM or allocated disk space.

## 4. Metrics and candidate acceptance

For every measured data item record exact input bytes/hash, mode/effort,
complete encoded bytes (headers, metadata, tables, dictionaries, padding and
index included), ratio and saved bytes, independent cold restoration and
SHA-256, full/high-percentile selected recovery cost, peak committed/resident
memory, total read/write/amplification, wall time and CPU time. Separate CPU
single/multi-thread, full GPU pipeline including transfers and setup, device
kernel only, cold/warm, storage cache, and complete application results.
Capture GPU device, driver, API, compiler, clock/power policy and any
unsupported/fallback disposition. Never mix a GPU-only kernel or estimated
work count with full end-to-end throughput.

Run a warm-up, then at least five paired alternating/randomized repetitions
for exploratory timing and at least nine for candidate promotion where
practical; publish median, range, p95 where sample size supports it, variation,
actual count, failures and exact environment. Do not change clock/thermal or
security settings. If uncontrollable load or throttling prevents comparable
runs, retain correctness evidence only. Compute Pareto fronts separately by
workload class and thread/budget class; a ratio claim requires strict complete
size savings and a speed claim needs reproducible matched end-to-end timing.
Reject regressions in recovery, security, deterministic format, or resource
limits, regardless of compression improvement. Keep a safe raw fallback for
opaque data and a known-capability CPU path; GPU output must produce identical
decoded bytes and established equivalent wire/selection policy. Keep losses
visible, never report an extrapolated or official benchmark score.

## 5. Product workstreams and stop tests

- FlitzZip: create, list, verify, extract every supported format; selected file
  and complete tree recovery; preserve legacy readers and archive layout.
  Test filename round trips and case, long path, empty entry, interruption,
  malformed directories, duplicate names and traversal refusal. Exercise
  actual CLI then GUI and Store candidate, not just fake backend contracts.
  Compare full archive and selected recovery against peer tools.
- FlitzFS: exact member/block and durable metadata transactions, concurrent
  read/write views, sparse update, crash and replay, full flush ordering,
  volume capacity, invalid/corrupt/torn blocks, no stale acknowledgement,
  bounded expansion. Validate local-drive semantics and normal Windows
  applications, independent recovery path, and clean Store eligibility.
- FlitzRAM: allocator and pressure control, sparse-volume mixed reads/writes,
  capacity limit, discard/zero, generation and ownership, interruption,
  close/reopen and recovery policy. Refuse pressure without loss of existing
  readable data. Validate actual supported local volume, Windows app access,
  and long mixed workloads; no disguised container or mounted-network claim.
- Shared codec: versioned format/readers, deterministic bounded selection,
  strict whole-price comparison against strongest incumbent, independent
  decoder/cold slices, fuzz/property tests, all levels, integer-safe
  arithmetic, bounded peak memory, no default promotion without holdout.
- GPU: first qualify existing stock Windows SDK and AMD device (DXC/HLSL,
  D3D12 baseline, HIP if the finite supported development route qualifies).
  Compile and validate bounded tiny dispatch, data-transfer/readback and
  independent CPU reference; progress to block primitives and complete codec
  only after exact parity and known retirement, then measured whole-product
  pipeline. Preserve CPU fallback for older unsupported GPUs.

## 6. Ordered implementation and release gates

1. Reconcile all current main histories and existing implementation/benchmark
   plans, including previously verified kernel/codec/GUI work. Identify every
   actual route, feature, rights restriction, unsupported OS/driver capability,
   and current dependency or scanner result. Keep third-party provenance.
2. Run strict/sanitized portable checks, fault/format/ownership regression,
   exact first-party workload generation, and independent reference decode.
   Enroll maintained tests and ordinary CI without changing feature defaults.
3. Prove official Windows native build/test and actual CLI/volume operations
   on owned disposable fixtures. Apply the same coverage, rights/inventory,
   dependency audits and risk-based security workflows across all three.
4. Qualify actual stock compiler and AMD device capability with low-load
   gated test, then matched CPU/GPU measurements at T1/T2; scale to T3/T4 when
   resource and pressure guarantees pass. Report CPU and GPU separately.
5. Resolve data-loss or correctness blockers first; profile representative
   workloads, optimize the actual bottleneck, re-run matched tests including
   adverse/holdout cohorts before promotion. Reject speed-only weakening.
6. Verify zero-fee distribution/commercial rights and supported local
   mounting separately. Use current Microsoft Store readiness checklist and
   Windows App Certification Kit, correct packaging/entitlement/privacy,
   accessibility, install/update/uninstall and Smart App Control behavior.
   See existing Store readiness documents. Qualification is not a submission.
7. Only after all mandatory gates are evidenced, present release readiness
   and remaining limitations to the owner. Do not submit or release.

Sources for step 6:
[Store readiness checklist](https://learn.microsoft.com/windows/apps/publish/store-readiness-checklist),
[Windows App Certification Kit](https://learn.microsoft.com/windows/uwp/debug-test-perf/windows-app-certification-kit-tests).

## 7. Dated implementation evidence and next decisions

### Standardized-scale adaptation (2026-12-30)

MLPerf Storage 3.0's published 8B checkpoint profile describes eight processes,
16 files and roughly 105 GiB, with 10 checkpoint writes followed by 10 reads,
flush durability, and cache-control or a data size of at least three times
node memory. Its training profiles also use different request scales: Unet3D
large files around 140 MiB and RetinaNet small files around 315 KiB; the
published qualification includes at least five times aggregate DRAM, 500
batches and five runs. These are standard workload geometry references, not
claims of an official score.

Initially adapt checkpoint geometry to eight logical writers/16 shards,
10 write epochs followed by 10 independently verified read epochs, explicit
flush/barrier and complete SHA-256 restoration. Use 64 KiB shards for the
bounded RAM model, or 4 MiB shards for an admitted FS/ZIP private-file case;
retain the standard's relative partitioning without pretending the reduced
scale meets official memory or cache requirements. Start with serialized
ownership where required by the existing product, then qualify concurrent
workers under aggregate resource admission. Keep the separately existing
tiny-file/metadata workload; checkpoint geometry does not replace it.
[MLPerf Storage official benchmark and rules](https://mlcommons.org/benchmarks/storage/).

### Genuine current diagnostics (2026-12-30)

These are measured engineering results, not public leaderboard submissions,
whole-product rankings, mounted-device performance or Store release evidence.
No timing rank is claimed. Preserve exact prior source, input, and result
receipts separately; no external source bodies are included by this document.

- Each compression sample below consists of 24 uniform 64 KiB chunks plus the
  exact final 45,696-byte tail of a separately acquired 250,000,000-byte
  publisher prefix (1,618,560 selected bytes per dataset). Complete restorations against independently frozen input bytes and three
  cold slices per chunk were checked. Flitz uses its own maintained decoder,
  not an independently implemented decoder. Original
  Flitz ordinary V1 strict and ASan/UBSan arms matched exactly; this is a
  private block-codec correctness lane, not the current shipping archive or
  volume/default path. Complete paid bytes include the same canonical
  metadata and 200 bytes of per-frame length prefixes within each dataset.

| Fixed sampled input | Flitz V1 paid bytes | Zstd 1.6.0 level 19 | Brotli 1.2.1 noted level |
| --- | ---: | ---: | ---: |
| DBLP May 2026 | 304,492 | 323,131 | 278,459 (11) |
| T2T CHM13 v2 | 472,939 | 464,907 | 440,726 (11) |
| OpenStreetMap Portugal Dec 2026 PBF | 1,621,935 | 1,622,484 | 1,621,795 (3) |

  DBLP source is [CC0 1.0, snapshot publisher](https://drops.dagstuhl.de/entities/artifact/10.4230/dblp.xml.2026-05-01).
  T2T source is [CHM13 project](https://github.com/marbl/CHM13), CC0 evaluation;
  OpenStreetMap data is from [Geofabrik](https://download.geofabrik.de/europe/portugal.html),
  © OpenStreetMap contributors under [ODbL 1.0](https://www.openstreetmap.org/copyright).
  Use the separately pinned acquisition and attribution; no corpus
  redistribution or broader data/license claims. T2T lost all 25 chunk
  comparisons to both noted references; OSM is nearly incompressible, and a
  safe raw/fallback price remains essential. DBLP is not representative of
  all files. Separately, the whole 250,000,000-byte DBLP reference frames
  (not matched 64 KiB chunk prices) restored exactly: Brotli 1.2.1 level 11
  29,063,886 bytes, Zstd 1.6.0 level 19 30,703,816 bytes, and GNU gzip 1.13
  level 9 49,825,815 bytes. No whole DBLP Flitz result is inferred.

- FlitzFS private 100,000-file model: 17 bytes per file, 50 directories,
  exact independent reopened inventory and all 100,000 reads, logical
  1,700,000 bytes versus modeled image extent 670,384,128 bytes (394.34x).
  Population performed 676,823,040 modeled image write bytes and 2,358
  fences, while writable attach reported zero backing writes. This is a
  concrete metadata/history growth problem, not an actual disk-usage or
  mounted-file-system score. Test the identical 100,000-member geometry
  through the existing verified compaction path, with source retained until
  exact recovery then independently reopen the selected target; quantify
  complete footprint, peak simultaneous ownership and all additional I/O.
- FlitzFS current x64 and arm64 native CPU source qualification passed
  4,195,328 raw bytes, six writes, one barrier, six cold reads and 22
  authority refusals. It is not physical mounting, driver or Store proof.
- FlitzFS mixed 1,024-operation raw model (717 reads/307 writes of 4 KiB):
  opt-in retained-group protected record/index/padding bytes fell from
  45,268,992 to 23,011,328 (-49.17%), and total model backing writes from
  47,783,936 to 25,526,272 (-46.58%). The cost is higher model reads:
  read-operation phase 78,398,096 to 98,603,350 (+25.77%), write-operation
  phase 72,418,334 to 132,873,936 (+83.48%). Both strict and sanitizer
  arms exactly restored the same final data. No default promotion; measure
  the read/write trade-off and retain prior semantics.
- FlitzRAM private 1,024-operation sparse model: 717 reads and 307 writes,
  strict and sanitizer exact results, no real physical memory pressure,
  mounted volume or device timing claim. Optimize the measured path cost
  under the same pressure/ownership/recovery gates and retain the prior
  default until separate performance and correctness selection.

The next decision is based on matched complete costs and recovery, not
sample-specific ratio claims: prioritize FlitzFS metadata growth and
compaction, FlitzRAM occupied-read staging, and FlitzZip real T1/T2 CPU fixture
and archive correctness. Physical AMD and local Windows volume semantics
remain separate mandatory gates.

### Dated verification follow-up (2026-12-30)

- The exact FlitzFS 100,000-file compaction model above has now been run.
  Modeled image extent fell from 670,384,128 to 36,913,152 bytes (-94.49%);
  history and padding fell from 631,899,254 to 1,142 bytes. Source and
  target independently restored every file exactly. The simultaneous
  selected-plus-retained-source extent was 707,305,472 bytes; target plus
  selection head after known source retirement was 36,921,344 bytes.
  Like-for-like inventory plus selected-readback parts consumed
  2,806,211,080 modeled image read bytes versus 3,596,993,032
  before compaction (-21.98%). The earlier total un-compacted readback
  phase was 3,597,415,738 bytes including a separate 422,706 bytes
  of root/top/listing and other work, not a like-for-like comparator.
  This is a read-only selected-target reopening comparison, not a matched
  writable attach. The packed image still occupies 21.71x the 1,700,000
  logical bytes: metadata cost remains a concrete improvement target.
  No physical-device speed, fault/cancellation proof, automatic compaction
  policy, default change or official benchmark score is inferred.
- FlitzZip T2 private fixture generation has now passed: 100,000 files,
  1,100 directories and 80,370,000 logical bytes, with a matching
  independent complete-tree readback and the fixed streaming wire digest.
  Ten frozen size classes were generated through known exclusive owners.
  This is fixture-only correctness, not a compressed archive/create,
  verify/extract, timing, native Windows or GPU result. The admitted small
  native T1 archive roundtrip remains the prerequisite for a T2 archive.

- FlitzZip T1 has subsequently passed six genuine Windows Release
  archive roundtrips with the maintained native CPU CLI, 4,726 files
  and 116 directories. The six cases contain 18,089,108 logical bytes
  and complete FLZIP archives totaling 6,523,611 bytes (2.77x aggregate
  logical-to-archive ratio). Encode used level 5, two workers and two
  in-flight blocks, force-CPU, and verification after write; separate
  verification and extraction with pre-publication validation matched
  the complete independent source/extract manifest and file bytes.
  The same-event native build had HIP OFF. Forty-five direct child
  lifecycles completed with known close. This is native CPU correctness
  in six bounded realistic file trees, not a timing rank, a whole
  standardized-corpus score, an independent Flitz decoder, a physical
  AMD result, or Store/package/release acceptance. T2 archive
  qualification is now the next bounded native stage; the 100,000-file
  fixture result above remains fixture-only until the full archive
  roundtrip independently passes.
- Future Windows App Certification Kit performance qualification should
  include a low-powered supported PC as recommended by Microsoft
  ([official WACK guidance](https://learn.microsoft.com/windows/uwp/debug-test-perf/windows-app-certification-kit)).
  Use a separately authorized low-capacity host, not an unattended
  machine or one the owner has powered down. Package/developer tooling
  can change Developer Mode or certificate trust; do not invoke those
  mutations ([WinApp CLI security](https://github.com/microsoft/winappCli/blob/main/docs/security.md)).
  Actual user-mode Store acceptance and signing remain independent gates.

### Current workload matrix, conformance and follow-up (2026-12-30)

**Archive tiers and complete price.** The six exact T1 archive lengths
support a more useful decision than the aggregate ratio:

| T1 real/native CPU case | Logical bytes | Complete FLZIP bytes | Difference |
| --- | ---: | ---: | ---: |
| Empty/metadata | 0 | 448 | +448 |
| Tiny 256 | 8,320 | 26,590 | +18,270 |
| Small 4096 | 8,390,656 | 2,553,297 | -5,837,359 |
| Exact/near duplicate 257 | 1,052,672 | 1,073,569 | +20,897 |
| Mixed structured 96 | 8,388,608 | 2,802,462 | -5,586,146 |
| First-party source 17 | 248,852 | 67,245 | -181,607 |

The tiny-file and near-duplicate cases expand despite exact restoration.
Do not hide these losses in an average. Measure the actual directory/index,
packed-group candidate overhead, retained dedup search and full verification
cost before changing grouping or reuse. An original grouping candidate must
pay every metadata and independent recovery byte and retain raw fallback.
A T2 100,000-file fixture is already qualified independently, and the
separate default-off source carrier has frozen full-listing validation
(101,101 entries including the root), verification, extraction and independent
source/readback checks. Its neutral parser and guards are not a native
archive benchmark. Keep the explicit one-event gate dormant except during
its separately authorized actual run, and report a result only after the
complete native stage and exact terminal known-close receipt.

**Storage qualification.** Preserve the demonstrated FlitzFS 100,000-member
compaction improvement and its still-high residual overhead above; next
measure live-record versus history/index/padding expenses, retained source
plus target peak, actual reopen costs, and separately controlled lookup cache
or grouped-overwrite candidates. No default until the matched old/new exact
bytes and fault boundaries pass; the mixed-write improvement trades extra
reads and cannot be called a general speed improvement.

Use [DiskSpd 2.3 release and documentation](https://github.com/microsoft/diskspd/releases)
and its [current parameters](https://github.com/microsoft/diskspd/wiki/Command-line-and-parameters).
Use the same verified-owned, pre-created ordinary test file on separately
admitted local volume semantics, never a physical drive, partition, raw
device, user directory or OS-wide cache flush. First capture system
configuration with the read-only information mode, then sequential and
random read-only tests; only after approval of the owned write budget use
separate copied/generated targets for writes. Pin block size, per-target
thread and queue depth, bounds, seed/content entropy, warm-up, measured
duration, cooling interval, write mix and exactly the same buffered or
unbuffered/write-through setting in both arms. Fixed file size bounds
resident allocation, not cumulative writes; limit cumulative traffic using
the agreed per-run budget and stop on resource/owner contradiction.
Use latency collection, interval IOPS and XML output for independent
analysis, not a screenshot. Repeated AB/BA equal configurations require
fresh capacity between runs, exact source and after-read bytes, and
separate measured reads, writes, synchronizations, errors, retries and
setup/cleanup. Record p50/p95/p99 and sample counts by operation; for
p99.9 report only with at least 100 observed operations in the relevant
tail (at least 100,000 of that operation type) and comparable repetition.
Otherwise label the percentile under-sampled rather than presenting a
precise rank. This is a conservative suite reporting threshold, not a
DiskSpd rule. The publisher's
[latency and sample-count methodology](https://github.com/microsoft/diskspd/wiki/Analyzing-test-results)
also emphasizes that a small number of observations cannot distinguish
extreme tails. Never infer physical-device throughput from a RAM-backed
model. Real FS/RAM local-volume and normal NTFS baselines require the
corresponding native, rights, device and zero-fee gates.

**Native Windows compatibility matrix.** Use the public
[Dokany NTFS conformance methodology](https://github.com/dokan-dev/dokany#testing)
as a reviewer-oriented reference: its repository describes a separate
MIT-licensed testing framework spanning twelve filesystem domains and
explicitly catalogs gaps. Do not copy test expressions or adopt/install
its LGPL driver, library, installer, test signing or Driver Verifier suite.
Create and track first-party cases in twelve independent Flitz domains:

1. Create/open dispositions, missing/existing paths, handles and access
   rights; never overwrite existing user files implicitly.
2. Exact reads/writes, EOF/partial ranges, alignment, zero-length and
   sparse holes.
3. Logical versus allocated size, truncate/extend, zero fill, allocation
   and pressure limits.
4. Directory enumeration, nested paths, long/Unicode/case names, collision
   and boundary refusals.
5. Rename/move/replace/delete and delete-pending semantics, same-volume
   atomic visibility and cross-volume refusal.
6. Sharing modes, byte-range locks and opportunistic-lock interactions
   across concurrent handles.
7. Memory mapping and buffered/unbuffered access, explicit flush and
   reopen semantics.
8. Owner/security descriptors, ACL inheritance, ordinary user access,
   safe privilege refusal and isolation of independent sessions.
9. File identities, attributes, timestamps, link relationships, stable
   metadata and same-object verification.
10. Alternate streams, reparse points, unsupported object classes and
    explicit refusal without traversal or data loss.
11. Concurrent progress, directory-change notifications, cancellation,
    timeout, stale commands and deterministic ownership retirement.
12. Local volume lifecycle, capacity, reset/reboot/crash recovery,
    consistency, fast known refusal and inaccessible/unknown states.

Use Windows' published
[file-naming](https://learn.microsoft.com/windows/desktop/FileIO/naming-a-file),
[file-stream](https://learn.microsoft.com/en-us/windows/win32/fileio/file-streams),
[file-system reparse-point](https://learn.microsoft.com/en-us/windows/win32/fileio/reparse-points)
and applicable Win32/NT specifications. Model each domain first, then test
the exact same owned case using an admitted local NTFS reference and actual
Flitz local volume; an API not implemented is a gap, not an exemption or
silent pass. FS and RAM remain local-drive products; a clean file container,
private memory workspace or CFAPI projected folder is not a full native
volume substitute. No kernel installation, reformatting, destructive test
or privileged policy change is planned.

**Compression and accelerator methodology.** The publisher's
[LZBench 2.4 reference methodology](https://github.com/inikep/lzbench/blob/master/doc/lzbench24_sorted.md)
documents controlled one-thread and thread-pool in-memory measurements.
Keep those historical profiles separate from the current
[LZBench 2.5 release](https://github.com/inikep/lzbench/releases/tag/v2.5)
and exact individually qualified codec versions. For current comparison freeze
the same input bytes, chunk geometry and thread count; independent small-file
frames and deterministic joined data are distinct tests. Preconfigure the
same block size and bounded repeated workload on 1, 2, 4 and 8 CPU threads
as host capacity allows; use a fixed approved subset of codecs, not all
bundled experimental/obsolete implementations. Preserve each reference's
actual payload size and internal correctness receipt, then independently
restore exported complete frames and charge all headers/directory/metadata
for comparable archive claims. The existing rights exclusion for full
Silesia remains. Existing exact AITDCC A–P in-memory reference results are
payload-only, not an independent exported archive decoder or official
challenge score.

For actual physical AMD GPU comparisons, compare exactly the same candidate
bits and inputs to independent scalar recovery, retain CPU fallback and
the host memory/budget gate, record current hardware/runtime identity,
compile/link qualification, host setup/copy-in/kernel/copy-out/recovery and
full elapsed throughput individually. On Windows, HIP per-process free
memory is not authoritative global free VRAM; combine exact adapter budget
and other-process utilization evidence. Disclose GPU initialization and
transfer overhead rather than quoting only a kernel event. Old GPUs may
use a separately proven compatibility path only if they restore exactly
with identical agreed wire and complete cost; unsupported devices must
refuse or use a safe CPU path. No physical AMD result, absolute winner or
default promotion follows from current CPU-only or shader-model tests.

**FlitzRAM and adapted modern application traces.** The separate private
occupied-page direct-read candidate has genuinely passed strict and
sanitizer tests on both a frozen 128-operation schedule (86 reads, 42 writes;
77 occupied direct reads and 9 holes) and a 1,024-operation schedule
(717 reads, 307 writes; 706 occupied directs and 11 holes). Batch-scratch
calls fell from 122 to 45 and 1,015 to 309, respectively. Their source-described
scratch traffic fell from 5,361,664 to 315,392 bytes and from 49,160,192 to
2,891,776 bytes, while parent pressure-charge semantics and final logical
and named-byte prices remained exact. This is a source-visible staging
cost and a private strict/sanitizer correctness result, not RAM RSS,
physical memory pressure, device timing or default acceptance. The maintained
source-sharing integration remains opt-in and separately qualified.

Extend the already specified MLPerf Storage 3.0 checkpoint adaptation to
two RAM-specific tests while keeping the official methodology distinct.
The [versioned v3 checkpoint profile](https://github.com/mlcommons/storage/blob/v3.0/checkpointing/README.md)
uses larger-scale multi-process durable data, ten write and ten read epochs
and independent cache control. A bounded RAM logical adaptation uses eight
logical writers, sixteen shards and 128 KiB per logical rank (1 MiB per
epoch), ten retained generations (10 MiB and 160 64-KiB logical slots),
ten independent recovery passes and explicit pressure/cancellation tests.
RAM retention is intentionally volatile; never call this persistent
checkpoint compliance. For FS/ZIP use equivalent owned file shards and
successful complete recovery, with separate physical flush evidence only
where available.

The [versioned v3 KV-cache shapes](https://github.com/mlcommons/storage/blob/v3.0/kv_cache_benchmark/README.md)
motivate a separately named private one-layer byte trace, not an LLM score:
eight heads, 128 values per head, two K/V tensors and two bytes per value
(4,096 bytes per token slice); sixteen fixed independent contexts, repeated
prefixes, append/read and explicit eviction, bounded 12 MiB resident
admission, with both own BF16-like and high-entropy sensitivity inputs.
No real model, external traces, inference speed, GPU execution or official
MLPerf score is inferred. Preserve modeled versus physical memory accounting.
Official MLPerf compliance has its own full input sizes, measured epoch and
batch counts, cache criteria and complete official rules; the local
adaptations cannot be submitted as compliant benchmark results.

**Native clean entrypoints and evidence sequencing.** The shared reviewed
source relation is not a complete commercial payload. ZIP has a bounded
original read-only GUI source graph and native maintained T1 CPU evidence;
the clean GUI itself still needs actual compile/link/loader, ordinary
accessibility, feature integration and local recovery. FS historically linked
its original user-mode/asInvoker clean-file CLI, but no candidate runtime
was performed; the current fixed original source supports a new exact native
compile/link and static import-symbol gate before ordinary-token owned
create/inspect/restore. The official
[GitHub-hosted Windows runner configuration](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)
has administrative privileges and disabled UAC. It can supply genuine
compiler/linker and metadata evidence, not the existing ordinary-token
positive acceptance; do not alter users, privileges, UAC, driver or trust
settings to pass it. RAM's native owned workspace entrypoint similarly
needs a fresh ordinary-token device/loader and bounded actual pressure
qualification. A real Windows local-volume solution remains mandatory in
FS/RAM, with its own recovery and no-fee Store acceptance.

The next delivery is the smallest safely admitted real functionality, not a
release claim. Future progress must state whether an item is source-only,
neutral/model, compiled, linked, actual CPU, actual physical device or
full native volume/Store-qualified, retaining completed/rejected/unknown
results. All current remaining actual and legal gates stay explicit.

## 8. Late verified evidence and narrower current benchmark build (2026-12-30)

**Packed read cache, same input and original order.** The opt-in FS query-local
cache experiment reopens the same compact target and head in each arm, verifies
all 100,000 original 17-byte files and records zero target writes and fences.
The old and new 1,024-request batch ceilings and original request order are
matched; the separately measured sorted order is not a matched baseline.

| Model readback lane | Full target bytes read | Full target read calls | Selected target bytes read | Selected target read calls |
| --- | ---: | ---: | ---: | ---: |
| Existing 128-request batch | 2,806,493,850 | 1,095,970 | Not the promotion comparator | Not the promotion comparator |
| Existing 1,024-request batch | 2,742,684,734 | 1,072,662 | 1,363,648,512 | 532,911 |
| Explicit cached 1,024-request batch | 1,893,618,686 | 735,395 | 514,582,464 | 195,644 |

The matched 1,024-request full readback reduces modeled backing read bytes by
30.96% and calls by 31.44%; the selected lane reduces bytes by 62.26% and
calls by 63.29%. The inventory part remains 1,378,753,452 bytes/539,612 calls
in both arms. Common independent target attach is 70,883,867 bytes/47,093
calls and head attach is 8,192 bytes/two calls, recorded separately from
readback. The selected cache performs 200,200 exact revision checks; the old
arms perform none. Fresh optimized and ASan/UBSan directed native-filesystem
model tests also verified the separate opt-in control and existing baseline.
This is a read-only model experiment, not physical NTFS behavior, a driver,
device timing, a new product default, or an official benchmark score. Preserve
bounded scratch, revision ownership, and known-close behavior. Qualify actual
cached and uncached physical lanes before a throughput or promotion claim.

**Use a finite current codec build.** The official
[LZBench 2.5 release](https://github.com/inikep/lzbench/releases/tag/v2.5)
dated 2026-12-29 (commit prefix `2772f66`) documents selective builds,
including `BUILD_ONLY="ZSTD LZ4"`, and current bundled Zstd 1.6.0,
LZ4 1.11.0, AOCL-Compression 6.0.0, OpenZL 0.3.0 and ACEAPEX 2.6.6.
Build and admit only a small explicitly rights/security-reviewed set; AOCL is
a CPU reference, not HIP or a GPU result. Upstream benchmark build flags
such as `-U_FORTIFY_SOURCE` must not be copied into maintained product
hardening. Keep LZBench 2.4's published methodology distinct from the version
2.5 implementation/results and independently pin current codec releases.
Avoid obsolete or vulnerable bundled optional codecs and generic all-codec
builds. Preserve the existing Silesia exclusion from new qualification;
historical selected-member observations remain explicitly historical.

**CPU bottleneck, not a shipping performance result.** A separate original
reference research exercise on twelve real input cases completed strict and
ASan/UBSan correctness with five repetitions per case (60 timed encodes and
60 timed decodes). For this eight-CPU reference lane the aggregate rates computed from the sum
of per-case median wall times were 0.129072847 MiB/s encode and
0.960526047 MiB/s decode. The separately measured thread-CPU-time rates
were 0.1294099 and 0.9615810 MiB/s, respectively. This is a slow private
research reference, not maintained archive throughput, a GPU measurement,
or competitive performance. Profile exact encode/decode phase costs, compare
with versioned complete-frame baselines on the same held-out bytes, and reject
any candidate that cannot satisfy bounded work, complete recovery and
resource gates. Do not select or claim a speed win from these rates.

A distinct read-only Windows host owner/ACL qualification completed its
bounded checks; this supplies only parent/path authority evidence. No
candidate write, GPU execution, native volume, driver, product runtime or
Store acceptance is inferred. Continue source-only native metadata checks
and separately admitted actual work; preserve all existing notices and
rights rather than deriving any new licensing or distribution conclusion
from benchmark evidence.

The earlier V1 wording about the decoder means no independent external or
third-party implementation was used. The internal primary decoder and a
separate internal independent oracle decode were cross-checked against the
exact independently frozen raw SHA-256 authority. This is stronger than a
single self-decode, but it does not qualify independent external format
compatibility or the maintained shipping implementation.

## Byte-exact compression research: four publisher formats (36 MiB, 2026-12-30)

**Scope:** research measurement of a specific private ordinary V1 scalar implementation, not a released Flitz product, default setting, GPU result, official LZBench score, or general compressor ranking. Data and reference executables are not distributed. Results are complete encoded-byte counts, not timings.

### Fixed input and method

Nine disjoint 1 MiB windows per publisher format: one isolated window and eight separately encoded 1 MiB segments (not a contiguous 8 MiB stream). All 36 windows were fixed by content-blind SHA-256 rank of the dataset label and aligned offset before compression, excluding overlap with the earlier 25 fixed samples per source. Rankings used no content, compressed sizes or results. Total 37,748,736 logical bytes. No result-based retuning; earlier whole-source reference runs are acknowledged, so disjointness from the fixed samples is not a claim of wholly unseen data.

| Publisher input | Retained authority SHA-256 | Rights/attribution scope |
|---|---|---|
| [DBLP 2026-05-01 XML; decoded 250 MB prefix](https://doi.org/10.4230/dblp.xml.2026-05-01) | 680fd57bfbc0f8156dbc8f41d57009b2a30f032e18a849019b9e152028150427 | CC0 |
| [T2T-CHM13 v2.0 FASTA (GCA_009914755.4); decoded 250 MB prefix](https://github.com/marbl/CHM13) | 96b93b48f0d1c0393407c01138b0310b8ead168812760d4320960603a717dfa2 | CC0 |
| [Geofabrik Portugal 2026-12-01 .osm.pbf; opaque 250 MB prefix](https://download.geofabrik.de/europe/portugal.html) | e1e9a8ad13669c13ab0d8af5094b38007fbbae0331ce2aa8044d1027e8733bd6 | OpenStreetMap contributors; ODbL 1.0; [attribution](https://www.openstreetmap.org/copyright) |
| [NYC TLC Yellow Taxi October 2026 Parquet; 75,037,842-byte file](https://www.nyc.gov/site/tlc/about/tlc-trip-record-data.page) | c6f2b92a084aaea876f54fe191c0b0059fac657ffa9fc7435289ae96e1318368 | NYC public-use data; [terms/FAQ](https://www.nyc.gov/opendata/get-started/FAQs) |

Selected offsets in MiB from those exact sampling authorities (first isolated, then eight distinct segmented, sorted by offset):

- DBLP XML: 111; 15, 53, 63, 92, 137, 190, 206, 236.
- T2T FASTA: 52; 112, 119, 142, 168, 187, 190, 219, 237.
- OSM PBF: 185; 15, 27, 49, 63, 129, 139, 146, 222.
- NYC Parquet: 2; 1, 7, 16, 35, 53, 56, 67, 69.

Standalone references were version-checked and exactly recovered an invented known-answer input: Zstandard 1.6.0 levels 3/9/19, one thread and checksum enabled (--single-thread --check --stream-size=individual frame extent -c -); Brotli 1.2.1 qualities 3/6/11 (-q quality -c). Every full decoded frame was byte-identical to the input; three independent full-frame cold decodes each checked the requested 4 KiB slice. Whole 1 MiB offsets: 0, 522240, 1044480; file-local 64 KiB: 0, 30720, 61440. Each restored file was reassembled and SHA-256 checked. Conservative full-frame cold operation, not measured physical storage read latency.

**Complete paid bytes** = actual complete encoded frames + the same canonical per-cohort ASCII manifest including SHA-256 and geometry + eight bytes per frame for the length prefix. Research envelope overhead, not a production archive format claim. Identical common fees across all arms of each mode/cohort.

### Matched file-local 64 KiB frames (complete paid bytes, lower is smaller)

| Input | Logical | Common fee | Zstd 3 | Zstd 9 | Zstd 19 | Brotli 3 | Brotli 6 | Brotli 11 | V1 scalar |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| DBLP XML 1 MiB | 1,048,576 | 2,213 | 259,539 | 231,473 | 222,637 | 253,036 | 227,738 | 195,165 | 211,501 |
| DBLP XML 8 × 1 MiB | 8,388,608 | 16,249 | 1,956,538 | 1,769,185 | 1,713,433 | 1,912,800 | 1,742,082 | 1,477,515 | 1,612,713 |
| T2T FASTA 1 MiB | 1,048,576 | 2,210 | 360,627 | 336,335 | 316,040 | 354,589 | 334,782 | 300,924 | 319,847 |
| T2T FASTA 8 × 1 MiB | 8,388,608 | 16,244 | 2,588,663 | 2,413,017 | 2,249,036 | 2,556,849 | 2,396,674 | 2,149,396 | 2,297,056 |
| OSM PBF 1 MiB | 1,048,576 | 2,211 | 1,051,011 | 1,051,011 | 1,050,373 | 1,050,469 | 1,050,851 | 1,050,851 | 1,049,495 |
| OSM PBF 8 × 1 MiB | 8,388,608 | 16,240 | 8,406,640 | 8,406,640 | 8,406,640 | 8,404,342 | 8,405,360 | 8,405,050 | 8,406,362 |
| NYC Parquet 1 MiB | 1,048,576 | 2,208 | 1,051,008 | 1,051,008 | 1,031,944 | 1,049,598 | 1,049,726 | 1,047,609 | 1,048,468 |
| NYC Parquet 8 × 1 MiB | 8,388,608 | 16,233 | 8,365,555 | 8,365,125 | 8,180,869 | 8,347,903 | 8,309,234 | 8,177,898 | 8,385,676 |
| **Fixed 36 MiB total** | 37,748,736 | 73,808 | 24,039,581 | 23,623,794 | 23,170,972 | 23,929,586 | 23,516,447 | 22,804,408 | 23,331,118 |

V1 is 23,331,118 paid bytes (38.194% smaller than the raw 36 MiB input). It is smaller than four of these six matched aggregate reference settings, but **larger than Zstd 19 by 160,146 bytes and Brotli 11 by 526,710 bytes**. This aggregate is only this equal-size four-format cohort; adverse cases are retained. The DBLP and T2T inputs are compressible, while the PBF and Parquet opaque container inputs are much less compressible. No extrapolation to other data.

### Separate whole-segment reference only (complete paid bytes)

Each segment is independently encoded in a single 1 MiB complete frame. Ordinary V1 here is a 64 KiB frame route; **no same-mode V1 comparison or rank is asserted in this table**.

| Input | Logical | Common fee | Zstd 3 | Zstd 9 | Zstd 19 | Brotli 3 | Brotli 6 | Brotli 11 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| DBLP XML 1 MiB | 1,048,576 | 478 | 208,142 | 175,751 | 156,290 | 212,749 | 175,625 | 145,132 |
| DBLP XML 8 × 1 MiB | 8,388,608 | 2,355 | 1,588,813 | 1,383,731 | 1,265,827 | 1,604,163 | 1,380,326 | 1,166,276 |
| T2T FASTA 1 MiB | 1,048,576 | 475 | 349,014 | 326,374 | 295,893 | 353,582 | 330,116 | 288,952 |
| T2T FASTA 8 × 1 MiB | 8,388,608 | 2,350 | 2,479,394 | 2,327,073 | 2,098,731 | 2,538,180 | 2,346,123 | 2,036,955 |
| OSM PBF 1 MiB | 1,048,576 | 476 | 1,049,092 | 1,049,092 | 1,048,512 | 1,048,778 | 1,049,057 | 1,049,057 |
| OSM PBF 8 × 1 MiB | 8,388,608 | 2,346 | 8,391,274 | 8,391,274 | 8,391,131 | 8,390,503 | 8,390,994 | 8,390,994 |
| NYC Parquet 1 MiB | 1,048,576 | 473 | 1,049,089 | 1,049,089 | 1,027,881 | 1,048,777 | 1,049,054 | 1,025,284 |
| NYC Parquet 8 × 1 MiB | 8,388,608 | 2,339 | 8,358,416 | 8,359,642 | 8,145,888 | 8,362,362 | 8,306,537 | 8,098,230 |

### Verification and limits

- All 96 standalone reference batches reached their exact natural successful terminal: 3,672 encodes, 3,672 full exact restorations, 11,016 independent cold restorations, 432 full file SHA-256 reassemblies, 18,360 direct children and 36,720 attempt/terminal ledger records. Independent receipt review covered all batches.
- V1 strict: 576 complete frame/full restores, 1,728 cold restores and 36 file SHA-256 reassemblies. A separate ASan/UBSan run reproduced the fixed 108 selected frame strata and 324 cold restores exactly; not full-corpus sanitizer or leak-sanitizer coverage.
- Independent LZBench v2.5 Zstd-only memcpy/zstd,3,9,19 covered the same 36 segments at 1 MiB and 64 KiB chunk geometries (72 file/mode arms, 288 payload rows). Its payload measurements and internal timings are deliberately not included in the complete-byte tables and are not an official score.
- No byte-exact comparison against lossy audio/video/model transformations, no semantic Parquet canonicalization, no GPU acceleration proof, no time rank, no product release, no data, model, reference source, binaries, or frame export.

#### Exact research snapshot provenance

- Fixed scalar V1 source body research/common_cpu_block/block_codec_v1.cpp, historical comparison snapshot SHA-256 c8a5ae8e77ea326d8fbf3b2270e1ca9cc3a4f4473634a8f5633ed457424e088f. Current-main and retail equivalence require a separate rebind. Associated with that research lane, not the current product route.
- Immutable 36-window geometry and source authority receipt SHA-256 2b1fd80f11a52ac47a81c96cae4b306eef8efad81cc802a683cef08e1f23095a.
- Exact frozen 96-batch method SHA-256 4c7f7a4eca22831b7a31799a96e6b8bfbfdcccae9e1dfe6a4d7ac1e5367841f5; ordered 96 actual receipt SHA-256 list commitment (compact ASCII JSON list, ascending batch ordinal) cf70935f133a4b34b9dfae64b2dde66e95b04570b83ecafe90ac093f33e312d2.
- V1 strict actual receipt SHA-256 57e9baf675ca2b7f00b6d7473f8e799eb4e362d734a49fa4fbccc30645717a62; fixed SAN receipt SHA-256 fcb33f43ed1e4d7ac5a07215266859269b4d7ca6a28fc6909a56dd355ab374a1. These are provenance identifiers for private retained evidence, not links promising public receipt or corpus distribution.

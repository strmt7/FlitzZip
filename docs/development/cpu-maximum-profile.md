# Native CPU maximum creation profile

## Product contract

The explicit `--force-cpu --cpu-maximum` mode extends only native FLZIP
creation. Numeric effort remains 1–9; the CLI defaults the base effort
to nine for this mode. Ordinary non-uniform blocks of at least 4 KiB
evaluate each existing nested effort and then two independent
Zstandard frames at levels 19 and 22. Raw wins unless a complete frame
is strictly smaller, and earlier frames win ties. Existing proven
fill, exact short-pattern, sparse-pattern and short Deflate paths
remain unchanged. Their lower-bound admission means an ordinary frame
cannot improve a selected motif. Exact recent repeat and optional
file deduplication remain applicable.

This is **not** an additional automatic effort, a new codec wire
representation, a GUI preference, a GPU policy, or a standard
memory-benchmark cohort. Version six CPU Zstandard remains the
representation for an ordinary winning frame. Every block is
independently decodable with the existing reader. Forced CPU is
required, without required-HIP or Neutron star, and the compatibility
create API rejects the mode before routing. The implementation is
not a promise of universal superiority over a tuned peer.

The mode knowingly spends more creation time for the best of its
explicitly admitted candidates. Standard effort still uses the
previous nested search and admission. No high-level parsing is
performed on the cheap motif paths or small Deflate tails.

## Resource and cancellation design

- One context and trial buffer per existing worker; high frames are
  sequential, not concurrent.
- One-shot trial checkpoints participate in the existing serialized
  archive progress/cancellation owner. The first checkpoint failure
  propagates without publishing an archive. A single upstream
  compression call is not interruptible.
- CPU policy conversion is shared by normal and retained-snapshot
  routes. The checkpoint is borrowed only for synchronous work
  while its owner remains live; asynchronous archive workers own
  their copied backend options.
- Standard host estimates use the existing pinned
  `ZSTD_estimateCCtxSize` API. At level 22 the unbounded
  estimate would reserve about 740 MB of worker overhead even for
  an 8 MiB block. The first actual archive attempt refused on the
  unchanged 80% host target, demonstrating that this estimate
  was unnecessarily restrictive.
- The high-only allowance now uses the pinned header's exact
  `ZSTD_getCParams` and `ZSTD_estimateCCtxSize_usingCParams`
  types and exports, loaded from the same hash- and version-pinned
  DLL. The upstream 1.5.7 implementation selects parameter rows
  by 16, 128 and 256 KiB source tiers and adjusts dictionary-free
  window/hash/chain logs from the source's rounded-up binary
  logarithm. Therefore positive powers of two plus the actual
  final ceiling represent all source-parameter combinations
  within the native block limit. The upstream estimator also
  bounds both row-match finder modes.
- Take the maximum of the unchanged base bound and each high
  estimate over those extents. The one-shot workspace resize
  releases the former allocation before allocating its replacement.
  Trial overhead and miniz short-tail coexistence remain accounted
  for by the existing worker estimator. The native 8 MiB ceiling
  estimates 135,884,742 bytes of worker overhead for this profile.
  Streaming research contexts are larger and are not covered by
  this one-shot estimate.

Reference: [Zstandard v1.5.7 API](https://github.com/meta/zstd/blob/v1.5.7/lib/zstd.h)
and [parameter/workspace implementation](https://github.com/meta/zstd/blob/v1.5.7/lib/compress/zstd_compress.c).
Recheck source-size tier behavior, context ownership and retained
workspace observations whenever the pinned runtime changes. The
admission target and window geometry are unchanged; this remains
a conservative allocation estimate, not a physical RAM reservation.

## Verification

Native Windows CPU package
[validation](https://github.com/strmt7/FlitzZip/actions/runs/47561303851),
[lint](https://github.com/strmt7/FlitzZip/actions/runs/47561303884)
and [component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47561303876)
pass at exact source checkpoint `86e6a9cc`.

The CPU cloud build uses the Win64 cross toolchain and Wine with the
bundled runtime, with no GPU qualification. The previous product
binary SHA-256 was
`40fee0c17d69897c0f1dcf4d3a6c65b6d5d2d5d42c596c7ebc42905c1652fb72`.
The candidate executable SHA-256 is
`8b8932903dcd98076c032c40aab93b568ce282c9cd3240f681584b6bb22fb845`
and the adjacent pinned libzstd SHA-256 is
`e0daae6fe29bd52779c4c9195f3e1f6b31bd4c9afb4029b34698f71109f1087e`.

The direct native contract tests compare independent fresh Zstandard
frames against the reusable borrowed, owned-batch and retained-snapshot
encoders at base efforts one and nine. They cover exact decoded payloads,
source CRCs, raw/fill/motif retention, cancellation at a trial checkpoint,
real cancelled archive publication preserving the previous destination,
format routing, help and benchmark exclusion. Workspace tests exercise
actual retained high contexts across source-tier and logarithm boundaries
from 4 KiB through the 16 MiB native ceiling, including a return to a small record after a
large one. Existing all-nine-effort independent oracles remain unchanged. The 15
focused direct/worker/routing/help cases pass, including the final
16 MiB context-bound rerun.

## Actual archive comparison

The complete archive comparison is deliberately separate from the
non-installed structured FZC1 experiments. It uses a fixed 8 MiB block
geometry and one CPU worker, with verified creation and exact restores
through the previous product executable.

All 49 maximum archives passed private write verification, explicit
verification and an exact SHA-256 restore through the previous product.
All 75 old/new standard-policy archive pairs retained identical complete
SHA-256 digests at the same source path and metadata; the first maximum
archive also matched the explicit base-nine result when the flag used
its implicit default. Five incompatible command-line combinations
refused without altering an existing destination.

| Input cohort | Smaller / total | Median size saving | Largest size saving | Total bytes saved |
| --- | ---: | ---: | ---: | ---: |
| Prior numeric, table, text and opaque controls | 20 / 24 | 9.5% | 22.8% | 4,238,773 |
| Independent prose, source, workbook and database inputs | 21 / 21 | 7.9% | 39.2% | 638,393 |
| Original irregular JSON | 4 / 4 | 21.6% | 28.5% | 125,248 |
| All 49 inputs | 45 / 49 | 9.3% | 39.2% | 5,002,414 |

The aggregate size reduction against native level nine is 10.1%.
The remaining four cases tie; none grow. Descriptive single-run
verified-creation wall ratios (maximum versus ordinary nine) have a
median of 3.79 and a maximum of 30.09, with internal ratios 6.52 and
48.91. These are differing work budgets, not matched throughput
measurements. The opaque control gains zero bytes despite high effort.

| Exact source | Native standard nine | Native maximum | Non-installed structured maximum-adaptive |
| --- | ---: | ---: | ---: |
| Kennedy XLS | 106,688 | 64,914 | 64,861 |
| Household text, last excerpt | 2,794,681 | 2,157,706 | 1,518,842 |
| Household f64, first excerpt | 2,660,955 | 2,096,819 | 1,231,389 |
| Air-quality CSV, first excerpt | 699,894 | 608,259 | 317,629 |
| Battery JSON | 44,587 | 31,862 | 16,692 |
| San Francisco JSON | 44,392 | 31,861 | 15,844 |
| Opaque control | 16,777,341 | 16,777,341 | 16,777,276 |

A separate alternating standard-level-five control ran 70 actual
archives over seven input types (five old/new rotations each), with
identical complete bytes and exact restored hashes. All 42 per-case
creation/verification/restore wall and internal timing ranges overlap;
median changes across cases are +0.2%, +7.3%, -0.1% wall and +9.8%,
+1.5%, -9.6% internally. An additional 28 actual archives over two
adverse-median cases reverse the internal creation medians and all
12 ranges overlap. Further repeated timing refused on volatile host
RAM admission; no bypass or selective removal of losing observations
was used. These are no confirmed default timing regressions on this
cloud sample, not proof of native-host equivalence. Repeat remaining
opaque/workbook and other adverse medians on the real PC.
The subsequent configured-runtime checkpoint includes a clean
cloud repeat after removing accumulated task-owned Wine children:
98 actual standard archives plus 72 adverse-median retests, with
all complete hashes exact and every timing range overlapping.
[Clean follow-up](maximum-ratio-research.md#configured-one-shot-frame-ownership)

The genuine newer native ordinary mode closes much of the strong-Zstd
size gap on general files. On 21 general holdouts, its complete archive
is 94–219 bytes larger than the best measured standalone Zstd 19/22
file in 20 cases and 101 bytes smaller on the SQLite amalgamation
excerpt. All 21 remain larger than the actual single-threaded non-solid
7z ultra archives (0.7–36.4%, median 3.4%). No general size or equal-cost
speed superiority follows.

The exact structured FZC1 maximum-adaptive prototype is still over 5%
smaller than the new native maximum on 22 of the same inputs (median
36.9% among those 22). This includes 9.1–50.3% savings on the four
original JSON files and 23–48% on many numeric/table sources. It is
the stronger product opportunity, not an already installed codec.

Input identities and provenance are in the
[numeric](../benchmarks/corpora/cpu-research-dec05.json),
[literal](../benchmarks/corpora/literal-research-dec05.json),
[general text](../benchmarks/corpora/text-research-dec05.json),
[binary](../benchmarks/corpora/binary-context-dec05.json), and
[JSON](../benchmarks/corpora/json-research-dec05.json) manifests.
Actual prior peers and scratch archives are detailed in
[general holdouts](text-candidate-research.md) and
[maximum-ratio research](maximum-ratio-research.md). The full
command, output, size and digest receipts are retained outside source.

Repeat the actual CLI comparison using the same immutable source
path for each standard archive and an isolated output directory:

```powershell
& $Previous compress --force-cpu --workers 1 --block-size-kib 8192 --compression-level 9 --verify-after-write --output old.flzip -- $Source
& $Candidate compress --force-cpu --workers 1 --block-size-kib 8192 --compression-level 9 --verify-after-write --output standard.flzip -- $Source
Get-FileHash old.flzip, standard.flzip -Algorithm SHA256
& $Candidate compress --force-cpu --workers 1 --block-size-kib 8192 --cpu-maximum --verify-after-write --output maximum.flzip -- $Source
& $Previous verify --force-cpu --workers 1 -- maximum.flzip
& $Previous extract --force-cpu --workers 1 --output restored -- maximum.flzip
Get-FileHash $Source, (Join-Path restored (Split-Path $Source -Leaf)) -Algorithm SHA256
```

These commands do not establish physical-storage or native CPU scaling
performance. Repeat the timing and retain immutable source metadata
on the real host before any release throughput claim.

## Release and next implementation steps

1. Collect native MSVC package and exact standard/high CPU correctness
   results. Repeat actual native-Windows timing, peak working set,
   aggregate worker scaling and physical-storage boundaries on the
   maintainer's PC. Retain slower and larger peer lanes.
2. Keep the high profile isolated from numeric standard performance
   cohorts. Do not lower default speed or claim equal-cost superiority.
3. Continue the separately gated
   [structured-profile promotion](structured-profile-promotion.md).
   This no-wire-change ordinary mode fills a real general-data
   ratio gap but does not deliver the structured transforms'
   measured size wins. The latter need a reusable implementation,
   exact bounded decode, native version dispatch and independent
   readback before product adoption.
4. Defer GPU implementation and hardware qualification to the
   maintainer. No release is implied by a source checkpoint.

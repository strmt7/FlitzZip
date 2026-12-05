# Unified structured CPU research portfolio

The existing development-only numeric, decimal, palette and literal
policies require the caller to know which family might work on an input.
The explicit `portfolio` policy removes that choice for the researcher.
It evaluates the previously measured candidates against one ordinary
frame and retains the smaller exact record for each block. It does not
depend on a filename, extension, externally supplied schema, GPU,
training set or previous block. It is deliberately distinct from an
installed application default or a new stable product format.

## Recent research and architecture decision

[OpenZL's September 29, 2026 LZ engineering article](https://openzl.org/blog/2026-09-29-lz-in-openzl/)
describes how its v0.3.0 graph-based codec changes the LZ representation
and trades entropy coding against reconstruction speed. Its author
measurements report more than twice Zstd decompression throughput at
comparable ratios for some configurations, while its higher-level
ordinary compression ratios are generally below Zstd's. These are upstream
measurements on the stated AMD Turin machine, not measurements of this
application. Our earlier actual comparison independently ran the
pinned OpenZL v0.3.0 serial, numeric and literal profiles. The new
generic `lz` profile deserves a separate, verified actual-file comparison
alongside the stronger typed competitors; a new codec is not an
automatic runtime dependency or product change.

Tang et al., [LogLite, PVLDB 18(11), 2025](https://doi.org/10.14778/3749646.3749652)
([full author preprint](https://arxiv.org/html/2507.10337v1)), report
that repeated text and JSON log structures can be exploited without
prior schema knowledge. Their length windows, XOR-preserve and
run coding differ from our exact independent row/column and numeric
transform approach. The public abstract, author full text, reproduction
repository and OpenZL engineering article were read through the
repository's local Crawl4AI tool on December 5, 2026. The linked
YSCOPE dataset page returned an HTTP 404/anti-bot response; it was not
bypassed. These sources motivate broader structure discovery, not
copying either implementation or claiming equivalent performance.

For the present candidate, keep the earlier actual row/column and
numeric dispatch independent and retain both winners. An exact
per-block union provides an evidence-backed size ceiling for a future
faster admission gate. A future gate may avoid an entire family only
after demonstrating its tradeoff on independently chosen heterogeneous
and ordinary inputs. It must not silently replace this reference
portfolio with a filename shortcut.

## Exact policy contract

1. Encode one ordinary checksummed Zstd frame; keep raw bytes if that
   frame is not smaller.
2. For each admitted block, evaluate the existing hybrid numeric/decimal
   selector and the frequent-word palette selector against the same
   ordinary frame. Reuse one set of aligned sample views and ordinary
   sample sizes, lazily measured only when a selector needs them. When
   the sole sample is the whole short block, reuse its existing ordinary
   stored size rather than recompressing it.
3. Evaluate the mixed literal-column candidate against the original
   ordinary payload budget, retaining the exact earlier column,
   decimal spelling and exception contracts.
4. Compare actual complete record sizes and select the smaller result.
   Equal sizes retain the numeric/palette result deterministically.
   The prior three-percent full-payload savings gate and ten-percent
   numeric sample gate remain unchanged. No new record kind, decoder
   requirement, stateful reference or archive header is introduced.

The new no-write diagnostic schema `flitzzip.numeric-cpu-probe.v6`
reports actual sample calls, at most 141 sample frames and three
completed full transform trials per block. Literal substream encoding
has the existing separately bounded layout geometry; it is not one
Zstd frame per full trial. Earlier explicit `v1`–`v5` schemas and
archive kinds remain available. The v5 measurement parser retains its
original 144-sample compatibility ceiling, although the new shared
sample implementation has a lower bound.

Build the existing non-installed target with
`FLITZZIP_BUILD_CPU_RESEARCH=ON` and use a new local output path:

```powershell
$Probe = 'out/research-cpu/Release/flitzzip_numeric_research.exe'
& $Probe --write-scratch input.bin 128 8192 1 portfolio experiment.fzc1
& $Probe --verify-scratch experiment.fzc1 128
& $Probe --restore-scratch experiment.fzc1 128 recovered.bin
```

The [standard-library measurement driver](palette-candidate-research.md#reproduce-the-native-research-matrix)
accepts `--policy plain --policy hybrid-palette --policy text-mixed
--policy portfolio` at either level 1 or 5 (or the documented 1–9
range). When all three candidate lanes are measured, it independently
checks the exact per-record minimum, not merely the smallest whole-file
lane. Add a new `--materialize-root` receipt destination to verify actual
files, as described in the [FZC1 research guide](scratch-archive-research.md).
The ordinary shipping CLI, default setting, install artifacts and
FLZIP reader/writer are unchanged.

## Actual complete archives and heterogeneous regression controls

The Win64 LLVM Release cross-build using the same app-local Zstd 1.5.7
runtime under Wine has SHA-256
`09e4af9c282f8fd8deafc7a29833fc60ecb2b3926c162e885acabcfcebe01489`.
Its native self-test passes two exact sample reuse checks and three
portfolio record checks in addition to the earlier transform and
reader tests. The new driver relationship test deliberately distinguishes
the per-block minimum from the minimum of whole-file lane totals.

The 24 pinned real and control sources at levels 1 and 5 across eight
policies produce **384 actual FZC1 files**. Each is written with staged
bytewise source comparison, separately verified, separately restored,
and compared against the original by the independent tracked Python
reader. All 336 prior-policy files reproduce their earlier complete
SHA-256. Each of the 48 portfolio files satisfies the exact per-block
minimum including metadata and matches one of the earlier complete
archive digests on these homogeneous files. Empty, one-byte, Unicode,
64 KiB and 8 MiB boundaries also pass. The encoder stores no new kinds.

A deliberately heterogeneous control concatenates the first 8 MiB of
the pinned GLOBE middle I16 array, the first original household table,
and the opaque seeded control. Three independent block orders are
specified in [the exact generated manifest](../benchmarks/corpora/portfolio-mixed-dec05.json).
Each source and component has its own SHA-256. These are generated
integration controls using real structured excerpts, not independent
external datasets or representative natural containers.

At each of 1 MiB and 8 MiB geometry and levels 1/5, all four actual
plain, hybrid-palette, text-mixed and portfolio files pass native and
independent exact byte readback. This produces 48 actual files.
For every portfolio record, an independent parser compares its
full serialized descriptor plus payload SHA-256 against the smaller
record in the two independently produced explicit-family files.
The 8 MiB level-one control selects kinds 10, 9 and 0 in source order,
and selects the same representations in the reversed and rotated
orders. Every order has the same complete file byte count.

| Block size / level | Plain | Hybrid-palette | Text-mixed | Portfolio |
| --- | ---: | ---: | ---: | ---: |
| 8 MiB / 1 | 10,154,274 | 9,946,226 | 9,330,004 | 9,121,956 |
| 8 MiB / 5 | 10,177,363 | 10,006,311 | 9,290,030 | 9,118,978 |
| 1 MiB / 1 | 10,149,360 | 9,942,454 | 9,442,234 | 9,235,328 |
| 1 MiB / 5 | 10,182,286 | 10,001,864 | 9,350,296 | 9,169,874 |

The complete size improvement over the strongest single family on
this control is 1.8–2.2%, because one third of the original input is
intentionally incompressible and accounts for most stored bytes.
The portfolio retains the original raw representation and both
structured winners without external type hints. It is an exact
reference policy, not proof that arbitrary mixed formats or ordinary
Zstd controls will gain.

## Verified create and recovery cost

The existing family sizes stay exact while sample work decreases. The
separate 336-observation diagnostic matrix includes 48 case/level pairs
for each earlier numeric policy, measured before and after sample
sharing, plus the new portfolio lane. The combined policy actually
calls 4,410 sample frames instead of 4,512, removing 102 duplicate
calls across 26 of 48 settings (up to nine per file). The palette-only
policy removes six short-block baseline calls (3,732 to 3,726). The
hybrid-only policy remains at 780 calls. All earlier block descriptors
match. The short-block and multi-window native self-tests explicitly
check both measured counts and ordinary sample sizes.

A separate 432-file three-way rotation uses each of the 24 inputs at
its previously best explicit family/level, comparing the prior exact
reader/writer, the new same-family policy and the new portfolio.
Six rotations provide five measured trials after warmup. Each actual
verified creation produces the same archive SHA-256 across all three
lanes; each separate fresh restore matches the pinned source SHA-256.
The table reports the median of per-input median time changes, not a
pooled throughput or native machine result.

| Scope and operation | Shared existing family vs prior, internal / wall | Portfolio vs prior explicit family, internal / wall |
| --- | ---: | ---: |
| All 24, verified create | -1.6% / -1.3% | +0.8% / +0.9% |
| All 24, restore | -2.7% / -2.4% | -0.1% / -2.0% |
| Ten binary arrays, verified create | -2.1% / -1.6% | -0.4% / -0.8% |
| Seven literal tables, verified create | +1.9% / +2.7% | -0.1% / +1.2% |
| Seven ordinary controls, verified create | -1.3% / +1.1% | +9.2% / +12.8% |

No published-family-to-same-family adverse range is disjoint. For the
new explicit portfolio, the initial opaque wall create and small bike
day internal create/restore adverse ranges are disjoint. A separate
72-file 12-rotation repeat (11 measured) compares these two inputs;
all those ranges overlap. Opaque wall create medians are 113.19 ms
prior and 113.02 ms portfolio. Bike day internal create medians are
31.25 and 35.91 ms; internal restore medians are 17.70 and 19.54 ms.
The exact union still does unnecessary work on some ordinary inputs;
keep the explicit existing family lanes and ordinary default. A
deterministic, non-inferior early family gate remains research, not
a performance guarantee.

The standard-library driver passes all six local unit contracts and
the exact Win64 smoke runs 32 positional and 16 actual materialized
cases on two pinned grid/transport inputs. The hosted CPU package
workflow separately exercises the new policy under native MSVC.

## Next steps before an installed policy

1. Preserve the exact union as the reference on all current sources,
   and obtain new independent real text/JSON and binary holdouts.
2. Profile the ordinary-control overhead separately. Prune expensive
   sampling only with a proven impossible-candidate bound or an
   independently measured explicit effort tradeoff. Keep the complete
   earlier record bytes and family minima unchanged.
3. Repeat the complete application-like verified creation and restore
   comparison with Zstd 1.6.0 low and high effort and OpenZL v0.3.0's
   generic LZ profile. Retain high-effort size wins and low-effort
   restore/creation losses alongside observed process memory.
4. On the maintainer's native high-end CPU, sweep 64 KiB–8 MiB and
   representative worker/storage budgets on independent holdouts.
   Measure selected recovery, full create, verify, restore and
   working set. Do not map this experiment to the installed FLZIP
   compression settings or version until the promotion criteria in
   the implementation plan are satisfied.

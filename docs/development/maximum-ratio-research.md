# Explicit maximum-ratio ordinary fallback

The independent
[general text and binary holdouts](text-candidate-research.md)
establish that levels 1–9 of the practical structured portfolio
do not match the strongest ordinary Zstd files on arbitrary
prose, code and binary documents. The existing
[structured](portfolio-candidate-research.md) and
[marker](marker-candidate-research.md) gains are genuine, but
they must not hide the ordinary high-effort losses.

Add a separate non-installed maximum-ratio research profile,
not another default compression policy. An exact size reference
can retain the structured advantage wherever it wins and
independently compare the stronger ordinary frames elsewhere.
The user explicitly chooses that extra work; the practical
`portfolio-adaptive` and previous exhaustive
`portfolio-markers` policies remain unchanged.

## Exact complete-record rule

For each independently decoded source block (64 KiB–8 MiB):

1. Construct the existing exhaustive marker portfolio at the
   caller-selected base effort 1–9, with its existing ordinary,
   raw, numeric, decimal, literal, palette and marker candidates.
2. Reuse the same exclusive pinned Zstd context and trial output
   storage for one ordinary checksummed level-19 frame, then one
   level-22 frame. Restore the base effort after every complete
   high frame. No additional transform workspace or second
   retained full candidate buffer is necessary.
3. Retain a stronger ordinary frame only if its complete stored
   payload is strictly smaller than the preceding complete
   record. Ties retain the earlier exhaustive record or the
   first high frame, respectively. Raw remains the maximum
   admitted stored extent.
4. Restore only the recorded representation. Its decoder does
   not consult a policy, level, training source or encoder
   state. All FZC1 kinds and the actual-file format remain
   unchanged.

This proves the minimum of three **independently encoded
families** at the identical block geometry and chosen base
effort. It does not prove the minimum possible lossless code,
the best arbitrary Zstd parameter set, or equality to an
unbounded single-frame competitor on a multiblock source.
The standalone peer also has different framing and no FZC1
name/record metadata. Complete peer files are compared with
those costs included.

The new explicit `portfolio-max` diagnostic schema v10 keeps
the prior 141 ordinary/numeric sample-call and four complete
structured-trial bounds. It separately reports
`high_plain_trials`, exactly twice the number of nonempty
records. The existing schemas v1–v9 and their field sets remain
valid. The observed encoder-workspace counter retains the
largest high-effort codec context observation, even after
the base level is restored; it is still not total working set.
Native hardware memory and latency measurement are product
promotion gates.

## Reproduction and independent high references

Build the non-installed `FLITZZIP_BUILD_CPU_RESEARCH=ON`
target. The source/block bounds and no-overwrite publication
contract are unchanged.

```powershell
$Probe = 'out/research-cpu/Release/flitzzip_numeric_research.exe'
& $Probe --write-scratch input.txt 128 8192 5 portfolio-max max.fzc1
& $Probe --verify-scratch max.fzc1 128
& $Probe --restore-scratch max.fzc1 128 restored.txt
```

The standard-library driver can now include high independent
ordinary reference levels in the same receipt: level 1–9
runs every selected policy; levels 10–22 run only the selected
`plain` reference, without silently running an out-of-range
structured effort. It rejects a high level without `plain` or
a requested non-plain policy with no base level. When both
high references and the exhaustive base are present, it
requires the exact smaller per-block descriptor with the
defined tie order.

```powershell
python tools/research/measure_candidates.py `
    --probe $Probe `
    --manifest docs/benchmarks/corpora/text-research-dec05.json `
    --input-root out/research-inputs/text `
    --output out/research-cpu/maximum-receipt.json `
    --policy plain --policy portfolio-markers --policy portfolio-max `
    --level 5 --level 19 --level 22 --repeats 1 `
    --block-kib 8192 --max-input-mib 16 --max-total-mib 32 `
    --timeout-seconds 360 --materialize-root out/research-cpu
```

The explicit input and materialized-work limits count actual
policy/level lanes, not an invalid Cartesian product of high
levels and structured policies. Use a separate new receipt
path for each repetition or hardware run. The current maximum
profile is an exact-size research ceiling; the strong-PC
promotion gate determines if its latency and context memory
are acceptable for an explicitly selected high-ratio product
mode.

## Native actual-file maximum-ratio evidence

The Win64 LLVM Release research executable SHA-256 is
`95f7fe8033d7efe8253166341e1f2abdd4dc0db7fa5c14231664ac198c234dcd`.
Its direct self-test compares three actual maximum records against
separate base, level-19 and level-22 codec contexts, restores each
source, and re-encodes the base in the reused context to prove
the high trials did not alter its effort or output. All prior
coordinate and codec self-tests pass. The standard-library
driver passes nine unit tests and a native mixed-level receipt
with 84 no-write diagnostics and 42 complete materialized files.

The actual study materializes four independent lanes on 53
case/geometries: the earlier 24 real/control sources at their
best measured exhaustive level, the 21 distinct broader-corpus
sources at levels 1/5/9 selected by their previous complete
size, four original JSON sources at their best previous
structured level, and two four-kind mixed sources at both
1 MiB and 64 KiB block geometry. Every source has its exact
pinned SHA-256. Across the 212 actual archives, all exhaustive
baseline archive hashes reproduce their preceding files.
The high 19 and 22 references are independently encoded.
The fourth archive matches the **exact record descriptor and
payload SHA-256 of the smallest reference on every one of
184 source-block positions**, with the specified tie order.
Native staged verification, fresh verify, separate restore
and the independent reader all match the exact source.

| Scope | Cases | Strictly smaller than exhaustive base | Strictly smaller than best complete same-geometry high ordinary | Median relative size vs high ordinary |
| --- | ---: | ---: | ---: | ---: |
| Earlier numeric/table/control | 24 | 5 | 17 | -31.3% |
| Independent prose/code/workbook/database | 21 | 21 | 0 | 0% |
| Original JSON | 4 | 0 | 4 | -28.6% |
| Generated four-kind mixtures | 4 | 0 | 4 | -10.0% |
| All | 53 | 26 | 25 | See individual scopes |

The size gains reach 47.8% on the earlier real/control set,
9.1–50.2% on original JSON and 9.6–10.4% on the four mixed
geometries relative to the stronger complete ordinary
same-geometry references. None of the 53 expands the
exhaustive base; 27 reproduce its complete archive SHA-256.
The 21 broader-corpus files now all match the smaller
independent high ordinary FZC1 size. Compared with the
previous actual unmodified standalone Zstd 1.6.0 high files,
their complete sizes differ by -154 to +166 bytes, including
the FZC1 filename/record metadata and the differing complete
frame choices. Twenty are slightly larger; the bounded
SQLite C excerpt is 154 bytes smaller. Do not describe a
same-geometry mathematical minimum as a general standalone
or arbitrary-file superiority guarantee.

| Original/general input | Previous exhaustive | Exact maximum | Standalone stronger Zstd |
| --- | ---: | ---: | ---: |
| Canterbury Excel | 111,105 | 64,861 | 64,818 |
| Bible text | 1,032,256 | 892,287 | 892,246 |
| SQLite C first 8 MiB | 1,862,866 | 1,590,175 | 1,590,329 |
| SQLite shell C | 288,076 | 258,058 | 257,892 |
| Chinook sample database | 344,134 | 323,549 | 323,456 |
| FY2017 historical table 12z3 | 86,782 | 68,978 | 68,927 |
| Canterbury world text | 535,349 | 503,903 | 503,859 |

The high effort is genuinely expensive. The observed exclusive
codec context reaches 144,179,863 bytes; this omits trial output,
transform buffers, source/decoded buffers and other process
memory. A single actual GLOBE-late verified create took about
20.6 s with maximum versus 0.42 s with the exhaustive base;
the household last-table example took 52.2 versus 0.70 s.
These single-pass RAM-backed Wine observations (the broader
size study also performed independent research acquisition)
illustrate the cost, not a controlled timing superiority
claim. All selected structured bytes in those cases were
already the smaller exact base. Keep the practical v9
separate, and qualify a conservative admission trial before
considering a high-ratio product profile.

At the v10 checkpoint, a proposed admission experiment would
skip high ordinary trials only when an existing structured record saves at
least 30% over its base ordinary payload. On the independent
record receipts above, this would skip 117 of 184 positions
with zero *predicted* lost bytes, retaining costly ordinary
trials on all 21 broader-corpus inputs. This is an observation
from the existing references, not then an implemented or
independently qualified admission policy. The exact v10
reference remains necessary to expose future adverse cases.

The unchanged-policy regression then materializes all 528
earlier-corpus, 60 original JSON and 40 mixed archives.
Every corresponding earlier complete archive SHA-256 is
identical, with independent restoration and six additional
extent/name checks. The normal build still excludes the
research target and its install entries; the default Win64
CLI SHA-256 remains
`40fee0c17d69897c0f1dcf4d3a6c65b6d5d2d5d42c596c7ebc42905c1652fb72`.

## Conservative high-ratio admission (separate v11)

The explicit `portfolio-max-adaptive` research policy retains
the same exhaustive v8 base and high reference frame order.
For each block, let `ordinary` be the actual stored payload of
the base-effort ordinary or raw record; let `selected` be the
complete selected exhaustive payload. Skip both high ordinary
trials if and only if the selected kind is structured (2–11)
and `selected * 10 <= ordinary * 7`. This integer comparison
requires at least 30% actual ordinary-payload savings, including
all structured payload metadata. It does not infer a datatype
or use a filename. Raw and ordinary records always retain
the two high trials. The threshold is fixed from the preceding
structured studies before the native admission experiment.

The earlier v10 exact maximum remains an independent size
reference. This gate cannot expand the exhaustive v8 base,
but it is deliberately **not** an exact proof that a stronger
ordinary frame cannot beat a skipped structured record.
Record any lost incremental high savings and retain the
exact reference on every independent holdout. It is not a
default policy, an installed FLZIP feature or a change to the
practical v9 admission decision.

Diagnostic schema v11 reports the actual even number of
`high_plain_trials`, bounded by twice the record count.
When the independent base ordinary, exhaustive and exact
maximum lanes are measured, the driver checks the threshold
on their actual per-record descriptors, the selected record
and the exact admitted-frame count on every repetition.
It also compares independent level-19/22 references when
present. The native self-test checks both maximum policies,
the reused base context and the precise threshold boundary
at 70/100 versus 71/100 stored payload bytes.

The admitted high frames still use the observed context
budget described above. If every record skips, there is no
high-effort context allocation; a mixed archive may still
retain the largest admitted high context. High ordinary
creation and full recovery require native Windows throughput
and complete per-worker memory qualification, not just these
development receipts.

The native adaptive executable SHA-256 is
`56e6a6f1fc26651d4ecda6f91618611a819a0742e84bdf9d987f3afb786f7ca8`.
It passes all earlier exact coordinates, six direct maximum
record checks and three admission-boundary checks. Ten
standard-library tests and the native mixed-level measurement
driver pass 90 diagnostics and 45 actual materialized archives.

The separate native admission study repeats all 53 previous
case/geometries. Each actual archive is independently verified
and restored; a separate no-write diagnostic reports actual
admitted high-frame counts and record descriptors. All 184
record descriptors and payload hashes match the independent
conditional expectation. **All 53 complete archive SHA-256
values also match the exact v10 files.** This measured result
does not establish universal equality with the exact reference.

| Scope | Source-block positions | Skipped high comparisons | Actual high frame calls |
| --- | ---: | ---: | ---: |
| Earlier numeric/table/control | 37 | 27 | 20 |
| Independent prose/code/workbook/database | 21 | 0 | 42 |
| Original JSON | 4 | 2 | 4 |
| Generated mixed geometries | 122 | 88 | 68 |
| Total | 184 | 117 | 134 |

The exact maximum would make 368 high ordinary frame calls.
Adaptive eliminates 234 (63.6%) while retaining every measured
complete byte identity. Seventeen cases skip every high
comparison. In those cases the actual observed encoder
context is much smaller; representative values:

| Source | Exact maximum context bytes | Adaptive context bytes |
| --- | ---: | ---: |
| GLOBE middle | 144,179,863 | 1,369,625 |
| GLOBE late | 144,179,863 | 5,498,393 |
| Household first numeric array | 144,179,863 | 250,908 |
| Household last original table | 144,179,863 | 5,498,393 |
| Air-quality original CSV | 71,518,307 | 5,498,393 |
| NOAA Battery original JSON | 18,889,257 | 3,939,755 |

This is an observed exclusive codec-context reduction, not a
total process or worker working-set bound. Cases still
admitting high frames can reach the original maximum context.
The independent ordinary and compressed controls remain,
including the expensive raw fallback; no speculative
incompressibility skip is introduced.

### Matched actual verified creation and recovery

The next paired 150-file comparison covers twelve independent
case/geometries, including every admitted/skipped category.
GLOBE late, household first numeric and opaque controls use
four rotations (three timed pairs); the other nine use seven
rotations (six timed pairs). One discarded warmup precedes
each timed sequence. Each lane creates an actual complete
archive, verifies it separately and restores the exact
source. All complete archive digests match their independently
measured exact maximum reference.

| Source / block geometry | Exact maximum verified-create wall (ms) | Adaptive wall (ms) | Exact / adaptive |
| --- | ---: | ---: | ---: |
| GLOBE middle / 8 MiB | 2,766.2 | 185.1 | 14.95x |
| GLOBE late / 8 MiB | 17,224.3 | 417.9 | 41.21x |
| Household first numeric / 8 MiB | 16,672.7 | 200.9 | 83.01x |
| Air-quality CSV / 8 MiB | 6,091.5 | 240.1 | 25.37x |
| NOAA Battery / 8 MiB | 482.8 | 86.1 | 5.61x |
| Mixed 0 / 1 MiB | 2,183.3 | 389.2 | 5.61x |
| Mixed 0 / 64 KiB | 1,614.2 | 468.9 | 3.44x |
| Project TAR / 8 MiB | 703.0 | 663.5 | 1.06x |
| Opaque / 8 MiB | 6,614.1 | 6,641.9 | 1.00x |
| Canterbury Excel / 8 MiB | 1,124.1 | 1,155.2 | 0.97x |
| Canterbury world text / 8 MiB | 2,267.9 | 2,303.4 | 0.98x |
| USGS 2023 / 8 MiB | 3,320.3 | 3,382.2 | 0.98x |

All seven cases that avoid high trials have disjoint favorable
verified-create internal **and** wall ranges. Their complete
sizes are unchanged. The five cases that still admit high
ordinary work have overlapping create ranges, including the
adverse ordinary and opaque medians. Across all twelve case
medians, verify changes by +0.4% internal/+0.5% wall and
restore by +2.0%/+0.2%; no operation has a disjoint adverse
range. The GLOBE late restore wall range is favorable, but
the decoder is unchanged and this is not a claimed decoder
optimization.

This demonstrates a large practical reduction in the
**exact maximum research policy's** unnecessary high effort
on the measured structured and heterogeneous inputs. It
does not guarantee the same speedup relative to standalone
Zstd level one, which remains the low-latency control, or
a new installed product profile. The earlier independently
timed high-Zstd peer studies and known ordinary losses
remain separate. The native strong-PC working-set, worker
scaling, full and selected recovery, and product integration
gates remain required.

The unchanged-policy regression reproduces all 628 prior
archive hashes (528 earlier corpus, 60 original JSON, 40
mixed) and six extent/name cases. The final source also
updates the diagnostic usage to list all explicit policies.
That final executable SHA-256 is
`96027518bbbbb8cc1ea22d20b822d7448d8ea77121adae28341dd094e6658a1b`;
the native self-test and 90/45 mixed-level driver rerun pass.
The timed executable above differs only by that subsequent
usage correction. The normal build/install graph excludes
the research target and the default Win64 CLI remains
byte-identical.

## Configured one-shot frame ownership

The reusable structured encoder previously pledged the exact source size
and completed a single checksummed streaming call for each independent
candidate. The pinned upstream
[`ZSTD_compress2` implementation](https://github.com/meta/zstd/blob/v1.5.7/lib/compress/zstd_compress.c)
resets only session state, temporarily enables stable input/output
buffers and completes the complete source in one call. The same
persistent checksum, content-size and effort parameters remain
configured. This removes the streaming buffer allowance without
changing the selected candidate or inverse.

The configured one-shot Win64 research executable SHA-256 is
`33bfe6ae72b3e5075e91691acaeb001dfe3c6aa0ebac8f6ce74a58bb0b54b850`.
Against the separated streaming checkpoint
`8e28536732e11ba6174a6bb2f6310ac20ac1fefe47b82d87bd80093c55ce34e4`,
all 681 complete archive hashes remain exact: 528 earlier
numeric/table/control, 60 original JSON, 40 mixed and 53
maximum-adaptive configurations. The native self-tests, six boundary
checks and 90-diagnostic/45-actual-file driver also pass.

Every one of the 53 maximum-adaptive files has lower observed
encoder-context storage, with a 7.97% median reduction. The
largest absolute change is 8,651,265 bytes, from 144,179,863 to
135,528,598 peak bytes. Globe middle falls from 1,369,625 to
582,680 bytes, and the late globe sample from 5,498,393 to
3,138,584. These are runtime-owned context bytes, not total
working set or complete product admission.

Initial matched timing had six disjoint adverse decode ranges.
Investigation identified accumulated task-owned Wine service
children left by earlier benchmark sessions. After the active
run finished, 885 orphaned children belonging only to the
dedicated benchmark prefix were stopped; available physical
memory rose from 4,032,984 to 12,644,708 KiB. No unrelated host
work or product memory-admission threshold changed. Subsequent
sessions explicitly clean all their owned children.

The clean matched repeat performs another 150 actual archives
on the same 12 geometries and exact maximum-adaptive policy.
All 72 per-case internal/wall creation, verification and
restoration ranges overlap. Across-case median changes
(configured versus streaming) are -1.05/-0.8% create,
-1.85/-0.25% verify and -2.55/-3.05% restore. Two slow
late-globe configured recovery samples still produce a large
adverse median with overlapping ranges. A further same-immutable-
archive decoder-only rotation (72 recorded verification/restoration
observations across three sources) produces 12 overlapping ranges; the
late-globe verify medians differ by +0.2/-0.6%, restore by
+8.4/+4.5%. Retain these unfavorable observations. The result
establishes lower observed context memory with byte-identical
frames and no confirmed broad timing change in this cloud sample,
not a release-machine speedup.

Use the configured one-shot owner for the next compact native
body and cancellation experiments. Unlike streaming context
storage, the configured one-shot frame is within the pinned
one-shot sizing API contract. The future native profile still
needs conservative accounting of every column, marker, palette,
candidate and inverse allocation beyond the codec context.

The shared runtime exposes the new pinned entry point without
changing existing standard or CPU maximum product codec calls.
A direct native contract compares 40 configured frames with
independently pledged streaming contexts across five efforts
(1, 5, 9, 19, 22) and eight extents including empty and short
tails. All complete bytes and restored sources match, and the
configured retained peak is admitted by the one-shot size bound.
The existing native CPU workspace tests also pass.

The default-off product build changes binary identity to
`7b73aecfd7ad2db37c66497a3bfaffbaae8170d4541e96c5c586aeca303ee854`
because the runtime function table now contains the additional
export. On immutable source metadata, all 75 standard product
old/new archive pairs and six selected explicit CPU maximum
pairs retain exact complete SHA-256 digests. The previous product
reader independently verifies and restores the six maximum
archives. No installed structured representation is added.

A cumulative clean-host standard-level-five comparison against
the product binary preceding CPU maximum repeats seven workloads
with seven old/new rotations (98 actual archives). All complete
archive and restored hashes match, and all 42 internal/wall
timing ranges overlap. Across-case medians are -1.1%, -2.6%,
-1.4% wall for create/verify/restore and +1.2%, -1.8%, -1.0%
internally. A further 72 actual archives retest opaque data,
battery JSON and an exact motif (12 old/new rotations each);
all 18 ranges overlap. The motif internal creation median
reverses from +50.5% to -7.5%; opaque internal restore retains
a +26.4% median but only +0.7% wall, with overlapping ranges.
These retained observations do not establish a default
regression or speedup. Native-machine performance remains a
separate release gate.

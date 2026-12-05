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

A proposed admission experiment would skip high ordinary
trials only when an existing structured record saves at
least 30% over its base ordinary payload. On the independent
record receipts above, this would skip 117 of 184 positions
with zero *predicted* lost bytes, retaining costly ordinary
trials on all 21 broader-corpus inputs. This is an observation
from the existing references, not an implemented or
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

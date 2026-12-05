# Compression Levels And Benchmark Suite

This document defines FlitzZip's compression-level UI, CPU/GPU comparison
rules, numerical benchmark score, and autotuning behavior.

## References Checked

Checked on 2026-06-15:

- zlib manual: <https://zlib.net/manual.html>
- 7-Zip command-line method switch manual mirror: <https://7-zip.opensource.jp/chm/cmdline/switches/method.htm>

The common pattern is a 0-9 compression scale where 0 means store/no
compression, 1 means fastest, 5 is a normal/default balance in several tools,
and 9 is maximum compression. FlitzZip's native GPU archive path is not a store
mode, so the product exposes the non-store levels.

## Product Levels

| UI label | CLI value | Purpose |
| --- | ---: | --- |
| 1 | `--compression-level 1` | Lowest effort for quick local transfers. |
| 2 | `--compression-level 2` | First additional search tier. |
| 3 | `--compression-level 3` | Speed-biased compression. |
| 4 | `--compression-level 4` | Intermediate speed/ratio tier. |
| 5 | `--compression-level 5` | Default balanced effort for benchmarks and normal use. |
| 6 | `--compression-level 6` | Intermediate ratio-biased tier. |
| 7 | `--compression-level 7` | Ratio-biased compression with a larger GPU entropy sample. |
| 8 | `--compression-level 8` | Additional high-effort search. |
| 9 | `--compression-level 9` | Highest miniz effort for Deflate; required-HIP `.flzip` evaluates full-block entropy samples. |

Native FLZIP additionally offers the separate experimental
[Neutron star mode](neutron-star-mode-research.md), selected by `--neutron-star`
and shown below 9 only when actual HIP capability and the required-GPU setting
permit it. Its persisted intent and benchmark `compression_mode=neutron_star`
identity are separate from numeric effort. The ordinary numeric-level protocol
requires `compression_mode=standard`; Neutron measurements and tuning do not
enter its autotuning, scoring or comparison cohorts. Only a later independently
qualified change proving both smaller archives and higher speed may transfer a
Neutron improvement to a numeric effort.

Native CPU maximum mode is also explicit and separate from ordinary
effort cohorts. Use `--force-cpu --cpu-maximum` for native archive
creation. The requested numeric effort 1–9 still defines the base
portfolio (CLI default nine for this mode); two separately admitted ordinary
Zstandard trials at levels 19
and 22 can only reduce the frame size. Decoding uses the existing native
block methods. It is not an extra numeric level, a GUI preference,
a required-HIP mode or a standard memory-benchmark configuration.

Level 5 is the default in `CompressOptions`, GPU codec options, the CLI, the
GUI, and `tools\bench.ps1`. The GUI exposes every effort from 1 through 9.
Settings store the actual effort rather than its dropdown row; legacy
five-row preferences migrate to their original 1/3/5/7/9 values. Benchmarks may
sweep all nine efforts, but release
throughput claims must identify the selected level, input bytes, output bytes,
and compression ratio. The required-HIP native codec can emit GPU fill, GPU
pattern, static GPU-prefix, adaptive GPU-prefix, and version-eight GPU Huffman blocks; entropy paths are
selected by measured block savings rather than by pretending to be Deflate or
Zstandard.

Level 1 uses the static GPU-prefix code. Levels 2-9 retain eligible entropy
tables from every preceding effort rather than replacing an earlier winner.
The progressive target sample budgets are 4 KiB, 16 KiB, 64 KiB, 256 KiB, 1 MiB,
4 MiB, and 8 MiB per block, capped respectively at 1/8 through 7/8 of the block
so only level 9 completes the histogram. Normal supported block sizes have
distinct exact counts at all entropy efforts; tiny tails can share counts.
Samples extend a deterministic bit-reversed permutation of 64-byte tiles,
with per-stratum XOR scrambling of tile positions inside 16 KiB strata. This
avoids a fixed record-header phase without introducing random process state;
each sampled byte is counted once, including uneven final tiles. Partial
histograms remain estimates, not guaranteed unbiased distributions. Complete
GPU payload measurement still governs selection. At levels 2-6,
three bounded 256-byte windows first compare static and adaptive code widths
and admit only a clear predicted gain. Levels 7-9 admit the adaptive search
without that probe. Adaptive and Huffman builders share the incremental
histogram. Tables of the same kind with identical code widths
have equal measured cost and are measured only once, even if their codewords
differ; ties retain the earlier table.
Required GPU mode never emits CPU Deflate blocks.

Levels 2-9 also evaluate a bounded GPU-native Huffman candidate. The level
selects the same progressive sample budget. Partial samples give all 256 byte
values a sample-frequency floor so rare symbols remain decodable within the
12-bit lookup bound; complete samples may omit absent symbols. The encoder
constructs canonical codes on the host, measures all admitted tables in one
coalesced GPU segment pass, and compares complete payloads including the 8 KiB
lookup and segment offsets. It packs only the winning table per block and
serializes only winning Huffman lookups. Level 2 limits this extra search to
blocks already improved by static prefix coding. Higher levels consider all
eligible raw blocks. Decoding and CRC in required-GPU mode use HIP; CPU readers
also decode version-eight blocks for portability and verification.

The portfolio is bounded to sixteen candidate tables per block. The length
kernel selects a 2/4/8/16-candidate specialization; the largest uses 20 KiB of
shared scratch. Candidate selection includes aligned segment bytes, decoder
tables, and offsets, retains baseline bytes on ties, and preserves a smaller
earlier-effort entropy result. This is a size-selection invariant, not a claim
that every whole-archive codec combination is monotonic or that every effort
must produce different bytes or take longer. Archive versions and reader
contracts are unchanged.

The GPU dictionary matcher separately has nine increasing bounded search
budgets and a codec regression with nine strictly improving payloads
on a matching record fixture. The shared level scale also controls CPU and
compatibility codecs, whose mappings and source-dependent outcomes differ.
Equal output sizes are legitimate when a stronger candidate cannot improve a
block; FlitzZip does not add padding or weaken low levels to manufacture a
difference. Distinct search budgets do not establish nine distinct sizes on
every corpus or a universal speedup. Broader ratio strategies remain open.

RAM-only shifted-alphabet regressions require a strong-tier size reduction
and CPU/HIP roundtrips. Equal sizes remain valid when additional effort does
not improve a file. Detailed superseded effort studies are recoverable in Git;
they do not establish monotonic size on arbitrary inputs.

Entropy selection compares each block's measured payload size, including
codebook/lookup and offset-table overhead, against its existing representation
before packing. Losing candidates are not packed or transferred back. Mixed
chunks can retain static, adaptive, and Huffman blocks side by side; version-3
adaptive decoding and required-HIP semantics remain unchanged.

## Native CPU Blocks

CPU blocks first recognize uniform bytes and exact patterns. A
non-uniform block with at least two complete repetitions of an eligible
motif can use the existing version-one pattern descriptor. The motif
must be strictly smaller than raw and the ordinary codec's minimum frame
size. Short Deflate blocks admit periods 2–7; larger Zstandard blocks
admit longer motifs up to the legacy 256-byte limit. The original
2–7 byte probe runs first to retain its established sparse-prefix
behavior. A wider bounded sample is only considered if it fails.
Every exact choice requires a complete equality check. For sparse
variants, [RFC 8878](https://www.rfc-editor.org/rfc/rfc8878) limits
decoded Zstandard blocks to 128 KiB and requires a three-byte header per
block plus at least six frame bytes. For input length N, a single frame
therefore requires at least 6 + 3 × ceil(N / 131072) bytes, even ignoring
all block content. The existing version-five sparse payload uses eight
header bytes, the motif of p bytes and five bytes per differing position.
Only when its complete size is strictly below both the frame lower bound
and N can CPU creation skip the Zstandard trials. A period-aligned
comparison stripe records every exact difference, stopping if the budget
cannot hold the next patch. The original search handles all other inputs.

Other non-uniform CPU blocks of at least 4 KiB use the pinned Zstandard
runtime; shorter blocks use miniz Deflate. Both evaluate policies from effort one through
the requested maximum and retain the smallest complete encoded result, with
raw bytes as the baseline and earlier frames winning ties. Codec presets are
not size-monotone: replacing the earlier parser with a stronger search can
produce a larger frame. The nested selection prevents this growth for a fixed
input and block partition without padding or weaker low-effort settings.

In explicit CPU maximum mode, ordinary full blocks additionally compare
complete single-threaded Zstandard frames at 19 and 22, with the same strict
size rule. Earlier winners survive ties; uniform, proven lower-bound motif
and sparse-pattern winners and short Deflate blocks retain the standard
path. Exact repeat reuse still applies. A progress/cancellation checkpoint
runs between trials; an individual upstream one-shot frame is not
interruptible. No method tag, archive version, reader or normal-level
benchmark identity changes. Do not compare its longer creation work
against a standard effort as though the modes had equal cost.

Each CPU range lazily owns reusable Zstandard and miniz compressor states and
one shared trial buffer. Deflate trials reset the full codec state and preserve
the same zlib framing and effort flags as the independent fresh-stream wrapper;
they do not allocate another compressor for each effort. Candidates
are evaluated sequentially and only the winner is retained. Within an immutable
chunk range, an adjacent equal block can reuse a previous ordinary trial
winner after bounded probes and complete byte equality. This does not
share on-wire payload extents or change CRCs, and it leaves the existing
cheap fill/pattern paths and in-place batch compaction unchanged. At most four ranges
run per chunk. This search costs additional CPU work, especially when no later
policy improves the first frame; it is not a CPU speedup claim. Larger effort
budgets cannot guarantee distinct sizes or monotonically increasing measured
wall time on every input. Independent oracle tests cover all nine efforts,
low-entropy alphabets, random data, repeated records, and long-distance repeats.

The former 512-byte cutoff discarded real savings
on small files and final blocks. Its distinct-byte sample could not reject
larger blocks: 512 samples contain at most 256 distinct values, always below
the 85% threshold. The replacement uses actual encoded size, not that estimate.

Inputs of at most eight bytes stay raw unless fill or short-pattern
encoding wins first. The
bound follows the six framing bytes in
[RFC 1950](https://www.rfc-editor.org/rfc/rfc1950) plus the minimum two-byte
Deflate block in [RFC 1951](https://www.rfc-editor.org/rfc/rfc1951). Trial
output capacity is one byte less than raw size; a candidate that fills it
without finishing cannot save space. Existing descriptors and decoding remain
unchanged, so this does not require a new native format version.

Regression coverage includes all nine efforts, tiny framing boundaries,
periodic/random inputs and short tails after full raw blocks with multiple
worker budgets. Independent standard readers and prior-version readability
remain required for changes to the relevant format boundary. Fixture-specific
size changes do not establish a throughput improvement.

### Shared Deflate Block Selection

The later miniz block selector compares dynamic header and symbol-code costs
with fixed Huffman coding before packing tokens. Match-length/distance extra
bits are identical for both candidates. It does not rerun substring search or
pack both candidates. Explicit fixed/raw strategies and the existing tiny-block
fixed fast path remain intact; dynamic wins ties and raw remains available.

Independent before/after checks covered 300 real archives across native CPU
FLZIP, ZIP, Gzip, TAR.GZ, and CPIO.GZ, with periodic, low-alphabet, random, and
repeated-record inputs. All decoded exactly; 57 became smaller and none grew.
The previous FlitzZip executable also verified every new native archive.
Fixture/archive writes totaled 11,587,837 bytes, below the 64 MiB smoke cap.
Selected level-9 results for the 511-byte period-three fixture are complete
archive/stream sizes, measured after the separate native cutoff fix above:

| Format | Before Bytes | After Bytes |
| --- | ---: | ---: |
| Native FLZIP, CPU | 124 | 114 |
| ZIP | 152 | 142 |
| Gzip | 38 | 28 |
| TAR.GZ | 110 | 99 |
| CPIO.GZ | 105 | 91 |

These fixture-specific size results do not establish a speedup or GPU gain.
A three-pair, alternating 10 GiB RAM-only CPU timing series was attempted at
level 5, 1 MiB blocks, and two pipeline workers. Three Mixed runs completed
before the next baseline hit the existing 80% host-RAM guard. The paired
series and the other profiles therefore remain incomplete; those samples do
not support a throughput conclusion. The guard was not weakened and unrelated
host processes were left alone.

## Host Pipeline Admission

Native archive processing and the RAM-only benchmark share
`core/host_memory_budget.cpp`. Both admit three chunk-sized buffers per
in-flight window. CPU encoding and optional-HIP fallback additionally admit
block metadata and codec workspace across the aggregate worker budget; the
benchmark additionally retains its 1 GiB overhead reserve. A snapshot at or above the 80% physical-RAM usage target, or with
insufficient growth for one window, refuses processing rather than forcing a
minimum depth of one. Failed or invalid Windows memory counters never become
invented fallback capacity. Reducing virtual benchmark input bytes does not
reduce its fixed 128 MiB processing window.

This is buffer admission from a volatile snapshot, not an OS reservation or a
hard bound on total process memory. Manifest/index growth, thread stacks,
allocator bookkeeping, GPU/pinned pools, streaming codecs, and concurrent host
allocations still need separate accounting. No timing or general memory-safety
claim follows from admission alone.

For native CPU encoding, a window carries both candidate and final block
metadata. Concurrent codec contexts are bounded by the smaller of aggregate
workers and queue depth times the existing four-worker per-window ceiling.
Each context allowance includes the identity-pinned Zstandard 1.5.7
`ZSTD_estimateCCtxSize` bound, trial bytes beyond raw, and miniz state plus a
short-tail trial that can coexist with retained Zstandard storage. The
[upstream estimate contract](https://github.com/meta/zstd/blob/v1.5.7/lib/zstd.h)
covers all levels up to the requested maximum for dictionary-free,
single-threaded one-shot calls. It excludes streaming. This experimental API
is accepted only through the already version- and hash-pinned DLL.

CPU maximum additionally bounds its two high-effort contexts using
the pinned `ZSTD_getCParams` and `ZSTD_estimateCCtxSize_usingCParams`
APIs. The 1.5.7 source-size tier and dictionary-free logarithm adjustment
rules make the positive power-of-two endpoints and the actual last
partial extent sufficient representatives up to the configured block
ceiling. Take the maximum of these estimates and the unchanged ordinary
level bound, not the sum: a single reusable context performs all trials
sequentially. The same physical-RAM threshold applies. Re-evaluate the
tier rule and actual retained context sizes when changing the pin.

Optional-HIP small-file batches retain conservative CPU output, member/output
overlap and batch-metadata allowances. The serial CPU batch encoder checksums each
original block before compacting its completed representation into the owned input
allocation. A selected block never grows, so the dense output prefix cannot touch
the next unread block; overlapping raw moves use `memmove`. Nonempty output takes
that allocation, while all-fill output retains no payload storage. The allocation
and byte-identity controls establish removal of a second source-sized accumulator,
not a measured speedup. Memory admission remains conservative and unchanged.
Forced-CPU production and RAM validation share the native estimator; required-HIP
operations do not claim CPU compression workspace or allow hidden CPU encoding.
Explicit queue requests beyond the complete estimate continue to fail before
reading inputs or opening staging output.

`test_host_memory_budget.cpp` checks exact target/window/reserve boundaries,
invalid counters, unsigned limits, and 8,080 synthetic combinations spanning
2 GiB through 1 TiB hosts. Workspace tests add all 16,384 worker/fan-out/depth
geometries, exact one-byte boundaries, invalid full-width costs, and real
production-DLL retained-context/readback checks. They do not consume the
synthetic RAM or require an idle PC.
The primary counter contract is Microsoft's
[GlobalMemoryStatusEx documentation](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-globalmemorystatusex),
which explicitly describes memory availability as volatile.

### Aggregate Codec Workers

Native pipeline `worker_count` limits aggregate codec concurrency, not workers
per chunk. A zero value selects bounded host capacity. `max_inflight_chunks`
is a queue upper bound: admitted depth cannot exceed the worker budget or
the existing host-buffer policy. An explicit request beyond that memory policy
still fails before processing; worker capping does not weaken memory admission.

Active windows receive the floor share of the aggregate budget. For example,
64 workers across 17 windows receive three workers per window, not four;
32 workers cannot admit 64 simultaneous one-worker chunks. Unused remainder
capacity is intentional, not a claim of a dynamic global worker pool.
Verification and extraction count actual complete-block windows through the
same grouping helper used to submit them. An estimate from total bytes alone
is not sufficient when blocks leave unused space at window boundaries.

The CPU range dispatcher divides work into balanced, nonempty intervals and
includes the calling codec thread in its worker count. Futures retain borrowed
callable/data lifetime through failure unwinding; this follows the C++ draft's
[async completion contract](https://eel.is/c++draft/futures.async). The worker
limit does not include the archive producer, UI, runtime service threads, or
other independent application jobs, and is not a complete process-memory cap.
It applies equally to CPU work supporting the GPU lane.

## Benchmark Score

### Zstandard Effort

The `.zst` and `.tar.zst` writers map product levels 1-9 to backend levels
`1, 2, 3, 4, 5, 9, 15, 19, 22`. Fastest, Fast, and Balanced retain their prior
settings. Strong and Maximum now use higher Zstandard effort instead of
stopping at backend level 9. This is CPU-only compatibility work, not HIP
acceleration.

At product levels 7-9, the window is 64 MiB, hash table is 64 MiB, and chain
table is 128 MiB. Other codec buffers are additional; these table settings are
not a claim of a 256 MiB total-process cap. The window matches the existing
bounded decompressor. Single-stream operation and checksums remain unchanged.
The stable parameter meanings were checked against the
[pinned Zstandard 1.5.7 header](https://github.com/meta/zstd/blob/v1.5.7/lib/zstd.h).

Tests cover every product level, stream lifetime, and an 8 MiB deterministic
long-distance-repeat workload. Higher effort does not guarantee the smallest
file for every input; ratio and speed claims require workload-specific results.

### Native Suite

The native `memory-benchmark` command also accepts an explicit preloaded corpus
lane. Supply an existing regular file of 1..64 MiB and its expected lowercase
SHA-256. The CLI preloads the file with host-memory admission, then hashes the
actual resident snapshot before any measured phase. A mismatch stops codec
execution. The pipeline processes its exact byte count without cycling,
padding, newline conversion or generated-profile substitution. The caller
retains the immutable source until all tasks have joined.

```powershell
$corpus = 'corpus.bin'
$sha = (Get-FileHash -LiteralPath $corpus -Algorithm SHA256).Hash.ToLowerInvariant()
build/Release/flitzzip_cli.exe memory-benchmark --source-file $corpus --source-sha256 $sha --force-cpu --compression-level 5 --block-size-kib 8192
build/Release/flitzzip_cli.exe memory-benchmark --source-file $corpus --source-sha256 $sha --require-gpu --compression-level 5 --block-size-kib 8192
```

Corpus loading and SHA-256 authentication occur outside product phase timings.
Source-to-owned-input copying is included in encode preparation, using the same
production owned codec pipeline. Host admission uses a fresh physical snapshot
after loading; resident source storage is already reflected in used RAM. Each
decoded byte is independently compared with the immutable source after the
normal encode, CRC verification and extraction phases. Required-HIP validation
still requires actual GPU decoding.

Corpus records declare `measurement_protocol=bytewise-corpus-v1`,
`data_source=preloaded`, the exact `source_sha256`, `input_bytes`,
`validated_bytes`, modeled native `archive_bytes`, backend telemetry,
`memory_only=true` and `disk_write_bytes=0`. The virtual archive entry remains
`memory-benchmark.bin`, matching the existing model. These are warm resident
codec/pipeline measurements, not filesystem archive timings. The existing
`source_generation_worker_seconds` field measures input preparation/copying
for this lane. Generated profiles keep `bytewise-regenerated-v2` and their
10 GiB minimum; `--source-file` excludes `--size-mib` and `--profile`.
With `--plan-only`, the CLI inspects only file extent and reserves its future
resident storage before admission. It reports `data_source=corpus-metadata`,
`expected_source_sha256` and `source_identity_verified=false`; it does not load
or authenticate the payload, run codecs, or emit timing/GPU proof. Measured
execution still authenticates the actual resident snapshot before timing.

The native entry point is a single observation. `tools/bench.ps1` also accepts
`-CorpusManifest`, `-CorpusRoot` and `-CorpusFile` together for a scientific
exact-file study. These exclude explicit `-SizeMiB`, `-Profile` and filesystem
mode. Admission uses the canonical permission-checked manifest verifier in
`tools/run_archive_comparison.py`; no data is acquired automatically. Select
one exact filename from that reviewed flat-file manifest:

```powershell
tools/bench.ps1 -CorpusManifest reviewed-manifest.json -CorpusRoot reviewed-inputs -CorpusFile sample.csv -CompressionLevel 5 -JsonOutput out/corpus-study.json
```

The same pilot planning, frozen confirmation counts, alternating lanes,
resource sampling, deadlines and no-discard statistics apply. The controller
freezes exact source bytes, manifest and permission-catalog hashes around each
observation. Native results enter the journal before post-observation guards;
mutation aborts the study while retaining returned evidence. Input copying is
included in encode preparation; file loading, authentication and controller
guards remain outside product phase timings. Controller wall time includes
those costs for suite-budget planning. Owned timing processes use normal
priority even when the enclosing correctness/analysis process runs below normal.

Corpus study schema 4 records `size_mib=null`, natural `input_bytes`, public
provenance and source identity on every pilot and confirmation. Physical input
paths are excluded from report metadata. Generated studies retain schema 3.
The existing generated-profile graph/publication validator does not admit
schema 4; corpus publication and representative comparator measurements remain
outstanding. Do not combine protocols or publish a speed claim from a single
invocation. Small inputs may hit the iteration/time/variability limits and
remain inconclusive; the controller retains every sample and never extends
confirmation counts in response to favorable or unfavorable results. Raw GPU
blocks are valid for incompressible corpora, but actual required-HIP encoding,
decoding and kernel telemetry remain mandatory. A digest authenticates bytes,
not permissions or workload representativeness.

The controller now admits up to 1,024 confirmations per case, with that default
maximum declared before the pilot. A short case's duration/precision request
may therefore exceed the former 64-observation ceiling. The complete pilot
wall-time estimate still includes validation, controller costs and pauses;
an insufficient suite budget aborts before confirmation instead of reducing
counts. `-SuiteTimeoutSeconds` must be sufficient for the declared study.
This change does not extend or relabel completed historical measurements.

`tools/test_memory_benchmark_corpus.ps1` exercises all seven block sizes in CPU
and available HIP lanes with a clearly generated correctness fixture, nine
argument/identity/input rejection cases and a path containing spaces and a
Unicode character. It also verifies metadata-only planning and exercises the
production controller with three pilots and three confirmations per backend.
These remain generated correctness fixtures, never benchmark evidence.
`-ControllerOnly` selects that direct consumer when unchanged native block
contracts already passed. It verifies actual HIP encode/decode work when available;
`-RequireHip` makes absence fail. Its timings are unqualified. The standard
native driver includes this contract; fixture payload writes stay below 64 MiB.

The built-in suite is intentionally RAM-only. It uses the same generated
workload, block codec, worker allocation, and required-GPU policy as
`memory-benchmark`, then prints one `suite_case` line per candidate and one
`suite_recommendation` line.
This native command is a single-pass exploratory tuner: its recommendation
is provisional and has no repeated-measurement uncertainty estimate. Use
the [scientific RAM controller](performance-block-size-validation.md#scientific-sample-planning)
in `tools/bench.ps1` for pilot-based, fixed-count confirmation and auditable
variability. A single-pass score or selected candidate is insufficient
evidence for a published performance improvement.

```powershell
build\Release\flitzzip_cli.exe benchmark-suite --profile Mixed --compression-level 5 --tune
```

The score is:

```text
round(((compress MiB/s * 0.50) + (verify MiB/s * 0.25) + (extract MiB/s * 0.25)) * 10)
```

Higher is better for the same workload size, profile, compression level, and
hardware state. The score is not comparable across different profiles or
compression levels unless the compression ratio is also analyzed.
Every benchmark-suite record prints the initial byte count, encoded payload
bytes and complete native archive bytes, including its index and footer.
`cpu_compression_ratio`, `gpu_compression_ratio` and the recommendation's
`compression_ratio` use complete archive bytes divided by input bytes. The
level-tuning size guard uses the same complete-container measurement; equal
payloads can have different metadata costs at different block sizes.
Optimization notes must use those byte counts plus the ratio; ratio-only
summaries are incomplete evidence. Historical suite results that counted only
payload bytes do not qualify the current complete-archive size guard.

## Autotuning Flow

```mermaid
flowchart TD
    A["Start benchmark-suite"] --> B["Generate deterministic RAM-only workload"]
    B --> C["Run forced-CPU lane"]
    C --> D["Run required-AMD-HIP lane"]
    D --> E{"HIP telemetry present?"}
    E -- "No" --> F["Fail: hidden CPU fallback is not accepted"]
    E -- "Yes" --> G["Record score, ratio, chunks, kernels, and transfers"]
    G --> H{"More candidates?"}
    H -- "Yes" --> C
    H -- "No" --> I["Choose highest GPU score"]
    I --> J["Print suite_recommendation"]
```

`--tune` sweeps the production block sizes: 256 KiB, 512 KiB, 1 MiB, 2 MiB,
4 MiB, 8 MiB, and 16 MiB. `--tune-levels` additionally sweeps levels 1, 3, 5, 7, and 9, but the
recommendation refuses candidates whose compression ratio is more than 2%
worse than the balanced level-5 candidate at the default block size. A fixed
nondefault block-size sweep uses its measured level-5 candidate instead. If
several nondefault balanced cases exist without a default-block case, the
smallest measured ratio supplies the guard. Level tuning requires that balanced
evidence; missing, negative or nonfinite measurements fail rather than silently
using level 1. Equal scores retain the first eligible observation. That prevents the autotuner
from simply selecting weaker compression to inflate speed.

The Mixed benchmark profile must include fill-like bytes, repeated text,
low-entropy non-pattern bytes, and incompressible bytes. The low-entropy region
is required because real chunked scientific data can already be filtered or
compressed before archiving; a benchmark made only of zero/text/random regions
would not detect required-HIP codecs that fail to compact those streams.

## Required Evidence

The PowerShell RAM controller freezes execution geometry before its separate
pilot and fixed-count confirmation sample. Current host admission must still
accept each exact depth; it aborts rather than reducing concurrency between
observations. See the
[scientific sampling protocol](performance-block-size-validation.md#scientific-sample-planning).
The native `benchmark-suite --tune` remains a provisional single-pass selector;
its recommendation does not establish statistical superiority.

Every benchmark-suite or release benchmark record must include:

- Workload size and profile.
- Compression level and compression ratio.
- Initial input bytes and final output bytes for each measured lane.
- CPU and required-GPU scores or throughput on the same candidate.
- `memory_only=true` and `disk_write_bytes=0`.
- Required-GPU proof: nonzero HIP kernel launches, HIP event time,
  host-to-device transfer bytes, and device allocation bytes.
- Native GPU compression proof: `gpu_prefix_blocks` or `gpu_pattern_blocks`
  must be nonzero when a benchmark claims required-HIP payload compression
  rather than only GPU CRC/materialization work.
- Block size and worker allocation.

## SSD-Wear Boundary

The suite never writes the generated 10 GiB workload to storage. The only
allowed storage validation remains `tools\storage_smoke.ps1` or the capped
64 MiB filesystem mode in `tools\bench.ps1`, both of which are correctness
smokes rather than performance benchmarks.

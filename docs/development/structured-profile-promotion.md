# Structured CPU profile: promotion plan and maintainer handoff

## Current decision

Do not silently install the experimental FZC1 codecs or replace the
0.8.0 compression policy. The product's native FLZIP version contract,
existing CPU recovery, required-HIP behavior and release artifacts
stay on their qualified source. The research target is non-installed,
and its explicit profiles and file wrapper are not product promises.

The competitive direction is a distinct, explicitly selected
structured CPU profile that can retain exact numeric, literal-table,
digit-marker and ordinary representations within the same archive
without a caller-provided schema. It should preserve the existing
direct selected-file recovery, exact CRC, verification-before-
publication and raw fallback. The current research demonstrates a
meaningful size and high-effort verified-create advantage on real
structured sources; it does not establish a general Zstd restore
or arbitrary-file size advantage. No lossless coding scheme can
reduce every possible input. Optimize representative workloads and
retain unfavorable controls rather than promise universal superiority.

| Evidence | Status and interpretation |
| --- | --- |
| Existing product patterns, sparse motifs, repeated snapshots and selected recovery | Actual native CLI results and independent readbacks; see [CPU comparisons](competitive-performance.md). |
| Native CPU maximum ordinary baseline | Actual existing-wire profile reduces 45 of 49 current level-nine archives, 10.1% aggregate. Structured maximum-adaptive still saves over 5% on 22 matching inputs, median 36.9% among those. Use both native maximum and standard as comparison lanes. [Evidence](cpu-maximum-profile.md) |
| Numeric and lexical-table pressure | Actual FZC1 structured input files 27–48% smaller than stronger tested Zstd, with verified-create advantage against that high-effort lane; see [portfolio](portfolio-candidate-research.md). |
| Irregular original JSON pressure | Actual earthquake and ocean observation inputs 9–10% and 47–50% smaller than strongest measured Zstd; verified creation also wins that high-effort lane. See [marker evidence](marker-candidate-research.md). |
| Ordinary controls, Zstd level one, full restore | Zstd remains faster in measured comparisons; project TAR can favor stronger Zstd sizes. Keep these as acceptance controls. |
| Strong-PC worker scaling, device/physical storage and working set | Deferred to native hardware; local Wine and hosted CPU correctness cannot establish these performance claims. |
| Shipping profile or release | Not authorized by research evidence alone; maintainer decision after the following gates. |

## Phase 0 — Isolate the reusable implementation

1. Extract the research command parser and diagnostic/actual-file
   drivers from the codec workspace. Use one canonical named policy
   registry, explicit workspace ownership and a small exact
   record encode/restore API. Keep all former FZC1 layouts and
   admission decisions intact; repeat the complete archived SHA-256
   matrix plus maximum/admission and independent-reader checks.
2. Separate codec unit tests and research policy diagnostics from
   the reusable record implementation. The production codec target
   must not contain the scratch CLI, FZC1 file publication or
   research self-test entry point. Keep the default install graph
   unchanged during the extraction.
3. Evaluate whether the pinned configured one-shot `ZSTD_compress2`
   API can replace checksummed single-frame streaming in the
   research owner without changing a single record byte. Measure
   context memory and actual creation/recovery; retain streaming
   if either exactness or broad performance is worse.
4. Add a synchronous trial checkpoint to the reusable codec owner.
   Bound cancellation at each frame or transform boundary; retain
   existing serialized operation callbacks and disclose the latency
   of a single uninterruptible frame.
5. Enumerate actual per-worker allocations of numeric, decimal,
   literal, palette and marker paths, including retained candidates,
   compression and inverse contexts, raw/column buffers, token
   arrays, frame capacities, and all simultaneously live
   streams. Compare against the ordinary native maximum estimator.
   Do not substitute the current research scratch counter for a
   conservative product admission estimate.

### Reusable engine checkpoint

The first two extraction steps now have actual exact-file evidence.
The previous 1,367-line experiment is divided by responsibility:

| Module | Responsibility |
| --- | --- |
| `tools/research/numeric_probe.cpp` | 259-line Windows research CLI, explicit admitted geometry, diagnostics and scratch-file workflow. |
| `structured_codec.cpp`, `structured_codec.hpp` | Complete record selection and readback, noncopyable exclusive workspace, validated extent/effort/policy boundary. |
| `structured_codec_detail.hpp` | Private reusable context, sampling owner and exact internal record interfaces shared with native contracts. |
| `structured_policy.cpp`, `structured_policy_detail.hpp` | Single 16-policy registry, eleven stable receipt schemas, high-trial accounting and canonical help. |
| `structured_codec_tests.cpp`, `structured_codec_tests.hpp` | Independent frame and selection contracts, registry validation and 12 direct reusable-workspace cases. |
| `structured_record.hpp`, `scratch_archive.hpp` | Shared record limit/prefix separate from development-only file publication. |

The final separated Win64 research executable SHA-256 is
`8e28536732e11ba6174a6bb2f6310ac20ac1fefe47b82d87bd80093c55ce34e4`.
Both the initial workspace extraction and final test separation
replayed all 528 earlier numeric/table/control archives, 60 original
JSON archives, 40 mixed archives and 53 exact maximum-adaptive
archives. Every final complete archive SHA-256 (681 total) matches
its prior checkpoint, with exact verification and restoration.
Both native materialization-driver runs produce 90 diagnostic trials
and 45 actual files; six boundary checks and the native self-tests
also pass. Explicit `--help` now returns success and the tested invalid
argument retains a nonzero result.

The default-off build contains no research target or install entry;
the current product CLI retains SHA-256
`8b8932903dcd98076c032c40aab93b568ce282c9cd3240f681584b6bb22fb845`.
No product ratio or timing claim follows from this source-only
separation. The configured one-shot follow-up retains all 681 earlier archive
hashes and lowers observed encoder context memory on every one of
the 53 maximum-adaptive configurations. Clean matched actual
timing and separate decoder-only repeats do not confirm a broad
regression. [Configured frame evidence](maximum-ratio-research.md#configured-one-shot-frame-ownership)

### Compact native candidate checkpoint

The reusable selector now exposes a two-byte subtype/width
prefix and the original encoded body, without the redundant
FZC1 decoded/stored lengths. It retains the chosen allocation;
raw/ordinary candidates and equal-size or larger results
return no compact payload. A decoder-only owner directly
restores the compact body through the shared exact subtype
dispatch. No product version or method is reserved yet.

A borrowed synchronous checkpoint runs before and after
complete candidate frames and at completed selection. The
high ordinary reference restores the base level before
invoking an observer. The native contracts exercise 18
explicit numeric bodies across all modes/widths, the existing
decimal, three literal, palette and marker bodies, ten strict
selection cases and four cancellation/reuse checks. Palette
packed-count/frequency and marker coordinate tests now live
in separate test translation units. The optional
`flitzzip_structured_research_codec` static target contains
only the reusable codec owners; the research CLI, policy
presentation, file publication and all self-test entrypoints
are separate.

The optional `flitzzip_native_portfolio_research` executable
uses this same target and the actual production CPU block
encoder. It compares complete selected payloads under the
existing per-block ordinary size budget, without writing an
archive or assigning a new wire method. Cheap proven native
motifs and short Deflate tails retain their existing path.
Each selected compact body or native ordinary block is
restored and the original bytes compared exactly.

```powershell
& $NativePortfolioProbe input.bin 128 8192 9 standard portfolio-adaptive
& $NativePortfolioProbe input.bin 128 8192 9 maximum portfolio-markers
```

The measured Win64 probe SHA-256 is
`e439f71da5adcc5e1425bd8db19ab58f83def0bd761ad451df6a51a94bb972f3`.
The actual ordinary payload plus the modeled unchanged native
single-file envelope matches the earlier actual product archive
size at every one of 87 configurations. The new selected
payloads are real encoded bytes and exact restored sources,
but their enclosing native archive sizes remain modeled until
the writer/reader are integrated.

| Configuration | Smaller / total | Compact blocks / all blocks | Largest selected saving |
| --- | ---: | ---: | ---: |
| Standard, all earlier base/9 settings | 41 / 75 | 65 / 101 | 69.5% |
| Standard level nine, distinct inputs | 22 / 49 | 34 / 62 | 64.1% |
| Native maximum baseline, selected exact portfolio | 9 / 12 | 12 / 16 | 50.0% |

The twelve maximum comparisons include ordinary/project,
opaque and workbook controls; those three keep their
existing maximum payloads. The nine structured wins have
the same modeled complete size with standard nine adaptive
selection as with maximum nine exhaustive selection.
In the single-run in-memory probe, the latter consumes
2.87–11.51 times the measured ordinary+compact+restore work
for those nine files. This is a workload/effort tradeoff,
not paired full-archive throughput. The best measured
practical standard portfolio beats the actual prior native
maximum size on 21 of 49 distinct inputs, ties two and loses
26; the general losses need the separate maximum/ordinary
alternative.

| Exact source | Actual prior native maximum | Selected native envelope, modeled | Saving |
| --- | ---: | ---: | ---: |
| Globe middle | 1,169,466 | 767,391 | 34.4% |
| Household first f64 | 2,096,819 | 1,206,082 | 42.5% |
| ERSST 2001 | 400,730 | 290,119 | 27.6% |
| Air-quality first f64 | 509,515 | 286,648 | 43.7% |
| Air-quality first CSV | 608,259 | 305,767 | 49.7% |
| Bike hour | 193,977 | 108,613 | 44.0% |
| Battery JSON | 31,862 | 16,816 | 47.2% |
| San Francisco JSON | 31,861 | 15,947 | 49.9% |

The final shared-library research executable
`2432ba947a6a603bac0d97251dc355d2ef5c3e8630c016595b2a49f4dbb830b5`
reproduces all 681 previous complete FZC1 archive hashes,
the 90-archive/45-case independent materialization driver
and six historical boundary cases. With research disabled,
all three optional targets are absent and the installed
CLI remains byte-identical to the preceding build
(`7b73aecfd7ad2db37c66497a3bfaffbaae8170d4541e96c5c586aeca303ee854`).

The probe reports observed whole-process peak working set up
to 87,457,792 bytes in standard and 202,903,552 in maximum
comparisons under Wine. The native ordinary context is
created and destroyed for each one-block probe; a real
product worker can retain it alongside the structured owner.
These observations are not an allocation bound. Next admit
all simultaneously retained ordinary/structured buffers,
source-sized candidate intermediates and fixed bounded
sample/column/lane metadata, and account separately for
structured inverse work at decode-worker fanout.

The recent [alternate ordinary codec research](alternate-ordinary-codec-research.md)
also establishes a complementary raw LZMA2 feasibility lane
on general data. Keep the existing CPU maximum flag and wire
intact; a new versioned structured/ordinary portfolio can
combine candidates only after exact native encoder/decoder
qualification.

## Phase 1 — Freeze the research comparison

1. Record exact Git SHA, optional native research executable and
   adjacent pinned Zstd runtime SHA-256, compiler, build configuration,
   CPU topology, RAM and storage. Keep the installed CLI identity
   separate. Build with the documented non-installed
   `FLITZZIP_BUILD_CPU_RESEARCH=ON` option.
2. Use the pinned
   [numeric](../benchmarks/corpora/cpu-research-dec05.json),
   [literal](../benchmarks/corpora/literal-research-dec05.json),
   [JSON](../benchmarks/corpora/json-research-dec05.json) and
   [mixed](../benchmarks/corpora/marker-mixed-dec05.json) manifests.
   Include all original opaque, compressed and ordinary controls.
   Acquire additional independent licensed workloads before tuning
   a fixed policy. Do not regenerate or normalize original JSON,
   decimal spellings, IEEE exceptional values or source bytes.
3. Use the
   [standard-library measurement driver](palette-candidate-research.md#reproduce-the-native-research-matrix)
   to repeat actual archived sizes, record choices, verified creates
   and independently verified restores. Sweep 64 KiB, 256 KiB,
   1 MiB, 4 MiB and 8 MiB with practical worker budgets. Use
   `--materialize-root` and preserve complete archive digests. Run
   the independent reader as an additional byte comparison.
4. Compare Zstd low/default and explicitly tuned stronger levels,
   the existing native product baseline, and relevant typed and
   generic OpenZL/7z lanes at equivalent achieved size or elapsed
   work. Measure full and selected restore, not only codec loops.
   Include process launch, source reads, checksum, staged validation
   and publication in explicitly disclosed boundaries. Repeat
   indistinguishable or adverse ranges; do not tune to one holdout.
5. Record peak native Windows working set and committed/reserved
   bytes, allocation lifetimes, actual kernel/codec work, thread
   scaling, storage reads/writes and elapsed time. The existing
   research codec-scratch counter omits local column, marker,
   palette and source/output buffers. Measure complete per-worker
   working set before estimating production concurrency.

**Advance when:** substantial structured gains remain on independent
workloads, ordinary fallback has no material uncontrolled regression,
the practical profile's latency and memory fit a documented budget,
and the exact reference remains available for comparison.

## Phase 2 — Choose one practical policy, not a proliferation of settings

The research exposes separate lanes to isolate causes. A product
profile should not expose every prototype or infer a file type
from an extension. Retain the established product baseline and
choose at most an explicit practical structured profile and, if
the measurements warrant it, a separately labeled high-ratio
profile. The previous portfolio is the ordinary structured
reference; the extended marker portfolio is the exact tested
structured ceiling. The separate [maximum-ratio reference](maximum-ratio-research.md)
adds independent ordinary 19/22 frames at the same block geometry.
Its separate v11 admission trial skips those high frames only when
an existing structured record has at least 30% actual base-ordinary
payload savings. It is not a practical-profile effort increase or a
proof of equality with the exact v10 ceiling on all sources. The explicit v9 practical admission policy skips redundant marker
work after a prior structured winner, deliberately retaining that
winner. In the exact matrix it retains the original portfolio and
all twelve JSON and eight mixed extended winners. It misses two
additional household level-one savings versus v8; table verified
creation is 24.5% lower internally than v8 across seven cases.
Retain this disclosed tradeoff rather than claiming equality with
the exact ceiling in all cases.

Document the admission bounds, level/effort mapping and deterministic
ties. Capture a per-block actual lower-risk baseline before trying
a new candidate. The existing product CPU writer uses a nested
Zstd/Deflate effort search, motifs and block reuse, not the research
single-level ordinary frame. Measure against that actual writer
and compare complete serialized record costs, including any new
metadata. Never replace the product baseline merely because a
research trial beats a different Zstd invocation.

## Phase 3 — Specify a product version before writing it

Current FLZIP declares versions 1–11 and outer method IDs 0–13.
The research FZC1 IDs are separate; for example its marker kind 11
is already a different existing FLZIP method. Do not reuse those
research IDs in the installed format. Reserve new method, header
and minimum-version identities only through the maintainer's
version decision and [native contract](../native-flzip-format.md).

Prefer evaluating one new outer CPU-structured method with a
small, explicitly versioned internal transform subtype over
allocating a new top-level method for every FZC1 family. This
is a proposed layout decision, not a reservation of method
14 or version 12. The outer descriptor already owns original
and encoded extents; its existing fill value should not be
reinterpreted as an undocumented subtype. A fixed subtype
prefix can identify numeric width/predictor, decimal, literal,
palette or marker body, while each body retains its exact
known-answer contract. Review its complete serialized cost
against the actual product writer, including the new prefix.
Keep the default writer's previous version and bytes even
when the new reader is compiled in.

1. Write a normative format specification: exact outer extent,
   transform subtype, physical word width, numeric/digit scale and
   exception semantics, lane/marker metadata, complete frame
   extents, original byte count, checksums, and deterministic
   tail convention. No inferred filename, floating rounding,
   dictionary from an external source, or recursive composition
   is required. Define the canonical IEEE reconstruction and the
   literal digit spelling rules independently of the encoder.
2. Keep each payload independently decodable. Use the existing
   FLZIP index and direct block/member recovery, not the FZC1
   wrapper in production. Define the minimum-version contract for
   each new top-level method and fixed prefix. An older reader
   must identify unsupported versions rather than misinterpret
   a reserved kind. Old readable archives and old default writer
   behavior remain unchanged.
3. Design CPU-only classification and advertised capabilities with
   the existing required-HIP refusal contract. Do not claim a
   marker/column CPU transform is GPU compression. Device-stage
   integration is separate maintainer-owned work.
4. Produce independent known-answer fixtures and a versioned
   interoperability reader for the new exact record layouts.
   Agree on the admission/migration story before enabling any
   writer path in a product package.

## Phase 4 — Integrate within actual product boundaries

The current exact source mapping is the development starting point,
not an instruction to copy a research file verbatim into the core.

- `src/core/archive_block_types.hpp` and
  `src/core/archive_block_version.hpp`: define the approved
  distinct kind/version and fixed-header admission contract.
  Coordinate the existing index and inspection method inventory.
- `src/core/archive_blocks.cpp` and its header: extend the
  explicit CPU encoder decision next to `CpuEncodeWorkspace`,
  `encode_cpu_block` and `cpu_encode_workspace_estimate`.
  Preserve the existing ordinary candidate, exact smaller-payload
  check, deterministic tie and repeat-block reuse. Share contexts
  and scratch only within the admitted worker lifetime; account
  for all simultaneous transform buffers before worker admission.
  The research geometry is 64 KiB–8 MiB; current native
  block settings permit 4 KiB–16 MiB. Define the explicit
  profile's actual supported range before admission.
  Do not silently reinterpret a larger requested block or
  an existing default; a distinct nested subblock layout
  would require its own exact extent/version specification.
  The measured high ordinary context can reach about 144 MB
  per active worker, before transform/record/source buffers.
  The adaptive high policy can skip that allocation on strongly
  structured blocks, but worker admission must budget the
  worst admitted high path, not the favorable average.
  Add cancellation checkpoints between candidate frame trials
  and before publication; measure the longest uninterruptible
  high-frame call on native Windows. Keep the practical profile
  responsive and separately bound high-ratio effort.

- `src/core/decoded_chunk.cpp` and the CPU-only block consumers:
  decode the exact recorded subtype without running the encoder
  selector; recover into the caller-owned output or supported
  direct CRC path. Preserve full and selected recovery,
  block ordering and existing publication behavior.
- Shared options and format registry: introduce only the explicitly
  selected profile and its documented capability; keep existing
  configuration defaults and persisted settings compatible.
  UI and CLI should use the same shared option contract.
- Existing archive verification, staged output and index paths:
  preserve the matching source and recovered bytes, original
  payload extents, CRC and overwrite/cancellation semantics.
  Independent readers and the full earlier archive compatibility
  matrix remain required before opening a product beta.

The research implementations in `tools/research` provide exact
reference coordinates and measured behavior, not installation
instructions. Refactor shared pure transforms only when their
product callers and memory lifetime have a clear owner. Reuse
the pinned existing codec rather than introducing a new runtime
dependency without the maintainer's separate approval.

## Phase 5 — Release and physical-machine handoff

Complete the current CPU package and native Windows 11 recovery
procedures in the [release implementation plan](release-implementation-plan.md).
Benchmark the integrated profile at matched size/time and storage
boundaries, test previous archived versions and the new independent
reader, and review the actual installation graph. Record any
adverse cases and the exact profile in user documentation.
The maintainer runs real AMD HIP qualification and decides if and
when a changed format, explicit profile or release is authorized.
No research checkpoint itself publishes a release or changes a tag.

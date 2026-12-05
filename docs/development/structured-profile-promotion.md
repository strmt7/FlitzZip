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

Before the structured integration, FLZIP declared versions 1–11 and outer method IDs 0–13.
The research FZC1 IDs are separate; for example its marker kind 11
is already a different existing FLZIP method. Do not reuse those
research IDs in the installed format. Reserve new method, header
and minimum-version identities only through the maintainer's
version decision and [native contract](../native-flzip-format.md).

Prefer evaluating one new outer CPU-structured method with a
small, explicitly versioned internal transform subtype over
allocating a new top-level method for every FZC1 family. The explicit product integration uses outer method 14
and version 12; its [exact native contract](../native-structured-block.md)
specifies the reusable subtype layouts. The outer descriptor already owns original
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

The existing transform modules have moved to `src/core/structured`
and are shared directly by the product, test suite and optional
research executables. The product phase qualifies the following boundaries.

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

The remaining research drivers in `tools/research` provide independent
measurement, scratch publication and readback; all reusable transforms
now live in the product core with explicit worker ownership. The product
uses the existing pinned Zstandard runtime; no new runtime dependency
is introduced.

### Native product integration checkpoint

The product CLI now admits `--force-cpu --cpu-structured` with
the practical adaptive portfolio, and both explicit CPU switches
with the exhaustive structured and maximum ordinary portfolio.
The reusable transform sources are compiled once into the core;
tests and optional research executables link the same owners.
The existing unselected and CPU maximum-only methods do not
change. Readers admit version twelve, kind 14 only when present,
and classify it as CPU-only before selecting a backend. The
writer still emits the lowest required version. Both directions
account for additional simultaneously retained workspace before
pipeline allocation. [Format and memory contract](../native-structured-block.md)

The original integration build
`d205f4b2b78c2a48fa29b771193864bf2b577d0addc4797d25e439aa4b6a63f6`
writes all 87 previously modeled native archive configurations
at their exact expected byte size. It independently restores
every actual archive using the public product decoder and the
Python subtype reader, checking source SHA-256 and complete
file CRC. Eighty-one earlier standard/maximum archive hashes
are unchanged; all 37 no-win structured archives exactly
match their ordinary archive counterpart and the prior reader
still verifies them. A previous reader rejects version twelve.
The original corpus sources and peers remain unchanged.

| Native cohort | Actual smaller | Exact ties | Aggregate savings | Median savings among wins |
| --- | ---: | ---: | ---: | ---: |
| Standard practical | 41 / 75 | 34 | 27,257,593 B (28.5%) | 54.7% |
| Maximum exhaustive | 9 / 12 | 3 | 2,157,964 B (9.6%) | 43.7% |

The actual high-effort structured archives retain the exact
sizes in the earlier compact table. Practical level-nine
selection produces those same sizes on all nine structured
maximum winners; in the single-pass verified-create study,
the corresponding prior native maximum ordinary route takes
1.17–11.08 times as long as practical structured creation.
These are observed development-host results, not a matched
repeated physical-machine claim. The structured flag does add
trial time compared with standard ordinary creation: median
1.48 times verified-create wall on winning standard cases,
1.14 times on ties, with one sample each. Maximum combined
adds median 1.13 times on winning cases. The default remains
unchanged, and memory and throughput comparisons must include
controls rather than only the best structured results.

Among the prior strong-Zstandard numeric comparison cohort,
nine structured sources beat the smallest tested level-19/22
default/long-window archive by 23.5–44.7%; the project and
precompressed control are slightly larger, the short IEEE tail
has proportionally larger native framing overhead, and opaque
bytes are essentially tied. The four original JSON/GeoJSON
sources beat the previous strong Zstd sizes by 9.1–49.9%,
best tested generic/serial OpenZL sizes by 32.9–67.8%, and
7-Zip level-nine by 10.4–47.1%. These are exact prior source
cohorts, not universal codec superiority. In particular the
independent general text and binary cohort still favors the
strongest ordinary or alternate codec on many members.

After source cleanup, the final Win64 product executable
`f2f0a4dc3e7a357b4a7f547c811b385aa2be65c56ea5e27b943ef912fec616e6`
reproduces all 174 complete ordinary/structured archive hashes
across the 87 configurations. The final relocated research
executable `85fff49359de53d7880639c54747938d7a76bf3acbb13b097ba8e97841335760`
reproduces all 681 earlier complete FZC1 hashes. The six new native
profile cases cover the shared component suite, both explicit
efforts, repeated blocks and files, selective/full restore,
cheap motifs, cancellation and additive memory admission.
The standard-library interop run independently verifies actual
numeric version twelve as well as versions one, six, nine, ten
and eleven. A default-off configure has neither optional
research executable in its target/install graph, and builds
the identical final product CLI SHA-256.

Seventy alternating actual standard archive operations (five
old/new pairs on seven distinct control files) have identical
archive and restored hashes. All 42 old/new timing ranges
overlap. Across the seven case medians, verified creation /
verify / restore wall changes are -2.81%, -0.30%, -1.34%;
internal timing medians are +12.17%, +3.34%, +4.62%. The
short exact motif internal creation difference is +30.9%
(22.0 versus 28.7 ms), while wall time is effectively equal.
The observations do not confirm a broad default regression;
retain the adverse internal deviations for stronger hardware
measurement. Do not claim a default speed improvement.

Next:

1. Preserve actual native archive hashes across source cleanup
   and the optional research build; retain this corpus for
   any candidate changes.
2. Remove the redundant full base ordinary frame and raw winner
   allocation in native structured selection only if exact
   configured-frame size equivalence and identical admission
   can be proven. Count every base/high/structured frame and
   allocated buffer. Keep the ordinary and scratch modes exact.
3. Retain the now-qualified pinned SDK general holdout results and
   continue reducing unnecessary work; the explicit complete CPU
   portfolio improves all 21 general inputs without replacing any
   of nine structured winners. [Native LZMA2 study](alternate-ordinary-codec-research.md#pinned-sdk-and-native-portfolio-checkpoint)
4. Measure matched native archive operations at multiple worker
   counts on the reference machine, including mixed structured
   and general data, memory pressure, cancel latency, selected
   readback, and actual Windows 11 package/upgrade recovery.
   UI exposure remains a separate shared-options task. Do not
   treat this CPU-only checkpoint as physical HIP qualification.

### Reuse the measured native base frame

A native worker already evaluates every ordinary frame from level
one through its base effort. The structured selector previously
compressed the complete original block again at the base effort
with a checksum and materialized the ordinary/raw FZC1 record,
even when only a native structured candidate could be serialized.

The pinned Zstd 1.5.7 source establishes the exact relationship.
The simple dictionary-free compression entry point obtains
source-sized parameters in no-attach-dictionary mode and calls
the common compression-end path. The configured one-shot entry
point automatically pledges that same source extent, resolves
the same parameter mode and takes the direct compression-end
shortcut with its full output bound. The checksum option changes
the frame descriptor bit and appends the four-byte content
checksum; it does not change its block compression body.
[RFC 8878, Zstandard frame structure](https://www.rfc-editor.org/rfc/rfc8878.html#section-3.1.1)
and the [pinned API manual](https://meta.github.io/zstd/doc/api_manual_latest.html)
were checked through the repository research reader.

The isolated Win64 equivalence probe
`03b5afbbe3c95a4ecc3faa81461956ad78e3adc1a6d7331c3a54ecfd9c88d198`
uses the same product runtime. It compares 75 actual source/effort
configurations (101 independently framed blocks) and 135 synthetic
boundary cases, covering numeric, opaque and literal text from
4 KiB through 8 MiB at levels one, five and nine. All 236 complete
frame pairs have identical magic, descriptor byte differing only
by bit 2, identical compressed body and exactly four additional
checksum bytes; all checksummed frames restore their exact source.

The native writer now retains the actual requested base-level
ordinary frame size even if a lower effort or a high ordinary
frame wins. It supplies that measured size plus the four checksum
bytes to the existing logical selector. The research raw tie rule
still clamps that baseline to the source extent. Candidate
screening, 3% admission, portfolio ordering and marker admission
use exactly that logical baseline; they do not substitute the
smaller native minimum or the high-effort result. The native
ordinary winner remains the strict final compact payload ceiling.

One shared record-selection state separates the logical size and
subtype from owned bytes. Native selection has no materialized
ordinary/raw baseline, eliminating both its full frame call and
its unused record allocation. Actual structured winners retain
the same record/body; the generic research path still materializes
its exact ordinary record because it can serialize it. The
direct product contract compares 24 numeric/opaque boundary and
effort configurations through both APIs and all trial counters.
Future runtime pins must requalify the checksum-only relation.
The existing conservative workspace admission remains unchanged
until its peak allocation bound is separately reevaluated.

The first actual paired practical-profile study uses five
alternating old/new verified creations on each of twelve
source/effort combinations (120 complete archives). Every
complete archive SHA-256 is identical. Median of the per-case
creation medians improves by 17.33% internally and 11.37%
in wall time. Eleven of twelve cases improve in both metrics;
the level-one globe case is +1.0% internal / +0.9% wall with
overlapping ranges. Six of 24 measured old/new ranges are
disjoint in the favorable direction and none in the adverse
direction.

| Source / base effort | Internal verified creation median change | Wall median change |
| --- | ---: | ---: |
| Globe middle / 9 | -20.4% | -18.3% |
| Household first f64 / 9 | -18.4% | -17.1% |
| Air-quality CSV / 9 | -15.5% | -16.2% |
| Battery JSON / 9 | -17.3% | -9.4% |
| Project control / 9 | -17.2% | -10.7% |
| Opaque control / 9 | -21.7% | -12.0% |
| SQLite source / 9 | -17.3% | -13.4% |
| Kennedy XLS / 9 | -23.2% | -16.2% |

The 70 alternating standard-profile controls also reproduce
their exact archive/source hashes. All 42 timing ranges
overlap. Per-case median creation/verify/restore wall changes
are +0.31% / -3.48% / +0.34%; internal changes are -3.61% /
-1.28% / +0.55%. The opaque restore internal median remains
noisy (+34.2%, wall +6.9%); the workbook create median is
+24.4% internally (+15.8% wall), with overlapping ranges.
Do not claim a default performance improvement or extrapolate
these development-host timings to physical Windows.

The final product executable
`f1146be11502bc8b01e4039c95860e10c267ff5a1f95f8af5db6a0e49af4678d`
reproduces all 174 earlier ordinary/structured archive hashes
and all 30 complete CPU portfolio hashes, with exact independent
portfolio readback. All seven structured cases (including the
new base-reference contract), five LZMA2 cases and the complete
standard-library native interoperability fixtures pass. The final
research executable `c7e6432a587d42235ef5943e3381ee8003f38c936ccd4ed4dc02814f701d83ca`
reproduces all 681 earlier FZC1 hashes. No wire, subtype,
candidate threshold or installed runtime dependency changes.

#### Follow-up evidence and candidate direction

- The [2026 Algorithmic Information Theory compression challenge](https://arxiv.org/abs/2606.17712)
  evaluates 117 valid submissions with hidden heterogeneous
  test data and bounded memory. Its ratio/time/Pareto results
  motivate independent holdouts rather than optimizing only the
  existing winning inputs. Retain separate matched size, creation,
  verification and recovery measurements.
- The [latest GPX preprint revision](https://arxiv.org/abs/2610.02236v5)
  (November 16, 2026) describes GPU lag screening for headerless
  interleaved 16-bit streams. It is not a CPU comparison or
  proof of transfer to FlitzZip. A separate future CPU hypothesis
  is reversible lag-aware numeric prediction, using our existing
  exact sampling and strict complete-body selection. Evaluate
  independently licensed real multichannel streams and adverse
  ordinary controls before proposing any new subtype.
- Keep the historical Silesia cohort on its existing permission
  hold; do not silently use it for new benchmarks. Use the
  reviewed licensed inputs and explicit source SHA-256 receipts,
  with no payload redistribution.
- The [direct structured and LZMA2 CPU readback checkpoint](competitive-performance.md#direct-structured-and-lzma2-cpu-readback)
  extends checksum-only verification and exact repeated-frame
  reuse to both native methods. Keep full/selected restoration
  and old wire bytes in the regression matrix.
- Compare the complete fixed Canterbury cohort and a separate
  practical speed/size matrix with current Zstd and 7-Zip.
  Distinguish exact native archive size from standalone frame size.

## Actual native practical-profile peer comparison

A separate fixed twelve-source study uses the final native executable
`0b06419a7fef75255c5ca96c7d45a5be8cb826fe247eec64ef3ac9c62695de9b`
and the official Zstd 1.6.0 executable
`9bcb7c177aeac2cac5855683281af2dad59485bb45a43bea1e7716684ae2b408`.
Use native `--force-cpu --cpu-structured` levels 1 and 9, one worker,
8 MiB blocks and `--verify-after-write`; use peer levels 1/5/19/22
with `-T1`, `--ultra` at 22 and separately timed `-t`.
The verified-create wall metric is native create with verification,
or the sum of peer create and explicit verification process wall
times. Full restore is another independent process for each lane.
All input identities match the earlier source receipts. Three
rotated/reversed repetitions per source and lane yield **216 exact
archives and restorations**; all native archives pass the separate
Python reader. All three archives within each lane are byte-identical.

The [compact numerical and hash receipts](../benchmarks/data/cpu-native-peer-dec05.json)
retain every lane and all three wall samples, including the low-effort
and adverse controls. The following table selects the smallest
complete native archive and smallest standalone Zstd frame per source
(ties use the lower median verified-create wall time). The table gives
actual sizes and median whole-process times on the development host,
not physical Windows, disk or RAM-only codec timing.

| Source | Native effort / bytes | Zstd effort / bytes | Verified create ms, native / Zstd | Restore ms, native / Zstd |
| --- | ---: | ---: | ---: | ---: |
| Globe integer | 9 / 767,391 | 22 / 1,157,264 | 922 / 2,085 | 162 / 37 |
| Household float64 | 9 / 1,206,082 | 22 / 2,047,214 | 2,015 / 10,136 | 159 / 48 |
| Air-quality CSV | 9 / 305,767 | 22 / 608,153 | 577 / 4,325 | 145 / 24 |
| Bike-hour CSV | 9 / 108,613 | 22 / 193,879 | 302 / 460 | 116 / 17 |
| 2023a GeoJSON | 9 / 270,670 | 22 / 299,249 | 457 / 1,746 | 121 / 20 |
| Battery JSON | 9 / 16,816 | 19 / 31,758 | 200 / 239 | 106 / 17 |
| San Francisco JSON | 1 / 15,903 | 19 / 31,751 | 125 / 217 | 111 / 16 |
| Project TAR | 9 / 200,350 | 22 / 180,631 | 223 / 407 | 109 / 17 |
| Opaque control | 1 / 16,777,341 | 22 / 16,777,613 | 176 / 3,340 | 124 / 29 |
| SQLite C excerpt | 9 / 1,862,919 | 22 / 1,590,285 | 1,076 / 4,028 | 123 / 33 |
| Kennedy workbook | 9 / 106,688 | 22 / 64,818 | 216 / 786 | 117 / 17 |
| World192 prose | 9 / 535,408 | 19 / 503,859 | 459 / 1,006 | 122 / 16 |

All seven structured inputs are **9.6–49.9% smaller** than their
strongest measured Zstd lane and **16.4–86.7% lower** in verified-create
median wall time. Six of their seven corresponding create ranges are
disjoint in the favorable direction; Battery overlaps. Practical level
one alone beats the peer's strongest size lane on six of those seven.
Retain the San Francisco level-nine result (15,947 bytes, 44 larger
than level one), the four general/workbook size losses and the negligible
opaque-control size difference. The earlier explicit portfolio, not
this practical profile, targets the general-data maximum-size goal.

Every level-one Zstd create/verify lane is quicker than its native
level-one counterpart in these wall measurements. Every selected
native full restore is slower than its selected peer (3.3–7.5 times
the peer median wall time). Process startup under Wine and the
independent transform/CRC costs are not separated in those observations.
Do not claim the practical mode is generally faster, universally
smaller or native Windows-qualified. The next performance target is
unique structured recovery and lower-effort creation, while preserving
the exact size winners and default behavior. The separately measured
[complete Canterbury comparison](alternate-ordinary-codec-research.md#complete-fixed-canterbury-holdout)
covers additional general and small-file outcomes.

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

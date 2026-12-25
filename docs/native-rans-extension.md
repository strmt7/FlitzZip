# Compact Entropy Extension Design

This preserves the historical design for a Neutron-only GPU rANS candidate,
which originally proposed native block kind 14 (`GpuRans`) and archive version
12. **Those proposed identifiers are superseded, not available or assigned.**
Production already assigns kinds 14, 15 and 16 to `CpuStructured`, `CpuLzma2`
and `CpuPpmd` with minimum archive versions 12, 13 and 14 respectively. No
new identifier is reserved by this document. The current [native format
contract](native-flzip-format.md) describes the actual production formats.

The private CPU encoder uses the same admitted integer payload grammar as the
existing private GPU encoder, against a caller-supplied complete-frame
incumbent and separate readback workspace. It does not activate a writer,
assign a wire kind/version or provide an automatic CPU fallback. A future
protocol decision must preserve every existing meaning and pass reader,
writer, composition, CRC, resource, CPU/device-byte parity and adoption gates.

The extension replaces a fixed-size Huffman lookup with sparse integer models.
Whether that reduces a complete archive depends on its models, segment states,
offsets and payload. Adoption requires representative size evidence in addition
to independent correctness. Numeric efforts 1–9 retain their current behavior;
CPU reference or private qualification code must not become an automatic Neutron compression fallback.

## Payload

The containing descriptor supplies the decoded length `N`, which must be
nonzero and at most 16 MiB. Unused fill metadata is zero. A production plain
payload must be strictly smaller than `N`.

| Field | Representation and admission |
| --- | --- |
| Precision | u8, 8 through 16 |
| Context bits | u8, 0 through 8 |
| Segment shift | u8, 8 through 12; segments contain at most 256 through 4,096 decoded bytes respectively |
| Model count minus one | u8; count at most `2^context_bits` |
| Model row | Strictly increasing context id u8, then alphabet size minus one u8 |
| Singleton row | One symbol u8; frequency is implicitly `2^precision` |
| Other rows | Strictly increasing symbol u8 and positive frequency u16 LE pairs, summing exactly to `2^precision` |
| Segment offsets | `ceil(N / 2^segment_shift) + 1` u32 LE offsets relative to the stream region |
| Segment stream | Initial state u32 LE, followed by byte-aligned renormalization bytes |

Context zero must exist. The context is the high `context_bits` of the previous
decoded byte in the same segment; each segment starts with previous byte zero.
Zero context bits selects one unconditional model. Unused model rows are legal;
duplicate, out-of-range or missing actually used contexts are errors. There is
no missing-model fallback.

Use integer rANS with lower bound `L = 2^23` and states in `[L, 2^31)`.
Encoding visits symbols in reverse. Positive frequencies and the admitted
precision imply at most two byte emissions or reads per symbol; both directions
enforce that bound. A decoder produces exactly its declared segment length,
consumes every stream byte and finishes at state `L`. Singleton frequency
65,536 uses the implicit representation and is never narrowed into u16.

Offsets start at zero, end at the full stream extent, and describe dense,
disjoint streams. Each stream contains between four and
`2 * decoded_segment_length + 4` bytes. Prove fixed headers, models, offsets
and minimum state extents before allocation or pointer formation. Keep the
archive's independent decoded-data CRC: a mutated model can describe different
valid data, so entropy admission cannot replace data-integrity checks.

The writer normalizes integer counts by water filling with a one-frequency
floor and largest remainders, resolving equal remainders by ascending symbol.
Readers validate positive distributions and exact sums; they do not reconstruct
the writer's histogram or assume its particular normalization procedure.

## Historical proposed compatibility and composition (not a current protocol)

Versions 1–11, their signatures, layouts and reserved bytes remain unchanged.
Version 12 requires an updated reader. A losing candidate retains the previous
winner and its existing minimum version; updating the application does not
gratuitously upgrade archive bytes.

One shared bounded version-admission contract must examine actual encoded
blocks and their fixed composition headers. The writer computes the maximum
while it owns each chunk's payload and carries that value into the final
index and footer. Inspecting outer descriptors alone is insufficient.

Kind 14 may be a direct block or a plain child of compound, byte-plane and
byte-plane-context frames. Existing closed stage sets expand only for this
plain kind; recursive compositions remain forbidden. Their existing header
layouts and zero reserved bytes remain unchanged. Compound headers identify
both stages even before the original payload has been recovered.

Before any decode dispatch or extraction publication, the reader checks every
advertised kind against the actual archive version. It rejects kind 14 inside
a version-1–11 frame, including an inner stage. Compound secondary decoding is
bounded, and the recovered original payload receives its own admission. All
existing intermediate-size, density, fill and extent checks remain mandatory.

## GPU execution and model reuse

Compression and required-GPU decoding execute through HIP. Host integer model
construction may coordinate device counts, consistent with the existing
entropy control plane. Portable CPU decoding is an independent reader, never
a compression substitute or evidence of device execution.

Each work item owns a bounded independent segment. No device-wide dependency
chain, global polling, cross-block synchronization or divergent barrier is
allowed. Buffers, streams and retained winners stay owned through actual
completion, including cancellation, failed copies, launches and host exceptions.
Failed completion must never be reported as successful cleanup or reuse.

Bound source scanning separately from entropy segments. Accumulate disjoint
source-tile ranges into one initially zero histogram and observe completion
between dispatches. Tile offsets refer to the complete source: a dispatch boundary
does not reset the previous byte. Reject empty, overlapping or out-of-range work
at the owning boundary. Publish reusable statistics only after every range has
completed and passed admission. Cancellation discards partial statistics; it
must not cache a successful source identity or release an in-flight allocation.
The dispatch bound does not reduce the supported decoded block size.

Build one full previous-byte transition histogram per admitted block, then
derive candidate contexts using those exact counts and the immutable source's
segment-boundary bytes. Counts alone cannot identify the predecessor changes at
particular segment boundaries. Avoid rebuilding a complete source histogram for
every precision and context option; its performance benefit remains a hypothesis
until measured. A bounded context-bucket implementation uses limited shared
storage and one full output histogram, rather than a dense histogram for every
segment in an entire file. Charge all histograms, models, trial streams, offsets
and retained winners to the existing resource-admission mechanisms. Do not
assume a device wave size, installation path or available VRAM.

### Exact model reuse

Let `T[p,s]` count source symbol `s` after previous byte `p`, with previous byte
zero for the first source byte. For one segment shift, copy this immutable table
into scratch storage. At each subsequent segment start, subtract that sample
from its actual predecessor row and add it to row zero. A predecessor already
equal to zero needs no change. Never correct the first source byte again.

Only after correction, merge predecessor rows sharing the selected high context
bits. Equivalently, for context `c`, let `B[c,s]` count segment-start samples whose
original predecessor maps to `c`. Then the candidate counts are
`H[c,s] = sum(T[p,s] for p in c) - B[c,s] + (sum(B[*,s]) if c == 0 else 0)`.
These are exact integer identities, not estimates or classifier predictions.

Unconditional counts (`context_bits == 0`) are independent of the segment shift:
all predecessor rows merge into context zero and the corrections cancel. Reuse
that model across shifts at a fixed precision. More generally, counts do not
depend on precision. Reuse the same corrected counts while constructing the
admitted precisions; normalize separately for each distinct distribution and
precision. This never authorizes reuse of encoded segment streams across shifts,
whose state resets, offsets and tails differ.

Keep one immutable base table, disposable correction storage and bounded reusable
projection storage. Subtraction requires an existing count; reject underflow or
mass overflow and discard faulted scratch before reuse. Unobserved contexts must
remain absent, including when a boundary correction removes their last sample.
Reuse is bound to exact input bytes and the stage that produced them. A different
transform output requires fresh statistics even when its length is unchanged.
All source and table owners survive actual stream completion. Independent direct
counting must challenge every context width and shift, zero predecessors, segment
tails and disappearing contexts. Omitted-work and deliberately incorrect
corrections must fail that same oracle before this path can be adopted.

### Model-to-stream integration

Keep normalization, cumulative-model construction and entropy coding as distinct
bounded operations with explicit status and extent admission. A valid nonempty
row must produce a monotonic cumulative distribution starting at zero and ending
at exactly `2^precision`. Empty rows remain absent. An upstream failure must not
publish a usable model, and singleton mass 65,536 remains a full-width integer
until its implicit wire representation is serialized.

Qualification must connect actual device outputs: normalization consumes the GPU
counts, model construction consumes the GPU frequencies, encoding consumes those
models, and decoding consumes the encoder's actual workspace and returned extents.
CPU-built models and streams are comparison oracles, never substitute inputs for
that integrated proof. Compare the complete serialized payload, including sparse
rows, offsets and states, against an independent encoder. Also compare raw
transition counts directly: a singleton's normalized model could otherwise hide
an incorrect histogram mass. Use safe omitted-work and arithmetic controls to
establish that these observations detect failures at the intended stage.

### Candidate size admission

For `S` segments, a plain frame needs at least `11 + 8*S` bytes. This counts
the four-byte fixed header, the smallest three-byte model, `S + 1` offsets
and one four-byte state per segment. Once models are built, replace the
minimum model extent with the exact serialized extent. While streams are
assembled, count the complete streams already produced and reserve four
bytes for every remaining segment.

Compare that lower bound against the current winner's complete block size.
Charge any compound header or byte-plane context table before admitting its
child trials. Use checked arithmetic and reject a trial when its lower bound
reaches the available budget. A trial that survives the bound must still
finish and beat the previous winner after all framing is counted. Equal sizes
retain the previous representation and its minimum archive version.

### Bounded candidate search

The private `RansEncoder::encode_best` operation searches an explicit set of at
most 405 candidates, covering the full legal precision/context/segment-shift
matrix. Candidate storage remains borrowed, live and immutable throughout the
call, including checkpoints. Validate every option before starting device work.

Evaluate the first requested candidate before grouping the remaining trials by
their reusable statistics and model identity. This establishes an initial size
bound while avoiding repeated normalization when unconditional models share a
precision across segment shifts. The result must equal the smallest complete
frame in the requested set; equal sizes retain the earliest requested index.
Execution order must not change that priority. An earlier requested candidate
evaluated later may therefore tie a provisional winner, while still remaining
strictly below the caller's original incumbent budget.

Exact duplicate precision/context/segment-shift triples share one device trial.
Compact the bounded schedule before execution, retaining the earliest requested
representative, including repetitions of the seed. Every supplied option must
still pass validation. This removes redundant encoding without changing the
possible payloads or winner priority; it needs no additional scheduling allocation.
Checkpoints observe executed trials rather than a promised count of proposals.
Independent fixed-input controls compare complete payloads, requested winner
indices, kernel launches and transfer bytes with explicitly unique cohorts.

Use `rans_encode_search_workspace_requirements` before constructing the owner
for this operation. Its host estimate includes bounded ordering storage and two
simultaneous candidate frames during replacement; device storage is shared with
the single-trial encoder. Charge other retained winners and borrowed source
owners separately. Errors and cancellation discard the partial search result
and propagate through the existing HIP owner, with no CPU retry.

This operation returns private frames. It does not register an archive kind,
enable the product writer or replace the adoption criteria below. Fixed-input
kernel-call counts can qualify avoided device work; they do not establish a
throughput improvement or representative compression advantage.

## Production integration boundaries

Integrate through the existing archive and HIP owners rather than retaining a
second product codec copied from the development probes.

| Boundary | Integration contract |
| --- | --- |
| `core/archive_block_types.hpp`, `core/archive_index.*` | Register the new plain kind and readable version together. Preserve the existing descriptor-only minimum and unknown-kind rejection. |
| `core/archive_block_version.hpp`, `core/archive.cpp` | Reuse payload-aware writer minima and fixed-header reader preflight for every advertised child. Keep recovered compound payload admission separate from its outer header. |
| `core/archive_blocks.cpp` | Connect the independent portable decoder through normal bounded decode ownership; it must not become a Neutron encoder or required-HIP retry. |
| `gpu/hip_kernel_api.*`, `gpu/hip_kernel_module.cpp` | Advance the private ABI/export, layout checks, component binding and complete device-entry validation together. Admit the checksum-bound module before exposing any new kernel. |
| `gpu/hip_codec.cpp`, `gpu/hip_crc.cpp` | Share synchronous borrowed device windows between materialization, inverse transforms and CRC. Keep model, descriptor, status and source owners alive through their actual completion. |
| `core/host_memory_budget.*`, GPU reservations | Account for models, corrected counts, offsets, retained streams and simultaneous decoder workers as well as payload buffers. A generous payload allowance alone is not a workspace proof. |

Statistics belong to an immutable stage's owner. A reusable allocation address
and equal byte count do not identify its contents: a transform can overwrite
the same window for a different width or plane. Reuse statistics only while the
matching source and stage remain immutable and owned. Recompute them after a
stage replacement, including replacements with the same size.

Before joining the entropy path, make decode observation and device consumption
coherent. Kernel/transfer counters must be usable without requesting elapsed
times; disabled timing must remain distinguishable from a measured zero. Apply
that policy to all decode dispatch helpers, including dictionary and sparse
materialization, rather than only the new rANS kernel.

Composed CRC verification must consume final decoded device bytes directly.
Byte-plane frames can pass their materialized device window through the inverse
transform and then CRC, without copying the final payload to host memory.
Compound frames still require admission of the recovered original encoding;
retain that bounded intermediate until its actual consumer completes. Do not
replace admission with an unchecked device pointer or CPU checksum. Plain blocks
inside a mixed chunk should reuse the existing plain CRC path. Combine each
block's CRC in original decoded order.

Qualify these boundaries in coherent steps: observation and lifetime contracts,
shared composed decode/CRC, sparse entropy admission and readers, then the
Neutron-only writer portfolio and version propagation. Use independent framed
bytes, CRC oracles, malformed-stage rejection, cleanup/reuse controls and actual
device dispatch. Challenge transfer-counter assertions with the preceding
implementation. Correctness fixtures and exact transfer counts do not establish
throughput or representative compression gains; the adoption criteria below
remain required.

### Sparse reader component

The canonical [sparse reader](../src/core/rans_block.hpp) supplies the admitted
payload view, model preparation and independent CPU decoding component.
`GpuRansBlockView` retains immutable borrowed bytes and validates canonical
model mass, complete offset coverage and per-segment stream bounds before
exposing a usable view. Callers obtain the exact model workspace word count,
charge that storage to their operation budget and retain it through consumption.
Successful preparation and decoding allocate no internal buffers.

The model workspace contains a context-indexed table of workspace-relative row
offsets followed by full-width 257-entry cumulative distributions. Missing contexts retain offset zero; they
are rejected when used, rather than replaced by another model. Singleton mass
65,536 remains representable. Only the used scratch extent must be disjoint from
the immutable payload and decoded output, so callers can reuse an otherwise
unused allocation tail. Decode errors may modify scratch/output; independent
decoded CRC and publication admission remain mandatory.
Payload and decoded output are also disjoint.

Native tests retain fixed independent payloads, all-option singleton invariants,
model/state/extent rejection and live-alias/recovery guards. Retained differential
and isolated final-state-omission controls qualify their actual source identities.
The component does not yet change public archive admission. Integrated GPU
model/stream production, resource accounting, archive reader dispatch and a direct
malformed-input fuzz entry still require integration before public kind/version
support. At the time of this original proposal, Neutron compression was GPU-only. The later private CPU encoder remains a qualification component, not a production fallback.

### Private device reader component

The [HIP segment decoder](../src/gpu/hip_rans.hip.cpp) consumes the admitted
view's full-width cumulative models and bounded stream plans. Each lane owns
one independent segment of at most 4,096 symbols, with bounded binary search
and at most two renormalization reads per symbol. No barrier, polling loop or
cross-lane dependency exists. Every active segment receives an explicit status;
success requires exact stream consumption and terminal state `L`. Partial output
and successful entropy decoding alone never authorize archive publication.

The checksum-bound private module uses the versioned POD table declared in
`HipKernelApi`. Its export, table size, component binder and complete device-entry
admission change together.
Existing kernel entrypoints remain bound. The build rejects an undefined, empty
or relative object output before generating its compiler command, and the device
coverage inventory must contain every canonical HIP compilation input.

Native correctness cases pass exact independently specified payload bytes through
the real admitted module, including all precision/context/segment-width options,
full-width singleton mass, missing models, malformed states and streams, invalid
plans, inactive lanes, complete allocation guards and immediate valid reuse.
These tests pass host-admitted models to the device reader; they do not establish
an integrated GPU model producer or a measured size or speed improvement.
The [host reader](../src/gpu/hip_rans.hpp) now owns one charged scratch allocation
for models, reusable plans and statuses. It borrows exact disjoint resident
windows, accepts caller-accounted host model storage, and processes at most 128
independent segments per dispatch. This scheduling bound preserves the full
supported block size. Statuses are reset before reuse; callbacks observe only
completed batches. Normal release is checked, and exceptions propagate after an
attempted stream drain. No CPU decode or fallback occurs in this component.

Copies use the codec's per-thread stream and synchronous `hipMemcpyWithStream`;
dispatch completion precedes status inspection, checkpoints and release. These
contracts follow AMD's [memory API](https://rocm.docs.amd.com/projects/HIP/en/docs-10.1.0/reference/hip_runtime_api/modules/memory_management.html)
and [stream API](https://rocm.docs.amd.com/projects/HIP/en/docs-10.1.0/reference/hip_runtime_api/modules/stream_management.html).
The caller keeps decoded storage alive through the existing device CRC consumer.
Archive worker/resource admission, publication and malformed-input fuzz integration
remain required before opening public kind/version admission.

The private statistics component uses the canonical block limit, one full
previous-byte table, disposable segment-start removals and a projected table.
It retains the prototype's 16 KiB shared context buckets and limits a dispatch to
16 source tiles of 4 KiB. Tile predecessors are read at absolute source offsets;
dispatch boundaries do not reset context. Projection checks subtraction and
bounded mass before writing each output count. Per-batch statuses remain
non-success until the corresponding work completes. These kernels and their
independent raw-count controls require current-device qualification.

The private [statistics operation](../src/gpu/hip_rans_statistics.hpp) borrows
one immutable resident source and owns one charged allocation for base counts,
boundary corrections, projected counts and reusable statuses. It counts the
source once, reuses completed corrections across context choices, and reuses
an identical completed projection without repeating device work. Device views
expire at the next projection, closure or destruction. Checkpoints observe
completed work. Failed admitted work or cancellation invalidates both caches;
option rejection leaves completed caches intact. A failed stream drain prohibits
reuse. Checked closure retains the reservation until the allocation
has actually been freed. Host workspace and source storage remain caller charges.

These statistics are not admitted normalized models. The connected GPU model
consumer must validate row masses and their complete source sum before encoding.
The owning production writer, runtime failure injection and public archive
integration remain separate work. Neither cache reuse nor fixed-fixture
correctness establishes a compression-size or measured speed improvement.

### Private GPU model and stream components

The [model kernels](../src/gpu/hip_rans_models.hip.cpp) prepare positive symbols
in count/symbol order once per context, independently of precision. Normalization
uses exact integer water filling, a one-frequency floor and largest remainders
with ascending-symbol ties. It independently recounts each row's raw mass and
alphabet and validates its complete sorted positive permutation. Empty contexts
remain absent. Before model use, the owner must admit the complete source sum
and context-zero presence through the [row contract](../src/gpu/rans_model_plan.hpp).
Valid per-row upper bounds alone cannot establish that all source work finished.

CDF construction verifies exact normalized mass and alphabet before publication.
Its full-width context offsets and 257-word cumulative rows preserve singleton
mass 65,536. Missing row offsets and their unused storage are deterministic zero.
Every model block has 256 participating lanes and uniform barrier admission;
neither a wave size nor cross-block progress is assumed.

The [encoder](../src/gpu/hip_rans_encode.hip.cpp) visits each independent source
segment backwards and writes renormalization bytes backwards into its derived
slot, followed by the little-endian initial decoder state. Work is bounded to
128 segments per dispatch, at most 4,096 source bytes per segment and at most two
emissions per symbol. A floor reciprocal supplies the quotient with a checked
single correction; frequency one uses its exact identity. Invalid intervals,
quotients and states cannot authorize a completed stream.

Dense compaction checks each completed result's source slot, adjacent output
offsets and global endpoints before copying. Partial output remains unpublished
until all batches complete and pass admission. Source, models, stream storage
and metadata must remain immutable and owned through every consumer.

The connected correctness path consumes actual GPU counts, GPU-generated models
and GPU streams, then checks device and independent portable decoding. Test-only
host work frames the sparse metadata and offsets; it does not normalize or encode
symbols. These component controls do not replace the production operation's
aggregate resource accounting, cancellation and runtime failure controls, decoded
CRC, archive/composition/version admission, fuzzing or representative adoption.
The application still does not emit the proposed kind or archive version.

The private [host encoder](../src/gpu/hip_rans_encoder.hpp) owns the statistics
operation and one aggregate-reserved arena for models, stream slots, results,
offsets and compacted output. Its allocation-free workspace plan includes host
metadata and one returned payload; callers separately charge the immutable
resident source, retained winners, workers and allocator bookkeeping. Packed
metadata remains aligned after odd byte extents. Checked closure retains each
reservation until its allocation has been freed.

The operation reuses source statistics and prepared symbol order across
precision choices. Unconditional models also remain reusable across segment
shifts. Before framing, it admits complete source mass and each serialized
distribution's alphabet, positive frequencies and exact mass. Host code emits
only sparse models and offset metadata around actual GPU stream bytes.

Trials compare the full header, models, offsets and minimum remaining states
against the caller's exclusive budget. Completed stream batches refine this
bound; a proven loss stops before later batches and compaction. Losses and ties
return no candidate, leaving the caller's previous owning payload untouched.
Successful private payloads own their returned storage. Cancellation observes
completed work, invalidates prepared models and drains the stream before reuse;
a failed drain prohibits reuse. This owner does not yet connect the candidate
to public archive/version/composition admission or the Neutron portfolio, and
does not replace the remaining runtime-failure and adoption qualification.

The fixed GPU normalization expectations are reproducible without ignored local
experiments. Run `python tools/rans_model_oracle.py` to check their complete
header against exact rational quotas, or `python tools/rans_model_oracle.py --emit`
to emit a candidate header for review. Neither command modifies the tracked
expectations. The offline contract compares a separate simultaneous integer
water-filling formulation and exercises mass, symbol and remainder-tie corruption.
It selects automatically for changes to the oracle or compiled golden header.
An expected-value change requires mathematical review; regenerating data to
accommodate a failing GPU result is not validation. These checks neither execute
GPU kernels nor replace the required-HIP consumers of changed compiled fixtures.

## Adoption criteria

The isolated reference, independent public-domain
[rANS oracle](https://github.com/rygorous/ryg_rans/tree/c9d162d996fd600315af9ae8eb89d832576cb32d)
and HIP prototype are development evidence, not a released format implementation
or proof of a compression advantage. Keep exact source, tool, input and output
identities with their local records.

Before production adoption:

1. Qualify independent encoding and decoding across admitted precisions, context
   families, segment tails and singleton models. Exercise malformed tables,
   offsets and states, maximum bounds, cancellation, failure cleanup and reuse.
   Prove dispatch with exact oracle output and deliberately omitted-work controls.
2. Independently construct direct and every admitted inner-stage archive frame.
   Reject downgraded versions before dispatch or publication; preserve old archive
   readback and numeric-effort behavior.
3. Run normal provenance, complexity, scanner and affected correctness gates.
   HIP-host static analysis does not constitute device-kernel validation.
4. When benchmark execution is authorized, use the existing licensed RAM-only
   corpus controller and independent held-out workload classes. Count every
   model, stream, frame and archive byte, retain losses, and verify original bytes.
   Ties retain the preceding winner. Qualify comparative speed separately.

Revise or reject the design if its complete costs do not justify adoption.
Design approval grants no new runtime dependency, scanner disposition, change
to numeric efforts or permission to publish a release.

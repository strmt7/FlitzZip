# Work package implementation and acceptance criteria

Read the criteria for each affected package alongside the current milestone,
execution order and release blockers in the [implementation plan](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md).
Candidate review covers every applicable package.

## Q01 And U01 — Candidate Review And User Experience

1. Map the complete patch to production contracts: detection/formats, publication
   and overwrite, CPU/HIP ownership, cancellation/scheduling, settings, GUI state,
   installer and runtime loading. Separate confirmed defects, untested behavior,
   retained incidents and optimization hypotheses.
2. Batch meaningful boundary tests before coverage recollection. Use independent
   bytes/readers, original-source failures or isolated mutations where needed.
   Assert success, rejection, partial progress, first-error preservation, cleanup
   and immediate reuse. Inspect sibling adapters, not just the observed format.
3. Reconcile zero-hit lines and unmeasured sources by actual component. Keep CPU,
   HIP host, GUI, tooling and device scopes separate. Repair missing critical tests
   and invalid collection; review lower-risk gaps with concrete evidence. Never
   fabricate hits, remove defensive code or suppress paths for a percentage.
4. Review large modules by ownership and responsibility. Share common mechanisms
   and remove proven orphans; preserve format-specific contracts and write batching.
   Do not split files mechanically to satisfy a metric.
5. Preserve external settings keys, unknown fields and append-only historical
   fixtures under the [persistence contract](persistence-and-upgrades.md).
   Test migration, failed writes, recovery and supported skipped-version paths.
   Do not promise compatibility with unknown future implementations.
6. Check capability/settings gates, queues, create/extract/verify, cancellation and
   persistence. Announce necessary GUI testing and review every capture; never
   build or package while that GUI owns outputs.
7. Keep README and user guides task-oriented, with developer material linked from
   the [developer guide](README.md). Review affected charts' units,
   bounds/error bars, legends, data and source identities. Old plots and golden
   renderer fixtures are not new measurements. Preserve canonical branding.

## C01 — Complete-Size Effort Contracts

Inventory each advertised writer's effort mapping, partition policy, resource
budget, candidate order and tie rule. Distinguish block savings from complete
framing, dictionaries, indexes and composition. Retain a lower effort's winning
representation wherever identical format/resource constraints permit it. Do not
pad output, degrade lower efforts or promise inverse-linear size on arbitrary data.
Keep Neutron outside numeric progression.

Existing native fixed-fixture regressions independently count complete framing,
restore bytes and detect discarded lower-effort winners. They cover recorded
block/worker policies, not all compatibility writers. Extend the deterministic
matrix for an uncovered advertised contract or actual regression: empty/tiny,
repeated, mixed and already-compressed data. Trace lost candidates, framing and
accounting separately. Reuse work only with matching source, parameters, dictionary
and decode contract; preserve bounds, cancellation and deterministic ties.
Representative size and speed effectiveness remain N02 work.

## C02 — CPU Codec And Streaming Efficiency

Use the registry and codec inventory to review every enabled reader and writer,
including method-specific decoders. Do not add writers to extract-only formats.
Record ownership, copies, allocations, retained capacity, checksum passes and
publication/finish requirements for each selected mechanism.

Native candidate ownership, shared Gzip/Bzip2/Zstandard/XZ/Lzip windows,
TAR/CPIO/ZIP boundaries and stored/native-library cancellation have scoped repairs.
Review remaining mechanisms against concrete hypotheses; an extra copy or large
file alone does not establish a defect or end-to-end loss. Preserve batching and
pinned source ownership. The LZMA dictionary-to-output path needs particular care
before changing batching/termination. LZ4 already has a direct-buffer lane.

RPM preparation now has original-source reproducers across all five supported
payload routes: independent byte-validity controls pass while metadata, staging
and decoded-window cancellation fail before repair. Separate regressions also
reproduce missing final entry notifications in TAR/CPIO and their RPM consumer.
The repair preserves buffer sizes, decoder finish checks and private cleanup;
its complete affected cohort passes in Debug and Release. The first partial-window
observation required correction from cached directory sizes to fresh active-file
handle sizes. Retain those failed observations and their independent Windows
control rather than treating them as production failures. Scope-specific coverage
review and final candidate qualification remain separate requirements.

RPM restoration now reads stored CPIO directly from its package offsets.
Gzip, Bzip2, XZ and Zstandard read the package range into one private
decoded CPIO file before extraction. Filesystem traces count private files
for equivalent inputs, and fixtures exercise cancellation and exact retry.

Before package generation, reconcile preparation, bounded payload work, final
validation and completion notifications against the format registry in one
remaining-consumer inventory. Batch any demonstrated sibling defects and their
tests; do not restart already qualified mechanisms without new evidence.

The portable correctness cohort reproduced `.Z` byte differences at the first
width increase and checked both directions against GNU gzip and ncompress. The
repair covers standard packing and dictionary reset plus explicit recovery for
historical streams with two valid interpretations. XAR TOC and payload validation
use bounded windows with cancellation. XAR and `.Z` publication checkpoints have
original-failure and retry controls.

Check the candidate's capabilities with `formats --json` and `identify --json`.
Both report the operation registry used by the CLI and desktop. Exercise each
changed route against the [CLI capability and report contracts](../cli.md#check-readiness-and-inspect-archives).

Native FLZIP metadata reads use bounded windows. The TAR, CPIO, AR/DEB, RPM,
XAR, ISO, 7z and standalone stream tests use independent producers or readers
to distinguish framing, logical counts, available checksums and byte identity.
The shared Gzip and Bzip2 readers validate consecutive members for standalone
streams and wrapped containers. RPM inspection and verification use pinned
package ranges for every supported payload encoding. Qualify the current
Windows CLI, desktop, CNG provider, format matrix and coverage consumers
against the candidate.
[Archive workflow roadmap](archive-workflow-roadmap.md)

Validate with independent readers and deterministic work/ownership controls:
split boundaries, empty/truncated data, output capacity, allocation failure,
cancellation, finish validation and reuse. Review instruction-set admission
independently from codec policy. No machine-specific global flags or crash-based
dispatch. A work-count reduction is not a measured speedup.

## Approved Entropy Extension

The [compact rANS design](../native-rans-extension.md) preserves the historical
Neutron-only proposal of version 12 and kind 14. Those identifiers are
superseded, not reserved or assigned to rANS: the production kind 14 is
`CpuStructured`, kind 15 is `CpuLzma2`, and kind 16 is `CpuPpmd`, with
minimum archive versions 12, 13 and 14 respectively. The current
[native format contract](../native-flzip-format.md) and
[capability matrix](../archive-format-support.md#current-product-matrix)
describe the supported versions 1–18. **Public rANS archive admission and
emission remain inactive.** Preserve every existing version and wire meaning,
including efforts 1–9. Private qualification is not integrated archive or
representative adoption qualification.

### N01 — Integrated Correctness Before Adoption

| Batch | Boundary and next work | Required acceptance |
| --- | --- | --- |
| N01-A | Preserve qualified private HIP ABI/module admission and bounded segment decoder | Independent frames, real device dispatch, byte/CRC equality, missing/incompatible module rejection and lifetime/cancellation recovery |
| N01-B | Preserve transition statistics, context projection and immutable counts across precision trials | Exact counts/resets, dispatch tails, disappearing contexts, overflow/underflow and corrupted correction rejection |
| N01-C | Qualify connected GPU model normalization/construction/encoding and bounded host ownership | Exact model mass including singleton 65,536, deterministic ties/order, stream bounds, independent decode and failed-stage reuse |
| N01-D | Integrate archive/version/composition readers, resource admission and materialization after current component acceptance | All existing versions 1–18 and wire meanings unchanged; any future rANS identifier requires a separate approved protocol decision; inner kind/version checks; complete workspace accounting, readback and required parser/fuzz qualification |
| N01-E | Integrate Neutron portfolio, lower bounds and winner ownership after reader qualification | Count all framing/model bytes; losing/tied trials preserve winner/version; numeric efforts unchanged; emission held pending N02 |

Use canonical admitted payload/model views, not a second product parser. Preserve
allocation/copy/submit/completion/release fault controls, child-attempt terminal
state, bounded dispatch and rejection of partial statistics after cancellation.
Do not reset predecessors at dispatch boundaries. Propagate minimum versions
through recovered inner stages. N01-D's security/fuzz consumers remain with their
separate owner; private success cannot waive them.

### N02 — Representative Effectiveness And Research

Resume only when measurement is permitted and candidate correctness qualifies.
Retain the [benchmark index](../benchmarks/README.md) and
[public-corpus study](../neutron-public-corpus-benchmark.md) with actual source,
workload, losses and limits. Neither establishes universal size superiority or
comparative GPU speedup.

Evaluate content-derived static byte-context partitions first, then bounded
integer prediction and explicit match/residual modelling. Use retained
[candidate research](../neutron-star-mode-research.md#deterministic-model-candidates)
before another broad crawl. Consider GPU-suitable dictionary search, parsing,
batched entropy work and lossless model-data representations. New runtime
dependencies or additional public format assignments require reviewed approval.

Use licensed independent workload classes, held-out files and RAM-only transport.
Count all archive, model, dictionary and framing bytes; independently restore
every result. Compare equal efforts and actual HIP execution. Separate complete
size, descriptive timing and controlled CPU/GPU comparisons; include losses.
A learned classifier may order trials but cannot discard a competitive candidate
in a minimum-size mode without a proven bound. Count training/inference and
decoder/model costs. Lossy quantization is not a lossless archive technique.
Transfer Neutron work to numeric efforts only after proving both smaller complete
output and faster execution under relevant supported policies.

## B00, B01, B02 And B03 — Build And Observation Contracts

| ID | Preserved qualification | Reopen only for |
| --- | --- | --- |
| B00 | Resolver retains child status and both streams; nonzero, malformed, unavailable and deadline controls | Changed resolver/toolchain consumers or new failure; original hosted failure cause remains unconfirmed |
| B01 | Generated probes preserve unchanged bytes/metadata and rebuild changed dependencies | Changed generation inputs or unnecessary work; no unverified compiled cache or unmeasured speed claim |
| B02 | Counters-only mode propagates through host/HIP ownership and output consumers without optional event/query clocks | Changed consumers, timing-state errors, completion/cleanup failures or new counter mismatch |
| B03 | Executable-bound receipts, full/component admission, CMake declaration contracts, stale/mismatched rejection and current HIP recovery | Changed build/receipt/execution consumers, changed executable declarations or a new artifact mismatch |

Preserve not-requested, measured and incomplete timing states. Failed completion
counts no completed launch; failed elapsed query retains actual work and
unavailable timing. Fixed clocks and throwing optional event/query providers
qualify counters-only behavior without performance calculations. Keep deadlines,
completion waits, checked cleanup and real device admission. Default measured
consumers remain registered and deferred when prohibited.

## D01, R01 And T01 — Dependencies, Analysis And Portable Tools

- **D01:** review runtimes, build tools, Actions and agent providers as separate
  graphs at useful dependency boundaries. Capture official metadata, constraints,
  provenance and licenses once per graph. Upgrade compatible pins after fresh/update
  installed-consumer and recovery tests. Empty Dependabot results do not establish
  freshness. Vulnerability work stays with the separate security owner this round.
- **R01:** preserve source/analyzer acceptance and the exact governance baseline.
  The last retained DeepSource state was quota exhaustion; current eligibility
  was not rechecked here. On an actual provider/owner update, use the canonical
  paginated inventory, reconcile counts and bind exact source/run/configuration.
  No support request, payment, account move or analyzer reduction is authorized.
- **T01:** use canonical launchers for mandatory Caveman, actual CocoIndex queries
  and admitted Crawl4AI extraction. Preserve failures, receipts and checkout/provider
  binding. Refresh indexes when navigation needs them; distinguish site refusals
  from provider defects. Do not replace another task's registration or repeatedly
  reinstall a qualified provider.
- **Harness ownership:** preserve correctness roles, complete CTest role admission
  and default measurement registration. Retain controls proving correctness-only
  execution cannot start benchmarks. Bound owned children, pipes, output and cleanup;
  leave unrelated host work untouched.

Native test freshness is now part of the existing receipt and execution mechanism:
CMake declares executable targets, version-two receipts bind default-built outputs,
and component/full drivers request exact artifact admission before execution.
Real-file tests cover stale/missing artifacts, target/path/configuration mismatch,
excluded outputs, historical-receipt migration and both Windows PowerShell hosts.
The CMake correctness contract verifies nested declarations, target/directory
exclusions and actual tiny-build outputs without launching fixtures. Preserve
tests-disabled build roles, incremental reuse after migration, default measurement
registration and current full/component consumers. The live product build passed
with matching broad-run output digests; fixture success alone cannot
qualify future changes. The CLI uses one configuration option, rejects explicit
mismatches and derives the current receipt configuration only when execution
requests omit it. Earlier functional results remain scoped evidence of what ran
with their original artifact binding.

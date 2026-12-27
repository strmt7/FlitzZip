# LZ4 Source-Finding Validation

These individual decisions use the maintainer's authorization to fix defects and
admit only proven false positives. Import identity and numeric style classification
do not establish security acceptance. The source ledger binds each decision to
its complete source, location, producer and relevant evidence. Changed identities
remain blocking until reviewed; raw reports are retained.

The library evaluated for the individual historical decisions below was the
unchanged official LZ4 1.11.1 raw-block implementation, verified against its
pinned release archive. FlitzZip does not use its frame,
ring-buffer or deprecated unsafe decoding APIs. The production CPU reader calls
`LZ4_decompress_safe` with bounded segment extents and requires its returned length
to equal the descriptor. A successful shorter decode is rejected, including by
the checksum path. Independent literal and overlapping-match fixtures, output
canaries and guarded input/output pages exercise this contract. Candidate checks
do not replace the affected product tests or exact-commit hosted analyses.

Consumer review confirms that `materialize_dictionary_cpu`, its exact-length
check, the dictionary extent parser and the GPU dictionary producer retain their
reviewed behavior. Cancellation regressions propagate unexpected exceptions rather
than replacing their diagnostics with a boolean assertion. That test-only change
does not alter decoder extents, allocations, copy operations or header inclusion.
The individual operations below retain their complete source and locations.
Context renewal admits only these reviewed operations; native execution and
current hosted analysis remain separate qualification requirements.

## DevSkim Reports

These six individual reports identify the exact operations below. Their
highlighted tokens and coordinates remain unchanged in the 1.11.1 source.
The complete file and current callers were reviewed again rather than inheriting
the earlier file hash. Fresh detector output remains required for publication.

The approved official tag archive is checksum-pinned and all three imported
members independently match its tagged Git tree. The raw-block implementation
delta changes PowerPC64 selection; the header changes release metadata and
deprecation documentation. The reviewed Windows copy/allocation/debug operations,
bounded decoder consumers and deliberate header re-entry contract are unchanged.
Current guarded API and repeated-header controls qualify this source identity;
product/HIP execution and hosted analysis remain separate requirements.

### Alert 846

`DS154189`, `third_party/lz4/lz4.c:359`, reports the C `memmove` fallback in
`LZ4_memmove`. Overlap is required by dictionary-copy operations. The primitive
choice does not establish a bounds defect: current callers validate the relevant
input, dictionary and output regions before copying. This decision covers this
macro diagnostic, not any other extent report or every possible input.

### Alert 847

`DS121708`, `third_party/lz4/lz4.c:351`, reports the standard C fallback of
`LZ4_memcpy`, beside the compiler-builtin branch. It does not choose a copy extent.
The bounded decoder and dictionary callers retain their checks; the standalone
candidate probe also rejects malformed cases without crossing guarded spans.
This decision admits only the primitive-choice report.

### Alert 848

`DS154189`, `third_party/lz4/lz4.c:286`, reports debug newline output. The format
is a constant literal and the code is enabled only when `LZ4_DEBUG >= 2`.

### Alert 849

`DS154189`, `third_party/lz4/lz4.c:285`, reports the variadic debug formatter.
All current `DEBUGLOG` invocations in this translation unit start with literal
format strings. Input-derived values are arguments, not formats. The production
default disables this debug branch. A changed call site requires renewed review.

### Alert 850

`DS154189`, `third_party/lz4/lz4.c:284`, reports debug source/line output. Its
format is the constant file/line diagnostic; `__FILE__` and `__LINE__` supply the
values. This has no attacker-selected format string and is debug-only.

### Alert 851

`DS161085`, `third_party/lz4/lz4.c:225`, reports the default C allocation macro.
Its current allocation calls use fixed stream or decoder-state `sizeof` extents
and the matching allocator/free family. Custom and disabled allocator modes keep
their separate contracts. This allocator-choice report does not demonstrate an
unbounded allocation or mismatched owner and does not admit other lifetime reports.

## Header Inclusion Contract

### Alert 10227

`cpp/missing-header-guard`, `third_party/lz4/lz4.h:1`, identifies a deliberately
re-enterable header. Public declarations and the optional static API have
separate guards. Defining `LZ4_STATIC_LINKING_ONLY` after an initial include must
make the later declarations available. The leading standard-header includes are
outside C linkage and use their own system guards.

A Windows C++20 compile/link control includes the header once, enables the
static API, then includes it twice more. It requires the optional function
declaration and verifies the linked version API. That control passes without
redefinitions. A whole-file guard would remove the required late-inclusion
behavior. This static review renews only this known diagnostic; current CPU and
HIP-host CodeQL analyses remain required after publication.

The preceding CPU and HIP-host analyses reported this instance after the upstream
import. Its preceding alert 853 identifies an older producer instance; the active
ledger binds alert 10227, the reviewed current header and both reported categories.
A source-bound compile control accepts the original header and linked version API.
An isolated copy with a whole-file `#pragma once` fails to declare the required
late opt-in API. This negative control confirms that the suggested whole-file
guard would remove supported behavior; no product header was changed.

The preceding four `cpp/constant-comparison` decisions are retired from the
active ledger because their old source locations no longer identify the reviewed
expressions. They are not transferred to new locations. Current analyses must
establish whether the rewritten upstream decoder produces any new reports.

## 1.12.0 Source Migration Boundary

The active raw-block source migration is bound to the exact official LZ4
v1.12.0 Git source, commit `36f36d0f3e59668936da3d2b3a48e85cd1613062`,
and the three complete library bodies. The old 1.11.1 archive and these
individual historical review records remain intact. None of the earlier
vendor source identities, locations, scanner dispositions or runtime results
is transferred to the changed source. Current detector output and exact
native decoder, archive recovery and linked-version tests remain required.
The Git proof is not a release archive or local signature verification, nor
a commercial-rights or advisory-closure determination.

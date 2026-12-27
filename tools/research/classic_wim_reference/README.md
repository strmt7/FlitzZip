# Classic WIM structural reference

Research-only, independent of the existing WIM runtime and release targets. These standalone C++20 fixtures preserve distinct bounded stages: classic resource-directory ingress, legacy SHA-1 payload consistency, strict raw metadata inventory, bounded streaming verification of raw or actually stored classic resource chunks, bounded raw-owned member decoding, and authored classic raw writer fixtures. The currently shipped WIM implementation is unchanged.

The exact source bodies were exercised as isolated native-independent GCC 14 test programs with strict warnings and separately with address/undefined-behavior sanitizers (leak detection excluded). They use the existing pinned repository fixture `tests/fixtures/wim/basic.wim` and authored controls. This does not claim Windows interoperability, physical storage behavior, a production decompressor, cryptographic authentication, metadata restoration, full WIM compatibility or commercial distribution clearance.

Each fixture translation unit has its own `main`; compile it separately with C++20 and the adjacent headers, write the executable only into an owned out-of-tree test directory, and pass the pinned basic.wim path as its sole argument except for the raw writer and LZX32 window fixtures, which accept no argument and construct their own synthetic input. The expected standalone evidence is:

- Classic ingress: three real raw resources, two modeled chunk geometries, boot alias and 46 refusal controls.
- Legacy SHA-1: 28 digest vectors, three same-view raw resources and six refusal controls.
- Raw metadata: three real extractable entries, independently authored distinct-name/shared-content/empty-list controls and 46 refusals.
- Stored chunk verifier (`wim_classic_chunk_verify_tests.cpp`): 16 digest vectors, 48 fragmented update schedules, 51 exact refusal controls, and two exact budget-equality controls. Both strict and sanitizer runs emitted the same complete 134,971-byte binary `FZWIMST1` evidence packet, including the original basic fixture and two complete authored classic XPRESS/LZX-profile archives whose chunks are all stored, not actually compressed.
- Owned raw decode (`wim_raw_owned_decode_tests.cpp`): actual two files, one directory, 17 complete owned payload bytes, six directed refusals and a post-decode input-mutation control. Strict and sanitizer runs emitted the same complete 136-byte evidence marker.
- Authored classic raw writer (`wim_raw_writer_tests.cpp`): one complete synthetic image, three files and two extractable directories, 16 logical payload bytes, 11 unique payload bytes, and 17 directed refusals. Both strict and sanitizer runs emitted exactly the independently constructed 1,901-byte archive; reversing the input order preserved the complete bytes and the original raw-owned decoder reproduced each member.

- Original classic LZX32 window (`test_wim_lzx32.cpp`): 12 authored synthetic suites, including the complete 32 KiB overlapping-copy window, aligned and verbatim offsets, recent-offset transitions, tree-state runs, raw alignment across all 16 word phases, x86 reversal, every truncation of the full encoded window, padding, extent and malformed tree/match refusals. Both strict and sanitizer runs emitted the same complete 147-byte evidence marker, with exact caller output and unchanged canaries and destination on failure.

The initial raw inventory intentionally holds compressed resources, broad Unicode/security descriptors, alternate streams, reparse points, hardlinks, multiple images and unsupported profiles. The separate stored-resource verifier reuses exact bounded ingress, checks the entire immutable resource slate before any digest work, and refuses truly compressed chunks before verification. Its synchronous observer reports a resource verified only after the complete expected legacy digest is matched. It is not a decompressor or a metadata/restoration/native API replacement. The separate raw-owned decoder admits the same verified immutable raw inventory before returning independent member bytes, directory markers and modification ticks. Its 64 MiB input and logical owned payload limits do not bound vector capacity or all process memory. It does not write paths, restore metadata, decode compressed resources or replace the production WIM adapter. The separate raw writer constructs only one bounded classic uncompressed image with a narrowly admitted ASCII tree, explicit parents, nonempty files, and collision-checked content deduplication. It writes no filesystem path by itself, does not claim Windows interoperability, supports neither compressed writing nor full WIM/ESD semantics, and is not selected by the production adapter. The legacy hash is used only to compute or compare the format's existing legacy container digest, not for new authentication. Preserve the existing reader and compatibility tests until a replacement is independently qualified.

The separate original LZX32 window decoder admits only independently bounded classic WIM-dialect windows up to 32 KiB, with a 64 KiB encoded-input cap, complete canonical trees, bounded recent offsets and exact terminal zero alignment. It commits caller output only after the whole synthetic window is decoded. The general [Microsoft LZX DELTA documentation](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-patch/cc78752a-b4af-4eee-88cb-01f4d8a4c2bf) and WIM-specific conceptual facts in the immutable [Microsoft go-winio v0.6.4 source](https://github.com/microsoft/go-winio/tree/b900fd8a5edf41aa29c9a216a5f31c2a125d7416/wim) informed this independently expressed research; no donor implementation is bundled or executed. The synthetic controls do not establish authentic WIM interoperability, general padding acceptance, larger-window semantics, solid LZMS/ESD, native archive restoration, a production codec or rights clearance.

The separate original shared-owned LZX32 fixture constructs a complete 2,152-byte synthetic classic image with two compressed 32 KiB windows, a stored tail, duplicate content references, three files and two directories. Both portable strict and AddressSanitizer/UndefinedBehaviorSanitizer runs returned all 131,111 logical member bytes exactly, checked 13 directed refusals and all 17 synchronous checkpoint cuts, and emitted the same complete 226-byte evidence marker. This fixture uses the independently reviewed internal owned-reader interface; it is not an authentic publisher image, a Windows restoration test, a general multi-image, larger-window, LZMS or solid ESD proof, a production-backend activation or a commercial-rights clearance.

The canonical original classic reader headers are now under `src/wim/classic/`. The former research include paths forward to these same expressions, not parallel codec implementations. The existing private reference fixtures still use those paths. The original owned reader admits a bounded single-image raw, classic XPRESS or LZX32 resource slate before any detached member is returned; the resource digest is format consistency, not authentication. The explicit Windows `FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE` development profile is off by default, refuses installation and production receipts, and does not fall back on refusal. The existing engineering WIM/ESD provider remains unchanged until authentic full compatibility and rights are established. The candidate's XML metadata semantics, Unicode, multi-image, integrity-table, larger-window and solid LZMS/ESD support remain outside the admitted profile.

The separately explicit streamed inventory and verification candidate retains the ASCII-only bounded
single-image profile and the held-source checkpoint/identity contract. The distinct Unicode/empty-file
whole-image candidate does not widen this streamed profile. Native explicit ON engineering tests for
streamed inspection and verification passed on their pinned Windows source; the ordinary default still
uses the existing legacy WIM/ESD route.

The new opt-in streamed extraction source extends only that ASCII held-source profile. Before any
destination file publication, it binds every normalized regular node to the original verified resource
receipt, re-captures one data resource at a time, stages privately under the admitted namespace, and
rechecks the complete staged roster and every file's legacy and strong digests. The bounded directory
identity ledger holds the stage/image roots and active ancestor chains, and re-admits exact ordinary
relative path identities after each synchronous callback. The exclusive new no-follow payload writer
never truncates an existing name and writes only its held ordinary single-link handle; the separate
Windows checked publication helper checks the exact final private file handle before flush, archived
time and rename. This is per-file checked publication, not archive-wide atomic rollback, WIM
authentication or containment against arbitrary concurrent same-owner/privileged namespace changes.
The bounded pure prepublication fixture passed fresh
strict and ASan/UBSan tests: four positives, thirteen capture refusals and eleven binding refusals,
alongside the unchanged resource, directory and inventory controls. Fresh strict and ASan/UBSan
retesting of the selected formatted pure headers repeated all 18 commands, six translation units,
56 ordered project dependencies, six links and the same exact markers. New native extraction, CNG and
stage/publication tests are prospective at this source boundary; no native extraction, full WIM/ESD,
commercial title or product-backend transition follows from the portable result.

No external source, runtime, installer, model, corpus or new dependency is required to exercise these structural fixtures. Technical format sources are documented in the headers. First-published owner-owned original expression is scoped only by the separate notice in [LICENSING.md](../../../LICENSING.md). Existing repository/application licenses, independent grants, production methods and release policy are unchanged.

Two separate original private inventory profiles retain the existing single-image raw reader.
The ordinary-attribute inventory accepts the finite ordinary attribute vocabulary and keeps the
exact value; it does not restore attributes. The existing ASCII and Unicode data-binding paths
refuse that distinct profile before output. The private multi-image census verifies the complete
metadata slate and one global reference count for shared data resources before data proof.
It does not provide image-name selection, XML mapping, extraction, security-descriptor application,
or a new product/default route. The existing single-image wrapper retains its immediate closure.

The selected combined source passed fresh strict and ASan/UBSan tests with twelve direct natural
successes, two test translation units per profile, 54 ordered project dependency observations,
and exact repeated markers. The attribute fixture checks 64 ordinary values and 16,357 rejected
attribute rows; the multi-image fixture checks four positives and 43 refusals, including 42 before
data proof. These are bounded original research fixtures, not a native Windows, authentic image,
general WIM/ESD, restoration, shipping, or commercial-rights qualification.

The separate ordinary-attribute payload binding retains the full raw attribute value on every
ordered node, including root and directory records, while requiring the complete verified
resource and reference closure. The selected pure binder and corrected test passed six direct
strict and ASan/UBSan steps with identical 231-byte markers: seven archives, 35 rows, 12
captures, 23 no-data observations and directed inventory, binding and collection refusals.
The explicit Windows payload-only engineering candidate keeps that typed binding through
inspection, verification, private staging and checked per-file publication. It projects only
names, regular payload bytes and existing supported modification times; it neither applies
archive attributes nor restores ACLs or other security descriptors. The older attribute
verification-only, Unicode/empty, multi-image and default reader routes remain distinct.
The selected native test and qualification workflow are prospective until their exact hosted
run succeeds. This is not a default-backend switch, general WIM/ESD, installation, signing,
commercial-rights or Store package qualification.

## Explicit native payload-only qualification and separate integrity coverage research

The ordinary-attribute payload-only engineering candidate described above has now passed
the exact hosted Windows candidate suite on commits `2298391fcdf50e8f188dab8be94cf178fadec390`
and `162a26c0495fd1aa29c4dabb251c63e5b004c7cb`: 14 test cases passed and 12 legacy-module
absence checks were observed in each selected original-only run. The new payload-only
fixture covers four fresh destinations with exact modification times and four pre-existing
destinations with no-overwrite directory preservation, exact supported regular-file
modification times, 27 directed refusals, 20 held-source observations and 43 retirement
observations. The prior fixture's generic timestamp failure is retained in history; the
correction distinguishes fresh restoration from the intentionally skipped pre-existing
directories, without changing production behavior. Archive attributes and security
descriptors remain unapplied. This is not a general WIM/ESD, default backend, installation,
rights, signing, or Store package qualification.

The standalone `wim_classic_integrity_table_observer.hpp` and
`wim_integrity_table_observer_tests.cpp` are deliberately separate research roles.
The [Microsoft WIM format specification v1.1](https://www.microsoft.com/en-us/download/details.aspx?id=13096)
describes the physical range after the header to the end of the lookup table and legacy
20-byte SHA-1 integrity entries. The exact selected document did not establish the numeric
meaning of 10 MB, the final partial-chunk padding convention, or the descriptor flag
profile. The observer therefore requires the caller to choose an explicit **synthetic**
profile before reading: decimal or binary 10 MB, one of two raw descriptor flag values,
and a full-only, actual-partial-tail, or zero-padded-tail hypothesis. A whole final chunk
cannot distinguish the last two mathematical digests. Nothing here determines which
hypothesis a real publisher uses.

The observer admits one classic synthetic header, a bounded 32 MiB source extent,
a lookup geometry with at least the declared image count, and at most four digest rows
in a 92-byte integrity descriptor. It reads no more than 64 KiB at a time; it does not
read outside the declared raw coverage to synthesize zero padding. This checks only the
preselected coverage relation. The legacy SHA-1 values are format checks, not authenticity.

The exact formatted research roles passed both strict C++23 and ASan/UBSan builds and
runs (four natural successes; eight ordered project dependencies in each build). Each
run recorded 30 positive cases, two excluded cases, 58 refusals and two checks preserving
the earlier integrity-absent guard, with 442,380,194 synthetic raw covered bytes,
76,096,303 synthetic pad bytes, 58 digest rows and 6,768 coverage reads. LeakSanitizer was
not enabled. To exercise this fixture independently from the repository root, an
appropriately qualified C++23 compiler can compile
`tools/research/classic_wim_reference/wim_integrity_table_observer_tests.cpp` with
`-Isrc -Itests/cpp`; the measured portable route used
`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror -O2`
and a separate `-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer`
build. Neither role is enrolled in CMake, workflows, the active reader, or product defaults.
There is no stock WIM or provider observation, image authenticity proof, lookup/XML
content proof, extraction or output, redistribution or commercial-title conclusion.

## Standalone security-descriptor structural observers

The original inner descriptor, outer metadata table prefix and dentry security-reference
observers are separate bounded research stages, not security-application functionality.
Each stage keeps its own strict rejection boundary.
`wim_security_descriptor_inner.hpp` observes only structural self-relative descriptor
geometry and the finite SID/ACL/ACE profile; it does not authorize or interpret a security
principal, effective mask, inheritance, or access. The outer
`wim_security_table_prefix.hpp` requires complete declared table and descriptor
extents before inner observation. A legacy digest shortlist is followed by exact descriptor
byte equality; a hash is not a security identity or authority. The outer observer does not
infer an uncertain padding, security-index, or production profile convention.
`wim_security_dentry_references.hpp` then observes the closed bounded directory-list
geometry and security-index histogram (including the absent sentinel), by using those same
immutable metadata bytes. Its deliberately narrow ordinary name, directory and file profile
does not decode payload resources, apply an ACL or metadata attributes, restore alternate
streams, reparse points or hard links, or introduce a new archive output path.

These six standalone research roles preserve the prior independently checked authored
fixtures. The inner fixture checks 24 structural order cases, two empty cases, 62 directed
refusals and 1,344 label controls, with the selected 65,536-byte/4,093-ACE boundaries.
The outer fixture checks four neutral cases, 24 directed refusals and four equality
controls, with the 1 MiB table/128 entries/16 MiB metadata and 65,479-ACE boundaries.
The dentry fixture checks six neutral cases, 25 directed and six budget refusals, one
record-boundary refusal, and seven checks of the older reader's empty-profile behavior.
The dentry test preserves the existing raw metadata reader, including the former strict
security-table and security-reference refusals. The complete historical input and
format compatibility remain separate from any product security policy.

The three tests can be exercised separately from the repository root with a qualified
C++23 compiler and `-Isrc -Itests/cpp`; no added external dependency is required.
The exact ordered project dependencies are four, five and seven respectively. The
research tests do not establish stock WIM or Windows access-check behavior, authenticity,
system ACL semantics, restore/apply, general product parity, signing, commercial title,
or Store package qualification. None of these research headers or test files is enrolled
in CMake, workflows, the active reader or default backend.

The exact six formatted selected roles have now passed all three standalone fixtures in
both strict C++23 and ASan/UBSan builds and runs, with 32 ordered project-dependency
observations and exact repeated markers of 211, 195 and 233 bytes respectively; the
selected runs had no stderr. The initial incomplete include-search invocation was
corrected with `-Isrc`, without changing any source. These are portable authored
structural tests only, not Windows security or stock-image qualification.

### Canonical security observer and declared data-reference relation R1

The three previously verified original security observers now have a single private
canonical implementation under `src/wim/classic`; the original research include paths
are thin forwarding headers. Their existing standalone fixtures and refusal behavior
are preserved. The exact six original literal dentry fixtures are shared once in a
test-only header, without changing their bytes or expected outcomes. No canonical
observer is called by the existing product reader or enrolled in CMake or a default.

The new pure relation binds declared data lookup references during the same immutable
metadata walk. It retains the strict ASCII-name and ordinary 16/32 attribute profile,
the original descriptor table/dentry bounds, sentinel/index and complete list closure,
and requires every declared nonzero data hash reference to be consumed exactly.
Unique data extent and expanded per-file logical charge are separate; the bounded
private counter admits no more than 16,383 distinct data entries, 16 MiB per logical
resource, and 32 MiB for unique or expanded logical charge. The returned aggregate
contains no extraction inventory, path, descriptor bytes, or file payload. A declared
lookup relation is not source custody, nonoverlapping physical extents, resource
digest proof, stock format conformance, authorization or an ACL application.

The exact final formatted source set was independently observed and retested using
standalone strict C++23 and ASan/UBSan build/run pairs for all four fixtures. The 14
distinct project source roles total 159,011 bytes; each profile observed exactly
5/6/9/9 project dependencies (58 ordered observations across both profiles).
The original markers remain 211, 195 and 233 bytes. The new 230-byte marker records
six prior and six additional synthetic positive relations, 21 data, ten budget and
four structural refusals, and an exact maximum of 16,384 records, 16,383 data
references and 49,149 expanded logical bytes. All eight final build/run pairs
completed normally without stderr. The earlier portable result and exact subsequent
formatting/idempotence receipts are separate evidence. These authored fixtures
establish only the bounded pure metadata/reference relation, not native WIM restore,
authorization checks, application of ACLs, SIDs and ownership, stock-image
compatibility, historical format replacement, commercial title, signing or Store
qualification. Any explicit future
verify-only streamed reader must independently establish same-held source continuity,
lookup/resource geometry and every payload digest before completion.

### Streamed security-table and data-reference verification R1

This standalone original research path composes the prior strict classic WIM directory,
metadata digest and data-reference relation on one immutable source. The existing
resource-proof geometry is factored into a shared predicate without changing its prior
requirements. The new verifier admits only the existing bounded single-image raw,
XPRESS-stored or LZX-stored test profiles, and requires complete validated metadata,
including the security-reference and data census, before streaming any data payload.
Every distinct lookup resource is verified against its independent eight-field receipt
in admitted lookup order, with repeated source continuity around checkpoints. The
returned aggregate contains only bounded counts, extents and proof geometry. It is not
a materialized extraction inventory, ACL or descriptor application, authorization,
authenticity proof, or a stock compression/format claim. The active adapter, CMake,
workflows, defaults and historical reader are unchanged.

The exact four final formatted source roles and their unchanged donors were exercised
with standalone strict C++23 and ASan/UBSan builds and runs. The closed 28-source project
set totals 340,607 bytes, with exact ordered 20/15/16/14 project dependencies per
profile (130 observations across both profiles). All eight final pairs completed
normally, without stderr and with exact repeated markers. The new 297-byte marker
records 18 positive cases, three preserved old positives and 15 old refusals, 30
mutations (25 before any data payload, five during data reads), two decoder refusals,
eight budget refusals and one exact-budget positive, two continuity refusals, one short
read, two cancellations, one multi-image refusal and 13 proof faults checked in 26
paired cases. The three prior markers remain 231, 184 and 186 bytes. The separately
retained formatter evidence records exact token/comment/directive equality and a
second identical output for each selected source. These are authored structural and
stored-chunk fixture results only; they do not establish native Windows extraction,
ACL/SID/owner application, arbitrary compressed chunk compatibility, historical format
replacement, commercial title, signing, distribution or Store qualification.

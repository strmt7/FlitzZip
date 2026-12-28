# Independent native FLZIP v1 stored-record development seed

This separately invoked C++20 development root implements a closed, original
subset of the existing native FLZIP version-one wire contract. It does not
include the main application build or its historical archive implementation.

The first subset accepts one ordinary regular file, the fixed synthetic ASCII
name `fixture.bin`, one Raw method-zero block, and 1 through 65,536 decoded bytes.
The payload, existing SUZP index and SUZF footer have exactly 100 bytes of
framing overhead. The caller supplies the independent expected logical extent
and a valid, stable, nonoverlapping output view. The complete bounded record
and decoded CRC-32 are checked before the sole output copy; all refusals leave
the supplied output unchanged. CRC is consistency, not authentication.

The standalone static library and separate contract target use only the C++
standard library. The test has four deterministic authored synthetic cases,
an independently authored append-only wire and table-based CRC oracle, and 28
directed refusal controls. The main application and existing archive reader
remain separate. No codec, wire identifier, archive extension or default
behavior is changed here. The original rANS static development seed is
separate and is not assumed to be compatible with any existing FLZIP method
identifier or payload encoding.

## Separate fixed ordinary v3 reverse-compatibility specimen

The separate development-only cross-contract target admits exactly the
105-byte ordinary single-Raw records with the fixed five-byte geometry and
`fixture.bin` name;
its strict version-three header/footer check precedes the unchanged v1
validator. It operates on private bounded caller-owned views and neither
rewrites the input archive nor changes the strict v1 API. It refuses other
methods, framing, extents, names, versions and CRC mismatches. CRC is still
consistency rather than authentication.

The neutral contract checks the independent v1 and v3 goldens, one valid
altered specimen, 29 directed format/extent/overlap/version refusals and
three malformed hex inputs. Its separate restore CLI accepts only the exact
fixed expected five decoded bytes from a bounded 210-character lower-hex
argument. It does not import or link the mature archive implementation.
A separate genuine mature Windows writer and reader cross-restore remains
required; the neutral fixtures are not a general v3 compatibility claim.

The separate fixed development `--emit-v1` mode emits one closed typed line
containing 210 lowercase hexadecimal characters representing the exact
original FLZIP v1 pack output for the fixed five-byte synthetic fixture. It accepts no file
path or arbitrary payload and has no filesystem or mature-code linkage. A
bounded outer owner must validate the complete line before using its bytes.
This mode is not a user-facing archive exporter or a mature compatibility
claim; reciprocal native Windows qualification remains separate.

## Separate bounded multi-file ordinary v1 Raw facade

The separate original multi-file static library admits 1 through 64 ordinary
file records, at most 65,536 bytes per member and 1,048,576 total logical bytes.
Its closed ASCII archive-path grammar allows nested paths with bounded segment
length and depth, rejects whole-path case-fold aliases, file-prefix conflicts and DOS
device names, and orders admitted names by exact ASCII ordinal. Empty files
have no block descriptor; nonempty files have exactly one Raw method-zero
block. Complete price includes payload, index and footer, and is bounded by
1,067,364 bytes. The fixed v1 singleton and fixed v3 specimen remain separate.

The standard-library-only facade has no filesystem or mature-code linkage.
Metadata inspection does not assert decoded CRC coverage. Selected restore
validates that member; full restore checks the complete expected output
roster, extents, all CRCs and nonoverlapping stable caller spans before any
copy. CRC is consistency, not authentication. This is not a native extraction
or transaction API, nor a general FLZIP reader, new format, retail binary or
default replacement.

The separate contract uses 12 deterministic invented cases (90 members),
independent append-only wire and table-CRC oracles, full and selected restores,
and 31 encoder, 33 decoder and 12 restore refusals. The old fixed singleton
wire remains byte-identical. Protected portable strict and ASan/UBSan tests
passed; generation and restoration on the mature Windows application are not
established by these tests.

## Separate bounded extraction-owner development protocol

This standard-library-only controller consumes the original multi-file facade
through its existing wire/API. It prevalidates the full archive CRC and exact
independent expected member roster into bounded owned output, rejects folded
directory spelling aliases before any backend call, and builds one canonical
parent-first tree of at most 513 nodes. It only admits a new private staging
sibling under a separately qualified parent capability: no existing-target
overwrite/merge or generic recursive delete. The trusted injected backend must
retain a fixed owner arena and validate exact parent-relative ownership and
identity. Descendants close in reverse order before one no-replace publication;
only known no-effect failure permits identity-bound owned cleanup. Unknown
ownership, close or publication is sticky, and successful publication with
unknown root close is distinct from clean completion.

The independent in-memory fake contract verifies ten invented fixed cases,
including 513 actual nodes, and the maximum no-effect publication rollback of
2,246 exact backend calls (512 reacquires, 513 owned retirements, one absence
check after the failed publication). It also covers 22 unknown, 22 known refusal,
21 stop, 20 rollback-failure, 27 preflight and 18 malformed-receipt controls.
Protected portable strict and ASan/UBSan actuals, including formatted-source
repeat, pass these cases. No operating-system extraction backend runs. Native
same-volume publication, ACL/reparse/identity, hostile concurrent mutation,
physical crash durability, general Unicode and Store qualification remain
unassessed. No product default, new wire method or mature-code import.

## Separate native-shaped and Windows compile-only contracts

The portable native-shaped adapter uses an injected finite synchronous
transport, not operating-system file calls. Its original 16-case contract
covers the exact prepublication and postpublication body rereads, wrong EOF,
same-size mutation, no-effect/unknown publication, and retained ownership.
The maximum fixed case has 513 planned nodes, 1,221 controller calls and
8,730 transport calls; no physical I/O or Windows runtime is asserted.
The separate portable directory-record batch geometry contract covers five
positive and 21 refused synthetic batches, with bounded row and offset
arithmetic. It does not establish a native directory enumeration terminal.

The standalone Windows x64 MSVC generator exposes one explicit
`flitzzip_clean_raw_win32_native_compile_contract` development target,
excluded from the default build and CTest. Its original direct transport and
isolated fixed-six fixture use SDK declarations, explicit ntdll and Advapi32
links, and a separately bound own private NTFS parent. The fixture requires
an independent outer actor for exact source, stock toolchain, ancestor,
identity, ACL and argument admission; its final argument is not authority.
Unknown ownership or publication is sticky, and it never erases a published
final. A compile/link or inert import receipt is not a native execution,
general extraction, malicious same-token exclusion, durability, WACK,
Store API or retail eligibility claim. Actual native execution remains
separately gated. No existing product graph, format, codec or default changes.

For a separately authorized developer build, use a fresh canonical external
build directory and the standalone CMake root. The root has no install or
packaging target. Toolchain admission, actual CMake graph qualification,
separate legacy-reader cross-restore, native file ownership and Unicode safety, product
compression, interruption behavior, native Windows UI, GPU and Store release
evidence remain separate. This is not a retail application or a license grant
for the existing application. See [licensing scope](../LICENSING.md).

The recorded source-only design and separate strict/sanitizer synthetic
qualification establish neither title nor production eligibility.

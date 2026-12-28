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

## Separate bounded multi-file ordinary v1 Raw facade

The separate original multi-file static library admits 1 through 64 ordinary
file records, at most 65,536 bytes per member and 1,048,576 total logical bytes.
Its closed ASCII archive-path grammar allows nested paths with bounded segment
length and depth, rejects case-fold aliases, file-prefix conflicts and DOS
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

For a separately authorized developer build, use a fresh canonical external
build directory and the standalone CMake root. The root has no install or
packaging target. Toolchain admission, actual CMake graph qualification,
separate legacy-reader cross-restore, native file ownership and Unicode safety, product
compression, interruption behavior, native Windows UI, GPU and Store release
evidence remain separate. This is not a retail application or a license grant
for the existing application. See [licensing scope](../LICENSING.md).

The recorded source-only design and separate strict/sanitizer synthetic
qualification establish neither title nor production eligibility.

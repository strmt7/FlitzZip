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

For a separately authorized developer build, use a fresh canonical external
build directory and the standalone CMake root. The root has no install or
packaging target. Toolchain admission, actual CMake graph qualification,
separate legacy-reader cross-restore, multi-file and Unicode safety, product
compression, interruption behavior, native Windows UI, GPU and Store release
evidence remain separate. This is not a retail application or a license grant
for the existing application. See [licensing scope](../LICENSING.md).

The recorded source-only design and separate strict/sanitizer synthetic
qualification establish neither title nor production eligibility.

# LZMA SDK 26.06

FlitzZip vendors the minimal ANSI-C decoder subset from LZMA SDK 26.06.

- Upstream: <https://www.7-zip.org/sdk.html>
- Archive: `lzma2606.7z` from the official `ip7z/7zip` release `26.06`.
- SHA-256: `1d9da340870b12712e9068be178a4436fbad785486b62aed6e2aa88ea1e3bb65`
- License: public domain, as stated in `DOC/lzma-sdk.txt` in the upstream archive.
  `LICENSE` is an exact text copy of that upstream file for build-time license
  notice generation on hosts that cannot extract `.7z` archives.

Only the C decoder files needed by the `7zDec` path are copied into
`third_party/lzma_sdk/C/`. FlitzZip does not ship or call the SDK's prebuilt
executables. The original upstream archive and checksum are stored under
`third_party/upstream/lzma-sdk/26.06/` for provenance. Earlier provenance
archives remain unchanged.

FlitzZip uses this SDK for read-only `.7z`, `.lzma`, and `.lz` compatibility,
including the `.tar.lz` stream adapter. Native `.flzip` GPU compression remains
the AMD HIP product path.

## Local Adaptations

The local 7z decoder recognizes raw Deflate method `0x040108`. It uses the
same miniz inflater as the ZIP and Gzip adapters and requires the complete
packed stream to produce exactly the SDK's declared decoded length. CMake
links the inflater separately from miniz's ZIP and checksum support so the
SDK and ZIP reader can use one implementation. The decoder includes the full
Miniz header with only its optional zlib compatibility aliases disabled locally,
so the stack inflater state and the separately compiled inflater share the
same platform bit-buffer configuration. The fixture written by libarchive 3.8.11
exercises Deflate payload verification. The pinned SDK
provenance archive retains the upstream decoder. The main-coder dispatch and
the final branch-filter calls have separate functions. The folder loop still
handles stream positioning and its BCJ2 intermediate buffers. [libarchive 3.8.11 writer](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/archive_write_set_format_7zip.c)

The PPMd free-list redistribution uses an explicit linked-list `while` traversal.
It saves the next link before modifying a node's size class; node ordering,
coalescing, allocation ownership and decoded bytes retain their existing semantics.

The previous 26.02 FilesInfo backport is now supplied by upstream 26.03:

- singleton FilesInfo properties are rejected instead of replacing owning
  pointers;
- each FilesInfo property is parsed through its declared bounded slice;
- zero-sized Name properties and trailing external-property bytes are rejected;
- archives without a Name property receive the SDK's defined empty name rather
  than dereferencing a null offset table.

The 26.03 update also includes upstream PPMd state allocation through the
bounded allocator and LZMA probability-offset arithmetic changes. The existing
FlitzZip byte-copy/fill helpers remain in the production subset. The C header
helpers retain internal linkage and their original byte loops, using an inline
specifier supported by each compiler's C mode. Unused
upstream `Z7_ANALYZE_MODE` warning suppressions are not imported. Some unchanged
files retain historical comment removal; the upstream archive contains the
unmodified complete source and public-domain notices.

The 26.06 production-subset comparison against 26.05 found no decoder algorithm
changes: among 34 upstream-derived `C/` files, only `7zVersion.h` changed.
The other 33 upstream files are byte-identical after line-ending normalization;
their existing FlitzZip adaptations remain intact. The license text changes
only its SDK version. The split-file handling described by the upstream release
is outside this extract-only subset and does not add format capabilities here.
Release notes do not establish additional security or performance claims for
this decoder.

`CpuArch.h` routes wire integer access through `CpuArchByteAccess.h`. This local
component decodes and encodes explicit little/big-endian fields, including the
aligned-name aliases, through fixed-width spans, owned byte arrays and C++20
`std::bit_cast`. Byte order is explicit and unaligned fields never require
typed integer pointer dereferences. C callers use `CpuArchByteAccess.cpp` through
a C ABI; C++ callers use the same inline implementation. Release MSVC builds
require mixed-language interprocedural optimization to preserve inlining across
that boundary. Pointer and value expressions are evaluated once. Caller-owned
extent bounds remain required at parser and filter boundaries. The previous
fixed-size copy adaptation is retired; its original alignment/aliasing repair
remains preserved. Independent byte-oracle/canary checks cover offsets 0-15 and
exact-width buffers, and expression checks cover every alias in Windows unit
tests and Linux sanitizer fuzzer initialization. The existing `SetBe16a` alias
retains its two-byte big-endian contract.
The upstream provenance archive is not modified, and sanitizer checks stay enabled.

The PPMd encoder interval adaptation is retained separately at
`encoder_adaptations/Ppmd7Enc.c`. Its source is the exact public-domain 26.06
`C/Ppmd7Enc.c` member (SHA-256
`621585e5317d0fc208d3e115e2bc6ae581db4101afedbc48adc03c5db41c1d45`),
with LF normalization and local checked interval arithmetic. The original
archive/member and public-domain notices remain unchanged. The private
range encoder validates the actual frequency total and selected interval
before dividing or multiplying, checks widened products against the prior
range, and uses an impossible zero range as a sticky refusal. The bounded
FlitzZip owner rejects a refused partial trial; the SDK model/layout and
public function signatures are unchanged. Binary probabilities also receive
explicit interval checks. CMake verifies the exact distinct adaptation and
copies it next to the unchanged upstream encoder headers. The pristine
`C/Ppmd7Enc.c` remains in the exact verified publisher archive and is not
extracted into new encoder builds; it is not a selected source. An existing
build directory containing that obsolete generated member is refused before
extraction without deleting or altering it. Use a fresh owned build directory.
This is a local adaptation, not a new upstream release or a general validation
of arbitrary corrupted model pointers.

The folder-header scanner separates bounded coder descriptors, unique stream
bindings and folder-table storage. Error ordering, allocation cleanup and the
successful cursor commit are retained. Cursor offsets use consumed byte counts
so an empty external buffer does not require subtraction of null pointers.
The SDK's narrower-address-space allocation limits remain enabled on those
architectures; the stricter 31-bit index limit remains unconditional. Obsolete
disabled debug fragments were removed from the imported sources.

The PPMd range decoder and its input callback bridge share one bounded owned
allocation. The decoder no longer stores a pointer to a stack bridge; model
storage is released before their common owner on success, I/O failure and
allocation failure. Independent PPMd bytes and allocation-failure controls
exercise the public folder decoder. Upstream provenance remains unchanged.
Empty PPMd output uses a decoded-byte count without arithmetic on a null output
pointer. Empty folders still validate their packed range state and I/O results;
direct decoder tests pass the actual null empty span rather than a dummy byte.

The local `C/7zArcIn.c` includes the narrow bitmap-length backport from 7-Zip
26.07 ([upstream commit](https://github.com/ip7z/7zip/commit/c1cca6e5e2f62b5db537c5ab7c2d918e6718cc9b)).
`SkipBitUi32s` computes the rounded-up byte count without adding seven to a
32-bit item count before the shift. The imported SDK baseline, original 26.06
archive and archived member pins, upstream authorship, and applicable notices
remain unchanged. This is not adoption of SDK 26.07 or a whole-SDK security
qualification.

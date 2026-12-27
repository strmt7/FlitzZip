# Third-Party Notices

## miniz 3.1.2

FlitzZip vendors miniz release `3.1.2` for standards-oriented ZIP compatibility.

- Upstream: <https://github.com/richgel999/miniz>
- Tag: `3.1.2`
- Commit: `77d0dce8627735138c51770d1799a1ef48f2117d`
- License: MIT, preserved at `third_party/miniz/LICENSE`

FlitzZip uses miniz for bounded CPU-codec purposes: standards-oriented `.zip`
compatibility, Gzip/TAR.GZ streams, XAR zlib TOC/payload inflation for the
read-only safe subset, and per-block deflate payloads inside CPU-authored
native `.flzip` archives. The `.flzip` required-GPU boundary remains AMD
HIP-only; miniz does not provide GPU acceleration, does not finish required-HIP
decode work, and is not an alternate archive pipeline.

The production copy under `third_party/miniz/` carries local hardening patches
and measured Huffman block-cost selection, documented in
`third_party/miniz/README.FLITZZIP.md`. The unmodified upstream 3.1.2 source
archive and checksum are stored
under `third_party/upstream/miniz/3.1.2/` for provenance. Do not edit the
upstream archive; production fixes belong in `third_party/miniz/` and must be
covered by tests and security scanning.

The native notice manifest additionally includes
[`third_party/miniz/COMPONENT-NOTICES.txt`](../third_party/miniz/COMPONENT-NOTICES.txt).
It retains the complete MIT notices, including Martin Raiber's 2016 notice
in the production ZIP implementation, the complete Unlicense text and the
public-domain PNG attribution to Alex Evans. The original umbrella MIT
license and the individual source notices are unchanged.

## bzip2 1.0.8

FlitzZip vendors bzip2/libbzip2 release `1.0.8` for standards-oriented Bzip2
compatibility.

- Upstream: <https://sourceware.org/bzip2/>
- Release archive: <https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz>
- SHA-256: `ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269`
- License: bzip2 license, preserved at `third_party/bzip2/LICENSE`

FlitzZip uses libbzip2 for two bounded CPU-codec purposes: single-file `.bz2`
streams and `.tar.bz2`/`.tbz`/`.tbz2` stream filters over the native TAR
adapter. It does not provide GPU acceleration and is not an alternate FLZIP
codec path.

The production copy under `third_party/bzip2/` is intended to stay close to
upstream. The only FlitzZip-owned file in that directory is
`bz_internal_error.c`, a required link shim for libbzip2's embedding hook. The
unmodified upstream 1.0.8 source archive and checksum are stored under
`third_party/upstream/bzip2/1.0.8/` for provenance.

## LZ4 1.12.0

FlitzZip vendors the LZ4 library for decoding LZ4 native archive blocks.

- Upstream: <https://github.com/lz4/lz4>
- Release: `v1.12.0` (December 25, 2026).
- Immutable Git commit: `36f36d0f3e59668936da3d2b3a48e85cd1613062`.
- Library license: BSD-2-Clause, preserved at `third_party/lz4/LICENSE`.
  Both selected source files retain their original per-file copyright notices.
  The exact two component notice blocks are also reproduced in
  [`third_party/lz4/COMPONENT-NOTICES.txt`](../third_party/lz4/COMPONENT-NOTICES.txt)
  for installed binary notice materials.

The library files under `third_party/lz4/` are compiled in process. The
active schema 2 provenance manifest `third_party/lz4/upstream.json` binds the
exact three library members to the retained immutable Git origin, raw commit
and native tree listing under `third_party/upstream/lz4/1.12.0/`. The
[upstream-import policy](refactoring-governance.md#verified-upstream-imports)
independently checks the complete relation and exact current source bodies.
The publisher release archive digest is recorded in the origin observation;
the archive has not been acquired or shown equivalent by that proof. Historical
version 1.10.0, 1.11.0 and 1.11.1 provenance archives and checksums remain
unchanged.

The upstream release recommends updating before announced security advisories
for versions through 1.11.1. The source update does not assign a CVE disposition,
infer a runtime or performance result, or authorize distribution of additional
LZ4 components. The frame library and command-line tools are not imported;
their release features do not imply additional application capabilities.

## XZ Embedded

FlitzZip vendors the XZ Embedded decoder at upstream commit
`ae63ae3a36ed01724674e8f3d750dc47bf125410` for extract-only XZ compatibility.

- Upstream: <https://github.com/tukaani-project/xz-embedded>
- Commit date: 2024-12-30
- Source archive SHA-256: `def1cc76f59db117245670f334599d70406c5f8a3ea99fb79763a84803420abf`
- License: 0BSD, preserved at `third_party/xz_embedded/COPYING`

FlitzZip uses XZ Embedded only for single-file `.xz` extraction and
`.tar.xz`/`.txz` stream filters over the native TAR adapter. It is decode-only,
does not provide GPU acceleration, and is not an alternate FLZIP codec path.

The production copy under `third_party/xz_embedded/` contains only the
upstream-documented userspace embedding files plus narrow FlitzZip integration
hardening. The upstream source archive and checksum are stored under
`third_party/upstream/xz-embedded/ae63ae3a36ed01724674e8f3d750dc47bf125410/`
for provenance.

## Zstandard 1.5.7

FlitzZip builds an app-local Zstandard/libzstd `v1.5.7` runtime from the pinned
upstream source archive, with multithreading and legacy decoding enabled.

- Upstream: <https://github.com/meta/zstd>
- Release tag: `v1.5.7`
- Source archive SHA-256: `7897bc5d620580d9b7cd3539c44b59d78f3657d33663fe97a145e07b4ebd69a4`
- Win64 runtime package SHA-256: `acb4e8111511749dc7a3ebedca9b04190e37a17afeb73f55d4425dbf0b90fad9`
- Built DLL SHA-256: calculated at build time and embedded in the executable;
  a different runtime is rejected before loading.
- License: BSD, preserved at `third_party/zstd/LICENSE`.
- Immutable publisher source: `f8745da6ff1ad1e7bab384bd1f9d742439278e99`.
- Supplemental exact component notices: [part 1](../third_party/zstd/COMPONENT-NOTICES-1.txt)
  and [part 2](../third_party/zstd/COMPONENT-NOTICES-2.txt). These preserve
  the distinct Yann Collet legacy/xxHash, Tino Reichardt threading, and
  Yuta Mori libdivsufsort MIT notices as well as other publisher attribution.
  The source evidence covers 86 configured C/header/resource roles, including
  optional and preprocessor-disabled sources; it is not a linked-binary or
  commercial title determination. Both installed notice catalogs include them.

FlitzZip uses libzstd for bounded CPU-codec work: single-file
`.zst`/`.zstd` streams and `.tar.zst`/`.tzst` stream filters over the native
TAR adapter, and CPU Zstandard block candidates in native FLZIP archives.
It does not provide GPU acceleration.

The production copy under `third_party/zstd/` contains license texts, notice
source evidence, and FlitzZip runtime notes. CMake verifies the source archive, builds `libzstd.dll`
in the build directory with reproducible legacy-context and custom-allocation repairs
documented in `third_party/zstd/README.FLITZZIP.md`, and copies it beside each
executable. The original archives and license notices remain unchanged. The official
Win64 package remains pinned for independent CLI comparisons. FlitzZip loads
its built DLL only from the executable directory,
validates runtime version `10507` (`1.5.7`), and never shells out to `zstd.exe`.
The original source archive, official Win64 package, and checksums are stored
under `third_party/upstream/zstd/v1.5.7/` for provenance.

## LZMA SDK 26.06

FlitzZip vendors the minimal ANSI-C decoder subset from the official LZMA SDK
release `26.06` for extract-only 7z, LZMA-Alone, and lzip compatibility.

- Upstream: <https://www.7-zip.org/sdk.html>
- Release archive: <https://github.com/ip7z/7zip/releases/download/26.06/lzma2606.7z>
- SHA-256: `1d9da340870b12712e9068be178a4436fbad785486b62aed6e2aa88ea1e3bb65`
- License: public domain, as stated in `DOC/lzma-sdk.txt` inside the upstream
  archive

FlitzZip uses this SDK for read-only `.7z`, `.lzma`, and `.lz` extraction and
the `.tar.lz` stream adapter. Its explicit native CPU portfolio and density profiles additionally
build the immutable single-threaded raw LZMA2 and PPMd7z encoder subset
from the verified original source archive via `cmake/NativeSdkEncoders.cmake`.
The existing production decoder sources own exact raw frame restoration. It does not ship or
execute SDK sample tools, call `7z.exe`, create compatibility 7z files or
use the SDK as a GPU path. The
patched production copy is under `third_party/lzma_sdk/`, while the unmodified
upstream archive and checksum are stored under
`third_party/upstream/lzma-sdk/26.06/`. Earlier provenance remains in Git.

## Lhasa 0.6.0

FlitzZip vendors Lhasa release `0.6.0` for extract-only LHA/LZH compatibility.

- Upstream: <https://github.com/fragglet/lhasa>
- Release tag: `v0.6.0`
- Release commit: `75ed83559f23e9538e0045c62f53f77ab03d03d6`
- Source archive SHA-256: `9840154367f73e9d9c3196f944a121ab4d398d84e921c8fe8fca8a931274aed7`
- License: ISC, preserved at `third_party/lhasa/COPYING.md`

FlitzZip uses Lhasa only as an in-process LHA/LZH decoder and metadata reader.
It does not call Lhasa's extraction helper and does not shell out to `lha` or
other host tools. The FlitzZip adapter validates every decoded entry path,
rejects symlinks, checks payload CRC/size before destination writes, and
publishes files through the standard verified temporary-file path.

The production copy under `third_party/lhasa/` carries narrow local hardening
patches documented in `third_party/lhasa/README.FLITZZIP.md`. The unmodified
upstream source archive and checksum are stored under
`third_party/upstream/lhasa/0.6.0/` for provenance.

The native notice manifest additionally includes
[`third_party/lhasa/COMPONENT-NOTICES.txt`](../third_party/lhasa/COMPONENT-NOTICES.txt).
It retains the distinct exact Simon Howard ISC source notice blocks and the
existing ISC notice for the local compatibility header. It adds no new
license grant and does not replace the umbrella or source notices.

## wimlib 1.14.5

FlitzZip bundles the official wimlib release `1.14.5` Windows x64 runtime for
standalone WIM inspection, verification and restoration.

- Upstream: <https://wimlib.net/>
- Release package: <https://wimlib.net/downloads/wimlib-1.14.5-windows-x86_64-bin.zip>
- Complete upstream source: <https://wimlib.net/downloads/wimlib-1.14.5.tar.gz>
- Source archive SHA-256: `84221a3abd5b91228f15f8e6065c335a336237b5738197b75bf419eea561a194`
- Win64 runtime package SHA-256: `2f446d6fa3866582175f1a22a7be198eeee0aec7aba5b4e04ad25c99eae2d265`
- Extracted DLL SHA-256: `ba853ee1e3fc5f5798581f02e8e066ba07a0a2375f0bf444fe981431fd508495`
- Upstream header SHA-256: `3769368886f5efc0e62ae2ecd7270697c57e21639b35808f70def87cec9dadc6`
- Active header SHA-256: `d5f8365b08397fcf5d84abceacf7a5e238ff3daad01a15da91e453399867d8d2`
- License: GPL-3.0-or-later, selected from the upstream dual-license terms
  preserved at `third_party/wimlib/COPYING.txt` and
  `third_party/wimlib/COPYING.GPLv3.txt`. The alternative LGPL-2.1-or-later
  terms remain preserved at `third_party/wimlib/COPYING.LGPL.txt`. The Windows
  build does not link libntfs-3g, which would prohibit the LGPL option.
  The bundled libdivsufsort-lite notice is preserved at
  `third_party/wimlib/COPYING.libdivsufsort-lite.txt`.

FlitzZip uses wimlib only through an app-local dynamically loaded
`libwim-15.dll` and does not call `wimlib-imagex.exe`, DISM, PowerShell, shell
handlers, or host-installed WIM utilities. CMake verifies the runtime ZIP.
When the build-tree DLL is absent, CMake unpacks the ZIP into the build tree.
It checks the DLL's hash and copies the DLL beside each FlitzZip executable.
These checks establish file identity, not a trusted publisher. The adapter opens
WIM files read-only and rejects split WIM sets. Verification uses wimlib to
check decompressed resource hashes. Restoration validates all paths and
unsupported entry kinds, extracts into a private temporary directory, then
publishes approved regular files through FlitzZip's verified temporary-file
path.

The ZIP's `devel/wimlib.h` and the source archive's `include/wimlib.h` match.
The local `third_party/wimlib/wimlib.h` changes comments and renames the
20-byte array `sha1_hash` to `legacy_blob_digest`. The original adaptation in
`8aac3a9a` had SHA-256
`76ff273fb0c89fd2fd084f0467b1146afb3228db9372d4193432f13c2871f67e`.
A later project-name change affected five bytes in a comment, not a declaration.
[The provenance test](../tools/test_wimlib_provenance.py) reproduces both steps
from the pinned releases and compares the resulting bytes with the local header.

The unmodified complete source tarball is preserved beside the binary
provenance package. It contains the library sources, notices, configuration,
Makefiles, `README.WINDOWS.md` and `tools/windows-build.sh`. The upstream
Windows source build uses MinGW-w64 through MSYS2; it is not an MSVC build.
This does not change FlitzZip's Windows-native MSVC/HIP product build and does
not authorize WSL or installation of another toolchain during ordinary work.

The historical wimlib application route retains its existing AGPL-3.0 grant:
[GPLv3 section 13](https://www.gnu.org/licenses/gpl-3.0.html#section13) permits
their combination. The repository's mixed licensing index does not remove
those terms or establish new commercial title. wimlib retains its upstream
license and attribution. Historical distribution requirements follow
[GPLv3 section 6(d)](https://www.gnu.org/licenses/gpl-3.0.html#section6): the exact
application source and build scripts, this complete wimlib source tarball and
all required notices accompany the binary release in a checksummed source ZIP.
Release validation rejects a missing source member or changed wimlib archive,
and publication requires the validated source ZIP as well as the binaries.

Runtime checksum admission deliberately rejects changed DLL bytes. A recipient
rebuilding with a modified library updates that build's wimlib package and DLL
hash pins in `CMakeLists.txt` and rebuilds the application, preserving the ABI
and app-local loading. Preserve the canonical upstream provenance archives and
integrity checks in distributed builds. No modified-library rebuild is claimed
by the ordinary qualification of the unmodified upstream runtime.

## AMD HIP SDK

FlitzZip is built against AMD HIP SDK for Windows. AMD's Windows HIP deployment
guidance says the HIP runtime is supplied by the AMD GPU driver, while ISV
packages may distribute additional dynamically linked HIP SDK libraries they
use. FlitzZip currently links only against the HIP runtime import library and
does not redistribute the HIP runtime DLL.

The release manifest records the runtime DLL name observed at build time so the
installer, portable package, and support diagnostics can report dependency state
clearly.

## GPU Compression Libraries

Alternative GPU-compute and compression backends are evaluated in
`docs/compression-backend-evaluation.md`. The production boundary remains AMD
HIP. hipCOMP-core is tracked as a research candidate only while its upstream
README labels it early-access technology preview and not recommended for
production workloads.

## Adapted Development Tools

`tools/cocoindex_agent_search.py` is adapted from the MIT-licensed
`scripts/cocoindex_agent_search.py` in
[strmt7/VulnerabilityScreener](https://github.com/strmt7/VulnerabilityScreener).
Its original copyright and full permission notice are preserved in
`third_party/notices/VulnerabilityScreener-MIT.txt`. It is development tooling,
not a shipped runtime dependency or a product scanner.

Benchmark-tool execution and result-publication decisions are recorded
separately in [Benchmark Permissions And Tool Selection](benchmark-permissions.md).
They do not grant permission to redistribute comparator binaries with FlitzZip.

Native CPU coverage uses development-only OpenCppCoverage 0.9.9.0 under GPL-3.0.
The [coverage guide](code-coverage.md) records its official source, pinned
installer/runtime identities, scope, and isolated installation. Its binaries
are not included in FlitzZip packages. Codecov receives measured coverage
reports through the pinned GitHub Action; neither tool is a product dependency.

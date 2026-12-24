# Archive Format Support And Research

Research checked on 2026-06-17. Format-ordering research was refreshed on
2026-06-20.

FlitzZip is first a native AMD HIP `.flzip` application. Compatibility formats
must not change that boundary. A compatibility format is accepted only when it
has a direct in-process parser/writer path, clear resource limits, and the same
pre-write path validation used by FLZIP.

## Sources

Primary and project-owned sources reviewed:

- 7-Zip: <https://www.7-zip.org/>
- 7-Zip LZMA SDK: <https://www.7-zip.org/sdk.html>
- WinRAR: <https://www.win-rar.com/>
- WinZip format guide: <https://www.winzip.com/en/learn/file-formats/>
- WinZip supported-format table: <https://kb.winzip.com/en/130365>
- PeaZip: <https://peazip.github.io/>
- PeaZip source matrix: <https://github.com/peazip/PeaZip/>
- Keka: <https://www.keka.io/en/>
- The Unarchiver: <https://theunarchiver.com/>
- libarchive: <https://www.libarchive.org/>
- GNU binutils ar: <https://sourceware.org/binutils/docs/binutils/ar.html>
- ARJ technical information: <https://www.opennet.ru/docs/formats/arj.txt>
- ARJ format reference mirror: <https://www.fileformat.info/format/arj/corion.htm>
- Open-source ARJ implementation overview: <https://arj.sourceforge.net/>
- ARC format reference mirror: <https://www.fileformat.info/format/arc/corion.htm>
- ARC format implementation notes: <https://www.virtualdub.org/blog2/entry_345.html>
- Nomarch ARC extractor overview: <https://www.svgalib.org/rus/nomarch.html>
- Lzip manual and format specification: <https://www.nongnu.org/lzip/manual/lzip_manual.html>
- Lzip compressed-format Internet-Draft: <https://datatracker.ietf.org/doc/draft-diaz-lzip/>
- GNU cpio manual: <https://www.gnu.org/software/cpio/manual/>
- FreeBSD cpio format manual: <https://man.freebsd.org/cgi/man.cgi?query=cpio&sektion=5>
- CPGZ file extension reference: <https://fileinfo.com/extension/cpgz>
- RFC 2045 Base64 content-transfer encoding: <https://datatracker.ietf.org/doc/html/rfc2045>
- GNU/Arch uuencode Base64 wrapper notes: <https://man.archlinux.org/man/uuencode.5.en>
- RFC 1741 MIME Content Type for BinHex Encoded Files: <https://datatracker.ietf.org/doc/html/rfc1741>
- BinHex 4.0 format and CRC notes: <https://files.stairways.com/other/binhex-40-specs-info.txt>
- MacBinary II standard notes: <https://files.stairways.com/other/macbinaryii-standard-info.txt>
- MacBinary format analysis and primary-source index: <https://ciderpress2.com/formatdoc/MacBinary-notes.html>
- Microsoft MacBinary attachment interoperability notes: <https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-oxcmail/ec1a8b63-ae1e-47d2-ba3e-473a4b27eb45>
- XXEncode manual page mirror with historical variant notes: <https://www.math.utah.edu/~beebe/support/myman2html/testdata/okay/xxencode.html>
- XXEncode alphabet and legacy line-structure notes: <https://nerdmosis.com/tools/encode-and-decode-uuencode-xxencode>
- bzip2/libbzip2: <https://sourceware.org/bzip2/>
- XZ Embedded: <https://github.com/tukaani-project/xz-embedded>
- Zstandard/libzstd: <https://github.com/meta/zstd>
- Zstandard RFC 8878: <https://www.rfc-editor.org/rfc/rfc8878>
- Lhasa LHA/LZH library: <https://github.com/fragglet/lhasa>
- wimlib Windows Imaging library: <https://wimlib.net/>
- XAR/libxar project: <https://github.com/mackyle/xar>
- Microsoft Cabinet SDK/FDI API: <https://learn.microsoft.com/en-us/windows/win32/devnotes/fdi>
- RPM package format v4: <https://rpm-software-management.github.io/rpm/manual/format_v4.html>
- NanaZip: <https://github.com/M2Team/NanaZip>
- GNOME File Roller: <https://gitlab.gnome.org/GNOME/file-roller>
- KDE Ark: <https://apps.kde.org/ark/>
- PowerArchiver: <https://www.powerarchiver.com/>
- IZArc: <https://www.izarc.org/>
- BetterZip: <https://betterzip.app/library/betterzip/docs/archive-types/>
- Xarchiver: <https://xarchiver.sourceforge.net/>
- Microsoft Windows archive support: <https://support.microsoft.com/en-us/windows/zip-and-unzip-files-8d28fa72-f2f9-712f-67df-f80cf89fd4e5>
- GNU tar format and compression suffix behavior: <https://www.gnu.org/software/tar/manual/>
- libarchive supported formats overview: <https://www.libarchive.org/>
- libarchive source-supported formats matrix: <https://github.com/libarchive/libarchive/>
- IANA media type registration procedures and registry: <https://www.iana.org/assignments/media-types/media-types.xhtml>
- RFC 8878 Zstandard media type registration: <https://www.rfc-editor.org/rfc/rfc8878>
- Express Zip: <https://www.nchsoftware.com/zip/index.html>
- Ashampoo ZIP Free: <https://www.ashampoo.com/en-us/zip-free/detail>

Secondary sources were used only where a current vendor page did not publish a
complete format matrix:

- B1 Free Archiver overview: <https://en.wikipedia.org/wiki/B1_Free_Archiver>
- ALZip store listing: <https://apps.microsoft.com/detail/9wzdncrdct3q>
- Zipware help/news: <https://www.zipware.org/>
- jZip review and format table: <https://www.lifewire.com/jzip-review-1356305>

An additional official help corpus from a mature Windows archive application was
reviewed on 2026-06-17 only as an external audit checklist. The product name,
URLs, and text are intentionally not recorded in this repository; only the
resulting engineering implications are kept in `docs/product-behavior-audit.md`.

These tools consistently cluster around real archive/container formats:
ZIP, ZIPX, 7z, RAR, TAR, GZIP, BZIP2, XZ, LZMA, lzip, Zstandard, CAB, ISO, AR, CPIO, CPIO.GZ, ARJ, ARC,
LHA/LZH, WIM, XAR, DEB, RPM, Base64, BinHex, MacBinary, XXEncode, UUencode, and legacy Unix Compress `.Z`. FlitzZip's
compatibility scope is limited to real archive/container formats with explicit
product behavior.

The 2026-06-17 twenty-tool review also shows recurring gaps that are not yet
implemented as product support: full RAR, broader ZIPX method coverage, DMG/UDF
and virtual-disk readers, MSI/NSIS/CHM package readers, StuffIt-family readers,
ZOO/ACE/SQX/BH/EGG/ALZ/B1/PAQ/ZPAQ families, split-volume discovery, and
MIME multipart handling. Each remains a backend-by-backend implementation item;
FlitzZip must not expose those names as supported until there is an in-process
parser, a security contract, and tests.

## Format Ordering Method

There is no defensible public source that gives a precise universal popularity
ranking for archive extensions across Windows desktop users, Linux/Unix package
users, enterprise file exchange, and scientific datasets. FlitzZip therefore
uses a stable weighted proxy instead of pretending to know an exact count:

1. Native operating-system exposure and default user familiarity.
2. Standards maturity or registration evidence, including IANA/RFC status where
   applicable.
3. Breadth of maintained in-process open-source tooling support.
4. Recurrence in mature archive applications and platform package workflows.
5. FlitzZip product-native relevance: `.flzip` is pinned first because it is the
   AMD HIP product path; the proxy order applies to every remaining standard
   format row.
6. Alias clarity inside a family: canonical extension first, then common short
   aliases, with exactly one visible extension per row.

The Compress selector is extension-specific and ordered by that proxy:

| Rank | Visible entry | Backend family |
| ---: | --- | --- |
| 1 | `FlitzZip (.flzip)` | Native AMD HIP FLZIP |
| 2 | `ZIP (.zip)` | ZIP |
| 3 | `TAR.GZ (.tar.gz)` | TAR over Gzip |
| 4 | `TAR.GZ (.tgz)` | TAR over Gzip |
| 5 | `TAR (.tar)` | TAR |
| 6 | `Gzip (.gz)` | Gzip |
| 7 | `Zstandard (.zst)` | Zstandard |
| 8 | `Zstandard (.zstd)` | Zstandard |
| 9 | `TAR.ZST (.tar.zst)` | TAR over Zstandard |
| 10 | `TAR.ZST (.tzst)` | TAR over Zstandard |
| 11 | `TAR.BZ2 (.tar.bz2)` | TAR over Bzip2 |
| 12 | `TAR.BZ2 (.tbz2)` | TAR over Bzip2 |
| 13 | `TAR.BZ2 (.tbz)` | TAR over Bzip2 |
| 14 | `Bzip2 (.bz2)` | Bzip2 |
| 15 | `CPIO (.cpio)` | CPIO |
| 16 | `CPIO.GZ (.cpio.gz)` | CPIO over Gzip |
| 17 | `CPIO.GZ (.cpgz)` | CPIO over Gzip |
| 18 | `Unix AR (.ar)` | AR |
| 19 | `Unix Compress (.Z)` | Unix Compress |

The startup default remains `FlitzZip (.flzip)` because FlitzZip is primarily a
native GPU archive application. Existing settings written before the
extension-specific selector are migrated by exact old default extension, so a
saved `.cpgz` row remains `.cpgz` after migration instead of becoming
`.cpio.gz`.

Extract auto-detection uses the same extension-specific display rows whenever a
filename extension is present. Magic-only detection falls back to the canonical
row for the detected backend family. Public GUI labels must never show grouped
extension lists such as `.tar.gz, .tgz`; grouped alias lists are allowed only in
engineering documentation that describes backend support.

## Top-Tool Format Research Matrix

This matrix records what the reviewed tools expose at a product level. Package
and application-container aliases are intentionally omitted unless they are
already real archive/package formats in FlitzZip's matrix.

| Tool | Write/create formats observed | Read/extract formats observed | FlitzZip implication |
| --- | --- | --- | --- |
| 7-Zip | 7z, XZ, BZIP2, GZIP, TAR, ZIP, WIM | Adds AR, ARJ, CAB, CPIO, DMG, ISO, LHA/LZH, LZMA, RAR, RPM, UDF, VHD/VHDX, VMDK, XAR, Z and others | Strong baseline for ZIP/TAR/GZIP/XZ/BZIP2/LZMA/WIM recognition; RAR remains read-only candidate |
| NanaZip | 7-Zip-derived Windows app; use 7-Zip's core families as the baseline | 7-Zip-derived Windows app; format surface tracks the 7-Zip lineage plus NanaZip-specific codecs over time | Treat as a modern Windows UX reference, not a separate backend source |
| WinRAR | RAR and ZIP | RAR, ZIP, CAB, ARJ, LZH, TAR, GZ/TGZ, XZ, BZ2/TBZ, UUE, 7Z, Z, ISO | RAR write is not planned; read-only RAR needs licensing/security review |
| WinZip | ZIP/ZIPX, LHA/LZH, UUE | ZIP/ZIPX plus RAR, 7z, TAR, GZIP, VHD, XZ and other common formats | ZIPX is a compatibility target only after a vetted backend exists |
| PeaZip | 7Z, ARC, Brotli, BZ2, GZ, PEA, TAR, WIM, XZ, ZIP, Zstandard and others | Very broad read matrix including 7Z, ACE, ARJ, Brotli, BZ2, CAB, CPIO, DEB, GZ, ISO, LHA/LZH, RAR, RPM, TAR, WIM, XZ, ZIP, ZIPX, Zstandard | Confirms that broad recognition should be separate from implementation claims |
| Keka | 7Z, ZIP, TAR, Zstandard, GZIP, BZIP2 | 7Z, ZIP, RAR, TAR, GZIP, BZIP2, XZ, Zstandard, ISO, LZMA, CAB, MSI, CPIO and others | Single-stream formats are common create targets but must stay single-file in FlitzZip |
| The Unarchiver | Extract-only product | ZIP, ZIPX, RAR, TAR variants, 7z, LHA/LZH, StuffIt-family and many legacy formats | Read-only UX reference; not a write-support model |
| libarchive/bsdtar | TAR, PAX, CPIO, ZIP, XAR, AR, ISO, mtree, shar with compression filters | TAR, PAX, CPIO, ZIP, XAR, LHA/LZH, AR, CAB, RAR, ISO and filters including gzip, bzip2, lzip, xz, lzma, compress | Best candidate family for future broad in-process compatibility after license/build review |
| GNOME File Roller | Depends on installed backends; common set includes TAR variants, ZIP, XZ | Broad backend-driven extraction including TAR variants, ZIP, XZ and many package/archive formats | Backend-wrapper model is not acceptable for FlitzZip production paths |
| KDE Ark | Backend-driven create/modify/extract for common formats | TAR, GZIP, BZIP2, RAR, ZIP, 7z, CD images and more when backends exist | Useful UX reference; backend dependency model is not acceptable |
| PowerArchiver | ZIP and 7Z highlighted; product advertises 60+ formats | 60+ formats including ZIP, 7Z, RAR, TAR, ISO, CAB and legacy/proprietary formats | Enterprise comparison point; broad claims need explicit backend proof in FlitzZip |
| IZArc | ZIP/RAR/7Z/ISO-focused product surface with 40+ format claim | 40+ formats including ZIP, RAR, 7Z, ISO and legacy formats | Legacy breadth does not justify unsupported parser risk |
| B1 Free Archiver | B1 and ZIP | B1, ZIP, RAR, 7z, GZIP, TAR.GZ, TAR.BZ2, ISO and other popular formats | B1 is low-priority until an open, maintained backend exists |
| Zipware | ZIP-focused creation | Major archive formats including ZIP, RAR and 7z | Confirms ZIP/RAR/7z expectations for Windows users |
| ALZip | EGG and other advertised archive outputs | 40+ formats including EGG, 7z and RAR | Proprietary EGG/ALZ formats stay recognition-only unless a vetted parser exists |
| BetterZip | ZIP, TAR, TGZ, TBZ, TXZ, 7-ZIP, DMG, Zstandard, Brotli, optional external RAR | Adds ARJ, LHA/LZH, ISO, CHM, CAB, CPIO/CPGZ, DEB, RPM, StuffIt-family, BinHex, MacBinary, GZip, BZip2, WIM | Confirms Zstandard/Brotli interest, but external RAR is not a FlitzZip model |
| Xarchiver | Frontend over installed tools for common archive formats | 7z, ARJ, BZIP2, GZIP, RAR, LHA/LZH, LZMA, LZOP, DEB, RPM, TAR, ZIP | Wrapper design is explicitly rejected for production support |
| Windows 11 Explorer | Built-in shell compression/decompression for selected formats; encrypted archive handling is limited | ZIP and newer built-in support for additional formats such as 7z, with encryption limitations | FlitzZip must be clearer and safer than shell support, especially for encrypted/unsupported cases |
| Express Zip | ZIP-focused creation with compression-level controls | ZIP, RAR, CAB, TAR, 7Z, ISO, GZIP, ZIPX, LZH, ARJ and related formats | Confirms that compression-level UX must not be confused with unsupported format methods |
| Ashampoo ZIP Free | ZIP, 7-ZIP, CAB, TAR variants, LHA/LZH | Broad extraction set including RAR, ZIPX, ARJ, ARC, ACE, MSI, NSIS, CHM, DMG, RPM, CPIO, VHD, XAR, LZMA, LZH, SquashFS, CramFS, Z, ZOO, WIM, ISO/UDF | Confirms that broad legacy claims require backend-by-backend proof and recognition-only honesty |
| jZip | 7Z, BZ2, GZ, TAR, ZIP | 7Z, ARJ, BZ2, CAB, CPIO, DEB, GZ, ISO, LHA/LZH, RAR, RPM, TAR, WIM, Z, ZIP and more | Legacy reference only; no backend or UX copying |

## Current Product Matrix

The explicit CPU structured profile requires version 12 for its earlier
subtypes or version 15 for a selected channel-lag subtype. The complete CPU portfolio may select raw LZMA2
requiring version 13. The separate density profile may additionally
select PPMd requiring version 14. The explicit packed-density
profile needs version 16 only when a bounded group wins. The explicit
compact-index option needs version 17 only when its metadata representation
wins; it composes with existing CPU profiles and exact deduplication.
The separate version-18 CPU history profile stores ordered snapshot roots
using literal slabs and bounded earlier-original references, retaining its
complete packed-plus-compact incumbent when the history candidate does not win.
The separate practical history profile uses faster standard slabs and its
own exact streaming-deduplication/compact-index incumbent.
Earlier compatible
archives remain readable;
required-HIP operations refuse CPU-only blocks. See the
[native format contract](native-flzip-format.md) and
[structured block layout](native-structured-block.md),
[raw LZMA2 method](native-lzma2-block.md) and
[PPMd method](native-ppmd-block.md).

The table lists public archive operations. Verify checks the fields that the
format provides. For write verification and filename-encoding choices, query
`flitzzip_cli formats --operations` or `flitzzip_cli formats --json`.

| Format | Create | Inspect | Verify | Extract | Backend |
| --- | --- | --- | --- | --- | --- |
| `.flzip` | Yes | Yes | Yes | Yes | FlitzZip native CPU codec (versions 1–18; opt-in structured, LZMA2, PPMd, packed groups, compact index and history) and optional AMD HIP backend |
| `.zip` | Yes | Yes | Yes | Yes | vendored miniz 3.1.2 |
| `.zipx` | No | Yes | Yes | Yes | vendored miniz 3.1.2 ZIP reader; unsupported ZIPX methods fail explicitly |
| `.tar` | Yes | Yes | Yes | Yes | native bounded TAR adapter |
| `.tar.gz`, `.tgz` | Yes | Yes | Yes | Yes | native TAR stream adapter over vendored miniz 3.1.2 raw deflate |
| `.tar.bz2`, `.tbz`, `.tbz2` | Yes | Yes | Yes | Yes | native TAR stream adapter over vendored libbzip2 1.0.8 |
| `.tar.xz`, `.txz` | No | Yes | Yes | Yes | native TAR stream adapter over vendored XZ Embedded |
| `.tar.lz`, `.tlz` | No | Yes | Yes | Yes | native TAR stream adapter over lzip wrapper checks and vendored LZMA SDK 26.06 |
| `.gz` | Yes | No | Yes | Yes | vendored miniz 3.1.2 raw deflate |
| `.bz2` | Yes | No | Yes | Yes | vendored libbzip2 1.0.8 |
| `.xz` | No | No | Yes | Yes | vendored XZ Embedded |
| `.lzma` | No | No | Yes | Yes | vendored LZMA SDK 26.06 decoder with FlitzZip path/publish pipeline |
| `.lz` | No | No | Yes | Yes | native lzip wrapper checks over vendored LZMA SDK 26.06 decoder |
| `.Z` | Yes | No | Yes | Yes | native bounded Unix Compress LZW adapter |
| `.b64` | No | No | No | Yes | native bounded Base64 adapter with strict padding and optional wrapper-header validation |
| `.hqx` | No | No | No | Yes | native bounded BinHex 4.0 adapter with strict HQX alphabet, RLE expansion, path-safe header names, and header/data/resource CRC validation |
| `.macbin`, header-detected `.bin` | No | No | No | Yes | native bounded MacBinary adapter with path-safe header names, data/resource extent validation, and MacBinary II/III header CRC validation |
| `.xxe` | No | No | No | Yes | native bounded common XXEncode adapter with strict alphabet and path-safe begin-line handling |
| `.uue`, `.uu` | No | No | No | Yes | native bounded UUencode adapter with path-safe begin-line handling |
| `.cpio` | Yes | Yes | Yes | Yes | native SVR4 new ASCII CPIO adapter |
| `.cpio.gz`, `.cpgz` | Yes | Yes | Yes | Yes | native CPIO stream adapter over vendored miniz 3.1.2 raw deflate |
| `.ar` | Yes | Yes | Yes | Yes | native Unix AR adapter |
| `.deb` | No | Yes | Yes | Yes | native AR-based Debian outer-container adapter |
| `.iso` | No | Yes | Yes | Yes | native basic ISO 9660 adapter |
| `.rpm` | No | Yes | Yes | Yes | native RPM package adapter over CPIO payloads |
| `.cab` | No | Yes | Yes | Yes | native CAB metadata scanner plus Windows FDI |
| `.7z` | No | Yes | Yes | Yes | vendored LZMA SDK 26.06 ANSI-C decoder and shared miniz raw Deflate |
| `.lha`, `.lzh` | No | No | Yes | Yes | vendored Lhasa 0.6.0 decoder with FlitzZip path/publish pipeline |
| `.wim` | No | Yes | Yes | Yes | bundled app-local wimlib 1.14.5 runtime with FlitzZip path/publish pipeline |
| `.swm` | No | No | No | No | recognized split-WIM parts awaiting multipart reference handling |
| `.xar` | No | Yes | Yes | Yes | native bounded XAR subset parser over vendored miniz 3.1.2 zlib inflate |
| `.rar` | No | No | No | No | recognized RAR format awaiting a read-only backend |
| `.tar.zst`, `.tzst` | Yes | Yes | Yes | Yes | native TAR stream adapter over bundled app-local libzstd 1.5.7 runtime |
| `.zst`, `.zstd` | Yes | No | Yes | Yes | bundled app-local libzstd 1.5.7 runtime |
| `.arj` | No | No | Yes | Yes | native bounded ARJ adapter for stored regular files/directories; compressed methods fail explicitly |
| `.arc`, `.ark` | No | No | Yes | Yes | native bounded SEA ARC adapter for method-1/method-2 regular files; compressed methods and unrelated `.arc` families fail explicitly |

The CLI exposes this matrix with:

```powershell
build\Release\flitzzip_cli.exe formats --operations
build\Release\flitzzip_cli.exe identify archive.tar
```

`extract` defaults to format auto-detection. Unsupported recognized formats fail
with a clear "recognized but not yet implemented" error. FlitzZip does not
silently shell out to external archive utilities and does not fall back between
formats.

FLZIP, ZIP and supported ZIPX accept `extract --member` for one exact file.
Use the case-sensitive archive path from `inspect --json`.
[CLI options](cli.md#commands-and-options)

The `.zipx` extension is detected separately because users see it as a distinct
archive family, but the current implementation routes only ZIP-compatible
container records through the miniz ZIP reader. ZIPX archives that require
compression methods outside the vendored backend fail explicitly instead of
being reinterpreted as native FLZIP or silently decoded by a host utility.

Standalone `.gz` extraction writes one file named from the archive path.
FlitzZip joins concatenated Gzip members in order and validates each member's
CRC32, decoded size and header checksum when present. Optional original names
have no effect on the output path. Gzip creation writes one member. TAR.GZ and
CPIO.GZ take their directory entries from the decoded TAR or CPIO stream,
including when a record spans Gzip member boundaries.

Standalone Gzip, Bzip2, Zstandard, XZ and lzip also support `verify`. The command
drains the same decoder to its validated end and reports the decoded byte count.
The five compressed TAR variants verify through their first metadata and
wrapper pass. The reported byte count covers regular file data. Integrity
checks follow the wrapper, including checksums when supplied by the format.

Standalone `.bz2` extraction writes one file named from the archive path.
Successive Bzip2 members are decoded in order, and each member's checksums are
validated. Bzip2 creation writes one member. TAR.BZ2 uses the decoded TAR entry
table and validates the complete stream before its extraction pass.

Single-file `.xz` extraction uses
the archive filename to derive one safe output path and supports concatenated XZ
streams with CRC64 verification. `.tar.xz`/`.txz` routes the decoded stream
through the native TAR scanner, so all TAR paths are validated before output is
published. XZ creation remains disabled until FlitzZip has a vetted in-process
encoder path that passes the same dependency and scanner gates.

FlitzZip extracts and verifies legacy LZMA-Alone `.lzma` streams. Extraction
derives the single output filename from the archive path. Readback uses the
same bounded decoder, counts all decoded bytes and checks the stream ending.
An unknown decoded size requires an end marker. A known size can use a marked
or markerless ending. The format has no embedded checksum. A trusted expected
SHA-256 can verify the identity of the full archive.

Single-file `.lz` extraction derives one safe
output path from the archive filename. The lzip wrapper is validated around the
vendored LZMA decoder: each member must use version 1, a valid coded dictionary
size, an EOS-terminated LZMA stream, matching CRC32, matching uncompressed data
size, and matching member size. Concatenated lzip members are accepted for
single-file streams and exposed as one continuous output. `.tar.lz`/`.tlz`
routes the decoded stream through the native TAR scanner, so TAR paths are
validated in a full first pass before destination writes.

Zstandard support is single-file when used as `.zst` or `.zstd`. FlitzZip loads
the FlitzZip-built libzstd 1.5.7 DLL from the executable directory, validates
the runtime version, creates frames with the libzstd content checksum enabled,
and extracts through a bounded-window streaming decoder. `.tar.zst`/`.tzst` is
multi-entry because the TAR stream supplies the entry table; FlitzZip validates
the decompressed TAR metadata in one Zstandard pass before extracting in a
second pass.

Unix Compress support is intentionally single-file when used as `.Z`.
FlitzZip writes block-mode 16-bit `.Z` streams and extracts valid block-mode or
non-block-mode streams with declared widths from 9 through 16 bits. Code groups
align relative to the start of the active width segment. The reader also supports
the earlier FlitzZip writer's absolute alignment. When both interpretations pass
validation, verification and extraction require [explicit layout selection](troubleshooting.md#unix-compress-reports-ambiguous-alignment).
Verification reads and counts the decoded stream without creating a file. The
format has no built-in payload checksum or decoded length. Extraction derives
the single output filename from the archive path.

Base64 support is extract-only when used as `.b64`. FlitzZip accepts a bounded
`begin-base64` wrapper so the original file name can be validated on extraction,
and it also accepts raw RFC-style `.b64` payloads by deriving the output filename
from the archive path, preserving its native Unicode filename. Wrapper-header
names retain the format's existing legacy encoding. It rejects invalid alphabet characters,
partial quanta, malformed padding, payload data after padding, overlong lines,
unsafe wrapper filenames, overwrite attempts, and trailing data after the
wrapper trailer. Base64 has no intrinsic checksum, so optional SHA-256 remains
the strong end-to-end archive-file integrity check.

BinHex support is extract-only and data-fork-only when used as `.hqx`. The
adapter requires the standard BinHex 4.0 transfer comment, decodes only the
documented HQX alphabet plus whitespace, expands the `0x90` RLE layer without
unbounded buffering, validates the header, data-fork, and resource-fork CRCs,
and publishes only the data fork. Resource-fork bytes are decoded and
CRC-validated because they are part of the stream integrity contract, but they
are not written to Windows output paths. Header filenames must pass the same
path-safety validation used by archive entries before a private temporary output
file is opened. Segmented mail-style multipart handling and BinHex creation are
not exposed until their exact product contract and tests are deliberately added.

MacBinary support is extract-only and data-fork-only. FlitzZip recognizes
`.macbin` by extension and recognizes ambiguous `.bin` files only when the
128-byte header carries a valid MacBinary II/III version or `mBIN` marker plus a
matching header CRC. Extraction validates the header zero fields, path-safe
ASCII filename, signed fork lengths, optional secondary-header skip, data fork
extent, resource fork extent, and optional comment extent before publishing the
data fork. Resource-fork bytes and classic Finder metadata are not published on
Windows; they are treated as bounded metadata whose declared extent must fit in
the source stream. MacBinary I streams without a header CRC remain accepted only
when explicitly selected by `.macbin` extension or `--format macbinary`, not by
generic `.bin` extension alone.

XXEncode support is extract-only when used as `.xxe`. FlitzZip extracts one file
from the begin-line filename only after that name passes the same
path-safety validation used by archive entries. Extension-based `.xxe` detection
is authoritative for short streams because short non-empty XXEncode payloads are
not always distinguishable from UUencode by magic alone. Extensionless detection
is therefore conservative and only classifies clear XXEncode markers such as a
full-length `h` payload line or the `+` zero-length terminator. The adapter
tolerates a bounded mail-style preamble, rejects overlong lines, malformed
payload data, missing end markers, unsafe paths, overwrite attempts, and
non-whitespace trailing data, and publishes output only through the verified
temporary-file path. Historical post-end byte-count and CRC trailer variants are
not accepted until the exact trailer syntax and checksum contract are added with
tests. For the common stream form, optional SHA-256 remains the strong
end-to-end archive-file integrity check.

UUencode support is extract-only when used as `.uue` or `.uu`. FlitzZip extracts
one file from the begin-line filename only after that name passes the same
path-safety validation used by archive entries. The adapter tolerates a bounded
mail-style preamble, rejects overlong lines, malformed payload data, missing end
markers, unsafe paths, and non-whitespace trailing data, and publishes output
only through the verified temporary-file path. UUencode has no intrinsic
checksum, so optional SHA-256 remains the strong end-to-end archive-file
integrity check.

CPIO support covers the SVR4 new ASCII formats with magic values `070701` and
`070702`. Creation writes `070701`. Extraction accepts both variants and verifies
the simple payload checksum for `070702` before output. The adapter supports
regular files and directories only; symbolic links, hard-link metadata, devices,
FIFOs, and other special entries are rejected until FlitzZip has a dedicated
policy and UI for those objects.

CPIO.GZ support treats `.cpio.gz` and `.cpgz` as Gzip-filtered CPIO streams.
The extension receives compound-format priority over generic `.gz` detection so
the CLI and GUI route it to the archive adapter instead of the single-file Gzip
path. Extraction performs one decompression pass to validate the complete inner
CPIO entry set and all Gzip trailers, then a second decompression pass to publish
the validated entries. Verification uses just the first pass, without staging
any decoded data on disk.

AR support covers Unix archive files with the global `!<arch>` magic. Creation
writes BSD long-name members so nested paths are preserved without a separate
string table. Extraction accepts simple member names, BSD `#1/<length>` names,
and GNU `//` string-table references. Leading BSD/Darwin symbol tables are
recognized after resolving their names, including 64-bit variants. Later
ordinary members with those names remain files. Terminal BSD NUL name padding
is framing and never enters a filename or file payload. Creation refuses a
reserved leading symbol-table name before staging output; later and nested
ordinary files with those basenames remain supported.
The adapter supports regular-file members only because AR has no
portable directory entry model.

Plain TAR and the Gzip, Bzip2, XZ, Lzip and Zstandard TAR readers decode raw
USTAR names and GNU long names using the current Windows ANSI code page by
default. Select **UTF-8** in Extract or use `--name-encoding utf8` with
`inspect`, `verify` and `extract` for raw names written in UTF-8. A PAX
`path` takes precedence. It uses UTF-8 by default and the system encoding
when its effective `hdrcharset` is `BINARY`. The filtered extraction pass
uses the same choice as its initial inventory.

CPIO, CPIO.GZ, AR, and the DEB/RPM wrapper routes default to strict UTF-8
member names, matching FlitzZip's CPIO and AR writers. These containers do not
provide a per-member encoding declaration in the supported layouts. For legacy
archives, select **Windows ANSI** in Extract's **Member name encoding** field,
or pass `extract --name-encoding system`; this explicitly uses the current
Windows ANSI code page. `--name-encoding utf8` selects the default explicitly.
The option is not accepted by the CLI for unrelated formats; the GUI enables
it only for eligible queue selections and applies it only to eligible members
of mixed-format jobs. The selected policy is captured for extraction and archive
verification, including quarantine extraction. It is not automatic detection:
archives from a different legacy code page need a matching system configuration
or conversion using their known original encoding.

Names are decoded before path/collision validation, with raw and decoded byte
limits. Invalid UTF-8 fails explicitly instead of creating replacement or
ANSI-misinterpreted filenames. AR byte offsets and CPIO padding use original
encoded lengths; both CPIO.GZ passes use the same selected decoder. Portable
test builds support UTF-8; Windows ANSI mode is unavailable off Windows.

Debian package files are AR containers. FlitzZip inspects, verifies and
extracts the outer package members through the same bounded AR adapter. It does not install packages, execute maintainer scripts, or
silently unpack nested `control.tar.*` or `data.tar.*` members into the
destination. Nested package inspection needs a separate UI and security policy.

FlitzZip inspects, verifies and extracts supported RPM packages. It parses the
lead, signature header, package header and payload metadata in process. Supported
payloads are CPIO streams stored directly or compressed with Gzip, Bzip2, XZ or
Zstandard. Inspection and verification read the payload from the pinned package
and complete CPIO and wrapper validation without temporary payload files.
Extraction validates stored CPIO in place and restores files from their package
offsets. Compressed extraction finishes the decoder into one private CPIO file.
Both paths use the native CPIO checks before publication.
These are archive operations on package contents. Package installation, scripts
and signature trust belong to the package manager.

CAB inspection, verification and extraction share the cabinet header, folder
table, file record and data-block extent checks. Inspection reports regular
files and declared sizes without decompressing data. Verification uses Windows
FDI to decode all declared members without creating extracted files. Direct
extraction performs that same readback before writing files. Staged extraction
decodes once into its private destination and publishes after the pass succeeds.
The decoder's member names, declared encodings and sizes must match the scanned
metadata. A cabinet must be self-contained. The CAB UTF-8 attribute
controls filename decoding, and unmarked names use the Windows legacy code page.

FlitzZip uses the public-domain LZMA SDK 26.06 ANSI-C decoder in process for
7z inspection, verification and extraction. It normalizes filenames from SDK
UTF-16 metadata and validates the whole path set. `verify` decodes files under
the existing allocation budget and checks their declared sizes and available
CRCs. Extraction runs the same checks before a second pass publishes files and
directories. Encrypted and unsupported 7z methods fail explicitly.

ARJ verification and extraction support stored regular-file and directory
entries. The native parser validates the `0x60 0xEA` header id,
the 2600-byte basic-header size limit, basic and extended header CRCs,
member paths, entry counts, total decoded bytes, and stored payload CRCs before
destination writes. Encrypted entries, multi-volume entries, compressed methods,
volume labels, backup chapters, and SFX-prefixed header searching fail
explicitly until a later increment adds a vetted decoder path and tests.

SEA ARC/ARK verification and extraction support the historical SEA ARC
file family. The reader distinguishes it from web-archive, game-resource and
FreeArc files that also use `.arc`. The native parser accepts only unpacked method 1 and
method 2 regular-file entries, validates the sequential `0x1A` header marker,
fixed 13-byte member name field, declared payload extent, CRC-16/ARC payload
checksum, archive-wide path set, and final `0x1A 0x00` end marker before
destination writes. Compressed ARC methods 3 through 9 fail explicitly until a
later increment adds a vetted decoder path and tests.

FlitzZip verifies and extracts LHA/LZH archives. The embedded Lhasa 0.6.0
decoder reads the headers and checks each regular file's decoded size and CRC.
Verification runs that readback without creating a destination. FlitzZip
validates the complete member path set and owns publication during extraction.
Symlinks are rejected, and decoded parent-directory path components are
preserved so the FlitzZip validator can reject malicious entries instead of
accepting rewritten paths.

FlitzZip inspects, verifies and extracts XAR v1 archives with a
zlib-compressed table of contents, directories, and stored or zlib-compressed
regular files. The table of contents can use none, SHA-1, MD5, SHA-256 or
SHA-512. Inspection checks its declared digest. Verification and extraction
also check any declared digests for archived and decoded file bytes.
Publisher signature verification is outside the supported operations.
[XAR reader details](#xar-security-contract)

FlitzZip inspects, verifies and extracts standalone `.wim` archives through the
bundled app-local wimlib 1.14.5 runtime. Inspection validates the image trees and
reports the paths and declared file sizes used by restore. File payloads remain
unchecked during inspection. Verification also checks any integrity table and
validates decompressed resource hashes without creating output files.
Single-image archives use paths relative to the
destination. Multi-image archives prefix member paths with `image-1`,
`image-2`, and so on. FlitzZip does not
call `wimlib-imagex.exe`, DISM, PowerShell, Explorer, or host-installed WIM
tools. `.swm` split-WIM parts are recognized for diagnostics but rejected by the
standalone-open path until multipart reference handling is implemented with
tests. The adapter validates every image tree first, rejects reparse points,
hard links, alternate data streams, device entries, encrypted/offline/virtual
files, excessive image counts, excessive entries, and excessive decoded bytes,
then stages each image in a private temporary directory and publishes only the
validated regular files and directories through FlitzZip's verified output
path.

## ZIP Member Names

Inspection, verification and extraction use the same filename for ZIP and
supported ZIPX entries. The UTF-8 flag selects the stored UTF-8 name. An
unflagged entry can supply its original UTF-8 name through the central
directory's Unicode Path extra field. FlitzZip uses version 1 when the field's
CRC-32 matches the stored filename. Other versions and stale checksums fall
back to the stored name decoded as CP437. [ZIP APPNOTE](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT)

## ZIP-Container Alias Policy

Several non-archive file types use ZIP internally. FlitzZip does not expose
those aliases as archive formats, does not market them as compatibility
coverage, and only keeps an internal deny-list to prevent false ZIP detection.
Package inspection needs a separate product requirement, security review, and
UI policy before it can enter this matrix.

## TAR Security Contract

The TAR adapter is in-process and uses a two-pass extraction model:

1. Scan every header and metadata record.
2. Reject unsafe paths, duplicate normalized paths, file/child conflicts, links,
   devices, FIFOs, malformed checksums, and unreasonable metadata counts.
3. Create output directories and publish regular files only after copying each
   payload into a private same-directory temporary file.

TAR symbolic links, hard links, device entries, and FIFOs are rejected. This is
intentional: extracting those entries safely on Windows needs a dedicated policy
and UI surface.

USTAR directories may store their entire name in the prefix field, including its
full 155-byte width. These names pass the same path validation as every other entry.

PAX `path`, `size` and `hdrcharset` attributes take precedence over their USTAR
fields. Global attributes persist until replaced or deleted by an empty global
value; local attributes expire after one ordinary entry. Both scan and extraction
passes use the same interpretation. Payload bounds and byte totals use the
effective size, including zero, rather than the superseded USTAR field. These
rules follow the [POSIX PAX format](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html#tag_20_94_13_03).

The read-only `inspect` command uses the same scan for the six TAR formats.
It shows each effective path and file size and can check a candidate output
directory. Plain TAR skips over bounded file extents. Filtered TAR inspection
completes one scan through the existing compression reader, including its
finish checks. TAR extraction reopens the filter only after that scan's
reader has released its storage. [Command-line guide](cli.md#check-readiness-and-inspect-archives)

The supported subset rejects duplicate extraction fields within one PAX header,
empty local extraction attributes, malformed record framing and local extensions
without a following entry. GNU, Schily and Solaris sparse metadata is rejected
before output because reconstructing sparse payloads is not implemented. It must
never be treated as ordinary file data. Unknown informational keys remain
non-extracting. Fixtures exercise local/global precedence, block alignment,
truncation, bounds and unchanged destinations through plain TAR and TAR.GZ.
GNU long-name records remove only their NUL padding. Newlines and spaces remain
part of the filename and must pass the shared Windows path policy.

```mermaid
flowchart TD
    A["Open TAR archive"] --> B["Scan headers and PAX metadata"]
    B --> C["Validate all paths before output"]
    C --> D{"Entry type"}
    D -->|"directory"| E["Create directory under safe root"]
    D -->|"regular file"| F["Copy to private temp file"]
    F --> G["Atomically publish verified file"]
    D -->|"link/device/FIFO"| H["Reject archive"]
```

## CPIO Security Contract

The CPIO adapter is in-process and follows the same extraction model as TAR:

1. Parse every CPIO header and entry name.
2. Reject malformed names, unsafe paths, duplicate normalized paths, hard-link
   metadata, and special files before creating output.
3. Verify `070702` entry checksums during the validation pass.
4. Create output directories and publish regular files only after copying each
   payload into a private same-directory temporary file.

For `.cpio.gz`/`.cpgz`, the same contract applies after the Gzip filter. Both
passes must finish with valid Gzip trailers, the second pass must match the
metadata already accepted by the validation pass, and compressed CPIO must not
be treated as a generic single-file Gzip extraction.

Read-only inspection uses the same initial parser for both CPIO formats. It
reports completed `070702` member checks and Gzip wrapper validation separately.
Both inspection and extraction can decode unmarked names with
`--name-encoding utf8|system`. CPIO.GZ verification accepts the same encoding
choice and completes the first pass without a restore destination.

```mermaid
flowchart TD
    A["Open CPIO or CPIO.GZ archive"] --> B{"Gzip wrapper?"}
    B -->|"yes"| C["Pass 1: decompress and scan CPIO headers"]
    B -->|"no"| D["Scan seekable CPIO headers"]
    C --> E["Validate all paths and entry kinds"]
    D --> E
    E --> F{"Entry type"}
    F -->|"directory"| G["Create directory under safe root"]
    F -->|"regular file"| H["Copy to private temp file"]
    H --> I["Atomically publish verified file"]
    F -->|"link/device/FIFO/special"| J["Reject archive"]
```

## AR Security Contract

The AR adapter is in-process and validates archive-wide member names before
publishing any file payload:

1. Parse the global header, fixed-width member headers, and supported long-name
   variants.
2. Skip AR symbol/string-table metadata that is not an extractable file.
3. Reject malformed sizes, unsafe paths, duplicate normalized paths, and file
   entries that conflict with descendants.
4. Publish each regular-file member through a private same-directory temporary
   file after validation.

The scanner accounts for member headers and padded extents against the pinned
archive size. Premature physical EOF cannot turn a valid prefix into a complete
publication plan. It rejects a partial next-header extent before reading outside
that bound and stops at the exact complete extent without an extra EOF probe.
GNU string tables use bounded 64 KiB reads with a checkpoint before each
window. Read-only inspection lists regular AR or DEB outer members using
the same extent checks and name decoding.

The archive member-count ceiling includes symbol and string-table records,
including zero-byte metadata. Skipped metadata cannot bypass the parser-work
budget. BSD name extents are accounted separately from the resolved extraction
name, so removing terminal NUL padding or skipping a symbol table cannot move
the next header or expose metadata bytes as regular files. Interior NUL bytes,
empty padded names and padded traversal still fail complete preflight.
BSD index recognition follows its leading-member position; name equality alone
must not discard a later regular file. See the [BSD archive index format](https://man.netbsd.org/ranlib.5)
and [LLVM's archive reader](https://github.com/llvm/llvm-project/blob/1b003ae550cc6a8ca47af673a889e4cdaaa8464d/llvm/lib/Object/Archive.cpp).

```mermaid
flowchart TD
    A["Open AR archive"] --> B["Scan member headers"]
    B --> C["Resolve simple, BSD, and GNU names"]
    C --> D["Validate all member paths"]
    D --> E["Copy member to private temp file"]
    E --> F["Atomically publish verified file"]
```

## ARJ Security Contract

The ARJ path is an in-process read-only parser for the current stored-entry
subset:

1. Parse the main header, local headers, extended headers, and end marker with
   the ARJ header CRC checks enabled.
2. Reject encrypted, split, compressed, label, chapter, malformed, oversized,
   or SFX-prefixed inputs before destination writes.
3. Normalize member names and validate the full archive path set before output.
4. Verify every stored regular-file payload CRC during the validation pass.
5. Reopen the archive and publish only validated directories and stored files
   through FlitzZip's temporary-file commit path.

```mermaid
flowchart TD
    A["Open ARJ archive"] --> B["Validate main/local headers and CRCs"]
    B --> C["Reject unsupported flags, types, and methods"]
    C --> D["Validate all paths and stored payload CRCs"]
    D --> E["Reopen archive for publish pass"]
    E --> F["Create directories and publish stored files"]
    B -->|"malformed"| G["Reject archive"]
    C -->|"unsupported"| G
    D -->|"unsafe path or CRC mismatch"| G
```

## SEA ARC/ARK Security Contract

The SEA ARC/ARK path is an in-process read-only parser for the current unpacked
entry subset:

1. Parse sequential file headers with the `0x1A` marker and fixed 13-byte member
   name field.
2. Accept only method 1 and method 2 unpacked regular-file entries.
3. Reject compressed methods, unrelated `.arc` file families, SFX-prefixed
   scanning, malformed headers, trailing data after the end marker, and
   oversized outputs before destination writes.
4. Normalize member names and validate the full archive path set before output.
5. Verify CRC-16/ARC during the validation pass and again during publication.

```mermaid
flowchart TD
    A["Open SEA ARC/ARK archive"] --> B["Scan sequential headers"]
    B --> C["Accept only unpacked methods 1 and 2"]
    C --> D["Validate all paths and CRC-16 payloads"]
    D --> E["Reopen archive for publish pass"]
    E --> F["Publish unpacked files through verified temp path"]
    B -->|"malformed or trailing data"| G["Reject archive"]
    C -->|"compressed or unrelated format"| G
    D -->|"unsafe path or CRC mismatch"| G
```

## DEB Security Contract

The DEB path is a format-specific route into the AR adapter:

1. Detect the `.deb` extension together with the AR global header.
2. Parse and validate outer AR members exactly as AR extraction does.
3. Extract regular outer members only.
4. Leave nested control/data tarballs as files unless a future package
   inspection feature explicitly requests nested extraction.

```mermaid
flowchart TD
    A["Open DEB package"] --> B["Verify AR container magic"]
    B --> C["Use AR member scanner"]
    C --> D["Validate outer member paths"]
    D --> E["Publish outer files through verified temp path"]
```

## RPM Security Contract

The RPM path is a format-specific route into the CPIO adapter:

1. Validate the RPM lead, signature header, package header, and payload
   descriptor with bounded header-entry and header-store sizes.
2. Accept only CPIO payloads and explicitly supported payload compression.
3. Reject mismatches between declared payload compression and payload magic.
4. Read the bounded payload directly from the pinned package. For stored
   CPIO, read the complete tail and retain the member offsets. For compressed
   CPIO, finish the outer decoder into one private file.
5. Apply the encoded and decoded payload limits. Validate all CPIO paths
   before publishing files. Release private storage when extraction ends.

```mermaid
flowchart TD
    A["Open RPM package"] --> B["Validate RPM lead and headers"]
    B --> C["Resolve CPIO payload compression"]
    C --> D{"Supported payload?"}
    D -->|"stored"| S["Scan the CPIO tail and retain package offsets"]
    D -->|"compressed"| E["Decode package extent into one private CPIO file"]
    E --> F["Use CPIO scanner and path validation"]
    S --> F
    F --> G["Publish verified files"]
    D -->|"no"| H["Reject package"]
```

## CAB Security Contract

The CAB path combines a FlitzZip metadata scanner with Windows FDI streaming
decompression:

1. Validate the CAB magic, version, declared cabinet size, folder records, file
   table, data-block extents, and resource limits before FDI is invoked.
2. Reject previous/next-cabinet spanning flags, unsafe names, duplicate
   normalized paths, file/child conflicts, and unbounded total output.
3. Run a validation decompression pass to `NUL` so corrupt compressed data fails
   before destination files are created.
4. Run the extraction pass only for FDI callbacks whose normalized names and
   declared encodings and sizes match the scanner-approved table.
5. Publish each output through the standard private temporary file and atomic
   overwrite-safe commit path.

```mermaid
flowchart TD
    A["Open CAB archive"] --> B["Validate CAB metadata and paths"]
    B --> C{"Spanned or unsafe?"}
    C -->|"yes"| D["Reject archive"]
    C -->|"no"| E["FDI validation pass to NUL"]
    E --> F["FDI extraction pass with name/size lookup"]
    F --> G["Publish verified files through temp path"]
```

## 7z Security Contract

The 7z path uses the official LZMA SDK 26.06 decoder in process:

1. Open the archive through a bounded SDK input buffer and a FlitzZip allocator
   budget.
2. Parse metadata, reject excessive entry counts, excessive names, unsafe
   paths, duplicate normalized paths, file/child conflicts, reparse points,
   devices, and unsupported POSIX special-file attributes.
3. Cap total decoded output and SDK allocation growth before any destination
   writes.
4. Decode all regular-file payloads once for CRC/size validation.
5. Publish only approved directories and regular files through the standard
   private temporary-file path. Reuse the decoder's validated folder when it
   matches the next member. The SDK still checks available member CRCs.

Read-only inspection uses the same bounded input, database and metadata
checks as extraction's first three steps. It reports normalized UTF-8 paths
and declared byte counts for members that pass the attribute checks. The SDK
can decompress headers during inspection. Verification and extraction read
member data. [Command-line guide](cli.md#check-readiness-and-inspect-archives)

```mermaid
flowchart TD
    A["Open 7z archive"] --> B["Parse SDK metadata with bounded allocator"]
    B --> C["Validate names, paths, attributes, and totals"]
    C --> D["Validation decode pass with CRC checks"]
    D --> F["Publish directories and verified files using the SDK cache"]
    C -->|"unsafe or unsupported"| G["Reject archive"]
    D -->|"decode or CRC failure"| G
```

## LHA/LZH Security Contract

The LHA/LZH path uses the ISC-licensed Lhasa 0.6.0 decoder in process:

1. Open the archive through a FlitzZip-owned C++ stream adapter and Lhasa reader.
2. Parse every entry with Lhasa using the plain directory policy so synthetic
   duplicate directory entries are not surfaced as product entries.
3. Reject excessive entry counts, excessive total decoded bytes, symlinks,
   unsafe paths, duplicate normalized paths, and file/child conflicts before
   destination writes.
4. Decode every regular-file payload once with Lhasa's CRC/size checker.
   The reader distinguishes a member, permitted archive termination, and a
   parse/read/skip error. Both passes require explicit clean termination:
   physical EOF at a member boundary or a zero terminator followed only by zero
   padding through EOF. PMarc members also permit a zero terminator followed by
   at most 127 `0x1A` bytes from the final CP/M record. Partial next headers,
   malformed full headers, missing compressed bytes, nonzero trailing data and
   I/O errors fail validation before
   destination writes. Both passes bound physical reads to the pinned source's
   sealed size; a short read before that extent remains an error even if the
   underlying C++ stream sets its EOF flag. Level-2 headers with a zero low length byte remain valid;
   they must not be mistaken for a terminator.
5. Reopen the archive for the publish pass, verify that metadata matches the
   validation pass, then publish only approved directories and regular files
   through the standard private temporary-file path.

```mermaid
flowchart TD
    A["Open LHA/LZH archive"] --> B["Decode headers with Lhasa"]
    B --> C["Validate paths, entry kinds, and output totals"]
    C --> D["Validation decode pass with CRC checks"]
    D --> E["Reopen archive for publish pass"]
    E --> F["Publish directories and verified files"]
    C -->|"unsafe or unsupported"| G["Reject archive"]
    D -->|"decode, size, CRC, or termination failure"| G
```

## XAR Security Contract

The XAR path is a native, read-only parser for a bounded subset of
eXtensible ARchiver files:

1. Validate the binary `xar!` header, version, TOC sizes, heap offset, and
   checksum mode before parsing XML.
2. Inflate the TOC with miniz and parse only the metadata fields required for
   directories, regular files, payload extents, encoding styles and checksum
   declarations.
3. Accept the XAR v1 TOC modes none, SHA-1, MD5, SHA-256 and SHA-512.
   When a checksum is declared, check that its heap extent is separate from
   file data and compare it with the compressed TOC digest before admitting
   metadata.
4. Reject TOC comments, DTDs, declarations, links, hard links, special files,
   unsupported payload encodings, duplicate paths, traversal, and file/child
   conflicts before output.
5. Decode every file payload once before destination writes start, then reopen
   and publish only verified regular files through the standard temporary-file
   path.

`inspect` completes the header, table of contents and range checks above and
returns the admitted directory and file metadata without opening their
payload ranges. It uses the same checksum-mode admission as extraction.
[Command-line guide](cli.md#check-readiness-and-inspect-archives)

`verify` runs the complete first pass without creating a destination. It
checks the exact stored and decoded lengths, the zlib stream checksum, and
declared SHA-1, MD5, SHA-256 or SHA-512 digests for archived and decoded
file data. Members may omit digests. These are archive-provided consistency
checks, not a signature or proof of authenticity. SHA-1 and MD5 remain readable
for legacy XAR compatibility; they are not collision-resistant. Use an
independently trusted expected SHA-256 to check the full source file.

XML filename text preserves whitespace and decoded entities. Leading spaces in
valid names remain intact. The Windows path policy rejects trailing spaces and
control characters. Numeric, type and digest text can contain surrounding
formatting whitespace.

```mermaid
flowchart TD
    A["Open XAR archive"] --> B["Validate header and TOC bounds"]
    B --> C{"Standard TOC checksum mode?"}
    C -->|"no"| G["Reject archive"]
    C -->|"yes"| D["Inflate and parse bounded XML TOC"]
    D --> E["Validate TOC checksum, paths, and extents"]
    E --> F["Decode and check declared file digests"]
    F --> H["Publish directories and verified files"]
    D -->|"invalid TOC"| G
    E -->|"invalid metadata"| G
    F -->|"decode, size, or checksum failure"| G
```

## WIM Security Contract

The WIM path uses the bundled official wimlib 1.14.5 DLL from the executable
directory:

1. CMake verifies the pinned upstream package and extracted `libwim-15.dll`
   checksums before any executable is built or installed.
2. Runtime loading is restricted to the executable directory and checks
   wimlib version `1062917` (`1.14.5`).
3. Archives are opened read-only with split-WIM rejection enabled. Verification
   and restoration also check the integrity table when the WIM has one.
4. Every image tree is scanned before extraction. Paths are normalized through
   FlitzZip path-safety logic and multi-image archives are isolated under
   `image-N/` output prefixes.
5. Reparse points, hard links, alternate data streams, device entries,
   encrypted/offline/virtual files, missing resources, excessive image counts,
   excessive entry counts, and excessive decoded byte totals are rejected.
6. wimlib extracts only into a private FlitzZip staging directory. Final output
   publication rechecks staged files for regular-file type, reparse-point
   absence, and exact size, then uses the standard temporary-file commit path.

```mermaid
flowchart TD
    A["Open WIM with app-local wimlib"] --> B["Scan every image tree"]
    B --> C["Validate paths, attributes, streams, links, and size totals"]
    C --> D{"Standalone safe WIM?"}
    D -->|"no"| G["Reject archive"]
    D -->|"yes"| E["Stage image contents in private directory"]
    E --> F["Recheck staged regular files"]
    F --> H["Publish through verified temp-file path"]
    F -->|"type or size mismatch"| G
```

## Unix Compress Security Contract

The Unix Compress adapter is in-process and treats the LZW stream as untrusted
input:

1. Verify the `0x1F 0x9D` magic bytes, reject reserved header flags, and accept
   only declared maxbits from 9 through 16.
2. Keep prefix/suffix dictionaries bounded by the stream-declared maxbits.
3. Reject undefined, future, cyclic, or over-deep dictionary references.
4. Derive a single safe output filename from the archive path and publish it
   through the same verified temporary-file path used by other adapters.

```mermaid
flowchart TD
    A["Open .Z stream"] --> B["Validate magic, flags, and maxbits"]
    B --> C["Decode bounded LZW codes"]
    C --> D{"Dictionary state valid?"}
    D -->|"yes"| E["Write single temp output"]
    E --> F["Atomically publish verified file"]
    D -->|"no"| G["Reject stream and remove temp output"]
```

## UUE Security Contract

The UUE path is an in-process single-file text decoder:

1. Accept only a bounded preamble followed by a strict `begin <octal-mode>
   <filename>` line.
2. Validate the begin-line filename through `safe_join_archive_path` before any
   destination file is reserved.
3. Bound every encoded line and reject declared decoded line lengths above the
   UUE maximum of 45 bytes.
4. Require a zero-length line followed by `end`, then reject non-whitespace
   trailing data.
5. Publish the decoded file only after the complete stream has been decoded
   into a private temporary file.

```mermaid
flowchart TD
    A["Open UUE stream"] --> B["Scan bounded preamble"]
    B --> C["Parse begin line and validate filename"]
    C --> D["Decode bounded payload lines"]
    D --> E{"Zero line and end marker valid?"}
    E -->|"yes"| F["Atomically publish verified file"]
    E -->|"no"| G["Reject stream and remove temp output"]
```

## BinHex Security Contract

The BinHex path is an in-process extract-only text decoder.

Transfer text is limited to 2 GiB, including a preamble of at most 64 KiB.
Encoded RLE work and complete decoded work each have a 1 GiB limit. Decoded
work includes the filename header and all three CRC words; header admission
reserves that framing before accepting fork lengths. The discarded resource
fork is additionally limited to 256 MiB.

1. Accept only a bounded preamble containing the standard BinHex 4.0 transfer
   comment followed by a payload-start colon.
2. Decode only the HQX 64-character alphabet and ASCII whitespace until the
   terminating colon.
3. Expand `0x90` RLE markers as a stream and reject marker/count sequences that
   cannot be represented by the decoded BinHex grammar.
4. Parse the header, validate the embedded filename through
   `safe_join_archive_path`, and validate the header CRC before reserving an
   output target.
5. Write only declared data-fork bytes into a private temporary file, verify the
   data-fork CRC, decode and CRC-check the resource fork without publishing it,
   then atomically publish the data fork only after the entire stream is valid.

```mermaid
flowchart TD
    A["Open .hqx stream"] --> B["Find bounded BinHex marker and start colon"]
    B --> C["Decode HQX characters and RLE stream"]
    C --> D["Validate header name and CRC"]
    D --> E["Write data fork to private temp file"]
    E --> F{"Data and resource CRCs valid?"}
    F -->|"yes"| G["Atomically publish data fork"]
    F -->|"no"| H["Reject stream and remove temp output"]
```

## MacBinary Security Contract

The MacBinary path is an in-process extract-only data-fork decoder:

1. Accept `.macbin` by extension and generic `.bin` only when the header has
   strong MacBinary II/III markers and a matching header CRC.
2. Validate the 128-byte header, required zero fields, filename length, safe
   ASCII filename bytes, signed data/resource fork lengths, and optional
   secondary-header length before output publication.
3. Publish only the data fork into a private temporary file; resource-fork and
   Finder metadata extents are validated but not written.
4. Reject truncated data forks, resource forks, secondary headers, or declared
   comments before final-file publication.
5. Keep MacBinary creation and resource-fork restoration disabled until the
   Windows output policy is deliberately designed and tested.

```mermaid
flowchart TD
    A["Open MacBinary stream"] --> B["Read 128-byte header"]
    B --> C{"Strong .bin marker or explicit .macbin?"}
    C -->|"no"| H["Reject or leave unrecognized"]
    C -->|"yes"| D["Validate name, CRC when present, and fork extents"]
    D --> E["Copy data fork to private temp file"]
    E --> F{"Declared extents fit source stream?"}
    F -->|"yes"| G["Atomically publish data fork"]
    F -->|"no"| H
```

## XXEncode Security Contract

The XXEncode path is an in-process single-file text decoder:

1. Accept only a bounded preamble followed by a strict `begin <octal-mode>
   <filename>` line.
2. Validate the begin-line filename through `safe_join_archive_path` before any
   destination file is reserved.
3. Decode only the XXEncode alphabet, bound every encoded line, and reject
   declared decoded line lengths above 45 bytes.
4. Require a documented zero-length line followed by `end`, then reject
   non-whitespace trailing data, including historical post-end count/CRC trailer
   variants until exact support is deliberately implemented.
5. Publish the decoded file only after the complete stream has been decoded
   into a private temporary file.

```mermaid
flowchart TD
    A["Open XXEncode stream"] --> B["Scan bounded preamble"]
    B --> C["Parse begin line and validate filename"]
    C --> D["Decode strict XXEncode payload lines"]
    D --> E{"Zero line and end marker valid?"}
    E -->|"yes"| F["Atomically publish verified file"]
    E -->|"no"| G["Reject stream and remove temp output"]
```

## Base64 Security Contract

The Base64 path is an in-process single-file text decoder:

1. Extraction accepts either the FlitzZip wrapper or a raw `.b64` payload. Raw
   payloads derive one safe output filename from the archive path.
2. Optional wrapper filenames are normalized through `safe_join_archive_path`
   before any destination file is reserved.
3. The decoder rejects invalid alphabet characters, partial final quanta,
   malformed padding, non-whitespace payload after padding, missing wrapper
   trailers, overlong lines, and non-whitespace data after a wrapper trailer.
4. The decoded file is published only after the complete stream has been decoded
   into a private temporary file.

```mermaid
flowchart TD
    A["Open .b64 stream"] --> B{"Wrapper present?"}
    B -->|"yes"| C["Validate begin-base64 filename"]
    B -->|"no"| D["Derive one safe name from archive path"]
    C --> E["Decode strict Base64 payload"]
    D --> E
    E --> F{"Padding and trailer valid?"}
    F -->|"yes"| G["Atomically publish verified file"]
    F -->|"no"| H["Reject stream and remove temp output"]
```

## Bzip2 Security Contract

The Bzip2 path is in-process through vendored libbzip2 1.0.8 and follows the
same publication rules as the other stream adapters:

1. `.bz2` accepts exactly one source file and derives one safe output filename
   from the archive path.
2. `.tar.bz2`/`.tbz`/`.tbz2` routes through the native TAR scanner, so all TAR
   paths are validated before any extraction output is published.
3. Each Bzip2 member must finish with valid checksums. Truncation and bytes
   outside valid members fail before final file publication.
4. Output is copied through private temporary files and committed only after the
   stream and metadata validation paths finish.

```mermaid
flowchart TD
    A["Open Bzip2 stream"] --> B{"Single-file .bz2 or TAR.BZ2?"}
    B -->|".bz2"| C["Decode and validate all Bzip2 members"]
    C --> D["Publish one safe output file"]
    B -->|".tar.bz2"| E["Pass 1: decode and scan TAR metadata"]
    E --> F["Validate all TAR paths and entry kinds"]
    F --> G["Pass 2: decode and publish verified TAR files"]
```

## XZ Security Contract

The XZ path is in-process through vendored XZ Embedded and follows the same
publication rules as the other stream adapters:

1. `.xz` extracts exactly one output file derived from the archive filename.
2. `.tar.xz`/`.txz` routes through the native TAR scanner, so all TAR paths are
   validated before any extraction output is published.
3. The decoder supports CRC64 and concatenated streams, but rejects unsupported
   filters and check types instead of skipping verification.
4. The LZMA2 dictionary is capped at the FlitzZip wrapper boundary to prevent
   untrusted streams from exhausting host RAM.
5. XZ creation is not implemented or advertised in this release.

```mermaid
flowchart TD
    A["Open XZ stream"] --> B{"Single-file .xz or TAR.XZ?"}
    B -->|".xz"| C["Decode concatenated XZ stream"]
    C --> D["Publish one safe output file"]
    B -->|".tar.xz"| E["Pass 1: decode and scan TAR metadata"]
    E --> F["Validate all TAR paths and entry kinds"]
    F --> G["Pass 2: decode and publish verified TAR files"]
```

## LZMA Security Contract

The LZMA path is in-process through the official LZMA SDK 26.06 decoder and
follows the same publication rules as other single-file stream adapters:

1. `.lzma` accepts exactly one LZMA-Alone stream and derives one output file
   from the archive filename.
2. The fixed LZMA-Alone header is parsed before decoder allocation.
3. Dictionary declarations above 512 MiB and decoded output above the FlitzZip
   pipeline limit are rejected before final publication.
4. SDK allocations are routed through a bounded allocator.
5. Unknown-size streams must reach an LZMA end marker. Known-size streams must
   produce exactly the declared byte count and finish the range coder correctly,
   with or without the optional end marker. A byte count alone is insufficient;
   incomplete termination and trailing compressed data are rejected in both modes.
6. Output is written to a private temporary file and committed only after the
   stream finishes according to the supported LZMA-Alone rules.

```mermaid
flowchart TD
    A["Open LZMA-Alone stream"] --> B["Parse properties and declared size"]
    B --> C{"Dictionary and size within policy?"}
    C -->|"no"| G["Reject stream"]
    C -->|"yes"| D["Decode through bounded LZMA SDK allocator"]
    D --> E["Verify finish state and byte count"]
    E --> F["Publish one safe output file"]
    D -->|"decode failure"| G
    E -->|"size or trailing-data failure"| G
```

## Lzip Security Contract

The lzip path is in-process through FlitzZip's lzip wrapper decoder over the
vendored LZMA SDK 26.06 decoder:

1. `.lz` derives one safe output file from the archive filename.
2. `.tar.lz`/`.tlz` routes through the native TAR scanner, so all TAR paths are
   validated before any extraction output is published.
3. Each lzip member must use the `LZIP` magic, version 1, and a valid coded
   dictionary size between 4 KiB and 512 MiB.
4. Each member must reach the LZMA EOS marker and match the trailer CRC32,
   uncompressed data size, and member size before bytes are trusted.
5. Concatenated nonempty members are supported. A single empty member is valid;
   an empty member anywhere in a multi-member stream and trailing non-member
   data are rejected.
6. SDK allocations are routed through a bounded allocator, and decoded output is
   capped by the FlitzZip pipeline limit.

```mermaid
flowchart TD
    A["Open lzip stream"] --> B{"Single-file .lz or TAR.LZ?"}
    B -->|".lz"| C["Decode and validate every lzip member"]
    C --> D["Publish one safe output file"]
    B -->|".tar.lz"| E["Pass 1: decode lzip and scan TAR metadata"]
    E --> F["Validate all TAR paths and entry kinds"]
    F --> G["Pass 2: decode lzip and publish verified TAR files"]
    C -->|"header, EOS, CRC, size, or member failure"| H["Reject stream"]
    E -->|"lzip or TAR validation failure"| H
```

## Zstandard Security Contract

The Zstandard path is in-process through the FlitzZip-built libzstd 1.5.7 DLL
and follows the same publication rules as the other stream adapters:

1. `.zst`/`.zstd` accepts exactly one source file and derives one safe output
   filename from the archive path.
2. `.tar.zst`/`.tzst` routes through the native TAR scanner, so all TAR paths
   are validated before any extraction output is published.
3. FlitzZip-created frames enable the Zstandard content checksum flag.
4. Extraction caps the frame window log at the wrapper boundary before
   decompression starts.
5. Malformed streams and trailing garbage are rejected before final file
   publication.
6. Standalone verification reads the complete frame sequence without writing
   output. Skippable frames add no decoded bytes. Content checksums are
   validated when present.

```mermaid
flowchart TD
    A["Open Zstandard stream"] --> B{"Single-file ZST or TAR.ZST?"}
    B -->|".zst"| C["Load app-local libzstd and decode bounded stream"]
    C --> D["Publish one safe output file"]
    B -->|".tar.zst"| E["Pass 1: decode and scan TAR metadata"]
    E --> F["Validate all TAR paths and entry kinds"]
    F --> G["Pass 2: decode and publish verified TAR files"]
```

## ISO Security Contract

The ISO path is a native, read-only parser for basic ISO 9660 directory records:

1. `.iso` extraction reads the Primary Volume Descriptor and root directory from
   the image; it does not shell out to system tools.
2. Directory records are scanned and validated before any output is written.
3. Every extracted path goes through the same FlitzZip path-safety and
   archive-wide collision checks as ZIP, TAR, CPIO, and AR.
4. The supported profile uses 2,048-byte logical blocks. Both endian copies of
   block and volume sizes must agree. Directory and nonempty file extents must
   fit within the declared volume and the physical image. Empty regular files
   have no payload extent. Extended-attribute, interleaved and multi-extent
   records are rejected before publication. Their offsets and record semantics
   are not implemented by this reader.
5. Rock Ridge, Joliet, UDF, boot catalog metadata, and filesystem attributes
   are not exposed as implemented features by this adapter.

Read-only inspection uses the same primary-volume scan and reports file
extents as declared sizes. Names use extraction's native decoding and are
validated as UTF-8 before the report. The member payload status is unchecked.

`verify` checks the primary directory tree of a single-volume ISO and reads the
entire physical image, including padding and bytes after the declared volume.
Each named file contributes its declared size to the decoded total. Names can
share a physical extent. Basic ISO 9660 has no per-file content checksum.
[Command-line guide](cli.md#check-readiness-and-inspect-archives)

```mermaid
flowchart TD
    A["Open ISO image"] --> B["Read Primary Volume Descriptor"]
    B --> C["Scan ISO 9660 directory records"]
    C --> D["Reject unsupported extents or unsafe paths"]
    D --> E["Publish verified regular files"]
```

## Future Backend Gates

Before adding a new compatibility backend, the implementation must satisfy:

- In-process library or parser path. No hidden shelling to system tools.
- Pinned dependency version with provenance and license review.
- Bounded entry counts, metadata sizes, output sizes, and stream buffers.
- Pre-write archive-wide path validation.
- No symlink, device, alternate data stream, or special-file extraction until
  policy and tests exist.
- Fuzz target coverage for metadata parsing.
- CLI and GUI coverage plus malicious archive regression tests.
- Documentation update in this file, README, AGENTS, and release notes.

Preferred next increments are read-only RAR, broader ARJ and SEA ARC
compressed-method extraction, deeper ZIPX method coverage, historical XXEncode
count/CRC trailer support, additional single-file legacy transfer encodings,
lzip creation only after a vetted in-process
encoder exists, and the remaining recognized-only legacy/container formats after
backend selection and licensing review. Additional XAR encodings and publisher
signature verification require separate implementation and fixtures. Write support
for RAR is not planned because the common RAR
creation tooling is not a permissive open format writer suitable for this repo.
7z creation also remains disabled until a vetted in-process writer path passes
the same gates.

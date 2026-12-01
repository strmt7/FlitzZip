# Archive workflow roadmap

This roadmap defines staged archive workflows and their qualification criteria.
Run `formats` on an installed build to check its published capabilities.

## Round 1 — Contents before extraction

Research reviewed on 2026-11-30. Windows 11 already offers common archive
handling in File Explorer. Seven-Zip provides listing, technical listing and
integrity testing as separate commands. PeaZip documents archive browsing,
selective extraction and saved list or test reports. Bandizip documents listing,
overwrite switches and a test that decodes data and compares available checksums.
NanaZip adds Windows Explorer integration and more hash algorithms. Format count,
listing and a hash button are established capabilities.
[Microsoft](https://support.microsoft.com/en-us/windows/experience/storage-filemanagement/zip-and-unzip-files) · [7-Zip](https://github.com/ip7z/7zip/blob/main/CPP/7zip/UI/Console/Main.cpp) · [PeaZip](https://peazip.github.io/how-to-open-rar-tar-zip-files.html) · [Bandizip CLI](https://www.bandisoft.com/bandizip/help/parameter/) · [Bandizip test](https://www.bandisoft.com/bandizip/help/archive-test/) · [NanaZip](https://github.com/M2Team/NanaZip/blob/main/ReadMe.md)

Users need to know which paths an archive declares, what would happen at their
chosen destination, and which integrity checks have actually completed.
Restic's destination dry run and bsdtar's separate list and keep-existing
operations are useful examples of those decisions.
[Restic restore](https://restic.readthedocs.io/en/stable/050_restore.html#dry-runs) · [bsdtar manual](https://github.com/libarchive/libarchive/blob/master/tar/bsdtar.1)

### First delivery — `inspect`

1. Add a read-only inventory for FLZIP and supported ZIP/ZIPX. Use the same
   pinned input and metadata admission as extraction. Native inventory reads
   the index, validates path sets and checks fixed composition headers. ZIP
   inventory uses the central directory and validates local headers. Both report
   normalized paths in archive order, directory/file kind, declared decoded
   bytes, and source size. Read bounded metadata before printing any rows.
2. Provide `inspect [--] <archive>` through the existing CLI dispatcher. Keep
   `identify` as the inexpensive format probe and `verify` as payload readback.
   State the validation stage and print an unambiguous entry count and declared
   total. Reject unsupported formats explicitly. Admission uses no GPU setup or
   destination creation.
3. Use native and independent ZIP fixtures to check empty files, directories,
   UTF-8 names, archive order, malformed metadata, corrupt payload with valid
   metadata, and source reuse. Cover accepted and rejected CLI inputs using the
   format matrix. Run isolated cloud controls and retain the actual Windows
   Release command and device-free execution check for beta qualification.

## Round 2 — Destination conflicts before writes

Restic documents a restore dry run that describes planned changes. Borg's
dry run reads and verifies the data as part of its check. GNU tar documents
distinct keep-existing and skip-existing extraction modes. WinRAR already
provides archive test, report and recovery-record workflows. A result should
identify whether it describes file paths, current destination state, or
decoded payloads. [Restic](https://restic.readthedocs.io/en/stable/050_restore.html#dry-runs) · [Borg](https://borgbackup.readthedocs.io/en/stable/usage/extract.html) · [GNU tar](https://www.gnu.org/software/tar/manual/html_node/Keep-Old-Files.html) · [WinRAR](https://www.win-rar.com/whatsnew.html?L=0)

On Windows, reparse points can change how a path is interpreted. The preview
checks each existing component without following a terminal reparse point.
It treats an inaccessible path as a check failure. This gives a snapshot for
the default extraction policy. The extraction operation still applies its own
handle-bound admission and publication checks at write time.
[Windows reparse points](https://learn.microsoft.com/en-us/windows/win32/fileio/reparse-points) · [Windows file attributes](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileattributesw)

### Second delivery — `inspect --output`

1. Reuse the admitted inventory and the archive path-key rules. Check the user
   destination once, then inspect each member's parent path and target. Report
   available paths, existing directories, occupied files, type conflicts,
   blocked parents, and links or reparses. Stop a traversal at the first missing
   component or reparse point. Allow a missing root without creating it.
2. With `--output`, add the root and conflict total to the summary and each
   member's destination state to its row. Return `1` for a known conflict so a
   script can stop before launching extraction. Keep the payload state visible.
   The command makes no writes and its result is specific to the check time.
3. Use fixtures with a missing root, occupied parents, same-type directories,
   file/directory conflicts and a real Windows junction pointing to a sentinel.
   Compare destination contents before and after the check. Cover `--output`
   validation, empty archives, clear plans, and conflict output plus exit status.

## Round 3 — Expected bytes and verified readback

PowerShell provides a SHA-256 file digest and GNU coreutils offers a digest
comparison. Restic makes a full data read an explicit verification level.
GitHub describes signed artifact attestations as a build provenance mechanism.
For FlitzZip, one command can check the bytes against a digest supplied by the
user and then verify the decoded archive. The confidence in that digest comes
from how the user obtained it. [PowerShell Get-FileHash](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/get-filehash?view=powershell-7.5) · [GNU SHA-2 utilities](https://www.gnu.org/software/coreutils/manual/html_node/sha2-utilities.html) · [Restic repository checks](https://restic.readthedocs.io/en/stable/045_working_with_repos.html) · [GitHub artifact attestations](https://docs.github.com/en/actions/how-tos/secure-your-work/use-artifact-attestations/use-artifact-attestations)

### Third delivery — `verify --expect-sha256`

1. Accept one 64-digit ASCII hexadecimal digest and normalize its case before
   opening the archive. Keep the existing `verify` format and tuning rules.
2. Hash the pinned file with the existing Windows CNG provider. Stop on
   mismatch before payload decoding. Verify the same pinned source and print
   the matched digest and normal verification statistics on success. Use a
   single hash pass when `--sha256` is also present.
3. Use independent digests for FLZIP and ZIP controls. Cover case handling,
   malformed and repeated options, a failed comparison, and a matching digest
   for an archive whose decoded payload fails integrity verification.

## Round 4 — Inspect the TAR family

PAX extended headers can replace a TAR member's path, size and character
encoding. The inventory must report those effective fields because they
determine what extraction would write. Compression formats add different
checks. Gzip defines a CRC and decoded size, Bzip2 uses CRCs, and Zstandard
permits frames without a content checksum. XZ declares its check type.
[POSIX PAX](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html) · [Gzip format](https://www.rfc-editor.org/rfc/rfc1952.html) · [Bzip2 manual](https://sourceware.org/bzip2/manual/manual.html) · [Zstandard format](https://www.rfc-editor.org/rfc/rfc8878.html) · [XZ format](https://tukaani.org/xz/xz-file-format.txt)

1. Route plain TAR and the five existing TAR filters through their established
   readers. Reuse extraction's admission of member types, PAX overrides,
   header checksums, path collisions, extents and resource limits. Plain TAR
   seeks over file bodies. Each compressed variant performs one bounded scan
   and completes its wrapper before returning an inventory.
2. Keep the payload state distinct from the compressed stream's successful
   finish. Preserve archive order and use the same path conversion as
   extraction for legacy names. Feed the resulting paths to the destination
   preview without decoding them again.
3. Share the filtered scan between inspection and extraction. Keep the pinned
   source open across the two extraction passes and release the first decoder
   before opening the second. Preserve the exact stateful observer during
   validation, publication and finishing. Check independent TAR bytes, PAX
   overrides, cancelled scans, filtered-stream completion, and retry.

## Round 5 — Shared inspection and XAR

Apple's XAR format places the compressed XML table of contents ahead of
file data and defines separate checksum modes. Its listing command can use
that metadata before extraction. FlitzZip can add a preview by reusing its
bounded XAR metadata reader and keeping the same supported subset.
[Apple XAR manual](https://github.com/apple-oss-distributions/xar/blob/main/xar/src/xar.1) · [Apple XAR header](https://github.com/apple-oss-distributions/xar/blob/main/xar/include/xar.h.in)

1. Move format selection, inventory and destination planning into a shared
   read-only operation. Hold the source pin through the requested checks.
   Return the detected format, owned inventory and optional destination
   result to the CLI and the later desktop consumer.
2. Provide synchronous cancellation at supported boundaries. TAR checkpoints
   cover records and filter windows. XAR checks during TOC inflation. ZIP
   checks between member records and FLZIP during index reads, metadata
   admission and member reporting. A destination preview checks between probes.
3. Add XAR inventory support without reading file payloads. Validate names,
   supported types, XML structure and heap ranges through the existing
   metadata reader. Check that regular extraction still rejects a payload
   whose metadata is valid. Preserve refusal of unsupported checksum modes.

## Round 6 — Bound native reads and share operation routing

The C++ stream buffer get area supports reading successive bounded windows.
The input stream rethrows an exception from the buffer when its `badbit`
exception mask is set. Microsoft documents the same refill boundary for its
standard library implementation. Libarchive routes common archive operations
through one reader interface and exposes separate header and data stages.
[C++ stream buffer](https://eel.is/c++draft/streambuf.virt.get) · [C++ unformatted input](https://eel.is/c++draft/istream.unformatted) · [Microsoft stream buffer](https://learn.microsoft.com/en-us/cpp/standard-library/basic-streambuf-class?view=msvc-170) · [Libarchive reader](https://man.archlinux.org/man/archive_read.3.en)

1. Read the native footer-admitted index extent through a 64 KiB window.
   Reuse the same wire parser, validate counts against remaining bytes and
   leave the footer outside the read window. Check cancellation before each
   refill and during descriptor preflight. Compare sizes and block geometry
   in one pass. Keep readable versions 1–11 and exact extent admission.
2. Share selection of create and extract adapters across both frontends. Keep
   the existing CLI flag diagnostics, desktop progress observer, verification
   paths, publication policy and format capabilities. Compare every route and
   option against both previous implementations, then run the native matrix
   and desktop journey when the Windows host is available.

## Round 7 — Inspect packages and CPIO streams

POSIX `ar -t` and bsdtar both expose listings. BSD AR can store a long name
before member data, and Debian packages store their metadata and data tarballs
as outer AR members. CPIO `070702` stores an unsigned byte sum. FlitzZip's
reader can encounter both checksum-free and checksummed entries in a stream.
These distinctions determine the names, byte counts and checks an inventory
can report. [POSIX ar](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/ar.html) · [OpenBSD AR format](https://man.openbsd.org/ar.5) · [Debian package format](https://manpages.debian.org/testing/dpkg-dev/deb.5.en.html) · [Libarchive CPIO format](https://man.archlinux.org/man/cpio.5.en) · [bsdtar](https://man.archlinux.org/man/bsdtar.1.en)

1. Share CPIO record parsing between admission and the compressed extraction
   pass. Keep CPIO bounds, path checks, trailer handling and `070702` byte
   sums. Release the Gzip decoder after admission finishes. Retain the
   established source pin through extraction and inspection.
2. Add read-only CPIO, CPIO.GZ, AR and DEB inventory with extraction's existing
   name encoding choices. For AR and DEB, report regular outer members and
   exclude archive bookkeeping. For CPIO, report the count of completed
   member checks. For CPIO.GZ, report the completed wrapper check as well.
3. Check independent newc, CRC, Gzip, GNU and BSD AR inputs. Confirm normalized
   paths, outer package members, checksum failure, cancellation, destination
   occupancy and exact native Windows CLI behavior.

## Round 8 — Discover operations before choosing a workflow

Seven-Zip exposes supported formats with its information command. Curl lists
runtime features and available protocols, and libarchive enables its readers
by format. A FlitzZip script can choose inspection, verification, or
extraction using operation-specific capabilities from the installed build.
[7-Zip console](https://github.com/ip7z/7zip/blob/main/CPP/7zip/UI/Console/Main.cpp) · [Curl version output](https://curl.se/docs/manpage.html#-V) · [Libarchive format readers](https://man.archlinux.org/man/archive_read_format.3.en)

1. Keep the existing `formats` rows byte-compatible. Add `formats --operations`
   to show support for inspection, read-only verification, verification
   during creation, compression levels and name encodings.
2. Derive inspection from the selected reader and creation tuning from the
   shared route. Use the same level capability in the desktop frontend.
3. Check row order, existing fields and each capability across all registered
   formats, then exercise the matching operations through the format matrix.

## Round 9 — Script archive inspection

Seven-Zip exposes technical listing through `-slt`. Restic documents
machine-readable output alongside exit statuses and keeps errors out of
structured stdout. PowerShell can consume a JSON document directly. The JSON
specification defines UTF-8 interchange, string escaping and the range that
binary64 readers can represent exactly.
[Seven-Zip technical listing](https://7-zip.opensource.jp/chm/cmdline/switches/list_tech.htm) · [Restic scripting](https://restic.readthedocs.io/en/stable/075_scripting.html) · [PowerShell JSON input](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/convertfrom-json?view=powershell-5.1) · [JSON specification](https://www.rfc-editor.org/rfc/rfc8259.html)

1. Add `inspect --json` over the same read-only inventory. Emit one versioned
   UTF-8 document with ordered member records, integer byte counts, completed
   validation stages and an optional destination result.
2. Keep the existing inspection text and conflict exit status. Complete all
   archive and destination admission before writing the document. Stream fields
   from the admitted inventory without creating a second report in memory.
3. Use independent JSON readers to check Unicode paths, precise counters,
   missing and conflicting destinations, empty archives, wrapper checks,
   member checks and failure without a report.

## Round 10 — Check expected archive bytes before inspection

PowerShell can compute an archive's SHA-256 for comparison before restoring
it. Windows file sharing keeps write and delete restrictions in effect
while an open handle is held. Inspection can use the existing SHA-256 reader
against its pinned source before it admits the inventory or checks the
destination. [Get-FileHash](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/get-filehash?view=powershell-7.5) · [Windows file sharing](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) · [Synchronous reads](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)

1. Reuse `verify --expect-sha256` argument validation and the Windows CNG
   comparison for `inspect --expect-sha256`. Admit the format through the
   bounded probe before hashing. Retain the source pin through inventory and
   destination checks, and observe cancellation before each hash read.
2. Report the matched source digest alongside the existing validation stages.
   Preserve the payload status and complete inventory before emitting any
   output. A digest mismatch produces a diagnostic and an empty stdout.
3. Use independent archive hashes to check uppercase input, mismatch before
   inventory admission, wrapped formats, cancellation, and a valid retry.
   Retain Windows CNG and file-sharing checks in the native qualification.

## Round 11 — Check the expected archive before restoring

HashiCorp documents comparing a downloaded archive to a signed checksum list
before use. Libarchive documents its overwrite decisions separately from
decoding. FlitzZip can keep both guarantees in one restore command by checking
the expected digest while it holds the source pin through publication.
[HashiCorp release checksums](https://developer.hashicorp.com/terraform/tutorials/cli/verify-archive) · [Libarchive restore options](https://man.archlinux.org/man/bsdtar.1.en) · [Windows file sharing](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)

1. Reuse expected-digest argument parsing for `inspect`, `verify` and `extract`.
   Keep digest validation independent of archive format and preserve literal
   paths after `--`.
2. Hash the pinned source before initiating extraction, staging or replacement.
   Run the existing decoder and publication policy after a match. Emit one
   source digest on successful extraction. When `--sha256` is also present,
   keep its output-tree digest and reuse the matched source hash.
3. Check ZIP and wrapped TAR against independent digests. Exercise missing and
   occupied destinations, an option-shaped source, invalid arguments, a corrupt
   payload with a matching digest, and a complete retry after the wrong digest.

## Round 12 — Preview explicit file replacement

Restic supports both a restore dry run and explicit overwrite policies.
Windows file replacement requires access to the existing target, and its
file attribute probe can report a link separately from the linked object.
The archive preview can show the difference between files selected for
replacement and paths that would still block extraction.
[Restic restore](https://restic.readthedocs.io/en/stable/050_restore.html) · [Windows file attributes](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileattributesw) · [Windows replacement](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)

1. Offer `inspect --overwrite` alongside `--output`. Keep the default preview
   unchanged. Mark a regular file at a file member's exact target for replacement.
   Keep links, type conflicts and occupied ancestors blocked.
2. Show the replacement count and each affected member in text and JSON. Keep
   the destination conflict exit status tied to actual blocking states. The
   preview remains read-only. Extraction repeats the required checks.
3. Use a single fixture to verify both policies against an existing file,
   directory, occupied parent and linked target. Check an empty archive with a
   blocked destination root and an overwrite request without a destination.

## Round 13 — Reject known conflicts before a staged merge

Libarchive exposes existing-target policies separately from disk entry creation.
Windows file attributes identify the named link itself, and file replacement
is a separate rename operation. FlitzZip's staged restore can use the same
read-only type observation as its preview before merging any final members.
[Libarchive disk extraction](https://man.archlinux.org/man/archive_write_disk.3.en) · [Windows file attributes](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileattributesw) · [Windows rename information](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_rename_info)

1. Reproduce both file and directory type conflicts after staging. Check that
   the original destination data survives and identify any new final members.
2. Share the destination object probe between preview and staged publication.
   Reject links and incompatible types in the existing preflight before making
   directories or publishing files. Keep the final guarded publication checks.
3. Check both type conflicts, explicit replacement of a regular file, cleanup
   and retry. Preserve cancellation and per-file publication if the namespace
   changes after the preflight.

## Round 14 — Inspect 7z metadata

The 7z format supports Unicode names, compressed headers and solid data.
FlitzZip's LZMA SDK reader already admits the archive database before member
decoding. Reuse that boundary so an inventory can describe a 7z file before
the user chooses where to extract it.
[7z format](https://www.7-zip.org/7z.html) · [LZMA SDK](https://www.7-zip.org/sdk.html) · [Libarchive 7z writer options](https://man.archlinux.org/man/archive_write_set_options.3.en)

1. Reuse the pinned source, bounded SDK database and existing path, size and
   attribute admission. Report declared bytes and normalized names in reader
   order. Keep the payload status unchecked.
2. Connect 7z to the shared inventory, JSON, destination preview and expected
   digest workflows. Declare inspection support in the operations registry.
3. Compare metadata and extraction against an independent LZMA2 archive.
   Cover Unicode names, empty entries, incomplete metadata, cancellation and
   an archive with readable metadata and a corrupt member payload.

## Round 15 — Preview basic ISO images

ECMA-119 describes the volume descriptors and directory records used by ISO
9660. The FlitzZip reader already walks primary-volume records and verifies
directory and file extents before extraction. Inspection can reuse that work
without mounting the image or reading member data.
[ECMA-119](https://ecma-international.org/publications-and-standards/standards/ecma-119/) · [Libarchive ISO reader](https://man.archlinux.org/man/libarchive-formats.5.en)

1. Reuse the pinned primary-volume scan and its work, size and path limits.
   Preserve the native path decoding used by extraction and validate UTF-8
   before reporting names. Account for the converted paths in the metadata
   budget.
2. Expose ISO inventory through the common digest and destination preview.
   Report directory sizes as zero and leave member payloads unchecked.
3. Check an independently written primary-volume image, empty entries,
   normalized version suffixes, truncated extents, and invalid report text.
   Empty files can carry placeholder sector numbers because they contain no
   payload. Check directory and nonempty extents against the volume as before.

## Round 16 — Run the format matrix for archive workflow changes

GitHub Actions path filters decide whether a workflow starts. The repository's
native planner then selects its jobs and their build dependencies. Shared
archive inputs must reach both stages for the matrix to exercise their changes.
[GitHub Actions workflow syntax](https://docs.github.com/en/actions/writing-workflows/workflow-syntax-for-github-actions) · [Bazel reverse dependency queries](https://bazel.build/query/guide)

1. Use individual source paths to reproduce the omitted local and hosted matrix
   for archive inspection, dispatch and stream checkpoints. Check the actual
   Windows workflow path filter and its native plan projection.
2. Select archive reader checks when shared inspection or stream checkpoints
   change. Select interoperability and the matrix for shared adapter routing.
   CLI dispatch, usage and report output select the format matrix.
3. Check source and header inputs independently. Require a build producer for
   the hosted matrix and keep existing test-only and documentation selections.

## Round 17 — Verify 7z without extracting files

Seven-Zip exposes a separate test operation. FlitzZip's LZMA SDK reader already
checks declared sizes and available CRCs before it begins extraction. Reuse
that pass for the CLI and the desktop Security page.
[Seven-Zip test command](https://7-zip.opensource.jp/chm/cmdline/commands/test.htm) · [LZMA SDK](https://www.7-zip.org/sdk.html) · [Libarchive readback interface](https://man.archlinux.org/man/archive_read_data.3.en)

1. Reproduce the CLI refusal with an independent LZMA2 archive. Retain the
   pinned metadata and payload decoder, its allocation bounds and the original
   cancellation observer. Report completed member counts and decoded sizes.
2. Resolve verification through the shared format routes. Keep expected source
   digests and native-only tuning semantics. The desktop Security page should
   use the in-memory pass for 7z before considering its existing fallback.
3. Check independently written compressed and stored archives, empty directories
   and files, Unicode, digest mismatch, payload CRC failure with a matching
   digest, and cancellation followed by reuse. Preserve the existing extraction
   and inventory results.

## Round 18 — Protect the source archive during staged restore

Windows file identity combines a volume serial number with a file identifier.
A hard link gives the same file a second path. The destination preview and the
staged merge can compare file identity while they hold the source open.
[Windows file identifiers](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_info) · [Hard links](https://learn.microsoft.com/en-us/windows/win32/fileio/hard-links-and-junctions) · [Windows file opening](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)

1. Reproduce the overwrite preview with a member targeting the selected archive
   or its hard link. Check staged publication separately on the same fixtures.
2. Compare existing regular targets with the pinned source before a staged
   merge creates final entries. Share the identity check with the preview and
   report a source-archive conflict. Keep the final guarded publication checks.
3. Check original bytes, absence of new final entries, cleanup and retry at a
   separate destination. Allow replacement of a distinct file with identical
   bytes so the policy follows object identity.

## Round 19 — Verify standalone compressed streams in place

Gzip, Bzip2, XZ and lzip define integrity checks for their compressed streams.
FlitzZip already validates these checks when it restores a file. The same
readers can verify an existing stream and report its decoded byte count.
[Gzip specification](https://www.rfc-editor.org/rfc/rfc1952.html) · [Bzip2 manual](https://sourceware.org/bzip2/manual/manual.html) · [XZ specification](https://tukaani.org/xz/xz-file-format.txt) · [Lzip manual](https://www.nongnu.org/lzip/manual/lzip_manual.html)

1. Establish that each independent stream extracts and is refused by the
   previous verifier. Reuse the pinned decoder and bounded finish path, with
   cancellation between decoded windows and entry completion after validation.
2. Select the same verifier from the registry, CLI and desktop Security page.
   Preserve each reader's existing format limits and report decoded progress
   without estimating an unknown output size from the compressed length.
3. Check independently encoded data, empty streams, altered checksums with
   matching source digests, native tuning refusal, and cancellation followed by
   reuse. Keep the unsupported-format diagnostic linked to the operation registry.

## Round 20 — Verify compressed TAR through its first pass

TAR header checks protect record metadata. The compression layer provides the
stream's integrity checks, which vary by format. Zstandard permits frames
without an embedded checksum. FlitzZip's first filtered TAR pass already
validates the entry set, consumes the data and finishes the wrapper.
[POSIX PAX format](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html) · [GNU TAR compression](https://www.gnu.org/software/tar/manual/html_node/gzip.html) · [Zstandard specification](https://www.rfc-editor.org/rfc/rfc8878.html)

1. Use the existing first pass for read-only verification of TAR.GZ, TAR.BZ2,
   TAR.XZ, TAR.LZ and TAR.ZST. Retain the source pin through completion and
   report member totals after the wrapper's final checks.
2. Share verification through the CLI and desktop routes. Keep plain TAR
   available for inspection and extraction.
3. Check independent PAX entries, empty members, and corrupt wrapper checks
   under matching source digests. Check an invalid TAR header inside a valid
   wrapper and a valid checksumless Zstandard frame.

## Round 21 — Read concatenated Gzip members

RFC 1952 defines a Gzip file as a sequence of members. GNU Gzip documents
concatenating compressed files and decoding them as one byte stream. Miniz
returns unused input at the raw Deflate boundary and can reset the decoder
while retaining its allocation.
[Gzip specification](https://www.rfc-editor.org/rfc/rfc1952.html) · [GNU Gzip advanced usage](https://www.gnu.org/software/gzip/manual/html_node/Advanced-usage.html) · [Zlib stream API](https://zlib.net/manual.html)

1. Reproduce the refusal with independent GNU Gzip members. Repeat with one
   TAR and one CPIO byte stream split inside their records.
2. Use a single bounded input window for every header, Deflate stream and
   trailer. Check each member's header checksum when present, payload CRC32
   and size before advancing. Preserve the source extent, terminal errors,
   and the existing single-member writer and progress totals.
3. Keep cancellation observable while reading compressed windows that produce
   no decoded output. Check empty members, optional fields across input-window
   boundaries, damaged middle trailers, clean retries and exact output from
   both standalone and wrapped reads.

## Round 22 — Verify CPIO.GZ without a destination

CPIO's `070702` variant stores an unsigned byte sum for each file. The Gzip
wrapper protects the decoded stream, including `070701` files and CPIO
metadata. The existing first pass already completes both layers.
[CPIO format](https://man.archlinux.org/man/cpio.5.en) · [Libarchive format support](https://man.archlinux.org/man/libarchive-formats.5.en) · [Windows ANSI conversion](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar)

1. Reproduce the verifier refusal on `.cpio.gz` and `.cpgz` inputs independently
   decoded by libarchive. Retain the CPIO scanner, source pin, path checks and
   completed Gzip stream. Report entry totals only after those checks finish.
2. Register the verifier for the CLI and desktop Security page. Carry the
   explicit member-name encoding through the route and keep UTF-8 by default.
3. Exercise an unsigned byte sum failure within a valid Gzip stream, a failed
   Gzip checksum with a matching expected source digest, empty archives,
   cancellation followed by reuse, and both suffixes.

## Round 23 — Verify standalone Zstandard frames in place

Zstandard supports successive frames, optional content checksums and
skippable frames. The reference CLI's test operation drains decoded data and
checks the stream without writing files.
[Zstandard specification](https://www.rfc-editor.org/rfc/rfc8878.html) · [Zstandard test option](https://man.archlinux.org/man/zstd.1.en#t)

1. Reproduce the verifier refusal for independently framed `.zst` and `.zstd`
   inputs that the current reader can restore.
2. Register the bounded Zstandard reader for read-only verification. Check
   cancellation before subsequent physical input windows, including while a
   skippable frame produces no decoded bytes.
3. Check mixed frame sequences, empty data, checksummed and checksumless
   frames, short input, trailing data and altered checksums. Compare reported
   byte counts and exact restored contents, then retry after cancellation.

## Round 24 — Verify supported XAR archives without extraction

XAR stores its table of contents separately from heap data. Stored members
can be read and counted directly. Zlib members also supply a stream checksum.
FlitzZip's first extraction pass already reads both kinds to completion.
[XAR format](https://github.com/mackyle/xar/wiki/xarformat) · [Libarchive XAR options](https://man.archlinux.org/man/archive_write_set_options.3.en#toc-checksum) · [Zlib specification](https://www.rfc-editor.org/rfc/rfc1950.html)

1. Reproduce the verifier refusal with independently framed stored and zlib
   members that libarchive can decode. Keep the existing XAR subset and put
   the complete first pass behind the shared verification route.
2. Retain the source pin and original checkpoints during table-of-contents
   and payload validation. Report totals only after all stored extents and
   zlib streams finish.
3. Check successful readback and restore, cancellation with retry, a corrupt
   zlib payload under a matching source digest, and continued refusal of an
   unsupported TOC checksum mode. Document the extent check for stored data.

## Round 25 — Report completed verification as JSON

Restic documents machine-readable command output as a scripting interface.
RFC 8259 defines UTF-8 interchange and the range that floating-point consumers
can represent exactly. FlitzZip already writes a versioned inspection document.
[Restic scripting guide](https://restic.readthedocs.io/en/stable/075_scripting.html) · [JSON specification](https://www.rfc-editor.org/rfc/rfc8259.html)

1. Establish that the current text verification succeeds on an independently
   written archive and that `verify --json` is refused.
2. Share JSON escaping and integer output with inspection. Report the format,
   completed entry and byte counts, actual GPU use, and optional source hash,
   digest comparison and Defender result. Write one document after all
   requested checks succeed. Keep the existing default text output.
3. Check an independently hashed archive, successful readback without a
   digest, hash-only reporting, and failed digest, decode and scan cases.
   Require empty stdout on verification failure and select the format matrix
   when either reporting header or the shared JSON formatter changes.

## Round 26 — Read concatenated Bzip2 members

Libbzip2 supports concatenated streams by starting the next decoder at the
first unused byte. Python's file and convenience readers expose the resulting
decoded bytes as one stream.
[Libbzip2 manual](https://sourceware.org/bzip2/manual/manual.html) · [Python Bzip2 interface](https://docs.python.org/3/library/bz2.html)

1. Reproduce the old refusal with independent Bzip2 members and one POSIX
   TAR byte stream split inside a record. Compare file bytes with the reference
   CLI and Python.
2. Share the forward pinned input window with Gzip. Retire each libbzip2
   decoder before starting the next, preserve unread compressed bytes and
   expose cancellation between physical windows.
3. Check different block-size levels, empty members, a failed middle checksum
   and a short final stream. Require exact standalone and wrapped data and
   preservation of the old target on a failed staged restore.

## Round 27 — Read an exact codec range from a pinned file

RPM headers identify the byte range containing the package payload. The codec
only needs that range. XZ stream padding belongs to the codec's range, and
Zstandard may retain decoded output across input calls.
[RPM package format](https://rpm.org/docs/latest/manual/format_v4.html) · [XZ file format](https://tukaani.org/xz/xz-file-format.txt) · [Zstandard streaming API](https://raw.githubusercontent.com/facebook/zstd/v1.5.7/lib/zstd.h)

1. Establish that each Gzip, Bzip2, XZ and Zstandard fixture reads correctly
   alone. Place the same bytes between unrelated outer records to exercise a
   physical range with both a start and an end.
2. Admit an exact range against the pinned file size and perform one checked
   seek. Share the forward window with the four readers, retaining their
   window sizes and individual finish rules. A native read refusal before
   the declared end fails as an I/O error.
3. Check exact subrange output, adjacent bytes, short and out-of-bounds ranges,
   codec completion and original cancellation errors. Add a Windows read-lock
   control after a valid XZ member and before the end of its legal padding.

## Round 28 — Inspect and verify RPM payloads in place

RPM keeps its CPIO payload after the lead, signature and main header. The
payload format and compressor tags describe the supported byte stream. The
existing RPM and CPIO readers already admit the metadata needed to restore it.
[RPM package format](https://rpm.org/docs/latest/manual/format_v4.html) · [RPM payload tags](https://rpm.org/docs/latest/manual/tags) · [CPIO format](https://man.archlinux.org/man/cpio.5.en)

1. Establish that each of the five payload types restores and that the
   previous inspector and verifier refuse the same fixture.
2. Read the raw or compressed CPIO extent from the pinned package. Share
   existing CPIO path, type and member-check admission. Finish any compression
   wrapper before publishing an inventory or completed verification counts.
3. Exercise destination previews and digest checking when the temporary
   directory is unusable, and check cancellation, exact restored bytes, inner
   and outer integrity failures, and explicit filename decoding. The result
   describes payload readback. Package installation and signature trust have
   their own validation requirements.

## Round 29 — Validate the XAR SHA-1 table of contents

Libarchive writes a SHA-1 table-of-contents checksum by default. The stored
digest covers the compressed XML and the XML declares its heap extent.
Windows CNG provides the format's required digest algorithm.
[XAR format](https://github.com/mackyle/xar/wiki/xarformat) · [Libarchive XAR writer options](https://man.archlinux.org/man/archive_write_set_options.3.en#toc-checksum) · [Windows hash creation](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptcreatehash)

1. Reproduce the refusal on libarchive-written XARs with stored and zlib
   members. Independently hash their compressed TOC bytes and verify the heap
   digest location and member output.
2. Admit the SHA-1 mode in the header and collect its one TOC checksum record.
   Hash the existing bounded compressed reads and check the recorded digest
   before exposing an inventory or admitting extraction. Validate the digest
   extent against the immutable package length and each file range.
3. Check both XAR readback routes, exact restoration, checksum mismatches,
   malformed declarations, conflicting extents and cancellation. The SHA-1
   value checks the legacy format's TOC. A trusted expected SHA-256 can check
   the complete source.

## Round 30 — Verify XAR member checksums

Libarchive records separate digests for stored bytes and decoded bytes. Its
XAR writer supports SHA-1, MD5, SHA-256 and SHA-512. Apple's reader recognizes
the Yosemite `unarchived-checksum` spelling for the decoded digest.
[Libarchive XAR writer](https://github.com/libarchive/libarchive/blob/master/libarchive/archive_write_set_format_xar.c) · [Libarchive XAR reader](https://github.com/libarchive/libarchive/blob/master/libarchive/archive_read_support_format_xar.c) · [Apple XAR hash handling](https://github.com/apple-oss-distributions/xar/blob/main/xar/lib/hash.c)

1. Confirm with libarchive and an independent hash that a change to stored
   file bytes leaves the TOC checksum valid and fails the member digest.
2. Admit each supported digest declaration once per file. Keep the two
   checksum scopes distinct and retain digest storage only for files that
   declare one. Treat checksumless members as supported.
3. Hash the existing encoded and decoded windows before reporting readback
   or publishing a staged file. Reuse an equal algorithm on stored bytes
   and cache Windows algorithm providers across members.
4. Verify the libarchive checksum options for stored and zlib payloads.
   Exercise malformed declarations, independently mismatched checksums,
   empty members, cancellation and overwrite preservation.

## Round 31 — Admit the remaining standard XAR TOC digests

Apple and libarchive define the same five header modes. MD5, SHA-256 and
SHA-512 use the same compressed-TOC scope as SHA-1 and declare the appropriate
digest length in the heap. The existing member algorithms can serve the TOC.
[Apple XAR header](https://github.com/apple-oss-distributions/xar/blob/main/xar/include/xar.h.in) · [Libarchive XAR writer](https://github.com/libarchive/libarchive/blob/master/libarchive/archive_write_set_format_xar.c) · [Windows CNG algorithms](https://learn.microsoft.com/en-us/windows/win32/seccng/cng-algorithm-identifiers)

1. Establish which independently written variants the previous reader rejects
   and confirm the digest and extent of each.
2. Share a typed algorithm between header admission, the XML declaration,
   expected digest length and the existing window hasher. Continue rejecting
   unknown header modes and declarations that disagree with the header.
3. Check all standard modes across inspection, verification and extraction.
   Include exact restored bytes, old archives, short or conflicting extents,
   a valid outer digest with a damaged internal digest and retry.

## Round 32 — Expose a machine-readable format catalog

Archive tools such as `lsar` offer structured listings, and system tools
such as `podman info` expose capabilities as JSON. FlitzZip already offers
JSON inspection and verification. A matching discovery command lets scripts
select the supported operation and filename options before opening a file.
[lsar manual](https://manpages.debian.org/bookworm/unar/lsar.1.en.html) · [Podman info options](https://docs.podman.io/en/latest/markdown/podman-info.1.html) · [JSON interoperability](https://www.rfc-editor.org/rfc/rfc8259#section-8.1)

1. Capture the ordinary and extended text rows and confirm the current CLI
   rejects `formats --json`.
2. Emit a versioned JSON catalog from the same registry as the text command.
   Include the listed filename extensions, create/extract support, inspection
   and verification capabilities, optional flags and implementation metadata.
3. Check every row against the existing text output and independent operation
   expectations. Exercise exact text compatibility, UTF-8 JSON, boolean types,
   filename aliases and argument refusal. Catalog discovery requires no
   archive or device probe.

## Round 33 — Decode compressed RPM payloads directly during restore

RPM's CPIO payload starts after the package headers. Libarchive exposes that
remaining stream to its compression and CPIO readers. FlitzZip's exact-range
codecs already support this layout during inspection and verification.
[RPM package layout](https://rpm.org/docs/latest/manual/format_v4.html) · [Libarchive RPM filter](https://github.com/libarchive/libarchive/blob/master/libarchive/archive_read_support_filter_rpm.c)

1. Trace exact restores from independent inputs and count the temporary
   compressed payload files created for each codec.
2. Connect those codecs to the pinned source range during extraction.
   Keep one private decoded CPIO file so CPIO can validate the package tree
   before output without running the outer decoder twice. Keep the existing
   limits and finish checks, and use scoped cleanup for the temporary file.
3. Keep the cancellable preparation transition, decoded-window callbacks and
   CPIO publication. Check exact restored bytes, absence of the compressed
   scratch file, late decoder failure, cancellation and overwrite retry.

## Round 34 — Restore stored RPM payloads without a CPIO scratch file

The stored RPM payload is already a CPIO stream at a known package offset.
CPIO padding is relative to each record, so the offset need not be four-byte
aligned. The seekable CPIO reader can retain physical member offsets through
its regular-file publication pass.
[CPIO new ASCII and CRC formats](https://man.archlinux.org/man/cpio.5.en#New_ASCII_Format) · [RPM package layout](https://rpm.org/docs/latest/manual/format_v4.html)

1. Confirm with an independent trace that stored RPM creates one extra
   private CPIO file beyond the per-member publication files.
2. Scan directly from the first CPIO record. Drain file data and permitted
   trailer padding through the pinned package extent before publishing, and
   retain absolute member positions for the existing CPIO restore pass.
3. Check both new ASCII and CRC variants at an unaligned package offset.
   Verify parsed paths, data, padding, progress across multiple windows,
   cancellation before publication, source reuse and absence of an archive
   scratch file.

## Round 35 — Verify plain CPIO with or without member checksums

Libarchive writes new ASCII archives as `070701`. CRC-format CPIO uses
`070702` and stores a 32-bit sum of the unsigned file bytes. Both forms
can include padding after the trailer.
[CPIO format](https://man.archlinux.org/man/cpio.5.en) · [Libarchive newc writer](https://github.com/libarchive/libarchive/blob/v3.7.7/libarchive/archive_write_set_format_cpio_newc.c) · [GNU cpio formats](https://manpages.debian.org/trixie/cpio/cpio.1.en.html)

1. Establish that a libarchive-written archive, a CRC archive with several
   paths, and an empty archive are readable through an independent reader.
   Record the previous verifier's response to each.
2. Register plain CPIO verification with the existing CLI and desktop
   dispatch. Read the entire pinned source, including unchecked members and
   trailer padding. Reuse that reader for stored RPM inspection. Keep plain
   CPIO metadata previews fast by continuing to seek over unchecked members.
3. Check both name-encoding choices, byte and entry counts, optional source
   digests and read-only success. Exercise cancellation partway through a
   large unchecked member and detect a damaged checked member. Compare the
   full capability catalog with the preceding checkpoint.

## Round 36 — Read back uncompressed TAR

POSIX USTAR and PAX use 512-byte records and a checksum on each header.
Their ordinary file data has no corresponding payload checksum. GNU tar
and Python tarfile provide independent readers for the existing USTAR,
PAX and GNU long-name paths.
[POSIX pax](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html) · [Libarchive TAR format](https://man.archlinux.org/man/tar.5.en) · [Python tarfile](https://docs.python.org/3/library/tarfile.html)

1. Compare directory, empty, long-name and multi-window fixtures through
   GNU tar, Python and the current CLI. Record the missing plain verifier.
2. Verify every member and its record padding through the existing scanner.
   Read the physical tail through the pinned source extent after logical
   termination. Keep ordinary inspection's indexed skip path and the five
   existing compression-wrapper checks.
3. Check header sums, short headers and payloads, complete readback counts,
   callback interruption and retry. Show how a trusted SHA-256 detects
   a changed ordinary file in an otherwise structurally valid TAR.

## Round 37 — Read back AR libraries and Debian package containers

GNU and BSD store long names differently. An AR library can also contain
a symbol index. A Debian binary package stores its version, control archive
and data archive as distinct outer AR members. These containers provide
lengths and framing for their members.
[POSIX ar](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/ar.html) · [OpenBSD AR format](https://man.openbsd.org/ar.5) · [LLVM ar formats](https://llvm.org/docs/CommandGuide/llvm-ar.html) · [Debian binary package format](https://manpages.debian.org/trixie/dpkg-dev/deb.5.en.html)

1. Use GNU ar to create an indexed library and dpkg-deb to build a small
   package. Compare the member names, byte counts and contents with the
   existing scanner. Include BSD long names and an empty archive.
2. Read every member and alignment byte through the pinned source.
   Preserve the treatment of symbol and name tables as bookkeeping and
   report only regular members in the final totals. Keep the existing fast
   metadata path for inventory and restore preparation.
3. Exercise large regular and symbol-table payloads, cancellation, retry,
   short records, the CLI and the shared desktop dispatcher. State the outer
   container scope for DEB and the role of an optional known source digest.

## Round 38 — Reconcile published format descriptions with the readers

The format guide still described XAR TOC checksums as unsupported, and the
desktop guide omitted four read-only verification routes. The operation
catalog and the independent archive fixtures provide the source for these
user-facing descriptions.
[Apple XAR header](https://github.com/apple-oss-distributions/xar/blob/main/xar/include/xar.h.in) · [Debian binary package format](https://manpages.debian.org/trixie/dpkg-dev/deb.5.en.html)

1. Compare the public guides with the compiled catalog and the XAR TOC and
   member fixtures. Distinguish archive digests from publisher signatures.
2. Update the format matrix introduction and desktop verification guide.
   Point readers to the runtime catalog for operation-specific flags.
3. Check all 36 catalog rows and rerun the independent XAR cases for the
   five declared table-of-contents modes.

## Round 39 — Honor write verification at the creation API

A request to verify an archive before publication has to reach its writer.
The CLI and desktop checked this option separately. Direct callers could
request it from eleven other writers and receive success with zero verification
callbacks and replacement of the previous file.
[GNU tar verification option](https://manpages.debian.org/trixie/tar/tar.1.en.html) · [Gzip stream testing](https://manpages.debian.org/trixie/gzip/gzip.1.en.html)

1. Compare the CLI with the shared creation entry point for every enabled
   writer using an independent existing-output sentinel and a callback that
   interrupts verification.
2. Admit the option against the chosen writer in the shared operation
   router before opening input or output. Keep verification and publication
   owned by each capable writer.
3. Check agreement between the runtime catalog, CLI, desktop and direct API.
   Verify that an unsupported request leaves both absent and existing
   destinations untouched and that supported native and ZIP checks still run.

## Round 40 — Verify TAR writers before replacing the destination

The four TAR writers already serialize the same manifest into private
output. Closing a Gzip, Bzip2 or Zstandard writer finishes its framing.
Reading that file with the matching TAR verifier can check the structure,
wrapper and member totals before publication.
[TAR format](https://man.archlinux.org/man/tar.5.en) · [Gzip format](https://www.rfc-editor.org/rfc/rfc1952.html) · [Bzip2 testing](https://manpages.debian.org/trixie/bzip2/bzip2.1.en.html) · [Zstandard format](https://www.rfc-editor.org/rfc/rfc8878.html)

1. Establish that all four routes refuse the option before creating a
   destination. Retain the current manifest order, serialized Zstandard
   size estimate, level selection, output size and worker telemetry.
2. Share the manifest, write, close, optional verification and publication
   lifecycle. Reopen the private file with its explicitly selected TAR
   format, compare decoded bytes and entry totals with the write, and retain
   the original observer throughout.
3. Check absent and existing destinations, interruption in readback, retry,
   sources containing the destination, exact output through independent
   readers and stable capabilities for other writers.

## Round 41 — Check CPIO and AR creation against the written member inventory

Plain `newc` records contain member sizes and paths. The Gzip wrapper adds
CRC32 and ISIZE. AR encodes only regular files, so an empty directory writes
an eight-byte empty library. Its CPIO counterpart contains a directory record.
[CPIO records](https://man.archlinux.org/man/cpio.5.en) · [POSIX ar](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/ar.html) · [Gzip format](https://www.rfc-editor.org/rfc/rfc1952.html)

1. Preserve the original public writers and add shared creation options to
   the CPIO, CPIO.GZ and AR routes. Capture sources before reserving output.
2. Finish and close the private file, perform readback and compare logical
   member and file-byte counts before replacing the destination.
3. Compare checked output to the original encoding, independently read
   empty and populated archives, and interrupt before publication. Check
   both destination states, recovery and deliberate count disagreements.

## Round 42 — Verify standalone compressed output before publishing it

Gzip stores a member CRC and length modulo 2³². Bzip2 carries block and stream
checksums. FlitzZip writes Zstandard frames with a content checksum and
omits their optional content-size field. A fresh decoder can check the encoded
stream and compare its exact decoded length with the source captured for writing.
[Gzip format](https://www.rfc-editor.org/rfc/rfc1952.html) · [Bzip2 manual](https://sourceware.org/bzip2/manual/manual.html) · [Zstandard format](https://www.rfc-editor.org/rfc/rfc8878.html)

1. Reuse a single-file writer lifecycle for Gzip, Bzip2 and Zstandard while
   retaining their codec windows, wire options, level validation and telemetry.
2. Hold the source pin through optional readback and keep the previous
   destination visible until the private reader has checked both lengths.
3. Compare checked and unchecked encodings at levels 1, 5 and 9 through two
   independent reader interfaces for each format. Cover empty inputs, complete
   windows, multi-window inputs, worker selection, cancellation and retry.

## Round 43 — Identify an archive and query its capabilities in one command

The catalog already describes what the installed application can do with
each format. Scripts can use the detector and that catalog row together.
`lsar` and `ffprobe` offer precedents for machine-readable file information.
[lsar](https://manpages.debian.org/trixie/unar/lsar.1.en.html) · [FFprobe](https://ffmpeg.org/ffprobe.html) · [POSIX option syntax](https://pubs.opengroup.org/onlinepubs/9799919799/basedefs/V1_chap12.html) · [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259)

1. Preserve existing signature detection, filename fallback, text fields and
   error status. Report built-in support for recognized-only formats.
2. Implement `identify [--json] [--] <archive>` with one schema-versioned
   object and the same field serializer as each catalog row.
3. Compare output against the original command and the runtime catalog for
   every suffix. Cover misleading names, Unicode, literal option spellings,
   recognized-only entries, unknown inputs and excluded Office packages.

## Round 44 — Read an ISO image once after validating its primary directory

ECMA-119 permits several file names to reference one data extent. Its primary
volume and directory records also identify the volume on which the data lives.
A readback can count the names logically and read each image byte once after
the primary directory scan. The basic format stores no per-file checksum.
[ECMA-119](https://ecma-international.org/publications-and-standards/standards/ecma-119/) · [Linux ISO fields](https://github.com/torvalds/linux/blob/v6.12/include/uapi/linux/iso_fs.h) · [libarchive ISO reader](https://github.com/libarchive/libarchive/blob/v3.7.7/libarchive/archive_read_support_format_iso9660.c)

1. Compare libarchive and PyCdlib images containing nested files, empty
   files, partial blocks and several names sharing a physical data extent.
2. Validate single-volume assignments and both endian field copies in the
   primary directory. Read the entire pinned image in bounded windows.
3. Check the physical read trace, logical entry and byte counts, digest,
   cancellation in trailing data, and the repo's independent smoke fixture.

## Round 45 — Read back a Unix Compress stream with an explicit recovery layout

Historical FlitzZip streams can align LZW width changes differently from
standard `.Z` streams. Some physical inputs have two valid decoded lengths.
The extraction choice is equally relevant when a caller requests readback.
Unix Compress stores neither a decoded length nor a payload checksum.
[POSIX compress](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/compress.html) · [ncompress](https://manpages.debian.org/trixie/ncompress/compress.1.en.html) · [GNU gzip compatibility](https://www.gnu.org/software/gzip/manual/gzip.html)

1. Establish standard outputs with ncompress and GNU gzip, and retain
   independent hand-packed examples with one or two valid layouts.
2. Share a pinned source, header and layout selection with extraction. Decode
   to a count, consume the physical tail, and borrow the original observer.
3. Admit `verify --z-alignment` only for `.Z`. Compare trusted input digests,
   test both explicit results and exercise interruption, an empty input, and
   standard streams across width changes.

## Round 46 — Verify legacy LZMA-Alone without creating an output file

The 13-byte LZMA-Alone header can declare the decoded size or mark it as
unknown. Marked and markerless endings both occur in known-size streams.
The existing LZMA SDK decoder already implements these rules for extraction.
[LZMA-Alone format](https://github.com/tukaani-project/xz/blob/master/doc/lzma-file-format.txt) · [Python LZMA](https://docs.python.org/3/library/lzma.html)

1. Capture known-size and unknown-size examples, including empty streams,
   marked endings and independent markerless SDK fixtures.
2. Share bounded physical input, size accounting and decoder completion
   between extraction and verification. Count the single member even when empty.
3. Compare xz and Python producers, exact physical window boundaries,
   callback interruption and retry, surplus bytes and declared lengths.

## Round 47 — Check Unix Compress output through its known standard encoding

Current FlitzZip writers emit the standard `.Z` layout. An explicit decode
of the private output can compare its measured length with the encoder's packed
bytes and compare the decoded length with the pinned source, including an empty file.
[ncompress](https://github.com/vapier/ncompress) · [GNU gzip](https://www.gnu.org/software/gzip/manual/gzip.html)

1. Keep the existing source admission, final partial byte, writer APIs
   and post-close checkpoint. Return the physical count from the encoder.
2. Read the staged output using standard alignment, compare both lengths,
   and replace the destination only after the observer accepts completion.
3. Compare old, optional and checked output across the 9-to-10-bit transition,
   dictionary growth, empty input and retries. Read each output independently
   with upstream ncompress and GNU gzip.

## Round 48 — Make a repeated directory backup independent of its previous archive

When the output file already existed below a selected folder, each new archive
embedded its predecessor even though writing and readback both succeeded. A
backup should contain the selected source data on every run. GNU tar recognizes
its own output, and libarchive exposes the output device and inode to its writer.
[GNU tar warnings](https://www.gnu.org/software/tar/manual/html_node/Warnings.html) · [libarchive writer](https://github.com/libarchive/libarchive/blob/v3.7.7/libarchive/archive_write.c)

1. Reproduce the growth using an ordinary source tree and examine the
   embedded member bytes with a second implementation.
2. Capture the destination identity once while building creation manifests.
   Omit its file object and aliases discovered below a selected directory,
   refuse an explicitly selected output, and keep distinct files with the
   same name. Preserve source pinning and manifest counters.
3. Compare three consecutive backups in all nine directory-capable formats.
   Check exact member contents and counts, hard links, explicit collisions
   and the independent file left behind by atomic replacement.

## Round 49 — Inspect the wire version and encoding methods before native recovery

A native archive can outlive the machine that created it. The admitted FLZIP
index already exposes the physical version and top-level encoding method of
each block. A script can inspect those fields and then choose a CPU readback
and restore on a supported Windows installation.
[FLZIP wire format](../native-flzip-format.md) · [ZIP APPNOTE](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT) · [7z format](https://github.com/ip7z/7zip/blob/24.09/DOC/7zFormat.txt)

1. Retain the version read from the header and count the admitted top-level
   method IDs during the existing index pass. Keep inspection free of new
   payload reads or runtime setup.
2. Add the native fields to JSON inspection. Preserve the established text
   report and the compatibility formats' JSON. Keep payload verification a
   separate operation.
3. Inspect an independently assembled legacy raw archive and a mixed-method
   version-six archive. Compare the method counts to the encoded index,
   then restore and compare the source bytes with the public CPU commands.

## Desktop inventory and restore preview

With one unrelated file in a destination, the desktop overwrite predicate requested
confirmation. The CLI preview for the same directory and an eight-entry archive reported zero
blocked members. Explorer lets users open a compressed folder to see individual items. The
proposed desktop journey starts with the archives checked in the Queue.
[Microsoft compressed-folder guide](https://support.microsoft.com/en-us/windows/experience/storage-filemanagement/zip-and-unzip-files)

1. Add **Preview contents** to Extract. Share `extract_layout` between `draw_extract_page`,
   `handle_extract_click` and `add_extract_focus_targets`. Reuse Queue and History visible-row
   scrolling for path, kind, declared bytes and destination status. Group rows under their
   source archive and actual destination. Show the inventory reader’s reported payload and
   wrapper checks.
2. Capture checked archives in extraction order, destination, name encoding and overwrite
   choice as `start_extract` does. Call `extraction_outputs_for_archives` once for the entire
   selection so a single archive uses the selected root and batch names such as `report (2)`
   match restoration. Use `archive_supports_inspection` and `inspect_archive` per archive.
   Mark unsupported or failed inspections individually so a mixed batch cannot appear
   conflict-free.
3. Use `run_job` and its owned `BackgroundJob` for scanning. Forward Stop and close through
   inspection checkpoints. Publish one immutable result to the window thread, render only
   visible rows and discard stale results after selection or settings changes. Preview creates
   no destination. Start extraction explicitly and repeat admission against the current files.
4. Show root conflicts separately. Existing directories can be reused. An existing regular
   file blocks the default policy and becomes a named replacement under explicit overwrite. A
   blocked parent, type conflict or source-archive alias stays blocked. Show the named
   replacements before confirming. Skip replacement confirmation for an unrelated file in a
   fully checked batch. Keep the existing conservative confirmation for uninspectable inputs.
5. Before exposing the action, compare CLI and desktop rows on native Windows for empty and
   unrelated destinations, actual replacements, blocked parents, source aliases, mixed-format
   batches, colliding archive names and changes after preview. Exercise keyboard and
   screen-reader navigation, long Unicode paths, scaled rendering, a large inventory, Stop,
   close during inspection and retry. Verify caller files and missing destinations remain
   untouched.

## Delivery order

| Priority | User outcome | Implementation and acceptance |
| --- | --- | --- |
| 1 | See which paths and byte counts an archive declares | Ship the `inspect` foundation for FLZIP and supported ZIP/ZIPX after its Windows CLI and direct consumers pass. |
| 2 | Know whether a chosen restore directory contains conflicts | Reuse the inventory and Windows path policy for a read-only destination check. Cover existing files, existing directories, occupied parents, linked paths and a missing destination. Preview results describe the check at that moment. Extraction repeats admission before publishing. |
| 3 | Verify the expected archive and readback result together | Qualify `verify --expect-sha256` across FLZIP, ZIP and supported ZIPX using independent digests and the pinned source contract. |
| 4 | Use the same workflow from the Windows frontend | Connect the shared inspection operation to the existing native UI after CLI qualification. Check keyboard, screen reader, long paths, destinations and cancellation on Windows before exposing it there. |
| 5 | Broaden supported inputs by validated use cases | Qualify the TAR family, supported XAR subset, CPIO variants, AR/DEB outer containers, 7z and basic ISO 9660. Run the existing CLI and GUI format routes through their shared backend. |
| 6 | Demonstrate a native compression advantage for specific workloads | Finish the existing correctness and release gates first. Use representative comparisons when measurement is authorized, and publish testable results with workload and device scope. |

The [implementation plan](../../IMPLEMENTATION_PLAN.md) continues to govern
the Windows HIP beta and candidate distribution. The workflow work uses
existing archive parsers and wire formats. Each new format or frontend consumer
needs its own evidence before becoming a supported feature.

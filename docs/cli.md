# Command-line Guide

Examples use PowerShell. From the extracted portable package, select the
executable once; `&` invokes the path stored in `$FlitzZip`, including paths
containing spaces:

```powershell
$FlitzZip = (Resolve-Path ".\bin\flitzzip_cli.exe").Path
& $FlitzZip --help
& $FlitzZip help extract
```

Use `help <command>` or `<command> --help` to see that command's options.
The archive commands also show a working example. Help can run before you
have an archive or an available device. To choose a format, use the `format`
key from `formats --operations` and check its capability for the operation.

For a source build, use `.\build\Release\flitzzip_cli.exe` in the assignment
instead. Input and output paths below are examples; quote paths containing
spaces. Commands return `0` on success, `1` on operation or option-validation
failure and `2` when a missing or unknown command prints usage.

Archive commands reject unknown options before writing output. For a filename
beginning with `--`, put `--` after all options and before the input paths, for
example `& $FlitzZip verify --sha256 -- "--archive.zip"`. Identification, extraction,
inspection and verification each accept exactly one archive path, including after
this separator.

## Check readiness and inspect archives

```powershell
& $FlitzZip dependency-check
& $FlitzZip gpu-info
& $FlitzZip formats
& $FlitzZip formats --operations
& $FlitzZip formats --json
& $FlitzZip identify "archive.tar"
& $FlitzZip identify --json -- "--backup.tgz"
& $FlitzZip inspect "archive.zip"
```

`dependency-check` checks runtime prerequisites; `gpu-info` reports the HIP
backend. `formats` lists the build's create/extract capabilities.
`formats --operations` appends `can_inspect`, `can_verify`,
`can_verify_after_write`, `accepts_compression_level`, `extract_name_encoding`
and `inspect_name_encoding` to each format row. `identify` detects an
archive's format without extracting it.

`formats --json` returns one UTF-8 document with `schema_version` set to 1
and a `formats` array. The objects use the same fields as the extended text
rows, with an `extensions` array of listed suffixes and boolean capability
values. Use `format` as the key to match results from `inspect --json` and
`verify --json`. The catalog describes built-in support, so `gpu_native`
is a format capability. Use `gpu-info` to check the current device.

`identify --json` returns one UTF-8 object with `schema_version` set to 1
and the same fields as the detected format's catalog row. A recognized RAR
file, for example, returns `format` set to `rar` and `can_extract` set to
`false`. Identification uses signatures and filename hints. A recognized
suffix can produce a result even when a file is missing. When `can_verify`
is true, use `verify` to read back the archive. Unknown input returns exit
code `1` with a diagnostic on stderr and empty stdout. Put `--json` before
the path. Use `--` before a literal filename such as `--json`.

An extensionless Zstandard stream can start with one or more skippable
metadata frames. FlitzZip recognizes it when the first ordinary Zstandard
frame signature fits in the initial file probe. LZ4 shares the metadata
frame identifiers, so those bytes alone cannot identify the codec.

```powershell
$archive = ".\downloaded-archive"
$format = & $FlitzZip identify --json -- $archive | ConvertFrom-Json
if ($LASTEXITCODE -eq 0 -and $format.can_verify) {
    & $FlitzZip verify -- $archive
}
```

`inspect` lists the admitted contents of FLZIP, ZIP, supported ZIPX, CAB, XAR, AR,
DEB, CPIO, CPIO.GZ, supported RPM payloads, 7z, basic ISO 9660 and the TAR
family, including TAR.GZ, TAR.BZ2, TAR.XZ, TAR.LZ and TAR.ZST. The summary shows
the archive size, entry count and declared decoded size. Each following UTF-8
line contains the member kind, declared decoded bytes and normalized relative
path, separated by tabs, in the reader's order. Directory rows report zero
bytes. The default payload status is
`payload=unchecked`. Use `verify` for decoded data readback on formats marked
`can_verify=true` by `formats --operations`.

Plain TAR uses header metadata and file extents. Inspection of a compressed
TAR also consumes the compression stream once and validates its framing and
any checks supported by that reader. It adds `compression_stream=validated`
when that pass completes. This field describes the wrapper. Individual TAR
files have no stored payload checksums.

XAR inspection admits the table of contents and file extents for the supported
subset. It verifies the compressed table of contents when the header declares
SHA-1, MD5, SHA-256 or SHA-512. Nested file rows can precede their directory
row. File payloads are read during verification and extraction.
[XAR format support](archive-format-support.md#xar-security-contract)

7z archives using Copy, LZMA, LZMA2, PPMd or Deflate can be verified and
restored through the bundled decoder. Inspection reads the bounded 7z archive
database, including compressed headers, and checks member names, declared
sizes and attributes. Verification and extraction read member payloads and
check available CRCs.

ISO inspection validates primary-volume records and declared extents without
mounting the image. Reported paths follow the native names used for extraction.
The directory scan leaves file payloads unchecked.

CAB inspection reads the single-cabinet file and folder tables and validates
the declared data-block extents. Member paths use the same filename encodings
as restore. Use `verify` to check the member payloads through the Windows decoder.

AR inspection omits symbol tables and GNU filename tables. For a DEB package,
it lists outer AR members such as `debian-binary`, `control.tar.*`, and
`data.tar.*`. It leaves the inner archives intact. CPIO inspection checks each
`070702` file's stored unsigned byte sum and reports `payload=member-checks`
with `checked_member_payloads` when those checks complete. CPIO.GZ also
validates the Gzip wrapper in the same scan. RPM inspection lists its CPIO
payload and completes the compression wrapper when one is present.

Use `--name-encoding utf8|system` with `inspect`, `verify` and `extract` when
the source archive and Windows use different encodings for unmarked names.

| Archive | Default for unmarked names |
| --- | --- |
| TAR, TAR.GZ, TAR.BZ2, TAR.XZ, TAR.LZ, TAR.ZST | Current Windows ANSI code page (`system`) |
| AR, DEB, CPIO, CPIO.GZ, RPM | UTF-8 (`utf8`) |

For an unmarked USTAR or GNU TAR written on a UTF-8 system, use the same choice
from preview through restore. PAX `path` records retain their own encoding,
including a declared `hdrcharset=BINARY`.

```powershell
& $FlitzZip inspect --json --name-encoding utf8 -- 'team.tar.gz'
& $FlitzZip verify --json --name-encoding utf8 -- 'team.tar.gz'
& $FlitzZip extract --name-encoding utf8 --output 'restored' -- 'team.tar.gz'
```

To check a restore directory before writing, run

```powershell
& $FlitzZip inspect --output "restored" "archive.zip"
```

The summary adds `destination_root` and `blocked_members`. A fourth column
shows each member's destination state. `available` and `existing-directory`
are clear under the default policy. `existing-file`, `conflicting-type`,
`blocked-parent`, and `reparse-point` explain why a path is blocked. Known
conflicts return `1` with the report. An inaccessible path fails with a
diagnostic. Checking a missing destination creates nothing. The report
describes current path occupancy. Extraction checks the destination again
before it publishes files.

For standalone WIM archives, `inspect --output` lists the restore paths from
every admitted image. A multi-image WIM lists members under `image-1`,
`image-2`, and subsequent numbered directories. The report shows declared file
sizes and destination occupancy. Member payloads are unchecked in preview.

Add `--overwrite` to preview the explicit replacement policy. The report
marks an existing regular file at a file member's destination as
`replace-existing-file` and counts it in `replacement_members`. Directories
in the wrong place, occupied parents and reparse points still block the plan.
A target that refers to the source archive, including a hard link, is reported
as `source-archive` and counted as blocked. The preview leaves the existing
files intact. Extraction checks permissions, file sharing and path state
before publication.

Use `--summary` to check a large inventory without printing individual paths.
Text output contains just the summary line. JSON keeps the archive totals,
validation details and destination counts, omits the `members` array and sets
`members_omitted` to `true`. For example, the following command checks the
entire destination and returns exit code 1 if any member is blocked.

```powershell
& $FlitzZip inspect --json --summary --output "restored" -- "archive.zip"
```

For the full member list, request a versioned UTF-8 JSON document.

```powershell
(& $FlitzZip inspect --json --output "restored" "archive.zip" | ConvertFrom-Json).members |
    Where-Object destination_status -eq "existing-file"
```

Schema version 1 reports `format`, `metadata`, `payload`, `entries`,
`archive_bytes`, `declared_output_bytes`, `checked_member_payloads` and
`compression_stream_validated`, plus `source_sha256` for the expected-digest
check. Each item in `members` has `kind`, `path`,
`size` and `destination_status`. With `--output`, `destination` contains
`root_status`, `blocked_members` and `has_conflicts`. With `--overwrite`, that
object also contains `replacement_members`. The destination fields are
`null` when no destination was checked. Read byte counts with a JSON consumer
that preserves 64-bit integers if exact large values matter.

Native FLZIP reports two additional fields. `wire_version` is the version
stored in the index and footer. `block_methods` lists each stored top-level
method as `{"id":0,"blocks":2}`, in ascending numeric ID order. That example
means the index declares two raw blocks. Empty files and directories have no
block descriptors. A version-16 packed archive additionally reports
`packed_members` and `packed_groups`; its method counts describe
expanded original member descriptors, not distinct group payloads.
Inspection leaves decoded payload checks to `verify`.
[Native wire method IDs](native-flzip-format.md#block-methods-in-inspection)

Exit code `0` means the inspection completed with no reported conflict.
Known destination conflicts return `1` with a complete document. An archive
or destination admission failure returns a diagnostic on stderr and leaves
stdout empty.

Use `inspect --expect-sha256 <64-hex-digits>` to require a known digest before
inventory admission and destination checks. The option accepts both hex cases
and works for every format that supports inspection. A match reports the
lowercase digest in `source_sha256`. JSON reports `null` when the check was
omitted. A mismatch leaves stdout empty. The digest check describes the
source file bytes, while the payload and compression fields describe the
inspection reader's own validation.

## Create and restore a native archive on the CPU

From the portable package on Windows, use `--force-cpu` to create, check and
restore a native archive. The first command verifies the private archive
before replacing the destination. The third checks the saved archive and
returns `"readback":"complete"` and `"gpu_used":false` in JSON.
CPU-only builds use the CPU readback and restore paths automatically.

```powershell
& $FlitzZip compress --format flzip --force-cpu --verify-after-write --output "archive.flzip" "path\to\folder"
& $FlitzZip inspect --json "archive.flzip"
& $FlitzZip verify --json --force-cpu "archive.flzip"
& $FlitzZip extract --force-cpu --output "restored" "archive.flzip"
```

### Trade additional CPU time for smaller native archives

For archival data where creation time matters less than size, explicitly
select CPU maximum mode:

```powershell
& $FlitzZip compress --format flzip --force-cpu --cpu-maximum --compression-level 9 --workers 1 --verify-after-write --output "compact.flzip" -- "path\to\folder"
```

On ordinary blocks of at least 4 KiB, this keeps the smallest complete
frame among the usual nested effort policies and Zstandard levels 19
and 22. The CLI defaults the base effort to nine in this mode unless
you explicitly request another level. Uniform, exact or sufficiently small sparse-pattern blocks,
and short Deflate tails keep their existing policy. The native format
and restoration requirements do not change; existing compatible
FLZIP readers can verify and restore the result. No new reader flag
is required.

This opt-in profile can take considerably longer and consume more
encoder memory. Start with a small worker count on limited-memory
systems; the same host-RAM admission threshold still applies.
It is not a guarantee of a smaller file than every other codec.
The standard numeric-effort default and memory-benchmark cohorts
are unchanged. The option requires forced CPU and excludes Neutron
star and required-GPU creation.

### Compress structured data with reversible transforms

For numeric measurements, CSV/tabular data, repetitive exact values
and decimal-rich text, try the opt-in native CPU structured profile.

```powershell
& $FlitzZip compress --force-cpu --cpu-structured --compression-level 5 --workers 1 --verify-after-write --output "structured.flzip" -- "path\to\folder"
```

The profile tries sampled reversible numeric, decimal, literal column,
palette and marker candidates. It retains the actual standard native
winner unless a complete structured payload is strictly smaller.
Combine `--cpu-maximum` for exhaustive structured search and the
existing additional high ordinary efforts. These options require
`--force-cpu`, native FLZIP creation and blocks at most 8192 KiB.
The structured option alone keeps the normal base effort default;
maximum mode still defaults to nine. Ordinary structured subtypes
require a version-12-capable reader; the new lag-aware interleaved
16-bit subtype requires version 15. No new option is needed to
verify or extract either. An older reader remains compatible if no
structured method is selected. Creation can take additional time
and memory, and a smaller archive than ordinary Zstandard,
7-Zip or another structured compressor is not universal.
[Exact native layout and resource contract](native-structured-block.md)

### Select the complete maximum CPU portfolio

```powershell
& $FlitzZip compress --force-cpu --cpu-portfolio --workers 1 --verify-after-write --output "portfolio.flzip" -- "path\to\folder"
```

This explicitly selects the combined maximum ordinary and
structured choices plus a bounded raw LZMA2 candidate portfolio.
It defaults the base effort to nine, requires blocks at most
8192 KiB, and must not be combined with the two previous CPU
profile flags because it already includes them. The strict
per-block minimum retains earlier winners on ties and will not
increase the selected stored payload compared with the same
combined profile. This high-effort profile can take substantially
more time and memory. A selected LZMA2 method needs a
version-13-capable reader; if none wins, earlier archive
versions remain usable. [Raw LZMA2 contract](native-lzma2-block.md).

### Select the density-priority CPU profile

```powershell
& $FlitzZip compress --force-cpu --cpu-density --workers 1 --verify-after-write --output "density.flzip" -- "path\to\folder"
```

This explicitly includes all CPU portfolio candidates and adds a
bounded context-model PPMd trial for text-like blocks. It defaults
to level nine, requires blocks at most 8192 KiB and cannot be
combined with the preceding CPU profile switches. It is a density
choice, not a faster general profile: substantial size savings on
long text may cost significantly more verification and restoration
time. Choose the earlier `--cpu-portfolio` for its unchanged
size/restore tradeoff, or the practical `--cpu-structured` profile
for lower creation effort. A selected PPMd frame requires a
version-14-capable reader; if no new candidate wins the prior
archive bytes and required version remain unchanged.
[Exact PPMd contract](native-ppmd-block.md) and
[measured density tradeoff](development/alternate-ordinary-codec-research.md#native-context-model-portfolio-checkpoint).

### Pack related small files for maximum CPU density

```powershell
& $FlitzZip compress --force-cpu --cpu-packed --workers 1 --verify-after-write --output "packed.flzip" -- "path\to\folder"
```

This explicit profile includes the CPU density candidates and
also trials one bounded common payload for related consecutive
small files. It defaults to effort nine, uses at most 1 MiB
(decoded) per group and respects smaller block sizes. Up to 256
nonempty members share a group; directory and empty-file names
remain separately represented. The writer compares against every
actual independent density winner and charges all additional
group/index fields before selection. Unprofitable groups,
opaque controls and single/large members retain the ordinary
independent representation and its previous required version.

`--cpu-packed` requires `--force-cpu` and cannot be combined
with other CPU profile flags, GPU modes or `--deduplicate`.
This is a density choice with extra creation trials; it does
not imply faster creation or restoration. Full and selected
recovery verify the complete group CRC and the original member
CRC. A selected group needs at least a version-16-capable reader;
selecting the separate compact index additionally requires version 17.
[Exact packed layout](native-flzip-format.md#packed-entry-layout-version-16)
and [complete cohort evidence](development/grouped-member-research.md).

### Compress the native index

```powershell
& $FlitzZip compress --force-cpu --cpu-packed --compact-index --workers 1 --verify-after-write --output "compact.flzip" -- "path\to\folder"
```

The separate `--compact-index` option compares actual bounded metadata
representations after all native payloads are written. It can be used
with ordinary CPU creation, the structured/maximum/portfolio/density
profiles, packed density, or exact deduplication. It retains every
original path, size, CRC, block descriptor and payload byte. It requires
`--force-cpu` and native FLZIP creation, and cannot be used with GPU modes.

An index smaller than 4 KiB, larger than 8 MiB, outside the memory
budget or without a meaningful complete size gain keeps its exact
previous archive bytes and version. A selected compact index requires
a version-17-capable reader; the complete original metadata is
reconstructed before full or selected recovery. The optional CPU
trials add creation and index readback work. They do not imply
faster physical archive creation or recovery.
[Version-17 layout](native-flzip-format.md#compact-index-layout-version-17)
and [exact research](development/compact-index-research.md).

On the nine frozen development folders, `--cpu-packed --compact-index
--compression-level 1` recreated the exact effort-nine archives and
reduced measured verified-create medians. Other inputs may differ;
the density default remains effort nine.
[Lower-effort evidence](development/compact-index-research.md#lower-numeric-effort-without-changing-these-archives).

### Archive related snapshots with bounded CPU history

Supply distinct snapshot directories in chronological order (oldest
first). Each retains its original root name and complete namespace:

```powershell
& $FlitzZip compress --force-cpu --cpu-history --workers 1 --verify-after-write --output "history.flzip" -- "snapshots\v1" "snapshots\v2" "snapshots\v3"
& $FlitzZip inspect --summary --json -- history.flzip
& $FlitzZip extract --force-cpu --member "v3/path/to/file" --output restored -- history.flzip
```

`--cpu-history` includes packed CPU density and compact metadata as
its exact incumbent. It requires 2–256 explicit directories with
distinct archive root names, and excludes other CPU/GPU profiles
and `--deduplicate`. The writer uses an operation-private bounded
source spool, compares exact aliases byte-for-byte, and tests one
earlier same-relative-path original per eligible changed file.
Each prefix frame must save at least 3% against its actual ordinary
frame/raw incumbent, with a maximum of two earlier-original hops.

Literal originals are grouped in deterministic relative-path order;
a resulting compressed slab contains complete original files, and
an unprofitable shared raw slab is emitted as independent literals.
The default slab target is 4 MiB. Use `--block-size-kib 1024` for the
1 MiB target when cold selected-member recovery matters more than
density. History has these two fixed slab targets: block sizes at or
below 1024 KiB choose 1 MiB, larger values choose 4 MiB. The target is
not a strict per-original limit; each original and single oversized
slab is bounded to 8 MiB, the direct recipe to 8 MiB, and the total
original extent to 2 GiB. Ineligible sources, insufficient workspace/disk,
or negligible reference gains retain the exact ordinary profile. The complete
history candidate must save at least 1% and 1024 bytes over the
actual ordinary archive before version 18 is selected.

This explicit density profile can take substantially longer to create
because it compares alternatives. It stops ordinary work early only
when the already-written payload proves the complete history candidate
must win; otherwise it completes the exact ordinary incumbent. Its
larger slabs increase selected-file decoded work. Full CPU recovery visits each
unique literal/reference only once and selected extraction follows
only its own bounded chain. No older archive version, normal profile,
or GPU route changes. [Version-18 contract](native-flzip-format.md#history-recipe-layout-version-18)
and [source-history research](development/versioned-member-research.md).

For a faster explicit history tradeoff, use `--cpu-history-fast`:

```powershell
& $FlitzZip compress --force-cpu --cpu-history-fast --workers 1 --verify-after-write --output "history-fast.flzip" -- "snapshots\v1" "snapshots\v2" "snapshots\v3"
```

This separate profile uses prefix effort 9 and standard CPU slab effort 9
instead of density's higher-effort portfolio. Its exact incumbent is
ordinary standard CPU `--deduplicate --deduplicate-streaming --compact-index`,
with the requested numeric compression effort (default 5). It retains
the same source, slab, recipe and reference bounds, threshold and
version-18 reader. It also requires `--force-cpu` and excludes other
CPU/GPU modes and explicit deduplication switches. The density option
and ordinary profiles are unchanged.
The faster profile trades stored size for lower creation effort; it
does not promise the strongest compression on every workload.

### Store repeated files once

Use `--deduplicate` for repeated files in CPU FLZIP backups. Each original
path remains available for full or selective restore.

```powershell
& $FlitzZip compress --format flzip --force-cpu --deduplicate --verify-after-write --output "snapshots.flzip" -- "snapshots"
```

FlitzZip compares exact bytes against a bounded cache of recent files. The
writer considers files from 4 KiB through 8 MiB that fit in one input chunk
and retains up to 1,024 candidates and 24 MiB of source bytes. Once a candidate
leaves the cache, another occurrence may be encoded again. Files with
distinct bytes use the standard encoding path. Use this option for repeated
content when the extra comparison and cache memory are acceptable.

For larger repeated files, explicitly increase the admitted cache:

```powershell
& $FlitzZip compress --format flzip --force-cpu --deduplicate --deduplicate-cache-mib 192 --verify-after-write --output "large-snapshots.flzip" -- "snapshots"
```

The cache accepts an integral 24–384 MiB budget. One eligible file can
use at most one third of it and must still fit one input chunk: 192 MiB
allows files up to 64 MiB; 384 MiB allows up to 128 MiB with the default
chunk size. The memory planner reserves the retained budget plus one
maximum-size candidate before allowing compression work; insufficient
memory or an invalid setting is an error. The option requires both
`--deduplicate` and forced CPU native FLZIP. The default remains 24 MiB,
with an 8 MiB per-file limit. The same existing payload-sharing wire
format and exact-byte comparison are used at every budget.

To consider files beyond the in-memory snapshot limit (including files
larger than one input chunk), explicitly enable streaming deduplication:

```powershell
& $FlitzZip compress --format flzip --force-cpu --deduplicate --deduplicate-streaming --verify-after-write --output "streamed-snapshots.flzip" -- "snapshots"
```

This option retains up to 1,024 additional file hints, not their contents.
Size and three small samples shortlist a candidate. A full source CRC
rejects ordinary near matches; FlitzZip then compares all source bytes
with the earlier extent decoded from the private archive before reusing
that extent. Neither a sample nor a CRC match establishes equality alone.
The comparison retains only bounded native blocks, and the memory budget
accounts for the hint table. All paths remain separately restorable by
existing FLZIP readers. This works alongside an explicit cache budget.

Streaming comparison can incur additional source reads, archive reads,
and decoding, particularly for similar but distinct files. Use it for
large repeated snapshots when reducing archive size is worth that
tradeoff. It is off by default and does not implement delta compression.

### Restore one file from a native archive

Read the exact `members[].path` from `inspect --json`, then pass it to
`extract --member`. The match is case-sensitive. Quote paths containing spaces.

```powershell
& $FlitzZip extract --force-cpu --member "folder/reports/sales.csv" --output "restored" -- "archive.flzip"
```

FlitzZip checks the full archive index, then reads and verifies the selected
file's payload and CRC before publishing it at its archived relative path.
Missing files and directory selectors fail. Unselected payloads are outside the
readback scope. Use `verify` to check every payload. An explicit `--expect-sha256`
or `--sha256` still reads the whole source archive to compute its digest.
Overwrite and staged publication work as with a full restore. The extraction
summary reports `scope=member`, one restored file and its decoded bytes.
`input_bytes` reports the archive's size on disk.

## Create and restore a native GPU archive

```powershell
& $FlitzZip compress --format flzip --require-gpu --verify-after-write --output "archive.flzip" "path\to\folder"
& $FlitzZip verify --require-gpu --sha256 "archive.flzip"
& $FlitzZip extract --require-gpu --output "restored" "archive.flzip"
```

`--require-gpu` makes an unavailable HIP backend or a CPU-only native block
method fail explicitly. `--verify-after-write` adds an archive read-back pass;
`verify` checks an existing archive. `--sha256` additionally hashes the selected
path; a hash alone does not establish authenticity. Extraction detects the
format automatically and refuses accidental overwrite by default.

## Verify an archive before restoring it

Use `verify --expect-sha256` when you have an expected digest from a trusted
source. Supply its 64 hexadecimal digits in either case. FlitzZip hashes the
same archive it will verify and stops on a mismatch before decoding the
payload. A successful command prints `integrity_sha256_match=true` along with
the normal readback statistics. The option works with every format marked
`can_verify=true` by `formats --operations`. For 7z, FlitzZip decodes each
regular member and checks its length and any CRC supplied by the archive.
Standalone Gzip, Bzip2, Zstandard, XZ and lzip readers check stream completion
and the format checks supported by the decoder. Verification creates no
extracted files. Zstandard checks every frame's content checksum when present.

ZIP verification checks every member's local header and each regular file's
decoded CRC. A ZIP64 central directory can accompany small members with 32-bit
data descriptors. FlitzZip checks each descriptor against the recorded CRC and
sizes.

For a supported standalone WIM, verification checks every image's restore
metadata, the whole-archive integrity table when present, and the decoded
resource hashes. The result counts each admitted file at its restore path,
even when several images share its stored resource.

For LHA/LZH, verification checks the member paths and reads every regular file
through the embedded Lhasa decoder. The result accounts for all admitted
directory and file entries and counts the decoded file bytes. A decode, length,
CRC or archive termination failure prevents a successful readback result.

For SEA ARC/ARK and single-volume ARJ, verification reuses the restore reader's
header and payload checks. ARC supports unpacked methods 1 and 2. ARJ supports
stored method 0 and supported directory entries. Verification checks the file
CRCs without extracting files.

For a basic single-volume ISO 9660 image, verification checks the primary
directory tree and reads the entire image. Two file names can share one
physical extent. Both contribute to the decoded byte total. A trusted
`--expect-sha256` can check the image contents, which carry no per-file checksum.

For a single CAB, verification decodes every declared member through the
Windows Cabinet API. It checks the block checksums handled by that decoder
and creates no extracted files. Use `--expect-sha256` with an independently
recorded digest to check the complete cabinet file.

For LZMA-Alone (`.lzma`), verification checks the complete stream and any
decoded length stored in its header. Unknown-size streams require an end
marker. Known-size streams may include or omit it. The format stores no checksum.

For Unix Compress (`.Z`), verification decodes the selected LZW layout through the
end of the stream. A header-only stream represents one empty file. The format
stores neither a payload checksum nor an uncompressed length. A trusted
`--expect-sha256` can establish the identity of the complete source archive.

For plain TAR, verification checks headers and reads every member, record
padding and the physical tail. Ordinary TAR headers carry a metadata checksum.
Use an expected SHA-256 to compare file contents and the rest of the archive
against a trusted digest. TAR.GZ, TAR.BZ2, TAR.XZ, TAR.LZ and TAR.ZST also
read the wrapper to completion and check its available integrity fields.
A Zstandard frame can omit its content checksum.

When creating TAR, TAR.GZ, TAR.BZ2, TAR.ZST, CPIO, CPIO.GZ or AR, use
`--verify-after-write` to
read back the completed private output and compare entry and byte counts with
the write. Gzip, Bzip2 and Zstandard writers also compare the physical
stream length and decoded length before replacing the destination. The Unix
Compress writer uses its known standard layout to check both lengths, including
for an empty source.

For plain CPIO (`.cpio`) and Gzip-wrapped CPIO (`.cpio.gz` and `.cpgz`),
verification reads the entire input, validates metadata and paths, and checks
each available `070702` member sum. The `070701` format carries no file
checksum. CPIO.GZ also verifies all Gzip trailers. Both accept
`verify --name-encoding utf8|system`, with UTF-8 by default. Choose `system`
for unmarked names encoded in the machine's Windows ANSI code page.

AR and Debian package verification checks the outer member framing and reads
all stored bytes, including symbol and long-name tables. The counts cover
regular members. For a Debian package, `control.tar.*` and `data.tar.*` each
count as one file. Their contents can be verified separately after extraction.
AR has no per-file checksum. Supply `--expect-sha256` to check archive identity.
Both formats accept `--name-encoding utf8|system` for their outer member names.

Supported RPM packages use the same CPIO path and member checks. Verification
reads the stored or compressed payload directly from the package, and
`--name-encoding utf8|system` applies to its CPIO member names. The report
describes payload readback. Signature trust belongs to the package manager.

For supported XAR, verification checks the table of contents, including any
declared digest, and reads every stored or zlib-compressed file.
It checks file lengths, zlib stream integrity and any declared SHA-1, MD5,
SHA-256 or SHA-512 file digests. `--expect-sha256` can check the entire archive
against a trusted digest.

Use `verify --json` when a script needs one machine-readable result.

```powershell
& $FlitzZip verify --json --sha256 "archive.zip"
```

Schema version 1 reports `format`, `readback`, `entries`, `archive_bytes`,
`decoded_bytes`, and `gpu_used`. `readback` is `complete` once the format's
verification pass succeeds. Byte counts are integers. Use a JSON reader that
preserves 64-bit counts for large archives.

`source_sha256` contains the lowercase digest when requested, otherwise it is
`null`. `source_sha256_match` is `true` after a successful expected-digest
comparison and `null` when the digest was only calculated or was omitted.
`defender_scan` is `clean` after a successful requested scan and `null` when
omitted. A failed requested check writes a diagnostic to stderr and leaves
stdout empty. Run `verify` to get the text status report.

Use the same digest with `extract --expect-sha256` to check a source archive
before creating, staging or replacing output files. This option works for
every extractable format. A mismatch leaves stdout empty and the destination
untouched. Successful extraction prints `integrity_sha256_match=true` and
the lowercase source digest. Adding `--sha256` keeps the single source hash pass
and reports `output_integrity_sha256` after extraction. This digest covers the
entire destination tree, including files that were already there and empty
directories. Use fresh destinations when comparing the output digests of
repeated restores.

With `extract --validate-before-publish`, FlitzZip stages the selected output and
checks the final paths before starting the merge. A file-versus-directory
conflict, a reparse point or a target that refers to the source archive stops
the merge. Each final file is published atomically. Native FLZIP members
are written into the existing private operation tree without an additional
per-file staging reservation; their CRC and close checks remain required.
On Windows, the final merge flushes and moves each completed private file
directly into place. Later filesystem changes can still interrupt the merge.

When backing up a directory to an archive inside that directory, FlitzZip
omits the previous output and any hard links to it. Other files with the same
name in different directories are included. Explicitly selecting the output
file or a hard link to it as a source fails before the archive is replaced.

### Rehearse a ZIP recovery before replacing files

Save the expected archive SHA-256 separately from the ZIP. In this example,
`backup.sha256` contains only the 64 hexadecimal digits recorded for `backup.zip`.
Choose a destination and first verify the ZIP payload and inspect the planned
restore. The following PowerShell sequence stops if any step fails.

```powershell
$archive = 'backup.zip'
$destination = 'recovered'
$expected = (Get-Content -LiteralPath 'backup.sha256' -Raw).Trim()

$verification = & $FlitzZip verify --json --expect-sha256 $expected -- $archive
if ($LASTEXITCODE -ne 0) { throw 'Archive verification failed.' }
$verification | ConvertFrom-Json

$preview = & $FlitzZip inspect --json --summary --expect-sha256 $expected --output $destination -- $archive
$previewStatus = $LASTEXITCODE
if ($preview) { ($preview | ConvertFrom-Json).destination }
if ($previewStatus -ne 0) { throw 'The restore preview could not admit the destination.' }

& $FlitzZip extract --validate-before-publish --expect-sha256 $expected --output $destination -- $archive
if ($LASTEXITCODE -ne 0) { throw 'Restore failed.' }
```

If the preview shows blocked entries, inspect again without `--summary` to
see their paths and reasons. Choose an empty destination or review the exact
files before enabling `--overwrite` on both inspection and extraction. Compare
restored paths and file hashes with the original manifest if you have one.

## Work with compatibility formats

```powershell
& $FlitzZip compress --format zip --compression-level 5 --output "archive.zip" "path\to\folder"
& $FlitzZip compress --format tar.zst --compression-level 5 --output "archive.tar.zst" "path\to\folder"
& $FlitzZip compress --format zst --compression-level 5 --output "file.txt.zst" "file.txt"
& $FlitzZip extract --output "restored" "archive.7z"
```

ZIP and supported ZIPX archives also accept `--member`. Use the exact
file path from `inspect --json`. FlitzZip admits the central directory,
then verifies and restores only the selected file and its archived
modification time when available.

```powershell
& $FlitzZip extract --validate-before-publish --member "folder/reports/sales.csv" --output "restored" -- "archive.zip"
```

Choose `--format` when creating an archive. Folder/container formats such as
ZIP and TAR variants differ from single-file streams such as Gzip, Bzip2 and
Zstandard. Extraction normally needs no format flag; use an explicit format
when necessary, for example `--format macbinary`. The
[format support matrix](archive-format-support.md) documents every format,
alias and method limit, including extraction-only formats. Compatibility
adapters run on the CPU and do not use native FLZIP GPU tuning options.

If `.Z` verification or extraction reports ambiguous alignment, use `--z-alignment` with the
layout you can establish from the file's origin. Use `standard` for a standard
Unix Compress stream or `flitzzip-legacy` for a stream created by an affected
FlitzZip prerelease build. [Recovery commands](troubleshooting.md#unix-compress-reports-ambiguous-alignment)

## Commands and options

| Command | Purpose |
| --- | --- |
| `--help`, `--version` | Show syntax or build version. |
| `dependency-check`, `gpu-info` | Check prerequisites and HIP availability. |
| `formats`, `identify [--json] [--] <archive>` | Inspect supported capabilities or detect a file's format. |
| `compress`, `extract` | Create an archive or restore its contents. |
| `verify <archive>` | Read back an archive and check the integrity fields its format supplies. See `can_verify` in `formats --json` for current support. |
| `inspect [--output directory] <archive>` | List admitted members and declared sizes. Optionally check restore destination conflicts. |
| `gpu-diagnostic` | Run a bounded HIP diagnostic workload. |
| `memory-benchmark`, `benchmark-suite` | Measure native RAM-only workloads; see [benchmark guide](benchmarks/README.md). |

| Option | Scope and behavior |
| --- | --- |
| `--output <path>` | Required destination for compression or extraction. |
| `--format <name>` | Select creation format or override extraction auto-detection. |
| `--compression-level <1-9>` | Native FLZIP and CPU ZIP, Gzip, Bzip2, Zstandard, TAR.GZ, TAR.BZ2, TAR.ZST and CPIO.GZ writers. Uncompressed TAR, CPIO, AR and fixed-policy Unix Compress reject it. |
| `--require-gpu`, `--force-cpu` | Choose one native FLZIP backend. Use forced CPU for recovery, diagnostics or controlled comparisons. |
| `--cpu-portfolio` | Native FLZIP creation with `--force-cpu`; combined maximum/structured policy plus bounded LZMA2 trials.
| `--cpu-density` | Native FLZIP with `--force-cpu`; adds text-screened PPMd to the CPU portfolio; readback may be substantially slower. |
| `--cpu-packed` | Native FLZIP with `--force-cpu`; tries bounded common density groups with independent fallback; excludes deduplication. |
| `--cpu-history` | Native FLZIP with `--force-cpu`; 2–256 chronological snapshot roots, bounded earlier-member references and exact packed+compact fallback. |
| `--cpu-history-fast` | Native FLZIP with `--force-cpu`; faster standard history slabs, exact streaming-dedup+compact fallback and the same snapshot/recovery bounds. |
| `--compact-index` | Native FLZIP with `--force-cpu`; tries bounded index metadata compression with exact prior fallback. |
| `--cpu-structured` | Native FLZIP creation with `--force-cpu`; select strictly smaller exact structured block candidates, up to 8192 KiB. May combine with CPU maximum. |
| `--cpu-maximum` | Native FLZIP creation with `--force-cpu`; independently trials Zstandard 19 and 22 in addition to the requested base effort. |
| `--workers`, `--inflight`, `--block-size-kib` | Native operation controls; consult `--help` for each command's accepted options and ranges. |
| `--verify-after-write` | Read back the private archive before replacement. See `can_verify_after_write` in `formats --json`. |
| `--deduplicate` | Reuse exact file contents from a bounded cache during forced-CPU FLZIP creation. |
| `--deduplicate-cache-mib <24-384>` | Explicitly enlarge the CPU deduplication cache; requires `--deduplicate`. |
| `--deduplicate-streaming` | Consider large exact duplicates outside the snapshot cache; requires `--deduplicate`. |
| `--overwrite` | Allow replacement during extraction or preview that policy with `inspect --output`. ZIP, ZIPX, the TAR family, 7z, WIM, CPIO, CPIO.GZ, RPM, ISO, XAR, LHA and ARJ also apply available archived modification times to existing explicit directory entries. |
| `--member <archive-path>` | Restore one exact file from FLZIP, ZIP or supported ZIPX. Find its case-sensitive path with `inspect --json`. |
| `--validate-before-publish` | Stage extraction and check destination conflicts before publishing final files. |
| `--sha256`, `--defender-scan` | Optional integrity hashing or bounded Microsoft Defender checks; additional passes are explicit. |
| `--expect-sha256 <64-hex-digits>` | Require a matching source digest before inspection, payload verification, or restoration. |
| `--name-encoding utf8\|system` | Decode unmarked member names during inspection, verification and extraction for eligible formats. |
| `--z-alignment standard\|flitzzip-legacy` | Select the bit packing used to verify or extract an ambiguous `.Z` stream. |

ZIP and supported ZIPX restores use the highest available modification-time
precision. The [ZIP timestamp contract](compatibility-stream-contracts.md#zip-decoded-output-windows)
describes UTC metadata precedence, DOS local-time fallback and when existing
directory times are updated.

TAR and its supported compression wrappers restore modification times from
PAX or TAR headers. The TAR writer preserves file and directory dates in its
supported output formats. The [TAR timestamp contract](compatibility-stream-contracts.md#tar-modification-times)
describes precedence, precision and the policy for existing directories.

Recognized but unsupported formats or methods fail explicitly. Full command
syntax comes from `& $FlitzZip --help`; native format semantics and CPU/GPU
limits are documented in the [FLZIP specification](native-flzip-format.md).

## Neutron star mode

Neutron is a separate native FLZIP mode. It requires a compatible AMD HIP GPU
and explicit required-GPU policy:

```powershell
& $FlitzZip compress --format flzip --require-gpu --neutron-star --verify-after-write --output "small.flzip" "path\to\folder"
```

The mode searches additional GPU candidates and retains the smallest complete
representation found. Efforts 1–9 remain separate. Read the
[mode description](neutron-star-mode-research.md) and
[measured results](neutron-public-corpus-benchmark.md) for its current scope.

## GPU statistics

Machine-readable operation records include `gpu_used`, completed-work counters
and `gpu_timing_status`. Interpret timing status before using `gpu_kernel_ms`:

| Status | Meaning |
| --- | --- |
| `no_samples` | No timing samples were recorded; legacy numeric zero is not a measured duration. |
| `measured` | Requested timing observations are available, including genuine zero values. |
| `not_requested` | Profiling was unrequested; duration fields are NaN while execution counters remain usable. |
| `incomplete` | Observations with different profiling coverage were combined; no complete duration is available. |
| `unavailable` | At least one timing observation was invalid or failed; partial fields do not establish a complete profile. |

Do not replace absent or invalid timing with zero or infer device-time speedups
from it. GPU execution and timing availability are separate: inspect `gpu_used`
and actual work counters independently. These fields do not change archive bytes.

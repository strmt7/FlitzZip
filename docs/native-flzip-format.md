# Native FLZIP Format Contract

FlitzZip's `.flzip` format is a native archive format, not a renamed ZIP file.
The extension is the user-facing name for a format that has its own metadata,
footer, block table, GPU boundary, and validation rules.

## Naming And Compatibility

The native format is FLZIP and its canonical extension and CLI token are `.flzip`
and `flzip`. This naming change does not change serialized bytes: the established
`SUZP` index and `SUZF` footer signatures and versions 1–11 remain stable.
Previously written `.suzip` archives are detected structurally and remain readable,
including after changing their extension. No archive conversion is needed.
The reader applies the same metadata, CRC, resource and path validation to both.

## Purpose

FLZIP exists because standard ZIP-compatible formats cannot express FlitzZip's
AMD HIP block pipeline without hiding non-portable side data or reducing the GPU
path to a compatibility wrapper. The native format keeps those concerns
explicit:

- The ordinary index starts with `SUZP` magic and a format version. Version 17
  stores that exact decoded index inside the bounded `SUZC` compact envelope.
  Version 18 uses the separate direct history recipe `SUZH`.
- The footer ends the archive with `SUZF` magic, the same version, index offset,
  and index size.
- Each ordinary entry records a normalized archive path, directory flag, decoded size,
  payload window, CRC-32, and block descriptors.
- The complete index ends immediately before the footer and contains exactly
  its declared records, without trailing bytes. Entry payload windows remain
  entirely before the index. Versions 1–15 admit entry flags zero
  (regular file) and one (directory); versions 16–17 additionally admit
  flag two for a packed regular file.
  Readers reject inconsistent framing before creating extraction outputs.
  The ordinary index parser consumes the exact extent through one reusable
  64 KiB window. A compact index first reconstructs that ordinary extent.
  It checks entry and block counts against the remaining extent before
  reserving their record storage. Inspection can cancel before each refill.
- Archive path bytes are UTF-8. Extraction converts them explicitly to native
  Windows paths, independent of the host ANSI code page. This preserves the
  existing index encoding and does not require a format-version change.
- Version 1 block descriptors distinguish raw, deflate, fill, and pattern
  materialized blocks. CPU creation can select an exact 2–256 byte motif
  without codec trials when strictly below the applicable frame-size floor;
  this uses the same existing descriptor and bytes as the HIP pattern encoding. Creation telemetry continues to identify the
  actual execution backend. Version 2 adds GPU static-prefix blocks for low-entropy
  byte streams. Version 3 adds adaptive GPU-prefix blocks with bounded
  per-block codebooks for stronger required-HIP compression levels. Version 4
  adds GPU dictionary blocks and longer pattern motifs. Version 5 adds
  sparse-pattern blocks. CPU creation can emit the same kind when the
  complete sparse payload provably beats the Zstandard frame lower bound;
  the existing GPU decoder format is unchanged. Version 6 adds CPU-only
  Zstandard frames as block kind 8. Version 7 adds GPU long-sparse-pattern blocks as kind 9, with motifs
  longer than 16 KiB and at most 1 MiB. Version 8 adds GPU Huffman blocks as
  kind 10. Each Huffman block stores a complete 4096-entry, two-byte-per-entry
  decoder lookup (symbol then code width), followed by the existing 4 KiB
  segment-offset table and packed bitstreams. Codes are read least-significant
  bit first and are at most 12 bits wide. Fully sampled blocks may omit symbols
  absent from the input; every lookup slot must still be covered, and each
  present symbol's leaf must cover its entire prefix range. The reader rejects
  incomplete or conflicting tables and out-of-range offsets before HIP decode.
  Earlier versions remain readable; readers predating each new version reject
  its new block kind.
- Every Deflate block contains exactly one complete zlib stream. The decoder
  must consume its declared encoded length and produce its declared decoded
  length. Truncation, concatenated streams and trailing bytes are rejected
  before extracted files are published, including in legacy readable versions.
- Version 9 adds GPU compound blocks as kind 11, created only by Neutron star
  mode. A fixed eight-byte header contains the secondary kind, original kind,
  secondary fill value, a zero reserved byte, and a little-endian 32-bit
  intermediate size. The remaining bytes encode the original codec's payload.
  Decoding applies the secondary codec and then the original codec. Both stages
  are restricted to pattern, static/adaptive prefix, Huffman, dictionary and
  short/long sparse codecs; the secondary stage may also be fill. Raw, CPU
  codecs, unknown kinds and compound stages are rejected. Nesting is therefore
  impossible. Unused fill values must be zero. The complete compound payload
  must be strictly smaller than the intermediate payload, which must itself be
  strictly smaller than the decoded block. All three extents are bounded by
  the native block limit. Existing per-stage framing checks remain mandatory.
  The encoder runs both stages through HIP and preserves the previous winner
  on ties or losses. Required-HIP decoding and CRC verification also execute
  through HIP; the independent CPU reader retains archive compatibility.
  Version-nine decode and Neutron creation admission include an additional
  decoded-window allowance for retained intermediate/trial storage. No
  external dictionary, model or decoder installation is required.
- Version 10 adds GPU byte-plane blocks as kind 12, created only by Neutron
  star mode. A four-byte header contains a width (two, four or eight), the
  plain inner GPU kind, its fill value and a zero reserved byte. Inner kinds
  use the same closed plain set as compound stages, including fill; raw, CPU,
  compound, byte-plane and unknown inner kinds are rejected. Unused fill
  values must be zero. The inner decoder produces exactly the outer decoded
  extent. For N bytes and width W, R = floor(N/W): transformed byte p*R+r
  holds original byte r*W+p. Bytes from R*W through N retain their original
  order. This is an integer permutation, without numeric interpretation or
  quantization. The complete frame must be strictly smaller than the decoded
  block. Creation selects it only when its complete payload also beats the
  preceding Neutron winner. Both the transform and required-GPU inverse run
  through HIP; the independent CPU reader preserves portability. Trials run
  serially, count all framing bytes and retain losses/ties exactly. Neutron
  creation initially admitted five extra decoded-window extents for retained
  source/winner/framing and bounded transform/trial storage; the current
  independent-context portfolio uses the six-extents admission described below.
  Decode retains
  the existing one-window intermediate allowance. Versions one through nine
  retain their original layouts; earlier readers reject version ten.
- Version 11 adds GPU byte-plane context blocks as kind 13, created only by
  Neutron star mode. The four-byte header contains a width of two, four or
  eight followed by three zero reserved bytes. Exactly W six-byte records
  follow: kind, fill value and little-endian 32-bit encoded length. Their
  payloads are dense and consume the complete remaining frame. Each plane
  decodes floor(N/W) bytes, with the unchanged incomplete-record tail appended
  to the final plane. Inner kinds are raw, fill or the closed plain GPU set;
  CPU codecs, compositions, byte-plane frames and unknown kinds are rejected.
  Raw length must equal its decoded extent; fill has zero payload; other
  kinds must be strictly smaller than their plane. Non-fill values are zero.
  The complete frame must be smaller than its decoded block and preceding
  winner. The current writer trials two, four and eight independent contexts; the reader
  admits every documented width. Transform, context encoding, required-GPU
  decoding and inverse run through HIP. No numeric interpretation, external
  model, quantization or recursive stage is used. The portable reader retains
  independent original-byte reconstruction. Neutron creation admission uses
  six extra decoded-window extents for simultaneous retained winners,
  transform, context framing and plain trials. Decode retains one intermediate
  window. Versions one through ten remain readable and preserve their layouts;
  older readers reject version eleven. The writer selects the lowest version
  required by the final block table.
- Version 12 adds CPU-only exact structured blocks as kind 14, created only
  by the explicitly forced CPU structured profile. The existing descriptor
  carries its original and stored extents; the payload begins with subtype
  and width bytes. Numeric coordinates, exact decimal and lexical integer
  intermediates, palette words and marker digit streams use independently
  framed Zstandard bodies. The complete payload must beat the actual ordinary
  native winner. Earlier versions, standard creation and CPU maximum alone
  retain their wire behavior. [Exact structured block contract](native-structured-block.md)
- Version 13 adds CPU-only raw LZMA2 blocks as kind 15, created only by the
  explicit complete CPU portfolio. The existing descriptor bounds the
  original and stored extents; a one-byte dictionary property precedes
  exactly one raw LZMA2 stream with an end marker. The property is
  source-bounded and the complete payload must beat every preceding
  native ordinary/structured candidate. Earlier wire versions and
  previous creation modes remain unchanged.
  [Raw LZMA2 method contract](native-lzma2-block.md)
- Version 14 adds CPU-only PPMd7z blocks as kind 16, selected only by the
  explicit density-priority CPU profile and only when strictly smaller than
  its actual preceding winner. The one-byte order prefix precedes a complete
  raw range stream; model memory follows the decoded extent rather than
  another stored length. Earlier creation modes remain unchanged.
  [Exact PPMd method contract](native-ppmd-block.md)
- Version 15 adds a native-only channel-lag 16-bit subtype (12) to
  kind 14. Its width-two prefix and one-byte lag identify independently
  predicted channel-major byte planes in a complete Zstandard frame.
  The explicit CPU structured profiles select it only for a
  meaningful actual payload gain; earlier subtypes and kinds retain
  their original version floors. [Lag-16 layout](native-structured-block.md#channel-lag-integer-words-subtype-12-version-15)
- Version 16 adds bounded shared CPU packed entries, not a new block
  method. An explicitly selected packed-density group stores one
  existing CPU compressed block for the concatenated original file
  bytes. Each original file retains its path, exact decoded size and
  CRC; the group also stores its complete decoded CRC. A compact
  leader/follower index sequence describes original member slices.
  One operation-owned decoded group is reused across consecutive
  full restores/verification; selected recovery decodes and checks
  the entire group before checking its original member.
  [Packed entry layout](#packed-entry-layout-version-16)
- Version 17 optionally compresses only the native index. It retains
  every existing entry and block representation, including packed leaders
  and followers, and stores one bounded checksummed Zstd frame containing
  either the exact index bytes or a reversible metadata-lane representation.
  Explicit CPU creation keeps the prior entire wire and version when the
  index is too small, too large, unprofitable or outside the memory budget.
  [Compact index layout](#compact-index-layout-version-17)
- Version 18 adds a direct history recipe: literal slabs, exact original
  units, at most two earlier-original prefix references, and original
  member paths. It is CPU-only, and does not reinterpret the earlier
  ordinary index or add a block method. Explicit `--cpu-history` creation
  retains the actual packed-plus-compact incumbent exactly unless its
  complete candidate saves at least 1% and 1024 bytes. The separate
  `--cpu-history-fast` uses the same wire and threshold with an ordinary
  standard streaming-deduplication/compact-index incumbent.
  [History recipe layout](#history-recipe-layout-version-18)
- Entropy encoding compares a bounded nested portfolio of static, adaptive,
  and Huffman candidates by complete measured block payload. It packs only
  winning entropy tables and preserves baseline bytes on ties. Candidate
  search and shared histogram reuse do not change version-three codebooks,
  version-eight lookup layouts, segment offsets, or decoding rules.
- CPU compression evaluates a bounded nested search of independently framed
  Zstandard policies from one through the requested effort for non-fill blocks
  of at least 4 KiB, retaining a corresponding Deflate search for shorter
  blocks. It stores only the smallest complete result smaller than raw, retaining
  earlier frames on ties. Each CPU worker reuses its context and trial storage
  across the assigned block range; losing frames are never serialized. The reader requires one
  complete frame with an exact declared decoded size and rejects trailing
  frames or bytes. Required-HIP decode and verification reject CPU-only
  compression kinds, including structured blocks.
- Required-GPU operations fail when the archive requires CPU-only block
  handling.
- Extraction and verification validate metadata, payload windows, decoded sizes,
  CRC-32, duplicate paths, path safety, and resource limits before publishing
  output files.

Writer version selection and index admission share the block-kind minimum-version
contract. The writer accumulates the version floor while each final encoded
payload is owned, inspecting both compound stages and every byte-plane stage
before releasing those bytes. Extended pattern payloads still require version four. That capability
query is separate from full descriptor and codec validation; a known kind does
not establish valid lengths or payload bytes. Before decode setup or extraction
publication, the reader checks every composition's fixed header against its
declared extent and archive version. It reads at most 52 bytes per composition
into reusable storage. Version-twelve structured blocks read only their
two-byte subtype/width prefix, including the version-fifteen subtype
floor. Version-thirteen LZMA2 blocks read their
one-byte dictionary property, and version-fourteen PPMd blocks read their
one-byte order. Ordinary blocks need no payload read for this check.
Writer inspection, reader preflight and complete-frame parsing share the same
header admission. Codec bodies, recovered compound payloads and CRCs still
require their normal downstream validation. Any extension admitting a newer
inner kind must preserve admission of that kind before dispatch, including
after a compound intermediate has been recovered.

## Wire layout

Versions 1–16 use the following physical index records. Version 17
encodes the same complete decoded records inside its compact envelope.
Versions 16–17 permit the optional packed-entry extension. Version 18 has
a separate recipe specified below. Integers are unsigned and
little-endian. Field widths in parentheses, stored sizes and offsets are in
bytes. Read the footer to locate the index. The writer places member payloads
before the index.

| Record | Fields in physical order |
| --- | --- |
| Index header (12 bytes) | ASCII `SUZP` (4), version (4), entry count (4). |
| Entry path | UTF-8 byte length (2), then exactly that many path bytes. |
| Entry metadata (33 bytes) | Entry flag (1), decoded size (8), absolute payload offset (8), payload size (8), decoded CRC-32 (4), block count (4). |
| Block descriptor (18 bytes) | Method ID (1), fill byte (1), decoded size (4), encoded offset relative to the entry payload (8), encoded size (4). |
| Packed leader extension (8 bytes, versions 16–17) | Slice offset (4, always zero), complete group CRC-32 (4), then one ordinary block descriptor. |
| Packed follower extension (4 bytes, versions 16–17) | Original slice offset (4), no serialized descriptor; inherits the active leader's full descriptor and group CRC. |
| Footer (24 bytes) | ASCII `SUZF` (4), version (4), absolute index offset (8), index size (8). |

Ordinary entry descriptors immediately follow their metadata. Regular
files use flag 0 and directories use 1. Version-16 and version-17 packed entries
use flag 2 and the extension described below. The writer emits zero size, CRC and block
count for empty files and directories. The CRC-32 uses zlib's `crc32`
conventions over the complete decoded file in block order. Each Fill descriptor
repeats its fill byte and consumes zero encoded bytes. The other CPU methods
use contiguous encoded extents within the member payload.

Two file entries may describe the same complete payload extent with identical
decoded size, CRC and block descriptors. Each retains its own path and
descriptor records. The CPU writer can emit such entries after an exact
source-byte comparison. Existing index offsets identify the extent with the
same wire version required by its encoded blocks. CPU-only builds and
operations that explicitly select CPU can reuse a completed CRC check
within the same pinned source when the extent, decoded size, all block
descriptors and expected CRC match.
[Deduplicating writer](cli.md#store-repeated-files-once)

Explicit CPU verification computes decoded CRCs without retaining a full
output window when every block supports the direct checksum route.
Raw bytes are hashed in place. Fill and exact motifs contribute combined
CRCs without producing a decoded buffer. Deflate, Zstd, structured and
LZMA2 and PPMd payloads are decoded into one largest-block scratch allocation per
worker range and hashed immediately. Their independent CRCs combine in
decoded order. Exact complete Zstd, structured, LZMA2 and PPMd frames may reuse
an earlier CRC or decoded output in the same worker range, subject to the
bounded nearby-frame policy. Full extraction materializes the requested
bytes. These implementation choices do not change the stored CRC or wire
version.

Selective restore uses the file's existing absolute payload offset and block
descriptors. The reader admits archive-wide metadata and path relationships,
then checks fixed payload headers, decodes blocks and compares the CRC for the
selected file. This works with the existing wire versions. Full extraction,
verification and inspection retain their archive-wide header checks.
[Selective restore command](cli.md#restore-one-file-from-a-native-archive)

To check the CPU writer on a Windows developer build, run
`tools\compatibility_interop_smoke.ps1 -Configuration Release`. Its native
fixture uses the public CLI to create a version-six archive with Raw, Fill,
zlib-wrapped Deflate, Pattern, Sparse pattern and Zstandard blocks, UTF-8
paths, an empty file and an empty directory. A Python check reads the wire fields, decodes each block and
compares its bytes and the complete file CRCs with the known fixture. It uses
64-bit Python's zlib module and the upstream frame API in the x64 build's
`libzstd.dll`. The shipped CLI also inspects, verifies and restores the six
entries with an independently calculated archive SHA-256. A frozen 103-byte
version-one archive exercises the legacy reader with a UTF-8 filename and five
known binary bytes. Both restores compare every path, directory and file to
their respective manifests. The CPU package job runs both cases from its
extracted portable ZIP. [Distribution procedure](development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)

## Packed entry layout (version 16)

The explicit `--cpu-packed` route groups two to 256 nonempty
original files into at most 1 MiB of concatenated decoded bytes.
The writer also bounds the manifest range to 512 entries and
the group to the selected block/chunk limits, leaving groups
below 4 KiB, single or large members and unprofitable groups
on the previous independent path. Directory and empty entries
can occur between group members, and retain ordinary metadata.

A packed leader has flag 2, original member decoded length and
CRC, the absolute shared payload offset and complete stored
length, serialized block count 1, zero slice offset, full
group CRC and one descriptor. Its existing CPU compressed
method is Deflate, Zstandard, structured, LZMA2 or PPMd.
Descriptor decoded size is the whole group, encoded offset is
zero, and encoded size is the complete stored payload length.
Each packed follower repeats only its ordinary entry fields
and flag 2, has serialized block count zero and stores its
four-byte original slice offset. The active leader supplies
its full descriptor and CRC; the parser counts the expanded
descriptor against the existing in-memory block count bounds.
No reference can recursively contain another packed group.

The shared payload identity and successive slice offsets are
consistent across the ordered sequence, covering its exact
decoded extent. Index-only directories and empty files do not
break the sequence. The group's complete stored payload is
compared against actual independent density payloads and their
descriptor bytes, including the leader/follower extensions.
A group is selected only for at least 3% savings in these
differing complete stored bytes. The prior independent
representation wins on ties and ordinary fallback.

The reader retains at most one complete decoded group, verifies
the full group CRC and each original file CRC, and reuses the
decoded owner for subsequent member slices. The full group
extent and retained cache are included in decode memory
admission. A selected member therefore needs the complete
index and its group's payload, not unrelated groups. CPU
packed entries require a CPU decoder; no GPU block or
backend structure is changed. A packed group requires at least
version 16; a selected compact index additionally requires version 17.
Ordinary previous wire
versions and profile outputs remain unchanged.

## Compact index layout (version 17)

The explicit CPU `--compact-index` option operates only on the
finished native metadata, leaving every original stored payload byte
unchanged. The ordinary index and footer both declare version 17 when
selected. Older archives retain their exact physical index representation
and version; an earlier reader cannot read a selected compact index.

| Compact index envelope field | Bytes | Meaning |
| --- | ---: | --- |
| Magic | 4 | ASCII `SUZC` |
| Version | 4 | Unsigned little-endian 17 |
| Representation | 4 | 0: exact ordinary index; 1: metadata lanes |
| Decoded ordinary index size | 4 | Exact `SUZP` index extent, 4 KiB–8 MiB |
| Frame content size | 4 | Exact decoded representation extent, at most 8 MiB |
| Ordinary index CRC-32 | 4 | CRC of the complete decoded `SUZP` bytes |
| Frame | Remaining index extent | One dictionary-free Zstandard frame |

The footer's physical index size includes all 24 envelope bytes and the
complete frame. Representation zero has equal ordinary and frame decoded
extents. The compact writer uses fixed Zstd effort nine, one CPU worker,
an 8 MiB maximum window, declared frame content size and frame checksum.
It charges the full envelope and requires at least 10% and 1,024 bytes
of complete index savings. It selects lanes only for at least another
3% stored-index reduction versus the actual plain candidate. The older
streaming index is retained if the candidate does not fit its bounded
memory admission or profitability rules.

### Metadata lanes

Representation one starts with eight ASCII bytes `SUZL0001`, the exact
12-byte original decoded `SUZP` header, and twelve unsigned little-endian
32-bit lane lengths. The lanes follow in this fixed order:

| Lane | Exact original fields and representation |
| --- | --- |
| 0 | Path prefix length, suffix length, literal suffix bytes |
| 1 | Entry flag bytes |
| 2 | Original member decoded sizes |
| 3 | Signed absolute payload offset residuals |
| 4 | Signed stored size minus original member size |
| 5 | Exact member CRC-32 values (4 bytes each) |
| 6 | Original serialized block counts |
| 7 | Packed slice offsets, followed by exact 4-byte leader CRC when present |
| 8 | Block method bytes |
| 9 | Block fill bytes |
| 10 | Signed descriptor decoded-size residuals |
| 11 | Interleaved signed descriptor encoded-offset and stored-size residuals |

Unsigned variable integers use the shortest base-128 little-endian
representation: seven low bits per byte and a high continuation bit.
Signed residuals map a nonnegative difference `d` to `2*d` and a
negative difference to `2*abs(d)-1`, using the same variable integer.
A path prefix is the exact common byte prefix with the preceding path
(initially empty). The absolute payload offset predictor is the maximal
preceding payload end (initially zero). Stored size predicts original
member size. Descriptor decoded size predicts the remaining original
member extent; its encoded offset predicts the cumulative prior stored
descriptor sizes, and encoded length predicts that descriptor's decoded
size. Packed followers retain their zero serialized block count and
do not consume descriptor lanes. All reconstructed record bytes are
identical to the ordinary version-17 writer's records.

The reader bounds both decoded extents, decodes the complete single frame,
reconstructs and verifies the entire ordinary index CRC, and then reuses
the same bounded ordinary index parser. Selected recovery reads the
complete compact index and only the selected member/group payload extent.
No new block method or additional GPU computation is introduced.

## History recipe layout (version 18)

Version 18 is a self-contained CPU archive of original files, not a
dependency on another archive or on external dictionaries. The ordinary
24-byte `SUZF` footer uses version 18 and points to a separate index
envelope beginning with `SUZH`. Physical payloads precede the index:
all literal slab payloads in slab-table order, then all prefix frames
in unit-table order. Their extents exactly cover the bytes before the
index. The existing ordinary versions 1–17 are unchanged.

The 20-byte envelope is:

| Field | Bytes | Meaning |
| --- | ---: | --- |
| Magic | 4 | ASCII `SUZH` |
| Version | 4 | 18 |
| Representation | 4 | 0 raw recipe; 1 one complete checksummed Zstd frame |
| Decoded recipe bytes | 4 | At least 24; at most 8 MiB |
| CRC-32 | 4 | IEEE CRC of the complete decoded recipe |

The remaining index bytes contain exactly the chosen representation;
the compressed form is strictly smaller than the raw recipe. Its
content size must equal the declared decoded recipe length. The
24-byte decoded recipe header contains ASCII `SUHR`, version 18,
literal slab target bytes (1 MiB or 4 MiB), original member count,
unit count and slab count, each four bytes.

Each slab record is 22 bytes:

| Field | Bytes | Meaning |
| --- | ---: | --- |
| Physical offset | 8 | Absolute payload position |
| Stored extent | 4 | Existing block payload bytes |
| Decoded extent | 4 | Nonempty literal slab; at most 8 MiB |
| CRC-32 | 4 | Complete decoded slab |
| Method | 1 | Existing raw, fill, pattern, sparse or CPU codec ID |
| Fill value | 1 | Zero except for the fill method |

Each unit record is 28 bytes:

| Field | Bytes | Meaning |
| --- | ---: | --- |
| Decoded extent | 4 | Exact original unit bytes, at most 8 MiB |
| CRC-32 | 4 | Exact original unit |
| Kind | 1 | 0 literal; 1 Zstd prefix frame |
| Depth | 1 | 0 literal, 1 or 2 dependent |
| Reserved | 2 | Zero |
| Owner | 4 | Slab ordinal for literal; earlier unit ordinal for dependent |
| Offset | 8 | Slab-relative decoded slice or absolute prefix payload |
| Stored extent | 4 | Zero for literal; exact prefix frame bytes for dependent |

A nonempty literal occupies a complete, disjoint slice of its slab.
All literal slices together cover that slab exactly. A slab larger
than its 1/4 MiB target contains just one larger original. An empty
literal has zero length, CRC, depth, offset and stored extent, and
owner `0xffffffff`. A dependent unit references a nonempty earlier
unit of depth less than two; its own depth is exactly one greater.
The complete checksummed Zstd frame is smaller than the original
target and decodes against the complete verified earlier original.

Finally each member record contains a two-byte UTF-8 path length,
that many path bytes, and a four-byte unit ordinal; `0xffffffff`
denotes a directory. Multiple original members can refer to one
unit. All units have at least one original file member. The entire
recipe contains exactly the declared records.

Inspection reads the complete recipe and reports original member
paths and counts without decoding payloads. Full recovery decodes
one literal slab at a time, checks its CRC and each literal slice,
then visits dependent units using their already verified earlier
originals. Each unique unit is decoded once and aliases reuse those
bytes unchanged. A selected original reads only its owning slab
and up to two prefix frames, checks all preceding originals and
publishes the exact selected file through the normal private file
transaction. Required-GPU extraction/verification does not accept
version 18. Existing CPU and automatic policies use the CPU route.

## Block methods in inspection

`inspect --json` reports the declared index and footer version in
`wire_version`. Each `block_methods` item contains a numeric wire `id` and
the number of top-level block descriptors with that ID across all entries.
The list contains only methods present in the archive and is empty when the
archive has no blocks. A compound or byte-plane block contributes one count
for its outer method. Its inner stages belong to the payload.
For packed entries the parser expands each follower's descriptor,
so these counts describe original member references, not physically
distinct stored groups. When present, `packed_members` and
`packed_groups` report those separate counts. Ordinary archive
inspection retains its existing fields. When the compact index is present,
`decoded_index_bytes`, `stored_index_bytes` and `index_representation`
(`plain` or `lanes`) describe its physical metadata representation.
Version 18 instead counts physical slab methods and reports
`history_units`, `history_slabs`, `history_prefix_units`,
`history_depth_two_units` and `history_duplicate_members`.
A prefix unit is not a new block method; it is counted separately.

| ID | Method | ID | Method |
| --- | --- | --- | --- |
| 0 | Raw | 7 | Sparse pattern |
| 1 | Fill | 8 | CPU Zstandard |
| 2 | zlib-wrapped Deflate | 9 | Long sparse pattern |
| 3 | Pattern | 10 | Huffman |
| 4 | Static prefix | 11 | Compound |
| 5 | Adaptive prefix | 12 | Byte plane |
| 6 | Dictionary | 13 | Byte-plane contexts |
| 14 | CPU structured | 15 | CPU LZMA2 |
| 16 | CPU PPMd | | |

## Detection

Small-file GPU submission batching preserves these version-three records and
independent file boundaries. See [the batching contract](small-file-gpu-batching.md)
for its resource limits, byte-identity tests, and measurement scope.

Format detection treats `.flzip` as an extension hint and the footer/index
magic as the stronger native structural signature. Native payload bytes can
begin with another codec's magic, including a version-six Zstandard frame;
the native footer/index signature takes precedence over leading magic and
extension hints. A renamed native archive can be identified by:

1. Reading the final 24-byte footer.
2. Verifying `SUZF` and a supported format version.
3. Verifying that the declared index offset and size stay inside the file.
4. Reading the index start and verifying `SUZP` for versions 1–16 or
   `SUZC` for version 17 or `SUZH` for version 18.

The detector does not parse the full index during classification. Full metadata
validation remains in the archive reader so detection stays bounded and
side-effect free.

```mermaid
flowchart TD
    A["Candidate file"] --> B{"Native footer/index signature?"}
    B -- "Yes" --> C["Use native FLZIP"]
    B -- "No" --> D{"Compound extension?"}
    D -- "Yes" --> E["Use compound compatibility format"]
    D -- "No" --> F["Probe leading magic bytes"]
    F --> G{"Known compatibility magic?"}
    G -- "Yes" --> H["Return compatibility format"]
    G -- "No" --> I["Fall back to extension or unknown"]
```

## Security Rules

- Do not treat FLZIP as a ZIP alias.
- Do not add ZIP container aliases for application packages or documents.
- Do not infer GPU support from the extension alone; use archive metadata and
  operation options.
- Do not accept CPU-only fallback in required-GPU mode.
- Automatic selection may choose CPU before execution for absent HIP or
  CPU-only archive blocks. Once HIP is selected, its errors propagate without
  a CPU retry. Neutron creation always requires HIP. Choosing heap instead of
  pinned host storage does not change the selected codec backend.
- Required-GPU `.flzip` compression may emit raw, fill, GPU-pattern, GPU
  static-prefix, GPU adaptive-prefix, GPU Huffman, GPU dictionary, GPU sparse-pattern, and
  GPU long-sparse-pattern blocks, and Neutron-only GPU compound blocks. It must not emit CPU-only compressed blocks.
- GPU static-prefix, adaptive-prefix, and Huffman blocks are native FLZIP blocks. They are
  not ZIP, Deflate, Zstandard, or a compatibility-format wrapper.
- Keep native-format benchmark claims separate from compatibility-format claims.
- Any future format-version change must add tests for backward detection,
  footer/index validation, corrupt metadata, oversized indexes, and downgrade
  failure behavior.

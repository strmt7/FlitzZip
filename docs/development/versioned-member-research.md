# Bounded original-member history compression

The earlier coarse snapshot-reference research did not establish a
broad advantage over tuned long-window Zstd. Revisit the original
member geometry rather than flatten whole revisions into a single
stream. The objective is a smaller self-contained archive of related
snapshots with direct original-path recovery, not a replacement for
a version-control or incremental backup repository.

This research is independent of the installed native wire. The latest
actual native baselines include exact file reuse, packed density and
compact metadata. A new history representation must beat complete
source-matched archives, including all original paths, checksums,
literal bases and reference metadata, before product promotion.

## Primary evidence and prior art

The October 14, 2026 paper
[Cross-Backup First](https://doi.org/10.3390/electronics15204712)
and September 10, 2026
[Efficient Similarity Detection for Delta Compression](https://doi.org/10.3390/computers15090607)
motivate earlier historical base selection and bounded candidate search.
Their publisher pages explicitly denied the repository Crawl4AI reader;
public Crossref canonical metadata and abstracts were retrieved instead.
Only the abstracts inform this design; the reported paper ratios and
throughput are not transferred to FlitzZip.

The official [Git pack-objects manual](https://git-scm.com/docs/git-pack-objects)
describes searching a sorted object window and bounding delta depth;
the [Git pack format](https://git-scm.com/docs/gitformat-pack) defines
reference/offset delta objects. The official
[Restic storage reference](https://restic.readthedocs.io/en/stable/100_references.html)
describes content-defined chunking and deduplication in its backup
repository. Both projects are established prior art with different
object/repository semantics. This study neither copies their layouts
nor treats an archive comparison as a storage-repository benchmark.

The pinned [Zstd 1.6.0 API](https://github.com/meta/zstd/blob/v1.6.0/lib/zstd.h)
defines the exclusive context prefix-reference calls and original
buffer lifetime; the [CLI reference](https://github.com/meta/zstd/blob/v1.6.0/programs/zstd.1.md)
defines long-distance matching. These primary pages were read with
Crawl4AI. The independent candidate uses actual complete frames and
one earlier literal original member, not simulated similarity scores
or an external dictionary required by the recovered archive.

## Frozen original source histories

Use three complete authored same-suffix source trees under
`src/`, `tools/`, `tests/` and `cmake/`, at committed revisions
`9b3bff67cd99c6a0e75d77ba50bb9701689817fe`,
`4f288d47a2a0973a51729e8ab4ea4fb98d1a6228` and
`cca77c6527b7a93dd21535c52edefa8b11f2c2c3`.
Two independently acquired official Zstd source revisions are
1.5.7 (pinned source ZIP) and 1.6.0 (official source TAR).
The pinned LZ4 source archives supply versions 1.10.0, 1.11.0
and 1.11.1. The exact original member names retain their revision
prefix; no input normalization or reserialization is performed.
Each admitted original is at most 8 MiB. The independent sources
are not redistributed.

A fourth deterministic unique opaque control has three revisions,
twelve 32 KiB-class files each, fixed seed 1729 and no exact
duplicate contents. All four source fingerprints are frozen
before the measured comparisons.

| Cohort | Original members | Original bytes | Changed same-path members | Exact duplicate references |
| --- | ---: | ---: | ---: | ---: |
| Authored history | 2,474 | 34,138,211 | 135 | 1,491 |
| Zstd version history | 568 | 11,106,020 | 96 | 185 |
| LZ4 version history | 228 | 4,548,867 | 54 | 80 |
| Unique opaque | 36 | 1,179,846 | 24 | 0 |

## Exact independent prefix representation

First deduplicate exact whole original files using a digest and
all-byte comparison. For a changed original path, consider only
one earlier same-path literal unit, whose source and target extents
differ by at most a factor of two. An earlier delta unit cannot
serve as a base; every reference therefore has depth at most one.
Use one configured Zstd 1.6.0 encoder context, one CPU worker,
8 MiB window and frame checksum at efforts 5, 9, 19 and 22.
Compare the actual complete independent frame or raw incumbent
with the actual prefix frame, and retain the latter only for
at least 3% stored-payload savings. No path-specific tuning.

The complete development FZPR archive contains a 20-byte header,
24-byte unit records (absolute payload offset, stored and decoded
extents, representation, literal base index), 40-byte original
member records (unit identity, original CRC, path extent and
reserved fields), exact original path bytes and all actual
stored payloads. This deliberately charges complete explicit
metadata rather than comparing frame bytes alone.

A separate FZPC scratch wrapper optionally replaces the raw
recipe with a 24-byte envelope and one actual checksummed Zstd
effort-nine frame, retaining the complete original payload bytes.
The independent pinned 1.5.7 reader reconstructs the original
recipe CRC and exact full FZPR wire. Full reference recovery
decodes the actual literal frame and then the actual target
prefix frame into the original byte extent; exact duplicates
reuse their unit. Every member's original path and bytes match.
Selected logical stored extents charge the complete raw/compact
recipe and relevant literal base plus target frame, never assume
a previously decoded base. This is not physical storage timing.

All 32 complete FZPR images, with their optional exact compact
recipe forms, pass independent complete original recovery.

| Cohort | Best exact-dedup compact | Best prefix compact | Prefix wins | Reduction from exact dedup |
| --- | ---: | ---: | ---: | ---: |
| Authored history | 3,697,540 | 2,924,038 | 130 | 20.92% |
| Zstd version history | 2,094,320 | 1,293,582 | 92 | 38.23% |
| LZ4 version history | 881,538 | 546,068 | 52 | 38.06% |
| Unique opaque | 1,180,552 | 1,180,552 | 0 | 0.00% |

The corresponding compact logical p95 selected stored extents
are 44,088, 31,650, 25,317 and 33,485 bytes; changed-member p95
extents are 52,255, 43,168, 37,927 and 33,485 bytes. The reference
candidate does not change the unique opaque archive. These
are actual complete scratch images, not installed native
archives and not yet evidence of an advantage over the tuned
source-history peers.

## Actual latest-native and stronger solid peer comparison

Create and verify 56 actual complete source-history archives on the
same four original fingerprints. The native lanes include exact
deduplication at efforts five and nine with a 384 MiB cache and
streaming comparison, packed density at nine, and each corresponding
compact-index lane using the actual latest product. The independent
peers include ordinary TAR+Zstd at 1, 5, 19 and 22, long-window 27
at 5, 19 and 22, and solid 7z ultra. Every actual full and two
selected original member restore matches exact source bytes and
paths. No omitted archive metadata or inferred peer sizes.

| Cohort | Best actual native | Best prefix compact scratch | Strongest Zstd | Solid 7z |
| --- | ---: | ---: | ---: | ---: |
| Authored history | 4,250,075 | 2,924,038 | 1,839,956 | 1,798,922 |
| Zstd version history | 1,519,770 | 1,293,582 | 852,983 | 830,621 |
| LZ4 version history | 694,575 | 546,068 | 335,566 | 327,439 |
| Unique opaque | 1,182,993 | 1,180,552 | 1,180,952 | 1,180,390 |

The independent prefix approach substantially reduces the current
native history size on all three real histories, but remains
51.65–62.73% larger than the strongest actual Zstd peers. All three
also lose solid 7z. The opaque scratch differences are very small.
**Reject per-file literal/prefix framing as a product format.**
Its bounded reference depth and selected extents are useful, but
cannot justify the complete size disadvantage. The actual native
and peer timings are single diagnostic workflows, not repeated
physical or equal-throughput measurements.

The remaining question is whether the independent literal base
frames dominate the loss. The next independent complete hybrid
retains an actual native packed-plus-compact archive of unique
literal originals, a complete compact original-path recipe and
the actual independent prefix frames. Compare both exact-dedup
only and bounded-prefix versions; charge all inner native and
outer recipe metadata and recover the base from actual archive
bytes. No product change follows without broad evidence.

## Actual packed literal-base hybrid

The secondary FZHB scratch image retains the complete original
history recipe in one checksummed effort-nine frame, the complete
actual native packed-plus-compact archive of unique literal
originals and the actual target prefix frames in unit order.
The fixed 40-byte outer header identifies both stored segments
and the complete decoded recipe CRC. Literal unit names remain
their first original revision-relative paths. No base payload
is modeled or synthesized.

For every one of the sixteen complete images (four cohorts,
efforts nine and 22, exact-dedup-only or prefix), independently
verify the actual inner native archive, reconstruct it from the
outer bytes and restore its complete original literal tree.
Then decode every actual target frame from that recovered exact
literal member with the independent Zstd reader. Compare every
original member path, extent and CRC. The selected logical cost
charges the complete outer recipe, native base index/footer,
relevant literal member/group payload and target frame when
needed. There is no recursively decoded target base.

| Cohort | Best packed dedup-only | Best packed prefix | Literal base bytes | Delta bytes | Selected p95 stored |
| --- | ---: | ---: | ---: | ---: | ---: |
| Authored history | 2,212,597 | 1,763,749 | 1,607,479 | 122,692 | 220,939 |
| Zstd version history | 1,346,648 | 844,126 | 752,254 | 80,462 | 160,436 |
| LZ4 version history | 574,910 | 376,709 | 258,384 | 113,793 | 165,510 |
| Unique opaque | 1,183,715 | 1,183,715 | 1,182,993 | 0 | 36,648 |

The authored hybrid is 4.14% smaller than strongest Zstd and
1.96% smaller than solid 7z. The Zstd history hybrid beats
strongest Zstd by 1.04% but remains 1.63% larger than 7z.
LZ4 remains 12.26% larger than Zstd and 15.05% larger than 7z.
The opaque wrapper has no reference wins and adds overhead,
so a real native profile would need exact ordinary fallback.
This confirms the importance of the packed literal base but
not yet a broad competitive history format. Retain all losses.

## Path-major literal grouping and bounded two-hop references

The fixed FZHM alternate moves each literal's three-byte revision
tag from the first path component to a final filename suffix in
the inner native base. This deterministic mapping groups corresponding
relative paths across revisions without modifying any original
outer member path. All sixteen additional complete native-base
images independently restore exactly.

| Cohort | Path-major packed dedup-only | Path-major packed prefix |
| --- | ---: | ---: |
| Authored history | 1,898,300 | 1,749,797 |
| Zstd version history | 1,002,449 | 841,402 |
| LZ4 version history | 378,665 | 378,517 |
| Unique opaque | 1,183,467 | 1,183,467 |

Relative-path ordering substantially improves the exact-dedup-only
base, especially on LZ4, but does not resolve the LZ4 prefix size
loss. The one-hop rule leaves a more recent changed member unavailable
as a base. Test a fixed maximum of **two** earlier same-path reference
hops across all four cohorts at effort 22. The most recent earlier
unit can be a base only if its existing depth is less than two;
a depth-two unit never becomes a base. Exact dedup and the actual
3% frame admission remain unchanged. This is not an unbounded or
recursive search.

All four FZHD images independently reconstruct exact complete
original members. The base archive is materialized and recovered
from the actual outer file; targets decode in earlier-unit order,
and a cold selected extent charges the entire bounded chain.

| Cohort | Two-hop packed hybrid | Depth-two units | Delta bytes | Selected p95 stored |
| --- | ---: | ---: | ---: | ---: |
| Authored history | 1,720,488 | 18 | 93,343 | 228,862 |
| Zstd version history | 841,402 | 0 | 80,462 | 161,563 |
| LZ4 version history | 328,989 | 10 | 64,249 | 170,141 |
| Unique opaque | 1,183,467 | 0 | 0 | 36,400 |

All three real source histories now beat strongest Zstd by
1.36–6.49%. Authored history also beats solid 7z by 4.36%;
the Zstd and LZ4 history 7z losses are 1.30% and 0.47%.
Retain the unique opaque wrapper loss. Its lack of reference
wins means a native history option must retain its ordinary
fallback.

## Actual bounded literal slabs

The preceding inner base retains original literal path metadata
already present in the outer recipe. Remove this redundancy and
measure a simpler direct logical geometry. Sort literal units by
the deterministic relative-path/revision order, then concatenate
whole literal originals into bounded slab files. Two fixed target
extents, 1 MiB and 4 MiB, are evaluated on all four histories.
A larger individual original up to the 8 MiB eligibility bound
owns its own slab. The outer exact recipe contains every member
path, CRC, unit extent and reference; the 48-byte FZHS header
identifies the slab target and maximum depth.

The slab geometry is recreated solely from the recovered original
recipe. Each slab is compressed using the actual current native
CPU density writer, with the compact-index option and 8 MiB block
admission; no inner per-member paths or simulated payloads.
All eight complete FZHS images independently recover the exact
slab archive, actual slab originals, every literal slice and every
bounded target frame, preserving every original member and CRC.

| Cohort | 1 MiB slab image | 4 MiB slab image | Strongest Zstd | Solid 7z |
| --- | ---: | ---: | ---: | ---: |
| Authored history | 1,703,618 | 1,606,804 | 1,839,956 | 1,798,922 |
| Zstd version history | 835,697 | 794,567 | 852,983 | 830,621 |
| LZ4 version history | 327,025 | 319,650 | 335,566 | 327,439 |
| Unique opaque | 1,180,865 | 1,180,784 | 1,180,952 | 1,180,390 |

The 4 MiB images beat both strongest measured solid peers
on all three real histories: **4.74–12.67% smaller than Zstd,
2.38–10.68% smaller than solid 7z**. The 1 MiB images also
beat Zstd on every real history, and retain the narrow 0.61%
Zstd-history 7z loss. The opaque wrapper differences are very
small and its read amplification is unacceptable for no reference
gain. Do not promote that case.

| Cohort | 1 MiB p95 stored / decoded | 4 MiB p95 stored / decoded | 4 MiB maximum decoded |
| --- | ---: | ---: | ---: |
| Authored history | 211,992 / 1,055,875 | 562,305 / 4,181,085 | 4,618,962 |
| Zstd version history | 155,858 / 1,051,309 | 533,379 / 4,215,504 | 4,556,677 |
| LZ4 version history | 168,177 / 1,088,273 | 257,520 / 1,935,361 | 2,163,830 |
| Unique opaque | 1,016,972 / 1,015,953 | 1,180,784 / 1,179,846 | 1,179,846 |

The larger slab tradeoff is real: fewer stored bytes, larger
cold selected extents and decoded working set. Actual 4 MiB
native slab verified-create times are 25.708, 12.859 and
3.542 seconds for the three real histories, plus independent
prefix planning of 5.252, 3.776 and 1.672 seconds. These local
single scratch workflows do not prove faster creation than the
strongest Zstd lanes. The new value is complete density plus
bounded original-member recovery, not universal throughput.

## Pinned native prefix foundation

The reusable CPU prefix codec now binds the existing pinned
Zstandard 1.5.7 runtime's stable prefix-reference operations.
Exclusive encoder and decoder owners keep the original base
borrowed only through one complete synchronous frame, explicitly
clear it for ordinary frames, bound source/base/target extents to
8 MiB, and preserve complete frame content size and checksum.
The configured encoder uses one worker and an 8 MiB window.
This is a reusable component only; the public native history
wire and option are not exposed yet.

An actual Win64 probe built against the product component encodes
both ordinary and prefix frames at effort 22 for 298 eligible
changed original pairs across all four frozen histories. Every one
of the 596 actual frames independently decodes exactly with Zstd
1.6.0. Every complete ordinary and prefix frame is also byte-identical
to the corresponding independent 1.6.0 research encoder frame.

| Cohort | Actual changed pairs | Exact ordinary frames | Exact prefix frames |
| --- | ---: | ---: | ---: |
| Authored history | 130 | 130 | 130 |
| Zstd version history | 92 | 92 | 92 |
| LZ4 version history | 52 | 52 | 52 |
| Unique opaque | 24 | 24 | 24 |

The three focused native prefix tests include an independently
assembled 31-byte checksummed prefix frame, exact two-hop context
reuse and workspace admission. The prior native version fixtures
1–17, existing structured/packed/compact tests and staged selected
recovery pass. All nine actual packed-plus-compact folder hashes
remain exact, and the 70 standard and 120 practical prior-profile
outcomes retain exact archive bytes and overlapping timing ranges.
Optional research OFF and ON CLI builds are byte-identical.

[Actual pinned-prefix foundation receipt](../benchmarks/cpu-native-prefix-foundation-dec06.json).
The direct native history unit layout and source-spool operation
remain the next implementation stages.

## Native history promotion plan

The broad actual slab result justifies a separately explicit
history-density option, not a default change. The implementation
must be staged and independently verified; a scratch nested
archive is not the final native layout.

### 1. Explicit sources and bounded planning

- Require forced CPU native creation and explicitly supplied distinct
  snapshot-root directories. Preserve original root names and every
  original relative path; derive same-path reference candidates only
  across those roots, in deterministic source order. Do not infer
  arbitrary directory names or alter ordinary inputs.
- Reuse the manifest/path/verification contracts. Admit exact whole
  original units using digest and complete byte equality, record
  original CRC and extent, and retain only bounded earlier same-path
  candidates. Prefix eligibility is at most 8 MiB per original;
  compare actual independent and prefix frames with the 3% gain
  gate. A depth-two target cannot be a base.
- Keep memory bounded independently of complete input size. A private
  operation-owned raw/encoded spool or existing staged-source owner
  stores exact admitted bytes for the second phase, with bounded
  byte windows and exact source identity. Do not hold every source
  handle or entire history in RAM. Larger/ineligible original inputs
  retain the existing ordinary representation or the complete
  ordinary archive fallback.
- Do not choose the history layout for no actual duplicate/reference
  benefit, particularly the opaque control. Preserve the exact
  existing native archive and version on that fallback. Charge every
  actual complete differing stored extent before promoting a history
  candidate; retain explicit density creation cost.

### 2. Direct native unit layout

- Define a new history-only native wire version and a versioned
  compact recipe that maps original path/size/CRC records to unique
  units. Separate literal slabs, exact duplicate unit references and
  bounded prefix targets. Each actual native slab uses existing CPU
  block descriptors, full decoded extent and CRC; prefix targets
  store a complete checksummed frame and earlier base unit index.
  No new GPU block method or external dictionary.
- Specify deterministic path-major literal order and exact slab
  slices. Use bounded 1 MiB and 4 MiB slab choices (with a single
  larger eligible original owning its slab); expose the read/density
  tradeoff through the native block-size policy. Avoid duplicate
  original paths in a nested inner archive.
- Reuse the pinned Zstd runtime and explicit prefix-reference context
  lifetime. Use the existing native CPU encoders for slabs;
  independent reader fixtures must not depend on the product writer.
  Document the exact little-endian header, recipe/CRC, unit table,
  slab extents and version detection before writing product bytes.

### 3. Recovery, publication and memory

- Route history-specific metadata through one bounded operation
  owner while preserving the existing ordinary reader. Admit the
  complete recipe before original member publication, validate
  original unit identities, physical extents, literal slice coverage
  and earlier reference depth. No external base or unbounded chain.
- Decode one complete CRC-verified literal slab and at most two
  actual target frames for a selected member. Verify the exact
  original unit/member extent and CRC before publication. Reuse a
  bounded slab/base cache during full sequential recovery; account
  for retained decoded bytes and pinned runtime workspaces.
- Full and selected recovery, independent verification, inspection,
  cancellation, path/directory/empty-file behavior and staged
  publication share the current public workflow contracts. Preserve
  ordinary versions 1–17 and never route history bytes to GPU
  decoding. Report actual history unit/reference/slab counts.

### Native recipe and reader checkpoint

The direct version-18 reader uses one `SUZH` envelope and the
`SUHR` original-member recipe, with no nested archive or synthetic
slab filenames. The record layout is specified in
[the native format contract](../native-flzip-format.md#history-recipe-layout-version-18).
The complete metadata reader is distinct from the ordinary index parser;
the shared native footer is read once for both routes.

Full recovery walks the literal slabs in physical order, checks their
complete CRCs, and traverses earlier-original relationships from each
verified literal. It retains one slab and at most two dependent original
buffers, and materializes all aliases from the one verified unit. A
selected file follows only its own bounded chain. The selected memory
estimate uses its actual slab and prefix extents rather than unrelated
members. Both paths use the existing private publication transaction.
JSON inspection reports original unit, slab, prefix, depth-two and alias
counts separately from ordinary methods.

Independent raw and compressed version-18 fixtures now recover all
originals, aliases, directory/empty entries and the exact staged
two-hop selection. Seventeen focused history/footer/packed/compact/prefix
tests pass, as do independent versions 1, 6 and 9–18. All nine frozen
packed-plus-compact archives keep their earlier complete SHA-256,
independent recovery and full/two selected originals. Seventy alternating
standard create/readback/restore controls are byte-exact with all 21
matched wall-time ranges overlapping.
[Reader development receipt](../benchmarks/cpu-native-history-reader-dec06.json).

The public writer is still pending: source-spool lifetime, exact source
reuse, slab planning and complete incumbent comparison must be integrated
before exposing the explicit history profile. No existing default writes
version 18.

### 4. Acceptance gate

Repeat all four original histories, both slab targets, independently
constructed literal/one-hop/two-hop/exact-alias fixtures and mixed
ordinary fallback. Measure complete actual native archive and peer
sizes, full and selected original paths/bytes, exact fallback,
one/many-worker determinism, bounded memory and cancellation. Preserve
every previous native and research receipt and ordinary timing
control. Require actual pinned-runtime product gains rather than
transferring the distinct scratch producer's measurements. Hosted
CPU/component checks and the deferred physical Windows qualification
remain separate; no release or GPU qualification is part of promotion.

[Complete source/peer/hybrid development receipt](../benchmarks/cpu-versioned-member-dec06.json).

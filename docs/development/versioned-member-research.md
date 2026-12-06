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

At the reader checkpoint the public writer was still pending. No existing
default writes version 18.

### Native writer checkpoint: actual complete archives

The explicit `--cpu-history` writer now accepts 2–256 distinct snapshot
directories in caller-supplied chronological order. It preserves original
root names, spools source-locked exact originals privately, compares SHA-256
shortlists by complete bytes, and tests the actual same-relative-path prefix
frame against its ordinary frame/raw incumbent. The depth-two and 3% frame
gain limits are unchanged. Literal slabs use the existing CPU density
portfolio; a shared raw slab is split into independent raw originals.
The total source extent is bounded to 2 GiB, each original to 8 MiB;
recipe, disk and workspace admission retain ordinary fallback. A complete
candidate must save at least 1% and 1024 bytes against the actual ordinary
packed-plus-compact archive. No earlier ordinary profile is changed.

The following are actual native product archives, not the earlier nested
scratch images. The 56 source-matched workflows recreate the exact original
histories with separate root arguments, and TAR/7z peers have the same
root namespace (no extra `source/` wrapper). Every workflow restores the
complete tree and two selected original files exactly. All six selected
version-18 archives independently decode every literal slab and prefix
frame against the original source bytes.

| History | Native 4 MiB | Native 1 MiB | Strongest measured Zstd | Solid 7z |
| --- | ---: | ---: | ---: | ---: |
| Authored | 1,598,320 | 1,694,623 | 1,839,852 | 1,798,834 |
| Zstd source | 792,097 | 832,974 | 852,965 | 830,587 |
| LZ4 source | 318,607 | 325,923 | 335,471 | 327,404 |
| Unique opaque | 1,182,657 | 1,182,657 | 1,181,398 | 1,180,370 |

Four additional self-contained Zstd patch-reference peer archives use
separate ordinary TAR snapshots, each actual strongest ordinary frame
or `--patch-from` against the earlier original, and a complete bounded
frame/CRC recipe. All four independently restore every original and two
selected files. Their complete sizes are 1,839,794 / 853,303 / 335,957 /
1,181,900 bytes, respectively; the three real 4 MiB native wins remain.
This is an explicit application-level patch peer, not a claim that a
bare Zstd frame is a multi-file archive.

The 4 MiB native layout is 5.03–13.13% smaller than the strongest
measured Zstd and 2.69–11.15% smaller than solid 7z on all three real
source histories. The 1 MiB layout is 2.34–7.89% smaller than Zstd;
retain its 0.29% Zstd-source solid-7z loss. Both opaque candidates retain
the exact prior packed/compact complete bytes and version; their small
peer losses remain explicit. The three real 4 MiB candidates contain
130/92/52 prefix units and 1491/185/80 exact aliases, respectively.

| History | 1 MiB selected p95 stored / decoded | 4 MiB selected p95 stored / decoded |
| --- | ---: | ---: |
| Authored | 202,997 / 1,055,875 | 553,821 / 4,181,085 |
| Zstd source | 153,135 / 1,051,309 | 530,909 / 4,215,504 |
| LZ4 source | 167,075 / 1,088,273 | 256,477 / 1,935,361 |

These are exact logical cold extents, including complete index/footer
and the bounded reference chain, not measured device reads. At 4 MiB,
verified creation on the current cloud CPU took 143.585/50.173/19.531 s
against the strongest Zstd's 9.295/4.698/1.433 s. Complete native restore
took 6.806/1.870/0.670 s against 0.310/0.113/0.041 s for TAR+Zstd.
This is a density/selected-recovery option, not a general speed win.

Six focused history tests now cover independent metadata, public recovery,
actual nonlexical chronological writing, one/two-worker identity, opaque
and tiny candidate fallback, and cancellation before final publication.
The nine previous packed-plus-compact folder archives retain their exact
complete hashes and independent/full/two-selected recovery. All 70
standard and 120 practical alternating profile controls retain their
archive bytes; all 21 standard and 24 practical measured ranges overlap.
The optional research build on/off produces the exact same CLI binary.
[Native writer development receipt](../benchmarks/cpu-native-history-writer-dec06.json).

The latest official Zstd 1.6.0 `--max` configuration sets the maximum
window, hash/chain/search sizes and long-distance table. The pinned
upstream static estimator reports 17,185,472,678 bytes for that
unadjusted single-context configuration (16.005 GiB), above the
available physical RAM at this checkpoint. This is a conservative
configured estimate, not actual RSS for every source size. Defer the
unbounded max tier to the reference machine; the reported strongest
measured peers cover Zstd 1/5/19/22 and `--long=27` 5/19/22.
[Official CLI implementation](https://github.com/meta/zstd/blob/v1.6.0/programs/zstdcli.c)
and [official CLI options](https://github.com/meta/zstd/blob/v1.6.0/programs/zstd.1.md).

### Exact incumbent cutoff checkpoint

The complete history candidate already exists before ordinary comparison.
When the ordinary payload alone reaches `H + max(1024, ceil(H/99))`,
where `H` is the complete history candidate extent, the existing
1%/1024-byte rule must select history regardless of any subsequent
ordinary payload/index bytes. The writer now stops only at a completed
entry/group boundary, closes the partial private incumbent and publishes
the complete candidate through normal readback. Otherwise it completes
the previous ordinary archive and applies the exact same threshold.
Logical progress completes from the already captured source snapshot
without counting originals twice. A stateful selected-recovery observer
is also borrowed across preparation and decode rather than copied.
Neither change alters the recipe or payload.

All 37 actual create/readback runs reproduce the earlier complete archive
SHA-256 across both targets, and all eight new profiles recover their full
and two selected originals exactly. The six version-18 archives again
pass independent literal/target recovery. The threshold identity was
checked at adjacent incumbent boundaries for 1,000,003 candidate extents.

| History, slab target | Previous verified create | Cutoff verified create | Less wall time |
| --- | ---: | ---: | ---: |
| Authored, 4 MiB (one matched pair) | 145.828 s | 72.532 s | 50.26% |
| Zstd source, 4 MiB (three matched pairs) | 50.136 s | 35.623 s | 28.95% |
| LZ4 source, 4 MiB (three matched pairs) | 19.652 s | 14.616 s | 25.63% |
| Authored, 1 MiB (earlier receipt) | 132.006 s | 66.110 s | 49.92% |
| Zstd source, 1 MiB (earlier receipt) | 46.637 s | 33.275 s | 28.65% |
| LZ4 source, 1 MiB (earlier receipt) | 19.388 s | 14.352 s | 25.97% |

For the three-pair measurements, old/new ranges are disjoint in
favor of the cutoff. Both opaque five-pair ranges overlap (4 MiB
medians 0.695/0.721 s, 1 MiB 0.701/0.702 s); no speed claim for
the exact opaque fallback. These are cloud development measurements,
not physical reference-machine qualification. The density profile
still costs more time than the strongest Zstd peer.

All nine prior packed-plus-compact folders and 70 standard/120 practical
controls retain their complete archive bytes and applicable independent
recovery. Twenty of 21 ordinary timing ranges overlap; the remaining
project-control verification range is lower for the new reader.
All 24 practical timing ranges overlap. The optional research build
on/off reproduces the exact CLI binary.
[Cutoff development receipt](../benchmarks/cpu-native-history-cutoff-dec06.json).

Next research a separate practical history policy with bounded lower
prefix effort, faster literal slabs and its own exact ordinary incumbent.
The same direct recipe should support a different existing CPU block
portfolio without new wire methods or a density regression.

### Practical candidate policy research

The non-installed `flitzzip_history_candidate_research` executable now
uses the same product source locks, source spool, actual prefix frames,
literal slabs, direct recipe writer and complete native readback. It
does not perform the ordinary incumbent comparison. Its explicit policy
input leaves the product's density default at prefix effort 22 and slab
density effort 9. The optional build is outside the install graph.

For an explicitly configured `FLITZZIP_BUILD_CPU_RESEARCH=ON` Windows
build, measure a candidate separately from its later product comparison:

```powershell
& .\build\Release\flitzzip_history_candidate_research.exe 9 standard 9 8192 candidate.flzip snapshots\v1 snapshots\v2
```

The arguments are prefix effort, existing slab codec policy, slab effort,
block target in KiB, unused output path and chronological snapshot roots.
The probe writes and verifies a complete version-18 candidate only when
its bounded reference planner admits one; otherwise it reports no candidate.

Six policies compare prefix/ordinary slab efforts 5/1, 9/5, 9/9,
9/structured-5, 19/portfolio-5 and 22/density-9 across the same four
histories and both slab targets. All 36 formed complete candidates
independently recover every original and through the public full/two
selected reader. All 12 opaque no-reference trials form no candidate.
The six default density candidates reproduce the exact existing
product archive SHA-256.

| History, 4 MiB | Prefix 9 / standard 9 bytes | Candidate verified create | Density bytes / candidate time | Zstd long 5 bytes |
| --- | ---: | ---: | ---: | ---: |
| Authored | 2,201,439 | 5.704 s | 1,598,320 / 36.166 s | 2,458,255 |
| Zstd source | 992,903 | 1.597 s | 792,097 / 14.580 s | 1,103,530 |
| LZ4 source | 382,543 | 0.755 s | 318,607 / 4.744 s | 422,070 |

The fixed prefix-9/standard-9 policy reduces candidate-only verified
creation by 84.09–89.04% versus density and is 9.37–10.45% smaller than
the measured long-window Zstd level 5. Its complete images remain
14.03–19.65% larger than the strongest measured Zstd size configuration;
do not claim a universal ratio improvement. At 1 MiB, the same policy
stores 2,294,663 / 1,054,030 / 406,050 bytes, retaining smaller cold
selected extents. The heavier portfolio trials approach but do not
broadly beat the strongest Zstd size peer, and cost substantially more
time. Retain all six policy receipts.

All eight actual product density workflows after the internal policy
refactor, nine prior packed-plus-compact folders and 70/120 ordinary
profile controls retain their complete archive hashes; all 21 ordinary
and 24 practical timing ranges overlap. The optional probe stays
outside the install graph; CLI bytes are identical with research on/off.
[Complete policy research receipt](../benchmarks/cpu-native-history-policy-dec06.json).

### Practical product checkpoint

The separate `--cpu-history-fast` profile now uses the selected fixed
prefix-9/standard-9 candidate, and its own exact ordinary standard CPU
streaming-deduplication plus compact-index incumbent. It uses the same
monotone complete-size threshold, private publication, version-18
reader and source/recovery bounds. The earlier density/default profile
policies remain unchanged.

The 32 actual level-5 ordinary/practical runs and 16 additional level-1
runs use the same four direct-root source histories and both slab
targets. The six real practical archives exactly match the independent
candidate hashes; every first complete profile restores all originals
and two selected files exactly. The opaque cases retain the exact
matching ordinary archive. Creation includes source locks/spool,
ordinary comparison/cutoff and full readback, not just candidate codec
time.

| History, 4 MiB | Practical bytes | Ordinary incumbent bytes | Practical verified-create median | Earlier density cutoff median | Strongest-size Zstd verified create |
| --- | ---: | ---: | ---: | ---: | ---: |
| Authored | 2,201,439 | 4,387,563 | 7.095 s | 72.532 s | 9.295 s |
| Zstd source | 992,903 | 2,378,078 | 2.125 s | 35.623 s | 4.698 s |
| LZ4 source | 382,543 | 989,286 | 0.893 s | 14.616 s | 1.433 s |

The three practical 4 MiB archives are 49.83–61.33% smaller than
their own exact ordinary incumbents. Complete verified creation is
90.22–94.04% lower than the earlier density-cutoff measurements and
23.67–54.77% lower than the strongest-size Zstd measurements. The
practical archives are still 14.03–19.65% larger than those strongest
size peers; versus measured long-window Zstd level 5, they are
9.37–10.45% smaller but take longer to create. Preserve both the
density and practical tradeoffs, not a universal speed/ratio claim.

At 1 MiB, complete practical verified creation took 7.077 / 2.296 /
0.959 s, with the smaller selected-recovery extents documented in
the candidate study. Both numeric efforts recreated all eight
complete practical archive hashes; the level-1 creation samples have
mixed timing, so the default remains level 5 for the ordinary fallback.
The opaque history-fast fallback is exactly 1,182,657 bytes, with a
small additional planning-time cost (4 MiB medians 0.211 s ordinary,
0.231 s practical). No ordinary default pays that cost.

The eight actual density archives, nine prior packed-plus-compact
folders, and all 70/120 ordinary profile control outcomes retain their
exact earlier archive hashes. All 21 ordinary and 24 practical timing
ranges overlap. The 24 focused tests and independent prior/version-18
wire readbacks pass, and optional research on/off produces identical
CLI bytes.
[Complete practical product receipt](../benchmarks/cpu-native-history-practical-dec06.json).

Full native restore remains dominated by many-small-file publication.
The [staged restore checkpoint](native-restore-publication.md) now
retains 98 exact baseline and 196 exact matched restore outcomes
using the existing operation-owned private root. The next independent
step removes redundant final merge work while retaining ordinary
direct extraction and compatibility behavior. Follow the
[bounded layout and earlier-base research](../benchmark-research.md#bounded-layout-and-historical-base-selection)
after the restore checkpoint; compare complete version-18 images
before modifying any compression policy.

### Stronger versioned-archive peer

The exact official Zpaqfranz 66.1 Win64 release asset (December 2,
2026) was acquired in the comparator workspace and checked against
its published SHA-256. Its default `-m8l` uses Zstd 1.6.0 with
fragment deduplication. The 20 actual direct-root archives use
`-m8l`, `-m86l`, `-m1`, `-m3`, and `-m5`, one worker, all
four frozen histories, and no external base. Each passes the peer's
complete test readback and exact full/two-selected original SHA-256
tree comparison. The peer retains journal and file-time/attribute
metadata; native history's comparison contract is exact original
paths and bytes, not identical metadata features.

| History | Native practical bytes | Zpaqfranz default bytes | Native density bytes | Zpaqfranz method 5 bytes | Strongest measured Zstd bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Authored | 2,201,439 | 2,717,877 | 1,598,320 | 1,491,291 | 1,839,852 |
| Zstd source | 992,903 | 1,205,447 | 792,097 | 677,436 | 852,965 |
| LZ4 source | 382,543 | 464,290 | 318,607 | 270,043 | 335,471 |
| Opaque | 1,182,657 | 1,185,351 | 1,182,657 | 1,185,736 | 1,181,398 |

The three real practical archives are 17.61–19.00% smaller
than the Zstd-backed default peer. Its verified creation samples
are faster (1.382 / 0.630 / 0.480 s) than the earlier native practical
medians (7.095 / 2.125 / 0.893 s). Native density remains 7.18–17.98%
larger than the peer's method 5, despite beating the strongest tested
standalone Zstd and 7z on these histories. Retain these ratio losses.
The opaque fallback remains exact and is narrowly smaller than
the peer's best size, but still larger than the strongest tested
standalone Zstd and 7z.

The high-density peer's full-restore observations were 36.637 /
24.590 / 9.358 s, versus earlier native density 6.806 / 1.870 /
0.670 s. Its two selected files took 11.408 / 31.101 s,
18.581 / 15.476 s, and 7.486 / 2.625 s respectively; the earlier
native density files took 0.570 / 0.814 s, 0.535 / 0.196 s,
and 0.235 / 0.296 s. These are meaningful recovery opportunities
but different development runs, not contemporaneous matched timing
or physical Windows qualification. Keep both complete archive
and selective-recovery measurements.

Before adding another codec or wire method, independently vary
the existing prefix and density slab efforts in the non-installed
probe. Compare the two prior baselines and six hybrid policies
(5/Density1, 9/Density1, 9/Density5, 9/Density9,
19/Density1, and 9/Portfolio1) on all four histories and both slab
targets. Require complete candidate bytes, independent full and
selected readback, actual verified-create cost, and unchanged
existing profile hashes. Only a material new size/time tradeoff
can justify another explicit product policy. Then measure
alternative literal placement and earlier-original base lookup
without changing the version-18 recipe.

[Complete Zpaqfranz peer receipt](../benchmarks/cpu-native-history-zpaqfranz-peer-dec06.json).

### Existing hybrid effort grid

The 64 actual candidate-only workflows independently vary prefix
and slab effort without changing the product or wire. All 48 formed
archives recover complete and two selected originals independently
and through the current reader; all 16 opaque trials form no candidate.
The six practical and six density baseline hashes match exactly.

| History / slab | Prefix 9 / standard 9 bytes / time | Prefix 9 / density 1 bytes / time | Prefix 19 / density 1 bytes / time | Prefix 22 / density 9 bytes / time |
| --- | ---: | ---: | ---: | ---: |
| Authored / 4 MiB | 2,201,439 / 6.097 s | 1,605,104 / 33.006 s | 1,598,369 / 31.833 s | 1,598,320 / 32.727 s |
| Zstd / 4 MiB | 992,903 / 2.039 s | 800,927 / 13.129 s | 792,204 / 14.064 s | 792,097 / 14.963 s |
| LZ4 / 4 MiB | 382,543 / 0.795 s | 324,842 / 4.353 s | 318,679 / 4.380 s | 318,607 / 5.021 s |
| Authored / 1 MiB | 2,294,663 / 6.726 s | 1,701,424 / 24.626 s | 1,694,677 / 25.101 s | 1,694,623 / 26.310 s |
| Zstd / 1 MiB | 1,054,030 / 1.734 s | 841,809 / 10.931 s | 833,078 / 12.612 s | 832,974 / 12.218 s |
| LZ4 / 1 MiB | 406,050 / 0.717 s | 332,165 / 3.857 s | 325,992 / 4.159 s | 325,923 / 4.619 s |

At fixed prefix effort 9, density slab efforts 1, 5 and 9
produce identical complete archive SHA-256 values on all six formed
lanes, with mixed timing. Prefix effort 19 nearly reproduces the
density sizes but is not a broad practical speed improvement.
The prefix-9/portfolio-1 candidate is also expensive: 26.476 /
11.268 / 3.886 s at 4 MiB, with larger archives than the strongest
measured standalone Zstd. Do not promote any numeric hybrid alone.

The next high-value independent test is to avoid unnecessary
full slab portfolio work for a text-like literal: use the existing
standard CPU candidate as the actual byte ceiling and compare
explicit one/two/four PPMd order trials. The existing exhaustive
6/8/10/12 density selection and product policies remain unchanged.
Also test descending exhaustive order with the same lowest-order
internal tie preference and strict external incumbent gain, requiring
byte-identical output before any general refactor. The history recipe
already supports PPMd blocks, so no wire expansion or GPU change
is needed. Compare complete native candidate and actual product
fallback, not isolated codec sizes.

[Complete hybrid policy receipt](../benchmarks/cpu-native-history-hybrid-policy-dec06.json).

### Explicit existing PPMd slab trials

The new non-installed candidate policy separates actual ordinary slab
encoding from the optional PPMd search. The standard baseline omits the
expensive structured/LZMA2 portfolio, then tries the existing PPMd
encoder against the actual stored-byte ceiling. The current density
baseline keeps its entire earlier portfolio. A strictly smaller complete
frame is required to replace the external incumbent. Within PPMd trials,
an equal-size later result may win only if it has the lower order, which
preserves the original ascending exhaustive choice in descending
execution. The independent order-prefix wire and existing reader do
not change. Explicit additional workspace is charged conservatively.

All 64 actual candidate workflows complete: 48 formed archives recover
every original and two independently checked selected originals, and
16 opaque trials form no candidate. The six practical baseline and
both sets of six density baseline/exhaustive-descending archive hashes
match their previous complete images. Standard ascending and descending
are exact on all six formed lanes. Actual PPMd payloads record the
selected order byte, not just the method identifier.

| History / slab | Standard 9, no PPMd | Exhaustive PPMd | Order 12 only | Orders 10 + 12 | Prefix 19, order 12 | Density baseline |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Authored / 4 MiB | 2,201,439 / 6.009 s | 1,605,104 / 11.264 s | 1,605,104 / 8.212 s | 1,605,104 / 9.903 s | 1,598,369 / 10.717 s | 1,598,320 / 36.138 s |
| Zstd / 4 MiB | 992,903 / 1.846 s | 800,927 / 3.697 s | 802,387 / 2.636 s | 800,927 / 3.259 s | 793,665 / 4.954 s | 792,097 / 16.122 s |
| LZ4 / 4 MiB | 382,543 / 0.743 s | 324,842 / 1.255 s | 328,020 / 0.956 s | 324,842 / 1.049 s | 321,856 / 1.902 s | 318,607 / 4.819 s |
| Authored / 1 MiB | 2,294,663 / 5.934 s | 1,701,424 / 9.844 s | 1,708,993 / 7.843 s | 1,701,424 / 9.052 s | 1,702,246 / 9.842 s | 1,694,623 / 28.308 s |
| Zstd / 1 MiB | 1,054,030 / 1.865 s | 841,809 / 3.476 s | 841,809 / 2.563 s | 841,809 / 2.846 s | 833,078 / 4.132 s | 832,974 / 12.537 s |
| LZ4 / 1 MiB | 406,050 / 0.777 s | 332,165 / 1.284 s | 332,391 / 1.052 s | 332,165 / 1.106 s | 326,226 / 1.754 s | 325,923 / 4.279 s |

These are complete candidate archive bytes and verified candidate
creation wall times, excluding the ordinary incumbent comparison.
At 4 MiB, the single-order prefix-9 candidates are 2.22–12.76%
smaller than the strongest tested complete Zstd archives, and 77–84%
lower candidate creation time than density in this study. They are
0.42–2.95% larger than density. The actual order-12-only candidate
selects PPMd for all 25 literal slabs across the six real lanes.
The two-order policy exactly reproduces the exhaustive complete
archive on all six lanes, but costs more than the one-order policy.
Descending exhaustive retains complete bytes, but has mixed timing;
do not change default order. Prefix 19 recovers much of density's
small remaining ratio advantage, but costs extra time.

All eight prior density product archives and nine packed/compact
folders reproduce their exact complete hashes with full and selected
independent readback. All 70 ordinary and 120 practical profile
control runs retain their previous archive hashes; all 21 ordinary
and 24 practical timing ranges overlap. The 38 focused tests include
an actual equal-length order-6/12 tie fixture, the independent
exhaustive selection and strict external ceiling, existing CPU
profiles and staged recovery. All prior/current wire and staged
selected-member fixtures pass. Optional research on/off produces
identical CLI bytes, with the probe excluded from installation.

#### Lower ordinary slab effort

The follow-up 24 actual candidate workflows produce 18 independently
exact formed archives and six opaque no-candidate outcomes. At fixed
prefix effort nine, reducing ordinary slab effort from nine to one
reproduces all six single-order complete hashes; each literal slab
still selects PPMd. Candidate creation changes from 8.212 to 7.294 s,
2.636 to 3.442 s and 0.956 to 0.860 s at 4 MiB, and from 7.843 to
6.901 s, 2.563 to 2.037 s and 1.052 to 0.948 s at 1 MiB
(authored, Zstd and LZ4 respectively). Retain the unfavorable
Zstd 4 MiB sample; this is not matched physical qualification.
Prefix effort five likewise matches its complete slab-effort-1/9
hashes on all six lanes, but its larger LZ4 1 MiB archive (337,223 B)
loses to strongest tested Zstd (335,471 B). Do not select that policy.

The next explicit complete product candidate is prefix nine,
standard slab effort one, one PPMd order-12 trial. It preserves
all six higher-effort single-order images and avoids the full
portfolio. Require actual matched whole-product creation and
exact ordinary fallback before adoption.
[Complete PPMd policy receipt](../benchmarks/cpu-native-history-ppmd-policy-dec06.json).

Before promotion, compare the actual complete explicit product
against the existing ordinary standard streaming-dedup+compact
incumbent, including its verified creation, full and selected recovery
and exact whole-archive fallback. Keep the current fast and density
settings and ordinary defaults unchanged. No new wire version is
needed. Continue the independent alternate literal layout, eligible
earlier-base and larger segmented-history studies, plus a block-sorting
literal scratch comparison with the actual current external CPU
libbsc release. Do not promote new wire or codecs solely from scratch
size estimates.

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

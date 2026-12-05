# General text and source-code representation trials

The current structured CPU portfolio deliberately retains ordinary
data as an independent fallback. It substantially reduces exact
numerical arrays, decimal tables and irregular JSON, but those
results alone cannot establish an ordinary-text advantage over
stronger Zstd. This follow-up measures three independent reversible
precompression mechanisms on a wider corpus before considering
another native implementation.

## Primary research and corpus provenance

The local Crawl4AI reader successfully retrieved the original
[OptFSST v3 (2026)](https://arxiv.org/html/2607.11271v3),
[DuckDB 1.3 announcement](https://duckdb.org/2025/05/21/announcing-duckdb-130),
[stable local grammar paper (SEA 2025)](https://drops.dagstuhl.de/storage/00lipics/lipics-vol338-sea2025/html/LIPIcs.SEA.2025.14/LIPIcs.SEA.2025.14.html)
and
[approximate LZ77 precompression paper (SEA 2026)](https://drops.dagstuhl.de/storage/00lipics/lipics-vol371-sea2026/html/LIPIcs.SEA.2026.16/LIPIcs.SEA.2026.16.html).
OptFSST uses optimal segmentation relative to a static symbol
table and improves symbol selection while maintaining individual
string access. DuckDB combines duplicate string elimination
with FSST within its column storage blocks. Grammar and LZ
precompression studies investigate efficient large-scale
transformation before a downstream compressor. They motivate
measuring complete dictionary and metadata costs, not copying
their algorithms or treating database-column results as general
archive results.

Independent sources are specified by exact member digests in
[the new input manifest](../benchmarks/corpora/text-research-dec05.json):

- The official [SQLite 3.54.1 amalgamation](https://www.sqlite.org/download.html)
  archive was acquired and verified against its published
  SHA3-256. The authors' [public domain dedication](https://www.sqlite.org/copyright.html)
  is explicit. The first 8 MiB of `sqlite3.c` fits the research
  block limit; `shell.c` and `sqlite3.h` are complete original
  members. No formatting, case conversion, line ending or grammar
  normalization is applied to the bytes being compressed.
- The University of Canterbury's
  [official compression corpus](https://corpus.canterbury.ac.nz/descriptions/)
  provides prose, play, technical writing, poetry, a larger
  historical text corpus and an original Excel binary control.
  The selected seven original members are checked against their
  documented lengths and exact locally acquired archive/member
  SHA-256 values. The source corpus is not redistributed here.
- Earlier project TAR/Markdown/JSON, numerical table and original
  JSON controls stay in the experiment. The
  [Project Gutenberg catalog](https://www.gutenberg.org/ebooks/2701)
  and [rights policy](https://www.gutenberg.org/policy/permission.html)
  were read, but the linked plain-text asset returned HTTP 404.
  It was not treated as source data or bypassed; Canterbury
  provides the independent prose cases instead.

## Exact experimental representations

All three local feasibility probes use real checksummed Zstd
1.5.7 frames (Python zstandard 0.25.0), include the complete
candidate metadata and modeled 32-byte FZC1 file/record wrapper
plus UTF-8 basename, and compare with ordinary frames from the
same implementation. These are exact serialized prototype
payloads, not native FZC1 archives or Windows speed measurements.
The source data is retained unmodified. Candidate search breadth
is frozen before the corpus measurements and deliberately much
larger than would be appropriate for a production selector.

1. **Lexical substitution.** Count exact ASCII alphanumeric and
   underscore runs of length 2–64 with frequency at least three.
   Rank by decreasing frequency, decreasing length and bytewise
   tie order. Try at most 127, 1,023, 8,191 or 32,767 entries.
   Compress the length-prefixed dictionary and a source skeleton
   with one absent original byte as a marker, substituting
   frequency-ranked variable byte IDs either directly or in
   a separate frame. The separate stream can be grouped by
   the preceding frequent token (one, 32 or 128 lanes; explicit
   lane extents). The exact inverse restores the dictionary
   spelling and every literal fragment. A source with all 256
   byte values has no marker candidate.
2. **Finite byte contexts.** Stable-partition exact original
   bytes by preceding one, two or three bytes (zero initial
   context). Try 256 exact order-one, 4,096 hashed order-two,
   65,536 exact order-two, 4,096 and 16,384 hashed order-three
   lanes. Include all little-endian 32-bit lane counts and
   grouped bytes in the compressed payload. Optional per-lane
   frequency ranks include the exact symbol table, and may pack
   ranks in the minimum fixed bit width. Decode from the zero
   context, consuming the next byte in the derived lane and
   updating the context from the recovered byte. No external
   dictionary, grammar or normalized text is needed.
3. **Line dictionary.** Split at exact LF including the empty
   final field. Deduplicate exact original lines; sort their
   dictionary using original bytes, leading-space-insensitive
   keys, digit-shape keys or digit/space-shape keys with original
   bytewise ties. Only ordering keys are transformed; stored
   line bytes never change. Encode exact original-order IDs
   with variable bytes, zigzag variable deltas, fixed byte
   planes or modular delta planes. Compress the LF-joined
   dictionary and ID stream independently and include frame
   extents in the complete result.

The lexical matrix checks all 816 actual candidates (17 sources,
four dictionary sizes, four modes and three effort levels)
by exact inverse. The context matrix tests 720 actual payloads
(16 sources, five geometries, three modes and three levels);
the line dictionary matrix tests 672 (14 sources, four orders,
four ID modes and three levels). Each latter matrix independently
restores every best payload byte-for-byte. All sizes below include
the representation metadata and modeled wrapper. High ordinary
means the smaller level-19/22 frame; candidate columns are their
smallest tested level-1/5/9 payload, not a deployable selector.

## Complete size results and decision

| Input | Strong Zstd | Lexical | Context | Line dictionary |
| --- | ---: | ---: | ---: | ---: |
| project-control.tar | 180,682 | 194,069 | 316,301 | 216,463 |
| repo-readme.md | 3,183 | 3,542 | — | — |
| repo-plan.md | 33,033 | 33,885 | 54,367 | 35,950 |
| repo-manifest.json | 4,053 | 4,461 | — | — |
| air-quality-first.csv | 608,206 | 643,770 | 565,538 | 705,047 |
| bike-hour.csv | 193,924 | 194,613 | 213,531 | 240,812 |
| alice29.txt | 49,258 | 51,588 | 67,070 | 56,767 |
| asyoulik.txt | 45,185 | 46,540 | 57,272 | 51,400 |
| bible.txt | 892,287 | 962,304 | 1,258,081 | 1,132,403 |
| lcet10.txt | 121,382 | 122,967 | 175,344 | 141,523 |
| plrabn12.txt | 167,486 | 174,405 | 201,961 | 192,912 |
| shell.c | 258,058 | 284,482 | 425,001 | 322,157 |
| sqlite3.c | 1,590,175 | 1,800,197 | 2,567,767 | 2,095,791 |
| sqlite3.h | 145,622 | 156,464 | 233,508 | 182,278 |
| world192.txt | 503,903 | 551,019 | 932,932 | 593,745 |
| 2023a.geojson | 299,294 | 327,945 | 405,002 | — |
| battery-202409.json | 31,809 | 25,638 | 21,825 | — |
| kennedy.xls | 64,861 | — | 44,179 | 111,449 |

The lexical prototype is 1–13% larger than stronger ordinary
Zstd on the independent prose and code corpus. It wins one
NOAA input but is much larger than the already selected
digit-marker representation (25,638 versus 16,692 bytes).
The line dictionary loses all fourteen measured comparisons.
The finite-context representation substantially loses ordinary
prose and source code; its air-quality and NOAA wins are also
larger than the existing literal-table and marker candidates.
Do not add these approaches to the practical text selector.

One distinct observation warrants an independent binary
holdout study: the original Canterbury Excel file reaches
44,179 bytes with the exact order-two raw context permutation
versus 64,861 bytes in stronger ordinary Zstd, 31.9% smaller.
The nonwinning text trials are not evidence for broad adoption.
Compare this against the complete current native portfolio on
additional independently sourced historical workbooks, a
sample SQLite database, and modern compressed workbook
controls. Advance a bounded context implementation only if
the size gains persist past the existing structured portfolio.

Preserve the local serialized measurements, scripts and source
identities; do not replace the default product or introduce
an optional dependency for the rejected methods.

## Independent binary context holdout

The same frozen context family is measured on the official
[OMB FY2017 archived historical tables](https://obamawhitehouse.archives.gov/omb/budget/Historicals),
[OMB FY2027 historical tables](https://www.whitehouse.gov/omb/information-resources/budget/historical-tables/),
[UCI Concrete Compressive Strength dataset](https://archive.ics.uci.edu/dataset/165/concrete-compressive-strength)
(CC BY 4.0), and the released
[Chinook 1.4.5 sample database](https://github.com/lerocha/chinook-database/releases/tag/v1.4.5)
with its [MIT license](https://github.com/lerocha/chinook-database/blob/v1.4.5/LICENSE.md).
The local reader retrieved the primary catalogs, release and
rights pages; actual official files were then downloaded without
interpreting or converting their contents. The
[exact binary manifest](../benchmarks/corpora/binary-context-dec05.json)
records all complete original members, asset hashes, source
URLs and extents. All seven historical XLS and two current XLSX
members satisfying the 64 KiB–8 MiB boundary are included; the
current XLSX files are deliberate compressed controls. Chinook
is a released sample database, not an asserted production
database workload.

The exact context study again evaluates all five geometries,
three raw/rank modes and three levels, for 540 payloads across
twelve cases including the initial Canterbury observation.
Each best complete representation is independently restored.

| Original input | Strong ordinary Zstd | Best context | Relative size |
| --- | ---: | ---: | ---: |
| Chinook_Sqlite.sqlite | 323,549 | 380,254 | +17.5% |
| Concrete_Data.xls | 26,440 | 37,994 | +43.7% |
| fy2017-hist02z4.xls | 15,649 | 19,991 | +27.7% |
| fy2017-hist03z2.xls | 28,778 | 37,259 | +29.5% |
| fy2017-hist05z1.xls | 25,159 | 32,513 | +29.2% |
| fy2017-hist11z2.xls | 14,724 | 18,985 | +28.9% |
| fy2017-hist11z3.xls | 39,089 | 50,742 | +29.8% |
| fy2017-hist12z3.xls | 68,978 | 76,485 | +10.9% |
| fy2017-hist13z1.xls | 26,602 | 34,284 | +28.9% |
| fy2027-hist11z3.xlsx | 67,130 | 73,207 | +9.1% |
| fy2027-hist12z3.xlsx | 121,168 | 162,715 | +34.3% |
| kennedy.xls | 64,861 | 44,179 | -31.9% |

All eight independent original XLS cases, the sample database
and both modern compressed controls lose against strong Zstd.
The earlier Canterbury win is real but narrow; we do not add
an order-two context codec or a filename-specific rule on the
basis of that single observation. Preserve it as a future
format-aware database research question. The existing portfolio
remains the candidate for ordinary and unknown data.

## Native current-policy comparison on the broader corpus

The final compact-reader Win64 LLVM Release research executable
(`dd0be2ba4591df2957311d61fb9b1b7331c8bbc11db8854da256e5ffe9b4b586`)
materializes four explicit existing policies at levels 1/5/9 on
all 21 distinct independent files from the two new manifests.
Each actual archive passes its staged source readback, the
independent reader and a separate exact source restore. The
unmodified official Zstd 1.6.0 CLI produces complete checksummed
single-thread level 1/5/19/22 frames, each separately restored
and compared by SHA-256. The total is 336 actual files. The
native and peer wrapper formats differ; no FZC1 filename,
record metadata or other bytes are excluded from the comparison.

| Input | Best current FZC1 | Best Zstd 1.6.0 | FZC1 record kind |
| --- | ---: | ---: | ---: |
| Chinook_Sqlite.sqlite | 344,134 | 323,456 | 1 |
| Concrete_Data.xls | 28,526 | 26,391 | 1 |
| alice29.txt | 52,235 | 49,215 | 1 |
| asyoulik.txt | 47,590 | 45,141 | 1 |
| bible.txt | 1,032,256 | 892,246 | 1 |
| fy2017-hist02z4.xls | 17,057 | 15,598 | 1 |
| fy2017-hist03z2.xls | 31,218 | 28,727 | 1 |
| fy2017-hist05z1.xls | 27,182 | 25,108 | 1 |
| fy2017-hist11z2.xls | 16,007 | 14,673 | 1 |
| fy2017-hist11z3.xls | 45,017 | 39,038 | 1 |
| fy2017-hist12z3.xls | 86,782 | 68,927 | 1 |
| fy2017-hist13z1.xls | 28,938 | 26,551 | 1 |
| fy2027-hist11z3.xlsx | 68,443 | 67,078 | 1 |
| fy2027-hist12z3.xlsx | 121,771 | 121,116 | 1 |
| kennedy.xls | 111,105 | 64,818 | 1 |
| lcet10.txt | 130,094 | 121,340 | 1 |
| plrabn12.txt | 179,411 | 167,442 | 1 |
| shell.c | 288,076 | 257,892 | 1 |
| sqlite3.c | 1,862,866 | 1,590,329 | 1 |
| sqlite3.h | 161,011 | 145,581 | 1 |
| world192.txt | 535,349 | 503,859 | 11 |

All 21 best native research files are larger than independently
tuned Zstd. The ordinary baseline wins within the current
family in 20 cases. The digit marker improves the original
world-text ordinary frame at every measured level; its best
535,349-byte archive is still larger than 503,859 bytes in
stronger Zstd. These are important independent unfavorable
controls, not a reason to discard measured gains on structured
numeric, literal and JSON workloads. Future explicit maximum
ratio admission should retain a stronger ordinary reference,
rather than silently raising the effort of the practical profile.

# Exact heterogeneous portfolio and ordinary-codec research

## Recent independent evidence

Reviewed 2026-12-05 through the pinned local Crawl4AI HTML
reader:

- [OpenZL Compression Transformer, September 24, 2026](https://openzl.org/blog/2026-09-24-compression-transformer/).
  Its model evaluates candidate codec/parameter choices per numeric
  stream and recursively builds a bounded graph. It reports 34.9%
  better aggregate compression ratio than Zstd 19 on its 868
  numeric families, while losing 95 individual families. The
  v0.3.0 CLI enables its numeric graph at level seven and above.
  These are upstream-reported workloads, not FlitzZip results.
- [Lossless Compression Performance for PETRA III Datasets](https://arxiv.org/abs/2608.00168),
  August 2026 abstract: the authors study more than 212 TiB of
  heterogeneous scientific data. They report Zstd and LZ4 on
  the throughput side of the Pareto front, ZPAQ on the ratio side,
  and file-category-specific codec strategies beating uniform
  policies. This is motivating evidence, not a measured local
  data or speed comparison.
- [Official LZMA SDK](https://www.7-zip.org/sdk.html), version
  26.06 dated November 6, 2026. The repository already pins its
  original public-domain source archive for an extract-only
  decoder subset. See [provenance](../third-party.md#lzma-sdk-2606).
  No new runtime dependency or encoder import is made here.

The earlier verified OpenZL v0.3.0 peer commands already sweep
strict explicit numeric profiles at levels seven and nine as
well as lower levels, so the comparison includes the stronger
numeric graph rather than only its serial/generic LZ backend.
The final exact FZC1 maximum-adaptive files are smaller than the
best of those prior verified typed/serial/CSV lanes on 14 of 19
matching sources. On the ten numeric sources, eight win
(2.1–35.0% smaller), while the two voltage arrays lose 3.0%
and 0.2%. Some compressed and opaque controls tie to within
tens of bytes; the tiny IEEE-tail wrapper loses. Separate
[generic LZ peer results](portfolio-candidate-research.md)
remain part of the evidence. These are non-installed research
files, not a claim to beat every OpenZL graph.

FlitzZip's differentiation is an exact, deterministic,
resource-bounded portfolio operating on original bytes without
required numeric type hints, training or a learned model. Its
existing native index, selected-file recovery and exact file
reuse remain product constraints. Compare the full selected
payload, never just a transform's modeled entropy, and retain
the earlier representation on ties. Do not copy upstream
graph/model code or assume its corpus transfers to archives.

## Raw LZMA2 feasibility

The actual native CPU maximum closes the prior general-data
Zstd size gap but still loses every tested general archive
against 7z ultra. The earlier structured maximum-adaptive
portfolio has broad actual gains on numeric, literal table
and irregular JSON records but does not improve those
general controls. A separate bounded raw LZMA2 candidate is
therefore worth investigating as an alternative ordinary
representation, not a replacement for structured selection.

The first local feasibility sweep encodes and restores **90
actual raw frames** using Python's standard-library `lzma`
binding. It uses independent complete source extents up to
8 MiB, a dictionary bounded by the next power of two of the
source extent (minimum 4 KiB, maximum 8 MiB), and presets 6,
9 and 9-extreme. All 30 inputs restore byte for byte.
The comparison adds the one-byte LZMA2 property and the same
modeled FZC1 metadata allowance to the actual raw payload.
It does not materialize a new FZC1 or FLZIP wire method and
does not qualify the pinned native SDK encoder.

| Cohort | Smaller / total versus exact FZC1 maximum | Median size change | Range |
| --- | ---: | ---: | ---: |
| Independent general source, prose, workbook, database | 21 / 21 | -3.78% | -25.82% to -0.80% |
| Structured JSON, numeric and table controls | 0 / 9 | +40.26% | +0.79% to +85.14% |

| Source | Exact FZC1 maximum | Raw LZMA2 plus modeled metadata | Size change |
| --- | ---: | ---: | ---: |
| Chinook SQLite | 323,549 | 240,018 | -25.8% |
| Kennedy XLS | 64,861 | 49,104 | -24.3% |
| OMB 2017 table 12.3 XLS | 68,978 | 51,346 | -25.6% |
| SQLite amalgamation excerpt | 1,590,175 | 1,562,676 | -1.7% |
| World192 text | 503,903 | 484,835 | -3.8% |
| Battery JSON | 16,692 | 29,848 | +78.8% |
| San Francisco JSON | 15,844 | 29,334 | +85.1% |
| Air-quality CSV | 317,629 | 529,200 | +66.6% |

The modeled LZMA2 wrapper is smaller than the actual single-
threaded non-solid 7z ultra files on 15 of the 21 general
sources, with a 0.13% median saving and a range of 1.35%
larger to 2.82% smaller. The different metadata means this is
not an actual archive victory. Preset six wins seventeen of
the thirty cases and extreme wins thirteen; the ordinary
nine preset does not improve those winners. The actual
Python compression times are retained but are not comparable
to the Win64 native archive timings.

The result supports an exact optional per-record ordinary
alternative: it improves all measured general-data sizes
but must never displace the much smaller structured winners.
The current `--cpu-maximum` product mode deliberately uses
only the existing reader-compatible wire and remains intact.

## Native candidate implementation and acceptance gate

1. Extract the exact pinned SDK 26.06 archive in an isolated
   research workspace, verify the tracked SHA-256 and original
   public-domain notice, and identify the minimum single-threaded
   LZMA2 encoder/link dependencies from the official source.
   Keep the existing production decoder subset unchanged.
2. Create a non-installed encoder experiment using the SDK's
   actual property byte and complete raw frame. Compare at least
   the existing bounded dictionaries and sensible effort
   configurations against the Python feasibility and current
   native CPU maximum. Verify exact end-of-frame, input and
   decoded lengths through the existing SDK decoder and a
   separate reader. Record actual bytes, not only modeled size.
3. Bound each worker's actual allocation through the SDK
   allocator and admit it before work. Keep one explicit
   worker per codec context, cooperate at available operation
   boundaries, and measure native Windows peak working set
   and creation/full/selected recovery time. Do not make the
   ordinary default pay this extra effort.
4. Integrate only if the exact native candidate retains broad
   general-data gains with acceptable high-profile resource
   and recovery cost. Use the strict complete-payload minimum
   against ordinary and structured alternatives, preserving
   the earlier representation on ties. Do not silently change
   the existing backward-compatible CPU maximum flag.
5. A new native portfolio method and version require the
   separate [structured promotion gates](structured-profile-promotion.md):
   compact subtype/body contract, conservative allocation
   bounds, independent readers, existing-file and selected
   recovery, full standard regressions and actual peer
   comparisons. Strong-PC performance, GPU qualification
   and release authorization remain separate.

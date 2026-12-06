# Benchmark Research And Adoption Decisions

The October 1 and December 4, 2026 reviews inform the
[measurement protocol](comparative-benchmark-methodology.md). Each measured
result below identifies its corpus and execution path. Licenses are evaluated separately in
[the permission matrix](benchmark-permissions.md). A reviewer's use of a
tool or dataset does not grant this project the same rights.

## Application Reviews

| Primary source | What was actually disclosed | What we adopt |
| --- | --- | --- |
| [Tom's Hardware, archive-tool comparison (2013)](https://www.tomshardware.com/reviews/winrar-winzip-7-zip-magicrar,3436-6.html) | Hardware/software table, mixed-file workload and exact switches; separate ZIP and proprietary-format result pages. | Disclose the machine and commands; keep common-format interoperability and native-format product tradeoffs in separate panels. Do not copy its corpus, software entitlements or old rankings. |
| [AnandTech, encoding tests (2020)](https://www.anandtech.com/show/16195/a-broadwell-retrospective-review-in-2020-is-edram-still-worth-it/7) | Repeated CLI 7-Zip built-in scores; a separate 3,477-file, 1.96 GB application workload, with a steady-state cache procedure and last-five-run average. | Separate built-in hardware scores from application timings and describe cache state. We do not adopt its 20-minute procedure blindly, copy media/game assets or select only favorable samples. |
| [PCWorld, 7-Zip review (2011)](https://www.pcworld.com/article/481550/free_utility_7_zip_compresses_files_efficiently.html) | Compressible documents/bitmap files contrasted with already-compressed images. | Include incompressible controls and explain container overhead. Historical small workloads do not establish sustained speed on current hardware. |
| [PeaZip author's application comparison](https://peazip.github.io/peazip-compression-benchmark.html) | A roughly 1.3 GB, 43-file workload, five-run averages, shared storage context, size and create/extract time, and different application defaults. | Compare achieved bytes against time rather than pretending equal numeric settings mean equal effort. This is a vendor-authored study, not an independent magazine ranking. Its software versions and corpus rights do not carry over to our runs. |

These sources support more than one measurement boundary; there is no single
universal magazine protocol. The accessible Tom's Hardware chart pages also
separate time and compressed percentage. We will publish original numeric
charts with readable units and dispersion, not reproduce those figures or
borrow their measurements.

## Scientific Work

[FCBench, VLDB 2024](https://arxiv.org/html/2312.10301v2), sections 5 and 6,
evaluates CPU/GPU lossless floating-point compressors on 33 datasets. It
reports ratio, compression/decompression throughput and end-to-end time,
including memory-copy effects. Its codec measurements repeat ten times and
exclude file I/O. Roofline analysis separates memory bandwidth from compute
limits. Adopt explicit timer boundaries and transfer accounting; do not label
its CUDA or floating-point-only results as FlitzZip archive performance.
The paper's license does not establish the rights of every referenced dataset.

[PETRA III lossless compression study (2026 preprint)](https://arxiv.org/html/2608.00168v1),
sections 4 and 5, separates memory-backed and filesystem results and explores
size/throughput Pareto fronts by file category. It tests cache/NUMA contention
and displays percentile ranges. Some experiments use at least eight samples;
its cache-scaling study uses at least 64. Its underlying user data are not
publicly available. Adopt boundary disclosure, per-category tradeoffs and
contention diagnostics, not its private data, large parameter sweep or
server-specific thread policy. The paper is not evidence of a FlitzZip win.

Neither source establishes that all effort levels must produce distinct
sizes, or that every GPU codec beats a CPU codec. Improvements require exact
round trips, complete archive sizes and measured end-to-end costs. A stronger
search finding no smaller representation is not an excuse to add padding,
artificial delays or a benchmark-only path.

## Tool Selection

Use several independent tools, but do not combine incompatible units:

- **Application comparisons:** 7-Zip, Bandizip Standard, PeaZip and Zstd CLI,
  limited to reviewed versions, official packages and supported formats.
  Bandizip and PeaZip still need validated application adapters; calling
  their backend directly is not an application measurement.
- **Hyperfine:** an independent whole-command timing cross-check, with
  [raw JSON, warmups and cache policy](https://github.com/sharkdp/hyperfine/blob/v1.20.0/README.md).
  Disclose shell use; its no-shell option and shell-calibrated default are
  different boundaries. Do not pool its samples with the primary harness.
- **lzbench:** [memory-only codec context](https://github.com/inikep/lzbench),
  only the individually reviewed LZ4/Zstd modules. It does not exercise
  FlitzZip's archive container or HIP path.
- **7-Zip built-in benchmark:** widely used CPU/codec context, as documented
  by AnandTech above and [the benchmark author](https://www.7-cpu.com/).
  Its ratings are not application elapsed seconds or ZIP archive sizes.

WinZip is excluded under the reviewed benchmark restriction. WinRAR's trial
is not part of the free-tool plan. NanaZip's package-level review is incomplete;
PeaZip supplies the additional open-source application for this round.
No subscription, trial renewal or paid proxy is required by this plan.

## Workloads And Publication

Silesia is historically established, but age and popularity do not establish
representativeness or blanket rights for mixed component files. It is excluded
from new runs and headline claims. UCI
[HIGGS](https://archive.ics.uci.edu/dataset/280/higgs) has an explicit CC-BY-4.0
license and a large numeric workload. Attribute its creator, DOI and any
transformation. It does not replace a mixed-file or small-file corpus by itself.
Additional source/document/media workloads need constituent-level provenance;
do not borrow a magazine's payload or call synthetic repetition real data.

The final pre-release refresh must use at least five independent samples per
point and direction. Short operations remain useful diagnostics, but headline
sustained-speed results must meet the protocol's declared duration admission
target. That target is a FlitzZip policy, not an attributed industry standard.
Every final time/speed plot shows labeled sample dispersion; deterministic
archive sizes may have a genuine zero-width size interval. Do not fabricate
nonzero uncertainty. Keep both RAM-only and filesystem lanes separately labeled.

Store comparator results with a content-addressed measurement identity. Reuse
requires matching methodology, corpus, executable version/hash, command settings,
measurement boundary and relevant hardware/software context, plus a valid
correctness record. Cosmetic document/chart edits do not require new timing.
Changes to the measured implementation, competitor stable release, inputs,
threading, timer or material host configuration invalidate affected records.
Permission review is refreshed independently and never inherited from a cache.

## Shared Zstandard dictionaries for selective small-file recovery

Zstandard 1.6.0 encoded independent checksummed level-3 and level-5 frames using dictionaries trained on disjoint samples. The authored source split deduplicated byte-identical inputs before partitioning by path hash. Structured JSON used separate seeds for training and evaluation. A 1.5.7 decoder recovered all evaluated bytes. The app-local Win64 1.5.7 DLL independently decoded 509 authored and structured dictionary frames with its standard library API. [Zstandard 1.6.0 small-file guidance](https://github.com/meta/zstd/blob/v1.6.0/README.md#small-data) · [Zstandard dictionary fields](https://www.rfc-editor.org/rfc/rfc8878.html#section-5) · [Pinned trainer interface](https://github.com/meta/zstd/blob/v1.6.0/lib/zdict.h)

| Level-5 corpus | Held-out files | Independent with raw fallback (bytes) | Best member representation plus 8 KiB dictionary (bytes) | Joined frame (bytes) |
| --- | ---: | ---: | ---: | ---: |
| Authored repository files | 209 | 516,798 | 469,029 | 404,582 |
| Generated JSON records | 300 | 131,621 | 87,857 | 72,063 |
| Opaque data | 300 | 1,543,950 | 1,552,142 | 1,543,999 |

The 8 KiB dictionary saved 9.2% on the authored files and 33.2% on the generated JSON after paying for the entire dictionary. The single joined frame was smaller for both corpora and requires decoding through the relevant stream prefix. The 16 KiB and 32 KiB options saved less after overhead. With one cold dictionary read and 101 shuffled selection orders, median compressed-byte crossover arrived after 32 authored files and 48 generated JSON files. The opaque data model selected raw storage for every file and incurred the full dictionary cost. In a single-logical-CPU study, median training took 250 ms for authored files and 54 ms for generated JSON. Plain create-and-verify took 20 ms and 6 ms respectively. A complete archive comparison must count the member and dictionary indexes and metadata, and report training time alongside creation and restore time. The experiment used the library API.

### Indexed archive prototype

The CPU prototype writes a member index, UTF-8 names, member CRCs, a unit table and an optional embedded dictionary. It can retrieve selected members by name using positioned reads. Seven layouts were tested at all nine Zstandard levels on three public source trees, generated JSON and opaque inputs. Each of the 315 complete archive images reproduced the same digest across runs and restored every file. A separate Win64 reader with the app-local Zstandard 1.5.7 DLL independently matched 3,213 member names and byte sequences. [Zstandard stream interface](https://github.com/meta/zstd/blob/v1.6.0/lib/zstd.h) · [Libarchive 3.8.11 source](https://github.com/libarchive/libarchive/releases/tag/v3.8.11)

Each level-5 layout cell gives complete archive bytes followed by median bytes requested by a fresh reader restoring one file. The measurements use one logical CPU and RAM-backed storage. The fresh reader pays for its header, index lookups and any dictionary bytes it uses.

| Held-out corpus | Files | Independent | 8 KiB dictionary | 32 KiB groups | Solid |
| --- | ---: | ---: | ---: | ---: | ---: |
| FlitzZip source | 209 | 532,755 / 2,063 | 484,986 / 10,109 | 494,515 / 8,240 | 416,379 / 176,619 |
| Libarchive source | 187 | 370,631 / 2,009 | 246,054 / 9,472 | 261,209 / 5,871 | 184,865 / 115,013 |
| Zstandard source | 63 | 115,952 / 1,488 | 104,569 / 9,454 | 99,228 / 8,384 | 87,037 / 45,393 |
| Generated JSON | 300 | 150,545 / 812 | 106,781 / 8,829 | 89,355 / 5,304 | 85,007 / 41,348 |
| Opaque data | 300 | 1,562,874 / 5,178 | 1,562,874 / 5,178 | 1,557,934 / 5,178 | 1,556,894 / 5,178 |

At each corpus's measured independent level-5 create-and-verify time budget, a solid layout produced the smallest archive in the sweep. The independent layout read the fewest bytes for a fresh single-file request on the compressible controls. A reused dictionary lowered those reads from 2,039 to 1,893 bytes in FlitzZip source and from 1,985 to 1,256 in Libarchive source. For generated JSON, 16 KiB groups used 89,874 archive bytes and 2,738 fresh-read bytes, improving both measures over the dictionary. The opaque control selected raw storage with direct range reads and skipped the dictionary. The CPU budget includes creation and full readback with the dictionary already trained. Record training separately when evaluating one-off backups. [Benchmark method](comparative-benchmark-methodology.md)

1. Exercise independent frames and 16 to 32 KiB group targets on real recovery traces. Report 95th-percentile application read bytes, peak decoder allocation, time and complete archive size for one member, 32 unrelated members and sequential restore. Include large members and mixed content so a size target can be checked against actual group boundaries.
2. Evaluate a shared dictionary where the same reader serves repeated requests. Charge the embedded bytes, training, first read and reuse separately. Compare against dictionary-free layouts at an equivalent create-and-verify budget, including archives dominated by data kept raw.
3. Before choosing an archive layout, exercise selected-member recovery against the native index and format-version contract. Preserve exact legacy restoration, per-member verification, cancellation and destination behavior in the Windows Release replay. [Native format contract](native-flzip-format.md) · [Recovery checks](development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands)

## DirectStorage 1.4 and Zstandard request sizes

Microsoft released DirectStorage 1.4 on December 1, 2026. A queue created with `CreateQueue1` can declare Zstandard. The shipping runtime can decode on the CPU or GPU, and `GetCompressionSupport` reports which path it exposes for a codec. Microsoft's guidance recommends requests of up to 256 KiB of uncompressed data. Zstandard uses one unit of GPU work per request, while GDeflate divides a request into independent 64 KiB tiles. The units give parallelism at the cost of cross-boundary matches. [Microsoft release](https://devblogs.microsoft.com/directx/directstorage-1-4-and-the-game-asset-conditioning-library-1-2-are-now-available/) · [Request-size guidance](https://github.com/microsoft/DirectStorage/blob/main/Docs/DeveloperGuidance.md#choosing-request-sizes-for-gpu-decompression) · [Runtime API and release notes](https://www.nuget.org/packages/Microsoft.Direct3D.DirectStorage/1.4.0)

FlitzZip's current Zstandard writer produces a single checksummed frame. The CPU experiment compared a whole 8 MiB frame with independent 64, 128, 256, 512 and 1,024 KiB frames. Two x86-64 Release builds used Zstandard 1.5.7 and 1.6.0 with legacy-level-5 support enabled. The runs used levels 3, 5 and 9, six samples per version and setting, one logical CPU and both version orders. Output and input stayed in RAM during timing. Each version decoded the other's output exactly for all 108 setting pairs. Their compressed byte counts matched at each setting. [Current stream contract](compatibility-stream-contracts.md#shared-cpu-writers) · [Zstandard 1.6.0](https://github.com/meta/zstd/releases/tag/v1.6.0)

| 8 MiB input at Zstandard level 5 | Whole frame | 256 KiB frames |
| --- | ---: | ---: |
| Source corpus from `256389f` | 1,730,279 bytes | 1,849,798 bytes |
| Generated mixed records and noise | 1,713,702 bytes | 1,853,984 bytes |
| Generated binary layouts | 163,578 bytes | 164,393 bytes |
| Repeated text history control | 4,285 bytes | 114,298 bytes |
| 384 KiB repeated binary history control | 393,968 bytes | 8,389,120 bytes |
| Random input control | 8,388,810 bytes | 8,389,120 bytes |

On the source corpus, measured CPU decode times were about 6 ms for both frame layouts. The two intentionally repetitive controls show what happens when most useful matches cross request boundaries. The rebuilt Win64 CLI read back and restored the byte-exact contents of both producers' 32-frame fixtures with its pinned runtime. The whole-frame default remains appropriate for the current standalone file contract. A seekable layout would need an index, a selective consumer and measurements that include its bytes. [Zstandard seekable format](https://github.com/meta/zstd/blob/dev/contrib/seekable_format/README.md)

An independent 1.5.7 decoder also validated each of the 542 source ranges from 1.6.0 output at all six frame sizes. For 256 KiB frames, with a modeled 401-byte seek table charged to each request, the median single-range read was 55,097 compressed bytes and the 95th percentile was 100,132. A checksummed whole-frame decode requires all 1,730,279 bytes. This RAM-only calculation excludes member-index bytes and storage I/O. It measures selective recovery with per-range verification. Checking an expected SHA-256 for the entire archive still requires reading the entire archive. [Verification contract](cli.md#check-readiness-and-inspect-archives) · [Seek table layout](https://github.com/meta/zstd/blob/dev/contrib/seekable_format/zstd_seekable_compression_format.md)

The December 2 Zstandard format revision clarifies that a back-reference offset can equal the decoding window and that a dictionary stops contributing once the decoded history reaches the window size. Both stock runtimes encoded four checksummed boundary fixtures and each ran all eight decodes, including the dictionary-to-history transition. All 16 comparisons recovered the exact bytes. The Win64 CLI also verified and restored all six dictionary-free fixtures through the staged path. [Zstandard format revision 0.4.6](https://github.com/meta/zstd/blob/dev/doc/zstd_compression_format.md#version-changes)

A second CPU experiment varied seekable frame boundaries on an 8 MiB source corpus with 542 requested ranges. Both methods emitted standard seek tables and all trial images passed independent 1.5.7 readback. The 256 KiB fixed layout used 1,850,071 bytes and read 100,004 bytes at the 95th percentile, including the seek table. Adjusting boundaries within the same cap used 1,849,495 bytes and read 89,019 bytes at that percentile. The 1 MiB fixed layout used 1,789,794 bytes and read 314,366 bytes. Optimizing frame boundaries for the smallest 1 MiB layout used 1,783,023 bytes and read 272,626 bytes. With highly repetitive records the search selected the fixed maximum frame size. Exhaustive search evaluated 1,928 candidates per corpus and took 8.48 seconds on one logical CPU for source data. The figures describe archive bytes and modeled reads only. Member index bytes, storage latency and CPU verification time remain separate measurements. [Seekable format](https://github.com/meta/zstd/blob/dev/contrib/seekable_format/zstd_seekable_compression_format.md)

A bounded search moved each 256 KiB boundary by at most one 64 KiB unit. Its size-only objective produced 1,848,857 bytes with a 96,997-byte 95th percentile read, evaluating 215 frames in 0.36 seconds. For 1 MiB, testing one possible midpoint per fixed frame produced 1,835,860 bytes and a 170,698-byte 95th percentile read, evaluating 24 frames in 0.12 seconds. That trades 2.6% more stored bytes than fixed 1 MiB framing for about 46% fewer modeled bytes at the 95th percentile. Both searches retained the fixed layouts on the repetitive control at these weights. The 36 bounded and control layouts passed independent byte-for-byte readback. The timings are single-run encode-and-search samples for this corpus. [Zstandard compression parameters](https://github.com/meta/zstd/blob/v1.6.0/lib/zstd.h)

The selected-file follow-up emitted and decoded a compressed member index, read frame offsets from the emitted seek table, and decoded only intersecting frames with Zstandard 1.5.7. It verified all 542 source ranges and all 191 members of a held-out 30,223,486-byte tree of vendored sources, compressed dependencies and app resources from `2322680`. Four layouts per tree produced 2,932 exact selected-file results and eight exact whole-image decodes. Each cold request charges both serialized tables. [Held-out source tree](https://github.com/strmt7/FlitzZip/tree/2322680804be8dc1ce3de0a6b2eb0c4a12cdac88/third_party) · [Seek table layout](https://github.com/meta/zstd/blob/dev/contrib/seekable_format/zstd_seekable_compression_format.md)

| Corpus at a 1 MiB cap | Fixed stored bytes | Midpoint stored bytes | Fixed 95th percentile read | Midpoint 95th percentile read |
| --- | ---: | ---: | ---: | ---: |
| Project source | 1,796,300 | 1,842,366 | 320,872 | 177,204 |
| Held-out dependencies and resources | 27,865,508 | 27,873,616 | 2,093,987 | 1,569,801 |

The compressed member indexes charged 6,506 and 2,321 bytes respectively. The midpoint added about 2.6% and 0.03% to each image and reduced 95th percentile compressed reads by about 45% and 25%. Results are from RAM and full-file requests for these two trees.

The follow-up made 3,760 exact requests across the fixed and midpoint 1 MiB layouts. It checked sequential restores, seeded 64 KiB reads inside larger files, and repeated small-file reads with an 8 MiB decoded-frame cache. On source partial reads, cold 95th-percentile compressed bytes fell from 406,330 to 214,556. Warm total reads rose from 1,398,246 to 1,433,909 bytes. On held-out partial reads, the cold 95th percentile stayed near 1.05 MB. Cold total reads fell from 63,249,016 to 46,560,124 bytes and warm totals fell from 22,660,127 to 21,268,134 bytes. The warm small-file 95th percentile was zero for both layouts on both trees. A sequential warm traversal read exactly one image in every case. These measurements charge reads from RAM and show how request order and reuse change the tradeoff.

For the same source corpus, separate CPU tool presets produced 1,899,202 bytes with Gzip 6, 1,444,306 with Bzip2 6, 1,345,112 with XZ 6, 1,730,885 with Zstandard 5 and 1,379,716 with 7z LZMA2 5. Every result decoded to the same input. These are complete container sizes at representative presets. Compare equal time budgets and end-to-end recovery before choosing a faster or smaller default. NanaZip's maintained 7-Zip ZS integration and Bandizip's archive test are public comparison routes. NVIDIA nvCOMP provides device-specific comparison codecs. Microsoft's GACL shuffle applies to data from supported texture formats. Its entropy-reduction modes trade away exact bytes and are unsuitable for lossless archive creation. [NanaZip releases](https://github.com/M2Team/NanaZip/releases) · [Bandizip archive test](https://en.bandisoft.com/bandizip/help/archive-test/) · [nvCOMP algorithms](https://docs.nvidia.com/cuda/nvcomp/) · [Microsoft GACL](https://devblogs.microsoft.com/directx/directstorage-1-4-and-the-game-asset-conditioning-library-1-2-are-now-available/)

The EuroSys 2026 Invariant Bit Packing study reports faster transfers for typed model tensors using lossless packing and asynchronous PCIe transfers. Use those results to design a separately reported structured-data workload. Before admitting any specialized method, measure its selection overhead on conventional files and verify their exact recovery through the existing CPU reader. [Invariant Bit Packing study](https://doi.org/10.1145/3767295.3803595)

### Win64 CPU runtime comparison

The Win64 LLVM Release probe compared FlitzZip's pinned 1.5.7 source, stock
1.5.7 and stock 1.6.0 with the portable decoder and legacy level 5. One logical
CPU under Wine ran both version orders on six 8 MiB inputs, six frame sizes
and levels 3, 5 and 9. Each archived image decoded through the other version
before timing. All 2,592 timed encode-and-decode pairs recovered the exact
original bytes. Compressed sizes matched in all 108 settings per comparison.

The median of the per-setting 1.6.0 decode-time ratios was 0.960 against the
pinned sources and 0.980 against stock 1.5.7. Median encode-time ratios were
0.999 and 1.001, respectively. Some settings took longer to decode in 1.6.0.
These are in-memory codec measurements from the portable build under Wine.
Native Windows application throughput remains a separate measurement.

Each DLL also decoded the published v0.5, v0.6 and v0.7 frames to the same
239 exact bytes through a bounded streaming output buffer. The existing
FlitzZip CLI verified and restored both Win64-encoded modern controls, each
containing 8 MiB of data, with exact source and output digests. The release
probe omitted the version resource from the standalone DLL. The product
continues to use its pinned 1.5.7 runtime. [Zstandard 1.6.0 release](https://github.com/meta/zstd/releases/tag/v1.6.0) · [Legacy fixtures](https://github.com/meta/zstd/blob/v1.5.7/tests/legacy.c) · [FlitzZip runtime build](https://github.com/strmt7/FlitzZip/blob/d09cbf27ae2c5d0e45535fa7ab703b1092f15100/cmake/ZstdLibrary.cmake)

### Adoption steps

1. Use real directory backups, already compressed media, structured data and short files. Compare complete archive sizes and independent recovered bytes. Test one large sequential restore and selected-member restores. Use the existing FLZIP index to select ranges, then compare byte amplification and peak memory for cold and warm runs. Measure whole-archive SHA-256 as a separate step when requested. [Native wire layout](native-flzip-format.md#wire-layout) · [Benchmark method](comparative-benchmark-methodology.md)
2. Measure request sizes and in-flight limits on the maintainer's AMD hardware. Compare the CPU reader, HIP paths, and an external DirectStorage sample with equivalent decoded bytes. Record the actual runtime path, Windows build, driver and PCIe topology. Include source reads, upload, readback, verification, disk writes, and cancel-to-cleanup latency in separate columns. Report RAM-only and complete restore results separately. [AMD release guidance](https://gpuopen.com/learn/amd-directx12-agility-sdk-december-2026/) · [HIP asynchronous operations](https://rocm.docs.amd.com/projects/HIP/en/docs-10.1.0/how-to/hip_runtime_api/asynchronous.html) · [DirectStorage samples](https://github.com/microsoft/DirectStorage)
3. Keep CPU recovery and the existing archive wire layouts as acceptance tests for any new scheduler. Require exact cancellation and overwrite behavior, bounded memory, and an end-to-end win on a declared workload before considering an additional backend. Compare complete archives and restores from published tool builds before making a comparative claim.
4. Evaluate a Zstandard runtime update through an isolated app-local Windows build. Port the local adaptations on the candidate and run the pinned legacy cases, streamed exact-size tests and independent current and older readers. Compare complete restored output and application throughput using the same build configuration. Keep the 1.5.7 package as the rollback control. [Pinned runtime tests](https://github.com/strmt7/FlitzZip/blob/d09cbf27ae2c5d0e45535fa7ab703b1092f15100/cmake/ZstdTests.cmake)
5. Replay the sequential, partial and repeated request controls on representative user datasets with explicit encode and decoded-cache budgets. Measure cold and warm storage latency and verification separately from byte counts. Compare both caps to fixed output and include a whole-frame fallback for data that relies on long matches. Use the existing native index and ordinary Windows restore contract before proposing any on-disk change.

## December 6 format-aware CPU research direction

The October 21, 2026 [Zstd prefilter proposal](https://github.com/meta/zstd/issues/4857)
and its November 14 discussion distinguish reversible domain-specific
preprocessing from the general Zstd bitstream. Participants describe
workload-dependent branch and stride filters with measured fallback.
This is a community proposal, not a released upstream capability or
an independently reproduced performance result. FlitzZip already has
explicit structured numeric candidates; do not copy the proposal's
implementation or transfer its numbers.

The [official LZMA SDK](https://www.7-zip.org/sdk.html) records the
November 6, 2026 release 26.06 and earlier ARM64/RISC-V filter additions.
The [XZ BCJ API](https://tukaani.org/xz/liblzma-api/bcj_8h.html) explains
the reversible architecture-specific offset and alignment requirements.
Use the already pinned SDK and actual complete CPU payloads to investigate
whole-block and section-local branch filtering of genuine benign
Windows executables, with independently checked inverses. Freeze held-out
binary, text, numeric and opaque controls; compare actual current native
portfolio and pinned Zstd frames at matched settings. Admit an explicit
candidate only for complete measured savings and bounded decode work,
not a general filter or default policy change. No GPU qualification or
new runtime dependency is implied.

All four primary research pages for the next round (including the
[LoopDelta author publication](https://mingzhe-zhang.github.io/publications/tos2025))
were read through the repository's Crawl4AI tool. LoopDelta motivates
bounded earlier-history locality and read-aware reference selection;
its backup-system results do not establish FlitzZip archive performance.

### Bounded layout and historical base selection

Huang et al., [Similarity-Aware Client-Side Reordering](https://arxiv.org/abs/2611.22847v1)
(November 17, 2026 preprint), describe grouping similar blocks within
bounded compression windows and periodically selecting layouts with
small actual samples. Their SkyFS/OpenZFS measurements report up to
42.9% less physical storage than the logical-order baseline, not a
complete archive comparison. Native history already separates logical
member identity from slab offsets, so investigate a bounded alternative
literal order (extension/directory class or lightweight content affinity).
Compare complete version-18 images using the existing path-major order,
identical prefix units, both slab limits and exact independent recovery.
No new wire fields or universal gain are assumed.

Li et al., [Cross-Backup First](https://doi.org/10.3390/electronics15204712)
(October 14, 2026, *Electronics* 15(20), 4712), prioritize prior-version
base chunks over same-backup matches in a deduplicated backup system.
Their 1.87× upper-end ratio improvement is relative to their own
Destor pipeline, not FlitzZip or standalone Zstd. Investigate a small
bounded earlier-original shortlist for renamed members and paths
previously bound to exact aliases. Preserve current actual frame
comparison, earlier-epoch order and depth-two recovery limit. Use
renamed and non-renamed real and opaque histories separately; do not
increase ordinary work or change existing profile output without
complete measured evidence.

Du et al., [STC: Reversible Digit-Context Decomposition](https://arxiv.org/abs/2606.03570v3)
(June 15, 2026 revision), report a 2,629,561-byte reduction on enwik9
relative to their own unsplit BWT component coder. This independently
motivates testing bounded literal BWT candidates and typed side lanes;
it does not establish comparative archive results. The current native
typed decimal transformations are independent implementations. Start
with the existing pinned codec dependencies and exact complete images;
keep all losses and do not add another dependency solely for one corpus.

The SkyFS paper and STC abstract were retrieved through Crawl4AI on
December 6. The MDPI primary text was available through web search,
but its direct Crawl4AI request returned Access Denied; no attempt was
made to circumvent that restriction.

### Additional versioned-archive peer

The [original ZPAQ documentation](https://mattmahoney.net/dc/zpaqdoc.html)
describes fragment deduplication and journaled versions. The maintained
[Zpaqfranz 66.1 release](https://github.com/fcorbelli/zpaqfranz/releases/tag/66.1)
was published December 2, 2026. GitHub's release metadata identifies its
standard Win64 executable as 9,610,240 bytes, SHA-256
`773188182970c438b8f1bf9d70875117788c315ebd48c6032a95579463dfc850`.
The November 20 upstream [LDM change](https://github.com/meta/zstd/pull/5010)
and November 28–30 [version discussion](https://github.com/meta/zstd/issues/5061)
explain why long-distance matching can produce different bytes in 1.6.0.
Upstream confirms determinism for the same version and parameters,
not across releases, and continued frame compatibility. The measured
examples include both slight size improvements and losses. Do not
transfer these effects to bounded native frames without actual evidence.

The release notes describe its Zstd 1.6.0 update and long-window
`-m8l` (default) and `-m86l` configurations, as well as traditional
`-m1` through `-m5`. This is a relevant stronger functional peer for
history archives, not code to copy. The exact published asset has
now been acquired and verified in the comparator workspace. All 20
actual complete direct-root archives, its default and stronger
Zstd-backed configurations plus traditional methods, pass the
complete test and exact full/two-selected readback.
[Actual peer evidence](development/versioned-member-research.md#stronger-versioned-archive-peer). If comparing incremental journal versions, charge
all bytes and recover every version separately. Keep unfavorable results
and defer high-effort resource-bound lanes to the reference machine.
The original author manual, current release notes and both upstream
Zstd discussion pages were retrieved through Crawl4AI on December 6.

## Access And Evidence Limits

PCMag and TechPowerUp returned `Blocked by robots.txt` through the text reader.
The ordinary-browser PCMag attempt additionally returned an explicit tool
access denial. Firecrawl returned HTTP 402 for insufficient account credits.
These are distinct failures; none proves that PCMag used browser fingerprint
detection. No workaround, stealth browser or paid service was used.
FCBench's NSF mirror timed out and the VLDB PDF reader returned an internal
error; the author's arXiv v2 full text was accessible and reviewed instead.

Image search located publisher chart pages, but preview labels are not raw
data or redistribution permission. We link the primary pages and publish only
our own results. Do not claim a PCMag-specific protocol or infer a procedure
from an inaccessible article.

For browser tooling, [Playwright](https://playwright.dev/docs/intro) already
provides ordinary Windows browser automation. An additional agent framework
adds dependencies without solving an explicit access restriction.
[Browser Use](https://github.com/browser-use/browser-use) distinguishes its
free MIT library from separately charged inference/cloud services.
[SearXNG](https://docs.searxng.org/admin/searx.limiter.html) is self-hostable,
but its own documentation describes rate limits and upstream blocking; it is
not an unlimited-access guarantee. No new browser stack is installed here.

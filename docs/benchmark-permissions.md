# Benchmark Permissions And Tool Selection

Reviewed **1 October 2026**, with public-corpus and standalone-tool addenda through **5 December 2026**.
This is an evidence-backed engineering review,
not a legal opinion or a claim that all repository licensing is settled.
Execution, publication of our own numeric measurements, redistribution of
software/data, and copying third-party artwork are separate decisions.

## Active Selection

Use **7-Zip** for the mainstream ZIP/7z application baseline, **Zstd** for
Zstandard CLI comparisons, **Bandizip Standard** as the free commercial ZIP
alternative, **PeaZip** as an additional open-source application, and
**Hyperfine** as an independent timing cross-check. These
are established alternatives, not an asserted popularity ranking. Bandizip
is license-eligible, but its application adapter and edition proof must pass
before it joins a measured series. PeaZip also needs an application-level
adapter, not a renamed 7-Zip backend invocation. Eligibility is not a
measured result. No paid subscription, evaluation period or trial is required
by this selection.

Use **lzbench only for explicitly selected LZ4 and Zstd codec context**. Its
[harness license](https://github.com/inikep/lzbench/blob/v2.4/LICENSE) does not
cover every integrated codec. The selected libraries have their own
[LZ4](https://github.com/inikep/lzbench/blob/v2.4/lz/lz4/lib/LICENSE) and
[Zstd](https://github.com/inikep/lzbench/blob/v2.4/lz/zstd/LICENSE) notices.
It cannot substitute for FlitzZip application or GPU measurements.

| Candidate | Execution / original numeric results | Decision and source |
| --- | --- | --- |
| 7-Zip 26.06 | Eligible with original notices | [LGPL/BSD/component terms](https://www.7-zip.org/license.txt); no RAR algorithm recreation. |
| Zstd 1.6.0 | Eligible with original notices | [BSD option](https://github.com/facebook/zstd/blob/v1.6.0/LICENSE); no implied endorsement. |
| Bandizip 7.46 Standard | Eligible after verifying the edition | Controlling [Korean EULA](https://kr.bandisoft.com/bandizip/eula/eula.kr.pdf), sections 1(4), 2 and 11(4); commercial Standard use is permitted. No benchmark restriction was found. No software/manual/artwork redistribution is authorized here. |
| Hyperfine 1.20.0 | Historical pinned Neutron timing scope | [MIT option](https://github.com/sharkdp/hyperfine/blob/v1.20.0/LICENSE-MIT); review dates apply independently. |
| Hyperfine 2.0.0 | Windows x64 and Linux x64 diagnostic timing | [MIT option](https://github.com/sharkdp/hyperfine/blob/v2.0.0/LICENSE-MIT); retain supplied notices, do not bundle the tool. |
| lzbench 2.4 | Eligible, reviewed modules only | GPL harness plus separate codec terms; no all-codec preset. |
| PeaZip 11.3.0 | Eligible, official package and ZIP/7z scope | [Official terms](https://peazip.github.io/peazip-tos-privacy.html) explicitly permit free professional and commercial use; retain [LGPL and component notices](https://github.com/peazip/PeaZip/blob/sources/LICENSE). No separately installed proprietary RAR/ACE plugins. |
| NanaZip 7.0.1843.0 | Not in the active selection | [Multi-license policy](https://github.com/M2Team/NanaZip/blob/main/License.md) needs package-level review; use PeaZip instead for this round. Do not treat MIT as covering every component or its CC-BY-ND icons. |
| WinRAR 7.23 | Excluded from the free-tool plan | [EULA](https://www.rarlab.com/license.htm) has a 40-day trial and paid entitlement requirements; host entitlement is unverified. Use the eligible alternatives instead, without asking the maintainer to purchase rights. |
| WinZip | Excluded; use 7-Zip or Bandizip instead | Current [Corel General Terms](https://www.corel.com/en/eula/), License Restrictions (l), restrict benchmark execution/disclosure. An overriding agreement has not been established. |

Exclusion names remain here to explain the decision, not in active result
series. Factual research links do not copy a vendor chart, logo or screenshot
and do not imply endorsement. Do not erase historical evidence or rewrite
measured results to conceal an exclusion.

Versions above were checked against official stable release endpoints on the
review date. Before a final series, `tools/benchmark_comparators.py` must check
the installed executable against the live stable release and the reviewed
permission scope. A new release does not inherit clearance automatically.
Beta builds, paid editions and new codec modules need separate review.

## December 5 standalone comparison and diagnostic additions

The current standalone Zstd 1.6.0 and 7-Zip 26.06 comparison scope was
reviewed on December 5. Separately scoped diagnostic entries admit native
Linux and Windows x64 Hyperfine 2.0.0, Microsoft DiskSpd 2.3 and the locally
compiled fio 3.43. Zstd uses the BSD-3-Clause license option; Hyperfine uses MIT.
DiskSpd's package EULA permits program design, development and testing,
with software redistribution prohibited. The fio source is GPL-2.0 and
the local executable is pinned to the actual build, not a publisher
binary. Storage runs use only owned RAM-backed files. Read the associated
notices and retain exact source and executable receipts. No comparator
binaries are shipped.

Use `tools\bootstrap_comparison_tools.ps1 -Tool CurrentZstd` for the standalone
Zstd 1.6.0 CLI, or `-Tool CurrentHyperfine` for the Hyperfine 2.0.0 diagnostic
alone. `-Tool CurrentComparators` still provisions both, Zstd first. Add
`-Offline` for verified local installations or cached assets only. Provisioning
does not grant permission to run a tool or publish a result. The default
compatibility readers, product Zstd DLL and pinned Neutron/Hyperfine 1.20.0
workflow are unchanged. Older benchmark records remain historical evidence.
Review any future version and its platform-specific package before changing
the pins. [Results and evidence](development/competitive-performance.md#december-5-cpu-application-and-storage-diagnostics).

The separate Zstd 1.6.0 library diagnostic permits local, in-process
codec/checksum comparison with the unmodified Win64 DLL in the exact
reviewed release ZIP. Retain the supplied BSD-3-Clause option and
notice, verify the DLL SHA-256, and keep its process-local identity
separate from the pinned FlitzZip product runtime. It is not a runtime
upgrade or permission to redistribute the comparator.

The separate OpenZL v0.3.0 Win64 demo CLI is eligible for local
structure-aware diagnostic comparisons under its [exact tagged BSD-3-Clause
license](https://github.com/meta/openzl/blob/v0.3.0/LICENSE), reviewed
December 5, 2026. The official release asset digest, strict profile
commands, exact readbacks, adverse controls and results are in the
[literal column research record](development/literal-column-research.md).
Keep the original notice locally. This is not a managed product runtime,
permission to ship a comparator or a guarantee of peer format stability.

The separate PPMd raw-frame readback study uses the unmodified installed
libarchive 3.7.4 library under its BSD-2-Clause and component notices,
not as a peer timing lane or shipped runtime. The exact local package
copyright and [upstream license](https://github.com/libarchive/libarchive/blob/v3.7.4/COPYING)
are retained. Its diagnostic-only executable/library identity is pinned
in the permission catalog; redistribution remains held.

## Corpora And Published Material

- **Bike Sharing: eligible under CC BY 4.0.** Hadi Fanaee-T (2013),
  *Bike Sharing*, UCI Machine Learning Repository,
  [DOI 10.24432/C5W894](https://doi.org/10.24432/C5W894),
  [official dataset and license](https://archive.ics.uci.edu/dataset/275/bike+sharing+dataset).
  The two exact original CSV members are pinned in the
  [literal research manifest](benchmarks/corpora/literal-research-dec05.json).
  Only original measurements, identities and attribution are published.

- **Silesia: excluded from new runs and headline publication.** The
  [author page](https://sun.aei.polsl.pl/~sdeor/index.php?page=silesia) supplies
  provenance and research context, not a blanket license for all components.
  Source software, documents and medical imagery have different rights.
  Existing numeric records remain historical audit evidence; no corpus
  payload is tracked. Do not infer commercial or redistribution permission.
  Replace this corpus rather than depending on future permission requests.
- **HIGGS: eligible candidate under CC-BY-4.0.** Attribute Daniel Whiteson,
  *HIGGS* (2014), UCI Machine Learning Repository,
  [DOI 10.24432/C5V312](https://doi.org/10.24432/C5V312), and link the
  [license](https://creativecommons.org/licenses/by/4.0/). Document splits and
  transformations. The [official UCI description](https://archive.ics.uci.edu/dataset/280/higgs)
  states that these data come from Monte Carlo simulations. They are an
  authentic published numeric dataset, not empirical detector observations or
  a representative mixed-file replacement by themselves. No HIGGS payload has
  been downloaded or benchmarked in this development round.
- **Household power: eligible empirical numeric workload under CC-BY-4.0.**
  The [source and acquisition contract](benchmarks/corpora.md) records the
  official dataset, attribution, exact container/member pins and three
  disjoint complete-row excerpts. This supplies real measurements without
  treating one time series as a mixed-file workload. Payloads are not shipped.
- **Beijing Multi-Site Air Quality: eligible independent measurement
  holdout under CC BY 4.0**, reviewed December 5, 2026. Attribute Song
  Chen (2017), [DOI 10.24432/C5RK5G](https://doi.org/10.24432/C5RK5G),
  and [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  The [official UCI dataset](https://archive.ics.uci.edu/dataset/501/beijing+multi+site+air+quality+data)
  provides the twelve original site tables. The separate decimal study
  derives eleven interleaved numeric columns from two named sites; no
  corpus or derived payload is published. Exact input and attribution:
  [decimal research](development/decimal-candidate-research.md#exact-sources-and-independent-holdout).
- **NOAA GLOBE C10G and ERSST v5: eligible for local numeric research and
  original measurements**, reviewed December 5, 2026. GLOBE's unrestricted
  C10G tile is from the [NOAA download](https://www.ngdc.noaa.gov/mgg/topo/gltiles.html);
  [metadata](https://www.ncei.noaa.gov/access/metadata/landing-page/bin/iso?id=gov.noaa.ngdc.mgg.dem%3A280)
  describes public-domain NOAA production and attribution. Do not use the
  restricted alternate tile. [ERSST metadata](https://www.ncei.noaa.gov/access/metadata/landing-page/bin/iso?id=gov.noaa.ncdc%3AC00927)
  specifies the NOAA citation and associated paper, with no restriction on
  the local numerical study. Original files and derived arrays are not
  published or shipped; exact subset and attribution are in the
  [numeric research record](development/cpu-candidate-research.md#real-inputs-and-controls).
  The optional local preparation/diagnostic used system netCDF, NumPy 2.3.5
  (BSD) and python-zstandard 0.25.0 (BSD-3-Clause), with local notices;
  no dependency or comparator binary is added to the product.
- **BIDMC 1.0.0 public waveform bytes: eligible for local compression
  evaluation and original numeric measurements**, reviewed December 5,
  2026. The [publisher's data page](https://physionet.org/content/bidmc/1.0.0/)
  admits public access under [ODC-BY 1.0](https://physionet.org/content/bidmc/view-license/1.0.0/).
  The scope is only the 53 original public waveform `.dat` members and
  their publisher SHA-256 manifest, never patient metadata or other
  constituents. Attribute Pimentel, Johnson, Charlton and Clifton,
  [DOI 10.13026/C2208R](https://doi.org/10.13026/C2208R), the
  [original paper](https://doi.org/10.1109/TBME.2016.2613124) and
  [PhysioNet](https://doi.org/10.1038/s44360-026-00096-z).
  Only bounded inert-byte roundtrips in RAM and compression observations
  are admitted; no medical analysis, interpretation, reidentification,
  payload sharing or redistribution.
  [Independent lag/channel plan](development/lag-channel-research.md).
- **Canterbury: eligible for local lossless evaluation and original measurements,**
  re-reviewed December 5, 2026. The publisher's
  [purpose and descriptions](https://corpus.canterbury.ac.nz/purpose.html)
  invite algorithm testing and explicitly distinguish this historical
  corpus from comprehensive production-system comparisons.
  Preserve its complete fixed corpus and attribution. The
  [source and acquisition contract](neutron-public-corpus-benchmark.md)
  records original members, hashes and the RAM-only transport. Payload
  redistribution remains held; the measured study does not distribute files.
- **Govdocs1 Thread 0: eligible for inert-byte local research and original measurements.**
  Attribute Garfinkel, Farrell, Roussev and Dinolt, *Bringing Science to Digital
  Forensics with Standardized Forensic Corpora*, DFRWS 2009. The publisher's
  [terms](https://digitalcorpora.org/about-digitalcorpora/terms-of-use/) retain
  exceptions for separately copyrighted constituents. The
  [991-file study](neutron-public-corpus-benchmark.md) uses original RAM bytes
  without execution, rendering or payload publication. Corpus redistribution
  remains held; no universal CC0 claim is made.
- **Other corpora: unreviewed.** Public download access, a benchmark-tool
  license, or another reviewer's use does not license a dataset. Verify every
  constituent before use; do not copy review-site archives or media.
- Publish our own raw numeric measurements and deterministic charts. Link
  methodology sources rather than reproducing their charts, article text or
  screenshots. Generated design studies are not measurements. Asset rights
  and provenance must also be recorded before publishing a generated image.

## 7-Zip Comparator Installation

The 26.06 `7zr.exe` and `7z2606-extra.7z` came from the official GitHub release.
Their complete downloads matched the publisher's release-asset SHA-256 fields.
The extracted `7za.exe`, `7za.dll` and `7zxa.dll` were independently hashed;
the exact values in `tools/benchmark_permissions.json` and the installer pins
match those bytes. An isolated fresh installation passed the binary identity
check, displayed the 26.06 version, and matched the official stable-release API.
The bundled `License.txt` permits commercial execution; the comparator is kept
outside release packages. The three digest reports in that manifest identify
public binary integrity metadata, not credentials. The bootstrapper installs and
verifies the original `License.txt` beside the `x64` binary directory before
publishing the complete tool directory. Existing installations require both
binary and notice hashes to match. A changed binary or manifest expires this
review without changing scanner output or scope. Version and installation checks
do not establish compression effectiveness or performance.

The independent Zstandard comparator likewise retains its pinned BSD license.
An older cache containing exactly the verified standalone executable receives
that missing notice from the checked-in upstream text. Unknown layouts, changed
executables and existing changed notices fail admission; the migration never
overwrites or removes those files. Both fresh and cached installs remain under
the repository's ignored tool directory, outside product release packages.

## Enforcement And Remaining Release Work

`tools/benchmark_permissions.json` records action-specific decisions, exact
reviewed software versions, edition/module limits, sources, and conditions.
An updated subject carries its own review date; other subjects keep the
catalog date and expire independently rather than inheriting an unreviewed
renewal.
`require_permission` fails closed on an unknown subject, hold, restriction,
expired review, changed version, or unreviewed scope. The comparison runner
checks execution rights before version probes or timed product commands.
This prevents an accidental run; it is not an automatic legal clearance
service. Final publication also needs a separate result/asset review.

Comparator binaries and corpus payloads are not release assets. Current
runtime notices are packaged verbatim under `licenses/` and checked against
their source texts. That check is **not sufficient** to satisfy copyleft
source/relinking obligations. In particular, corresponding wimlib source
delivery and rebuild evidence, plus the complete runtime/tool/asset inventory,
must be resolved before release. The upstream wimlib source archive and the
adapted development-tool notice are now present; final source publication
and rebuild gates remain unverified. A root license or GitHub license classifier
does not establish rights for every file or dependency.

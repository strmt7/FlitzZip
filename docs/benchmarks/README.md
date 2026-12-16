# Benchmark Evidence

The [Neutron public-corpus report](../neutron-public-corpus-benchmark.md) contains
current size evidence and its qualification limits. The
[native suite](../compression-level-and-benchmark-suite.md) defines numeric-level
CPU/HIP measurements. [Comparison methodology](../comparative-benchmark-methodology.md)
defines equal settings, complete container bytes, correctness and uncertainty.
See the [proposed single-file comparison](whole-file-comparison.md).

## Published Records

| Record | Scope |
| --- | --- |
| [Neutron Canterbury](data/neutron-canterbury.json) | Eleven complete original files, three actual HIP repetitions, 1 MiB blocks |
| [Neutron Pythia14M](data/neutron-pythia14m.json) | One complete trained checkpoint, three actual HIP repetitions, 1 MiB blocks |
| [Neutron Govdocs1](data/neutron-govdocs1.json) | All 991 original thread0 files, one complete actual HIP pass, 1 MiB blocks |
| [Canterbury standard formats](data/canterbury-standard-reference.json) | Fixed independent ZIP, gzip, bzip2 and XZ size references with RAM readback |
| [Pythia14M standard formats](data/pythia-standard-reference.json) | Fixed complete-checkpoint size references with RAM readback |
| [Native CPU peer development](cpu-native-peer-dec05.json) | Full Canterbury 154 sizes and 216 repeated native/Zstd application outcomes, exact readback |
| [Native CPU density development](cpu-native-density-dec05.json) | 36 exact dual-profile sizes, 66 integration-candidate, 36 final routing and 40 portfolio recheck outcomes |
| [Native CPU lag/channel development](cpu-native-lag16-dec05.json) | All 53 fixed waveform and 49 earlier control archive outcomes, eight actual repeated peer comparisons and the 24 complete-folder outcomes |
| [Native CPU decimal inverse development](cpu-native-decimal-inverse-dec05.json) | 76 paired exact inverse cases, 180 native readback outcomes and ten complete folder runs |
| [Bounded CPU grouped-member development](cpu-grouped-member-dec06.json) | Six cohorts, 270 indexed lab images, 162 actual application outcomes and 36 complete grouped native scratch images |
| [Native CPU packed-density development](cpu-native-packed-dec06.json) | Six independently restored native trees, 90 matched peer outcomes, 36 rejected workspace trials, 72 + 56 folder regression outcomes and exact prior-profile replays |
| [CPU compact-index research](cpu-compact-index-dec06.json) | Nine cohorts, 72 exact plain and 72 exact lane scratch images, 42 new actual complete long-window/ordinary peer workflows |
| [Native CPU compact-index development](cpu-native-compact-index-dec06.json) | Eighteen exact actual archives, 108 matched option outcomes, 72 + 42 prior folder controls, exact native and research replays |
| [Native packed/compact numeric effort](cpu-native-packed-effort-dec06.json) | Eighteen exact lower-effort archives and 54 alternating verified-create outcomes on all nine frozen folders |
| [Bounded versioned-member CPU research](cpu-versioned-member-dec06.json) | Four complete histories, 32 exact prefix images and compact recipes, 56 actual peer archives, 44 exact actual packed-base hybrid images |
| [Native CPU prefix foundation](cpu-native-prefix-foundation-dec06.json) | 298 actual changed-member pairs, 596 independently exact native frames, nine exact prior folders and 70/120 profile controls |
| [Direct CPU history reader](cpu-native-history-reader-dec06.json) | Raw/compressed independent version-18 fixtures, 17 focused tests, nine byte-exact prior folders and 70 exact native standard controls |
| [Direct CPU history writer](cpu-native-history-writer-dec06.json) | 56 actual source-matched workflows, four additional Zstd patch peers, six independently exact version-18 archives, nine unchanged folders and 70/120 prior-profile controls |
| [Exact history incumbent cutoff](cpu-native-history-cutoff-dec06.json) | 37 archive-identical actual runs, eight full/selected controls, 25.63–50.26% less real-history 4 MiB creation time, nine prior folders and 70/120 earlier profile controls |
| [Native history candidate policy research](cpu-native-history-policy-dec06.json) | 48 complete policy trials, 36 independently exact formed archives, 12 opaque no-candidate results, eight exact product density archives, nine folders and 70/120 controls |
| [Native practical history product](cpu-native-history-practical-dec06.json) | 48 complete exact history/incumbent workflows, eight unchanged density products, nine folders and 70/120 ordinary profile controls |
| [Native staged restore publication](cpu-native-staged-restore-dec06.json) | 98 baseline, 196 matched and 30 repeated direct restore workflows, eight density archives, nine folders and 70/120 ordinary control runs, exact output |
| [Native staged long-path correction](cpu-native-staged-long-path-dec06.json) | Hosted Windows failure correction, four extended private-member readbacks, three matched-digest CLI and 21 frozen staged restore outcomes |
| [Direct final quarantine merge](cpu-direct-quarantine-merge-dec06.json) | 196 native, 56 ZIP/TAR.ZST/7z and 50 repeated direct restores, eight density archives, nine folders and 70/120 ordinary controls |
| [Native history Zpaqfranz peer](cpu-native-history-zpaqfranz-peer-dec06.json) | 20 complete exact current-release journaled archive workflows, five methods, all four frozen histories and prior native/Zstd/7z comparisons |
| [Native history hybrid policy research](cpu-native-history-hybrid-policy-dec06.json) | 64 actual existing codec policy trials, 48 independently exact formed archives, 16 opaque no-candidate results, both prior baseline hashes and six exact numeric-effort lanes |
| [Native history PPMd trial policy](cpu-native-history-ppmd-policy-dec06.json) | 64 order-policy and 24 numeric-policy workflows, 66 independently exact formed archives, 22 opaque no-candidate outcomes, 8 density/9 folder and 70/120 controls |

Neutron records preserve source, binary, corpus and tool identities, every
observation and actual completion time. Payloads remain in RAM. Comparative
timing remains unqualified. Standard-format records retain their original
measurement identities; they are comparisons, not new runs of current source.

The native CPU peer receipt is a separate December 5 development-host
record, not physical Windows or HIP qualification. It preserves exact
source and archive identities and the three verified-create, verify
and restore wall samples for every measured lane. See the
[complete small-corpus size results](../development/alternate-ordinary-codec-research.md#complete-fixed-canterbury-holdout)
and [practical native peer comparison](../development/structured-profile-promotion.md#actual-native-practical-profile-peer-comparison).

The Govdocs1 record covers the version-eleven context implementation and binds
its comparison to the earlier complete pruning study. Nine files improve in
size and none regresses; the aggregate reduction is only 6,060 bytes.
Superseded studies, abandoned runs and chronological narratives are recoverable
from Git history and the local material archive, rather than published as
current evidence. Follow the operating guide's
[evidence lifecycle](../agent-operating-guide.md#engineering-quality-baseline)
when replacing a record; do not change dates or measurements to imply freshness.

## Graphs And Regression Fixtures

Current guides use the measured size tables above. Superseded quantitative
graphs have been retired from product documentation. Mermaid diagrams describe
behavior and security flow; design-reference images describe UI concepts.

The [fixture directory](data/fixtures) retains historical record
formats required by renderer and scanner-policy regression tests, including
paired and GPU-only effort records with a nonmonotonic size observation. The
[expected native SVG](../../resources/benchmarks/fixtures/native-v1.svg) is a
golden test output, not a current performance chart. Their original dates,
source identities, actual tool-version strings and measurements remain intact.
Product display labels and passive schema keys use the current names. The native
receipt fixture remains byte-identical because its digests cover the original
recipe and artifact names; it is read through the explicit historical schema.
These passive fixtures stay
within normal repository scanning and never authorize another corpus run.

The graph workflow still runs every renderer's validation tests, including
byte-identical legacy regeneration, finite geometry, observed range endpoints,
perpendicular caps, zero-width ranges and data-to-figure consistency. Whiskers
denote the stated observed range; they are not standard errors or confidence
intervals. The shared SVG template is not a measured figure.

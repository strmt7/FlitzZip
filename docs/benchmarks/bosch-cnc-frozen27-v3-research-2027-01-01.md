# Frozen CNC HDF5 size evaluation (research, 2027-01-01)

Status: private CPU codec research, not a released FlitzZip feature or an official benchmark score.

## Source and fixed cohort

The inputs are original raw HDF5 files published by Bosch Research in
[boschresearch/CNC_Machining, commit d60581d6a3ab6015dcc5488c3d76112bb8e1bcb1](https://github.com/boschresearch/CNC_Machining/tree/d60581d6a3ab6015dcc5488c3d76112bb8e1bcb1).
The publisher identifies the data files as [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
The dataset is also catalogued at the
[UCI Machine Learning Repository](https://archive.ics.uci.edu/dataset/752/bosch%2Bcnc%2Bmachining%2Bdataset).
Attribution: M.-A. Tnani, M. Feil and K. Diepold (2022), *Smart Data Collection
System for Brownfield CNC Milling Machines: A New Benchmark Dataset for
Data-Driven Machine Monitoring*, Procedia CIRP 107, pp. 131–136,
[DOI 10.1016/j.procir.2022.04.022](https://doi.org/10.1016/j.procir.2022.04.022).

Before input acquisition or measurement, a fixed path-only sample was selected
from the immutable registry of 1,702 data files (952,229,265 bytes). For each
nonempty machine × actual filename year-month × health stratum, choose the
minimum SHA-256 rank of the UTF-8 bytes
flitz-bosch-cnc-raw-hdf5-holdout-R0, a NUL byte, and the exact repository path;
break a hash tie by lexical path. This selects 27 files totaling 13,207,598
bytes from three machines and 12 distinct process labels. Nine of the 36
possible machine/month/health strata are absent. This is a fixed held-out
sample, not a census of all files or processes. No contents or sizes determined
the rank. All selected files were included; neither data nor supplier code is
redistributed here.

## Method and result

The private V2 incumbent and V3 experimental entropy offer were compared using
the same input bytes, fixed 64 KiB pages and complete serialized archive
length, including headers and index. V3 must restore and verify the incumbent,
charge every selected entropy body and retain V2 verbatim on equal complete
cost. Each file had eight directed operations: V2 and V3 writer and cold full
restore under strict CPU and independently built ASan/UBSan CPU modes.
All 216 operations completed successfully; all four cold restores per file
matched the complete original bytes and selected-member/page SHA-256 checks.
Strict and sanitizer complete frames matched per arm.

| Fixed cohort | Raw bytes | Complete V2 bytes | Complete V3 bytes | Bytes saved by V3 | V3 wins / exact ties / regressions |
| --- | ---: | ---: | ---: | ---: | ---: |
| All 27 files | 13,207,598 | 12,911,532 | 12,905,293 | 6,239 | 16 / 11 / 0 |

The exact marginal reduction is 6,239 / 12,911,532 (about 0.0483% of V2's
complete archive size). V3 is about 2.2889% smaller than the original bytes
in this cohort. The 213 page positions had 2,556 fixed entropy offers, no fill
selections and 58 selected rANS chunks. Every selected offer was the
identity-transform, zero-context option; no tested delta/lane transform or
two-bit context option won the complete-cost selection.

The machine groups had 9, 10 and 8 files, with savings of 1,438, 2,525 and
2,276 bytes respectively. These are descriptive strata of the same frozen
sample, not independent benchmark results.

## Interpretation and limitations

The marginal difference is small and does not justify choosing this
experimental V3 as a product default. HDF5 filter and stored-chunk layout were
not interpreted; no inference is made that the files were already compressed
or about which internal data structures caused the observed choices. A fixed
page-local static model cannot by itself establish cross-page or higher-order
compression benefits. This sample remains held out; it will not be used to
select or tune the next candidate.

There are no throughput, random-access I/O, native Windows, physical GPU,
Store/release, corpus-wide, comparator-superiority or official reviewer-score
claims. The result is a fixed private research comparison with an independent
scalar/custody check; this document does not publish the private benchmark
harness or any dataset bodies.

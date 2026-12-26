# Original integer ranker and exact bound-cache study

This is an isolated research program, not a shipping codec or an application dependency.
It retains the existing original rANS reference encoder and stock decoder as independent
interfaces; it neither changes the production format nor adds a learned decoder.
The candidate ranker orders all 18 fixed encoder profiles. Only an independently
computed serialization lower bound may reject a candidate. The selected frame must
be byte-identical to exhaustive search, including earlier-ordinal ties and raw fallback.

The model has 266 signed integer parameters (12 inputs, eight hidden ReLU units,
18 scores). Offline training uses the Python standard library. Inference is integer-only.
No external model, natural corpus, user data or GPU is used. Conformance uses the existing
reference encoder and existing independent production decoder with buffer canaries.

## Cohorts

Each original cohort contains 24 synthetic blocks per family, six each at 512, 1024,
2048 and 4096 bytes. Families 0–5 are training (144), 6–7 validation (48), 8–11
locked initial testing (96). The model is selected only on validation, frozen at epoch 74
of 180, and never fitted or selected on a test family. The 96 transfer cases in families
12–15 are separately generated and unfit. All four transfer arms use the same frozen
model and exact candidate slate. The transfer evaluation cycles the order of the four
arms over 12 rounds for each block. Families 16–19 form a third, independently
specified 96-block cohort that is also excluded from fitting and epoch selection.
The literal stock comparison evaluates four arms on that third cohort.

## Reproduce

From the repository root, build this standalone study in an empty build directory
using a C++20 compiler and the two existing first-party rANS source interfaces.
For example, on a host with GCC, with `build-ranker` a new private build directory:

```sh
mkdir build-ranker
c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 \
  -I src -I tools/research/original_codec_reference \
  tools/research/original_ranker/ranker_stock_compare.cpp src/core/rans_block.cpp \
  -o build-ranker/ranker
build-ranker/ranker model-controls
build-ranker/ranker corpus > build-ranker/train_validation.csv
python3 tools/research/original_ranker/train_ranker.py --check-corpus build-ranker/train_validation.csv
python3 tools/research/original_ranker/train_ranker.py build-ranker/train_validation.csv build-ranker/model.txt
cmp build-ranker/model.txt tools/research/original_ranker/frozen_model.txt
build-ranker/ranker eval tools/research/original_ranker/frozen_model.txt
build-ranker/ranker transfer tools/research/original_ranker/frozen_model.txt
build-ranker/ranker stock
```

The program's bounded `corpus` mode writes training and validation rows only;
`model-controls` exercises valid and hostile model-text controls. The trainer
checks corpus structure and can regenerate its model. Compare a regenerated model
with the separately supplied frozen model before using `eval` or `transfer`.
Never replace the frozen model based on held-out results. The `stock` mode does
not consume a model; it compares the literal existing reference `encode_best`
with three canonical, model-free study variants. No product build link is added.

## Observed results

GCC 14.2.0, single isolated Linux cloud host, December 25, 2026. Both strict and
ASan/UBSan builds passed; LeakSanitizer was disabled. Times are exploratory,
not a hardware or product benchmark.

| Initial locked test | Canonical order | Frozen ranker order |
|---|---:|---:|
| Complete frames (bytes) | 128,532 | 128,532 |
| Encoder calls | 1,130 | 1,127 |
| Winner updates | 271 | 112 |

The input plus private frame headers was 185,568 bytes across 96 blocks.
All 288 original-cohort cases restored byte-for-byte; the ranker did not provide
a speed advantage. The original model and training data were retained unchanged.

| Independent transfer, 96 blocks | Canonical uncached | Ranker uncached | Canonical cached | Ranker cached |
|---|---:|---:|---:|---:|
| Complete frames (bytes) | 154,841 | 154,841 | 154,841 | 154,841 |
| Encoder calls (one pass) | 1,192 | 1,222 | 1,192 | 1,222 |
| Lower-bound calls (one pass) | 1,728 | 1,728 | 864 | 864 |
| Winner updates (one pass) | 163 | 233 | 163 | 233 |
| Aggregate search time, 12 rounds (ms) | 375.49 | 411.91 | 349.56 | 383.36 |

All 4,608 timed complete-frame results per build restored byte-for-byte.
Both precision profiles share the same exact lower-bound geometry under a
compile-time checked map. Search-local caching halved bound evaluations without
changing any encoder decision; canonical cached search took 6.91% less
aggregate time than canonical uncached search. Cached ranker search took 9.67%
more time than cached canonical search, losing all 12 rounds. The uncached and
cached arms share the same study search scaffolding; the older implementation
is independently checked outside timed sections. The model is not selected for
integration. Cache-only optimization merits further independent measurement.

| Independent literal-stock cohort, 96 blocks | Literal stock | Canonical cached | Prepared canonical | Prepared paired |
|---|---:|---:|---:|---:|
| Complete frames (bytes) | 149,389 | 149,389 | 149,389 | 149,389 |
| Encoder calls (one pass, study variants) | Not instrumented | 1,390 | 1,390 | 1,390 |
| Exact lower-bound refusals (one pass) | Not instrumented | 338 | 338 | 338 |
| Aggregate search time, 12 rounds (ms) | 522.54 | 428.18 | 406.16 | 400.71 |

The literal-stock arm invokes the existing reference function directly. The third
cohort contains 185,568 input-plus-header bytes, 42 compressed winners and 39
cases with tied candidate payload sizes. All 4,608 complete results per build
were byte-identical to exhaustive selection and independently restored; 192
foreign-cache admissions were refused. The cached, prepared-canonical and
prepared-paired variants took 18.06%, 22.27% and 23.32% less aggregate time,
respectively, than literal stock in this one strict-build experiment. Paired
preparation was only 1.34% faster than prepared canonical and won six of twelve
rounds. The maximum named count-row population was 63 for canonical preparation and 16
for paired preparation; neither value measures allocator or process memory.
The results do not justify selecting the learned model or the paired variant as
a default. The independently held strict and sanitizer artifacts were reviewed
without rerunning them. Both passed exact frame and cold-decoder checks.

The exact source published here was subsequently formatted with clang-format 23.1.5
using the repository style, with complete lexical token, ordered comment-word and
include equality and byte-identical idempotence. Fresh strict and ASan/UBSan builds
on December 26 independently retained the same corpus and model-control bytes,
and the same non-timing evaluation, transfer and literal-stock counters. The
recorded timings in the tables above remain the earlier December 25 measurements;
the formatting retest is a correctness comparison, not another speed claim.

These ratios and timings describe this synthetic input only. They are not claims
of improvement over competing compressors, natural inputs, Windows, AMD GPU,
the product, or the user's hardware. The study makes no patent or deployment
qualification claim.

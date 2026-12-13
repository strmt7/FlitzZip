# Neutron star mode public-corpus benchmark

## Current Evidence

These complete original-file studies use RAM-only transport and required-HIP
bytewise readback. The records retain exact source, binary and corpus identities.
They qualify the FlitzZip implementation at commit `e7a6c6c`, including bounded
GPU dictionary batches and wider numerical contexts. Reusing them does not turn
them into measurements of a later revision.

| Corpus | Original files | Input bytes | Complete modeled archive bytes | Evidence |
| --- | ---: | ---: | ---: | --- |
| Canterbury | 11 | 2,810,784 | 723,429 in each of three runs | [Study](benchmarks/data/neutron-canterbury.json) |
| Pythia14M | 1 complete checkpoint | 28,143,920 | 24,162,233 in each of three runs | [Study](benchmarks/data/neutron-pythia14m.json) |
| Govdocs1 thread0 | 991 | 593,182,383 | 331,328,681 in one complete pass | [Study](benchmarks/data/neutron-govdocs1.json) |

All studies use 1 MiB blocks. Canterbury and Pythia14M preserve every original
file's preceding archive size. The complete Govdocs1 pass saves 6,060 bytes
against the earlier pruning study: nine files are smaller, 982 are unchanged
and none is larger. This is a small aggregate improvement, not a dramatic
reduction. All observations have `memory_only=true`, `disk_write_bytes=0`
and `timing_qualified=false`. These studies do not establish a comparative speed
improvement; their Hyperfine and per-phase times remain descriptive.

The Govdocs1 pass includes the complete 175,101,388-byte largest file, with
no member exclusions. It qualifies version-eleven size and byte-exact readback
at the recorded source identity. Size and correctness evidence does not establish
universal GPU stability or compression superiority; subsequent filesystem and
packaging repairs do not make these measurements evidence of later binaries.

## Standard-Format Size Reference

The [complete reference](benchmarks/data/canterbury-standard-reference.json)
uses the same eleven unmodified Canterbury files and counts full independent-file
containers, including headers, directories and padding. Each member was restored
bytewise in RAM. Different algorithms have different windows and search budgets;
numeric effort labels do not imply equal work.

| Complete independent-file containers | Total archive bytes |
| --- | ---: |
| Neutron contexts, 1 MiB blocks | 723,429 |
| Preceding Neutron, 256 KiB blocks | 741,174 |
| ZIP, DEFLATE level 9 | 729,272 |
| TAR, gzip level 9 | 729,330 |
| TAR, bzip2 level 9 | 543,236 |
| TAR, XZ preset 9 with extreme search | 494,376 |
| Uncompressed TAR | 2,887,680 |

The retained 1 MiB Neutron result is slightly smaller than these ZIP and gzip
containers but substantially larger than bzip2 and XZ. The target of dramatically
smaller archives remains unmet on this corpus. This is a size comparison,
not a controlled application-speed or solid whole-corpus archive comparison.

## Workloads

The [Canterbury corpus](https://corpus.canterbury.ac.nz/descriptions/) is a fixed
lossless-compression benchmark of eleven natural files, totaling 2,810,784 bytes.
Use the original university TAR archive and its pinned complete inventory.
Some mirrors normalize text line endings: equal names do not establish equal
benchmark inputs. Arnold and Bell, *A corpus for the evaluation of lossless
compression algorithms*, DCC 1997, describe its selection. Its small size and age
limit production representativeness.

[Govdocs1](https://digitalcorpora.org/corpora/file-corpora/files/) supplies
standardized pilot-study subsets of real documents. The current published
thread0 object contains 991 files, 593,182,383 decoded bytes and a largest file
of 175,101,388 bytes. Run every current member, including that largest file;
do not fabricate the historical nominal count of 1,000. This broad forensic
corpus complements Canterbury and does not establish universal compression
rankings or represent current model checkpoints. Cite Garfinkel, Farrell,
Roussev and Dinolt, *Bringing Science to Digital Forensics with Standardized
Forensic Corpora*, DFRWS 2009.

The publisher warns that some Govdocs1 members contain malware. The controller
handles inert byte sequences exclusively. It never executes or renders members,
extracts them to a filesystem, or changes antivirus settings. Benchmark usage
and original measurements are reviewed in `tools/benchmark_permissions.json`;
payload redistribution remains on hold. The [publisher terms](https://digitalcorpora.org/about-digitalcorpora/terms-of-use/)
retain separately claimed constituent copyrights.

The `Pythia14M` preset selects one actual trained EleutherAI checkpoint,
`model.safetensors`, at immutable artifact revision
`94f7c35d5e9f2e9bac8ca839329f505b4d007d5d`. Its complete 28,143,920 bytes and
SHA-256 are pinned from the official Hugging Face repository API. EleutherAI
licenses Pythia models and copyrightable artifacts under Apache-2.0; the
permission catalog admits local inert-byte compression and original numerical
measurements while retaining the repository's payload-redistribution hold.
This single small model extends workload coverage; it cannot establish
general trained-model effectiveness. Acquisition follows the publisher's
bounded HTTPS delivery inside reviewed `huggingface.co` and `hf.co` domains,
then authenticates the complete artifact before any GPU work. No model
runtime, tensor selection, pickle deserialization or training code is used.

## Existing Tools And RAM Transport

For an **offline controller check**, run this from the repository root with the
reviewed Python interpreter. It uses synthetic RAM slots, not a download, an
installed timer or a native process.

```powershell
python -B -m unittest -v tools.test_neutron_corpus_benchmark.SizeOnlyContracts
```

For **modeled size and bytewise restore**, use one explicit pass after corpus
authorization, current HIP build verification and host admission:

```powershell
python -B -m tools.neutron_corpus_benchmark --corpus Canterbury --size-only
```

This acquires the approved corpus and launches the same RAM feeder once.
It neither provisions nor invokes Hyperfine. Do not combine `--size-only` with
`--runs`. Require normal completion and the final `execution_mode=size_only`,
`size_restore_qualified=true` record. Check each retained native protocol,
source SHA-256 and full validated byte count. The summary separates
`payload_bytes` from `modeled_archive_bytes`: the latter adds the serialized
index and footer for one virtual `memory-benchmark.bin` per input. The worker
does not materialize a physical archive. Native durations are diagnostics:
`study_qualified`, `timing_completed` and `timing_qualified` all stay false.
A partial prefix or failure never qualifies a pass.

For **repetitions**, the default path still requires separate current permission
for the pinned Hyperfine 1.20.0 in addition to corpus authorization. A newer
timer reviewed for a different role cannot satisfy this pin. Missing permission
fails the request; there is no automatic switch to the size-only path.
The adapter feeds the same production `memory-benchmark` engine.
Successful timing-tool diagnostics are retained as text, original Base64 bytes
and SHA-256. Native telemetry still rejects stderr, and all nonzero exits and
bounded-output violations fail. Size qualification requires every expected
observation and unchanged native qualification. A successful tool exit or an
outlier warning cannot establish host isolation; timing remains unqualified.

```powershell
py -3 -B -m tools.neutron_corpus_benchmark --corpus Canterbury --runs 3
py -3 -B -m tools.neutron_corpus_benchmark --corpus Govdocs1Thread0 --runs 1 --file-timeout 3600 --suite-timeout 7200
py -3 -B -m tools.neutron_corpus_benchmark --corpus Pythia14M --runs 1 --file-timeout 3600 --suite-timeout 7200
```

Acquire each published archive once per study, decode with bounded standard
library readers, then retain original files in RAM for every repetition. A
Windows shared-memory exchange carries those bytes to the adapter, using fresh
unpredictable names and the creating token's default object access policy.
No network listener or HTTP request parser exists. Workers receive read-only
source views, check bounded contiguous member extents and authenticate each
input. A Windows mutex serializes complete repetitions; concurrent or abandoned
workers invalidate the study. Fixed-size RAM slots retain native observations,
with gaps, duplicates, excess output and partial runs rejected. Binary stdin carries each
file into the native engine. No corpus, encoded archive, decoded payload or
benchmark journal is written to disk. Python's `-B` disables bytecode-cache
writes. Ordinary executable/module loading and unrelated operating-system I/O
are outside the codec's `disk_write_bytes=0` claim.

The revised CLI source accepts a declared 32-bit source extent and applies physical-memory
admission before loading it; the old fixed 64 MiB corpus ceiling is removed.
The study separately admits simultaneous compressed/decoded corpus residency
and child input copies under half of available RAM with at least two GiB free.
Each member is authenticated by SHA-256 before timing and compared byte-for-byte
after HIP decode. Native chunk, queue and GPU workspace limits remain active.

Validate the current successful HIP receipt when acquiring a whole-study lease
and at study completion. Hold deny-write/delete handles for measured native
outputs, build transaction and corpus/tool definitions. Do not rehash the entire
repository before and after every file. A failed, changed or incomplete study
does not qualify results. Per-process and study deadlines clean up only the
controller's owned process tree; acquisition has a separate finite deadline.
The default per-file deadline remains 300 seconds. A caller may explicitly
select up to 3600 seconds for a slow natural file, while the separate complete
study deadline remains bounded to at most 7200 seconds. This changes process
lifetime admission, not HIP launch size, synchronization, cancellation, memory
admission or compression search. A timeout is a failed study, never permission
to omit, truncate or replace the file.

Failed attempts retain completed observations with `study_qualified=false`.
Those partial totals cannot establish a complete-corpus baseline. Original
timeout and failure reports remain in the local archive and Git; a successful
later study does not explain an earlier failure or establish a GPU speedup.

## Reporting And Limits

Keep the entire stdout stream, including the exact per-file RAM protocols.
A completed repetition study also reports Hyperfine's summary. Each mode
counts one modeled archive per original file, not a multi-entry archive.

Failed studies emit their completed observation prefix with
`study_qualified=false`; partial totals cannot qualify a complete corpus run.

Hyperfine measures adapter, transport and process-start overhead as well as
native work. The native protocol reports its own compression, verification,
extraction and validation phases. Shared-host resource-isolation qualification
is still required for speed claims; the controller explicitly leaves
`timing_qualified=false`. Deterministic sizes and correctness remain useful
without interpreting noisy timing as improvement.

One Govdocs pass establishes coverage and exact sizes. Subsequent repeated
comparisons must preserve the complete workload and preceding-source identities;
do not extrapolate one pass into statistical confidence. Corpora are distinct
workloads: report them separately. No Neutron result belongs in the ordinary
levels 1–9 benchmark series.

The shared-memory API's [Windows lifetime contract](https://docs.python.org/3/library/multiprocessing.shared_memory.html)
deletes mappings after all handles close. The standard library manages that
lifetime; the controller creates no backing payload files. Windows documents
the [default object access policy](https://learn.microsoft.com/en-us/windows/win32/memory/file-mapping-security-and-access-rights)
and [abandoned-mutex semantics](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject).
The exchange is local process coordination, not a boundary against another
process already authorized by the same account's object policy.

Subsequent candidates must compare every original file and retain the prior
winner. Include all metadata costs, byte-exact readback, actual HIP telemetry
and complete workload coverage. Size gains on one model or file type cannot
establish broad effectiveness. Numeric efforts 1–9 remain separate from Neutron.

Earlier rounds, unsuccessful complete-corpus attempts and their original claims
remain in [the benchmark history](https://github.com/strmt7/FlitzZip/blob/37e8bc1f03bfc02aa74b5ed12d8f303126df67b2/docs/history/benchmarks/neutron-public-corpus-rounds.md).
The reported system-freeze cause remains unconfirmed; successful studies do not
establish its resolution.

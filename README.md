<p align="left">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/flitzzip-cover-dark.svg">
    <img src="docs/brand/flitzzip-cover-light.svg" alt="FlitzZip logo" width="760">
  </picture>
</p>

<!-- BEGIN FLITZ BADGES -->
[![License scope: see applicable terms](https://img.shields.io/static/v1?label=License&message=Scope&color=orange&style=flat)](LICENSING.md)
[![Windows checks](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzZip/windows-ci.yml?branch=main&event=push&label=Windows%20checks&style=flat)](https://github.com/strmt7/FlitzZip/actions/workflows/windows-ci.yml)
[![Workflow security](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzZip/flitz-workflow-security.yml?branch=main&label=Workflow%20security&style=flat)](https://github.com/strmt7/FlitzZip/actions/workflows/flitz-workflow-security.yml)
[![Lint](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzZip/lint.yml?branch=main&event=push&label=Lint&style=flat)](https://github.com/strmt7/FlitzZip/actions/workflows/lint.yml)
[![Commits](https://img.shields.io/github/commit-activity/m/strmt7/FlitzZip?label=Commits&style=flat)](https://github.com/strmt7/FlitzZip/commits/main)
<!-- END FLITZ BADGES -->

[README](README.md) · [License](LICENSING.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [Documentation](docs/README.md)

Workflow badges show the latest matching run on `main`, not coverage of every
commit. The Workflow security badge tracks the shared workflow-YAML audit, which
runs for relevant pushes to `main`, weekly, and on demand. It is not a
whole-product scan or a finding-count indicator.

The separate [broader security workflow](https://github.com/strmt7/FlitzZip/actions/workflows/security-code-scanning.yml)
retains its own scanner and CodeQL license eligibility gates.

[Coverage](https://codecov.io/gh/strmt7/FlitzZip) · [Fuzzing](https://github.com/strmt7/FlitzZip/actions/workflows/fuzzing.yml) · [Scorecard](https://github.com/strmt7/FlitzZip/actions/workflows/scorecard.yml) · [Release workflow](https://github.com/strmt7/FlitzZip/actions/workflows/release.yml) · [Dependabot](https://github.com/strmt7/FlitzZip/security/dependabot)

# FlitzZip

A native Windows archive manager with AMD GPU acceleration, a graphical
interface and a command-line tool.

FlitzZip uses its versioned `.flzip` format for CPU and GPU compression and supports
common archive formats through in-process CPU adapters. Archive creation,
extraction and verification share explicit format capabilities and guarded
file publication.

**Prerelease software.** Keep original files and verify archives before relying
on them for long-term storage. See [release readiness](docs/beta-readiness.md)
for qualification scope and known limitations.

## What it does

- Create native FLZIP, ZIP, TAR variants and other compatibility archives. All
  13 writers can read back the private output before replacing an existing file.
- Inspect paths and preview destination conflicts before restoring. Use
  `formats --json` or `identify --json` to see which operations a format supports.
- Restore one exact file from FLZIP, ZIP or supported ZIPX with
  `extract --member`. [Selective restore](docs/cli.md#restore-one-file-from-a-native-archive)
- Opt into additional high-effort ordinary compression for CPU archives with
  `compress --force-cpu --cpu-maximum`. [CPU maximum mode](docs/cli.md#trade-additional-cpu-time-for-smaller-native-archives)
- Opt into reversible structured and interleaved numeric compression with
  `compress --force-cpu --cpu-structured`. [Structured mode](docs/cli.md#compress-structured-data-with-reversible-transforms)
- Select the CPU maximum portfolio including complementary raw LZMA2
  with `compress --force-cpu --cpu-portfolio`. [CPU portfolio](docs/cli.md#select-the-complete-maximum-cpu-portfolio)
- Choose `compress --force-cpu --cpu-density` to additionally try PPMd;
  smaller text archives can substantially increase readback time.
  [CPU density profile](docs/cli.md#select-the-density-priority-cpu-profile)
- Pack related small files with `compress --force-cpu --cpu-packed`;
  retain independent fallback and bounded verified selective recovery.
  [Packed density profile](docs/cli.md#pack-related-small-files-for-maximum-cpu-density)
- Archive related snapshots with `compress --force-cpu --cpu-history`;
  preserve original paths and try bounded earlier-original references with
  an exact ordinary archive fallback. Use `--cpu-history-fast` for a
  lower-creation-effort tradeoff with the same bounded original recovery.
  [CPU history profile](docs/cli.md#archive-related-snapshots-with-bounded-cpu-history)
- Reduce native folder metadata with `compress --force-cpu --compact-index`;
  combine with any explicit CPU profile or exact deduplication.
  [Compact index](docs/cli.md#compress-the-native-index)
- Store repeated files once in a CPU FLZIP backup with
  `compress --force-cpu --deduplicate`; opt into a larger cache for large repeated files. [Deduplication](docs/cli.md#store-repeated-files-once)
- Verify archives without extracting files, including LHA/LZH, basic ISO 9660,
  AR and Debian packages, TAR and CPIO variants, and legacy compression streams.
- Run native compression on a compatible AMD HIP GPU with explicit backend
  selection, progress, cancellation and operation history.
- Reject malformed metadata, unsafe paths and accidental overwrites, with
  optional SHA-256 hashing and Microsoft Defender scanning.

The [format support matrix](docs/archive-format-support.md) lists exact
create, extract and verification capabilities. Unsupported methods fail with
an error. GPU acceleration applies to native FLZIP operations.

## Get FlitzZip

The intended end-user distribution is a free Microsoft Store application with
optional premium features purchased through the Store. The Store package and
premium entitlement are not yet qualified. Current source, portable ZIP and
MSI guides describe development or historical package paths, not a new Store
release or a direct end-user delivery path.
[Development build](docs/development/building.md#build-and-run) ·
[Historical releases](https://github.com/strmt7/FlitzZip/releases) ·
[Installation reference](docs/installing.md)

## Requirements

FlitzZip targets **Windows 11 x64**. GPU operations additionally require a
compatible AMD GPU and a driver providing the HIP runtime expected by the
package. Check the [supported build targets](docs/release.md#gpu-targets) and
[runtime prerequisites](docs/portability.md#runtime-prerequisites).

Missing GPU prerequisites leave capability reporting and CPU functions usable.
Neutron remains unavailable. Runtime and kernel payloads undergo explicit
admission checks before GPU support is advertised.

## Quick start

From the repository root after a Windows build, archive the included license,
check it, preview its destination and restore it into a new folder. Choose unused output names.

```powershell
$FlitzZip = '.\build\Release\flitzzip_cli.exe'
& $FlitzZip compress --format zip --verify-after-write --output example.zip -- LICENSE
& $FlitzZip verify --json -- example.zip
& $FlitzZip inspect --summary --json --output restored -- example.zip
& $FlitzZip extract --output restored -- example.zip
```

In the desktop app, check an archive in **Queue** and choose **Extract → Preview**
to see which files would be new or would replace existing files.

For an engineering portable build, point `$FlitzZip` to its `bin\flitzzip_cli.exe`
and select a file from your own working folder. `help extract` lists restore
options. Native FLZIP archives can be verified and restored with `--force-cpu`
when the original GPU is unavailable. [CPU recovery example](docs/cli.md#create-and-restore-a-native-archive-on-the-cpu) · [Native GPU creation](docs/cli.md#create-and-restore-a-native-gpu-archive)

## Neutron star mode

Neutron is a separate experimental FLZIP mode that prioritizes archive size.
It searches additional GPU candidates and selects the smallest complete
representation found, including its decoding metadata.

The mode appears below efforts 1–9 when compatible HIP hardware is available
and the required-GPU setting is enabled. It always requires real GPU execution.
The numeric efforts keep their own behavior.

See the [mode description](docs/neutron-star-mode-research.md) and
[public-corpus results](docs/neutron-public-corpus-benchmark.md). Results depend
on the workload; current evidence does not establish universal size superiority
or a comparative GPU speedup.

## Documentation

Start with the [documentation index](docs/README.md).

| Task | Guide |
| --- | --- |
| Use the CLI or check a format | [CLI](docs/cli.md), [format support](docs/archive-format-support.md) |
| Install and use the application | [Installation](docs/installing.md), [graphical workflow](docs/using-flitzzip.md) |
| Resolve an error | [Troubleshooting](docs/troubleshooting.md) |
| Understand safety and report a vulnerability | [Security design](docs/security.md), [reporting policy](SECURITY.md) |
| Assess performance claims | [CPU comparisons](docs/development/competitive-performance.md), [benchmark index](docs/benchmarks/README.md) |

## Development and contributing

Bug reports are most useful with a version, exact command or user action,
expected result, observed result and a small reproducible input. See
[CONTRIBUTING.md](CONTRIBUTING.md) for contributions, the
[developer guide](docs/development/README.md) for building and testing, and
[AGENTS.md](https://github.com/strmt7/FlitzZip/blob/main/AGENTS.md) for AI-agent instructions.

## License

The repository uses [mixed licensing](https://github.com/strmt7/FlitzZip/blob/main/LICENSE).
The historical application retains its existing [AGPL-3.0 grant](https://www.gnu.org/licenses/agpl-3.0.html),
including the retained application license text. New owner-original material has
only the path-specific scope recorded in [LICENSING.md](https://github.com/strmt7/FlitzZip/blob/main/LICENSING.md).
Bundled components retain their own licenses and notices; see
[third-party software](docs/third-party.md). This index does not establish a new
commercial-distribution grant. Historical release requirements remain in effect.

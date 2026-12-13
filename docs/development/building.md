# Build FlitzZip

FlitzZip is a Windows-native C++20 project. Product builds target Windows x64
and include AMD HIP support. The build scripts discover supported tools and
admit exact pinned dependencies rather than relying on a particular host layout.

## Prerequisites

- Windows 11 x64 and a supported Visual Studio C++ toolchain.
- CPython 3.13 or 3.14 for development provisioning.
- A compatible AMD GPU and driver for actual HIP execution tests.

The scripts provision pinned CMake and, for HIP builds, the complete ROCm SDK
when absent. The first SDK download and extraction need substantial space.
Verified installations are reused. Use the
[ROCm guide](../rocm-toolchain.md) for an existing or custom SDK directory.
`-HipPath` is explicit configuration; a global `HIP_PATH` is not required.

## Build and run

From the repository root in PowerShell:

```powershell
tools\build.ps1 -Configuration Release
.\build\Release\FlitzZip.exe
```

The CLI is `build\Release\flitzzip_cli.exe`. Close the built GUI before rebuilding
or packaging. A fresh build directory selects an installed supported Visual
Studio generator; an existing build retains its configured generator.

Use the intermediate checks below for changes in the working tree.

```powershell
tools\verification_plan.ps1 -IncludeUntracked -Checkpoint intermediate
tools\verify_changes.ps1 -IncludeUntracked -Checkpoint intermediate
```

For a clean checkout of committed work, set `$base` to the last accepted commit.
Use the same base and head for planning and verification.

```powershell
tools\verification_plan.ps1 -BaseRef $base -HeadRef HEAD -Checkpoint intermediate
tools\verify_changes.ps1 -BaseRef $base -HeadRef HEAD -Checkpoint intermediate
```

See [targeted verification](../targeted-verification.md) for final checkpoints
and hosted acceptance. A tool-only contract must not silently rebuild native
targets. Format, GUI and codec changes retain their real consumers.

### Restore a development checkpoint

To resume from an incremental Git bundle, use a fresh FlitzZip checkout.
Set `$bundle` to the downloaded file's absolute path. Copy its SHA-256
(`$bundleHash`), published base commit (`$base`), advertised ref (`$ref`) and
expected tip commit (`$tip`) from the handoff. A shallow checkout missing the
base can fetch it with `git fetch --no-tags --depth=1 origin $base`.

```powershell
if ((Get-FileHash -LiteralPath $bundle -Algorithm SHA256 -ErrorAction Stop).Hash -ne $bundleHash) {
    throw 'The bundle checksum differs from the handoff.'
}
git bundle verify $bundle
if ($LASTEXITCODE -ne 0) { throw 'Git could not verify the bundle and its prerequisites.' }
git fetch --no-tags $bundle $ref
if ($LASTEXITCODE -ne 0) { throw 'Git could not fetch the checkpoint.' }
$commit = git rev-parse FETCH_HEAD
if ($LASTEXITCODE -ne 0 -or $commit -ne $tip) { throw 'Unexpected checkpoint commit.' }
git switch --detach $commit
```

Use the committed-range commands above with the same `$base` to select checks
for the entire recovered checkpoint. See the [Git bundle manual](https://git-scm.com/docs/git-bundle).

## CPU scheduling tests on a development host

With CMake 3.24 or newer and a C++20 compiler, run the four worker-budget and
parallel-range cases on a host with C++ thread support. The Windows native
suite runs the same test bodies. Changes to the scheduling code, test sources
or CMake registration also run these cases in targeted verification and the
hosted component-contracts job.

```sh
cmake -S tests/portable -B build/cpu-scheduling -DCMAKE_BUILD_TYPE=Release
cmake --build build/cpu-scheduling --config Release
ctest --test-dir build/cpu-scheduling -C Release --output-on-failure --no-tests=error
```

## Broad native qualification

When required by the change or release review:

```powershell
tools\test.ps1 -Configuration Release
```

The native driver runs its registered CTest and CLI contracts. Required-HIP
correctness needs a real admitted GPU. Build and measurement receipts bind the
configuration, toolchain, relevant source and actual outputs.

For HIP correctness without measured suites, add `-CorrectnessOnly` to the
test command above. For local correctness on a machine without supported HIP,
hosted CI or static analysis, select CPU-only validation on both commands:

```powershell
tools\build.ps1 -Configuration Release -CpuOnlyValidation
tools\test.ps1 -Configuration Release -CorrectnessOnly -CpuOnlyValidation
```

CPU-only builds do not qualify device execution and are not release packages.
Neither correctness-only run replaces full qualification.
Single-target HIP development builds likewise do not replace the portable
[release target set](../release.md#gpu-targets).

## Packaging and specialized tools

Use the [release guide](../release.md) for portable/MSI packaging, WiX provisioning,
source offerings and installer lifecycle tests. Publication needs separate
maintainer approval after candidate qualification.

[Coverage](../code-coverage.md), [device measurement](hip-device-coverage.md),
[fuzzing and scanning](../security-code-scanning.md) and
[benchmarks](../benchmarks/README.md) each have distinct tool and resource contracts.
Use the existing launcher for the selected task. Preserve host policy and other
applications; do not change global execution policy or system tool versions as
an incidental build repair.

# Portability And Installation Model

FlitzZip targets Windows 11 x64. CPU archive operations are available on
supported hosts. GPU operations require a compatible AMD GPU and a driver
that supplies the HIP runtime expected by the build.

## Product Packages

The portable ZIP and MSI are functionally identical:

- Same HIP-enabled `FlitzZip.exe`.
- Same HIP-enabled `flitzzip_cli.exe`.
- Same security behavior, archive formats, and dependency manifest.
- Same AMD driver and HIP requirements for GPU execution.

The portable ZIP runs from its extracted directory. The MSI also registers
the installation with Windows.

The product MSI defaults to per-machine installation under
`C:\Program Files\FlitzZip`. Installing that MSI uses the standard Windows
elevation prompt when the user lacks administrator rights.

That elevation prompt belongs to Windows, not to FlitzZip's MSI UI. FlitzZip
cannot enforce a countdown inside an unanswered UAC prompt. FlitzZip-owned
automation and future installer wrappers must instead bound their wait around
the installer process and fail clearly when the prompt or installer remains
unanswered for too long.

For local coding and installer tests that must not require admin rights, build a
separate per-user MSI with `tools\build.ps1 -MsiInstallScope perUser`. Keep that
artifact local to development or CI validation; product releases must use the
default Program Files install path.

## Runtime Prerequisites

Use Windows 11 x64 for both CPU and GPU operations. For GPU execution, the
AMD device must match a supported target and its driver must provide the HIP
runtime DLL recorded in `flitzzip-runtime-dependencies.json`.
[Supported GPU targets](release.md#gpu-targets)

FlitzZip delay-loads the HIP runtime so missing prerequisites are reported by
`flitzzip_cli.exe dependency-check` and the GUI AMD GPU page instead of a Windows
loader dialog.

## Build Discovery

Build scripts use one pinned CMake distribution in the checkout's ignored tool
cache and discover supported Visual Studio installations through `vswhere`.
The complete ROCm Core SDK is provisioned by
`py -3 tools/bootstrap_rocm_sdk.py` from the shared distribution lock. SDK root
selection accepts an explicit `-HipPath`, prefers the pinned checkout cache,
then examines `HIP_PATH`. Headers, import libraries, compiler invocation and
dependency scans all use that same selected root. See the
[repeatable ROCm setup](rocm-toolchain.md) for custom locations, archive reuse,
integrity checks and compiler-only environment isolation.

Visual Studio edition fallbacks and the .NET SDK probe used for WiX derive
Program Files locations from Windows' known folders. They do not assume the OS
or applications are on `C:`. Configured Visual Studio roots and .NET PATH
candidates continue to support custom installation layouts.

If `tools\build.ps1 -VcvarsVersion` is empty, the HIP object compile helper
enumerates installed MSVC toolsets under the discovered Visual Studio instance,
prefers a HIP-compatible toolset when one is present, and falls back to the
Visual Studio default only when no preferred toolset is installed. Use an
explicit `-VcvarsVersion` for toolchain qualification or reproducing a compiler
issue; do not hardcode developer-machine paths.

Development builds default to the single `gfx1201` target; this is an explicit
build preset, not GPU discovery or a guarantee for another host. Use
`tools/build.ps1 -HipArch <gfx...>` for another supported target, or pass a
quoted comma-separated subset. Product releases use `-HipArch release` to
embed six target images in the same Windows x64 binaries. The exact preset,
SDK support boundary, and compile-versus-hardware validation evidence are in
[GPU release targets](release.md#gpu-targets). Additional target images do
not establish correctness or performance on hardware that has not been tested.

## Dependency Checks

Use this command for automation and installer smoke tests:

```powershell
flitzzip_cli.exe dependency-check
```

Exit codes:

- `0`: HIP build, HIP runtime loadable, AMD GPU available.
- `10`: CPU-only validation build.
- `11`: HIP runtime missing or not loadable.
- `12`: HIP runtime loadable but no supported AMD GPU is available.

## Display Scaling

The GUI declares PerMonitorV2 DPI awareness in its manifest and sets the same
awareness context at startup. Fonts are recreated per monitor DPI, layout
coordinates use integer scaling, and painting is double-buffered. Progress
repaint requests are coalesced so fast jobs or high-refresh displays do not
accumulate redundant paint work.

The non-resizable window prefers a 1200-by-760-DIP client area, but fits smaller
monitor work areas down to 960 by 600 DIPs, accounting for the native frame.
Startup, DPI changes, completed window moves, display changes, and taskbar
work-area notifications share this sizing policy. A larger work area restores
the preferred size. Existing positions are preserved where possible, including
monitors with negative coordinates; fitting never changes display settings.

Work areas smaller than the minimum client size plus frame remain unsupported.
The application retains native font/control sizes and places the window origin
inside the work area, logging insufficient space instead of claiming full fit.
Unavailable OS geometry leaves existing bounds intact and is logged.

Native tests cover six display work-area sizes, eight DPI values from 100%-300%,
three monitor origins, minimum-size limits, and real hidden-window frame/client
dimensions. GUI smoke verifies startup and notification-driven fitting, all
eight pages at normal and compact dimensions, and compact Licenses/overwrite
dialogs at the host's actual DPI. These checks do not certify every physical
multi-monitor transition, font substitution, remote desktop, or display driver.
Unrestricted user resizing is still disabled.

## User Data

Future persistence should store preferences and history under the user's Windows
known application-data folder. It must not store build paths, secrets, or
developer-machine locations.

## Large Files

Archive operations are designed around bounded chunks:

- `.flzip` compression reads source files in configurable chunks.
- `.flzip` verification and extraction decode bounded block windows.
- ZIP compatibility delegates file I/O to miniz file streaming APIs.
- TAR compatibility streams file payloads and scans archive metadata before
  output creation.

Large-file benchmarks should be run before changing archive layout, block size,
or chunk grouping. The default benchmark path is memory-only so routine
performance work does not write tens of gigabytes to the NVMe device.
Performance claims must compare forced CPU and required AMD HIP runs on the
same generated data set:

```powershell
tools\gpu_proof.ps1 -Configuration Release
tools\storage_smoke.ps1 -Configuration Release
tools\bench.ps1 -Configuration Release -SizeMiB 10240 -Profile Mixed -CompressionLevel 5 -Iterations 1 -BlockSizeKiB 256,512,1024,2048,4096,8192,16384
build\Release\flitzzip_cli.exe benchmark-suite --profile Mixed --compression-level 5 --tune
```

Record the workload size, iteration count, GPU model, driver/runtime version,
sampled CPU/GPU utilization, process I/O transfer bytes, backend HIP chunk
counts, HIP kernel launches, HIP event time, GPU transfer bytes, compression
level, compression ratio, and whether the system was thermally or power limited.
Run mixed, compressible, and incompressible profiles before making release
performance claims. Sweep every production block-size choice, currently 256 KiB,
512 KiB, 1 MiB, 2 MiB, 4 MiB, 8 MiB, and 16 MiB, before changing archive layout or performance
defaults. Do not publish a GPU-only number as a product benchmark. Low GPU
engine utilization or a required-HIP lane slower than forced CPU is an
engineering optimization finding, not a number to hide.

The memory-only benchmark command must report `memory_only=true` and
`disk_write_bytes=0`. It exercises the codec, in-memory archive representation,
verification, and extraction paths without large filesystem writes. It does not
claim sustained storage throughput. The benchmark must also report
`CodecWorkers`, which is resolved with the same per-entry worker allocation rule
used by production archive operations. Do not introduce benchmark-only
parallelism that is absent from the product path. Required-HIP benchmark lanes
must use HIP-supported FLZIP block kinds only; CPU-deflate blocks belong to the
forced-CPU lane and must not be decoded by miniz inside a required-HIP
operation. Failed optional HIP attempts must not be counted as completed GPU
encode/decode chunks, kernel launches, transfer bytes, or device allocations in
CPU-fallback telemetry. Use
`tools\storage_smoke.ps1` for the small filesystem correctness path; it writes a
bounded temporary payload, verifies the archive, compares SHA-256 hashes after
extraction, and deletes the temporary data. Multi-GB filesystem benchmarks are
not part of the development workflow because they create unnecessary SSD wear.
If the filesystem mode in `tools\bench.ps1` is used at all, it is capped to a
64 MiB smoke payload and must not be used for CPU/GPU performance claims.

Windows Task Manager and `\GPU Engine(*)\Utilization Percentage` can miss or
understate short AMD HIP bursts. Use `tools\gpu_proof.ps1` and the `gpu_*`
fields emitted by `flitzzip_cli` to prove whether the required-GPU path actually
submitted HIP kernels. A valid required-GPU proof must show nonzero
`gpu_kernel_launches`, `gpu_kernel_ms`, `gpu_h2d_bytes`, and
`gpu_device_allocation_bytes`; verification and extraction must also show
nonzero `gpu_d2h_bytes`.

Use `tools\gpu_diagnostic.ps1` when the question is whether the host can execute
sustained HIP work at all. That script runs a HIP-only kernel workload and
independently samples Windows GPU engine counters. It proves runtime execution;
it does not replace the forced-CPU versus required-HIP archive benchmark.

"""Run a bounded, hash-checked Windows archive application comparison."""

from __future__ import annotations

import argparse
import bz2
import hashlib
import json
import math
import platform
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from datetime import UTC, datetime
from functools import partial
from pathlib import Path

from tools.benchmark_cache import read_json
from tools.benchmark_comparators import (
    fetch_release_source,
    parse_release,
    require_binary_identity,
    require_current_release,
    require_permission,
    timing_eligibility,
)
from tools.executable_path import executable_path

ROOT = Path(__file__).resolve().parents[1]
EXPECTED = {
    "dickens": (10_192_446, "b24c37886142e11d0ee687db6ab06f936207aa7f2ea1fd1d9a36763c7a507e6a"),
    "mozilla": (51_220_480, "657fc3764b0c75ac9de9623125705831ebbfbe08fed248df73bc2dc66e2a963b"),
    "nci": (33_553_445, "fc63a31770947b8c2062d3b19ca94c00485a232bb91b502021948fee983e1635"),
    "ooffice": (6_152_192, "e7ee013880d34dd5208283d0d3d91b07f442e067454276095ded14f322a656eb"),
    "samba": (21_606_400, "93ba07bc44d8267789c1d911992f40b089ffa2140b4a160fac11ccae9a40e7b2"),
    "xml": (5_345_280, "0e82e54e695c1938e4193448022543845b33020c8be6bf3bf3ead2224903e08c"),
    "x-ray": (8_474_240, "7de9fce1405dc44ae5e6813ed21cd5751e761bd4265655a005d39b9685d1c9ad"),
}
CASES = (
    ("mixed-files", "zip", ("dickens", "ooffice", "samba", "xml", "x-ray"), ("FlitzZip", "7-Zip")),
    ("mozilla", "zst", ("mozilla",), ("FlitzZip", "Zstd")),
    ("nci", "zst", ("nci",), ("FlitzZip", "Zstd")),
)
SOURCES = {
    "FlitzZip": "https://github.com/strmt7/FlitzZip",
    "7-Zip": "https://github.com/ip7z/7zip/releases/tag/26.06",
    "Zstd": "https://github.com/meta/zstd/releases/tag/v1.6.0",
}
CASE_TOOLS = {"zip": {"FlitzZip", "7-Zip"}, "zst": {"FlitzZip", "Zstd"}}
MAX_FILESYSTEM_BYTES = 64 * 1024 * 1024
RESERVED_FILENAMES = {"CON", "PRN", "AUX", "NUL"} | {
    f"{prefix}{number}" for prefix in ("COM", "LPT") for number in range(1, 10)
}


# Purpose: Hash a corpus file or binary without loading it all into memory.
# Inputs: A verified regular-file path and a hashlib algorithm name.
# Outputs: Returns a lowercase hexadecimal digest.
def digest(path: Path, algorithm: str = "sha256") -> str:
    value = hashlib.new(algorithm)
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(chunk)
    return value.hexdigest()


# Purpose: Reject modified, missing, or symlinked Silesia inputs before timing.
# Inputs: Directories holding the seven raw files and their original downloads.
# Outputs: Returns a reproducible name/size/SHA-256/source manifest.
def verify_corpus(directory: Path, downloads: Path) -> list[dict]:
    if not directory.is_dir() or not downloads.is_dir():
        raise ValueError("corpus or download directory does not exist")
    manifest = []
    for name, (size, expected_sha256) in sorted(EXPECTED.items()):
        path = directory / name
        if path.is_symlink() or not path.is_file() or path.stat().st_size != size:
            raise ValueError(f"corpus file missing, linked, or wrong size: {name}")
        raw_sha = digest(path)
        if raw_sha != expected_sha256:
            raise ValueError(f"pinned SHA-256 mismatch: {name}")
        downloaded = downloads / f"{name}.bz2"
        if downloaded.is_symlink() or not downloaded.is_file():
            raise ValueError(f"original corpus download is missing: {name}")
        decompressed = hashlib.sha256()
        decoded_bytes = 0
        with bz2.open(downloaded, "rb") as stream:
            for chunk in iter(partial(stream.read, 1024 * 1024), b""):
                decoded_bytes += len(chunk)
                if decoded_bytes > size:
                    raise ValueError(f"corpus download expands beyond expected size: {name}")
                decompressed.update(chunk)
        if decoded_bytes != size or decompressed.hexdigest() != raw_sha:
            raise ValueError(f"corpus download differs from raw file: {name}")
        manifest.append(
            {
                "name": name,
                "bytes": size,
                "sha256": raw_sha,
                "download_url": f"https://sun.aei.polsl.pl/~sdeor/corpus/{name}.bz2",
                "download_sha256": digest(downloaded),
            }
        )
    return manifest


# Purpose: Admit an explicit application case without accepting injected switches or unsupported tool labels.
# Inputs: `row` is an untrusted case object; `files` indexes reviewed, hash-checked source metadata.
# Outputs: Normalized case tuple; duplicate inputs, incompatible tools or excessive size raise ValueError.
def manifest_case(row: dict, files: dict[str, dict]) -> tuple:
    if not isinstance(row, dict) or set(row) != {"name", "format", "files", "tools"}:
        raise ValueError("corpus case fields are missing or unknown")
    name, fmt = row["name"], row["format"]
    if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]{0,63}", name):
        raise ValueError("corpus case name is invalid")
    names, tools = row["files"], row["tools"]
    if not isinstance(tools, list):
        raise ValueError("corpus case requires FlitzZip and its independent supported comparator")
    pair = case_tool_pair(fmt, tools)
    names = case_file_names(fmt, names, files)
    return name, fmt, names, pair


def case_file_names(fmt: str, names: object, files: dict) -> tuple[str, ...]:
    """Purpose: Admit a case inventory before reserving output or measuring work.
    Inputs: fmt is admitted; names is an untrusted JSON list; files indexes verified metadata.
    Outputs: Frozen unique names or ValueError.
    """
    if (
        not isinstance(names, list)
        or not names
        or any(not isinstance(value, str) or value not in files for value in names)
        or len(set(names)) != len(names)
        or (fmt == "zst" and len(names) != 1)
    ):
        raise ValueError("corpus case inputs are missing, repeated or incompatible with its format")
    if sum(files[value]["bytes"] for value in names) > MAX_FILESYSTEM_BYTES:
        raise ValueError("filesystem case exceeds 64 MiB")
    return tuple(names)


def case_tool_pair(fmt: object, tools: object) -> tuple[str, str]:
    """Purpose: Require the same independent application pair at every measurement entry point.
    Inputs: Format and tool sequence from a manifest or programmatic case. Outputs: Valid pair or ValueError.
    """
    if not isinstance(fmt, str) or fmt not in CASE_TOOLS:
        raise ValueError("corpus case format is unsupported")
    if (
        not isinstance(tools, (list, tuple))
        or len(tools) != 2
        or any(not isinstance(value, str) for value in tools)
        or set(tools) != CASE_TOOLS[fmt]
        or tools[0] != "FlitzZip"
    ):
        raise ValueError("corpus case requires FlitzZip and its independent supported comparator")
    first, second = tools
    return first, second


# Purpose: Verify licensed replacement inputs without downloading data or relying on historical corpus pins.
# Inputs: `path` identifies bounded provenance JSON; `directory` contains its exact flat regular-file inputs.
# Outputs: Verified files/cases/public corpus metadata; permission, link, hash or schema failures stop execution.
def verify_manifest(path: Path, directory: Path) -> tuple[list[dict], tuple, dict]:
    spec = read_json(path)
    validate_manifest_header(spec, directory)
    verified = {}
    for entry in spec["files"]:
        name, admitted = verify_manifest_file(entry, directory, verified)
        verified[name] = admitted
    cases = manifest_cases(spec["cases"], verified)
    files = list(verified.values())
    metadata = {"name": spec["name"], "manifest_sha256": digest(path), "files": files}
    return files, cases, metadata


def validate_manifest_header(spec: object, directory: Path) -> None:
    """Purpose: Admit the manifest schema and owned source ancestry before reading members.
    Inputs: spec is untrusted JSON; directory is the corpus root.
    Outputs: ValueError for malformed metadata or redirects.
    """
    if not isinstance(spec, dict) or set(spec) != {"schema_version", "name", "files", "cases"}:
        raise ValueError("corpus manifest fields are missing or unknown")
    if type(spec["schema_version"]) is not int or spec["schema_version"] != 1:
        raise ValueError("unsupported corpus manifest schema")
    if not isinstance(spec["name"], str) or not spec["name"].strip() or len(spec["name"]) > 120:
        raise ValueError("corpus manifest name is missing or too long")
    if not isinstance(spec["files"], list) or not 1 <= len(spec["files"]) <= 128:
        raise ValueError("corpus manifest requires 1-128 reviewed files")
    if any(value.is_symlink() or value.is_junction() for value in (directory, *directory.parents)):
        raise ValueError("corpus directory must not traverse links or junctions")


def manifest_file_name(entry: object, verified: dict) -> str:
    """Purpose: Require one safe, unique Windows-compatible corpus member name.
    Inputs: entry is untrusted; verified indexes previously admitted members.
    Outputs: Name or ValueError before file access.
    """
    keys = {"name", "bytes", "sha256", "subject", "source_url", "transformation"}
    if not isinstance(entry, dict) or set(entry) != keys:
        raise ValueError("corpus file fields are missing or unknown")
    name = entry["name"]
    if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,119}", name):
        raise ValueError("corpus file must have a safe flat filename")
    if (
        name.endswith(".")
        or name.split(".", 1)[0].upper() in RESERVED_FILENAMES
        or name.casefold() in {value.casefold() for value in verified}
    ):
        raise ValueError("corpus file names must be unique on Windows and have no trailing dot")
    return name


def validate_manifest_integrity(entry: dict) -> None:
    """Purpose: Admit explicit byte bounds and the complete public integrity digest.
    Inputs: entry has validated keys. Outputs: ValueError for invalid extent or digest.
    """
    if type(entry["bytes"]) is not int or not 1 <= entry["bytes"] <= MAX_FILESYSTEM_BYTES:
        raise ValueError("corpus file byte count is outside the filesystem cap")
    if not isinstance(entry["sha256"], str) or not re.fullmatch(r"[0-9a-f]{64}", entry["sha256"]):
        raise ValueError("corpus file SHA-256 is invalid")


def verify_manifest_file(entry: object, directory: Path, verified: dict) -> tuple[str, dict]:
    """Purpose: Verify one licensed corpus payload after metadata and path admission.
    Inputs: entry is untrusted; directory is the corpus root; verified indexes prior names.
    Outputs: Captured name/copied metadata or failure.
    """
    name = manifest_file_name(entry, verified)
    validate_manifest_integrity(entry)
    if not isinstance(entry["subject"], str) or not entry["subject"].strip():
        raise ValueError("corpus file has no reviewed permission subject")
    permission = require_permission(entry["subject"], "execute")
    if not isinstance(entry["source_url"], str) or entry["source_url"] not in permission["evidence"]:
        raise ValueError("corpus source URL must be a reviewed catalog evidence URL")
    if not isinstance(entry["transformation"], str) or not entry["transformation"].strip():
        raise ValueError("corpus file must disclose its transformation or state that it is unmodified")
    if "payload_pins" in permission:
        pin = permission["payload_pins"].get(entry["source_url"])
        declared = {key: entry[key] for key in ("bytes", "sha256", "transformation")}
        if pin != declared:
            raise ValueError("corpus manifest differs from the exact reviewed publisher payload pin")
    raw = directory / name
    if raw.is_symlink() or not raw.is_file() or raw.stat().st_size != entry["bytes"]:
        raise ValueError("corpus file is missing, linked or has the wrong byte count")
    if digest(raw) != entry["sha256"]:
        raise ValueError("corpus file SHA-256 differs from its reviewed manifest")
    return name, dict(entry)


def manifest_cases(rows: object, verified: dict) -> tuple:
    """Purpose: Require complete, uniquely named cases consuming the exact admitted inventory.
    Inputs: rows contains untrusted cases; verified indexes validated members. Outputs: Frozen cases or ValueError.
    """
    if not isinstance(rows, list) or not 1 <= len(rows) <= 32:
        raise ValueError("corpus manifest requires 1-32 cases")
    cases = tuple(manifest_case(row, verified) for row in rows)
    if len({case[0].casefold() for case in cases}) != len(cases):
        raise ValueError("corpus case names are repeated")
    if {name for case in cases for name in case[2]} != set(verified):
        raise ValueError("corpus manifest contains unused source files")
    return cases


# Purpose: Run one product command with bounded output and a monotonic wall timer.
# Inputs: Executable arguments, working directory, and optional timing flag.
# Outputs: Returns elapsed seconds; raises on timeout or nonzero exit.
def run(args: list[str], cwd: Path, timed: bool = True) -> float:
    started = time.perf_counter()
    result = subprocess.run(args, cwd=cwd, capture_output=True, text=True, errors="replace", timeout=120, check=False)
    elapsed = time.perf_counter() - started
    if result.returncode:
        details = (result.stderr + result.stdout)[-4000:]
        raise RuntimeError(f"command failed with code {result.returncode}: {args[0]}\n{details}")
    if not math.isfinite(elapsed) or elapsed <= 0:
        raise RuntimeError("invalid wall-clock interval")
    return elapsed if timed else 0.0


# Purpose: Construct explicit production commands without invoking a shell.
# Inputs: Product names, case format/files, archive path, output directory, and explicit effort.
# Outputs: Returns the create and extract argument vectors.
def commands(
    tool: str, fmt: str, files: tuple[str, ...], archive: Path, target: Path, binaries: dict, level: int = 5
) -> tuple[list[str], list[str]]:
    if type(level) is not int or not 1 <= level <= 9:
        raise ValueError(f"unsupported comparison effort: {level}")
    if tool == "FlitzZip":
        create = [
            str(binaries[tool]),
            "compress",
            "--format",
            fmt,
            "--output",
            str(archive),
            "--compression-level",
            str(level),
            *files,
        ]
        extract = [str(binaries[tool]), "extract", "--format", fmt, "--output", str(target), str(archive)]
    elif tool == "7-Zip" and fmt == "zip":
        create = [
            str(binaries[tool]),
            "a",
            "-tzip",
            "-mm=Deflate",
            f"-mx={level}",
            "-mmt=on",
            "-y",
            str(archive),
            *files,
        ]
        extract = [str(binaries[tool]), "x", str(archive), f"-o{target}", "-y"]
    elif tool == "Zstd" and fmt == "zst" and len(files) == 1:
        create = [str(binaries[tool]), f"-{level}", "-q", "-f", "-o", str(archive), files[0]]
        extract = [str(binaries[tool]), "-d", "-q", "-f", "-o", str(target / files[0]), str(archive)]
    else:
        raise ValueError(f"unsupported tool/format pairing: {tool}/{fmt}")
    return create, extract


# Purpose: Preserve exact switches while omitting machine-specific absolute paths.
# Inputs: One supported tool/format case, its source filenames, and explicit effort.
# Outputs: Returns portable create/extract argument vectors with path placeholders.
def command_templates(tool: str, fmt: str, files: tuple[str, ...], level: int = 5) -> tuple[list[str], list[str]]:
    binaries = {name: Path(f"{{{name}}}") for name in SOURCES}
    create, extract = commands(tool, fmt, files, Path("{archive}"), Path("{output}"), binaries, level)
    return create, extract


# Purpose: Sample host and competing load outside every timed product command.
# Inputs: None; read-only Windows CIM/GPU counters and the checkout's local volume.
# Outputs: Hardware/activity snapshot; unavailable executables or unsupported volume paths fail before launch.
def host_snapshot() -> dict:
    powershell = executable_path("powershell.exe")
    drive = ROOT.drive.removeprefix("\\\\?\\")
    if not ROOT.is_absolute() or re.fullmatch(r"[A-Za-z]:", drive) is None:
        raise RuntimeError("host resource sampling requires a local Windows drive")
    script = (
        "$cpu=Get-CimInstance Win32_Processor | Select-Object -First 1; "
        "$gpu=Get-CimInstance Win32_VideoController | Select-Object -First 1; "
        "$memory=Get-CimInstance Win32_PhysicalMemory; "
        "$cpuLoad=Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor | "
        "Where-Object Name -EQ '_Total' | Select-Object -First 1; "
        "$cs=Get-CimInstance Win32_ComputerSystem; "
        "$os=Get-CimInstance Win32_OperatingSystem; "
        "$paging=Get-CimInstance Win32_PerfFormattedData_PerfOS_Memory | Select-Object -First 1; "
        "$disk=Get-CimInstance Win32_PerfFormattedData_PerfDisk_PhysicalDisk | "
        "Where-Object Name -EQ '_Total' | Select-Object -First 1; "
        f"$volumeDisk=Get-Partition -DriveLetter '{drive[0]}' | Get-Disk | Select-Object -First 1; "
        "$engines=Get-Counter '\\GPU Engine(*)\\Utilization Percentage' -MaxSamples 1 "
        "-ErrorAction SilentlyContinue; "
        "$gpuMax=if($engines){($engines.CounterSamples | Measure-Object CookedValue -Maximum).Maximum}else{$null}; "
        "[pscustomobject]@{cpu_model=$cpu.Name.Trim();"
        "cpu_cores=[int]$cpu.NumberOfCores;cpu_threads=[int]$cpu.NumberOfLogicalProcessors;"
        "gpu_model=$gpu.Name;gpu_driver=$gpu.DriverVersion;"
        "os_name=$os.Caption;os_build=$os.BuildNumber;"
        "ram_bytes=[int64]$cs.TotalPhysicalMemory;"
        "ram_modules=@($memory).Count;"
        "ram_configured_mts=[int](($memory | Measure-Object ConfiguredClockSpeed -Minimum).Minimum);"
        "storage_model=$volumeDisk.FriendlyName;"
        "cpu_load_percent=$cpuLoad.PercentProcessorTime;"
        "free_ram_bytes=[int64]$os.FreePhysicalMemory*1024;"
        "paging_pages_per_second=$paging.PagesPerSec;"
        "disk_busy_percent=$disk.PercentDiskTime;gpu_engine_max_percent=$gpuMax;"
        "workspace_bus_type=[string]$volumeDisk.BusType}"
        " | ConvertTo-Json -Compress"
    )
    completed = subprocess.run(
        [powershell, "-NoProfile", "-Command", script],
        capture_output=True,
        text=True,
        errors="replace",
        timeout=30,
        check=False,
    )
    if completed.returncode:
        raise RuntimeError(f"host resource sampling failed: {completed.stderr[-1000:]}")
    sample = json.loads(completed.stdout)
    required = (
        "cpu_model",
        "cpu_cores",
        "cpu_threads",
        "gpu_model",
        "gpu_driver",
        "os_name",
        "os_build",
        "ram_bytes",
        "ram_modules",
        "ram_configured_mts",
        "storage_model",
        "cpu_load_percent",
        "free_ram_bytes",
        "paging_pages_per_second",
        "disk_busy_percent",
        "gpu_engine_max_percent",
        "workspace_bus_type",
    )
    if any(sample.get(key) is None for key in required):
        raise RuntimeError(f"host resource sampling missing required fields: {sample}")
    return sample


# Purpose: Identify the x64 Release/HIP configuration that produced the tested executable.
# Inputs: FlitzZip executable path under the repository's CMake build tree.
# Outputs: Returns build settings or raises when release identity cannot be proved.
def build_identity(binary: Path) -> dict:
    if binary != (ROOT / "build" / "Release" / "flitzzip_cli.exe").resolve():
        raise ValueError("comparison requires the repository x64 Release FlitzZip binary")
    cache = ROOT / "build" / "CMakeCache.txt"
    if not cache.is_file():
        raise ValueError("CMake build cache is missing")
    values = {}
    for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
        if ":" in line and "=" in line:
            key_type, value = line.split("=", 1)
            key, _ = key_type.split(":", 1)
            values[key] = value
    if values.get("CMAKE_GENERATOR_PLATFORM", "").lower() != "x64" or values.get("FLITZZIP_ENABLE_HIP") != "ON":
        raise ValueError("comparison requires a HIP-enabled x64 Release build")
    return {
        "configuration": "Release",
        "platform": values["CMAKE_GENERATOR_PLATFORM"],
        "generator": values.get("CMAKE_GENERATOR"),
        "hip_enabled": True,
        "hip_arch": values.get("FLITZZIP_HIP_ARCH"),
        "cmake_cache_sha256": digest(cache),
    }


# Purpose: Prove that an extracted tree exactly matches the case manifest.
# Inputs: Output directory, expected case filenames, and source SHA-256 lookup.
# Outputs: Raises if any path, size, or content differs.
def verify_tree(target: Path, files: tuple[str, ...], manifest: dict[str, dict]) -> None:
    actual = {path.name for path in target.iterdir()}
    if actual != set(files):
        raise RuntimeError(f"extracted paths differ: expected {files}, got {sorted(actual)}")
    for name in files:
        path = target / name
        if (
            path.is_symlink()
            or path.is_junction()
            or not path.is_file()
            or path.stat().st_size != manifest[name]["bytes"]
        ):
            raise RuntimeError(f"extracted size or type differs: {name}")
        if digest(path) != manifest[name]["sha256"]:
            raise RuntimeError(f"extracted SHA-256 differs: {name}")


# Purpose: Safely clear only benchmark-owned per-run output after verification.
# Inputs: Path created below the unique temporary case directory and its root.
# Outputs: Removes that path or raises if containment is not proven.
def discard(path: Path, owned_root: Path) -> None:
    if not path.resolve().is_relative_to(owned_root.resolve()):
        raise RuntimeError("refusing to remove a path outside the benchmark-owned directory")
    if path.is_dir():
        shutil.rmtree(path)
    elif path.exists():
        path.unlink()


# Purpose: Time one alternating, independently decoded application case.
# Inputs: `case` is the case contract; `binaries` pins executables; `corpus` contains sources;
# `runs` counts samples; `manifest` binds member hashes; `work_root` owns scratch paths;
# `level` selects effort and `round_pause_ms` gives the pause in milliseconds.
# Outputs: Returns all size, timing, and round-trip evidence for one case.
def measure_case(
    case: tuple,
    binaries: dict,
    corpus: Path,
    runs: int,
    manifest: dict,
    work_root: Path,
    level: int = 5,
    round_pause_ms: int = 250,
) -> dict:
    name, fmt, files, tools = case
    first_tool, second_tool = case_tool_pair(fmt, tools)
    tools = (first_tool, second_tool)
    input_bytes = sum(manifest[file]["bytes"] for file in files)
    if input_bytes > MAX_FILESYSTEM_BYTES:
        raise ValueError("filesystem case exceeds 64 MiB")
    results = {
        tool: {
            "tool": tool,
            "archive_bytes": [],
            "archive_sha256": [],
            "compress_seconds": [],
            "extract_seconds": [],
            "independent_verified": False,
        }
        for tool in tools
    }
    for tool in tools:
        create, extract = command_templates(tool, fmt, files, level)
        results[tool]["create_argv"] = create
        results[tool]["extract_argv"] = extract
    with tempfile.TemporaryDirectory(prefix=f"comparison-{name}-", dir=work_root) as temporary:
        owned = Path(temporary).resolve()
        exemplars = measure_compression_rounds(
            (name, fmt, files, tools), binaries, corpus, runs, manifest, owned, level, round_pause_ms, results
        )
        reference_tool = tools[1]
        reference_archive = exemplars[reference_tool]
        reference_sha = digest(reference_archive)
        reference_bytes = reference_archive.stat().st_size
        for iteration in range(-1, runs):
            order = tools if iteration % 2 == 0 else tuple(reversed(tools))
            for tool in order:
                target = owned / f"extract-{iteration}-{tool}"
                target.mkdir()
                _, extract = commands(tool, fmt, files, reference_archive, target, binaries, level)
                elapsed = run(extract, corpus, timed=iteration >= 0)
                verify_tree(target, files, manifest)
                if iteration >= 0:
                    results[tool]["extract_seconds"].append(elapsed)
                discard(target, owned)
            if iteration < runs - 1:
                time.sleep(round_pause_ms / 1000)
    for tool in tools:
        results[tool]["extract_reference_sha256"] = reference_sha
    return {
        "name": name,
        "format": fmt,
        "files": list(files),
        "input_bytes": input_bytes,
        "extract_reference_tool": reference_tool,
        "extract_reference_bytes": reference_bytes,
        "extract_reference_sha256": reference_sha,
        "results": [results[tool] for tool in tools],
    }


def measure_compression_rounds(
    case: tuple,
    binaries: dict,
    corpus: Path,
    runs: int,
    manifest: dict,
    owned: Path,
    level: int,
    round_pause_ms: int,
    results: dict,
) -> dict:
    """Purpose: Run warmup and alternating creation rounds with independent decoding before recording results.
    Inputs: case is validated; binaries pins executables; corpus contains inputs; runs counts samples;
    manifest binds member hashes; owned is the caller's temporary root; level selects effort;
    round_pause_ms gives the pause in milliseconds; results borrows the mutable result lists.
    Outputs: Final archive paths owned by that root; mutates metrics and propagates I/O or verification failures.
    """
    name, fmt, files, tools = case
    independent_tool = {tools[0]: tools[1], tools[1]: tools[0]}
    exemplars = {}
    for iteration in range(-1, runs):
        order = tools if iteration % 2 == 0 else tuple(reversed(tools))
        for tool in order:
            round_dir = owned / f"create-{iteration}-{tool}"
            round_dir.mkdir()
            archive = round_dir / ("case.zip" if fmt == "zip" else f"{files[0]}.zst")
            create, _ = commands(tool, fmt, files, archive, round_dir / "unused", binaries, level)
            elapsed = run(create, corpus, timed=iteration >= 0)
            if not archive.is_file() or archive.stat().st_size <= 0:
                raise RuntimeError(f"missing archive: {name}/{tool}")
            other = independent_tool[tool]
            independent_dir = round_dir / "independent"
            independent_dir.mkdir()
            _, independent_extract = commands(other, fmt, files, archive, independent_dir, binaries, level)
            run(independent_extract, corpus, timed=False)
            verify_tree(independent_dir, files, manifest)
            discard(independent_dir, owned)
            if iteration >= 0:
                results[tool]["compress_seconds"].append(elapsed)
                results[tool]["archive_bytes"].append(archive.stat().st_size)
                results[tool]["archive_sha256"].append(digest(archive))
                results[tool]["independent_verified"] = True
            if iteration == runs - 1:
                exemplars[tool] = archive
            else:
                discard(round_dir, owned)
        if iteration < runs - 1:
            time.sleep(round_pause_ms / 1000)
    return exemplars


# Purpose: Decode Git's unquoted NUL records without losing rename endpoints or splitting filenames.
# Inputs: Complete porcelain-v1 -z bytes; rename/copy records have a second NUL-delimited path.
# Outputs: All changed paths; malformed/truncated records raise RuntimeError rather than appearing clean.
def changed_paths(status: bytes) -> list[str]:
    if not status:
        return []
    records = status.decode("utf-8", errors="strict").split("\0")
    if records.pop() != "":
        raise RuntimeError("Git status output is not NUL terminated")
    paths = []
    position = 0
    while position < len(records):
        record = records[position]
        position += 1
        if len(record) < 4 or record[2] != " " or not re.fullmatch(r"[ MADRCU?!]{2}", record[:2]):
            raise RuntimeError("Git status record is malformed")
        paths.append(record[3:].replace("\\", "/"))
        if "R" in record[:2] or "C" in record[:2]:
            if position >= len(records) or not records[position]:
                raise RuntimeError("Git rename/copy record has no source path")
            paths.append(records[position].replace("\\", "/"))
            position += 1
    return paths


# Purpose: Require source/binary identity without treating unrelated local edits as product changes.
# Inputs: Git checkout root and tested FlitzZip executable.
# Outputs: Returns clean source commit, executable SHA-256, and unrelated dirty path names.
def source_identity(binary: Path) -> tuple[str, str, list[str]]:
    commit = subprocess.check_output([executable_path("git"), "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    status = subprocess.check_output(
        [executable_path("git"), "status", "--porcelain=v1", "-z", "--untracked-files=all"], cwd=ROOT, timeout=30
    )
    relevant = (
        "src/",
        "include/",
        "CMakeLists.txt",
        "cmake/",
        ".github/workflows/benchmark-graph.yml",
        "tools/run_archive_comparison.py",
        "tools/benchmark_comparators.py",
        "tools/benchmark_cache.py",
        "tools/benchmark_permissions.json",
        "tools/render_comparison_graph.py",
        "tools/render_tradeoff_graph.py",
        "docs/comparative-benchmark-methodology.md",
        "docs/benchmark-permissions.md",
    )
    dirty = changed_paths(status)
    if any(path.startswith(relevant) for path in dirty):
        raise RuntimeError("product or comparison method is dirty; commit and rebuild before publication")
    return commit, digest(binary), dirty


# Purpose: Parse bounded benchmark arguments without starting any external program.
# Inputs: CLI corpus, official binary, run-count, effort, and output arguments.
# Outputs: Validated argparse namespace; invalid bounds terminate before execution.
def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus", type=Path, required=True)
    parser.add_argument("--downloads", type=Path)
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--flitzzip", type=Path, required=True)
    parser.add_argument("--sevenzip", type=Path)
    parser.add_argument("--zstd", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--level", type=int, choices=range(1, 10), default=5)
    parser.add_argument("--round-pause-ms", type=int, default=250)
    args = parser.parse_args()
    if args.runs < 5 or args.runs > 10:
        parser.error("publication requires 5-10 timed runs per direction")
    if not 0 <= args.round_pause_ms <= 1000:
        parser.error("round pause must be between 0 and 1000 ms")
    if args.manifest is None and args.downloads is None:
        parser.error("provide a reviewed --manifest; --downloads applies only to historical corpus handling")
    benchmark_root = (ROOT / "out" / "benchmarks").resolve()
    if not args.output.resolve().is_relative_to(benchmark_root) or args.output.exists():
        parser.error("output must be a new file beneath repository out/benchmarks")
    return args


# Purpose: Check corpus and exact tool permissions before executing a version or benchmark command.
# Inputs: Resolved binary paths and permission subjects from the verified corpus.
# Outputs: Official version, binary hash, and permission evidence or a fail-closed error.
def tool_preflight(binaries: dict[str, Path], subjects: tuple[str, ...] = ("Silesia",)) -> list[dict]:
    for subject in subjects:
        require_permission(subject, "execute")
    tool_data = []
    for name, path in binaries.items():
        permission = None
        release_source = None
        if name != "FlitzZip":
            release_source = fetch_release_source(name)
            latest = parse_release(name, release_source)
            permission = require_permission(name, "execute", version=latest)
            require_binary_identity(name, path)
        version_args = [str(path), "--version"] if name != "7-Zip" else [str(path), "i"]
        version_output = subprocess.run(
            version_args, capture_output=True, text=True, errors="replace", timeout=20, check=False
        )
        if version_output.returncode:
            raise RuntimeError(f"could not read version of {name}")
        banner = version_output.stdout + version_output.stderr
        version = next((line.strip() for line in banner.splitlines() if line.strip()), "unknown")
        entry = {"name": name, "version": version[:160], "binary_sha256": digest(path), "source_url": SOURCES[name]}
        if permission:
            entry["release_check"] = require_current_release(name, banner, release_source=release_source)
            entry["permission"] = permission
        tool_data.append(entry)
    return tool_data


# Purpose: Assemble reproducible raw results without copying local paths or unrelated host details.
# Inputs: Validated settings, source/build/tool identity, corpus manifest, and measured cases.
# Outputs: Portable result object retaining raw timings and headline eligibility.
def result_record(
    args,
    commit: str,
    binary_hash: str,
    dirty: list[str],
    build: dict,
    tools: list,
    files: list,
    cases: list,
    host_before: dict,
    corpus_metadata: dict | None = None,
) -> dict:
    return {
        "schema_version": 2 if corpus_metadata else 1,
        "benchmark_kind": "archive_application_comparison",
        "methodology": "docs/comparative-benchmark-methodology.md",
        "measured_at_utc": datetime.now(UTC).isoformat(),
        "source_commit": commit,
        "source_dirty": False,
        "flitzzip_binary_sha256": binary_hash,
        "unrelated_dirty_count": len(dirty),
        "host": {
            "os": platform.platform(),
            "os_name": host_before["os_name"],
            "os_build": host_before["os_build"],
            "cpu": host_before["cpu_model"],
            "cpu_cores": host_before["cpu_cores"],
            "cpu_threads": host_before["cpu_threads"],
            "gpu": host_before["gpu_model"],
            "gpu_driver": host_before["gpu_driver"],
            "ram_bytes": host_before["ram_bytes"],
            "ram_modules": host_before["ram_modules"],
            "ram_configured_mts": host_before["ram_configured_mts"],
            "storage_model": host_before["storage_model"],
            "workspace_volume": ROOT.drive,
            "storage_bus_type": host_before["workspace_bus_type"],
            "resource_before": host_before,
            "resource_after": host_snapshot(),
        },
        "build": build,
        "corpus": corpus_metadata
        or {
            "name": "Silesia selected files",
            "source_url": "https://sun.aei.polsl.pl/~sdeor/index.php?page=silesia",
            "files": files,
        },
        "tools": tools,
        "settings": {
            "level": args.level,
            "cache": "warm",
            "warmups_per_command": 1,
            "order": "alternating AB/BA",
            "timer": "Python perf_counter around subprocess",
            "runs": args.runs,
            "round_pause_ms": args.round_pause_ms,
        },
        "cases": cases,
    }


# Purpose: Run only permission-cleared, identity-checked application comparisons.
# Inputs: Explicit corpus, official CLI binaries, run count, and new ignored output path.
# Outputs: Writes one raw result only after permission and independent round-trip checks pass.
def main() -> int:
    args = parse_arguments()
    corpus_metadata = None
    if args.manifest:
        files, selected_cases, corpus_metadata = verify_manifest(args.manifest, args.corpus.absolute())
        subjects = tuple(sorted({entry["subject"] for entry in files}))
    else:
        require_permission("Silesia", "execute")
        files = verify_corpus(args.corpus, args.downloads.resolve(strict=True))
        selected_cases, subjects = CASES, ("Silesia",)
    corpus = args.corpus.resolve(strict=True)
    configured = {"FlitzZip": args.flitzzip, "7-Zip": args.sevenzip, "Zstd": args.zstd}
    required_tools = {tool for case in selected_cases for tool in case[3]}
    if any(configured[tool] is None for tool in required_tools):
        raise ValueError("provide every comparator binary required by the corpus cases")
    binaries = {tool: configured[tool].resolve(strict=True) for tool in sorted(required_tools)}
    output = args.output.resolve()
    manifest = {entry["name"]: entry for entry in files}
    commit, binary_hash, unrelated_dirty = source_identity(binaries["FlitzZip"])
    build = build_identity(binaries["FlitzZip"])
    tool_data = tool_preflight(binaries, subjects)
    output.parent.mkdir(parents=True, exist_ok=True)
    host_before = host_snapshot()
    cases = []
    for case in selected_cases:
        print(f"measuring {case[0]} ({case[1]}), level {args.level}", flush=True)
        resource_before = host_snapshot()
        measured = measure_case(
            case, binaries, corpus, args.runs, manifest, output.parent, args.level, args.round_pause_ms
        )
        measured["resource_before"] = resource_before
        measured["resource_after"] = host_snapshot()
        measured["timing_eligibility"] = timing_eligibility(measured["results"])
        cases.append(measured)
        for result in measured["results"]:
            print(
                f"  {result['tool']}: {statistics.median(result['compress_seconds']):.3f}s create, "
                f"{statistics.median(result['extract_seconds']):.3f}s extract, "
                f"{result['archive_bytes'][0]:,} bytes",
                flush=True,
            )
    record = result_record(
        args, commit, binary_hash, unrelated_dirty, build, tool_data, files, cases, host_before, corpus_metadata
    )
    if source_identity(binaries["FlitzZip"])[:2] != (commit, binary_hash):
        raise RuntimeError("source or executable identity changed during comparison; observations cannot be published")
    with output.open("x", encoding="utf-8") as stream:
        stream.write(json.dumps(record, indent=2, sort_keys=True) + "\n")
    print(f"saved {output}", flush=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError, subprocess.TimeoutExpired) as error:
        print(f"comparison failed: {error}", file=sys.stderr)
        sys.exit(1)

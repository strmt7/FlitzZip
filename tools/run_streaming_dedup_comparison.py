"""Explicitly admitted large-file FLZIP/Zstd archive workflow comparison."""

from __future__ import annotations

import argparse
import json
import os
import platform
import random
import shutil
import subprocess
import tarfile
import tempfile
import time
from datetime import UTC, datetime
from pathlib import Path
from threading import Timer

from tools.executable_path import executable_path
from tools.run_archive_comparison import digest, tool_preflight

MIB = 1024 * 1024
SCHEMA = "flitzzip.streaming-dedup-comparison.v1"
NAMES = ("a-first.bin", "b-middle.bin", "c-repeat.bin")


# Purpose: Admit large synthetic archive comparisons before any fixture write.
# Inputs: File extent in MiB, scenario names, explicit Zstd window logs and recorded pair count.
# Outputs: Conservative simultaneous scratch and cumulative write bounds, including one warmup.
def comparison_plan(file_mib: int, scenarios: tuple[str, ...], windows: tuple[int, ...], repetitions: int) -> dict:
    if not 9 <= file_mib <= 1024 or not 1 <= repetitions <= 7:
        raise ValueError("file size must be 9–1024 MiB and repetitions 1–7")
    if not scenarios or len(set(scenarios)) != len(scenarios) or set(scenarios) - {"near", "distant"}:
        raise ValueError("scenarios must be distinct near/distant cases")
    if len(set(windows)) != len(windows) or any(not 27 <= value <= 31 for value in windows):
        raise ValueError("Zstd window logs must be distinct values from 27 through 31")
    lanes = 3 + len(windows)  # Native default, native streaming, Zstd default, tuned peers.
    rounds = repetitions + 1
    # One source tree, USTAR, archive and full restore may coexist. Each lane
    # writes at most a complete archive, complete restored tree and selected file.
    # 16 MiB per archive/TAR covers headers and worst-case frame expansion.
    return {
        "file_mib": file_mib,
        "scenarios": list(scenarios),
        "window_logs": list(windows),
        "largest_tuned_window_mib": (1 << (max(windows) - 20)) if windows else None,
        "repetitions": repetitions,
        "warmups": 1,
        "lanes": lanes,
        "rounds": rounds,
        "archive_creates": len(scenarios) * lanes * rounds,
        "peak_scratch_mib": 12 * file_mib + 32,
        "max_written_mib": len(scenarios) * (6 * file_mib + 16 + lanes * rounds * (7 * file_mib + 16)),
    }


# Purpose: Write deterministic opaque bytes using bounded generation storage.
# Inputs: New fixture path, exact byte length and reproducible fixture seed.
# Outputs: Writes the requested bytes once; no full-file memory allocation.
def write_opaque(path: Path, size: int, seed: int) -> None:
    if type(size) is not int or not 0 <= size <= 1024 * MIB:
        raise ValueError("fixture size must be an integer from zero through 1 GiB")
    # These deterministic bytes are benchmark data, never secret material.
    rng = random.Random(seed)
    with path.open("xb") as stream:
        while size:
            length = min(size, 8 * MIB)
            stream.write(rng.randbytes(length))
            size -= length


# Purpose: Construct one exact/near or exact/distant named source tree.
# Inputs: Newly owned work directory, scenario and file extent in MiB.
# Outputs: Source directory and complete member size/SHA-256 manifest.
def make_fixture(root: Path, scenario: str, file_mib: int) -> tuple[Path, dict]:
    source = root / f"{scenario}-snapshots"
    source.mkdir()
    first, middle, repeat = (source / name for name in NAMES)
    size = file_mib * MIB
    write_opaque(first, size, 613820)
    shutil.copyfile(first, repeat)
    if scenario == "near":
        shutil.copyfile(first, middle)
        with middle.open("r+b") as stream:
            stream.seek(size // 4 + 7)
            byte = stream.read(1)
            stream.seek(-1, 1)
            stream.write(bytes([byte[0] ^ 1]))
    else:
        write_opaque(middle, size, 613822)
    return source, {
        f"{source.name}/{path.name}": {"bytes": size, "sha256": digest(path)} for path in (first, middle, repeat)
    }


# Purpose: Preserve the exact same names and bytes for the standalone Zstd peer.
# Inputs: Generated source tree and a new TAR path.
# Outputs: Deterministic USTAR with fixed metadata; no source transformation.
def make_tar(source: Path, target: Path) -> None:
    with tarfile.open(target, "x", format=tarfile.USTAR_FORMAT) as archive:
        directory = tarfile.TarInfo(source.name)
        directory.type = tarfile.DIRTYPE
        directory.mode = 0o755
        archive.addfile(directory)
        for path in sorted(source.iterdir()):
            info = tarfile.TarInfo(f"{source.name}/{path.name}")
            info.size = path.stat().st_size
            info.mode = 0o644
            with path.open("rb") as stream:
                archive.addfile(info, stream)


# Purpose: Run a bounded native executable command without shell interpretation.
# Inputs: Complete argument vector, owned working directory and timeout seconds.
# Outputs: Elapsed wall seconds and captured diagnostic text; failures raise.
def run_command(command: list[str], root: Path, timeout: int) -> tuple[float, str]:
    started = time.perf_counter()
    result = subprocess.run(
        command, cwd=root, capture_output=True, text=True, errors="replace", timeout=timeout, check=False
    )
    elapsed = time.perf_counter() - started
    log = result.stdout + result.stderr
    if result.returncode:
        raise RuntimeError(f"command failed ({result.returncode}): {command[0]}\n{log[-4000:]}")
    return elapsed, log


# Purpose: Verify all restored names, lengths and hashes outside timed operations.
# Inputs: Owned restore directory and exact expected member manifest.
# Outputs: Returns only when every member matches; otherwise raises.
def verify_restored(target: Path, manifest: dict) -> None:
    actual = {path.relative_to(target).as_posix(): path for path in target.rglob("*") if path.is_file()}
    if set(actual) != set(manifest):
        raise RuntimeError("restored member names differ from the source manifest")
    for name, path in actual.items():
        info = manifest[name]
        if path.stat().st_size != info["bytes"] or digest(path) != info["sha256"]:
            raise RuntimeError(f"restored member differs: {name}")


# Purpose: Restore selected USTAR members from a checksummed Zstd stream.
# Inputs: Decoder argument vector, owned target, complete/selected manifests and time limit.
# Outputs: Elapsed workflow seconds; requires successful frame completion and exact TAR member names.
def restore_peer(command: list[str], target: Path, root: Path, manifest: dict, selected: dict, timeout: int) -> float:
    target.mkdir()
    seen = set()
    started = time.perf_counter()
    with (
        tempfile.TemporaryFile(dir=root) as errors,
        subprocess.Popen(command, cwd=root, stdout=subprocess.PIPE, stderr=errors) as process,
    ):
        assert process.stdout is not None
        timer = Timer(timeout, process.kill)
        timer.daemon = True
        timer.start()
        try:
            with tarfile.open(fileobj=process.stdout, mode="r|", bufsize=MIB) as archive:
                for item in archive:
                    if not item.isfile():
                        continue
                    if item.name not in manifest or item.name in seen:
                        raise RuntimeError("peer TAR member names differ from the source manifest")
                    seen.add(item.name)
                    if item.name in selected:
                        path = target / item.name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        with archive.extractfile(item) as source, path.open("xb") as output:
                            shutil.copyfileobj(source, output, MIB)
            while process.stdout.read(MIB):
                pass  # Require frame checksum completion, including trailing TAR padding.
            if process.wait(timeout=timeout):
                errors.seek(0)
                raise RuntimeError(f"peer decode failed: {errors.read().decode(errors='replace')[-4000:]}")
        finally:
            timer.cancel()
            if process.poll() is None:
                process.kill()
                process.wait()
    if seen != set(manifest):
        raise RuntimeError("peer TAR is missing source members")
    return time.perf_counter() - started


# Purpose: Create and fully/selectively recover a single admitted archive lane.
# Inputs: Exact executable paths, fixture/TAR, manifest, lane label/window, effort and owned root.
# Outputs: Commands, complete archive identity and measured verified workflow times.
def measure_lane(
    flitz: str,
    zstd: str,
    source: Path,
    tar: Path,
    manifest: dict,
    lane: str,
    window: int | None,
    level: int,
    root: Path,
    timeout: int,
) -> dict:
    native = lane.startswith("FLZIP")
    archive = root / ("case.flzip" if native else "case.zst")
    full, selected = root / "full", root / "selected"
    member = f"{source.name}/{NAMES[-1]}"
    selection = {member: manifest[member]}
    extra = [] if window is None else [f"--long={window}"]
    if native:
        create = [
            flitz,
            "compress",
            "--force-cpu",
            "--workers",
            "1",
            "--inflight",
            "1",
            "--compression-level",
            str(level),
            "--deduplicate",
            "--verify-after-write",
        ]
        if lane == "FLZIP-streaming":
            create.append("--deduplicate-streaming")
        create += ["--output", str(archive), "--", str(source)]
        check = None
        restore = [flitz, "extract", "--force-cpu", "--workers", "1"]
        full_command = restore + ["--output", str(full), "--", str(archive)]
        selected_command = restore + ["--member", member, "--output", str(selected), "--", str(archive)]
    else:
        create = [zstd, f"-{level}", "--single-thread", "--check", "-q", *extra, str(tar), "-o", str(archive)]
        check = [zstd, "-t", "-q", *extra, str(archive)]
        full_command = selected_command = [zstd, "-d", "-c", "-q", *extra, str(archive)]
    create_seconds, create_log = run_command(create, root, timeout)
    check_log = ""
    if check:
        check_seconds, check_log = run_command(check, root, timeout)
        create_seconds += check_seconds
    archive_bytes, archive_sha = archive.stat().st_size, digest(archive)
    full_log = selected_log = ""
    if native:
        full_seconds, full_log = run_command(full_command, root, timeout)
    else:
        full_seconds = restore_peer(full_command, full, root, manifest, manifest, timeout)
    verify_restored(full, manifest)
    shutil.rmtree(full)
    if native:
        selected_seconds, selected_log = run_command(selected_command, root, timeout)
    else:
        selected_seconds = restore_peer(selected_command, selected, root, manifest, selection, timeout)
    verify_restored(selected, selection)
    shutil.rmtree(selected)
    archive.unlink()
    return {
        "lane": lane,
        "window_log": window,
        "archive_bytes": archive_bytes,
        "archive_sha256": archive_sha,
        "verified_create_seconds": create_seconds,
        "full_restore_seconds": full_seconds,
        "selected_restore_seconds": selected_seconds,
        "commands": {"create": create, "verify": check, "full": full_command, "selected": selected_command},
        "logs": {"create": create_log, "verify": check_log, "full": full_log, "selected": selected_log},
        "readback_verified": True,
    }


# Purpose: Parse explicit resource admission and execute the reproducible comparison.
# Inputs: CLI arguments, reviewed local binary paths and a new JSON destination.
# Outputs: Plan-only JSON, or one provenance record after every source readback succeeds.
def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--file-mib", type=int, required=True)
    parser.add_argument("--scenario", choices=("near", "distant", "both"), default="both")
    parser.add_argument("--long-window", type=int, action="append", default=[])
    parser.add_argument("--repetitions", type=int, default=1)
    parser.add_argument("--level", type=int, choices=range(1, 10), default=5)
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--plan-only", action="store_true")
    parser.add_argument("--scratch-limit-mib", type=int)
    parser.add_argument("--write-limit-mib", type=int)
    parser.add_argument("--work-root", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--flitzzip")
    parser.add_argument("--zstd")
    args = parser.parse_args()
    scenarios = ("near", "distant") if args.scenario == "both" else (args.scenario,)
    try:
        plan = comparison_plan(args.file_mib, scenarios, tuple(args.long_window), args.repetitions)
    except ValueError as exc:
        parser.error(str(exc))
    if args.plan_only:
        print(json.dumps(plan, indent=2))
        return 0
    if not all((args.work_root, args.output, args.flitzzip, args.zstd, args.scratch_limit_mib, args.write_limit_mib)):
        parser.error("execution requires both binaries, work root, output and explicit scratch/write limits")
    if not 1 <= args.timeout <= 3600:
        parser.error("timeout must be 1–3600 seconds")
    root = args.work_root.resolve(strict=True)
    if not root.is_dir() or args.output.exists() or not args.output.parent.is_dir():
        parser.error("work root/output parent must exist and output must be new")
    if (
        plan["peak_scratch_mib"] > args.scratch_limit_mib
        or plan["max_written_mib"] > args.write_limit_mib
        or plan["peak_scratch_mib"] * MIB > shutil.disk_usage(root).free
    ):
        parser.error("comparison exceeds explicit scratch/write limits or available work storage")
    flitz, zstd = executable_path(args.flitzzip), executable_path(args.zstd)
    # Generated sources need no third-party corpus permission. The peer
    # still requires the same live-release, exact binary and license checks
    # as the existing bounded archive comparison.
    tools = tool_preflight({"FlitzZip": Path(flitz), "Zstd": Path(zstd)}, subjects=())
    results = []
    lanes = [("FLZIP-default", None), ("FLZIP-streaming", None), ("Zstd-default", None)]
    lanes += [(f"Zstd-long{window}", window) for window in args.long_window]
    for scenario in scenarios:
        with tempfile.TemporaryDirectory(prefix="flzip-streaming-", dir=root) as temporary:
            owned = Path(temporary)
            source, manifest = make_fixture(owned, scenario, args.file_mib)
            tar = owned / "source.tar"
            make_tar(source, tar)
            tar_sha = digest(tar)
            for iteration in range(plan["rounds"]):
                order = lanes if iteration % 2 == 0 else reversed(lanes)
                for lane, window in order:
                    record = measure_lane(
                        flitz, zstd, source, tar, manifest, lane, window, args.level, owned, args.timeout
                    )
                    results.append(
                        {
                            "scenario": scenario,
                            "iteration": iteration,
                            "warmup": iteration == 0,
                            "manifest": manifest,
                            "tar_sha256": tar_sha,
                            **record,
                        }
                    )
                    print(f"{scenario} {lane} round {iteration}: {record['archive_bytes']} bytes", flush=True)
    output = {
        "schema": SCHEMA,
        "plan": plan,
        "level": args.level,
        "captured_utc": datetime.now(UTC).isoformat(),
        "host": {"platform": platform.platform(), "cpu_threads": os.cpu_count(), "python": platform.python_version()},
        "tools": tools,
        "measurement_boundary": "verified creation and complete/selected application workflow, not isolated codec",
        "peer_restore": "Zstd stdout into Python USTAR streaming iterator; frame drained to checksum completion",
        "records": results,
    }
    with args.output.open("x", encoding="utf-8") as stream:
        json.dump(output, stream, indent=2, allow_nan=False)
        stream.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

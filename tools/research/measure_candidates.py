"""Measure explicit, non-installed CPU compression candidates on pinned local bytes."""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import statistics
import struct
import subprocess
import tempfile
import time
import zlib
from dataclasses import asdict, dataclass
from pathlib import Path

MIB = 1024 * 1024
SCHEMAS = {
    "plain": 1,
    "sampled": 1,
    "oracle": 1,
    "decimal": 2,
    "hybrid": 2,
    "text": 3,
    "text-numeric": 3,
    "text-mixed": 4,
    "palette": 5,
    "hybrid-palette": 5,
    "portfolio": 6,
    "markers": 7,
    "portfolio-markers": 8,
    "portfolio-adaptive": 9,
    "portfolio-max": 10,
    "portfolio-max-adaptive": 11,
}
TRIAL_BOUNDS = {
    "plain": (0, 0),
    "sampled": (21, 1),
    "oracle": (0, 18),
    "decimal": (15, 1),
    "hybrid": (33, 1),
    "text": (0, 1),
    "text-numeric": (0, 1),
    "text-mixed": (0, 1),
    "palette": (111, 1),
    "hybrid-palette": (144, 2),  # Retain the v5 diagnostic bound for older probes.
    "portfolio": (141, 3),
    "markers": (0, 1),
    "portfolio-markers": (141, 4),
    "portfolio-adaptive": (141, 4),
    "portfolio-max": (141, 4),
    "portfolio-max-adaptive": (141, 4),
}
RECORD_KINDS = {
    "plain": {0, 1},
    "sampled": set(range(8)),
    "oracle": set(range(8)),
    "decimal": {0, 1, 8},
    "hybrid": set(range(9)),
    "text": {0, 1, 9},
    "text-numeric": {0, 1, 9},
    "text-mixed": {0, 1, 9},
    "palette": {0, 1, 10},
    "hybrid-palette": set(range(9)) | {10},
    "portfolio": set(range(11)),
    "markers": {0, 1, 11},
    "portfolio-markers": set(range(12)),
    "portfolio-adaptive": set(range(12)),
    "portfolio-max": set(range(12)),
    "portfolio-max-adaptive": set(range(12)),
}
INTEGER_FIELDS = {
    "decoded_bytes",
    "serialized_record_bytes",
    "modeled_file_bytes",
    "records",
    "original_crc32",
    "restored_crc32",
    "peak_observed_encoder_workspace_bytes",
    "screened_widths",
    "sample_frames",
    "full_transform_trials",
    "archive_writes",
    "verified",
}
TIME_FIELDS = {"encode_seconds", "restore_crc_seconds"}


@dataclass(frozen=True)
class InputPin:
    name: str
    bytes: int
    sha256: str


@dataclass(frozen=True)
class Settings:
    policies: tuple[str, ...]
    levels: tuple[int, ...]
    repeats: int
    block_kib: int
    max_input_mib: int
    max_total_mib: int
    timeout_seconds: int


def policies_at_level(settings: Settings, level: int) -> tuple[str, ...]:
    """Only the independent plain reference has native effort levels above nine."""
    return settings.policies if level <= 9 else tuple(p for p in settings.policies if p == "plain")


def trial_lanes(settings: Settings) -> int:
    """Return the exact number of selected policy/effort lanes per input."""
    return sum(len(policies_at_level(settings, level)) for level in settings.levels)


def sha256(path: Path) -> str:
    """Return SHA-256 of a local file without loading its entire contents."""
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def crc32(path: Path) -> int:
    """Return an independent streaming source CRC-32."""
    value = 0
    with path.open("rb") as stream:
        while chunk := stream.read(MIB):
            value = zlib.crc32(chunk, value)
    return value


def read_pins(manifest: Path, names: tuple[str, ...], settings: Settings) -> list[InputPin]:
    """Admit exact named inputs and total extent from either tracked research manifest."""
    data = json.loads(manifest.read_text(encoding="utf-8"))
    if data.get("schema_version") != 1 or ("inputs" in data) == ("numeric_inputs" in data):
        raise ValueError("expected one version-one literal or numeric research manifest")
    rows = data.get("inputs", data.get("numeric_inputs"))
    if not isinstance(rows, list) or not rows or len(rows) > 1000:
        raise ValueError("research manifest input count is outside the admitted range")
    pins = []
    seen = set()
    for row in rows:
        name, size, digest = row["name"], row["bytes"], row["sha256"]
        if (
            not isinstance(name, str)
            or not name
            or name in {".", ".."}
            or any(char in name for char in "/\\:")
            or name in seen
            or type(size) is not int
            or size < 0
            or not isinstance(digest, str)
            or len(digest) != 64
            or any(char not in "0123456789abcdef" for char in digest)
        ):
            raise ValueError("research input name, extent or SHA-256 differs from its contract")
        seen.add(name)
        if not names or name in names:
            pins.append(InputPin(name, size, digest))
    if names and (len(set(names)) != len(names) or set(names) != {pin.name for pin in pins}):
        raise ValueError("selected input names must occur exactly once in the manifest")
    if any(pin.bytes > settings.max_input_mib * MIB for pin in pins):
        raise ValueError("input exceeds the admitted per-file extent")
    if sum(pin.bytes for pin in pins) > settings.max_total_mib * MIB:
        raise ValueError("selected inputs exceed the admitted total extent")
    if len(pins) * trial_lanes(settings) * (settings.repeats + 1) > 10000:
        raise ValueError("measurement matrix exceeds 10,000 invocations")
    return pins


def verify_input(root: Path, pin: InputPin) -> Path:
    """Check original source existence, exact extent and identity before or after use."""
    path = root / pin.name
    if not path.is_file() or path.stat().st_size != pin.bytes or sha256(path) != pin.sha256:
        raise ValueError(f"source differs from pinned input: {pin.name}")
    return path


def parse_probe(stdout: str, pin: InputPin, source_crc: int, policy: str, block_kib: int) -> dict:
    """Validate every reported record extent, modeled size, CRC and policy accounting."""
    integer_fields = INTEGER_FIELDS | (
        {"high_plain_trials"} if policy in ("portfolio-max", "portfolio-max-adaptive") else set()
    )
    values = {}
    blocks = []
    for line in stdout.splitlines():
        key, sep, value = line.partition("=")
        if not sep:
            raise ValueError("unexpected native research output")
        if key == "record":
            fields = [int(item) for item in value.split(",")]
            if len(fields) != 5:
                raise ValueError("research record descriptor has the wrong length")
            index, kind, width, decoded, stored = fields
            if (
                index != len(blocks) + 1
                or kind not in RECORD_KINDS[policy]
                or width not in ((0,) if kind in (0, 1, 9, 11) else (4, 8) if kind == 8 else (2, 4, 8))
                or not 0 < stored <= decoded <= block_kib * 1024
                or (kind == 0 and stored != decoded)
            ):
                raise ValueError("research record geometry differs")
            blocks.append(fields)
            continue
        if key in values:
            raise ValueError("duplicate native research field")
        if key == "schema":
            values[key] = value
        elif key in integer_fields:
            values[key] = int(value)
            if values[key] < 0:
                raise ValueError("negative native research count")
        elif key in TIME_FIELDS:
            values[key] = float(value)
            if not math.isfinite(values[key]) or values[key] < 0:
                raise ValueError("invalid native research timing")
        else:
            raise ValueError(f"unknown native research field: {key}")
    if set(values) != integer_fields | TIME_FIELDS | {"schema"}:
        raise ValueError("native research summary fields are incomplete")
    stored_bytes = sum(block[4] + 10 for block in blocks)
    if (
        values["schema"] != f"flitzzip.numeric-cpu-probe.v{SCHEMAS[policy]}"
        or values["records"] != len(blocks)
        or values["decoded_bytes"] != pin.bytes
        or sum(block[3] for block in blocks) != pin.bytes
        or any(block[3] != block_kib * 1024 for block in blocks[:-1])
        or values["serialized_record_bytes"] != stored_bytes
        or values["modeled_file_bytes"] != stored_bytes + 22 + len(pin.name.encode("utf-8"))
        or values["original_crc32"] != source_crc
        or values["restored_crc32"] != source_crc
        or values["verified"] != 1
        or values["archive_writes"] != 0
    ):
        raise ValueError("native research source, record accounting or schema differs")
    sample_bound, full_bound = TRIAL_BOUNDS[policy]
    if (
        values["sample_frames"] > sample_bound * len(blocks)
        or values["full_transform_trials"] > full_bound * len(blocks)
        or values["screened_widths"] > 3 * len(blocks)
        or (policy == "portfolio-max" and values["high_plain_trials"] != 2 * len(blocks))
        or (
            policy == "portfolio-max-adaptive"
            and (values["high_plain_trials"] > 2 * len(blocks) or values["high_plain_trials"] % 2)
        )
    ):
        raise ValueError("native research candidate budget differs")
    return {**values, "blocks": blocks}


def invoke(probe: Path, args: list[str], timeout: int) -> tuple[str, float]:
    """Run one synchronous native research process and retain its actual elapsed time."""
    start = time.perf_counter()
    completed = subprocess.run([str(probe), *args], check=True, capture_output=True, encoding="utf-8", timeout=timeout)
    return completed.stdout, time.perf_counter() - start


def check_policy_minimum(lanes: dict, combined: str, first: str, second: str, case: str) -> None:
    """Require the exact smaller per-block representation when both families are measured."""
    if combined not in lanes:
        return
    for lane in (first, second, "plain"):
        if lane in lanes and any(a > b for a, b in zip(lanes[combined], lanes[lane], strict=True)):
            raise ValueError(f"{combined} expanded an independent candidate: {case}/{lane}")
    if {combined, first, second} <= lanes.keys() and any(
        selected != min(a, b) for a, b, selected in zip(lanes[first], lanes[second], lanes[combined], strict=True)
    ):
        raise ValueError(f"{combined} did not retain the smaller per-block representation: {case}")


def check_adaptive_records(lanes: dict, case: str) -> None:
    """Check ordinary-only marker admission against independently measured record descriptors."""
    if not {"portfolio", "portfolio-adaptive"} <= lanes.keys():
        return
    baseline = lanes["portfolio"]
    adaptive = lanes["portfolio-adaptive"]
    markers = lanes.get("markers")
    for index, (old, selected) in enumerate(zip(baseline, adaptive, strict=True)):
        if old[1] > 1:
            expected = old
        elif markers is not None:
            candidate = markers[index]
            expected = candidate if candidate[4] < old[4] else old
        else:
            if selected[4] > old[4] or (selected != old and selected[1] != 11):
                raise ValueError(f"adaptive marker fallback differs: {case}/{index + 1}")
            continue
        if selected != expected:
            raise ValueError(f"adaptive marker admission differs: {case}/{index + 1}")
    if "portfolio-markers" in lanes and any(
        a[4] < b[4] for a, b in zip(adaptive, lanes["portfolio-markers"], strict=True)
    ):
        raise ValueError(f"adaptive result is smaller than exact extended portfolio: {case}")


def check_maximum_records(records: dict, high19: list | None, high22: list | None, case: str) -> None:
    """Check the exact minimum of extended and independently measured high ordinary records."""
    selected = records.get("portfolio-max")
    if selected is None:
        return
    baseline = records.get("portfolio-markers")
    available = [lane for lane in (baseline, high19, high22) if lane is not None]
    for lane in available:
        if any(a[4] > b[4] for a, b in zip(selected, lane, strict=True)):
            raise ValueError(f"maximum portfolio expanded an independent record: {case}")
    if baseline is not None and any(a[1] > 1 and a != b for a, b in zip(selected, baseline, strict=True)):
        raise ValueError(f"maximum portfolio changed an existing structured record: {case}")
    if len(available) == 3 and any(
        a != min(refs, key=lambda x: x[4]) for a, *refs in zip(selected, *available, strict=True)
    ):
        raise ValueError(f"maximum portfolio did not retain exact minimum: {case}")


def check_adaptive_maximum_records(records: dict, high19: list | None, high22: list | None, case: str) -> int | None:
    """Check structured-savings admission and return its independently expected high-frame count."""
    selected = records.get("portfolio-max-adaptive")
    if selected is None or "portfolio-markers" not in records:
        return None
    base = records["portfolio-markers"]
    if any(a[4] > b[4] or (a[1] > 1 and a != b) for a, b in zip(selected, base, strict=True)):
        raise ValueError(f"adaptive maximum expanded or changed structured base: {case}")
    ordinary = records.get("plain")
    if ordinary is None:
        return None
    maximum = records.get("portfolio-max")
    high_frames = 0
    for i, (result, prior, ordinary_record) in enumerate(zip(selected, base, ordinary, strict=True)):
        admitted = prior[1] <= 1 or prior[4] * 10 > ordinary_record[4] * 7
        if not admitted:
            expected = prior
        else:
            high_frames += 2
            if maximum is not None:
                expected = maximum[i]
            elif high19 is not None and high22 is not None:
                expected = min(prior, high19[i], high22[i], key=lambda b: b[4])
            else:
                if any(result[4] > lane[i][4] for lane in (high19, high22) if lane is not None):
                    raise ValueError(f"adaptive maximum expanded admitted reference: {case}/{i + 1}")
                continue
        if result != expected:
            raise ValueError(f"adaptive maximum admission differs: {case}/{i + 1}")
    return high_frames


def verify_policy_relationships(groups: dict) -> None:
    """Check nonexpanding text policies and exact combined per-block minima when measured."""
    matrix = {}
    for (case, level, policy), group in groups.items():
        matrix.setdefault((case, level), {})[policy] = group[0]["blocks"]
    for (case, level), records in matrix.items():
        lanes = {policy: [block[4] for block in blocks] for policy, blocks in records.items()}
        text_order = [policy for policy in ("plain", "text", "text-numeric", "text-mixed") if policy in lanes]
        for less, more in zip(text_order, text_order[1:], strict=False):
            if any(a > b for a, b in zip(lanes[more], lanes[less], strict=True)):
                raise ValueError(f"text policy expanded a prior candidate: {case}/{level}/{more}")
        if {"markers", "plain"} <= lanes.keys() and any(
            a > b for a, b in zip(lanes["markers"], lanes["plain"], strict=True)
        ):
            raise ValueError(f"marker policy expanded ordinary bytes: {case}/{level}")
        identify = f"{case}/{level}"
        check_policy_minimum(lanes, "hybrid-palette", "hybrid", "palette", identify)
        check_policy_minimum(lanes, "portfolio", "hybrid-palette", "text-mixed", identify)
        check_policy_minimum(lanes, "portfolio-markers", "portfolio", "markers", identify)
        check_adaptive_records(records, identify)
        high19 = matrix.get((case, 19), {}).get("plain")
        high22 = matrix.get((case, 22), {}).get("plain")
        check_maximum_records(records, high19, high22, identify)
        high_frames = check_adaptive_maximum_records(records, high19, high22, identify)
        if high_frames is not None and any(
            trial["high_plain_trials"] != high_frames for trial in groups[(case, level, "portfolio-max-adaptive")]
        ):
            raise ValueError(f"adaptive maximum actual high-frame count differs: {identify}")


def summarize(trials: list[dict]) -> list[dict]:
    """Require deterministic record choices; summarize measured trials only, not warmup."""
    groups = {}
    for trial in trials:
        key = (trial["case"], trial["level"], trial["policy"])
        groups.setdefault(key, []).append(trial)
    verify_policy_relationships(groups)
    result = []
    for (case, level, policy), group in groups.items():
        if any(t["blocks"] != group[0]["blocks"] for t in group):
            raise ValueError(f"record choices changed across repeated runs: {case}/{level}/{policy}")
        timings = {}
        for key in (*sorted(TIME_FIELDS), "wall_seconds"):
            observed = [trial[key] for trial in group if trial["repetition"] != 0]
            timings[key] = {"median": statistics.median(observed), "min": min(observed), "max": max(observed)}
        result.append(
            {
                "case": case,
                "level": level,
                "policy": policy,
                "modeled_file_bytes": group[0]["modeled_file_bytes"],
                "timings": timings,
            }
        )
    return result


def scratch_layout(archive: Path, pin: InputPin, source_crc: int, blocks: list[list[int]]) -> None:
    """Independently consume actual FZC1 wrapper and record extents from the file."""
    header = struct.Struct("<4sQIIH")
    descriptor = struct.Struct("<BBII")
    with archive.open("rb") as stream:
        magic, decoded, crc, count, name_bytes = header.unpack(stream.read(header.size))
        if (
            magic != b"FZC1"
            or decoded != pin.bytes
            or crc != source_crc
            or count != len(blocks)
            or stream.read(name_bytes) != pin.name.encode("utf-8")
        ):
            raise ValueError("actual research archive wrapper differs from the measured source")
        consumed = header.size + name_bytes
        for _, kind, width, original, stored in blocks:
            if descriptor.unpack(stream.read(descriptor.size)) != (kind, width, original, stored):
                raise ValueError("actual research archive record differs from the measured descriptor")
            if len(stream.read(stored)) != stored:
                raise ValueError("actual research archive stored extent differs")
            consumed += descriptor.size + stored
        if stream.read(1) or consumed != archive.stat().st_size:
            raise ValueError("actual research archive complete extent differs")


def parse_scratch_report(stdout: str, operation: str, pin: InputPin, source_crc: int, trial: dict) -> dict:
    """Check the separate actual-archive process receipt against measured records."""
    fields = [line.split("=", 1) for line in stdout.splitlines()]
    values = dict(fields)
    if len(values) != len(fields):
        raise ValueError("duplicate actual research archive report field")
    expected = {
        "schema": "flitzzip.scratch-archive.v1",
        "operation": operation,
        "archive_bytes": str(trial["modeled_file_bytes"]),
        "decoded_bytes": str(pin.bytes),
        "records": str(len(trial["blocks"])),
        "original_crc32": str(source_crc),
        "verified": "1",
    }
    elapsed = float(values.pop("elapsed_seconds"))
    scratch = int(values.pop("codec_scratch_bytes"))
    encoder = int(values.pop("encoder_workspace_bytes"))
    if (
        values != expected
        or not math.isfinite(elapsed)
        or elapsed < 0
        or scratch < 0
        or encoder < 0
        or (operation != "write" and encoder != 0)
    ):
        raise ValueError("actual research archive process receipt differs")
    return {
        "elapsed_seconds": elapsed,
        "codec_scratch_bytes": scratch,
        "encoder_workspace_bytes": encoder,
        "verified": True,
    }


def materialization_bound(pins: list[InputPin], settings: Settings) -> int:
    """Upper-bound logical archive and reconstructed output bytes for one file per lane."""
    block = settings.block_kib * 1024
    per_lane = sum(
        2 * pin.bytes + 22 + len(pin.name.encode("utf-8")) + 10 * ((pin.bytes + block - 1) // block) for pin in pins
    )
    return per_lane * trial_lanes(settings)


def materialize(
    probe: Path,
    root: Path,
    scratch_root: Path,
    pins: list[InputPin],
    sources: list[dict],
    trials: list[dict],
    settings: Settings,
) -> list[dict]:
    """Write, verify and restore one actual file per case/level/policy in owned temporary storage."""
    by_name = {pin.name: pin for pin in pins}
    crc_by_name = {source["name"]: source["crc32"] for source in sources}
    results = []
    with tempfile.TemporaryDirectory(prefix="flitzzip-cpu-research-", dir=scratch_root) as directory:
        archive = Path(directory) / "candidate.fzc1"
        restored = Path(directory) / "restored.bin"
        for trial in trials:
            if trial["repetition"] != 0:
                continue
            pin = by_name[trial["case"]]
            crc = crc_by_name[pin.name]
            source = verify_input(root, pin)
            commands = {
                "write": [
                    "--write-scratch",
                    str(source),
                    str(settings.max_input_mib),
                    str(settings.block_kib),
                    str(trial["level"]),
                    trial["policy"],
                    str(archive),
                ],
                "verify": ["--verify-scratch", str(archive), str(settings.max_input_mib)],
                "restore": ["--restore-scratch", str(archive), str(settings.max_input_mib), str(restored)],
            }
            phases = {}
            for operation, args in commands.items():
                stdout, wall = invoke(probe, args, settings.timeout_seconds)
                phases[operation] = {**parse_scratch_report(stdout, operation, pin, crc, trial), "wall_seconds": wall}
                if operation == "write":
                    scratch_layout(archive, pin, crc, trial["blocks"])
            if restored.stat().st_size != pin.bytes or sha256(restored) != pin.sha256:
                raise ValueError(f"actual research file restore differs: {pin.name}")
            verify_input(root, pin)
            results.append(
                {
                    "case": pin.name,
                    "level": trial["level"],
                    "policy": trial["policy"],
                    "archive_bytes": archive.stat().st_size,
                    "archive_sha256": sha256(archive),
                    "restored_sha256": pin.sha256,
                    "phases": phases,
                    "verified": True,
                }
            )
            archive.unlink()
            restored.unlink()
    return results


def measure(
    probe: Path,
    manifest: Path,
    root: Path,
    names: tuple[str, ...],
    settings: Settings,
    materialize_root: Path | None = None,
    max_materialized_mib: int = 4096,
) -> dict:
    """Run a serial rotating matrix with exact source and runtime identities."""
    runtime = probe.with_name("libzstd.dll")
    if not probe.is_file() or not runtime.is_file():
        raise ValueError("probe and adjacent pinned libzstd.dll are required")
    pins = read_pins(manifest, names, settings)
    if materialize_root is not None and (
        not materialize_root.is_dir()
        or not 1 <= max_materialized_mib <= 32768
        or materialization_bound(pins, settings) > max_materialized_mib * MIB
    ):
        raise ValueError("actual research materialization exceeds admitted directory or total write extent")
    paths = [verify_input(root, pin) for pin in pins]
    identities = {"probe_sha256": sha256(probe), "runtime_sha256": sha256(runtime), "manifest_sha256": sha256(manifest)}
    selftest, _ = invoke(probe, ["--self-test"], settings.timeout_seconds)
    sources = []
    trials = []
    for pin, path in zip(pins, paths, strict=True):
        source_crc = crc32(path)
        sources.append({**asdict(pin), "crc32": source_crc})
        for level in settings.levels:
            policies = policies_at_level(settings, level)
            for repetition in range(settings.repeats + 1):
                shift = repetition % len(policies)
                rotated = policies[shift:] + policies[:shift]
                for policy in rotated:
                    args = [str(path), str(settings.max_input_mib), str(settings.block_kib), str(level), policy]
                    stdout, wall = invoke(probe, args, settings.timeout_seconds)
                    trial = parse_probe(stdout, pin, source_crc, policy, settings.block_kib)
                    trials.append(
                        {
                            "case": pin.name,
                            "level": level,
                            "policy": policy,
                            "repetition": repetition,
                            "wall_seconds": wall,
                            **trial,
                        }
                    )
        verify_input(root, pin)
    summary = summarize(trials)
    actual = materialize(probe, root, materialize_root, pins, sources, trials, settings) if materialize_root else []
    if identities != {
        "probe_sha256": sha256(probe),
        "runtime_sha256": sha256(runtime),
        "manifest_sha256": sha256(manifest),
    }:
        raise ValueError("research executable, runtime or manifest changed during measurement")
    return {
        "schema_version": 1,
        "scope": "non-installed CPU research; one process at a time; no product throughput claim",
        "materialization_enabled": materialize_root is not None,
        "max_materialized_mib": max_materialized_mib if materialize_root is not None else None,
        **identities,
        "selftest": selftest.splitlines(),
        "settings": asdict(settings),
        "sources": sources,
        "trials": trials,
        "summary": summary,
        "materialized": actual,
    }


def parse_settings(args: argparse.Namespace) -> Settings:
    """Validate the explicit native geometry and bounded measurement settings."""
    levels = tuple(args.level or (1, 5))
    policies = tuple(args.policy)
    if (
        not policies
        or len(set(levels)) != len(levels)
        or len(set(policies)) != len(policies)
        or any(not 1 <= level <= 22 or (level > 9 and "plain" not in policies) for level in levels)
        or (policies != ("plain",) and all(level > 9 for level in levels))
        or not 1 <= args.repeats <= 25
        or not 64 <= args.block_kib <= 8192
        or args.block_kib & (args.block_kib - 1)
        or not 1 <= args.max_input_mib <= 2048
        or not 1 <= args.max_total_mib <= 4096
        or not 1 <= args.timeout_seconds <= 1800
    ):
        raise ValueError("invalid or duplicate explicit research settings")
    return Settings(
        policies, levels, args.repeats, args.block_kib, args.max_input_mib, args.max_total_mib, args.timeout_seconds
    )


def write_receipt(output: Path, receipt: dict) -> None:
    """Write a new receipt only; remove only our own incomplete file on write failure."""
    created = False
    try:
        with output.open("x", encoding="utf-8", newline="\n") as stream:
            created = True
            json.dump(receipt, stream, indent=2, allow_nan=False)
            stream.write("\n")
    except BaseException:
        if created:
            output.unlink(missing_ok=True)
        raise


def main() -> int:
    """Create one new complete JSON receipt; never replace an existing observation."""
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ("probe", "manifest", "input-root", "output"):
        parser.add_argument(f"--{flag}", required=True, type=Path)
    parser.add_argument("--case", action="append", default=[])
    parser.add_argument("--policy", action="append", choices=SCHEMAS, required=True)
    parser.add_argument(
        "--level", action="append", type=int, help="Levels 1–9 for all policies; 10–22 for plain reference only"
    )
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--block-kib", type=int, default=8192)
    parser.add_argument("--max-input-mib", type=int, default=128)
    parser.add_argument("--max-total-mib", type=int, default=256)
    parser.add_argument("--timeout-seconds", type=int, default=180)
    parser.add_argument(
        "--materialize-root",
        type=Path,
        help="Optional existing directory for temporary actual FZC1 write/restore pairs",
    )
    parser.add_argument("--max-materialized-mib", type=int, default=4096)
    args = parser.parse_args()
    try:
        settings = parse_settings(args)
        if args.output.exists() or not args.output.parent.is_dir():
            raise ValueError("output must be a new file in an existing directory")
        receipt = measure(
            args.probe.resolve(),
            args.manifest.resolve(),
            args.input_root.resolve(),
            tuple(args.case),
            settings,
            args.materialize_root.resolve() if args.materialize_root else None,
            args.max_materialized_mib,
        )
        write_receipt(args.output, receipt)
    except (OSError, ValueError, KeyError, TypeError, struct.error, subprocess.SubprocessError) as error:
        parser.exit(1, f"CPU research measurement: {error}\n")
    print(
        f"verified {len(receipt['trials'])} research invocations and {len(receipt['materialized'])} actual archives; "
        f"receipt={args.output}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

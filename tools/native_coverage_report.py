"""Validate and normalize measured Cobertura paths without changing line-hit evidence."""

from __future__ import annotations

import hashlib
import json
import os
import re
import stat
import subprocess
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path, PurePosixPath

MAX_REPORT_BYTES = 32 * 1024 * 1024


# Purpose: Read the collector's bounded UTF-8 XML without accepting entity declarations or alternate encodings.
# Inputs: Owned report path. Outputs: Parsed tree; oversized, encoded or entity-bearing documents fail closed.
def read_report(source: Path) -> ET.Element:
    with source.open("rb") as stream:
        return parse_report(stream.read(MAX_REPORT_BYTES + 1))


def parse_report(raw: bytes) -> ET.Element:
    """Read bounded XML from either a local collector or its retained artifact."""
    if len(raw) > MAX_REPORT_BYTES:
        raise ValueError("Coverage XML exceeds the report contract")
    text = raw.decode("utf-8-sig")
    if "\x00" in text or "<!ENTITY" in text.upper():
        raise ValueError("Coverage XML must be UTF-8 without entity declarations")
    return ET.fromstring(text)


# Purpose: Locate a reported source using Cobertura's sources roots and reject foreign or ambiguous files.
# Inputs: Class filename, declared roots and checkout. Outputs: Existing first-party repository-relative source path.
def source_path(filename: str, sources: list[str], root: Path) -> str:
    root = root.resolve(strict=True)
    name = Path(filename.replace("\\", "/"))
    # OpenCppCoverage exports a bare drive (for example D:) as a source root.
    # Cobertura joins that root to its relative filenames; Windows Path("D:")
    # instead means the drive's current directory. Make the document root explicit.
    roots = [base + "/" if re.fullmatch(r"[A-Za-z]:", base) else base for base in sources]
    candidates = [name] if name.is_absolute() else [Path(base.replace("\\", "/")) / name for base in roots]
    resolved = set()
    for candidate in candidates:
        if not candidate.is_absolute():
            candidate = root / candidate
        candidate = candidate.resolve()
        if candidate.is_relative_to(root / "src") and candidate.is_file():
            resolved.add(candidate.relative_to(root).as_posix())
    if len(resolved) != 1:
        raise ValueError("Coverage source is foreign, missing or ambiguous")
    return resolved.pop()


# Purpose: Normalize portable report paths while preserving every measured class, line and hit.
# Inputs: Collector XML, output path and checkout. Outputs: Cobertura and independently counted unique line coverage.
def normalize_report(source: Path, destination: Path, root: Path) -> dict:
    report = read_report(source)
    if report.tag != "coverage":
        raise ValueError("Expected a Cobertura coverage report")
    sources = [item.text for item in report.findall("./sources/source") if item.text] or [str(root)]
    measured: dict[tuple[str, int], bool] = {}
    source_lines: dict[str, int] = {}
    classes = report.findall("./packages/package/classes/class")
    if not classes:
        raise ValueError("Coverage contains no measured native classes")
    for item in classes:
        relative = source_path(item.attrib.get("filename", ""), sources, root)
        if relative not in source_lines:
            with (root / relative).open("rb") as stream:
                source_lines[relative] = sum(1 for _ in stream)
        item.set("filename", relative)
        lines = item.findall("./lines/line")
        if not lines:
            raise ValueError("Coverage class contains no executable line evidence")
        for line in lines:
            number, hits = line.attrib.get("number", ""), line.attrib.get("hits", "")
            if not re.fullmatch(r"[1-9][0-9]*", number) or not re.fullmatch(r"[0-9]+", hits):
                raise ValueError("Coverage line numbers and hits must be nonnegative integers")
            if int(number) > source_lines[relative]:
                raise ValueError("Coverage line exceeds its current source file")
            identity = (relative, int(number))
            measured[identity] = measured.get(identity, False) or int(hits) > 0
    covered = sum(measured.values())
    if not covered:
        raise ValueError("Coverage recorded no executed source lines")
    roots = report.find("sources")
    if roots is None:
        roots = ET.SubElement(report, "sources")
    roots.clear()
    ET.SubElement(roots, "source").text = "."
    ET.ElementTree(report).write(destination, encoding="utf-8", xml_declaration=True)
    uncovered: dict[str, list[int]] = {}
    for (path, line), hit in sorted(measured.items()):
        if not hit:
            uncovered.setdefault(path, []).append(line)
    return {
        "files": sorted({path for path, _ in measured}),
        "lines_valid": len(measured),
        "lines_covered": covered,
        "uncovered_lines": uncovered,
    }


# The legacy collector remains unchanged. This second traversal independently
# joins its raw and normalized class-level evidence to the current source
# roster. It does not derive unique source lines from a native XML aggregate.
MAX_VERIFY_ROWS = 1000000
MAX_VERIFY_SOURCE_BYTES = 8 * 1024 * 1024
MAX_VERIFY_SOURCE_TOTAL = 128 * 1024 * 1024
NATIVE_SOURCE_SUFFIXES = {".c", ".cpp", ".h", ".hpp"}


def _verify_name(name: str) -> str:
    if (
        not isinstance(name, str)
        or not name
        or not name.isascii()
        or any(ord(char) < 33 or ord(char) > 126 for char in name)
        or "\\" in name
        or ":" in name
    ):
        raise ValueError("Invalid native coverage source name")
    path = PurePosixPath(name)
    if path.is_absolute() or path.as_posix() != name or any(part in (".", "..", ".git") for part in path.parts):
        raise ValueError("Noncanonical native coverage source name")
    return name


def native_src_tree(raw: bytes) -> dict[str, str]:
    """Decode the exact current Git src tree without executing any source."""
    if not raw or len(raw) > MAX_REPORT_BYTES or not raw.endswith(b"\x00"):
        raise ValueError("Invalid native source tree extent")
    paths = {}
    for entry in raw[:-1].split(b"\x00"):
        match = re.fullmatch(rb"(100644|100755) blob ([0-9a-f]{40})\t([^\x00]+)", entry)
        if not match:
            raise ValueError("Invalid native source tree record")
        name = _verify_name(match[3].decode("ascii"))
        if not name.startswith("src/") or name in paths:
            raise ValueError("Unexpected or duplicate native source tree role")
        paths[name] = match[2].decode("ascii")
    if len(paths) > 20000:
        raise ValueError("Native source tree count exceeds bound")
    return paths


def _verified_read(root: Path, path: Path, limit: int) -> bytes:
    """Bound held regular reads and reject redirected names and reparse points."""
    root = root.resolve(strict=True)
    relative = path.relative_to(root)
    current = root
    for part in relative.parts:
        current /= part
        state = current.lstat()
        if stat.S_ISLNK(state.st_mode) or getattr(state, "st_file_attributes", 0) & 0x400:
            raise ValueError("Redirected native coverage verification path")
    before = path.lstat()

    def identity(state):
        return (
            state.st_dev,
            state.st_ino,
            state.st_mode,
            state.st_nlink,
            state.st_size,
            state.st_mtime_ns,
            state.st_ctime_ns,
        )

    if not stat.S_ISREG(before.st_mode) or before.st_nlink != 1 or before.st_size > limit:
        raise ValueError("Native coverage verification input extent")
    with path.open("rb") as stream:
        if identity(os.fstat(stream.fileno())) != identity(before):
            raise ValueError("Native coverage verification input replaced")
        data = stream.read(before.st_size)
        if (
            len(data) != before.st_size
            or stream.read(1)
            or identity(os.fstat(stream.fileno())) != identity(before)
            or identity(path.lstat()) != identity(before)
        ):
            raise ValueError("Native coverage verification input changed")
    return data


def _raw_member_path(filename: str, roots: list[str], root: Path, roster: dict) -> str:
    # Cobertura joins a bare Windows drive source root as a drive-absolute path.
    name = Path(filename.replace("\\", "/"))
    candidates = (
        [name]
        if name.is_absolute()
        else [
            Path(base + "/" if re.fullmatch(r"[A-Za-z]:", base) else base.replace("\\", "/")) / name for base in roots
        ]
    )
    accepted = set()
    for candidate in candidates:
        try:
            actual = (root / candidate if not candidate.is_absolute() else candidate).resolve(strict=True)
            relative = actual.relative_to(root).as_posix()
        except (OSError, ValueError):
            continue
        if relative in roster and actual.is_file():
            accepted.add(relative)
    if len(accepted) != 1:
        raise ValueError("Raw native coverage source is foreign or ambiguous")
    return accepted.pop()


def _class_records(data: bytes, root: Path, roster: dict, normalized: bool) -> Counter:
    # Independent parse/traversal, not normalize_report or its path helper.
    if len(data) > MAX_REPORT_BYTES:
        raise ValueError("Native coverage verification XML exceeds bound")
    text = data.decode("utf-8-sig")
    if "\x00" in text or "<!ENTITY" in text.upper():
        raise ValueError("Native coverage verification XML contains entities")
    report = ET.fromstring(text)
    if report.tag != "coverage":
        raise ValueError("Native coverage verification XML root")
    roots = [source.text for source in report.findall("./sources/source") if source.text]
    if normalized and roots != ["."]:
        raise ValueError("Normalized native coverage source root differs")
    if not roots:
        roots = [str(root)]
    classes = report.findall("./packages/package/classes/class")
    if not classes or len(classes) > MAX_VERIFY_ROWS:
        raise ValueError("Native coverage class roster is empty or excessive")
    records = Counter()
    count = 0
    for item in classes:
        filename = item.attrib.get("filename", "")
        name = _verify_name(filename) if normalized else _raw_member_path(filename, roots, root, roster)
        if name not in roster:
            raise ValueError("Coverage mapped outside exact current source roster")
        lines = item.findall("./lines/line")
        if not lines:
            raise ValueError("Coverage class without executable line records")
        for line in lines:
            number, hits = line.attrib.get("number", ""), line.attrib.get("hits", "")
            if not re.fullmatch(r"[1-9][0-9]{0,8}", number) or not re.fullmatch(r"[0-9]{1,20}", hits):
                raise ValueError("Invalid native coverage line record")
            ordinal, hit = int(number), int(hits)
            if ordinal > roster[name]["lines"]:
                raise ValueError("Coverage line outside current source extent")
            records[name, ordinal, hit] += 1
            count += 1
            if count > MAX_VERIFY_ROWS:
                raise ValueError("Native coverage line record count exceeds bound")
    return records


def verify_native_evidence(
    raw: bytes, normalized: bytes, summary: dict, root: Path, roster: dict[str, dict]
) -> tuple[bytes, dict]:
    """Reconstruct complete unique source-line evidence without inventing line hits."""
    if not roster or len(roster) > 20000:
        raise ValueError("Native coverage verification source roster")
    for name, row in roster.items():
        if (
            _verify_name(name) != name
            or not name.startswith("src/")
            or PurePosixPath(name).suffix not in NATIVE_SOURCE_SUFFIXES
            or type(row.get("lines")) is not int
            or row["lines"] < 0
            or not re.fullmatch(r"[0-9a-f]{64}", row.get("sha256", ""))
        ):
            raise ValueError("Invalid native coverage source authority")
    root = root.resolve(strict=True)
    first = _class_records(raw, root, roster, False)
    second = _class_records(normalized, root, roster, True)
    if first != second:
        raise ValueError("Native coverage raw and normalized evidence differs")
    unique: dict[str, dict[int, bool]] = {}
    for name, ordinal, hits in first:
        lines = unique.setdefault(name, {})
        lines[ordinal] = lines.get(ordinal, False) or hits > 0
    valid = sum(len(lines) for lines in unique.values())
    covered = sum(sum(lines.values()) for lines in unique.values())
    uncovered = {
        name: [ordinal for ordinal, hit in sorted(lines.items()) if not hit]
        for name, lines in sorted(unique.items())
        if not all(lines.values())
    }
    mapped = sorted(unique)
    unmeasured = sorted(set(roster) - set(mapped))
    expected = {
        "files": mapped,
        "lines_valid": valid,
        "lines_covered": covered,
        "uncovered_lines": uncovered,
        "unmeasured_source_files": unmeasured,
        "report_sha256": hashlib.sha256(normalized).hexdigest(),
    }
    if not covered or any(summary.get(name) != value for name, value in expected.items()):
        raise ValueError("Native coverage summary does not match unique evidence")
    records = []
    for name, lines in sorted(unique.items()):
        records.append(f"SF:{name}\n")
        records.extend(f"DA:{ordinal},{int(hit)}\n" for ordinal, hit in sorted(lines.items()))
        records.extend((f"LF:{len(lines)}\n", f"LH:{sum(lines.values())}\n", "end_of_record\n"))
    lcov = "".join(records).encode("ascii")
    line_records = sum(first.values())
    return lcov, {
        **expected,
        "raw_report_sha256": hashlib.sha256(raw).hexdigest(),
        "unique_line_lcov_sha256": hashlib.sha256(lcov).hexdigest(),
        "raw_line_records": line_records,
        "duplicate_line_records": line_records - valid,
        "branch_coverage": None,
        "compiled_or_uncompiled": "not established by legacy line collector",
    }


def _verified_json(raw: bytes):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ValueError("Duplicate native coverage summary field")
            result[key] = value
        return result

    def refuse_constant(_value):
        raise ValueError("Nonfinite native coverage summary field")

    return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs, parse_constant=refuse_constant)


def _git_output(root: Path, arguments: list[str], cap: int, data: bytes = b"") -> bytes:
    result = subprocess.run(
        ["git", "-C", str(root), *arguments], input=data, check=True, capture_output=True, timeout=30
    )
    if result.stderr or len(result.stdout) > cap:
        raise ValueError("Native coverage Git authority refused")
    return result.stdout


def verify_native_blob_wire(tree: dict[str, str], names: list[str], raw: bytes) -> None:
    if names != sorted(set(names)) or any(name not in tree for name in names):
        raise ValueError("Invalid native source blob roster")
    expected = ("\n".join(tree[name] for name in names) + "\n").encode("ascii")
    if raw not in (expected, expected.replace(b"\n", b"\r\n")):
        raise ValueError("Physical native source differs from its current Git blob")


def verify_hosted_native_run() -> None:
    # Import the existing actual build/measurement identity gates, not the
    # collector execution path. These independently revalidate the same run.
    from tools.native_build_receipt import validate_current
    from tools.native_coverage import ROOT, measurement_identity, owned_path

    root = ROOT.resolve(strict=True)
    head = os.environ.get("GITHUB_SHA", "")
    run = os.environ.get("GITHUB_RUN_ID", "")
    attempt = os.environ.get("GITHUB_RUN_ATTEMPT", "")
    if (
        not re.fullmatch(r"[0-9a-f]{40}", head)
        or not re.fullmatch(r"[1-9][0-9]{0,19}", run)
        or not re.fullmatch(r"[1-9][0-9]{0,9}", attempt)
    ):
        raise ValueError("Native coverage run identity differs")
    head_wire = _git_output(root, ["rev-parse", "--verify", "HEAD"], 128)
    if head_wire not in ((head + "\n").encode("ascii"), (head + "\r\n").encode("ascii")):
        raise ValueError("Current checkout is not the native coverage event head")
    before = validate_current(root, "Debug", False)
    if before["recipe"]["FLITZZIP_ENABLE_HIP"] != "OFF":
        raise ValueError("Native coverage verification requires CPU Debug build")
    input_files = before["receipt"]["inputs"]["files"]
    tree_wire = _git_output(root, ["ls-tree", "-r", "-z", "--full-tree", "HEAD", "--", "src"], MAX_REPORT_BYTES)
    tree = native_src_tree(tree_wire)
    source_names = {name for name in tree if PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES}
    declared = {
        name for name in input_files if name.startswith("src/") and PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES
    }
    if source_names != declared:
        raise ValueError("Current tracked src and native build input roster differ")
    names = sorted(source_names)
    name_wire = ("\n".join(names) + "\n").encode("ascii")
    hash_arguments = ["hash-object", "--no-filters", "--stdin-paths"]
    blob_wire = _git_output(root, hash_arguments, MAX_REPORT_BYTES, name_wire)
    verify_native_blob_wire(tree, names, blob_wire)
    roster = {}
    total = 0
    for name in names:
        path = owned_path(root, root / name)
        data = _verified_read(root, path, MAX_VERIFY_SOURCE_BYTES)
        total += len(data)
        digest = hashlib.sha256(data).hexdigest()
        if total > MAX_VERIFY_SOURCE_TOTAL or digest != input_files[name]:
            raise ValueError("Native coverage source authority differs")
        roster[name] = {
            "sha256": digest,
            "native_git_blob": tree[name],
            "lines": data.count(b"\n") + bool(data and not data.endswith(b"\n")),
        }
    output = owned_path(root, root / "out" / "coverage")
    raw = _verified_read(root, output / "native-raw.xml", MAX_REPORT_BYTES)
    normalized = _verified_read(root, output / "native.xml", MAX_REPORT_BYTES)
    summary_raw = _verified_read(root, output / "summary.json", MAX_REPORT_BYTES)
    summary = _verified_json(summary_raw)
    identities = measurement_identity(False)
    lock_path = owned_path(root, root / "tools" / "native-coverage-toolchain.json")
    lock_raw = _verified_read(root, lock_path, MAX_REPORT_BYTES)
    lock = _verified_json(lock_raw)
    if not isinstance(summary, dict) or (
        summary.get("scope") != "native-cpu-first-party-lines"
        or summary.get("configuration") != "Debug"
        or summary.get("gpu_device_coverage") is not False
        or summary.get("gui_host_coverage") is not False
        or summary.get("native_inputs_sha256") != before["inputs_sha256"]
        or summary.get("native_receipt_sha256") != before["receipt_sha256"]
        or summary.get("measurement_inputs") != identities
        or summary.get("test_pdb_sha256") != identities["build/Debug/flitzzip_tests.pdb"]
        or summary.get("test_binary_sha256") != identities["build/Debug/flitzzip_tests.exe"]
        or summary.get("toolchain_sha256") != identities["tools/native-coverage-toolchain.json"]
        or summary.get("toolchain_sha256") != hashlib.sha256(lock_raw).hexdigest()
        or summary.get("collector_version") != lock["version"]
    ):
        raise ValueError("Native coverage summary is not the selected actual CPU run")
    lcov, details = verify_native_evidence(raw, normalized, summary, root, roster)
    if (
        validate_current(root, "Debug", False) != before
        or measurement_identity(False) != summary["measurement_inputs"]
        or _git_output(root, ["rev-parse", "--verify", "HEAD"], 128) != head_wire
        or _git_output(root, hash_arguments, MAX_REPORT_BYTES, name_wire) != blob_wire
        or _verified_read(root, lock_path, MAX_REPORT_BYTES) != lock_raw
        or _git_output(root, ["ls-tree", "-r", "-z", "--full-tree", "HEAD", "--", "src"], MAX_REPORT_BYTES) != tree_wire
        or _verified_read(root, output / "native-raw.xml", MAX_REPORT_BYTES) != raw
        or _verified_read(root, output / "native.xml", MAX_REPORT_BYTES) != normalized
        or _verified_read(root, output / "summary.json", MAX_REPORT_BYTES) != summary_raw
    ):
        raise ValueError("Native coverage actual inputs changed during verification")
    receipt = {
        "schema": "flitz-native-cpu-same-run-unique-line-verification-v1",
        "head": head,
        "run_id": run,
        "run_attempt": attempt,
        "native_inputs_sha256": before["inputs_sha256"],
        "native_receipt_sha256": before["receipt_sha256"],
        "summary_sha256": hashlib.sha256(summary_raw).hexdigest(),
        "source_roster": roster,
        "src_git_tree_wire_sha256": hashlib.sha256(tree_wire).hexdigest(),
        "src_git_blob_wire_sha256": hashlib.sha256(blob_wire).hexdigest(),
        "tracked_src_nonline_roles": sorted(set(tree) - source_names),
        "other_native_build_input_source_files": sorted(
            name
            for name in input_files
            if not name.startswith("src/") and PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES
        ),
        "scope": "legacy CPU Debug src-only, unique measured lines; no GUI scenario or device coverage",
        **details,
    }
    lcov_path = owned_path(root, output / "native-unique-lines.lcov")
    receipt_path = owned_path(root, output / "native-verified.json")
    if lcov_path.exists() or receipt_path.exists():
        raise ValueError("Native coverage verification output already exists")
    with lcov_path.open("xb") as stream:
        stream.write(lcov)
    with receipt_path.open("xb") as stream:
        stream.write((json.dumps(receipt, sort_keys=True, ensure_ascii=True) + "\n").encode("ascii"))
    print(
        json.dumps(
            {
                "native_unique_lines_verified": True,
                "mapped": len(details["files"]),
                "unmeasured": len(details["unmeasured_source_files"]),
                "lines_valid": details["lines_valid"],
                "lines_covered": details["lines_covered"],
                "duplicate_records": details["duplicate_line_records"],
                "branches_in_unique_projection": False,
            },
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    if len(sys.argv) != 1:
        raise SystemExit("Native coverage verification accepts no command arguments")
    verify_hosted_native_run()

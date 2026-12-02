"""Summarize measured changed lines from a native CPU coverage artifact and its GitHub metadata."""

from __future__ import annotations

import argparse
import codecs
import hashlib
import json
import re
import subprocess
import tarfile
from bisect import bisect_left
from pathlib import Path
from xml.etree.ElementTree import ParseError
from zipfile import BadZipFile, ZipFile

from tools.json_input import decode_json
from tools.native_build_provenance import INPUT_FILES, INPUT_ROOTS, canonical
from tools.native_coverage_report import MAX_REPORT_BYTES, parse_report

HUNK = re.compile(rb"^@@ -[0-9]+(?:,[0-9]+)? \+([0-9]+)(?:,([0-9]+))? @@", re.MULTILINE)


def read_member(archive: ZipFile, name: str) -> bytes:
    """Read only the collector documents needed for the comparison."""
    with archive.open(name) as stream:
        data = stream.read(MAX_REPORT_BYTES + 1)
    if len(data) > MAX_REPORT_BYTES:
        raise ValueError(f"{name} exceeds the coverage report limit")
    return data


def artifact_lines(archive_path: Path, metadata: dict) -> tuple[dict, dict[str, dict[int, bool]]]:
    """Bind the normalized XML to its originating artifact and verify its measured denominator."""
    if metadata["name"] != "native-cpu-coverage":
        raise ValueError("Expected the native-cpu-coverage artifact")
    with archive_path.open("rb") as stream:
        if metadata["digest"] != "sha256:" + hashlib.file_digest(stream, "sha256").hexdigest():
            raise ValueError("ZIP digest differs from the GitHub artifact")
        with ZipFile(stream) as archive:
            summary = decode_json(read_member(archive, "summary.json"))
            raw = read_member(archive, "native.xml")
    if hashlib.sha256(raw).hexdigest() != summary["report_sha256"]:
        raise ValueError("Coverage XML differs from the collector summary")
    lines: dict[str, dict[int, bool]] = {}
    for item in parse_report(raw).findall("./packages/package/classes/class"):
        file_lines = lines.setdefault(item.attrib["filename"], {})
        for line in item.findall("./lines/line"):
            number = int(line.attrib["number"])
            file_lines[number] = file_lines.get(number, False) or int(line.attrib["hits"]) > 0
    if (
        sorted(lines) != summary["files"]
        or sum(map(len, lines.values())) != summary["lines_valid"]
        or sum(sum(hits.values()) for hits in lines.values()) != summary["lines_covered"]
    ):
        raise ValueError("Normalized line evidence disagrees with the collector totals")
    return summary, lines


def git(repo: Path, *args: str) -> bytes:
    return subprocess.check_output(["git", "-C", str(repo), "--literal-pathspecs", *args])


def native_digest(repo: Path, source: str) -> str:
    """Hash the build input projection using the commit's materialized files and Git attributes."""
    files = {}
    prefixes = tuple(root + "/" for root in INPUT_ROOTS)
    with subprocess.Popen(
        ["git", "-C", str(repo), "archive", "--format=tar", source], stdout=subprocess.PIPE
    ) as git_archive:
        with tarfile.open(fileobj=git_archive.stdout, mode="r|") as archive:
            for member in archive:
                if member.isfile() and (member.name in INPUT_FILES or member.name.startswith(prefixes)):
                    with archive.extractfile(member) as stream:
                        files[member.name] = hashlib.file_digest(stream, "sha256").hexdigest()
        if git_archive.wait():
            raise ValueError("Git could not materialize the source commit")
    return hashlib.sha256(canonical(files)).hexdigest()


def compare(repo: Path, base: str, archive: Path, metadata: dict, *, details: bool, source: str | None = None) -> dict:
    """Intersect new-side diff hunks with reported executable lines in the measured Git source."""
    repo = Path(git(repo, "rev-parse", "--show-toplevel").decode().rstrip("\r\n"))
    workflow_head = metadata["workflow_run"]["head_sha"]
    if not re.fullmatch(r"[a-f0-9]{40}", workflow_head):
        raise ValueError("Artifact metadata requires its full workflow source commit")
    before = git(repo, "rev-parse", "--verify", "--end-of-options", base + "^{commit}").decode().strip()
    source = (
        git(repo, "rev-parse", "--verify", "--end-of-options", (source or workflow_head) + "^{commit}").decode().strip()
    )
    summary, lines = artifact_lines(archive, metadata)
    if native_digest(repo, source) != summary["native_inputs_sha256"]:
        raise ValueError("Git source differs from the measured native inputs. Use --source for the tested checkout.")
    options = ["diff", "--no-ext-diff", "--no-textconv", "--no-renames", "--no-color"]
    paths = git(repo, *options, "--name-status", "-z", before, source, "--", "src/")
    # Literal, NUL-delimited paths also work for tabs, non-ASCII names and Git pathspec characters.
    fields = iter(paths.decode("utf-8").split("\0")[:-1])
    changes = {}
    for status, path in zip(fields, fields, strict=True):
        hits = lines.get(path, {})
        measured = sorted(hits)
        changed = []
        added = 0
        if status != "D":
            diff = git(repo, *options, "--unified=0", "--inter-hunk-context=0", before, source, "--", path)
            for match in HUNK.finditer(diff):
                first, count = int(match[1]), int(match[2] or 1)
                added += count
                changed.extend(measured[bisect_left(measured, first) : bisect_left(measured, first + count)])
        changes[path] = {
            "status": status,
            "added": added,
            "reported": path in lines,
            "measured": len(changed),
            "uncovered": [number for number in changed if not hits[number]],
        }
    changed_measured = sum(row["measured"] for row in changes.values())
    result = {
        "base": before,
        "source": source,
        "workflowHead": workflow_head,
        "nativeInputsSha256": summary["native_inputs_sha256"],
        "artifact": metadata["id"],
        "reportSha256": summary["report_sha256"],
        "totalCovered": summary["lines_covered"],
        "totalMeasured": summary["lines_valid"],
        "changedCovered": changed_measured - sum(len(row["uncovered"]) for row in changes.values()),
        "changedMeasured": changed_measured,
        "unreportedChangedFiles": [p for p, r in changes.items() if not r["reported"] and r["status"] != "D"],
        "withoutMeasuredChange": [p for p, r in changes.items() if r["reported"] and not r["measured"]],
        "deletedFiles": [p for p, r in changes.items() if r["status"] == "D"],
    }
    if details:
        result["files"] = changes
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", required=True, help="first commit in the comparison (exclusive)")
    parser.add_argument("--source", help="tested checkout when the workflow head differs, such as a PR merge commit")
    parser.add_argument("--artifact", type=Path, required=True, help="downloaded native-cpu-coverage ZIP")
    parser.add_argument("--metadata", type=Path, required=True, help="GitHub REST metadata for that artifact")
    parser.add_argument("--details", action="store_true", help="include measured counts and uncovered lines by path")
    args = parser.parse_args()
    try:
        # Windows PowerShell redirects gh output as UTF-16. Read the BOM when the caller uses that shell.
        raw = args.metadata.read_bytes()
        encoding = "utf-16" if raw.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)) else "utf-8-sig"
        metadata = decode_json(raw.decode(encoding))
        result = compare(Path.cwd(), args.base, args.artifact, metadata, details=args.details, source=args.source)
    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        ParseError,
        BadZipFile,
        tarfile.TarError,
        subprocess.CalledProcessError,
    ) as error:
        parser.exit(1, f"Coverage comparison failed: {error}\n")
    print(json.dumps(result, separators=(",", ":")))


if __name__ == "__main__":
    main()
